// generateText Deep Utilities:
//   1. Call settings normalizer & validator (prepareCallSettings with clamping & warnings)
//   2. Response message normalizer & deduplicator (normalizeResponseMessages, part merging, tool call/result pairing)
//   3. Prompt cache breakpoint injector (CacheBreakpoint, injectPromptCacheBreakpoints for Anthropic/OpenAI/Gemini)
//   4. Multi-step usage & cost projector (StepBudgetProjector for multi-step tool loops)
//   5. Tool call argument sanitizer & fallback parser (sanitizeToolArgumentsJson)
// Pure data transformation utilities for ai@7.1.1 src/generate-text/*.

import { strEq } from "cap:ascii";
import {
    JSONValue,
    JSONEntry,
    LanguageModelUsage,
    CallWarning,
    CallWarningKind,
    CallSettings,
    ProviderMetadata,
    ProviderMetadataEntry,
    addLanguageModelUsage,
    parseJson,
    stringifyJson,
} from "./types.cp";
import {
    CoreMessage,
    MessageRole,
    ContentPart,
    ContentPartKind,
    messageRoleName,
} from "./prompt.cp";
import {
    trimWhitespace,
    stripMarkdownCodeFence,
    estimateTokens,
    eqlIgnoreCase,
} from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

// ============================================================================
// SECTION 1: Call Settings Normalizer & Validator (prepareCallSettings)
// ============================================================================

pub struct CallSettingsConstraints {
    provider_name: string = "default",
    temp_min: f64 = 0.0,
    temp_max: f64 = 2.0,
    top_p_min: f64 = 0.0,
    top_p_max: f64 = 1.0,
    top_k_min: u64 = 1,
    top_k_max: u64 = 500,
    penalty_min: f64 = -2.0,
    penalty_max: f64 = 2.0,
    max_output_tokens_limit: u64 = 128000,
    max_stop_sequences: usize = 4,
    max_retries_limit: usize = 10,
    supports_temperature: bool = true,
    supports_top_p: bool = true,
    supports_top_k: bool = true,
    supports_presence_penalty: bool = true,
    supports_frequency_penalty: bool = true,
    supports_seed: bool = true,
    supports_stop_sequences: bool = true,
    forbid_temp_and_top_p_together: bool = false,

    pub static fn forOpenAI(): CallSettingsConstraints {
        return CallSettingsConstraints{
            provider_name: "openai",
            temp_min: 0.0,
            temp_max: 2.0,
            supports_top_k: false,
            max_stop_sequences: 4,
            max_output_tokens_limit: 32768,
        };
    }

    pub static fn forAnthropic(): CallSettingsConstraints {
        return CallSettingsConstraints{
            provider_name: "anthropic",
            temp_min: 0.0,
            temp_max: 1.0,
            supports_presence_penalty: false,
            supports_frequency_penalty: false,
            supports_seed: false,
            max_stop_sequences: 8,
            max_output_tokens_limit: 64000,
            forbid_temp_and_top_p_together: true,
        };
    }

    pub static fn forGoogle(): CallSettingsConstraints {
        return CallSettingsConstraints{
            provider_name: "google",
            temp_min: 0.0,
            temp_max: 2.0,
            max_stop_sequences: 5,
            max_output_tokens_limit: 65536,
        };
    }

    pub static fn forReasoningModel(): CallSettingsConstraints {
        return CallSettingsConstraints{
            provider_name: "reasoning",
            supports_temperature: false,
            supports_top_p: false,
            supports_top_k: false,
            supports_presence_penalty: false,
            supports_frequency_penalty: false,
            max_output_tokens_limit: 100000,
        };
    }
}

pub struct PreparedCallSettings {
    settings: CallSettings = CallSettings{},
    warnings: []const CallWarning = [],
    was_clamped: bool = false,
    dropped_stop_sequences: usize = 0,
    is_valid: bool = true,
    fatal_error: string = "",
}

fn isFiniteF64(v: f64): bool {
    return !std.math.isNan(v) && !std.math.isInf(v);
}

pub fn prepareCallSettings(
    allocator: std.mem.Allocator,
    raw: CallSettings,
    constraints: CallSettingsConstraints
): !PreparedCallSettings {
    let warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer warnings.deinit(allocator);

    let out = CallSettings{
        max_output_tokens: raw.max_output_tokens,
        temperature: raw.temperature,
        top_p: raw.top_p,
        top_k: raw.top_k,
        presence_penalty: raw.presence_penalty,
        frequency_penalty: raw.frequency_penalty,
        stop_sequences: raw.stop_sequences,
        seed: raw.seed,
        max_retries: raw.max_retries,
        headers: raw.headers,
        timeout_ms: raw.timeout_ms,
    };
    let clamped = false;
    let dropped_stops: usize = 0;

    // 1. max_output_tokens
    if (mt := raw.max_output_tokens) {
        if (mt == 0) {
            return PreparedCallSettings{
                settings: out,
                warnings: try warnings.toOwnedSlice(allocator),
                is_valid: false,
                fatal_error: "max_output_tokens must be >= 1",
            };
        }
        if (constraints.max_output_tokens_limit > 0 && mt > constraints.max_output_tokens_limit) {
            out.max_output_tokens = constraints.max_output_tokens_limit;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting(
                "maxOutputTokens",
                "Clamped maxOutputTokens to provider maximum limit"
            ));
        }
    }

    // 2. temperature
    if (temp := raw.temperature) {
        if (!isFiniteF64(temp)) {
            out.temperature = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("temperature", "Dropped non-finite temperature value"));
        } else if (!constraints.supports_temperature) {
            out.temperature = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("temperature", "Temperature is not supported by this model"));
        } else if (temp < constraints.temp_min) {
            out.temperature = constraints.temp_min;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("temperature", "Clamped temperature up to minimum bound"));
        } else if (temp > constraints.temp_max) {
            out.temperature = constraints.temp_max;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("temperature", "Clamped temperature down to maximum bound"));
        }
    }

    // 3. top_p
    if (tp := raw.top_p) {
        if (!isFiniteF64(tp)) {
            out.top_p = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topP", "Dropped non-finite topP value"));
        } else if (!constraints.supports_top_p) {
            out.top_p = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topP", "topP is not supported by this model"));
        } else if (constraints.forbid_temp_and_top_p_together && out.temperature != null) {
            out.top_p = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topP", "Dropped topP because provider forbids setting both temperature and topP"));
        } else if (tp < constraints.top_p_min) {
            out.top_p = constraints.top_p_min;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topP", "Clamped topP up to minimum bound"));
        } else if (tp > constraints.top_p_max) {
            out.top_p = constraints.top_p_max;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topP", "Clamped topP down to maximum bound"));
        }
    }

    // 4. top_k
    if (tk := raw.top_k) {
        if (!constraints.supports_top_k) {
            out.top_k = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topK", "topK is not supported by this provider"));
        } else if (tk < constraints.top_k_min) {
            out.top_k = constraints.top_k_min;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topK", "Clamped topK up to minimum bound"));
        } else if (constraints.top_k_max > 0 && tk > constraints.top_k_max) {
            out.top_k = constraints.top_k_max;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("topK", "Clamped topK down to maximum bound"));
        }
    }

    // 5. presence_penalty
    if (pp := raw.presence_penalty) {
        if (!isFiniteF64(pp)) {
            out.presence_penalty = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("presencePenalty", "Dropped non-finite presencePenalty"));
        } else if (!constraints.supports_presence_penalty) {
            out.presence_penalty = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("presencePenalty", "presencePenalty is not supported by this provider"));
        } else if (pp < constraints.penalty_min) {
            out.presence_penalty = constraints.penalty_min;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("presencePenalty", "Clamped presencePenalty to minimum bound"));
        } else if (pp > constraints.penalty_max) {
            out.presence_penalty = constraints.penalty_max;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("presencePenalty", "Clamped presencePenalty to maximum bound"));
        }
    }

    // 6. frequency_penalty
    if (fp := raw.frequency_penalty) {
        if (!isFiniteF64(fp)) {
            out.frequency_penalty = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("frequencyPenalty", "Dropped non-finite frequencyPenalty"));
        } else if (!constraints.supports_frequency_penalty) {
            out.frequency_penalty = null;
            try warnings.append(allocator, CallWarning.unsupportedSetting("frequencyPenalty", "frequencyPenalty is not supported by this provider"));
        } else if (fp < constraints.penalty_min) {
            out.frequency_penalty = constraints.penalty_min;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("frequencyPenalty", "Clamped frequencyPenalty to minimum bound"));
        } else if (fp > constraints.penalty_max) {
            out.frequency_penalty = constraints.penalty_max;
            clamped = true;
            try warnings.append(allocator, CallWarning.unsupportedSetting("frequencyPenalty", "Clamped frequencyPenalty to maximum bound"));
        }
    }

    // 7. seed
    if (raw.seed != null && !constraints.supports_seed) {
        out.seed = null;
        try warnings.append(allocator, CallWarning.unsupportedSetting("seed", "seed is not supported by this provider"));
    }

    // 8. stop_sequences (deduplicate, drop empty, enforce max count)
    if (raw.stop_sequences.len > 0) {
        if (!constraints.supports_stop_sequences) {
            dropped_stops = raw.stop_sequences.len;
            out.stop_sequences = [];
            try warnings.append(allocator, CallWarning.unsupportedSetting("stopSequences", "stopSequences is not supported by this provider"));
        } else {
            let clean_stops = std.ArrayListUnmanaged(string).empty;
            errdefer clean_stops.deinit(allocator);
            for (seq of raw.stop_sequences) {
                if (seq.len == 0) {
                    dropped_stops += 1;
                    continue;
                }
                let dup = false;
                for (ex of clean_stops.items) {
                    if (strEq(ex, seq)) {
                        dup = true;
                        break;
                    }
                }
                if (dup) {
                    dropped_stops += 1;
                    continue;
                }
                if (constraints.max_stop_sequences > 0 && clean_stops.items.len >= constraints.max_stop_sequences) {
                    dropped_stops += 1;
                    continue;
                }
                try clean_stops.append(allocator, seq);
            }
            if (dropped_stops > 0) {
                try warnings.append(allocator, CallWarning.unsupportedSetting("stopSequences", "Removed empty, duplicate, or excess stopSequences"));
            }
            out.stop_sequences = try clean_stops.toOwnedSlice(allocator);
        }
    }

    // 9. max_retries
    if (raw.max_retries > constraints.max_retries_limit) {
        out.max_retries = constraints.max_retries_limit;
        clamped = true;
        try warnings.append(allocator, CallWarning.other("Clamped maxRetries to configured safety limit"));
    }

    return PreparedCallSettings{
        settings: out,
        warnings: try warnings.toOwnedSlice(allocator),
        was_clamped: clamped,
        dropped_stop_sequences: dropped_stops,
        is_valid: true,
    };
}

// ============================================================================
// SECTION 2: Response Message Normalizer & Deduplicator
// ============================================================================

pub struct MessageNormalizationOptions {
    merge_adjacent_assistant_text: bool = true,
    merge_adjacent_reasoning: bool = true,
    strip_empty_text_parts: bool = true,
    deduplicate_tool_calls: bool = true,
    synthesize_missing_tool_results: bool = true,
    drop_orphan_tool_results: bool = true,
    synthetic_missing_result_json: string = "{\"error\":\"Tool result missing from conversation history\"}",
}

pub struct MessageNormalizationStats {
    input_message_count: usize = 0,
    output_message_count: usize = 0,
    merged_text_parts: usize = 0,
    merged_reasoning_parts: usize = 0,
    removed_empty_parts: usize = 0,
    deduplicated_tool_calls: usize = 0,
    synthesized_tool_results: usize = 0,
    dropped_orphan_tool_results: usize = 0,
}

pub struct NormalizedMessagesResult {
    messages: []const CoreMessage = [],
    stats: MessageNormalizationStats = MessageNormalizationStats{},
    warnings: []const CallWarning = [],
}

struct ExpectedToolCall {
    call_id: string,
    tool_name: string,
    fulfilled: bool = false,
}

fn concatTwoStrings(allocator: std.mem.Allocator, a: string, b: string): !string {
    let buf = try unsafe { allocator.alloc(u8, a.len + b.len) };
    std.mem.copyForwards(u8, buf[0..a.len], a);
    std.mem.copyForwards(u8, buf[a.len..], b);
    return buf;
}

fn normalizeMessageParts(
    allocator: std.mem.Allocator,
    msg: CoreMessage,
    opts: MessageNormalizationOptions,
    stats: *MessageNormalizationStats
): !CoreMessage {
    if (msg.parts.len == 0) return msg;

    let out_parts = std.ArrayListUnmanaged(ContentPart).empty;
    errdefer out_parts.deinit(allocator);
    let seen_call_ids = ManagedVec<string>.init(allocator);

    for (part of msg.parts) {
        if (opts.strip_empty_text_parts && part.kind == .Text && part.text.len == 0) {
            stats.removed_empty_parts += 1;
            continue;
        }
        if (opts.deduplicate_tool_calls && part.kind == .ToolCall && part.tool_call_id.len > 0) {
            let dup = false;
            for (cid of seen_call_ids.items) {
                if (strEq(cid, part.tool_call_id)) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                stats.deduplicated_tool_calls += 1;
                continue;
            }
            try seen_call_ids.push(part.tool_call_id);
        }

        // Merge adjacent text parts on assistant messages
        if (opts.merge_adjacent_assistant_text && msg.role == .Assistant && part.kind == .Text && out_parts.items.len > 0) {
            let last_idx = out_parts.items.len - 1;
            if (out_parts.items[last_idx].kind == .Text) {
                out_parts.items[last_idx].text = try concatTwoStrings(allocator, out_parts.items[last_idx].text, part.text);
                stats.merged_text_parts += 1;
                continue;
            }
        }

        // Merge adjacent reasoning parts
        if (opts.merge_adjacent_reasoning && msg.role == .Assistant && part.kind == .Reasoning && out_parts.items.len > 0) {
            let last_idx = out_parts.items.len - 1;
            if (out_parts.items[last_idx].kind == .Reasoning && strEq(out_parts.items[last_idx].signature, part.signature)) {
                out_parts.items[last_idx].text = try concatTwoStrings(allocator, out_parts.items[last_idx].text, part.text);
                stats.merged_reasoning_parts += 1;
                continue;
            }
        }

        try out_parts.append(allocator, part);
    }

    return CoreMessage{
        role: msg.role,
        content_text: msg.content_text,
        parts: try out_parts.toOwnedSlice(allocator),
        provider_options: msg.provider_options,
    };
}

fn flushMissingToolResults(
    allocator: std.mem.Allocator,
    out_msgs: *std.ArrayListUnmanaged(CoreMessage),
    pending: *std.ArrayListUnmanaged(ExpectedToolCall),
    opts: MessageNormalizationOptions,
    stats: *MessageNormalizationStats,
    warnings: *std.ArrayListUnmanaged(CallWarning)
): !void {
    if (pending.items.len == 0) return;

    let synth_parts = std.ArrayListUnmanaged(ContentPart).empty;
    errdefer synth_parts.deinit(allocator);

    for (exp of pending.items) {
        if (!exp.fulfilled) {
            if (opts.synthesize_missing_tool_results) {
                try synth_parts.append(allocator, ContentPart{
                    kind: .ToolResult,
                    tool_call_id: exp.call_id,
                    tool_name: exp.tool_name,
                    tool_output_json: opts.synthetic_missing_result_json,
                    is_error: true,
                });
                stats.synthesized_tool_results += 1;
            }
            try warnings.append(allocator, CallWarning.other("Detected orphan tool call without matching tool result"));
        }
    }

    if (synth_parts.items.len > 0) {
        try out_msgs.append(allocator, CoreMessage{
            role: .Tool,
            parts: try synth_parts.toOwnedSlice(allocator),
        });
    } else {
        synth_parts.deinit(allocator);
    }
    pending.clearRetainingCapacity();
}

pub fn normalizeResponseMessages(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage,
    opts: MessageNormalizationOptions
): !NormalizedMessagesResult {
    let out = std.ArrayListUnmanaged(CoreMessage).empty;
    errdefer out.deinit(allocator);
    let warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer warnings.deinit(allocator);
    let pending_calls = std.ArrayListUnmanaged(ExpectedToolCall).empty;
    defer pending_calls.deinit(allocator);

    let stats = MessageNormalizationStats{
        input_message_count: messages.len,
    };

    for (raw_msg of messages) {
        let msg = try normalizeMessageParts(allocator, raw_msg, opts, &stats);

        if (msg.role == .Tool) {
            if (msg.parts.len > 0) {
                let kept_parts = std.ArrayListUnmanaged(ContentPart).empty;
                errdefer kept_parts.deinit(allocator);
                for (p of msg.parts) {
                    if (p.kind == .ToolResult) {
                        let matched = false;
                        let pi: usize = 0;
                        while (pi < pending_calls.items.len) {
                            if (strEq(pending_calls.items[pi].call_id, p.tool_call_id)) {
                                pending_calls.items[pi].fulfilled = true;
                                matched = true;
                                break;
                            }
                            pi += 1;
                        }
                        if (!matched && opts.drop_orphan_tool_results) {
                            stats.dropped_orphan_tool_results += 1;
                            try warnings.append(allocator, CallWarning.other("Dropped orphan tool result with no matching tool call"));
                            continue;
                        }
                    }
                    try kept_parts.append(allocator, p);
                }
                if (kept_parts.items.len > 0) {
                    try out.append(allocator, CoreMessage{
                        role: .Tool,
                        content_text: msg.content_text,
                        parts: try kept_parts.toOwnedSlice(allocator),
                        provider_options: msg.provider_options,
                    });
                } else {
                    kept_parts.deinit(allocator);
                }
            } else {
                try out.append(allocator, msg);
            }
            continue;
        }

        // Non-tool message arrived: flush any unfulfilled tool calls from prior assistant turn
        if (pending_calls.items.len > 0) {
            try flushMissingToolResults(allocator, &out, &pending_calls, opts, &stats, &warnings);
        }

        // Merge consecutive assistant messages that contain only plain text
        if (opts.merge_adjacent_assistant_text && msg.role == .Assistant && out.items.len > 0) {
            let last_idx = out.items.len - 1;
            let prev = out.items[last_idx];
            if (prev.role == .Assistant && prev.parts.len == 0 && msg.parts.len == 0) {
                out.items[last_idx].content_text = try concatTwoStrings(allocator, prev.content_text, msg.content_text);
                stats.merged_text_parts += 1;
                continue;
            }
        }

        if (msg.role == .Assistant) {
            for (p of msg.parts) {
                if (p.kind == .ToolCall && p.tool_call_id.len > 0) {
                    try pending_calls.append(allocator, ExpectedToolCall{
                        call_id: p.tool_call_id,
                        tool_name: p.tool_name,
                        fulfilled: false,
                    });
                }
            }
        }

        try out.append(allocator, msg);
    }

    // Flush any trailing unfulfilled tool calls at end of conversation
    if (pending_calls.items.len > 0) {
        try flushMissingToolResults(allocator, &out, &pending_calls, opts, &stats, &warnings);
    }

    stats.output_message_count = out.items.len;
    return NormalizedMessagesResult{
        messages: try out.toOwnedSlice(allocator),
        stats: stats,
        warnings: try warnings.toOwnedSlice(allocator),
    };
}

// ============================================================================
// SECTION 3: Prompt Cache Breakpoint Injector (Anthropic / OpenAI / Gemini)
// ============================================================================

pub enum CacheProviderKind {
    Anthropic,
    OpenAI,
    GoogleGemini,
}

pub fn cacheProviderName(p: CacheProviderKind): string {
    switch (p) {
        .Anthropic => return "anthropic",
        .OpenAI => return "openai",
        .GoogleGemini => return "google",
    }
}

pub enum CacheTtlKind {
    Default,
    FiveMinutes,
    OneHour,
}

pub fn cacheTtlName(t: CacheTtlKind): string {
    switch (t) {
        .Default => return "default",
        .FiveMinutes => return "5m",
        .OneHour => return "1h",
    }
}

pub enum CacheBreakpointPlacement {
    SystemPrompt,
    ToolDefinitions,
    ConversationPrefix,
    LastUserMessage,
}

pub struct CacheBreakpoint {
    placement: CacheBreakpointPlacement = .ConversationPrefix,
    provider: CacheProviderKind = .Anthropic,
    message_index: usize? = null,
    estimated_prefix_tokens: u64 = 0,
    ttl: CacheTtlKind = .FiveMinutes,
}

pub struct CacheInjectionOptions {
    provider: CacheProviderKind = .Anthropic,
    ttl: CacheTtlKind = .FiveMinutes,
    min_tokens_threshold: u64 = 1024,
    max_breakpoints: usize = 4,
    cache_system_prompt: bool = true,
    cache_tools: bool = true,
    cache_conversation_prefix: bool = true,
    lookback_turns: usize = 2,
}

pub struct CacheInjectionResult {
    messages: []const CoreMessage = [],
    breakpoints: []const CacheBreakpoint = [],
    total_cacheable_tokens: u64 = 0,
    warnings: []const CallWarning = [],
}

fn attachAnthropicCacheControl(
    allocator: std.mem.Allocator,
    existing: ProviderMetadata,
    ttl: CacheTtlKind
): !ProviderMetadata {
    let cc_entries = std.ArrayListUnmanaged(JSONEntry).empty;
    errdefer cc_entries.deinit(allocator);
    try cc_entries.append(allocator, JSONEntry{ key: "type", value: JSONValue.fromString("ephemeral") });
    if (ttl == .OneHour) {
        try cc_entries.append(allocator, JSONEntry{ key: "ttl", value: JSONValue.fromString("1h") });
    } else if (ttl == .FiveMinutes) {
        try cc_entries.append(allocator, JSONEntry{ key: "ttl", value: JSONValue.fromString("5m") });
    }

    let anth_e = try unsafe { allocator.alloc(JSONEntry, 1) };
    anth_e[0] = JSONEntry{ key: "cacheControl", value: JSONValue.fromObject(try cc_entries.toOwnedSlice(allocator)) };

    let new_entries = std.ArrayListUnmanaged(ProviderMetadataEntry).empty;
    errdefer new_entries.deinit(allocator);
    let replaced = false;
    for (e of existing.entries) {
        if (strEq(e.provider, "anthropic")) {
            try new_entries.append(allocator, ProviderMetadataEntry{
                provider: "anthropic",
                data: JSONValue.fromObject(anth_e),
            });
            replaced = true;
        } else {
            try new_entries.append(allocator, e);
        }
    }
    if (!replaced) {
        try new_entries.append(allocator, ProviderMetadataEntry{
            provider: "anthropic",
            data: JSONValue.fromObject(anth_e),
        });
    }
    return ProviderMetadata{ entries: try new_entries.toOwnedSlice(allocator) };
}

fn attachGeminiCacheHint(
    allocator: std.mem.Allocator,
    existing: ProviderMetadata,
    ttl: CacheTtlKind
): !ProviderMetadata {
    let ttl_secs: i64 = if (ttl == .OneHour) 3600 else 300;
    let g_e = try unsafe { allocator.alloc(JSONEntry, 2) };
    g_e[0] = JSONEntry{ key: "cachedContent", value: JSONValue.fromBool(true) };
    g_e[1] = JSONEntry{ key: "ttlSeconds", value: JSONValue.fromInt(ttl_secs) };

    let new_entries = std.ArrayListUnmanaged(ProviderMetadataEntry).empty;
    errdefer new_entries.deinit(allocator);
    for (e of existing.entries) {
        if (!strEq(e.provider, "google")) {
            try new_entries.append(allocator, e);
        }
    }
    try new_entries.append(allocator, ProviderMetadataEntry{
        provider: "google",
        data: JSONValue.fromObject(g_e),
    });
    return ProviderMetadata{ entries: try new_entries.toOwnedSlice(allocator) };
}

pub fn injectPromptCacheBreakpoints(
    allocator: std.mem.Allocator,
    messages: []const CoreMessage,
    system_prompt: string,
    tool_tokens_estimate: u64,
    opts: CacheInjectionOptions
): !CacheInjectionResult {
    let out_msgs = try unsafe { allocator.alloc(CoreMessage, messages.len) };
    let i: usize = 0;
    while (i < messages.len) {
        out_msgs[i] = messages[i];
        i += 1;
    }

    let bps = std.ArrayListUnmanaged(CacheBreakpoint).empty;
    errdefer bps.deinit(allocator);
    let warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer warnings.deinit(allocator);

    let effective_max = if (opts.provider == .Anthropic && opts.max_breakpoints > 4) 4 else opts.max_breakpoints;
    let effective_min = if (opts.min_tokens_threshold > 0) opts.min_tokens_threshold
    else if (opts.provider == .GoogleGemini) 2048
    else 1024;

    let running_tokens: u64 = 0;
    let total_cacheable: u64 = 0;

    // 1. System prompt breakpoint
    if (system_prompt.len > 0) {
        running_tokens += estimateTokens(system_prompt);
        if (opts.cache_system_prompt && running_tokens >= effective_min && bps.items.len < effective_max) {
            try bps.append(allocator, CacheBreakpoint{
                placement: .SystemPrompt,
                provider: opts.provider,
                message_index: null,
                estimated_prefix_tokens: running_tokens,
                ttl: opts.ttl,
            });
            total_cacheable = running_tokens;
        }
    }

    // 2. Tool definitions breakpoint
    if (tool_tokens_estimate > 0) {
        running_tokens += tool_tokens_estimate;
        if (opts.cache_tools && running_tokens >= effective_min && bps.items.len < effective_max) {
            try bps.append(allocator, CacheBreakpoint{
                placement: .ToolDefinitions,
                provider: opts.provider,
                message_index: null,
                estimated_prefix_tokens: running_tokens,
                ttl: opts.ttl,
            });
            total_cacheable = running_tokens;
        }
    }

    // 3. Compute cumulative tokens per message
    let cum_tokens = try unsafe { allocator.alloc(u64, out_msgs.len) };
    defer { unsafe { allocator.free(cum_tokens); } }
    i = 0;
    while (i < out_msgs.len) {
        running_tokens += out_msgs[i].estimateTokenCount();
        cum_tokens[i] = running_tokens;
        i += 1;
    }

    // 4. Inject conversation history breakpoints on recent user/system turns
    if (opts.cache_conversation_prefix && out_msgs.len > 0 && bps.items.len < effective_max) {
        let injected_turns: usize = 0;
        let idx = out_msgs.len;
        while (idx > 0 && bps.items.len < effective_max && injected_turns < opts.lookback_turns) {
            idx -= 1;
            let role = out_msgs[idx].role;
            if (role != .User && role != .System) continue;
            if (cum_tokens[idx] < effective_min) continue;

            if (opts.provider == .Anthropic) {
                out_msgs[idx].provider_options = try attachAnthropicCacheControl(allocator, out_msgs[idx].provider_options, opts.ttl);
            } else if (opts.provider == .GoogleGemini) {
                out_msgs[idx].provider_options = try attachGeminiCacheHint(allocator, out_msgs[idx].provider_options, opts.ttl);
            }

            let placement: CacheBreakpointPlacement = if (injected_turns == 0) .LastUserMessage else .ConversationPrefix;
            let aligned_tokens = if (opts.provider == .OpenAI) (cum_tokens[idx] / 128) * 128 else cum_tokens[idx];

            try bps.append(allocator, CacheBreakpoint{
                placement: placement,
                provider: opts.provider,
                message_index: idx,
                estimated_prefix_tokens: aligned_tokens,
                ttl: opts.ttl,
            });
            if (aligned_tokens > total_cacheable) total_cacheable = aligned_tokens;
            injected_turns += 1;
        }
    }

    if (bps.items.len == 0 && running_tokens > 0) {
        try warnings.append(allocator, CallWarning.other("Prompt token count below provider cache minimum threshold; no breakpoints injected"));
    }

    return CacheInjectionResult{
        messages: out_msgs,
        breakpoints: try bps.toOwnedSlice(allocator),
        total_cacheable_tokens: total_cacheable,
        warnings: try warnings.toOwnedSlice(allocator),
    };
}

// ============================================================================
// SECTION 4: Multi-Step Usage & Cost Projector (StepBudgetProjector)
// ============================================================================

pub struct ModelPricingRates {
    input_per_million_usd: f64 = 3.0,
    output_per_million_usd: f64 = 15.0,
    cached_input_per_million_usd: f64 = 0.3,
    cache_write_per_million_usd: f64 = 3.75,
    reasoning_per_million_usd: f64 = 15.0,

    pub fn computeCostUsd(usage: LanguageModelUsage): f64 {
        let cached_in = usage.input_details.cache_read_tokens;
        let write_in = usage.input_details.cache_write_tokens;
        let regular_in = if (usage.input_tokens > cached_in + write_in)
            usage.input_tokens - cached_in - write_in
        else
            usage.input_details.no_cache_tokens;

        let reasoning_out = usage.output_details.reasoning_tokens;
        let regular_out = if (usage.output_tokens > reasoning_out)
            usage.output_tokens - reasoning_out
        else
            0;

        let c_in = (@as(f64, @floatFromInt(regular_in)) / 1_000_000.0) * _.input_per_million_usd;
        let c_cache_read = (@as(f64, @floatFromInt(cached_in)) / 1_000_000.0) * _.cached_input_per_million_usd;
        let c_cache_write = (@as(f64, @floatFromInt(write_in)) / 1_000_000.0) * _.cache_write_per_million_usd;
        let c_out = (@as(f64, @floatFromInt(regular_out)) / 1_000_000.0) * _.output_per_million_usd;
        let c_reason = (@as(f64, @floatFromInt(reasoning_out)) / 1_000_000.0) * _.reasoning_per_million_usd;
        return c_in + c_cache_read + c_cache_write + c_out + c_reason;
    }
}

pub struct StepBudgetLimits {
    max_steps: usize = 10,
    max_total_tokens: u64? = null,
    max_input_tokens: u64? = null,
    max_output_tokens: u64? = null,
    max_cost_usd: f64? = null,
    context_window_tokens: u64 = 128000,
    warn_at_ratio: f64 = 0.85,
}

pub struct StepUsageSample {
    step_number: usize = 0,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    duration_ms: i64 = 0,
    cost_usd: f64 = 0.0,
}

pub struct BudgetProjection {
    steps_completed: usize = 0,
    steps_remaining_by_limit: usize = 0,
    estimated_remaining_steps_by_tokens: usize? = null,
    estimated_remaining_steps_by_cost: usize? = null,
    projected_next_step_tokens: u64 = 0,
    projected_next_step_cost_usd: f64 = 0.0,
    total_tokens_used: u64 = 0,
    total_cost_usd: f64 = 0.0,
    remaining_token_budget: u64? = null,
    remaining_cost_usd: f64? = null,
    context_utilization_ratio: f64 = 0.0,
    should_stop: bool = false,
    stop_reason: string = "",
    warning_message: string = "",
}

pub struct StepBudgetProjector {
    rates: ModelPricingRates = ModelPricingRates{},
    limits: StepBudgetLimits = StepBudgetLimits{},
    samples: std.ArrayListUnmanaged(StepUsageSample) = std.ArrayListUnmanaged(StepUsageSample).empty,
    cumulative_usage: LanguageModelUsage = LanguageModelUsage.zero(),
    cumulative_cost_usd: f64 = 0.0,
    last_step_input_tokens: u64 = 0,

    pub static fn init(rates: ModelPricingRates, limits: StepBudgetLimits): StepBudgetProjector {
        return StepBudgetProjector{
            rates: rates,
            limits: limits,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.samples.deinit(allocator);
    }

    pub fn recordStep(
        *_,
        allocator: std.mem.Allocator,
        step_number: usize,
        usage: LanguageModelUsage,
        duration_ms: i64
    ): !StepUsageSample {
        let cost = _.rates.computeCostUsd(usage);
        let sample = StepUsageSample{
            step_number: step_number,
            usage: usage,
            duration_ms: duration_ms,
            cost_usd: cost,
        };
        try _.samples.append(allocator, sample);
        _.cumulative_usage = addLanguageModelUsage(_.cumulative_usage, usage);
        _.cumulative_cost_usd += cost;
        _.last_step_input_tokens = usage.input_tokens;
        return sample;
    }

    pub fn avgTokensPerStep(): u64 {
        if (_.samples.items.len == 0) return 0;
        let n: u64 = @intCast(_.samples.items.len);
        return _.cumulative_usage.total_tokens / n;
    }

    pub fn avgCostPerStepUsd(): f64 {
        if (_.samples.items.len == 0) return 0.0;
        let n_f: f64 = @floatFromInt(_.samples.items.len);
        return _.cumulative_cost_usd / n_f;
    }

    pub fn projectNextStep(): BudgetProjection {
        let completed = _.samples.items.len;
        let steps_left = if (_.limits.max_steps > completed) _.limits.max_steps - completed else 0;
        let avg_tok = _.avgTokensPerStep();
        let avg_cost = _.avgCostPerStepUsd();

        // Account for context growth across multi-step tool loops (~15% growth per step)
        let next_tok: u64 = if (avg_tok > 0) avg_tok + (avg_tok / 7) else 0;
        let next_cost: f64 = if (avg_cost > 0.0) avg_cost * 1.15 else 0.0;

        let rem_tok: u64? = null;
        let est_steps_tok: usize? = null;
        let should_stop = false;
        let stop_reason = "";
        let warning_msg = "";

        if (completed >= _.limits.max_steps) {
            should_stop = true;
            stop_reason = "Reached maximum step limit";
        }

        if (max_t := _.limits.max_total_tokens) {
            if (_.cumulative_usage.total_tokens >= max_t) {
                rem_tok = 0;
                est_steps_tok = 0;
                should_stop = true;
                if (stop_reason.len == 0) stop_reason = "Exceeded max_total_tokens budget";
            } else {
                let left = max_t - _.cumulative_usage.total_tokens;
                rem_tok = left;
                if (next_tok > 0) {
                    est_steps_tok = @intCast(left / next_tok);
                }
                let ratio = @as(f64, @floatFromInt(_.cumulative_usage.total_tokens)) / @as(f64, @floatFromInt(max_t));
                if (ratio >= _.limits.warn_at_ratio && warning_msg.len == 0) {
                    warning_msg = "Approaching max_total_tokens budget threshold";
                }
            }
        }

        if (max_in := _.limits.max_input_tokens) {
            if (_.cumulative_usage.input_tokens >= max_in) {
                should_stop = true;
                if (stop_reason.len == 0) stop_reason = "Exceeded max_input_tokens budget";
            }
        }

        if (max_out := _.limits.max_output_tokens) {
            if (_.cumulative_usage.output_tokens >= max_out) {
                should_stop = true;
                if (stop_reason.len == 0) stop_reason = "Exceeded max_output_tokens budget";
            }
        }

        let rem_cost: f64? = null;
        let est_steps_cost: usize? = null;
        if (max_c := _.limits.max_cost_usd) {
            if (_.cumulative_cost_usd >= max_c) {
                rem_cost = 0.0;
                est_steps_cost = 0;
                should_stop = true;
                if (stop_reason.len == 0) stop_reason = "Exceeded max_cost_usd budget";
            } else {
                let left_c = max_c - _.cumulative_cost_usd;
                rem_cost = left_c;
                if (next_cost > 0.0) {
                    let s_u64: u64 = @intFromFloat(left_c / next_cost);
                    est_steps_cost = @intCast(s_u64);
                }
                if (max_c > 0.0 && (_.cumulative_cost_usd / max_c) >= _.limits.warn_at_ratio && warning_msg.len == 0) {
                    warning_msg = "Approaching max_cost_usd budget threshold";
                }
            }
        }

        let ctx_ratio: f64 = 0.0;
        if (_.limits.context_window_tokens > 0 && _.last_step_input_tokens > 0) {
            ctx_ratio = @as(f64, @floatFromInt(_.last_step_input_tokens)) / @as(f64, @floatFromInt(_.limits.context_window_tokens));
            if (ctx_ratio >= _.limits.warn_at_ratio && warning_msg.len == 0) {
                warning_msg = "Context window utilization exceeded warning threshold";
            }
        }

        return BudgetProjection{
            steps_completed: completed,
            steps_remaining_by_limit: steps_left,
            estimated_remaining_steps_by_tokens: est_steps_tok,
            estimated_remaining_steps_by_cost: est_steps_cost,
            projected_next_step_tokens: next_tok,
            projected_next_step_cost_usd: next_cost,
            total_tokens_used: _.cumulative_usage.total_tokens,
            total_cost_usd: _.cumulative_cost_usd,
            remaining_token_budget: rem_tok,
            remaining_cost_usd: rem_cost,
            context_utilization_ratio: ctx_ratio,
            should_stop: should_stop,
            stop_reason: stop_reason,
            warning_message: warning_msg,
        };
    }

    pub fn canAffordNextStep(): bool {
        let proj = _.projectNextStep();
        if (proj.should_stop) return false;
        if (rt := proj.remaining_token_budget) {
            if (proj.projected_next_step_tokens > 0 && rt < proj.projected_next_step_tokens) return false;
        }
        if (rc := proj.remaining_cost_usd) {
            if (proj.projected_next_step_cost_usd > 0.0 && rc < proj.projected_next_step_cost_usd) return false;
        }
        return true;
    }

    pub fn toJsonReport(allocator: std.mem.Allocator): !string {
        let proj = _.projectNextStep();
        let entries = try unsafe { allocator.alloc(JSONEntry, 7) };
        entries[0] = JSONEntry{ key: "stepsCompleted", value: JSONValue.fromInt(@intCast(proj.steps_completed)) };
        entries[1] = JSONEntry{ key: "stepsRemaining", value: JSONValue.fromInt(@intCast(proj.steps_remaining_by_limit)) };
        entries[2] = JSONEntry{ key: "totalTokensUsed", value: JSONValue.fromInt(@intCast(proj.total_tokens_used)) };
        entries[3] = JSONEntry{ key: "totalCostUsd", value: JSONValue.fromFloat(proj.total_cost_usd) };
        entries[4] = JSONEntry{ key: "contextUtilization", value: JSONValue.fromFloat(proj.context_utilization_ratio) };
        entries[5] = JSONEntry{ key: "shouldStop", value: JSONValue.fromBool(proj.should_stop) };
        entries[6] = JSONEntry{ key: "stopReason", value: JSONValue.fromString(proj.stop_reason) };
        return try stringifyJson(allocator, JSONValue.fromObject(entries));
    }
}

// ============================================================================
// SECTION 5: Tool Call Argument Sanitizer & Fallback Parser
// ============================================================================

pub enum SanitizeStatus {
    ValidAsIs,
    EmptyDefault,
    Repaired,
    FallbackWrapped,
    Unrecoverable,
}

pub fn sanitizeStatusName(s: SanitizeStatus): string {
    switch (s) {
        .ValidAsIs => return "valid_as_is",
        .EmptyDefault => return "empty_default",
        .Repaired => return "repaired",
        .FallbackWrapped => return "fallback_wrapped",
        .Unrecoverable => return "unrecoverable",
    }
}

pub struct SanitizedToolArguments {
    raw_input: string = "",
    sanitized_json: string = "{}",
    parsed_value: JSONValue = JSONValue.nil(),
    status: SanitizeStatus = .EmptyDefault,
    repairs_applied: usize = 0,
    was_repaired: bool = false,
    error_message: string = "",
}

fn isJsonIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_' || c == '$';
}

fn extractOutermostJsonObject(s: string): string {
    let first_brace = std.mem.indexOfScalar(u8, s, '{') orelse return s;
    let last_brace = std.mem.lastIndexOfScalar(u8, s, '}') orelse return s[first_brace..];
    if (last_brace >= first_brace) {
        return s[first_brace .. last_brace + 1];
    }
    return s[first_brace..];
}

fn repairSingleQuotesAndLiterals(
    allocator: std.mem.Allocator,
    input: string,
    repairs: *usize
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let in_double = false;
    let in_single = false;
    let escaped = false;
    let i: usize = 0;

    while (i < input.len) {
        let c = input[i];
        if (escaped) {
            try out.append(allocator, c);
            escaped = false;
            i += 1;
            continue;
        }
        if (in_double) {
            if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_double = false;
            }
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (in_single) {
            if (c == '\\') {
                escaped = true;
                try out.append(allocator, c);
            } else if (c == '\'') {
                in_single = false;
                try out.append(allocator, '"');
            } else if (c == '"') {
                try out.appendSlice(allocator, "\\\"");
            } else {
                try out.append(allocator, c);
            }
            i += 1;
            continue;
        }

        if (c == '"') {
            in_double = true;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '\'') {
            in_single = true;
            repairs.* += 1;
            try out.append(allocator, '"');
            i += 1;
            continue;
        }

        // Replace Python/JS literals True/False/None/undefined outside strings
        if (isJsonIdentChar(c)) {
            let start = i;
            while (i < input.len && isJsonIdentChar(input[i])) {
                i += 1;
            }
            let word = input[start..i];
            if (strEq(word, "True")) {
                try out.appendSlice(allocator, "true");
                repairs.* += 1;
            } else if (strEq(word, "False")) {
                try out.appendSlice(allocator, "false");
                repairs.* += 1;
            } else if (strEq(word, "None") || strEq(word, "undefined")) {
                try out.appendSlice(allocator, "null");
                repairs.* += 1;
            } else {
                // Check if this is an unquoted object key (followed by optional whitespace + ':')
                let k = i;
                while (k < input.len && (input[k] == ' ' || input[k] == '\t' || input[k] == '\n' || input[k] == '\r')) {
                    k += 1;
                }
                let is_key = (k < input.len && input[k] == ':') &&
                    !strEq(word, "true") && !strEq(word, "false") && !strEq(word, "null");
                if (is_key && word.len > 0 && !(word[0] >= '0' && word[0] <= '9')) {
                    try out.append(allocator, '"');
                    try out.appendSlice(allocator, word);
                    try out.append(allocator, '"');
                    repairs.* += 1;
                } else {
                    try out.appendSlice(allocator, word);
                }
            }
            continue;
        }

        try out.append(allocator, c);
        i += 1;
    }

    if (in_double || in_single) {
        try out.append(allocator, '"');
        repairs.* += 1;
    }

    return try out.toOwnedSlice(allocator);
}

fn stripTrailingCommasAndBalance(
    allocator: std.mem.Allocator,
    input: string,
    repairs: *usize
): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let stack = OwnedBytes.init(allocator);

    let in_str = false;
    let escaped = false;
    let i: usize = 0;

    while (i < input.len) {
        let c = input[i];
        if (in_str) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_str = false;
            }
            try out.append(allocator, c);
            i += 1;
            continue;
        }

        if (c == '"') {
            in_str = true;
            try out.append(allocator, c);
            i += 1;
            continue;
        }

        // Skip trailing commas before '}' or ']'
        if (c == ',') {
            let k = i + 1;
            while (k < input.len && (input[k] == ' ' || input[k] == '\t' || input[k] == '\n' || input[k] == '\r')) {
                k += 1;
            }
            if (k >= input.len || input[k] == '}' || input[k] == ']') {
                repairs.* += 1;
                i += 1;
                continue;
            }
        }

        if (c == '{') {
            try stack.appendByte('}');
        } else if (c == '[') {
            try stack.appendByte(']');
        } else if (c == '}' || c == ']') {
            if (stack.items.len > 0 && stack.items[stack.items.len - 1] == c) {
                * = stack.pop();
            }
        }

        try out.append(allocator, c);
        i += 1;
    }

    if (in_str) {
        try out.append(allocator, '"');
        repairs.* += 1;
    }

    // Close any unclosed containers in reverse order
    while (stack.items.len > 0) {
        if (closer := stack.pop()) {
            try out.append(allocator, closer);
            repairs.* += 1;
        }
    }

    return try out.toOwnedSlice(allocator);
}

pub fn sanitizeToolArgumentsJson(
    allocator: std.mem.Allocator,
    raw: string
): !SanitizedToolArguments {
    let trimmed = trimWhitespace(raw);
    if (trimmed.len == 0) {
        let empty_obj = try parseJson(allocator, "{}");
        return SanitizedToolArguments{
            raw_input: raw,
            sanitized_json: "{}",
            parsed_value: empty_obj,
            status: .EmptyDefault,
            repairs_applied: 0,
            was_repaired: false,
        };
    }

    // Fast path: already valid JSON object
    let fast_parsed: JSONValue? = parseJson(allocator, trimmed) catch null;
    if (parsed := fast_parsed) {
        if (parsed.isObject()) {
            return SanitizedToolArguments{
                raw_input: raw,
                sanitized_json: trimmed,
                parsed_value: parsed,
                status: .ValidAsIs,
                repairs_applied: 0,
                was_repaired: false,
            };
        }
    }

    let repairs: usize = 0;

    // Step 1: strip markdown code fences
    let stripped = stripMarkdownCodeFence(trimmed);
    if (stripped.len != trimmed.len) repairs += 1;

    // Step 2: extract outermost JSON object if surrounded by prose
    let extracted = extractOutermostJsonObject(trimWhitespace(stripped));
    if (extracted.len != trimWhitespace(stripped).len) repairs += 1;

    let ext_parsed: JSONValue? = parseJson(allocator, extracted) catch null;
    if (parsed := ext_parsed) {
        if (parsed.isObject()) {
            let canon = try stringifyJson(allocator, parsed);
            return SanitizedToolArguments{
                raw_input: raw,
                sanitized_json: canon,
                parsed_value: parsed,
                status: .Repaired,
                repairs_applied: if (repairs > 0) repairs else 1,
                was_repaired: true,
            };
        }
    }

    // Step 3: repair single quotes, Python/JS literals, unquoted keys
    let pass1 = try repairSingleQuotesAndLiterals(allocator, extracted, &repairs);
    defer { unsafe { allocator.free(pass1); } }

    // Step 4: strip trailing commas and close truncated braces/brackets
    let pass2 = try stripTrailingCommasAndBalance(allocator, pass1, &repairs);

    let pass2_parsed: JSONValue? = parseJson(allocator, pass2) catch null;
    if (parsed := pass2_parsed) {
        let canon = try stringifyJson(allocator, parsed);
        unsafe { allocator.free(pass2); }
        return SanitizedToolArguments{
            raw_input: raw,
            sanitized_json: canon,
            parsed_value: parsed,
            status: .Repaired,
            repairs_applied: if (repairs > 0) repairs else 1,
            was_repaired: true,
        };
    }
    unsafe { allocator.free(pass2); }

    // Step 5: Fallback wrap raw payload into {"_raw": "..."} so tool execution can inspect it
    let wrap_e = try unsafe { allocator.alloc(JSONEntry, 1) };
    wrap_e[0] = JSONEntry{ key: "_raw", value: JSONValue.fromString(trimmed) };
    let wrap_val = JSONValue.fromObject(wrap_e);
    let wrap_json = try stringifyJson(allocator, wrap_val);

    return SanitizedToolArguments{
        raw_input: raw,
        sanitized_json: wrap_json,
        parsed_value: wrap_val,
        status: .FallbackWrapped,
        repairs_applied: repairs + 1,
        was_repaired: true,
        error_message: "Tool arguments could not be parsed as JSON; wrapped under _raw",
    };
}

pub fn findMissingRequiredToolArgs(
    allocator: std.mem.Allocator,
    args_obj: JSONValue,
    required_keys: []const string
): ![]const string {
    let missing = std.ArrayListUnmanaged(string).empty;
    errdefer missing.deinit(allocator);

    if (!args_obj.isObject()) {
        for (k of required_keys) {
            try missing.append(allocator, k);
        }
        return try missing.toOwnedSlice(allocator);
    }

    for (k of required_keys) {
        if (val := args_obj.getField(k)) {
            if (val.isNull()) {
                try missing.append(allocator, k);
            }
        } else {
            try missing.append(allocator, k);
        }
    }
    return try missing.toOwnedSlice(allocator);
}

pub fn coerceToolArgBool(val: JSONValue): bool? {
    if (b := val.asBool()) return b;
    if (n := val.asInt()) return n != 0;
    if (s := val.asString()) {
        let t = trimWhitespace(s);
        if (eqlIgnoreCase(t, "true") || strEq(t, "1") || eqlIgnoreCase(t, "yes")) return true;
        if (eqlIgnoreCase(t, "false") || strEq(t, "0") || eqlIgnoreCase(t, "no")) return false;
    }
    return null;
}

pub fn coerceToolArgInt(val: JSONValue): i64? {
    if (n := val.asInt()) return n;
    if (s := val.asString()) {
        let t = trimWhitespace(s);
        let parsed: i64? = std.fmt.parseInt(i64, t, 10) catch null;
        return parsed;
    }
    return null;
}

pub fn coerceToolArgFloat(val: JSONValue): f64? {
    if (f := val.asFloat()) return f;
    if (s := val.asString()) {
        let t = trimWhitespace(s);
        let parsed: f64? = std.fmt.parseFloat(f64, t) catch null;
        return parsed;
    }
    return null;
}

pub struct ToolArgSanitizeBatchStats {
    total: usize = 0,
    valid_as_is: usize = 0,
    repaired: usize = 0,
    fallback_wrapped: usize = 0,
    empty_default: usize = 0,
}

pub struct ToolArgSanitizeBatchResult {
    items: []const SanitizedToolArguments = [],
    stats: ToolArgSanitizeBatchStats = ToolArgSanitizeBatchStats{},
}

pub fn sanitizeToolArgumentsBatch(
    allocator: std.mem.Allocator,
    raw_inputs: []const string
): !ToolArgSanitizeBatchResult {
    let items = std.ArrayListUnmanaged(SanitizedToolArguments).empty;
    errdefer items.deinit(allocator);
    let stats = ToolArgSanitizeBatchStats{ total: raw_inputs.len };

    for (raw of raw_inputs) {
        let res = try sanitizeToolArgumentsJson(allocator, raw);
        switch (res.status) {
            .ValidAsIs => stats.valid_as_is += 1,
            .EmptyDefault => stats.empty_default += 1,
            .Repaired => stats.repaired += 1,
            .FallbackWrapped => stats.fallback_wrapped += 1,
            .Unrecoverable => {},
        }
        try items.append(allocator, res);
    }

    return ToolArgSanitizeBatchResult{
        items: try items.toOwnedSlice(allocator),
        stats: stats,
    };
}

// DeepSeek (V3 / R1) & xAI (Grok) Wire Codecs:
//   1. DeepSeek V3 / R1 chat request serializer (prefix-completion, tools, response_format)
//   2. DeepSeek FIM (Fill-in-the-Middle) request serializer & response parser
//   3. DeepSeek chat response parser (reasoning_content + prompt_cache_hit/miss_tokens) & SSE stream parser
//   4. xAI Grok chat request serializer with Live Search (SearchParameters, SearchSource) & reasoning_effort
//   5. xAI Grok deferred completion submission & polling codec
//   6. xAI Grok chat response parser, SSE stream parser & citation extraction
// Pure data transformation bridging DeepSeek / xAI wire JSON <-> AI SDK LanguageModelV2 types.

import { strEq } from "cap:ascii";
import { AIError, apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    InputTokenDetails,
    OutputTokenDetails,
    CallWarning,
    ProviderMetadata,
    ProviderMetadataEntry,
    ResponseMetadata,
    Source,
    SourceKind,
    ModelContentPart,
    ModelContentKind,
    ModelToolSpec,
    ModelToolChoice,
    ModelToolChoiceKind,
    ModelResponseFormat,
    ResponseFormatKind,
    ModelPromptMessage,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamPart,
    LanguageModelV2StreamResult,
    ModelStreamPartKind,
    parseJson,
    stringifyJson,
    parseFinishReason,
} from "./types.cp";
import {
    eqlIgnoreCase,
    trimWhitespace,
    parseSseStream,
    currentTimeMs,
    fnv1aHash64,
} from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Shared Internal Helpers
// ============================================================================

fn toU64(v: i64): u64 {
    if (v <= 0) return 0;
    return @intCast(v);
}

fn pushEntry(
    allocator: std.mem.Allocator,
    entries: *std.ArrayListUnmanaged(JSONEntry),
    key: string,
    val: JSONValue
): !void {
    try entries.append(allocator, JSONEntry{ key: key, value: val });
}

fn pushStringArray(
    allocator: std.mem.Allocator,
    entries: *std.ArrayListUnmanaged(JSONEntry),
    key: string,
    items: []const string
): !void {
    let arr = try unsafe { allocator.alloc(JSONValue, items.len) };
    let i: usize = 0;
    while (i < items.len) {
        arr[i] = JSONValue.fromString(items[i]);
        i += 1;
    }
    try entries.append(allocator, JSONEntry{ key: key, value: JSONValue.fromArray(arr) });
}

fn mapOpenAICompatFinishReason(raw: string): FinishReason {
    if (strEq(raw, "stop")) return .Stop;
    if (strEq(raw, "length")) return .Length;
    if (strEq(raw, "content_filter")) return .ContentFilter;
    if (strEq(raw, "tool_calls") || strEq(raw, "function_call")) return .ToolCalls;
    if (strEq(raw, "insufficient_system_resource")) return .Error;
    return parseFinishReason(raw);
}

fn serializeOpenAICompatTools(
    allocator: std.mem.Allocator,
    tools: []const ModelToolSpec
): !JSONValue {
    let arr = try unsafe { allocator.alloc(JSONValue, tools.len) };
    let i: usize = 0;
    while (i < tools.len) {
        let t = tools[i];
        let schema_jv = parseJson(allocator, t.input_schema_json) catch JSONValue.nil();
        let fn_entries = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer fn_entries.deinit(allocator);
        try pushEntry(allocator, &fn_entries, "name", JSONValue.fromString(t.name));
        if (t.description.len > 0) {
            try pushEntry(allocator, &fn_entries, "description", JSONValue.fromString(t.description));
        }
        if (!schema_jv.isNull()) {
            try pushEntry(allocator, &fn_entries, "parameters", schema_jv);
        }
        if (t.strict) {
            try pushEntry(allocator, &fn_entries, "strict", JSONValue.fromBool(true));
        }
        let wrap = try unsafe { allocator.alloc(JSONEntry, 2) };
        wrap[0] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
        wrap[1] = JSONEntry{ key: "function", value: JSONValue.fromObject(try fn_entries.toOwnedSlice(allocator)) };
        arr[i] = JSONValue.fromObject(wrap);
        i += 1;
    }
    return JSONValue.fromArray(arr);
}

fn serializeOpenAICompatToolChoice(
    allocator: std.mem.Allocator,
    choice: ModelToolChoice
): !JSONValue? {
    switch (choice.kind) {
        .Auto => return JSONValue.fromString("auto"),
        .None => return JSONValue.fromString("none"),
        .Required => return JSONValue.fromString("required"),
        .Tool => {
            if (choice.tool_name.len == 0) return JSONValue.fromString("auto");
            let fn_e = try unsafe { allocator.alloc(JSONEntry, 1) };
            fn_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(choice.tool_name) };
            let obj_e = try unsafe { allocator.alloc(JSONEntry, 2) };
            obj_e[0] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
            obj_e[1] = JSONEntry{ key: "function", value: JSONValue.fromObject(fn_e) };
            return JSONValue.fromObject(obj_e);
        },
    }
}

fn serializeOpenAICompatResponseFormat(
    allocator: std.mem.Allocator,
    rf: ModelResponseFormat,
    supports_json_schema: bool
): !JSONValue? {
    if (rf.kind == .Text) return null;
    if (supports_json_schema && rf.schema_json.len > 0) {
        let schema_jv = parseJson(allocator, rf.schema_json) catch JSONValue.nil();
        if (!schema_jv.isNull()) {
            let js_e = std.ArrayListUnmanaged(JSONEntry).empty;
            errdefer js_e.deinit(allocator);
            try pushEntry(allocator, &js_e, "name", JSONValue.fromString(if (rf.name.len > 0) rf.name else "response"));
            if (rf.description.len > 0) {
                try pushEntry(allocator, &js_e, "description", JSONValue.fromString(rf.description));
            }
            try pushEntry(allocator, &js_e, "schema", schema_jv);
            try pushEntry(allocator, &js_e, "strict", JSONValue.fromBool(true));

            let wrap = try unsafe { allocator.alloc(JSONEntry, 2) };
            wrap[0] = JSONEntry{ key: "type", value: JSONValue.fromString("json_schema") };
            wrap[1] = JSONEntry{ key: "json_schema", value: JSONValue.fromObject(try js_e.toOwnedSlice(allocator)) };
            return JSONValue.fromObject(wrap);
        }
    }
    let wrap = try unsafe { allocator.alloc(JSONEntry, 1) };
    wrap[0] = JSONEntry{ key: "type", value: JSONValue.fromString("json_object") };
    return JSONValue.fromObject(wrap);
}

struct StreamToolAccumulator {
    index: i64 = 0,
    id: string = "",
    name: string = "",
    args_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    started: bool = false,
}

// ============================================================================
// SECTION 1: DeepSeek V3 / R1 Model Capabilities & Chat Request Codec
// ============================================================================

pub struct DeepSeekModelCapabilities {
    model_id: string = "",
    is_reasoner: bool = false,
    supports_prefix_completion: bool = true,
    supports_fim: bool = true,
    supports_tools: bool = true,
    supports_json_object: bool = true,
    supports_sampling_params: bool = true,
    max_context_tokens: u64 = 128000,
    max_output_tokens: u64 = 8192,
}

pub fn isDeepSeekReasonerModel(model_id: string): bool {
    if (std.mem.indexOf(u8, model_id, "reasoner") != null) return true;
    if (std.mem.indexOf(u8, model_id, "r1") != null) return true;
    if (std.mem.indexOf(u8, model_id, "R1") != null) return true;
    return false;
}

pub fn getDeepSeekModelCapabilities(model_id: string): DeepSeekModelCapabilities {
    let reasoner = isDeepSeekReasonerModel(model_id);
    if (reasoner) {
        return DeepSeekModelCapabilities{
            model_id: model_id,
            is_reasoner: true,
            supports_prefix_completion: true,
            supports_fim: false,
            supports_tools: true,
            supports_json_object: true,
            supports_sampling_params: false,
            max_context_tokens: 128000,
            max_output_tokens: 65536,
        };
    }
    return DeepSeekModelCapabilities{
        model_id: model_id,
        is_reasoner: false,
        supports_prefix_completion: true,
        supports_fim: true,
        supports_tools: true,
        supports_json_object: true,
        supports_sampling_params: true,
        max_context_tokens: 128000,
        max_output_tokens: 8192,
    };
}

pub struct DeepSeekChatOptions {
    model: string = "deepseek-chat",
    stream: bool = false,
    include_usage_in_stream: bool = true,
    enable_prefix_completion: bool = false,
    prefix_text: string = "",
    logprobs: bool = false,
    top_logprobs: u32? = null,
    beta_endpoint: bool = false,
}

pub struct DeepSeekSerializedRequest {
    body_json: string = "",
    endpoint_path: string = "/chat/completions",
    warnings: []const CallWarning = [],
}

pub fn serializeDeepSeekChatRequest(
    allocator: std.mem.Allocator,
    opts: LanguageModelV2CallOptions,
    ds_opts: DeepSeekChatOptions
): !DeepSeekSerializedRequest {
    let model = if (ds_opts.model.len > 0) ds_opts.model else "deepseek-chat";
    let caps = getDeepSeekModelCapabilities(model);
    let warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer warnings.deinit(allocator);

    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    try pushEntry(allocator, &root, "model", JSONValue.fromString(model));
    try pushEntry(allocator, &root, "stream", JSONValue.fromBool(ds_opts.stream));

    if (ds_opts.stream && ds_opts.include_usage_in_stream) {
        let so_e = try unsafe { allocator.alloc(JSONEntry, 1) };
        so_e[0] = JSONEntry{ key: "include_usage", value: JSONValue.fromBool(true) };
        try pushEntry(allocator, &root, "stream_options", JSONValue.fromObject(so_e));
    }

    // Build messages list with optional prefix-completion on trailing assistant message
    let msgs = ManagedVec<JSONValue>.init(allocator);

    if (opts.system.len > 0) {
        let se = try unsafe { allocator.alloc(JSONEntry, 2) };
        se[0] = JSONEntry{ key: "role", value: JSONValue.fromString("system") };
        se[1] = JSONEntry{ key: "content", value: JSONValue.fromString(opts.system) };
        try msgs.push(JSONValue.fromObject(se));
    }

    let msg_idx: usize = 0;
    while (msg_idx < opts.prompt_messages.len) {
        let pm = opts.prompt_messages[msg_idx];
        let is_last = (msg_idx + 1 == opts.prompt_messages.len);
        let me = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer me.deinit(allocator);

        if (strEq(pm.role, "tool")) {
            try pushEntry(allocator, &me, "role", JSONValue.fromString("tool"));
            try pushEntry(allocator, &me, "tool_call_id", JSONValue.fromString(pm.tool_call_id));
            try pushEntry(allocator, &me, "content", JSONValue.fromString(if (pm.tool_output_json.len > 0) pm.tool_output_json else pm.content));
        } else if (strEq(pm.role, "assistant") && pm.tool_call_id.len > 0 && pm.tool_name.len > 0) {
            try pushEntry(allocator, &me, "role", JSONValue.fromString("assistant"));
            if (pm.content.len > 0) {
                try pushEntry(allocator, &me, "content", JSONValue.fromString(pm.content));
            } else {
                try pushEntry(allocator, &me, "content", JSONValue.nil());
            }
            let fn_e = try unsafe { allocator.alloc(JSONEntry, 2) };
            fn_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(pm.tool_name) };
            fn_e[1] = JSONEntry{ key: "arguments", value: JSONValue.fromString(if (pm.tool_input_json.len > 0) pm.tool_input_json else "{}") };
            let tc_e = try unsafe { allocator.alloc(JSONEntry, 3) };
            tc_e[0] = JSONEntry{ key: "id", value: JSONValue.fromString(pm.tool_call_id) };
            tc_e[1] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
            tc_e[2] = JSONEntry{ key: "function", value: JSONValue.fromObject(fn_e) };
            let tc_arr = try unsafe { allocator.alloc(JSONValue, 1) };
            tc_arr[0] = JSONValue.fromObject(tc_e);
            try pushEntry(allocator, &me, "tool_calls", JSONValue.fromArray(tc_arr));
        } else {
            try pushEntry(allocator, &me, "role", JSONValue.fromString(pm.role));
            try pushEntry(allocator, &me, "content", JSONValue.fromString(pm.content));
            if (is_last && ds_opts.enable_prefix_completion && strEq(pm.role, "assistant") && ds_opts.prefix_text.len == 0) {
                try pushEntry(allocator, &me, "prefix", JSONValue.fromBool(true));
            }
        }
        try msgs.push(JSONValue.fromObject(try me.toOwnedSlice(allocator)));
        msg_idx += 1;
    }

    // Explicit prefix_text appends a synthetic assistant prefix turn
    let uses_prefix = ds_opts.enable_prefix_completion || ds_opts.prefix_text.len > 0;
    if (ds_opts.prefix_text.len > 0) {
        let pe = try unsafe { allocator.alloc(JSONEntry, 3) };
        pe[0] = JSONEntry{ key: "role", value: JSONValue.fromString("assistant") };
        pe[1] = JSONEntry{ key: "content", value: JSONValue.fromString(ds_opts.prefix_text) };
        pe[2] = JSONEntry{ key: "prefix", value: JSONValue.fromBool(true) };
        try msgs.push(JSONValue.fromObject(pe));
    }

    try pushEntry(allocator, &root, "messages", JSONValue.fromArray(msgs.items));

    if (mt := opts.max_output_tokens) {
        let capped = if (mt > caps.max_output_tokens) caps.max_output_tokens else mt;
        try pushEntry(allocator, &root, "max_tokens", JSONValue.fromInt(@intCast(capped)));
    }

    // DeepSeek R1 ignores sampling parameters; emit warnings if caller set them
    if (temp := opts.temperature) {
        if (caps.supports_sampling_params) {
            try pushEntry(allocator, &root, "temperature", JSONValue.fromFloat(temp));
        } else {
            try warnings.append(allocator, CallWarning.unsupportedSetting("temperature", "DeepSeek reasoner models ignore temperature"));
        }
    }
    if (tp := opts.top_p) {
        if (caps.supports_sampling_params) {
            try pushEntry(allocator, &root, "top_p", JSONValue.fromFloat(tp));
        } else {
            try warnings.append(allocator, CallWarning.unsupportedSetting("top_p", "DeepSeek reasoner models ignore top_p"));
        }
    }
    if (fp := opts.frequency_penalty) {
        if (caps.supports_sampling_params) {
            try pushEntry(allocator, &root, "frequency_penalty", JSONValue.fromFloat(fp));
        } else {
            try warnings.append(allocator, CallWarning.unsupportedSetting("frequency_penalty", "DeepSeek reasoner models ignore frequency_penalty"));
        }
    }
    if (pp := opts.presence_penalty) {
        if (caps.supports_sampling_params) {
            try pushEntry(allocator, &root, "presence_penalty", JSONValue.fromFloat(pp));
        } else {
            try warnings.append(allocator, CallWarning.unsupportedSetting("presence_penalty", "DeepSeek reasoner models ignore presence_penalty"));
        }
    }

    if (opts.stop_sequences.len > 0) {
        try pushStringArray(allocator, &root, "stop", opts.stop_sequences);
    }

    if (rf_jv := try serializeOpenAICompatResponseFormat(allocator, opts.response_format, false)) {
        try pushEntry(allocator, &root, "response_format", rf_jv);
    }

    if (opts.tools.len > 0) {
        let tools_jv = try serializeOpenAICompatTools(allocator, opts.tools);
        try pushEntry(allocator, &root, "tools", tools_jv);
        if (tc_jv := try serializeOpenAICompatToolChoice(allocator, opts.tool_choice)) {
            try pushEntry(allocator, &root, "tool_choice", tc_jv);
        }
    }

    if (ds_opts.logprobs) {
        if (caps.is_reasoner) {
            try warnings.append(allocator, CallWarning.unsupportedSetting("logprobs", "DeepSeek reasoner does not support logprobs"));
        } else {
            try pushEntry(allocator, &root, "logprobs", JSONValue.fromBool(true));
            if (tlp := ds_opts.top_logprobs) {
                let clamped: u32 = if (tlp > 20) 20 else tlp;
                try pushEntry(allocator, &root, "top_logprobs", JSONValue.fromInt(@intCast(clamped)));
            }
        }
    }

    let endpoint = if (uses_prefix || ds_opts.beta_endpoint) "/beta/chat/completions" else "/chat/completions";
    let body = try stringifyJson(allocator, JSONValue.fromObject(root.items));

    return DeepSeekSerializedRequest{
        body_json: body,
        endpoint_path: endpoint,
        warnings: try warnings.toOwnedSlice(allocator),
    };
}

// ============================================================================
// SECTION 2: DeepSeek FIM (Fill-in-the-Middle) Codec
// ============================================================================

pub struct DeepSeekFimRequest {
    model: string = "deepseek-chat",
    prompt: string = "",
    suffix: string = "",
    max_tokens: u64 = 1024,
    temperature: f64? = null,
    top_p: f64? = null,
    frequency_penalty: f64? = null,
    presence_penalty: f64? = null,
    stop: []const string = [],
    echo: bool = false,
    stream: bool = false,
    logprobs: u32? = null,
}

pub fn validateDeepSeekFimRequest(req: DeepSeekFimRequest): string? {
    if (req.prompt.len == 0) {
        return "DeepSeek FIM request requires non-empty prompt";
    }
    if (isDeepSeekReasonerModel(req.model)) {
        return "DeepSeek FIM completion is not supported on deepseek-reasoner models";
    }
    if (req.max_tokens == 0 || req.max_tokens > 4096) {
        return "DeepSeek FIM max_tokens must be between 1 and 4096";
    }
    return null;
}

pub fn serializeDeepSeekFimRequest(
    allocator: std.mem.Allocator,
    req: DeepSeekFimRequest
): !string {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    defer entries.deinit(allocator);

    let model = if (req.model.len > 0) req.model else "deepseek-chat";
    try pushEntry(allocator, &entries, "model", JSONValue.fromString(model));
    try pushEntry(allocator, &entries, "prompt", JSONValue.fromString(req.prompt));
    if (req.suffix.len > 0) {
        try pushEntry(allocator, &entries, "suffix", JSONValue.fromString(req.suffix));
    }
    let mt = if (req.max_tokens > 4096) 4096 else if (req.max_tokens == 0) 1024 else req.max_tokens;
    try pushEntry(allocator, &entries, "max_tokens", JSONValue.fromInt(@intCast(mt)));

    if (temp := req.temperature) try pushEntry(allocator, &entries, "temperature", JSONValue.fromFloat(temp));
    if (tp := req.top_p) try pushEntry(allocator, &entries, "top_p", JSONValue.fromFloat(tp));
    if (fp := req.frequency_penalty) try pushEntry(allocator, &entries, "frequency_penalty", JSONValue.fromFloat(fp));
    if (pp := req.presence_penalty) try pushEntry(allocator, &entries, "presence_penalty", JSONValue.fromFloat(pp));
    if (req.stop.len > 0) try pushStringArray(allocator, &entries, "stop", req.stop);
    if (req.echo) try pushEntry(allocator, &entries, "echo", JSONValue.fromBool(true));
    if (req.stream) try pushEntry(allocator, &entries, "stream", JSONValue.fromBool(true));
    if (lp := req.logprobs) {
        let clamped: u32 = if (lp > 20) 20 else lp;
        try pushEntry(allocator, &entries, "logprobs", JSONValue.fromInt(@intCast(clamped)));
    }

    return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
}

pub struct DeepSeekFimResponse {
    id: string = "",
    model: string = "",
    created: i64 = 0,
    text: string = "",
    finish_reason: FinishReason = .Unknown,
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    err_info: AIError? = null,
}

pub fn parseDeepSeekFimResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !DeepSeekFimResponse {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "DeepSeek FIM API error";
        return DeepSeekFimResponse{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let text = "";
    let fin: FinishReason = .Unknown;
    if (c_jv := root.getField("choices")) {
        if (choices := c_jv.asArray()) {
            if (choices.len > 0) {
                text = choices[0].getStringField("text") orelse "";
                if (fr := choices[0].getStringField("finish_reason")) {
                    fin = mapOpenAICompatFinishReason(fr);
                }
            }
        }
    }

    let usage = parseDeepSeekUsage(root.getField("usage"));
    return DeepSeekFimResponse{
        id: root.getStringField("id") orelse "",
        model: root.getStringField("model") orelse "",
        created: root.getIntField("created") orelse 0,
        text: text,
        finish_reason: fin,
        usage: usage,
    };
}

// ============================================================================
// SECTION 3: DeepSeek Usage, Cache Metrics, Response & SSE Stream Parser
// ============================================================================

pub struct DeepSeekCacheMetrics {
    prompt_cache_hit_tokens: u64 = 0,
    prompt_cache_miss_tokens: u64 = 0,
    reasoning_tokens: u64 = 0,

    pub fn cacheHitRatio(): f64 {
        let total = _.prompt_cache_hit_tokens + _.prompt_cache_miss_tokens;
        if (total == 0) return 0.0;
        let hit_f: f64 = @floatFromInt(_.prompt_cache_hit_tokens);
        let tot_f: f64 = @floatFromInt(total);
        return hit_f / tot_f;
    }
}

pub fn extractDeepSeekCacheMetrics(usage_opt: JSONValue?): DeepSeekCacheMetrics {
    let u = usage_opt orelse return DeepSeekCacheMetrics{};
    let hit = toU64(u.getIntField("prompt_cache_hit_tokens") orelse 0);
    let miss = toU64(u.getIntField("prompt_cache_miss_tokens") orelse 0);

    // Fallback to OpenAI-style prompt_tokens_details.cached_tokens if hit is 0
    if (hit == 0) {
        if (ptd := u.getField("prompt_tokens_details")) {
            hit = toU64(ptd.getIntField("cached_tokens") orelse 0);
        }
    }
    let prompt_t = toU64(u.getIntField("prompt_tokens") orelse 0);
    if (miss == 0 && prompt_t > hit) {
        miss = prompt_t - hit;
    }

    let reasoning_t: u64 = 0;
    if (ctd := u.getField("completion_tokens_details")) {
        reasoning_t = toU64(ctd.getIntField("reasoning_tokens") orelse 0);
    }

    return DeepSeekCacheMetrics{
        prompt_cache_hit_tokens: hit,
        prompt_cache_miss_tokens: miss,
        reasoning_tokens: reasoning_t,
    };
}

pub fn parseDeepSeekUsage(usage_opt: JSONValue?): LanguageModelUsage {
    let u = usage_opt orelse return LanguageModelUsage.zero();
    let in_t = toU64(u.getIntField("prompt_tokens") orelse 0);
    let out_t = toU64(u.getIntField("completion_tokens") orelse 0);
    let tot_t = toU64(u.getIntField("total_tokens") orelse @intCast(in_t + out_t));
    let cm = extractDeepSeekCacheMetrics(usage_opt);

    return LanguageModelUsage{
        input_tokens: in_t,
        output_tokens: out_t,
        total_tokens: tot_t,
        input_details: InputTokenDetails{
            no_cache_tokens: cm.prompt_cache_miss_tokens,
            cache_read_tokens: cm.prompt_cache_hit_tokens,
            cache_write_tokens: 0,
        },
        output_details: OutputTokenDetails{
            text_tokens: if (out_t >= cm.reasoning_tokens) out_t - cm.reasoning_tokens else 0,
            reasoning_tokens: cm.reasoning_tokens,
        },
    };
}

fn buildDeepSeekProviderMetadata(
    allocator: std.mem.Allocator,
    cm: DeepSeekCacheMetrics
): !ProviderMetadata {
    let ds_e = try unsafe { allocator.alloc(JSONEntry, 3) };
    ds_e[0] = JSONEntry{ key: "promptCacheHitTokens", value: JSONValue.fromInt(@intCast(cm.prompt_cache_hit_tokens)) };
    ds_e[1] = JSONEntry{ key: "promptCacheMissTokens", value: JSONValue.fromInt(@intCast(cm.prompt_cache_miss_tokens)) };
    ds_e[2] = JSONEntry{ key: "reasoningTokens", value: JSONValue.fromInt(@intCast(cm.reasoning_tokens)) };
    let entries = try unsafe { allocator.alloc(ProviderMetadataEntry, 1) };
    entries[0] = ProviderMetadataEntry{
        provider: "deepseek",
        data: JSONValue.fromObject(ds_e),
    };
    return ProviderMetadata{ entries: entries };
}

pub fn parseDeepSeekChatResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "DeepSeek API error";
        return LanguageModelV2GenerateResult{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let resp_id = root.getStringField("id") orelse "";
    let model_id = root.getStringField("model") orelse "";
    let created_s = root.getIntField("created") orelse 0;

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);
    let fin_reason: FinishReason = .Unknown;

    if (choices_jv := root.getField("choices")) {
        if (choices := choices_jv.asArray()) {
            if (choices.len > 0) {
                let first = choices[0];
                if (fr := first.getStringField("finish_reason")) {
                    fin_reason = mapOpenAICompatFinishReason(fr);
                }
                if (msg := first.getField("message")) {
                    if (reasoning := msg.getStringField("reasoning_content")) {
                        if (reasoning.len > 0) {
                            try parts.append(allocator, ModelContentPart{
                                kind: .Reasoning,
                                text: reasoning,
                            });
                        }
                    }
                    if (content := msg.getStringField("content")) {
                        if (content.len > 0) {
                            try parts.append(allocator, ModelContentPart{
                                kind: .Text,
                                text: content,
                            });
                        }
                    }
                    if (tc_jv := msg.getField("tool_calls")) {
                        if (tcs := tc_jv.asArray()) {
                            for (tc of tcs) {
                                let tcid = tc.getStringField("id") orelse "";
                                if (fn_obj := tc.getField("function")) {
                                    let fn_name = fn_obj.getStringField("name") orelse "";
                                    let fn_args = fn_obj.getStringField("arguments") orelse "{}";
                                    try parts.append(allocator, ModelContentPart{
                                        kind: .ToolCall,
                                        tool_call_id: tcid,
                                        tool_name: fn_name,
                                        input_json: fn_args,
                                    });
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    let usage_jv = root.getField("usage");
    let usage = parseDeepSeekUsage(usage_jv);
    let cm = extractDeepSeekCacheMetrics(usage_jv);
    let pmeta = try buildDeepSeekProviderMetadata(allocator, cm);

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: usage,
        response: ResponseMetadata{
            id: resp_id,
            timestamp_ms: if (created_s > 0) created_s * 1000 else currentTimeMs(),
            model_id: model_id,
        },
        provider_metadata: pmeta,
    };
}

pub fn parseDeepSeekSseStream(
    allocator: std.mem.Allocator,
    raw_sse: string
): !LanguageModelV2StreamResult {
    let events = try parseSseStream(allocator, raw_sse);
    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);

    let tool_accs = ManagedVec<StreamToolAccumulator>.init(allocator);
    defer {
        for (*ta of tool_accs.items) {
            ta.args_buf.deinit(allocator);
        }
        tool_accs.deinit();
    }

    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });

    let meta_emitted = false;
    let reasoning_started = false;
    let text_started = false;
    let fin_reason: FinishReason = .Unknown;
    let final_usage = LanguageModelUsage.zero();
    let final_cm = DeepSeekCacheMetrics{};
    let resp_meta = ResponseMetadata{};

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0 || strEq(data, "[DONE]")) continue;

        let chunk = parseJson(allocator, data) catch continue;
        if (err_obj := chunk.getField("error")) {
            let msg = err_obj.getStringField("message") orelse "DeepSeek stream error";
            try parts.append(allocator, LanguageModelV2StreamPart{
                kind: .Error,
                error_message: msg,
            });
            continue;
        }

        if (!meta_emitted) {
            let cid = chunk.getStringField("id") orelse "";
            let mid = chunk.getStringField("model") orelse "";
            let cr = chunk.getIntField("created") orelse 0;
            if (cid.len > 0 || mid.len > 0) {
                resp_meta = ResponseMetadata{
                    id: cid,
                    model_id: mid,
                    timestamp_ms: if (cr > 0) cr * 1000 else currentTimeMs(),
                };
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ResponseMetadata,
                    response_metadata: resp_meta,
                });
                meta_emitted = true;
            }
        }

        if (u_jv := chunk.getField("usage")) {
            if (u_jv.isObject()) {
                final_usage = parseDeepSeekUsage(u_jv);
                final_cm = extractDeepSeekCacheMetrics(u_jv);
            }
        }

        if (choices_jv := chunk.getField("choices")) {
            if (choices := choices_jv.asArray()) {
                if (choices.len > 0) {
                    let first = choices[0];
                    if (fr := first.getStringField("finish_reason")) {
                        if (fr.len > 0) fin_reason = mapOpenAICompatFinishReason(fr);
                    }
                    if (delta := first.getField("delta")) {
                        if (rd := delta.getStringField("reasoning_content")) {
                            if (rd.len > 0) {
                                if (!reasoning_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: "reasoning-0" });
                                    reasoning_started = true;
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "reasoning-0", delta: rd });
                            }
                        }
                        if (td := delta.getStringField("content")) {
                            if (td.len > 0) {
                                if (reasoning_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "reasoning-0" });
                                    reasoning_started = false;
                                }
                                if (!text_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "text-0" });
                                    text_started = true;
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "text-0", delta: td });
                            }
                        }
                        if (tc_jv := delta.getField("tool_calls")) {
                            if (tcs := tc_jv.asArray()) {
                                for (tc of tcs) {
                                    let idx = tc.getIntField("index") orelse 0;
                                    let found_pos: usize? = null;
                                    let ti: usize = 0;
                                    while (ti < tool_accs.items.len) {
                                        if (tool_accs.items[ti].index == idx) {
                                            found_pos = ti;
                                            break;
                                        }
                                        ti += 1;
                                    }
                                    if (found_pos == null) {
                                        try tool_accs.push(StreamToolAccumulator{ index: idx });
                                        found_pos = tool_accs.items.len - 1;
                                    }
                                    let pos = found_pos orelse 0;
                                    if (tid := tc.getStringField("id")) {
                                        if (tid.len > 0) tool_accs.items[pos].id = tid;
                                    }
                                    if (fn_obj := tc.getField("function")) {
                                        if (fname := fn_obj.getStringField("name")) {
                                            if (fname.len > 0) tool_accs.items[pos].name = fname;
                                        }
                                        if (!tool_accs.items[pos].started && tool_accs.items[pos].id.len > 0 && tool_accs.items[pos].name.len > 0) {
                                            try parts.append(allocator, LanguageModelV2StreamPart{
                                                kind: .ToolInputStart,
                                                id: tool_accs.items[pos].id,
                                                tool_call_id: tool_accs.items[pos].id,
                                                tool_name: tool_accs.items[pos].name,
                                            });
                                            tool_accs.items[pos].started = true;
                                        }
                                        if (fargs := fn_obj.getStringField("arguments")) {
                                            if (fargs.len > 0) {
                                                try tool_accs.items[pos].args_buf.appendSlice(allocator, fargs);
                                                try parts.append(allocator, LanguageModelV2StreamPart{
                                                    kind: .ToolInputDelta,
                                                    id: tool_accs.items[pos].id,
                                                    tool_call_id: tool_accs.items[pos].id,
                                                    tool_name: tool_accs.items[pos].name,
                                                    delta: fargs,
                                                });
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (reasoning_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "reasoning-0" });
    }
    if (text_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "text-0" });
    }

    for (ta of tool_accs.items) {
        let args_str = try unsafe { allocator.dupe(u8, if (ta.args_buf.items.len > 0) ta.args_buf.items else "{}") };
        try parts.append(allocator, LanguageModelV2StreamPart{
            kind: .ToolInputEnd,
            id: ta.id,
            tool_call_id: ta.id,
            tool_name: ta.name,
        });
        try parts.append(allocator, LanguageModelV2StreamPart{
            kind: .ToolCall,
            id: ta.id,
            tool_call_id: ta.id,
            tool_name: ta.name,
            input_json: args_str,
        });
    }

    let pmeta = try buildDeepSeekProviderMetadata(allocator, final_cm);
    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: fin_reason,
        usage: final_usage,
        provider_metadata: pmeta,
    });

    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
        response: resp_meta,
    };
}

// ============================================================================
// SECTION 4: xAI Grok Live Search Parameters & Chat Request Codec
// ============================================================================

pub enum SearchMode {
    Auto,
    On,
    Off,
}

pub fn searchModeName(m: SearchMode): string {
    switch (m) {
        .Auto => return "auto",
        .On => return "on",
        .Off => return "off",
    }
}

pub fn parseSearchMode(raw: string): SearchMode? {
    if (eqlIgnoreCase(raw, "auto")) return .Auto;
    if (eqlIgnoreCase(raw, "on")) return .On;
    if (eqlIgnoreCase(raw, "off")) return .Off;
    return null;
}

pub enum SearchSourceType {
    Web,
    X,
    News,
    Rss,
}

pub fn searchSourceTypeName(t: SearchSourceType): string {
    switch (t) {
        .Web => return "web",
        .X => return "x",
        .News => return "news",
        .Rss => return "rss",
    }
}

pub struct SearchSource {
    source_type: SearchSourceType = .Web,
    country: string = "",
    excluded_websites: []const string = [],
    allowed_websites: []const string = [],
    safe_search: bool? = null,
    included_x_handles: []const string = [],
    excluded_x_handles: []const string = [],
    post_favorite_count: u64? = null,
    post_view_count: u64? = null,
    links: []const string = [],

    pub fn validate(): string? {
        if (_.excluded_websites.len > 5) return "xAI SearchSource allows at most 5 excluded_websites";
        if (_.allowed_websites.len > 5) return "xAI SearchSource allows at most 5 allowed_websites";
        if (_.excluded_websites.len > 0 && _.allowed_websites.len > 0) {
            return "xAI SearchSource cannot specify both excluded_websites and allowed_websites";
        }
        if (_.included_x_handles.len > 10) return "xAI SearchSource allows at most 10 included_x_handles";
        if (_.excluded_x_handles.len > 10) return "xAI SearchSource allows at most 10 excluded_x_handles";
        if (_.included_x_handles.len > 0 && _.excluded_x_handles.len > 0) {
            return "xAI SearchSource cannot specify both included_x_handles and excluded_x_handles";
        }
        if (_.source_type == .Rss && _.links.len == 0) {
            return "xAI RSS SearchSource requires at least one RSS link";
        }
        return null;
    }

    pub fn toJsonValue(allocator: std.mem.Allocator): !JSONValue {
        let entries = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer entries.deinit(allocator);

        try pushEntry(allocator, &entries, "type", JSONValue.fromString(searchSourceTypeName(_.source_type)));
        if (_.country.len > 0 && (_.source_type == .Web || _.source_type == .News)) {
            try pushEntry(allocator, &entries, "country", JSONValue.fromString(_.country));
        }
        if (_.excluded_websites.len > 0 && (_.source_type == .Web || _.source_type == .News)) {
            try pushStringArray(allocator, &entries, "excluded_websites", _.excluded_websites);
        }
        if (_.allowed_websites.len > 0 && _.source_type == .Web) {
            try pushStringArray(allocator, &entries, "allowed_websites", _.allowed_websites);
        }
        if (ss := _.safe_search) {
            if (_.source_type == .Web || _.source_type == .News) {
                try pushEntry(allocator, &entries, "safe_search", JSONValue.fromBool(ss));
            }
        }
        if (_.source_type == .X) {
            if (_.included_x_handles.len > 0) {
                try pushStringArray(allocator, &entries, "included_x_handles", _.included_x_handles);
            }
            if (_.excluded_x_handles.len > 0) {
                try pushStringArray(allocator, &entries, "excluded_x_handles", _.excluded_x_handles);
            }
            if (fc := _.post_favorite_count) {
                try pushEntry(allocator, &entries, "post_favorite_count", JSONValue.fromInt(@intCast(fc)));
            }
            if (vc := _.post_view_count) {
                try pushEntry(allocator, &entries, "post_view_count", JSONValue.fromInt(@intCast(vc)));
            }
        }
        if (_.source_type == .Rss && _.links.len > 0) {
            try pushStringArray(allocator, &entries, "links", _.links);
        }

        return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
    }
}

pub struct SearchParameters {
    mode: SearchMode = .Auto,
    return_citations: bool = true,
    from_date: string = "",
    to_date: string = "",
    max_search_results: u32? = null,
    sources: []const SearchSource = [],

    pub fn validate(): string? {
        if (msr := _.max_search_results) {
            if (msr == 0 || msr > 50) {
                return "xAI max_search_results must be between 1 and 50";
            }
        }
        for (src of _.sources) {
            if (err := src.validate()) return err;
        }
        return null;
    }

    pub fn toJsonValue(allocator: std.mem.Allocator): !JSONValue {
        let entries = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer entries.deinit(allocator);

        try pushEntry(allocator, &entries, "mode", JSONValue.fromString(searchModeName(_.mode)));
        try pushEntry(allocator, &entries, "return_citations", JSONValue.fromBool(_.return_citations));
        if (_.from_date.len > 0) {
            try pushEntry(allocator, &entries, "from_date", JSONValue.fromString(_.from_date));
        }
        if (_.to_date.len > 0) {
            try pushEntry(allocator, &entries, "to_date", JSONValue.fromString(_.to_date));
        }
        if (msr := _.max_search_results) {
            let clamped: u32 = if (msr > 50) 50 else if (msr == 0) 1 else msr;
            try pushEntry(allocator, &entries, "max_search_results", JSONValue.fromInt(@intCast(clamped)));
        }
        if (_.sources.len > 0) {
            let sarr = try unsafe { allocator.alloc(JSONValue, _.sources.len) };
            let i: usize = 0;
            while (i < _.sources.len) {
                sarr[i] = try _.sources[i].toJsonValue(allocator);
                i += 1;
            }
            try pushEntry(allocator, &entries, "sources", JSONValue.fromArray(sarr));
        }

        return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
    }
}

pub enum XaiReasoningEffort {
    Low,
    High,
}

pub fn xaiReasoningEffortName(e: XaiReasoningEffort): string {
    switch (e) {
        .Low => return "low",
        .High => return "high",
    }
}

pub fn isXaiReasoningModel(model_id: string): bool {
    if (std.mem.indexOf(u8, model_id, "grok-3-mini") != null) return true;
    if (std.mem.indexOf(u8, model_id, "grok-4") != null) return true;
    return false;
}

pub struct XaiChatOptions {
    model: string = "grok-3",
    stream: bool = false,
    include_usage_in_stream: bool = true,
    deferred: bool = false,
    reasoning_effort: XaiReasoningEffort? = null,
    search_parameters: SearchParameters? = null,
    parallel_tool_calls: bool? = null,
    user: string = "",
}

pub struct XaiSerializedRequest {
    body_json: string = "",
    warnings: []const CallWarning = [],
}

pub fn serializeXaiChatRequest(
    allocator: std.mem.Allocator,
    opts: LanguageModelV2CallOptions,
    xai_opts: XaiChatOptions
): !XaiSerializedRequest {
    let model = if (xai_opts.model.len > 0) xai_opts.model else "grok-3";
    let warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer warnings.deinit(allocator);

    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    try pushEntry(allocator, &root, "model", JSONValue.fromString(model));

    if (xai_opts.deferred) {
        try pushEntry(allocator, &root, "deferred", JSONValue.fromBool(true));
        if (xai_opts.stream) {
            try warnings.append(allocator, CallWarning.unsupportedSetting("stream", "xAI deferred completions cannot be streamed"));
        }
    } else {
        try pushEntry(allocator, &root, "stream", JSONValue.fromBool(xai_opts.stream));
        if (xai_opts.stream && xai_opts.include_usage_in_stream) {
            let so_e = try unsafe { allocator.alloc(JSONEntry, 1) };
            so_e[0] = JSONEntry{ key: "include_usage", value: JSONValue.fromBool(true) };
            try pushEntry(allocator, &root, "stream_options", JSONValue.fromObject(so_e));
        }
    }

    let msgs = ManagedVec<JSONValue>.init(allocator);

    if (opts.system.len > 0) {
        let se = try unsafe { allocator.alloc(JSONEntry, 2) };
        se[0] = JSONEntry{ key: "role", value: JSONValue.fromString("system") };
        se[1] = JSONEntry{ key: "content", value: JSONValue.fromString(opts.system) };
        try msgs.push(JSONValue.fromObject(se));
    }

    for (pm of opts.prompt_messages) {
        let me = std.ArrayListUnmanaged(JSONEntry).empty;
        errdefer me.deinit(allocator);
        if (strEq(pm.role, "tool")) {
            try pushEntry(allocator, &me, "role", JSONValue.fromString("tool"));
            try pushEntry(allocator, &me, "tool_call_id", JSONValue.fromString(pm.tool_call_id));
            try pushEntry(allocator, &me, "content", JSONValue.fromString(if (pm.tool_output_json.len > 0) pm.tool_output_json else pm.content));
        } else if (strEq(pm.role, "assistant") && pm.tool_call_id.len > 0 && pm.tool_name.len > 0) {
            try pushEntry(allocator, &me, "role", JSONValue.fromString("assistant"));
            try pushEntry(allocator, &me, "content", if (pm.content.len > 0) JSONValue.fromString(pm.content) else JSONValue.nil());
            let fn_e = try unsafe { allocator.alloc(JSONEntry, 2) };
            fn_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(pm.tool_name) };
            fn_e[1] = JSONEntry{ key: "arguments", value: JSONValue.fromString(if (pm.tool_input_json.len > 0) pm.tool_input_json else "{}") };
            let tc_e = try unsafe { allocator.alloc(JSONEntry, 3) };
            tc_e[0] = JSONEntry{ key: "id", value: JSONValue.fromString(pm.tool_call_id) };
            tc_e[1] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
            tc_e[2] = JSONEntry{ key: "function", value: JSONValue.fromObject(fn_e) };
            let tc_arr = try unsafe { allocator.alloc(JSONValue, 1) };
            tc_arr[0] = JSONValue.fromObject(tc_e);
            try pushEntry(allocator, &me, "tool_calls", JSONValue.fromArray(tc_arr));
        } else {
            try pushEntry(allocator, &me, "role", JSONValue.fromString(pm.role));
            try pushEntry(allocator, &me, "content", JSONValue.fromString(pm.content));
        }
        try msgs.push(JSONValue.fromObject(try me.toOwnedSlice(allocator)));
    }
    try pushEntry(allocator, &root, "messages", JSONValue.fromArray(msgs.items));

    if (mt := opts.max_output_tokens) try pushEntry(allocator, &root, "max_tokens", JSONValue.fromInt(@intCast(mt)));
    if (temp := opts.temperature) try pushEntry(allocator, &root, "temperature", JSONValue.fromFloat(temp));
    if (tp := opts.top_p) try pushEntry(allocator, &root, "top_p", JSONValue.fromFloat(tp));
    if (fp := opts.frequency_penalty) try pushEntry(allocator, &root, "frequency_penalty", JSONValue.fromFloat(fp));
    if (pp := opts.presence_penalty) try pushEntry(allocator, &root, "presence_penalty", JSONValue.fromFloat(pp));
    if (seed := opts.seed) try pushEntry(allocator, &root, "seed", JSONValue.fromInt(seed));
    if (opts.stop_sequences.len > 0) try pushStringArray(allocator, &root, "stop", opts.stop_sequences);

    if (re := xai_opts.reasoning_effort) {
        if (isXaiReasoningModel(model)) {
            try pushEntry(allocator, &root, "reasoning_effort", JSONValue.fromString(xaiReasoningEffortName(re)));
        } else {
            try warnings.append(allocator, CallWarning.unsupportedSetting("reasoning_effort", "Model does not support reasoning_effort"));
        }
    }

    if (sp := xai_opts.search_parameters) {
        let sp_jv = try sp.toJsonValue(allocator);
        try pushEntry(allocator, &root, "search_parameters", sp_jv);
    }

    if (rf_jv := try serializeOpenAICompatResponseFormat(allocator, opts.response_format, true)) {
        try pushEntry(allocator, &root, "response_format", rf_jv);
    }

    if (opts.tools.len > 0) {
        let tools_jv = try serializeOpenAICompatTools(allocator, opts.tools);
        try pushEntry(allocator, &root, "tools", tools_jv);
        if (tc_jv := try serializeOpenAICompatToolChoice(allocator, opts.tool_choice)) {
            try pushEntry(allocator, &root, "tool_choice", tc_jv);
        }
        if (ptc := xai_opts.parallel_tool_calls) {
            try pushEntry(allocator, &root, "parallel_tool_calls", JSONValue.fromBool(ptc));
        }
    }

    if (xai_opts.user.len > 0) {
        try pushEntry(allocator, &root, "user", JSONValue.fromString(xai_opts.user));
    }

    return XaiSerializedRequest{
        body_json: try stringifyJson(allocator, JSONValue.fromObject(root.items)),
        warnings: try warnings.toOwnedSlice(allocator),
    };
}

// ============================================================================
// SECTION 5: xAI Grok Deferred Completion Polling Codec
// ============================================================================

pub enum XaiDeferredStatus {
    Pending,
    Completed,
    Expired,
    Failed,
}

pub struct XaiDeferredInitResponse {
    request_id: string = "",
    err_info: AIError? = null,
}

pub struct XaiDeferredPollResult {
    status: XaiDeferredStatus = .Pending,
    http_status: u16 = 202,
    result: LanguageModelV2GenerateResult? = null,
    retry_after_ms: u64 = 2000,
    err_info: AIError? = null,
}

pub fn buildXaiDeferredPollUrl(
    allocator: std.mem.Allocator,
    base_url: string,
    request_id: string
): !string {
    let base = if (base_url.len > 0) std.mem.trimEnd(u8, base_url, "/") else "https://api.x.ai/v1";
    return try std.fmt.allocPrint(allocator, "{s}/chat/deferred-completion/{s}", .{ base, request_id });
}

pub fn parseXaiDeferredInitResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !XaiDeferredInitResponse {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "xAI deferred request failed";
        return XaiDeferredInitResponse{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }
    let req_id = root.getStringField("request_id") orelse "";
    if (req_id.len == 0) {
        return XaiDeferredInitResponse{
            err_info: apiCallError(APICallErrorParams{
                message: "xAI deferred response missing request_id",
                response_body: raw_json,
            }),
        };
    }
    return XaiDeferredInitResponse{ request_id: req_id };
}

pub fn parseXaiDeferredPollResponse(
    allocator: std.mem.Allocator,
    http_status: u16,
    raw_body: string,
    attempt: usize
): !XaiDeferredPollResult {
    if (http_status == 202) {
        let delay: u64 = 1500 + (@as(u64, @intCast(if (attempt > 10) 10 else attempt)) * 500);
        return XaiDeferredPollResult{
            status: .Pending,
            http_status: http_status,
            retry_after_ms: delay,
        };
    }
    if (http_status == 404 || http_status == 410) {
        return XaiDeferredPollResult{
            status: .Expired,
            http_status: http_status,
            retry_after_ms: 0,
            err_info: apiCallError(APICallErrorParams{
                message: "xAI deferred completion expired or not found",
                status_code: http_status,
                response_body: raw_body,
            }),
        };
    }
    if (http_status >= 200 && http_status < 300) {
        let gen = try parseXaiChatResponse(allocator, raw_body);
        if (gen.err_info != null) {
            return XaiDeferredPollResult{
                status: .Failed,
                http_status: http_status,
                result: gen,
                retry_after_ms: 0,
                err_info: gen.err_info,
            };
        }
        return XaiDeferredPollResult{
            status: .Completed,
            http_status: http_status,
            result: gen,
            retry_after_ms: 0,
        };
    }
    return XaiDeferredPollResult{
        status: .Failed,
        http_status: http_status,
        retry_after_ms: 0,
        err_info: apiCallError(APICallErrorParams{
            message: "xAI deferred poll returned HTTP error",
            status_code: http_status,
            response_body: raw_body,
        }),
    };
}

// ============================================================================
// SECTION 6: xAI Grok Citations, Usage, Chat Response & SSE Stream Parser
// ============================================================================

pub struct XaiCitation {
    id: string = "",
    url: string = "",
    title: string = "",
    source_domain: string = "",
}

fn extractUrlDomain(url: string): string {
    let s = url;
    if (std.mem.startsWith(u8, s, "https://")) {
        s = s[8..];
    } else if (std.mem.startsWith(u8, s, "http://")) {
        s = s[7..];
    }
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        return s[0..slash];
    }
    return s;
}

pub fn extractXaiCitations(
    allocator: std.mem.Allocator,
    root: JSONValue
): ![]const XaiCitation {
    let out = std.ArrayListUnmanaged(XaiCitation).empty;
    errdefer out.deinit(allocator);

    let cit_jv = root.getField("citations") orelse return [];
    let arr = cit_jv.asArray() orelse return [];

    let idx: usize = 0;
    for (item of arr) {
        let url = "";
        let title = "";
        if (s := item.asString()) {
            url = s;
        } else if (item.isObject()) {
            url = item.getStringField("url") orelse "";
            title = item.getStringField("title") orelse "";
        }
        if (url.len == 0) continue;

        // Deduplicate by URL
        let dup = false;
        for (existing of out.items) {
            if (strEq(existing.url, url)) {
                dup = true;
                break;
            }
        }
        if (dup) continue;

        let cid = try std.fmt.allocPrint(allocator, "xai-cit-{d}", .{idx});
        try out.append(allocator, XaiCitation{
            id: cid,
            url: url,
            title: title,
            source_domain: extractUrlDomain(url),
        });
        idx += 1;
    }

    return try out.toOwnedSlice(allocator);
}

pub fn xaiCitationsToSources(
    allocator: std.mem.Allocator,
    citations: []const XaiCitation
): ![]const Source {
    let out = try unsafe { allocator.alloc(Source, citations.len) };
    let i: usize = 0;
    while (i < citations.len) {
        let c = citations[i];
        out[i] = Source{
            kind: .Url,
            id: c.id,
            url: c.url,
            title: if (c.title.len > 0) c.title else c.source_domain,
        };
        i += 1;
    }
    return out;
}

pub struct XaiUsageMetrics {
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    num_sources_used: u64 = 0,
    reasoning_tokens: u64 = 0,
    cached_tokens: u64 = 0,
}

pub fn parseXaiUsage(usage_opt: JSONValue?): XaiUsageMetrics {
    let u = usage_opt orelse return XaiUsageMetrics{};
    let in_t = toU64(u.getIntField("prompt_tokens") orelse 0);
    let out_t = toU64(u.getIntField("completion_tokens") orelse 0);
    let tot_t = toU64(u.getIntField("total_tokens") orelse @intCast(in_t + out_t));
    let num_sources = toU64(u.getIntField("num_sources_used") orelse 0);

    let cached_t: u64 = 0;
    if (ptd := u.getField("prompt_tokens_details")) {
        cached_t = toU64(ptd.getIntField("cached_tokens") orelse 0);
    }

    let reasoning_t: u64 = 0;
    if (ctd := u.getField("completion_tokens_details")) {
        reasoning_t = toU64(ctd.getIntField("reasoning_tokens") orelse 0);
    }

    return XaiUsageMetrics{
        usage: LanguageModelUsage{
            input_tokens: in_t,
            output_tokens: out_t,
            total_tokens: tot_t,
            input_details: InputTokenDetails{
                no_cache_tokens: if (in_t >= cached_t) in_t - cached_t else 0,
                cache_read_tokens: cached_t,
                cache_write_tokens: 0,
            },
            output_details: OutputTokenDetails{
                text_tokens: if (out_t >= reasoning_t) out_t - reasoning_t else 0,
                reasoning_tokens: reasoning_t,
            },
        },
        num_sources_used: num_sources,
        reasoning_tokens: reasoning_t,
        cached_tokens: cached_t,
    };
}

fn buildXaiProviderMetadata(
    allocator: std.mem.Allocator,
    metrics: XaiUsageMetrics,
    citation_count: usize
): !ProviderMetadata {
    let xe = try unsafe { allocator.alloc(JSONEntry, 3) };
    xe[0] = JSONEntry{ key: "numSourcesUsed", value: JSONValue.fromInt(@intCast(metrics.num_sources_used)) };
    xe[1] = JSONEntry{ key: "reasoningTokens", value: JSONValue.fromInt(@intCast(metrics.reasoning_tokens)) };
    xe[2] = JSONEntry{ key: "citationCount", value: JSONValue.fromInt(@intCast(citation_count)) };
    let entries = try unsafe { allocator.alloc(ProviderMetadataEntry, 1) };
    entries[0] = ProviderMetadataEntry{
        provider: "xai",
        data: JSONValue.fromObject(xe),
    };
    return ProviderMetadata{ entries: entries };
}

pub fn parseXaiChatResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = if (err_obj.isString()) (err_obj.asString() orelse "xAI API error")
        else (err_obj.getStringField("message") orelse "xAI API error");
        return LanguageModelV2GenerateResult{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let resp_id = root.getStringField("id") orelse "";
    let model_id = root.getStringField("model") orelse "";
    let created_s = root.getIntField("created") orelse 0;

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);
    let fin_reason: FinishReason = .Unknown;

    if (choices_jv := root.getField("choices")) {
        if (choices := choices_jv.asArray()) {
            if (choices.len > 0) {
                let first = choices[0];
                if (fr := first.getStringField("finish_reason")) {
                    fin_reason = mapOpenAICompatFinishReason(fr);
                }
                if (msg := first.getField("message")) {
                    if (reasoning := msg.getStringField("reasoning_content")) {
                        if (reasoning.len > 0) {
                            try parts.append(allocator, ModelContentPart{ kind: .Reasoning, text: reasoning });
                        }
                    }
                    if (content := msg.getStringField("content")) {
                        if (content.len > 0) {
                            try parts.append(allocator, ModelContentPart{ kind: .Text, text: content });
                        }
                    }
                    if (tc_jv := msg.getField("tool_calls")) {
                        if (tcs := tc_jv.asArray()) {
                            for (tc of tcs) {
                                let tcid = tc.getStringField("id") orelse "";
                                if (fn_obj := tc.getField("function")) {
                                    try parts.append(allocator, ModelContentPart{
                                        kind: .ToolCall,
                                        tool_call_id: tcid,
                                        tool_name: fn_obj.getStringField("name") orelse "",
                                        input_json: fn_obj.getStringField("arguments") orelse "{}",
                                    });
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    let citations = try extractXaiCitations(allocator, root);
    let sources = try xaiCitationsToSources(allocator, citations);
    for (src of sources) {
        try parts.append(allocator, ModelContentPart{
            kind: .Source,
            source: src,
        });
    }

    let metrics = parseXaiUsage(root.getField("usage"));
    let pmeta = try buildXaiProviderMetadata(allocator, metrics, citations.len);

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: metrics.usage,
        response: ResponseMetadata{
            id: resp_id,
            timestamp_ms: if (created_s > 0) created_s * 1000 else currentTimeMs(),
            model_id: model_id,
        },
        provider_metadata: pmeta,
    };
}

pub fn parseXaiSseStream(
    allocator: std.mem.Allocator,
    raw_sse: string
): !LanguageModelV2StreamResult {
    let events = try parseSseStream(allocator, raw_sse);
    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);

    let tool_accs = ManagedVec<StreamToolAccumulator>.init(allocator);
    defer {
        for (*ta of tool_accs.items) {
            ta.args_buf.deinit(allocator);
        }
        tool_accs.deinit();
    }

    let seen_cit_hashes = ManagedVec<u64>.init(allocator);

    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });

    let meta_emitted = false;
    let reasoning_started = false;
    let text_started = false;
    let fin_reason: FinishReason = .Unknown;
    let final_metrics = XaiUsageMetrics{};
    let resp_meta = ResponseMetadata{};
    let cit_count: usize = 0;

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0 || strEq(data, "[DONE]")) continue;

        let chunk = parseJson(allocator, data) catch continue;
        if (err_obj := chunk.getField("error")) {
            let msg = if (err_obj.isString()) (err_obj.asString() orelse "xAI stream error")
            else (err_obj.getStringField("message") orelse "xAI stream error");
            try parts.append(allocator, LanguageModelV2StreamPart{ kind: .Error, error_message: msg });
            continue;
        }

        if (!meta_emitted) {
            let cid = chunk.getStringField("id") orelse "";
            let mid = chunk.getStringField("model") orelse "";
            let cr = chunk.getIntField("created") orelse 0;
            if (cid.len > 0 || mid.len > 0) {
                resp_meta = ResponseMetadata{
                    id: cid,
                    model_id: mid,
                    timestamp_ms: if (cr > 0) cr * 1000 else currentTimeMs(),
                };
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ResponseMetadata,
                    response_metadata: resp_meta,
                });
                meta_emitted = true;
            }
        }

        if (u_jv := chunk.getField("usage")) {
            if (u_jv.isObject()) {
                final_metrics = parseXaiUsage(u_jv);
            }
        }

        // Emit any newly observed citations as .Source stream parts
        let chunk_cits = extractXaiCitations(allocator, chunk) catch [];
        for (c of chunk_cits) {
            let h = fnv1aHash64(c.url);
            let exists = false;
            for (sh of seen_cit_hashes.items) {
                if (sh == h) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try seen_cit_hashes.push(h);
                let sid = try std.fmt.allocPrint(allocator, "xai-cit-{d}", .{cit_count});
                cit_count += 1;
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .Source,
                    id: sid,
                    source: Source{
                        kind: .Url,
                        id: sid,
                        url: c.url,
                        title: if (c.title.len > 0) c.title else c.source_domain,
                    },
                });
            }
        }

        if (choices_jv := chunk.getField("choices")) {
            if (choices := choices_jv.asArray()) {
                if (choices.len > 0) {
                    let first = choices[0];
                    if (fr := first.getStringField("finish_reason")) {
                        if (fr.len > 0) fin_reason = mapOpenAICompatFinishReason(fr);
                    }
                    if (delta := first.getField("delta")) {
                        if (rd := delta.getStringField("reasoning_content")) {
                            if (rd.len > 0) {
                                if (!reasoning_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: "reasoning-0" });
                                    reasoning_started = true;
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "reasoning-0", delta: rd });
                            }
                        }
                        if (td := delta.getStringField("content")) {
                            if (td.len > 0) {
                                if (reasoning_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "reasoning-0" });
                                    reasoning_started = false;
                                }
                                if (!text_started) {
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "text-0" });
                                    text_started = true;
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "text-0", delta: td });
                            }
                        }
                        if (tc_jv := delta.getField("tool_calls")) {
                            if (tcs := tc_jv.asArray()) {
                                for (tc of tcs) {
                                    let idx = tc.getIntField("index") orelse 0;
                                    let found_pos: usize? = null;
                                    let ti: usize = 0;
                                    while (ti < tool_accs.items.len) {
                                        if (tool_accs.items[ti].index == idx) {
                                            found_pos = ti;
                                            break;
                                        }
                                        ti += 1;
                                    }
                                    if (found_pos == null) {
                                        try tool_accs.push(StreamToolAccumulator{ index: idx });
                                        found_pos = tool_accs.items.len - 1;
                                    }
                                    let pos = found_pos orelse 0;
                                    if (tid := tc.getStringField("id")) {
                                        if (tid.len > 0) tool_accs.items[pos].id = tid;
                                    }
                                    if (fn_obj := tc.getField("function")) {
                                        if (fname := fn_obj.getStringField("name")) {
                                            if (fname.len > 0) tool_accs.items[pos].name = fname;
                                        }
                                        if (!tool_accs.items[pos].started && tool_accs.items[pos].id.len > 0 && tool_accs.items[pos].name.len > 0) {
                                            try parts.append(allocator, LanguageModelV2StreamPart{
                                                kind: .ToolInputStart,
                                                id: tool_accs.items[pos].id,
                                                tool_call_id: tool_accs.items[pos].id,
                                                tool_name: tool_accs.items[pos].name,
                                            });
                                            tool_accs.items[pos].started = true;
                                        }
                                        if (fargs := fn_obj.getStringField("arguments")) {
                                            if (fargs.len > 0) {
                                                try tool_accs.items[pos].args_buf.appendSlice(allocator, fargs);
                                                try parts.append(allocator, LanguageModelV2StreamPart{
                                                    kind: .ToolInputDelta,
                                                    id: tool_accs.items[pos].id,
                                                    tool_call_id: tool_accs.items[pos].id,
                                                    tool_name: tool_accs.items[pos].name,
                                                    delta: fargs,
                                                });
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (reasoning_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "reasoning-0" });
    }
    if (text_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "text-0" });
    }

    for (ta of tool_accs.items) {
        let args_str = try unsafe { allocator.dupe(u8, if (ta.args_buf.items.len > 0) ta.args_buf.items else "{}") };
        try parts.append(allocator, LanguageModelV2StreamPart{
            kind: .ToolInputEnd,
            id: ta.id,
            tool_call_id: ta.id,
            tool_name: ta.name,
        });
        try parts.append(allocator, LanguageModelV2StreamPart{
            kind: .ToolCall,
            id: ta.id,
            tool_call_id: ta.id,
            tool_name: ta.name,
            input_json: args_str,
        });
    }

    let pmeta = try buildXaiProviderMetadata(allocator, final_metrics, cit_count);
    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: fin_reason,
        usage: final_metrics.usage,
        provider_metadata: pmeta,
    });

    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
        response: resp_meta,
    };
}

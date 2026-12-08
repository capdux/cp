// Language Model Middleware & Built-in Middlewares
// (1:1 port of ai@7.1.1 src/middleware/*).
// Includes wrapLanguageModel, defaultSettingsMiddleware, extractReasoningMiddleware,
// simulateStreamingMiddleware, extractJsonMiddleware, and addToolInputExamplesMiddleware.

import { strEq } from "cap:ascii";
import {
    LanguageModelV2,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamResult,
    LanguageModelV2StreamPart,
    ModelContentPart,
    ModelToolSpec,
    CallSettings,
} from "./types.cp";
import { stripMarkdownCodeFence } from "./util.cp";
const std = @import("std");

pub type TransformParamsFn = fn (std.mem.Allocator, usize, LanguageModelV2CallOptions) LanguageModelV2CallOptions ! anyerror;
pub type PostGenerateFn = fn (std.mem.Allocator, usize, LanguageModelV2GenerateResult) LanguageModelV2GenerateResult ! anyerror;
pub type PostStreamFn = fn (std.mem.Allocator, usize, LanguageModelV2StreamResult) LanguageModelV2StreamResult ! anyerror;

pub struct LanguageModelMiddleware {
    specification_version: string = "v2",
    name: string = "custom-middleware",
    ctx_id: usize = 0,
    transform_params: TransformParamsFn? = null,
    post_generate: PostGenerateFn? = null,
    post_stream: PostStreamFn? = null,
    simulate_streaming: bool = false,
    simulate_chunk_size: usize = 8,
}

// Registry of wrapped model contexts (avoids raw heap pointers / anyopaque)
const MAX_WRAPPED_MODELS: usize = 128;

struct WrappedModelSlot {
    active: bool = false,
    base_model: LanguageModelV2 = LanguageModelV2{},
    middlewares: [8]LanguageModelMiddleware = undefined,
    middleware_count: usize = 0,
}

let g_wrapped_slots: [MAX_WRAPPED_MODELS]WrappedModelSlot = undefined;
let g_wrapped_count: usize = 0;

fn wrappedDoGenerate(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    initial_opts: LanguageModelV2CallOptions
): !LanguageModelV2GenerateResult {
    if (ctx_id >= g_wrapped_count || !g_wrapped_slots[ctx_id].active) {
        return error.InvalidWrappedModelContext;
    }
    let slot = g_wrapped_slots[ctx_id];
    let opts = initial_opts;
    let i: usize = 0;
    while (i < slot.middleware_count) {
        let mw = slot.middlewares[i];
        if (tp := mw.transform_params) {
            opts = try tp(allocator, mw.ctx_id, opts);
        }
        i += 1;
    }
    let res = try slot.base_model.generate(allocator, opts);
    let j = slot.middleware_count;
    while (j > 0) {
        j -= 1;
        let mw = slot.middlewares[j];
        if (pg := mw.post_generate) {
            res = try pg(allocator, mw.ctx_id, res);
        }
    }
    return res;
}

fn wrappedDoStream(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    initial_opts: LanguageModelV2CallOptions
): !LanguageModelV2StreamResult {
    if (ctx_id >= g_wrapped_count || !g_wrapped_slots[ctx_id].active) {
        return error.InvalidWrappedModelContext;
    }
    let slot = g_wrapped_slots[ctx_id];
    let opts = initial_opts;
    let sim_stream: bool = false;
    let sim_chunk: usize = 8;

    let i: usize = 0;
    while (i < slot.middleware_count) {
        let mw = slot.middlewares[i];
        if (tp := mw.transform_params) {
            opts = try tp(allocator, mw.ctx_id, opts);
        }
        if (mw.simulate_streaming) {
            sim_stream = true;
            sim_chunk = if (mw.simulate_chunk_size == 0) 8 else mw.simulate_chunk_size;
        }
        i += 1;
    }

    let res: LanguageModelV2StreamResult = LanguageModelV2StreamResult{};
    if (sim_stream) {
        let gen = try slot.base_model.generate(allocator, opts);
        res = try convertGenerateResultToSimulatedStream(allocator, gen, sim_chunk);
    } else {
        res = try slot.base_model.stream(allocator, opts);
    }

    let j = slot.middleware_count;
    while (j > 0) {
        j -= 1;
        let mw = slot.middlewares[j];
        if (ps := mw.post_stream) {
            res = try ps(allocator, mw.ctx_id, res);
        }
    }
    return res;
}

pub fn wrapLanguageModel(
    base_model: LanguageModelV2,
    middlewares: []const LanguageModelMiddleware,
    model_id_override: string?,
    provider_id_override: string?
): !LanguageModelV2 {
    if (g_wrapped_count >= MAX_WRAPPED_MODELS) {
        g_wrapped_count = 0;
    }
    let slot_id = g_wrapped_count;
    g_wrapped_count += 1;

    let count = if (middlewares.len > 8) 8 else middlewares.len;
    g_wrapped_slots[slot_id] = WrappedModelSlot{
        active: true,
        base_model: base_model,
        middleware_count: count,
    };
    let i: usize = 0;
    while (i < count) {
        g_wrapped_slots[slot_id].middlewares[i] = middlewares[i];
        i += 1;
    }

    return LanguageModelV2{
        specification_version: base_model.specification_version,
        provider: provider_id_override orelse base_model.provider,
        model_id: model_id_override orelse base_model.model_id,
        ctx_id: slot_id,
        do_generate: wrappedDoGenerate,
        do_stream: wrappedDoStream,
    };
}

// ============================================================================
// Built-in Middleware 1: defaultSettingsMiddleware
// ============================================================================

const MAX_DEFAULT_SETTINGS_SLOTS: usize = 64;
let g_default_settings: [MAX_DEFAULT_SETTINGS_SLOTS]CallSettings = undefined;
let g_default_settings_count: usize = 0;

fn applyDefaultSettingsTransform(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: LanguageModelV2CallOptions
): !LanguageModelV2CallOptions {
    * = allocator;
    if (ctx_id >= g_default_settings_count) return opts;
    let def = g_default_settings[ctx_id];
    return LanguageModelV2CallOptions{
        system: opts.system,
        prompt_messages: opts.prompt_messages,
        max_output_tokens: opts.max_output_tokens orelse def.max_output_tokens,
        temperature: opts.temperature orelse def.temperature,
        top_p: opts.top_p orelse def.top_p,
        top_k: opts.top_k orelse def.top_k,
        presence_penalty: opts.presence_penalty orelse def.presence_penalty,
        frequency_penalty: opts.frequency_penalty orelse def.frequency_penalty,
        stop_sequences: if (opts.stop_sequences.len == 0 && def.stop_sequences.len > 0) def.stop_sequences else opts.stop_sequences,
        seed: opts.seed orelse def.seed,
        tools: opts.tools,
        tool_choice: opts.tool_choice,
        response_format: opts.response_format,
        headers: opts.headers,
        provider_options: opts.provider_options,
    };
}

pub fn defaultSettingsMiddleware(defaults: CallSettings): LanguageModelMiddleware {
    if (g_default_settings_count >= MAX_DEFAULT_SETTINGS_SLOTS) {
        g_default_settings_count = 0;
    }
    let idx = g_default_settings_count;
    g_default_settings_count += 1;
    g_default_settings[idx] = defaults;
    return LanguageModelMiddleware{
        name: "defaultSettingsMiddleware",
        ctx_id: idx,
        transform_params: applyDefaultSettingsTransform,
    };
}

// ============================================================================
// Built-in Middleware 2: extractReasoningMiddleware (<think>...</think>)
// ============================================================================

pub struct ExtractReasoningOptions {
    tag_name: string = "think",
    separator: string = "\n",
}

const MAX_REASONING_SLOTS: usize = 64;
let g_reasoning_opts: [MAX_REASONING_SLOTS]ExtractReasoningOptions = undefined;
let g_reasoning_count: usize = 0;

pub struct ExtractedReasoning {
    reasoning: string = "",
    text: string = "",
}

pub fn extractReasoningTags(
    allocator: std.mem.Allocator,
    input: string,
    tag_name: string
): !ExtractedReasoning {
    let open_tag = try std.fmt.allocPrint(allocator, "<{s}>", .{tag_name});
    defer allocator.free(open_tag);
    let close_tag = try std.fmt.allocPrint(allocator, "</{s}>", .{tag_name});
    defer allocator.free(close_tag);

    let reasoning_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer reasoning_buf.deinit(allocator);
    let text_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer text_buf.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        let open_pos = std.mem.indexOfPos(u8, input, pos, open_tag);
        if (open_pos == null) {
            try text_buf.appendSlice(allocator, input[pos..]);
            break;
        }
        let op = open_pos.?;
        try text_buf.appendSlice(allocator, input[pos..op]);
        let content_start = op + open_tag.len;
        let close_pos = std.mem.indexOfPos(u8, input, content_start, close_tag);
        if (close_pos == null) {
            try reasoning_buf.appendSlice(allocator, input[content_start..]);
            break;
        }
        let cp = close_pos.?;
        if (reasoning_buf.items.len > 0) try reasoning_buf.append(allocator, '\n');
        try reasoning_buf.appendSlice(allocator, input[content_start..cp]);
        pos = cp + close_tag.len;
    }

    return ExtractedReasoning{
        reasoning: try reasoning_buf.toOwnedSlice(allocator),
        text: std.mem.trim(u8, try text_buf.toOwnedSlice(allocator), " \t\r\n"),
    };
}

fn postGenerateExtractReasoning(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    res: LanguageModelV2GenerateResult
): !LanguageModelV2GenerateResult {
    let tag = if (ctx_id < g_reasoning_count) g_reasoning_opts[ctx_id].tag_name else "think";
    let new_parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer new_parts.deinit(allocator);

    for (p of res.content) {
        if (p.kind == .Text) {
            let ex = try extractReasoningTags(allocator, p.text, tag);
            if (ex.reasoning.len > 0) {
                try new_parts.append(allocator, ModelContentPart{ kind: .Reasoning, text: ex.reasoning });
            }
            if (ex.text.len > 0) {
                try new_parts.append(allocator, ModelContentPart{ kind: .Text, text: ex.text });
            }
        } else {
            try new_parts.append(allocator, p);
        }
    }

    return LanguageModelV2GenerateResult{
        content: try new_parts.toOwnedSlice(allocator),
        finish_reason: res.finish_reason,
        usage: res.usage,
        warnings: res.warnings,
        request: res.request,
        response: res.response,
        provider_metadata: res.provider_metadata,
        err_info: res.err_info,
    };
}

pub fn extractReasoningMiddleware(opts: ExtractReasoningOptions): LanguageModelMiddleware {
    if (g_reasoning_count >= MAX_REASONING_SLOTS) g_reasoning_count = 0;
    let idx = g_reasoning_count;
    g_reasoning_count += 1;
    g_reasoning_opts[idx] = opts;
    return LanguageModelMiddleware{
        name: "extractReasoningMiddleware",
        ctx_id: idx,
        post_generate: postGenerateExtractReasoning,
    };
}

// ============================================================================
// Built-in Middleware 3: simulateStreamingMiddleware
// ============================================================================

pub fn simulateStreamingMiddleware(chunk_size: usize): LanguageModelMiddleware {
    return LanguageModelMiddleware{
        name: "simulateStreamingMiddleware",
        simulate_streaming: true,
        simulate_chunk_size: if (chunk_size == 0) 8 else chunk_size,
    };
}

fn convertGenerateResultToSimulatedStream(
    allocator: std.mem.Allocator,
    gen: LanguageModelV2GenerateResult,
    chunk_size: usize
): !LanguageModelV2StreamResult {
    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);

    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .StreamStart,
        warnings: gen.warnings,
    });
    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .ResponseMetadata,
        response_metadata: gen.response,
    });

    for (c of gen.content) {
        switch (c.kind) {
            .Text => {
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "sim-text-0" });
                let pos: usize = 0;
                while (pos < c.text.len) {
                    let end = pos + chunk_size;
                    if (end > c.text.len) end = c.text.len;
                    try parts.append(allocator, LanguageModelV2StreamPart{
                        kind: .TextDelta,
                        id: "sim-text-0",
                        delta: c.text[pos..end],
                    });
                    pos = end;
                }
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "sim-text-0" });
            },
            .Reasoning => {
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: "sim-reason-0" });
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "sim-reason-0", delta: c.text });
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "sim-reason-0" });
            },
            .ToolCall => {
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ToolCall,
                    tool_call_id: c.tool_call_id,
                    tool_name: c.tool_name,
                    input_json: c.input_json,
                });
            },
            else => {},
        }
    }

    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: gen.finish_reason,
        usage: gen.usage,
        provider_metadata: gen.provider_metadata,
    });

    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
        request: gen.request,
        response: gen.response,
        err_info: gen.err_info,
    };
}

// ============================================================================
// Built-in Middleware 4: extractJsonMiddleware (strips ```json fences)
// ============================================================================

fn postGenerateExtractJson(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    res: LanguageModelV2GenerateResult
): !LanguageModelV2GenerateResult {
    * = ctx_id;
    let new_parts = try allocator.alloc(ModelContentPart, res.content.len);
    let i: usize = 0;
    while (i < res.content.len) {
        new_parts[i] = res.content[i];
        if (new_parts[i].kind == .Text) {
            new_parts[i].text = stripMarkdownCodeFence(new_parts[i].text);
        }
        i += 1;
    }
    return LanguageModelV2GenerateResult{
        content: new_parts,
        finish_reason: res.finish_reason,
        usage: res.usage,
        warnings: res.warnings,
        request: res.request,
        response: res.response,
        provider_metadata: res.provider_metadata,
        err_info: res.err_info,
    };
}

pub fn extractJsonMiddleware(): LanguageModelMiddleware {
    return LanguageModelMiddleware{
        name: "extractJsonMiddleware",
        post_generate: postGenerateExtractJson,
    };
}

// ============================================================================
// Built-in Middleware 5: addToolInputExamplesMiddleware
// ============================================================================

fn transformAddToolExamples(
    allocator: std.mem.Allocator,
    ctx_id: usize,
    opts: LanguageModelV2CallOptions
): !LanguageModelV2CallOptions {
    * = ctx_id;
    if (opts.tools.len == 0) return opts;
    let new_tools = try allocator.alloc(ModelToolSpec, opts.tools.len);
    let i: usize = 0;
    while (i < opts.tools.len) {
        new_tools[i] = opts.tools[i];
        if (new_tools[i].input_schema_json.len > 2) {
            new_tools[i].description = try std.fmt.allocPrint(
                allocator,
                "{s}\nInput schema: {s}",
                .{ new_tools[i].description, new_tools[i].input_schema_json }
            );
        }
        i += 1;
    }
    return LanguageModelV2CallOptions{
        system: opts.system,
        prompt_messages: opts.prompt_messages,
        max_output_tokens: opts.max_output_tokens,
        temperature: opts.temperature,
        top_p: opts.top_p,
        top_k: opts.top_k,
        presence_penalty: opts.presence_penalty,
        frequency_penalty: opts.frequency_penalty,
        stop_sequences: opts.stop_sequences,
        seed: opts.seed,
        tools: new_tools,
        tool_choice: opts.tool_choice,
        response_format: opts.response_format,
        headers: opts.headers,
        provider_options: opts.provider_options,
    };
}

pub fn addToolInputExamplesMiddleware(): LanguageModelMiddleware {
    return LanguageModelMiddleware{
        name: "addToolInputExamplesMiddleware",
        transform_params: transformAddToolExamples,
    };
}

// OpenAI-Compatible Wire Codec (Chat Completions Response Parser, SSE Delta Stream Parser,
// Embeddings/Images/Speech/Error Response Translators)
// Pure data transformation bridging OpenAI wire JSON <-> AI SDK LanguageModelV2 types.

import { strEq } from "cap:ascii";
import { AIError, apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    InputTokenDetails,
    OutputTokenDetails,
    ResponseMetadata,
    ModelContentPart,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamPart,
    LanguageModelV2StreamResult,
    EmbeddingModelV2Result,
    EmbeddingModelUsage,
    parseJson,
    parseFinishReason,
} from "./types.cp";
import { parseSseStream, trimWhitespace, currentTimeMs } from "./util.cp";
const std = @import("std");

// ============================================================================
// Parse OpenAI Chat Completions JSON Response -> LanguageModelV2GenerateResult
// ============================================================================

pub fn parseOpenAIChatResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "OpenAI API error";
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
                    fin_reason = mapOpenAIFinishReason(fr);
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

    let usage = parseOpenAIUsage(root.getField("usage"));

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: usage,
        response: ResponseMetadata{
            id: resp_id,
            timestamp_ms: if (created_s > 0) created_s * 1000 else currentTimeMs(),
            model_id: model_id,
        },
    };
}

pub fn mapOpenAIFinishReason(raw: string): FinishReason {
    if (strEq(raw, "stop")) return .Stop;
    if (strEq(raw, "length")) return .Length;
    if (strEq(raw, "content_filter")) return .ContentFilter;
    if (strEq(raw, "tool_calls") || strEq(raw, "function_call")) return .ToolCalls;
    return parseFinishReason(raw);
}

pub fn parseOpenAIUsage(usage_opt: JSONValue?): LanguageModelUsage {
    let u = usage_opt orelse return LanguageModelUsage.zero();
    let in_toks: u64 = if (v := u.getIntField("prompt_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let out_toks: u64 = if (v := u.getIntField("completion_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let tot_toks: u64 = if (v := u.getIntField("total_tokens")) @intCast(if (v < 0) 0 else v) else in_toks + out_toks;

    let cached_toks: u64 = 0;
    if (pd := u.getField("prompt_tokens_details")) {
        if (ct := pd.getIntField("cached_tokens")) {
            if (ct > 0) cached_toks = @intCast(ct);
        }
    }

    let reason_toks: u64 = 0;
    if (cd := u.getField("completion_tokens_details")) {
        if (rt := cd.getIntField("reasoning_tokens")) {
            if (rt > 0) reason_toks = @intCast(rt);
        }
    }

    return LanguageModelUsage{
        input_tokens: in_toks,
        output_tokens: out_toks,
        total_tokens: tot_toks,
        reasoning_tokens: reason_toks,
        cached_input_tokens: cached_toks,
        input_details: InputTokenDetails{
            no_cache_tokens: if (in_toks > cached_toks) in_toks - cached_toks else 0,
            cache_read_tokens: cached_toks,
        },
        output_details: OutputTokenDetails{
            text_tokens: if (out_toks > reason_toks) out_toks - reason_toks else 0,
            reasoning_tokens: reason_toks,
        },
    };
}

// ============================================================================
// Parse OpenAI Chat Completions SSE Stream -> LanguageModelV2StreamResult
// ============================================================================

struct OpenAIToolAccum {
    index: i64 = 0,
    id: string = "",
    name: string = "",
    args: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
}

pub fn parseOpenAIChatSseStream(
    allocator: std.mem.Allocator,
    sse_raw: string
): !LanguageModelV2StreamResult {
    let events = try parseSseStream(allocator, sse_raw);
    defer { unsafe { allocator.free(events); } }

    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);

    let tool_accums = std.ArrayListUnmanaged(OpenAIToolAccum).empty;
    defer {
        for (ta of tool_accums.items) {
            let mut_ta = ta;
            mut_ta.args.deinit(allocator);
        }
        tool_accums.deinit(allocator);
    }

    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });

    let text_started: bool = false;
    let reasoning_started: bool = false;
    let fin_reason: FinishReason = .Stop;
    let usage = LanguageModelUsage.zero();
    let resp_meta = ResponseMetadata{};

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0) continue;
        if (strEq(data, "[DONE]")) break;

        let chunk = parseJson(allocator, data) catch continue;
        if (resp_meta.id.len == 0) {
            if (cid := chunk.getStringField("id")) resp_meta.id = cid;
            if (mid := chunk.getStringField("model")) resp_meta.model_id = mid;
            if (resp_meta.id.len > 0) {
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ResponseMetadata,
                    response_metadata: resp_meta,
                });
            }
        }
        if (u := chunk.getField("usage")) {
            if (!u.isNull()) usage = parseOpenAIUsage(u);
        }
        if (choices_jv := chunk.getField("choices")) {
            if (choices := choices_jv.asArray()) {
                if (choices.len > 0) {
                    let c0 = choices[0];
                    if (fr := c0.getStringField("finish_reason")) {
                        if (fr.len > 0) fin_reason = mapOpenAIFinishReason(fr);
                    }
                    if (delta := c0.getField("delta")) {
                        if (rc := delta.getStringField("reasoning_content")) {
                            if (rc.len > 0) {
                                if (!reasoning_started) {
                                    reasoning_started = true;
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: "r-0" });
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "r-0", delta: rc });
                            }
                        }
                        if (tc := delta.getStringField("content")) {
                            if (tc.len > 0) {
                                if (!text_started) {
                                    text_started = true;
                                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "t-0" });
                                }
                                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "t-0", delta: tc });
                            }
                        }
                        if (tcs_jv := delta.getField("tool_calls")) {
                            if (tcs := tcs_jv.asArray()) {
                                for (tcd of tcs) {
                                    let idx = tcd.getIntField("index") orelse 0;
                                    let slot = try getOrCreateToolAccum(allocator, &tool_accums, idx);
                                    if (tid := tcd.getStringField("id")) {
                                        if (tid.len > 0) slot.id = tid;
                                    }
                                    if (fn_obj := tcd.getField("function")) {
                                        if (fname := fn_obj.getStringField("name")) {
                                            if (fname.len > 0) {
                                                slot.name = fname;
                                                try parts.append(allocator, LanguageModelV2StreamPart{
                                                    kind: .ToolInputStart,
                                                    tool_call_id: slot.id,
                                                    tool_name: slot.name,
                                                });
                                            }
                                        }
                                        if (fargs := fn_obj.getStringField("arguments")) {
                                            if (fargs.len > 0) {
                                                try slot.args.appendSlice(allocator, fargs);
                                                try parts.append(allocator, LanguageModelV2StreamPart{
                                                    kind: .ToolInputDelta,
                                                    tool_call_id: slot.id,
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
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: "r-0" });
    }
    if (text_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "t-0" });
    }
    for (ta of tool_accums.items) {
        let args_copy = try unsafe { allocator.dupe(u8, ta.args.items) };
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ToolInputEnd, tool_call_id: ta.id });
        try parts.append(allocator, LanguageModelV2StreamPart{
            kind: .ToolCall,
            tool_call_id: ta.id,
            tool_name: ta.name,
            input_json: args_copy,
        });
    }

    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: fin_reason,
        usage: usage,
    });

    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
        response: resp_meta,
    };
}

fn getOrCreateToolAccum(
    allocator: std.mem.Allocator,
    list: *std.ArrayListUnmanaged(OpenAIToolAccum),
    idx: i64
): !*OpenAIToolAccum {
    let i: usize = 0;
    while (i < list.items.len) {
        if (list.items[i].index == idx) return &list.items[i];
        i += 1;
    }
    try list.append(allocator, OpenAIToolAccum{ index: idx });
    return &list.items[list.items.len - 1];
}

// ============================================================================
// Parse OpenAI Embeddings JSON Response -> EmbeddingModelV2Result
// ============================================================================

pub fn parseOpenAIEmbeddingResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !EmbeddingModelV2Result {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "OpenAI Embedding API error";
        return EmbeddingModelV2Result{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let vectors = std.ArrayListUnmanaged([]const f64).empty;
    errdefer vectors.deinit(allocator);

    if (data_jv := root.getField("data")) {
        if (arr := data_jv.asArray()) {
            for (item of arr) {
                if (emb_jv := item.getField("embedding")) {
                    if (nums := emb_jv.asArray()) {
                        let vec = try unsafe { allocator.alloc(f64, nums.len) };
                        let i: usize = 0;
                        while (i < nums.len) {
                            vec[i] = nums[i].asFloat() orelse 0.0;
                            i += 1;
                        }
                        try vectors.append(allocator, vec);
                    }
                }
            }
        }
    }

    let toks: u64 = 0;
    if (u := root.getField("usage")) {
        if (pt := u.getIntField("prompt_tokens")) {
            if (pt > 0) toks = @intCast(pt);
        }
    }

    return EmbeddingModelV2Result{
        embeddings: try vectors.toOwnedSlice(allocator),
        usage: EmbeddingModelUsage{ tokens: toks },
        response: ResponseMetadata{
            model_id: root.getStringField("model") orelse "",
            timestamp_ms: currentTimeMs(),
        },
    };
}

// Anthropic Messages API Wire Codec (Response Parser & SSE Stream Event Parser)
// Pure data transformation bridging Anthropic Messages wire JSON <-> AI SDK LanguageModelV2 types.

import { strEq } from "cap:ascii";
import { apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    FinishReason,
    LanguageModelUsage,
    InputTokenDetails,
    OutputTokenDetails,
    ResponseMetadata,
    ModelContentPart,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamPart,
    LanguageModelV2StreamResult,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { parseSseStream, trimWhitespace, currentTimeMs } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub fn mapAnthropicStopReason(raw: string): FinishReason {
    if (strEq(raw, "end_turn") || strEq(raw, "stop_sequence")) return .Stop;
    if (strEq(raw, "max_tokens")) return .Length;
    if (strEq(raw, "tool_use")) return .ToolCalls;
    if (strEq(raw, "refusal")) return .ContentFilter;
    return .Unknown;
}

pub fn parseAnthropicUsage(usage_opt: JSONValue?): LanguageModelUsage {
    let u = usage_opt orelse return LanguageModelUsage.zero();
    let in_toks: u64 = if (v := u.getIntField("input_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let out_toks: u64 = if (v := u.getIntField("output_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let cache_read: u64 = if (v := u.getIntField("cache_read_input_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let cache_write: u64 = if (v := u.getIntField("cache_creation_input_tokens")) @intCast(if (v < 0) 0 else v) else 0;
    let total_in = in_toks + cache_read + cache_write;
    return LanguageModelUsage{
        input_tokens: total_in,
        output_tokens: out_toks,
        total_tokens: total_in + out_toks,
        cached_input_tokens: cache_read,
        input_details: InputTokenDetails{
            no_cache_tokens: in_toks,
            cache_read_tokens: cache_read,
            cache_write_tokens: cache_write,
        },
        output_details: OutputTokenDetails{
            text_tokens: out_toks,
        },
    };
}

pub fn parseAnthropicMessageResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (t := root.getStringField("type")) {
        if (strEq(t, "error")) {
            let msg: string = "Anthropic API error";
            if (eo := root.getField("error")) {
                msg = eo.getStringField("message") orelse msg;
            }
            return LanguageModelV2GenerateResult{
                err_info: apiCallError(APICallErrorParams{
                    message: msg,
                    response_body: raw_json,
                }),
            };
        }
    }

    let resp_id = root.getStringField("id") orelse "";
    let model_id = root.getStringField("model") orelse "";
    let fin_reason = mapAnthropicStopReason(root.getStringField("stop_reason") orelse "");

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);

    if (content_jv := root.getField("content")) {
        if (blocks := content_jv.asArray()) {
            for (blk of blocks) {
                let btype = blk.getStringField("type") orelse "";
                if (strEq(btype, "text")) {
                    try parts.append(allocator, ModelContentPart{
                        kind: .Text,
                        text: blk.getStringField("text") orelse "",
                    });
                } else if (strEq(btype, "thinking")) {
                    try parts.append(allocator, ModelContentPart{
                        kind: .Reasoning,
                        text: blk.getStringField("thinking") orelse "",
                    });
                } else if (strEq(btype, "tool_use")) {
                    let tcid = blk.getStringField("id") orelse "";
                    let tname = blk.getStringField("name") orelse "";
                    let inp_jv = blk.getField("input") orelse JSONValue.nil();
                    let inp_json = try stringifyJson(allocator, inp_jv);
                    try parts.append(allocator, ModelContentPart{
                        kind: .ToolCall,
                        tool_call_id: tcid,
                        tool_name: tname,
                        input_json: inp_json,
                    });
                }
            }
        }
    }

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: parseAnthropicUsage(root.getField("usage")),
        response: ResponseMetadata{
            id: resp_id,
            timestamp_ms: currentTimeMs(),
            model_id: model_id,
        },
    };
}

struct AnthropicBlockState {
    index: i64 = 0,
    kind: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    json_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
}

pub fn parseAnthropicSseStream(
    allocator: std.mem.Allocator,
    sse_raw: string
): !LanguageModelV2StreamResult {
    let events = try parseSseStream(allocator, sse_raw);
    defer { unsafe { allocator.free(events); } }

    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);

    let blocks = ManagedVec<AnthropicBlockState>.init(allocator);
    defer {
        for (b of blocks.items) {
            let mb = b;
            mb.json_buf.deinit(allocator);
        }
        blocks.deinit();
    }

    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });

    let resp_meta = ResponseMetadata{};
    let usage = LanguageModelUsage.zero();
    let fin_reason: FinishReason = .Stop;

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0) continue;
        let obj = parseJson(allocator, data) catch continue;
        let etype = obj.getStringField("type") orelse ev.event;

        if (strEq(etype, "message_start")) {
            if (msg := obj.getField("message")) {
                resp_meta.id = msg.getStringField("id") orelse "";
                resp_meta.model_id = msg.getStringField("model") orelse "";
                resp_meta.timestamp_ms = currentTimeMs();
                usage = parseAnthropicUsage(msg.getField("usage"));
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ResponseMetadata,
                    response_metadata: resp_meta,
                });
            }
        } else if (strEq(etype, "content_block_start")) {
            let idx = obj.getIntField("index") orelse 0;
            if (cb := obj.getField("content_block")) {
                let ctype = cb.getStringField("type") orelse "";
                let bid = try std.fmt.allocPrint(allocator, "blk-{d}", .{idx});
                if (strEq(ctype, "text")) {
                    try blocks.push(AnthropicBlockState{ index: idx, kind: "text" });
                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: bid });
                } else if (strEq(ctype, "thinking")) {
                    try blocks.push(AnthropicBlockState{ index: idx, kind: "thinking" });
                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningStart, id: bid });
                } else if (strEq(ctype, "tool_use")) {
                    let tcid = cb.getStringField("id") orelse bid;
                    let tname = cb.getStringField("name") orelse "";
                    try blocks.push(AnthropicBlockState{
                        index: idx,
                        kind: "tool_use",
                        tool_call_id: tcid,
                        tool_name: tname,
                    });
                    try parts.append(allocator, LanguageModelV2StreamPart{
                        kind: .ToolInputStart,
                        tool_call_id: tcid,
                        tool_name: tname,
                    });
                }
            }
        } else if (strEq(etype, "content_block_delta")) {
            let idx = obj.getIntField("index") orelse 0;
            if (delta := obj.getField("delta")) {
                let dtype = delta.getStringField("type") orelse "";
                let bid = try std.fmt.allocPrint(allocator, "blk-{d}", .{idx});
                if (strEq(dtype, "text_delta")) {
                    let txt = delta.getStringField("text") orelse "";
                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: bid, delta: txt });
                } else if (strEq(dtype, "thinking_delta")) {
                    let th = delta.getStringField("thinking") orelse "";
                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: bid, delta: th });
                } else if (strEq(dtype, "input_json_delta")) {
                    let pj = delta.getStringField("partial_json") orelse "";
                    let bi: usize = 0;
                    while (bi < blocks.items.len) {
                        if (blocks.items[bi].index == idx) {
                            try blocks.items[bi].json_buf.appendSlice(allocator, pj);
                            try parts.append(allocator, LanguageModelV2StreamPart{
                                kind: .ToolInputDelta,
                                tool_call_id: blocks.items[bi].tool_call_id,
                                delta: pj,
                            });
                            break;
                        }
                        bi += 1;
                    }
                }
            }
        } else if (strEq(etype, "content_block_stop")) {
            let idx = obj.getIntField("index") orelse 0;
            let bid = try std.fmt.allocPrint(allocator, "blk-{d}", .{idx});
            let bi: usize = 0;
            while (bi < blocks.items.len) {
                if (blocks.items[bi].index == idx) {
                    if (strEq(blocks.items[bi].kind, "text")) {
                        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: bid });
                    } else if (strEq(blocks.items[bi].kind, "thinking")) {
                        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningEnd, id: bid });
                    } else if (strEq(blocks.items[bi].kind, "tool_use")) {
                        let args = try unsafe { allocator.dupe(u8, blocks.items[bi].json_buf.items) };
                        try parts.append(allocator, LanguageModelV2StreamPart{
                            kind: .ToolInputEnd,
                            tool_call_id: blocks.items[bi].tool_call_id,
                        });
                        try parts.append(allocator, LanguageModelV2StreamPart{
                            kind: .ToolCall,
                            tool_call_id: blocks.items[bi].tool_call_id,
                            tool_name: blocks.items[bi].tool_name,
                            input_json: if (args.len > 0) args else "{}",
                        });
                    }
                    break;
                }
                bi += 1;
            }
        } else if (strEq(etype, "message_delta")) {
            if (delta := obj.getField("delta")) {
                if (sr := delta.getStringField("stop_reason")) {
                    fin_reason = mapAnthropicStopReason(sr);
                }
            }
            if (u := obj.getField("usage")) {
                if (ot := u.getIntField("output_tokens")) {
                    if (ot > 0) {
                        usage.output_tokens = @intCast(ot);
                        usage.total_tokens = usage.input_tokens + usage.output_tokens;
                    }
                }
            }
        } else if (strEq(etype, "error")) {
            let emsg: string = "Anthropic stream error";
            if (eo := obj.getField("error")) {
                emsg = eo.getStringField("message") orelse emsg;
            }
            try parts.append(allocator, LanguageModelV2StreamPart{ kind: .Error, error_message: emsg });
        }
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

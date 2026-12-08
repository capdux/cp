// AWS Bedrock Converse & ConverseStream Wire Codec
// Pure data transformation bridging Bedrock Converse JSON + EventStream chunks <-> AI SDK types.

import { strEq } from "cap:ascii";
import { apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    ResponseMetadata,
    ModelContentPart,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamPart,
    LanguageModelV2StreamResult,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { currentTimeMs } from "./util.cp";
const std = @import("std");

pub fn mapBedrockStopReason(raw: string): FinishReason {
    if (strEq(raw, "end_turn") || strEq(raw, "stop_sequence")) return .Stop;
    if (strEq(raw, "max_tokens")) return .Length;
    if (strEq(raw, "tool_use")) return .ToolCalls;
    if (strEq(raw, "guardrail_intervened") || strEq(raw, "content_filtered")) return .ContentFilter;
    return .Unknown;
}

pub fn serializeToBedrockConverseRequest(
    allocator: std.mem.Allocator,
    opts: LanguageModelV2CallOptions
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    if (opts.system.len > 0) {
        let se = try allocator.alloc(JSONEntry, 1);
        se[0] = JSONEntry{ key: "text", value: JSONValue.fromString(opts.system) };
        let sarr = try allocator.alloc(JSONValue, 1);
        sarr[0] = JSONValue.fromObject(se);
        try root.append(allocator, JSONEntry{ key: "system", value: JSONValue.fromArray(sarr) });
    }

    let msgs = std.ArrayListUnmanaged(JSONValue).empty;
    defer msgs.deinit(allocator);
    for (pm of opts.prompt_messages) {
        if (strEq(pm.role, "system")) continue;
        let role = if (strEq(pm.role, "assistant")) "assistant" else "user";
        let block_e = try allocator.alloc(JSONEntry, 1);
        block_e[0] = JSONEntry{ key: "text", value: JSONValue.fromString(if (strEq(pm.role, "tool")) pm.tool_output_json else pm.content) };
        let barr = try allocator.alloc(JSONValue, 1);
        barr[0] = JSONValue.fromObject(block_e);

        let me = try allocator.alloc(JSONEntry, 2);
        me[0] = JSONEntry{ key: "role", value: JSONValue.fromString(role) };
        me[1] = JSONEntry{ key: "content", value: JSONValue.fromArray(barr) };
        try msgs.append(allocator, JSONValue.fromObject(me));
    }
    try root.append(allocator, JSONEntry{ key: "messages", value: JSONValue.fromArray(msgs.items) });

    let inf = std.ArrayListUnmanaged(JSONEntry).empty;
    defer inf.deinit(allocator);
    if (mt := opts.max_output_tokens) {
        try inf.append(allocator, JSONEntry{ key: "maxTokens", value: JSONValue.fromInt(@intCast(mt)) });
    }
    if (temp := opts.temperature) {
        try inf.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    }
    if (tp := opts.top_p) {
        try inf.append(allocator, JSONEntry{ key: "topP", value: JSONValue.fromFloat(tp) });
    }
    if (opts.stop_sequences.len > 0) {
        let ss = try allocator.alloc(JSONValue, opts.stop_sequences.len);
        let i: usize = 0;
        while (i < opts.stop_sequences.len) {
            ss[i] = JSONValue.fromString(opts.stop_sequences[i]);
            i += 1;
        }
        try inf.append(allocator, JSONEntry{ key: "stopSequences", value: JSONValue.fromArray(ss) });
    }
    if (inf.items.len > 0) {
        try root.append(allocator, JSONEntry{ key: "inferenceConfig", value: JSONValue.fromObject(inf.items) });
    }

    if (opts.tools.len > 0) {
        let tlist = try allocator.alloc(JSONValue, opts.tools.len);
        let i: usize = 0;
        while (i < opts.tools.len) {
            let t = opts.tools[i];
            let schema_jv = parseJson(allocator, t.input_schema_json) catch JSONValue.nil();
            let j_e = try allocator.alloc(JSONEntry, 1);
            j_e[0] = JSONEntry{ key: "json", value: schema_jv };
            let spec_e = try allocator.alloc(JSONEntry, 3);
            spec_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(t.name) };
            spec_e[1] = JSONEntry{ key: "description", value: JSONValue.fromString(t.description) };
            spec_e[2] = JSONEntry{ key: "inputSchema", value: JSONValue.fromObject(j_e) };
            let wrap_e = try allocator.alloc(JSONEntry, 1);
            wrap_e[0] = JSONEntry{ key: "toolSpec", value: JSONValue.fromObject(spec_e) };
            tlist[i] = JSONValue.fromObject(wrap_e);
            i += 1;
        }
        let tc_e = try allocator.alloc(JSONEntry, 1);
        tc_e[0] = JSONEntry{ key: "tools", value: JSONValue.fromArray(tlist) };
        try root.append(allocator, JSONEntry{ key: "toolConfig", value: JSONValue.fromObject(tc_e) });
    }

    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

pub fn parseBedrockUsage(usage_opt: JSONValue?): LanguageModelUsage {
    let u = usage_opt orelse return LanguageModelUsage.zero();
    let in_t: u64 = if (v := u.getIntField("inputTokens")) @intCast(if (v < 0) 0 else v) else 0;
    let out_t: u64 = if (v := u.getIntField("outputTokens")) @intCast(if (v < 0) 0 else v) else 0;
    let tot_t: u64 = if (v := u.getIntField("totalTokens")) @intCast(if (v < 0) 0 else v) else in_t + out_t;
    let cached: u64 = if (v := u.getIntField("cacheReadInputTokens")) @intCast(if (v < 0) 0 else v) else 0;
    return LanguageModelUsage{
        input_tokens: in_t,
        output_tokens: out_t,
        total_tokens: tot_t,
        cached_input_tokens: cached,
    };
}

pub fn parseBedrockConverseResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (msg := root.getStringField("message")) {
        if (!root.hasField("output")) {
            return LanguageModelV2GenerateResult{
                err_info: apiCallError(APICallErrorParams{
                    message: msg,
                    response_body: raw_json,
                }),
            };
        }
    }

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);
    let fin_reason = mapBedrockStopReason(root.getStringField("stopReason") orelse "");

    if (output := root.getField("output")) {
        if (msg := output.getField("message")) {
            if (c_jv := msg.getField("content")) {
                if (blocks := c_jv.asArray()) {
                    for (blk of blocks) {
                        if (txt := blk.getStringField("text")) {
                            try parts.append(allocator, ModelContentPart{ kind: .Text, text: txt });
                        }
                        if (rc := blk.getField("reasoningContent")) {
                            if (rt := rc.getField("reasoningText")) {
                                if (t := rt.getStringField("text")) {
                                    try parts.append(allocator, ModelContentPart{ kind: .Reasoning, text: t });
                                }
                            }
                        }
                        if (tu := blk.getField("toolUse")) {
                            let tid = tu.getStringField("toolUseId") orelse "";
                            let tname = tu.getStringField("name") orelse "";
                            let tinp = tu.getField("input") orelse JSONValue.nil();
                            let tinp_json = try stringifyJson(allocator, tinp);
                            try parts.append(allocator, ModelContentPart{
                                kind: .ToolCall,
                                tool_call_id: tid,
                                tool_name: tname,
                                input_json: tinp_json,
                            });
                        }
                    }
                }
            }
        }
    }

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: parseBedrockUsage(root.getField("usage")),
        response: ResponseMetadata{
            timestamp_ms: currentTimeMs(),
        },
    };
}

// ============================================================================
// AWS EventStream Binary Frame Decoder (for ConverseStream)
// ============================================================================

pub struct EventStreamMessage {
    event_type: string = "",
    content_type: string = "",
    payload: []const u8 = [],
}

pub fn decodeEventStreamFrame(raw: []const u8): !EventStreamMessage {
    if (raw.len < 16) return error.IncompleteEventStreamFrame;
    let total_len: usize = std.mem.readInt(u32, raw[0..4], .big);
    let headers_len: usize = std.mem.readInt(u32, raw[4..8], .big);
    if (total_len < 16 || total_len > raw.len) return error.InvalidEventStreamLength;
    if (12 + headers_len + 4 > total_len) return error.InvalidEventStreamHeaders;

    let ev_type: string = "";
    let content_type: string = "";

    let pos: usize = 12;
    let headers_end = 12 + headers_len;
    while (pos < headers_end) {
        let name_len: usize = raw[pos];
        pos += 1;
        if (pos + name_len >= headers_end) break;
        let name = raw[pos .. pos + name_len];
        pos += name_len;
        let val_type = raw[pos];
        pos += 1;
        if (val_type == 7) {
            // UTF-8 String header value
            if (pos + 2 > headers_end) break;
            let vlen: usize = std.mem.readInt(u16, raw[pos .. pos + 2][0..2], .big);
            pos += 2;
            if (pos + vlen > headers_end) break;
            let val = raw[pos .. pos + vlen];
            pos += vlen;
            if (strEq(name, ":event-type")) ev_type = val;
            if (strEq(name, ":content-type")) content_type = val;
        } else {
            break;
        }
    }

    let payload_start = headers_end;
    let payload_end = total_len - 4;
    return EventStreamMessage{
        event_type: ev_type,
        content_type: content_type,
        payload: raw[payload_start..payload_end],
    };
}

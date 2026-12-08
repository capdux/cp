// Cohere v2 Chat, Embed & Rerank Wire Codec
// Pure data transformation bridging Cohere v2 JSON payloads <-> AI SDK V2 types.

import { strEq } from "cap:ascii";
import { apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    EmbeddingModelUsage,
    ResponseMetadata,
    ModelContentPart,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    EmbeddingModelV2Result,
    RerankingModelV2CallOptions,
    RerankingModelV2Result,
    ModelRankedItem,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { currentTimeMs } from "./util.cp";
const std = @import("std");

pub fn mapCohereFinishReason(raw: string): FinishReason {
    if (strEq(raw, "COMPLETE") || strEq(raw, "STOP_SEQUENCE")) return .Stop;
    if (strEq(raw, "MAX_TOKENS")) return .Length;
    if (strEq(raw, "TOOL_CALL")) return .ToolCalls;
    if (strEq(raw, "ERROR") || strEq(raw, "ERROR_TOXIC")) return .Error;
    return .Unknown;
}

pub fn serializeToCohereChatV2Request(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: LanguageModelV2CallOptions,
    stream: bool
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);
    try root.append(allocator, JSONEntry{ key: "model", value: JSONValue.fromString(model_id) });
    if (stream) try root.append(allocator, JSONEntry{ key: "stream", value: JSONValue.fromBool(true) });

    let msgs = std.ArrayListUnmanaged(JSONValue).empty;
    defer msgs.deinit(allocator);
    if (opts.system.len > 0) {
        let se = try allocator.alloc(JSONEntry, 2);
        se[0] = JSONEntry{ key: "role", value: JSONValue.fromString("system") };
        se[1] = JSONEntry{ key: "content", value: JSONValue.fromString(opts.system) };
        try msgs.append(allocator, JSONValue.fromObject(se));
    }
    for (pm of opts.prompt_messages) {
        let me = try allocator.alloc(JSONEntry, 2);
        me[0] = JSONEntry{ key: "role", value: JSONValue.fromString(pm.role) };
        me[1] = JSONEntry{ key: "content", value: JSONValue.fromString(if (strEq(pm.role, "tool")) pm.tool_output_json else pm.content) };
        try msgs.append(allocator, JSONValue.fromObject(me));
    }
    try root.append(allocator, JSONEntry{ key: "messages", value: JSONValue.fromArray(msgs.items) });

    if (temp := opts.temperature) try root.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    if (mt := opts.max_output_tokens) try root.append(allocator, JSONEntry{ key: "max_tokens", value: JSONValue.fromInt(@intCast(mt)) });
    if (tp := opts.top_p) try root.append(allocator, JSONEntry{ key: "p", value: JSONValue.fromFloat(tp) });
    if (tk := opts.top_k) try root.append(allocator, JSONEntry{ key: "k", value: JSONValue.fromInt(@intCast(tk)) });
    if (seed := opts.seed) try root.append(allocator, JSONEntry{ key: "seed", value: JSONValue.fromInt(seed) });

    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

pub fn parseCohereChatV2Response(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (!root.hasField("message")) {
        let msg = root.getStringField("message") orelse "Cohere API error";
        return LanguageModelV2GenerateResult{
            err_info: apiCallError(APICallErrorParams{ message: msg, response_body: raw_json }),
        };
    }

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);
    let fin_reason = mapCohereFinishReason(root.getStringField("finish_reason") orelse "");

    if (msg := root.getField("message")) {
        if (c_jv := msg.getField("content")) {
            if (blocks := c_jv.asArray()) {
                for (blk of blocks) {
                    let bt = blk.getStringField("type") orelse "";
                    if (strEq(bt, "text")) {
                        try parts.append(allocator, ModelContentPart{
                            kind: .Text,
                            text: blk.getStringField("text") orelse "",
                        });
                    }
                }
            }
        }
        if (tc_jv := msg.getField("tool_calls")) {
            if (tcs := tc_jv.asArray()) {
                for (tc of tcs) {
                    let tid = tc.getStringField("id") orelse "";
                    if (fn_obj := tc.getField("function")) {
                        try parts.append(allocator, ModelContentPart{
                            kind: .ToolCall,
                            tool_call_id: tid,
                            tool_name: fn_obj.getStringField("name") orelse "",
                            input_json: fn_obj.getStringField("arguments") orelse "{}",
                        });
                    }
                }
            }
        }
    }

    let usage = LanguageModelUsage.zero();
    if (u := root.getField("usage")) {
        if (toks := u.getField("tokens")) {
            let in_t: u64 = if (v := toks.getIntField("input_tokens")) @intCast(if (v < 0) 0 else v) else 0;
            let out_t: u64 = if (v := toks.getIntField("output_tokens")) @intCast(if (v < 0) 0 else v) else 0;
            usage = LanguageModelUsage.create(in_t, out_t);
        }
    }

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: usage,
        response: ResponseMetadata{
            id: root.getStringField("id") orelse "",
            timestamp_ms: currentTimeMs(),
        },
    };
}

pub fn serializeToCohereRerankRequest(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: RerankingModelV2CallOptions
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);
    try root.append(allocator, JSONEntry{ key: "model", value: JSONValue.fromString(model_id) });
    try root.append(allocator, JSONEntry{ key: "query", value: JSONValue.fromString(opts.query) });

    let docs = try allocator.alloc(JSONValue, opts.documents.len);
    let i: usize = 0;
    while (i < opts.documents.len) {
        docs[i] = JSONValue.fromString(opts.documents[i]);
        i += 1;
    }
    try root.append(allocator, JSONEntry{ key: "documents", value: JSONValue.fromArray(docs) });
    if (tn := opts.top_n) {
        try root.append(allocator, JSONEntry{ key: "top_n", value: JSONValue.fromInt(@intCast(tn)) });
    }
    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

pub fn parseCohereRerankResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !RerankingModelV2Result {
    let root = try parseJson(allocator, raw_json);
    let ranked = std.ArrayListUnmanaged(ModelRankedItem).empty;
    errdefer ranked.deinit(allocator);

    if (res_jv := root.getField("results")) {
        if (arr := res_jv.asArray()) {
            for (item of arr) {
                let idx_i = item.getIntField("index") orelse 0;
                let score = item.getFloatField("relevance_score") orelse 0.0;
                if (idx_i >= 0) {
                    try ranked.append(allocator, ModelRankedItem{
                        index: @intCast(idx_i),
                        relevance_score: score,
                    });
                }
            }
        }
    }

    return RerankingModelV2Result{
        ranking: try ranked.toOwnedSlice(allocator),
        response: ResponseMetadata{
            id: root.getStringField("id") orelse "",
            timestamp_ms: currentTimeMs(),
        },
    };
}

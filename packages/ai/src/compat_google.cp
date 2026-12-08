// Google Gemini / Vertex AI Wire Codec (Request Serializer, Response Parser & SSE Stream Parser)
// Pure data transformation bridging Gemini generateContent JSON <-> AI SDK LanguageModelV2 types.

import { strEq } from "cap:ascii";
import { apiCallError, APICallErrorParams } from "./errors.cp";
import {
    JSONValue,
    JSONEntry,
    FinishReason,
    LanguageModelUsage,
    ResponseMetadata,
    Source,
    ModelContentPart,
    LanguageModelV2CallOptions,
    LanguageModelV2GenerateResult,
    LanguageModelV2StreamPart,
    LanguageModelV2StreamResult,
    parseJson,
    stringifyJson,
} from "./types.cp";
import { parseSseStream, trimWhitespace, currentTimeMs, generatePrefixedId } from "./util.cp";
const std = @import("std");

pub fn mapGeminiFinishReason(raw: string): FinishReason {
    if (strEq(raw, "STOP")) return .Stop;
    if (strEq(raw, "MAX_TOKENS")) return .Length;
    if (strEq(raw, "SAFETY") || strEq(raw, "RECITATION") || strEq(raw, "PROHIBITED_CONTENT") || strEq(raw, "BLOCKLIST")) return .ContentFilter;
    if (strEq(raw, "OTHER")) return .Other;
    return .Unknown;
}

pub fn serializeToGeminiRequest(
    allocator: std.mem.Allocator,
    opts: LanguageModelV2CallOptions
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    if (opts.system.len > 0) {
        let p0 = try allocator.alloc(JSONEntry, 1);
        p0[0] = JSONEntry{ key: "text", value: JSONValue.fromString(opts.system) };
        let parts_arr = try allocator.alloc(JSONValue, 1);
        parts_arr[0] = JSONValue.fromObject(p0);
        let sys_obj = try allocator.alloc(JSONEntry, 1);
        sys_obj[0] = JSONEntry{ key: "parts", value: JSONValue.fromArray(parts_arr) };
        try root.append(allocator, JSONEntry{ key: "systemInstruction", value: JSONValue.fromObject(sys_obj) });
    }

    let contents = std.ArrayListUnmanaged(JSONValue).empty;
    defer contents.deinit(allocator);

    for (pm of opts.prompt_messages) {
        if (strEq(pm.role, "system")) continue;
        let g_role = if (strEq(pm.role, "assistant")) "model" else "user";
        let p_e = try allocator.alloc(JSONEntry, 1);
        p_e[0] = JSONEntry{ key: "text", value: JSONValue.fromString(if (strEq(pm.role, "tool")) pm.tool_output_json else pm.content) };
        let p_arr = try allocator.alloc(JSONValue, 1);
        p_arr[0] = JSONValue.fromObject(p_e);

        let c_e = try allocator.alloc(JSONEntry, 2);
        c_e[0] = JSONEntry{ key: "role", value: JSONValue.fromString(g_role) };
        c_e[1] = JSONEntry{ key: "parts", value: JSONValue.fromArray(p_arr) };
        try contents.append(allocator, JSONValue.fromObject(c_e));
    }
    try root.append(allocator, JSONEntry{ key: "contents", value: JSONValue.fromArray(contents.items) });

    let gen_cfg = std.ArrayListUnmanaged(JSONEntry).empty;
    defer gen_cfg.deinit(allocator);
    if (temp := opts.temperature) {
        try gen_cfg.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    }
    if (tp := opts.top_p) {
        try gen_cfg.append(allocator, JSONEntry{ key: "topP", value: JSONValue.fromFloat(tp) });
    }
    if (tk := opts.top_k) {
        try gen_cfg.append(allocator, JSONEntry{ key: "topK", value: JSONValue.fromInt(@intCast(tk)) });
    }
    if (mt := opts.max_output_tokens) {
        try gen_cfg.append(allocator, JSONEntry{ key: "maxOutputTokens", value: JSONValue.fromInt(@intCast(mt)) });
    }
    if (opts.response_format.kind == .Json) {
        try gen_cfg.append(allocator, JSONEntry{ key: "responseMimeType", value: JSONValue.fromString("application/json") });
    }
    if (gen_cfg.items.len > 0) {
        try root.append(allocator, JSONEntry{ key: "generationConfig", value: JSONValue.fromObject(gen_cfg.items) });
    }

    if (opts.tools.len > 0) {
        let decls = try allocator.alloc(JSONValue, opts.tools.len);
        let i: usize = 0;
        while (i < opts.tools.len) {
            let t = opts.tools[i];
            let schema_jv = parseJson(allocator, t.input_schema_json) catch JSONValue.nil();
            let d_e = try allocator.alloc(JSONEntry, 3);
            d_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(t.name) };
            d_e[1] = JSONEntry{ key: "description", value: JSONValue.fromString(t.description) };
            d_e[2] = JSONEntry{ key: "parameters", value: schema_jv };
            decls[i] = JSONValue.fromObject(d_e);
            i += 1;
        }
        let wrap_e = try allocator.alloc(JSONEntry, 1);
        wrap_e[0] = JSONEntry{ key: "functionDeclarations", value: JSONValue.fromArray(decls) };
        let tools_arr = try allocator.alloc(JSONValue, 1);
        tools_arr[0] = JSONValue.fromObject(wrap_e);
        try root.append(allocator, JSONEntry{ key: "tools", value: JSONValue.fromArray(tools_arr) });
    }

    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

pub fn parseGeminiUsage(usage_opt: JSONValue?): LanguageModelUsage {
    let u = usage_opt orelse return LanguageModelUsage.zero();
    let in_t: u64 = if (v := u.getIntField("promptTokenCount")) @intCast(if (v < 0) 0 else v) else 0;
    let out_t: u64 = if (v := u.getIntField("candidatesTokenCount")) @intCast(if (v < 0) 0 else v) else 0;
    let tot_t: u64 = if (v := u.getIntField("totalTokenCount")) @intCast(if (v < 0) 0 else v) else in_t + out_t;
    let cached: u64 = if (v := u.getIntField("cachedContentTokenCount")) @intCast(if (v < 0) 0 else v) else 0;
    let think: u64 = if (v := u.getIntField("thoughtsTokenCount")) @intCast(if (v < 0) 0 else v) else 0;
    return LanguageModelUsage{
        input_tokens: in_t,
        output_tokens: out_t,
        total_tokens: tot_t,
        cached_input_tokens: cached,
        reasoning_tokens: think,
    };
}

pub fn parseGeminiResponse(
    allocator: std.mem.Allocator,
    raw_json: string
): !LanguageModelV2GenerateResult {
    let root = try parseJson(allocator, raw_json);
    if (err_obj := root.getField("error")) {
        let msg = err_obj.getStringField("message") orelse "Gemini API error";
        return LanguageModelV2GenerateResult{
            err_info: apiCallError(APICallErrorParams{
                message: msg,
                response_body: raw_json,
            }),
        };
    }

    let parts = std.ArrayListUnmanaged(ModelContentPart).empty;
    errdefer parts.deinit(allocator);
    let fin_reason: FinishReason = .Stop;

    if (cands_jv := root.getField("candidates")) {
        if (cands := cands_jv.asArray()) {
            if (cands.len > 0) {
                let c0 = cands[0];
                if (fr := c0.getStringField("finishReason")) {
                    fin_reason = mapGeminiFinishReason(fr);
                }
                if (content := c0.getField("content")) {
                    if (p_jv := content.getField("parts")) {
                        if (p_arr := p_jv.asArray()) {
                            for (p of p_arr) {
                                let is_thought = p.getBoolField("thought") orelse false;
                                if (txt := p.getStringField("text")) {
                                    try parts.append(allocator, ModelContentPart{
                                        kind: if (is_thought) .Reasoning else .Text,
                                        text: txt,
                                    });
                                }
                                if (fc := p.getField("functionCall")) {
                                    let fname = fc.getStringField("name") orelse "";
                                    let fargs = fc.getField("args") orelse JSONValue.nil();
                                    let fargs_json = try stringifyJson(allocator, fargs);
                                    let cid = try generatePrefixedId(allocator, "call", 10);
                                    try parts.append(allocator, ModelContentPart{
                                        kind: .ToolCall,
                                        tool_call_id: cid,
                                        tool_name: fname,
                                        input_json: fargs_json,
                                    });
                                    fin_reason = .ToolCalls;
                                }
                            }
                        }
                    }
                }
                // Extract grounding chunks as Sources
                if (gm := c0.getField("groundingMetadata")) {
                    if (gcs_jv := gm.getField("groundingChunks")) {
                        if (gcs := gcs_jv.asArray()) {
                            for (gc of gcs) {
                                if (web := gc.getField("web")) {
                                    let uri = web.getStringField("uri") orelse "";
                                    let title = web.getStringField("title") orelse "";
                                    if (uri.len > 0) {
                                        try parts.append(allocator, ModelContentPart{
                                            kind: .Source,
                                            source: Source{ kind: .Url, url: uri, title: title },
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

    return LanguageModelV2GenerateResult{
        content: try parts.toOwnedSlice(allocator),
        finish_reason: fin_reason,
        usage: parseGeminiUsage(root.getField("usageMetadata")),
        response: ResponseMetadata{
            model_id: root.getStringField("modelVersion") orelse "",
            timestamp_ms: currentTimeMs(),
        },
    };
}

pub fn parseGeminiSseStream(
    allocator: std.mem.Allocator,
    sse_raw: string
): !LanguageModelV2StreamResult {
    let events = try parseSseStream(allocator, sse_raw);
    defer allocator.free(events);

    let parts = std.ArrayListUnmanaged(LanguageModelV2StreamPart).empty;
    errdefer parts.deinit(allocator);
    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .StreamStart });

    let text_started: bool = false;
    let usage = LanguageModelUsage.zero();
    let fin_reason: FinishReason = .Stop;

    for (ev of events) {
        let data = trimWhitespace(ev.data);
        if (data.len == 0) continue;
        let gen = parseGeminiResponse(allocator, data) catch continue;
        if (!gen.usage.isEmpty()) usage = gen.usage;
        if (gen.finish_reason != .Unknown) fin_reason = gen.finish_reason;
        for (cp of gen.content) {
            if (cp.kind == .Text) {
                if (!text_started) {
                    text_started = true;
                    try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextStart, id: "g-0" });
                }
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextDelta, id: "g-0", delta: cp.text });
            } else if (cp.kind == .Reasoning) {
                try parts.append(allocator, LanguageModelV2StreamPart{ kind: .ReasoningDelta, id: "gr-0", delta: cp.text });
            } else if (cp.kind == .ToolCall) {
                try parts.append(allocator, LanguageModelV2StreamPart{
                    kind: .ToolCall,
                    tool_call_id: cp.tool_call_id,
                    tool_name: cp.tool_name,
                    input_json: cp.input_json,
                });
            }
        }
    }

    if (text_started) {
        try parts.append(allocator, LanguageModelV2StreamPart{ kind: .TextEnd, id: "g-0" });
    }
    try parts.append(allocator, LanguageModelV2StreamPart{
        kind: .Finish,
        finish_reason: fin_reason,
        usage: usage,
    });

    return LanguageModelV2StreamResult{
        parts: try parts.toOwnedSlice(allocator),
    };
}

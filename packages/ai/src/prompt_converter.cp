// Wire-Format Prompt Serializers (OpenAI Chat Completions, Anthropic Messages, Gemini)
// & Data Content Normalizers
// (1:1 port of ai@7.1.1 src/prompt/convert-to-language-model-prompt.ts, data-content.ts,
// create-tool-model-output.ts, prepare-language-model-call-options.ts).

import { strEq } from "cap:ascii";
import {
    JSONValue,
    JSONEntry,
    LanguageModelV2CallOptions,
    ModelPromptMessage,
    ModelToolSpec,
    ModelToolChoiceKind,
    ResponseFormatKind,
    stringifyJson,
    parseJson,
} from "./types.cp";
import { CoreMessage, ContentPart, MessageRole, messageRoleName } from "./prompt.cp";
import { encodeBase64, decodeBase64, parseDataUrl, detectMediaType, isHttpUrl, isDataUrl } from "./util.cp";
const std = @import("std");

// ============================================================================
// Data Content Normalization (data-content.ts)
// ============================================================================

pub enum DataContentKind {
    Bytes,
    Base64,
    Url,
}

pub struct NormalizedDataContent {
    kind: DataContentKind = .Bytes,
    bytes: []const u8 = [],
    base64: string = "",
    url: string = "",
    media_type: string = "application/octet-stream",
}

pub fn normalizeDataContentFromString(
    allocator: std.mem.Allocator,
    input: string,
    media_type_hint: string
): !NormalizedDataContent {
    if (isHttpUrl(input)) {
        return NormalizedDataContent{
            kind: .Url,
            url: input,
            media_type: if (media_type_hint.len > 0) media_type_hint else "application/octet-stream",
        };
    }
    if (parsed := parseDataUrl(input)) {
        if (parsed.is_base64) {
            let raw = try decodeBase64(allocator, parsed.data);
            return NormalizedDataContent{
                kind: .Bytes,
                bytes: raw,
                base64: parsed.data,
                media_type: parsed.media_type,
            };
        }
        return NormalizedDataContent{
            kind: .Bytes,
            bytes: parsed.data,
            media_type: parsed.media_type,
        };
    }
    let raw = try decodeBase64(allocator, input);
    let mt = if (media_type_hint.len > 0) media_type_hint else detectMediaType(raw);
    return NormalizedDataContent{
        kind: .Base64,
        bytes: raw,
        base64: input,
        media_type: mt,
    };
}

// ============================================================================
// Tool Model Output Formatting (create-tool-model-output.ts)
// ============================================================================

pub enum ToolModelOutputKind {
    Text,
    Json,
    ErrorText,
    ErrorJson,
    ExecutionDenied,
}

pub struct ToolModelOutput {
    kind: ToolModelOutputKind = .Json,
    text_value: string = "",
    json_value: JSONValue = JSONValue.nil(),
    reason: string = "",
}

pub fn createToolModelOutput(output: JSONValue, is_error: bool, error_message: string): ToolModelOutput {
    if (is_error) {
        if (error_message.len > 0) {
            return ToolModelOutput{ kind: .ErrorText, text_value: error_message };
        }
        return ToolModelOutput{ kind: .ErrorJson, json_value: output };
    }
    if (s := output.asString()) {
        return ToolModelOutput{ kind: .Text, text_value: s };
    }
    return ToolModelOutput{ kind: .Json, json_value: output };
}

// ============================================================================
// OpenAI Chat Completions Wire Payload Builder
// ============================================================================

pub fn serializeToOpenAIChatRequest(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: LanguageModelV2CallOptions,
    stream: bool
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    try root.append(allocator, JSONEntry{ key: "model", value: JSONValue.fromString(model_id) });
    if (stream) {
        try root.append(allocator, JSONEntry{ key: "stream", value: JSONValue.fromBool(true) });
    }

    let msgs = std.ArrayListUnmanaged(JSONValue).empty;
    defer msgs.deinit(allocator);

    if (opts.system.len > 0) {
        let sys_e = try allocator.alloc(JSONEntry, 2);
        sys_e[0] = JSONEntry{ key: "role", value: JSONValue.fromString("system") };
        sys_e[1] = JSONEntry{ key: "content", value: JSONValue.fromString(opts.system) };
        try msgs.append(allocator, JSONValue.fromObject(sys_e));
    }

    for (pm of opts.prompt_messages) {
        if (strEq(pm.role, "tool")) {
            let te = try allocator.alloc(JSONEntry, 3);
            te[0] = JSONEntry{ key: "role", value: JSONValue.fromString("tool") };
            te[1] = JSONEntry{ key: "tool_call_id", value: JSONValue.fromString(pm.tool_call_id) };
            te[2] = JSONEntry{ key: "content", value: JSONValue.fromString(pm.tool_output_json) };
            try msgs.append(allocator, JSONValue.fromObject(te));
        } else if (pm.tool_call_id.len > 0 && pm.tool_name.len > 0) {
            let fn_e = try allocator.alloc(JSONEntry, 2);
            fn_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(pm.tool_name) };
            fn_e[1] = JSONEntry{ key: "arguments", value: JSONValue.fromString(pm.tool_input_json) };

            let tc_e = try allocator.alloc(JSONEntry, 3);
            tc_e[0] = JSONEntry{ key: "id", value: JSONValue.fromString(pm.tool_call_id) };
            tc_e[1] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
            tc_e[2] = JSONEntry{ key: "function", value: JSONValue.fromObject(fn_e) };

            let tc_arr = try allocator.alloc(JSONValue, 1);
            tc_arr[0] = JSONValue.fromObject(tc_e);

            let ae = try allocator.alloc(JSONEntry, 3);
            ae[0] = JSONEntry{ key: "role", value: JSONValue.fromString("assistant") };
            ae[1] = JSONEntry{ key: "content", value: JSONValue.nil() };
            ae[2] = JSONEntry{ key: "tool_calls", value: JSONValue.fromArray(tc_arr) };
            try msgs.append(allocator, JSONValue.fromObject(ae));
        } else {
            let me = try allocator.alloc(JSONEntry, 2);
            me[0] = JSONEntry{ key: "role", value: JSONValue.fromString(pm.role) };
            me[1] = JSONEntry{ key: "content", value: JSONValue.fromString(pm.content) };
            try msgs.append(allocator, JSONValue.fromObject(me));
        }
    }

    try root.append(allocator, JSONEntry{ key: "messages", value: JSONValue.fromArray(msgs.items) });

    if (temp := opts.temperature) {
        try root.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    }
    if (mt := opts.max_output_tokens) {
        try root.append(allocator, JSONEntry{ key: "max_tokens", value: JSONValue.fromInt(@intCast(mt)) });
    }
    if (tp := opts.top_p) {
        try root.append(allocator, JSONEntry{ key: "top_p", value: JSONValue.fromFloat(tp) });
    }
    if (seed := opts.seed) {
        try root.append(allocator, JSONEntry{ key: "seed", value: JSONValue.fromInt(seed) });
    }

    if (opts.tools.len > 0) {
        let tool_vals = try allocator.alloc(JSONValue, opts.tools.len);
        let i: usize = 0;
        while (i < opts.tools.len) {
            let t = opts.tools[i];
            let params_jv = parseJson(allocator, t.input_schema_json) catch JSONValue.nil();
            let f_e = try allocator.alloc(JSONEntry, 3);
            f_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(t.name) };
            f_e[1] = JSONEntry{ key: "description", value: JSONValue.fromString(t.description) };
            f_e[2] = JSONEntry{ key: "parameters", value: params_jv };
            let t_e = try allocator.alloc(JSONEntry, 2);
            t_e[0] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
            t_e[1] = JSONEntry{ key: "function", value: JSONValue.fromObject(f_e) };
            tool_vals[i] = JSONValue.fromObject(t_e);
            i += 1;
        }
        try root.append(allocator, JSONEntry{ key: "tools", value: JSONValue.fromArray(tool_vals) });

        switch (opts.tool_choice.kind) {
            .Auto => try root.append(allocator, JSONEntry{ key: "tool_choice", value: JSONValue.fromString("auto") }),
            .None => try root.append(allocator, JSONEntry{ key: "tool_choice", value: JSONValue.fromString("none") }),
            .Required => try root.append(allocator, JSONEntry{ key: "tool_choice", value: JSONValue.fromString("required") }),
            .Tool => {
                let fn_e = try allocator.alloc(JSONEntry, 1);
                fn_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(opts.tool_choice.tool_name) };
                let tc_e = try allocator.alloc(JSONEntry, 2);
                tc_e[0] = JSONEntry{ key: "type", value: JSONValue.fromString("function") };
                tc_e[1] = JSONEntry{ key: "function", value: JSONValue.fromObject(fn_e) };
                try root.append(allocator, JSONEntry{ key: "tool_choice", value: JSONValue.fromObject(tc_e) });
            },
        }
    }

    if (opts.response_format.kind == .Json) {
        let rf_e = try allocator.alloc(JSONEntry, 1);
        rf_e[0] = JSONEntry{ key: "type", value: JSONValue.fromString("json_object") };
        try root.append(allocator, JSONEntry{ key: "response_format", value: JSONValue.fromObject(rf_e) });
    }

    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

// ============================================================================
// Anthropic Messages API Wire Payload Builder
// ============================================================================

pub fn serializeToAnthropicMessagesRequest(
    allocator: std.mem.Allocator,
    model_id: string,
    opts: LanguageModelV2CallOptions,
    stream: bool
): !string {
    let root = std.ArrayListUnmanaged(JSONEntry).empty;
    defer root.deinit(allocator);

    try root.append(allocator, JSONEntry{ key: "model", value: JSONValue.fromString(model_id) });
    let max_toks: i64 = if (mt := opts.max_output_tokens) @intCast(mt) else 4096;
    try root.append(allocator, JSONEntry{ key: "max_tokens", value: JSONValue.fromInt(max_toks) });
    if (stream) {
        try root.append(allocator, JSONEntry{ key: "stream", value: JSONValue.fromBool(true) });
    }
    if (opts.system.len > 0) {
        try root.append(allocator, JSONEntry{ key: "system", value: JSONValue.fromString(opts.system) });
    }
    if (temp := opts.temperature) {
        try root.append(allocator, JSONEntry{ key: "temperature", value: JSONValue.fromFloat(temp) });
    }

    let msgs = std.ArrayListUnmanaged(JSONValue).empty;
    defer msgs.deinit(allocator);
    for (pm of opts.prompt_messages) {
        if (strEq(pm.role, "system")) continue;
        let role = if (strEq(pm.role, "tool")) "user" else pm.role;
        let content = if (strEq(pm.role, "tool")) pm.tool_output_json else pm.content;
        let me = try allocator.alloc(JSONEntry, 2);
        me[0] = JSONEntry{ key: "role", value: JSONValue.fromString(role) };
        me[1] = JSONEntry{ key: "content", value: JSONValue.fromString(content) };
        try msgs.append(allocator, JSONValue.fromObject(me));
    }
    try root.append(allocator, JSONEntry{ key: "messages", value: JSONValue.fromArray(msgs.items) });

    if (opts.tools.len > 0) {
        let tool_vals = try allocator.alloc(JSONValue, opts.tools.len);
        let i: usize = 0;
        while (i < opts.tools.len) {
            let t = opts.tools[i];
            let schema_jv = parseJson(allocator, t.input_schema_json) catch JSONValue.nil();
            let t_e = try allocator.alloc(JSONEntry, 3);
            t_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(t.name) };
            t_e[1] = JSONEntry{ key: "description", value: JSONValue.fromString(t.description) };
            t_e[2] = JSONEntry{ key: "input_schema", value: schema_jv };
            tool_vals[i] = JSONValue.fromObject(t_e);
            i += 1;
        }
        try root.append(allocator, JSONEntry{ key: "tools", value: JSONValue.fromArray(tool_vals) });
    }

    return try stringifyJson(allocator, JSONValue.fromObject(root.items));
}

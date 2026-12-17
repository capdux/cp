// Origin: Pure-CP Stdlib (Streaming HTTP/HTTPS LLM Client for OpenAI/Anthropic/DeepSeek/Ollama/Gemini) | Created: 2026-12-16
// Incremental streaming HTTP/1.1 + TLS 1.2/1.3 (via cap:crypto TlsDynSession) LLM client.
// Streams response chunks through a fixed 16 KB read buffer directly into `sse.cp` and `llmStream.cp`
// without ever buffering the entire raw SSE stream in RAM.

const std = @import("std");
import { SseEvent, SseStreamParser } from "./sse.cp";
import { LlmProviderWire, LlmDeltaKind, LlmDeltaEvent, LlmDeltaParser } from "./llmStream.cp";
import { TlsDynSession, TlsDynOptions } from "cap:crypto";

/// Fixed incremental network read buffer size (16 KB) so SSE streams never buffer in RAM.
pub const HTTP_LLM_READ_BUF_SIZE: usize = 16384;

/// Maximum HTTP response header block size (16 KB).
pub const HTTP_LLM_HEADER_BUF_SIZE: usize = 16384;

/// Errors returned by `streamChatCompletion` and `parseSseStreamBytes`.
pub err HttpLlmError {
    InvalidUrl,
    ConnectFailed,
    TlsHandshakeFailed,
    WriteFailed,
    ReadFailed,
    Timeout,
    InvalidHttpResponse,
    HttpErrorStatus,
    StreamOverflow,
    OutOfMemory,
}

/// Supported LLM provider API dialects.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LlmProviderKind: u8 {
    OpenAiCompat,
    Anthropic,
    DeepSeek,
    Ollama,
    Gemini,
    OpenAIResponses,
}

/// Request configuration for streaming chat completions.
pub struct LlmRequestConfig {
    pub base_url: string = "http://127.0.0.1:11434";
    pub api_key: string = "";
    pub model: string = "";
    pub max_tokens: u32 = 4096;
    pub temperature_x100: u16 = 70;
    pub timeout_ms: u32 = 60000;
    pub provider: LlmProviderKind = LlmProviderKind.OpenAiCompat;
    /// Optional system prompt for OpenAI Responses API (`instructions`).
    pub instructions: string = "";
    /// Optional reasoning effort for OpenAI Responses API (`reasoning: { effort }` — e.g. "low", "medium", "high").
    pub reasoning_effort: string = "";
    /// Optional previous response ID for multi-turn chaining in OpenAI Responses API (`previous_response_id`).
    pub previous_response_id: string = "";
}

/// Streaming callback invoked incrementally on each assistant text or tool-call delta.
pub type LlmDeltaCallback = fn(userdata: usize, delta_text: []const u8, is_tool_call: bool): void;

/// Compact bounded summary returned after a streaming LLM turn completes.
pub struct LlmTurnResult {
    pub prompt_tokens: u64 = 0;
    pub completion_tokens: u64 = 0;
    pub text_len: usize = 0;
    pub tool_call_count: u32 = 0;
    pub http_status: u16 = 0;
    pub tool_calls_len: usize = 0;
    pub truncated: bool = false;
    pub response_id_buf: [128]u8 = [0; 128];
    pub response_id_len: usize = 0;
    pub has_error: bool = false;
    pub error_buf: [256]u8 = [0; 256];
    pub error_len: usize = 0;

    /// Returns the captured response ID (e.g. `resp_...` from OpenAI Responses API), or empty string.
    pub fn responseId(): string {
        return _.response_id_buf[0.._.response_id_len];
    }

    /// Returns the captured SSE error message if `has_error` is true, or empty string.
    pub fn errorMessage(): string {
        return _.error_buf[0.._.error_len];
    }
}

/// Request payload descriptor for OpenAI Responses API (`POST /v1/responses`).
pub struct OpenAIResponsesRequest {
    pub model: string = "";
    /// System prompt sent as top-level `instructions` (omitted when empty).
    pub instructions: string = "";
    /// Pre-serialized JSON array of input items (user/assistant/tool messages or `function_call_output` items).
    pub input_json: string = "[]";
    /// Pre-serialized JSON array of tools (Responses API flat format or Chat Completions nested format).
    pub tools_json: string = "";
    /// Optional `max_output_tokens` cap (omitted when 0).
    pub max_output_tokens: u32 = 0;
    /// Optional temperature scaled by 100 (e.g. 70 -> 0.70); emitted only when `has_temperature` is true and `reasoning_effort` is empty.
    pub temperature_x100: u16 = 70;
    pub has_temperature: bool = false;
    /// Enables SSE streaming (`"stream":true`). Defaults to `true`.
    pub stream: bool = true;
    /// Optional reasoning effort (`"low"`, `"medium"`, `"high"`). Emits `"reasoning":{"effort":"..."}` when non-empty.
    pub reasoning_effort: string = "";
    /// Optional previous response ID for multi-turn state chaining (`"previous_response_id":"..."`).
    pub previous_response_id: string = "";
}

/// Semantic kind of a parsed OpenAI Responses API (`/v1/responses`) SSE event.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OpenAIResponsesDeltaKind: u8 {
    Ignore,
    Created,
    TextDelta,
    ReasoningDelta,
    ToolCallStart,
    ToolCallArgsDelta,
    Completed,
    Error,
}

/// Zero-heap parsed event for OpenAI Responses API (`/v1/responses`) SSE streams.
/// String slices (`response_id`, `text`, `tool_call_id`, `tool_name`, `error_code`, `error_message`)
/// point into `scratch` owned by this struct (valid while the struct stays in place).
pub struct OpenAIResponsesDelta {
    pub kind: OpenAIResponsesDeltaKind = OpenAIResponsesDeltaKind.Ignore;
    pub response_id: string = "";
    pub text: string = "";
    pub tool_call_id: string = "";
    pub tool_name: string = "";
    pub error_code: string = "";
    pub error_message: string = "";
    pub input_tokens: u64 = 0;
    pub output_tokens: u64 = 0;
    pub truncated: bool = false;
    pub scratch: [4096]u8 = [0; 4096];
    pub scratch_len: usize = 0;
}

/// Maps `LlmProviderKind` to its underlying SSE wire protocol (`OpenAi`, `Anthropic`, or `Gemini`).
pub fn providerWire(provider: LlmProviderKind): LlmProviderWire {
    return switch (provider) {
        LlmProviderKind.Anthropic => LlmProviderWire.Anthropic,
        LlmProviderKind.Gemini => LlmProviderWire.Gemini,
        LlmProviderKind.OpenAiCompat => LlmProviderWire.OpenAi,
        LlmProviderKind.DeepSeek => LlmProviderWire.OpenAi,
        LlmProviderKind.Ollama => LlmProviderWire.OpenAi,
        LlmProviderKind.OpenAIResponses => LlmProviderWire.OpenAi,
    };
}

// ============================================================================
// Internal Helpers: JSON Escaping, URL Parsing, Bounded Buffer Appends
// ============================================================================

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0C => try out.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = undefined;
                    const hex = "0123456789abcdef";
                    esc[0] = '\\';
                    esc[1] = 'u';
                    esc[2] = '0';
                    esc[3] = '0';
                    esc[4] = hex[(c >> 4) & 0x0F];
                    esc[5] = hex[c & 0x0F];
                    try out.appendSlice(alloc, esc[0..6]);
                } else {
                    try out.append(alloc, c);
                }
            }
        }
    }
}

fn appendBounded(buf: []u8, cursor: *usize, truncated: *bool, data: []const u8) {
    if (data.len == 0) return;
    if (cursor.* >= buf.len) {
        truncated.* = true;
        return;
    }
    const avail = buf.len - cursor.*;
    const to_copy = if (data.len <= avail) data.len else avail;
    if (to_copy < data.len) {
        truncated.* = true;
    }
    @memcpy(buf[cursor.* .. cursor.* + to_copy], data[0..to_copy]);
    cursor.* += to_copy;
}

fn appendBoundedJsonEscaped(buf: []u8, cursor: *usize, truncated: *bool, data: []const u8) {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        const c = data[i];
        switch (c) {
            '"' => appendBounded(buf, cursor, truncated, "\\\""),
            '\\' => appendBounded(buf, cursor, truncated, "\\\\"),
            '\n' => appendBounded(buf, cursor, truncated, "\\n"),
            '\r' => appendBounded(buf, cursor, truncated, "\\r"),
            '\t' => appendBounded(buf, cursor, truncated, "\\t"),
            0x08 => appendBounded(buf, cursor, truncated, "\\b"),
            0x0C => appendBounded(buf, cursor, truncated, "\\f"),
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = undefined;
                    const hex = "0123456789abcdef";
                    esc[0] = '\\';
                    esc[1] = 'u';
                    esc[2] = '0';
                    esc[3] = '0';
                    esc[4] = hex[(c >> 4) & 0x0F];
                    esc[5] = hex[c & 0x0F];
                    appendBounded(buf, cursor, truncated, esc[0..6]);
                } else {
                    const one: [1]u8 = [c];
                    appendBounded(buf, cursor, truncated, one[0..1]);
                }
            }
        }
    }
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn hasNonEmptyToolsJson(tools_json: string): bool {
    const t = trimAscii(tools_json);
    if (t.len == 0) return false;
    if (std.mem.eql(u8, t, "[]") || std.mem.eql(u8, t, "null")) return false;
    return true;
}

// ============================================================================
// Internal Zero-Heap JSON Navigation & Decoding Helpers (for Responses API)
// ============================================================================

const RESP_MAX_JSON_DEPTH: usize = 64;

fn isJsonWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn hexNibble(b: u8): u16? {
    if (b >= '0' && b <= '9') return (b - '0') as u16;
    if (b >= 'A' && b <= 'F') return (b - 'A' + 10) as u16;
    if (b >= 'a' && b <= 'f') return (b - 'a' + 10) as u16;
    return null;
}

fn validateJsonObjectBalanced(s: string): bool {
    if (s.len < 2 || s[0] != '{' || s[s.len - 1] != '}') return false;

    let stack: [64]u8 = [0; 64];
    let depth: usize = 0;
    let in_str = false;
    let esc = false;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (depth == 0 && i > 0) return false;
        if (in_str) {
            if (esc) {
                esc = false;
            } else if (b == '\\') {
                esc = true;
            } else if (b == '"') {
                in_str = false;
            }
            continue;
        }
        if (b == '"') {
            in_str = true;
        } else if (b == '{') {
            if (depth >= RESP_MAX_JSON_DEPTH) return false;
            stack[depth] = '}';
            depth += 1;
        } else if (b == '[') {
            if (depth >= RESP_MAX_JSON_DEPTH) return false;
            stack[depth] = ']';
            depth += 1;
        } else if (b == '}' || b == ']') {
            if (depth == 0 || stack[depth - 1] != b) return false;
            depth -= 1;
        }
    }
    return !in_str && !esc && depth == 0;
}

fn skipJsonString(s: string, quote_pos: usize): usize? {
    if (quote_pos >= s.len || s[quote_pos] != '"') return null;
    let i = quote_pos + 1;
    let esc = false;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (esc) {
            esc = false;
        } else if (b == '\\') {
            esc = true;
        } else if (b == '"') {
            return i + 1;
        }
    }
    return null;
}

fn skipJsonValueEnd(s: string, start: usize): usize? {
    let i = start;
    while (i < s.len && isJsonWs(s[i])) : (i += 1) {}
    if (i >= s.len) return null;

    const first = s[i];
    if (first == '"') {
        return skipJsonString(s, i);
    }
    if (first == '{' || first == '[') {
        let depth: usize = 0;
        let in_str = false;
        let esc = false;
        while (i < s.len) : (i += 1) {
            const b = s[i];
            if (in_str) {
                if (esc) {
                    esc = false;
                } else if (b == '\\') {
                    esc = true;
                } else if (b == '"') {
                    in_str = false;
                }
            } else {
                if (b == '"') {
                    in_str = true;
                } else if (b == '{' || b == '[') {
                    depth += 1;
                } else if (b == '}' || b == ']') {
                    if (depth == 0) return null;
                    depth -= 1;
                    if (depth == 0) return i + 1;
                }
            }
        }
        return null;
    }

    const prim_start = i;
    while (i < s.len && !isJsonWs(s[i]) && s[i] != ',' && s[i] != '}' && s[i] != ']') : (i += 1) {}
    if (i == prim_start) return null;
    return i;
}

fn findJsonFieldRaw(obj: string, key: string): string? {
    const t = trimAscii(obj);
    if (t.len < 2 || t[0] != '{' || t[t.len - 1] != '}') return null;

    let i: usize = 1;
    const end = t.len - 1;
    while (i < end) {
        while (i < end && (isJsonWs(t[i]) || t[i] == ',')) : (i += 1) {}
        if (i >= end) return null;
        if (t[i] != '"') return null;

        const key_end_after = skipJsonString(t, i) ?? return null;
        const raw_key = t[i + 1 .. key_end_after - 1];
        i = key_end_after;

        while (i < end && isJsonWs(t[i])) : (i += 1) {}
        if (i >= end || t[i] != ':') return null;
        i += 1;
        while (i < end && isJsonWs(t[i])) : (i += 1) {}
        if (i >= end) return null;

        const val_start = i;
        const val_end = skipJsonValueEnd(t, val_start) ?? return null;
        if (std.mem.eql(u8, raw_key, key)) {
            return trimAscii(t[val_start..val_end]);
        }
        i = val_end;
    }
    return null;
}

fn jsonRawStringEquals(raw_val: string, expected: string): bool {
    if (raw_val.len < 2 || raw_val[0] != '"' || raw_val[raw_val.len - 1] != '"') return false;
    return std.mem.eql(u8, raw_val[1 .. raw_val.len - 1], expected);
}

fn parseJsonU64(raw_val: string): u64? {
    const t = trimAscii(raw_val);
    if (t.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        const b = t[i];
        if (b < '0' || b > '9') return null;
        const digit = (b - '0') as u64;
        if (acc > (0xFFFFFFFFFFFFFFFF - digit) / 10) {
            acc = 0xFFFFFFFFFFFFFFFF;
        } else {
            acc = acc * 10 + digit;
        }
    }
    return acc;
}

fn writeScratchByte(out_buf: []u8, cursor: *usize, truncated: *bool, b: u8) {
    if (cursor.* >= out_buf.len) {
        truncated.* = true;
        return;
    }
    out_buf[cursor.*] = b;
    cursor.* += 1;
}

fn writeUtf8Codepoint(out_buf: []u8, cursor: *usize, truncated: *bool, cp: u32) {
    if (cp <= 0x7F) {
        writeScratchByte(out_buf, cursor, truncated, @intCast(cp));
    } else if (cp <= 0x7FF) {
        writeScratchByte(out_buf, cursor, truncated, @intCast(0xC0 | (cp >> 6)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        writeScratchByte(out_buf, cursor, truncated, @intCast(0xE0 | (cp >> 12)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        writeScratchByte(out_buf, cursor, truncated, @intCast(0xF0 | (cp >> 18)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | ((cp >> 12) & 0x3F)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        writeScratchByte(out_buf, cursor, truncated, @intCast(0x80 | (cp & 0x3F)));
    }
}

fn parseHex4(s: string, pos: usize): u16? {
    if (pos + 4 > s.len) return null;
    const h0 = hexNibble(s[pos]) ?? return null;
    const h1 = hexNibble(s[pos + 1]) ?? return null;
    const h2 = hexNibble(s[pos + 2]) ?? return null;
    const h3 = hexNibble(s[pos + 3]) ?? return null;
    return (h0 << 12) | (h1 << 8) | (h2 << 4) | h3;
}

/// Decodes a raw JSON string literal `"..."` into `out_buf[cursor.*..]`, unescaping standard escapes and `\uXXXX`.
fn decodeJsonStringInto(raw_str: string, out_buf: []u8, cursor: *usize, truncated: *bool): string? {
    const t = trimAscii(raw_str);
    if (t.len < 2 || t[0] != '"' || t[t.len - 1] != '"') return null;

    const start = cursor.*;
    let i: usize = 1;
    const end = t.len - 1;
    while (i < end) {
        const b = t[i];
        if (b != '\\') {
            writeScratchByte(out_buf, cursor, truncated, b);
            i += 1;
            continue;
        }
        if (i + 1 >= end) return null;
        const esc = t[i + 1];
        i += 2;
        switch (esc) {
            '"' => writeScratchByte(out_buf, cursor, truncated, '"'),
            '\\' => writeScratchByte(out_buf, cursor, truncated, '\\'),
            '/' => writeScratchByte(out_buf, cursor, truncated, '/'),
            'b' => writeScratchByte(out_buf, cursor, truncated, 0x08),
            'f' => writeScratchByte(out_buf, cursor, truncated, 0x0C),
            'n' => writeScratchByte(out_buf, cursor, truncated, '\n'),
            'r' => writeScratchByte(out_buf, cursor, truncated, '\r'),
            't' => writeScratchByte(out_buf, cursor, truncated, '\t'),
            'u' => {
                const cu1 = parseHex4(t, i) ?? return null;
                i += 4;
                let cp: u32 = cu1 as u32;
                if (cu1 >= 0xD800 && cu1 <= 0xDBFF && i + 6 <= end && t[i] == '\\' && t[i + 1] == 'u') {
                    const cu2 = parseHex4(t, i + 2) ?? return null;
                    if (cu2 >= 0xDC00 && cu2 <= 0xDFFF) {
                        i += 6;
                        cp = 0x10000 + (((cu1 - 0xD800) as u32) << 10) + ((cu2 - 0xDC00) as u32);
                    }
                }
                writeUtf8Codepoint(out_buf, cursor, truncated, cp);
            }
            else => return null,
        }
    }
    return out_buf[start..cursor.*] as string;
}

/// Normalizes a JSON array of tools into OpenAI Responses API flat function format:
/// `{"type":"function","name":...,"description":...,"parameters":...}`.
/// Already-flat tools and non-function tools are preserved verbatim.
fn appendNormalizedResponsesTools(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    tools_json: string,
): void! {
    const t = trimAscii(tools_json);
    if (t.len < 2 || t[0] != '[' || t[t.len - 1] != ']') {
        try out.appendSlice(alloc, t);
        return;
    }

    try out.append(alloc, '[');
    let i: usize = 1;
    const end = t.len - 1;
    let count: usize = 0;

    while (i < end) {
        while (i < end && (isJsonWs(t[i]) || t[i] == ',')) : (i += 1) {}
        if (i >= end) break;
        const elem_end_opt = skipJsonValueEnd(t, i);
        if (elem_end_opt == null) {
            // Fallback on unexpected syntax: append remaining verbatim
            try out.appendSlice(alloc, t[i..end]);
            break;
        }
        const elem_end = elem_end_opt.?;
        const elem = trimAscii(t[i..elem_end]);
        i = elem_end;

        if (count > 0) {
            try out.append(alloc, ',');
        }
        count += 1;

        // Check if this is Chat Completions nested format: {"type":"function","function":{...}}
        const type_raw = findJsonFieldRaw(elem, "type");
        const fn_raw = findJsonFieldRaw(elem, "function");
        const top_name_raw = findJsonFieldRaw(elem, "name");
        if (type_raw != null && jsonRawStringEquals(type_raw.?, "function") && fn_raw != null && top_name_raw == null) {
            const fn_obj = fn_raw.?;
            try out.appendSlice(alloc, "{\"type\":\"function\"");
            if (name_raw := findJsonFieldRaw(fn_obj, "name")) {
                try out.appendSlice(alloc, ",\"name\":");
                try out.appendSlice(alloc, name_raw);
            }
            if (desc_raw := findJsonFieldRaw(fn_obj, "description")) {
                try out.appendSlice(alloc, ",\"description\":");
                try out.appendSlice(alloc, desc_raw);
            }
            if (params_raw := findJsonFieldRaw(fn_obj, "parameters")) {
                try out.appendSlice(alloc, ",\"parameters\":");
                try out.appendSlice(alloc, params_raw);
            }
            if (strict_raw := findJsonFieldRaw(fn_obj, "strict")) {
                try out.appendSlice(alloc, ",\"strict\":");
                try out.appendSlice(alloc, strict_raw);
            }
            try out.append(alloc, '}');
        } else {
            try out.appendSlice(alloc, elem);
        }
    }
    try out.append(alloc, ']');
}

/// Builds an OpenAI Responses API (`POST /v1/responses`) JSON request body.
/// Emits `model`, optional `instructions`, `input` array, optional flat-format `tools`,
/// `stream`, optional `max_output_tokens`, optional `temperature`, optional `reasoning: {effort}`,
/// and optional `previous_response_id`.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn buildOpenAIResponsesRequestBody(
    alloc: std.mem.Allocator,
    req: OpenAIResponsesRequest,
): ([]u8)! {
    let body: std.ArrayListUnmanaged(u8) = .empty;
    errdefer body.deinit(alloc);

    let num_buf: [64]u8 = undefined;

    try body.appendSlice(alloc, "{\"model\":\"");
    try appendJsonEscaped(alloc, *body, req.model);
    try body.append(alloc, '"');

    if (req.instructions.len > 0) {
        try body.appendSlice(alloc, ",\"instructions\":\"");
        try appendJsonEscaped(alloc, *body, req.instructions);
        try body.append(alloc, '"');
    }

    const trimmed_input = trimAscii(req.input_json);
    const effective_input = if (trimmed_input.len > 0) trimmed_input else "[]";
    try body.appendSlice(alloc, ",\"input\":");
    try body.appendSlice(alloc, effective_input);

    if (hasNonEmptyToolsJson(req.tools_json)) {
        try body.appendSlice(alloc, ",\"tools\":");
        try appendNormalizedResponsesTools(alloc, *body, req.tools_json);
    }

    if (req.stream) {
        try body.appendSlice(alloc, ",\"stream\":true");
    } else {
        try body.appendSlice(alloc, ",\"stream\":false");
    }

    if (req.max_output_tokens > 0) {
        try body.appendSlice(alloc, ",\"max_output_tokens\":");
        const max_tok_s = std.fmt.bufPrint(&num_buf, "{d}", .{req.max_output_tokens}) catch return HttpLlmError.OutOfMemory;
        try body.appendSlice(alloc, max_tok_s);
    }

    if (req.has_temperature && req.reasoning_effort.len == 0) {
        const temp_whole: u16 = req.temperature_x100 / 100;
        const temp_frac: u16 = req.temperature_x100 % 100;
        try body.appendSlice(alloc, ",\"temperature\":");
        const temp_s = std.fmt.bufPrint(&num_buf, "{d}.{d:0>2}", .{ temp_whole, temp_frac }) catch return HttpLlmError.OutOfMemory;
        try body.appendSlice(alloc, temp_s);
    }

    if (req.reasoning_effort.len > 0) {
        try body.appendSlice(alloc, ",\"reasoning\":{\"effort\":\"");
        try appendJsonEscaped(alloc, *body, req.reasoning_effort);
        try body.appendSlice(alloc, "\"}");
    }

    if (req.previous_response_id.len > 0) {
        try body.appendSlice(alloc, ",\"previous_response_id\":\"");
        try appendJsonEscaped(alloc, *body, req.previous_response_id);
        try body.append(alloc, '"');
    }

    try body.append(alloc, '}');
    return body.toOwnedSlice(alloc);
}

/// Parses a single OpenAI Responses API (`/v1/responses`) SSE event into `out_delta`.
/// Handles:
/// - `response.created` (captures `response_id`)
/// - `response.output_text.delta` (text delta)
/// - `response.reasoning_summary_text.delta` (reasoning summary delta)
/// - `response.output_item.added` (`function_call` item `call_id` / `name` / optional initial `arguments`)
/// - `response.function_call_arguments.delta` (tool arguments delta)
/// - `response.completed` (`usage.input_tokens` / `usage.output_tokens` + `response_id`)
/// - `error` / `response.failed` (captures `error_code` and `error_message`)
/// Returns `true` for valid JSON events (including ignored lifecycle events), `false` on malformed/empty JSON.
pub fn parseOpenAIResponsesSseEvent(
    event_type: string,
    data_json: string,
    out_delta: *OpenAIResponsesDelta,
): bool {
    out_delta.kind = OpenAIResponsesDeltaKind.Ignore;
    out_delta.response_id = "";
    out_delta.text = "";
    out_delta.tool_call_id = "";
    out_delta.tool_name = "";
    out_delta.error_code = "";
    out_delta.error_message = "";
    out_delta.input_tokens = 0;
    out_delta.output_tokens = 0;
    out_delta.truncated = false;
    out_delta.scratch_len = 0;

    let payload = trimAscii(data_json);
    if (std.mem.startsWith(u8, payload, "data:")) {
        payload = trimAscii(payload[5..]);
    }
    if (payload.len == 0) return false;
    if (std.mem.eql(u8, payload, "[DONE]")) {
        out_delta.kind = OpenAIResponsesDeltaKind.Completed;
        return true;
    }
    if (!validateJsonObjectBalanced(payload)) return false;

    let ev_name = trimAscii(event_type);
    let type_buf: [96]u8 = [0; 96];
    let type_cursor: usize = 0;
    let type_trunc = false;
    if (ev_name.len == 0) {
        if (type_raw := findJsonFieldRaw(payload, "type")) {
            if (decoded := decodeJsonStringInto(type_raw, type_buf[0..], *type_cursor, *type_trunc)) {
                ev_name = decoded;
            }
        }
    }

    if (std.mem.eql(u8, ev_name, "response.created")) {
        out_delta.kind = OpenAIResponsesDeltaKind.Created;
        if (resp_obj := findJsonFieldRaw(payload, "response")) {
            if (id_raw := findJsonFieldRaw(resp_obj, "id")) {
                if (id_s := decodeJsonStringInto(id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                    out_delta.response_id = id_s;
                }
            }
        } else if (id_raw := findJsonFieldRaw(payload, "id")) {
            if (id_s := decodeJsonStringInto(id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.response_id = id_s;
            }
        }
        return true;
    }

    if (std.mem.eql(u8, ev_name, "response.output_text.delta")) {
        const delta_raw = findJsonFieldRaw(payload, "delta") ?? return false;
        const delta_s = decodeJsonStringInto(delta_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated) ?? return false;
        out_delta.kind = OpenAIResponsesDeltaKind.TextDelta;
        out_delta.text = delta_s;
        return true;
    }

    if (std.mem.eql(u8, ev_name, "response.reasoning_summary_text.delta")) {
        const delta_raw = findJsonFieldRaw(payload, "delta") ?? return false;
        const delta_s = decodeJsonStringInto(delta_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated) ?? return false;
        out_delta.kind = OpenAIResponsesDeltaKind.ReasoningDelta;
        out_delta.text = delta_s;
        return true;
    }

    if (std.mem.eql(u8, ev_name, "response.output_item.added")) {
        const item_obj = findJsonFieldRaw(payload, "item") ?? return false;
        const item_type = findJsonFieldRaw(item_obj, "type") ?? return true;
        if (!jsonRawStringEquals(item_type, "function_call")) {
            out_delta.kind = OpenAIResponsesDeltaKind.Ignore;
            return true;
        }
        if (call_id_raw := findJsonFieldRaw(item_obj, "call_id")) {
            if (cid := decodeJsonStringInto(call_id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.tool_call_id = cid;
            }
        } else if (id_raw := findJsonFieldRaw(item_obj, "id")) {
            if (cid := decodeJsonStringInto(id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.tool_call_id = cid;
            }
        }
        if (name_raw := findJsonFieldRaw(item_obj, "name")) {
            if (name_s := decodeJsonStringInto(name_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.tool_name = name_s;
            }
        }
        if (args_raw := findJsonFieldRaw(item_obj, "arguments")) {
            if (args_s := decodeJsonStringInto(args_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.text = args_s;
            }
        }
        out_delta.kind = OpenAIResponsesDeltaKind.ToolCallStart;
        return true;
    }

    if (std.mem.eql(u8, ev_name, "response.function_call_arguments.delta")) {
        const delta_raw = findJsonFieldRaw(payload, "delta") ?? return false;
        const delta_s = decodeJsonStringInto(delta_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated) ?? return false;
        if (call_id_raw := findJsonFieldRaw(payload, "call_id")) {
            if (cid := decodeJsonStringInto(call_id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.tool_call_id = cid;
            }
        } else if (item_id_raw := findJsonFieldRaw(payload, "item_id")) {
            if (cid := decodeJsonStringInto(item_id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.tool_call_id = cid;
            }
        }
        out_delta.kind = OpenAIResponsesDeltaKind.ToolCallArgsDelta;
        out_delta.text = delta_s;
        return true;
    }

    if (std.mem.eql(u8, ev_name, "response.completed")) {
        out_delta.kind = OpenAIResponsesDeltaKind.Completed;
        let usage_obj: string? = null;
        if (resp_obj := findJsonFieldRaw(payload, "response")) {
            if (id_raw := findJsonFieldRaw(resp_obj, "id")) {
                if (id_s := decodeJsonStringInto(id_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                    out_delta.response_id = id_s;
                }
            }
            usage_obj = findJsonFieldRaw(resp_obj, "usage");
        }
        if (usage_obj == null) {
            usage_obj = findJsonFieldRaw(payload, "usage");
        }
        if (uobj := usage_obj) {
            if (in_raw := findJsonFieldRaw(uobj, "input_tokens")) {
                if (v := parseJsonU64(in_raw)) {
                    out_delta.input_tokens = v;
                }
            }
            if (out_raw := findJsonFieldRaw(uobj, "output_tokens")) {
                if (v := parseJsonU64(out_raw)) {
                    out_delta.output_tokens = v;
                }
            }
        }
        return true;
    }

    if (std.mem.eql(u8, ev_name, "error") || std.mem.eql(u8, ev_name, "response.failed")) {
        out_delta.kind = OpenAIResponsesDeltaKind.Error;
        let err_obj: string = payload;
        if (eobj := findJsonFieldRaw(payload, "error")) {
            err_obj = eobj;
        } else if (resp_obj := findJsonFieldRaw(payload, "response")) {
            if (reobj := findJsonFieldRaw(resp_obj, "error")) {
                err_obj = reobj;
            }
        }
        if (code_raw := findJsonFieldRaw(err_obj, "code")) {
            if (cs := decodeJsonStringInto(code_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.error_code = cs;
            }
        }
        if (msg_raw := findJsonFieldRaw(err_obj, "message")) {
            if (ms := decodeJsonStringInto(msg_raw, out_delta.scratch[0..], *out_delta.scratch_len, *out_delta.truncated)) {
                out_delta.error_message = ms;
            }
        }
        return true;
    }

    out_delta.kind = OpenAIResponsesDeltaKind.Ignore;
    return true;
}

/// Builds the provider-specific streaming chat request JSON payload (`"stream": true`).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn buildProviderRequestJson(
    alloc: std.mem.Allocator,
    cfg: LlmRequestConfig,
    messages_json: string,
    tools_json: string,
): ([]u8)! {
    if (cfg.provider == LlmProviderKind.OpenAIResponses) {
        return buildOpenAIResponsesRequestBody(alloc, OpenAIResponsesRequest{
            model: cfg.model,
            instructions: cfg.instructions,
            input_json: messages_json,
            tools_json: tools_json,
            max_output_tokens: cfg.max_tokens,
            temperature_x100: cfg.temperature_x100,
            has_temperature: cfg.reasoning_effort.len == 0,
            stream: true,
            reasoning_effort: cfg.reasoning_effort,
            previous_response_id: cfg.previous_response_id,
        });
    }

    let body: std.ArrayListUnmanaged(u8) = .empty;
    errdefer body.deinit(alloc);

    const msgs = trimAscii(messages_json);
    const effective_msgs = if (msgs.len > 0) msgs else "[]";
    const temp_whole: u16 = cfg.temperature_x100 / 100;
    const temp_frac: u16 = cfg.temperature_x100 % 100;

    let num_buf: [64]u8 = undefined;

    if (cfg.provider == LlmProviderKind.Gemini) {
        try body.appendSlice(alloc, "{\"contents\":");
        try body.appendSlice(alloc, effective_msgs);
        try body.appendSlice(alloc, ",\"generationConfig\":{\"maxOutputTokens\":");
        const max_tok_s = std.fmt.bufPrint(&num_buf, "{d}", .{cfg.max_tokens}) catch return HttpLlmError.OutOfMemory;
        try body.appendSlice(alloc, max_tok_s);
        try body.appendSlice(alloc, ",\"temperature\":");
        const temp_s = std.fmt.bufPrint(&num_buf, "{d}.{d:0>2}", .{ temp_whole, temp_frac }) catch return HttpLlmError.OutOfMemory;
        try body.appendSlice(alloc, temp_s);
        try body.append(alloc, '}');
        if (hasNonEmptyToolsJson(tools_json)) {
            try body.appendSlice(alloc, ",\"tools\":");
            try body.appendSlice(alloc, trimAscii(tools_json));
        }
        try body.append(alloc, '}');
        return body.toOwnedSlice(alloc);
    }

    try body.appendSlice(alloc, "{\"model\":\"");
    try appendJsonEscaped(alloc, *body, cfg.model);
    try body.appendSlice(alloc, "\",\"max_tokens\":");
    const max_tok_s = std.fmt.bufPrint(&num_buf, "{d}", .{cfg.max_tokens}) catch return HttpLlmError.OutOfMemory;
    try body.appendSlice(alloc, max_tok_s);

    try body.appendSlice(alloc, ",\"temperature\":");
    const temp_s = std.fmt.bufPrint(&num_buf, "{d}.{d:0>2}", .{ temp_whole, temp_frac }) catch return HttpLlmError.OutOfMemory;
    try body.appendSlice(alloc, temp_s);

    try body.appendSlice(alloc, ",\"stream\":true");

    if (cfg.provider == LlmProviderKind.OpenAiCompat || cfg.provider == LlmProviderKind.DeepSeek) {
        try body.appendSlice(alloc, ",\"stream_options\":{\"include_usage\":true}");
    }

    try body.appendSlice(alloc, ",\"messages\":");
    try body.appendSlice(alloc, effective_msgs);

    if (hasNonEmptyToolsJson(tools_json)) {
        try body.appendSlice(alloc, ",\"tools\":");
        try body.appendSlice(alloc, trimAscii(tools_json));
    }

    try body.append(alloc, '}');
    return body.toOwnedSlice(alloc);
}

// ============================================================================
// Unified Incremental SSE -> LlmTurnResult Accumulator
// ============================================================================

struct SseTurnAccumulator {
    provider: LlmProviderKind,
    delta_parser: LlmDeltaParser,
    on_delta: LlmDeltaCallback?,
    userdata: usize,
    out_text: []u8,
    text_len: usize = 0,
    out_tools: []u8,
    tools_len: usize = 0,
    tool_call_count: u32 = 0,
    in_tool_obj: bool = false,
    prompt_tokens: u64 = 0,
    completion_tokens: u64 = 0,
    response_id_buf: [128]u8 = [0; 128],
    response_id_len: usize = 0,
    has_error: bool = false,
    error_buf: [256]u8 = [0; 256],
    error_len: usize = 0,
    truncated: bool = false,
    done: bool = false,

    static fn init(
        provider: LlmProviderKind,
        on_delta: LlmDeltaCallback?,
        userdata: usize,
        out_text: []u8,
        out_tools: []u8,
    ): SseTurnAccumulator {
        return SseTurnAccumulator{
            provider: provider,
            delta_parser: LlmDeltaParser.init(providerWire(provider)),
            on_delta: on_delta,
            userdata: userdata,
            out_text: out_text,
            out_tools: out_tools,
        };
    }

    fn closeOpenToolObj(*_) {
        if (_.in_tool_obj) {
            appendBounded(_.out_tools, *_.tools_len, *_.truncated, "\"}");
            _.in_tool_obj = false;
        }
    }

    fn copyResponseId(*_, rid: string) {
        if (rid.len == 0) return;
        const n = if (rid.len <= _.response_id_buf.len) rid.len else _.response_id_buf.len;
        @memcpy(_.response_id_buf[0..n], rid[0..n]);
        _.response_id_len = n;
    }

    fn copyErrorMessage(*_, msg: string) {
        _.has_error = true;
        if (msg.len == 0) return;
        const n = if (msg.len <= _.error_buf.len) msg.len else _.error_buf.len;
        @memcpy(_.error_buf[0..n], msg[0..n]);
        _.error_len = n;
    }

    fn handleOpenAIResponsesEvent(*_, ev_type: string, data: string) {
        let ev = OpenAIResponsesDelta{};
        if (!parseOpenAIResponsesSseEvent(ev_type, data, *ev)) return;

        if (ev.response_id.len > 0) {
            _.copyResponseId(ev.response_id);
        }
        if (ev.input_tokens > 0) {
            _.prompt_tokens = ev.input_tokens;
        }
        if (ev.output_tokens > 0) {
            _.completion_tokens = ev.output_tokens;
        }

        switch (ev.kind) {
            OpenAIResponsesDeltaKind.Created => {}
            OpenAIResponsesDeltaKind.TextDelta => {
                if (ev.text.len > 0) {
                    appendBounded(_.out_text, *_.text_len, *_.truncated, ev.text);
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, false);
                    }
                }
            }
            OpenAIResponsesDeltaKind.ReasoningDelta => {
                if (ev.text.len > 0) {
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, false);
                    }
                }
            }
            OpenAIResponsesDeltaKind.ToolCallStart => {
                _.closeOpenToolObj();
                if (_.tool_call_count == 0) {
                    appendBounded(_.out_tools, *_.tools_len, *_.truncated, "[");
                } else {
                    appendBounded(_.out_tools, *_.tools_len, *_.truncated, ",");
                }
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "{\"id\":\"");
                appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.tool_call_id);
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "\",\"name\":\"");
                appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.tool_name);
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "\",\"arguments\":\"");
                if (ev.text.len > 0) {
                    appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.text);
                }
                _.in_tool_obj = true;
                _.tool_call_count += 1;

                if (cb := _.on_delta) {
                    if (ev.text.len > 0) {
                        cb(_.userdata, ev.text, true);
                    } else if (ev.tool_name.len > 0) {
                        cb(_.userdata, ev.tool_name, true);
                    }
                }
            }
            OpenAIResponsesDeltaKind.ToolCallArgsDelta => {
                if (ev.text.len > 0) {
                    if (_.in_tool_obj) {
                        appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.text);
                    }
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, true);
                    }
                }
            }
            OpenAIResponsesDeltaKind.Completed => {
                _.done = true;
            }
            OpenAIResponsesDeltaKind.Error => {
                const msg = if (ev.error_message.len > 0) ev.error_message else ev.error_code;
                _.copyErrorMessage(msg);
                _.done = true;
            }
            OpenAIResponsesDeltaKind.Ignore => {}
        }
    }

    fn handleSseEvent(*_, ev_type: string, data: string, scratch: []u8) {
        if (_.done) return;
        if (_.provider == LlmProviderKind.OpenAIResponses) {
            _.handleOpenAIResponsesEvent(ev_type, data);
            return;
        }
        const parsed_opt = _.delta_parser.parseEvent(ev_type, data, scratch);
        if (parsed_opt == null) return;
        const ev = parsed_opt.?;

        if (ev.input_tokens > 0) {
            _.prompt_tokens = ev.input_tokens;
        }
        if (ev.output_tokens > 0) {
            _.completion_tokens = ev.output_tokens;
        }

        switch (ev.kind) {
            LlmDeltaKind.TextDelta => {
                if (ev.text.len > 0) {
                    appendBounded(_.out_text, *_.text_len, *_.truncated, ev.text);
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, false);
                    }
                }
            }
            LlmDeltaKind.ReasoningDelta => {
                if (ev.text.len > 0) {
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, false);
                    }
                }
            }
            LlmDeltaKind.ToolCallStart => {
                _.closeOpenToolObj();
                if (_.tool_call_count == 0) {
                    appendBounded(_.out_tools, *_.tools_len, *_.truncated, "[");
                } else {
                    appendBounded(_.out_tools, *_.tools_len, *_.truncated, ",");
                }
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "{\"id\":\"");
                appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.tool_call_id);
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "\",\"name\":\"");
                appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.tool_name);
                appendBounded(_.out_tools, *_.tools_len, *_.truncated, "\",\"arguments\":\"");
                if (ev.text.len > 0) {
                    appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.text);
                }
                _.in_tool_obj = true;
                _.tool_call_count += 1;

                if (cb := _.on_delta) {
                    if (ev.text.len > 0) {
                        cb(_.userdata, ev.text, true);
                    } else if (ev.tool_name.len > 0) {
                        cb(_.userdata, ev.tool_name, true);
                    }
                }
            }
            LlmDeltaKind.ToolCallArgsDelta => {
                if (ev.text.len > 0) {
                    if (_.in_tool_obj) {
                        appendBoundedJsonEscaped(_.out_tools, *_.tools_len, *_.truncated, ev.text);
                    }
                    if (cb := _.on_delta) {
                        cb(_.userdata, ev.text, true);
                    }
                }
            }
            LlmDeltaKind.Usage => {}
            LlmDeltaKind.Done => {
                _.done = true;
            }
            LlmDeltaKind.Ignore => {}
        }
    }

    fn finish(*_, http_status: u16): LlmTurnResult {
        _.closeOpenToolObj();
        if (_.tool_call_count > 0) {
            appendBounded(_.out_tools, *_.tools_len, *_.truncated, "]");
        }
        let res = LlmTurnResult{
            prompt_tokens: _.prompt_tokens,
            completion_tokens: _.completion_tokens,
            text_len: _.text_len,
            tool_call_count: _.tool_call_count,
            http_status: http_status,
            tool_calls_len: _.tools_len,
            truncated: _.truncated,
            response_id_len: _.response_id_len,
            has_error: _.has_error,
            error_len: _.error_len,
        };
        if (_.response_id_len > 0) {
            @memcpy(res.response_id_buf[0.._.response_id_len], _.response_id_buf[0.._.response_id_len]);
        }
        if (_.error_len > 0) {
            @memcpy(res.error_buf[0.._.error_len], _.error_buf[0.._.error_len]);
        }
        return res;
    }
}

fn feedSseChunk(
    sse: *SseStreamParser,
    acc: *SseTurnAccumulator,
    chunk: []const u8,
    decode_scratch: []u8,
): void! {
    let rem = chunk;
    let ev = SseEvent{
        event_type: "",
        data: "",
        id: "",
        is_done: false,
    };
    while (rem.len > 0 && !acc.done) {
        const res = sse.nextEvent(rem, *ev);
        if (res.overflow) {
            return HttpLlmError.StreamOverflow;
        }
        if (res.has_event) {
            acc.handleSseEvent(ev.event_type, ev.data, decode_scratch);
        }
        if (res.consumed == 0) break;
        rem = rem[res.consumed..];
    }
}

fn initSseParser(
    line_buf: []u8,
    data_buf: []u8,
    event_buf: []u8,
    id_buf: []u8,
): SseStreamParser {
    return SseStreamParser{
        line_buf: line_buf,
        line_len: 0,
        data_buf: data_buf,
        data_len: 0,
        has_data: false,
        event_buf: event_buf,
        event_len: 0,
        id_buf: id_buf,
        id_len: 0,
        last_was_cr: false,
        bom_state: 0,
        need_reset_event: false,
    };
}

/// Deterministically parses a complete raw SSE byte stream for any `LlmProviderKind`.
/// Useful for unit/E2E tests, replay fixtures, and in-memory streaming harnesses.
pub fn parseSseStreamBytes(
    provider: LlmProviderKind,
    raw_sse: []const u8,
    on_delta: LlmDeltaCallback?,
    userdata: usize,
    out_text: []u8,
    out_tools: []u8,
): LlmTurnResult! {
    let line_arr: [16384]u8 = undefined;
    let data_arr: [16384]u8 = undefined;
    let event_arr: [256]u8 = undefined;
    let id_arr: [256]u8 = undefined;
    let decode_scratch: [16384]u8 = undefined;

    let line_slice: []u8 = line_arr[0..];
    let data_slice: []u8 = data_arr[0..];
    let event_slice: []u8 = event_arr[0..];
    let id_slice: []u8 = id_arr[0..];

    let sse = initSseParser(line_slice, data_slice, event_slice, id_slice);
    let acc = SseTurnAccumulator.init(provider, on_delta, userdata, out_text, out_tools);

    try feedSseChunk(*sse, *acc, raw_sse, decode_scratch[0..]);
    // Flush trailing event if stream lacked a final blank line
    if (!acc.done) {
        try feedSseChunk(*sse, *acc, "\n\n", decode_scratch[0..]);
    }
    return acc.finish(200);
}

// ============================================================================
// Incremental HTTP/1.1 Chunked Transfer-Encoding Decoder (Zero-Heap)
// ============================================================================

enum ChunkedPhase: u8 {
    SizeLine,
    Data,
    DataCr,
    DataLf,
    Done,
}

struct ChunkedStreamDecoder {
    phase: ChunkedPhase = ChunkedPhase.SizeLine,
    size_buf: [32]u8 = [0; 32],
    size_len: usize = 0,
    remaining: usize = 0,
    saw_cr: bool = false,

    fn feed(
        *_,
        chunk: []const u8,
        sse: *SseStreamParser,
        acc: *SseTurnAccumulator,
        decode_scratch: []u8,
    ): void! {
        let i: usize = 0;
        while (i < chunk.len && _.phase != ChunkedPhase.Done && !acc.done) {
            switch (_.phase) {
                ChunkedPhase.SizeLine => {
                    const b = chunk[i];
                    i += 1;
                    if (b == '\n') {
                        const raw_line = trimAscii(_.size_buf[0.._.size_len]);
                        // Strip optional chunk extensions `;...`
                        let hex_end = raw_line.len;
                        let k: usize = 0;
                        while (k < raw_line.len) : (k += 1) {
                            if (raw_line[k] == ';') {
                                hex_end = k;
                                break;
                            }
                        }
                        const hex_str = trimAscii(raw_line[0..hex_end]);
                        _.size_len = 0;
                        if (hex_str.len == 0) continue;
                        const sz = std.fmt.parseInt(usize, hex_str, 16) catch return HttpLlmError.InvalidHttpResponse;
                        if (sz == 0) {
                            _.phase = ChunkedPhase.Done;
                        } else {
                            _.remaining = sz;
                            _.phase = ChunkedPhase.Data;
                        }
                    } else if (b != '\r') {
                        if (_.size_len < _.size_buf.len) {
                            _.size_buf[_.size_len] = b;
                            _.size_len += 1;
                        }
                    }
                }
                ChunkedPhase.Data => {
                    const avail = chunk.len - i;
                    const take = if (avail < _.remaining) avail else _.remaining;
                    if (take > 0) {
                        try feedSseChunk(sse, acc, chunk[i .. i + take], decode_scratch);
                        i += take;
                        _.remaining -= take;
                    }
                    if (_.remaining == 0) {
                        _.phase = ChunkedPhase.DataCr;
                    }
                }
                ChunkedPhase.DataCr => {
                    const b = chunk[i];
                    i += 1;
                    if (b == '\r') {
                        _.phase = ChunkedPhase.DataLf;
                    } else if (b == '\n') {
                        _.phase = ChunkedPhase.SizeLine;
                    } else {
                        _.phase = ChunkedPhase.SizeLine;
                    }
                }
                ChunkedPhase.DataLf => {
                    if (chunk[i] == '\n') {
                        i += 1;
                    }
                    _.phase = ChunkedPhase.SizeLine;
                }
                ChunkedPhase.Done => break,
            }
        }
    }
}

// ============================================================================
// URL Parsing, HTTP Header Inspection & POSIX TCP + Optional TLS Transport
// ============================================================================

struct ParsedEndpoint {
    is_ssl: bool = false,
    host: string = "",
    port: u16 = 80,
    base_path: string = "",
}

fn parseBaseUrl(url: string): ParsedEndpoint! {
    let rem = trimAscii(url);
    if (rem.len == 0) return HttpLlmError.InvalidUrl;

    let ep = ParsedEndpoint{};
    if (std.mem.startsWith(u8, rem, "https://")) {
        ep.is_ssl = true;
        ep.port = 443;
        rem = rem[8..];
    } else if (std.mem.startsWith(u8, rem, "http://")) {
        ep.is_ssl = false;
        ep.port = 80;
        rem = rem[7..];
    } else {
        return HttpLlmError.InvalidUrl;
    }

    let host_port = rem;
    if (slash := std.mem.indexOfScalar(u8, rem, '/')) {
        host_port = rem[0..slash];
        ep.base_path = rem[slash..];
    }

    // Trim trailing slash from base_path
    while (ep.base_path.len > 0 && ep.base_path[ep.base_path.len - 1] == '/') {
        ep.base_path = ep.base_path[0 .. ep.base_path.len - 1];
    }

    if (host_port.len == 0) return HttpLlmError.InvalidUrl;

    if (host_port[0] == '[') {
        // IPv6 literal [::1]:port
        const close_idx = std.mem.indexOfScalar(u8, host_port, ']') ?? return HttpLlmError.InvalidUrl;
        ep.host = host_port[1..close_idx];
        if (close_idx + 1 < host_port.len) {
            if (host_port[close_idx + 1] != ':') return HttpLlmError.InvalidUrl;
            ep.port = std.fmt.parseInt(u16, host_port[close_idx + 2 ..], 10) catch return HttpLlmError.InvalidUrl;
        }
    } else if (colon := std.mem.indexOfScalar(u8, host_port, ':')) {
        ep.host = host_port[0..colon];
        ep.port = std.fmt.parseInt(u16, host_port[colon + 1 ..], 10) catch return HttpLlmError.InvalidUrl;
    } else {
        ep.host = host_port;
    }

    if (ep.host.len == 0) return HttpLlmError.InvalidUrl;
    return ep;
}

pub fn resolveEndpointPath(base_path: string, provider: LlmProviderKind, model: string, out_buf: []u8): string! {
    if (std.mem.endsWith(u8, base_path, "/chat/completions") ||
        std.mem.endsWith(u8, base_path, "/messages") ||
        std.mem.endsWith(u8, base_path, "/responses") ||
        std.mem.indexOf(u8, base_path, ":streamGenerateContent") != null ||
        std.mem.indexOf(u8, base_path, ":generateContent") != null)
    {
        return base_path;
    }
    if (provider == LlmProviderKind.Gemini) {
        const prefix: string = if (std.mem.endsWith(u8, base_path, "/v1beta") || std.mem.endsWith(u8, base_path, "/v1"))
            "/models/"
        else
            "/v1beta/models/";
        const tail: string = ":streamGenerateContent?alt=sse";
        const total = base_path.len + prefix.len + model.len + tail.len;
        if (total > out_buf.len) return HttpLlmError.InvalidUrl;
        let off: usize = 0;
        if (base_path.len > 0) {
            @memcpy(out_buf[off .. off + base_path.len], base_path);
            off += base_path.len;
        }
        @memcpy(out_buf[off .. off + prefix.len], prefix);
        off += prefix.len;
        if (model.len > 0) {
            @memcpy(out_buf[off .. off + model.len], model);
            off += model.len;
        }
        @memcpy(out_buf[off .. off + tail.len], tail);
        return out_buf[0..total];
    }
    const suffix: string = switch (provider) {
        LlmProviderKind.Anthropic => if (std.mem.endsWith(u8, base_path, "/v1")) "/messages" else "/v1/messages",
        LlmProviderKind.OpenAIResponses => if (std.mem.endsWith(u8, base_path, "/v1")) "/responses" else "/v1/responses",
        else => if (std.mem.endsWith(u8, base_path, "/v1")) "/chat/completions" else "/v1/chat/completions",
    };
    const total = base_path.len + suffix.len;
    if (total > out_buf.len) return HttpLlmError.InvalidUrl;
    if (base_path.len > 0) {
        @memcpy(out_buf[0..base_path.len], base_path);
    }
    @memcpy(out_buf[base_path.len..total], suffix);
    return out_buf[0..total];
}

fn parseHttpStatusCode(hdr_block: []const u8): u16? {
    if (hdr_block.len < 12) return null;
    if (!std.mem.startsWith(u8, hdr_block, "HTTP/")) return null;
    const sp1 = std.mem.indexOfScalar(u8, hdr_block, ' ') ?? return null;
    let p = sp1 + 1;
    while (p < hdr_block.len && hdr_block[p] == ' ') : (p += 1) {}
    if (p + 3 > hdr_block.len) return null;
    return std.fmt.parseInt(u16, hdr_block[p .. p + 3], 10) catch null;
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

fn headerBlockIsChunked(hdr_block: []const u8): bool {
    let pos: usize = 0;
    while (pos < hdr_block.len) {
        const nl_rel = std.mem.indexOfScalar(u8, hdr_block[pos..], '\n');
        const line_end = if (nl_rel != null) (pos + nl_rel.?) else hdr_block.len;
        const line = trimAscii(hdr_block[pos..line_end]);
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const name = trimAscii(line[0..colon]);
            if (std.ascii.eqlIgnoreCase(name, "transfer-encoding")) {
                const val = trimAscii(line[colon + 1 ..]);
                if (containsAsciiIgnoreCase(val, "chunked")) {
                    return true;
                }
            }
        }
        if (nl_rel == null) break;
        pos = line_end + 1;
    }
    return false;
}

fn connectTcpSocket(alloc: std.mem.Allocator, host: string, port: u16, timeout_ms: u32): i32! {
    let host_z = alloc.allocSentinel(u8, host.len, 0) catch return HttpLlmError.OutOfMemory;
    defer alloc.free(host_z);
    @memcpy(host_z[0..host.len], host);

    let port_buf: [16]u8 = undefined;
    const port_slice = std.fmt.bufPrint(&port_buf, "{d}\x00", .{port}) catch return HttpLlmError.InvalidUrl;
    const port_z: [*:0]const u8 = unsafe { @ptrCast(port_slice.ptr) };

    let hints: std.c.addrinfo = std.mem.zeroes(std.c.addrinfo);
    hints.family = std.c.AF.UNSPEC;
    hints.socktype = std.c.SOCK.STREAM;

    let res_ptr: (*std.c.addrinfo)? = null;
    const gai_rc = std.c.getaddrinfo(host_z.ptr, port_z, &hints, &res_ptr);
    if (@intFromEnum(gai_rc) != 0 || res_ptr == null) {
        return HttpLlmError.ConnectFailed;
    }
    defer std.c.freeaddrinfo(res_ptr.?);

    let sock_fd: i32 = -1;
    let cur: (*std.c.addrinfo)? = res_ptr;
    while (cur != null) {
        const ai = cur.?;
        const fd = std.c.socket(@intCast(ai.family), @intCast(ai.socktype), @intCast(ai.protocol));
        if (fd >= 0) {
            if (timeout_ms > 0) {
                let tv: std.c.timeval = std.mem.zeroes(std.c.timeval);
                tv.sec = @intCast(timeout_ms / 1000);
                tv.usec = @intCast((timeout_ms % 1000) * 1000);
                const tv_bytes = std.mem.asBytes(&tv);
                * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.RCVTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
                * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.SNDTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
            }
            if (ai.addr != null && std.c.connect(fd, ai.addr.?, ai.addrlen) == 0) {
                sock_fd = fd;
                break;
            }
            * = std.c.close(fd);
        }
        cur = ai.next;
    }

    if (sock_fd < 0) return HttpLlmError.ConnectFailed;
    return sock_fd;
}

fn writeRawSocketAll(fd: i32, data: []const u8): void! {
    let sent: usize = 0;
    while (sent < data.len) {
        const n = std.c.send(fd, data.ptr + sent, data.len - sent, 0);
        if (n <= 0) return HttpLlmError.WriteFailed;
        const written: usize = @intCast(n);
        sent += written;
    }
}

fn readTransportChunk(fd: i32, tls_opt: TlsDynSession?, buf: []u8): usize! {
    if (sess := tls_opt) {
        const n = sess.read(buf) catch return HttpLlmError.ReadFailed;
        return n;
    }
    const n = std.c.recv(fd, buf.ptr, buf.len, 0);
    if (n < 0) return HttpLlmError.ReadFailed;
    const got: usize = @intCast(n);
    return got;
}

/// Streams a chat completion request over HTTP/1.1 (or HTTPS TLS 1.2/1.3) to OpenAI-compatible,
/// Anthropic, DeepSeek, or Ollama endpoints.
/// Uses a fixed 16 KB incremental read buffer and feeds SSE chunks directly into `sse.cp` & `llmStream.cp`.
pub fn streamChatCompletion(
    alloc: std.mem.Allocator,
    cfg: LlmRequestConfig,
    messages_json: string,
    tools_json: string,
    on_delta: LlmDeltaCallback?,
    userdata: usize,
    out_text_buf: []u8,
    out_tool_calls_buf: []u8,
): LlmTurnResult! {
    const ep = try parseBaseUrl(cfg.base_url);
    let path_buf: [1024]u8 = undefined;
    const req_path = try resolveEndpointPath(ep.base_path, cfg.provider, cfg.model, path_buf[0..]);

    const body_json = try buildProviderRequestJson(alloc, cfg, messages_json, tools_json);
    defer alloc.free(body_json);

    // Build HTTP/1.1 request headers
    let req_hdrs: std.ArrayListUnmanaged(u8) = .empty;
    defer req_hdrs.deinit(alloc);

    try req_hdrs.appendSlice(alloc, "POST ");
    try req_hdrs.appendSlice(alloc, req_path);
    try req_hdrs.appendSlice(alloc, " HTTP/1.1\r\nHost: ");
    try req_hdrs.appendSlice(alloc, ep.host);
    if ((ep.is_ssl && ep.port != 443) || (!ep.is_ssl && ep.port != 80)) {
        let pbuf: [16]u8 = undefined;
        const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{ep.port}) catch return HttpLlmError.OutOfMemory;
        try req_hdrs.appendSlice(alloc, ps);
    }
    try req_hdrs.appendSlice(alloc, "\r\nContent-Type: application/json\r\nAccept: text/event-stream\r\nConnection: close\r\n");

    if (cfg.provider == LlmProviderKind.Anthropic) {
        try req_hdrs.appendSlice(alloc, "anthropic-version: 2023-06-01\r\n");
        if (cfg.api_key.len > 0) {
            try req_hdrs.appendSlice(alloc, "x-api-key: ");
            try req_hdrs.appendSlice(alloc, cfg.api_key);
            try req_hdrs.appendSlice(alloc, "\r\n");
        }
    } else if (cfg.provider == LlmProviderKind.Gemini) {
        if (cfg.api_key.len > 0) {
            try req_hdrs.appendSlice(alloc, "x-goog-api-key: ");
            try req_hdrs.appendSlice(alloc, cfg.api_key);
            try req_hdrs.appendSlice(alloc, "\r\n");
        }
    } else if (cfg.api_key.len > 0) {
        try req_hdrs.appendSlice(alloc, "Authorization: Bearer ");
        try req_hdrs.appendSlice(alloc, cfg.api_key);
        try req_hdrs.appendSlice(alloc, "\r\n");
    }

    let cl_buf: [64]u8 = undefined;
    const cl_line = std.fmt.bufPrint(&cl_buf, "Content-Length: {d}\r\n\r\n", .{body_json.len}) catch return HttpLlmError.OutOfMemory;
    try req_hdrs.appendSlice(alloc, cl_line);

    const fd = try connectTcpSocket(alloc, ep.host, ep.port, cfg.timeout_ms);
    defer { * = std.c.close(fd); }

    let tls_opt: TlsDynSession? = null;
    defer {
        if (tls_opt != null) {
            tls_opt.?.close();
        }
    }

    if (ep.is_ssl) {
        const sess = TlsDynSession.connect(fd, ep.host, TlsDynOptions{}) catch return HttpLlmError.TlsHandshakeFailed;
        tls_opt = sess;
        tls_opt.?.writeAll(req_hdrs.items) catch return HttpLlmError.WriteFailed;
        tls_opt.?.writeAll(body_json) catch return HttpLlmError.WriteFailed;
    } else {
        try writeRawSocketAll(fd, req_hdrs.items);
        try writeRawSocketAll(fd, body_json);
    }

    // Fixed 16 KB incremental read buffer + SSE/delta scratch buffers
    let read_buf: [HTTP_LLM_READ_BUF_SIZE]u8 = undefined;
    let hdr_buf: [HTTP_LLM_HEADER_BUF_SIZE]u8 = undefined;
    let hdr_len: usize = 0;
    let headers_parsed = false;
    let http_status: u16 = 0;
    let is_chunked = false;

    let line_arr: [16384]u8 = undefined;
    let data_arr: [16384]u8 = undefined;
    let event_arr: [256]u8 = undefined;
    let id_arr: [256]u8 = undefined;
    let decode_scratch: [16384]u8 = undefined;

    let line_slice: []u8 = line_arr[0..];
    let data_slice: []u8 = data_arr[0..];
    let event_slice: []u8 = event_arr[0..];
    let id_slice: []u8 = id_arr[0..];

    let sse = initSseParser(line_slice, data_slice, event_slice, id_slice);
    let acc = SseTurnAccumulator.init(cfg.provider, on_delta, userdata, out_text_buf, out_tool_calls_buf);
    let chunked_dec = ChunkedStreamDecoder{};

    while (!acc.done) {
        const n = try readTransportChunk(fd, tls_opt, read_buf[0..]);
        if (n == 0) break;
        const incoming = read_buf[0..n];

        if (!headers_parsed) {
            if (hdr_len + incoming.len > hdr_buf.len) {
                return HttpLlmError.InvalidHttpResponse;
            }
            @memcpy(hdr_buf[hdr_len .. hdr_len + incoming.len], incoming);
            hdr_len += incoming.len;

            if (sep := std.mem.indexOf(u8, hdr_buf[0..hdr_len], "\r\n\r\n")) {
                const hdr_block = hdr_buf[0..sep];
                http_status = parseHttpStatusCode(hdr_block) ?? return HttpLlmError.InvalidHttpResponse;
                is_chunked = headerBlockIsChunked(hdr_block);
                headers_parsed = true;

                if (http_status < 200 || http_status >= 300) {
                    return HttpLlmError.HttpErrorStatus;
                }

                const body_rem = hdr_buf[sep + 4 .. hdr_len];
                if (body_rem.len > 0) {
                    if (is_chunked) {
                        try chunked_dec.feed(body_rem, *sse, *acc, decode_scratch[0..]);
                    } else {
                        try feedSseChunk(*sse, *acc, body_rem, decode_scratch[0..]);
                    }
                }
            }
        } else {
            if (is_chunked) {
                try chunked_dec.feed(incoming, *sse, *acc, decode_scratch[0..]);
            } else {
                try feedSseChunk(*sse, *acc, incoming, decode_scratch[0..]);
            }
        }
    }

    if (!headers_parsed) {
        return HttpLlmError.InvalidHttpResponse;
    }

    if (!acc.done) {
        try feedSseChunk(*sse, *acc, "\n\n", decode_scratch[0..]);
    }
    return acc.finish(http_status);
}

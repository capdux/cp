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
}

/// Maps `LlmProviderKind` to its underlying SSE wire protocol (`OpenAi`, `Anthropic`, or `Gemini`).
pub fn providerWire(provider: LlmProviderKind): LlmProviderWire {
    return switch (provider) {
        LlmProviderKind.Anthropic => LlmProviderWire.Anthropic,
        LlmProviderKind.Gemini => LlmProviderWire.Gemini,
        LlmProviderKind.OpenAiCompat => LlmProviderWire.OpenAi,
        LlmProviderKind.DeepSeek => LlmProviderWire.OpenAi,
        LlmProviderKind.Ollama => LlmProviderWire.OpenAi,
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

/// Builds the provider-specific streaming chat request JSON payload (`"stream": true`).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn buildProviderRequestJson(
    alloc: std.mem.Allocator,
    cfg: LlmRequestConfig,
    messages_json: string,
    tools_json: string,
): ([]u8)! {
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

    fn handleSseEvent(*_, ev_type: string, data: string, scratch: []u8) {
        if (_.done) return;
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
        return LlmTurnResult{
            prompt_tokens: _.prompt_tokens,
            completion_tokens: _.completion_tokens,
            text_len: _.text_len,
            tool_call_count: _.tool_call_count,
            http_status: http_status,
            tool_calls_len: _.tools_len,
            truncated: _.truncated,
        };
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

fn resolveEndpointPath(base_path: string, provider: LlmProviderKind, model: string, out_buf: []u8): string! {
    if (std.mem.endsWith(u8, base_path, "/chat/completions") ||
        std.mem.endsWith(u8, base_path, "/messages") ||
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

// @cap/mcp-client — Pure-CP Model Context Protocol (MCP 2024-11-05 / 2025-03-26)
// JSON-RPC 2.0 client, transport framing, and multi-server tool catalog engine.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const MCP_JSONRPC_VERSION: []const u8 = "2.0";
pub const MCP_PROTOCOL_VERSION: []const u8 = "2025-03-26";
pub const MCP_PROTOCOL_VERSION_2024_11_05: []const u8 = "2024-11-05";
pub const DEFAULT_MAX_LINE_BYTES: usize = 4 * 1024 * 1024; // 4 MiB line DoS guard
const MAX_JSON_DEPTH: usize = 64;
const DEFAULT_EMPTY_SCHEMA: []const u8 = "{\"type\":\"object\",\"properties\":{}}";

pub err McpError {
    OutOfMemory,
    LineTooLong,
    InvalidJson,
    InvalidJsonRpcVersion,
    MissingField,
    JsonRpcError,
    InvalidSseEvent,
}

// ============================================================================
// 1. Low-Level Formatting & JSON Escaping Helpers
// ============================================================================

fn appendInt64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: i64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return McpError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return McpError.OutOfMemory;
}

fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"') catch return McpError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return McpError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return McpError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return McpError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return McpError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return McpError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return McpError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return McpError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex_chars[(c >> 4) & 0x0F], hex_chars[c & 0x0F]];
            out.appendSlice(alloc, esc[0..]) catch return McpError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return McpError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return McpError.OutOfMemory;
}

fn isJsonWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isBlankLine(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len) {
        const c = line[i];
        if (c != ' ' && c != '\t' && c != '\r') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn dupeSlice(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    if (s.len == 0) {
        return "";
    }
    return alloc.dupe(u8, s) catch return McpError.OutOfMemory;
}

fn freeOwnedSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        alloc.free(s);
    }
}

fn hexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn parseHex4(s: []const u8): u16? {
    if (s.len < 4) return null;
    const h0 = hexVal(s[0]) ?? return null;
    const h1 = hexVal(s[1]) ?? return null;
    const h2 = hexVal(s[2]) ?? return null;
    const h3 = hexVal(s[3]) ?? return null;
    return (h0 << 12) | (h1 << 8) | (h2 << 4) | h3;
}

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): void! {
    let buf: [4]u8 = [0; 4];
    const n = std.unicode.utf8Encode(cp, buf[0..]) catch return McpError.InvalidJson;
    out.appendSlice(alloc, buf[0..n]) catch return McpError.OutOfMemory;
}

// ============================================================================
// 2. MCP Transport Framing (Stdio NDJSON + Streamable HTTP SSE)
// ============================================================================

/// Encodes a single MCP stdio JSON-RPC frame by appending a trailing `\n`.
pub fn encodeStdioFrame(alloc: std.mem.Allocator, json_body: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, json_body.len + 1) catch return McpError.OutOfMemory;
    out.appendSlice(alloc, json_body) catch return McpError.OutOfMemory;
    out.append(alloc, '\n') catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Incremental newline-delimited JSON-RPC (`\n` / `\r\n`) stdio scanner.
/// Supports arbitrary chunk splits, multi-frame chunks, blank-line skipping,
/// and a configurable max-line DoS guard. Deterministic `~init()` / `deinit()` RAII.
pub struct McpStdioScanner {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8) = .empty,
    read_pos: usize = 0,
    max_line_bytes: usize = DEFAULT_MAX_LINE_BYTES,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): McpStdioScanner {
        return McpStdioScanner {
            alloc: alloc,
            max_line_bytes: DEFAULT_MAX_LINE_BYTES,
        };
    }

    pub static fn initWithLimit(alloc: std.mem.Allocator, max_line_bytes: usize): McpStdioScanner {
        return McpStdioScanner {
            alloc: alloc,
            max_line_bytes: max_line_bytes,
        };
    }

    ~init() {
        if (_.active) {
            _.buf.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn pendingBytes(): usize {
        if (_.read_pos >= _.buf.items.len) {
            return 0;
        }
        return _.buf.items.len - _.read_pos;
    }

    fn compact(*_) {
        if (_.read_pos == 0) return;
        if (_.read_pos >= _.buf.items.len) {
            _.buf.items.len = 0;
            _.read_pos = 0;
            return;
        }
        if (_.read_pos >= 4096 && _.read_pos * 2 >= _.buf.items.len) {
            const remaining = _.buf.items.len - _.read_pos;
            std.mem.copyForwards(u8, _.buf.items[0..remaining], _.buf.items[_.read_pos..]);
            _.buf.items.len = remaining;
            _.read_pos = 0;
        }
    }

    pub fn feed(*_, chunk: []const u8): void! {
        if (chunk.len == 0) return;
        _.compact();
        _.buf.appendSlice(_.alloc, chunk) catch return McpError.OutOfMemory;
    }

    /// Extracts the next non-blank JSON-RPC line (without `\r\n` or `\n`).
    /// Returns `null` when more bytes are needed.
    /// Returns `McpError.LineTooLong` if a terminated or unterminated line exceeds `max_line_bytes`.
    pub fn nextFrame(*_, out_alloc: std.mem.Allocator): ([]u8)?! {
        while (_.read_pos < _.buf.items.len) {
            const slice = _.buf.items[_.read_pos..];
            let nl_idx: usize? = null;
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i] == '\n') {
                    nl_idx = i;
                    break;
                }
                i += 1;
            }

            if (nl_idx != null) {
                const pos = nl_idx ?? 0;
                let line = slice[0..pos];
                if (line.len > 0 && line[line.len - 1] == '\r') {
                    line = line[0 .. line.len - 1];
                }
                _.read_pos += pos + 1;
                if (_.read_pos >= _.buf.items.len) {
                    _.buf.items.len = 0;
                    _.read_pos = 0;
                }

                if (line.len > _.max_line_bytes) {
                    return McpError.LineTooLong;
                }
                if (isBlankLine(line)) {
                    continue;
                }
                const owned = out_alloc.dupe(u8, line) catch return McpError.OutOfMemory;
                return owned;
            } else {
                // No newline yet; enforce max_line_bytes on unterminated line (ignoring trailing \r)
                let pending = slice.len;
                if (pending > 0 && slice[pending - 1] == '\r') {
                    pending -= 1;
                }
                if (pending > _.max_line_bytes) {
                    return McpError.LineTooLong;
                }
                return null;
            }
        }
        return null;
    }
}

/// Zero-copy extraction of the first `data:` payload from an MCP Streamable HTTP SSE event block.
/// Ignores SSE comments (`:...`), `event:`, `id:`, `retry:`, and blank lines.
/// Strips the single optional leading space after `data:` and trailing `\r` per WHATWG SSE spec.
pub fn parseSseJsonRpcEvent(event_block: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < event_block.len) {
        let end = pos;
        while (end < event_block.len && event_block[end] != '\n') {
            end += 1;
        }
        let line = event_block[pos..end];
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        pos = if (end < event_block.len) end + 1 else end;

        if (line.len == 0 || line[0] == ':') {
            continue;
        }
        if (line.len >= 5 && std.mem.eql(u8, line[0..5], "data:")) {
            let payload = line[5..];
            if (payload.len > 0 && payload[0] == ' ') {
                payload = payload[1..];
            }
            if (payload.len > 0) {
                return payload;
            }
        }
    }
    return null;
}

/// Allocating variant of `parseSseJsonRpcEvent` that concatenates multiple `data:` lines
/// in a single SSE event block with `\n` per the WHATWG SSE specification.
pub fn parseSseJsonRpcEventAlloc(alloc: std.mem.Allocator, event_block: []const u8): ([]u8)?! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let found_any = false;

    let pos: usize = 0;
    while (pos < event_block.len) {
        let end = pos;
        while (end < event_block.len && event_block[end] != '\n') {
            end += 1;
        }
        let line = event_block[pos..end];
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        pos = if (end < event_block.len) end + 1 else end;

        if (line.len == 0 || line[0] == ':') {
            continue;
        }
        if (line.len >= 5 && std.mem.eql(u8, line[0..5], "data:")) {
            let payload = line[5..];
            if (payload.len > 0 && payload[0] == ' ') {
                payload = payload[1..];
            }
            if (found_any) {
                out.append(alloc, '\n') catch return McpError.OutOfMemory;
            }
            out.appendSlice(alloc, payload) catch return McpError.OutOfMemory;
            found_any = true;
        }
    }

    if (!found_any || out.items.len == 0) {
        out.deinit(alloc);
        return null;
    }
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

// ============================================================================
// 3. MCP JSON-RPC 2.0 Request & Notification Builders
// ============================================================================

fn buildCursorParamsRequest(alloc: std.mem.Allocator, id: i64, method: []const u8, cursor: ([]const u8)?): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, method)?;
    out.appendSlice(alloc, ",\"params\":{") catch return McpError.OutOfMemory;
    if (cursor != null) {
        const c = cursor ?? "";
        if (c.len > 0) {
            out.appendSlice(alloc, "\"cursor\":") catch return McpError.OutOfMemory;
            appendJsonString(alloc, &out, c)?;
        }
    }
    out.appendSlice(alloc, "}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Builds an MCP `initialize` JSON-RPC 2.0 request using `MCP_PROTOCOL_VERSION` ("2025-03-26").
pub fn buildInitializeRequest(
    alloc: std.mem.Allocator,
    id: i64,
    client_name: []const u8,
    client_version: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":\"initialize\",\"params\":{\"protocolVersion\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, MCP_PROTOCOL_VERSION)?;
    out.appendSlice(alloc, ",\"capabilities\":{},\"clientInfo\":{\"name\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, client_name)?;
    out.appendSlice(alloc, ",\"version\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, client_version)?;
    out.appendSlice(alloc, "}}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Builds an MCP `notifications/initialized` JSON-RPC 2.0 notification (no `id`).
pub fn buildInitializedNotification(alloc: std.mem.Allocator): ([]u8)! {
    return alloc.dupe(u8, "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\",\"params\":{}}") catch return McpError.OutOfMemory;
}

/// Builds an MCP `ping` JSON-RPC 2.0 request.
pub fn buildPingRequest(alloc: std.mem.Allocator, id: i64): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":\"ping\",\"params\":{}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Builds an MCP `tools/list` JSON-RPC 2.0 request with optional pagination `cursor`.
pub fn buildToolsListRequest(alloc: std.mem.Allocator, id: i64, cursor: ([]const u8)?): ([]u8)! {
    return buildCursorParamsRequest(alloc, id, "tools/list", cursor);
}

/// Builds an MCP `tools/call` JSON-RPC 2.0 request.
/// `arguments_json` should be a valid JSON object string (defaults to `{}` when empty).
pub fn buildToolsCallRequest(
    alloc: std.mem.Allocator,
    id: i64,
    tool_name: []const u8,
    arguments_json: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":\"tools/call\",\"params\":{\"name\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, tool_name)?;
    out.appendSlice(alloc, ",\"arguments\":") catch return McpError.OutOfMemory;
    if (arguments_json.len == 0) {
        out.appendSlice(alloc, "{}") catch return McpError.OutOfMemory;
    } else {
        out.appendSlice(alloc, arguments_json) catch return McpError.OutOfMemory;
    }
    out.appendSlice(alloc, "}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Builds an MCP `resources/list` JSON-RPC 2.0 request with optional pagination `cursor`.
pub fn buildResourcesListRequest(alloc: std.mem.Allocator, id: i64, cursor: ([]const u8)?): ([]u8)! {
    return buildCursorParamsRequest(alloc, id, "resources/list", cursor);
}

/// Builds an MCP `resources/read` JSON-RPC 2.0 request.
pub fn buildResourcesReadRequest(alloc: std.mem.Allocator, id: i64, uri: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":\"resources/read\",\"params\":{\"uri\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, uri)?;
    out.appendSlice(alloc, "}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Builds an MCP `prompts/list` JSON-RPC 2.0 request with optional pagination `cursor`.
pub fn buildPromptsListRequest(alloc: std.mem.Allocator, id: i64, cursor: ([]const u8)?): ([]u8)! {
    return buildCursorParamsRequest(alloc, id, "prompts/list", cursor);
}

/// Builds an MCP `prompts/get` JSON-RPC 2.0 request with optional `arguments_json`.
pub fn buildPromptsGetRequest(
    alloc: std.mem.Allocator,
    id: i64,
    name: []const u8,
    arguments_json: ([]const u8)?,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return McpError.OutOfMemory;
    appendInt64(alloc, &out, id)?;
    out.appendSlice(alloc, ",\"method\":\"prompts/get\",\"params\":{\"name\":") catch return McpError.OutOfMemory;
    appendJsonString(alloc, &out, name)?;
    if (arguments_json != null) {
        const args = arguments_json ?? "";
        if (args.len > 0) {
            out.appendSlice(alloc, ",\"arguments\":") catch return McpError.OutOfMemory;
            out.appendSlice(alloc, args) catch return McpError.OutOfMemory;
        }
    }
    out.appendSlice(alloc, "}}") catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

// ============================================================================
// 4. Minimal Recursive JSON Scanner & Decoder (Zero External Deps)
// ============================================================================

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWhitespace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    /// Scans a JSON string literal starting at `"` and returns the raw slice *inside* quotes.
    fn scanRawString(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return McpError.InvalidJson;
        }
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\') {
                _.pos += 2;
                if (_.pos > _.src.len) return McpError.InvalidJson;
                continue;
            }
            if (c == '"') {
                const raw = _.src[start.._.pos];
                _.pos += 1;
                return raw;
            }
            if (c < 0x20) {
                return McpError.InvalidJson;
            }
            _.pos += 1;
        }
        return McpError.InvalidJson;
    }

    /// Scans a JSON string literal and returns an owned unescaped UTF-8 string.
    fn parseStringAlloc(*_, alloc: std.mem.Allocator): ([]u8)! {
        const raw = _.scanRawString()?;
        return unescapeJsonString(alloc, raw);
    }

    /// Skips any valid JSON value and returns its exact raw slice in `_.src`.
    fn skipValue(*_, depth: usize): ([]const u8)! {
        if (depth > MAX_JSON_DEPTH) return McpError.InvalidJson;
        _.skipWs();
        if (_.pos >= _.src.len) return McpError.InvalidJson;
        const start = _.pos;
        const c = _.src[_.pos];

        if (c == '"') {
            let _raw = _.scanRawString()?;
            return _.src[start.._.pos];
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return _.src[start.._.pos];
            }
            while (true) {
                let _k = _.scanRawString()?;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ':') return McpError.InvalidJson;
                _.pos += 1;
                let _v = _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) return McpError.InvalidJson;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return _.src[start.._.pos];
                }
                return McpError.InvalidJson;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return _.src[start.._.pos];
            }
            while (true) {
                let _v = _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) return McpError.InvalidJson;
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return _.src[start.._.pos];
                }
                return McpError.InvalidJson;
            }
        }
        if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return _.src[start.._.pos];
            }
            return McpError.InvalidJson;
        }
        if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return _.src[start.._.pos];
            }
            return McpError.InvalidJson;
        }
        if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return _.src[start.._.pos];
            }
            return McpError.InvalidJson;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            if (c == '-') _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return McpError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
            if (_.pos < _.src.len && _.src[_.pos] == '.') {
                _.pos += 1;
                if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                    return McpError.InvalidJson;
                }
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                }
            }
            if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
                _.pos += 1;
                if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                    _.pos += 1;
                }
                if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                    return McpError.InvalidJson;
                }
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                }
            }
            return _.src[start.._.pos];
        }
        return McpError.InvalidJson;
    }
}

fn unescapeJsonString(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, raw.len) catch return McpError.OutOfMemory;

    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c != '\\') {
            out.append(alloc, c) catch return McpError.OutOfMemory;
            i += 1;
            continue;
        }
        i += 1;
        if (i >= raw.len) return McpError.InvalidJson;
        const esc = raw[i];
        if (esc == '"' || esc == '\\' || esc == '/') {
            out.append(alloc, esc) catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 'b') {
            out.append(alloc, 0x08) catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 'f') {
            out.append(alloc, 0x0C) catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 'n') {
            out.append(alloc, '\n') catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 'r') {
            out.append(alloc, '\r') catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 't') {
            out.append(alloc, '\t') catch return McpError.OutOfMemory;
            i += 1;
        } else if (esc == 'u') {
            if (i + 5 > raw.len) return McpError.InvalidJson;
            const code1 = parseHex4(raw[i + 1 .. i + 5]) ?? return McpError.InvalidJson;
            i += 5;
            if (code1 >= 0xD800 && code1 <= 0xDBFF) {
                // High surrogate: expect \uXXXX low surrogate
                if (i + 6 <= raw.len && raw[i] == '\\' && raw[i + 1] == 'u') {
                    const code2 = parseHex4(raw[i + 2 .. i + 6]) ?? return McpError.InvalidJson;
                    if (code2 >= 0xDC00 && code2 <= 0xDFFF) {
                        const hi: u32 = (code1 - 0xD800) as u32;
                        const lo: u32 = (code2 - 0xDC00) as u32;
                        const cp: u21 = (0x10000 + (hi << 10) + lo) as u21;
                        appendUtf8Codepoint(alloc, &out, cp)?;
                        i += 6;
                        continue;
                    }
                }
                return McpError.InvalidJson;
            }
            appendUtf8Codepoint(alloc, &out, code1 as u21)?;
        } else {
            return McpError.InvalidJson;
        }
    }

    if (out.items.len == 0) {
        out.deinit(alloc);
        return "";
    }
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Unwraps a JSON-RPC 2.0 response envelope (`{"jsonrpc":"2.0","id":...,"result":{...}}`)
/// and returns the raw slice of the `"result"` object.
/// If `"error"` is present, returns `McpError.JsonRpcError`.
/// If the input is already a bare result object (no `"jsonrpc"`, `"result"`, or `"error"`),
/// validates it as a JSON object and returns it directly.
fn unwrapJsonRpcResultObject(json: []const u8): ([]const u8)! {
    let cur = JsonCursor { src: json };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return McpError.InvalidJson;
    }
    const obj_start = cur.pos;
    cur.pos += 1;
    cur.skipWs();

    let result_slice: ([]const u8)? = null;
    let has_error = false;
    let has_jsonrpc = false;

    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        cur.skipWs();
        if (cur.pos != cur.src.len) return McpError.InvalidJson;
        return cur.src[obj_start..cur.pos];
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        const val = cur.skipValue(1)?;

        if (std.mem.eql(u8, key, "jsonrpc")) {
            has_jsonrpc = true;
            if (!std.mem.eql(u8, val, "\"2.0\"")) {
                return McpError.InvalidJsonRpcVersion;
            }
        } else if (std.mem.eql(u8, key, "result")) {
            result_slice = val;
        } else if (std.mem.eql(u8, key, "error")) {
            if (!std.mem.eql(u8, val, "null")) {
                has_error = true;
            }
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) return McpError.InvalidJson;

    if (has_error) {
        return McpError.JsonRpcError;
    }
    if (result_slice != null) {
        const res = result_slice ?? "";
        if (res.len == 0 || res[0] != '{') {
            return McpError.InvalidJson;
        }
        return res;
    }
    if (has_jsonrpc) {
        return McpError.MissingField;
    }
    return cur.src[obj_start..cur.pos];
}

// ============================================================================
// 5. MCP Response Types & Parsers
// ============================================================================

/// Parsed result of an MCP `initialize` response.
/// Deterministic `~init()` / `deinit()` RAII.
pub struct McpInitializeResult {
    alloc: std.mem.Allocator,
    protocol_version: []u8 = "",
    server_name: []u8 = "",
    server_version: []u8 = "",
    has_tools: bool = false,
    has_resources: bool = false,
    has_prompts: bool = false,
    active: bool = true,

    ~init() {
        if (_.active) {
            freeOwnedSlice(_.alloc, _.protocol_version);
            freeOwnedSlice(_.alloc, _.server_name);
            freeOwnedSlice(_.alloc, _.server_version);
            _.protocol_version = "";
            _.server_name = "";
            _.server_version = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Parses an MCP `initialize` response (full JSON-RPC 2.0 envelope or bare `result` object).
pub fn parseInitializeResult(alloc: std.mem.Allocator, json: []const u8): McpInitializeResult! {
    const res_obj = unwrapJsonRpcResultObject(json)?;
    let out = McpInitializeResult { alloc: alloc };
    errdefer out.deinit();

    let cur = JsonCursor { src: res_obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return out;
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "protocolVersion")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedSlice(alloc, out.protocol_version);
            out.protocol_version = val;
        } else if (std.mem.eql(u8, key, "serverInfo")) {
            const info_slice = cur.skipValue(1)?;
            if (info_slice.len > 0 && info_slice[0] == '{') {
                parseServerInfoObject(alloc, info_slice, &out)?;
            }
        } else if (std.mem.eql(u8, key, "capabilities")) {
            const cap_slice = cur.skipValue(1)?;
            if (cap_slice.len > 0 && cap_slice[0] == '{') {
                parseCapabilitiesObject(cap_slice, &out)?;
            }
        } else {
            let _skip = cur.skipValue(1)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    return out;
}

fn parseServerInfoObject(alloc: std.mem.Allocator, obj: []const u8, out: *McpInitializeResult): void! {
    let cur = JsonCursor { src: obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') return;

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "name")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedSlice(alloc, out.server_name);
            out.server_name = val;
        } else if (std.mem.eql(u8, key, "version")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedSlice(alloc, out.server_version);
            out.server_version = val;
        } else {
            let _skip = cur.skipValue(2)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }
}

fn parseCapabilitiesObject(obj: []const u8, out: *McpInitializeResult): void! {
    let cur = JsonCursor { src: obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') return;

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        const val = cur.skipValue(2)?;
        const is_present = !std.mem.eql(u8, val, "null") && !std.mem.eql(u8, val, "false");

        if (std.mem.eql(u8, key, "tools")) {
            out.has_tools = is_present;
        } else if (std.mem.eql(u8, key, "resources")) {
            out.has_resources = is_present;
        } else if (std.mem.eql(u8, key, "prompts")) {
            out.has_prompts = is_present;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }
}

/// Owned MCP tool definition.
pub struct McpToolDef {
    name: []u8 = "",
    description: []u8 = "",
    input_schema_json: []u8 = "",
    server_name: []u8 = "",
    original_name: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOwnedSlice(alloc, _.name);
        freeOwnedSlice(alloc, _.description);
        freeOwnedSlice(alloc, _.input_schema_json);
        freeOwnedSlice(alloc, _.server_name);
        freeOwnedSlice(alloc, _.original_name);
        _.name = "";
        _.description = "";
        _.input_schema_json = "";
        _.server_name = "";
        _.original_name = "";
    }
}

/// Parsed result of an MCP `tools/list` response.
/// Deterministic `~init()` / `deinit()` RAII.
pub struct McpToolsListResult {
    alloc: std.mem.Allocator,
    tools: std.ArrayListUnmanaged(McpToolDef) = .empty,
    next_cursor: ([]u8)? = null,
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tools.items.len) {
                _.tools.items[i].deinit(_.alloc);
                i += 1;
            }
            _.tools.deinit(_.alloc);
            if (_.next_cursor != null) {
                freeOwnedSlice(_.alloc, _.next_cursor ?? "");
                _.next_cursor = null;
            }
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

fn parseSingleToolObject(alloc: std.mem.Allocator, obj: []const u8, server_name: []const u8): McpToolDef! {
    let tool = McpToolDef {};
    errdefer tool.deinit(alloc);

    let cur = JsonCursor { src: obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();

    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return McpError.MissingField;
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "name")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedSlice(alloc, tool.name);
            tool.name = val;
        } else if (std.mem.eql(u8, key, "description")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const val = cur.parseStringAlloc(alloc)?;
                freeOwnedSlice(alloc, tool.description);
                tool.description = val;
            } else {
                let _skip = cur.skipValue(3)?;
            }
        } else if (std.mem.eql(u8, key, "inputSchema")) {
            const raw_schema = cur.skipValue(3)?;
            if (raw_schema.len > 0 && raw_schema[0] == '{') {
                const duped = dupeSlice(alloc, raw_schema)?;
                freeOwnedSlice(alloc, tool.input_schema_json);
                tool.input_schema_json = duped;
            }
        } else {
            let _skip = cur.skipValue(3)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    if (tool.name.len == 0) {
        return McpError.MissingField;
    }
    if (tool.input_schema_json.len == 0) {
        tool.input_schema_json = dupeSlice(alloc, DEFAULT_EMPTY_SCHEMA)?;
    }
    tool.server_name = dupeSlice(alloc, server_name)?;
    tool.original_name = dupeSlice(alloc, tool.name)?;
    return tool;
}

/// Parses an MCP `tools/list` response (full JSON-RPC 2.0 envelope or bare `result` object).
pub fn parseToolsListResult(alloc: std.mem.Allocator, json: []const u8, server_name: []const u8): McpToolsListResult! {
    const res_obj = unwrapJsonRpcResultObject(json)?;
    let out = McpToolsListResult { alloc: alloc };
    errdefer out.deinit();

    let cur = JsonCursor { src: res_obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return out;
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "tools")) {
            const arr_slice = cur.skipValue(1)?;
            if (arr_slice.len == 0 || arr_slice[0] != '[') return McpError.InvalidJson;
            let acur = JsonCursor { src: arr_slice };
            acur.pos += 1;
            acur.skipWs();
            if (acur.pos < acur.src.len && acur.src[acur.pos] != ']') {
                while (true) {
                    const elem = acur.skipValue(2)?;
                    let tool = parseSingleToolObject(alloc, elem, server_name)?;
                    errdefer tool.deinit(alloc);
                    out.tools.append(alloc, tool) catch return McpError.OutOfMemory;

                    acur.skipWs();
                    if (acur.pos >= acur.src.len) return McpError.InvalidJson;
                    if (acur.src[acur.pos] == ',') {
                        acur.pos += 1;
                        continue;
                    }
                    if (acur.src[acur.pos] == ']') {
                        acur.pos += 1;
                        break;
                    }
                    return McpError.InvalidJson;
                }
            }
        } else if (std.mem.eql(u8, key, "nextCursor")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                const cursor_str = cur.parseStringAlloc(alloc)?;
                if (out.next_cursor != null) {
                    freeOwnedSlice(alloc, out.next_cursor ?? "");
                    out.next_cursor = null;
                }
                if (cursor_str.len > 0) {
                    out.next_cursor = cursor_str;
                }
            } else {
                let _skip = cur.skipValue(1)?;
            }
        } else {
            let _skip = cur.skipValue(1)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    return out;
}

/// Parsed result of an MCP `tools/call` response.
/// Deterministic `~init()` / `deinit()` RAII.
pub struct McpToolCallResult {
    alloc: std.mem.Allocator,
    is_error: bool = false,
    text_content: []u8 = "",
    raw_json: []u8 = "",
    active: bool = true,

    ~init() {
        if (_.active) {
            freeOwnedSlice(_.alloc, _.text_content);
            freeOwnedSlice(_.alloc, _.raw_json);
            _.text_content = "";
            _.raw_json = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

fn extractContentItemText(alloc: std.mem.Allocator, obj: []const u8): ([]u8)?! {
    let cur = JsonCursor { src: obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') return null;

    let text_val: ([]u8)? = null;
    errdefer {
        if (text_val != null) {
            freeOwnedSlice(alloc, text_val ?? "");
        }
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "text") && cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
            const parsed = cur.parseStringAlloc(alloc)?;
            if (text_val != null) {
                freeOwnedSlice(alloc, text_val ?? "");
            }
            text_val = parsed;
        } else {
            let _skip = cur.skipValue(3)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    return text_val;
}

/// Parses an MCP `tools/call` response (full JSON-RPC 2.0 envelope or bare `result` object).
/// Extracts `isError`, concatenates `content[].text` items (joined by `\n`), and preserves `raw_json`.
pub fn parseToolsCallResult(alloc: std.mem.Allocator, json: []const u8): McpToolCallResult! {
    const res_obj = unwrapJsonRpcResultObject(json)?;
    let out = McpToolCallResult { alloc: alloc };
    errdefer out.deinit();

    out.raw_json = dupeSlice(alloc, res_obj)?;

    let text_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer text_buf.deinit(alloc);
    let text_count: usize = 0;

    let cur = JsonCursor { src: res_obj };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') return McpError.InvalidJson;
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return out;
    }

    while (true) {
        const key = cur.scanRawString()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') return McpError.InvalidJson;
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "isError")) {
            const val = cur.skipValue(1)?;
            if (std.mem.eql(u8, val, "true")) {
                out.is_error = true;
            } else if (std.mem.eql(u8, val, "false")) {
                out.is_error = false;
            } else {
                return McpError.InvalidJson;
            }
        } else if (std.mem.eql(u8, key, "content")) {
            const arr_slice = cur.skipValue(1)?;
            if (arr_slice.len == 0 || arr_slice[0] != '[') return McpError.InvalidJson;
            let acur = JsonCursor { src: arr_slice };
            acur.pos += 1;
            acur.skipWs();
            if (acur.pos < acur.src.len && acur.src[acur.pos] != ']') {
                while (true) {
                    const elem = acur.skipValue(2)?;
                    if (elem.len > 0 && elem[0] == '{') {
                        const maybe_text = extractContentItemText(alloc, elem)?;
                        if (maybe_text != null) {
                            const txt = maybe_text ?? "";
                            defer freeOwnedSlice(alloc, txt);
                            if (text_count > 0) {
                                text_buf.append(alloc, '\n') catch return McpError.OutOfMemory;
                            }
                            text_buf.appendSlice(alloc, txt) catch return McpError.OutOfMemory;
                            text_count += 1;
                        }
                    }

                    acur.skipWs();
                    if (acur.pos >= acur.src.len) return McpError.InvalidJson;
                    if (acur.src[acur.pos] == ',') {
                        acur.pos += 1;
                        continue;
                    }
                    if (acur.src[acur.pos] == ']') {
                        acur.pos += 1;
                        break;
                    }
                    return McpError.InvalidJson;
                }
            }
        } else {
            let _skip = cur.skipValue(1)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) return McpError.InvalidJson;
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return McpError.InvalidJson;
    }

    if (text_buf.items.len > 0) {
        out.text_content = text_buf.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
    }
    return out;
}

// ============================================================================
// 6. McpToolCatalog — Multi-Server Tool Registry & OpenAI Flat JSON Exporter
// ============================================================================

fn buildNamespacedToolName(alloc: std.mem.Allocator, server_name: []const u8, tool_name: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, server_name.len + 2 + tool_name.len) catch return McpError.OutOfMemory;
    out.appendSlice(alloc, server_name) catch return McpError.OutOfMemory;
    out.appendSlice(alloc, "__") catch return McpError.OutOfMemory;
    out.appendSlice(alloc, tool_name) catch return McpError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
}

/// Multi-server MCP tool catalog.
/// Aggregates tools across named MCP servers, disambiguates name collisions as `server__tool`,
/// provides O(n) lookup by exposed name or `(server, original_name)`, and exports OpenAI
/// Responses API / `cap:agent` flat `{type:"function", name, description, parameters}` JSON.
/// Deterministic `~init()` / `deinit()` RAII.
pub struct McpToolCatalog {
    alloc: std.mem.Allocator,
    tools: std.ArrayListUnmanaged(McpToolDef) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): McpToolCatalog {
        return McpToolCatalog {
            alloc: alloc,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tools.items.len) {
                _.tools.items[i].deinit(_.alloc);
                i += 1;
            }
            _.tools.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.tools.items.len;
    }

    pub fn items(*_): []const McpToolDef {
        return _.tools.items;
    }

    /// Looks up a tool by its exposed catalog name (plain `tool` or namespaced `server__tool`).
    pub fn lookup(*_, name: []const u8): (*const McpToolDef)? {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].name, name)) {
                return &_.tools.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a tool by `(server_name, original_name)`.
    pub fn lookupByServer(*_, server_name: []const u8, original_name: []const u8): (*const McpToolDef)? {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            const item = &_.tools.items[i];
            if (std.mem.eql(u8, item.server_name, server_name) && std.mem.eql(u8, item.original_name, original_name)) {
                return item;
            }
            i += 1;
        }
        return null;
    }

    /// Registers or updates a single tool from `server_name`.
    /// When a different server already registered a tool with the same `original_name`,
    /// both colliding tools are namespaced as `<server_name>__<tool_name>`.
    pub fn addTool(
        *_,
        server_name: []const u8,
        tool_name: []const u8,
        description: []const u8,
        input_schema_json: []const u8,
    ): void! {
        const schema_src = if (input_schema_json.len > 0) input_schema_json else DEFAULT_EMPTY_SCHEMA;

        // 1. Check if the same (server_name, original_name) already exists -> update in place
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].server_name, server_name) &&
                std.mem.eql(u8, _.tools.items[i].original_name, tool_name))
            {
                const new_desc = dupeSlice(_.alloc, description)?;
                errdefer freeOwnedSlice(_.alloc, new_desc);
                const new_schema = dupeSlice(_.alloc, schema_src)?;
                freeOwnedSlice(_.alloc, _.tools.items[i].description);
                freeOwnedSlice(_.alloc, _.tools.items[i].input_schema_json);
                _.tools.items[i].description = new_desc;
                _.tools.items[i].input_schema_json = new_schema;
                return;
            }
            i += 1;
        }

        // 2. Check for cross-server collision on `original_name` or exposed `name`
        let has_collision = false;
        i = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].original_name, tool_name) ||
                std.mem.eql(u8, _.tools.items[i].name, tool_name))
            {
                has_collision = true;
                break;
            }
            i += 1;
        }

        // 3. If collision exists, ensure all existing colliding entries are namespaced as `server__tool`
        if (has_collision) {
            i = 0;
            while (i < _.tools.items.len) {
                if (std.mem.eql(u8, _.tools.items[i].original_name, tool_name) &&
                    std.mem.eql(u8, _.tools.items[i].name, _.tools.items[i].original_name) &&
                    _.tools.items[i].server_name.len > 0)
                {
                    const renamed = buildNamespacedToolName(_.alloc, _.tools.items[i].server_name, _.tools.items[i].original_name)?;
                    freeOwnedSlice(_.alloc, _.tools.items[i].name);
                    _.tools.items[i].name = renamed;
                }
                i += 1;
            }
        }

        // 4. Construct and append new entry
        let entry = McpToolDef {};
        errdefer entry.deinit(_.alloc);

        if (has_collision && server_name.len > 0) {
            entry.name = buildNamespacedToolName(_.alloc, server_name, tool_name)?;
        } else {
            entry.name = dupeSlice(_.alloc, tool_name)?;
        }
        entry.description = dupeSlice(_.alloc, description)?;
        entry.input_schema_json = dupeSlice(_.alloc, schema_src)?;
        entry.server_name = dupeSlice(_.alloc, server_name)?;
        entry.original_name = dupeSlice(_.alloc, tool_name)?;

        _.tools.append(_.alloc, entry) catch return McpError.OutOfMemory;
    }

    /// Registers all tools from a parsed `McpToolsListResult`. Returns the number of tools processed.
    pub fn registerToolsList(*_, list: *const McpToolsListResult): usize! {
        let i: usize = 0;
        while (i < list.tools.items.len) {
            const t = &list.tools.items[i];
            _.addTool(t.server_name, t.original_name, t.description, t.input_schema_json)?;
            i += 1;
        }
        return list.tools.items.len;
    }

    /// Convenience helper: parses a `tools/list` JSON response and registers all tools under `server_name`.
    pub fn ingestToolsListJson(*_, server_name: []const u8, json: []const u8): usize! {
        let parsed = parseToolsListResult(_.alloc, json, server_name)?;
        defer parsed.deinit();
        return _.registerToolsList(&parsed);
    }

    /// Removes all tools belonging to `server_name`. Returns the number of removed tools.
    pub fn removeServer(*_, server_name: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].server_name, server_name)) {
                _.tools.items[i].deinit(_.alloc);
                let _discard = _.tools.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Exports all cataloged tools as an OpenAI Responses API / `cap:agent` flat JSON array:
    /// `[{"type":"function","name":"...","description":"...","parameters":{...}}, ...]`
    pub fn toOpenAiFlatToolsJson(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.append(alloc, '[') catch return McpError.OutOfMemory;
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (i > 0) {
                out.append(alloc, ',') catch return McpError.OutOfMemory;
            }
            const t = &_.tools.items[i];
            out.appendSlice(alloc, "{\"type\":\"function\",\"name\":") catch return McpError.OutOfMemory;
            appendJsonString(alloc, &out, t.name)?;
            out.appendSlice(alloc, ",\"description\":") catch return McpError.OutOfMemory;
            appendJsonString(alloc, &out, t.description)?;
            out.appendSlice(alloc, ",\"parameters\":") catch return McpError.OutOfMemory;
            if (t.input_schema_json.len > 0) {
                out.appendSlice(alloc, t.input_schema_json) catch return McpError.OutOfMemory;
            } else {
                out.appendSlice(alloc, DEFAULT_EMPTY_SCHEMA) catch return McpError.OutOfMemory;
            }
            out.append(alloc, '}') catch return McpError.OutOfMemory;
            i += 1;
        }
        out.append(alloc, ']') catch return McpError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return McpError.OutOfMemory;
    }
}

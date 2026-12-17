// @cap/lsp-client — Pure-CP LSP 3.17 JSON-RPC client framing, document sync, and diagnostics engine.
// Designed for CapCode and CapClaw coding agents.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const LSP_JSONRPC_VERSION: []const u8 = "2.0";
pub const DEFAULT_MAX_FRAME_SIZE: usize = 16 * 1024 * 1024; // 16 MiB frame size limit
pub const DEFAULT_MAX_HEADER_SIZE: usize = 16 * 1024; // 16 KiB header size limit
const MAX_JSON_DEPTH: usize = 64;

pub err LspError {
    OutOfMemory,
    InvalidHeader,
    MissingContentLength,
    InvalidContentLength,
    FrameTooLarge,
    HeaderTooLarge,
    InvalidJson,
    MissingField,
    InvalidDiagnostic,
}

// ============================================================================
// 1. Low-Level ASCII & Formatting Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn trimSpacesTabs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t')) {
        start += 1;
    }
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) {
        end -= 1;
    }
    return s[start..end];
}

fn parseUsizeStrict(s: []const u8): usize! {
    if (s.len == 0) {
        return LspError.InvalidContentLength;
    }
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') {
            return LspError.InvalidContentLength;
        }
        const digit: usize = (c - '0') as usize;
        const max_div_10: usize = (std.math.maxInt(usize) - digit) / 10;
        if (acc > max_div_10) {
            return LspError.InvalidContentLength;
        }
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

fn appendUsize(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: usize): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return LspError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return LspError.OutOfMemory;
}

fn appendInt64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), value: i64): void! {
    let tmp: [32]u8 = [0; 32];
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return LspError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return LspError.OutOfMemory;
}

fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"') catch return LspError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return LspError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return LspError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return LspError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return LspError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return LspError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return LspError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return LspError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex_chars[(c >> 4) & 0x0F], hex_chars[c & 0x0F]];
            out.appendSlice(alloc, esc[0..]) catch return LspError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return LspError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return LspError.OutOfMemory;
}

// ============================================================================
// 2. Incremental LSP Base-Protocol Framing (LspFrameCodec / LspFrameScanner)
// ============================================================================

/// Encode a JSON-RPC payload with the standard LSP `Content-Length: <N>\r\n\r\n` header.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn encodeFrame(alloc: std.mem.Allocator, json_body: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.ensureTotalCapacity(alloc, 32 + json_body.len) catch return LspError.OutOfMemory;
    out.appendSlice(alloc, "Content-Length: ") catch return LspError.OutOfMemory;
    appendUsize(alloc, *out, json_body.len)?;
    out.appendSlice(alloc, "\r\n\r\n") catch return LspError.OutOfMemory;
    out.appendSlice(alloc, json_body) catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Namespace codec for LSP base-protocol framing helpers.
pub struct LspFrameCodec {
    pub static fn encode(alloc: std.mem.Allocator, json_body: []const u8): ([]u8)! {
        return encodeFrame(alloc, json_body);
    }

    pub static fn encodeWithContentType(
        alloc: std.mem.Allocator,
        json_body: []const u8,
        content_type: []const u8,
    ): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.ensureTotalCapacity(alloc, 64 + content_type.len + json_body.len) catch return LspError.OutOfMemory;
        out.appendSlice(alloc, "Content-Length: ") catch return LspError.OutOfMemory;
        appendUsize(alloc, *out, json_body.len)?;
        out.appendSlice(alloc, "\r\nContent-Type: ") catch return LspError.OutOfMemory;
        out.appendSlice(alloc, content_type) catch return LspError.OutOfMemory;
        out.appendSlice(alloc, "\r\n\r\n") catch return LspError.OutOfMemory;
        out.appendSlice(alloc, json_body) catch return LspError.OutOfMemory;

        return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
    }
}

/// Incremental LSP base-protocol frame scanner.
/// Handles arbitrary chunked TCP/stdio reads: partial headers, byte-by-byte delivery,
/// multiple frames per chunk, case-insensitive `Content-Length`, optional `Content-Type`,
/// and strict max-frame-size / max-header-size bounds.
pub struct LspFrameScanner {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8) = .empty,
    read_pos: usize = 0,
    max_frame_size: usize = DEFAULT_MAX_FRAME_SIZE,
    max_header_size: usize = DEFAULT_MAX_HEADER_SIZE,
    last_content_type: std.ArrayListUnmanaged(u8) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LspFrameScanner {
        return LspFrameScanner {
            alloc: alloc,
            max_frame_size: DEFAULT_MAX_FRAME_SIZE,
            max_header_size: DEFAULT_MAX_HEADER_SIZE,
        };
    }

    pub static fn initWithLimit(alloc: std.mem.Allocator, max_frame_size: usize): LspFrameScanner {
        return LspFrameScanner {
            alloc: alloc,
            max_frame_size: max_frame_size,
            max_header_size: DEFAULT_MAX_HEADER_SIZE,
        };
    }

    ~init() {
        if (_.active) {
            _.buf.deinit(_.alloc);
            _.last_content_type.deinit(_.alloc);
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

    pub fn lastContentType(): []const u8 {
        return _.last_content_type.items;
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.last_content_type.clearRetainingCapacity();
        _.read_pos = 0;
    }

    fn compactIfNeeded(*_) {
        if (_.read_pos == 0) {
            return;
        }
        if (_.read_pos >= _.buf.items.len) {
            _.buf.clearRetainingCapacity();
            _.read_pos = 0;
            return;
        }
        if (_.read_pos >= 4096) {
            const rem = _.buf.items.len - _.read_pos;
            std.mem.copyForwards(u8, _.buf.items[0..rem], _.buf.items[_.read_pos.._.buf.items.len]);
            _.buf.items.len = rem;
            _.read_pos = 0;
        }
    }

    /// Feed an arbitrary byte chunk from stdio or a socket into the scanner buffer.
    pub fn feed(*_, chunk: []const u8): void! {
        if (chunk.len == 0) {
            return;
        }
        _.compactIfNeeded();
        _.buf.appendSlice(_.alloc, chunk) catch return LspError.OutOfMemory;
    }

    /// Attempt to extract the next complete JSON payload frame from the buffered stream.
    /// Returns `null` if more bytes are needed.
    /// Caller owns the returned `[]u8` slice and must free it with `out_alloc.free(...)`.
    pub fn nextFrame(*_, out_alloc: std.mem.Allocator): ([]u8)?! {
        const available = _.buf.items[_.read_pos..];
        if (available.len == 0) {
            return null;
        }

        // Locate the `\r\n\r\n` header terminator
        let header_end_opt: usize? = null;
        if (available.len >= 4) {
            let i: usize = 0;
            const limit = available.len - 3;
            while (i < limit) {
                if (available[i] == '\r' && available[i + 1] == '\n' && available[i + 2] == '\r' && available[i + 3] == '\n') {
                    header_end_opt = i;
                    break;
                }
                i += 1;
            }
        }

        if (header_end_opt == null) {
            if (available.len > _.max_header_size) {
                return LspError.HeaderTooLarge;
            }
            return null;
        }

        const header_end = header_end_opt ?? return null;
        if (header_end > _.max_header_size) {
            return LspError.HeaderTooLarge;
        }

        const header_block = available[0..header_end];
        let content_length_opt: usize? = null;
        let content_type_slice: []const u8 = "";

        // Parse each header line separated by `\r\n`
        let pos: usize = 0;
        while (pos <= header_block.len) {
            let line_end = header_block.len;
            let k = pos;
            while (k + 1 < header_block.len) {
                if (header_block[k] == '\r' && header_block[k + 1] == '\n') {
                    line_end = k;
                    break;
                }
                k += 1;
            }
            const line = header_block[pos..line_end];
            if (line.len > 0) {
                // Find ':'
                let colon_idx: usize? = null;
                let c_i: usize = 0;
                while (c_i < line.len) {
                    if (line[c_i] == ':') {
                        colon_idx = c_i;
                        break;
                    }
                    c_i += 1;
                }
                const colon = colon_idx ?? return LspError.InvalidHeader;
                const name = trimSpacesTabs(line[0..colon]);
                const val = trimSpacesTabs(line[colon + 1 ..]);
                if (name.len == 0) {
                    return LspError.InvalidHeader;
                }
                if (eqlIgnoreCase(name, "Content-Length")) {
                    const parsed_len = parseUsizeStrict(val)?;
                    content_length_opt = parsed_len;
                } else if (eqlIgnoreCase(name, "Content-Type")) {
                    content_type_slice = val;
                }
            }
            if (line_end >= header_block.len) {
                break;
            }
            pos = line_end + 2;
        }

        const content_length = content_length_opt ?? return LspError.MissingContentLength;
        if (content_length > _.max_frame_size) {
            return LspError.FrameTooLarge;
        }

        const body_start = header_end + 4;
        if (available.len - body_start < content_length) {
            return null;
        }

        const body_slice = available[body_start .. body_start + content_length];
        const owned = out_alloc.dupe(u8, body_slice) catch return LspError.OutOfMemory;

        // Record optional Content-Type
        _.last_content_type.clearRetainingCapacity();
        if (content_type_slice.len > 0) {
            _.last_content_type.appendSlice(_.alloc, content_type_slice) catch {
                out_alloc.free(owned);
                return LspError.OutOfMemory;
            };
        }

        _.read_pos += body_start + content_length;
        _.compactIfNeeded();

        return owned;
    }
}

// ============================================================================
// 3. LSP 3.17 Request & Notification Builders
// ============================================================================

/// Build an LSP 3.17 `initialize` JSON-RPC request.
pub fn buildInitializeRequest(
    alloc: std.mem.Allocator,
    id: i64,
    process_id: i64?,
    root_uri: ([]const u8)?,
    client_name: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return LspError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"method\":\"initialize\",\"params\":{\"processId\":") catch return LspError.OutOfMemory;
    if (process_id != null) {
        const pid = process_id ?? 0;
        appendInt64(alloc, *out, pid)?;
    } else {
        out.appendSlice(alloc, "null") catch return LspError.OutOfMemory;
    }
    out.appendSlice(alloc, ",\"clientInfo\":{\"name\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, client_name)?;
    out.appendSlice(alloc, ",\"version\":\"1.0.0\"},\"rootUri\":") catch return LspError.OutOfMemory;
    if (root_uri != null) {
        const uri = root_uri ?? "";
        appendJsonString(alloc, *out, uri)?;
    } else {
        out.appendSlice(alloc, "null") catch return LspError.OutOfMemory;
    }
    out.appendSlice(
        alloc,
        ",\"capabilities\":{\"textDocument\":{\"synchronization\":{\"dynamicRegistration\":false,\"didSave\":true},\"publishDiagnostics\":{\"relatedInformation\":true},\"hover\":{\"contentFormat\":[\"markdown\",\"plaintext\"]},\"definition\":{\"linkSupport\":true},\"completion\":{\"completionItem\":{\"snippetSupport\":false}}}}}}",
    ) catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `initialized` JSON-RPC notification.
pub fn buildInitializedNotification(alloc: std.mem.Allocator): ([]u8)! {
    return alloc.dupe(u8, "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}") catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `textDocument/didOpen` JSON-RPC notification.
pub fn buildDidOpenNotification(
    alloc: std.mem.Allocator,
    uri: []const u8,
    language_id: []const u8,
    version: i64,
    text: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, uri)?;
    out.appendSlice(alloc, ",\"languageId\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, language_id)?;
    out.appendSlice(alloc, ",\"version\":") catch return LspError.OutOfMemory;
    appendInt64(alloc, *out, version)?;
    out.appendSlice(alloc, ",\"text\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, text)?;
    out.appendSlice(alloc, "}}}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `textDocument/didChange` full-document sync notification.
pub fn buildDidChangeFullNotification(
    alloc: std.mem.Allocator,
    uri: []const u8,
    version: i64,
    text: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didChange\",\"params\":{\"textDocument\":{\"uri\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, uri)?;
    out.appendSlice(alloc, ",\"version\":") catch return LspError.OutOfMemory;
    appendInt64(alloc, *out, version)?;
    out.appendSlice(alloc, "},\"contentChanges\":[{\"text\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, text)?;
    out.appendSlice(alloc, "}]}}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `textDocument/didSave` notification (with optional full `text`).
pub fn buildDidSaveNotification(
    alloc: std.mem.Allocator,
    uri: []const u8,
    text: ([]const u8)?,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didSave\",\"params\":{\"textDocument\":{\"uri\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, uri)?;
    out.appendSlice(alloc, "}") catch return LspError.OutOfMemory;
    if (text != null) {
        const body = text ?? "";
        out.appendSlice(alloc, ",\"text\":") catch return LspError.OutOfMemory;
        appendJsonString(alloc, *out, body)?;
    }
    out.appendSlice(alloc, "}}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `textDocument/didClose` notification.
pub fn buildDidCloseNotification(
    alloc: std.mem.Allocator,
    uri: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didClose\",\"params\":{\"textDocument\":{\"uri\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, uri)?;
    out.appendSlice(alloc, "}}}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 textDocument position request (e.g. `textDocument/definition`,
/// `textDocument/hover`, `textDocument/references`, `textDocument/completion`).
pub fn buildPositionRequest(
    alloc: std.mem.Allocator,
    id: i64,
    method: []const u8,
    uri: []const u8,
    line: u32,
    character: u32,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return LspError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"method\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, method)?;
    out.appendSlice(alloc, ",\"params\":{\"textDocument\":{\"uri\":") catch return LspError.OutOfMemory;
    appendJsonString(alloc, *out, uri)?;
    out.appendSlice(alloc, "},\"position\":{\"line\":") catch return LspError.OutOfMemory;
    appendUsize(alloc, *out, line as usize)?;
    out.appendSlice(alloc, ",\"character\":") catch return LspError.OutOfMemory;
    appendUsize(alloc, *out, character as usize)?;
    out.appendSlice(alloc, "}}}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `shutdown` request.
pub fn buildShutdownRequest(alloc: std.mem.Allocator, id: i64): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return LspError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"method\":\"shutdown\",\"params\":null}") catch return LspError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
}

/// Build an LSP 3.17 `exit` notification.
pub fn buildExitNotification(alloc: std.mem.Allocator): ([]u8)! {
    return alloc.dupe(u8, "{\"jsonrpc\":\"2.0\",\"method\":\"exit\",\"params\":null}") catch return LspError.OutOfMemory;
}

// ============================================================================
// 4. Internal Strict RFC 8259 JSON Cursor (Zero External Deps)
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn hexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u32): void! {
    if (cp <= 0x7F) {
        out.append(alloc, cp as u8) catch return LspError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.append(alloc, (0xC0 | ((cp >> 6) & 0x1F)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | (cp & 0x3F)) as u8) catch return LspError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.append(alloc, (0xE0 | ((cp >> 12) & 0x0F)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | ((cp >> 6) & 0x3F)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | (cp & 0x3F)) as u8) catch return LspError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.append(alloc, (0xF0 | ((cp >> 18) & 0x07)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | ((cp >> 12) & 0x3F)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | ((cp >> 6) & 0x3F)) as u8) catch return LspError.OutOfMemory;
        out.append(alloc, (0x80 | (cp & 0x3F)) as u8) catch return LspError.OutOfMemory;
    }
}

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos < _.src.len) {
            return _.src[_.pos];
        }
        return null;
    }

    fn expectChar(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return LspError.InvalidJson;
        }
        _.pos += 1;
    }

    fn parseRawStringSlice(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return LspError.InvalidJson;
        }
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                const slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return LspError.InvalidJson;
                }
                const esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) {
                        return LspError.InvalidJson;
                    }
                    let h: usize = 1;
                    while (h <= 4) {
                        if (hexVal(_.src[_.pos + h]) == null) {
                            return LspError.InvalidJson;
                        }
                        h += 1;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return LspError.InvalidJson;
                }
            } else if (c < 0x20) {
                return LspError.InvalidJson;
            } else {
                _.pos += 1;
            }
        }
        return LspError.InvalidJson;
    }

    fn parseOwnedString(*_, alloc: std.mem.Allocator): ([]u8)! {
        const raw = _.parseRawStringSlice()?;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        out.ensureTotalCapacity(alloc, raw.len) catch return LspError.OutOfMemory;

        let i: usize = 0;
        while (i < raw.len) {
            const c = raw[i];
            if (c == '\\') {
                i += 1;
                const esc = raw[i];
                if (esc == '"') {
                    out.append(alloc, '"') catch return LspError.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(alloc, '\\') catch return LspError.OutOfMemory;
                } else if (esc == '/') {
                    out.append(alloc, '/') catch return LspError.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(alloc, 0x08) catch return LspError.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(alloc, 0x0C) catch return LspError.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(alloc, '\n') catch return LspError.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(alloc, '\r') catch return LspError.OutOfMemory;
                } else if (esc == 't') {
                    out.append(alloc, '\t') catch return LspError.OutOfMemory;
                } else if (esc == 'u') {
                    const h0 = hexVal(raw[i + 1]) ?? return LspError.InvalidJson;
                    const h1 = hexVal(raw[i + 2]) ?? return LspError.InvalidJson;
                    const h2 = hexVal(raw[i + 3]) ?? return LspError.InvalidJson;
                    const h3 = hexVal(raw[i + 4]) ?? return LspError.InvalidJson;
                    const cp: u32 = ((h0 as u32) << 12) | ((h1 as u32) << 8) | ((h2 as u32) << 4) | (h3 as u32);
                    appendUtf8Codepoint(alloc, *out, cp)?;
                    i += 4;
                }
                i += 1;
            } else {
                out.append(alloc, c) catch return LspError.OutOfMemory;
                i += 1;
            }
        }
        return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
    }

    fn parseInt64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return LspError.InvalidJson;
        }
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return LspError.InvalidJson;
        }
        let acc: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            const digit: u64 = (_.src[_.pos] - '0') as u64;
            if (acc > 922337203685477580) {
                return LspError.InvalidJson;
            }
            acc = acc * 10 + digit;
            _.pos += 1;
        }
        if (neg) {
            return -(acc as i64);
        }
        return acc as i64;
    }

    fn parseU32(*_): u32! {
        const v = _.parseInt64()?;
        if (v < 0 || v > 4294967295) {
            return LspError.InvalidJson;
        }
        return v as u32;
    }

    fn skipNumber(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return LspError.InvalidJson;
        }
        if (_.src[_.pos] == '-') {
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return LspError.InvalidJson;
        }
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return LspError.InvalidJson;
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
                return LspError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth > MAX_JSON_DEPTH) {
            return LspError.InvalidJson;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return LspError.InvalidJson;
        }
        const c = _.src[_.pos];
        if (c == '"') {
            let _s = _.parseRawStringSlice()?;
            return;
        }
        if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                let _k = _.parseRawStringSlice()?;
                _.expectChar(':')?;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return LspError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                return LspError.InvalidJson;
            }
        }
        if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return LspError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                return LspError.InvalidJson;
            }
        }
        if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return;
            }
            return LspError.InvalidJson;
        }
        if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return;
            }
            return LspError.InvalidJson;
        }
        if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return LspError.InvalidJson;
        }
        _.skipNumber()?;
    }

    fn captureRawValue(*_, depth: usize): ([]const u8)! {
        _.skipWs();
        const start = _.pos;
        _.skipValue(depth)?;
        return _.src[start.._.pos];
    }
}

// ============================================================================
// 5. Diagnostics Store & LLM-Compact Formatter (LspDiagnosticStore)
// ============================================================================

/// LSP 3.17 DiagnosticSeverity values.
pub enum LspSeverity: u8 {
    Error = 1,
    Warning = 2,
    Information = 3,
    Hint = 4,
}

pub fn severityLabel(sev: LspSeverity): []const u8 {
    return switch (sev) {
        LspSeverity.Error => "ERROR",
        LspSeverity.Warning => "WARN",
        LspSeverity.Information => "INFO",
        LspSeverity.Hint => "HINT",
    };
}

pub fn severityFromInt(v: i64): LspSeverity {
    if (v == 1) return LspSeverity.Error;
    if (v == 2) return LspSeverity.Warning;
    if (v == 3) return LspSeverity.Information;
    if (v == 4) return LspSeverity.Hint;
    return LspSeverity.Error;
}

/// Owned diagnostic record stored in `LspDiagnosticStore`.
/// `line` and `character` are 0-based per LSP 3.17 specification.
pub struct LspDiagnostic {
    line: u32 = 0,
    character: u32 = 0,
    end_line: u32 = 0,
    end_character: u32 = 0,
    severity: LspSeverity = LspSeverity.Error,
    code: []const u8 = "",
    source: []const u8 = "",
    message: []const u8 = "",
}

fn freeDiagnosticStrings(alloc: std.mem.Allocator, diag: *LspDiagnostic) {
    if (diag.code.len > 0) {
        alloc.free(diag.code);
        diag.code = "";
    }
    if (diag.source.len > 0) {
        alloc.free(diag.source);
        diag.source = "";
    }
    if (diag.message.len > 0) {
        alloc.free(diag.message);
        diag.message = "";
    }
}

struct UriDiagnosticsEntry {
    uri: []const u8 = "",
    diagnostics: std.ArrayListUnmanaged(LspDiagnostic) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.diagnostics.items.len) {
            freeDiagnosticStrings(alloc, *_.diagnostics.items[i]);
            i += 1;
        }
        _.diagnostics.deinit(alloc);
        if (_.uri.len > 0) {
            alloc.free(_.uri);
            _.uri = "";
        }
    }
}

fn parsePositionObject(cur: *JsonCursor, out_line: *u32, out_char: *u32): void! {
    cur.expectChar('{')?;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return;
    }
    while (true) {
        const key = cur.parseRawStringSlice()?;
        cur.expectChar(':')?;
        if (std.mem.eql(u8, key, "line")) {
            out_line.* = cur.parseU32()?;
        } else if (std.mem.eql(u8, key, "character")) {
            out_char.* = cur.parseU32()?;
        } else {
            cur.skipValue(1)?;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return LspError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            return;
        }
        return LspError.InvalidJson;
    }
}

fn parseRangeObject(
    cur: *JsonCursor,
    out_line: *u32,
    out_char: *u32,
    out_end_line: *u32,
    out_end_char: *u32,
): void! {
    cur.expectChar('{')?;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return;
    }
    while (true) {
        const key = cur.parseRawStringSlice()?;
        cur.expectChar(':')?;
        if (std.mem.eql(u8, key, "start")) {
            parsePositionObject(cur, out_line, out_char)?;
        } else if (std.mem.eql(u8, key, "end")) {
            parsePositionObject(cur, out_end_line, out_end_char)?;
        } else {
            cur.skipValue(1)?;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return LspError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            return;
        }
        return LspError.InvalidJson;
    }
}

fn parseDiagnosticObject(alloc: std.mem.Allocator, cur: *JsonCursor): LspDiagnostic! {
    let diag = LspDiagnostic {};
    errdefer freeDiagnosticStrings(alloc, *diag);

    cur.expectChar('{')?;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        cur.pos += 1;
        return LspError.InvalidDiagnostic;
    }

    let has_message = false;
    while (true) {
        const key = cur.parseRawStringSlice()?;
        cur.expectChar(':')?;
        cur.skipWs();
        if (std.mem.eql(u8, key, "range")) {
            parseRangeObject(cur, *diag.line, *diag.character, *diag.end_line, *diag.end_character)?;
        } else if (std.mem.eql(u8, key, "severity")) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == 'n') {
                cur.skipValue(1)?;
            } else {
                const sev_int = cur.parseInt64()?;
                diag.severity = severityFromInt(sev_int);
            }
        } else if (std.mem.eql(u8, key, "code")) {
            if (diag.code.len > 0) {
                alloc.free(diag.code);
                diag.code = "";
            }
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                diag.code = cur.parseOwnedString(alloc)?;
            } else if (cur.pos < cur.src.len && cur.src[cur.pos] == 'n') {
                cur.skipValue(1)?;
            } else {
                const code_num = cur.parseInt64()?;
                let tmp: [32]u8 = [0; 32];
                const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{code_num}) catch return LspError.OutOfMemory;
                diag.code = alloc.dupe(u8, rendered) catch return LspError.OutOfMemory;
            }
        } else if (std.mem.eql(u8, key, "source")) {
            if (diag.source.len > 0) {
                alloc.free(diag.source);
                diag.source = "";
            }
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                diag.source = cur.parseOwnedString(alloc)?;
            } else {
                cur.skipValue(1)?;
            }
        } else if (std.mem.eql(u8, key, "message")) {
            if (diag.message.len > 0) {
                alloc.free(diag.message);
                diag.message = "";
            }
            diag.message = cur.parseOwnedString(alloc)?;
            has_message = true;
        } else {
            cur.skipValue(1)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return LspError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return LspError.InvalidJson;
    }

    if (!has_message) {
        return LspError.InvalidDiagnostic;
    }
    return diag;
}

fn stripFileUriPrefix(uri: []const u8): []const u8 {
    if (std.mem.startsWith(u8, uri, "file://")) {
        return uri[7..];
    }
    return uri;
}

fn matchesUriFilter(uri: []const u8, filter: []const u8): bool {
    if (filter.len == 0) {
        return true;
    }
    if (std.mem.eql(u8, uri, filter)) {
        return true;
    }
    const stripped_uri = stripFileUriPrefix(uri);
    const stripped_filter = stripFileUriPrefix(filter);
    if (std.mem.eql(u8, stripped_uri, stripped_filter)) {
        return true;
    }
    if (std.mem.endsWith(u8, stripped_uri, stripped_filter)) {
        return true;
    }
    return false;
}

fn appendSingleLineMessage(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), msg: []const u8): void! {
    let i: usize = 0;
    let prev_space = false;
    while (i < msg.len) {
        const c = msg[i];
        if (c == '\r' || c == '\n' || c == '\t') {
            if (!prev_space) {
                out.append(alloc, ' ') catch return LspError.OutOfMemory;
                prev_space = true;
            }
        } else {
            out.append(alloc, c) catch return LspError.OutOfMemory;
            prev_space = (c == ' ');
        }
        i += 1;
    }
}

/// Per-URI LSP diagnostics store with deterministic `~init()` / `deinit()` RAII
/// and token-budgeted LLM repair-loop formatter.
pub struct LspDiagnosticStore {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(UriDiagnosticsEntry) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LspDiagnosticStore {
        return LspDiagnosticStore {
            alloc: alloc,
        };
    }

    ~init() {
        if (_.active) {
            _.clearAll();
            _.entries.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn clearAll(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn clearUri(*_, uri: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].uri, uri)) {
                _.entries.items[i].deinit(_.alloc);
                let _removed = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn uriCount(): usize {
        return _.entries.items.len;
    }

    pub fn totalCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            total += _.entries.items[i].diagnostics.items.len;
            i += 1;
        }
        return total;
    }

    pub fn errorCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const list = _.entries.items[i].diagnostics.items;
            let j: usize = 0;
            while (j < list.len) {
                if (list[j].severity == LspSeverity.Error) {
                    count += 1;
                }
                j += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn warningCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const list = _.entries.items[i].diagnostics.items;
            let j: usize = 0;
            while (j < list.len) {
                if (list[j].severity == LspSeverity.Warning) {
                    count += 1;
                }
                j += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn getDiagnostics(uri: []const u8): []const LspDiagnostic {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].uri, uri)) {
                return _.entries.items[i].diagnostics.items;
            }
            i += 1;
        }
        const empty: [0]LspDiagnostic = [];
        return empty[0..];
    }

    /// Parse a `textDocument/publishDiagnostics` JSON-RPC notification and atomically
    /// replace the stored diagnostics for that URI (freeing all stale entries with zero leak).
    /// Returns the number of diagnostics ingested for the URI.
    pub fn ingestPublishDiagnostics(*_, alloc: std.mem.Allocator, json_msg: []const u8): usize! {
        // Use the store's allocator for persistent owned entries so `deinit()` is always allocator-consistent.
        * = alloc;
        const store_alloc = _.alloc;

        let cur = JsonCursor { src: json_msg, pos: 0 };
        cur.expectChar('{')?;
        cur.skipWs();

        let method_ok = false;
        let params_raw_opt: ([]const u8)? = null;

        if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
            return LspError.MissingField;
        }

        while (true) {
            const key = cur.parseRawStringSlice()?;
            cur.expectChar(':')?;
            if (std.mem.eql(u8, key, "method")) {
                const m = cur.parseRawStringSlice()?;
                if (std.mem.eql(u8, m, "textDocument/publishDiagnostics")) {
                    method_ok = true;
                }
            } else if (std.mem.eql(u8, key, "params")) {
                params_raw_opt = cur.captureRawValue(0)?;
            } else {
                cur.skipValue(0)?;
            }
            cur.skipWs();
            if (cur.pos >= cur.src.len) {
                return LspError.InvalidJson;
            }
            if (cur.src[cur.pos] == ',') {
                cur.pos += 1;
                continue;
            }
            if (cur.src[cur.pos] == '}') {
                cur.pos += 1;
                break;
            }
            return LspError.InvalidJson;
        }

        if (!method_ok) {
            return LspError.InvalidDiagnostic;
        }
        const params_raw = params_raw_opt ?? return LspError.MissingField;

        let pcur = JsonCursor { src: params_raw, pos: 0 };
        pcur.expectChar('{')?;
        pcur.skipWs();

        let uri_owned: []const u8 = "";
        let has_uri = false;
        let new_diags: std.ArrayListUnmanaged(LspDiagnostic) = .empty;
        let has_diags = false;

        errdefer {
            let k: usize = 0;
            while (k < new_diags.items.len) {
                freeDiagnosticStrings(store_alloc, *new_diags.items[k]);
                k += 1;
            }
            new_diags.deinit(store_alloc);
            if (uri_owned.len > 0) {
                store_alloc.free(uri_owned);
            }
        }

        if (pcur.pos < pcur.src.len && pcur.src[pcur.pos] == '}') {
            return LspError.MissingField;
        }

        while (true) {
            const pkey = pcur.parseRawStringSlice()?;
            pcur.expectChar(':')?;
            if (std.mem.eql(u8, pkey, "uri")) {
                if (uri_owned.len > 0) {
                    store_alloc.free(uri_owned);
                    uri_owned = "";
                }
                uri_owned = pcur.parseOwnedString(store_alloc)?;
                has_uri = true;
            } else if (std.mem.eql(u8, pkey, "diagnostics")) {
                pcur.expectChar('[')?;
                pcur.skipWs();
                has_diags = true;
                if (pcur.pos < pcur.src.len && pcur.src[pcur.pos] == ']') {
                    pcur.pos += 1;
                } else {
                    while (true) {
                        const diag = parseDiagnosticObject(store_alloc, *pcur)?;
                        new_diags.append(store_alloc, diag) catch {
                            let d_mut = diag;
                            freeDiagnosticStrings(store_alloc, *d_mut);
                            return LspError.OutOfMemory;
                        };
                        pcur.skipWs();
                        if (pcur.pos >= pcur.src.len) {
                            return LspError.InvalidJson;
                        }
                        if (pcur.src[pcur.pos] == ',') {
                            pcur.pos += 1;
                            continue;
                        }
                        if (pcur.src[pcur.pos] == ']') {
                            pcur.pos += 1;
                            break;
                        }
                        return LspError.InvalidJson;
                    }
                }
            } else {
                pcur.skipValue(0)?;
            }

            pcur.skipWs();
            if (pcur.pos >= pcur.src.len) {
                return LspError.InvalidJson;
            }
            if (pcur.src[pcur.pos] == ',') {
                pcur.pos += 1;
                continue;
            }
            if (pcur.src[pcur.pos] == '}') {
                pcur.pos += 1;
                break;
            }
            return LspError.InvalidJson;
        }

        if (!has_uri || !has_diags) {
            return LspError.MissingField;
        }

        const ingested_count = new_diags.items.len;

        // Replace existing entry for `uri_owned` (or remove if empty)
        let idx: usize = 0;
        let found_idx: usize? = null;
        while (idx < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[idx].uri, uri_owned)) {
                found_idx = idx;
                break;
            }
            idx += 1;
        }

        if (ingested_count == 0) {
            if (found_idx != null) {
                const fi = found_idx ?? 0;
                _.entries.items[fi].deinit(store_alloc);
                let _r = _.entries.orderedRemove(fi);
            }
            new_diags.deinit(store_alloc);
            if (uri_owned.len > 0) {
                store_alloc.free(uri_owned);
            }
            return 0;
        }

        if (found_idx != null) {
            const fi = found_idx ?? 0;
            _.entries.items[fi].deinit(store_alloc);
            _.entries.items[fi] = UriDiagnosticsEntry {
                uri: uri_owned,
                diagnostics: new_diags,
            };
        } else {
            _.entries.append(store_alloc, UriDiagnosticsEntry {
                uri: uri_owned,
                diagnostics: new_diags,
            }) catch return LspError.OutOfMemory;
        }

        return ingested_count;
    }

    /// Format stored diagnostics into a compact, severity-prioritized, strictly
    /// `max_chars`-bounded string ready for an LLM repair loop:
    ///   `src/foo.cp:42:10 [ERROR] (cpc E0105) unexpected token`
    /// Caller owns the returned `[]u8` slice and must free it with `alloc.free(...)`.
    pub fn formatDiagnosticsForLlm(
        alloc: std.mem.Allocator,
        uri_filter: ([]const u8)?,
        max_items: usize,
        max_chars: usize,
    ): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (max_items == 0 || max_chars == 0) {
            return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
        }

        const filter_str: []const u8 = uri_filter ?? "";
        const severities: [4]LspSeverity = [
            LspSeverity.Error,
            LspSeverity.Warning,
            LspSeverity.Information,
            LspSeverity.Hint,
        ];

        let line_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer line_buf.deinit(alloc);

        let emitted: usize = 0;
        let truncated = false;

        let s_idx: usize = 0;
        while (s_idx < severities.len && !truncated) {
            const target_sev = severities[s_idx];
            let e_idx: usize = 0;
            while (e_idx < _.entries.items.len && !truncated) {
                const entry = _.entries.items[e_idx];
                if (matchesUriFilter(entry.uri, filter_str)) {
                    const display_path = stripFileUriPrefix(entry.uri);
                    let d_idx: usize = 0;
                    while (d_idx < entry.diagnostics.items.len && !truncated) {
                        const diag = entry.diagnostics.items[d_idx];
                        if (diag.severity == target_sev) {
                            if (emitted >= max_items) {
                                truncated = true;
                                break;
                            }

                            line_buf.clearRetainingCapacity();
                            if (out.items.len > 0) {
                                line_buf.append(alloc, '\n') catch return LspError.OutOfMemory;
                            }
                            line_buf.appendSlice(alloc, display_path) catch return LspError.OutOfMemory;
                            line_buf.append(alloc, ':') catch return LspError.OutOfMemory;
                            appendUsize(alloc, *line_buf, (diag.line as usize) + 1)?;
                            line_buf.append(alloc, ':') catch return LspError.OutOfMemory;
                            appendUsize(alloc, *line_buf, (diag.character as usize) + 1)?;
                            line_buf.appendSlice(alloc, " [") catch return LspError.OutOfMemory;
                            line_buf.appendSlice(alloc, severityLabel(diag.severity)) catch return LspError.OutOfMemory;
                            line_buf.append(alloc, ']') catch return LspError.OutOfMemory;
                            if (diag.source.len > 0 || diag.code.len > 0) {
                                line_buf.appendSlice(alloc, " (") catch return LspError.OutOfMemory;
                                if (diag.source.len > 0) {
                                    line_buf.appendSlice(alloc, diag.source) catch return LspError.OutOfMemory;
                                }
                                if (diag.source.len > 0 && diag.code.len > 0) {
                                    line_buf.append(alloc, ' ') catch return LspError.OutOfMemory;
                                }
                                if (diag.code.len > 0) {
                                    line_buf.appendSlice(alloc, diag.code) catch return LspError.OutOfMemory;
                                }
                                line_buf.append(alloc, ')') catch return LspError.OutOfMemory;
                            }
                            line_buf.append(alloc, ' ') catch return LspError.OutOfMemory;
                            appendSingleLineMessage(alloc, *line_buf, diag.message)?;

                            if (out.items.len + line_buf.items.len <= max_chars) {
                                out.appendSlice(alloc, line_buf.items) catch return LspError.OutOfMemory;
                                emitted += 1;
                            } else {
                                // Truncate cleanly within `max_chars`
                                const remaining = max_chars - out.items.len;
                                if (remaining >= 4 && line_buf.items.len > 0) {
                                    const take = remaining - 3;
                                    out.appendSlice(alloc, line_buf.items[0..take]) catch return LspError.OutOfMemory;
                                    out.appendSlice(alloc, "...") catch return LspError.OutOfMemory;
                                } else if (out.items.len >= 3 && max_chars >= 3) {
                                    // Replace trailing bytes with "..." only if we didn't fit anything new
                                    // Keep exact length <= max_chars
                                    if (remaining > 0) {
                                        out.appendSlice(alloc, line_buf.items[0..remaining]) catch return LspError.OutOfMemory;
                                    }
                                } else if (remaining > 0) {
                                    out.appendSlice(alloc, line_buf.items[0..remaining]) catch return LspError.OutOfMemory;
                                }
                                truncated = true;
                                break;
                            }
                        }
                        d_idx += 1;
                    }
                }
                e_idx += 1;
            }
            s_idx += 1;
        }

        return out.toOwnedSlice(alloc) catch return LspError.OutOfMemory;
    }
}

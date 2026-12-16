// Source: @agentclientprotocol/sdk@2.1.0 (Apache-2.0)
// @cap/acp — Pure-CP Agent Client Protocol (ACP) JSON-RPC 2.0 wire codec and session lifecycle bridge.
// Zero anyopaque, zero C/FFI deps.

const std = @import("std");

pub const ACP_JSONRPC_VERSION: []const u8 = "2.0";
pub const ACP_DEFAULT_PROTOCOL_VERSION: u32 = 1;

// Standard JSON-RPC 2.0 & ACP error codes
pub const ACP_ERR_PARSE: i32 = -32700;
pub const ACP_ERR_INVALID_REQUEST: i32 = -32600;
pub const ACP_ERR_METHOD_NOT_FOUND: i32 = -32601;
pub const ACP_ERR_INVALID_PARAMS: i32 = -32602;
pub const ACP_ERR_INTERNAL: i32 = -32603;
pub const ACP_ERR_SESSION_NOT_FOUND: i32 = -32001;
pub const ACP_ERR_PERMISSION_DENIED: i32 = -32002;

const MAX_ACP_SESSIONS: usize = 64;
const MAX_SESSION_ID_LEN: usize = 48;
const MAX_SESSION_CWD_LEN: usize = 256;

pub err AcpError {
    InvalidJson,
    InvalidJsonRpcVersion,
    UnknownMethod,
    SessionNotFound,
    PermissionDenied,
    OutOfMemory,
}

pub enum AcpMethod {
    Initialize,
    SessionNew,
    SessionLoad,
    SessionPrompt,
    SessionCancel,
    SessionUpdate,
    FsReadTextFile,
    FsWriteTextFile,
    TerminalCreate,
    RequestPermission,
    Unknown,
}

pub enum AcpMessageKind {
    Request,
    Response,
    Notification,
    ErrorResponse,
}

/// Zero-copy decoded ACP JSON-RPC 2.0 frame.
/// String slices (`method_raw`, `params_json`, `result_json`, `error_message`) borrow from the input JSON buffer.
pub struct AcpFrame {
    kind: AcpMessageKind = AcpMessageKind.Notification,
    id: i64 = 0,
    has_id: bool = false,
    method: AcpMethod = AcpMethod.Unknown,
    method_raw: []const u8 = "",
    params_json: []const u8 = "",
    result_json: []const u8 = "",
    error_code: i32 = 0,
    error_message: []const u8 = "",
}

// ============================================================================
// Method Name Mapping
// ============================================================================

pub fn acpMethodFromString(name: []const u8): AcpMethod {
    if (std.mem.eql(u8, name, "initialize")) {
        return AcpMethod.Initialize;
    }
    if (std.mem.eql(u8, name, "session/new")) {
        return AcpMethod.SessionNew;
    }
    if (std.mem.eql(u8, name, "session/load")) {
        return AcpMethod.SessionLoad;
    }
    if (std.mem.eql(u8, name, "session/prompt")) {
        return AcpMethod.SessionPrompt;
    }
    if (std.mem.eql(u8, name, "session/cancel")) {
        return AcpMethod.SessionCancel;
    }
    if (std.mem.eql(u8, name, "session/update")) {
        return AcpMethod.SessionUpdate;
    }
    if (std.mem.eql(u8, name, "fs/read_text_file")) {
        return AcpMethod.FsReadTextFile;
    }
    if (std.mem.eql(u8, name, "fs/write_text_file")) {
        return AcpMethod.FsWriteTextFile;
    }
    if (std.mem.eql(u8, name, "terminal/create")) {
        return AcpMethod.TerminalCreate;
    }
    if (std.mem.eql(u8, name, "session/request_permission") || std.mem.eql(u8, name, "requestPermission")) {
        return AcpMethod.RequestPermission;
    }
    return AcpMethod.Unknown;
}

pub fn acpMethodToString(method: AcpMethod): []const u8 {
    return switch (method) {
        AcpMethod.Initialize => "initialize",
        AcpMethod.SessionNew => "session/new",
        AcpMethod.SessionLoad => "session/load",
        AcpMethod.SessionPrompt => "session/prompt",
        AcpMethod.SessionCancel => "session/cancel",
        AcpMethod.SessionUpdate => "session/update",
        AcpMethod.FsReadTextFile => "fs/read_text_file",
        AcpMethod.FsWriteTextFile => "fs/write_text_file",
        AcpMethod.TerminalCreate => "terminal/create",
        AcpMethod.RequestPermission => "session/request_permission",
        AcpMethod.Unknown => "unknown",
    };
}

// ============================================================================
// Lightweight Strict Zero-Copy RFC 8259 JSON Cursor
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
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

    fn parseStringSlice(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return AcpError.InvalidJson;
        }
        _.pos += 1;
        let start = _.pos;
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c == '"') {
                let slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return AcpError.InvalidJson;
                }
                let esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) {
                        return AcpError.InvalidJson;
                    }
                    let h: usize = 1;
                    while (h <= 4) {
                        if (!isHexDigit(_.src[_.pos + h])) {
                            return AcpError.InvalidJson;
                        }
                        h += 1;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return AcpError.InvalidJson;
                }
            } else if (c < 0x20) {
                return AcpError.InvalidJson;
            } else {
                _.pos += 1;
            }
        }
        return AcpError.InvalidJson;
    }

    fn parseInt64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AcpError.InvalidJson;
        }
        let neg = false;
        if (_.src[_.pos] == '-') {
            neg = true;
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return AcpError.InvalidJson;
        }
        let acc: u64 = 0;
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            let digit: u64 = (_.src[_.pos] - '0') as u64;
            if (acc > 922337203685477580) {
                return AcpError.InvalidJson;
            }
            acc = acc * 10 + digit;
            _.pos += 1;
        }
        if (neg) {
            return -(acc as i64);
        }
        return acc as i64;
    }

    fn skipNumber(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AcpError.InvalidJson;
        }
        if (_.src[_.pos] == '-') {
            _.pos += 1;
        }
        if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
            return AcpError.InvalidJson;
        }
        while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return AcpError.InvalidJson;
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
                return AcpError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
    }

    /// Capture any valid JSON value as a raw zero-copy slice and advance cursor past it.
    fn captureRawValue(*_, depth: usize): ([]const u8)! {
        if (depth > 32) {
            return AcpError.InvalidJson;
        }
        _.skipWs();
        if (_.pos >= _.src.len) {
            return AcpError.InvalidJson;
        }
        let start = _.pos;
        let c = _.src[_.pos];
        if (c == '"') {
            let _s = _.parseStringSlice()?;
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
                let _k = _.parseStringSlice()?;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                    return AcpError.InvalidJson;
                }
                _.pos += 1;
                let _v = _.captureRawValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return AcpError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return _.src[start.._.pos];
                }
                return AcpError.InvalidJson;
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
                let _v = _.captureRawValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return AcpError.InvalidJson;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    continue;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return _.src[start.._.pos];
                }
                return AcpError.InvalidJson;
            }
        }
        if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "true")) {
                _.pos += 4;
                return _.src[start.._.pos];
            }
            return AcpError.InvalidJson;
        }
        if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 5)], "false")) {
                _.pos += 5;
                return _.src[start.._.pos];
            }
            return AcpError.InvalidJson;
        }
        if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "null")) {
                _.pos += 4;
                return _.src[start.._.pos];
            }
            return AcpError.InvalidJson;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            _.skipNumber()?;
            return _.src[start.._.pos];
        }
        return AcpError.InvalidJson;
    }
}

fn parseErrorObject(raw: []const u8, out_code: *i32, out_msg: *[]const u8): void! {
    let cur = JsonCursor { src: raw };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return AcpError.InvalidJson;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return AcpError.InvalidJson;
    }
    let has_code = false;
    while (true) {
        let key = cur.parseStringSlice()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return AcpError.InvalidJson;
        }
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "code")) {
            let code64 = cur.parseInt64()?;
            out_code.* = code64 as i32;
            has_code = true;
        } else if (std.mem.eql(u8, key, "message")) {
            out_msg.* = cur.parseStringSlice()?;
        } else {
            let _skip = cur.captureRawValue(0)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return AcpError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return AcpError.InvalidJson;
    }
    if (!has_code) {
        return AcpError.InvalidJson;
    }
}

/// Extract a top-level string field from a JSON object string (returns null if absent or not string).
fn extractJsonStringField(obj_json: []const u8, field_name: []const u8): ([]const u8)? {
    if (obj_json.len < 2) {
        return null;
    }
    let cur = JsonCursor { src: obj_json };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return null;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return null;
    }
    while (true) {
        let key = cur.parseStringSlice() catch return null;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return null;
        }
        cur.pos += 1;
        cur.skipWs();
        if (std.mem.eql(u8, key, field_name)) {
            if (cur.pos < cur.src.len && cur.src[cur.pos] == '"') {
                return cur.parseStringSlice() catch return null;
            }
            return null;
        } else {
            let _s = cur.captureRawValue(0) catch return null;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return null;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            return null;
        }
        return null;
    }
}

/// Extract a top-level integer field from a JSON object string (returns null if absent or not integer).
fn extractJsonIntField(obj_json: []const u8, field_name: []const u8): i64? {
    if (obj_json.len < 2) {
        return null;
    }
    let cur = JsonCursor { src: obj_json };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return null;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return null;
    }
    while (true) {
        let key = cur.parseStringSlice() catch return null;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return null;
        }
        cur.pos += 1;
        cur.skipWs();
        if (std.mem.eql(u8, key, field_name)) {
            return cur.parseInt64() catch return null;
        } else {
            let _s = cur.captureRawValue(0) catch return null;
        }
        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return null;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            return null;
        }
        return null;
    }
}

// ============================================================================
// ACP JSON-RPC 2.0 Wire Codec
// ============================================================================

/// Parse an ACP JSON-RPC 2.0 wire frame into a zero-copy `AcpFrame`.
/// Enforces `"jsonrpc": "2.0"` and strict RFC 8259 syntax with no trailing garbage.
pub fn parseAcpFrame(json: []const u8): AcpFrame! {
    let cur = JsonCursor { src: json };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return AcpError.InvalidJson;
    }
    cur.pos += 1;
    cur.skipWs();
    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return AcpError.InvalidJsonRpcVersion;
    }

    let frame = AcpFrame {};
    let has_jsonrpc = false;
    let valid_jsonrpc = false;
    let has_method = false;
    let has_result = false;
    let has_error = false;

    while (true) {
        let key = cur.parseStringSlice()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return AcpError.InvalidJson;
        }
        cur.pos += 1;
        cur.skipWs();

        if (std.mem.eql(u8, key, "jsonrpc")) {
            let ver = cur.parseStringSlice()?;
            has_jsonrpc = true;
            valid_jsonrpc = std.mem.eql(u8, ver, ACP_JSONRPC_VERSION);
        } else if (std.mem.eql(u8, key, "id")) {
            let ch = cur.peek() ?? 0;
            if (ch == 'n') {
                let _null_val = cur.captureRawValue(0)?;
                frame.has_id = false;
            } else {
                frame.id = cur.parseInt64()?;
                frame.has_id = true;
            }
        } else if (std.mem.eql(u8, key, "method")) {
            let m_raw = cur.parseStringSlice()?;
            frame.method_raw = m_raw;
            frame.method = acpMethodFromString(m_raw);
            has_method = true;
        } else if (std.mem.eql(u8, key, "params")) {
            frame.params_json = cur.captureRawValue(0)?;
        } else if (std.mem.eql(u8, key, "result")) {
            frame.result_json = cur.captureRawValue(0)?;
            has_result = true;
        } else if (std.mem.eql(u8, key, "error")) {
            let err_raw = cur.captureRawValue(0)?;
            parseErrorObject(err_raw, *frame.error_code, *frame.error_message)?;
            has_error = true;
        } else {
            let _skip = cur.captureRawValue(0)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return AcpError.InvalidJson;
        }
        if (cur.src[cur.pos] == ',') {
            cur.pos += 1;
            continue;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        return AcpError.InvalidJson;
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return AcpError.InvalidJson;
    }

    if (!has_jsonrpc || !valid_jsonrpc) {
        return AcpError.InvalidJsonRpcVersion;
    }

    if (has_method) {
        frame.kind = if (frame.has_id) AcpMessageKind.Request else AcpMessageKind.Notification;
    } else if (has_error) {
        frame.kind = AcpMessageKind.ErrorResponse;
    } else if (has_result) {
        frame.kind = AcpMessageKind.Response;
    } else {
        return AcpError.InvalidJson;
    }

    return frame;
}

fn appendJsonEscapedString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.append(alloc, '"') catch return AcpError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return AcpError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return AcpError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return AcpError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return AcpError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return AcpError.OutOfMemory;
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex[(c >> 4) & 0xF], hex[c & 0xF]];
            out.appendSlice(alloc, esc[0..6]) catch return AcpError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return AcpError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return AcpError.OutOfMemory;
}

fn appendInt64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): void! {
    let tmp: [32]u8 = [0; 32];
    let formatted = std.fmt.bufPrint(tmp[0..32], "{d}", .{v}) catch return AcpError.OutOfMemory;
    out.appendSlice(alloc, formatted) catch return AcpError.OutOfMemory;
}

/// Encode an ACP JSON-RPC 2.0 Request frame.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn encodeAcpRequest(
    alloc: std.mem.Allocator,
    id: i64,
    method: AcpMethod,
    params_json: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return AcpError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"method\":\"") catch return AcpError.OutOfMemory;
    out.appendSlice(alloc, acpMethodToString(method)) catch return AcpError.OutOfMemory;
    out.append(alloc, '"') catch return AcpError.OutOfMemory;
    if (params_json.len > 0) {
        out.appendSlice(alloc, ",\"params\":") catch return AcpError.OutOfMemory;
        out.appendSlice(alloc, params_json) catch return AcpError.OutOfMemory;
    }
    out.append(alloc, '}') catch return AcpError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return AcpError.OutOfMemory;
}

/// Encode an ACP JSON-RPC 2.0 Success Response frame.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn encodeAcpResponse(alloc: std.mem.Allocator, id: i64, result_json: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return AcpError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"result\":") catch return AcpError.OutOfMemory;
    if (result_json.len > 0) {
        out.appendSlice(alloc, result_json) catch return AcpError.OutOfMemory;
    } else {
        out.appendSlice(alloc, "{}") catch return AcpError.OutOfMemory;
    }
    out.append(alloc, '}') catch return AcpError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return AcpError.OutOfMemory;
}

/// Encode an ACP JSON-RPC 2.0 Error Response frame with full RFC 8259 message escaping.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn encodeAcpError(alloc: std.mem.Allocator, id: i64, code: i32, message: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"id\":") catch return AcpError.OutOfMemory;
    appendInt64(alloc, *out, id)?;
    out.appendSlice(alloc, ",\"error\":{\"code\":") catch return AcpError.OutOfMemory;
    appendInt64(alloc, *out, code as i64)?;
    out.appendSlice(alloc, ",\"message\":") catch return AcpError.OutOfMemory;
    appendJsonEscapedString(alloc, *out, message)?;
    out.appendSlice(alloc, "}}") catch return AcpError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return AcpError.OutOfMemory;
}

/// Encode an ACP JSON-RPC 2.0 Notification frame (no `id` field).
/// Caller owns the returned slice and must free it with `alloc`.
pub fn encodeAcpNotification(
    alloc: std.mem.Allocator,
    method: AcpMethod,
    params_json: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"jsonrpc\":\"2.0\",\"method\":\"") catch return AcpError.OutOfMemory;
    out.appendSlice(alloc, acpMethodToString(method)) catch return AcpError.OutOfMemory;
    out.append(alloc, '"') catch return AcpError.OutOfMemory;
    if (params_json.len > 0) {
        out.appendSlice(alloc, ",\"params\":") catch return AcpError.OutOfMemory;
        out.appendSlice(alloc, params_json) catch return AcpError.OutOfMemory;
    }
    out.append(alloc, '}') catch return AcpError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return AcpError.OutOfMemory;
}

// ============================================================================
// AcpSessionBridge — Handshake & Active Session Lifecycle Manager
// ============================================================================

struct AcpSessionSlot {
    active: bool = false,
    cancelled: bool = false,
    id_buf: [MAX_SESSION_ID_LEN]u8 = [0; MAX_SESSION_ID_LEN],
    id_len: usize = 0,
    cwd_buf: [MAX_SESSION_CWD_LEN]u8 = [0; MAX_SESSION_CWD_LEN],
    cwd_len: usize = 0,

    fn sessionId(): []const u8 {
        return _.id_buf[0.._.id_len];
    }

    fn cwd(): []const u8 {
        return _.cwd_buf[0.._.cwd_len];
    }
}

fn copyFixed(dst: []u8, src: []const u8): usize {
    let n = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = src[i];
        i += 1;
    }
    return n;
}

/// Pure-CP ACP session bridge managing protocol negotiation, active sessions,
/// cancellation state, and JSON-RPC 2.0 frame dispatch.
pub struct AcpSessionBridge {
    protocol_version: u32 = ACP_DEFAULT_PROTOCOL_VERSION,
    initialized: bool = false,
    next_seq: u64 = 1,
    active_count: usize = 0,
    sessions: [MAX_ACP_SESSIONS]AcpSessionSlot = [AcpSessionSlot {}; MAX_ACP_SESSIONS],

    pub static fn init(): AcpSessionBridge {
        return AcpSessionBridge {};
    }

    pub fn protocolVersion(): u32 {
        return _.protocol_version;
    }

    pub fn isInitialized(): bool {
        return _.initialized;
    }

    pub fn activeSessionCount(): usize {
        return _.active_count;
    }

    fn findSessionIndex(session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < MAX_ACP_SESSIONS) {
            if (_.sessions[i].active && std.mem.eql(u8, _.sessions[i].sessionId(), session_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasSession(session_id: []const u8): bool {
        return _.findSessionIndex(session_id) != null;
    }

    /// Create a new ACP session and return its generated session ID (e.g. `"sess_1"`).
    pub fn createSession(*_, cwd: []const u8): ([]const u8)! {
        let free_idx: usize = MAX_ACP_SESSIONS;
        let i: usize = 0;
        while (i < MAX_ACP_SESSIONS) {
            if (!_.sessions[i].active) {
                free_idx = i;
                break;
            }
            i += 1;
        }
        if (free_idx == MAX_ACP_SESSIONS) {
            return AcpError.OutOfMemory;
        }

        let seq = _.next_seq;
        _.next_seq += 1;

        let slot = *_.sessions[free_idx];
        slot.active = true;
        slot.cancelled = false;
        let id_str = std.fmt.bufPrint(slot.id_buf[0..MAX_SESSION_ID_LEN], "sess_{d}", .{seq}) catch return AcpError.OutOfMemory;
        slot.id_len = id_str.len;
        slot.cwd_len = copyFixed(slot.cwd_buf[0..MAX_SESSION_CWD_LEN], cwd);
        _.active_count += 1;
        return slot.sessionId();
    }

    /// Mark an active session as cancelled. Returns `AcpError.SessionNotFound` if unknown.
    pub fn cancelSession(*_, session_id: []const u8): void! {
        let idx = _.findSessionIndex(session_id) ?? return AcpError.SessionNotFound;
        _.sessions[idx].cancelled = true;
    }

    /// Returns true if `session_id` exists and has been cancelled.
    pub fn isCancelled(session_id: []const u8): bool {
        let idx = _.findSessionIndex(session_id) ?? return false;
        return _.sessions[idx].cancelled;
    }

    /// Close and release an active session slot. Returns true if the session existed.
    pub fn closeSession(*_, session_id: []const u8): bool {
        let idx = _.findSessionIndex(session_id) ?? return false;
        _.sessions[idx].active = false;
        _.sessions[idx].cancelled = false;
        if (_.active_count > 0) {
            _.active_count -= 1;
        }
        return true;
    }

    /// Dispatch an incoming ACP JSON-RPC 2.0 frame (`initialize`, `session/new`, `session/cancel`,
    /// `session/prompt`) and return the encoded JSON-RPC 2.0 response frame (or empty slice for
    /// notifications that produce no reply). Caller owns the returned slice and must free it.
    pub fn handleFrame(*_, alloc: std.mem.Allocator, json: []const u8): ([]u8)! {
        let frame = parseAcpFrame(json)?;

        if (frame.method == AcpMethod.Initialize) {
            let negotiated: u32 = ACP_DEFAULT_PROTOCOL_VERSION;
            if (frame.params_json.len > 0) {
                if (client_ver := extractJsonIntField(frame.params_json, "protocolVersion")) {
                    if (client_ver > 0 && (client_ver as u32) < negotiated) {
                        negotiated = client_ver as u32;
                    }
                }
            }
            _.protocol_version = negotiated;
            _.initialized = true;
            let res_buf: [256]u8 = [0; 256];
            let res_json = std.fmt.bufPrint(
                res_buf[0..256],
                "{{\"protocolVersion\":{d},\"agentCapabilities\":{{\"loadSession\":true,\"promptCapabilities\":{{\"embeddedContext\":true}}}}}}",
                .{negotiated},
            ) catch return AcpError.OutOfMemory;
            return encodeAcpResponse(alloc, frame.id, res_json);
        }

        if (frame.method == AcpMethod.SessionNew) {
            let cwd: []const u8 = "";
            if (frame.params_json.len > 0) {
                cwd = extractJsonStringField(frame.params_json, "cwd") ?? "";
            }
            let sid = _.createSession(cwd)?;
            let res_buf: [128]u8 = [0; 128];
            let res_json = std.fmt.bufPrint(res_buf[0..128], "{{\"sessionId\":\"{s}\"}}", .{sid}) catch return AcpError.OutOfMemory;
            return encodeAcpResponse(alloc, frame.id, res_json);
        }

        if (frame.method == AcpMethod.SessionCancel) {
            let sid = extractJsonStringField(frame.params_json, "sessionId") ?? "";
            if (sid.len == 0 || !_.hasSession(sid)) {
                if (frame.kind == AcpMessageKind.Request) {
                    return encodeAcpError(alloc, frame.id, ACP_ERR_SESSION_NOT_FOUND, "session not found");
                }
                return AcpError.SessionNotFound;
            }
            _.cancelSession(sid)?;
            if (frame.kind == AcpMessageKind.Request) {
                return encodeAcpResponse(alloc, frame.id, "{\"cancelled\":true}");
            }
            let empty = alloc.alloc(u8, 0) catch return AcpError.OutOfMemory;
            return empty;
        }

        if (frame.method == AcpMethod.SessionPrompt) {
            let sid = extractJsonStringField(frame.params_json, "sessionId") ?? "";
            if (sid.len == 0 || !_.hasSession(sid)) {
                return encodeAcpError(alloc, frame.id, ACP_ERR_SESSION_NOT_FOUND, "session not found");
            }
            if (_.isCancelled(sid)) {
                return encodeAcpResponse(alloc, frame.id, "{\"stopReason\":\"cancelled\"}");
            }
            return encodeAcpResponse(alloc, frame.id, "{\"stopReason\":\"end_turn\"}");
        }

        if (frame.kind == AcpMessageKind.Request) {
            return encodeAcpError(alloc, frame.id, ACP_ERR_METHOD_NOT_FOUND, "method not found");
        }
        return AcpError.UnknownMethod;
    }
}

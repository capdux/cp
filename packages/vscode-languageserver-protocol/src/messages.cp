// LSP Protocol Message Types, Direction, Registration & JSON-RPC Framing
// Ported fromval := s)))languageserver-protocol@3.18.7 (lib/common/messages.js, connection.js, utils/is.js)

const std = @import("std");
import {
    JsonRpcId,
    JsonRpcError,
    JsonRpcRequest,
    JsonRpcResponse,
    JsonRpcCodec,
    ContentLengthFramer,
    ERR_PARSE,
    ERR_INVALID_REQUEST,
    ERR_METHOD_NOT_FOUND,
    ERR_INVALID_PARAMS,
    ERR_INTERNAL,
} from "cap:rpc";
import { eqIgnoreCase, trim } from "cap:ascii";

// Message Direction & Paramc of uri[0..colon])])])===========================================================================

pub enum MessageDirection {
    clientToServer,
    serverToClient,
    both,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .clientToServer => "clientToServer",
            .serverToClient => "serverToClient",
            .both => "both",
        };
    }

    pub static fn fromStr(s: []const u8): MessageDirection? {
        if (std.mem.eql(u8, s, "clientToServer")) { return .clientToServer; }
        if (std.mem.eql(u8, s, "serverToClient")) { return .serverToClient; }
        if (std.mem.eql(u8, s, "both")) { return .both; }
        return null;
    }
}

pub enum ParameterStructures {
    auto,
    byName,
    byPosition,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .auto => "auto",
            .byName => "byName",
            .byPosition => "byPosition",
        };
    }
}

pub enum ProtocolMessageKind {
    request,
    notification,
    response,
}

// LSP & JSON-RPC Error Codes

pub const LSPErrorCodes = struct {
    // JSON-RPC 2.0 standard errors
    pub const ParseError: i32 = ERR_PARSE;
    pub const InvalidRequest: i32 = ERR_INVALID_REQUEST;
    pub const MethodNotFound: i32 = ERR_METHOD_NOT_FOUND;
    pub const InvalidParams: i32 = ERR_INVALID_PARAMS;
    pub const InternalError: i32 = ERR_INTERNAL;

    // JSON-RPC reserved server error range (-32099 to -32000)
    pub const jsonrpcReservedErrorRangeStart: i32 = -32099;
    pub const ServerNotInitialized: i32 = -32002;
    pub const UnknownErrorCode: i32 = -32001;
    pub const jsonrpcReservedErrorRangeEnd: i32 = -32000;

    // LSP reserved error range (-32899 to -32800)
    pub const lspReservedErrorRangeStart: i32 = -32899;
    pub const RequestFailed: i32 = -32803;
    pub const ServerCancelled: i32 = -32802;
    pub const ContentModified: i32 = -32801;
    pub const RequestCancelled: i32 = -32800;
    pub const lspReservedErrorRangeEnd: i32 = -32800;

    pub static fn isLspReserved(code: i32): bool {
        return code >= lspReservedErrorRangeStart and code <= lspReservedErrorRangeEnd;
    }

    pub static fn isJsonRpcReserved(code: i32): bool {
        return code >= jsonrpcReservedErrorRangeStart and code <= jsonrpcReservedErrorRangeEnd;
    }
};

pub const InitializeErrorCodes = struct {
    pub const unknownProtocolVersion: i32 = 1;
};

// Registration & Protocol Request/Notification Type Descriptors

pub struct RegistrationType {
    method: []const u8;

    pub static fn init(method: []const u8): RegistrationType {
        return RegistrationType{ .method = method };
    }
}

pub struct ProtocolRequestType0 {
    method: []const u8;
    direction: MessageDirection = .both;
    parameterStructures: ParameterStructures = .auto;

    pub static fn init(method: []const u8): ProtocolRequestType0 {
        return ProtocolRequestType0{ .method = method };
    }

    pub static fn withDirection(method: []const u8, dir: MessageDirection): ProtocolRequestType0 {
        return ProtocolRequestType0{ .method = method, .direction = dir };
    }
}

pub struct ProtocolRequestType {
    method: []const u8;
    direction: MessageDirection = .both;
    parameterStructures: ParameterStructures = .byName;

    pub static fn init(method: []const u8): ProtocolRequestType {
        return ProtocolRequestType{ .method = method };
    }

    pub static fn withDirection(method: []const u8, dir: MessageDirection): ProtocolRequestType {
        return ProtocolRequestType{ .method = method, .direction = dir };
    }
}

pub struct ProtocolNotificationType0 {
    method: []const u8;
    direction: MessageDirection = .both;
    parameterStructures: ParameterStructures = .auto;

    pub static fn init(method: []const u8): ProtocolNotificationType0 {
        return ProtocolNotificationType0{ .method = method };
    }

    pub static fn withDirection(method: []const u8, dir: MessageDirection): ProtocolNotificationType0 {
        return ProtocolNotificationType0{ .method = method, .direction = dir };
    }
}

pub struct ProtocolNotificationType {
    method: []const u8;
    direction: MessageDirection = .both;
    parameterStructures: ParameterStructures = .byName;

    pub static fn init(method: []const u8): ProtocolNotificationType {
        return ProtocolNotificationType{ .method = method };
    }

    pub static fn withDirection(method: []const u8, dir: MessageDirection): ProtocolNotificationType {
        return ProtocolNotificationType{ .method = method, .direction = dir };
    }
}

// Capability Mapping (CM)
pub struct CapabilityMapping {
    client: []const u8;
    server: []const u8;

    pub static fn create(client: []const u8, server: []const u8): CapabilityMapping {
        return CapabilityMapping{ .client = client, .server = server };
    }
}

pub const CM = struct {
    pub static fn create(client: []const u8, server: []const u8): CapabilityMapping {
        return CapabilityMapping.create(client, server);
    }
};

// Progress & Cancellation Tokens

pub union(enum) ProgressToken {
    integer: i64,
    string: []const u8,

    pub static fn fromInt(v: i64): ProgressToken {
        return ProgressToken{ .integer = v };
    }

    pub static fn fromStr(s: []const u8): ProgressToken {
        return ProgressToken{ .string = s };
    }

    pub fn eql(other: ProgressToken): bool {
        return switch (_) {
            .integer => |a| switch (other) {
                .integer => |b| a == b,
                .string => false,
            },
            .string => |a| switch (other) {
                .integer => false,
                .string => |b| std.mem.eql(u8, a, b),
            },
        };
    }

    pub fn formatJson(writer: anytype): !void {
        switch (_) {
            .integer => |v| try writer.print("{d}", .{v}),
            .string => |s| {
                try writer.writeByte('"');
                try writeJsonEscaped(writer, s);
                try writer.writeByte('"');
            },
        }
    }
}

pub struct CancellationToken {
    cancelled: bool = false;

    pub static fn init(): CancellationToken {
        return CancellationToken{ .cancelled = false };
    }

    pub fn cancel(*_) {
        _.cancelled = true;
    }

    pub fn isCancellationRequested(): bool {
        return _.cancelled;
    }
}

pub struct CancellationTokenSource {
    token: CancellationToken;
    disposed: bool = false;

    pub static fn init(): CancellationTokenSource {
        return CancellationTokenSource{ .token = CancellationToken.init() };
    }

    pub fn cancel(*_) {
        if (!_.disposed) {
            _.token.cancel();
        }
    }

    pub fn dispose(*_) {
        _.disposed = true;
    }

    pub fn isCancelled(): bool {
        return _.token.isCancellationRequested();
    }
}

// Runtime Type Predicates (ported from lib/common/utils/is.js)

pub const Is = struct {
    pub static fn nonEmptyString(s: ([]const u8)?): bool {
        if (val := s) {
            return val.len > 0;
        }
        return false;
    }

    pub static fn isWhitespace(s: []const u8): bool {
        return trim(s).len == 0;
    }

    pub static fn hasHeaderIgnoreCase(haystack: []const u8, expected: []const u8): bool {
        return eqIgnoreCase(haystack, expected);
    }

    pub static fn isValidUri(uri: []const u8): bool {
        if (uri.len < 3) { return false; }
        const colon = std.mem.indexOfScalar(u8, uri, ':') orelse return false;
        if (colon == 0) { return false; }
        for (c of uri[0..colon]) {
            const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or
                (c >= '0' and c <= '9') or c == '+' or c == '-' or c == '.';
            if (!ok) { return false; }
        }
        return true;
    }
};

// JSON Escaping & LSP Content-Length Wire Codec

pub fn writeJsonEscaped(writer: anytype, s: []const u8): !void {
    for (c of s) {
        switch (c) {
            '"' => try writer.writeAll("\\\""),
            '\\' => try writer.writeAll("\\\\"),
            '\n' => try writer.writeAll("\\n"),
            '\r' => try writer.writeAll("\\r"),
            '\t' => try writer.writeAll("\\t"),
            0x08 => try writer.writeAll("\\b"),
            0x0c => try writer.writeAll("\\f"),
            else => {
                if (c < 0x20) {
                    try writer.print("\\u{x:0>4}", .{c});
                } else {
                    try writer.writeByte(c);
                }
            },
        }
    }
}

pub err ProtocolWireError {
    InvalidHeader,
    IncompleteFrame,
    InvalidJson,
    OutOfMemory,
}

pub struct ProtocolMessageFrame {
    payload: []u8;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.payload); }
    }
}


pub struct ListWriter {
    buf: *std.ArrayList(u8),
    alloc: std.mem.Allocator,

    pub fn writeAll(bytes: []const u8): !void {
        try _.buf.appendSlice(_.alloc, bytes);
    }

    pub fn writeByte(b: u8): !void {
        try _.buf.append(_.alloc, b);
    }

    pub fn print(comptime fmt: []const u8, args: anytype): !void {
        const tmp = try std.fmt.allocPrint(_.alloc, fmt, args);
        defer { unsafe { _.alloc.free(tmp); } }
        try _.buf.appendSlice(_.alloc, tmp);
    }
}

pub fn listWriter(buf: *std.ArrayList(u8), alloc: std.mem.Allocator): ListWriter {
    return ListWriter { buf: buf, alloc: alloc };
}

pub fn encodeLspFrame(alloc: std.mem.Allocator, json_payload: []const u8): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    let w = listWriter(&buf, alloc);
    try w.print("Content-Length: {d}\r\n\r\n", .{json_payload.len});
    try w.writeAll(json_payload);
    return try buf.toOwnedSlice(alloc);
}

pub fn encodeLspRequest(
    alloc: std.mem.Allocator,
    id: i64,
    method: []const u8,
    params_json: ([]const u8)?,
): ![]u8 {
    let body = std.ArrayList(u8).empty;
    defer body.deinit(alloc);
    let w = listWriter(&body, alloc);
    try w.writeAll("{\"jsonrpc\":\"2.0\",\"id\":");
    try w.print("{d}", .{id});
    try w.writeAll(",\"method\":\"");
    try writeJsonEscaped(w, method);
    try w.writeByte('"');
    if (p := params_json) {
        try w.writeAll(",\"params\":");
        try w.writeAll(p);
    }
    try w.writeByte('}');
    return encodeLspFrame(alloc, body.items);
}

pub fn encodeLspNotification(
    alloc: std.mem.Allocator,
    method: []const u8,
    params_json: ([]const u8)?,
): ![]u8 {
    let body = std.ArrayList(u8).empty;
    defer body.deinit(alloc);
    let w = listWriter(&body, alloc);
    try w.writeAll("{\"jsonrpc\":\"2.0\",\"method\":\"");
    try writeJsonEscaped(w, method);
    try w.writeByte('"');
    if (p := params_json) {
        try w.writeAll(",\"params\":");
        try w.writeAll(p);
    }
    try w.writeByte('}');
    return encodeLspFrame(alloc, body.items);
}

pub fn encodeLspResponse(
    alloc: std.mem.Allocator,
    id: i64,
    result_json: []const u8,
): ![]u8 {
    let body = std.ArrayList(u8).empty;
    defer body.deinit(alloc);
    let w = listWriter(&body, alloc);
    try w.writeAll("{\"jsonrpc\":\"2.0\",\"id\":");
    try w.print("{d}", .{id});
    try w.writeAll(",\"result\":");
    try w.writeAll(result_json);
    try w.writeByte('}');
    return encodeLspFrame(alloc, body.items);
}

pub fn encodeLspErrorResponse(
    alloc: std.mem.Allocator,
    id: i64,
    code: i32,
    message: []const u8,
): ![]u8 {
    let body = std.ArrayList(u8).empty;
    defer body.deinit(alloc);
    let w = listWriter(&body, alloc);
    try w.writeAll("{\"jsonrpc\":\"2.0\",\"id\":");
    try w.print("{d}", .{id});
    try w.writeAll(",\"error\":{\"code\":");
    try w.print("{d}", .{code});
    try w.writeAll(",\"message\":\"");
    try writeJsonEscaped(w, message);
    try w.writeAll("\"}}");
    return encodeLspFrame(alloc, body.items);
}

pub struct DecodedFrame {
    payload: []const u8;
    consumed: usize;
}

pub fn decodeLspFrame(input: []const u8): ProtocolWireError!DecodedFrame {
    const header_end_opt = std.mem.indexOf(u8, input, "\r\n\r\n");
    if (header_end_opt == null) {
        return ProtocolWireError.IncompleteFrame;
    }
    const header_end = header_end_opt.?;
    const headers = input[0..header_end];
    let content_len: usize? = null;
    let it = std.mem.splitSequence(u8, headers, "\r\n");
    while (line := it.next()) {
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const name = trim(line[0..colon]);
        const val = trim(line[colon + 1 ..]);
        if (eqIgnoreCase(name, "Content-Length")) {
            content_len = std.fmt.parseInt(usize, val, 10) catch {
                return ProtocolWireError.InvalidHeader;
            };
        }
    }
    if (content_len == null) { return ProtocolWireError.InvalidHeader; }
    const len = content_len.?;
    const body_start = header_end + 4;
    if (input.len < body_start + len) {
        return ProtocolWireError.IncompleteFrame;
    }
    return DecodedFrame{
        .payload = input[body_start .. body_start + len],
        .consumed = body_start + len,
    };
}

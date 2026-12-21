const std = @import("std");

pub err Http2WrapperError {
    ErrInvalidArgType,
    ErrInvalidProtocol,
    ErrHttpHeadersSent,
    ErrInvalidHttpToken,
    ErrHttpInvalidHeaderValue,
    ErrInvalidChar,
    ErrHttp2NoSocketManipulation,
    BodyNotAllowedForMethod,
    SessionClosed,
    SessionDestroyed,
    MaxSessionsReached,
    MaxConcurrentStreamsReached,
    UnexpectedStatusCode,
    AlpnTimeout,
    InvalidUrl,
    InvalidProxyOptions,
    RequestAborted,
    RequestDestroyed,
    OutOfMemory,
}

pub enum ErrorCode: u8 {
    ErrInvalidArgType,
    ErrInvalidProtocol,
    ErrHttpHeadersSent,
    ErrInvalidHttpToken,
    ErrHttpInvalidHeaderValue,
    ErrInvalidChar,
    ErrHttp2NoSocketManipulation,
    UnexpectedStatusCode,
    AlpnTimeout,
}

pub struct ErrorInfo {
    pub code: ErrorCode,
    pub status_code: u16 = 0,
    pub message: []const u8 = "",
    pub owned: bool = false,

    pub fn codeName(): []const u8 {
        return switch (_.code) {
            ErrorCode.ErrInvalidArgType => "ERR_INVALID_ARG_TYPE",
            ErrorCode.ErrInvalidProtocol => "ERR_INVALID_PROTOCOL",
            ErrorCode.ErrHttpHeadersSent => "ERR_HTTP_HEADERS_SENT",
            ErrorCode.ErrInvalidHttpToken => "ERR_INVALID_HTTP_TOKEN",
            ErrorCode.ErrHttpInvalidHeaderValue => "ERR_HTTP_INVALID_HEADER_VALUE",
            ErrorCode.ErrInvalidChar => "ERR_INVALID_CHAR",
            ErrorCode.ErrHttp2NoSocketManipulation => "ERR_HTTP2_NO_SOCKET_MANIPULATION",
            ErrorCode.UnexpectedStatusCode => "ERR_UNEXPECTED_STATUS_CODE",
            ErrorCode.AlpnTimeout => "ERR_ALPN_TIMEOUT",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.message.len > 0) unsafe { allocator.free(_.message); }
    }
}

pub fn formatInvalidProtocolError(
    allocator: std.mem.Allocator,
    actual: []const u8,
    expected: []const u8,
): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "Protocol \"{s}\" not supported. Expected \"{s}\"", .{ actual, expected });
    return ErrorInfo{ code: ErrorCode.ErrInvalidProtocol, message: msg, owned: true };
}

pub fn formatHeadersSentError(allocator: std.mem.Allocator, action: []const u8): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "Cannot {s} headers after they are sent to the client", .{action});
    return ErrorInfo{ code: ErrorCode.ErrHttpHeadersSent, message: msg, owned: true };
}

pub fn formatInvalidHttpTokenError(
    allocator: std.mem.Allocator,
    label: []const u8,
    value: []const u8,
): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "{s} must be a valid HTTP token [{s}]", .{ label, value });
    return ErrorInfo{ code: ErrorCode.ErrInvalidHttpToken, message: msg, owned: true };
}

pub fn formatInvalidHeaderValueError(
    allocator: std.mem.Allocator,
    value: []const u8,
    name: []const u8,
): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "Invalid value \"{s}\" for header \"{s}\"", .{ value, name });
    return ErrorInfo{ code: ErrorCode.ErrHttpInvalidHeaderValue, message: msg, owned: true };
}

pub fn formatInvalidCharError(
    allocator: std.mem.Allocator,
    label: []const u8,
    name: []const u8,
): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "Invalid character in {s} [{s}]", .{ label, name });
    return ErrorInfo{ code: ErrorCode.ErrInvalidChar, message: msg, owned: true };
}

pub fn formatUnexpectedStatusCodeError(
    allocator: std.mem.Allocator,
    status_code: u16,
    status_message: []const u8,
): !ErrorInfo {
    const msg = if (status_message.len > 0)
        try std.fmt.allocPrint(allocator, "The proxy server rejected the request with status code {d} ({s})", .{ status_code, status_message })
    else
        try std.fmt.allocPrint(allocator, "The proxy server rejected the request with status code {d}", .{status_code});
    return ErrorInfo{
        code: ErrorCode.UnexpectedStatusCode,
        status_code: status_code,
        message: msg,
        owned: true,
    };
}

pub fn formatAlpnTimeoutError(allocator: std.mem.Allocator, timeout_ms: u64): !ErrorInfo {
    const msg = try std.fmt.allocPrint(allocator, "Timed out resolving ALPN: {d} ms", .{timeout_ms});
    return ErrorInfo{ code: ErrorCode.AlpnTimeout, message: msg, owned: true };
}

pub const NO_SOCKET_MANIPULATION_MSG: []const u8 =
    "HTTP/2 sockets should not be directly manipulated (e.g. read and written)";

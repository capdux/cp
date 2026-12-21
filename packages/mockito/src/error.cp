// packages/mockito/src/error.cp
// Error types and diagnostic descriptions for mockito.
const std = @import("std");

/// Error set returned by fallible mockito operations.
pub const MockitoError = error{
    ServerFailure,
    ServerBusy,
    Deadlock,
    ResponseFailure,
    InvalidStatusCode,
    RequestBodyFailure,
    ResponseBodyFailure,
    FileNotFound,
    InvalidHeaderName,
    AssertionFailed,
    InvalidHttpRequest,
    OutOfMemory,
};

/// Categorized error kinds mirroring upstream `mockito::ErrorKind`.
pub const ErrorKind = enum {
    /// The server is not running.
    ServerFailure,
    /// The server is busy.
    ServerBusy,
    /// A lock cannot be bypassed.
    Deadlock,
    /// Could not deliver a response.
    ResponseFailure,
    /// The status code is invalid or out of range (100..=599).
    InvalidStatusCode,
    /// Failed to read the request body.
    RequestBodyFailure,
    /// Failed to write the response body.
    ResponseBodyFailure,
    /// File not found.
    FileNotFound,
    /// Invalid header name.
    InvalidHeaderName,

    pub fn description(): []const u8 {
        return switch (_) {
            .ServerFailure => "the server is not running",
            .ServerBusy => "the server is busy",
            .Deadlock => "a lock can't be bypassed",
            .ResponseFailure => "could not deliver a response",
            .InvalidStatusCode => "invalid status code",
            .RequestBodyFailure => "failed to read the request body",
            .ResponseBodyFailure => "failed to write the response body",
            .FileNotFound => "file not found",
            .InvalidHeaderName => "invalid header name",
        };
    }

    pub fn toError(): MockitoError {
        return switch (_) {
            .ServerFailure => error.ServerFailure,
            .ServerBusy => error.ServerBusy,
            .Deadlock => error.Deadlock,
            .ResponseFailure => error.ResponseFailure,
            .InvalidStatusCode => error.InvalidStatusCode,
            .RequestBodyFailure => error.RequestBodyFailure,
            .ResponseBodyFailure => error.ResponseBodyFailure,
            .FileNotFound => error.FileNotFound,
            .InvalidHeaderName => error.InvalidHeaderName,
        };
    }
};

/// Structured error containing an `ErrorKind` and optional contextual message.
pub struct Error {
    pub kind: ErrorKind,
    pub context: ([]const u8)? = null,
    owns_context: bool = false,
    alloc: std.mem.Allocator? = null,

    pub static fn new(kind: ErrorKind): Error {
        return Error{ .kind = kind };
    }

    pub static fn newWithContext(kind: ErrorKind, ctx: []const u8): Error {
        return Error{ .kind = kind, .context = ctx, .owns_context = false };
    }

    pub static fn newWithOwnedContext(alloc: std.mem.Allocator, kind: ErrorKind, ctx: []const u8): !Error {
        const dup = unsafe { alloc.dupe(u8, ctx) }?;
        return Error{
            .kind = kind,
            .context = dup,
            .owns_context = true,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        if (_.owns_context) {
            if (c := _.context) {
                if (a := _.alloc) {
                    a.free(c);
                }
            }
            _.context = null;
            _.owns_context = false;
        }
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        const desc = _.kind.description();
        const ctx_str = _.context orelse "none";
        return std.fmt.allocPrint(alloc, "{s} (context: {s})", .{ desc, ctx_str });
    }
}

/// Validate an HTTP header name according to RFC 7230 token rules.
pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (c of name) {
        const ok = (c >= 'a' and c <= 'z') or
            (c >= 'A' and c <= 'Z') or
            (c >= '0' and c <= '9') or
            c == '-' or c == '_' or c == '.' or c == '!' or c == '#' or
            c == '$' or c == '%' or c == '&' or c == '\'' or c == '*' or
            c == '+' or c == '^' or c == '`' or c == '|' or c == '~';
        if (!ok) return false;
    }
    return true;
}

/// Validate an HTTP status code (100..=599).
pub fn isValidStatusCode(code: u16): bool {
    return code >= 100 and code <= 599;
}

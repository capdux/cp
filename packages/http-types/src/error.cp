// HTTP error and result types for `http-types`.
// Ported 1:1 from crates.io/http-types@2.12.0 src/error.rs & src/status.rs.

import { StatusCode } from "./status_code.cp";
import { OwnedBytes } from "cap:col";

const std = @import("std");

/// Category of HTTP error encountered during parsing, formatting, or request handling.
pub enum ErrorKind {
    None,
    InvalidHeaderName,
    InvalidHeaderValue,
    InvalidMethod,
    InvalidStatusCode,
    InvalidVersion,
    InvalidMime,
    InvalidDate,
    InvalidUrl,
    InvalidAuth,
    InvalidCacheControl,
    InvalidETag,
    InvalidForwarded,
    InvalidTraceContext,
    InvalidServerTiming,
    InvalidEncoding,
    InvalidQuality,
    MissingHeader,
    BufferOverflow,
    OutOfMemory,
    IoError,
    Custom,
}

/// A structured HTTP error carrying an HTTP `StatusCode`, an `ErrorKind`,
/// a human-readable message, and optional type/source metadata.
///
/// Mirrors `http_types::Error` and `http_types::Status`.
pub struct HttpError {
    pub status_code: StatusCode,
    pub kind: ErrorKind,
    pub msg: []const u8,
    pub type_name: ([]const u8)?,
    pub owned_msg: ([]u8)?,
    pub allocator: std.mem.Allocator?,

    /// Construct a non-error sentinel.
    pub static fn none(): HttpError {
        return HttpError {
            status_code: StatusCode.Ok,
            kind: ErrorKind.None,
            msg: "",
            type_name: null,
            owned_msg: null,
            allocator: null,
        };
    }

    /// Create a new error with a status code and static message (`Error::from_str`).
    pub static fn fromStr(status_code: StatusCode, msg: []const u8): HttpError {
        return HttpError {
            status_code: status_code,
            kind: ErrorKind.Custom,
            msg: msg,
            type_name: null,
            owned_msg: null,
            allocator: null,
        };
    }

    /// Create a new error with an explicit `StatusCode`, `ErrorKind`, and message.
    pub static fn init(status_code: StatusCode, kind: ErrorKind, msg: []const u8): HttpError {
        return HttpError {
            status_code: status_code,
            kind: kind,
            msg: msg,
            type_name: null,
            owned_msg: null,
            allocator: null,
        };
    }

    /// Create a new error with a 500 Internal Server Error status code.
    pub static fn internal(msg: []const u8): HttpError {
        return HttpError.init(StatusCode.InternalServerError, ErrorKind.Custom, msg);
    }

    /// Create a new 400 Bad Request error with the given kind and message.
    pub static fn badRequest(kind: ErrorKind, msg: []const u8): HttpError {
        return HttpError.init(StatusCode.BadRequest, kind, msg);
    }

    /// Create an out-of-memory error.
    pub static fn oom(): HttpError {
        return HttpError.init(StatusCode.InternalServerError, ErrorKind.OutOfMemory, "out of memory");
    }

    /// Create a new error with an owned heap-allocated message copy.
    pub static fn fromOwnedStr(
        allocator: std.mem.Allocator,
        status_code: StatusCode,
        kind: ErrorKind,
        msg: []const u8,
    ): HttpError {
        const dup = unsafe { allocator.dupe(u8, msg) } catch {
            return HttpError.oom();
        };
        return HttpError {
            status_code: status_code,
            kind: kind,
            msg: dup,
            type_name: null,
            owned_msg: dup,
            allocator: allocator,
        };
    }

    /// Release any owned message buffer associated with this error.
    pub fn deinit(*_) {
        if (_.owned_msg != null && _.allocator != null) {
            _.allocator.?.free(_.owned_msg.?);
            _.owned_msg = null;
            _.msg = "";
        }
    }

    /// Check whether this represents an actual error.
    pub fn isError(): bool {
        return _.kind != ErrorKind.None;
    }

    /// Get the HTTP status code associated with this error (`Error::status`).
    pub fn status(): StatusCode {
        return _.status_code;
    }

    /// Mutate the HTTP status code associated with this error (`Error::set_status`).
    pub fn setStatus(*_, code: StatusCode) {
        _.status_code = code;
    }

    /// Return a copy of this error with an updated status code.
    pub fn withStatus(code: StatusCode): HttpError {
        return HttpError {
            status_code: code,
            kind: _.kind,
            msg: _.msg,
            type_name: _.type_name,
            owned_msg: _.owned_msg,
            allocator: _.allocator,
        };
    }

    /// Attach a type name hint for diagnostics (`Error::type_name`).
    pub fn withTypeName(name: []const u8): HttpError {
        return HttpError {
            status_code: _.status_code,
            kind: _.kind,
            msg: _.msg,
            type_name: name,
            owned_msg: _.owned_msg,
            allocator: _.allocator,
        };
    }

    /// Get the error message text.
    pub fn message(): []const u8 {
        return _.msg;
    }

    /// Get the error's `type_name`, if attached.
    pub fn typeName(): ([]const u8)? {
        return _.type_name;
    }

    /// Check whether the error matches a specific `ErrorKind`.
    pub fn isKind(k: ErrorKind): bool {
        return _.kind == k;
    }

    /// Check whether this error represents a 4xx client error.
    pub fn isClientError(): bool {
        return _.status_code.isClientError();
    }

    /// Check whether this error represents a 5xx server error.
    pub fn isServerError(): bool {
        return _.status_code.isServerError();
    }

    /// Format this error into `out` as `"<status> <reason>: <msg>"`.
    pub fn formatTo(allocator: std.mem.Allocator, out: *OwnedBytes): !void {
        * = allocator;
        let code_buf: [16]u8 = undefined;
        const code_str = std.fmt.bufPrint(&code_buf, "{d}", .{_.status_code.toU16()}) catch "500";
        try out.appendSlice(code_str);
        try out.appendByte(' ');
        try out.appendSlice(_.status_code.canonicalReason());
        if (_.msg.len > 0) {
            try out.appendSlice(": ");
            try out.appendSlice(_.msg);
        }
    }
}

/// Generic result envelope for `http-types` operations returning `T` or `HttpError`.
pub fn HttpResult(comptime T: type): type {
    return struct {
        pub ok: bool,
        pub value: T?,
        pub err: HttpError,

        pub static fn success(v: T): @This() {
            return @This() {
                ok: true,
                value: v,
                err: HttpError.none(),
            };
        }

        pub static fn fail(e: HttpError): @This() {
            return @This() {
                ok: false,
                value: null,
                err: e,
            };
        }

        pub fn isOk(): bool {
            return _.ok;
        }

        pub fn isErr(): bool {
            return !_.ok;
        }

        pub fn unwrap(): T {
            return _.value.?;
        }

        pub fn unwrapOr(default_val: T): T {
            if (_.ok && _.value != null) {
                return _.value.?;
            }
            return default_val;
        }
    };
}

/// Void result envelope for `http-types` operations that succeed without a payload.
pub struct VoidResult {
    pub ok: bool,
    pub err: HttpError,

    pub static fn success(): VoidResult {
        return VoidResult {
            ok: true,
            err: HttpError.none(),
        };
    }

    pub static fn fail(e: HttpError): VoidResult {
        return VoidResult {
            ok: false,
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Helper mirroring `http_types::ensure!`: returns `VoidResult.fail` if `cond` is false.
pub fn ensure(cond: bool, status_code: StatusCode, msg: []const u8): VoidResult {
    if (!cond) {
        return VoidResult.fail(HttpError.fromStr(status_code, msg));
    }
    return VoidResult.success();
}

/// Helper mirroring `http_types::ensure_eq!`: returns `VoidResult.fail` if two byte slices differ.
pub fn ensureEqStr(a: []const u8, b: []const u8, status_code: StatusCode, msg: []const u8): VoidResult {
    if (!std.mem.eql(u8, a, b)) {
        return VoidResult.fail(HttpError.fromStr(status_code, msg));
    }
    return VoidResult.success();
}

/// Helper mirroring `http_types::bail!`: constructs an `HttpError` with status and message.
pub fn bail(status_code: StatusCode, msg: []const u8): HttpError {
    return HttpError.fromStr(status_code, msg);
}

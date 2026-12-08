const std = @import("std");

pub const FetchErrorKind = enum {
    system,
    body_timeout,
    max_size,
    max_redirect,
    no_redirect,
    invalid_json,
    invalid_redirect,
    unsupported_protocol,
    aborted,
};

pub struct FetchError {
    name: string = "FetchError",
    message: string,
    errType: string = "system",
    kind: FetchErrorKind = FetchErrorKind.system,
    code: string? = null,
    errno: string? = null,
}

pub struct AbortError {
    name: string = "AbortError",
    message: string = "The user aborted a request.",
    errType: string = "aborted",
}

pub fn createFetchError(message: string, errType: string, kind: FetchErrorKind, code: string?): FetchError {
    return FetchError {
        name: "FetchError",
        message: message,
        errType: errType,
        kind: kind,
        code: code,
        errno: code,
    };
}

pub fn createAbortError(message: string?): AbortError {
    return AbortError {
        name: "AbortError",
        message: message orelse "The user aborted a request.",
        errType: "aborted",
    };
}

pub fn formatFetchError(allocator: std.mem.Allocator, err: FetchError): !string {
    if (c := err.code) {
        return std.fmt.allocPrint(allocator, "{s}: {s} ({s}, code={s})", .{ err.name, err.message, err.errType, c });
    }
    return std.fmt.allocPrint(allocator, "{s}: {s} ({s})", .{ err.name, err.message, err.errType });
}

pub fn isAbortError(err: FetchError): bool {
    return err.kind == FetchErrorKind.aborted || std.mem.eql(u8, err.errType, "aborted");
}

pub fn isSystemError(err: FetchError): bool {
    return err.kind == FetchErrorKind.system || std.mem.eql(u8, err.errType, "system");
}

pub struct AbortSignal {
    aborted: bool = false,
    reason: string? = null,
}

pub fn abortSignalNew(): AbortSignal {
    return AbortSignal { aborted: false, reason: null };
}

pub fn abortSignalTrigger(sig: *AbortSignal, reason: string?) {
    sig.aborted = true;
    sig.reason = reason orelse "The user aborted a request.";
}

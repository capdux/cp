// Structured `LookupError` and `LookupErrorKind` for `getaddrinfo` / `getnameinfo`.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/err.rs.

const std = @import("std");

/// Different kinds of lookup errors that `getaddrinfo` and `getnameinfo` can return.
pub enum LookupErrorKind {
    /// Temporary failure in name resolution (`EAI_AGAIN`).
    Again,
    /// Invalid value for `ai_flags` field (`EAI_BADFLAGS`).
    Badflags,
    /// NAME or SERVICE is unknown (`EAI_NONAME`).
    NoName,
    /// The specified network host exists, but has no data defined (`EAI_NODATA`).
    NoData,
    /// Non-recoverable failure in name resolution (`EAI_FAIL`).
    Fail,
    /// `ai_family` not supported (`EAI_FAMILY`).
    Family,
    /// `ai_socktype` not supported (`EAI_SOCKTYPE`).
    Socktype,
    /// SERVICE not supported for `ai_socktype` (`EAI_SERVICE`).
    Service,
    /// Memory allocation failure (`EAI_MEMORY`).
    Memory,
    /// System error returned in `errno` (`EAI_SYSTEM`).
    System,
    /// An unknown result code was returned.
    Unknown,
    /// A generic C error or IO error occurred.
    Io,

    /// Classify a raw `getaddrinfo` / `getnameinfo` error code into a `LookupErrorKind`.
    pub static fn fromGaiCode(code: i32): LookupErrorKind {
        if (code == @intFromEnum(std.c.EAI.AGAIN)) return LookupErrorKind.Again;
        if (code == @intFromEnum(std.c.EAI.BADFLAGS)) return LookupErrorKind.Badflags;
        if (code == @intFromEnum(std.c.EAI.FAIL)) return LookupErrorKind.Fail;
        if (code == @intFromEnum(std.c.EAI.FAMILY)) return LookupErrorKind.Family;
        if (code == @intFromEnum(std.c.EAI.MEMORY)) return LookupErrorKind.Memory;
        if (code == @intFromEnum(std.c.EAI.NONAME)) return LookupErrorKind.NoName;
        if (code == @intFromEnum(std.c.EAI.NODATA)) return LookupErrorKind.NoData;
        if (code == @intFromEnum(std.c.EAI.SERVICE)) return LookupErrorKind.Service;
        if (code == @intFromEnum(std.c.EAI.SOCKTYPE)) return LookupErrorKind.Socktype;
        if (code == @intFromEnum(std.c.EAI.SYSTEM)) return LookupErrorKind.System;
        return LookupErrorKind.Io;
    }

    pub fn name(): []const u8 {
        switch (_) {
            LookupErrorKind.Again => return "Again",
            LookupErrorKind.Badflags => return "Badflags",
            LookupErrorKind.NoName => return "NoName",
            LookupErrorKind.NoData => return "NoData",
            LookupErrorKind.Fail => return "Fail",
            LookupErrorKind.Family => return "Family",
            LookupErrorKind.Socktype => return "Socktype",
            LookupErrorKind.Service => return "Service",
            LookupErrorKind.Memory => return "Memory",
            LookupErrorKind.System => return "System",
            LookupErrorKind.Unknown => return "Unknown",
            LookupErrorKind.Io => return "Io",
        }
    }
}

/// Struct storing a lookup error from `getaddrinfo` or `getnameinfo`.
pub struct LookupError {
    pub kind: LookupErrorKind,
    pub err_num: i32,
    pub detail: []const u8,

    /// Create a new `LookupError` from a `gai` error code.
    pub static fn init(code: i32): LookupError {
        return LookupError {
            kind: LookupErrorKind.fromGaiCode(code),
            err_num: code,
            detail: gaiStrError(code),
        };
    }

    /// Create a generic IO `LookupError` with `err_num = 0`.
    pub static fn fromIo(msg: []const u8): LookupError {
        return LookupError {
            kind: LookupErrorKind.Io,
            err_num: 0,
            detail: msg,
        };
    }

    /// Match a `gai` return code: returns `null` if `0`, otherwise `LookupError`.
    pub static fn matchGaiCode(code: i32): LookupError? {
        if (code == 0) return null;
        return LookupError.init(code);
    }

    /// Get the error kind explicitly.
    pub fn errorKind(): LookupErrorKind {
        return _.kind;
    }

    /// Get the raw `gai` error number.
    pub fn errorNum(): i32 {
        return _.err_num;
    }

    /// Get the human-readable error message.
    pub fn message(): []const u8 {
        return _.detail;
    }
}

/// Return the static C string description for a `gai` error code via `std.c.gai_strerror`.
pub fn gaiStrError(code: i32): []const u8 {
    if (code == 0) return "address information lookup success";
    const eai: std.c.EAI = @enumFromInt(code);
    const cstr = std.c.gai_strerror(eai);
    return std.mem.span(cstr);
}

/// Record a `LookupError` into an optional output slot `*(LookupError?)`.
pub fn setErrOut(err_out: *(LookupError?), e: LookupError) {
    err_out.* = e;
}

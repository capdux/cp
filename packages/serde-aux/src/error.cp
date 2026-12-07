// packages/serde-aux/src/error.cp — Error types and result wrappers for serde-aux
const std = @import("std");

/// Error categories produced by `serde-aux` deserialization helpers.
pub enum SerdeAuxErrorKind {
    None,
    InvalidType,
    InvalidNumber,
    InvalidBool,
    InvalidTimestamp,
    InvalidEnumValue,
    MissingField,
    ParseJsonFailed,
    Overflow,
    OutOfMemory,
    Custom,
}

/// Structured error returned by `serde-aux` helpers.
pub struct SerdeAuxError {
    pub kind: SerdeAuxErrorKind = .None,
    pub detail: []const u8 = "",

    pub static fn ok(): SerdeAuxError {
        return SerdeAuxError{ .kind = .None, .detail = "" };
    }

    pub static fn invalidType(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .InvalidType, .detail = msg };
    }

    pub static fn invalidNumber(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .InvalidNumber, .detail = msg };
    }

    pub static fn invalidBool(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .InvalidBool, .detail = msg };
    }

    pub static fn invalidTimestamp(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .InvalidTimestamp, .detail = msg };
    }

    pub static fn invalidEnumValue(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .InvalidEnumValue, .detail = msg };
    }

    pub static fn missingField(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .MissingField, .detail = msg };
    }

    pub static fn parseJsonFailed(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .ParseJsonFailed, .detail = msg };
    }

    pub static fn overflow(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .Overflow, .detail = msg };
    }

    pub static fn outOfMemory(): SerdeAuxError {
        return SerdeAuxError{ .kind = .OutOfMemory, .detail = "out of memory" };
    }

    pub static fn custom(msg: []const u8): SerdeAuxError {
        return SerdeAuxError{ .kind = .Custom, .detail = msg };
    }

    pub fn isOk(): bool {
        return _.kind == .None;
    }

    pub fn message(): []const u8 {
        if (_.detail.len > 0) return _.detail;
        return switch (_.kind) {
            .None => "ok",
            .InvalidType => "invalid type",
            .InvalidNumber => "invalid number",
            .InvalidBool => "invalid boolean",
            .InvalidTimestamp => "invalid timestamp",
            .InvalidEnumValue => "unknown enum value",
            .MissingField => "missing field",
            .ParseJsonFailed => "failed to parse JSON",
            .Overflow => "numeric overflow",
            .OutOfMemory => "out of memory",
            .Custom => "custom error",
        };
    }
}

/// Generic result type for `serde-aux` operations.
pub fn AuxResult(comptime T: type): type {
    return struct {
        const Self = @This();
        ok: bool,
        value: T,
        err: SerdeAuxError,

        pub static fn okVal(v: T): Self {
            return Self{
                .ok = true,
                .value = v,
                .err = SerdeAuxError.ok(),
            };
        }

        pub static fn errVal(e: SerdeAuxError): Self {
            return Self{
                .ok = false,
                .value = std.mem.zeroes(T),
                .err = e,
            };
        }

        pub fn isOk(): bool {
            return _.ok;
        }

        pub fn isErr(): bool {
            return !_.ok;
        }

        pub fn unwrapOr(fallback: T): T {
            if (_.ok) return _.value;
            return fallback;
        }
    };
}

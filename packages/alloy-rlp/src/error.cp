// packages/alloy-rlp/src/error.cp — RLP error types and result helpers

/// Discriminant for all RLP decoding and validation errors.
pub enum RlpErrorKind {
    None,
    Overflow,
    LeadingZero,
    InputTooShort,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    UnexpectedLength,
    UnexpectedString,
    UnexpectedList,
    ListLengthMismatch,
    Custom,
}

/// Structured RLP error matching `alloy_rlp::Error`.
pub struct RlpError {
    pub kind: RlpErrorKind = .None,
    pub expected: usize = 0,
    pub got: usize = 0,
    pub detail: []const u8 = "",

    pub static fn overflow(): RlpError {
        return RlpError{ .kind = .Overflow };
    }

    pub static fn leadingZero(): RlpError {
        return RlpError{ .kind = .LeadingZero };
    }

    pub static fn inputTooShort(): RlpError {
        return RlpError{ .kind = .InputTooShort };
    }

    pub static fn nonCanonicalSingleByte(): RlpError {
        return RlpError{ .kind = .NonCanonicalSingleByte };
    }

    pub static fn nonCanonicalSize(): RlpError {
        return RlpError{ .kind = .NonCanonicalSize };
    }

    pub static fn unexpectedLength(): RlpError {
        return RlpError{ .kind = .UnexpectedLength };
    }

    pub static fn unexpectedString(): RlpError {
        return RlpError{ .kind = .UnexpectedString };
    }

    pub static fn unexpectedList(): RlpError {
        return RlpError{ .kind = .UnexpectedList };
    }

    pub static fn listLengthMismatch(expected: usize, got: usize): RlpError {
        return RlpError{
            .kind = .ListLengthMismatch,
            .expected = expected,
            .got = got,
        };
    }

    pub static fn custom(msg: []const u8): RlpError {
        return RlpError{ .kind = .Custom, .detail = msg };
    }

    pub fn isNone(): bool {
        return _.kind == .None;
    }

    pub fn message(): []const u8 {
        return switch (_.kind) {
            .None => "ok",
            .Overflow => "overflow",
            .LeadingZero => "leading zero",
            .InputTooShort => "input too short",
            .NonCanonicalSingleByte => "non-canonical single byte",
            .NonCanonicalSize => "non-canonical size",
            .UnexpectedLength => "unexpected length",
            .UnexpectedString => "unexpected string",
            .UnexpectedList => "unexpected list",
            .ListLengthMismatch => "unexpected list length",
            .Custom => _.detail,
        };
    }

    pub fn eq(other: RlpError): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .ListLengthMismatch) {
            return _.expected == other.expected and _.got == other.got;
        }
        return true;
    }
}

/// Generic Result wrapper carrying either a value of type `T` or an `RlpError`.
pub fn RlpResult(comptime T: type): type {
    return struct {
        const Self = @This();
        ok: bool,
        value: T,
        err: RlpError,

        pub static fn okVal(v: T): Self {
            return Self{
                .ok = true,
                .value = v,
                .err = RlpError{},
            };
        }

        pub static fn errVal(e: RlpError): Self {
            return Self{
                .ok = false,
                .value = @import("std").mem.zeroes(T),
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

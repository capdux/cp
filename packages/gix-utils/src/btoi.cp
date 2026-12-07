// packages/gix-utils/src/btoi.cp — Parse byte slices to integers (mirrors gix_utils::btoi)

const std = @import("std");

/// Error category when parsing an integer from a byte slice.
pub enum ParseIntegerErrorKind {
    None,
    Empty,
    InvalidDigit,
    Overflow,
    Underflow,
}

/// An error that can occur when parsing an integer (`gix_utils::btoi::ParseIntegerError`).
pub struct ParseIntegerError {
    pub kind: ParseIntegerErrorKind = ParseIntegerErrorKind.None;

    pub static fn ok(): ParseIntegerError {
        return ParseIntegerError { kind: ParseIntegerErrorKind.None };
    }

    pub fn isOk(): bool {
        return _.kind == ParseIntegerErrorKind.None;
    }

    pub fn desc(): string {
        return switch (_.kind) {
            .None => "",
            .Empty => "cannot parse integer without digits",
            .InvalidDigit => "invalid digit found in slice",
            .Overflow => "number too large to fit in target type",
            .Underflow => "number too small to fit in target type",
        };
    }

    pub fn eql(other: ParseIntegerError): bool {
        return _.kind == other.kind;
    }
}

/// Result wrapper for integer parsing.
pub struct ParseResult<I> {
    pub value: I = 0;
    pub err: ParseIntegerError = ParseIntegerError {};

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return !_.err.isOk();
    }
}

fn charToDigit(byte: u8, radix: u32): u32? {
    let digit: u32 = 0;
    if (byte >= '0' and byte <= '9') {
        digit = @as(u32, byte - '0');
    } else if (byte >= 'a' and byte <= 'z') {
        digit = @as(u32, byte - 'a') + 10;
    } else if (byte >= 'A' and byte <= 'Z') {
        digit = @as(u32, byte - 'A') + 10;
    } else {
        return null;
    }
    if (digit >= radix) return null;
    return digit;
}

/// Converts a byte slice in a given `radix` (`2..=36`) to an integer of type `I`.
/// Signs are not allowed.
pub fn toUnsignedWithRadix(comptime I: type, bytes: []const u8, radix: u32): ParseResult<I> {
    std.debug.assert(radix >= 2 and radix <= 36);
    if (bytes.len == 0) {
        return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Empty } };
    }
    const base: I = @intCast(radix);
    let result: I = @as(I, 0);

    for (i of 0..bytes.len) {
        const d_u32 = charToDigit(bytes[i], radix) orelse {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.InvalidDigit } };
        };
        if (d_u32 > std.math.maxInt(I)) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Overflow } };
        }
        const x: I = @intCast(d_u32);
        const mul_res = @mulWithOverflow(result, base);
        if (mul_res[1] != 0) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Overflow } };
        }
        const add_res = @addWithOverflow(mul_res[0], x);
        if (add_res[1] != 0) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Overflow } };
        }
        result = add_res[0];
    }
    return ParseResult<I> { value: result };
}

/// Converts a decimal byte slice to an integer of type `I`. Signs are not allowed.
pub fn toUnsigned(comptime I: type, bytes: []const u8): ParseResult<I> {
    return toUnsignedWithRadix(I, bytes, 10);
}

/// Converts a byte slice in a given `radix` (`2..=36`) to an integer of type `I`.
/// Optional leading `+` or `-` signs are accepted.
pub fn toSignedWithRadix(comptime I: type, bytes: []const u8, radix: u32): ParseResult<I> {
    std.debug.assert(radix >= 2 and radix <= 36);
    if (bytes.len == 0) {
        return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Empty } };
    }
    if (bytes[0] == '+') {
        return toUnsignedWithRadix(I, bytes[1..], radix);
    }
    if (bytes[0] != '-') {
        return toUnsignedWithRadix(I, bytes, radix);
    }

    const digits = bytes[1..];
    if (digits.len == 0) {
        return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Empty } };
    }

    const base: I = @intCast(radix);
    let result: I = @as(I, 0);

    for (i of 0..digits.len) {
        const d_u32 = charToDigit(digits[i], radix) orelse {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.InvalidDigit } };
        };
        if (d_u32 > std.math.maxInt(I)) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Underflow } };
        }
        const x: I = @intCast(d_u32);
        const mul_res = @mulWithOverflow(result, base);
        if (mul_res[1] != 0) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Underflow } };
        }
        const sub_res = @subWithOverflow(mul_res[0], x);
        if (sub_res[1] != 0) {
            return ParseResult<I> { err: ParseIntegerError { kind: ParseIntegerErrorKind.Underflow } };
        }
        result = sub_res[0];
    }
    return ParseResult<I> { value: result };
}

/// Converts a decimal byte slice to an integer of type `I`, allowing leading `+` or `-`.
pub fn toSigned(comptime I: type, bytes: []const u8): ParseResult<I> {
    return toSignedWithRadix(I, bytes, 10);
}

/// Convenience wrappers for standard Git integer types (`i32`, `i64`, `u64`, `u8`, `usize`).
pub fn toU8(bytes: []const u8): ParseResult<u8> { return toUnsigned(u8, bytes); }
pub fn toU64(bytes: []const u8): ParseResult<u64> { return toUnsigned(u64, bytes); }
pub fn toUsize(bytes: []const u8): ParseResult<usize> { return toUnsigned(usize, bytes); }
pub fn toI32(bytes: []const u8): ParseResult<i32> { return toSigned(i32, bytes); }
pub fn toI64(bytes: []const u8): ParseResult<i64> { return toSigned(i64, bytes); }

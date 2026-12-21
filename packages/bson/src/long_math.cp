// Extended 64-bit Long arithmetic, bit manipulation, checked/saturating operations,
// and hex/binary/octal formatting helpers.
const std = @import("std");
import { BSONError } from "./error.cp";
import { Long } from "./long.cp";

pub struct DivModResult {
    pub quotient: Long,
    pub remainder: Long,
}

/// Compute both quotient and remainder of `a / b` in one call.
pub fn longDivMod(a: Long, b: Long): !DivModResult {
    const q = try a.divide(b);
    const r = try a.modulo(b);
    return DivModResult { quotient: q, remainder: r };
}

/// Return absolute value of a signed `Long` (or itself if unsigned).
pub fn longAbs(a: Long): Long {
    if (a.unsigned or !a.isNegative()) return a;
    return a.negate();
}

/// Return the smaller of two `Long` values.
pub fn longMin(a: Long, b: Long): Long {
    return if (a.lessThan(b)) a else b;
}

/// Return the larger of two `Long` values.
pub fn longMax(a: Long, b: Long): Long {
    return if (a.greaterThan(b)) a else b;
}

/// Clamp `val` into the closed interval `[lo, hi]`.
pub fn longClamp(val: Long, lo: Long, hi: Long): Long {
    if (val.lessThan(lo)) return lo;
    if (val.greaterThan(hi)) return hi;
    return val;
}

/// Compute `base^exp` for non-negative `exp` using binary exponentiation.
pub fn longPow(base: Long, exp: u32): Long {
    let result = if (base.unsigned) Long.UONE else Long.ONE;
    let b = base;
    let e = exp;
    while (e > 0) {
        if ((e & 1) == 1) result = result.multiply(b);
        e >>= 1;
        if (e > 0) b = b.multiply(b);
    }
    return result;
}

/// Compute greatest common divisor (Euclidean algorithm) of two `Long` values.
pub fn longGcd(a_in: Long, b_in: Long): Long {
    let a = longAbs(a_in);
    let b = longAbs(b_in);
    while (!b.isZero()) {
        const r = a.modulo(b) catch break;
        a = b;
        b = r;
    }
    return a;
}

/// Compute least common multiple of two `Long` values.
pub fn longLcm(a: Long, b: Long): !Long {
    if (a.isZero() or b.isZero()) return if (a.unsigned) Long.UZERO else Long.ZERO;
    const g = longGcd(a, b);
    const q = try longAbs(a).divide(g);
    return q.multiply(longAbs(b));
}

/// Checked addition returning `null` on signed/unsigned 64-bit overflow.
pub fn longCheckedAdd(a: Long, b: Long): Long? {
    if (a.unsigned) {
        const res = @addWithOverflow(a.toU64(), b.toU64());
        if (res[1] != 0) return null;
        return Long.fromUnsignedBigInt(res[0]);
    }
    const res = @addWithOverflow(a.toI64(), b.toI64());
    if (res[1] != 0) return null;
    return Long.fromBigInt(res[0], false);
}

/// Checked subtraction returning `null` on 64-bit overflow/underflow.
pub fn longCheckedSub(a: Long, b: Long): Long? {
    if (a.unsigned) {
        const res = @subWithOverflow(a.toU64(), b.toU64());
        if (res[1] != 0) return null;
        return Long.fromUnsignedBigInt(res[0]);
    }
    const res = @subWithOverflow(a.toI64(), b.toI64());
    if (res[1] != 0) return null;
    return Long.fromBigInt(res[0], false);
}

/// Checked multiplication returning `null` on 64-bit overflow.
pub fn longCheckedMul(a: Long, b: Long): Long? {
    if (a.unsigned) {
        const res = @mulWithOverflow(a.toU64(), b.toU64());
        if (res[1] != 0) return null;
        return Long.fromUnsignedBigInt(res[0]);
    }
    const res = @mulWithOverflow(a.toI64(), b.toI64());
    if (res[1] != 0) return null;
    return Long.fromBigInt(res[0], false);
}

/// Saturating addition (clamps at MIN/MAX on overflow).
pub fn longSaturatingAdd(a: Long, b: Long): Long {
    if (a.unsigned) {
        return Long.fromUnsignedBigInt(a.toU64() +| b.toU64());
    }
    return Long.fromBigInt(a.toI64() +| b.toI64(), false);
}

/// Saturating subtraction (clamps at MIN/MAX on underflow/overflow).
pub fn longSaturatingSub(a: Long, b: Long): Long {
    if (a.unsigned) {
        return Long.fromUnsignedBigInt(a.toU64() -| b.toU64());
    }
    return Long.fromBigInt(a.toI64() -| b.toI64(), false);
}

/// Saturating multiplication (clamps at MIN/MAX on overflow).
pub fn longSaturatingMul(a: Long, b: Long): Long {
    if (a.unsigned) {
        return Long.fromUnsignedBigInt(a.toU64() *| b.toU64());
    }
    return Long.fromBigInt(a.toI64() *| b.toI64(), false);
}

/// Count set bits (Hamming weight / popcount).
pub fn longPopcount(a: Long): u32 {
    return @popCount(a.toU64());
}

/// Count trailing zero bits.
pub fn longCountTrailingZeros(a: Long): u32 {
    return @ctz(a.toU64());
}

/// Return number of bits required to represent the unsigned magnitude of `a`.
pub fn longBitLength(a: Long): u32 {
    const u = a.toU64();
    if (u == 0) return 0;
    return 64 - @as(u32, @clz(u));
}

/// Return true if `a` is a strictly positive power of two.
pub fn longIsPowerOfTwo(a: Long): bool {
    if (!a.unsigned and a.isNegative()) return false;
    const u = a.toU64();
    return u != 0 and (u & (u - 1)) == 0;
}

/// Byte-swap all 8 bytes of `a` (LE <-> BE).
pub fn longReverseBytes(a: Long): Long {
    const swapped = @byteSwap(a.toU64());
    return Long.fromBits(
        @bitCast(@as(u32, @truncate(swapped))),
        @bitCast(@as(u32, @truncate(swapped >> 32))),
        a.unsigned,
    );
}

/// Reverse all 64 bits of `a`.
pub fn longReverseBits(a: Long): Long {
    const rev = @bitReverse(a.toU64());
    return Long.fromBits(
        @bitCast(@as(u32, @truncate(rev))),
        @bitCast(@as(u32, @truncate(rev >> 32))),
        a.unsigned,
    );
}

/// Format a `Long` as a lowercase hexadecimal string (optional `0x` prefix).
pub fn longToHex(alloc: std.mem.Allocator, a: Long, with_prefix: bool): ![]u8 {
    const raw = try a.toString(alloc, 16);
    if (!with_prefix) return raw;
    defer { unsafe { alloc.free(raw); } }
    if (raw.len > 0 and raw[0] == '-') {
        return try std.fmt.allocPrint(alloc, "-0x{s}", .{ raw[1..] });
    }
    return try std.fmt.allocPrint(alloc, "0x{s}", .{ raw });
}

/// Parse a `Long` from a hexadecimal string (with optional `0x` / `-0x` prefix).
pub fn longFromHex(hex: []const u8, unsigned: bool): !Long {
    let s = hex;
    let neg = false;
    if (s.len > 0 and s[0] == '-') {
        neg = true;
        s = s[1..];
    }
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) {
        s = s[2..];
    }
    if (!neg) return try Long.fromString(s, unsigned, 16);
    if (unsigned) return BSONError.InvalidLong;
    let buf: [68]u8 = undefined;
    if (s.len + 1 > buf.len) return BSONError.InvalidLong;
    buf[0] = '-';
    @memcpy(buf[1..(1 + s.len)], s);
    return try Long.fromString(buf[0..(1 + s.len)], false, 16);
}

/// Format a `Long` as a binary string (base 2).
pub fn longToBinaryString(alloc: std.mem.Allocator, a: Long): ![]u8 {
    return try a.toString(alloc, 2);
}

/// Format a `Long` as an octal string (base 8).
pub fn longToOctalString(alloc: std.mem.Allocator, a: Long): ![]u8 {
    return try a.toString(alloc, 8);
}

/// Parse a `Long` from a binary string (optional `0b` prefix).
pub fn longFromBinaryString(bin_str: []const u8, unsigned: bool): !Long {
    let s = bin_str;
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'b' or s[1] == 'B')) s = s[2..];
    return try Long.fromString(s, unsigned, 2);
}

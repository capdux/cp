// IEEE 754-2008 Decimal128 numeric conversions, comparisons, and BID arithmetic helpers.
const std = @import("std");
import { BSONError } from "./error.cp";
import { Decimal128 } from "./decimal128.cp";

const EXP_BIAS: i32 = 6176;
const EXP_MIN: i32 = -6176;
const EXP_MAX: i32 = 6111;
const MAX_SIG: u128 = 9999999999999999999999999999999999; // 10^34 - 1
const SIGN_MASK: u64 = 0x8000000000000000;

/// Unpacked components of a finite or special `Decimal128`.
pub struct DecimalParts {
    pub negative: bool,
    pub is_nan: bool,
    pub is_inf: bool,
    pub exponent: i32,
    pub significand: u128,
}

/// Unpack a `Decimal128` into sign, special flags, exponent, and 128-bit significand.
pub fn unpackDecimal128(d: Decimal128): DecimalParts {
    const lo = std.mem.readInt(u64, d.bytes[0..8], .little);
    const hi = std.mem.readInt(u64, d.bytes[8..16], .little);
    const negative = (hi & SIGN_MASK) != 0;
    const comb = (hi >> 58) & 0x1F;
    if (comb == 0x1F) {
        return DecimalParts { negative: negative, is_nan: true, is_inf: false, exponent: 0, significand: 0 };
    }
    if (comb == 0x1E) {
        return DecimalParts { negative: negative, is_nan: false, is_inf: true, exponent: 0, significand: 0 };
    }
    if ((comb & 0x18) == 0x18) {
        const biased: i32 = @intCast((hi >> 47) & 0x3FFF);
        return DecimalParts { negative: negative, is_nan: false, is_inf: false, exponent: biased - EXP_BIAS, significand: 0 };
    }
    const biased: i32 = @intCast((hi >> 49) & 0x3FFF);
    const sig_hi: u128 = @as(u128, hi & 0x0001FFFFFFFFFFFF);
    let sig: u128 = (sig_hi << 64) | @as(u128, lo);
    if (sig > MAX_SIG) sig = 0;
    return DecimalParts {
        negative: negative,
        is_nan: false,
        is_inf: false,
        exponent: biased - EXP_BIAS,
        significand: sig,
    };
}

/// Pack `DecimalParts` back into a `Decimal128`.
pub fn packDecimal128(parts: DecimalParts): !Decimal128 {
    if (parts.is_nan) return Decimal128.nan();
    if (parts.is_inf) return Decimal128.infinity(parts.negative);
    let exp = parts.exponent;
    let sig = parts.significand;
    while (sig > MAX_SIG) {
        sig /= 10;
        exp += 1;
    }
    if (exp > EXP_MAX) return Decimal128.infinity(parts.negative);
    if (exp < EXP_MIN) {
        while (exp < EXP_MIN and sig > 0) {
            sig /= 10;
            exp += 1;
        }
        if (exp < EXP_MIN) exp = EXP_MIN;
    }
    const biased: u64 = @intCast(exp + EXP_BIAS);
    const lo: u64 = @truncate(sig);
    const sig_hi: u64 = @truncate(sig >> 64);
    let hi: u64 = (biased << 49) | (sig_hi & 0x0001FFFFFFFFFFFF);
    if (parts.negative) hi |= SIGN_MASK;
    let out: [16]u8 = undefined;
    std.mem.writeInt(u64, out[0..8], lo, .little);
    std.mem.writeInt(u64, out[8..16], hi, .little);
    return Decimal128 { bytes: out };
}

/// Construct a `Decimal128` from a signed 64-bit integer.
pub fn decimalFromInt64(val: i64): !Decimal128 {
    const neg = val < 0;
    const mag: u128 = if (neg) @as(u128, @intCast(-@as(i128, val))) else @as(u128, @intCast(val));
    return try packDecimal128(DecimalParts {
        negative: neg,
        is_nan: false,
        is_inf: false,
        exponent: 0,
        significand: mag,
    });
}

/// Construct a `Decimal128` from an unsigned 64-bit integer.
pub fn decimalFromUint64(val: u64): !Decimal128 {
    return try packDecimal128(DecimalParts {
        negative: false,
        is_nan: false,
        is_inf: false,
        exponent: 0,
        significand: @as(u128, val),
    });
}

/// Construct a `Decimal128` from an IEEE-754 `f64` via string formatting.
pub fn decimalFromFloat64(alloc: std.mem.Allocator, val: f64): !Decimal128 {
    if (std.math.isNan(val)) return Decimal128.nan();
    if (std.math.isInf(val)) return Decimal128.infinity(val < 0.0);
    const s = try std.fmt.allocPrint(alloc, "{d}", .{ val });
    defer { unsafe { alloc.free(s); } }
    return try Decimal128.fromStringWithRounding(s);
}

/// Convert a `Decimal128` to an approximate `f64`.
pub fn decimalToFloat64(alloc: std.mem.Allocator, d: Decimal128): !f64 {
    if (d.isNaN()) return std.math.nan(f64);
    if (d.isInfinity()) return if (d.isNegative()) -std.math.inf(f64) else std.math.inf(f64);
    const s = try d.toString(alloc);
    defer { unsafe { alloc.free(s); } }
    return std.fmt.parseFloat(f64, s) catch std.math.nan(f64);
}

/// Return true if `d` is numerically zero (`+0` or `-0`).
pub fn decimalIsZero(d: Decimal128): bool {
    const p = unpackDecimal128(d);
    return !p.is_nan and !p.is_inf and p.significand == 0;
}

/// Return true if `d` is finite (neither NaN nor Infinity).
pub fn decimalIsFinite(d: Decimal128): bool {
    const p = unpackDecimal128(d);
    return !p.is_nan and !p.is_inf;
}

/// Negate a `Decimal128` by flipping its IEEE-754 sign bit.
pub fn decimalNegate(d: Decimal128): Decimal128 {
    let out = d.bytes;
    out[15] ^= 0x80;
    return Decimal128 { bytes: out };
}

/// Return the absolute value of a `Decimal128` by clearing its sign bit.
pub fn decimalAbs(d: Decimal128): Decimal128 {
    let out = d.bytes;
    out[15] &= 0x7F;
    return Decimal128 { bytes: out };
}

fn pow10U128(n: usize): u128? {
    if (n > 38) return null;
    let r: u128 = 1;
    for (i of 0..n) {
        * = i;
        r *= 10;
    }
    return r;
}

/// Align two finite `DecimalParts` to a common exponent when within 34 digits.
fn alignExponents(a_in: DecimalParts, b_in: DecimalParts): struct { a_sig: u128, b_sig: u128, exp: i32, ok: bool } {
    let a = a_in;
    let b = b_in;
    if (a.exponent == b.exponent) {
        return .{ .a_sig = a.significand, .b_sig = b.significand, .exp = a.exponent, .ok = true };
    }
    if (a.exponent > b.exponent) {
        const diff: usize = @intCast(a.exponent - b.exponent);
        if (p := pow10U128(diff)) {
            const scaled = @mulWithOverflow(a.significand, p);
            if (scaled[1] == 0) {
                return .{ .a_sig = scaled[0], .b_sig = b.significand, .exp = b.exponent, .ok = true };
            }
        }
        return .{ .a_sig = a.significand, .b_sig = b.significand, .exp = a.exponent, .ok = false };
    }
    const diff: usize = @intCast(b.exponent - a.exponent);
    if (p := pow10U128(diff)) {
        const scaled = @mulWithOverflow(b.significand, p);
        if (scaled[1] == 0) {
            return .{ .a_sig = a.significand, .b_sig = scaled[0], .exp = a.exponent, .ok = true };
        }
    }
    return .{ .a_sig = a.significand, .b_sig = b.significand, .exp = b.exponent, .ok = false };
}

/// Compare two `Decimal128` values using MongoDB total ordering (-1, 0, 1).
pub fn compareDecimal128(a: Decimal128, b: Decimal128): i8 {
    const pa = unpackDecimal128(a);
    const pb = unpackDecimal128(b);
    if (pa.is_nan and pb.is_nan) return 0;
    if (pa.is_nan) return -1;
    if (pb.is_nan) return 1;
    if (pa.is_inf and pb.is_inf) {
        if (pa.negative == pb.negative) return 0;
        return if (pa.negative) -1 else 1;
    }
    if (pa.is_inf) return if (pa.negative) -1 else 1;
    if (pb.is_inf) return if (pb.negative) 1 else -1;

    const az = pa.significand == 0;
    const bz = pb.significand == 0;
    if (az and bz) return 0;
    if (az) return if (pb.negative) 1 else -1;
    if (bz) return if (pa.negative) -1 else 1;
    if (pa.negative != pb.negative) return if (pa.negative) -1 else 1;

    const aligned = alignExponents(pa, pb);
    if (aligned.ok) {
        if (aligned.a_sig == aligned.b_sig) return 0;
        const mag_cmp: i8 = if (aligned.a_sig < aligned.b_sig) -1 else 1;
        return if (pa.negative) -mag_cmp else mag_cmp;
    }
    // Different orders of magnitude
    const mag_cmp: i8 = if (pa.exponent < pb.exponent) -1 else 1;
    return if (pa.negative) -mag_cmp else mag_cmp;
}

/// Add two `Decimal128` values with exact BID decimal scaling.
pub fn addDecimal128(a: Decimal128, b: Decimal128): !Decimal128 {
    const pa = unpackDecimal128(a);
    const pb = unpackDecimal128(b);
    if (pa.is_nan or pb.is_nan) return Decimal128.nan();
    if (pa.is_inf and pb.is_inf) {
        if (pa.negative != pb.negative) return Decimal128.nan();
        return Decimal128.infinity(pa.negative);
    }
    if (pa.is_inf) return Decimal128.infinity(pa.negative);
    if (pb.is_inf) return Decimal128.infinity(pb.negative);
    if (pa.significand == 0) return b;
    if (pb.significand == 0) return a;

    const aligned = alignExponents(pa, pb);
    if (!aligned.ok) {
        return if (pa.exponent > pb.exponent) a else b;
    }
    if (pa.negative == pb.negative) {
        return try packDecimal128(DecimalParts {
            negative: pa.negative,
            is_nan: false,
            is_inf: false,
            exponent: aligned.exp,
            significand: aligned.a_sig + aligned.b_sig,
        });
    }
    if (aligned.a_sig == aligned.b_sig) {
        return try packDecimal128(DecimalParts {
            negative: false,
            is_nan: false,
            is_inf: false,
            exponent: aligned.exp,
            significand: 0,
        });
    }
    if (aligned.a_sig > aligned.b_sig) {
        return try packDecimal128(DecimalParts {
            negative: pa.negative,
            is_nan: false,
            is_inf: false,
            exponent: aligned.exp,
            significand: aligned.a_sig - aligned.b_sig,
        });
    }
    return try packDecimal128(DecimalParts {
        negative: pb.negative,
        is_nan: false,
        is_inf: false,
        exponent: aligned.exp,
        significand: aligned.b_sig - aligned.a_sig,
    });
}

/// Subtract `b` from `a` (`a - b`).
pub fn subDecimal128(a: Decimal128, b: Decimal128): !Decimal128 {
    return try addDecimal128(a, decimalNegate(b));
}

/// Multiply two `Decimal128` values.
pub fn mulDecimal128(a: Decimal128, b: Decimal128): !Decimal128 {
    const pa = unpackDecimal128(a);
    const pb = unpackDecimal128(b);
    if (pa.is_nan or pb.is_nan) return Decimal128.nan();
    const neg = pa.negative != pb.negative;
    if (pa.is_inf or pb.is_inf) {
        if (pa.significand == 0 or pb.significand == 0) return Decimal128.nan();
        return Decimal128.infinity(neg);
    }
    if (pa.significand == 0 or pb.significand == 0) {
        return try packDecimal128(DecimalParts {
            negative: neg,
            is_nan: false,
            is_inf: false,
            exponent: @max(EXP_MIN, @min(EXP_MAX, pa.exponent + pb.exponent)),
            significand: 0,
        });
    }
    let sa = pa.significand;
    let sb = pb.significand;
    let exp = pa.exponent + pb.exponent;
    // Reduce trailing zeros if needed to avoid u128 overflow
    while (sa > 0 and sa % 10 == 0) { sa /= 10; exp += 1; }
    while (sb > 0 and sb % 10 == 0) { sb /= 10; exp += 1; }
    const prod = @mulWithOverflow(sa, sb);
    if (prod[1] != 0) {
        while (sa > 1_000_000_000_000_000_000) { sa /= 10; exp += 1; }
        while (sb > 1_000_000_000_000_000_000) { sb /= 10; exp += 1; }
        return try packDecimal128(DecimalParts {
            negative: neg,
            is_nan: false,
            is_inf: false,
            exponent: exp,
            significand: sa * sb,
        });
    }
    return try packDecimal128(DecimalParts {
        negative: neg,
        is_nan: false,
        is_inf: false,
        exponent: exp,
        significand: prod[0],
    });
}

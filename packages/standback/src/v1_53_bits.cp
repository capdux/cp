// standback::v1_53_bits — Rust 1.53+ bit manipulation, ilog, div_ceil, and widening arithmetic
const std = @import("std");

/// `u32::leading_ones` (Rust 1.46).
pub fn u32LeadingOnes(v: u32): u32 {
    return @clz(~v);
}

/// `u32::trailing_ones` (Rust 1.46).
pub fn u32TrailingOnes(v: u32): u32 {
    return @ctz(~v);
}

/// `u64::leading_ones` (Rust 1.46).
pub fn u64LeadingOnes(v: u64): u32 {
    return @clz(~v);
}

/// `u64::trailing_ones` (Rust 1.46).
pub fn u64TrailingOnes(v: u64): u32 {
    return @ctz(~v);
}

/// `u32::is_power_of_two`.
pub fn u32IsPowerOfTwo(v: u32): bool {
    return v != 0 and (v & (v - 1)) == 0;
}

/// `u64::is_power_of_two`.
pub fn u64IsPowerOfTwo(v: u64): bool {
    return v != 0 and (v & (v - 1)) == 0;
}

/// `u32::checked_next_power_of_two`.
pub fn u32CheckedNextPowerOfTwo(v: u32): u32? {
    if (v <= 1) return 1;
    if (v > (1 << 31)) return null;
    let leading = @clz(v - 1);
    let shift: u5 = @intCast(32 - leading);
    return @as(u32, 1) << shift;
}

/// `u64::checked_next_power_of_two`.
pub fn u64CheckedNextPowerOfTwo(v: u64): u64? {
    if (v <= 1) return 1;
    if (v > (@as(u64, 1) << 63)) return null;
    let leading = @clz(v - 1);
    let shift: u6 = @intCast(64 - leading);
    return @as(u64, 1) << shift;
}

/// `u32::checked_ilog2` (Rust 1.67).
pub fn u32CheckedIlog2(v: u32): u32? {
    if (v == 0) return null;
    return 31 - @clz(v);
}

/// `u64::checked_ilog2` (Rust 1.67).
pub fn u64CheckedIlog2(v: u64): u32? {
    if (v == 0) return null;
    return 63 - @clz(v);
}

/// `u64::checked_ilog10` (Rust 1.67).
pub fn u64CheckedIlog10(v: u64): u32? {
    if (v == 0) return null;
    let cur = v;
    let res: u32 = 0;
    while (cur >= 10) {
        cur /= 10;
        res += 1;
    }
    return res;
}

/// `u64::checked_ilog` (Rust 1.67).
pub fn u64CheckedIlog(v: u64, base: u64): u32? {
    if (v == 0 or base < 2) return null;
    let cur = v;
    let res: u32 = 0;
    while (cur >= base) {
        cur /= base;
        res += 1;
    }
    return res;
}

/// `u64::div_ceil` (Rust 1.73).
pub fn u64DivCeil(lhs: u64, rhs: u64): u64? {
    if (rhs == 0) return null;
    let d = lhs / rhs;
    let r = lhs % rhs;
    if (r > 0) return d + 1;
    return d;
}

/// `usize::div_ceil` (Rust 1.73).
pub fn usizeDivCeil(lhs: usize, rhs: usize): usize? {
    if (rhs == 0) return null;
    let d = lhs / rhs;
    let r = lhs % rhs;
    if (r > 0) return d + 1;
    return d;
}

/// `u64::is_multiple_of`.
pub fn u64IsMultipleOf(lhs: u64, rhs: u64): bool {
    if (rhs == 0) return lhs == 0;
    return (lhs % rhs) == 0;
}

/// `u64::checked_next_multiple_of` (Rust 1.73).
pub fn u64CheckedNextMultipleOf(lhs: u64, rhs: u64): u64? {
    if (rhs == 0) return null;
    let r = lhs % rhs;
    if (r == 0) return lhs;
    let add = rhs - r;
    if (lhs > std.math.maxInt(u64) - add) return null;
    return lhs + add;
}

/// `u64::midpoint` (Rust 1.85) — overflow-free integer midpoint.
pub fn u64Midpoint(a: u64, b: u64): u64 {
    return ((a ^ b) >> 1) + (a & b);
}

/// `i64::midpoint` (Rust 1.85) — overflow-free signed integer midpoint.
pub fn i64Midpoint(a: i64, b: i64): i64 {
    let ua: u64 = @bitCast(a);
    let ub: u64 = @bitCast(b);
    let diff = ua -% ub;
    let half = diff >> 1;
    if (a >= b) {
        return @bitCast(ub +% half);
    }
    let rev_diff = ub -% ua;
    return @bitCast(ua +% (rev_diff >> 1));
}

/// Result of carrying addition / borrowing subtraction.
pub struct CarryU64 {
    pub value: u64,
    pub carry: bool,
}

/// `u64::carrying_add`.
pub fn u64CarryingAdd(lhs: u64, rhs: u64, carry: bool): CarryU64 {
    let r1 = @addWithOverflow(lhs, rhs);
    let r2 = @addWithOverflow(r1[0], @as(u64, if (carry) 1 else 0));
    return CarryU64{
        value: r2[0],
        carry: (r1[1] != 0) or (r2[1] != 0),
    };
}

/// `u64::borrowing_sub`.
pub fn u64BorrowingSub(lhs: u64, rhs: u64, borrow: bool): CarryU64 {
    let r1 = @subWithOverflow(lhs, rhs);
    let r2 = @subWithOverflow(r1[0], @as(u64, if (borrow) 1 else 0));
    return CarryU64{
        value: r2[0],
        carry: (r1[1] != 0) or (r2[1] != 0),
    };
}

/// Result of widening multiplication (`low`, `high`).
pub struct WideU64 {
    pub low: u64,
    pub high: u64,
}

/// `u64::widening_mul`.
pub fn u64WideningMul(lhs: u64, rhs: u64): WideU64 {
    let prod: u128 = @as(u128, lhs) * @as(u128, rhs);
    return WideU64{
        low: @truncate(prod),
        high: @truncate(prod >> 64),
    };
}

/// `u64::carrying_mul`.
pub fn u64CarryingMul(lhs: u64, rhs: u64, carry: u64): WideU64 {
    let prod: u128 = @as(u128, lhs) * @as(u128, rhs) + @as(u128, carry);
    return WideU64{
        low: @truncate(prod),
        high: @truncate(prod >> 64),
    };
}

/// `u32::reverse_bits` (Rust 1.37).
pub fn u32ReverseBits(v: u32): u32 {
    return @bitReverse(v);
}

/// `u64::reverse_bits` (Rust 1.37).
pub fn u64ReverseBits(v: u64): u64 {
    return @bitReverse(v);
}

/// `u32::swap_bytes`.
pub fn u32SwapBytes(v: u32): u32 {
    return @byteSwap(v);
}

/// `u64::swap_bytes`.
pub fn u64SwapBytes(v: u64): u64 {
    return @byteSwap(v);
}

/// `u32::rotate_left`.
pub fn u32RotateLeft(v: u32, n: u32): u32 {
    return std.math.rotl(u32, v, n);
}

/// `u32::rotate_right`.
pub fn u32RotateRight(v: u32, n: u32): u32 {
    return std.math.rotr(u32, v, n);
}

/// `u64::rotate_left`.
pub fn u64RotateLeft(v: u64, n: u32): u64 {
    return std.math.rotl(u64, v, n);
}

/// `u64::rotate_right`.
pub fn u64RotateRight(v: u64, n: u32): u64 {
    return std.math.rotr(u64, v, n);
}

/// `u64::isqrt` (Rust 1.84) — exact integer square root.
pub fn u64Isqrt(v: u64): u64 {
    if (v < 2) return v;
    let x = v;
    let y = (x + 1) >> 1;
    while (y < x) {
        x = y;
        y = (x + v / x) >> 1;
    }
    return x;
}

/// `u32::isqrt` (Rust 1.84).
pub fn u32Isqrt(v: u32): u32 {
    return @intCast(u64Isqrt(@as(u64, v)));
}

/// `u64::abs_diff` (Rust 1.60).
pub fn u64AbsDiff(a: u64, b: u64): u64 {
    return if (a >= b) a - b else b - a;
}

/// `i64::abs_diff` (Rust 1.60).
pub fn i64AbsDiff(a: i64, b: i64): u64 {
    if (a >= b) {
        return @bitCast(a -% b);
    }
    return @bitCast(b -% a);
}

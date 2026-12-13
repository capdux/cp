// standback::int_ops — Rust 1.38 - 1.60 integer arithmetic backports (div_euclid, rem_euclid, unsigned_abs, clamp, log2, etc.)
const std = @import("std");

/// Euclidean division for signed 64-bit integers (`i64::div_euclid`, Rust 1.38).
pub fn divEuclidI64(lhs: i64, rhs: i64): i64 {
    const q = @divTrunc(lhs, rhs);
    const r = @rem(lhs, rhs);
    if (r < 0) {
        return if (rhs > 0) q - 1 else q + 1;
    }
    return q;
}

/// Euclidean remainder for signed 64-bit integers (`i64::rem_euclid`, Rust 1.38).
/// Always returns a non-negative value in `0..|rhs|`.
pub fn remEuclidI64(lhs: i64, rhs: i64): i64 {
    const r = @rem(lhs, rhs);
    if (r < 0) {
        return if (rhs < 0) r - rhs else r + rhs;
    }
    return r;
}

/// Euclidean division for signed 32-bit integers (`i32::div_euclid`, Rust 1.38).
pub fn divEuclidI32(lhs: i32, rhs: i32): i32 {
    const q = @divTrunc(lhs, rhs);
    const r = @rem(lhs, rhs);
    if (r < 0) {
        return if (rhs > 0) q - 1 else q + 1;
    }
    return q;
}

/// Euclidean remainder for signed 32-bit integers (`i32::rem_euclid`, Rust 1.38).
pub fn remEuclidI32(lhs: i32, rhs: i32): i32 {
    const r = @rem(lhs, rhs);
    if (r < 0) {
        return if (rhs < 0) r - rhs else r + rhs;
    }
    return r;
}

/// Compute `|val|` as `u64` without overflowing on `i64::MIN` (`i64::unsigned_abs`, Rust 1.51).
pub fn unsignedAbsI64(val: i64): u64 {
    if (val >= 0) return @intCast(val);
    if (val == std.math.minInt(i64)) return @as(u64, std.math.maxInt(i64)) + 1;
    return @intCast(-val);
}

/// Compute `|val|` as `u32` without overflowing on `i32::MIN` (`i32::unsigned_abs`, Rust 1.51).
pub fn unsignedAbsI32(val: i32): u32 {
    if (val >= 0) return @intCast(val);
    if (val == std.math.minInt(i32)) return @as(u32, std.math.maxInt(i32)) + 1;
    return @intCast(-val);
}

/// Saturating negation for `i64` (`i64::saturating_neg`, Rust 1.45).
pub fn saturatingNegI64(val: i64): i64 {
    if (val == std.math.minInt(i64)) return std.math.maxInt(i64);
    return -val;
}

/// Saturating absolute value for `i64` (`i64::saturating_abs`, Rust 1.45).
pub fn saturatingAbsI64(val: i64): i64 {
    if (val >= 0) return val;
    return saturatingNegI64(val);
}

/// Clamp an `i64` to `[min_v, max_v]` (`Ord::clamp`, Rust 1.50).
pub fn clampI64(val: i64, min_v: i64, max_v: i64): i64 {
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

/// Clamp a `u64` to `[min_v, max_v]`.
pub fn clampU64(val: u64, min_v: u64, max_v: u64): u64 {
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

/// Unsigned absolute difference `|a - b|` (`u64::abs_diff`, Rust 1.60).
pub fn absDiffU64(a: u64, b: u64): u64 {
    return if (a >= b) a - b else b - a;
}

/// Signed absolute difference `|a - b|` returning `u64` without overflow (`i64::abs_diff`, Rust 1.60).
pub fn absDiffI64(a: i64, b: i64): u64 {
    if (a >= b) {
        if (b >= 0 or a < 0) return @intCast(a - b);
        return unsignedAbsI64(a) + unsignedAbsI64(b);
    }
    if (a >= 0 or b < 0) return @intCast(b - a);
    return unsignedAbsI64(b) + unsignedAbsI64(a);
}

/// Integer floor `log2(val)` returning `null` if `val == 0` (`u64::checked_ilog2`).
pub fn checkedIlog2U64(val: u64): u32? {
    if (val == 0) return null;
    return @as(u32, 63) - @as(u32, @clz(val));
}

/// Integer floor `log10(val)` returning `null` if `val == 0` (`u64::checked_ilog10`).
pub fn checkedIlog10U64(val: u64): u32? {
    if (val == 0) return null;
    let v = val;
    let count: u32 = 0;
    while (v >= 10) : (count += 1) {
        v /= 10;
    }
    return count;
}

/// Ceiling division `ceil(lhs / rhs)` for `u64` (`u64::div_ceil`).
pub fn divCeilU64(lhs: u64, rhs: u64): u64 {
    if (rhs == 0) return 0;
    const q = lhs / rhs;
    const r = lhs % rhs;
    return if (r > 0) q + 1 else q;
}

/// Next multiple of `rhs` greater than or equal to `lhs` (`u64::next_multiple_of`).
pub fn nextMultipleOfU64(lhs: u64, rhs: u64): u64 {
    if (rhs == 0) return 0;
    const r = lhs % rhs;
    return if (r == 0) lhs else lhs + (rhs - r);
}

/// Check if `lhs` is an exact multiple of `rhs` (`u64::is_multiple_of`).
pub fn isMultipleOfU64(lhs: u64, rhs: u64): bool {
    if (rhs == 0) return lhs == 0;
    return (lhs % rhs) == 0;
}

/// Overflow-free midpoint `(a + b) / 2` for `u64` (`u64::midpoint`).
pub fn midpointU64(a: u64, b: u64): u64 {
    return (a & b) + ((a ^ b) >> 1);
}

/// Checked power-of-two check (`u64::is_power_of_two`).
pub fn isPowerOfTwoU64(val: u64): bool {
    return val != 0 and (val & (val - 1)) == 0;
}

/// Smallest power of two `>= val`, or `null` on overflow (`u64::checked_next_power_of_two`, Rust 1.45).
pub fn checkedNextPowerOfTwoU64(val: u64): u64? {
    if (val <= 1) return 1;
    if (val > (@as(u64, 1) << 63)) return null;
    const lead: u6 = @intCast(@clz(val - 1));
    const shift: u6 = @intCast(64 - @as(u7, lead));
    return @as(u64, 1) << shift;
}

/// Number of leading ones (`u64::leading_ones`, Rust 1.46).
pub fn leadingOnesU64(val: u64): u32 {
    return @as(u32, @clz(~val));
}

/// Number of trailing ones (`u64::trailing_ones`, Rust 1.46).
pub fn trailingOnesU64(val: u64): u32 {
    return @as(u32, @ctz(~val));
}

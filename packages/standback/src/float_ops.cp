// standback::float_ops — Rust 1.38 - 1.60 floating-point backports (clamp, total_cmp, rem_euclid, copysign, next_up/down)
const std = @import("std");

/// Ordering result returned by `totalCmpF64` / `totalCmpF32` (`core::cmp::Ordering`).
pub const FloatOrdering = enum(i8) {
    Less = -1,
    Equal = 0,
    Greater = 1,
};

/// Clamp an `f64` to `[min_v, max_v]` (`f64::clamp`, Rust 1.50).
pub fn clampF64(val: f64, min_v: f64, max_v: f64): f64 {
    if (std.math.isNan(val)) return val;
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

/// Clamp an `f32` to `[min_v, max_v]` (`f32::clamp`, Rust 1.50).
pub fn clampF32(val: f32, min_v: f32, max_v: f32): f32 {
    if (std.math.isNan(val)) return val;
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

/// IEEE 754 `totalOrder` comparison for `f64` (`f64::total_cmp`, Rust 1.62).
/// Orders `-NaN < -Inf < ... < -0.0 < +0.0 < ... < +Inf < +NaN`.
pub fn totalCmpF64(a: f64, b: f64): FloatOrdering {
    let left: i64 = @bitCast(a);
    let right: i64 = @bitCast(b);
    const left_mask: i64 = @bitCast(@as(u64, @bitCast(left >> 63)) >> 1);
    const right_mask: i64 = @bitCast(@as(u64, @bitCast(right >> 63)) >> 1);
    left ^= left_mask;
    right ^= right_mask;
    if (left < right) return .Less;
    if (left > right) return .Greater;
    return .Equal;
}

/// IEEE 754 `totalOrder` comparison for `f32` (`f32::total_cmp`).
pub fn totalCmpF32(a: f32, b: f32): FloatOrdering {
    let left: i32 = @bitCast(a);
    let right: i32 = @bitCast(b);
    const left_mask: i32 = @bitCast(@as(u32, @bitCast(left >> 31)) >> 1);
    const right_mask: i32 = @bitCast(@as(u32, @bitCast(right >> 31)) >> 1);
    left ^= left_mask;
    right ^= right_mask;
    if (left < right) return .Less;
    if (left > right) return .Greater;
    return .Equal;
}

/// Euclidean remainder for `f64` (`f64::rem_euclid`, Rust 1.38).
pub fn remEuclidF64(lhs: f64, rhs: f64): f64 {
    const r = @rem(lhs, rhs);
    if (r < 0.0) {
        return r + @abs(rhs);
    }
    return r;
}

/// Euclidean division for `f64` (`f64::div_euclid`, Rust 1.38).
pub fn divEuclidF64(lhs: f64, rhs: f64): f64 {
    const q = @trunc(lhs / rhs);
    if (@rem(lhs, rhs) < 0.0) {
        return if (rhs > 0.0) q - 1.0 else q + 1.0;
    }
    return q;
}

/// Copy sign bit from `sign` onto magnitude of `mag` (`f64::copysign`, Rust 1.35).
pub fn copysignF64(mag: f64, sign: f64): f64 {
    const mag_bits: u64 = @bitCast(mag);
    const sign_bits: u64 = @bitCast(sign);
    const res: u64 = (mag_bits & 0x7FFF_FFFF_FFFF_FFFF) | (sign_bits & 0x8000_0000_0000_0000);
    return @bitCast(res);
}

/// Check if an `f64` is a subnormal (denormalized) number (`f64::is_subnormal`).
pub fn isSubnormalF64(val: f64): bool {
    const bits: u64 = @bitCast(val);
    const exp = (bits >> 52) & 0x7FF;
    const mant = bits & 0x000F_FFFF_FFFF_FFFF;
    return exp == 0 and mant != 0;
}

/// Return the least `f64` strictly greater than `val` (`f64::next_up`).
pub fn nextUpF64(val: f64): f64 {
    if (std.math.isNan(val)) return val;
    if (val == std.math.inf(f64)) return val;
    if (val == 0.0) return @bitCast(@as(u64, 1));
    const bits: u64 = @bitCast(val);
    const next_bits = if (val > 0.0) bits + 1 else bits - 1;
    return @bitCast(next_bits);
}

/// Return the greatest `f64` strictly less than `val` (`f64::next_down`).
pub fn nextDownF64(val: f64): f64 {
    if (std.math.isNan(val)) return val;
    if (val == -std.math.inf(f64)) return val;
    if (val == 0.0) return @bitCast(@as(u64, 0x8000_0000_0000_0001));
    const bits: u64 = @bitCast(val);
    const next_bits = if (val > 0.0) bits - 1 else bits + 1;
    return @bitCast(next_bits);
}

/// Convert radians to degrees (`f64::to_degrees`).
pub fn toDegreesF64(rad: f64): f64 {
    return rad * (180.0 / std.math.pi);
}

/// Convert degrees to radians (`f64::to_radians`).
pub fn toRadiansF64(deg: f64): f64 {
    return deg * (std.math.pi / 180.0);
}

/// Linear interpolation `a + t * (b - a)`.
pub fn lerpF64(a: f64, b: f64, t: f64): f64 {
    return a + t * (b - a);
}

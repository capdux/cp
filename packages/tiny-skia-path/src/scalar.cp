// Ported 1:1 from tiny-skia-path@0.12.0 `src/scalar.rs`
const std = @import("std");
import { f32As2sCompliment, boundF32 } from "./floating_point.cp";

pub const SCALAR_MAX: f32 = 3.402823466e+38;
pub const SCALAR_NEARLY_ZERO: f32 = 1.0 / 4096.0;
pub const SCALAR_ROOT_2_OVER_2: f32 = 0.707106781;

pub fn half(x: f32): f32 {
    return x * 0.5;
}

pub fn ave(a: f32, b: f32): f32 {
    return (a + b) * 0.5;
}

pub fn sqr(x: f32): f32 {
    return x * x;
}

pub fn invert(x: f32): f32 {
    return 1.0 / x;
}

/// Non-panicking clamp matching `SkTPin` (returns `max_v` for NaN/inf).
pub fn bound(x: f32, min_v: f32, max_v: f32): f32 {
    return boundF32(x, min_v, max_v);
}

pub fn isNearlyEqual(a: f32, b: f32): bool {
    return @abs(a - b) <= SCALAR_NEARLY_ZERO;
}

pub fn isNearlyEqualWithinTolerance(a: f32, b: f32, tolerance: f32): bool {
    return @abs(a - b) <= tolerance;
}

pub fn isNearlyZero(x: f32): bool {
    return isNearlyZeroWithinTolerance(x, SCALAR_NEARLY_ZERO);
}

pub fn isNearlyZeroWithinTolerance(x: f32, tolerance: f32): bool {
    return @abs(x) <= tolerance;
}

/// ULP-based float equality from SkPathOpsTypes.
pub fn almostDequalUlps(a: f32, b: f32): bool {
    const ULPS_EPSILON: i32 = 16;
    const a_bits = f32As2sCompliment(a);
    const b_bits = f32As2sCompliment(b);
    return a_bits < b_bits + ULPS_EPSILON && b_bits < a_bits + ULPS_EPSILON;
}

/// IEEE-754 min matching Rust `f32::min` (returns the other operand if one is NaN).
pub fn f32Min(a: f32, b: f32): f32 {
    if (std.math.isNan(a)) { return b; }
    if (std.math.isNan(b)) { return a; }
    return if (a < b) a else b;
}

/// IEEE-754 max matching Rust `f32::max` (returns the other operand if one is NaN).
pub fn f32Max(a: f32, b: f32): f32 {
    if (std.math.isNan(a)) { return b; }
    if (std.math.isNan(b)) { return a; }
    return if (a > b) a else b;
}

/// Convert degrees to radians (`f32::to_radians`).
pub fn toRadians(deg: f32): f32 {
    return deg * (std.math.pi / 180.0);
}

/// Check if `x` is finite (neither NaN nor +/-inf).
pub fn isFinite(x: f32): bool {
    return std.math.isFinite(x);
}

/// Check if `x: f64` is finite.
pub fn isFiniteF64(x: f64): bool {
    return std.math.isFinite(x);
}

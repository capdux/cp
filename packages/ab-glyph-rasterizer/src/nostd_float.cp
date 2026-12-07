// Basic required float operations (mirrors `src/nostd_float.rs`).

const std = @import("std");

/// Basic required float operations trait.
pub trait FloatExt {
    fn floor(): f32;
    fn ceil(): f32;
    fn sqrt(): f32;
    fn abs(): f32;
}

/// Returns the largest integer less than or equal to `v`.
pub fn floorF32(v: f32): f32 {
    return @floor(v);
}

/// Returns the smallest integer greater than or equal to `v`.
pub fn ceilF32(v: f32): f32 {
    return @ceil(v);
}

/// Returns the square root of `v`.
pub fn sqrtF32(v: f32): f32 {
    return @sqrt(v);
}

/// Returns the absolute value of `v`.
pub fn absF32(v: f32): f32 {
    return @abs(v);
}

/// Machine epsilon for `f32` (matches Rust `f32::EPSILON`).
pub const F32_EPSILON: f32 = std.math.floatEps(f32);

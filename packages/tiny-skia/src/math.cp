// Ported 1:1 from tiny-skia@0.12.0 `src/math.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");

/// An integer length that is guaranteed to be > 0.
pub type LengthU32 = u32;

pub const LENGTH_U32_ONE: LengthU32 = 1;

/// Arithmetic-safe left shift on i32 (wrapping via u32, matching Rust `((value as u32) << shift) as i32`).
pub fn leftShift(value: i32, shift: u5): i32 {
    const u: u32 = @bitCast(value);
    const shifted: u32 = u << shift;
    return @bitCast(shifted);
}

/// Arithmetic-safe left shift on i64 (wrapping via u64).
pub fn leftShift64(value: i64, shift: u6): i64 {
    const u: u64 = @bitCast(value);
    const shifted: u64 = u << shift;
    return @bitCast(shifted);
}

/// Clamps `value` to `[min_val, max_val]` for i32.
pub fn boundI32(min_val: i32, value: i32, max_val: i32): i32 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Clamps `value` to `[min_val, max_val]` for i64.
pub fn boundI64(min_val: i64, value: i64, max_val: i64): i64 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Clamps `value` to `[min_val, max_val]` for usize.
pub fn boundUsize(min_val: usize, value: usize, max_val: usize): usize {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Clamps `value` to `[min_val, max_val]` for u32.
pub fn boundU32(min_val: u32, value: u32, max_val: u32): u32 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Clamps `value` to `[min_val, max_val]` for f32.
pub fn boundF32(min_val: f32, value: f32, max_val: f32): f32 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Fast approximate `x^y` used by Skia for gamma expansion/compression.
/// Skia cites http://www.machinedlearnings.com/2011/06/fast-approximate-logarithm-exponential.html
pub fn approxPowf(x_in: f32, y: f32): f32 {
    if (x_in == 0.0 || x_in == 1.0) {
        return x_in;
    }

    const x_bits: u32 = @bitCast(x_in);
    const e: f32 = @as(f32, @floatFromInt(x_bits)) * (1.0 / @as(f32, @floatFromInt(@as(u32, 1) << 23)));
    const m_bits: u32 = (x_bits & 0x007fffff) | 0x3f000000;
    const m: f32 = @bitCast(m_bits);

    const log2_x: f32 = e - 124.225514990 - 1.498030302 * m - 1.725879990 / (0.3520887068 + m);
    const x: f32 = log2_x * y;
    const f: f32 = x - @floor(x);

    let a: f32 = x + 121.274057500;
    a -= f * 1.490129070;
    a += 27.728023300 / (4.84252568 - f);
    a *= @as(f32, @floatFromInt(@as(u32, 1) << 23));

    const inf_bits: u32 = @bitCast(std.math.inf(f32));
    if (a < @as(f32, @floatFromInt(inf_bits))) {
        if (a > 0.0) {
            const rounded: u32 = @intFromFloat(@round(a));
            return @bitCast(rounded);
        } else {
            return 0.0;
        }
    } else {
        return std.math.inf(f32);
    }
}

/// Saturating conversion from f32 to i32 (matches Rust `as i32` / `SaturateCast`).
pub fn saturateI32FromF32(v: f32): i32 {
    if (std.math.isNan(v)) return 0;
    if (v >= 2147483647.0) return std.math.maxInt(i32);
    if (v <= -2147483648.0) return std.math.minInt(i32);
    return @intFromFloat(v);
}

/// Saturating conversion from f32 to u32.
pub fn saturateU32FromF32(v: f32): u32 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 4294967295.0) return std.math.maxInt(u32);
    return @intFromFloat(v);
}

/// Saturating conversion from f32 to u8.
pub fn saturateU8FromF32(v: f32): u8 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(v);
}

/// Saturating conversion from f64 to u8.
pub fn saturateU8FromF64(v: f64): u8 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(v);
}

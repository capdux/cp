// sRGB / Linear gamma transfer functions for ecolor (crates.io/ecolor@0.38.0)
// Mirrors upstream `ecolor/src/lib.rs` transfer functions.

const std = @import("std");

/// Clamping saturating round from f32 to u8 (`(r + 0.5)` clamped to [0, 255]).
pub fn fastRound(r: f32): u8 {
    if (r <= 0.0) return 0;
    if (r >= 254.5) return 255;
    return @intFromFloat(r + 0.5);
}

/// Compute `val * (frac / 255)` with integer fixed-point rounding.
pub fn mulFracRound(val: u8, frac: u8): u8 {
    const p: u16 = @as(u16, val) * @as(u16, frac) + 128;
    return @intCast((p + (p >> 8)) >> 8);
}

/// Linear interpolation between `a` and `b` by `t`.
pub fn lerpF32(a: f32, b: f32, t: f32): f32 {
    return a + (b - a) * t;
}

/// Clamps `x` to `[lo, hi]`.
pub fn clampF32(x: f32, lo: f32, hi: f32): f32 {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

/// Fractional part of `x` (matching Rust `f32::fract`: `x - trunc(x)`).
pub fn fractF32(x: f32): f32 {
    return x - @trunc(x);
}

/// gamma [0, 255] -> linear [0, 1].
pub fn linearF32FromGammaU8(s: u8): f32 {
    if (s <= 10) {
        return @as(f32, @floatFromInt(s)) / 3294.6;
    }
    return std.math.pow(f32, (@as(f32, @floatFromInt(s)) + 14.025) / 269.025, 2.4);
}

/// linear [0, 255] -> linear [0, 1]. Useful for alpha channel.
pub fn linearF32FromLinearU8(a: u8): f32 {
    return @as(f32, @floatFromInt(a)) / 255.0;
}

/// linear [0, 1] -> gamma [0, 255] (clamped).
pub fn gammaU8FromLinearF32(l: f32): u8 {
    if (l <= 0.0) {
        return 0;
    } else if (l <= 0.0031308) {
        return fastRound(3294.6 * l);
    } else if (l <= 1.0) {
        return fastRound(269.025 * std.math.pow(f32, l, 1.0 / 2.4) - 14.025);
    } else {
        return 255;
    }
}

/// linear [0, 1] -> linear [0, 255] (clamped). Useful for alpha channel.
pub fn linearU8FromLinearF32(a: f32): u8 {
    return fastRound(a * 255.0);
}

/// gamma [0, 1] -> linear [0, 1] (not clamped; symmetric for negative values).
pub fn linearFromGamma(gamma: f32): f32 {
    if (gamma < 0.0) {
        return -linearFromGamma(-gamma);
    } else if (gamma <= 0.04045) {
        return gamma / 12.92;
    } else {
        return std.math.pow(f32, (gamma + 0.055) / 1.055, 2.4);
    }
}

/// linear [0, 1] -> gamma [0, 1] (not clamped; symmetric for negative values).
pub fn gammaFromLinear(linear: f32): f32 {
    if (linear < 0.0) {
        return -gammaFromLinear(-linear);
    } else if (linear <= 0.0031308) {
        return 12.92 * linear;
    } else {
        return 1.055 * std.math.pow(f32, linear, 1.0 / 2.4) - 0.055;
    }
}

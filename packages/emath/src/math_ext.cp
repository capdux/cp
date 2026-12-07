// packages/emath/src/math_ext.cp — Core emath scalar math utilities (lerp, remap, remapClamp, inverseLerp, almostEqual, formatting, angle normalization)
const std = @import("std");

/// Linear interpolation between `start` and `end` by factor `t`.
pub fn lerpF32(start: f32, end: f32, t: f32): f32 {
    return (1.0 - t) * start + t * end;
}

/// Linear interpolation between `start` and `end` (f64).
pub fn lerpF64(start: f64, end: f64, t: f64): f64 {
    return (1.0 - t) * start + t * end;
}

/// Fast midpoint of two f32 values.
pub fn fastMidpointF32(a: f32, b: f32): f32 {
    return a + 0.5 * (b - a);
}

/// Fast midpoint of two f64 values.
pub fn fastMidpointF64(a: f64, b: f64): f64 {
    return a + 0.5 * (b - a);
}

/// Inverse linear interpolation: returns `t` such that `lerp(min, max, t) == value`, or `null` if `min == max`.
pub fn inverseLerpF32(min_v: f32, max_v: f32, value: f32): f32? {
    if (min_v == max_v) return null;
    return (value - min_v) / (max_v - min_v);
}

/// Inverse linear interpolation for `f64`.
pub fn inverseLerpF64(min_v: f64, max_v: f64, value: f64): f64? {
    if (min_v == max_v) return null;
    return (value - min_v) / (max_v - min_v);
}

/// Linearly remap `x` from `[from_min, from_max]` to `[to_min, to_max]` (`emath::remap`).
pub fn remapF32(x: f32, from_min: f32, from_max: f32, to_min: f32, to_max: f32): f32 {
    const t = (x - from_min) / (from_max - from_min);
    return lerpF32(to_min, to_max, t);
}

/// Linearly remap `x` (f64).
pub fn remapF64(x: f64, from_min: f64, from_max: f64, to_min: f64, to_max: f64): f64 {
    const t = (x - from_min) / (from_max - from_min);
    return lerpF64(to_min, to_max, t);
}

/// Like `remapF32`, but clamps `x` to the input range before mapping (`emath::remap_clamp`).
pub fn remapClampF32(x: f32, from_min: f32, from_max: f32, to_min: f32, to_max: f32): f32 {
    if (from_max < from_min) {
        return remapClampF32(x, from_max, from_min, to_max, to_min);
    }
    if (x <= from_min) return to_min;
    if (from_max <= x) return to_max;
    const t = (x - from_min) / (from_max - from_min);
    if (t <= 0.0) return to_min;
    if (t >= 1.0) return to_max;
    return lerpF32(to_min, to_max, t);
}

/// Like `remapF64`, but clamps `x` to the input range before mapping.
pub fn remapClampF64(x: f64, from_min: f64, from_max: f64, to_min: f64, to_max: f64): f64 {
    if (from_max < from_min) {
        return remapClampF64(x, from_max, from_min, to_max, to_min);
    }
    if (x <= from_min) return to_min;
    if (from_max <= x) return to_max;
    const t = (x - from_min) / (from_max - from_min);
    if (t <= 0.0) return to_min;
    if (t >= 1.0) return to_max;
    return lerpF64(to_min, to_max, t);
}

/// Round `value` to `decimal_places` digits after the decimal point.
pub fn roundToDecimals(value: f64, decimal_places: usize): f64 {
    const clamped: f64 = @floatFromInt(if (decimal_places > 15) 15 else decimal_places);
    const factor = std.math.pow(f64, 10.0, clamped);
    return @round(value * factor) / factor;
}

/// Format `value` with decimals clamped to `[min_decimals, max_decimals]` into `out_buf`.
pub fn formatWithDecimalsInRange(
    value: f64,
    min_decimals: usize,
    max_decimals: usize,
    out_buf: []u8,
): []const u8 {
    if (std.math.isNan(value)) {
        return std.fmt.bufPrint(out_buf, "NaN", .{}) catch "";
    }
    if (std.math.isInf(value)) {
        return std.fmt.bufPrint(out_buf, "{s}", .{if (value < 0.0) "-inf" else "inf"}) catch "";
    }
    const max_d = if (max_decimals > 12) 12 else max_decimals;
    const min_d = if (min_decimals > max_d) max_d else min_decimals;
    const rounded = roundToDecimals(value, max_d);
    const clean = if (rounded == 0.0) 0.0 else rounded;

    let tmp: [64]u8 = undefined;
    const raw = switch (max_d) {
        0 => std.fmt.bufPrint(tmp[0..64], "{d:.0}", .{clean}) catch "",
        1 => std.fmt.bufPrint(tmp[0..64], "{d:.1}", .{clean}) catch "",
        2 => std.fmt.bufPrint(tmp[0..64], "{d:.2}", .{clean}) catch "",
        3 => std.fmt.bufPrint(tmp[0..64], "{d:.3}", .{clean}) catch "",
        4 => std.fmt.bufPrint(tmp[0..64], "{d:.4}", .{clean}) catch "",
        5 => std.fmt.bufPrint(tmp[0..64], "{d:.5}", .{clean}) catch "",
        6 => std.fmt.bufPrint(tmp[0..64], "{d:.6}", .{clean}) catch "",
        else => std.fmt.bufPrint(tmp[0..64], "{d:.8}", .{clean}) catch "",
    };

    let end = raw.len;
    let dot_idx: usize? = null;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '.') {
            dot_idx = i;
            break;
        }
        i += 1;
    }

    if (di := dot_idx) {
        while (end > di + 1 + min_d and raw[end - 1] == '0') {
            end -= 1;
        }
        if (min_d == 0 and end == di + 1) {
            end = di;
        }
    }

    const copy_len = if (end < out_buf.len) end else out_buf.len;
    let k: usize = 0;
    while (k < copy_len) {
        out_buf[k] = raw[k];
        k += 1;
    }
    return out_buf[0..copy_len];
}

/// Format `value` with at least `decimals` digits after the decimal point.
pub fn formatWithMinimumDecimals(value: f64, decimals: usize, out_buf: []u8): []const u8 {
    return formatWithDecimalsInRange(value, decimals, if (decimals > 6) decimals else 6, out_buf);
}

/// Returns true if `a` and `b` are within `epsilon` (relative or absolute, matching `emath::almost_equal`).
pub fn almostEqual(a: f32, b: f32, epsilon: f32): bool {
    if (a == b) return true;
    const abs_a = @abs(a);
    const abs_b = @abs(b);
    const diff = @abs(a - b);
    const max_abs = if (abs_a > abs_b) abs_a else abs_b;
    return diff <= epsilon or diff <= epsilon * max_abs;
}

/// Returns true if `a` and `b` (f64) are within `epsilon`.
pub fn almostEqualF64(a: f64, b: f64, epsilon: f64): bool {
    if (a == b) return true;
    const abs_a = @abs(a);
    const abs_b = @abs(b);
    const diff = @abs(a - b);
    const max_abs = if (abs_a > abs_b) abs_a else abs_b;
    return diff <= epsilon or diff <= epsilon * max_abs;
}

/// Wrap an angle (in radians) into `[-PI, PI]` (`emath::normalized_angle`).
pub fn normalizedAngle(angle_in: f32): f32 {
    const tau: f32 = std.math.tau;
    const pi: f32 = std.math.pi;
    let angle = @rem(angle_in, tau);
    if (angle > pi) {
        angle -= tau;
    } else if (angle < -pi) {
        angle += tau;
    }
    return angle;
}

/// Exponential smoothing factor for frame-rate independent damping (`emath::exponential_smooth_factor`).
pub fn exponentialSmoothFactor(
    aggressiveness: f32,
    exponent: f32,
    dt: f32,
): f32 {
    return 1.0 - std.math.pow(f32, aggressiveness, dt * exponent);
}

/// Compute an interpolation factor from a target time constant and frame delta time.
pub fn interpolationFactor(
    start: f32,
    end: f32,
    current_value: f32,
    dt: f32,
): f32 {
    const dist = @abs(end - start);
    if (dist <= 0.0) return 1.0;
    const remaining = @abs(end - current_value);
    const step = dt;
    if (remaining <= step) return 1.0;
    return clampF32(step / remaining, 0.0, 1.0);
}

/// Smoothstep cubic ease-in-ease-out (`3t^2 - 2t^3`), clamped to `[0, 1]`.
pub fn easeInEaseOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return (3.0 - 2.0 * t) * t * t;
}

/// Clamp `f32` to `[lo, hi]`.
pub fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Clamp `f64` to `[lo, hi]`.
pub fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// `NumExt::at_least` for `f32`.
pub fn atLeastF32(v: f32, min_v: f32): f32 {
    return if (v < min_v) min_v else v;
}

/// `NumExt::at_most` for `f32`.
pub fn atMostF32(v: f32, max_v: f32): f32 {
    return if (v > max_v) max_v else v;
}

/// `NumExt::round_to_pixels` for `f32`.
pub fn roundToPixelsF32(v: f32, pixels_per_point: f32): f32 {
    return @round(v * pixels_per_point) / pixels_per_point;
}

/// `NumExt::floor_to_pixels` for `f32`.
pub fn floorToPixelsF32(v: f32, pixels_per_point: f32): f32 {
    return @floor(v * pixels_per_point) / pixels_per_point;
}

/// `NumExt::ceil_to_pixels` for `f32`.
pub fn ceilToPixelsF32(v: f32, pixels_per_point: f32): f32 {
    return @ceil(v * pixels_per_point) / pixels_per_point;
}

/// Fast rounding helper (`emath::fast_round`).
pub fn fastRound(v: f32): f32 {
    return @round(v);
}

/// Square of a float (`x * x`).
pub fn sqrF32(x: f32): f32 {
    return x * x;
}

/// Square of an f64 (`x * x`).
pub fn sqrF64(x: f64): f64 {
    return x * x;
}

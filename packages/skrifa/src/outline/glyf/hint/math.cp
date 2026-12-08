// Fixed-point math helpers matching FreeType's TrueType hinting arithmetic.
//
// Ported from `skrifa::outline::glyf::hint::math` (crates.io/skrifa@0.50.0).

const std = @import("std");

// ============================================================================
// Fixed-Point 26.6 / 16.16 / 2.14 Math Primitives
// ============================================================================

/// Computes `round((a * b) / c)` with 64-bit intermediate precision, matching
/// FreeType's `FT_MulDiv`. Returns `0` if `c == 0`.
pub fn mulDiv(a: i32, b: i32, c: i32): i32 {
    if (c == 0) return 0;
    let sign: i64 = 1;
    let ua: i64 = @as(i64, a);
    let ub: i64 = @as(i64, b);
    let uc: i64 = @as(i64, c);
    if (ua < 0) {
        ua = -ua;
        sign = -sign;
    }
    if (ub < 0) {
        ub = -ub;
        sign = -sign;
    }
    if (uc < 0) {
        uc = -uc;
        sign = -sign;
    }
    const num: i64 = ua * ub + @divTrunc(uc, 2);
    const q: i64 = @divTrunc(num, uc);
    const res: i64 = if (sign < 0) -q else q;
    return @intCast(std.math.clamp(res, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Computes `round((a * b) / 64)` for two `F26Dot6` values (TrueType `MUL` opcode).
pub fn mul26Dot6(a: i32, b: i32): i32 {
    const prod: i64 = @as(i64, a) * @as(i64, b);
    const rounded: i64 = if (prod >= 0) @divTrunc(prod + 32, 64) else @divTrunc(prod - 32, 64);
    return @intCast(std.math.clamp(rounded, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Computes `round((a * 64) / b)` for two `F26Dot6` values (TrueType `DIV` opcode).
pub fn div26Dot6(a: i32, b: i32): i32 {
    return mulDiv(a, 64, b);
}

/// Computes `round((a * b) / 65536)` for `16.16 Fixed` multiplication (`FT_MulFix`).
pub fn mulFix(a: i32, b: i32): i32 {
    const prod: i64 = @as(i64, a) * @as(i64, b);
    const rounded: i64 = if (prod >= 0) @divTrunc(prod + 0x8000, 0x10000) else @divTrunc(prod - 0x8000, 0x10000);
    return @intCast(std.math.clamp(rounded, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Computes `round((a * b) / 16384)` for multiplying a value by an `F2Dot14` unit vector component.
pub fn mulF2Dot14(a: i32, f2d14: i32): i32 {
    const prod: i64 = @as(i64, a) * @as(i64, f2d14);
    const rounded: i64 = if (prod >= 0) @divTrunc(prod + 0x2000, 0x4000) else @divTrunc(prod - 0x2000, 0x4000);
    return @intCast(std.math.clamp(rounded, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Computes the 2D dot product `(ax * bx + ay * by) / 16384` where `(bx, by)` is an `F2Dot14` unit vector.
pub fn dotProduct14(ax: i32, ay: i32, bx: i32, by: i32): i32 {
    const sum: i64 = @as(i64, ax) * @as(i64, bx) + @as(i64, ay) * @as(i64, by);
    const rounded: i64 = if (sum >= 0) @divTrunc(sum + 0x2000, 0x4000) else @divTrunc(sum - 0x2000, 0x4000);
    return @intCast(std.math.clamp(rounded, std.math.minInt(i32), std.math.maxInt(i32)));
}

/// Computes the Euclidean length `sqrt(dx^2 + dy^2)` of an integer vector.
pub fn vectorLength(dx: i32, dy: i32): i32 {
    const x: f64 = @floatFromInt(dx);
    const y: f64 = @floatFromInt(dy);
    const len = @sqrt(x * x + y * y);
    return @intFromFloat(@round(len));
}

/// Normalizes a 2D vector `(dx, dy)` to an `F2Dot14` unit vector (magnitude `0x4000 = 16384`).
/// If both `dx == 0` and `dy == 0`, returns the X-axis unit vector `(0x4000, 0)`.
pub fn normalizeVector14(dx: i32, dy: i32): [2]i32 {
    if (dx == 0 and dy == 0) {
        return .{ 0x4000, 0 };
    }
    if (dy == 0) {
        return .{ if (dx > 0) 0x4000 else -0x4000, 0 };
    }
    if (dx == 0) {
        return .{ 0, if (dy > 0) 0x4000 else -0x4000 };
    }
    const fx: f64 = @floatFromInt(dx);
    const fy: f64 = @floatFromInt(dy);
    const len = @sqrt(fx * fx + fy * fy);
    const nx: i32 = @intFromFloat(@round((fx / len) * 16384.0));
    const ny: i32 = @intFromFloat(@round((fy / len) * 16384.0));
    return .{ nx, ny };
}

/// Floor of an `F26Dot6` value to the nearest multiple of 64 (`FLOOR` opcode).
pub fn floor26Dot6(val: i32): i32 {
    return val & ~@as(i32, 63);
}

/// Ceiling of an `F26Dot6` value to the nearest multiple of 64 (`CEILING` opcode).
pub fn ceil26Dot6(val: i32): i32 {
    return (val +% 63) & ~@as(i32, 63);
}

/// Rounds an `F26Dot6` value to the nearest multiple of 64 (away from zero on ties).
pub fn round26Dot6(val: i32): i32 {
    if (val >= 0) {
        return (val +% 32) & ~@as(i32, 63);
    }
    return -(((-val) +% 32) & ~@as(i32, 63));
}

/// Computes `abs(val)` safely without overflowing `minInt(i32)`.
pub fn absI32(val: i32): i32 {
    if (val == std.math.minInt(i32)) return std.math.maxInt(i32);
    return if (val < 0) -val else val;
}

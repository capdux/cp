// Portable 8-lane SIMD approximations of log(), exp(), and powf() for f32 vectors.
//
// Transliterated from AVX2 math functions by Giovanni Garberoglio (2012) and
// Julien Pommier's SSE math library (2007), adapted to portable `@Vector(8, f32)`
// matching `crates.io/lab@0.11.0/src/simd/math.rs`.

const std = @import("std");

/// 8-lane single-precision floating-point SIMD vector.
pub const Vec8f = @Vector(8, f32);

/// 8-lane signed 32-bit integer SIMD vector.
pub const Vec8i = @Vector(8, i32);

/// 8-lane unsigned 32-bit integer SIMD vector.
pub const Vec8u = @Vector(8, u32);

const X7F: i32 = 0x7f;
const SQRTHF: f32 = 0.70710678118654752;
const LOG_P0: f32 = 7.0376836292e-2;
const LOG_P1: f32 = -1.1514610310e-1;
const LOG_P2: f32 = 1.1676998740e-1;
const LOG_P3: f32 = -1.2420140846e-1;
const LOG_P4: f32 = 1.4249322787e-1;
const LOG_P5: f32 = -1.6668057665e-1;
const LOG_P6: f32 = 2.0000714765e-1;
const LOG_P7: f32 = -2.4999993993e-1;
const LOG_P8: f32 = 3.3333331174e-1;
const LOG_Q1: f32 = -2.12194440e-4;
const LOG_Q2: f32 = 0.693359375;

const EXP_HI: f32 = 88.3762626647949;
const EXP_LO: f32 = -88.3762626647949;
const LOG2EF: f32 = 1.44269504088896341;
const EXP_C1: f32 = 0.693359375;
const EXP_C2: f32 = -2.12194440e-4;
const EXP_P0: f32 = 1.9875691500e-4;
const EXP_P1: f32 = 1.3981999507e-3;
const EXP_P2: f32 = 8.3334519073e-3;
const EXP_P3: f32 = 4.1665795894e-2;
const EXP_P4: f32 = 1.6666665459e-1;
const EXP_P5: f32 = 5.0000001201e-1;

/// Helper splatting a scalar `f32` across all 8 lanes.
pub fn splatF(v: f32): Vec8f {
    return @splat(v);
}

/// Helper splatting a scalar `i32` across all 8 lanes.
pub fn splatI(v: i32): Vec8i {
    return @splat(v);
}

/// Helper splatting a scalar `u32` across all 8 lanes.
pub fn splatU(v: u32): Vec8u {
    return @splat(v);
}

/// Computes natural logarithm `ln(x)` across 8 lanes of `f32`.
/// Lanes with `x <= 0.0` evaluate to `NaN`.
pub fn log256Ps(x_in: Vec8f): Vec8f {
    const one = splatF(1.0);
    const p5 = splatF(0.5);
    const zero = splatF(0.0);
    const nan_v = splatF(std.math.nan(f32));

    const invalid_mask = x_in <= zero;

    // Cut off denormalized numbers by clamping to smallest positive normal f32 (0x00800000).
    const min_norm_pos: Vec8f = @bitCast(splatU(0x00800000));
    let x = @max(x_in, min_norm_pos);

    const x_bits: Vec8u = @bitCast(x);
    const imm0_u: Vec8u = x_bits >> @as(@Vector(8, u5), @splat(@as(u5, 23)));
    let imm0: Vec8i = @bitCast(imm0_u);

    // Keep only the fractional mantissa part in [0.5, 1.0).
    const inv_mant_mask: Vec8u = splatU(~@as(u32, 0x7f800000));
    const p5_bits: Vec8u = @bitCast(p5);
    const frac_bits: Vec8u = (x_bits & inv_mant_mask) | p5_bits;
    x = @bitCast(frac_bits);

    imm0 = imm0 - splatI(X7F);
    let e: Vec8f = @floatFromInt(imm0);
    e = e + one;

    const lt_mask = x < splatF(SQRTHF);
    let tmp = @select(f32, lt_mask, x, zero);
    x = x - one;
    e = e - @select(f32, lt_mask, one, zero);
    x = x + tmp;

    const z = x * x;

    let y = splatF(LOG_P0);
    y = y * x + splatF(LOG_P1);
    y = y * x + splatF(LOG_P2);
    y = y * x + splatF(LOG_P3);
    y = y * x + splatF(LOG_P4);
    y = y * x + splatF(LOG_P5);
    y = y * x + splatF(LOG_P6);
    y = y * x + splatF(LOG_P7);
    y = y * x + splatF(LOG_P8);
    y = y * x;

    y = y * z;

    tmp = e * splatF(LOG_Q1);
    y = y + tmp;

    tmp = z * p5;
    y = y - tmp;

    tmp = e * splatF(LOG_Q2);
    x = x + y + tmp;

    return @select(f32, invalid_mask, nan_v, x);
}

/// Computes exponential `exp(x)` across 8 lanes of `f32`.
pub fn exp256Ps(x_in: Vec8f): Vec8f {
    const one = splatF(1.0);
    const zero = splatF(0.0);

    let x = @min(x_in, splatF(EXP_HI));
    x = @max(x, splatF(EXP_LO));

    // Express exp(x) as exp(g + n * ln(2))
    let fx = x * splatF(LOG2EF) + splatF(0.5);
    let tmp = @floor(fx);

    const gt_mask = tmp > fx;
    const mask_one = @select(f32, gt_mask, one, zero);
    fx = tmp - mask_one;

    tmp = fx * splatF(EXP_C1);
    let z = fx * splatF(EXP_C2);
    x = x - tmp - z;

    z = x * x;

    let y = splatF(EXP_P0);
    y = y * x + splatF(EXP_P1);
    y = y * x + splatF(EXP_P2);
    y = y * x + splatF(EXP_P3);
    y = y * x + splatF(EXP_P4);
    y = y * x + splatF(EXP_P5);
    y = y * z;
    y = y + x + one;

    // Build 2^n via IEEE 754 exponent bit manipulation
    let imm0: Vec8i = @intFromFloat(fx);
    imm0 = imm0 + splatI(X7F);
    const imm0_u: Vec8u = @bitCast(imm0);
    const pow2n_bits: Vec8u = imm0_u << @as(@Vector(8, u5), @splat(@as(u5, 23)));
    const pow2n: Vec8f = @bitCast(pow2n_bits);

    return y * pow2n;
}

/// Computes `x^y` across 8 lanes of `f32` via `exp(y * ln(x))`.
/// Lanes with `x <= 0.0` evaluate to `NaN`.
pub fn powf256Ps(x: Vec8f, y: Vec8f): Vec8f {
    const zero = splatF(0.0);
    const nan_v = splatF(std.math.nan(f32));
    const invalid_mask = x <= zero;
    const result = exp256Ps(y * log256Ps(x));
    return @select(f32, invalid_mask, nan_v, result);
}

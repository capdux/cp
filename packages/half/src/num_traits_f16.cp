// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/num_traits.rs` for `F16` (`f16`).
// Migrates Rust `macro_rules! impl_as_primitive_to_f16!` (#3),
// `macro_rules! impl_as_primitive_f16_from!` (#4), and `macro_rules! impl_signed!` (#7).

import { FpCategory, Ordering } from "./leading_zeros.cp";
import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";
import {
    DecodedFloat,
    SinCosF16,
    ToPrimitive,
    ToBytes,
    Zero,
    Signed,
    f32_integer_decode,
    f32_to_i64_opt,
    f32_to_u64_opt,
    f32_to_i8_opt,
    f32_to_u8_opt,
    f32_to_i16_opt,
    f32_to_u16_opt,
    f32_to_i32_opt,
    f32_to_u32_opt,
    f32_powi,
} from "./traits.cp";

// ============================================================================
// `impl ToPrimitive for F16` (mirrors `num_traits.rs:9-50`)
// ============================================================================

impl ToPrimitive for F16 {
    fn to_i64(): i64? {
        return f32_to_i64_opt(_.to_f32());
    }

    fn to_u64(): u64? {
        return f32_to_u64_opt(_.to_f32());
    }

    fn to_i8(): i8? {
        return f32_to_i8_opt(_.to_f32());
    }

    fn to_u8(): u8? {
        return f32_to_u8_opt(_.to_f32());
    }

    fn to_i16(): i16? {
        return f32_to_i16_opt(_.to_f32());
    }

    fn to_u16(): u16? {
        return f32_to_u16_opt(_.to_f32());
    }

    fn to_i32(): i32? {
        return f32_to_i32_opt(_.to_f32());
    }

    fn to_u32(): u32? {
        return f32_to_u32_opt(_.to_f32());
    }

    fn to_f32_opt(): f32? {
        return _.to_f32();
    }

    fn to_f64_opt(): f64? {
        return _.to_f64();
    }
}

// ============================================================================
// `impl Zero`, `impl ToBytes`, `impl Signed` for `F16`
// Ported from Rust `macro_rules! impl_signed!` (#7, `num_traits.rs:1552-1584`).
// ============================================================================

impl Zero for F16 {
    fn trait_is_zero(): bool {
        return _.eq(F16.ZERO);
    }
}

impl ToBytes for F16 {
    fn trait_to_be_bytes(): [2]u8 {
        return _.to_be_bytes();
    }

    fn trait_to_le_bytes(): [2]u8 {
        return _.to_le_bytes();
    }

    fn trait_to_ne_bytes(): [2]u8 {
        return _.to_ne_bytes();
    }
}

/// Ported from Rust `macro_rules! impl_signed!(f16)` (`num_traits.rs:1552-1583`).
impl Signed for F16 {
    fn trait_is_positive(): bool {
        return _.is_sign_positive();
    }

    fn trait_is_negative(): bool {
        return _.is_sign_negative();
    }
}

// ============================================================================
// `FromPrimitive`, `One`, `Zero`, `Num`, `Bounded`, `FromBytes` for `F16`
// ============================================================================

/// Convert `i64` to `F16` (mirrors `FromPrimitive::from_i64`).
pub fn f16_from_i64(n: i64): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `u64` to `F16` (mirrors `FromPrimitive::from_u64`).
pub fn f16_from_u64(n: u64): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `i8` to `F16` (mirrors `FromPrimitive::from_i8`).
pub fn f16_from_i8(n: i8): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `u8` to `F16` (mirrors `FromPrimitive::from_u8`).
pub fn f16_from_u8(n: u8): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `i16` to `F16` (mirrors `FromPrimitive::from_i16`).
pub fn f16_from_i16(n: i16): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `u16` to `F16` (mirrors `FromPrimitive::from_u16`).
pub fn f16_from_u16(n: u16): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `i32` to `F16` (mirrors `FromPrimitive::from_i32`).
pub fn f16_from_i32(n: i32): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `u32` to `F16` (mirrors `FromPrimitive::from_u32`).
pub fn f16_from_u32(n: u32): F16? {
    return F16.from_f32(n as f32);
}

/// Convert `f32` to `F16?` (mirrors `FromPrimitive::from_f32`).
pub fn f16_from_f32_opt(n: f32): F16? {
    return F16.from_f32(n);
}

/// Convert `f64` to `F16?` (mirrors `FromPrimitive::from_f64`).
pub fn f16_from_f64_opt(n: f64): F16? {
    return F16.from_f64(n);
}

/// Parse `F16` from string with radix (mirrors `Num::from_str_radix`).
pub fn f16_num_from_str_radix(s: string, radix: u32): F16? {
    return F16.from_str_radix(s, radix);
}

/// Multiplicative identity `1.0` (mirrors `One::one`).
pub fn f16_one(): F16 {
    return F16.ONE;
}

/// Additive identity `0.0` (mirrors `Zero::zero`).
pub fn f16_zero(): F16 {
    return F16.ZERO;
}

/// Returns `true` if `v == 0.0` (mirrors `Zero::is_zero`).
pub fn f16_is_zero(v: F16): bool {
    return v.eq(F16.ZERO);
}

/// Minimum finite `F16` value (mirrors `Bounded::min_value`).
pub fn f16_min_value(): F16 {
    return F16.MIN;
}

/// Maximum finite `F16` value (mirrors `Bounded::max_value`).
pub fn f16_max_value(): F16 {
    return F16.MAX;
}

/// Construct `F16` from big-endian bytes (mirrors `FromBytes::from_be_bytes`).
pub fn f16_from_be_bytes(bytes: [2]u8): F16 {
    return F16.from_be_bytes(bytes);
}

/// Construct `F16` from little-endian bytes (mirrors `FromBytes::from_le_bytes`).
pub fn f16_from_le_bytes(bytes: [2]u8): F16 {
    return F16.from_le_bytes(bytes);
}

/// Construct `F16` from native-endian bytes (mirrors `FromBytes::from_ne_bytes`).
pub fn f16_from_ne_bytes(bytes: [2]u8): F16 {
    return F16.from_ne_bytes(bytes);
}

// ============================================================================
// `FloatCore` & `Float` Implementations for `F16` (mirrors `num_traits.rs:130-581`)
// ============================================================================

/// Returns `+∞` for `F16`.
pub fn f16_infinity(): F16 { return F16.INFINITY; }
/// Returns `-∞` for `F16`.
pub fn f16_neg_infinity(): F16 { return F16.NEG_INFINITY; }
/// Returns `NaN` for `F16`.
pub fn f16_nan(): F16 { return F16.NAN; }
/// Returns `-0.0` for `F16`.
pub fn f16_neg_zero(): F16 { return F16.NEG_ZERO; }
/// Returns smallest positive normal `F16`.
pub fn f16_min_positive_value(): F16 { return F16.MIN_POSITIVE; }
/// Returns machine epsilon for `F16`.
pub fn f16_epsilon(): F16 { return F16.EPSILON; }

/// Returns the largest integer less than or equal to `x`.
pub fn f16_floor(x: F16): F16 {
    return F16.from_f32(@floor(x.to_f32()));
}

/// Returns the smallest integer greater than or equal to `x`.
pub fn f16_ceil(x: F16): F16 {
    return F16.from_f32(@ceil(x.to_f32()));
}

/// Returns the nearest integer to `x` (ties away from zero).
pub fn f16_round(x: F16): F16 {
    return F16.from_f32(@round(x.to_f32()));
}

/// Returns the integer part of `x`.
pub fn f16_trunc(x: F16): F16 {
    return F16.from_f32(@trunc(x.to_f32()));
}

/// Returns the fractional part of `x` (`x - trunc(x)`).
pub fn f16_fract(x: F16): F16 {
    const f: f32 = x.to_f32();
    return F16.from_f32(f - @trunc(f));
}

/// Returns the absolute value of `x`.
pub fn f16_abs(x: F16): F16 {
    return F16.from_bits(x.to_bits() & 0x7FFF);
}

/// Returns the signum of `x`.
pub fn f16_signum(x: F16): F16 {
    return x.signum();
}

/// Returns `max(x, y)` (IEEE 754 `FloatCore::max`).
pub fn f16_float_max(x: F16, y: F16): F16 {
    return x.max(y);
}

/// Returns `min(x, y)` (IEEE 754 `FloatCore::min`).
pub fn f16_float_min(x: F16, y: F16): F16 {
    return x.min(y);
}

/// Fused multiply-add: `(x * a) + b`.
pub fn f16_mul_add(x: F16, a: F16, b: F16): F16 {
    return F16.from_f32(@mulAdd(f32, x.to_f32(), a.to_f32(), b.to_f32()));
}

/// Returns the reciprocal `1.0 / x`.
pub fn f16_recip(x: F16): F16 {
    return F16.from_f32(1.0 / x.to_f32());
}

/// Raises `x` to an integer power `n`.
pub fn f16_powi(x: F16, n: i32): F16 {
    return F16.from_f32(f32_powi(x.to_f32(), n));
}

/// Raises `x` to a floating-point power `n`.
pub fn f16_powf(x: F16, n: F16): F16 {
    return F16.from_f32(std.math.pow(f32, x.to_f32(), n.to_f32()));
}

/// Returns the square root of `x`.
pub fn f16_sqrt(x: F16): F16 {
    return F16.from_f32(@sqrt(x.to_f32()));
}

/// Returns `e^x`.
pub fn f16_exp(x: F16): F16 {
    return F16.from_f32(@exp(x.to_f32()));
}

/// Returns `2^x`.
pub fn f16_exp2(x: F16): F16 {
    return F16.from_f32(@exp2(x.to_f32()));
}

/// Returns the natural logarithm `ln(x)`.
pub fn f16_ln(x: F16): F16 {
    return F16.from_f32(@log(x.to_f32()));
}

/// Returns the logarithm of `x` with respect to an arbitrary `base`.
pub fn f16_log(x: F16, base: F16): F16 {
    return F16.from_f32(@log(x.to_f32()) / @log(base.to_f32()));
}

/// Returns the base-2 logarithm `log2(x)`.
pub fn f16_log2(x: F16): F16 {
    return F16.from_f32(@log2(x.to_f32()));
}

/// Returns the base-10 logarithm `log10(x)`.
pub fn f16_log10(x: F16): F16 {
    return F16.from_f32(@log10(x.to_f32()));
}

/// Converts radians to degrees.
pub fn f16_to_degrees(x: F16): F16 {
    return F16.from_f32(x.to_f32() * (180.0 / 3.14159265358979323846));
}

/// Converts degrees to radians.
pub fn f16_to_radians(x: F16): F16 {
    return F16.from_f32(x.to_f32() * (3.14159265358979323846 / 180.0));
}

/// Positive difference `max(x - other, 0.0)` (mirrors `Float::abs_sub` & `Signed::abs_sub`).
pub fn f16_abs_sub(x: F16, other: F16): F16 {
    const diff: f32 = x.to_f32() - other.to_f32();
    return F16.from_f32(if (diff > 0.0) diff else 0.0);
}

/// Returns the cube root of `x`.
pub fn f16_cbrt(x: F16): F16 {
    return F16.from_f32(std.math.cbrt(x.to_f32()));
}

/// Computes `sqrt(x^2 + y^2)` without undue overflow/underflow.
pub fn f16_hypot(x: F16, y: F16): F16 {
    return F16.from_f32(std.math.hypot(x.to_f32(), y.to_f32()));
}

/// Computes the sine of `x` (in radians).
pub fn f16_sin(x: F16): F16 {
    return F16.from_f32(@sin(x.to_f32()));
}

/// Computes the cosine of `x` (in radians).
pub fn f16_cos(x: F16): F16 {
    return F16.from_f32(@cos(x.to_f32()));
}

/// Computes the tangent of `x` (in radians).
pub fn f16_tan(x: F16): F16 {
    return F16.from_f32(@tan(x.to_f32()));
}

/// Computes the arcsine of `x`.
pub fn f16_asin(x: F16): F16 {
    return F16.from_f32(std.math.asin(x.to_f32()));
}

/// Computes the arccosine of `x`.
pub fn f16_acos(x: F16): F16 {
    return F16.from_f32(std.math.acos(x.to_f32()));
}

/// Computes the arctangent of `x`.
pub fn f16_atan(x: F16): F16 {
    return F16.from_f32(std.math.atan(x.to_f32()));
}

/// Computes the four-quadrant arctangent of `y` and `x`.
pub fn f16_atan2(y: F16, x: F16): F16 {
    return F16.from_f32(std.math.atan2(y.to_f32(), x.to_f32()));
}

/// Simultaneously computes sine and cosine of `x`.
pub fn f16_sin_cos(x: F16): SinCosF16 {
    const f: f32 = x.to_f32();
    return SinCosF16 {
        sin: F16.from_f32(@sin(f)),
        cos: F16.from_f32(@cos(f)),
    };
}

/// Returns `e^x - 1` accurately for small `x`.
pub fn f16_exp_m1(x: F16): F16 {
    return F16.from_f32(std.math.expm1(x.to_f32()));
}

/// Returns `ln(1 + x)` accurately for small `x`.
pub fn f16_ln_1p(x: F16): F16 {
    return F16.from_f32(std.math.log1p(x.to_f32()));
}

/// Hyperbolic sine of `x`.
pub fn f16_sinh(x: F16): F16 {
    return F16.from_f32(std.math.sinh(x.to_f32()));
}

/// Hyperbolic cosine of `x`.
pub fn f16_cosh(x: F16): F16 {
    return F16.from_f32(std.math.cosh(x.to_f32()));
}

/// Hyperbolic tangent of `x`.
pub fn f16_tanh(x: F16): F16 {
    return F16.from_f32(std.math.tanh(x.to_f32()));
}

/// Inverse hyperbolic sine of `x`.
pub fn f16_asinh(x: F16): F16 {
    return F16.from_f32(std.math.asinh(x.to_f32()));
}

/// Inverse hyperbolic cosine of `x`.
pub fn f16_acosh(x: F16): F16 {
    return F16.from_f32(std.math.acosh(x.to_f32()));
}

/// Inverse hyperbolic tangent of `x`.
pub fn f16_atanh(x: F16): F16 {
    return F16.from_f32(std.math.atanh(x.to_f32()));
}

/// Returns `(mantissa, exponent, sign)` integer decomposition of `x`.
pub fn f16_integer_decode(x: F16): DecodedFloat {
    return f32_integer_decode(x.to_f32());
}

// ============================================================================
// `FloatConst` for `F16` (18 constants mirroring `num_traits.rs:583-678`)
// ============================================================================

pub fn f16_const_e(): F16 { return F16.E; }
pub fn f16_const_frac_1_pi(): F16 { return F16.FRAC_1_PI; }
pub fn f16_const_frac_1_sqrt_2(): F16 { return F16.FRAC_1_SQRT_2; }
pub fn f16_const_frac_2_pi(): F16 { return F16.FRAC_2_PI; }
pub fn f16_const_frac_2_sqrt_pi(): F16 { return F16.FRAC_2_SQRT_PI; }
pub fn f16_const_frac_pi_2(): F16 { return F16.FRAC_PI_2; }
pub fn f16_const_frac_pi_3(): F16 { return F16.FRAC_PI_3; }
pub fn f16_const_frac_pi_4(): F16 { return F16.FRAC_PI_4; }
pub fn f16_const_frac_pi_6(): F16 { return F16.FRAC_PI_6; }
pub fn f16_const_frac_pi_8(): F16 { return F16.FRAC_PI_8; }
pub fn f16_const_ln_10(): F16 { return F16.LN_10; }
pub fn f16_const_ln_2(): F16 { return F16.LN_2; }
pub fn f16_const_log10_e(): F16 { return F16.LOG10_E; }
pub fn f16_const_log2_e(): F16 { return F16.LOG2_E; }
pub fn f16_const_pi(): F16 { return F16.PI; }
pub fn f16_const_sqrt_2(): F16 { return F16.SQRT_2; }
pub fn f16_const_log10_2(): F16 { return F16.LOG10_2; }
pub fn f16_const_log2_10(): F16 { return F16.LOG2_10; }

// ============================================================================
// Migrated Rust `macro_rules! impl_as_primitive_to_f16!` (#3, `num_traits.rs:692-722`)
// ============================================================================

/// Identity `AsPrimitive<F16> for F16`.
pub fn f16_as_f16(v: F16): F16 { return v; }

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(i64, to_f32)`.
pub fn f16_as_i64(v: F16): i64 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 9223372036854775808.0) { return std.math.maxInt(i64); }
    if (f <= -9223372036854775808.0) { return std.math.minInt(i64); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(u64, to_f32)`.
pub fn f16_as_u64(v: F16): u64 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 18446744073709551616.0) { return std.math.maxInt(u64); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(i8, to_f32)`.
pub fn f16_as_i8(v: F16): i8 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 127.0) { return 127; }
    if (f <= -128.0) { return -128; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(u8, to_f32)`.
pub fn f16_as_u8(v: F16): u8 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 255.0) { return 255; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(i16, to_f32)`.
pub fn f16_as_i16(v: F16): i16 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 32767.0) { return 32767; }
    if (f <= -32768.0) { return -32768; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(u16, to_f32)`.
pub fn f16_as_u16(v: F16): u16 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 65535.0) { return 65535; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(i32, to_f32)`.
pub fn f16_as_i32(v: F16): i32 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 2147483648.0) { return std.math.maxInt(i32); }
    if (f <= -2147483648.0) { return std.math.minInt(i32); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(u32, to_f32)`.
pub fn f16_as_u32(v: F16): u32 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 4294967296.0) { return std.math.maxInt(u32); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(isize, to_f32)`.
pub fn f16_as_isize(v: F16): isize {
    return f16_as_i64(v) as isize;
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(usize, to_f32)`.
pub fn f16_as_usize(v: F16): usize {
    return f16_as_u64(v) as usize;
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(f32, to_f32)`.
pub fn f16_as_f32(v: F16): f32 {
    return v.to_f32();
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(f64, to_f64)`.
pub fn f16_as_f64(v: F16): f64 {
    return v.to_f64();
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_f16!(bf16, to_f32)`.
pub fn f16_as_bf16(v: F16): Bf16 {
    return Bf16.from_f32(v.to_f32());
}

// ============================================================================
// Migrated Rust `macro_rules! impl_as_primitive_f16_from!` (#4, `num_traits.rs:724-746`)
// ============================================================================

/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(i64, from_f32)`.
pub fn f16_from_as_i64(v: i64): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(u64, from_f32)`.
pub fn f16_from_as_u64(v: u64): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(i8, from_f32)`.
pub fn f16_from_as_i8(v: i8): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(u8, from_f32)`.
pub fn f16_from_as_u8(v: u8): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(i16, from_f32)`.
pub fn f16_from_as_i16(v: i16): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(u16, from_f32)`.
pub fn f16_from_as_u16(v: u16): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(i32, from_f32)`.
pub fn f16_from_as_i32(v: i32): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(u32, from_f32)`.
pub fn f16_from_as_u32(v: u32): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(isize, from_f32)`.
pub fn f16_from_as_isize(v: isize): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(usize, from_f32)`.
pub fn f16_from_as_usize(v: usize): F16 { return F16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(f32, from_f32)`.
pub fn f16_from_as_f32(v: f32): F16 { return F16.from_f32(v); }
/// Ported from Rust `macro_rules! impl_as_primitive_f16_from!(f64, from_f64)`.
pub fn f16_from_as_f64(v: f64): F16 { return F16.from_f64(v); }

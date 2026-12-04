// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/num_traits.rs` for `Bf16` (`bf16`).
// Migrates Rust `macro_rules! impl_as_primitive_to_bf16!` (#5),
// `macro_rules! impl_as_primitive_bf16_from!` (#6), and `macro_rules! impl_signed!` (#7).

import { FpCategory, Ordering } from "./leading_zeros.cp";
import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";
import {
    DecodedFloat,
    SinCosBf16,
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
// `impl ToPrimitive for Bf16` (mirrors `num_traits.rs:780-821`)
// ============================================================================

impl ToPrimitive for Bf16 {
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
// `impl Zero`, `impl ToBytes`, `impl Signed` for `Bf16`
// Ported from Rust `macro_rules! impl_signed!` (#7, `num_traits.rs:1552-1584`).
// ============================================================================

impl Zero for Bf16 {
    fn trait_is_zero(): bool {
        return _.eq(Bf16.ZERO);
    }
}

impl ToBytes for Bf16 {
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

/// Ported from Rust `macro_rules! impl_signed!(bf16)` (`num_traits.rs:1552-1584`).
impl Signed for Bf16 {
    fn trait_is_positive(): bool {
        return _.is_sign_positive();
    }

    fn trait_is_negative(): bool {
        return _.is_sign_negative();
    }
}

// ============================================================================
// `FromPrimitive`, `One`, `Zero`, `Num`, `Bounded`, `FromBytes` for `Bf16`
// ============================================================================

/// Convert `i64` to `Bf16` (mirrors `FromPrimitive::from_i64`).
pub fn bf16_from_i64(n: i64): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `u64` to `Bf16` (mirrors `FromPrimitive::from_u64`).
pub fn bf16_from_u64(n: u64): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `i8` to `Bf16` (mirrors `FromPrimitive::from_i8`).
pub fn bf16_from_i8(n: i8): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `u8` to `Bf16` (mirrors `FromPrimitive::from_u8`).
pub fn bf16_from_u8(n: u8): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `i16` to `Bf16` (mirrors `FromPrimitive::from_i16`).
pub fn bf16_from_i16(n: i16): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `u16` to `Bf16` (mirrors `FromPrimitive::from_u16`).
pub fn bf16_from_u16(n: u16): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `i32` to `Bf16` (mirrors `FromPrimitive::from_i32`).
pub fn bf16_from_i32(n: i32): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `u32` to `Bf16` (mirrors `FromPrimitive::from_u32`).
pub fn bf16_from_u32(n: u32): Bf16? {
    return Bf16.from_f32(n as f32);
}

/// Convert `f32` to `Bf16?` (mirrors `FromPrimitive::from_f32`).
pub fn bf16_from_f32_opt(n: f32): Bf16? {
    return Bf16.from_f32(n);
}

/// Convert `f64` to `Bf16?` (mirrors `FromPrimitive::from_f64`).
pub fn bf16_from_f64_opt(n: f64): Bf16? {
    return Bf16.from_f64(n);
}

/// Parse `Bf16` from string with radix (mirrors `Num::from_str_radix`).
pub fn bf16_num_from_str_radix(s: string, radix: u32): Bf16? {
    return Bf16.from_str_radix(s, radix);
}

/// Multiplicative identity `1.0` (mirrors `One::one`).
pub fn bf16_one(): Bf16 {
    return Bf16.ONE;
}

/// Additive identity `0.0` (mirrors `Zero::zero`).
pub fn bf16_zero(): Bf16 {
    return Bf16.ZERO;
}

/// Returns `true` if `v == 0.0` (mirrors `Zero::is_zero`).
pub fn bf16_is_zero(v: Bf16): bool {
    return v.eq(Bf16.ZERO);
}

/// Minimum finite `Bf16` value (mirrors `Bounded::min_value`).
pub fn bf16_min_value(): Bf16 {
    return Bf16.MIN;
}

/// Maximum finite `Bf16` value (mirrors `Bounded::max_value`).
pub fn bf16_max_value(): Bf16 {
    return Bf16.MAX;
}

/// Construct `Bf16` from big-endian bytes (mirrors `FromBytes::from_be_bytes`).
pub fn bf16_from_be_bytes(bytes: [2]u8): Bf16 {
    return Bf16.from_be_bytes(bytes);
}

/// Construct `Bf16` from little-endian bytes (mirrors `FromBytes::from_le_bytes`).
pub fn bf16_from_le_bytes(bytes: [2]u8): Bf16 {
    return Bf16.from_le_bytes(bytes);
}

/// Construct `Bf16` from native-endian bytes (mirrors `FromBytes::from_ne_bytes`).
pub fn bf16_from_ne_bytes(bytes: [2]u8): Bf16 {
    return Bf16.from_ne_bytes(bytes);
}

// ============================================================================
// `FloatCore` & `Float` Implementations for `Bf16` (mirrors `num_traits.rs:901-1352`)
// ============================================================================

/// Returns `+∞` for `Bf16`.
pub fn bf16_infinity(): Bf16 { return Bf16.INFINITY; }
/// Returns `-∞` for `Bf16`.
pub fn bf16_neg_infinity(): Bf16 { return Bf16.NEG_INFINITY; }
/// Returns `NaN` for `Bf16`.
pub fn bf16_nan(): Bf16 { return Bf16.NAN; }
/// Returns `-0.0` for `Bf16`.
pub fn bf16_neg_zero(): Bf16 { return Bf16.NEG_ZERO; }
/// Returns smallest positive normal `Bf16`.
pub fn bf16_min_positive_value(): Bf16 { return Bf16.MIN_POSITIVE; }
/// Returns machine epsilon for `Bf16`.
pub fn bf16_epsilon(): Bf16 { return Bf16.EPSILON; }

/// Returns the largest integer less than or equal to `x`.
pub fn bf16_floor(x: Bf16): Bf16 {
    return Bf16.from_f32(@floor(x.to_f32()));
}

/// Returns the smallest integer greater than or equal to `x`.
pub fn bf16_ceil(x: Bf16): Bf16 {
    return Bf16.from_f32(@ceil(x.to_f32()));
}

/// Returns the nearest integer to `x` (ties away from zero).
pub fn bf16_round(x: Bf16): Bf16 {
    return Bf16.from_f32(@round(x.to_f32()));
}

/// Returns the integer part of `x`.
pub fn bf16_trunc(x: Bf16): Bf16 {
    return Bf16.from_f32(@trunc(x.to_f32()));
}

/// Returns the fractional part of `x` (`x - trunc(x)`).
pub fn bf16_fract(x: Bf16): Bf16 {
    const f: f32 = x.to_f32();
    return Bf16.from_f32(f - @trunc(f));
}

/// Returns the absolute value of `x`.
pub fn bf16_abs(x: Bf16): Bf16 {
    return Bf16.from_bits(x.to_bits() & 0x7FFF);
}

/// Returns the signum of `x`.
pub fn bf16_signum(x: Bf16): Bf16 {
    return x.signum();
}

/// Returns `max(x, y)` (IEEE 754 `FloatCore::max`).
pub fn bf16_float_max(x: Bf16, y: Bf16): Bf16 {
    return x.max(y);
}

/// Returns `min(x, y)` (IEEE 754 `FloatCore::min`).
pub fn bf16_float_min(x: Bf16, y: Bf16): Bf16 {
    return x.min(y);
}

/// Fused multiply-add: `(x * a) + b`.
pub fn bf16_mul_add(x: Bf16, a: Bf16, b: Bf16): Bf16 {
    return Bf16.from_f32(@mulAdd(f32, x.to_f32(), a.to_f32(), b.to_f32()));
}

/// Returns the reciprocal `1.0 / x`.
pub fn bf16_recip(x: Bf16): Bf16 {
    return Bf16.from_f32(1.0 / x.to_f32());
}

/// Raises `x` to an integer power `n`.
pub fn bf16_powi(x: Bf16, n: i32): Bf16 {
    return Bf16.from_f32(f32_powi(x.to_f32(), n));
}

/// Raises `x` to a floating-point power `n`.
pub fn bf16_powf(x: Bf16, n: Bf16): Bf16 {
    return Bf16.from_f32(std.math.pow(f32, x.to_f32(), n.to_f32()));
}

/// Returns the square root of `x`.
pub fn bf16_sqrt(x: Bf16): Bf16 {
    return Bf16.from_f32(@sqrt(x.to_f32()));
}

/// Returns `e^x`.
pub fn bf16_exp(x: Bf16): Bf16 {
    return Bf16.from_f32(@exp(x.to_f32()));
}

/// Returns `2^x`.
pub fn bf16_exp2(x: Bf16): Bf16 {
    return Bf16.from_f32(@exp2(x.to_f32()));
}

/// Returns the natural logarithm `ln(x)`.
pub fn bf16_ln(x: Bf16): Bf16 {
    return Bf16.from_f32(@log(x.to_f32()));
}

/// Returns the logarithm of `x` with respect to an arbitrary `base`.
pub fn bf16_log(x: Bf16, base: Bf16): Bf16 {
    return Bf16.from_f32(@log(x.to_f32()) / @log(base.to_f32()));
}

/// Returns the base-2 logarithm `log2(x)`.
pub fn bf16_log2(x: Bf16): Bf16 {
    return Bf16.from_f32(@log2(x.to_f32()));
}

/// Returns the base-10 logarithm `log10(x)`.
pub fn bf16_log10(x: Bf16): Bf16 {
    return Bf16.from_f32(@log10(x.to_f32()));
}

/// Converts radians to degrees.
pub fn bf16_to_degrees(x: Bf16): Bf16 {
    return Bf16.from_f32(x.to_f32() * (180.0 / 3.14159265358979323846));
}

/// Converts degrees to radians.
pub fn bf16_to_radians(x: Bf16): Bf16 {
    return Bf16.from_f32(x.to_f32() * (3.14159265358979323846 / 180.0));
}

/// Positive difference `max(x - other, 0.0)` (mirrors `Float::abs_sub` & `Signed::abs_sub`).
pub fn bf16_abs_sub(x: Bf16, other: Bf16): Bf16 {
    const diff: f32 = x.to_f32() - other.to_f32();
    return Bf16.from_f32(if (diff > 0.0) diff else 0.0);
}

/// Returns the cube root of `x`.
pub fn bf16_cbrt(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.cbrt(x.to_f32()));
}

/// Computes `sqrt(x^2 + y^2)` without undue overflow/underflow.
pub fn bf16_hypot(x: Bf16, y: Bf16): Bf16 {
    return Bf16.from_f32(std.math.hypot(x.to_f32(), y.to_f32()));
}

/// Computes the sine of `x` (in radians).
pub fn bf16_sin(x: Bf16): Bf16 {
    return Bf16.from_f32(@sin(x.to_f32()));
}

/// Computes the cosine of `x` (in radians).
pub fn bf16_cos(x: Bf16): Bf16 {
    return Bf16.from_f32(@cos(x.to_f32()));
}

/// Computes the tangent of `x` (in radians).
pub fn bf16_tan(x: Bf16): Bf16 {
    return Bf16.from_f32(@tan(x.to_f32()));
}

/// Computes the arcsine of `x`.
pub fn bf16_asin(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.asin(x.to_f32()));
}

/// Computes the arccosine of `x`.
pub fn bf16_acos(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.acos(x.to_f32()));
}

/// Computes the arctangent of `x`.
pub fn bf16_atan(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.atan(x.to_f32()));
}

/// Computes the four-quadrant arctangent of `y` and `x`.
pub fn bf16_atan2(y: Bf16, x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.atan2(y.to_f32(), x.to_f32()));
}

/// Simultaneously computes sine and cosine of `x`.
pub fn bf16_sin_cos(x: Bf16): SinCosBf16 {
    const f: f32 = x.to_f32();
    return SinCosBf16 {
        sin: Bf16.from_f32(@sin(f)),
        cos: Bf16.from_f32(@cos(f)),
    };
}

/// Returns `e^x - 1` accurately for small `x`.
pub fn bf16_exp_m1(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.expm1(x.to_f32()));
}

/// Returns `ln(1 + x)` accurately for small `x`.
pub fn bf16_ln_1p(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.log1p(x.to_f32()));
}

/// Hyperbolic sine of `x`.
pub fn bf16_sinh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.sinh(x.to_f32()));
}

/// Hyperbolic cosine of `x`.
pub fn bf16_cosh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.cosh(x.to_f32()));
}

/// Hyperbolic tangent of `x`.
pub fn bf16_tanh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.tanh(x.to_f32()));
}

/// Inverse hyperbolic sine of `x`.
pub fn bf16_asinh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.asinh(x.to_f32()));
}

/// Inverse hyperbolic cosine of `x`.
pub fn bf16_acosh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.acosh(x.to_f32()));
}

/// Inverse hyperbolic tangent of `x`.
pub fn bf16_atanh(x: Bf16): Bf16 {
    return Bf16.from_f32(std.math.atanh(x.to_f32()));
}

/// Returns `(mantissa, exponent, sign)` integer decomposition of `x`.
pub fn bf16_integer_decode(x: Bf16): DecodedFloat {
    return f32_integer_decode(x.to_f32());
}

// ============================================================================
// `FloatConst` for `Bf16` (18 constants mirroring `num_traits.rs:1354-1450`)
// ============================================================================

pub fn bf16_const_e(): Bf16 { return Bf16.E; }
pub fn bf16_const_frac_1_pi(): Bf16 { return Bf16.FRAC_1_PI; }
pub fn bf16_const_frac_1_sqrt_2(): Bf16 { return Bf16.FRAC_1_SQRT_2; }
pub fn bf16_const_frac_2_pi(): Bf16 { return Bf16.FRAC_2_PI; }
pub fn bf16_const_frac_2_sqrt_pi(): Bf16 { return Bf16.FRAC_2_SQRT_PI; }
pub fn bf16_const_frac_pi_2(): Bf16 { return Bf16.FRAC_PI_2; }
pub fn bf16_const_frac_pi_3(): Bf16 { return Bf16.FRAC_PI_3; }
pub fn bf16_const_frac_pi_4(): Bf16 { return Bf16.FRAC_PI_4; }
pub fn bf16_const_frac_pi_6(): Bf16 { return Bf16.FRAC_PI_6; }
pub fn bf16_const_frac_pi_8(): Bf16 { return Bf16.FRAC_PI_8; }
pub fn bf16_const_ln_10(): Bf16 { return Bf16.LN_10; }
pub fn bf16_const_ln_2(): Bf16 { return Bf16.LN_2; }
pub fn bf16_const_log10_e(): Bf16 { return Bf16.LOG10_E; }
pub fn bf16_const_log2_e(): Bf16 { return Bf16.LOG2_E; }
pub fn bf16_const_pi(): Bf16 { return Bf16.PI; }
pub fn bf16_const_sqrt_2(): Bf16 { return Bf16.SQRT_2; }
pub fn bf16_const_log10_2(): Bf16 { return Bf16.LOG10_2; }
pub fn bf16_const_log2_10(): Bf16 { return Bf16.LOG2_10; }

// ============================================================================
// Migrated Rust `macro_rules! impl_as_primitive_to_bf16!` (#5, `num_traits.rs:1471-1494`)
// ============================================================================

/// Identity `AsPrimitive<Bf16> for Bf16`.
pub fn bf16_as_bf16(v: Bf16): Bf16 { return v; }

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(i64, to_f32)`.
pub fn bf16_as_i64(v: Bf16): i64 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 9223372036854775808.0) { return std.math.maxInt(i64); }
    if (f <= -9223372036854775808.0) { return std.math.minInt(i64); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(u64, to_f32)`.
pub fn bf16_as_u64(v: Bf16): u64 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 18446744073709551616.0) { return std.math.maxInt(u64); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(i8, to_f32)`.
pub fn bf16_as_i8(v: Bf16): i8 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 127.0) { return 127; }
    if (f <= -128.0) { return -128; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(u8, to_f32)`.
pub fn bf16_as_u8(v: Bf16): u8 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 255.0) { return 255; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(i16, to_f32)`.
pub fn bf16_as_i16(v: Bf16): i16 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 32767.0) { return 32767; }
    if (f <= -32768.0) { return -32768; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(u16, to_f32)`.
pub fn bf16_as_u16(v: Bf16): u16 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 65535.0) { return 65535; }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(i32, to_f32)`.
pub fn bf16_as_i32(v: Bf16): i32 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f)) { return 0; }
    if (f >= 2147483648.0) { return std.math.maxInt(i32); }
    if (f <= -2147483648.0) { return std.math.minInt(i32); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(u32, to_f32)`.
pub fn bf16_as_u32(v: Bf16): u32 {
    const f: f32 = v.to_f32();
    if (std.math.isNan(f) || f <= 0.0) { return 0; }
    if (f >= 4294967296.0) { return std.math.maxInt(u32); }
    return @intFromFloat(f);
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(isize, to_f32)`.
pub fn bf16_as_isize(v: Bf16): isize {
    return bf16_as_i64(v) as isize;
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(usize, to_f32)`.
pub fn bf16_as_usize(v: Bf16): usize {
    return bf16_as_u64(v) as usize;
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(f32, to_f32)`.
pub fn bf16_as_f32(v: Bf16): f32 {
    return v.to_f32();
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(f64, to_f64)`.
pub fn bf16_as_f64(v: Bf16): f64 {
    return v.to_f64();
}

/// Ported from Rust `macro_rules! impl_as_primitive_to_bf16!(f16, to_f32)`.
pub fn bf16_as_f16(v: Bf16): F16 {
    return F16.from_f32(v.to_f32());
}

// ============================================================================
// Migrated Rust `macro_rules! impl_as_primitive_bf16_from!` (#6, `num_traits.rs:1496-1518`)
// ============================================================================

/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(i64, from_f32)`.
pub fn bf16_from_as_i64(v: i64): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(u64, from_f32)`.
pub fn bf16_from_as_u64(v: u64): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(i8, from_f32)`.
pub fn bf16_from_as_i8(v: i8): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(u8, from_f32)`.
pub fn bf16_from_as_u8(v: u8): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(i16, from_f32)`.
pub fn bf16_from_as_i16(v: i16): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(u16, from_f32)`.
pub fn bf16_from_as_u16(v: u16): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(i32, from_f32)`.
pub fn bf16_from_as_i32(v: i32): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(u32, from_f32)`.
pub fn bf16_from_as_u32(v: u32): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(isize, from_f32)`.
pub fn bf16_from_as_isize(v: isize): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(usize, from_f32)`.
pub fn bf16_from_as_usize(v: usize): Bf16 { return Bf16.from_f32(v as f32); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(f32, from_f32)`.
pub fn bf16_from_as_f32(v: f32): Bf16 { return Bf16.from_f32(v); }
/// Ported from Rust `macro_rules! impl_as_primitive_bf16_from!(f64, from_f64)`.
pub fn bf16_from_as_f64(v: f64): Bf16 { return Bf16.from_f64(v); }

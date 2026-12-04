// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Core trait contracts mirroring `half/src/lib.rs` (`SealedHalf`), unified `HalfFloat`,
// and `num-traits` trait contracts implemented by `F16` and `Bf16`.

import { FpCategory, Ordering } from "./leading_zeros.cp";
import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";

/// Decoded IEEE 754 integer mantissa, base-2 exponent, and sign (`(mantissa, exponent, sign)`).
///
/// Mirrors the `(u64, i16, i8)` tuple returned by `num_traits::Float::integer_decode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodedFloat {
    pub mantissa: u64,
    pub exponent: i16,
    pub sign: i8,
}

/// Pair of `(sin, cos)` values for `F16`.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct SinCosF16 {
    pub sin: F16,
    pub cos: F16,
}

/// Pair of `(sin, cos)` values for `Bf16`.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct SinCosBf16 {
    pub sin: Bf16,
    pub cos: Bf16,
}

/// Sealed marker trait for 16-bit half-precision floating-point types (`F16` and `Bf16`).
///
/// Mirrors `half::private::SealedHalf` (`half/src/lib.rs`).
pub trait SealedHalf {
    /// Return the underlying raw 16-bit representation.
    fn sealed_to_bits(): u16;
}

impl SealedHalf for F16 {
    fn sealed_to_bits(): u16 {
        return _.bits;
    }
}

impl SealedHalf for Bf16 {
    fn sealed_to_bits(): u16 {
        return _.bits;
    }
}

/// Unified half-precision floating-point trait implemented by both `F16` and `Bf16`.
pub trait HalfFloat {
    /// Convert to raw `u16` bit pattern.
    fn half_to_bits(): u16;
    /// Convert losslessly to `f32`.
    fn half_to_f32(): f32;
    /// Convert losslessly to `f64`.
    fn half_to_f64(): f64;
    /// Return `true` if NaN.
    fn half_is_nan(): bool;
    /// Return `true` if ±Inf.
    fn half_is_infinite(): bool;
    /// Return `true` if finite.
    fn half_is_finite(): bool;
    /// Return `true` if normal.
    fn half_is_normal(): bool;
    /// Return `true` if positive sign bit.
    fn half_is_sign_positive(): bool;
    /// Return `true` if negative sign bit.
    fn half_is_sign_negative(): bool;
    /// Return IEEE 754 classification category.
    fn half_classify(): FpCategory;
    /// Encode to little-endian bytes.
    fn half_to_le_bytes(): [2]u8;
    /// Encode to big-endian bytes.
    fn half_to_be_bytes(): [2]u8;
    /// Encode to native-endian bytes.
    fn half_to_ne_bytes(): [2]u8;
}

impl HalfFloat for F16 {
    fn half_to_bits(): u16 { return _.to_bits(); }
    fn half_to_f32(): f32 { return _.to_f32(); }
    fn half_to_f64(): f64 { return _.to_f64(); }
    fn half_is_nan(): bool { return _.is_nan(); }
    fn half_is_infinite(): bool { return _.is_infinite(); }
    fn half_is_finite(): bool { return _.is_finite(); }
    fn half_is_normal(): bool { return _.is_normal(); }
    fn half_is_sign_positive(): bool { return _.is_sign_positive(); }
    fn half_is_sign_negative(): bool { return _.is_sign_negative(); }
    fn half_classify(): FpCategory { return _.classify(); }
    fn half_to_le_bytes(): [2]u8 { return _.to_le_bytes(); }
    fn half_to_be_bytes(): [2]u8 { return _.to_be_bytes(); }
    fn half_to_ne_bytes(): [2]u8 { return _.to_ne_bytes(); }
}

impl HalfFloat for Bf16 {
    fn half_to_bits(): u16 { return _.to_bits(); }
    fn half_to_f32(): f32 { return _.to_f32(); }
    fn half_to_f64(): f64 { return _.to_f64(); }
    fn half_is_nan(): bool { return _.is_nan(); }
    fn half_is_infinite(): bool { return _.is_infinite(); }
    fn half_is_finite(): bool { return _.is_finite(); }
    fn half_is_normal(): bool { return _.is_normal(); }
    fn half_is_sign_positive(): bool { return _.is_sign_positive(); }
    fn half_is_sign_negative(): bool { return _.is_sign_negative(); }
    fn half_classify(): FpCategory { return _.classify(); }
    fn half_to_le_bytes(): [2]u8 { return _.to_le_bytes(); }
    fn half_to_be_bytes(): [2]u8 { return _.to_be_bytes(); }
    fn half_to_ne_bytes(): [2]u8 { return _.to_ne_bytes(); }
}

/// Converts a value to primitive numeric types (mirrors `num_traits::ToPrimitive`).
pub trait ToPrimitive {
    fn to_i64(): i64?;
    fn to_u64(): u64?;
    fn to_i8(): i8?;
    fn to_u8(): u8?;
    fn to_i16(): i16?;
    fn to_u16(): u16?;
    fn to_i32(): i32?;
    fn to_u32(): u32?;
    fn to_f32_opt(): f32?;
    fn to_f64_opt(): f64?;
}

/// Converts a numeric type to its byte representation (mirrors `num_traits::ToBytes`).
pub trait ToBytes {
    fn trait_to_be_bytes(): [2]u8;
    fn trait_to_le_bytes(): [2]u8;
    fn trait_to_ne_bytes(): [2]u8;
}

/// Additive identity predicate (mirrors `num_traits::Zero`).
pub trait Zero {
    fn trait_is_zero(): bool;
}

/// Signed numeric operations (mirrors `num_traits::Signed`).
pub trait Signed {
    fn trait_is_positive(): bool;
    fn trait_is_negative(): bool;
}

/// Byte-level zeroable/pod marker trait (mirrors `bytemuck::Zeroable` & `bytemuck::Pod`).
pub trait ZeroablePod {
    fn is_zero_bits(): bool;
}

impl ZeroablePod for F16 {
    fn is_zero_bits(): bool {
        return _.bits == 0;
    }
}

impl ZeroablePod for Bf16 {
    fn is_zero_bits(): bool {
        return _.bits == 0;
    }
}

/// Decode an IEEE 754 `f32` into `(mantissa, exponent, sign)` matching `num_traits::Float::integer_decode`.
pub fn f32_integer_decode(val: f32): DecodedFloat {
    const bits: u32 = @bitCast(val);
    const sign: i8 = if ((bits >> 31) == 0) 1 else -1;
    let exponent: i16 = ((bits >> 23) & 0xFF) as i16;
    const raw_mant: u32 = bits & 0x007FFFFF;
    let mantissa: u64 = 0;
    if (exponent == 0) {
        mantissa = (raw_mant << 1) as u64;
    } else {
        mantissa = (raw_mant | 0x00800000) as u64;
    }
    exponent = exponent - (127 + 23);
    return DecodedFloat {
        mantissa: mantissa,
        exponent: exponent,
        sign: sign,
    };
}

/// Safe `f32 -> i64` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_i64_opt(x: f32): i64? {
    if (std.math.isNan(x) || std.math.isInf(x)) {
        return null;
    }
    if (x < -9223372036854775808.0 || x >= 9223372036854775808.0) {
        return null;
    }
    return @intFromFloat(x);
}

/// Safe `f32 -> u64` conversion returning `null` on NaN, negative, or out-of-range values.
pub fn f32_to_u64_opt(x: f32): u64? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < 0.0) {
        return null;
    }
    if (x >= 18446744073709551616.0) {
        return null;
    }
    return @intFromFloat(x);
}

/// Safe `f32 -> i8` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_i8_opt(x: f32): i8? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < -128.0 || x > 127.0) {
        return null;
    }
    const v: i32 = @intFromFloat(x);
    if (v < -128 || v > 127) {
        return null;
    }
    return v as i8;
}

/// Safe `f32 -> u8` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_u8_opt(x: f32): u8? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < 0.0 || x > 255.0) {
        return null;
    }
    const v: i32 = @intFromFloat(x);
    if (v < 0 || v > 255) {
        return null;
    }
    return v as u8;
}

/// Safe `f32 -> i16` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_i16_opt(x: f32): i16? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < -32768.0 || x > 32767.0) {
        return null;
    }
    const v: i32 = @intFromFloat(x);
    if (v < -32768 || v > 32767) {
        return null;
    }
    return v as i16;
}

/// Safe `f32 -> u16` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_u16_opt(x: f32): u16? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < 0.0 || x > 65535.0) {
        return null;
    }
    const v: i32 = @intFromFloat(x);
    if (v < 0 || v > 65535) {
        return null;
    }
    return v as u16;
}

/// Safe `f32 -> i32` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_i32_opt(x: f32): i32? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < -2147483648.0 || x >= 2147483648.0) {
        return null;
    }
    return @intFromFloat(x);
}

/// Safe `f32 -> u32` conversion returning `null` on NaN or out-of-range values.
pub fn f32_to_u32_opt(x: f32): u32? {
    if (std.math.isNan(x) || std.math.isInf(x) || x < 0.0 || x >= 4294967296.0) {
        return null;
    }
    return @intFromFloat(x);
}

/// Compute integer power `base^exp` for `f32` via exponentiation by squaring.
pub fn f32_powi(base: f32, exp: i32): f32 {
    if (exp == 0) {
        return 1.0;
    }
    let b: f32 = base;
    let e: i64 = exp as i64;
    if (e < 0) {
        b = 1.0 / b;
        e = -e;
    }
    let res: f32 = 1.0;
    while (e > 0) {
        if ((e & 1) != 0) {
            res = res * b;
        }
        b = b * b;
        e = e >> 1;
    }
    return res;
}

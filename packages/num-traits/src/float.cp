// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Floating-point and real-number traits (`FloatCore`, `Float`, `FloatConst`,
/// `TotalOrder`, `Real`), IEEE 754 classification, `integer_decode`, and
/// mathematical constants.
///
/// Mirrors `num-traits/src/float.rs` and `num-traits/src/real.rs` (v0.2.19).

import { FEATURE_STD, FEATURE_LIBM } from "./identities.cp";
import {
    F32_MIN, F32_MAX, F32_MIN_POSITIVE, F32_EPSILON,
    F64_MIN, F64_MAX, F64_MIN_POSITIVE, F64_EPSILON,
} from "./bounds.cp";

// ============================================================================
// Supporting IEEE 754 Types (`FpCategory`, `Ordering`, `IntegerDecode`, `SinCos`)
// ============================================================================

/// A classification of floating point numbers (mirrors `core::num::FpCategory`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FpCategory {
    /// "Not a Number", often obtained by dividing by zero.
    Nan,
    /// Positive or negative infinity.
    Infinite,
    /// Positive or negative zero.
    Zero,
    /// De-normalized floating point representation (less precise than `Normal`).
    Subnormal,
    /// A regular floating point number.
    Normal,
}

/// Total ordering result (mirrors `core::cmp::Ordering`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    /// Left operand is strictly less than right operand.
    Less,
    /// Left operand equals right operand.
    Equal,
    /// Left operand is strictly greater than right operand.
    Greater,
}

/// Decoded IEEE 754 mantissa, exponent, and sign tuple `(mantissa, exponent, sign)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IntegerDecode {
    /// Unsigned significand (mantissa) bits.
    pub mantissa: u64,
    /// Unbiased base-2 exponent.
    pub exponent: i16,
    /// Sign: `1` for positive, `-1` for negative.
    pub sign: i8,
}

/// Simultaneous `(sin(x), cos(x))` pair returned by `sin_cos()`.
@[Copy, Clone, PartialEq, Debug]
pub struct SinCos<T> {
    /// Sine component `sin(x)`.
    pub sin: T,
    /// Cosine component `cos(x)`.
    pub cos: T,
}

// ============================================================================
// FloatCore Trait (no_std IEEE 754 core)
// ============================================================================

/// Generic trait for floating point numbers that works with `no_std`.
///
/// This trait implements a subset of the `Float` trait which does not depend on
/// transcendental libm/std functions.
pub trait FloatCore {
    /// Returns positive infinity.
    static fn infinity(): Self;
    /// Returns negative infinity.
    static fn neg_infinity(): Self;
    /// Returns `NaN`.
    static fn nan(): Self;
    /// Returns `-0.0`.
    static fn neg_zero(): Self;
    /// Returns the smallest finite value that this type can represent.
    static fn min_value(): Self;
    /// Returns the smallest positive, normalized value that this type can represent.
    static fn min_positive_value(): Self;
    /// Returns machine epsilon, the difference between `1.0` and the next representable value.
    static fn epsilon(): Self;
    /// Returns the largest finite value that this type can represent.
    static fn max_value(): Self;

    /// Returns `true` if this value is `NaN` and `false` otherwise.
    fn is_nan(): bool;
    /// Returns `true` if this value is positive or negative infinity.
    fn is_infinite(): bool;
    /// Returns `true` if this number is neither infinite nor `NaN`.
    fn is_finite(): bool;
    /// Returns `true` if the number is neither zero, infinite, subnormal, or `NaN`.
    fn is_normal(): bool;
    /// Returns `true` if the number is subnormal.
    fn is_subnormal(): bool;
    /// Returns the floating point category of the number.
    fn classify(): FpCategory;

    /// Returns the largest integer less than or equal to a number.
    fn floor(): Self;
    /// Returns the smallest integer greater than or equal to a number.
    fn ceil(): Self;
    /// Returns the nearest integer to a number. Half-way cases round away from `0.0`.
    fn round(): Self;
    /// Return the integer part of a number.
    fn trunc(): Self;
    /// Returns the fractional part of a number.
    fn fract(): Self;
    /// Computes the absolute value of `self`. Returns `NaN` if `self` is `NaN`.
    fn abs(): Self;
    /// Returns a number that represents the sign of `self`.
    fn signum(): Self;
    /// Returns `true` if `self` is positive, including `+0.0` and `INFINITY`.
    fn is_sign_positive(): bool;
    /// Returns `true` if `self` is negative, including `-0.0` and `NEG_INFINITY`.
    fn is_sign_negative(): bool;

    /// Returns the minimum of two numbers (IEEE 754-2008 `minNum`).
    fn min(other: Self): Self;
    /// Returns the maximum of two numbers (IEEE 754-2008 `maxNum`).
    fn max(other: Self): Self;
    /// Restrict a value to a certain interval unless it is `NaN`.
    fn clamp(min_val: Self, max_val: Self): Self;
    /// Takes the reciprocal (inverse) of a number, `1/x`.
    fn recip(): Self;
    /// Raise a number to an integer power.
    fn powi(exp: i32): Self;
    /// Converts radians to degrees.
    fn to_degrees(): Self;
    /// Converts degrees to radians.
    fn to_radians(): Self;
    /// Returns the mantissa, base 2 exponent, and sign as integers.
    fn integer_decode(): IntegerDecode;
}

// ============================================================================
// Float Trait (Full IEEE 754 + Transcendental Operations)
// ============================================================================

/// Generic trait for floating point numbers (mirrors `num_traits::Float`).
@cfg(FEATURE_STD)
pub trait Float {
    /// Returns `NaN`.
    static fn nan(): Self;
    /// Returns positive infinity.
    static fn infinity(): Self;
    /// Returns negative infinity.
    static fn neg_infinity(): Self;
    /// Returns `-0.0`.
    static fn neg_zero(): Self;
    /// Returns the smallest finite value.
    static fn min_value(): Self;
    /// Returns the smallest positive normal value.
    static fn min_positive_value(): Self;
    /// Returns machine epsilon.
    static fn epsilon(): Self;
    /// Returns the largest finite value.
    static fn max_value(): Self;

    /// Returns `true` if `self` is `NaN`.
    fn is_nan(): bool;
    /// Returns `true` if `self` is infinite.
    fn is_infinite(): bool;
    /// Returns `true` if `self` is finite.
    fn is_finite(): bool;
    /// Returns `true` if `self` is normal.
    fn is_normal(): bool;
    /// Returns `true` if `self` is subnormal.
    fn is_subnormal(): bool;
    /// Classifies `self` into an `FpCategory`.
    fn classify(): FpCategory;

    /// Largest integer `<= self`.
    fn floor(): Self;
    /// Smallest integer `>= self`.
    fn ceil(): Self;
    /// Nearest integer, rounding half-way away from zero.
    fn round(): Self;
    /// Truncates fractional part toward zero.
    fn trunc(): Self;
    /// Fractional part `self - self.trunc()`.
    fn fract(): Self;
    /// Absolute value.
    fn abs(): Self;
    /// Sign of `self` (`1.0`, `-1.0`, or `NaN`).
    fn signum(): Self;
    /// `true` if sign bit is positive.
    fn is_sign_positive(): bool;
    /// `true` if sign bit is negative.
    fn is_sign_negative(): bool;

    /// Fused multiply-add: computes `(self * a) + b` with one rounding error.
    fn mul_add(a: Self, b: Self): Self;
    /// Reciprocal `1.0 / self`.
    fn recip(): Self;
    /// Integer power `self^n`.
    fn powi(n: i32): Self;
    /// Floating-point power `self^n`.
    fn powf(n: Self): Self;
    /// Square root `sqrt(self)`.
    fn sqrt(): Self;
    /// Exponential `e^self`.
    fn exp(): Self;
    /// Base-2 exponential `2^self`.
    fn exp2(): Self;
    /// Natural logarithm `ln(self)`.
    fn ln(): Self;
    /// Logarithm with arbitrary base `log_base(self)`.
    fn log(base: Self): Self;
    /// Base-2 logarithm `log2(self)`.
    fn log2(): Self;
    /// Base-10 logarithm `log10(self)`.
    fn log10(): Self;
    /// Converts radians to degrees.
    fn to_degrees(): Self;
    /// Converts degrees to radians.
    fn to_radians(): Self;

    /// Returns the maximum of `self` and `other`.
    fn max(other: Self): Self;
    /// Returns the minimum of `self` and `other`.
    fn min(other: Self): Self;
    /// Clamps `self` to `[min_val, max_val]`.
    fn clamp(min_val: Self, max_val: Self): Self;
    /// Positive difference `max(self - other, 0.0)`.
    fn abs_sub(other: Self): Self;
    /// Cube root `cbrt(self)`.
    fn cbrt(): Self;
    /// Euclidean hypotenuse `sqrt(self^2 + other^2)`.
    fn hypot(other: Self): Self;

    /// Sine of `self` (in radians).
    fn sin(): Self;
    /// Cosine of `self` (in radians).
    fn cos(): Self;
    /// Tangent of `self` (in radians).
    fn tan(): Self;
    /// Arcsine of `self`.
    fn asin(): Self;
    /// Arccosine of `self`.
    fn acos(): Self;
    /// Arctangent of `self`.
    fn atan(): Self;
    /// Four-quadrant arctangent `atan2(self, other)`.
    fn atan2(other: Self): Self;
    /// Simultaneously computes `(sin(self), cos(self))`.
    fn sin_cos(): SinCos<Self>;
    /// Computes `e^self - 1` accurately for small `self`.
    fn exp_m1(): Self;
    /// Computes `ln(1 + self)` accurately for small `self`.
    fn ln_1p(): Self;
    /// Hyperbolic sine `sinh(self)`.
    fn sinh(): Self;
    /// Hyperbolic cosine `cosh(self)`.
    fn cosh(): Self;
    /// Hyperbolic tangent `tanh(self)`.
    fn tanh(): Self;
    /// Inverse hyperbolic sine `asinh(self)`.
    fn asinh(): Self;
    /// Inverse hyperbolic cosine `acosh(self)`.
    fn acosh(): Self;
    /// Inverse hyperbolic tangent `atanh(self)`.
    fn atanh(): Self;

    /// Returns `(mantissa, exponent, sign)` integer decomposition.
    fn integer_decode(): IntegerDecode;
    /// Returns a number composed of the magnitude of `self` and the sign of `sign`.
    fn copysign(sign: Self): Self;
}

// ============================================================================
// Real Trait (mirrors `num-traits/src/real.rs`)
// ============================================================================

/// A trait for real number types that do not necessarily have `NaN` or `Infinity`
/// (mirrors `num_traits::real::Real`).
@cfg(FEATURE_STD)
pub trait Real {
    /// Returns the smallest finite value.
    static fn min_value(): Self;
    /// Returns the smallest positive normal value.
    static fn min_positive_value(): Self;
    /// Returns machine epsilon.
    static fn epsilon(): Self;
    /// Returns the largest finite value.
    static fn max_value(): Self;
    /// Largest integer `<= self`.
    fn floor(): Self;
    /// Smallest integer `>= self`.
    fn ceil(): Self;
    /// Nearest integer.
    fn round(): Self;
    /// Truncates toward zero.
    fn trunc(): Self;
    /// Fractional part.
    fn fract(): Self;
    /// Absolute value.
    fn abs(): Self;
    /// Sign of `self`.
    fn signum(): Self;
    /// `true` if positive.
    fn is_sign_positive(): bool;
    /// `true` if negative.
    fn is_sign_negative(): bool;
    /// Fused multiply-add `(self * a) + b`.
    fn mul_add(a: Self, b: Self): Self;
    /// Reciprocal `1 / self`.
    fn recip(): Self;
    /// Integer power `self^n`.
    fn powi(n: i32): Self;
    /// Real power `self^n`.
    fn powf(n: Self): Self;
    /// Square root.
    fn sqrt(): Self;
    /// Natural exponential `e^self`.
    fn exp(): Self;
    /// Base-2 exponential `2^self`.
    fn exp2(): Self;
    /// Natural logarithm.
    fn ln(): Self;
    /// Logarithm with arbitrary base.
    fn log(base: Self): Self;
    /// Base-2 logarithm.
    fn log2(): Self;
    /// Base-10 logarithm.
    fn log10(): Self;
    /// Radians to degrees.
    fn to_degrees(): Self;
    /// Degrees to radians.
    fn to_radians(): Self;
    /// Maximum of `self` and `other`.
    fn max(other: Self): Self;
    /// Minimum of `self` and `other`.
    fn min(other: Self): Self;
    /// Positive difference `max(self - other, 0)`.
    fn abs_sub(other: Self): Self;
    /// Cube root.
    fn cbrt(): Self;
    /// Euclidean hypotenuse.
    fn hypot(other: Self): Self;
    /// Sine.
    fn sin(): Self;
    /// Cosine.
    fn cos(): Self;
    /// Tangent.
    fn tan(): Self;
    /// Arcsine.
    fn asin(): Self;
    /// Arccosine.
    fn acos(): Self;
    /// Arctangent.
    fn atan(): Self;
    /// Four-quadrant arctangent.
    fn atan2(other: Self): Self;
    /// Simultaneous `(sin, cos)`.
    fn sin_cos(): SinCos<Self>;
    /// `exp(self) - 1`.
    fn exp_m1(): Self;
    /// `ln(1 + self)`.
    fn ln_1p(): Self;
    /// Hyperbolic sine.
    fn sinh(): Self;
    /// Hyperbolic cosine.
    fn cosh(): Self;
    /// Hyperbolic tangent.
    fn tanh(): Self;
    /// Inverse hyperbolic sine.
    fn asinh(): Self;
    /// Inverse hyperbolic cosine.
    fn acosh(): Self;
    /// Inverse hyperbolic tangent.
    fn atanh(): Self;
}

// ============================================================================
// FloatConst Trait (ported from `float_const_impl!`)
// ============================================================================

/// Mathematical constants for floating-point types (mirrors `num_traits::FloatConst`).
/// Ported from Rust `macro_rules! float_const_impl!` (`num-traits/src/float.rs`).
pub trait FloatConst {
    /// Return Euler's number `e`.
    static fn E(): Self;
    /// Return `1.0 / pi`.
    static fn FRAC_1_PI(): Self;
    /// Return `1.0 / sqrt(2.0)`.
    static fn FRAC_1_SQRT_2(): Self;
    /// Return `2.0 / pi`.
    static fn FRAC_2_PI(): Self;
    /// Return `2.0 / sqrt(pi)`.
    static fn FRAC_2_SQRT_PI(): Self;
    /// Return `pi / 2.0`.
    static fn FRAC_PI_2(): Self;
    /// Return `pi / 3.0`.
    static fn FRAC_PI_3(): Self;
    /// Return `pi / 4.0`.
    static fn FRAC_PI_4(): Self;
    /// Return `pi / 6.0`.
    static fn FRAC_PI_6(): Self;
    /// Return `pi / 8.0`.
    static fn FRAC_PI_8(): Self;
    /// Return `ln(10.0)`.
    static fn LN_10(): Self;
    /// Return `ln(2.0)`.
    static fn LN_2(): Self;
    /// Return `log10(e)`.
    static fn LOG10_E(): Self;
    /// Return `log2(e)`.
    static fn LOG2_E(): Self;
    /// Return Archimedes' constant `pi`.
    static fn PI(): Self;
    /// Return `sqrt(2.0)`.
    static fn SQRT_2(): Self;
    /// Return the full circle constant `tau = 2 * pi`.
    static fn TAU(): Self;
    /// Return `log10(2.0)`.
    static fn LOG10_2(): Self;
    /// Return `log2(10.0)`.
    static fn LOG2_10(): Self;
}

// ============================================================================
// TotalOrder Trait (ported from `totalorder_impl!`)
// ============================================================================

/// Trait for floating point numbers that provide the IEEE 754 (2008 revision)
/// `totalOrder` predicate (mirrors `num_traits::float::TotalOrder`).
pub trait TotalOrder {
    /// Returns the total ordering between `self` and `other`.
    fn total_cmp(other: Self): Ordering;
}

// ============================================================================
// Migrated Rust Macros (`float_impl_std!`, `float_impl_libm!`, `totalorder_impl!`)
// ============================================================================

/// Ported from `num-traits/src/float.rs::FloatCore::powi` (exponentiation by squaring).
pub fn floatPowi(comptime T: type, base: T, exp: i32): T {
    let x: T = base;
    let e: i32 = exp;
    if (e == 0) { return 1.0 as T; }
    if (e < 0) {
        x = (1.0 as T) / x;
        if (e == -2147483647 - 1) {
            let half: T = floatPowi(T, x, 1073741824);
            return half * half;
        }
        e = -e;
    }
    let acc: T = 1.0 as T;
    let cur: T = x;
    let uexp: u32 = e as u32;
    while (uexp > 0) {
        if ((uexp & 1) == 1) {
            acc = acc * cur;
        }
        uexp = uexp >> 1;
        if (uexp > 0) {
            cur = cur * cur;
        }
    }
    return acc;
}

/// Ported from `num-traits/src/float.rs::FloatCore::classify`.
pub fn floatClassify(comptime T: type, x: T): FpCategory {
    if (std.math.isNan(x)) { return FpCategory.Nan; }
    if (std.math.isInf(x)) { return FpCategory.Infinite; }
    if (x == (0.0 as T)) { return FpCategory.Zero; }
    let ax: T = @abs(x);
    if (ax < std.math.floatMin(T)) { return FpCategory.Subnormal; }
    return FpCategory.Normal;
}

/// Ported from `num-traits/src/float.rs::FloatCore::min` (IEEE 754-2008 minNum).
pub fn floatMin(comptime T: type, a: T, b: T): T {
    if (std.math.isNan(a)) { return b; }
    if (std.math.isNan(b)) { return a; }
    if (a < b) { return a; }
    return b;
}

/// Ported from `num-traits/src/float.rs::FloatCore::max` (IEEE 754-2008 maxNum).
pub fn floatMax(comptime T: type, a: T, b: T): T {
    if (std.math.isNan(a)) { return b; }
    if (std.math.isNan(b)) { return a; }
    if (a > b) { return a; }
    return b;
}

/// Ported from `num-traits/src/float.rs::FloatCore::clamp`.
pub fn floatClamp(comptime T: type, val: T, min_val: T, max_val: T): T {
    if (std.math.isNan(val)) { return val; }
    if (val < min_val) { return min_val; }
    if (val > max_val) { return max_val; }
    return val;
}

/// Ported from `num-traits/src/float.rs::f32::integer_decode`.
pub fn f32IntegerDecode(x: f32): IntegerDecode {
    let bits: u32 = @bitCast(x);
    let sign: i8 = if ((bits >> 31) == 0) { 1 } else { -1 };
    let exponent: i16 = ((bits >> 23) & 0xFF) as i16;
    let mantissa: u64 = if (exponent == 0) {
        ((bits & 0x7FFFFF) << 1) as u64
    } else {
        ((bits & 0x7FFFFF) | 0x800000) as u64
    };
    let unbiased: i16 = exponent - (127 + 23);
    return IntegerDecode{ mantissa: mantissa, exponent: unbiased, sign: sign };
}

/// Ported from `num-traits/src/float.rs::f64::integer_decode`.
pub fn f64IntegerDecode(x: f64): IntegerDecode {
    let bits: u64 = @bitCast(x);
    let sign: i8 = if ((bits >> 63) == 0) { 1 } else { -1 };
    let exponent: i16 = ((bits >> 52) & 0x7FF) as i16;
    let mantissa: u64 = if (exponent == 0) {
        (bits & 0x000FFFFFFFFFFFFF) << 1
    } else {
        (bits & 0x000FFFFFFFFFFFFF) | 0x0010000000000000
    };
    let unbiased: i16 = exponent - (1023 + 52);
    return IntegerDecode{ mantissa: mantissa, exponent: unbiased, sign: sign };
}

/// Ported from Rust `macro_rules! totalorder_impl!` (`num-traits/src/float.rs`).
/// IEEE 754-2008 `totalOrder` comparison for `f32`.
pub fn f32TotalCmp(a: f32, b: f32): Ordering {
    let left_raw: i32 = @bitCast(a);
    let right_raw: i32 = @bitCast(b);
    let left_mask: i32 = (((left_raw >> 31) as u32) >> 1) as i32;
    let right_mask: i32 = (((right_raw >> 31) as u32) >> 1) as i32;
    let left: i32 = left_raw ^ left_mask;
    let right: i32 = right_raw ^ right_mask;
    if (left < right) { return Ordering.Less; }
    if (left > right) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Ported from Rust `macro_rules! totalorder_impl!` (`num-traits/src/float.rs`).
/// IEEE 754-2008 `totalOrder` comparison for `f64`.
pub fn f64TotalCmp(a: f64, b: f64): Ordering {
    let left_raw: i64 = @bitCast(a);
    let right_raw: i64 = @bitCast(b);
    let left_mask: i64 = (((left_raw >> 63) as u64) >> 1) as i64;
    let right_mask: i64 = (((right_raw >> 63) as u64) >> 1) as i64;
    let left: i64 = left_raw ^ left_mask;
    let right: i64 = right_raw ^ right_mask;
    if (left < right) { return Ordering.Less; }
    if (left > right) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Ported from Rust `macro_rules! float_impl_std!` & `float_impl_libm!` (`num-traits/src/float.rs`).
/// Computes `max(a - b, 0.0)` with `NaN` propagation.
pub fn floatAbsSub(comptime T: type, a: T, b: T): T {
    if (std.math.isNan(a) || std.math.isNan(b)) { return std.math.nan(T); }
    if (a <= b) { return 0.0 as T; }
    return a - b;
}

// ============================================================================
// Concrete Implementations for `f32` and `f64`
// ============================================================================

impl FloatCore for f32 {
    pub static fn infinity(): f32 { return std.math.inf(f32); }
    pub static fn neg_infinity(): f32 { return -std.math.inf(f32); }
    pub static fn nan(): f32 { return std.math.nan(f32); }
    pub static fn neg_zero(): f32 { return -0.0; }
    pub static fn min_value(): f32 { return F32_MIN; }
    pub static fn min_positive_value(): f32 { return F32_MIN_POSITIVE; }
    pub static fn epsilon(): f32 { return F32_EPSILON; }
    pub static fn max_value(): f32 { return F32_MAX; }
    pub fn is_nan(): bool { return std.math.isNan(_); }
    pub fn is_infinite(): bool { return std.math.isInf(_); }
    pub fn is_finite(): bool { return std.math.isFinite(_); }
    pub fn is_normal(): bool { return floatClassify(f32, _) == FpCategory.Normal; }
    pub fn is_subnormal(): bool { return floatClassify(f32, _) == FpCategory.Subnormal; }
    pub fn classify(): FpCategory { return floatClassify(f32, _); }
    pub fn floor(): f32 { return @floor(_); }
    pub fn ceil(): f32 { return @ceil(_); }
    pub fn round(): f32 { return @round(_); }
    pub fn trunc(): f32 { return @trunc(_); }
    pub fn fract(): f32 { return if (std.math.isInf(_)) { std.math.nan(f32) } else { _ - @trunc(_) }; }
    pub fn abs(): f32 { return @abs(_); }
    pub fn signum(): f32 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn min(other: f32): f32 { return floatMin(f32, _, other); }
    pub fn max(other: f32): f32 { return floatMax(f32, _, other); }
    pub fn clamp(min_val: f32, max_val: f32): f32 { return floatClamp(f32, _, min_val, max_val); }
    pub fn recip(): f32 { return 1.0 / _; }
    pub fn powi(exp: i32): f32 { return floatPowi(f32, _, exp); }
    pub fn to_degrees(): f32 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f32 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn integer_decode(): IntegerDecode { return f32IntegerDecode(_); }
}

impl FloatCore for f64 {
    pub static fn infinity(): f64 { return std.math.inf(f64); }
    pub static fn neg_infinity(): f64 { return -std.math.inf(f64); }
    pub static fn nan(): f64 { return std.math.nan(f64); }
    pub static fn neg_zero(): f64 { return -0.0; }
    pub static fn min_value(): f64 { return F64_MIN; }
    pub static fn min_positive_value(): f64 { return F64_MIN_POSITIVE; }
    pub static fn epsilon(): f64 { return F64_EPSILON; }
    pub static fn max_value(): f64 { return F64_MAX; }
    pub fn is_nan(): bool { return std.math.isNan(_); }
    pub fn is_infinite(): bool { return std.math.isInf(_); }
    pub fn is_finite(): bool { return std.math.isFinite(_); }
    pub fn is_normal(): bool { return floatClassify(f64, _) == FpCategory.Normal; }
    pub fn is_subnormal(): bool { return floatClassify(f64, _) == FpCategory.Subnormal; }
    pub fn classify(): FpCategory { return floatClassify(f64, _); }
    pub fn floor(): f64 { return @floor(_); }
    pub fn ceil(): f64 { return @ceil(_); }
    pub fn round(): f64 { return @round(_); }
    pub fn trunc(): f64 { return @trunc(_); }
    pub fn fract(): f64 { return if (std.math.isInf(_)) { std.math.nan(f64) } else { _ - @trunc(_) }; }
    pub fn abs(): f64 { return @abs(_); }
    pub fn signum(): f64 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn min(other: f64): f64 { return floatMin(f64, _, other); }
    pub fn max(other: f64): f64 { return floatMax(f64, _, other); }
    pub fn clamp(min_val: f64, max_val: f64): f64 { return floatClamp(f64, _, min_val, max_val); }
    pub fn recip(): f64 { return 1.0 / _; }
    pub fn powi(exp: i32): f64 { return floatPowi(f64, _, exp); }
    pub fn to_degrees(): f64 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f64 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn integer_decode(): IntegerDecode { return f64IntegerDecode(_); }
}

@cfg(FEATURE_STD)
impl Float for f32 {
    pub static fn nan(): f32 { return std.math.nan(f32); }
    pub static fn infinity(): f32 { return std.math.inf(f32); }
    pub static fn neg_infinity(): f32 { return -std.math.inf(f32); }
    pub static fn neg_zero(): f32 { return -0.0; }
    pub static fn min_value(): f32 { return F32_MIN; }
    pub static fn min_positive_value(): f32 { return F32_MIN_POSITIVE; }
    pub static fn epsilon(): f32 { return F32_EPSILON; }
    pub static fn max_value(): f32 { return F32_MAX; }
    pub fn is_nan(): bool { return std.math.isNan(_); }
    pub fn is_infinite(): bool { return std.math.isInf(_); }
    pub fn is_finite(): bool { return std.math.isFinite(_); }
    pub fn is_normal(): bool { return floatClassify(f32, _) == FpCategory.Normal; }
    pub fn is_subnormal(): bool { return floatClassify(f32, _) == FpCategory.Subnormal; }
    pub fn classify(): FpCategory { return floatClassify(f32, _); }
    pub fn floor(): f32 { return @floor(_); }
    pub fn ceil(): f32 { return @ceil(_); }
    pub fn round(): f32 { return @round(_); }
    pub fn trunc(): f32 { return @trunc(_); }
    pub fn fract(): f32 { return _ - @trunc(_); }
    pub fn abs(): f32 { return @abs(_); }
    pub fn signum(): f32 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn mul_add(a: f32, b: f32): f32 { return @mulAdd(f32, _, a, b); }
    pub fn recip(): f32 { return 1.0 / _; }
    pub fn powi(n: i32): f32 { return floatPowi(f32, _, n); }
    pub fn powf(n: f32): f32 { return std.math.pow(f32, _, n); }
    pub fn sqrt(): f32 { return @sqrt(_); }
    pub fn exp(): f32 { return @exp(_); }
    pub fn exp2(): f32 { return @exp2(_); }
    pub fn ln(): f32 { return @log(_); }
    pub fn log(base: f32): f32 { return @log(_) / @log(base); }
    pub fn log2(): f32 { return @log2(_); }
    pub fn log10(): f32 { return @log10(_); }
    pub fn to_degrees(): f32 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f32 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn max(other: f32): f32 { return floatMax(f32, _, other); }
    pub fn min(other: f32): f32 { return floatMin(f32, _, other); }
    pub fn clamp(min_val: f32, max_val: f32): f32 { return floatClamp(f32, _, min_val, max_val); }
    pub fn abs_sub(other: f32): f32 { return floatAbsSub(f32, _, other); }
    pub fn cbrt(): f32 { return std.math.cbrt(_); }
    pub fn hypot(other: f32): f32 { return std.math.hypot(_, other); }
    pub fn sin(): f32 { return @sin(_); }
    pub fn cos(): f32 { return @cos(_); }
    pub fn tan(): f32 { return @tan(_); }
    pub fn asin(): f32 { return std.math.asin(_); }
    pub fn acos(): f32 { return std.math.acos(_); }
    pub fn atan(): f32 { return std.math.atan(_); }
    pub fn atan2(other: f32): f32 { return std.math.atan2(_, other); }
    pub fn sin_cos(): SinCos<f32> { return SinCos<f32>{ sin: @sin(_), cos: @cos(_) }; }
    pub fn exp_m1(): f32 { return std.math.expm1(_); }
    pub fn ln_1p(): f32 { return std.math.log1p(_); }
    pub fn sinh(): f32 { return std.math.sinh(_); }
    pub fn cosh(): f32 { return std.math.cosh(_); }
    pub fn tanh(): f32 { return std.math.tanh(_); }
    pub fn asinh(): f32 { return std.math.asinh(_); }
    pub fn acosh(): f32 { return std.math.acosh(_); }
    pub fn atanh(): f32 { return std.math.atanh(_); }
    pub fn integer_decode(): IntegerDecode { return f32IntegerDecode(_); }
    pub fn copysign(sign: f32): f32 { return std.math.copysign(_, sign); }
}

@cfg(FEATURE_STD)
impl Float for f64 {
    pub static fn nan(): f64 { return std.math.nan(f64); }
    pub static fn infinity(): f64 { return std.math.inf(f64); }
    pub static fn neg_infinity(): f64 { return -std.math.inf(f64); }
    pub static fn neg_zero(): f64 { return -0.0; }
    pub static fn min_value(): f64 { return F64_MIN; }
    pub static fn min_positive_value(): f64 { return F64_MIN_POSITIVE; }
    pub static fn epsilon(): f64 { return F64_EPSILON; }
    pub static fn max_value(): f64 { return F64_MAX; }
    pub fn is_nan(): bool { return std.math.isNan(_); }
    pub fn is_infinite(): bool { return std.math.isInf(_); }
    pub fn is_finite(): bool { return std.math.isFinite(_); }
    pub fn is_normal(): bool { return floatClassify(f64, _) == FpCategory.Normal; }
    pub fn is_subnormal(): bool { return floatClassify(f64, _) == FpCategory.Subnormal; }
    pub fn classify(): FpCategory { return floatClassify(f64, _); }
    pub fn floor(): f64 { return @floor(_); }
    pub fn ceil(): f64 { return @ceil(_); }
    pub fn round(): f64 { return @round(_); }
    pub fn trunc(): f64 { return @trunc(_); }
    pub fn fract(): f64 { return _ - @trunc(_); }
    pub fn abs(): f64 { return @abs(_); }
    pub fn signum(): f64 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn mul_add(a: f64, b: f64): f64 { return @mulAdd(f64, _, a, b); }
    pub fn recip(): f64 { return 1.0 / _; }
    pub fn powi(n: i32): f64 { return floatPowi(f64, _, n); }
    pub fn powf(n: f64): f64 { return std.math.pow(f64, _, n); }
    pub fn sqrt(): f64 { return @sqrt(_); }
    pub fn exp(): f64 { return @exp(_); }
    pub fn exp2(): f64 { return @exp2(_); }
    pub fn ln(): f64 { return @log(_); }
    pub fn log(base: f64): f64 { return @log(_) / @log(base); }
    pub fn log2(): f64 { return @log2(_); }
    pub fn log10(): f64 { return @log10(_); }
    pub fn to_degrees(): f64 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f64 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn max(other: f64): f64 { return floatMax(f64, _, other); }
    pub fn min(other: f64): f64 { return floatMin(f64, _, other); }
    pub fn clamp(min_val: f64, max_val: f64): f64 { return floatClamp(f64, _, min_val, max_val); }
    pub fn abs_sub(other: f64): f64 { return floatAbsSub(f64, _, other); }
    pub fn cbrt(): f64 { return std.math.cbrt(_); }
    pub fn hypot(other: f64): f64 { return std.math.hypot(_, other); }
    pub fn sin(): f64 { return @sin(_); }
    pub fn cos(): f64 { return @cos(_); }
    pub fn tan(): f64 { return @tan(_); }
    pub fn asin(): f64 { return std.math.asin(_); }
    pub fn acos(): f64 { return std.math.acos(_); }
    pub fn atan(): f64 { return std.math.atan(_); }
    pub fn atan2(other: f64): f64 { return std.math.atan2(_, other); }
    pub fn sin_cos(): SinCos<f64> { return SinCos<f64>{ sin: @sin(_), cos: @cos(_) }; }
    pub fn exp_m1(): f64 { return std.math.expm1(_); }
    pub fn ln_1p(): f64 { return std.math.log1p(_); }
    pub fn sinh(): f64 { return std.math.sinh(_); }
    pub fn cosh(): f64 { return std.math.cosh(_); }
    pub fn tanh(): f64 { return std.math.tanh(_); }
    pub fn asinh(): f64 { return std.math.asinh(_); }
    pub fn acosh(): f64 { return std.math.acosh(_); }
    pub fn atanh(): f64 { return std.math.atanh(_); }
    pub fn integer_decode(): IntegerDecode { return f64IntegerDecode(_); }
    pub fn copysign(sign: f64): f64 { return std.math.copysign(_, sign); }
}

@cfg(FEATURE_STD)
impl Real for f32 {
    pub static fn min_value(): f32 { return F32_MIN; }
    pub static fn min_positive_value(): f32 { return F32_MIN_POSITIVE; }
    pub static fn epsilon(): f32 { return F32_EPSILON; }
    pub static fn max_value(): f32 { return F32_MAX; }
    pub fn floor(): f32 { return @floor(_); }
    pub fn ceil(): f32 { return @ceil(_); }
    pub fn round(): f32 { return @round(_); }
    pub fn trunc(): f32 { return @trunc(_); }
    pub fn fract(): f32 { return _ - @trunc(_); }
    pub fn abs(): f32 { return @abs(_); }
    pub fn signum(): f32 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn mul_add(a: f32, b: f32): f32 { return @mulAdd(f32, _, a, b); }
    pub fn recip(): f32 { return 1.0 / _; }
    pub fn powi(n: i32): f32 { return floatPowi(f32, _, n); }
    pub fn powf(n: f32): f32 { return std.math.pow(f32, _, n); }
    pub fn sqrt(): f32 { return @sqrt(_); }
    pub fn exp(): f32 { return @exp(_); }
    pub fn exp2(): f32 { return @exp2(_); }
    pub fn ln(): f32 { return @log(_); }
    pub fn log(base: f32): f32 { return @log(_) / @log(base); }
    pub fn log2(): f32 { return @log2(_); }
    pub fn log10(): f32 { return @log10(_); }
    pub fn to_degrees(): f32 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f32 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn max(other: f32): f32 { return floatMax(f32, _, other); }
    pub fn min(other: f32): f32 { return floatMin(f32, _, other); }
    pub fn abs_sub(other: f32): f32 { return floatAbsSub(f32, _, other); }
    pub fn cbrt(): f32 { return std.math.cbrt(_); }
    pub fn hypot(other: f32): f32 { return std.math.hypot(_, other); }
    pub fn sin(): f32 { return @sin(_); }
    pub fn cos(): f32 { return @cos(_); }
    pub fn tan(): f32 { return @tan(_); }
    pub fn asin(): f32 { return std.math.asin(_); }
    pub fn acos(): f32 { return std.math.acos(_); }
    pub fn atan(): f32 { return std.math.atan(_); }
    pub fn atan2(other: f32): f32 { return std.math.atan2(_, other); }
    pub fn sin_cos(): SinCos<f32> { return SinCos<f32>{ sin: @sin(_), cos: @cos(_) }; }
    pub fn exp_m1(): f32 { return std.math.expm1(_); }
    pub fn ln_1p(): f32 { return std.math.log1p(_); }
    pub fn sinh(): f32 { return std.math.sinh(_); }
    pub fn cosh(): f32 { return std.math.cosh(_); }
    pub fn tanh(): f32 { return std.math.tanh(_); }
    pub fn asinh(): f32 { return std.math.asinh(_); }
    pub fn acosh(): f32 { return std.math.acosh(_); }
    pub fn atanh(): f32 { return std.math.atanh(_); }
}

@cfg(FEATURE_STD)
impl Real for f64 {
    pub static fn min_value(): f64 { return F64_MIN; }
    pub static fn min_positive_value(): f64 { return F64_MIN_POSITIVE; }
    pub static fn epsilon(): f64 { return F64_EPSILON; }
    pub static fn max_value(): f64 { return F64_MAX; }
    pub fn floor(): f64 { return @floor(_); }
    pub fn ceil(): f64 { return @ceil(_); }
    pub fn round(): f64 { return @round(_); }
    pub fn trunc(): f64 { return @trunc(_); }
    pub fn fract(): f64 { return _ - @trunc(_); }
    pub fn abs(): f64 { return @abs(_); }
    pub fn signum(): f64 { return if (std.math.isNan(_)) { _ } else if (std.math.signbit(_)) { -1.0 } else { 1.0 }; }
    pub fn is_sign_positive(): bool { return !std.math.signbit(_); }
    pub fn is_sign_negative(): bool { return std.math.signbit(_); }
    pub fn mul_add(a: f64, b: f64): f64 { return @mulAdd(f64, _, a, b); }
    pub fn recip(): f64 { return 1.0 / _; }
    pub fn powi(n: i32): f64 { return floatPowi(f64, _, n); }
    pub fn powf(n: f64): f64 { return std.math.pow(f64, _, n); }
    pub fn sqrt(): f64 { return @sqrt(_); }
    pub fn exp(): f64 { return @exp(_); }
    pub fn exp2(): f64 { return @exp2(_); }
    pub fn ln(): f64 { return @log(_); }
    pub fn log(base: f64): f64 { return @log(_) / @log(base); }
    pub fn log2(): f64 { return @log2(_); }
    pub fn log10(): f64 { return @log10(_); }
    pub fn to_degrees(): f64 { return _ * (180.0 / 3.14159265358979323846); }
    pub fn to_radians(): f64 { return _ * (3.14159265358979323846 / 180.0); }
    pub fn max(other: f64): f64 { return floatMax(f64, _, other); }
    pub fn min(other: f64): f64 { return floatMin(f64, _, other); }
    pub fn abs_sub(other: f64): f64 { return floatAbsSub(f64, _, other); }
    pub fn cbrt(): f64 { return std.math.cbrt(_); }
    pub fn hypot(other: f64): f64 { return std.math.hypot(_, other); }
    pub fn sin(): f64 { return @sin(_); }
    pub fn cos(): f64 { return @cos(_); }
    pub fn tan(): f64 { return @tan(_); }
    pub fn asin(): f64 { return std.math.asin(_); }
    pub fn acos(): f64 { return std.math.acos(_); }
    pub fn atan(): f64 { return std.math.atan(_); }
    pub fn atan2(other: f64): f64 { return std.math.atan2(_, other); }
    pub fn sin_cos(): SinCos<f64> { return SinCos<f64>{ sin: @sin(_), cos: @cos(_) }; }
    pub fn exp_m1(): f64 { return std.math.expm1(_); }
    pub fn ln_1p(): f64 { return std.math.log1p(_); }
    pub fn sinh(): f64 { return std.math.sinh(_); }
    pub fn cosh(): f64 { return std.math.cosh(_); }
    pub fn tanh(): f64 { return std.math.tanh(_); }
    pub fn asinh(): f64 { return std.math.asinh(_); }
    pub fn acosh(): f64 { return std.math.acosh(_); }
    pub fn atanh(): f64 { return std.math.atanh(_); }
}

impl FloatConst for f32 {
    pub static fn E(): f32 { return 2.71828182845904523536; }
    pub static fn FRAC_1_PI(): f32 { return 0.31830988618379067154; }
    pub static fn FRAC_1_SQRT_2(): f32 { return 0.70710678118654752440; }
    pub static fn FRAC_2_PI(): f32 { return 0.63661977236758134308; }
    pub static fn FRAC_2_SQRT_PI(): f32 { return 1.12837916709551257390; }
    pub static fn FRAC_PI_2(): f32 { return 1.57079632679489661923; }
    pub static fn FRAC_PI_3(): f32 { return 1.04719755119659774615; }
    pub static fn FRAC_PI_4(): f32 { return 0.78539816339744830962; }
    pub static fn FRAC_PI_6(): f32 { return 0.52359877559829887308; }
    pub static fn FRAC_PI_8(): f32 { return 0.39269908169872415481; }
    pub static fn LN_10(): f32 { return 2.30258509299404568402; }
    pub static fn LN_2(): f32 { return 0.69314718055994530942; }
    pub static fn LOG10_E(): f32 { return 0.43429448190325182765; }
    pub static fn LOG2_E(): f32 { return 1.44269504088896340736; }
    pub static fn PI(): f32 { return 3.14159265358979323846; }
    pub static fn SQRT_2(): f32 { return 1.41421356237309504880; }
    pub static fn TAU(): f32 { return 6.28318530717958647693; }
    pub static fn LOG10_2(): f32 { return 0.30102999566398119521; }
    pub static fn LOG2_10(): f32 { return 3.32192809488736234787; }
}

impl FloatConst for f64 {
    pub static fn E(): f64 { return 2.71828182845904523536028747135266250; }
    pub static fn FRAC_1_PI(): f64 { return 0.31830988618379067153776752674502872; }
    pub static fn FRAC_1_SQRT_2(): f64 { return 0.70710678118654752440084436210484904; }
    pub static fn FRAC_2_PI(): f64 { return 0.63661977236758134307553505349005745; }
    pub static fn FRAC_2_SQRT_PI(): f64 { return 1.12837916709551257389615890312154517; }
    pub static fn FRAC_PI_2(): f64 { return 1.57079632679489661923132169163975144; }
    pub static fn FRAC_PI_3(): f64 { return 1.04719755119659774615421446109316763; }
    pub static fn FRAC_PI_4(): f64 { return 0.78539816339744830961566084581987572; }
    pub static fn FRAC_PI_6(): f64 { return 0.52359877559829887307710723054658381; }
    pub static fn FRAC_PI_8(): f64 { return 0.39269908169872415480783042290993786; }
    pub static fn LN_10(): f64 { return 2.30258509299404568401799145468436421; }
    pub static fn LN_2(): f64 { return 0.69314718055994530941723212145817657; }
    pub static fn LOG10_E(): f64 { return 0.43429448190325182765112891891660508; }
    pub static fn LOG2_E(): f64 { return 1.44269504088896340735992468100189214; }
    pub static fn PI(): f64 { return 3.14159265358979323846264338327950288; }
    pub static fn SQRT_2(): f64 { return 1.41421356237309504880168872420969808; }
    pub static fn TAU(): f64 { return 6.28318530717958647692528676655900577; }
    pub static fn LOG10_2(): f64 { return 0.30102999566398119521373889472449303; }
    pub static fn LOG2_10(): f64 { return 3.32192809488736234787031942948939018; }
}

impl TotalOrder for f32 {
    pub fn total_cmp(other: f32): Ordering { return f32TotalCmp(_, other); }
}

impl TotalOrder for f64 {
    pub fn total_cmp(other: f64): Ordering { return f64TotalCmp(_, other); }
}

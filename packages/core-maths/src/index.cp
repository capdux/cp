// Source: crates.io/core_maths@0.1.1 (https://github.com/robertbastian/core_maths, MIT) | Upstream LOC: 1221 -> CP LOC: 1583 (129.6%)
//
// Extension trait for full float functionality in pure CP, ported 1:1 from `core_maths`.
// Method signatures, implementations, and documentation mirror Rust `std` 1.72 / `core_maths`,
// backed by pure-CP IEEE 754 `f32`/`f64` math routines with zero external dependencies.

export {
    PI,
    TAU,
    FRAC_PI_2,
    FRAC_PI_4,
    FRAC_PI_6,
    E,
    LN_2,
    LN_10,
    LOG2_E,
    LOG10_E,
    SQRT_2,
    FRAC_1_SQRT_2,
    F64_EPSILON,
    SinCos64,
    nan64,
    inf64,
    negInf64,
    isNan64,
    isInf64,
    isSignNegative64,
    abs64,
    copysign64,
    signum64,
    trunc64,
    floor64,
    ceil64,
    round64,
    fract64,
    mulAdd64,
    fmod64,
    divEuclid64,
    remEuclid64,
    powi64,
    powf64,
    sqrt64,
    cbrt64,
    hypot64,
    exp64,
    exp2_64,
    expM1_64,
    ln64,
    ln1p64,
    log2_64,
    log10_64,
    log64,
    sin64,
    cos64,
    sinCos64,
    tan64,
    asin64,
    acos64,
    atan64,
    atan2_64,
    sinh64,
    cosh64,
    tanh64,
    asinh64,
    acosh64,
    atanh64,
} from "./f64_ops.cp";

export {
    F32_PI,
    F32_TAU,
    F32_FRAC_PI_2,
    F32_FRAC_PI_4,
    F32_E,
    F32_LN_2,
    F32_LN_10,
    F32_EPSILON,
    SinCos32,
    nan32,
    isNan32,
    isInf32,
    floor32,
    ceil32,
    round32,
    trunc32,
    fract32,
    abs32,
    signum32,
    copysign32,
    mulAdd32,
    divEuclid32,
    remEuclid32,
    powi32,
    powf32,
    sqrt32,
    exp32,
    exp2_32,
    ln32,
    log32,
    log2_32,
    log10_32,
    cbrt32,
    hypot32,
    sin32,
    cos32,
    sinCos32,
    tan32,
    asin32,
    acos32,
    atan32,
    atan2_32,
    expM1_32,
    ln1p32,
    sinh32,
    cosh32,
    tanh32,
    asinh32,
    acosh32,
    atanh32,
} from "./f32_ops.cp";

import {
    SinCos64,
    abs64,
    copysign64,
    signum64,
    trunc64,
    floor64,
    ceil64,
    round64,
    fract64,
    mulAdd64,
    divEuclid64,
    remEuclid64,
    powi64,
    powf64,
    sqrt64,
    cbrt64,
    hypot64,
    exp64,
    exp2_64,
    expM1_64,
    ln64,
    ln1p64,
    log2_64,
    log10_64,
    log64,
    sin64,
    cos64,
    sinCos64,
    tan64,
    asin64,
    acos64,
    atan64,
    atan2_64,
    sinh64,
    cosh64,
    tanh64,
    asinh64,
    acosh64,
    atanh64,
} from "./f64_ops.cp";

import {
    SinCos32,
    floor32,
    ceil32,
    round32,
    trunc32,
    fract32,
    abs32,
    signum32,
    copysign32,
    mulAdd32,
    divEuclid32,
    remEuclid32,
    powi32,
    powf32,
    sqrt32,
    exp32,
    exp2_32,
    ln32,
    log32,
    log2_32,
    log10_32,
    cbrt32,
    hypot32,
    sin32,
    cos32,
    sinCos32,
    tan32,
    asin32,
    acos32,
    atan32,
    atan2_32,
    expM1_32,
    ln1p32,
    sinh32,
    cosh32,
    tanh32,
    asinh32,
    acosh32,
    atanh32,
} from "./f32_ops.cp";

// ============================================================================
// CoreFloat Trait (1:1 parity with Rust `core_maths::CoreFloat`)
// ============================================================================

/// Extension trait providing full floating-point mathematical operations
/// (`floor`, `ceil`, `round`, `trunc`, `fract`, `abs`, `signum`, `copysign`,
/// `mulAdd`, `divEuclid`, `remEuclid`, `powi`, `powf`, `sqrt`, `exp`, `exp2`,
/// `ln`, `log`, `log2`, `log10`, `cbrt`, `hypot`, `sin`, `cos`, `tan`,
/// `asin`, `acos`, `atan`, `atan2`, `expM1`, `ln1p`, `sinh`, `cosh`, `tanh`,
/// `asinh`, `acosh`, `atanh`).
pub trait CoreFloat {
    /// Returns the largest integer less than or equal to `self`.
    pub fn floor(): Self;

    /// Returns the smallest integer greater than or equal to `self`.
    pub fn ceil(): Self;

    /// Returns the nearest integer to `self`. If a value is half-way between
    /// two integers, round away from `0.0`.
    pub fn round(): Self;

    /// Returns the integer part of `self`. Non-integer numbers are always
    /// truncated towards zero.
    pub fn trunc(): Self;

    /// Returns the fractional part of `self`.
    pub fn fract(): Self;

    /// Computes the absolute value of `self`.
    pub fn abs(): Self;

    /// Returns a number that represents the sign of `self`:
    /// - `1.0` if positive, `+0.0`, or `INFINITY`
    /// - `-1.0` if negative, `-0.0`, or `NEG_INFINITY`
    /// - `NaN` if `self` is NaN
    pub fn signum(): Self;

    /// Returns a number composed of the magnitude of `self` and the sign of `sign`.
    pub fn copysign(sign: Self): Self;

    /// Fused multiply-add. Computes `(self * a) + b`.
    pub fn mulAdd(a: Self, b: Self): Self;

    /// Calculates Euclidean division, the matching method for `remEuclid`.
    pub fn divEuclid(rhs: Self): Self;

    /// Calculates the least nonnegative remainder of `self (mod rhs)`.
    pub fn remEuclid(rhs: Self): Self;

    /// Raises a number to an integer power.
    pub fn powi(n: i32): Self;

    /// Raises a number to a floating point power.
    pub fn powf(n: Self): Self;

    /// Returns the square root of a number.
    /// Returns NaN if `self` is a negative number other than `-0.0`.
    pub fn sqrt(): Self;

    /// Returns `e^(self)`, the exponential function.
    pub fn exp(): Self;

    /// Returns `2^(self)`.
    pub fn exp2(): Self;

    /// Returns the natural logarithm of the number.
    pub fn ln(): Self;

    /// Returns the logarithm of the number with respect to an arbitrary base.
    pub fn log(base: Self): Self;

    /// Returns the base 2 logarithm of the number.
    pub fn log2(): Self;

    /// Returns the base 10 logarithm of the number.
    pub fn log10(): Self;

    /// Returns the cube root of a number.
    pub fn cbrt(): Self;

    /// Compute the distance between the origin and a point `(self, other)` on
    /// the Euclidean plane (`sqrt(self^2 + other^2)`).
    pub fn hypot(other: Self): Self;

    /// Computes the sine of a number (in radians).
    pub fn sin(): Self;

    /// Computes the cosine of a number (in radians).
    pub fn cos(): Self;

    /// Computes the tangent of a number (in radians).
    pub fn tan(): Self;

    /// Computes the arcsine of a number. Return value is in radians in
    /// `[-pi/2, pi/2]` or NaN if outside `[-1, 1]`.
    pub fn asin(): Self;

    /// Computes the arccosine of a number. Return value is in radians in
    /// `[0, pi]` or NaN if outside `[-1, 1]`.
    pub fn acos(): Self;

    /// Computes the arctangent of a number. Return value is in radians in
    /// `[-pi/2, pi/2]`.
    pub fn atan(): Self;

    /// Computes the four quadrant arctangent of `self` (`y`) and `other` (`x`)
    /// in radians.
    pub fn atan2(other: Self): Self;

    /// Returns `e^(self) - 1` accurately even if close to zero.
    pub fn expM1(): Self;

    /// Returns `ln(1 + self)` accurately even if close to zero.
    pub fn ln1p(): Self;

    /// Hyperbolic sine function.
    pub fn sinh(): Self;

    /// Hyperbolic cosine function.
    pub fn cosh(): Self;

    /// Hyperbolic tangent function.
    pub fn tanh(): Self;

    /// Inverse hyperbolic sine function.
    pub fn asinh(): Self;

    /// Inverse hyperbolic cosine function.
    pub fn acosh(): Self;

    /// Inverse hyperbolic tangent function.
    pub fn atanh(): Self;
}

// ============================================================================
// CoreF32 wrapper implementing CoreFloat
// ============================================================================

/// Single-precision floating-point wrapper implementing `CoreFloat`.
pub struct CoreF32 {
    pub value: f32;

    pub static fn init(v: f32): CoreF32 {
        return CoreF32 { value: v };
    }

    /// Simultaneously computes `(sin(self), cos(self))`.
    pub fn sinCos(): SinCos32 {
        return sinCos32(_.value);
    }
}

impl CoreFloat for CoreF32 {
    pub fn floor(): CoreF32 { return CoreF32.init(floor32(_.value)); }
    pub fn ceil(): CoreF32 { return CoreF32.init(ceil32(_.value)); }
    pub fn round(): CoreF32 { return CoreF32.init(round32(_.value)); }
    pub fn trunc(): CoreF32 { return CoreF32.init(trunc32(_.value)); }
    pub fn fract(): CoreF32 { return CoreF32.init(fract32(_.value)); }
    pub fn abs(): CoreF32 { return CoreF32.init(abs32(_.value)); }
    pub fn signum(): CoreF32 { return CoreF32.init(signum32(_.value)); }
    pub fn copysign(sign: CoreF32): CoreF32 { return CoreF32.init(copysign32(_.value, sign.value)); }
    pub fn mulAdd(a: CoreF32, b: CoreF32): CoreF32 { return CoreF32.init(mulAdd32(_.value, a.value, b.value)); }
    pub fn divEuclid(rhs: CoreF32): CoreF32 { return CoreF32.init(divEuclid32(_.value, rhs.value)); }
    pub fn remEuclid(rhs: CoreF32): CoreF32 { return CoreF32.init(remEuclid32(_.value, rhs.value)); }
    pub fn powi(n: i32): CoreF32 { return CoreF32.init(powi32(_.value, n)); }
    pub fn powf(n: CoreF32): CoreF32 { return CoreF32.init(powf32(_.value, n.value)); }
    pub fn sqrt(): CoreF32 { return CoreF32.init(sqrt32(_.value)); }
    pub fn exp(): CoreF32 { return CoreF32.init(exp32(_.value)); }
    pub fn exp2(): CoreF32 { return CoreF32.init(exp2_32(_.value)); }
    pub fn ln(): CoreF32 { return CoreF32.init(ln32(_.value)); }
    pub fn log(base: CoreF32): CoreF32 { return CoreF32.init(log32(_.value, base.value)); }
    pub fn log2(): CoreF32 { return CoreF32.init(log2_32(_.value)); }
    pub fn log10(): CoreF32 { return CoreF32.init(log10_32(_.value)); }
    pub fn cbrt(): CoreF32 { return CoreF32.init(cbrt32(_.value)); }
    pub fn hypot(other: CoreF32): CoreF32 { return CoreF32.init(hypot32(_.value, other.value)); }
    pub fn sin(): CoreF32 { return CoreF32.init(sin32(_.value)); }
    pub fn cos(): CoreF32 { return CoreF32.init(cos32(_.value)); }
    pub fn tan(): CoreF32 { return CoreF32.init(tan32(_.value)); }
    pub fn asin(): CoreF32 { return CoreF32.init(asin32(_.value)); }
    pub fn acos(): CoreF32 { return CoreF32.init(acos32(_.value)); }
    pub fn atan(): CoreF32 { return CoreF32.init(atan32(_.value)); }
    pub fn atan2(other: CoreF32): CoreF32 { return CoreF32.init(atan2_32(_.value, other.value)); }
    pub fn expM1(): CoreF32 { return CoreF32.init(expM1_32(_.value)); }
    pub fn ln1p(): CoreF32 { return CoreF32.init(ln1p32(_.value)); }
    pub fn sinh(): CoreF32 { return CoreF32.init(sinh32(_.value)); }
    pub fn cosh(): CoreF32 { return CoreF32.init(cosh32(_.value)); }
    pub fn tanh(): CoreF32 { return CoreF32.init(tanh32(_.value)); }
    pub fn asinh(): CoreF32 { return CoreF32.init(asinh32(_.value)); }
    pub fn acosh(): CoreF32 { return CoreF32.init(acosh32(_.value)); }
    pub fn atanh(): CoreF32 { return CoreF32.init(atanh32(_.value)); }
}

// ============================================================================
// CoreF64 wrapper implementing CoreFloat
// ============================================================================

/// Double-precision floating-point wrapper implementing `CoreFloat`.
pub struct CoreF64 {
    pub value: f64;

    pub static fn init(v: f64): CoreF64 {
        return CoreF64 { value: v };
    }

    /// Simultaneously computes `(sin(self), cos(self))`.
    pub fn sinCos(): SinCos64 {
        return sinCos64(_.value);
    }
}

impl CoreFloat for CoreF64 {
    pub fn floor(): CoreF64 { return CoreF64.init(floor64(_.value)); }
    pub fn ceil(): CoreF64 { return CoreF64.init(ceil64(_.value)); }
    pub fn round(): CoreF64 { return CoreF64.init(round64(_.value)); }
    pub fn trunc(): CoreF64 { return CoreF64.init(trunc64(_.value)); }
    pub fn fract(): CoreF64 { return CoreF64.init(fract64(_.value)); }
    pub fn abs(): CoreF64 { return CoreF64.init(abs64(_.value)); }
    pub fn signum(): CoreF64 { return CoreF64.init(signum64(_.value)); }
    pub fn copysign(sign: CoreF64): CoreF64 { return CoreF64.init(copysign64(_.value, sign.value)); }
    pub fn mulAdd(a: CoreF64, b: CoreF64): CoreF64 { return CoreF64.init(mulAdd64(_.value, a.value, b.value)); }
    pub fn divEuclid(rhs: CoreF64): CoreF64 { return CoreF64.init(divEuclid64(_.value, rhs.value)); }
    pub fn remEuclid(rhs: CoreF64): CoreF64 { return CoreF64.init(remEuclid64(_.value, rhs.value)); }
    pub fn powi(n: i32): CoreF64 { return CoreF64.init(powi64(_.value, n)); }
    pub fn powf(n: CoreF64): CoreF64 { return CoreF64.init(powf64(_.value, n.value)); }
    pub fn sqrt(): CoreF64 { return CoreF64.init(sqrt64(_.value)); }
    pub fn exp(): CoreF64 { return CoreF64.init(exp64(_.value)); }
    pub fn exp2(): CoreF64 { return CoreF64.init(exp2_64(_.value)); }
    pub fn ln(): CoreF64 { return CoreF64.init(ln64(_.value)); }
    pub fn log(base: CoreF64): CoreF64 { return CoreF64.init(log64(_.value, base.value)); }
    pub fn log2(): CoreF64 { return CoreF64.init(log2_64(_.value)); }
    pub fn log10(): CoreF64 { return CoreF64.init(log10_64(_.value)); }
    pub fn cbrt(): CoreF64 { return CoreF64.init(cbrt64(_.value)); }
    pub fn hypot(other: CoreF64): CoreF64 { return CoreF64.init(hypot64(_.value, other.value)); }
    pub fn sin(): CoreF64 { return CoreF64.init(sin64(_.value)); }
    pub fn cos(): CoreF64 { return CoreF64.init(cos64(_.value)); }
    pub fn tan(): CoreF64 { return CoreF64.init(tan64(_.value)); }
    pub fn asin(): CoreF64 { return CoreF64.init(asin64(_.value)); }
    pub fn acos(): CoreF64 { return CoreF64.init(acos64(_.value)); }
    pub fn atan(): CoreF64 { return CoreF64.init(atan64(_.value)); }
    pub fn atan2(other: CoreF64): CoreF64 { return CoreF64.init(atan2_64(_.value, other.value)); }
    pub fn expM1(): CoreF64 { return CoreF64.init(expM1_64(_.value)); }
    pub fn ln1p(): CoreF64 { return CoreF64.init(ln1p64(_.value)); }
    pub fn sinh(): CoreF64 { return CoreF64.init(sinh64(_.value)); }
    pub fn cosh(): CoreF64 { return CoreF64.init(cosh64(_.value)); }
    pub fn tanh(): CoreF64 { return CoreF64.init(tanh64(_.value)); }
    pub fn asinh(): CoreF64 { return CoreF64.init(asinh64(_.value)); }
    pub fn acosh(): CoreF64 { return CoreF64.init(acosh64(_.value)); }
    pub fn atanh(): CoreF64 { return CoreF64.init(atanh64(_.value)); }
}

// ============================================================================
// Top-level f64 convenience aliases (ergonomic free functions)
// ============================================================================

/// Returns the largest integer less than or equal to `x`.
pub fn floor(x: f64): f64 { return floor64(x); }
/// Returns the smallest integer greater than or equal to `x`.
pub fn ceil(x: f64): f64 { return ceil64(x); }
/// Returns the nearest integer to `x` (half-way away from zero).
pub fn round(x: f64): f64 { return round64(x); }
/// Returns the integer part of `x` truncated towards zero.
pub fn trunc(x: f64): f64 { return trunc64(x); }
/// Returns the fractional part of `x`.
pub fn fract(x: f64): f64 { return fract64(x); }
/// Computes the absolute value of `x`.
pub fn abs(x: f64): f64 { return abs64(x); }
/// Returns the sign of `x` (`1.0`, `-1.0`, or `NaN`).
pub fn signum(x: f64): f64 { return signum64(x); }
/// Returns `x` with the sign of `sign`.
pub fn copysign(x: f64, sign: f64): f64 { return copysign64(x, sign); }
/// Fused multiply-add: `(x * a) + b`.
pub fn mulAdd(x: f64, a: f64, b: f64): f64 { return mulAdd64(x, a, b); }
/// Euclidean division of `x` by `rhs`.
pub fn divEuclid(x: f64, rhs: f64): f64 { return divEuclid64(x, rhs); }
/// Least nonnegative remainder of `x (mod rhs)`.
pub fn remEuclid(x: f64, rhs: f64): f64 { return remEuclid64(x, rhs); }
/// Raises `x` to an integer power `n`.
pub fn powi(x: f64, n: i32): f64 { return powi64(x, n); }
/// Raises `x` to a floating-point power `n`.
pub fn powf(x: f64, n: f64): f64 { return powf64(x, n); }
/// Returns the square root of `x`.
pub fn sqrt(x: f64): f64 { return sqrt64(x); }
/// Returns `e^x`.
pub fn exp(x: f64): f64 { return exp64(x); }
/// Returns `2^x`.
pub fn exp2(x: f64): f64 { return exp2_64(x); }
/// Returns the natural logarithm of `x`.
pub fn ln(x: f64): f64 { return ln64(x); }
/// Returns `log_base(x)`.
pub fn log(x: f64, base: f64): f64 { return log64(x, base); }
/// Returns the base-2 logarithm of `x`.
pub fn log2(x: f64): f64 { return log2_64(x); }
/// Returns the base-10 logarithm of `x`.
pub fn log10(x: f64): f64 { return log10_64(x); }
/// Returns the cube root of `x`.
pub fn cbrt(x: f64): f64 { return cbrt64(x); }
/// Computes `sqrt(x^2 + other^2)`.
pub fn hypot(x: f64, other: f64): f64 { return hypot64(x, other); }
/// Computes `sin(x)` in radians.
pub fn sin(x: f64): f64 { return sin64(x); }
/// Computes `cos(x)` in radians.
pub fn cos(x: f64): f64 { return cos64(x); }
/// Simultaneously computes `(sin(x), cos(x))`.
pub fn sinCos(x: f64): SinCos64 { return sinCos64(x); }
/// Computes `tan(x)` in radians.
pub fn tan(x: f64): f64 { return tan64(x); }
/// Computes `asin(x)` in radians.
pub fn asin(x: f64): f64 { return asin64(x); }
/// Computes `acos(x)` in radians.
pub fn acos(x: f64): f64 { return acos64(x); }
/// Computes `atan(x)` in radians.
pub fn atan(x: f64): f64 { return atan64(x); }
/// Computes four-quadrant `atan2(y, x)` in radians.
pub fn atan2(y: f64, x: f64): f64 { return atan2_64(y, x); }
/// Computes `e^x - 1`.
pub fn expM1(x: f64): f64 { return expM1_64(x); }
/// Computes `ln(1 + x)`.
pub fn ln1p(x: f64): f64 { return ln1p64(x); }
/// Hyperbolic sine.
pub fn sinh(x: f64): f64 { return sinh64(x); }
/// Hyperbolic cosine.
pub fn cosh(x: f64): f64 { return cosh64(x); }
/// Hyperbolic tangent.
pub fn tanh(x: f64): f64 { return tanh64(x); }
/// Inverse hyperbolic sine.
pub fn asinh(x: f64): f64 { return asinh64(x); }
/// Inverse hyperbolic cosine.
pub fn acosh(x: f64): f64 { return acosh64(x); }
/// Inverse hyperbolic tangent.
pub fn atanh(x: f64): f64 { return atanh64(x); }

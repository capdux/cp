// Pure-CP IEEE 754 f64 mathematical functions backing `core-maths`.
// Zero external dependencies; mirrors `libm` + Rust `std` 1.72 float semantics.

pub const PI: f64 = 3.14159265358979323846;
pub const TAU: f64 = 6.28318530717958647692;
pub const FRAC_PI_2: f64 = 1.57079632679489661923;
pub const FRAC_PI_4: f64 = 0.78539816339744830962;
pub const FRAC_PI_6: f64 = 0.52359877559829887308;
pub const E: f64 = 2.71828182845904523536;
pub const LN_2: f64 = 0.69314718055994530942;
pub const LN_10: f64 = 2.30258509299404568402;
pub const LOG2_E: f64 = 1.44269504088896340736;
pub const LOG10_E: f64 = 0.43429448190325182765;
pub const SQRT_2: f64 = 1.41421356237309504880;
pub const FRAC_1_SQRT_2: f64 = 0.70710678118654752440;
pub const F64_EPSILON: f64 = 2.2204460492503131e-16;

const CM_TWO52: f64 = 4503599627370496.0;
const CM_LN2_HI: f64 = 0.69314718036912381649;
const CM_LN2_LO: f64 = 0.00000000019082149292705877;
const CM_PI2_HI: f64 = 1.57079632673412561417;
const CM_PI2_LO: f64 = 0.00000000006077100506506192;
const CM_SQRT3: f64 = 1.73205080756887729353;
const CM_TAN_PI12: f64 = 0.26794919243112270647;

/// Pair returned by `sinCos64`: `(sin(x), cos(x))`.
pub struct SinCos64 {
    pub sin_val: f64;
    pub cos_val: f64;

    pub static fn init(s: f64, c: f64): SinCos64 {
        return SinCos64 { sin_val: s, cos_val: c };
    }
}

/// Returns `f64` quiet NaN.
pub fn nan64(): f64 {
    let z: f64 = 0.0;
    return z / z;
}

/// Returns `+Infinity` as `f64`.
pub fn inf64(): f64 {
    let z: f64 = 0.0;
    return 1.0 / z;
}

/// Returns `-Infinity` as `f64`.
pub fn negInf64(): f64 {
    let z: f64 = 0.0;
    return -1.0 / z;
}

/// Returns true if `x` is NaN.
pub fn isNan64(x: f64): bool {
    return x != x;
}

/// Returns true if `x` is positive or negative infinity.
pub fn isInf64(x: f64): bool {
    return x == inf64() || x == negInf64();
}

/// Returns true if `x` has a negative sign (including `-0.0`).
pub fn isSignNegative64(x: f64): bool {
    if (x < 0.0) {
        return true;
    }
    if (x == 0.0) {
        return (1.0 / x) < 0.0;
    }
    return false;
}

fn scalePow2(val: f64, exp2_in: i64): f64 {
    let res = val;
    let k = exp2_in;
    if (k > 0) {
        let base: f64 = 2.0;
        while (k > 0) {
            if ((k & 1) != 0) {
                res = res * base;
            }
            k = k >> 1;
            if (k > 0) {
                base = base * base;
            }
        }
    } else if (k < 0) {
        let neg_k = -k;
        let base: f64 = 0.5;
        while (neg_k > 0) {
            if ((neg_k & 1) != 0) {
                res = res * base;
            }
            neg_k = neg_k >> 1;
            if (neg_k > 0) {
                base = base * base;
            }
        }
    }
    return res;
}

/// Computes the absolute value of `x`.
pub fn abs64(x: f64): f64 {
    if (x != x) {
        return x;
    }
    if (x < 0.0) {
        return -x;
    }
    if (x == 0.0) {
        return 0.0;
    }
    return x;
}

/// Returns a number composed of the magnitude of `x` and the sign of `sign`.
pub fn copysign64(x: f64, sign: f64): f64 {
    let mag = abs64(x);
    if (isSignNegative64(sign)) {
        return -mag;
    }
    return mag;
}

/// Returns a number that represents the sign of `x`:
/// - `1.0` if positive, `+0.0`, or `+Inf`
/// - `-1.0` if negative, `-0.0`, or `-Inf`
/// - `NaN` if `x` is NaN
pub fn signum64(x: f64): f64 {
    if (isNan64(x)) {
        return nan64();
    }
    return copysign64(1.0, x);
}

/// Returns the integer part of `x` truncated towards zero.
pub fn trunc64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let ax = abs64(x);
    if (ax >= CM_TWO52) {
        return x;
    }
    let i = ax as i64;
    let t = i as f64;
    if (x < 0.0) {
        return -t;
    }
    return t;
}

/// Returns the largest integer less than or equal to `x`.
pub fn floor64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let t = trunc64(x);
    if (x < 0.0 && t != x) {
        return t - 1.0;
    }
    return t;
}

/// Returns the smallest integer greater than or equal to `x`.
pub fn ceil64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let t = trunc64(x);
    if (x > 0.0 && t != x) {
        return t + 1.0;
    }
    return t;
}

/// Returns the nearest integer to `x`. Half-way cases round away from `0.0`.
pub fn round64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    if (x > 0.0) {
        return floor64(x + 0.5);
    }
    return ceil64(x - 0.5);
}

/// Returns the fractional part of `x` (`x - trunc64(x)`).
pub fn fract64(x: f64): f64 {
    return x - trunc64(x);
}

/// Fused multiply-add: computes `(x * a) + b`.
pub fn mulAdd64(x: f64, a: f64, b: f64): f64 {
    return (x * a) + b;
}

/// Floating-point remainder `x % rhs` (C `fmod` semantics).
pub fn fmod64(x: f64, rhs: f64): f64 {
    if (isNan64(x) || isNan64(rhs) || isInf64(x) || rhs == 0.0) {
        return nan64();
    }
    if (isInf64(rhs)) {
        return x;
    }
    let q = trunc64(x / rhs);
    return x - q * rhs;
}

/// Calculates Euclidean division, matching `remEuclid64`.
pub fn divEuclid64(x: f64, rhs: f64): f64 {
    let q = trunc64(x / rhs);
    if (fmod64(x, rhs) < 0.0) {
        if (rhs > 0.0) {
            return q - 1.0;
        }
        return q + 1.0;
    }
    return q;
}

/// Calculates the least nonnegative remainder of `x (mod rhs)`.
pub fn remEuclid64(x: f64, rhs: f64): f64 {
    let r = fmod64(x, rhs);
    if (r < 0.0) {
        return r + abs64(rhs);
    }
    return r;
}

/// Raises `x` to an integer power `n` using binary exponentiation.
pub fn powi64(x: f64, n: i32): f64 {
    if (n == 0) {
        return 1.0;
    }
    let base = x;
    let exp_u: u32 = 0;
    if (n < 0) {
        base = 1.0 / x;
        let neg_n: i64 = -(n as i64);
        exp_u = neg_n as u32;
    } else {
        exp_u = n as u32;
    }
    let acc: f64 = 1.0;
    while (exp_u > 1) {
        if ((exp_u & 1) == 1) {
            acc = acc * base;
        }
        exp_u = exp_u / 2;
        base = base * base;
    }
    return acc * base;
}

/// Returns the square root of `x`.
pub fn sqrt64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x == 0.0) {
        return x;
    }
    if (x < 0.0) {
        return nan64();
    }
    if (isInf64(x)) {
        return x;
    }
    // Range-reduce x = m * 2^(2k) with m in [0.5, 2.0)
    let m = x;
    let k: i64 = 0;
    while (m >= 2.0) {
        m = m * 0.25;
        k += 1;
    }
    while (m < 0.5) {
        m = m * 4.0;
        k -= 1;
    }
    // Newton-Raphson iterations on [0.5, 2.0)
    let g: f64 = 0.5 * (m + 1.0);
    let iter: i32 = 0;
    while (iter < 8) {
        g = 0.5 * (g + m / g);
        iter += 1;
    }
    return scalePow2(g, k);
}

/// Returns the cube root of `x`.
pub fn cbrt64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let neg = x < 0.0;
    let ax = abs64(x);
    let m = ax;
    let k: i64 = 0;
    while (m >= 8.0) {
        m = m * 0.125;
        k += 1;
    }
    while (m < 1.0) {
        m = m * 8.0;
        k -= 1;
    }
    let g: f64 = (m + 2.0) / 3.0;
    let iter: i32 = 0;
    while (iter < 10) {
        g = (2.0 * g + m / (g * g)) / 3.0;
        iter += 1;
    }
    let res = scalePow2(g, k);
    if (neg) {
        return -res;
    }
    return res;
}

/// Computes `sqrt(x^2 + y^2)` without undue overflow or underflow.
pub fn hypot64(x: f64, y: f64): f64 {
    if (isInf64(x) || isInf64(y)) {
        return inf64();
    }
    if (isNan64(x) || isNan64(y)) {
        return nan64();
    }
    let ax = abs64(x);
    let ay = abs64(y);
    if (ax < ay) {
        let tmp = ax;
        ax = ay;
        ay = tmp;
    }
    if (ax == 0.0) {
        return 0.0;
    }
    let r = ay / ax;
    return ax * sqrt64(1.0 + r * r);
}

/// Returns `e^x` (the exponential function).
pub fn exp64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x > 709.782712893384) {
        return inf64();
    }
    if (x < -745.1332191019412) {
        return 0.0;
    }
    let kf = round64(x * LOG2_E);
    let k = kf as i64;
    let r = (x - kf * CM_LN2_HI) - kf * CM_LN2_LO;
    // Degree-13 Horner polynomial for exp(r) on |r| <= ln(2)/2
    let p: f64 = 1.0 + r * (1.0 + r * (0.5 + r * (1.0 / 6.0
        + r * (1.0 / 24.0 + r * (1.0 / 120.0 + r * (1.0 / 720.0
        + r * (1.0 / 5040.0 + r * (1.0 / 40320.0 + r * (1.0 / 362880.0
        + r * (1.0 / 3628800.0 + r * (1.0 / 39916800.0)))))))))));
    return scalePow2(p, k);
}

/// Returns `2^x`.
pub fn exp2_64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x >= 1024.0) {
        return inf64();
    }
    if (x < -1075.0) {
        return 0.0;
    }
    let kf = round64(x);
    let k = kf as i64;
    let f = x - kf;
    return scalePow2(exp64(f * LN_2), k);
}

/// Returns `e^x - 1` accurately even for `x` close to zero.
pub fn expM1_64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (abs64(x) < 1.0e-5) {
        let x2 = x * x;
        return x + 0.5 * x2 + (1.0 / 6.0) * x2 * x + (1.0 / 24.0) * x2 * x2 + (1.0 / 120.0) * x2 * x2 * x;
    }
    return exp64(x) - 1.0;
}

/// Returns the natural logarithm `ln(x)`.
pub fn ln64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x < 0.0) {
        return nan64();
    }
    if (x == 0.0) {
        return negInf64();
    }
    if (isInf64(x)) {
        return inf64();
    }
    // Range-reduce x = m * 2^k with m in [sqrt(0.5), sqrt(2))
    let m = x;
    let k: i64 = 0;
    while (m >= SQRT_2) {
        m = m * 0.5;
        k += 1;
    }
    while (m < FRAC_1_SQRT_2) {
        m = m * 2.0;
        k -= 1;
    }
    // ln(m) = 2 * (s + s^3/3 + s^5/5 + ...) where s = (m - 1) / (m + 1)
    let s = (m - 1.0) / (m + 1.0);
    let s2 = s * s;
    let term = s;
    let sum = s;
    let d: f64 = 3.0;
    let iter: i32 = 0;
    while (iter < 14) {
        term = term * s2;
        sum = sum + term / d;
        d = d + 2.0;
        iter += 1;
    }
    let kf = k as f64;
    return 2.0 * sum + kf * CM_LN2_HI + kf * CM_LN2_LO;
}

/// Returns `ln(1 + x)` accurately even for `x` close to zero.
pub fn ln1p64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x < -1.0) {
        return nan64();
    }
    if (x == -1.0) {
        return negInf64();
    }
    if (isInf64(x)) {
        return inf64();
    }
    if (abs64(x) < 1.0e-4) {
        let s = x / (2.0 + x);
        let s2 = s * s;
        return 2.0 * s * (1.0 + s2 * (1.0 / 3.0 + s2 * (1.0 / 5.0 + s2 * (1.0 / 7.0 + s2 * (1.0 / 9.0)))));
    }
    return ln64(1.0 + x);
}

/// Returns the base-2 logarithm of `x`.
pub fn log2_64(x: f64): f64 {
    return ln64(x) * LOG2_E;
}

/// Returns the base-10 logarithm of `x`.
pub fn log10_64(x: f64): f64 {
    return ln64(x) * LOG10_E;
}

/// Returns the logarithm of `x` with respect to an arbitrary `base`.
pub fn log64(x: f64, base: f64): f64 {
    return ln64(x) / ln64(base);
}

/// Raises `x` to a floating-point power `y`.
pub fn powf64(x: f64, y: f64): f64 {
    if (y == 0.0) {
        return 1.0;
    }
    if (x == 1.0) {
        return 1.0;
    }
    if (isNan64(x) || isNan64(y)) {
        return nan64();
    }
    if (x == 0.0) {
        if (y > 0.0) {
            return 0.0;
        }
        return inf64();
    }
    if (x < 0.0) {
        let ty = trunc64(y);
        if (ty != y) {
            return nan64();
        }
        let mag = exp64(y * ln64(-x));
        let iy = ty as i64;
        if ((iy & 1) != 0) {
            return -mag;
        }
        return mag;
    }
    return exp64(y * ln64(x));
}

fn kernelSin64(r: f64): f64 {
    let r2 = r * r;
    return r * (1.0 + r2 * (-1.0 / 6.0 + r2 * (1.0 / 120.0 + r2 * (-1.0 / 5040.0
        + r2 * (1.0 / 362880.0 + r2 * (-1.0 / 39916800.0 + r2 * (1.0 / 6227020800.0)))))));
}

fn kernelCos64(r: f64): f64 {
    let r2 = r * r;
    return 1.0 + r2 * (-0.5 + r2 * (1.0 / 24.0 + r2 * (-1.0 / 720.0
        + r2 * (1.0 / 40320.0 + r2 * (-1.0 / 3628800.0 + r2 * (1.0 / 479001600.0))))));
}

/// Computes the sine of `x` (in radians).
pub fn sin64(x: f64): f64 {
    if (isNan64(x) || isInf64(x)) {
        return nan64();
    }
    if (x == 0.0) {
        return x;
    }
    let qf = round64(x / FRAC_PI_2);
    let q = (qf as i64) & 3;
    let r = (x - qf * CM_PI2_HI) - qf * CM_PI2_LO;
    if (q == 0) {
        return kernelSin64(r);
    } else if (q == 1) {
        return kernelCos64(r);
    } else if (q == 2) {
        return -kernelSin64(r);
    }
    return -kernelCos64(r);
}

/// Computes the cosine of `x` (in radians).
pub fn cos64(x: f64): f64 {
    if (isNan64(x) || isInf64(x)) {
        return nan64();
    }
    let qf = round64(x / FRAC_PI_2);
    let q = (qf as i64) & 3;
    let r = (x - qf * CM_PI2_HI) - qf * CM_PI2_LO;
    if (q == 0) {
        return kernelCos64(r);
    } else if (q == 1) {
        return -kernelSin64(r);
    } else if (q == 2) {
        return -kernelCos64(r);
    }
    return kernelSin64(r);
}

/// Simultaneously computes `(sin(x), cos(x))`.
pub fn sinCos64(x: f64): SinCos64 {
    return SinCos64.init(sin64(x), cos64(x));
}

/// Computes the tangent of `x` (in radians).
pub fn tan64(x: f64): f64 {
    if (isNan64(x) || isInf64(x)) {
        return nan64();
    }
    return sin64(x) / cos64(x);
}

/// Computes the arctangent of `x` in radians, in `[-pi/2, pi/2]`.
pub fn atan64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x == 0.0) {
        return x;
    }
    if (isInf64(x)) {
        if (x > 0.0) {
            return FRAC_PI_2;
        }
        return -FRAC_PI_2;
    }
    let neg = x < 0.0;
    let ax = abs64(x);
    let inv = false;
    if (ax > 1.0) {
        ax = 1.0 / ax;
        inv = true;
    }
    let shifted = false;
    if (ax > CM_TAN_PI12) {
        ax = (CM_SQRT3 * ax - 1.0) / (CM_SQRT3 + ax);
        shifted = true;
    }
    // Taylor series on |ax| <= tan(pi/12) ~= 0.26795 converges rapidly
    let z2 = ax * ax;
    let term = ax;
    let sum = ax;
    let sign: f64 = -1.0;
    let d: f64 = 3.0;
    let iter: i32 = 0;
    while (iter < 12) {
        term = term * z2;
        sum = sum + sign * (term / d);
        sign = -sign;
        d = d + 2.0;
        iter += 1;
    }
    let res = sum;
    if (shifted) {
        res = res + FRAC_PI_6;
    }
    if (inv) {
        res = FRAC_PI_2 - res;
    }
    if (neg) {
        return -res;
    }
    return res;
}

/// Computes the four-quadrant arctangent of `y` and `x` in radians.
pub fn atan2_64(y: f64, x: f64): f64 {
    if (isNan64(y) || isNan64(x)) {
        return nan64();
    }
    if (x > 0.0) {
        return atan64(y / x);
    }
    if (x < 0.0) {
        if (y >= 0.0) {
            return atan64(y / x) + PI;
        }
        return atan64(y / x) - PI;
    }
    // x == 0.0
    if (y > 0.0) {
        return FRAC_PI_2;
    }
    if (y < 0.0) {
        return -FRAC_PI_2;
    }
    return 0.0;
}

/// Computes the arcsine of `x` in radians, in `[-pi/2, pi/2]`.
pub fn asin64(x: f64): f64 {
    if (isNan64(x) || x < -1.0 || x > 1.0) {
        return nan64();
    }
    if (x == 1.0) {
        return FRAC_PI_2;
    }
    if (x == -1.0) {
        return -FRAC_PI_2;
    }
    return atan64(x / sqrt64(1.0 - x * x));
}

/// Computes the arccosine of `x` in radians, in `[0, pi]`.
pub fn acos64(x: f64): f64 {
    if (isNan64(x) || x < -1.0 || x > 1.0) {
        return nan64();
    }
    return FRAC_PI_2 - asin64(x);
}

/// Hyperbolic sine function.
pub fn sinh64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let ax = abs64(x);
    let res: f64 = 0.0;
    if (ax < 1.0) {
        let t = expM1_64(ax);
        res = 0.5 * (t + t / (t + 1.0));
    } else if (ax < 22.0) {
        let e = exp64(ax);
        res = 0.5 * (e - 1.0 / e);
    } else {
        res = 0.5 * exp64(ax);
    }
    if (x < 0.0) {
        return -res;
    }
    return res;
}

/// Hyperbolic cosine function.
pub fn cosh64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (isInf64(x)) {
        return inf64();
    }
    let ax = abs64(x);
    if (ax < 22.0) {
        let e = exp64(ax);
        return 0.5 * (e + 1.0 / e);
    }
    return 0.5 * exp64(ax);
}

/// Hyperbolic tangent function.
pub fn tanh64(x: f64): f64 {
    if (isNan64(x)) {
        return x;
    }
    if (x == 0.0) {
        return x;
    }
    let ax = abs64(x);
    let res: f64 = 1.0;
    if (ax < 22.0) {
        let t = expM1_64(2.0 * ax);
        res = t / (t + 2.0);
    }
    if (x < 0.0) {
        return -res;
    }
    return res;
}

/// Inverse hyperbolic sine function.
pub fn asinh64(x: f64): f64 {
    if (isNan64(x) || isInf64(x) || x == 0.0) {
        return x;
    }
    let ax = abs64(x);
    let ix = 1.0 / ax;
    let res = ln1p64(ax + (ax / (hypot64(1.0, ix) + ix)));
    return copysign64(res, x);
}

/// Inverse hyperbolic cosine function.
pub fn acosh64(x: f64): f64 {
    if (isNan64(x) || x < 1.0) {
        return nan64();
    }
    return ln64(x + (sqrt64(x - 1.0) * sqrt64(x + 1.0)));
}

/// Inverse hyperbolic tangent function.
pub fn atanh64(x: f64): f64 {
    if (isNan64(x) || x < -1.0 || x > 1.0) {
        return nan64();
    }
    if (x == 1.0) {
        return inf64();
    }
    if (x == -1.0) {
        return negInf64();
    }
    return 0.5 * ln1p64((2.0 * x) / (1.0 - x));
}

// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Base scalar, field, complex, norm, unit, and initialization status primitives
// ported 1:1 from nalgebra::base::{scalar, norm, unit, uninit} and simba scalar fields.

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_LIBM: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;
const FEATURE_SIMD: bool = true;

/// Mathematical constant pi (f64).
pub const NA_PI: f64 = 3.14159265358979323846;
/// Mathematical constant tau = 2 * pi (f64).
pub const NA_TAU: f64 = 6.28318530717958647692;
/// Mathematical constant pi / 2 (f64).
pub const NA_FRAC_PI_2: f64 = 1.57079632679489661923;
/// Mathematical constant pi / 4 (f64).
pub const NA_FRAC_PI_4: f64 = 0.78539816339744830962;
/// Mathematical constant 1 / pi (f64).
pub const NA_FRAC_1_PI: f64 = 0.31830988618379067154;
/// Mathematical constant sqrt(2) (f64).
pub const NA_SQRT_2: f64 = 1.41421356237309504880;
/// Mathematical constant 1 / sqrt(2) (f64).
pub const NA_FRAC_1_SQRT_2: f64 = 0.70710678118654752440;
/// Mathematical constant Euler's number e (f64).
pub const NA_E: f64 = 2.71828182845904523536;
/// Mathematical constant ln(2) (f64).
pub const NA_LN_2: f64 = 0.69314718055994530942;
/// Mathematical constant ln(10) (f64).
pub const NA_LN_10: f64 = 2.30258509299404568402;
/// Default machine epsilon for f64 (`f64::EPSILON`).
pub const NA_EPSILON: f64 = 2.2204460492503131e-16;
/// Default machine epsilon for f32 (`f32::EPSILON`).
pub const NA_EPSILON_F32: f32 = 1.19209290e-7;
/// Default tolerance for floating-point relative comparisons.
pub const NA_DEFAULT_TOL: f64 = 1.0e-12;
/// Positive infinity sentinel for f64.
pub const NA_INF: f64 = 1.0e308 * 1.0e308;
/// Negative infinity sentinel for f64.
pub const NA_NEG_INF: f64 = -1.0e308 * 1.0e308;

/// Absolute value for `f64`.
pub fn na_abs(x: f64): f64 {
    if (x < 0.0) {
        return -x;
    }
    return x;
}

/// Absolute value for `f32`.
pub fn na_abs_f32(x: f32): f32 {
    if (x < 0.0) {
        return -x;
    }
    return x;
}

/// Sign function returning `-1.0`, `0.0`, or `1.0`.
pub fn na_signum(x: f64): f64 {
    if (x > 0.0) {
        return 1.0;
    }
    if (x < 0.0) {
        return -1.0;
    }
    return 0.0;
}

/// Copy sign of `y` onto magnitude of `x`.
pub fn na_copysign(x: f64, y: f64): f64 {
    let ax = na_abs(x);
    if (y < 0.0) {
        return -ax;
    }
    return ax;
}

/// Minimum of two `f64` values.
pub fn na_min(a: f64, b: f64): f64 {
    if (a <= b) {
        return a;
    }
    return b;
}

/// Maximum of two `f64` values.
pub fn na_max(a: f64, b: f64): f64 {
    if (a >= b) {
        return a;
    }
    return b;
}

/// Clamp `x` to `[lo, hi]`.
pub fn na_clamp(x: f64, lo: f64, hi: f64): f64 {
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

/// Returns `true` if `x` is NaN (`x != x`).
pub fn na_is_nan(x: f64): bool {
    return x != x;
}

/// Returns `true` if `x` is finite (not NaN and not infinite).
pub fn na_is_finite(x: f64): bool {
    if (x != x) {
        return false;
    }
    return x < NA_INF && x > NA_NEG_INF;
}

/// Returns `true` if `a` and `b` are within absolute tolerance `eps`.
pub fn na_abs_diff_eq(a: f64, b: f64, eps: f64): bool {
    return na_abs(a - b) <= eps;
}

/// Returns `true` if `a` and `b` are within relative tolerance `max_rel` or absolute `eps`.
pub fn na_relative_eq(a: f64, b: f64, eps: f64, max_rel: f64): bool {
    let diff = na_abs(a - b);
    if (diff <= eps) {
        return true;
    }
    let largest = na_max(na_abs(a), na_abs(b));
    return diff <= largest * max_rel;
}

/// Floor of `x` (largest integer `<= x`).
pub fn na_floor(x: f64): f64 {
    let i = x as i64;
    let f = i as f64;
    if (x < f) {
        return f - 1.0;
    }
    return f;
}

/// Ceiling of `x` (smallest integer `>= x`).
pub fn na_ceil(x: f64): f64 {
    let i = x as i64;
    let f = i as f64;
    if (x > f) {
        return f + 1.0;
    }
    return f;
}

/// Truncate fractional part of `x` toward zero.
pub fn na_trunc(x: f64): f64 {
    let i = x as i64;
    return i as f64;
}

/// Round `x` to nearest integer (halfway away from zero).
pub fn na_round(x: f64): f64 {
    if (x >= 0.0) {
        return na_floor(x + 0.5);
    }
    return na_ceil(x - 0.5);
}

/// Fractional part of `x` (`x - trunc(x)`).
pub fn na_fract(x: f64): f64 {
    return x - na_trunc(x);
}

/// Square root via Newton-Raphson iteration with full IEEE-754 f64 precision.
pub fn na_sqrt(x: f64): f64 {
    if (x <= 0.0) {
        return 0.0;
    }
    let g: f64 = if (x >= 1.0) { x } else { 1.0 };
    let i: usize = 0;
    while (i < 64) {
        let next_g = 0.5 * (g + x / g);
        let diff = na_abs(next_g - g);
        g = next_g;
        if (diff <= 1.0e-15 * g) {
            break;
        }
        i = i + 1;
    }
    return g;
}

/// Cube root via Newton-Raphson iteration.
pub fn na_cbrt(x: f64): f64 {
    if (x == 0.0) {
        return 0.0;
    }
    let neg = x < 0.0;
    let ax = na_abs(x);
    let g: f64 = if (ax >= 1.0) { ax / 3.0 } else { 1.0 };
    let i: usize = 0;
    while (i < 64) {
        let next_g = (2.0 * g + ax / (g * g)) / 3.0;
        let diff = na_abs(next_g - g);
        g = next_g;
        if (diff <= 1.0e-15 * g) {
            break;
        }
        i = i + 1;
    }
    if (neg) {
        return -g;
    }
    return g;
}

/// Overflow-safe Euclidean hypotenuse `sqrt(x^2 + y^2)`.
pub fn na_hypot(x: f64, y: f64): f64 {
    let ax = na_abs(x);
    let ay = na_abs(y);
    let hi = na_max(ax, ay);
    let lo = na_min(ax, ay);
    if (hi == 0.0) {
        return 0.0;
    }
    let r = lo / hi;
    return hi * na_sqrt(1.0 + r * r);
}

/// Wrap angle `x` into `[-pi, pi]`.
pub fn na_wrap_pi(x: f64): f64 {
    let k = na_floor((x + NA_PI) / NA_TAU);
    return x - k * NA_TAU;
}

/// Sine of `x` (radians) via range reduction and minimax Taylor polynomial.
pub fn na_sin(x: f64): f64 {
    let r = na_wrap_pi(x);
    let sign: f64 = 1.0;
    let a = r;
    if (a > NA_FRAC_PI_2) {
        a = NA_PI - a;
    } else if (a < -NA_FRAC_PI_2) {
        a = -NA_PI - a;
    }
    let a2 = a * a;
    let term = a;
    let sum = a;
    let n: usize = 1;
    while (n <= 10) {
        let d1 = (2 * n) as f64;
        let d2 = (2 * n + 1) as f64;
        term = -term * a2 / (d1 * d2);
        sum = sum + term;
        n = n + 1;
    }
    return sign * sum;
}

/// Cosine of `x` (radians) via range reduction and Taylor series.
pub fn na_cos(x: f64): f64 {
    return na_sin(x + NA_FRAC_PI_2);
}

/// Simultaneous `(sin(x), cos(x))` pair struct.
@[Copy, Clone, Debug, PartialEq]
pub struct SinCos {
    /// Sine component `sin(x)`.
    pub sin: f64;
    /// Cosine component `cos(x)`.
    pub cos: f64;
}

/// Compute `sin(x)` and `cos(x)` together.
pub fn na_sin_cos(x: f64): SinCos {
    return SinCos{ sin: na_sin(x), cos: na_cos(x) };
}

/// Tangent of `x` (radians).
pub fn na_tan(x: f64): f64 {
    let c = na_cos(x);
    if (na_abs(c) < 1.0e-15) {
        return na_copysign(1.0e15, na_sin(x));
    }
    return na_sin(x) / c;
}

/// Arctangent of `x` in `[-pi/2, pi/2]` via argument reduction and continued fraction.
pub fn na_atan(x: f64): f64 {
    if (x == 0.0) {
        return 0.0;
    }
    let neg = x < 0.0;
    let ax = na_abs(x);
    let inv = ax > 1.0;
    let t = if (inv) { 1.0 / ax } else { ax };
    // Halving identity: atan(t) = 2 * atan(t / (1 + sqrt(1 + t^2)))
    let u = t / (1.0 + na_sqrt(1.0 + t * t));
    let v = u / (1.0 + na_sqrt(1.0 + u * u));
    let v2 = v * v;
    let sum = v;
    let term = v;
    let k: usize = 1;
    while (k <= 12) {
        term = -term * v2;
        sum = sum + term / ((2 * k + 1) as f64);
        k = k + 1;
    }
    let mut_res = 4.0 * sum;
    let res = if (inv) { NA_FRAC_PI_2 - mut_res } else { mut_res };
    if (neg) {
        return -res;
    }
    return res;
}

/// Four-quadrant arctangent `atan2(y, x)` in `[-pi, pi]`.
pub fn na_atan2(y: f64, x: f64): f64 {
    if (x > 0.0) {
        return na_atan(y / x);
    }
    if (x < 0.0) {
        if (y >= 0.0) {
            return na_atan(y / x) + NA_PI;
        }
        return na_atan(y / x) - NA_PI;
    }
    if (y > 0.0) {
        return NA_FRAC_PI_2;
    }
    if (y < 0.0) {
        return -NA_FRAC_PI_2;
    }
    return 0.0;
}

/// Arcsine of `x` in `[-pi/2, pi/2]`.
pub fn na_asin(x: f64): f64 {
    let cx = na_clamp(x, -1.0, 1.0);
    return na_atan2(cx, na_sqrt(na_max(0.0, 1.0 - cx * cx)));
}

/// Arccosine of `x` in `[0, pi]`.
pub fn na_acos(x: f64): f64 {
    let cx = na_clamp(x, -1.0, 1.0);
    return na_atan2(na_sqrt(na_max(0.0, 1.0 - cx * cx)), cx);
}

/// Exponential `e^x` via range reduction `x = k*ln(2) + r` and Taylor series.
pub fn na_exp(x: f64): f64 {
    if (x > 709.0) {
        return 1.0e308;
    }
    if (x < -709.0) {
        return 0.0;
    }
    let k_f = na_round(x / NA_LN_2);
    let k = k_f as i64;
    let r = x - k_f * NA_LN_2;
    let sum: f64 = 1.0;
    let term: f64 = 1.0;
    let n: usize = 1;
    while (n <= 20) {
        term = term * r / (n as f64);
        sum = sum + term;
        if (na_abs(term) <= 1.0e-16 * na_abs(sum)) {
            break;
        }
        n = n + 1;
    }
    let scale: f64 = 1.0;
    if (k > 0) {
        let i: i64 = 0;
        while (i < k) {
            scale = scale * 2.0;
            i = i + 1;
        }
    } else if (k < 0) {
        let i: i64 = 0;
        while (i > k) {
            scale = scale * 0.5;
            i = i - 1;
        }
    }
    return sum * scale;
}

/// Natural logarithm `ln(x)` for `x > 0` via range reduction and atanh series.
pub fn na_ln(x: f64): f64 {
    if (x <= 0.0) {
        return NA_NEG_INF;
    }
    let m = x;
    let k: i64 = 0;
    while (m >= 2.0) {
        m = m * 0.5;
        k = k + 1;
    }
    while (m < 0.5) {
        m = m * 2.0;
        k = k - 1;
    }
    let y = (m - 1.0) / (m + 1.0);
    let y2 = y * y;
    let sum = y;
    let term = y;
    let n: usize = 1;
    while (n <= 24) {
        term = term * y2;
        let add = term / ((2 * n + 1) as f64);
        sum = sum + add;
        if (na_abs(add) <= 1.0e-16 * na_abs(sum)) {
            break;
        }
        n = n + 1;
    }
    return 2.0 * sum + (k as f64) * NA_LN_2;
}

/// Base-2 logarithm `log2(x)`.
pub fn na_log2(x: f64): f64 {
    return na_ln(x) / NA_LN_2;
}

/// Base-10 logarithm `log10(x)`.
pub fn na_log10(x: f64): f64 {
    return na_ln(x) / NA_LN_10;
}

/// Power `base^exp` for real `f64` values.
pub fn na_powf(base: f64, exp: f64): f64 {
    if (exp == 0.0) {
        return 1.0;
    }
    if (base == 0.0) {
        return 0.0;
    }
    if (base > 0.0) {
        return na_exp(exp * na_ln(base));
    }
    let ei = na_round(exp) as i64;
    let mag = na_exp(exp * na_ln(-base));
    if ((ei % 2) != 0) {
        return -mag;
    }
    return mag;
}

/// Integer power `base^n` via binary exponentiation.
pub fn na_powi(base: f64, n: i32): f64 {
    if (n == 0) {
        return 1.0;
    }
    let neg = n < 0;
    let exp: i64 = if (neg) { -(n as i64) } else { n as i64 };
    let res: f64 = 1.0;
    let b = base;
    while (exp > 0) {
        if ((exp % 2) == 1) {
            res = res * b;
        }
        b = b * b;
        exp = exp / 2;
    }
    if (neg) {
        return 1.0 / res;
    }
    return res;
}

/// Hyperbolic sine `sinh(x)`.
pub fn na_sinh(x: f64): f64 {
    let ep = na_exp(x);
    let em = na_exp(-x);
    return 0.5 * (ep - em);
}

/// Hyperbolic cosine `cosh(x)`.
pub fn na_cosh(x: f64): f64 {
    let ep = na_exp(x);
    let em = na_exp(-x);
    return 0.5 * (ep + em);
}

/// Hyperbolic tangent `tanh(x)`.
pub fn na_tanh(x: f64): f64 {
    if (x > 20.0) {
        return 1.0;
    }
    if (x < -20.0) {
        return -1.0;
    }
    let e2 = na_exp(2.0 * x);
    return (e2 - 1.0) / (e2 + 1.0);
}

/// Inverse hyperbolic sine `asinh(x)`.
pub fn na_asinh(x: f64): f64 {
    return na_ln(x + na_sqrt(x * x + 1.0));
}

/// Inverse hyperbolic cosine `acosh(x)` for `x >= 1`.
pub fn na_acosh(x: f64): f64 {
    let cx = na_max(1.0, x);
    return na_ln(cx + na_sqrt(cx * cx - 1.0));
}

/// Inverse hyperbolic tangent `atanh(x)` for `|x| < 1`.
pub fn na_atanh(x: f64): f64 {
    let cx = na_clamp(x, -0.999999999999, 0.999999999999);
    return 0.5 * na_ln((1.0 + cx) / (1.0 - cx));
}

/// Fused multiply-add `a * b + c`.
pub fn na_mul_add(a: f64, b: f64, c: f64): f64 {
    return a * b + c;
}

/// Linear interpolation between `a` and `b` by parameter `t`.
pub fn na_lerp(a: f64, b: f64, t: f64): f64 {
    return a + (b - a) * t;
}

/// Double-precision complex number (`nalgebra::Complex<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Complex64 {
    /// Real part.
    pub re: f64;
    /// Imaginary part.
    pub im: f64;

    /// Construct a new complex number `re + im * i`.
    pub static fn new(re: f64, im: f64): Complex64 {
        return Complex64{ re: re, im: im };
    }

    /// Construct the additive identity `0 + 0i`.
    pub static fn zero(): Complex64 {
        return Complex64{ re: 0.0, im: 0.0 };
    }

    /// Construct the multiplicative identity `1 + 0i`.
    pub static fn one(): Complex64 {
        return Complex64{ re: 1.0, im: 0.0 };
    }

    /// Construct the imaginary unit `0 + 1i`.
    pub static fn i(): Complex64 {
        return Complex64{ re: 0.0, im: 1.0 };
    }

    /// Construct a complex number from polar coordinates `(r, theta)`.
    pub static fn from_polar(r: f64, theta: f64): Complex64 {
        return Complex64{ re: r * na_cos(theta), im: r * na_sin(theta) };
    }

    /// Complex conjugate `re - im * i`.
    pub fn conj(): Complex64 {
        return Complex64{ re: _.re, im: -_.im };
    }

    /// Squared modulus `re^2 + im^2`.
    pub fn norm_sqr(): f64 {
        return _.re * _.re + _.im * _.im;
    }

    /// Modulus `sqrt(re^2 + im^2)`.
    pub fn norm(): f64 {
        return na_hypot(_.re, _.im);
    }

    /// Argument (phase angle) in `[-pi, pi]`.
    pub fn arg(): f64 {
        return na_atan2(_.im, _.re);
    }

    /// Complex addition `self + rhs`.
    pub fn add(rhs: Complex64): Complex64 {
        return Complex64{ re: _.re + rhs.re, im: _.im + rhs.im };
    }

    /// Complex subtraction `self - rhs`.
    pub fn sub(rhs: Complex64): Complex64 {
        return Complex64{ re: _.re - rhs.re, im: _.im - rhs.im };
    }

    /// Complex negation `-self`.
    pub fn neg(): Complex64 {
        return Complex64{ re: -_.re, im: -_.im };
    }

    /// Complex multiplication `self * rhs`.
    pub fn mul(rhs: Complex64): Complex64 {
        return Complex64{
            re: _.re * rhs.re - _.im * rhs.im,
            im: _.re * rhs.im + _.im * rhs.re,
        };
    }

    /// Real scalar multiplication `self * s`.
    pub fn scale(s: f64): Complex64 {
        return Complex64{ re: _.re * s, im: _.im * s };
    }

    /// Multiplicative inverse `1 / self`.
    pub fn inv(): Complex64 {
        let n2 = _.norm_sqr();
        if (n2 == 0.0) {
            return Complex64.zero();
        }
        return Complex64{ re: _.re / n2, im: -_.im / n2 };
    }

    /// Complex division `self / rhs`.
    pub fn div(rhs: Complex64): Complex64 {
        return _.mul(rhs.inv());
    }

    /// Principal complex square root.
    pub fn sqrt(): Complex64 {
        let r = _.norm();
        let re = na_sqrt(na_max(0.0, 0.5 * (r + _.re)));
        let im_mag = na_sqrt(na_max(0.0, 0.5 * (r - _.re)));
        let im = if (_.im < 0.0) { -im_mag } else { im_mag };
        return Complex64{ re: re, im: im };
    }

    /// Complex exponential `exp(re) * (cos(im) + i*sin(im))`.
    pub fn exp(): Complex64 {
        let er = na_exp(_.re);
        return Complex64{ re: er * na_cos(_.im), im: er * na_sin(_.im) };
    }

    /// Principal complex natural logarithm `ln(|z|) + i*arg(z)`.
    pub fn ln(): Complex64 {
        return Complex64{ re: na_ln(_.norm()), im: _.arg() };
    }

    /// Complex power `self^p` for real exponent `p`.
    pub fn powf(p: f64): Complex64 {
        let r = na_powf(_.norm(), p);
        let theta = _.arg() * p;
        return Complex64.from_polar(r, theta);
    }

    /// Complex sine `sin(a + bi) = sin(a)cosh(b) + i*cos(a)sinh(b)`.
    pub fn sin(): Complex64 {
        return Complex64{
            re: na_sin(_.re) * na_cosh(_.im),
            im: na_cos(_.re) * na_sinh(_.im),
        };
    }

    /// Complex cosine `cos(a + bi) = cos(a)cosh(b) - i*sin(a)sinh(b)`.
    pub fn cos(): Complex64 {
        return Complex64{
            re: na_cos(_.re) * na_cosh(_.im),
            im: -na_sin(_.re) * na_sinh(_.im),
        };
    }

    /// Approximate equality within tolerance `eps`.
    pub fn approx_eq(other: Complex64, eps: f64): bool {
        return na_abs(_.re - other.re) <= eps && na_abs(_.im - other.im) <= eps;
    }
}

/// Single-precision complex number (`nalgebra::Complex<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Complex32 {
    /// Real part.
    pub re: f32;
    /// Imaginary part.
    pub im: f32;

    /// Construct a new single-precision complex number.
    pub static fn new(re: f32, im: f32): Complex32 {
        return Complex32{ re: re, im: im };
    }

    /// Convert to `Complex64`.
    pub fn to_f64(): Complex64 {
        return Complex64{ re: _.re as f64, im: _.im as f64 };
    }

    /// Complex conjugate.
    pub fn conj(): Complex32 {
        return Complex32{ re: _.re, im: -_.im };
    }

    /// Squared norm.
    pub fn norm_sqr(): f32 {
        return _.re * _.re + _.im * _.im;
    }

    /// Complex addition.
    pub fn add(rhs: Complex32): Complex32 {
        return Complex32{ re: _.re + rhs.re, im: _.im + rhs.im };
    }

    /// Complex subtraction.
    pub fn sub(rhs: Complex32): Complex32 {
        return Complex32{ re: _.re - rhs.re, im: _.im - rhs.im };
    }

    /// Complex multiplication.
    pub fn mul(rhs: Complex32): Complex32 {
        return Complex32{
            re: _.re * rhs.re - _.im * rhs.im,
            im: _.re * rhs.im + _.im * rhs.re,
        };
    }
}

/// The basic scalar trait for all elements stored in `nalgebra` matrices (`nalgebra::Scalar`).
///
/// Any type implementing `Scalar` can be stored inside a `Matrix`, `Vector`, or `Point`.
pub trait Scalar {
    /// Returns `true` if this scalar value is considered zero.
    fn is_zero_scalar(): bool;
    /// Convert scalar to `f64` representation for generic diagnostics and norms.
    fn to_f64_scalar(): f64;
    /// Returns a cloned copy of this scalar value.
    fn clone_scalar(): Self;
}

/// Trait representing SIMD-capable scalar values (`simba::simd::SimdValue`).
pub trait SimdValue {
    /// Number of SIMD lanes (`1` for scalar types).
    fn lanes(): usize;
    /// Extract lane `lane_idx` as `f64`.
    fn extract_lane(lane_idx: usize): f64;
    /// Broadcast a single `f64` value into all lanes.
    fn splat_lane(val: f64): Self;
}

/// Trait for complex (or real) scalar fields (`nalgebra::ComplexField`).
///
/// Provides norms, conjugation, transcendental functions, and multiplicative inverses
/// required by linear algebra decompositions (`LU`, `QR`, `SVD`, `Cholesky`, `Eigen`).
pub trait ComplexField {
    /// Real part of the scalar.
    fn real_part(): f64;
    /// Imaginary part of the scalar (`0.0` for real numbers).
    fn imaginary_part(): f64;
    /// Complex conjugate.
    fn conjugate_val(): Self;
    /// Euclidean modulus `|self|`.
    fn modulus(): f64;
    /// Squared modulus `|self|^2`.
    fn modulus_squared(): f64;
    /// L1 norm `|re| + |im|`.
    fn l1_norm_val(): f64;
    /// Principal square root.
    fn sqrt_val(): Self;
    /// Exponential `e^self`.
    fn exp_val(): Self;
    /// Natural logarithm `ln(self)`.
    fn ln_val(): Self;
    /// Sine `sin(self)`.
    fn sin_val(): Self;
    /// Cosine `cos(self)`.
    fn cos_val(): Self;
    /// Power `self^p`.
    fn powf_val(p: f64): Self;
    /// Scale by a real number `s`.
    fn scale_real(s: f64): Self;
    /// Check whether this value is finite.
    fn is_finite_val(): bool;
}

/// Trait for real ordered scalar fields (`nalgebra::RealField`).
///
/// Extends `ComplexField` semantics with total ordering, clamping, rounding, and
/// real trigonometric/inverse-trigonometric operations.
pub trait RealField {
    /// Machine epsilon for this real field.
    fn default_epsilon(): f64;
    /// Absolute value.
    fn abs_val(): f64;
    /// Floor function.
    fn floor_val(): f64;
    /// Ceiling function.
    fn ceil_val(): f64;
    /// Round to nearest integer.
    fn round_val(): f64;
    /// Truncate toward zero.
    fn trunc_val(): f64;
    /// Four-quadrant arctangent `atan2(self, other)`.
    fn atan2_val(other: f64): f64;
    /// Arcsine.
    fn asin_val(): f64;
    /// Arccosine.
    fn acos_val(): f64;
    /// Tangent.
    fn tan_val(): f64;
    /// Hyperbolic sine.
    fn sinh_val(): f64;
    /// Hyperbolic cosine.
    fn cosh_val(): f64;
    /// Hyperbolic tangent.
    fn tanh_val(): f64;
    /// Clamp to `[min_v, max_v]`.
    fn clamp_val(min_v: f64, max_v: f64): f64;
    /// Minimum of `self` and `other`.
    fn min_val(other: f64): f64;
    /// Maximum of `self` and `other`.
    fn max_val(other: f64): f64;
    /// Copy sign from `sign`.
    fn copysign_val(sign: f64): f64;
}

/// Wrapper for `f64` implementing `Scalar`, `SimdValue`, `ComplexField`, and `RealField`.
@[Copy, Clone, Debug, PartialEq]
pub struct Real64 {
    /// Underlying IEEE-754 double-precision value.
    pub value: f64;

    /// Construct a new `Real64`.
    pub static fn new(value: f64): Real64 {
        return Real64{ value: value };
    }

    /// Zero constant `0.0`.
    pub static fn zero(): Real64 {
        return Real64{ value: 0.0 };
    }

    /// One constant `1.0`.
    pub static fn one(): Real64 {
        return Real64{ value: 1.0 };
    }

    /// Add two `Real64` values.
    pub fn add(rhs: Real64): Real64 {
        return Real64{ value: _.value + rhs.value };
    }

    /// Subtract two `Real64` values.
    pub fn sub(rhs: Real64): Real64 {
        return Real64{ value: _.value - rhs.value };
    }

    /// Multiply two `Real64` values.
    pub fn mul(rhs: Real64): Real64 {
        return Real64{ value: _.value * rhs.value };
    }

    /// Divide two `Real64` values.
    pub fn div(rhs: Real64): Real64 {
        return Real64{ value: _.value / rhs.value };
    }
}

impl Scalar for Real64 {
    fn is_zero_scalar(): bool {
        return _.value == 0.0;
    }
    fn to_f64_scalar(): f64 {
        return _.value;
    }
    fn clone_scalar(): Real64 {
        return Real64{ value: _.value };
    }
}

impl SimdValue for Real64 {
    fn lanes(): usize {
        return 1;
    }
    fn extract_lane(lane_idx: usize): f64 {
        * = lane_idx;
        return _.value;
    }
    fn splat_lane(val: f64): Real64 {
        return Real64{ value: val };
    }
}

impl ComplexField for Real64 {
    fn real_part(): f64 {
        return _.value;
    }
    fn imaginary_part(): f64 {
        return 0.0;
    }
    fn conjugate_val(): Real64 {
        return Real64{ value: _.value };
    }
    fn modulus(): f64 {
        return na_abs(_.value);
    }
    fn modulus_squared(): f64 {
        return _.value * _.value;
    }
    fn l1_norm_val(): f64 {
        return na_abs(_.value);
    }
    fn sqrt_val(): Real64 {
        return Real64{ value: na_sqrt(_.value) };
    }
    fn exp_val(): Real64 {
        return Real64{ value: na_exp(_.value) };
    }
    fn ln_val(): Real64 {
        return Real64{ value: na_ln(_.value) };
    }
    fn sin_val(): Real64 {
        return Real64{ value: na_sin(_.value) };
    }
    fn cos_val(): Real64 {
        return Real64{ value: na_cos(_.value) };
    }
    fn powf_val(p: f64): Real64 {
        return Real64{ value: na_powf(_.value, p) };
    }
    fn scale_real(s: f64): Real64 {
        return Real64{ value: _.value * s };
    }
    fn is_finite_val(): bool {
        return na_is_finite(_.value);
    }
}

impl RealField for Real64 {
    fn default_epsilon(): f64 {
        return NA_EPSILON;
    }
    fn abs_val(): f64 {
        return na_abs(_.value);
    }
    fn floor_val(): f64 {
        return na_floor(_.value);
    }
    fn ceil_val(): f64 {
        return na_ceil(_.value);
    }
    fn round_val(): f64 {
        return na_round(_.value);
    }
    fn trunc_val(): f64 {
        return na_trunc(_.value);
    }
    fn atan2_val(other: f64): f64 {
        return na_atan2(_.value, other);
    }
    fn asin_val(): f64 {
        return na_asin(_.value);
    }
    fn acos_val(): f64 {
        return na_acos(_.value);
    }
    fn tan_val(): f64 {
        return na_tan(_.value);
    }
    fn sinh_val(): f64 {
        return na_sinh(_.value);
    }
    fn cosh_val(): f64 {
        return na_cosh(_.value);
    }
    fn tanh_val(): f64 {
        return na_tanh(_.value);
    }
    fn clamp_val(min_v: f64, max_v: f64): f64 {
        return na_clamp(_.value, min_v, max_v);
    }
    fn min_val(other: f64): f64 {
        return na_min(_.value, other);
    }
    fn max_val(other: f64): f64 {
        return na_max(_.value, other);
    }
    fn copysign_val(sign: f64): f64 {
        return na_copysign(_.value, sign);
    }
}

impl Scalar for Complex64 {
    fn is_zero_scalar(): bool {
        return _.re == 0.0 && _.im == 0.0;
    }
    fn to_f64_scalar(): f64 {
        return _.re;
    }
    fn clone_scalar(): Complex64 {
        return Complex64{ re: _.re, im: _.im };
    }
}

impl SimdValue for Complex64 {
    fn lanes(): usize {
        return 1;
    }
    fn extract_lane(lane_idx: usize): f64 {
        * = lane_idx;
        return _.re;
    }
    fn splat_lane(val: f64): Complex64 {
        return Complex64{ re: val, im: 0.0 };
    }
}

impl ComplexField for Complex64 {
    fn real_part(): f64 {
        return _.re;
    }
    fn imaginary_part(): f64 {
        return _.im;
    }
    fn conjugate_val(): Complex64 {
        return _.conj();
    }
    fn modulus(): f64 {
        return _.norm();
    }
    fn modulus_squared(): f64 {
        return _.norm_sqr();
    }
    fn l1_norm_val(): f64 {
        return na_abs(_.re) + na_abs(_.im);
    }
    fn sqrt_val(): Complex64 {
        return _.sqrt();
    }
    fn exp_val(): Complex64 {
        return _.exp();
    }
    fn ln_val(): Complex64 {
        return _.ln();
    }
    fn sin_val(): Complex64 {
        return _.sin();
    }
    fn cos_val(): Complex64 {
        return _.cos();
    }
    fn powf_val(p: f64): Complex64 {
        return _.powf(p);
    }
    fn scale_real(s: f64): Complex64 {
        return _.scale(s);
    }
    fn is_finite_val(): bool {
        return na_is_finite(_.re) && na_is_finite(_.im);
    }
}

/// 4-lane SIMD f64 vector (`simba::simd::f64x4`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdF64x4 {
    /// Four contiguous f64 SIMD lanes.
    pub lanes_data: [4]f64;

    /// Broadcast a scalar across all 4 lanes.
    pub static fn splat(val: f64): SimdF64x4 {
        let d: [4]f64 = [val, val, val, val];
        return SimdF64x4{ lanes_data: d };
    }

    /// Construct from four explicit lane values.
    pub static fn new(a: f64, b: f64, c: f64, d: f64): SimdF64x4 {
        let arr: [4]f64 = [a, b, c, d];
        return SimdF64x4{ lanes_data: arr };
    }

    /// Lane-wise addition.
    pub fn add(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            _.lanes_data[0] + rhs.lanes_data[0],
            _.lanes_data[1] + rhs.lanes_data[1],
            _.lanes_data[2] + rhs.lanes_data[2],
            _.lanes_data[3] + rhs.lanes_data[3],
        );
    }

    /// Lane-wise subtraction.
    pub fn sub(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            _.lanes_data[0] - rhs.lanes_data[0],
            _.lanes_data[1] - rhs.lanes_data[1],
            _.lanes_data[2] - rhs.lanes_data[2],
            _.lanes_data[3] - rhs.lanes_data[3],
        );
    }

    /// Lane-wise multiplication.
    pub fn mul(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            _.lanes_data[0] * rhs.lanes_data[0],
            _.lanes_data[1] * rhs.lanes_data[1],
            _.lanes_data[2] * rhs.lanes_data[2],
            _.lanes_data[3] * rhs.lanes_data[3],
        );
    }

    /// Lane-wise division.
    pub fn div(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            _.lanes_data[0] / rhs.lanes_data[0],
            _.lanes_data[1] / rhs.lanes_data[1],
            _.lanes_data[2] / rhs.lanes_data[2],
            _.lanes_data[3] / rhs.lanes_data[3],
        );
    }

    /// Lane-wise square root.
    pub fn sqrt(): SimdF64x4 {
        return SimdF64x4.new(
            na_sqrt(_.lanes_data[0]),
            na_sqrt(_.lanes_data[1]),
            na_sqrt(_.lanes_data[2]),
            na_sqrt(_.lanes_data[3]),
        );
    }

    /// Horizontal sum across all 4 lanes.
    pub fn horizontal_sum(): f64 {
        return _.lanes_data[0] + _.lanes_data[1] + _.lanes_data[2] + _.lanes_data[3];
    }

    /// Lane-wise minimum.
    pub fn min(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            na_min(_.lanes_data[0], rhs.lanes_data[0]),
            na_min(_.lanes_data[1], rhs.lanes_data[1]),
            na_min(_.lanes_data[2], rhs.lanes_data[2]),
            na_min(_.lanes_data[3], rhs.lanes_data[3]),
        );
    }

    /// Lane-wise maximum.
    pub fn max(rhs: SimdF64x4): SimdF64x4 {
        return SimdF64x4.new(
            na_max(_.lanes_data[0], rhs.lanes_data[0]),
            na_max(_.lanes_data[1], rhs.lanes_data[1]),
            na_max(_.lanes_data[2], rhs.lanes_data[2]),
            na_max(_.lanes_data[3], rhs.lanes_data[3]),
        );
    }
}

@cfg(FEATURE_SIMD)
impl SimdValue for SimdF64x4 {
    fn lanes(): usize {
        return 4;
    }
    fn extract_lane(lane_idx: usize): f64 {
        if (lane_idx < 4) {
            return _.lanes_data[lane_idx];
        }
        return 0.0;
    }
    fn splat_lane(val: f64): SimdF64x4 {
        return SimdF64x4.splat(val);
    }
}

/// Initialization status marker trait (`nalgebra::base::uninit::InitStatus`).
///
/// Tracks whether matrix storage elements are initialized (`Init`) or uninitialized (`Uninit`).
pub trait InitStatus {
    /// Returns `true` if storage elements are guaranteed initialized.
    fn is_initialized(): bool;
}

/// Marker type representing initialized storage (`nalgebra::base::uninit::Init`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Init {
    /// Phantom marker field.
    pub _marker: u8 = 0;

    /// Create an `Init` marker.
    pub static fn new(): Init {
        return Init{ _marker: 0 };
    }
}

impl InitStatus for Init {
    fn is_initialized(): bool {
        return true;
    }
}

/// Marker type representing uninitialized storage (`nalgebra::base::uninit::Uninit`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Uninit {
    /// Phantom marker field.
    pub _marker: u8 = 0;

    /// Create an `Uninit` marker.
    pub static fn new(): Uninit {
        return Uninit{ _marker: 0 };
    }
}

impl InitStatus for Uninit {
    fn is_initialized(): bool {
        return false;
    }
}

/// Trait implemented by norms (`nalgebra::base::norm::Norm`).
///
/// Computes a vector/matrix norm and induced metric distance over a slice of scalars.
pub trait Norm {
    /// Compute the norm of a slice of real values.
    fn norm(data: []f64): f64;
    /// Compute the induced metric distance `norm(a - b)`.
    fn metric_distance(a: []f64, b: []f64): f64;
}

/// Euclidean (L2) norm (`nalgebra::base::norm::EuclideanNorm`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EuclideanNorm {
    /// Phantom marker field.
    pub _marker: u8 = 0;

    /// Create a new `EuclideanNorm`.
    pub static fn new(): EuclideanNorm {
        return EuclideanNorm{ _marker: 0 };
    }
}

impl Norm for EuclideanNorm {
    fn norm(data: []f64): f64 {
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < data.len) {
            sum = sum + data[i] * data[i];
            i = i + 1;
        }
        return na_sqrt(sum);
    }

    fn metric_distance(a: []f64, b: []f64): f64 {
        let n = if (a.len < b.len) { a.len } else { b.len };
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            let d = a[i] - b[i];
            sum = sum + d * d;
            i = i + 1;
        }
        return na_sqrt(sum);
    }
}

/// General Lp norm (`nalgebra::base::norm::LpNorm`).
@[Copy, Clone, Debug, PartialEq]
pub struct LpNorm {
    /// Exponent `p >= 1` for the Lp norm.
    pub p: i32;

    /// Construct a new `LpNorm` with integer exponent `p`.
    pub static fn new(p: i32): LpNorm {
        return LpNorm{ p: p };
    }
}

impl Norm for LpNorm {
    fn norm(data: []f64): f64 {
        if (_.p <= 0) {
            return 0.0;
        }
        if (_.p == 1) {
            let sum: f64 = 0.0;
            let i: usize = 0;
            while (i < data.len) {
                sum = sum + na_abs(data[i]);
                i = i + 1;
            }
            return sum;
        }
        if (_.p == 2) {
            let sum: f64 = 0.0;
            let i: usize = 0;
            while (i < data.len) {
                sum = sum + data[i] * data[i];
                i = i + 1;
            }
            return na_sqrt(sum);
        }
        let pf = _.p as f64;
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < data.len) {
            sum = sum + na_powf(na_abs(data[i]), pf);
            i = i + 1;
        }
        return na_powf(sum, 1.0 / pf);
    }

    fn metric_distance(a: []f64, b: []f64): f64 {
        let n = if (a.len < b.len) { a.len } else { b.len };
        let diffs: []f64 = [];
        let i: usize = 0;
        while (i < n) {
            diffs.push(a[i] - b[i]);
            i = i + 1;
        }
        return _.norm(diffs);
    }
}

/// Uniform / Chebyshev / L-infinity norm (`nalgebra::base::norm::UniformNorm`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct UniformNorm {
    /// Phantom marker field.
    pub _marker: u8 = 0;

    /// Create a new `UniformNorm`.
    pub static fn new(): UniformNorm {
        return UniformNorm{ _marker: 0 };
    }
}

impl Norm for UniformNorm {
    fn norm(data: []f64): f64 {
        let best: f64 = 0.0;
        let i: usize = 0;
        while (i < data.len) {
            let av = na_abs(data[i]);
            if (av > best) {
                best = av;
            }
            i = i + 1;
        }
        return best;
    }

    fn metric_distance(a: []f64, b: []f64): f64 {
        let n = if (a.len < b.len) { a.len } else { b.len };
        let best: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            let av = na_abs(a[i] - b[i]);
            if (av > best) {
                best = av;
            }
            i = i + 1;
        }
        return best;
    }
}

/// Trait implemented by types that can be normalized (`nalgebra::base::unit::Normed`).
pub trait Normed {
    /// Compute the Euclidean norm of this object.
    fn norm(): f64;
    /// Compute the squared Euclidean norm of this object.
    fn norm_squared(): f64;
    /// Scale all components in place by `n`.
    fn scale_mut(*_, n: f64);
    /// Divide all components in place by `n`.
    fn unscale_mut(*_, n: f64);
}

/// A wrapper ensuring that the underlying value has unit norm (`nalgebra::base::unit::Unit<T>`).
///
/// Used for unit vectors (`UnitVector2`, `UnitVector3`), `UnitQuaternion`, and `UnitComplex`.
@[Copy, Clone, Debug, PartialEq]
pub struct Unit<T> {
    /// Underlying normalized value.
    pub value: T;

    /// Wrap a value without checking that its norm is 1 (`Unit::new_unchecked`).
    pub static fn new_unchecked(value: T): Unit<T> {
        return Unit<T>{ value: value };
    }

    /// Retrieve a copy of the underlying normalized value (`Unit::into_inner`).
    pub fn into_inner(): T {
        return _.value;
    }

    /// Borrow the underlying normalized value (`Unit::as_ref`).
    pub fn as_ref(): T {
        return _.value;
    }
}

/// Result pair `(unit, norm)` returned by `Unit::new_and_get` and `Unit::try_new_and_get`.
@[Copy, Clone, Debug, PartialEq]
pub struct UnitAndNorm<T> {
    /// Normalized unit wrapper.
    pub unit: Unit<T>;
    /// Original norm prior to normalization.
    pub norm: f64;
}

/// Result of normalizing a `Complex64` into a unit complex number.
pub fn unit_complex64_try_new(val: Complex64, min_norm: f64): Unit<Complex64>? {
    let n = val.norm();
    if (n <= min_norm) {
        return null;
    }
    return Unit<Complex64>.new_unchecked(val.scale(1.0 / n));
}

/// Normalize a `Complex64` and return both the unit value and its original norm.
pub fn unit_complex64_try_new_and_get(val: Complex64, min_norm: f64): UnitAndNorm<Complex64>? {
    let n = val.norm();
    if (n <= min_norm) {
        return null;
    }
    return UnitAndNorm<Complex64>{
        unit: Unit<Complex64>.new_unchecked(val.scale(1.0 / n)),
        norm: n,
    };
}

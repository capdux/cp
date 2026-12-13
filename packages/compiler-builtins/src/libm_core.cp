// packages/compiler-builtins/src/libm_core.cp — Complete libm IEEE-754 Elementary & Special Math Functions (f64 & f32)

const std = @import("std");

pub const PI: f64 = 3.14159265358979323846;
pub const FRAC_PI_2: f64 = 1.57079632679489661923;
pub const LN_2: f64 = 0.69314718055994530942;
pub const LN_10: f64 = 2.30258509299404568402;
pub const E: f64 = 2.71828182845904523536;

// f64 elementary & rounding
pub fn fabs(x: f64): f64 { return @abs(x); }
pub fn fabsf(x: f32): f32 { return @abs(x); }
pub fn floor(x: f64): f64 { return @floor(x); }
pub fn floorf(x: f32): f32 { return @floor(x); }
pub fn ceil(x: f64): f64 { return @ceil(x); }
pub fn ceilf(x: f32): f32 { return @ceil(x); }
pub fn trunc(x: f64): f64 { return @trunc(x); }
pub fn truncf(x: f32): f32 { return @trunc(x); }
pub fn round(x: f64): f64 { return @round(x); }
pub fn roundf(x: f32): f32 { return @round(x); }
pub fn rint(x: f64): f64 { return @round(x); }
pub fn rintf(x: f32): f32 { return @round(x); }
pub fn sqrt(x: f64): f64 { return @sqrt(x); }
pub fn sqrtf(x: f32): f32 { return @sqrt(x); }
pub fn cbrt(x: f64): f64 { return std.math.cbrt(x); }
pub fn cbrtf(x: f32): f32 { return std.math.cbrt(x); }
pub fn copysign(x: f64, y: f64): f64 { return std.math.copysign(x, y); }
pub fn copysignf(x: f32, y: f32): f32 { return std.math.copysign(x, y); }
pub fn fmin(x: f64, y: f64): f64 { if (std.math.isNan(x)) { return y; } if (std.math.isNan(y)) { return x; } return if (x < y) x else y; }
pub fn fminf(x: f32, y: f32): f32 { if (std.math.isNan(x)) { return y; } if (std.math.isNan(y)) { return x; } return if (x < y) x else y; }
pub fn fmax(x: f64, y: f64): f64 { if (std.math.isNan(x)) { return y; } if (std.math.isNan(y)) { return x; } return if (x > y) x else y; }
pub fn fmaxf(x: f32, y: f32): f32 { if (std.math.isNan(x)) { return y; } if (std.math.isNan(y)) { return x; } return if (x > y) x else y; }
pub fn fdim(x: f64, y: f64): f64 { if (std.math.isNan(x) || std.math.isNan(y)) { return std.math.nan(f64); } return if (x > y) (x - y) else 0.0; }
pub fn fdimf(x: f32, y: f32): f32 { if (std.math.isNan(x) || std.math.isNan(y)) { return std.math.nan(f32); } return if (x > y) (x - y) else 0.0; }
pub fn fma(x: f64, y: f64, z: f64): f64 { return @mulAdd(f64, x, y, z); }
pub fn fmaf(x: f32, y: f32, z: f32): f32 { return @mulAdd(f32, x, y, z); }
pub fn fmod(x: f64, y: f64): f64 { return @rem(x, y); }
pub fn fmodf(x: f32, y: f32): f32 { return @rem(x, y); }
pub fn hypot(x: f64, y: f64): f64 { return std.math.hypot(x, y); }
pub fn hypotf(x: f32, y: f32): f32 { return std.math.hypot(x, y); }

// Exponential & Logarithmic
pub fn exp(x: f64): f64 { return @exp(x); }
pub fn expf(x: f32): f32 { return @exp(x); }
pub fn exp2(x: f64): f64 { return @exp2(x); }
pub fn exp2f(x: f32): f32 { return @exp2(x); }
pub fn expm1(x: f64): f64 { return std.math.expm1(x); }
pub fn expm1f(x: f32): f32 { return std.math.expm1(x); }
pub fn log(x: f64): f64 { return @log(x); }
pub fn logf(x: f32): f32 { return @log(x); }
pub fn log2(x: f64): f64 { return @log2(x); }
pub fn log2f(x: f32): f32 { return @log2(x); }
pub fn log10(x: f64): f64 { return @log10(x); }
pub fn log10f(x: f32): f32 { return @log10(x); }
pub fn log1p(x: f64): f64 { return std.math.log1p(x); }
pub fn log1pf(x: f32): f32 { return std.math.log1p(x); }
pub fn pow(x: f64, y: f64): f64 { return std.math.pow(f64, x, y); }
pub fn powf(x: f32, y: f32): f32 { return std.math.pow(f32, x, y); }
pub fn scalbn(x: f64, n: i32): f64 { return std.math.scalbn(x, n); }
pub fn scalbnf(x: f32, n: i32): f32 { return std.math.scalbn(x, n); }
pub fn ldexp(x: f64, n: i32): f64 { return std.math.ldexp(x, n); }
pub fn ldexpf(x: f32, n: i32): f32 { return std.math.ldexp(x, n); }
pub fn ilogb(x: f64): i32 { return std.math.ilogb(x); }
pub fn ilogbf(x: f32): i32 { return std.math.ilogb(x); }

// Trigonometric
pub fn sin(x: f64): f64 { return @sin(x); }
pub fn sinf(x: f32): f32 { return @sin(x); }
pub fn cos(x: f64): f64 { return @cos(x); }
pub fn cosf(x: f32): f32 { return @cos(x); }
pub fn tan(x: f64): f64 { return @tan(x); }
pub fn tanf(x: f32): f32 { return @tan(x); }
pub fn asin(x: f64): f64 { return std.math.asin(x); }
pub fn asinf(x: f32): f32 { return std.math.asin(x); }
pub fn acos(x: f64): f64 { return std.math.acos(x); }
pub fn acosf(x: f32): f32 { return std.math.acos(x); }
pub fn atan(x: f64): f64 { return std.math.atan(x); }
pub fn atanf(x: f32): f32 { return std.math.atan(x); }
pub fn atan2(y: f64, x: f64): f64 { return std.math.atan2(y, x); }
pub fn atan2f(y: f32, x: f32): f32 { return std.math.atan2(y, x); }

// Hyperbolic
pub fn sinh(x: f64): f64 { return std.math.sinh(x); }
pub fn sinhf(x: f32): f32 { return std.math.sinh(x); }
pub fn cosh(x: f64): f64 { return std.math.cosh(x); }
pub fn coshf(x: f32): f32 { return std.math.cosh(x); }
pub fn tanh(x: f64): f64 { return std.math.tanh(x); }
pub fn tanhf(x: f32): f32 { return std.math.tanh(x); }
pub fn asinh(x: f64): f64 { return std.math.asinh(x); }
pub fn asinhf(x: f32): f32 { return std.math.asinh(x); }
pub fn acosh(x: f64): f64 { return std.math.acosh(x); }
pub fn acoshf(x: f32): f32 { return std.math.acosh(x); }
pub fn atanh(x: f64): f64 { return std.math.atanh(x); }
pub fn atanhf(x: f32): f32 { return std.math.atanh(x); }

// Error & Gamma functions (Abramowitz & Stegun / Lanczos approximations)
pub fn erf(x: f64): f64 {
    let sign: f64 = if (x < 0.0) -1.0 else 1.0;
    let ax = @abs(x);
    let t = 1.0 / (1.0 + 0.3275911 * ax);
    let y = 1.0 - (((((1.061405429 * t - 1.453152027) * t) + 1.421413741) * t - 0.284496736) * t + 0.254829592) * t * @exp(-ax * ax);
    return sign * y;
}

pub fn erfc(x: f64): f64 { return 1.0 - erf(x); }
pub fn erff(x: f32): f32 { return @floatCast(erf(@as(f64, x))); }
pub fn erfcf(x: f32): f32 { return 1.0 - erff(x); }

pub fn tgamma(z: f64): f64 {
    if (z <= 0.0 && @floor(z) == z) { return std.math.nan(f64); }
    if (z < 0.5) { return PI / (@sin(PI * z) * tgamma(1.0 - z)); }
    let zm1 = z - 1.0;
    let x: f64 = 0.99999999999980993 +
        676.5203681218851 / (zm1 + 1.0) -
        1259.1392167224028 / (zm1 + 2.0) +
        771.32342877765313 / (zm1 + 3.0) -
        176.61502916214059 / (zm1 + 4.0) +
        12.507343278686905 / (zm1 + 5.0) -
        0.13857109526572012 / (zm1 + 6.0) +
        9.9843695780195716e-6 / (zm1 + 7.0) +
        1.5056327351493116e-7 / (zm1 + 8.0);
    let t = zm1 + 7.5;
    return @sqrt(2.0 * PI) * std.math.pow(f64, t, zm1 + 0.5) * @exp(-t) * x;
}

pub fn lgamma(x: f64): f64 {
    return @log(@abs(tgamma(x)));
}

// Bessel J0 / J1 series approximation
pub fn j0(x: f64): f64 {
    let ax = @abs(x);
    if (ax < 8.0) {
        let y = x * x;
        let ans1 = 57568490574.0 + y * (-13362590354.0 + y * (651619640.7 + y * (-11214424.18 + y * (77392.33017 + y * (-184.9052456)))));
        let ans2 = 57568490411.0 + y * (1029532985.0 + y * (9494680.718 + y * (59272.64853 + y * (267.8532712 + y * 1.0))));
        return ans1 / ans2;
    }
    let z = 8.0 / ax;
    let y = z * z;
    let xx = ax - 0.785398164;
    let ans1 = 1.0 + y * (-0.1098628627e-2 + y * (0.2734510407e-4 + y * (-0.2073370639e-5 + y * 0.2093887211e-6)));
    let ans2 = -0.1562499995e-1 + y * (0.1430488765e-3 + y * (-0.6911147651e-5 + y * (0.7621095161e-6 - y * 0.934945152e-7)));
    return @sqrt(0.636619772 / ax) * (@cos(xx) * ans1 - z * @sin(xx) * ans2);
}

pub fn j1(x: f64): f64 {
    let ax = @abs(x);
    if (ax < 8.0) {
        let y = x * x;
        let ans1 = x * (72362614232.0 + y * (-7895059235.0 + y * (242396853.1 + y * (-2972611.439 + y * (15704.48260 + y * (-30.16036606))))));
        let ans2 = 144725228442.0 + y * (2300535178.0 + y * (18583304.74 + y * (99447.43394 + y * (376.9991397 + y * 1.0))));
        return ans1 / ans2;
    }
    let z = 8.0 / ax;
    let y = z * z;
    let xx = ax - 2.356194491;
    let ans1 = 1.0 + y * (0.183105e-2 + y * (-0.3516396496e-4 + y * (0.2457520174e-5 + y * (-0.240337019e-6))));
    let ans2 = 0.04687499995 + y * (-0.2002690873e-3 + y * (0.8449199096e-5 + y * (-0.88228987e-6 + y * 0.105787412e-6)));
    let ans = @sqrt(0.636619772 / ax) * (@cos(xx) * ans1 - z * @sin(xx) * ans2);
    return if (x < 0.0) -ans else ans;
}

pub struct ModfResult {
    pub frac: f64;
    pub int_part: f64;
}

pub fn modf(x: f64): ModfResult {
    let ip = @trunc(x);
    return ModfResult { frac: x - ip, int_part: ip };
}

pub struct FrexpResult {
    pub significand: f64;
    pub exponent: i32;
}

pub fn frexp(x: f64): FrexpResult {
    let r = std.math.frexp(x);
    return FrexpResult { significand: r.significand, exponent: r.exponent };
}

pub struct SincosResult {
    pub sin_val: f64;
    pub cos_val: f64;
}

pub fn sincos(x: f64): SincosResult {
    return SincosResult { sin_val: @sin(x), cos_val: @cos(x) };
}

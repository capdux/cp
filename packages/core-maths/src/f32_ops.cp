// Pure-CP IEEE 754 f32 mathematical functions backing `core-maths`.
import {
    abs64, copysign64, signum64, trunc64, floor64, ceil64, round64, fract64,
    mulAdd64, divEuclid64, remEuclid64, powf64, sqrt64, cbrt64, hypot64,
    exp64, exp2_64, expM1_64, ln64, ln1p64, log2_64, log10_64, log64,
    sin64, cos64, tan64, asin64, acos64, atan64, atan2_64,
    sinh64, cosh64, tanh64, asinh64, acosh64, atanh64, isNan64, isInf64, nan64,
} from "./f64_ops.cp";

pub const F32_PI: f32 = 3.14159265;
pub const F32_TAU: f32 = 6.28318531;
pub const F32_FRAC_PI_2: f32 = 1.57079633;
pub const F32_FRAC_PI_4: f32 = 0.78539816;
pub const F32_E: f32 = 2.71828183;
pub const F32_LN_2: f32 = 0.69314718;
pub const F32_LN_10: f32 = 2.30258509;
pub const F32_EPSILON: f32 = 1.19209290e-07;

pub struct SinCos32 {
    pub sin_val: f32;
    pub cos_val: f32;
    pub static fn init(s: f32, c: f32): SinCos32 { return SinCos32 { sin_val: s, cos_val: c }; }
}

pub fn nan32(): f32 { return nan64() as f32; }
pub fn isNan32(x: f32): bool { return x != x; }
pub fn isInf32(x: f32): bool { return isInf64(x as f64); }
pub fn floor32(x: f32): f32 { return floor64(x as f64) as f32; }
pub fn ceil32(x: f32): f32 { return ceil64(x as f64) as f32; }
pub fn round32(x: f32): f32 { return round64(x as f64) as f32; }
pub fn trunc32(x: f32): f32 { return trunc64(x as f64) as f32; }
pub fn fract32(x: f32): f32 { return fract64(x as f64) as f32; }
pub fn abs32(x: f32): f32 { return abs64(x as f64) as f32; }
pub fn signum32(x: f32): f32 { return signum64(x as f64) as f32; }
pub fn copysign32(x: f32, sign: f32): f32 { return copysign64(x as f64, sign as f64) as f32; }
pub fn mulAdd32(x: f32, a: f32, b: f32): f32 { return mulAdd64(x as f64, a as f64, b as f64) as f32; }
pub fn divEuclid32(x: f32, rhs: f32): f32 { return divEuclid64(x as f64, rhs as f64) as f32; }
pub fn remEuclid32(x: f32, rhs: f32): f32 { return remEuclid64(x as f64, rhs as f64) as f32; }

pub fn powi32(x: f32, n: i32): f32 {
    if (n == 0) return 1.0;
    let base: f32 = if (n < 0) 1.0 / x else x;
    let exp_u: u32 = if (n < 0) (-(n as i64)) as u32 else n as u32;
    let acc: f32 = 1.0;
    while (exp_u > 1) {
        if ((exp_u & 1) == 1) acc = acc * base;
        exp_u = exp_u / 2;
        base = base * base;
    }
    return acc * base;
}

pub fn powf32(x: f32, n: f32): f32 { return powf64(x as f64, n as f64) as f32; }
pub fn sqrt32(x: f32): f32 { return sqrt64(x as f64) as f32; }
pub fn exp32(x: f32): f32 { return exp64(x as f64) as f32; }
pub fn exp2_32(x: f32): f32 { return exp2_64(x as f64) as f32; }
pub fn ln32(x: f32): f32 { return ln64(x as f64) as f32; }
pub fn log32(x: f32, base: f32): f32 { return log64(x as f64, base as f64) as f32; }
pub fn log2_32(x: f32): f32 { return log2_64(x as f64) as f32; }
pub fn log10_32(x: f32): f32 { return log10_64(x as f64) as f32; }
pub fn cbrt32(x: f32): f32 { return cbrt64(x as f64) as f32; }
pub fn hypot32(x: f32, other: f32): f32 { return hypot64(x as f64, other as f64) as f32; }
pub fn sin32(x: f32): f32 { return sin64(x as f64) as f32; }
pub fn cos32(x: f32): f32 { return cos64(x as f64) as f32; }
pub fn sinCos32(x: f32): SinCos32 { return SinCos32.init(sin32(x), cos32(x)); }
pub fn tan32(x: f32): f32 { return tan64(x as f64) as f32; }
pub fn asin32(x: f32): f32 { return asin64(x as f64) as f32; }
pub fn acos32(x: f32): f32 { return acos64(x as f64) as f32; }
pub fn atan32(x: f32): f32 { return atan64(x as f64) as f32; }
pub fn atan2_32(y: f32, x: f32): f32 { return atan2_64(y as f64, x as f64) as f32; }
pub fn expM1_32(x: f32): f32 { return expM1_64(x as f64) as f32; }
pub fn ln1p32(x: f32): f32 { return ln1p64(x as f64) as f32; }
pub fn sinh32(x: f32): f32 { return sinh64(x as f64) as f32; }
pub fn cosh32(x: f32): f32 { return cosh64(x as f64) as f32; }
pub fn tanh32(x: f32): f32 { return tanh64(x as f64) as f32; }
pub fn asinh32(x: f32): f32 { return asinh64(x as f64) as f32; }
pub fn acosh32(x: f32): f32 { return acosh64(x as f64) as f32; }
pub fn atanh32(x: f32): f32 { return atanh64(x as f64) as f32; }

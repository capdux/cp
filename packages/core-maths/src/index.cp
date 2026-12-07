// Source: crates.io/core_maths@0.1.1 (https://github.com/robertbastian/core_maths, MIT) | Upstream LOC: 1221 -> CP LOC: 1045 (85.6%)

export {
    PI, TAU, FRAC_PI_2, FRAC_PI_4, FRAC_PI_6, E, LN_2, LN_10, LOG2_E, LOG10_E,
    SQRT_2, FRAC_1_SQRT_2, F64_EPSILON, SinCos64, nan64, inf64, negInf64,
    isNan64, isInf64, isSignNegative64, abs64, copysign64, signum64, trunc64,
    floor64, ceil64, round64, fract64, mulAdd64, fmod64, divEuclid64, remEuclid64,
    powi64, powf64, sqrt64, cbrt64, hypot64, exp64, exp2_64, expM1_64,
    ln64, ln1p64, log2_64, log10_64, log64, sin64, cos64, sinCos64, tan64,
    asin64, acos64, atan64, atan2_64, sinh64, cosh64, tanh64, asinh64, acosh64, atanh64,
} from "./f64_ops.cp";

export {
    F32_PI, F32_TAU, F32_FRAC_PI_2, F32_FRAC_PI_4, F32_E, F32_LN_2, F32_LN_10,
    F32_EPSILON, SinCos32, nan32, isNan32, isInf32, floor32, ceil32, round32,
    trunc32, fract32, abs32, signum32, copysign32, mulAdd32, divEuclid32, remEuclid32,
    powi32, powf32, sqrt32, exp32, exp2_32, ln32, log32, log2_32, log10_32,
    cbrt32, hypot32, sin32, cos32, sinCos32, tan32, asin32, acos32, atan32,
    atan2_32, expM1_32, ln1p32, sinh32, cosh32, tanh32, asinh32, acosh32, atanh32,
} from "./f32_ops.cp";

import {
    SinCos64, abs64, copysign64, signum64, trunc64, floor64, ceil64, round64,
    fract64, mulAdd64, divEuclid64, remEuclid64, powi64, powf64, sqrt64, cbrt64,
    hypot64, exp64, exp2_64, expM1_64, ln64, ln1p64, log2_64, log10_64, log64,
    sin64, cos64, sinCos64, tan64, asin64, acos64, atan64, atan2_64,
    sinh64, cosh64, tanh64, asinh64, acosh64, atanh64,
} from "./f64_ops.cp";

import {
    SinCos32, floor32, ceil32, round32, trunc32, fract32, abs32, signum32,
    copysign32, mulAdd32, divEuclid32, remEuclid32, powi32, powf32, sqrt32,
    exp32, exp2_32, ln32, log32, log2_32, log10_32, cbrt32, hypot32, sin32,
    cos32, sinCos32, tan32, asin32, acos32, atan32, atan2_32, expM1_32, ln1p32,
    sinh32, cosh32, tanh32, asinh32, acosh32, atanh32,
} from "./f32_ops.cp";

pub trait CoreFloat {
    pub fn floor(): Self;
    pub fn ceil(): Self;
    pub fn round(): Self;
    pub fn trunc(): Self;
    pub fn fract(): Self;
    pub fn abs(): Self;
    pub fn signum(): Self;
    pub fn copysign(sign: Self): Self;
    pub fn mulAdd(a: Self, b: Self): Self;
    pub fn divEuclid(rhs: Self): Self;
    pub fn remEuclid(rhs: Self): Self;
    pub fn powi(n: i32): Self;
    pub fn powf(n: Self): Self;
    pub fn sqrt(): Self;
    pub fn exp(): Self;
    pub fn exp2(): Self;
    pub fn ln(): Self;
    pub fn log(base: Self): Self;
    pub fn log2(): Self;
    pub fn log10(): Self;
    pub fn cbrt(): Self;
    pub fn hypot(other: Self): Self;
    pub fn sin(): Self;
    pub fn cos(): Self;
    pub fn tan(): Self;
    pub fn asin(): Self;
    pub fn acos(): Self;
    pub fn atan(): Self;
    pub fn atan2(other: Self): Self;
    pub fn expM1(): Self;
    pub fn ln1p(): Self;
    pub fn sinh(): Self;
    pub fn cosh(): Self;
    pub fn tanh(): Self;
    pub fn asinh(): Self;
    pub fn acosh(): Self;
    pub fn atanh(): Self;
}

pub struct CoreF32 {
    pub value: f32;
    pub static fn init(v: f32): CoreF32 { return CoreF32 { value: v }; }
    pub fn sinCos(): SinCos32 { return sinCos32(_.value); }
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

pub struct CoreF64 {
    pub value: f64;
    pub static fn init(v: f64): CoreF64 { return CoreF64 { value: v }; }
    pub fn sinCos(): SinCos64 { return sinCos64(_.value); }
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

pub fn floor(x: f64): f64 { return floor64(x); }
pub fn ceil(x: f64): f64 { return ceil64(x); }
pub fn round(x: f64): f64 { return round64(x); }
pub fn trunc(x: f64): f64 { return trunc64(x); }
pub fn fract(x: f64): f64 { return fract64(x); }
pub fn abs(x: f64): f64 { return abs64(x); }
pub fn signum(x: f64): f64 { return signum64(x); }
pub fn copysign(x: f64, sign: f64): f64 { return copysign64(x, sign); }
pub fn mulAdd(x: f64, a: f64, b: f64): f64 { return mulAdd64(x, a, b); }
pub fn divEuclid(x: f64, rhs: f64): f64 { return divEuclid64(x, rhs); }
pub fn remEuclid(x: f64, rhs: f64): f64 { return remEuclid64(x, rhs); }
pub fn powi(x: f64, n: i32): f64 { return powi64(x, n); }
pub fn powf(x: f64, n: f64): f64 { return powf64(x, n); }
pub fn sqrt(x: f64): f64 { return sqrt64(x); }
pub fn exp(x: f64): f64 { return exp64(x); }
pub fn exp2(x: f64): f64 { return exp2_64(x); }
pub fn ln(x: f64): f64 { return ln64(x); }
pub fn log(x: f64, base: f64): f64 { return log64(x, base); }
pub fn log2(x: f64): f64 { return log2_64(x); }
pub fn log10(x: f64): f64 { return log10_64(x); }
pub fn cbrt(x: f64): f64 { return cbrt64(x); }
pub fn hypot(x: f64, other: f64): f64 { return hypot64(x, other); }
pub fn sin(x: f64): f64 { return sin64(x); }
pub fn cos(x: f64): f64 { return cos64(x); }
pub fn sinCos(x: f64): SinCos64 { return sinCos64(x); }
pub fn tan(x: f64): f64 { return tan64(x); }
pub fn asin(x: f64): f64 { return asin64(x); }
pub fn acos(x: f64): f64 { return acos64(x); }
pub fn atan(x: f64): f64 { return atan64(x); }
pub fn atan2(y: f64, x: f64): f64 { return atan2_64(y, x); }
pub fn expM1(x: f64): f64 { return expM1_64(x); }
pub fn ln1p(x: f64): f64 { return ln1p64(x); }
pub fn sinh(x: f64): f64 { return sinh64(x); }
pub fn cosh(x: f64): f64 { return cosh64(x); }
pub fn tanh(x: f64): f64 { return tanh64(x); }
pub fn asinh(x: f64): f64 { return asinh64(x); }
pub fn acosh(x: f64): f64 { return acosh64(x); }
pub fn atanh(x: f64): f64 { return atanh64(x); }

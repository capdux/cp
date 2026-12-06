// Type definitions for CP

import { SinCos64, abs64, copysign64, signum64, trunc64, floor64, ceil64, round64, fract64, mulAdd64, divEuclid64, remEuclid64, powi64, powf64, sqrt64, cbrt64, hypot64, exp64, exp2_64, expM1_64, ln64, ln1p64, log2_64, log10_64, log64, sin64, cos64, sinCos64, tan64, asin64, acos64, atan64, atan2_64, sinh64, cosh64, tanh64, asinh64, acosh64, atanh64 } from "./f64_ops.cp";
import { SinCos32, floor32, ceil32, round32, trunc32, fract32, abs32, signum32, copysign32, mulAdd32, divEuclid32, remEuclid32, powi32, powf32, sqrt32, exp32, exp2_32, ln32, log32, log2_32, log10_32, cbrt32, hypot32, sin32, cos32, sinCos32, tan32, asin32, acos32, atan32, atan2_32, expM1_32, ln1p32, sinh32, cosh32, tanh32, asinh32, acosh32, atanh32 } from "./f32_ops.cp";
export trait CoreFloat {
    fn floor(): Self;
    fn ceil(): Self;
    fn round(): Self;
    fn trunc(): Self;
    fn fract(): Self;
    fn abs(): Self;
    fn signum(): Self;
    fn copysign(sign: Self): Self;
    fn mulAdd(a: Self, b: Self): Self;
    fn divEuclid(rhs: Self): Self;
    fn remEuclid(rhs: Self): Self;
    fn powi(n: i32): Self;
    fn powf(n: Self): Self;
    fn sqrt(): Self;
    fn exp(): Self;
    fn exp2(): Self;
    fn ln(): Self;
    fn log(base: Self): Self;
    fn log2(): Self;
    fn log10(): Self;
    fn cbrt(): Self;
    fn hypot(other: Self): Self;
    fn sin(): Self;
    fn cos(): Self;
    fn tan(): Self;
    fn asin(): Self;
    fn acos(): Self;
    fn atan(): Self;
    fn atan2(other: Self): Self;
    fn expM1(): Self;
    fn ln1p(): Self;
    fn sinh(): Self;
    fn cosh(): Self;
    fn tanh(): Self;
    fn asinh(): Self;
    fn acosh(): Self;
    fn atanh(): Self;
}

export class CoreF32 {
    value: f32,
    fn init(v: f32): CoreF32;
    fn sinCos(): SinCos32;
}

export class CoreF64 {
    value: f64,
    fn init(v: f64): CoreF64;
    fn sinCos(): SinCos64;
}

export fn floor(x: f64): f64;
export fn ceil(x: f64): f64;
export fn round(x: f64): f64;
export fn trunc(x: f64): f64;
export fn fract(x: f64): f64;
export fn abs(x: f64): f64;
export fn signum(x: f64): f64;
export fn copysign(x: f64, sign: f64): f64;
export fn mulAdd(x: f64, a: f64, b: f64): f64;
export fn divEuclid(x: f64, rhs: f64): f64;
export fn remEuclid(x: f64, rhs: f64): f64;
export fn powi(x: f64, n: i32): f64;
export fn powf(x: f64, n: f64): f64;
export fn sqrt(x: f64): f64;
export fn exp(x: f64): f64;
export fn exp2(x: f64): f64;
export fn ln(x: f64): f64;
export fn log(x: f64, base: f64): f64;
export fn log2(x: f64): f64;
export fn log10(x: f64): f64;
export fn cbrt(x: f64): f64;
export fn hypot(x: f64, other: f64): f64;
export fn sin(x: f64): f64;
export fn cos(x: f64): f64;
export fn sinCos(x: f64): SinCos64;
export fn tan(x: f64): f64;
export fn asin(x: f64): f64;
export fn acos(x: f64): f64;
export fn atan(x: f64): f64;
export fn atan2(y: f64, x: f64): f64;
export fn expM1(x: f64): f64;
export fn ln1p(x: f64): f64;
export fn sinh(x: f64): f64;
export fn cosh(x: f64): f64;
export fn tanh(x: f64): f64;
export fn asinh(x: f64): f64;
export fn acosh(x: f64): f64;
export fn atanh(x: f64): f64;

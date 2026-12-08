// packages/simba/src/scalar/fixed_impl.cp — Fixed-point numeric types implementing RealField/ComplexField.
// Ported from Rust `simba` 0.10.2 (`src/scalar/fixed_impl.rs`).

const std = @import("std");
import {
    PI_F64,
    TWO_PI_F64,
    FRAC_PI_2_F64,
    FRAC_PI_3_F64,
    FRAC_PI_4_F64,
    FRAC_PI_6_F64,
    FRAC_PI_8_F64,
    FRAC_1_PI_F64,
    FRAC_2_PI_F64,
    FRAC_2_SQRT_PI_F64,
    E_F64,
    LOG2_E_F64,
    LOG10_E_F64,
    LN_2_F64,
    LN_10_F64,
    realSqrtF64,
    realCbrtF64,
    realExpF64,
    realExp2F64,
    realExpM1F64,
    realLnF64,
    realLn1pF64,
    realLog2F64,
    realLog10F64,
    realSinF64,
    realCosF64,
    realTanF64,
    realAsinF64,
    realAcosF64,
    realAtanF64,
    realAtan2F64,
    realSinhF64,
    realCoshF64,
    realTanhF64,
    realHypotF64,
    realPowfF64,
} from "./real.cp";

// ============================================================================
// I16F16 — Signed 32-bit Fixed-Point (16 integer bits, 16 fractional bits)
// ============================================================================

pub struct I16F16 {
    pub bits: i32,

    pub static fn fromBits(bits: i32): I16F16 { return I16F16 { bits: bits }; }
    pub static fn zero(): I16F16 { return I16F16 { bits: 0 }; }
    pub static fn one(): I16F16 { return I16F16 { bits: 65536 }; }
    pub static fn delta(): I16F16 { return I16F16 { bits: 1 }; }
    pub static fn minValue(): I16F16 { return I16F16 { bits: -2147483648 }; }
    pub static fn maxValue(): I16F16 { return I16F16 { bits: 2147483647 }; }

    pub static fn fromInt(v: i16): I16F16 {
        return I16F16 { bits: (v as i32) << 16 };
    }

    pub static fn fromF32(v: f32): I16F16 {
        return I16F16 { bits: @round(v * 65536.0) as i32 };
    }

    pub static fn fromF64(v: f64): I16F16 {
        return I16F16 { bits: @round(v * 65536.0) as i32 };
    }

    pub static fn pi(): I16F16 { return I16F16.fromF64(PI_F64); }
    pub static fn twoPi(): I16F16 { return I16F16.fromF64(TWO_PI_F64); }
    pub static fn fracPi2(): I16F16 { return I16F16.fromF64(FRAC_PI_2_F64); }
    pub static fn fracPi3(): I16F16 { return I16F16.fromF64(FRAC_PI_3_F64); }
    pub static fn fracPi4(): I16F16 { return I16F16.fromF64(FRAC_PI_4_F64); }
    pub static fn fracPi6(): I16F16 { return I16F16.fromF64(FRAC_PI_6_F64); }
    pub static fn fracPi8(): I16F16 { return I16F16.fromF64(FRAC_PI_8_F64); }
    pub static fn frac1Pi(): I16F16 { return I16F16.fromF64(FRAC_1_PI_F64); }
    pub static fn frac2Pi(): I16F16 { return I16F16.fromF64(FRAC_2_PI_F64); }
    pub static fn frac2SqrtPi(): I16F16 { return I16F16.fromF64(FRAC_2_SQRT_PI_F64); }
    pub static fn e(): I16F16 { return I16F16.fromF64(E_F64); }
    pub static fn log2E(): I16F16 { return I16F16.fromF64(LOG2_E_F64); }
    pub static fn log10E(): I16F16 { return I16F16.fromF64(LOG10_E_F64); }
    pub static fn ln2(): I16F16 { return I16F16.fromF64(LN_2_F64); }
    pub static fn ln10(): I16F16 { return I16F16.fromF64(LN_10_F64); }

    pub fn toBits(): i32 { return _.bits; }
    pub fn toInt(): i16 { return (@divTrunc(_.bits, 65536)) as i16; }
    pub fn toF32(): f32 { return (_.bits as f32) / 65536.0; }
    pub fn toF64(): f64 { return (_.bits as f64) / 65536.0; }

    pub fn add(other: I16F16): I16F16 { return I16F16 { bits: _.bits +% other.bits }; }
    pub fn sub(other: I16F16): I16F16 { return I16F16 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: I16F16): I16F16 { return I16F16 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: I16F16): I16F16 { return I16F16 { bits: _.bits -| other.bits }; }

    pub fn mul(other: I16F16): I16F16 {
        const prod: i64 = (_.bits as i64) * (other.bits as i64);
        return I16F16 { bits: (prod >> 16) as i32 };
    }

    pub fn div(other: I16F16): I16F16 {
        const num: i64 = (_.bits as i64) << 16;
        return I16F16 { bits: @divTrunc(num, other.bits as i64) as i32 };
    }

    pub fn rem(other: I16F16): I16F16 {
        return I16F16 { bits: @rem(_.bits, other.bits) };
    }

    pub fn neg(): I16F16 { return I16F16 { bits: -_.bits }; }

    pub fn abs(): I16F16 {
        if (_.bits < 0) {
            return I16F16 { bits: -_.bits };
        }
        return _;
    }

    pub fn signum(): I16F16 {
        if (_.bits < 0) {
            return I16F16 { bits: -65536 };
        }
        return I16F16 { bits: 65536 };
    }

    pub fn isSignPositive(): bool { return _.bits >= 0; }
    pub fn isSignNegative(): bool { return _.bits < 0; }

    pub fn copysign(sign: I16F16): I16F16 {
        const a: I16F16 = _.abs();
        if (sign.bits < 0) {
            return a.neg();
        }
        return a;
    }

    pub fn floor(): I16F16 {
        return I16F16 { bits: _.bits & (~@as(i32, 0xFFFF)) };
    }

    pub fn ceil(): I16F16 {
        const frac: i32 = _.bits & 0xFFFF;
        if (frac == 0) {
            return _;
        }
        return I16F16 { bits: (_.bits & (~@as(i32, 0xFFFF))) + 65536 };
    }

    pub fn round(): I16F16 {
        if (_.bits >= 0) {
            return I16F16 { bits: (_.bits + 32768) & (~@as(i32, 0xFFFF)) };
        }
        const negAbs: i32 = (-_.bits + 32768) & (~@as(i32, 0xFFFF));
        return I16F16 { bits: -negAbs };
    }

    pub fn trunc(): I16F16 {
        if (_.bits >= 0) {
            return _.floor();
        }
        return _.ceil();
    }

    pub fn fract(): I16F16 {
        return _.sub(_.trunc());
    }

    pub fn min(other: I16F16): I16F16 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: I16F16): I16F16 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: I16F16, hi: I16F16): I16F16 { return _.max(lo).min(hi); }
    pub fn mulAdd(a: I16F16, b: I16F16): I16F16 { return _.mul(a).add(b); }
    pub fn recip(): I16F16 { return I16F16.one().div(_); }
    pub fn lerp(other: I16F16, t: I16F16): I16F16 { return _.add(other.sub(_).mul(t)); }

    pub fn sqrt(): I16F16 {
        if (_.bits <= 0) {
            return I16F16.zero();
        }
        // Integer Newton-Raphson on (bits << 16)
        const n: u64 = (_.bits as u64) << 16;
        let x: u64 = n;
        let y: u64 = (x + 1) >> 1;
        while (y < x) {
            x = y;
            y = (x + n / x) >> 1;
        }
        return I16F16 { bits: x as i32 };
    }

    pub fn trySqrt(): I16F16? {
        if (_.bits < 0) {
            return null;
        }
        return _.sqrt();
    }

    pub fn cbrt(): I16F16 { return I16F16.fromF64(realCbrtF64(_.toF64())); }
    pub fn exp(): I16F16 { return I16F16.fromF64(realExpF64(_.toF64())); }
    pub fn exp2(): I16F16 { return I16F16.fromF64(realExp2F64(_.toF64())); }
    pub fn expM1(): I16F16 { return I16F16.fromF64(realExpM1F64(_.toF64())); }
    pub fn ln(): I16F16 { return I16F16.fromF64(realLnF64(_.toF64())); }
    pub fn ln1p(): I16F16 { return I16F16.fromF64(realLn1pF64(_.toF64())); }
    pub fn log2(): I16F16 { return I16F16.fromF64(realLog2F64(_.toF64())); }
    pub fn log10(): I16F16 { return I16F16.fromF64(realLog10F64(_.toF64())); }
    pub fn sin(): I16F16 { return I16F16.fromF64(realSinF64(_.toF64())); }
    pub fn cos(): I16F16 { return I16F16.fromF64(realCosF64(_.toF64())); }
    pub fn tan(): I16F16 { return I16F16.fromF64(realTanF64(_.toF64())); }
    pub fn asin(): I16F16 { return I16F16.fromF64(realAsinF64(_.toF64())); }
    pub fn acos(): I16F16 { return I16F16.fromF64(realAcosF64(_.toF64())); }
    pub fn atan(): I16F16 { return I16F16.fromF64(realAtanF64(_.toF64())); }
    pub fn atan2(other: I16F16): I16F16 { return I16F16.fromF64(realAtan2F64(_.toF64(), other.toF64())); }
    pub fn sinh(): I16F16 { return I16F16.fromF64(realSinhF64(_.toF64())); }
    pub fn cosh(): I16F16 { return I16F16.fromF64(realCoshF64(_.toF64())); }
    pub fn tanh(): I16F16 { return I16F16.fromF64(realTanhF64(_.toF64())); }
    pub fn hypot(other: I16F16): I16F16 { return I16F16.fromF64(realHypotF64(_.toF64(), other.toF64())); }
    pub fn powf(n: I16F16): I16F16 { return I16F16.fromF64(realPowfF64(_.toF64(), n.toF64())); }

    pub fn powi(n: i32): I16F16 {
        if (n == 0) {
            return I16F16.one();
        }
        let pExp: i64 = n as i64;
        let base: I16F16 = _;
        if (pExp < 0) {
            base = base.recip();
            pExp = -pExp;
        }
        let acc: I16F16 = I16F16.one();
        let cur: I16F16 = base;
        let uExp: u64 = pExp as u64;
        while (uExp > 0) {
            if ((uExp & 1) != 0) {
                acc = acc.mul(cur);
            }
            cur = cur.mul(cur);
            uExp = uExp >> 1;
        }
        return acc;
    }

    pub fn eq(other: I16F16): bool { return _.bits == other.bits; }
    pub fn lt(other: I16F16): bool { return _.bits < other.bits; }
    pub fn le(other: I16F16): bool { return _.bits <= other.bits; }
    pub fn gt(other: I16F16): bool { return _.bits > other.bits; }
    pub fn ge(other: I16F16): bool { return _.bits >= other.bits; }
    pub fn approxEq(other: I16F16, epsBits: i32): bool {
        const d: i64 = (_.bits as i64) - (other.bits as i64);
        const ad: i64 = if (d < 0) -d else d;
        return ad <= (epsBits as i64);
    }

    pub fn toI32F32(): I32F32 {
        return I32F32 { bits: (_.bits as i64) << 16 };
    }
}

// ============================================================================
// I32F32 — Signed 64-bit Fixed-Point (32 integer bits, 32 fractional bits)
// ============================================================================

pub struct I32F32 {
    pub bits: i64,

    pub static fn fromBits(bits: i64): I32F32 { return I32F32 { bits: bits }; }
    pub static fn zero(): I32F32 { return I32F32 { bits: 0 }; }
    pub static fn one(): I32F32 { return I32F32 { bits: 4294967296 }; }
    pub static fn delta(): I32F32 { return I32F32 { bits: 1 }; }
    pub static fn minValue(): I32F32 { return I32F32 { bits: std.math.minInt(i64) }; }
    pub static fn maxValue(): I32F32 { return I32F32 { bits: std.math.maxInt(i64) }; }

    pub static fn fromInt(v: i32): I32F32 {
        return I32F32 { bits: (v as i64) << 32 };
    }

    pub static fn fromF32(v: f32): I32F32 {
        return I32F32 { bits: @round((v as f64) * 4294967296.0) as i64 };
    }

    pub static fn fromF64(v: f64): I32F32 {
        return I32F32 { bits: @round(v * 4294967296.0) as i64 };
    }

    pub static fn pi(): I32F32 { return I32F32.fromF64(PI_F64); }
    pub static fn twoPi(): I32F32 { return I32F32.fromF64(TWO_PI_F64); }
    pub static fn fracPi2(): I32F32 { return I32F32.fromF64(FRAC_PI_2_F64); }
    pub static fn fracPi4(): I32F32 { return I32F32.fromF64(FRAC_PI_4_F64); }
    pub static fn e(): I32F32 { return I32F32.fromF64(E_F64); }
    pub static fn ln2(): I32F32 { return I32F32.fromF64(LN_2_F64); }
    pub static fn ln10(): I32F32 { return I32F32.fromF64(LN_10_F64); }

    pub fn toBits(): i64 { return _.bits; }
    pub fn toInt(): i32 { return (@divTrunc(_.bits, 4294967296)) as i32; }
    pub fn toF32(): f32 { return ((_.bits as f64) / 4294967296.0) as f32; }
    pub fn toF64(): f64 { return (_.bits as f64) / 4294967296.0; }

    pub fn add(other: I32F32): I32F32 { return I32F32 { bits: _.bits +% other.bits }; }
    pub fn sub(other: I32F32): I32F32 { return I32F32 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: I32F32): I32F32 { return I32F32 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: I32F32): I32F32 { return I32F32 { bits: _.bits -| other.bits }; }

    pub fn mul(other: I32F32): I32F32 {
        const prod: i128 = (_.bits as i128) * (other.bits as i128);
        return I32F32 { bits: (prod >> 32) as i64 };
    }

    pub fn div(other: I32F32): I32F32 {
        const num: i128 = (_.bits as i128) << 32;
        return I32F32 { bits: @divTrunc(num, other.bits as i128) as i64 };
    }

    pub fn rem(other: I32F32): I32F32 {
        return I32F32 { bits: @rem(_.bits, other.bits) };
    }

    pub fn neg(): I32F32 { return I32F32 { bits: -_.bits }; }
    pub fn abs(): I32F32 { return if (_.bits < 0) I32F32 { bits: -_.bits } else _; }
    pub fn signum(): I32F32 { return if (_.bits < 0) I32F32 { bits: -4294967296 } else I32F32 { bits: 4294967296 }; }
    pub fn isSignPositive(): bool { return _.bits >= 0; }
    pub fn isSignNegative(): bool { return _.bits < 0; }

    pub fn copysign(sign: I32F32): I32F32 {
        const a: I32F32 = _.abs();
        return if (sign.bits < 0) a.neg() else a;
    }

    pub fn floor(): I32F32 {
        return I32F32 { bits: _.bits & (~@as(i64, 0xFFFF_FFFF)) };
    }

    pub fn ceil(): I32F32 {
        const frac: i64 = _.bits & 0xFFFF_FFFF;
        if (frac == 0) {
            return _;
        }
        return I32F32 { bits: (_.bits & (~@as(i64, 0xFFFF_FFFF))) + 4294967296 };
    }

    pub fn round(): I32F32 {
        if (_.bits >= 0) {
            return I32F32 { bits: (_.bits + 2147483648) & (~@as(i64, 0xFFFF_FFFF)) };
        }
        const negAbs: i64 = (-_.bits + 2147483648) & (~@as(i64, 0xFFFF_FFFF));
        return I32F32 { bits: -negAbs };
    }

    pub fn trunc(): I32F32 {
        if (_.bits >= 0) {
            return _.floor();
        }
        return _.ceil();
    }

    pub fn fract(): I32F32 { return _.sub(_.trunc()); }
    pub fn min(other: I32F32): I32F32 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: I32F32): I32F32 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: I32F32, hi: I32F32): I32F32 { return _.max(lo).min(hi); }
    pub fn mulAdd(a: I32F32, b: I32F32): I32F32 { return _.mul(a).add(b); }
    pub fn recip(): I32F32 { return I32F32.one().div(_); }
    pub fn lerp(other: I32F32, t: I32F32): I32F32 { return _.add(other.sub(_).mul(t)); }

    pub fn sqrt(): I32F32 {
        if (_.bits <= 0) {
            return I32F32.zero();
        }
        return I32F32.fromF64(realSqrtF64(_.toF64()));
    }

    pub fn trySqrt(): I32F32? {
        if (_.bits < 0) {
            return null;
        }
        return _.sqrt();
    }

    pub fn cbrt(): I32F32 { return I32F32.fromF64(realCbrtF64(_.toF64())); }
    pub fn exp(): I32F32 { return I32F32.fromF64(realExpF64(_.toF64())); }
    pub fn exp2(): I32F32 { return I32F32.fromF64(realExp2F64(_.toF64())); }
    pub fn ln(): I32F32 { return I32F32.fromF64(realLnF64(_.toF64())); }
    pub fn log2(): I32F32 { return I32F32.fromF64(realLog2F64(_.toF64())); }
    pub fn log10(): I32F32 { return I32F32.fromF64(realLog10F64(_.toF64())); }
    pub fn sin(): I32F32 { return I32F32.fromF64(realSinF64(_.toF64())); }
    pub fn cos(): I32F32 { return I32F32.fromF64(realCosF64(_.toF64())); }
    pub fn tan(): I32F32 { return I32F32.fromF64(realTanF64(_.toF64())); }
    pub fn asin(): I32F32 { return I32F32.fromF64(realAsinF64(_.toF64())); }
    pub fn acos(): I32F32 { return I32F32.fromF64(realAcosF64(_.toF64())); }
    pub fn atan(): I32F32 { return I32F32.fromF64(realAtanF64(_.toF64())); }
    pub fn atan2(other: I32F32): I32F32 { return I32F32.fromF64(realAtan2F64(_.toF64(), other.toF64())); }
    pub fn sinh(): I32F32 { return I32F32.fromF64(realSinhF64(_.toF64())); }
    pub fn cosh(): I32F32 { return I32F32.fromF64(realCoshF64(_.toF64())); }
    pub fn tanh(): I32F32 { return I32F32.fromF64(realTanhF64(_.toF64())); }
    pub fn hypot(other: I32F32): I32F32 { return I32F32.fromF64(realHypotF64(_.toF64(), other.toF64())); }
    pub fn powf(n: I32F32): I32F32 { return I32F32.fromF64(realPowfF64(_.toF64(), n.toF64())); }

    pub fn powi(n: i32): I32F32 {
        if (n == 0) {
            return I32F32.one();
        }
        let pExp: i64 = n as i64;
        let base: I32F32 = _;
        if (pExp < 0) {
            base = base.recip();
            pExp = -pExp;
        }
        let acc: I32F32 = I32F32.one();
        let cur: I32F32 = base;
        let uExp: u64 = pExp as u64;
        while (uExp > 0) {
            if ((uExp & 1) != 0) {
                acc = acc.mul(cur);
            }
            cur = cur.mul(cur);
            uExp = uExp >> 1;
        }
        return acc;
    }

    pub fn eq(other: I32F32): bool { return _.bits == other.bits; }
    pub fn lt(other: I32F32): bool { return _.bits < other.bits; }
    pub fn le(other: I32F32): bool { return _.bits <= other.bits; }
    pub fn gt(other: I32F32): bool { return _.bits > other.bits; }
    pub fn ge(other: I32F32): bool { return _.bits >= other.bits; }

    pub fn toI16F16(): I16F16 {
        return I16F16 { bits: (_.bits >> 16) as i32 };
    }
}

// ============================================================================
// U16F16 — Unsigned 32-bit Fixed-Point (16 integer bits, 16 fractional bits)
// ============================================================================

pub struct U16F16 {
    pub bits: u32,

    pub static fn fromBits(bits: u32): U16F16 { return U16F16 { bits: bits }; }
    pub static fn zero(): U16F16 { return U16F16 { bits: 0 }; }
    pub static fn one(): U16F16 { return U16F16 { bits: 65536 }; }
    pub static fn delta(): U16F16 { return U16F16 { bits: 1 }; }
    pub static fn minValue(): U16F16 { return U16F16 { bits: 0 }; }
    pub static fn maxValue(): U16F16 { return U16F16 { bits: 0xFFFF_FFFF }; }

    pub static fn fromInt(v: u16): U16F16 { return U16F16 { bits: (v as u32) << 16 }; }
    pub static fn fromF32(v: f32): U16F16 { return U16F16 { bits: @round(v * 65536.0) as u32 }; }
    pub static fn fromF64(v: f64): U16F16 { return U16F16 { bits: @round(v * 65536.0) as u32 }; }

    pub fn toBits(): u32 { return _.bits; }
    pub fn toInt(): u16 { return (_.bits >> 16) as u16; }
    pub fn toF32(): f32 { return (_.bits as f32) / 65536.0; }
    pub fn toF64(): f64 { return (_.bits as f64) / 65536.0; }

    pub fn add(other: U16F16): U16F16 { return U16F16 { bits: _.bits +% other.bits }; }
    pub fn sub(other: U16F16): U16F16 { return U16F16 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: U16F16): U16F16 { return U16F16 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: U16F16): U16F16 { return U16F16 { bits: _.bits -| other.bits }; }

    pub fn mul(other: U16F16): U16F16 {
        const prod: u64 = (_.bits as u64) * (other.bits as u64);
        return U16F16 { bits: (prod >> 16) as u32 };
    }

    pub fn div(other: U16F16): U16F16 {
        const num: u64 = (_.bits as u64) << 16;
        return U16F16 { bits: (num / (other.bits as u64)) as u32 };
    }

    pub fn rem(other: U16F16): U16F16 { return U16F16 { bits: _.bits % other.bits }; }
    pub fn floor(): U16F16 { return U16F16 { bits: _.bits & 0xFFFF_0000 }; }
    pub fn ceil(): U16F16 {
        if ((_.bits & 0xFFFF) == 0) {
            return _;
        }
        return U16F16 { bits: (_.bits & 0xFFFF_0000) + 65536 };
    }
    pub fn round(): U16F16 { return U16F16 { bits: (_.bits + 32768) & 0xFFFF_0000 }; }
    pub fn trunc(): U16F16 { return _.floor(); }
    pub fn fract(): U16F16 { return U16F16 { bits: _.bits & 0xFFFF }; }
    pub fn min(other: U16F16): U16F16 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: U16F16): U16F16 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: U16F16, hi: U16F16): U16F16 { return _.max(lo).min(hi); }
    pub fn recip(): U16F16 { return U16F16.one().div(_); }

    pub fn sqrt(): U16F16 {
        if (_.bits == 0) {
            return U16F16.zero();
        }
        const n: u64 = (_.bits as u64) << 16;
        let x: u64 = n;
        let y: u64 = (x + 1) >> 1;
        while (y < x) {
            x = y;
            y = (x + n / x) >> 1;
        }
        return U16F16 { bits: x as u32 };
    }

    pub fn eq(other: U16F16): bool { return _.bits == other.bits; }
    pub fn lt(other: U16F16): bool { return _.bits < other.bits; }
    pub fn le(other: U16F16): bool { return _.bits <= other.bits; }
    pub fn gt(other: U16F16): bool { return _.bits > other.bits; }
    pub fn ge(other: U16F16): bool { return _.bits >= other.bits; }

    pub fn toU32F32(): U32F32 { return U32F32 { bits: (_.bits as u64) << 16 }; }
}

// ============================================================================
// U32F32 — Unsigned 64-bit Fixed-Point (32 integer bits, 32 fractional bits)
// ============================================================================

pub struct U32F32 {
    pub bits: u64,

    pub static fn fromBits(bits: u64): U32F32 { return U32F32 { bits: bits }; }
    pub static fn zero(): U32F32 { return U32F32 { bits: 0 }; }
    pub static fn one(): U32F32 { return U32F32 { bits: 4294967296 }; }
    pub static fn delta(): U32F32 { return U32F32 { bits: 1 }; }
    pub static fn minValue(): U32F32 { return U32F32 { bits: 0 }; }
    pub static fn maxValue(): U32F32 { return U32F32 { bits: std.math.maxInt(u64) }; }

    pub static fn fromInt(v: u32): U32F32 { return U32F32 { bits: (v as u64) << 32 }; }
    pub static fn fromF32(v: f32): U32F32 { return U32F32 { bits: @round((v as f64) * 4294967296.0) as u64 }; }
    pub static fn fromF64(v: f64): U32F32 { return U32F32 { bits: @round(v * 4294967296.0) as u64 }; }

    pub fn toBits(): u64 { return _.bits; }
    pub fn toInt(): u32 { return (_.bits >> 32) as u32; }
    pub fn toF32(): f32 { return ((_.bits as f64) / 4294967296.0) as f32; }
    pub fn toF64(): f64 { return (_.bits as f64) / 4294967296.0; }

    pub fn add(other: U32F32): U32F32 { return U32F32 { bits: _.bits +% other.bits }; }
    pub fn sub(other: U32F32): U32F32 { return U32F32 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: U32F32): U32F32 { return U32F32 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: U32F32): U32F32 { return U32F32 { bits: _.bits -| other.bits }; }

    pub fn mul(other: U32F32): U32F32 {
        const prod: u128 = (_.bits as u128) * (other.bits as u128);
        return U32F32 { bits: (prod >> 32) as u64 };
    }

    pub fn div(other: U32F32): U32F32 {
        const num: u128 = (_.bits as u128) << 32;
        return U32F32 { bits: (num / (other.bits as u128)) as u64 };
    }

    pub fn rem(other: U32F32): U32F32 { return U32F32 { bits: _.bits % other.bits }; }
    pub fn floor(): U32F32 { return U32F32 { bits: _.bits & 0xFFFF_FFFF_0000_0000 }; }
    pub fn ceil(): U32F32 {
        if ((_.bits & 0xFFFF_FFFF) == 0) {
            return _;
        }
        return U32F32 { bits: (_.bits & 0xFFFF_FFFF_0000_0000) + 4294967296 };
    }
    pub fn round(): U32F32 { return U32F32 { bits: (_.bits + 2147483648) & 0xFFFF_FFFF_0000_0000 }; }
    pub fn trunc(): U32F32 { return _.floor(); }
    pub fn fract(): U32F32 { return U32F32 { bits: _.bits & 0xFFFF_FFFF }; }
    pub fn min(other: U32F32): U32F32 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: U32F32): U32F32 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: U32F32, hi: U32F32): U32F32 { return _.max(lo).min(hi); }
    pub fn recip(): U32F32 { return U32F32.one().div(_); }
    pub fn sqrt(): U32F32 { return U32F32.fromF64(realSqrtF64(_.toF64())); }

    pub fn eq(other: U32F32): bool { return _.bits == other.bits; }
    pub fn lt(other: U32F32): bool { return _.bits < other.bits; }
    pub fn le(other: U32F32): bool { return _.bits <= other.bits; }
    pub fn gt(other: U32F32): bool { return _.bits > other.bits; }
    pub fn ge(other: U32F32): bool { return _.bits >= other.bits; }

    pub fn toU16F16(): U16F16 { return U16F16 { bits: (_.bits >> 16) as u32 }; }
}

// ============================================================================
// I8F8 — Signed 16-bit Fixed-Point (8 integer bits, 8 fractional bits)
// ============================================================================

pub struct I8F8 {
    pub bits: i16,

    pub static fn fromBits(bits: i16): I8F8 { return I8F8 { bits: bits }; }
    pub static fn zero(): I8F8 { return I8F8 { bits: 0 }; }
    pub static fn one(): I8F8 { return I8F8 { bits: 256 }; }
    pub static fn delta(): I8F8 { return I8F8 { bits: 1 }; }
    pub static fn minValue(): I8F8 { return I8F8 { bits: -32768 }; }
    pub static fn maxValue(): I8F8 { return I8F8 { bits: 32767 }; }

    pub static fn fromInt(v: i8): I8F8 { return I8F8 { bits: (v as i16) << 8 }; }
    pub static fn fromF32(v: f32): I8F8 { return I8F8 { bits: @round(v * 256.0) as i16 }; }
    pub static fn fromF64(v: f64): I8F8 { return I8F8 { bits: @round(v * 256.0) as i16 }; }

    pub fn toBits(): i16 { return _.bits; }
    pub fn toInt(): i8 { return @divTrunc(_.bits, 256) as i8; }
    pub fn toF32(): f32 { return (_.bits as f32) / 256.0; }
    pub fn toF64(): f64 { return (_.bits as f64) / 256.0; }

    pub fn add(other: I8F8): I8F8 { return I8F8 { bits: _.bits +% other.bits }; }
    pub fn sub(other: I8F8): I8F8 { return I8F8 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: I8F8): I8F8 { return I8F8 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: I8F8): I8F8 { return I8F8 { bits: _.bits -| other.bits }; }

    pub fn mul(other: I8F8): I8F8 {
        const prod: i32 = (_.bits as i32) * (other.bits as i32);
        return I8F8 { bits: (prod >> 8) as i16 };
    }

    pub fn div(other: I8F8): I8F8 {
        const num: i32 = (_.bits as i32) << 8;
        return I8F8 { bits: @divTrunc(num, other.bits as i32) as i16 };
    }

    pub fn neg(): I8F8 { return I8F8 { bits: -_.bits }; }
    pub fn abs(): I8F8 { return if (_.bits < 0) I8F8 { bits: -_.bits } else _; }
    pub fn signum(): I8F8 { return if (_.bits < 0) I8F8 { bits: -256 } else I8F8 { bits: 256 }; }
    pub fn floor(): I8F8 { return I8F8 { bits: _.bits & (~@as(i16, 0xFF)) }; }
    pub fn ceil(): I8F8 {
        if ((_.bits & 0xFF) == 0) {
            return _;
        }
        return I8F8 { bits: (_.bits & (~@as(i16, 0xFF))) + 256 };
    }
    pub fn trunc(): I8F8 { return if (_.bits >= 0) _.floor() else _.ceil(); }
    pub fn fract(): I8F8 { return _.sub(_.trunc()); }
    pub fn min(other: I8F8): I8F8 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: I8F8): I8F8 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: I8F8, hi: I8F8): I8F8 { return _.max(lo).min(hi); }
    pub fn sqrt(): I8F8 { return I8F8.fromF64(realSqrtF64(_.toF64())); }
    pub fn eq(other: I8F8): bool { return _.bits == other.bits; }
    pub fn lt(other: I8F8): bool { return _.bits < other.bits; }
    pub fn gt(other: I8F8): bool { return _.bits > other.bits; }

    pub fn toI16F16(): I16F16 { return I16F16 { bits: (_.bits as i32) << 8 }; }
}

// ============================================================================
// U8F8 — Unsigned 16-bit Fixed-Point (8 integer bits, 8 fractional bits)
// ============================================================================

pub struct U8F8 {
    pub bits: u16,

    pub static fn fromBits(bits: u16): U8F8 { return U8F8 { bits: bits }; }
    pub static fn zero(): U8F8 { return U8F8 { bits: 0 }; }
    pub static fn one(): U8F8 { return U8F8 { bits: 256 }; }
    pub static fn delta(): U8F8 { return U8F8 { bits: 1 }; }
    pub static fn minValue(): U8F8 { return U8F8 { bits: 0 }; }
    pub static fn maxValue(): U8F8 { return U8F8 { bits: 65535 }; }

    pub static fn fromInt(v: u8): U8F8 { return U8F8 { bits: (v as u16) << 8 }; }
    pub static fn fromF32(v: f32): U8F8 { return U8F8 { bits: @round(v * 256.0) as u16 }; }
    pub static fn fromF64(v: f64): U8F8 { return U8F8 { bits: @round(v * 256.0) as u16 }; }

    pub fn toBits(): u16 { return _.bits; }
    pub fn toInt(): u8 { return (_.bits >> 8) as u8; }
    pub fn toF32(): f32 { return (_.bits as f32) / 256.0; }
    pub fn toF64(): f64 { return (_.bits as f64) / 256.0; }

    pub fn add(other: U8F8): U8F8 { return U8F8 { bits: _.bits +% other.bits }; }
    pub fn sub(other: U8F8): U8F8 { return U8F8 { bits: _.bits -% other.bits }; }
    pub fn saturatingAdd(other: U8F8): U8F8 { return U8F8 { bits: _.bits +| other.bits }; }
    pub fn saturatingSub(other: U8F8): U8F8 { return U8F8 { bits: _.bits -| other.bits }; }

    pub fn mul(other: U8F8): U8F8 {
        const prod: u32 = (_.bits as u32) * (other.bits as u32);
        return U8F8 { bits: (prod >> 8) as u16 };
    }

    pub fn div(other: U8F8): U8F8 {
        const num: u32 = (_.bits as u32) << 8;
        return U8F8 { bits: (num / (other.bits as u32)) as u16 };
    }

    pub fn floor(): U8F8 { return U8F8 { bits: _.bits & 0xFF00 }; }
    pub fn ceil(): U8F8 {
        if ((_.bits & 0xFF) == 0) {
            return _;
        }
        return U8F8 { bits: (_.bits & 0xFF00) + 256 };
    }
    pub fn trunc(): U8F8 { return _.floor(); }
    pub fn fract(): U8F8 { return U8F8 { bits: _.bits & 0xFF }; }
    pub fn min(other: U8F8): U8F8 { return if (_.bits < other.bits) _ else other; }
    pub fn max(other: U8F8): U8F8 { return if (_.bits > other.bits) _ else other; }
    pub fn clamp(lo: U8F8, hi: U8F8): U8F8 { return _.max(lo).min(hi); }
    pub fn sqrt(): U8F8 { return U8F8.fromF64(realSqrtF64(_.toF64())); }
    pub fn eq(other: U8F8): bool { return _.bits == other.bits; }
    pub fn lt(other: U8F8): bool { return _.bits < other.bits; }
    pub fn gt(other: U8F8): bool { return _.bits > other.bits; }

    pub fn toU16F16(): U16F16 { return U16F16 { bits: (_.bits as u32) << 8 }; }
}

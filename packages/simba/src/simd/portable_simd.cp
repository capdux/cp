// packages/simba/src/simd/portable_simd.cp — PortableF32x2/x4/x8/x16, PortableF64x2/x4/x8, PortableBool masks.
// Ported from Rust `simba` 0.10.2 (`src/simd/portable_simd_impl.rs`).

import {
    PI_F32,
    TWO_PI_F32,
    FRAC_PI_2_F32,
    FRAC_PI_4_F32,
    E_F32,
    LN_2_F32,
    DEFAULT_EPSILON_F32,
    PI_F64,
    TWO_PI_F64,
    FRAC_PI_2_F64,
    FRAC_PI_4_F64,
    E_F64,
    LN_2_F64,
    DEFAULT_EPSILON_F64,
    realFloorF32,
    realCeilF32,
    realRoundF32,
    realTruncF32,
    realFractF32,
    realAbsF32,
    realSignumF32,
    realCopysignF32,
    realMulAddF32,
    realRecipF32,
    realPowiF32,
    realPowfF32,
    realSqrtF32,
    realCbrtF32,
    realExpF32,
    realExp2F32,
    realExpM1F32,
    realLnF32,
    realLn1pF32,
    realLog2F32,
    realLog10F32,
    realSinF32,
    realCosF32,
    realTanF32,
    realAsinF32,
    realAcosF32,
    realAtanF32,
    realAtan2F32,
    realSinhF32,
    realCoshF32,
    realTanhF32,
    realHypotF32,
    realMinF32,
    realMaxF32,
    realClampF32,
    realFloorF64,
    realCeilF64,
    realRoundF64,
    realTruncF64,
    realFractF64,
    realAbsF64,
    realSignumF64,
    realCopysignF64,
    realMulAddF64,
    realRecipF64,
    realPowiF64,
    realPowfF64,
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
    realMinF64,
    realMaxF64,
    realClampF64,
} from "../scalar/real.cp";
import { SimdBool2, SimdBool4, SimdBool8, SimdBool16 } from "./simd_bool.cp";

// ============================================================================
// PortableBool Mask Aliases
// ============================================================================

pub const PortableBoolx2 = SimdBool2;
pub const PortableBoolx4 = SimdBool4;
pub const PortableBoolx8 = SimdBool8;
pub const PortableBoolx16 = SimdBool16;

// ============================================================================
// PortableF32x2
// ============================================================================

pub struct PortableF32x2 {
    pub lanes: [2]f32,

    pub static fn splat(v: f32): PortableF32x2 { return PortableF32x2 { lanes: [v, v] }; }
    pub static fn new(a: f32, b: f32): PortableF32x2 { return PortableF32x2 { lanes: [a, b] }; }
    pub static fn fromArray(arr: [2]f32): PortableF32x2 { return PortableF32x2 { lanes: arr }; }
    pub static fn zero(): PortableF32x2 { return PortableF32x2.splat(0.0); }
    pub static fn one(): PortableF32x2 { return PortableF32x2.splat(1.0); }
    pub static fn simdPi(): PortableF32x2 { return PortableF32x2.splat(PI_F32); }

    pub fn toArray(): [2]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool2, other: PortableF32x2): PortableF32x2 {
        return PortableF32x2 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }
    pub fn swizzle(idx0: usize, idx1: usize): PortableF32x2 {
        return PortableF32x2 { lanes: [_.lanes[idx0], _.lanes[idx1]] };
    }
    pub fn reverse(): PortableF32x2 { return PortableF32x2 { lanes: [_.lanes[1], _.lanes[0]] }; }

    pub fn add(other: PortableF32x2): PortableF32x2 { return PortableF32x2.new(_.lanes[0] + other.lanes[0], _.lanes[1] + other.lanes[1]); }
    pub fn sub(other: PortableF32x2): PortableF32x2 { return PortableF32x2.new(_.lanes[0] - other.lanes[0], _.lanes[1] - other.lanes[1]); }
    pub fn mul(other: PortableF32x2): PortableF32x2 { return PortableF32x2.new(_.lanes[0] * other.lanes[0], _.lanes[1] * other.lanes[1]); }
    pub fn div(other: PortableF32x2): PortableF32x2 { return PortableF32x2.new(_.lanes[0] / other.lanes[0], _.lanes[1] / other.lanes[1]); }
    pub fn neg(): PortableF32x2 { return PortableF32x2.new(-_.lanes[0], -_.lanes[1]); }
    pub fn reduceSum(): f32 { return _.lanes[0] + _.lanes[1]; }
    pub fn reduceProduct(): f32 { return _.lanes[0] * _.lanes[1]; }
    pub fn reduceMin(): f32 { return realMinF32(_.lanes[0], _.lanes[1]); }
    pub fn reduceMax(): f32 { return realMaxF32(_.lanes[0], _.lanes[1]); }
    pub fn dot(other: PortableF32x2): f32 { return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]; }
    pub fn simdGt(other: PortableF32x2): SimdBool2 { return SimdBool2.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1]); }
    pub fn simdLt(other: PortableF32x2): SimdBool2 { return SimdBool2.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1]); }
    pub fn simdEq(other: PortableF32x2): SimdBool2 { return SimdBool2.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1]); }
    pub fn simdAbs(): PortableF32x2 { return PortableF32x2.new(realAbsF32(_.lanes[0]), realAbsF32(_.lanes[1])); }
    pub fn simdSqrt(): PortableF32x2 { return PortableF32x2.new(realSqrtF32(_.lanes[0]), realSqrtF32(_.lanes[1])); }
    pub fn simdSin(): PortableF32x2 { return PortableF32x2.new(realSinF32(_.lanes[0]), realSinF32(_.lanes[1])); }
    pub fn simdCos(): PortableF32x2 { return PortableF32x2.new(realCosF32(_.lanes[0]), realCosF32(_.lanes[1])); }
    pub fn approxEq(other: PortableF32x2, eps: f32): bool {
        return @abs(_.lanes[0] - other.lanes[0]) <= eps && @abs(_.lanes[1] - other.lanes[1]) <= eps;
    }
}

// ============================================================================
// PortableF32x4
// ============================================================================

pub struct PortableF32x4 {
    pub lanes: [4]f32,

    pub static fn splat(v: f32): PortableF32x4 { return PortableF32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f32, b: f32, c: f32, d: f32): PortableF32x4 { return PortableF32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f32): PortableF32x4 { return PortableF32x4 { lanes: arr }; }
    pub static fn zero(): PortableF32x4 { return PortableF32x4.splat(0.0); }
    pub static fn one(): PortableF32x4 { return PortableF32x4.splat(1.0); }
    pub static fn simdPi(): PortableF32x4 { return PortableF32x4.splat(PI_F32); }
    pub static fn simdTwoPi(): PortableF32x4 { return PortableF32x4.splat(TWO_PI_F32); }
    pub static fn simdFracPi2(): PortableF32x4 { return PortableF32x4.splat(FRAC_PI_2_F32); }
    pub static fn simdFracPi4(): PortableF32x4 { return PortableF32x4.splat(FRAC_PI_4_F32); }
    pub static fn simdE(): PortableF32x4 { return PortableF32x4.splat(E_F32); }
    pub static fn simdLn2(): PortableF32x4 { return PortableF32x4.splat(LN_2_F32); }
    pub static fn simdDefaultEpsilon(): PortableF32x4 { return PortableF32x4.splat(DEFAULT_EPSILON_F32); }

    pub fn toArray(): [4]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool4, other: PortableF32x4): PortableF32x4 {
        return PortableF32x4 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }
    pub fn swizzle(idx0: usize, idx1: usize, idx2: usize, idx3: usize): PortableF32x4 {
        return PortableF32x4 { lanes: [_.lanes[idx0], _.lanes[idx1], _.lanes[idx2], _.lanes[idx3]] };
    }
    pub fn reverse(): PortableF32x4 {
        return PortableF32x4 { lanes: [_.lanes[3], _.lanes[2], _.lanes[1], _.lanes[0]] };
    }
    pub fn rotateLeft(amount: usize): PortableF32x4 {
        const s: usize = amount % 4;
        return PortableF32x4 {
            lanes: [_.lanes[s], _.lanes[(s + 1) % 4], _.lanes[(s + 2) % 4], _.lanes[(s + 3) % 4]],
        };
    }
    pub fn rotateRight(amount: usize): PortableF32x4 {
        const s: usize = (4 - (amount % 4)) % 4;
        return _.rotateLeft(s);
    }

    pub fn add(other: PortableF32x4): PortableF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return PortableF32x4 { lanes: va + vb };
    }
    pub fn sub(other: PortableF32x4): PortableF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return PortableF32x4 { lanes: va - vb };
    }
    pub fn mul(other: PortableF32x4): PortableF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return PortableF32x4 { lanes: va * vb };
    }
    pub fn div(other: PortableF32x4): PortableF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return PortableF32x4 { lanes: va / vb };
    }
    pub fn neg(): PortableF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return PortableF32x4 { lanes: -va };
    }
    pub fn mulAdd(a: PortableF32x4, b: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMulAddF32(_.lanes[i], a.lanes[i], b.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }

    pub fn simdGt(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdGe(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1], _.lanes[2] >= other.lanes[2], _.lanes[3] >= other.lanes[3]);
    }
    pub fn simdLe(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1], _.lanes[2] <= other.lanes[2], _.lanes[3] <= other.lanes[3]);
    }
    pub fn simdEq(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdNe(other: PortableF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1], _.lanes[2] != other.lanes[2], _.lanes[3] != other.lanes[3]);
    }
    pub fn simdMin(other: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF32(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdMax(other: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF32(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdClamp(lo: PortableF32x4, hi: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF32(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn reduceSum(): f32 { return _.lanes[0] + _.lanes[1] + _.lanes[2] + _.lanes[3]; }
    pub fn reduceProduct(): f32 { return _.lanes[0] * _.lanes[1] * _.lanes[2] * _.lanes[3]; }
    pub fn reduceMin(): f32 { return realMinF32(realMinF32(_.lanes[0], _.lanes[1]), realMinF32(_.lanes[2], _.lanes[3])); }
    pub fn reduceMax(): f32 { return realMaxF32(realMaxF32(_.lanes[0], _.lanes[1]), realMaxF32(_.lanes[2], _.lanes[3])); }
    pub fn dot(other: PortableF32x4): f32 { return _.mul(other).reduceSum(); }

    pub fn simdAbs(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAbsF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdSignum(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSignumF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdCopysign(sign: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF32(_.lanes[i], sign.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdFloor(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFloorF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdCeil(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCeilF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdRound(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRoundF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdTrunc(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTruncF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdFract(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFractF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdRecip(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRecipF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdSqrt(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdCbrt(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdExp(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdExp2(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdExpM1(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdLn(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdLn1p(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdLog2(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdLog10(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF32(_.lanes[i], n); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdPowf(n: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF32(_.lanes[i], n.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdSin(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdCos(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdTan(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdAsin(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdAcos(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdAtan(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdAtan2(other: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F32(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdSinh(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdCosh(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdTanh(): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF32(_.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn simdHypot(other: PortableF32x4): PortableF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF32(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF32x4 { lanes: out };
    }
    pub fn approxEq(other: PortableF32x4, eps: f32): bool {
        let i: usize = 0;
        while (i < 4) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

// ============================================================================
// PortableF32x8
// ============================================================================

pub struct PortableF32x8 {
    pub lanes: [8]f32,

    pub static fn splat(v: f32): PortableF32x8 { return PortableF32x8 { lanes: [v, v, v, v, v, v, v, v] }; }
    pub static fn fromArray(arr: [8]f32): PortableF32x8 { return PortableF32x8 { lanes: arr }; }
    pub static fn zero(): PortableF32x8 { return PortableF32x8.splat(0.0); }
    pub static fn one(): PortableF32x8 { return PortableF32x8.splat(1.0); }

    pub fn toArray(): [8]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool8, other: PortableF32x8): PortableF32x8 {
        return PortableF32x8 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }
    pub fn reverse(): PortableF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[7 - i]; i += 1; }
        return PortableF32x8 { lanes: out };
    }
    pub fn rotateLeft(amount: usize): PortableF32x8 {
        const s: usize = amount % 8;
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[(i + s) % 8]; i += 1; }
        return PortableF32x8 { lanes: out };
    }
    pub fn add(other: PortableF32x8): PortableF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return PortableF32x8 { lanes: va + vb };
    }
    pub fn sub(other: PortableF32x8): PortableF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return PortableF32x8 { lanes: va - vb };
    }
    pub fn mul(other: PortableF32x8): PortableF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return PortableF32x8 { lanes: va * vb };
    }
    pub fn div(other: PortableF32x8): PortableF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return PortableF32x8 { lanes: va / vb };
    }
    pub fn reduceSum(): f32 {
        const v: @Vector(8, f32) = _.lanes;
        return @reduce(.Add, v);
    }
    pub fn reduceMin(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMinF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn reduceMax(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMaxF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn dot(other: PortableF32x8): f32 { return _.mul(other).reduceSum(); }
    pub fn simdSqrt(): PortableF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return PortableF32x8 { lanes: out };
    }
    pub fn simdAbs(): PortableF32x8 {
        const v: @Vector(8, f32) = _.lanes;
        return PortableF32x8 { lanes: @abs(v) };
    }
    pub fn approxEq(other: PortableF32x8, eps: f32): bool {
        let i: usize = 0;
        while (i < 8) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

// ============================================================================
// PortableF32x16
// ============================================================================

pub struct PortableF32x16 {
    pub lanes: [16]f32,

    pub static fn splat(v: f32): PortableF32x16 {
        let arr: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { arr[i] = v; i += 1; }
        return PortableF32x16 { lanes: arr };
    }
    pub static fn fromArray(arr: [16]f32): PortableF32x16 { return PortableF32x16 { lanes: arr }; }
    pub static fn zero(): PortableF32x16 { return PortableF32x16.splat(0.0); }
    pub static fn one(): PortableF32x16 { return PortableF32x16.splat(1.0); }

    pub fn toArray(): [16]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool16, other: PortableF32x16): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return PortableF32x16 { lanes: out };
    }
    pub fn add(other: PortableF32x16): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = _.lanes[i] + other.lanes[i]; i += 1; }
        return PortableF32x16 { lanes: out };
    }
    pub fn sub(other: PortableF32x16): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = _.lanes[i] - other.lanes[i]; i += 1; }
        return PortableF32x16 { lanes: out };
    }
    pub fn mul(other: PortableF32x16): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = _.lanes[i] * other.lanes[i]; i += 1; }
        return PortableF32x16 { lanes: out };
    }
    pub fn div(other: PortableF32x16): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = _.lanes[i] / other.lanes[i]; i += 1; }
        return PortableF32x16 { lanes: out };
    }
    pub fn reduceSum(): f32 {
        let s: f32 = 0.0;
        let i: usize = 0;
        while (i < 16) { s += _.lanes[i]; i += 1; }
        return s;
    }
    pub fn reduceMin(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 16) { m = realMinF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn reduceMax(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 16) { m = realMaxF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn dot(other: PortableF32x16): f32 { return _.mul(other).reduceSum(); }
    pub fn simdSqrt(): PortableF32x16 {
        let out: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return PortableF32x16 { lanes: out };
    }
}

// ============================================================================
// PortableF64x2
// ============================================================================

pub struct PortableF64x2 {
    pub lanes: [2]f64,

    pub static fn splat(v: f64): PortableF64x2 { return PortableF64x2 { lanes: [v, v] }; }
    pub static fn new(a: f64, b: f64): PortableF64x2 { return PortableF64x2 { lanes: [a, b] }; }
    pub static fn fromArray(arr: [2]f64): PortableF64x2 { return PortableF64x2 { lanes: arr }; }
    pub static fn zero(): PortableF64x2 { return PortableF64x2.splat(0.0); }
    pub static fn one(): PortableF64x2 { return PortableF64x2.splat(1.0); }
    pub static fn simdPi(): PortableF64x2 { return PortableF64x2.splat(PI_F64); }

    pub fn toArray(): [2]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool2, other: PortableF64x2): PortableF64x2 {
        return PortableF64x2 { lanes: cond.ifElseF64(_.lanes, other.lanes) };
    }
    pub fn reverse(): PortableF64x2 { return PortableF64x2.new(_.lanes[1], _.lanes[0]); }
    pub fn add(other: PortableF64x2): PortableF64x2 { return PortableF64x2.new(_.lanes[0] + other.lanes[0], _.lanes[1] + other.lanes[1]); }
    pub fn sub(other: PortableF64x2): PortableF64x2 { return PortableF64x2.new(_.lanes[0] - other.lanes[0], _.lanes[1] - other.lanes[1]); }
    pub fn mul(other: PortableF64x2): PortableF64x2 { return PortableF64x2.new(_.lanes[0] * other.lanes[0], _.lanes[1] * other.lanes[1]); }
    pub fn div(other: PortableF64x2): PortableF64x2 { return PortableF64x2.new(_.lanes[0] / other.lanes[0], _.lanes[1] / other.lanes[1]); }
    pub fn neg(): PortableF64x2 { return PortableF64x2.new(-_.lanes[0], -_.lanes[1]); }
    pub fn reduceSum(): f64 { return _.lanes[0] + _.lanes[1]; }
    pub fn reduceMin(): f64 { return realMinF64(_.lanes[0], _.lanes[1]); }
    pub fn reduceMax(): f64 { return realMaxF64(_.lanes[0], _.lanes[1]); }
    pub fn dot(other: PortableF64x2): f64 { return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]; }
    pub fn simdAbs(): PortableF64x2 { return PortableF64x2.new(realAbsF64(_.lanes[0]), realAbsF64(_.lanes[1])); }
    pub fn simdSqrt(): PortableF64x2 { return PortableF64x2.new(realSqrtF64(_.lanes[0]), realSqrtF64(_.lanes[1])); }
    pub fn simdSin(): PortableF64x2 { return PortableF64x2.new(realSinF64(_.lanes[0]), realSinF64(_.lanes[1])); }
    pub fn simdCos(): PortableF64x2 { return PortableF64x2.new(realCosF64(_.lanes[0]), realCosF64(_.lanes[1])); }
    pub fn approxEq(other: PortableF64x2, eps: f64): bool {
        return @abs(_.lanes[0] - other.lanes[0]) <= eps && @abs(_.lanes[1] - other.lanes[1]) <= eps;
    }
}

// ============================================================================
// PortableF64x4
// ============================================================================

pub struct PortableF64x4 {
    pub lanes: [4]f64,

    pub static fn splat(v: f64): PortableF64x4 { return PortableF64x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f64, b: f64, c: f64, d: f64): PortableF64x4 { return PortableF64x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f64): PortableF64x4 { return PortableF64x4 { lanes: arr }; }
    pub static fn zero(): PortableF64x4 { return PortableF64x4.splat(0.0); }
    pub static fn one(): PortableF64x4 { return PortableF64x4.splat(1.0); }
    pub static fn simdPi(): PortableF64x4 { return PortableF64x4.splat(PI_F64); }
    pub static fn simdTwoPi(): PortableF64x4 { return PortableF64x4.splat(TWO_PI_F64); }
    pub static fn simdFracPi2(): PortableF64x4 { return PortableF64x4.splat(FRAC_PI_2_F64); }
    pub static fn simdFracPi4(): PortableF64x4 { return PortableF64x4.splat(FRAC_PI_4_F64); }
    pub static fn simdE(): PortableF64x4 { return PortableF64x4.splat(E_F64); }
    pub static fn simdLn2(): PortableF64x4 { return PortableF64x4.splat(LN_2_F64); }
    pub static fn simdDefaultEpsilon(): PortableF64x4 { return PortableF64x4.splat(DEFAULT_EPSILON_F64); }

    pub fn toArray(): [4]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool4, other: PortableF64x4): PortableF64x4 {
        return PortableF64x4 { lanes: cond.ifElseF64(_.lanes, other.lanes) };
    }
    pub fn swizzle(idx0: usize, idx1: usize, idx2: usize, idx3: usize): PortableF64x4 {
        return PortableF64x4 { lanes: [_.lanes[idx0], _.lanes[idx1], _.lanes[idx2], _.lanes[idx3]] };
    }
    pub fn reverse(): PortableF64x4 {
        return PortableF64x4 { lanes: [_.lanes[3], _.lanes[2], _.lanes[1], _.lanes[0]] };
    }
    pub fn rotateLeft(amount: usize): PortableF64x4 {
        const s: usize = amount % 4;
        return PortableF64x4 {
            lanes: [_.lanes[s], _.lanes[(s + 1) % 4], _.lanes[(s + 2) % 4], _.lanes[(s + 3) % 4]],
        };
    }

    pub fn add(other: PortableF64x4): PortableF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return PortableF64x4 { lanes: va + vb };
    }
    pub fn sub(other: PortableF64x4): PortableF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return PortableF64x4 { lanes: va - vb };
    }
    pub fn mul(other: PortableF64x4): PortableF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return PortableF64x4 { lanes: va * vb };
    }
    pub fn div(other: PortableF64x4): PortableF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return PortableF64x4 { lanes: va / vb };
    }
    pub fn neg(): PortableF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        return PortableF64x4 { lanes: -va };
    }
    pub fn mulAdd(a: PortableF64x4, b: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMulAddF64(_.lanes[i], a.lanes[i], b.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdGt(other: PortableF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: PortableF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdEq(other: PortableF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdMin(other: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF64(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdMax(other: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF64(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdClamp(lo: PortableF64x4, hi: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF64(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn reduceSum(): f64 { return _.lanes[0] + _.lanes[1] + _.lanes[2] + _.lanes[3]; }
    pub fn reduceProduct(): f64 { return _.lanes[0] * _.lanes[1] * _.lanes[2] * _.lanes[3]; }
    pub fn reduceMin(): f64 { return realMinF64(realMinF64(_.lanes[0], _.lanes[1]), realMinF64(_.lanes[2], _.lanes[3])); }
    pub fn reduceMax(): f64 { return realMaxF64(realMaxF64(_.lanes[0], _.lanes[1]), realMaxF64(_.lanes[2], _.lanes[3])); }
    pub fn dot(other: PortableF64x4): f64 { return _.mul(other).reduceSum(); }

    pub fn simdAbs(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAbsF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdSignum(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSignumF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdCopysign(sign: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF64(_.lanes[i], sign.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdFloor(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFloorF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdCeil(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCeilF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdRound(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRoundF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdTrunc(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTruncF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdFract(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFractF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdRecip(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRecipF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdSqrt(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdCbrt(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdExp(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdExp2(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdExpM1(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdLn(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdLn1p(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdLog2(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdLog10(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF64(_.lanes[i], n); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdPowf(n: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF64(_.lanes[i], n.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdSin(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdCos(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdTan(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdAsin(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdAcos(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdAtan(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdAtan2(other: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F64(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdSinh(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdCosh(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdTanh(): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF64(_.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn simdHypot(other: PortableF64x4): PortableF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF64(_.lanes[i], other.lanes[i]); i += 1; }
        return PortableF64x4 { lanes: out };
    }
    pub fn approxEq(other: PortableF64x4, eps: f64): bool {
        let i: usize = 0;
        while (i < 4) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

// ============================================================================
// PortableF64x8
// ============================================================================

pub struct PortableF64x8 {
    pub lanes: [8]f64,

    pub static fn splat(v: f64): PortableF64x8 { return PortableF64x8 { lanes: [v, v, v, v, v, v, v, v] }; }
    pub static fn fromArray(arr: [8]f64): PortableF64x8 { return PortableF64x8 { lanes: arr }; }
    pub static fn zero(): PortableF64x8 { return PortableF64x8.splat(0.0); }
    pub static fn one(): PortableF64x8 { return PortableF64x8.splat(1.0); }

    pub fn toArray(): [8]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool8, other: PortableF64x8): PortableF64x8 {
        return PortableF64x8 { lanes: cond.ifElseF64(_.lanes, other.lanes) };
    }
    pub fn add(other: PortableF64x8): PortableF64x8 {
        const va: @Vector(8, f64) = _.lanes;
        const vb: @Vector(8, f64) = other.lanes;
        return PortableF64x8 { lanes: va + vb };
    }
    pub fn sub(other: PortableF64x8): PortableF64x8 {
        const va: @Vector(8, f64) = _.lanes;
        const vb: @Vector(8, f64) = other.lanes;
        return PortableF64x8 { lanes: va - vb };
    }
    pub fn mul(other: PortableF64x8): PortableF64x8 {
        const va: @Vector(8, f64) = _.lanes;
        const vb: @Vector(8, f64) = other.lanes;
        return PortableF64x8 { lanes: va * vb };
    }
    pub fn div(other: PortableF64x8): PortableF64x8 {
        const va: @Vector(8, f64) = _.lanes;
        const vb: @Vector(8, f64) = other.lanes;
        return PortableF64x8 { lanes: va / vb };
    }
    pub fn reduceSum(): f64 {
        const v: @Vector(8, f64) = _.lanes;
        return @reduce(.Add, v);
    }
    pub fn reduceMin(): f64 {
        let m: f64 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMinF64(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn reduceMax(): f64 {
        let m: f64 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMaxF64(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn dot(other: PortableF64x8): f64 { return _.mul(other).reduceSum(); }
    pub fn simdSqrt(): PortableF64x8 {
        let out: [8]f64 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSqrtF64(_.lanes[i]); i += 1; }
        return PortableF64x8 { lanes: out };
    }
}

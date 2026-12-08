// packages/simba/src/simd/auto_simd.cp — Portable array-backed AutoSimd types.
// Ported from Rust `simba` 0.10.2 (`src/simd/auto_simd_impl.rs`).

import {
    PI_F32,
    TWO_PI_F32,
    FRAC_PI_2_F32,
    FRAC_PI_4_F32,
    E_F32,
    LN_2_F32,
    LN_10_F32,
    DEFAULT_EPSILON_F32,
    PI_F64,
    TWO_PI_F64,
    FRAC_PI_2_F64,
    FRAC_PI_4_F64,
    E_F64,
    LN_2_F64,
    LN_10_F64,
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
    realLogF32,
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
    realAsinhF32,
    realAcoshF32,
    realAtanhF32,
    realSincF32,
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
    realLogF64,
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
    realAsinhF64,
    realAcoshF64,
    realAtanhF64,
    realSincF64,
    realHypotF64,
    realMinF64,
    realMaxF64,
    realClampF64,
} from "../scalar/real.cp";
import { SimdBool2, SimdBool4, SimdBool8 } from "./simd_bool.cp";

// ============================================================================
// AutoBool Type Aliases (Array-backed Boolean Masks)
// ============================================================================

pub const AutoBoolx2 = SimdBool2;
pub const AutoBoolx4 = SimdBool4;
pub const AutoBoolx8 = SimdBool8;

// ============================================================================
// AutoF32x2 — 2-lane Portable Array-Backed f32 SIMD
// ============================================================================

pub struct AutoF32x2 {
    pub lanes: [2]f32,

    pub static fn splat(v: f32): AutoF32x2 { return AutoF32x2 { lanes: [v, v] }; }
    pub static fn new(a: f32, b: f32): AutoF32x2 { return AutoF32x2 { lanes: [a, b] }; }
    pub static fn fromArray(arr: [2]f32): AutoF32x2 { return AutoF32x2 { lanes: arr }; }
    pub static fn zero(): AutoF32x2 { return AutoF32x2.splat(0.0); }
    pub static fn one(): AutoF32x2 { return AutoF32x2.splat(1.0); }
    pub static fn simdPi(): AutoF32x2 { return AutoF32x2.splat(PI_F32); }
    pub static fn simdTwoPi(): AutoF32x2 { return AutoF32x2.splat(TWO_PI_F32); }
    pub static fn simdFracPi2(): AutoF32x2 { return AutoF32x2.splat(FRAC_PI_2_F32); }
    pub static fn simdFracPi4(): AutoF32x2 { return AutoF32x2.splat(FRAC_PI_4_F32); }
    pub static fn simdE(): AutoF32x2 { return AutoF32x2.splat(E_F32); }
    pub static fn simdLn2(): AutoF32x2 { return AutoF32x2.splat(LN_2_F32); }
    pub static fn simdDefaultEpsilon(): AutoF32x2 { return AutoF32x2.splat(DEFAULT_EPSILON_F32); }

    pub fn toArray(): [2]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }

    pub fn select(cond: SimdBool2, other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }

    pub fn add(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [_.lanes[0] + other.lanes[0], _.lanes[1] + other.lanes[1]] };
    }
    pub fn sub(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [_.lanes[0] - other.lanes[0], _.lanes[1] - other.lanes[1]] };
    }
    pub fn mul(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [_.lanes[0] * other.lanes[0], _.lanes[1] * other.lanes[1]] };
    }
    pub fn div(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [_.lanes[0] / other.lanes[0], _.lanes[1] / other.lanes[1]] };
    }
    pub fn neg(): AutoF32x2 {
        return AutoF32x2 { lanes: [-_.lanes[0], -_.lanes[1]] };
    }
    pub fn mulAdd(a: AutoF32x2, b: AutoF32x2): AutoF32x2 {
        return AutoF32x2 {
            lanes: [
                realMulAddF32(_.lanes[0], a.lanes[0], b.lanes[0]),
                realMulAddF32(_.lanes[1], a.lanes[1], b.lanes[1]),
            ],
        };
    }

    pub fn simdGt(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1]);
    }
    pub fn simdLt(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1]);
    }
    pub fn simdGe(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1]);
    }
    pub fn simdLe(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1]);
    }
    pub fn simdEq(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1]);
    }
    pub fn simdNe(other: AutoF32x2): SimdBool2 {
        return SimdBool2.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1]);
    }
    pub fn simdMin(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [realMinF32(_.lanes[0], other.lanes[0]), realMinF32(_.lanes[1], other.lanes[1])] };
    }
    pub fn simdMax(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 { lanes: [realMaxF32(_.lanes[0], other.lanes[0]), realMaxF32(_.lanes[1], other.lanes[1])] };
    }
    pub fn simdClamp(lo: AutoF32x2, hi: AutoF32x2): AutoF32x2 {
        return AutoF32x2 {
            lanes: [
                realClampF32(_.lanes[0], lo.lanes[0], hi.lanes[0]),
                realClampF32(_.lanes[1], lo.lanes[1], hi.lanes[1]),
            ],
        };
    }
    pub fn simdHorizontalMin(): f32 { return realMinF32(_.lanes[0], _.lanes[1]); }
    pub fn simdHorizontalMax(): f32 { return realMaxF32(_.lanes[0], _.lanes[1]); }
    pub fn horizontalSum(): f32 { return _.lanes[0] + _.lanes[1]; }
    pub fn horizontalProduct(): f32 { return _.lanes[0] * _.lanes[1]; }
    pub fn dot(other: AutoF32x2): f32 { return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]; }

    pub fn simdAbs(): AutoF32x2 {
        return AutoF32x2 { lanes: [realAbsF32(_.lanes[0]), realAbsF32(_.lanes[1])] };
    }
    pub fn simdSignum(): AutoF32x2 {
        return AutoF32x2 { lanes: [realSignumF32(_.lanes[0]), realSignumF32(_.lanes[1])] };
    }
    pub fn simdCopysign(sign: AutoF32x2): AutoF32x2 {
        return AutoF32x2 {
            lanes: [realCopysignF32(_.lanes[0], sign.lanes[0]), realCopysignF32(_.lanes[1], sign.lanes[1])],
        };
    }
    pub fn simdFloor(): AutoF32x2 { return AutoF32x2 { lanes: [realFloorF32(_.lanes[0]), realFloorF32(_.lanes[1])] }; }
    pub fn simdCeil(): AutoF32x2 { return AutoF32x2 { lanes: [realCeilF32(_.lanes[0]), realCeilF32(_.lanes[1])] }; }
    pub fn simdRound(): AutoF32x2 { return AutoF32x2 { lanes: [realRoundF32(_.lanes[0]), realRoundF32(_.lanes[1])] }; }
    pub fn simdTrunc(): AutoF32x2 { return AutoF32x2 { lanes: [realTruncF32(_.lanes[0]), realTruncF32(_.lanes[1])] }; }
    pub fn simdFract(): AutoF32x2 { return AutoF32x2 { lanes: [realFractF32(_.lanes[0]), realFractF32(_.lanes[1])] }; }
    pub fn simdRecip(): AutoF32x2 { return AutoF32x2 { lanes: [realRecipF32(_.lanes[0]), realRecipF32(_.lanes[1])] }; }
    pub fn simdSqrt(): AutoF32x2 { return AutoF32x2 { lanes: [realSqrtF32(_.lanes[0]), realSqrtF32(_.lanes[1])] }; }
    pub fn simdCbrt(): AutoF32x2 { return AutoF32x2 { lanes: [realCbrtF32(_.lanes[0]), realCbrtF32(_.lanes[1])] }; }
    pub fn simdExp(): AutoF32x2 { return AutoF32x2 { lanes: [realExpF32(_.lanes[0]), realExpF32(_.lanes[1])] }; }
    pub fn simdLn(): AutoF32x2 { return AutoF32x2 { lanes: [realLnF32(_.lanes[0]), realLnF32(_.lanes[1])] }; }
    pub fn simdSin(): AutoF32x2 { return AutoF32x2 { lanes: [realSinF32(_.lanes[0]), realSinF32(_.lanes[1])] }; }
    pub fn simdCos(): AutoF32x2 { return AutoF32x2 { lanes: [realCosF32(_.lanes[0]), realCosF32(_.lanes[1])] }; }
    pub fn simdTan(): AutoF32x2 { return AutoF32x2 { lanes: [realTanF32(_.lanes[0]), realTanF32(_.lanes[1])] }; }
    pub fn simdAtan2(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 {
            lanes: [realAtan2F32(_.lanes[0], other.lanes[0]), realAtan2F32(_.lanes[1], other.lanes[1])],
        };
    }
    pub fn simdHypot(other: AutoF32x2): AutoF32x2 {
        return AutoF32x2 {
            lanes: [realHypotF32(_.lanes[0], other.lanes[0]), realHypotF32(_.lanes[1], other.lanes[1])],
        };
    }
    pub fn approxEq(other: AutoF32x2, eps: f32): bool {
        return @abs(_.lanes[0] - other.lanes[0]) <= eps && @abs(_.lanes[1] - other.lanes[1]) <= eps;
    }
}

// ============================================================================
// AutoF32x4 — 4-lane Portable Array-Backed f32 SIMD
// ============================================================================

pub struct AutoF32x4 {
    pub lanes: [4]f32,

    pub static fn splat(v: f32): AutoF32x4 { return AutoF32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f32, b: f32, c: f32, d: f32): AutoF32x4 { return AutoF32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f32): AutoF32x4 { return AutoF32x4 { lanes: arr }; }
    pub static fn zero(): AutoF32x4 { return AutoF32x4.splat(0.0); }
    pub static fn one(): AutoF32x4 { return AutoF32x4.splat(1.0); }
    pub static fn simdPi(): AutoF32x4 { return AutoF32x4.splat(PI_F32); }
    pub static fn simdTwoPi(): AutoF32x4 { return AutoF32x4.splat(TWO_PI_F32); }
    pub static fn simdFracPi2(): AutoF32x4 { return AutoF32x4.splat(FRAC_PI_2_F32); }
    pub static fn simdFracPi4(): AutoF32x4 { return AutoF32x4.splat(FRAC_PI_4_F32); }
    pub static fn simdE(): AutoF32x4 { return AutoF32x4.splat(E_F32); }
    pub static fn simdLn2(): AutoF32x4 { return AutoF32x4.splat(LN_2_F32); }
    pub static fn simdLn10(): AutoF32x4 { return AutoF32x4.splat(LN_10_F32); }
    pub static fn simdDefaultEpsilon(): AutoF32x4 { return AutoF32x4.splat(DEFAULT_EPSILON_F32); }

    pub fn toArray(): [4]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }

    pub fn select(cond: SimdBool4, other: AutoF32x4): AutoF32x4 {
        return AutoF32x4 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }

    pub fn add(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] + other.lanes[i]; i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn sub(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] - other.lanes[i]; i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn mul(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] * other.lanes[i]; i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn div(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] / other.lanes[i]; i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn neg(): AutoF32x4 {
        return AutoF32x4 { lanes: [-_.lanes[0], -_.lanes[1], -_.lanes[2], -_.lanes[3]] };
    }
    pub fn mulAdd(a: AutoF32x4, b: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMulAddF32(_.lanes[i], a.lanes[i], b.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }

    pub fn simdGt(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdGe(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1], _.lanes[2] >= other.lanes[2], _.lanes[3] >= other.lanes[3]);
    }
    pub fn simdLe(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1], _.lanes[2] <= other.lanes[2], _.lanes[3] <= other.lanes[3]);
    }
    pub fn simdEq(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdNe(other: AutoF32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1], _.lanes[2] != other.lanes[2], _.lanes[3] != other.lanes[3]);
    }
    pub fn simdMin(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdMax(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdClamp(lo: AutoF32x4, hi: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF32(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdHorizontalMin(): f32 {
        return realMinF32(realMinF32(_.lanes[0], _.lanes[1]), realMinF32(_.lanes[2], _.lanes[3]));
    }
    pub fn simdHorizontalMax(): f32 {
        return realMaxF32(realMaxF32(_.lanes[0], _.lanes[1]), realMaxF32(_.lanes[2], _.lanes[3]));
    }
    pub fn horizontalSum(): f32 { return _.lanes[0] + _.lanes[1] + _.lanes[2] + _.lanes[3]; }
    pub fn horizontalProduct(): f32 { return _.lanes[0] * _.lanes[1] * _.lanes[2] * _.lanes[3]; }
    pub fn dot(other: AutoF32x4): f32 {
        return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]
            + _.lanes[2] * other.lanes[2] + _.lanes[3] * other.lanes[3];
    }

    pub fn simdAbs(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAbsF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAbsSub(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            out[i] = if (_.lanes[i] <= other.lanes[i]) 0.0 else (_.lanes[i] - other.lanes[i]);
            i += 1;
        }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdSignum(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSignumF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn isSimdPositive(): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > 0.0, _.lanes[1] > 0.0, _.lanes[2] > 0.0, _.lanes[3] > 0.0);
    }
    pub fn isSimdNegative(): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < 0.0, _.lanes[1] < 0.0, _.lanes[2] < 0.0, _.lanes[3] < 0.0);
    }
    pub fn simdCopysign(sign: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF32(_.lanes[i], sign.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdFloor(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFloorF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdCeil(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCeilF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdRound(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRoundF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdTrunc(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTruncF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdFract(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFractF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdRecip(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRecipF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdSqrt(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdCbrt(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdExp(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdExp2(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdExpM1(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdLn(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdLn1p(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdLog(base: f32): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLogF32(_.lanes[i], base); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdLog2(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdLog10(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF32(_.lanes[i], n); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdPowf(n: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF32(_.lanes[i], n.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdSin(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdCos(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdTan(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAsin(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAcos(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAtan(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAtan2(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdSinh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdCosh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdTanh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAsinh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinhF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAcosh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcoshF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdAtanh(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanhF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdSinc(): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSincF32(_.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn simdHypot(other: AutoF32x4): AutoF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x4 { lanes: out };
    }
    pub fn approxEq(other: AutoF32x4, eps: f32): bool {
        let i: usize = 0;
        while (i < 4) {
            if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// AutoF32x8 — 8-lane Portable Array-Backed f32 SIMD
// ============================================================================

pub struct AutoF32x8 {
    pub lanes: [8]f32,

    pub static fn splat(v: f32): AutoF32x8 { return AutoF32x8 { lanes: [v, v, v, v, v, v, v, v] }; }
    pub static fn fromArray(arr: [8]f32): AutoF32x8 { return AutoF32x8 { lanes: arr }; }
    pub static fn zero(): AutoF32x8 { return AutoF32x8.splat(0.0); }
    pub static fn one(): AutoF32x8 { return AutoF32x8.splat(1.0); }
    pub static fn simdPi(): AutoF32x8 { return AutoF32x8.splat(PI_F32); }
    pub static fn simdE(): AutoF32x8 { return AutoF32x8.splat(E_F32); }

    pub fn toArray(): [8]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }

    pub fn select(cond: SimdBool8, other: AutoF32x8): AutoF32x8 {
        return AutoF32x8 { lanes: cond.ifElseF32(_.lanes, other.lanes) };
    }

    pub fn add(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] + other.lanes[i]; i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn sub(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] - other.lanes[i]; i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn mul(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] * other.lanes[i]; i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn div(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] / other.lanes[i]; i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn neg(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = -_.lanes[i]; i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn mulAdd(a: AutoF32x8, b: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realMulAddF32(_.lanes[i], a.lanes[i], b.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }

    pub fn simdGt(other: AutoF32x8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] > other.lanes[i]; i += 1; }
        return SimdBool8 { lanes: out };
    }
    pub fn simdLt(other: AutoF32x8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] < other.lanes[i]; i += 1; }
        return SimdBool8 { lanes: out };
    }
    pub fn simdGe(other: AutoF32x8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] >= other.lanes[i]; i += 1; }
        return SimdBool8 { lanes: out };
    }
    pub fn simdLe(other: AutoF32x8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] <= other.lanes[i]; i += 1; }
        return SimdBool8 { lanes: out };
    }
    pub fn simdEq(other: AutoF32x8): SimdBool8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] == other.lanes[i]; i += 1; }
        return SimdBool8 { lanes: out };
    }
    pub fn simdMin(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realMinF32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdMax(other: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realMaxF32(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdClamp(lo: AutoF32x8, hi: AutoF32x8): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realClampF32(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdHorizontalMin(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMinF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn simdHorizontalMax(): f32 {
        let m: f32 = _.lanes[0];
        let i: usize = 1;
        while (i < 8) { m = realMaxF32(m, _.lanes[i]); i += 1; }
        return m;
    }
    pub fn horizontalSum(): f32 {
        let s: f32 = 0.0;
        let i: usize = 0;
        while (i < 8) { s += _.lanes[i]; i += 1; }
        return s;
    }
    pub fn dot(other: AutoF32x8): f32 {
        let s: f32 = 0.0;
        let i: usize = 0;
        while (i < 8) { s += _.lanes[i] * other.lanes[i]; i += 1; }
        return s;
    }
    pub fn simdAbs(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realAbsF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdSqrt(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdExp(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realExpF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdLn(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realLnF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdSin(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSinF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn simdCos(): AutoF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realCosF32(_.lanes[i]); i += 1; }
        return AutoF32x8 { lanes: out };
    }
    pub fn approxEq(other: AutoF32x8, eps: f32): bool {
        let i: usize = 0;
        while (i < 8) {
            if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// AutoF64x2 — 2-lane Portable Array-Backed f64 SIMD
// ============================================================================

pub struct AutoF64x2 {
    pub lanes: [2]f64,

    pub static fn splat(v: f64): AutoF64x2 { return AutoF64x2 { lanes: [v, v] }; }
    pub static fn new(a: f64, b: f64): AutoF64x2 { return AutoF64x2 { lanes: [a, b] }; }
    pub static fn fromArray(arr: [2]f64): AutoF64x2 { return AutoF64x2 { lanes: arr }; }
    pub static fn zero(): AutoF64x2 { return AutoF64x2.splat(0.0); }
    pub static fn one(): AutoF64x2 { return AutoF64x2.splat(1.0); }
    pub static fn simdPi(): AutoF64x2 { return AutoF64x2.splat(PI_F64); }
    pub static fn simdTwoPi(): AutoF64x2 { return AutoF64x2.splat(TWO_PI_F64); }
    pub static fn simdFracPi2(): AutoF64x2 { return AutoF64x2.splat(FRAC_PI_2_F64); }
    pub static fn simdFracPi4(): AutoF64x2 { return AutoF64x2.splat(FRAC_PI_4_F64); }
    pub static fn simdE(): AutoF64x2 { return AutoF64x2.splat(E_F64); }
    pub static fn simdLn2(): AutoF64x2 { return AutoF64x2.splat(LN_2_F64); }
    pub static fn simdLn10(): AutoF64x2 { return AutoF64x2.splat(LN_10_F64); }
    pub static fn simdDefaultEpsilon(): AutoF64x2 { return AutoF64x2.splat(DEFAULT_EPSILON_F64); }

    pub fn toArray(): [2]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool2, other: AutoF64x2): AutoF64x2 {
        return AutoF64x2 { lanes: cond.ifElseF64(_.lanes, other.lanes) };
    }

    pub fn add(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [_.lanes[0] + other.lanes[0], _.lanes[1] + other.lanes[1]] }; }
    pub fn sub(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [_.lanes[0] - other.lanes[0], _.lanes[1] - other.lanes[1]] }; }
    pub fn mul(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [_.lanes[0] * other.lanes[0], _.lanes[1] * other.lanes[1]] }; }
    pub fn div(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [_.lanes[0] / other.lanes[0], _.lanes[1] / other.lanes[1]] }; }
    pub fn neg(): AutoF64x2 { return AutoF64x2 { lanes: [-_.lanes[0], -_.lanes[1]] }; }
    pub fn mulAdd(a: AutoF64x2, b: AutoF64x2): AutoF64x2 {
        return AutoF64x2 {
            lanes: [
                realMulAddF64(_.lanes[0], a.lanes[0], b.lanes[0]),
                realMulAddF64(_.lanes[1], a.lanes[1], b.lanes[1]),
            ],
        };
    }

    pub fn simdGt(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1]); }
    pub fn simdLt(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1]); }
    pub fn simdGe(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1]); }
    pub fn simdLe(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1]); }
    pub fn simdEq(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1]); }
    pub fn simdNe(other: AutoF64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1]); }
    pub fn simdMin(other: AutoF64x2): AutoF64x2 {
        return AutoF64x2 { lanes: [realMinF64(_.lanes[0], other.lanes[0]), realMinF64(_.lanes[1], other.lanes[1])] };
    }
    pub fn simdMax(other: AutoF64x2): AutoF64x2 {
        return AutoF64x2 { lanes: [realMaxF64(_.lanes[0], other.lanes[0]), realMaxF64(_.lanes[1], other.lanes[1])] };
    }
    pub fn simdClamp(lo: AutoF64x2, hi: AutoF64x2): AutoF64x2 {
        return AutoF64x2 {
            lanes: [
                realClampF64(_.lanes[0], lo.lanes[0], hi.lanes[0]),
                realClampF64(_.lanes[1], lo.lanes[1], hi.lanes[1]),
            ],
        };
    }
    pub fn simdHorizontalMin(): f64 { return realMinF64(_.lanes[0], _.lanes[1]); }
    pub fn simdHorizontalMax(): f64 { return realMaxF64(_.lanes[0], _.lanes[1]); }
    pub fn horizontalSum(): f64 { return _.lanes[0] + _.lanes[1]; }
    pub fn horizontalProduct(): f64 { return _.lanes[0] * _.lanes[1]; }
    pub fn dot(other: AutoF64x2): f64 { return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]; }

    pub fn simdAbs(): AutoF64x2 { return AutoF64x2 { lanes: [realAbsF64(_.lanes[0]), realAbsF64(_.lanes[1])] }; }
    pub fn simdSignum(): AutoF64x2 { return AutoF64x2 { lanes: [realSignumF64(_.lanes[0]), realSignumF64(_.lanes[1])] }; }
    pub fn simdCopysign(sign: AutoF64x2): AutoF64x2 {
        return AutoF64x2 { lanes: [realCopysignF64(_.lanes[0], sign.lanes[0]), realCopysignF64(_.lanes[1], sign.lanes[1])] };
    }
    pub fn simdFloor(): AutoF64x2 { return AutoF64x2 { lanes: [realFloorF64(_.lanes[0]), realFloorF64(_.lanes[1])] }; }
    pub fn simdCeil(): AutoF64x2 { return AutoF64x2 { lanes: [realCeilF64(_.lanes[0]), realCeilF64(_.lanes[1])] }; }
    pub fn simdRound(): AutoF64x2 { return AutoF64x2 { lanes: [realRoundF64(_.lanes[0]), realRoundF64(_.lanes[1])] }; }
    pub fn simdTrunc(): AutoF64x2 { return AutoF64x2 { lanes: [realTruncF64(_.lanes[0]), realTruncF64(_.lanes[1])] }; }
    pub fn simdFract(): AutoF64x2 { return AutoF64x2 { lanes: [realFractF64(_.lanes[0]), realFractF64(_.lanes[1])] }; }
    pub fn simdRecip(): AutoF64x2 { return AutoF64x2 { lanes: [realRecipF64(_.lanes[0]), realRecipF64(_.lanes[1])] }; }
    pub fn simdSqrt(): AutoF64x2 { return AutoF64x2 { lanes: [realSqrtF64(_.lanes[0]), realSqrtF64(_.lanes[1])] }; }
    pub fn simdCbrt(): AutoF64x2 { return AutoF64x2 { lanes: [realCbrtF64(_.lanes[0]), realCbrtF64(_.lanes[1])] }; }
    pub fn simdExp(): AutoF64x2 { return AutoF64x2 { lanes: [realExpF64(_.lanes[0]), realExpF64(_.lanes[1])] }; }
    pub fn simdExp2(): AutoF64x2 { return AutoF64x2 { lanes: [realExp2F64(_.lanes[0]), realExp2F64(_.lanes[1])] }; }
    pub fn simdLn(): AutoF64x2 { return AutoF64x2 { lanes: [realLnF64(_.lanes[0]), realLnF64(_.lanes[1])] }; }
    pub fn simdLog2(): AutoF64x2 { return AutoF64x2 { lanes: [realLog2F64(_.lanes[0]), realLog2F64(_.lanes[1])] }; }
    pub fn simdLog10(): AutoF64x2 { return AutoF64x2 { lanes: [realLog10F64(_.lanes[0]), realLog10F64(_.lanes[1])] }; }
    pub fn simdPowi(n: i32): AutoF64x2 { return AutoF64x2 { lanes: [realPowiF64(_.lanes[0], n), realPowiF64(_.lanes[1], n)] }; }
    pub fn simdPowf(n: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [realPowfF64(_.lanes[0], n.lanes[0]), realPowfF64(_.lanes[1], n.lanes[1])] }; }
    pub fn simdSin(): AutoF64x2 { return AutoF64x2 { lanes: [realSinF64(_.lanes[0]), realSinF64(_.lanes[1])] }; }
    pub fn simdCos(): AutoF64x2 { return AutoF64x2 { lanes: [realCosF64(_.lanes[0]), realCosF64(_.lanes[1])] }; }
    pub fn simdTan(): AutoF64x2 { return AutoF64x2 { lanes: [realTanF64(_.lanes[0]), realTanF64(_.lanes[1])] }; }
    pub fn simdAtan2(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [realAtan2F64(_.lanes[0], other.lanes[0]), realAtan2F64(_.lanes[1], other.lanes[1])] }; }
    pub fn simdSinh(): AutoF64x2 { return AutoF64x2 { lanes: [realSinhF64(_.lanes[0]), realSinhF64(_.lanes[1])] }; }
    pub fn simdCosh(): AutoF64x2 { return AutoF64x2 { lanes: [realCoshF64(_.lanes[0]), realCoshF64(_.lanes[1])] }; }
    pub fn simdTanh(): AutoF64x2 { return AutoF64x2 { lanes: [realTanhF64(_.lanes[0]), realTanhF64(_.lanes[1])] }; }
    pub fn simdHypot(other: AutoF64x2): AutoF64x2 { return AutoF64x2 { lanes: [realHypotF64(_.lanes[0], other.lanes[0]), realHypotF64(_.lanes[1], other.lanes[1])] }; }
    pub fn approxEq(other: AutoF64x2, eps: f64): bool {
        return @abs(_.lanes[0] - other.lanes[0]) <= eps && @abs(_.lanes[1] - other.lanes[1]) <= eps;
    }
}

// ============================================================================
// AutoF64x4 — 4-lane Portable Array-Backed f64 SIMD
// ============================================================================

pub struct AutoF64x4 {
    pub lanes: [4]f64,

    pub static fn splat(v: f64): AutoF64x4 { return AutoF64x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f64, b: f64, c: f64, d: f64): AutoF64x4 { return AutoF64x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f64): AutoF64x4 { return AutoF64x4 { lanes: arr }; }
    pub static fn zero(): AutoF64x4 { return AutoF64x4.splat(0.0); }
    pub static fn one(): AutoF64x4 { return AutoF64x4.splat(1.0); }
    pub static fn simdPi(): AutoF64x4 { return AutoF64x4.splat(PI_F64); }
    pub static fn simdTwoPi(): AutoF64x4 { return AutoF64x4.splat(TWO_PI_F64); }
    pub static fn simdE(): AutoF64x4 { return AutoF64x4.splat(E_F64); }
    pub static fn simdLn2(): AutoF64x4 { return AutoF64x4.splat(LN_2_F64); }
    pub static fn simdDefaultEpsilon(): AutoF64x4 { return AutoF64x4.splat(DEFAULT_EPSILON_F64); }

    pub fn toArray(): [4]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool4, other: AutoF64x4): AutoF64x4 {
        return AutoF64x4 { lanes: cond.ifElseF64(_.lanes, other.lanes) };
    }

    pub fn add(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] + other.lanes[i]; i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn sub(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] - other.lanes[i]; i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn mul(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] * other.lanes[i]; i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn div(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = _.lanes[i] / other.lanes[i]; i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn neg(): AutoF64x4 {
        return AutoF64x4 { lanes: [-_.lanes[0], -_.lanes[1], -_.lanes[2], -_.lanes[3]] };
    }
    pub fn mulAdd(a: AutoF64x4, b: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMulAddF64(_.lanes[i], a.lanes[i], b.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }

    pub fn simdGt(other: AutoF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: AutoF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdGe(other: AutoF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1], _.lanes[2] >= other.lanes[2], _.lanes[3] >= other.lanes[3]);
    }
    pub fn simdLe(other: AutoF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1], _.lanes[2] <= other.lanes[2], _.lanes[3] <= other.lanes[3]);
    }
    pub fn simdEq(other: AutoF64x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdMin(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF64(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdMax(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF64(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdClamp(lo: AutoF64x4, hi: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF64(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdHorizontalMin(): f64 {
        return realMinF64(realMinF64(_.lanes[0], _.lanes[1]), realMinF64(_.lanes[2], _.lanes[3]));
    }
    pub fn simdHorizontalMax(): f64 {
        return realMaxF64(realMaxF64(_.lanes[0], _.lanes[1]), realMaxF64(_.lanes[2], _.lanes[3]));
    }
    pub fn horizontalSum(): f64 { return _.lanes[0] + _.lanes[1] + _.lanes[2] + _.lanes[3]; }
    pub fn horizontalProduct(): f64 { return _.lanes[0] * _.lanes[1] * _.lanes[2] * _.lanes[3]; }
    pub fn dot(other: AutoF64x4): f64 {
        return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]
            + _.lanes[2] * other.lanes[2] + _.lanes[3] * other.lanes[3];
    }

    pub fn simdAbs(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAbsF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdSignum(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSignumF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdCopysign(sign: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF64(_.lanes[i], sign.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdFloor(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFloorF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdCeil(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCeilF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdRound(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRoundF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdTrunc(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTruncF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdFract(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realFractF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdRecip(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realRecipF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdSqrt(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdCbrt(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdExp(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdExp2(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdExpM1(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdLn(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdLn1p(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdLog(base: f64): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLogF64(_.lanes[i], base); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdLog2(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdLog10(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF64(_.lanes[i], n); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdPowf(n: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF64(_.lanes[i], n.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdSin(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdCos(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdTan(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAsin(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAcos(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAtan(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAtan2(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F64(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdSinh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdCosh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdTanh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAsinh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinhF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAcosh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcoshF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdAtanh(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanhF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdSinc(): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSincF64(_.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn simdHypot(other: AutoF64x4): AutoF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF64(_.lanes[i], other.lanes[i]); i += 1; }
        return AutoF64x4 { lanes: out };
    }
    pub fn approxEq(other: AutoF64x4, eps: f64): bool {
        let i: usize = 0;
        while (i < 4) {
            if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// AutoI32x4 / AutoU32x4 / AutoI64x2 — Integer Array-Backed SIMD
// ============================================================================

pub struct AutoI32x4 {
    pub lanes: [4]i32,

    pub static fn splat(v: i32): AutoI32x4 { return AutoI32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: i32, b: i32, c: i32, d: i32): AutoI32x4 { return AutoI32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]i32): AutoI32x4 { return AutoI32x4 { lanes: arr }; }
    pub static fn zero(): AutoI32x4 { return AutoI32x4.splat(0); }
    pub static fn one(): AutoI32x4 { return AutoI32x4.splat(1); }

    pub fn toArray(): [4]i32 { return _.lanes; }
    pub fn extract(i: usize): i32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: i32) { _.lanes[i] = v; }

    pub fn select(cond: SimdBool4, other: AutoI32x4): AutoI32x4 {
        let out: [4]i32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return AutoI32x4 { lanes: out };
    }

    pub fn add(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] +% other.lanes[0], _.lanes[1] +% other.lanes[1], _.lanes[2] +% other.lanes[2], _.lanes[3] +% other.lanes[3]] };
    }
    pub fn sub(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] -% other.lanes[0], _.lanes[1] -% other.lanes[1], _.lanes[2] -% other.lanes[2], _.lanes[3] -% other.lanes[3]] };
    }
    pub fn mul(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] *% other.lanes[0], _.lanes[1] *% other.lanes[1], _.lanes[2] *% other.lanes[2], _.lanes[3] *% other.lanes[3]] };
    }
    pub fn neg(): AutoI32x4 {
        return AutoI32x4 { lanes: [-_.lanes[0], -_.lanes[1], -_.lanes[2], -_.lanes[3]] };
    }
    pub fn bitAnd(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] & other.lanes[0], _.lanes[1] & other.lanes[1], _.lanes[2] & other.lanes[2], _.lanes[3] & other.lanes[3]] };
    }
    pub fn bitOr(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] | other.lanes[0], _.lanes[1] | other.lanes[1], _.lanes[2] | other.lanes[2], _.lanes[3] | other.lanes[3]] };
    }
    pub fn bitXor(other: AutoI32x4): AutoI32x4 {
        return AutoI32x4 { lanes: [_.lanes[0] ^ other.lanes[0], _.lanes[1] ^ other.lanes[1], _.lanes[2] ^ other.lanes[2], _.lanes[3] ^ other.lanes[3]] };
    }
    pub fn simdAbs(): AutoI32x4 {
        let out: [4]i32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (_.lanes[i] < 0) -_.lanes[i] else _.lanes[i]; i += 1; }
        return AutoI32x4 { lanes: out };
    }
    pub fn simdGt(other: AutoI32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: AutoI32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdEq(other: AutoI32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdMin(other: AutoI32x4): AutoI32x4 {
        let out: [4]i32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (_.lanes[i] < other.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return AutoI32x4 { lanes: out };
    }
    pub fn simdMax(other: AutoI32x4): AutoI32x4 {
        let out: [4]i32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (_.lanes[i] > other.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return AutoI32x4 { lanes: out };
    }
    pub fn horizontalSum(): i32 { return _.lanes[0] +% _.lanes[1] +% _.lanes[2] +% _.lanes[3]; }
    pub fn simdHorizontalMin(): i32 {
        let m: i32 = _.lanes[0];
        let i: usize = 1;
        while (i < 4) { if (_.lanes[i] < m) { m = _.lanes[i]; } i += 1; }
        return m;
    }
    pub fn simdHorizontalMax(): i32 {
        let m: i32 = _.lanes[0];
        let i: usize = 1;
        while (i < 4) { if (_.lanes[i] > m) { m = _.lanes[i]; } i += 1; }
        return m;
    }
}

pub struct AutoU32x4 {
    pub lanes: [4]u32,

    pub static fn splat(v: u32): AutoU32x4 { return AutoU32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: u32, b: u32, c: u32, d: u32): AutoU32x4 { return AutoU32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]u32): AutoU32x4 { return AutoU32x4 { lanes: arr }; }
    pub static fn zero(): AutoU32x4 { return AutoU32x4.splat(0); }
    pub static fn one(): AutoU32x4 { return AutoU32x4.splat(1); }

    pub fn extract(i: usize): u32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: u32) { _.lanes[i] = v; }
    pub fn select(cond: SimdBool4, other: AutoU32x4): AutoU32x4 {
        let out: [4]u32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return AutoU32x4 { lanes: out };
    }
    pub fn add(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] +% other.lanes[0], _.lanes[1] +% other.lanes[1], _.lanes[2] +% other.lanes[2], _.lanes[3] +% other.lanes[3]] };
    }
    pub fn sub(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] -% other.lanes[0], _.lanes[1] -% other.lanes[1], _.lanes[2] -% other.lanes[2], _.lanes[3] -% other.lanes[3]] };
    }
    pub fn mul(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] *% other.lanes[0], _.lanes[1] *% other.lanes[1], _.lanes[2] *% other.lanes[2], _.lanes[3] *% other.lanes[3]] };
    }
    pub fn bitAnd(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] & other.lanes[0], _.lanes[1] & other.lanes[1], _.lanes[2] & other.lanes[2], _.lanes[3] & other.lanes[3]] };
    }
    pub fn bitOr(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] | other.lanes[0], _.lanes[1] | other.lanes[1], _.lanes[2] | other.lanes[2], _.lanes[3] | other.lanes[3]] };
    }
    pub fn bitXor(other: AutoU32x4): AutoU32x4 {
        return AutoU32x4 { lanes: [_.lanes[0] ^ other.lanes[0], _.lanes[1] ^ other.lanes[1], _.lanes[2] ^ other.lanes[2], _.lanes[3] ^ other.lanes[3]] };
    }
    pub fn simdEq(other: AutoU32x4): SimdBool4 {
        return SimdBool4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn horizontalSum(): u32 { return _.lanes[0] +% _.lanes[1] +% _.lanes[2] +% _.lanes[3]; }
}

pub struct AutoI64x2 {
    pub lanes: [2]i64,

    pub static fn splat(v: i64): AutoI64x2 { return AutoI64x2 { lanes: [v, v] }; }
    pub static fn new(a: i64, b: i64): AutoI64x2 { return AutoI64x2 { lanes: [a, b] }; }
    pub fn extract(i: usize): i64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: i64) { _.lanes[i] = v; }
    pub fn add(other: AutoI64x2): AutoI64x2 { return AutoI64x2 { lanes: [_.lanes[0] +% other.lanes[0], _.lanes[1] +% other.lanes[1]] }; }
    pub fn sub(other: AutoI64x2): AutoI64x2 { return AutoI64x2 { lanes: [_.lanes[0] -% other.lanes[0], _.lanes[1] -% other.lanes[1]] }; }
    pub fn mul(other: AutoI64x2): AutoI64x2 { return AutoI64x2 { lanes: [_.lanes[0] *% other.lanes[0], _.lanes[1] *% other.lanes[1]] }; }
    pub fn simdEq(other: AutoI64x2): SimdBool2 { return SimdBool2.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1]); }
    pub fn horizontalSum(): i64 { return _.lanes[0] +% _.lanes[1]; }
}

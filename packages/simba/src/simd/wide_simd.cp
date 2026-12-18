// packages/simba/src/simd/wide_simd.cp — WideF32x4, WideF32x8, WideF64x2, WideF64x4 and WideBool masks.
// Ported from Rust `simba` 0.10.2 (`src/simd/wide_simd_impl.rs`) using Zig `@Vector` for hardware SIMD arithmetic.

import {
    PI_F32,
    TWO_PI_F32,
    FRAC_PI_2_F32,
    FRAC_PI_3_F32,
    FRAC_PI_4_F32,
    FRAC_PI_6_F32,
    FRAC_PI_8_F32,
    FRAC_1_PI_F32,
    FRAC_2_PI_F32,
    FRAC_2_SQRT_PI_F32,
    E_F32,
    LOG2_E_F32,
    LOG10_E_F32,
    LN_2_F32,
    LN_10_F32,
    DEFAULT_EPSILON_F32,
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

// ============================================================================
// WideBool Mask Types
// ============================================================================

pub struct WideBoolF32x4 {
    pub lanes: [4]bool,

    pub static fn splat(v: bool): WideBoolF32x4 { return WideBoolF32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: bool, b: bool, c: bool, d: bool): WideBoolF32x4 { return WideBoolF32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromBitmask(mask: u64): WideBoolF32x4 {
        return WideBoolF32x4 { lanes: [(mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0] };
    }
    pub fn bitmask(): u64 {
        let m: u64 = 0;
        if (_.lanes[0]) { m = m | 1; }
        if (_.lanes[1]) { m = m | 2; }
        if (_.lanes[2]) { m = m | 4; }
        if (_.lanes[3]) { m = m | 8; }
        return m;
    }
    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }
    pub fn all(): bool { return _.lanes[0] && _.lanes[1] && _.lanes[2] && _.lanes[3]; }
    pub fn any(): bool { return _.lanes[0] || _.lanes[1] || _.lanes[2] || _.lanes[3]; }
    pub fn none(): bool { return !_.any(); }
    pub fn andReduce(): bool { return _.all(); }
    pub fn orReduce(): bool { return _.any(); }
    pub fn xorReduce(): bool {
        let acc: bool = false;
        let i: usize = 0;
        while (i < 4) { if (_.lanes[i]) { acc = !acc; } i += 1; }
        return acc;
    }
    pub fn bitAnd(other: WideBoolF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] && other.lanes[0], _.lanes[1] && other.lanes[1], _.lanes[2] && other.lanes[2], _.lanes[3] && other.lanes[3]);
    }
    pub fn bitOr(other: WideBoolF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] || other.lanes[0], _.lanes[1] || other.lanes[1], _.lanes[2] || other.lanes[2], _.lanes[3] || other.lanes[3]);
    }
    pub fn bitXor(other: WideBoolF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1], _.lanes[2] != other.lanes[2], _.lanes[3] != other.lanes[3]);
    }
    pub fn bitNot(): WideBoolF32x4 {
        return WideBoolF32x4.new(!_.lanes[0], !_.lanes[1], !_.lanes[2], !_.lanes[3]);
    }
    pub fn ifElse(ifVal: WideF32x4, elseVal: WideF32x4): WideF32x4 {
        return ifVal.select(_, elseVal);
    }
}

pub struct WideBoolF32x8 {
    pub lanes: [8]bool,

    pub static fn splat(v: bool): WideBoolF32x8 { return WideBoolF32x8 { lanes: [v, v, v, v, v, v, v, v] }; }
    pub static fn fromArray(arr: [8]bool): WideBoolF32x8 { return WideBoolF32x8 { lanes: arr }; }
    pub static fn fromBitmask(mask: u64): WideBoolF32x8 {
        let arr: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) {
            const shift: u6 = i as u6;
            arr[i] = ((mask >> shift) & 1) != 0;
            i += 1;
        }
        return WideBoolF32x8 { lanes: arr };
    }
    pub fn bitmask(): u64 {
        let m: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            if (_.lanes[i]) {
                const shift: u6 = i as u6;
                m = m | (@as(u64, 1) << shift);
            }
            i += 1;
        }
        return m;
    }
    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }
    pub fn all(): bool {
        let i: usize = 0;
        while (i < 8) { if (!_.lanes[i]) { return false; } i += 1; }
        return true;
    }
    pub fn any(): bool {
        let i: usize = 0;
        while (i < 8) { if (_.lanes[i]) { return true; } i += 1; }
        return false;
    }
    pub fn none(): bool { return !_.any(); }
    pub fn bitAnd(other: WideBoolF32x8): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] && other.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn bitOr(other: WideBoolF32x8): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] || other.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn bitXor(other: WideBoolF32x8): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] != other.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn bitNot(): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = !_.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn ifElse(ifVal: WideF32x8, elseVal: WideF32x8): WideF32x8 {
        return ifVal.select(_, elseVal);
    }
}

pub struct WideBoolF64x2 {
    pub lanes: [2]bool,

    pub static fn splat(v: bool): WideBoolF64x2 { return WideBoolF64x2 { lanes: [v, v] }; }
    pub static fn new(a: bool, b: bool): WideBoolF64x2 { return WideBoolF64x2 { lanes: [a, b] }; }
    pub static fn fromBitmask(mask: u64): WideBoolF64x2 {
        return WideBoolF64x2 { lanes: [(mask & 1) != 0, (mask & 2) != 0] };
    }
    pub fn bitmask(): u64 {
        let m: u64 = 0;
        if (_.lanes[0]) { m = m | 1; }
        if (_.lanes[1]) { m = m | 2; }
        return m;
    }
    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }
    pub fn all(): bool { return _.lanes[0] && _.lanes[1]; }
    pub fn any(): bool { return _.lanes[0] || _.lanes[1]; }
    pub fn none(): bool { return !_.any(); }
    pub fn bitAnd(other: WideBoolF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] && other.lanes[0], _.lanes[1] && other.lanes[1]); }
    pub fn bitOr(other: WideBoolF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] || other.lanes[0], _.lanes[1] || other.lanes[1]); }
    pub fn bitXor(other: WideBoolF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1]); }
    pub fn bitNot(): WideBoolF64x2 { return WideBoolF64x2.new(!_.lanes[0], !_.lanes[1]); }
    pub fn ifElse(ifVal: WideF64x2, elseVal: WideF64x2): WideF64x2 { return ifVal.select(_, elseVal); }
}

pub struct WideBoolF64x4 {
    pub lanes: [4]bool,

    pub static fn splat(v: bool): WideBoolF64x4 { return WideBoolF64x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: bool, b: bool, c: bool, d: bool): WideBoolF64x4 { return WideBoolF64x4 { lanes: [a, b, c, d] }; }
    pub static fn fromBitmask(mask: u64): WideBoolF64x4 {
        return WideBoolF64x4 { lanes: [(mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0] };
    }
    pub fn bitmask(): u64 {
        let m: u64 = 0;
        if (_.lanes[0]) { m = m | 1; }
        if (_.lanes[1]) { m = m | 2; }
        if (_.lanes[2]) { m = m | 4; }
        if (_.lanes[3]) { m = m | 8; }
        return m;
    }
    pub fn extract(i: usize): bool { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: bool) { _.lanes[i] = v; }
    pub fn all(): bool { return _.lanes[0] && _.lanes[1] && _.lanes[2] && _.lanes[3]; }
    pub fn any(): bool { return _.lanes[0] || _.lanes[1] || _.lanes[2] || _.lanes[3]; }
    pub fn none(): bool { return !_.any(); }
    pub fn bitAnd(other: WideBoolF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] && other.lanes[0], _.lanes[1] && other.lanes[1], _.lanes[2] && other.lanes[2], _.lanes[3] && other.lanes[3]);
    }
    pub fn bitOr(other: WideBoolF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] || other.lanes[0], _.lanes[1] || other.lanes[1], _.lanes[2] || other.lanes[2], _.lanes[3] || other.lanes[3]);
    }
    pub fn bitXor(other: WideBoolF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1], _.lanes[2] != other.lanes[2], _.lanes[3] != other.lanes[3]);
    }
    pub fn bitNot(): WideBoolF64x4 {
        return WideBoolF64x4.new(!_.lanes[0], !_.lanes[1], !_.lanes[2], !_.lanes[3]);
    }
    pub fn ifElse(ifVal: WideF64x4, elseVal: WideF64x4): WideF64x4 { return ifVal.select(_, elseVal); }
}

// ============================================================================
// WideF32x4 — 4-lane Hardware-Accelerated f32 SIMD
// ============================================================================

pub struct WideF32x4 {
    pub lanes: [4]f32,

    pub static fn splat(v: f32): WideF32x4 { return WideF32x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f32, b: f32, c: f32, d: f32): WideF32x4 { return WideF32x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f32): WideF32x4 { return WideF32x4 { lanes: arr }; }
    pub static fn zero(): WideF32x4 { return WideF32x4.splat(0.0); }
    pub static fn one(): WideF32x4 { return WideF32x4.splat(1.0); }
    pub static fn simdPi(): WideF32x4 { return WideF32x4.splat(PI_F32); }
    pub static fn simdTwoPi(): WideF32x4 { return WideF32x4.splat(TWO_PI_F32); }
    pub static fn simdFracPi2(): WideF32x4 { return WideF32x4.splat(FRAC_PI_2_F32); }
    pub static fn simdFracPi3(): WideF32x4 { return WideF32x4.splat(FRAC_PI_3_F32); }
    pub static fn simdFracPi4(): WideF32x4 { return WideF32x4.splat(FRAC_PI_4_F32); }
    pub static fn simdFracPi6(): WideF32x4 { return WideF32x4.splat(FRAC_PI_6_F32); }
    pub static fn simdFracPi8(): WideF32x4 { return WideF32x4.splat(FRAC_PI_8_F32); }
    pub static fn simdFrac1Pi(): WideF32x4 { return WideF32x4.splat(FRAC_1_PI_F32); }
    pub static fn simdFrac2Pi(): WideF32x4 { return WideF32x4.splat(FRAC_2_PI_F32); }
    pub static fn simdFrac2SqrtPi(): WideF32x4 { return WideF32x4.splat(FRAC_2_SQRT_PI_F32); }
    pub static fn simdE(): WideF32x4 { return WideF32x4.splat(E_F32); }
    pub static fn simdLog2E(): WideF32x4 { return WideF32x4.splat(LOG2_E_F32); }
    pub static fn simdLog10E(): WideF32x4 { return WideF32x4.splat(LOG10_E_F32); }
    pub static fn simdLn2(): WideF32x4 { return WideF32x4.splat(LN_2_F32); }
    pub static fn simdLn10(): WideF32x4 { return WideF32x4.splat(LN_10_F32); }
    pub static fn simdDefaultEpsilon(): WideF32x4 { return WideF32x4.splat(DEFAULT_EPSILON_F32); }

    pub fn toArray(): [4]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }

    pub fn select(cond: WideBoolF32x4, other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return WideF32x4 { lanes: out };
    }

    pub fn add(other: WideF32x4): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return WideF32x4 { lanes: va + vb };
    }
    pub fn sub(other: WideF32x4): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return WideF32x4 { lanes: va - vb };
    }
    pub fn mul(other: WideF32x4): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return WideF32x4 { lanes: va * vb };
    }
    pub fn div(other: WideF32x4): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        const vb: @Vector(4, f32) = other.lanes;
        return WideF32x4 { lanes: va / vb };
    }
    pub fn neg(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: -va };
    }
    pub fn mulAdd(a: WideF32x4, b: WideF32x4): WideF32x4 {
        const vx: @Vector(4, f32) = _.lanes;
        const va: @Vector(4, f32) = a.lanes;
        const vb: @Vector(4, f32) = b.lanes;
        return WideF32x4 { lanes: @mulAdd(@Vector(4, f32), vx, va, vb) };
    }

    pub fn simdGt(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdGe(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1], _.lanes[2] >= other.lanes[2], _.lanes[3] >= other.lanes[3]);
    }
    pub fn simdLe(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1], _.lanes[2] <= other.lanes[2], _.lanes[3] <= other.lanes[3]);
    }
    pub fn simdEq(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdNe(other: WideF32x4): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] != other.lanes[0], _.lanes[1] != other.lanes[1], _.lanes[2] != other.lanes[2], _.lanes[3] != other.lanes[3]);
    }
    pub fn simdMin(other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdMax(other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdClamp(lo: WideF32x4, hi: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF32(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdHorizontalMin(): f32 {
        return realMinF32(realMinF32(_.lanes[0], _.lanes[1]), realMinF32(_.lanes[2], _.lanes[3]));
    }
    pub fn simdHorizontalMax(): f32 {
        return realMaxF32(realMaxF32(_.lanes[0], _.lanes[1]), realMaxF32(_.lanes[2], _.lanes[3]));
    }
    pub fn horizontalSum(): f32 {
        const v: @Vector(4, f32) = _.lanes;
        return @reduce(.Add, v);
    }
    pub fn horizontalProduct(): f32 {
        const v: @Vector(4, f32) = _.lanes;
        return @reduce(.Mul, v);
    }
    pub fn dot(other: WideF32x4): f32 {
        return _.mul(other).horizontalSum();
    }

    pub fn simdAbs(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: @abs(va) };
    }
    pub fn simdAbsSub(other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (_.lanes[i] <= other.lanes[i]) 0.0 else (_.lanes[i] - other.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdSignum(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSignumF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn isSimdPositive(): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] > 0.0, _.lanes[1] > 0.0, _.lanes[2] > 0.0, _.lanes[3] > 0.0);
    }
    pub fn isSimdNegative(): WideBoolF32x4 {
        return WideBoolF32x4.new(_.lanes[0] < 0.0, _.lanes[1] < 0.0, _.lanes[2] < 0.0, _.lanes[3] < 0.0);
    }
    pub fn simdCopysign(sign: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF32(_.lanes[i], sign.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdFloor(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: @floor(va) };
    }
    pub fn simdCeil(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: @ceil(va) };
    }
    pub fn simdRound(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: @round(va) };
    }
    pub fn simdTrunc(): WideF32x4 {
        const va: @Vector(4, f32) = _.lanes;
        return WideF32x4 { lanes: @trunc(va) };
    }
    pub fn simdFract(): WideF32x4 { return _.sub(_.simdTrunc()); }
    pub fn simdRecip(): WideF32x4 { return WideF32x4.one().div(_); }
    pub fn simdSqrt(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdCbrt(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdExp(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdExp2(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdExpM1(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdLn(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdLn1p(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdLog(base: f32): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLogF32(_.lanes[i], base); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdLog2(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdLog10(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF32(_.lanes[i], n); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdPowf(n: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF32(_.lanes[i], n.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdSin(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdCos(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdTan(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAsin(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAcos(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAtan(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAtan2(other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdSinh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdCosh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdTanh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAsinh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinhF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAcosh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcoshF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdAtanh(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanhF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdSinc(): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSincF32(_.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn simdHypot(other: WideF32x4): WideF32x4 {
        let out: [4]f32 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x4 { lanes: out };
    }
    pub fn approxEq(other: WideF32x4, eps: f32): bool {
        let i: usize = 0;
        while (i < 4) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

// ============================================================================
// WideF32x8 — 8-lane Hardware-Accelerated f32 SIMD
// ============================================================================

pub struct WideF32x8 {
    pub lanes: [8]f32,

    pub static fn splat(v: f32): WideF32x8 { return WideF32x8 { lanes: [v, v, v, v, v, v, v, v] }; }
    pub static fn fromArray(arr: [8]f32): WideF32x8 { return WideF32x8 { lanes: arr }; }
    pub static fn zero(): WideF32x8 { return WideF32x8.splat(0.0); }
    pub static fn one(): WideF32x8 { return WideF32x8.splat(1.0); }
    pub static fn simdPi(): WideF32x8 { return WideF32x8.splat(PI_F32); }
    pub static fn simdE(): WideF32x8 { return WideF32x8.splat(E_F32); }

    pub fn toArray(): [8]f32 { return _.lanes; }
    pub fn extract(i: usize): f32 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f32) { _.lanes[i] = v; }

    pub fn select(cond: WideBoolF32x8, other: WideF32x8): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return WideF32x8 { lanes: out };
    }

    pub fn add(other: WideF32x8): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return WideF32x8 { lanes: va + vb };
    }
    pub fn sub(other: WideF32x8): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return WideF32x8 { lanes: va - vb };
    }
    pub fn mul(other: WideF32x8): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return WideF32x8 { lanes: va * vb };
    }
    pub fn div(other: WideF32x8): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        const vb: @Vector(8, f32) = other.lanes;
        return WideF32x8 { lanes: va / vb };
    }
    pub fn neg(): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        return WideF32x8 { lanes: -va };
    }
    pub fn mulAdd(a: WideF32x8, b: WideF32x8): WideF32x8 {
        const vx: @Vector(8, f32) = _.lanes;
        const va: @Vector(8, f32) = a.lanes;
        const vb: @Vector(8, f32) = b.lanes;
        return WideF32x8 { lanes: @mulAdd(@Vector(8, f32), vx, va, vb) };
    }
    pub fn horizontalSum(): f32 {
        const v: @Vector(8, f32) = _.lanes;
        return @reduce(.Add, v);
    }
    pub fn dot(other: WideF32x8): f32 { return _.mul(other).horizontalSum(); }
    pub fn simdGt(other: WideF32x8): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] > other.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn simdLt(other: WideF32x8): WideBoolF32x8 {
        let out: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = _.lanes[i] < other.lanes[i]; i += 1; }
        return WideBoolF32x8 { lanes: out };
    }
    pub fn simdMin(other: WideF32x8): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realMinF32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdMax(other: WideF32x8): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realMaxF32(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdAbs(): WideF32x8 {
        const va: @Vector(8, f32) = _.lanes;
        return WideF32x8 { lanes: @abs(va) };
    }
    pub fn simdSqrt(): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSqrtF32(_.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdExp(): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realExpF32(_.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdLn(): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realLnF32(_.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdSin(): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realSinF32(_.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn simdCos(): WideF32x8 {
        let out: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { out[i] = realCosF32(_.lanes[i]); i += 1; }
        return WideF32x8 { lanes: out };
    }
    pub fn approxEq(other: WideF32x8, eps: f32): bool {
        let i: usize = 0;
        while (i < 8) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

// ============================================================================
// WideF64x2 — 2-lane Hardware-Accelerated f64 SIMD
// ============================================================================

pub struct WideF64x2 {
    pub lanes: [2]f64,

    pub static fn splat(v: f64): WideF64x2 { return WideF64x2 { lanes: [v, v] }; }
    pub static fn new(a: f64, b: f64): WideF64x2 { return WideF64x2 { lanes: [a, b] }; }
    pub static fn fromArray(arr: [2]f64): WideF64x2 { return WideF64x2 { lanes: arr }; }
    pub static fn zero(): WideF64x2 { return WideF64x2.splat(0.0); }
    pub static fn one(): WideF64x2 { return WideF64x2.splat(1.0); }
    pub static fn simdPi(): WideF64x2 { return WideF64x2.splat(PI_F64); }
    pub static fn simdTwoPi(): WideF64x2 { return WideF64x2.splat(TWO_PI_F64); }
    pub static fn simdFracPi2(): WideF64x2 { return WideF64x2.splat(FRAC_PI_2_F64); }
    pub static fn simdE(): WideF64x2 { return WideF64x2.splat(E_F64); }
    pub static fn simdLn2(): WideF64x2 { return WideF64x2.splat(LN_2_F64); }
    pub static fn simdDefaultEpsilon(): WideF64x2 { return WideF64x2.splat(DEFAULT_EPSILON_F64); }

    pub fn toArray(): [2]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }
    pub fn select(cond: WideBoolF64x2, other: WideF64x2): WideF64x2 {
        return WideF64x2 {
            lanes: [
                if (cond.lanes[0]) _.lanes[0] else other.lanes[0],
                if (cond.lanes[1]) _.lanes[1] else other.lanes[1],
            ],
        };
    }

    pub fn add(other: WideF64x2): WideF64x2 {
        const va: @Vector(2, f64) = _.lanes;
        const vb: @Vector(2, f64) = other.lanes;
        return WideF64x2 { lanes: va + vb };
    }
    pub fn sub(other: WideF64x2): WideF64x2 {
        const va: @Vector(2, f64) = _.lanes;
        const vb: @Vector(2, f64) = other.lanes;
        return WideF64x2 { lanes: va - vb };
    }
    pub fn mul(other: WideF64x2): WideF64x2 {
        const va: @Vector(2, f64) = _.lanes;
        const vb: @Vector(2, f64) = other.lanes;
        return WideF64x2 { lanes: va * vb };
    }
    pub fn div(other: WideF64x2): WideF64x2 {
        const va: @Vector(2, f64) = _.lanes;
        const vb: @Vector(2, f64) = other.lanes;
        return WideF64x2 { lanes: va / vb };
    }
    pub fn neg(): WideF64x2 {
        const va: @Vector(2, f64) = _.lanes;
        return WideF64x2 { lanes: -va };
    }
    pub fn mulAdd(a: WideF64x2, b: WideF64x2): WideF64x2 {
        const vx: @Vector(2, f64) = _.lanes;
        const va: @Vector(2, f64) = a.lanes;
        const vb: @Vector(2, f64) = b.lanes;
        return WideF64x2 { lanes: @mulAdd(@Vector(2, f64), vx, va, vb) };
    }
    pub fn simdGt(other: WideF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1]); }
    pub fn simdLt(other: WideF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1]); }
    pub fn simdGe(other: WideF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1]); }
    pub fn simdLe(other: WideF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1]); }
    pub fn simdEq(other: WideF64x2): WideBoolF64x2 { return WideBoolF64x2.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1]); }
    pub fn simdMin(other: WideF64x2): WideF64x2 { return WideF64x2.new(realMinF64(_.lanes[0], other.lanes[0]), realMinF64(_.lanes[1], other.lanes[1])); }
    pub fn simdMax(other: WideF64x2): WideF64x2 { return WideF64x2.new(realMaxF64(_.lanes[0], other.lanes[0]), realMaxF64(_.lanes[1], other.lanes[1])); }
    pub fn simdClamp(lo: WideF64x2, hi: WideF64x2): WideF64x2 {
        return WideF64x2.new(realClampF64(_.lanes[0], lo.lanes[0], hi.lanes[0]), realClampF64(_.lanes[1], lo.lanes[1], hi.lanes[1]));
    }
    pub fn horizontalSum(): f64 { return _.lanes[0] + _.lanes[1]; }
    pub fn dot(other: WideF64x2): f64 { return _.lanes[0] * other.lanes[0] + _.lanes[1] * other.lanes[1]; }
    pub fn simdAbs(): WideF64x2 { const v: @Vector(2, f64) = _.lanes; return WideF64x2 { lanes: @abs(v) }; }
    pub fn simdFloor(): WideF64x2 { const v: @Vector(2, f64) = _.lanes; return WideF64x2 { lanes: @floor(v) }; }
    pub fn simdCeil(): WideF64x2 { const v: @Vector(2, f64) = _.lanes; return WideF64x2 { lanes: @ceil(v) }; }
    pub fn simdRound(): WideF64x2 { const v: @Vector(2, f64) = _.lanes; return WideF64x2 { lanes: @round(v) }; }
    pub fn simdTrunc(): WideF64x2 { const v: @Vector(2, f64) = _.lanes; return WideF64x2 { lanes: @trunc(v) }; }
    pub fn simdFract(): WideF64x2 { return _.sub(_.simdTrunc()); }
    pub fn simdRecip(): WideF64x2 { return WideF64x2.one().div(_); }
    pub fn simdSqrt(): WideF64x2 { return WideF64x2.new(realSqrtF64(_.lanes[0]), realSqrtF64(_.lanes[1])); }
    pub fn simdExp(): WideF64x2 { return WideF64x2.new(realExpF64(_.lanes[0]), realExpF64(_.lanes[1])); }
    pub fn simdLn(): WideF64x2 { return WideF64x2.new(realLnF64(_.lanes[0]), realLnF64(_.lanes[1])); }
    pub fn simdSin(): WideF64x2 { return WideF64x2.new(realSinF64(_.lanes[0]), realSinF64(_.lanes[1])); }
    pub fn simdCos(): WideF64x2 { return WideF64x2.new(realCosF64(_.lanes[0]), realCosF64(_.lanes[1])); }
    pub fn simdTan(): WideF64x2 { return WideF64x2.new(realTanF64(_.lanes[0]), realTanF64(_.lanes[1])); }
    pub fn simdSinh(): WideF64x2 { return WideF64x2.new(realSinhF64(_.lanes[0]), realSinhF64(_.lanes[1])); }
    pub fn simdCosh(): WideF64x2 { return WideF64x2.new(realCoshF64(_.lanes[0]), realCoshF64(_.lanes[1])); }
    pub fn simdTanh(): WideF64x2 { return WideF64x2.new(realTanhF64(_.lanes[0]), realTanhF64(_.lanes[1])); }
    pub fn simdAtan2(other: WideF64x2): WideF64x2 { return WideF64x2.new(realAtan2F64(_.lanes[0], other.lanes[0]), realAtan2F64(_.lanes[1], other.lanes[1])); }
    pub fn simdHypot(other: WideF64x2): WideF64x2 { return WideF64x2.new(realHypotF64(_.lanes[0], other.lanes[0]), realHypotF64(_.lanes[1], other.lanes[1])); }
    pub fn simdCopysign(sign: WideF64x2): WideF64x2 { return WideF64x2.new(realCopysignF64(_.lanes[0], sign.lanes[0]), realCopysignF64(_.lanes[1], sign.lanes[1])); }
    pub fn simdPowf(n: WideF64x2): WideF64x2 { return WideF64x2.new(realPowfF64(_.lanes[0], n.lanes[0]), realPowfF64(_.lanes[1], n.lanes[1])); }
    pub fn approxEq(other: WideF64x2, eps: f64): bool {
        return @abs(_.lanes[0] - other.lanes[0]) <= eps && @abs(_.lanes[1] - other.lanes[1]) <= eps;
    }
}

// ============================================================================
// WideF64x4 — 4-lane Hardware-Accelerated f64 SIMD
// ============================================================================

pub struct WideF64x4 {
    pub lanes: [4]f64,

    pub static fn splat(v: f64): WideF64x4 { return WideF64x4 { lanes: [v, v, v, v] }; }
    pub static fn new(a: f64, b: f64, c: f64, d: f64): WideF64x4 { return WideF64x4 { lanes: [a, b, c, d] }; }
    pub static fn fromArray(arr: [4]f64): WideF64x4 { return WideF64x4 { lanes: arr }; }
    pub static fn zero(): WideF64x4 { return WideF64x4.splat(0.0); }
    pub static fn one(): WideF64x4 { return WideF64x4.splat(1.0); }
    pub static fn simdPi(): WideF64x4 { return WideF64x4.splat(PI_F64); }
    pub static fn simdTwoPi(): WideF64x4 { return WideF64x4.splat(TWO_PI_F64); }
    pub static fn simdFracPi2(): WideF64x4 { return WideF64x4.splat(FRAC_PI_2_F64); }
    pub static fn simdFracPi3(): WideF64x4 { return WideF64x4.splat(FRAC_PI_3_F64); }
    pub static fn simdFracPi4(): WideF64x4 { return WideF64x4.splat(FRAC_PI_4_F64); }
    pub static fn simdFracPi6(): WideF64x4 { return WideF64x4.splat(FRAC_PI_6_F64); }
    pub static fn simdFracPi8(): WideF64x4 { return WideF64x4.splat(FRAC_PI_8_F64); }
    pub static fn simdFrac1Pi(): WideF64x4 { return WideF64x4.splat(FRAC_1_PI_F64); }
    pub static fn simdFrac2Pi(): WideF64x4 { return WideF64x4.splat(FRAC_2_PI_F64); }
    pub static fn simdFrac2SqrtPi(): WideF64x4 { return WideF64x4.splat(FRAC_2_SQRT_PI_F64); }
    pub static fn simdE(): WideF64x4 { return WideF64x4.splat(E_F64); }
    pub static fn simdLog2E(): WideF64x4 { return WideF64x4.splat(LOG2_E_F64); }
    pub static fn simdLog10E(): WideF64x4 { return WideF64x4.splat(LOG10_E_F64); }
    pub static fn simdLn2(): WideF64x4 { return WideF64x4.splat(LN_2_F64); }
    pub static fn simdLn10(): WideF64x4 { return WideF64x4.splat(LN_10_F64); }
    pub static fn simdDefaultEpsilon(): WideF64x4 { return WideF64x4.splat(DEFAULT_EPSILON_F64); }

    pub fn toArray(): [4]f64 { return _.lanes; }
    pub fn extract(i: usize): f64 { return _.lanes[i]; }
    pub fn replace(*_, i: usize, v: f64) { _.lanes[i] = v; }

    pub fn select(cond: WideBoolF64x4, other: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = if (cond.lanes[i]) _.lanes[i] else other.lanes[i]; i += 1; }
        return WideF64x4 { lanes: out };
    }

    pub fn add(other: WideF64x4): WideF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return WideF64x4 { lanes: va + vb };
    }
    pub fn sub(other: WideF64x4): WideF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return WideF64x4 { lanes: va - vb };
    }
    pub fn mul(other: WideF64x4): WideF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return WideF64x4 { lanes: va * vb };
    }
    pub fn div(other: WideF64x4): WideF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        const vb: @Vector(4, f64) = other.lanes;
        return WideF64x4 { lanes: va / vb };
    }
    pub fn neg(): WideF64x4 {
        const va: @Vector(4, f64) = _.lanes;
        return WideF64x4 { lanes: -va };
    }
    pub fn mulAdd(a: WideF64x4, b: WideF64x4): WideF64x4 {
        const vx: @Vector(4, f64) = _.lanes;
        const va: @Vector(4, f64) = a.lanes;
        const vb: @Vector(4, f64) = b.lanes;
        return WideF64x4 { lanes: @mulAdd(@Vector(4, f64), vx, va, vb) };
    }

    pub fn simdGt(other: WideF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] > other.lanes[0], _.lanes[1] > other.lanes[1], _.lanes[2] > other.lanes[2], _.lanes[3] > other.lanes[3]);
    }
    pub fn simdLt(other: WideF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] < other.lanes[0], _.lanes[1] < other.lanes[1], _.lanes[2] < other.lanes[2], _.lanes[3] < other.lanes[3]);
    }
    pub fn simdGe(other: WideF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] >= other.lanes[0], _.lanes[1] >= other.lanes[1], _.lanes[2] >= other.lanes[2], _.lanes[3] >= other.lanes[3]);
    }
    pub fn simdLe(other: WideF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] <= other.lanes[0], _.lanes[1] <= other.lanes[1], _.lanes[2] <= other.lanes[2], _.lanes[3] <= other.lanes[3]);
    }
    pub fn simdEq(other: WideF64x4): WideBoolF64x4 {
        return WideBoolF64x4.new(_.lanes[0] == other.lanes[0], _.lanes[1] == other.lanes[1], _.lanes[2] == other.lanes[2], _.lanes[3] == other.lanes[3]);
    }
    pub fn simdMin(other: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMinF64(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdMax(other: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realMaxF64(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdClamp(lo: WideF64x4, hi: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realClampF64(_.lanes[i], lo.lanes[i], hi.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdHorizontalMin(): f64 {
        return realMinF64(realMinF64(_.lanes[0], _.lanes[1]), realMinF64(_.lanes[2], _.lanes[3]));
    }
    pub fn simdHorizontalMax(): f64 {
        return realMaxF64(realMaxF64(_.lanes[0], _.lanes[1]), realMaxF64(_.lanes[2], _.lanes[3]));
    }
    pub fn horizontalSum(): f64 {
        const v: @Vector(4, f64) = _.lanes;
        return @reduce(.Add, v);
    }
    pub fn horizontalProduct(): f64 {
        const v: @Vector(4, f64) = _.lanes;
        return @reduce(.Mul, v);
    }
    pub fn dot(other: WideF64x4): f64 { return _.mul(other).horizontalSum(); }

    pub fn simdAbs(): WideF64x4 { const v: @Vector(4, f64) = _.lanes; return WideF64x4 { lanes: @abs(v) }; }
    pub fn simdFloor(): WideF64x4 { const v: @Vector(4, f64) = _.lanes; return WideF64x4 { lanes: @floor(v) }; }
    pub fn simdCeil(): WideF64x4 { const v: @Vector(4, f64) = _.lanes; return WideF64x4 { lanes: @ceil(v) }; }
    pub fn simdRound(): WideF64x4 { const v: @Vector(4, f64) = _.lanes; return WideF64x4 { lanes: @round(v) }; }
    pub fn simdTrunc(): WideF64x4 { const v: @Vector(4, f64) = _.lanes; return WideF64x4 { lanes: @trunc(v) }; }
    pub fn simdFract(): WideF64x4 { return _.sub(_.simdTrunc()); }
    pub fn simdRecip(): WideF64x4 { return WideF64x4.one().div(_); }
    pub fn simdSqrt(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSqrtF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdCbrt(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCbrtF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdExp(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdExp2(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExp2F64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdExpM1(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realExpM1F64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdLn(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLnF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdLn1p(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLn1pF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdLog(base: f64): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLogF64(_.lanes[i], base); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdLog2(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog2F64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdLog10(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realLog10F64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdPowi(n: i32): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowiF64(_.lanes[i], n); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdPowf(n: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realPowfF64(_.lanes[i], n.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdSin(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdCos(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCosF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdTan(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAsin(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAcos(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcosF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAtan(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAtan2(other: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtan2F64(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdSinh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSinhF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdCosh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCoshF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdTanh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realTanhF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAsinh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAsinhF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAcosh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAcoshF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdAtanh(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realAtanhF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdSinc(): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realSincF64(_.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdHypot(other: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realHypotF64(_.lanes[i], other.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn simdCopysign(sign: WideF64x4): WideF64x4 {
        let out: [4]f64 = undefined;
        let i: usize = 0;
        while (i < 4) { out[i] = realCopysignF64(_.lanes[i], sign.lanes[i]); i += 1; }
        return WideF64x4 { lanes: out };
    }
    pub fn approxEq(other: WideF64x4, eps: f64): bool {
        let i: usize = 0;
        while (i < 4) { if (@abs(_.lanes[i] - other.lanes[i]) > eps) { return false; } i += 1; }
        return true;
    }
}

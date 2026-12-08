// packages/simba/src/simd/simd_value.cp — Scalar SimdValue/SimdPartialOrd/SimdSigned/SimdRealField and SimdOption.
// Ported from Rust `simba` 0.10.2 (`src/simd/simd_value.rs`, `simd_partial_ord.rs`, `simd_signed.rs`, `simd_real.rs`, `simd_option.rs`).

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
    realAbsF32,
    realSignumF32,
    realCopysignF32,
    realAtan2F32,
    realMinF32,
    realMaxF32,
    realClampF32,
    realAbsF64,
    realSignumF64,
    realCopysignF64,
    realAtan2F64,
    realMinF64,
    realMaxF64,
    realClampF64,
} from "../scalar/real.cp";
import { Complex32, Complex64 } from "../scalar/complex.cp";
import { SimdBool2, SimdBool4, SimdBool8 } from "./simd_bool.cp";

// ============================================================================
// Scalar SimdValue Operations (LANES = 1)
// ============================================================================

pub const SCALAR_LANES: usize = 1;

pub fn simdSplatF32(v: f32): f32 { return v; }
pub fn simdExtractF32(v: f32, i: usize): f32 { * = i; return v; }
pub fn simdReplaceF32(dst: *f32, i: usize, v: f32) { * = i; dst.* = v; }
pub fn simdSelectF32(a: f32, cond: bool, b: f32): f32 { return if (cond) a else b; }

pub fn simdSplatF64(v: f64): f64 { return v; }
pub fn simdExtractF64(v: f64, i: usize): f64 { * = i; return v; }
pub fn simdReplaceF64(dst: *f64, i: usize, v: f64) { * = i; dst.* = v; }
pub fn simdSelectF64(a: f64, cond: bool, b: f64): f64 { return if (cond) a else b; }

pub fn simdSplatI32(v: i32): i32 { return v; }
pub fn simdExtractI32(v: i32, i: usize): i32 { * = i; return v; }
pub fn simdReplaceI32(dst: *i32, i: usize, v: i32) { * = i; dst.* = v; }
pub fn simdSelectI32(a: i32, cond: bool, b: i32): i32 { return if (cond) a else b; }

pub fn simdSplatI64(v: i64): i64 { return v; }
pub fn simdExtractI64(v: i64, i: usize): i64 { * = i; return v; }
pub fn simdReplaceI64(dst: *i64, i: usize, v: i64) { * = i; dst.* = v; }
pub fn simdSelectI64(a: i64, cond: bool, b: i64): i64 { return if (cond) a else b; }

pub fn simdSplatU32(v: u32): u32 { return v; }
pub fn simdSelectU32(a: u32, cond: bool, b: u32): u32 { return if (cond) a else b; }

pub fn simdSplatU64(v: u64): u64 { return v; }
pub fn simdSelectU64(a: u64, cond: bool, b: u64): u64 { return if (cond) a else b; }

pub fn simdSplatComplex32(v: Complex32): Complex32 { return v; }
pub fn simdSelectComplex32(a: Complex32, cond: bool, b: Complex32): Complex32 {
    return Complex32 {
        re: if (cond) a.re else b.re,
        im: if (cond) a.im else b.im,
    };
}

pub fn simdSplatComplex64(v: Complex64): Complex64 { return v; }
pub fn simdSelectComplex64(a: Complex64, cond: bool, b: Complex64): Complex64 {
    return Complex64 {
        re: if (cond) a.re else b.re,
        im: if (cond) a.im else b.im,
    };
}

// ============================================================================
// Scalar SimdPartialOrd Operations
// ============================================================================

pub fn simdGtF32(a: f32, b: f32): bool { return a > b; }
pub fn simdLtF32(a: f32, b: f32): bool { return a < b; }
pub fn simdGeF32(a: f32, b: f32): bool { return a >= b; }
pub fn simdLeF32(a: f32, b: f32): bool { return a <= b; }
pub fn simdEqF32(a: f32, b: f32): bool { return a == b; }
pub fn simdNeF32(a: f32, b: f32): bool { return a != b; }
pub fn simdMinF32(a: f32, b: f32): f32 { return realMinF32(a, b); }
pub fn simdMaxF32(a: f32, b: f32): f32 { return realMaxF32(a, b); }
pub fn simdClampF32(x: f32, lo: f32, hi: f32): f32 { return realClampF32(x, lo, hi); }
pub fn simdHorizontalMinF32(x: f32): f32 { return x; }
pub fn simdHorizontalMaxF32(x: f32): f32 { return x; }

pub fn simdGtF64(a: f64, b: f64): bool { return a > b; }
pub fn simdLtF64(a: f64, b: f64): bool { return a < b; }
pub fn simdGeF64(a: f64, b: f64): bool { return a >= b; }
pub fn simdLeF64(a: f64, b: f64): bool { return a <= b; }
pub fn simdEqF64(a: f64, b: f64): bool { return a == b; }
pub fn simdNeF64(a: f64, b: f64): bool { return a != b; }
pub fn simdMinF64(a: f64, b: f64): f64 { return realMinF64(a, b); }
pub fn simdMaxF64(a: f64, b: f64): f64 { return realMaxF64(a, b); }
pub fn simdClampF64(x: f64, lo: f64, hi: f64): f64 { return realClampF64(x, lo, hi); }
pub fn simdHorizontalMinF64(x: f64): f64 { return x; }
pub fn simdHorizontalMaxF64(x: f64): f64 { return x; }

pub fn simdGtI32(a: i32, b: i32): bool { return a > b; }
pub fn simdLtI32(a: i32, b: i32): bool { return a < b; }
pub fn simdGeI32(a: i32, b: i32): bool { return a >= b; }
pub fn simdLeI32(a: i32, b: i32): bool { return a <= b; }
pub fn simdEqI32(a: i32, b: i32): bool { return a == b; }
pub fn simdNeI32(a: i32, b: i32): bool { return a != b; }
pub fn simdMinI32(a: i32, b: i32): i32 { return if (a <= b) a else b; }
pub fn simdMaxI32(a: i32, b: i32): i32 { return if (a >= b) a else b; }
pub fn simdClampI32(x: i32, lo: i32, hi: i32): i32 {
    if (x < lo) { return lo; }
    if (x > hi) { return hi; }
    return x;
}

// ============================================================================
// Scalar SimdSigned Operations
// ============================================================================

pub fn simdAbsF32(x: f32): f32 { return realAbsF32(x); }
pub fn simdAbsSubF32(a: f32, b: f32): f32 { return if (a <= b) 0.0 else (a - b); }
pub fn simdSignumF32(x: f32): f32 { return realSignumF32(x); }
pub fn isSimdPositiveF32(x: f32): bool { return x > 0.0; }
pub fn isSimdNegativeF32(x: f32): bool { return x < 0.0; }

pub fn simdAbsF64(x: f64): f64 { return realAbsF64(x); }
pub fn simdAbsSubF64(a: f64, b: f64): f64 { return if (a <= b) 0.0 else (a - b); }
pub fn simdSignumF64(x: f64): f64 { return realSignumF64(x); }
pub fn isSimdPositiveF64(x: f64): bool { return x > 0.0; }
pub fn isSimdNegativeF64(x: f64): bool { return x < 0.0; }

pub fn simdAbsI32(x: i32): i32 { return if (x < 0) -x else x; }
pub fn simdAbsSubI32(a: i32, b: i32): i32 { return if (a <= b) 0 else (a - b); }
pub fn simdSignumI32(x: i32): i32 {
    if (x > 0) { return 1; }
    if (x < 0) { return -1; }
    return 0;
}
pub fn isSimdPositiveI32(x: i32): bool { return x > 0; }
pub fn isSimdNegativeI32(x: i32): bool { return x < 0; }

// ============================================================================
// Scalar SimdRealField Constants & Operations
// ============================================================================

pub fn simdCopysignF32(x: f32, sign: f32): f32 { return realCopysignF32(x, sign); }
pub fn simdAtan2F32(y: f32, x: f32): f32 { return realAtan2F32(y, x); }
pub fn simdDefaultEpsilonF32(): f32 { return DEFAULT_EPSILON_F32; }
pub fn simdPiF32(): f32 { return PI_F32; }
pub fn simdTwoPiF32(): f32 { return TWO_PI_F32; }
pub fn simdFracPi2F32(): f32 { return FRAC_PI_2_F32; }
pub fn simdFracPi3F32(): f32 { return FRAC_PI_3_F32; }
pub fn simdFracPi4F32(): f32 { return FRAC_PI_4_F32; }
pub fn simdFracPi6F32(): f32 { return FRAC_PI_6_F32; }
pub fn simdFracPi8F32(): f32 { return FRAC_PI_8_F32; }
pub fn simdFrac1PiF32(): f32 { return FRAC_1_PI_F32; }
pub fn simdFrac2PiF32(): f32 { return FRAC_2_PI_F32; }
pub fn simdFrac2SqrtPiF32(): f32 { return FRAC_2_SQRT_PI_F32; }
pub fn simdEF32(): f32 { return E_F32; }
pub fn simdLog2EF32(): f32 { return LOG2_E_F32; }
pub fn simdLog10EF32(): f32 { return LOG10_E_F32; }
pub fn simdLn2F32(): f32 { return LN_2_F32; }
pub fn simdLn10F32(): f32 { return LN_10_F32; }

pub fn simdCopysignF64(x: f64, sign: f64): f64 { return realCopysignF64(x, sign); }
pub fn simdAtan2F64(y: f64, x: f64): f64 { return realAtan2F64(y, x); }
pub fn simdDefaultEpsilonF64(): f64 { return DEFAULT_EPSILON_F64; }
pub fn simdPiF64(): f64 { return PI_F64; }
pub fn simdTwoPiF64(): f64 { return TWO_PI_F64; }
pub fn simdFracPi2F64(): f64 { return FRAC_PI_2_F64; }
pub fn simdFracPi3F64(): f64 { return FRAC_PI_3_F64; }
pub fn simdFracPi4F64(): f64 { return FRAC_PI_4_F64; }
pub fn simdFracPi6F64(): f64 { return FRAC_PI_6_F64; }
pub fn simdFracPi8F64(): f64 { return FRAC_PI_8_F64; }
pub fn simdFrac1PiF64(): f64 { return FRAC_1_PI_F64; }
pub fn simdFrac2PiF64(): f64 { return FRAC_2_PI_F64; }
pub fn simdFrac2SqrtPiF64(): f64 { return FRAC_2_SQRT_PI_F64; }
pub fn simdEF64(): f64 { return E_F64; }
pub fn simdLog2EF64(): f64 { return LOG2_E_F64; }
pub fn simdLog10EF64(): f64 { return LOG10_E_F64; }
pub fn simdLn2F64(): f64 { return LN_2_F64; }
pub fn simdLn10F64(): f64 { return LN_10_F64; }

// ============================================================================
// SimdOption Types (Lane-Masked Optionals)
// ============================================================================

pub struct SimdOptionF32 {
    pub val: f32,
    pub mask: bool,

    pub static fn new(val: f32, mask: bool): SimdOptionF32 {
        return SimdOptionF32 { val: val, mask: mask };
    }

    pub fn option(): f32? {
        if (_.mask) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): f32 {
        if (!_.mask) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: f32): f32 {
        return if (_.mask) _.val else fallback;
    }
}

pub struct SimdOptionF64 {
    pub val: f64,
    pub mask: bool,

    pub static fn new(val: f64, mask: bool): SimdOptionF64 {
        return SimdOptionF64 { val: val, mask: mask };
    }

    pub fn option(): f64? {
        if (_.mask) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): f64 {
        if (!_.mask) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: f64): f64 {
        return if (_.mask) _.val else fallback;
    }
}

pub struct SimdOptionF32x4 {
    pub val: [4]f32,
    pub mask: SimdBool4,

    pub static fn new(val: [4]f32, mask: SimdBool4): SimdOptionF32x4 {
        return SimdOptionF32x4 { val: val, mask: mask };
    }

    pub fn option(): ([4]f32)? {
        if (_.mask.all()) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): [4]f32 {
        if (!_.mask.all()) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: [4]f32): [4]f32 {
        return _.mask.ifElseF32(_.val, fallback);
    }
}

pub struct SimdOptionF64x2 {
    pub val: [2]f64,
    pub mask: SimdBool2,

    pub static fn new(val: [2]f64, mask: SimdBool2): SimdOptionF64x2 {
        return SimdOptionF64x2 { val: val, mask: mask };
    }

    pub fn option(): ([2]f64)? {
        if (_.mask.all()) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): [2]f64 {
        if (!_.mask.all()) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: [2]f64): [2]f64 {
        return _.mask.ifElseF64(_.val, fallback);
    }
}

pub struct SimdOptionF64x4 {
    pub val: [4]f64,
    pub mask: SimdBool4,

    pub static fn new(val: [4]f64, mask: SimdBool4): SimdOptionF64x4 {
        return SimdOptionF64x4 { val: val, mask: mask };
    }

    pub fn option(): ([4]f64)? {
        if (_.mask.all()) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): [4]f64 {
        if (!_.mask.all()) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: [4]f64): [4]f64 {
        return _.mask.ifElseF64(_.val, fallback);
    }
}

pub struct SimdOptionF32x8 {
    pub val: [8]f32,
    pub mask: SimdBool8,

    pub static fn new(val: [8]f32, mask: SimdBool8): SimdOptionF32x8 {
        return SimdOptionF32x8 { val: val, mask: mask };
    }

    pub fn option(): ([8]f32)? {
        if (_.mask.all()) { return _.val; }
        return null;
    }

    pub fn simdUnwrap(): [8]f32 {
        if (!_.mask.all()) {
            @panic("Attempt to unwrap an SIMD value with at least one false lane.");
        }
        return _.val;
    }

    pub fn simdUnwrapOr(fallback: [8]f32): [8]f32 {
        return _.mask.ifElseF32(_.val, fallback);
    }
}

// Barrett / Möller-Granlund precomputed multiplicative inverse division and modular reduction.
// Ported 1:1 from crates.io/num-modular@0.7.0 (`src/barrett.rs`).

import { udouble } from "./double.cp";
import {
    onesU8, extendU8, splitU8, mergeU8, wmulU8, wsqrU8,
    onesU16, extendU16, splitU16, mergeU16, wmulU16, wsqrU16,
    onesU32, extendU32, splitU32, mergeU32, wmulU32, wsqrU32,
    onesU64, extendU64, splitU64, mergeU64, wmulU64, wsqrU64,
    wmulU128, wsqrU128, splitU128,
} from "./word.cp";
import { invmU8, invmU16, invmU32, invmU64, invmU128 } from "./prim.cp";
import {
    vanillaAddU8, vanillaDblU8, vanillaSubU8, vanillaNegU8,
    vanillaAddU16, vanillaDblU16, vanillaSubU16, vanillaNegU16,
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
} from "./reduced.cp";

/// Quotient and remainder pairs for Barrett / Möller-Granlund division.
pub struct DivRemU8 { q: u8; r: u8; }
pub struct DivRemU16 { q: u16; r: u16; }
pub struct DivRemU32 { q: u32; r: u32; }
pub struct DivRemU64 { q: u64; r: u64; }
pub struct DivRemU128 { q: u128; r: u128; }
pub struct DivRem3by2U32 { q: u32; r: u64; }
pub struct DivRem3by2U64 { q: u64; r: u128; }

// ============================================================================
// PreMulInv1by1: Granlund-Montgomery Algorithm 4.1 (u8, u16, u32, u64)
// ============================================================================

/// Divide a `u8` by a prearranged divisor (Granlund-Montgomery Algorithm 4.1).
pub struct PreMulInv1by1U8 {
    m: u8;
    shift: u32;

    pub static fn new(d_in: u8): PreMulInv1by1U8 {
        const n: u32 = 8 - @as(u32, @clz(d_in - 1));
        const sp = splitU8(mergeU8(0, onesU8(n) - (d_in - 1)) / extendU8(d_in));
        return PreMulInv1by1U8 { m: sp.lo + 1, shift: n - 1 };
    }

    pub fn divRem(a: u8, d: u8): DivRemU8 {
        const t = splitU8(wmulU8(_.m, a)).hi;
        const q = (t + ((a - t) >> 1)) >> @as(u3, @intCast(_.shift));
        return DivRemU8 { q: q, r: a - q * d };
    }

    pub fn divExact(a: u8, d: u8): u8? {
        const qr = _.divRem(a, d);
        return if (qr.r == 0) qr.q else null;
    }
}

/// Divide a `u16` by a prearranged divisor (Granlund-Montgomery Algorithm 4.1).
pub struct PreMulInv1by1U16 {
    m: u16;
    shift: u32;

    pub static fn new(d_in: u16): PreMulInv1by1U16 {
        const n: u32 = 16 - @as(u32, @clz(d_in - 1));
        const sp = splitU16(mergeU16(0, onesU16(n) - (d_in - 1)) / extendU16(d_in));
        return PreMulInv1by1U16 { m: sp.lo + 1, shift: n - 1 };
    }

    pub fn divRem(a: u16, d: u16): DivRemU16 {
        const t = splitU16(wmulU16(_.m, a)).hi;
        const q = (t + ((a - t) >> 1)) >> @as(u4, @intCast(_.shift));
        return DivRemU16 { q: q, r: a - q * d };
    }

    pub fn divExact(a: u16, d: u16): u16? {
        const qr = _.divRem(a, d);
        return if (qr.r == 0) qr.q else null;
    }
}

/// Divide a `u32` by a prearranged divisor (Granlund-Montgomery Algorithm 4.1).
pub struct PreMulInv1by1U32 {
    m: u32;
    shift: u32;

    pub static fn new(d_in: u32): PreMulInv1by1U32 {
        const n: u32 = 32 - @as(u32, @clz(d_in - 1));
        const sp = splitU32(mergeU32(0, onesU32(n) - (d_in - 1)) / extendU32(d_in));
        return PreMulInv1by1U32 { m: sp.lo + 1, shift: n - 1 };
    }

    pub fn divRem(a: u32, d: u32): DivRemU32 {
        const t = splitU32(wmulU32(_.m, a)).hi;
        const q = (t + ((a - t) >> 1)) >> @as(u5, @intCast(_.shift));
        return DivRemU32 { q: q, r: a - q * d };
    }

    pub fn divExact(a: u32, d: u32): u32? {
        const qr = _.divRem(a, d);
        return if (qr.r == 0) qr.q else null;
    }
}

/// Divide a `u64` by a prearranged divisor (Granlund-Montgomery Algorithm 4.1).
pub struct PreMulInv1by1U64 {
    m: u64;
    shift: u32;

    pub static fn new(d_in: u64): PreMulInv1by1U64 {
        const n: u32 = 64 - @as(u32, @clz(d_in - 1));
        const sp = splitU64(mergeU64(0, onesU64(n) - (d_in - 1)) / extendU64(d_in));
        return PreMulInv1by1U64 { m: sp.lo + 1, shift: n - 1 };
    }

    pub fn divRem(a: u64, d: u64): DivRemU64 {
        const t = splitU64(wmulU64(_.m, a)).hi;
        const q = (t + ((a - t) >> 1)) >> @as(u6, @intCast(_.shift));
        return DivRemU64 { q: q, r: a - q * d };
    }

    pub fn divExact(a: u64, d: u64): u64? {
        const qr = _.divRem(a, d);
        return if (qr.r == 0) qr.q else null;
    }
}

// ============================================================================
// Normalized2by1Divisor & PreMulInv2by1: Möller-Granlund Algorithm 4
// ============================================================================

/// Normalized 2-by-1 divisor for `u32` (top bit of `divisor` must be 1).
pub struct Normalized2by1DivisorU32 {
    divisor: u32;
    m: u32;

    pub static fn invertWord(divisor: u32): u32 {
        return splitU32(@as(u64, 0xFFFF_FFFF_FFFF_FFFF) / extendU32(divisor)).lo;
    }

    pub static fn new(d_in: u32): Normalized2by1DivisorU32 {
        return Normalized2by1DivisorU32 {
            divisor: d_in,
            m: Normalized2by1DivisorU32.invertWord(d_in),
        };
    }

    pub fn divRem1by1(a: u32): DivRemU32 {
        if (a < _.divisor) { return DivRemU32 { q: 0, r: a }; }
        return DivRemU32 { q: 1, r: a - _.divisor };
    }

    pub fn divRem2by1(a: u64): DivRemU32 {
        const asp = splitU32(a);
        const qsp = splitU32(wmulU32(_.m, asp.hi) +% a);
        let q = qsp.hi +% 1;
        let r = asp.lo -% (q *% _.divisor);
        const decrease = splitU32(extendU32(qsp.lo) -% extendU32(r)).hi;
        q = q +% decrease;
        r = r +% (decrease & _.divisor);
        if (r >= _.divisor) {
            q += 1;
            r -= _.divisor;
        }
        return DivRemU32 { q: q, r: r };
    }
}

/// `Reducer<u32>` wrapper around `Normalized2by1DivisorU32`.
pub struct PreMulInv2by1U32 {
    div: Normalized2by1DivisorU32;
    shift: u32;

    pub static fn new(d_in: u32): PreMulInv2by1U32 {
        const sh: u32 = @as(u32, @clz(d_in));
        const norm = if (sh == 0) d_in else (d_in << @as(u5, @intCast(sh)));
        return PreMulInv2by1U32 {
            div: Normalized2by1DivisorU32.new(norm),
            shift: sh,
        };
    }

    pub fn divider(): Normalized2by1DivisorU32 { return _.div; }
    pub fn shiftAmt(): u32 { return _.shift; }
    pub fn divisor(): u32 { return _.div.divisor; }

    pub fn transform(target: u32): u32 {
        if (_.shift == 0) { return _.div.divRem1by1(target).r; }
        return _.div.divRem2by1(extendU32(target) << @as(u6, @intCast(_.shift))).r;
    }
    pub fn check(target: u32): bool {
        return target < _.div.divisor && (target & onesU32(_.shift)) == 0;
    }
    pub fn residue(target: u32): u32 {
        return if (_.shift == 0) target else (target >> @as(u5, @intCast(_.shift)));
    }
    pub fn modulus(): u32 {
        return if (_.shift == 0) _.div.divisor else (_.div.divisor >> @as(u5, @intCast(_.shift)));
    }
    pub fn isZero(target: u32): bool { return target == 0; }
    pub fn add(lhs: u32, rhs: u32): u32 { return vanillaAddU32(_.div.divisor, lhs, rhs); }
    pub fn dbl(target: u32): u32 { return vanillaDblU32(_.div.divisor, target); }
    pub fn sub(lhs: u32, rhs: u32): u32 { return vanillaSubU32(_.div.divisor, lhs, rhs); }
    pub fn neg(target: u32): u32 { return vanillaNegU32(_.div.divisor, target); }
    pub fn inv(target: u32): u32? {
        const v = invmU32(_.residue(target), _.modulus()) ?? return null;
        return if (_.shift == 0) v else (v << @as(u5, @intCast(_.shift)));
    }
    pub fn mul(lhs: u32, rhs: u32): u32 {
        const l_unshifted = if (_.shift == 0) lhs else (lhs >> @as(u5, @intCast(_.shift)));
        return _.div.divRem2by1(wmulU32(l_unshifted, rhs)).r;
    }
    pub fn sqr(target: u32): u32 {
        const sq = wsqrU32(target);
        const shifted = if (_.shift == 0) sq else (sq >> @as(u6, @intCast(_.shift)));
        return _.div.divRem2by1(shifted).r;
    }
    pub fn pow(base: u32, exp_in: u32): u32 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Normalized 2-by-1 divisor for `u64` (top bit of `divisor` must be 1).
pub struct Normalized2by1DivisorU64 {
    divisor: u64;
    m: u64;

    pub static fn invertWord(divisor: u64): u64 {
        return splitU64((~@as(u128, 0)) / extendU64(divisor)).lo;
    }

    pub static fn new(d_in: u64): Normalized2by1DivisorU64 {
        return Normalized2by1DivisorU64 {
            divisor: d_in,
            m: Normalized2by1DivisorU64.invertWord(d_in),
        };
    }

    pub fn divRem1by1(a: u64): DivRemU64 {
        if (a < _.divisor) { return DivRemU64 { q: 0, r: a }; }
        return DivRemU64 { q: 1, r: a - _.divisor };
    }

    pub fn divRem2by1(a: u128): DivRemU64 {
        const asp = splitU64(a);
        const qsp = splitU64(wmulU64(_.m, asp.hi) +% a);
        let q = qsp.hi +% 1;
        let r = asp.lo -% (q *% _.divisor);
        const decrease = splitU64(extendU64(qsp.lo) -% extendU64(r)).hi;
        q = q +% decrease;
        r = r +% (decrease & _.divisor);
        if (r >= _.divisor) {
            q += 1;
            r -= _.divisor;
        }
        return DivRemU64 { q: q, r: r };
    }
}

/// `Reducer<u64>` wrapper around `Normalized2by1DivisorU64`.
pub struct PreMulInv2by1U64 {
    div: Normalized2by1DivisorU64;
    shift: u32;

    pub static fn new(d_in: u64): PreMulInv2by1U64 {
        const sh: u32 = @as(u32, @clz(d_in));
        const norm = if (sh == 0) d_in else (d_in << @as(u6, @intCast(sh)));
        return PreMulInv2by1U64 {
            div: Normalized2by1DivisorU64.new(norm),
            shift: sh,
        };
    }

    pub fn divider(): Normalized2by1DivisorU64 { return _.div; }
    pub fn shiftAmt(): u32 { return _.shift; }
    pub fn divisor(): u64 { return _.div.divisor; }

    pub fn transform(target: u64): u64 {
        if (_.shift == 0) { return _.div.divRem1by1(target).r; }
        return _.div.divRem2by1(extendU64(target) << @as(u7, @intCast(_.shift))).r;
    }
    pub fn check(target: u64): bool {
        return target < _.div.divisor && (target & onesU64(_.shift)) == 0;
    }
    pub fn residue(target: u64): u64 {
        return if (_.shift == 0) target else (target >> @as(u6, @intCast(_.shift)));
    }
    pub fn modulus(): u64 {
        return if (_.shift == 0) _.div.divisor else (_.div.divisor >> @as(u6, @intCast(_.shift)));
    }
    pub fn isZero(target: u64): bool { return target == 0; }
    pub fn add(lhs: u64, rhs: u64): u64 { return vanillaAddU64(_.div.divisor, lhs, rhs); }
    pub fn dbl(target: u64): u64 { return vanillaDblU64(_.div.divisor, target); }
    pub fn sub(lhs: u64, rhs: u64): u64 { return vanillaSubU64(_.div.divisor, lhs, rhs); }
    pub fn neg(target: u64): u64 { return vanillaNegU64(_.div.divisor, target); }
    pub fn inv(target: u64): u64? {
        const v = invmU64(_.residue(target), _.modulus()) ?? return null;
        return if (_.shift == 0) v else (v << @as(u6, @intCast(_.shift)));
    }
    pub fn mul(lhs: u64, rhs: u64): u64 {
        const l_unshifted = if (_.shift == 0) lhs else (lhs >> @as(u6, @intCast(_.shift)));
        return _.div.divRem2by1(wmulU64(l_unshifted, rhs)).r;
    }
    pub fn sqr(target: u64): u64 {
        const sq = wsqrU64(target);
        const shifted = if (_.shift == 0) sq else (sq >> @as(u7, @intCast(_.shift)));
        return _.div.divRem2by1(shifted).r;
    }
    pub fn pow(base: u64, exp_in: u64): u64 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

// ============================================================================
// Normalized3by2Divisor & PreMulInv3by2: Möller-Granlund Algorithm 5 & 6
// ============================================================================

/// Divide a 3-word (`u32`, `u64`) by a normalized `u64` divisor.
pub struct Normalized3by2DivisorU32 {
    divisor: u64;
    m: u32;

    pub static fn invertDoubleWord(divisor: u64): u32 {
        const dsp = splitU32(divisor);
        let v = Normalized2by1DivisorU32.invertWord(dsp.hi);
        const p_res = @addWithOverflow(dsp.hi *% v, dsp.lo);
        let p = p_res[0];
        if (p_res[1] != 0) {
            v -= 1;
            if (p >= dsp.hi) {
                v -= 1;
                p -= dsp.hi;
            }
            p = p -% dsp.hi;
        }
        const tsp = splitU32(extendU32(v) * extendU32(dsp.lo));
        const p2_res = @addWithOverflow(p, tsp.hi);
        if (p2_res[1] != 0) {
            v -= 1;
            if (mergeU32(tsp.lo, p2_res[0]) >= divisor) {
                v -= 1;
            }
        }
        return v;
    }

    pub static fn new(d_in: u64): Normalized3by2DivisorU32 {
        return Normalized3by2DivisorU32 {
            d_in: d_in,
            m: Normalized3by2DivisorU32.invertDoubleWord(d_in),
        };
    }

    pub fn divRem2by2(a: u64): DivRemU64 {
        if (a < _.divisor) { return DivRemU64 { q: 0, r: a }; }
        return DivRemU64 { q: 1, r: a - _.divisor };
    }

    pub fn divRem3by2(a_lo: u32, a_hi: u64): DivRem3by2U32 {
        const asp = splitU32(a_hi);
        const dsp = splitU32(_.divisor);
        const qsp = splitU32(wmulU32(_.m, asp.hi) +% a_hi);
        const r1_init = asp.lo -% (qsp.hi *% dsp.hi);
        const t = wmulU32(dsp.lo, qsp.hi);
        let r = (mergeU32(a_lo, r1_init) -% t) -% _.divisor;
        const r1 = splitU32(r).hi;
        const decrease = splitU32(extendU32(r1) -% extendU32(qsp.lo)).hi;
        let q1 = qsp.hi -% decrease;
        r = r +% (mergeU32(~decrease, ~decrease) & _.divisor);
        if (r >= _.divisor) {
            q1 += 1;
            r -= _.divisor;
        }
        return DivRem3by2U32 { q: q1, r: r };
    }

    pub fn divRem4by2(a_lo: u64, a_hi: u64): DivRemU64 {
        const sp = splitU32(a_lo);
        const r1 = _.divRem3by2(sp.hi, a_hi);
        const r0 = _.divRem3by2(sp.lo, r1.r);
        return DivRemU64 { q: mergeU32(r0.q, r1.q), r: r0.r };
    }
}

/// Divide a 3-word (`u64`, `u128`) by a normalized `u128` divisor.
pub struct Normalized3by2DivisorU64 {
    divisor: u128;
    m: u64;

    pub static fn invertDoubleWord(divisor: u128): u64 {
        const dsp = splitU64(divisor);
        let v = Normalized2by1DivisorU64.invertWord(dsp.hi);
        const p_res = @addWithOverflow(dsp.hi *% v, dsp.lo);
        let p = p_res[0];
        if (p_res[1] != 0) {
            v -= 1;
            if (p >= dsp.hi) {
                v -= 1;
                p -= dsp.hi;
            }
            p = p -% dsp.hi;
        }
        const tsp = splitU64(extendU64(v) * extendU64(dsp.lo));
        const p2_res = @addWithOverflow(p, tsp.hi);
        if (p2_res[1] != 0) {
            v -= 1;
            if (mergeU64(tsp.lo, p2_res[0]) >= divisor) {
                v -= 1;
            }
        }
        return v;
    }

    pub static fn new(d_in: u128): Normalized3by2DivisorU64 {
        return Normalized3by2DivisorU64 {
            d_in: d_in,
            m: Normalized3by2DivisorU64.invertDoubleWord(d_in),
        };
    }

    pub fn divRem2by2(a: u128): DivRemU128 {
        if (a < _.divisor) { return DivRemU128 { q: 0, r: a }; }
        return DivRemU128 { q: 1, r: a - _.divisor };
    }

    pub fn divRem3by2(a_lo: u64, a_hi: u128): DivRem3by2U64 {
        const asp = splitU64(a_hi);
        const dsp = splitU64(_.divisor);
        const qsp = splitU64(wmulU64(_.m, asp.hi) +% a_hi);
        const r1_init = asp.lo -% (qsp.hi *% dsp.hi);
        const t = wmulU64(dsp.lo, qsp.hi);
        let r = (mergeU64(a_lo, r1_init) -% t) -% _.divisor;
        const r1 = splitU64(r).hi;
        const decrease = splitU64(extendU64(r1) -% extendU64(qsp.lo)).hi;
        let q1 = qsp.hi -% decrease;
        r = r +% (mergeU64(~decrease, ~decrease) & _.divisor);
        if (r >= _.divisor) {
            q1 += 1;
            r -= _.divisor;
        }
        return DivRem3by2U64 { q: q1, r: r };
    }

    pub fn divRem4by2(a_lo: u128, a_hi: u128): DivRemU128 {
        const sp = splitU64(a_lo);
        const r1 = _.divRem3by2(sp.hi, a_hi);
        const r0 = _.divRem3by2(sp.lo, r1.r);
        return DivRemU128 { q: mergeU64(r0.q, r1.q), r: r0.r };
    }
}

/// `Reducer<u128>` wrapper around `Normalized3by2DivisorU64`.
pub struct PreMulInv3by2U128 {
    div: Normalized3by2DivisorU64;
    shift: u32;

    pub static fn new(d_in: u128): PreMulInv3by2U128 {
        const sh: u32 = @as(u32, @clz(d_in));
        const norm = if (sh == 0) d_in else (d_in << @as(u7, @intCast(sh)));
        return PreMulInv3by2U128 {
            div: Normalized3by2DivisorU64.new(norm),
            shift: sh,
        };
    }

    pub fn divider(): Normalized3by2DivisorU64 { return _.div; }
    pub fn shiftAmt(): u32 { return _.shift; }
    pub fn divisor(): u128 { return _.div.divisor; }

    pub fn transform(target: u128): u128 {
        if (_.shift == 0) { return _.div.divRem2by2(target).r; }
        const sp = splitU64(target);
        const lo_sh = splitU64(extendU64(sp.lo) << @as(u7, @intCast(_.shift)));
        const n12 = (extendU64(sp.hi) << @as(u7, @intCast(_.shift))) | extendU64(lo_sh.hi);
        return _.div.divRem3by2(lo_sh.lo, n12).r;
    }
    pub fn check(target: u128): bool {
        return target < _.div.divisor && (splitU64(target).lo & onesU64(_.shift)) == 0;
    }
    pub fn residue(target: u128): u128 {
        return if (_.shift == 0) target else (target >> @as(u7, @intCast(_.shift)));
    }
    pub fn modulus(): u128 {
        return if (_.shift == 0) _.div.divisor else (_.div.divisor >> @as(u7, @intCast(_.shift)));
    }
    pub fn isZero(target: u128): bool { return target == 0; }
    pub fn add(lhs: u128, rhs: u128): u128 { return vanillaAddU128(_.div.divisor, lhs, rhs); }
    pub fn dbl(target: u128): u128 { return vanillaDblU128(_.div.divisor, target); }
    pub fn sub(lhs: u128, rhs: u128): u128 { return vanillaSubU128(_.div.divisor, lhs, rhs); }
    pub fn neg(target: u128): u128 { return vanillaNegU128(_.div.divisor, target); }
    pub fn inv(target: u128): u128? {
        const v = invmU128(_.residue(target), _.modulus()) ?? return null;
        return if (_.shift == 0) v else (v << @as(u7, @intCast(_.shift)));
    }
    pub fn mul(lhs: u128, rhs: u128): u128 {
        const l_unshifted = if (_.shift == 0) lhs else (lhs >> @as(u7, @intCast(_.shift)));
        const prod = wmulU128(l_unshifted, rhs);
        return _.div.divRem4by2(prod.lo, prod.hi).r;
    }
    pub fn sqr(target: u128): u128 {
        const prod = wsqrU128(target).shrU32(_.shift);
        return _.div.divRem4by2(prod.lo, prod.hi).r;
    }
    pub fn pow(base: u128, exp_in: u128): u128 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

// ============================================================================
// Normalized2by1Divisor & PreMulInv2by1 for u8 and u16
// ============================================================================

/// Normalized 2-by-1 divisor for `u8` (top bit of `divisor` must be 1).
pub struct Normalized2by1DivisorU8 {
    divisor: u8;
    m: u8;

    pub static fn invertWord(divisor: u8): u8 {
        return splitU8(@as(u16, 0xFFFF) / extendU8(divisor)).lo;
    }

    pub static fn new(d_in: u8): Normalized2by1DivisorU8 {
        return Normalized2by1DivisorU8 {
            d_in: d_in,
            m: Normalized2by1DivisorU8.invertWord(d_in),
        };
    }

    pub fn divRem1by1(a: u8): DivRemU8 {
        if (a < _.divisor) { return DivRemU8 { q: 0, r: a }; }
        return DivRemU8 { q: 1, r: a - _.divisor };
    }

    pub fn divRem2by1(a: u16): DivRemU8 {
        const asp = splitU8(a);
        const qsp = splitU8(wmulU8(_.m, asp.hi) +% a);
        let q = qsp.hi +% 1;
        let r = asp.lo -% (q *% _.divisor);
        const decrease = splitU8(extendU8(qsp.lo) -% extendU8(r)).hi;
        q = q +% decrease;
        r = r +% (decrease & _.divisor);
        if (r >= _.divisor) {
            q += 1;
            r -= _.divisor;
        }
        return DivRemU8 { q: q, r: r };
    }
}

/// `Reducer<u8>` wrapper around `Normalized2by1DivisorU8`.
pub struct PreMulInv2by1U8 {
    div: Normalized2by1DivisorU8;
    shift: u32;

    pub static fn new(d_in: u8): PreMulInv2by1U8 {
        const sh: u32 = @as(u32, @clz(d_in));
        const norm = if (sh == 0) d_in else (d_in << @as(u3, @intCast(sh)));
        return PreMulInv2by1U8 {
            div: Normalized2by1DivisorU8.new(norm),
            shift: sh,
        };
    }

    pub fn divider(): Normalized2by1DivisorU8 { return _.div; }
    pub fn shiftAmt(): u32 { return _.shift; }
    pub fn divisor(): u8 { return _.div.divisor; }

    pub fn transform(target: u8): u8 {
        if (_.shift == 0) { return _.div.divRem1by1(target).r; }
        return _.div.divRem2by1(extendU8(target) << @as(u4, @intCast(_.shift))).r;
    }
    pub fn check(target: u8): bool {
        return target < _.div.divisor && (target & onesU8(_.shift)) == 0;
    }
    pub fn residue(target: u8): u8 {
        return if (_.shift == 0) target else (target >> @as(u3, @intCast(_.shift)));
    }
    pub fn modulus(): u8 {
        return if (_.shift == 0) _.div.divisor else (_.div.divisor >> @as(u3, @intCast(_.shift)));
    }
    pub fn isZero(target: u8): bool { return target == 0; }
    pub fn add(lhs: u8, rhs: u8): u8 { return vanillaAddU8(_.div.divisor, lhs, rhs); }
    pub fn dbl(target: u8): u8 { return vanillaDblU8(_.div.divisor, target); }
    pub fn sub(lhs: u8, rhs: u8): u8 { return vanillaSubU8(_.div.divisor, lhs, rhs); }
    pub fn neg(target: u8): u8 { return vanillaNegU8(_.div.divisor, target); }
    pub fn inv(target: u8): u8? {
        const v = invmU8(_.residue(target), _.modulus()) ?? return null;
        return if (_.shift == 0) v else (v << @as(u3, @intCast(_.shift)));
    }
    pub fn mul(lhs: u8, rhs: u8): u8 {
        const l_unshifted = if (_.shift == 0) lhs else (lhs >> @as(u3, @intCast(_.shift)));
        return _.div.divRem2by1(wmulU8(l_unshifted, rhs)).r;
    }
    pub fn sqr(target: u8): u8 {
        const sq = wsqrU8(target);
        const shifted = if (_.shift == 0) sq else (sq >> @as(u4, @intCast(_.shift)));
        return _.div.divRem2by1(shifted).r;
    }
    pub fn pow(base: u8, exp_in: u8): u8 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

/// Normalized 2-by-1 divisor for `u16` (top bit of `divisor` must be 1).
pub struct Normalized2by1DivisorU16 {
    divisor: u16;
    m: u16;

    pub static fn invertWord(divisor: u16): u16 {
        return splitU16(@as(u32, 0xFFFF_FFFF) / extendU16(divisor)).lo;
    }

    pub static fn new(d_in: u16): Normalized2by1DivisorU16 {
        return Normalized2by1DivisorU16 {
            d_in: d_in,
            m: Normalized2by1DivisorU16.invertWord(d_in),
        };
    }

    pub fn divRem1by1(a: u16): DivRemU16 {
        if (a < _.divisor) { return DivRemU16 { q: 0, r: a }; }
        return DivRemU16 { q: 1, r: a - _.divisor };
    }

    pub fn divRem2by1(a: u32): DivRemU16 {
        const asp = splitU16(a);
        const qsp = splitU16(wmulU16(_.m, asp.hi) +% a);
        let q = qsp.hi +% 1;
        let r = asp.lo -% (q *% _.divisor);
        const decrease = splitU16(extendU16(qsp.lo) -% extendU16(r)).hi;
        q = q +% decrease;
        r = r +% (decrease & _.divisor);
        if (r >= _.divisor) {
            q += 1;
            r -= _.divisor;
        }
        return DivRemU16 { q: q, r: r };
    }
}

/// `Reducer<u16>` wrapper around `Normalized2by1DivisorU16`.
pub struct PreMulInv2by1U16 {
    div: Normalized2by1DivisorU16;
    shift: u32;

    pub static fn new(d_in: u16): PreMulInv2by1U16 {
        const sh: u32 = @as(u32, @clz(d_in));
        const norm = if (sh == 0) d_in else (d_in << @as(u4, @intCast(sh)));
        return PreMulInv2by1U16 {
            div: Normalized2by1DivisorU16.new(norm),
            shift: sh,
        };
    }

    pub fn divider(): Normalized2by1DivisorU16 { return _.div; }
    pub fn shiftAmt(): u32 { return _.shift; }
    pub fn divisor(): u16 { return _.div.divisor; }

    pub fn transform(target: u16): u16 {
        if (_.shift == 0) { return _.div.divRem1by1(target).r; }
        return _.div.divRem2by1(extendU16(target) << @as(u5, @intCast(_.shift))).r;
    }
    pub fn check(target: u16): bool {
        return target < _.div.divisor && (target & onesU16(_.shift)) == 0;
    }
    pub fn residue(target: u16): u16 {
        return if (_.shift == 0) target else (target >> @as(u4, @intCast(_.shift)));
    }
    pub fn modulus(): u16 {
        return if (_.shift == 0) _.div.divisor else (_.div.divisor >> @as(u4, @intCast(_.shift)));
    }
    pub fn isZero(target: u16): bool { return target == 0; }
    pub fn add(lhs: u16, rhs: u16): u16 { return vanillaAddU16(_.div.divisor, lhs, rhs); }
    pub fn dbl(target: u16): u16 { return vanillaDblU16(_.div.divisor, target); }
    pub fn sub(lhs: u16, rhs: u16): u16 { return vanillaSubU16(_.div.divisor, lhs, rhs); }
    pub fn neg(target: u16): u16 { return vanillaNegU16(_.div.divisor, target); }
    pub fn inv(target: u16): u16? {
        const v = invmU16(_.residue(target), _.modulus()) ?? return null;
        return if (_.shift == 0) v else (v << @as(u4, @intCast(_.shift)));
    }
    pub fn mul(lhs: u16, rhs: u16): u16 {
        const l_unshifted = if (_.shift == 0) lhs else (lhs >> @as(u4, @intCast(_.shift)));
        return _.div.divRem2by1(wmulU16(l_unshifted, rhs)).r;
    }
    pub fn sqr(target: u16): u16 {
        const sq = wsqrU16(target);
        const shifted = if (_.shift == 0) sq else (sq >> @as(u5, @intCast(_.shift)));
        return _.div.divRem2by1(shifted).r;
    }
    pub fn pow(base: u16, exp_in: u16): u16 {
        if (exp_in == 1) { return base; }
        if (exp_in == 2) { return _.sqr(base); }
        let multi = base;
        let exp = exp_in;
        let result = _.transform(1);
        while (exp > 0) {
            if ((exp & 1) != 0) { result = _.mul(result, multi); }
            multi = _.sqr(multi);
            exp >>= 1;
        }
        return result;
    }
}

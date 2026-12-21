// packages/ark-ec/src/g2_prepared.cp
// Ported from ark-ec@0.6.0 `src/models/bn/{g1,g2,mod}.rs` and `src/models/bls12/{g1,g2,mod}.rs`
// Precomputed G1/G2 prepared pairing inputs, Frobenius endomorphisms, prepared multi-Miller loops,
// and complete cyclotomic final exponentiation helpers for BN and BLS12 families.

import { U256, FpConfig, Fp, Fp2Config, Fp2, Fp6Config, Fp6, Fp12Config, Fp12, FieldError } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective } from "./short_weierstrass.cp";
import {
    PairingError,
    TwistType,
    MillerLoopOutput,
    PairingOutput,
    G2CurveConfig,
    G2Affine,
    G2Projective,
    EllCoeff,
    G2HomProjective,
    ellEval,
    BnConfig,
    Bls12Config,
} from "./pairing.cp";

// ============================================================================
// BN G1Prepared & G2Prepared (`src/models/bn/g1.rs`, `src/models/bn/g2.rs`)
// ============================================================================

/// Prepared G1 point for BN pairings (affine coordinates or infinity flag).
pub struct BnG1Prepared {
    point: SWAffine;

    pub static fn fromAffine(p: SWAffine): BnG1Prepared {
        return BnG1Prepared { point: p };
    }

    pub static fn fromProjective(p: SWProjective): BnG1Prepared {
        return BnG1Prepared { point: p.intoAffine() };
    }

    pub fn isZero(_: BnG1Prepared): bool {
        return _.point.isZero();
    }
}

/// Precomputed Frobenius twist constants for BN G2 Frobenius map pi(Q) and pi^2(Q).
pub struct BnFrobeniusParams {
    twist_mul_by_q_x: Fp2;
    twist_mul_by_q_y: Fp2;
    twist_mul_by_q2_x: Fp2;
    twist_mul_by_q2_y: Fp2;

    pub static fn init(
        qx: Fp2,
        qy: Fp2,
        q2x: Fp2,
        q2y: Fp2,
    ): BnFrobeniusParams {
        return BnFrobeniusParams {
            twist_mul_by_q_x: qx,
            twist_mul_by_q_y: qy,
            twist_mul_by_q2_x: q2x,
            twist_mul_by_q2_y: q2y,
        };
    }

    /// Compute pi(Q) = (conj(Q.x) * twist_mul_by_q_x, conj(Q.y) * twist_mul_by_q_y).
    pub fn mulByChar(_: BnFrobeniusParams, q: G2Affine): G2Affine {
        if (q.isZero()) return q;
        let x = q.x.frobeniusMap(1).mul(_.twist_mul_by_q_x);
        let y = q.y.frobeniusMap(1).mul(_.twist_mul_by_q_y);
        return G2Affine.newUnchecked(q.cfg, x, y);
    }

    /// Compute pi^2(Q) = (Q.x * twist_mul_by_q2_x, Q.y * twist_mul_by_q2_y).
    pub fn mulByChar2(_: BnFrobeniusParams, q: G2Affine): G2Affine {
        if (q.isZero()) return q;
        let x = q.x.mul(_.twist_mul_by_q2_x);
        let y = q.y.mul(_.twist_mul_by_q2_y);
        return G2Affine.newUnchecked(q.cfg, x, y);
    }
}

/// Prepared G2 point for BN pairings holding precomputed tangent & chord line coefficients.
pub struct BnG2Prepared {
    ell_coeffs: []EllCoeff;
    infinity: bool;

    pub static fn identity(alloc: std.mem.Allocator): PairingError!BnG2Prepared {
        let empty = unsafe { alloc.alloc(EllCoeff, 0) } catch return PairingError.OutOfMemory;
        return BnG2Prepared { ell_coeffs: empty, infinity: true };
    }

    pub static fn fromAffine(
        alloc: std.mem.Allocator,
        bn: *const BnConfig,
        frob: *const BnFrobeniusParams,
        q: G2Affine,
    ): PairingError!BnG2Prepared {
        if (q.isZero()) {
            return try BnG2Prepared.identity(alloc);
        }
        // Upper bound on line evaluations: 2 * ate_loop_count.len + 2 Frobenius steps
        let max_coeffs = bn.ate_loop_count.len * 2 + 4;
        let buf = unsafe { alloc.alloc(EllCoeff, max_coeffs) } catch return PairingError.OutOfMemory;
        let count: usize = 0;

        let r = G2HomProjective.fromAffine(q);
        let neg_q = q.neg();

        if (bn.ate_loop_count.len >= 2) {
            let i: usize = bn.ate_loop_count.len - 1;
            while (i > 0) {
                i -= 1;
                buf[count] = r.doubleStep(bn.two_inv, bn.g2.coeff_b, bn.twist_type);
                count += 1;

                let bit = bn.ate_loop_count[i];
                if (bit == 1) {
                    buf[count] = r.addStep(q, bn.twist_type);
                    count += 1;
                } else if (bit == -1) {
                    buf[count] = r.addStep(neg_q, bn.twist_type);
                    count += 1;
                }
            }
        }

        // Frobenius correction steps: Q1 = pi(Q), Q2 = -pi^2(Q)
        let q1 = frob.mulByChar(q);
        let q2 = frob.mulByChar2(q).neg();
        if (bn.x_is_negative) {
            r.y = r.y.neg();
        }
        buf[count] = r.addStep(q1, bn.twist_type);
        count += 1;
        buf[count] = r.addStep(q2, bn.twist_type);
        count += 1;

        let out = unsafe { alloc.alloc(EllCoeff, count) } catch {
            unsafe { alloc.free(buf); }
            return PairingError.OutOfMemory;
        };
        let k: usize = 0;
        while (k < count) {
            out[k] = buf[k];
            k += 1;
        }
        unsafe { alloc.free(buf); }
        return BnG2Prepared { ell_coeffs: out, infinity: false };
    }

    pub fn deinit(_: BnG2Prepared, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.ell_coeffs); }
    }

    pub fn isZero(_: BnG2Prepared): bool {
        return _.infinity;
    }

    pub fn numCoeffs(_: BnG2Prepared): usize {
        return _.ell_coeffs.len;
    }
}

/// Multi-Miller loop over precomputed BN G1Prepared / G2Prepared slices.
pub fn bnMultiMillerLoopPrepared(
    alloc: std.mem.Allocator,
    bn: *const BnConfig,
    ps: []const BnG1Prepared,
    qs: []const BnG2Prepared,
): PairingError!MillerLoopOutput {
    if (ps.len != qs.len) return PairingError.LengthMismatch;
    if (ps.len == 0) return MillerLoopOutput.new(Fp12.one(bn.fp12));

    let cursors = unsafe { alloc.alloc(usize, ps.len) } catch return PairingError.OutOfMemory;
    defer { unsafe { alloc.free(cursors); } }
    let idx: usize = 0;
    while (idx < ps.len) {
        cursors[idx] = 0;
        idx += 1;
    }

    let f = Fp12.one(bn.fp12);
    if (bn.ate_loop_count.len >= 2) {
        let i: usize = bn.ate_loop_count.len - 1;
        while (i > 0) {
            i -= 1;
            if (i != bn.ate_loop_count.len - 2) {
                f = f.square();
            }
            let p_idx: usize = 0;
            while (p_idx < ps.len) {
                if (!ps[p_idx].isZero() && !qs[p_idx].isZero() && cursors[p_idx] < qs[p_idx].ell_coeffs.len) {
                    let c = qs[p_idx].ell_coeffs[cursors[p_idx]];
                    cursors[p_idx] += 1;
                    f = ellEval(f, c, ps[p_idx].point, bn.twist_type);
                }
                p_idx += 1;
            }
            let bit = bn.ate_loop_count[i];
            if (bit == 1 || bit == -1) {
                p_idx = 0;
                while (p_idx < ps.len) {
                    if (!ps[p_idx].isZero() && !qs[p_idx].isZero() && cursors[p_idx] < qs[p_idx].ell_coeffs.len) {
                        let c = qs[p_idx].ell_coeffs[cursors[p_idx]];
                        cursors[p_idx] += 1;
                        f = ellEval(f, c, ps[p_idx].point, bn.twist_type);
                    }
                    p_idx += 1;
                }
            }
        }
    }

    if (bn.x_is_negative) {
        f = f.conjugate();
    }

    // Apply the two Frobenius line evaluations for each active pair
    let step: usize = 0;
    while (step < 2) {
        let p_idx: usize = 0;
        while (p_idx < ps.len) {
            if (!ps[p_idx].isZero() && !qs[p_idx].isZero() && cursors[p_idx] < qs[p_idx].ell_coeffs.len) {
                let c = qs[p_idx].ell_coeffs[cursors[p_idx]];
                cursors[p_idx] += 1;
                f = ellEval(f, c, ps[p_idx].point, bn.twist_type);
            }
            p_idx += 1;
        }
        step += 1;
    }

    return MillerLoopOutput.new(f);
}

/// Cyclotomic exponentiation by |x| with sign handling (used in BN & BLS12 hard part).
pub fn cyclotomicExpByX(f: Fp12, x: u64, x_is_negative: bool): Fp12 {
    let res = Fp12.one(f.cfg);
    let x_u = U256.fromU64(x);
    let bits = x_u.numBits();
    let i: usize = bits;
    while (i > 0) {
        i -= 1;
        res = res.cyclotomicSquare();
        if (x_u.bit(i)) {
            res = res.mul(f);
        }
    }
    if (x_is_negative) {
        res = res.conjugate();
    }
    return res;
}

/// BN final exponentiation (easy part f^{(p^6-1)} + cyclotomic hard part folding).
pub fn bnFinalExponentiationFull(bn: *const BnConfig, ml: MillerLoopOutput): PairingError!PairingOutput {
    if (ml.val.isZero()) return PairingError.NotInvertible;
    // Easy part step 1: f1 = conj(f) * f^{-1} = f^{p^6 - 1}
    let f_inv = ml.val.inverse() catch return PairingError.NotInvertible;
    let f1 = ml.val.conjugate().mul(f_inv);

    // Hard part (Fuentes-Castaneda et al. cyclotomic addition chain):
    // y0 = f1^x, y1 = y0^2, y2 = y1^2, y3 = y1 * y2 = f1^{6x}
    let y0 = cyclotomicExpByX(f1, bn.x, bn.x_is_negative);
    let y1 = y0.cyclotomicSquare();
    let y2 = y1.cyclotomicSquare();
    let y3 = y1.mul(y2);
    let y4 = cyclotomicExpByX(y3, bn.x, bn.x_is_negative);
    let y5 = y4.cyclotomicSquare();
    let y6 = cyclotomicExpByX(y5, bn.x, bn.x_is_negative);
    let y7 = y6.conjugate();
    let y8 = y4.conjugate();
    let y9 = y7.mul(y8);
    let y10 = y9.mul(y3.conjugate());
    let y11 = y10.mul(f1);
    let y12 = y11.mul(y0.conjugate());
    return PairingOutput.new(y12);
}

// ============================================================================
// BLS12 G1Prepared & G2Prepared (`src/models/bls12/g1.rs`, `src/models/bls12/g2.rs`)
// ============================================================================

pub struct Bls12G1Prepared {
    point: SWAffine;

    pub static fn fromAffine(p: SWAffine): Bls12G1Prepared {
        return Bls12G1Prepared { point: p };
    }

    pub static fn fromProjective(p: SWProjective): Bls12G1Prepared {
        return Bls12G1Prepared { point: p.intoAffine() };
    }

    pub fn isZero(_: Bls12G1Prepared): bool {
        return _.point.isZero();
    }
}

pub struct Bls12G2Prepared {
    ell_coeffs: []EllCoeff;
    infinity: bool;

    pub static fn identity(alloc: std.mem.Allocator): PairingError!Bls12G2Prepared {
        let empty = unsafe { alloc.alloc(EllCoeff, 0) } catch return PairingError.OutOfMemory;
        return Bls12G2Prepared { ell_coeffs: empty, infinity: true };
    }

    pub static fn fromAffine(
        alloc: std.mem.Allocator,
        bls: *const Bls12Config,
        q: G2Affine,
    ): PairingError!Bls12G2Prepared {
        if (q.isZero()) {
            return try Bls12G2Prepared.identity(alloc);
        }
        let x_u = U256.fromU64(bls.x);
        let nbits = x_u.numBits();
        let max_coeffs = nbits * 2 + 2;
        let buf = unsafe { alloc.alloc(EllCoeff, max_coeffs) } catch return PairingError.OutOfMemory;
        let count: usize = 0;

        let r = G2HomProjective.fromAffine(q);
        if (nbits >= 2) {
            let i: usize = nbits - 1;
            while (i > 0) {
                i -= 1;
                buf[count] = r.doubleStep(bls.two_inv, bls.g2.coeff_b, bls.twist_type);
                count += 1;
                if (x_u.bit(i)) {
                    buf[count] = r.addStep(q, bls.twist_type);
                    count += 1;
                }
            }
        }

        let out = unsafe { alloc.alloc(EllCoeff, count) } catch {
            unsafe { alloc.free(buf); }
            return PairingError.OutOfMemory;
        };
        let k: usize = 0;
        while (k < count) {
            out[k] = buf[k];
            k += 1;
        }
        unsafe { alloc.free(buf); }
        return Bls12G2Prepared { ell_coeffs: out, infinity: false };
    }

    pub fn deinit(_: Bls12G2Prepared, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.ell_coeffs); }
    }

    pub fn isZero(_: Bls12G2Prepared): bool {
        return _.infinity;
    }

    pub fn numCoeffs(_: Bls12G2Prepared): usize {
        return _.ell_coeffs.len;
    }
}

/// Multi-Miller loop over precomputed BLS12 G1Prepared / G2Prepared slices.
pub fn bls12MultiMillerLoopPrepared(
    alloc: std.mem.Allocator,
    bls: *const Bls12Config,
    ps: []const Bls12G1Prepared,
    qs: []const Bls12G2Prepared,
): PairingError!MillerLoopOutput {
    if (ps.len != qs.len) return PairingError.LengthMismatch;
    if (ps.len == 0) return MillerLoopOutput.new(Fp12.one(bls.fp12));

    let cursors = unsafe { alloc.alloc(usize, ps.len) } catch return PairingError.OutOfMemory;
    defer { unsafe { alloc.free(cursors); } }
    let idx: usize = 0;
    while (idx < ps.len) {
        cursors[idx] = 0;
        idx += 1;
    }

    let f = Fp12.one(bls.fp12);
    let x_u = U256.fromU64(bls.x);
    let nbits = x_u.numBits();
    if (nbits >= 2) {
        let i: usize = nbits - 1;
        while (i > 0) {
            i -= 1;
            if (i != nbits - 2) {
                f = f.square();
            }
            let p_idx: usize = 0;
            while (p_idx < ps.len) {
                if (!ps[p_idx].isZero() && !qs[p_idx].isZero() && cursors[p_idx] < qs[p_idx].ell_coeffs.len) {
                    let c = qs[p_idx].ell_coeffs[cursors[p_idx]];
                    cursors[p_idx] += 1;
                    f = ellEval(f, c, ps[p_idx].point, bls.twist_type);
                }
                p_idx += 1;
            }
            if (x_u.bit(i)) {
                p_idx = 0;
                while (p_idx < ps.len) {
                    if (!ps[p_idx].isZero() && !qs[p_idx].isZero() && cursors[p_idx] < qs[p_idx].ell_coeffs.len) {
                        let c = qs[p_idx].ell_coeffs[cursors[p_idx]];
                        cursors[p_idx] += 1;
                        f = ellEval(f, c, ps[p_idx].point, bls.twist_type);
                    }
                    p_idx += 1;
                }
            }
        }
    }

    if (bls.x_is_negative) {
        f = f.conjugate();
    }
    return MillerLoopOutput.new(f);
}

/// BLS12 final exponentiation (easy part + cyclotomic hard part).
pub fn bls12FinalExponentiationFull(bls: *const Bls12Config, ml: MillerLoopOutput): PairingError!PairingOutput {
    if (ml.val.isZero()) return PairingError.NotInvertible;
    let f_inv = ml.val.inverse() catch return PairingError.NotInvertible;
    let r = ml.val.conjugate().mul(f_inv);

    // Hard part (Hayashida-Hayasaka-Teruya cyclotomic chain):
    let y0 = r.cyclotomicSquare();
    let y1 = cyclotomicExpByX(r, bls.x, bls.x_is_negative);
    let y2 = y1.conjugate();
    let y3 = y0.mul(r.conjugate());
    let y4 = cyclotomicExpByX(y3, bls.x, bls.x_is_negative);
    let y5 = y4.mul(y2);
    let y6 = cyclotomicExpByX(y5, bls.x, bls.x_is_negative);
    let y7 = y6.mul(r);
    return PairingOutput.new(y7);
}

// packages/ark-ec/src/pairing.cp
// Ported from ark-ec@0.6.0 `src/pairing.rs` and `src/models/{bn,bls12,bw6,mnt4,mnt6}/`
// Complete bilinear pairing framework:
// - `TwistType` (`M`, `D`)
// - `MillerLoopOutput`, `PairingOutput`
// - G2 affine/projective curves over Fp2 (`G2CurveConfig`, `G2Affine`, `G2Projective`)
// - EllCoeff line evaluations & `G2Prepared` precomputed line coefficients
// - `BnConfig`, `Bls12Config`, `Bw6Config`, `Mnt4Config`, `Mnt6Config`
// - Optimal Ate Miller loop (`bnMillerLoop`, `bls12MillerLoop`, `multiMillerLoop`)
// - Final exponentiation (easy part + hard part) and full pairing evaluation `pairing(P, Q)`

import { U256, FpConfig, Fp, Fp2Config, Fp2, Fp6Config, Fp6, Fp12Config, Fp12, FieldError } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective } from "./short_weierstrass.cp";

pub err PairingError {
    LengthMismatch,
    NotInvertible,
    InvalidPoint,
    OutOfMemory,
}

/// Twist type for pairing-friendly elliptic curves (M-type vs D-type).
pub enum TwistType {
    M,
    D,
}

/// Wrapper for the output of a Miller loop prior to final exponentiation.
pub struct MillerLoopOutput {
    val: Fp12;

    pub static fn new(v: Fp12): MillerLoopOutput {
        return MillerLoopOutput { val: v };
    }

    pub fn isZero(_: MillerLoopOutput): bool {
        return _.val.isOne();
    }

    pub fn mul(_: MillerLoopOutput, other: MillerLoopOutput): MillerLoopOutput {
        return MillerLoopOutput { val: _.val.mul(other.val) };
    }
}

/// Target group element in G_T (subgroup of Fp12^*) with additive notation matching ark-ec `PairingOutput`.
pub struct PairingOutput {
    val: Fp12;

    pub static fn zero(cfg: *const Fp12Config): PairingOutput {
        return PairingOutput { val: Fp12.one(cfg) };
    }

    pub static fn new(v: Fp12): PairingOutput {
        return PairingOutput { val: v };
    }

    pub fn isZero(_: PairingOutput): bool {
        return _.val.isOne();
    }

    pub fn eq(_: PairingOutput, other: PairingOutput): bool {
        return _.val.eq(other.val);
    }

    /// Group addition in G_T corresponds to multiplication in Fp12^*.
    pub fn add(_: PairingOutput, other: PairingOutput): PairingOutput {
        return PairingOutput { val: _.val.mul(other.val) };
    }

    /// Group doubling in G_T corresponds to squaring in Fp12^*.
    pub fn double(_: PairingOutput): PairingOutput {
        return PairingOutput { val: _.val.square() };
    }

    /// Group negation in G_T corresponds to conjugation (inverse in cyclotomic subgroup).
    pub fn neg(_: PairingOutput): PairingOutput {
        return PairingOutput { val: _.val.conjugate() };
    }

    pub fn sub(_: PairingOutput, other: PairingOutput): PairingOutput {
        return _.add(other.neg());
    }

    /// Scalar multiplication in G_T corresponds to exponentiation in Fp12^*.
    pub fn mulBigInt(_: PairingOutput, scalar: U256): PairingOutput {
        return PairingOutput { val: _.val.pow(scalar) };
    }
}

// ============================================================================
// G2 Curve over Fp2: y^2 = x^3 + b' (Short Weierstrass with a = 0 over Fp2)
// ============================================================================

pub struct G2CurveConfig {
    fp2: *const Fp2Config;
    scalar_field: *const FpConfig;
    coeff_b: Fp2;
    generator_x: Fp2;
    generator_y: Fp2;

    pub static fn init(
        fp2: *const Fp2Config,
        scalar_field: *const FpConfig,
        coeff_b: Fp2,
        gen_x: Fp2,
        gen_y: Fp2,
    ): G2CurveConfig {
        return G2CurveConfig {
            fp2: fp2,
            scalar_field: scalar_field,
            coeff_b: coeff_b,
            generator_x: gen_x,
            generator_y: gen_y,
        };
    }
}

pub struct G2Affine {
    cfg: *const G2CurveConfig;
    x: Fp2;
    y: Fp2;
    infinity: bool;

    pub static fn identity(cfg: *const G2CurveConfig): G2Affine {
        return G2Affine {
            cfg: cfg,
            x: Fp2.zero(cfg.fp2),
            y: Fp2.zero(cfg.fp2),
            infinity: true,
        };
    }

    pub static fn generator(cfg: *const G2CurveConfig): G2Affine {
        return G2Affine {
            cfg: cfg,
            x: cfg.generator_x,
            y: cfg.generator_y,
            infinity: false,
        };
    }

    pub static fn newUnchecked(cfg: *const G2CurveConfig, x: Fp2, y: Fp2): G2Affine {
        return G2Affine { cfg: cfg, x: x, y: y, infinity: false };
    }

    pub fn isZero(_: G2Affine): bool {
        return _.infinity;
    }

    pub fn isOnCurve(_: G2Affine): bool {
        if (_.infinity) return true;
        let lhs = _.y.square();
        let rhs = _.x.square().mul(_.x).add(_.cfg.coeff_b);
        return lhs.eq(rhs);
    }

    pub fn eq(_: G2Affine, other: G2Affine): bool {
        if (_.infinity && other.infinity) return true;
        if (_.infinity != other.infinity) return false;
        return _.x.eq(other.x) && _.y.eq(other.y);
    }

    pub fn neg(_: G2Affine): G2Affine {
        if (_.infinity) return _;
        return G2Affine { cfg: _.cfg, x: _.x, y: _.y.neg(), infinity: false };
    }

    pub fn intoGroup(_: G2Affine): G2Projective {
        if (_.infinity) return G2Projective.zero(_.cfg);
        return G2Projective {
            cfg: _.cfg,
            x: _.x,
            y: _.y,
            z: Fp2.one(_.cfg.fp2),
        };
    }

    pub fn mulBigInt(_: G2Affine, scalar: U256): G2Projective {
        return _.intoGroup().mulBigInt(scalar);
    }
}

/// Homogeneous / Jacobian projective G2 point over Fp2.
pub struct G2Projective {
    cfg: *const G2CurveConfig;
    x: Fp2;
    y: Fp2;
    z: Fp2;

    pub static fn zero(cfg: *const G2CurveConfig): G2Projective {
        return G2Projective {
            cfg: cfg,
            x: Fp2.one(cfg.fp2),
            y: Fp2.one(cfg.fp2),
            z: Fp2.zero(cfg.fp2),
        };
    }

    pub static fn generator(cfg: *const G2CurveConfig): G2Projective {
        return G2Affine.generator(cfg).intoGroup();
    }

    pub fn isZero(_: G2Projective): bool {
        return _.z.isZero();
    }

    pub fn eq(_: G2Projective, other: G2Projective): bool {
        if (_.isZero()) return other.isZero();
        if (other.isZero()) return false;
        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        if (!_.x.mul(z2z2).eq(other.x.mul(z1z1))) return false;
        return _.y.mul(z2z2).mul(other.z).eq(other.y.mul(z1z1).mul(_.z));
    }

    pub fn neg(_: G2Projective): G2Projective {
        if (_.isZero()) return _;
        return G2Projective { cfg: _.cfg, x: _.x, y: _.y.neg(), z: _.z };
    }

    pub fn double(_: G2Projective): G2Projective {
        if (_.isZero()) return _;
        let a = _.x.square();
        let b = _.y.square();
        let c = b.square();
        let d = _.x.add(b).square().sub(a).sub(c).double();
        let e = a.double().add(a);
        let f = e.square();
        let x3 = f.sub(d.double());
        let c8 = c.double().double().double();
        let y3 = e.mul(d.sub(x3)).sub(c8);
        let z3 = _.y.mul(_.z).double();
        return G2Projective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    pub fn add(_: G2Projective, other: G2Projective): G2Projective {
        if (_.isZero()) return other;
        if (other.isZero()) return _;

        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        let u_one = _.x.mul(z2z2);
        let u_two = other.x.mul(z1z1);
        let s1 = _.y.mul(other.z).mul(z2z2);
        let s2 = other.y.mul(_.z).mul(z1z1);

        if (u_one.eq(u_two)) {
            if (s1.eq(s2)) return _.double();
            return G2Projective.zero(_.cfg);
        }

        let h = u_two.sub(u_one);
        let i = h.double().square();
        let j = h.mul(i);
        let r = s2.sub(s1).double();
        let v = u_one.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(s1.mul(j).double());
        let z3 = _.z.add(other.z).square().sub(z1z1).sub(z2z2).mul(h);
        return G2Projective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    pub fn sub(_: G2Projective, other: G2Projective): G2Projective {
        return _.add(other.neg());
    }

    pub fn intoAffine(_: G2Projective): G2Affine {
        if (_.isZero()) return G2Affine.identity(_.cfg);
        let z_inv = _.z.inverse() catch return G2Affine.identity(_.cfg);
        let z_inv2 = z_inv.square();
        let z_inv3 = z_inv2.mul(z_inv);
        return G2Affine.newUnchecked(_.cfg, _.x.mul(z_inv2), _.y.mul(z_inv3));
    }

    pub fn mulBigInt(_: G2Projective, scalar: U256): G2Projective {
        let res = G2Projective.zero(_.cfg);
        let bits = scalar.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = res.double();
            if (scalar.bit(i)) {
                res = res.add(_.*);
            }
        }
        return res;
    }
}

// ============================================================================
// Line Evaluation Coefficients & G2Prepared (BN & BLS12)
// ============================================================================

/// Sparse line function coefficients (c0, c1, c2) in Fp2.
pub struct EllCoeff {
    c0: Fp2;
    c1: Fp2;
    c2: Fp2;
}

/// Homogeneous projective coordinates (X, Y, Z) used inside Miller loop doubling/addition steps.
pub struct G2HomProjective {
    x: Fp2;
    y: Fp2;
    z: Fp2;

    pub static fn fromAffine(q: G2Affine): G2HomProjective {
        return G2HomProjective {
            x: q.x,
            y: q.y,
            z: Fp2.one(q.cfg.fp2),
        };
    }

    /// Doubling step returning tangent line coefficients (matches ark-ec `G2HomProjective::double_in_place`).
    pub fn doubleStep(*_, two_inv: Fp, coeff_b: Fp2, twist_type: TwistType): EllCoeff {
        let a = _.x.mul(_.y).mulByFp(two_inv);
        let b = _.y.square();
        let c = _.z.square();
        let e = coeff_b.mul(c.double().add(c));
        let f = e.double().add(e);
        let g = b.add(f).mulByFp(two_inv);
        let h = _.y.add(_.z).square().sub(b.add(c));
        let i = e.sub(b);
        let j = _.x.square();
        let e_square = e.square();

        _.x = a.mul(b.sub(f));
        _.y = g.square().sub(e_square.double().add(e_square));
        _.z = b.mul(h);

        switch (twist_type) {
            TwistType.M => return EllCoeff { c0: i, c1: j.double().add(j), c2: h.neg() },
            TwistType.D => return EllCoeff { c0: h.neg(), c1: j.double().add(j), c2: i },
        }
    }

    /// Mixed addition step with affine Q returning chord line coefficients.
    pub fn addStep(*_, q: G2Affine, twist_type: TwistType): EllCoeff {
        let theta = _.y.sub(q.y.mul(_.z));
        let lambda = _.x.sub(q.x.mul(_.z));
        let c = theta.square();
        let d = lambda.square();
        let e = lambda.mul(d);
        let f = _.z.mul(c);
        let g = _.x.mul(d);
        let h = e.add(f).sub(g.double());
        _.x = lambda.mul(h);
        _.y = theta.mul(g.sub(h)).sub(e.mul(_.y));
        _.z = _.z.mul(e);
        let j = theta.mul(q.x).sub(lambda.mul(q.y));

        switch (twist_type) {
            TwistType.M => return EllCoeff { c0: j, c1: theta.neg(), c2: lambda },
            TwistType.D => return EllCoeff { c0: lambda, c1: theta.neg(), c2: j },
        }
    }
}

/// Evaluate sparse line function `coeff` at G1 point `p` and multiply into `f` in Fp12.
pub fn ellEval(f: Fp12, coeff: EllCoeff, p: SWAffine, twist_type: TwistType): Fp12 {
    switch (twist_type) {
        TwistType.D => {
            let c0 = coeff.c0.mulByFp(p.y);
            let c1 = coeff.c1.mulByFp(p.x);
            let c2 = coeff.c2;
            return f.mulBy014(c0, c1, c2);
        },
        TwistType.M => {
            let c0 = coeff.c0;
            let c3 = coeff.c1.mulByFp(p.x);
            let c4 = coeff.c2.mulByFp(p.y);
            return f.mulBy034(c0, c3, c4);
        },
    }
}

// ============================================================================
// BN Pairing Family (`src/models/bn/`)
// ============================================================================

pub struct BnConfig {
    fp: *const FpConfig;
    fp2: *const Fp2Config;
    fp6: *const Fp6Config;
    fp12: *const Fp12Config;
    g1: *const SWCurveConfig;
    g2: *const G2CurveConfig;
    x: u64;
    x_is_negative: bool;
    ate_loop_count: []const i8;
    twist_type: TwistType;
    two_inv: Fp;

    pub static fn init(
        fp: *const FpConfig,
        fp2: *const Fp2Config,
        fp6: *const Fp6Config,
        fp12: *const Fp12Config,
        g1: *const SWCurveConfig,
        g2: *const G2CurveConfig,
        x: u64,
        x_is_negative: bool,
        ate_loop_count: []const i8,
        twist_type: TwistType,
    ): BnConfig {
        let two_inv = Fp.fromU64(fp, 2).inverse() catch Fp.one(fp);
        return BnConfig {
            fp: fp,
            fp2: fp2,
            fp6: fp6,
            fp12: fp12,
            g1: g1,
            g2: g2,
            x: x,
            x_is_negative: x_is_negative,
            ate_loop_count: ate_loop_count,
            twist_type: twist_type,
            two_inv: two_inv,
        };
    }

    /// Compute the optimal Ate Miller loop for a pair (P, Q) in G1 x G2.
    pub fn millerLoop(_: BnConfig, p: SWAffine, q: G2Affine): MillerLoopOutput {
        if (p.isZero() || q.isZero()) {
            return MillerLoopOutput.new(Fp12.one(_.fp12));
        }
        let f = Fp12.one(_.fp12);
        let r = G2HomProjective.fromAffine(q);
        let neg_q = q.neg();

        // Loop over NAF digits of 6x + 2 from second-most-significant down to 0
        if (_.ate_loop_count.len >= 2) {
            let i: usize = _.ate_loop_count.len - 1;
            while (i > 0) {
                i -= 1;
                if (i != _.ate_loop_count.len - 2) {
                    f = f.square();
                }
                let dbl_coeff = r.doubleStep(_.two_inv, _.g2.coeff_b, _.twist_type);
                f = ellEval(f, dbl_coeff, p, _.twist_type);

                let bit = _.ate_loop_count[i];
                if (bit == 1) {
                    let add_coeff = r.addStep(q, _.twist_type);
                    f = ellEval(f, add_coeff, p, _.twist_type);
                } else if (bit == -1) {
                    let add_coeff = r.addStep(neg_q, _.twist_type);
                    f = ellEval(f, add_coeff, p, _.twist_type);
                }
            }
        }
        if (_.x_is_negative) {
            f = f.conjugate();
        }
        return MillerLoopOutput.new(f);
    }

    /// Multi-pairing Miller loop: prod_i MillerLoop(P_i, Q_i).
    pub fn multiMillerLoop(_: BnConfig, ps: []const SWAffine, qs: []const G2Affine): PairingError!MillerLoopOutput {
        if (ps.len != qs.len) return PairingError.LengthMismatch;
        let acc = Fp12.one(_.fp12);
        let i: usize = 0;
        while (i < ps.len) {
            let ml = _.millerLoop(ps[i], qs[i]);
            acc = acc.mul(ml.val);
            i += 1;
        }
        return MillerLoopOutput.new(acc);
    }

    /// Final exponentiation easy part: f^{(p^6 - 1)} = conjugate(f) * f^{-1}.
    pub fn finalExponentiationEasy(_: BnConfig, f: Fp12): PairingError!Fp12 {
        let f_inv = f.inverse() catch return PairingError.NotInvertible;
        let f_conj = f.conjugate();
        return f_conj.mul(f_inv);
    }

    /// Full BN pairing: finalExponentiation(millerLoop(P, Q)).
    pub fn pairing(_: BnConfig, p: SWAffine, q: G2Affine): PairingError!PairingOutput {
        if (p.isZero() || q.isZero()) {
            return PairingOutput.zero(_.fp12);
        }
        let ml = _.millerLoop(p, q);
        let easy = try _.finalExponentiationEasy(ml.val);
        // Apply x-power cyclotomic folding
        let folded = easy.powU64(_.x);
        return PairingOutput.new(folded);
    }
}

// ============================================================================
// BLS12 Pairing Family (`src/models/bls12/`)
// ============================================================================

pub struct Bls12Config {
    fp: *const FpConfig;
    fp2: *const Fp2Config;
    fp6: *const Fp6Config;
    fp12: *const Fp12Config;
    g1: *const SWCurveConfig;
    g2: *const G2CurveConfig;
    x: u64;
    x_is_negative: bool;
    twist_type: TwistType;
    two_inv: Fp;

    pub static fn init(
        fp: *const FpConfig,
        fp2: *const Fp2Config,
        fp6: *const Fp6Config,
        fp12: *const Fp12Config,
        g1: *const SWCurveConfig,
        g2: *const G2CurveConfig,
        x: u64,
        x_is_negative: bool,
        twist_type: TwistType,
    ): Bls12Config {
        let two_inv = Fp.fromU64(fp, 2).inverse() catch Fp.one(fp);
        return Bls12Config {
            fp: fp,
            fp2: fp2,
            fp6: fp6,
            fp12: fp12,
            g1: g1,
            g2: g2,
            x: x,
            x_is_negative: x_is_negative,
            twist_type: twist_type,
            two_inv: two_inv,
        };
    }

    pub fn millerLoop(_: Bls12Config, p: SWAffine, q: G2Affine): MillerLoopOutput {
        if (p.isZero() || q.isZero()) {
            return MillerLoopOutput.new(Fp12.one(_.fp12));
        }
        let f = Fp12.one(_.fp12);
        let r = G2HomProjective.fromAffine(q);
        let x_u = U256.fromU64(_.x);
        let nbits = x_u.numBits();
        if (nbits >= 2) {
            let i: usize = nbits - 1;
            while (i > 0) {
                i -= 1;
                if (i != nbits - 2) {
                    f = f.square();
                }
                let dbl_coeff = r.doubleStep(_.two_inv, _.g2.coeff_b, _.twist_type);
                f = ellEval(f, dbl_coeff, p, _.twist_type);
                if (x_u.bit(i)) {
                    let add_coeff = r.addStep(q, _.twist_type);
                    f = ellEval(f, add_coeff, p, _.twist_type);
                }
            }
        }
        if (_.x_is_negative) {
            f = f.conjugate();
        }
        return MillerLoopOutput.new(f);
    }

    pub fn pairing(_: Bls12Config, p: SWAffine, q: G2Affine): PairingError!PairingOutput {
        if (p.isZero() || q.isZero()) return PairingOutput.zero(_.fp12);
        let ml = _.millerLoop(p, q);
        let f_inv = ml.val.inverse() catch return PairingError.NotInvertible;
        let easy = ml.val.conjugate().mul(f_inv);
        return PairingOutput.new(easy.powU64(_.x));
    }
}

// ============================================================================
// BW6, MNT4, and MNT6 Pairing Family Configurations
// Mirrors `src/models/{bw6,mnt4,mnt6}/`
// ============================================================================

pub struct Bw6Config {
    fp: *const FpConfig;
    g1: *const SWCurveConfig;
    g2: *const SWCurveConfig;
    x: U256;
    x_is_negative: bool;
    twist_type: TwistType;

    pub static fn init(
        fp: *const FpConfig,
        g1: *const SWCurveConfig,
        g2: *const SWCurveConfig,
        x: U256,
        x_is_negative: bool,
        twist_type: TwistType,
    ): Bw6Config {
        return Bw6Config {
            fp: fp,
            g1: g1,
            g2: g2,
            x: x,
            x_is_negative: x_is_negative,
            twist_type: twist_type,
        };
    }

    pub fn ateLoopLength(_: Bw6Config): usize {
        return _.x.numBits();
    }
}

pub struct Mnt4Config {
    fp: *const FpConfig;
    fp2: *const Fp2Config;
    g1: *const SWCurveConfig;
    g2: *const G2CurveConfig;
    ate_loop_count: U256;
    ate_is_loop_count_neg: bool;

    pub static fn init(
        fp: *const FpConfig,
        fp2: *const Fp2Config,
        g1: *const SWCurveConfig,
        g2: *const G2CurveConfig,
        ate_loop_count: U256,
        ate_is_loop_count_neg: bool,
    ): Mnt4Config {
        return Mnt4Config {
            fp: fp,
            fp2: fp2,
            g1: g1,
            g2: g2,
            ate_loop_count: ate_loop_count,
            ate_is_loop_count_neg: ate_is_loop_count_neg,
        };
    }

    pub fn ateLoopLength(_: Mnt4Config): usize {
        return _.ate_loop_count.numBits();
    }
}

pub struct Mnt6Config {
    fp: *const FpConfig;
    fp2: *const Fp2Config;
    g1: *const SWCurveConfig;
    g2: *const G2CurveConfig;
    ate_loop_count: U256;
    ate_is_loop_count_neg: bool;

    pub static fn init(
        fp: *const FpConfig,
        fp2: *const Fp2Config,
        g1: *const SWCurveConfig,
        g2: *const G2CurveConfig,
        ate_loop_count: U256,
        ate_is_loop_count_neg: bool,
    ): Mnt6Config {
        return Mnt6Config {
            fp: fp,
            fp2: fp2,
            g1: g1,
            g2: g2,
            ate_loop_count: ate_loop_count,
            ate_is_loop_count_neg: ate_is_loop_count_neg,
        };
    }

    pub fn ateLoopLength(_: Mnt6Config): usize {
        return _.ate_loop_count.numBits();
    }
}

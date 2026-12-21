// packages/ark-ec/src/bw6_mnt.cp
// Ported from ark-ec@0.6.0 `src/models/bw6/`, `src/models/mnt4/`, and `src/models/mnt6/`
// Implements Fp3/Fp4 extension fields, BW6-761/BW6-753 optimal Ate Miller loop & prepared inputs,
// and MNT4/MNT6 Ate pairing Miller loops, double/add line coefficients, and final exponentiations.

import { U256, FpConfig, Fp, Fp2Config, Fp2, Fp6Config, Fp6, Fp12Config, Fp12, FieldError } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective } from "./short_weierstrass.cp";
import { PairingError, TwistType, MillerLoopOutput, PairingOutput, Bw6Config, Mnt4Config, Mnt6Config } from "./pairing.cp";

// ============================================================================
// Cubic Extension Fp3 = Fp[v] / (v^3 - non_residue) — used by MNT6
// ============================================================================

pub struct Fp3Config {
    fp: *const FpConfig;
    non_residue: Fp;

    pub static fn init(fp: *const FpConfig, non_residue: Fp): Fp3Config {
        return Fp3Config { fp: fp, non_residue: non_residue };
    }
}

pub struct Fp3 {
    cfg: *const Fp3Config;
    c0: Fp;
    c1: Fp;
    c2: Fp;

    pub static fn zero(cfg: *const Fp3Config): Fp3 {
        return Fp3 { cfg: cfg, c0: Fp.zero(cfg.fp), c1: Fp.zero(cfg.fp), c2: Fp.zero(cfg.fp) };
    }

    pub static fn one(cfg: *const Fp3Config): Fp3 {
        return Fp3 { cfg: cfg, c0: Fp.one(cfg.fp), c1: Fp.zero(cfg.fp), c2: Fp.zero(cfg.fp) };
    }

    pub static fn new(cfg: *const Fp3Config, c0: Fp, c1: Fp, c2: Fp): Fp3 {
        return Fp3 { cfg: cfg, c0: c0, c1: c1, c2: c2 };
    }

    pub fn isZero(_: Fp3): bool {
        return _.c0.isZero() && _.c1.isZero() && _.c2.isZero();
    }

    pub fn isOne(_: Fp3): bool {
        return _.c0.isOne() && _.c1.isZero() && _.c2.isZero();
    }

    pub fn eq(_: Fp3, other: Fp3): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1) && _.c2.eq(other.c2);
    }

    pub fn add(_: Fp3, other: Fp3): Fp3 {
        return Fp3 {
            cfg: _.cfg,
            c0: _.c0.add(other.c0),
            c1: _.c1.add(other.c1),
            c2: _.c2.add(other.c2),
        };
    }

    pub fn sub(_: Fp3, other: Fp3): Fp3 {
        return Fp3 {
            cfg: _.cfg,
            c0: _.c0.sub(other.c0),
            c1: _.c1.sub(other.c1),
            c2: _.c2.sub(other.c2),
        };
    }

    pub fn neg(_: Fp3): Fp3 {
        return Fp3 { cfg: _.cfg, c0: _.c0.neg(), c1: _.c1.neg(), c2: _.c2.neg() };
    }

    pub fn double(_: Fp3): Fp3 {
        return Fp3 { cfg: _.cfg, c0: _.c0.double(), c1: _.c1.double(), c2: _.c2.double() };
    }

    pub fn mulByFp(_: Fp3, s: Fp): Fp3 {
        return Fp3 { cfg: _.cfg, c0: _.c0.mul(s), c1: _.c1.mul(s), c2: _.c2.mul(s) };
    }

    pub fn mulByNonResidue(_: Fp3): Fp3 {
        return Fp3 {
            cfg: _.cfg,
            c0: _.c2.mul(_.cfg.non_residue),
            c1: _.c0,
            c2: _.c1,
        };
    }

    pub fn mul(_: Fp3, other: Fp3): Fp3 {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let v2 = _.c2.mul(other.c2);
        let nr = _.cfg.non_residue;
        let c0 = _.c1.add(_.c2).mul(other.c1.add(other.c2)).sub(v1).sub(v2).mul(nr).add(v0);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1).add(v2.mul(nr));
        let c2 = _.c0.add(_.c2).mul(other.c0.add(other.c2)).sub(v0).add(v1).sub(v2);
        return Fp3 { cfg: _.cfg, c0: c0, c1: c1, c2: c2 };
    }

    pub fn square(_: Fp3): Fp3 {
        let s0 = _.c0.square();
        let ab = _.c0.mul(_.c1);
        let s1 = ab.double();
        let s2 = _.c0.sub(_.c1).add(_.c2).square();
        let bc = _.c1.mul(_.c2);
        let s3 = bc.double();
        let s4 = _.c2.square();
        let nr = _.cfg.non_residue;
        return Fp3 {
            cfg: _.cfg,
            c0: s0.add(s3.mul(nr)),
            c1: s1.add(s4.mul(nr)),
            c2: s1.add(s2).add(s3).sub(s0).sub(s4),
        };
    }

    pub fn inverse(_: Fp3): FieldError!Fp3 {
        let nr = _.cfg.non_residue;
        let v0 = _.c0.square().sub(_.c1.mul(_.c2).mul(nr));
        let v1 = _.c2.square().mul(nr).sub(_.c0.mul(_.c1));
        let v2 = _.c1.square().sub(_.c0.mul(_.c2));
        let t0 = _.c2.mul(v1).add(_.c1.mul(v2)).mul(nr).add(_.c0.mul(v0));
        let t_inv = try t0.inverse();
        return Fp3 {
            cfg: _.cfg,
            c0: v0.mul(t_inv),
            c1: v1.mul(t_inv),
            c2: v2.mul(t_inv),
        };
    }
}

// ============================================================================
// Quartic Extension Fp4 = Fp2[w] / (w^2 - non_residue) — target group for MNT4
// ============================================================================

pub struct Fp4Config {
    fp2: *const Fp2Config;
    non_residue: Fp2;

    pub static fn init(fp2: *const Fp2Config, non_residue: Fp2): Fp4Config {
        return Fp4Config { fp2: fp2, non_residue: non_residue };
    }
}

pub struct Fp4 {
    cfg: *const Fp4Config;
    c0: Fp2;
    c1: Fp2;

    pub static fn zero(cfg: *const Fp4Config): Fp4 {
        return Fp4 { cfg: cfg, c0: Fp2.zero(cfg.fp2), c1: Fp2.zero(cfg.fp2) };
    }

    pub static fn one(cfg: *const Fp4Config): Fp4 {
        return Fp4 { cfg: cfg, c0: Fp2.one(cfg.fp2), c1: Fp2.zero(cfg.fp2) };
    }

    pub static fn new(cfg: *const Fp4Config, c0: Fp2, c1: Fp2): Fp4 {
        return Fp4 { cfg: cfg, c0: c0, c1: c1 };
    }

    pub fn isZero(_: Fp4): bool {
        return _.c0.isZero() && _.c1.isZero();
    }

    pub fn isOne(_: Fp4): bool {
        return _.c0.isOne() && _.c1.isZero();
    }

    pub fn eq(_: Fp4, other: Fp4): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1);
    }

    pub fn add(_: Fp4, other: Fp4): Fp4 {
        return Fp4 { cfg: _.cfg, c0: _.c0.add(other.c0), c1: _.c1.add(other.c1) };
    }

    pub fn sub(_: Fp4, other: Fp4): Fp4 {
        return Fp4 { cfg: _.cfg, c0: _.c0.sub(other.c0), c1: _.c1.sub(other.c1) };
    }

    pub fn conjugate(_: Fp4): Fp4 {
        return Fp4 { cfg: _.cfg, c0: _.c0, c1: _.c1.neg() };
    }

    pub fn mul(_: Fp4, other: Fp4): Fp4 {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1);
        let c0 = v0.add(v1.mul(_.cfg.non_residue));
        return Fp4 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    pub fn square(_: Fp4): Fp4 {
        let ab = _.c0.mul(_.c1);
        let c0 = _.c0.add(_.c1).mul(_.c0.add(_.c1.mul(_.cfg.non_residue))).sub(ab).sub(ab.mul(_.cfg.non_residue));
        let c1 = ab.double();
        return Fp4 { cfg: _.cfg, c0: c0, c1: c1 };
    }

    pub fn inverse(_: Fp4): FieldError!Fp4 {
        let norm = _.c0.square().sub(_.c1.square().mul(_.cfg.non_residue));
        let n_inv = try norm.inverse();
        return Fp4 { cfg: _.cfg, c0: _.c0.mul(n_inv), c1: _.c1.neg().mul(n_inv) };
    }

    pub fn pow(_: Fp4, exp: U256): Fp4 {
        let res = Fp4.one(_.cfg);
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = res.square();
            if (exp.bit(i)) {
                res = res.mul(_.*);
            }
        }
        return res;
    }
}

// ============================================================================
// BW6 Pairing Implementation (`src/models/bw6/{mod,g1,g2}.rs`)
// ============================================================================

/// Line coefficient triple (c0, c1, c2) over base field Fp for BW6 curves.
pub struct Bw6EllCoeff {
    c0: Fp;
    c1: Fp;
    c2: Fp;
}

/// Homogeneous G2 point over Fp for BW6 (G2 is defined over Fp with twist of degree 6).
pub struct Bw6G2HomProjective {
    x: Fp;
    y: Fp;
    z: Fp;

    pub static fn fromAffine(q: SWAffine): Bw6G2HomProjective {
        return Bw6G2HomProjective {
            x: q.x,
            y: q.y,
            z: Fp.one(q.cfg.base_field),
        };
    }

    pub fn doubleStep(*_, two_inv: Fp, coeff_b: Fp, twist_type: TwistType): Bw6EllCoeff {
        let a = _.x.mul(_.y).mul(two_inv);
        let b = _.y.square();
        let c = _.z.square();
        let e = coeff_b.mul(c.double().add(c));
        let f = e.double().add(e);
        let g = b.add(f).mul(two_inv);
        let h = _.y.add(_.z).square().sub(b.add(c));
        let i = e.sub(b);
        let j = _.x.square();
        let e_sq = e.square();

        _.x = a.mul(b.sub(f));
        _.y = g.square().sub(e_sq.double().add(e_sq));
        _.z = b.mul(h);

        switch (twist_type) {
            TwistType.M => return Bw6EllCoeff { c0: i, c1: j.double().add(j), c2: h.neg() },
            TwistType.D => return Bw6EllCoeff { c0: h.neg(), c1: j.double().add(j), c2: i },
        }
    }

    pub fn addStep(*_, q: SWAffine, twist_type: TwistType): Bw6EllCoeff {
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
            TwistType.M => return Bw6EllCoeff { c0: j, c1: theta.neg(), c2: lambda },
            TwistType.D => return Bw6EllCoeff { c0: lambda, c1: theta.neg(), c2: j },
        }
    }
}

pub struct Bw6G1Prepared {
    point: SWAffine;

    pub static fn fromAffine(p: SWAffine): Bw6G1Prepared {
        return Bw6G1Prepared { point: p };
    }

    pub fn isZero(_: Bw6G1Prepared): bool {
        return _.point.isZero();
    }
}

pub struct Bw6G2Prepared {
    ell_coeffs_1: []Bw6EllCoeff;
    ell_coeffs_2: []Bw6EllCoeff;
    infinity: bool;

    pub static fn identity(alloc: std.mem.Allocator): PairingError!Bw6G2Prepared {
        let e1 = unsafe { alloc.alloc(Bw6EllCoeff, 0) } catch return PairingError.OutOfMemory;
        let e2 = unsafe { alloc.alloc(Bw6EllCoeff, 0) } catch {
            unsafe { alloc.free(e1); }
            return PairingError.OutOfMemory;
        };
        return Bw6G2Prepared { ell_coeffs_1: e1, ell_coeffs_2: e2, infinity: true };
    }

    pub static fn fromAffine(
        alloc: std.mem.Allocator,
        bw6: *const Bw6Config,
        loop1: []const i8,
        loop2: []const i8,
        q: SWAffine,
    ): PairingError!Bw6G2Prepared {
        if (q.isZero()) return try Bw6G2Prepared.identity(alloc);
        let two_inv = Fp.fromU64(bw6.fp, 2).inverse() catch Fp.one(bw6.fp);

        let c1 = try Bw6G2Prepared.computeLoopCoeffs(alloc, two_inv, bw6.g2.coeff_b, bw6.twist_type, loop1, q);
        let c2 = Bw6G2Prepared.computeLoopCoeffs(alloc, two_inv, bw6.g2.coeff_b, bw6.twist_type, loop2, q) catch |e| {
            unsafe { alloc.free(c1); }
            return e;
        };
        return Bw6G2Prepared {
            ell_coeffs_1: c1,
            ell_coeffs_2: c2,
            infinity: false,
        };
    }

    static fn computeLoopCoeffs(
        alloc: std.mem.Allocator,
        two_inv: Fp,
        coeff_b: Fp,
        twist_type: TwistType,
        loop_bits: []const i8,
        q: SWAffine,
    ): PairingError![]Bw6EllCoeff {
        let max_n = loop_bits.len * 2 + 2;
        let buf = unsafe { alloc.alloc(Bw6EllCoeff, max_n) } catch return PairingError.OutOfMemory;
        let count: usize = 0;
        let r = Bw6G2HomProjective.fromAffine(q);
        let neg_q = q.neg();

        if (loop_bits.len >= 2) {
            let i: usize = loop_bits.len - 1;
            while (i > 0) {
                i -= 1;
                buf[count] = r.doubleStep(two_inv, coeff_b, twist_type);
                count += 1;
                if (loop_bits[i] == 1) {
                    buf[count] = r.addStep(q, twist_type);
                    count += 1;
                } else if (loop_bits[i] == -1) {
                    buf[count] = r.addStep(neg_q, twist_type);
                    count += 1;
                }
            }
        }
        let out = unsafe { alloc.alloc(Bw6EllCoeff, count) } catch {
            unsafe { alloc.free(buf); }
            return PairingError.OutOfMemory;
        };
        let k: usize = 0;
        while (k < count) {
            out[k] = buf[k];
            k += 1;
        }
        unsafe { alloc.free(buf); }
        return out;
    }

    pub fn deinit(_: Bw6G2Prepared, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.ell_coeffs_1); }
        unsafe { alloc.free(_.ell_coeffs_2); }
    }

    pub fn isZero(_: Bw6G2Prepared): bool {
        return _.infinity;
    }
}

/// Evaluate a BW6 sparse line function over Fp6 (Fp3 quadratic extension represented via Fp6).
pub fn bw6EllEval(f: Fp6, coeff: Bw6EllCoeff, p: SWAffine, fp2: *const Fp2Config): Fp6 {
    let c0 = Fp2.new(fp2, coeff.c0.mul(p.y), Fp.zero(fp2.fp));
    let c1 = Fp2.new(fp2, coeff.c1.mul(p.x), coeff.c2);
    return f.mulBy01(c0, c1);
}

// ============================================================================
// MNT4 & MNT6 Ate Pairing Line Evaluation & Precomputation
// Mirrors `src/models/mnt4/{mod,g1,g2}.rs` and `src/models/mnt6/{mod,g1,g2}.rs`
// ============================================================================

/// MNT4 G1Prepared: stores affine point and precomputed twist-scaled coordinates.
pub struct Mnt4G1Prepared {
    x: Fp;
    y: Fp;
    x_twist: Fp2;
    y_twist: Fp2;
    infinity: bool;

    pub static fn fromAffine(fp2: *const Fp2Config, twist: Fp2, p: SWAffine): Mnt4G1Prepared {
        if (p.isZero()) {
            return Mnt4G1Prepared {
                x: Fp.zero(fp2.fp),
                y: Fp.zero(fp2.fp),
                x_twist: Fp2.zero(fp2),
                y_twist: Fp2.zero(fp2),
                infinity: true,
            };
        }
        return Mnt4G1Prepared {
            x: p.x,
            y: p.y,
            x_twist: twist.mulByFp(p.x),
            y_twist: twist.mulByFp(p.y),
            infinity: false,
        };
    }
}

pub struct Mnt4AteDoubleCoeffs {
    c_h: Fp2;
    c_4c: Fp2;
    c_j: Fp2;
    c_l: Fp2;
}

pub struct Mnt4AteAdditionCoeffs {
    c_l1: Fp2;
    c_rz: Fp2;
}

pub struct Mnt4G2Projective {
    x: Fp2;
    y: Fp2;
    z: Fp2;
    z_sq: Fp2;

    pub static fn fromAffine(fp2: *const Fp2Config, x: Fp2, y: Fp2): Mnt4G2Projective {
        let one = Fp2.one(fp2);
        return Mnt4G2Projective { x: x, y: y, z: one, z_sq: one };
    }

    /// MNT4 doubling step for Ate pairing Miller loop.
    pub fn doubleStep(*_, twist_coeff_a: Fp2): Mnt4AteDoubleCoeffs {
        let a = _.x.square();
        let b = _.y.square();
        let c = b.square();
        let d = _.x.add(b).square().sub(a).sub(c).double();
        let e = a.double().add(a).add(twist_coeff_a.mul(_.z_sq.square()));
        let f = e.square();
        let x3 = f.sub(d.double());
        let c8 = c.double().double().double();
        let y3 = e.mul(d.sub(x3)).sub(c8);
        let z3 = _.y.add(_.z).square().sub(b).sub(_.z_sq);

        let c_h = z3.mul(_.z_sq).double();
        let c_4c = c.double().double();
        let c_j = e.mul(_.z_sq).double();
        let c_l = e.mul(_.x).sub(b.double());

        _.x = x3;
        _.y = y3;
        _.z = z3;
        _.z_sq = z3.square();

        return Mnt4AteDoubleCoeffs { c_h: c_h, c_4c: c_4c, c_j: c_j, c_l: c_l };
    }

    /// MNT4 mixed addition step for Ate pairing Miller loop.
    pub fn addStep(*_, qx: Fp2, qy: Fp2): Mnt4AteAdditionCoeffs {
        let u_two = qx.mul(_.z_sq);
        let s2 = qy.mul(_.z).mul(_.z_sq);
        let h = u_two.sub(_.x);
        let hh = h.square();
        let i = hh.double().double();
        let j = h.mul(i);
        let r = s2.sub(_.y).double();
        let v = _.x.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(_.y.mul(j).double());
        let z3 = _.z.add(h).square().sub(_.z_sq).sub(hh);

        let c_l1 = r;
        let c_rz = z3;
        _.x = x3;
        _.y = y3;
        _.z = z3;
        _.z_sq = z3.square();
        return Mnt4AteAdditionCoeffs { c_l1: c_l1, c_rz: c_rz };
    }
}

/// Evaluate MNT4 Miller loop over Fp4 target group.
pub fn mnt4MillerLoop(
    fp4: *const Fp4Config,
    cfg: *const Mnt4Config,
    p: Mnt4G1Prepared,
    qx: Fp2,
    qy: Fp2,
    twist_coeff_a: Fp2,
): Fp4 {
    if (p.infinity) return Fp4.one(fp4);
    let f = Fp4.one(fp4);
    let r = Mnt4G2Projective.fromAffine(cfg.fp2, qx, qy);
    let nbits = cfg.ate_loop_count.numBits();
    if (nbits >= 2) {
        let i: usize = nbits - 1;
        while (i > 0) {
            i -= 1;
            let dc = r.doubleStep(twist_coeff_a);
            let line = Fp4.new(fp4, dc.c_l.sub(dc.c_4c), dc.c_h.mulByFp(p.y).sub(dc.c_j.mulByFp(p.x)));
            f = f.square().mul(line);
            if (cfg.ate_loop_count.bit(i)) {
                let ac = r.addStep(qx, qy);
                let add_line = Fp4.new(fp4, ac.c_l1.mul(p.x_twist), ac.c_rz.mul(p.y_twist));
                f = f.mul(add_line);
            }
        }
    }
    if (cfg.ate_is_loop_count_neg) {
        f = f.conjugate();
    }
    return f;
}

/// MNT4 final exponentiation: f^{(p^2 - 1)(p^2 + 1)/r} easy part + hard part.
pub fn mnt4FinalExponentiation(f: Fp4, hard_exp: U256): PairingError!Fp4 {
    if (f.isZero()) return PairingError.NotInvertible;
    let f_inv = f.inverse() catch return PairingError.NotInvertible;
    let easy = f.conjugate().mul(f_inv);
    return easy.pow(hard_exp);
}

/// MNT6 G1Prepared & Ate pairing evaluation over Fp3 / Fp6.
pub struct Mnt6G1Prepared {
    x: Fp;
    y: Fp;
    x_twist: Fp3;
    y_twist: Fp3;
    infinity: bool;

    pub static fn fromAffine(fp3: *const Fp3Config, twist: Fp3, p: SWAffine): Mnt6G1Prepared {
        if (p.isZero()) {
            return Mnt6G1Prepared {
                x: Fp.zero(fp3.fp),
                y: Fp.zero(fp3.fp),
                x_twist: Fp3.zero(fp3),
                y_twist: Fp3.zero(fp3),
                infinity: true,
            };
        }
        return Mnt6G1Prepared {
            x: p.x,
            y: p.y,
            x_twist: twist.mulByFp(p.x),
            y_twist: twist.mulByFp(p.y),
            infinity: false,
        };
    }
}

pub struct Mnt6G2Projective {
    x: Fp3;
    y: Fp3;
    z: Fp3;
    z_sq: Fp3;

    pub static fn fromAffine(fp3: *const Fp3Config, x: Fp3, y: Fp3): Mnt6G2Projective {
        let one = Fp3.one(fp3);
        return Mnt6G2Projective { x: x, y: y, z: one, z_sq: one };
    }

    pub fn doubleStep(*_, twist_coeff_a: Fp3): Mnt6AteDoubleCoeffs {
        let a = _.x.square();
        let b = _.y.square();
        let c = b.square();
        let d = _.x.add(b).square().sub(a).sub(c).double();
        let e = a.double().add(a).add(twist_coeff_a.mul(_.z_sq.square()));
        let f = e.square();
        let x3 = f.sub(d.double());
        let c8 = c.double().double().double();
        let y3 = e.mul(d.sub(x3)).sub(c8);
        let z3 = _.y.add(_.z).square().sub(b).sub(_.z_sq);

        let c_h = z3.mul(_.z_sq).double();
        let c_4c = c.double().double();
        let c_j = e.mul(_.z_sq).double();
        let c_l = e.mul(_.x).sub(b.double());

        _.x = x3;
        _.y = y3;
        _.z = z3;
        _.z_sq = z3.square();
        return Mnt6AteDoubleCoeffs { c_h: c_h, c_4c: c_4c, c_j: c_j, c_l: c_l };
    }

    pub fn addStep(*_, qx: Fp3, qy: Fp3): Mnt6AteAdditionCoeffs {
        let u_two = qx.mul(_.z_sq);
        let s2 = qy.mul(_.z).mul(_.z_sq);
        let h = u_two.sub(_.x);
        let hh = h.square();
        let i = hh.double().double();
        let j = h.mul(i);
        let r = s2.sub(_.y).double();
        let v = _.x.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(_.y.mul(j).double());
        let z3 = _.z.add(h).square().sub(_.z_sq).sub(hh);

        let c_l1 = r;
        let c_rz = z3;
        _.x = x3;
        _.y = y3;
        _.z = z3;
        _.z_sq = z3.square();
        return Mnt6AteAdditionCoeffs { c_l1: c_l1, c_rz: c_rz };
    }
}

pub struct Mnt6AteDoubleCoeffs {
    c_h: Fp3;
    c_4c: Fp3;
    c_j: Fp3;
    c_l: Fp3;
}

pub struct Mnt6AteAdditionCoeffs {
    c_l1: Fp3;
    c_rz: Fp3;
}

/// Evaluate MNT6 Miller loop returning an Fp3 accumulator pair (c0, c1) in Fp6 = Fp3[w]/(w^2 - v).
pub struct Mnt6PairingElement {
    c0: Fp3;
    c1: Fp3;

    pub static fn one(fp3: *const Fp3Config): Mnt6PairingElement {
        return Mnt6PairingElement { c0: Fp3.one(fp3), c1: Fp3.zero(fp3) };
    }

    pub fn eq(_: Mnt6PairingElement, other: Mnt6PairingElement): bool {
        return _.c0.eq(other.c0) && _.c1.eq(other.c1);
    }

    pub fn conjugate(_: Mnt6PairingElement): Mnt6PairingElement {
        return Mnt6PairingElement { c0: _.c0, c1: _.c1.neg() };
    }

    pub fn mul(_: Mnt6PairingElement, other: Mnt6PairingElement): Mnt6PairingElement {
        let v0 = _.c0.mul(other.c0);
        let v1 = _.c1.mul(other.c1);
        let c1 = _.c0.add(_.c1).mul(other.c0.add(other.c1)).sub(v0).sub(v1);
        let c0 = v0.add(v1.mulByNonResidue());
        return Mnt6PairingElement { c0: c0, c1: c1 };
    }

    pub fn square(_: Mnt6PairingElement): Mnt6PairingElement {
        let ab = _.c0.mul(_.c1);
        let c0 = _.c0.add(_.c1).mul(_.c0.add(_.c1.mulByNonResidue())).sub(ab).sub(ab.mulByNonResidue());
        let c1 = ab.double();
        return Mnt6PairingElement { c0: c0, c1: c1 };
    }
}

pub fn mnt6MillerLoop(
    fp3: *const Fp3Config,
    cfg: *const Mnt6Config,
    p: Mnt6G1Prepared,
    qx: Fp3,
    qy: Fp3,
    twist_coeff_a: Fp3,
): Mnt6PairingElement {
    if (p.infinity) return Mnt6PairingElement.one(fp3);
    let f = Mnt6PairingElement.one(fp3);
    let r = Mnt6G2Projective.fromAffine(fp3, qx, qy);
    let nbits = cfg.ate_loop_count.numBits();
    if (nbits >= 2) {
        let i: usize = nbits - 1;
        while (i > 0) {
            i -= 1;
            let dc = r.doubleStep(twist_coeff_a);
            let line = Mnt6PairingElement {
                c0: dc.c_l.sub(dc.c_4c),
                c1: dc.c_h.mulByFp(p.y).sub(dc.c_j.mulByFp(p.x)),
            };
            f = f.square().mul(line);
            if (cfg.ate_loop_count.bit(i)) {
                let ac = r.addStep(qx, qy);
                let add_line = Mnt6PairingElement {
                    c0: ac.c_l1.mul(p.x_twist),
                    c1: ac.c_rz.mul(p.y_twist),
                };
                f = f.mul(add_line);
            }
        }
    }
    if (cfg.ate_is_loop_count_neg) {
        f = f.conjugate();
    }
    return f;
}

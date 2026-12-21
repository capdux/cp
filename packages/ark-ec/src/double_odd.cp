// packages/ark-ec/src/double_odd.cp
// Ported from ark-ec@0.6.0 `src/models/double_odd/`
// Double-odd elliptic curves (Pornin 2020): y^2 = x*(x^2 + a*x + b) with Jacobi quartic coordinates
// (e, u) affine and (E, Z, U, T) projective, prime-order decoding/encoding, and batch normalization.

import { U256, FpConfig, Fp, FieldError, batchInversion } from "./field.cp";

pub err DoubleOddError {
    InvalidPoint,
    NotOnCurve,
    InvalidEncoding,
    OutOfMemory,
}

/// Configuration for a double-odd curve E(F_p): y^2 = x*(x^2 + a*x + b)
/// where a^2 - 4*b is a quadratic non-residue in F_p.
pub struct DoubleOddConfig {
    base_field: *const FpConfig;
    scalar_field: *const FpConfig;
    coeff_a: Fp;
    coeff_b: Fp;
    /// Derived constant (a^2 - 4*b)
    delta: Fp;
    /// Generator in (e, u) coordinates: e = (x^2 - b) / y, u = x / y
    generator_e: Fp;
    generator_u: Fp;

    pub static fn init(
        base_field: *const FpConfig,
        scalar_field: *const FpConfig,
        coeff_a: Fp,
        coeff_b: Fp,
        gen_e: Fp,
        gen_u: Fp,
    ): DoubleOddConfig {
        let four_b = coeff_b.double().double();
        let delta = coeff_a.square().sub(four_b);
        return DoubleOddConfig {
            base_field: base_field,
            scalar_field: scalar_field,
            coeff_a: coeff_a,
            coeff_b: coeff_b,
            delta: delta,
            generator_e: gen_e,
            generator_u: gen_u,
        };
    }

    /// Verify (e, u) satisfies the Jacobi quartic relation:
    /// e^2 = (a^2 - 4*b)*u^4 - 2*a*u^2 + 1  (with neutral element (e=1, u=0), or negated (-1, 0)).
    pub fn checkJacobiEquation(_: DoubleOddConfig, e: Fp, u: Fp): bool {
        let u_two = u.square();
        let u_four = u_two.square();
        let one = Fp.one(_.base_field);
        let lhs = e.square();
        let rhs = _.delta.mul(u_four).sub(_.coeff_a.double().mul(u_two)).add(one);
        return lhs.eq(rhs);
    }
}

/// Affine point on a double-odd curve in (e, u) Jacobi quartic coordinates.
/// Neutral element is (e = 1, u = 0); negation of (e, u) is (e, -u).
pub struct DoubleOddAffine {
    cfg: *const DoubleOddConfig;
    e: Fp;
    u: Fp;

    pub static fn identity(cfg: *const DoubleOddConfig): DoubleOddAffine {
        return DoubleOddAffine {
            cfg: cfg,
            e: Fp.one(cfg.base_field),
            u: Fp.zero(cfg.base_field),
        };
    }

    pub static fn zero(cfg: *const DoubleOddConfig): DoubleOddAffine {
        return DoubleOddAffine.identity(cfg);
    }

    pub static fn generator(cfg: *const DoubleOddConfig): DoubleOddAffine {
        return DoubleOddAffine {
            cfg: cfg,
            e: cfg.generator_e,
            u: cfg.generator_u,
        };
    }

    pub static fn newUnchecked(cfg: *const DoubleOddConfig, e: Fp, u: Fp): DoubleOddAffine {
        return DoubleOddAffine { cfg: cfg, e: e, u: u };
    }

    pub static fn new(cfg: *const DoubleOddConfig, e: Fp, u: Fp): DoubleOddError!DoubleOddAffine {
        let p = DoubleOddAffine.newUnchecked(cfg, e, u);
        if (!p.isOnCurve()) return DoubleOddError.NotOnCurve;
        return p;
    }

    /// Decode a prime-order group element from its canonical w = 1/u representation (or 0 for identity).
    /// Given w, u = 1/w, e = sqrt((a^2 - 4b)*u^4 - 2a*u^2 + 1) with non-negative canonical sign.
    pub static fn decodeFromW(cfg: *const DoubleOddConfig, w: Fp): DoubleOddError!DoubleOddAffine {
        if (w.isZero()) {
            return DoubleOddAffine.identity(cfg);
        }
        let u = w.inverse() catch return DoubleOddError.InvalidEncoding;
        let u_two = u.square();
        let u_four = u_two.square();
        let one = Fp.one(cfg.base_field);
        let e2 = cfg.delta.mul(u_four).sub(cfg.coeff_a.double().mul(u_two)).add(one);
        let e = e2.sqrt() catch return DoubleOddError.NotOnCurve;
        if (e.isLexicographicallyLargest()) {
            e = e.neg();
        }
        return DoubleOddAffine.newUnchecked(cfg, e, u);
    }

    /// Encode to canonical w = 1/u (or 0 for identity).
    pub fn encodeToW(_: DoubleOddAffine): Fp {
        if (_.u.isZero()) return Fp.zero(_.cfg.base_field);
        return _.u.inverse() catch return Fp.zero(_.cfg.base_field);
    }

    pub fn isZero(_: DoubleOddAffine): bool {
        return _.u.isZero();
    }

    pub fn isOnCurve(_: DoubleOddAffine): bool {
        return _.cfg.checkJacobiEquation(_.e, _.u);
    }

    /// In the prime-order quotient group of a double-odd curve, (e, u) == (-e, -u).
    pub fn eq(_: DoubleOddAffine, other: DoubleOddAffine): bool {
        let same = _.e.eq(other.e) && _.u.eq(other.u);
        if (same) return true;
        return _.e.eq(other.e.neg()) && _.u.eq(other.u.neg());
    }

    pub fn neg(_: DoubleOddAffine): DoubleOddAffine {
        return DoubleOddAffine {
            cfg: _.cfg,
            e: _.e,
            u: _.u.neg(),
        };
    }

    pub fn intoGroup(_: DoubleOddAffine): DoubleOddProjective {
        return DoubleOddProjective {
            cfg: _.cfg,
            e: _.e,
            z: Fp.one(_.cfg.base_field),
            u: _.u,
            t: _.u.square(),
        };
    }

    pub fn mulBigInt(_: DoubleOddAffine, scalar: U256): DoubleOddProjective {
        return _.intoGroup().mulBigInt(scalar);
    }

    pub fn serializeCompressed(_: DoubleOddAffine): [32]u8 {
        return _.encodeToW().intoU256().toLeBytes();
    }

    pub static fn deserializeCompressed(cfg: *const DoubleOddConfig, bytes: []const u8): DoubleOddError!DoubleOddAffine {
        if (bytes.len != 32) return DoubleOddError.InvalidEncoding;
        let w_u = U256.fromLeBytes(bytes) catch return DoubleOddError.InvalidEncoding;
        if (w_u.ge(cfg.base_field.modulus)) return DoubleOddError.InvalidEncoding;
        let w = Fp.fromU256(cfg.base_field, w_u);
        return try DoubleOddAffine.decodeFromW(cfg, w);
    }
}

/// Extended projective coordinates (E, Z, U, T) for a double-odd curve where:
/// e = E / Z^2, u = U / Z, t = U^2 = T * Z (actually T = U^2 / Z or T = U^2; here we maintain
/// standard Jacobi quartic extended coordinates: e = E / Z^2, u = U / Z, T = U^2).
pub struct DoubleOddProjective {
    cfg: *const DoubleOddConfig;
    e: Fp;
    z: Fp;
    u: Fp;
    t: Fp;

    pub static fn zero(cfg: *const DoubleOddConfig): DoubleOddProjective {
        return DoubleOddProjective {
            cfg: cfg,
            e: Fp.one(cfg.base_field),
            z: Fp.one(cfg.base_field),
            u: Fp.zero(cfg.base_field),
            t: Fp.zero(cfg.base_field),
        };
    }

    pub static fn generator(cfg: *const DoubleOddConfig): DoubleOddProjective {
        return DoubleOddAffine.generator(cfg).intoGroup();
    }

    pub static fn new(cfg: *const DoubleOddConfig, e: Fp, z: Fp, u: Fp, t: Fp): DoubleOddProjective {
        return DoubleOddProjective { cfg: cfg, e: e, z: z, u: u, t: t };
    }

    pub fn isZero(_: DoubleOddProjective): bool {
        return _.u.isZero();
    }

    pub fn eq(_: DoubleOddProjective, other: DoubleOddProjective): bool {
        // Quotient group equivalence: u_one*z2 == +/- u_two*z1 and e1*z2^2 == +/- e2*z1^2 with matching sign
        let lhs_u = _.u.mul(other.z);
        let rhs_u = other.u.mul(_.z);
        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        let lhs_e = _.e.mul(z2z2);
        let rhs_e = other.e.mul(z1z1);
        if (lhs_u.eq(rhs_u) && lhs_e.eq(rhs_e)) return true;
        return lhs_u.eq(rhs_u.neg()) && lhs_e.eq(rhs_e.neg());
    }

    pub fn neg(_: DoubleOddProjective): DoubleOddProjective {
        return DoubleOddProjective {
            cfg: _.cfg,
            e: _.e,
            z: _.z,
            u: _.u.neg(),
            t: _.t,
        };
    }

    /// Complete Jacobi quartic unified addition in extended coordinates (E, Z, U, T):
    /// Given P1 = (E1, Z1, U1, T1) and P2 = (E2, Z2, U2, T2) on e^2 = delta*u^4 - 2*a*u^2 + 1:
    /// u_three = (u_one*e2 + u_two*e1) / (1 - delta*u_one^2*u_two^2)
    /// e3 = ((1 + delta*u_one^2*u_two^2)*(e1*e2 - 2*a*u_one*u_two) + 2*delta*u_one*u_two*(u_one^2 + u_two^2)) / (1 - delta*u_one^2*u_two^2)^2
    pub fn add(_: DoubleOddProjective, other: DoubleOddProjective): DoubleOddProjective {
        let z1z2 = _.z.mul(other.z);
        let z1z2_sq = z1z2.square();
        let t1t2 = _.t.mul(other.t);
        let delta_t1t2 = _.cfg.delta.mul(t1t2);

        let denom = z1z2_sq.sub(delta_t1t2);
        let sum_d = z1z2_sq.add(delta_t1t2);

        let u1_e2 = _.u.mul(other.e).mul(_.z);
        let u2_e1 = other.u.mul(_.e).mul(other.z);
        let u_three = u1_e2.add(u2_e1);

        let u1u2 = _.u.mul(other.u);
        let e1e2 = _.e.mul(other.e);
        let two_a_u1u2_z1z2 = _.cfg.coeff_a.double().mul(u1u2).mul(z1z2);
        let term1 = sum_d.mul(e1e2.sub(two_a_u1u2_z1z2));

        let z1_sq = _.z.square();
        let z2_sq = other.z.square();
        let cross_t = _.t.mul(z2_sq).add(other.t.mul(z1_sq));
        let term2 = _.cfg.delta.double().mul(u1u2).mul(z1z2).mul(cross_t);

        let e3 = term1.add(term2);
        let z3 = denom;
        let t3 = u_three.square();
        return DoubleOddProjective {
            cfg: _.cfg,
            e: e3,
            z: z3,
            u: u_three,
            t: t3,
        };
    }

    pub fn sub(_: DoubleOddProjective, other: DoubleOddProjective): DoubleOddProjective {
        return _.add(other.neg());
    }

    /// Complete doubling on Jacobi quartic:
    /// u_three = 2*u*e / (1 - delta*u^4)
    /// e3 = ((1 + delta*u^4)*(e^2 - 2*a*u^2) + 4*delta*u^4) / (1 - delta*u^4)^2
    pub fn double(_: DoubleOddProjective): DoubleOddProjective {
        let z2 = _.z.square();
        let z4 = z2.square();
        let t2 = _.t.square();
        let delta_t2 = _.cfg.delta.mul(t2);

        let denom = z4.sub(delta_t2);
        let sum_d = z4.add(delta_t2);

        let u_three = _.u.mul(_.e).mul(_.z).double();
        let e2 = _.e.square();
        let two_a_t_z2 = _.cfg.coeff_a.double().mul(_.t).mul(z2);
        let term1 = sum_d.mul(e2.sub(two_a_t_z2));
        let term2 = delta_t2.double().double().mul(z4);

        let e3 = term1.add(term2);
        let z3 = denom;
        let t3 = u_three.square();
        return DoubleOddProjective {
            cfg: _.cfg,
            e: e3,
            z: z3,
            u: u_three,
            t: t3,
        };
    }

    pub fn addMixed(_: DoubleOddProjective, other: DoubleOddAffine): DoubleOddProjective {
        return _.add(other.intoGroup());
    }

    pub fn subMixed(_: DoubleOddProjective, other: DoubleOddAffine): DoubleOddProjective {
        return _.add(other.neg().intoGroup());
    }

    pub fn intoAffine(_: DoubleOddProjective): DoubleOddAffine {
        if (_.z.isZero()) return DoubleOddAffine.identity(_.cfg);
        if (_.z.isOne()) return DoubleOddAffine.newUnchecked(_.cfg, _.e, _.u);
        let z_inv = _.z.inverse() catch return DoubleOddAffine.identity(_.cfg);
        let z_inv2 = z_inv.square();
        return DoubleOddAffine.newUnchecked(_.cfg, _.e.mul(z_inv2), _.u.mul(z_inv));
    }

    pub fn mulBigInt(_: DoubleOddProjective, scalar: U256): DoubleOddProjective {
        let res = DoubleOddProjective.zero(_.cfg);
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

    pub fn mulScalar(_: DoubleOddProjective, scalar: Fp): DoubleOddProjective {
        return _.mulBigInt(scalar.intoU256());
    }

    pub static fn normalizeBatch(alloc: std.mem.Allocator, points: []const DoubleOddProjective): DoubleOddError![]DoubleOddAffine {
        let out = unsafe { alloc.alloc(DoubleOddAffine, points.len) } catch return DoubleOddError.OutOfMemory;
        if (points.len == 0) return out;
        let zs = unsafe { alloc.alloc(Fp, points.len) } catch {
            unsafe { alloc.free(out); }
            return DoubleOddError.OutOfMemory;
        };
        defer { unsafe { alloc.free(zs); } }

        let i: usize = 0;
        while (i < points.len) {
            zs[i] = points[i].z;
            i += 1;
        }
        batchInversion(alloc, zs) catch {
            unsafe { alloc.free(out); }
            return DoubleOddError.InvalidPoint;
        };
        i = 0;
        while (i < points.len) {
            if (points[i].z.isZero()) {
                out[i] = DoubleOddAffine.identity(points[i].cfg);
            } else {
                let z_inv = zs[i];
                let z_inv2 = z_inv.square();
                out[i] = DoubleOddAffine.newUnchecked(points[i].cfg, points[i].e.mul(z_inv2), points[i].u.mul(z_inv));
            }
            i += 1;
        }
        return out;
    }
}

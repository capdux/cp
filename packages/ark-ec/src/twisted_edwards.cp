// packages/ark-ec/src/twisted_edwards.cp
// Ported from ark-ec@0.6.0 `src/models/twisted_edwards/`
// Twisted Edwards curve a*x^2 + y^2 = 1 + d*x^2*y^2: Affine, Extended Projective (X, Y, T, Z),
// Montgomery Curve conversion, and Canonical Serialization Flags.

import { U256, FpConfig, Fp, FieldError, batchInversion } from "./field.cp";

pub err TEError {
    InvalidPoint,
    NotOnCurve,
    NotInSubgroup,
    InvalidFlags,
    InvalidLength,
    OutOfMemory,
}

/// Serialization flags matching `ark-ec/src/models/twisted_edwards/serialization_flags.rs`.
pub enum TEFlags {
    XIsPositive,
    XIsNegative,
}

pub fn teFlagsFromByte(b: u8): TEError!TEFlags {
    let bit = b & 0x80;
    if (bit == 0x00) return TEFlags.XIsPositive;
    return TEFlags.XIsNegative;
}

pub fn teFlagsToByte(flags: TEFlags): u8 {
    switch (flags) {
        TEFlags.XIsPositive => return 0x00,
        TEFlags.XIsNegative => return 0x80,
    }
}

pub fn teFlagsIsNegative(flags: TEFlags): bool {
    switch (flags) {
        TEFlags.XIsNegative => return true,
        TEFlags.XIsPositive => return false,
    }
}

/// Configuration for a Twisted Edwards curve: a*x^2 + y^2 = 1 + d*x^2*y^2.
pub struct TECurveConfig {
    base_field: *const FpConfig;
    scalar_field: *const FpConfig;
    coeff_a: Fp;
    coeff_d: Fp;
    generator_x: Fp;
    generator_y: Fp;
    cofactor: U256;
    cofactor_is_one: bool;

    pub static fn init(
        base_field: *const FpConfig,
        scalar_field: *const FpConfig,
        coeff_a: Fp,
        coeff_d: Fp,
        gen_x: Fp,
        gen_y: Fp,
        cofactor: U256,
    ): TECurveConfig {
        return TECurveConfig {
            base_field: base_field,
            scalar_field: scalar_field,
            coeff_a: coeff_a,
            coeff_d: coeff_d,
            generator_x: gen_x,
            generator_y: gen_y,
            cofactor: cofactor,
            cofactor_is_one: cofactor.eq(U256.one()),
        };
    }

    pub fn mulByA(_: TECurveConfig, elem: Fp): Fp {
        return elem.mul(_.coeff_a);
    }

    pub fn mulByD(_: TECurveConfig, elem: Fp): Fp {
        return elem.mul(_.coeff_d);
    }
}

/// Affine point (x, y) on a Twisted Edwards curve. Identity is (0, 1).
pub struct TEAffine {
    cfg: *const TECurveConfig;
    x: Fp;
    y: Fp;

    pub static fn zero(cfg: *const TECurveConfig): TEAffine {
        return TEAffine {
            cfg: cfg,
            x: Fp.zero(cfg.base_field),
            y: Fp.one(cfg.base_field),
        };
    }

    pub static fn identity(cfg: *const TECurveConfig): TEAffine {
        return TEAffine.zero(cfg);
    }

    pub static fn generator(cfg: *const TECurveConfig): TEAffine {
        return TEAffine {
            cfg: cfg,
            x: cfg.generator_x,
            y: cfg.generator_y,
        };
    }

    pub static fn newUnchecked(cfg: *const TECurveConfig, x: Fp, y: Fp): TEAffine {
        return TEAffine { cfg: cfg, x: x, y: y };
    }

    pub static fn new(cfg: *const TECurveConfig, x: Fp, y: Fp): TEError!TEAffine {
        let p = TEAffine.newUnchecked(cfg, x, y);
        if (!p.isOnCurve()) return TEError.NotOnCurve;
        return p;
    }

    /// Recover point from y-coordinate and sign of x:
    /// a*x^2 + y^2 = 1 + d*x^2*y^2  =>  x^2 = (y^2 - 1) / (d*y^2 - a).
    pub static fn getPointFromYUnchecked(cfg: *const TECurveConfig, y: Fp, greatest: bool): TEError!TEAffine {
        let y2 = y.square();
        let one = Fp.one(cfg.base_field);
        let num = y2.sub(one);
        let den = cfg.mulByD(y2).sub(cfg.coeff_a);
        let den_inv = den.inverse() catch return TEError.NotOnCurve;
        let x2 = num.mul(den_inv);
        let x = x2.sqrt() catch return TEError.NotOnCurve;
        if (greatest != x.isLexicographicallyLargest()) {
            x = x.neg();
        }
        return TEAffine.newUnchecked(cfg, x, y);
    }

    pub fn isZero(_: TEAffine): bool {
        return _.x.isZero() && _.y.isOne();
    }

    pub fn isOnCurve(_: TEAffine): bool {
        let x2 = _.x.square();
        let y2 = _.y.square();
        let lhs = _.cfg.mulByA(x2).add(y2);
        let rhs = Fp.one(_.cfg.base_field).add(_.cfg.mulByD(x2.mul(y2)));
        return lhs.eq(rhs);
    }

    pub fn isInCorrectSubgroupAssumingOnCurve(_: TEAffine): bool {
        if (_.isZero()) return true;
        let res = _.intoGroup().mulBigInt(_.cfg.scalar_field.modulus);
        return res.isZero();
    }

    pub fn eq(_: TEAffine, other: TEAffine): bool {
        return _.x.eq(other.x) && _.y.eq(other.y);
    }

    pub fn neg(_: TEAffine): TEAffine {
        return TEAffine {
            cfg: _.cfg,
            x: _.x.neg(),
            y: _.y,
        };
    }

    pub fn intoGroup(_: TEAffine): TEProjective {
        return TEProjective {
            cfg: _.cfg,
            x: _.x,
            y: _.y,
            t: _.x.mul(_.y),
            z: Fp.one(_.cfg.base_field),
        };
    }

    pub fn clearCofactor(_: TEAffine): TEAffine {
        if (_.isZero() || _.cfg.cofactor_is_one) return _;
        return _.intoGroup().mulBigInt(_.cfg.cofactor).intoAffine();
    }

    pub fn mulBigInt(_: TEAffine, scalar: U256): TEProjective {
        return _.intoGroup().mulBigInt(scalar);
    }

    /// Compressed canonical serialization (32 bytes: y in LE with sign bit of x in top bit).
    pub fn serializeCompressed(_: TEAffine): [32]u8 {
        let out = _.y.intoU256().toLeBytes();
        let flag = TEFlags.XIsPositive;
        if (_.x.isLexicographicallyLargest()) {
            flag = TEFlags.XIsNegative;
        }
        out[31] |= teFlagsToByte(flag);
        return out;
    }

    pub static fn deserializeCompressed(cfg: *const TECurveConfig, bytes: []const u8): TEError!TEAffine {
        if (bytes.len != 32) return TEError.InvalidLength;
        let flags = try teFlagsFromByte(bytes[31]);
        let copy: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 32) {
            copy[i] = bytes[i];
            i += 1;
        }
        copy[31] &= 0x7F;
        let y_u = U256.fromLeBytes(copy[0..32]) catch return TEError.InvalidPoint;
        if (y_u.ge(cfg.base_field.modulus)) return TEError.InvalidPoint;
        let y = Fp.fromU256(cfg.base_field, y_u);
        return try TEAffine.getPointFromYUnchecked(cfg, y, teFlagsIsNegative(flags));
    }

    /// Uncompressed serialization (64 bytes: x || y in little-endian).
    pub fn serializeUncompressed(_: TEAffine): [64]u8 {
        let out: [64]u8 = undefined;
        let xb = _.x.intoU256().toLeBytes();
        let yb = _.y.intoU256().toLeBytes();
        let i: usize = 0;
        while (i < 32) {
            out[i] = xb[i];
            out[32 + i] = yb[i];
            i += 1;
        }
        return out;
    }

    pub static fn deserializeUncompressed(cfg: *const TECurveConfig, bytes: []const u8): TEError!TEAffine {
        if (bytes.len != 64) return TEError.InvalidLength;
        let x_u = U256.fromLeBytes(bytes[0..32]) catch return TEError.InvalidPoint;
        let y_u = U256.fromLeBytes(bytes[32..64]) catch return TEError.InvalidPoint;
        if (x_u.ge(cfg.base_field.modulus) || y_u.ge(cfg.base_field.modulus)) {
            return TEError.InvalidPoint;
        }
        let x = Fp.fromU256(cfg.base_field, x_u);
        let y = Fp.fromU256(cfg.base_field, y_u);
        return try TEAffine.new(cfg, x, y);
    }
}

/// Extended Twisted Edwards coordinates (X, Y, T, Z) where x = X/Z, y = Y/Z, x*y = T/Z.
pub struct TEProjective {
    cfg: *const TECurveConfig;
    x: Fp;
    y: Fp;
    t: Fp;
    z: Fp;

    pub static fn zero(cfg: *const TECurveConfig): TEProjective {
        return TEProjective {
            cfg: cfg,
            x: Fp.zero(cfg.base_field),
            y: Fp.one(cfg.base_field),
            t: Fp.zero(cfg.base_field),
            z: Fp.one(cfg.base_field),
        };
    }

    pub static fn generator(cfg: *const TECurveConfig): TEProjective {
        return TEAffine.generator(cfg).intoGroup();
    }

    pub static fn new(cfg: *const TECurveConfig, x: Fp, y: Fp, t: Fp, z: Fp): TEProjective {
        return TEProjective { cfg: cfg, x: x, y: y, t: t, z: z };
    }

    pub fn isZero(_: TEProjective): bool {
        return _.x.isZero() && _.y.eq(_.z);
    }

    pub fn eq(_: TEProjective, other: TEProjective): bool {
        return _.x.mul(other.z).eq(other.x.mul(_.z)) &&
            _.y.mul(other.z).eq(other.y.mul(_.z));
    }

    pub fn neg(_: TEProjective): TEProjective {
        return TEProjective {
            cfg: _.cfg,
            x: _.x.neg(),
            y: _.y,
            t: _.t.neg(),
            z: _.z,
        };
    }

    /// Extended Twisted Edwards doubling (dbl-2008-hwcd).
    pub fn double(_: TEProjective): TEProjective {
        let a = _.x.square();
        let b = _.y.square();
        let c = _.z.square().double();
        let d = _.cfg.mulByA(a);
        let e = _.x.add(_.y).square().sub(a).sub(b);
        let g = d.add(b);
        let f = g.sub(c);
        let h = d.sub(b);

        return TEProjective {
            cfg: _.cfg,
            x: e.mul(f),
            y: g.mul(h),
            t: e.mul(h),
            z: f.mul(g),
        };
    }

    /// Extended Twisted Edwards unified addition (add-2008-hwcd-3 / add-2008-hwcd).
    pub fn add(_: TEProjective, other: TEProjective): TEProjective {
        // Unified formula valid for arbitrary a and d:
        // A = X1*X2, B = Y1*Y2, C = d*T1*T2, D = Z1*Z2
        // E = (X1+Y1)*(X2+Y2) - A - B
        // F = D - C, G = D + C, H = B - a*A
        // X3 = E*F, Y3 = G*H, T3 = E*H, Z3 = F*G
        let a = _.x.mul(other.x);
        let b = _.y.mul(other.y);
        let c = _.cfg.mulByD(_.t.mul(other.t));
        let d = _.z.mul(other.z);
        let e = _.x.add(_.y).mul(other.x.add(other.y)).sub(a).sub(b);
        let f = d.sub(c);
        let g = d.add(c);
        let h = b.sub(_.cfg.mulByA(a));

        return TEProjective {
            cfg: _.cfg,
            x: e.mul(f),
            y: g.mul(h),
            t: e.mul(h),
            z: f.mul(g),
        };
    }

    pub fn sub(_: TEProjective, other: TEProjective): TEProjective {
        return _.add(other.neg());
    }

    /// Mixed addition: Extended Projective + Affine (Z2 = 1, T2 = x2*y2).
    pub fn addMixed(_: TEProjective, other: TEAffine): TEProjective {
        let a = _.x.mul(other.x);
        let b = _.y.mul(other.y);
        let t2 = other.x.mul(other.y);
        let c = _.cfg.mulByD(_.t.mul(t2));
        let d = _.z;
        let e = _.x.add(_.y).mul(other.x.add(other.y)).sub(a).sub(b);
        let f = d.sub(c);
        let g = d.add(c);
        let h = b.sub(_.cfg.mulByA(a));

        return TEProjective {
            cfg: _.cfg,
            x: e.mul(f),
            y: g.mul(h),
            t: e.mul(h),
            z: f.mul(g),
        };
    }

    pub fn subMixed(_: TEProjective, other: TEAffine): TEProjective {
        return _.addMixed(other.neg());
    }

    pub fn intoAffine(_: TEProjective): TEAffine {
        if (_.z.isZero()) return TEAffine.zero(_.cfg);
        if (_.z.isOne()) return TEAffine.newUnchecked(_.cfg, _.x, _.y);
        let z_inv = _.z.inverse() catch return TEAffine.zero(_.cfg);
        return TEAffine.newUnchecked(_.cfg, _.x.mul(z_inv), _.y.mul(z_inv));
    }

    pub fn mulBigInt(_: TEProjective, scalar: U256): TEProjective {
        let res = TEProjective.zero(_.cfg);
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

    pub fn mulScalar(_: TEProjective, scalar: Fp): TEProjective {
        return _.mulBigInt(scalar.intoU256());
    }

    /// Batch normalization via Montgomery's trick.
    pub static fn normalizeBatch(alloc: std.mem.Allocator, points: []const TEProjective): TEError![]TEAffine {
        let out = unsafe { alloc.alloc(TEAffine, points.len) } catch return TEError.OutOfMemory;
        if (points.len == 0) return out;
        let zs = unsafe { alloc.alloc(Fp, points.len) } catch {
            unsafe { alloc.free(out); }
            return TEError.OutOfMemory;
        };
        defer { unsafe { alloc.free(zs); } }

        let i: usize = 0;
        while (i < points.len) {
            zs[i] = points[i].z;
            i += 1;
        }
        batchInversion(alloc, zs) catch {
            unsafe { alloc.free(out); }
            return TEError.InvalidPoint;
        };
        i = 0;
        while (i < points.len) {
            if (points[i].z.isZero()) {
                out[i] = TEAffine.zero(points[i].cfg);
            } else {
                out[i] = TEAffine.newUnchecked(points[i].cfg, points[i].x.mul(zs[i]), points[i].y.mul(zs[i]));
            }
            i += 1;
        }
        return out;
    }
}

/// Montgomery curve B*y^2 = x^3 + A*x^2 + x birationally equivalent to Twisted Edwards.
pub struct MontgomeryConfig {
    base_field: *const FpConfig;
    coeff_a: Fp;
    coeff_b: Fp;

    pub static fn fromTwistedEdwards(te: *const TECurveConfig): TEError!MontgomeryConfig {
        // A = 2*(a + d) / (a - d), B = 4 / (a - d)
        let a_minus_d = te.coeff_a.sub(te.coeff_d);
        let inv = a_minus_d.inverse() catch return TEError.InvalidPoint;
        let a_plus_d = te.coeff_a.add(te.coeff_d);
        let four = Fp.fromU64(te.base_field, 4);
        return MontgomeryConfig {
            base_field: te.base_field,
            coeff_a: a_plus_d.double().mul(inv),
            coeff_b: four.mul(inv),
        };
    }

    /// Map Twisted Edwards affine point (x, y) to Montgomery (u, v): u = (1+y)/(1-y), v = u/x.
    pub fn mapFromTE(_: MontgomeryConfig, p: TEAffine): TEError!MontgomeryPoint {
        let one = Fp.one(_.base_field);
        let denom = one.sub(p.y);
        let denom_inv = denom.inverse() catch return TEError.InvalidPoint;
        let u = one.add(p.y).mul(denom_inv);
        let x_inv = p.x.inverse() catch return TEError.InvalidPoint;
        let v = u.mul(x_inv);
        return MontgomeryPoint { u: u, v: v };
    }
}

pub struct MontgomeryPoint {
    u: Fp;
    v: Fp;
}

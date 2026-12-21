// packages/ark-ec/src/short_weierstrass.cp
// Ported from ark-ec@0.6.0 `src/models/short_weierstrass/`
// Short Weierstrass curve y^2 = x^3 + a*x + b: Affine, Jacobian Projective, XYZZ Bucket, and Serialization Flags.

import { U256, FpConfig, Fp, FieldError, batchInversion } from "./field.cp";

pub err SWError {
    InvalidPoint,
    NotOnCurve,
    NotInSubgroup,
    InvalidFlags,
    InvalidLength,
    OutOfMemory,
}

/// Serialization flags matching `ark-ec/src/models/short_weierstrass/serialization_flags.rs`.
pub enum SWFlags {
    YIsPositive,
    YIsNegative,
    PointAtInfinity,
}

pub fn swFlagsFromByte(b: u8): SWError!SWFlags {
    let bits = b & 0xC0;
    if (bits == 0x00) return SWFlags.YIsPositive;
    if (bits == 0x80) return SWFlags.YIsNegative;
    if (bits == 0x40) return SWFlags.PointAtInfinity;
    return SWError.InvalidFlags;
}

pub fn swFlagsToByte(flags: SWFlags): u8 {
    switch (flags) {
        SWFlags.YIsPositive => return 0x00,
        SWFlags.YIsNegative => return 0x80,
        SWFlags.PointAtInfinity => return 0x40,
    }
}

pub fn swFlagsIsInfinity(flags: SWFlags): bool {
    switch (flags) {
        SWFlags.PointAtInfinity => return true,
        else => return false,
    }
}

pub fn swFlagsIsNegative(flags: SWFlags): bool {
    switch (flags) {
        SWFlags.YIsNegative => return true,
        else => return false,
    }
}

/// Configuration for a Short Weierstrass curve E(F_p): y^2 = x^3 + a*x + b.
pub struct SWCurveConfig {
    base_field: *const FpConfig;
    scalar_field: *const FpConfig;
    coeff_a: Fp;
    coeff_b: Fp;
    coeff_a_is_zero: bool;
    generator_x: Fp;
    generator_y: Fp;
    cofactor: U256;
    cofactor_is_one: bool;

    pub static fn init(
        base_field: *const FpConfig,
        scalar_field: *const FpConfig,
        coeff_a: Fp,
        coeff_b: Fp,
        gen_x: Fp,
        gen_y: Fp,
        cofactor: U256,
    ): SWCurveConfig {
        return SWCurveConfig {
            base_field: base_field,
            scalar_field: scalar_field,
            coeff_a: coeff_a,
            coeff_b: coeff_b,
            coeff_a_is_zero: coeff_a.isZero(),
            generator_x: gen_x,
            generator_y: gen_y,
            cofactor: cofactor,
            cofactor_is_one: cofactor.eq(U256.one()),
        };
    }

    /// Evaluate rhs of curve equation: x^3 + a*x + b.
    pub fn evalRhs(_: SWCurveConfig, x: Fp): Fp {
        let x2 = x.square();
        let x3 = x2.mul(x);
        if (_.coeff_a_is_zero) {
            return x3.add(_.coeff_b);
        }
        return x3.add(_.coeff_a.mul(x)).add(_.coeff_b);
    }

    pub fn mulByA(_: SWCurveConfig, elem: Fp): Fp {
        if (_.coeff_a_is_zero) {
            return Fp.zero(_.base_field);
        }
        return elem.mul(_.coeff_a);
    }
}

/// Affine point (x, y) on a Short Weierstrass curve, with explicit infinity flag.
pub struct SWAffine {
    cfg: *const SWCurveConfig;
    x: Fp;
    y: Fp;
    infinity: bool;

    pub static fn identity(cfg: *const SWCurveConfig): SWAffine {
        return SWAffine {
            cfg: cfg,
            x: Fp.zero(cfg.base_field),
            y: Fp.zero(cfg.base_field),
            infinity: true,
        };
    }

    pub static fn zero(cfg: *const SWCurveConfig): SWAffine {
        return SWAffine.identity(cfg);
    }

    pub static fn generator(cfg: *const SWCurveConfig): SWAffine {
        return SWAffine {
            cfg: cfg,
            x: cfg.generator_x,
            y: cfg.generator_y,
            infinity: false,
        };
    }

    pub static fn newUnchecked(cfg: *const SWCurveConfig, x: Fp, y: Fp): SWAffine {
        return SWAffine {
            cfg: cfg,
            x: x,
            y: y,
            infinity: false,
        };
    }

    pub static fn new(cfg: *const SWCurveConfig, x: Fp, y: Fp): SWError!SWAffine {
        let p = SWAffine.newUnchecked(cfg, x, y);
        if (!p.isOnCurve()) return SWError.NotOnCurve;
        return p;
    }

    pub static fn getPointFromXUnchecked(cfg: *const SWCurveConfig, x: Fp, greatest: bool): SWError!SWAffine {
        let rhs = cfg.evalRhs(x);
        let y = rhs.sqrt() catch return SWError.NotOnCurve;
        let is_largest = y.isLexicographicallyLargest();
        if (greatest != is_largest) {
            y = y.neg();
        }
        return SWAffine.newUnchecked(cfg, x, y);
    }

    pub fn isZero(_: SWAffine): bool {
        return _.infinity;
    }

    pub fn isOnCurve(_: SWAffine): bool {
        if (_.infinity) return true;
        let lhs = _.y.square();
        let rhs = _.cfg.evalRhs(_.x);
        return lhs.eq(rhs);
    }

    pub fn isInCorrectSubgroupAssumingOnCurve(_: SWAffine): bool {
        if (_.infinity) return true;
        if (_.cfg.cofactor_is_one) return true;
        let res = _.intoGroup().mulBigInt(_.cfg.scalar_field.modulus);
        return res.isZero();
    }

    pub fn eq(_: SWAffine, other: SWAffine): bool {
        if (_.infinity && other.infinity) return true;
        if (_.infinity != other.infinity) return false;
        return _.x.eq(other.x) && _.y.eq(other.y);
    }

    pub fn neg(_: SWAffine): SWAffine {
        if (_.infinity) return _;
        return SWAffine {
            cfg: _.cfg,
            x: _.x,
            y: _.y.neg(),
            infinity: false,
        };
    }

    pub fn intoGroup(_: SWAffine): SWProjective {
        if (_.infinity) {
            return SWProjective.zero(_.cfg);
        }
        return SWProjective {
            cfg: _.cfg,
            x: _.x,
            y: _.y,
            z: Fp.one(_.cfg.base_field),
        };
    }

    pub fn clearCofactor(_: SWAffine): SWAffine {
        if (_.infinity || _.cfg.cofactor_is_one) return _;
        return _.intoGroup().mulBigInt(_.cfg.cofactor).intoAffine();
    }

    pub fn mulByCofactorToGroup(_: SWAffine): SWProjective {
        if (_.infinity) return SWProjective.zero(_.cfg);
        if (_.cfg.cofactor_is_one) return _.intoGroup();
        return _.intoGroup().mulBigInt(_.cfg.cofactor);
    }

    pub fn mulBigInt(_: SWAffine, scalar: U256): SWProjective {
        return _.intoGroup().mulBigInt(scalar);
    }

    /// Compressed canonical serialization (32 bytes little-endian with top 2 flag bits).
    pub fn serializeCompressed(_: SWAffine): [32]u8 {
        if (_.infinity) {
            let out: [32]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
            out[31] = swFlagsToByte(SWFlags.PointAtInfinity);
            return out;
        }
        let out = _.x.intoU256().toLeBytes();
        let flag = SWFlags.YIsPositive;
        if (_.y.isLexicographicallyLargest()) {
            flag = SWFlags.YIsNegative;
        }
        out[31] |= swFlagsToByte(flag);
        return out;
    }

    /// Deserialize compressed 32-byte canonical representation.
    pub static fn deserializeCompressed(cfg: *const SWCurveConfig, bytes: []const u8): SWError!SWAffine {
        if (bytes.len != 32) return SWError.InvalidLength;
        let flags = try swFlagsFromByte(bytes[31]);
        if (swFlagsIsInfinity(flags)) {
            let i: usize = 0;
            while (i < 31) {
                if (bytes[i] != 0) return SWError.InvalidPoint;
                i += 1;
            }
            if ((bytes[31] & 0x3F) != 0) return SWError.InvalidPoint;
            return SWAffine.identity(cfg);
        }
        let copy: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 32) {
            copy[i] = bytes[i];
            i += 1;
        }
        copy[31] &= 0x3F;
        let x_u = U256.fromLeBytes(copy[0..32]) catch return SWError.InvalidPoint;
        if (x_u.ge(cfg.base_field.modulus)) return SWError.InvalidPoint;
        let x = Fp.fromU256(cfg.base_field, x_u);
        return try SWAffine.getPointFromXUnchecked(cfg, x, swFlagsIsNegative(flags));
    }

    /// Uncompressed canonical serialization (64 bytes: x || y in little-endian, flag in byte 63).
    pub fn serializeUncompressed(_: SWAffine): [64]u8 {
        let out: [64]u8 = undefined;
        let i: usize = 0;
        while (i < 64) {
            out[i] = 0;
            i += 1;
        }
        if (_.infinity) {
            out[63] = swFlagsToByte(SWFlags.PointAtInfinity);
            return out;
        }
        let xb = _.x.intoU256().toLeBytes();
        let yb = _.y.intoU256().toLeBytes();
        i = 0;
        while (i < 32) {
            out[i] = xb[i];
            out[32 + i] = yb[i];
            i += 1;
        }
        return out;
    }

    pub static fn deserializeUncompressed(cfg: *const SWCurveConfig, bytes: []const u8): SWError!SWAffine {
        if (bytes.len != 64) return SWError.InvalidLength;
        let flags = try swFlagsFromByte(bytes[63]);
        if (swFlagsIsInfinity(flags)) {
            return SWAffine.identity(cfg);
        }
        let xb: [32]u8 = undefined;
        let yb: [32]u8 = undefined;
        let i: usize = 0;
        while (i < 32) {
            xb[i] = bytes[i];
            yb[i] = bytes[32 + i];
            i += 1;
        }
        yb[31] &= 0x3F;
        let x_u = U256.fromLeBytes(xb[0..32]) catch return SWError.InvalidPoint;
        let y_u = U256.fromLeBytes(yb[0..32]) catch return SWError.InvalidPoint;
        if (x_u.ge(cfg.base_field.modulus) || y_u.ge(cfg.base_field.modulus)) {
            return SWError.InvalidPoint;
        }
        let x = Fp.fromU256(cfg.base_field, x_u);
        let y = Fp.fromU256(cfg.base_field, y_u);
        return try SWAffine.new(cfg, x, y);
    }
}

/// Jacobian projective point (X, Y, Z) representing affine (X / Z^2, Y / Z^3) with infinity when Z == 0.
pub struct SWProjective {
    cfg: *const SWCurveConfig;
    x: Fp;
    y: Fp;
    z: Fp;

    pub static fn zero(cfg: *const SWCurveConfig): SWProjective {
        return SWProjective {
            cfg: cfg,
            x: Fp.one(cfg.base_field),
            y: Fp.one(cfg.base_field),
            z: Fp.zero(cfg.base_field),
        };
    }

    pub static fn generator(cfg: *const SWCurveConfig): SWProjective {
        return SWAffine.generator(cfg).intoGroup();
    }

    pub static fn new(cfg: *const SWCurveConfig, x: Fp, y: Fp, z: Fp): SWProjective {
        return SWProjective { cfg: cfg, x: x, y: y, z: z };
    }

    pub fn isZero(_: SWProjective): bool {
        return _.z.isZero();
    }

    pub fn isNormalized(_: SWProjective): bool {
        return _.z.isZero() || _.z.isOne();
    }

    pub fn eq(_: SWProjective, other: SWProjective): bool {
        if (_.isZero()) return other.isZero();
        if (other.isZero()) return false;
        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        if (!_.x.mul(z2z2).eq(other.x.mul(z1z1))) return false;
        let z1_cubed = z1z1.mul(_.z);
        let z2_cubed = z2z2.mul(other.z);
        return _.y.mul(z2_cubed).eq(other.y.mul(z1_cubed));
    }

    pub fn neg(_: SWProjective): SWProjective {
        if (_.isZero()) return _;
        return SWProjective {
            cfg: _.cfg,
            x: _.x,
            y: _.y.neg(),
            z: _.z,
        };
    }

    /// Jacobian doubling (dbl-2009-l when a == 0, dbl-2007-bl for general a).
    pub fn double(_: SWProjective): SWProjective {
        if (_.isZero()) return _;
        if (_.cfg.coeff_a_is_zero) {
            // http://www.hyperelliptic.org/EFD/g1p/auto-shortw-jacobian-0.html#doubling-dbl-2009-l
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
            return SWProjective { cfg: _.cfg, x: x3, y: y3, z: z3 };
        }
        // General a: dbl-2007-bl
        let xx = _.x.square();
        let yy = _.y.square();
        let yyyy = yy.square();
        let zz = _.z.square();
        let s = _.x.add(yy).square().sub(xx).sub(yyyy).double();
        let m = xx.double().add(xx).add(_.cfg.mulByA(zz.square()));
        let t = m.square().sub(s.double());
        let x3 = t;
        let yyyy8 = yyyy.double().double().double();
        let y3 = m.mul(s.sub(t)).sub(yyyy8);
        let z3 = _.y.add(_.z).square().sub(yy).sub(zz);
        return SWProjective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    /// Jacobian + Jacobian addition (add-2007-bl).
    pub fn add(_: SWProjective, other: SWProjective): SWProjective {
        if (_.isZero()) return other;
        if (other.isZero()) return _;

        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        let u_one = _.x.mul(z2z2);
        let u_two = other.x.mul(z1z1);
        let s1 = _.y.mul(other.z).mul(z2z2);
        let s2 = other.y.mul(_.z).mul(z1z1);

        if (u_one.eq(u_two)) {
            if (s1.eq(s2)) {
                return _.double();
            }
            return SWProjective.zero(_.cfg);
        }

        let h = u_two.sub(u_one);
        let i = h.double().square();
        let j = h.mul(i);
        let r = s2.sub(s1).double();
        let v = u_one.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(s1.mul(j).double());
        let z3 = _.z.add(other.z).square().sub(z1z1).sub(z2z2).mul(h);
        return SWProjective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    pub fn sub(_: SWProjective, other: SWProjective): SWProjective {
        return _.add(other.neg());
    }

    /// Mixed addition: Jacobian + Affine (madd-2007-bl).
    pub fn addMixed(_: SWProjective, other: SWAffine): SWProjective {
        if (other.isZero()) return _;
        if (_.isZero()) return other.intoGroup();

        let z1z1 = _.z.square();
        let u_two = other.x.mul(z1z1);
        let s2 = other.y.mul(_.z).mul(z1z1);

        if (_.x.eq(u_two)) {
            if (_.y.eq(s2)) {
                return _.double();
            }
            return SWProjective.zero(_.cfg);
        }

        let h = u_two.sub(_.x);
        let hh = h.square();
        let i = hh.double().double();
        let j = h.mul(i);
        let r = s2.sub(_.y).double();
        let v = _.x.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(_.y.mul(j).double());
        let z3 = _.z.add(h).square().sub(z1z1).sub(hh);
        return SWProjective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    pub fn subMixed(_: SWProjective, other: SWAffine): SWProjective {
        return _.addMixed(other.neg());
    }

    /// Convert to affine coordinates.
    pub fn intoAffine(_: SWProjective): SWAffine {
        if (_.isZero()) return SWAffine.identity(_.cfg);
        if (_.z.isOne()) return SWAffine.newUnchecked(_.cfg, _.x, _.y);
        let z_inv = _.z.inverse() catch return SWAffine.identity(_.cfg);
        let z_inv2 = z_inv.square();
        let z_inv3 = z_inv2.mul(z_inv);
        return SWAffine.newUnchecked(_.cfg, _.x.mul(z_inv2), _.y.mul(z_inv3));
    }

    /// Scalar multiplication by a 256-bit unsigned integer (double-and-add).
    pub fn mulBigInt(_: SWProjective, scalar: U256): SWProjective {
        let res = SWProjective.zero(_.cfg);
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

    pub fn mulScalar(_: SWProjective, scalar: Fp): SWProjective {
        return _.mulBigInt(scalar.intoU256());
    }

    /// Batch normalization using Montgomery's trick (single field inversion for N points).
    pub static fn normalizeBatch(alloc: std.mem.Allocator, points: []const SWProjective): SWError![]SWAffine {
        let out = unsafe { alloc.alloc(SWAffine, points.len) } catch return SWError.OutOfMemory;
        if (points.len == 0) return out;
        let zs = unsafe { alloc.alloc(Fp, points.len) } catch {
            unsafe { alloc.free(out); }
            return SWError.OutOfMemory;
        };
        defer { unsafe { alloc.free(zs); } }

        let i: usize = 0;
        while (i < points.len) {
            zs[i] = points[i].z;
            i += 1;
        }
        batchInversion(alloc, zs) catch {
            unsafe { alloc.free(out); }
            return SWError.InvalidPoint;
        };
        i = 0;
        while (i < points.len) {
            if (points[i].isZero()) {
                out[i] = SWAffine.identity(points[i].cfg);
            } else if (points[i].z.isOne()) {
                out[i] = SWAffine.newUnchecked(points[i].cfg, points[i].x, points[i].y);
            } else {
                let z_inv = zs[i];
                let z_inv2 = z_inv.square();
                let z_inv3 = z_inv2.mul(z_inv);
                out[i] = SWAffine.newUnchecked(points[i].cfg, points[i].x.mul(z_inv2), points[i].y.mul(z_inv3));
            }
            i += 1;
        }
        return out;
    }
}

/// XYZZ extended Jacobian bucket coordinates (X, Y, ZZ, ZZZ) for high-speed Pippenger MSM.
/// Mirrors `ark-ec/src/models/short_weierstrass/bucket.rs`.
pub struct SWBucket {
    cfg: *const SWCurveConfig;
    x: Fp;
    y: Fp;
    zz: Fp;
    zzz: Fp;

    pub static fn zero(cfg: *const SWCurveConfig): SWBucket {
        return SWBucket {
            cfg: cfg,
            x: Fp.one(cfg.base_field),
            y: Fp.one(cfg.base_field),
            zz: Fp.zero(cfg.base_field),
            zzz: Fp.zero(cfg.base_field),
        };
    }

    pub static fn fromAffine(p: SWAffine): SWBucket {
        if (p.isZero()) return SWBucket.zero(p.cfg);
        return SWBucket {
            cfg: p.cfg,
            x: p.x,
            y: p.y,
            zz: Fp.one(p.cfg.base_field),
            zzz: Fp.one(p.cfg.base_field),
        };
    }

    pub fn isZero(_: SWBucket): bool {
        return _.zz.isZero();
    }

    pub fn neg(_: SWBucket): SWBucket {
        if (_.isZero()) return _;
        return SWBucket {
            cfg: _.cfg,
            x: _.x,
            y: _.y.neg(),
            zz: _.zz,
            zzz: _.zzz,
        };
    }

    /// XYZZ doubling (dbl-2008-s-1).
    pub fn double(_: SWBucket): SWBucket {
        if (_.isZero()) return _;
        let u = _.y.double();
        let v = u.square();
        let w = u.mul(v);
        let s = _.x.mul(v);
        let m = _.x.square().double().add(_.x.square());
        if (!_.cfg.coeff_a_is_zero) {
            m = m.add(_.cfg.mulByA(_.zz.square()));
        }
        let x3 = m.square().sub(s.double());
        let y3 = m.mul(s.sub(x3)).sub(w.mul(_.y));
        let zz3 = v.mul(_.zz);
        let zzz3 = w.mul(_.zzz);
        return SWBucket { cfg: _.cfg, x: x3, y: y3, zz: zz3, zzz: zzz3 };
    }

    /// XYZZ + Affine mixed addition (madd-2008-s).
    pub fn addAffine(_: SWBucket, other: SWAffine): SWBucket {
        if (other.isZero()) return _;
        if (_.isZero()) return SWBucket.fromAffine(other);

        let u_two = other.x.mul(_.zz);
        let s2 = other.y.mul(_.zzz);
        let p = u_two.sub(_.x);
        let r = s2.sub(_.y);
        if (p.isZero()) {
            if (r.isZero()) {
                return _.double();
            }
            return SWBucket.zero(_.cfg);
        }
        let pp = p.square();
        let ppp = p.mul(pp);
        let q = _.x.mul(pp);
        let x3 = r.square().sub(ppp).sub(q.double());
        let y3 = r.mul(q.sub(x3)).sub(_.y.mul(ppp));
        let zz3 = _.zz.mul(pp);
        let zzz3 = _.zzz.mul(ppp);
        return SWBucket { cfg: _.cfg, x: x3, y: y3, zz: zz3, zzz: zzz3 };
    }

    pub fn subAffine(_: SWBucket, other: SWAffine): SWBucket {
        return _.addAffine(other.neg());
    }

    /// XYZZ + XYZZ addition (add-2008-s).
    pub fn add(_: SWBucket, other: SWBucket): SWBucket {
        if (other.isZero()) return _;
        if (_.isZero()) return other;

        let u_one = _.x.mul(other.zz);
        let u_two = other.x.mul(_.zz);
        let s1 = _.y.mul(other.zzz);
        let s2 = other.y.mul(_.zzz);
        let p = u_two.sub(u_one);
        let r = s2.sub(s1);
        if (p.isZero()) {
            if (r.isZero()) {
                return _.double();
            }
            return SWBucket.zero(_.cfg);
        }
        let pp = p.square();
        let ppp = p.mul(pp);
        let q = u_one.mul(pp);
        let x3 = r.square().sub(ppp).sub(q.double());
        let y3 = r.mul(q.sub(x3)).sub(s1.mul(ppp));
        let zz3 = _.zz.mul(other.zz).mul(pp);
        let zzz3 = _.zzz.mul(other.zzz).mul(ppp);
        return SWBucket { cfg: _.cfg, x: x3, y: y3, zz: zz3, zzz: zzz3 };
    }

    /// Convert XYZZ bucket into standard Jacobian SWProjective.
    pub fn intoProjective(_: SWBucket): SWProjective {
        if (_.isZero()) return SWProjective.zero(_.cfg);
        // X_jac = X * ZZ, Y_jac = Y * ZZZ, Z_jac = ZZ (since X/ZZ = X*ZZ / ZZ^2, Y/ZZZ = Y*ZZZ / ZZ^3 when ZZZ^2 = ZZ^3)
        // More simply: convert via affine or exact projective lift:
        // Wait: in XYZZ, affine is (X/ZZ, Y/ZZZ) where ZZ = Z^2, ZZZ = Z^3.
        // Thus Z_jac = ZZZ / ZZ, or multiply X by ZZ^2? Even simpler: X_jac = X * ZZ * ZZ, Y_jac = Y * ZZZ^2?
        // Verify: (X * ZZZ^2) / (ZZ * ZZZ)^2 = X / ZZ^2 != X/ZZ.
        // Correct lift: let z_jac = ZZZ, then z_jac^2 = ZZZ^2 = ZZ^3, so X_jac = X * ZZ^2 gives X_jac/z_jac^2 = X*ZZ^2 / ZZ^3 = X/ZZ!
        // And z_jac^3 = ZZZ^3, so Y_jac = Y * ZZZ^2 gives Y_jac/z_jac^3 = Y / ZZZ!
        let zz2 = _.zz.square();
        let zzz2 = _.zzz.square();
        return SWProjective {
            cfg: _.cfg,
            x: _.x.mul(zz2),
            y: _.y.mul(zzz2),
            z: _.zzz,
        };
    }

    pub fn intoAffine(_: SWBucket): SWAffine {
        if (_.isZero()) return SWAffine.identity(_.cfg);
        let zz_inv = _.zz.inverse() catch return SWAffine.identity(_.cfg);
        let zzz_inv = _.zzz.inverse() catch return SWAffine.identity(_.cfg);
        return SWAffine.newUnchecked(_.cfg, _.x.mul(zz_inv), _.y.mul(zzz_inv));
    }
}

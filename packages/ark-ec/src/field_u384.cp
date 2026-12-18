// packages/ark-ec/src/field_u384.cp
// 384-bit multi-precision arithmetic (U384), Montgomery prime field Fp384, quadratic extension Fp384_2,
// and Short Weierstrass / Twisted Edwards curve models over 384-bit prime fields (for BLS12-381, P-384, BW6).

import { FieldError } from "./field.cp";

/// 384-bit unsigned integer stored as 6 little-endian 64-bit limbs.
pub struct U384 {
    limbs: [6]u64 = [0, 0, 0, 0, 0, 0];

    pub static fn zero(): U384 {
        return U384 { limbs: [0, 0, 0, 0, 0, 0] };
    }

    pub static fn one(): U384 {
        return U384 { limbs: [1, 0, 0, 0, 0, 0] };
    }

    pub static fn fromU64(v: u64): U384 {
        return U384 { limbs: [v, 0, 0, 0, 0, 0] };
    }

    pub static fn fromLimbs(l0: u64, l1: u64, l2: u64, l3: u64, l4: u64, l5: u64): U384 {
        return U384 { limbs: [l0, l1, l2, l3, l4, l5] };
    }

    pub static fn fromBeBytes(bytes: []const u8): FieldError!U384 {
        if (bytes.len != 48) return FieldError.InvalidEncoding;
        let limbs: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 6) {
            let base: usize = (5 - i) * 8;
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v = (v << 8) | (@as(u64, bytes[base + j]));
                j += 1;
            }
            limbs[i] = v;
            i += 1;
        }
        return U384 { limbs: limbs };
    }

    pub static fn fromLeBytes(bytes: []const u8): FieldError!U384 {
        if (bytes.len != 48) return FieldError.InvalidEncoding;
        let limbs: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 6) {
            let base: usize = i * 8;
            let v: u64 = 0;
            let j: usize = 0;
            while (j < 8) {
                v |= (@as(u64, bytes[base + j])) << @intCast(j * 8);
                j += 1;
            }
            limbs[i] = v;
            i += 1;
        }
        return U384 { limbs: limbs };
    }

    pub fn toBeBytes(_: U384): [48]u8 {
        let out: [48]u8 = undefined;
        let i: usize = 0;
        while (i < 6) {
            let limb = _.limbs[5 - i];
            let j: usize = 0;
            while (j < 8) {
                out[i * 8 + j] = @truncate(limb >> @intCast((7 - j) * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    pub fn toLeBytes(_: U384): [48]u8 {
        let out: [48]u8 = undefined;
        let i: usize = 0;
        while (i < 6) {
            let limb = _.limbs[i];
            let j: usize = 0;
            while (j < 8) {
                out[i * 8 + j] = @truncate(limb >> @intCast(j * 8));
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    pub fn isZero(_: U384): bool {
        return (_.limbs[0] | _.limbs[1] | _.limbs[2] | _.limbs[3] | _.limbs[4] | _.limbs[5]) == 0;
    }

    pub fn isOdd(_: U384): bool {
        return (_.limbs[0] & 1) == 1;
    }

    pub fn eq(_: U384, other: U384): bool {
        let i: usize = 0;
        while (i < 6) {
            if (_.limbs[i] != other.limbs[i]) return false;
            i += 1;
        }
        return true;
    }

    pub fn cmp(_: U384, other: U384): i8 {
        let i: usize = 6;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] < other.limbs[i]) return -1;
            if (_.limbs[i] > other.limbs[i]) return 1;
        }
        return 0;
    }

    pub fn lt(_: U384, other: U384): bool {
        return _.cmp(other) < 0;
    }

    pub fn ge(_: U384, other: U384): bool {
        return _.cmp(other) >= 0;
    }

    pub fn gt(_: U384, other: U384): bool {
        return _.cmp(other) > 0;
    }

    pub fn bit(_: U384, idx: usize): bool {
        if (idx >= 384) return false;
        let limb_idx = idx >> 6;
        let bit_idx: u6 = @intCast(idx & 63);
        return ((_.limbs[limb_idx] >> bit_idx) & 1) == 1;
    }

    pub fn numBits(_: U384): usize {
        let i: usize = 6;
        while (i > 0) {
            i -= 1;
            if (_.limbs[i] != 0) {
                let lz: usize = @clz(_.limbs[i]);
                return i * 64 + (64 - lz);
            }
        }
        return 0;
    }

    pub fn trailingZeros(_: U384): usize {
        let i: usize = 0;
        while (i < 6) {
            if (_.limbs[i] != 0) {
                let tz: usize = @ctz(_.limbs[i]);
                return i * 64 + tz;
            }
            i += 1;
        }
        return 384;
    }

    pub fn shr1(_: U384): U384 {
        let out: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 5) {
            out[i] = (_.limbs[i] >> 1) | (_.limbs[i + 1] << 63);
            i += 1;
        }
        out[5] = _.limbs[5] >> 1;
        return U384 { limbs: out };
    }

    pub fn shl1(_: U384): U384 {
        let out: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 5;
        while (i > 0) {
            out[i] = (_.limbs[i] << 1) | (_.limbs[i - 1] >> 63);
            i -= 1;
        }
        out[0] = _.limbs[0] << 1;
        return U384 { limbs: out };
    }

    pub fn shr(_: U384, shift: usize): U384 {
        if (shift >= 384) return U384.zero();
        let word_shift = shift >> 6;
        let bit_shift: u6 = @intCast(shift & 63);
        let out: [6]u64 = [0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i + word_shift < 6) {
            out[i] = _.limbs[i + word_shift] >> bit_shift;
            if (bit_shift != 0 && i + word_shift + 1 < 6) {
                let inv: u6 = @intCast(64 - @as(usize, bit_shift));
                out[i] |= _.limbs[i + word_shift + 1] << inv;
            }
            i += 1;
        }
        return U384 { limbs: out };
    }

    pub fn addWithCarry(_: U384, other: U384): AddResult384 {
        let out: [6]u64 = [0, 0, 0, 0, 0, 0];
        let carry: u128 = 0;
        let i: usize = 0;
        while (i < 6) {
            let sum: u128 = @as(u128, _.limbs[i]) + @as(u128, other.limbs[i]) + carry;
            out[i] = @truncate(sum);
            carry = sum >> 64;
            i += 1;
        }
        return AddResult384 { value: U384 { limbs: out }, carry: carry != 0 };
    }

    pub fn subWithBorrow(_: U384, other: U384): SubResult384 {
        let out: [6]u64 = [0, 0, 0, 0, 0, 0];
        let borrow: u128 = 0;
        let i: usize = 0;
        while (i < 6) {
            let lhs: u128 = @as(u128, _.limbs[i]);
            let rhs: u128 = @as(u128, other.limbs[i]) + borrow;
            if (lhs >= rhs) {
                out[i] = @truncate(lhs - rhs);
                borrow = 0;
            } else {
                out[i] = @truncate(((@as(u128, 1) << 64) + lhs) - rhs);
                borrow = 1;
            }
            i += 1;
        }
        return SubResult384 { value: U384 { limbs: out }, borrow: borrow != 0 };
    }

    pub fn addWrapping(_: U384, other: U384): U384 {
        return _.addWithCarry(other).value;
    }

    pub fn subWrapping(_: U384, other: U384): U384 {
        return _.subWithBorrow(other).value;
    }

    /// Full 384x384 -> 768-bit schoolbook multiplication (12 little-endian u64 limbs).
    pub fn mulWide(_: U384, other: U384): [12]u64 {
        let out: [12]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 6) {
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 6) {
                let prod: u128 = @as(u128, _.limbs[i]) * @as(u128, other.limbs[j]) +
                    @as(u128, out[i + j]) + carry;
                out[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            out[i + 6] = @truncate(carry);
            i += 1;
        }
        return out;
    }

    pub fn getWindow(_: U384, bit_offset: usize, width: usize): u64 {
        if (bit_offset >= 384 || width == 0) return 0;
        let shifted = _.shr(bit_offset);
        if (width >= 64) return shifted.limbs[0];
        let mask: u64 = (@as(u64, 1) << @intCast(width)) - 1;
        return shifted.limbs[0] & mask;
    }
}

pub struct AddResult384 {
    value: U384;
    carry: bool;
}

pub struct SubResult384 {
    value: U384;
    borrow: bool;
}

/// 384-bit Montgomery prime field configuration (supports BLS12-381 Fq, P-384 Fp, etc.).
pub struct Fp384Config {
    modulus: U384;
    inv: u64;
    r: U384;
    r2: U384;
    modulus_minus_one_div_two: U384;
    two_adicity: u32;
    trace: U384;

    pub static fn computeMontInv(m0: u64): u64 {
        let inv: u64 = 1;
        let i: usize = 0;
        while (i < 63) {
            inv = inv *% inv;
            inv = inv *% m0;
            i += 1;
        }
        return 0 -% inv;
    }

    pub static fn modReduceWide(wide: [12]u64, modulus: U384): U384 {
        let rem = U384.zero();
        let bit_idx: usize = 768;
        while (bit_idx > 0) {
            bit_idx -= 1;
            let limb_idx = bit_idx >> 6;
            let b_idx: u6 = @intCast(bit_idx & 63);
            let b: u64 = (wide[limb_idx] >> b_idx) & 1;

            let carry_top: bool = (rem.limbs[5] >> 63) != 0;
            rem = rem.shl1();
            rem.limbs[0] |= b;
            if (carry_top || rem.ge(modulus)) {
                rem = rem.subWrapping(modulus);
            }
        }
        return rem;
    }

    pub static fn init(modulus: U384): Fp384Config {
        let inv = Fp384Config.computeMontInv(modulus.limbs[0]);
        let r_wide: [12]u64 = [0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0];
        let r = Fp384Config.modReduceWide(r_wide, modulus);
        let r2 = Fp384Config.modReduceWide(r.mulWide(r), modulus);
        let pm1 = modulus.subWrapping(U384.one());
        let pm1_div2 = pm1.shr1();
        let s: u32 = @intCast(pm1.trailingZeros());
        let trace = pm1.shr(@as(usize, s));
        return Fp384Config {
            modulus: modulus,
            inv: inv,
            r: r,
            r2: r2,
            modulus_minus_one_div_two: pm1_div2,
            two_adicity: s,
            trace: trace,
        };
    }

    pub fn montReduce(_: Fp384Config, t_in: [12]u64): U384 {
        let t: [12]u64 = [t_in[0], t_in[1], t_in[2], t_in[3], t_in[4], t_in[5], t_in[6], t_in[7], t_in[8], t_in[9], t_in[10], t_in[11]];
        let i: usize = 0;
        while (i < 6) {
            let k: u64 = t[i] *% _.inv;
            let carry: u128 = 0;
            let j: usize = 0;
            while (j < 6) {
                let prod: u128 = @as(u128, k) * @as(u128, _.modulus.limbs[j]) +
                    @as(u128, t[i + j]) + carry;
                t[i + j] = @truncate(prod);
                carry = prod >> 64;
                j += 1;
            }
            let pos: usize = i + 6;
            while (carry != 0 && pos < 12) {
                let sum: u128 = @as(u128, t[pos]) + carry;
                t[pos] = @truncate(sum);
                carry = sum >> 64;
                pos += 1;
            }
            i += 1;
        }
        let res = U384 { limbs: [t[6], t[7], t[8], t[9], t[10], t[11]] };
        if (res.ge(_.modulus)) {
            return res.subWrapping(_.modulus);
        }
        return res;
    }

    pub fn toMont(_: Fp384Config, a: U384): U384 {
        let a_mod = a;
        if (a_mod.ge(_.modulus)) {
            let wide: [12]u64 = [a_mod.limbs[0], a_mod.limbs[1], a_mod.limbs[2], a_mod.limbs[3], a_mod.limbs[4], a_mod.limbs[5], 0, 0, 0, 0, 0, 0];
            a_mod = Fp384Config.modReduceWide(wide, _.modulus);
        }
        return _.montReduce(a_mod.mulWide(_.r2));
    }

    pub fn fromMont(_: Fp384Config, a_mont: U384): U384 {
        let wide: [12]u64 = [a_mont.limbs[0], a_mont.limbs[1], a_mont.limbs[2], a_mont.limbs[3], a_mont.limbs[4], a_mont.limbs[5], 0, 0, 0, 0, 0, 0];
        return _.montReduce(wide);
    }

    pub fn addMont(_: Fp384Config, a: U384, b: U384): U384 {
        let r = a.addWithCarry(b);
        if (r.carry || r.value.ge(_.modulus)) {
            return r.value.subWrapping(_.modulus);
        }
        return r.value;
    }

    pub fn subMont(_: Fp384Config, a: U384, b: U384): U384 {
        let r = a.subWithBorrow(b);
        if (r.borrow) {
            return r.value.addWrapping(_.modulus);
        }
        return r.value;
    }

    pub fn negMont(_: Fp384Config, a: U384): U384 {
        if (a.isZero()) return U384.zero();
        return _.modulus.subWrapping(a);
    }

    pub fn mulMont(_: Fp384Config, a: U384, b: U384): U384 {
        return _.montReduce(a.mulWide(b));
    }

    pub fn squareMont(_: Fp384Config, a: U384): U384 {
        return _.montReduce(a.mulWide(a));
    }

    pub fn powMont(_: Fp384Config, base: U384, exp: U384): U384 {
        let res = _.r;
        let bits = exp.numBits();
        let i: usize = bits;
        while (i > 0) {
            i -= 1;
            res = _.squareMont(res);
            if (exp.bit(i)) {
                res = _.mulMont(res, base);
            }
        }
        return res;
    }

    pub fn invMont(_: Fp384Config, a: U384): FieldError!U384 {
        if (a.isZero()) return FieldError.NotInvertible;
        let exp = _.modulus.subWrapping(U384.fromU64(2));
        return _.powMont(a, exp);
    }
}

/// 384-bit prime field element in Montgomery form.
pub struct Fp384 {
    cfg: *const Fp384Config;
    val: U384;

    pub static fn zero(cfg: *const Fp384Config): Fp384 {
        return Fp384 { cfg: cfg, val: U384.zero() };
    }

    pub static fn one(cfg: *const Fp384Config): Fp384 {
        return Fp384 { cfg: cfg, val: cfg.r };
    }

    pub static fn fromU64(cfg: *const Fp384Config, v: u64): Fp384 {
        return Fp384 { cfg: cfg, val: cfg.toMont(U384.fromU64(v)) };
    }

    pub static fn fromU384(cfg: *const Fp384Config, v: U384): Fp384 {
        return Fp384 { cfg: cfg, val: cfg.toMont(v) };
    }

    pub fn intoU384(_: Fp384): U384 {
        return _.cfg.fromMont(_.val);
    }

    pub fn isZero(_: Fp384): bool {
        return _.val.isZero();
    }

    pub fn isOne(_: Fp384): bool {
        return _.val.eq(_.cfg.r);
    }

    pub fn eq(_: Fp384, other: Fp384): bool {
        return _.val.eq(other.val);
    }

    pub fn add(_: Fp384, other: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.addMont(_.val, other.val) };
    }

    pub fn sub(_: Fp384, other: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.subMont(_.val, other.val) };
    }

    pub fn neg(_: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.negMont(_.val) };
    }

    pub fn double(_: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.addMont(_.val, _.val) };
    }

    pub fn mul(_: Fp384, other: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.mulMont(_.val, other.val) };
    }

    pub fn square(_: Fp384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.squareMont(_.val) };
    }

    pub fn pow(_: Fp384, exp: U384): Fp384 {
        return Fp384 { cfg: _.cfg, val: _.cfg.powMont(_.val, exp) };
    }

    pub fn inverse(_: Fp384): FieldError!Fp384 {
        let inv = try _.cfg.invMont(_.val);
        return Fp384 { cfg: _.cfg, val: inv };
    }

    pub fn legendre(_: Fp384): i8 {
        if (_.isZero()) return 0;
        let s = _.pow(_.cfg.modulus_minus_one_div_two);
        if (s.isOne()) return 1;
        return -1;
    }

    pub fn sqrt(_: Fp384): FieldError!Fp384 {
        if (_.isZero()) return _;
        if (_.legendre() != 1) return FieldError.NoSquareRoot;
        if (_.cfg.two_adicity == 1) {
            let exp = _.cfg.modulus.addWrapping(U384.one()).shr(2);
            let r = _.pow(exp);
            if (r.square().eq(_.*)) return r;
            return FieldError.NoSquareRoot;
        }
        return FieldError.NoSquareRoot;
    }
}

/// Short Weierstrass curve over 384-bit prime field (e.g., BLS12-381 G1).
pub struct SW384CurveConfig {
    base_field: *const Fp384Config;
    coeff_a: Fp384;
    coeff_b: Fp384;
    coeff_a_is_zero: bool;
    gen_x: Fp384;
    gen_y: Fp384;

    pub static fn init(
        base_field: *const Fp384Config,
        coeff_a: Fp384,
        coeff_b: Fp384,
        gen_x: Fp384,
        gen_y: Fp384,
    ): SW384CurveConfig {
        return SW384CurveConfig {
            base_field: base_field,
            coeff_a: coeff_a,
            coeff_b: coeff_b,
            coeff_a_is_zero: coeff_a.isZero(),
            gen_x: gen_x,
            gen_y: gen_y,
        };
    }

    pub fn evalRhs(_: SW384CurveConfig, x: Fp384): Fp384 {
        let x3 = x.square().mul(x);
        if (_.coeff_a_is_zero) return x3.add(_.coeff_b);
        return x3.add(_.coeff_a.mul(x)).add(_.coeff_b);
    }
}

pub struct SW384Affine {
    cfg: *const SW384CurveConfig;
    x: Fp384;
    y: Fp384;
    infinity: bool;

    pub static fn identity(cfg: *const SW384CurveConfig): SW384Affine {
        return SW384Affine {
            cfg: cfg,
            x: Fp384.zero(cfg.base_field),
            y: Fp384.zero(cfg.base_field),
            infinity: true,
        };
    }

    pub static fn generator(cfg: *const SW384CurveConfig): SW384Affine {
        return SW384Affine {
            cfg: cfg,
            x: cfg.gen_x,
            y: cfg.gen_y,
            infinity: false,
        };
    }

    pub fn isOnCurve(_: SW384Affine): bool {
        if (_.infinity) return true;
        return _.y.square().eq(_.cfg.evalRhs(_.x));
    }

    pub fn neg(_: SW384Affine): SW384Affine {
        if (_.infinity) return _;
        return SW384Affine { cfg: _.cfg, x: _.x, y: _.y.neg(), infinity: false };
    }

    pub fn intoProjective(_: SW384Affine): SW384Projective {
        if (_.infinity) return SW384Projective.zero(_.cfg);
        return SW384Projective {
            cfg: _.cfg,
            x: _.x,
            y: _.y,
            z: Fp384.one(_.cfg.base_field),
        };
    }
}

pub struct SW384Projective {
    cfg: *const SW384CurveConfig;
    x: Fp384;
    y: Fp384;
    z: Fp384;

    pub static fn zero(cfg: *const SW384CurveConfig): SW384Projective {
        return SW384Projective {
            cfg: cfg,
            x: Fp384.one(cfg.base_field),
            y: Fp384.one(cfg.base_field),
            z: Fp384.zero(cfg.base_field),
        };
    }

    pub fn isZero(_: SW384Projective): bool {
        return _.z.isZero();
    }

    pub fn eq(_: SW384Projective, other: SW384Projective): bool {
        if (_.isZero()) return other.isZero();
        if (other.isZero()) return false;
        let z1z1 = _.z.square();
        let z2z2 = other.z.square();
        if (!_.x.mul(z2z2).eq(other.x.mul(z1z1))) return false;
        return _.y.mul(z2z2).mul(other.z).eq(other.y.mul(z1z1).mul(_.z));
    }

    pub fn double(_: SW384Projective): SW384Projective {
        if (_.isZero()) return _;
        let xx = _.x.square();
        let yy = _.y.square();
        let yyyy = yy.square();
        let zz = _.z.square();
        let s = _.x.add(yy).square().sub(xx).sub(yyyy).double();
        let m = xx.double().add(xx);
        if (!_.cfg.coeff_a_is_zero) {
            m = m.add(_.cfg.coeff_a.mul(zz.square()));
        }
        let t = m.square().sub(s.double());
        let y3 = m.mul(s.sub(t)).sub(yyyy.double().double().double());
        let z3 = _.y.add(_.z).square().sub(yy).sub(zz);
        return SW384Projective { cfg: _.cfg, x: t, y: y3, z: z3 };
    }

    pub fn add(_: SW384Projective, other: SW384Projective): SW384Projective {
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
            return SW384Projective.zero(_.cfg);
        }
        let h = u_two.sub(u_one);
        let i = h.double().square();
        let j = h.mul(i);
        let r = s2.sub(s1).double();
        let v = u_one.mul(i);
        let x3 = r.square().sub(j).sub(v.double());
        let y3 = r.mul(v.sub(x3)).sub(s1.mul(j).double());
        let z3 = _.z.add(other.z).square().sub(z1z1).sub(z2z2).mul(h);
        return SW384Projective { cfg: _.cfg, x: x3, y: y3, z: z3 };
    }

    pub fn mulBigInt(_: SW384Projective, scalar: U384): SW384Projective {
        let res = SW384Projective.zero(_.cfg);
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

    pub fn intoAffine(_: SW384Projective): SW384Affine {
        if (_.isZero()) return SW384Affine.identity(_.cfg);
        let z_inv = _.z.inverse() catch return SW384Affine.identity(_.cfg);
        let z_inv2 = z_inv.square();
        let z_inv3 = z_inv2.mul(z_inv);
        return SW384Affine {
            cfg: _.cfg,
            x: _.x.mul(z_inv2),
            y: _.y.mul(z_inv3),
            infinity: false,
        };
    }
}

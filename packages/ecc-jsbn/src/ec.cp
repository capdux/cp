// Basic Elliptic Curve over prime field Fp, ported from ecc-jsbn (MIT) over jsbn BigInteger.
const std = @import("std");
import { BigInteger, nbv } from "jsbn";

pub fn zeroPadHex(allocator: std.mem.Allocator, hex: []const u8, target_len: usize): ![]u8 {
    if (hex.len >= target_len) return unsafe { allocator.dupe(u8, hex) };
    const pad = target_len - hex.len;
    let out = try unsafe { allocator.alloc(u8, target_len) };
    for (i of 0..pad) out[i] = '0';
    @memcpy(out[pad..target_len], hex);
    return out;
}

pub struct ECFieldElementFp {
    allocator: std.mem.Allocator,
    q: BigInteger,
    x: BigInteger,

    pub static fn init(allocator: std.mem.Allocator, q: &BigInteger, x: &BigInteger): !ECFieldElementFp {
        let qc = try q.clone(allocator);
        errdefer qc.deinit();
        let xc = try x.mod(allocator, q);
        return ECFieldElementFp{ allocator: allocator, q: qc, x: xc };
    }

    pub fn deinit(*_) {
        _.q.deinit();
        _.x.deinit();
    }

    pub fn clone(allocator: std.mem.Allocator): !ECFieldElementFp {
        const res = try ECFieldElementFp.init(allocator, &_.q, &_.x);
        return res;
    }

    pub fn equals(other: &ECFieldElementFp): bool {
        return _.q.equals(&other.q) && _.x.equals(&other.x);
    }

    pub fn toBigInteger(allocator: std.mem.Allocator): !BigInteger {
        return _.x.clone(allocator);
    }

    pub fn negate(allocator: std.mem.Allocator): !ECFieldElementFp {
        let neg = try _.x.negate(allocator);
        defer neg.deinit();
        let r = try neg.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn add(allocator: std.mem.Allocator, b: &ECFieldElementFp): !ECFieldElementFp {
        let sum = try _.x.add(allocator, &b.x);
        defer sum.deinit();
        let r = try sum.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn subtract(allocator: std.mem.Allocator, b: &ECFieldElementFp): !ECFieldElementFp {
        let diff = try _.x.subtract(allocator, &b.x);
        defer diff.deinit();
        let r = try diff.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn multiply(allocator: std.mem.Allocator, b: &ECFieldElementFp): !ECFieldElementFp {
        let prod = try _.x.multiply(allocator, &b.x);
        defer prod.deinit();
        let r = try prod.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn square(allocator: std.mem.Allocator): !ECFieldElementFp {
        let sq = try _.x.square(allocator);
        defer sq.deinit();
        let r = try sq.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn divide(allocator: std.mem.Allocator, b: &ECFieldElementFp): !ECFieldElementFp {
        let inv = try b.x.modInverse(allocator, &_.q);
        defer inv.deinit();
        let prod = try _.x.multiply(allocator, &inv);
        defer prod.deinit();
        let r = try prod.mod(allocator, &_.q);
        defer r.deinit();
        const res = try ECFieldElementFp.init(allocator, &_.q, &r);
        return res;
    }

    pub fn modDouble(allocator: std.mem.Allocator, val: &BigInteger): !BigInteger {
        let two_x = try val.shiftLeft(allocator, 1);
        if (two_x.compareTo(&_.q) >= 0) {
            let sub = try two_x.subtract(allocator, &_.q);
            two_x.deinit();
            return sub;
        }
        return two_x;
    }

    pub fn modMult(allocator: std.mem.Allocator, x1: &BigInteger, x2: &BigInteger): !BigInteger {
        let p = try x1.multiply(allocator, x2);
        defer p.deinit();
        const res = try p.mod(allocator, &_.q);
        return res;
    }

    pub fn lucasSequence(allocator: std.mem.Allocator, p_val: &BigInteger, q_val: &BigInteger, k: &BigInteger): !struct { u: BigInteger, v: BigInteger } {
        const n = k.bitLength();
        const s_signed = k.getLowestSetBit();
        const s: usize = if (s_signed < 0) 0 else usize(s_signed);

        let uh = try nbv(allocator, 1);
        errdefer uh.deinit();
        let vl = try nbv(allocator, 2);
        errdefer vl.deinit();
        let vh = try p_val.clone(allocator);
        errdefer vh.deinit();
        let ql = try nbv(allocator, 1);
        errdefer ql.deinit();
        let qh = try nbv(allocator, 1);
        errdefer qh.deinit();

        if (n > s + 1) {
            let j: usize = n - 1;
            while (j >= s + 1) {
                let nql = try _.modMult(allocator, &ql, &qh);
                ql.deinit();
                ql = nql;
                if (k.testBit(j)) {
                    let nqh = try _.modMult(allocator, &ql, q_val);
                    qh.deinit();
                    qh = nqh;
                    let nuh = try _.modMult(allocator, &uh, &vh);
                    uh.deinit();
                    uh = nuh;
                    let t1 = try vh.multiply(allocator, &vl);
                    defer t1.deinit();
                    let t2 = try p_val.multiply(allocator, &ql);
                    defer t2.deinit();
                    let t3 = try t1.subtract(allocator, &t2);
                    defer t3.deinit();
                    let nvl = try t3.mod(allocator, &_.q);
                    vl.deinit();
                    vl = nvl;
                    let v2 = try vh.square(allocator);
                    defer v2.deinit();
                    let qh2 = try qh.shiftLeft(allocator, 1);
                    defer qh2.deinit();
                    let v3 = try v2.subtract(allocator, &qh2);
                    defer v3.deinit();
                    let nvh = try v3.mod(allocator, &_.q);
                    vh.deinit();
                    vh = nvh;
                } else {
                    let nqh = try ql.clone(allocator);
                    qh.deinit();
                    qh = nqh;
                    let uu1 = try uh.multiply(allocator, &vl);
                    defer uu1.deinit();
                    let uu2 = try uu1.subtract(allocator, &ql);
                    defer uu2.deinit();
                    let nuh = try uu2.mod(allocator, &_.q);
                    uh.deinit();
                    uh = nuh;
                    let h1 = try vh.multiply(allocator, &vl);
                    defer h1.deinit();
                    let h2 = try p_val.multiply(allocator, &ql);
                    defer h2.deinit();
                    let h3 = try h1.subtract(allocator, &h2);
                    defer h3.deinit();
                    let nvh = try h3.mod(allocator, &_.q);
                    vh.deinit();
                    vh = nvh;
                    let l1 = try vl.square(allocator);
                    defer l1.deinit();
                    let ql2 = try ql.shiftLeft(allocator, 1);
                    defer ql2.deinit();
                    let l2 = try l1.subtract(allocator, &ql2);
                    defer l2.deinit();
                    let nvl = try l2.mod(allocator, &_.q);
                    vl.deinit();
                    vl = nvl;
                }
                if (j == s + 1) break;
                j -= 1;
            }
        }

        let ql_a = try _.modMult(allocator, &ql, &qh);
        ql.deinit();
        ql = ql_a;
        let qh_a = try _.modMult(allocator, &ql, q_val);
        qh.deinit();
        qh = qh_a;
        let u_a = try uh.multiply(allocator, &vl);
        defer u_a.deinit();
        let u_b = try u_a.subtract(allocator, &ql);
        defer u_b.deinit();
        let uh_a = try u_b.mod(allocator, &_.q);
        uh.deinit();
        uh = uh_a;
        let v_a = try vh.multiply(allocator, &vl);
        defer v_a.deinit();
        let v_b = try p_val.multiply(allocator, &ql);
        defer v_b.deinit();
        let v_c = try v_a.subtract(allocator, &v_b);
        defer v_c.deinit();
        let vl_a = try v_c.mod(allocator, &_.q);
        vl.deinit();
        vl = vl_a;
        let ql_b = try _.modMult(allocator, &ql, &qh);
        ql.deinit();
        ql = ql_b;

        for (step of 0..s) {
            * = step;
            let uh_s = try _.modMult(allocator, &uh, &vl);
            uh.deinit();
            uh = uh_s;
            let vl_sq = try vl.square(allocator);
            defer vl_sq.deinit();
            let ql2 = try ql.shiftLeft(allocator, 1);
            defer ql2.deinit();
            let vl_sub = try vl_sq.subtract(allocator, &ql2);
            defer vl_sub.deinit();
            let vl_s = try vl_sub.mod(allocator, &_.q);
            vl.deinit();
            vl = vl_s;
            let ql_s = try _.modMult(allocator, &ql, &ql);
            ql.deinit();
            ql = ql_s;
        }

        vh.deinit();
        ql.deinit();
        qh.deinit();
        return .{ .u = uh, .v = vl };
    }

    pub fn sqrt(allocator: std.mem.Allocator): !ECFieldElementFp? {
        if (!_.q.testBit(0)) return error.UnsupportedPrime;
        let one = try nbv(allocator, 1);
        defer one.deinit();

        // p mod 4 == 3
        if (_.q.testBit(1)) {
            let q_shr = try _.q.shiftRight(allocator, 2);
            defer q_shr.deinit();
            let exp = try q_shr.add(allocator, &one);
            defer exp.deinit();
            let z_val = try _.x.modPow(allocator, &exp, &_.q);
            defer z_val.deinit();
            let z = try ECFieldElementFp.init(allocator, &_.q, &z_val);
            let z2 = try z.square(allocator);
            defer z2.deinit();
            if (z2.equals(&_)) return z;
            z.deinit();
            return null;
        }

        // p mod 4 == 1 (Lucas sequence method)
        let q_minus_one = try _.q.subtract(allocator, &one);
        defer q_minus_one.deinit();
        let leg_exp = try q_minus_one.shiftRight(allocator, 1);
        defer leg_exp.deinit();
        let leg = try _.x.modPow(allocator, &leg_exp, &_.q);
        defer leg.deinit();
        if (!leg.equals(&one)) return null;

        let u_exp = try q_minus_one.shiftRight(allocator, 2);
        defer u_exp.deinit();
        let u_shl = try u_exp.shiftLeft(allocator, 1);
        defer u_shl.deinit();
        let k = try u_shl.add(allocator, &one);
        defer k.deinit();

        let two_q = try _.modDouble(allocator, &_.x);
        defer two_q.deinit();
        let four_q = try _.modDouble(allocator, &two_q);
        defer four_q.deinit();

        let seed: i32 = 2;
        while (seed < 2048) {
            let p_cand = try nbv(allocator, seed);
            defer p_cand.deinit();
            seed += 1;
            let p2 = try p_cand.square(allocator);
            defer p2.deinit();
            let disc = try p2.subtract(allocator, &four_q);
            defer disc.deinit();
            let d_leg = try disc.modPow(allocator, &leg_exp, &_.q);
            defer d_leg.deinit();
            if (!d_leg.equals(&q_minus_one)) continue;

            let luc = try _.lucasSequence(allocator, &p_cand, &_.x, &k);
            defer luc.u.deinit();
            let v_val = luc.v;
            let v2 = try _.modMult(allocator, &v_val, &v_val);
            defer v2.deinit();
            if (v2.equals(&four_q)) {
                let adj = if (v_val.testBit(0)) try v_val.add(allocator, &_.q) else try v_val.clone(allocator);
                v_val.deinit();
                defer adj.deinit();
                let half = try adj.shiftRight(allocator, 1);
                defer half.deinit();
                return try ECFieldElementFp.init(allocator, &_.q, &half);
            }
            v_val.deinit();
        }
        return null;
    }
}

pub struct ECPointFp {
    allocator: std.mem.Allocator,
    is_inf: bool,
    x: BigInteger,
    y: BigInteger,
    z: BigInteger,

    pub static fn init(allocator: std.mem.Allocator, x: &BigInteger, y: &BigInteger, z: &BigInteger): !ECPointFp {
        let xc = try x.clone(allocator);
        errdefer xc.deinit();
        let yc = try y.clone(allocator);
        errdefer yc.deinit();
        let zc = try z.clone(allocator);
        return ECPointFp{ allocator: allocator, is_inf: false, x: xc, y: yc, z: zc };
    }

    pub static fn initAffine(allocator: std.mem.Allocator, x: &BigInteger, y: &BigInteger): !ECPointFp {
        let one = try nbv(allocator, 1);
        defer one.deinit();
        return ECPointFp.init(allocator, x, y, &one);
    }

    pub static fn infinity(allocator: std.mem.Allocator): !ECPointFp {
        let z0 = try nbv(allocator, 0);
        errdefer z0.deinit();
        let y0 = try nbv(allocator, 0);
        errdefer y0.deinit();
        let x0 = try nbv(allocator, 0);
        return ECPointFp{ allocator: allocator, is_inf: true, x: x0, y: y0, z: z0 };
    }

    pub fn deinit(*_) {
        _.x.deinit();
        _.y.deinit();
        _.z.deinit();
    }

    pub fn clone(allocator: std.mem.Allocator): !ECPointFp {
        if (_.is_inf) return ECPointFp.infinity(allocator);
        const res = try ECPointFp.init(allocator, &_.x, &_.y, &_.z);
        return res;
    }

    pub fn isInfinity(): bool {
        if (_.is_inf) return true;
        return _.z.isZero() && !_.y.isZero();
    }

    pub fn getX(allocator: std.mem.Allocator, curve: &ECCurveFp): !ECFieldElementFp {
        let zinv = try _.z.modInverse(allocator, &curve.q);
        defer zinv.deinit();
        let prod = try _.x.multiply(allocator, &zinv);
        defer prod.deinit();
        let r = try prod.mod(allocator, &curve.q);
        defer r.deinit();
        return ECFieldElementFp.init(allocator, &curve.q, &r);
    }

    pub fn getY(allocator: std.mem.Allocator, curve: &ECCurveFp): !ECFieldElementFp {
        let zinv = try _.z.modInverse(allocator, &curve.q);
        defer zinv.deinit();
        let prod = try _.y.multiply(allocator, &zinv);
        defer prod.deinit();
        let r = try prod.mod(allocator, &curve.q);
        defer r.deinit();
        return ECFieldElementFp.init(allocator, &curve.q, &r);
    }

    pub fn equals(allocator: std.mem.Allocator, curve: &ECCurveFp, other: &ECPointFp): !bool {
        if (_.isInfinity()) return other.isInfinity();
        if (other.isInfinity()) return false;
        let a1 = try other.y.multiply(allocator, &_.z);
        defer a1.deinit();
        let a2 = try _.y.multiply(allocator, &other.z);
        defer a2.deinit();
        let a3 = try a1.subtract(allocator, &a2);
        defer a3.deinit();
        let u = try a3.mod(allocator, &curve.q);
        defer u.deinit();
        if (!u.isZero()) return false;

        let b1 = try other.x.multiply(allocator, &_.z);
        defer b1.deinit();
        let b2 = try _.x.multiply(allocator, &other.z);
        defer b2.deinit();
        let b3 = try b1.subtract(allocator, &b2);
        defer b3.deinit();
        let v = try b3.mod(allocator, &curve.q);
        defer v.deinit();
        return v.isZero();
    }

    pub fn negate(allocator: std.mem.Allocator, curve: &ECCurveFp): !ECPointFp {
        if (_.isInfinity()) return ECPointFp.infinity(allocator);
        let neg_y = try _.y.negate(allocator);
        defer neg_y.deinit();
        let ym = try neg_y.mod(allocator, &curve.q);
        defer ym.deinit();
        const res = try ECPointFp.init(allocator, &_.x, &ym, &_.z);
        return res;
    }

    pub fn twice(allocator: std.mem.Allocator, curve: &ECCurveFp): !ECPointFp {
        if (_.isInfinity()) return ECPointFp.infinity(allocator);
        if (_.y.signum() == 0) return ECPointFp.infinity(allocator);

        let three = try nbv(allocator, 3);
        defer three.deinit();
        let y1z1 = try _.y.multiply(allocator, &_.z);
        defer y1z1.deinit();
        let y1sqz1_raw = try y1z1.multiply(allocator, &_.y);
        defer y1sqz1_raw.deinit();
        let y1sqz1 = try y1sqz1_raw.mod(allocator, &curve.q);
        defer y1sqz1.deinit();

        let x1sq = try _.x.square(allocator);
        defer x1sq.deinit();
        let w_base = try x1sq.multiply(allocator, &three);
        defer w_base.deinit();
        let w = if (!curve.a.isZero()) blk: {
            let zsq = try _.z.square(allocator);
            defer zsq.deinit();
            let az = try zsq.multiply(allocator, &curve.a);
            defer az.deinit();
            let ws = try w_base.add(allocator, &az);
            defer ws.deinit();
            break :blk try ws.mod(allocator, &curve.q);
        } else try w_base.mod(allocator, &curve.q);
        defer w.deinit();

        // x3 = 2 * y1 * z1 * (w^2 - 8 * x1 * y1^2 * z1)
        let w2 = try w.square(allocator);
        defer w2.deinit();
        let x1_8 = try _.x.shiftLeft(allocator, 3);
        defer x1_8.deinit();
        let t_x = try x1_8.multiply(allocator, &y1sqz1);
        defer t_x.deinit();
        let t_x2 = try w2.subtract(allocator, &t_x);
        defer t_x2.deinit();
        let t_x3 = try t_x2.shiftLeft(allocator, 1);
        defer t_x3.deinit();
        let t_x4 = try t_x3.multiply(allocator, &y1z1);
        defer t_x4.deinit();
        let x3 = try t_x4.mod(allocator, &curve.q);
        defer x3.deinit();

        // y3 = 4 * y1^2 * z1 * (3 * w * x1 - 2 * y1^2 * z1) - w^3
        let w3x = try w.multiply(allocator, &three);
        defer w3x.deinit();
        let w3x1 = try w3x.multiply(allocator, &_.x);
        defer w3x1.deinit();
        let two_y = try y1sqz1.shiftLeft(allocator, 1);
        defer two_y.deinit();
        let y_sub = try w3x1.subtract(allocator, &two_y);
        defer y_sub.deinit();
        let y_shl = try y_sub.shiftLeft(allocator, 2);
        defer y_shl.deinit();
        let y_mul = try y_shl.multiply(allocator, &y1sqz1);
        defer y_mul.deinit();
        let w3 = try w2.multiply(allocator, &w);
        defer w3.deinit();
        let y_fin = try y_mul.subtract(allocator, &w3);
        defer y_fin.deinit();
        let y3 = try y_fin.mod(allocator, &curve.q);
        defer y3.deinit();

        // z3 = 8 * (y1 * z1)^3
        let yz2 = try y1z1.square(allocator);
        defer yz2.deinit();
        let yz3 = try yz2.multiply(allocator, &y1z1);
        defer yz3.deinit();
        let yz8 = try yz3.shiftLeft(allocator, 3);
        defer yz8.deinit();
        let z3 = try yz8.mod(allocator, &curve.q);
        defer z3.deinit();

        return ECPointFp.init(allocator, &x3, &y3, &z3);
    }

    pub fn add(allocator: std.mem.Allocator, curve: &ECCurveFp, b: &ECPointFp): !ECPointFp {
        if (_.isInfinity()) return b.clone(allocator);
        if (b.isInfinity()) return _.clone(allocator);

        let uu1 = try b.y.multiply(allocator, &_.z);
        defer uu1.deinit();
        let uu2 = try _.y.multiply(allocator, &b.z);
        defer uu2.deinit();
        let uu3 = try uu1.subtract(allocator, &uu2);
        defer uu3.deinit();
        let u = try uu3.mod(allocator, &curve.q);
        defer u.deinit();

        let v1 = try b.x.multiply(allocator, &_.z);
        defer v1.deinit();
        let v2 = try _.x.multiply(allocator, &b.z);
        defer v2.deinit();
        let v3_sub = try v1.subtract(allocator, &v2);
        defer v3_sub.deinit();
        let v = try v3_sub.mod(allocator, &curve.q);
        defer v.deinit();

        if (v.isZero()) {
            if (u.isZero()) return _.twice(allocator, curve);
            return ECPointFp.infinity(allocator);
        }

        let three = try nbv(allocator, 3);
        defer three.deinit();
        let vsq = try v.square(allocator);
        defer vsq.deinit();
        let vcube = try vsq.multiply(allocator, &v);
        defer vcube.deinit();
        let x1v2 = try _.x.multiply(allocator, &vsq);
        defer x1v2.deinit();
        let usq = try u.square(allocator);
        defer usq.deinit();
        let zu2 = try usq.multiply(allocator, &_.z);
        defer zu2.deinit();

        let two_x1v2 = try x1v2.shiftLeft(allocator, 1);
        defer two_x1v2.deinit();
        let xt1 = try zu2.subtract(allocator, &two_x1v2);
        defer xt1.deinit();
        let xt2 = try xt1.multiply(allocator, &b.z);
        defer xt2.deinit();
        let xt3 = try xt2.subtract(allocator, &vcube);
        defer xt3.deinit();
        let xt4 = try xt3.multiply(allocator, &v);
        defer xt4.deinit();
        let x3 = try xt4.mod(allocator, &curve.q);
        defer x3.deinit();

        let yt1 = try x1v2.multiply(allocator, &three);
        defer yt1.deinit();
        let yt2 = try yt1.multiply(allocator, &u);
        defer yt2.deinit();
        let y1v3 = try _.y.multiply(allocator, &vcube);
        defer y1v3.deinit();
        let yt3 = try yt2.subtract(allocator, &y1v3);
        defer yt3.deinit();
        let zu3 = try zu2.multiply(allocator, &u);
        defer zu3.deinit();
        let yt4 = try yt3.subtract(allocator, &zu3);
        defer yt4.deinit();
        let yt5 = try yt4.multiply(allocator, &b.z);
        defer yt5.deinit();
        let uv3 = try u.multiply(allocator, &vcube);
        defer uv3.deinit();
        let yt6 = try yt5.add(allocator, &uv3);
        defer yt6.deinit();
        let y3 = try yt6.mod(allocator, &curve.q);
        defer y3.deinit();

        let zt1 = try vcube.multiply(allocator, &_.z);
        defer zt1.deinit();
        let zt2 = try zt1.multiply(allocator, &b.z);
        defer zt2.deinit();
        let z3 = try zt2.mod(allocator, &curve.q);
        defer z3.deinit();

        return ECPointFp.init(allocator, &x3, &y3, &z3);
    }

    // Simple NAF (Non-Adjacent Form) scalar multiplication
    pub fn multiply(allocator: std.mem.Allocator, curve: &ECCurveFp, k: &BigInteger): !ECPointFp {
        if (_.isInfinity()) return ECPointFp.infinity(allocator);
        if (k.signum() == 0) return ECPointFp.infinity(allocator);

        let three = try nbv(allocator, 3);
        defer three.deinit();
        let h = try k.multiply(allocator, &three);
        defer h.deinit();

        let neg = try _.negate(allocator, curve);
        defer neg.deinit();
        let res = try _.clone(allocator);
        errdefer res.deinit();

        const h_bits = h.bitLength();
        if (h_bits >= 2) {
            let i: usize = h_bits - 2;
            while (i > 0) {
                let dbl = try res.twice(allocator, curve);
                res.deinit();
                res = dbl;
                const h_bit = h.testBit(i);
                const e_bit = k.testBit(i);
                if (h_bit != e_bit) {
                    let next = if (h_bit) try res.add(allocator, curve, &_) else try res.add(allocator, curve, &neg);
                    res.deinit();
                    res = next;
                }
                i -= 1;
            }
        }
        return res;
    }

    // Simultaneous multiplication: this * j + other * k
    pub fn multiplyTwo(allocator: std.mem.Allocator, curve: &ECCurveFp, j: &BigInteger, other: &ECPointFp, k: &BigInteger): !ECPointFp {
        const jl = j.bitLength();
        const kl = k.bitLength();
        const max_bits = if (jl > kl) jl else kl;
        let res = try ECPointFp.infinity(allocator);
        if (max_bits == 0) return res;
        errdefer res.deinit();

        let both = try _.add(allocator, curve, other);
        defer both.deinit();

        let idx: usize = max_bits;
        while (idx > 0) {
            idx -= 1;
            let dbl = try res.twice(allocator, curve);
            res.deinit();
            res = dbl;
            const jb = j.testBit(idx);
            const kb = k.testBit(idx);
            if (jb && kb) {
                let next = try res.add(allocator, curve, &both);
                res.deinit();
                res = next;
            } else if (jb) {
                let next = try res.add(allocator, curve, &_);
                res.deinit();
                res = next;
            } else if (kb) {
                let next = try res.add(allocator, curve, other);
                res.deinit();
                res = next;
            }
        }
        return res;
    }
}

pub struct ECCurveFp {
    allocator: std.mem.Allocator,
    q: BigInteger,
    a: BigInteger,
    b: BigInteger,

    pub static fn init(allocator: std.mem.Allocator, q: &BigInteger, a: &BigInteger, b: &BigInteger): !ECCurveFp {
        let qc = try q.clone(allocator);
        errdefer qc.deinit();
        let ac = try a.mod(allocator, q);
        errdefer ac.deinit();
        let bc = try b.mod(allocator, q);
        return ECCurveFp{ allocator: allocator, q: qc, a: ac, b: bc };
    }

    pub fn deinit(*_) {
        _.q.deinit();
        _.a.deinit();
        _.b.deinit();
    }

    pub fn equals(other: &ECCurveFp): bool {
        return _.q.equals(&other.q) && _.a.equals(&other.a) && _.b.equals(&other.b);
    }

    pub fn fromBigInteger(allocator: std.mem.Allocator, x: &BigInteger): !ECFieldElementFp {
        const res = try ECFieldElementFp.init(allocator, &_.q, x);
        return res;
    }

    pub static fn getInfinity(allocator: std.mem.Allocator): !ECPointFp {
        return ECPointFp.infinity(allocator);
    }

    pub fn encodePointHex(allocator: std.mem.Allocator, p: &ECPointFp): ![]u8 {
        if (p.isInfinity()) return unsafe { allocator.dupe(u8, "00") };
        let xf = try p.getX(allocator, _);
        defer xf.deinit();
        let yf = try p.getY(allocator, _);
        defer yf.deinit();
        const xh = try xf.x.toHex(allocator);
        defer { unsafe { allocator.free(xh); } }
        const yh = try yf.x.toHex(allocator);
        defer { unsafe { allocator.free(yh); } }
        const qh = try _.q.toHex(allocator);
        defer { unsafe { allocator.free(qh); } }
        let o_len = qh.len;
        if (o_len % 2 != 0) o_len += 1;
        const xp = try zeroPadHex(allocator, xh, o_len);
        defer { unsafe { allocator.free(xp); } }
        const yp = try zeroPadHex(allocator, yh, o_len);
        defer { unsafe { allocator.free(yp); } }
        let out = try unsafe { allocator.alloc(u8, 2 + o_len * 2) };
        out[0] = '0';
        out[1] = '4';
        @memcpy(out[2..(2 + o_len)], xp);
        @memcpy(out[(2 + o_len)..(2 + o_len * 2)], yp);
        return out;
    }

    pub fn encodeCompressedPointHex(allocator: std.mem.Allocator, p: &ECPointFp): ![]u8 {
        if (p.isInfinity()) return unsafe { allocator.dupe(u8, "00") };
        let xf = try p.getX(allocator, _);
        defer xf.deinit();
        let yf = try p.getY(allocator, _);
        defer yf.deinit();
        const xh = try xf.x.toHex(allocator);
        defer { unsafe { allocator.free(xh); } }
        const qh = try _.q.toHex(allocator);
        defer { unsafe { allocator.free(qh); } }
        let o_len = qh.len;
        if (o_len % 2 != 0) o_len += 1;
        const xp = try zeroPadHex(allocator, xh, o_len);
        defer { unsafe { allocator.free(xp); } }
        let out = try unsafe { allocator.alloc(u8, 2 + o_len) };
        out[0] = '0';
        out[1] = if (yf.x.isEven()) '2' else '3';
        @memcpy(out[2..(2 + o_len)], xp);
        return out;
    }

    pub fn decodePointHex(allocator: std.mem.Allocator, s: []const u8): !ECPointFp {
        if (s.len < 2) return error.InvalidPointHex;
        const prefix = std.fmt.parseInt(u8, s[0..2], 16) catch return error.InvalidPointHex;
        if (prefix == 0) return ECPointFp.infinity(allocator);
        if (prefix == 2 || prefix == 3) {
            const y_is_odd = (prefix == 3);
            let x_bi = try BigInteger.fromString(allocator, s[2..s.len], 16);
            defer x_bi.deinit();
            let x_fe = try _.fromBigInteger(allocator, &x_bi);
            defer x_fe.deinit();
            let a_fe = try _.fromBigInteger(allocator, &_.a);
            defer a_fe.deinit();
            let b_fe = try _.fromBigInteger(allocator, &_.b);
            defer b_fe.deinit();
            let x2 = try x_fe.square(allocator);
            defer x2.deinit();
            let x2a = try x2.add(allocator, &a_fe);
            defer x2a.deinit();
            let x3ax = try x_fe.multiply(allocator, &x2a);
            defer x3ax.deinit();
            let alpha = try x3ax.add(allocator, &b_fe);
            defer alpha.deinit();
            let beta = (try alpha.sqrt(allocator)) orelse return error.InvalidPointCompression;
            defer beta.deinit();
            if (beta.x.testBit(0) != y_is_odd) {
                let other_y = try _.q.subtract(allocator, &beta.x);
                defer other_y.deinit();
                return ECPointFp.initAffine(allocator, &x_fe.x, &other_y);
            }
            return ECPointFp.initAffine(allocator, &x_fe.x, &beta.x);
        }
        if (prefix == 4 || prefix == 6 || prefix == 7) {
            const coord_len = (s.len - 2) / 2;
            let x_bi = try BigInteger.fromString(allocator, s[2..(2 + coord_len)], 16);
            defer x_bi.deinit();
            let y_bi = try BigInteger.fromString(allocator, s[(2 + coord_len)..(2 + coord_len * 2)], 16);
            defer y_bi.deinit();
            return ECPointFp.initAffine(allocator, &x_bi, &y_bi);
        }
        return error.UnsupportedPointFormat;
    }
}

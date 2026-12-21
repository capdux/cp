// packages/elliptic/src/curve_edwards.cp
// Twisted Edwards elliptic curve: a * x^2 + y^2 = c^2 * (1 + d * x^2 * y^2) (mod p)
// Implements Ed25519 extended homogeneous coordinates (X:Y:Z:T) and general projective coordinates,
// point decompression (pointFromX / pointFromY), w-NAF mul, and JSF Shamir's trick mulAdd.

const std = @import("std");
import { BigUint, PrimeKind } from "./bigint_mod.cp";
import { EllipticError, Encoding, HashKind, getNAF, getJSF, toHex, toArray } from "./utils.cp";
import { BaseCurve, BaseCurveConfig, CurveType } from "./curve_base.cp";

pub struct EdwardsCurveConfig {
    pub prime_kind: PrimeKind = .P25519,
    pub p_hex: string,
    pub a_neg_one: bool = true,
    pub a_hex: string = "1",
    pub c_hex: string = "1",
    pub d_hex: string,
    pub n_hex: string,
    pub gx_hex: string,
    pub gy_hex: string,
    pub hash_kind: HashKind = .Sha256,
}

pub struct EdwardsCurve {
    pub base: BaseCurve,
    pub twisted: bool,
    pub m_one_a: bool,
    pub extended: bool,
    pub one_c: bool,
    pub a: BigUint,
    pub c: BigUint,
    pub c2: BigUint,
    pub d: BigUint,
    pub dd: BigUint,
    pub g: EdwardsPoint,

    pub static fn init(conf: EdwardsCurveConfig): EdwardsCurve! {
        const base = try BaseCurve.init(BaseCurveConfig{
            curve_type: .Edwards,
            prime_kind: conf.prime_kind,
            p_hex: conf.p_hex,
            n_hex: conf.n_hex,
            h_u64: 8,
            hash_kind: conf.hash_kind,
            maxwell_trick: false,
        });
        const a = if (conf.a_neg_one) base.p.subU64(1) else base.red.reduce(try BigUint.fromHex(conf.a_hex));
        const c = base.red.reduce(try BigUint.fromHex(conf.c_hex));
        const c2 = base.redSqr(c);
        const d = base.red.reduce(try BigUint.fromHex(conf.d_hex));
        const dd = base.redAdd(d, d);
        const gx = base.red.reduce(try BigUint.fromHex(conf.gx_hex));
        const gy = base.red.reduce(try BigUint.fromHex(conf.gy_hex));
        const gt = base.redMul(gx, gy);

        const m_one_a = conf.a_neg_one;
        const twisted = !a.isOne();
        const one_c = c.isOne();

        const g = EdwardsPoint{
            x: gx,
            y: gy,
            z: base.one,
            t: gt,
            z_one: true,
        };

        return EdwardsCurve{
            base: base,
            twisted: twisted,
            m_one_a: m_one_a,
            extended: m_one_a,
            one_c: one_c,
            a: a,
            c: c,
            c2: c2,
            d: d,
            dd: dd,
            g: g,
        };
    }

    pub fn mulA(num: BigUint): BigUint {
        if (_.m_one_a) return _.base.redNeg(num);
        return _.base.redMul(_.a, num);
    }

    pub fn mulC(num: BigUint): BigUint {
        if (_.one_c) return num;
        return _.base.redMul(_.c, num);
    }

    pub fn infinity(): EdwardsPoint {
        return EdwardsPoint.infinity();
    }

    pub fn point(x: BigUint, y: BigUint): EdwardsPoint {
        const rx = _.base.red.reduce(x);
        const ry = _.base.red.reduce(y);
        const rt = if (_.extended) _.base.redMul(rx, ry) else BigUint.zero();
        return EdwardsPoint{
            x: rx,
            y: ry,
            z: _.base.one,
            t: rt,
            z_one: true,
        };
    }

    pub fn pointProj(x: BigUint, y: BigUint, z: BigUint): EdwardsPoint {
        const rx = _.base.red.reduce(x);
        const ry = _.base.red.reduce(y);
        const rz = _.base.red.reduce(z);
        const z_one = rz.isOne();
        let rt = BigUint.zero();
        if (_.extended) {
            rt = _.base.redMul(rx, ry);
            if (!z_one) {
                const zinv = _.base.redInv(rz) catch BigUint.zero();
                rt = _.base.redMul(rt, zinv);
            }
        }
        return EdwardsPoint{
            x: rx,
            y: ry,
            z: rz,
            t: rt,
            z_one: z_one,
        };
    }

    // Recover point from x-coordinate and y-parity
    pub fn pointFromX(x_in: BigUint, odd: bool): EdwardsPoint! {
        const x = _.base.red.reduce(x_in);
        const x2 = _.base.redSqr(x);
        // a*x^2 + y^2 = c^2 * (1 + d*x^2*y^2)  =>  y^2 = (c^2 - a*x^2) / (1 - c^2*d*x^2)
        const rhs = _.base.redSub(_.c2, _.base.redMul(_.a, x2));
        const lhs = _.base.redSub(_.base.one, _.base.redMul(_.base.redMul(_.c2, _.d), x2));
        const lhs_inv = _.base.redInv(lhs) catch return EllipticError.InvalidPoint;
        const y2 = _.base.redMul(rhs, lhs_inv);

        const y_opt = _.base.redSqrt(y2);
        let y = y_opt orelse return EllipticError.InvalidPoint;
        if (y.isOdd() != odd) {
            y = _.base.redNeg(y);
        }
        return _.point(x, y);
    }

    // Recover point from y-coordinate and x-parity (used by Ed25519 decoding)
    pub fn pointFromY(y_in: BigUint, odd: bool): EdwardsPoint! {
        if (y_in.ge(_.base.p)) {
            return EllipticError.InvalidPoint;
        }
        const y = y_in;
        // x^2 = (y^2 - c^2) / (c^2 * d * y^2 - a)
        const y2 = _.base.redSqr(y);
        const lhs = _.base.redSub(y2, _.c2);
        const rhs = _.base.redSub(_.base.redMul(_.base.redMul(y2, _.d), _.c2), _.a);
        const rhs_inv = _.base.redInv(rhs) catch return EllipticError.InvalidPoint;
        const x2 = _.base.redMul(lhs, rhs_inv);

        if (x2.isZero()) {
            if (odd) return EllipticError.InvalidPoint;
            return _.point(_.base.zero, y);
        }

        const x_opt = _.base.redSqrt(x2);
        let x = x_opt orelse return EllipticError.InvalidPoint;
        if (x.isOdd() != odd) {
            x = _.base.redNeg(x);
        }
        return _.point(x, y);
    }

    pub fn normalize(pt: EdwardsPoint): EdwardsPoint {
        if (pt.z_one) return pt;
        if (pt.z.isZero()) return EdwardsPoint.infinity();
        const zinv = _.base.redInv(pt.z) catch return EdwardsPoint.infinity();
        const nx = _.base.redMul(pt.x, zinv);
        const ny = _.base.redMul(pt.y, zinv);
        const nt = if (_.extended) _.base.redMul(nx, ny) else BigUint.zero();
        return EdwardsPoint{
            x: nx,
            y: ny,
            z: _.base.one,
            t: nt,
            z_one: true,
        };
    }

    pub fn validate(pt: EdwardsPoint): bool {
        if (pt.isInfinity()) return true;
        const np = _.normalize(pt);
        const x2 = _.base.redSqr(np.x);
        const y2 = _.base.redSqr(np.y);
        const lhs = _.base.redAdd(_.base.redMul(_.a, x2), y2);
        const rhs = _.base.redMul(_.c2, _.base.redAdd(_.base.one, _.base.redMul(_.base.redMul(_.d, x2), y2)));
        return lhs.eq(rhs);
    }

    pub fn neg(pt: EdwardsPoint): EdwardsPoint {
        return EdwardsPoint{
            x: _.base.redNeg(pt.x),
            y: pt.y,
            z: pt.z,
            t: _.base.redNeg(pt.t),
            z_one: pt.z_one,
        };
    }

    // Extended coordinates doubling for a = -1: dbl-2008-hwcd (4M + 4S)
    fn extDbl(pt: EdwardsPoint): EdwardsPoint {
        // A = X1^2
        const a = _.base.redSqr(pt.x);
        // B = Y1^2
        const b = _.base.redSqr(pt.y);
        // C = 2 * Z1^2
        const zz = if (pt.z_one) _.base.one else _.base.redSqr(pt.z);
        const c = _.base.redAdd(zz, zz);
        // D = a * A = -A
        const d = _.mulA(a);
        // E = (X1 + Y1)^2 - A - B
        const e = _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(pt.x, pt.y)), a), b);
        // G = D + B
        const g = _.base.redAdd(d, b);
        // F = G - C
        const f = _.base.redSub(g, c);
        // H = D - B
        const h = _.base.redSub(d, b);
        // X3 = E * F
        const nx = _.base.redMul(e, f);
        // Y3 = G * H
        const ny = _.base.redMul(g, h);
        // T3 = E * H
        const nt = _.base.redMul(e, h);
        // Z3 = F * G
        const nz = _.base.redMul(f, g);
        return EdwardsPoint{ x: nx, y: ny, z: nz, t: nt, z_one: false };
    }

    // Projective coordinates doubling for general twisted Edwards curves
    fn projDbl(pt: EdwardsPoint): EdwardsPoint {
        const b = _.base.redSqr(_.base.redAdd(pt.x, pt.y));
        const c = _.base.redSqr(pt.x);
        const d = _.base.redSqr(pt.y);
        const e = _.mulA(c);
        const f = _.base.redAdd(e, d);
        const zz = if (pt.z_one) _.base.one else _.base.redSqr(pt.z);
        const j = _.base.redSub(f, _.base.redAdd(zz, zz));
        const nx = _.base.redMul(_.base.redSub(_.base.redSub(b, c), d), j);
        const ny = _.base.redMul(f, _.base.redSub(e, d));
        const nz = _.base.redMul(f, j);
        return EdwardsPoint{ x: nx, y: ny, z: nz, t: BigUint.zero(), z_one: false };
    }

    pub fn dbl(pt: EdwardsPoint): EdwardsPoint {
        if (pt.isInfinity()) return pt;
        if (_.extended) return _.extDbl(pt);
        return _.projDbl(pt);
    }

    // Extended coordinates unified addition for a = -1: add-2008-hwcd-3 (8M)
    fn extAdd(p: EdwardsPoint, q: EdwardsPoint): EdwardsPoint {
        // A = (Y1 - X1) * (Y2 - X2)
        const a = _.base.redMul(_.base.redSub(p.y, p.x), _.base.redSub(q.y, q.x));
        // B = (Y1 + X1) * (Y2 + X2)
        const b = _.base.redMul(_.base.redAdd(p.y, p.x), _.base.redAdd(q.y, q.x));
        // C = T1 * 2 * d * T2
        const c = _.base.redMul(_.base.redMul(p.t, _.dd), q.t);
        // D = Z1 * 2 * Z2
        const z1z2 = if (p.z_one) q.z else (if (q.z_one) p.z else _.base.redMul(p.z, q.z));
        const d = _.base.redAdd(z1z2, z1z2);
        // E = B - A
        const e = _.base.redSub(b, a);
        // F = D - C
        const f = _.base.redSub(d, c);
        // G = D + C
        const g = _.base.redAdd(d, c);
        // H = B + A
        const h = _.base.redAdd(b, a);
        // X3 = E * F
        const nx = _.base.redMul(e, f);
        // Y3 = G * H
        const ny = _.base.redMul(g, h);
        // T3 = E * H
        const nt = _.base.redMul(e, h);
        // Z3 = F * G
        const nz = _.base.redMul(f, g);
        return EdwardsPoint{ x: nx, y: ny, z: nz, t: nt, z_one: false };
    }

    // General projective addition: add-2008-bbjlp
    fn projAdd(p: EdwardsPoint, q: EdwardsPoint): EdwardsPoint {
        const a = _.base.redMul(p.z, q.z);
        const b = _.base.redSqr(a);
        const c = _.base.redMul(p.x, q.x);
        const d = _.base.redMul(p.y, q.y);
        const e = _.base.redMul(_.base.redMul(_.d, c), d);
        const f = _.base.redSub(b, e);
        const g = _.base.redAdd(b, e);
        const h = _.base.redMul(_.base.redAdd(p.x, p.y), _.base.redAdd(q.x, q.y));
        const nx = _.base.redMul(_.base.redMul(a, f), _.base.redSub(_.base.redSub(h, c), d));
        const ny = _.base.redMul(_.base.redMul(a, g), _.base.redSub(d, _.mulA(c)));
        const nz = _.base.redMul(f, g);
        return EdwardsPoint{ x: nx, y: ny, z: nz, t: BigUint.zero(), z_one: false };
    }

    pub fn add(p: EdwardsPoint, q: EdwardsPoint): EdwardsPoint {
        if (p.isInfinity()) return q;
        if (q.isInfinity()) return p;
        if (_.extended) return _.extAdd(p, q);
        return _.projAdd(p, q);
    }

    // w-NAF scalar multiplication (w = 4)
    pub fn mul(pt: EdwardsPoint, k: BigUint): EdwardsPoint {
        if (pt.isInfinity() || k.isZero()) return EdwardsPoint.infinity();
        if (k.isOne()) return pt;

        const p2 = _.dbl(pt);
        let table: [8]EdwardsPoint = undefined;
        table[0] = pt;
        for (i of 1..8) {
            table[i] = _.add(table[i - 1], p2);
        }

        const naf = getNAF(k, 4, 0);
        let acc = EdwardsPoint.infinity();
        let idx: usize = naf.len;
        while (idx > 0) {
            idx -= 1;
            const z = naf.digits[idx];
            if (!acc.isInfinity()) {
                acc = _.dbl(acc);
            }
            if (z > 0) {
                const slot: usize = @intCast((z - 1) >> 1);
                acc = _.add(acc, table[slot]);
            } else if (z < 0) {
                const slot: usize = @intCast((-z - 1) >> 1);
                acc = _.add(acc, _.neg(table[slot]));
            }
        }
        return acc;
    }

    // Shamir's trick simultaneous multi-scalar multiplication: k1*P + k2*Q
    pub fn mulAdd(p: EdwardsPoint, k1: BigUint, q: EdwardsPoint, k2: BigUint): EdwardsPoint {
        if (p.isInfinity() || k1.isZero()) return _.mul(q, k2);
        if (q.isInfinity() || k2.isZero()) return _.mul(p, k1);

        const p_neg = _.neg(p);
        const q_neg = _.neg(q);
        const p_plus_q = _.add(p, q);
        const p_minus_q = _.add(p, q_neg);
        const neg_p_plus_q = _.neg(p_minus_q);
        const neg_p_minus_q = _.neg(p_plus_q);

        const jsf = getJSF(k1, k2);
        let acc = EdwardsPoint.infinity();
        let idx: usize = jsf.len;
        while (idx > 0) {
            idx -= 1;
            if (!acc.isInfinity()) {
                acc = _.dbl(acc);
            }
            const d1 = jsf.u1[idx];
            const d2 = jsf.u2[idx];
            if (d1 == 1 && d2 == 0) {
                acc = _.add(acc, p);
            } else if (d1 == -1 && d2 == 0) {
                acc = _.add(acc, p_neg);
            } else if (d1 == 0 && d2 == 1) {
                acc = _.add(acc, q);
            } else if (d1 == 0 && d2 == -1) {
                acc = _.add(acc, q_neg);
            } else if (d1 == 1 && d2 == 1) {
                acc = _.add(acc, p_plus_q);
            } else if (d1 == 1 && d2 == -1) {
                acc = _.add(acc, p_minus_q);
            } else if (d1 == -1 && d2 == 1) {
                acc = _.add(acc, neg_p_plus_q);
            } else if (d1 == -1 && d2 == -1) {
                acc = _.add(acc, neg_p_minus_q);
            }
        }
        return acc;
    }

    pub fn eqPoints(p: EdwardsPoint, q: EdwardsPoint): bool {
        // X1 * Z2 == X2 * Z1 and Y1 * Z2 == Y2 * Z1
        const x1z2 = _.base.redMul(p.x, q.z);
        const x2z1 = _.base.redMul(q.x, p.z);
        if (!x1z2.eq(x2z1)) return false;
        const y1z2 = _.base.redMul(p.y, q.z);
        const y2z1 = _.base.redMul(q.y, p.z);
        return y1z2.eq(y2z1);
    }

    // Ed25519 standard 32-byte little-endian point encoding (y with sign bit of x in MSB)
    pub fn encodePointEd(pt: EdwardsPoint, out: []u8): void! {
        if (out.len < _.base.p_byte_len) return EllipticError.InvalidPoint;
        const np = _.normalize(pt);
        np.y.toBytesLE(out[0.._.base.p_byte_len]);
        if (np.x.isOdd()) {
            out[_.base.p_byte_len - 1] |= 0x80;
        }
    }

    pub fn encodePointEdAlloc(alloc: std.mem.Allocator, pt: EdwardsPoint): ([]u8)! {
        let out = try unsafe { alloc.alloc(u8, _.base.p_byte_len) };
        try _.encodePointEd(pt, out);
        return out;
    }

    pub fn decodePointEd(bytes: []const u8): EdwardsPoint! {
        if (bytes.len != _.base.p_byte_len) {
            return EllipticError.InvalidPoint;
        }
        let buf: [80]u8 = [0; 80];
        @memcpy(buf[0..bytes.len], bytes);
        const last_ix = bytes.len - 1;
        const x_is_odd = (buf[last_ix] & 0x80) != 0;
        buf[last_ix] &= 0x7F;
        const y = BigUint.fromBytesLE(buf[0..bytes.len]);
        return _.pointFromY(y, x_is_odd);
    }

    pub fn decodePointEdHex(alloc: std.mem.Allocator, hex_str: string): EdwardsPoint! {
        const bytes = try toArray(alloc, hex_str, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return _.decodePointEd(bytes);
    }
}

pub struct EdwardsPoint {
    pub x: BigUint,
    pub y: BigUint,
    pub z: BigUint,
    pub t: BigUint,
    pub z_one: bool,

    pub static fn infinity(): EdwardsPoint {
        return EdwardsPoint{
            x: BigUint.zero(),
            y: BigUint.one(),
            z: BigUint.one(),
            t: BigUint.zero(),
            z_one: true,
        };
    }

    pub fn isInfinity(): bool {
        return _.x.isZero() && _.y.eq(_.z);
    }

    pub fn normalize(curve: *const EdwardsCurve): EdwardsPoint {
        return curve.normalize(_);
    }

    pub fn getX(curve: *const EdwardsCurve): BigUint {
        return curve.normalize(_).x;
    }

    pub fn getY(curve: *const EdwardsCurve): BigUint {
        return curve.normalize(_).y;
    }

    pub fn validate(curve: *const EdwardsCurve): bool {
        return curve.validate(_);
    }

    pub fn neg(curve: *const EdwardsCurve): EdwardsPoint {
        return curve.neg(_);
    }

    pub fn dbl(curve: *const EdwardsCurve): EdwardsPoint {
        return curve.dbl(_);
    }

    pub fn add(curve: *const EdwardsCurve, other: EdwardsPoint): EdwardsPoint {
        return curve.add(_, other);
    }

    pub fn mul(curve: *const EdwardsCurve, k: BigUint): EdwardsPoint {
        return curve.mul(_, k);
    }

    pub fn mulAdd(curve: *const EdwardsCurve, k1: BigUint, other: EdwardsPoint, k2: BigUint): EdwardsPoint {
        return curve.mulAdd(_, k1, other, k2);
    }

    pub fn eq(curve: *const EdwardsCurve, other: EdwardsPoint): bool {
        return curve.eqPoints(_, other);
    }

    pub fn encode(alloc: std.mem.Allocator, curve: *const EdwardsCurve): ([]u8)! {
        return curve.encodePointEdAlloc(alloc, _);
    }

    pub fn encodeHex(alloc: std.mem.Allocator, curve: *const EdwardsCurve): ([]u8)! {
        const raw = try curve.encodePointEdAlloc(alloc, _);
        defer { unsafe { alloc.free(raw); } }
        return toHex(alloc, raw);
    }

    pub fn inspect(alloc: std.mem.Allocator): ([]u8)! {
        if (_.isInfinity()) {
            return unsafe { alloc.dupe(u8, "<EC Point Infinity>") };
        }
        const xh = try _.x.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(xh); } }
        const yh = try _.y.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(yh); } }
        const zh = try _.z.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(zh); } }
        return std.fmt.allocPrint(alloc, "<EC Point x: {s} y: {s} z: {s}>", .{ xh, yh, zh });
    }
}

// packages/elliptic/src/curve_short.cp
// Short Weierstrass elliptic curve: y^2 = x^3 + a*x + b (mod p)
// Implements both Affine (ShortPoint) and Jacobian (JPoint) coordinate arithmetic,
// w-NAF scalar multiplication, JSF Shamir's trick mulAdd, and Greg Maxwell's eqXToP trick.

const std = @import("std");
import { BigUint, PrimeKind } from "./bigint_mod.cp";
import { EllipticError, Encoding, HashKind, getNAF, getJSF, toHex, toArray } from "./utils.cp";
import {
    BaseCurve,
    BaseCurveConfig,
    CurveType,
    encodeAffineBytes,
    encodeAffineHex,
    decodeAffineHeader,
} from "./curve_base.cp";

pub struct EndoBasis {
    pub a: BigUint,
    pub b: BigUint,
    pub b_neg: bool,
}

pub struct EndoParams {
    pub beta: BigUint,
    pub lambda: BigUint,
    pub basis0: EndoBasis,
    pub basis1: EndoBasis,
}

pub struct ShortCurveConfig {
    pub prime_kind: PrimeKind = .General,
    pub p_hex: string,
    pub a_hex: string,
    pub b_hex: string,
    pub n_hex: string,
    pub h_u64: u64 = 1,
    pub gx_hex: string,
    pub gy_hex: string,
    pub hash_kind: HashKind = .Sha256,
    pub beta_hex: string? = null,
    pub lambda_hex: string? = null,
}

pub struct ShortCurve {
    pub base: BaseCurve,
    pub a: BigUint,
    pub b: BigUint,
    pub zero_a: bool,
    pub three_a: bool,
    pub g: ShortPoint,
    pub has_endo: bool,
    pub beta: BigUint,
    pub lambda: BigUint,

    pub static fn init(conf: ShortCurveConfig): ShortCurve! {
        const base = try BaseCurve.init(BaseCurveConfig{
            curve_type: .Short,
            prime_kind: conf.prime_kind,
            p_hex: conf.p_hex,
            n_hex: conf.n_hex,
            h_u64: conf.h_u64,
            hash_kind: conf.hash_kind,
            maxwell_trick: true,
        });
        const a_raw = try BigUint.fromHex(conf.a_hex);
        const a = base.red.reduce(a_raw);
        const b_raw = try BigUint.fromHex(conf.b_hex);
        const b = base.red.reduce(b_raw);
        const gx = base.red.reduce(try BigUint.fromHex(conf.gx_hex));
        const gy = base.red.reduce(try BigUint.fromHex(conf.gy_hex));

        const zero_a = a.isZero();
        const p_minus_3 = base.p.subU64(3);
        const three_a = a.eq(p_minus_3);

        let has_endo = false;
        let beta = BigUint.zero();
        let lambda = BigUint.zero();
        if (bh := conf.beta_hex) {
            if (lh := conf.lambda_hex) {
                beta = base.red.reduce(try BigUint.fromHex(bh));
                lambda = try BigUint.fromHex(lh);
                has_endo = true;
            }
        }

        const g = ShortPoint{ x: gx, y: gy, inf: false };
        return ShortCurve{
            base: base,
            a: a,
            b: b,
            zero_a: zero_a,
            three_a: three_a,
            g: g,
            has_endo: has_endo,
            beta: beta,
            lambda: lambda,
        };
    }

    pub fn point(x: BigUint, y: BigUint): ShortPoint {
        return ShortPoint{
            x: _.base.red.reduce(x),
            y: _.base.red.reduce(y),
            inf: false,
        };
    }

    pub fn infinity(): ShortPoint {
        return ShortPoint.infinity();
    }

    pub fn jpoint(x: BigUint, y: BigUint, z: BigUint): JPoint {
        const rx = _.base.red.reduce(x);
        const ry = _.base.red.reduce(y);
        const rz = _.base.red.reduce(z);
        return JPoint{
            x: rx,
            y: ry,
            z: rz,
            z_one: rz.isOne(),
        };
    }

    pub fn jinfinity(): JPoint {
        return JPoint.infinity();
    }

    // Validate y^2 == x^3 + a*x + b (mod p)
    pub fn validate(pt: ShortPoint): bool {
        if (pt.inf) return true;
        if (!_.base.isValidFieldElem(pt.x) || !_.base.isValidFieldElem(pt.y)) {
            return false;
        }
        const x2 = _.base.redSqr(pt.x);
        const x3 = _.base.redMul(x2, pt.x);
        const ax = _.base.redMul(_.a, pt.x);
        const rhs = _.base.redAdd(_.base.redAdd(x3, ax), _.b);
        const lhs = _.base.redSqr(pt.y);
        return lhs.eq(rhs);
    }

    // Recover affine point from x-coordinate and y-parity (odd = true -> odd y)
    pub fn pointFromX(x_in: BigUint, odd: bool): ShortPoint! {
        if (x_in.ge(_.base.p)) {
            return EllipticError.InvalidPoint;
        }
        const x = x_in;
        const x2 = _.base.redSqr(x);
        const x3 = _.base.redMul(x2, x);
        const ax = _.base.redMul(_.a, x);
        const y2 = _.base.redAdd(_.base.redAdd(x3, ax), _.b);

        const y_opt = _.base.redSqrt(y2);
        let y = y_opt orelse return EllipticError.InvalidPoint;
        if (y.isOdd() != odd) {
            y = _.base.redNeg(y);
        }
        return ShortPoint{ x: x, y: y, inf: false };
    }

    pub fn decodePoint(bytes: []const u8): ShortPoint! {
        const hdr = try decodeAffineHeader(bytes, _.base.p_byte_len);
        const x = BigUint.fromBytesBE(hdr.x_bytes);
        if (x.ge(_.base.p)) {
            return EllipticError.InvalidPoint;
        }
        if (y_slice := hdr.y_bytes) {
            const y = BigUint.fromBytesBE(y_slice);
            if (y.ge(_.base.p)) {
                return EllipticError.InvalidPoint;
            }
            const pt = ShortPoint{ x: x, y: y, inf: false };
            if (!_.validate(pt)) {
                return EllipticError.InvalidPoint;
            }
            if (hdr.format == .HybridEven && y.isOdd()) {
                return EllipticError.InvalidPoint;
            }
            if (hdr.format == .HybridOdd && y.isEven()) {
                return EllipticError.InvalidPoint;
            }
            return pt;
        }
        return _.pointFromX(x, hdr.is_odd);
    }

    pub fn decodePointHex(alloc: std.mem.Allocator, hex_str: string): ShortPoint! {
        const bytes = try toArray(alloc, hex_str, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return _.decodePoint(bytes);
    }

    pub fn encodePoint(alloc: std.mem.Allocator, pt: ShortPoint, compact: bool): ([]u8)! {
        if (pt.inf) {
            return EllipticError.InvalidPoint;
        }
        return encodeAffineBytes(alloc, pt.x, pt.y, _.base.p_byte_len, compact);
    }

    pub fn encodePointHex(alloc: std.mem.Allocator, pt: ShortPoint, compact: bool): ([]u8)! {
        if (pt.inf) {
            return EllipticError.InvalidPoint;
        }
        return encodeAffineHex(alloc, pt.x, pt.y, _.base.p_byte_len, compact);
    }

    pub fn neg(pt: ShortPoint): ShortPoint {
        if (pt.inf) return pt;
        return ShortPoint{
            x: pt.x,
            y: _.base.redNeg(pt.y),
            inf: false,
        };
    }

    pub fn jneg(pt: JPoint): JPoint {
        if (pt.isInfinity()) return pt;
        return JPoint{
            x: pt.x,
            y: _.base.redNeg(pt.y),
            z: pt.z,
            z_one: pt.z_one,
        };
    }

    pub fn toAffine(jp: JPoint): ShortPoint {
        if (jp.isInfinity()) return ShortPoint.infinity();
        if (jp.z_one) {
            return ShortPoint{ x: jp.x, y: jp.y, inf: false };
        }
        const zinv = _.base.redInv(jp.z) catch return ShortPoint.infinity();
        const zinv2 = _.base.redSqr(zinv);
        const zinv3 = _.base.redMul(zinv2, zinv);
        const ax = _.base.redMul(jp.x, zinv2);
        const ay = _.base.redMul(jp.y, zinv3);
        return ShortPoint{ x: ax, y: ay, inf: false };
    }

    pub fn toJacobian(pt: ShortPoint): JPoint {
        if (pt.inf) return JPoint.infinity();
        return JPoint{
            x: pt.x,
            y: pt.y,
            z: _.base.one,
            z_one: true,
        };
    }

    // Jacobian doubling specialized for a = 0 (secp256k1): dbl-2009-l (2M + 5S)
    fn jdblZeroA(p: JPoint): JPoint {
        // A = X1^2
        const a = _.base.redSqr(p.x);
        // B = Y1^2
        const b = _.base.redSqr(p.y);
        // C = B^2
        const c = _.base.redSqr(b);
        // D = 2 * ((X1 + B)^2 - A - C)
        let d = _.base.redSqr(_.base.redAdd(p.x, b));
        d = _.base.redSub(_.base.redSub(d, a), c);
        d = _.base.redAdd(d, d);
        // E = 3 * A
        const e = _.base.redAdd(_.base.redAdd(a, a), a);
        // F = E^2
        const f = _.base.redSqr(e);
        // X3 = F - 2 * D
        const nx = _.base.redSub(f, _.base.redAdd(d, d));
        // Y3 = E * (D - X3) - 8 * C
        let c8 = _.base.redAdd(c, c);
        c8 = _.base.redAdd(c8, c8);
        c8 = _.base.redAdd(c8, c8);
        const ny = _.base.redSub(_.base.redMul(e, _.base.redSub(d, nx)), c8);
        // Z3 = 2 * Y1 * Z1
        let nz = _.base.redAdd(p.y, p.y);
        if (!p.z_one) {
            nz = _.base.redMul(nz, p.z);
        }
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    // Jacobian doubling specialized for a = -3 (NIST P-192/224/256/384/521): dbl-2001-b (3M + 5S)
    fn jdblThreeA(p: JPoint): JPoint {
        // delta = Z1^2
        const delta = if (p.z_one) _.base.one else _.base.redSqr(p.z);
        // gamma = Y1^2
        const gamma = _.base.redSqr(p.y);
        // beta = X1 * gamma
        const beta = _.base.redMul(p.x, gamma);
        // alpha = 3 * (X1 - delta) * (X1 + delta)
        const t1 = _.base.redSub(p.x, delta);
        const t2 = _.base.redAdd(p.x, delta);
        const prod = _.base.redMul(t1, t2);
        const alpha = _.base.redAdd(_.base.redAdd(prod, prod), prod);
        // X3 = alpha^2 - 8 * beta
        let b4 = _.base.redAdd(beta, beta);
        b4 = _.base.redAdd(b4, b4);
        const b8 = _.base.redAdd(b4, b4);
        const nx = _.base.redSub(_.base.redSqr(alpha), b8);
        // Z3 = (Y1 + Z1)^2 - gamma - delta  (or 2 * Y1 if Z1 == 1)
        const nz = if (p.z_one)
            _.base.redAdd(p.y, p.y)
        else
            _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(p.y, p.z)), gamma), delta);
        // Y3 = alpha * (4 * beta - X3) - 8 * gamma^2
        const g2 = _.base.redSqr(gamma);
        let g8 = _.base.redAdd(g2, g2);
        g8 = _.base.redAdd(g8, g8);
        g8 = _.base.redAdd(g8, g8);
        const ny = _.base.redSub(_.base.redMul(alpha, _.base.redSub(b4, nx)), g8);
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    // General Jacobian doubling: dbl-2007-bl
    fn jdblGeneral(p: JPoint): JPoint {
        // XX = X1^2, YY = Y1^2, YYYY = YY^2, ZZ = Z1^2
        const xx = _.base.redSqr(p.x);
        const yy = _.base.redSqr(p.y);
        const yyyy = _.base.redSqr(yy);
        const zz = if (p.z_one) _.base.one else _.base.redSqr(p.z);
        // S = 2 * ((X1 + YY)^2 - XX - YYYY)
        let s = _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(p.x, yy)), xx), yyyy);
        s = _.base.redAdd(s, s);
        // M = 3 * XX + a * ZZ^2
        const zz2 = if (p.z_one) _.base.one else _.base.redSqr(zz);
        const m = _.base.redAdd(_.base.redAdd(_.base.redAdd(xx, xx), xx), _.base.redMul(_.a, zz2));
        // T = M^2 - 2 * S
        const nx = _.base.redSub(_.base.redSqr(m), _.base.redAdd(s, s));
        // Y3 = M * (S - T) - 8 * YYYY
        let y8 = _.base.redAdd(yyyy, yyyy);
        y8 = _.base.redAdd(y8, y8);
        y8 = _.base.redAdd(y8, y8);
        const ny = _.base.redSub(_.base.redMul(m, _.base.redSub(s, nx)), y8);
        // Z3 = (Y1 + Z1)^2 - YY - ZZ
        const nz = if (p.z_one)
            _.base.redAdd(p.y, p.y)
        else
            _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(p.y, p.z)), yy), zz);
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    pub fn jdbl(p: JPoint): JPoint {
        if (p.isInfinity() || p.y.isZero()) {
            return JPoint.infinity();
        }
        if (_.zero_a) return _.jdblZeroA(p);
        if (_.three_a) return _.jdblThreeA(p);
        return _.jdblGeneral(p);
    }

    // Mixed Jacobian + Affine addition (p is Jacobian, q is Affine with Z=1): madd-2007-bl
    pub fn jmixedAdd(p: JPoint, q: ShortPoint): JPoint {
        if (q.inf) return p;
        if (p.isInfinity()) return _.toJacobian(q);
        if (p.z_one) {
            return _.jaddSameZ(p, _.toJacobian(q));
        }

        // Z1Z1 = Z1^2
        const z1z1 = _.base.redSqr(p.z);
        // U2 = X2 * Z1Z1
        const uu2 = _.base.redMul(q.x, z1z1);
        // S2 = Y2 * Z1 * Z1Z1
        const s2 = _.base.redMul(q.y, _.base.redMul(p.z, z1z1));
        // H = U2 - X1
        const h = _.base.redSub(uu2, p.x);
        // R = 2 * (S2 - Y1)
        const s_diff = _.base.redSub(s2, p.y);
        if (h.isZero()) {
            if (s_diff.isZero()) {
                return _.jdbl(p);
            }
            return JPoint.infinity();
        }
        const r = _.base.redAdd(s_diff, s_diff);
        // HH = H^2
        const hh = _.base.redSqr(h);
        // I = 4 * HH
        let i_val = _.base.redAdd(hh, hh);
        i_val = _.base.redAdd(i_val, i_val);
        // J = H * I
        const j = _.base.redMul(h, i_val);
        // V = X1 * I
        const v = _.base.redMul(p.x, i_val);
        // X3 = R^2 - J - 2 * V
        const nx = _.base.redSub(_.base.redSub(_.base.redSqr(r), j), _.base.redAdd(v, v));
        // Y3 = R * (V - X3) - 2 * Y1 * J
        const y1j = _.base.redMul(p.y, j);
        const ny = _.base.redSub(_.base.redMul(r, _.base.redSub(v, nx)), _.base.redAdd(y1j, y1j));
        // Z3 = (Z1 + H)^2 - Z1Z1 - HH
        const nz = _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(p.z, h)), z1z1), hh);
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    // Jacobian + Jacobian when both have Z == 1
    fn jaddSameZ(p: JPoint, q: JPoint): JPoint {
        const h = _.base.redSub(q.x, p.x);
        const r_half = _.base.redSub(q.y, p.y);
        if (h.isZero()) {
            if (r_half.isZero()) return _.jdbl(p);
            return JPoint.infinity();
        }
        const r = _.base.redAdd(r_half, r_half);
        const hh = _.base.redSqr(h);
        let i_val = _.base.redAdd(hh, hh);
        i_val = _.base.redAdd(i_val, i_val);
        const j = _.base.redMul(h, i_val);
        const v = _.base.redMul(p.x, i_val);
        const nx = _.base.redSub(_.base.redSub(_.base.redSqr(r), j), _.base.redAdd(v, v));
        const y1j = _.base.redMul(p.y, j);
        const ny = _.base.redSub(_.base.redMul(r, _.base.redSub(v, nx)), _.base.redAdd(y1j, y1j));
        const nz = _.base.redAdd(h, h);
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    // General Jacobian + Jacobian addition: add-2007-bl
    pub fn jadd(p: JPoint, q: JPoint): JPoint {
        if (p.isInfinity()) return q;
        if (q.isInfinity()) return p;
        if (q.z_one) {
            return _.jmixedAdd(p, ShortPoint{ x: q.x, y: q.y, inf: false });
        }
        if (p.z_one) {
            return _.jmixedAdd(q, ShortPoint{ x: p.x, y: p.y, inf: false });
        }

        // Z1Z1 = Z1^2, Z2Z2 = Z2^2
        const z1z1 = _.base.redSqr(p.z);
        const z2z2 = _.base.redSqr(q.z);
        // U1 = X1 * Z2Z2, U2 = X2 * Z1Z1
        const uu1 = _.base.redMul(p.x, z2z2);
        const uu2 = _.base.redMul(q.x, z1z1);
        // S1 = Y1 * Z2 * Z2Z2, S2 = Y2 * Z1 * Z1Z1
        const s1 = _.base.redMul(p.y, _.base.redMul(q.z, z2z2));
        const s2 = _.base.redMul(q.y, _.base.redMul(p.z, z1z1));

        const h = _.base.redSub(uu2, uu1);
        const s_diff = _.base.redSub(s2, s1);
        if (h.isZero()) {
            if (s_diff.isZero()) return _.jdbl(p);
            return JPoint.infinity();
        }
        const r = _.base.redAdd(s_diff, s_diff);
        const hh = _.base.redSqr(h);
        let i_val = _.base.redAdd(hh, hh);
        i_val = _.base.redAdd(i_val, i_val);
        const j = _.base.redMul(h, i_val);
        const v = _.base.redMul(uu1, i_val);
        const nx = _.base.redSub(_.base.redSub(_.base.redSqr(r), j), _.base.redAdd(v, v));
        const s1j = _.base.redMul(s1, j);
        const ny = _.base.redSub(_.base.redMul(r, _.base.redSub(v, nx)), _.base.redAdd(s1j, s1j));
        const z1z2 = _.base.redSub(_.base.redSub(_.base.redSqr(_.base.redAdd(p.z, q.z)), z1z1), z2z2);
        const nz = _.base.redMul(z1z2, h);
        return JPoint{ x: nx, y: ny, z: nz, z_one: false };
    }

    pub fn add(p: ShortPoint, q: ShortPoint): ShortPoint {
        if (p.inf) return q;
        if (q.inf) return p;
        return _.toAffine(_.jadd(_.toJacobian(p), _.toJacobian(q)));
    }

    pub fn dbl(p: ShortPoint): ShortPoint {
        if (p.inf) return p;
        return _.toAffine(_.jdbl(_.toJacobian(p)));
    }

    // Greg Maxwell's trick: check whether affine X of Jacobian point jp equals x_mod_n (mod n)
    // Avoids expensive modular inversion during ECDSA verification!
    pub fn eqXToP(jp: JPoint, x: BigUint): bool {
        if (jp.isInfinity()) return false;
        const z2 = if (jp.z_one) _.base.one else _.base.redSqr(jp.z);
        const rx = _.base.redMul(_.base.red.reduce(x), z2);
        if (jp.x.eq(rx)) return true;
        // Also check x + n if x + n < p
        const x_plus_n = x.add(_.base.n);
        if (x_plus_n.lt(_.base.p)) {
            const rx2 = _.base.redMul(x_plus_n, z2);
            if (jp.x.eq(rx2)) return true;
        }
        return false;
    }

    // w-NAF scalar multiplication (w = 4, precomputed table of 8 odd multiples: 1P, 3P, ..., 15P)
    pub fn jmul(p: ShortPoint, k_in: BigUint): JPoint {
        if (p.inf || k_in.isZero()) return JPoint.infinity();
        const k = k_in;
        if (k.isOne()) return _.toJacobian(p);

        const jp = _.toJacobian(p);
        const p2 = _.jdbl(jp);
        let table: [8]JPoint = undefined;
        table[0] = jp;
        for (i of 1..8) {
            table[i] = _.jadd(table[i - 1], p2);
        }

        const naf = getNAF(k, 4, 0);
        let acc = JPoint.infinity();
        let idx: usize = naf.len;
        while (idx > 0) {
            idx -= 1;
            const z = naf.digits[idx];
            if (!acc.isInfinity()) {
                acc = _.jdbl(acc);
            }
            if (z > 0) {
                const slot: usize = @intCast((z - 1) >> 1);
                acc = _.jadd(acc, table[slot]);
            } else if (z < 0) {
                const slot: usize = @intCast((-z - 1) >> 1);
                acc = _.jadd(acc, _.jneg(table[slot]));
            }
        }
        return acc;
    }

    pub fn mul(p: ShortPoint, k: BigUint): ShortPoint {
        return _.toAffine(_.jmul(p, k));
    }

    // Shamir's trick simultaneous multi-scalar multiplication: k1*P + k2*Q in Jacobian coordinates
    pub fn jmulAdd(p: ShortPoint, k1: BigUint, q: ShortPoint, k2: BigUint): JPoint {
        if (p.inf || k1.isZero()) return _.jmul(q, k2);
        if (q.inf || k2.isZero()) return _.jmul(p, k1);

        const jp = _.toJacobian(p);
        const jq = _.toJacobian(q);
        const jp_neg = _.jneg(jp);
        const jq_neg = _.jneg(jq);
        const p_plus_q = _.jadd(jp, jq);
        const p_minus_q = _.jadd(jp, jq_neg);
        const neg_p_plus_q = _.jneg(p_minus_q);
        const neg_p_minus_q = _.jneg(p_plus_q);

        const jsf = getJSF(k1, k2);
        let acc = JPoint.infinity();
        let idx: usize = jsf.len;
        while (idx > 0) {
            idx -= 1;
            if (!acc.isInfinity()) {
                acc = _.jdbl(acc);
            }
            const d1 = jsf.u1[idx];
            const d2 = jsf.u2[idx];
            if (d1 == 1 && d2 == 0) {
                acc = _.jadd(acc, jp);
            } else if (d1 == -1 && d2 == 0) {
                acc = _.jadd(acc, jp_neg);
            } else if (d1 == 0 && d2 == 1) {
                acc = _.jadd(acc, jq);
            } else if (d1 == 0 && d2 == -1) {
                acc = _.jadd(acc, jq_neg);
            } else if (d1 == 1 && d2 == 1) {
                acc = _.jadd(acc, p_plus_q);
            } else if (d1 == 1 && d2 == -1) {
                acc = _.jadd(acc, p_minus_q);
            } else if (d1 == -1 && d2 == 1) {
                acc = _.jadd(acc, neg_p_plus_q);
            } else if (d1 == -1 && d2 == -1) {
                acc = _.jadd(acc, neg_p_minus_q);
            }
        }
        return acc;
    }

    pub fn mulAdd(p: ShortPoint, k1: BigUint, q: ShortPoint, k2: BigUint): ShortPoint {
        return _.toAffine(_.jmulAdd(p, k1, q, k2));
    }

    pub fn eqPoints(p: ShortPoint, q: ShortPoint): bool {
        if (p.inf && q.inf) return true;
        if (p.inf != q.inf) return false;
        return p.x.eq(q.x) && p.y.eq(q.y);
    }

    pub fn eqJPoints(p: JPoint, q: JPoint): bool {
        if (p.isInfinity() && q.isInfinity()) return true;
        if (p.isInfinity() != q.isInfinity()) return false;
        const z1z1 = _.base.redSqr(p.z);
        const z2z2 = _.base.redSqr(q.z);
        if (!_.base.redMul(p.x, z2z2).eq(_.base.redMul(q.x, z1z1))) return false;
        const z1z1z1 = _.base.redMul(z1z1, p.z);
        const z2z2z2 = _.base.redMul(z2z2, q.z);
        return _.base.redMul(p.y, z2z2z2).eq(_.base.redMul(q.y, z1z1z1));
    }
}

pub struct ShortPoint {
    pub x: BigUint,
    pub y: BigUint,
    pub inf: bool,

    pub static fn infinity(): ShortPoint {
        return ShortPoint{
            x: BigUint.zero(),
            y: BigUint.zero(),
            inf: true,
        };
    }

    pub fn isInfinity(): bool {
        return _.inf;
    }

    pub fn getX(): BigUint {
        return _.x;
    }

    pub fn getY(): BigUint {
        return _.y;
    }

    pub fn eq(other: ShortPoint): bool {
        if (_.inf && other.inf) return true;
        if (_.inf != other.inf) return false;
        return _.x.eq(other.x) && _.y.eq(other.y);
    }

    pub fn validate(curve: *const ShortCurve): bool {
        return curve.validate(_);
    }

    pub fn neg(curve: *const ShortCurve): ShortPoint {
        return curve.neg(_);
    }

    pub fn add(curve: *const ShortCurve, other: ShortPoint): ShortPoint {
        return curve.add(_, other);
    }

    pub fn dbl(curve: *const ShortCurve): ShortPoint {
        return curve.dbl(_);
    }

    pub fn mul(curve: *const ShortCurve, k: BigUint): ShortPoint {
        return curve.mul(_, k);
    }

    pub fn mulAdd(curve: *const ShortCurve, k1: BigUint, other: ShortPoint, k2: BigUint): ShortPoint {
        return curve.mulAdd(_, k1, other, k2);
    }

    pub fn jmulAdd(curve: *const ShortCurve, k1: BigUint, other: ShortPoint, k2: BigUint): JPoint {
        return curve.jmulAdd(_, k1, other, k2);
    }

    pub fn toJ(curve: *const ShortCurve): JPoint {
        return curve.toJacobian(_);
    }

    pub fn encode(alloc: std.mem.Allocator, curve: *const ShortCurve, compact: bool): ([]u8)! {
        return curve.encodePoint(alloc, _, compact);
    }

    pub fn encodeHex(alloc: std.mem.Allocator, curve: *const ShortCurve, compact: bool): ([]u8)! {
        return curve.encodePointHex(alloc, _, compact);
    }

    pub fn inspect(alloc: std.mem.Allocator): ([]u8)! {
        if (_.inf) {
            return unsafe { alloc.dupe(u8, "<EC Point Infinity>") };
        }
        const xh = try _.x.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(xh); } }
        const yh = try _.y.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(yh); } }
        return std.fmt.allocPrint(alloc, "<EC Point x: {s} y: {s}>", .{ xh, yh });
    }
}

pub struct JPoint {
    pub x: BigUint,
    pub y: BigUint,
    pub z: BigUint,
    pub z_one: bool,

    pub static fn infinity(): JPoint {
        return JPoint{
            x: BigUint.one(),
            y: BigUint.one(),
            z: BigUint.zero(),
            z_one: false,
        };
    }

    pub fn isInfinity(): bool {
        return _.z.isZero();
    }

    pub fn dbl(curve: *const ShortCurve): JPoint {
        return curve.jdbl(_);
    }

    pub fn add(curve: *const ShortCurve, other: JPoint): JPoint {
        return curve.jadd(_, other);
    }

    pub fn mixedAdd(curve: *const ShortCurve, other: ShortPoint): JPoint {
        return curve.jmixedAdd(_, other);
    }

    pub fn neg(curve: *const ShortCurve): JPoint {
        return curve.jneg(_);
    }

    pub fn toP(curve: *const ShortCurve): ShortPoint {
        return curve.toAffine(_);
    }

    pub fn eq(curve: *const ShortCurve, other: JPoint): bool {
        return curve.eqJPoints(_, other);
    }

    pub fn eqXToP(curve: *const ShortCurve, x: BigUint): bool {
        return curve.eqXToP(_, x);
    }
}

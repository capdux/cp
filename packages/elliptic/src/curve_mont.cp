// packages/elliptic/src/curve_mont.cp
// Montgomery elliptic curve: B * y^2 = x^3 + A * x^2 + x (mod p)
// Implements Curve25519 projective XZ arithmetic, Montgomery ladder, and RFC 7748 X25519 ECDH.

const std = @import("std");
import { BigUint, PrimeKind } from "./bigint_mod.cp";
import { EllipticError, Encoding, HashKind, toHex, toArray } from "./utils.cp";
import { BaseCurve, BaseCurveConfig, CurveType } from "./curve_base.cp";

pub struct MontCurveConfig {
    pub prime_kind: PrimeKind = .P25519,
    pub p_hex: string,
    pub a_hex: string,
    pub b_hex: string,
    pub n_hex: string,
    pub gx_hex: string,
    pub hash_kind: HashKind = .Sha256,
}

pub struct MontCurve {
    pub base: BaseCurve,
    pub a: BigUint,
    pub b: BigUint,
    pub i4: BigUint,
    pub a24: BigUint,
    pub g: MontPoint,

    pub static fn init(conf: MontCurveConfig): MontCurve! {
        const base = try BaseCurve.init(BaseCurveConfig{
            curve_type: .Mont,
            prime_kind: conf.prime_kind,
            p_hex: conf.p_hex,
            n_hex: conf.n_hex,
            h_u64: 8,
            hash_kind: conf.hash_kind,
            maxwell_trick: false,
        });
        const a = base.red.reduce(try BigUint.fromHex(conf.a_hex));
        const b = base.red.reduce(try BigUint.fromHex(conf.b_hex));
        const four = BigUint.fromU64(4);
        const inv4 = try base.redInv(four);
        const a_plus_2 = base.redAdd(a, base.two);
        const a24 = base.redMul(inv4, a_plus_2);
        const gx = base.red.reduce(try BigUint.fromHex(conf.gx_hex));
        const g = MontPoint{ x: gx, z: base.one };

        return MontCurve{
            base: base,
            a: a,
            b: b,
            i4: inv4,
            a24: a24,
            g: g,
        };
    }

    pub fn point(x: BigUint, z: BigUint): MontPoint {
        return MontPoint{
            x: _.base.red.reduce(x),
            z: _.base.red.reduce(z),
        };
    }

    pub fn pointAffine(x: BigUint): MontPoint {
        return MontPoint{
            x: _.base.red.reduce(x),
            z: _.base.one,
        };
    }

    pub fn infinity(): MontPoint {
        return MontPoint.infinity();
    }

    pub fn validate(pt: MontPoint): bool {
        if (pt.isInfinity()) return false;
        const x = _.normalize(pt).x;
        const x2 = _.base.redSqr(x);
        const x3 = _.base.redMul(x2, x);
        const ax2 = _.base.redMul(_.a, x2);
        const rhs = _.base.redAdd(_.base.redAdd(x3, ax2), x);
        const y_opt = _.base.redSqrt(rhs);
        if (y := y_opt) {
            return _.base.redSqr(y).eq(rhs);
        }
        return false;
    }

    pub fn normalize(pt: MontPoint): MontPoint {
        if (pt.isInfinity()) return MontPoint.infinity();
        if (pt.z.isOne()) return pt;
        const zinv = _.base.redInv(pt.z) catch return MontPoint.infinity();
        return MontPoint{
            x: _.base.redMul(pt.x, zinv),
            z: _.base.one,
        };
    }

    pub fn getX(pt: MontPoint): BigUint {
        return _.normalize(pt).x;
    }

    // Montgomery doubling: dbl-1987-m-3 (2M + 2S + 4A)
    pub fn dbl(pt: MontPoint): MontPoint {
        if (pt.isInfinity()) return pt;
        const a = _.base.redAdd(pt.x, pt.z);
        const aa = _.base.redSqr(a);
        const b = _.base.redSub(pt.x, pt.z);
        const bb = _.base.redSqr(b);
        const c = _.base.redSub(aa, bb);
        const nx = _.base.redMul(aa, bb);
        const nz = _.base.redMul(c, _.base.redAdd(bb, _.base.redMul(_.a24, c)));
        return MontPoint{ x: nx, z: nz };
    }

    // Montgomery differential addition: dadd-1987-m-3 (4M + 2S + 6A)
    pub fn diffAdd(p: MontPoint, q: MontPoint, diff: MontPoint): MontPoint {
        const a = _.base.redAdd(p.x, p.z);
        const b = _.base.redSub(p.x, p.z);
        const c = _.base.redAdd(q.x, q.z);
        const d = _.base.redSub(q.x, q.z);
        const da = _.base.redMul(d, a);
        const cb = _.base.redMul(c, b);
        const nx = _.base.redMul(diff.z, _.base.redSqr(_.base.redAdd(da, cb)));
        const nz = _.base.redMul(diff.x, _.base.redSqr(_.base.redSub(da, cb)));
        return MontPoint{ x: nx, z: nz };
    }

    // Montgomery ladder scalar multiplication
    pub fn mul(pt: MontPoint, k: BigUint): MontPoint {
        if (pt.isInfinity() || k.isZero()) return MontPoint.infinity();
        let a = pt;
        let b = MontPoint.infinity();
        const c = pt;
        const bits = k.bitLength();
        let idx: usize = bits;
        while (idx > 0) {
            idx -= 1;
            if (k.getBit(idx) == 0) {
                a = _.diffAdd(a, b, c);
                b = _.dbl(b);
            } else {
                b = _.diffAdd(a, b, c);
                a = _.dbl(a);
            }
        }
        return b;
    }

    pub fn decodePoint(bytes: []const u8): MontPoint! {
        if (bytes.len == 0) return EllipticError.InvalidPoint;
        const x = BigUint.fromBytesBE(bytes);
        return _.pointAffine(x);
    }

    pub fn decodePointHex(alloc: std.mem.Allocator, hex_str: string): MontPoint! {
        const bytes = try toArray(alloc, hex_str, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return _.decodePoint(bytes);
    }

    pub fn encodePoint(alloc: std.mem.Allocator, pt: MontPoint): ([]u8)! {
        const x = _.getX(pt);
        return x.toBytesBEAlloc(alloc, _.base.p_byte_len);
    }

    pub fn encodePointHex(alloc: std.mem.Allocator, pt: MontPoint): ([]u8)! {
        const raw = try _.encodePoint(alloc, pt);
        defer { unsafe { alloc.free(raw); } }
        return toHex(alloc, raw);
    }

    pub fn eqPoints(p: MontPoint, q: MontPoint): bool {
        if (p.isInfinity() && q.isInfinity()) return true;
        if (p.isInfinity() != q.isInfinity()) return false;
        return _.getX(p).eq(_.getX(q));
    }

    // RFC 7748 X25519 clamped scalar multiplication (32-byte little-endian inputs & output)
    pub fn x25519(scalar_in: [32]u8, u_in: [32]u8): [32]u8 {
        let k_bytes: [32]u8 = [0; 32];
        @memcpy(k_bytes[0..32], scalar_in[0..32]);
        k_bytes[0] &= 248;
        k_bytes[31] &= 127;
        k_bytes[31] |= 64;

        let u_bytes: [32]u8 = [0; 32];
        @memcpy(u_bytes[0..32], u_in[0..32]);
        u_bytes[31] &= 127;

        const k = BigUint.fromBytesLE(k_bytes[0..32]);
        const u = _.base.red.reduce(BigUint.fromBytesLE(u_bytes[0..32]));
        const pt = MontPoint{ x: u, z: _.base.one };
        const res = _.mul(pt, k);
        const rx = _.getX(res);
        let out: [32]u8 = [0; 32];
        rx.toBytesLE(out[0..32]);
        return out;
    }

    pub fn x25519PublicKey(scalar_in: [32]u8): [32]u8 {
        let base_u: [32]u8 = [0; 32];
        base_u[0] = 9;
        return _.x25519(scalar_in, base_u);
    }
}

pub struct MontPoint {
    pub x: BigUint,
    pub z: BigUint,

    pub static fn infinity(): MontPoint {
        return MontPoint{
            x: BigUint.one(),
            z: BigUint.zero(),
        };
    }

    pub fn isInfinity(): bool {
        return _.z.isZero();
    }

    pub fn normalize(curve: *const MontCurve): MontPoint {
        return curve.normalize(_);
    }

    pub fn getX(curve: *const MontCurve): BigUint {
        return curve.getX(_);
    }

    pub fn validate(curve: *const MontCurve): bool {
        return curve.validate(_);
    }

    pub fn dbl(curve: *const MontCurve): MontPoint {
        return curve.dbl(_);
    }

    pub fn diffAdd(curve: *const MontCurve, other: MontPoint, diff: MontPoint): MontPoint {
        return curve.diffAdd(_, other, diff);
    }

    pub fn mul(curve: *const MontCurve, k: BigUint): MontPoint {
        return curve.mul(_, k);
    }

    pub fn eq(curve: *const MontCurve, other: MontPoint): bool {
        return curve.eqPoints(_, other);
    }

    pub fn encode(alloc: std.mem.Allocator, curve: *const MontCurve): ([]u8)! {
        return curve.encodePoint(alloc, _);
    }

    pub fn encodeHex(alloc: std.mem.Allocator, curve: *const MontCurve): ([]u8)! {
        return curve.encodePointHex(alloc, _);
    }

    pub fn inspect(alloc: std.mem.Allocator): ([]u8)! {
        if (_.isInfinity()) {
            return unsafe { alloc.dupe(u8, "<EC Point Infinity>") };
        }
        const xh = try _.x.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(xh); } }
        const zh = try _.z.toHexAlloc(alloc, 1);
        defer { unsafe { alloc.free(zh); } }
        return std.fmt.allocPrint(alloc, "<EC Point x: {s} z: {s}>", .{ xh, zh });
    }
}

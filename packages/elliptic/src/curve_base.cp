// packages/elliptic/src/curve_base.cp
// BaseCurve and BasePoint abstractions shared by Short Weierstrass, Montgomery, and Twisted Edwards curves

const std = @import("std");
import { BigUint, RedCtx, PrimeKind } from "./bigint_mod.cp";
import { EllipticError, Encoding, HashKind, toHex, toArray } from "./utils.cp";

pub enum CurveType {
    Short,
    Mont,
    Edwards,

    pub fn asStr(): string {
        return switch (_) {
            .Short => "short",
            .Mont => "mont",
            .Edwards => "edwards",
        };
    }
}

pub enum PointFormat {
    Uncompressed,
    CompressedEven,
    CompressedOdd,
    HybridEven,
    HybridOdd,
}

pub struct BaseCurveConfig {
    pub curve_type: CurveType,
    pub prime_kind: PrimeKind = .General,
    pub p_hex: string,
    pub n_hex: string,
    pub h_u64: u64 = 1,
    pub hash_kind: HashKind = .Sha256,
    pub maxwell_trick: bool = true,
}

pub struct BaseCurve {
    pub curve_type: CurveType,
    pub p: BigUint,
    pub red: RedCtx,
    pub zero: BigUint,
    pub one: BigUint,
    pub two: BigUint,
    pub three: BigUint,
    pub n: BigUint,
    pub nh: BigUint,
    pub h: BigUint,
    pub p_bit_len: usize,
    pub n_bit_len: usize,
    pub p_byte_len: usize,
    pub n_byte_len: usize,
    pub maxwell_trick: bool,
    pub hash_kind: HashKind,

    pub static fn init(conf: BaseCurveConfig): BaseCurve! {
        const p = try BigUint.fromHex(conf.p_hex);
        const n = try BigUint.fromHex(conf.n_hex);
        if (p.isZero() || n.isZero()) {
            return EllipticError.InvalidCurve;
        }
        const red = RedCtx.init(p, conf.prime_kind);
        const p_bit_len = p.bitLength();
        const n_bit_len = n.bitLength();
        const p_byte_len = (p_bit_len + 7) / 8;
        const n_byte_len = (n_bit_len + 7) / 8;
        const maxwell = conf.maxwell_trick && p.gt(n) && p.sub(n).bitLength() < p_bit_len / 2;

        return BaseCurve{
            curve_type: conf.curve_type,
            p: p,
            red: red,
            zero: BigUint.zero(),
            one: BigUint.one(),
            two: BigUint.two(),
            three: BigUint.three(),
            n: n,
            nh: n.shr1(),
            h: BigUint.fromU64(conf.h_u64),
            p_bit_len: p_bit_len,
            n_bit_len: n_bit_len,
            p_byte_len: p_byte_len,
            n_byte_len: n_byte_len,
            maxwell_trick: maxwell,
            hash_kind: conf.hash_kind,
        };
    }

    pub fn redAdd(a: BigUint, b: BigUint): BigUint {
        return _.red.add(a, b);
    }

    pub fn redSub(a: BigUint, b: BigUint): BigUint {
        return _.red.sub(a, b);
    }

    pub fn redNeg(a: BigUint): BigUint {
        return _.red.neg(a);
    }

    pub fn redMul(a: BigUint, b: BigUint): BigUint {
        return _.red.mul(a, b);
    }

    pub fn redSqr(a: BigUint): BigUint {
        return _.red.sqr(a);
    }

    pub fn redInv(a: BigUint): BigUint! {
        return _.red.inv(a);
    }

    pub fn redSqrt(a: BigUint): BigUint? {
        return _.red.sqrt(a);
    }

    pub fn isValidFieldElem(v: BigUint): bool {
        return v.lt(_.p);
    }

    pub fn isValidScalar(k: BigUint): bool {
        return !k.isZero() && k.lt(_.n);
    }

    pub fn normalizeScalar(k: BigUint): BigUint {
        if (k.lt(_.n)) return k;
        return k.mod(_.n);
    }
}

pub struct BasePointHeader {
    pub format: PointFormat,
    pub is_odd: bool,
    pub x_bytes: []const u8,
    pub y_bytes: ([]const u8)?,
}

pub fn encodeAffineBytes(alloc: std.mem.Allocator, x: BigUint, y: BigUint, coord_len: usize, compact: bool): ([]u8)! {
    if (compact) {
        let out = try unsafe { alloc.alloc(u8, 1 + coord_len) };
        out[0] = if (y.isEven()) 0x02 else 0x03;
        x.toBytesBE(out[1 .. 1 + coord_len]);
        return out;
    }
    let out = try unsafe { alloc.alloc(u8, 1 + coord_len * 2) };
    out[0] = 0x04;
    x.toBytesBE(out[1 .. 1 + coord_len]);
    y.toBytesBE(out[1 + coord_len .. 1 + coord_len * 2]);
    return out;
}

pub fn encodeAffineHex(alloc: std.mem.Allocator, x: BigUint, y: BigUint, coord_len: usize, compact: bool): ([]u8)! {
    const raw = try encodeAffineBytes(alloc, x, y, coord_len, compact);
    defer { unsafe { alloc.free(raw); } }
    return toHex(alloc, raw);
}

pub fn decodeAffineHeader(bytes: []const u8, coord_len: usize): BasePointHeader! {
    if (bytes.len == 0) {
        return EllipticError.InvalidPoint;
    }
    const prefix = bytes[0];
    if (prefix == 0x04) {
        if (bytes.len != 1 + coord_len * 2) {
            return EllipticError.InvalidPoint;
        }
        return BasePointHeader{
            format: .Uncompressed,
            is_odd: false,
            x_bytes: bytes[1 .. 1 + coord_len],
            y_bytes: bytes[1 + coord_len .. 1 + coord_len * 2],
        };
    }
    if (prefix == 0x02 || prefix == 0x03) {
        if (bytes.len != 1 + coord_len) {
            return EllipticError.InvalidPoint;
        }
        return BasePointHeader{
            format: if (prefix == 0x02) .CompressedEven else .CompressedOdd,
            is_odd: prefix == 0x03,
            x_bytes: bytes[1 .. 1 + coord_len],
            y_bytes: null,
        };
    }
    if (prefix == 0x06 || prefix == 0x07) {
        if (bytes.len != 1 + coord_len * 2) {
            return EllipticError.InvalidPoint;
        }
        return BasePointHeader{
            format: if (prefix == 0x06) .HybridEven else .HybridOdd,
            is_odd: prefix == 0x07,
            x_bytes: bytes[1 .. 1 + coord_len],
            y_bytes: bytes[1 + coord_len .. 1 + coord_len * 2],
        };
    }
    return EllipticError.InvalidPoint;
}

pub fn decodePointBytesFromInput(alloc: std.mem.Allocator, data: []const u8, enc: Encoding): ([]u8)! {
    return toArray(alloc, data, enc);
}

pub fn encodePointCompactInfo(compact: bool, enc: Encoding): string {
    if (compact) {
        return if (enc == .Hex) "compressed-hex" else "compressed-raw";
    }
    return if (enc == .Hex) "uncompressed-hex" else "uncompressed-raw";
}

// Helper for computing window size for w-NAF scalar multiplication
pub fn optimalNafWindow(bit_len: usize): u4 {
    if (bit_len >= 512) return 5;
    if (bit_len >= 256) return 4;
    return 4;
}

// Helper to compute exact precomputed odd-multiple table length for a given w-NAF window
pub fn nafTableSize(w: u4): usize {
    return @as(usize, 1) << (@as(u6, w) - 1);
}

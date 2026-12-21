// Source: npm/ecc-jsbn@0.2.0 (https://github.com/quartzjer/ecc-jsbn, MIT) | Upstream LOC: 861 -> CP LOC: 994 (115.4%)
// Elliptic Curve Cryptography (ECKey, ECDH, SEC named curves) over jsbn BigInteger.

const std = @import("std");
import { BigInteger, nbv } from "jsbn";
import { ECFieldElementFp, ECPointFp, ECCurveFp, zeroPadHex } from "./ec.cp";
import { X9ECParameters, secp128r1, secp160k1, secp160r1, secp192k1, secp192r1, secp224r1, secp256r1 } from "./sec.cp";

pub const FieldElementFp = ECFieldElementFp;
pub const PointFp = ECPointFp;
pub const CurveFp = ECCurveFp;
pub const ECParameters = X9ECParameters;
pub const curveSecp128r1 = secp128r1;
pub const curveSecp160k1 = secp160k1;
pub const curveSecp160r1 = secp160r1;
pub const curveSecp192k1 = secp192k1;
pub const curveSecp192r1 = secp192r1;
pub const curveSecp224r1 = secp224r1;
pub const curveSecp256r1 = secp256r1;

pub enum NamedCurve {
    secp128r1,
    secp160k1,
    secp160r1,
    secp192k1,
    secp192r1,
    secp224r1,
    secp256r1,
}

pub fn getCurveByName(allocator: std.mem.Allocator, kind: NamedCurve): !X9ECParameters {
    return switch (kind) {
        .secp128r1 => secp128r1(allocator),
        .secp160k1 => secp160k1(allocator),
        .secp160r1 => secp160r1(allocator),
        .secp192k1 => secp192k1(allocator),
        .secp192r1 => secp192r1(allocator),
        .secp224r1 => secp224r1(allocator),
        .secp256r1 => secp256r1(allocator),
    };
}

pub struct ECKey {
    allocator: std.mem.Allocator,
    params: X9ECParameters,
    byte_len: usize,
    pub_point: ECPointFp?,
    priv_key: BigInteger?,
    public_key_hex: ([]u8)?,
    private_key_hex: ([]u8)?,

    pub static fn fromPrivateHex(allocator: std.mem.Allocator, kind: NamedCurve, priv_hex: []const u8): !ECKey {
        let params = try getCurveByName(allocator, kind);
        errdefer params.deinit();
        const byte_len = params.n.bitLength() / 8;
        let priv_key = try BigInteger.fromString(allocator, priv_hex, 16);
        errdefer priv_key.deinit();
        let pt = try params.g.multiply(allocator, &params.curve, &priv_key);
        errdefer pt.deinit();
        const pub_hex = try params.curve.encodeCompressedPointHex(allocator, &pt);
        errdefer { unsafe { allocator.free(pub_hex); } }
        const raw_priv = try priv_key.toHex(allocator);
        defer { unsafe { allocator.free(raw_priv); } }
        const padded_priv = try zeroPadHex(allocator, raw_priv, byte_len * 2);
        return ECKey{
            allocator: allocator,
            params: params,
            byte_len: byte_len,
            pub_point: pt,
            priv_key: priv_key,
            public_key_hex: pub_hex,
            private_key_hex: padded_priv,
        };
    }

    pub static fn fromPublicHex(allocator: std.mem.Allocator, kind: NamedCurve, pub_hex: []const u8): !ECKey {
        let params = try getCurveByName(allocator, kind);
        errdefer params.deinit();
        const byte_len = params.n.bitLength() / 8;
        let pt = try params.curve.decodePointHex(allocator, pub_hex);
        errdefer pt.deinit();
        const enc = try params.curve.encodeCompressedPointHex(allocator, &pt);
        return ECKey{
            allocator: allocator,
            params: params,
            byte_len: byte_len,
            pub_point: pt,
            priv_key: null,
            public_key_hex: enc,
            private_key_hex: null,
        };
    }

    pub static fn generate(allocator: std.mem.Allocator, kind: NamedCurve, seed_bytes: []const u8): !ECKey {
        let params = try getCurveByName(allocator, kind);
        errdefer params.deinit();
        const byte_len = params.n.bitLength() / 8;
        let one = try nbv(allocator, 1);
        defer one.deinit();
        let n1 = try params.n.subtract(allocator, &one);
        defer n1.deinit();
        let r = try BigInteger.fromBytes(allocator, seed_bytes);
        defer r.deinit();
        let rmod = try r.mod(allocator, &n1);
        defer rmod.deinit();
        let priv_key = try rmod.add(allocator, &one);
        errdefer priv_key.deinit();
        let pt = try params.g.multiply(allocator, &params.curve, &priv_key);
        errdefer pt.deinit();
        const pub_hex = try params.curve.encodeCompressedPointHex(allocator, &pt);
        errdefer { unsafe { allocator.free(pub_hex); } }
        const raw_priv = try priv_key.toHex(allocator);
        defer { unsafe { allocator.free(raw_priv); } }
        const padded_priv = try zeroPadHex(allocator, raw_priv, byte_len * 2);
        return ECKey{
            allocator: allocator,
            params: params,
            byte_len: byte_len,
            pub_point: pt,
            priv_key: priv_key,
            public_key_hex: pub_hex,
            private_key_hex: padded_priv,
        };
    }

    pub fn deinit(*_) {
        _.params.deinit();
        if (_.pub_point != null) _.pub_point.?.deinit();
        if (_.priv_key != null) _.priv_key.?.deinit();
        if (_.public_key_hex != null) unsafe { _.allocator.free(_.public_key_hex.?); }
        if (_.private_key_hex != null) unsafe { _.allocator.free(_.private_key_hex.?); }
    }

    pub fn deriveSharedSecretHex(allocator: std.mem.Allocator, peer: &ECKey): ![]u8 {
        if (_.priv_key == null || peer.pub_point == null) return error.MissingKeyMaterial;
        let s_pt = try peer.pub_point.?.multiply(allocator, &_.params.curve, &_.priv_key.?);
        defer s_pt.deinit();
        let sx = try s_pt.getX(allocator, &_.params.curve);
        defer sx.deinit();
        const raw = try sx.x.toHex(allocator);
        defer { unsafe { allocator.free(raw); } }
        return zeroPadHex(allocator, raw, _.byte_len * 2);
    }
}

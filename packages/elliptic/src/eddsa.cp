// packages/elliptic/src/eddsa.cp
// Pure-CP EdDSA (Ed25519) signing, verification, key pair management, and signature encoding
// Uses cap:crypto / std.crypto.hash.sha2.Sha512 and EdwardsCurve (Ed25519)

const std = @import("std");
import { BigUint } from "./bigint_mod.cp";
import { EllipticError, Encoding, toArray, toHex as bytesToHex, toHexUpper, intFromLE } from "./utils.cp";
import { EdwardsCurve, EdwardsPoint } from "./curve_edwards.cp";
import { ed25519 } from "./curves.cp";

pub struct EdDSASignature {
    pub r_point: EdwardsPoint,
    pub s_scalar: BigUint,
    pub r_encoded: [32]u8,
    pub s_encoded: [32]u8,

    pub static fn fromComponents(curve: *const EdwardsCurve, r_pt: EdwardsPoint, s_val: BigUint): EdDSASignature! {
        let r_enc: [32]u8 = [0; 32];
        try curve.encodePointEd(r_pt, r_enc[0..32]);
        let s_enc: [32]u8 = [0; 32];
        s_val.toBytesLE(s_enc[0..32]);
        return EdDSASignature{
            r_point: r_pt,
            s_scalar: s_val,
            r_encoded: r_enc,
            s_encoded: s_enc,
        };
    }

    pub static fn fromBytes(curve: *const EdwardsCurve, bytes: []const u8): EdDSASignature! {
        if (bytes.len != 64) {
            return EllipticError.InvalidSignature;
        }
        let r_enc: [32]u8 = [0; 32];
        let s_enc: [32]u8 = [0; 32];
        @memcpy(r_enc[0..32], bytes[0..32]);
        @memcpy(s_enc[0..32], bytes[32..64]);

        const r_pt = try curve.decodePointEd(r_enc[0..32]);
        const s_val = intFromLE(s_enc[0..32]);
        return EdDSASignature{
            r_point: r_pt,
            s_scalar: s_val,
            r_encoded: r_enc,
            s_encoded: s_enc,
        };
    }

    pub static fn fromHex(alloc: std.mem.Allocator, curve: *const EdwardsCurve, hex_str: string): EdDSASignature! {
        const bytes = try toArray(alloc, hex_str, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return EdDSASignature.fromBytes(curve, bytes);
    }

    pub fn R(): EdwardsPoint {
        return _.r_point;
    }

    pub fn S(): BigUint {
        return _.s_scalar;
    }

    pub fn Rencoded(): [32]u8 {
        return _.r_encoded;
    }

    pub fn Sencoded(): [32]u8 {
        return _.s_encoded;
    }

    pub fn toBytes(): [64]u8 {
        let out: [64]u8 = [0; 64];
        @memcpy(out[0..32], _.r_encoded[0..32]);
        @memcpy(out[32..64], _.s_encoded[0..32]);
        return out;
    }

    pub fn toBytesAlloc(alloc: std.mem.Allocator): ([]u8)! {
        const arr = _.toBytes();
        return unsafe { alloc.dupe(u8, arr[0..64]) };
    }

    pub fn toHex(alloc: std.mem.Allocator): ([]u8)! {
        const arr = _.toBytes();
        return toHexUpper(alloc, arr[0..64]);
    }

    pub fn toHexLower(alloc: std.mem.Allocator): ([]u8)! {
        const arr = _.toBytes();
        return bytesToHex(alloc, arr[0..64]);
    }

    pub fn eq(other: EdDSASignature): bool {
        return std.mem.eql(u8, _.r_encoded[0..32], other.r_encoded[0..32]) &&
            std.mem.eql(u8, _.s_encoded[0..32], other.s_encoded[0..32]);
    }
}

pub struct EdDSAKeyPair {
    pub curve: EdwardsCurve,
    pub has_secret: bool,
    pub secret_bytes: [32]u8,
    pub hash_bytes: [64]u8,
    pub priv_bytes: [32]u8,
    pub priv_scalar: BigUint,
    pub message_prefix: [32]u8,
    pub pub_point: EdwardsPoint,
    pub pub_bytes: [32]u8,

    pub static fn fromSecret(curve: EdwardsCurve, secret_in: []const u8): EdDSAKeyPair! {
        if (secret_in.len != 32) {
            return EllipticError.InvalidPrivateKey;
        }
        let sec: [32]u8 = [0; 32];
        @memcpy(sec[0..32], secret_in[0..32]);

        let h: [64]u8 = undefined;
        std.crypto.hash.sha2.Sha512.hash(sec[0..32], &h, .{});

        let pbytes: [32]u8 = [0; 32];
        @memcpy(pbytes[0..32], h[0..32]);
        pbytes[0] &= 248;
        pbytes[31] &= 127;
        pbytes[31] |= 64;

        let prefix: [32]u8 = [0; 32];
        @memcpy(prefix[0..32], h[32..64]);

        const priv_scalar = intFromLE(pbytes[0..32]);
        const pub_pt = curve.mul(curve.g, priv_scalar);
        let pub_b: [32]u8 = [0; 32];
        try curve.encodePointEd(pub_pt, pub_b[0..32]);

        return EdDSAKeyPair{
            curve: curve,
            has_secret: true,
            secret_bytes: sec,
            hash_bytes: h,
            priv_bytes: pbytes,
            priv_scalar: priv_scalar,
            message_prefix: prefix,
            pub_point: pub_pt,
            pub_bytes: pub_b,
        };
    }

    pub static fn fromSecretHex(alloc: std.mem.Allocator, curve: EdwardsCurve, secret_hex: string): EdDSAKeyPair! {
        const bytes = try toArray(alloc, secret_hex, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return EdDSAKeyPair.fromSecret(curve, bytes);
    }

    pub static fn fromPublic(curve: EdwardsCurve, pub_in: []const u8): EdDSAKeyPair! {
        if (pub_in.len != 32) {
            return EllipticError.InvalidPublicKey;
        }
        let pub_b: [32]u8 = [0; 32];
        @memcpy(pub_b[0..32], pub_in[0..32]);
        const pub_pt = try curve.decodePointEd(pub_b[0..32]);

        return EdDSAKeyPair{
            curve: curve,
            has_secret: false,
            secret_bytes: [0; 32],
            hash_bytes: [0; 64],
            priv_bytes: [0; 32],
            priv_scalar: BigUint.zero(),
            message_prefix: [0; 32],
            pub_point: pub_pt,
            pub_bytes: pub_b,
        };
    }

    pub static fn fromPublicHex(alloc: std.mem.Allocator, curve: EdwardsCurve, pub_hex: string): EdDSAKeyPair! {
        const bytes = try toArray(alloc, pub_hex, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return EdDSAKeyPair.fromPublic(curve, bytes);
    }

    pub fn secret(): [32]u8! {
        if (!_.has_secret) return EllipticError.InvalidPrivateKey;
        return _.secret_bytes;
    }

    pub fn privScalar(): BigUint! {
        if (!_.has_secret) return EllipticError.InvalidPrivateKey;
        return _.priv_scalar;
    }

    pub fn privBytes(): [32]u8! {
        if (!_.has_secret) return EllipticError.InvalidPrivateKey;
        return _.priv_bytes;
    }

    pub fn messagePrefix(): [32]u8! {
        if (!_.has_secret) return EllipticError.InvalidPrivateKey;
        return _.message_prefix;
    }

    pub fn pubPoint(): EdwardsPoint {
        return _.pub_point;
    }

    pub fn pubBytes(): [32]u8 {
        return _.pub_bytes;
    }

    pub fn getSecretHex(alloc: std.mem.Allocator): ([]u8)! {
        if (!_.has_secret) return EllipticError.InvalidPrivateKey;
        return bytesToHex(alloc, _.secret_bytes[0..32]);
    }

    pub fn getPublicHex(alloc: std.mem.Allocator): ([]u8)! {
        return bytesToHex(alloc, _.pub_bytes[0..32]);
    }

    pub fn sign(message: []const u8): EdDSASignature! {
        const ed = EdDSA{ curve: _.curve, g: _.curve.g, encoding_len: 32 };
        return ed.sign(message, _);
    }

    pub fn verify(message: []const u8, sig: EdDSASignature): bool {
        const ed = EdDSA{ curve: _.curve, g: _.curve.g, encoding_len: 32 };
        return ed.verify(message, sig, _);
    }
}

pub struct EdDSA {
    pub curve: EdwardsCurve,
    pub g: EdwardsPoint,
    pub encoding_len: usize,

    pub static fn init(): EdDSA! {
        const c = try ed25519();
        return EdDSA{
            curve: c,
            g: c.g,
            encoding_len: 32,
        };
    }

    pub static fn fromName(curve_name: string): EdDSA! {
        if (!std.mem.eql(u8, curve_name, "ed25519")) {
            return EllipticError.UnknownCurve;
        }
        return EdDSA.init();
    }

    pub fn keyFromSecret(secret: []const u8): EdDSAKeyPair! {
        return EdDSAKeyPair.fromSecret(_.curve, secret);
    }

    pub fn keyFromSecretHex(alloc: std.mem.Allocator, secret_hex: string): EdDSAKeyPair! {
        return EdDSAKeyPair.fromSecretHex(alloc, _.curve, secret_hex);
    }

    pub fn keyFromPublic(pub_bytes: []const u8): EdDSAKeyPair! {
        return EdDSAKeyPair.fromPublic(_.curve, pub_bytes);
    }

    pub fn keyFromPublicHex(alloc: std.mem.Allocator, pub_hex: string): EdDSAKeyPair! {
        return EdDSAKeyPair.fromPublicHex(alloc, _.curve, pub_hex);
    }

    pub fn hashInt2(p1: []const u8, p2: []const u8): BigUint {
        let h = std.crypto.hash.sha2.Sha512.init(.{});
        if (p1.len > 0) h.update(p1);
        if (p2.len > 0) h.update(p2);
        let digest: [64]u8 = undefined;
        h.final(&digest);
        return intFromLE(digest[0..64]).mod(_.curve.base.n);
    }

    pub fn hashInt3(p1: []const u8, p2: []const u8, p3: []const u8): BigUint {
        let h = std.crypto.hash.sha2.Sha512.init(.{});
        if (p1.len > 0) h.update(p1);
        if (p2.len > 0) h.update(p2);
        if (p3.len > 0) h.update(p3);
        let digest: [64]u8 = undefined;
        h.final(&digest);
        return intFromLE(digest[0..64]).mod(_.curve.base.n);
    }

    pub fn encodePoint(pt: EdwardsPoint): [32]u8! {
        let out: [32]u8 = [0; 32];
        try _.curve.encodePointEd(pt, out[0..32]);
        return out;
    }

    pub fn decodePoint(bytes: []const u8): EdwardsPoint! {
        return _.curve.decodePointEd(bytes);
    }

    pub fn encodeInt(num: BigUint): [32]u8 {
        let out: [32]u8 = [0; 32];
        num.toBytesLE(out[0..32]);
        return out;
    }

    pub fn decodeInt(bytes: []const u8): BigUint {
        return intFromLE(bytes);
    }

    pub fn makeSignature(bytes: []const u8): EdDSASignature! {
        const c = _.curve;
        return EdDSASignature.fromBytes(&c, bytes);
    }

    pub fn makeSignatureHex(alloc: std.mem.Allocator, hex_str: string): EdDSASignature! {
        const c = _.curve;
        return EdDSASignature.fromHex(alloc, &c, hex_str);
    }

    pub fn sign(message: []const u8, key: EdDSAKeyPair): EdDSASignature! {
        if (!key.has_secret) {
            return EllipticError.InvalidPrivateKey;
        }
        const r = _.hashInt2(key.message_prefix[0..32], message);
        const r_pt = _.curve.mul(_.g, r);
        const r_enc = try _.encodePoint(r_pt);

        const k = _.hashInt3(r_enc[0..32], key.pub_bytes[0..32], message);
        const ks = k.modMul(key.priv_scalar, _.curve.base.n);
        const s_val = r.modAdd(ks, _.curve.base.n);
        const s_enc = _.encodeInt(s_val);

        return EdDSASignature{
            r_point: r_pt,
            s_scalar: s_val,
            r_encoded: r_enc,
            s_encoded: s_enc,
        };
    }

    pub fn verify(message: []const u8, sig: EdDSASignature, key: EdDSAKeyPair): bool {
        if (sig.s_scalar.ge(_.curve.base.n)) {
            return false;
        }
        const k = _.hashInt3(sig.r_encoded[0..32], key.pub_bytes[0..32], message);
        const sg = _.curve.mul(_.g, sig.s_scalar);
        const ak = _.curve.mul(key.pub_point, k);
        const r_plus_ak = _.curve.add(sig.r_point, ak);
        return _.curve.eqPoints(r_plus_ak, sg);
    }
}

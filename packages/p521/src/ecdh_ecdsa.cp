// packages/p521/src/ecdh_ecdsa.cp
// Ported from p521@0.14.1 `src/ecdh.rs` and `src/ecdsa.rs`
// - ECDH: `SecretKey`, `PublicKey`, `SharedSecret`, `diffieHellman`
// - ECDSA-SHA-512: `Signature` (132-byte fixed & ASN.1 DER encode/decode, low-S normalization),
//   RFC 6979 deterministic nonce generation with HMAC-SHA-512 (reusing `cap:crypto` `sha512Raw`),
//   `SigningKey`, `VerifyingKey` (sign, signPrehash, verify, verifyPrehash)

import { sha512Raw } from "cap:crypto";
import { P521Error, U576 } from "./u576.cp";
import { FieldElement } from "./field.cp";
import { Scalar, NonZeroScalar } from "./scalar.cp";
import { AffinePoint, ProjectivePoint } from "./point.cp";

// ============================================================================
// HMAC-SHA-512 Helper (reusing `cap:crypto` `sha512Raw`)
// ============================================================================

/// Compute HMAC-SHA-512(key, data) -> 64-byte MAC.
pub fn hmacSha512(alloc: std.mem.Allocator, key: []const u8, data: []const u8): P521Error![64]u8 {
    let block_size: usize = 128;
    let key_block: [128]u8 = undefined;
    let i: usize = 0;
    while (i < block_size) {
        key_block[i] = 0;
        i += 1;
    }
    if (key.len > block_size) {
        let kh: [64]u8 = undefined;
        sha512Raw(&kh, key);
        i = 0;
        while (i < 64) {
            key_block[i] = kh[i];
            i += 1;
        }
    } else {
        i = 0;
        while (i < key.len) {
            key_block[i] = key[i];
            i += 1;
        }
    }

    let inner_buf = unsafe { alloc.alloc(u8, block_size + data.len) } catch return P521Error.OutOfMemory;
    defer { unsafe { alloc.free(inner_buf); } }
    i = 0;
    while (i < block_size) {
        inner_buf[i] = key_block[i] ^ 0x36;
        i += 1;
    }
    i = 0;
    while (i < data.len) {
        inner_buf[block_size + i] = data[i];
        i += 1;
    }
    let inner_hash: [64]u8 = undefined;
    sha512Raw(&inner_hash, inner_buf);

    let outer_buf: [192]u8 = undefined;
    i = 0;
    while (i < block_size) {
        outer_buf[i] = key_block[i] ^ 0x5C;
        i += 1;
    }
    i = 0;
    while (i < 64) {
        outer_buf[block_size + i] = inner_hash[i];
        i += 1;
    }
    let out: [64]u8 = undefined;
    sha512Raw(&out, outer_buf[0..192]);
    return out;
}

/// RFC 6979 Section 3.2 deterministic nonce `k` generation for P-521 with HMAC-SHA-512.
pub fn rfc6979GenerateK(
    alloc: std.mem.Allocator,
    secret: NonZeroScalar,
    msg_hash: []const u8,
): P521Error!NonZeroScalar {
    let x_bytes = secret.toBytes();
    let h1 = Scalar.fromBytesReduced(msg_hash).toBytes();

    // Step b: V = 0x01 * 64
    let v: [64]u8 = undefined;
    let k_mac: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 64) {
        v[i] = 0x01;
        k_mac[i] = 0x00;
        i += 1;
    }

    // Step d: K = HMAC_K(V || 0x00 || int2octets(x) || bits2octets(h1))
    let seed0: [64 + 1 + 66 + 66]u8 = undefined;
    i = 0;
    while (i < 64) {
        seed0[i] = v[i];
        i += 1;
    }
    seed0[64] = 0x00;
    i = 0;
    while (i < 66) {
        seed0[65 + i] = x_bytes[i];
        seed0[131 + i] = h1[i];
        i += 1;
    }
    k_mac = try hmacSha512(alloc, k_mac[0..64], seed0[0..197]);

    // Step e: V = HMAC_K(V)
    v = try hmacSha512(alloc, k_mac[0..64], v[0..64]);

    // Step f: K = HMAC_K(V || 0x01 || int2octets(x) || bits2octets(h1))
    i = 0;
    while (i < 64) {
        seed0[i] = v[i];
        i += 1;
    }
    seed0[64] = 0x01;
    k_mac = try hmacSha512(alloc, k_mac[0..64], seed0[0..197]);

    // Step g: V = HMAC_K(V)
    v = try hmacSha512(alloc, k_mac[0..64], v[0..64]);

    // Step h: Generate candidate 66-byte T (need 2 blocks of 64 bytes -> take top 521 bits)
    let attempt: usize = 0;
    while (attempt < 64) {
        let t_buf: [128]u8 = undefined;
        v = try hmacSha512(alloc, k_mac[0..64], v[0..64]);
        i = 0;
        while (i < 64) {
            t_buf[i] = v[i];
            i += 1;
        }
        v = try hmacSha512(alloc, k_mac[0..64], v[0..64]);
        i = 0;
        while (i < 64) {
            t_buf[64 + i] = v[i];
            i += 1;
        }

        // bits2int: take first 521 bits of t_buf (66 bytes shifted right by 7 bits)
        let cand_bytes: [66]u8 = undefined;
        cand_bytes[0] = t_buf[0] >> 7;
        i = 1;
        while (i < 66) {
            cand_bytes[i] = (t_buf[i - 1] << 1) | (t_buf[i] >> 7);
            i += 1;
        }
        let maybe_k = Scalar.fromBytes(cand_bytes[0..66]) catch {
            // Retry with updated K, V
            let retry_in: [65]u8 = undefined;
            let j: usize = 0;
            while (j < 64) {
                retry_in[j] = v[j];
                j += 1;
            }
            retry_in[64] = 0x00;
            k_mac = try hmacSha512(alloc, k_mac[0..64], retry_in[0..65]);
            v = try hmacSha512(alloc, k_mac[0..64], v[0..64]);
            attempt += 1;
            continue;
        };
        if (!maybe_k.isZero()) {
            return try NonZeroScalar.new(maybe_k);
        }
        attempt += 1;
    }
    return P521Error.InvalidSecretKey;
}

// ============================================================================
// ECDH (`src/ecdh.rs`): SecretKey, PublicKey, SharedSecret, diffieHellman
// ============================================================================

pub struct SecretKey {
    scalar: NonZeroScalar;

    pub static fn fromBytes(bytes: []const u8): P521Error!SecretKey {
        let nz = try NonZeroScalar.fromBytes(bytes);
        return SecretKey { scalar: nz };
    }

    pub static fn fromScalar(s: NonZeroScalar): SecretKey {
        return SecretKey { scalar: s };
    }

    pub fn toBytes(): [66]u8 {
        return _.scalar.toBytes();
    }

    pub fn publicKey(): PublicKey {
        let pt = ProjectivePoint.generator().mul(_.scalar.scalar).toAffine();
        return PublicKey { point: pt };
    }
}

pub struct PublicKey {
    point: AffinePoint;

    pub static fn fromSec1Bytes(bytes: []const u8): P521Error!PublicKey {
        let pt = try AffinePoint.fromSec1Bytes(bytes);
        if (pt.isIdentity()) return P521Error.InvalidPublicKey;
        return PublicKey { point: pt };
    }

    pub static fn fromAffine(pt: AffinePoint): P521Error!PublicKey {
        if (pt.isIdentity() || !pt.isOnCurve()) return P521Error.InvalidPublicKey;
        return PublicKey { point: pt };
    }

    pub fn toSec1Compressed(): P521Error![67]u8 {
        return try _.point.toSec1Compressed();
    }

    pub fn toSec1Uncompressed(): P521Error![133]u8 {
        return try _.point.toSec1Uncompressed();
    }

    pub fn eq(other: PublicKey): bool {
        return _.point.eq(other.point);
    }
}

/// ECDH shared secret holding the 66-byte big-endian X coordinate of `secret * peer_public`.
pub struct SharedSecret {
    raw_bytes: [66]u8;

    pub fn rawSecretBytes(): [66]u8 {
        return _.raw_bytes;
    }

    pub fn eq(other: SharedSecret): bool {
        let diff: u8 = 0;
        let i: usize = 0;
        while (i < 66) {
            diff |= _.raw_bytes[i] ^ other.raw_bytes[i];
            i += 1;
        }
        return diff == 0;
    }
}

/// Compute NIST P-521 Elliptic Curve Diffie-Hellman shared secret.
pub fn diffieHellman(secret: NonZeroScalar, peer_public: AffinePoint): P521Error!SharedSecret {
    if (peer_public.isIdentity() || !peer_public.isOnCurve()) return P521Error.InvalidPublicKey;
    let shared_pt = peer_public.toProjective().mul(secret.scalar).toAffine();
    if (shared_pt.isIdentity()) return P521Error.InvalidPublicKey;
    return SharedSecret { raw_bytes: shared_pt.x.toBytes() };
}

// ============================================================================
// ECDSA-SHA-512 (`src/ecdsa.rs`): Signature, SigningKey, VerifyingKey
// ============================================================================

/// Fixed-size 132-byte ECDSA signature `(r, s)` on NIST P-521.
pub struct Signature {
    r: NonZeroScalar;
    s: NonZeroScalar;

    pub static fn fromScalars(r: Scalar, s: Scalar): P521Error!Signature {
        let r_nz = NonZeroScalar.new(r) catch return P521Error.InvalidSignature;
        let s_nz = NonZeroScalar.new(s) catch return P521Error.InvalidSignature;
        return Signature { r: r_nz, s: s_nz };
    }

    pub static fn fromBytes(bytes: []const u8): P521Error!Signature {
        if (bytes.len != 132) return P521Error.InvalidLength;
        let r = Scalar.fromBytes(bytes[0..66]) catch return P521Error.InvalidSignature;
        let s = Scalar.fromBytes(bytes[66..132]) catch return P521Error.InvalidSignature;
        return try Signature.fromScalars(r, s);
    }

    pub fn toBytes(): [132]u8 {
        let out: [132]u8 = undefined;
        let rb = _.r.toBytes();
        let sb = _.s.toBytes();
        let i: usize = 0;
        while (i < 66) {
            out[i] = rb[i];
            out[66 + i] = sb[i];
            i += 1;
        }
        return out;
    }

    /// Normalize to low-S form (returns normalized signature if `s > (n-1)/2`).
    pub fn normalizeS(): Signature {
        if (_.s.scalar.isHigh()) {
            let neg_s = NonZeroScalar.new(_.s.scalar.neg()) catch _.s;
            return Signature { r: _.r, s: neg_s };
        }
        return _;
    }

    pub fn isLowS(): bool {
        return !_.s.scalar.isHigh();
    }

    pub fn eq(other: Signature): bool {
        return _.r.scalar.eq(other.r.scalar) && _.s.scalar.eq(other.s.scalar);
    }

    /// Encode signature as ASN.1 DER `SEQUENCE { INTEGER r, INTEGER s }`.
    pub fn toDer(alloc: std.mem.Allocator): P521Error![]u8 {
        let rb = _.r.toBytes();
        let sb = _.s.toBytes();
        let r_enc = try encodeDerInteger(alloc, rb[0..66]);
        defer { unsafe { alloc.free(r_enc); } }
        let s_enc = try encodeDerInteger(alloc, sb[0..66]);
        defer { unsafe { alloc.free(s_enc); } }

        let body_len = r_enc.len + s_enc.len;
        let header_len: usize = if (body_len < 128) 2 else 3;
        let out = unsafe { alloc.alloc(u8, header_len + body_len) } catch return P521Error.OutOfMemory;
        out[0] = 0x30;
        if (body_len < 128) {
            out[1] = @intCast(body_len);
        } else {
            out[1] = 0x81;
            out[2] = @intCast(body_len);
        }
        let pos = header_len;
        let i: usize = 0;
        while (i < r_enc.len) {
            out[pos] = r_enc[i];
            pos += 1;
            i += 1;
        }
        i = 0;
        while (i < s_enc.len) {
            out[pos] = s_enc[i];
            pos += 1;
            i += 1;
        }
        return out;
    }

    /// Decode ASN.1 DER signature `SEQUENCE { INTEGER r, INTEGER s }`.
    pub static fn fromDer(der: []const u8): P521Error!Signature {
        if (der.len < 8 || der[0] != 0x30) return P521Error.InvalidSignature;
        let pos: usize = 1;
        let seq_len: usize = 0;
        if (der[pos] < 0x80) {
            seq_len = @as(usize, der[pos]);
            pos += 1;
        } else if (der[pos] == 0x81 && pos + 1 < der.len) {
            seq_len = @as(usize, der[pos + 1]);
            pos += 2;
        } else {
            return P521Error.InvalidSignature;
        }
        if (pos + seq_len != der.len) return P521Error.InvalidSignature;

        let r_res = try decodeDerInteger66(der, pos);
        let s_res = try decodeDerInteger66(der, r_res.next_pos);
        if (s_res.next_pos != der.len) return P521Error.InvalidSignature;

        let r = Scalar.fromBytes(r_res.bytes[0..66]) catch return P521Error.InvalidSignature;
        let s = Scalar.fromBytes(s_res.bytes[0..66]) catch return P521Error.InvalidSignature;
        return try Signature.fromScalars(r, s);
    }
}

fn encodeDerInteger(alloc: std.mem.Allocator, raw: []const u8): P521Error![]u8 {
    let start: usize = 0;
    while (start + 1 < raw.len && raw[start] == 0) {
        start += 1;
    }
    let need_pad = (raw[start] & 0x80) != 0;
    let payload_len = (raw.len - start) + (if (need_pad) @as(usize, 1) else @as(usize, 0));
    let out = unsafe { alloc.alloc(u8, 2 + payload_len) } catch return P521Error.OutOfMemory;
    out[0] = 0x02;
    out[1] = @intCast(payload_len);
    let pos: usize = 2;
    if (need_pad) {
        out[pos] = 0x00;
        pos += 1;
    }
    let i = start;
    while (i < raw.len) {
        out[pos] = raw[i];
        pos += 1;
        i += 1;
    }
    return out;
}

struct DerIntResult {
    bytes: [66]u8;
    next_pos: usize;
}

fn decodeDerInteger66(der: []const u8, start: usize): P521Error!DerIntResult {
    if (start + 2 > der.len || der[start] != 0x02) return P521Error.InvalidSignature;
    let len: usize = @as(usize, der[start + 1]);
    let body_start = start + 2;
    if (body_start + len > der.len || len == 0) return P521Error.InvalidSignature;
    let s = body_start;
    let rem_len = len;
    if (der[s] == 0x00 && rem_len > 1) {
        s += 1;
        rem_len -= 1;
    }
    if (rem_len > 66) return P521Error.InvalidSignature;
    let out: [66]u8 = undefined;
    let i: usize = 0;
    while (i < 66) {
        out[i] = 0;
        i += 1;
    }
    let pad = 66 - rem_len;
    i = 0;
    while (i < rem_len) {
        out[pad + i] = der[s + i];
        i += 1;
    }
    return DerIntResult { bytes: out, next_pos: body_start + len };
}

/// ECDSA-SHA-512 Signing Key on NIST P-521.
pub struct SigningKey {
    secret: NonZeroScalar;

    pub static fn fromBytes(bytes: []const u8): P521Error!SigningKey {
        let nz = try NonZeroScalar.fromBytes(bytes);
        return SigningKey { secret: nz };
    }

    pub static fn fromSecretKey(sk: SecretKey): SigningKey {
        return SigningKey { secret: sk.scalar };
    }

    pub fn verifyingKey(): VerifyingKey {
        let pt = ProjectivePoint.generator().mul(_.secret.scalar).toAffine();
        return VerifyingKey { point: pt };
    }

    /// Sign a prehashed digest using deterministic RFC 6979 HMAC-SHA-512 nonce.
    pub fn signPrehash(alloc: std.mem.Allocator, prehash: []const u8): P521Error!Signature {
        let k = try rfc6979GenerateK(alloc, _.secret, prehash);
        return try _.signPrehashWithK(prehash, k);
    }

    /// Sign a prehashed digest with an explicit non-zero nonce `k` (useful for NIST CAVP test vectors).
    pub fn signPrehashWithK(prehash: []const u8, k: NonZeroScalar): P521Error!Signature {
        let z = Scalar.fromBytesReduced(prehash);
        let r_pt = ProjectivePoint.generator().mul(k.scalar).toAffine();
        if (r_pt.isIdentity()) return P521Error.InvalidSignature;
        let r_bytes = r_pt.x.toBytes();
        let r = Scalar.fromBytesReduced(r_bytes[0..66]);
        if (r.isZero()) return P521Error.InvalidSignature;

        let k_inv = try k.scalar.invert();
        let s = k_inv.mul(z.add(r.mul(_.secret.scalar)));
        if (s.isZero()) return P521Error.InvalidSignature;
        return try Signature.fromScalars(r, s);
    }

    /// Sign an arbitrary message using SHA-512 + RFC 6979 deterministic ECDSA.
    pub fn sign(alloc: std.mem.Allocator, msg: []const u8): P521Error!Signature {
        let digest: [64]u8 = undefined;
        sha512Raw(&digest, msg);
        return try _.signPrehash(alloc, digest[0..64]);
    }
}

/// ECDSA-SHA-512 Verifying Key on NIST P-521.
pub struct VerifyingKey {
    point: AffinePoint;

    pub static fn fromSec1Bytes(bytes: []const u8): P521Error!VerifyingKey {
        let pk = try PublicKey.fromSec1Bytes(bytes);
        return VerifyingKey { point: pk.point };
    }

    pub static fn fromPublicKey(pk: PublicKey): VerifyingKey {
        return VerifyingKey { point: pk.point };
    }

    /// Verify an ECDSA signature against a prehashed digest.
    pub fn verifyPrehash(prehash: []const u8, sig: Signature): bool {
        let z = Scalar.fromBytesReduced(prehash);
        let s_inv = sig.s.scalar.invert() catch return false;
        let w1 = z.mul(s_inv);
        let w2 = sig.r.scalar.mul(s_inv);
        let r_pt = ProjectivePoint.lincomb2(ProjectivePoint.generator(), w1, _.point.toProjective(), w2).toAffine();
        if (r_pt.isIdentity()) return false;
        let r_bytes = r_pt.x.toBytes();
        let x_mod_n = Scalar.fromBytesReduced(r_bytes[0..66]);
        return x_mod_n.eq(sig.r.scalar);
    }

    /// Verify an ECDSA-SHA-512 signature against an arbitrary message.
    pub fn verify(msg: []const u8, sig: Signature): bool {
        let digest: [64]u8 = undefined;
        sha512Raw(&digest, msg);
        return _.verifyPrehash(digest[0..64], sig);
    }
}

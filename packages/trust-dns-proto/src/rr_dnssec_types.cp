// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/dnssec/{algorithm,digest_type,nsec3,supported_algorithm,public_key,rsa_public_key,ec_public_key,key_format,keypair,trust_anchor,mod}.rs)
// DNSSEC core types: Algorithm, DigestType, Nsec3HashAlgorithm, SupportedAlgorithms, Proof, TrustAnchor,
// PublicKeyBuf, RsaPublicKey, EcPublicKey, and KeyPair (reusing cap:crypto).

import { bytesEq } from "cap:bin";
import { Base64Variant, encodeToSlice, decodeAlloc } from "cap:base64";
import {
    sha1Raw,
    sha256Raw,
    sha384Raw,
    sha512Raw,
    Ed25519KeyPair,
    EcdsaP256KeyPair,
} from "cap:crypto";
import { ProtoErr, fmtU64Into, fmtStrInto } from "./error.cp";
import { BinEncoder, BinDecoder, dupeBytes } from "./serialize_binary.cp";
import { toAsciiUpper } from "./rr_domain.cp";

const std = @import("std");

fn eqAsciiCi(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiUpper(a[i]) != toAsciiUpper(b[i])) { return false; }
        i += 1;
    }
    return true;
}

fn parseU8Dec(s: []const u8): u8? {
    if (s.len == 0 || s.len > 3) { return null; }
    let acc: u16 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < '0' || s[i] > '9') { return null; }
        acc = acc * 10 + ((s[i] - '0') as u16);
        if (acc > 255) { return null; }
        i += 1;
    }
    return acc as u8;
}

// ============================================================================
// DNSSEC Algorithm (RFC 4034, RFC 5155, RFC 5702, RFC 6605, RFC 8080)
// ============================================================================

@[Copy, Clone, Debug]
pub enum Algorithm {
    RSASHA1: void,
    RSASHA1NSEC3SHA1: void,
    RSASHA256: void,
    RSASHA512: void,
    ECDSAP256SHA256: void,
    ECDSAP384SHA384: void,
    ED25519: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): Algorithm {
        return switch (val) {
            5 => Algorithm.RSASHA1,
            7 => Algorithm.RSASHA1NSEC3SHA1,
            8 => Algorithm.RSASHA256,
            10 => Algorithm.RSASHA512,
            13 => Algorithm.ECDSAP256SHA256,
            14 => Algorithm.ECDSAP384SHA384,
            15 => Algorithm.ED25519,
            else => Algorithm { Unassigned: val },
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!Algorithm {
        if (num := parseU8Dec(s)) {
            return Algorithm.fromU8(num);
        }
        if (eqAsciiCi(s, "RSASHA1")) { return Algorithm.RSASHA1; }
        if (eqAsciiCi(s, "RSASHA1-NSEC3-SHA1") || eqAsciiCi(s, "RSASHA1NSEC3SHA1")) {
            return Algorithm.RSASHA1NSEC3SHA1;
        }
        if (eqAsciiCi(s, "RSASHA256")) { return Algorithm.RSASHA256; }
        if (eqAsciiCi(s, "RSASHA512")) { return Algorithm.RSASHA512; }
        if (eqAsciiCi(s, "ECDSAP256SHA256")) { return Algorithm.ECDSAP256SHA256; }
        if (eqAsciiCi(s, "ECDSAP384SHA384")) { return Algorithm.ECDSAP384SHA384; }
        if (eqAsciiCi(s, "ED25519")) { return Algorithm.ED25519; }
        return error.UnknownAlgorithmTypeValue;
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .RSASHA1 => 5,
            .RSASHA1NSEC3SHA1 => 7,
            .RSASHA256 => 8,
            .RSASHA512 => 10,
            .ECDSAP256SHA256 => 13,
            .ECDSAP384SHA384 => 14,
            .ED25519 => 15,
            .Unassigned => |v| v,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .RSASHA1 => "RSASHA1",
            .RSASHA1NSEC3SHA1 => "RSASHA1-NSEC3-SHA1",
            .RSASHA256 => "RSASHA256",
            .RSASHA512 => "RSASHA512",
            .ECDSAP256SHA256 => "ECDSAP256SHA256",
            .ECDSAP384SHA384 => "ECDSAP384SHA384",
            .ED25519 => "ED25519",
            .Unassigned => "UNASSIGNED",
        };
    }

    pub fn isSupported(): bool {
        return switch (_) {
            .RSASHA1, .RSASHA1NSEC3SHA1, .RSASHA256, .RSASHA512, .ECDSAP256SHA256, .ECDSAP384SHA384, .ED25519 => true,
            .Unassigned => false,
        };
    }

    pub fn isRsa(): bool {
        return switch (_) {
            .RSASHA1, .RSASHA1NSEC3SHA1, .RSASHA256, .RSASHA512 => true,
            else => false,
        };
    }

    pub fn isEcdsa(): bool {
        return switch (_) {
            .ECDSAP256SHA256, .ECDSAP384SHA384 => true,
            else => false,
        };
    }

    pub fn isEd25519(): bool {
        return _.toU8() == 15;
    }

    pub fn equals(other: Algorithm): bool {
        return _.toU8() == other.toU8();
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emit(_.toU8());
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!Algorithm {
        return Algorithm.fromU8((decoder.pop()?).unverified());
    }
}

// ============================================================================
// DigestType (RFC 4034, RFC 4509, RFC 6605) — DS Digest Algorithms
// ============================================================================

@[Copy, Clone, Debug]
pub enum DigestType {
    SHA1: void,
    SHA256: void,
    SHA384: void,
    SHA512: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): DigestType {
        return switch (val) {
            1 => DigestType.SHA1,
            2 => DigestType.SHA256,
            4 => DigestType.SHA384,
            else => DigestType { Unassigned: val },
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!DigestType {
        if (num := parseU8Dec(s)) {
            return DigestType.fromU8(num);
        }
        if (eqAsciiCi(s, "SHA1") || eqAsciiCi(s, "SHA-1")) { return DigestType.SHA1; }
        if (eqAsciiCi(s, "SHA256") || eqAsciiCi(s, "SHA-256")) { return DigestType.SHA256; }
        if (eqAsciiCi(s, "SHA384") || eqAsciiCi(s, "SHA-384")) { return DigestType.SHA384; }
        if (eqAsciiCi(s, "SHA512") || eqAsciiCi(s, "SHA-512")) { return DigestType.SHA512; }
        return error.UnsupportedAlgorithm;
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .SHA1 => 1,
            .SHA256 => 2,
            .SHA384 => 4,
            .SHA512 => 255,
            .Unassigned => |v| v,
        };
    }

    pub fn digestLen(): usize {
        return switch (_) {
            .SHA1 => 20,
            .SHA256 => 32,
            .SHA384 => 48,
            .SHA512 => 64,
            .Unassigned => 0,
        };
    }

    pub fn isSupported(): bool {
        return switch (_) {
            .SHA1, .SHA256, .SHA384, .SHA512 => true,
            .Unassigned => false,
        };
    }

    /// Compute the digest of `data` into `out_buf` (must be >= `digestLen()` bytes) using `cap:crypto`.
    pub fn hashInto(data: []const u8, out_buf: []u8): ProtoErr![]const u8 {
        switch (_) {
            .SHA1 => {
                if (out_buf.len < 20) { return error.BufferTooSmall; }
                let tmp: [20]u8 = [0; 20];
                sha1Raw(*tmp, data);
                let i: usize = 0;
                while (i < 20) { out_buf[i] = tmp[i]; i += 1; }
                return out_buf[0..20];
            },
            .SHA256 => {
                if (out_buf.len < 32) { return error.BufferTooSmall; }
                let tmp: [32]u8 = [0; 32];
                sha256Raw(*tmp, data);
                let i: usize = 0;
                while (i < 32) { out_buf[i] = tmp[i]; i += 1; }
                return out_buf[0..32];
            },
            .SHA384 => {
                if (out_buf.len < 48) { return error.BufferTooSmall; }
                let tmp: [48]u8 = [0; 48];
                sha384Raw(*tmp, data);
                let i: usize = 0;
                while (i < 48) { out_buf[i] = tmp[i]; i += 1; }
                return out_buf[0..48];
            },
            .SHA512 => {
                if (out_buf.len < 64) { return error.BufferTooSmall; }
                let tmp: [64]u8 = [0; 64];
                sha512Raw(*tmp, data);
                let i: usize = 0;
                while (i < 64) { out_buf[i] = tmp[i]; i += 1; }
                return out_buf[0..64];
            },
            .Unassigned => return error.UnsupportedAlgorithm,
        }
    }

    pub fn equals(other: DigestType): bool {
        return _.toU8() == other.toU8();
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emit(_.toU8());
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!DigestType {
        return DigestType.fromU8((decoder.pop()?).unverified());
    }
}

// ============================================================================
// Nsec3HashAlgorithm (RFC 5155)
// ============================================================================

@[Copy, Clone, Debug]
pub enum Nsec3HashAlgorithm {
    SHA1: void,
    Unassigned: u8,

    pub static fn fromU8(val: u8): Nsec3HashAlgorithm {
        return switch (val) {
            1 => Nsec3HashAlgorithm.SHA1,
            else => Nsec3HashAlgorithm { Unassigned: val },
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .SHA1 => 1,
            .Unassigned => |v| v,
        };
    }

    pub fn hashLen(): usize {
        return switch (_) {
            .SHA1 => 20,
            .Unassigned => 0,
        };
    }

    pub fn equals(other: Nsec3HashAlgorithm): bool {
        return _.toU8() == other.toU8();
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        return encoder.emit(_.toU8());
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!Nsec3HashAlgorithm {
        return Nsec3HashAlgorithm.fromU8((decoder.pop()?).unverified());
    }
}

// ============================================================================
// SupportedAlgorithms (RFC 6975 EDNS DAU Bitset)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SupportedAlgorithms {
    bits: u8 = 0;

    pub static fn empty(): SupportedAlgorithms {
        return SupportedAlgorithms { bits: 0 };
    }

    pub static fn all(): SupportedAlgorithms {
        return SupportedAlgorithms { bits: 0x7F };
    }

    static fn bitFor(alg: Algorithm): u8 {
        return switch (alg) {
            .RSASHA1 => 1 << 0,
            .RSASHA1NSEC3SHA1 => 1 << 1,
            .RSASHA256 => 1 << 2,
            .RSASHA512 => 1 << 3,
            .ECDSAP256SHA256 => 1 << 4,
            .ECDSAP384SHA384 => 1 << 5,
            .ED25519 => 1 << 6,
            .Unassigned => 0,
        };
    }

    pub fn set(*_, alg: Algorithm) {
        _.bits = _.bits | SupportedAlgorithms.bitFor(alg);
    }

    pub fn unset(*_, alg: Algorithm) {
        _.bits = _.bits & (~SupportedAlgorithms.bitFor(alg));
    }

    pub fn has(alg: Algorithm): bool {
        const b = SupportedAlgorithms.bitFor(alg);
        return b != 0 && (_.bits & b) != 0;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn len(): usize {
        let count: usize = 0;
        let v = _.bits;
        while (v != 0) {
            count += (v & 1) as usize;
            v = v >> 1;
        }
        return count;
    }

    pub fn toWireBuf(dst: []u8): ProtoErr![]const u8 {
        const all_algs: [7]Algorithm = [
            Algorithm.RSASHA1,
            Algorithm.RSASHA1NSEC3SHA1,
            Algorithm.RSASHA256,
            Algorithm.RSASHA512,
            Algorithm.ECDSAP256SHA256,
            Algorithm.ECDSAP384SHA384,
            Algorithm.ED25519,
        ];
        let pos: usize = 0;
        let i: usize = 0;
        while (i < 7) {
            if (_.has(all_algs[i])) {
                if (pos >= dst.len) { return error.BufferTooSmall; }
                dst[pos] = all_algs[i].toU8();
                pos += 1;
            }
            i += 1;
        }
        return dst[0..pos];
    }

    pub static fn fromWireBytes(bytes: []const u8): SupportedAlgorithms {
        let sa = SupportedAlgorithms.empty();
        let i: usize = 0;
        while (i < bytes.len) {
            sa.set(Algorithm.fromU8(bytes[i]));
            i += 1;
        }
        return sa;
    }
}

// ============================================================================
// Proof & Provenance (RFC 4035 §4.3 Validation States)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Proof: u8 {
    Secure = 0,
    Insecure = 1,
    Bogus = 2,
    Indeterminate = 3,

    pub fn isSecure(): bool { return _ == Proof.Secure; }
    pub fn isInsecure(): bool { return _ == Proof.Insecure; }
    pub fn isBogus(): bool { return _ == Proof.Bogus; }
    pub fn isIndeterminate(): bool { return _ == Proof.Indeterminate; }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Secure => "Secure",
            .Insecure => "Insecure",
            .Bogus => "Bogus",
            .Indeterminate => "Indeterminate",
        };
    }
}

pub type Provenance = Proof;

// ============================================================================
// Key Usage, Key Flags, and Key Format
// ============================================================================

pub const DNSKEY_FLAG_ZONE: u16 = 0x0100;
pub const DNSKEY_FLAG_REVOKE: u16 = 0x0080;
pub const DNSKEY_FLAG_SEP: u16 = 0x0001;
pub const DNSKEY_PROTOCOL_DNSSEC: u8 = 3;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KeyUsage: u8 {
    Host = 0,
    Zone = 1,
    Entity = 2,
    Reserved = 3,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KeyFormat: u8 {
    Der = 0,
    Pem = 1,
    Pkcs8 = 2,
}

// ============================================================================
// RFC 4034 Appendix B Key Tag Calculation
// ============================================================================

/// Compute RFC 4034 Appendix B 16-bit DNSKEY key tag over raw DNSKEY RDATA wire bytes.
pub fn calculateKeyTagFromRData(rdata_wire: []const u8): u16 {
    let ac: u32 = 0;
    let i: usize = 0;
    while (i < rdata_wire.len) {
        if ((i & 1) == 1) {
            ac += rdata_wire[i] as u32;
        } else {
            ac += (rdata_wire[i] as u32) << 8;
        }
        i += 1;
    }
    ac += (ac >> 16) & 0xFFFF;
    return (ac & 0xFFFF) as u16;
}

/// Compute RFC 4034 Appendix B key tag directly from DNSKEY fields.
pub fn calculateKeyTag(flags: u16, protocol: u8, algorithm: Algorithm, public_key: []const u8): u16 {
    let ac: u32 = 0;
    ac += ((flags >> 8) as u32) << 8;
    ac += (flags & 0xFF) as u32;
    ac += (protocol as u32) << 8;
    ac += algorithm.toU8() as u32;
    let i: usize = 0;
    while (i < public_key.len) {
        // Header is 4 bytes (even), so public_key[0] is at even offset 4.
        if ((i & 1) == 1) {
            ac += public_key[i] as u32;
        } else {
            ac += (public_key[i] as u32) << 8;
        }
        i += 1;
    }
    ac += (ac >> 16) & 0xFFFF;
    return (ac & 0xFFFF) as u16;
}

// ============================================================================
// PublicKeyBuf, RsaPublicKey, EcPublicKey, TrustAnchor, KeyPair
// ============================================================================

/// Owned DNSSEC public key buffer paired with its `Algorithm`.
pub struct PublicKeyBuf {
    algorithm: Algorithm = Algorithm.ED25519;
    key_buf: []u8 = "";
    owned: bool = false;

    pub static fn init(alloc: std.mem.Allocator, algorithm: Algorithm, key_bytes: []const u8): ProtoErr!PublicKeyBuf {
        const copy = dupeBytes(alloc, key_bytes)?;
        return PublicKeyBuf {
            algorithm: algorithm,
            key_buf: copy,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.key_buf.len > 0) {
            alloc.free(_.key_buf);
        }
        _.key_buf = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!PublicKeyBuf {
        return PublicKeyBuf.init(alloc, _.algorithm, _.key_buf);
    }

    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn publicBytes(): []const u8 { return _.key_buf; }

    pub fn keyTag(flags: u16): u16 {
        return calculateKeyTag(flags, DNSKEY_PROTOCOL_DNSSEC, _.algorithm, _.key_buf);
    }

    pub fn equals(other: PublicKeyBuf): bool {
        return _.algorithm.equals(other.algorithm) && bytesEq(_.key_buf, other.key_buf);
    }
}

/// Parsed view of an RFC 3110 RSA DNSKEY public key (`exponent` + `modulus`).
@[Copy, Clone, Debug]
pub struct RsaPublicKey {
    exponent: []const u8 = "";
    modulus: []const u8 = "";

    /// Parse RFC 3110 RSA wire format (`[1B len | 0x00 + 2B len][exponent][modulus]`).
    pub static fn fromWire(wire: []const u8): ProtoErr!RsaPublicKey {
        if (wire.len < 3) {
            return error.InvalidKey;
        }
        let exp_len: usize = 0;
        let exp_start: usize = 0;
        if (wire[0] == 0) {
            if (wire.len < 4) {
                return error.InvalidKey;
            }
            exp_len = ((wire[1] as usize) << 8) | (wire[2] as usize);
            exp_start = 3;
        } else {
            exp_len = wire[0] as usize;
            exp_start = 1;
        }
        if (exp_len == 0 || exp_start + exp_len >= wire.len) {
            return error.InvalidKey;
        }
        const mod_start = exp_start + exp_len;
        return RsaPublicKey {
            exponent: wire[exp_start..mod_start],
            modulus: wire[mod_start..wire.len],
        };
    }

    pub fn getExponent(): []const u8 { return _.exponent; }
    pub fn getModulus(): []const u8 { return _.modulus; }

    pub fn modulusBits(): usize {
        if (_.modulus.len == 0) { return 0; }
        let idx: usize = 0;
        while (idx < _.modulus.len && _.modulus[idx] == 0) {
            idx += 1;
        }
        if (idx == _.modulus.len) { return 0; }
        let lead = _.modulus[idx];
        let lead_bits: usize = 0;
        while (lead > 0) {
            lead_bits += 1;
            lead = lead >> 1;
        }
        return (_.modulus.len - idx - 1) * 8 + lead_bits;
    }

    pub fn emitWire(encoder: *BinEncoder): ProtoErr!void {
        if (_.exponent.len == 0 || _.modulus.len == 0) {
            return error.InvalidKey;
        }
        if (_.exponent.len <= 255) {
            encoder.emit(_.exponent.len as u8)?;
        } else if (_.exponent.len <= 65535) {
            encoder.emit(0)?;
            encoder.emitU16(_.exponent.len as u16)?;
        } else {
            return error.InvalidKey;
        }
        encoder.emitVec(_.exponent)?;
        return encoder.emitVec(_.modulus);
    }
}

/// Parsed view of an RFC 6605 ECDSA DNSKEY public key (P-256 64B or P-384 96B raw X||Y).
@[Copy, Clone, Debug]
pub struct EcPublicKey {
    algorithm: Algorithm = Algorithm.ECDSAP256SHA256;
    x: []const u8 = "";
    y: []const u8 = "";

    pub static fn fromWire(algorithm: Algorithm, wire: []const u8): ProtoErr!EcPublicKey {
        const coord_len: usize = switch (algorithm) {
            .ECDSAP256SHA256 => 32,
            .ECDSAP384SHA384 => 48,
            else => return error.UnsupportedAlgorithm,
        };
        if (wire.len != coord_len * 2) {
            return error.InvalidKey;
        }
        return EcPublicKey {
            algorithm: algorithm,
            x: wire[0..coord_len],
            y: wire[coord_len..(coord_len * 2)],
        };
    }

    pub fn getAlgorithm(): Algorithm { return _.algorithm; }
    pub fn getX(): []const u8 { return _.x; }
    pub fn getY(): []const u8 { return _.y; }

    /// Format as SEC1 uncompressed point (`0x04 || X || Y`) into `dst`.
    pub fn toSec1UncompressedInto(dst: []u8): ProtoErr![]const u8 {
        const needed = 1 + _.x.len + _.y.len;
        if (dst.len < needed) {
            return error.BufferTooSmall;
        }
        dst[0] = 0x04;
        let i: usize = 0;
        while (i < _.x.len) {
            dst[1 + i] = _.x[i];
            i += 1;
        }
        i = 0;
        while (i < _.y.len) {
            dst[1 + _.x.len + i] = _.y[i];
            i += 1;
        }
        return dst[0..needed];
    }
}

/// Collection of trusted DNSSEC public keys (Trust Anchor store).
pub struct TrustAnchor {
    pkeys: std.ArrayListUnmanaged(PublicKeyBuf) = std.ArrayListUnmanaged(PublicKeyBuf).empty;

    pub static fn empty(): TrustAnchor {
        return TrustAnchor {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.pkeys.items.len) {
            _.pkeys.items[i].deinit(alloc);
            i += 1;
        }
        _.pkeys.deinit(alloc);
    }

    pub fn insertTrustAnchor(*_, alloc: std.mem.Allocator, pkey: PublicKeyBuf): ProtoErr!void {
        if (_.containsBytes(pkey.publicBytes())) {
            return;
        }
        let copy = pkey.clone(alloc)?;
        _.pkeys.append(alloc, copy) catch {
            copy.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    pub fn insertRaw(*_, alloc: std.mem.Allocator, algorithm: Algorithm, key_bytes: []const u8): ProtoErr!void {
        if (_.containsBytes(key_bytes)) {
            return;
        }
        let pk = PublicKeyBuf.init(alloc, algorithm, key_bytes)?;
        _.pkeys.append(alloc, pk) catch {
            pk.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    pub fn containsBytes(key_bytes: []const u8): bool {
        let i: usize = 0;
        while (i < _.pkeys.items.len) {
            if (bytesEq(_.pkeys.items[i].publicBytes(), key_bytes)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize { return _.pkeys.items.len; }
    pub fn isEmpty(): bool { return _.pkeys.items.len == 0; }

    pub fn get(idx: usize): PublicKeyBuf? {
        if (idx >= _.pkeys.items.len) { return null; }
        return _.pkeys.items[idx];
    }
}

/// DNSSEC signing key pair supporting Ed25519 and ECDSA P-256 via `cap:crypto` (plus raw key material).
pub struct KeyPair {
    algorithm: Algorithm = Algorithm.ED25519;
    ed25519: Ed25519KeyPair? = null;
    ecdsa_p256: EcdsaP256KeyPair? = null;
    raw_public: []u8 = "";
    raw_private: []u8 = "";
    owned: bool = false;

    pub static fn generateEd25519(): KeyPair {
        const kp = Ed25519KeyPair.generate();
        return KeyPair {
            algorithm: Algorithm.ED25519,
            ed25519: kp,
        };
    }

    pub static fn fromEd25519Seed(seed: [32]u8): ProtoErr!KeyPair {
        const kp = Ed25519KeyPair.fromSeed(seed[0..32]) ?? return error.InvalidKey;
        return KeyPair {
            algorithm: Algorithm.ED25519,
            ed25519: kp,
        };
    }

    pub static fn generateEcdsaP256(): KeyPair {
        const kp = EcdsaP256KeyPair.generate();
        return KeyPair {
            algorithm: Algorithm.ECDSAP256SHA256,
            ecdsa_p256: kp,
        };
    }

    pub static fn fromRaw(alloc: std.mem.Allocator, algorithm: Algorithm, pub_bytes: []const u8, priv_bytes: []const u8): ProtoErr!KeyPair {
        const pk = dupeBytes(alloc, pub_bytes)?;
        const sk = dupeBytes(alloc, priv_bytes) catch {
            alloc.free(pk);
            return error.OutOfMemory;
        };
        return KeyPair {
            algorithm: algorithm,
            raw_public: pk,
            raw_private: sk,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.raw_public.len > 0) { alloc.free(_.raw_public); }
            if (_.raw_private.len > 0) { alloc.free(_.raw_private); }
        }
        _.raw_public = "";
        _.raw_private = "";
        _.owned = false;
    }

    pub fn getAlgorithm(): Algorithm { return _.algorithm; }

    /// Extract the DNSKEY wire-format public key bytes into `dst`.
    pub fn toPublicKeyWireInto(dst: []u8): ProtoErr![]const u8 {
        if (ed := _.ed25519) {
            if (dst.len < 32) { return error.BufferTooSmall; }
            let i: usize = 0;
            while (i < 32) {
                dst[i] = ed.public_key[i];
                i += 1;
            }
            return dst[0..32];
        }
        if (ec := _.ecdsa_p256) {
            // SEC1 uncompressed is 65 bytes (0x04 || X(32) || Y(32)); DNSKEY wire format strips 0x04 -> 64 bytes.
            if (dst.len < 64) { return error.BufferTooSmall; }
            let i: usize = 0;
            while (i < 64) {
                dst[i] = ec.uncompressed_public_key[i + 1];
                i += 1;
            }
            return dst[0..64];
        }
        if (_.raw_public.len > 0) {
            if (dst.len < _.raw_public.len) { return error.BufferTooSmall; }
            let i: usize = 0;
            while (i < _.raw_public.len) {
                dst[i] = _.raw_public[i];
                i += 1;
            }
            return dst[0.._.raw_public.len];
        }
        return error.InvalidKey;
    }

    /// Sign `tbs` (To-Be-Signed wire bytes) and return the DNSSEC wire-format signature slice.
    pub fn signAlloc(alloc: std.mem.Allocator, tbs: []const u8): ProtoErr![]u8 {
        if (ed := _.ed25519) {
            const sig = ed.sign(tbs);
            return dupeBytes(alloc, sig[0..64]);
        }
        if (ec := _.ecdsa_p256) {
            const sig = ec.sign(tbs);
            return dupeBytes(alloc, sig[0..64]);
        }
        return error.UnsupportedAlgorithm;
    }
}

// ============================================================================
// ASN.1 DER Reader / Writer for DNSSEC Key Formats (PKCS#1, PKCS#8, SPKI)
// ============================================================================

pub const ASN1_TAG_INTEGER: u8 = 0x02;
pub const ASN1_TAG_BIT_STRING: u8 = 0x03;
pub const ASN1_TAG_OCTET_STRING: u8 = 0x04;
pub const ASN1_TAG_NULL: u8 = 0x05;
pub const ASN1_TAG_OID: u8 = 0x06;
pub const ASN1_TAG_SEQUENCE: u8 = 0x30;

// Standard Algorithm OIDs in DER value bytes (without tag/len)
/// 1.2.840.113549.1.1.1 (rsaEncryption)
pub const OID_RSA_ENCRYPTION: [9]u8 = [0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01];
/// 1.2.840.10045.2.1 (id-ecPublicKey)
pub const OID_EC_PUBLIC_KEY: [7]u8 = [0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01];
/// 1.2.840.10045.3.1.7 (prime256v1 / secp256r1)
pub const OID_PRIME256V1: [8]u8 = [0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07];
/// 1.3.132.0.34 (secp384r1)
pub const OID_SECP384R1: [5]u8 = [0x2B, 0x81, 0x04, 0x00, 0x22];
/// 1.3.101.112 (id-Ed25519)
pub const OID_ED25519: [3]u8 = [0x2B, 0x65, 0x70];

/// Zero-copy ASN.1 DER reader for parsing SPKI / PKCS#1 / PKCS#8 key structures.
@[Copy, Clone, Debug]
pub struct DerReader {
    data: []const u8 = "";
    pos: usize = 0;

    pub static fn init(data: []const u8): DerReader {
        return DerReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) { return 0; }
        return _.data.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readByte(*_): ProtoErr!u8 {
        if (_.pos >= _.data.len) { return error.InvalidKey; }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readLength(*_): ProtoErr!usize {
        const first = _.readByte()?;
        if ((first & 0x80) == 0) {
            return first as usize;
        }
        const num_bytes = (first & 0x7F) as usize;
        if (num_bytes == 0 || num_bytes > 4) {
            return error.InvalidKey;
        }
        let len: usize = 0;
        let i: usize = 0;
        while (i < num_bytes) {
            const b = _.readByte()?;
            len = (len << 8) | (b as usize);
            i += 1;
        }
        if (len > _.remaining()) {
            return error.InvalidKey;
        }
        return len;
    }

    pub fn readTlv(*_, expected_tag: u8): ProtoErr![]const u8 {
        const tag = _.readByte()?;
        if (tag != expected_tag) {
            return error.InvalidKey;
        }
        const len = _.readLength()?;
        if (len > _.remaining()) {
            return error.InvalidKey;
        }
        const val = _.data[_.pos..(_.pos + len)];
        _.pos += len;
        return val;
    }

    pub fn readSequence(*_): ProtoErr!DerReader {
        const content = _.readTlv(ASN1_TAG_SEQUENCE)?;
        return DerReader.init(content);
    }

    pub fn readOid(*_): ProtoErr![]const u8 {
        return _.readTlv(ASN1_TAG_OID);
    }

    pub fn readIntegerBytes(*_): ProtoErr![]const u8 {
        let raw = _.readTlv(ASN1_TAG_INTEGER)?;
        // Strip leading sign-padding 0x00 byte for positive unsigned big-endian integers
        while (raw.len > 1 && raw[0] == 0x00) {
            raw = raw[1..raw.len];
        }
        return raw;
    }

    pub fn readBitString(*_): ProtoErr![]const u8 {
        const raw = _.readTlv(ASN1_TAG_BIT_STRING)?;
        if (raw.len == 0 || raw[0] != 0) {
            return error.InvalidKey;
        }
        return raw[1..raw.len];
    }

    pub fn readOctetString(*_): ProtoErr![]const u8 {
        return _.readTlv(ASN1_TAG_OCTET_STRING);
    }

    pub fn readNull(*_): ProtoErr!void {
        const raw = _.readTlv(ASN1_TAG_NULL)?;
        if (raw.len != 0) { return error.InvalidKey; }
    }
}

/// Write an ASN.1 DER length field into `buf`.
pub fn derWriteLength(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), len: usize): ProtoErr!void {
    if (len < 128) {
        buf.append(alloc, len as u8) catch return error.OutOfMemory;
        return;
    }
    if (len <= 0xFF) {
        buf.append(alloc, 0x81) catch return error.OutOfMemory;
        buf.append(alloc, len as u8) catch return error.OutOfMemory;
        return;
    }
    if (len <= 0xFFFF) {
        buf.append(alloc, 0x82) catch return error.OutOfMemory;
        buf.append(alloc, ((len >> 8) & 0xFF) as u8) catch return error.OutOfMemory;
        buf.append(alloc, (len & 0xFF) as u8) catch return error.OutOfMemory;
        return;
    }
    buf.append(alloc, 0x83) catch return error.OutOfMemory;
    buf.append(alloc, ((len >> 16) & 0xFF) as u8) catch return error.OutOfMemory;
    buf.append(alloc, ((len >> 8) & 0xFF) as u8) catch return error.OutOfMemory;
    buf.append(alloc, (len & 0xFF) as u8) catch return error.OutOfMemory;
}

/// Write a complete ASN.1 DER TLV into `buf`.
pub fn derWriteTlv(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), tag: u8, payload: []const u8): ProtoErr!void {
    buf.append(alloc, tag) catch return error.OutOfMemory;
    derWriteLength(alloc, buf, payload.len)?;
    buf.appendSlice(alloc, payload) catch return error.OutOfMemory;
}

/// Write an unsigned big-endian integer as an ASN.1 DER INTEGER (adding leading 0x00 if MSB is set).
pub fn derWriteUnsignedInt(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), val: []const u8): ProtoErr!void {
    let trimmed = val;
    while (trimmed.len > 1 && trimmed[0] == 0) {
        trimmed = trimmed[1..trimmed.len];
    }
    const need_pad = trimmed.len > 0 && (trimmed[0] & 0x80) != 0;
    const total_len = trimmed.len + (if (need_pad) (1 as usize) else (0 as usize));
    buf.append(alloc, ASN1_TAG_INTEGER) catch return error.OutOfMemory;
    derWriteLength(alloc, buf, total_len)?;
    if (need_pad) {
        buf.append(alloc, 0x00) catch return error.OutOfMemory;
    }
    buf.appendSlice(alloc, trimmed) catch return error.OutOfMemory;
}

/// Write a BIT STRING with 0 unused bits into `buf`.
pub fn derWriteBitString(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), bits: []const u8): ProtoErr!void {
    buf.append(alloc, ASN1_TAG_BIT_STRING) catch return error.OutOfMemory;
    derWriteLength(alloc, buf, bits.len + 1)?;
    buf.append(alloc, 0x00) catch return error.OutOfMemory;
    buf.appendSlice(alloc, bits) catch return error.OutOfMemory;
}

/// Encode a DNSKEY wire public key into SubjectPublicKeyInfo (SPKI) DER bytes.
pub fn publicKeyToSpkiDerAlloc(alloc: std.mem.Allocator, algorithm: Algorithm, dnskey_wire: []const u8): ProtoErr![]u8 {
    let alg_seq = std.ArrayListUnmanaged(u8).empty;
    defer alg_seq.deinit(alloc);
    let bit_payload = std.ArrayListUnmanaged(u8).empty;
    defer bit_payload.deinit(alloc);

    switch (algorithm) {
        .ED25519 => {
            if (dnskey_wire.len != 32) { return error.InvalidKey; }
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_ED25519[0..3])?;
            bit_payload.appendSlice(alloc, dnskey_wire) catch return error.OutOfMemory;
        },
        .ECDSAP256SHA256 => {
            const ec = EcPublicKey.fromWire(algorithm, dnskey_wire)?;
            let sec1: [65]u8 = [0; 65];
            const sec1_s = ec.toSec1UncompressedInto(sec1[0..65])?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_EC_PUBLIC_KEY[0..7])?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_PRIME256V1[0..8])?;
            bit_payload.appendSlice(alloc, sec1_s) catch return error.OutOfMemory;
        },
        .ECDSAP384SHA384 => {
            const ec = EcPublicKey.fromWire(algorithm, dnskey_wire)?;
            let sec1: [97]u8 = [0; 97];
            const sec1_s = ec.toSec1UncompressedInto(sec1[0..97])?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_EC_PUBLIC_KEY[0..7])?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_SECP384R1[0..5])?;
            bit_payload.appendSlice(alloc, sec1_s) catch return error.OutOfMemory;
        },
        .RSASHA1, .RSASHA1NSEC3SHA1, .RSASHA256, .RSASHA512 => {
            const rsa = RsaPublicKey.fromWire(dnskey_wire)?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_OID, OID_RSA_ENCRYPTION[0..9])?;
            derWriteTlv(alloc, *alg_seq, ASN1_TAG_NULL, "")?;
            let rsa_seq = std.ArrayListUnmanaged(u8).empty;
            defer rsa_seq.deinit(alloc);
            derWriteUnsignedInt(alloc, *rsa_seq, rsa.getModulus())?;
            derWriteUnsignedInt(alloc, *rsa_seq, rsa.getExponent())?;
            derWriteTlv(alloc, *bit_payload, ASN1_TAG_SEQUENCE, rsa_seq.items)?;
        },
        else => return error.UnsupportedAlgorithm,
    }

    let body = std.ArrayListUnmanaged(u8).empty;
    defer body.deinit(alloc);
    derWriteTlv(alloc, *body, ASN1_TAG_SEQUENCE, alg_seq.items)?;
    derWriteBitString(alloc, *body, bit_payload.items)?;

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    derWriteTlv(alloc, *out, ASN1_TAG_SEQUENCE, body.items)?;
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

/// Decode a SubjectPublicKeyInfo (SPKI) DER public key into a DNSKEY wire `PublicKeyBuf`.
pub fn publicKeyFromSpkiDer(alloc: std.mem.Allocator, spki_der: []const u8, rsa_alg_hint: Algorithm): ProtoErr!PublicKeyBuf {
    let top = DerReader.init(spki_der);
    let seq = top.readSequence()?;
    let alg_seq = seq.readSequence()?;
    const alg_oid = alg_seq.readOid()?;
    const bits = seq.readBitString()?;

    if (bytesEq(alg_oid, OID_ED25519[0..3])) {
        if (bits.len != 32) { return error.InvalidKey; }
        return PublicKeyBuf.init(alloc, Algorithm.ED25519, bits);
    }
    if (bytesEq(alg_oid, OID_EC_PUBLIC_KEY[0..7])) {
        const curve_oid = alg_seq.readOid()?;
        if (bytesEq(curve_oid, OID_PRIME256V1[0..8])) {
            if (bits.len != 65 || bits[0] != 0x04) { return error.InvalidKey; }
            return PublicKeyBuf.init(alloc, Algorithm.ECDSAP256SHA256, bits[1..65]);
        }
        if (bytesEq(curve_oid, OID_SECP384R1[0..5])) {
            if (bits.len != 97 || bits[0] != 0x04) { return error.InvalidKey; }
            return PublicKeyBuf.init(alloc, Algorithm.ECDSAP384SHA384, bits[1..97]);
        }
        return error.UnsupportedAlgorithm;
    }
    if (bytesEq(alg_oid, OID_RSA_ENCRYPTION[0..9])) {
        let rsa_reader = DerReader.init(bits);
        let rsa_seq = rsa_reader.readSequence()?;
        const modulus = rsa_seq.readIntegerBytes()?;
        const exponent = rsa_seq.readIntegerBytes()?;
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        const rsa = RsaPublicKey { exponent: exponent, modulus: modulus };
        rsa.emitWire(*enc)?;
        return PublicKeyBuf.init(alloc, rsa_alg_hint, enc.asSlice());
    }
    return error.UnsupportedAlgorithm;
}

// ============================================================================
// PEM Armor Encode / Decode (RFC 7468 via cap:base64)
// ============================================================================

/// Encode DER bytes into RFC 7468 PEM format with 64-character line wrapping.
pub fn encodePemAlloc(alloc: std.mem.Allocator, label: []const u8, der_bytes: []const u8): ProtoErr![]u8 {
    const max_b64 = ((der_bytes.len + 2) / 3) * 4 + 4;
    let b64_buf = alloc.alloc(u8, max_b64) catch return error.OutOfMemory;
    defer alloc.free(b64_buf);
    const b64 = encodeToSlice(b64_buf, der_bytes, Base64Variant.Standard) catch return error.BufferTooSmall;

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "-----BEGIN ") catch return error.OutOfMemory;
    out.appendSlice(alloc, label) catch return error.OutOfMemory;
    out.appendSlice(alloc, "-----\n") catch return error.OutOfMemory;

    let off: usize = 0;
    while (off < b64.len) {
        const rem = b64.len - off;
        const chunk = if (rem > 64) (64 as usize) else rem;
        out.appendSlice(alloc, b64[off..(off + chunk)]) catch return error.OutOfMemory;
        out.append(alloc, '\n') catch return error.OutOfMemory;
        off += chunk;
    }

    out.appendSlice(alloc, "-----END ") catch return error.OutOfMemory;
    out.appendSlice(alloc, label) catch return error.OutOfMemory;
    out.appendSlice(alloc, "-----\n") catch return error.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

/// Decode an RFC 7468 PEM block into raw DER bytes via `cap:base64`.
pub fn decodePemAlloc(alloc: std.mem.Allocator, pem_text: []const u8): ProtoErr![]u8 {
    let b64_clean = std.ArrayListUnmanaged(u8).empty;
    defer b64_clean.deinit(alloc);

    let in_body = false;
    let i: usize = 0;
    while (i < pem_text.len) {
        const line_start = i;
        while (i < pem_text.len && pem_text[i] != '\n') {
            i += 1;
        }
        let line = pem_text[line_start..i];
        if (i < pem_text.len && pem_text[i] == '\n') { i += 1; }
        if (line.len > 0 && line[line.len - 1] == '\r') {
            line = line[0..(line.len - 1)];
        }
        if (line.len >= 11 && bytesEq(line[0..11], "-----BEGIN ")) {
            in_body = true;
            continue;
        }
        if (line.len >= 9 && bytesEq(line[0..9], "-----END ")) {
            in_body = false;
            break;
        }
        if (in_body) {
            let j: usize = 0;
            while (j < line.len) {
                const ch = line[j];
                if (ch != ' ' && ch != '\t') {
                    b64_clean.append(alloc, ch) catch return error.OutOfMemory;
                }
                j += 1;
            }
        }
    }
    if (b64_clean.items.len == 0) {
        return error.InvalidKey;
    }
    return decodeAlloc(alloc, b64_clean.items, Base64Variant.Standard) catch return error.InvalidBase64;
}

// ============================================================================
// IANA Root Zone KSK Trust Anchors (RFC 7958: KSK-2017 #20326 & KSK-2024 #38696)
// ============================================================================

/// IANA Root Zone KSK-2017 Key Tag (active since 2017).
pub const ROOT_KSK_2017_KEY_TAG: u16 = 20326;
/// IANA Root Zone KSK-2017 SHA-256 DS Digest (`E06D44B80B8F1D39A95C0B0D7C65D08458E880409BBC683457104237C7F8EC8D`).
pub const ROOT_KSK_2017_DS_SHA256: [32]u8 = [
    0xE0, 0x6D, 0x44, 0xB8, 0x0B, 0x8F, 0x1D, 0x39,
    0xA9, 0x5C, 0x0B, 0x0D, 0x7C, 0x65, 0xD0, 0x84,
    0x58, 0xE8, 0x80, 0x40, 0x9B, 0xBC, 0x68, 0x34,
    0x57, 0x10, 0x42, 0x37, 0xC7, 0xF8, 0xEC, 0x8D,
];

/// IANA Root Zone KSK-2024 Key Tag (published 2024).
pub const ROOT_KSK_2024_KEY_TAG: u16 = 38696;
/// IANA Root Zone KSK-2024 SHA-256 DS Digest (`683D2D0ACB8C9B712A1948B27F741219298D0A450D612C483AF444A4C0FB2B16`).
pub const ROOT_KSK_2024_DS_SHA256: [32]u8 = [
    0x68, 0x3D, 0x2D, 0x0A, 0xCB, 0x8C, 0x9B, 0x71,
    0x2A, 0x19, 0x48, 0xB2, 0x7F, 0x74, 0x12, 0x19,
    0x29, 0x8D, 0x0A, 0x45, 0x0D, 0x61, 0x2C, 0x48,
    0x3A, 0xF4, 0x44, 0xA4, 0xC0, 0xFB, 0x2B, 0x16,
];

/// Descriptor for a DS-based DNSSEC Trust Anchor (RFC 7958).
@[Copy, Clone, Debug]
pub struct DsTrustAnchor {
    key_tag: u16 = 0;
    algorithm: Algorithm = Algorithm.RSASHA256;
    digest_type: DigestType = DigestType.SHA256;
    digest: [48]u8 = [0; 48];
    digest_len: u8 = 0;

    pub static fn rootKsk2017(): DsTrustAnchor {
        let ta = DsTrustAnchor {
            key_tag: ROOT_KSK_2017_KEY_TAG,
            algorithm: Algorithm.RSASHA256,
            digest_type: DigestType.SHA256,
            digest_len: 32,
        };
        let i: usize = 0;
        while (i < 32) { ta.digest[i] = ROOT_KSK_2017_DS_SHA256[i]; i += 1; }
        return ta;
    }

    pub static fn rootKsk2024(): DsTrustAnchor {
        let ta = DsTrustAnchor {
            key_tag: ROOT_KSK_2024_KEY_TAG,
            algorithm: Algorithm.RSASHA256,
            digest_type: DigestType.SHA256,
            digest_len: 32,
        };
        let i: usize = 0;
        while (i < 32) { ta.digest[i] = ROOT_KSK_2024_DS_SHA256[i]; i += 1; }
        return ta;
    }

    pub fn digestSlice(): []const u8 {
        return _.digest[0..(_.digest_len as usize)];
    }
}

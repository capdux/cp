// ECDSA (NIST P-256, NIST P-384, secp256k1) Signers, VerifyingKeys, and KeyRings.
// Reuses EcdsaP256KeyPair from cap:crypto and EcdsaSignature DER/Low-S codec from packages/ecdsa.
// Mirrors crates.io/signatory src/ecdsa/{mod,keyring,nistp256,nistp384,secp256k1}.rs.

const std = @import("std");
import { EcdsaP256KeyPair } from "cap:crypto";
import { EcdsaSignature, ECDSA_OK } from "../../ecdsa/src/index.cp";
import { KeyHandle } from "./key.cp";

// --- NIST P-256 ---

pub struct NistP256Signature {
    pub bytes: [64]u8;

    pub static fn fromBytes(slice: []const u8): !NistP256Signature {
        if (slice.len != 64) {
            return error.SignatureError;
        }
        let s = NistP256Signature{ .bytes = undefined };
        @memcpy(&s.bytes, slice[0..64]);
        return s;
    }

    /// Encodes this 64-byte raw signature to ASN.1 DER via `packages/ecdsa`.
    pub fn toDer(out: []u8): ![]const u8 {
        const res = EcdsaSignature.fromBytesP256(&_.bytes);
        if (!res.ok or res.err != ECDSA_OK) {
            return error.SignatureError;
        }
        const n = res.sig.toDer(out);
        if (n < 0) {
            return error.SignatureError;
        }
        return out[0..@as(usize, @intCast(n))];
    }

    /// Decodes an ASN.1 DER signature into a 64-byte raw P-256 signature via `packages/ecdsa`.
    pub static fn fromDer(der: []const u8): !NistP256Signature {
        const res = EcdsaSignature.fromDer(der, 32);
        if (!res.ok or res.err != ECDSA_OK) {
            return error.SignatureError;
        }
        let s = NistP256Signature{ .bytes = undefined };
        const n = res.sig.toBytes(&s.bytes);
        if (n != 64) {
            return error.SignatureError;
        }
        return s;
    }
}

pub struct NistP256VerifyingKey {
    pub sec1Compressed: [33]u8;

    pub static fn fromSec1(slice: []const u8): !NistP256VerifyingKey {
        if (slice.len != 33) {
            return error.InvalidKeyLength;
        }
        let vk = NistP256VerifyingKey{ .sec1Compressed = undefined };
        @memcpy(&vk.sec1Compressed, slice[0..33]);
        return vk;
    }

    pub fn verify(msg: []const u8, sig: NistP256Signature): bool {
        const ok = EcdsaP256KeyPair.verify(sig.bytes[0..], msg, _.sec1Compressed[0..]);
        return ok;
    }

    pub fn handle(): KeyHandle {
        return KeyHandle.fromNistP256(_.sec1Compressed);
    }

    pub fn eql(other: NistP256VerifyingKey): bool {
        const eq = std.mem.eql(u8, _.sec1Compressed[0..], other.sec1Compressed[0..]);
        return eq;
    }
}

pub struct NistP256SigningKey {
    pub keypair: EcdsaP256KeyPair;

    pub static fn generate(): NistP256SigningKey {
        return NistP256SigningKey{ .keypair = EcdsaP256KeyPair.generate() };
    }

    pub static fn fromSeed(seed: []const u8): !NistP256SigningKey {
        const kp = EcdsaP256KeyPair.fromSeed(seed) orelse return error.InvalidKeyLength;
        return NistP256SigningKey{ .keypair = kp };
    }

    pub static fn fromSecret(sk: []const u8): !NistP256SigningKey {
        const kp = EcdsaP256KeyPair.fromSecret(sk) orelse return error.InvalidKeyLength;
        return NistP256SigningKey{ .keypair = kp };
    }

    pub fn verifyingKey(): NistP256VerifyingKey {
        return NistP256VerifyingKey{ .sec1Compressed = _.keypair.public_key };
    }

    pub fn sign(msg: []const u8): NistP256Signature {
        return NistP256Signature{ .bytes = _.keypair.sign(msg) };
    }

    pub fn zeroize(*_) {
        @memset(&_.keypair.secret_key, 0);
    }
}

pub struct NistP256KeyRing {
    allocator: std.mem.Allocator;
    keys: std.ArrayListUnmanaged(NistP256SigningKey);

    pub static fn init(allocator: std.mem.Allocator): NistP256KeyRing {
        return NistP256KeyRing{
            .allocator = allocator,
            .keys = std.ArrayListUnmanaged(NistP256SigningKey).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            _.keys.items[i].zeroize();
        }
        _.keys.deinit(_.allocator);
    }

    pub fn addKey(*_, key: NistP256SigningKey): !KeyHandle {
        const vk = key.verifyingKey();
        if (_.get(vk) != null) {
            return error.DuplicateKey;
        }
        try _.keys.append(_.allocator, key);
        return vk.handle();
    }

    pub fn get(vk: NistP256VerifyingKey): NistP256SigningKey? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].verifyingKey().eql(vk)) {
                return _.keys.items[i];
            }
        }
        return null;
    }

    pub fn sign(vk: NistP256VerifyingKey, msg: []const u8): !NistP256Signature {
        if (key := _.get(vk)) {
            return key.sign(msg);
        }
        return error.KeyNotFound;
    }

    pub fn count(): usize {
        return _.keys.items.len;
    }
}

// --- NIST P-384 ---

const EcdsaP384 = std.crypto.sign.ecdsa.EcdsaP384Sha384;

pub struct NistP384Signature {
    pub bytes: [96]u8;

    pub static fn fromBytes(slice: []const u8): !NistP384Signature {
        if (slice.len != 96) {
            return error.SignatureError;
        }
        let s = NistP384Signature{ .bytes = undefined };
        @memcpy(&s.bytes, slice[0..96]);
        return s;
    }
}

pub struct NistP384VerifyingKey {
    pub sec1Compressed: [49]u8;

    pub static fn fromSec1(slice: []const u8): !NistP384VerifyingKey {
        if (slice.len != 49) {
            return error.InvalidKeyLength;
        }
        let vk = NistP384VerifyingKey{ .sec1Compressed = undefined };
        @memcpy(&vk.sec1Compressed, slice[0..49]);
        return vk;
    }

    pub fn verify(msg: []const u8, sig: NistP384Signature): bool {
        const pk = EcdsaP384.PublicKey.fromSec1(_.sec1Compressed[0..]) catch return false;
        const s = EcdsaP384.Signature.fromBytes(sig.bytes);
        s.verify(msg, pk) catch return false;
        return true;
    }

    pub fn handle(): KeyHandle {
        return KeyHandle.fromNistP384(_.sec1Compressed);
    }

    pub fn eql(other: NistP384VerifyingKey): bool {
        const eq = std.mem.eql(u8, _.sec1Compressed[0..], other.sec1Compressed[0..]);
        return eq;
    }
}

pub struct NistP384SigningKey {
    pub secretKey: [48]u8;
    pub publicKey: [49]u8;

    pub static fn fromSeed(seed: []const u8): !NistP384SigningKey {
        if (seed.len != 48) {
            return error.InvalidKeyLength;
        }
        let s: [48]u8 = undefined;
        @memcpy(&s, seed[0..48]);
        const kp = EcdsaP384.KeyPair.generateDeterministic(s) catch return error.Pkcs8Error;
        return NistP384SigningKey{
            .secretKey = kp.secret_key.toBytes(),
            .publicKey = kp.public_key.toCompressedSec1(),
        };
    }

    pub fn verifyingKey(): NistP384VerifyingKey {
        return NistP384VerifyingKey{ .sec1Compressed = _.publicKey };
    }

    pub fn sign(msg: []const u8): !NistP384Signature {
        const sk = EcdsaP384.SecretKey.fromBytes(_.secretKey) catch return error.SignatureError;
        const kp = EcdsaP384.KeyPair.fromSecretKey(sk) catch return error.SignatureError;
        const sig = kp.sign(msg, null) catch return error.SignatureError;
        return NistP384Signature{ .bytes = sig.toBytes() };
    }

    pub fn zeroize(*_) {
        @memset(&_.secretKey, 0);
    }
}

pub struct NistP384KeyRing {
    allocator: std.mem.Allocator;
    keys: std.ArrayListUnmanaged(NistP384SigningKey);

    pub static fn init(allocator: std.mem.Allocator): NistP384KeyRing {
        return NistP384KeyRing{
            .allocator = allocator,
            .keys = std.ArrayListUnmanaged(NistP384SigningKey).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            _.keys.items[i].zeroize();
        }
        _.keys.deinit(_.allocator);
    }

    pub fn addKey(*_, key: NistP384SigningKey): !KeyHandle {
        const vk = key.verifyingKey();
        if (_.get(vk) != null) {
            return error.DuplicateKey;
        }
        try _.keys.append(_.allocator, key);
        return vk.handle();
    }

    pub fn get(vk: NistP384VerifyingKey): NistP384SigningKey? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].verifyingKey().eql(vk)) {
                return _.keys.items[i];
            }
        }
        return null;
    }

    pub fn sign(vk: NistP384VerifyingKey, msg: []const u8): !NistP384Signature {
        if (key := _.get(vk)) {
            return key.sign(msg);
        }
        return error.KeyNotFound;
    }

    pub fn count(): usize {
        return _.keys.items.len;
    }
}

// --- secp256k1 ---

const EcdsaSecp256k1 = std.crypto.sign.ecdsa.EcdsaSecp256k1Sha256;

pub struct Secp256k1Signature {
    pub bytes: [64]u8;

    pub static fn fromBytes(slice: []const u8): !Secp256k1Signature {
        if (slice.len != 64) {
            return error.SignatureError;
        }
        let s = Secp256k1Signature{ .bytes = undefined };
        @memcpy(&s.bytes, slice[0..64]);
        return s;
    }
}

pub struct Secp256k1VerifyingKey {
    pub sec1Compressed: [33]u8;

    pub static fn fromSec1(slice: []const u8): !Secp256k1VerifyingKey {
        if (slice.len != 33) {
            return error.InvalidKeyLength;
        }
        let vk = Secp256k1VerifyingKey{ .sec1Compressed = undefined };
        @memcpy(&vk.sec1Compressed, slice[0..33]);
        return vk;
    }

    pub fn verify(msg: []const u8, sig: Secp256k1Signature): bool {
        const pk = EcdsaSecp256k1.PublicKey.fromSec1(_.sec1Compressed[0..]) catch return false;
        const s = EcdsaSecp256k1.Signature.fromBytes(sig.bytes);
        s.verify(msg, pk) catch return false;
        return true;
    }

    pub fn handle(): KeyHandle {
        return KeyHandle.fromSecp256k1(_.sec1Compressed);
    }

    pub fn eql(other: Secp256k1VerifyingKey): bool {
        const eq = std.mem.eql(u8, _.sec1Compressed[0..], other.sec1Compressed[0..]);
        return eq;
    }
}

pub struct Secp256k1SigningKey {
    pub secretKey: [32]u8;
    pub publicKey: [33]u8;

    pub static fn fromSeed(seed: []const u8): !Secp256k1SigningKey {
        if (seed.len != 32) {
            return error.InvalidKeyLength;
        }
        let s: [32]u8 = undefined;
        @memcpy(&s, seed[0..32]);
        const kp = EcdsaSecp256k1.KeyPair.generateDeterministic(s) catch return error.Pkcs8Error;
        return Secp256k1SigningKey{
            .secretKey = kp.secret_key.toBytes(),
            .publicKey = kp.public_key.toCompressedSec1(),
        };
    }

    pub fn verifyingKey(): Secp256k1VerifyingKey {
        return Secp256k1VerifyingKey{ .sec1Compressed = _.publicKey };
    }

    pub fn sign(msg: []const u8): !Secp256k1Signature {
        const sk = EcdsaSecp256k1.SecretKey.fromBytes(_.secretKey) catch return error.SignatureError;
        const kp = EcdsaSecp256k1.KeyPair.fromSecretKey(sk) catch return error.SignatureError;
        const sig = kp.sign(msg, null) catch return error.SignatureError;
        return Secp256k1Signature{ .bytes = sig.toBytes() };
    }

    pub fn zeroize(*_) {
        @memset(&_.secretKey, 0);
    }
}

pub struct Secp256k1KeyRing {
    allocator: std.mem.Allocator;
    keys: std.ArrayListUnmanaged(Secp256k1SigningKey);

    pub static fn init(allocator: std.mem.Allocator): Secp256k1KeyRing {
        return Secp256k1KeyRing{
            .allocator = allocator,
            .keys = std.ArrayListUnmanaged(Secp256k1SigningKey).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            _.keys.items[i].zeroize();
        }
        _.keys.deinit(_.allocator);
    }

    pub fn addKey(*_, key: Secp256k1SigningKey): !KeyHandle {
        const vk = key.verifyingKey();
        if (_.get(vk) != null) {
            return error.DuplicateKey;
        }
        try _.keys.append(_.allocator, key);
        return vk.handle();
    }

    pub fn get(vk: Secp256k1VerifyingKey): Secp256k1SigningKey? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].verifyingKey().eql(vk)) {
                return _.keys.items[i];
            }
        }
        return null;
    }

    pub fn sign(vk: Secp256k1VerifyingKey, msg: []const u8): !Secp256k1Signature {
        if (key := _.get(vk)) {
            return key.sign(msg);
        }
        return error.KeyNotFound;
    }

    pub fn count(): usize {
        return _.keys.items.len;
    }
}

/// Unified ECDSA KeyRing across NIST P-256, NIST P-384, and secp256k1.
pub struct EcdsaKeyRing {
    pub nistp256: NistP256KeyRing;
    pub nistp384: NistP384KeyRing;
    pub secp256k1: Secp256k1KeyRing;

    pub static fn init(allocator: std.mem.Allocator): EcdsaKeyRing {
        return EcdsaKeyRing{
            .nistp256 = NistP256KeyRing.init(allocator),
            .nistp384 = NistP384KeyRing.init(allocator),
            .secp256k1 = Secp256k1KeyRing.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.nistp256.deinit();
        _.nistp384.deinit();
        _.secp256k1.deinit();
    }

    pub fn count(): usize {
        return _.nistp256.count() + _.nistp384.count() + _.secp256k1.count();
    }
}

// Ed25519 SigningKey, VerifyingKey, Signature, and KeyRing.
// Reuses Ed25519KeyPair from cap:crypto and RFC 8410 PKCS#8 codec from packages/pkcs8.
// Mirrors crates.io/signatory src/ed25519/{mod,sign,verify,keyring}.rs.

const std = @import("std");
import { Ed25519KeyPair } from "cap:crypto";
import { PrivateKeyInfo, encodePkcs8Der, decodePkcs8Der, encodePkcs8Pem, decodePkcs8Pem, PK8_OK } from "../../pkcs8/src/index.cp";
import { KeyHandle } from "./key.cp";

pub const ED25519_SIGNATURE_LEN: usize = 64;
pub const ED25519_PUBLIC_KEY_LEN: usize = 32;
pub const ED25519_SEED_LEN: usize = 32;

/// 64-byte Ed25519 digital signature.
pub struct Ed25519Signature {
    pub bytes: [64]u8;

    pub static fn fromBytes(slice: []const u8): !Ed25519Signature {
        if (slice.len != 64) {
            return error.SignatureError;
        }
        let sig = Ed25519Signature{ .bytes = undefined };
        @memcpy(&sig.bytes, slice[0..64]);
        return sig;
    }

    pub fn toBytes(): [64]u8 {
        return _.bytes;
    }

    pub fn eql(other: Ed25519Signature): bool {
        const eq = std.mem.eql(u8, _.bytes[0..], other.bytes[0..]);
        return eq;
    }
}

/// 32-byte Ed25519 verifying (public) key.
pub struct Ed25519VerifyingKey {
    pub bytes: [32]u8;

    pub static fn fromBytes(slice: []const u8): !Ed25519VerifyingKey {
        if (slice.len != 32) {
            return error.InvalidKeyLength;
        }
        let vk = Ed25519VerifyingKey{ .bytes = undefined };
        @memcpy(&vk.bytes, slice[0..32]);
        return vk;
    }

    pub fn toBytes(): [32]u8 {
        return _.bytes;
    }

    pub fn verify(msg: []const u8, sig: Ed25519Signature): bool {
        const ok = Ed25519KeyPair.verify(sig.bytes[0..], msg, _.bytes[0..]);
        return ok;
    }

    pub fn verifyStrict(msg: []const u8, sig: Ed25519Signature): bool {
        const ok = Ed25519KeyPair.verifyStrict(sig.bytes[0..], msg, _.bytes[0..]);
        return ok;
    }

    pub fn handle(): KeyHandle {
        return KeyHandle.fromEd25519(_.bytes);
    }

    pub fn eql(other: Ed25519VerifyingKey): bool {
        const eq = std.mem.eql(u8, _.bytes[0..], other.bytes[0..]);
        return eq;
    }
}

/// Ed25519 signing (private) key backed by `cap:crypto` Ed25519KeyPair and RFC 8410 PKCS#8.
pub struct Ed25519SigningKey {
    pub seed: [32]u8;
    pub keypair: Ed25519KeyPair;

    pub static fn generate(): Ed25519SigningKey {
        const kp = Ed25519KeyPair.generate();
        let seed: [32]u8 = undefined;
        @memcpy(&seed, kp.secret_key[0..32]);
        return Ed25519SigningKey{
            .seed = seed,
            .keypair = kp,
        };
    }

    pub static fn fromSeed(seedBytes: []const u8): !Ed25519SigningKey {
        if (seedBytes.len != 32) {
            return error.InvalidKeyLength;
        }
        const kp = Ed25519KeyPair.fromSeed(seedBytes) orelse return error.Pkcs8Error;
        let seed: [32]u8 = undefined;
        @memcpy(&seed, seedBytes[0..32]);
        return Ed25519SigningKey{
            .seed = seed,
            .keypair = kp,
        };
    }

    /// Loads an Ed25519 signing key from an RFC 8410 PKCS#8 DER PrivateKeyInfo document.
    pub static fn fromPkcs8Der(der: []const u8): !Ed25519SigningKey {
        const decoded = decodePkcs8Der(der);
        if (!decoded.ok or decoded.err != PK8_OK) {
            return error.Pkcs8Error;
        }
        const privBytes = decoded.info.private_key[0..decoded.info.private_key_len];
        // RFC 8410 wraps the 32-byte seed inside an OCTET STRING (0x04 0x20 || seed32)
        if (privBytes.len == 34 and privBytes[0] == 0x04 and privBytes[1] == 0x20) {
            return Ed25519SigningKey.fromSeed(privBytes[2..34]);
        }
        if (privBytes.len == 32) {
            return Ed25519SigningKey.fromSeed(privBytes);
        }
        return error.Pkcs8Error;
    }

    /// Loads an Ed25519 signing key from a PKCS#8 PEM document.
    pub static fn fromPkcs8Pem(pem: string): !Ed25519SigningKey {
        const decoded = decodePkcs8Pem(pem);
        if (!decoded.ok or decoded.err != PK8_OK) {
            return error.Pkcs8Error;
        }
        const privBytes = decoded.info.private_key[0..decoded.info.private_key_len];
        if (privBytes.len == 34 and privBytes[0] == 0x04 and privBytes[1] == 0x20) {
            return Ed25519SigningKey.fromSeed(privBytes[2..34]);
        }
        if (privBytes.len == 32) {
            return Ed25519SigningKey.fromSeed(privBytes);
        }
        return error.Pkcs8Error;
    }

    /// Encodes this Ed25519 signing key as RFC 8410 PKCS#8 DER bytes into `out`.
    pub fn toPkcs8Der(out: []u8): ![]const u8 {
        const pkiRes = PrivateKeyInfo.ed25519(&_.seed);
        if (!pkiRes.ok) {
            return error.Pkcs8Error;
        }
        const written = encodePkcs8Der(pkiRes.info, out);
        if (written < 0) {
            return error.Pkcs8Error;
        }
        return out[0..@as(usize, @intCast(written))];
    }

    /// Encodes this Ed25519 signing key as PKCS#8 PEM into `out`.
    pub fn toPkcs8Pem(out: []u8): !string {
        const pkiRes = PrivateKeyInfo.ed25519(&_.seed);
        if (!pkiRes.ok) {
            return error.Pkcs8Error;
        }
        const written = encodePkcs8Pem(pkiRes.info, false, out);
        if (written < 0) {
            return error.Pkcs8Error;
        }
        return out[0..@as(usize, @intCast(written))];
    }

    pub fn verifyingKey(): Ed25519VerifyingKey {
        return Ed25519VerifyingKey{ .bytes = _.keypair.public_key };
    }

    pub fn sign(msg: []const u8): Ed25519Signature {
        return Ed25519Signature{ .bytes = _.keypair.sign(msg) };
    }

    pub fn zeroize(*_) {
        @memset(&_.seed, 0);
        @memset(&_.keypair.secret_key, 0);
    }
}

/// Ed25519 keyring storing multiple Ed25519SigningKeys indexed by their VerifyingKey.
pub struct Ed25519KeyRing {
    allocator: std.mem.Allocator;
    keys: std.ArrayListUnmanaged(Ed25519SigningKey);

    pub static fn init(allocator: std.mem.Allocator): Ed25519KeyRing {
        return Ed25519KeyRing{
            .allocator = allocator,
            .keys = std.ArrayListUnmanaged(Ed25519SigningKey).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            _.keys.items[i].zeroize();
        }
        _.keys.deinit(_.allocator);
    }

    pub fn addKey(*_, key: Ed25519SigningKey): !KeyHandle {
        const vk = key.verifyingKey();
        if (_.get(vk) != null) {
            return error.DuplicateKey;
        }
        try _.keys.append(_.allocator, key);
        return vk.handle();
    }

    pub fn loadPkcs8Der(*_, der: []const u8): !KeyHandle {
        const key = try Ed25519SigningKey.fromPkcs8Der(der);
        return _.addKey(key);
    }

    pub fn get(vk: Ed25519VerifyingKey): Ed25519SigningKey? {
        let i: usize = 0;
        while (i < _.keys.items.len) : (i += 1) {
            if (_.keys.items[i].verifyingKey().eql(vk)) {
                return _.keys.items[i];
            }
        }
        return null;
    }

    pub fn sign(vk: Ed25519VerifyingKey, msg: []const u8): !Ed25519Signature {
        if (key := _.get(vk)) {
            return key.sign(msg);
        }
        return error.KeyNotFound;
    }

    pub fn contains(vk: Ed25519VerifyingKey): bool {
        return _.get(vk) != null;
    }

    pub fn count(): usize {
        return _.keys.items.len;
    }
}

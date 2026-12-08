// Top-level multi-algorithm KeyRing aggregating Ed25519 and ECDSA keyrings.
// Mirrors crates.io/signatory src/key/ring.rs.

const std = @import("std");
import { Algorithm } from "./algorithm.cp";
import { KeyHandle } from "./key.cp";
import { Ed25519KeyRing, Ed25519SigningKey, Ed25519VerifyingKey, Ed25519Signature } from "./ed25519.cp";
import {
    EcdsaKeyRing,
    NistP256SigningKey,
    NistP256VerifyingKey,
    NistP256Signature,
    NistP384SigningKey,
    NistP384VerifyingKey,
    NistP384Signature,
    Secp256k1SigningKey,
    Secp256k1VerifyingKey,
    Secp256k1Signature,
} from "./ecdsa.cp";

/// Multi-algorithm signature keyring supporting Ed25519 and ECDSA (P-256, P-384, secp256k1).
pub struct KeyRing {
    pub ed25519: Ed25519KeyRing;
    pub ecdsa: EcdsaKeyRing;

    pub static fn init(allocator: std.mem.Allocator): KeyRing {
        return KeyRing{
            .ed25519 = Ed25519KeyRing.init(allocator),
            .ecdsa = EcdsaKeyRing.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.ed25519.deinit();
        _.ecdsa.deinit();
    }

    /// Loads an Ed25519 PKCS#8 DER private key into the keyring.
    pub fn loadEd25519Pkcs8Der(*_, der: []const u8): !KeyHandle {
        return _.ed25519.loadPkcs8Der(der);
    }

    pub fn addEd25519(*_, key: Ed25519SigningKey): !KeyHandle {
        return _.ed25519.addKey(key);
    }

    pub fn addNistP256(*_, key: NistP256SigningKey): !KeyHandle {
        return _.ecdsa.nistp256.addKey(key);
    }

    pub fn addNistP384(*_, key: NistP384SigningKey): !KeyHandle {
        return _.ecdsa.nistp384.addKey(key);
    }

    pub fn addSecp256k1(*_, key: Secp256k1SigningKey): !KeyHandle {
        return _.ecdsa.secp256k1.addKey(key);
    }

    pub fn hasHandle(handle: KeyHandle): bool {
        return switch (std.meta.activeTag(handle)) {
            .Ed25519 => _.ed25519.contains(Ed25519VerifyingKey{ .bytes = handle.Ed25519 }),
            .EcdsaNistP256 => _.ecdsa.nistp256.get(NistP256VerifyingKey{ .sec1Compressed = handle.EcdsaNistP256 }) != null,
            .EcdsaNistP384 => _.ecdsa.nistp384.get(NistP384VerifyingKey{ .sec1Compressed = handle.EcdsaNistP384 }) != null,
            .EcdsaSecp256k1 => _.ecdsa.secp256k1.get(Secp256k1VerifyingKey{ .sec1Compressed = handle.EcdsaSecp256k1 }) != null,
        };
    }

    pub fn totalKeys(): usize {
        return _.ed25519.count() + _.ecdsa.count();
    }

    pub fn countByAlgorithm(alg: Algorithm): usize {
        return switch (alg) {
            .Ed25519 => _.ed25519.count(),
            .EcdsaNistP256 => _.ecdsa.nistp256.count(),
            .EcdsaNistP384 => _.ecdsa.nistp384.count(),
            .EcdsaSecp256k1 => _.ecdsa.secp256k1.count(),
        };
    }

    pub fn signEd25519(vk: Ed25519VerifyingKey, msg: []const u8): !Ed25519Signature {
        return _.ed25519.sign(vk, msg);
    }

    pub fn signNistP256(vk: NistP256VerifyingKey, msg: []const u8): !NistP256Signature {
        return _.ecdsa.nistp256.sign(vk, msg);
    }

    pub fn signNistP384(vk: NistP384VerifyingKey, msg: []const u8): !NistP384Signature {
        return _.ecdsa.nistp384.sign(vk, msg);
    }

    pub fn signSecp256k1(vk: Secp256k1VerifyingKey, msg: []const u8): !Secp256k1Signature {
        return _.ecdsa.secp256k1.sign(vk, msg);
    }
}

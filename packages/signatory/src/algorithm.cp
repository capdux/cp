// Cryptographic signature algorithm enumeration and OID metadata.
// Mirrors crates.io/signatory src/algorithm.rs.

const std = @import("std");

pub const OID_ED25519_STR: string = "1.3.101.112";
pub const OID_EC_PUBLIC_KEY_STR: string = "1.2.840.10045.2.1";
pub const OID_NIST_P256_STR: string = "1.2.840.10045.3.1.7";
pub const OID_NIST_P384_STR: string = "1.3.132.0.34";
pub const OID_SECP256K1_STR: string = "1.3.132.0.10";

/// Supported digital signature algorithms in Signatory.
pub enum Algorithm {
    EcdsaNistP256,
    EcdsaNistP384,
    EcdsaSecp256k1,
    Ed25519,

    /// Parses an algorithm identifier string (matching signatory's FromStr).
    pub static fn fromStr(s: string): !Algorithm {
        if (std.mem.eql(u8, s, "ecdsa-nistp256") or std.mem.eql(u8, s, "nistp256") or std.mem.eql(u8, s, "p256")) {
            return .EcdsaNistP256;
        }
        if (std.mem.eql(u8, s, "ecdsa-nistp384") or std.mem.eql(u8, s, "nistp384") or std.mem.eql(u8, s, "p384")) {
            return .EcdsaNistP384;
        }
        if (std.mem.eql(u8, s, "ecdsa-secp256k1") or std.mem.eql(u8, s, "secp256k1") or std.mem.eql(u8, s, "k256")) {
            return .EcdsaSecp256k1;
        }
        if (std.mem.eql(u8, s, "ed25519")) {
            return .Ed25519;
        }
        return error.AlgorithmInvalid;
    }

    /// Canonical string representation of the algorithm.
    pub fn asStr(): string {
        return switch (_) {
            .EcdsaNistP256 => "ecdsa-nistp256",
            .EcdsaNistP384 => "ecdsa-nistp384",
            .EcdsaSecp256k1 => "ecdsa-secp256k1",
            .Ed25519 => "ed25519",
        };
    }

    /// Primary ASN.1 OID string for the algorithm or curve parameter.
    pub fn oid(): string {
        return switch (_) {
            .EcdsaNistP256 => OID_NIST_P256_STR,
            .EcdsaNistP384 => OID_NIST_P384_STR,
            .EcdsaSecp256k1 => OID_SECP256K1_STR,
            .Ed25519 => OID_ED25519_STR,
        };
    }

    pub fn isEcdsa(): bool {
        return switch (_) {
            .EcdsaNistP256, .EcdsaNistP384, .EcdsaSecp256k1 => true,
            .Ed25519 => false,
        };
    }

    pub fn isEd25519(): bool {
        return _ == .Ed25519;
    }

    /// Fixed raw signature byte length (r || s for ECDSA, 64 bytes for Ed25519).
    pub fn signatureLen(): usize {
        return switch (_) {
            .EcdsaNistP256 => 64,
            .EcdsaNistP384 => 96,
            .EcdsaSecp256k1 => 64,
            .Ed25519 => 64,
        };
    }

    /// Compressed public key byte length.
    pub fn publicKeyLen(): usize {
        return switch (_) {
            .EcdsaNistP256 => 33,
            .EcdsaNistP384 => 49,
            .EcdsaSecp256k1 => 33,
            .Ed25519 => 32,
        };
    }

    /// Secret key / seed byte length.
    pub fn secretKeyLen(): usize {
        return switch (_) {
            .EcdsaNistP256 => 32,
            .EcdsaNistP384 => 48,
            .EcdsaSecp256k1 => 32,
            .Ed25519 => 32,
        };
    }
}

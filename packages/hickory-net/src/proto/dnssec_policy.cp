// DNSSEC cryptographic algorithm policy, minimum key size checks, and downgrade protection (RFC 8624).

const std = @import("std");
import { DnssecAlgorithm, DigestType, DnskeyRecord } from "../dnssec_types.cp";

pub enum PolicyVerdict: u8 {
    Allowed,
    DeprecatedWarn,
    Rejected,
}

pub struct DnssecCryptoPolicy {
    allow_sha1_ds: bool = false,
    allow_rsa_sha1: bool = false,
    min_rsa_key_bytes: usize = 128, // 1024-bit floor (256 = 2048-bit recommended)
    require_ed25519_or_ecdsa: bool = false,

    pub static fn strict(): DnssecCryptoPolicy {
        return DnssecCryptoPolicy{
            allow_sha1_ds: false,
            allow_rsa_sha1: false,
            min_rsa_key_bytes: 256,
            require_ed25519_or_ecdsa: false,
        };
    }

    pub static fn permissive(): DnssecCryptoPolicy {
        return DnssecCryptoPolicy{
            allow_sha1_ds: true,
            allow_rsa_sha1: true,
            min_rsa_key_bytes: 128,
            require_ed25519_or_ecdsa: false,
        };
    }

    pub fn evaluateAlgorithm(alg: DnssecAlgorithm): PolicyVerdict {
        if (_.require_ed25519_or_ecdsa) {
            return switch (alg) {
                .EcdsaP256Sha256, .EcdsaP384Sha384, .Ed25519, .Ed448 => .Allowed,
                else => .Rejected,
            };
        }
        return switch (alg) {
            .RsaSha256, .RsaSha512, .EcdsaP256Sha256, .EcdsaP384Sha384, .Ed25519 => .Allowed,
            .RsaSha1, .RsaSha1Nsec3Sha1 => if (_.allow_rsa_sha1) .DeprecatedWarn else .Rejected,
            else => .Rejected,
        };
    }

    pub fn evaluateDigest(dt: DigestType): PolicyVerdict {
        return switch (dt) {
            .Sha256, .Sha384 => .Allowed,
            .Sha1 => if (_.allow_sha1_ds) .DeprecatedWarn else .Rejected,
        };
    }

    pub fn evaluateKey(key: *const DnskeyRecord): PolicyVerdict {
        const alg_v = _.evaluateAlgorithm(key.algorithm);
        if (alg_v == .Rejected) return .Rejected;
        if (key.algorithm == .RsaSha256 || key.algorithm == .RsaSha512) {
            if (key.public_key.len < _.min_rsa_key_bytes) return .Rejected;
        }
        return alg_v;
    }
}

// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// Supported JWT signing/verification algorithms and algorithm families.

import { JwtError, ErrorKind, JwtResult, new_error, strEql } from "./errors.cp";

/// Supported families of algorithms.
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum AlgorithmFamily {
    /// HMAC shared secret family.
    Hmac,
    /// RSA-based public key family.
    Rsa,
    /// Elliptic curve public key family.
    Ec,
    /// Edwards curve public key family.
    Ed,

    /// A list of all possible `Algorithm` values that are part of the family.
    pub fn algorithms(): []const Algorithm {
        return match (_) {
            .Hmac => HMAC_ALGORITHMS[0..],
            .Rsa => RSA_ALGORITHMS[0..],
            .Ec => EC_ALGORITHMS[0..],
            .Ed => ED_ALGORITHMS[0..],
        };
    }

    /// Returns the canonical human-readable name of this algorithm family.
    pub fn as_str(): string {
        return match (_) {
            .Hmac => "Hmac",
            .Rsa => "Rsa",
            .Ec => "Ec",
            .Ed => "Ed",
        };
    }

    /// Returns true if this family uses symmetric shared secrets.
    pub fn is_symmetric(): bool {
        return _ == .Hmac;
    }

    /// Returns true if this family uses asymmetric public/private key pairs.
    pub fn is_asymmetric(): bool {
        return _ != .Hmac;
    }

    /// Returns the number of algorithms belonging to this family.
    pub fn algorithm_count(): usize {
        return _.algorithms().len;
    }

    /// Returns true if `alg` belongs to this algorithm family.
    pub fn contains(alg: Algorithm): bool {
        return alg.family() == _;
    }
}

/// The algorithms supported for signing/verifying JWTs.
///
/// Mirrors `jsonwebtoken::Algorithm` (RFC 7518 Section 3.1).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Algorithm {
    /// HMAC using SHA-256 (default).
    HS256,
    /// HMAC using SHA-384.
    HS384,
    /// HMAC using SHA-512.
    HS512,

    /// ECDSA using SHA-256.
    ES256,
    /// ECDSA using SHA-384.
    ES384,

    /// RSASSA-PKCS1-v1_5 using SHA-256.
    RS256,
    /// RSASSA-PKCS1-v1_5 using SHA-384.
    RS384,
    /// RSASSA-PKCS1-v1_5 using SHA-512.
    RS512,

    /// RSASSA-PSS using SHA-256.
    PS256,
    /// RSASSA-PSS using SHA-384.
    PS384,
    /// RSASSA-PSS using SHA-512.
    PS512,

    /// Edwards-curve Digital Signature Algorithm (EdDSA).
    EdDSA,

    /// Returns the default JWT algorithm (`Algorithm.HS256`).
    pub static fn default(): Algorithm {
        return .HS256;
    }

    /// The family of the algorithm.
    pub fn family(): AlgorithmFamily {
        return match (_) {
            .HS256 => .Hmac,
            .HS384 => .Hmac,
            .HS512 => .Hmac,
            .RS256 => .Rsa,
            .RS384 => .Rsa,
            .RS512 => .Rsa,
            .PS256 => .Rsa,
            .PS384 => .Rsa,
            .PS512 => .Rsa,
            .ES256 => .Ec,
            .ES384 => .Ec,
            .EdDSA => .Ed,
        };
    }

    /// Parses an RFC 7518 JWA algorithm name into an `Algorithm`.
    ///
    /// Mirrors `impl FromStr for Algorithm`.
    pub static fn from_str(s: string): JwtResult<Algorithm> {
        if (strEql(s, "HS256")) { return JwtResult<Algorithm>.ok(.HS256); }
        if (strEql(s, "HS384")) { return JwtResult<Algorithm>.ok(.HS384); }
        if (strEql(s, "HS512")) { return JwtResult<Algorithm>.ok(.HS512); }
        if (strEql(s, "ES256")) { return JwtResult<Algorithm>.ok(.ES256); }
        if (strEql(s, "ES384")) { return JwtResult<Algorithm>.ok(.ES384); }
        if (strEql(s, "RS256")) { return JwtResult<Algorithm>.ok(.RS256); }
        if (strEql(s, "RS384")) { return JwtResult<Algorithm>.ok(.RS384); }
        if (strEql(s, "RS512")) { return JwtResult<Algorithm>.ok(.RS512); }
        if (strEql(s, "PS256")) { return JwtResult<Algorithm>.ok(.PS256); }
        if (strEql(s, "PS384")) { return JwtResult<Algorithm>.ok(.PS384); }
        if (strEql(s, "PS512")) { return JwtResult<Algorithm>.ok(.PS512); }
        if (strEql(s, "EdDSA")) { return JwtResult<Algorithm>.ok(.EdDSA); }
        return JwtResult<Algorithm>.fail(new_error(ErrorKind.InvalidAlgorithmName));
    }

    /// Returns the RFC 7518 canonical string representation of this algorithm.
    pub fn as_str(): string {
        return match (_) {
            .HS256 => "HS256",
            .HS384 => "HS384",
            .HS512 => "HS512",
            .ES256 => "ES256",
            .ES384 => "ES384",
            .RS256 => "RS256",
            .RS384 => "RS384",
            .RS512 => "RS512",
            .PS256 => "PS256",
            .PS384 => "PS384",
            .PS512 => "PS512",
            .EdDSA => "EdDSA",
        };
    }

    /// Returns the digest size in bytes associated with this algorithm.
    pub fn digest_len(): usize {
        return match (_) {
            .HS256 => 32,
            .HS384 => 48,
            .HS512 => 64,
            .ES256 => 32,
            .ES384 => 48,
            .RS256 => 32,
            .RS384 => 48,
            .RS512 => 64,
            .PS256 => 32,
            .PS384 => 48,
            .PS512 => 64,
            .EdDSA => 64,
        };
    }

    /// Returns the expected fixed signature length in bytes for fixed-size schemes,
    /// or `0` for variable-length schemes (RSA depends on modulus size).
    pub fn fixed_signature_len(): usize {
        return match (_) {
            .HS256 => 32,
            .HS384 => 48,
            .HS512 => 64,
            .ES256 => 64,
            .ES384 => 96,
            .EdDSA => 64,
            else => 0,
        };
    }

    /// Returns true if this algorithm uses RSASSA-PSS padding.
    pub fn is_rsa_pss(): bool {
        return _ == .PS256 || _ == .PS384 || _ == .PS512;
    }

    /// Returns true if this algorithm uses RSASSA-PKCS1-v1_5 padding.
    pub fn is_rsa_pkcs1(): bool {
        return _ == .RS256 || _ == .RS384 || _ == .RS512;
    }

    /// Returns the SHA hash variant name used by this algorithm.
    pub fn hash_name(): string {
        return match (_) {
            .HS256 => "SHA-256",
            .ES256 => "SHA-256",
            .RS256 => "SHA-256",
            .PS256 => "SHA-256",
            .HS384 => "SHA-384",
            .ES384 => "SHA-384",
            .RS384 => "SHA-384",
            .PS384 => "SHA-384",
            .HS512 => "SHA-512",
            .RS512 => "SHA-512",
            .PS512 => "SHA-512",
            .EdDSA => "SHA-512",
        };
    }
}

/// Static table of HMAC algorithms.
pub const HMAC_ALGORITHMS: [3]Algorithm = [
    Algorithm.HS256,
    Algorithm.HS384,
    Algorithm.HS512,
];

/// Static table of RSA algorithms (PKCS#1 v1.5 and PSS).
pub const RSA_ALGORITHMS: [6]Algorithm = [
    Algorithm.RS256,
    Algorithm.RS384,
    Algorithm.RS512,
    Algorithm.PS256,
    Algorithm.PS384,
    Algorithm.PS512,
];

/// Static table of Elliptic Curve algorithms.
pub const EC_ALGORITHMS: [2]Algorithm = [
    Algorithm.ES256,
    Algorithm.ES384,
];

/// Static table of Edwards Curve algorithms.
pub const ED_ALGORITHMS: [1]Algorithm = [
    Algorithm.EdDSA,
];

/// Static table of all 12 supported JWT algorithms.
pub const ALL_ALGORITHMS: [12]Algorithm = [
    Algorithm.HS256,
    Algorithm.HS384,
    Algorithm.HS512,
    Algorithm.ES256,
    Algorithm.ES384,
    Algorithm.RS256,
    Algorithm.RS384,
    Algorithm.RS512,
    Algorithm.PS256,
    Algorithm.PS384,
    Algorithm.PS512,
    Algorithm.EdDSA,
];

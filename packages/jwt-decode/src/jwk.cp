// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// JSON Web Key (JWK) and JWK Set types, RFC 7517 / RFC 7518 / RFC 7638 thumbprints.

import { sha256Raw, sha384Raw, sha512Raw } from "cap:crypto";
import { JsonParser, JsonValue, JsonTag, quoteJsonString } from "cap:json";
import { JwtError, ErrorKind, JwtResult, new_error, strEql, bytesEql } from "./errors.cp";
import { Algorithm, AlgorithmFamily } from "./algorithms.cp";
import { b64_encode, b64_decode } from "./serialization.cp";

/// The intended usage of the public `KeyType`. This enum is serialized untagged.
///
/// Mirrors `jsonwebtoken::jwk::PublicKeyUse` (RFC 7517 Section 4.2).
@[Clone, Debug, Eq, PartialEq, Hash]
pub enum PublicKeyUse {
    /// Indicates a public key is meant for signature verification (`"sig"`).
    Signature,
    /// Indicates a public key is meant for encryption (`"enc"`).
    Encryption,
    /// Other custom usage string.
    Other(string),

    /// Parses a JWK `"use"` string into `PublicKeyUse`.
    pub static fn from_str(v: string): PublicKeyUse {
        if (strEql(v, "sig")) { return .Signature; }
        if (strEql(v, "enc")) { return .Encryption; }
        return .Other(v);
    }

    /// Serializes `PublicKeyUse` to its RFC 7517 string representation.
    pub fn as_str(): string {
        return match (_) {
            .Signature => "sig",
            .Encryption => "enc",
            .Other(s) => s,
        };
    }
}

/// Operations that the key is intended to be used for. This enum is serialized untagged.
///
/// Mirrors `jsonwebtoken::jwk::KeyOperations` (RFC 7517 Section 4.3).
@[Clone, Debug, Eq, PartialEq, Hash]
pub enum KeyOperations {
    /// Compute digital signature or MAC (`"sign"`).
    Sign,
    /// Verify digital signature or MAC (`"verify"`).
    Verify,
    /// Encrypt content (`"encrypt"`).
    Encrypt,
    /// Decrypt content and validate decryption, if applicable (`"decrypt"`).
    Decrypt,
    /// Encrypt key (`"wrapKey"`).
    WrapKey,
    /// Decrypt key and validate decryption, if applicable (`"unwrapKey"`).
    UnwrapKey,
    /// Derive key (`"deriveKey"`).
    DeriveKey,
    /// Derive bits not to be used as a key (`"deriveBits"`).
    DeriveBits,
    /// Other operation.
    Other(string),

    /// Parses a JWK `"key_ops"` entry into `KeyOperations`.
    pub static fn from_str(v: string): KeyOperations {
        if (strEql(v, "sign")) { return .Sign; }
        if (strEql(v, "verify")) { return .Verify; }
        if (strEql(v, "encrypt")) { return .Encrypt; }
        if (strEql(v, "decrypt")) { return .Decrypt; }
        if (strEql(v, "wrapKey")) { return .WrapKey; }
        if (strEql(v, "unwrapKey")) { return .UnwrapKey; }
        if (strEql(v, "deriveKey")) { return .DeriveKey; }
        if (strEql(v, "deriveBits")) { return .DeriveBits; }
        return .Other(v);
    }

    /// Serializes `KeyOperations` to its RFC 7517 string representation.
    pub fn as_str(): string {
        return match (_) {
            .Sign => "sign",
            .Verify => "verify",
            .Encrypt => "encrypt",
            .Decrypt => "decrypt",
            .WrapKey => "wrapKey",
            .UnwrapKey => "unwrapKey",
            .DeriveKey => "deriveKey",
            .DeriveBits => "deriveBits",
            .Other(s) => s,
        };
    }
}

/// The algorithms of the keys (including JWE key-wrapping algorithms).
///
/// Mirrors `jsonwebtoken::jwk::KeyAlgorithm`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum KeyAlgorithm {
    /// HMAC using SHA-256.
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
    /// RSAES-PKCS1-V1_5.
    RSA1_5,
    /// RSAES-OAEP using SHA-1 (`"RSA-OAEP"`).
    RSA_OAEP,
    /// RSAES-OAEP-256 using SHA-2 (`"RSA-OAEP-256"`).
    RSA_OAEP_256,
    /// Catch-all for when the key algorithm cannot be determined or is not supported.
    UNKNOWN_ALGORITHM,

    /// Parses a string into `KeyAlgorithm`, returning `InvalidAlgorithmName` on unknown strings.
    pub static fn from_str(s: string): JwtResult<KeyAlgorithm> {
        if (strEql(s, "HS256")) { return JwtResult<KeyAlgorithm>.ok(.HS256); }
        if (strEql(s, "HS384")) { return JwtResult<KeyAlgorithm>.ok(.HS384); }
        if (strEql(s, "HS512")) { return JwtResult<KeyAlgorithm>.ok(.HS512); }
        if (strEql(s, "ES256")) { return JwtResult<KeyAlgorithm>.ok(.ES256); }
        if (strEql(s, "ES384")) { return JwtResult<KeyAlgorithm>.ok(.ES384); }
        if (strEql(s, "RS256")) { return JwtResult<KeyAlgorithm>.ok(.RS256); }
        if (strEql(s, "RS384")) { return JwtResult<KeyAlgorithm>.ok(.RS384); }
        if (strEql(s, "RS512")) { return JwtResult<KeyAlgorithm>.ok(.RS512); }
        if (strEql(s, "PS256")) { return JwtResult<KeyAlgorithm>.ok(.PS256); }
        if (strEql(s, "PS384")) { return JwtResult<KeyAlgorithm>.ok(.PS384); }
        if (strEql(s, "PS512")) { return JwtResult<KeyAlgorithm>.ok(.PS512); }
        if (strEql(s, "EdDSA")) { return JwtResult<KeyAlgorithm>.ok(.EdDSA); }
        if (strEql(s, "RSA1_5")) { return JwtResult<KeyAlgorithm>.ok(.RSA1_5); }
        if (strEql(s, "RSA-OAEP")) { return JwtResult<KeyAlgorithm>.ok(.RSA_OAEP); }
        if (strEql(s, "RSA-OAEP-256")) { return JwtResult<KeyAlgorithm>.ok(.RSA_OAEP_256); }
        return JwtResult<KeyAlgorithm>.fail_kind(.InvalidAlgorithmName);
    }

    /// Parses a string into `KeyAlgorithm`, falling back to `UNKNOWN_ALGORITHM` (matches `#[serde(other)]`).
    pub static fn from_str_lossy(s: string): KeyAlgorithm {
        const res = KeyAlgorithm.from_str(s);
        if (res.is_ok()) {
            return res.unwrap();
        }
        return .UNKNOWN_ALGORITHM;
    }

    /// Converts an `Algorithm` into a `KeyAlgorithm` (mirrors `impl From<Algorithm> for KeyAlgorithm`).
    pub static fn from_algorithm(alg: Algorithm): KeyAlgorithm {
        return match (alg) {
            .HS256 => .HS256,
            .HS384 => .HS384,
            .HS512 => .HS512,
            .ES256 => .ES256,
            .ES384 => .ES384,
            .RS256 => .RS256,
            .RS384 => .RS384,
            .RS512 => .RS512,
            .PS256 => .PS256,
            .PS384 => .PS384,
            .PS512 => .PS512,
            .EdDSA => .EdDSA,
        };
    }

    /// Converts this `KeyAlgorithm` into a supported JWT signing `Algorithm`
    /// (mirrors `impl TryFrom<KeyAlgorithm> for Algorithm`).
    pub fn to_algorithm(): JwtResult<Algorithm> {
        return match (_) {
            .HS256 => JwtResult<Algorithm>.ok(.HS256),
            .HS384 => JwtResult<Algorithm>.ok(.HS384),
            .HS512 => JwtResult<Algorithm>.ok(.HS512),
            .ES256 => JwtResult<Algorithm>.ok(.ES256),
            .ES384 => JwtResult<Algorithm>.ok(.ES384),
            .RS256 => JwtResult<Algorithm>.ok(.RS256),
            .RS384 => JwtResult<Algorithm>.ok(.RS384),
            .RS512 => JwtResult<Algorithm>.ok(.RS512),
            .PS256 => JwtResult<Algorithm>.ok(.PS256),
            .PS384 => JwtResult<Algorithm>.ok(.PS384),
            .PS512 => JwtResult<Algorithm>.ok(.PS512),
            .EdDSA => JwtResult<Algorithm>.ok(.EdDSA),
            else => JwtResult<Algorithm>.fail_kind(.UnsupportedAlgorithm),
        };
    }

    /// Returns the RFC 7518 string name of this `KeyAlgorithm`.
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
            .RSA1_5 => "RSA1_5",
            .RSA_OAEP => "RSA-OAEP",
            .RSA_OAEP_256 => "RSA-OAEP-256",
            .UNKNOWN_ALGORITHM => "UNKNOWN_ALGORITHM",
        };
    }
}

/// Common JWK parameters shared across all key types (RFC 7517 Section 4).
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct CommonParameters {
    /// The intended use of the public key (`"use"`).
    pub public_key_use: PublicKeyUse?,
    /// The `"key_ops"` parameter identifying permitted operations.
    pub key_operations: ([]const KeyOperations)?,
    /// The algorithm intended for use with the key (`"alg"`).
    pub key_algorithm: KeyAlgorithm?,
    /// The case-sensitive Key ID (`"kid"`).
    pub key_id: string?,
    /// X.509 Public key certificate URL (`"x5u"`).
    pub x509_url: string?,
    /// X.509 public key certificate chain (`"x5c"`).
    pub x509_chain: ([]const string)?,
    /// X.509 Certificate SHA-1 thumbprint (`"x5t"`).
    pub x509_sha1_fingerprint: string?,
    /// X.509 Certificate SHA-256 thumbprint (`"x5t#S256"`).
    pub x509_sha256_fingerprint: string?,

    /// Constructs a default `CommonParameters` with all optional fields set to `null`.
    pub static fn default(): CommonParameters {
        return CommonParameters {
            public_key_use: null,
            key_operations: null,
            key_algorithm: null,
            key_id: null,
            x509_url: null,
            x509_chain: null,
            x509_sha1_fingerprint: null,
            x509_sha256_fingerprint: null,
        };
    }
}

/// Key type value for an Elliptic Curve Key (`"EC"`).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum EllipticCurveKeyType {
    /// Key type value for an Elliptic Curve Key.
    EC,

    /// Returns the default `EllipticCurveKeyType`.
    pub static fn default(): EllipticCurveKeyType {
        return .EC;
    }

    /// Returns `"EC"`.
    pub fn as_str(): string {
        return "EC";
    }
}

/// Type of cryptographic curve used by a key (RFC 7518 Section 7.6).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum EllipticCurve {
    /// P-256 curve (`"P-256"`).
    P256,
    /// P-384 curve (`"P-384"`).
    P384,
    /// P-521 curve (`"P-521"`).
    P521,
    /// Ed25519 curve (`"Ed25519"`).
    Ed25519,

    /// Returns the default curve (`EllipticCurve.P256`).
    pub static fn default(): EllipticCurve {
        return .P256;
    }

    /// Parses a JWK `"crv"` string into `EllipticCurve`.
    pub static fn from_str(s: string): JwtResult<EllipticCurve> {
        if (strEql(s, "P-256")) { return JwtResult<EllipticCurve>.ok(.P256); }
        if (strEql(s, "P-384")) { return JwtResult<EllipticCurve>.ok(.P384); }
        if (strEql(s, "P-521")) { return JwtResult<EllipticCurve>.ok(.P521); }
        if (strEql(s, "Ed25519")) { return JwtResult<EllipticCurve>.ok(.Ed25519); }
        return JwtResult<EllipticCurve>.fail_kind(.InvalidKeyFormat);
    }

    /// Serializes `EllipticCurve` to its RFC 7518 `"crv"` name.
    pub fn as_str(): string {
        return match (_) {
            .P256 => "P-256",
            .P384 => "P-384",
            .P521 => "P-521",
            .Ed25519 => "Ed25519",
        };
    }

    /// Returns the coordinate byte length for this curve.
    pub fn coord_bytes(): usize {
        return match (_) {
            .P256 => 32,
            .P384 => 48,
            .P521 => 66,
            .Ed25519 => 32,
        };
    }
}

/// Parameters for an Elliptic Curve Key.
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct EllipticCurveKeyParameters {
    /// Key type value (`"EC"`).
    pub key_type: EllipticCurveKeyType,
    /// The `"crv"` (curve) parameter.
    pub curve: EllipticCurve,
    /// The `"x"` coordinate (Base64URL-encoded).
    pub x: string,
    /// The `"y"` coordinate (Base64URL-encoded).
    pub y: string,

    /// Constructs a default `EllipticCurveKeyParameters`.
    pub static fn default(): EllipticCurveKeyParameters {
        return EllipticCurveKeyParameters {
            key_type: .EC,
            curve: .P256,
            x: "",
            y: "",
        };
    }
}

/// Key type value for an RSA Key (`"RSA"`).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum RSAKeyType {
    /// Key type value for an RSA Key.
    RSA,

    /// Returns the default `RSAKeyType`.
    pub static fn default(): RSAKeyType {
        return .RSA;
    }

    /// Returns `"RSA"`.
    pub fn as_str(): string {
        return "RSA";
    }
}

/// Parameters for an RSA Key.
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct RSAKeyParameters {
    /// Key type value (`"RSA"`).
    pub key_type: RSAKeyType,
    /// The `"n"` (modulus) parameter (Base64URL-encoded).
    pub n: string,
    /// The `"e"` (exponent) parameter (Base64URL-encoded).
    pub e: string,

    /// Constructs a default `RSAKeyParameters`.
    pub static fn default(): RSAKeyParameters {
        return RSAKeyParameters {
            key_type: .RSA,
            n: "",
            e: "",
        };
    }
}

/// Key type value for an Octet symmetric key (`"oct"`).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum OctetKeyType {
    /// Key type value for an Octet symmetric key.
    Octet,

    /// Returns the default `OctetKeyType`.
    pub static fn default(): OctetKeyType {
        return .Octet;
    }

    /// Returns `"oct"`.
    pub fn as_str(): string {
        return "oct";
    }
}

/// Parameters for an Octet symmetric key.
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct OctetKeyParameters {
    /// Key type value (`"oct"`).
    pub key_type: OctetKeyType,
    /// The octet key value (`"k"`, Base64URL-encoded).
    pub value: string,

    /// Constructs a default `OctetKeyParameters`.
    pub static fn default(): OctetKeyParameters {
        return OctetKeyParameters {
            key_type: .Octet,
            value: "",
        };
    }
}

/// Key type value for an Octet Key Pair (`"OKP"`).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum OctetKeyPairType {
    /// Key type value for an Octet Key Pair.
    OctetKeyPair,

    /// Returns the default `OctetKeyPairType`.
    pub static fn default(): OctetKeyPairType {
        return .OctetKeyPair;
    }

    /// Returns `"OKP"`.
    pub fn as_str(): string {
        return "OKP";
    }
}

/// Parameters for an Octet Key Pair (`"OKP"`).
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct OctetKeyPairParameters {
    /// Key type value (`"OKP"`).
    pub key_type: OctetKeyPairType,
    /// The `"crv"` (curve) parameter.
    pub curve: EllipticCurve,
    /// The `"x"` parameter containing the Base64URL-encoded public key.
    pub x: string,

    /// Constructs a default `OctetKeyPairParameters`.
    pub static fn default(): OctetKeyPairParameters {
        return OctetKeyPairParameters {
            key_type: .OctetKeyPair,
            curve: .Ed25519,
            x: "",
        };
    }
}

/// A single key/value pair in `OtherKeyParameters`.
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct OtherKeyField {
    /// Field key name.
    pub key: string,
    /// Raw JSON representation of the field value.
    pub value_json: string,
}

/// Parameters for unknown/extension key types (e.g. RFC 9964 `"AKP"`).
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct OtherKeyParameters {
    /// Raw `"kty"` value if present.
    pub kty: string,
    /// Additional flattened key/value fields.
    pub fields: []const OtherKeyField,

    /// Constructs an empty `OtherKeyParameters`.
    pub static fn default(): OtherKeyParameters {
        return OtherKeyParameters {
            kty: "",
            fields: &.{},
        };
    }
}

/// Algorithm-specific JWK parameters.
///
/// Mirrors `jsonwebtoken::jwk::AlgorithmParameters`.
@[Clone, Debug, Eq, PartialEq, Hash]
pub enum AlgorithmParameters {
    /// Elliptic Curve key parameters (`"EC"`).
    EllipticCurve(EllipticCurveKeyParameters),
    /// RSA key parameters (`"RSA"`).
    RSA(RSAKeyParameters),
    /// Octet symmetric key parameters (`"oct"`).
    OctetKey(OctetKeyParameters),
    /// Octet Key Pair parameters (`"OKP"`).
    OctetKeyPair(OctetKeyPairParameters),
    /// Unknown/custom key type parameters.
    Other(OtherKeyParameters),
}

/// The hash function to use to hash the intermediate JWK thumbprint data (RFC 7638).
@[Copy, Clone, Debug, Eq, PartialEq, Hash]
pub enum ThumbprintHash {
    /// SHA-256 (32-byte digest).
    SHA256,
    /// SHA-384 (48-byte digest).
    SHA384,
    /// SHA-512 (64-byte digest).
    SHA512,
}

/// Computes a digest of `data` using the requested `ThumbprintHash`, reusing `cap:crypto`.
pub fn compute_thumbprint_digest(alloc: std.mem.Allocator, data: []const u8, hash_fn: ThumbprintHash): JwtResult<[]u8> {
    if (hash_fn == .SHA256) {
        let out = unsafe { alloc.alloc(u8, 32) } catch {
            return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
        };
        let digest: [32]u8 = undefined;
        sha256Raw(&digest, data);
        @memcpy(out[0..32], digest[0..32]);
        return JwtResult<[]u8>.ok(out);
    }
    if (hash_fn == .SHA384) {
        let out = unsafe { alloc.alloc(u8, 48) } catch {
            return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
        };
        let digest: [48]u8 = undefined;
        sha384Raw(&digest, data);
        @memcpy(out[0..48], digest[0..48]);
        return JwtResult<[]u8>.ok(out);
    }
    let out = unsafe { alloc.alloc(u8, 64) } catch {
        return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
    };
    let digest: [64]u8 = undefined;
    sha512Raw(&digest, data);
    @memcpy(out[0..64], digest[0..64]);
    return JwtResult<[]u8>.ok(out);
}

/// Extracted EC public key curve and uncompressed `(x, y)` coordinate slices.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EcPublicComponents {
    /// Elliptic curve (`P256` or `P384`).
    pub curve: EllipticCurve,
    /// Big-endian X coordinate bytes.
    pub x: []const u8,
    /// Big-endian Y coordinate bytes.
    pub y: []const u8,
}

/// Given an uncompressed SEC1 bitstring from a DER-encoded EC public key,
/// extracts the associated curve and `(x, y)` coordinates.
///
/// Mirrors `jsonwebtoken::crypto::ec_pub_components_from_public_key`.
pub fn ec_pub_components_from_public_key(pub_bytes: []const u8): JwtResult<EcPublicComponents> {
    let curve: EllipticCurve = .P256;
    let elem_len: usize = 0;
    if (pub_bytes.len == 65) {
        curve = .P256;
        elem_len = 32;
    } else if (pub_bytes.len == 97) {
        curve = .P384;
        elem_len = 48;
    } else {
        return JwtResult<EcPublicComponents>.fail_kind(.InvalidEcdsaKey);
    }
    if (pub_bytes[0] != 0x04) {
        return JwtResult<EcPublicComponents>.fail_kind(.InvalidEcdsaKey);
    }
    return JwtResult<EcPublicComponents>.ok(EcPublicComponents {
        curve: curve,
        x: pub_bytes[1 .. 1 + elem_len],
        y: pub_bytes[1 + elem_len .. 1 + 2 * elem_len],
    });
}

fn appendStr(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): bool {
    buf.appendSlice(alloc, s) catch return false;
    return true;
}

/// A JSON Web Key (JWK) per RFC 7517.
///
/// Mirrors `jsonwebtoken::jwk::Jwk`.
@[Clone, Debug, Eq, PartialEq, Hash]
pub struct Jwk {
    /// Common JWK parameters (`use`, `key_ops`, `alg`, `kid`, `x5*`).
    pub common: CommonParameters,
    /// Key algorithm-specific parameters (`EC`, `RSA`, `oct`, `OKP`, or `Other`).
    pub algorithm: AlgorithmParameters,

    /// Find whether the Algorithm in `common.key_algorithm` is implemented and supported.
    pub fn is_supported(): bool {
        if (alg := _.common.key_algorithm) {
            return alg.to_algorithm().is_ok();
        }
        return false;
    }

    /// Compute the canonical RFC 7638 thumbprint of this JWK.
    ///
    /// Uses lexicographically sorted required members per RFC 7638 Section 3.2:
    /// - EC:  `{"crv":"...","kty":"EC","x":"...","y":"..."}`
    /// - RSA: `{"e":"...","kty":"RSA","n":"..."}`
    /// - oct: `{"k":"...","kty":"oct"}`
    /// - OKP: `{"crv":"Ed25519","kty":"OKP","x":"..."}`
    pub fn thumbprint(alloc: std.mem.Allocator, hash_function: ThumbprintHash): JwtResult<[]u8> {
        let pre: std.ArrayList(u8) = .{};
        defer pre.deinit(alloc);

        match (_.algorithm) {
            .EllipticCurve(a) => {
                if (a.curve == .Ed25519) {
                    return JwtResult<[]u8>.fail_kind(.InvalidKeyFormat);
                }
                if (!appendStr(&pre, alloc, "{\"crv\":\"") ||
                    !appendStr(&pre, alloc, a.curve.as_str()) ||
                    !appendStr(&pre, alloc, "\",\"kty\":\"") ||
                    !appendStr(&pre, alloc, a.key_type.as_str()) ||
                    !appendStr(&pre, alloc, "\",\"x\":\"") ||
                    !appendStr(&pre, alloc, a.x) ||
                    !appendStr(&pre, alloc, "\",\"y\":\"") ||
                    !appendStr(&pre, alloc, a.y) ||
                    !appendStr(&pre, alloc, "\"}")) {
                    return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
                }
            },
            .RSA(a) => {
                if (!appendStr(&pre, alloc, "{\"e\":\"") ||
                    !appendStr(&pre, alloc, a.e) ||
                    !appendStr(&pre, alloc, "\",\"kty\":\"") ||
                    !appendStr(&pre, alloc, a.key_type.as_str()) ||
                    !appendStr(&pre, alloc, "\",\"n\":\"") ||
                    !appendStr(&pre, alloc, a.n) ||
                    !appendStr(&pre, alloc, "\"}")) {
                    return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
                }
            },
            .OctetKey(a) => {
                if (!appendStr(&pre, alloc, "{\"k\":\"") ||
                    !appendStr(&pre, alloc, a.value) ||
                    !appendStr(&pre, alloc, "\",\"kty\":\"") ||
                    !appendStr(&pre, alloc, a.key_type.as_str()) ||
                    !appendStr(&pre, alloc, "\"}")) {
                    return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
                }
            },
            .OctetKeyPair(a) => {
                if (a.curve != .Ed25519) {
                    return JwtResult<[]u8>.fail_kind(.InvalidKeyFormat);
                }
                if (!appendStr(&pre, alloc, "{\"crv\":\"") ||
                    !appendStr(&pre, alloc, a.curve.as_str()) ||
                    !appendStr(&pre, alloc, "\",\"kty\":\"") ||
                    !appendStr(&pre, alloc, a.key_type.as_str()) ||
                    !appendStr(&pre, alloc, "\",\"x\":\"") ||
                    !appendStr(&pre, alloc, a.x) ||
                    !appendStr(&pre, alloc, "\"}")) {
                    return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
                }
            },
            .Other(_) => {
                return JwtResult<[]u8>.fail_kind(.UnsupportedAlgorithm);
            },
        }

        const digest_res = compute_thumbprint_digest(alloc, pre.items, hash_function);
        if (digest_res.is_err()) {
            return JwtResult<[]u8>.fail(digest_res.unwrap_err());
        }
        const digest_bytes = digest_res.unwrap();
        defer { unsafe { alloc.free(digest_bytes); } }
        return b64_encode(alloc, digest_bytes);
    }

    /// Parses a `Jwk` from a `JsonValue` object node.
    pub static fn from_json_value(alloc: std.mem.Allocator, val: JsonValue): JwtResult<Jwk> {
        if (val.tag != .object) {
            return JwtResult<Jwk>.fail(JwtError.from_json("expected JSON object for Jwk"));
        }
        let common = CommonParameters.default();
        let kty: string = "";
        let crv: string = "";
        let x_val: string = "";
        let y_val: string = "";
        let n_val: string = "";
        let e_val: string = "";
        let k_val: string = "";

        let i: usize = 0;
        while (i < val.object_val.len) {
            const field = val.object_val[i];
            if (strEql(field.key, "use") && field.value.tag == .string) {
                common.public_key_use = PublicKeyUse.from_str(field.value.string_val);
            } else if (strEql(field.key, "alg") && field.value.tag == .string) {
                common.key_algorithm = KeyAlgorithm.from_str_lossy(field.value.string_val);
            } else if (strEql(field.key, "kid") && field.value.tag == .string) {
                common.key_id = field.value.string_val;
            } else if (strEql(field.key, "x5u") && field.value.tag == .string) {
                common.x509_url = field.value.string_val;
            } else if (strEql(field.key, "x5t") && field.value.tag == .string) {
                common.x509_sha1_fingerprint = field.value.string_val;
            } else if (strEql(field.key, "x5t#S256") && field.value.tag == .string) {
                common.x509_sha256_fingerprint = field.value.string_val;
            } else if (strEql(field.key, "key_ops") && field.value.tag == .array) {
                let ops = unsafe { alloc.alloc(KeyOperations, field.value.array_val.len) } catch {
                    return JwtResult<Jwk>.fail(JwtError.from_json("out of memory parsing key_ops"));
                };
                let k: usize = 0;
                while (k < field.value.array_val.len) {
                    const elem = field.value.array_val[k];
                    if (elem.tag == .string) {
                        ops[k] = KeyOperations.from_str(elem.string_val);
                    } else {
                        ops[k] = .Other("");
                    }
                    k += 1;
                }
                common.key_operations = ops;
            } else if (strEql(field.key, "x5c") && field.value.tag == .array) {
                let certs = unsafe { alloc.alloc(string, field.value.array_val.len) } catch {
                    return JwtResult<Jwk>.fail(JwtError.from_json("out of memory parsing x5c"));
                };
                let k: usize = 0;
                while (k < field.value.array_val.len) {
                    const elem = field.value.array_val[k];
                    if (elem.tag == .string) {
                        certs[k] = elem.string_val;
                    } else {
                        certs[k] = "";
                    }
                    k += 1;
                }
                common.x509_chain = certs;
            } else if (strEql(field.key, "kty") && field.value.tag == .string) {
                kty = field.value.string_val;
            } else if (strEql(field.key, "crv") && field.value.tag == .string) {
                crv = field.value.string_val;
            } else if (strEql(field.key, "x") && field.value.tag == .string) {
                x_val = field.value.string_val;
            } else if (strEql(field.key, "y") && field.value.tag == .string) {
                y_val = field.value.string_val;
            } else if (strEql(field.key, "n") && field.value.tag == .string) {
                n_val = field.value.string_val;
            } else if (strEql(field.key, "e") && field.value.tag == .string) {
                e_val = field.value.string_val;
            } else if (strEql(field.key, "k") && field.value.tag == .string) {
                k_val = field.value.string_val;
            }
            i += 1;
        }

        if (strEql(kty, "RSA")) {
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .RSA(RSAKeyParameters {
                    key_type: .RSA,
                    n: n_val,
                    e: e_val,
                }),
            });
        }
        if (strEql(kty, "EC")) {
            const curve_res = EllipticCurve.from_str(crv);
            if (curve_res.is_err()) {
                return JwtResult<Jwk>.fail(curve_res.unwrap_err());
            }
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .EllipticCurve(EllipticCurveKeyParameters {
                    key_type: .EC,
                    curve: curve_res.unwrap(),
                    x: x_val,
                    y: y_val,
                }),
            });
        }
        if (strEql(kty, "oct")) {
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .OctetKey(OctetKeyParameters {
                    key_type: .Octet,
                    value: k_val,
                }),
            });
        }
        if (strEql(kty, "OKP")) {
            const curve_res = EllipticCurve.from_str(crv);
            if (curve_res.is_err()) {
                return JwtResult<Jwk>.fail(curve_res.unwrap_err());
            }
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .OctetKeyPair(OctetKeyPairParameters {
                    key_type: .OctetKeyPair,
                    curve: curve_res.unwrap(),
                    x: x_val,
                }),
            });
        }

        return JwtResult<Jwk>.ok(Jwk {
            common: common,
            algorithm: .Other(OtherKeyParameters {
                kty: kty,
                fields: &.{},
            }),
        });
    }

    /// Parses a `Jwk` directly from a JSON byte slice.
    pub static fn from_json(alloc: std.mem.Allocator, json_bytes: []const u8): JwtResult<Jwk> {
        const val = JsonParser.parse(alloc, json_bytes) catch {
            return JwtResult<Jwk>.fail(JwtError.from_json("invalid JWK JSON"));
        };
        return Jwk.from_json_value(alloc, val);
    }
}

/// A JSON Web Key Set (`{ "keys": [ ... ] }`) per RFC 7517 Section 5.
///
/// Mirrors `jsonwebtoken::jwk::JwkSet`.
@[Clone, Debug, PartialEq, Eq, Hash]
pub struct JwkSet {
    /// The list of keys in the set.
    pub keys: []const Jwk,

    /// Constructs an empty `JwkSet`.
    pub static fn default(): JwkSet {
        return JwkSet { keys: &.{} };
    }

    /// Find the key in the set that matches the given key id (`kid`), if any.
    pub fn find(kid: string): Jwk? {
        let i: usize = 0;
        while (i < _.keys.len) {
            if (k := _.keys[i].common.key_id) {
                if (strEql(k, kid)) {
                    return _.keys[i];
                }
            }
            i += 1;
        }
        return null;
    }

    /// Parses a `JwkSet` from a JSON string/byte slice containing `{"keys":[...]}`.
    pub static fn from_json(alloc: std.mem.Allocator, json_bytes: []const u8): JwtResult<JwkSet> {
        const root = JsonParser.parse(alloc, json_bytes) catch {
            return JwtResult<JwkSet>.fail(JwtError.from_json("invalid JwkSet JSON"));
        };
        if (root.tag != .object) {
            return JwtResult<JwkSet>.fail(JwtError.from_json("expected JSON object for JwkSet"));
        }
        let i: usize = 0;
        while (i < root.object_val.len) {
            const field = root.object_val[i];
            if (strEql(field.key, "keys") && field.value.tag == .array) {
                const arr = field.value.array_val;
                let parsed_keys = unsafe { alloc.alloc(Jwk, arr.len) } catch {
                    return JwtResult<JwkSet>.fail(JwtError.from_json("out of memory allocating JwkSet"));
                };
                let k: usize = 0;
                while (k < arr.len) {
                    const jwk_res = Jwk.from_json_value(alloc, arr[k]);
                    if (jwk_res.is_err()) {
                        unsafe { alloc.free(parsed_keys); }
                        return JwtResult<JwkSet>.fail(jwk_res.unwrap_err());
                    }
                    parsed_keys[k] = jwk_res.unwrap();
                    k += 1;
                }
                return JwtResult<JwkSet>.ok(JwkSet { keys: parsed_keys });
            }
            i += 1;
        }
        return JwtResult<JwkSet>.fail(JwtError.from_json("missing 'keys' array in JwkSet"));
    }
}

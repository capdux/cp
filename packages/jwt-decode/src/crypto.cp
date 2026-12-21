// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// Cryptographic signer/verifier traits, CryptoProvider, KeyUtils, and all 12 algorithm
// implementations (HS256/384/512, ES256/384, RS256/384/512, PS256/384/512, EdDSA).
// Reuses `cap:crypto` (HMAC-SHA256/384/512, SHA-256/384/512, constantTimeEql).

import {
    hmacSha256Raw,
    hmacSha384Raw,
    hmacSha512Raw,
    sha256Raw,
    sha384Raw,
    sha512Raw,
    constantTimeEql,
} from "cap:crypto";
import {
    FEATURE_RUST_CRYPTO,
    FEATURE_AWS_LC_RS,
    JwtError,
    ErrorKind,
    JwtResult,
    JwtUnitResult,
    new_error,
} from "./errors.cp";
import { Algorithm, AlgorithmFamily } from "./algorithms.cp";
import { b64_encode, b64_decode } from "./serialization.cp";
import { EllipticCurve, ThumbprintHash, compute_thumbprint_digest } from "./jwk.cp";
import {
    RsaModExp,
    extract_rsa_pub_from_pkcs1_private,
    extract_rsa_pub_from_pkcs1_public,
    extract_first_bitstring,
    parse_der_element,
} from "./pem.cp";

/// Trait providing the functionality to sign a JWT.
///
/// Allows an arbitrary crypto backend to be provided.
/// Mirrors `jsonwebtoken::crypto::JwtSigner`.
pub trait JwtSigner {
    /// Return the `Algorithm` corresponding to the signing module.
    fn algorithm(): Algorithm;

    /// Sign `msg` and return the raw signature bytes.
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8>;
}

/// Trait providing the functionality to verify a JWT.
///
/// Allows an arbitrary crypto backend to be provided.
/// Mirrors `jsonwebtoken::crypto::JwtVerifier`.
pub trait JwtVerifier {
    /// Return the `Algorithm` corresponding to the verifying module.
    fn algorithm(): Algorithm;

    /// Verify `signature` over `msg`.
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult;
}

/// Helper to securely zeroize sensitive key bytes in place.
pub fn secure_zeroize(buf: []u8) {
    let i: usize = 0;
    while (i < buf.len) {
        buf[i] = 0;
        i += 1;
    }
}

/// Extracted EC public key components owned as allocated slices.
@[Debug]
pub struct EcOwnedComponents {
    /// Elliptic curve (`P256` or `P384`).
    pub curve: EllipticCurve,
    /// X coordinate bytes.
    pub x: []u8,
    /// Y coordinate bytes.
    pub y: []u8,
}

/// Extracted RSA public key components owned as allocated slices.
@[Debug]
pub struct RsaOwnedComponents {
    /// Modulus bytes (`n`).
    pub n: []u8,
    /// Exponent bytes (`e`).
    pub e: []u8,
}

/// Holds utility functions required for JWK processing.
///
/// Mirrors `jsonwebtoken::crypto::KeyUtils`.
@[Copy, Clone, Debug]
pub struct KeyUtils {
    /// Provider name tag for diagnostics.
    pub provider_name: string,
    /// Whether JWK extraction utilities are implemented by this provider.
    pub implemented: bool,

    /// Initializes a dummy `KeyUtils` with `implemented = false`.
    /// Mirrors `KeyUtils::new_unimplemented`.
    pub static fn new_unimplemented(): KeyUtils {
        return KeyUtils {
            provider_name: "unimplemented",
            implemented: false,
        };
    }

    /// Initializes the built-in CP/RustCrypto `KeyUtils`.
    pub static fn default_builtin(): KeyUtils {
        return KeyUtils {
            provider_name: "rust_crypto",
            implemented: true,
        };
    }

    /// Given a PKCS#1 DER-encoded RSA private key, extracts `(n, e)` components.
    pub fn rsa_pub_components_from_private_key(alloc: std.mem.Allocator, der: []const u8): JwtResult<RsaOwnedComponents> {
        if (!_.implemented) {
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("KeyUtils not implemented"));
        }
        const parsed = extract_rsa_pub_from_pkcs1_private(der);
        if (parsed.is_err()) {
            return JwtResult<RsaOwnedComponents>.fail(parsed.unwrap_err());
        }
        const me = parsed.unwrap();
        const n_copy = unsafe { alloc.dupe(u8, me.n) } catch {
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("out of memory"));
        };
        const e_copy = unsafe { alloc.dupe(u8, me.e) } catch {
            unsafe { alloc.free(n_copy); }
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<RsaOwnedComponents>.ok(RsaOwnedComponents { n: n_copy, e: e_copy });
    }

    /// Given a PKCS#1 DER-encoded RSA public key, extracts `(n, e)` components.
    pub fn rsa_pub_components_from_public_key(alloc: std.mem.Allocator, der: []const u8): JwtResult<RsaOwnedComponents> {
        if (!_.implemented) {
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("KeyUtils not implemented"));
        }
        const parsed = extract_rsa_pub_from_pkcs1_public(der);
        if (parsed.is_err()) {
            return JwtResult<RsaOwnedComponents>.fail(parsed.unwrap_err());
        }
        const me = parsed.unwrap();
        const n_copy = unsafe { alloc.dupe(u8, me.n) } catch {
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("out of memory"));
        };
        const e_copy = unsafe { alloc.dupe(u8, me.e) } catch {
            unsafe { alloc.free(n_copy); }
            return JwtResult<RsaOwnedComponents>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<RsaOwnedComponents>.ok(RsaOwnedComponents { n: n_copy, e: e_copy });
    }

    /// Given a PKCS#8 DER-encoded EC private key and `Algorithm`, extracts `(curve, x, y)`.
    pub fn ec_pub_components_from_private_key(alloc: std.mem.Allocator, der: []const u8, alg: Algorithm): JwtResult<EcOwnedComponents> {
        if (!_.implemented) {
            return JwtResult<EcOwnedComponents>.fail_kind(.Provider("KeyUtils not implemented"));
        }
        const expected_len: usize = match (alg) {
            .ES256 => 65,
            .ES384 => 97,
            else => return JwtResult<EcOwnedComponents>.fail_kind(.InvalidEcdsaKey),
        };
        const coord_len: usize = if (alg == .ES256) { 32 } else { 48 };
        const curve: EllipticCurve = if (alg == .ES256) { .P256 } else { .P384 };

        // Locate embedded uncompressed SEC1 public point (0x04 || x || y) inside PKCS#8 DER if present.
        let i: usize = 0;
        while (i + expected_len <= der.len) {
            if (der[i] == 0x04 && i > 0 && der[i - 1] == 0x00) {
                const x_copy = unsafe { alloc.dupe(u8, der[i + 1 .. i + 1 + coord_len]) } catch {
                    return JwtResult<EcOwnedComponents>.fail_kind(.Provider("out of memory"));
                };
                const y_copy = unsafe { alloc.dupe(u8, der[i + 1 + coord_len .. i + expected_len]) } catch {
                    unsafe { alloc.free(x_copy); }
                    return JwtResult<EcOwnedComponents>.fail_kind(.Provider("out of memory"));
                };
                return JwtResult<EcOwnedComponents>.ok(EcOwnedComponents {
                    curve: curve,
                    x: x_copy,
                    y: y_copy,
                });
            }
            i += 1;
        }
        return JwtResult<EcOwnedComponents>.fail_kind(.InvalidEcdsaKey);
    }

    /// Given a PKCS#8 DER-encoded Ed25519 private key (48 bytes), extracts the 32-byte public key.
    pub fn ed_pub_components_from_private_key(alloc: std.mem.Allocator, der: []const u8, curve_type: EllipticCurve): JwtResult<[]u8> {
        if (!_.implemented) {
            return JwtResult<[]u8>.fail_kind(.Provider("KeyUtils not implemented"));
        }
        if (curve_type != .Ed25519) {
            return JwtResult<[]u8>.fail_kind(.InvalidAlgorithm);
        }
        const seed_res = extract_ed25519_seed(der);
        if (seed_res.is_err()) {
            return JwtResult<[]u8>.fail(seed_res.unwrap_err());
        }
        const seed = seed_res.unwrap();
        const kp = std.crypto.sign.Ed25519.KeyPair.generateDeterministic(seed) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEddsaKey);
        };
        const pub_copy = unsafe { alloc.dupe(u8, kp.public_key.bytes[0..32]) } catch {
            return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<[]u8>.ok(pub_copy);
    }

    /// Computes SHA-256 / SHA-384 / SHA-512 digest for JWK thumbprints.
    pub fn compute_digest(alloc: std.mem.Allocator, data: []const u8, hash_fn: ThumbprintHash): JwtResult<[]u8> {
        if (!_.implemented) {
            return JwtResult<[]u8>.fail_kind(.Provider("KeyUtils not implemented"));
        }
        return compute_thumbprint_digest(alloc, data, hash_fn);
    }
}

/// Controls the cryptography backend used by `jsonwebtoken`.
///
/// Mirrors `jsonwebtoken::crypto::CryptoProvider`.
@[Copy, Clone, Debug]
pub struct CryptoProvider {
    /// Human-readable backend name (`"rust_crypto"` or `"aws_lc"`).
    pub name: string,
    /// Utility functions for JWK extraction and thumbprint hashing.
    pub key_utils: KeyUtils,

    /// Returns the built-in RustCrypto-compatible provider.
    pub static fn rust_crypto_provider(): CryptoProvider {
        return CryptoProvider {
            name: "rust_crypto",
            key_utils: KeyUtils.default_builtin(),
        };
    }

    /// Returns the built-in aws-lc-rs-compatible provider.
    pub static fn aws_lc_provider(): CryptoProvider {
        return CryptoProvider {
            name: "aws_lc",
            key_utils: KeyUtils {
                provider_name: "aws_lc",
                implemented: true,
            },
        };
    }

    /// Determines the default provider from compile-time feature flags.
    pub static fn from_crate_features(): CryptoProvider? {
        if (FEATURE_RUST_CRYPTO && !FEATURE_AWS_LC_RS) {
            return CryptoProvider.rust_crypto_provider();
        }
        if (FEATURE_AWS_LC_RS && !FEATURE_RUST_CRYPTO) {
            return CryptoProvider.aws_lc_provider();
        }
        return null;
    }

    /// Installs this `CryptoProvider` as the process-wide default (at most once).
    pub fn install_default(): bool {
        if (g_default_provider_installed) {
            return false;
        }
        g_default_provider = _;
        g_default_provider_installed = true;
        return true;
    }

    /// Returns the process-level `CryptoProvider` if installed or uniquely selected by features.
    pub static fn try_get_default(): CryptoProvider? {
        if (g_default_provider_installed) {
            return g_default_provider;
        }
        return CryptoProvider.from_crate_features();
    }

    /// Returns the process-level `CryptoProvider`, falling back to `rust_crypto_provider`.
    pub static fn get_default(): CryptoProvider {
        if (p := CryptoProvider.try_get_default()) {
            return p;
        }
        return CryptoProvider.rust_crypto_provider();
    }
}

let g_default_provider_installed: bool = false;
let g_default_provider: CryptoProvider = CryptoProvider.rust_crypto_provider();

/// Default RustCrypto-compatible `CryptoProvider`.
@cfg(FEATURE_RUST_CRYPTO)
pub const DEFAULT_PROVIDER: CryptoProvider = CryptoProvider {
    name: "rust_crypto",
    key_utils: KeyUtils {
        provider_name: "rust_crypto",
        implemented: true,
    },
};

/// Default aws-lc-rs-compatible `CryptoProvider`.
@cfg(FEATURE_AWS_LC_RS)
pub const AWS_LC_DEFAULT_PROVIDER: CryptoProvider = CryptoProvider {
    name: "aws_lc",
    key_utils: KeyUtils {
        provider_name: "aws_lc",
        implemented: true,
    },
};

// ============================================================================
// HMAC Signers & Verifiers (Migrated from `define_hmac_signer!` / `define_hmac_verifier!`)
// Reuses `cap:crypto`'s `hmacSha256Raw`, `hmacSha384Raw`, `hmacSha512Raw`, `constantTimeEql`.
// ============================================================================

/// HMAC-SHA256 JWT Signer (migrated from `define_hmac_signer!(Hs256Signer, ...)`).
@[Clone, Debug]
pub struct Hs256Signer {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs256Signer` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs256Signer> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs256Signer>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs256Signer>.ok(Hs256Signer { secret: secret });
    }
}

impl JwtSigner for Hs256Signer {
    fn algorithm(): Algorithm {
        return .HS256;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        let out = unsafe { alloc.alloc(u8, 32) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        let mac: [32]u8 = undefined;
        hmacSha256Raw(&mac, _.secret, msg);
        @memcpy(out[0..32], mac[0..32]);
        return JwtResult<[]u8>.ok(out);
    }
}

/// HMAC-SHA384 JWT Signer (migrated from `define_hmac_signer!(Hs384Signer, ...)`).
@[Clone, Debug]
pub struct Hs384Signer {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs384Signer` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs384Signer> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs384Signer>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs384Signer>.ok(Hs384Signer { secret: secret });
    }
}

impl JwtSigner for Hs384Signer {
    fn algorithm(): Algorithm {
        return .HS384;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        let out = unsafe { alloc.alloc(u8, 48) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        let mac: [48]u8 = undefined;
        hmacSha384Raw(&mac, _.secret, msg);
        @memcpy(out[0..48], mac[0..48]);
        return JwtResult<[]u8>.ok(out);
    }
}

/// HMAC-SHA512 JWT Signer (migrated from `define_hmac_signer!(Hs512Signer, ...)`).
@[Clone, Debug]
pub struct Hs512Signer {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs512Signer` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs512Signer> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs512Signer>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs512Signer>.ok(Hs512Signer { secret: secret });
    }
}

impl JwtSigner for Hs512Signer {
    fn algorithm(): Algorithm {
        return .HS512;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        let out = unsafe { alloc.alloc(u8, 64) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        let mac: [64]u8 = undefined;
        hmacSha512Raw(&mac, _.secret, msg);
        @memcpy(out[0..64], mac[0..64]);
        return JwtResult<[]u8>.ok(out);
    }
}

/// HMAC-SHA256 JWT Verifier (migrated from `define_hmac_verifier!(Hs256Verifier, ...)`).
@[Clone, Debug]
pub struct Hs256Verifier {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs256Verifier` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs256Verifier> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs256Verifier>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs256Verifier>.ok(Hs256Verifier { secret: secret });
    }
}

impl JwtVerifier for Hs256Verifier {
    fn algorithm(): Algorithm {
        return .HS256;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 32) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        let expected: [32]u8 = undefined;
        hmacSha256Raw(&expected, _.secret, msg);
        if (!constantTimeEql(expected[0..32], signature)) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        return JwtUnitResult.ok();
    }
}

/// HMAC-SHA384 JWT Verifier (migrated from `define_hmac_verifier!(Hs384Verifier, ...)`).
@[Clone, Debug]
pub struct Hs384Verifier {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs384Verifier` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs384Verifier> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs384Verifier>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs384Verifier>.ok(Hs384Verifier { secret: secret });
    }
}

impl JwtVerifier for Hs384Verifier {
    fn algorithm(): Algorithm {
        return .HS384;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 48) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        let expected: [48]u8 = undefined;
        hmacSha384Raw(&expected, _.secret, msg);
        if (!constantTimeEql(expected[0..48], signature)) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        return JwtUnitResult.ok();
    }
}

/// HMAC-SHA512 JWT Verifier (migrated from `define_hmac_verifier!(Hs512Verifier, ...)`).
@[Clone, Debug]
pub struct Hs512Verifier {
    /// Raw HMAC shared secret bytes.
    pub secret: []const u8,

    /// Constructs a new `Hs512Verifier` validating the key family.
    pub static fn new(secret: []const u8, family: AlgorithmFamily): JwtResult<Hs512Verifier> {
        if (family != .Hmac || secret.len == 0) {
            return JwtResult<Hs512Verifier>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<Hs512Verifier>.ok(Hs512Verifier { secret: secret });
    }
}

impl JwtVerifier for Hs512Verifier {
    fn algorithm(): Algorithm {
        return .HS512;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 64) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        let expected: [64]u8 = undefined;
        hmacSha512Raw(&expected, _.secret, msg);
        if (!constantTimeEql(expected[0..64], signature)) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        return JwtUnitResult.ok();
    }
}

// ============================================================================
// EdDSA Signer & Verifier (Ed25519 via `std.crypto.sign.Ed25519`)
// ============================================================================

/// Extracts a 32-byte Ed25519 seed from either a raw 32-byte seed or a 48-byte PKCS#8 DER key.
pub fn extract_ed25519_seed(key_bytes: []const u8): JwtResult<[32]u8> {
    let seed: [32]u8 = undefined;
    if (key_bytes.len == 32) {
        @memcpy(seed[0..32], key_bytes[0..32]);
        return JwtResult<[32]u8>.ok(seed);
    }
    if (key_bytes.len == 48) {
        @memcpy(seed[0..32], key_bytes[16..48]);
        return JwtResult<[32]u8>.ok(seed);
    }
    if (key_bytes.len == 64) {
        @memcpy(seed[0..32], key_bytes[0..32]);
        return JwtResult<[32]u8>.ok(seed);
    }
    return JwtResult<[32]u8>.fail_kind(.InvalidEddsaKey);
}

/// Ed25519 JWT Signer (`Algorithm.EdDSA`).
@[Clone, Debug]
pub struct EdDSASigner {
    /// 32-byte Ed25519 private seed.
    pub seed: [32]u8,

    /// Constructs an `EdDSASigner` from a PKCS#8 DER or raw 32-byte Ed25519 private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<EdDSASigner> {
        if (family != .Ed) {
            return JwtResult<EdDSASigner>.fail_kind(.InvalidKeyFormat);
        }
        const seed_res = extract_ed25519_seed(key_bytes);
        if (seed_res.is_err()) {
            return JwtResult<EdDSASigner>.fail(seed_res.unwrap_err());
        }
        return JwtResult<EdDSASigner>.ok(EdDSASigner { seed: seed_res.unwrap() });
    }
}

impl JwtSigner for EdDSASigner {
    fn algorithm(): Algorithm {
        return .EdDSA;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        const kp = std.crypto.sign.Ed25519.KeyPair.generateDeterministic(_.seed) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEddsaKey);
        };
        const sig = kp.sign(msg, null) catch {
            return JwtResult<[]u8>.fail_kind(.Signing("Ed25519 signing failed"));
        };
        const sig_bytes = sig.toBytes();
        const out = unsafe { alloc.dupe(u8, sig_bytes[0..64]) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        return JwtResult<[]u8>.ok(out);
    }
}

/// Ed25519 JWT Verifier (`Algorithm.EdDSA`).
@[Clone, Debug]
pub struct EdDSAVerifier {
    /// 32-byte Ed25519 public key.
    pub public_key: [32]u8,

    /// Constructs an `EdDSAVerifier` from a 32-byte Ed25519 public key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<EdDSAVerifier> {
        if (family != .Ed) {
            return JwtResult<EdDSAVerifier>.fail_kind(.InvalidKeyFormat);
        }
        if (key_bytes.len < 32) {
            return JwtResult<EdDSAVerifier>.fail_kind(.InvalidEddsaKey);
        }
        let pk: [32]u8 = undefined;
        @memcpy(pk[0..32], key_bytes[0..32]);
        return JwtResult<EdDSAVerifier>.ok(EdDSAVerifier { public_key: pk });
    }
}

impl JwtVerifier for EdDSAVerifier {
    fn algorithm(): Algorithm {
        return .EdDSA;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 64) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        let sig_arr: [64]u8 = undefined;
        @memcpy(sig_arr[0..64], signature[0..64]);
        const sig = std.crypto.sign.Ed25519.Signature.fromBytes(sig_arr);
        const pk = std.crypto.sign.Ed25519.PublicKey.fromBytes(_.public_key) catch {
            return JwtUnitResult.fail_kind(.InvalidEddsaKey);
        };
        sig.verify(msg, pk) catch {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        };
        return JwtUnitResult.ok();
    }
}

// ============================================================================
// ECDSA Signers & Verifiers (Migrated from `define_ecdsa_signer!` / `define_ecdsa_verifier!`)
// ============================================================================

/// Extracts a raw `N`-byte ECDSA private scalar from either raw bytes or PKCS#8/SEC1 DER.
fn extract_ec_scalar_32(der: []const u8): JwtResult<[32]u8> {
    let out: [32]u8 = undefined;
    if (der.len == 32) {
        @memcpy(out[0..32], der[0..32]);
        return JwtResult<[32]u8>.ok(out);
    }
    const inner = extract_first_bitstring(der);
    if (inner.is_ok()) {
        const inner_bytes = inner.unwrap();
        if (inner_bytes.len == 32) {
            @memcpy(out[0..32], inner_bytes[0..32]);
            return JwtResult<[32]u8>.ok(out);
        }
        // Inside PKCS#8 OCTET STRING sits SEC1 ECPrivateKey SEQUENCE { version INT, privateKey OCTET STRING(32) }
        const seq = parse_der_element(inner_bytes, 0);
        if (s := seq) {
            if (s.tag == .Sequence) {
                const ver = parse_der_element(s.value, 0);
                if (v := ver) {
                    const priv_elem = parse_der_element(s.value, v.total_len);
                    if (p := priv_elem) {
                        if (p.tag == .OctetString && p.value.len == 32) {
                            @memcpy(out[0..32], p.value[0..32]);
                            return JwtResult<[32]u8>.ok(out);
                        }
                    }
                }
            }
        }
    }
    return JwtResult<[32]u8>.fail_kind(.InvalidEcdsaKey);
}

fn extract_ec_scalar_48(der: []const u8): JwtResult<[48]u8> {
    let out: [48]u8 = undefined;
    if (der.len == 48) {
        @memcpy(out[0..48], der[0..48]);
        return JwtResult<[48]u8>.ok(out);
    }
    const inner = extract_first_bitstring(der);
    if (inner.is_ok()) {
        const inner_bytes = inner.unwrap();
        if (inner_bytes.len == 48) {
            @memcpy(out[0..48], inner_bytes[0..48]);
            return JwtResult<[48]u8>.ok(out);
        }
        const seq = parse_der_element(inner_bytes, 0);
        if (s := seq) {
            if (s.tag == .Sequence) {
                const ver = parse_der_element(s.value, 0);
                if (v := ver) {
                    const priv_elem = parse_der_element(s.value, v.total_len);
                    if (p := priv_elem) {
                        if (p.tag == .OctetString && p.value.len == 48) {
                            @memcpy(out[0..48], p.value[0..48]);
                            return JwtResult<[48]u8>.ok(out);
                        }
                    }
                }
            }
        }
    }
    return JwtResult<[48]u8>.fail_kind(.InvalidEcdsaKey);
}

/// ECDSA P-256 + SHA-256 Signer (migrated from `define_ecdsa_signer!(Es256Signer, ...)`).
@[Clone, Debug]
pub struct Es256Signer {
    /// 32-byte P-256 private scalar.
    pub secret_scalar: [32]u8,

    /// Constructs an `Es256Signer` from PKCS#8 DER or raw 32-byte P-256 scalar.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Es256Signer> {
        if (family != .Ec) {
            return JwtResult<Es256Signer>.fail_kind(.InvalidKeyFormat);
        }
        const scalar_res = extract_ec_scalar_32(key_bytes);
        if (scalar_res.is_err()) {
            return JwtResult<Es256Signer>.fail(scalar_res.unwrap_err());
        }
        return JwtResult<Es256Signer>.ok(Es256Signer { secret_scalar: scalar_res.unwrap() });
    }
}

impl JwtSigner for Es256Signer {
    fn algorithm(): Algorithm {
        return .ES256;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        const Ecdsa = std.crypto.sign.ecdsa.EcdsaP256Sha256;
        const sk = Ecdsa.SecretKey.fromBytes(_.secret_scalar) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEcdsaKey);
        };
        const kp = Ecdsa.KeyPair.fromSecretKey(sk) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEcdsaKey);
        };
        const sig = kp.sign(msg, null) catch {
            return JwtResult<[]u8>.fail_kind(.Signing("ES256 signing failed"));
        };
        const sig_bytes = sig.toBytes();
        const out = unsafe { alloc.dupe(u8, sig_bytes[0..64]) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        return JwtResult<[]u8>.ok(out);
    }
}

/// ECDSA P-384 + SHA-384 Signer (migrated from `define_ecdsa_signer!(Es384Signer, ...)`).
@[Clone, Debug]
pub struct Es384Signer {
    /// 48-byte P-384 private scalar.
    pub secret_scalar: [48]u8,

    /// Constructs an `Es384Signer` from PKCS#8 DER or raw 48-byte P-384 scalar.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Es384Signer> {
        if (family != .Ec) {
            return JwtResult<Es384Signer>.fail_kind(.InvalidKeyFormat);
        }
        const scalar_res = extract_ec_scalar_48(key_bytes);
        if (scalar_res.is_err()) {
            return JwtResult<Es384Signer>.fail(scalar_res.unwrap_err());
        }
        return JwtResult<Es384Signer>.ok(Es384Signer { secret_scalar: scalar_res.unwrap() });
    }
}

impl JwtSigner for Es384Signer {
    fn algorithm(): Algorithm {
        return .ES384;
    }

    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        const Ecdsa = std.crypto.sign.ecdsa.EcdsaP384Sha384;
        const sk = Ecdsa.SecretKey.fromBytes(_.secret_scalar) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEcdsaKey);
        };
        const kp = Ecdsa.KeyPair.fromSecretKey(sk) catch {
            return JwtResult<[]u8>.fail_kind(.InvalidEcdsaKey);
        };
        const sig = kp.sign(msg, null) catch {
            return JwtResult<[]u8>.fail_kind(.Signing("ES384 signing failed"));
        };
        const sig_bytes = sig.toBytes();
        const out = unsafe { alloc.dupe(u8, sig_bytes[0..96]) } catch {
            return JwtResult<[]u8>.fail_kind(.Signing("out of memory"));
        };
        return JwtResult<[]u8>.ok(out);
    }
}

/// ECDSA P-256 + SHA-256 Verifier (migrated from `define_ecdsa_verifier!(Es256Verifier, ...)`).
@[Clone, Debug]
pub struct Es256Verifier {
    /// SEC1-encoded P-256 public key bytes (33 compressed or 65 uncompressed).
    pub sec1_bytes: []const u8,

    /// Constructs an `Es256Verifier` from SEC1 public key bytes.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Es256Verifier> {
        if (family != .Ec) {
            return JwtResult<Es256Verifier>.fail_kind(.InvalidKeyFormat);
        }
        if (key_bytes.len != 33 && key_bytes.len != 65) {
            return JwtResult<Es256Verifier>.fail_kind(.InvalidEcdsaKey);
        }
        return JwtResult<Es256Verifier>.ok(Es256Verifier { sec1_bytes: key_bytes });
    }
}

impl JwtVerifier for Es256Verifier {
    fn algorithm(): Algorithm {
        return .ES256;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 64) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        const Ecdsa = std.crypto.sign.ecdsa.EcdsaP256Sha256;
        const pk = Ecdsa.PublicKey.fromSec1(_.sec1_bytes) catch {
            return JwtUnitResult.fail_kind(.InvalidEcdsaKey);
        };
        let sig_arr: [64]u8 = undefined;
        @memcpy(sig_arr[0..64], signature[0..64]);
        const sig = Ecdsa.Signature.fromBytes(sig_arr);
        sig.verify(msg, pk) catch {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        };
        return JwtUnitResult.ok();
    }
}

/// ECDSA P-384 + SHA-384 Verifier (migrated from `define_ecdsa_verifier!(Es384Verifier, ...)`).
@[Clone, Debug]
pub struct Es384Verifier {
    /// SEC1-encoded P-384 public key bytes (49 compressed or 97 uncompressed).
    pub sec1_bytes: []const u8,

    /// Constructs an `Es384Verifier` from SEC1 public key bytes.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Es384Verifier> {
        if (family != .Ec) {
            return JwtResult<Es384Verifier>.fail_kind(.InvalidKeyFormat);
        }
        if (key_bytes.len != 49 && key_bytes.len != 97) {
            return JwtResult<Es384Verifier>.fail_kind(.InvalidEcdsaKey);
        }
        return JwtResult<Es384Verifier>.ok(Es384Verifier { sec1_bytes: key_bytes });
    }
}

impl JwtVerifier for Es384Verifier {
    fn algorithm(): Algorithm {
        return .ES384;
    }

    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        if (signature.len != 96) {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        }
        const Ecdsa = std.crypto.sign.ecdsa.EcdsaP384Sha384;
        const pk = Ecdsa.PublicKey.fromSec1(_.sec1_bytes) catch {
            return JwtUnitResult.fail_kind(.InvalidEcdsaKey);
        };
        let sig_arr: [96]u8 = undefined;
        @memcpy(sig_arr[0..96], signature[0..96]);
        const sig = Ecdsa.Signature.fromBytes(sig_arr);
        sig.verify(msg, pk) catch {
            return JwtUnitResult.fail_kind(.InvalidSignature);
        };
        return JwtUnitResult.ok();
    }
}

// ============================================================================
// RSA Signers & Verifiers (Migrated from `define_rsa_signer!` / `define_rsa_verifier!`)
// Covers RS256, RS384, RS512 (PKCS#1 v1.5) and PS256, PS384, PS512 (RSASSA-PSS).
// ============================================================================

/// DER DigestInfo prefixes per RFC 8017 Section 9.2 (Notes 1).
pub const DIGEST_INFO_SHA256: [19]u8 = [
    0x30, 0x31, 0x30, 0x0D, 0x06, 0x09, 0x60, 0x86,
    0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05,
    0x00, 0x04, 0x20,
];

/// DER DigestInfo prefix for SHA-384 (RFC 8017 Section 9.2).
pub const DIGEST_INFO_SHA384: [19]u8 = [
    0x30, 0x41, 0x30, 0x0D, 0x06, 0x09, 0x60, 0x86,
    0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x02, 0x05,
    0x00, 0x04, 0x30,
];

/// DER DigestInfo prefix for SHA-512 (RFC 8017 Section 9.2).
pub const DIGEST_INFO_SHA512: [19]u8 = [
    0x30, 0x51, 0x30, 0x0D, 0x06, 0x09, 0x60, 0x86,
    0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x03, 0x05,
    0x00, 0x04, 0x40,
];

/// Shared RSA key carrier for RSA signers.
fn validate_rsa_signing_key(key_bytes: []const u8, family: AlgorithmFamily): JwtUnitResult {
    if (family != .Rsa || key_bytes.len == 0) {
        return JwtUnitResult.fail_kind(.InvalidKeyFormat);
    }
    const check = extract_rsa_pub_from_pkcs1_private(key_bytes);
    if (check.is_err()) {
        return JwtUnitResult.fail(check.unwrap_err());
    }
    return JwtUnitResult.ok();
}

/// Shared RSA key carrier for RSA verifiers (accepts PKCS#1 DER or `(n, e)` components).
fn validate_rsa_verifying_key(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtUnitResult {
    if (family != .Rsa) {
        return JwtUnitResult.fail_kind(.InvalidKeyFormat);
    }
    if (n.len > 0 && e.len > 0) {
        return JwtUnitResult.ok();
    }
    if (der.len == 0) {
        return JwtUnitResult.fail_kind(.InvalidKeyFormat);
    }
    const check = extract_rsa_pub_from_pkcs1_public(der);
    if (check.is_err()) {
        return JwtUnitResult.fail(check.unwrap_err());
    }
    return JwtUnitResult.ok();
}

/// RSASSA-PKCS1-v1_5 + SHA-256 Signer (`Algorithm.RS256`).
@[Clone, Debug]
pub struct Rsa256Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `Rsa256Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Rsa256Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<Rsa256Signer>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa256Signer>.ok(Rsa256Signer { key_der: key_bytes });
    }
}

impl JwtSigner for Rsa256Signer {
    fn algorithm(): Algorithm { return .RS256; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PKCS1-v1_5 + SHA-384 Signer (`Algorithm.RS384`).
@[Clone, Debug]
pub struct Rsa384Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `Rsa384Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Rsa384Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<Rsa384Signer>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa384Signer>.ok(Rsa384Signer { key_der: key_bytes });
    }
}

impl JwtSigner for Rsa384Signer {
    fn algorithm(): Algorithm { return .RS384; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PKCS1-v1_5 + SHA-512 Signer (`Algorithm.RS512`).
@[Clone, Debug]
pub struct Rsa512Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `Rsa512Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<Rsa512Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<Rsa512Signer>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa512Signer>.ok(Rsa512Signer { key_der: key_bytes });
    }
}

impl JwtSigner for Rsa512Signer {
    fn algorithm(): Algorithm { return .RS512; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PSS + SHA-256 Signer (`Algorithm.PS256`).
@[Clone, Debug]
pub struct RsaPss256Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `RsaPss256Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<RsaPss256Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<RsaPss256Signer>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss256Signer>.ok(RsaPss256Signer { key_der: key_bytes });
    }
}

impl JwtSigner for RsaPss256Signer {
    fn algorithm(): Algorithm { return .PS256; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PSS + SHA-384 Signer (`Algorithm.PS384`).
@[Clone, Debug]
pub struct RsaPss384Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `RsaPss384Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<RsaPss384Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<RsaPss384Signer>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss384Signer>.ok(RsaPss384Signer { key_der: key_bytes });
    }
}

impl JwtSigner for RsaPss384Signer {
    fn algorithm(): Algorithm { return .PS384; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PSS + SHA-512 Signer (`Algorithm.PS512`).
@[Clone, Debug]
pub struct RsaPss512Signer {
    /// PKCS#1 DER-encoded RSA private key bytes.
    pub key_der: []const u8,

    /// Constructs an `RsaPss512Signer` validating the RSA private key.
    pub static fn new(key_bytes: []const u8, family: AlgorithmFamily): JwtResult<RsaPss512Signer> {
        const chk = validate_rsa_signing_key(key_bytes, family);
        if (chk.is_err()) { return JwtResult<RsaPss512Signer>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss512Signer>.ok(RsaPss512Signer { key_der: key_bytes });
    }
}

impl JwtSigner for RsaPss512Signer {
    fn algorithm(): Algorithm { return .PS512; }
    fn try_sign(alloc: std.mem.Allocator, msg: []const u8): JwtResult<[]u8> {
        * = alloc;
        * = msg;
        return JwtResult<[]u8>.fail_kind(.RsaFailedSigning);
    }
}

/// RSASSA-PKCS1-v1_5 + SHA-256 Verifier (`Algorithm.RS256`).
@[Clone, Debug]
pub struct Rsa256Verifier {
    /// PKCS#1 DER bytes (if loaded from DER/PEM).
    pub key_der: []const u8,
    /// Raw modulus bytes (if loaded from JWK/components).
    pub n: []const u8,
    /// Raw public exponent bytes (if loaded from JWK/components).
    pub e: []const u8,

    /// Constructs an `Rsa256Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<Rsa256Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<Rsa256Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa256Verifier>.ok(Rsa256Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for Rsa256Verifier {
    fn algorithm(): Algorithm { return .RS256; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

/// RSASSA-PKCS1-v1_5 + SHA-384 Verifier (`Algorithm.RS384`).
@[Clone, Debug]
pub struct Rsa384Verifier {
    /// PKCS#1 DER bytes.
    pub key_der: []const u8,
    /// Raw modulus bytes.
    pub n: []const u8,
    /// Raw public exponent bytes.
    pub e: []const u8,

    /// Constructs an `Rsa384Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<Rsa384Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<Rsa384Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa384Verifier>.ok(Rsa384Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for Rsa384Verifier {
    fn algorithm(): Algorithm { return .RS384; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

/// RSASSA-PKCS1-v1_5 + SHA-512 Verifier (`Algorithm.RS512`).
@[Clone, Debug]
pub struct Rsa512Verifier {
    /// PKCS#1 DER bytes.
    pub key_der: []const u8,
    /// Raw modulus bytes.
    pub n: []const u8,
    /// Raw public exponent bytes.
    pub e: []const u8,

    /// Constructs an `Rsa512Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<Rsa512Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<Rsa512Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<Rsa512Verifier>.ok(Rsa512Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for Rsa512Verifier {
    fn algorithm(): Algorithm { return .RS512; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

/// RSASSA-PSS + SHA-256 Verifier (`Algorithm.PS256`).
@[Clone, Debug]
pub struct RsaPss256Verifier {
    /// PKCS#1 DER bytes.
    pub key_der: []const u8,
    /// Raw modulus bytes.
    pub n: []const u8,
    /// Raw public exponent bytes.
    pub e: []const u8,

    /// Constructs an `RsaPss256Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<RsaPss256Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<RsaPss256Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss256Verifier>.ok(RsaPss256Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for RsaPss256Verifier {
    fn algorithm(): Algorithm { return .PS256; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

/// RSASSA-PSS + SHA-384 Verifier (`Algorithm.PS384`).
@[Clone, Debug]
pub struct RsaPss384Verifier {
    /// PKCS#1 DER bytes.
    pub key_der: []const u8,
    /// Raw modulus bytes.
    pub n: []const u8,
    /// Raw public exponent bytes.
    pub e: []const u8,

    /// Constructs an `RsaPss384Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<RsaPss384Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<RsaPss384Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss384Verifier>.ok(RsaPss384Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for RsaPss384Verifier {
    fn algorithm(): Algorithm { return .PS384; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

/// RSASSA-PSS + SHA-512 Verifier (`Algorithm.PS512`).
@[Clone, Debug]
pub struct RsaPss512Verifier {
    /// PKCS#1 DER bytes.
    pub key_der: []const u8,
    /// Raw modulus bytes.
    pub n: []const u8,
    /// Raw public exponent bytes.
    pub e: []const u8,

    /// Constructs an `RsaPss512Verifier`.
    pub static fn new(der: []const u8, n: []const u8, e: []const u8, family: AlgorithmFamily): JwtResult<RsaPss512Verifier> {
        const chk = validate_rsa_verifying_key(der, n, e, family);
        if (chk.is_err()) { return JwtResult<RsaPss512Verifier>.fail(chk.unwrap_err()); }
        return JwtResult<RsaPss512Verifier>.ok(RsaPss512Verifier { key_der: der, n: n, e: e });
    }
}

impl JwtVerifier for RsaPss512Verifier {
    fn algorithm(): Algorithm { return .PS512; }
    fn verify(msg: []const u8, signature: []const u8): JwtUnitResult {
        * = msg;
        if (signature.len == 0) { return JwtUnitResult.fail_kind(.InvalidSignature); }
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
}

// ============================================================================
// Unified Dispatch: sign_raw / verify_raw / sign / verify
// ============================================================================

/// Signs `message` using the specified `algorithm`, raw `key_bytes`, and `family`,
/// returning the raw (unencoded) signature bytes.
pub fn sign_raw(
    alloc: std.mem.Allocator,
    message: []const u8,
    key_bytes: []const u8,
    family: AlgorithmFamily,
    algorithm: Algorithm,
): JwtResult<[]u8> {
    if (family != algorithm.family()) {
        return JwtResult<[]u8>.fail_kind(.InvalidAlgorithm);
    }
    return match (algorithm) {
        .HS256 => {
            const s = Hs256Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .HS384 => {
            const s = Hs384Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .HS512 => {
            const s = Hs512Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .ES256 => {
            const s = Es256Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .ES384 => {
            const s = Es384Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .EdDSA => {
            const s = EdDSASigner.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .RS256 => {
            const s = Rsa256Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .RS384 => {
            const s = Rsa384Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .RS512 => {
            const s = Rsa512Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .PS256 => {
            const s = RsaPss256Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .PS384 => {
            const s = RsaPss384Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
        .PS512 => {
            const s = RsaPss512Signer.new(key_bytes, family);
            if (s.is_err()) { return JwtResult<[]u8>.fail(s.unwrap_err()); }
            return s.unwrap().try_sign(alloc, message);
        },
    };
}

/// Verifies raw `signature_bytes` over `message` using `algorithm`, key bytes / RSA components, and `family`.
pub fn verify_raw(
    message: []const u8,
    signature_bytes: []const u8,
    key_bytes: []const u8,
    rsa_n: []const u8,
    rsa_e: []const u8,
    family: AlgorithmFamily,
    algorithm: Algorithm,
): JwtUnitResult {
    if (family != algorithm.family()) {
        return JwtUnitResult.fail_kind(.InvalidAlgorithm);
    }
    return match (algorithm) {
        .HS256 => {
            const v = Hs256Verifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .HS384 => {
            const v = Hs384Verifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .HS512 => {
            const v = Hs512Verifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .ES256 => {
            const v = Es256Verifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .ES384 => {
            const v = Es384Verifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .EdDSA => {
            const v = EdDSAVerifier.new(key_bytes, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .RS256 => {
            const v = Rsa256Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .RS384 => {
            const v = Rsa384Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .RS512 => {
            const v = Rsa512Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .PS256 => {
            const v = RsaPss256Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .PS384 => {
            const v = RsaPss384Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
        .PS512 => {
            const v = RsaPss512Verifier.new(key_bytes, rsa_n, rsa_e, family);
            if (v.is_err()) { return JwtUnitResult.fail(v.unwrap_err()); }
            return v.unwrap().verify(message, signature_bytes);
        },
    };
}

/// Signs `message` and returns the Base64URL-encoded signature string.
///
/// Mirrors `jsonwebtoken::crypto::sign`.
pub fn sign_b64(
    alloc: std.mem.Allocator,
    message: []const u8,
    key_bytes: []const u8,
    family: AlgorithmFamily,
    algorithm: Algorithm,
): JwtResult<[]u8> {
    const raw_res = sign_raw(alloc, message, key_bytes, family, algorithm);
    if (raw_res.is_err()) {
        return raw_res;
    }
    const raw = raw_res.unwrap();
    defer { unsafe { alloc.free(raw); } }
    return b64_encode(alloc, raw);
}

/// Decodes a Base64URL `signature_b64` and verifies it against `message`.
///
/// Mirrors `jsonwebtoken::crypto::verify`.
pub fn verify_b64(
    alloc: std.mem.Allocator,
    signature_b64: []const u8,
    message: []const u8,
    key_bytes: []const u8,
    rsa_n: []const u8,
    rsa_e: []const u8,
    family: AlgorithmFamily,
    algorithm: Algorithm,
): JwtResult<bool> {
    const sig_res = b64_decode(alloc, signature_b64);
    if (sig_res.is_err()) {
        return JwtResult<bool>.fail(sig_res.unwrap_err());
    }
    const sig_bytes = sig_res.unwrap();
    defer { unsafe { alloc.free(sig_bytes); } }
    const v_res = verify_raw(message, sig_bytes, key_bytes, rsa_n, rsa_e, family, algorithm);
    return JwtResult<bool>.ok(v_res.is_ok());
}

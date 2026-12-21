// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// DecodingKey, DecodingKeyKind, TokenData, `decode`, `decode_header`, `insecure_decode`,
// `insecure_decode_claims`, `verify_signature_body`, and `expect_two` (migrated from `macro_rules! expect_two!`).

import { JsonValue } from "cap:json";
import { FEATURE_USE_PEM, JwtError, ErrorKind, JwtResult, JwtUnitResult, new_error } from "./errors.cp";
import { Algorithm, AlgorithmFamily } from "./algorithms.cp";
import { Header } from "./header.cp";
import {
    b64_encode,
    b64_decode,
    b64_standard_decode,
    DecodedJwtPartClaims,
} from "./serialization.cp";
import { PemEncodedKey } from "./pem.cp";
import {
    Jwk,
    CommonParameters,
    KeyAlgorithm,
    AlgorithmParameters,
    OctetKeyParameters,
    OctetKeyType,
    RSAKeyParameters,
    RSAKeyType,
    EllipticCurveKeyParameters,
    EllipticCurveKeyType,
    OctetKeyPairParameters,
    OctetKeyPairType,
    EllipticCurve,
    ec_pub_components_from_public_key,
} from "./jwk.cp";
import {
    Validation,
    extract_claims_for_validation,
    validate,
    validate_with_timestamp,
} from "./validation.cp";
import { CryptoProvider, verify_raw, verify_b64, secure_zeroize } from "./crypto.cp";

/// The return type of a successful call to `decode`.
///
/// Mirrors `jsonwebtoken::TokenData<T>`.
@[Clone, Debug]
pub struct TokenData<T> {
    /// The decoded JWT header.
    pub header: Header,
    /// The decoded JWT claims.
    pub claims: T,
}

/// Pair of byte slices returned by `expect_two` when splitting a compact JWT from the right.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct SplitPair {
    /// Segment to the right of the last `.` delimiter.
    pub right: []const u8,
    /// Remainder to the left of the last `.` delimiter.
    pub left: []const u8,
}

/// Splits `input` at the LAST `.` byte (`rsplitn(2, '.')`), returning `InvalidToken`
/// if no `.` delimiter is present.
///
/// Directly migrates Rust `macro_rules! expect_two!` from `jsonwebtoken/src/decoding.rs`.
pub fn expect_two(input: []const u8): JwtResult<SplitPair> {
    if (input.len == 0) {
        return JwtResult<SplitPair>.fail_kind(.InvalidToken);
    }
    let idx: usize = input.len;
    while (idx > 0) {
        idx -= 1;
        if (input[idx] == 46) {
            return JwtResult<SplitPair>.ok(SplitPair {
                right: input[idx + 1 .. input.len],
                left: input[0..idx],
            });
        }
    }
    return JwtResult<SplitPair>.fail_kind(.InvalidToken);
}

/// RSA modulus (`n`) and public exponent (`e`) byte buffers.
@[Debug]
pub struct RsaModulusExponentData {
    /// Modulus bytes (`n`).
    pub n: []u8,
    /// Public exponent bytes (`e`).
    pub e: []u8,
}

/// Different kinds of decoding keys.
///
/// Mirrors `jsonwebtoken::DecodingKeyKind`.
@[Debug]
pub enum DecodingKeyKind {
    /// A raw HMAC secret or DER-encoded public key.
    SecretOrDer([]u8),
    /// RSA public key `(n, e)` components.
    RsaModulusExponent(RsaModulusExponentData),
}

/// All the different kinds of keys we can use to decode and verify a JWT.
/// This key can be re-used so initialize it once for optimal performance.
///
/// Mirrors `jsonwebtoken::DecodingKey`.
@[Debug]
pub struct DecodingKey {
    /// Algorithm family this decoding key belongs to.
    pub key_family: AlgorithmFamily,
    /// Underlying key material representation.
    pub key_kind: DecodingKeyKind,

    /// The algorithm family this key is for.
    pub fn family(): AlgorithmFamily {
        return _.key_family;
    }

    /// The kind of decoding key.
    pub fn kind(): DecodingKeyKind {
        return _.key_kind;
    }

    /// If you're using HMAC with a raw secret, use this.
    pub static fn from_secret(alloc: std.mem.Allocator, secret: []const u8): JwtResult<DecodingKey> {
        if (secret.len == 0) {
            return JwtResult<DecodingKey>.fail_kind(.InvalidKeyFormat);
        }
        const copy = unsafe { alloc.dupe(u8, secret) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Hmac,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// If you're using HMAC with a standard base64-encoded secret, use this.
    pub static fn from_base64_secret(alloc: std.mem.Allocator, secret: []const u8): JwtResult<DecodingKey> {
        const out_res = b64_standard_decode(alloc, secret);
        if (out_res.is_err()) {
            return JwtResult<DecodingKey>.fail(out_res.unwrap_err());
        }
        const out = out_res.unwrap();
        if (out.len == 0) {
            unsafe { alloc.free(out); }
            return JwtResult<DecodingKey>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Hmac,
            key_kind: .SecretOrDer(out),
        });
    }

    /// Load a public RSA key in PEM format (PKCS#1 or PKCS#8).
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_rsa_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<DecodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<DecodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const rsa_res = pem_key.as_rsa_key();
        if (rsa_res.is_err()) {
            return JwtResult<DecodingKey>.fail(rsa_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, rsa_res.unwrap()) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Rsa,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load an RSA public key from Base64URL-encoded `(n, e)` components.
    pub static fn from_rsa_components(alloc: std.mem.Allocator, modulus: []const u8, exponent: []const u8): JwtResult<DecodingKey> {
        const n_res = b64_decode(alloc, modulus);
        if (n_res.is_err()) {
            return JwtResult<DecodingKey>.fail(n_res.unwrap_err());
        }
        const n_bytes = n_res.unwrap();
        const e_res = b64_decode(alloc, exponent);
        if (e_res.is_err()) {
            unsafe { alloc.free(n_bytes); }
            return JwtResult<DecodingKey>.fail(e_res.unwrap_err());
        }
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Rsa,
            key_kind: .RsaModulusExponent(RsaModulusExponentData {
                n: n_bytes,
                e: e_res.unwrap(),
            }),
        });
    }

    /// Load an RSA public key from already-decoded `(n, e)` raw byte slices.
    pub static fn from_rsa_raw_components(alloc: std.mem.Allocator, modulus: []const u8, exponent: []const u8): JwtResult<DecodingKey> {
        const n_copy = unsafe { alloc.dupe(u8, modulus) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        const e_copy = unsafe { alloc.dupe(u8, exponent) } catch {
            unsafe { alloc.free(n_copy); }
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Rsa,
            key_kind: .RsaModulusExponent(RsaModulusExponentData {
                n: n_copy,
                e: e_copy,
            }),
        });
    }

    /// Load an ECDSA public key in PEM format (SubjectPublicKeyInfo).
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_ec_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<DecodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<DecodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const ec_res = pem_key.as_ec_public_key();
        if (ec_res.is_err()) {
            return JwtResult<DecodingKey>.fail(ec_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, ec_res.unwrap()) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ec,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load an ECDSA public key from Base64URL-encoded `(x, y)` coordinates.
    pub static fn from_ec_components(alloc: std.mem.Allocator, x: []const u8, y: []const u8): JwtResult<DecodingKey> {
        const x_res = b64_decode(alloc, x);
        if (x_res.is_err()) {
            return JwtResult<DecodingKey>.fail(x_res.unwrap_err());
        }
        const x_cmp = x_res.unwrap();
        defer { unsafe { alloc.free(x_cmp); } }

        const y_res = b64_decode(alloc, y);
        if (y_res.is_err()) {
            return JwtResult<DecodingKey>.fail(y_res.unwrap_err());
        }
        const y_cmp = y_res.unwrap();
        defer { unsafe { alloc.free(y_cmp); } }

        let public_key = unsafe { alloc.alloc(u8, 1 + x_cmp.len + y_cmp.len) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        public_key[0] = 0x04;
        @memcpy(public_key[1 .. 1 + x_cmp.len], x_cmp);
        @memcpy(public_key[1 + x_cmp.len .. 1 + x_cmp.len + y_cmp.len], y_cmp);

        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ec,
            key_kind: .SecretOrDer(public_key),
        });
    }

    /// Load an EdDSA (Ed25519) public key in PEM format.
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_ed_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<DecodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<DecodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const ed_res = pem_key.as_ed_public_key();
        if (ed_res.is_err()) {
            return JwtResult<DecodingKey>.fail(ed_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, ed_res.unwrap()) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ed,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load a DER-encoded RSA public key directly.
    pub static fn from_rsa_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<DecodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Rsa,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load a DER/SEC1-encoded EC public key directly.
    pub static fn from_ec_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<DecodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ec,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load a raw/DER-encoded Ed25519 public key directly.
    pub static fn from_ed_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<DecodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<DecodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ed,
            key_kind: .SecretOrDer(copy),
        });
    }

    /// Load an Ed25519 public key from the Base64URL-encoded `x` component of a JWK.
    pub static fn from_ed_components(alloc: std.mem.Allocator, x: []const u8): JwtResult<DecodingKey> {
        const x_res = b64_decode(alloc, x);
        if (x_res.is_err()) {
            return JwtResult<DecodingKey>.fail(x_res.unwrap_err());
        }
        return JwtResult<DecodingKey>.ok(DecodingKey {
            key_family: .Ed,
            key_kind: .SecretOrDer(x_res.unwrap()),
        });
    }

    /// Construct a `DecodingKey` from a `Jwk` (mirrors `DecodingKey::from_jwk` & `TryFrom<&Jwk>`).
    pub static fn from_jwk(alloc: std.mem.Allocator, jwk: Jwk): JwtResult<DecodingKey> {
        return match (jwk.algorithm) {
            .RSA(params) => DecodingKey.from_rsa_components(alloc, params.n, params.e),
            .EllipticCurve(params) => DecodingKey.from_ec_components(alloc, params.x, params.y),
            .OctetKeyPair(params) => DecodingKey.from_ed_components(alloc, params.x),
            .OctetKey(params) => {
                const out_res = b64_decode(alloc, params.value);
                if (out_res.is_err()) {
                    return JwtResult<DecodingKey>.fail(out_res.unwrap_err());
                }
                const out = out_res.unwrap();
                if (out.len == 0) {
                    unsafe { alloc.free(out); }
                    return JwtResult<DecodingKey>.fail_kind(.InvalidKeyFormat);
                }
                return JwtResult<DecodingKey>.ok(DecodingKey {
                    key_family: .Hmac,
                    key_kind: .SecretOrDer(out),
                });
            },
            .Other(_) => JwtResult<DecodingKey>.fail_kind(.UnsupportedAlgorithm),
        };
    }

    /// Try to get the key in raw byte format.
    pub fn try_get_as_bytes(): JwtResult<[]const u8> {
        return match (_.key_kind) {
            .SecretOrDer(b) => JwtResult<[]const u8>.ok(b),
            .RsaModulusExponent(_) => JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat),
        };
    }

    /// Securely wipes and frees the key buffer(s).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        match (_.key_kind) {
            .SecretOrDer(b) => {
                if (b.len > 0) {
                    secure_zeroize(b);
                    unsafe { alloc.free(b); }
                }
            },
            .RsaModulusExponent(me) => {
                if (me.n.len > 0) {
                    secure_zeroize(me.n);
                    unsafe { alloc.free(me.n); }
                }
                if (me.e.len > 0) {
                    secure_zeroize(me.e);
                    unsafe { alloc.free(me.e); }
                }
            },
        }
    }
}

/// Verifies a Base64URL `signature` against `message` using `key` and `algorithm`.
///
/// Mirrors `jsonwebtoken::crypto::verify`.
pub fn verify(
    alloc: std.mem.Allocator,
    signature: []const u8,
    message: []const u8,
    key: DecodingKey,
    algorithm: Algorithm,
): JwtResult<bool> {
    let raw_bytes: []const u8 = "";
    let rsa_n: []const u8 = "";
    let rsa_e: []const u8 = "";
    match (key.kind()) {
        .SecretOrDer(b) => { raw_bytes = b; },
        .RsaModulusExponent(me) => {
            rsa_n = me.n;
            rsa_e = me.e;
        },
    }
    return verify_b64(alloc, signature, message, raw_bytes, rsa_n, rsa_e, key.family(), algorithm);
}

/// Core signature verification routine enforcing algorithm allow-lists, family matching,
/// and Base64URL signature decoding before invoking the verifier.
///
/// Mirrors `jsonwebtoken::decoding::verify_signature_body`.
pub fn verify_signature_body(
    alloc: std.mem.Allocator,
    message: []const u8,
    signature: []const u8,
    header: Header,
    key: DecodingKey,
    validation: Validation,
): JwtUnitResult {
    if (validation.algorithms.len == 0) {
        return JwtUnitResult.fail_kind(.MissingAlgorithm);
    }

    let i: usize = 0;
    while (i < validation.algorithms.len) {
        if (key.family() != validation.algorithms[i].family()) {
            return JwtUnitResult.fail_kind(.InvalidAlgorithm);
        }
        i += 1;
    }

    if (!validation.allows_algorithm(header.alg)) {
        return JwtUnitResult.fail_kind(.InvalidAlgorithm);
    }

    const sig_res = b64_decode(alloc, signature);
    if (sig_res.is_err()) {
        return JwtUnitResult.fail(sig_res.unwrap_err());
    }
    const sig_bytes = sig_res.unwrap();
    defer { unsafe { alloc.free(sig_bytes); } }

    let raw_bytes: []const u8 = "";
    let rsa_n: []const u8 = "";
    let rsa_e: []const u8 = "";
    match (key.kind()) {
        .SecretOrDer(b) => { raw_bytes = b; },
        .RsaModulusExponent(me) => {
            rsa_n = me.n;
            rsa_e = me.e;
        },
    }

    const v_res = verify_raw(message, sig_bytes, raw_bytes, rsa_n, rsa_e, key.family(), header.alg);
    if (v_res.is_err()) {
        return JwtUnitResult.fail_kind(.InvalidSignature);
    }
    return JwtUnitResult.ok();
}

/// Decode and validate a JWT into `TokenData<JsonValue>`.
///
/// Mirrors `jsonwebtoken::decode`.
pub fn decode(
    alloc: std.mem.Allocator,
    token: []const u8,
    key: DecodingKey,
    validation: Validation,
): JwtResult<TokenData<JsonValue> > {
    const p1 = expect_two(token);
    if (p1.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(p1.unwrap_err()); }
    const pair1 = p1.unwrap();

    const p2 = expect_two(pair1.left);
    if (p2.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(p2.unwrap_err()); }
    const pair2 = p2.unwrap();

    const header_res = Header.from_encoded(alloc, pair2.left);
    if (header_res.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(header_res.unwrap_err()); }
    const header = header_res.unwrap();

    if (!validation.allows_algorithm(header.alg)) {
        return JwtResult<TokenData<JsonValue> >.fail_kind(.InvalidAlgorithm);
    }

    const sig_chk = verify_signature_body(alloc, pair1.left, pair1.right, header, key, validation);
    if (sig_chk.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(sig_chk.unwrap_err());
    }

    const claims_part_res = DecodedJwtPartClaims.from_jwt_part_claims(alloc, pair2.right);
    if (claims_part_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(claims_part_res.unwrap_err());
    }
    let claims_part = claims_part_res.unwrap();
    defer claims_part.deinit(alloc);

    const claims_val_res = claims_part.deserialize_json(alloc);
    if (claims_val_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(claims_val_res.unwrap_err());
    }
    const claims_val = claims_val_res.unwrap();

    const extracted = extract_claims_for_validation(alloc, claims_val);
    if (extracted.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(extracted.unwrap_err());
    }
    const val_chk = validate(extracted.unwrap(), validation);
    if (val_chk.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(val_chk.unwrap_err());
    }

    return JwtResult<TokenData<JsonValue> >.ok(TokenData<JsonValue> {
        header: header,
        claims: claims_val,
    });
}

/// Decode a JWT with NO VALIDATION.
///
/// DANGER: This performs zero signature verification or claim validation on the JWT.
/// Mirrors `jsonwebtoken::dangerous::insecure_decode`.
pub fn insecure_decode(alloc: std.mem.Allocator, token: []const u8): JwtResult<TokenData<JsonValue> > {
    const p1 = expect_two(token);
    if (p1.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(p1.unwrap_err()); }
    const pair1 = p1.unwrap();

    const p2 = expect_two(pair1.left);
    if (p2.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(p2.unwrap_err()); }
    const pair2 = p2.unwrap();

    const header_res = Header.from_encoded_unchecked(alloc, pair2.left);
    if (header_res.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(header_res.unwrap_err()); }

    const claims_part_res = DecodedJwtPartClaims.from_jwt_part_claims(alloc, pair2.right);
    if (claims_part_res.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(claims_part_res.unwrap_err()); }
    let claims_part = claims_part_res.unwrap();
    defer claims_part.deinit(alloc);

    const claims_res = claims_part.deserialize_json(alloc);
    if (claims_res.is_err()) { return JwtResult<TokenData<JsonValue> >.fail(claims_res.unwrap_err()); }

    return JwtResult<TokenData<JsonValue> >.ok(TokenData<JsonValue> {
        header: header_res.unwrap(),
        claims: claims_res.unwrap(),
    });
}

/// Decode a JWT's claims with NO VALIDATION.
///
/// DANGER: This performs zero signature verification or claim validation on the JWT.
/// Mirrors `jsonwebtoken::dangerous::insecure_decode_claims`.
pub fn insecure_decode_claims(alloc: std.mem.Allocator, token: []const u8): JwtResult<JsonValue> {
    const p1 = expect_two(token);
    if (p1.is_err()) { return JwtResult<JsonValue>.fail(p1.unwrap_err()); }
    const pair1 = p1.unwrap();

    const p2 = expect_two(pair1.left);
    if (p2.is_err()) { return JwtResult<JsonValue>.fail(p2.unwrap_err()); }
    const pair2 = p2.unwrap();

    const claims_part_res = DecodedJwtPartClaims.from_jwt_part_claims(alloc, pair2.right);
    if (claims_part_res.is_err()) { return JwtResult<JsonValue>.fail(claims_part_res.unwrap_err()); }
    let claims_part = claims_part_res.unwrap();
    defer claims_part.deinit(alloc);

    return claims_part.deserialize_json(alloc);
}

/// Decode a JWT without any signature verification/validations and return its `Header`.
///
/// If the token does not have 3 parts separated by `.`, returns `InvalidToken`.
/// Mirrors `jsonwebtoken::decode_header`.
pub fn decode_header(alloc: std.mem.Allocator, token: []const u8): JwtResult<Header> {
    const p1 = expect_two(token);
    if (p1.is_err()) { return JwtResult<Header>.fail(p1.unwrap_err()); }
    const pair1 = p1.unwrap();

    const p2 = expect_two(pair1.left);
    if (p2.is_err()) { return JwtResult<Header>.fail(p2.unwrap_err()); }
    const pair2 = p2.unwrap();

    return Header.from_encoded_unchecked(alloc, pair2.left);
}

/// Create a public `Jwk` from a `DecodingKey` and optional `Algorithm`.
///
/// Mirrors `jsonwebtoken::jwk::Jwk::from_decoding_key`.
pub fn jwk_from_decoding_key(alloc: std.mem.Allocator, key: DecodingKey, alg: Algorithm?): JwtResult<Jwk> {
    const provider = CryptoProvider.get_default();
    let common = CommonParameters.default();
    if (a := alg) {
        common.key_algorithm = KeyAlgorithm.from_algorithm(a);
    }

    return match (key.family()) {
        .Hmac => {
            const raw_res = key.try_get_as_bytes();
            if (raw_res.is_err()) { return JwtResult<Jwk>.fail(raw_res.unwrap_err()); }
            const val_res = b64_encode(alloc, raw_res.unwrap());
            if (val_res.is_err()) { return JwtResult<Jwk>.fail(val_res.unwrap_err()); }
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .OctetKey(OctetKeyParameters {
                    key_type: .Octet,
                    value: val_res.unwrap(),
                }),
            });
        },
        .Rsa => {
            return match (key.kind()) {
                .RsaModulusExponent(me) => {
                    const n_b64 = b64_encode(alloc, me.n);
                    if (n_b64.is_err()) { return JwtResult<Jwk>.fail(n_b64.unwrap_err()); }
                    const e_b64 = b64_encode(alloc, me.e);
                    if (e_b64.is_err()) { return JwtResult<Jwk>.fail(e_b64.unwrap_err()); }
                    return JwtResult<Jwk>.ok(Jwk {
                        common: common,
                        algorithm: .RSA(RSAKeyParameters {
                            key_type: .RSA,
                            n: n_b64.unwrap(),
                            e: e_b64.unwrap(),
                        }),
                    });
                },
                .SecretOrDer(der) => {
                    const comp_res = provider.key_utils.rsa_pub_components_from_public_key(alloc, der);
                    if (comp_res.is_err()) { return JwtResult<Jwk>.fail(comp_res.unwrap_err()); }
                    const comp = comp_res.unwrap();
                    defer { unsafe { alloc.free(comp.n); } }
                    defer { unsafe { alloc.free(comp.e); } }
                    const n_b64 = b64_encode(alloc, comp.n);
                    if (n_b64.is_err()) { return JwtResult<Jwk>.fail(n_b64.unwrap_err()); }
                    const e_b64 = b64_encode(alloc, comp.e);
                    if (e_b64.is_err()) { return JwtResult<Jwk>.fail(e_b64.unwrap_err()); }
                    return JwtResult<Jwk>.ok(Jwk {
                        common: common,
                        algorithm: .RSA(RSAKeyParameters {
                            key_type: .RSA,
                            n: n_b64.unwrap(),
                            e: e_b64.unwrap(),
                        }),
                    });
                },
            };
        },
        .Ec => {
            const raw_res = key.try_get_as_bytes();
            if (raw_res.is_err()) { return JwtResult<Jwk>.fail(raw_res.unwrap_err()); }
            const comp_res = ec_pub_components_from_public_key(raw_res.unwrap());
            if (comp_res.is_err()) { return JwtResult<Jwk>.fail(comp_res.unwrap_err()); }
            const comp = comp_res.unwrap();
            const x_b64 = b64_encode(alloc, comp.x);
            if (x_b64.is_err()) { return JwtResult<Jwk>.fail(x_b64.unwrap_err()); }
            const y_b64 = b64_encode(alloc, comp.y);
            if (y_b64.is_err()) { return JwtResult<Jwk>.fail(y_b64.unwrap_err()); }
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .EllipticCurve(EllipticCurveKeyParameters {
                    key_type: .EC,
                    curve: comp.curve,
                    x: x_b64.unwrap(),
                    y: y_b64.unwrap(),
                }),
            });
        },
        .Ed => {
            const raw_res = key.try_get_as_bytes();
            if (raw_res.is_err()) { return JwtResult<Jwk>.fail(raw_res.unwrap_err()); }
            const pub_bytes = raw_res.unwrap();
            if (pub_bytes.len != 32) {
                return JwtResult<Jwk>.fail_kind(.InvalidEddsaKey);
            }
            const x_b64 = b64_encode(alloc, pub_bytes);
            if (x_b64.is_err()) { return JwtResult<Jwk>.fail(x_b64.unwrap_err()); }
            return JwtResult<Jwk>.ok(Jwk {
                common: common,
                algorithm: .OctetKeyPair(OctetKeyPairParameters {
                    key_type: .OctetKeyPair,
                    curve: .Ed25519,
                    x: x_b64.unwrap(),
                }),
            });
        },
    };
}

// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// EncodingKey (secret / Base64 / URL-safe Base64 / PEM / DER), JWT `encode`, and `Jwk` export.

import { JsonValue, JsonSerializer } from "cap:json";
import { FEATURE_USE_PEM, JwtError, ErrorKind, JwtResult, new_error } from "./errors.cp";
import { Algorithm, AlgorithmFamily } from "./algorithms.cp";
import { Header } from "./header.cp";
import {
    b64_encode,
    b64_encode_part,
    b64_standard_decode,
    b64_urlsafe_decode_any,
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
} from "./jwk.cp";
import { CryptoProvider, sign_raw, sign_b64, secure_zeroize } from "./crypto.cp";

/// A key to encode a JWT with. Can be a secret, a PEM-encoded key or a DER-encoded key.
/// This key can be re-used so make sure you only initialize it once if you can for better performance.
///
/// Mirrors `jsonwebtoken::EncodingKey` (with explicit `zeroize` / `deinit` secret wiping).
@[Debug]
pub struct EncodingKey {
    /// Algorithm family this key belongs to.
    pub key_family: AlgorithmFamily,
    /// Raw secret or DER key bytes (redacted in debug logs, wiped on `deinit`).
    pub content: []u8,

    /// The algorithm family this key is for.
    pub fn family(): AlgorithmFamily {
        return _.key_family;
    }

    /// If you're using an HMAC secret that is not base64, use this.
    pub static fn from_secret(alloc: std.mem.Allocator, secret: []const u8): JwtResult<EncodingKey> {
        if (secret.len == 0) {
            return JwtResult<EncodingKey>.fail_kind(.InvalidKeyFormat);
        }
        const copy = unsafe { alloc.dupe(u8, secret) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Hmac,
            content: copy,
        });
    }

    /// If you have a standard base64-encoded HMAC secret, use this.
    pub static fn from_base64_secret(alloc: std.mem.Allocator, secret: []const u8): JwtResult<EncodingKey> {
        const out_res = b64_standard_decode(alloc, secret);
        if (out_res.is_err()) {
            return JwtResult<EncodingKey>.fail(out_res.unwrap_err());
        }
        const out = out_res.unwrap();
        if (out.len == 0) {
            unsafe { alloc.free(out); }
            return JwtResult<EncodingKey>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Hmac,
            content: out,
        });
    }

    /// For loading web-safe base64 HMAC secrets, e.g. ACME EAB credentials.
    pub static fn from_urlsafe_base64_secret(alloc: std.mem.Allocator, secret: []const u8): JwtResult<EncodingKey> {
        const out_res = b64_urlsafe_decode_any(alloc, secret);
        if (out_res.is_err()) {
            return JwtResult<EncodingKey>.fail(out_res.unwrap_err());
        }
        const out = out_res.unwrap();
        if (out.len == 0) {
            unsafe { alloc.free(out); }
            return JwtResult<EncodingKey>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Hmac,
            content: out,
        });
    }

    /// Load an RSA private key from a PEM file (PKCS#1 or PKCS#8).
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_rsa_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<EncodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<EncodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const rsa_res = pem_key.as_rsa_key();
        if (rsa_res.is_err()) {
            return JwtResult<EncodingKey>.fail(rsa_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, rsa_res.unwrap()) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Rsa,
            content: copy,
        });
    }

    /// Load an ECDSA private key from a PKCS#8 PEM file.
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_ec_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<EncodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<EncodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const ec_res = pem_key.as_ec_private_key();
        if (ec_res.is_err()) {
            return JwtResult<EncodingKey>.fail(ec_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, ec_res.unwrap()) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Ec,
            content: copy,
        });
    }

    /// Load an EdDSA (Ed25519) private key from a PKCS#8 PEM file.
    /// Only available when `FEATURE_USE_PEM` is enabled.
    @cfg(FEATURE_USE_PEM)
    pub static fn from_ed_pem(alloc: std.mem.Allocator, key: []const u8): JwtResult<EncodingKey> {
        const pem_res = PemEncodedKey.new(alloc, key);
        if (pem_res.is_err()) {
            return JwtResult<EncodingKey>.fail(pem_res.unwrap_err());
        }
        let pem_key = pem_res.unwrap();
        defer pem_key.deinit(alloc);
        const ed_res = pem_key.as_ed_private_key();
        if (ed_res.is_err()) {
            return JwtResult<EncodingKey>.fail(ed_res.unwrap_err());
        }
        const copy = unsafe { alloc.dupe(u8, ed_res.unwrap()) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Ed,
            content: copy,
        });
    }

    /// Load a DER-encoded RSA private key directly.
    pub static fn from_rsa_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<EncodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Rsa,
            content: copy,
        });
    }

    /// Load a DER-encoded ECDSA private key directly.
    pub static fn from_ec_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<EncodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Ec,
            content: copy,
        });
    }

    /// Load a DER-encoded EdDSA private key directly.
    pub static fn from_ed_der(alloc: std.mem.Allocator, der: []const u8): JwtResult<EncodingKey> {
        const copy = unsafe { alloc.dupe(u8, der) } catch {
            return JwtResult<EncodingKey>.fail_kind(.Provider("out of memory"));
        };
        return JwtResult<EncodingKey>.ok(EncodingKey {
            key_family: .Ed,
            content: copy,
        });
    }

    /// Get the raw key bytes. Intended for custom `CryptoProvider` implementations.
    pub fn as_bytes(): []const u8 {
        return _.content;
    }

    /// Securely wipes the underlying secret bytes in place.
    pub fn zeroize(*_) {
        secure_zeroize(_.content);
    }

    /// Wipes and frees the internal key buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content.len > 0) {
            secure_zeroize(_.content);
            unsafe { alloc.free(_.content); }
            _.content = _.content[0..0];
        }
    }
}

/// Joins `a`, `'.'`, `b` into a newly allocated byte slice.
pub fn join_dot(alloc: std.mem.Allocator, a: []const u8, b: []const u8): JwtResult<[]u8> {
    let out = unsafe { alloc.alloc(u8, a.len + 1 + b.len) } catch {
        return JwtResult<[]u8>.fail_kind(.Provider("out of memory"));
    };
    @memcpy(out[0..a.len], a);
    out[a.len] = 46;
    @memcpy(out[a.len + 1 .. a.len + 1 + b.len], b);
    return JwtResult<[]u8>.ok(out);
}

/// Sign `message` with `key` and `algorithm`, returning the Base64URL-encoded signature.
///
/// Mirrors `jsonwebtoken::crypto::sign`.
pub fn sign(alloc: std.mem.Allocator, message: []const u8, key: EncodingKey, algorithm: Algorithm): JwtResult<[]u8> {
    return sign_b64(alloc, message, key.as_bytes(), key.family(), algorithm);
}

/// Encode the header and JSON claims bytes, signing the payload using the algorithm from
/// `header` and `key`, returning the compact `header.payload.signature` JWT string.
///
/// Mirrors `jsonwebtoken::encode`.
pub fn encode_json_bytes(
    alloc: std.mem.Allocator,
    header: Header,
    claims_json: []const u8,
    key: EncodingKey,
): JwtResult<[]u8> {
    if (key.family() != header.alg.family()) {
        return JwtResult<[]u8>.fail_kind(.InvalidAlgorithm);
    }

    const enc_header_res = header.to_encoded(alloc);
    if (enc_header_res.is_err()) {
        return enc_header_res;
    }
    const enc_header = enc_header_res.unwrap();
    defer { unsafe { alloc.free(enc_header); } }

    const enc_claims_res = b64_encode(alloc, claims_json);
    if (enc_claims_res.is_err()) {
        return enc_claims_res;
    }
    const enc_claims = enc_claims_res.unwrap();
    defer { unsafe { alloc.free(enc_claims); } }

    const msg_res = join_dot(alloc, enc_header, enc_claims);
    if (msg_res.is_err()) {
        return msg_res;
    }
    const message = msg_res.unwrap();
    defer { unsafe { alloc.free(message); } }

    const sig_res = sign(alloc, message, key, header.alg);
    if (sig_res.is_err()) {
        return sig_res;
    }
    const signature = sig_res.unwrap();
    defer { unsafe { alloc.free(signature); } }

    return join_dot(alloc, message, signature);
}

/// Encode the header and a `JsonValue` claims object into a signed compact JWT string.
///
/// Mirrors `jsonwebtoken::encode`.
pub fn encode(
    alloc: std.mem.Allocator,
    header: Header,
    claims: JsonValue,
    key: EncodingKey,
): JwtResult<[]u8> {
    const claims_json = JsonSerializer.stringify(alloc, claims) catch {
        return JwtResult<[]u8>.fail(JwtError.from_json("failed to serialize JWT claims"));
    };
    defer { unsafe { alloc.free(claims_json); } }
    return encode_json_bytes(alloc, header, claims_json, key);
}

/// Create a public `Jwk` from an `EncodingKey` and `Algorithm`.
///
/// Mirrors `jsonwebtoken::jwk::Jwk::from_encoding_key`.
pub fn jwk_from_encoding_key(alloc: std.mem.Allocator, key: EncodingKey, alg: Algorithm): JwtResult<Jwk> {
    const provider = CryptoProvider.get_default();
    let common = CommonParameters.default();
    common.key_algorithm = KeyAlgorithm.from_algorithm(alg);

    return match (key.family()) {
        .Hmac => {
            const val_res = b64_encode(alloc, key.as_bytes());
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
            const comp_res = provider.key_utils.rsa_pub_components_from_private_key(alloc, key.as_bytes());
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
        .Ec => {
            const comp_res = provider.key_utils.ec_pub_components_from_private_key(alloc, key.as_bytes(), alg);
            if (comp_res.is_err()) { return JwtResult<Jwk>.fail(comp_res.unwrap_err()); }
            const comp = comp_res.unwrap();
            defer { unsafe { alloc.free(comp.x); } }
            defer { unsafe { alloc.free(comp.y); } }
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
            if (key.as_bytes().len != 48 && key.as_bytes().len != 32) {
                return JwtResult<Jwk>.fail_kind(.InvalidEddsaKey);
            }
            const pub_res = provider.key_utils.ed_pub_components_from_private_key(alloc, key.as_bytes(), .Ed25519);
            if (pub_res.is_err()) { return JwtResult<Jwk>.fail(pub_res.unwrap_err()); }
            const pub_bytes = pub_res.unwrap();
            defer { unsafe { alloc.free(pub_bytes); } }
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

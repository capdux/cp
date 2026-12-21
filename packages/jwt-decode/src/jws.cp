// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// JSON Web Signatures (JWS) data type and encode/decode helpers (RFC 7515 Section 3.2).

import { JsonValue, JsonSerializer } from "cap:json";
import { JwtError, ErrorKind, JwtResult, new_error } from "./errors.cp";
import { Header } from "./header.cp";
import { b64_encode, DecodedJwtPartClaims } from "./serialization.cp";
import { Validation, extract_claims_for_validation, validate } from "./validation.cp";
import { EncodingKey, join_dot, sign } from "./encoding.cp";
import { DecodingKey, TokenData, verify_signature_body } from "./decoding.cp";

/// A flattened JSON Web Signature (JWS) structure per RFC 7515 Section 3.2.
///
/// Mirrors `jsonwebtoken::jws::Jws<C>`.
@[Clone, Debug]
pub struct Jws {
    /// The Base64URL-encoded protected header data (RFC 7515 Section 3.2).
    pub protected: []u8,
    /// The Base64URL-encoded payload data (empty string if detached).
    pub payload: []u8,
    /// The Base64URL-encoded signature over `protected + "." + payload`.
    pub signature: []u8,

    /// Releases the owned Base64URL buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.protected.len > 0) {
            unsafe { alloc.free(_.protected); }
            _.protected = _.protected[0..0];
        }
        if (_.payload.len > 0) {
            unsafe { alloc.free(_.payload); }
            _.payload = _.payload[0..0];
        }
        if (_.signature.len > 0) {
            unsafe { alloc.free(_.signature); }
            _.signature = _.signature[0..0];
        }
    }
}

/// Encode the header and optional JSON claims bytes into a signed `Jws` structure.
///
/// Mirrors `jsonwebtoken::jws::encode`.
pub fn jws_encode_json_bytes(
    alloc: std.mem.Allocator,
    header: Header,
    claims_json: ([]const u8)?,
    key: EncodingKey,
): JwtResult<Jws> {
    if (key.family() != header.alg.family()) {
        return JwtResult<Jws>.fail_kind(.InvalidAlgorithm);
    }

    const enc_header_res = header.to_encoded(alloc);
    if (enc_header_res.is_err()) {
        return JwtResult<Jws>.fail(enc_header_res.unwrap_err());
    }
    const encoded_header = enc_header_res.unwrap();

    let encoded_claims: []u8 = undefined;
    if (cj := claims_json) {
        const enc_claims_res = b64_encode(alloc, cj);
        if (enc_claims_res.is_err()) {
            unsafe { alloc.free(encoded_header); }
            return JwtResult<Jws>.fail(enc_claims_res.unwrap_err());
        }
        encoded_claims = enc_claims_res.unwrap();
    } else {
        encoded_claims = unsafe { alloc.alloc(u8, 0) } catch {
            unsafe { alloc.free(encoded_header); }
            return JwtResult<Jws>.fail_kind(.Provider("out of memory"));
        };
    }

    const msg_res = join_dot(alloc, encoded_header, encoded_claims);
    if (msg_res.is_err()) {
        unsafe { alloc.free(encoded_header); }
        unsafe { alloc.free(encoded_claims); }
        return JwtResult<Jws>.fail(msg_res.unwrap_err());
    }
    const message = msg_res.unwrap();
    defer { unsafe { alloc.free(message); } }

    const sig_res = sign(alloc, message, key, header.alg);
    if (sig_res.is_err()) {
        unsafe { alloc.free(encoded_header); }
        unsafe { alloc.free(encoded_claims); }
        return JwtResult<Jws>.fail(sig_res.unwrap_err());
    }

    return JwtResult<Jws>.ok(Jws {
        protected: encoded_header,
        payload: encoded_claims,
        signature: sig_res.unwrap(),
    });
}

/// Encode the header and optional `JsonValue` claims into a signed `Jws` structure.
///
/// Mirrors `jsonwebtoken::jws::encode`.
pub fn jws_encode(
    alloc: std.mem.Allocator,
    header: Header,
    claims: JsonValue?,
    key: EncodingKey,
): JwtResult<Jws> {
    if (c := claims) {
        const claims_json = JsonSerializer.stringify(alloc, c) catch {
            return JwtResult<Jws>.fail(JwtError.from_json("failed to serialize JWS claims"));
        };
        defer { unsafe { alloc.free(claims_json); } }
        return jws_encode_json_bytes(alloc, header, claims_json, key);
    }
    return jws_encode_json_bytes(alloc, header, null, key);
}

/// Validate a received `Jws` and decode it into `TokenData<JsonValue>`.
///
/// Mirrors `jsonwebtoken::jws::decode`.
pub fn jws_decode(
    alloc: std.mem.Allocator,
    jws: Jws,
    key: DecodingKey,
    validation: Validation,
): JwtResult<TokenData<JsonValue> > {
    const header_res = Header.from_encoded(alloc, jws.protected);
    if (header_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(header_res.unwrap_err());
    }
    const header = header_res.unwrap();

    const msg_res = join_dot(alloc, jws.protected, jws.payload);
    if (msg_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(msg_res.unwrap_err());
    }
    const message = msg_res.unwrap();
    defer { unsafe { alloc.free(message); } }

    const sig_chk = verify_signature_body(alloc, message, jws.signature, header, key, validation);
    if (sig_chk.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(sig_chk.unwrap_err());
    }

    const decoded_claims_res = DecodedJwtPartClaims.from_jwt_part_claims(alloc, jws.payload);
    if (decoded_claims_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(decoded_claims_res.unwrap_err());
    }
    let decoded_claims = decoded_claims_res.unwrap();
    defer decoded_claims.deinit(alloc);

    const claims_res = decoded_claims.deserialize_json(alloc);
    if (claims_res.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(claims_res.unwrap_err());
    }
    const claims = claims_res.unwrap();

    const extracted = extract_claims_for_validation(alloc, claims);
    if (extracted.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(extracted.unwrap_err());
    }
    const val_chk = validate(extracted.unwrap(), validation);
    if (val_chk.is_err()) {
        return JwtResult<TokenData<JsonValue> >.fail(val_chk.unwrap_err());
    }

    return JwtResult<TokenData<JsonValue> >.ok(TokenData<JsonValue> {
        header: header,
        claims: claims,
    });
}

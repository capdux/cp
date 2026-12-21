// packages/acme/src/jws.cp
// Pure-CP RFC 7515 Flattened JSON Serialization JWS (ES256),
// RFC 7638 JWK Thumbprint, and RFC 8555 Key Authorization / DNS-01 TXT helpers.

const std = @import("std");
import { EcdsaP256KeyPair, sha256Raw } from "cap:crypto";
import { OwnedBytes } from "cap:col";

pub err JwsError {
    OutOfMemory,
    InvalidKey,
    InvalidInput,
    EncodingFailed,
}

const B64URL_ENCODER = std.base64.url_safe_no_pad.Encoder;

fn isValidBase64UrlToken(token: []const u8): bool {
    if (token.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < token.len) {
        const ch = token[i];
        const is_alpha = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
        const is_digit = ch >= '0' && ch <= '9';
        const is_sym = ch == '-' || ch == '_';
        if (!is_alpha && !is_digit && !is_sym) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn appendJsonEscapedString(out: *OwnedBytes, s: []const u8): JwsError!void {
    out.appendByte('"') catch return JwsError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice("\\\"") catch return JwsError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return JwsError.OutOfMemory;
        } else if (ch == 0x08) {
            out.appendSlice("\\b") catch return JwsError.OutOfMemory;
        } else if (ch == 0x0c) {
            out.appendSlice("\\f") catch return JwsError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return JwsError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return JwsError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return JwsError.OutOfMemory;
        } else if (ch < 0x20) {
            const hex: []const u8 = "0123456789abcdef";
            let esc: [6]u8 = undefined;
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hex[(ch >> 4) & 0x0F];
            esc[5] = hex[ch & 0x0F];
            out.appendSlice(esc[0..]) catch return JwsError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return JwsError.OutOfMemory;
        }
        i += 1;
    }
    out.appendByte('"') catch return JwsError.OutOfMemory;
}

/// Pure RFC 4648 Section 5 Base64URL encoding without '=' padding.
/// Returns an allocator-owned slice that the caller must free.
pub fn base64UrlEncodeAlloc(alloc: std.mem.Allocator, data: []const u8): JwsError![]u8 {
    const enc_len = B64URL_ENCODER.calcSize(data.len);
    const out = unsafe { alloc.alloc(u8, enc_len) } catch return JwsError.OutOfMemory;
    * = B64URL_ENCODER.encode(out, data);
    return out;
}

/// Builds the canonical RFC 7638 lexicographically sorted JWK JSON for an ECDSA P-256 key:
/// `{"crv":"P-256","kty":"EC","x":"<b64url(x)>","y":"<b64url(y)>"}`
pub fn buildP256JwkJson(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair): JwsError![]u8 {
    if (kp.uncompressed_public_key[0] != 0x04) {
        return JwsError.InvalidKey;
    }
    const x_bytes = kp.uncompressed_public_key[1..33];
    const y_bytes = kp.uncompressed_public_key[33..65];

    let x_buf: [43]u8 = undefined;
    let y_buf: [43]u8 = undefined;
    const x_b64 = B64URL_ENCODER.encode(x_buf[0..], x_bytes);
    const y_b64 = B64URL_ENCODER.encode(y_buf[0..], y_bytes);

    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"crv\":\"P-256\",\"kty\":\"EC\",\"x\":\"") catch return JwsError.OutOfMemory;
    out.appendSlice(x_b64) catch return JwsError.OutOfMemory;
    out.appendSlice("\",\"y\":\"") catch return JwsError.OutOfMemory;
    out.appendSlice(y_b64) catch return JwsError.OutOfMemory;
    out.appendSlice("\"}") catch return JwsError.OutOfMemory;

    return out.toOwnedSlice() catch return JwsError.OutOfMemory;
}

/// Computes RFC 7638 SHA-256 JWK Thumbprint (base64url without padding).
pub fn computeJwkThumbprint(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair): JwsError![]u8 {
    const canonical_jwk = buildP256JwkJson(alloc, kp)?;
    defer { unsafe { alloc.free(canonical_jwk); } }

    let digest: [32]u8 = undefined;
    sha256Raw(&digest, canonical_jwk);
    return base64UrlEncodeAlloc(alloc, digest[0..]);
}

/// Computes RFC 8555 Section 8.1 key authorization: `"<token>.<jwk_thumbprint>"`.
pub fn computeKeyAuthorization(alloc: std.mem.Allocator, token: []const u8, kp: EcdsaP256KeyPair): JwsError![]u8 {
    if (!isValidBase64UrlToken(token)) {
        return JwsError.InvalidInput;
    }
    const thumbprint = computeJwkThumbprint(alloc, kp)?;
    defer { unsafe { alloc.free(thumbprint); } }

    let out = OwnedBytes.init(alloc);
    out.reserve(token.len + 1 + thumbprint.len) catch return JwsError.OutOfMemory;
    out.appendSlice(token) catch return JwsError.OutOfMemory;
    out.appendByte('.') catch return JwsError.OutOfMemory;
    out.appendSlice(thumbprint) catch return JwsError.OutOfMemory;
    return out.toOwnedSlice() catch return JwsError.OutOfMemory;
}

/// Computes RFC 8555 Section 8.4 DNS-01 TXT record value:
/// `base64url(SHA-256(key_authorization))`.
pub fn computeDns01TxtValue(alloc: std.mem.Allocator, token: []const u8, kp: EcdsaP256KeyPair): JwsError![]u8 {
    const key_auth = computeKeyAuthorization(alloc, token, kp)?;
    defer { unsafe { alloc.free(key_auth); } }

    let digest: [32]u8 = undefined;
    sha256Raw(&digest, key_auth);
    return base64UrlEncodeAlloc(alloc, digest[0..]);
}

fn signFlattenedJwsWithProtected(
    alloc: std.mem.Allocator,
    kp: EcdsaP256KeyPair,
    protected_json: []const u8,
    payload_json: []const u8,
): JwsError![]u8 {
    const protected_b64 = base64UrlEncodeAlloc(alloc, protected_json)?;
    defer { unsafe { alloc.free(protected_b64); } }

    const payload_b64 = base64UrlEncodeAlloc(alloc, payload_json)?;
    defer { unsafe { alloc.free(payload_b64); } }

    let signing_input = OwnedBytes.init(alloc);
    signing_input.reserve(protected_b64.len + 1 + payload_b64.len) catch return JwsError.OutOfMemory;
    signing_input.appendSlice(protected_b64) catch return JwsError.OutOfMemory;
    signing_input.appendByte('.') catch return JwsError.OutOfMemory;
    signing_input.appendSlice(payload_b64) catch return JwsError.OutOfMemory;

    const sig_raw = kp.sign(signing_input.asSlice());
    let sig_b64_buf: [86]u8 = undefined;
    const sig_b64 = B64URL_ENCODER.encode(sig_b64_buf[0..], sig_raw[0..]);

    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\"protected\":\"") catch return JwsError.OutOfMemory;
    out.appendSlice(protected_b64) catch return JwsError.OutOfMemory;
    out.appendSlice("\",\"payload\":\"") catch return JwsError.OutOfMemory;
    out.appendSlice(payload_b64) catch return JwsError.OutOfMemory;
    out.appendSlice("\",\"signature\":\"") catch return JwsError.OutOfMemory;
    out.appendSlice(sig_b64) catch return JwsError.OutOfMemory;
    out.appendSlice("\"}") catch return JwsError.OutOfMemory;

    return out.toOwnedSlice() catch return JwsError.OutOfMemory;
}

/// Signs an RFC 7515 Flattened JSON Serialization JWS using an embedded `jwk` header
/// (used for ACME `newAccount` and `revokeCert` with certificate key).
/// Pass `payload_json == ""` for RFC 8555 Section 6.3 POST-as-GET.
pub fn signFlattenedJwsWithJwk(
    alloc: std.mem.Allocator,
    kp: EcdsaP256KeyPair,
    url: []const u8,
    nonce: []const u8,
    payload_json: []const u8,
): JwsError![]u8 {
    if (url.len == 0 || nonce.len == 0) {
        return JwsError.InvalidInput;
    }
    const jwk_json = buildP256JwkJson(alloc, kp)?;
    defer { unsafe { alloc.free(jwk_json); } }

    let protected_buf = OwnedBytes.init(alloc);
    protected_buf.appendSlice("{\"alg\":\"ES256\",\"jwk\":") catch return JwsError.OutOfMemory;
    protected_buf.appendSlice(jwk_json) catch return JwsError.OutOfMemory;
    protected_buf.appendSlice(",\"nonce\":") catch return JwsError.OutOfMemory;
    appendJsonEscapedString(&protected_buf, nonce)?;
    protected_buf.appendSlice(",\"url\":") catch return JwsError.OutOfMemory;
    appendJsonEscapedString(&protected_buf, url)?;
    protected_buf.appendByte('}') catch return JwsError.OutOfMemory;

    return signFlattenedJwsWithProtected(alloc, kp, protected_buf.asSlice(), payload_json);
}

/// Signs an RFC 7515 Flattened JSON Serialization JWS using an ACME account `kid` header.
/// Pass `payload_json == ""` for RFC 8555 Section 6.3 POST-as-GET.
pub fn signFlattenedJwsWithKid(
    alloc: std.mem.Allocator,
    kp: EcdsaP256KeyPair,
    kid: []const u8,
    url: []const u8,
    nonce: []const u8,
    payload_json: []const u8,
): JwsError![]u8 {
    if (kid.len == 0 || url.len == 0 || nonce.len == 0) {
        return JwsError.InvalidInput;
    }
    if (kp.uncompressed_public_key[0] != 0x04) {
        return JwsError.InvalidKey;
    }

    let protected_buf = OwnedBytes.init(alloc);
    protected_buf.appendSlice("{\"alg\":\"ES256\",\"kid\":") catch return JwsError.OutOfMemory;
    appendJsonEscapedString(&protected_buf, kid)?;
    protected_buf.appendSlice(",\"nonce\":") catch return JwsError.OutOfMemory;
    appendJsonEscapedString(&protected_buf, nonce)?;
    protected_buf.appendSlice(",\"url\":") catch return JwsError.OutOfMemory;
    appendJsonEscapedString(&protected_buf, url)?;
    protected_buf.appendByte('}') catch return JwsError.OutOfMemory;

    return signFlattenedJwsWithProtected(alloc, kp, protected_buf.asSlice(), payload_json);
}

/// Verifies a raw 64-byte ES256 (r || s) JWS signature over `"<protected_b64>.<payload_b64>"`
/// using streaming SHA-256 verification (zero heap allocation).
pub fn verifyEs256JwsSignature(
    kp: EcdsaP256KeyPair,
    protected_b64: []const u8,
    payload_b64: []const u8,
    sig_raw: []const u8,
): bool {
    if (sig_raw.len != 64 || kp.uncompressed_public_key[0] != 0x04) {
        return false;
    }
    let sig_bytes: [64]u8 = undefined;
    @memcpy(&sig_bytes, sig_raw[0..64]);

    const parsed_pk = std.crypto.sign.ecdsa.EcdsaP256Sha256.PublicKey.fromSec1(
        kp.uncompressed_public_key[0..],
    ) catch return false;
    const parsed_sig = std.crypto.sign.ecdsa.EcdsaP256Sha256.Signature.fromBytes(sig_bytes);
    let verifier = parsed_sig.verifier(parsed_pk) catch return false;
    verifier.update(protected_b64);
    verifier.update(".");
    verifier.update(payload_b64);
    verifier.verify() catch return false;
    return true;
}

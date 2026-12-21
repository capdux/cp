// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// Base64URL / Standard Base64 encoding/decoding and JWT part serialization helpers.
// Reuses `cap:base64` (zero duplicate Base64 codec implementation) and `cap:json`.

import {
    Base64Variant,
    encodedLen,
    maxDecodedLen,
    encodeToSlice,
    decodeToSlice,
    encodeAlloc,
    decodeAlloc,
    simdValidateBase64Alphabet,
} from "cap:base64";
import { JsonParser, JsonValue, JsonSerializer } from "cap:json";
import { JwtError, ErrorKind, JwtResult, new_error } from "./errors.cp";

/// Encodes raw bytes using RFC 4648 URL-safe Base64 without padding (`URL_SAFE_NO_PAD`).
///
/// Mirrors `jsonwebtoken::serialization::b64_encode`.
pub fn b64_encode(alloc: std.mem.Allocator, input: []const u8): JwtResult<[]u8> {
    const encoded = encodeAlloc(alloc, input, Base64Variant.UrlSafeNoPad) catch {
        return JwtResult<[]u8>.fail(JwtError.from_base64("base64url encode failed"));
    };
    return JwtResult<[]u8>.ok(encoded);
}

/// Encodes raw bytes using URL-safe Base64 without padding directly into a caller-supplied buffer.
pub fn b64_encode_into(dst: []u8, input: []const u8): JwtResult<[]u8> {
    const out = encodeToSlice(dst, input, Base64Variant.UrlSafeNoPad) catch {
        return JwtResult<[]u8>.fail(JwtError.from_base64("base64url encode buffer too small"));
    };
    return JwtResult<[]u8>.ok(out);
}

/// Decodes RFC 4648 URL-safe Base64 without padding (`URL_SAFE_NO_PAD`) into a newly allocated buffer.
///
/// Mirrors `jsonwebtoken::serialization::b64_decode`.
pub fn b64_decode(alloc: std.mem.Allocator, input: []const u8): JwtResult<[]u8> {
    const decoded = decodeAlloc(alloc, input, Base64Variant.UrlSafeNoPad) catch {
        return JwtResult<[]u8>.fail(JwtError.from_base64("invalid base64url encoding"));
    };
    return JwtResult<[]u8>.ok(decoded);
}

/// Decodes RFC 4648 URL-safe Base64 without padding directly into a caller-supplied buffer.
pub fn b64_decode_into(dst: []u8, input: []const u8): JwtResult<[]u8> {
    const out = decodeToSlice(dst, input, Base64Variant.UrlSafeNoPad) catch {
        return JwtResult<[]u8>.fail(JwtError.from_base64("invalid base64url encoding or buffer too small"));
    };
    return JwtResult<[]u8>.ok(out);
}

/// Decodes RFC 4648 Standard Base64 (with optional padding) into a newly allocated buffer.
/// Used for `from_base64_secret`, `Header.x5c_der()`, and PEM bodies.
pub fn b64_standard_decode(alloc: std.mem.Allocator, input: []const u8): JwtResult<[]u8> {
    const decoded = decodeAlloc(alloc, input, Base64Variant.Standard) catch {
        const decoded_np = decodeAlloc(alloc, input, Base64Variant.StandardNoPad) catch {
            return JwtResult<[]u8>.fail(JwtError.from_base64("invalid standard base64 encoding"));
        };
        return JwtResult<[]u8>.ok(decoded_np);
    };
    return JwtResult<[]u8>.ok(decoded);
}

/// Decodes RFC 4648 URL-safe Base64 accepting either padded or unpadded input.
/// Used for `EncodingKey.from_urlsafe_base64_secret`.
pub fn b64_urlsafe_decode_any(alloc: std.mem.Allocator, input: []const u8): JwtResult<[]u8> {
    const decoded = decodeAlloc(alloc, input, Base64Variant.UrlSafe) catch {
        const decoded_np = decodeAlloc(alloc, input, Base64Variant.UrlSafeNoPad) catch {
            return JwtResult<[]u8>.fail(JwtError.from_base64("invalid url-safe base64 encoding"));
        };
        return JwtResult<[]u8>.ok(decoded_np);
    };
    return JwtResult<[]u8>.ok(decoded);
}

/// Encodes raw bytes using RFC 4648 Standard Base64 with padding.
pub fn b64_standard_encode(alloc: std.mem.Allocator, input: []const u8): JwtResult<[]u8> {
    const encoded = encodeAlloc(alloc, input, Base64Variant.Standard) catch {
        return JwtResult<[]u8>.fail(JwtError.from_base64("standard base64 encode failed"));
    };
    return JwtResult<[]u8>.ok(encoded);
}

/// Serializes a `JsonValue` to compact JSON and encodes it in Base64URL without padding.
///
/// Mirrors `jsonwebtoken::serialization::b64_encode_part`.
pub fn b64_encode_part(alloc: std.mem.Allocator, input: JsonValue): JwtResult<[]u8> {
    const json_bytes = JsonSerializer.stringify(alloc, input) catch {
        return JwtResult<[]u8>.fail(JwtError.from_json("failed to serialize JWT part to JSON"));
    };
    defer { unsafe { alloc.free(json_bytes); } }
    return b64_encode(alloc, json_bytes);
}

/// Encodes an already-serialized JSON byte slice into Base64URL without padding.
pub fn b64_encode_json_bytes(alloc: std.mem.Allocator, json_bytes: []const u8): JwtResult<[]u8> {
    return b64_encode(alloc, json_bytes);
}

/// Returns the exact Base64URL unpadded encoded length for `input_len` raw bytes.
pub fn b64_url_encoded_len(input_len: usize): usize {
    return encodedLen(input_len, Base64Variant.UrlSafeNoPad);
}

/// Returns an upper bound on decoded byte length for a Base64URL string of length `enc_len`.
pub fn b64_url_max_decoded_len(enc_len: usize): usize {
    return maxDecodedLen(enc_len);
}

/// Validates that `input` contains only legal RFC 4648 URL-safe Base64 characters (`A-Za-z0-9-_`).
pub fn is_valid_b64url(input: []const u8): bool {
    return simdValidateBase64Alphabet(input, true);
}

/// Zero-copy split representation of an RFC 7519 compact JWS/JWT (`header.payload.signature`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct JwtParts {
    /// Base64URL-encoded header segment.
    pub header_b64: string,
    /// Base64URL-encoded payload (claims) segment.
    pub payload_b64: string,
    /// Base64URL-encoded signature segment.
    pub signature_b64: string,
    /// Zero-copy `header.payload` signing input slice.
    pub signing_input: string,
    /// True if the token has exactly 3 dot-separated valid Base64URL segments.
    pub valid: bool,

    /// Returns an invalid empty `JwtParts` sentinel.
    pub static fn invalid(): JwtParts {
        return JwtParts {
            header_b64: "",
            payload_b64: "",
            signature_b64: "",
            signing_input: "",
            valid: false,
        };
    }

    /// Splits an RFC 7519 compact JWS/JWT into its 3 dot-separated Base64URL segments
    /// plus the zero-copy `signing_input` (`header.payload`).
    pub static fn split(token: string): JwtParts {
        const n = token.len;
        if (n < 3) {
            return JwtParts.invalid();
        }
        let dot1: usize = n;
        let dot2: usize = n;
        let i: usize = 0;
        while (i < n) {
            if (token[i] == 46) {
                if (dot1 == n) {
                    dot1 = i;
                } else if (dot2 == n) {
                    dot2 = i;
                } else {
                    return JwtParts.invalid();
                }
            }
            i += 1;
        }
        if (dot1 == n || dot2 == n || dot1 == 0 || dot2 <= dot1 + 1) {
            return JwtParts.invalid();
        }
        const h = token[0..dot1];
        const p = token[(dot1 + 1)..dot2];
        const s = token[(dot2 + 1)..n];
        if (!is_valid_b64url(h) || !is_valid_b64url(p) || (s.len > 0 && !is_valid_b64url(s))) {
            return JwtParts.invalid();
        }
        return JwtParts {
            header_b64: h,
            payload_b64: p,
            signature_b64: s,
            signing_input: token[0..dot2],
            valid: true,
        };
    }
}

/// Decoded JWT part claims buffer used to decode from Base64URL once and deserialize
/// into both the user's claims structure and `ClaimsForValidation`.
///
/// Mirrors `jsonwebtoken::serialization::DecodedJwtPartClaims`.
@[Debug]
pub struct DecodedJwtPartClaims {
    /// Raw UTF-8 JSON bytes decoded from the Base64URL payload segment.
    pub b64_decoded: []u8,

    /// Decodes a Base64URL-encoded JWT payload segment into `DecodedJwtPartClaims`.
    pub static fn from_jwt_part_claims(alloc: std.mem.Allocator, encoded_jwt_part_claims: []const u8): JwtResult<DecodedJwtPartClaims> {
        const dec_buf = b64_decode(alloc, encoded_jwt_part_claims);
        if (dec_buf.is_err()) {
            return JwtResult<DecodedJwtPartClaims>.fail(dec_buf.unwrap_err());
        }
        return JwtResult<DecodedJwtPartClaims>.ok(DecodedJwtPartClaims {
            b64_decoded: dec_buf.unwrap(),
        });
    }

    /// Returns the raw decoded JSON byte slice.
    pub fn as_bytes(): []const u8 {
        return _.b64_decoded;
    }

    /// Deserializes the decoded payload bytes into a dynamic `JsonValue` DOM.
    pub fn deserialize_json(alloc: std.mem.Allocator): JwtResult<JsonValue> {
        const val = JsonParser.parse(alloc, _.b64_decoded) catch {
            return JwtResult<JsonValue>.fail(JwtError.from_json("failed to parse JWT claims JSON"));
        };
        return JwtResult<JsonValue>.ok(val);
    }

    /// Releases the decoded byte buffer using the provided allocator.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.b64_decoded.len > 0) {
            unsafe { alloc.free(_.b64_decoded); }
            _.b64_decoded = _.b64_decoded[0..0];
        }
    }
}

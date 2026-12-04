// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// Unified public exports for `jwt-decode` (1:1 `jsonwebtoken` kernel + thin legacy wrappers).

import { eqIgnoreCase } from "cap:ascii";
import { indexOfBytes } from "cap:bin";
import { JwtParts, b64_decode_into } from "./serialization.cp";

export * from "./errors.cp";
export * from "./algorithms.cp";
export * from "./serialization.cp";
export * from "./pem.cp";
export * from "./jwk.cp";
export * from "./header.cp";
export * from "./validation.cp";
export * from "./crypto.cp";
export * from "./encoding.cp";
export * from "./decoding.cp";
export * from "./jws.cp";

// ============================================================================
// Thin Legacy Compatibility Wrappers (2–5 lines each, delegating to 1:1 kernel)
// ============================================================================

/// Splits an RFC 7519 compact JWS/JWT into its 3 dot-separated Base64URL segments.
pub fn splitToken(token: string): JwtParts {
    return JwtParts.split(token);
}

/// Decodes an unpadded RFC 4648 Base64URL string into `out`.
/// Returns bytes written, or `-1` on error.
pub fn decodeBase64Url(input: string, out: []u8): i64 {
    const res = b64_decode_into(out, input);
    if (res.is_err()) { return -1; }
    return res.unwrap().len as i64;
}

/// Decodes the JWT Header JSON segment into `out`. Returns bytes written or `-1` on error.
pub fn decodeHeader(token: string, out: []u8): i64 {
    const parts = JwtParts.split(token);
    if (!parts.valid) { return -1; }
    return decodeBase64Url(parts.header_b64, out);
}

/// Decodes the JWT Payload JSON segment into `out`. Returns bytes written or `-1` on error.
pub fn decodePayload(token: string, out: []u8): i64 {
    const parts = JwtParts.split(token);
    if (!parts.valid) { return -1; }
    return decodeBase64Url(parts.payload_b64, out);
}

/// Returns true if the token has expired (`now_unix >= exp_unix + leeway_secs`).
pub fn isExpired(exp_unix: i64, now_unix: i64, leeway_secs: i64): bool {
    const lw: i64 = if (leeway_secs < 0) { 0 } else { leeway_secs };
    return now_unix >= exp_unix + lw;
}

/// Returns true if the token is not yet valid (`now_unix + leeway_secs < nbf_unix`).
pub fn isNotYetValid(nbf_unix: i64, now_unix: i64, leeway_secs: i64): bool {
    const lw: i64 = if (leeway_secs < 0) { 0 } else { leeway_secs };
    return now_unix + lw < nbf_unix;
}

/// Detects unsecured `"alg":"none"` (case-insensitive) in a decoded JWT header JSON object.
pub fn isAlgNone(header_json: string): bool {
    let i: usize = 0;
    while (i + 5 < header_json.len) {
        const pos = indexOfBytes(header_json, "\"alg\"", i) orelse return false;
        let p = pos + 5;
        while (p < header_json.len && (header_json[p] == 32 || header_json[p] == 9 || header_json[p] == 10 || header_json[p] == 13)) { p += 1; }
        if (p < header_json.len && header_json[p] == 58) {
            p += 1;
            while (p < header_json.len && (header_json[p] == 32 || header_json[p] == 9 || header_json[p] == 10 || header_json[p] == 13)) { p += 1; }
            if (p + 6 <= header_json.len && header_json[p] == 34 && header_json[p + 5] == 34 && eqIgnoreCase(header_json[p + 1 .. p + 5], "none")) { return true; }
        }
        i = pos + 1;
    }
    return false;
}

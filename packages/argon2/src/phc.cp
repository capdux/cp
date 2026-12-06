// packages/argon2/src/phc.cp — PHC string format ($argon2id$v=19$m=...,t=...,p=...$<salt>$<hash>)
// Supports parsing, formatting, and constant-time comparison for Argon2 PHC strings.

import { Argon2Error } from "./error.cp";
import {
    Algorithm,
    Version,
    algorithmFromStr,
    algorithmAsStr,
    versionFromU32,
    versionToU32,
} from "./algorithm.cp";
import {
    Params,
    b64Encode,
    b64Decode,
    appendStr,
    appendDecimalU32,
    parseDecimalU32,
    bytesEqual,
} from "./params.cp";

/// Constant-time equality comparison of two byte slices.
pub fn ctEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff = diff | (a[i] ^ b[i]);
        i += 1;
    }
    return diff == 0;
}

/// Parsed or constructed PHC password hash string representation.
///
/// Format: `$<algorithm>[$v=<version>]$<params>[$<b64_salt>[$<b64_hash>]]`
/// Example: `$argon2id$v=19$m=19456,t=2,p=1$c29tZXNhbHQ$RdescudvJCsgt3ub+b+dWRWJTmaaJObG`
pub struct PasswordHash {
    /// Argon2 algorithm variant (`argon2d`, `argon2i`, `argon2id`).
    pub algorithm: Algorithm,
    /// Optional Argon2 version (`16` = `0x10`, `19` = `0x13`).
    pub version: Version?,
    /// Parsed Argon2 parameters (`m`, `t`, `p`, optional `keyid`, optional `data`).
    pub params: Params,
    /// Raw decoded salt bytes (up to 64 bytes).
    pub salt_buf: [64]u8,
    /// Active length of `salt_buf`.
    pub salt_len: usize,
    /// Whether a salt was present.
    pub has_salt: bool,
    /// Raw decoded digest bytes (up to 64 bytes).
    pub hash_buf: [64]u8,
    /// Active length of `hash_buf`.
    pub hash_len: usize,
    /// Whether a hash output was present.
    pub has_hash: bool,

    /// Maximum supported salt length in PHC representation.
    pub const MAX_SALT_LEN: usize = 64;

    /// Maximum supported output hash length in PHC representation.
    pub const MAX_HASH_LEN: usize = 64;

    /// Construct a `PasswordHash` from components.
    pub static fn fromParts(
        algorithm: Algorithm,
        version: Version?,
        params: Params,
        salt: []const u8,
        hash: []const u8,
    ): PasswordHashResult {
        if (salt.len > PasswordHash.MAX_SALT_LEN) {
            return PasswordHashResult.failure(Argon2Error.SaltTooLong);
        }
        if (hash.len > PasswordHash.MAX_HASH_LEN) {
            return PasswordHashResult.failure(Argon2Error.OutputTooLong);
        }
        let ph = PasswordHash {
            algorithm: algorithm,
            version: version,
            params: params,
            salt_buf: [0; 64],
            salt_len: salt.len,
            has_salt: salt.len > 0,
            hash_buf: [0; 64],
            hash_len: hash.len,
            has_hash: hash.len > 0,
        };
        let i: usize = 0;
        while (i < salt.len) {
            ph.salt_buf[i] = salt[i];
            i += 1;
        }
        i = 0;
        while (i < hash.len) {
            ph.hash_buf[i] = hash[i];
            i += 1;
        }
        return PasswordHashResult.success(ph);
    }

    /// Borrow the raw salt slice.
    pub fn saltBytes(): []const u8 {
        return _.salt_buf[0.._.salt_len];
    }

    /// Borrow the raw hash digest slice.
    pub fn hashBytes(): []const u8 {
        return _.hash_buf[0.._.hash_len];
    }

    /// Parse a PHC string (`$argon2id$v=19$m=...,t=...,p=...$<salt>$<hash>`) into `PasswordHash`.
    pub static fn parse(s: []const u8): PasswordHashResult {
        if (s.len < 2 || s[0] != '$') {
            return PasswordHashResult.failure(Argon2Error.PhcFormatInvalid);
        }

        // Split into `$`-delimited fields (max 5 fields after leading '$').
        let fields: [6][]const u8 = ["", "", "", "", "", ""];
        let field_count: usize = 0;
        let start: usize = 1;
        let i: usize = 1;
        while (i <= s.len) {
            if (i == s.len || s[i] == '$') {
                if (field_count >= 6) {
                    return PasswordHashResult.failure(Argon2Error.PhcFormatInvalid);
                }
                fields[field_count] = s[start..i];
                field_count += 1;
                start = i + 1;
            }
            i += 1;
        }

        if (field_count < 2 || field_count > 5) {
            return PasswordHashResult.failure(Argon2Error.PhcFormatInvalid);
        }

        // Field 0: algorithm identifier
        const alg_opt = algorithmFromStr(fields[0]);
        if (alg_opt == null) {
            return PasswordHashResult.failure(Argon2Error.AlgorithmInvalid);
        }
        const alg = alg_opt.?;

        let idx: usize = 1;
        let ver: Version? = null;

        // Optional version field: `v=<decimal>`
        if (idx < field_count && fields[idx].len >= 2 && fields[idx][0] == 'v' && fields[idx][1] == '=') {
            const vnum = parseDecimalU32(fields[idx][2..fields[idx].len]);
            if (vnum == null) {
                return PasswordHashResult.failure(Argon2Error.VersionInvalid);
            }
            const vres = versionFromU32(vnum.?);
            if (!vres.ok) {
                return PasswordHashResult.failure(vres.err);
            }
            ver = vres.value;
            idx += 1;
        }

        // Next field: params string (`m=...,t=...,p=...`)
        if (idx >= field_count) {
            return PasswordHashResult.failure(Argon2Error.PhcFormatInvalid);
        }
        const pres = Params.fromStr(fields[idx]);
        if (!pres.ok) {
            return PasswordHashResult.failure(pres.err);
        }
        let params = pres.value;
        idx += 1;

        let ph = PasswordHash {
            algorithm: alg,
            version: ver,
            params: params,
            salt_buf: [0; 64],
            salt_len: 0,
            has_salt: false,
            hash_buf: [0; 64],
            hash_len: 0,
            has_hash: false,
        };

        // Optional salt field (B64-encoded)
        if (idx < field_count) {
            const salt_field = fields[idx];
            if (salt_field.len == 0) {
                return PasswordHashResult.failure(Argon2Error.SaltTooShort);
            }
            const dec_salt = b64Decode(salt_field, ph.salt_buf[0..64]);
            if (dec_salt == null) {
                return PasswordHashResult.failure(Argon2Error.B64Encoding);
            }
            ph.salt_len = dec_salt.?;
            ph.has_salt = true;
            idx += 1;
        }

        // Optional hash output field (B64-encoded)
        if (idx < field_count) {
            const hash_field = fields[idx];
            if (hash_field.len == 0) {
                return PasswordHashResult.failure(Argon2Error.OutputTooShort);
            }
            const dec_hash = b64Decode(hash_field, ph.hash_buf[0..64]);
            if (dec_hash == null) {
                return PasswordHashResult.failure(Argon2Error.B64Encoding);
            }
            ph.hash_len = dec_hash.?;
            ph.has_hash = true;
            ph.params.output_len = ph.hash_len;
            idx += 1;
        }

        if (idx != field_count) {
            return PasswordHashResult.failure(Argon2Error.PhcFormatInvalid);
        }

        return PasswordHashResult.success(ph);
    }

    /// Format this `PasswordHash` as a canonical PHC string into `dst`.
    ///
    /// Returns the number of bytes written, or `null` if `dst` is too small.
    pub fn formatPhc(dst: []u8): usize? {
        let pos: usize = 0;
        pos = appendStr(dst, pos, "$") orelse return null;
        pos = appendStr(dst, pos, algorithmAsStr(_.algorithm)) orelse return null;

        if (v := _.version) {
            pos = appendStr(dst, pos, "$v=") orelse return null;
            pos = appendDecimalU32(dst, pos, versionToU32(v)) orelse return null;
        }

        pos = appendStr(dst, pos, "$") orelse return null;
        const p_len = _.params.formatParams(dst[pos..dst.len]) orelse return null;
        pos += p_len;

        if (_.has_salt) {
            pos = appendStr(dst, pos, "$") orelse return null;
            const s_len = b64Encode(_.saltBytes(), dst[pos..dst.len]) orelse return null;
            pos += s_len;
        }

        if (_.has_hash) {
            pos = appendStr(dst, pos, "$") orelse return null;
            const h_len = b64Encode(_.hashBytes(), dst[pos..dst.len]) orelse return null;
            pos += h_len;
        }

        return pos;
    }
}

/// Result wrapper for `PasswordHash` construction and parsing.
pub struct PasswordHashResult {
    pub ok: bool,
    pub value: PasswordHash,
    pub err: Argon2Error,

    pub static fn success(v: PasswordHash): PasswordHashResult {
        return PasswordHashResult { ok: true, value: v, err: Argon2Error.PhcFormatInvalid };
    }

    pub static fn failure(e: Argon2Error): PasswordHashResult {
        return PasswordHashResult {
            ok: false,
            value: PasswordHash {
                algorithm: Algorithm.Argon2id,
                version: null,
                params: Params.default(),
                salt_buf: [0; 64],
                salt_len: 0,
                has_salt: false,
                hash_buf: [0; 64],
                hash_len: 0,
                has_hash: false,
            },
            err: e,
        };
    }
}

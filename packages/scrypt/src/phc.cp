// packages/scrypt/src/phc.cp — PHC string format ($scrypt$ln=...,r=...,p=...$salt$hash)
// Mirrors upstream `src/phc.rs` and `src/params.rs` PHC serialization/deserialization.

import { Params, ScryptError, PHC_OUTPUT_MIN_LEN, PHC_OUTPUT_MAX_LEN, RECOMMENDED_LOG_N, RECOMMENDED_R, RECOMMENDED_P } from "./core.cp";
import { ctEqual } from "./pbkdf2.cp";

/// PHC algorithm identifier for scrypt (`"scrypt"`).
pub const PHC_ALG_ID: string = "scrypt";

const B64_STD: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Encode `input` as unpadded standard Base64 (PHC B64 format) into `out`.
/// Returns the encoded slice, or `null` if `out` is too small.
pub fn encodeB64NoPad(input: []const u8, out: []u8): string? {
    const needed = ((input.len * 4) + 2) / 3;
    if (out.len < needed) {
        return null;
    }
    let i: usize = 0;
    let o: usize = 0;
    while (i + 3 <= input.len) {
        const v: u32 = (@as(u32, input[i]) << 16)
            | (@as(u32, input[i + 1]) << 8)
            | @as(u32, input[i + 2]);
        out[o] = B64_STD[((v >> 18) & 0x3F) as usize];
        out[o + 1] = B64_STD[((v >> 12) & 0x3F) as usize];
        out[o + 2] = B64_STD[((v >> 6) & 0x3F) as usize];
        out[o + 3] = B64_STD[(v & 0x3F) as usize];
        i += 3;
        o += 4;
    }
    const rem = input.len - i;
    if (rem == 1) {
        const v: u32 = @as(u32, input[i]) << 16;
        out[o] = B64_STD[((v >> 18) & 0x3F) as usize];
        out[o + 1] = B64_STD[((v >> 12) & 0x3F) as usize];
        o += 2;
    } else if (rem == 2) {
        const v: u32 = (@as(u32, input[i]) << 16) | (@as(u32, input[i + 1]) << 8);
        out[o] = B64_STD[((v >> 18) & 0x3F) as usize];
        out[o + 1] = B64_STD[((v >> 12) & 0x3F) as usize];
        out[o + 2] = B64_STD[((v >> 6) & 0x3F) as usize];
        o += 3;
    }
    return out[0..o];
}

fn b64Val(c: u8): u8? {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
    if (c >= '0' && c <= '9') return (c - '0') + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return null;
}

/// Decode unpadded standard Base64 (PHC B64 format) into `out`.
/// Returns decoded byte count, or `null` on invalid input or insufficient output space.
pub fn decodeB64NoPad(input: []const u8, out: []u8): usize? {
    const rem = input.len % 4;
    if (rem == 1) {
        return null;
    }
    let i: usize = 0;
    let o: usize = 0;
    while (i + 4 <= input.len) {
        const a = b64Val(input[i]) ?? return null;
        const b = b64Val(input[i + 1]) ?? return null;
        const c = b64Val(input[i + 2]) ?? return null;
        const d = b64Val(input[i + 3]) ?? return null;
        if (o + 3 > out.len) return null;
        out[o] = (a << 2) | (b >> 4);
        out[o + 1] = ((b & 0x0F) << 4) | (c >> 2);
        out[o + 2] = ((c & 0x03) << 6) | d;
        i += 4;
        o += 3;
    }
    if (rem == 2) {
        const a = b64Val(input[i]) ?? return null;
        const b = b64Val(input[i + 1]) ?? return null;
        if (o + 1 > out.len) return null;
        out[o] = (a << 2) | (b >> 4);
        o += 1;
    } else if (rem == 3) {
        const a = b64Val(input[i]) ?? return null;
        const b = b64Val(input[i + 1]) ?? return null;
        const c = b64Val(input[i + 2]) ?? return null;
        if (o + 2 > out.len) return null;
        out[o] = (a << 2) | (b >> 4);
        out[o + 1] = ((b & 0x0F) << 4) | (c >> 2);
        o += 2;
    }
    return o;
}

fn strEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn parseDecimalU32(s: []const u8): u32? {
    if (s.len == 0) return null;
    if (s.len > 1 && s[0] == '0') return null;
    let val: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        val = val * 10 + ((c - '0') as u64);
        if (val > 0xFFFFFFFF) return null;
        i += 1;
    }
    return val as u32;
}

fn appendStrBuf(out: []u8, pos: usize, s: []const u8): usize? {
    if (pos + s.len > out.len) return null;
    let i: usize = 0;
    while (i < s.len) {
        out[pos + i] = s[i];
        i += 1;
    }
    return pos + s.len;
}

fn appendU32Buf(out: []u8, pos: usize, val: u32): usize? {
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v = val;
    if (v == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        while (v > 0) {
            tmp[n] = ('0' as u8) + ((v % 10) as u8);
            v = v / 10;
            n += 1;
        }
    }
    if (pos + n > out.len) return null;
    let i: usize = 0;
    while (i < n) {
        out[pos + i] = tmp[n - 1 - i];
        i += 1;
    }
    return pos + n;
}

/// Parsed PHC password hash string (`$scrypt$ln=...,r=...,p=...$<salt>$<hash>`).
pub struct PhcPasswordHash {
    pub params: Params = Params.recommended();
    pub salt_buf: [64]u8 = [0; 64];
    pub salt_len: usize = 0;
    pub hash_buf: [64]u8 = [0; 64];
    pub hash_len: usize = 0;
    pub err: ScryptError = ScryptError.None;

    /// Returns `true` if parsing succeeded.
    pub fn isOk(): bool {
        return _.err == ScryptError.None;
    }

    /// Borrow decoded raw salt bytes.
    pub fn saltBytes(): []const u8 {
        return _.salt_buf[0.._.salt_len];
    }

    /// Borrow decoded expected hash bytes.
    pub fn hashBytes(): []const u8 {
        return _.hash_buf[0.._.hash_len];
    }

    /// Parse a PHC string (`$scrypt$ln=<N>,r=<r>,p=<p>$<b64_salt>$<b64_hash>`).
    pub static fn parse(phc: string): PhcPasswordHash {
        let res = PhcPasswordHash {};
        if (phc.len < 8 || phc[0] != '$') {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }

        // Split on '$' into parts: [alg, params, salt, hash]
        let starts: [6]usize = [0; 6];
        let ends: [6]usize = [0; 6];
        let count: usize = 0;
        let cur: usize = 1;
        let i: usize = 1;
        while (i <= phc.len) {
            if (i == phc.len || phc[i] == '$') {
                if (count >= 6) {
                    res.err = ScryptError.EncodingInvalid;
                    return res;
                }
                starts[count] = cur;
                ends[count] = i;
                count += 1;
                cur = i + 1;
            }
            i += 1;
        }

        if (count != 4) {
            // Check if a version field "$v=..." was supplied
            if (count == 5 && ends[1] > starts[1] + 2 && phc[starts[1]] == 'v' && phc[starts[1] + 1] == '=') {
                res.err = ScryptError.Version;
                return res;
            }
            res.err = ScryptError.EncodingInvalid;
            return res;
        }

        const alg = phc[starts[0]..ends[0]];
        if (!strEq(alg, PHC_ALG_ID)) {
            res.err = ScryptError.Algorithm;
            return res;
        }

        const params_str = phc[starts[1]..ends[1]];
        const salt_b64 = phc[starts[2]..ends[2]];
        const hash_b64 = phc[starts[3]..ends[3]];

        // Parse comma-separated key=value params
        let log_n: u8 = RECOMMENDED_LOG_N;
        let r: u32 = RECOMMENDED_R;
        let p: u32 = RECOMMENDED_P;

        let p_start: usize = 0;
        let p_i: usize = 0;
        while (p_i <= params_str.len) {
            if (p_i == params_str.len || params_str[p_i] == ',') {
                const pair = params_str[p_start..p_i];
                let eq_pos: usize? = null;
                let k: usize = 0;
                while (k < pair.len) {
                    if (pair[k] == '=') {
                        eq_pos = k;
                        break;
                    }
                    k += 1;
                }
                const _eq_opt = eq_pos;
                if (_eq_opt == null) {
                    res.err = ScryptError.ParamsInvalid;
                    return res;
                }
                const eq = _eq_opt.?;
                const key = pair[0..eq];
                const val_str = pair[eq + 1..];
                const _num_opt = parseDecimalU32(val_str);
                if (_num_opt == null) {
                    res.err = ScryptError.ParamInvalid;
                    return res;
                }
                const num = _num_opt.?;

                if (strEq(key, "ln")) {
                    if (num > 255) {
                        res.err = ScryptError.ParamInvalid;
                        return res;
                    }
                    log_n = num as u8;
                } else if (strEq(key, "r")) {
                    r = num;
                } else if (strEq(key, "p")) {
                    p = num;
                } else {
                    res.err = ScryptError.ParamsInvalid;
                    return res;
                }
                p_start = p_i + 1;
            }
            p_i += 1;
        }

        const _salt_len_opt = decodeB64NoPad(salt_b64, res.salt_buf[0..64]);
        if (_salt_len_opt == null) {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        const salt_len = _salt_len_opt.?;
        const _hash_len_opt = decodeB64NoPad(hash_b64, res.hash_buf[0..64]);
        if (_hash_len_opt == null) {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        const hash_len = _hash_len_opt.?;
        if (hash_len < PHC_OUTPUT_MIN_LEN || hash_len > PHC_OUTPUT_MAX_LEN) {
            res.err = ScryptError.OutputSize;
            return res;
        }

        const params_opt = Params.newWithOutputLen(log_n, r, p, hash_len);
        if (params_val := params_opt) {
            res.params = params_val;
            res.salt_len = salt_len;
            res.hash_len = hash_len;
            res.err = ScryptError.None;
            return res;
        }
        res.err = ScryptError.ParamsInvalid;
        return res;
    }

    /// Format this `PhcPasswordHash` into `out` as `$scrypt$ln=...,r=...,p=...$<salt>$<hash>`.
    pub fn format(out: []u8): string? {
        let pos: usize = 0;
        pos = appendStrBuf(out, pos, "$scrypt$ln=") ?? return null;
        pos = appendU32Buf(out, pos, _.params.log_n as u32) ?? return null;
        pos = appendStrBuf(out, pos, ",r=") ?? return null;
        pos = appendU32Buf(out, pos, _.params.r) ?? return null;
        pos = appendStrBuf(out, pos, ",p=") ?? return null;
        pos = appendU32Buf(out, pos, _.params.p) ?? return null;
        pos = appendStrBuf(out, pos, "$") ?? return null;
        const salt_enc = encodeB64NoPad(_.salt_buf[0.._.salt_len], out[pos..]) ?? return null;
        pos += salt_enc.len;
        pos = appendStrBuf(out, pos, "$") ?? return null;
        const hash_enc = encodeB64NoPad(_.hash_buf[0.._.hash_len], out[pos..]) ?? return null;
        pos += hash_enc.len;
        return out[0..pos];
    }

    /// Constant-time comparison between `derived` and this hash's expected digest.
    pub fn verifyDigest(derived: []const u8): bool {
        return ctEqual(derived, _.hash_buf[0.._.hash_len]);
    }
}

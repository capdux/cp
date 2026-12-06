// packages/scrypt/src/mcf.cp — Modular Crypt Format ($7$...) for scrypt
// Mirrors upstream `src/mcf.rs` (https://man.archlinux.org/man/crypt.5#scrypt).

import { Params, ScryptError } from "./core.cp";

/// Identifier for scrypt in Modular Crypt Format (`$7$`).
pub const MCF_ID: string = "7";

/// Size of a `u32` when using scrypt's fixed-width little-endian Base64 encoding.
pub const MCF_ENCODED_U32_LEN: usize = 5;

/// Length of scrypt's MCF binary params prefix: 1 byte `log_n` + 5 bytes `r` + 5 bytes `p`.
pub const MCF_PARAMS_LEN: usize = 11;

/// scrypt-flavored crypt Base64 alphabet (`./0-9A-Za-z`).
pub const ITOA64: string = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

fn atoi64(c: u8): u8? {
    if (c == '.') return 0;
    if (c == '/') return 1;
    if (c >= '0' && c <= '9') return (c - '0') + 2;
    if (c >= 'A' && c <= 'Z') return (c - 'A') + 12;
    if (c >= 'a' && c <= 'z') return (c - 'a') + 38;
    return null;
}

/// Encode a 32-bit integer into 5 bytes of scrypt-flavored little-endian Base64.
pub fn encode64U32(dst: []u8, src: u32): bool {
    if (dst.len < MCF_ENCODED_U32_LEN) {
        return false;
    }
    let v = src;
    let i: usize = 0;
    while (i < MCF_ENCODED_U32_LEN) {
        dst[i] = ITOA64[(v & 0x3F) as usize];
        v = v >> 6;
        i += 1;
    }
    return true;
}

/// Decode a 32-bit integer from 5 bytes of scrypt-flavored little-endian Base64.
pub fn decode64U32(src: []const u8): u32? {
    if (src.len < MCF_ENCODED_U32_LEN) {
        return null;
    }
    let value: u32 = 0;
    let i: usize = 0;
    while (i < MCF_ENCODED_U32_LEN) {
        const n = atoi64(src[i]) ?? return null;
        const shift: u5 = @intCast(6 * i);
        value |= @as(u32, n) << shift;
        i += 1;
    }
    return value;
}

/// Encode `params` into an 11-byte MCF params prefix in `out`.
pub fn encodeMcfParams(params: Params, out: []u8): string? {
    if (out.len < MCF_PARAMS_LEN || params.log_n >= 64) {
        return null;
    }
    out[0] = ITOA64[params.log_n as usize];
    if (!encode64U32(out[1..6], params.r)) return null;
    if (!encode64U32(out[6..11], params.p)) return null;
    return out[0..MCF_PARAMS_LEN];
}

/// Encode arbitrary bytes using crypt-flavored Base64 (`ITOA64`, little-endian 6-bit groups).
pub fn encodeCryptB64(input: []const u8, out: []u8): string? {
    const needed = ((input.len * 4) + 2) / 3;
    if (out.len < needed) {
        return null;
    }
    let i: usize = 0;
    let o: usize = 0;
    while (i < input.len) {
        let v: u32 = @as(u32, input[i]);
        let bits: usize = 8;
        i += 1;
        if (i < input.len) {
            v |= @as(u32, input[i]) << 8;
            bits += 8;
            i += 1;
        }
        if (i < input.len) {
            v |= @as(u32, input[i]) << 16;
            bits += 8;
            i += 1;
        }
        let emitted: usize = 0;
        while (emitted < bits) {
            out[o] = ITOA64[(v & 0x3F) as usize];
            v = v >> 6;
            o += 1;
            emitted += 6;
        }
    }
    return out[0..o];
}

/// Decode crypt-flavored Base64 (`ITOA64`) into `out`. Returns decoded length or `null`.
pub fn decodeCryptB64(input: []const u8, out: []u8): usize? {
    const rem = input.len % 4;
    if (rem == 1) {
        return null;
    }
    let i: usize = 0;
    let o: usize = 0;
    while (i + 4 <= input.len) {
        const a = atoi64(input[i]) ?? return null;
        const b = atoi64(input[i + 1]) ?? return null;
        const c = atoi64(input[i + 2]) ?? return null;
        const d = atoi64(input[i + 3]) ?? return null;
        const v: u32 = @as(u32, a)
            | (@as(u32, b) << 6)
            | (@as(u32, c) << 12)
            | (@as(u32, d) << 18);
        if (o + 3 > out.len) return null;
        out[o] = @truncate(v);
        out[o + 1] = @truncate(v >> 8);
        out[o + 2] = @truncate(v >> 16);
        i += 4;
        o += 3;
    }
    if (rem == 2) {
        const a = atoi64(input[i]) ?? return null;
        const b = atoi64(input[i + 1]) ?? return null;
        const v: u32 = @as(u32, a) | (@as(u32, b) << 6);
        if (o + 1 > out.len) return null;
        out[o] = @truncate(v);
        o += 1;
    } else if (rem == 3) {
        const a = atoi64(input[i]) ?? return null;
        const b = atoi64(input[i + 1]) ?? return null;
        const c = atoi64(input[i + 2]) ?? return null;
        const v: u32 = @as(u32, a) | (@as(u32, b) << 6) | (@as(u32, c) << 12);
        if (o + 2 > out.len) return null;
        out[o] = @truncate(v);
        out[o + 1] = @truncate(v >> 8);
        o += 2;
    }
    return o;
}

/// Decoded MCF params and salt slice (`decode_params_and_salt` parity).
pub struct McfParamsAndSalt {
    pub params: Params = Params.recommended();
    pub salt: []const u8 = "";
    pub err: ScryptError = ScryptError.None;

    pub fn isOk(): bool {
        return _.err == ScryptError.None;
    }
}

/// Decode scrypt parameters and Base64 salt slice from the combined MCF field.
pub fn decodeMcfParamsAndSalt(field: string): McfParamsAndSalt {
    let res = McfParamsAndSalt {};
    if (field.len < MCF_PARAMS_LEN) {
        res.err = ScryptError.EncodingInvalid;
        return res;
    }
    const _log_n_opt = atoi64(field[0]);
    if (_log_n_opt == null) {
        res.err = ScryptError.EncodingInvalid;
        return res;
    }
    const log_n = _log_n_opt.?;
    const _r_opt = decode64U32(field[1..6]);
    if (_r_opt == null) {
        res.err = ScryptError.EncodingInvalid;
        return res;
    }
    const r = _r_opt.?;
    const _p_opt = decode64U32(field[6..11]);
    if (_p_opt == null) {
        res.err = ScryptError.EncodingInvalid;
        return res;
    }
    const p = _p_opt.?;
    if (params := Params.new(log_n, r, p)) {
        res.params = params;
        res.salt = field[MCF_PARAMS_LEN..];
        res.err = ScryptError.None;
        return res;
    }
    res.err = ScryptError.ParamsInvalid;
    return res;
}

/// Parsed Modular Crypt Format `$7$<params+salt>$<hash>` record.
pub struct McfPasswordHash {
    pub params: Params = Params.recommended();
    pub salt_field: []const u8 = "";
    pub hash_buf: [64]u8 = [0; 64];
    pub hash_len: usize = 0;
    pub err: ScryptError = ScryptError.None;

    pub fn isOk(): bool {
        return _.err == ScryptError.None;
    }

    pub fn hashBytes(): []const u8 {
        return _.hash_buf[0.._.hash_len];
    }

    /// Parse a `$7$<params+salt>$<hash>` MCF string.
    pub static fn parse(mcf: string): McfPasswordHash {
        let res = McfPasswordHash {};
        if (mcf.len < 4 || mcf[0] != '$') {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        // Expect exact 3 '$' delimited parts: ["7", params_and_salt, b64_hash]
        let starts: [4]usize = [0; 4];
        let ends: [4]usize = [0; 4];
        let count: usize = 0;
        let cur: usize = 1;
        let i: usize = 1;
        while (i <= mcf.len) {
            if (i == mcf.len || mcf[i] == '$') {
                if (count >= 4) {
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
        if (count != 3) {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        const id = mcf[starts[0]..ends[0]];
        if (id.len != 1 || id[0] != '7') {
            res.err = ScryptError.Algorithm;
            return res;
        }
        const ps = decodeMcfParamsAndSalt(mcf[starts[1]..ends[1]]);
        if (!ps.isOk()) {
            res.err = ps.err;
            return res;
        }
        const hash_b64 = mcf[starts[2]..ends[2]];
        const _hash_len_opt = decodeCryptB64(hash_b64, res.hash_buf[0..64]);
        if (_hash_len_opt == null) {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        const hash_len = _hash_len_opt.?;
        if (hash_len == 0) {
            res.err = ScryptError.EncodingInvalid;
            return res;
        }
        res.params = ps.params;
        res.salt_field = ps.salt;
        res.hash_len = hash_len;
        res.err = ScryptError.None;
        return res;
    }
}

// packages/argon2/src/params.cp — Argon2 parameters, KeyId, AssociatedData, ParamsBuilder & B64
// Ported 1:1 from RustCrypto argon2 0.6.0 `src/params.rs`

import { Argon2Error } from "./error.cp";

/// Number of synchronization points between lanes per pass (RFC 9106 SL = 4).
pub const SYNC_POINTS: usize = 4;

/// Unpadded Base64 alphabet (RFC 4648 Section 4 without `=` padding, PHC "B64").
const B64_ALPHABET: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Decode a single Base64 character into its 6-bit value (`0..63`), or `null` if invalid.
fn b64DecodeChar(c: u8): u8? {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return (c - 'a') + 26;
    if (c >= '0' && c <= '9') return (c - '0') + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return null;
}

/// Encode `src` into unpadded Base64 ("B64") inside `dst`.
///
/// Returns the number of encoded bytes written, or `null` if `dst` is too small.
pub fn b64Encode(src: []const u8, dst: []u8): usize? {
    const full_chunks = src.len / 3;
    const rem = src.len % 3;
    let needed = full_chunks * 4;
    if (rem == 1) needed += 2;
    if (rem == 2) needed += 3;
    if (dst.len < needed) return null;

    let si: usize = 0;
    let di: usize = 0;
    while (si + 3 <= src.len) {
        const b0 = u32(src[si]);
        const b1 = u32(src[si + 1]);
        const b2 = u32(src[si + 2]);
        const triple = (b0 << 16) | (b1 << 8) | b2;
        dst[di] = B64_ALPHABET[usize((triple >> 18) & 0x3F)];
        dst[di + 1] = B64_ALPHABET[usize((triple >> 12) & 0x3F)];
        dst[di + 2] = B64_ALPHABET[usize((triple >> 6) & 0x3F)];
        dst[di + 3] = B64_ALPHABET[usize(triple & 0x3F)];
        si += 3;
        di += 4;
    }

    if (rem == 1) {
        const b0 = u32(src[si]);
        dst[di] = B64_ALPHABET[usize((b0 >> 2) & 0x3F)];
        dst[di + 1] = B64_ALPHABET[usize((b0 << 4) & 0x3F)];
        di += 2;
    } else if (rem == 2) {
        const b0 = u32(src[si]);
        const b1 = u32(src[si + 1]);
        const pair = (b0 << 8) | b1;
        dst[di] = B64_ALPHABET[usize((pair >> 10) & 0x3F)];
        dst[di + 1] = B64_ALPHABET[usize((pair >> 4) & 0x3F)];
        dst[di + 2] = B64_ALPHABET[usize((pair << 2) & 0x3F)];
        di += 3;
    }

    return di;
}

/// Decode unpadded Base64 ("B64") string `src` into `dst`.
///
/// Rejects `=` padding, invalid alphabet characters, invalid lengths (`len % 4 == 1`),
/// non-canonical trailing bits, and destination overflow.
pub fn b64Decode(src: []const u8, dst: []u8): usize? {
    const rem = src.len % 4;
    if (rem == 1) return null;
    const full_quads = src.len / 4;
    let out_len = full_quads * 3;
    if (rem == 2) out_len += 1;
    if (rem == 3) out_len += 2;
    if (dst.len < out_len) return null;

    let si: usize = 0;
    let di: usize = 0;
    while (si + 4 <= src.len) {
        const v0 = b64DecodeChar(src[si]);
        const v1 = b64DecodeChar(src[si + 1]);
        const v2 = b64DecodeChar(src[si + 2]);
        const v3 = b64DecodeChar(src[si + 3]);
        if (v0 == null || v1 == null || v2 == null || v3 == null) return null;
        const quad = (u32(v0.?) << 18) | (u32(v1.?) << 12) | (u32(v2.?) << 6) | u32(v3.?);
        dst[di] = ((quad >> 16) & 0xFF) as u8;
        dst[di + 1] = ((quad >> 8) & 0xFF) as u8;
        dst[di + 2] = (quad & 0xFF) as u8;
        si += 4;
        di += 3;
    }

    if (rem == 2) {
        const v0 = b64DecodeChar(src[si]);
        const v1 = b64DecodeChar(src[si + 1]);
        if (v0 == null || v1 == null) return null;
        if ((v1.? & 0x0F) != 0) return null; // Non-canonical trailing bits
        dst[di] = ((u32(v0.?) << 2) | (u32(v1.?) >> 4)) as u8;
        di += 1;
    } else if (rem == 3) {
        const v0 = b64DecodeChar(src[si]);
        const v1 = b64DecodeChar(src[si + 1]);
        const v2 = b64DecodeChar(src[si + 2]);
        if (v0 == null || v1 == null || v2 == null) return null;
        if ((v2.? & 0x03) != 0) return null; // Non-canonical trailing bits
        const triple = (u32(v0.?) << 10) | (u32(v1.?) << 4) | (u32(v2.?) >> 2);
        dst[di] = ((triple >> 8) & 0xFF) as u8;
        dst[di + 1] = (triple & 0xFF) as u8;
        di += 2;
    }

    return di;
}

/// Key identifier (up to 8 bytes).
pub struct KeyId {
    /// Byte storage.
    pub bytes: [8]u8,
    /// Active length in bytes (`0..=8`).
    pub len: usize,

    /// Maximum length in bytes.
    pub const MAX_LEN: usize = 8;

    /// Empty `KeyId`.
    pub static fn empty(): KeyId {
        return KeyId { bytes: [0; 8], len: 0 };
    }

    /// Create a new `KeyId` from a byte slice.
    pub static fn new(slice: []const u8): KeyIdResult {
        if (slice.len > KeyId.MAX_LEN) {
            return KeyIdResult.failure(Argon2Error.KeyIdTooLong);
        }
        let out = KeyId.empty();
        let i: usize = 0;
        while (i < slice.len) {
            out.bytes[i] = slice[i];
            i += 1;
        }
        out.len = slice.len;
        return KeyIdResult.success(out);
    }

    /// Decode a `KeyId` from an unpadded Base64 ("B64") string.
    pub static fn fromB64(s: []const u8): KeyIdResult {
        let out = KeyId.empty();
        const dec_len = b64Decode(s, out.bytes[0..8]);
        if (n := dec_len) {
            out.len = n;
            return KeyIdResult.success(out);
        }
        return KeyIdResult.failure(Argon2Error.B64Encoding);
    }

    /// Borrow the inner value as a byte slice.
    pub fn asBytes(): []const u8 {
        return _.bytes[0.._.len];
    }

    /// Is this `KeyId` empty?
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Structural equality.
    pub fn eq(other: KeyId): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// Result wrapper for `KeyId` constructors.
pub struct KeyIdResult {
    pub ok: bool,
    pub value: KeyId,
    pub err: Argon2Error,

    pub static fn success(v: KeyId): KeyIdResult {
        return KeyIdResult { ok: true, value: v, err: Argon2Error.KeyIdTooLong };
    }

    pub static fn failure(e: Argon2Error): KeyIdResult {
        return KeyIdResult { ok: false, value: KeyId.empty(), err: e };
    }
}

/// Associated data (up to 32 bytes).
pub struct AssociatedData {
    /// Byte storage.
    pub bytes: [32]u8,
    /// Active length in bytes (`0..=32`).
    pub len: usize,

    /// Maximum length in bytes.
    pub const MAX_LEN: usize = 32;

    /// Empty `AssociatedData`.
    pub static fn empty(): AssociatedData {
        return AssociatedData { bytes: [0; 32], len: 0 };
    }

    /// Create a new `AssociatedData` from a byte slice.
    pub static fn new(slice: []const u8): AssociatedDataResult {
        if (slice.len > AssociatedData.MAX_LEN) {
            return AssociatedDataResult.failure(Argon2Error.AdTooLong);
        }
        let out = AssociatedData.empty();
        let i: usize = 0;
        while (i < slice.len) {
            out.bytes[i] = slice[i];
            i += 1;
        }
        out.len = slice.len;
        return AssociatedDataResult.success(out);
    }

    /// Decode `AssociatedData` from an unpadded Base64 ("B64") string.
    pub static fn fromB64(s: []const u8): AssociatedDataResult {
        let out = AssociatedData.empty();
        const dec_len = b64Decode(s, out.bytes[0..32]);
        if (n := dec_len) {
            out.len = n;
            return AssociatedDataResult.success(out);
        }
        return AssociatedDataResult.failure(Argon2Error.B64Encoding);
    }

    /// Borrow the inner value as a byte slice.
    pub fn asBytes(): []const u8 {
        return _.bytes[0.._.len];
    }

    /// Is this `AssociatedData` empty?
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Structural equality.
    pub fn eq(other: AssociatedData): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// Result wrapper for `AssociatedData` constructors.
pub struct AssociatedDataResult {
    pub ok: bool,
    pub value: AssociatedData,
    pub err: Argon2Error,

    pub static fn success(v: AssociatedData): AssociatedDataResult {
        return AssociatedDataResult { ok: true, value: v, err: Argon2Error.AdTooLong };
    }

    pub static fn failure(e: Argon2Error): AssociatedDataResult {
        return AssociatedDataResult { ok: false, value: AssociatedData.empty(), err: e };
    }
}

/// Argon2 password hash parameters.
///
/// These are parameters which can be encoded into a PHC hash string.
pub struct Params {
    /// Memory size, expressed in kibibytes, between `8 * p_cost` and `(2^32) - 1`.
    pub m_cost: u32,
    /// Number of iterations, between `1` and `(2^32) - 1`.
    pub t_cost: u32,
    /// Degree of parallelism, between `1` and `(2^24) - 1`.
    pub p_cost: u32,
    /// Key identifier (up to 8 bytes).
    pub keyid: KeyId,
    /// Associated data (up to 32 bytes).
    pub data: AssociatedData,
    /// Optional size of the output (in bytes).
    pub output_len: usize?,

    /// Default memory cost (19 MiB = 19 * 1024 KiB).
    pub const DEFAULT_M_COST: u32 = 19 * 1024;

    /// Minimum number of 1 KiB memory blocks (2 blocks per slice = 8).
    pub const MIN_M_COST: u32 = 8;

    /// Maximum number of 1 KiB memory blocks.
    pub const MAX_M_COST: u32 = 0xFFFFFFFF;

    /// Default number of iterations ("time").
    pub const DEFAULT_T_COST: u32 = 2;

    /// Minimum number of passes.
    pub const MIN_T_COST: u32 = 1;

    /// Maximum number of passes.
    pub const MAX_T_COST: u32 = 0xFFFFFFFF;

    /// Default degree of parallelism.
    pub const DEFAULT_P_COST: u32 = 1;

    /// Minimum number of threads / lanes.
    pub const MIN_P_COST: u32 = 1;

    /// Maximum number of threads / lanes (`2^24 - 1`).
    pub const MAX_P_COST: u32 = 0xFFFFFF;

    /// Maximum length of a key ID in bytes.
    pub const MAX_KEYID_LEN: usize = 8;

    /// Maximum length of associated data in bytes.
    pub const MAX_DATA_LEN: usize = 32;

    /// Default output length in bytes.
    pub const DEFAULT_OUTPUT_LEN: usize = 32;

    /// Minimum digest size in bytes.
    pub const MIN_OUTPUT_LEN: usize = 4;

    /// Maximum digest size in bytes.
    pub const MAX_OUTPUT_LEN: usize = 0xFFFFFFFF;

    /// Recommended default parameters (19 MiB, 2 iterations, 1 lane).
    pub static fn default(): Params {
        return Params {
            m_cost: Params.DEFAULT_M_COST,
            t_cost: Params.DEFAULT_T_COST,
            p_cost: Params.DEFAULT_P_COST,
            keyid: KeyId.empty(),
            data: AssociatedData.empty(),
            output_len: null,
        };
    }

    /// Create and validate new Argon2 parameters.
    pub static fn new(
        m_cost: u32,
        t_cost: u32,
        p_cost: u32,
        output_len: usize?,
    ): ParamsResult {
        if (m_cost < Params.MIN_M_COST) {
            return ParamsResult.failure(Argon2Error.MemoryTooLittle);
        }
        if (p_cost < Params.MIN_P_COST) {
            return ParamsResult.failure(Argon2Error.ThreadsTooFew);
        }
        if (p_cost > Params.MAX_P_COST) {
            return ParamsResult.failure(Argon2Error.ThreadsTooMany);
        }
        if (m_cost < p_cost * 8) {
            return ParamsResult.failure(Argon2Error.MemoryTooLittle);
        }
        if (t_cost < Params.MIN_T_COST) {
            return ParamsResult.failure(Argon2Error.TimeTooSmall);
        }
        if (out_l := output_len) {
            if (out_l < Params.MIN_OUTPUT_LEN) {
                return ParamsResult.failure(Argon2Error.OutputTooShort);
            }
            if (out_l > Params.MAX_OUTPUT_LEN) {
                return ParamsResult.failure(Argon2Error.OutputTooLong);
            }
        }
        return ParamsResult.success(Params {
            m_cost: m_cost,
            t_cost: t_cost,
            p_cost: p_cost,
            keyid: KeyId.empty(),
            data: AssociatedData.empty(),
            output_len: output_len,
        });
    }

    /// Memory size in kibibytes.
    pub fn mCost(): u32 {
        return _.m_cost;
    }

    /// Number of iterations.
    pub fn tCost(): u32 {
        return _.t_cost;
    }

    /// Degree of parallelism.
    pub fn pCost(): u32 {
        return _.p_cost;
    }

    /// Key identifier bytes.
    pub fn keyidBytes(): []const u8 {
        return _.keyid.asBytes();
    }

    /// Associated data bytes.
    pub fn dataBytes(): []const u8 {
        return _.data.asBytes();
    }

    /// Optional configured output length.
    pub fn outputLen(): usize? {
        return _.output_len;
    }

    /// Get the number of lanes (`p_cost`).
    pub fn lanes(): usize {
        return usize(_.p_cost);
    }

    /// Get the segment length given the configured `m_cost` and `p_cost`.
    pub fn segmentLength(): usize {
        const m = usize(_.m_cost);
        const l = _.lanes();
        const min_blocks = 2 * SYNC_POINTS * l;
        const memory_blocks = if (m < min_blocks) min_blocks else m;
        return memory_blocks / (l * SYNC_POINTS);
    }

    /// Get the number of blocks in a lane.
    pub fn laneLength(): usize {
        return _.segmentLength() * SYNC_POINTS;
    }

    /// Get the total number of 1 KiB blocks required.
    pub fn blockCount(): usize {
        return _.segmentLength() * _.lanes() * SYNC_POINTS;
    }

    /// Structural equality check.
    pub fn eq(other: Params): bool {
        if (_.m_cost != other.m_cost) return false;
        if (_.t_cost != other.t_cost) return false;
        if (_.p_cost != other.p_cost) return false;
        if (!_.keyid.eq(other.keyid)) return false;
        if (!_.data.eq(other.data)) return false;
        if (_.output_len == null && other.output_len == null) return true;
        if (_.output_len == null || other.output_len == null) return false;
        return _.output_len.? == other.output_len.?;
    }

    /// Format these parameters as a PHC parameter string (`m=...,t=...,p=...[,keyid=...][,data=...]`).
    pub fn formatParams(dst: []u8): usize? {
        let pos: usize = 0;
        pos = appendStr(dst, pos, "m=") orelse return null;
        pos = appendDecimalU32(dst, pos, _.m_cost) orelse return null;
        pos = appendStr(dst, pos, ",t=") orelse return null;
        pos = appendDecimalU32(dst, pos, _.t_cost) orelse return null;
        pos = appendStr(dst, pos, ",p=") orelse return null;
        pos = appendDecimalU32(dst, pos, _.p_cost) orelse return null;

        if (!_.keyid.isEmpty()) {
            pos = appendStr(dst, pos, ",keyid=") orelse return null;
            const written = b64Encode(_.keyid.asBytes(), dst[pos..dst.len]) orelse return null;
            pos += written;
        }
        if (!_.data.isEmpty()) {
            pos = appendStr(dst, pos, ",data=") orelse return null;
            const written = b64Encode(_.data.asBytes(), dst[pos..dst.len]) orelse return null;
            pos += written;
        }
        return pos;
    }

    /// Parse a PHC parameter string (`m=...,t=...,p=...[,keyid=...][,data=...]`) into `Params`.
    pub static fn fromStr(s: []const u8): ParamsResult {
        if (s.len == 0) return ParamsResult.failure(Argon2Error.ParamsInvalid);
        let builder = ParamsBuilder.new();
        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != ',') {
                end += 1;
            }
            const pair = s[start..end];
            if (pair.len == 0) return ParamsResult.failure(Argon2Error.ParamsInvalid);

            // Split on '='
            let eq_pos: usize = 0;
            let found_eq = false;
            while (eq_pos < pair.len) {
                if (pair[eq_pos] == '=') {
                    found_eq = true;
                    break;
                }
                eq_pos += 1;
            }
            if (!found_eq || eq_pos == 0 || eq_pos + 1 >= pair.len) {
                return ParamsResult.failure(Argon2Error.ParamsInvalid);
            }
            const key = pair[0..eq_pos];
            const val = pair[eq_pos + 1..pair.len];

            if (bytesEqual(key, "m")) {
                const n = parseDecimalU32(val);
                if (n == null) return ParamsResult.failure(Argon2Error.ParamsInvalid);
                builder.mCost(n.?);
            } else if (bytesEqual(key, "t")) {
                const n = parseDecimalU32(val);
                if (n == null) return ParamsResult.failure(Argon2Error.ParamsInvalid);
                builder.tCost(n.?);
            } else if (bytesEqual(key, "p")) {
                const n = parseDecimalU32(val);
                if (n == null) return ParamsResult.failure(Argon2Error.ParamsInvalid);
                builder.pCost(n.?);
            } else if (bytesEqual(key, "keyid")) {
                const kr = KeyId.fromB64(val);
                if (!kr.ok) return ParamsResult.failure(kr.err);
                builder.keyid(kr.value);
            } else if (bytesEqual(key, "data")) {
                const dr = AssociatedData.fromB64(val);
                if (!dr.ok) return ParamsResult.failure(dr.err);
                builder.data(dr.value);
            } else {
                return ParamsResult.failure(Argon2Error.ParamsInvalid);
            }

            if (end >= s.len) break;
            start = end + 1;
        }
        return builder.build();
    }
}

/// Result wrapper for `Params` constructors and parsers.
pub struct ParamsResult {
    pub ok: bool,
    pub value: Params,
    pub err: Argon2Error,

    pub static fn success(v: Params): ParamsResult {
        return ParamsResult { ok: true, value: v, err: Argon2Error.ParamsInvalid };
    }

    pub static fn failure(e: Argon2Error): ParamsResult {
        return ParamsResult { ok: false, value: Params.default(), err: e };
    }
}

/// Builder for Argon2 `Params`.
pub struct ParamsBuilder {
    m_cost: u32,
    t_cost: u32,
    p_cost: u32,
    keyid_val: KeyId?,
    data_val: AssociatedData?,
    output_len_val: usize?,

    /// Create a new builder initialized with recommended default parameters.
    pub static fn new(): ParamsBuilder {
        return ParamsBuilder {
            m_cost: Params.DEFAULT_M_COST,
            t_cost: Params.DEFAULT_T_COST,
            p_cost: Params.DEFAULT_P_COST,
            keyid_val: null,
            data_val: null,
            output_len_val: null,
        };
    }

    /// Set memory size in kibibytes.
    pub fn mCost(*_, val: u32) {
        _.m_cost = val;
    }

    /// Set number of iterations.
    pub fn tCost(*_, val: u32) {
        _.t_cost = val;
    }

    /// Set degree of parallelism.
    pub fn pCost(*_, val: u32) {
        _.p_cost = val;
    }

    /// Set key identifier.
    pub fn keyid(*_, val: KeyId) {
        _.keyid_val = val;
    }

    /// Set associated data.
    pub fn data(*_, val: AssociatedData) {
        _.data_val = val;
    }

    /// Set output length in bytes.
    pub fn outputLen(*_, val: usize) {
        _.output_len_val = val;
    }

    /// Validate and construct the finished `Params`.
    pub fn build(): ParamsResult {
        const res = Params.new(_.m_cost, _.t_cost, _.p_cost, _.output_len_val);
        if (!res.ok) return res;
        let params = res.value;
        if (k := _.keyid_val) {
            params.keyid = k;
        }
        if (d := _.data_val) {
            params.data = d;
        }
        return ParamsResult.success(params);
    }
}

/// Internal helper: compare two byte slices.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Internal helper: append byte slice to `dst` at `pos`.
pub fn appendStr(dst: []u8, pos: usize, s: []const u8): usize? {
    if (pos + s.len > dst.len) return null;
    let i: usize = 0;
    while (i < s.len) {
        dst[pos + i] = s[i];
        i += 1;
    }
    return pos + s.len;
}

/// Internal helper: format unsigned decimal `u32` into `dst` at `pos`.
pub fn appendDecimalU32(dst: []u8, pos: usize, val: u32): usize? {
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
    if (pos + n > dst.len) return null;
    let i: usize = 0;
    while (i < n) {
        dst[pos + i] = tmp[n - 1 - i];
        i += 1;
    }
    return pos + n;
}

/// Internal helper: parse strict unsigned decimal `u32` (no leading zeros except `"0"`).
pub fn parseDecimalU32(s: []const u8): u32? {
    if (s.len == 0 || s.len > 10) return null;
    if (s.len > 1 && s[0] == '0') return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + u64(ch - '0');
        if (acc > 0xFFFFFFFF) return null;
        i += 1;
    }
    return acc as u32;
}

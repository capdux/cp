// packages/blake2b-simd/src/constants.cp
// Core constants, types, and low-level byte/word helpers for BLAKE2b and BLAKE2bp.

/// BLAKE2b word type (64-bit unsigned integer).
pub type Word = u64;
/// BLAKE2b byte counter type (128-bit unsigned integer).
pub type Count = u128;

/// Size of a BLAKE2b word in bytes (8).
pub const WORD_BYTES: usize = 8;
/// The max hash length in bytes (64).
pub const OUTBYTES: usize = 8 * WORD_BYTES;
/// The max key length in bytes (64).
pub const KEYBYTES: usize = 8 * WORD_BYTES;
/// The max salt length in bytes (16).
pub const SALTBYTES: usize = 2 * WORD_BYTES;
/// The max personalization length in bytes (16).
pub const PERSONALBYTES: usize = 2 * WORD_BYTES;
/// The number of input bytes passed to each call to the compression function (128).
pub const BLOCKBYTES: usize = 16 * WORD_BYTES;
/// Parallelism degree of BLAKE2bp (4 leaves).
pub const BLAKE2BP_DEGREE: usize = 4;

/// BLAKE2b initialization vector (fractional parts of sqrt of first 8 primes, same as SHA-512).
pub const IV: [8]u64 = [
    0x6A09E667F3BCC908,
    0xBB67AE8584CAA73B,
    0x3C6EF372FE94F82B,
    0xA54FF53A5F1D36F1,
    0x510E527FADE682D1,
    0x9B05688C2B3E6C1F,
    0x1F83D9ABFB41BD6B,
    0x5BE0CD19137E2179,
];

/// BLAKE2b 12-round message schedule permutation table.
pub const SIGMA: [12][16]u8 = [
    [ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 ],
    [ 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 ],
    [ 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 ],
    [ 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 ],
    [ 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 ],
    [ 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 ],
    [ 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 ],
    [ 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 ],
    [ 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 ],
    [ 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 ],
    [ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 ],
    [ 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 ],
];

/// Rotate a 64-bit word right by `shift` bits (`1 <= shift <= 63`).
pub fn rotr64(x: u64, shift: u6): u64 {
    const neg: u6 = @as(u6, @intCast(64 - @as(u7, @intCast(shift))));
    return (x >> shift) | (x << neg);
}

/// Read a little-endian 64-bit word from `bytes[offset..offset + 8]`.
pub fn readLeU64(bytes: []const u8, offset: usize): u64 {
    const b0: u64 = @as(u64, @intCast(bytes[offset]));
    const b1: u64 = @as(u64, @intCast(bytes[offset + 1]));
    const b2: u64 = @as(u64, @intCast(bytes[offset + 2]));
    const b3: u64 = @as(u64, @intCast(bytes[offset + 3]));
    const b4: u64 = @as(u64, @intCast(bytes[offset + 4]));
    const b5: u64 = @as(u64, @intCast(bytes[offset + 5]));
    const b6: u64 = @as(u64, @intCast(bytes[offset + 6]));
    const b7: u64 = @as(u64, @intCast(bytes[offset + 7]));
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24) | (b4 << 32) | (b5 << 40) | (b6 << 48) | (b7 << 56);
}

/// Write a little-endian 64-bit word into `dest[offset..offset + 8]`.
pub fn writeLeU64(dest: []u8, offset: usize, val: u64) {
    dest[offset] = @as(u8, @intCast(val & 0xFF));
    dest[offset + 1] = @as(u8, @intCast((val >> 8) & 0xFF));
    dest[offset + 2] = @as(u8, @intCast((val >> 16) & 0xFF));
    dest[offset + 3] = @as(u8, @intCast((val >> 24) & 0xFF));
    dest[offset + 4] = @as(u8, @intCast((val >> 32) & 0xFF));
    dest[offset + 5] = @as(u8, @intCast((val >> 40) & 0xFF));
    dest[offset + 6] = @as(u8, @intCast((val >> 48) & 0xFF));
    dest[offset + 7] = @as(u8, @intCast((val >> 56) & 0xFF));
}

/// Serialize 8 BLAKE2b state words into 64 little-endian output bytes.
pub fn stateWordsToBytes(state_words: *const [8]u64): [OUTBYTES]u8 {
    let bytes: [OUTBYTES]u8 = [0; OUTBYTES];
    let i: usize = 0;
    while (i < 8) {
        writeLeU64(bytes[0..], i * WORD_BYTES, state_words[i]);
        i += 1;
    }
    return bytes;
}

/// Constant-time equality comparison for two byte slices.
///
/// Returns `false` immediately if lengths differ, otherwise folds XOR across all bytes.
pub fn constantTimeEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}

/// Copy `src` bytes into `dst[0..src.len]`.
pub fn copyBytes(dst: []u8, src: []const u8) {
    let i: usize = 0;
    while (i < src.len) {
        dst[i] = src[i];
        i += 1;
    }
}

/// Lowercase hex digit lookup table.
pub const HEX_DIGITS: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Fixed-capacity stack hex string for finalized BLAKE2b hashes (`<= 128` ASCII bytes).
pub struct HexString {
    buf: [2 * OUTBYTES]u8,
    len_bytes: usize,

    pub static fn fromBytes(bytes: []const u8): HexString {
        let out: [2 * OUTBYTES]u8 = [0; 2 * OUTBYTES];
        let n = bytes.len;
        if (n > OUTBYTES) n = OUTBYTES;
        let i: usize = 0;
        while (i < n) {
            const b = bytes[i];
            out[i * 2] = HEX_DIGITS[@as(usize, @intCast(b >> 4))];
            out[i * 2 + 1] = HEX_DIGITS[@as(usize, @intCast(b & 0x0F))];
            i += 1;
        }
        return HexString {
            buf: out,
            len_bytes: n * 2,
        };
    }

    /// Returns the hex string as a byte slice.
    pub fn asStr(): []const u8 {
        return _.buf[0.._.len_bytes];
    }

    /// Returns the length in hex characters.
    pub fn len(): usize {
        return _.len_bytes;
    }

    /// Equality comparison against a byte slice.
    pub fn eqStr(other: []const u8): bool {
        if (_.len_bytes != other.len) return false;
        let i: usize = 0;
        while (i < _.len_bytes) {
            if (_.buf[i] != other[i]) return false;
            i += 1;
        }
        return true;
    }
}

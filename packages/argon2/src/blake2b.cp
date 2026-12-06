// packages/argon2/src/blake2b.cp — Pure-CP RFC 7693 BLAKE2b & RFC 9106 Blake2b-Long (H')
// Ported from RustCrypto argon2 0.6.0 `src/blake2b_long.rs` with self-contained BLAKE2b core.

import { Argon2Error } from "./error.cp";
import { u32ToLeBytes } from "./algorithm.cp";

/// BLAKE2b initialization vector (identical to SHA-512 IV, RFC 7693 Section 2.6).
const BLAKE2B_IV: [8]u64 = [
    0x6a09e667f3bcc908,
    0xbb67ae8584caa73b,
    0x3c6ef372fe94f82b,
    0xa54ff53a5f1d36f1,
    0x510e527fade682d1,
    0x9b05688c2b3e6c1f,
    0x1f83d9abfb41bd6b,
    0x5be0cd19137e2179,
];

/// BLAKE2b message schedule permutations (RFC 7693 Section 2.7, 12 rounds).
const BLAKE2B_SIGMA: [12][16]u8 = [
    [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
    [14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3],
    [11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4],
    [7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8],
    [9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13],
    [2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9],
    [12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11],
    [13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10],
    [6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5],
    [10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0],
    [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15],
    [14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3],
];

/// Right-rotate a 64-bit unsigned integer by `n` bits (`1..63`).
fn rotr64(x: u64, n: u6): u64 {
    const inv: u6 = (64 - u32(n)) as u6;
    return (x >> n) | (x << inv);
}

/// Read a little-endian `u64` from 8 bytes starting at `src[off]`.
fn loadLe64(src: []const u8, off: usize): u64 {
    return u64(src[off])
        | (u64(src[off + 1]) << 8)
        | (u64(src[off + 2]) << 16)
        | (u64(src[off + 3]) << 24)
        | (u64(src[off + 4]) << 32)
        | (u64(src[off + 5]) << 40)
        | (u64(src[off + 6]) << 48)
        | (u64(src[off + 7]) << 56);
}

/// Write a `u64` in little-endian order into `dst[off..off+8]`.
fn storeLe64(dst: []u8, off: usize, v: u64) {
    dst[off] = (v & 0xFF) as u8;
    dst[off + 1] = ((v >> 8) & 0xFF) as u8;
    dst[off + 2] = ((v >> 16) & 0xFF) as u8;
    dst[off + 3] = ((v >> 24) & 0xFF) as u8;
    dst[off + 4] = ((v >> 32) & 0xFF) as u8;
    dst[off + 5] = ((v >> 40) & 0xFF) as u8;
    dst[off + 6] = ((v >> 48) & 0xFF) as u8;
    dst[off + 7] = ((v >> 56) & 0xFF) as u8;
}

/// BLAKE2b mixing function G (RFC 7693 Section 3.1).
fn blake2bG(v: *[16]u64, a: usize, b: usize, c: usize, d: usize, x: u64, y: u64) {
    v[a] = v[a] +% v[b] +% x;
    v[d] = rotr64(v[d] ^ v[a], 32);
    v[c] = v[c] +% v[d];
    v[b] = rotr64(v[b] ^ v[c], 24);
    v[a] = v[a] +% v[b] +% y;
    v[d] = rotr64(v[d] ^ v[a], 16);
    v[c] = v[c] +% v[d];
    v[b] = rotr64(v[b] ^ v[c], 63);
}

/// Streaming RFC 7693 BLAKE2b hasher supporting variable output sizes from 1 to 64 bytes.
pub struct Blake2b {
    /// Internal chaining state (8 x 64-bit words).
    h: [8]u64,
    /// Byte counter low 64 bits.
    t0: u64,
    /// Byte counter high 64 bits.
    t1: u64,
    /// 128-byte input block buffer.
    buf: [128]u8,
    /// Number of buffered bytes currently in `buf`.
    buf_len: usize,
    /// Configured digest output length (`1..=64`).
    out_len: usize,

    /// Maximum BLAKE2b output size in bytes (64 bytes = 512 bits).
    pub const MAX_OUTPUT_LEN: usize = 64;

    /// BLAKE2b compression block size in bytes.
    pub const BLOCK_LEN: usize = 128;

    /// Create a new unkeyed BLAKE2b hasher with variable output length `out_len` (`1..=64`).
    pub static fn newVar(out_len: usize): Blake2b {
        let len = out_len;
        if (len == 0) len = 1;
        if (len > 64) len = 64;
        let h: [8]u64 = BLAKE2B_IV;
        // Parameter block word 0: fanout=1, depth=1, digest_len=len
        h[0] = h[0] ^ (0x01010000 | u64(len));
        return Blake2b {
            h: h,
            t0: 0,
            t1: 0,
            buf: [0; 128],
            buf_len: 0,
            out_len: len,
        };
    }

    /// Create a new BLAKE2b-512 hasher (64-byte output).
    pub static fn new512(): Blake2b {
        return Blake2b.newVar(64);
    }

    /// Internal compression function F (RFC 7693 Section 3.2).
    fn compress(*_, block: []const u8, last: bool) {
        let v: [16]u64 = [0; 16];
        let m: [16]u64 = [0; 16];
        let i: usize = 0;
        while (i < 8) {
            v[i] = _.h[i];
            v[i + 8] = BLAKE2B_IV[i];
            i += 1;
        }

        v[12] = v[12] ^ _.t0;
        v[13] = v[13] ^ _.t1;
        if (last) {
            v[14] = ~v[14];
        }

        i = 0;
        while (i < 16) {
            m[i] = loadLe64(block, i * 8);
            i += 1;
        }

        let r: usize = 0;
        while (r < 12) {
            const s = BLAKE2B_SIGMA[r];
            blake2bG(*v, 0, 4, 8, 12, m[usize(s[0])], m[usize(s[1])]);
            blake2bG(*v, 1, 5, 9, 13, m[usize(s[2])], m[usize(s[3])]);
            blake2bG(*v, 2, 6, 10, 14, m[usize(s[4])], m[usize(s[5])]);
            blake2bG(*v, 3, 7, 11, 15, m[usize(s[6])], m[usize(s[7])]);
            blake2bG(*v, 0, 5, 10, 15, m[usize(s[8])], m[usize(s[9])]);
            blake2bG(*v, 1, 6, 11, 12, m[usize(s[10])], m[usize(s[11])]);
            blake2bG(*v, 2, 7, 8, 13, m[usize(s[12])], m[usize(s[13])]);
            blake2bG(*v, 3, 4, 9, 14, m[usize(s[14])], m[usize(s[15])]);
            r += 1;
        }

        i = 0;
        while (i < 8) {
            _.h[i] = _.h[i] ^ v[i] ^ v[i + 8];
            i += 1;
        }
    }

    /// Increment the 128-bit byte counter by `inc`.
    fn addCounter(*_, inc: u64) {
        const next = _.t0 +% inc;
        if (next < _.t0) {
            _.t1 = _.t1 +% 1;
        }
        _.t0 = next;
    }

    /// Absorb input bytes into the BLAKE2b state.
    pub fn update(*_, input: []const u8) {
        let pos: usize = 0;
        while (pos < input.len) {
            if (_.buf_len == 128) {
                _.addCounter(128);
                _.compress(_.buf[0..128], false);
                _.buf_len = 0;
            }
            const space = 128 - _.buf_len;
            const rem = input.len - pos;
            const take = if (rem < space) rem else space;
            let k: usize = 0;
            while (k < take) {
                _.buf[_.buf_len + k] = input[pos + k];
                k += 1;
            }
            _.buf_len += take;
            pos += take;
        }
    }

    /// Finalize the hash and write `out_len` bytes into `out[0..out_len]`.
    pub fn finalizeInto(*_, out: []u8) {
        _.addCounter(u64(_.buf_len));
        let i: usize = _.buf_len;
        while (i < 128) {
            _.buf[i] = 0;
            i += 1;
        }
        _.compress(_.buf[0..128], true);

        let full: [64]u8 = [0; 64];
        i = 0;
        while (i < 8) {
            storeLe64(full[0..64], i * 8, _.h[i]);
            i += 1;
        }

        const n = if (out.len < _.out_len) out.len else _.out_len;
        i = 0;
        while (i < n) {
            out[i] = full[i];
            i += 1;
        }
    }

    /// Finalize a BLAKE2b-512 hasher and return the 64-byte digest.
    pub fn finalize512(*_): [64]u8 {
        let out: [64]u8 = [0; 64];
        _.finalizeInto(out[0..64]);
        return out;
    }

    /// Convenience one-shot BLAKE2b-512 digest.
    pub static fn digest512(data: []const u8): [64]u8 {
        let h = Blake2b.new512();
        h.update(data);
        return h.finalize512();
    }
}

/// RFC 9106 Section 3.3 variable-length hash function `H'` (`blake2b_long`).
///
/// Computes an arbitrary-length output `out` from a sequence of input slices
/// (`inputs`) by prefixing `u32(out.len).to_le_bytes()` and chaining BLAKE2b-512
/// blocks when `out.len > 64`.
pub fn blake2bLong(inputs: []const []const u8, out: []u8): Argon2Error? {
    if (out.len == 0) {
        return Argon2Error.OutputTooShort;
    }
    if (out.len > 0xFFFFFFFF) {
        return Argon2Error.OutputTooLong;
    }

    const len_bytes = u32ToLeBytes(out.len as u32);

    // Direct BLAKE2b when output fits in <= 64 bytes.
    if (out.len <= 64) {
        let hasher = Blake2b.newVar(out.len);
        hasher.update(len_bytes[0..4]);
        let idx: usize = 0;
        while (idx < inputs.len) {
            hasher.update(inputs[idx]);
            idx += 1;
        }
        hasher.finalizeInto(out);
        return null;
    }

    // Longer hashes: compute initial 64-byte V_1 = BLAKE2b-512(le32(out.len) || inputs).
    const half_hash_len: usize = 32;
    let init_hasher = Blake2b.new512();
    init_hasher.update(len_bytes[0..4]);
    let idx: usize = 0;
    while (idx < inputs.len) {
        init_hasher.update(inputs[idx]);
        idx += 1;
    }
    let last_output: [64]u8 = init_hasher.finalize512();

    // Write first 32 bytes of V_1.
    let k: usize = 0;
    while (k < half_hash_len) {
        out[k] = last_output[k];
        k += 1;
    }
    let out_pos: usize = half_hash_len;

    // Chain V_i = BLAKE2b-512(V_{i-1}) while more than 64 bytes remain.
    while (out.len - out_pos > 64) {
        last_output = Blake2b.digest512(last_output[0..64]);
        k = 0;
        while (k < half_hash_len) {
            out[out_pos + k] = last_output[k];
            k += 1;
        }
        out_pos += half_hash_len;
    }

    // Final variable-length block of remaining bytes (1..=64).
    const rem = out.len - out_pos;
    let final_hasher = Blake2b.newVar(rem);
    final_hasher.update(last_output[0..64]);
    final_hasher.finalizeInto(out[out_pos..out.len]);
    return null;
}

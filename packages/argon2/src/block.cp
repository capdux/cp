// packages/argon2/src/block.cp — Argon2 1 KiB memory block & Blake2b-style compression G
// Ported 1:1 from RustCrypto argon2 0.6.0 `src/block.rs`

/// Lower 32-bit truncation mask used in RFC 9106 `G_B` multiplication.
const TRUNC: u64 = 0xFFFFFFFF;

/// Right-rotate a 64-bit unsigned integer by `n` bits (`1..63`).
fn rotr64(x: u64, n: u6): u64 {
    const inv: u6 = (64 - u32(n)) as u6;
    return (x >> n) | (x << inv);
}

/// RFC 9106 Section 3.6 quarter-round `G_B(a, b, c, d)` on 4 indices of a 128-word block.
fn permuteStep(w: *[128]u64, ia: usize, ib: usize, ic: usize, id: usize) {
    let a = w[ia];
    let b = w[ib];
    let c = w[ic];
    let d = w[id];

    a = a +% b +% (2 *% ((a & TRUNC) *% (b & TRUNC)));
    d = rotr64(d ^ a, 32);
    c = c +% d +% (2 *% ((c & TRUNC) *% (d & TRUNC)));
    b = rotr64(b ^ c, 24);

    a = a +% b +% (2 *% ((a & TRUNC) *% (b & TRUNC)));
    d = rotr64(d ^ a, 16);
    c = c +% d +% (2 *% ((c & TRUNC) *% (d & TRUNC)));
    b = rotr64(b ^ c, 63);

    w[ia] = a;
    w[ib] = b;
    w[ic] = c;
    w[id] = d;
}

/// Apply the 16-word Argon2 permutation `P` to 16 indexed words of `w`.
fn permute16(
    w: *[128]u64,
    idx0: usize, idx1: usize, idx2: usize, idx3: usize,
    idx4: usize, idx5: usize, idx6: usize, idx7: usize,
    idx8: usize, idx9: usize, idx10: usize, idx11: usize,
    idx12: usize, idx13: usize, idx14: usize, idx15: usize,
) {
    permuteStep(w, idx0, idx4, idx8, idx12);
    permuteStep(w, idx1, idx5, idx9, idx13);
    permuteStep(w, idx2, idx6, idx10, idx14);
    permuteStep(w, idx3, idx7, idx11, idx15);
    permuteStep(w, idx0, idx5, idx10, idx15);
    permuteStep(w, idx1, idx6, idx11, idx12);
    permuteStep(w, idx2, idx7, idx8, idx13);
    permuteStep(w, idx3, idx4, idx9, idx14);
}

/// Read a little-endian `u64` from 8 bytes starting at `src[off]`.
fn readLe64(src: []const u8, off: usize): u64 {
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
fn writeLe64(dst: []u8, off: usize, v: u64) {
    dst[off] = (v & 0xFF) as u8;
    dst[off + 1] = ((v >> 8) & 0xFF) as u8;
    dst[off + 2] = ((v >> 16) & 0xFF) as u8;
    dst[off + 3] = ((v >> 24) & 0xFF) as u8;
    dst[off + 4] = ((v >> 32) & 0xFF) as u8;
    dst[off + 5] = ((v >> 40) & 0xFF) as u8;
    dst[off + 6] = ((v >> 48) & 0xFF) as u8;
    dst[off + 7] = ((v >> 56) & 0xFF) as u8;
}

/// Structure for the 1 KiB Argon2 memory block implemented as 128 64-bit words.
pub struct Block {
    /// 128 x `u64` words (= 1024 bytes).
    pub words: [128]u64,

    /// Memory block size in bytes (1 KiB).
    pub const SIZE: usize = 1024;

    /// Number of 64-bit words per block.
    pub const WORDS: usize = 128;

    /// Returns a `Block` initialized with zeros.
    pub static fn new(): Block {
        return Block { words: [0; 128] };
    }

    /// Returns a default zero-initialized `Block`.
    pub static fn default(): Block {
        return Block.new();
    }

    /// Load a block from a 1024-byte little-endian byte slice.
    pub fn load(*_, input: []const u8) {
        let i: usize = 0;
        while (i < 128) {
            _.words[i] = readLe64(input, i * 8);
            i += 1;
        }
    }

    /// Serialize this block as 1024 little-endian bytes into `out[0..1024]`.
    pub fn store(out: []u8) {
        let i: usize = 0;
        while (i < 128) {
            writeLe64(out, i * 8, _.words[i]);
            i += 1;
        }
    }

    /// XOR this block in-place with `rhs` (`self ^= rhs`).
    pub fn xorAssign(*_, rhs: Block) {
        let i: usize = 0;
        while (i < 128) {
            _.words[i] = _.words[i] ^ rhs.words[i];
            i += 1;
        }
    }

    /// Return a new block equal to `self ^ rhs`.
    pub fn bitxor(rhs: Block): Block {
        let out = Block.new();
        let i: usize = 0;
        while (i < 128) {
            out.words[i] = _.words[i] ^ rhs.words[i];
            i += 1;
        }
        return out;
    }

    /// Overwrite all 128 words with zeros (matches `Zeroize` for `Block`).
    pub fn zeroize(*_) {
        let i: usize = 0;
        while (i < 128) {
            _.words[i] = 0;
            i += 1;
        }
    }

    /// RFC 9106 Section 3.5 compression function `G(rhs, lhs)`.
    ///
    /// Computes `R = rhs ^ lhs`, applies the Blake2b-based permutation `P`
    /// row-wise across eight 128-byte rows, then column-wise across eight
    /// 128-byte columns, and returns `Z ^ R`.
    pub static fn compress(rhs: Block, lhs: Block): Block {
        const r = rhs.bitxor(lhs);
        let q = r;

        // Apply permutations rowwise (8 rows x 16 words)
        let row: usize = 0;
        while (row < 8) {
            const base = row * 16;
            permute16(
                *q.words,
                base + 0, base + 1, base + 2, base + 3,
                base + 4, base + 5, base + 6, base + 7,
                base + 8, base + 9, base + 10, base + 11,
                base + 12, base + 13, base + 14, base + 15,
            );
            row += 1;
        }

        // Apply permutations columnwise (8 columns x 16 words)
        let col: usize = 0;
        while (col < 8) {
            const b = col * 2;
            permute16(
                *q.words,
                b + 0, b + 1,
                b + 16, b + 17,
                b + 32, b + 33,
                b + 48, b + 49,
                b + 64, b + 65,
                b + 80, b + 81,
                b + 96, b + 97,
                b + 112, b + 113,
            );
            col += 1;
        }

        q.xorAssign(r);
        return q;
    }
}

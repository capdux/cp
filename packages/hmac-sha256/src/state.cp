// FIPS 180-4 SHA-256 block compression state and big-endian word helpers
// (crates.io/hmac-sha256/src/lib.rs :: load_be, store_be, W, State).

/// Initial hash values H(0) for SHA-256 (first 32 bits of fractional parts of square roots of first 8 primes).
pub const SHA256_IV: [8]u32 = [
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
];

/// SHA-256 round constants K[0..64] (first 32 bits of fractional parts of cube roots of first 64 primes).
pub const SHA256_K: [64]u32 = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

/// Reads a big-endian `u32` from `base[offset .. offset + 4]`.
pub fn loadBe(base: []const u8, offset: usize): u32 {
    return (u32(base[offset]) << 24)
        | (u32(base[offset + 1]) << 16)
        | (u32(base[offset + 2]) << 8)
        | u32(base[offset + 3]);
}

/// Writes a big-endian `u32` into `base[offset .. offset + 4]`.
pub fn storeBe(base: []u8, offset: usize, x: u32) {
    base[offset] = u8((x >> 24) & 0xFF);
    base[offset + 1] = u8((x >> 16) & 0xFF);
    base[offset + 2] = u8((x >> 8) & 0xFF);
    base[offset + 3] = u8(x & 0xFF);
}

fn rotr32(x: u32, n: u5): u32 {
    return (x >> n) | (x << (0 -% n));
}

fn shaCh(x: u32, y: u32, z: u32): u32 {
    return (x & y) ^ (~x & z);
}

fn shaMaj(x: u32, y: u32, z: u32): u32 {
    return (x & y) ^ (x & z) ^ (y & z);
}

fn shaSigma0(x: u32): u32 {
    return rotr32(x, 2) ^ rotr32(x, 13) ^ rotr32(x, 22);
}

fn shaSigma1(x: u32): u32 {
    return rotr32(x, 6) ^ rotr32(x, 11) ^ rotr32(x, 25);
}

fn shaSmallSigma0(x: u32): u32 {
    return rotr32(x, 7) ^ rotr32(x, 18) ^ (x >> 3);
}

fn shaSmallSigma1(x: u32): u32 {
    return rotr32(x, 17) ^ rotr32(x, 19) ^ (x >> 10);
}

/// Low-level 256-bit SHA-256 compression state (`State([u32; 8])`) for midstate and
/// raw 64-byte block compression per FIPS 180-4.
pub struct BlockState {
    pub h: [8]u32,

    /// Creates a new `BlockState` initialized with the standard SHA-256 IV.
    pub static fn new(): BlockState {
        return BlockState { h: SHA256_IV };
    }

    /// Creates a `BlockState` from an explicit 8-word midstate.
    pub static fn fromMidstate(words: [8]u32): BlockState {
        return BlockState { h: words };
    }

    /// Compresses a single 64-byte block into the state.
    pub fn compressBlock(*_, block: []const u8) {
        let w: [64]u32 = undefined;
        for (i of 0..16) {
            w[i] = loadBe(block, @as(usize, @intCast(i)) * 4);
        }
        for (i of 16..64) {
            w[i] = shaSmallSigma1(w[i - 2]) +% w[i - 7] +% shaSmallSigma0(w[i - 15]) +% w[i - 16];
        }

        let a = _.h[0];
        let b = _.h[1];
        let c = _.h[2];
        let d = _.h[3];
        let e = _.h[4];
        let f = _.h[5];
        let g = _.h[6];
        let h_val = _.h[7];

        for (i of 0..64) {
            const t1 = h_val +% shaSigma1(e) +% shaCh(e, f, g) +% SHA256_K[i] +% w[i];
            const t2 = shaSigma0(a) +% shaMaj(a, b, c);
            h_val = g;
            g = f;
            f = e;
            e = d +% t1;
            d = c;
            c = b;
            b = a;
            a = t1 +% t2;
        }

        _.h[0] +%= a;
        _.h[1] +%= b;
        _.h[2] +%= c;
        _.h[3] +%= d;
        _.h[4] +%= e;
        _.h[5] +%= f;
        _.h[6] +%= g;
        _.h[7] +%= h_val;
    }

    /// Compresses all complete 64-byte blocks from `input` and returns the remaining byte count (< 64).
    pub fn compressBlocks(*_, input: []const u8): usize {
        let offset: usize = 0;
        while (offset + 64 <= input.len) {
            _.compressBlock(input[offset .. offset + 64]);
            offset += 64;
        }
        return input.len - offset;
    }

    /// Serializes the 8 state words in big-endian byte order into `out`.
    pub fn store(out: *[32]u8) {
        for (i of 0..8) {
            storeBe(out[0..32], @as(usize, @intCast(i)) * 4, _.h[i]);
        }
    }
}

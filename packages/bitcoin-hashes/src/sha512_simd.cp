// Pure-CP SHA-512 64-bit compression core and 2-way `@Vector(2, u64)` SIMD batch engine
// (`sha512CompressBlock`, `Sha512Midstate`, `sha512Batch2`, `sha512_256Batch2`).
// Mirrors `bitcoin_hashes::sha512::crypto` with portable SIMD lane parallelism.

const std = @import("std");
import { Sha512Hash, Sha512_256Hash, SHA512_LEN, SHA512_BLOCK_SIZE, SHA512_256_LEN } from "./sha512.cp";
import { ctEq64 } from "./cmp.cp";
import { encodeHexLower } from "./hex_codec.cp";

type Vec2u64 = @Vector(2, u64);
type Shift2u6 = @Vector(2, u6);

const SHA512_K: [80]u64 = [
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc,
    0x3956c25bf348b538, 0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118,
    0xd807aa98a3030242, 0x12835b0145706fbe, 0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2,
    0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235, 0xc19bf174cf692694,
    0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65,
    0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5,
    0x983e5152ee66dfab, 0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4,
    0xc6e00bf33da88fc2, 0xd5a79147930aa725, 0x06ca6351e003826f, 0x142929670a0e6e70,
    0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed, 0x53380d139d95b3df,
    0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30,
    0xd192e819d6ef5218, 0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8,
    0x19a4c116b8d2d0c8, 0x1e376c085141ab53, 0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8,
    0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373, 0x682e6ff3d6b2b8a3,
    0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
    0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b,
    0xca273eceea26619c, 0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178,
    0x06f067aa72176fba, 0x0a637dc5a2c898a6, 0x113f9804bef90dae, 0x1b710b35131c471b,
    0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc, 0x431d67c49c100d4c,
    0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817,
];

const SHA512_IV: [8]u64 = [
    0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
    0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179,
];

const SHA512_256_IV: [8]u64 = [
    0x22312194fc2bf72c, 0x9f555fa3c84c64c2, 0x2393b86b6f53b151, 0x963877195940eabd,
    0x96283ee2a88effe3, 0xbe5e1e2553863992, 0x2b0199fc2c85b8aa, 0x0eb72ddc81c52ca2,
];

fn rotr64(x: u64, n: u6): u64 {
    return std.math.rotr(u64, x, n);
}

fn rotrVec2(x: Vec2u64, comptime n: u6): Vec2u64 {
    const lshift: u6 = @intCast(64 - @as(u7, n));
    const sr: Shift2u6 = @splat(n);
    const sl: Shift2u6 = @splat(lshift);
    return (x >> sr) | (x << sl);
}

fn readBe64(b: []const u8, off: usize): u64 {
    return (@as(u64, b[off]) << 56)
        | (@as(u64, b[off + 1]) << 48)
        | (@as(u64, b[off + 2]) << 40)
        | (@as(u64, b[off + 3]) << 32)
        | (@as(u64, b[off + 4]) << 24)
        | (@as(u64, b[off + 5]) << 16)
        | (@as(u64, b[off + 6]) << 8)
        | @as(u64, b[off + 7]);
}

fn writeBe64(dst: []u8, off: usize, v: u64) {
    dst[off] = @intCast((v >> 56) & 0xff);
    dst[off + 1] = @intCast((v >> 48) & 0xff);
    dst[off + 2] = @intCast((v >> 40) & 0xff);
    dst[off + 3] = @intCast((v >> 32) & 0xff);
    dst[off + 4] = @intCast((v >> 24) & 0xff);
    dst[off + 5] = @intCast((v >> 16) & 0xff);
    dst[off + 6] = @intCast((v >> 8) & 0xff);
    dst[off + 7] = @intCast(v & 0xff);
}

fn padSingleSha512Block(input: []const u8, out: *[SHA512_BLOCK_SIZE]u8) {
    @memset(out, 0);
    if (input.len > 0) {
        @memcpy(out[0..input.len], input);
    }
    out[input.len] = 0x80;
    const bit_len: u64 = @as(u64, input.len) * 8;
    writeBe64(out, 120, bit_len);
}

/// Compresses a single 128-byte SHA-512 block into `state`.
pub fn sha512CompressBlock(state: *[8]u64, block: []const u8) {
    let w: [80]u64 = undefined;
    for (i of 0..16) {
        w[i] = readBe64(block, @as(usize, @intCast(i)) * 8);
    }
    for (i of 16..80) {
        const s0 = rotr64(w[i - 15], 1) ^ rotr64(w[i - 15], 8) ^ (w[i - 15] >> 7);
        const s1 = rotr64(w[i - 2], 19) ^ rotr64(w[i - 2], 61) ^ (w[i - 2] >> 6);
        w[i] = w[i - 16] +% s0 +% w[i - 7] +% s1;
    }

    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];
    let f = state[5];
    let g = state[6];
    let h = state[7];

    for (i of 0..80) {
        const S1 = rotr64(e, 14) ^ rotr64(e, 18) ^ rotr64(e, 41);
        const ch = (e & f) ^ ((~e) & g);
        const temp1 = h +% S1 +% ch +% SHA512_K[i] +% w[i];
        const S0 = rotr64(a, 28) ^ rotr64(a, 34) ^ rotr64(a, 39);
        const maj = (a & b) ^ (a & c) ^ (b & c);
        const temp2 = S0 +% maj;

        h = g;
        g = f;
        f = e;
        e = d +% temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 +% temp2;
    }

    state[0] +%= a;
    state[1] +%= b;
    state[2] +%= c;
    state[3] +%= d;
    state[4] +%= e;
    state[5] +%= f;
    state[6] +%= g;
    state[7] +%= h;
}

/// Compresses 2 independent 128-byte SHA-512 blocks in parallel using `@Vector(2, u64)`.
pub fn sha512Compress2Way(state: *[8]Vec2u64, blocks: *const [2][SHA512_BLOCK_SIZE]u8) {
    let w: [80]Vec2u64 = undefined;
    for (i of 0..16) {
        const tmp: [2]u64 = [
            readBe64(&blocks[0], @as(usize, @intCast(i)) * 8),
            readBe64(&blocks[1], @as(usize, @intCast(i)) * 8),
        ];
        w[i] = tmp;
    }
    const sh7: Shift2u6 = @splat(7);
    const sh6: Shift2u6 = @splat(6);
    for (i of 16..80) {
        const s0 = rotrVec2(w[i - 15], 1) ^ rotrVec2(w[i - 15], 8) ^ (w[i - 15] >> sh7);
        const s1 = rotrVec2(w[i - 2], 19) ^ rotrVec2(w[i - 2], 61) ^ (w[i - 2] >> sh6);
        w[i] = w[i - 16] +% s0 +% w[i - 7] +% s1;
    }

    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];
    let f = state[5];
    let g = state[6];
    let h = state[7];

    for (i of 0..80) {
        const S1 = rotrVec2(e, 14) ^ rotrVec2(e, 18) ^ rotrVec2(e, 41);
        const ch = (e & f) ^ ((~e) & g);
        const kv: Vec2u64 = @splat(SHA512_K[i]);
        const temp1 = h +% S1 +% ch +% kv +% w[i];
        const S0 = rotrVec2(a, 28) ^ rotrVec2(a, 34) ^ rotrVec2(a, 39);
        const maj = (a & b) ^ (a & c) ^ (b & c);
        const temp2 = S0 +% maj;

        h = g;
        g = f;
        f = e;
        e = d +% temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 +% temp2;
    }

    state[0] +%= a;
    state[1] +%= b;
    state[2] +%= c;
    state[3] +%= d;
    state[4] +%= e;
    state[5] +%= f;
    state[6] +%= g;
    state[7] +%= h;
}

/// Computes 2 SHA-512 hashes in parallel using 2-lane SIMD (inputs `<= 111` bytes).
pub fn sha512Batch2(inputs: [2][]const u8): [2]Sha512Hash {
    if (inputs[0].len > 111 || inputs[1].len > 111) {
        return [Sha512Hash.hash(inputs[0]), Sha512Hash.hash(inputs[1])];
    }
    let blocks: [2][SHA512_BLOCK_SIZE]u8 = undefined;
    padSingleSha512Block(inputs[0], &blocks[0]);
    padSingleSha512Block(inputs[1], &blocks[1]);

    let state: [8]Vec2u64 = undefined;
    for (i of 0..8) {
        state[i] = @splat(SHA512_IV[i]);
    }
    sha512Compress2Way(&state, &blocks);

    let out: [2]Sha512Hash = undefined;
    for (lane of 0..2) {
        for (i of 0..8) {
            const sv: [2]u64 = state[i];
            writeBe64(&out[lane].bytes, @as(usize, @intCast(i)) * 8, sv[@as(usize, @intCast(lane))]);
        }
    }
    return out;
}

/// Computes 2 SHA-512/256 hashes in parallel using 2-lane SIMD (inputs `<= 111` bytes).
pub fn sha512_256Batch2(inputs: [2][]const u8): [2]Sha512_256Hash {
    if (inputs[0].len > 111 || inputs[1].len > 111) {
        return [Sha512_256Hash.hash(inputs[0]), Sha512_256Hash.hash(inputs[1])];
    }
    let blocks: [2][SHA512_BLOCK_SIZE]u8 = undefined;
    padSingleSha512Block(inputs[0], &blocks[0]);
    padSingleSha512Block(inputs[1], &blocks[1]);

    let state: [8]Vec2u64 = undefined;
    for (i of 0..8) {
        state[i] = @splat(SHA512_256_IV[i]);
    }
    sha512Compress2Way(&state, &blocks);

    let out: [2]Sha512_256Hash = undefined;
    for (lane of 0..2) {
        for (i of 0..4) {
            const sv: [2]u64 = state[i];
            writeBe64(&out[lane].bytes, @as(usize, @intCast(i)) * 8, sv[@as(usize, @intCast(lane))]);
        }
    }
    return out;
}

/// Intermediate 64-byte SHA-512 midstate snapshot (`bytes_hashed` must be a multiple of 128).
pub struct Sha512Midstate {
    pub bytes: [SHA512_LEN]u8,
    pub bytes_hashed: u64,

    pub static fn fromState(st: [8]u64, bytes_hashed: u64): Sha512Midstate {
        let out: [SHA512_LEN]u8 = undefined;
        for (i of 0..8) {
            writeBe64(&out, @as(usize, @intCast(i)) * 8, st[i]);
        }
        return Sha512Midstate{ .bytes = out, .bytes_hashed = bytes_hashed };
    }

    pub fn toHex(): [128]u8 {
        let out: [128]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: Sha512Midstate): bool {
        const eq = ctEq64(&_.bytes, &other.bytes);
        return _.bytes_hashed == other.bytes_hashed && eq;
    }
}

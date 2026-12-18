// Portable SIMD multi-way SHA-256 and double-SHA-256 batch engines (`@Vector(4, u32)`
// and `@Vector(8, u32)`). Computes 4 or 8 independent SHA-256 / SHA-256d digests in
// parallel using hardware SIMD vector lanes (SSE4.1 / AVX2 / NEON), mirroring
// `bitcoin_hashes::sha256::crypto::{sse41, avx2}`.

const std = @import("std");
import { Sha256Hash, SHA256_LEN, SHA256_BLOCK_SIZE } from "./sha256.cp";
import { Sha256dHash } from "./sha256d.cp";

type Vec4 = @Vector(4, u32);
type Vec8 = @Vector(8, u32);
type Shift4 = @Vector(4, u5);
type Shift8 = @Vector(8, u5);

const SIMD_K: [64]u32 = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

const SIMD_IV: [8]u32 = [
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
];

fn rotrVec4(x: Vec4, comptime n: u5): Vec4 {
    const lshift: u5 = @intCast(32 - @as(u6, n));
    const sr: Shift4 = @splat(n);
    const sl: Shift4 = @splat(lshift);
    return (x >> sr) | (x << sl);
}

fn rotrVec8(x: Vec8, comptime n: u5): Vec8 {
    const lshift: u5 = @intCast(32 - @as(u6, n));
    const sr: Shift8 = @splat(n);
    const sl: Shift8 = @splat(lshift);
    return (x >> sr) | (x << sl);
}

fn loadBe32(b: []const u8, off: usize): u32 {
    return (@as(u32, b[off]) << 24)
        | (@as(u32, b[off + 1]) << 16)
        | (@as(u32, b[off + 2]) << 8)
        | @as(u32, b[off + 3]);
}

fn storeBe32(dst: []u8, off: usize, v: u32) {
    dst[off] = @intCast((v >> 24) & 0xff);
    dst[off + 1] = @intCast((v >> 16) & 0xff);
    dst[off + 2] = @intCast((v >> 8) & 0xff);
    dst[off + 3] = @intCast(v & 0xff);
}

fn padSingleBlock(input: []const u8, out: *[SHA256_BLOCK_SIZE]u8) {
    @memset(out, 0);
    if (input.len > 0) {
        @memcpy(out[0..input.len], input);
    }
    out[input.len] = 0x80;
    const bits: u64 = @as(u64, input.len) * 8;
    out[56] = @intCast((bits >> 56) & 0xff);
    out[57] = @intCast((bits >> 48) & 0xff);
    out[58] = @intCast((bits >> 40) & 0xff);
    out[59] = @intCast((bits >> 32) & 0xff);
    out[60] = @intCast((bits >> 24) & 0xff);
    out[61] = @intCast((bits >> 16) & 0xff);
    out[62] = @intCast((bits >> 8) & 0xff);
    out[63] = @intCast(bits & 0xff);
}

/// Compresses 4 independent 64-byte SHA-256 blocks simultaneously using 4-lane `@Vector(4, u32)`.
pub fn sha256Compress4Way(state: *[8]Vec4, blocks: *const [4][SHA256_BLOCK_SIZE]u8) {
    let w: [64]Vec4 = undefined;
    for (i of 0..16) {
        const tmp: [4]u32 = [
            loadBe32(&blocks[0], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[1], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[2], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[3], @as(usize, @intCast(i)) * 4),
        ];
        w[i] = tmp;
    }
    const sh3_4: Shift4 = @splat(3);
    const sh10_4: Shift4 = @splat(10);
    for (i of 16..64) {
        const s0 = rotrVec4(w[i - 15], 7) ^ rotrVec4(w[i - 15], 18) ^ (w[i - 15] >> sh3_4);
        const s1 = rotrVec4(w[i - 2], 17) ^ rotrVec4(w[i - 2], 19) ^ (w[i - 2] >> sh10_4);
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

    for (i of 0..64) {
        const S1 = rotrVec4(e, 6) ^ rotrVec4(e, 11) ^ rotrVec4(e, 25);
        const ch = (e & f) ^ ((~e) & g);
        const k_vec: Vec4 = @splat(SIMD_K[i]);
        const temp1 = h +% S1 +% ch +% k_vec +% w[i];
        const S0 = rotrVec4(a, 2) ^ rotrVec4(a, 13) ^ rotrVec4(a, 22);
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

/// Compresses 8 independent 64-byte SHA-256 blocks simultaneously using 8-lane `@Vector(8, u32)`.
pub fn sha256Compress8Way(state: *[8]Vec8, blocks: *const [8][SHA256_BLOCK_SIZE]u8) {
    let w: [64]Vec8 = undefined;
    for (i of 0..16) {
        const tmp: [8]u32 = [
            loadBe32(&blocks[0], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[1], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[2], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[3], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[4], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[5], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[6], @as(usize, @intCast(i)) * 4),
            loadBe32(&blocks[7], @as(usize, @intCast(i)) * 4),
        ];
        w[i] = tmp;
    }
    const sh3_8: Shift8 = @splat(3);
    const sh10_8: Shift8 = @splat(10);
    for (i of 16..64) {
        const s0 = rotrVec8(w[i - 15], 7) ^ rotrVec8(w[i - 15], 18) ^ (w[i - 15] >> sh3_8);
        const s1 = rotrVec8(w[i - 2], 17) ^ rotrVec8(w[i - 2], 19) ^ (w[i - 2] >> sh10_8);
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

    for (i of 0..64) {
        const S1 = rotrVec8(e, 6) ^ rotrVec8(e, 11) ^ rotrVec8(e, 25);
        const ch = (e & f) ^ ((~e) & g);
        const k_vec: Vec8 = @splat(SIMD_K[i]);
        const temp1 = h +% S1 +% ch +% k_vec +% w[i];
        const S0 = rotrVec8(a, 2) ^ rotrVec8(a, 13) ^ rotrVec8(a, 22);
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

/// Computes 4 SHA-256 hashes in parallel for short inputs (`<= 55` bytes each, e.g. 32-byte digests).
/// Falls back to scalar `Sha256Hash.hash` for any lane exceeding 55 bytes.
pub fn sha256Batch4(inputs: [4][]const u8): [4]Sha256Hash {
    let all_short = true;
    for (lane of 0..4) {
        if (inputs[lane].len > 55) all_short = false;
    }
    if (!all_short) {
        return [
            Sha256Hash.hash(inputs[0]),
            Sha256Hash.hash(inputs[1]),
            Sha256Hash.hash(inputs[2]),
            Sha256Hash.hash(inputs[3]),
        ];
    }

    let blocks: [4][SHA256_BLOCK_SIZE]u8 = undefined;
    for (lane of 0..4) {
        padSingleBlock(inputs[lane], &blocks[lane]);
    }
    let state: [8]Vec4 = undefined;
    for (i of 0..8) {
        state[i] = @splat(SIMD_IV[i]);
    }
    sha256Compress4Way(&state, &blocks);

    let out: [4]Sha256Hash = undefined;
    for (lane of 0..4) {
        for (i of 0..8) {
            const sv: [4]u32 = state[i];
            storeBe32(&out[lane].bytes, @as(usize, @intCast(i)) * 4, sv[@as(usize, @intCast(lane))]);
        }
    }
    return out;
}

/// Computes 4 double-SHA-256 (`SHA256d`) hashes in parallel using 4-lane SIMD.
/// Ideal for parallel Merkle tree level hashing (4 pairs of 32-byte nodes = 64-byte inputs).
pub fn sha256dBatch4(inputs: [4][]const u8): [4]Sha256dHash {
    const first = sha256Batch4(inputs);
    const second_in: [4][]const u8 = [
        &first[0].bytes,
        &first[1].bytes,
        &first[2].bytes,
        &first[3].bytes,
    ];
    const second = sha256Batch4(second_in);
    return [
        Sha256dHash.fromByteArray(second[0].bytes),
        Sha256dHash.fromByteArray(second[1].bytes),
        Sha256dHash.fromByteArray(second[2].bytes),
        Sha256dHash.fromByteArray(second[3].bytes),
    ];
}

/// Computes 8 SHA-256 hashes in parallel for short inputs (`<= 55` bytes each) using 8-lane SIMD.
pub fn sha256Batch8(inputs: [8][]const u8): [8]Sha256Hash {
    let all_short = true;
    for (lane of 0..8) {
        if (inputs[lane].len > 55) all_short = false;
    }
    if (!all_short) {
        let out: [8]Sha256Hash = undefined;
        for (lane of 0..8) {
            out[lane] = Sha256Hash.hash(inputs[lane]);
        }
        return out;
    }

    let blocks: [8][SHA256_BLOCK_SIZE]u8 = undefined;
    for (lane of 0..8) {
        padSingleBlock(inputs[lane], &blocks[lane]);
    }
    let state: [8]Vec8 = undefined;
    for (i of 0..8) {
        state[i] = @splat(SIMD_IV[i]);
    }
    sha256Compress8Way(&state, &blocks);

    let out: [8]Sha256Hash = undefined;
    for (lane of 0..8) {
        for (i of 0..8) {
            const sv: [8]u32 = state[i];
            storeBe32(&out[lane].bytes, @as(usize, @intCast(i)) * 4, sv[@as(usize, @intCast(lane))]);
        }
    }
    return out;
}

/// Computes 8 double-SHA-256 (`SHA256d`) hashes in parallel using 8-lane SIMD.
pub fn sha256dBatch8(inputs: [8][]const u8): [8]Sha256dHash {
    const first = sha256Batch8(inputs);
    const second_in: [8][]const u8 = [
        &first[0].bytes,
        &first[1].bytes,
        &first[2].bytes,
        &first[3].bytes,
        &first[4].bytes,
        &first[5].bytes,
        &first[6].bytes,
        &first[7].bytes,
    ];
    const second = sha256Batch8(second_in);
    let out: [8]Sha256dHash = undefined;
    for (lane of 0..8) {
        out[lane] = Sha256dHash.fromByteArray(second[lane].bytes);
    }
    return out;
}

/// Computes 4 Bitcoin Merkle parent nodes (`SHA256d(left[i] || right[i])`) in parallel
/// using 4-lane SIMD over two 64-byte SHA-256 blocks (64-byte payload + 64-byte padding block).
pub fn merkleParentBatch4(lefts: [4]Sha256dHash, rights: [4]Sha256dHash): [4]Sha256dHash {
    let block0: [4][SHA256_BLOCK_SIZE]u8 = undefined;
    let block1: [4][SHA256_BLOCK_SIZE]u8 = undefined;
    for (lane of 0..4) {
        @memcpy(block0[lane][0..32], &lefts[lane].bytes);
        @memcpy(block0[lane][32..64], &rights[lane].bytes);
        @memset(&block1[lane], 0);
        block1[lane][0] = 0x80;
        // 64 bytes = 512 bits = 0x0200
        block1[lane][62] = 0x02;
        block1[lane][63] = 0x00;
    }

    let state: [8]Vec4 = undefined;
    for (i of 0..8) {
        state[i] = @splat(SIMD_IV[i]);
    }
    sha256Compress4Way(&state, &block0);
    sha256Compress4Way(&state, &block1);

    let first: [4][32]u8 = undefined;
    for (lane of 0..4) {
        for (i of 0..8) {
            const sv: [4]u32 = state[i];
            storeBe32(&first[lane], @as(usize, @intCast(i)) * 4, sv[@as(usize, @intCast(lane))]);
        }
    }

    const second_in: [4][]const u8 = [&first[0], &first[1], &first[2], &first[3]];
    const second = sha256Batch4(second_in);
    return [
        Sha256dHash.fromByteArray(second[0].bytes),
        Sha256dHash.fromByteArray(second[1].bytes),
        Sha256dHash.fromByteArray(second[2].bytes),
        Sha256dHash.fromByteArray(second[3].bytes),
    ];
}

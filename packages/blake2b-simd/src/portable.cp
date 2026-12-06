// packages/blake2b-simd/src/portable.cp
// 1:1 port of blake2b_simd 1.0.5 `src/portable.rs`

import {
            WORD_BYTES,
    BLOCKBYTES,
    IV,
    SIGMA,
    rotr64,
    readLeU64,
    copyBytes,
} from "./constants.cp";
import {
    Finalize,
    LastNode,
    Stride,
    finalizeYes,
    lastNodeYes,
    stridePaddedBlockbytes,
    countLow,
    countHigh,
    flagWord,
    finalBlock,
    wrappingAddCount,
    saturatingSub,
} from "./guts.cp";

/// G is the BLAKE2b quarter-round mixing function, called eight times per round.
///
/// `v` is the 16-word state vector (4x4 matrix). `a, b, c, d` are mixing indices
/// (first the 4 columns of `v`, then the 4 diagonals). `x` and `y` are message words.
pub fn g(v: *[16]u64, a: usize, b: usize, c: usize, d: usize, x: u64, y: u64) {
    v[a] = (v[a] +% v[b]) +% x;
    v[d] = rotr64(v[d] ^ v[a], 32);
    v[c] = v[c] +% v[d];
    v[b] = rotr64(v[b] ^ v[c], 24);
    v[a] = (v[a] +% v[b]) +% y;
    v[d] = rotr64(v[d] ^ v[a], 16);
    v[c] = v[c] +% v[d];
    v[b] = rotr64(v[b] ^ v[c], 63);
}

/// Execute a single BLAKE2b round `r` (`0..12`) on state `v` with message words `m`.
pub fn round(r: usize, m: *const [16]u64, v: *[16]u64) {
    const s = SIGMA[r];

    // Mix the columns.
    g(v, 0, 4, 8, 12, m[@as(usize, @intCast(s[0]))], m[@as(usize, @intCast(s[1]))]);
    g(v, 1, 5, 9, 13, m[@as(usize, @intCast(s[2]))], m[@as(usize, @intCast(s[3]))]);
    g(v, 2, 6, 10, 14, m[@as(usize, @intCast(s[4]))], m[@as(usize, @intCast(s[5]))]);
    g(v, 3, 7, 11, 15, m[@as(usize, @intCast(s[6]))], m[@as(usize, @intCast(s[7]))]);

    // Mix the diagonals.
    g(v, 0, 5, 10, 15, m[@as(usize, @intCast(s[8]))], m[@as(usize, @intCast(s[9]))]);
    g(v, 1, 6, 11, 12, m[@as(usize, @intCast(s[10]))], m[@as(usize, @intCast(s[11]))]);
    g(v, 2, 7, 8, 13, m[@as(usize, @intCast(s[12]))], m[@as(usize, @intCast(s[13]))]);
    g(v, 3, 4, 9, 14, m[@as(usize, @intCast(s[14]))], m[@as(usize, @intCast(s[15]))]);
}

/// Compress a single 128-byte block into the 8-word state `words`.
pub fn compressBlock(
    block: *const [BLOCKBYTES]u8,
    words: *[8]u64,
    count: u128,
    last_block: u64,
    last_node: u64,
) {
    let v: [16]u64 = [
        words[0],
        words[1],
        words[2],
        words[3],
        words[4],
        words[5],
        words[6],
        words[7],
        IV[0],
        IV[1],
        IV[2],
        IV[3],
        IV[4] ^ countLow(count),
        IV[5] ^ countHigh(count),
        IV[6] ^ last_block,
        IV[7] ^ last_node,
    ];

    let m: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        m[i] = readLeU64(block[0..], i * WORD_BYTES);
        i += 1;
    }

    round(0, &m, &v);
    round(1, &m, &v);
    round(2, &m, &v);
    round(3, &m, &v);
    round(4, &m, &v);
    round(5, &m, &v);
    round(6, &m, &v);
    round(7, &m, &v);
    round(8, &m, &v);
    round(9, &m, &v);
    round(10, &m, &v);
    round(11, &m, &v);

    words[0] ^= v[0] ^ v[8];
    words[1] ^= v[1] ^ v[9];
    words[2] ^= v[2] ^ v[10];
    words[3] ^= v[3] ^ v[11];
    words[4] ^= v[4] ^ v[12];
    words[5] ^= v[5] ^ v[13];
    words[6] ^= v[6] ^ v[14];
    words[7] ^= v[7] ^ v[15];
}

/// Portable 1-way compression loop over `input` with the given `stride` and finalization flags.
pub fn compress1Loop(
    input: []const u8,
    words: *[8]u64,
    initial_count: u128,
    last_node: LastNode,
    finalize: Finalize,
    stride: Stride,
) {
    let local_words: [8]u64 = [
        words[0], words[1], words[2], words[3],
        words[4], words[5], words[6], words[7],
    ];
    let count = initial_count;

    const padded = stridePaddedBlockbytes(stride);
    let fin_offset = saturatingSub(input.len, 1);
    fin_offset -= fin_offset % padded;

    const fin_res = finalBlock(input, fin_offset, stride);
    const fin_last_block = flagWord(finalizeYes(finalize));
    const fin_last_node = flagWord(finalizeYes(finalize) && lastNodeYes(last_node));

    let offset: usize = 0;
    while (true) {
        let block: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let count_delta: usize = 0;
        let last_block_flag: u64 = 0;
        let last_node_flag: u64 = 0;

        if (offset == fin_offset) {
            block = fin_res.block;
            count_delta = fin_res.block_len;
            last_block_flag = fin_last_block;
            last_node_flag = fin_last_node;
        } else {
            copyBytes(block[0..BLOCKBYTES], input[offset..offset + BLOCKBYTES]);
            count_delta = BLOCKBYTES;
            last_block_flag = 0;
            last_node_flag = 0;
        }

        count = wrappingAddCount(count, @as(u128, @intCast(count_delta)));
        compressBlock(&block, &local_words, count, last_block_flag, last_node_flag);

        if (offset == fin_offset) {
            break;
        }
        offset += padded;
    }

    words[0] = local_words[0];
    words[1] = local_words[1];
    words[2] = local_words[2];
    words[3] = local_words[3];
    words[4] = local_words[4];
    words[5] = local_words[5];
    words[6] = local_words[6];
    words[7] = local_words[7];
}

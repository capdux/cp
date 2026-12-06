// packages/blake2b-simd/src/avx2.cp
// 1:1 port of blake2b_simd 1.0.5 `src/avx2.rs` (4-way SIMD lane-parallel + 1-way AVX2-style BLAKE2b compression).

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
    Job,
    Finalize,
    LastNode,
    Stride,
    finalizeYes,
    lastNodeYes,
    stridePaddedBlockbytes,
    countLow,
    countHigh,
    assembleCount,
    flagWord,
    finalBlock,
    wrappingAddCount,
    saturatingSub,
    minUsize,
} from "./guts.cp";

/// Parallelism degree of the AVX2 4-way implementation.
pub const DEGREE: usize = 4;

/// 256-bit 4-lane vector of `u64` words (portable equivalent of `__m256i` for 64-bit lanes).
pub struct Vec4 {
    pub lane: [4]u64,

    pub static fn set1(x: u64): Vec4 {
        return Vec4 { lane: [ x, x, x, x ] };
    }

    pub static fn set4(a: u64, b: u64, c: u64, d: u64): Vec4 {
        return Vec4 { lane: [ a, b, c, d ] };
    }

    pub fn add(other: Vec4): Vec4 {
        return Vec4 {
            lane: [
                _.lane[0] +% other.lane[0],
                _.lane[1] +% other.lane[1],
                _.lane[2] +% other.lane[2],
                _.lane[3] +% other.lane[3],
            ],
        };
    }

    pub fn bitXor(other: Vec4): Vec4 {
        return Vec4 {
            lane: [
                _.lane[0] ^ other.lane[0],
                _.lane[1] ^ other.lane[1],
                _.lane[2] ^ other.lane[2],
                _.lane[3] ^ other.lane[3],
            ],
        };
    }

    pub fn bitAnd(other: Vec4): Vec4 {
        return Vec4 {
            lane: [
                _.lane[0] & other.lane[0],
                _.lane[1] & other.lane[1],
                _.lane[2] & other.lane[2],
                _.lane[3] & other.lane[3],
            ],
        };
    }

    pub fn negateAnd(other: Vec4): Vec4 {
        return Vec4 {
            lane: [
                (~_.lane[0]) & other.lane[0],
                (~_.lane[1]) & other.lane[1],
                (~_.lane[2]) & other.lane[2],
                (~_.lane[3]) & other.lane[3],
            ],
        };
    }

    pub fn eqMask(other: Vec4): Vec4 {
        const m0: u64 = if (_.lane[0] == other.lane[0]) 0xFFFFFFFFFFFFFFFF else 0;
        const m1: u64 = if (_.lane[1] == other.lane[1]) 0xFFFFFFFFFFFFFFFF else 0;
        const m2: u64 = if (_.lane[2] == other.lane[2]) 0xFFFFFFFFFFFFFFFF else 0;
        const m3: u64 = if (_.lane[3] == other.lane[3]) 0xFFFFFFFFFFFFFFFF else 0;
        return Vec4 { lane: [ m0, m1, m2, m3 ] };
    }

    pub fn rot32(): Vec4 {
        return Vec4 {
            lane: [
                rotr64(_.lane[0], 32),
                rotr64(_.lane[1], 32),
                rotr64(_.lane[2], 32),
                rotr64(_.lane[3], 32),
            ],
        };
    }

    pub fn rot24(): Vec4 {
        return Vec4 {
            lane: [
                rotr64(_.lane[0], 24),
                rotr64(_.lane[1], 24),
                rotr64(_.lane[2], 24),
                rotr64(_.lane[3], 24),
            ],
        };
    }

    pub fn rot16(): Vec4 {
        return Vec4 {
            lane: [
                rotr64(_.lane[0], 16),
                rotr64(_.lane[1], 16),
                rotr64(_.lane[2], 16),
                rotr64(_.lane[3], 16),
            ],
        };
    }

    pub fn rot63(): Vec4 {
        return Vec4 {
            lane: [
                rotr64(_.lane[0], 63),
                rotr64(_.lane[1], 63),
                rotr64(_.lane[2], 63),
                rotr64(_.lane[3], 63),
            ],
        };
    }

    /// Permute 4 lanes according to indices `[k0, k1, k2, k3]`.
    pub fn permute4(k0: usize, k1: usize, k2: usize, k3: usize): Vec4 {
        return Vec4 {
            lane: [ _.lane[k0], _.lane[k1], _.lane[k2], _.lane[k3] ],
        };
    }
}

/// First half of the AVX2 row-parallel quarter-round `G1` (Samuel Neves' blake2-avx2 formulation).
pub fn g1(a: *Vec4, b: *Vec4, c: *Vec4, d: *Vec4, m: Vec4) {
    a.* = a.*.add(m);
    a.* = a.*.add(b.*);
    d.* = d.*.bitXor(a.*).rot32();
    c.* = c.*.add(d.*);
    b.* = b.*.bitXor(c.*).rot24();
}

/// Second half of the AVX2 row-parallel quarter-round `G2`.
pub fn g2(a: *Vec4, b: *Vec4, c: *Vec4, d: *Vec4, m: Vec4) {
    a.* = a.*.add(m);
    a.* = a.*.add(b.*);
    d.* = d.*.bitXor(a.*).rot16();
    c.* = c.*.add(d.*);
    b.* = b.*.bitXor(c.*).rot63();
}

/// Rotate rows `b, c, d` into diagonal alignment for the diagonal mixing step.
pub fn diagonalize(b: *Vec4, c: *Vec4, d: *Vec4) {
    b.* = b.*.permute4(1, 2, 3, 0);
    c.* = c.*.permute4(2, 3, 0, 1);
    d.* = d.*.permute4(3, 0, 1, 2);
}

/// Rotate rows `b, c, d` back from diagonal alignment to column alignment.
pub fn undiagonalize(b: *Vec4, c: *Vec4, d: *Vec4) {
    b.* = b.*.permute4(3, 0, 1, 2);
    c.* = c.*.permute4(2, 3, 0, 1);
    d.* = d.*.permute4(1, 2, 3, 0);
}

/// 1-way AVX2 row-vectorized BLAKE2b block compression (4 rows of `Vec4`).
pub fn compressBlockAvx2(
    block: *const [BLOCKBYTES]u8,
    words: *[8]u64,
    count: u128,
    last_block: u64,
    last_node: u64,
) {
    let m: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        m[i] = readLeU64(block[0..], i * WORD_BYTES);
        i += 1;
    }

    const row1_init = Vec4.set4(words[0], words[1], words[2], words[3]);
    const row2_init = Vec4.set4(words[4], words[5], words[6], words[7]);

    let a = row1_init;
    let b = row2_init;
    let c = Vec4.set4(IV[0], IV[1], IV[2], IV[3]);
    let d = Vec4.set4(
        IV[4] ^ countLow(count),
        IV[5] ^ countHigh(count),
        IV[6] ^ last_block,
        IV[7] ^ last_node,
    );

    let r: usize = 0;
    while (r < 12) {
        const s = SIGMA[r];
        // Column step
        const mc1 = Vec4.set4(
            m[@as(usize, @intCast(s[0]))],
            m[@as(usize, @intCast(s[2]))],
            m[@as(usize, @intCast(s[4]))],
            m[@as(usize, @intCast(s[6]))],
        );
        const mc2 = Vec4.set4(
            m[@as(usize, @intCast(s[1]))],
            m[@as(usize, @intCast(s[3]))],
            m[@as(usize, @intCast(s[5]))],
            m[@as(usize, @intCast(s[7]))],
        );
        g1(&a, &b, &c, &d, mc1);
        g2(&a, &b, &c, &d, mc2);

        // Diagonal step
        diagonalize(&b, &c, &d);
        const md1 = Vec4.set4(
            m[@as(usize, @intCast(s[8]))],
            m[@as(usize, @intCast(s[10]))],
            m[@as(usize, @intCast(s[12]))],
            m[@as(usize, @intCast(s[14]))],
        );
        const md2 = Vec4.set4(
            m[@as(usize, @intCast(s[9]))],
            m[@as(usize, @intCast(s[11]))],
            m[@as(usize, @intCast(s[13]))],
            m[@as(usize, @intCast(s[15]))],
        );
        g1(&a, &b, &c, &d, md1);
        g2(&a, &b, &c, &d, md2);
        undiagonalize(&b, &c, &d);

        r += 1;
    }

    const row1_out = row1_init.bitXor(a).bitXor(c);
    const row2_out = row2_init.bitXor(b).bitXor(d);

    words[0] = row1_out.lane[0];
    words[1] = row1_out.lane[1];
    words[2] = row1_out.lane[2];
    words[3] = row1_out.lane[3];
    words[4] = row2_out.lane[0];
    words[5] = row2_out.lane[1];
    words[6] = row2_out.lane[2];
    words[7] = row2_out.lane[3];
}

/// 1-way AVX2-style compression loop over `input`.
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
        compressBlockAvx2(&block, &local_words, count, last_block_flag, last_node_flag);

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

/// 4-way vectorized quarter-round `G` operating on 4 lanes simultaneously.
fn g4Way(v: *[16]Vec4, a: usize, b: usize, c: usize, d: usize, x: Vec4, y: Vec4) {
    v[a] = v[a].add(v[b]).add(x);
    v[d] = v[d].bitXor(v[a]).rot32();
    v[c] = v[c].add(v[d]);
    v[b] = v[b].bitXor(v[c]).rot24();
    v[a] = v[a].add(v[b]).add(y);
    v[d] = v[d].bitXor(v[a]).rot16();
    v[c] = v[c].add(v[d]);
    v[b] = v[b].bitXor(v[c]).rot63();
}

/// Execute a single 4-way vectorized BLAKE2b round `r` (`0..12`).
pub fn round4(v: *[16]Vec4, m: *const [16]Vec4, r: usize) {
    const s = SIGMA[r];

    // Column step
    g4Way(v, 0, 4, 8, 12, m[@as(usize, @intCast(s[0]))], m[@as(usize, @intCast(s[1]))]);
    g4Way(v, 1, 5, 9, 13, m[@as(usize, @intCast(s[2]))], m[@as(usize, @intCast(s[3]))]);
    g4Way(v, 2, 6, 10, 14, m[@as(usize, @intCast(s[4]))], m[@as(usize, @intCast(s[5]))]);
    g4Way(v, 3, 7, 11, 15, m[@as(usize, @intCast(s[6]))], m[@as(usize, @intCast(s[7]))]);

    // Diagonal step
    g4Way(v, 0, 5, 10, 15, m[@as(usize, @intCast(s[8]))], m[@as(usize, @intCast(s[9]))]);
    g4Way(v, 1, 6, 11, 12, m[@as(usize, @intCast(s[10]))], m[@as(usize, @intCast(s[11]))]);
    g4Way(v, 2, 7, 8, 13, m[@as(usize, @intCast(s[12]))], m[@as(usize, @intCast(s[13]))]);
    g4Way(v, 3, 4, 9, 14, m[@as(usize, @intCast(s[14]))], m[@as(usize, @intCast(s[15]))]);
}

/// Perform 12 rounds of 4-way transposed BLAKE2b compression.
pub fn compress4Transposed(
    h_vecs: *[8]Vec4,
    m_vecs: *const [16]Vec4,
    counts_lo: Vec4,
    counts_hi: Vec4,
    last_block: Vec4,
    last_node: Vec4,
) {
    let v: [16]Vec4 = [
        h_vecs[0],
        h_vecs[1],
        h_vecs[2],
        h_vecs[3],
        h_vecs[4],
        h_vecs[5],
        h_vecs[6],
        h_vecs[7],
        Vec4.set1(IV[0]),
        Vec4.set1(IV[1]),
        Vec4.set1(IV[2]),
        Vec4.set1(IV[3]),
        Vec4.set1(IV[4]).bitXor(counts_lo),
        Vec4.set1(IV[5]).bitXor(counts_hi),
        Vec4.set1(IV[6]).bitXor(last_block),
        Vec4.set1(IV[7]).bitXor(last_node),
    ];

    round4(&v, m_vecs, 0);
    round4(&v, m_vecs, 1);
    round4(&v, m_vecs, 2);
    round4(&v, m_vecs, 3);
    round4(&v, m_vecs, 4);
    round4(&v, m_vecs, 5);
    round4(&v, m_vecs, 6);
    round4(&v, m_vecs, 7);
    round4(&v, m_vecs, 8);
    round4(&v, m_vecs, 9);
    round4(&v, m_vecs, 10);
    round4(&v, m_vecs, 11);

    h_vecs[0] = h_vecs[0].bitXor(v[0]).bitXor(v[8]);
    h_vecs[1] = h_vecs[1].bitXor(v[1]).bitXor(v[9]);
    h_vecs[2] = h_vecs[2].bitXor(v[2]).bitXor(v[10]);
    h_vecs[3] = h_vecs[3].bitXor(v[3]).bitXor(v[11]);
    h_vecs[4] = h_vecs[4].bitXor(v[4]).bitXor(v[12]);
    h_vecs[5] = h_vecs[5].bitXor(v[5]).bitXor(v[13]);
    h_vecs[6] = h_vecs[6].bitXor(v[6]).bitXor(v[14]);
    h_vecs[7] = h_vecs[7].bitXor(v[7]).bitXor(v[15]);
}

/// Transpose a 4x4 matrix of `Vec4` vectors.
pub fn transposeVecs(a: Vec4, b: Vec4, c: Vec4, d: Vec4): [4]Vec4 {
    return [
        Vec4.set4(a.lane[0], b.lane[0], c.lane[0], d.lane[0]),
        Vec4.set4(a.lane[1], b.lane[1], c.lane[1], d.lane[1]),
        Vec4.set4(a.lane[2], b.lane[2], c.lane[2], d.lane[2]),
        Vec4.set4(a.lane[3], b.lane[3], c.lane[3], d.lane[3]),
    ];
}

/// Transpose 4 jobs' 8-word states into 8 `Vec4` lane vectors.
pub fn transposeStateVecs(jobs: *const [DEGREE]Job): [8]Vec4 {
    let out: [8]Vec4 = [Vec4.set1(0); 8];
    let w: usize = 0;
    while (w < 8) {
        out[w] = Vec4.set4(
            jobs[0].words[w],
            jobs[1].words[w],
            jobs[2].words[w],
            jobs[3].words[w],
        );
        w += 1;
    }
    return out;
}

/// Write 8 transposed `Vec4` state vectors back into 4 jobs' 8-word states.
pub fn untransposeStateVecs(h_vecs: *const [8]Vec4, jobs: *[DEGREE]Job) {
    let w: usize = 0;
    while (w < 8) {
        jobs[0].words[w] = h_vecs[w].lane[0];
        jobs[1].words[w] = h_vecs[w].lane[1];
        jobs[2].words[w] = h_vecs[w].lane[2];
        jobs[3].words[w] = h_vecs[w].lane[3];
        w += 1;
    }
}

/// Transpose 4 message blocks (128 bytes each) into 16 `Vec4` message word vectors.
pub fn transposeMsgVecs(
    b0: *const [BLOCKBYTES]u8,
    b1: *const [BLOCKBYTES]u8,
    b2: *const [BLOCKBYTES]u8,
    b3: *const [BLOCKBYTES]u8,
): [16]Vec4 {
    let out: [16]Vec4 = [Vec4.set1(0); 16];
    let i: usize = 0;
    while (i < 16) {
        const off = i * WORD_BYTES;
        out[i] = Vec4.set4(
            readLeU64(b0[0..], off),
            readLeU64(b1[0..], off),
            readLeU64(b2[0..], off),
            readLeU64(b3[0..], off),
        );
        i += 1;
    }
    return out;
}

/// Load low and high 64-bit counter halves for 4 jobs.
pub fn loadCounts(jobs: *const [DEGREE]Job): [2]Vec4 {
    const lo = Vec4.set4(
        countLow(jobs[0].count),
        countLow(jobs[1].count),
        countLow(jobs[2].count),
        countLow(jobs[3].count),
    );
    const hi = Vec4.set4(
        countHigh(jobs[0].count),
        countHigh(jobs[1].count),
        countHigh(jobs[2].count),
        countHigh(jobs[3].count),
    );
    return [ lo, hi ];
}

/// Store updated low and high 64-bit counter halves back into 4 jobs.
pub fn storeCounts(jobs: *[DEGREE]Job, low: Vec4, high: Vec4) {
    jobs[0].count = assembleCount(low.lane[0], high.lane[0]);
    jobs[1].count = assembleCount(low.lane[1], high.lane[1]);
    jobs[2].count = assembleCount(low.lane[2], high.lane[2]);
    jobs[3].count = assembleCount(low.lane[3], high.lane[3]);
}

/// Add `delta` to 128-bit counters `(lo, hi)` with carry propagation per lane.
pub fn addToCounts(lo: *Vec4, hi: *Vec4, delta: Vec4) {
    let k: usize = 0;
    while (k < 4) {
        const old_v = lo.lane[k];
        const new_v = old_v +% delta.lane[k];
        lo.lane[k] = new_v;
        if (new_v < old_v) {
            hi.lane[k] = hi.lane[k] +% 1;
        }
        k += 1;
    }
}

/// Build a `Vec4` flag mask vector from 4 booleans.
pub fn flagsVec(f0: bool, f1: bool, f2: bool, f3: bool): Vec4 {
    return Vec4.set4(flagWord(f0), flagWord(f1), flagWord(f2), flagWord(f3));
}

/// 4-way parallel compression loop processing 4 jobs simultaneously.
///
/// Advances each job's `input` slice by the number of bytes consumed and updates
/// each job's `words` and `count`.
pub fn compress4Loop(jobs: *[DEGREE]Job, finalize: Finalize, stride: Stride) {
    let h_vecs = transposeStateVecs(jobs);
    const counts = loadCounts(jobs);
    let counts_lo = counts[0];
    let counts_hi = counts[1];

    const padded = stridePaddedBlockbytes(stride);
    let min_len = minUsize(jobs[0].input.len, jobs[1].input.len);
    min_len = minUsize(min_len, jobs[2].input.len);
    min_len = minUsize(min_len, jobs[3].input.len);

    let fin_offset = saturatingSub(min_len, 1);
    fin_offset -= fin_offset % padded;

    const fb0 = finalBlock(jobs[0].input, fin_offset, stride);
    const fb1 = finalBlock(jobs[1].input, fin_offset, stride);
    const fb2 = finalBlock(jobs[2].input, fin_offset, stride);
    const fb3 = finalBlock(jobs[3].input, fin_offset, stride);
    const fin_counts_delta = Vec4.set4(
        @as(u64, @intCast(fb0.block_len)),
        @as(u64, @intCast(fb1.block_len)),
        @as(u64, @intCast(fb2.block_len)),
        @as(u64, @intCast(fb3.block_len)),
    );

    let fin_last_block = Vec4.set1(0);
    let fin_last_node = Vec4.set1(0);
    if (finalizeYes(finalize)) {
        fin_last_block = flagsVec(
            fb0.should_finalize,
            fb1.should_finalize,
            fb2.should_finalize,
            fb3.should_finalize,
        );
        fin_last_node = flagsVec(
            fb0.should_finalize && lastNodeYes(jobs[0].last_node),
            fb1.should_finalize && lastNodeYes(jobs[1].last_node),
            fb2.should_finalize && lastNodeYes(jobs[2].last_node),
            fb3.should_finalize && lastNodeYes(jobs[3].last_node),
        );
    }

    let offset: usize = 0;
    while (true) {
        let b0: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let b1: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let b2: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let b3: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let counts_delta = Vec4.set1(0);
        let last_block = Vec4.set1(0);
        let last_node = Vec4.set1(0);

        if (offset == fin_offset) {
            b0 = fb0.block;
            b1 = fb1.block;
            b2 = fb2.block;
            b3 = fb3.block;
            counts_delta = fin_counts_delta;
            last_block = fin_last_block;
            last_node = fin_last_node;
        } else {
            copyBytes(b0[0..BLOCKBYTES], jobs[0].input[offset..offset + BLOCKBYTES]);
            copyBytes(b1[0..BLOCKBYTES], jobs[1].input[offset..offset + BLOCKBYTES]);
            copyBytes(b2[0..BLOCKBYTES], jobs[2].input[offset..offset + BLOCKBYTES]);
            copyBytes(b3[0..BLOCKBYTES], jobs[3].input[offset..offset + BLOCKBYTES]);
            counts_delta = Vec4.set1(@as(u64, @intCast(BLOCKBYTES)));
            last_block = Vec4.set1(0);
            last_node = Vec4.set1(0);
        }

        const m_vecs = transposeMsgVecs(&b0, &b1, &b2, &b3);
        addToCounts(&counts_lo, &counts_hi, counts_delta);
        compress4Transposed(&h_vecs, &m_vecs, counts_lo, counts_hi, last_block, last_node);

        if (offset == fin_offset) {
            break;
        }
        offset += padded;
    }

    untransposeStateVecs(&h_vecs, jobs);
    storeCounts(jobs, counts_lo, counts_hi);

    const max_consumed = offset + padded;
    let j: usize = 0;
    while (j < DEGREE) {
        const consumed = minUsize(max_consumed, jobs[j].input.len);
        jobs[j].input = jobs[j].input[consumed..];
        j += 1;
    }
}

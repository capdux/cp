// packages/blake2b-simd/src/sse41.cp
// 1:1 port of blake2b_simd 1.0.5 `src/sse41.rs` (2-way SIMD lane-parallel BLAKE2b compression).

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
    Stride,
    finalizeYes,
    lastNodeYes,
    stridePaddedBlockbytes,
    countLow,
    countHigh,
    assembleCount,
    flagWord,
    finalBlock,
    saturatingSub,
    minUsize,
} from "./guts.cp";

/// Parallelism degree of the SSE4.1 2-way implementation.
pub const DEGREE: usize = 2;

/// 128-bit 2-lane vector of `u64` words (portable equivalent of `__m128i` for 64-bit lanes).
pub struct Vec2 {
    pub lane: [2]u64,

    pub static fn set1(x: u64): Vec2 {
        return Vec2 { lane: [ x, x ] };
    }

    pub static fn set2(a: u64, b: u64): Vec2 {
        return Vec2 { lane: [ a, b ] };
    }

    pub static fn load(a: u64, b: u64): Vec2 {
        return Vec2 { lane: [ a, b ] };
    }

    pub fn add(other: Vec2): Vec2 {
        return Vec2 { lane: [ _.lane[0] +% other.lane[0], _.lane[1] +% other.lane[1] ] };
    }

    pub fn bitXor(other: Vec2): Vec2 {
        return Vec2 { lane: [ _.lane[0] ^ other.lane[0], _.lane[1] ^ other.lane[1] ] };
    }

    pub fn bitAnd(other: Vec2): Vec2 {
        return Vec2 { lane: [ _.lane[0] & other.lane[0], _.lane[1] & other.lane[1] ] };
    }

    pub fn negateAnd(other: Vec2): Vec2 {
        return Vec2 { lane: [ (~_.lane[0]) & other.lane[0], (~_.lane[1]) & other.lane[1] ] };
    }

    pub fn eqMask(other: Vec2): Vec2 {
        const m0: u64 = if (_.lane[0] == other.lane[0]) 0xFFFFFFFFFFFFFFFF else 0;
        const m1: u64 = if (_.lane[1] == other.lane[1]) 0xFFFFFFFFFFFFFFFF else 0;
        return Vec2 { lane: [ m0, m1 ] };
    }

    pub fn rot32(): Vec2 {
        return Vec2 { lane: [ rotr64(_.lane[0], 32), rotr64(_.lane[1], 32) ] };
    }

    pub fn rot24(): Vec2 {
        return Vec2 { lane: [ rotr64(_.lane[0], 24), rotr64(_.lane[1], 24) ] };
    }

    pub fn rot16(): Vec2 {
        return Vec2 { lane: [ rotr64(_.lane[0], 16), rotr64(_.lane[1], 16) ] };
    }

    pub fn rot63(): Vec2 {
        return Vec2 { lane: [ rotr64(_.lane[0], 63), rotr64(_.lane[1], 63) ] };
    }
}

/// 2-way vectorized quarter-round `G` operating on 2 lanes simultaneously.
fn g2Way(v: *[16]Vec2, a: usize, b: usize, c: usize, d: usize, x: Vec2, y: Vec2) {
    v[a] = v[a].add(v[b]).add(x);
    v[d] = v[d].bitXor(v[a]).rot32();
    v[c] = v[c].add(v[d]);
    v[b] = v[b].bitXor(v[c]).rot24();
    v[a] = v[a].add(v[b]).add(y);
    v[d] = v[d].bitXor(v[a]).rot16();
    v[c] = v[c].add(v[d]);
    v[b] = v[b].bitXor(v[c]).rot63();
}

/// Execute a single 2-way vectorized BLAKE2b round `r` (`0..12`).
pub fn round2(v: *[16]Vec2, m: *const [16]Vec2, r: usize) {
    const s = SIGMA[r];

    // Column step
    g2Way(v, 0, 4, 8, 12, m[@as(usize, @intCast(s[0]))], m[@as(usize, @intCast(s[1]))]);
    g2Way(v, 1, 5, 9, 13, m[@as(usize, @intCast(s[2]))], m[@as(usize, @intCast(s[3]))]);
    g2Way(v, 2, 6, 10, 14, m[@as(usize, @intCast(s[4]))], m[@as(usize, @intCast(s[5]))]);
    g2Way(v, 3, 7, 11, 15, m[@as(usize, @intCast(s[6]))], m[@as(usize, @intCast(s[7]))]);

    // Diagonal step
    g2Way(v, 0, 5, 10, 15, m[@as(usize, @intCast(s[8]))], m[@as(usize, @intCast(s[9]))]);
    g2Way(v, 1, 6, 11, 12, m[@as(usize, @intCast(s[10]))], m[@as(usize, @intCast(s[11]))]);
    g2Way(v, 2, 7, 8, 13, m[@as(usize, @intCast(s[12]))], m[@as(usize, @intCast(s[13]))]);
    g2Way(v, 3, 4, 9, 14, m[@as(usize, @intCast(s[14]))], m[@as(usize, @intCast(s[15]))]);
}

/// Perform 12 rounds of 2-way transposed BLAKE2b compression.
pub fn compress2Transposed(
    h_vecs: *[8]Vec2,
    m_vecs: *const [16]Vec2,
    counts_lo: Vec2,
    counts_hi: Vec2,
    last_block: Vec2,
    last_node: Vec2,
) {
    let v: [16]Vec2 = [
        h_vecs[0],
        h_vecs[1],
        h_vecs[2],
        h_vecs[3],
        h_vecs[4],
        h_vecs[5],
        h_vecs[6],
        h_vecs[7],
        Vec2.set1(IV[0]),
        Vec2.set1(IV[1]),
        Vec2.set1(IV[2]),
        Vec2.set1(IV[3]),
        Vec2.set1(IV[4]).bitXor(counts_lo),
        Vec2.set1(IV[5]).bitXor(counts_hi),
        Vec2.set1(IV[6]).bitXor(last_block),
        Vec2.set1(IV[7]).bitXor(last_node),
    ];

    round2(&v, m_vecs, 0);
    round2(&v, m_vecs, 1);
    round2(&v, m_vecs, 2);
    round2(&v, m_vecs, 3);
    round2(&v, m_vecs, 4);
    round2(&v, m_vecs, 5);
    round2(&v, m_vecs, 6);
    round2(&v, m_vecs, 7);
    round2(&v, m_vecs, 8);
    round2(&v, m_vecs, 9);
    round2(&v, m_vecs, 10);
    round2(&v, m_vecs, 11);

    h_vecs[0] = h_vecs[0].bitXor(v[0]).bitXor(v[8]);
    h_vecs[1] = h_vecs[1].bitXor(v[1]).bitXor(v[9]);
    h_vecs[2] = h_vecs[2].bitXor(v[2]).bitXor(v[10]);
    h_vecs[3] = h_vecs[3].bitXor(v[3]).bitXor(v[11]);
    h_vecs[4] = h_vecs[4].bitXor(v[4]).bitXor(v[12]);
    h_vecs[5] = h_vecs[5].bitXor(v[5]).bitXor(v[13]);
    h_vecs[6] = h_vecs[6].bitXor(v[6]).bitXor(v[14]);
    h_vecs[7] = h_vecs[7].bitXor(v[7]).bitXor(v[15]);
}

/// Transpose 2 jobs' 8-word states into 8 `Vec2` lane vectors.
pub fn transposeStateVecs(jobs: *const [DEGREE]Job): [8]Vec2 {
    let out: [8]Vec2 = [Vec2.set1(0); 8];
    let w: usize = 0;
    while (w < 8) {
        out[w] = Vec2.set2(jobs[0].words[w], jobs[1].words[w]);
        w += 1;
    }
    return out;
}

/// Write 8 transposed `Vec2` state vectors back into 2 jobs' 8-word states.
pub fn untransposeStateVecs(h_vecs: *const [8]Vec2, jobs: *[DEGREE]Job) {
    let w: usize = 0;
    while (w < 8) {
        jobs[0].words[w] = h_vecs[w].lane[0];
        jobs[1].words[w] = h_vecs[w].lane[1];
        w += 1;
    }
}

/// Transpose 2 message blocks (128 bytes each) into 16 `Vec2` message word vectors.
pub fn transposeMsgVecs(b0: *const [BLOCKBYTES]u8, b1: *const [BLOCKBYTES]u8): [16]Vec2 {
    let out: [16]Vec2 = [Vec2.set1(0); 16];
    let i: usize = 0;
    while (i < 16) {
        const off = i * WORD_BYTES;
        out[i] = Vec2.set2(readLeU64(b0[0..], off), readLeU64(b1[0..], off));
        i += 1;
    }
    return out;
}

/// Load low and high 64-bit counter halves for 2 jobs.
pub fn loadCounts(jobs: *const [DEGREE]Job): [2]Vec2 {
    const lo = Vec2.set2(countLow(jobs[0].count), countLow(jobs[1].count));
    const hi = Vec2.set2(countHigh(jobs[0].count), countHigh(jobs[1].count));
    return [ lo, hi ];
}

/// Store updated low and high 64-bit counter halves back into 2 jobs.
pub fn storeCounts(jobs: *[DEGREE]Job, low: Vec2, high: Vec2) {
    jobs[0].count = assembleCount(low.lane[0], high.lane[0]);
    jobs[1].count = assembleCount(low.lane[1], high.lane[1]);
}

/// Add `delta` to 128-bit counters `(lo, hi)` with carry propagation per lane.
pub fn addToCounts(lo: *Vec2, hi: *Vec2, delta: Vec2) {
    const old0 = lo.lane[0];
    const old1 = lo.lane[1];
    const new0 = old0 +% delta.lane[0];
    const new1 = old1 +% delta.lane[1];
    lo.lane[0] = new0;
    lo.lane[1] = new1;
    if (new0 < old0) hi.lane[0] = hi.lane[0] +% 1;
    if (new1 < old1) hi.lane[1] = hi.lane[1] +% 1;
}

/// Build a `Vec2` flag mask vector from 2 booleans.
pub fn flagsVec(f0: bool, f1: bool): Vec2 {
    return Vec2.set2(flagWord(f0), flagWord(f1));
}

/// 2-way parallel compression loop processing 2 jobs simultaneously.
///
/// Advances each job's `input` slice by the number of bytes consumed and updates
/// each job's `words` and `count`.
pub fn compress2Loop(jobs: *[DEGREE]Job, finalize: Finalize, stride: Stride) {
    let h_vecs = transposeStateVecs(jobs);
    const counts = loadCounts(jobs);
    let counts_lo = counts[0];
    let counts_hi = counts[1];

    const padded = stridePaddedBlockbytes(stride);
    const min_len = minUsize(jobs[0].input.len, jobs[1].input.len);
    let fin_offset = saturatingSub(min_len, 1);
    fin_offset -= fin_offset % padded;

    const fb0 = finalBlock(jobs[0].input, fin_offset, stride);
    const fb1 = finalBlock(jobs[1].input, fin_offset, stride);
    const fin_counts_delta = Vec2.set2(
        @as(u64, @intCast(fb0.block_len)),
        @as(u64, @intCast(fb1.block_len)),
    );

    let fin_last_block = Vec2.set1(0);
    let fin_last_node = Vec2.set1(0);
    if (finalizeYes(finalize)) {
        fin_last_block = flagsVec(fb0.should_finalize, fb1.should_finalize);
        fin_last_node = flagsVec(
            fb0.should_finalize && lastNodeYes(jobs[0].last_node),
            fb1.should_finalize && lastNodeYes(jobs[1].last_node),
        );
    }

    let offset: usize = 0;
    while (true) {
        let b0: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let b1: [BLOCKBYTES]u8 = [0; BLOCKBYTES];
        let counts_delta = Vec2.set1(0);
        let last_block = Vec2.set1(0);
        let last_node = Vec2.set1(0);

        if (offset == fin_offset) {
            b0 = fb0.block;
            b1 = fb1.block;
            counts_delta = fin_counts_delta;
            last_block = fin_last_block;
            last_node = fin_last_node;
        } else {
            copyBytes(b0[0..BLOCKBYTES], jobs[0].input[offset..offset + BLOCKBYTES]);
            copyBytes(b1[0..BLOCKBYTES], jobs[1].input[offset..offset + BLOCKBYTES]);
            counts_delta = Vec2.set1(@as(u64, @intCast(BLOCKBYTES)));
            last_block = Vec2.set1(0);
            last_node = Vec2.set1(0);
        }

        const m_vecs = transposeMsgVecs(&b0, &b1);
        addToCounts(&counts_lo, &counts_hi, counts_delta);
        compress2Transposed(&h_vecs, &m_vecs, counts_lo, counts_hi, last_block, last_node);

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

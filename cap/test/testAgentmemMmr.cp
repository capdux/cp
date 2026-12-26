// Origin: Pure-CP Stdlib Test Suite (lib/agentmem/mmr.cp) | Created: 2026-12-26
// Regression & Strict-RAII Zero-Leak Test Suite for cap:agentmem MMR Diversity Re-Ranking:
//   1. `textJaccardSimilarity` & `cosineSimilarityF32` primitives (ASCII/UTF-8/SIMD/edge guards)
//   2. Redundant high-score near-duplicate demotion & diverse item promotion at lambda=0.5
//   3. Degenerate extremes: lambda=1.0 (pure relevance) & lambda=0.0 (max diversity) + clamping
//   4. Dual-mode (`mmrRerankText`, `mmrRerankDense` with empty-vector fallback) & `mmrRerankMatrix`
//   5. Dedup threshold, `min_score` gating, empty/single/`top_k > len` boundaries & `cap.agentmem` parity

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import { ManagedVec } from "cap:col";
import {
    MmrError,
    MmrConfig,
    MmrCandidate,
    MmrRankedItem,
    textJaccardSimilarity,
    cosineSimilarityF32,
    mmrRerankText,
    mmrRerankDense,
    mmrRerankMatrix,
} from "cap:agentmem";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const diff = if (a >= b) a - b else b - a;
    return diff <= eps;
}

test("MMR primitives: textJaccardSimilarity & cosineSimilarityF32", () => {
    // Case-insensitive token-set Jaccard with duplicate collapsing
    expect_true(approxEq(textJaccardSimilarity("Rust Zig CP", "cp rust zig rust"), 1.0, 1e-9));
    expect_true(approxEq(textJaccardSimilarity("alpha beta gamma", "beta gamma delta"), 0.5, 1e-9));
    expect_true(approxEq(textJaccardSimilarity("hello world", "foo bar"), 0.0, 1e-9));
    expect_true(approxEq(textJaccardSimilarity("", ""), 0.0, 1e-9));
    expect_true(approxEq(textJaccardSimilarity("", "nonempty"), 0.0, 1e-9));

    // UTF-8 CJK tokenization
    const cjk_sim = textJaccardSimilarity("长期记忆检索", "长期记忆重排");
    // 6 unique chars vs 6 unique chars, intersection = 4 ("长","期","记","忆"), union = 8 -> 0.5
    expect_true(approxEq(cjk_sim, 0.5, 1e-9));

    // Dense f32 cosine similarity via SIMD @dot
    const v_x: [4]f32 = [1.0, 0.0, 0.0, 0.0];
    const v_x2: [4]f32 = [2.0, 0.0, 0.0, 0.0];
    const v_y: [4]f32 = [0.0, 1.0, 0.0, 0.0];
    const v_neg: [4]f32 = [-1.0, 0.0, 0.0, 0.0];
    const v_zero: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    const v_short: [2]f32 = [1.0, 0.0];

    expect_true(approxEq(cosineSimilarityF32(v_x[0..], v_x2[0..]), 1.0, 1e-6));
    expect_true(approxEq(cosineSimilarityF32(v_x[0..], v_y[0..]), 0.0, 1e-6));
    expect_true(approxEq(cosineSimilarityF32(v_x[0..], v_neg[0..]), -1.0, 1e-6));
    expect_true(approxEq(cosineSimilarityF32(v_x[0..], v_zero[0..]), 0.0, 1e-6));
    expect_true(approxEq(cosineSimilarityF32(v_x[0..], v_short[0..]), 0.0, 1e-6));
    expect_true(approxEq(cosineSimilarityF32(&.{}, &.{},), 0.0, 1e-6));
});

test("MMR text mode: redundant near-duplicate penalized & diverse item promoted to Top-2 at lambda=0.5", () => {
    const alloc = std.testing.allocator;

    const cands: [3]MmrCandidate = [
        MmrCandidate{ id: 101, relevance: 0.95, text: "zig compiler memory safety zero copy slices" },
        MmrCandidate{ id: 102, relevance: 0.94, text: "zig compiler memory safety zero copy slice" },
        MmrCandidate{ id: 103, relevance: 0.80, text: "postgresql wal checkpoint vacuum tuning" },
    ];

    const cfg = MmrConfig{ lambda: 0.5, top_k: 3, dedup_sim_threshold: 0.999 };
    const ranked = mmrRerankText(alloc, cands[0..], cfg)?;
    const items = ranked.asSlice();

    expect_eq(items.len, @as(usize, 3));
    // #1: highest relevance (id=101)
    expect_eq(items[0].id, @as(u64, 101));
    expect_eq(items[0].candidate_idx, @as(usize, 0));
    expect_true(approxEq(items[0].max_similarity, 0.0, 1e-9));
    expect_true(approxEq(items[0].mmr_score, 0.5 * 0.95, 1e-9));

    // #2: diverse item (id=103) jumps ahead of near-duplicate (id=102)
    expect_eq(items[1].id, @as(u64, 103));
    expect_eq(items[1].candidate_idx, @as(usize, 2));
    expect_true(approxEq(items[1].max_similarity, 0.0, 1e-9));
    expect_true(approxEq(items[1].mmr_score, 0.5 * 0.80, 1e-9));

    // #3: near-duplicate (id=102) pushed to last with high max_similarity penalty
    expect_eq(items[2].id, @as(u64, 102));
    expect_eq(items[2].candidate_idx, @as(usize, 1));
    expect_true(items[2].max_similarity > 0.7);
    const expected_mmr_2 = 0.5 * 0.94 - 0.5 * items[2].max_similarity;
    expect_true(approxEq(items[2].mmr_score, expected_mmr_2, 1e-9));
});

test("MMR extremes: lambda=1.0 pure relevance vs lambda=0.0 max diversity + clamping", () => {
    const alloc = std.testing.allocator;

    const e0: [4]f32 = [1.0, 0.0, 0.0, 0.0];
    const e1: [4]f32 = [0.98, 0.2, 0.0, 0.0]; // very similar to e0
    const e2: [4]f32 = [0.5, 0.866, 0.0, 0.0]; // moderately similar to e0
    const e3: [4]f32 = [0.0, 0.0, 1.0, 0.0]; // orthogonal to e0

    const cands: [4]MmrCandidate = [
        MmrCandidate{ id: 1, relevance: 0.95, embedding: e0[0..] },
        MmrCandidate{ id: 2, relevance: 0.90, embedding: e1[0..] },
        MmrCandidate{ id: 3, relevance: 0.70, embedding: e2[0..] },
        MmrCandidate{ id: 4, relevance: 0.40, embedding: e3[0..] },
    ];

    // lambda = 1.0 (and > 1.0 clamped to 1.0) -> pure relevance descending: 1, 2, 3, 4
    const pure_rel = mmrRerankDense(alloc, cands[0..], MmrConfig{ lambda: 1.5, top_k: 4 })?;
    const rel_items = pure_rel.asSlice();
    expect_eq(rel_items.len, @as(usize, 4));
    expect_eq(rel_items[0].id, @as(u64, 1));
    expect_eq(rel_items[1].id, @as(u64, 2));
    expect_eq(rel_items[2].id, @as(u64, 3));
    expect_eq(rel_items[3].id, @as(u64, 4));

    // lambda = 0.0 (and < 0.0 clamped to 0.0) -> seed is highest rel (id=1), then orthogonal (id=4)
    const max_div = mmrRerankDense(alloc, cands[0..], MmrConfig{ lambda: -0.5, top_k: 4 })?;
    const div_items = max_div.asSlice();
    expect_eq(div_items.len, @as(usize, 4));
    expect_eq(div_items[0].id, @as(u64, 1));
    expect_eq(div_items[1].id, @as(u64, 4));
    expect_eq(div_items[2].id, @as(u64, 3));
    expect_eq(div_items[3].id, @as(u64, 2));
});

test("MMR dense mode: mixed empty-vector graceful fallback to text Jaccard", () => {
    const alloc = std.testing.allocator;

    const e0: [3]f32 = [1.0, 0.0, 0.0];
    const cands: [3]MmrCandidate = [
        MmrCandidate{ id: 10, relevance: 0.90, text: "agent memory consolidation sleep", embedding: e0[0..] },
        MmrCandidate{ id: 20, relevance: 0.88, text: "agent memory consolidation sleep", embedding: &.{} },
        MmrCandidate{ id: 30, relevance: 0.75, text: "http3 quic congestion control", embedding: &.{} },
    ];

    // Candidate 20 has empty embedding -> falls back to text Jaccard (1.0 with #10), skipped by dedup_sim_threshold=0.999
    const ranked = mmrRerankDense(alloc, cands[0..], MmrConfig{ lambda: 0.6, top_k: 3, dedup_sim_threshold: 0.999 })?;
    const items = ranked.asSlice();
    expect_eq(items.len, @as(usize, 2));
    expect_eq(items[0].id, @as(u64, 10));
    expect_eq(items[1].id, @as(u64, 30));
});

test("MMR matrix mode: custom N x N similarity matrix, dedup & invalid dimension error", () => {
    const alloc = std.testing.allocator;

    const rels: [3]f64 = [0.92, 0.90, 0.78];
    const sim_mat: [9]f64 = [
        1.0, 0.95, 0.10,
        0.95, 1.0, 0.15,
        0.10, 0.15, 1.0,
    ];

    const ranked = mmrRerankMatrix(alloc, rels[0..], sim_mat[0..], MmrConfig{ lambda: 0.5, top_k: 3 })?;
    const items = ranked.asSlice();
    expect_eq(items.len, @as(usize, 3));
    expect_eq(items[0].candidate_idx, @as(usize, 0));
    expect_eq(items[1].candidate_idx, @as(usize, 2));
    expect_eq(items[2].candidate_idx, @as(usize, 1));
    expect_true(approxEq(items[1].max_similarity, 0.10, 1e-9));
    expect_true(approxEq(items[1].mmr_score, 0.5 * 0.78 - 0.5 * 0.10, 1e-9));

    // Invalid matrix length must return MmrError.InvalidMatrixDimension
    const bad_mat: [4]f64 = [1.0, 0.0, 0.0, 1.0];
    let got_dim_err = false;
    const bad_res = mmrRerankMatrix(alloc, rels[0..], bad_mat[0..], MmrConfig.defaults()) catch |e| blk: {
        if (e == MmrError.InvalidMatrixDimension) {
            got_dim_err = true;
        }
        break :blk ManagedVec<MmrRankedItem>.init(alloc);
    };
    * = bad_res.length();
    expect_true(got_dim_err);
});

test("MMR boundary conditions: empty, single element, top_k > len, min_score & cap.agentmem parity", () => {
    const alloc = std.testing.allocator;

    // Empty input
    const empty_txt = mmrRerankText(alloc, &.{}, MmrConfig.defaults())?;
    expect_eq(empty_txt.length(), @as(usize, 0));

    const empty_dense = mmrRerankDense(alloc, &.{}, MmrConfig.defaults())?;
    expect_eq(empty_dense.length(), @as(usize, 0));

    const empty_mat = mmrRerankMatrix(alloc, &.{}, &.{}, MmrConfig.defaults())?;
    expect_eq(empty_mat.length(), @as(usize, 0));

    // Single element with top_k > len
    const single: [1]MmrCandidate = [
        MmrCandidate{ id: 777, relevance: 0.85, text: "single memory item" },
    ];
    const one_res = mmrRerankText(alloc, single[0..], MmrConfig{ lambda: 0.7, top_k: 50 })?;
    expect_eq(one_res.length(), @as(usize, 1));
    expect_eq(one_res.asSlice()[0].id, @as(u64, 777));

    // top_k == 0 returns empty
    const zero_k = mmrRerankText(alloc, single[0..], MmrConfig{ lambda: 0.7, top_k: 0 })?;
    expect_eq(zero_k.length(), @as(usize, 0));

    // min_score filtering
    const min_filtered = mmrRerankText(alloc, single[0..], MmrConfig{ lambda: 0.7, top_k: 5, min_score: 0.90 })?;
    expect_eq(min_filtered.length(), @as(usize, 0));

    // MmrConfig.defaults() parity
    const def_cfg = MmrConfig.defaults();
    expect_true(approxEq(def_cfg.clampedLambda(), 0.7, 1e-9));
    const facade_res = mmrRerankText(alloc, single[0..], def_cfg)?;
    expect_eq(facade_res.length(), @as(usize, 1));
    expect_eq(facade_res.asSlice()[0].id, @as(u64, 777));
});

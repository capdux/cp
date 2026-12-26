// Origin: Pure-CP Stdlib (Maximal Marginal Relevance Diversity Re-Ranking: Text Jaccard, SIMD @dot Dense Cosine & Precomputed Similarity Matrix) | Created: 2026-12-26
// Pure CP Strict-RAII (`--strict-raii` 0 violations, zero manual heap allocs) MMR diversity re-ranking engine:
//   1. `textJaccardSimilarity`: zero-allocation ASCII case-insensitive + UTF-8 token-set Jaccard similarity
//   2. `cosineSimilarityF32`: 8-lane SIMD `@dot` dense vector cosine similarity with NaN/Inf/zero-norm guards
//   3. `mmrRerankText`: text-mode MMR re-ranking over arbitrary-length candidate slices
//   4. `mmrRerankDense`: dense-embedding MMR re-ranking with graceful empty-vector fallback to text Jaccard
//   5. `mmrRerankMatrix`: generic N x N precomputed similarity matrix MMR re-ranking for custom metrics

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// 1. Public Error, Configuration & Data Models
// ============================================================================

pub err MmrError {
    OutOfMemory,
    InvalidMatrixDimension,
}

/// Configuration for Maximal Marginal Relevance (MMR) diversity re-ranking:
/// `mmr(d) = lambda * relevance(d) - (1 - lambda) * max_{s in S} sim(d, s)`.
pub struct MmrConfig {
    pub lambda: f64 = 0.7;
    pub top_k: usize = 10;
    pub min_score: f64 = -1.0e9;
    pub dedup_sim_threshold: f64 = 0.999;

    pub static fn defaults(): MmrConfig {
        return MmrConfig{};
    }

    /// Returns `lambda` clamped to `[0.0, 1.0]` (defaults to `0.7` if NaN/Inf).
    pub fn clampedLambda(): f64 {
        if (!isFiniteF64(_.lambda)) return 0.7;
        if (_.lambda < 0.0) return 0.0;
        if (_.lambda > 1.0) return 1.0;
        return _.lambda;
    }
}

/// Input candidate for text-mode or dense-embedding MMR re-ranking.
pub struct MmrCandidate {
    pub id: u64 = 0;
    pub relevance: f64 = 0.0;
    pub text: []const u8 = "";
    pub embedding: []const f32 = &.{};
}

/// Output ranked item produced by MMR re-ranking.
pub struct MmrRankedItem {
    pub candidate_idx: usize = 0;
    pub id: u64 = 0;
    pub relevance: f64 = 0.0;
    pub max_similarity: f64 = 0.0;
    pub mmr_score: f64 = 0.0;
}

// ============================================================================
// 2. Internal Numeric & Tokenization Helpers (Zero Heap Allocation)
// ============================================================================

fn isFiniteF64(x: f64): bool {
    return !std.math.isNan(x) && !std.math.isInf(x);
}

fn isFiniteF32(x: f32): bool {
    return !std.math.isNan(x) && !std.math.isInf(x);
}

fn clampCosineF64(x: f64): f64 {
    if (x > 1.0) return 1.0;
    if (x < -1.0) return -1.0;
    return x;
}

fn sanitizeSim(sim: f64): f64 {
    if (!isFiniteF64(sim)) return 0.0;
    return sim;
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiTokenChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn utf8CharLen(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn hashTokenIgnoreCase(tok: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < tok.len) : (i += 1) {
        h ^= asciiLower(tok[i]) as u64;
        h = h *% 1099511628211;
    }
    return h;
}

struct TokenSpan {
    start: usize = 0;
    end: usize = 0;
    next_pos: usize = 0;
}

fn nextToken(text: []const u8, from_pos: usize): TokenSpan? {
    let i: usize = from_pos;
    while (i < text.len) {
        const c = text[i];
        if (isAsciiTokenChar(c)) {
            const start = i;
            while (i < text.len && isAsciiTokenChar(text[i])) : (i += 1) {}
            return TokenSpan{ start: start, end: i, next_pos: i };
        }
        if (c >= 0x80) {
            const start = i;
            const step = utf8CharLen(c);
            const end = if (start + step <= text.len) start + step else text.len;
            return TokenSpan{ start: start, end: end, next_pos: end };
        }
        i += 1;
    }
    return null;
}

fn tokenAppearsInPrefix(text: []const u8, limit_pos: usize, needle: []const u8, needle_hash: u64): bool {
    let pos: usize = 0;
    while (pos < limit_pos) {
        if (sp := nextToken(text, pos)) {
            if (sp.start >= limit_pos) return false;
            const tok = text[sp.start..sp.end];
            if (tok.len == needle.len && hashTokenIgnoreCase(tok) == needle_hash && asciiEqlIgnoreCase(tok, needle)) {
                return true;
            }
            pos = sp.next_pos;
        } else {
            return false;
        }
    }
    return false;
}

fn tokenAppearsInText(text: []const u8, needle: []const u8, needle_hash: u64): bool {
    return tokenAppearsInPrefix(text, text.len, needle, needle_hash);
}

// ============================================================================
// 3. Public Similarity Primitives
// ============================================================================

/// Computes exact case-insensitive ASCII + UTF-8 token-set Jaccard similarity
/// in `[0.0, 1.0]` with zero heap allocation and no token-count ceiling.
pub fn textJaccardSimilarity(a: []const u8, b: []const u8): f64 {
    let count_a: usize = 0;
    let inter: usize = 0;

    let pos_a: usize = 0;
    while (pos_a < a.len) {
        if (sp := nextToken(a, pos_a)) {
            const tok = a[sp.start..sp.end];
            const h = hashTokenIgnoreCase(tok);
            if (!tokenAppearsInPrefix(a, sp.start, tok, h)) {
                count_a += 1;
                if (tokenAppearsInText(b, tok, h)) {
                    inter += 1;
                }
            }
            pos_a = sp.next_pos;
        } else {
            break;
        }
    }

    let count_b: usize = 0;
    let pos_b: usize = 0;
    while (pos_b < b.len) {
        if (sp := nextToken(b, pos_b)) {
            const tok = b[sp.start..sp.end];
            const h = hashTokenIgnoreCase(tok);
            if (!tokenAppearsInPrefix(b, sp.start, tok, h)) {
                count_b += 1;
            }
            pos_b = sp.next_pos;
        } else {
            break;
        }
    }

    if (count_a == 0 && count_b == 0) {
        if (a.len == 0 && b.len == 0) return 0.0;
        return if (asciiEqlIgnoreCase(a, b)) 1.0 else 0.0;
    }
    if (count_a == 0 || count_b == 0) return 0.0;

    const union_sz = count_a + count_b - inter;
    if (union_sz == 0) return 0.0;
    return (@as(f64, @floatFromInt(inter))) / (@as(f64, @floatFromInt(union_sz)));
}

/// Computes dense f32 cosine similarity in `[-1.0, 1.0]` using CP native SIMD `@dot`.
/// Returns `0.0` on empty slices, mismatched dimensions, zero norms, or non-finite values.
pub fn cosineSimilarityF32(a: []const f32, b: []const f32): f64 {
    if (a.len == 0 || b.len == 0 || a.len != b.len) return 0.0;

    const na_f32: f32 = @dot(a, a);
    const nb_f32: f32 = @dot(b, b);
    if (!isFiniteF32(na_f32) || !isFiniteF32(nb_f32) || na_f32 <= 0.0 || nb_f32 <= 0.0) {
        return 0.0;
    }

    const ab_f32: f32 = @dot(a, b);
    if (!isFiniteF32(ab_f32)) return 0.0;

    const denom: f64 = @sqrt(na_f32 as f64) * @sqrt(nb_f32 as f64);
    if (denom <= 0.0 || !isFiniteF64(denom)) return 0.0;
    return clampCosineF64((ab_f32 as f64) / denom);
}

fn denseOrFallbackSimilarity(a: MmrCandidate, b: MmrCandidate): f64 {
    if (a.embedding.len > 0 && a.embedding.len == b.embedding.len) {
        return cosineSimilarityF32(a.embedding, b.embedding);
    }
    if (a.text.len > 0 || b.text.len > 0) {
        return textJaccardSimilarity(a.text, b.text);
    }
    return 0.0;
}

// ============================================================================
// 4. Shared MMR Selection Helpers
// ============================================================================

fn shouldSkipDuplicate(lambda: f64, max_sim: f64, has_selected: bool, dedup_threshold: f64): bool {
    if (!has_selected) return false;
    if (lambda >= 1.0) return false;
    if (!isFiniteF64(dedup_threshold)) return false;
    return max_sim >= dedup_threshold;
}

fn pickNextCandidate(
    n: usize,
    relevances: []const f64,
    selected: []const bool,
    max_sims: []const f64,
    has_selected: bool,
    lambda: f64,
    min_score: f64,
    dedup_threshold: f64,
): usize? {
    let best_idx: usize? = null;
    let best_mmr: f64 = -std.math.inf(f64);
    let best_rel: f64 = -std.math.inf(f64);

    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (selected[i]) continue;
        const rel = relevances[i];
        if (!isFiniteF64(rel) || rel < min_score) continue;

        const msim = max_sims[i];
        if (shouldSkipDuplicate(lambda, msim, has_selected, dedup_threshold)) continue;

        const mmr_val = (lambda * rel) - ((1.0 - lambda) * msim);
        if (best_idx == null || mmr_val > best_mmr || (mmr_val == best_mmr && rel > best_rel)) {
            best_idx = i;
            best_mmr = mmr_val;
            best_rel = rel;
        }
    }
    return best_idx;
}

// ============================================================================
// 5. Public Dual-Mode & Matrix MMR Re-Ranking APIs
// ============================================================================

/// Re-ranks candidates using Maximal Marginal Relevance (MMR) with text token-set Jaccard similarity.
pub fn mmrRerankText(
    alloc: std.mem.Allocator,
    candidates: []const MmrCandidate,
    config: MmrConfig,
): ManagedVec<MmrRankedItem>! {
    const n = candidates.len;
    if (n == 0 || config.top_k == 0) return ManagedVec<MmrRankedItem>.init(alloc);

    let result = ManagedVec<MmrRankedItem>.init(alloc);
    const lambda = config.clampedLambda();
    const limit = if (config.top_k < n) config.top_k else n;
    result.reserve(limit)?;

    let relevances = ManagedVec<f64>.init(alloc);
    relevances.reserve(n)?;
    let selected = ManagedVec<bool>.init(alloc);
    selected.reserve(n)?;
    let max_sims = ManagedVec<f64>.init(alloc);
    max_sims.reserve(n)?;

    let i: usize = 0;
    while (i < n) : (i += 1) {
        relevances.appendAssumeCapacity(candidates[i].relevance);
        selected.appendAssumeCapacity(false);
        max_sims.appendAssumeCapacity(0.0);
    }

    let picked: usize = 0;
    while (picked < limit) {
        const chosen = pickNextCandidate(
            n,
            relevances.asSlice(),
            selected.asSlice(),
            max_sims.asSlice(),
            picked > 0,
            lambda,
            config.min_score,
            config.dedup_sim_threshold,
        ) ?? break;

        let sel_slice = selected.asMutSlice();
        let msim_slice = max_sims.asMutSlice();
        sel_slice[chosen] = true;

        const rel = candidates[chosen].relevance;
        const msim = msim_slice[chosen];
        const mmr_val = (lambda * rel) - ((1.0 - lambda) * msim);

        result.appendAssumeCapacity(MmrRankedItem{
            candidate_idx: chosen,
            id: candidates[chosen].id,
            relevance: rel,
            max_similarity: msim,
            mmr_score: mmr_val,
        });
        picked += 1;
        if (picked >= limit) break;

        if (lambda < 1.0) {
            const chosen_text = candidates[chosen].text;
            let ci: usize = 0;
            while (ci < n) : (ci += 1) {
                if (!sel_slice[ci]) {
                    const sim = sanitizeSim(textJaccardSimilarity(candidates[ci].text, chosen_text));
                    if (sim > msim_slice[ci]) {
                        msim_slice[ci] = sim;
                    }
                }
            }
        }
    }

    return move result;
}

/// Re-ranks candidates using Maximal Marginal Relevance (MMR) with dense f32 cosine similarity.
/// Automatically falls back to text Jaccard similarity when either candidate lacks a matching embedding.
pub fn mmrRerankDense(
    alloc: std.mem.Allocator,
    candidates: []const MmrCandidate,
    config: MmrConfig,
): ManagedVec<MmrRankedItem>! {
    const n = candidates.len;
    if (n == 0 || config.top_k == 0) return ManagedVec<MmrRankedItem>.init(alloc);

    let result = ManagedVec<MmrRankedItem>.init(alloc);
    const lambda = config.clampedLambda();
    const limit = if (config.top_k < n) config.top_k else n;
    result.reserve(limit)?;

    let relevances = ManagedVec<f64>.init(alloc);
    relevances.reserve(n)?;
    let selected = ManagedVec<bool>.init(alloc);
    selected.reserve(n)?;
    let max_sims = ManagedVec<f64>.init(alloc);
    max_sims.reserve(n)?;

    let i: usize = 0;
    while (i < n) : (i += 1) {
        relevances.appendAssumeCapacity(candidates[i].relevance);
        selected.appendAssumeCapacity(false);
        max_sims.appendAssumeCapacity(0.0);
    }

    let picked: usize = 0;
    while (picked < limit) {
        const chosen = pickNextCandidate(
            n,
            relevances.asSlice(),
            selected.asSlice(),
            max_sims.asSlice(),
            picked > 0,
            lambda,
            config.min_score,
            config.dedup_sim_threshold,
        ) ?? break;

        let sel_slice = selected.asMutSlice();
        let msim_slice = max_sims.asMutSlice();
        sel_slice[chosen] = true;

        const rel = candidates[chosen].relevance;
        const msim = msim_slice[chosen];
        const mmr_val = (lambda * rel) - ((1.0 - lambda) * msim);

        result.appendAssumeCapacity(MmrRankedItem{
            candidate_idx: chosen,
            id: candidates[chosen].id,
            relevance: rel,
            max_similarity: msim,
            mmr_score: mmr_val,
        });
        picked += 1;
        if (picked >= limit) break;

        if (lambda < 1.0) {
            const chosen_cand = candidates[chosen];
            let ci: usize = 0;
            while (ci < n) : (ci += 1) {
                if (!sel_slice[ci]) {
                    const sim = sanitizeSim(denseOrFallbackSimilarity(candidates[ci], chosen_cand));
                    if (sim > msim_slice[ci]) {
                        msim_slice[ci] = sim;
                    }
                }
            }
        }
    }

    return move result;
}

/// Re-ranks candidates using Maximal Marginal Relevance (MMR) over a caller-supplied
/// row-major `N x N` precomputed similarity matrix (`sim_matrix[i * N + j]`).
pub fn mmrRerankMatrix(
    alloc: std.mem.Allocator,
    relevances: []const f64,
    sim_matrix: []const f64,
    config: MmrConfig,
): ManagedVec<MmrRankedItem>! {
    const n = relevances.len;
    if (n == 0) return ManagedVec<MmrRankedItem>.init(alloc);

    const expected_len = std.math.mul(usize, n, n) catch return MmrError.InvalidMatrixDimension;
    if (sim_matrix.len < expected_len) return MmrError.InvalidMatrixDimension;
    if (config.top_k == 0) return ManagedVec<MmrRankedItem>.init(alloc);

    let result = ManagedVec<MmrRankedItem>.init(alloc);
    const lambda = config.clampedLambda();
    const limit = if (config.top_k < n) config.top_k else n;
    result.reserve(limit)?;

    let selected = ManagedVec<bool>.init(alloc);
    selected.reserve(n)?;
    let max_sims = ManagedVec<f64>.init(alloc);
    max_sims.reserve(n)?;

    let i: usize = 0;
    while (i < n) : (i += 1) {
        selected.appendAssumeCapacity(false);
        max_sims.appendAssumeCapacity(0.0);
    }

    let picked: usize = 0;
    while (picked < limit) {
        const chosen = pickNextCandidate(
            n,
            relevances,
            selected.asSlice(),
            max_sims.asSlice(),
            picked > 0,
            lambda,
            config.min_score,
            config.dedup_sim_threshold,
        ) ?? break;

        let sel_slice = selected.asMutSlice();
        let msim_slice = max_sims.asMutSlice();
        sel_slice[chosen] = true;

        const rel = relevances[chosen];
        const msim = msim_slice[chosen];
        const mmr_val = (lambda * rel) - ((1.0 - lambda) * msim);

        result.appendAssumeCapacity(MmrRankedItem{
            candidate_idx: chosen,
            id: chosen as u64,
            relevance: rel,
            max_similarity: msim,
            mmr_score: mmr_val,
        });
        picked += 1;
        if (picked >= limit) break;

        if (lambda < 1.0) {
            const row_base = chosen * n;
            let ci: usize = 0;
            while (ci < n) : (ci += 1) {
                if (!sel_slice[ci]) {
                    const sim_a = sanitizeSim(sim_matrix[ci * n + chosen]);
                    const sim_b = sanitizeSim(sim_matrix[row_base + ci]);
                    const sim = if (sim_a >= sim_b) sim_a else sim_b;
                    if (sim > msim_slice[ci]) {
                        msim_slice[ci] = sim;
                    }
                }
            }
        }
    }

    return move result;
}

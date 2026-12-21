// Source: cp/lib/vector/flat_index.cp (In-Memory Vector Index with Cosine/Dot/L2 Metrics)
// High-performance in-memory dense vector index powered by SIMD similarity kernels from cap:math.

const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";
import { cosineSimilarityF32, dotF32, euclideanDistanceF32 } from "cap:math";

/// Error set for dense vector index operations.
pub err VectorError {
    DimensionMismatch,
    InvalidDimension,
    OutOfMemory,
}

/// Similarity / distance metric used by `VectorIndex`.
pub enum DistanceMetric {
    Cosine,
    Dot,
    Euclidean,
}

/// Unified search result entry returned by `VectorIndex`, `Bm25Index`, and `RrfFusion`.
pub struct SearchHit {
    id: string = "";
    score: f32 = 0.0;
    meta: string = "";
}

struct VectorEntry {
    id: []u8 = [];
    vec: []f32 = [];
    meta: []u8 = [];
}

fn hitBetterDesc(a: SearchHit, b: SearchHit): bool {
    if (a.score != b.score) return a.score > b.score;
    return std.mem.order(u8, a.id, b.id) == .lt;
}

fn sortHitsDesc(hits: []SearchHit) {
    if (hits.len <= 1) return;
    // Max-heapify then extract to sort descending using hitBetterDesc.
    // Using a min-heap of "worse" elements at the root gives ascending order of worst->best;
    // popping to the end yields descending best->worst in O(N log N) in-place.
    let n = hits.len;
    let i: usize = n / 2;
    while (i > 0) {
        i -= 1;
        siftDownWorstRoot(hits, i, n);
    }
    let end: usize = n;
    while (end > 1) {
        end -= 1;
        const tmp = hits[0];
        hits[0] = hits[end];
        hits[end] = tmp;
        siftDownWorstRoot(hits, 0, end);
    }
}

fn siftDownWorstRoot(hits: []SearchHit, start: usize, len: usize) {
    let idx = start;
    while (true) {
        const left = idx * 2 + 1;
        if (left >= len) break;
        const right = left + 1;
        let worst = left;
        // Pick the strictly worse element between left and right (i.e. NOT hitBetterDesc).
        if (right < len && hitBetterDesc(hits[worst], hits[right])) {
            worst = right;
        }
        if (!hitBetterDesc(hits[idx], hits[worst])) break;
        const tmp = hits[idx];
        hits[idx] = hits[worst];
        hits[worst] = tmp;
        idx = worst;
    }
}

/// In-memory flat vector index supporting O(1) upsert/remove and SIMD top-k search.
/// Returned `SearchHit.id` and `SearchHit.meta` slices borrow from the index until
/// the corresponding entry is updated, removed, or `deinit()` is called.
pub struct VectorIndex {
    alloc: std.mem.Allocator = undefined;
    dim: usize = 0;
    metric: DistanceMetric = .Cosine;
    entries: ManagedVec<VectorEntry> = undefined;
    id_to_index: ManagedStringMap<usize> = undefined;

    /// Initializes a `VectorIndex` for vectors of dimension `dim` and metric `metric`.
    pub static fn init(
        alloc: std.mem.Allocator,
        dim: usize,
        metric: DistanceMetric,
    ): VectorIndex ! VectorError {
        if (dim == 0) return VectorError.InvalidDimension;
        return VectorIndex{
            alloc: alloc,
            dim: dim,
            metric: metric,
            entries: ManagedVec<VectorEntry>.init(alloc),
            id_to_index: ManagedStringMap<usize>.init(alloc),
        };
    }

    /// Releases all memory owned by the index.
    pub fn deinit(*_) {
        unsafe {
            for (e of _.entries.items) {
                if (e.id.len > 0) _.alloc.free(e.id);
                if (e.vec.len > 0) _.alloc.free(e.vec);
                if (e.meta.len > 0) _.alloc.free(e.meta);
            }
        }
        _.entries.deinit();
        _.id_to_index.deinit();
    }

    /// Returns the number of indexed vectors.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Inserts a new vector or overwrites the existing vector and metadata for `id`.
    /// Returns `VectorError.DimensionMismatch` if `vec.len != dim`.
    pub fn upsert(*_, id: string, vec: []const f32, meta: string = ""): void ! VectorError {
        if (vec.len != _.dim) return VectorError.DimensionMismatch;

        if (existing_idx := _.id_to_index.get(id)) {
            @memcpy(_.entries.items[existing_idx].vec, vec);
            const new_meta: []u8 = if (meta.len > 0) unsafe { _.alloc.dupe(u8, meta)? } else [];
            if (_.entries.items[existing_idx].meta.len > 0) {
                unsafe { _.alloc.free(_.entries.items[existing_idx].meta); }
            }
            _.entries.items[existing_idx].meta = new_meta;
        } else {
            const owned_id: []u8 = if (id.len > 0) unsafe { _.alloc.dupe(u8, id)? } else [];
            errdefer unsafe { if (owned_id.len > 0) _.alloc.free(owned_id); }

            const owned_vec = unsafe { _.alloc.dupe(f32, vec)? };
            errdefer unsafe { _.alloc.free(owned_vec); }

            const owned_meta: []u8 = if (meta.len > 0) unsafe { _.alloc.dupe(u8, meta)? } else [];
            errdefer unsafe { if (owned_meta.len > 0) _.alloc.free(owned_meta); }

            const new_idx = _.entries.items.len;
            _.entries.push(VectorEntry{
                id: owned_id,
                vec: owned_vec,
                meta: owned_meta,
            }) catch return VectorError.OutOfMemory;
            errdefer * = _.entries.pop();

            _.id_to_index.put(owned_id, new_idx) catch return VectorError.OutOfMemory;
        }
    }

    /// Removes the vector with `id` in O(1) time. Returns `true` if removed, `false` if absent.
    pub fn remove(*_, id: string): bool {
        const idx = _.id_to_index.get(id) ?? return false;
        * = _.id_to_index.remove(id);

        const removed = _.entries.items[idx];
        unsafe {
            if (removed.id.len > 0) _.alloc.free(removed.id);
            if (removed.vec.len > 0) _.alloc.free(removed.vec);
            if (removed.meta.len > 0) _.alloc.free(removed.meta);
        }

        const last_idx = _.entries.items.len - 1;
        if (idx != last_idx) {
            const last_entry = _.entries.items[last_idx];
            _.entries.items[idx] = last_entry;
            if (ptr := _.id_to_index.getPtr(last_entry.id)) {
                ptr.* = idx;
            }
        }
        * = _.entries.pop();
        return true;
    }

    /// Searches for up to `top_k` vectors with relevance score `>= min_score`,
    /// sorted in descending order of relevance.
    /// For `DistanceMetric.Euclidean`, distance `d` is converted to similarity `1.0 / (1.0 + d)`.
    /// Caller owns the returned slice (`alloc.free(hits)`).
    pub fn search(
        alloc: std.mem.Allocator,
        query: []const f32,
        top_k: usize,
        min_score: f32 = -3.4028234e38,
    ): ([]SearchHit) ! VectorError {
        if (query.len != _.dim) return VectorError.DimensionMismatch;
        if (top_k == 0 || _.entries.items.len == 0) {
            return unsafe { alloc.alloc(SearchHit, 0)? };
        }

        let candidates = ManagedVec<SearchHit>.init(alloc);
        defer candidates.deinit();

        for (e of _.entries.items) {
            const score: f32 = switch (_.metric) {
                .Cosine => cosineSimilarityF32(query, e.vec),
                .Dot => dotF32(query, e.vec),
                .Euclidean => 1.0 / (1.0 + euclideanDistanceF32(query, e.vec)),
            };
            if (!std.math.isNan(score) && score >= min_score) {
                candidates.push(SearchHit{
                    id: e.id,
                    score: score,
                    meta: e.meta,
                }) catch return VectorError.OutOfMemory;
            }
        }

        if (candidates.items.len == 0) {
            return unsafe { alloc.alloc(SearchHit, 0)? };
        }

        sortHitsDesc(candidates.items);
        const out_len = if (top_k < candidates.items.len) top_k else candidates.items.len;
        let out = unsafe { alloc.alloc(SearchHit, out_len)? };
        @memcpy(out, candidates.items[0..out_len]);
        return out;
    }
}

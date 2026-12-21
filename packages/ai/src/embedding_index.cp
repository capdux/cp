// Vector Store, BM25 Lexical Index, Hybrid Retrieval (RRF), Metadata Filter DSL,
// Semantic Text Splitter & Embedding Cache
// (Production RAG & retrieval subsystem built on ai@7.1.1 embed.cp & rerank.cp).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, jsonEqual } from "./types.cp";
import { cosineSimilarity, dotProduct, euclideanDistance, normalizeVector } from "./embed.cp";
import { eqlIgnoreCase, toLowerAlloc, containsStr, fnv1aHash64, currentTimeMs, trimWhitespace } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Metadata Filter DSL (Eq, Neq, Gt, Gte, Lt, Lte, Contains, In, And, Or, Not)
// ============================================================================

pub enum FilterOp {
    Eq,
    Neq,
    Gt,
    Gte,
    Lt,
    Lte,
    Contains,
    StartsWith,
    Exists,
}

pub struct MetadataPredicate {
    field: string,
    op: FilterOp = .Eq,
    value: JSONValue = JSONValue.nil(),

    pub fn matches(metadata: JSONValue): bool {
        if (metadata.kind != .Object) return false;
        let maybe_fv = metadata.getField(_.field);
        if (_.op == .Exists) {
            let want = _.value.asBool() orelse true;
            return (maybe_fv != null) == want;
        }
        let fv = maybe_fv orelse return false;
        switch (_.op) {
            .Eq => return jsonEqual(fv, _.value),
            .Neq => return !jsonEqual(fv, _.value),
            .Gt => {
                if (a := fv.asFloat()) {
                    if (b := _.value.asFloat()) return a > b;
                }
                return false;
            },
            .Gte => {
                if (a := fv.asFloat()) {
                    if (b := _.value.asFloat()) return a >= b;
                }
                return false;
            },
            .Lt => {
                if (a := fv.asFloat()) {
                    if (b := _.value.asFloat()) return a < b;
                }
                return false;
            },
            .Lte => {
                if (a := fv.asFloat()) {
                    if (b := _.value.asFloat()) return a <= b;
                }
                return false;
            },
            .Contains => {
                if (s := fv.asString()) {
                    if (needle := _.value.asString()) return containsStr(s, needle);
                }
                if (arr := fv.asArray()) {
                    for (el of arr) {
                        if (jsonEqual(el, _.value)) return true;
                    }
                }
                return false;
            },
            .StartsWith => {
                if (s := fv.asString()) {
                    if (pfx := _.value.asString()) {
                        return s.len >= pfx.len && strEq(s[0..pfx.len], pfx);
                    }
                }
                return false;
            },
            .Exists => return true,
        }
    }
}

pub enum FilterCombinator {
    AllOf,
    AnyOf,
}

pub struct MetadataFilter {
    combinator: FilterCombinator = .AllOf,
    predicates: []const MetadataPredicate = [],

    pub fn matches(metadata: JSONValue): bool {
        if (_.predicates.len == 0) return true;
        switch (_.combinator) {
            .AllOf => {
                for (p of _.predicates) {
                    if (!p.matches(metadata)) return false;
                }
                return true;
            },
            .AnyOf => {
                for (p of _.predicates) {
                    if (p.matches(metadata)) return true;
                }
                return false;
            },
        }
    }
}

// ============================================================================
// Distance Metric & In-Memory Vector Store
// ============================================================================

pub enum DistanceMetric {
    Cosine,
    DotProduct,
    Euclidean,
}

pub struct VectorRecord {
    id: string,
    text: string = "",
    vector: []const f64 = [],
    metadata: JSONValue = JSONValue.nil(),
    created_at_ms: i64 = 0,
}

pub struct VectorSearchHit {
    id: string,
    text: string,
    score: f64,
    metadata: JSONValue = JSONValue.nil(),
    record_index: usize = 0,
}

pub struct VectorQueryOptions {
    top_k: usize = 10,
    min_score: f64? = null,
    metric: DistanceMetric = .Cosine,
    filter: MetadataFilter? = null,
}

pub struct InMemoryVectorStore {
    dimensions: usize = 0,
    records: std.ArrayListUnmanaged(VectorRecord) = std.ArrayListUnmanaged(VectorRecord).empty,

    pub static fn init(dimensions: usize): InMemoryVectorStore {
        return InMemoryVectorStore{ dimensions: dimensions };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.records.deinit(allocator);
    }

    pub fn upsert(*_, allocator: std.mem.Allocator, rec: VectorRecord)! {
        if (_.dimensions > 0 && rec.vector.len != _.dimensions) {
            return error.VectorDimensionMismatch;
        }
        if (_.dimensions == 0 && rec.vector.len > 0) {
            _.dimensions = rec.vector.len;
        }
        let stamped = VectorRecord{
            id: rec.id,
            text: rec.text,
            vector: rec.vector,
            metadata: rec.metadata,
            created_at_ms: if (rec.created_at_ms == 0) currentTimeMs() else rec.created_at_ms,
        };

        let i: usize = 0;
        while (i < _.records.items.len) {
            if (strEq(_.records.items[i].id, stamped.id)) {
                _.records.items[i] = stamped;
                return;
            }
            i += 1;
        }
        try _.records.append(allocator, stamped);
    }

    pub fn upsertBatch(*_, allocator: std.mem.Allocator, recs: []const VectorRecord)! {
        for (r of recs) {
            try _.upsert(allocator, r);
        }
    }

    pub fn get(id: string): VectorRecord? {
        for (r of _.records.items) {
            if (strEq(r.id, id)) return r;
        }
        return null;
    }

    pub fn delete(*_, id: string): bool {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (strEq(_.records.items[i].id, id)) {
                * = _.records.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn count(): usize {
        return _.records.items.len;
    }

    pub fn clear(*_) {
        _.records.clearRetainingCapacity();
    }

    pub fn query(
        allocator: std.mem.Allocator,
        query_vec: []const f64,
        opts: VectorQueryOptions
    ): ![]VectorSearchHit {
        if (_.dimensions > 0 && query_vec.len != _.dimensions) {
            return error.VectorDimensionMismatch;
        }
        let hits = ManagedVec<VectorSearchHit>.init(allocator);

        let i: usize = 0;
        while (i < _.records.items.len) {
            let rec = _.records.items[i];
            if (flt := opts.filter) {
                if (!flt.matches(rec.metadata)) {
                    i += 1;
                    continue;
                }
            }
            let score: f64 = 0.0;
            switch (opts.metric) {
                .Cosine => score = try cosineSimilarity(query_vec, rec.vector),
                .DotProduct => score = try dotProduct(query_vec, rec.vector),
                .Euclidean => {
                    let dist = try euclideanDistance(query_vec, rec.vector);
                    score = 1.0 / (1.0 + dist);
                },
            }
            if (ms := opts.min_score) {
                if (score < ms) {
                    i += 1;
                    continue;
                }
            }
            try hits.push(VectorSearchHit{
                id: rec.id,
                text: rec.text,
                score: score,
                metadata: rec.metadata,
                record_index: i,
            });
            i += 1;
        }

        sortHitsDesc(hits.items);
        let limit = if (opts.top_k > 0 && opts.top_k < hits.items.len) opts.top_k else hits.items.len;
        let out = try unsafe { allocator.alloc(VectorSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = hits.items[k];
            k += 1;
        }
        hits.deinit();
        return out;
    }

    pub fn maximalMarginalRelevance(
        allocator: std.mem.Allocator,
        query_vec: []const f64,
        top_k: usize,
        fetch_k: usize,
        lambda_mult: f64
    ): ![]VectorSearchHit {
        let initial = try _.query(allocator, query_vec, VectorQueryOptions{
            top_k: if (fetch_k > top_k) fetch_k else top_k * 3,
            metric: .Cosine,
        });
        defer { unsafe { allocator.free(initial); } }
        if (initial.len == 0) return try unsafe { allocator.alloc(VectorSearchHit, 0) };

        let selected = std.ArrayListUnmanaged(VectorSearchHit).empty;
        errdefer selected.deinit(allocator);
        let used = try unsafe { allocator.alloc(bool, initial.len) };
        defer { unsafe { allocator.free(used); } }
        @memset(used, false);

        let target = if (top_k > 0 && top_k < initial.len) top_k else initial.len;
        while (selected.items.len < target) {
            let best_idx: usize? = null;
            let best_mmr: f64 = -1e18;
            let ci: usize = 0;
            while (ci < initial.len) {
                if (used[ci]) {
                    ci += 1;
                    continue;
                }
                let cand = initial[ci];
                let cand_vec = _.records.items[cand.record_index].vector;
                let max_sim: f64 = 0.0;
                for (sel of selected.items) {
                    let sel_vec = _.records.items[sel.record_index].vector;
                    let sim = cosineSimilarity(cand_vec, sel_vec) catch 0.0;
                    if (sim > max_sim) max_sim = sim;
                }
                let mmr = lambda_mult * cand.score - (1.0 - lambda_mult) * max_sim;
                if (mmr > best_mmr) {
                    best_mmr = mmr;
                    best_idx = ci;
                }
                ci += 1;
            }
            if (bi := best_idx) {
                used[bi] = true;
                let picked = initial[bi];
                picked.score = best_mmr;
                try selected.append(allocator, picked);
            } else {
                break;
            }
        }
        return try selected.toOwnedSlice(allocator);
    }
}

fn sortHitsDesc(items: []VectorSearchHit) {
    let i: usize = 1;
    while (i < items.len) {
        let key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].score < key.score) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

// ============================================================================
// BM25 Lexical Search Index (for Hybrid Dense + Sparse Retrieval)
// ============================================================================

pub struct Bm25Document {
    id: string,
    text: string,
    tokens: []const string = [],
    metadata: JSONValue = JSONValue.nil(),
}

pub struct Bm25Index {
    k1: f64 = 1.5,
    b: f64 = 0.75,
    docs: std.ArrayListUnmanaged(Bm25Document) = std.ArrayListUnmanaged(Bm25Document).empty,
    total_tokens: usize = 0,

    pub static fn init(k1: f64, b: f64): Bm25Index {
        return Bm25Index{
            k1: if (k1 > 0.0) k1 else 1.5,
            b: if (b >= 0.0 && b <= 1.0) b else 0.75,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (d of _.docs.items) {
            for (t of d.tokens) unsafe { allocator.free(t); }
            unsafe { allocator.free(d.tokens); }
        }
        _.docs.deinit(allocator);
    }

    pub fn addDocument(*_, allocator: std.mem.Allocator, id: string, text: string, metadata: JSONValue)! {
        let toks = try tokenizeForBm25(allocator, text);
        _.total_tokens += toks.len;
        try _.docs.append(allocator, Bm25Document{
            id: id,
            text: text,
            tokens: toks,
            metadata: metadata,
        });
    }

    pub fn docCount(): usize {
        return _.docs.items.len;
    }

    pub fn avgDocLen(): f64 {
        if (_.docs.items.len == 0) return 0.0;
        return @as(f64, @floatFromInt(_.total_tokens)) / @as(f64, @floatFromInt(_.docs.items.len));
    }

    pub fn search(
        allocator: std.mem.Allocator,
        query: string,
        top_k: usize
    ): ![]VectorSearchHit {
        let n_docs = _.docs.items.len;
        if (n_docs == 0) return try unsafe { allocator.alloc(VectorSearchHit, 0) };

        let q_toks = try tokenizeForBm25(allocator, query);
        defer {
            for (qt of q_toks) unsafe { allocator.free(qt); }
            unsafe { allocator.free(q_toks); }
        }
        if (q_toks.len == 0) return try unsafe { allocator.alloc(VectorSearchHit, 0) };

        let avgdl = _.avgDocLen();
        let n_f: f64 = @floatFromInt(n_docs);
        let hits = ManagedVec<VectorSearchHit>.init(allocator);

        let di: usize = 0;
        while (di < n_docs) {
            let doc = _.docs.items[di];
            let dl: f64 = @floatFromInt(doc.tokens.len);
            let score: f64 = 0.0;

            for (qt of q_toks) {
                let tf: usize = 0;
                for (dt of doc.tokens) {
                    if (strEq(dt, qt)) tf += 1;
                }
                if (tf == 0) continue;

                // Document frequency across corpus
                let df: usize = 0;
                for (other of _.docs.items) {
                    for (ot of other.tokens) {
                        if (strEq(ot, qt)) {
                            df += 1;
                            break;
                        }
                    }
                }
                let df_f: f64 = @floatFromInt(df);
                let idf = @log(((n_f - df_f + 0.5) / (df_f + 0.5)) + 1.0);
                let tf_f: f64 = @floatFromInt(tf);
                let denom = tf_f + _.k1 * (1.0 - _.b + _.b * (dl / (if (avgdl > 0.0) avgdl else 1.0)));
                score += idf * ((tf_f * (_.k1 + 1.0)) / denom);
            }

            if (score > 0.0) {
                try hits.push(VectorSearchHit{
                    id: doc.id,
                    text: doc.text,
                    score: score,
                    metadata: doc.metadata,
                    record_index: di,
                });
            }
            di += 1;
        }

        sortHitsDesc(hits.items);
        let limit = if (top_k > 0 && top_k < hits.items.len) top_k else hits.items.len;
        let out = try unsafe { allocator.alloc(VectorSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = hits.items[k];
            k += 1;
        }
        hits.deinit();
        return out;
    }
}

pub fn tokenizeForBm25(allocator: std.mem.Allocator, text: string): ![]string {
    let out = std.ArrayListUnmanaged(string).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let in_tok: bool = false;
    let i: usize = 0;
    while (i <= text.len) {
        let is_alnum = if (i < text.len) bm25IsAlnum(text[i]) else false;
        if (is_alnum && !in_tok) {
            start = i;
            in_tok = true;
        } else if (!is_alnum && in_tok) {
            let word = try toLowerAlloc(allocator, text[start..i]);
            if (word.len > 0) {
                try out.append(allocator, word);
            } else {
                unsafe { allocator.free(word); }
            }
            in_tok = false;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn bm25IsAlnum(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// ============================================================================
// Hybrid Dense + Sparse Retrieval via Reciprocal Rank Fusion
// ============================================================================

pub fn hybridFuseSearchHits(
    allocator: std.mem.Allocator,
    dense_hits: []const VectorSearchHit,
    sparse_hits: []const VectorSearchHit,
    dense_weight: f64,
    sparse_weight: f64,
    rrf_k: f64,
    top_k: usize
): ![]VectorSearchHit {
    let k = if (rrf_k > 0.0) rrf_k else 60.0;
    let combined = std.ArrayListUnmanaged(VectorSearchHit).empty;
    errdefer combined.deinit(allocator);

    let di: usize = 0;
    while (di < dense_hits.len) {
        let h = dense_hits[di];
        let contrib = dense_weight / (k + @as(f64, @floatFromInt(di + 1)));
        try addOrAccumulateHit(allocator, &combined, h, contrib);
        di += 1;
    }
    let si: usize = 0;
    while (si < sparse_hits.len) {
        let h = sparse_hits[si];
        let contrib = sparse_weight / (k + @as(f64, @floatFromInt(si + 1)));
        try addOrAccumulateHit(allocator, &combined, h, contrib);
        si += 1;
    }

    sortHitsDesc(combined.items);
    let limit = if (top_k > 0 && top_k < combined.items.len) top_k else combined.items.len;
    let out = try unsafe { allocator.alloc(VectorSearchHit, limit) };
    let idx: usize = 0;
    while (idx < limit) {
        out[idx] = combined.items[idx];
        idx += 1;
    }
    combined.deinit(allocator);
    return out;
}

fn addOrAccumulateHit(
    allocator: std.mem.Allocator,
    list: *std.ArrayListUnmanaged(VectorSearchHit),
    hit: VectorSearchHit,
    score_add: f64
)! {
    let i: usize = 0;
    while (i < list.items.len) {
        if (strEq(list.items[i].id, hit.id)) {
            list.items[i].score += score_add;
            return;
        }
        i += 1;
    }
    let copy = VectorSearchHit{
        id: hit.id,
        text: hit.text,
        score: score_add,
        metadata: hit.metadata,
        record_index: hit.record_index,
    };
    try list.append(allocator, copy);
}

// ============================================================================
// Recursive Semantic Text Splitter (Markdown / Paragraph / Sentence Aware)
// ============================================================================

pub struct TextSplitOptions {
    chunk_size: usize = 1000,
    chunk_overlap: usize = 200,
    keep_separator: bool = false,
}

pub struct TextChunk {
    index: usize = 0,
    text: string = "",
    start_offset: usize = 0,
    end_offset: usize = 0,
}

pub fn splitTextRecursive(
    allocator: std.mem.Allocator,
    text: string,
    opts: TextSplitOptions
): ![]TextChunk {
    let chunk_size = if (opts.chunk_size == 0) 1000 else opts.chunk_size;
    let overlap = if (opts.chunk_overlap >= chunk_size) chunk_size / 5 else opts.chunk_overlap;

    let out = std.ArrayListUnmanaged(TextChunk).empty;
    errdefer out.deinit(allocator);

    if (text.len == 0) return try out.toOwnedSlice(allocator);
    if (text.len <= chunk_size) {
        try out.append(allocator, TextChunk{
            index: 0,
            text: trimWhitespace(text),
            start_offset: 0,
            end_offset: text.len,
        });
        return try out.toOwnedSlice(allocator);
    }

    let pos: usize = 0;
    let idx: usize = 0;
    while (pos < text.len) {
        let max_end = pos + chunk_size;
        if (max_end >= text.len) {
            let slice = trimWhitespace(text[pos..]);
            if (slice.len > 0) {
                try out.append(allocator, TextChunk{
                    index: idx,
                    text: slice,
                    start_offset: pos,
                    end_offset: text.len,
                });
            }
            break;
        }
        // Find best split boundary (paragraph -> newline -> sentence -> space -> hard cut)
        let cut = findBestSplitPoint(text, pos, max_end);
        let slice = trimWhitespace(text[pos..cut]);
        if (slice.len > 0) {
            try out.append(allocator, TextChunk{
                index: idx,
                text: slice,
                start_offset: pos,
                end_offset: cut,
            });
            idx += 1;
        }
        if (cut <= pos) {
            pos = max_end;
        } else if (overlap > 0 && cut > pos + overlap) {
            pos = cut - overlap;
        } else {
            pos = cut;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn findBestSplitPoint(text: string, start: usize, max_end: usize): usize {
    let min_pos = start + (max_end - start) / 2;
    // 1. Prefer double newline (paragraph break)
    let i = max_end;
    while (i > min_pos + 1) {
        i -= 1;
        if (text[i] == '\n' && text[i - 1] == '\n') return i + 1;
    }
    // 2. Single newline
    i = max_end;
    while (i > min_pos) {
        i -= 1;
        if (text[i] == '\n') return i + 1;
    }
    // 3. Sentence punctuation followed by space
    i = max_end;
    while (i > min_pos + 1) {
        i -= 1;
        let c = text[i - 1];
        if ((c == '.' || c == '!' || c == '?') && text[i] == ' ') return i + 1;
    }
    // 4. Whitespace
    i = max_end;
    while (i > min_pos) {
        i -= 1;
        if (text[i] == ' ' || text[i] == '\t') return i + 1;
    }
    return max_end;
}

// ============================================================================
// LRU Embedding Cache (Content-Hash Keyed)
// ============================================================================

pub struct CachedEmbeddingEntry {
    hash: u64,
    model_id: string,
    vector: []const f64,
    last_access_ms: i64,
}

pub struct EmbeddingCache {
    max_entries: usize = 1024,
    entries: std.ArrayListUnmanaged(CachedEmbeddingEntry) = std.ArrayListUnmanaged(CachedEmbeddingEntry).empty,
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(max_entries: usize): EmbeddingCache {
        return EmbeddingCache{ max_entries: if (max_entries == 0) 1024 else max_entries };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn get(*_, model_id: string, text: string): ([]const f64)? {
        let h = fnv1aHash64(text) ^ fnv1aHash64(model_id);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].hash == h && strEq(_.entries.items[i].model_id, model_id)) {
                _.entries.items[i].last_access_ms = currentTimeMs();
                _.hits += 1;
                return _.entries.items[i].vector;
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, model_id: string, text: string, vector: []const f64)! {
        let h = fnv1aHash64(text) ^ fnv1aHash64(model_id);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].hash == h && strEq(_.entries.items[i].model_id, model_id)) {
                _.entries.items[i].vector = vector;
                _.entries.items[i].last_access_ms = currentTimeMs();
                return;
            }
            i += 1;
        }
        if (_.entries.items.len >= _.max_entries) {
            // Evict oldest entry
            let oldest_idx: usize = 0;
            let oldest_ts = _.entries.items[0].last_access_ms;
            let j: usize = 1;
            while (j < _.entries.items.len) {
                if (_.entries.items[j].last_access_ms < oldest_ts) {
                    oldest_ts = _.entries.items[j].last_access_ms;
                    oldest_idx = j;
                }
                j += 1;
            }
            * = _.entries.orderedRemove(oldest_idx);
        }
        try _.entries.append(allocator, CachedEmbeddingEntry{
            hash: h,
            model_id: model_id,
            vector: vector,
            last_access_ms: currentTimeMs(),
        });
    }

    pub fn hitRate(): f64 {
        let total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

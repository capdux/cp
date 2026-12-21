// Embeddings & Vector Similarity Math
// (1:1 port of ai@7.1.1 src/embed/*).

import { AIError, tooManyEmbeddingValuesError } from "./errors.cp";
import {
    EmbeddingModelV2,
    EmbeddingModelV2CallOptions,
    EmbeddingModelUsage,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct EmbedOptions {
    model: EmbeddingModelV2,
    value: string,
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct EmbedResult {
    value: string = "",
    embedding: []const f64 = [],
    usage: EmbeddingModelUsage = EmbeddingModelUsage{},
    warnings: []const CallWarning = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    response: ResponseMetadata = ResponseMetadata{},
    err_info: AIError? = null,
}

pub struct EmbedManyOptions {
    model: EmbeddingModelV2,
    values: []const string = [],
    max_retries: usize = 2,
    max_parallel_calls: usize = 4,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct EmbedManyResult {
    values: []const string = [],
    embeddings: []const []const f64 = [],
    usage: EmbeddingModelUsage = EmbeddingModelUsage{},
    warnings: []const CallWarning = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    responses: []const ResponseMetadata = [],
    err_info: AIError? = null,
}

pub fn embed(allocator: std.mem.Allocator, opts: EmbedOptions): !EmbedResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    let vals = try unsafe { allocator.alloc(string, 1) };
    vals[0] = opts.value;

    let res = try opts.model.embedBatch(allocator, EmbeddingModelV2CallOptions{
        values: vals,
        headers: opts.headers,
        provider_options: opts.provider_options,
    });
    if (ei := res.err_info) {
        return EmbedResult{ value: opts.value, err_info: ei };
    }
    let vec: []const f64 = if (res.embeddings.len > 0) res.embeddings[0] else [];
    return EmbedResult{
        value: opts.value,
        embedding: vec,
        usage: res.usage,
        warnings: res.warnings,
        provider_metadata: res.provider_metadata,
        response: res.response,
    };
}

pub fn embedMany(allocator: std.mem.Allocator, opts: EmbedManyOptions): !EmbedManyResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    if (opts.values.len == 0) {
        return EmbedManyResult{ values: opts.values };
    }

    let chunk_size: usize = opts.values.len;
    if (max_per := opts.model.max_embeddings_per_call) {
        if (max_per > 0 && max_per < chunk_size) {
            chunk_size = max_per;
        }
    }

    let all_embeddings = std.ArrayListUnmanaged([]const f64).empty;
    errdefer all_embeddings.deinit(allocator);
    let all_warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer all_warnings.deinit(allocator);
    let all_responses = std.ArrayListUnmanaged(ResponseMetadata).empty;
    errdefer all_responses.deinit(allocator);

    let total_tokens: u64 = 0;
    let last_meta = ProviderMetadata.empty();

    let offset: usize = 0;
    while (offset < opts.values.len) {
        if (sig := opts.abort_signal) {
            try sig.checkAborted();
        }
        let end = offset + chunk_size;
        if (end > opts.values.len) end = opts.values.len;
        let slice = opts.values[offset..end];

        let batch_res = try opts.model.embedBatch(allocator, EmbeddingModelV2CallOptions{
            values: slice,
            headers: opts.headers,
            provider_options: opts.provider_options,
        });
        if (ei := batch_res.err_info) {
            return EmbedManyResult{
                values: opts.values,
                embeddings: try all_embeddings.toOwnedSlice(allocator),
                usage: EmbeddingModelUsage{ tokens: total_tokens },
                responses: try all_responses.toOwnedSlice(allocator),
                err_info: ei,
            };
        }
        for (emb of batch_res.embeddings) {
            try all_embeddings.append(allocator, emb);
        }
        for (w of batch_res.warnings) {
            try all_warnings.append(allocator, w);
        }
        try all_responses.append(allocator, batch_res.response);
        total_tokens += batch_res.usage.tokens;
        last_meta = batch_res.provider_metadata;
        offset = end;
    }

    return EmbedManyResult{
        values: opts.values,
        embeddings: try all_embeddings.toOwnedSlice(allocator),
        usage: EmbeddingModelUsage{ tokens: total_tokens },
        warnings: try all_warnings.toOwnedSlice(allocator),
        provider_metadata: last_meta,
        responses: try all_responses.toOwnedSlice(allocator),
    };
}

// ============================================================================
// Vector Math Utilities (cosineSimilarity, dotProduct, norms, distances, topK)
// ============================================================================

pub fn dotProduct(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.VectorDimensionMismatch;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        sum += a[i] * b[i];
        i += 1;
    }
    return sum;
}

pub fn l2Norm(v: []const f64): f64 {
    let sum: f64 = 0.0;
    for (x of v) {
        sum += x * x;
    }
    return @sqrt(sum);
}

pub fn l1Norm(v: []const f64): f64 {
    let sum: f64 = 0.0;
    for (x of v) {
        sum += @abs(x);
    }
    return sum;
}

pub fn cosineSimilarity(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.VectorDimensionMismatch;
    if (a.len == 0) return 0.0;
    let dot: f64 = 0.0;
    let mag_a: f64 = 0.0;
    let mag_b: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        dot += a[i] * b[i];
        mag_a += a[i] * a[i];
        mag_b += b[i] * b[i];
        i += 1;
    }
    let denom = @sqrt(mag_a) * @sqrt(mag_b);
    if (denom == 0.0) return 0.0;
    return dot / denom;
}

pub fn euclideanDistance(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.VectorDimensionMismatch;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        let diff = a[i] - b[i];
        sum += diff * diff;
        i += 1;
    }
    return @sqrt(sum);
}

pub fn manhattanDistance(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.VectorDimensionMismatch;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        sum += @abs(a[i] - b[i]);
        i += 1;
    }
    return sum;
}

pub fn normalizeVector(allocator: std.mem.Allocator, v: []const f64): ![]f64 {
    let out = try unsafe { allocator.alloc(f64, v.len) };
    let norm = l2Norm(v);
    let i: usize = 0;
    while (i < v.len) {
        out[i] = if (norm == 0.0) 0.0 else v[i] / norm;
        i += 1;
    }
    return out;
}

pub fn meanPooling(allocator: std.mem.Allocator, vectors: []const []const f64): ![]f64 {
    if (vectors.len == 0) return try unsafe { allocator.alloc(f64, 0) };
    let dim = vectors[0].len;
    let out = try unsafe { allocator.alloc(f64, dim) };
    @memset(out, 0.0);
    for (v of vectors) {
        if (v.len != dim) return error.VectorDimensionMismatch;
        let i: usize = 0;
        while (i < dim) {
            out[i] += v[i];
            i += 1;
        }
    }
    let count: f64 = @floatFromInt(vectors.len);
    let i: usize = 0;
    while (i < dim) {
        out[i] /= count;
        i += 1;
    }
    return out;
}

pub struct SimilarItem {
    index: usize,
    score: f64,
}

pub fn topKSimilar(
    allocator: std.mem.Allocator,
    query: []const f64,
    candidates: []const []const f64,
    top_k: usize
): ![]SimilarItem {
    let items = try unsafe { allocator.alloc(SimilarItem, candidates.len) };
    let i: usize = 0;
    while (i < candidates.len) {
        items[i] = SimilarItem{
            index: i,
            score: try cosineSimilarity(query, candidates[i]),
        };
        i += 1;
    }
    // Sort descending by score
    let a: usize = 1;
    while (a < items.len) {
        let key = items[a];
        let b: usize = a;
        while (b > 0 && items[b - 1].score < key.score) {
            items[b] = items[b - 1];
            b -= 1;
        }
        items[b] = key;
        a += 1;
    }
    let k = if (top_k > 0 && top_k < items.len) top_k else items.len;
    let out = try unsafe { allocator.alloc(SimilarItem, k) };
    let j: usize = 0;
    while (j < k) {
        out[j] = items[j];
        j += 1;
    }
    unsafe { allocator.free(items); }
    return out;
}

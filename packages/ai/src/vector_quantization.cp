// Vector Quantization & Dimensionality Compression Engine for ai@7.1.1
// Implements Scalar Quantization (SQ8 / i8), Binary Quantization (1-bit packed u64),
// Product Quantization (PQ with Asymmetric Distance Computation), Matryoshka
// Representation Learning (MRL) truncation, and K-Means++ vector clustering.

import { strEq } from "cap:ascii";
import { dotProduct, l2Norm, cosineSimilarity, euclideanDistance, normalizeVector } from "./embed.cp";
const std = @import("std");

// ============================================================================
// Deterministic PRNG & Low-Level Numeric Helpers
// ============================================================================

pub struct XorShift64 {
    state: u64 = 0x9E3779B97F4A7C15,

    pub static fn init(seed: u64): XorShift64 {
        let s = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
        return XorShift64{ state: s };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    pub fn nextFloat01(*_): f64 {
        let v = _.nextU64() >> 11;
        let f: f64 = @floatFromInt(v);
        return f * (1.0 / 9007199254740992.0);
    }

    pub fn nextIndex(*_, bound: usize): usize {
        if (bound <= 1) return 0;
        let b: u64 = @intCast(bound);
        let r = _.nextU64() % b;
        let idx: usize = @intCast(r);
        return idx;
    }
}

pub fn vqClampF64(val: f64, lo: f64, hi: f64): f64 {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

pub fn roundToI8(val: f64): i8 {
    let clamped = vqClampF64(val, -127.0, 127.0);
    let rounded = if (clamped >= 0.0) @floor(clamped + 0.5) else @ceil(clamped - 0.5);
    let as_i32: i32 = @intFromFloat(rounded);
    let clamped_i32 = if (as_i32 < -127) -127 else if (as_i32 > 127) 127 else as_i32;
    let res: i8 = @intCast(clamped_i32);
    return res;
}

pub fn squaredL2Distance(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.DimensionMismatch;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        let d = a[i] - b[i];
        sum += d * d;
        i += 1;
    }
    return sum;
}

pub fn vectorMeanSquareError(a: []const f64, b: []const f64): !f64 {
    if (a.len != b.len) return error.DimensionMismatch;
    if (a.len == 0) return 0.0;
    let sq = try squaredL2Distance(a, b);
    let n: f64 = @floatFromInt(a.len);
    return sq / n;
}

pub fn signalToQuantizationNoiseRatioDb(original: []const f64, reconstructed: []const f64): !f64 {
    if (original.len != reconstructed.len) return error.DimensionMismatch;
    if (original.len == 0) return 0.0;
    let sig_power: f64 = 0.0;
    let noise_power: f64 = 0.0;
    let i: usize = 0;
    while (i < original.len) {
        sig_power += original[i] * original[i];
        let diff = original[i] - reconstructed[i];
        noise_power += diff * diff;
        i += 1;
    }
    if (noise_power <= 1e-18) return 120.0;
    if (sig_power <= 1e-18) return 0.0;
    return 10.0 * @log10(sig_power / noise_power);
}

// ============================================================================
// Scalar Quantization (SQ8: f64 -> i8 per-dimension & symmetric modes)
// ============================================================================

pub enum ScalarQuantMode {
    SymmetricGlobal,
    AsymmetricPerDimension,
    PercentileClipped,
}

pub struct QuantizedVectorI8 {
    values: []i8,
    norm_sq: f64 = 0.0,
    scale_hint: f64 = 1.0,
    dim: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.values.len > 0) unsafe { allocator.free(_.values); }
    }

    pub fn byteSize(): usize {
        return _.values.len;
    }

    pub fn clone(allocator: std.mem.Allocator): !QuantizedVectorI8 {
        return QuantizedVectorI8{
            values: try unsafe { allocator.dupe(i8, _.values) },
            norm_sq: _.norm_sq,
            scale_hint: _.scale_hint,
            dim: _.dim,
        };
    }
}

pub struct ScalarQuantizer {
    allocator: std.mem.Allocator,
    dim: usize = 0,
    mode: ScalarQuantMode = .AsymmetricPerDimension,
    min_vals: []f64 = [],
    max_vals: []f64 = [],
    scales: []f64 = [],
    offsets: []f64 = [],
    global_scale: f64 = 1.0,
    fitted: bool = false,
    clip_margin: f64 = 0.0,

    pub static fn init(allocator: std.mem.Allocator, mode: ScalarQuantMode): ScalarQuantizer {
        return ScalarQuantizer{
            allocator: allocator,
            mode: mode,
        };
    }

    pub fn deinit(*_) {
        if (_.min_vals.len > 0) unsafe { _.allocator.free(_.min_vals); }
        if (_.max_vals.len > 0) unsafe { _.allocator.free(_.max_vals); }
        if (_.scales.len > 0) unsafe { _.allocator.free(_.scales); }
        if (_.offsets.len > 0) unsafe { _.allocator.free(_.offsets); }
        _.fitted = false;
    }

    pub fn fit(*_, vectors: []const []const f64): !void {
        if (vectors.len == 0) return error.EmptyDataset;
        let dim = vectors[0].len;
        if (dim == 0) return error.ZeroDimension;

        for (v of vectors) {
            if (v.len != dim) return error.DimensionMismatch;
        }

        if (_.min_vals.len > 0) unsafe { _.allocator.free(_.min_vals); }
        if (_.max_vals.len > 0) unsafe { _.allocator.free(_.max_vals); }
        if (_.scales.len > 0) unsafe { _.allocator.free(_.scales); }
        if (_.offsets.len > 0) unsafe { _.allocator.free(_.offsets); }

        let mins = try unsafe { _.allocator.alloc(f64, dim) };
        errdefer { unsafe { _.allocator.free(mins); } }
        let maxs = try unsafe { _.allocator.alloc(f64, dim) };
        errdefer { unsafe { _.allocator.free(maxs); } }
        let scales = try unsafe { _.allocator.alloc(f64, dim) };
        errdefer { unsafe { _.allocator.free(scales); } }
        let offsets = try unsafe { _.allocator.alloc(f64, dim) };
        errdefer { unsafe { _.allocator.free(offsets); } }

        let d: usize = 0;
        while (d < dim) {
            mins[d] = vectors[0][d];
            maxs[d] = vectors[0][d];
            d += 1;
        }

        let global_abs_max: f64 = 0.0;
        for (v of vectors) {
            let j: usize = 0;
            while (j < dim) {
                let x = v[j];
                if (x < mins[j]) mins[j] = x;
                if (x > maxs[j]) maxs[j] = x;
                let ax = @abs(x);
                if (ax > global_abs_max) global_abs_max = ax;
                j += 1;
            }
        }

        _.global_scale = if (global_abs_max > 1e-12) global_abs_max / 127.0 else 1.0;

        let j: usize = 0;
        while (j < dim) {
            if (_.mode == .SymmetricGlobal) {
                scales[j] = _.global_scale;
                offsets[j] = 0.0;
            } else {
                let lo = mins[j];
                let hi = maxs[j];
                if (_.mode == .PercentileClipped && _.clip_margin > 0.0 && _.clip_margin < 0.45) {
                    let span = hi - lo;
                    lo += span * _.clip_margin;
                    hi -= span * _.clip_margin;
                }
                let span = hi - lo;
                if (span <= 1e-12) {
                    scales[j] = 1.0;
                    offsets[j] = lo;
                } else {
                    scales[j] = span / 254.0;
                    offsets[j] = (lo + hi) * 0.5;
                }
            }
            j += 1;
        }

        _.dim = dim;
        _.min_vals = mins;
        _.max_vals = maxs;
        _.scales = scales;
        _.offsets = offsets;
        _.fitted = true;
    }

    pub fn quantize(allocator: std.mem.Allocator, vec: []const f64): !QuantizedVectorI8 {
        if (!_.fitted) return error.QuantizerNotFitted;
        if (vec.len != _.dim) return error.DimensionMismatch;

        let out = try unsafe { allocator.alloc(i8, _.dim) };
        errdefer { unsafe { allocator.free(out); } }

        let norm_sq: f64 = 0.0;
        let i: usize = 0;
        while (i < _.dim) {
            let scaled = (vec[i] - _.offsets[i]) / _.scales[i];
            let q = roundToI8(scaled);
            out[i] = q;
            let qf: f64 = @floatFromInt(q);
            norm_sq += qf * qf;
            i += 1;
        }

        return QuantizedVectorI8{
            values: out,
            norm_sq: norm_sq,
            scale_hint: _.global_scale,
            dim: _.dim,
        };
    }

    pub fn dequantize(allocator: std.mem.Allocator, qvec: QuantizedVectorI8): ![]f64 {
        if (!_.fitted) return error.QuantizerNotFitted;
        if (qvec.values.len != _.dim) return error.DimensionMismatch;

        let out = try unsafe { allocator.alloc(f64, _.dim) };
        errdefer { unsafe { allocator.free(out); } }

        let i: usize = 0;
        while (i < _.dim) {
            let qf: f64 = @floatFromInt(qvec.values[i]);
            out[i] = qf * _.scales[i] + _.offsets[i];
            i += 1;
        }
        return out;
    }

    pub fn quantizeBatch(
        allocator: std.mem.Allocator,
        vectors: []const []const f64,
    ): ![]QuantizedVectorI8 {
        let out = try unsafe { allocator.alloc(QuantizedVectorI8, vectors.len) };
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit(allocator);
                k += 1;
            }
            unsafe { allocator.free(out); }
        }

        while (built < vectors.len) {
            out[built] = try _.quantize(allocator, vectors[built]);
            built += 1;
        }
        return out;
    }

    pub fn asymmetricDot(query: []const f64, qvec: QuantizedVectorI8): !f64 {
        if (!_.fitted) return error.QuantizerNotFitted;
        if (query.len != _.dim || qvec.values.len != _.dim) return error.DimensionMismatch;

        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.dim) {
            let qf: f64 = @floatFromInt(qvec.values[i]);
            let approx = qf * _.scales[i] + _.offsets[i];
            acc += query[i] * approx;
            i += 1;
        }
        return acc;
    }

    pub fn asymmetricSquaredL2(query: []const f64, qvec: QuantizedVectorI8): !f64 {
        if (!_.fitted) return error.QuantizerNotFitted;
        if (query.len != _.dim || qvec.values.len != _.dim) return error.DimensionMismatch;

        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.dim) {
            let qf: f64 = @floatFromInt(qvec.values[i]);
            let approx = qf * _.scales[i] + _.offsets[i];
            let diff = query[i] - approx;
            acc += diff * diff;
            i += 1;
        }
        return acc;
    }

    pub fn compressionRatio(): f64 {
        return 8.0;
    }
}

pub fn dotI8(a: []const i8, b: []const i8): !i64 {
    if (a.len != b.len) return error.DimensionMismatch;
    let sum: i64 = 0;
    let i: usize = 0;
    while (i < a.len) {
        let av: i64 = @intCast(a[i]);
        let bv: i64 = @intCast(b[i]);
        sum += av * bv;
        i += 1;
    }
    return sum;
}

pub fn cosineI8(a: []const i8, b: []const i8): !f64 {
    if (a.len != b.len) return error.DimensionMismatch;
    if (a.len == 0) return 0.0;

    let dot: i64 = 0;
    let norm_a: i64 = 0;
    let norm_b: i64 = 0;
    let i: usize = 0;
    while (i < a.len) {
        let av: i64 = @intCast(a[i]);
        let bv: i64 = @intCast(b[i]);
        dot += av * bv;
        norm_a += av * av;
        norm_b += bv * bv;
        i += 1;
    }
    if (norm_a == 0 || norm_b == 0) return 0.0;
    let dot_f: f64 = @floatFromInt(dot);
    let na_f: f64 = @floatFromInt(norm_a);
    let nb_f: f64 = @floatFromInt(norm_b);
    return dot_f / (@sqrt(na_f) * @sqrt(nb_f));
}

pub fn l2DistanceI8(a: []const i8, b: []const i8): !f64 {
    if (a.len != b.len) return error.DimensionMismatch;
    let sum: i64 = 0;
    let i: usize = 0;
    while (i < a.len) {
        let diff: i64 = @as(i64, @intCast(a[i])) - @as(i64, @intCast(b[i]));
        sum += diff * diff;
        i += 1;
    }
    let sf: f64 = @floatFromInt(sum);
    return @sqrt(sf);
}

pub fn compressionRatio(original_bits_per_dim: usize, quantized_bits_per_dim: usize): f64 {
    if (quantized_bits_per_dim == 0) return 0.0;
    let orig: f64 = @floatFromInt(original_bits_per_dim);
    let quant: f64 = @floatFromInt(quantized_bits_per_dim);
    return orig / quant;
}

// ============================================================================
// Binary Quantization (1-bit packed []u64 bitvectors, Hamming & Popcount)
// ============================================================================

pub fn popcount(word: u64): u32 {
    let x = word;
    x = x - ((x >> 1) & 0x5555555555555555);
    x = (x & 0x3333333333333333) + ((x >> 2) & 0x3333333333333333);
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0F;
    let prod = x *% 0x0101010101010101;
    let res: u32 = @intCast(prod >> 56);
    return res;
}

pub struct BinaryVector {
    words: []u64,
    dim: usize,
    popcount_total: u32 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.words.len > 0) unsafe { allocator.free(_.words); }
    }

    pub fn byteSize(): usize {
        return _.words.len * 8;
    }

    pub fn getBit(index: usize): bool {
        if (index >= _.dim) return false;
        let word_idx = index / 64;
        let bit_idx: u6 = @intCast(index % 64);
        return ((_.words[word_idx] >> bit_idx) & 1) != 0;
    }

    pub fn setBit(*_, index: usize, value: bool) {
        if (index >= _.dim) return;
        let word_idx = index / 64;
        let bit_idx: u6 = @intCast(index % 64);
        let mask: u64 = @as(u64, 1) << bit_idx;
        let was_set = (_.words[word_idx] & mask) != 0;
        if (value && !was_set) {
            _.words[word_idx] |= mask;
            _.popcount_total += 1;
        } else if (!value && was_set) {
            _.words[word_idx] &= ~mask;
            if (_.popcount_total > 0) _.popcount_total -= 1;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !BinaryVector {
        return BinaryVector{
            words: try unsafe { allocator.dupe(u64, _.words) },
            dim: _.dim,
            popcount_total: _.popcount_total,
        };
    }

    pub fn compressionRatioVsF64(): f64 {
        return compressionRatio(64, 1);
    }
}

pub fn quantizeBinary(allocator: std.mem.Allocator, vec: []const f64, threshold: f64): !BinaryVector {
    let dim = vec.len;
    let num_words = (dim + 63) / 64;
    let words = try unsafe { allocator.alloc(u64, num_words) };
    errdefer { unsafe { allocator.free(words); } }

    let w: usize = 0;
    while (w < num_words) {
        words[w] = 0;
        w += 1;
    }

    let total_ones: u32 = 0;
    let i: usize = 0;
    while (i < dim) {
        if (vec[i] > threshold) {
            let word_idx = i / 64;
            let bit_idx: u6 = @intCast(i % 64);
            words[word_idx] |= @as(u64, 1) << bit_idx;
            total_ones += 1;
        }
        i += 1;
    }

    return BinaryVector{
        words: words,
        dim: dim,
        popcount_total: total_ones,
    };
}

pub fn quantizeBinaryMeanCentered(allocator: std.mem.Allocator, vec: []const f64): !BinaryVector {
    if (vec.len == 0) return try quantizeBinary(allocator, vec, 0.0);
    let sum: f64 = 0.0;
    for (v of vec) sum += v;
    let n: f64 = @floatFromInt(vec.len);
    return try quantizeBinary(allocator, vec, sum / n);
}

pub fn quantizeBinaryPerDimThresholds(
    allocator: std.mem.Allocator,
    vec: []const f64,
    thresholds: []const f64,
): !BinaryVector {
    if (vec.len != thresholds.len) return error.DimensionMismatch;
    let dim = vec.len;
    let num_words = (dim + 63) / 64;
    let words = try unsafe { allocator.alloc(u64, num_words) };
    errdefer { unsafe { allocator.free(words); } }

    let w: usize = 0;
    while (w < num_words) {
        words[w] = 0;
        w += 1;
    }

    let total_ones: u32 = 0;
    let i: usize = 0;
    while (i < dim) {
        if (vec[i] > thresholds[i]) {
            let word_idx = i / 64;
            let bit_idx: u6 = @intCast(i % 64);
            words[word_idx] |= @as(u64, 1) << bit_idx;
            total_ones += 1;
        }
        i += 1;
    }

    return BinaryVector{
        words: words,
        dim: dim,
        popcount_total: total_ones,
    };
}

pub fn hammingDistance(a: BinaryVector, b: BinaryVector): !u32 {
    if (a.dim != b.dim || a.words.len != b.words.len) return error.DimensionMismatch;
    let dist: u32 = 0;
    let i: usize = 0;
    while (i < a.words.len) {
        dist += popcount(a.words[i] ^ b.words[i]);
        i += 1;
    }
    return dist;
}

pub fn hammingSimilarity(a: BinaryVector, b: BinaryVector): !f64 {
    if (a.dim != b.dim) return error.DimensionMismatch;
    if (a.dim == 0) return 1.0;
    let dist = try hammingDistance(a, b);
    let df: f64 = @floatFromInt(dist);
    let dim_f: f64 = @floatFromInt(a.dim);
    return 1.0 - (df / dim_f);
}

pub fn jaccardBinarySimilarity(a: BinaryVector, b: BinaryVector): !f64 {
    if (a.dim != b.dim || a.words.len != b.words.len) return error.DimensionMismatch;
    let inter: u32 = 0;
    let uni: u32 = 0;
    let i: usize = 0;
    while (i < a.words.len) {
        inter += popcount(a.words[i] & b.words[i]);
        uni += popcount(a.words[i] | b.words[i]);
        i += 1;
    }
    if (uni == 0) return 1.0;
    let inter_f: f64 = @floatFromInt(inter);
    let uni_f: f64 = @floatFromInt(uni);
    return inter_f / uni_f;
}

pub fn reconstructFromBinary(allocator: std.mem.Allocator, bv: BinaryVector, scale: f64): ![]f64 {
    let out = try unsafe { allocator.alloc(f64, bv.dim) };
    let i: usize = 0;
    while (i < bv.dim) {
        out[i] = if (bv.getBit(i)) scale else -scale;
        i += 1;
    }
    return out;
}

// ============================================================================
// Matryoshka Representation Learning (MRL) Dimension Truncation + L2 Norm
// ============================================================================

pub const STANDARD_MATRYOSHKA_DIMS: [9]usize = [64, 128, 256, 384, 512, 768, 1024, 1536, 3072];

pub fn truncateMatryoshka(
    allocator: std.mem.Allocator,
    vec: []const f64,
    target_dim: usize,
    renormalize: bool,
): ![]f64 {
    if (target_dim == 0 || target_dim > vec.len) return error.InvalidTargetDimension;
    let prefix = vec[0..target_dim];
    if (renormalize) {
        return try normalizeVector(allocator, prefix);
    }
    return try unsafe { allocator.dupe(f64, prefix) };
}

pub fn truncateMatryoshkaBatch(
    allocator: std.mem.Allocator,
    vectors: []const []const f64,
    target_dim: usize,
    renormalize: bool,
): ![][]f64 {
    let out = try unsafe { allocator.alloc([]f64, vectors.len) };
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) { unsafe { allocator.free(out[k]); } k += 1; }
        unsafe { allocator.free(out); }
    }
    while (built < vectors.len) {
        out[built] = try truncateMatryoshka(allocator, vectors[built], target_dim, renormalize);
        built += 1;
    }
    return out;
}

pub fn matryoshkaCompressionRatio(full_dim: usize, truncated_dim: usize): f64 {
    if (truncated_dim == 0) return 0.0;
    let f: f64 = @floatFromInt(full_dim);
    let t: f64 = @floatFromInt(truncated_dim);
    return f / t;
}

pub fn evaluateMatryoshkaRetention(
    allocator: std.mem.Allocator,
    query: []const f64,
    candidates: []const []const f64,
    target_dim: usize,
): !f64 {
    if (candidates.len == 0) return 1.0;
    let trunc_q = try truncateMatryoshka(allocator, query, target_dim, true);
    defer { unsafe { allocator.free(trunc_q); } }

    let total_err: f64 = 0.0;
    for (cand of candidates) {
        let full_sim = try cosineSimilarity(query, cand);
        let trunc_c = try truncateMatryoshka(allocator, cand, target_dim, true);
        defer { unsafe { allocator.free(trunc_c); } }
        let trunc_sim = try cosineSimilarity(trunc_q, trunc_c);
        total_err += @abs(full_sim - trunc_sim);
    }
    let n: f64 = @floatFromInt(candidates.len);
    return vqClampF64(1.0 - (total_err / n), 0.0, 1.0);
}

// ============================================================================
// K-Means++ Vector Clustering (Centroid Updates, Assignments & Inertia)
// ============================================================================

pub struct KMeansOptions {
    k: usize = 8,
    max_iterations: usize = 50,
    tolerance: f64 = 1e-6,
    seed: u64 = 42,
    use_kmeans_plus_plus: bool = true,
}

pub struct KMeansResult {
    allocator: std.mem.Allocator,
    k: usize,
    dim: usize,
    centroids: [][]f64,
    assignments: []usize,
    cluster_sizes: []usize,
    inertia: f64 = 0.0,
    iterations_run: usize = 0,
    converged: bool = false,

    pub fn deinit(*_) {
        for (c of _.centroids) unsafe { _.allocator.free(c); }
        unsafe { _.allocator.free(_.centroids); }
        unsafe { _.allocator.free(_.assignments); }
        unsafe { _.allocator.free(_.cluster_sizes); }
    }

    pub fn predictNearest(vec: []const f64): !usize {
        if (vec.len != _.dim) return error.DimensionMismatch;
        let best_idx: usize = 0;
        let best_dist: f64 = std.math.inf(f64);
        let c: usize = 0;
        while (c < _.centroids.len) {
            let d = try squaredL2Distance(vec, _.centroids[c]);
            if (d < best_dist) {
                best_dist = d;
                best_idx = c;
            }
            c += 1;
        }
        return best_idx;
    }

    pub fn averageDistortion(): f64 {
        if (_.assignments.len == 0) return 0.0;
        let n: f64 = @floatFromInt(_.assignments.len);
        return _.inertia / n;
    }
}

pub fn kMeansCluster(
    allocator: std.mem.Allocator,
    vectors: []const []const f64,
    opts: KMeansOptions,
): !KMeansResult {
    if (vectors.len == 0) return error.EmptyDataset;
    let dim = vectors[0].len;
    if (dim == 0) return error.ZeroDimension;
    for (v of vectors) {
        if (v.len != dim) return error.DimensionMismatch;
    }

    let k = if (opts.k == 0) 1 else if (opts.k > vectors.len) vectors.len else opts.k;
    let rng = XorShift64.init(opts.seed);

    let centroids = try unsafe { allocator.alloc([]f64, k) };
    let init_built: usize = 0;
    errdefer {
        let ci: usize = 0;
        while (ci < init_built) { unsafe { allocator.free(centroids[ci]); } ci += 1; }
        unsafe { allocator.free(centroids); }
    }

    if (opts.use_kmeans_plus_plus) {
        // K-Means++ seeding: first centroid uniform, subsequent proportional to D(x)^2
        let first_idx = rng.nextIndex(vectors.len);
        centroids[0] = try unsafe { allocator.dupe(f64, vectors[first_idx]) };
        init_built = 1;

        let min_dists = try unsafe { allocator.alloc(f64, vectors.len) };
        defer { unsafe { allocator.free(min_dists); } }
        let vi: usize = 0;
        while (vi < vectors.len) {
            min_dists[vi] = try squaredL2Distance(vectors[vi], centroids[0]);
            vi += 1;
        }

        while (init_built < k) {
            let total_dist: f64 = 0.0;
            for (d of min_dists) total_dist += d;

            let chosen_idx: usize = rng.nextIndex(vectors.len);
            if (total_dist > 1e-18) {
                let target = rng.nextFloat01() * total_dist;
                let cumulative: f64 = 0.0;
                let idx: usize = 0;
                while (idx < vectors.len) {
                    cumulative += min_dists[idx];
                    if (cumulative >= target) {
                        chosen_idx = idx;
                        break;
                    }
                    idx += 1;
                }
            }

            centroids[init_built] = try unsafe { allocator.dupe(f64, vectors[chosen_idx]) };
            let new_c = centroids[init_built];
            init_built += 1;

            let u: usize = 0;
            while (u < vectors.len) {
                let d_new = try squaredL2Distance(vectors[u], new_c);
                if (d_new < min_dists[u]) min_dists[u] = d_new;
                u += 1;
            }
        }
    } else {
        while (init_built < k) {
            let pick = (init_built * vectors.len) / k;
            centroids[init_built] = try unsafe { allocator.dupe(f64, vectors[pick]) };
            init_built += 1;
        }
    }

    let assignments = try unsafe { allocator.alloc(usize, vectors.len) };
    errdefer { unsafe { allocator.free(assignments); } }
    let cluster_sizes = try unsafe { allocator.alloc(usize, k) };
    errdefer { unsafe { allocator.free(cluster_sizes); } }

    let accum = try unsafe { allocator.alloc(f64, k * dim) };
    defer { unsafe { allocator.free(accum); } }

    let inertia: f64 = 0.0;
    let converged = false;
    let iter: usize = 0;
    let max_iters = if (opts.max_iterations == 0) 1 else opts.max_iterations;

    while (iter < max_iters) {
        iter += 1;
        let ci: usize = 0;
        while (ci < k) {
            cluster_sizes[ci] = 0;
            let d: usize = 0;
            while (d < dim) {
                accum[ci * dim + d] = 0.0;
                d += 1;
            }
            ci += 1;
        }

        // Assignment step
        inertia = 0.0;
        let vi: usize = 0;
        while (vi < vectors.len) {
            let best_c: usize = 0;
            let best_d: f64 = std.math.inf(f64);
            let c: usize = 0;
            while (c < k) {
                let dist = try squaredL2Distance(vectors[vi], centroids[c]);
                if (dist < best_d) {
                    best_d = dist;
                    best_c = c;
                }
                c += 1;
            }
            assignments[vi] = best_c;
            cluster_sizes[best_c] += 1;
            inertia += best_d;

            let d: usize = 0;
            while (d < dim) {
                accum[best_c * dim + d] += vectors[vi][d];
                d += 1;
            }
            vi += 1;
        }

        // Centroid update step & shift measurement
        let max_shift_sq: f64 = 0.0;
        let c: usize = 0;
        while (c < k) {
            if (cluster_sizes[c] == 0) {
                // Re-seed empty cluster from a data point
                let fallback_idx = rng.nextIndex(vectors.len);
                let d: usize = 0;
                while (d < dim) {
                    centroids[c][d] = vectors[fallback_idx][d];
                    d += 1;
                }
            } else {
                let inv_n = 1.0 / @as(f64, @floatFromInt(cluster_sizes[c]));
                let shift_sq: f64 = 0.0;
                let d: usize = 0;
                while (d < dim) {
                    let next_val = accum[c * dim + d] * inv_n;
                    let delta = next_val - centroids[c][d];
                    shift_sq += delta * delta;
                    centroids[c][d] = next_val;
                    d += 1;
                }
                if (shift_sq > max_shift_sq) max_shift_sq = shift_sq;
            }
            c += 1;
        }

        if (max_shift_sq <= opts.tolerance * opts.tolerance) {
            converged = true;
            break;
        }
    }

    return KMeansResult{
        allocator: allocator,
        k: k,
        dim: dim,
        centroids: centroids,
        assignments: assignments,
        cluster_sizes: cluster_sizes,
        inertia: inertia,
        iterations_run: iter,
        converged: converged,
    };
}

// ============================================================================
// Product Quantization (PQ): Subspace Splitting, Codebook Training & ADC
// ============================================================================

pub struct PqConfig {
    num_subspaces: usize = 8,
    centroids_per_subspace: usize = 64,
    kmeans_iterations: usize = 25,
    seed: u64 = 1337,
}

pub struct PqCode {
    codes: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.codes.len > 0) unsafe { allocator.free(_.codes); }
    }

    pub fn byteSize(): usize {
        return _.codes.len;
    }

    pub fn clone(allocator: std.mem.Allocator): !PqCode {
        return PqCode{ codes: try unsafe { allocator.dupe(u8, _.codes) } };
    }
}

pub struct PqDistanceTable {
    allocator: std.mem.Allocator,
    num_subspaces: usize,
    centroids_per_subspace: usize,
    table: []f64,

    pub fn deinit(*_) {
        if (_.table.len > 0) unsafe { _.allocator.free(_.table); }
    }

    pub fn lookup(subspace: usize, code: u8): f64 {
        let c_idx: usize = @intCast(code);
        return _.table[subspace * _.centroids_per_subspace + c_idx];
    }

    pub fn computeSquaredDistance(pq_code: PqCode): !f64 {
        if (pq_code.codes.len != _.num_subspaces) return error.DimensionMismatch;
        let sum: f64 = 0.0;
        let m: usize = 0;
        while (m < _.num_subspaces) {
            sum += _.lookup(m, pq_code.codes[m]);
            m += 1;
        }
        return sum;
    }

    pub fn computeDistance(pq_code: PqCode): !f64 {
        let sq = try _.computeSquaredDistance(pq_code);
        return @sqrt(if (sq < 0.0) 0.0 else sq);
    }
}

pub struct PqCodebook {
    allocator: std.mem.Allocator,
    dim: usize = 0,
    num_subspaces: usize = 0,
    subspace_dim: usize = 0,
    centroids_per_subspace: usize = 0,
    // Flat layout: [m * K * dsub + c * dsub + j]
    centroids: []f64 = [],
    trained: bool = false,

    pub static fn init(allocator: std.mem.Allocator): PqCodebook {
        return PqCodebook{ allocator: allocator };
    }

    pub fn deinit(*_) {
        if (_.centroids.len > 0) unsafe { _.allocator.free(_.centroids); }
        _.trained = false;
    }

    pub fn train(*_, vectors: []const []const f64, config: PqConfig): !void {
        if (vectors.len == 0) return error.EmptyDataset;
        let dim = vectors[0].len;
        if (dim == 0) return error.ZeroDimension;
        for (v of vectors) {
            if (v.len != dim) return error.DimensionMismatch;
        }

        let m = if (config.num_subspaces == 0) 1 else config.num_subspaces;
        if (dim % m != 0) return error.DimensionNotDivisibleBySubspaces;
        let dsub = dim / m;
        let k_req = if (config.centroids_per_subspace == 0) 1 else if (config.centroids_per_subspace > 256) 256 else config.centroids_per_subspace;
        let k_eff = if (k_req > vectors.len) vectors.len else k_req;

        if (_.centroids.len > 0) unsafe { _.allocator.free(_.centroids); }
        let flat_centroids = try unsafe { _.allocator.alloc(f64, m * k_eff * dsub) };
        errdefer { unsafe { _.allocator.free(flat_centroids); } }

        let sub_views = try unsafe { _.allocator.alloc([]const f64, vectors.len) };
        defer { unsafe { _.allocator.free(sub_views); } }

        let sub: usize = 0;
        while (sub < m) {
            let start = sub * dsub;
            let end = start + dsub;
            let vi: usize = 0;
            while (vi < vectors.len) {
                sub_views[vi] = vectors[vi][start..end];
                vi += 1;
            }

            let km = try kMeansCluster(_.allocator, sub_views, KMeansOptions{
                k: k_eff,
                max_iterations: config.kmeans_iterations,
                seed: config.seed + @as(u64, @intCast(sub)) * 97,
                use_kmeans_plus_plus: true,
            });
            defer km.deinit();

            let c: usize = 0;
            while (c < k_eff) {
                let dst_off = (sub * k_eff + c) * dsub;
                let j: usize = 0;
                while (j < dsub) {
                    flat_centroids[dst_off + j] = km.centroids[c][j];
                    j += 1;
                }
                c += 1;
            }
            sub += 1;
        }

        _.dim = dim;
        _.num_subspaces = m;
        _.subspace_dim = dsub;
        _.centroids_per_subspace = k_eff;
        _.centroids = flat_centroids;
        _.trained = true;
    }

    pub fn centroidSlice(subspace: usize, centroid_idx: usize): []const f64 {
        let off = (subspace * _.centroids_per_subspace + centroid_idx) * _.subspace_dim;
        return _.centroids[off .. off + _.subspace_dim];
    }

    pub fn encode(allocator: std.mem.Allocator, vec: []const f64): !PqCode {
        if (!_.trained) return error.CodebookNotTrained;
        if (vec.len != _.dim) return error.DimensionMismatch;

        let codes = try unsafe { allocator.alloc(u8, _.num_subspaces) };
        errdefer { unsafe { allocator.free(codes); } }

        let m: usize = 0;
        while (m < _.num_subspaces) {
            let start = m * _.subspace_dim;
            let sub_vec = vec[start .. start + _.subspace_dim];
            let best_c: usize = 0;
            let best_d: f64 = std.math.inf(f64);
            let c: usize = 0;
            while (c < _.centroids_per_subspace) {
                let d = try squaredL2Distance(sub_vec, _.centroidSlice(m, c));
                if (d < best_d) {
                    best_d = d;
                    best_c = c;
                }
                c += 1;
            }
            let code_byte: u8 = @intCast(best_c);
            codes[m] = code_byte;
            m += 1;
        }
        return PqCode{ codes: codes };
    }

    pub fn decode(allocator: std.mem.Allocator, pq_code: PqCode): ![]f64 {
        if (!_.trained) return error.CodebookNotTrained;
        if (pq_code.codes.len != _.num_subspaces) return error.DimensionMismatch;

        let out = try unsafe { allocator.alloc(f64, _.dim) };
        errdefer { unsafe { allocator.free(out); } }

        let m: usize = 0;
        while (m < _.num_subspaces) {
            let c_idx: usize = @intCast(pq_code.codes[m]);
            if (c_idx >= _.centroids_per_subspace) return error.InvalidPqCode;
            let centroid = _.centroidSlice(m, c_idx);
            let start = m * _.subspace_dim;
            let j: usize = 0;
            while (j < _.subspace_dim) {
                out[start + j] = centroid[j];
                j += 1;
            }
            m += 1;
        }
        return out;
    }

    pub fn buildAsymmetricDistanceTable(
        allocator: std.mem.Allocator,
        query: []const f64,
    ): !PqDistanceTable {
        if (!_.trained) return error.CodebookNotTrained;
        if (query.len != _.dim) return error.DimensionMismatch;

        let table = try unsafe { allocator.alloc(f64, _.num_subspaces * _.centroids_per_subspace) };
        errdefer { unsafe { allocator.free(table); } }

        let m: usize = 0;
        while (m < _.num_subspaces) {
            let start = m * _.subspace_dim;
            let q_sub = query[start .. start + _.subspace_dim];
            let c: usize = 0;
            while (c < _.centroids_per_subspace) {
                let d_sq = try squaredL2Distance(q_sub, _.centroidSlice(m, c));
                table[m * _.centroids_per_subspace + c] = d_sq;
                c += 1;
            }
            m += 1;
        }

        return PqDistanceTable{
            allocator: allocator,
            num_subspaces: _.num_subspaces,
            centroids_per_subspace: _.centroids_per_subspace,
            table: table,
        };
    }

    pub fn asymmetricDistance(query: []const f64, pq_code: PqCode): !f64 {
        if (!_.trained) return error.CodebookNotTrained;
        if (query.len != _.dim || pq_code.codes.len != _.num_subspaces) return error.DimensionMismatch;

        let sum_sq: f64 = 0.0;
        let m: usize = 0;
        while (m < _.num_subspaces) {
            let c_idx: usize = @intCast(pq_code.codes[m]);
            if (c_idx >= _.centroids_per_subspace) return error.InvalidPqCode;
            let start = m * _.subspace_dim;
            let q_sub = query[start .. start + _.subspace_dim];
            sum_sq += try squaredL2Distance(q_sub, _.centroidSlice(m, c_idx));
            m += 1;
        }
        return @sqrt(sum_sq);
    }

    pub fn symmetricDistance(a: PqCode, b: PqCode): !f64 {
        if (!_.trained) return error.CodebookNotTrained;
        if (a.codes.len != _.num_subspaces || b.codes.len != _.num_subspaces) return error.DimensionMismatch;

        let sum_sq: f64 = 0.0;
        let m: usize = 0;
        while (m < _.num_subspaces) {
            let ca: usize = @intCast(a.codes[m]);
            let cb: usize = @intCast(b.codes[m]);
            if (ca >= _.centroids_per_subspace || cb >= _.centroids_per_subspace) return error.InvalidPqCode;
            sum_sq += try squaredL2Distance(_.centroidSlice(m, ca), _.centroidSlice(m, cb));
            m += 1;
        }
        return @sqrt(sum_sq);
    }

    pub fn compressionRatioVsF64(): f64 {
        if (_.num_subspaces == 0) return 0.0;
        let orig_bytes: f64 = @floatFromInt(_.dim * 8);
        let pq_bytes: f64 = @floatFromInt(_.num_subspaces);
        return orig_bytes / pq_bytes;
    }
}

// ============================================================================
// Quantized Search Indexes (SQ8, Binary + Float Rescoring, PQ-ADC)
// ============================================================================

pub struct QuantizedSearchHit {
    id: string,
    score: f64,
    distance: f64,
    index: usize,
}

fn sortHitsDescending(hits: []QuantizedSearchHit) {
    let i: usize = 1;
    while (i < hits.len) {
        let key = hits[i];
        let j = i;
        while (j > 0 && hits[j - 1].score < key.score) {
            hits[j] = hits[j - 1];
            j -= 1;
        }
        hits[j] = key;
        i += 1;
    }
}

pub struct ScalarQuantizedEntry {
    id: string,
    qvec: QuantizedVectorI8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        _.qvec.deinit(allocator);
    }
}

pub struct ScalarQuantizedIndex {
    allocator: std.mem.Allocator,
    quantizer: ScalarQuantizer,
    entries: std.ArrayListUnmanaged(ScalarQuantizedEntry) = std.ArrayListUnmanaged(ScalarQuantizedEntry).empty,

    pub static fn init(allocator: std.mem.Allocator, mode: ScalarQuantMode): ScalarQuantizedIndex {
        return ScalarQuantizedIndex{
            allocator: allocator,
            quantizer: ScalarQuantizer.init(allocator, mode),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
        _.quantizer.deinit();
    }

    pub fn build(*_, ids: []const string, vectors: []const []const f64): !void {
        if (ids.len != vectors.len) return error.LengthMismatch;
        try _.quantizer.fit(vectors);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();

        let k: usize = 0;
        while (k < vectors.len) {
            let qv = try _.quantizer.quantize(_.allocator, vectors[k]);
            errdefer qv.deinit(_.allocator);
            try _.entries.append(_.allocator, ScalarQuantizedEntry{
                id: try unsafe { _.allocator.dupe(u8, ids[k]) },
                qvec: qv,
            });
            k += 1;
        }
    }

    pub fn add(*_, id: string, vec: []const f64): !void {
        let qv = try _.quantizer.quantize(_.allocator, vec);
        errdefer qv.deinit(_.allocator);
        try _.entries.append(_.allocator, ScalarQuantizedEntry{
            id: try unsafe { _.allocator.dupe(u8, id) },
            qvec: qv,
        });
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn memoryBytes(): usize {
        let total: usize = 0;
        for (e of _.entries.items) total += e.qvec.byteSize();
        return total;
    }

    pub fn searchTopK(
        allocator: std.mem.Allocator,
        query: []const f64,
        top_k: usize,
    ): ![]QuantizedSearchHit {
        if (_.entries.items.len == 0 || top_k == 0) {
            return try unsafe { allocator.alloc(QuantizedSearchHit, 0) };
        }
        let q_quant = try _.quantizer.quantize(allocator, query);
        defer q_quant.deinit(allocator);

        let all = try unsafe { allocator.alloc(QuantizedSearchHit, _.entries.items.len) };
        defer { unsafe { allocator.free(all); } }

        let i: usize = 0;
        while (i < _.entries.items.len) {
            let sim = try cosineI8(q_quant.values, _.entries.items[i].qvec.values);
            let dist = try _.quantizer.asymmetricSquaredL2(query, _.entries.items[i].qvec);
            all[i] = QuantizedSearchHit{
                id: _.entries.items[i].id,
                score: sim,
                distance: @sqrt(if (dist < 0.0) 0.0 else dist),
                index: i,
            };
            i += 1;
        }

        sortHitsDescending(all);
        let limit = if (top_k < all.len) top_k else all.len;
        let out = try unsafe { allocator.alloc(QuantizedSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = all[k];
            k += 1;
        }
        return out;
    }
}

pub struct BinaryQuantizedEntry {
    id: string,
    bvec: BinaryVector,
    raw_vec: ([]f64)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        _.bvec.deinit(allocator);
        if (rv := _.raw_vec) unsafe { allocator.free(rv); }
    }
}

pub struct BinaryQuantizedIndex {
    allocator: std.mem.Allocator,
    threshold: f64 = 0.0,
    keep_raw_for_rescore: bool = false,
    entries: std.ArrayListUnmanaged(BinaryQuantizedEntry) = std.ArrayListUnmanaged(BinaryQuantizedEntry).empty,

    pub static fn init(allocator: std.mem.Allocator, threshold: f64, keep_raw: bool): BinaryQuantizedIndex {
        return BinaryQuantizedIndex{
            allocator: allocator,
            threshold: threshold,
            keep_raw_for_rescore: keep_raw,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn add(*_, id: string, vec: []const f64): !void {
        let bv = try quantizeBinary(_.allocator, vec, _.threshold);
        errdefer bv.deinit(_.allocator);
        let raw_opt: ([]f64)? = if (_.keep_raw_for_rescore) try unsafe { _.allocator.dupe(f64, vec) } else null;
        try _.entries.append(_.allocator, BinaryQuantizedEntry{
            id: try unsafe { _.allocator.dupe(u8, id) },
            bvec: bv,
            raw_vec: raw_opt,
        });
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn searchTopK(
        allocator: std.mem.Allocator,
        query: []const f64,
        top_k: usize,
        oversample_factor: usize,
    ): ![]QuantizedSearchHit {
        if (_.entries.items.len == 0 || top_k == 0) {
            return try unsafe { allocator.alloc(QuantizedSearchHit, 0) };
        }
        let q_bin = try quantizeBinary(allocator, query, _.threshold);
        defer q_bin.deinit(allocator);

        let all = try unsafe { allocator.alloc(QuantizedSearchHit, _.entries.items.len) };
        defer { unsafe { allocator.free(all); } }

        let i: usize = 0;
        while (i < _.entries.items.len) {
            let hdist = try hammingDistance(q_bin, _.entries.items[i].bvec);
            let hsim = try hammingSimilarity(q_bin, _.entries.items[i].bvec);
            all[i] = QuantizedSearchHit{
                id: _.entries.items[i].id,
                score: hsim,
                distance: @floatFromInt(hdist),
                index: i,
            };
            i += 1;
        }

        sortHitsDescending(all);

        // Two-stage float rescoring when raw vectors are retained
        let factor = if (oversample_factor == 0) 1 else oversample_factor;
        let shortlist_len = top_k * factor;
        if (shortlist_len > all.len) shortlist_len = all.len;

        if (_.keep_raw_for_rescore) {
            let s: usize = 0;
            while (s < shortlist_len) {
                let entry_idx = all[s].index;
                if (rv := _.entries.items[entry_idx].raw_vec) {
                    let exact_sim = try cosineSimilarity(query, rv);
                    let exact_dist = try euclideanDistance(query, rv);
                    all[s].score = exact_sim;
                    all[s].distance = exact_dist;
                }
                s += 1;
            }
            sortHitsDescending(all[0..shortlist_len]);
        }

        let limit = if (top_k < shortlist_len) top_k else shortlist_len;
        let out = try unsafe { allocator.alloc(QuantizedSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = all[k];
            k += 1;
        }
        return out;
    }
}

pub struct ProductQuantizedEntry {
    id: string,
    code: PqCode,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        _.code.deinit(allocator);
    }
}

pub struct ProductQuantizedIndex {
    allocator: std.mem.Allocator,
    codebook: PqCodebook,
    entries: std.ArrayListUnmanaged(ProductQuantizedEntry) = std.ArrayListUnmanaged(ProductQuantizedEntry).empty,

    pub static fn init(allocator: std.mem.Allocator): ProductQuantizedIndex {
        return ProductQuantizedIndex{
            allocator: allocator,
            codebook: PqCodebook.init(allocator),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
        _.codebook.deinit();
    }

    pub fn trainAndIndex(
        *_,
        ids: []const string,
        vectors: []const []const f64,
        config: PqConfig,
    ): !void {
        if (ids.len != vectors.len) return error.LengthMismatch;
        try _.codebook.train(vectors, config);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();

        let k: usize = 0;
        while (k < vectors.len) {
            let code = try _.codebook.encode(_.allocator, vectors[k]);
            errdefer code.deinit(_.allocator);
            try _.entries.append(_.allocator, ProductQuantizedEntry{
                id: try unsafe { _.allocator.dupe(u8, ids[k]) },
                code: code,
            });
            k += 1;
        }
    }

    pub fn searchTopK(
        allocator: std.mem.Allocator,
        query: []const f64,
        top_k: usize,
    ): ![]QuantizedSearchHit {
        if (_.entries.items.len == 0 || top_k == 0) {
            return try unsafe { allocator.alloc(QuantizedSearchHit, 0) };
        }
        let adc_table = try _.codebook.buildAsymmetricDistanceTable(allocator, query);
        defer adc_table.deinit();

        let all = try unsafe { allocator.alloc(QuantizedSearchHit, _.entries.items.len) };
        defer { unsafe { allocator.free(all); } }

        let i: usize = 0;
        while (i < _.entries.items.len) {
            let dist = try adc_table.computeDistance(_.entries.items[i].code);
            let score = 1.0 / (1.0 + dist);
            all[i] = QuantizedSearchHit{
                id: _.entries.items[i].id,
                score: score,
                distance: dist,
                index: i,
            };
            i += 1;
        }

        sortHitsDescending(all);
        let limit = if (top_k < all.len) top_k else all.len;
        let out = try unsafe { allocator.alloc(QuantizedSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = all[k];
            k += 1;
        }
        return out;
    }

    pub fn memoryBytes(): usize {
        let total: usize = 0;
        for (e of _.entries.items) total += e.code.byteSize();
        return total;
    }
}

// ============================================================================
// IVF-PQ Coarse Quantizer (Inverted File Index with K-Means Partitions)
// ============================================================================

pub struct IvfPartition {
    ids: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    codes: std.ArrayListUnmanaged(PqCode) = std.ArrayListUnmanaged(PqCode).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (id of _.ids.items) unsafe { allocator.free(id); }
        _.ids.deinit(allocator);
        let i: usize = 0;
        while (i < _.codes.items.len) {
            _.codes.items[i].deinit(allocator);
            i += 1;
        }
        _.codes.deinit(allocator);
    }
}

pub struct IvfPqIndex {
    allocator: std.mem.Allocator,
    coarse_centroids: [][]f64 = [],
    codebook: PqCodebook,
    partitions: []IvfPartition = [],
    dim: usize = 0,
    trained: bool = false,

    pub static fn init(allocator: std.mem.Allocator): IvfPqIndex {
        return IvfPqIndex{
            allocator: allocator,
            codebook: PqCodebook.init(allocator),
        };
    }

    pub fn deinit(*_) {
        for (c of _.coarse_centroids) unsafe { _.allocator.free(c); }
        if (_.coarse_centroids.len > 0) unsafe { _.allocator.free(_.coarse_centroids); }
        let i: usize = 0;
        while (i < _.partitions.len) {
            _.partitions[i].deinit(_.allocator);
            i += 1;
        }
        if (_.partitions.len > 0) unsafe { _.allocator.free(_.partitions); }
        _.codebook.deinit();
        _.trained = false;
    }

    pub fn trainAndBuild(
        *_,
        ids: []const string,
        vectors: []const []const f64,
        num_lists: usize,
        pq_config: PqConfig,
    ): !void {
        if (ids.len != vectors.len || vectors.len == 0) return error.InvalidInput;
        let dim = vectors[0].len;

        let km = try kMeansCluster(_.allocator, vectors, KMeansOptions{
            k: num_lists,
            max_iterations: 30,
            seed: pq_config.seed,
            use_kmeans_plus_plus: true,
        });
        defer km.deinit();

        // Compute residuals (x - coarse_centroid[assignment])
        let residuals = try unsafe { _.allocator.alloc([]f64, vectors.len) };
        let res_built: usize = 0;
        defer {
            let r: usize = 0;
            while (r < res_built) { unsafe { _.allocator.free(residuals[r]); } r += 1; }
            unsafe { _.allocator.free(residuals); }
        }
        let res_views = try unsafe { _.allocator.alloc([]const f64, vectors.len) };
        defer { unsafe { _.allocator.free(res_views); } }

        while (res_built < vectors.len) {
            let rv = try unsafe { _.allocator.alloc(f64, dim) };
            let c_idx = km.assignments[res_built];
            let d: usize = 0;
            while (d < dim) {
                rv[d] = vectors[res_built][d] - km.centroids[c_idx][d];
                d += 1;
            }
            residuals[res_built] = rv;
            res_views[res_built] = rv;
            res_built += 1;
        }

        try _.codebook.train(res_views, pq_config);

        // Save coarse centroids
        let saved_c = try unsafe { _.allocator.alloc([]f64, km.k) };
        let sc: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < sc) { unsafe { _.allocator.free(saved_c[j]); } j += 1; }
            unsafe { _.allocator.free(saved_c); }
        }
        while (sc < km.k) {
            saved_c[sc] = try unsafe { _.allocator.dupe(f64, km.centroids[sc]) };
            sc += 1;
        }

        let parts = try unsafe { _.allocator.alloc(IvfPartition, km.k) };
        let pi: usize = 0;
        while (pi < km.k) {
            parts[pi] = IvfPartition{};
            pi += 1;
        }

        let vi: usize = 0;
        while (vi < vectors.len) {
            let list_id = km.assignments[vi];
            let code = try _.codebook.encode(_.allocator, residuals[vi]);
            errdefer code.deinit(_.allocator);
            try parts[list_id].ids.append(_.allocator, try unsafe { _.allocator.dupe(u8, ids[vi]) });
            try parts[list_id].codes.append(_.allocator, code);
            vi += 1;
        }

        _.coarse_centroids = saved_c;
        _.partitions = parts;
        _.dim = dim;
        _.trained = true;
    }

    pub fn searchNProbe(
        allocator: std.mem.Allocator,
        query: []const f64,
        top_k: usize,
        nprobe: usize,
    ): ![]QuantizedSearchHit {
        if (!_.trained || _.partitions.len == 0 || top_k == 0) {
            return try unsafe { allocator.alloc(QuantizedSearchHit, 0) };
        }
        if (query.len != _.dim) return error.DimensionMismatch;

        // Rank coarse centroids by distance to query
        let list_scores = try unsafe { allocator.alloc(QuantizedSearchHit, _.coarse_centroids.len) };
        defer { unsafe { allocator.free(list_scores); } }

        let c: usize = 0;
        while (c < _.coarse_centroids.len) {
            let d = try squaredL2Distance(query, _.coarse_centroids[c]);
            list_scores[c] = QuantizedSearchHit{
                id: "",
                score: -d,
                distance: d,
                index: c,
            };
            c += 1;
        }
        sortHitsDescending(list_scores);

        let probes = if (nprobe == 0) 1 else if (nprobe < list_scores.len) nprobe else list_scores.len;
        let candidates: std.ArrayListUnmanaged(QuantizedSearchHit) = std.ArrayListUnmanaged(QuantizedSearchHit).empty;
        defer candidates.deinit(allocator);

        let q_res = try unsafe { allocator.alloc(f64, _.dim) };
        defer { unsafe { allocator.free(q_res); } }

        let p: usize = 0;
        while (p < probes) {
            let list_idx = list_scores[p].index;
            let part = _.partitions[list_idx];
            if (part.codes.items.len > 0) {
                let d: usize = 0;
                while (d < _.dim) {
                    q_res[d] = query[d] - _.coarse_centroids[list_idx][d];
                    d += 1;
                }
                let table = try _.codebook.buildAsymmetricDistanceTable(allocator, q_res);
                defer table.deinit();

                let j: usize = 0;
                while (j < part.codes.items.len) {
                    let dist = try table.computeDistance(part.codes.items[j]);
                    try candidates.append(allocator, QuantizedSearchHit{
                        id: part.ids.items[j],
                        score: 1.0 / (1.0 + dist),
                        distance: dist,
                        index: j,
                    });
                    j += 1;
                }
            }
            p += 1;
        }

        sortHitsDescending(candidates.items);
        let limit = if (top_k < candidates.items.len) top_k else candidates.items.len;
        let out = try unsafe { allocator.alloc(QuantizedSearchHit, limit) };
        let k: usize = 0;
        while (k < limit) {
            out[k] = candidates.items[k];
            k += 1;
        }
        return out;
    }
}

// ============================================================================
// Quantization Benchmark, Recall@K & Memory Footprint Reporting
// ============================================================================

pub struct QuantizationQualityReport {
    avg_mse: f64 = 0.0,
    avg_sqnr_db: f64 = 0.0,
    avg_cosine_fidelity: f64 = 0.0,
    compression_ratio: f64 = 1.0,
    original_bytes: usize = 0,
    quantized_bytes: usize = 0,
}

pub fn evaluateScalarQuantizerQuality(
    allocator: std.mem.Allocator,
    quantizer: ScalarQuantizer,
    vectors: []const []const f64,
): !QuantizationQualityReport {
    if (vectors.len == 0) return QuantizationQualityReport{};
    let sum_mse: f64 = 0.0;
    let sum_sqnr: f64 = 0.0;
    let sum_cos: f64 = 0.0;
    let orig_bytes: usize = 0;
    let quant_bytes: usize = 0;

    for (v of vectors) {
        let qv = try quantizer.quantize(allocator, v);
        defer qv.deinit(allocator);
        let recon = try quantizer.dequantize(allocator, qv);
        defer { unsafe { allocator.free(recon); } }

        sum_mse += try vectorMeanSquareError(v, recon);
        sum_sqnr += try signalToQuantizationNoiseRatioDb(v, recon);
        sum_cos += try cosineSimilarity(v, recon);
        orig_bytes += v.len * 8;
        quant_bytes += qv.byteSize();
    }

    let n: f64 = @floatFromInt(vectors.len);
    let ratio = if (quant_bytes == 0) 0.0 else @as(f64, @floatFromInt(orig_bytes)) / @as(f64, @floatFromInt(quant_bytes));
    return QuantizationQualityReport{
        avg_mse: sum_mse / n,
        avg_sqnr_db: sum_sqnr / n,
        avg_cosine_fidelity: sum_cos / n,
        compression_ratio: ratio,
        original_bytes: orig_bytes,
        quantized_bytes: quant_bytes,
    };
}

pub fn computeRecallAtK(exact_ids: []const string, approx_ids: []const string, k: usize): f64 {
    if (k == 0 || exact_ids.len == 0) return 1.0;
    let target_k = if (k < exact_ids.len) k else exact_ids.len;
    let approx_k = if (k < approx_ids.len) k else approx_ids.len;

    let matches: usize = 0;
    let i: usize = 0;
    while (i < target_k) {
        let j: usize = 0;
        while (j < approx_k) {
            if (strEq(exact_ids[i], approx_ids[j])) {
                matches += 1;
                break;
            }
            j += 1;
        }
        i += 1;
    }
    let mf: f64 = @floatFromInt(matches);
    let kf: f64 = @floatFromInt(target_k);
    return mf / kf;
}

pub fn formatQuantizationReport(allocator: std.mem.Allocator, report: QuantizationQualityReport): !string {
    return try std.fmt.allocPrint(
        allocator,
        "compression={d:.2}x orig_bytes={d} quant_bytes={d} mse={d:.6} sqnr_db={d:.2} cosine_fidelity={d:.4}",
        .{
            report.compression_ratio,
            report.original_bytes,
            report.quantized_bytes,
            report.avg_mse,
            report.avg_sqnr_db,
            report.avg_cosine_fidelity,
        },
    );
}

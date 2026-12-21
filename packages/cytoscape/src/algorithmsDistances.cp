// Cytoscape Clustering Distance Metrics & Similarity Functions
// Ported from cytoscape/src/collection/algorithms/clustering-distances.mjs
const std = @import("std");
import { absF64 } from "./util.cp";

pub enum DistanceMetric {
    Euclidean,
    SquaredEuclidean,
    Manhattan,
    Max, // Chebyshev
    Cosine,
    Jaccard,
    Hamming,
    Canberra,
}

pub fn euclideanDistance(a: []const f64, b: []const f64): f64 {
    return @sqrt(squaredEuclideanDistance(a, b));
}

pub fn squaredEuclideanDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        const d = a[i] - b[i];
        sum += d * d;
        i += 1;
    }
    return sum;
}

pub fn manhattanDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        sum += absF64(a[i] - b[i]);
        i += 1;
    }
    return sum;
}

pub fn chebyshevDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let maxD: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        const d = absF64(a[i] - b[i]);
        if (d > maxD) maxD = d;
        i += 1;
    }
    return maxD;
}

pub fn cosineDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let dot: f64 = 0.0;
    let na: f64 = 0.0;
    let nb: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        dot += a[i] * b[i];
        na += a[i] * a[i];
        nb += b[i] * b[i];
        i += 1;
    }
    const denom = @sqrt(na) * @sqrt(nb);
    if (denom <= 1e-12) return 1.0;
    const sim = dot / denom;
    return 1.0 - sim;
}

pub fn jaccardDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let inter: f64 = 0.0;
    let uni: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        const av: f64 = if (a[i] != 0.0) @as(f64, 1.0) else @as(f64, 0.0);
        const bv: f64 = if (b[i] != 0.0) @as(f64, 1.0) else @as(f64, 0.0);
        if (av > 0.0 && bv > 0.0) inter += 1.0;
        if (av > 0.0 || bv > 0.0) uni += 1.0;
        i += 1;
    }
    if (uni <= 0.0) return 0.0;
    return 1.0 - (inter / uni);
}

pub fn hammingDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let diff: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        if (absF64(a[i] - b[i]) > 1e-9) diff += 1.0;
        i += 1;
    }
    return diff;
}

pub fn canberraDistance(a: []const f64, b: []const f64): f64 {
    const len = @min(a.len, b.len);
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < len) {
        const denom = absF64(a[i]) + absF64(b[i]);
        if (denom > 1e-12) {
            sum += absF64(a[i] - b[i]) / denom;
        }
        i += 1;
    }
    return sum;
}

pub fn computeDistance(metric: DistanceMetric, a: []const f64, b: []const f64): f64 {
    switch (metric) {
        DistanceMetric.Euclidean => return euclideanDistance(a, b),
        DistanceMetric.SquaredEuclidean => return squaredEuclideanDistance(a, b),
        DistanceMetric.Manhattan => return manhattanDistance(a, b),
        DistanceMetric.Max => return chebyshevDistance(a, b),
        DistanceMetric.Cosine => return cosineDistance(a, b),
        DistanceMetric.Jaccard => return jaccardDistance(a, b),
        DistanceMetric.Hamming => return hammingDistance(a, b),
        DistanceMetric.Canberra => return canberraDistance(a, b),
    }
}

/// Compute symmetric N x N pairwise distance matrix for a list of feature vectors.
pub fn pairwiseDistanceMatrix(
    allocator: std.mem.Allocator,
    vectors: []const []const f64,
    metric: DistanceMetric,
): ![]f64 {
    const n = vectors.len;
    let mat = try unsafe { allocator.alloc(f64, n * n) };
    @memset(mat, 0.0);
    let i: usize = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            const d = computeDistance(metric, vectors[i], vectors[j]);
            mat[i * n + j] = d;
            mat[j * n + i] = d;
            j += 1;
        }
        i += 1;
    }
    return mat;
}

// Cytoscape Spectral & Algebraic Graph Theory:
// Adjacency & Laplacian Matrices, Eigenvector Centrality, Katz Centrality, Personalized PageRank,
// Fiedler Vector Spectral Bisection, and Spectral 2D Layout Embedding
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { absF64, clampF64 } from "./util.cp";

pub struct DenseGraphMatrix {
    pub nodeIds: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub data: []f64 = &.{},
    pub n: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
    }

    pub fn get(r: usize, c: usize): f64 {
        return _.data[r * _.n + c];
    }

    pub fn set(*_, r: usize, c: usize, val: f64) {
        _.data[r * _.n + c] = val;
    }

    /// Multiply matrix by vector `x` -> `out = M * x`.
    pub fn matVec(x: []const f64, out: []f64) {
        let r: usize = 0;
        while (r < _.n) {
            let sum: f64 = 0.0;
            let c: usize = 0;
            while (c < _.n) {
                sum += _.data[r * _.n + c] * x[c];
                c += 1;
            }
            out[r] = sum;
            r += 1;
        }
    }
}

/// Build weighted adjacency matrix for nodes & edges in `scope`.
pub fn buildAdjacencyMatrix(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !DenseGraphMatrix {
    const total = store.elements.items.len;
    let elemToDense = try unsafe { allocator.alloc(usize, total) };
    errdefer { unsafe { allocator.free(elemToDense); } }
    @memset(elemToDense, NO_ELEM);

    let nodes = std.ArrayListUnmanaged(usize).empty;
    errdefer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < total && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            elemToDense[idx] = nodes.items.len;
            try nodes.append(allocator, idx);
        }
    }

    const n = nodes.items.len;
    const nodeIds = try nodes.toOwnedSlice(allocator);
    errdefer { unsafe { allocator.free(nodeIds); } }

    let data = try unsafe { allocator.alloc(f64, n * n) };
    @memset(data, 0.0);

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;
        const w = defaultEdgeWeight(store, idx);
        data[u * n + v] += w;
        if (!directed && u != v) data[v * n + u] += w;
    }

    return DenseGraphMatrix{
        nodeIds: nodeIds,
        elemToDense: elemToDense,
        data: data,
        n: n,
    };
}

/// Build combinatorial graph Laplacian L = D - A (or symmetric normalized L_sym = I - D^{-1/2} A D^{-1/2}).
pub fn buildLaplacianMatrix(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    normalized: bool,
): !DenseGraphMatrix {
    let mat = try buildAdjacencyMatrix(allocator, store, scope, false);
    errdefer mat.deinit(allocator);

    const n = mat.n;
    let deg = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(deg); } }

    let i: usize = 0;
    while (i < n) {
        let sum: f64 = 0.0;
        let j: usize = 0;
        while (j < n) {
            sum += mat.data[i * n + j];
            j += 1;
        }
        deg[i] = sum;
        i += 1;
    }

    if (!normalized) {
        i = 0;
        while (i < n) {
            let j: usize = 0;
            while (j < n) {
                if (i == j) {
                    mat.data[i * n + j] = deg[i] - mat.data[i * n + j];
                } else {
                    mat.data[i * n + j] = -mat.data[i * n + j];
                }
                j += 1;
            }
            i += 1;
        }
    } else {
        i = 0;
        while (i < n) {
            const di = if (deg[i] > 1e-12) 1.0 / @sqrt(deg[i]) else 0.0;
            let j: usize = 0;
            while (j < n) {
                const dj = if (deg[j] > 1e-12) 1.0 / @sqrt(deg[j]) else 0.0;
                if (i == j) {
                    mat.data[i * n + j] = if (deg[i] > 1e-12) 1.0 else 0.0;
                } else {
                    mat.data[i * n + j] = -mat.data[i * n + j] * di * dj;
                }
                j += 1;
            }
            i += 1;
        }
    }
    return mat;
}

// ---------------------------------------------------------------------------
// Eigenvector Centrality & Katz Centrality
// ---------------------------------------------------------------------------

pub struct VectorCentralityResult {
    pub scores: []f64 = &.{},
    pub eigenvalue: f64 = 0.0,
    pub iterations: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.scores.len > 0) unsafe { allocator.free(_.scores); }
    }

    pub fn scoreOf(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len) return 0.0;
        return _.scores[nodeIdx];
    }
}

pub fn eigenvectorCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxIter: usize,
    tol: f64,
): !VectorCentralityResult {
    const total = store.elements.items.len;
    let scores = try unsafe { allocator.alloc(f64, total) };
    errdefer { unsafe { allocator.free(scores); } }
    @memset(scores, 0.0);

    let adj = try buildAdjacencyMatrix(allocator, store, scope, false);
    defer adj.deinit(allocator);
    const n = adj.n;
    if (n == 0) return VectorCentralityResult{ scores: scores };

    let x = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(x); } }
    let y = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(y); } }

    const invSqrtN = 1.0 / @sqrt(@as(f64, @floatFromInt(n)));
    @memset(x, invSqrtN);

    let eigVal: f64 = 0.0;
    let iter: usize = 0;
    while (iter < maxIter) {
        adj.matVec(x, y);
        let normSq: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            normSq += y[i] * y[i];
            i += 1;
        }
        const norm = @sqrt(normSq);
        if (norm <= 1e-12) break;
        eigVal = norm;

        let diff: f64 = 0.0;
        i = 0;
        while (i < n) {
            const nv = y[i] / norm;
            diff += absF64(nv - x[i]);
            x[i] = nv;
            i += 1;
        }
        iter += 1;
        if (diff < tol) break;
    }

    let i: usize = 0;
    while (i < n) {
        scores[adj.nodeIds[i]] = x[i];
        i += 1;
    }
    return VectorCentralityResult{ scores: scores, eigenvalue: eigVal, iterations: iter };
}

pub fn katzCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    alpha: f64,
    beta: f64,
    maxIter: usize,
    tol: f64,
): !VectorCentralityResult {
    const total = store.elements.items.len;
    let scores = try unsafe { allocator.alloc(f64, total) };
    errdefer { unsafe { allocator.free(scores); } }
    @memset(scores, 0.0);

    let adj = try buildAdjacencyMatrix(allocator, store, scope, false);
    defer adj.deinit(allocator);
    const n = adj.n;
    if (n == 0) return VectorCentralityResult{ scores: scores };

    let x = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(x); } }
    let y = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(y); } }
    @memset(x, beta);

    let iter: usize = 0;
    while (iter < maxIter) {
        adj.matVec(x, y);
        let diff: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            const nv = alpha * y[i] + beta;
            diff += absF64(nv - x[i]);
            x[i] = nv;
            i += 1;
        }
        iter += 1;
        if (diff < tol) break;
    }

    // L2 normalize
    let normSq: f64 = 0.0;
    for (v of x) normSq += v * v;
    const norm = @sqrt(normSq);
    let i: usize = 0;
    while (i < n) {
        scores[adj.nodeIds[i]] = if (norm > 1e-12) x[i] / norm else 0.0;
        i += 1;
    }
    return VectorCentralityResult{ scores: scores, iterations: iter };
}

// ---------------------------------------------------------------------------
// Spectral Bisection via Fiedler Vector (2nd smallest eigenvector of Laplacian)
// ---------------------------------------------------------------------------

pub struct SpectralBisectionResult {
    pub partitionA: Collection = Collection.empty(),
    pub partitionB: Collection = Collection.empty(),
    pub fiedlerValues: []f64 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.partitionA.deinit(allocator);
        _.partitionB.deinit(allocator);
        if (_.fiedlerValues.len > 0) unsafe { allocator.free(_.fiedlerValues); }
    }
}

/// Compute Fiedler vector by power iteration on shifted Laplacian `M = maxDeg*I - L` deflated against constant vector 1.
pub fn spectralBisection(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxIter: usize,
): !SpectralBisectionResult {
    let res = SpectralBisectionResult{};
    errdefer res.deinit(allocator);

    let lap = try buildLaplacianMatrix(allocator, store, scope, false);
    defer lap.deinit(allocator);
    const n = lap.n;
    if (n == 0) return res;

    // Find max diagonal (max degree) to build positive semi-definite shifted matrix M = shift*I - L
    let maxDiag: f64 = 1.0;
    let i: usize = 0;
    while (i < n) {
        if (lap.get(i, i) > maxDiag) maxDiag = lap.get(i, i);
        i += 1;
    }
    const shift = maxDiag * 2.0 + 1.0;

    let v = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(v); } }
    let nextV = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nextV); } }

    // Deterministic non-constant initial vector orthogonal to 1
    i = 0;
    while (i < n) {
        v[i] = @as(f64, @floatFromInt(i)) - 0.5 * @as(f64, @floatFromInt(n - 1));
        i += 1;
    }

    let iter: usize = 0;
    while (iter < maxIter) {
        // nextV = (shift*I - L) * v
        lap.matVec(v, nextV);
        i = 0;
        while (i < n) {
            nextV[i] = shift * v[i] - nextV[i];
            i += 1;
        }
        // Deflate constant component (orthogonalize against 1-vector)
        let mean: f64 = 0.0;
        for (val of nextV) mean += val;
        mean /= @as(f64, @floatFromInt(n));
        let normSq: f64 = 0.0;
        i = 0;
        while (i < n) {
            nextV[i] -= mean;
            normSq += nextV[i] * nextV[i];
            i += 1;
        }
        const norm = @sqrt(normSq);
        if (norm <= 1e-12) break;
        let diff: f64 = 0.0;
        i = 0;
        while (i < n) {
            const nv = nextV[i] / norm;
            diff += absF64(nv - v[i]);
            v[i] = nv;
            i += 1;
        }
        iter += 1;
        if (diff < 1e-7) break;
    }

    res.fiedlerValues = v;
    i = 0;
    while (i < n) {
        if (v[i] < 0.0) {
            * = try res.partitionA.addIndex(allocator, lap.nodeIds[i]);
        } else {
            * = try res.partitionB.addIndex(allocator, lap.nodeIds[i]);
        }
        i += 1;
    }
    return res;
}

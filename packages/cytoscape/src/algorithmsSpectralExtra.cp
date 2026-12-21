// Cytoscape Spectral Embedding, Graph Signal Processing, and Resistance Distance Utilities:
// Spectral 2D Layout (2nd & 3rd Laplacian eigenvectors via Gram-Schmidt deflation),
// Graph Total Variation (Dirichlet Energy), Low-Pass / High-Pass Graph Filters, and Effective Resistance
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { buildLaplacianMatrix, DenseGraphMatrix } from "./algorithmsSpectral.cp";
import { LayoutRunStats, LayoutBounds, applyPositions, updateCompoundParentCenters, fitPositionsToBounds } from "./layoutBase.cp";
import { absF64 } from "./util.cp";

fn dotVec(a: []const f64, b: []const f64): f64 {
    let s: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) {
        s += a[i] * b[i];
        i += 1;
    }
    return s;
}

fn normVec(a: []const f64): f64 {
    return @sqrt(dotVec(a, a));
}

/// Compute `k` smallest non-trivial eigenvectors of the graph Laplacian via shifted power iteration + Gram-Schmidt deflation.
pub struct SpectralEmbedding {
    pub nodeIds: []usize = &.{},
    pub xCoords: []f64 = &.{},
    pub yCoords: []f64 = &.{},
    pub lambda2: f64 = 0.0,
    pub lambda3: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.xCoords.len > 0) unsafe { allocator.free(_.xCoords); }
        if (_.yCoords.len > 0) unsafe { allocator.free(_.yCoords); }
    }
}

pub fn computeSpectralEmbedding2D(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxIter: usize,
): !SpectralEmbedding {
    let lap = try buildLaplacianMatrix(allocator, store, scope, false);
    defer lap.deinit(allocator);
    const n = lap.n;

    let nodeIds = try unsafe { allocator.dupe(usize, lap.nodeIds) };
    errdefer { unsafe { allocator.free(nodeIds); } }
    let v2 = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(v2); } }
    let v3 = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(v3); } }
    @memset(v2, 0.0);
    @memset(v3, 0.0);

    if (n <= 1) {
        return SpectralEmbedding{ nodeIds: nodeIds, xCoords: v2, yCoords: v3 };
    }

    let maxDiag: f64 = 1.0;
    let i: usize = 0;
    while (i < n) {
        if (lap.get(i, i) > maxDiag) maxDiag = lap.get(i, i);
        i += 1;
    }
    const shift = maxDiag * 2.0 + 1.0;

    let tmp = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(tmp); } }

    // 1. Compute Fiedler vector v2 (orthogonal to constant vector 1)
    i = 0;
    while (i < n) {
        v2[i] = @as(f64, @floatFromInt(i)) - 0.5 * @as(f64, @floatFromInt(n - 1));
        i += 1;
    }
    let iter: usize = 0;
    while (iter < maxIter) {
        lap.matVec(v2, tmp);
        i = 0;
        while (i < n) {
            tmp[i] = shift * v2[i] - tmp[i];
            i += 1;
        }
        // Deflate constant vector
        let mean: f64 = 0.0;
        for (val of tmp) mean += val;
        mean /= @as(f64, @floatFromInt(n));
        i = 0;
        while (i < n) {
            tmp[i] -= mean;
            i += 1;
        }
        const nrm = normVec(tmp);
        if (nrm <= 1e-12) break;
        let diff: f64 = 0.0;
        i = 0;
        while (i < n) {
            const nv = tmp[i] / nrm;
            diff += absF64(nv - v2[i]);
            v2[i] = nv;
            i += 1;
        }
        iter += 1;
        if (diff < 1e-7) break;
    }
    lap.matVec(v2, tmp);
    const lam2 = dotVec(v2, tmp);

    // 2. Compute 3rd eigenvector v3 (orthogonal to constant vector 1 AND v2)
    i = 0;
    while (i < n) {
        const fi = @as(f64, @floatFromInt(i));
        v3[i] = @sin(fi * 1.61803398875 + 0.5);
        i += 1;
    }
    iter = 0;
    while (iter < maxIter) {
        lap.matVec(v3, tmp);
        i = 0;
        while (i < n) {
            tmp[i] = shift * v3[i] - tmp[i];
            i += 1;
        }
        // Deflate constant vector
        let mean: f64 = 0.0;
        for (val of tmp) mean += val;
        mean /= @as(f64, @floatFromInt(n));
        i = 0;
        while (i < n) {
            tmp[i] -= mean;
            i += 1;
        }
        // Deflate v2 component
        const proj2 = dotVec(tmp, v2);
        i = 0;
        while (i < n) {
            tmp[i] -= proj2 * v2[i];
            i += 1;
        }
        const nrm = normVec(tmp);
        if (nrm <= 1e-12) break;
        let diff: f64 = 0.0;
        i = 0;
        while (i < n) {
            const nv = tmp[i] / nrm;
            diff += absF64(nv - v3[i]);
            v3[i] = nv;
            i += 1;
        }
        iter += 1;
        if (diff < 1e-7) break;
    }
    lap.matVec(v3, tmp);
    const lam3 = dotVec(v3, tmp);

    return SpectralEmbedding{
        nodeIds: nodeIds,
        xCoords: v2,
        yCoords: v3,
        lambda2: lam2,
        lambda3: lam3,
    };
}

/// Run a Spectral 2D Layout placing nodes at their (v2, v3) Laplacian eigenvector coordinates fitted to `bounds`.
pub fn runSpectralLayout(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    scope: *const Collection,
    bounds: LayoutBounds,
    padding: f64,
): !LayoutRunStats {
    let emb = try computeSpectralEmbedding2D(allocator, store, scope, 150);
    defer emb.deinit(allocator);

    const n = emb.nodeIds.len;
    if (n == 0) return LayoutRunStats{};

    let positions = try unsafe { allocator.alloc(Point, n) };
    defer { unsafe { allocator.free(positions); } }
    let i: usize = 0;
    while (i < n) {
        positions[i] = Point{ x: emb.xCoords[i], y: emb.yCoords[i] };
        i += 1;
    }
    fitPositionsToBounds(positions, bounds, padding);
    const stats = applyPositions(store, emb.nodeIds, positions);
    updateCompoundParentCenters(store, scope);
    return stats;
}

// ---------------------------------------------------------------------------
// Graph Signal Processing: Dirichlet Energy (Smoothness) & Low-Pass Filtering
// ---------------------------------------------------------------------------

/// Compute Graph Dirichlet Energy / Total Variation `E(x) = x^T L x = sum_{(u,v)} w_uv (x_u - x_v)^2`.
pub fn graphDirichletEnergy(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    signal: []const f64,
): !f64 {
    let lap = try buildLaplacianMatrix(allocator, store, scope, false);
    defer lap.deinit(allocator);
    const n = lap.n;
    if (n == 0) return 0.0;

    let x = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(x); } }
    let lx = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(lx); } }

    let i: usize = 0;
    while (i < n) {
        const eid = lap.nodeIds[i];
        x[i] = if (eid < signal.len) signal[eid] else 0.0;
        i += 1;
    }
    lap.matVec(x, lx);
    return dotVec(x, lx);
}

/// Apply `steps` iterations of Taubin/Laplacian low-pass smoothing to a node signal `signal`.
pub fn graphLowPassFilter(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    signal: []const f64,
    alpha: f64,
    steps: usize,
): ![]f64 {
    let lap = try buildLaplacianMatrix(allocator, store, scope, true);
    defer lap.deinit(allocator);

    const total = store.elements.items.len;
    let out = try unsafe { allocator.alloc(f64, total) };
    errdefer { unsafe { allocator.free(out); } }
    @memset(out, 0.0);

    const n = lap.n;
    if (n == 0) return out;

    let x = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(x); } }
    let lx = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(lx); } }

    let i: usize = 0;
    while (i < n) {
        const eid = lap.nodeIds[i];
        x[i] = if (eid < signal.len) signal[eid] else 0.0;
        i += 1;
    }

    let s: usize = 0;
    while (s < steps) {
        lap.matVec(x, lx);
        i = 0;
        while (i < n) {
            x[i] -= alpha * lx[i];
            i += 1;
        }
        s += 1;
    }

    i = 0;
    while (i < n) {
        out[lap.nodeIds[i]] = x[i];
        i += 1;
    }
    return out;
}

// Spectral layout initialization for cytoscape-fcose@2.2.0 (port of src/fcose/spectral.js).
// Implements Pivotal MDS via greedy/random landmark sampling, BFS shortest-path distances,
// Nystrom double-centering, and power iteration to produce fast initial 2D coordinates.

const std = @import("std");
import { SeededRandom } from "layout-base";
import { FcoseNodeInput, FcoseEdgeInput, FcoseOptions, buildAdjacency, freeAdjacency } from "./auxiliary.cp";

pub struct SpectralResult {
    pub xs: []f64 = &.{};
    pub ys: []f64 = &.{};
    pub iterations: usize = 0;
}

const INF_DIST: i32 = 100000000;

/// Compute unweighted BFS shortest-path distances from `pivot` to all nodes.
fn bfsDistances(
    allocator: std.mem.Allocator,
    adj: []const std.ArrayList(usize),
    pivot: usize,
    dist_out: []i32,
): usize! {
    const n = adj.len;
    @memset(dist_out, INF_DIST);
    let queue = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(queue); } }

    let front: usize = 0;
    let back: usize = 0;
    queue[back] = pivot;
    back += 1;
    dist_out[pivot] = 0;

    let max_dist: i32 = 0;
    let furthest: usize = pivot;

    while (front < back) {
        const u = queue[front];
        front += 1;
        const du = dist_out[u];
        if (du > max_dist) {
            max_dist = du;
            furthest = u;
        }
        for (v of adj[u].items) {
            if (dist_out[v] == INF_DIST) {
                dist_out[v] = du + 1;
                queue[back] = v;
                back += 1;
            }
        }
    }
    return furthest;
}

/// Select `k` landmark pivots via greedy max-min distance or uniform random sampling.
fn selectLandmarks(
    allocator: std.mem.Allocator,
    adj: []const std.ArrayList(usize),
    k: usize,
    greedy: bool,
    rng: *SeededRandom,
    dist_matrix: [][]f64,
): ([]usize)! {
    const n = adj.len;
    let pivots = try unsafe { allocator.alloc(usize, k) };
    let dist_buf = try unsafe { allocator.alloc(i32, n) };
    defer { unsafe { allocator.free(dist_buf); } }

    if (!greedy) {
        let used = try unsafe { allocator.alloc(bool, n) };
        defer { unsafe { allocator.free(used); } }
        @memset(used, false);
        let count: usize = 0;
        while (count < k) {
            const r = rng.nextDouble();
            const cand: usize = @min(n - 1, @as(usize, @intFromFloat(r * @as(f64, @floatFromInt(n)))));
            if (!used[cand]) {
                used[cand] = true;
                pivots[count] = cand;
                * = try bfsDistances(allocator, adj, cand, dist_buf);
                let i: usize = 0;
                while (i < n) : (i += 1) {
                    const d = if (dist_buf[i] >= INF_DIST) @as(f64, @floatFromInt(n)) else @as(f64, @floatFromInt(dist_buf[i]));
                    dist_matrix[count][i] = d * d;
                }
                count += 1;
            }
        }
        return pivots;
    }

    // Greedy max-min sampling (matching upstream greedySampleCR)
    let min_dist = try unsafe { allocator.alloc(i32, n) };
    defer { unsafe { allocator.free(min_dist); } }
    @memset(min_dist, INF_DIST);

    const first: usize = @min(n - 1, @as(usize, @intFromFloat(rng.nextDouble() * @as(f64, @floatFromInt(n)))));
    pivots[0] = first;
    let c: usize = 0;
    while (c < k) : (c += 1) {
        const p = pivots[c];
        * = try bfsDistances(allocator, adj, p, dist_buf);
        let i: usize = 0;
        let next_pivot: usize = 0;
        let best_min: i32 = -1;
        while (i < n) : (i += 1) {
            const raw = if (dist_buf[i] >= INF_DIST) @as(i32, @intCast(n)) else dist_buf[i];
            if (raw < min_dist[i]) min_dist[i] = raw;
            const df: f64 = @floatFromInt(raw);
            dist_matrix[c][i] = df * df;
            if (min_dist[i] > best_min) {
                best_min = min_dist[i];
                next_pivot = i;
            }
        }
        if (c + 1 < k) {
            pivots[c + 1] = next_pivot;
        }
    }
    return pivots;
}

/// Double-center the k x n squared distance matrix C -> B = -0.5 * J_k * C * J_n.
fn doubleCenter(k: usize, n: usize, mat: [][]f64, allocator: std.mem.Allocator): void! {
    let row_means = try unsafe { allocator.alloc(f64, k) };
    defer { unsafe { allocator.free(row_means); } }
    let col_means = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(col_means); } }
    @memset(row_means, 0.0);
    @memset(col_means, 0.0);

    let total: f64 = 0.0;
    let r: usize = 0;
    while (r < k) : (r += 1) {
        let c: usize = 0;
        while (c < n) : (c += 1) {
            const v = mat[r][c];
            row_means[r] += v;
            col_means[c] += v;
            total += v;
        }
    }
    const fn_n: f64 = @floatFromInt(n);
    const fn_k: f64 = @floatFromInt(k);
    const grand_mean = total / (fn_k * fn_n);
    r = 0;
    while (r < k) : (r += 1) row_means[r] /= fn_n;
    let c: usize = 0;
    while (c < n) : (c += 1) col_means[c] /= fn_k;

    r = 0;
    while (r < k) : (r += 1) {
        c = 0;
        while (c < n) : (c += 1) {
            mat[r][c] = -0.5 * (mat[r][c] - row_means[r] - col_means[c] + grand_mean);
        }
    }
}

fn dotVec(a: []const f64, b: []const f64): f64 {
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) sum += a[i] * b[i];
    return sum;
}

fn normVec(v: []const f64): f64 {
    return std.math.sqrt(dotVec(v, v));
}

fn normalizeVec(v: []f64): f64 {
    const n = normVec(v);
    if (n > 1e-12) {
        let i: usize = 0;
        while (i < v.len) : (i += 1) v[i] /= n;
    }
    return n;
}

/// Power iteration on symmetric matrix M = B * B^T (size k x k) to extract top-2 eigenvectors.
fn powerIterationTop2(
    allocator: std.mem.Allocator,
    k: usize,
    gram: [][]f64,
    tol: f64,
    rng: *SeededRandom,
    ev1: []f64,
    ev2: []f64,
): usize! {
    let tmp = try unsafe { allocator.alloc(f64, k) };
    defer { unsafe { allocator.free(tmp); } }

    // Initialize ev1 randomly
    let i: usize = 0;
    while (i < k) : (i += 1) ev1[i] = rng.nextDouble() - 0.5;
    * = normalizeVec(ev1);

    let total_iters: usize = 0;
    let iter: usize = 0;
    while (iter < 500) : (iter += 1) {
        total_iters += 1;
        let r: usize = 0;
        while (r < k) : (r += 1) {
            let s: f64 = 0.0;
            let c: usize = 0;
            while (c < k) : (c += 1) s += gram[r][c] * ev1[c];
            tmp[r] = s;
        }
        * = normalizeVec(tmp);
        const alignment = @abs(dotVec(tmp, ev1));
        @memcpy(ev1, tmp);
        if (1.0 - alignment < tol) break;
    }

    // Initialize ev2 orthogonal to ev1
    i = 0;
    while (i < k) : (i += 1) ev2[i] = rng.nextDouble() - 0.5;
    const proj0 = dotVec(ev2, ev1);
    i = 0;
    while (i < k) : (i += 1) ev2[i] -= proj0 * ev1[i];
    * = normalizeVec(ev2);

    iter = 0;
    while (iter < 500) : (iter += 1) {
        total_iters += 1;
        let r: usize = 0;
        while (r < k) : (r += 1) {
            let s: f64 = 0.0;
            let c: usize = 0;
            while (c < k) : (c += 1) s += gram[r][c] * ev2[c];
            tmp[r] = s;
        }
        const proj = dotVec(tmp, ev1);
        r = 0;
        while (r < k) : (r += 1) tmp[r] -= proj * ev1[r];
        * = normalizeVec(tmp);
        const alignment = @abs(dotVec(tmp, ev2));
        @memcpy(ev2, tmp);
        if (1.0 - alignment < tol) break;
    }

    return total_iters;
}

/// Run Pivotal MDS spectral layout on a graph to compute initial 2D coordinates.
pub fn spectralLayout(
    allocator: std.mem.Allocator,
    nodes: []const FcoseNodeInput,
    edges: []const FcoseEdgeInput,
    options: FcoseOptions,
): SpectralResult! {
    const n = nodes.len;
    let xs = try unsafe { allocator.alloc(f64, n) };
    let ys = try unsafe { allocator.alloc(f64, n) };
    @memset(xs, 0.0);
    @memset(ys, 0.0);

    if (n <= 1) {
        return SpectralResult{ xs: xs, ys: ys, iterations: 0 };
    }
    if (n == 2) {
        xs[0] = -options.node_separation * 0.5;
        xs[1] = options.node_separation * 0.5;
        return SpectralResult{ xs: xs, ys: ys, iterations: 1 };
    }

    const adj = try buildAdjacency(allocator, nodes, edges);
    defer freeAdjacency(allocator, adj);

    const k = @min(n, @max(@as(usize, 2), options.sample_size));
    let rng = SeededRandom.init(@floatFromInt(options.seed));

    let c_mat = try unsafe { allocator.alloc([]f64, k) };
    defer {
        let r: usize = 0;
        while (r < k) : (r += 1) unsafe { allocator.free(c_mat[r]); }
        unsafe { allocator.free(c_mat); }
    }
    let r: usize = 0;
    while (r < k) : (r += 1) {
        c_mat[r] = try unsafe { allocator.alloc(f64, n) };
        @memset(c_mat[r], 0.0);
    }

    const pivots = try selectLandmarks(allocator, adj, k, options.sampling_type, &rng, c_mat);
    defer { unsafe { allocator.free(pivots); } }

    try doubleCenter(k, n, c_mat, allocator);

    // Compute Gram matrix G = C * C^T (k x k)
    let gram = try unsafe { allocator.alloc([]f64, k) };
    defer {
        let ri: usize = 0;
        while (ri < k) : (ri += 1) unsafe { allocator.free(gram[ri]); }
        unsafe { allocator.free(gram); }
    }
    r = 0;
    while (r < k) : (r += 1) {
        gram[r] = try unsafe { allocator.alloc(f64, k) };
        let c: usize = 0;
        while (c < k) : (c += 1) {
            gram[r][c] = dotVec(c_mat[r], c_mat[c]);
        }
    }

    let ev1 = try unsafe { allocator.alloc(f64, k) };
    defer { unsafe { allocator.free(ev1); } }
    let ev2 = try unsafe { allocator.alloc(f64, k) };
    defer { unsafe { allocator.free(ev2); } }

    const iters = try powerIterationTop2(allocator, k, gram, options.pi_tol, &rng, ev1, ev2);

    // Project all n nodes onto top-2 eigenvectors: x = C^T * ev1, y = C^T * ev2
    let i: usize = 0;
    while (i < n) : (i += 1) {
        let sx: f64 = 0.0;
        let sy: f64 = 0.0;
        r = 0;
        while (r < k) : (r += 1) {
            sx += c_mat[r][i] * ev1[r];
            sy += c_mat[r][i] * ev2[r];
        }
        xs[i] = sx;
        ys[i] = sy;
    }

    // Normalize and scale by node_separation * sqrt(n)
    const nx = normVec(xs);
    const ny = normVec(ys);
    const scale = options.node_separation * std.math.sqrt(@as(f64, @floatFromInt(n)));
    i = 0;
    while (i < n) : (i += 1) {
        if (nx > 1e-9) xs[i] = (xs[i] / nx) * scale;
        if (ny > 1e-9) ys[i] = (ys[i] / ny) * scale;
    }

    return SpectralResult{
        xs: xs,
        ys: ys,
        iterations: iters,
    };
}

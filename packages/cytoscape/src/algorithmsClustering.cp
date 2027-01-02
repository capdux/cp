// Cytoscape Clustering Algorithms:
// Markov Clustering (MCL), K-Means, K-Medoids (PAM), Fuzzy C-Means, Hierarchical Clustering, Affinity Propagation, Silhouette Score
// Ported from cytoscape/src/collection/algorithms/{markov-clustering, k-clustering, hierarchical-clustering, affinity-propagation}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { DistanceMetric, computeDistance, pairwiseDistanceMatrix } from "./algorithmsDistances.cp";
import { EdgeWeightFn, defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { absF64, Rng, medianF64 } from "./util.cp";

pub struct ClusterResult {
    pub clusters: ManagedVec<Collection> = ManagedVec<Collection>.init(std.heap.page_allocator),
    pub iterations: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.clusters.items.len) {
            _.clusters.items[i].deinit(allocator);
            i += 1;
        }
        _.clusters.deinit();
    }
}

/// Extract 2D feature vectors (node x, y positions) for all nodes in `scope`.
fn extractNodePositions(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
): !struct { nodeIds: []usize, coords: [][2]f64 } {
    let ids = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try ids.push(idx);
        }
    }
    const n = ids.items.len;
    let coords = try unsafe { allocator.alloc([2]f64, n) };
    let i: usize = 0;
    while (i < n) {
        const p = store.elements.items[ids.items[i]].position;
        coords[i] = .{ p.x, p.y };
        i += 1;
    }
    return .{ nodeIds: try ids.toOwnedSlice(), coords: coords };
}

// ---------------------------------------------------------------------------
// 1. Markov Clustering (MCL)
// ---------------------------------------------------------------------------

pub struct MarkovClusteringOptions {
    pub expandFactor: usize = 2,
    pub inflateFactor: f64 = 2.0,
    pub multFactor: f64 = 1.0,
    pub maxIterations: usize = 20,
    pub weightFn: *const fn (store: *const GraphStore, edgeIdx: usize): f64 = defaultEdgeWeight,
}

fn normalizeColumns(mat: []f64, n: usize) {
    let col: usize = 0;
    while (col < n) {
        let sum: f64 = 0.0;
        let row: usize = 0;
        while (row < n) {
            sum += mat[row * n + col];
            row += 1;
        }
        if (sum > 1e-12) {
            row = 0;
            while (row < n) {
                mat[row * n + col] /= sum;
                row += 1;
            }
        }
        col += 1;
    }
}

fn matMulSquare(a: []const f64, b: []const f64, out: []f64, n: usize) {
    @memset(out, 0.0);
    let i: usize = 0;
    while (i < n) {
        let k: usize = 0;
        while (k < n) {
            const aik = a[i * n + k];
            if (aik != 0.0) {
                let j: usize = 0;
                while (j < n) {
                    out[i * n + j] += aik * b[k * n + j];
                    j += 1;
                }
            }
            k += 1;
        }
        i += 1;
    }
}

pub fn markovClustering(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: MarkovClusteringOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const total = store.elements.items.len;
    let elemToDense = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(elemToDense); } }
    @memset(elemToDense, NO_ELEM);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < total && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            elemToDense[idx] = nodes.items.len;
            try nodes.push(idx);
        }
    }

    const n = nodes.items.len;
    if (n == 0) return res;

    let mat = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(mat); } }
    let tmp = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(tmp); } }
    let prev = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(prev); } }
    @memset(mat, 0.0);

    // Build adjacency matrix with self-loops
    let i: usize = 0;
    while (i < n) {
        mat[i * n + i] = opts.multFactor;
        i += 1;
    }
    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;
        const w = opts.weightFn(store, idx);
        mat[u * n + v] += w;
        mat[v * n + u] += w;
    }

    normalizeColumns(mat, n);

    let iter: usize = 0;
    while (iter < opts.maxIterations) {
        @memcpy(prev, mat);

        // Expand: raise matrix to expandFactor power
        let p: usize = 1;
        while (p < opts.expandFactor) {
            matMulSquare(mat, prev, tmp, n);
            @memcpy(mat, tmp);
            p += 1;
        }

        // Inflate: element-wise power + prune small values + re-normalize columns
        let k: usize = 0;
        while (k < n * n) {
            const v = std.math.pow(f64, mat[k], opts.inflateFactor);
            mat[k] = if (v < 1e-6) 0.0 else v;
            k += 1;
        }
        normalizeColumns(mat, n);

        // Check convergence
        let maxDiff: f64 = 0.0;
        k = 0;
        while (k < n * n) {
            const d = absF64(mat[k] - prev[k]);
            if (d > maxDiff) maxDiff = d;
            k += 1;
        }
        iter += 1;
        if (maxDiff < 1e-5) break;
    }
    res.iterations = iter;

    // Extract clusters from non-zero rows (attractors)
    let assigned = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(assigned); } }
    @memset(assigned, false);

    let row: usize = 0;
    while (row < n) {
        let cluster = Collection.empty();
        errdefer cluster.deinit(allocator);
        let col: usize = 0;
        while (col < n) {
            if (!assigned[col] && mat[row * n + col] > 1e-4) {
                assigned[col] = true;
                * = try cluster.addIndex(allocator, nodes.items[col]);
            }
            col += 1;
        }
        if (cluster.nonempty()) {
            try res.clusters.push(cluster);
        } else {
            cluster.deinit(allocator);
        }
        row += 1;
    }

    // Any remaining unassigned nodes become singleton clusters
    let col: usize = 0;
    while (col < n) {
        if (!assigned[col]) {
            let single = try Collection.single(allocator, nodes.items[col]);
            try res.clusters.push(single);
        }
        col += 1;
    }

    return res;
}

// ---------------------------------------------------------------------------
// 2. K-Means Clustering (with K-Means++ initialization)
// ---------------------------------------------------------------------------

pub struct KMeansOptions {
    pub k: usize = 2,
    pub maxIterations: usize = 20,
    pub metric: DistanceMetric = DistanceMetric.Euclidean,
    pub seed: u64 = 42,
}

pub fn kMeans(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: KMeansOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const extracted = try extractNodePositions(allocator, store, scope);
    defer { unsafe { allocator.free(extracted.nodeIds); } }
    defer { unsafe { allocator.free(extracted.coords); } }

    const n = extracted.nodeIds.len;
    if (n == 0) return res;
    const k = @min(@max(opts.k, @as(usize, 1)), n);

    let centroids = try unsafe { allocator.alloc([2]f64, k) };
    defer { unsafe { allocator.free(centroids); } }

    // K-Means++ initialization
    let rng = Rng.init(opts.seed);
    centroids[0] = extracted.coords[rng.nextUsize(n)];

    let minDistSq = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(minDistSq); } }

    let cIdx: usize = 1;
    while (cIdx < k) {
        let totalWeight: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            let bestD: f64 = std.math.inf(f64);
            let j: usize = 0;
            while (j < cIdx) {
                const d = computeDistance(opts.metric, &extracted.coords[i], &centroids[j]);
                if (d < bestD) bestD = d;
                j += 1;
            }
            minDistSq[i] = bestD * bestD;
            totalWeight += minDistSq[i];
            i += 1;
        }
        let chosen: usize = cIdx % n;
        if (totalWeight > 1e-12) {
            let target = rng.nextF64() * totalWeight;
            i = 0;
            while (i < n) {
                target -= minDistSq[i];
                if (target <= 0.0) {
                    chosen = i;
                    break;
                }
                i += 1;
            }
        }
        centroids[cIdx] = extracted.coords[chosen];
        cIdx += 1;
    }

    let assign = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(assign); } }
    @memset(assign, 0);

    let counts = try unsafe { allocator.alloc(usize, k) };
    defer { unsafe { allocator.free(counts); } }
    let sums = try unsafe { allocator.alloc([2]f64, k) };
    defer { unsafe { allocator.free(sums); } }

    let iter: usize = 0;
    while (iter < opts.maxIterations) {
        let changed = false;
        let i: usize = 0;
        while (i < n) {
            let bestC: usize = 0;
            let bestD: f64 = std.math.inf(f64);
            let c: usize = 0;
            while (c < k) {
                const d = computeDistance(opts.metric, &extracted.coords[i], &centroids[c]);
                if (d < bestD) {
                    bestD = d;
                    bestC = c;
                }
                c += 1;
            }
            if (assign[i] != bestC) {
                assign[i] = bestC;
                changed = true;
            }
            i += 1;
        }

        @memset(counts, 0);
        let c: usize = 0;
        while (c < k) {
            sums[c] = .{ 0.0, 0.0 };
            c += 1;
        }
        i = 0;
        while (i < n) {
            const a = assign[i];
            counts[a] += 1;
            sums[a][0] += extracted.coords[i][0];
            sums[a][1] += extracted.coords[i][1];
            i += 1;
        }
        c = 0;
        while (c < k) {
            if (counts[c] > 0) {
                const cnt = @as(f64, @floatFromInt(counts[c]));
                centroids[c][0] = sums[c][0] / cnt;
                centroids[c][1] = sums[c][1] / cnt;
            }
            c += 1;
        }

        iter += 1;
        if (!changed) break;
    }
    res.iterations = iter;

    let c: usize = 0;
    while (c < k) {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        let i: usize = 0;
        while (i < n) {
            if (assign[i] == c) {
                * = try col.addIndex(allocator, extracted.nodeIds[i]);
            }
            i += 1;
        }
        if (col.nonempty()) {
            try res.clusters.push(col);
        } else {
            col.deinit(allocator);
        }
        c += 1;
    }
    return res;
}

// ---------------------------------------------------------------------------
// 3. K-Medoids (PAM: Partitioning Around Medoids)
// ---------------------------------------------------------------------------

pub fn kMedoids(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: KMeansOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const extracted = try extractNodePositions(allocator, store, scope);
    defer { unsafe { allocator.free(extracted.nodeIds); } }
    defer { unsafe { allocator.free(extracted.coords); } }

    const n = extracted.nodeIds.len;
    if (n == 0) return res;
    const k = @min(@max(opts.k, @as(usize, 1)), n);

    let medoids = try unsafe { allocator.alloc(usize, k) };
    defer { unsafe { allocator.free(medoids); } }
    let c: usize = 0;
    while (c < k) {
        medoids[c] = (c * n) / k;
        c += 1;
    }

    let assign = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(assign); } }
    @memset(assign, 0);

    let iter: usize = 0;
    while (iter < opts.maxIterations) {
        let changed = false;
        // Assignment step
        let i: usize = 0;
        while (i < n) {
            let bestC: usize = 0;
            let bestD: f64 = std.math.inf(f64);
            c = 0;
            while (c < k) {
                const d = computeDistance(opts.metric, &extracted.coords[i], &extracted.coords[medoids[c]]);
                if (d < bestD) {
                    bestD = d;
                    bestC = c;
                }
                c += 1;
            }
            assign[i] = bestC;
            i += 1;
        }

        // Update step: pick point in each cluster minimizing sum of distances to cluster members
        c = 0;
        while (c < k) {
            let bestM = medoids[c];
            let bestCost: f64 = std.math.inf(f64);
            i = 0;
            while (i < n) {
                if (assign[i] == c) {
                    let cost: f64 = 0.0;
                    let j: usize = 0;
                    while (j < n) {
                        if (assign[j] == c) {
                            cost += computeDistance(opts.metric, &extracted.coords[i], &extracted.coords[j]);
                        }
                        j += 1;
                    }
                    if (cost < bestCost) {
                        bestCost = cost;
                        bestM = i;
                    }
                }
                i += 1;
            }
            if (bestM != medoids[c]) {
                medoids[c] = bestM;
                changed = true;
            }
            c += 1;
        }
        iter += 1;
        if (!changed) break;
    }
    res.iterations = iter;

    c = 0;
    while (c < k) {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        let i: usize = 0;
        while (i < n) {
            if (assign[i] == c) * = try col.addIndex(allocator, extracted.nodeIds[i]);
            i += 1;
        }
        if (col.nonempty()) {
            try res.clusters.push(col);
        } else {
            col.deinit(allocator);
        }
        c += 1;
    }
    return res;
}

// ---------------------------------------------------------------------------
// 4. Fuzzy C-Means (FCM)
// ---------------------------------------------------------------------------

pub struct FuzzyCMeansOptions {
    pub k: usize = 2,
    pub m: f64 = 2.0,
    pub sensitivityThreshold: f64 = 1e-4,
    pub maxIterations: usize = 30,
    pub metric: DistanceMetric = DistanceMetric.Euclidean,
    pub seed: u64 = 123,
}

pub fn fuzzyCMeans(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: FuzzyCMeansOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const extracted = try extractNodePositions(allocator, store, scope);
    defer { unsafe { allocator.free(extracted.nodeIds); } }
    defer { unsafe { allocator.free(extracted.coords); } }

    const n = extracted.nodeIds.len;
    if (n == 0) return res;
    const k = @min(@max(opts.k, @as(usize, 1)), n);
    const m = if (opts.m <= 1.01) 2.0 else opts.m;
    const expPow = 2.0 / (m - 1.0);

    let rng = Rng.init(opts.seed);
    let uMat = try unsafe { allocator.alloc(f64, n * k) };
    defer { unsafe { allocator.free(uMat); } }
    let centroids = try unsafe { allocator.alloc([2]f64, k) };
    defer { unsafe { allocator.free(centroids); } }

    // Random initial normalized memberships
    let i: usize = 0;
    while (i < n) {
        let sum: f64 = 0.0;
        let c: usize = 0;
        while (c < k) {
            const r = rng.nextF64() + 0.01;
            uMat[i * k + c] = r;
            sum += r;
            c += 1;
        }
        c = 0;
        while (c < k) {
            uMat[i * k + c] /= sum;
            c += 1;
        }
        i += 1;
    }

    let iter: usize = 0;
    while (iter < opts.maxIterations) {
        // Compute centroids
        let c: usize = 0;
        while (c < k) {
            let numX: f64 = 0.0;
            let numY: f64 = 0.0;
            let den: f64 = 0.0;
            i = 0;
            while (i < n) {
                const um = std.math.pow(f64, uMat[i * k + c], m);
                numX += um * extracted.coords[i][0];
                numY += um * extracted.coords[i][1];
                den += um;
                i += 1;
            }
            if (den > 1e-12) {
                centroids[c] = .{ numX / den, numY / den };
            } else {
                centroids[c] = extracted.coords[c % n];
            }
            c += 1;
        }

        // Update membership matrix
        let maxDiff: f64 = 0.0;
        i = 0;
        while (i < n) {
            c = 0;
            while (c < k) {
                const dIC = computeDistance(opts.metric, &extracted.coords[i], &centroids[c]);
                let newU: f64 = 0.0;
                if (dIC <= 1e-12) {
                    newU = 1.0;
                } else {
                    let denomSum: f64 = 0.0;
                    let j: usize = 0;
                    let zeroOther = false;
                    while (j < k) {
                        const dIJ = computeDistance(opts.metric, &extracted.coords[i], &centroids[j]);
                        if (dIJ <= 1e-12) {
                            zeroOther = true;
                            break;
                        }
                        denomSum += std.math.pow(f64, dIC / dIJ, expPow);
                        j += 1;
                    }
                    newU = if (zeroOther) 0.0 else (1.0 / denomSum);
                }
                const diff = absF64(newU - uMat[i * k + c]);
                if (diff > maxDiff) maxDiff = diff;
                uMat[i * k + c] = newU;
                c += 1;
            }
            i += 1;
        }
        iter += 1;
        if (maxDiff < opts.sensitivityThreshold) break;
    }
    res.iterations = iter;

    // Assign each point to its highest-membership cluster
    let c: usize = 0;
    while (c < k) {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        i = 0;
        while (i < n) {
            let bestC: usize = 0;
            let bestU: f64 = -1.0;
            let j: usize = 0;
            while (j < k) {
                if (uMat[i * k + j] > bestU) {
                    bestU = uMat[i * k + j];
                    bestC = j;
                }
                j += 1;
            }
            if (bestC == c) * = try col.addIndex(allocator, extracted.nodeIds[i]);
            i += 1;
        }
        if (col.nonempty()) {
            try res.clusters.push(col);
        } else {
            col.deinit(allocator);
        }
        c += 1;
    }
    return res;
}

// ---------------------------------------------------------------------------
// 5. Hierarchical Agglomerative Clustering (Single, Complete, Mean/Average Linkage)
// ---------------------------------------------------------------------------

pub enum LinkageMode {
    Single,
    Complete,
    Mean,
}

pub struct HierarchicalOptions {
    pub metric: DistanceMetric = DistanceMetric.Euclidean,
    pub linkage: LinkageMode = LinkageMode.Mean,
    pub threshold: f64 = std.math.inf(f64),
    pub maxClusters: usize = 2,
}

pub fn hierarchicalClustering(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: HierarchicalOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const extracted = try extractNodePositions(allocator, store, scope);
    defer { unsafe { allocator.free(extracted.nodeIds); } }
    defer { unsafe { allocator.free(extracted.coords); } }

    const n = extracted.nodeIds.len;
    if (n == 0) return res;

    let active = ManagedVec<ManagedVec<usize> >.init(allocator);
    defer {
        let ai: usize = 0;
        while (ai < active.items.len) {
            active.items[ai].deinit();
            ai += 1;
        }
    }

    let i: usize = 0;
    while (i < n) {
        let single = ManagedVec<usize>.init(allocator);
        try single.push(i);
        try active.push(single);
        i += 1;
    }

    const targetK = @max(opts.maxClusters, @as(usize, 1));
    let iter: usize = 0;

    while (active.items.len > targetK) {
        let bestA: usize = 0;
        let bestB: usize = 1;
        let bestDist: f64 = std.math.inf(f64);

        let a: usize = 0;
        while (a < active.items.len) {
            let b = a + 1;
            while (b < active.items.len) {
                const d = clusterPairDistance(extracted.coords, active.items[a].items, active.items[b].items, opts.metric, opts.linkage);
                if (d < bestDist) {
                    bestDist = d;
                    bestA = a;
                    bestB = b;
                }
                b += 1;
            }
            a += 1;
        }

        if (bestDist > opts.threshold) break;

        // Merge bestB into bestA
        try active.items[bestA].appendSlice(active.items[bestB].items);
        active.items[bestB].deinit();
        * = active.orderedRemove(bestB);
        iter += 1;
    }
    res.iterations = iter;

    for (cl of active.items) {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        for (localIdx of cl.items) {
            * = try col.addIndex(allocator, extracted.nodeIds[localIdx]);
        }
        try res.clusters.push(col);
    }
    return res;
}

fn clusterPairDistance(
    coords: []const [2]f64,
    a: []const usize,
    b: []const usize,
    metric: DistanceMetric,
    linkage: LinkageMode,
): f64 {
    switch (linkage) {
        LinkageMode.Single => {
            let best: f64 = std.math.inf(f64);
            for (ia of a) {
                for (ib of b) {
                    const d = computeDistance(metric, &coords[ia], &coords[ib]);
                    if (d < best) best = d;
                }
            }
            return best;
        },
        LinkageMode.Complete => {
            let worst: f64 = 0.0;
            for (ia of a) {
                for (ib of b) {
                    const d = computeDistance(metric, &coords[ia], &coords[ib]);
                    if (d > worst) worst = d;
                }
            }
            return worst;
        },
        LinkageMode.Mean => {
            let sum: f64 = 0.0;
            for (ia of a) {
                for (ib of b) {
                    sum += computeDistance(metric, &coords[ia], &coords[ib]);
                }
            }
            const denom = @as(f64, @floatFromInt(a.len * b.len));
            return if (denom > 0.0) sum / denom else 0.0;
        },
    }
}

// ---------------------------------------------------------------------------
// 6. Affinity Propagation
// ---------------------------------------------------------------------------

pub struct AffinityPropagationOptions {
    pub damping: f64 = 0.8,
    pub maxIterations: usize = 200,
    pub convergenceIter: usize = 15,
    pub metric: DistanceMetric = DistanceMetric.Euclidean,
}

pub fn affinityPropagation(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: AffinityPropagationOptions,
): !ClusterResult {
    let res = ClusterResult{ clusters: ManagedVec<Collection>.init(allocator) };
    errdefer res.deinit(allocator);

    const extracted = try extractNodePositions(allocator, store, scope);
    defer { unsafe { allocator.free(extracted.nodeIds); } }
    defer { unsafe { allocator.free(extracted.coords); } }

    const n = extracted.nodeIds.len;
    if (n == 0) return res;
    if (n == 1) {
        try res.clusters.push(try Collection.single(allocator, extracted.nodeIds[0]));
        return res;
    }

    let sim = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(sim); } }
    let resp = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(resp); } }
    let avail = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(avail); } }
    @memset(resp, 0.0);
    @memset(avail, 0.0);

    let offDiag = ManagedVec<f64>.init(allocator);

    let i: usize = 0;
    while (i < n) {
        let j: usize = 0;
        while (j < n) {
            if (i != j) {
                const d = computeDistance(opts.metric, &extracted.coords[i], &extracted.coords[j]);
                sim[i * n + j] = -(d * d);
                try offDiag.push(sim[i * n + j]);
            }
            j += 1;
        }
        i += 1;
    }

    const pref = try medianF64(allocator, offDiag.items);
    i = 0;
    while (i < n) {
        sim[i * n + i] = pref;
        i += 1;
    }

    const lam = opts.damping;
    let iter: usize = 0;
    while (iter < opts.maxIterations) {
        // Update responsibilities: r(i, k) <- s(i, k) - max_{k' != k} (a(i, k') + s(i, k'))
        i = 0;
        while (i < n) {
            let k: usize = 0;
            while (k < n) {
                let maxOther: f64 = -std.math.inf(f64);
                let kp: usize = 0;
                while (kp < n) {
                    if (kp != k) {
                        const v = avail[i * n + kp] + sim[i * n + kp];
                        if (v > maxOther) maxOther = v;
                    }
                    kp += 1;
                }
                const newR = sim[i * n + k] - maxOther;
                resp[i * n + k] = lam * resp[i * n + k] + (1.0 - lam) * newR;
                k += 1;
            }
            i += 1;
        }

        // Update availabilities
        i = 0;
        while (i < n) {
            let k: usize = 0;
            while (k < n) {
                let sumPos: f64 = 0.0;
                let ip: usize = 0;
                while (ip < n) {
                    if (ip != i && ip != k) {
                        const r = resp[ip * n + k];
                        if (r > 0.0) sumPos += r;
                    }
                    ip += 1;
                }
                let newA: f64 = 0.0;
                if (i == k) {
                    newA = sumPos;
                } else {
                    const cand = resp[k * n + k] + sumPos;
                    newA = if (cand < 0.0) cand else 0.0;
                }
                avail[i * n + k] = lam * avail[i * n + k] + (1.0 - lam) * newA;
                k += 1;
            }
            i += 1;
        }
        iter += 1;
    }
    res.iterations = iter;

    // Identify exemplars: k where a(k, k) + r(k, k) > 0
    let exemplars = ManagedVec<usize>.init(allocator);
    i = 0;
    while (i < n) {
        if (avail[i * n + i] + resp[i * n + i] > 0.0) {
            try exemplars.push(i);
        }
        i += 1;
    }
    if (exemplars.items.len == 0) {
        try exemplars.push(0);
    }

    let assign = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(assign); } }
    i = 0;
    while (i < n) {
        let bestE: usize = 0;
        let bestSim: f64 = -std.math.inf(f64);
        let ei: usize = 0;
        while (ei < exemplars.items.len) {
            const ex = exemplars.items[ei];
            if (sim[i * n + ex] > bestSim) {
                bestSim = sim[i * n + ex];
                bestE = ei;
            }
            ei += 1;
        }
        assign[i] = bestE;
        i += 1;
    }

    let ei: usize = 0;
    while (ei < exemplars.items.len) {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        i = 0;
        while (i < n) {
            if (assign[i] == ei) * = try col.addIndex(allocator, extracted.nodeIds[i]);
            i += 1;
        }
        if (col.nonempty()) {
            try res.clusters.push(col);
        } else {
            col.deinit(allocator);
        }
        ei += 1;
    }
    return res;
}

// Cytoscape Extended Graph Analysis & Network Science Algorithms:
// Edmonds-Karp Max Flow, Triangle Counting & Clustering Coefficient, k-Core Decomposition,
// Label Propagation Communities, Modularity, Eigenvector Centrality, Eccentricity/Radius/Center/Periphery
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight, floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";
import { absF64 } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Edmonds-Karp Maximum Flow / Min s-t Cut (O(V E^2))
// ---------------------------------------------------------------------------

pub struct MaxFlowResult {
    pub maxFlow: f64 = 0.0,
    pub augmentingPaths: usize = 0,
    pub sourceSideCut: Collection = Collection.empty(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.sourceSideCut.deinit(allocator);
    }
}

pub fn edmondsKarpMaxFlow(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    sourceIdx: usize,
    sinkIdx: usize,
    directed: bool,
): !MaxFlowResult {
    let res = MaxFlowResult{};
    errdefer res.deinit(allocator);

    const total = store.elements.items.len;
    if (sourceIdx >= total || sinkIdx >= total || sourceIdx == sinkIdx) return res;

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
    const s = elemToDense[sourceIdx];
    const t = elemToDense[sinkIdx];
    if (s == NO_ELEM || t == NO_ELEM || n < 2) return res;

    let cap = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(cap); } }
    @memset(cap, 0.0);

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM || u == v) continue;
        const c = @max(defaultEdgeWeight(store, idx), 0.0);
        cap[u * n + v] += c;
        if (!directed) cap[v * n + u] += c;
    }

    let parent = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(parent); } }
    let queue = ManagedVec<usize>.init(allocator);

    while (true) {
        @memset(parent, NO_ELEM);
        parent[s] = s;
        queue.clearRetainingCapacity();
        try queue.push(s);

        let head: usize = 0;
        while (head < queue.items.len && parent[t] == NO_ELEM) {
            const u = queue.items[head];
            head += 1;
            let v: usize = 0;
            while (v < n) {
                if (parent[v] == NO_ELEM && cap[u * n + v] > 1e-12) {
                    parent[v] = u;
                    try queue.push(v);
                }
                v += 1;
            }
        }

        if (parent[t] == NO_ELEM) break;

        let pushFlow: f64 = std.math.inf(f64);
        let cur = t;
        while (cur != s) {
            const prev = parent[cur];
            if (cap[prev * n + cur] < pushFlow) pushFlow = cap[prev * n + cur];
            cur = prev;
        }

        cur = t;
        while (cur != s) {
            const prev = parent[cur];
            cap[prev * n + cur] -= pushFlow;
            cap[cur * n + prev] += pushFlow;
            cur = prev;
        }

        res.maxFlow += pushFlow;
        res.augmentingPaths += 1;
    }

    // Nodes reachable from `s` in final residual graph form the minimum s-t cut source side
    let i: usize = 0;
    while (i < n) {
        if (parent[i] != NO_ELEM) {
            * = try res.sourceSideCut.addIndex(allocator, nodes.items[i]);
        }
        i += 1;
    }
    return res;
}

// ---------------------------------------------------------------------------
// 2. Triangle Counting & Local / Global Clustering Coefficients
// ---------------------------------------------------------------------------

pub struct ClusteringCoeffResult {
    pub localCoeff: []f64 = &.{},
    pub totalTriangles: usize = 0,
    pub averageClustering: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.localCoeff.len > 0) unsafe { allocator.free(_.localCoeff); }
    }

    pub fn ofNode(nodeIdx: usize): f64 {
        if (nodeIdx >= _.localCoeff.len) return 0.0;
        return _.localCoeff[nodeIdx];
    }
}

fn areNeighbors(store: *const GraphStore, scope: *const Collection, u: usize, v: usize): bool {
    if (u == v) return false;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        if ((edge.sourceIdx == u && edge.targetIdx == v) || (edge.sourceIdx == v && edge.targetIdx == u)) {
            return true;
        }
    }
    return false;
}

pub fn clusteringCoefficients(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !ClusteringCoeffResult {
    const n = store.elements.items.len;
    let coeffs = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(coeffs); } }
    @memset(coeffs, 0.0);

    let sumCoeff: f64 = 0.0;
    let nodeCount: usize = 0;
    let triangleTripleCount: usize = 0;

    let neighbors = ManagedVec<usize>.init(allocator);

    for (u of scope.ids.items) {
        if (u >= n || store.elements.items[u].removed || !store.elements.items[u].isNode()) continue;
        nodeCount += 1;
        neighbors.clearRetainingCapacity();

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v)) continue;
            // Deduplicate neighbor
            let dup = false;
            for (ex of neighbors.items) {
                if (ex == v) {
                    dup = true;
                    break;
                }
            }
            if (!dup) try neighbors.push(v);
        }

        const k = neighbors.items.len;
        if (k >= 2) {
            let links: usize = 0;
            let i: usize = 0;
            while (i < k) {
                let j = i + 1;
                while (j < k) {
                    if (areNeighbors(store, scope, neighbors.items[i], neighbors.items[j])) {
                        links += 1;
                    }
                    j += 1;
                }
                i += 1;
            }
            triangleTripleCount += links;
            const maxLinks = @as(f64, @floatFromInt(k * (k - 1))) * 0.5;
            coeffs[u] = @as(f64, @floatFromInt(links)) / maxLinks;
            sumCoeff += coeffs[u];
        }
    }

    return ClusteringCoeffResult{
        localCoeff: coeffs,
        totalTriangles: triangleTripleCount / 3,
        averageClustering: if (nodeCount > 0) sumCoeff / @as(f64, @floatFromInt(nodeCount)) else 0.0,
    };
}

// ---------------------------------------------------------------------------
// 3. k-Core Decomposition (Batagelj-Zaversnik Peeling Algorithm)
// ---------------------------------------------------------------------------

pub struct CorenessResult {
    pub coreNumbers: []usize = &.{},
    pub degeneracy: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.coreNumbers.len > 0) unsafe { allocator.free(_.coreNumbers); }
    }

    pub fn coreOf(nodeIdx: usize): usize {
        if (nodeIdx >= _.coreNumbers.len) return 0;
        return _.coreNumbers[nodeIdx];
    }
}

pub fn kCoreDecomposition(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !CorenessResult {
    const n = store.elements.items.len;
    let core = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(core); } }
    @memset(core, 0);

    let deg = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(deg); } }
    @memset(deg, 0);

    let removed = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(removed); } }
    @memset(removed, false);

    let nodes = ManagedVec<usize>.init(allocator);

    for (u of scope.ids.items) {
        if (u >= n || store.elements.items[u].removed || !store.elements.items[u].isNode()) continue;
        try nodes.push(u);
        let d: usize = 0;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v)) d += 1;
        }
        deg[u] = d;
    }

    let maxCore: usize = 0;
    let remaining = nodes.items.len;
    let currentK: usize = 0;

    while (remaining > 0) {
        // Pick remaining node with smallest degree
        let bestU: usize = NO_ELEM;
        let bestDeg: usize = std.math.maxInt(usize);
        for (u of nodes.items) {
            if (!removed[u] && deg[u] < bestDeg) {
                bestDeg = deg[u];
                bestU = u;
            }
        }
        if (bestU == NO_ELEM) break;
        if (bestDeg > currentK) currentK = bestDeg;
        core[bestU] = currentK;
        if (currentK > maxCore) maxCore = currentK;
        removed[bestU] = true;
        remaining -= 1;

        for (eIdx of store.elements.items[bestU].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == bestU) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v) && !removed[v] && deg[v] > 0) {
                deg[v] -= 1;
            }
        }
    }

    return CorenessResult{ coreNumbers: core, degeneracy: maxCore };
}

// ---------------------------------------------------------------------------
// 4. Label Propagation Community Detection & Newman-Girvan Modularity
// ---------------------------------------------------------------------------

pub struct CommunityResult {
    pub labels: []usize = &.{},
    pub modularity: f64 = 0.0,
    pub iterations: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.labels.len > 0) unsafe { allocator.free(_.labels); }
    }

    pub fn communityOf(nodeIdx: usize): usize {
        if (nodeIdx >= _.labels.len) return 0;
        return _.labels[nodeIdx];
    }
}

pub fn labelPropagationCommunities(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxIter: usize,
): !CommunityResult {
    const n = store.elements.items.len;
    let labels = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(labels); } }

    let nodes = ManagedVec<usize>.init(allocator);
    let i: usize = 0;
    while (i < n) {
        labels[i] = i;
        i += 1;
    }
    for (u of scope.ids.items) {
        if (u < n && !store.elements.items[u].removed && store.elements.items[u].isNode()) {
            try nodes.push(u);
        }
    }

    let iter: usize = 0;
    while (iter < maxIter) {
        let changed = false;
        for (u of nodes.items) {
            let bestLabel = labels[u];
            let bestCount: usize = 0;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                const cand = labels[v];
                // Count occurrences of `cand` among neighbors
                let cnt: usize = 0;
                for (e2 of store.elements.items[u].incidentEdges.items) {
                    const edge2 = &store.elements.items[e2];
                    if (edge2.removed || !scope.contains(e2) || edge2.isLoop()) continue;
                    const v2 = if (edge2.sourceIdx == u) edge2.targetIdx else edge2.sourceIdx;
                    if (v2 != NO_ELEM && scope.contains(v2) && labels[v2] == cand) cnt += 1;
                }
                if (cnt > bestCount || (cnt == bestCount && cand < bestLabel)) {
                    bestCount = cnt;
                    bestLabel = cand;
                }
            }
            if (bestCount > 0 && bestLabel != labels[u]) {
                labels[u] = bestLabel;
                changed = true;
            }
        }
        iter += 1;
        if (!changed) break;
    }

    // Compute Newman-Girvan modularity Q
    let totalEdges: f64 = 0.0;
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isEdge()) {
            totalEdges += 1.0;
        }
    }
    let q: f64 = 0.0;
    if (totalEdges > 0.0) {
        const twoM = 2.0 * totalEdges;
        for (u of nodes.items) {
            const ku = @as(f64, @floatFromInt(store.nodeDegree(u, false)));
            for (v of nodes.items) {
                if (labels[u] != labels[v]) continue;
                const kv = @as(f64, @floatFromInt(store.nodeDegree(v, false)));
                const aij: f64 = if (areNeighbors(store, scope, u, v)) 1.0 else 0.0;
                q += aij - (ku * kv) / twoM;
            }
        }
        q /= twoM;
    }

    return CommunityResult{ labels: labels, modularity: q, iterations: iter };
}

// ---------------------------------------------------------------------------
// 5. Graph Metric Measures: Eccentricity, Diameter, Radius, Center, Periphery
// ---------------------------------------------------------------------------

pub struct GraphMetricsResult {
    pub diameter: f64 = 0.0,
    pub radius: f64 = 0.0,
    pub center: Collection = Collection.empty(),
    pub periphery: Collection = Collection.empty(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.center.deinit(allocator);
        _.periphery.deinit(allocator);
    }
}

pub fn computeGraphMetrics(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, directed: bool): !GraphMetricsResult {
    let res = GraphMetricsResult{};
    errdefer res.deinit(allocator);

    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: directed });
    defer fw.deinit(allocator);

    const n = fw.numNodes;
    if (n == 0) return res;

    let ecc = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(ecc); } }

    let diam: f64 = 0.0;
    let rad: f64 = std.math.inf(f64);

    let i: usize = 0;
    while (i < n) {
        let maxD: f64 = 0.0;
        let j: usize = 0;
        while (j < n) {
            const d = fw.distMatrix[i * n + j];
            if (!std.math.isInf(d) && d > maxD) maxD = d;
            j += 1;
        }
        ecc[i] = maxD;
        if (maxD > diam) diam = maxD;
        if (maxD < rad) rad = maxD;
        i += 1;
    }

    res.diameter = diam;
    res.radius = if (std.math.isInf(rad)) 0.0 else rad;

    i = 0;
    while (i < n) {
        if (absF64(ecc[i] - res.radius) < 1e-9) {
            * = try res.center.addIndex(allocator, fw.nodeIndices[i]);
        }
        if (absF64(ecc[i] - res.diameter) < 1e-9) {
            * = try res.periphery.addIndex(allocator, fw.nodeIndices[i]);
        }
        i += 1;
    }
    return res;
}

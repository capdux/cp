// Cytoscape Structural Graph Predicates & Path Metrics:
// Eulerian Circuit/Trail Check, Regularity Check, Dirac/Ore Hamiltonian Sufficiency,
// Path Length Evaluator, K-Core Subgraph Extractor, and Node Eccentricity Map
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { components as findComponents } from "./collectionTraversing.cp";
import { defaultEdgeWeight, floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";
import { kCoreDecomposition } from "./algorithmsFlowMatch.cp";

pub enum EulerianKind {
    None,
    Trail,   // exactly 2 odd-degree vertices (or in/out differ by 1)
    Circuit, // all vertices even degree (or indegree == outdegree)
}

/// Classify whether a graph has an Eulerian Circuit, Eulerian Trail, or neither.
pub fn checkEulerian(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, directed: bool): !EulerianKind {
    let comps = try findComponents(allocator, store, scope);
    defer {
        let i: usize = 0;
        while (i < comps.items.len) {
            comps.items[i].deinit(allocator);
            i += 1;
        }
        comps.deinit(allocator);
    }

    // At most one component may contain edges
    let nonTrivialComps: usize = 0;
    for (c of comps.items) {
        let hasEdges = false;
        for (idx of c.ids.items) {
            if (idx < store.elements.items.len && store.elements.items[idx].isEdge()) {
                hasEdges = true;
                break;
            }
        }
        if (hasEdges) nonTrivialComps += 1;
    }
    if (nonTrivialComps > 1) return EulerianKind.None;

    if (!directed) {
        let oddCount: usize = 0;
        for (idx of scope.ids.items) {
            if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
                if (store.nodeDegree(idx, false) % 2 == 1) oddCount += 1;
            }
        }
        if (oddCount == 0) return EulerianKind.Circuit;
        if (oddCount == 2) return EulerianKind.Trail;
        return EulerianKind.None;
    } else {
        let startCandidates: usize = 0;
        let endCandidates: usize = 0;
        for (idx of scope.ids.items) {
            if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
                const ind = store.nodeIndegree(idx, false);
                const outd = store.nodeOutdegree(idx, false);
                if (outd == ind + 1) {
                    startCandidates += 1;
                } else if (ind == outd + 1) {
                    endCandidates += 1;
                } else if (ind != outd) {
                    return EulerianKind.None;
                }
            }
        }
        if (startCandidates == 0 && endCandidates == 0) return EulerianKind.Circuit;
        if (startCandidates == 1 && endCandidates == 1) return EulerianKind.Trail;
        return EulerianKind.None;
    }
}

/// Check whether every node in `scope` has the same degree k (returns k if regular, null otherwise).
pub fn regularDegree(store: *const GraphStore, scope: *const Collection): usize? {
    let expected: usize? = null;
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        const d = store.nodeDegree(idx, false);
        if (exp := expected) {
            if (d != exp) return null;
        } else {
            expected = d;
        }
    }
    return expected;
}

/// Dirac's Theorem sufficient condition for a Hamiltonian cycle: |V| >= 3 and min degree >= |V| / 2.
pub fn satisfiesDiracHamiltonian(store: *const GraphStore, scope: *const Collection): bool {
    let v: usize = 0;
    let minDeg: usize = std.math.maxInt(usize);
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        v += 1;
        const d = store.nodeDegree(idx, false);
        if (d < minDeg) minDeg = d;
    }
    if (v < 3) return false;
    return minDeg * 2 >= v;
}

/// Extract the induced k-core subgraph (all nodes with core number >= k and edges between them).
pub fn extractKCoreSubgraph(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, k: usize): !Collection {
    let res = try kCoreDecomposition(allocator, store, scope);
    defer res.deinit(allocator);

    let sub = Collection.empty();
    errdefer sub.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            if (res.coreOf(idx) >= k) {
                * = try sub.addIndex(allocator, idx);
            }
        }
    }
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isEdge()) {
            const e = &store.elements.items[idx];
            if (sub.contains(e.sourceIdx) && sub.contains(e.targetIdx)) {
                * = try sub.addIndex(allocator, idx);
            }
        }
    }
    return sub;
}

/// Compute eccentricity for every node in `scope` (indexed by element index).
pub fn nodeEccentricities(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, directed: bool): ![]f64 {
    const total = store.elements.items.len;
    let ecc = try unsafe { allocator.alloc(f64, total) };
    errdefer { unsafe { allocator.free(ecc); } }
    @memset(ecc, 0.0);

    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: directed });
    defer fw.deinit(allocator);

    const n = fw.numNodes;
    let i: usize = 0;
    while (i < n) {
        let maxD: f64 = 0.0;
        let j: usize = 0;
        while (j < n) {
            const d = fw.distMatrix[i * n + j];
            if (!std.math.isInf(d) && d > maxD) maxD = d;
            j += 1;
        }
        ecc[fw.nodeIds[i]] = maxD;
        i += 1;
    }
    return ecc;
}

/// Compute total weight of a sequence of node indices along edges in `scope`.
pub fn pathTotalWeight(store: *const GraphStore, scope: *const Collection, nodePath: []const usize, directed: bool): f64 {
    if (nodePath.len < 2) return 0.0;
    let total: f64 = 0.0;
    let i: usize = 0;
    while (i + 1 < nodePath.len) {
        const u = nodePath[i];
        const v = nodePath[i + 1];
        let bestW: f64 = std.math.inf(f64);
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const e = &store.elements.items[eIdx];
            if (e.removed || !scope.contains(eIdx)) continue;
            const ok = if (directed) (e.sourceIdx == u && e.targetIdx == v)
                else ((e.sourceIdx == u && e.targetIdx == v) || (e.sourceIdx == v && e.targetIdx == u));
            if (ok) {
                const w = defaultEdgeWeight(store, eIdx);
                if (w < bestW) bestW = w;
            }
        }
        if (std.math.isInf(bestW)) return std.math.inf(f64);
        total += bestW;
        i += 1;
    }
    return total;
}

/// Count the number of distinct shortest paths from `srcIdx` to `tgtIdx` (unweighted BFS DP).
pub fn countShortestPaths(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    directed: bool,
): !u64 {
    const n = store.elements.items.len;
    if (srcIdx >= n || tgtIdx >= n || !scope.contains(srcIdx) || !scope.contains(tgtIdx)) return 0;
    if (srcIdx == tgtIdx) return 1;

    let distArr = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(distArr); } }
    @memset(distArr, NO_ELEM);

    let ways = try unsafe { allocator.alloc(u64, n) };
    defer { unsafe { allocator.free(ways); } }
    @memset(ways, 0);

    let queue = ManagedVec<usize>.init(allocator);

    distArr[srcIdx] = 0;
    ways[srcIdx] = 1;
    try queue.push(srcIdx);

    let head: usize = 0;
    while (head < queue.items.len) {
        const u = queue.items[head];
        head += 1;
        if (distArr[tgtIdx] != NO_ELEM && distArr[u] >= distArr[tgtIdx]) continue;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const e = &store.elements.items[eIdx];
            if (e.removed || !scope.contains(eIdx) || e.isLoop()) continue;
            if (directed && e.sourceIdx != u) continue;
            const v = if (e.sourceIdx == u) e.targetIdx else e.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v)) continue;

            if (distArr[v] == NO_ELEM) {
                distArr[v] = distArr[u] + 1;
                ways[v] = ways[u];
                try queue.push(v);
            } else if (distArr[v] == distArr[u] + 1) {
                ways[v] += ways[u];
            }
        }
    }
    return ways[tgtIdx];
}

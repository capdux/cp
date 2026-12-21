// Cytoscape Additional Shortest Path & Reachability Algorithms:
// Johnson's All-Pairs Shortest Paths (sparse graphs with negative edge weights),
// Reachability Matrix (Transitive Closure), Shortest-Path Counting, and Path Bottleneck (Widest Path)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { IndexedMinHeap } from "./heap.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";

// ---------------------------------------------------------------------------
// 1. Johnson's All-Pairs Shortest Paths (O(V E log V), supports negative weights)
// ---------------------------------------------------------------------------

pub struct JohnsonResult {
    pub hasNegativeCycle: bool = false,
    pub nodeIds: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub distMatrix: []f64 = &.{},
    pub numNodes: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.distMatrix.len > 0) unsafe { allocator.free(_.distMatrix); }
    }

    pub fn distance(fromElemIdx: usize, toElemIdx: usize): f64 {
        if (fromElemIdx >= _.elemToDense.len || toElemIdx >= _.elemToDense.len) return std.math.inf(f64);
        const u = _.elemToDense[fromElemIdx];
        const v = _.elemToDense[toElemIdx];
        if (u == NO_ELEM || v == NO_ELEM) return std.math.inf(f64);
        return _.distMatrix[u * _.numNodes + v];
    }
}

struct DirectedWEdge {
    u: usize,
    v: usize,
    w: f64,
}

pub fn johnsonAllPairs(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !JohnsonResult {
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

    let distMatrix = try unsafe { allocator.alloc(f64, n * n) };
    errdefer { unsafe { allocator.free(distMatrix); } }
    @memset(distMatrix, std.math.inf(f64));
    if (n == 0) {
        return JohnsonResult{ nodeIds: nodeIds, elemToDense: elemToDense, distMatrix: distMatrix, numNodes: 0 };
    }

    let edges = ManagedVec<DirectedWEdge>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;
        const w = defaultEdgeWeight(store, idx);
        try edges.push(DirectedWEdge{ u: u, v: v, w: w });
        if (!directed && u != v) {
            try edges.push(DirectedWEdge{ u: v, v: u, w: w });
        }
    }

    // Step 1: Bellman-Ford from virtual super-source with 0-weight edge to every vertex
    let h = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(h); } }
    @memset(h, 0.0);

    let iter: usize = 0;
    while (iter < n) {
        let updated = false;
        for (de of edges.items) {
            if (h[de.u] + de.w < h[de.v] - 1e-12) {
                h[de.v] = h[de.u] + de.w;
                updated = true;
            }
        }
        if (!updated) break;
        iter += 1;
    }

    // Negative cycle check
    for (de of edges.items) {
        if (h[de.u] + de.w < h[de.v] - 1e-12) {
            return JohnsonResult{
                hasNegativeCycle: true,
                nodeIds: nodeIds,
                elemToDense: elemToDense,
                distMatrix: distMatrix,
                numNodes: n,
            };
        }
    }

    // Build reweighted adjacency list (all weights >= 0)
    let adj = try unsafe { allocator.alloc(std.ArrayListUnmanaged(DirectedWEdge), n) };
    defer {
        let k: usize = 0;
        while (k < n) {
            adj[k].deinit(allocator);
            k += 1;
        }
        unsafe { allocator.free(adj); }
    }
    let k: usize = 0;
    while (k < n) {
        adj[k] = std.ArrayListUnmanaged(DirectedWEdge).empty;
        k += 1;
    }
    for (de of edges.items) {
        const rw = @max(de.w + h[de.u] - h[de.v], 0.0);
        try adj[de.u].append(allocator, DirectedWEdge{ u: de.u, v: de.v, w: rw });
    }

    // Step 2: Run Dijkstra from each vertex on reweighted graph
    let pq = try IndexedMinHeap.init(allocator, n);
    defer pq.deinit(allocator);
    let dRow = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(dRow); } }

    let s: usize = 0;
    while (s < n) {
        @memset(dRow, std.math.inf(f64));
        dRow[s] = 0.0;
        pq.pushOrUpdate(s, 0.0);

        while (item := pq.pop()) {
            const u = item.id;
            if (item.priority > dRow[u]) continue;
            for (ae of adj[u].items) {
                const alt = dRow[u] + ae.w;
                if (alt < dRow[ae.v]) {
                    dRow[ae.v] = alt;
                    pq.decreaseKey(ae.v, alt);
                }
            }
        }

        let t: usize = 0;
        while (t < n) {
            if (!std.math.isInf(dRow[t])) {
                distMatrix[s * n + t] = dRow[t] - h[s] + h[t];
            }
            t += 1;
        }
        s += 1;
    }

    return JohnsonResult{
        hasNegativeCycle: false,
        nodeIds: nodeIds,
        elemToDense: elemToDense,
        distMatrix: distMatrix,
        numNodes: n,
    };
}

// ---------------------------------------------------------------------------
// 2. Widest Path (Maximum Bottleneck Capacity Path)
// ---------------------------------------------------------------------------

pub struct WidestPathResult {
    pub found: bool = false,
    pub bottleneckCapacity: f64 = 0.0,
    pub pathNodes: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pathNodes.deinit(allocator);
    }
}

/// Find the path from `srcIdx` to `tgtIdx` maximizing the minimum edge weight (capacity) along the path.
pub fn widestPath(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    directed: bool,
): !WidestPathResult {
    const n = store.elements.items.len;
    let res = WidestPathResult{};
    errdefer res.deinit(allocator);
    if (srcIdx >= n || tgtIdx >= n || !scope.contains(srcIdx) || !scope.contains(tgtIdx)) return res;

    let bestCap = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(bestCap); } }
    let prev = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prev); } }
    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(bestCap, 0.0);
    @memset(prev, NO_ELEM);
    @memset(visited, false);

    // Use IndexedMinHeap with negated capacity to extract max-capacity vertex
    let pq = try IndexedMinHeap.init(allocator, n);
    defer pq.deinit(allocator);

    bestCap[srcIdx] = std.math.inf(f64);
    pq.pushOrUpdate(srcIdx, -std.math.inf(f64));

    while (item := pq.pop()) {
        const u = item.id;
        if (visited[u]) continue;
        visited[u] = true;
        if (u == tgtIdx) break;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            if (directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v) || visited[v]) continue;

            const cap = @max(defaultEdgeWeight(store, eIdx), 0.0);
            const cand = @min(bestCap[u], cap);
            if (cand > bestCap[v]) {
                bestCap[v] = cand;
                prev[v] = u;
                pq.pushOrUpdate(v, -cand);
            }
        }
    }

    if (bestCap[tgtIdx] > 0.0) {
        res.found = true;
        res.bottleneckCapacity = if (srcIdx == tgtIdx) 0.0 else bestCap[tgtIdx];
        let rev = ManagedVec<usize>.init(allocator);
        let cur = tgtIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard <= n) {
            try rev.push(cur);
            if (cur == srcIdx) break;
            cur = prev[cur];
            guard += 1;
        }
        let i = rev.items.len;
        while (i > 0) {
            i -= 1;
            try res.pathNodes.append(allocator, rev.items[i]);
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// 3. Boolean Reachability Matrix (Transitive Closure)
// ---------------------------------------------------------------------------

pub struct ReachabilityMatrix {
    pub nodeIds: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub bits: []bool = &.{},
    pub n: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.bits.len > 0) unsafe { allocator.free(_.bits); }
    }

    pub fn canReach(fromElemIdx: usize, toElemIdx: usize): bool {
        if (fromElemIdx >= _.elemToDense.len || toElemIdx >= _.elemToDense.len) return false;
        const u = _.elemToDense[fromElemIdx];
        const v = _.elemToDense[toElemIdx];
        if (u == NO_ELEM || v == NO_ELEM) return false;
        return _.bits[u * _.n + v];
    }
}

pub fn computeReachabilityMatrix(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !ReachabilityMatrix {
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

    let bits = try unsafe { allocator.alloc(bool, n * n) };
    @memset(bits, false);
    let i: usize = 0;
    while (i < n) {
        bits[i * n + i] = true;
        i += 1;
    }

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;
        bits[u * n + v] = true;
        if (!directed) bits[v * n + u] = true;
    }

    // Warshall's transitive closure
    let k: usize = 0;
    while (k < n) {
        let a: usize = 0;
        while (a < n) {
            if (bits[a * n + k]) {
                let b: usize = 0;
                while (b < n) {
                    if (bits[k * n + b]) bits[a * n + b] = true;
                    b += 1;
                }
            }
            a += 1;
        }
        k += 1;
    }

    return ReachabilityMatrix{
        nodeIds: nodeIds,
        elemToDense: elemToDense,
        bits: bits,
        n: n,
    };
}

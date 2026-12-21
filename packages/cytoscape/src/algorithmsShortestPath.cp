// Cytoscape Shortest Path Algorithms: Dijkstra, A*, Bellman-Ford, and Floyd-Warshall
// Ported from cytoscape/src/collection/algorithms/{dijkstra.mjs, a-star.mjs, bellman-ford.mjs, floyd-warshall.mjs}
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { IndexedMinHeap } from "./heap.cp";
import { dist } from "./math.cp";
import { absF64 } from "./util.cp";

pub type EdgeWeightFn = *const fn (store: *const GraphStore, edgeIdx: usize): f64;
pub type HeuristicFn = *const fn (store: *const GraphStore, nodeIdx: usize, goalIdx: usize): f64;

/// Default edge weight reader: reads `data("weight")` if numeric, otherwise 1.0.
pub fn defaultEdgeWeight(store: *const GraphStore, edgeIdx: usize): f64 {
    if (edgeIdx >= store.elements.items.len) return 1.0;
    if (w := store.elements.items[edgeIdx].data.getFloat("weight")) {
        return w;
    }
    return 1.0;
}

/// Default Euclidean heuristic between node positions for A*.
pub fn euclideanHeuristic(store: *const GraphStore, nodeIdx: usize, goalIdx: usize): f64 {
    const a = store.elements.items[nodeIdx].position;
    const b = store.elements.items[goalIdx].position;
    return dist(a.x, a.y, b.x, b.y);
}

/// Manhattan heuristic between node positions for A*.
pub fn manhattanHeuristic(store: *const GraphStore, nodeIdx: usize, goalIdx: usize): f64 {
    const a = store.elements.items[nodeIdx].position;
    const b = store.elements.items[goalIdx].position;
    return absF64(a.x - b.x) + absF64(a.y - b.y);
}

// ---------------------------------------------------------------------------
// 1. Dijkstra Single-Source Shortest Path (O((V + E) log V) with IndexedMinHeap)
// ---------------------------------------------------------------------------

pub struct DijkstraOptions {
    pub directed: bool = false,
    pub weightFn: EdgeWeightFn = defaultEdgeWeight,
}

pub struct DijkstraResult {
    pub rootIdx: usize = NO_ELEM,
    pub distances: []f64 = &.{},
    pub prevNode: []usize = &.{},
    pub prevEdge: []usize = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.distances.len > 0) unsafe { allocator.free(_.distances); }
        if (_.prevNode.len > 0) unsafe { allocator.free(_.prevNode); }
        if (_.prevEdge.len > 0) unsafe { allocator.free(_.prevEdge); }
    }

    pub fn distanceTo(nodeIdx: usize): f64 {
        if (nodeIdx >= _.distances.len) return std.math.inf(f64);
        return _.distances[nodeIdx];
    }

    pub fn pathTo(allocator: std.mem.Allocator, targetIdx: usize): !Collection {
        if (targetIdx >= _.distances.len || std.math.isInf(_.distances[targetIdx])) {
            return Collection.empty();
        }
        let rev = ManagedVec<usize>.init(allocator);
        let cur = targetIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard < _.distances.len) {
            try rev.push(cur);
            if (cur == _.rootIdx) break;
            const pe = _.prevEdge[cur];
            if (pe != NO_ELEM) try rev.push(pe);
            cur = _.prevNode[cur];
            guard += 1;
        }
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        let i = rev.items.len;
        while (i > 0) {
            i -= 1;
            * = try out.addIndex(allocator, rev.items[i]);
        }
        return out;
    }
}

pub fn dijkstra(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    opts: DijkstraOptions,
): !DijkstraResult {
    const n = store.elements.items.len;
    let distances = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(distances); } }
    let prevNode = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(prevNode); } }
    let prevEdge = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(prevEdge); } }

    @memset(distances, std.math.inf(f64));
    @memset(prevNode, NO_ELEM);
    @memset(prevEdge, NO_ELEM);

    let res = DijkstraResult{
        rootIdx: rootIdx,
        distances: distances,
        prevNode: prevNode,
        prevEdge: prevEdge,
    };

    if (rootIdx >= n || store.elements.items[rootIdx].removed || !scope.contains(rootIdx)) {
        return res;
    }

    let pq = try IndexedMinHeap.init(allocator, n);
    defer pq.deinit(allocator);

    distances[rootIdx] = 0.0;
    pq.pushOrUpdate(rootIdx, 0.0);

    while (item := pq.pop()) {
        const u = item.id;
        const dU = item.priority;
        if (dU > distances[u]) continue;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (opts.directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || store.elements.items[v].removed || !scope.contains(v)) continue;

            const w = opts.weightFn(store, eIdx);
            const alt = dU + (if (w < 0.0) 0.0 else w);
            if (alt < distances[v]) {
                distances[v] = alt;
                prevNode[v] = u;
                prevEdge[v] = eIdx;
                pq.decreaseKey(v, alt);
            }
        }
    }

    return res;
}

// ---------------------------------------------------------------------------
// 2. A* Heuristic Search (ported from cytoscape/src/collection/algorithms/a-star.mjs)
// ---------------------------------------------------------------------------

pub struct AStarOptions {
    pub directed: bool = false,
    pub weightFn: EdgeWeightFn = defaultEdgeWeight,
    pub heuristicFn: HeuristicFn = euclideanHeuristic,
}

pub struct AStarResult {
    pub found: bool = false,
    pub distance: f64 = std.math.inf(f64),
    pub path: Collection = Collection.empty(),
    pub steps: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.path.deinit(allocator);
    }
}

pub fn aStar(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    goalIdx: usize,
    opts: AStarOptions,
): !AStarResult {
    const n = store.elements.items.len;
    let res = AStarResult{};
    errdefer res.deinit(allocator);

    if (rootIdx >= n || goalIdx >= n || !scope.contains(rootIdx) || !scope.contains(goalIdx)) {
        return res;
    }
    if (rootIdx == goalIdx) {
        res.found = true;
        res.distance = 0.0;
        * = try res.path.addIndex(allocator, rootIdx);
        return res;
    }

    let gScore = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(gScore); } }
    @memset(gScore, std.math.inf(f64));

    let closed = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(closed); } }
    @memset(closed, false);

    let prevNode = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prevNode); } }
    @memset(prevNode, NO_ELEM);

    let prevEdge = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prevEdge); } }
    @memset(prevEdge, NO_ELEM);

    let openSet = try IndexedMinHeap.init(allocator, n);
    defer openSet.deinit(allocator);

    gScore[rootIdx] = 0.0;
    openSet.pushOrUpdate(rootIdx, opts.heuristicFn(store, rootIdx, goalIdx));

    while (item := openSet.pop()) {
        const cur = item.id;
        res.steps += 1;
        if (cur == goalIdx) {
            res.found = true;
            res.distance = gScore[goalIdx];
            // Reconstruct path
            let rev = ManagedVec<usize>.init(allocator);
            let p = goalIdx;
            let guard: usize = 0;
            while (p != NO_ELEM && guard < n) {
                try rev.push(p);
                if (p == rootIdx) break;
                const pe = prevEdge[p];
                if (pe != NO_ELEM) try rev.push(pe);
                p = prevNode[p];
                guard += 1;
            }
            let i = rev.items.len;
            while (i > 0) {
                i -= 1;
                * = try res.path.addIndex(allocator, rev.items[i]);
            }
            return res;
        }

        closed[cur] = true;
        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (opts.directed && edge.sourceIdx != cur) continue;
            const nxt = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
            if (nxt == NO_ELEM || store.elements.items[nxt].removed || !scope.contains(nxt) || closed[nxt]) continue;

            const tentativeG = gScore[cur] + opts.weightFn(store, eIdx);
            if (tentativeG < gScore[nxt]) {
                prevNode[nxt] = cur;
                prevEdge[nxt] = eIdx;
                gScore[nxt] = tentativeG;
                const f = tentativeG + opts.heuristicFn(store, nxt, goalIdx);
                openSet.pushOrUpdate(nxt, f);
            }
        }
    }

    return res;
}

// ---------------------------------------------------------------------------
// 3. Bellman-Ford Shortest Paths with Negative Weights & Negative Cycle Detection
// ---------------------------------------------------------------------------

pub struct BellmanFordOptions {
    pub directed: bool = false,
    pub weightFn: EdgeWeightFn = defaultEdgeWeight,
}

pub struct BellmanFordResult {
    pub rootIdx: usize = NO_ELEM,
    pub hasNegativeWeightCycle: bool = false,
    pub distances: []f64 = &.{},
    pub prevNode: []usize = &.{},
    pub prevEdge: []usize = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.distances.len > 0) unsafe { allocator.free(_.distances); }
        if (_.prevNode.len > 0) unsafe { allocator.free(_.prevNode); }
        if (_.prevEdge.len > 0) unsafe { allocator.free(_.prevEdge); }
    }

    pub fn distanceTo(nodeIdx: usize): f64 {
        if (nodeIdx >= _.distances.len) return std.math.inf(f64);
        return _.distances[nodeIdx];
    }

    pub fn pathTo(allocator: std.mem.Allocator, targetIdx: usize): !Collection {
        if (_.hasNegativeWeightCycle || targetIdx >= _.distances.len || std.math.isInf(_.distances[targetIdx])) {
            return Collection.empty();
        }
        let rev = ManagedVec<usize>.init(allocator);
        let cur = targetIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard < _.distances.len) {
            try rev.push(cur);
            if (cur == _.rootIdx) break;
            const pe = _.prevEdge[cur];
            if (pe != NO_ELEM) try rev.push(pe);
            cur = _.prevNode[cur];
            guard += 1;
        }
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        let i = rev.items.len;
        while (i > 0) {
            i -= 1;
            * = try out.addIndex(allocator, rev.items[i]);
        }
        return out;
    }
}

pub fn bellmanFord(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    opts: BellmanFordOptions,
): !BellmanFordResult {
    const n = store.elements.items.len;
    let distances = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(distances); } }
    let prevNode = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(prevNode); } }
    let prevEdge = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(prevEdge); } }

    @memset(distances, std.math.inf(f64));
    @memset(prevNode, NO_ELEM);
    @memset(prevEdge, NO_ELEM);

    let res = BellmanFordResult{
        rootIdx: rootIdx,
        hasNegativeWeightCycle: false,
        distances: distances,
        prevNode: prevNode,
        prevEdge: prevEdge,
    };

    if (rootIdx >= n || !scope.contains(rootIdx)) return res;

    let edgeList = ManagedVec<usize>.init(allocator);
    let nodeCount: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            nodeCount += 1;
        } else {
            try edgeList.push(idx);
        }
    }

    distances[rootIdx] = 0.0;

    let iter: usize = 1;
    while (iter < nodeCount) {
        let updated = false;
        for (eIdx of edgeList.items) {
            const edge = &store.elements.items[eIdx];
            const u = edge.sourceIdx;
            const v = edge.targetIdx;
            if (u == NO_ELEM || v == NO_ELEM) continue;
            const w = opts.weightFn(store, eIdx);

            if (!std.math.isInf(distances[u]) && distances[u] + w < distances[v]) {
                distances[v] = distances[u] + w;
                prevNode[v] = u;
                prevEdge[v] = eIdx;
                updated = true;
            }
            if (!opts.directed && !std.math.isInf(distances[v]) && distances[v] + w < distances[u]) {
                distances[u] = distances[v] + w;
                prevNode[u] = v;
                prevEdge[u] = eIdx;
                updated = true;
            }
        }
        if (!updated) break;
        iter += 1;
    }

    // Negative weight cycle check
    for (eIdx of edgeList.items) {
        const edge = &store.elements.items[eIdx];
        const u = edge.sourceIdx;
        const v = edge.targetIdx;
        if (u == NO_ELEM || v == NO_ELEM) continue;
        const w = opts.weightFn(store, eIdx);
        if (!std.math.isInf(distances[u]) && distances[u] + w < distances[v] - 1e-12) {
            res.hasNegativeWeightCycle = true;
            break;
        }
        if (!opts.directed && !std.math.isInf(distances[v]) && distances[v] + w < distances[u] - 1e-12) {
            res.hasNegativeWeightCycle = true;
            break;
        }
    }

    return res;
}

// ---------------------------------------------------------------------------
// 4. Floyd-Warshall All-Pairs Shortest Paths (O(V^3))
// ---------------------------------------------------------------------------

pub struct FloydWarshallOptions {
    pub directed: bool = false,
    pub weightFn: EdgeWeightFn = defaultEdgeWeight,
}

pub struct FloydWarshallResult {
    pub nodeIndices: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub distMatrix: []f64 = &.{},
    pub nextNode: []usize = &.{},
    pub nextEdge: []usize = &.{},
    pub numNodes: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIndices.len > 0) unsafe { allocator.free(_.nodeIndices); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.distMatrix.len > 0) unsafe { allocator.free(_.distMatrix); }
        if (_.nextNode.len > 0) unsafe { allocator.free(_.nextNode); }
        if (_.nextEdge.len > 0) unsafe { allocator.free(_.nextEdge); }
    }

    pub fn distance(fromElemIdx: usize, toElemIdx: usize): f64 {
        if (fromElemIdx >= _.elemToDense.len || toElemIdx >= _.elemToDense.len) return std.math.inf(f64);
        const u = _.elemToDense[fromElemIdx];
        const v = _.elemToDense[toElemIdx];
        if (u == NO_ELEM || v == NO_ELEM) return std.math.inf(f64);
        return _.distMatrix[u * _.numNodes + v];
    }

    pub fn path(allocator: std.mem.Allocator, fromElemIdx: usize, toElemIdx: usize): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        if (fromElemIdx >= _.elemToDense.len || toElemIdx >= _.elemToDense.len) return out;
        const u = _.elemToDense[fromElemIdx];
        const v = _.elemToDense[toElemIdx];
        if (u == NO_ELEM || v == NO_ELEM) return out;
        if (std.math.isInf(_.distMatrix[u * _.numNodes + v])) return out;

        let cur = u;
        * = try out.addIndex(allocator, _.nodeIndices[cur]);
        let guard: usize = 0;
        while (cur != v && guard < _.numNodes) {
            const nxt = _.nextNode[cur * _.numNodes + v];
            if (nxt == NO_ELEM) break;
            const eIdx = _.nextEdge[cur * _.numNodes + nxt];
            if (eIdx != NO_ELEM) * = try out.addIndex(allocator, eIdx);
            * = try out.addIndex(allocator, _.nodeIndices[nxt]);
            cur = nxt;
            guard += 1;
        }
        return out;
    }

    /// Graph diameter (maximum finite shortest-path distance across all pairs).
    pub fn diameter(): f64 {
        let maxD: f64 = 0.0;
        for (d of _.distMatrix) {
            if (!std.math.isInf(d) && d > maxD) maxD = d;
        }
        return maxD;
    }
}

pub fn floydWarshall(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: FloydWarshallOptions,
): !FloydWarshallResult {
    const totalElems = store.elements.items.len;
    let elemToDense = try unsafe { allocator.alloc(usize, totalElems) };
    errdefer { unsafe { allocator.free(elemToDense); } }
    @memset(elemToDense, NO_ELEM);

    let nodesList = std.ArrayListUnmanaged(usize).empty;
    errdefer nodesList.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < totalElems && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            elemToDense[idx] = nodesList.items.len;
            try nodesList.append(allocator, idx);
        }
    }

    const n = nodesList.items.len;
    const nodeIndices = try nodesList.toOwnedSlice(allocator);
    errdefer { unsafe { allocator.free(nodeIndices); } }

    let distMatrix = try unsafe { allocator.alloc(f64, n * n) };
    errdefer { unsafe { allocator.free(distMatrix); } }
    let nextNode = try unsafe { allocator.alloc(usize, n * n) };
    errdefer { unsafe { allocator.free(nextNode); } }
    let nextEdge = try unsafe { allocator.alloc(usize, n * n) };
    errdefer { unsafe { allocator.free(nextEdge); } }

    @memset(distMatrix, std.math.inf(f64));
    @memset(nextNode, NO_ELEM);
    @memset(nextEdge, NO_ELEM);

    let i: usize = 0;
    while (i < n) {
        distMatrix[i * n + i] = 0.0;
        nextNode[i * n + i] = i;
        i += 1;
    }

    for (idx of scope.ids.items) {
        if (idx >= totalElems || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const edge = &store.elements.items[idx];
        if (edge.sourceIdx == NO_ELEM || edge.targetIdx == NO_ELEM) continue;
        const u = elemToDense[edge.sourceIdx];
        const v = elemToDense[edge.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM) continue;
        const w = opts.weightFn(store, idx);
        if (w < distMatrix[u * n + v]) {
            distMatrix[u * n + v] = w;
            nextNode[u * n + v] = v;
            nextEdge[u * n + v] = idx;
        }
        if (!opts.directed && w < distMatrix[v * n + u]) {
            distMatrix[v * n + u] = w;
            nextNode[v * n + u] = u;
            nextEdge[v * n + u] = idx;
        }
    }

    let k: usize = 0;
    while (k < n) {
        let a: usize = 0;
        while (a < n) {
            const dak = distMatrix[a * n + k];
            if (!std.math.isInf(dak)) {
                let b: usize = 0;
                while (b < n) {
                    const dkb = distMatrix[k * n + b];
                    if (!std.math.isInf(dkb)) {
                        const cand = dak + dkb;
                        if (cand < distMatrix[a * n + b]) {
                            distMatrix[a * n + b] = cand;
                            nextNode[a * n + b] = nextNode[a * n + k];
                        }
                    }
                    b += 1;
                }
            }
            a += 1;
        }
        k += 1;
    }

    return FloydWarshallResult{
        nodeIndices: nodeIndices,
        elemToDense: elemToDense,
        distMatrix: distMatrix,
        nextNode: nextNode,
        nextEdge: nextEdge,
        numNodes: n,
    };
}

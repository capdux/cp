// Cytoscape Combinatorial Optimization & Ordering Algorithms:
// Minimum Vertex Cover (2-Approx), Greedy Maximal Independent Set, Reverse Cuthill-McKee Bandwidth Reduction,
// Metric Steiner Tree 2-Approximation, and 2-Opt Traveling Salesperson Heuristic
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, dist } from "./math.cp";
import { IndexedKey, sortIndexedKeysAsc, DisjointSet } from "./util.cp";
import { floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";

/// 2-Approximation Minimum Vertex Cover (maximal matching endpoints).
pub fn vertexCoverApprox(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !Collection {
    let cover = Collection.empty();
    errdefer cover.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        if (!scope.contains(e.sourceIdx) || !scope.contains(e.targetIdx)) continue;
        if (!cover.contains(e.sourceIdx) && !cover.contains(e.targetIdx)) {
            * = try cover.addIndex(allocator, e.sourceIdx);
            * = try cover.addIndex(allocator, e.targetIdx);
        }
    }
    return cover;
}

/// Greedy Minimum-Degree Maximal Independent Set.
pub fn maximalIndependentSet(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !Collection {
    const n = store.elements.items.len;
    let mis = Collection.empty();
    errdefer mis.deinit(allocator);

    let ordered = std.ArrayListUnmanaged(IndexedKey).empty;
    defer ordered.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try ordered.append(allocator, IndexedKey{
                index: idx,
                key: @as(f64, @floatFromInt(store.nodeDegree(idx, false))),
            });
        }
    }
    sortIndexedKeysAsc(ordered.items);

    let blocked = try allocator.alloc(bool, n);
    defer allocator.free(blocked);
    @memset(blocked, false);

    for (item of ordered.items) {
        const u = item.index;
        if (blocked[u]) continue;
        * = try mis.addIndex(allocator, u);
        blocked[u] = true;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v)) blocked[v] = true;
        }
    }
    return mis;
}

/// Reverse Cuthill-McKee (RCM) node ordering for sparse adjacency matrix bandwidth reduction.
pub fn reverseCuthillMcKee(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !std.ArrayListUnmanaged(usize) {
    const n = store.elements.items.len;
    let order = std.ArrayListUnmanaged(usize).empty;
    errdefer order.deinit(allocator);

    let visited = try allocator.alloc(bool, n);
    defer allocator.free(visited);
    @memset(visited, false);

    let nodes = std.ArrayListUnmanaged(IndexedKey).empty;
    defer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.append(allocator, IndexedKey{
                index: idx,
                key: @as(f64, @floatFromInt(store.nodeDegree(idx, false))),
            });
        }
    }
    sortIndexedKeysAsc(nodes.items);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);
    let nbrs = std.ArrayListUnmanaged(IndexedKey).empty;
    defer nbrs.deinit(allocator);

    for (startItem of nodes.items) {
        const start = startItem.index;
        if (visited[start]) continue;
        visited[start] = true;
        queue.clearRetainingCapacity();
        try queue.append(allocator, start);

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            try order.append(allocator, u);

            nbrs.clearRetainingCapacity();
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v) && !visited[v]) {
                    visited[v] = true;
                    try nbrs.append(allocator, IndexedKey{
                        index: v,
                        key: @as(f64, @floatFromInt(store.nodeDegree(v, false))),
                    });
                }
            }
            sortIndexedKeysAsc(nbrs.items);
            for (nk of nbrs.items) {
                try queue.append(allocator, nk.index);
            }
        }
    }

    // Reverse the Cuthill-McKee ordering
    let left: usize = 0;
    let right: usize = order.items.len;
    while (left + 1 < right) {
        right -= 1;
        const tmp = order.items[left];
        order.items[left] = order.items[right];
        order.items[right] = tmp;
        left += 1;
    }
    return order;
}

/// 2-Approximation Steiner Tree connecting `terminals` within `scope` (via metric closure MST + shortest-path expansion).
pub struct SteinerTreeResult {
    pub subgraph: Collection = Collection.empty(),
    pub totalWeight: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.subgraph.deinit(allocator);
    }
}

struct MetricEdge {
    a: usize,
    b: usize,
    w: f64,
}

pub fn steinerTreeApprox(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    terminals: *const Collection,
): !SteinerTreeResult {
    let res = SteinerTreeResult{};
    errdefer res.deinit(allocator);

    let termList = std.ArrayListUnmanaged(usize).empty;
    defer termList.deinit(allocator);
    for (idx of terminals.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode() && scope.contains(idx)) {
            try termList.append(allocator, idx);
        }
    }
    const k = termList.items.len;
    if (k == 0) return res;
    if (k == 1) {
        * = try res.subgraph.addIndex(allocator, termList.items[0]);
        return res;
    }

    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: false });
    defer fw.deinit(allocator);

    let mEdges = std.ArrayListUnmanaged(MetricEdge).empty;
    defer mEdges.deinit(allocator);

    let i: usize = 0;
    while (i < k) {
        let j = i + 1;
        while (j < k) {
            const d = fw.distance(termList.items[i], termList.items[j]);
            if (!std.math.isInf(d)) {
                try mEdges.append(allocator, MetricEdge{ a: i, b: j, w: d });
            }
            j += 1;
        }
        i += 1;
    }

    // Sort metric edges ascending by weight
    i = 1;
    while (i < mEdges.items.len) {
        const cur = mEdges.items[i];
        let j = i;
        while (j > 0 && mEdges.items[j - 1].w > cur.w) {
            mEdges.items[j] = mEdges.items[j - 1];
            j -= 1;
        }
        mEdges.items[j] = cur;
        i += 1;
    }

    let dsu = try DisjointSet.init(allocator, k);
    defer dsu.deinit(allocator);

    for (me of mEdges.items) {
        if (dsu.unite(me.a, me.b)) {
            let p = try fw.path(allocator, termList.items[me.a], termList.items[me.b]);
            defer p.deinit(allocator);
            for (elemIdx of p.ids.items) {
                * = try res.subgraph.addIndex(allocator, elemIdx);
            }
            res.totalWeight += me.w;
        }
    }
    return res;
}

/// 2-Opt Euclidean Traveling Salesperson tour over node positions in `scope`.
pub struct TspResult {
    pub tour: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,
    pub totalDistance: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tour.deinit(allocator);
    }
}

pub fn tspTwoOpt(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection, maxPasses: usize): !TspResult {
    let res = TspResult{};
    errdefer res.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try res.tour.append(allocator, idx);
        }
    }
    const n = res.tour.items.len;
    if (n <= 2) {
        if (n == 2) {
            const p0 = store.elements.items[res.tour.items[0]].position;
            const p1 = store.elements.items[res.tour.items[1]].position;
            res.totalDistance = 2.0 * p0.distTo(p1);
        }
        return res;
    }

    let pass: usize = 0;
    while (pass < maxPasses) {
        let improved = false;
        let i: usize = 0;
        while (i + 2 < n) {
            let j = i + 2;
            while (j < n) {
                if (i == 0 && j == n - 1) {
                    j += 1;
                    continue;
                }
                const a = store.elements.items[res.tour.items[i]].position;
                const b = store.elements.items[res.tour.items[i + 1]].position;
                const c = store.elements.items[res.tour.items[j]].position;
                const d = store.elements.items[res.tour.items[(j + 1) % n]].position;
                if (a.distTo(c) + b.distTo(d) + 1e-9 < a.distTo(b) + c.distTo(d)) {
                    // Reverse segment [i+1 .. j]
                    let l = i + 1;
                    let r = j;
                    while (l < r) {
                        const tmp = res.tour.items[l];
                        res.tour.items[l] = res.tour.items[r];
                        res.tour.items[r] = tmp;
                        l += 1;
                        r -= 1;
                    }
                    improved = true;
                }
                j += 1;
            }
            i += 1;
        }
        pass += 1;
        if (!improved) break;
    }

    let total: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        const a = store.elements.items[res.tour.items[i]].position;
        const b = store.elements.items[res.tour.items[(i + 1) % n]].position;
        total += a.distTo(b);
        i += 1;
    }
    res.totalDistance = total;
    return res;
}

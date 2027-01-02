// Cytoscape Tree & DAG Algorithms:
// Tree Recognition, Tree Diameter & Center, DAG Longest/Critical Path, Transitive Closure & Reduction, Dominators
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { topologicalSort, hasCycle } from "./algorithmsBfsDfs.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { components as findComponents } from "./collectionTraversing.cp";

/// Check whether an undirected subgraph is a tree (connected, acyclic, |E| == |V| - 1).
pub fn isTree(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !bool {
    let v: usize = 0;
    let e: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) v += 1 else e += 1;
    }
    if (v == 0) return false;
    if (e + 1 != v) return false;
    if (try hasCycle(allocator, store, scope, false)) return false;
    let comps = try findComponents(allocator, store, scope);
    defer {
        let k: usize = 0;
        while (k < comps.items.len) {
            comps.items[k].deinit(allocator);
            k += 1;
        }
        comps.deinit();
    }
    return comps.items.len == 1;
}

/// Compute tree diameter path (double-BFS algorithm, O(V + E)).
pub struct TreeDiameterResult {
    pub endpointA: usize = NO_ELEM,
    pub endpointB: usize = NO_ELEM,
    pub length: usize = 0,
    pub centerNode: usize = NO_ELEM,
    pub path: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.path.deinit();
    }
}

fn farthestNodeBfs(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    start: usize,
    parentOut: []usize,
): !struct { node: usize, dist: usize } {
    const n = store.elements.items.len;
    let distArr = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(distArr); } }
    @memset(distArr, NO_ELEM);
    @memset(parentOut, NO_ELEM);

    let queue = ManagedVec<usize>.init(allocator);

    distArr[start] = 0;
    try queue.push(start);

    let bestNode = start;
    let bestDist: usize = 0;
    let head: usize = 0;
    while (head < queue.items.len) {
        const u = queue.items[head];
        head += 1;
        if (distArr[u] > bestDist) {
            bestDist = distArr[u];
            bestNode = u;
        }
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v) && distArr[v] == NO_ELEM) {
                distArr[v] = distArr[u] + 1;
                parentOut[v] = u;
                try queue.push(v);
            }
        }
    }
    return .{ node: bestNode, dist: bestDist };
}

pub fn treeDiameter(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !TreeDiameterResult {
    const n = store.elements.items.len;
    let res = TreeDiameterResult{ path: ManagedVec<usize>.init(allocator) };
    errdefer res.deinit(allocator);

    let firstNode: usize = NO_ELEM;
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            firstNode = idx;
            break;
        }
    }
    if (firstNode == NO_ELEM) return res;

    let parent = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(parent); } }

    const pass1 = try farthestNodeBfs(allocator, store, scope, firstNode, parent);
    const pass2 = try farthestNodeBfs(allocator, store, scope, pass1.node, parent);

    res.endpointA = pass1.node;
    res.endpointB = pass2.node;
    res.length = pass2.dist;

    let cur = pass2.node;
    let guard: usize = 0;
    while (cur != NO_ELEM && guard <= n) {
        try res.path.push(cur);
        if (cur == pass1.node) break;
        cur = parent[cur];
        guard += 1;
    }
    if (res.path.items.len > 0) {
        res.centerNode = res.path.items[res.path.items.len / 2];
    }
    return res;
}

// ---------------------------------------------------------------------------
// DAG Longest Path (Critical Path / PERT Analysis)
// ---------------------------------------------------------------------------

pub struct DagCriticalPathResult {
    pub isDag: bool = true,
    pub totalWeight: f64 = 0.0,
    pub path: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.path.deinit();
    }
}

pub fn dagLongestPath(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !DagCriticalPathResult {
    const n = store.elements.items.len;
    let res = DagCriticalPathResult{ path: ManagedVec<usize>.init(allocator) };
    errdefer res.deinit(allocator);

    let topo = try topologicalSort(allocator, store, scope);
    defer topo.deinit(allocator);
    if (topo.hasCycle) {
        res.isDag = false;
        return res;
    }

    let dp = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(dp); } }
    @memset(dp, 0.0);

    let prev = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prev); } }
    @memset(prev, NO_ELEM);

    let bestEnd: usize = NO_ELEM;
    let bestVal: f64 = -1.0;

    for (u of topo.order.items) {
        if (dp[u] > bestVal) {
            bestVal = dp[u];
            bestEnd = u;
        }
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != u) continue;
            const v = edge.targetIdx;
            if (v == NO_ELEM || !scope.contains(v)) continue;
            const cand = dp[u] + defaultEdgeWeight(store, eIdx);
            if (cand > dp[v]) {
                dp[v] = cand;
                prev[v] = u;
                if (cand > bestVal) {
                    bestVal = cand;
                    bestEnd = v;
                }
            }
        }
    }

    if (bestEnd != NO_ELEM) {
        res.totalWeight = bestVal;
        let rev = ManagedVec<usize>.init(allocator);
        let cur = bestEnd;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard <= n) {
            try rev.push(cur);
            cur = prev[cur];
            guard += 1;
        }
        let i = rev.items.len;
        while (i > 0) {
            i -= 1;
            try res.path.push(rev.items[i]);
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// DAG Transitive Reduction (identifies redundant shortcut edges)
// ---------------------------------------------------------------------------

pub fn dagRedundantEdges(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !Collection {
    const n = store.elements.items.len;
    let redundant = Collection.empty();
    errdefer redundant.deinit(allocator);

    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    let queue = ManagedVec<usize>.init(allocator);

    for (eIdx of scope.ids.items) {
        if (eIdx >= n || store.elements.items[eIdx].removed || !store.elements.items[eIdx].isEdge()) continue;
        const edge = &store.elements.items[eIdx];
        const u = edge.sourceIdx;
        const v = edge.targetIdx;
        if (u == NO_ELEM || v == NO_ELEM || u == v) continue;

        // BFS from u to v ignoring direct edge `eIdx`
        @memset(visited, false);
        queue.clearRetainingCapacity();
        visited[u] = true;
        try queue.push(u);

        let reachable = false;
        let head: usize = 0;
        while (head < queue.items.len && !reachable) {
            const cur = queue.items[head];
            head += 1;
            for (oeIdx of store.elements.items[cur].incidentEdges.items) {
                if (oeIdx == eIdx) continue;
                const oe = &store.elements.items[oeIdx];
                if (oe.removed || !scope.contains(oeIdx) || oe.sourceIdx != cur) continue;
                const nxt = oe.targetIdx;
                if (nxt == NO_ELEM || !scope.contains(nxt) || visited[nxt]) continue;
                if (nxt == v) {
                    reachable = true;
                    break;
                }
                visited[nxt] = true;
                try queue.push(nxt);
            }
        }
        if (reachable) {
            * = try redundant.addIndex(allocator, eIdx);
        }
    }
    return redundant;
}

// ---------------------------------------------------------------------------
// Immediate Dominators (Iterative Cooper-Harvey-Kennedy Algorithm)
// ---------------------------------------------------------------------------

pub struct DominatorTreeResult {
    pub idom: []usize = &.{},
    pub entryIdx: usize = NO_ELEM,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.idom.len > 0) unsafe { allocator.free(_.idom); }
    }

    pub fn immediateDominator(nodeIdx: usize): usize {
        if (nodeIdx >= _.idom.len) return NO_ELEM;
        return _.idom[nodeIdx];
    }
}

pub fn computeDominators(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    entryIdx: usize,
): !DominatorTreeResult {
    const n = store.elements.items.len;
    let idom = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(idom); } }
    @memset(idom, NO_ELEM);

    if (entryIdx >= n || !scope.contains(entryIdx)) {
        return DominatorTreeResult{ idom: idom, entryIdx: entryIdx };
    }

    // BFS order from entryIdx (approximate RPO for DAGs/CFGs)
    let order = ManagedVec<usize>.init(allocator);
    let rank = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(rank); } }
    @memset(rank, NO_ELEM);

    rank[entryIdx] = 0;
    try order.push(entryIdx);
    let head: usize = 0;
    while (head < order.items.len) {
        const u = order.items[head];
        head += 1;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != u) continue;
            const v = edge.targetIdx;
            if (v != NO_ELEM && scope.contains(v) && rank[v] == NO_ELEM) {
                rank[v] = order.items.len;
                try order.push(v);
            }
        }
    }

    idom[entryIdx] = entryIdx;
    let changed = true;
    let guard: usize = 0;
    while (changed && guard < n + 10) {
        changed = false;
        guard += 1;
        let oi: usize = 1;
        while (oi < order.items.len) {
            const b = order.items[oi];
            let newIdom: usize = NO_ELEM;
            for (eIdx of store.elements.items[b].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.targetIdx != b) continue;
                const p = edge.sourceIdx;
                if (p == NO_ELEM || idom[p] == NO_ELEM) continue;
                if (newIdom == NO_ELEM) {
                    newIdom = p;
                } else {
                    // Intersect dominators using rank
                    let f1 = p;
                    let f2 = newIdom;
                    let ig: usize = 0;
                    while (f1 != f2 && ig < n) {
                        while (rank[f1] > rank[f2] && f1 != entryIdx) f1 = idom[f1];
                        while (rank[f2] > rank[f1] && f2 != entryIdx) f2 = idom[f2];
                        ig += 1;
                    }
                    newIdom = f1;
                }
            }
            if (newIdom != NO_ELEM && idom[b] != newIdom) {
                idom[b] = newIdom;
                changed = true;
            }
            oi += 1;
        }
    }

    return DominatorTreeResult{ idom: idom, entryIdx: entryIdx };
}

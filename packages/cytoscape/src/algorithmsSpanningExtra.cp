// Cytoscape Spanning Tree Extensions & Cycle Basis:
// Maximum Spanning Tree, Fundamental Cycle Basis (from spanning forest + chords), and Shortest Path Tree (SPT)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight, dijkstra, DijkstraOptions } from "./algorithmsShortestPath.cp";
import { MstResult } from "./algorithmsSpanningCut.cp";
import { DisjointSet, IndexedKey, sortIndexedKeysDesc } from "./util.cp";

/// Maximum Spanning Forest (Kruskal descending by edge weight).
pub fn maximumSpanningTree(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !MstResult {
    const n = store.elements.items.len;
    let res = MstResult{};
    errdefer res.deinit(allocator);

    let dsu = try DisjointSet.init(allocator, n);
    defer dsu.deinit(allocator);

    let edges = std.ArrayListUnmanaged(IndexedKey).empty;
    defer edges.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            * = try res.tree.addIndex(allocator, idx);
        } else {
            const e = &store.elements.items[idx];
            if (!e.isLoop() && e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM &&
                scope.contains(e.sourceIdx) && scope.contains(e.targetIdx)) {
                try edges.append(allocator, IndexedKey{ index: idx, key: defaultEdgeWeight(store, idx) });
            }
        }
    }

    sortIndexedKeysDesc(edges.items);
    for (ek of edges.items) {
        const edge = &store.elements.items[ek.index];
        if (dsu.unite(edge.sourceIdx, edge.targetIdx)) {
            * = try res.tree.addIndex(allocator, ek.index);
            res.totalWeight += ek.key;
        }
    }
    return res;
}

/// Extract the Shortest Path Tree (SPT) rooted at `rootIdx` using Dijkstra's parent pointers.
pub fn shortestPathTree(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    directed: bool,
): !Collection {
    let dRes = try dijkstra(allocator, store, scope, rootIdx, DijkstraOptions{ directed: directed });
    defer dRes.deinit(allocator);

    let spt = Collection.empty();
    errdefer spt.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        if (!std.math.isInf(dRes.distanceTo(idx))) {
            * = try spt.addIndex(allocator, idx);
            if (dRes.prevEdge[idx] != NO_ELEM) {
                * = try spt.addIndex(allocator, dRes.prevEdge[idx]);
            }
        }
    }
    return spt;
}

/// Fundamental Cycle Basis of an undirected graph (one independent cycle per non-tree chord edge).
pub struct CycleBasisResult {
    pub cycles: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)) = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty,

    pub static fn init(): CycleBasisResult {
        return CycleBasisResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.cycles.items.len) {
            _.cycles.items[i].deinit(allocator);
            i += 1;
        }
        _.cycles.deinit(allocator);
    }

    pub fn cyclomaticNumber(): usize {
        return _.cycles.items.len;
    }
}

pub fn fundamentalCycleBasis(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !CycleBasisResult {
    const n = store.elements.items.len;
    let res = CycleBasisResult.init();
    errdefer res.deinit(allocator);

    let visited = try allocator.alloc(bool, n);
    defer allocator.free(visited);
    @memset(visited, false);

    let parent = try allocator.alloc(usize, n);
    defer allocator.free(parent);
    @memset(parent, NO_ELEM);

    let depth = try allocator.alloc(usize, n);
    defer allocator.free(depth);
    @memset(depth, 0);

    let isTreeEdge = try allocator.alloc(bool, n);
    defer allocator.free(isTreeEdge);
    @memset(isTreeEdge, false);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    // Build BFS spanning forest
    for (start of scope.ids.items) {
        if (start >= n || store.elements.items[start].removed || !store.elements.items[start].isNode() || visited[start]) continue;
        visited[start] = true;
        queue.clearRetainingCapacity();
        try queue.append(allocator, start);

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                if (!visited[v]) {
                    visited[v] = true;
                    parent[v] = u;
                    depth[v] = depth[u] + 1;
                    isTreeEdge[eIdx] = true;
                    try queue.append(allocator, v);
                }
            }
        }
    }

    // For every non-tree edge (chord), trace paths from both endpoints up to their LCA in the spanning tree
    for (eIdx of scope.ids.items) {
        if (eIdx >= n || store.elements.items[eIdx].removed || !store.elements.items[eIdx].isEdge() || isTreeEdge[eIdx]) continue;
        const e = &store.elements.items[eIdx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        if (!scope.contains(e.sourceIdx) || !scope.contains(e.targetIdx)) continue;

        let pathU = std.ArrayListUnmanaged(usize).empty;
        defer pathU.deinit(allocator);
        let pathV = std.ArrayListUnmanaged(usize).empty;
        defer pathV.deinit(allocator);

        let u = e.sourceIdx;
        let v = e.targetIdx;
        if (u == v) {
            let cyc = std.ArrayListUnmanaged(usize).empty;
            try cyc.append(allocator, u);
            try res.cycles.append(allocator, cyc);
            continue;
        }

        let guard: usize = 0;
        while (u != v && guard <= n) {
            if (depth[u] >= depth[v] && parent[u] != NO_ELEM) {
                try pathU.append(allocator, u);
                u = parent[u];
            } else if (parent[v] != NO_ELEM) {
                try pathV.append(allocator, v);
                v = parent[v];
            } else {
                break;
            }
            guard += 1;
        }

        if (u == v) {
            let cyc = std.ArrayListUnmanaged(usize).empty;
            errdefer cyc.deinit(allocator);
            for (x of pathU.items) try cyc.append(allocator, x);
            try cyc.append(allocator, u); // LCA
            let vi = pathV.items.len;
            while (vi > 0) {
                vi -= 1;
                try cyc.append(allocator, pathV.items[vi]);
            }
            try res.cycles.append(allocator, cyc);
        }
    }
    return res;
}

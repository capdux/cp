// Cytoscape Extended Matching & Covering Algorithms:
// Greedy Maximum-Weight Matching, Greedy Edge Coloring, Minimum Edge Cover, and Konig Bipartite Vertex Cover
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { hopcroftKarp } from "./algorithmsSpanningCut.cp";
import { IndexedKey, sortIndexedKeysDesc } from "./util.cp";

pub struct WeightedMatchingResult {
    pub matchedEdges: Collection = Collection.empty(),
    pub totalWeight: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.matchedEdges.deinit(allocator);
    }
}

/// 1/2-Approximation Greedy Maximum Weight Matching (sorts edges descending by weight and picks vertex-disjoint edges).
pub fn greedyMaxWeightMatching(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !WeightedMatchingResult {
    const n = store.elements.items.len;
    let res = WeightedMatchingResult{};
    errdefer res.deinit(allocator);

    let edges = std.ArrayListUnmanaged(IndexedKey).empty;
    defer edges.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (!e.isLoop() && e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM &&
            scope.contains(e.sourceIdx) && scope.contains(e.targetIdx)) {
            const w = defaultEdgeWeight(store, idx);
            if (w > 0.0) try edges.append(allocator, IndexedKey{ index: idx, key: w });
        }
    }
    sortIndexedKeysDesc(edges.items);

    let used = try allocator.alloc(bool, n);
    defer allocator.free(used);
    @memset(used, false);

    for (ek of edges.items) {
        const e = &store.elements.items[ek.index];
        if (!used[e.sourceIdx] && !used[e.targetIdx]) {
            used[e.sourceIdx] = true;
            used[e.targetIdx] = true;
            * = try res.matchedEdges.addIndex(allocator, ek.index);
            res.totalWeight += ek.key;
        }
    }
    return res;
}

/// Greedy Edge Coloring (assigns colors to edges so no two incident edges share a color).
pub struct EdgeColoringResult {
    pub edgeColors: []usize = &.{},
    pub chromaticIndex: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.edgeColors.len > 0) allocator.free(_.edgeColors);
    }

    pub fn colorOf(edgeIdx: usize): usize {
        if (edgeIdx >= _.edgeColors.len) return 0;
        return _.edgeColors[edgeIdx];
    }
}

pub fn greedyEdgeColoring(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !EdgeColoringResult {
    const n = store.elements.items.len;
    let colors = try allocator.alloc(usize, n);
    errdefer allocator.free(colors);
    @memset(colors, NO_ELEM);

    let maxDeg: usize = 1;
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            const d = store.nodeDegree(idx, false);
            if (d > maxDeg) maxDeg = d;
        }
    }

    const paletteCap = maxDeg * 2 + 2;
    let used = try allocator.alloc(bool, paletteCap);
    defer allocator.free(used);

    let maxColor: usize = 0;
    for (eIdx of scope.ids.items) {
        if (eIdx >= n || store.elements.items[eIdx].removed || !store.elements.items[eIdx].isEdge()) continue;
        const e = &store.elements.items[eIdx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;

        @memset(used, false);
        for (oe of store.elements.items[e.sourceIdx].incidentEdges.items) {
            if (colors[oe] != NO_ELEM && colors[oe] < paletteCap) used[colors[oe]] = true;
        }
        for (oe of store.elements.items[e.targetIdx].incidentEdges.items) {
            if (colors[oe] != NO_ELEM && colors[oe] < paletteCap) used[colors[oe]] = true;
        }

        let c: usize = 0;
        while (c < paletteCap && used[c]) c += 1;
        colors[eIdx] = c;
        if (c + 1 > maxColor) maxColor = c + 1;
    }

    return EdgeColoringResult{ edgeColors: colors, chromaticIndex: maxColor };
}

/// Exact Minimum Vertex Cover on a Bipartite Graph via Konig's Theorem (from Hopcroft-Karp maximum matching).
pub fn konigBipartiteVertexCover(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    leftNodes: *const Collection,
): !Collection {
    const n = store.elements.items.len;
    let cover = Collection.empty();
    errdefer cover.deinit(allocator);

    let matchRes = try hopcroftKarp(allocator, store, scope, leftNodes);
    defer matchRes.deinit(allocator);

    let mate = try allocator.alloc(usize, n);
    defer allocator.free(mate);
    @memset(mate, NO_ELEM);
    for (p of matchRes.pairs.items) {
        mate[p.leftIdx] = p.rightIdx;
        mate[p.rightIdx] = p.leftIdx;
    }

    let visited = try allocator.alloc(bool, n);
    defer allocator.free(visited);
    @memset(visited, false);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    // Start alternating BFS from all unmatched left vertices
    for (u of leftNodes.ids.items) {
        if (u < n && mate[u] == NO_ELEM) {
            visited[u] = true;
            try queue.append(allocator, u);
        }
    }

    let head: usize = 0;
    while (head < queue.items.len) {
        const u = queue.items[head];
        head += 1;
        if (leftNodes.contains(u)) {
            // Traverse unmatched edges to right side
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v) && !leftNodes.contains(v) && mate[u] != v && !visited[v]) {
                    visited[v] = true;
                    try queue.append(allocator, v);
                }
            }
        } else {
            // Traverse matched edge back to left side
            const m = mate[u];
            if (m != NO_ELEM && !visited[m]) {
                visited[m] = true;
                try queue.append(allocator, m);
            }
        }
    }

    // Konig cover = (Left \ Z) U (Right ∩ Z)
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        if (leftNodes.contains(idx)) {
            if (!visited[idx]) * = try cover.addIndex(allocator, idx);
        } else {
            if (visited[idx]) * = try cover.addIndex(allocator, idx);
        }
    }
    return cover;
}

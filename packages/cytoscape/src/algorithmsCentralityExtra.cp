// Cytoscape Extended Centrality Measures & Ranking Utilities:
// Stress Centrality, Decay Centrality, Edge Betweenness Centrality, and Top-K Hub Ranker
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { IndexedKey, sortIndexedKeysDesc } from "./util.cp";
import { floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";

pub struct RankedNode {
    pub elemIdx: usize,
    pub score: f64,
}

/// Rank all active nodes in `scope` descending by a precomputed `scores` slice and return top `k`.
pub fn rankTopKNodes(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    scores: []const f64,
    k: usize,
): !std.ArrayListUnmanaged(RankedNode) {
    let items = std.ArrayListUnmanaged(IndexedKey).empty;
    defer items.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            const sc = if (idx < scores.len) scores[idx] else 0.0;
            try items.append(allocator, IndexedKey{ index: idx, key: sc });
        }
    }
    sortIndexedKeysDesc(items.items);

    let out = std.ArrayListUnmanaged(RankedNode).empty;
    errdefer out.deinit(allocator);
    const take = if (k == 0 || k > items.items.len) items.items.len else k;
    let i: usize = 0;
    while (i < take) {
        try out.append(allocator, RankedNode{ elemIdx: items.items[i].index, score: items.items[i].key });
        i += 1;
    }
    return out;
}

/// Decay Centrality: C_decay(u) = sum_{v != u} delta^{dist(u, v)} for decay parameter delta in (0, 1).
pub fn decayCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    delta: f64,
    directed: bool,
): ![]f64 {
    const total = store.elements.items.len;
    let out = try unsafe { allocator.alloc(f64, total) };
    errdefer { unsafe { allocator.free(out); } }
    @memset(out, 0.0);

    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: directed });
    defer fw.deinit(allocator);

    const n = fw.numNodes;
    let i: usize = 0;
    while (i < n) {
        let sum: f64 = 0.0;
        let j: usize = 0;
        while (j < n) {
            if (i != j) {
                const d = fw.distMatrix[i * n + j];
                if (!std.math.isInf(d)) {
                    sum += std.math.pow(f64, delta, d);
                }
            }
            j += 1;
        }
        out[fw.nodeIds[i]] = sum;
        i += 1;
    }
    return out;
}

/// Edge Betweenness Centrality (Brandes' algorithm on edges — core of Girvan-Newman community detection).
pub fn edgeBetweennessCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): ![]f64 {
    const n = store.elements.items.len;
    let eb = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(eb); } }
    @memset(eb, 0.0);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    let stack = ManagedVec<usize>.init(allocator);
    let queue = ManagedVec<usize>.init(allocator);

    let sigma = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(sigma); } }
    let distArr = try unsafe { allocator.alloc(i64, n) };
    defer { unsafe { allocator.free(distArr); } }
    let delta = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(delta); } }

    let predNodes = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), n) };
    let predEdges = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), n) };
    defer {
        let k: usize = 0;
        while (k < n) {
            predNodes[k].deinit(allocator);
            predEdges[k].deinit(allocator);
            k += 1;
        }
        unsafe { allocator.free(predNodes); }
        unsafe { allocator.free(predEdges); }
    }
    let k: usize = 0;
    while (k < n) {
        predNodes[k] = std.ArrayListUnmanaged(usize).empty;
        predEdges[k] = std.ArrayListUnmanaged(usize).empty;
        k += 1;
    }

    for (s of nodes.items) {
        stack.clearRetainingCapacity();
        queue.clearRetainingCapacity();
        for (u of nodes.items) {
            predNodes[u].clearRetainingCapacity();
            predEdges[u].clearRetainingCapacity();
            sigma[u] = 0.0;
            distArr[u] = -1;
            delta[u] = 0.0;
        }
        sigma[s] = 1.0;
        distArr[s] = 0;
        try queue.push(s);

        let head: usize = 0;
        while (head < queue.items.len) {
            const v = queue.items[head];
            head += 1;
            try stack.push(v);

            for (eIdx of store.elements.items[v].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (directed && edge.sourceIdx != v) continue;
                const w = if (edge.sourceIdx == v) edge.targetIdx else edge.sourceIdx;
                if (w == NO_ELEM || !scope.contains(w)) continue;

                if (distArr[w] < 0) {
                    distArr[w] = distArr[v] + 1;
                    try queue.push(w);
                }
                if (distArr[w] == distArr[v] + 1) {
                    sigma[w] += sigma[v];
                    try predNodes[w].append(allocator, v);
                    try predEdges[w].append(allocator, eIdx);
                }
            }
        }

        while (stack.items.len > 0) {
            const w = stack.pop() orelse break;
            let pi: usize = 0;
            while (pi < predNodes[w].items.len) {
                const v = predNodes[w].items[pi];
                const eIdx = predEdges[w].items[pi];
                if (sigma[w] > 0.0) {
                    const contrib = (sigma[v] / sigma[w]) * (1.0 + delta[w]);
                    eb[eIdx] += contrib;
                    delta[v] += contrib;
                }
                pi += 1;
            }
        }
    }

    if (!directed) {
        for (idx of scope.ids.items) {
            if (idx < n && store.elements.items[idx].isEdge()) {
                eb[idx] *= 0.5;
            }
        }
    }
    return eb;
}

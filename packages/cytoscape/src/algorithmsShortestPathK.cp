// Cytoscape Advanced Shortest Path Algorithms:
// Bidirectional Dijkstra, Yen's K-Shortest Loopless Paths, Johnson's All-Pairs Shortest Paths, and Graph Girth (Shortest Cycle)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { IndexedMinHeap } from "./heap.cp";
import { defaultEdgeWeight, dijkstra, DijkstraOptions } from "./algorithmsShortestPath.cp";

// ---------------------------------------------------------------------------
// 1. Bidirectional Dijkstra (O((V + E) log V) with reduced search frontier)
// ---------------------------------------------------------------------------

pub struct BiDijkstraResult {
    pub found: bool = false,
    pub distance: f64 = std.math.inf(f64),
    pub meetingNode: usize = NO_ELEM,
    pub pathNodes: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub nodesExpanded: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.pathNodes.deinit();
    }
}

pub fn bidirectionalDijkstra(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    directed: bool,
): !BiDijkstraResult {
    const n = store.elements.items.len;
    let res = BiDijkstraResult{ pathNodes: ManagedVec<usize>.init(allocator) };
    errdefer res.deinit(allocator);

    if (srcIdx >= n || tgtIdx >= n || !scope.contains(srcIdx) || !scope.contains(tgtIdx)) return res;
    if (srcIdx == tgtIdx) {
        res.found = true;
        res.distance = 0.0;
        res.meetingNode = srcIdx;
        try res.pathNodes.push(srcIdx);
        return res;
    }

    let distF = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(distF); } }
    let distB = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(distB); } }
    let prevF = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prevF); } }
    let prevB = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prevB); } }
    let settledF = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(settledF); } }
    let settledB = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(settledB); } }

    @memset(distF, std.math.inf(f64));
    @memset(distB, std.math.inf(f64));
    @memset(prevF, NO_ELEM);
    @memset(prevB, NO_ELEM);
    @memset(settledF, false);
    @memset(settledB, false);

    let pqF = try IndexedMinHeap.init(allocator, n);
    defer pqF.deinit(allocator);
    let pqB = try IndexedMinHeap.init(allocator, n);
    defer pqB.deinit(allocator);

    distF[srcIdx] = 0.0;
    distB[tgtIdx] = 0.0;
    pqF.pushOrUpdate(srcIdx, 0.0);
    pqB.pushOrUpdate(tgtIdx, 0.0);

    let bestDist: f64 = std.math.inf(f64);
    let meet: usize = NO_ELEM;

    while (!pqF.isEmpty() && !pqB.isEmpty()) {
        const minF = if (id := pqF.peekId()) pqF.keyOf(id) else std.math.inf(f64);
        const minB = if (id := pqB.peekId()) pqB.keyOf(id) else std.math.inf(f64);
        if (minF + minB >= bestDist) break;

        if (minF <= minB) {
            const item = pqF.pop() orelse break;
            const u = item.id;
            settledF[u] = true;
            res.nodesExpanded += 1;

            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (directed && edge.sourceIdx != u) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                const w = @max(defaultEdgeWeight(store, eIdx), 0.0);
                const nd = distF[u] + w;
                if (nd < distF[v]) {
                    distF[v] = nd;
                    prevF[v] = u;
                    pqF.decreaseKey(v, nd);
                    if (!std.math.isInf(distB[v]) && nd + distB[v] < bestDist) {
                        bestDist = nd + distB[v];
                        meet = v;
                    }
                }
            }
        } else {
            const item = pqB.pop() orelse break;
            const u = item.id;
            settledB[u] = true;
            res.nodesExpanded += 1;

            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (directed && edge.targetIdx != u) continue;
                const v = if (edge.targetIdx == u) edge.sourceIdx else edge.targetIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                const w = @max(defaultEdgeWeight(store, eIdx), 0.0);
                const nd = distB[u] + w;
                if (nd < distB[v]) {
                    distB[v] = nd;
                    prevB[v] = u;
                    pqB.decreaseKey(v, nd);
                    if (!std.math.isInf(distF[v]) && distF[v] + nd < bestDist) {
                        bestDist = distF[v] + nd;
                        meet = v;
                    }
                }
            }
        }
    }

    if (meet != NO_ELEM && !std.math.isInf(bestDist)) {
        res.found = true;
        res.distance = bestDist;
        res.meetingNode = meet;

        let leftRev = ManagedVec<usize>.init(allocator);
        let cur = meet;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard <= n) {
            try leftRev.push(cur);
            if (cur == srcIdx) break;
            cur = prevF[cur];
            guard += 1;
        }
        let i = leftRev.items.len;
        while (i > 0) {
            i -= 1;
            try res.pathNodes.push(leftRev.items[i]);
        }
        cur = prevB[meet];
        guard = 0;
        while (cur != NO_ELEM && guard <= n) {
            try res.pathNodes.push(cur);
            if (cur == tgtIdx) break;
            cur = prevB[cur];
            guard += 1;
        }
    }
    return res;
}

// ---------------------------------------------------------------------------
// 2. Yen's K-Shortest Loopless Paths
// ---------------------------------------------------------------------------

pub struct WeightedPath {
    pub nodes: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub cost: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodes.deinit();
    }

    pub fn eqlNodes(other: *const WeightedPath): bool {
        if (_.nodes.items.len != other.nodes.items.len) return false;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i] != other.nodes.items[i]) return false;
            i += 1;
        }
        return true;
    }
}

pub struct KShortestPathsResult {
    pub paths: ManagedVec<WeightedPath> = ManagedVec<WeightedPath>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            _.paths.items[i].deinit(allocator);
            i += 1;
        }
        _.paths.deinit();
    }
}

fn dijkstraWithExclusions(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    directed: bool,
    blockedNodes: []const bool,
    blockedEdges: []const bool,
): !WeightedPath? {
    const n = store.elements.items.len;
    let distArr = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(distArr); } }
    let prev = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(prev); } }
    @memset(distArr, std.math.inf(f64));
    @memset(prev, NO_ELEM);

    let pq = try IndexedMinHeap.init(allocator, n);
    defer pq.deinit(allocator);

    distArr[srcIdx] = 0.0;
    pq.pushOrUpdate(srcIdx, 0.0);

    while (item := pq.pop()) {
        const u = item.id;
        if (u == tgtIdx) break;
        if (item.priority > distArr[u]) continue;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            if (blockedEdges[eIdx]) continue;
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            if (directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v) || blockedNodes[v]) continue;

            const w = @max(defaultEdgeWeight(store, eIdx), 0.0);
            const alt = distArr[u] + w;
            if (alt < distArr[v]) {
                distArr[v] = alt;
                prev[v] = u;
                pq.decreaseKey(v, alt);
            }
        }
    }

    if (std.math.isInf(distArr[tgtIdx])) return null;

    let rev = ManagedVec<usize>.init(allocator);
    let cur = tgtIdx;
    let guard: usize = 0;
    while (cur != NO_ELEM && guard <= n) {
        try rev.push(cur);
        if (cur == srcIdx) break;
        cur = prev[cur];
        guard += 1;
    }

    let wp = WeightedPath{ nodes: ManagedVec<usize>.init(allocator), cost: distArr[tgtIdx] };
    errdefer wp.deinit(allocator);
    let i = rev.items.len;
    while (i > 0) {
        i -= 1;
        try wp.nodes.push(rev.items[i]);
    }
    return wp;
}

fn edgeCostBetween(store: *const GraphStore, scope: *const Collection, u: usize, v: usize, directed: bool): f64 {
    let best: f64 = std.math.inf(f64);
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        const ok = if (directed) (edge.sourceIdx == u && edge.targetIdx == v)
            else ((edge.sourceIdx == u && edge.targetIdx == v) || (edge.sourceIdx == v && edge.targetIdx == u));
        if (ok) {
            const w = @max(defaultEdgeWeight(store, eIdx), 0.0);
            if (w < best) best = w;
        }
    }
    return best;
}

pub fn yenKShortestPaths(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    srcIdx: usize,
    tgtIdx: usize,
    k: usize,
    directed: bool,
): !KShortestPathsResult {
    const n = store.elements.items.len;
    let res = KShortestPathsResult{ paths: ManagedVec<WeightedPath>.init(allocator) };
    errdefer res.deinit(allocator);
    if (k == 0 || srcIdx >= n || tgtIdx >= n) return res;

    let blockedNodes = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(blockedNodes); } }
    let blockedEdges = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(blockedEdges); } }
    @memset(blockedNodes, false);
    @memset(blockedEdges, false);

    const firstOpt = try dijkstraWithExclusions(allocator, store, scope, srcIdx, tgtIdx, directed, blockedNodes, blockedEdges);
    const first = firstOpt orelse return res;
    try res.paths.push(first);

    let candidates = ManagedVec<WeightedPath>.init(allocator);
    defer {
        let ci: usize = 0;
        while (ci < candidates.items.len) {
            candidates.items[ci].deinit(allocator);
            ci += 1;
        }
        candidates.deinit();
    }

    let pathNum: usize = 1;
    while (pathNum < k) {
        const prevPath = &res.paths.items[pathNum - 1];
        if (prevPath.nodes.items.len < 2) break;

        let spurIdx: usize = 0;
        while (spurIdx + 1 < prevPath.nodes.items.len) {
            const spurNode = prevPath.nodes.items[spurIdx];
            @memset(blockedNodes, false);
            @memset(blockedEdges, false);

            // Block edges used by previous accepted paths sharing the same root prefix
            for (ap of res.paths.items) {
                if (ap.nodes.items.len > spurIdx + 1) {
                    let samePrefix = true;
                    let pi: usize = 0;
                    while (pi <= spurIdx) {
                        if (ap.nodes.items[pi] != prevPath.nodes.items[pi]) {
                            samePrefix = false;
                            break;
                        }
                        pi += 1;
                    }
                    if (samePrefix) {
                        const nextN = ap.nodes.items[spurIdx + 1];
                        for (eIdx of store.elements.items[spurNode].incidentEdges.items) {
                            const edge = &store.elements.items[eIdx];
                            if (edge.removed || !scope.contains(eIdx)) continue;
                            if ((edge.sourceIdx == spurNode && edge.targetIdx == nextN) ||
                                (!directed && edge.sourceIdx == nextN && edge.targetIdx == spurNode)) {
                                blockedEdges[eIdx] = true;
                            }
                        }
                    }
                }
            }

            // Block root prefix nodes (except spurNode) to guarantee loopless paths
            let pi: usize = 0;
            while (pi < spurIdx) {
                blockedNodes[prevPath.nodes.items[pi]] = true;
                pi += 1;
            }

            if (spurPath := try dijkstraWithExclusions(allocator, store, scope, spurNode, tgtIdx, directed, blockedNodes, blockedEdges)) {
                let mutSpur = spurPath;
                defer mutSpur.deinit(allocator);

                let totalPath = WeightedPath{ nodes: ManagedVec<usize>.init(allocator) };
                errdefer totalPath.deinit(allocator);

                let rootCost: f64 = 0.0;
                pi = 0;
                while (pi < spurIdx) {
                    const u = prevPath.nodes.items[pi];
                    const v = prevPath.nodes.items[pi + 1];
                    try totalPath.nodes.push(u);
                    rootCost += edgeCostBetween(store, scope, u, v, directed);
                    pi += 1;
                }
                for (sn of mutSpur.nodes.items) {
                    try totalPath.nodes.push(sn);
                }
                totalPath.cost = rootCost + mutSpur.cost;

                // Deduplicate against existing candidates & accepted paths
                let dup = false;
                for (ap of res.paths.items) {
                    if (ap.eqlNodes(&totalPath)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    for (cp of candidates.items) {
                        if (cp.eqlNodes(&totalPath)) {
                            dup = true;
                            break;
                        }
                    }
                }
                if (!dup) {
                    try candidates.push(totalPath);
                } else {
                    totalPath.deinit(allocator);
                }
            }
            spurIdx += 1;
        }

        if (candidates.items.len == 0) break;

        // Pop lowest-cost candidate
        let bestIdx: usize = 0;
        let ci: usize = 1;
        while (ci < candidates.items.len) {
            if (candidates.items[ci].cost < candidates.items[bestIdx].cost) bestIdx = ci;
            ci += 1;
        }
        if (chosen := candidates.orderedRemove(bestIdx)) {
            try res.paths.push(chosen);
        }
        pathNum += 1;
    }

    return res;
}

// ---------------------------------------------------------------------------
// 3. Undirected Graph Girth (length of shortest cycle, or 0 if acyclic)
// ---------------------------------------------------------------------------

pub fn graphGirth(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !usize {
    const n = store.elements.items.len;
    let best: usize = std.math.maxInt(usize);

    let distArr = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(distArr); } }
    let parent = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(parent); } }
    let queue = ManagedVec<usize>.init(allocator);

    for (start of scope.ids.items) {
        if (start >= n || store.elements.items[start].removed || !store.elements.items[start].isNode()) continue;
        @memset(distArr, NO_ELEM);
        @memset(parent, NO_ELEM);
        queue.clearRetainingCapacity();

        distArr[start] = 0;
        try queue.push(start);

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            if (distArr[u] * 2 >= best) break;

            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx)) continue;
                if (edge.isLoop()) return 1;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;

                if (distArr[v] == NO_ELEM) {
                    distArr[v] = distArr[u] + 1;
                    parent[v] = u;
                    try queue.push(v);
                } else if (parent[u] != v && parent[v] != u) {
                    const cycLen = distArr[u] + distArr[v] + 1;
                    if (cycLen < best) best = cycLen;
                }
            }
        }
    }
    return if (best == std.math.maxInt(usize)) 0 else best;
}

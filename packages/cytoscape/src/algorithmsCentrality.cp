// Cytoscape Centrality Algorithms: Degree, Closeness, Betweenness (Brandes), PageRank, HITS, and Eigenvector Centrality
// Ported from cytoscape/src/collection/algorithms/{degree-centrality, closeness-centrality, betweenness-centrality, page-rank}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { EdgeWeightFn, defaultEdgeWeight, dijkstra, DijkstraOptions } from "./algorithmsShortestPath.cp";
import { absF64 } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Degree Centrality (Unnormalized & Normalized)
// ---------------------------------------------------------------------------

pub struct DegreeCentralityOptions {
    pub directed: bool = false,
    pub alpha: f64 = 0.0, // Opsahl tuning parameter: degree^(1-alpha) * strength^alpha
    pub weightFn: *const fn (store: *const GraphStore, edgeIdx: usize): f64 = defaultEdgeWeight,
}

pub struct DegreeCentralityScore {
    pub degree: f64 = 0.0,
    pub indegree: f64 = 0.0,
    pub outdegree: f64 = 0.0,
}

pub struct DegreeCentralityNormalizedResult {
    pub scores: []DegreeCentralityScore = &.{},
    pub maxDegree: f64 = 0.0,
    pub maxIndegree: f64 = 0.0,
    pub maxOutdegree: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.scores.len > 0) unsafe { allocator.free(_.scores); }
    }

    pub fn degreeOf(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len || _.maxDegree <= 0.0) return 0.0;
        return _.scores[nodeIdx].degree / _.maxDegree;
    }

    pub fn indegreeOf(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len || _.maxIndegree <= 0.0) return 0.0;
        return _.scores[nodeIdx].indegree / _.maxIndegree;
    }

    pub fn outdegreeOf(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len || _.maxOutdegree <= 0.0) return 0.0;
        return _.scores[nodeIdx].outdegree / _.maxOutdegree;
    }
}

pub fn degreeCentrality(store: *const GraphStore, scope: *const Collection, nodeIdx: usize, opts: DegreeCentralityOptions): DegreeCentralityScore {
    if (nodeIdx >= store.elements.items.len || store.elements.items[nodeIdx].removed || !scope.contains(nodeIdx)) {
        return DegreeCentralityScore{};
    }
    let kAll: f64 = 0.0;
    let sAll: f64 = 0.0;
    let kIn: f64 = 0.0;
    let sIn: f64 = 0.0;
    let kOut: f64 = 0.0;
    let sOut: f64 = 0.0;

    for (eIdx of store.elements.items[nodeIdx].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        const w = opts.weightFn(store, eIdx);
        if (edge.isLoop()) {
            kAll += 2.0;
            sAll += 2.0 * w;
            kIn += 1.0;
            sIn += w;
            kOut += 1.0;
            sOut += w;
        } else {
            kAll += 1.0;
            sAll += w;
            if (edge.targetIdx == nodeIdx) {
                kIn += 1.0;
                sIn += w;
            }
            if (edge.sourceIdx == nodeIdx) {
                kOut += 1.0;
                sOut += w;
            }
        }
    }

    const degVal = if (kAll > 0.0) std.math.pow(f64, kAll, 1.0 - opts.alpha) * std.math.pow(f64, sAll, opts.alpha) else 0.0;
    const inVal = if (kIn > 0.0) std.math.pow(f64, kIn, 1.0 - opts.alpha) * std.math.pow(f64, sIn, opts.alpha) else 0.0;
    const outVal = if (kOut > 0.0) std.math.pow(f64, kOut, 1.0 - opts.alpha) * std.math.pow(f64, sOut, opts.alpha) else 0.0;
    return DegreeCentralityScore{ degree: degVal, indegree: inVal, outdegree: outVal };
}

pub fn degreeCentralityNormalized(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: DegreeCentralityOptions,
): !DegreeCentralityNormalizedResult {
    const n = store.elements.items.len;
    let scores = try unsafe { allocator.alloc(DegreeCentralityScore, n) };
    @memset(scores, DegreeCentralityScore{});

    let maxD: f64 = 0.0;
    let maxIn: f64 = 0.0;
    let maxOut: f64 = 0.0;

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        const sc = degreeCentrality(store, scope, idx, opts);
        scores[idx] = sc;
        if (sc.degree > maxD) maxD = sc.degree;
        if (sc.indegree > maxIn) maxIn = sc.indegree;
        if (sc.outdegree > maxOut) maxOut = sc.outdegree;
    }

    return DegreeCentralityNormalizedResult{
        scores: scores,
        maxDegree: maxD,
        maxIndegree: maxIn,
        maxOutdegree: maxOut,
    };
}

// ---------------------------------------------------------------------------
// 2. Closeness Centrality (Harmonic & Standard, Normalized)
// ---------------------------------------------------------------------------

pub struct ClosenessOptions {
    pub directed: bool = false,
    pub harmonic: bool = true,
    pub weightFn: *const fn (store: *const GraphStore, edgeIdx: usize): f64 = defaultEdgeWeight,
}

pub fn closenessCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    rootIdx: usize,
    opts: ClosenessOptions,
): !f64 {
    let dRes = try dijkstra(allocator, store, scope, rootIdx, DijkstraOptions{
        directed: opts.directed,
        weightFn: opts.weightFn,
    });
    defer dRes.deinit(allocator);

    let sum: f64 = 0.0;
    let reachable: usize = 0;
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode() || idx == rootIdx) continue;
        const d = dRes.distanceTo(idx);
        if (!std.math.isInf(d) && d > 0.0) {
            if (opts.harmonic) {
                sum += 1.0 / d;
            } else {
                sum += d;
            }
            reachable += 1;
        }
    }

    if (opts.harmonic) return sum;
    if (sum <= 0.0 || reachable == 0) return 0.0;
    return 1.0 / sum;
}

pub struct ClosenessNormalizedResult {
    pub raw: []f64 = &.{},
    pub maxVal: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw.len > 0) unsafe { allocator.free(_.raw); }
    }

    pub fn closeness(nodeIdx: usize): f64 {
        if (nodeIdx >= _.raw.len) return 0.0;
        return _.raw[nodeIdx];
    }

    pub fn closenessNormalized(nodeIdx: usize): f64 {
        if (nodeIdx >= _.raw.len || _.maxVal <= 0.0) return 0.0;
        return _.raw[nodeIdx] / _.maxVal;
    }
}

pub fn closenessCentralityNormalized(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: ClosenessOptions,
): !ClosenessNormalizedResult {
    const n = store.elements.items.len;
    let raw = try unsafe { allocator.alloc(f64, n) };
    @memset(raw, 0.0);
    let maxVal: f64 = 0.0;

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        const c = try closenessCentrality(allocator, store, scope, idx, opts);
        raw[idx] = c;
        if (c > maxVal) maxVal = c;
    }
    return ClosenessNormalizedResult{ raw: raw, maxVal: maxVal };
}

// ---------------------------------------------------------------------------
// 3. Betweenness Centrality (Brandes' O(VE) Algorithm)
// ---------------------------------------------------------------------------

pub struct BetweennessOptions {
    pub directed: bool = false,
}

pub struct BetweennessResult {
    pub scores: []f64 = &.{},
    pub maxScore: f64 = 0.0,
    pub minScore: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.scores.len > 0) unsafe { allocator.free(_.scores); }
    }

    pub fn betweenness(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len) return 0.0;
        return _.scores[nodeIdx];
    }

    pub fn betweennessNormalized(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len) return 0.0;
        const span = _.maxScore - _.minScore;
        if (span <= 0.0) return 0.0;
        return (_.scores[nodeIdx] - _.minScore) / span;
    }
}

pub fn betweennessCentrality(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: BetweennessOptions,
): !BetweennessResult {
    const n = store.elements.items.len;
    let cb = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(cb); } }
    @memset(cb, 0.0);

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

    let preds = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), n) };
    defer {
        let piFree: usize = 0;
        while (piFree < preds.len) {
            preds[piFree].deinit(allocator);
            piFree += 1;
        }
        unsafe { allocator.free(preds); }
    }
    let pi: usize = 0;
    while (pi < n) {
        preds[pi] = std.ArrayListUnmanaged(usize).empty;
        pi += 1;
    }

    for (s of nodes.items) {
        stack.clearRetainingCapacity();
        queue.clearRetainingCapacity();
        for (u of nodes.items) {
            preds[u].clearRetainingCapacity();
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
                if (opts.directed && edge.sourceIdx != v) continue;
                const w = if (edge.sourceIdx == v) edge.targetIdx else edge.sourceIdx;
                if (w == NO_ELEM || !scope.contains(w)) continue;

                if (distArr[w] < 0) {
                    distArr[w] = distArr[v] + 1;
                    try queue.push(w);
                }
                if (distArr[w] == distArr[v] + 1) {
                    sigma[w] += sigma[v];
                    try preds[w].append(allocator, v);
                }
            }
        }

        while (stack.items.len > 0) {
            const w = stack.pop() orelse break;
            for (v of preds[w].items) {
                if (sigma[w] > 0.0) {
                    delta[v] += (sigma[v] / sigma[w]) * (1.0 + delta[w]);
                }
            }
            if (w != s) {
                cb[w] += delta[w];
            }
        }
    }

    if (!opts.directed) {
        for (u of nodes.items) {
            cb[u] *= 0.5;
        }
    }

    let maxS: f64 = 0.0;
    let minS: f64 = std.math.inf(f64);
    for (u of nodes.items) {
        if (cb[u] > maxS) maxS = cb[u];
        if (cb[u] < minS) minS = cb[u];
    }
    if (nodes.items.len == 0) minS = 0.0;

    return BetweennessResult{ scores: cb, maxScore: maxS, minScore: minS };
}

// ---------------------------------------------------------------------------
// 4. PageRank (Power Iteration with Damping & Dangling Node Redistribution)
// ---------------------------------------------------------------------------

pub struct PageRankOptions {
    pub dampingFactor: f64 = 0.8,
    pub precision: f64 = 1e-6,
    pub iterations: usize = 200,
    pub directed: bool = true,
}

pub struct PageRankResult {
    pub ranks: []f64 = &.{},
    pub iterationsRun: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ranks.len > 0) unsafe { allocator.free(_.ranks); }
    }

    pub fn rank(nodeIdx: usize): f64 {
        if (nodeIdx >= _.ranks.len) return 0.0;
        return _.ranks[nodeIdx];
    }
}

pub fn pageRank(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: PageRankOptions,
): !PageRankResult {
    const totalElems = store.elements.items.len;
    let ranks = try unsafe { allocator.alloc(f64, totalElems) };
    errdefer { unsafe { allocator.free(ranks); } }
    @memset(ranks, 0.0);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < totalElems && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    const numNodes = nodes.items.len;
    if (numNodes == 0) return PageRankResult{ ranks: ranks, iterationsRun: 0 };

    const invN = 1.0 / @as(f64, @floatFromInt(numNodes));
    let outDeg = try unsafe { allocator.alloc(f64, totalElems) };
    defer { unsafe { allocator.free(outDeg); } }
    @memset(outDeg, 0.0);

    for (u of nodes.items) {
        ranks[u] = invN;
        let d: f64 = 0.0;
        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (opts.directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v != NO_ELEM && scope.contains(v)) d += 1.0;
        }
        outDeg[u] = d;
    }

    let nextRanks = try unsafe { allocator.alloc(f64, totalElems) };
    defer { unsafe { allocator.free(nextRanks); } }

    const dFactor = opts.dampingFactor;
    const base = (1.0 - dFactor) * invN;
    let iter: usize = 0;

    while (iter < opts.iterations) {
        let danglingSum: f64 = 0.0;
        for (u of nodes.items) {
            nextRanks[u] = base;
            if (outDeg[u] == 0.0) danglingSum += ranks[u];
        }
        const danglingShare = dFactor * danglingSum * invN;
        for (u of nodes.items) {
            nextRanks[u] += danglingShare;
        }

        for (u of nodes.items) {
            if (outDeg[u] <= 0.0) continue;
            const contrib = dFactor * ranks[u] / outDeg[u];
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx)) continue;
                if (opts.directed && edge.sourceIdx != u) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    nextRanks[v] += contrib;
                }
            }
        }

        let diff: f64 = 0.0;
        for (u of nodes.items) {
            diff += absF64(nextRanks[u] - ranks[u]);
            ranks[u] = nextRanks[u];
        }
        iter += 1;
        if (diff < opts.precision) break;
    }

    return PageRankResult{ ranks: ranks, iterationsRun: iter };
}

// ---------------------------------------------------------------------------
// 5. HITS (Kleinberg's Hubs and Authorities)
// ---------------------------------------------------------------------------

pub struct HitsResult {
    pub hubs: []f64 = &.{},
    pub authorities: []f64 = &.{},
    pub iterationsRun: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.hubs.len > 0) unsafe { allocator.free(_.hubs); }
        if (_.authorities.len > 0) unsafe { allocator.free(_.authorities); }
    }

    pub fn hub(nodeIdx: usize): f64 {
        if (nodeIdx >= _.hubs.len) return 0.0;
        return _.hubs[nodeIdx];
    }

    pub fn authority(nodeIdx: usize): f64 {
        if (nodeIdx >= _.authorities.len) return 0.0;
        return _.authorities[nodeIdx];
    }
}

pub fn hits(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxIter: usize,
    tol: f64,
): !HitsResult {
    const n = store.elements.items.len;
    let h = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(h); } }
    let a = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(a); } }
    @memset(h, 0.0);
    @memset(a, 0.0);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
            h[idx] = 1.0;
            a[idx] = 1.0;
        }
    }
    if (nodes.items.len == 0) return HitsResult{ hubs: h, authorities: a, iterationsRun: 0 };

    let nextA = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nextA); } }
    let nextH = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nextH); } }

    let iter: usize = 0;
    while (iter < maxIter) {
        for (u of nodes.items) {
            nextA[u] = 0.0;
            nextH[u] = 0.0;
        }

        // Authority update: a(v) = sum_{u -> v} h(u)
        for (u of nodes.items) {
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != u) continue;
                const v = edge.targetIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    nextA[v] += h[u];
                }
            }
        }

        // Hub update: h(u) = sum_{u -> v} nextA(v)
        for (u of nodes.items) {
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.sourceIdx != u) continue;
                const v = edge.targetIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    nextH[u] += nextA[v];
                }
            }
        }

        // L2 normalize both vectors
        let normA: f64 = 0.0;
        let normH: f64 = 0.0;
        for (u of nodes.items) {
            normA += nextA[u] * nextA[u];
            normH += nextH[u] * nextH[u];
        }
        normA = @sqrt(normA);
        normH = @sqrt(normH);

        let diff: f64 = 0.0;
        for (u of nodes.items) {
            const na = if (normA > 1e-12) nextA[u] / normA else 0.0;
            const nh = if (normH > 1e-12) nextH[u] / normH else 0.0;
            diff += absF64(na - a[u]) + absF64(nh - h[u]);
            a[u] = na;
            h[u] = nh;
        }
        iter += 1;
        if (diff < tol) break;
    }

    return HitsResult{ hubs: h, authorities: a, iterationsRun: iter };
}

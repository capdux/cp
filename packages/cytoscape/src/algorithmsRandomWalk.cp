// Cytoscape Random Walk & Diffusion Algorithms:
// Unbiased Random Walk, Node2Vec Biased Walk (p, q), Personalized PageRank,
// Random Walk with Restart (RWR), Heat Kernel Diffusion, and SimRank Node Similarity
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { Rng, absF64 } from "./util.cp";

pub struct RandomWalkOptions {
    pub walkLength: usize = 10,
    pub numWalks: usize = 5,
    pub directed: bool = false,
    pub seed: u64 = 101,
    pub returnParamP: f64 = 1.0, // Node2Vec p
    pub inOutParamQ: f64 = 1.0,  // Node2Vec q
}

pub struct WalkCorpus {
    pub walks: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)) = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty,

    pub static fn init(): WalkCorpus {
        return WalkCorpus{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.walks.items.len) {
            _.walks.items[i].deinit(allocator);
            i += 1;
        }
        _.walks.deinit(allocator);
    }

    pub fn totalSteps(): usize {
        let s: usize = 0;
        for (w of _.walks.items) s += w.items.len;
        return s;
    }
}

fn hasEdgeBetween(store: *const GraphStore, scope: *const Collection, u: usize, v: usize, directed: bool): bool {
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const edge = &store.elements.items[eIdx];
        if (edge.removed || !scope.contains(eIdx)) continue;
        if (directed) {
            if (edge.sourceIdx == u && edge.targetIdx == v) return true;
        } else {
            if ((edge.sourceIdx == u && edge.targetIdx == v) || (edge.sourceIdx == v && edge.targetIdx == u)) return true;
        }
    }
    return false;
}

/// Generate a single Node2Vec / random walk starting at `startIdx`.
pub fn generateSingleWalk(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    startIdx: usize,
    opts: RandomWalkOptions,
    rng: *Rng,
): !std.ArrayListUnmanaged(usize) {
    let walk = std.ArrayListUnmanaged(usize).empty;
    errdefer walk.deinit(allocator);
    if (startIdx >= store.elements.items.len || store.elements.items[startIdx].removed) return walk;

    try walk.append(allocator, startIdx);

    let nbrs = std.ArrayListUnmanaged(usize).empty;
    defer nbrs.deinit(allocator);
    let weights = std.ArrayListUnmanaged(f64).empty;
    defer weights.deinit(allocator);

    let step: usize = 1;
    while (step < opts.walkLength) {
        const cur = walk.items[walk.items.len - 1];
        const prev = if (walk.items.len >= 2) walk.items[walk.items.len - 2] else NO_ELEM;

        nbrs.clearRetainingCapacity();
        weights.clearRetainingCapacity();
        let totalW: f64 = 0.0;

        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            if (opts.directed && edge.sourceIdx != cur) continue;
            const nxt = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
            if (nxt == NO_ELEM || !scope.contains(nxt)) continue;

            let w = @max(defaultEdgeWeight(store, eIdx), 1e-6);
            if (prev != NO_ELEM) {
                if (nxt == prev) {
                    w /= @max(opts.returnParamP, 1e-6);
                } else if (!hasEdgeBetween(store, scope, prev, nxt, opts.directed)) {
                    w /= @max(opts.inOutParamQ, 1e-6);
                }
            }
            try nbrs.append(allocator, nxt);
            try weights.append(allocator, w);
            totalW += w;
        }

        if (nbrs.items.len == 0 || totalW <= 0.0) break;

        let r = rng.nextF64() * totalW;
        let chosen = nbrs.items[nbrs.items.len - 1];
        let i: usize = 0;
        while (i < nbrs.items.len) {
            r -= weights.items[i];
            if (r <= 0.0) {
                chosen = nbrs.items[i];
                break;
            }
            i += 1;
        }
        try walk.append(allocator, chosen);
        step += 1;
    }
    return walk;
}

/// Generate `opts.numWalks` random walks per node in `scope`.
pub fn generateWalkCorpus(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: RandomWalkOptions,
): !WalkCorpus {
    let corpus = WalkCorpus.init();
    errdefer corpus.deinit(allocator);
    let rng = Rng.init(opts.seed);

    let r: usize = 0;
    while (r < opts.numWalks) {
        for (idx of scope.ids.items) {
            if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
                const w = try generateSingleWalk(allocator, store, scope, idx, opts, &rng);
                try corpus.walks.append(allocator, w);
            }
        }
        r += 1;
    }
    return corpus;
}

// ---------------------------------------------------------------------------
// Personalized PageRank / Random Walk with Restart (RWR)
// ---------------------------------------------------------------------------

pub struct RwrOptions {
    pub restartProb: f64 = 0.15,
    pub maxIterations: usize = 100,
    pub tolerance: f64 = 1e-6,
    pub directed: bool = false,
}

pub struct RwrResult {
    pub scores: []f64 = &.{},
    pub iterations: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.scores.len > 0) unsafe { allocator.free(_.scores); }
    }

    pub fn scoreOf(nodeIdx: usize): f64 {
        if (nodeIdx >= _.scores.len) return 0.0;
        return _.scores[nodeIdx];
    }
}

pub fn randomWalkWithRestart(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    seedNodes: *const Collection,
    opts: RwrOptions,
): !RwrResult {
    const n = store.elements.items.len;
    let scores = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(scores); } }
    @memset(scores, 0.0);

    let restartVec = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(restartVec); } }
    @memset(restartVec, 0.0);

    let seedCount: usize = 0;
    for (idx of seedNodes.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode() && scope.contains(idx)) {
            restartVec[idx] = 1.0;
            seedCount += 1;
        }
    }
    if (seedCount == 0) return RwrResult{ scores: scores, iterations: 0 };

    const invSeeds = 1.0 / @as(f64, @floatFromInt(seedCount));
    let nodes = ManagedVec<usize>.init(allocator);
    let outWeight = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(outWeight); } }
    @memset(outWeight, 0.0);

    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
            restartVec[idx] *= invSeeds;
            scores[idx] = restartVec[idx];

            let sumW: f64 = 0.0;
            for (eIdx of store.elements.items[idx].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (opts.directed && edge.sourceIdx != idx) continue;
                const v = if (edge.sourceIdx == idx) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    sumW += @max(defaultEdgeWeight(store, eIdx), 1e-6);
                }
            }
            outWeight[idx] = sumW;
        }
    }

    let nextScores = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nextScores); } }

    const alpha = opts.restartProb;
    const walkProb = 1.0 - alpha;
    let iter: usize = 0;

    while (iter < opts.maxIterations) {
        for (u of nodes.items) {
            nextScores[u] = alpha * restartVec[u];
        }

        let danglingMass: f64 = 0.0;
        for (u of nodes.items) {
            if (outWeight[u] <= 0.0) {
                danglingMass += scores[u];
                continue;
            }
            const share = walkProb * scores[u] / outWeight[u];
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                if (opts.directed && edge.sourceIdx != u) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    nextScores[v] += share * @max(defaultEdgeWeight(store, eIdx), 1e-6);
                }
            }
        }

        if (danglingMass > 0.0) {
            for (u of nodes.items) {
                nextScores[u] += walkProb * danglingMass * restartVec[u];
            }
        }

        let diff: f64 = 0.0;
        for (u of nodes.items) {
            diff += absF64(nextScores[u] - scores[u]);
            scores[u] = nextScores[u];
        }
        iter += 1;
        if (diff < opts.tolerance) break;
    }

    return RwrResult{ scores: scores, iterations: iter };
}

// ---------------------------------------------------------------------------
// Heat Kernel Graph Diffusion (explicit Euler integration of dH/dt = -L H)
// ---------------------------------------------------------------------------

pub fn heatKernelDiffusion(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    initialHeat: []const f64,
    timeT: f64,
    steps: usize,
): ![]f64 {
    const n = store.elements.items.len;
    let heat = try unsafe { allocator.alloc(f64, n) };
    errdefer { unsafe { allocator.free(heat); } }
    @memset(heat, 0.0);
    const copyLen = @min(n, initialHeat.len);
    @memcpy(heat[0..copyLen], initialHeat[0..copyLen]);

    let nextHeat = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nextHeat); } }

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < n && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    const numSteps = @max(steps, @as(usize, 1));
    const dt = timeT / @as(f64, @floatFromInt(numSteps));

    let s: usize = 0;
    while (s < numSteps) {
        @memcpy(nextHeat, heat);
        for (u of nodes.items) {
            let degSum: f64 = 0.0;
            let nbrSum: f64 = 0.0;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v)) {
                    const w = @max(defaultEdgeWeight(store, eIdx), 1e-6);
                    degSum += w;
                    nbrSum += w * heat[v];
                }
            }
            if (degSum > 0.0) {
                // Normalized Laplacian step: dH_u/dt = (nbrSum / degSum) - H_u
                nextHeat[u] = heat[u] + dt * ((nbrSum / degSum) - heat[u]);
            }
        }
        @memcpy(heat, nextHeat);
        s += 1;
    }
    return heat;
}

// ---------------------------------------------------------------------------
// SimRank Node-Pair Structural Similarity
// ---------------------------------------------------------------------------

pub struct SimRankResult {
    pub nodeIds: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub matrix: []f64 = &.{},
    pub numNodes: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.matrix.len > 0) unsafe { allocator.free(_.matrix); }
    }

    pub fn similarity(uIdx: usize, vIdx: usize): f64 {
        if (uIdx >= _.elemToDense.len || vIdx >= _.elemToDense.len) return 0.0;
        const du = _.elemToDense[uIdx];
        const dv = _.elemToDense[vIdx];
        if (du == NO_ELEM || dv == NO_ELEM) return 0.0;
        return _.matrix[du * _.numNodes + dv];
    }
}

pub fn simRank(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    decayC: f64,
    iterations: usize,
): !SimRankResult {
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

    let mat = try unsafe { allocator.alloc(f64, n * n) };
    errdefer { unsafe { allocator.free(mat); } }
    let nextMat = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(nextMat); } }
    @memset(mat, 0.0);

    let i: usize = 0;
    while (i < n) {
        mat[i * n + i] = 1.0;
        i += 1;
    }

    // Build incoming neighbor lists
    let inNbrs = try unsafe { allocator.alloc(std.ArrayListUnmanaged(usize), n) };
    defer {
        let k: usize = 0;
        while (k < n) {
            inNbrs[k].deinit(allocator);
            k += 1;
        }
        unsafe { allocator.free(inNbrs); }
    }
    i = 0;
    while (i < n) {
        inNbrs[i] = std.ArrayListUnmanaged(usize).empty;
        const uElem = nodeIds[i];
        for (eIdx of store.elements.items[uElem].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
            const other = if (edge.sourceIdx == uElem) edge.targetIdx else edge.sourceIdx;
            if (other != NO_ELEM && elemToDense[other] != NO_ELEM) {
                try inNbrs[i].append(allocator, elemToDense[other]);
            }
        }
        i += 1;
    }

    let iter: usize = 0;
    while (iter < iterations) {
        @memset(nextMat, 0.0);
        let a: usize = 0;
        while (a < n) {
            nextMat[a * n + a] = 1.0;
            let b = a + 1;
            while (b < n) {
                const na = inNbrs[a].items;
                const nb = inNbrs[b].items;
                if (na.len > 0 && nb.len > 0) {
                    let sum: f64 = 0.0;
                    for (ia of na) {
                        for (ib of nb) {
                            sum += mat[ia * n + ib];
                        }
                    }
                    const val = (decayC * sum) / @as(f64, @floatFromInt(na.len * nb.len));
                    nextMat[a * n + b] = val;
                    nextMat[b * n + a] = val;
                }
                b += 1;
            }
            a += 1;
        }
        @memcpy(mat, nextMat);
        iter += 1;
    }

    return SimRankResult{
        nodeIds: nodeIds,
        elemToDense: elemToDense,
        matrix: mat,
        numNodes: n,
    };
}

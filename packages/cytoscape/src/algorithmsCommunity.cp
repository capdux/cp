// Cytoscape Community Detection & Cluster Quality Evaluation:
// Louvain Modularity Optimization, Conductance, Cut Ratio, and Rand Index / Adjusted Rand Index (ARI)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { absF64 } from "./util.cp";

pub struct LouvainResult {
    pub communities: []usize = &.{},
    pub modularity: f64 = 0.0,
    pub numCommunities: usize = 0,
    pub passes: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.communities.len > 0) unsafe { allocator.free(_.communities); }
    }

    pub fn communityOf(nodeIdx: usize): usize {
        if (nodeIdx >= _.communities.len) return 0;
        return _.communities[nodeIdx];
    }
}

/// Louvain modularity maximization (local greedy community assignment optimizing Newman-Girvan Q).
pub fn louvainCommunities(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    maxPasses: usize,
): !LouvainResult {
    const n = store.elements.items.len;
    let comm = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(comm); } }

    let nodes = ManagedVec<usize>.init(allocator);
    let nodeWeight = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(nodeWeight); } }
    @memset(nodeWeight, 0.0);

    let totalWeight: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        comm[i] = i;
        i += 1;
    }

    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed) continue;
        if (store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        } else {
            const e = &store.elements.items[idx];
            if (e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM && scope.contains(e.sourceIdx) && scope.contains(e.targetIdx)) {
                const w = @max(defaultEdgeWeight(store, idx), 0.0);
                nodeWeight[e.sourceIdx] += w;
                nodeWeight[e.targetIdx] += w;
                totalWeight += w;
            }
        }
    }

    if (nodes.items.len == 0 || totalWeight <= 1e-12) {
        return LouvainResult{ communities: comm, modularity: 0.0, numCommunities: nodes.items.len, passes: 0 };
    }

    const twoM = 2.0 * totalWeight;
    let commTotWeight = try unsafe { allocator.alloc(f64, n) };
    defer { unsafe { allocator.free(commTotWeight); } }
    @memcpy(commTotWeight, nodeWeight);

    let pass: usize = 0;
    while (pass < maxPasses) {
        let movedAny = false;
        for (u of nodes.items) {
            const curComm = comm[u];
            const ku = nodeWeight[u];

            // Remove u from curComm temporarily
            commTotWeight[curComm] -= ku;

            let bestComm = curComm;
            let bestGain: f64 = 0.0;

            // Evaluate candidate neighbor communities
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v == NO_ELEM || !scope.contains(v)) continue;
                const candComm = comm[v];

                // Compute weight of edges from u into candComm
                let kiIn: f64 = 0.0;
                for (e2 of store.elements.items[u].incidentEdges.items) {
                    const edge2 = &store.elements.items[e2];
                    if (edge2.removed || !scope.contains(e2) || edge2.isLoop()) continue;
                    const v2 = if (edge2.sourceIdx == u) edge2.targetIdx else edge2.sourceIdx;
                    if (v2 != NO_ELEM && scope.contains(v2) && comm[v2] == candComm) {
                        kiIn += @max(defaultEdgeWeight(store, e2), 0.0);
                    }
                }
                const sigmaTot = commTotWeight[candComm];
                const gain = (kiIn / totalWeight) - (sigmaTot * ku) / (twoM * totalWeight);
                if (gain > bestGain + 1e-12) {
                    bestGain = gain;
                    bestComm = candComm;
                }
            }

            comm[u] = bestComm;
            commTotWeight[bestComm] += ku;
            if (bestComm != curComm) movedAny = true;
        }
        pass += 1;
        if (!movedAny) break;
    }

    // Relabel communities densely 0..K-1 and compute final modularity Q
    let denseMap = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(denseMap); } }
    @memset(denseMap, NO_ELEM);
    let nextLabel: usize = 0;
    for (u of nodes.items) {
        const c = comm[u];
        if (denseMap[c] == NO_ELEM) {
            denseMap[c] = nextLabel;
            nextLabel += 1;
        }
        comm[u] = denseMap[c];
    }

    let q: f64 = 0.0;
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        if (comm[e.sourceIdx] == comm[e.targetIdx]) {
            const w = @max(defaultEdgeWeight(store, idx), 0.0);
            q += 2.0 * w;
        }
    }
    let cSumSq: f64 = 0.0;
    let cIdx: usize = 0;
    while (cIdx < nextLabel) {
        let vol: f64 = 0.0;
        for (u of nodes.items) {
            if (comm[u] == cIdx) vol += nodeWeight[u];
        }
        cSumSq += (vol * vol) / twoM;
        cIdx += 1;
    }
    const finalQ = (q - cSumSq) / twoM;

    return LouvainResult{
        communities: comm,
        modularity: finalQ,
        numCommunities: nextLabel,
        passes: pass,
    };
}

/// Conductance of a node subset S: cut(S, V\S) / min(vol(S), vol(V\S)).
pub fn clusterConductance(store: *const GraphStore, scope: *const Collection, cluster: *const Collection): f64 {
    let cutW: f64 = 0.0;
    let volS: f64 = 0.0;
    let volTotal: f64 = 0.0;

    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const w = @max(defaultEdgeWeight(store, idx), 0.0);
        const uIn = cluster.contains(e.sourceIdx);
        const vIn = cluster.contains(e.targetIdx);
        volTotal += 2.0 * w;
        if (uIn) volS += w;
        if (vIn) volS += w;
        if (uIn != vIn) cutW += w;
    }

    const volComp = volTotal - volS;
    const denom = @min(volS, volComp);
    if (denom <= 1e-12) return 0.0;
    return cutW / denom;
}

/// Rand Index in [0, 1] comparing two node partition labelings over `nodeIds`.
pub fn randIndex(nodeIds: []const usize, labelsA: []const usize, labelsB: []const usize): f64 {
    const n = nodeIds.len;
    if (n < 2) return 1.0;
    let agree: usize = 0;
    let total: usize = 0;
    let i: usize = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            const u = nodeIds[i];
            const v = nodeIds[j];
            const sameA = labelsA[u] == labelsA[v];
            const sameB = labelsB[u] == labelsB[v];
            if (sameA == sameB) agree += 1;
            total += 1;
            j += 1;
        }
        i += 1;
    }
    return @as(f64, @floatFromInt(agree)) / @as(f64, @floatFromInt(total));
}

// Cytoscape Graph Query Builder, Ego-Network Extraction, Graph Diff, and Summary Analytics
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { components as findComponents, computeDegreeStats } from "./collectionTraversing.cp";
import { graphDensity } from "./algorithmsSubgraph.cp";
import { clusteringCoefficients } from "./algorithmsFlowMatch.cp";

pub struct GraphSummary {
    pub nodeCount: usize = 0,
    pub edgeCount: usize = 0,
    pub componentCount: usize = 0,
    pub density: f64 = 0.0,
    pub avgDegree: f64 = 0.0,
    pub minDegree: usize = 0,
    pub maxDegree: usize = 0,
    pub triangleCount: usize = 0,
    pub avgClustering: f64 = 0.0,
    pub selfLoopCount: usize = 0,
    pub compoundParentCount: usize = 0,
}

/// Compute comprehensive structural summary statistics for a graph or subgraph `scope`.
pub fn summarizeGraph(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !GraphSummary {
    let summary = GraphSummary{};
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode()) {
            summary.nodeCount += 1;
            if (elem.isParent()) summary.compoundParentCount += 1;
        } else {
            summary.edgeCount += 1;
            if (elem.isLoop()) summary.selfLoopCount += 1;
        }
    }

    summary.density = graphDensity(store, scope, false);
    const degStats = computeDegreeStats(store, scope, false);
    summary.minDegree = degStats.minDegree;
    summary.maxDegree = degStats.maxDegree;
    if (summary.nodeCount > 0) {
        summary.avgDegree = @as(f64, @floatFromInt(degStats.totalDegree)) / @as(f64, @floatFromInt(summary.nodeCount));
    }

    let comps = try findComponents(allocator, store, scope);
    summary.componentCount = comps.items.len;
    let k: usize = 0;
    while (k < comps.items.len) {
        comps.items[k].deinit(allocator);
        k += 1;
    }
    comps.deinit(allocator);

    let cc = try clusteringCoefficients(allocator, store, scope);
    defer cc.deinit(allocator);
    summary.triangleCount = cc.totalTriangles;
    summary.avgClustering = cc.averageClustering;

    return summary;
}

/// Extract the k-hop ego network around `centerIdx` (all nodes within `k` hops + all induced edges between them).
pub fn extractEgoNetwork(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    centerIdx: usize,
    maxHops: usize,
    directed: bool,
): !Collection {
    const n = store.elements.items.len;
    let ego = Collection.empty();
    errdefer ego.deinit(allocator);
    if (centerIdx >= n || store.elements.items[centerIdx].removed || !scope.contains(centerIdx)) return ego;

    let distArr = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(distArr); } }
    @memset(distArr, NO_ELEM);

    let queue = ManagedVec<usize>.init(allocator);

    distArr[centerIdx] = 0;
    * = try ego.addIndex(allocator, centerIdx);
    try queue.push(centerIdx);

    let head: usize = 0;
    while (head < queue.items.len) {
        const u = queue.items[head];
        head += 1;
        if (distArr[u] >= maxHops) continue;

        for (eIdx of store.elements.items[u].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (directed && edge.sourceIdx != u) continue;
            const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
            if (v == NO_ELEM || !scope.contains(v)) continue;
            if (distArr[v] == NO_ELEM) {
                distArr[v] = distArr[u] + 1;
                * = try ego.addIndex(allocator, v);
                try queue.push(v);
            }
        }
    }

    // Add all induced edges whose endpoints are both inside `ego`
    for (idx of scope.ids.items) {
        if (idx >= n || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const edge = &store.elements.items[idx];
        if (ego.contains(edge.sourceIdx) && ego.contains(edge.targetIdx)) {
            * = try ego.addIndex(allocator, idx);
        }
    }
    return ego;
}

/// Graph structural diff comparing two `GraphStore` instances by element ID.
pub struct GraphDiff {
    pub addedIds: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub removedIds: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub commonCount: usize = 0,

    pub static fn init(): GraphDiff {
        return GraphDiff{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.addedIds.items) unsafe { allocator.free(s); }
        _.addedIds.deinit();
        for (s of _.removedIds.items) unsafe { allocator.free(s); }
        _.removedIds.deinit();
    }

    pub fn isIdentical(): bool {
        return _.addedIds.items.len == 0 && _.removedIds.items.len == 0;
    }
}

pub fn diffGraphs(allocator: std.mem.Allocator, before: *const GraphStore, after: *const GraphStore): !GraphDiff {
    let diff = GraphDiff{
        addedIds: ManagedVec<[]u8>.init(allocator),
        removedIds: ManagedVec<[]u8>.init(allocator),
    };
    errdefer diff.deinit(allocator);

    for (elem of before.elements.items) {
        if (elem.removed) continue;
        if (after.getIndexById(elem.id) == null) {
            try diff.removedIds.push(try unsafe { allocator.dupe(u8, elem.id) });
        } else {
            diff.commonCount += 1;
        }
    }
    for (elem of after.elements.items) {
        if (elem.removed) continue;
        if (before.getIndexById(elem.id) == null) {
            try diff.addedIds.push(try unsafe { allocator.dupe(u8, elem.id) });
        }
    }
    return diff;
}

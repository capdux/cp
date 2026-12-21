// Cytoscape Network Science Statistics:
// Degree Distribution & Shannon Entropy, Wiener Index, Average Shortest Path Length, and Global Efficiency
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { floydWarshall, FloydWarshallOptions } from "./algorithmsShortestPath.cp";

pub struct DegreeDistribution {
    pub counts: []usize = &.{}, // counts[d] = number of nodes with degree d
    pub maxDegree: usize = 0,
    pub shannonEntropy: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.counts.len > 0) unsafe { allocator.free(_.counts); }
    }
}

/// Compute the degree histogram and Shannon entropy H = -sum p(k) log2 p(k) of `scope`.
pub fn computeDegreeDistribution(allocator: std.mem.Allocator, store: *const GraphStore, scope: *const Collection): !DegreeDistribution {
    let maxDeg: usize = 0;
    let nodeCount: usize = 0;
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            nodeCount += 1;
            const d = store.nodeDegree(idx, false);
            if (d > maxDeg) maxDeg = d;
        }
    }

    let counts = try unsafe { allocator.alloc(usize, maxDeg + 1) };
    @memset(counts, 0);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            const d = store.nodeDegree(idx, false);
            counts[d] += 1;
        }
    }

    let entropy: f64 = 0.0;
    if (nodeCount > 0) {
        const nf = @as(f64, @floatFromInt(nodeCount));
        for (c of counts) {
            if (c > 0) {
                const p = @as(f64, @floatFromInt(c)) / nf;
                entropy -= p * std.math.log2(p);
            }
        }
    }

    return DegreeDistribution{
        counts: counts,
        maxDegree: maxDeg,
        shannonEntropy: entropy,
    };
}

pub struct PathDistanceStats {
    pub wienerIndex: f64 = 0.0,
    pub averageShortestPathLength: f64 = 0.0,
    pub globalEfficiency: f64 = 0.0,
    pub reachablePairs: usize = 0,
}

/// Compute Wiener index, average shortest path length, and Latora-Marchiori global efficiency.
pub fn computePathDistanceStats(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !PathDistanceStats {
    let fw = try floydWarshall(allocator, store, scope, FloydWarshallOptions{ directed: directed });
    defer fw.deinit(allocator);

    const n = fw.numNodes;
    let stats = PathDistanceStats{};
    if (n < 2) return stats;

    let distSum: f64 = 0.0;
    let invSum: f64 = 0.0;
    let pairs: usize = 0;

    let i: usize = 0;
    while (i < n) {
        let j: usize = 0;
        while (j < n) {
            if (i != j) {
                const d = fw.distMatrix[i * n + j];
                if (!std.math.isInf(d) && d > 0.0) {
                    distSum += d;
                    invSum += 1.0 / d;
                    pairs += 1;
                }
            }
            j += 1;
        }
        i += 1;
    }

    stats.reachablePairs = if (directed) pairs else pairs / 2;
    stats.wienerIndex = if (directed) distSum else distSum * 0.5;
    if (pairs > 0) {
        stats.averageShortestPathLength = distSum / @as(f64, @floatFromInt(pairs));
    }
    const maxPairs = @as(f64, @floatFromInt(n * (n - 1)));
    stats.globalEfficiency = invSum / maxPairs;
    return stats;
}

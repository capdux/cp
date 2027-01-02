// Cytoscape Advanced Matching & Connectivity Algorithms:
// Hungarian (Kuhn-Munkres) Maximum-Weight Bipartite Assignment O(N^3),
// Edge-Disjoint Path Count, and Gomory-Hu Cut Tree
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { edmondsKarpMaxFlow } from "./algorithmsFlowMatch.cp";
import { absF64 } from "./util.cp";

// ---------------------------------------------------------------------------
// 1. Hungarian Algorithm (Kuhn-Munkres O(N^3) Minimum-Cost / Maximum-Weight Assignment)
// ---------------------------------------------------------------------------

pub struct AssignmentResult {
    pub rowToCol: []usize = &.{},
    pub totalCost: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.rowToCol.len > 0) unsafe { allocator.free(_.rowToCol); }
    }
}

/// Solve the N x N linear assignment problem minimizing `sum_i costMatrix[i * n + rowToCol[i]]`.
pub fn hungarianMinCost(allocator: std.mem.Allocator, costMatrix: []const f64, n: usize): !AssignmentResult {
    let rowToCol = try unsafe { allocator.alloc(usize, n) };
    errdefer { unsafe { allocator.free(rowToCol); } }
    @memset(rowToCol, NO_ELEM);
    if (n == 0) return AssignmentResult{ rowToCol: rowToCol, totalCost: 0.0 };

    // 1-based potentials and matching arrays (Jonker-Volgenant / Kuhn-Munkres standard O(N^3))
    let u = try unsafe { allocator.alloc(f64, n + 1) };
    defer { unsafe { allocator.free(u); } }
    let v = try unsafe { allocator.alloc(f64, n + 1) };
    defer { unsafe { allocator.free(v); } }
    let p = try unsafe { allocator.alloc(usize, n + 1) };
    defer { unsafe { allocator.free(p); } }
    let way = try unsafe { allocator.alloc(usize, n + 1) };
    defer { unsafe { allocator.free(way); } }
    let minv = try unsafe { allocator.alloc(f64, n + 1) };
    defer { unsafe { allocator.free(minv); } }
    let used = try unsafe { allocator.alloc(bool, n + 1) };
    defer { unsafe { allocator.free(used); } }

    @memset(u, 0.0);
    @memset(v, 0.0);
    @memset(p, 0);
    @memset(way, 0);

    let i: usize = 1;
    while (i <= n) {
        p[0] = i;
        let j0: usize = 0;
        @memset(minv, std.math.inf(f64));
        @memset(used, false);

        while (true) {
            used[j0] = true;
            const row0 = p[j0];
            let delta: f64 = std.math.inf(f64);
            let j1: usize = 0;

            let j: usize = 1;
            while (j <= n) {
                if (!used[j]) {
                    const cur = costMatrix[(row0 - 1) * n + (j - 1)] - u[row0] - v[j];
                    if (cur < minv[j]) {
                        minv[j] = cur;
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
                j += 1;
            }

            j = 0;
            while (j <= n) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
                j += 1;
            }

            j0 = j1;
            if (p[j0] == 0) break;
        }

        while (true) {
            const j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
            if (j0 == 0) break;
        }
        i += 1;
    }

    let total: f64 = 0.0;
    let j: usize = 1;
    while (j <= n) {
        if (p[j] > 0 && p[j] <= n) {
            const r = p[j] - 1;
            const c = j - 1;
            rowToCol[r] = c;
            total += costMatrix[r * n + c];
        }
        j += 1;
    }
    return AssignmentResult{ rowToCol: rowToCol, totalCost: total };
}

/// Solve maximum-weight N x N assignment by negating weights and running `hungarianMinCost`.
pub fn hungarianMaxWeight(allocator: std.mem.Allocator, weightMatrix: []const f64, n: usize): !AssignmentResult {
    let neg = try unsafe { allocator.alloc(f64, n * n) };
    defer { unsafe { allocator.free(neg); } }
    let i: usize = 0;
    while (i < n * n) {
        neg[i] = -weightMatrix[i];
        i += 1;
    }
    let res = try hungarianMinCost(allocator, neg, n);
    res.totalCost = -res.totalCost;
    return res;
}

// ---------------------------------------------------------------------------
// 2. Gomory-Hu All-Pairs Minimum Cut Tree (n - 1 max-flow calls)
// ---------------------------------------------------------------------------

pub struct GomoryHuEdge {
    pub uElemIdx: usize,
    pub vElemIdx: usize,
    pub cutWeight: f64,
}

pub struct GomoryHuTree {
    pub edges: ManagedVec<GomoryHuEdge> = ManagedVec<GomoryHuEdge>.init(std.heap.page_allocator),

    pub static fn init(): GomoryHuTree {
        return GomoryHuTree{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.edges.deinit();
    }

    /// Global minimum cut weight equals the minimum edge weight in the Gomory-Hu tree.
    pub fn globalMinCutWeight(): f64 {
        if (_.edges.items.len == 0) return 0.0;
        let best: f64 = std.math.inf(f64);
        for (e of _.edges.items) {
            if (e.cutWeight < best) best = e.cutWeight;
        }
        return best;
    }
}

pub fn buildGomoryHuTree(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
): !GomoryHuTree {
    let tree = GomoryHuTree{ edges: ManagedVec<GomoryHuEdge>.init(allocator) };
    errdefer tree.deinit(allocator);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try nodes.push(idx);
        }
    }

    const n = nodes.items.len;
    if (n < 2) return tree;

    let parent = try unsafe { allocator.alloc(usize, n) };
    defer { unsafe { allocator.free(parent); } }
    @memset(parent, 0);

    let i: usize = 1;
    while (i < n) {
        const s = nodes.items[i];
        const t = nodes.items[parent[i]];
        let mf = try edmondsKarpMaxFlow(allocator, store, scope, s, t, false);
        defer mf.deinit(allocator);

        try tree.edges.push(GomoryHuEdge{
            uElemIdx: s,
            vElemIdx: t,
            cutWeight: mf.maxFlow,
        });

        let j = i + 1;
        while (j < n) {
            if (parent[j] == parent[i] && mf.sourceSideCut.contains(nodes.items[j])) {
                parent[j] = i;
            }
            j += 1;
        }
        i += 1;
    }
    return tree;
}

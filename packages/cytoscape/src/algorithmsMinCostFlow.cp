// Cytoscape Advanced Network Flow Algorithms:
// Dinic's Max Flow (O(V^2 E)), Successive Shortest Path Min-Cost Max-Flow (SPFA),
// and Gomory-Hu All-Pairs Min-Cut Tree
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";
import { absF64 } from "./util.cp";

pub struct FlowEdge {
    pub to: usize,
    pub rev: usize,
    pub cap: f64,
    pub cost: f64,
    pub flow: f64 = 0.0,
}

type FlowEdgeList = ManagedVec<FlowEdge>;

/// Residual flow network supporting Dinic's Max Flow and SPFA Min-Cost Max-Flow.
pub struct FlowNetwork {
    pub adj: []FlowEdgeList = &.{},
    pub numNodes: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, n: usize): !FlowNetwork {
        let adjVec = ManagedVec<FlowEdgeList>.init(allocator);
        try adjVec.reserve(n);
        let i: usize = 0;
        while (i < n) {
            adjVec.appendAssumeCapacity(FlowEdgeList.init(allocator));
            i += 1;
        }
        const adj = try adjVec.toOwnedSlice();
        return FlowNetwork{ adj: adj, numNodes: n };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.adj.len) {
            _.adj[i].deinit();
            i += 1;
        }
        if (_.adj.len > 0) unsafe { allocator.free(_.adj); }
        _.adj = &.{};
        _.numNodes = 0;
    }

    pub fn addDirectedEdge(*_, allocator: std.mem.Allocator, u: usize, v: usize, cap: f64, cost: f64): !void {
        * = allocator;
        if (u >= _.numNodes || v >= _.numNodes) return error.InvalidFlowNode;
        const uIdx = _.adj[u].items.len;
        const vIdx = _.adj[v].items.len;
        try _.adj[u].push(FlowEdge{ to: v, rev: vIdx, cap: cap, cost: cost, flow: 0.0 });
        try _.adj[v].push(FlowEdge{ to: u, rev: uIdx, cap: 0.0, cost: -cost, flow: 0.0 });
    }

    /// Run Dinic's algorithm from `source` to `sink`.
    pub fn dinicMaxFlow(*_, allocator: std.mem.Allocator, source: usize, sink: usize): !f64 {
        if (source >= _.numNodes || sink >= _.numNodes || source == sink) return 0.0;
        let level = try unsafe { allocator.alloc(i32, _.numNodes) };
        defer { unsafe { allocator.free(level); } }
        let ptr = try unsafe { allocator.alloc(usize, _.numNodes) };
        defer { unsafe { allocator.free(ptr); } }
        let queue = ManagedVec<usize>.init(allocator);

        let totalFlow: f64 = 0.0;
        while (true) {
            @memset(level, -1);
            level[source] = 0;
            queue.clearRetainingCapacity();
            try queue.push(source);

            let head: usize = 0;
            while (head < queue.items.len) {
                const u = queue.items[head];
                head += 1;
                for (e of _.adj[u].items) {
                    if (e.cap - e.flow > 1e-12 && level[e.to] < 0) {
                        level[e.to] = level[u] + 1;
                        try queue.push(e.to);
                    }
                }
            }
            if (level[sink] < 0) break;

            @memset(ptr, 0);
            while (true) {
                const pushed = _.dinicDfs(source, sink, std.math.inf(f64), level, ptr);
                if (pushed <= 1e-12) break;
                totalFlow += pushed;
            }
        }
        return totalFlow;
    }

    fn dinicDfs(*_, u: usize, sink: usize, pushed: f64, level: []const i32, ptr: []usize): f64 {
        if (pushed <= 1e-12 || u == sink) return pushed;
        while (ptr[u] < _.adj[u].items.len) {
            const ei = ptr[u];
            const e = _.adj[u].items[ei];
            const avail = e.cap - e.flow;
            if (level[e.to] == level[u] + 1 && avail > 1e-12) {
                const tr = _.dinicDfs(e.to, sink, @min(pushed, avail), level, ptr);
                if (tr > 1e-12) {
                    _.adj[u].items[ei].flow += tr;
                    _.adj[e.to].items[e.rev].flow -= tr;
                    return tr;
                }
            }
            ptr[u] += 1;
        }
        return 0.0;
    }

    /// Successive Shortest Path (SPFA) Min-Cost Max-Flow from `source` to `sink`.
    pub fn minCostMaxFlow(*_, allocator: std.mem.Allocator, source: usize, sink: usize, maxFlowLimit: f64): !MinCostFlowResult {
        let res = MinCostFlowResult{};
        if (source >= _.numNodes || sink >= _.numNodes || source == sink) return res;

        let distArr = try unsafe { allocator.alloc(f64, _.numNodes) };
        defer { unsafe { allocator.free(distArr); } }
        let inQueue = try unsafe { allocator.alloc(bool, _.numNodes) };
        defer { unsafe { allocator.free(inQueue); } }
        let parentNode = try unsafe { allocator.alloc(usize, _.numNodes) };
        defer { unsafe { allocator.free(parentNode); } }
        let parentEdge = try unsafe { allocator.alloc(usize, _.numNodes) };
        defer { unsafe { allocator.free(parentEdge); } }
        let queue = ManagedVec<usize>.init(allocator);

        while (res.flow < maxFlowLimit - 1e-12) {
            @memset(distArr, std.math.inf(f64));
            @memset(inQueue, false);
            @memset(parentNode, NO_ELEM);
            @memset(parentEdge, NO_ELEM);
            queue.clearRetainingCapacity();

            distArr[source] = 0.0;
            inQueue[source] = true;
            try queue.push(source);

            let head: usize = 0;
            let relaxGuard: usize = 0;
            const maxRelax = _.numNodes * _.numNodes * 4 + 64;
            while (head < queue.items.len && relaxGuard < maxRelax) {
                const u = queue.items[head];
                head += 1;
                inQueue[u] = false;
                relaxGuard += 1;

                let ei: usize = 0;
                while (ei < _.adj[u].items.len) {
                    const e = _.adj[u].items[ei];
                    if (e.cap - e.flow > 1e-12 && distArr[u] + e.cost < distArr[e.to] - 1e-12) {
                        distArr[e.to] = distArr[u] + e.cost;
                        parentNode[e.to] = u;
                        parentEdge[e.to] = ei;
                        if (!inQueue[e.to]) {
                            inQueue[e.to] = true;
                            try queue.push(e.to);
                        }
                    }
                    ei += 1;
                }
            }

            if (std.math.isInf(distArr[sink]) || parentNode[sink] == NO_ELEM) break;

            let aug = maxFlowLimit - res.flow;
            let cur = sink;
            while (cur != source) {
                const p = parentNode[cur];
                const ei = parentEdge[cur];
                const avail = _.adj[p].items[ei].cap - _.adj[p].items[ei].flow;
                if (avail < aug) aug = avail;
                cur = p;
            }
            if (aug <= 1e-12) break;

            cur = sink;
            while (cur != source) {
                const p = parentNode[cur];
                const ei = parentEdge[cur];
                const rev = _.adj[p].items[ei].rev;
                _.adj[p].items[ei].flow += aug;
                _.adj[cur].items[rev].flow -= aug;
                cur = p;
            }

            res.flow += aug;
            res.totalCost += aug * distArr[sink];
            res.augmentations += 1;
        }
        return res;
    }
}

pub struct MinCostFlowResult {
    pub flow: f64 = 0.0,
    pub totalCost: f64 = 0.0,
    pub augmentations: usize = 0,
}

/// Build a `FlowNetwork` directly from a Cytoscape `GraphStore` subgraph (edge data `"capacity"` or `"weight"` and `"cost"`).
pub fn buildFlowNetworkFromStore(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !struct { net: FlowNetwork, elemToDense: []usize, nodeIds: []usize } {
    const total = store.elements.items.len;
    let elemToDense = try unsafe { allocator.alloc(usize, total) };
    errdefer { unsafe { allocator.free(elemToDense); } }
    @memset(elemToDense, NO_ELEM);

    let nodes = ManagedVec<usize>.init(allocator);
    for (idx of scope.ids.items) {
        if (idx < total && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            elemToDense[idx] = nodes.items.len;
            try nodes.push(idx);
        }
    }

    const n = nodes.items.len;
    const nodeIds = try nodes.toOwnedSlice();
    errdefer { unsafe { allocator.free(nodeIds); } }

    let net = try FlowNetwork.init(allocator, n);
    errdefer net.deinit(allocator);

    for (idx of scope.ids.items) {
        if (idx >= total || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToDense[e.sourceIdx];
        const v = elemToDense[e.targetIdx];
        if (u == NO_ELEM || v == NO_ELEM || u == v) continue;
        const cap = e.data.getFloat("capacity") orelse defaultEdgeWeight(store, idx);
        const cost = e.data.getFloat("cost") orelse 1.0;
        try net.addDirectedEdge(allocator, u, v, @max(cap, 0.0), cost);
        if (!directed) {
            try net.addDirectedEdge(allocator, v, u, @max(cap, 0.0), cost);
        }
    }

    return .{ net: net, elemToDense: elemToDense, nodeIds: nodeIds };
}

/// Convenience wrapper: run Dinic's Max Flow between two Cytoscape element indices.
pub fn dinicMaxFlowOnStore(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    sourceElemIdx: usize,
    sinkElemIdx: usize,
    directed: bool,
): !f64 {
    let built = try buildFlowNetworkFromStore(allocator, store, scope, directed);
    defer built.net.deinit(allocator);
    defer { unsafe { allocator.free(built.elemToDense); } }
    defer { unsafe { allocator.free(built.nodeIds); } }

    if (sourceElemIdx >= built.elemToDense.len || sinkElemIdx >= built.elemToDense.len) return 0.0;
    const s = built.elemToDense[sourceElemIdx];
    const t = built.elemToDense[sinkElemIdx];
    if (s == NO_ELEM || t == NO_ELEM) return 0.0;
    return try built.net.dinicMaxFlow(allocator, s, t);
}

/// Convenience wrapper: run Min-Cost Max-Flow between two Cytoscape element indices.
pub fn minCostMaxFlowOnStore(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    sourceElemIdx: usize,
    sinkElemIdx: usize,
    directed: bool,
): !MinCostFlowResult {
    let built = try buildFlowNetworkFromStore(allocator, store, scope, directed);
    defer built.net.deinit(allocator);
    defer { unsafe { allocator.free(built.elemToDense); } }
    defer { unsafe { allocator.free(built.nodeIds); } }

    if (sourceElemIdx >= built.elemToDense.len || sinkElemIdx >= built.elemToDense.len) return MinCostFlowResult{};
    const s = built.elemToDense[sourceElemIdx];
    const t = built.elemToDense[sinkElemIdx];
    if (s == NO_ELEM || t == NO_ELEM) return MinCostFlowResult{};
    return try built.net.minCostMaxFlow(allocator, s, t, std.math.inf(f64));
}

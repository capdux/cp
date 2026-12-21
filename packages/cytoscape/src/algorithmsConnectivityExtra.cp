// Cytoscape Connectivity Decomposition Utilities:
// SCC Condensation DAG Builder and 2-Edge-Connected (Bridge-Block) Components
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";
import { tarjanStronglyConnected } from "./algorithmsSpanningCut.cp";
import { findBridges } from "./algorithmsSubgraph.cp";

/// Build the Condensation DAG of `scope` into `dst`: each Tarjan SCC becomes one node (`scc_0`, `scc_1`, ...),
/// with directed edges between distinct SCCs whenever an original edge crosses them.
pub fn buildSccCondensationDag(
    allocator: std.mem.Allocator,
    src: *const GraphStore,
    scope: *const Collection,
    dst: *GraphStore,
): !usize {
    let scc = try tarjanStronglyConnected(allocator, src, scope);
    defer scc.deinit(allocator);

    const k = scc.components.items.len;
    if (k == 0) return 0;

    const total = src.elements.items.len;
    let nodeToComp = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(nodeToComp); } }
    @memset(nodeToComp, NO_ELEM);

    let compIds = try unsafe { allocator.alloc([]u8, k) };
    defer {
        let ciFree: usize = 0;
        while (ciFree < compIds.len) {
            unsafe { allocator.free(compIds[ciFree]); }
            ciFree += 1;
        }
        unsafe { allocator.free(compIds); }
    }

    let ci: usize = 0;
    while (ci < k) {
        compIds[ci] = try std.fmt.allocPrint(allocator, "scc_{d}", .{ci});
        let cx: f64 = 0.0;
        let cy: f64 = 0.0;
        let cnt: usize = 0;
        for (idx of scc.components.items[ci].ids.items) {
            if (idx < total && src.elements.items[idx].isNode()) {
                nodeToComp[idx] = ci;
                cx += src.elements.items[idx].position.x;
                cy += src.elements.items[idx].position.y;
                cnt += 1;
            }
        }
        const pos = if (cnt > 0)
            Point{ x: cx / @as(f64, @floatFromInt(cnt)), y: cy / @as(f64, @floatFromInt(cnt)) }
        else
            Point.zero();
        const newIdx = try dst.addNode(allocator, compIds[ci], pos, "", "scc");
        try dst.elements.items[newIdx].data.setInt(allocator, "size", @as(i64, @intCast(cnt)));
        ci += 1;
    }

    // Track deduplicated condensation edges in a k x k matrix
    let hasEdge = try unsafe { allocator.alloc(bool, k * k) };
    defer { unsafe { allocator.free(hasEdge); } }
    @memset(hasEdge, false);

    for (idx of scope.ids.items) {
        if (idx >= total || src.elements.items[idx].removed || !src.elements.items[idx].isEdge()) continue;
        const e = &src.elements.items[idx];
        if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const cu = nodeToComp[e.sourceIdx];
        const cv = nodeToComp[e.targetIdx];
        if (cu != NO_ELEM && cv != NO_ELEM && cu != cv && !hasEdge[cu * k + cv]) {
            hasEdge[cu * k + cv] = true;
            * = try dst.addEdge(allocator, "", compIds[cu], compIds[cv], "condensation");
        }
    }
    return k;
}

/// Partition nodes in `scope` into 2-edge-connected components (connected components after removing all bridges).
pub fn twoEdgeConnectedComponents(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
): !std.ArrayListUnmanaged(Collection) {
    let bridges = try findBridges(allocator, store, scope);
    defer bridges.deinit(allocator);

    let result = std.ArrayListUnmanaged(Collection).empty;
    errdefer {
        let i: usize = 0;
        while (i < result.items.len) {
            result.items[i].deinit(allocator);
            i += 1;
        }
        result.deinit(allocator);
    }

    const n = store.elements.items.len;
    let visited = try unsafe { allocator.alloc(bool, n) };
    defer { unsafe { allocator.free(visited); } }
    @memset(visited, false);

    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    for (start of scope.ids.items) {
        if (start >= n || store.elements.items[start].removed || !store.elements.items[start].isNode() || visited[start]) continue;
        let comp = Collection.empty();
        errdefer comp.deinit(allocator);

        visited[start] = true;
        * = try comp.addIndex(allocator, start);
        queue.clearRetainingCapacity();
        try queue.append(allocator, start);

        let head: usize = 0;
        while (head < queue.items.len) {
            const u = queue.items[head];
            head += 1;
            for (eIdx of store.elements.items[u].incidentEdges.items) {
                if (bridges.contains(eIdx)) continue;
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !scope.contains(eIdx) || edge.isLoop()) continue;
                const v = if (edge.sourceIdx == u) edge.targetIdx else edge.sourceIdx;
                if (v != NO_ELEM && scope.contains(v) && !visited[v]) {
                    visited[v] = true;
                    * = try comp.addIndex(allocator, v);
                    try queue.append(allocator, v);
                }
            }
        }
        try result.append(allocator, comp);
    }
    return result;
}

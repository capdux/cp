// Cytoscape Graph Transformations & Subgraph Operations:
// Subgraph Cloning, Node Contraction (Supernode Merging), Complement Graph, and Line Graph Construction
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point } from "./math.cp";

/// Copy all active nodes and induced edges in `scope` from `src` into `dst`.
pub fn copySubgraph(allocator: std.mem.Allocator, src: *const GraphStore, scope: *const Collection, dst: *GraphStore): !usize {
    let copied: usize = 0;

    // 1. Copy orphan nodes first, then child nodes (two passes for compound hierarchy)
    for (idx of scope.ids.items) {
        if (idx >= src.elements.items.len || src.elements.items[idx].removed) continue;
        const elem = &src.elements.items[idx];
        if (!elem.isNode() || !elem.isOrphan()) continue;
        const cls = try elem.classes.join(allocator, " ");
        defer { unsafe { allocator.free(cls); } }
        const newIdx = try dst.addNode(allocator, elem.id, elem.position, "", cls);
        try dst.elements.items[newIdx].data.mergeFrom(allocator, elem.data);
        copied += 1;
    }

    for (idx of scope.ids.items) {
        if (idx >= src.elements.items.len || src.elements.items[idx].removed) continue;
        const elem = &src.elements.items[idx];
        if (!elem.isNode() || elem.isOrphan()) continue;
        const parentId: []const u8 = if (elem.parentIdx != NO_ELEM && scope.contains(elem.parentIdx))
            src.elements.items[elem.parentIdx].id
        else
            "";
        const cls = try elem.classes.join(allocator, " ");
        defer { unsafe { allocator.free(cls); } }
        const newIdx = try dst.addNode(allocator, elem.id, elem.position, parentId, cls);
        try dst.elements.items[newIdx].data.mergeFrom(allocator, elem.data);
        copied += 1;
    }

    // 2. Copy edges whose endpoints both exist in `dst`
    for (idx of scope.ids.items) {
        if (idx >= src.elements.items.len || src.elements.items[idx].removed) continue;
        const elem = &src.elements.items[idx];
        if (!elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        const sId = src.elements.items[elem.sourceIdx].id;
        const tId = src.elements.items[elem.targetIdx].id;
        if (dst.getIndexById(sId) != null && dst.getIndexById(tId) != null) {
            const cls = try elem.classes.join(allocator, " ");
            defer { unsafe { allocator.free(cls); } }
            const newIdx = try dst.addEdge(allocator, elem.id, sId, tId, cls);
            try dst.elements.items[newIdx].data.mergeFrom(allocator, elem.data);
            copied += 1;
        }
    }
    return copied;
}

/// Build the undirected complement graph of `scope` into `dst` (same nodes; edge (u, v) iff NOT adjacent in `src`).
pub fn buildComplementGraph(allocator: std.mem.Allocator, src: *const GraphStore, scope: *const Collection, dst: *GraphStore): !usize {
    let nodes = ManagedVec<usize>.init(allocator);

    for (idx of scope.ids.items) {
        if (idx < src.elements.items.len && !src.elements.items[idx].removed && src.elements.items[idx].isNode()) {
            try nodes.push(idx);
            * = try dst.addNode(allocator, src.elements.items[idx].id, src.elements.items[idx].position, "", "");
        }
    }

    let edgesAdded: usize = 0;
    let i: usize = 0;
    while (i < nodes.items.len) {
        const u = nodes.items[i];
        let j = i + 1;
        while (j < nodes.items.len) {
            const v = nodes.items[j];
            let adj = false;
            for (eIdx of src.elements.items[u].incidentEdges.items) {
                const e = &src.elements.items[eIdx];
                if (e.removed || !scope.contains(eIdx)) continue;
                if ((e.sourceIdx == u && e.targetIdx == v) || (e.sourceIdx == v && e.targetIdx == u)) {
                    adj = true;
                    break;
                }
            }
            if (!adj) {
                const eid = try std.fmt.allocPrint(allocator, "comp_{d}_{d}", .{ i, j });
                defer { unsafe { allocator.free(eid); } }
                * = try dst.addEdge(allocator, eid, src.elements.items[u].id, src.elements.items[v].id, "complement");
                edgesAdded += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return edgesAdded;
}

/// Build the Line Graph L(G) into `dst`: each edge of `src` becomes a node, and two nodes are connected iff their edges share an endpoint.
pub fn buildLineGraph(allocator: std.mem.Allocator, src: *const GraphStore, scope: *const Collection, dst: *GraphStore): !usize {
    let edges = ManagedVec<usize>.init(allocator);

    for (idx of scope.ids.items) {
        if (idx < src.elements.items.len && !src.elements.items[idx].removed && src.elements.items[idx].isEdge()) {
            const e = &src.elements.items[idx];
            if (e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
            try edges.push(idx);
            const sp = src.elements.items[e.sourceIdx].position;
            const tp = src.elements.items[e.targetIdx].position;
            const mid = Point{ x: 0.5 * (sp.x + tp.x), y: 0.5 * (sp.y + tp.y) };
            * = try dst.addNode(allocator, e.id, mid, "", "line-node");
        }
    }

    let lineEdges: usize = 0;
    let i: usize = 0;
    while (i < edges.items.len) {
        const ea = &src.elements.items[edges.items[i]];
        let j = i + 1;
        while (j < edges.items.len) {
            const eb = &src.elements.items[edges.items[j]];
            if (ea.sourceIdx == eb.sourceIdx || ea.sourceIdx == eb.targetIdx ||
                ea.targetIdx == eb.sourceIdx || ea.targetIdx == eb.targetIdx) {
                const eid = try std.fmt.allocPrint(allocator, "lg_{d}_{d}", .{ i, j });
                defer { unsafe { allocator.free(eid); } }
                * = try dst.addEdge(allocator, eid, ea.id, eb.id, "line-edge");
                lineEdges += 1;
            }
            j += 1;
        }
        i += 1;
    }
    return lineEdges;
}

/// Contract a set of nodes `toMerge` into a single supernode `superId` at their centroid, rewiring external edges.
pub fn contractNodes(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    toMerge: *const Collection,
    superId: []const u8,
): !usize {
    let cx: f64 = 0.0;
    let cy: f64 = 0.0;
    let cnt: usize = 0;
    for (idx of toMerge.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            cx += store.elements.items[idx].position.x;
            cy += store.elements.items[idx].position.y;
            cnt += 1;
        }
    }
    if (cnt == 0) return NO_ELEM;
    const centroid = Point{
        x: cx / @as(f64, @floatFromInt(cnt)),
        y: cy / @as(f64, @floatFromInt(cnt)),
    };

    // Collect external neighbor node IDs before removing merged nodes
    let externalNbrs = ManagedVec<[]u8>.init(allocator);
    defer {
        for (s of externalNbrs.items) unsafe { allocator.free(s); }
        externalNbrs.deinit();
    }

    for (idx of toMerge.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isNode()) continue;
        for (eIdx of store.elements.items[idx].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed) continue;
            const other = if (edge.sourceIdx == idx) edge.targetIdx else edge.sourceIdx;
            if (other != NO_ELEM && !store.elements.items[other].removed && !toMerge.contains(other)) {
                const otherId = store.elements.items[other].id;
                let dup = false;
                for (ex of externalNbrs.items) {
                    if (std.mem.eql(u8, ex, otherId)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    try externalNbrs.push(try unsafe { allocator.dupe(u8, otherId) });
                }
            }
        }
    }

    // Remove merged nodes (and their incident edges)
    for (idx of toMerge.ids.items) {
        * = store.removeElement(idx);
    }

    // Add supernode and reconnect external edges
    const superIdx = try store.addNode(allocator, superId, centroid, "", "supernode");
    for (nbrId of externalNbrs.items) {
        * = try store.addEdge(allocator, "", superId, nbrId, "contracted");
    }
    return superIdx;
}

// Cytoscape Graph Product & Composition Operators:
// Disjoint Union, Graph Join, Cartesian Product (G □ H), Tensor Product (G × H), and Strong Product (G ⊠ H)
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";

fn areNodesAdjacent(store: *const GraphStore, u: usize, v: usize): bool {
    if (u == v) return false;
    for (eIdx of store.elements.items[u].incidentEdges.items) {
        const e = &store.elements.items[eIdx];
        if (e.removed) continue;
        if ((e.sourceIdx == u && e.targetIdx == v) || (e.sourceIdx == v && e.targetIdx == u)) return true;
    }
    return false;
}

fn collectActiveNodes(allocator: std.mem.Allocator, store: *const GraphStore): !std.ArrayListUnmanaged(usize) {
    let nodes = std.ArrayListUnmanaged(usize).empty;
    errdefer nodes.deinit(allocator);
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            try nodes.append(allocator, i);
        }
        i += 1;
    }
    return nodes;
}

/// Disjoint union `G ⊔ H` into `out` with prefixes `"g_"` and `"h_"`.
pub fn disjointUnion(allocator: std.mem.Allocator, g: *const GraphStore, h: *const GraphStore, out: *GraphStore): !usize {
    let added: usize = 0;
    for (e of g.elements.items) {
        if (e.removed) continue;
        if (e.isNode()) {
            const nid = try std.fmt.allocPrint(allocator, "g_{s}", .{e.id});
            defer { unsafe { allocator.free(nid); } }
            * = try out.addNode(allocator, nid, e.position, "", "");
            added += 1;
        }
    }
    for (e of g.elements.items) {
        if (e.removed || !e.isEdge() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const sid = try std.fmt.allocPrint(allocator, "g_{s}", .{g.elements.items[e.sourceIdx].id});
        defer { unsafe { allocator.free(sid); } }
        const tid = try std.fmt.allocPrint(allocator, "g_{s}", .{g.elements.items[e.targetIdx].id});
        defer { unsafe { allocator.free(tid); } }
        * = try out.addEdge(allocator, "", sid, tid, "");
        added += 1;
    }
    for (e of h.elements.items) {
        if (e.removed) continue;
        if (e.isNode()) {
            const nid = try std.fmt.allocPrint(allocator, "h_{s}", .{e.id});
            defer { unsafe { allocator.free(nid); } }
            * = try out.addNode(allocator, nid, Point{ x: e.position.x + 300.0, y: e.position.y }, "", "");
            added += 1;
        }
    }
    for (e of h.elements.items) {
        if (e.removed || !e.isEdge() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const sid = try std.fmt.allocPrint(allocator, "h_{s}", .{h.elements.items[e.sourceIdx].id});
        defer { unsafe { allocator.free(sid); } }
        const tid = try std.fmt.allocPrint(allocator, "h_{s}", .{h.elements.items[e.targetIdx].id});
        defer { unsafe { allocator.free(tid); } }
        * = try out.addEdge(allocator, "", sid, tid, "");
        added += 1;
    }
    return added;
}

/// Graph join `G + H`: disjoint union plus edges connecting every node in `G` to every node in `H`.
pub fn graphJoin(allocator: std.mem.Allocator, g: *const GraphStore, h: *const GraphStore, out: *GraphStore): !usize {
    let added = try disjointUnion(allocator, g, h, out);
    for (eg of g.elements.items) {
        if (eg.removed || !eg.isNode()) continue;
        const gid = try std.fmt.allocPrint(allocator, "g_{s}", .{eg.id});
        defer { unsafe { allocator.free(gid); } }
        for (eh of h.elements.items) {
            if (eh.removed || !eh.isNode()) continue;
            const hid = try std.fmt.allocPrint(allocator, "h_{s}", .{eh.id});
            defer { unsafe { allocator.free(hid); } }
            * = try out.addEdge(allocator, "", gid, hid, "join");
            added += 1;
        }
    }
    return added;
}

/// Cartesian Product `G □ H`: vertices `(u, v)`; edge between `(u1, v1)` and `(u2, v2)` iff `(u1 == u2 && v1~v2) || (v1 == v2 && u1~u2)`.
pub fn cartesianProduct(allocator: std.mem.Allocator, g: *const GraphStore, h: *const GraphStore, out: *GraphStore): !usize {
    let gNodes = try collectActiveNodes(allocator, g);
    defer gNodes.deinit(allocator);
    let hNodes = try collectActiveNodes(allocator, h);
    defer hNodes.deinit(allocator);

    let added: usize = 0;
    let i: usize = 0;
    while (i < gNodes.items.len) {
        let j: usize = 0;
        while (j < hNodes.items.len) {
            const nid = try std.fmt.allocPrint(allocator, "{s}x{s}", .{ g.elements.items[gNodes.items[i]].id, h.elements.items[hNodes.items[j]].id });
            defer { unsafe { allocator.free(nid); } }
            * = try out.addNode(allocator, nid, Point{ x: @as(f64, @floatFromInt(i)) * 60.0, y: @as(f64, @floatFromInt(j)) * 60.0 }, "", "cartesian");
            added += 1;
            j += 1;
        }
        i += 1;
    }

    // Horizontal edges (u1 == u2, v1 ~ v2)
    i = 0;
    while (i < gNodes.items.len) {
        let j1: usize = 0;
        while (j1 < hNodes.items.len) {
            let j2 = j1 + 1;
            while (j2 < hNodes.items.len) {
                if (areNodesAdjacent(h, hNodes.items[j1], hNodes.items[j2])) {
                    const a = try std.fmt.allocPrint(allocator, "{s}x{s}", .{ g.elements.items[gNodes.items[i]].id, h.elements.items[hNodes.items[j1]].id });
                    defer { unsafe { allocator.free(a); } }
                    const b = try std.fmt.allocPrint(allocator, "{s}x{s}", .{ g.elements.items[gNodes.items[i]].id, h.elements.items[hNodes.items[j2]].id });
                    defer { unsafe { allocator.free(b); } }
                    * = try out.addEdge(allocator, "", a, b, "");
                    added += 1;
                }
                j2 += 1;
            }
            j1 += 1;
        }
        i += 1;
    }

    // Vertical edges (v1 == v2, u1 ~ u2)
    let j: usize = 0;
    while (j < hNodes.items.len) {
        let idx1: usize = 0;
        while (idx1 < gNodes.items.len) {
            let idx2 = idx1 + 1;
            while (idx2 < gNodes.items.len) {
                if (areNodesAdjacent(g, gNodes.items[idx1], gNodes.items[idx2])) {
                    const a = try std.fmt.allocPrint(allocator, "{s}x{s}", .{ g.elements.items[gNodes.items[idx1]].id, h.elements.items[hNodes.items[j]].id });
                    defer { unsafe { allocator.free(a); } }
                    const b = try std.fmt.allocPrint(allocator, "{s}x{s}", .{ g.elements.items[gNodes.items[idx2]].id, h.elements.items[hNodes.items[j]].id });
                    defer { unsafe { allocator.free(b); } }
                    * = try out.addEdge(allocator, "", a, b, "");
                    added += 1;
                }
                idx2 += 1;
            }
            idx1 += 1;
        }
        j += 1;
    }
    return added;
}

/// Tensor (Direct) Product `G × H`: edge between `(u1, v1)` and `(u2, v2)` iff `u1 ~ u2` AND `v1 ~ v2`.
pub fn tensorProduct(allocator: std.mem.Allocator, g: *const GraphStore, h: *const GraphStore, out: *GraphStore): !usize {
    let gNodes = try collectActiveNodes(allocator, g);
    defer gNodes.deinit(allocator);
    let hNodes = try collectActiveNodes(allocator, h);
    defer hNodes.deinit(allocator);

    let added: usize = 0;
    let i: usize = 0;
    while (i < gNodes.items.len) {
        let j: usize = 0;
        while (j < hNodes.items.len) {
            const nid = try std.fmt.allocPrint(allocator, "{s}*{s}", .{ g.elements.items[gNodes.items[i]].id, h.elements.items[hNodes.items[j]].id });
            defer { unsafe { allocator.free(nid); } }
            * = try out.addNode(allocator, nid, Point{ x: @as(f64, @floatFromInt(i)) * 60.0, y: @as(f64, @floatFromInt(j)) * 60.0 }, "", "tensor");
            added += 1;
            j += 1;
        }
        i += 1;
    }

    let idx1: usize = 0;
    while (idx1 < gNodes.items.len) {
        let idx2 = idx1 + 1;
        while (idx2 < gNodes.items.len) {
            if (areNodesAdjacent(g, gNodes.items[idx1], gNodes.items[idx2])) {
                let j1: usize = 0;
                while (j1 < hNodes.items.len) {
                    let j2: usize = 0;
                    while (j2 < hNodes.items.len) {
                        if (j1 != j2 && areNodesAdjacent(h, hNodes.items[j1], hNodes.items[j2])) {
                            const a = try std.fmt.allocPrint(allocator, "{s}*{s}", .{ g.elements.items[gNodes.items[idx1]].id, h.elements.items[hNodes.items[j1]].id });
                            defer { unsafe { allocator.free(a); } }
                            const b = try std.fmt.allocPrint(allocator, "{s}*{s}", .{ g.elements.items[gNodes.items[idx2]].id, h.elements.items[hNodes.items[j2]].id });
                            defer { unsafe { allocator.free(b); } }
                            * = try out.addEdge(allocator, "", a, b, "");
                            added += 1;
                        }
                        j2 += 1;
                    }
                    j1 += 1;
                }
            }
            idx2 += 1;
        }
        idx1 += 1;
    }
    return added;
}

// Cytoscape Collection Graph Traversal & Degree Queries
// Ported from cytoscape/src/collection/{traversing.mjs, degree.mjs}
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

/// Edges connected to any node in `col` (or edges already in `col`).
pub fn connectedEdges(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode()) {
            for (eIdx of elem.incidentEdges.items) {
                if (!store.elements.items[eIdx].removed) {
                    * = try out.addIndex(allocator, eIdx);
                }
            }
        }
    }
    return out;
}

/// Nodes connected to any edge in `col`.
pub fn connectedNodes(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isEdge()) {
            if (elem.sourceIdx != NO_ELEM && !store.elements.items[elem.sourceIdx].removed) {
                * = try out.addIndex(allocator, elem.sourceIdx);
            }
            if (elem.targetIdx != NO_ELEM && !store.elements.items[elem.targetIdx].removed) {
                * = try out.addIndex(allocator, elem.targetIdx);
            }
        }
    }
    return out;
}

/// Source nodes of all edges in `col`.
pub fn sources(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isEdge() && elem.sourceIdx != NO_ELEM && !store.elements.items[elem.sourceIdx].removed) {
            * = try out.addIndex(allocator, elem.sourceIdx);
        }
    }
    return out;
}

/// Target nodes of all edges in `col`.
pub fn targets(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isEdge() && elem.targetIdx != NO_ELEM && !store.elements.items[elem.targetIdx].removed) {
            * = try out.addIndex(allocator, elem.targetIdx);
        }
    }
    return out;
}

/// Open neighborhood: elements directly connected to `col`, excluding elements in `col` themselves.
pub fn openNeighborhood(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (elem.isNode()) {
            for (eIdx of elem.incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed) continue;
                if (!col.contains(eIdx)) * = try out.addIndex(allocator, eIdx);
                const other = if (edge.sourceIdx == idx) edge.targetIdx else edge.sourceIdx;
                if (other != NO_ELEM && !store.elements.items[other].removed && !col.contains(other)) {
                    * = try out.addIndex(allocator, other);
                }
            }
        } else {
            if (elem.sourceIdx != NO_ELEM && !store.elements.items[elem.sourceIdx].removed && !col.contains(elem.sourceIdx)) {
                * = try out.addIndex(allocator, elem.sourceIdx);
            }
            if (elem.targetIdx != NO_ELEM && !store.elements.items[elem.targetIdx].removed && !col.contains(elem.targetIdx)) {
                * = try out.addIndex(allocator, elem.targetIdx);
            }
        }
    }
    return out;
}

/// Closed neighborhood: `col` union its open neighborhood.
pub fn closedNeighborhood(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let open = try openNeighborhood(allocator, store, col);
    defer open.deinit(allocator);
    return try col.unionWith(allocator, &open);
}

/// Alias for openNeighborhood (matching Cytoscape's `eles.neighborhood()`).
pub fn neighborhood(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    return try openNeighborhood(allocator, store, col);
}

/// Edges connecting nodes in `a` with nodes in `b` (either direction).
pub fn edgesWith(allocator: std.mem.Allocator, store: *const GraphStore, a: *const Collection, b: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of a.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed) continue;
            const other = if (edge.sourceIdx == idx) edge.targetIdx else edge.sourceIdx;
            if (b.contains(other)) {
                * = try out.addIndex(allocator, eIdx);
            }
        }
    }
    return out;
}

/// Directed edges from nodes in `a` to nodes in `b`.
pub fn edgesTo(allocator: std.mem.Allocator, store: *const GraphStore, a: *const Collection, b: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of a.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed) continue;
            if (edge.sourceIdx == idx && b.contains(edge.targetIdx)) {
                * = try out.addIndex(allocator, eIdx);
            }
        }
    }
    return out;
}

/// Direct incoming edges and their source nodes for nodes in `col`.
pub fn incomers(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed) continue;
            if (edge.targetIdx == idx && !edge.isLoop()) {
                * = try out.addIndex(allocator, eIdx);
                if (edge.sourceIdx != NO_ELEM && !store.elements.items[edge.sourceIdx].removed) {
                    * = try out.addIndex(allocator, edge.sourceIdx);
                }
            }
        }
    }
    return out;
}

/// Direct outgoing edges and their target nodes for nodes in `col`.
pub fn outgoers(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed) continue;
            if (edge.sourceIdx == idx && !edge.isLoop()) {
                * = try out.addIndex(allocator, eIdx);
                if (edge.targetIdx != NO_ELEM && !store.elements.items[edge.targetIdx].removed) {
                    * = try out.addIndex(allocator, edge.targetIdx);
                }
            }
        }
    }
    return out;
}

/// All recursively reachable incoming edges and ancestor nodes (transitive closure of `incomers`).
pub fn predecessors(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try queue.append(allocator, idx);
        }
    }

    let head: usize = 0;
    while (head < queue.items.len) {
        const cur = queue.items[head];
        head += 1;
        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || edge.targetIdx != cur || edge.isLoop()) continue;
            * = try out.addIndex(allocator, eIdx);
            const src = edge.sourceIdx;
            if (src != NO_ELEM && !store.elements.items[src].removed && !col.contains(src)) {
                if (try out.addIndex(allocator, src)) {
                    try queue.append(allocator, src);
                }
            }
        }
    }
    return out;
}

/// All recursively reachable outgoing edges and descendant nodes (transitive closure of `outgoers`).
pub fn successors(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            try queue.append(allocator, idx);
        }
    }

    let head: usize = 0;
    while (head < queue.items.len) {
        const cur = queue.items[head];
        head += 1;
        for (eIdx of store.elements.items[cur].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || edge.sourceIdx != cur || edge.isLoop()) continue;
            * = try out.addIndex(allocator, eIdx);
            const tgt = edge.targetIdx;
            if (tgt != NO_ELEM && !store.elements.items[tgt].removed && !col.contains(tgt)) {
                if (try out.addIndex(allocator, tgt)) {
                    try queue.append(allocator, tgt);
                }
            }
        }
    }
    return out;
}

/// Nodes in `col` with indegree == 0 (within `col`).
pub fn roots(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        let hasIncoming = false;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || edge.isLoop()) continue;
            if (edge.targetIdx == idx && col.contains(edge.sourceIdx)) {
                hasIncoming = true;
                break;
            }
        }
        if (!hasIncoming) * = try out.addIndex(allocator, idx);
    }
    return out;
}

/// Nodes in `col` with outdegree == 0 (within `col`).
pub fn leaves(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const elem = &store.elements.items[idx];
        if (!elem.isNode()) continue;
        let hasOutgoing = false;
        for (eIdx of elem.incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || edge.isLoop()) continue;
            if (edge.sourceIdx == idx && col.contains(edge.targetIdx)) {
                hasOutgoing = true;
                break;
            }
        }
        if (!hasOutgoing) * = try out.addIndex(allocator, idx);
    }
    return out;
}

/// Connected components (undirected) within `col`. Caller owns each returned Collection.
pub fn components(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !std.ArrayListUnmanaged(Collection) {
    let result = std.ArrayListUnmanaged(Collection).empty;
    errdefer {
        let k: usize = 0;
        while (k < result.items.len) {
            result.items[k].deinit(allocator);
            k += 1;
        }
        result.deinit(allocator);
    }

    let visited = Collection.empty();
    defer visited.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode()) continue;
        if (visited.contains(idx)) continue;

        let comp = Collection.empty();
        errdefer comp.deinit(allocator);

        let queue = std.ArrayListUnmanaged(usize).empty;
        defer queue.deinit(allocator);
        try queue.append(allocator, idx);
        * = try visited.addIndex(allocator, idx);
        * = try comp.addIndex(allocator, idx);

        let head: usize = 0;
        while (head < queue.items.len) {
            const cur = queue.items[head];
            head += 1;
            for (eIdx of store.elements.items[cur].incidentEdges.items) {
                const edge = &store.elements.items[eIdx];
                if (edge.removed || !col.contains(eIdx)) continue;
                * = try comp.addIndex(allocator, eIdx);
                const other = if (edge.sourceIdx == cur) edge.targetIdx else edge.sourceIdx;
                if (other != NO_ELEM && col.contains(other) && !visited.contains(other)) {
                    * = try visited.addIndex(allocator, other);
                    * = try comp.addIndex(allocator, other);
                    try queue.append(allocator, other);
                }
            }
        }
        try result.append(allocator, comp);
    }
    return result;
}

/// Parallel edges sharing the same pair of endpoints (in either direction) as any edge in `col`.
pub fn parallelEdges(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const edge = &store.elements.items[idx];
        if (!edge.isEdge() || edge.sourceIdx == NO_ELEM) continue;
        for (otherIdx of store.elements.items[edge.sourceIdx].incidentEdges.items) {
            const oe = &store.elements.items[otherIdx];
            if (oe.removed) continue;
            if ((oe.sourceIdx == edge.sourceIdx && oe.targetIdx == edge.targetIdx) ||
                (oe.sourceIdx == edge.targetIdx && oe.targetIdx == edge.sourceIdx)) {
                * = try out.addIndex(allocator, otherIdx);
            }
        }
    }
    return out;
}

/// Codirected edges sharing the exact same source and target as any edge in `col`.
pub fn codirectedEdges(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const edge = &store.elements.items[idx];
        if (!edge.isEdge() || edge.sourceIdx == NO_ELEM) continue;
        for (otherIdx of store.elements.items[edge.sourceIdx].incidentEdges.items) {
            const oe = &store.elements.items[otherIdx];
            if (oe.removed) continue;
            if (oe.sourceIdx == edge.sourceIdx && oe.targetIdx == edge.targetIdx) {
                * = try out.addIndex(allocator, otherIdx);
            }
        }
    }
    return out;
}

// Degree aggregate statistics over a collection of nodes
pub struct DegreeStats {
    pub totalDegree: usize = 0,
    pub minDegree: usize = 0,
    pub maxDegree: usize = 0,
    pub minIndegree: usize = 0,
    pub maxIndegree: usize = 0,
    pub minOutdegree: usize = 0,
    pub maxOutdegree: usize = 0,
}

pub fn computeDegreeStats(store: *const GraphStore, col: *const Collection, includeLoops: bool): DegreeStats {
    let stats = DegreeStats{};
    let first = true;
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode()) continue;
        const d = store.nodeDegree(idx, includeLoops);
        const ind = store.nodeIndegree(idx, includeLoops);
        const outd = store.nodeOutdegree(idx, includeLoops);
        stats.totalDegree += d;
        if (first) {
            stats.minDegree = d;
            stats.maxDegree = d;
            stats.minIndegree = ind;
            stats.maxIndegree = ind;
            stats.minOutdegree = outd;
            stats.maxOutdegree = outd;
            first = false;
        } else {
            if (d < stats.minDegree) stats.minDegree = d;
            if (d > stats.maxDegree) stats.maxDegree = d;
            if (ind < stats.minIndegree) stats.minIndegree = ind;
            if (ind > stats.maxIndegree) stats.maxIndegree = ind;
            if (outd < stats.minOutdegree) stats.minOutdegree = outd;
            if (outd > stats.maxOutdegree) stats.maxOutdegree = outd;
        }
    }
    return stats;
}

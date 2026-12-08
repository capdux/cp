// Cytoscape Compound Graph Hierarchy Operations (parent, parents, ancestors, children, descendants, siblings, commonAncestors)
// Ported from cytoscape/src/collection/compounds.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";

/// Direct parent nodes of all nodes in `col`.
pub fn parent(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const p = store.elements.items[idx].parentIdx;
        if (p != NO_ELEM && !store.elements.items[p].removed) {
            * = try out.addIndex(allocator, p);
        }
    }
    return out;
}

/// All ancestor nodes (parent, grandparent, ...) of all nodes in `col`.
pub fn parents(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        let cur = store.elements.items[idx].parentIdx;
        let guard: usize = 0;
        while (cur != NO_ELEM && guard < store.elements.items.len) {
            if (!store.elements.items[cur].removed) {
                * = try out.addIndex(allocator, cur);
            }
            cur = store.elements.items[cur].parentIdx;
            guard += 1;
        }
    }
    return out;
}

/// Alias for `parents`.
pub fn ancestors(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    return try parents(allocator, store, col);
}

/// Direct children of all nodes in `col`.
pub fn children(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        for (cIdx of store.elements.items[idx].children.items) {
            if (!store.elements.items[cIdx].removed) {
                * = try out.addIndex(allocator, cIdx);
            }
        }
    }
    return out;
}

/// All descendants (children, grandchildren, ...) of all nodes in `col`.
pub fn descendants(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    let queue = std.ArrayListUnmanaged(usize).empty;
    defer queue.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed) {
            for (cIdx of store.elements.items[idx].children.items) {
                if (!store.elements.items[cIdx].removed) {
                    if (try out.addIndex(allocator, cIdx)) {
                        try queue.append(allocator, cIdx);
                    }
                }
            }
        }
    }

    let head: usize = 0;
    while (head < queue.items.len) {
        const cur = queue.items[head];
        head += 1;
        for (cIdx of store.elements.items[cur].children.items) {
            if (!store.elements.items[cIdx].removed) {
                if (try out.addIndex(allocator, cIdx)) {
                    try queue.append(allocator, cIdx);
                }
            }
        }
    }
    return out;
}

/// Siblings of nodes in `col` (other children of the same parent, excluding `col`).
pub fn siblings(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        const p = store.elements.items[idx].parentIdx;
        if (p != NO_ELEM && !store.elements.items[p].removed) {
            for (cIdx of store.elements.items[p].children.items) {
                if (!store.elements.items[cIdx].removed && !col.contains(cIdx)) {
                    * = try out.addIndex(allocator, cIdx);
                }
            }
        }
    }
    return out;
}

/// Ancestors shared by EVERY node in `col`.
pub fn commonAncestors(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let firstNode = true;
    let common = Collection.empty();
    errdefer common.deinit(allocator);

    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (!store.elements.items[idx].isNode()) continue;

        let single = try Collection.single(allocator, idx);
        defer single.deinit(allocator);
        let anc = try parents(allocator, store, &single);
        defer anc.deinit(allocator);

        if (firstNode) {
            common.deinit(allocator);
            common = try anc.clone(allocator);
            firstNode = false;
        } else {
            let next = try common.intersection(allocator, &anc);
            common.deinit(allocator);
            common = next;
        }
    }
    return common;
}

/// Nodes in `col` that have no parent (top-level nodes).
pub fn orphans(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isOrphan()) {
            * = try out.addIndex(allocator, idx);
        }
    }
    return out;
}

/// Nodes in `col` that have a parent.
pub fn nonorphans(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): !Collection {
    let out = Collection.empty();
    errdefer out.deinit(allocator);
    for (idx of col.ids.items) {
        if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isChild()) {
            * = try out.addIndex(allocator, idx);
        }
    }
    return out;
}

/// Lowest common ancestor of two nodes (or null if they share none).
pub fn lowestCommonAncestor(allocator: std.mem.Allocator, store: *const GraphStore, aIdx: usize, bIdx: usize): !usize? {
    let ancA = Collection.empty();
    defer ancA.deinit(allocator);
    let cur = store.elements.items[aIdx].parentIdx;
    let guard: usize = 0;
    while (cur != NO_ELEM && guard < store.elements.items.len) {
        * = try ancA.addIndex(allocator, cur);
        cur = store.elements.items[cur].parentIdx;
        guard += 1;
    }

    cur = store.elements.items[bIdx].parentIdx;
    guard = 0;
    while (cur != NO_ELEM && guard < store.elements.items.len) {
        if (ancA.contains(cur)) return cur;
        cur = store.elements.items[cur].parentIdx;
        guard += 1;
    }
    return null;
}

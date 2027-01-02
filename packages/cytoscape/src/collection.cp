// Cytoscape Collection: ordered deduplicated element set with set operations, filtering, sorting, and bulk mutations
// Ported from cytoscape/src/collection/{index.mjs, filter.mjs, iteration.mjs, class.mjs, switch-functions.mjs, zsort.mjs}
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, Element, ElementGroup, NO_ELEM } from "./element.cp";
import { UsizeHashSet } from "./hash.cp";
import { Selector, parseSelector } from "./selector.cp";
import { matchesSelector } from "./selectorMatching.cp";
import { BoundingBox, Point } from "./math.cp";

pub type ElementPredicate = fn (store: *const GraphStore, idx: usize): bool;
pub type ElementComparator = fn (store: *const GraphStore, a: usize, b: usize): i32;

/// Ordered, deduplicated collection of element indices into a `GraphStore`.
pub struct Collection {
    pub ids: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    pub set: UsizeHashSet = UsizeHashSet.init(),

    pub static fn empty(): Collection {
        return Collection{};
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, indices: []const usize): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        for (idx of indices) {
            * = try col.addIndex(allocator, idx);
        }
        return col;
    }

    pub static fn single(allocator: std.mem.Allocator, idx: usize): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        * = try col.addIndex(allocator, idx);
        return col;
    }

    pub static fn allActive(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        let i: usize = 0;
        while (i < store.elements.items.len) {
            if (!store.elements.items[i].removed) {
                * = try col.addIndex(allocator, i);
            }
            i += 1;
        }
        return col;
    }

    pub static fn allNodes(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        let i: usize = 0;
        while (i < store.elements.items.len) {
            if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
                * = try col.addIndex(allocator, i);
            }
            i += 1;
        }
        return col;
    }

    pub static fn allEdges(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let col = Collection.empty();
        errdefer col.deinit(allocator);
        let i: usize = 0;
        while (i < store.elements.items.len) {
            if (!store.elements.items[i].removed && store.elements.items[i].isEdge()) {
                * = try col.addIndex(allocator, i);
            }
            i += 1;
        }
        return col;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.ids.deinit();
        _.set.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Collection {
        return try Collection.fromSlice(allocator, _.ids.items);
    }

    pub fn addIndex(*_, allocator: std.mem.Allocator, idx: usize): !bool {
        if (idx == NO_ELEM) return false;
        const inserted = try _.set.insert(allocator, idx);
        if (inserted) {
            if (_.ids.capacity() == 0) _.ids.alloc = allocator;
            try _.ids.push(idx);
        }
        return inserted;
    }

    pub fn contains(idx: usize): bool {
        return _.set.contains(idx);
    }

    pub fn len(): usize {
        return _.ids.items.len;
    }

    pub fn size(): usize {
        return _.ids.items.len;
    }

    pub fn isEmpty(): bool {
        return _.ids.items.len == 0;
    }

    pub fn nonempty(): bool {
        return _.ids.items.len > 0;
    }

    pub fn first(): usize? {
        if (_.ids.items.len == 0) return null;
        return _.ids.items[0];
    }

    pub fn last(): usize? {
        if (_.ids.items.len == 0) return null;
        return _.ids.items[_.ids.items.len - 1];
    }

    pub fn get(i: usize): usize? {
        if (i >= _.ids.items.len) return null;
        return _.ids.items[i];
    }

    pub fn slice(allocator: std.mem.Allocator, start: usize, endIn: usize): !Collection {
        const end = if (endIn > _.ids.items.len) _.ids.items.len else endIn;
        if (start >= end) return Collection.empty();
        return try Collection.fromSlice(allocator, _.ids.items[start..end]);
    }

    // -----------------------------------------------------------------------
    // Set Operations (union, difference, intersection, symmetricDifference, complement)
    // -----------------------------------------------------------------------

    pub fn unionWith(allocator: std.mem.Allocator, other: *const Collection): !Collection {
        let out = try _.clone(allocator);
        errdefer out.deinit(allocator);
        for (idx of other.ids.items) {
            * = try out.addIndex(allocator, idx);
        }
        return out;
    }

    pub fn difference(allocator: std.mem.Allocator, other: *const Collection): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (!other.contains(idx)) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn intersection(allocator: std.mem.Allocator, other: *const Collection): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (other.contains(idx)) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn symmetricDifference(allocator: std.mem.Allocator, other: *const Collection): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (!other.contains(idx)) * = try out.addIndex(allocator, idx);
        }
        for (idx of other.ids.items) {
            if (!_.contains(idx)) * = try out.addIndex(allocator, idx);
        }
        return out;
    }

    pub fn absoluteComplement(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < store.elements.items.len) {
            if (!store.elements.items[i].removed && !_.contains(i)) {
                * = try out.addIndex(allocator, i);
            }
            i += 1;
        }
        return out;
    }

    pub fn same(other: *const Collection): bool {
        if (_.len() != other.len()) return false;
        for (idx of _.ids.items) {
            if (!other.contains(idx)) return false;
        }
        return true;
    }

    pub fn anySame(other: *const Collection): bool {
        for (idx of _.ids.items) {
            if (other.contains(idx)) return true;
        }
        return false;
    }

    pub fn containsAll(other: *const Collection): bool {
        for (idx of other.ids.items) {
            if (!_.contains(idx)) return false;
        }
        return true;
    }

    // -----------------------------------------------------------------------
    // Filtering & Grouping
    // -----------------------------------------------------------------------

    pub fn nodes(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn edges(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && !store.elements.items[idx].removed && store.elements.items[idx].isEdge()) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn filterSelector(allocator: std.mem.Allocator, store: *const GraphStore, sel: *const Selector): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && matchesSelector(store, idx, sel)) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn filter(allocator: std.mem.Allocator, store: *const GraphStore, selectorStr: []const u8): !Collection {
        let sel = try parseSelector(allocator, selectorStr);
        defer sel.deinit(allocator);
        return try _.filterSelector(allocator, store, &sel);
    }

    pub fn not(allocator: std.mem.Allocator, store: *const GraphStore, selectorStr: []const u8): !Collection {
        let sel = try parseSelector(allocator, selectorStr);
        defer sel.deinit(allocator);
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && !matchesSelector(store, idx, &sel)) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn filterFn(allocator: std.mem.Allocator, store: *const GraphStore, pred: ElementPredicate): !Collection {
        let out = Collection.empty();
        errdefer out.deinit(allocator);
        for (idx of _.ids.items) {
            if (pred(store, idx)) {
                * = try out.addIndex(allocator, idx);
            }
        }
        return out;
    }

    pub fn isSelector(allocator: std.mem.Allocator, store: *const GraphStore, selectorStr: []const u8): !bool {
        let sel = try parseSelector(allocator, selectorStr);
        defer sel.deinit(allocator);
        for (idx of _.ids.items) {
            if (matchesSelector(store, idx, &sel)) return true;
        }
        return false;
    }

    pub fn allAre(allocator: std.mem.Allocator, store: *const GraphStore, selectorStr: []const u8): !bool {
        if (_.isEmpty()) return false;
        let sel = try parseSelector(allocator, selectorStr);
        defer sel.deinit(allocator);
        for (idx of _.ids.items) {
            if (!matchesSelector(store, idx, &sel)) return false;
        }
        return true;
    }

    pub fn someFn(store: *const GraphStore, pred: ElementPredicate): bool {
        for (idx of _.ids.items) {
            if (pred(store, idx)) return true;
        }
        return false;
    }

    pub fn everyFn(store: *const GraphStore, pred: ElementPredicate): bool {
        for (idx of _.ids.items) {
            if (!pred(store, idx)) return false;
        }
        return true;
    }

    pub fn sortBy(allocator: std.mem.Allocator, store: *const GraphStore, cmp: ElementComparator): !Collection {
        let out = try _.clone(allocator);
        errdefer out.deinit(allocator);
        let i: usize = 1;
        while (i < out.ids.items.len) {
            const cur = out.ids.items[i];
            let j = i;
            while (j > 0 && cmp(store, out.ids.items[j - 1], cur) > 0) {
                out.ids.items[j] = out.ids.items[j - 1];
                j -= 1;
            }
            out.ids.items[j] = cur;
            i += 1;
        }
        return out;
    }

    /// Sort elements in Cytoscape paint/z-order (parents before children, nodes vs edges, z-index).
    pub fn zsort(allocator: std.mem.Allocator, store: *const GraphStore): !Collection {
        let out = try _.clone(allocator);
        errdefer out.deinit(allocator);
        let i: usize = 1;
        while (i < out.ids.items.len) {
            const cur = out.ids.items[i];
            let j = i;
            while (j > 0 && zOrderCompare(store, out.ids.items[j - 1], cur) > 0) {
                out.ids.items[j] = out.ids.items[j - 1];
                j -= 1;
            }
            out.ids.items[j] = cur;
            i += 1;
        }
        return out;
    }

    // -----------------------------------------------------------------------
    // Bulk State & Class Mutations
    // -----------------------------------------------------------------------

    pub fn select(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && store.elements.items[idx].selectable) {
                store.elements.items[idx].selected = true;
            }
        }
    }

    pub fn unselect(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].selected = false;
            }
        }
    }

    pub fn lock(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].locked = true;
            }
        }
    }

    pub fn unlock(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].locked = false;
            }
        }
    }

    pub fn grabify(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].grabbable = true;
            }
        }
    }

    pub fn ungrabify(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].grabbable = false;
            }
        }
    }

    pub fn selectify(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].selectable = true;
            }
        }
    }

    pub fn unselectify(store: *GraphStore) {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                store.elements.items[idx].selectable = false;
            }
        }
    }

    pub fn addClass(allocator: std.mem.Allocator, store: *GraphStore, classStr: []const u8): !void {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                try store.elements.items[idx].addClass(allocator, classStr);
            }
        }
    }

    pub fn removeClass(allocator: std.mem.Allocator, store: *GraphStore, classStr: []const u8): !void {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                try store.elements.items[idx].removeClass(allocator, classStr);
            }
        }
    }

    pub fn toggleClass(allocator: std.mem.Allocator, store: *GraphStore, classStr: []const u8): !void {
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len) {
                try store.elements.items[idx].toggleClass(allocator, classStr);
            }
        }
    }

    pub fn remove(store: *GraphStore): usize {
        let count: usize = 0;
        for (idx of _.ids.items) {
            if (store.removeElement(idx)) count += 1;
        }
        return count;
    }

    pub fn restore(allocator: std.mem.Allocator, store: *GraphStore): !usize {
        let count: usize = 0;
        // Restore nodes first, then edges
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && store.elements.items[idx].isNode()) {
                if (try store.restoreElement(allocator, idx)) count += 1;
            }
        }
        for (idx of _.ids.items) {
            if (idx < store.elements.items.len && store.elements.items[idx].isEdge()) {
                if (try store.restoreElement(allocator, idx)) count += 1;
            }
        }
        return count;
    }
}

pub fn compoundDepthOf(store: *const GraphStore, idx: usize): usize {
    if (idx >= store.elements.items.len) return 0;
    const elem = &store.elements.items[idx];
    if (elem.isEdge()) {
        const ds = if (elem.sourceIdx != NO_ELEM) compoundDepthOf(store, elem.sourceIdx) else 0;
        const dt = if (elem.targetIdx != NO_ELEM) compoundDepthOf(store, elem.targetIdx) else 0;
        return @max(ds, dt);
    }
    let depth: usize = 0;
    let cur = elem.parentIdx;
    let guard: usize = 0;
    while (cur != NO_ELEM && guard < store.elements.items.len) {
        depth += 1;
        cur = store.elements.items[cur].parentIdx;
        guard += 1;
    }
    return depth;
}

/// Cytoscape z-order comparator (z-index -> compound depth -> edges before non-parent nodes -> index).
pub fn zOrderCompare(store: *const GraphStore, aIdx: usize, bIdx: usize): i32 {
    const a = &store.elements.items[aIdx];
    const b = &store.elements.items[bIdx];
    if (a.style.zIndex != b.style.zIndex) {
        return if (a.style.zIndex < b.style.zIndex) -1 else 1;
    }
    const da = compoundDepthOf(store, aIdx);
    const db = compoundDepthOf(store, bIdx);
    if (da != db) {
        return if (da < db) -1 else 1;
    }
    // Parent nodes drawn underneath edges and childless nodes
    const aRank: i32 = if (a.isParent()) 0 else if (a.isEdge()) 1 else 2;
    const bRank: i32 = if (b.isParent()) 0 else if (b.isEdge()) 1 else 2;
    if (aRank != bRank) return if (aRank < bRank) -1 else 1;
    if (aIdx < bIdx) return -1;
    if (aIdx > bIdx) return 1;
    return 0;
}

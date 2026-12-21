const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";

/// Splits a namespaced event name by a (possibly multi-byte) delimiter.
pub fn splitNamespace(alloc: std.mem.Allocator, event: []const u8, delimiter: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let segs: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer segs.deinit(alloc);
    if (delimiter.len == 0) {
        try segs.append(alloc, event);
        return segs;
    }
    let it = std.mem.splitSequence(u8, event, delimiter);
    while (part := it.next()) {
        try segs.append(alloc, part);
    }
    return segs;
}

/// Joins namespace segments using `delimiter`.
pub fn joinNamespace(alloc: std.mem.Allocator, segs: []const []const u8, delimiter: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (i of 0..segs.len) {
        if (i > 0) try out.appendSlice(delimiter);
        try out.appendSlice(segs[i]);
    }
    return try out.toOwnedSlice();
}

/// Checks whether a listener ID is already present in `out`.
fn containsId(out: []const u64, id: u64): bool {
    for (existing of out) {
        if (existing == id) return true;
    }
    return false;
}

/// Appends `ids` to `out` without duplicates, preserving order.
fn appendUniqueIds(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u64), ids: []const u64): !void {
    for (id of ids) {
        if (!containsId(out.items, id)) {
            try out.append(alloc, id);
        }
    }
}

/// Recursive node in the EventEmitter2 hierarchical wildcard listener tree.
pub struct TreeNode {
    segment: []u8,
    children: std.ArrayListUnmanaged(*TreeNode) = .empty,
    listeners: std.ArrayListUnmanaged(u64) = .empty,

    pub static fn create(alloc: std.mem.Allocator, seg: []const u8): !*TreeNode {
        let node = try unsafe { alloc.create(TreeNode) };
        errdefer { unsafe { alloc.destroy(node); } }
        const dup_seg = try unsafe { alloc.dupe(u8, seg) };
        node.* = TreeNode {
            segment: dup_seg,
            children: .empty,
            listeners: .empty,
        };
        return node;
    }

    pub fn destroyTree(*_, alloc: std.mem.Allocator) {
        for (child of _.children.items) {
            child.destroyTree(alloc);
        }
        _.children.deinit(alloc);
        _.listeners.deinit(alloc);
        unsafe { alloc.free(_.segment); }
        unsafe { alloc.destroy(_); }
    }

    pub fn findChild(seg: []const u8): (*TreeNode)? {
        for (child of _.children.items) {
            if (strEq(child.segment, seg)) return child;
        }
        return null;
    }

    pub fn findChildIndex(seg: []const u8): usize? {
        for (i of 0.._.children.items.len) {
            if (strEq(_.children.items[i].segment, seg)) return i;
        }
        return null;
    }

    pub fn getOrCreateChild(*_, alloc: std.mem.Allocator, seg: []const u8): !*TreeNode {
        if (existing := _.findChild(seg)) return existing;
        const child = try TreeNode.create(alloc, seg);
        errdefer child.destroyTree(alloc);
        try _.children.append(alloc, child);
        return child;
    }

    pub fn addListenerId(*_, alloc: std.mem.Allocator, id: u64, prepend: bool): !void {
        if (prepend) {
            try _.listeners.insert(alloc, 0, id);
        } else {
            try _.listeners.append(alloc, id);
        }
    }

    pub fn removeListenerId(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i] == id) {
                * = _.listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn isEmpty(): bool {
        return _.listeners.items.len == 0 && _.children.items.len == 0;
    }
}

/// Hierarchical wildcard tree supporting `*` (single-level) and `**` (multi-level)
/// namespaces, mirroring EventEmitter2's `growListenerTree` / `searchListenerTree` /
/// `collectTreeEvents` / `recursivelyGarbageCollect`.
pub struct ListenerTree {
    alloc: std.mem.Allocator,
    root: *TreeNode,

    pub static fn init(alloc: std.mem.Allocator): !ListenerTree {
        const root = try TreeNode.create(alloc, "");
        return ListenerTree {
            alloc: alloc,
            root: root,
        };
    }

    pub fn deinit(*_) {
        _.root.destroyTree(_.alloc);
    }

    /// Inserts `listener_id` at the namespace path `segments` (collapsing consecutive `**`).
    pub fn grow(*_, segments: []const []const u8, listener_id: u64, prepend: bool): !void {
        let curr: *TreeNode = _.root;
        let i: usize = 0;
        while (i < segments.len) {
            const seg = segments[i];
            // Collapse consecutive `**` wildcards as upstream growListenerTree does.
            if (strEq(seg, "**")) {
                while (i + 1 < segments.len && strEq(segments[i + 1], "**")) {
                    i += 1;
                }
            }
            curr = try curr.getOrCreateChild(_.alloc, seg);
            i += 1;
        }
        try curr.addListenerId(_.alloc, listener_id, prepend);
    }

    /// Searches the tree for all listener IDs matching `segments` (supports `*` and `**`).
    pub fn search(segments: []const []const u8, out: *std.ArrayListUnmanaged(u64)): !void {
        try _.searchNode(_.root, segments, 0, out);
    }

    fn searchNode(node: *TreeNode, segs: []const []const u8, idx: usize, out: *std.ArrayListUnmanaged(u64)): !void {
        if (idx == segs.len) {
            // Reached end of emitted event path: collect listeners on this node.
            try appendUniqueIds(_.alloc, out, node.listeners.items);
            // A trailing `**` child also matches zero remaining segments.
            if (dbl := node.findChild("**")) {
                try _.searchNode(dbl, segs, idx, out);
            }
            return;
        }

        const seg = segs[idx];
        const is_single_wild = strEq(seg, "*");
        const is_double_wild = strEq(seg, "**");

        if (is_double_wild) {
            // Emit-side `**`: match zero segments at current node, or consume one level across all children.
            try _.searchNode(node, segs, idx + 1, out);
            for (child of node.children.items) {
                // Consume one child and stay on `**` or advance past `**`.
                try _.searchNode(child, segs, idx, out);
                try _.searchNode(child, segs, idx + 1, out);
            }
            return;
        }

        if (is_single_wild) {
            // Emit-side `*`: matches any non-`**` child, plus `**` child.
            for (child of node.children.items) {
                if (strEq(child.segment, "**")) {
                    try _.searchNode(child, segs, idx, out);
                    try _.searchNode(child, segs, idx + 1, out);
                } else {
                    try _.searchNode(child, segs, idx + 1, out);
                }
            }
            return;
        }

        // Concrete segment: check exact child, `*` child, and `**` child.
        if (exact := node.findChild(seg)) {
            try _.searchNode(exact, segs, idx + 1, out);
        }
        if (star := node.findChild("*")) {
            try _.searchNode(star, segs, idx + 1, out);
        }
        if (dbl := node.findChild("**")) {
            // `**` matches 0 segments (stay at idx), 1 segment (advance idx+1), or >1 segments (recurse on dbl with idx+1).
            try _.searchNode(dbl, segs, idx, out);
            try _.searchNode(dbl, segs, idx + 1, out);
            try _.searchMultiWild(dbl, segs, idx + 1, out);
        }
    }

    fn searchMultiWild(dbl_node: *TreeNode, segs: []const []const u8, start_idx: usize, out: *std.ArrayListUnmanaged(u64)): !void {
        let pos: usize = start_idx;
        while (pos < segs.len) {
            try _.searchNode(dbl_node, segs, pos, out);
            pos += 1;
        }
        try _.searchNode(dbl_node, segs, segs.len, out);
    }

    /// Removes a specific `listener_id` from the exact path `segments`.
    pub fn remove(*_, segments: []const []const u8, listener_id: u64): bool {
        let curr: *TreeNode = _.root;
        for (seg of segments) {
            curr = curr.findChild(seg) orelse return false;
        }
        const removed = curr.removeListenerId(listener_id);
        if (removed) {
            _.garbageCollect();
        }
        return removed;
    }

    /// Removes all listeners registered at exact path `segments`, returning removed IDs.
    pub fn removePath(*_, segments: []const []const u8, removed_ids: *std.ArrayListUnmanaged(u64)): !void {
        let curr: *TreeNode = _.root;
        for (seg of segments) {
            curr = curr.findChild(seg) orelse return;
        }
        try removed_ids.appendSlice(_.alloc, curr.listeners.items);
        curr.listeners.clearRetainingCapacity();
        _.garbageCollect();
    }

    /// Clears all listeners and child branches in the tree.
    pub fn clear(*_) {
        for (child of _.root.children.items) {
            child.destroyTree(_.alloc);
        }
        _.root.children.clearRetainingCapacity();
        _.root.listeners.clearRetainingCapacity();
    }

    /// Recursively prunes empty subtrees (mirrors `recursivelyGarbageCollect`).
    pub fn garbageCollect(*_) {
        * = _.gcNode(_.root, true);
    }

    fn gcNode(*_, node: *TreeNode, is_root: bool): bool {
        let i: usize = 0;
        while (i < node.children.items.len) {
            const child = node.children.items[i];
            if (_.gcNode(child, false)) {
                child.destroyTree(_.alloc);
                * = node.children.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        if (is_root) return false;
        return node.isEmpty();
    }

    /// Collects all active event name strings stored in the tree (mirrors `collectTreeEvents`).
    pub fn collectEvents(alloc: std.mem.Allocator, delimiter: []const u8, out: *std.ArrayListUnmanaged([]u8)): !void {
        let path: std.ArrayListUnmanaged([]const u8) = .empty;
        defer path.deinit(alloc);
        try _.collectNode(alloc, _.root, delimiter, &path, out, true);
    }

    fn collectNode(
        alloc: std.mem.Allocator,
        node: *TreeNode,
        delimiter: []const u8,
        path: *std.ArrayListUnmanaged([]const u8),
        out: *std.ArrayListUnmanaged([]u8),
        is_root: bool,
    ): !void {
        if (!is_root) {
            try path.append(alloc, node.segment);
        }
        if (node.listeners.items.len > 0) {
            const joined = try joinNamespace(alloc, path.items, delimiter);
            try out.append(alloc, joined);
        }
        for (child of node.children.items) {
            try _.collectNode(alloc, child, delimiter, path, out, false);
        }
        if (!is_root) {
            * = path.pop();
        }
    }

    /// Collects every listener ID currently stored anywhere in the tree.
    pub fn collectAllListenerIds(out: *std.ArrayListUnmanaged(u64)): !void {
        try _.collectAllIdsNode(_.root, out);
    }

    fn collectAllIdsNode(node: *TreeNode, out: *std.ArrayListUnmanaged(u64)): !void {
        try appendUniqueIds(_.alloc, out, node.listeners.items);
        for (child of node.children.items) {
            try _.collectAllIdsNode(child, out);
        }
    }
}

/// Standalone wildcard pattern matcher (`*` matches 1 segment, `**` matches 0+ segments).
pub fn matchPattern(alloc: std.mem.Allocator, pattern: []const u8, event: []const u8, delimiter: []const u8): !bool {
    let p_segs = try splitNamespace(alloc, pattern, delimiter);
    defer p_segs.deinit(alloc);
    let e_segs = try splitNamespace(alloc, event, delimiter);
    defer e_segs.deinit(alloc);
    return matchSegments(p_segs.items, 0, e_segs.items, 0);
}

fn matchSegments(pat: []const []const u8, pi: usize, evt: []const []const u8, ei: usize): bool {
    if (pi == pat.len && ei == evt.len) return true;
    if (pi == pat.len) return false;
    if (strEq(pat[pi], "**")) {
        // Skip consecutive `**`
        let next_pi = pi + 1;
        while (next_pi < pat.len && strEq(pat[next_pi], "**")) {
            next_pi += 1;
        }
        if (next_pi == pat.len) return true;
        let k = ei;
        while (k <= evt.len) {
            if (matchSegments(pat, next_pi, evt, k)) return true;
            k += 1;
        }
        return false;
    }
    if (ei == evt.len) return false;
    if (strEq(pat[pi], "*") || strEq(pat[pi], evt[ei])) {
        return matchSegments(pat, pi + 1, evt, ei + 1);
    }
    return false;
}

// Source: npm/rope-sequence@1.3.4 (https://github.com/marijnh/rope-sequence, MIT) | Upstream LOC: 207 -> CP LOC: 422 (203.9%)

const std = @import("std");

/// Maximum preferred size of a leaf node before splitting into an `Append` tree node.
pub const GOOD_LEAF_SIZE: usize = 200;

/// Internal node kind for `RopeNode`.
pub enum RopeNodeKind {
    leaf,
    append,
}

/// Internal tree node for `RopeSequence<T>`, representing either a `Leaf` array
/// or an `Append` concatenation of `left` and `right` subtrees.
pub struct RopeNode<T> {
    pub kind: RopeNodeKind,
    pub values: []const T,
    pub left: (*const RopeNode<T>)?,
    pub right: (*const RopeNode<T>)?,
    pub length: usize,
    pub depth: usize,

    /// Creates a new `Leaf` node backed by an owned copy of `items`.
    pub static fn createLeaf(allocator: std.mem.Allocator, items: []const T): !*const RopeNode<T> {
        let copied = try allocator.dupe(T, items);
        errdefer allocator.free(copied);
        let node = try allocator.create(@This());
        node.* = RopeNode<T>{
            kind: .leaf,
            values: copied,
            left: null,
            right: null,
            length: copied.len,
            depth: 0,
        };
        return node;
    }

    /// Creates a new `Leaf` node taking ownership of an already-allocated slice `owned_items`.
    pub static fn createLeafOwned(allocator: std.mem.Allocator, owned_items: []const T): !*const RopeNode<T> {
        let node = try allocator.create(@This());
        node.* = RopeNode<T>{
            kind: .leaf,
            values: owned_items,
            left: null,
            right: null,
            length: owned_items.len,
            depth: 0,
        };
        return node;
    }

    /// Creates a new `Append` node combining `left_node` and `right_node`.
    pub static fn createAppend(
        allocator: std.mem.Allocator,
        left_node: *const RopeNode<T>,
        right_node: *const RopeNode<T>,
    ): !*const RopeNode<T> {
        let d = if (left_node.depth > right_node.depth) left_node.depth else right_node.depth;
        let node = try allocator.create(@This());
        node.* = RopeNode<T>{
            kind: .append,
            values: &.{},
            left: left_node,
            right: right_node,
            length: left_node.length + right_node.length,
            depth: d + 1,
        };
        return node;
    }

    /// Retrieves the element at index `i` within this node (assumes `i < _.length`).
    pub fn getInner(i: usize): T {
        if (_.kind == .leaf) {
            return _.values[i];
        }
        let l = _.left.?;
        if (i < l.length) {
            return l.getInner(i);
        }
        let r = _.right.?;
        return r.getInner(i - l.length);
    }

    /// Appends all elements of this subtree into `out`.
    pub fn flattenInto(allocator: std.mem.Allocator, out: *std.ArrayList(T)): !void {
        if (_.kind == .leaf) {
            try out.appendSlice(allocator, _.values);
            return;
        }
        try _.left.?.flattenInto(allocator, out);
        try _.right.?.flattenInto(allocator, out);
    }

    /// Returns a newly allocated flat slice of all elements in this subtree.
    pub fn flatten(allocator: std.mem.Allocator): ![]T {
        let list = std.ArrayList(T).empty;
        errdefer list.deinit(allocator);
        try list.ensureTotalCapacity(allocator, _.length);
        try _.flattenInto(allocator, &list);
        return list.toOwnedSlice(allocator);
    }

    /// Attempts to merge `other` into the rightmost leaf if combined length <= `GOOD_LEAF_SIZE`.
    pub fn leafAppend(allocator: std.mem.Allocator, other: *const RopeNode<T>): !(*const RopeNode<T>)? {
        if (_.kind == .leaf) {
            if (_.length + other.length <= GOOD_LEAF_SIZE) {
                let merged = try allocator.alloc(T, _.length + other.length);
                errdefer allocator.free(merged);
                @memcpy(merged[0.._.length], _.values);
                let flat_other = try other.flatten(allocator);
                defer allocator.free(flat_other);
                @memcpy(merged[_.length..], flat_other);
                return try RopeNode<T>.createLeafOwned(allocator, merged);
            }
            return null;
        }
        let inner = try _.right.?.leafAppend(allocator, other);
        if (new_right := inner) {
            return try RopeNode<T>.createAppend(allocator, _.left.?, new_right);
        }
        return null;
    }

    /// Attempts to merge `other` into the leftmost leaf if combined length <= `GOOD_LEAF_SIZE`.
    pub fn leafPrepend(allocator: std.mem.Allocator, other: *const RopeNode<T>): !(*const RopeNode<T>)? {
        if (_.kind == .leaf) {
            if (_.length + other.length <= GOOD_LEAF_SIZE) {
                let merged = try allocator.alloc(T, other.length + _.length);
                errdefer allocator.free(merged);
                let flat_other = try other.flatten(allocator);
                defer allocator.free(flat_other);
                @memcpy(merged[0..other.length], flat_other);
                @memcpy(merged[other.length..], _.values);
                return try RopeNode<T>.createLeafOwned(allocator, merged);
            }
            return null;
        }
        let inner = try _.left.?.leafPrepend(allocator, other);
        if (new_left := inner) {
            return try RopeNode<T>.createAppend(allocator, new_left, _.right.?);
        }
        return null;
    }

    /// Rebalances when appending `other` to an `Append` node (1:1 mirror of `Append.prototype.appendInner`).
    pub fn appendInner(allocator: std.mem.Allocator, self_ptr: *const RopeNode<T>, other: *const RopeNode<T>): !*const RopeNode<T> {
        if (_.kind == .append) {
            let l = _.left.?;
            let r = _.right.?;
            let max_ro = if (r.depth > other.depth) r.depth else other.depth;
            if (l.depth >= max_ro + 1) {
                let new_right = try RopeNode<T>.createAppend(allocator, r, other);
                return try RopeNode<T>.createAppend(allocator, l, new_right);
            }
        }
        return try RopeNode<T>.createAppend(allocator, self_ptr, other);
    }

    /// Slices this node between `[from_idx, to_idx)` (assumes `0 <= from_idx < to_idx <= _.length`).
    pub fn sliceInner(allocator: std.mem.Allocator, self_ptr: *const RopeNode<T>, from_idx: usize, to_idx: usize): !*const RopeNode<T> {
        if (from_idx == 0 && to_idx == _.length) {
            return self_ptr;
        }
        if (_.kind == .leaf) {
            return try RopeNode<T>.createLeaf(allocator, _.values[from_idx..to_idx]);
        }
        let l = _.left.?;
        let r = _.right.?;
        let left_len = l.length;
        if (to_idx <= left_len) {
            return try l.sliceInner(allocator, l, from_idx, to_idx);
        }
        if (from_idx >= left_len) {
            return try r.sliceInner(allocator, r, from_idx - left_len, to_idx - left_len);
        }
        let left_part = try l.sliceInner(allocator, l, from_idx, left_len);
        let right_part = try r.sliceInner(allocator, r, 0, to_idx - left_len);
        return try appendNodes(T, allocator, left_part, right_part);
    }

    /// Forward traversal over `[from_idx, to_idx)`, stopping early if `cb(ctx, elem, index)` returns `false`.
    pub fn forEachInner(ctx: anytype, cb: anytype, from_idx: usize, to_idx: usize, start: usize): bool {
        if (_.kind == .leaf) {
            let i: usize = from_idx;
            while (i < to_idx) {
                if (!cb(ctx, _.values[i], start + i)) {
                    return false;
                }
                i = i + 1;
            }
            return true;
        }
        let l = _.left.?;
        let r = _.right.?;
        let left_len = l.length;
        if (from_idx < left_len) {
            let left_to = if (to_idx < left_len) to_idx else left_len;
            if (!l.forEachInner(ctx, cb, from_idx, left_to, start)) {
                return false;
            }
        }
        if (to_idx > left_len) {
            let right_from = if (from_idx > left_len) from_idx - left_len else 0;
            let clamped_to = if (_.length < to_idx) _.length else to_idx;
            let right_to = clamped_to - left_len;
            if (!r.forEachInner(ctx, cb, right_from, right_to, start + left_len)) {
                return false;
            }
        }
        return true;
    }

    /// Reverse traversal from `from_idx - 1` down to `to_idx`, stopping early if `cb` returns `false`.
    pub fn forEachInvertedInner(ctx: anytype, cb: anytype, from_idx: usize, to_idx: usize, start: usize): bool {
        if (_.kind == .leaf) {
            let i: usize = from_idx;
            while (i > to_idx) {
                i = i - 1;
                if (!cb(ctx, _.values[i], start + i)) {
                    return false;
                }
            }
            return true;
        }
        let l = _.left.?;
        let r = _.right.?;
        let left_len = l.length;
        if (from_idx > left_len) {
            let right_to_base = if (to_idx > left_len) to_idx else left_len;
            if (!r.forEachInvertedInner(ctx, cb, from_idx - left_len, right_to_base - left_len, start + left_len)) {
                return false;
            }
        }
        if (to_idx < left_len) {
            let left_from = if (from_idx < left_len) from_idx else left_len;
            if (!l.forEachInvertedInner(ctx, cb, left_from, to_idx, start)) {
                return false;
            }
        }
        return true;
    }
}

/// Internal helper implementing `RopeSequence.prototype.append` node-level merging & rebalancing.
fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: *const RopeNode<T>, b: *const RopeNode<T>): !*const RopeNode<T> {
    if (b.length < GOOD_LEAF_SIZE) {
        if (merged := try a.leafAppend(allocator, b)) {
            return merged;
        }
    }
    if (a.length < GOOD_LEAF_SIZE) {
        if (merged := try b.leafPrepend(allocator, a)) {
            return merged;
        }
    }
    return try a.appendInner(allocator, a, b);
}

/// A persistent sequence data structure that supports appending, prepending,
/// and slicing without doing a full copy. Represented as a mostly-balanced tree.
/// Note: Because persistent ropes share structural subtrees across versions,
/// pass an arena allocator (e.g. `std.heap.ArenaAllocator`) for zero-overhead cleanup.
pub struct RopeSequence<T> {
    pub root: (*const RopeNode<T>)?,
    pub length: usize,
    pub depth: usize,

    /// The empty rope sequence (1:1 mirror of `RopeSequence.empty`).
    pub static fn empty(): RopeSequence<T> {
        return RopeSequence<T>{
            root: null,
            length: 0,
            depth: 0,
        };
    }

    /// Creates a rope representing the given slice (1:1 mirror of `RopeSequence.from(values)`).
    pub static fn from(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) {
            return RopeSequence<T>.empty();
        }
        let node = try RopeNode<T>.createLeaf(allocator, values);
        return RopeSequence<T>{
            root: node,
            length: node.length,
            depth: node.depth,
        };
    }

    /// Returns `rope` unchanged (1:1 mirror of `RopeSequence.from(rope)`).
    pub static fn fromRope(rope: RopeSequence<T>): RopeSequence<T> {
        return rope;
    }

    /// Returns the number of elements in this rope.
    pub fn len(): usize {
        return _.length;
    }

    /// Returns the tree depth of this rope (0 for empty or single leaf).
    pub fn getDepth(): usize {
        return _.depth;
    }

    /// Appends another `RopeSequence<T>` to this one, returning a new persistent rope.
    pub fn append(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T> {
        if (other.length == 0) return _.*;
        if (_.length == 0) return other;
        let new_root = try appendNodes(T, allocator, _.root.?, other.root.?);
        return RopeSequence<T>{
            root: new_root,
            length: new_root.length,
            depth: new_root.depth,
        };
    }

    /// Appends a raw slice to this rope, returning a new persistent rope.
    pub fn appendSlice(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) return _.*;
        let other = try RopeSequence<T>.from(allocator, values);
        return _.append(allocator, other);
    }

    /// Prepends another `RopeSequence<T>` to this one, returning a new persistent rope.
    pub fn prepend(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T> {
        if (other.length == 0) return _.*;
        return other.append(allocator, _.*);
    }

    /// Prepends a raw slice to this rope, returning a new persistent rope.
    pub fn prependSlice(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) return _.*;
        let other = try RopeSequence<T>.from(allocator, values);
        return other.append(allocator, _.*);
    }

    /// Creates a rope representing the sub-sequence `[from_opt ?? 0, to_opt ?? _.length)`.
    pub fn slice(allocator: std.mem.Allocator, from_opt: usize?, to_opt: usize?): !RopeSequence<T> {
        let from_idx = from_opt ?? 0;
        let to_idx = to_opt ?? _.length;
        if (from_idx >= to_idx || _.length == 0) {
            return RopeSequence<T>.empty();
        }
        let clamped_to = if (to_idx > _.length) _.length else to_idx;
        if (from_idx >= clamped_to) {
            return RopeSequence<T>.empty();
        }
        let new_root = try _.root.?.sliceInner(allocator, _.root.?, from_idx, clamped_to);
        return RopeSequence<T>{
            root: new_root,
            length: new_root.length,
            depth: new_root.depth,
        };
    }

    /// Retrieves the element at index `i`, or `null` if out of bounds.
    pub fn get(i: usize): T? {
        if (i >= _.length) return null;
        return _.root.?.getInner(i);
    }

    /// Flattens the rope into a contiguous owned slice.
    pub fn flatten(allocator: std.mem.Allocator): ![]T {
        if (_.length == 0) {
            return allocator.alloc(T, 0);
        }
        return _.root.?.flatten(allocator);
    }

    /// Calls `cb(ctx, element, index)` for each element between `from_opt` and `to_opt`.
    /// When `from <= to`, iterates forward; when `from > to`, iterates in reverse.
    /// Returning `false` from `cb` stops iteration early.
    pub fn forEach(ctx: anytype, cb: anytype, from_opt: usize?, to_opt: usize?) {
        if (_.length == 0) return;
        let from_idx = from_opt ?? 0;
        let to_idx = to_opt ?? _.length;
        if (from_idx <= to_idx) {
            let clamped_to = if (to_idx > _.length) _.length else to_idx;
            * = _.root.?.forEachInner(ctx, cb, from_idx, clamped_to, 0);
        } else {
            let clamped_from = if (from_idx > _.length) _.length else from_idx;
            * = _.root.?.forEachInvertedInner(ctx, cb, clamped_from, to_idx, 0);
        }
    }

    /// Maps `cb(ctx, element, index) -> U` over `[from_opt, to_opt)` into a flat owned slice.
    pub fn map(
        comptime U: type,
        allocator: std.mem.Allocator,
        ctx: anytype,
        cb: anytype,
        from_opt: usize?,
        to_opt: usize?,
    ): ![]U {
        let from_idx = from_opt ?? 0;
        let to_idx = to_opt ?? _.length;
        let out = std.ArrayList(U).empty;
        errdefer out.deinit(allocator);
        if (_.length == 0) return out.toOwnedSlice(allocator);

        if (from_idx <= to_idx) {
            let clamped_to = if (to_idx > _.length) _.length else to_idx;
            let i = from_idx;
            while (i < clamped_to) {
                let elem = _.root.?.getInner(i);
                try out.append(allocator, cb(ctx, elem, i));
                i = i + 1;
            }
        } else {
            let clamped_from = if (from_idx > _.length) _.length else from_idx;
            let i = clamped_from;
            while (i > to_idx) {
                i = i - 1;
                let elem = _.root.?.getInner(i);
                try out.append(allocator, cb(ctx, elem, i));
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

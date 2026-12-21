// Source: npm/rope-sequence@1.3.4 (https://github.com/marijnh/rope-sequence, MIT) | Upstream LOC: 207 -> CP LOC: 236 (114.0%)
const std = @import("std");

pub const GOOD_LEAF_SIZE: usize = 200;
pub enum RopeNodeKind { leaf, append }

pub struct RopeNode<T> {
    pub kind: RopeNodeKind,
    pub values: []const T,
    pub left: (*const RopeNode<T>)?,
    pub right: (*const RopeNode<T>)?,
    pub length: usize,
    pub depth: usize,

    pub static fn createLeaf(allocator: std.mem.Allocator, items: []const T): !*const RopeNode<T> {
        const copied = try unsafe { allocator.dupe(T, items) };
        errdefer { unsafe { allocator.free(copied); } }
        return createLeafOwned(allocator, copied);
    }

    pub static fn createLeafOwned(allocator: std.mem.Allocator, owned_items: []const T): !*const RopeNode<T> {
        let node = try unsafe { allocator.create(@This()) };
        node.* = RopeNode<T>{ kind: .leaf, values: owned_items, left: null, right: null, length: owned_items.len, depth: 0 };
        return node;
    }

    pub static fn createAppend(allocator: std.mem.Allocator, left_node: *const RopeNode<T>, right_node: *const RopeNode<T>): !*const RopeNode<T> {
        let node = try unsafe { allocator.create(@This()) };
        node.* = RopeNode<T>{
            kind: .append, values: &.{}, left: left_node, right: right_node,
            length: left_node.length + right_node.length, depth: @max(left_node.depth, right_node.depth) + 1,
        };
        return node;
    }

    pub fn getInner(i: usize): T {
        if (_.kind == .leaf) return _.values[i];
        const l = _.left.?;
        return if (i < l.length) l.getInner(i) else _.right.?.getInner(i - l.length);
    }

    pub fn flattenInto(allocator: std.mem.Allocator, out: *std.ArrayList(T)): !void {
        if (_.kind == .leaf) { try out.appendSlice(allocator, _.values); return; }
        try _.left.?.flattenInto(allocator, out);
        try _.right.?.flattenInto(allocator, out);
    }

    pub fn flatten(allocator: std.mem.Allocator): ![]T {
        let list = std.ArrayList(T).empty;
        errdefer list.deinit(allocator);
        try list.ensureTotalCapacity(allocator, _.length);
        try _.flattenInto(allocator, &list);
        return list.toOwnedSlice(allocator);
    }

    pub fn leafAppend(allocator: std.mem.Allocator, other: *const RopeNode<T>): !(*const RopeNode<T>)? {
        if (_.kind == .leaf) {
            if (_.length + other.length > GOOD_LEAF_SIZE) return null;
            const merged = try unsafe { allocator.alloc(T, _.length + other.length) };
            errdefer { unsafe { allocator.free(merged); } }
            @memcpy(merged[0.._.length], _.values);
            const flat = try other.flatten(allocator);
            defer { unsafe { allocator.free(flat); } }
            @memcpy(merged[_.length..], flat);
            return try RopeNode<T>.createLeafOwned(allocator, merged);
        }
        if (new_right := try _.right.?.leafAppend(allocator, other)) {
            return try RopeNode<T>.createAppend(allocator, _.left.?, new_right);
        }
        return null;
    }

    pub fn leafPrepend(allocator: std.mem.Allocator, other: *const RopeNode<T>): !(*const RopeNode<T>)? {
        if (_.kind == .leaf) {
            if (_.length + other.length > GOOD_LEAF_SIZE) return null;
            const merged = try unsafe { allocator.alloc(T, other.length + _.length) };
            errdefer { unsafe { allocator.free(merged); } }
            const flat = try other.flatten(allocator);
            defer { unsafe { allocator.free(flat); } }
            @memcpy(merged[0..other.length], flat);
            @memcpy(merged[other.length..], _.values);
            return try RopeNode<T>.createLeafOwned(allocator, merged);
        }
        if (new_left := try _.left.?.leafPrepend(allocator, other)) {
            return try RopeNode<T>.createAppend(allocator, new_left, _.right.?);
        }
        return null;
    }

    pub fn appendInner(allocator: std.mem.Allocator, self_ptr: *const RopeNode<T>, other: *const RopeNode<T>): !*const RopeNode<T> {
        if (_.kind == .append) {
            const l = _.left.?;
            const r = _.right.?;
            if (l.depth >= @max(r.depth, other.depth) + 1) {
                return try RopeNode<T>.createAppend(allocator, l, try RopeNode<T>.createAppend(allocator, r, other));
            }
        }
        return try RopeNode<T>.createAppend(allocator, self_ptr, other);
    }

    pub fn sliceInner(allocator: std.mem.Allocator, self_ptr: *const RopeNode<T>, from_idx: usize, to_idx: usize): !*const RopeNode<T> {
        if (from_idx == 0 && to_idx == _.length) return self_ptr;
        if (_.kind == .leaf) return try RopeNode<T>.createLeaf(allocator, _.values[from_idx..to_idx]);
        const l = _.left.?;
        const r = _.right.?;
        if (to_idx <= l.length) return try l.sliceInner(allocator, l, from_idx, to_idx);
        if (from_idx >= l.length) return try r.sliceInner(allocator, r, from_idx - l.length, to_idx - l.length);
        const lp = try l.sliceInner(allocator, l, from_idx, l.length);
        const rp = try r.sliceInner(allocator, r, 0, to_idx - l.length);
        return try appendNodes(T, allocator, lp, rp);
    }

    pub fn forEachInner(ctx: anytype, cb: anytype, from_idx: usize, to_idx: usize, start: usize): bool {
        if (_.kind == .leaf) {
            let i = from_idx;
            while (i < to_idx) {
                if (!cb(ctx, _.values[i], start + i)) return false;
                i += 1;
            }
            return true;
        }
        const l = _.left.?;
        const r = _.right.?;
        if (from_idx < l.length && !l.forEachInner(ctx, cb, from_idx, @min(to_idx, l.length), start)) return false;
        if (to_idx > l.length) {
            const rf = if (from_idx > l.length) from_idx - l.length else 0;
            if (!r.forEachInner(ctx, cb, rf, @min(_.length, to_idx) - l.length, start + l.length)) return false;
        }
        return true;
    }

    pub fn forEachInvertedInner(ctx: anytype, cb: anytype, from_idx: usize, to_idx: usize, start: usize): bool {
        if (_.kind == .leaf) {
            let i = from_idx;
            while (i > to_idx) {
                i -= 1;
                if (!cb(ctx, _.values[i], start + i)) return false;
            }
            return true;
        }
        const l = _.left.?;
        const r = _.right.?;
        if (from_idx > l.length) {
            if (!r.forEachInvertedInner(ctx, cb, from_idx - l.length, @max(to_idx, l.length) - l.length, start + l.length)) return false;
        }
        if (to_idx < l.length && !l.forEachInvertedInner(ctx, cb, @min(from_idx, l.length), to_idx, start)) return false;
        return true;
    }
}

fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: *const RopeNode<T>, b: *const RopeNode<T>): !*const RopeNode<T> {
    if (b.length < GOOD_LEAF_SIZE) { if (m := try a.leafAppend(allocator, b)) return m; }
    if (a.length < GOOD_LEAF_SIZE) { if (m := try b.leafPrepend(allocator, a)) return m; }
    return try a.appendInner(allocator, a, b);
}

pub struct RopeSequence<T> {
    pub root: (*const RopeNode<T>)?,
    pub length: usize,
    pub depth: usize,

    pub static fn empty(): RopeSequence<T> { return RopeSequence<T>{ root: null, length: 0, depth: 0 }; }

    pub static fn from(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) return RopeSequence<T>.empty();
        const node = try RopeNode<T>.createLeaf(allocator, values);
        return RopeSequence<T>{ root: node, length: node.length, depth: node.depth };
    }

    pub static fn fromRope(rope: RopeSequence<T>): RopeSequence<T> { return rope; }
    pub fn len(): usize { return _.length; }
    pub fn getDepth(): usize { return _.depth; }

    pub fn append(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T> {
        if (other.length == 0) return _;
        if (_.length == 0) return other;
        const r = try appendNodes(T, allocator, _.root.?, other.root.?);
        return RopeSequence<T>{ root: r, length: r.length, depth: r.depth };
    }

    pub fn appendSlice(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) return _;
        return _.append(allocator, try RopeSequence<T>.from(allocator, values));
    }

    pub fn prepend(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T> {
        return if (other.length == 0) _ else other.append(allocator, _);
    }

    pub fn prependSlice(allocator: std.mem.Allocator, values: []const T): !RopeSequence<T> {
        if (values.len == 0) return _;
        return (try RopeSequence<T>.from(allocator, values)).append(allocator, _);
    }

    pub fn slice(allocator: std.mem.Allocator, from_opt: usize?, to_opt: usize?): !RopeSequence<T> {
        const from_idx = from_opt ?? 0;
        const clamped_to = @min(to_opt ?? _.length, _.length);
        if (from_idx >= clamped_to || _.length == 0) return RopeSequence<T>.empty();
        const r = try _.root.?.sliceInner(allocator, _.root.?, from_idx, clamped_to);
        return RopeSequence<T>{ root: r, length: r.length, depth: r.depth };
    }

    pub fn get(i: usize): T? { return if (i >= _.length) null else _.root.?.getInner(i); }

    pub fn flatten(allocator: std.mem.Allocator): ![]T {
        return if (_.length == 0) unsafe { allocator.alloc(T, 0) } else _.root.?.flatten(allocator);
    }

    pub fn forEach(ctx: anytype, cb: anytype, from_opt: usize?, to_opt: usize?) {
        if (_.length == 0) return;
        const from_idx = from_opt ?? 0;
        const to_idx = to_opt ?? _.length;
        if (from_idx <= to_idx) {
            * = _.root.?.forEachInner(ctx, cb, from_idx, @min(to_idx, _.length), 0);
        } else {
            * = _.root.?.forEachInvertedInner(ctx, cb, @min(from_idx, _.length), to_idx, 0);
        }
    }

    pub fn map(comptime U: type, allocator: std.mem.Allocator, ctx: anytype, cb: anytype, from_opt: usize?, to_opt: usize?): ![]U {
        const from_idx = from_opt ?? 0;
        const to_idx = to_opt ?? _.length;
        let out = std.ArrayList(U).empty;
        errdefer out.deinit(allocator);
        if (_.length == 0) return out.toOwnedSlice(allocator);
        if (from_idx <= to_idx) {
            let i = from_idx;
            const end = @min(to_idx, _.length);
            while (i < end) { try out.append(allocator, cb(ctx, _.root.?.getInner(i), i)); i += 1; }
        } else {
            let i = @min(from_idx, _.length);
            while (i > to_idx) { i -= 1; try out.append(allocator, cb(ctx, _.root.?.getInner(i), i)); }
        }
        return out.toOwnedSlice(allocator);
    }
}

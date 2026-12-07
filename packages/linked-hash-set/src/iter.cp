// Copyright 2016-2025 linked_hash_set authors
// SPDX-License-Identifier: Apache-2.0
// Pure CP 1:1 port of crates.io/linked_hash_set@0.1.6 (iterators & hash contexts)

const std = @import("std");

/// Lower and upper bound hint for an iterator, matching Rust `Iterator::size_hint`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,

    pub static fn init(lower: usize, upper: usize?): SizeHint {
        return SizeHint { lower: lower, upper: upper };
    }

    pub static fn exact(n: usize): SizeHint {
        return SizeHint { lower: n, upper: n };
    }

    pub fn eql(other: SizeHint): bool {
        if (_.lower != other.lower) return false;
        if (up1 := _.upper) {
            if (up2 := other.upper) return up1 == up2;
            return false;
        }
        return other.upper == null;
    }
}

/// Default hash & equality context for byte slices (`[]const u8`).
pub struct StringContext {
    pub fn hash(s: []const u8): u64 {
        return std.hash.Wyhash.hash(0, s);
    }

    pub fn eql(a: []const u8, b: []const u8): bool {
        return std.mem.eql(u8, a, b);
    }
}

/// Default hash & equality context for any scalar/POD type `T`.
pub fn AutoContext(comptime T: type): type {
    if (T == []const u8) {
        return std.hash_map.StringContext;
    }
    return std.hash_map.AutoContext(T);
}

/// Internal doubly-linked list node stored in the arena of `LinkedHashSet`.
pub fn NodeType(comptime T: type): type {
    return struct {
        value: T,
        prev: usize?,
        next: usize?,
        alive: bool,
    };
}

/// Immutable double-ended iterator over the elements of a `LinkedHashSet` in insertion order.
pub fn IterType(comptime T: type): type {
    const Node = NodeType(T);
    return struct {
        const Self = @This();
        nodes: []const Node,
        head: usize?,
        tail: usize?,
        remaining: usize,

        pub static fn init(nodes: []const Node, head: usize?, tail: usize?, remaining: usize): Self {
            return Self {
                nodes: nodes,
                head: head,
                tail: tail,
                remaining: remaining,
            };
        }

        /// Returns the exact number of remaining elements.
        pub fn len(): usize {
            return _.remaining;
        }

        /// Returns the `(lower, upper)` size hint.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.remaining);
        }

        /// Clones this iterator at its current cursor position.
        pub fn clone(): Self {
            return Self {
                nodes: _.nodes,
                head: _.head,
                tail: _.tail,
                remaining: _.remaining,
            };
        }

        /// Advances the iterator from the front and returns the next element.
        pub fn next(*_): T? {
            if (_.remaining == 0) return null;
            if (idx := _.head) {
                const node = _.nodes[idx];
                _.remaining -= 1;
                if (_.remaining == 0) {
                    _.head = null;
                    _.tail = null;
                } else {
                    _.head = node.next;
                }
                return node.value;
            }
            return null;
        }

        /// Advances the iterator from the back and returns the next element.
        pub fn nextBack(*_): T? {
            if (_.remaining == 0) return null;
            if (idx := _.tail) {
                const node = _.nodes[idx];
                _.remaining -= 1;
                if (_.remaining == 0) {
                    _.head = null;
                    _.tail = null;
                } else {
                    _.tail = node.prev;
                }
                return node.value;
            }
            return null;
        }

        /// Collects all remaining elements into a newly allocated slice.
        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            try out.ensureTotalCapacity(allocator, _.remaining);
            while (item := _.next()) {
                try out.append(allocator, item);
            }
            return try out.toOwnedSlice(allocator);
        }

        /// Advances the iterator by `n` elements and returns the `n`-th element (0-indexed).
        pub fn nth(*_, n: usize): T? {
            let skipped: usize = 0;
            while (item := _.next()) {
                if (skipped == n) return item;
                skipped += 1;
            }
            return null;
        }

        /// Consumes the iterator and returns its last element, or `null` if empty.
        pub fn last(*_): T? {
            return _.nextBack();
        }

        /// Consumes the iterator and returns the count of remaining elements.
        pub fn count(*_): usize {
            const rem = _.remaining;
            _.head = null;
            _.tail = null;
            _.remaining = 0;
            return rem;
        }

        /// Returns `true` if any remaining element satisfies `pred`.
        pub fn any(*_, pred: fn (T) bool): bool {
            while (item := _.next()) {
                if (pred(item)) return true;
            }
            return false;
        }

        /// Returns `true` if every remaining element satisfies `pred`.
        pub fn all(*_, pred: fn (T) bool): bool {
            while (item := _.next()) {
                if (!pred(item)) return false;
            }
            return true;
        }
    };
}

/// Owning double-ended iterator produced by consuming a `LinkedHashSet`.
pub fn IntoIterType(comptime T: type): type {
    const Node = NodeType(T);
    return struct {
        const Self = @This();
        allocator: std.mem.Allocator,
        nodes: std.ArrayList(Node),
        head: usize?,
        tail: usize?,
        remaining: usize,

        pub static fn init(
            allocator: std.mem.Allocator,
            nodes: std.ArrayList(Node),
            head: usize?,
            tail: usize?,
            remaining: usize,
        ): Self {
            return Self {
                allocator: allocator,
                nodes: nodes,
                head: head,
                tail: tail,
                remaining: remaining,
            };
        }

        /// Releases the underlying node buffer.
        pub fn deinit(*_) {
            _.nodes.deinit(_.allocator);
            _.head = null;
            _.tail = null;
            _.remaining = 0;
        }

        pub fn len(): usize {
            return _.remaining;
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.remaining);
        }

        /// Removes and returns the next element from the front.
        pub fn next(*_): T? {
            if (_.remaining == 0) return null;
            if (idx := _.head) {
                const node = _.nodes.items[idx];
                _.remaining -= 1;
                if (_.remaining == 0) {
                    _.head = null;
                    _.tail = null;
                } else {
                    _.head = node.next;
                }
                return node.value;
            }
            return null;
        }

        /// Removes and returns the next element from the back.
        pub fn nextBack(*_): T? {
            if (_.remaining == 0) return null;
            if (idx := _.tail) {
                const node = _.nodes.items[idx];
                _.remaining -= 1;
                if (_.remaining == 0) {
                    _.head = null;
                    _.tail = null;
                } else {
                    _.tail = node.prev;
                }
                return node.value;
            }
            return null;
        }

        /// Collects all remaining elements into a newly allocated slice.
        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            try out.ensureTotalCapacity(allocator, _.remaining);
            while (item := _.next()) {
                try out.append(allocator, item);
            }
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Draining iterator that removes elements from a `LinkedHashSet` in insertion order.
pub fn DrainType(comptime SetT: type, comptime T: type): type {
    return struct {
        const Self = @This();
        set: *SetT,

        pub static fn init(set: *SetT): Self {
            return Self { set: set };
        }

        pub fn len(): usize {
            return _.set.len();
        }

        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.set.len());
        }

        /// Pops and returns the next element from the front of the set.
        pub fn next(*_): T? {
            return _.set.popFront();
        }

        /// Pops and returns the next element from the back of the set.
        pub fn nextBack(*_): T? {
            return _.set.popBack();
        }

        /// Consumes any remaining elements so the set is left empty (mirrors Rust `Drop for Drain`).
        pub fn deinit(*_) {
            _.set.clear();
        }

        /// Drains all remaining elements into a newly allocated slice in insertion order.
        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            try out.ensureTotalCapacity(allocator, _.set.len());
            while (item := _.next()) {
                try out.append(allocator, item);
            }
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Lazy iterator producing elements in both `self` and `other`, preserving `self`'s order.
pub fn IntersectionType(comptime SetT: type, comptime T: type): type {
    const Iter = IterType(T);
    return struct {
        const Self = @This();
        iter: Iter,
        other: *const SetT,

        pub static fn init(iter: Iter, other: *const SetT): Self {
            return Self { iter: iter, other: other };
        }

        pub fn clone(): Self {
            return Self { iter: _.iter.clone(), other: _.other };
        }

        pub fn sizeHint(): SizeHint {
            const a = _.iter.len();
            const b = _.other.len();
            return SizeHint.init(0, if (a < b) a else b);
        }

        pub fn next(*_): T? {
            while (item := _.iter.next()) {
                if (_.other.contains(item)) return item;
            }
            return null;
        }

        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            while (item := _.next()) try out.append(allocator, item);
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Lazy iterator producing elements in `self` that are not in `other`, preserving `self`'s order.
pub fn DifferenceType(comptime SetT: type, comptime T: type): type {
    const Iter = IterType(T);
    return struct {
        const Self = @This();
        iter: Iter,
        other: *const SetT,

        pub static fn init(iter: Iter, other: *const SetT): Self {
            return Self { iter: iter, other: other };
        }

        pub fn clone(): Self {
            return Self { iter: _.iter.clone(), other: _.other };
        }

        pub fn sizeHint(): SizeHint {
            const self_len = _.iter.len();
            const other_len = _.other.len();
            const lower = if (self_len > other_len) self_len - other_len else 0;
            return SizeHint.init(lower, self_len);
        }

        pub fn next(*_): T? {
            while (item := _.iter.next()) {
                if (!_.other.contains(item)) return item;
            }
            return null;
        }

        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            while (item := _.next()) try out.append(allocator, item);
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Lazy iterator producing elements in `self` or `other` but not both.
pub fn SymmetricDifferenceType(comptime SetT: type, comptime T: type): type {
    const Diff = DifferenceType(SetT, T);
    return struct {
        const Self = @This();
        first: Diff,
        second: Diff,
        in_second: bool,

        pub static fn init(first: Diff, second: Diff): Self {
            return Self { first: first, second: second, in_second: false };
        }

        pub fn clone(): Self {
            return Self {
                first: _.first.clone(),
                second: _.second.clone(),
                in_second: _.in_second,
            };
        }

        pub fn sizeHint(): SizeHint {
            const h1 = _.first.sizeHint();
            const h2 = _.second.sizeHint();
            const lower = h1.lower +| h2.lower;
            const upper: usize? = if (up1 := h1.upper) (if (up2 := h2.upper) up1 +| up2 else null) else null;
            return SizeHint.init(lower, upper);
        }

        pub fn next(*_): T? {
            if (!_.in_second) {
                if (item := _.first.next()) return item;
                _.in_second = true;
            }
            return _.second.next();
        }

        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            while (item := _.next()) try out.append(allocator, item);
            return try out.toOwnedSlice(allocator);
        }
    };
}

/// Lazy iterator producing all elements in `self` followed by elements in `other` not in `self`.
pub fn UnionType(comptime SetT: type, comptime T: type): type {
    const Iter = IterType(T);
    const Diff = DifferenceType(SetT, T);
    return struct {
        const Self = @This();
        first: Iter,
        second: Diff,
        in_second: bool,

        pub static fn init(first: Iter, second: Diff): Self {
            return Self { first: first, second: second, in_second: false };
        }

        pub fn clone(): Self {
            return Self {
                first: _.first.clone(),
                second: _.second.clone(),
                in_second: _.in_second,
            };
        }

        pub fn sizeHint(): SizeHint {
            const h1 = _.first.sizeHint();
            const h2 = _.second.sizeHint();
            const lower = h1.lower +| h2.lower;
            const upper: usize? = if (up1 := h1.upper) (if (up2 := h2.upper) up1 +| up2 else null) else null;
            return SizeHint.init(lower, upper);
        }

        pub fn next(*_): T? {
            if (!_.in_second) {
                if (item := _.first.next()) return item;
                _.in_second = true;
            }
            return _.second.next();
        }

        pub fn collect(*_, allocator: std.mem.Allocator): ![]T {
            let out: std.ArrayList(T) = .empty;
            errdefer out.deinit(allocator);
            while (item := _.next()) try out.append(allocator, item);
            return try out.toOwnedSlice(allocator);
        }
    };
}

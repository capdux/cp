// packages/referencing/src/list.cp
// Immutable persistent-style list of base URIs for dynamic scope tracking.

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Iterator over URI strings stored in a `List` (head/innermost to tail/outermost).
pub struct ListIter {
    items: []const []const u8 = [],
    pos: usize = 0,
    limit: usize = 0,

    pub static fn init(items: []const []const u8): ListIter {
        return ListIter{
            items: items,
            pos: 0,
            limit: items.len,
        };
    }

    pub static fn initTake(items: []const []const u8, count: usize): ListIter {
        const lim = if (count < items.len) count else items.len;
        return ListIter{
            items: items,
            pos: 0,
            limit: lim,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.limit) return null;
        const v = _.items[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn peek(): ([]const u8)? {
        if (_.pos >= _.limit) return null;
        return _.items[_.pos];
    }

    pub fn remaining(): usize {
        if (_.pos >= _.limit) return 0;
        return _.limit - _.pos;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// An immutable list of URI strings representing the dynamic resolution scope stack.
///
/// Elements are ordered innermost-first (index 0 is the most recently pushed scope),
/// mirroring upstream `referencing::List<Uri<String>>`.
pub struct List {
    allocator: std.mem.Allocator,
    items: [][]const u8 = [],

    pub static fn init(allocator: std.mem.Allocator): List {
        return List{
            allocator: allocator,
            items: [],
        };
    }

    pub fn deinit(*_) {
        for (s of _.items) {
            unsafe { _.allocator.free(s); }
        }
        if (_.items.len > 0) {
            unsafe { _.allocator.free(_.items); }
            _.items = [];
        }
    }

    /// Returns true if the list contains no elements.
    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    /// Number of URIs in the dynamic scope list.
    pub fn len(): usize {
        return _.items.len;
    }

    /// Returns the front (innermost) URI, or `null` if empty.
    pub fn head(): ([]const u8)? {
        if (_.items.len == 0) return null;
        return _.items[0];
    }

    /// Returns the URI at index `idx` (0 = innermost), or `null` if out of bounds.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.len) return null;
        return _.items[idx];
    }

    /// Returns a new `List` with `value` prepended at the front.
    pub fn pushFront(value: []const u8): List! {
        const new_len = _.items.len + 1;
        let new_items = try unsafe { _.allocator.alloc([]const u8, new_len) };
        let copied: usize = 0;
        errdefer {
            for (j of 0..copied) {
                unsafe { _.allocator.free(new_items[j]); }
            }
            unsafe { _.allocator.free(new_items); }
        }
        new_items[0] = try unsafe { _.allocator.dupe(u8, value) };
        copied = 1;
        for (i of 0.._.items.len) {
            new_items[i + 1] = try unsafe { _.allocator.dupe(u8, _.items[i]) };
            copied = i + 2;
        }
        return List{
            allocator: _.allocator,
            items: new_items,
        };
    }

    /// Clone this list into a new independent `List`.
    pub fn clone(): List! {
        if (_.items.len == 0) {
            return List.init(_.allocator);
        }
        let new_items = try unsafe { _.allocator.alloc([]const u8, _.items.len) };
        let copied: usize = 0;
        errdefer {
            for (j of 0..copied) {
                unsafe { _.allocator.free(new_items[j]); }
            }
            unsafe { _.allocator.free(new_items); }
        }
        for (i of 0.._.items.len) {
            new_items[i] = try unsafe { _.allocator.dupe(u8, _.items[i]) };
            copied = i + 1;
        }
        return List{
            allocator: _.allocator,
            items: new_items,
        };
    }

    /// Returns an iterator over the URI strings from innermost to outermost.
    pub fn iter(): ListIter {
        return ListIter.init(_.items);
    }

    /// Returns the underlying slice of URI strings.
    pub fn asSlice(): []const []const u8 {
        return _.items;
    }

    /// Returns true if `uri` is present in this list.
    pub fn contains(uri: []const u8): bool {
        for (s of _.items) {
            if (std.mem.eql(u8, s, uri)) return true;
        }
        return false;
    }

    /// Structural equality between two `List`s.
    pub fn equals(other: List): bool {
        if (_.items.len != other.items.len) return false;
        for (i of 0.._.items.len) {
            if (!std.mem.eql(u8, _.items[i], other.items[i])) return false;
        }
        return true;
    }

    /// The elements in front of `tail`, when this list continues with the elements of `tail`.
    /// Mirrors upstream `List::prefix_before`.
    pub fn prefixBefore(tail: List): ListIter? {
        if (_.items.len < tail.items.len) return null;
        const prefix_len = _.items.len - tail.items.len;
        for (i of 0..tail.items.len) {
            if (!std.mem.eql(u8, _.items[prefix_len + i], tail.items[i])) {
                return null;
            }
        }
        return ListIter.initTake(_.items, prefix_len);
    }

    /// Format the scope list as `"[uri1, uri2, ...]"`, matching upstream `Resolver` debug output.
    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(allocator);
        try buf.appendByte('[');
        for (i of 0.._.items.len) {
            if (i > 0) {
                try buf.appendSlice(", ");
            }
            try buf.appendSlice(_.items[i]);
        }
        try buf.appendByte(']');
        return buf.toOwnedSlice();
    }
}

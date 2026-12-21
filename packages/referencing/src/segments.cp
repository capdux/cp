// packages/referencing/src/segments.cp
// JSON Pointer segments walked since the last subresource boundary.

const std = @import("std");

/// Kind of segment in a JSON Pointer traversal.
pub enum SegmentKind {
    Key,
    Index,
}

/// Represents a single segment in a JSON Pointer.
pub struct Segment {
    kind: SegmentKind = .Key,
    key: []const u8 = "",
    index: usize = 0,
    owned_key: bool = false,

    pub static fn fromKey(k: []const u8): Segment {
        return Segment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: false,
        };
    }

    pub static fn fromOwnedKey(k: []const u8): Segment {
        return Segment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: true,
        };
    }

    pub static fn fromIndex(idx: usize): Segment {
        return Segment{
            kind: .Index,
            key: "",
            index: idx,
            owned_key: false,
        };
    }

    pub fn isKey(): bool {
        return _.kind == .Key;
    }

    pub fn isIndex(): bool {
        return _.kind == .Index;
    }

    pub fn asKey(): ([]const u8)? {
        if (_.kind == .Key) return _.key;
        return null;
    }

    pub fn asIndex(): usize? {
        if (_.kind == .Index) return _.index;
        return null;
    }

    pub fn equalsKey(k: []const u8): bool {
        return _.kind == .Key && std.mem.eql(u8, _.key, k);
    }

    pub fn equals(other: Segment): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Key => std.mem.eql(u8, _.key, other.key),
            .Index => _.index == other.index,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_key && _.key.len > 0) {
            unsafe { allocator.free(_.key); }
            _.key = "";
            _.owned_key = false;
        }
    }
}

/// Iterator over a slice of `Segment`s.
pub struct SegmentIter {
    items: []const Segment = [],
    pos: usize = 0,

    pub static fn init(items: []const Segment): SegmentIter {
        return SegmentIter{
            items: items,
            pos: 0,
        };
    }

    pub fn next(*_): Segment? {
        if (_.pos >= _.items.len) return null;
        const item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    pub fn peek(): Segment? {
        if (_.pos >= _.items.len) return null;
        return _.items[_.pos];
    }

    pub fn remaining(): usize {
        if (_.pos >= _.items.len) return 0;
        return _.items.len - _.pos;
    }

    pub fn hasNext(): bool {
        return _.pos < _.items.len;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Dynamic collection of JSON Pointer segments walked since the last subresource boundary.
pub struct Segments {
    allocator: std.mem.Allocator,
    items: std.ArrayList(Segment),

    pub static fn init(allocator: std.mem.Allocator): Segments {
        return Segments{
            allocator: allocator,
            items: std.ArrayList(Segment).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.allocator);
        }
        _.items.deinit(_.allocator);
    }

    pub fn push(*_, seg: Segment): void! {
        try _.items.append(_.allocator, seg);
    }

    pub fn pushKey(*_, key: []const u8): void! {
        try _.items.append(_.allocator, Segment.fromKey(key));
    }

    pub fn pushKeyCopy(*_, key: []const u8): void! {
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        try _.items.append(_.allocator, Segment.fromOwnedKey(dup));
    }

    pub fn pushIndex(*_, idx: usize): void! {
        try _.items.append(_.allocator, Segment.fromIndex(idx));
    }

    pub fn pop(*_): Segment? {
        if (_.items.items.len == 0) return null;
        return _.items.pop();
    }

    pub fn clear(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.allocator);
        }
        _.items.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn get(idx: usize): Segment? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn asSlice(): []const Segment {
        return _.items.items;
    }

    pub fn iter(): SegmentIter {
        return SegmentIter.init(_.items.items);
    }

    pub fn clone(allocator: std.mem.Allocator): Segments! {
        let out = Segments.init(allocator);
        for (seg of _.items.items) {
            if (seg.isKey()) {
                try out.pushKeyCopy(seg.key);
            } else {
                try out.pushIndex(seg.index);
            }
        }
        return out;
    }

    pub fn equals(other: Segments): bool {
        if (_.items.items.len != other.items.items.len) return false;
        for (i of 0.._.items.items.len) {
            if (!_.items.items[i].equals(other.items.items[i])) return false;
        }
        return true;
    }
}

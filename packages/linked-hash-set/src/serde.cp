// Copyright 2016-2025 linked_hash_set authors
// SPDX-License-Identifier: Apache-2.0
// Pure CP 1:1 port of crates.io/linked_hash_set@0.1.6 (src/serde.rs)

const std = @import("std");

/// Sequence visitor mirroring `linked_hash_set::serde::LinkedHashSetVisitor<K>`.
///
/// Builds a `SetT` from a sequence of elements while preserving insertion order
/// and pre-allocating capacity when a size hint is available.
pub fn LinkedHashSetVisitor(comptime SetT: type, comptime T: type): type {
    return struct {
        const Self = @This();
        allocator: std.mem.Allocator,

        /// Creates a new visitor backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self { allocator: allocator };
        }

        /// Human-readable expectation message matching upstream `Visitor::expecting`.
        pub fn expecting(): []const u8 {
            
            return "a sequence";
        }

        /// Visits an ordered slice of elements and constructs a `SetT` preserving order.
        pub fn visitSlice(items: []const T): !SetT {
            let set = try SetT.withCapacity(_.allocator, items.len);
            errdefer set.deinit();
            for (i of 0..items.len) {
                * = try set.insert(items[i]);
            }
            return set;
        }

        /// Visits any iterator with `.next() -> T?` and an optional size hint.
        pub fn visitSeq(seq: anytype, size_hint: usize?): !SetT {
            const cap = size_hint ?? 0;
            let set = try SetT.withCapacity(_.allocator, cap);
            errdefer set.deinit();
            while (elem := seq.next()) {
                * = try set.insert(elem);
            }
            return set;
        }
    };
}

/// Serializes any `LinkedHashSet` into a JSON array preserving insertion order.
pub fn serializeJson(allocator: std.mem.Allocator, set: anytype): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.append(allocator, '[');
    let it = set.iter();
    let first = true;
    while (item := it.next()) {
        if (!first) {
            try out.append(allocator, ',');
        }
        first = false;
        const ItemT = @TypeOf(item);
        if (ItemT == []const u8) {
            try appendJsonString(allocator, &out, item);
        } else {
            const formatted = try std.fmt.allocPrint(allocator, "{any}", .{item});
            defer { unsafe { allocator.free(formatted); } }
            try out.appendSlice(allocator, formatted);
        }
    }
    try out.append(allocator, ']');
    return try out.toOwnedSlice(allocator);
}

fn appendJsonString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (i of 0..s.len) {
        const b = s[i];
        switch (b) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, b),
        }
    }
    try out.append(allocator, '"');
}

/// Deserializes a JSON array of integers (`i64`) into a `SetT` preserving insertion order.
pub fn deserializeJsonI64(comptime SetT: type, allocator: std.mem.Allocator, json_bytes: []const u8): !SetT {
    const parsed = try std.json.parseFromSlice([]i64, allocator, json_bytes, .{});
    defer parsed.deinit();
    const visitor = LinkedHashSetVisitor(SetT, i64).init(allocator);
    return try visitor.visitSlice(parsed.value);
}

/// Deserializes a JSON array of strings into a `SetT` (borrowing slices from `parsed` or duped).
pub fn deserializeJsonStringsOwned(comptime SetT: type, allocator: std.mem.Allocator, json_bytes: []const u8): !SetT {
    const parsed = try std.json.parseFromSlice([][]const u8, allocator, json_bytes, .{});
    defer parsed.deinit();
    let set = try SetT.withCapacity(allocator, parsed.value.len);
    errdefer {
        let it = set.iter();
        while (s := it.next()) unsafe { allocator.free(s); }
        set.deinit();
    }
    for (i of 0..parsed.value.len) {
        const duped = try unsafe { allocator.dupe(u8, parsed.value[i]) };
        const inserted = try set.insert(duped);
        if (!inserted) {
            unsafe { allocator.free(duped); }
        }
    }
    return set;
}

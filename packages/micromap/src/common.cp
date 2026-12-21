// Shared error types, key-value pairs, equality helpers, and formatting utilities for `micromap`.
// Ported 1:1 from Rust `micromap` 0.3.0.

const std = @import("std");

/// Errors returned by checked `Map` and `Set` operations.
pub error MicroMapError {
    CapacityExceeded,
    KeyNotFound,
    DuplicateDisjointKey,
    IndexOutOfBounds,
    OutOfMemory,
}

/// Owned key-value pair stored inside `Map(K, V, N)`.
pub fn KeyValue(comptime K: type, comptime V: type): type {
    return struct {
        key: K,
        value: V,
    };
}

/// Immutable pointer pair returned by `Map.getKeyValue` and `MapIter.next`.
pub fn KeyValueRef(comptime K: type, comptime V: type): type {
    return struct {
        key: *const K,
        value: *const V,
    };
}

/// Mixed immutable-key / mutable-value pointer pair returned by `MapIterMut.next`.
pub fn KeyValueMut(comptime K: type, comptime V: type): type {
    return struct {
        key: *const K,
        value: *V,
    };
}

/// Compares two keys of type `K` for value equality.
/// Handles byte slices (`[]const u8`, `[]u8`) by content equality and all other types via `std.meta.eql`.
pub fn keyEql(comptime K: type, a: K, b: K): bool {
    const info = @typeInfo(K);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice) {
                if (ptr.child == u8) {
                    return std.mem.eql(u8, a, b);
                }
                if (a.len != b.len) return false;
                for (i of 0..a.len) {
                    if (!keyEql(ptr.child, a[i], b[i])) return false;
                }
                return true;
            }
            return std.meta.eql(a, b);
        },
        else => return std.meta.eql(a, b),
    }
}

/// Compares two values of type `V` for value equality.
pub fn valEql(comptime V: type, a: V, b: V): bool {
    return keyEql(V, a, b);
}

/// Appends a Display-style textual representation of `value` into `out`.
pub fn appendDisplayValue(
    comptime T: type,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    value: T,
): !void {
    const info = @typeInfo(T);
    switch (info) {
        .void => try out.appendSlice(alloc, "()"),
        .bool => try out.appendSlice(alloc, if (value) "true" else "false"),
        .int, .comptime_int => {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .float, .comptime_float => {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .pointer => |ptr| {
            if (ptr.size == .slice && ptr.child == u8) {
                try out.appendSlice(alloc, value);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{any}", .{value});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        else => {
            const s = try std.fmt.allocPrint(alloc, "{any}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
    }
}

/// Appends a Debug/JSON-compatible representation of `value` into `out` (quotes strings).
pub fn appendDebugValue(
    comptime T: type,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    value: T,
): !void {
    const info = @typeInfo(T);
    switch (info) {
        .void => try out.appendSlice(alloc, "null"),
        .bool => try out.appendSlice(alloc, if (value) "true" else "false"),
        .int, .comptime_int => {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .float, .comptime_float => {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .pointer => |ptr| {
            if (ptr.size == .slice && ptr.child == u8) {
                try appendEscapedQuoted(alloc, out, value);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{any}", .{value});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        else => {
            const s = try std.fmt.allocPrint(alloc, "{any}", .{value});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
    }
}

/// Appends a JSON-escaped double-quoted string `"..."` into `out`.
pub fn appendEscapedQuoted(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    s: []const u8,
): !void {
    try out.append(alloc, '"');
    for (b of s) {
        switch (b) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => {
                if (b < 0x20) {
                    const esc = try std.fmt.allocPrint(alloc, "\\u00{x:0>2}", .{b});
                    defer { unsafe { alloc.free(esc); } }
                    try out.appendSlice(alloc, esc);
                } else {
                    try out.append(alloc, b);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

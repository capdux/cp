// Source: npm/classcat@5.0.5 (https://github.com/jorgebucaran/classcat, MIT) | Upstream LOC: 19 -> CP LOC: 132 (694.7%)

const std = @import("std");

/// Key-value pair representing an entry in a `ClassObject` (`{ [key: string]: boolean }`).
pub struct ClassEntry {
    pub key: []const u8,
    pub enabled: bool,
}

/// Recursive class input value mirroring `classcat`'s `Class` type:
/// `string | number | null | undefined | ClassObject | ClassArray`.
pub union(enum) ClassValue {
    none,
    str: []const u8,
    integer: i64,
    float: f64,
    array: []const ClassValue,
    object: []const ClassEntry,

    /// Construct a `null` / `undefined` / falsy value.
    pub static fn nullVal(): ClassValue {
        return .none;
    }

    /// Construct a string class value.
    pub static fn fromStr(s: []const u8): ClassValue {
        return .{ .str = s };
    }

    /// Construct an integer class value (formatted as decimal string, matching JS `"" + names`).
    pub static fn fromInt(n: i64): ClassValue {
        return .{ .integer = n };
    }

    /// Construct a floating-point class value.
    pub static fn fromFloat(f: f64): ClassValue {
        return .{ .float = f };
    }

    /// Construct a nested array of class values.
    pub static fn fromArray(items: []const ClassValue): ClassValue {
        return .{ .array = items };
    }

    /// Construct an object map of `{ className: boolean }` entries.
    pub static fn fromObject(entries: []const ClassEntry): ClassValue {
        return .{ .object = entries };
    }
}

fn appendClass(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    names: ClassValue,
): std.mem.Allocator.Error!void {
    switch (names) {
        .none => {},
        .str => |s| {
            if (s.len > 0) {
                if (out.items.len > 0) {
                    try out.append(allocator, ' ');
                }
                try out.appendSlice(allocator, s);
            }
        },
        .integer => |n| {
            const formatted = try std.fmt.allocPrint(allocator, "{d}", .{n});
            defer allocator.free(formatted);
            if (formatted.len > 0) {
                if (out.items.len > 0) {
                    try out.append(allocator, ' ');
                }
                try out.appendSlice(allocator, formatted);
            }
        },
        .float => |f| {
            const formatted = try std.fmt.allocPrint(allocator, "{d}", .{f});
            defer allocator.free(formatted);
            if (formatted.len > 0) {
                if (out.items.len > 0) {
                    try out.append(allocator, ' ');
                }
                try out.appendSlice(allocator, formatted);
            }
        },
        .array => |items| {
            let i: usize = 0;
            while (i < items.len) {
                try appendClass(allocator, out, items[i]);
                i += 1;
            }
        },
        .object => |entries| {
            let i: usize = 0;
            while (i < entries.len) {
                const entry = entries[i];
                if (entry.enabled && entry.key.len > 0) {
                    if (out.items.len > 0) {
                        try out.append(allocator, ' ');
                    }
                    try out.appendSlice(allocator, entry.key);
                }
                i += 1;
            }
        },
    }
}

/// Build a space-separated CSS class attribute string from a `ClassValue`.
/// 1:1 port of `export default function cc(names: Class): string`.
pub fn cc(allocator: std.mem.Allocator, names: ClassValue): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try appendClass(allocator, &out, names);
    return out.toOwnedSlice(allocator);
}

/// Alias for `cc`.
pub fn classcat(allocator: std.mem.Allocator, names: ClassValue): ![]u8 {
    return cc(allocator, names);
}

/// Convenience helper: build a class attribute string from a slice of `ClassValue` items.
pub fn ccArray(allocator: std.mem.Allocator, items: []const ClassValue): ![]u8 {
    return cc(allocator, ClassValue.fromArray(items));
}

/// Convenience helper: build a class attribute string from a slice of `ClassEntry` pairs.
pub fn ccObject(allocator: std.mem.Allocator, entries: []const ClassEntry): ![]u8 {
    return cc(allocator, ClassValue.fromObject(entries));
}

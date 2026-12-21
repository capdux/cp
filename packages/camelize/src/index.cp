// Source: npm/camelize@1.0.1 (https://github.com/ljharb/camelize, MIT) | Upstream LOC: 61 -> CP LOC: 64 (104.9%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

/// Convert a string to camelCase matching `/[_.-](\w|$)/g`.
pub fn camelCase(alloc: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < str.len) {
        const c = str[i];
        if (c == '_' || c == '.' || c == '-') {
            if (i + 1 == str.len) {
                i += 1;
                continue;
            }
            if (isWordChar(str[i + 1])) {
                try out.appendByte(std.ascii.toUpper(str[i + 1]));
                i += 2;
                continue;
            }
        }
        try out.appendByte(c);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Recursively walk a `std.json.Value`, transforming all object keys to camelCase.
pub fn walk(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value {
    switch (val) {
        .array => |arr| {
            let next = std.json.Array.init(alloc);
            errdefer next.deinit();
            for (i of 0..arr.items.len) {
                try next.append(try walk(alloc, arr.items[i]));
            }
            return std.json.Value { .array = next };
        },
        .object => |obj| {
            let next = std.json.ObjectMap.empty;
            errdefer next.deinit(alloc);
            let it = obj.iterator();
            while (entry := it.next()) {
                const camel = try camelCase(alloc, entry.key_ptr.*);
                const walked = try walk(alloc, entry.value_ptr.*);
                try next.put(alloc, camel, walked);
            }
            return std.json.Value { .object = next };
        },
        .string => |s| return std.json.Value { .string = try unsafe { alloc.dupe(u8, s) } },
        .number_string => |s| return std.json.Value { .number_string = try unsafe { alloc.dupe(u8, s) } },
        else => return val,
    }
}

/// Alias matching npm `camelize(obj)` for `std.json.Value` trees.
pub fn camelize(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value {
    if (val == .string) { return std.json.Value { .string = try camelCase(alloc, val.string) }; }
    return walk(alloc, val);
}

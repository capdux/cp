// Source: npm/get-value@4.1.0 (https://github.com/jonschlinkert/get-value, MIT) | Upstream LOC: 109 -> CP LOC: 108 (99.1%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub type IsValidFn = *const fn ([]const u8, std.json.Value) bool;

pub struct GetOptions {
    separator: []const u8 = ".",
    join_char: ([]const u8)? = null,
    default_value: std.json.Value? = null,
    is_valid: IsValidFn? = null,
}

fn isValidObject(v: std.json.Value): bool {
    return switch (v) { .object, .array => true, else => false };
}

fn isValidKey(key: []const u8, target: std.json.Value, options: GetOptions): bool {
    if (pred := options.is_valid) return pred(key, target);
    return true;
}

fn lookupProp(target: std.json.Value, key: []const u8): std.json.Value? {
    return switch (target) {
        .object => |obj| obj.get(key),
        .array => |arr| blk: {
            const idx = std.fmt.parseInt(usize, key, 10) catch break :blk null;
            if (idx < arr.items.len) break :blk arr.items[idx];
            break :blk null;
        },
        else => null,
    };
}

fn joinTwo(alloc: std.mem.Allocator, a: []const u8, join_char: []const u8, b: []const u8): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ a, join_char, b });
}

/// Traverses `target` using pre-split segments `segs`, supporting backslash-escaped
/// separators, greedy multi-segment fallback, `is_valid` predicate, and `default_value`.
pub fn getValueSegments(alloc: std.mem.Allocator, target_in: std.json.Value, segs: []const []const u8, options: GetOptions): !std.json.Value? {
    if (!isValidObject(target_in)) return options.default_value orelse target_in;
    if (segs.len == 0) return options.default_value;

    const join_char: []const u8 = options.join_char orelse options.separator;
    let target: std.json.Value = target_in;
    let idx: usize = 0;

    while (idx < segs.len && isValidObject(target)) {
        let owned_prop: ([]u8)? = null;
        defer if (buf := owned_prop) unsafe { alloc.free(buf); }
        let prop: []const u8 = segs[idx];

        // Unescape trailing backslashes by joining with subsequent segment(s).
        while (prop.len > 0 && prop[prop.len - 1] == '\\') {
            const next_seg: []const u8 = if (idx + 1 < segs.len) segs[idx + 1] else "";
            idx += 1;
            const joined = try joinTwo(alloc, prop[0 .. prop.len - 1], join_char, next_seg);
            if (old := owned_prop) unsafe { alloc.free(old); }
            owned_prop = joined;
            prop = joined;
        }

        if (val := lookupProp(target, prop)) {
            if (!isValidKey(prop, target, options)) return options.default_value;
            target = val;
            idx += 1;
            continue;
        }

        // Greedy fallback: join subsequent segments to match keys containing literal separators.
        let has_prop: bool = false;
        let n: usize = idx + 1;
        while (n < segs.len) {
            const joined = try joinTwo(alloc, prop, join_char, segs[n]);
            n += 1;
            if (old := owned_prop) unsafe { alloc.free(old); }
            owned_prop = joined;
            prop = joined;
            if (val := lookupProp(target, prop)) {
                if (!isValidKey(prop, target, options)) return options.default_value;
                target = val;
                idx = n;
                has_prop = true;
                break;
            }
        }
        if (!has_prop) return options.default_value;
    }

    if (idx == segs.len) return target;
    return options.default_value;
}

/// Retrieves a nested value from `target` using a separator-delimited `path` string.
pub fn getValue(alloc: std.mem.Allocator, target: std.json.Value, path: []const u8, options: GetOptions): !std.json.Value? {
    if (!isValidObject(target)) return options.default_value orelse target;
    if (direct := lookupProp(target, path)) {
        return if (isValidKey(path, target, options)) direct else options.default_value;
    }
    const sep: []const u8 = if (options.separator.len > 0) options.separator else ".";
    let segs = ManagedVec<[]const u8>.init(alloc);
    let it = std.mem.splitSequence(u8, path, sep);
    while (seg := it.next()) {
        try segs.push(seg);
    }
    return try getValueSegments(alloc, target, segs.items, options);
}

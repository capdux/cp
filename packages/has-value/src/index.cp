// Source: npm/has-value@2.0.2 (https://github.com/jonschlinkert/has-value, MIT) | Upstream LOC: 22 -> CP LOC: 24 (109.1%)
const std = @import("std");
import { getValue, getValueSegments, GetOptions } from "../../get-value/src/index.cp";
import { has } from "../../has-values/src/index.cp";

pub const HasValueOptions = GetOptions;

fn isObject(val: std.json.Value): bool {
    return switch (val) { .object, .array => true, else => false };
}

/// Returns true if the nested dot-path property exists and has a non-empty value.
pub fn hasValue(alloc: std.mem.Allocator, obj: std.json.Value, path: []const u8, options: HasValueOptions): !bool {
    if (!isObject(obj)) return false;
    const found = (try getValue(alloc, obj, path, options)) orelse return false;
    return has(found);
}

/// Returns true if the nested pre-split segment path exists and has a non-empty value.
pub fn hasValueSegments(alloc: std.mem.Allocator, obj: std.json.Value, segs: []const []const u8, options: HasValueOptions): !bool {
    if (!isObject(obj)) return false;
    const found = (try getValueSegments(alloc, obj, segs, options)) orelse return false;
    return has(found);
}

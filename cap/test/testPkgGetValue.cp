// Tests for get-value (npm/get-value@4.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { getValue, getValueSegments, GetOptions } from "get-value";

fn rejectSecret(key: []const u8, _: std.json.Value): bool {
    return !std.mem.eql(u8, key, "secret");
}

test("get-value: nested dot paths, arrays, defaults, and direct keys", () => {
    const alloc = std.testing.allocator;
    const json_src = "{\"a\":{\"b\":{\"c\":\"hello\"},\"arr\":[10,20,30]},\"x.y\":\"direct\",\"p.q\":{\"r\":42},\"secret\":\"hidden\"}";
    const parsed = try std.json.parseFromSlice(std.json.Value, alloc, json_src, .{});
    defer parsed.deinit();

    // Nested dot path
    const v1 = (try getValue(alloc, parsed.value, "a.b.c", GetOptions {})).?;
    expect(std.mem.eql(u8, v1.string, "hello")).toBe(true);

    // Array indexing
    const v2 = (try getValue(alloc, parsed.value, "a.arr.1", GetOptions {})).?;
    expect(v2.integer).toBe(20);

    // Direct literal key containing dots
    const v3 = (try getValue(alloc, parsed.value, "x.y", GetOptions {})).?;
    expect(std.mem.eql(u8, v3.string, "direct")).toBe(true);

    // Greedy fallback for nested object with literal dot in key ("p.q" -> "r")
    const v4 = (try getValue(alloc, parsed.value, "p.q.r", GetOptions {})).?;
    expect(v4.integer).toBe(42);

    // Backslash-escaped dot separator
    const v5 = (try getValue(alloc, parsed.value, "p\\.q.r", GetOptions {})).?;
    expect(v5.integer).toBe(42);

    // Missing path returns null or default_value
    const v6 = try getValue(alloc, parsed.value, "a.b.missing", GetOptions {});
    expect(v6 == null).toBe(true);

    const def_val = std.json.Value { .integer = 99 };
    const v7 = (try getValue(alloc, parsed.value, "a.b.missing", GetOptions { default_value: def_val })).?;
    expect(v7.integer).toBe(99);

    // isValid predicate blocks secret key
    const v8 = try getValue(alloc, parsed.value, "secret", GetOptions { is_valid: rejectSecret });
    expect(v8 == null).toBe(true);
});

test("get-value: custom separator and pre-split segments", () => {
    const alloc = std.testing.allocator;
    const json_src = "{\"a\":{\"b\":{\"c\":7}}}";
    const parsed = try std.json.parseFromSlice(std.json.Value, alloc, json_src, .{});
    defer parsed.deinit();

    const v1 = (try getValue(alloc, parsed.value, "a/b/c", GetOptions { separator: "/" })).?;
    expect(v1.integer).toBe(7);

    const segs: [3][]const u8 = ["a", "b", "c"];
    const v2 = (try getValueSegments(alloc, parsed.value, &segs, GetOptions {})).?;
    expect(v2.integer).toBe(7);
});

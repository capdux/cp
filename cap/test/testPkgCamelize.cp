// Tests for camelize (npm/camelize@1.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { camelCase, camelize } from "camelize";

test("camelize: converts strings and nested JSON object keys", () => {
    const alloc = std.testing.allocator;

    const s1 = try camelCase(alloc, "fee_fie_foe");
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "feeFieFoe")).toBe(true);

    const s2 = try camelCase(alloc, "foo-bar.baz_");
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "fooBarBaz")).toBe(true);

    const s3 = try camelCase(alloc, "foo__bar");
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "foo_bar")).toBe(true);

    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const a = arena.allocator();

    const parsed = try std.json.parseFromSlice(
        std.json.Value,
        a,
        "{\"fee_fie_foe\":\"fum\",\"beep_boop\":[{\"abc.xyz\":\"mno\"},{\"foo-bar\":\"baz\"}]}",
        .{},
    );
    const out = try camelize(a, parsed.value);
    expect(out == .object).toBe(true);
    expect(out.object.get("feeFieFoe") != null).toBe(true);
    expect(std.mem.eql(u8, out.object.get("feeFieFoe").?.string, "fum")).toBe(true);
    const arr = out.object.get("beepBoop").?.array;
    expect(arr.items.len).toBe(2);
    expect(std.mem.eql(u8, arr.items[0].object.get("abcXyz").?.string, "mno")).toBe(true);
    expect(std.mem.eql(u8, arr.items[1].object.get("fooBar").?.string, "baz")).toBe(true);
});

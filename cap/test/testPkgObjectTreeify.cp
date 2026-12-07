// Tests for object-treeify (npm/object-treeify@5.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TreeifyOptions,
    treeify,
    treeifyLines,
    freeLines,
    assertCondition,
} from "object-treeify";

fn sortAsc(a: []const u8, b: []const u8): i32 {
    return switch (std.mem.order(u8, a, b)) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

test("object-treeify: basic nested tree formatting", () => {
    const alloc = std.testing.allocator;
    const parsed = try std.json.parseFromSlice(
        std.json.Value,
        alloc,
        "{\"nested\":{\"flag\":true,\"count\":42},\"msg\":\"hello\",\"empty\":null}",
        .{},
    );
    defer parsed.deinit();

    const out = try treeify(alloc, &parsed.value, TreeifyOptions {});
    defer alloc.free(out);

    const expected =
        "├─ nested\n" ++
        "│  ├─ flag: true\n" ++
        "│  └─ count: 42\n" ++
        "├─ msg: hello\n" ++
        "└─ empty";
    expect(std.mem.eql(u8, out, expected)).toBe(true);
});

test("object-treeify: custom sortFn and lines output", () => {
    const alloc = std.testing.allocator;
    const parsed = try std.json.parseFromSlice(std.json.Value, alloc, "{\"z_key\":1,\"a_key\":2}", .{});
    defer parsed.deinit();

    const lines = try treeifyLines(alloc, &parsed.value, TreeifyOptions { sortFn: sortAsc });
    defer freeLines(alloc, lines);

    expect(lines.len == 2).toBe(true);
    expect(std.mem.eql(u8, lines[0], "├─ a_key: 2")).toBe(true);
    expect(std.mem.eql(u8, lines[1], "└─ z_key: 1")).toBe(true);
});

test("object-treeify: circular reference detection and assertCondition", () => {
    const alloc = std.testing.allocator;
    let map = std.json.ObjectMap.init(alloc);
    defer map.deinit();
    try map.put("self", std.json.Value { .null = {} });
    const root = std.json.Value { .object = map };
    map.values()[0] = root;

    const out = try treeify(alloc, &root, TreeifyOptions {});
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "└─ self (circular ref.)")).toBe(true);

    try assertCondition(true, "ok");
    const failed = assertCondition(false, "boom");
    expect(failed == error.AssertionFailed).toBe(true);
});

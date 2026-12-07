// Tests for object-treeify (npm/object-treeify@5.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    TreeEntry,
    TreeNode,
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
    const leaf_true = TreeNode.fromBool(true);
    const leaf_num = TreeNode.fromInt(42);
    const leaf_str = TreeNode.fromStr("hello");
    const leaf_null = TreeNode.nullVal();

    const child_entries: [2]TreeEntry = [
        TreeEntry { key: "flag", value: &leaf_true },
        TreeEntry { key: "count", value: &leaf_num },
    ];
    const child_obj = TreeNode.fromObject(&child_entries);

    const root_entries: [3]TreeEntry = [
        TreeEntry { key: "nested", value: &child_obj },
        TreeEntry { key: "msg", value: &leaf_str },
        TreeEntry { key: "empty", value: &leaf_null },
    ];
    const root = TreeNode.fromObject(&root_entries);

    const out = try treeify(alloc, &root, TreeifyOptions {});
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
    const v1 = TreeNode.fromInt(1);
    const v2 = TreeNode.fromInt(2);
    const entries: [2]TreeEntry = [
        TreeEntry { key: "z_key", value: &v1 },
        TreeEntry { key: "a_key", value: &v2 },
    ];
    const root = TreeNode.fromObject(&entries);

    const lines = try treeifyLines(alloc, &root, TreeifyOptions { sortFn: sortAsc });
    defer freeLines(alloc, lines);

    expect(lines.len == 2).toBe(true);
    expect(std.mem.eql(u8, lines[0], "├─ a_key: 2")).toBe(true);
    expect(std.mem.eql(u8, lines[1], "└─ z_key: 1")).toBe(true);
});

test("object-treeify: circular reference detection", () => {
    const alloc = std.testing.allocator;
    let self_entries: [1]TreeEntry = undefined;
    let root = TreeNode.fromObject(&self_entries);
    self_entries[0] = TreeEntry { key: "self", value: &root };
    root = TreeNode.fromObject(&self_entries);

    const out = try treeify(alloc, &root, TreeifyOptions {});
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "└─ self (circular ref.)")).toBe(true);

    try assertCondition(true, "ok");
    const failed = assertCondition(false, "boom");
    expect(failed == error.AssertionFailed).toBe(true);
});

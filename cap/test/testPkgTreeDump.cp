// Tests for tree-dump (npm/tree-dump@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { TreeNode, printTree, printBinary, printJson } from "tree-dump";

test("tree-dump: printTree with nested branches and null skipping", () => {
    const alloc = std.testing.allocator;

    const subChildren: [2]TreeNode? = [
        TreeNode.leaf("grandchild-a"),
        TreeNode.leaf("grandchild-b"),
    ];
    const children: [4]TreeNode? = [
        TreeNode.branch("first", &subChildren),
        null,
        TreeNode.leaf("second"),
        null,
    ];
    const root = TreeNode.branch("root", &children);
    const out = try root.toString(alloc, "");
    defer alloc.free(out);

    const expected =
        "root\n" ++
        "├─ first\n" ++
        "│  ├─ grandchild-a\n" ++
        "│  └─ grandchild-b\n" ++
        "└─ second";
    expect(std.mem.eql(u8, out, expected)).toBe(true);

    const direct = try printTree(alloc, "  ", &subChildren);
    defer alloc.free(direct);
    expect(std.mem.eql(u8, direct, "\n  ├─ grandchild-a\n  └─ grandchild-b")).toBe(true);
});

test("tree-dump: printBinary and printJson", () => {
    const alloc = std.testing.allocator;

    const bin = try printBinary(alloc, "", TreeNode.leaf("L"), TreeNode.leaf("R"));
    defer alloc.free(bin);
    expect(std.mem.eql(u8, bin, "\n← L\n→ R")).toBe(true);

    const j = try printJson(alloc, "  ", "{\n  \"a\": 1\n}");
    defer alloc.free(j);
    expect(std.mem.eql(u8, j, "{\n    \"a\": 1\n  }")).toBe(true);

    const jEmpty = try printJson(alloc, "  ", "");
    defer alloc.free(jEmpty);
    expect(std.mem.eql(u8, jEmpty, "nil")).toBe(true);
});

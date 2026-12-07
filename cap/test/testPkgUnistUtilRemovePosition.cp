// Tests for unist-util-remove-position (npm/unist-util-remove-position@5.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    UNIST_NONE,
    Point,
    Position,
    Options,
    UnistTree,
    removePosition,
    removePositionAt,
    removeNodePosition,
} from "unist-util-remove-position";

fn samplePos(line: usize, start_col: usize, end_col: usize): Position {
    return Position {
        start: Point { line: line, column: start_col, offset: null },
        end: Point { line: line, column: end_col, offset: null },
    };
}

test("unist-util-remove-position: default (force=false) sets position to null", () => {
    const alloc = std.testing.allocator;
    let tree = UnistTree.init(alloc);
    defer tree.deinit();

    const root = try tree.addNode("root", "", UNIST_NONE, samplePos(1, 1, 20));
    const para = try tree.addNode("paragraph", "", root, samplePos(1, 1, 10));
    const txt = try tree.addNode("text", "hello", para, samplePos(1, 1, 6));

    expect(tree.nodes.items[root].position != null).toBe(true);
    expect(tree.nodes.items[para].position != null).toBe(true);
    expect(tree.nodes.items[txt].position != null).toBe(true);

    try removePosition(&tree, null);

    expect(tree.nodes.items[root].position == null).toBe(true);
    expect(tree.nodes.items[para].position == null).toBe(true);
    expect(tree.nodes.items[txt].position == null).toBe(true);
    expect(tree.nodes.items[root].has_position_key).toBe(true);
    expect(tree.nodes.items[txt].has_position_key).toBe(true);
});

test("unist-util-remove-position: force=true deletes position key", () => {
    const alloc = std.testing.allocator;
    let tree = UnistTree.init(alloc);
    defer tree.deinit();

    const root = try tree.addNode("root", "", UNIST_NONE, samplePos(1, 1, 10));
    const leaf = try tree.addNode("text", "world", root, samplePos(1, 1, 6));

    try removePosition(&tree, Options { force: true });

    expect(tree.nodes.items[root].position == null).toBe(true);
    expect(tree.nodes.items[root].has_position_key).toBe(false);
    expect(tree.nodes.items[leaf].position == null).toBe(true);
    expect(tree.nodes.items[leaf].has_position_key).toBe(false);
});

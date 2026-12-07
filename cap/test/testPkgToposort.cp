// Tests for toposort (npm/toposort@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { toposort, array, Edge } from "toposort";

test("toposort: acyclic dependency graph", () => {
    const alloc = std.testing.allocator;
    const edges: [4]Edge = [
        Edge { from: "put on your shoes", to: "tie your shoes" },
        Edge { from: "put on your shirt", to: "put on your jacket" },
        Edge { from: "put on your shorts", to: "put on your jacket" },
        Edge { from: "put on your shorts", to: "put on your shoes" },
    ];
    const sorted = try toposort(alloc, &edges);
    defer alloc.free(sorted);
    expect(sorted.len == 5).toBe(true);

    let idx_shorts: usize = 0;
    let idx_shoes: usize = 0;
    let idx_tie: usize = 0;
    let idx_shirt: usize = 0;
    let idx_jacket: usize = 0;
    for (i of 0..sorted.len) {
        if (std.mem.eql(u8, sorted[i], "put on your shorts")) idx_shorts = i;
        if (std.mem.eql(u8, sorted[i], "put on your shoes")) idx_shoes = i;
        if (std.mem.eql(u8, sorted[i], "tie your shoes")) idx_tie = i;
        if (std.mem.eql(u8, sorted[i], "put on your shirt")) idx_shirt = i;
        if (std.mem.eql(u8, sorted[i], "put on your jacket")) idx_jacket = i;
    }
    expect(idx_shorts < idx_shoes).toBe(true);
    expect(idx_shoes < idx_tie).toBe(true);
    expect(idx_shirt < idx_jacket).toBe(true);
    expect(idx_shorts < idx_jacket).toBe(true);
});

test("toposort: cyclic dependency returns error.CyclicDependency", () => {
    const alloc = std.testing.allocator;
    const edges: [3]Edge = [
        Edge { from: "a", to: "b" },
        Edge { from: "b", to: "c" },
        Edge { from: "c", to: "a" },
    ];
    const res = toposort(alloc, &edges);
    expect(res == error.CyclicDependency).toBe(true);
});

test("toposort: array with isolated nodes and unknown node error", () => {
    const alloc = std.testing.allocator;
    const nodes: [3][]const u8 = [ "a", "b", "isolated" ];
    const edges: [1]Edge = [ Edge { from: "a", to: "b" } ];
    const sorted = try array(alloc, &nodes, &edges);
    defer alloc.free(sorted);
    expect(sorted.len == 3).toBe(true);

    const bad_edges: [1]Edge = [ Edge { from: "a", to: "missing" } ];
    const bad = array(alloc, &nodes, &bad_edges);
    expect(bad == error.UnknownNode).toBe(true);
});

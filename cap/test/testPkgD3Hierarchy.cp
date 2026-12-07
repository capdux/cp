// Tests for d3-hierarchy (npm/d3-hierarchy@3.1.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Hierarchy,
    StratifyRow,
    stratify,
    Circle,
    packEnclose,
    packSiblings,
    PackLayout,
    ClusterLayout,
    TreeLayout,
    TreemapLayout,
    TreemapTile,
    PartitionLayout,
} from "d3-hierarchy";

test("d3-hierarchy: stratify, sum, count, path, lca", () => {
    const alloc = std.testing.allocator;
    const rows: [5]StratifyRow = [
        StratifyRow { id: "root", parent_id: null, value: 0.0 },
        StratifyRow { id: "a", parent_id: "root", value: 0.0 },
        StratifyRow { id: "b", parent_id: "root", value: 30.0 },
        StratifyRow { id: "a1", parent_id: "a", value: 10.0 },
        StratifyRow { id: "a2", parent_id: "a", value: 20.0 },
    ];
    let h = try stratify(alloc, &rows);
    defer h.deinit();

    try h.sum();
    expect(h.nodes.items[h.root].value == 60.0).toBe(true);
    expect(h.nodes.items[1].value == 30.0).toBe(true);

    const p = try h.pathBetween(alloc, 3, 2);
    defer alloc.free(p);
    // a1 -> a -> root -> b
    expect(p.len == 4).toBe(true);
    expect(p[0] == 3 && p[1] == 1 && p[2] == 0 && p[3] == 2).toBe(true);

    const lvs = try h.leaves(alloc, h.root);
    defer alloc.free(lvs);
    expect(lvs.len == 3).toBe(true);

    try h.count();
    expect(h.nodes.items[h.root].value == 3.0).toBe(true);
});

test("d3-hierarchy: packEnclose, packSiblings, PackLayout", () => {
    const alloc = std.testing.allocator;
    const cs: [3]Circle = [
        Circle { x: 0.0, y: 0.0, r: 1.0 },
        Circle { x: 2.0, y: 0.0, r: 1.0 },
        Circle { x: 1.0, y: 1.7320508, r: 1.0 },
    ];
    const enc = (try packEnclose(alloc, &cs)).?;
    expect(enc.r > 2.0 && enc.r < 2.2).toBe(true);

    let sibs: [4]Circle = [
        Circle { r: 10.0 },
        Circle { r: 20.0 },
        Circle { r: 15.0 },
        Circle { r: 5.0 },
    ];
    const rr = try packSiblings(alloc, &sibs);
    expect(rr > 20.0).toBe(true);

    let h = try Hierarchy.init(alloc, "root", 0.0);
    defer h.deinit();
    * = try h.addChild(0, "c1", 25.0);
    * = try h.addChild(0, "c2", 16.0);
    * = try h.addChild(0, "c3", 9.0);
    try h.sum();

    const pl = PackLayout { dx: 100.0, dy: 100.0 };
    try pl.layout(alloc, &h);
    expect(h.nodes.items[0].x == 50.0 && h.nodes.items[0].y == 50.0).toBe(true);
    expect(h.nodes.items[0].r > 49.0 && h.nodes.items[0].r <= 50.1).toBe(true);
});

test("d3-hierarchy: TreeLayout, ClusterLayout, TreemapLayout, PartitionLayout", () => {
    const alloc = std.testing.allocator;
    let h = try Hierarchy.init(alloc, "root", 0.0);
    defer h.deinit();
    const a = try h.addChild(0, "a", 0.0);
    * = try h.addChild(0, "b", 40.0);
    * = try h.addChild(a, "a1", 30.0);
    * = try h.addChild(a, "a2", 30.0);
    try h.sum();

    const tl = TreeLayout { dx: 100.0, dy: 200.0 };
    try tl.layout(alloc, &h);
    expect(h.nodes.items[0].y == 0.0).toBe(true);
    expect(h.nodes.items[3].y == 200.0).toBe(true);

    const cl = ClusterLayout { dx: 100.0, dy: 200.0 };
    try cl.layout(alloc, &h);
    expect(h.nodes.items[2].y == 200.0 && h.nodes.items[3].y == 200.0).toBe(true);

    const tm = TreemapLayout { dx: 100.0, dy: 100.0, tile: TreemapTile.squarify };
    try tm.layout(alloc, &h);
    expect(h.nodes.items[0].x0 == 0.0 && h.nodes.items[0].x1 == 100.0).toBe(true);
    expect(h.nodes.items[2].x1 > h.nodes.items[2].x0).toBe(true);

    const tm_bin = TreemapLayout { dx: 100.0, dy: 100.0, tile: TreemapTile.binary };
    try tm_bin.layout(alloc, &h);
    expect(h.nodes.items[3].y1 > h.nodes.items[3].y0).toBe(true);

    const pt = PartitionLayout { dx: 120.0, dy: 90.0 };
    try pt.layout(alloc, &h);
    expect(h.nodes.items[0].y0 == 0.0 && h.nodes.items[0].y1 == 30.0).toBe(true);
});

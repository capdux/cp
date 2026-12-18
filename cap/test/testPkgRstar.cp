// Tests for rstar (crates.io/rstar@0.14.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Point2,
    Point3,
    AABB2,
    AABB3,
    Line2,
    Rectangle2,
    PointWithData,
    PointObject2,
    PointObject3,
    CachedEnvelope,
    RTree2,
    RTree3,
    RTreeParams,
    RTreeIter2,
    LocateInEnvelopeIter2,
    LocateWithinDistanceIter2,
    bulkLoadSequential3,
    collectWithinDistance3,
} from "rstar";

test("rstar: RTree2 insert, splits, forced reinsertion, locate, k-NN & remove", () => {
    const alloc = std.testing.allocator;
    let tree = RTree2(PointObject2).init(alloc);
    defer tree.deinit();

    // Insert 10x10 grid = 100 points (triggers multiple R*-tree splits & forced reinsertions)
    for (gx of 0..10) {
        for (gy of 0..10) {
            try tree.insert(PointObject2.new(@floatFromInt(gx), @floatFromInt(gy)));
        }
    }
    expect(tree.size()).toBe(100);
    expect(tree.depth() >= 2).toBe(true);
    expect(tree.validateInvariants()).toBe(true);

    // Exact point lookup
    const found = tree.locateAtPoint(Point2.new(4.0, 7.0));
    expect(found != null).toBe(true);
    expect(found.?.point.eql(Point2.new(4.0, 7.0))).toBe(true);
    expect(tree.locateAtPoint(Point2.new(4.5, 7.0)) == null).toBe(true);

    // Envelope range query [2..4] x [3..5] -> 3 * 3 = 9 points
    const box = AABB2.fromCorners(Point2.new(2.0, 3.0), Point2.new(4.0, 5.0));
    const in_box = try tree.locateInEnvelope(alloc, box);
    defer alloc.free(in_box);
    expect(in_box.len).toBe(9);

    // Within distance radius 1.0 of (5, 5) -> 5 points: (5,5), (4,5), (6,5), (5,4), (5,6)
    const nearby = try tree.locateWithinDistance(alloc, Point2.new(5.0, 5.0), 1.0);
    defer alloc.free(nearby);
    expect(nearby.len).toBe(5);

    // Single nearest neighbor & exact k-NN
    const nn = tree.nearestNeighbor(Point2.new(3.1, 6.2)).?;
    expect(nn.point.eql(Point2.new(3.0, 6.0))).toBe(true);

    const knn = try tree.nearestNeighbors(alloc, Point2.new(5.0, 5.0), 5);
    defer alloc.free(knn);
    expect(knn.len).toBe(5);
    expect(knn[0].distance2 == 0.0).toBe(true);
    expect(knn[4].distance2 == 1.0).toBe(true);

    // Remove 25 points (triggers underflow & orphan reinsertion)
    for (gx of 0..5) {
        for (gy of 0..5) {
            const rem = try tree.removeAtPoint(Point2.new(@floatFromInt(gx), @floatFromInt(gy)));
            expect(rem != null).toBe(true);
        }
    }
    expect(tree.size()).toBe(75);
    expect(tree.validateInvariants()).toBe(true);
    expect(tree.locateAtPoint(Point2.new(2.0, 2.0)) == null).toBe(true);
    expect(tree.locateAtPoint(Point2.new(7.0, 7.0)) != null).toBe(true);
});

test("rstar: bulkLoad, dual-tree spatial join, Line2/Rectangle2/CachedEnvelope & RTree3", () => {
    const alloc = std.testing.allocator;

    // Bulk load 64 points with data
    let pts: [64]PointWithData<usize> = undefined;
    for (i of 0..64) {
        const x: f64 = @floatFromInt(@rem(i, 8));
        const y: f64 = @floatFromInt(@divTrunc(i, 8));
        pts[i] = PointWithData(usize).new(Point2.new(x, y), @intCast(i));
    }
    let bulk = try RTree2(PointWithData(usize)).bulkLoad(alloc, &pts);
    defer bulk.deinit();
    expect(bulk.size()).toBe(64);
    expect(bulk.validateInvariants()).toBe(true);

    const popped = (try bulk.popNearestNeighbor(Point2.new(2.05, 3.05))).?;
    expect(popped.data).toBe(3 * 8 + 2);
    expect(bulk.size()).toBe(63);

    // Dual-tree intersection between rectangles and line segments
    let rect_tree = RTree2(Rectangle2).init(alloc);
    defer rect_tree.deinit();
    try rect_tree.insert(Rectangle2.fromCorners(Point2.new(0.0, 0.0), Point2.new(2.0, 2.0)));
    try rect_tree.insert(Rectangle2.fromCorners(Point2.new(10.0, 10.0), Point2.new(12.0, 12.0)));

    let line_tree = RTree2(CachedEnvelope(Line2)).init(alloc);
    defer line_tree.deinit();
    try line_tree.insert(CachedEnvelope(Line2).new(Line2.new(Point2.new(1.0, -1.0), Point2.new(1.0, 3.0))));
    try line_tree.insert(CachedEnvelope(Line2).new(Line2.new(Point2.new(5.0, 5.0), Point2.new(6.0, 6.0))));

    const pairs = try rect_tree.intersectionCandidatesWithOtherTree(CachedEnvelope(Line2), alloc, &line_tree);
    defer alloc.free(pairs);
    expect(pairs.len).toBe(1);

    // 3D RTree3 test
    let tree3 = RTree3(PointObject3).init(alloc);
    defer tree3.deinit();
    for (i of 0..27) {
        const x: f64 = @floatFromInt(@rem(i, 3));
        const y: f64 = @floatFromInt(@rem(@divTrunc(i, 3), 3));
        const z: f64 = @floatFromInt(@divTrunc(i, 9));
        try tree3.insert(PointObject3.new(x, y, z));
    }
    expect(tree3.size()).toBe(27);
    const nn3 = tree3.nearestNeighbor(Point3.new(1.9, 1.1, 2.2)).?;
    expect(nn3.point.eql(Point3.new(2.0, 1.0, 2.0))).toBe(true);

    // Lazy zero-alloc iterators on bulk tree
    let all_it = RTreeIter2(PointWithData(usize)).init(&bulk.pool, bulk.root_id);
    expect(all_it.count()).toBe(63);

    let env_it = LocateInEnvelopeIter2(PointWithData(usize)).init(
        &bulk.pool,
        bulk.root_id,
        AABB2.fromCorners(Point2.new(0.0, 0.0), Point2.new(1.0, 1.0)),
    );
    let env_count: usize = 0;
    while (item := env_it.next()) {
        * = item;
        env_count += 1;
    }
    expect(env_count).toBe(4);

    // 3D range query within distance 1.0 of (1, 1, 1) -> center + 6 axis neighbors = 7 points
    const near3 = try collectWithinDistance3(PointObject3, alloc, &tree3.pool, tree3.root_id, Point3.new(1.0, 1.0, 1.0), 1.0);
    defer alloc.free(near3);
    expect(near3.len).toBe(7);
});

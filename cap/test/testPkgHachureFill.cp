// Tests for hachure-fill (npm/hachure-fill@0.5.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Point,
    Line,
    hachureLines,
    hachureLinesSingle,
    rotatePoints,
    areSamePoints,
} from "hachure-fill";

test("hachure-fill: horizontal fill of a square", () => {
    const alloc = std.testing.allocator;
    const square: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(10.0, 0.0),
        Point.init(10.0, 10.0),
        Point.init(0.0, 10.0),
    ];
    const lines = try hachureLinesSingle(alloc, &square, 2.0, 0.0, 1.0);
    defer alloc.free(lines);

    // y = 0, 2, 4, 6, 8 -> 5 lines spanning x = 0..10
    expect(lines.len == 5).toBe(true);
    expect(lines[0].start.x == 0.0).toBe(true);
    expect(lines[0].end.x == 10.0).toBe(true);
    expect(lines[0].start.y == 0.0).toBe(true);
    expect(lines[4].start.y == 8.0).toBe(true);
});

test("hachure-fill: angled fill produces lines", () => {
    const alloc = std.testing.allocator;
    const rect: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(20.0, 0.0),
        Point.init(20.0, 20.0),
        Point.init(0.0, 20.0),
    ];
    const lines = try hachureLinesSingle(alloc, &rect, 4.0, 45.0, 1.0);
    defer alloc.free(lines);
    expect(lines.len > 0).toBe(true);
});

test("hachure-fill: multiple polygons and helpers", () => {
    const alloc = std.testing.allocator;
    const p1: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(4.0, 0.0),
        Point.init(4.0, 4.0),
        Point.init(0.0, 4.0),
    ];
    const p2: [4]Point = [
        Point.init(10.0, 0.0),
        Point.init(14.0, 0.0),
        Point.init(14.0, 4.0),
        Point.init(10.0, 4.0),
    ];
    const polys: [2][]const Point = [&p1, &p2];
    const lines = try hachureLines(alloc, &polys, 2.0, 0.0, 1.0);
    defer alloc.free(lines);

    // 2 scanlines (y=0, y=2), 2 segments per scanline = 4 lines
    expect(lines.len == 4).toBe(true);
    expect(areSamePoints(Point.init(1.0, 2.0), Point.init(1.0, 2.0))).toBe(true);
    expect(areSamePoints(Point.init(1.0, 2.0), Point.init(1.0, 3.0))).toBe(false);

    let rot_pts: [1]Point = [Point.init(1.0, 0.0)];
    rotatePoints(&rot_pts, Point.init(0.0, 0.0), 90.0);
    expect(@abs(rot_pts[0].x) < 1e-9).toBe(true);
    expect(@abs(rot_pts[0].y - 1.0) < 1e-9).toBe(true);
});

// Tests for d3-polygon (npm d3-polygon@3.0.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Point,
    polygonArea,
    polygonCentroid,
    polygonHull,
    polygonContains,
    polygonLength,
    cross,
    lexicographicOrder,
} from "../../packages/d3-polygon/src/index.cp";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    return @abs(a - b) <= eps;
}

test("1. d3-polygon — polygonArea for closed and open polygons", () => {
    const ccwSquare = [
        Point.init(0.0, 0.0),
        Point.init(0.0, 1.0),
        Point.init(1.0, 1.0),
        Point.init(1.0, 0.0),
    ];
    expect(approxEq(polygonArea(&ccwSquare), 1.0, 1e-12)).toBe(true);

    const cwSquare = [
        Point.init(0.0, 0.0),
        Point.init(1.0, 0.0),
        Point.init(1.0, 1.0),
        Point.init(0.0, 1.0),
    ];
    expect(approxEq(polygonArea(&cwSquare), -1.0, 1e-12)).toBe(true);

    expect(polygonArea(ccwSquare[0..0])).toBe(0.0);
});

test("2. d3-polygon — polygonCentroid for square and triangle", () => {
    const square = [
        Point.init(0.0, 0.0),
        Point.init(0.0, 2.0),
        Point.init(2.0, 2.0),
        Point.init(2.0, 0.0),
    ];
    const c = polygonCentroid(&square);
    expect(approxEq(c.x, 1.0, 1e-12)).toBe(true);
    expect(approxEq(c.y, 1.0, 1e-12)).toBe(true);

    const tri = [
        Point.init(0.0, 0.0),
        Point.init(3.0, 0.0),
        Point.init(0.0, 6.0),
    ];
    const tc = polygonCentroid(&tri);
    expect(approxEq(tc.x, 1.0, 1e-12)).toBe(true);
    expect(approxEq(tc.y, 2.0, 1e-12)).toBe(true);
});

test("3. d3-polygon — polygonLength for square and 3-4-5 triangle", () => {
    const square = [
        Point.init(0.0, 0.0),
        Point.init(0.0, 1.0),
        Point.init(1.0, 1.0),
        Point.init(1.0, 0.0),
    ];
    expect(approxEq(polygonLength(&square), 4.0, 1e-12)).toBe(true);

    const tri = [
        Point.init(0.0, 0.0),
        Point.init(3.0, 0.0),
        Point.init(0.0, 4.0),
    ];
    expect(approxEq(polygonLength(&tri), 12.0, 1e-12)).toBe(true);
});

test("4. d3-polygon — polygonContains inside and outside", () => {
    const square = [
        Point.init(0.0, 0.0),
        Point.init(0.0, 2.0),
        Point.init(2.0, 2.0),
        Point.init(2.0, 0.0),
    ];
    expect(polygonContains(&square, Point.init(1.0, 1.0))).toBe(true);
    expect(polygonContains(&square, Point.init(0.5, 1.5))).toBe(true);
    expect(polygonContains(&square, Point.init(-0.1, 1.0))).toBe(false);
    expect(polygonContains(&square, Point.init(2.5, 1.0))).toBe(false);
    expect(polygonContains(&square, Point.init(1.0, 2.5))).toBe(false);
});

test("5. d3-polygon — polygonHull monotone chain & fewer than 3 points", () => {
    const allocator = std.testing.allocator;

    const twoPts = [
        Point.init(0.0, 0.0),
        Point.init(1.0, 1.0),
    ];
    const nullHull = try polygonHull(allocator, &twoPts);
    expect(nullHull == null).toBe(true);

    const pts = [
        Point.init(0.0, 0.0),
        Point.init(2.0, 0.0),
        Point.init(2.0, 2.0),
        Point.init(0.0, 2.0),
        Point.init(1.0, 1.0),
        Point.init(1.0, 0.5),
        Point.init(0.5, 1.2),
    ];
    const maybeHull = try polygonHull(allocator, &pts);
    expect(maybeHull != null).toBe(true);
    const h = maybeHull.?;
    defer allocator.free(h);

    expect(h.len).toBe(4);
    expect(approxEq(@abs(polygonArea(h)), 4.0, 1e-12)).toBe(true);
    expect(approxEq(polygonLength(h), 8.0, 1e-12)).toBe(true);
    expect(polygonContains(h, Point.init(1.0, 1.0))).toBe(true);
});

test("6. d3-polygon — cross and lexicographicOrder helpers", () => {
    const a = Point.init(0.0, 0.0);
    const b = Point.init(1.0, 0.0);
    const c = Point.init(1.0, 1.0);
    expect(cross(a, b, c) > 0.0).toBe(true);
    expect(cross(a, c, b) < 0.0).toBe(true);
    expect(lexicographicOrder(a, b) < 0.0).toBe(true);
    expect(lexicographicOrder(b, c) < 0.0).toBe(true);
    expect(lexicographicOrder(b, b)).toBe(0.0);
});

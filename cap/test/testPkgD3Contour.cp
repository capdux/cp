// Tests for d3-contour (npm d3-contour@4.0.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ContourError,
    Point,
    DataPoint,
    Contours,
    ContourDensity,
    contours,
    contourDensity,
    area,
    ringContains,
    contains,
    smooth1,
    thresholdSturges,
    extentFinite,
    ticks,
} from "../../packages/d3-contour/src/index.cp";

test("1. d3-contour — geometry helpers (area, ringContains, contains, smooth1)", () => {
    const sq: [4]Point = .{
        Point.init(0.0, 0.0),
        Point.init(0.0, 2.0),
        Point.init(2.0, 2.0),
        Point.init(2.0, 0.0),
    };
    // Clockwise in screen coords has positive shoelace area per d3-contour convention.
    expect(area(&sq) > 0.0).toBe(true);
    expect(ringContains(&sq, Point.init(1.0, 1.0))).toBe(1);
    expect(ringContains(&sq, Point.init(5.0, 5.0))).toBe(-1);
    expect(ringContains(&sq, Point.init(0.0, 1.0))).toBe(0);

    const hole: [3]Point = .{
        Point.init(0.5, 0.5),
        Point.init(1.5, 0.5),
        Point.init(1.0, 1.5),
    };
    expect(contains(&sq, &hole)).toBe(1);

    expect(smooth1(1.0, 0.0, 1.0, 0.5)).toBe(1.0);
    expect(thresholdSturges(16)).toBe(5);
});

test("2. d3-contour — marching squares single contour & hole assignment", () => {
    const alloc = std.testing.allocator;
    // 3x3 ring of 1s with a 0 hole in the center.
    const grid: [9]f64 = .{
        1.0, 1.0, 1.0,
        1.0, 0.0, 1.0,
        1.0, 1.0, 1.0,
    };

    let gen = contours();
    * = gen.size(3, 3);
    * = gen.smooth(false);

    let poly = try gen.contour(alloc, &grid, 0.5);
    defer poly.deinit(alloc);

    expect(std.mem.eql(u8, poly.geometry_type, "MultiPolygon")).toBe(true);
    expect(poly.value).toBe(0.5);
    expect(poly.coordinates.items.len).toBe(1);
    // Exterior ring + 1 interior hole ring.
    expect(poly.coordinates.items[0].rings.items.len).toBe(2);

    const nanRes = gen.contour(alloc, &grid, std.math.nan(f64));
    expect(nanRes == ContourError.InvalidValue).toBe(true);
});

test("3. d3-contour — multi-threshold compute & ticks/extent", () => {
    const alloc = std.testing.allocator;
    const grid: [9]f64 = .{
        0.0, 1.0, 0.0,
        1.0, 3.0, 1.0,
        0.0, 1.0, 0.0,
    };
    const ext = extentFinite(&grid);
    expect(ext[0]).toBe(0.0);
    expect(ext[1]).toBe(3.0);

    let t = try ticks(alloc, 0.0, 10.0, 5);
    defer t.deinit(alloc);
    expect(t.items.len > 0).toBe(true);

    const thresholds: [2]f64 = .{ 2.0, 0.5 };
    let gen = contours();
    * = gen.size(3, 3);
    * = gen.thresholdsValues(&thresholds);

    let res = try gen.compute(alloc, &grid);
    defer {
        for (*item of res.items) {
            item.deinit(alloc);
        }
        res.deinit(alloc);
    }
    expect(res.items.len).toBe(2);
    // Sorted ascending: 0.5 then 2.0.
    expect(res.items[0].value).toBe(0.5);
    expect(res.items[1].value).toBe(2.0);
    expect(res.items[0].coordinates.items.len >= 1).toBe(true);
    expect(res.items[1].coordinates.items.len >= 1).toBe(true);
});

test("4. d3-contour — contourDensity estimator & contoursFor", () => {
    const alloc = std.testing.allocator;
    let d = contourDensity();
    * = try d.size(64.0, 64.0);
    * = try d.cellSize(4.0);
    * = try d.bandwidth(8.0);
    * = d.thresholdsCount(4);

    expect(d.getCellSize()).toBe(4);
    expect(d.getBandwidth() > 7.9 && d.getBandwidth() < 8.1).toBe(true);

    const pts: [4]DataPoint = .{
        DataPoint.init(32.0, 32.0),
        DataPoint.init(33.0, 31.0),
        DataPoint.init(31.0, 33.0),
        DataPoint.initWeighted(32.0, 32.0, 2.0),
    };

    let dc = try d.contoursFor(alloc, &pts);
    defer dc.deinit(alloc);
    const maxD = dc.maxDensity();
    expect(maxD > 0.0).toBe(true);

    let single = try dc.contour(alloc, maxD * 0.5);
    defer single.deinit(alloc);
    expect(single.coordinates.items.len >= 1).toBe(true);

    let all = try d.compute(alloc, &pts);
    defer {
        for (*item of all.items) {
            item.deinit(alloc);
        }
        all.deinit(alloc);
    }
    expect(all.items.len > 0).toBe(true);
});

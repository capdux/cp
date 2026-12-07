// Tests for line-clipping (crates.io/line-clipping@0.3.8)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Point,
    LineSegment,
    Polygon,
    Window,
    clipLine,
    clipPolygon,
    clipPolygonSlice,
} from "line-clipping";

test("line-clipping: Cohen-Sutherland completely inside, outside, and diagonal clip", () => {
    const win = Window.init(0.0, 10.0, 0.0, 10.0);

    // Completely inside
    const inside = LineSegment.init(Point.init(2.0, 2.0), Point.init(8.0, 8.0));
    const res_in = clipLine(inside, win);
    expect(res_in != null).toBe(true);
    expect(res_in.?.eql(inside)).toBe(true);

    // Completely outside (left of window)
    const outside = LineSegment.init(Point.init(-5.0, 2.0), Point.init(-1.0, 8.0));
    expect(clipLine(outside, win) == null).toBe(true);

    // Diagonal crossing both corners
    const diag = LineSegment.init(Point.init(-10.0, -10.0), Point.init(20.0, 20.0));
    const res_diag = clipLine(diag, win);
    expect(res_diag != null).toBe(true);
    expect(res_diag.?.p1.approxEql(Point.init(0.0, 0.0), 1e-9)).toBe(true);
    expect(res_diag.?.p2.approxEql(Point.init(10.0, 10.0), 1e-9)).toBe(true);

    // Horizontal line clipped on left and right
    const horiz = LineSegment.init(Point.init(-5.0, 5.0), Point.init(15.0, 5.0));
    const res_h = clipLine(horiz, win);
    expect(res_h != null).toBe(true);
    expect(res_h.?.p1.approxEql(Point.init(0.0, 5.0), 1e-9)).toBe(true);
    expect(res_h.?.p2.approxEql(Point.init(10.0, 5.0), 1e-9)).toBe(true);

    // Vertical line clipped on bottom and top
    const vert = LineSegment.init(Point.init(5.0, -5.0), Point.init(5.0, 15.0));
    const res_v = clipLine(vert, win);
    expect(res_v != null).toBe(true);
    expect(res_v.?.p1.approxEql(Point.init(5.0, 0.0), 1e-9)).toBe(true);
    expect(res_v.?.p2.approxEql(Point.init(5.0, 10.0), 1e-9)).toBe(true);
});

test("line-clipping: Sutherland-Hodgman partial overlap square", () => {
    const alloc = std.testing.allocator;
    const verts: [4]Point = .{
        Point.init(-1.0, -1.0),
        Point.init(-1.0, 1.0),
        Point.init(1.0, 1.0),
        Point.init(1.0, -1.0),
    };
    let poly = try Polygon.init(alloc, &verts);
    defer poly.deinit();

    let clipped = try clipPolygon(alloc, &poly, Window.init(0.0, 3.0, 0.0, 3.0));
    defer clipped.deinit();

    expect(clipped.len()).toBe(4);
    expect(clipped.slice()[0].approxEql(Point.init(0.0, 0.0), 1e-9)).toBe(true);
    expect(clipped.slice()[1].approxEql(Point.init(0.0, 1.0), 1e-9)).toBe(true);
    expect(clipped.slice()[2].approxEql(Point.init(1.0, 1.0), 1e-9)).toBe(true);
    expect(clipped.slice()[3].approxEql(Point.init(1.0, 0.0), 1e-9)).toBe(true);
});

test("line-clipping: Sutherland-Hodgman completely outside, inside, and empty", () => {
    const alloc = std.testing.allocator;
    const win = Window.init(0.0, 10.0, 0.0, 10.0);

    // Empty polygon
    let empty_res = try clipPolygonSlice(alloc, &.{}, win);
    defer empty_res.deinit();
    expect(empty_res.isEmpty()).toBe(true);

    // Completely outside
    const out_verts: [3]Point = .{
        Point.init(20.0, 20.0),
        Point.init(25.0, 20.0),
        Point.init(22.0, 25.0),
    };
    let out_res = try clipPolygonSlice(alloc, &out_verts, win);
    defer out_res.deinit();
    expect(out_res.isEmpty()).toBe(true);

    // Completely inside preserves vertex order and starting vertex
    const in_verts: [3]Point = .{
        Point.init(2.0, 2.0),
        Point.init(8.0, 2.0),
        Point.init(5.0, 8.0),
    };
    let in_res = try clipPolygonSlice(alloc, &in_verts, win);
    defer in_res.deinit();
    expect(in_res.len()).toBe(3);
    expect(in_res.slice()[0].eql(in_verts[0])).toBe(true);
    expect(in_res.slice()[1].eql(in_verts[1])).toBe(true);
    expect(in_res.slice()[2].eql(in_verts[2])).toBe(true);
});

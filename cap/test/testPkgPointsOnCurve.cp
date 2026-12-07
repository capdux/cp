// cap/test/testPkgPointsOnCurve.cp — Tests for points-on-curve package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_TOLERANCE,
    CurveError,
    Point,
    distance,
    distanceSq,
    distanceToSegmentSq,
    lerp,
    flatness,
    simplify,
    simplifyPoints,
    pointsOnBezierCurves,
    curveToBezier,
} from "points-on-curve";

test("points-on-curve: geometry helpers distance, lerp, flatness", () => {
    const a = Point.init(0.0, 0.0);
    const b = Point.init(3.0, 4.0);
    expect(@abs(distanceSq(a, b) - 25.0) < 1e-9).toBe(true);
    expect(@abs(distance(a, b) - 5.0) < 1e-9).toBe(true);

    const mid = lerp(a, b, 0.5);
    expect(mid.approxEql(Point.init(1.5, 2.0), 1e-9)).toBe(true);

    const seg_dist = distanceToSegmentSq(Point.init(1.5, 3.0), Point.init(0.0, 0.0), Point.init(3.0, 0.0));
    expect(@abs(seg_dist - 9.0) < 1e-9).toBe(true);

    const straight: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(10.0, 0.0),
        Point.init(20.0, 0.0),
        Point.init(30.0, 0.0),
    ];
    expect(flatness(straight[0..4], 0) < 1e-9).toBe(true);
    expect(@abs(DEFAULT_TOLERANCE - 0.15) < 1e-9).toBe(true);
});

test("points-on-curve: pointsOnBezierCurves sampling and simplification", () => {
    const alloc = std.heap.page_allocator;
    const curve: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(0.0, 100.0),
        Point.init(100.0, 100.0),
        Point.init(100.0, 0.0),
    ];

    const pts = try pointsOnBezierCurves(alloc, curve[0..4], null, null);
    defer alloc.free(pts);
    expect(pts.len > 4).toBe(true);
    expect(pts[0].approxEql(Point.init(0.0, 0.0), 1e-6)).toBe(true);
    expect(pts[pts.len - 1].approxEql(Point.init(100.0, 0.0), 1e-6)).toBe(true);

    const simplified = try pointsOnBezierCurves(alloc, curve[0..4], 0.15, 5.0);
    defer alloc.free(simplified);
    expect(simplified.len >= 2).toBe(true);
    expect(simplified.len <= pts.len).toBe(true);
    expect(simplified[0].approxEql(Point.init(0.0, 0.0), 1e-6)).toBe(true);
    expect(simplified[simplified.len - 1].approxEql(Point.init(100.0, 0.0), 1e-6)).toBe(true);

    const direct = try simplify(alloc, pts, 5.0);
    defer alloc.free(direct);
    expect(direct.len == simplified.len).toBe(true);

    const sub = try simplifyPoints(alloc, pts, 0, pts.len, 10.0);
    defer alloc.free(sub);
    expect(sub.len <= direct.len).toBe(true);
});

test("points-on-curve: curveToBezier with 3, 4, and <3 points", () => {
    const alloc = std.heap.page_allocator;

    const too_few: [2]Point = [Point.init(0.0, 0.0), Point.init(10.0, 10.0)];
    let got_err = false;
    if (res := curveToBezier(alloc, too_few[0..2], null)) {
        alloc.free(res);
    } else (err) {
        if (err == CurveError.TooFewPoints) {
            got_err = true;
        }
    }
    expect(got_err).toBe(true);

    const three: [3]Point = [
        Point.init(0.0, 0.0),
        Point.init(50.0, 100.0),
        Point.init(100.0, 0.0),
    ];
    const b3 = try curveToBezier(alloc, three[0..3], null);
    defer alloc.free(b3);
    expect(b3.len == 4).toBe(true);
    expect(b3[0].eql(three[0])).toBe(true);
    expect(b3[3].eql(three[2])).toBe(true);

    const four: [4]Point = [
        Point.init(0.0, 0.0),
        Point.init(30.0, 50.0),
        Point.init(70.0, 50.0),
        Point.init(100.0, 0.0),
    ];
    const b4 = try curveToBezier(alloc, four[0..4], 0.0);
    defer alloc.free(b4);
    expect(b4.len == 10).toBe(true);
    expect(b4[0].eql(four[0])).toBe(true);
    expect(b4[b4.len - 1].eql(four[3])).toBe(true);
});

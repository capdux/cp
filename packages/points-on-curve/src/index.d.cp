// Type definitions for CP

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
    fn clone(): Point;
    fn eql(other: Point): bool;
    fn approxEql(other: Point, eps: f64): bool;
}

export fn distance(p1: Point, p2: Point): f64;
export fn distanceSq(p1: Point, p2: Point): f64;
export fn distanceToSegmentSq(p: Point, v: Point, w: Point): f64;
export fn lerp(a: Point, b: Point, t: f64): Point;
export fn flatness(points: &[]Point, offset: usize): f64;
export fn getPointsOnBezierCurveWithSplitting(alloc: std.mem.Allocator, points: &[]Point, offset: usize, tolerance: f64, out_points: &mut std.ArrayList(Point)): !void;
export fn simplifyPointsInto(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64, out_points: &mut std.ArrayList(Point)): !void;
export fn simplifyPoints(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64): ![]Point;
export fn simplify(alloc: std.mem.Allocator, points: &[]Point, dist: f64): ![]Point;
export fn pointsOnBezierCurves(alloc: std.mem.Allocator, points: &[]Point, tolerance: f64?, dist: f64?): ![]Point;
export fn curveToBezier(alloc: std.mem.Allocator, points_in: &[]Point, curve_tightness: f64?): ![]Point;

# points-on-curve@1.0.1 (Agent Quickref)

> Estimate points on a bezier curve or a set of connected bezier curves | License: MIT
> Import: `import { ... } from "points-on-curve";` | Full types: `src/index.d.cp`

## Functions
- `export fn distance(p1: Point, p2: Point): f64;`
- `export fn distanceSq(p1: Point, p2: Point): f64;`
- `export fn distanceToSegmentSq(p: Point, v: Point, w: Point): f64;`
- `export fn lerp(a: Point, b: Point, t: f64): Point;`
- `export fn flatness(points: &[]Point, offset: usize): f64;`
- `export fn getPointsOnBezierCurveWithSplitting(alloc: std.mem.Allocator, points: &[]Point, offset: usize, tolerance: f64, out_points: &mut std.ArrayList(Point)): !void;`
- `export fn simplifyPointsInto(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64, out_points: &mut std.ArrayList(Point)): !void;`
- `export fn simplifyPoints(alloc: std.mem.Allocator, points: &[]Point, start: usize, end: usize, epsilon: f64): ![]Point;`
- `export fn simplify(alloc: std.mem.Allocator, points: &[]Point, dist: f64): ![]Point;`
- `export fn pointsOnBezierCurves(alloc: std.mem.Allocator, points: &[]Point, tolerance: f64?, dist: f64?): ![]Point;`
- `export fn curveToBezier(alloc: std.mem.Allocator, points_in: &[]Point, curve_tightness: f64?): ![]Point;`

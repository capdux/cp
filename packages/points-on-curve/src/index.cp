// Source: npm/points-on-curve@1.0.1 (https://github.com/pshihn/bezier-points, MIT) | Upstream LOC: 179 -> CP LOC: 316 (176.5%)
//
// Estimate points on a cubic bezier curve or a set of connected cubic bezier curves,
// simplify polylines via Ramer-Douglas-Peucker, and convert Catmull-Rom curves to bezier control points.
// Ported 1:1 from `points-on-curve@1.0.1` (`src/index.ts` + `src/curve-to-bezier.ts`).

const std = @import("std");

/// Default flatness tolerance used by `pointsOnBezierCurves`.
export const DEFAULT_TOLERANCE: f64 = 0.15;

/// Error set for curve conversion operations.
export const CurveError = error{
    TooFewPoints,
};

/// A 2D point `[x, y]` matching upstream `export type Point = readonly [number, number]`.
export struct Point {
    pub x: f64,
    pub y: f64,

    /// Construct a new 2D point.
    pub static fn init(x: f64, y: f64): Point {
        return Point{ .x = x, .y = y };
    }

    /// Return a shallow copy of this point.
    pub fn clone(): Point {
        return Point{ .x = _.x, .y = _.y };
    }

    /// Check exact equality with another point.
    pub fn eql(other: Point): bool {
        return _.x == other.x && _.y == other.y;
    }

    /// Check approximate equality within `eps`.
    pub fn approxEql(other: Point, eps: f64): bool {
        return @abs(_.x - other.x) <= eps && @abs(_.y - other.y) <= eps;
    }
}

/// Distance between 2 points.
export fn distance(p1: Point, p2: Point): f64 {
    return @sqrt(distanceSq(p1, p2));
}

/// Squared distance between 2 points.
export fn distanceSq(p1: Point, p2: Point): f64 {
    const dx = p1.x - p2.x;
    const dy = p1.y - p2.y;
    return dx * dx + dy * dy;
}

/// Squared distance from a point `p` to the line segment `vw`.
export fn distanceToSegmentSq(p: Point, v: Point, w: Point): f64 {
    const l2 = distanceSq(v, w);
    if (l2 == 0.0) {
        return distanceSq(p, v);
    }
    let t = ((p.x - v.x) * (w.x - v.x) + (p.y - v.y) * (w.y - v.y)) / l2;
    if (t < 0.0) {
        t = 0.0;
    } else if (t > 1.0) {
        t = 1.0;
    }
    return distanceSq(p, lerp(v, w, t));
}

/// Linear interpolation between two points `a` and `b` at parameter `t`.
export fn lerp(a: Point, b: Point, t: f64): Point {
    return Point{
        .x = a.x + (b.x - a.x) * t,
        .y = a.y + (b.y - a.y) * t,
    };
}

/// Flatness metric for a cubic bezier segment starting at `points[offset]`.
/// Adapted from https://seant23.wordpress.com/2010/11/12/offset-bezier-curves/
export fn flatness(points: []const Point, offset: usize): f64 {
    const p1 = points[offset + 0];
    const p2 = points[offset + 1];
    const p3 = points[offset + 2];
    const p4 = points[offset + 3];

    let ux = 3.0 * p2.x - 2.0 * p1.x - p4.x;
    ux = ux * ux;
    let uy = 3.0 * p2.y - 2.0 * p1.y - p4.y;
    uy = uy * uy;
    let vx = 3.0 * p3.x - 2.0 * p4.x - p1.x;
    vx = vx * vx;
    let vy = 3.0 * p3.y - 2.0 * p4.y - p1.y;
    vy = vy * vy;

    if (ux < vx) {
        ux = vx;
    }
    if (uy < vy) {
        uy = vy;
    }

    return ux + uy;
}

/// Recursively subdivide a cubic bezier segment until its flatness is below `tolerance`,
/// appending sampled points into `out_points`.
fn getPointsOnBezierCurveWithSplitting(
    alloc: std.mem.Allocator,
    points: []const Point,
    offset: usize,
    tolerance: f64,
    out_points: *std.ArrayList(Point),
): !void {
    if (flatness(points, offset) < tolerance) {
        const p0 = points[offset + 0];
        if (out_points.items.len > 0) {
            const d = distance(out_points.items[out_points.items.len - 1], p0);
            if (d > 1.0) {
                try out_points.append(alloc, p0);
            }
        } else {
            try out_points.append(alloc, p0);
        }
        try out_points.append(alloc, points[offset + 3]);
    } else {
        // Subdivide at t = 0.5 using de Casteljau's algorithm
        const t: f64 = 0.5;
        const p1 = points[offset + 0];
        const p2 = points[offset + 1];
        const p3 = points[offset + 2];
        const p4 = points[offset + 3];

        const q1 = lerp(p1, p2, t);
        const q2 = lerp(p2, p3, t);
        const q3 = lerp(p3, p4, t);

        const r1 = lerp(q1, q2, t);
        const r2 = lerp(q2, q3, t);

        const red = lerp(r1, r2, t);

        const left: [4]Point = [p1, q1, r1, red];
        const right: [4]Point = [red, r2, q3, p4];

        try getPointsOnBezierCurveWithSplitting(alloc, left[0..4], 0, tolerance, out_points);
        try getPointsOnBezierCurveWithSplitting(alloc, right[0..4], 0, tolerance, out_points);
    }
}

/// Ramer-Douglas-Peucker simplification into an existing `ArrayList`.
fn simplifyPointsInto(
    alloc: std.mem.Allocator,
    points: []const Point,
    start: usize,
    end: usize,
    epsilon: f64,
    out_points: *std.ArrayList(Point),
): !void {
    if (end <= start) {
        return;
    }

    // Find the most distant point from the segment connecting endpoints
    const s = points[start];
    const e = points[end - 1];
    let max_dist_sq: f64 = 0.0;
    let max_ndx: usize = 1;
    let i: usize = start + 1;
    while (i + 1 < end) {
        const dist_sq = distanceToSegmentSq(points[i], s, e);
        if (dist_sq > max_dist_sq) {
            max_dist_sq = dist_sq;
            max_ndx = i;
        }
        i += 1;
    }

    // If that point is too far, split recursively
    if (@sqrt(max_dist_sq) > epsilon) {
        try simplifyPointsInto(alloc, points, start, max_ndx + 1, epsilon, out_points);
        try simplifyPointsInto(alloc, points, max_ndx, end, epsilon, out_points);
    } else {
        if (out_points.items.len == 0) {
            try out_points.append(alloc, s);
        }
        try out_points.append(alloc, e);
    }
}

/// Ramer-Douglas-Peucker polyline simplification on `points[start..end]`.
/// https://en.wikipedia.org/wiki/Ramer%E2%80%93Douglas%E2%80%93Peucker_algorithm
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn simplifyPoints(
    alloc: std.mem.Allocator,
    points: []const Point,
    start: usize,
    end: usize,
    epsilon: f64,
): ![]Point {
    let out_points: std.ArrayList(Point) = .empty;
    errdefer out_points.deinit(alloc);
    try simplifyPointsInto(alloc, points, start, end, epsilon, &out_points);
    return try out_points.toOwnedSlice(alloc);
}

/// Simplify an entire polyline using Ramer-Douglas-Peucker with threshold `dist`.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn simplify(alloc: std.mem.Allocator, points: []const Point, dist: f64): ![]Point {
    return try simplifyPoints(alloc, points, 0, points.len, dist);
}

/// Estimate points along a connected sequence of cubic bezier curves.
/// `points` contains `3 * numSegments + 1` control points.
/// `tolerance` defaults to `0.15` when passed as `null`.
/// If `dist` is provided and `> 0`, the resulting polyline is simplified with `simplifyPoints`.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn pointsOnBezierCurves(
    alloc: std.mem.Allocator,
    points: []const Point,
    tolerance: f64?,
    dist: f64?,
): ![]Point {
    const tol = tolerance ?? DEFAULT_TOLERANCE;
    let new_points: std.ArrayList(Point) = .empty;
    errdefer new_points.deinit(alloc);

    if (points.len >= 4) {
        const num_segments = (points.len - 1) / 3;
        let i: usize = 0;
        while (i < num_segments) {
            const offset = i * 3;
            try getPointsOnBezierCurveWithSplitting(alloc, points, offset, tol, &new_points);
            i += 1;
        }
    }

    if (d := dist) {
        if (d > 0.0) {
            const simplified = try simplifyPoints(alloc, new_points.items, 0, new_points.items.len, d);
            new_points.deinit(alloc);
            return simplified;
        }
    }

    return try new_points.toOwnedSlice(alloc);
}

/// Convert a curve defined by a sequence of at least 3 points into cubic bezier control points.
/// `curve_tightness` defaults to `0.0` when passed as `null`.
/// Returns `CurveError.TooFewPoints` if `points_in.len < 3`.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn curveToBezier(
    alloc: std.mem.Allocator,
    points_in: []const Point,
    curve_tightness: f64?,
): ![]Point {
    const len = points_in.len;
    if (len < 3) {
        return CurveError.TooFewPoints;
    }

    let out: std.ArrayList(Point) = .empty;
    errdefer out.deinit(alloc);

    if (len == 3) {
        try out.append(alloc, points_in[0].clone());
        try out.append(alloc, points_in[1].clone());
        try out.append(alloc, points_in[2].clone());
        try out.append(alloc, points_in[2].clone());
    } else {
        let points: std.ArrayList(Point) = .empty;
        defer points.deinit(alloc);

        try points.append(alloc, points_in[0]);
        try points.append(alloc, points_in[0]);
        let idx: usize = 1;
        while (idx < points_in.len) {
            try points.append(alloc, points_in[idx]);
            if (idx == points_in.len - 1) {
                try points.append(alloc, points_in[idx]);
            }
            idx += 1;
        }

        const tightness = curve_tightness ?? 0.0;
        const s = 1.0 - tightness;
        try out.append(alloc, points.items[0].clone());

        let i: usize = 1;
        while (i + 2 < points.items.len) {
            const cached = points.items[i];
            const prev = points.items[i - 1];
            const next = points.items[i + 1];
            const next2 = points.items[i + 2];

            const b1 = Point{
                .x = cached.x + (s * next.x - s * prev.x) / 6.0,
                .y = cached.y + (s * next.y - s * prev.y) / 6.0,
            };
            const b2 = Point{
                .x = next.x + (s * cached.x - s * next2.x) / 6.0,
                .y = next.y + (s * cached.y - s * next2.y) / 6.0,
            };
            const b3 = Point{
                .x = next.x,
                .y = next.y,
            };
            try out.append(alloc, b1);
            try out.append(alloc, b2);
            try out.append(alloc, b3);
            i += 1;
        }
    }

    return try out.toOwnedSlice(alloc);
}

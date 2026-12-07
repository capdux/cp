// Implements the Sutherland-Hodgman polygon clipping algorithm.
//
// Returns the portion of a polygon inside a rectangular clipping window.
//
// Reference: Sutherland and Hodgman, "Reentrant Polygon Clipping"
// (https://doi.org/10.1145/360767.360802).
//
// The Sutherland-Hodgman algorithm clips a polygon against a convex clipping window. For each edge
// of the clipping window, the current polygon is clipped against that edge, producing a new output
// polygon.
//
// For every edge of the clipping window:
// 1. Start with an empty output polygon.
// 2. For each edge of the subject polygon (formed by the previous and current vertices):
//    a. If both vertices lie inside, push the current vertex.
//    b. If the previous vertex is inside and the current one is outside, push the intersection.
//    c. If the previous vertex is outside and the current one is inside, push the intersection,
//       then the current vertex.
//    d. If both vertices are outside, push nothing.
// 3. Use the output polygon as the input polygon for the next clipping edge.
//
// Input vertices must occur consecutively around the polygon boundary (clockwise or
// counter-clockwise) without repeating the first vertex at the end. When no clipping is needed,
// the output preserves the input traversal direction and starting vertex.
//
// Concave and self-intersecting inputs can produce disconnected visible regions joined by
// overlapping bridge edges along the clipping-window boundary.

const std = @import("std");
import { Point, Polygon, Window } from "./index.cp";

/// Clipping boundary edge identifier for Sutherland-Hodgman half-plane passes.
const ClipEdge = enum {
    left,
    right,
    bottom,
    top,
};

/// Clips a `Polygon` against a rectangular `Window` using the Sutherland-Hodgman algorithm.
///
/// The caller owns the returned `Polygon` and must call `.deinit()` on it.
pub fn clipPolygon(allocator: std.mem.Allocator, polygon: *const Polygon, window: Window): !Polygon {
    return clipPolygonSlice(allocator, polygon.slice(), window);
}

/// Clips a slice of polygon boundary vertices against a rectangular `Window`.
///
/// The caller owns the returned `Polygon` and must call `.deinit()` on it.
pub fn clipPolygonSlice(allocator: std.mem.Allocator, vertices: []const Point, window: Window): !Polygon {
    let after_left = try clipLeft(allocator, vertices, window.x_min);
    defer after_left.deinit(allocator);

    let after_right = try clipRight(allocator, after_left.items, window.x_max);
    defer after_right.deinit(allocator);

    let after_bottom = try clipBottom(allocator, after_right.items, window.y_min);
    defer after_bottom.deinit(allocator);

    const after_top = try clipTop(allocator, after_bottom.items, window.y_max);
    return Polygon.fromList(allocator, after_top);
}

/// Clips `vertices` against the left boundary `x >= x_min`.
fn clipLeft(allocator: std.mem.Allocator, vertices: []const Point, x_min: f64): !std.ArrayList(Point) {
    return clipAgainstEdge(allocator, vertices, .left, x_min);
}

/// Clips `vertices` against the right boundary `x <= x_max`.
fn clipRight(allocator: std.mem.Allocator, vertices: []const Point, x_max: f64): !std.ArrayList(Point) {
    return clipAgainstEdge(allocator, vertices, .right, x_max);
}

/// Clips `vertices` against the bottom boundary `y >= y_min`.
fn clipBottom(allocator: std.mem.Allocator, vertices: []const Point, y_min: f64): !std.ArrayList(Point) {
    return clipAgainstEdge(allocator, vertices, .bottom, y_min);
}

/// Clips `vertices` against the top boundary `y <= y_max`.
fn clipTop(allocator: std.mem.Allocator, vertices: []const Point, y_max: f64): !std.ArrayList(Point) {
    return clipAgainstEdge(allocator, vertices, .top, y_max);
}

/// Tests whether `p` lies on the inside half-plane of `edge` at `bound`.
fn isInsideEdge(p: Point, edge: ClipEdge, bound: f64): bool {
    return switch (edge) {
        .left => p.x >= bound,
        .right => p.x <= bound,
        .bottom => p.y >= bound,
        .top => p.y <= bound,
    };
}

/// Computes the intersection point of segment `(p1, p2)` with the axis-aligned `edge` at `bound`.
fn intersectEdge(p1: Point, p2: Point, edge: ClipEdge, bound: f64): Point {
    return switch (edge) {
        .left, .right => {
            const t = (bound - p1.x) / (p2.x - p1.x);
            break :blk Point.init(bound, p1.y + t * (p2.y - p1.y));
        },
        .bottom, .top => {
            const t = (bound - p1.y) / (p2.y - p1.y);
            break :blk Point.init(p1.x + t * (p2.x - p1.x), bound);
        },
    };
}

/// Executes a single Sutherland-Hodgman half-plane clipping pass over `vertices`.
///
/// Begins with the closing edge from the last vertex to the first, then emits each current vertex
/// in input order so that unclipped polygons preserve their original starting vertex rather than
/// rotating cyclically.
fn clipAgainstEdge(
    allocator: std.mem.Allocator,
    vertices: []const Point,
    edge: ClipEdge,
    bound: f64,
): !std.ArrayList(Point) {
    if (vertices.len == 0) {
        return .empty;
    }

    let result: std.ArrayList(Point) = .empty;
    errdefer result.deinit(allocator);
    try result.ensureTotalCapacity(allocator, vertices.len);

    let previous = vertices[vertices.len - 1];
    for (current of vertices) {
        const previous_inside = isInsideEdge(previous, edge, bound);
        const current_inside = isInsideEdge(current, edge, bound);

        if (previous_inside && current_inside) {
            try result.append(allocator, current);
        } else if (previous_inside && !current_inside) {
            try result.append(allocator, intersectEdge(previous, current, edge, bound));
        } else if (!previous_inside && current_inside) {
            try result.append(allocator, intersectEdge(previous, current, edge, bound));
            try result.append(allocator, current);
        }
        // Both outside: emit nothing.

        previous = current;
    }

    return result;
}

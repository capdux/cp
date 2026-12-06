// Tests for delaunator (npm delaunator@5.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Delaunator,
    Point2D,
    EPSILON,
    pseudoAngle,
    dist,
    inCircle,
    circumradius,
    circumcenter,
} from "../../packages/delaunator/src/index.cp";

test("1. delaunator — unit square triangulation, triangles, halfedges, and convex hull", () => {
    const alloc = std.testing.allocator;
    const pts: [4][2]f64 = [
        [0.0, 0.0],
        [10.0, 0.0],
        [10.0, 10.0],
        [0.0, 10.0],
    ];
    let d = try Delaunator.from(alloc, &pts);
    defer d.deinit();

    // A square of 4 points produces exactly 2 triangles (6 vertex indices) and 4 hull points
    expect(d.triangles.len).toBe(6);
    expect(d.halfedges.len).toBe(6);
    expect(d.hull.len).toBe(4);

    // Verify half-edge reciprocity: for every interior half-edge e, halfedges[halfedges[e]] == e
    let interior_count: usize = 0;
    let hull_edge_count: usize = 0;
    let e: usize = 0;
    while (e < d.halfedges.len) : (e += 1) {
        const twin = d.halfedges[e];
        if (twin == -1) {
            hull_edge_count += 1;
        } else {
            interior_count += 1;
            const twin_u: usize = @intCast(twin);
            expect(d.halfedges[twin_u]).toBe(@as(i32, @intCast(e)));
        }
    }
    expect(interior_count).toBe(2);
    expect(hull_edge_count).toBe(4);
});

test("2. delaunator — fromPoints with interior point (Delaunay condition & Euler formula)", () => {
    const alloc = std.testing.allocator;
    const pts: [5]Point2D = [
        Point2D { x: 0.0, y: 0.0 },
        Point2D { x: 10.0, y: 0.0 },
        Point2D { x: 10.0, y: 10.0 },
        Point2D { x: 0.0, y: 10.0 },
        Point2D { x: 5.0, y: 5.0 },
    ];
    let d = try Delaunator.fromPoints(alloc, &pts);
    defer d.deinit();

    // 4 hull vertices + 1 interior vertex => 2*5 - 2 - 4 = 4 triangles (12 indices)
    expect(d.hull.len).toBe(4);
    expect(d.triangles.len).toBe(12);
    expect(d.halfedges.len).toBe(12);

    // Verify every triangle has no other point strictly inside its circumcircle
    let t: usize = 0;
    while (t < d.triangles.len) : (t += 3) {
        const v0: usize = @intCast(d.triangles[t]);
        const v1: usize = @intCast(d.triangles[t + 1]);
        const v2: usize = @intCast(d.triangles[t + 2]);
        const ax = d.coords[2 * v0];
        const ay = d.coords[2 * v0 + 1];
        const bx = d.coords[2 * v1];
        const by = d.coords[2 * v1 + 1];
        const cx = d.coords[2 * v2];
        const cy = d.coords[2 * v2 + 1];

        let p: usize = 0;
        while (p < pts.len) : (p += 1) {
            if (p == v0 || p == v1 || p == v2) {
                continue;
            }
            const px = d.coords[2 * p];
            const py = d.coords[2 * p + 1];
            expect(inCircle(ax, ay, bx, by, cx, cy, px, py)).toBe(false);
        }
    }
});

test("3. delaunator — collinear points, duplicate points, and empty input", () => {
    const alloc = std.testing.allocator;

    // Empty input
    let empty_coords: [0]f64 = [];
    let d_empty = try Delaunator.init(alloc, &empty_coords);
    defer d_empty.deinit();
    expect(d_empty.triangles.len).toBe(0);
    expect(d_empty.hull.len).toBe(0);

    // Collinear points produce 0 triangles and sorted hull
    let col_coords: [8]f64 = [0.0, 0.0, 1.0, 0.0, 3.0, 0.0, 2.0, 0.0];
    let d_col = try Delaunator.init(alloc, &col_coords);
    defer d_col.deinit();
    expect(d_col.triangles.len).toBe(0);
    expect(d_col.halfedges.len).toBe(0);
    expect(d_col.hull.len).toBe(4);
    expect(d_col.hull[0]).toBe(@as(u32, 0));
    expect(d_col.hull[1]).toBe(@as(u32, 1));
    expect(d_col.hull[2]).toBe(@as(u32, 3));
    expect(d_col.hull[3]).toBe(@as(u32, 2));

    // In-place update after moving a collinear point off the line
    col_coords[5] = 2.0; // move (3, 0) -> (3, 2)
    d_col.update();
    expect(d_col.triangles.len > 0).toBe(true);
});

test("4. delaunator — geometry helpers (dist, circumcenter, circumradius, pseudoAngle)", () => {
    expect(EPSILON > 0.0 && EPSILON < 1e-15).toBe(true);
    expect(dist(0.0, 0.0, 3.0, 4.0)).toBe(25.0);

    // Right triangle (0,0), (2,0), (0,2) has circumcenter (1,1) and squared radius 2
    const cc = circumcenter(0.0, 0.0, 2.0, 0.0, 0.0, 2.0);
    expect(cc.x).toBe(1.0);
    expect(cc.y).toBe(1.0);
    expect(circumradius(0.0, 0.0, 2.0, 0.0, 0.0, 2.0)).toBe(2.0);

    // pseudoAngle is strictly within [0, 1]
    const pa = pseudoAngle(1.0, 1.0);
    expect(pa >= 0.0 && pa <= 1.0).toBe(true);
});

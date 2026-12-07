// Tests for d3-delaunay (npm/d3-delaunay@6.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { Delaunay, Voronoi, Bounds, Path, Polygon } from "d3-delaunay";

test("d3-delaunay: Delaunay triangulation, find, neighbors, hull, and SVG render", () => {
    const alloc = std.testing.allocator;
    const pts: [5][2]f64 = [
        [0.0, 0.0],
        [100.0, 0.0],
        [100.0, 100.0],
        [0.0, 100.0],
        [50.0, 50.0],
    ];
    let d = try Delaunay.from(alloc, pts[0..]);
    defer d.deinit();

    // 4 triangles around center point (50, 50)
    expect(d.triangles.len == 12).toBe(true);
    expect(d.hull.len == 4).toBe(true);

    // Nearest point queries
    expect(d.find(48.0, 52.0, 0) == 4).toBe(true);
    expect(d.find(2.0, 3.0, 0) == 0).toBe(true);
    expect(d.find(99.0, 99.0, 0) == 2).toBe(true);

    // Center point has 4 neighbors
    const nbrs = try d.neighbors(alloc, 4);
    defer alloc.free(nbrs);
    expect(nbrs.len == 4).toBe(true);

    // Hull polygon is closed (5 vertices for 4 corners)
    const hull_poly = (try d.hullPolygon(alloc)).?;
    defer alloc.free(hull_poly);
    expect(hull_poly.len == 5).toBe(true);

    // SVG path render
    const svg = (try d.render(alloc)).?;
    defer alloc.free(svg);
    expect(svg.len > 10).toBe(true);
    expect(svg[0] == 'M').toBe(true);

    // Triangle polygon
    const tri = (try d.trianglePolygon(alloc, 0)).?;
    defer alloc.free(tri);
    expect(tri.len == 4).toBe(true);
});

test("d3-delaunay: Voronoi diagram, cellPolygon, contains, renderCell, and renderBounds", () => {
    const alloc = std.testing.allocator;
    const pts: [5][2]f64 = [
        [0.0, 0.0],
        [100.0, 0.0],
        [100.0, 100.0],
        [0.0, 100.0],
        [50.0, 50.0],
    ];
    let d = try Delaunay.from(alloc, pts[0..]);
    defer d.deinit();

    let v = try d.voronoi(alloc, Bounds { xmin: 0.0, ymin: 0.0, xmax: 100.0, ymax: 100.0 });
    defer v.deinit();

    expect(v.contains(4, 50.0, 50.0)).toBe(true);
    expect(v.contains(4, 5.0, 5.0)).toBe(false);
    expect(v.contains(0, 5.0, 5.0)).toBe(true);

    // Center cell is a diamond (4 corners + closing point = 5)
    const center_poly = (try v.cellPolygon(alloc, 4)).?;
    defer alloc.free(center_poly);
    expect(center_poly.len == 5).toBe(true);

    const bounds_svg = (try v.renderBounds(alloc)).?;
    defer alloc.free(bounds_svg);
    expect(std.mem.eql(u8, bounds_svg, "M0,0h100v100h-100Z")).toBe(true);

    const cell_svg = (try v.renderCell(alloc, 4)).?;
    defer alloc.free(cell_svg);
    expect(cell_svg.len > 0 && cell_svg[0] == 'M').toBe(true);

    const vor_svg = (try v.render(alloc)).?;
    defer alloc.free(vor_svg);
    expect(vor_svg.len > 0 && vor_svg[0] == 'M').toBe(true);
});

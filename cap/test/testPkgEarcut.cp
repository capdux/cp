// Tests for earcut (npm/earcut@3.2.4)
const std = @import("std");
import { test, expect } from "cap:test";
import { earcut, deviation, flatten, refine } from "earcut";

test("earcut: simple convex quad and degenerate cases", () => {
    const alloc = std.testing.allocator;

    const quad: [8]f64 = [10.0, 0.0, 0.0, 50.0, 60.0, 60.0, 70.0, 10.0];
    const tris = try earcut(alloc, &quad, null, 2);
    defer alloc.free(tris);
    expect(tris.len).toBe(6);
    expect(deviation(&quad, null, 2, tris) < 1e-12).toBe(true);

    // Empty / too few points
    const empty: [0]f64 = [];
    const t0 = try earcut(alloc, &empty, null, 2);
    defer alloc.free(t0);
    expect(t0.len).toBe(0);

    const line: [4]f64 = [0.0, 0.0, 1.0, 1.0];
    const t1 = try earcut(alloc, &line, null, 2);
    defer alloc.free(t1);
    expect(t1.len).toBe(0);
});

test("earcut: polygon with hole and flatten()", () => {
    const alloc = std.testing.allocator;

    // Outer 100x100 square with 50x50 inner square hole
    const data: [16]f64 = [
        0.0, 0.0, 100.0, 0.0, 100.0, 100.0, 0.0, 100.0,
        25.0, 25.0, 75.0, 25.0, 75.0, 75.0, 25.0, 75.0,
    ];
    const holes: [1]usize = [4];
    const tris = try earcut(alloc, &data, &holes, 2);
    defer alloc.free(tris);
    expect(tris.len).toBe(24); // 8 triangles for square with square hole
    expect(deviation(&data, &holes, 2, tris) < 1e-12).toBe(true);

    // Test flatten() on nested rings
    const p0: [2]f64 = [0.0, 0.0];
    const p1: [2]f64 = [10.0, 0.0];
    const p2: [2]f64 = [10.0, 10.0];
    const p3: [2]f64 = [0.0, 10.0];
    const h0: [2]f64 = [2.0, 2.0];
    const h1: [2]f64 = [8.0, 2.0];
    const h2: [2]f64 = [8.0, 8.0];
    const h3: [2]f64 = [2.0, 8.0];
    const outer_ring: [4][]const f64 = [&p0, &p1, &p2, &p3];
    const inner_ring: [4][]const f64 = [&h0, &h1, &h2, &h3];
    const rings: [2][]const []const f64 = [&outer_ring, &inner_ring];

    let flat = try flatten(alloc, &rings);
    defer flat.deinit(alloc);
    expect(flat.dimensions).toBe(2);
    expect(flat.vertices.len).toBe(16);
    expect(flat.holes.len).toBe(1);
    expect(flat.holes[0]).toBe(4);

    const flat_tris = try earcut(alloc, flat.vertices, flat.holes, flat.dimensions);
    defer alloc.free(flat_tris);
    expect(deviation(flat.vertices, flat.holes, flat.dimensions, flat_tris) < 1e-12).toBe(true);
});

test("earcut: large polygon (>80 verts triggers z-order radix sort) and refine()", () => {
    const alloc = std.testing.allocator;

    // 100-gon circle -> triggers z-order curve hashing + LSD radix sort
    const n: usize = 100;
    let circle = try alloc.alloc(f64, n * 2);
    defer alloc.free(circle);
    for (i of 0..n) {
        const angle: f64 = (@as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n))) * 2.0 * std.math.pi;
        circle[i * 2] = @cos(angle) * 100.0;
        circle[i * 2 + 1] = @sin(angle) * 100.0;
    }

    let tris = try earcut(alloc, circle, null, 2);
    defer alloc.free(tris);
    expect(tris.len).toBe((n - 2) * 3);
    expect(deviation(circle, null, 2, tris) < 1e-10).toBe(true);

    // Run Lawson Delaunay refinement in place and verify area stays exact
    try refine(alloc, tris, circle, 2);
    expect(tris.len).toBe((n - 2) * 3);
    expect(deviation(circle, null, 2, tris) < 1e-10).toBe(true);
});

test("earcut: 3D coordinates (dim=3) and multiple holes", () => {
    const alloc = std.testing.allocator;

    const data3d: [12]f64 = [
        0.0, 0.0, 1.0,
        10.0, 0.0, 2.0,
        10.0, 10.0, 3.0,
        0.0, 10.0, 4.0,
    ];
    const tris = try earcut(alloc, &data3d, null, 3);
    defer alloc.free(tris);
    expect(tris.len).toBe(6);
    expect(deviation(&data3d, null, 3, tris) < 1e-12).toBe(true);

    // Outer 100x100 with 2 disjoint holes
    const multi: [24]f64 = [
        0.0, 0.0, 100.0, 0.0, 100.0, 100.0, 0.0, 100.0,
        10.0, 10.0, 30.0, 10.0, 30.0, 30.0, 10.0, 30.0,
        60.0, 60.0, 80.0, 60.0, 80.0, 80.0, 60.0, 80.0,
    ];
    const holes: [2]usize = [4, 8];
    const mtris = try earcut(alloc, &multi, &holes, 2);
    defer alloc.free(mtris);
    expect(deviation(&multi, &holes, 2, mtris) < 1e-12).toBe(true);
});

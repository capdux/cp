// Type definitions for CP

import { Delaunator } from "../../delaunator/src/index.cp";
export class Bounds {
    xmin: f64,
    ymin: f64,
    xmax: f64,
    ymax: f64,
}

export class Path {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),
    x0: f64?,
    y0: f64?,
    x1: f64?,
    y1: f64?,
    fn init(alloc: std.mem.Allocator): Path;
    fn deinit(_: auto);
    fn moveTo(_: auto, x: f64, y: f64): !void;
    fn closePath(_: auto): !void;
    fn lineTo(_: auto, x: f64, y: f64): !void;
    fn arc(_: auto, x: f64, y: f64, r: f64): !void;
    fn rect(_: auto, x: f64, y: f64, w: f64, h: f64): !void;
    fn value(): (&[]u8)?;
    fn toOwnedValue(_: auto): !([]u8)?;
}

export class Polygon {
    alloc: std.mem.Allocator,
    points: std.ArrayList([2]f64),
    fn init(alloc: std.mem.Allocator): Polygon;
    fn deinit(_: auto);
    fn moveTo(_: auto, x: f64, y: f64): !void;
    fn closePath(_: auto): !void;
    fn lineTo(_: auto, x: f64, y: f64): !void;
    fn value(): (&[][2]f64)?;
    fn toOwnedValue(_: auto): !([][2]f64)?;
}

export fn isCollinear(d: Delaunator): bool;
export fn sortCollinearIndices(indices: []i32, points: &[]f64);
export class Delaunay {
    alloc: std.mem.Allocator,
    delaunator: Delaunator,
    points: []f64,
    owns_points: bool,
    inedges: []i32,
    hull_index: []i32,
    triangles: []i32,
    halfedges: []i32,
    hull: []u32,
    collinear: ([]i32)?,
    owns_degenerate: bool,
    fn from(alloc: std.mem.Allocator, pts: &[][2]f64): !Delaunay;
    fn init(alloc: std.mem.Allocator, coords: []f64): !Delaunay;
    fn initInternal(alloc: std.mem.Allocator, coords: []f64, owns_points: bool): !Delaunay;
    fn deinit(_: auto);
    fn update(_: auto): !void;
    fn rebuild(_: auto): !void;
    fn voronoi(_: auto, alloc: std.mem.Allocator, bounds: Bounds): !Voronoi;
    fn neighbors(alloc: std.mem.Allocator, idx: usize): ![]usize;
    fn step(idx: usize, x: f64, y: f64): i32;
    fn find(x: f64, y: f64, start_i: usize): i32;
    fn render(alloc: std.mem.Allocator): !([]u8)?;
    fn renderPoints(alloc: std.mem.Allocator, r: f64): !([]u8)?;
    fn renderHullToPath(p: &mut Path): !void;
    fn renderHull(alloc: std.mem.Allocator): !([]u8)?;
    fn hullPolygon(alloc: std.mem.Allocator): !([][2]f64)?;
    fn renderTriangle(alloc: std.mem.Allocator, tri_idx: usize): !([]u8)?;
    fn trianglePolygon(alloc: std.mem.Allocator, tri_idx: usize): !([][2]f64)?;
}

export class Voronoi {
    alloc: std.mem.Allocator,
    delaunay: &Delaunay,
    circumcenters_buf: []f64,
    circumcenters: []f64,
    vectors: []f64,
    xmin: f64,
    ymin: f64,
    xmax: f64,
    ymax: f64,
    fn init(alloc: std.mem.Allocator, delaunay: &Delaunay, bounds: Bounds): !Voronoi;
    fn deinit(_: auto);
    fn compute(_: auto);
    fn contains(idx: usize, x: f64, y: f64): bool;
    fn regioncode(x: f64, y: f64): u4;
    fn edgecode(x: f64, y: f64): u4;
    fn project(x0: f64, y0: f64, vx: f64, vy: f64): [2]f64?;
    fn clipSegment(x0_in: f64, y0_in: f64, x1_in: f64, y1_in: f64, c0_in: u4, c1_in: u4): [4]f64?;
    fn insertEdge(alloc: std.mem.Allocator, idx: usize, e0_in: u4, e1: u4, pts: &mut std.ArrayList(f64), j_in: usize): !usize;
    fn cellRaw(alloc: std.mem.Allocator, idx: usize): !([]f64)?;
    fn clipFinite(alloc: std.mem.Allocator, idx: usize, points: &[]f64): !([]f64)?;
    fn clipInfinite(alloc: std.mem.Allocator, idx: usize, points: &[]f64, vx0: f64, vy0: f64, vxn: f64, vyn: f64): !([]f64)?;
    fn simplify(alloc: std.mem.Allocator, pts_opt: ([]f64)?): !([]f64)?;
    fn clip(alloc: std.mem.Allocator, idx: usize): !([]f64)?;
    fn renderBounds(alloc: std.mem.Allocator): !([]u8)?;
    fn renderCell(alloc: std.mem.Allocator, idx: usize): !([]u8)?;
    fn cellPolygon(alloc: std.mem.Allocator, idx: usize): !([][2]f64)?;
    fn render(alloc: std.mem.Allocator): !([]u8)?;
    fn renderSegmentToPath(p: &mut Path, x0: f64, y0: f64, x1: f64, y1: f64): !void;
}


// Type definitions for CP

import { orient2d } from "../../robust-predicates/src/index.cp";
export class Point2D {
    x: f64,
    y: f64,
}

export fn fabs(x: f64): f64;
export class Delaunator {
    coords: []f64,
    hull: []u32,
    triangles: []u32,
    halfedges: []i32,
    _triangles: []u32,
    _halfedges: []i32,
    _hashSize: usize,
    _hullPrev: []u32,
    _hullNext: []u32,
    _hullTri: []u32,
    _hullHash: []i32,
    _ids: []u32,
    _dists: []f64,
    _hullBuf: []u32,
    trianglesLen: usize,
    _cx: f64,
    _cy: f64,
    _hullStart: usize,
    _ownsCoords: bool,
    _allocator: std.mem.Allocator,
    fn from(allocator: std.mem.Allocator, points: &[][2]f64): !Delaunator;
    fn fromPoints(allocator: std.mem.Allocator, points: &[]Point2D): !Delaunator;
    fn init(allocator: std.mem.Allocator, coords: []f64): !Delaunator;
    fn initInternal(allocator: std.mem.Allocator, coords: []f64, owns_coords: bool): !Delaunator;
    fn deinit();
    fn update(_: auto);
    fn _hashKey(x: f64, y: f64): usize;
    fn _legalize(_: auto, start_a: usize): usize;
    fn _link(_: auto, a: usize, b: i32);
    fn _addTriangle(_: auto, v0: u32, v1: u32, v2: u32, a: i32, b: i32, c: i32): usize;
}

export fn pseudoAngle(dx: f64, dy: f64): f64;
export fn dist(ax: f64, ay: f64, bx: f64, by: f64): f64;
export fn inCircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;
export fn circumradius(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;
export fn circumcenter(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): Point2D;
export fn quicksort(ids: []u32, dists: &[]f64, left: i64, right: i64);
export fn swap(arr: []u32, i: usize, j: usize);
export fn defaultGetX(p: [2]f64): f64;
export fn defaultGetY(p: [2]f64): f64;

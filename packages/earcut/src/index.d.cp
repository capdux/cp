// Type definitions for CP

export class Node {
    i: usize,
    x: f64,
    y: f64,
    prev: u32,
    next: u32,
    z: u32,
    prev_z: u32,
    next_z: u32,
    steiner: bool,
}

export class FlattenResult {
    vertices: []f64,
    holes: []usize,
    dimensions: usize,
    fn deinit(alloc: std.mem.Allocator);
}

export class EarcutCtx {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(Node),
    triangles: std.ArrayListUnmanaged(usize),
    filtered_out: bool,
    index_active: bool,
    block_bbox: std.ArrayListUnmanaged(f64),
    block_head: std.ArrayListUnmanaged(u32),
    block_stop: std.ArrayListUnmanaged(u32),
    num_blocks: usize,
    sort_arr: std.ArrayListUnmanaged(u32),
    sort_buf: std.ArrayListUnmanaged(u32),
    z_arr: std.ArrayListUnmanaged(u32),
    z_buf: std.ArrayListUnmanaged(u32),
    fn init(alloc: std.mem.Allocator): EarcutCtx;
    fn deinit(_: auto);
    fn createNode(_: auto, idx: usize, x: f64, y: f64): !u32;
    fn insertNode(_: auto, idx: usize, x: f64, y: f64, last: u32): !u32;
    fn removeNode(_: auto, p: u32);
    fn area(p: u32, q: u32, r: u32): f64;
    fn equals(p1: u32, p2: u32): bool;
    fn onSegment(p: u32, q: u32, r: u32): bool;
    fn intersects(p1: u32, q1: u32, p2: u32, q2: u32, include_boundary: bool): bool;
    fn intersectsPolygon(a: u32, b: u32): bool;
    fn locallyInside(a: u32, b: u32): bool;
    fn middleInside(a: u32, b: u32): bool;
    fn isValidDiagonal(a: u32, b: u32): bool;
    fn sectorContainsSector(m: u32, p: u32): bool;
    fn splitPolygon(_: auto, a: u32, b: u32): !u32;
    fn linkedList(_: auto, data: &[]f64, start: usize, end: usize, dim: usize, clockwise: bool): !u32;
    fn filterPoints(_: auto, start: u32, end_in: u32): u32;
    fn isEar(ear: u32): bool;
    fn isEarHashed(ear: u32, min_x: f64, min_y: f64, inv_size: f64): bool;
    fn cureLocalIntersections(_: auto, start_in: u32): !u32;
    fn splitEarcut(_: auto, start: u32, min_x: f64, min_y: f64, inv_size: f64): !void;
    fn earcutLinked(_: auto, ear_in: u32, min_x: f64, min_y: f64, inv_size: f64): !void;
    fn buildBlockIndex(_: auto, max_nodes: usize, num_holes: usize): !void;
    fn indexSegment(_: auto, head: u32, stop: u32): !void;
    fn growBlock(_: auto, head: u32, tail: u32);
    fn liveBlockStop(_: auto, b: usize): u32;
    fn liveBlockHead(_: auto, b: usize): u32;
    fn findHoleBridge(_: auto, hole: u32, outer_node: u32): u32;
    fn eliminateHole(_: auto, hole: u32, outer_node: u32): !u32;
    fn getLeftmost(start: u32): u32;
    fn compareXYSlope(a: u32, b: u32): bool;
    fn eliminateHoles(_: auto, data: &[]f64, hole_indices: &[]usize, outer_in: u32, dim: usize): !u32;
    fn indexCurve(_: auto, start: u32, min_x: f64, min_y: f64, inv_size: f64): !void;
    fn sortNodes(_: auto, n: usize): !void;
}

export fn calcSlope(dx: f64, dy: f64): f64;
export fn radixPass(n: usize, src: &[]u32, src_z: &[]u32, dst: []u32, dst_z: []u32, shift: u5);
export fn zOrder(x_in: f64, y_in: f64, min_x: f64, min_y: f64, inv_size: f64): u32;
export fn pointInTriangle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;
export fn signedArea(data: &[]f64, start: usize, end: usize, dim: usize): f64;
export fn earcut(alloc: std.mem.Allocator, data: &[]f64, hole_indices: (&[]usize)?, dim_in: usize): ![]usize;
export fn deviation(data: &[]f64, hole_indices: (&[]usize)?, dim_in: usize, triangles: &[]usize): f64;
export fn flatten(alloc: std.mem.Allocator, data: &[]&[]&[]f64): !FlattenResult;
export fn orient(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;
export fn inCircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, px: f64, py: f64): bool;
export fn nextHE(e: usize): usize;
export fn refine(alloc: std.mem.Allocator, triangles: []usize, coords: &[]f64, dim_in: usize): !void;

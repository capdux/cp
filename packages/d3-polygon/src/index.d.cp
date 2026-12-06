// Type definitions for CP

export class Point {
    x: f64,
    y: f64,
    fn init(px: f64, py: f64): Point;
    fn fromArray(coords: [2]f64): Point;
    fn toArray(): [2]f64;
}

export class IndexedPoint {
    x: f64,
    y: f64,
    index: usize,
}

export fn polygonArea(polygon: &[]Point): f64;
export fn polygonCentroid(polygon: &[]Point): Point;
export fn cross(a: Point, b: Point, c: Point): f64;
export fn lexicographicOrder(a: Point, b: Point): f64;
export fn indexedLessThan(_ctx: u8, a: IndexedPoint, b: IndexedPoint): bool;
export fn computeUpperHullIndexes(allocator: std.mem.Allocator, points: &[]Point): ![]usize;
export fn polygonHull(allocator: std.mem.Allocator, points: &[]Point): !([]Point)?;
export fn polygonContains(polygon: &[]Point, point: Point): bool;
export fn polygonLength(polygon: &[]Point): f64;

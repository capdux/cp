// Type definitions for CP

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
    fn eql(other: Point): bool;
    fn approxEql(other: Point, eps: f64): bool;
}

export class LineSegment {
    p1: Point,
    p2: Point,
    fn init(p1: Point, p2: Point): LineSegment;
    fn eql(other: LineSegment): bool;
}

export class Polygon {
    allocator: std.mem.Allocator,
    vertices: std.ArrayList(Point),
    fn initEmpty(allocator: std.mem.Allocator): Polygon;
    fn init(allocator: std.mem.Allocator, verts: &[]Point): !Polygon;
    fn fromList(allocator: std.mem.Allocator, list: std.ArrayList(Point)): Polygon;
    fn deinit(_: auto);
    fn slice(): &[]Point;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eql(other: &Polygon): bool;
}

export class Window {
    x_min: f64,
    x_max: f64,
    y_min: f64,
    y_max: f64,
    fn init(x_min: f64, x_max: f64, y_min: f64, y_max: f64): Window;
    fn contains(point: Point): bool;
}


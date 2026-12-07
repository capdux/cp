// Type definitions for CP

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
}

export class Line {
    start: Point,
    end: Point,
    fn init(start: Point, end: Point): Line;
}

export class EdgeEntry {
    ymin: f64,
    ymax: f64,
    x: f64,
    islope: f64,
}

export class ActiveEdgeEntry {
    s: f64,
    edge: EdgeEntry,
}

export fn rotatePoints(points: []Point, center: Point, degrees: f64);
export fn rotateLines(lines: []Line, center: Point, degrees: f64);
export fn areSamePoints(p1: Point, p2: Point): bool;
export fn edgeLessThan(_ctx: {  }, e1: EdgeEntry, e2: EdgeEntry): bool;
export fn activeEdgeLessThan(_ctx: {  }, ae1: ActiveEdgeEntry, ae2: ActiveEdgeEntry): bool;
export fn straightHachureLines(allocator: std.mem.Allocator, polygons: &[]&[]Point, gap_in: f64, hachure_step_offset: f64): ![]Line;
export fn hachureLines(allocator: std.mem.Allocator, polygons: &[]&[]Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line;
export fn hachureLinesSingle(allocator: std.mem.Allocator, polygon: &[]Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line;

// Source: npm/hachure-fill@0.5.2 (https://github.com/pshihn/hachure-fill, MIT) | Upstream LOC: 146 -> CP LOC: 169 (115.8%)

const std = @import("std");

pub struct Point {
    pub x: f64,
    pub y: f64,
    pub static fn init(x: f64, y: f64): Point { return Point { x: x, y: y }; }
}

pub struct Line {
    pub start: Point,
    pub end: Point,
    pub static fn init(start: Point, end: Point): Line { return Line { start: start, end: end }; }
}

pub struct EdgeEntry {
    pub ymin: f64,
    pub ymax: f64,
    pub x: f64,
    pub islope: f64,
}

pub struct ActiveEdgeEntry {
    pub s: f64,
    pub edge: EdgeEntry,
}

fn rotPt(p: Point, cx: f64, cy: f64, cos_a: f64, sin_a: f64): Point {
    return Point {
        x: ((p.x - cx) * cos_a) - ((p.y - cy) * sin_a) + cx,
        y: ((p.x - cx) * sin_a) + ((p.y - cy) * cos_a) + cy,
    };
}

/// Rotate an array of 2D points in-place around `center` by `degrees`.
pub fn rotatePoints(points: []Point, center: Point, degrees: f64) {
    if (points.len == 0) { return; }
    const angle = (std.math.pi / 180.0) * degrees;
    const cos_a = @cos(angle);
    const sin_a = @sin(angle);
    let pts: []Point = unsafe { points.ptr[0..points.len] };
    for (i of 0..pts.len) { pts[i] = rotPt(pts[i], center.x, center.y, cos_a, sin_a); }
}

/// Rotate an array of line segments in-place around `center` by `degrees`.
pub fn rotateLines(lines: []Line, center: Point, degrees: f64) {
    if (lines.len == 0) { return; }
    const angle = (std.math.pi / 180.0) * degrees;
    const cos_a = @cos(angle);
    const sin_a = @sin(angle);
    let ls: []Line = unsafe { lines.ptr[0..lines.len] };
    for (i of 0..ls.len) {
        ls[i].start = rotPt(ls[i].start, center.x, center.y, cos_a, sin_a);
        ls[i].end = rotPt(ls[i].end, center.x, center.y, cos_a, sin_a);
    }
}

pub fn areSamePoints(p1: Point, p2: Point): bool { return p1.x == p2.x && p1.y == p2.y; }

fn edgeLessThan(_ctx: void, e1: EdgeEntry, e2: EdgeEntry): bool {
    * = _ctx;
    if (e1.ymin != e2.ymin) { return e1.ymin < e2.ymin; }
    if (e1.x != e2.x) { return e1.x < e2.x; }
    return e1.ymax < e2.ymax;
}

fn activeEdgeLessThan(_ctx: void, ae1: ActiveEdgeEntry, ae2: ActiveEdgeEntry): bool {
    * = _ctx;
    return ae1.edge.x < ae2.edge.x;
}

/// Generate horizontal scanline hachure lines for a list of polygons.
pub fn straightHachureLines(allocator: std.mem.Allocator, polygons: []const []const Point, gap_in: f64, hachure_step_offset: f64): ![]Line {
    let lines: std.ArrayListUnmanaged(Line) = .empty;
    errdefer lines.deinit(allocator);
    const gap: f64 = if (gap_in > 0.1) gap_in else 0.1;

    let edges: std.ArrayListUnmanaged(EdgeEntry) = .empty;
    defer edges.deinit(allocator);
    for (polygon of polygons) {
        if (polygon.len < 2) { continue; }
        const closed = areSamePoints(polygon[0], polygon[polygon.len - 1]);
        const seg_count: usize = if (closed) polygon.len - 1 else polygon.len;
        if (seg_count < 2) { continue; }
        let i: usize = 0;
        while (i < seg_count) {
            const p1 = polygon[i];
            const p2 = polygon[if (i + 1 < polygon.len) i + 1 else 0];
            if (p1.y != p2.y) {
                const ymin: f64 = if (p1.y < p2.y) p1.y else p2.y;
                const ymax: f64 = if (p1.y > p2.y) p1.y else p2.y;
                try edges.append(allocator, EdgeEntry { ymin: ymin, ymax: ymax, x: if (ymin == p1.y) p1.x else p2.x, islope: (p2.x - p1.x) / (p2.y - p1.y) });
            }
            i += 1;
        }
    }

    std.mem.sort(EdgeEntry, edges.items, {}, edgeLessThan);
    if (edges.items.len == 0) { return try lines.toOwnedSlice(allocator); }

    let active_edges: std.ArrayListUnmanaged(ActiveEdgeEntry) = .empty;
    defer active_edges.deinit(allocator);
    let edge_cursor: usize = 0;
    let y: f64 = edges.items[0].ymin;
    let iteration: usize = 0;

    while (active_edges.items.len > 0 || edge_cursor < edges.items.len) {
        while (edge_cursor < edges.items.len && edges.items[edge_cursor].ymin <= y) {
            try active_edges.append(allocator, ActiveEdgeEntry { s: y, edge: edges.items[edge_cursor] });
            edge_cursor += 1;
        }
        let write_idx: usize = 0;
        for (ae of active_edges.items) {
            if (ae.edge.ymax > y) {
                active_edges.items[write_idx] = ae;
                write_idx += 1;
            }
        }
        active_edges.items.len = write_idx;
        std.mem.sort(ActiveEdgeEntry, active_edges.items, {}, activeEdgeLessThan);

        const iter_f: f64 = @floatFromInt(iteration);
        if (hachure_step_offset != 1.0 || @mod(iter_f, gap) == 0.0) {
            let i: usize = 0;
            while (i + 1 < active_edges.items.len) {
                const ce = active_edges.items[i].edge;
                const ne = active_edges.items[i + 1].edge;
                try lines.append(allocator, Line.init(Point.init(@round(ce.x), y), Point.init(@round(ne.x), y)));
                i += 2;
            }
        }
        y += hachure_step_offset;
        for (k of 0..active_edges.items.len) { active_edges.items[k].edge.x += hachure_step_offset * active_edges.items[k].edge.islope; }
        iteration += 1;
    }
    return try lines.toOwnedSlice(allocator);
}

/// Fill one or more polygons with parallel hachure lines at `hachure_gap` and `hachure_angle` (degrees).
pub fn hachureLines(allocator: std.mem.Allocator, polygons: []const []const Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line {
    const gap: f64 = if (hachure_gap > 0.1) hachure_gap else 0.1;
    const center = Point.init(0.0, 0.0);
    if (hachure_angle == 0.0) { return try straightHachureLines(allocator, polygons, gap, hachure_step_offset); }

    let cloned_polys = try allocator.alloc([]Point, polygons.len);
    let cloned_const = try allocator.alloc([]const Point, polygons.len);
    let built: usize = 0;
    defer {
        for (j of 0..built) { allocator.free(cloned_polys[j]); }
        allocator.free(cloned_polys);
        allocator.free(cloned_const);
    }
    for (i of 0..polygons.len) {
        const copy = try allocator.dupe(Point, polygons[i]);
        rotatePoints(copy, center, hachure_angle);
        cloned_polys[i] = copy;
        cloned_const[i] = copy;
        built += 1;
    }
    const lines = try straightHachureLines(allocator, cloned_const, gap, hachure_step_offset);
    rotateLines(lines, center, -hachure_angle);
    return lines;
}

pub fn hachureLinesSingle(allocator: std.mem.Allocator, polygon: []const Point, hachure_gap: f64, hachure_angle: f64, hachure_step_offset: f64): ![]Line {
    const list: [1][]const Point = [polygon];
    return try hachureLines(allocator, &list, hachure_gap, hachure_angle, hachure_step_offset);
}

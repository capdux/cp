// Source: npm/hachure-fill@0.5.2 (https://github.com/pshihn/hachure-fill, MIT) | Upstream LOC: 146 -> CP LOC: 287 (196.6%)

const std = @import("std");

/// A 2D point `(x, y)`.
pub struct Point {
    pub x: f64,
    pub y: f64,

    pub static fn init(x: f64, y: f64): Point {
        return Point { x: x, y: y };
    }
}

/// A line segment `[start, end]`.
pub struct Line {
    pub start: Point,
    pub end: Point,

    pub static fn init(start: Point, end: Point): Line {
        return Line { start: start, end: end };
    }
}

/// Edge table entry used during scanline polygon filling.
pub struct EdgeEntry {
    pub ymin: f64,
    pub ymax: f64,
    pub x: f64,
    pub islope: f64,
}

/// Active edge entry tracked by the scanline sweep.
pub struct ActiveEdgeEntry {
    pub s: f64,
    pub edge: EdgeEntry,
}

/// Rotate an array of 2D points in-place around `center` by `degrees`.
pub fn rotatePoints(points: []Point, center: Point, degrees: f64) {
    if (points.len == 0) {
        return;
    }
    const cx = center.x;
    const cy = center.y;
    const angle = (std.math.pi / 180.0) * degrees;
    const cos_a = @cos(angle);
    const sin_a = @sin(angle);
    let pts: []Point = unsafe { points.ptr[0..points.len] };
    let i: usize = 0;
    while (i < pts.len) {
        const x = pts[i].x;
        const y = pts[i].y;
        pts[i].x = ((x - cx) * cos_a) - ((y - cy) * sin_a) + cx;
        pts[i].y = ((x - cx) * sin_a) + ((y - cy) * cos_a) + cy;
        i += 1;
    }
}

/// Rotate an array of line segments in-place around `center` by `degrees`.
pub fn rotateLines(lines: []Line, center: Point, degrees: f64) {
    if (lines.len == 0) {
        return;
    }
    const cx = center.x;
    const cy = center.y;
    const angle = (std.math.pi / 180.0) * degrees;
    const cos_a = @cos(angle);
    const sin_a = @sin(angle);
    let ls: []Line = unsafe { lines.ptr[0..lines.len] };
    let i: usize = 0;
    while (i < ls.len) {
        const sx = ls[i].start.x;
        const sy = ls[i].start.y;
        ls[i].start.x = ((sx - cx) * cos_a) - ((sy - cy) * sin_a) + cx;
        ls[i].start.y = ((sx - cx) * sin_a) + ((sy - cy) * cos_a) + cy;

        const ex = ls[i].end.x;
        const ey = ls[i].end.y;
        ls[i].end.x = ((ex - cx) * cos_a) - ((ey - cy) * sin_a) + cx;
        ls[i].end.y = ((ex - cx) * sin_a) + ((ey - cy) * cos_a) + cy;
        i += 1;
    }
}

/// Check if two 2D points have identical coordinates.
pub fn areSamePoints(p1: Point, p2: Point): bool {
    return p1.x == p2.x && p1.y == p2.y;
}

fn edgeLessThan(_ctx: {}, e1: EdgeEntry, e2: EdgeEntry): bool {
    * = _ctx;
    if (e1.ymin < e2.ymin) {
        return true;
    }
    if (e1.ymin > e2.ymin) {
        return false;
    }
    if (e1.x < e2.x) {
        return true;
    }
    if (e1.x > e2.x) {
        return false;
    }
    if (e1.ymax == e2.ymax) {
        return false;
    }
    return e1.ymax < e2.ymax;
}

fn activeEdgeLessThan(_ctx: {}, ae1: ActiveEdgeEntry, ae2: ActiveEdgeEntry): bool {
    * = _ctx;
    return ae1.edge.x < ae2.edge.x;
}

/// Generate horizontal scanline hachure lines for a list of polygons.
pub fn straightHachureLines(
    allocator: std.mem.Allocator,
    polygons: []const []const Point,
    gap_in: f64,
    hachure_step_offset: f64,
): ![]Line {
    let lines: std.ArrayListUnmanaged(Line) = .empty;
    errdefer lines.deinit(allocator);

    const gap: f64 = if (gap_in > 0.1) gap_in else 0.1;

    // Create sorted edges table
    let edges: std.ArrayListUnmanaged(EdgeEntry) = .empty;
    defer edges.deinit(allocator);

    for (polygon of polygons) {
        if (polygon.len == 0) {
            continue;
        }
        let vertices: std.ArrayListUnmanaged(Point) = .empty;
        defer vertices.deinit(allocator);
        try vertices.appendSlice(allocator, polygon);
        if (!areSamePoints(vertices.items[0], vertices.items[vertices.items.len - 1])) {
            try vertices.append(allocator, Point.init(vertices.items[0].x, vertices.items[0].y));
        }
        if (vertices.items.len > 2) {
            let i: usize = 0;
            while (i + 1 < vertices.items.len) {
                const p1 = vertices.items[i];
                const p2 = vertices.items[i + 1];
                if (p1.y != p2.y) {
                    const ymin: f64 = if (p1.y < p2.y) p1.y else p2.y;
                    const ymax: f64 = if (p1.y > p2.y) p1.y else p2.y;
                    try edges.append(allocator, EdgeEntry {
                        ymin: ymin,
                        ymax: ymax,
                        x: if (ymin == p1.y) p1.x else p2.x,
                        islope: (p2.x - p1.x) / (p2.y - p1.y),
                    });
                }
                i += 1;
            }
        }
    }

    std.mem.sort(EdgeEntry, edges.items, {}, edgeLessThan);

    if (edges.items.len == 0) {
        return try lines.toOwnedSlice(allocator);
    }

    // Start scanning
    let active_edges: std.ArrayListUnmanaged(ActiveEdgeEntry) = .empty;
    defer active_edges.deinit(allocator);

    let edge_cursor: usize = 0;
    let y: f64 = edges.items[0].ymin;
    let iteration: usize = 0;

    while (active_edges.items.len > 0 || edge_cursor < edges.items.len) {
        while (edge_cursor < edges.items.len && edges.items[edge_cursor].ymin <= y) {
            try active_edges.append(allocator, ActiveEdgeEntry {
                s: y,
                edge: edges.items[edge_cursor],
            });
            edge_cursor += 1;
        }

        // Filter out edges with ymax <= y
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < active_edges.items.len) {
            if (active_edges.items[read_idx].edge.ymax > y) {
                active_edges.items[write_idx] = active_edges.items[read_idx];
                write_idx += 1;
            }
            read_idx += 1;
        }
        active_edges.items.len = write_idx;

        std.mem.sort(ActiveEdgeEntry, active_edges.items, {}, activeEdgeLessThan);

        // Fill between pairs of active edges
        const iter_f: f64 = @floatFromInt(iteration);
        if (hachure_step_offset != 1.0 || @mod(iter_f, gap) == 0.0) {
            if (active_edges.items.len > 1) {
                let i: usize = 0;
                while (i < active_edges.items.len) {
                    const nexti = i + 1;
                    if (nexti >= active_edges.items.len) {
                        break;
                    }
                    const ce = active_edges.items[i].edge;
                    const ne = active_edges.items[nexti].edge;
                    try lines.append(allocator, Line.init(
                        Point.init(@round(ce.x), y),
                        Point.init(@round(ne.x), y),
                    ));
                    i += 2;
                }
            }
        }

        y += hachure_step_offset;
        let k: usize = 0;
        while (k < active_edges.items.len) {
            active_edges.items[k].edge.x = active_edges.items[k].edge.x + (hachure_step_offset * active_edges.items[k].edge.islope);
            k += 1;
        }
        iteration += 1;
    }

    return try lines.toOwnedSlice(allocator);
}

/// Fill one or more polygons with parallel hachure lines at the given `hachure_gap` and
/// `hachure_angle` (in degrees). Pass `hachure_step_offset = 1.0` for default behavior.
pub fn hachureLines(
    allocator: std.mem.Allocator,
    polygons: []const []const Point,
    hachure_gap: f64,
    hachure_angle: f64,
    hachure_step_offset: f64,
): ![]Line {
    const gap: f64 = if (hachure_gap > 0.1) hachure_gap else 0.1;
    const rotation_center = Point.init(0.0, 0.0);

    if (hachure_angle == 0.0) {
        return try straightHachureLines(allocator, polygons, gap, hachure_step_offset);
    }

    // Clone polygons so rotation does not mutate caller's const slices
    let cloned_polys = try allocator.alloc([]Point, polygons.len);
    let cloned_const = try allocator.alloc([]const Point, polygons.len);
    let built: usize = 0;
    defer {
        let j: usize = 0;
        while (j < built) {
            allocator.free(cloned_polys[j]);
            j += 1;
        }
        allocator.free(cloned_polys);
        allocator.free(cloned_const);
    }

    let i: usize = 0;
    while (i < polygons.len) {
        const copy = try allocator.dupe(Point, polygons[i]);
        rotatePoints(copy, rotation_center, hachure_angle);
        cloned_polys[i] = copy;
        cloned_const[i] = copy;
        built += 1;
        i += 1;
    }

    const lines = try straightHachureLines(allocator, cloned_const, gap, hachure_step_offset);
    rotateLines(lines, rotation_center, -hachure_angle);
    return lines;
}

/// Convenience overload for filling a single polygon (mirrors TS `Polygon | Polygon[]`).
pub fn hachureLinesSingle(
    allocator: std.mem.Allocator,
    polygon: []const Point,
    hachure_gap: f64,
    hachure_angle: f64,
    hachure_step_offset: f64,
): ![]Line {
    const list: [1][]const Point = [polygon];
    return try hachureLines(allocator, &list, hachure_gap, hachure_angle, hachure_step_offset);
}

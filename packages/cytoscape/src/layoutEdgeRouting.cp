// Cytoscape Advanced Edge Routing & Bundling:
// Force-Directed Edge Bundling (FDEB — Holten & van Wijk), Chaikin Corner-Cutting Spline Smoothing,
// and Catmull-Rom Spline Interpolation
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, dist, EPSILON } from "./math.cp";
import { absF64, clampF64 } from "./util.cp";

pub struct BundledEdgePath {
    pub edgeIdx: usize,
    pub points: std.ArrayListUnmanaged(Point) = std.ArrayListUnmanaged(Point).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.points.deinit(allocator);
    }
}

pub struct EdgeBundlingOptions {
    pub subdivisions: usize = 8,
    pub iterations: usize = 30,
    pub springConstant: f64 = 0.1,
    pub stepSize: f64 = 0.04,
    pub compatibilityThreshold: f64 = 0.5,
}

/// Compute Holten & van Wijk geometric compatibility score in [0, 1] between two edges (p0->p1) and (q0->q1).
pub fn edgeCompatibilityScore(p0: Point, p1: Point, q0: Point, q1: Point): f64 {
    const vp = p1.sub(p0);
    const vq = q1.sub(q0);
    const lp = vp.length();
    const lq = vq.length();
    if (lp <= EPSILON || lq <= EPSILON) return 0.0;

    // 1. Angle compatibility: |cos(angle)|
    const angleCompat = absF64(vp.dot(vq) / (lp * lq));

    // 2. Scale compatibility
    const lAvg = 0.5 * (lp + lq);
    const minL = @min(lp, lq);
    const maxL = @max(lp, lq);
    const scaleCompat = 2.0 / ((lAvg / @max(minL, EPSILON)) + (maxL / @max(lAvg, EPSILON)));

    // 3. Position compatibility
    const pm = Point{ x: 0.5 * (p0.x + p1.x), y: 0.5 * (p0.y + p1.y) };
    const qm = Point{ x: 0.5 * (q0.x + q1.x), y: 0.5 * (q0.y + q1.y) };
    const posCompat = lAvg / (lAvg + pm.distTo(qm));

    return clampF64(angleCompat * scaleCompat * posCompat, 0.0, 1.0);
}

/// Run Force-Directed Edge Bundling (FDEB) across all non-loop edges in `scope`.
pub fn bundleEdges(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    opts: EdgeBundlingOptions,
): !std.ArrayListUnmanaged(BundledEdgePath) {
    let paths = std.ArrayListUnmanaged(BundledEdgePath).empty;
    errdefer {
        let k: usize = 0;
        while (k < paths.items.len) {
            paths.items[k].deinit(allocator);
            k += 1;
        }
        paths.deinit(allocator);
    }

    const segs = @max(opts.subdivisions, @as(usize, 2));
    for (idx of scope.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed || !store.elements.items[idx].isEdge()) continue;
        const e = &store.elements.items[idx];
        if (e.isLoop() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const sp = store.elements.items[e.sourceIdx].position;
        const tp = store.elements.items[e.targetIdx].position;

        let bp = BundledEdgePath{ edgeIdx: idx };
        errdefer bp.deinit(allocator);
        let s: usize = 0;
        while (s <= segs) {
            const t = @as(f64, @floatFromInt(s)) / @as(f64, @floatFromInt(segs));
            try bp.points.append(allocator, Point{
                x: sp.x + (tp.x - sp.x) * t,
                y: sp.y + (tp.y - sp.y) * t,
            });
            s += 1;
        }
        try paths.append(allocator, bp);
    }

    const m = paths.items.len;
    if (m <= 1) return paths;

    // Precompute pairwise compatibility matrix
    let compat = try unsafe { allocator.alloc(f64, m * m) };
    defer { unsafe { allocator.free(compat); } }
    @memset(compat, 0.0);

    let i: usize = 0;
    while (i < m) {
        let j = i + 1;
        while (j < m) {
            const p0 = paths.items[i].points.items[0];
            const p1 = paths.items[i].points.items[segs];
            const q0 = paths.items[j].points.items[0];
            const q1 = paths.items[j].points.items[segs];
            const c = edgeCompatibilityScore(p0, p1, q0, q1);
            if (c >= opts.compatibilityThreshold) {
                compat[i * m + j] = c;
                compat[j * m + i] = c;
            }
            j += 1;
        }
        i += 1;
    }

    let forces = try unsafe { allocator.alloc(Point, segs + 1) };
    defer { unsafe { allocator.free(forces); } }

    let iter: usize = 0;
    while (iter < opts.iterations) {
        i = 0;
        while (i < m) {
            @memset(forces, Point.zero());
            const pts = paths.items[i].points.items;
            const eLen = pts[0].distTo(pts[segs]);
            const kp = opts.springConstant / @max(eLen, 1.0) * @as(f64, @floatFromInt(segs));

            let s: usize = 1;
            while (s < segs) {
                // Internal spring forces keeping polyline smooth
                forces[s].x += kp * ((pts[s - 1].x - pts[s].x) + (pts[s + 1].x - pts[s].x));
                forces[s].y += kp * ((pts[s - 1].y - pts[s].y) + (pts[s + 1].y - pts[s].y));

                // Electrostatic attraction to compatible edges' corresponding subdivision points
                let j: usize = 0;
                while (j < m) {
                    const c = compat[i * m + j];
                    if (c > 0.0) {
                        const otherPt = paths.items[j].points.items[s];
                        const dx = otherPt.x - pts[s].x;
                        const dy = otherPt.y - pts[s].y;
                        const d = @sqrt(dx * dx + dy * dy);
                        if (d > 1e-4) {
                            forces[s].x += (dx / d) * c;
                            forces[s].y += (dy / d) * c;
                        }
                    }
                    j += 1;
                }
                s += 1;
            }

            s = 1;
            while (s < segs) {
                paths.items[i].points.items[s].x += forces[s].x * opts.stepSize;
                paths.items[i].points.items[s].y += forces[s].y * opts.stepSize;
                s += 1;
            }
            i += 1;
        }
        iter += 1;
    }

    return paths;
}

/// Chaikin's corner-cutting algorithm to smooth a polyline (preserving start & end points).
pub fn smoothPolylineChaikin(allocator: std.mem.Allocator, input: []const Point, iterations: usize): ![]Point {
    if (input.len <= 2 || iterations == 0) {
        return try unsafe { allocator.dupe(Point, input) };
    }
    let cur = std.ArrayListUnmanaged(Point).empty;
    errdefer cur.deinit(allocator);
    try cur.appendSlice(allocator, input);

    let iter: usize = 0;
    while (iter < iterations) {
        let next = ManagedVec<Point>.init(allocator);
        try next.push(cur.items[0]);
        let i: usize = 0;
        while (i + 1 < cur.items.len) {
            const p = cur.items[i];
            const q = cur.items[i + 1];
            try next.push(Point{ x: 0.75 * p.x + 0.25 * q.x, y: 0.75 * p.y + 0.25 * q.y });
            try next.push(Point{ x: 0.25 * p.x + 0.75 * q.x, y: 0.25 * p.y + 0.75 * q.y });
            i += 1;
        }
        try next.push(cur.items[cur.items.len - 1]);
        cur.deinit(allocator);
        cur = next;
        iter += 1;
    }
    return try cur.toOwnedSlice(allocator);
}

/// Evaluate centripetal Catmull-Rom spline point between `p1` and `p2` at t in [0, 1].
pub fn catmullRomPoint(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point {
    const t2 = t * t;
    const t3 = t2 * t;
    return Point{
        x: 0.5 * ((2.0 * p1.x) + (-p0.x + p2.x) * t + (2.0 * p0.x - 5.0 * p1.x + 4.0 * p2.x - p3.x) * t2 + (-p0.x + 3.0 * p1.x - 3.0 * p2.x + p3.x) * t3),
        y: 0.5 * ((2.0 * p1.y) + (-p0.y + p2.y) * t + (2.0 * p0.y - 5.0 * p1.y + 4.0 * p2.y - p3.y) * t2 + (-p0.y + 3.0 * p1.y - 3.0 * p2.y + p3.y) * t3),
    };
}

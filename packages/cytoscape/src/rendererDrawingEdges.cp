// Cytoscape Advanced Edge Geometry & Drawing Helpers:
// Parallel edge bundling, multi-segment polylines, rounded taxi turns, haystack scatter, dash patterns, and arrow gap trimming
// Ported from cytoscape/src/extensions/renderer/base/coord-ele-math/{edge-control-points, edge-endpoints, edge-arrows}.mjs & canvas/drawing-edges.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Point, BoundingBox, EPSILON, PI, dist, angleBetween, qbezierPtAt } from "./math.cp";
import { hashDirectedPair, hashUndirectedPair } from "./hash.cp";
import { arrowGapFactor, ArrowShapeKind, getArrowWidth } from "./rendererArrowShapes.cp";
import { absF64, clampF64 } from "./util.cp";

pub struct ParallelEdgeSlot {
    pub edgeIdx: usize,
    pub indexInBundle: i32,
    pub bundleSize: i32,
    pub reversed: bool,
}

struct EdgeKey {
    edgeIdx: usize,
    lo: usize,
    hi: usize,
    reversed: bool,
}

/// Group all active non-loop edges into undirected endpoint bundles and compute each edge's parallel fan-out slot.
pub fn computeParallelEdgeSlots(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
): !std.ArrayListUnmanaged(ParallelEdgeSlot) {
    let slots = std.ArrayListUnmanaged(ParallelEdgeSlot).empty;
    errdefer slots.deinit(allocator);

    let items = std.ArrayListUnmanaged(EdgeKey).empty;
    defer items.deinit(allocator);

    let i: usize = 0;
    while (i < store.elements.items.len) {
        const e = &store.elements.items[i];
        if (!e.removed && e.isEdge() && !e.isLoop() && e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM) {
            const lo = if (e.sourceIdx < e.targetIdx) e.sourceIdx else e.targetIdx;
            const hi = if (e.sourceIdx < e.targetIdx) e.targetIdx else e.sourceIdx;
            try items.append(allocator, EdgeKey{
                edgeIdx: i,
                lo: lo,
                hi: hi,
                reversed: e.sourceIdx > e.targetIdx,
            });
        }
        i += 1;
    }

    // Sort by (lo, hi, edgeIdx)
    i = 1;
    while (i < items.items.len) {
        const cur = items.items[i];
        let j = i;
        while (j > 0 && (items.items[j - 1].lo > cur.lo ||
            (items.items[j - 1].lo == cur.lo && items.items[j - 1].hi > cur.hi))) {
            items.items[j] = items.items[j - 1];
            j -= 1;
        }
        items.items[j] = cur;
        i += 1;
    }

    // Assign bundle index & size for each contiguous run of equal (lo, hi)
    i = 0;
    while (i < items.items.len) {
        let end = i + 1;
        while (end < items.items.len && items.items[end].lo == items.items[i].lo && items.items[end].hi == items.items[i].hi) {
            end += 1;
        }
        const count: i32 = @as(i32, @intCast(end - i));
        let k = i;
        while (k < end) {
            try slots.append(allocator, ParallelEdgeSlot{
                edgeIdx: items.items[k].edgeIdx,
                indexInBundle: @as(i32, @intCast(k - i)),
                bundleSize: count,
                reversed: items.items[k].reversed,
            });
            k += 1;
        }
        i = end;
    }

    return slots;
}

/// Compute deterministic haystack endpoint offset inside a node (Cytoscape `haystack-radius` scatter).
pub fn haystackEndpointOffset(edgeIdx: usize, nodeW: f64, nodeH: f64, haystackRadius: f64): Point {
    const r = clampF64(haystackRadius, 0.0, 1.0);
    if (r <= EPSILON) return Point.zero();
    const h = hashDirectedPair(edgeIdx, edgeIdx *% 2654435761);
    const angle = @as(f64, @floatFromInt(h & 0xFFFF)) / 65536.0 * (2.0 * PI);
    const mag = (@as(f64, @floatFromInt((h >> 16) & 0xFFFF)) / 65536.0) * r;
    return Point{
        x: @cos(angle) * (nodeW * 0.5) * mag,
        y: @sin(angle) * (nodeH * 0.5) * mag,
    };
}

/// Compute multi-segment polyline bend points from Cytoscape `segment-distances` and `segment-weights` arrays.
pub fn computeSegmentBendPoints(
    allocator: std.mem.Allocator,
    srcPos: Point,
    tgtPos: Point,
    distances: []const f64,
    weights: []const f64,
): ![]Point {
    const count = @min(distances.len, weights.len);
    let out = try unsafe { allocator.alloc(Point, count) };
    const dx = tgtPos.x - srcPos.x;
    const dy = tgtPos.y - srcPos.y;
    const len = @sqrt(dx * dx + dy * dy);
    const nx = if (len > EPSILON) -dy / len else 0.0;
    const ny = if (len > EPSILON) dx / len else 1.0;

    let i: usize = 0;
    while (i < count) {
        const w = weights[i];
        const d = distances[i];
        out[i] = Point{
            x: srcPos.x + dx * w + nx * d,
            y: srcPos.y + dy * w + ny * d,
        };
        i += 1;
    }
    return out;
}

/// Trim an edge endpoint inward by the arrow gap distance so the stroke stops cleanly at the arrow base.
pub fn trimEndpointForArrow(
    tip: Point,
    toward: Point,
    arrowKind: ArrowShapeKind,
    edgeWidth: f64,
    arrowScale: f64,
): Point {
    if (arrowKind == ArrowShapeKind.None) return tip;
    const gap = arrowGapFactor(arrowKind) * getArrowWidth(edgeWidth, arrowScale);
    const dx = toward.x - tip.x;
    const dy = toward.y - tip.y;
    const d = @sqrt(dx * dx + dy * dy);
    if (d <= gap + EPSILON) return tip;
    return Point{
        x: tip.x + (dx / d) * gap,
        y: tip.y + (dy / d) * gap,
    };
}

/// Subdivide a straight segment into dashed sub-segments according to `dashPattern` (e.g. `[6, 3]`).
pub struct DashSegment {
    pub a: Point,
    pub b: Point,
}

pub fn subdivideDashedSegment(
    allocator: std.mem.Allocator,
    p0: Point,
    p1: Point,
    dashPattern: []const f64,
    dashOffset: f64,
): !std.ArrayListUnmanaged(DashSegment) {
    let out = std.ArrayListUnmanaged(DashSegment).empty;
    errdefer out.deinit(allocator);

    const totalLen = dist(p0.x, p0.y, p1.x, p1.y);
    if (totalLen <= EPSILON) return out;
    if (dashPattern.len == 0) {
        try out.append(allocator, DashSegment{ a: p0, b: p1 });
        return out;
    }

    const ux = (p1.x - p0.x) / totalLen;
    const uy = (p1.y - p0.y) / totalLen;

    let pos: f64 = 0.0;
    let patIdx: usize = 0;
    let drawing = true;
    let rem = @max(dashPattern[0] - @mod(absF64(dashOffset), @max(dashPattern[0], 1.0)), 0.1);

    let guard: usize = 0;
    while (pos < totalLen && guard < 4096) {
        const segLen = @min(rem, totalLen - pos);
        if (drawing && segLen > EPSILON) {
            try out.append(allocator, DashSegment{
                a: Point{ x: p0.x + ux * pos, y: p0.y + uy * pos },
                b: Point{ x: p0.x + ux * (pos + segLen), y: p0.y + uy * (pos + segLen) },
            });
        }
        pos += segLen;
        patIdx = (patIdx + 1) % dashPattern.len;
        drawing = !drawing;
        rem = @max(dashPattern[patIdx], 0.5);
        guard += 1;
    }
    return out;
}

/// Sample a quadratic Bezier edge into `steps` polyline vertices for rendering or length measurement.
pub fn sampleQuadraticEdge(allocator: std.mem.Allocator, p0: Point, cp: Point, p2: Point, steps: usize): ![]Point {
    const n = if (steps < 2) @as(usize, 16) else steps;
    let pts = try unsafe { allocator.alloc(Point, n + 1) };
    let i: usize = 0;
    while (i <= n) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        pts[i] = qbezierPtAt(p0, cp, p2, t);
        i += 1;
    }
    return pts;
}

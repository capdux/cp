// Cytoscape Renderer Coordinate & Edge Geometry Math:
// Edge endpoints, bezier/unbundled-bezier/haystack/segments/taxi/loop control points, label coordinates, and edge hit testing
// Ported from cytoscape/src/extensions/renderer/base/coord-ele-math/{coords, edge-endpoints, edge-control-points, edge-projection, labels}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, NO_ELEM } from "./element.cp";
import {
    Point, BoundingBox, PI, EPSILON,
    dist, angleBetween, qbezierPtAt, qbezierTangentAt, qbezierBoundingBox,
    projectPointOntoSegment, sqdistToQuadraticBezier,
} from "./math.cp";
import { parseNodeShapeKind, intersectLineNodeShape } from "./rendererNodeShapes.cp";
import { eqlIgnoreCase, absF64 } from "./util.cp";

pub enum CurveStyleKind {
    Straight,
    Haystack,
    Bezier,
    UnbundledBezier,
    Segments,
    Taxi,
    Loop,
}

pub fn parseCurveStyleKind(name: []const u8, isLoop: bool): CurveStyleKind {
    if (isLoop) return CurveStyleKind.Loop;
    if (eqlIgnoreCase(name, "straight") || eqlIgnoreCase(name, "straight-triangle")) return CurveStyleKind.Straight;
    if (eqlIgnoreCase(name, "haystack")) return CurveStyleKind.Haystack;
    if (eqlIgnoreCase(name, "bezier")) return CurveStyleKind.Bezier;
    if (eqlIgnoreCase(name, "unbundled-bezier")) return CurveStyleKind.UnbundledBezier;
    if (eqlIgnoreCase(name, "segments")) return CurveStyleKind.Segments;
    if (eqlIgnoreCase(name, "taxi")) return CurveStyleKind.Taxi;
    return CurveStyleKind.Haystack;
}

/// Fully projected edge geometry in model coordinates.
pub struct EdgeGeometry {
    pub curveKind: CurveStyleKind = CurveStyleKind.Straight,
    pub startPoint: Point = Point.zero(),
    pub endPoint: Point = Point.zero(),
    pub controlPoints: ManagedVec<Point> = ManagedVec<Point>.init(std.heap.page_allocator),
    pub midpoint: Point = Point.zero(),
    pub sourceAngle: f64 = 0.0,
    pub targetAngle: f64 = 0.0,
    pub boundingBox: BoundingBox = BoundingBox.empty(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.controlPoints.deinit();
    }
}

/// Compute edge geometry (endpoints clipped to node shapes, control points, midpoint, arrow angles, and bounding box).
pub fn computeEdgeGeometry(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    edgeIdx: usize,
    parallelIndex: i32,
    parallelCount: i32,
): !EdgeGeometry {
    let geom = EdgeGeometry{
        controlPoints: ManagedVec<Point>.init(allocator),
    };
    errdefer geom.deinit(allocator);

    if (edgeIdx >= store.elements.items.len) return geom;
    const edge = &store.elements.items[edgeIdx];
    if (!edge.isEdge() || edge.sourceIdx == NO_ELEM || edge.targetIdx == NO_ELEM) return geom;

    const src = &store.elements.items[edge.sourceIdx];
    const tgt = &store.elements.items[edge.targetIdx];
    const kind = parseCurveStyleKind(edge.style.curveStyle, edge.isLoop());
    geom.curveKind = kind;

    const sp = src.position;
    const tp = tgt.position;

    if (kind == CurveStyleKind.Loop) {
        // Self-loop: two control points forming a teardrop arc outside the node
        const dir = edge.style.loopDirection;
        const sweep = edge.style.loopSweep;
        const step = edge.style.controlPointStepSize;
        const loopR = @max(src.width, src.height) * 0.5 + step * @as(f64, @floatFromInt(@abs(parallelIndex) + 1));

        const a1 = dir - sweep * 0.5;
        const a2 = dir + sweep * 0.5;
        const cp1 = Point{ x: sp.x + loopR * @cos(a1), y: sp.y + loopR * @sin(a1) };
        const cp2 = Point{ x: sp.x + loopR * @cos(a2), y: sp.y + loopR * @sin(a2) };
        const mid = Point{ x: (cp1.x + cp2.x) * 0.5, y: (cp1.y + cp2.y) * 0.5 };

        const srcShape = parseNodeShapeKind(src.style.shape);
        geom.startPoint = try intersectLineNodeShape(allocator, srcShape, cp1.x, cp1.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
        geom.endPoint = try intersectLineNodeShape(allocator, srcShape, cp2.x, cp2.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
        try geom.controlPoints.push(cp1);
        try geom.controlPoints.push(cp2);
        geom.midpoint = mid;
        geom.sourceAngle = angleBetween(cp1.x, cp1.y, geom.startPoint.x, geom.startPoint.y);
        geom.targetAngle = angleBetween(cp2.x, cp2.y, geom.endPoint.x, geom.endPoint.y);
        geom.boundingBox.includePoint(geom.startPoint.x, geom.startPoint.y);
        geom.boundingBox.includePoint(geom.endPoint.x, geom.endPoint.y);
        geom.boundingBox.includePoint(cp1.x, cp1.y);
        geom.boundingBox.includePoint(cp2.x, cp2.y);
        return geom;
    }

    const srcShape = parseNodeShapeKind(src.style.shape);
    const tgtShape = parseNodeShapeKind(tgt.style.shape);

    if (kind == CurveStyleKind.Bezier || kind == CurveStyleKind.UnbundledBezier) {
        const dx = tp.x - sp.x;
        const dy = tp.y - sp.y;
        const len = @sqrt(dx * dx + dy * dy);
        const nx = if (len > EPSILON) -dy / len else 0.0;
        const ny = if (len > EPSILON) dx / len else 1.0;

        let cpDist = edge.style.controlPointDistance;
        if (kind == CurveStyleKind.Bezier && parallelCount > 1) {
            const offset = @as(f64, @floatFromInt(parallelIndex)) - 0.5 * @as(f64, @floatFromInt(parallelCount - 1));
            cpDist = offset * edge.style.controlPointStepSize;
        }
        const weight = edge.style.controlPointWeight;
        const cp = Point{
            x: sp.x + dx * weight + nx * cpDist,
            y: sp.y + dy * weight + ny * cpDist,
        };

        geom.startPoint = try intersectLineNodeShape(allocator, srcShape, cp.x, cp.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
        geom.endPoint = try intersectLineNodeShape(allocator, tgtShape, cp.x, cp.y, tp.x, tp.y, tgt.width, tgt.height, tgt.style.borderWidth * 0.5, tgt.style.cornerRadius);
        try geom.controlPoints.push(cp);
        geom.midpoint = qbezierPtAt(geom.startPoint, cp, geom.endPoint, 0.5);
        geom.sourceAngle = angleBetween(cp.x, cp.y, geom.startPoint.x, geom.startPoint.y);
        geom.targetAngle = angleBetween(cp.x, cp.y, geom.endPoint.x, geom.endPoint.y);
        geom.boundingBox = qbezierBoundingBox(geom.startPoint, cp, geom.endPoint);
        return geom;
    }

    if (kind == CurveStyleKind.Taxi) {
        // Orthogonal right-angle routing
        const dx = tp.x - sp.x;
        const dy = tp.y - sp.y;
        const horizFirst = if (eqlIgnoreCase(edge.style.taxiDirection, "horizontal") ||
            eqlIgnoreCase(edge.style.taxiDirection, "rightward") ||
            eqlIgnoreCase(edge.style.taxiDirection, "leftward"))
            true
        else if (eqlIgnoreCase(edge.style.taxiDirection, "vertical") ||
            eqlIgnoreCase(edge.style.taxiDirection, "downward") ||
            eqlIgnoreCase(edge.style.taxiDirection, "upward"))
            false
        else
            absF64(dx) >= absF64(dy);

        const turn = edge.style.taxiTurn;
        let p1 = Point.zero();
        let p2 = Point.zero();
        if (horizFirst) {
            const turnX = sp.x + dx * turn;
            p1 = Point{ x: turnX, y: sp.y };
            p2 = Point{ x: turnX, y: tp.y };
        } else {
            const turnY = sp.y + dy * turn;
            p1 = Point{ x: sp.x, y: turnY };
            p2 = Point{ x: tp.x, y: turnY };
        }

        geom.startPoint = try intersectLineNodeShape(allocator, srcShape, p1.x, p1.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
        geom.endPoint = try intersectLineNodeShape(allocator, tgtShape, p2.x, p2.y, tp.x, tp.y, tgt.width, tgt.height, tgt.style.borderWidth * 0.5, tgt.style.cornerRadius);
        try geom.controlPoints.push(p1);
        try geom.controlPoints.push(p2);
        geom.midpoint = Point{ x: (p1.x + p2.x) * 0.5, y: (p1.y + p2.y) * 0.5 };
        geom.sourceAngle = angleBetween(p1.x, p1.y, geom.startPoint.x, geom.startPoint.y);
        geom.targetAngle = angleBetween(p2.x, p2.y, geom.endPoint.x, geom.endPoint.y);
        geom.boundingBox.includePoint(geom.startPoint.x, geom.startPoint.y);
        geom.boundingBox.includePoint(p1.x, p1.y);
        geom.boundingBox.includePoint(p2.x, p2.y);
        geom.boundingBox.includePoint(geom.endPoint.x, geom.endPoint.y);
        return geom;
    }

    if (kind == CurveStyleKind.Segments) {
        const dx = tp.x - sp.x;
        const dy = tp.y - sp.y;
        const len = @sqrt(dx * dx + dy * dy);
        const nx = if (len > EPSILON) -dy / len else 0.0;
        const ny = if (len > EPSILON) dx / len else 1.0;
        const midBend = Point{
            x: sp.x + dx * 0.5 + nx * 20.0,
            y: sp.y + dy * 0.5 + ny * 20.0,
        };
        geom.startPoint = try intersectLineNodeShape(allocator, srcShape, midBend.x, midBend.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
        geom.endPoint = try intersectLineNodeShape(allocator, tgtShape, midBend.x, midBend.y, tp.x, tp.y, tgt.width, tgt.height, tgt.style.borderWidth * 0.5, tgt.style.cornerRadius);
        try geom.controlPoints.push(midBend);
        geom.midpoint = midBend;
        geom.sourceAngle = angleBetween(midBend.x, midBend.y, geom.startPoint.x, geom.startPoint.y);
        geom.targetAngle = angleBetween(midBend.x, midBend.y, geom.endPoint.x, geom.endPoint.y);
        geom.boundingBox.includePoint(geom.startPoint.x, geom.startPoint.y);
        geom.boundingBox.includePoint(midBend.x, midBend.y);
        geom.boundingBox.includePoint(geom.endPoint.x, geom.endPoint.y);
        return geom;
    }

    // Straight / Haystack
    geom.startPoint = try intersectLineNodeShape(allocator, srcShape, tp.x, tp.y, sp.x, sp.y, src.width, src.height, src.style.borderWidth * 0.5, src.style.cornerRadius);
    geom.endPoint = try intersectLineNodeShape(allocator, tgtShape, sp.x, sp.y, tp.x, tp.y, tgt.width, tgt.height, tgt.style.borderWidth * 0.5, tgt.style.cornerRadius);
    geom.midpoint = Point{
        x: (geom.startPoint.x + geom.endPoint.x) * 0.5,
        y: (geom.startPoint.y + geom.endPoint.y) * 0.5,
    };
    geom.sourceAngle = angleBetween(geom.endPoint.x, geom.endPoint.y, geom.startPoint.x, geom.startPoint.y);
    geom.targetAngle = angleBetween(geom.startPoint.x, geom.startPoint.y, geom.endPoint.x, geom.endPoint.y);
    geom.boundingBox.includePoint(geom.startPoint.x, geom.startPoint.y);
    geom.boundingBox.includePoint(geom.endPoint.x, geom.endPoint.y);
    return geom;
}

/// Hit-test whether point `p` is within `threshold` distance of the projected edge curve.
pub fn hitTestEdgeGeometry(geom: *const EdgeGeometry, p: Point, threshold: f64): bool {
    const threshSq = threshold * threshold;
    if (geom.curveKind == CurveStyleKind.Bezier || geom.curveKind == CurveStyleKind.UnbundledBezier) {
        if (geom.controlPoints.items.len >= 1) {
            return sqdistToQuadraticBezier(p, geom.startPoint, geom.controlPoints.items[0], geom.endPoint) <= threshSq;
        }
    }
    if (geom.controlPoints.items.len > 0) {
        let prev = geom.startPoint;
        for (cp of geom.controlPoints.items) {
            if (projectPointOntoSegment(p, prev, cp).distSq <= threshSq) return true;
            prev = cp;
        }
        return projectPointOntoSegment(p, prev, geom.endPoint).distSq <= threshSq;
    }
    return projectPointOntoSegment(p, geom.startPoint, geom.endPoint).distSq <= threshSq;
}

/// Compute label anchor position for a node based on `text-halign`, `text-valign`, and margins.
pub fn computeNodeLabelPosition(store: *const GraphStore, nodeIdx: usize): Point {
    const elem = &store.elements.items[nodeIdx];
    const p = elem.position;
    let lx = p.x;
    let ly = p.y;
    if (eqlIgnoreCase(elem.style.textHalign, "left")) {
        lx = p.x - elem.width * 0.5;
    } else if (eqlIgnoreCase(elem.style.textHalign, "right")) {
        lx = p.x + elem.width * 0.5;
    }
    if (eqlIgnoreCase(elem.style.textValign, "top")) {
        ly = p.y - elem.height * 0.5 - elem.style.fontSize * 0.3;
    } else if (eqlIgnoreCase(elem.style.textValign, "bottom")) {
        ly = p.y + elem.height * 0.5 + elem.style.fontSize * 0.8;
    }
    return Point{
        x: lx + elem.style.textMarginX,
        y: ly + elem.style.textMarginY,
    };
}

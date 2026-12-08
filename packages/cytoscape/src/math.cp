// Cytoscape 2D geometry, bounding boxes, bezier curves, line/polygon/ellipse intersections, and convex hull
// Faithful port of cytoscape/src/math.mjs (1582 upstream LOC)
const std = @import("std");
import { absF64, clampF64, isFiniteF64 } from "./util.cp";

pub const PI: f64 = std.math.pi;
pub const TWO_PI: f64 = 2.0 * std.math.pi;
pub const HALF_PI: f64 = 0.5 * std.math.pi;
pub const EPSILON: f64 = 1e-9;

pub struct Point {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,

    pub static fn init(x: f64, y: f64): Point {
        return Point{ x: x, y: y };
    }

    pub static fn zero(): Point {
        return Point{ x: 0.0, y: 0.0 };
    }

    pub fn add(other: Point): Point {
        return Point{ x: _.x + other.x, y: _.y + other.y };
    }

    pub fn sub(other: Point): Point {
        return Point{ x: _.x - other.x, y: _.y - other.y };
    }

    pub fn scale(s: f64): Point {
        return Point{ x: _.x * s, y: _.y * s };
    }

    pub fn dot(other: Point): f64 {
        return _.x * other.x + _.y * other.y;
    }

    pub fn cross(other: Point): f64 {
        return _.x * other.y - _.y * other.x;
    }

    pub fn lengthSq(): f64 {
        return _.x * _.x + _.y * _.y;
    }

    pub fn length(): f64 {
        return @sqrt(_.x * _.x + _.y * _.y);
    }

    pub fn normalize(): Point {
        const len = _.length();
        if (len <= EPSILON) return Point.zero();
        return Point{ x: _.x / len, y: _.y / len };
    }

    pub fn perp(): Point {
        return Point{ x: -_.y, y: _.x };
    }

    pub fn rotate(rad: f64): Point {
        const c = @cos(rad);
        const s = @sin(rad);
        return Point{
            x: _.x * c - _.y * s,
            y: _.x * s + _.y * c,
        };
    }

    pub fn distTo(other: Point): f64 {
        return dist(_.x, _.y, other.x, other.y);
    }

    pub fn sqDistTo(other: Point): f64 {
        return sqdist(_.x, _.y, other.x, other.y);
    }

    pub fn isFinite(): bool {
        return isFiniteF64(_.x) && isFiniteF64(_.y);
    }

    pub fn eqlApprox(other: Point, eps: f64): bool {
        return absF64(_.x - other.x) <= eps && absF64(_.y - other.y) <= eps;
    }
}

pub struct BoundingBox {
    pub x1: f64 = std.math.inf(f64),
    pub y1: f64 = std.math.inf(f64),
    pub x2: f64 = -std.math.inf(f64),
    pub y2: f64 = -std.math.inf(f64),
    pub w: f64 = 0.0,
    pub h: f64 = 0.0,

    pub static fn empty(): BoundingBox {
        return BoundingBox{
            x1: std.math.inf(f64),
            y1: std.math.inf(f64),
            x2: -std.math.inf(f64),
            y2: -std.math.inf(f64),
            w: 0.0,
            h: 0.0,
        };
    }

    pub static fn fromCoords(x1: f64, y1: f64, x2: f64, y2: f64): BoundingBox {
        const lx1 = @min(x1, x2);
        const ly1 = @min(y1, y2);
        const lx2 = @max(x1, x2);
        const ly2 = @max(y1, y2);
        return BoundingBox{
            x1: lx1,
            y1: ly1,
            x2: lx2,
            y2: ly2,
            w: lx2 - lx1,
            h: ly2 - ly1,
        };
    }

    pub static fn fromXYWH(x1: f64, y1: f64, w: f64, h: f64): BoundingBox {
        return BoundingBox{
            x1: x1,
            y1: y1,
            x2: x1 + w,
            y2: y1 + h,
            w: w,
            h: h,
        };
    }

    pub static fn fromCenter(cx: f64, cy: f64, w: f64, h: f64): BoundingBox {
        const hw = w * 0.5;
        const hh = h * 0.5;
        return BoundingBox{
            x1: cx - hw,
            y1: cy - hh,
            x2: cx + hw,
            y2: cy + hh,
            w: w,
            h: h,
        };
    }

    pub fn isEmpty(): bool {
        return _.x1 > _.x2 || _.y1 > _.y2 || !isFiniteF64(_.x1) || !isFiniteF64(_.x2);
    }

    pub fn center(): Point {
        if (_.isEmpty()) return Point.zero();
        return Point{ x: (_.x1 + _.x2) * 0.5, y: (_.y1 + _.y2) * 0.5 };
    }

    pub fn area(): f64 {
        if (_.isEmpty()) return 0.0;
        return _.w * _.h;
    }

    pub fn syncWH(*_) {
        if (_.x1 <= _.x2 && _.y1 <= _.y2) {
            _.w = _.x2 - _.x1;
            _.h = _.y2 - _.y1;
        } else {
            _.w = 0.0;
            _.h = 0.0;
        }
    }

    pub fn includePoint(*_, x: f64, y: f64) {
        if (x < _.x1) _.x1 = x;
        if (x > _.x2) _.x2 = x;
        if (y < _.y1) _.y1 = y;
        if (y > _.y2) _.y2 = y;
        _.syncWH();
    }

    pub fn includeBox(*_, other: BoundingBox) {
        if (other.isEmpty()) return;
        if (other.x1 < _.x1) _.x1 = other.x1;
        if (other.x2 > _.x2) _.x2 = other.x2;
        if (other.y1 < _.y1) _.y1 = other.y1;
        if (other.y2 > _.y2) _.y2 = other.y2;
        _.syncWH();
    }

    pub fn expand(*_, pad: f64) {
        if (_.isEmpty()) return;
        _.x1 -= pad;
        _.y1 -= pad;
        _.x2 += pad;
        _.y2 += pad;
        _.syncWH();
    }

    pub fn expandSides(*_, top: f64, right: f64, bottom: f64, left: f64) {
        if (_.isEmpty()) return;
        _.x1 -= left;
        _.y1 -= top;
        _.x2 += right;
        _.y2 += bottom;
        _.syncWH();
    }

    pub fn shift(*_, dx: f64, dy: f64) {
        if (_.isEmpty()) return;
        _.x1 += dx;
        _.x2 += dx;
        _.y1 += dy;
        _.y2 += dy;
    }

    pub fn containsPoint(x: f64, y: f64): bool {
        return !_.isEmpty() && x >= _.x1 && x <= _.x2 && y >= _.y1 && y <= _.y2;
    }

    pub fn intersects(other: BoundingBox): bool {
        if (_.isEmpty() || other.isEmpty()) return false;
        if (_.x2 < other.x1 || other.x2 < _.x1) return false;
        if (_.y2 < other.y1 || other.y2 < _.y1) return false;
        return true;
    }

    pub fn containsBox(inner: BoundingBox): bool {
        if (_.isEmpty() || inner.isEmpty()) return false;
        return inner.x1 >= _.x1 && inner.x2 <= _.x2 && inner.y1 >= _.y1 && inner.y2 <= _.y2;
    }

    pub fn rounded(): BoundingBox {
        if (_.isEmpty()) return BoundingBox.empty();
        const rx1 = @floor(_.x1);
        const ry1 = @floor(_.y1);
        const rx2 = @ceil(_.x2);
        const ry2 = @ceil(_.y2);
        return BoundingBox{
            x1: rx1,
            y1: ry1,
            x2: rx2,
            y2: ry2,
            w: rx2 - rx1,
            h: ry2 - ry1,
        };
    }
}

/// 2D affine transformation matrix [a c e; b d f; 0 0 1].
pub struct Matrix2D {
    pub a: f64 = 1.0,
    pub b: f64 = 0.0,
    pub c: f64 = 0.0,
    pub d: f64 = 1.0,
    pub e: f64 = 0.0,
    pub f: f64 = 0.0,

    pub static fn identity(): Matrix2D {
        return Matrix2D{};
    }

    pub static fn translation(tx: f64, ty: f64): Matrix2D {
        return Matrix2D{ e: tx, f: ty };
    }

    pub static fn scaling(sx: f64, sy: f64): Matrix2D {
        return Matrix2D{ a: sx, d: sy };
    }

    pub static fn rotation(rad: f64): Matrix2D {
        const cs = @cos(rad);
        const sn = @sin(rad);
        return Matrix2D{ a: cs, b: sn, c: -sn, d: cs };
    }

    pub fn multiply(other: Matrix2D): Matrix2D {
        return Matrix2D{
            a: _.a * other.a + _.c * other.b,
            b: _.b * other.a + _.d * other.b,
            c: _.a * other.c + _.c * other.d,
            d: _.b * other.c + _.d * other.d,
            e: _.a * other.e + _.c * other.f + _.e,
            f: _.b * other.e + _.d * other.f + _.f,
        };
    }

    pub fn apply(p: Point): Point {
        return Point{
            x: _.a * p.x + _.c * p.y + _.e,
            y: _.b * p.x + _.d * p.y + _.f,
        };
    }

    pub fn determinant(): f64 {
        return _.a * _.d - _.b * _.c;
    }

    pub fn invert(): Matrix2D? {
        const det = _.determinant();
        if (absF64(det) <= EPSILON) return null;
        const inv = 1.0 / det;
        return Matrix2D{
            a: _.d * inv,
            b: -_.b * inv,
            c: -_.c * inv,
            d: _.a * inv,
            e: (_.c * _.f - _.d * _.e) * inv,
            f: (_.b * _.e - _.a * _.f) * inv,
        };
    }
}

// ---------------------------------------------------------------------------
// Scalar & Vector Helpers
// ---------------------------------------------------------------------------

pub fn signum(x: f64): f64 {
    if (x > 0.0) return 1.0;
    if (x < 0.0) return -1.0;
    return 0.0;
}

pub fn log2(x: f64): f64 {
    return std.math.log2(x);
}

pub fn sqdist(x1: f64, y1: f64, x2: f64, y2: f64): f64 {
    const dx = x2 - x1;
    const dy = y2 - y1;
    return dx * dx + dy * dy;
}

pub fn dist(x1: f64, y1: f64, x2: f64, y2: f64): f64 {
    return @sqrt(sqdist(x1, y1, x2, y2));
}

pub fn areCoincident(p1: Point, p2: Point): bool {
    return absF64(p1.x - p2.x) <= 1e-6 && absF64(p1.y - p2.y) <= 1e-6;
}

pub fn angleBetween(x1: f64, y1: f64, x2: f64, y2: f64): f64 {
    return std.math.atan2(y2 - y1, x2 - x1);
}

pub fn degToRad(deg: f64): f64 {
    return deg * PI / 180.0;
}

pub fn radToDeg(rad: f64): f64 {
    return rad * 180.0 / PI;
}

pub fn roundTo(val: f64, decimals: u32): f64 {
    const factor = std.math.pow(f64, 10.0, @as(f64, @floatFromInt(decimals)));
    return @round(val * factor) / factor;
}

pub fn allAreFinite(vals: []const f64): bool {
    for (v of vals) {
        if (!isFiniteF64(v)) return false;
    }
    return true;
}

pub fn modelToRenderedPosition(p: Point, zoom: f64, pan: Point): Point {
    return Point{
        x: p.x * zoom + pan.x,
        y: p.y * zoom + pan.y,
    };
}

pub fn renderedToModelPosition(p: Point, zoom: f64, pan: Point): Point {
    const z = if (absF64(zoom) <= EPSILON) 1.0 else zoom;
    return Point{
        x: (p.x - pan.x) / z,
        y: (p.y - pan.y) / z,
    };
}

// ---------------------------------------------------------------------------
// Bounding Box Functions (Cytoscape math.mjs parity)
// ---------------------------------------------------------------------------

pub fn makeBoundingBox(x1: f64, y1: f64, x2: f64, y2: f64): BoundingBox {
    return BoundingBox.fromCoords(x1, y1, x2, y2);
}

pub fn copyBoundingBox(bb: BoundingBox): BoundingBox {
    return bb;
}

pub fn clearBoundingBox(bb: *BoundingBox) {
    bb.* = BoundingBox.empty();
}

pub fn shiftBoundingBox(bb: *BoundingBox, dx: f64, dy: f64) {
    bb.shift(dx, dy);
}

pub fn updateBoundingBoxByPoint(bb: *BoundingBox, x: f64, y: f64) {
    bb.includePoint(x, y);
}

pub fn expandBoundingBox(bb: *BoundingBox, pad: f64) {
    bb.expand(pad);
}

pub fn expandBoundingBoxSides(bb: *BoundingBox, top: f64, right: f64, bottom: f64, left: f64) {
    bb.expandSides(top, right, bottom, left);
}

pub fn inBoundingBox(bb: BoundingBox, x: f64, y: f64): bool {
    return bb.containsPoint(x, y);
}

pub fn pointInBoundingBox(bb: BoundingBox, pt: Point): bool {
    return bb.containsPoint(pt.x, pt.y);
}

pub fn boundingBoxesIntersect(bb1: BoundingBox, bb2: BoundingBox): bool {
    return bb1.intersects(bb2);
}

pub fn boundingBoxInBoundingBox(outer: BoundingBox, inner: BoundingBox): bool {
    return outer.containsBox(inner);
}

pub fn roundBoundingBox(bb: BoundingBox): BoundingBox {
    return bb.rounded();
}

// ---------------------------------------------------------------------------
// Quadratic & Cubic Bezier Curve Math
// ---------------------------------------------------------------------------

/// Evaluate 1D quadratic Bezier at parameter t in [0, 1].
pub fn qbezierAt(p0: f64, p1: f64, p2: f64, t: f64): f64 {
    const mt = 1.0 - t;
    return mt * mt * p0 + 2.0 * mt * t * p1 + t * t * p2;
}

/// Evaluate 2D quadratic Bezier at parameter t in [0, 1].
pub fn qbezierPtAt(p0: Point, p1: Point, p2: Point, t: f64): Point {
    return Point{
        x: qbezierAt(p0.x, p1.x, p2.x, t),
        y: qbezierAt(p0.y, p1.y, p2.y, t),
    };
}

/// Derivative (tangent vector) of 2D quadratic Bezier at t.
pub fn qbezierTangentAt(p0: Point, p1: Point, p2: Point, t: f64): Point {
    const mt = 1.0 - t;
    return Point{
        x: 2.0 * mt * (p1.x - p0.x) + 2.0 * t * (p2.x - p1.x),
        y: 2.0 * mt * (p1.y - p0.y) + 2.0 * t * (p2.y - p1.y),
    };
}

/// Approximate arc length of quadratic Bezier via adaptive Simpson/polyline subdivision.
pub fn qbezierLength(p0: Point, p1: Point, p2: Point, steps: usize): f64 {
    const n = if (steps < 4) @as(usize, 16) else steps;
    let total: f64 = 0.0;
    let prev = p0;
    let i: usize = 1;
    while (i <= n) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        const cur = qbezierPtAt(p0, p1, p2, t);
        total += prev.distTo(cur);
        prev = cur;
        i += 1;
    }
    return total;
}

/// Exact bounding box of a quadratic Bezier curve.
pub fn qbezierBoundingBox(p0: Point, p1: Point, p2: Point): BoundingBox {
    let bb = BoundingBox.empty();
    bb.includePoint(p0.x, p0.y);
    bb.includePoint(p2.x, p2.y);

    const denomX = p0.x - 2.0 * p1.x + p2.x;
    if (absF64(denomX) > EPSILON) {
        const tx = (p0.x - p1.x) / denomX;
        if (tx > 0.0 && tx < 1.0) {
            const pt = qbezierPtAt(p0, p1, p2, tx);
            bb.includePoint(pt.x, pt.y);
        }
    }
    const denomY = p0.y - 2.0 * p1.y + p2.y;
    if (absF64(denomY) > EPSILON) {
        const ty = (p0.y - p1.y) / denomY;
        if (ty > 0.0 && ty < 1.0) {
            const pt = qbezierPtAt(p0, p1, p2, ty);
            bb.includePoint(pt.x, pt.y);
        }
    }
    return bb;
}

/// Evaluate 1D cubic Bezier at parameter t in [0, 1].
pub fn cbezierAt(p0: f64, p1: f64, p2: f64, p3: f64, t: f64): f64 {
    const mt = 1.0 - t;
    const mt2 = mt * mt;
    const t2 = t * t;
    return mt2 * mt * p0 + 3.0 * mt2 * t * p1 + 3.0 * mt * t2 * p2 + t2 * t * p3;
}

/// Evaluate 2D cubic Bezier at parameter t in [0, 1].
pub fn cbezierPtAt(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point {
    return Point{
        x: cbezierAt(p0.x, p1.x, p2.x, p3.x, t),
        y: cbezierAt(p0.y, p1.y, p2.y, p3.y, t),
    };
}

/// Derivative (tangent vector) of 2D cubic Bezier at t.
pub fn cbezierTangentAt(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point {
    const mt = 1.0 - t;
    return Point{
        x: 3.0 * mt * mt * (p1.x - p0.x) + 6.0 * mt * t * (p2.x - p1.x) + 3.0 * t * t * (p3.x - p2.x),
        y: 3.0 * mt * mt * (p1.y - p0.y) + 6.0 * mt * t * (p2.y - p1.y) + 3.0 * t * t * (p3.y - p2.y),
    };
}

/// Approximate arc length of cubic Bezier.
pub fn cbezierLength(p0: Point, p1: Point, p2: Point, p3: Point, steps: usize): f64 {
    const n = if (steps < 4) @as(usize, 24) else steps;
    let total: f64 = 0.0;
    let prev = p0;
    let i: usize = 1;
    while (i <= n) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        const cur = cbezierPtAt(p0, p1, p2, p3, t);
        total += prev.distTo(cur);
        prev = cur;
        i += 1;
    }
    return total;
}

/// Closest point on a line segment AB to point P, returning (closestPoint, t in [0,1], distSq).
pub struct SegmentProjection {
    pub point: Point,
    pub t: f64,
    pub distSq: f64,
}

pub fn projectPointOntoSegment(p: Point, a: Point, b: Point): SegmentProjection {
    const abx = b.x - a.x;
    const aby = b.y - a.y;
    const lenSq = abx * abx + aby * aby;
    if (lenSq <= EPSILON) {
        return SegmentProjection{
            point: a,
            t: 0.0,
            distSq: sqdist(p.x, p.y, a.x, a.y),
        };
    }
    const t = clampF64(((p.x - a.x) * abx + (p.y - a.y) * aby) / lenSq, 0.0, 1.0);
    const proj = Point{ x: a.x + t * abx, y: a.y + t * aby };
    return SegmentProjection{
        point: proj,
        t: t,
        distSq: sqdist(p.x, p.y, proj.x, proj.y),
    };
}

/// Distance from point P to line segment AB.
pub fn distToSegment(p: Point, a: Point, b: Point): f64 {
    return @sqrt(projectPointOntoSegment(p, a, b).distSq);
}

/// Squared distance from point P to quadratic Bezier (sampled + local refinement).
pub fn sqdistToQuadraticBezier(p: Point, p0: Point, p1: Point, p2: Point): f64 {
    const samples: usize = 24;
    let bestT: f64 = 0.0;
    let bestD2: f64 = std.math.inf(f64);
    let i: usize = 0;
    while (i <= samples) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(samples));
        const q = qbezierPtAt(p0, p1, p2, t);
        const d2 = sqdist(p.x, p.y, q.x, q.y);
        if (d2 < bestD2) {
            bestD2 = d2;
            bestT = t;
        }
        i += 1;
    }
    // Ternary refinement around bestT
    let lo = clampF64(bestT - 1.0 / @as(f64, @floatFromInt(samples)), 0.0, 1.0);
    let hi = clampF64(bestT + 1.0 / @as(f64, @floatFromInt(samples)), 0.0, 1.0);
    let iter: usize = 0;
    while (iter < 12) {
        const m1 = lo + (hi - lo) / 3.0;
        const m2 = hi - (hi - lo) / 3.0;
        const d1 = p.sqDistTo(qbezierPtAt(p0, p1, p2, m1));
        const d2 = p.sqDistTo(qbezierPtAt(p0, p1, p2, m2));
        if (d1 < d2) {
            hi = m2;
            if (d1 < bestD2) bestD2 = d1;
        } else {
            lo = m1;
            if (d2 < bestD2) bestD2 = d2;
        }
        iter += 1;
    }
    return bestD2;
}

// ---------------------------------------------------------------------------
// Line / Segment / Ray / Polygon / Ellipse / RoundRect Intersections
// ---------------------------------------------------------------------------

/// Compute intersection point of two finite line segments (x1,y1)-(x2,y2) and (x3,y3)-(x4,y4).
pub fn finiteLinesIntersect(
    x1: f64, y1: f64, x2: f64, y2: f64,
    x3: f64, y3: f64, x4: f64, y4: f64,
    infiniteLines: bool,
): Point? {
    const dx13 = x1 - x3;
    const dy13 = y1 - y3;
    const dx43 = x4 - x3;
    const dy43 = y4 - y3;
    const dx21 = x2 - x1;
    const dy21 = y2 - y1;

    const denom = dy43 * dx21 - dx43 * dy21;
    if (absF64(denom) <= EPSILON) return null;

    const ua = (dx43 * dy13 - dy43 * dx13) / denom;
    const ub = (dx21 * dy13 - dy21 * dx13) / denom;

    if (!infiniteLines) {
        if (ua < -EPSILON || ua > 1.0 + EPSILON || ub < -EPSILON || ub > 1.0 + EPSILON) {
            return null;
        }
    }
    return Point{
        x: x1 + ua * dx21,
        y: y1 + ua * dy21,
    };
}

/// Boolean test whether two finite segments intersect.
pub fn checkSegmentsIntersect(p1: Point, p2: Point, p3: Point, p4: Point): bool {
    return finiteLinesIntersect(p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, p4.x, p4.y, false) != null;
}

/// Intersection of segment (x1,y1)-(x2,y2) with ray starting at (rx,ry) in direction (dx,dy).
pub fn lineToRayIntersection(x1: f64, y1: f64, x2: f64, y2: f64, rx: f64, ry: f64, dx: f64, dy: f64): Point? {
    const sx = x2 - x1;
    const sy = y2 - y1;
    const denom = sx * dy - sy * dx;
    if (absF64(denom) <= EPSILON) return null;
    const t = ((rx - x1) * dy - (ry - y1) * dx) / denom;
    const u = ((rx - x1) * sy - (ry - y1) * sx) / denom;
    if (t >= -EPSILON && t <= 1.0 + EPSILON && u >= -EPSILON) {
        return Point{ x: x1 + t * sx, y: y1 + t * sy };
    }
    return null;
}

/// Ray-casting point-in-polygon test.
pub fn pointInsidePolygonPoints(x: f64, y: f64, pts: []const Point): bool {
    if (pts.len < 3) return false;
    let inside = false;
    let j = pts.len - 1;
    let i: usize = 0;
    while (i < pts.len) {
        const xi = pts[i].x;
        const yi = pts[i].y;
        const xj = pts[j].x;
        const yj = pts[j].y;
        const intersect = ((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi + 1e-30) + xi);
        if (intersect) inside = !inside;
        j = i;
        i += 1;
    }
    return inside;
}

/// Point-in-polygon where polygon is defined in normalized [-1, 1] coordinates scaled by (w, h) around (cx, cy).
pub fn pointInsideNormalizedPolygon(
    x: f64, y: f64,
    normPts: []const Point,
    cx: f64, cy: f64,
    w: f64, h: f64,
    padding: f64,
): bool {
    if (normPts.len < 3) return false;
    const hw = (w * 0.5) + padding;
    const hh = (h * 0.5) + padding;
    if (hw <= EPSILON || hh <= EPSILON) return false;
    const nx = (x - cx) / hw;
    const ny = (y - cy) / hh;
    return pointInsidePolygonPoints(nx, ny, normPts);
}

/// Exact intersection of line from (x, y) to ellipse center (cx, cy) with ellipse of width w, height h and padding.
pub fn intersectLineEllipse(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64): Point {
    const a = w * 0.5 + padding;
    const b = h * 0.5 + padding;
    const dx = x - cx;
    const dy = y - cy;
    if (absF64(dx) <= EPSILON && absF64(dy) <= EPSILON) {
        return Point{ x: cx + a, y: cy };
    }
    const denom = @sqrt((dx * dx) / (a * a) + (dy * dy) / (b * b));
    if (denom <= EPSILON) return Point{ x: cx, y: cy };
    return Point{
        x: cx + dx / denom,
        y: cy + dy / denom,
    };
}

/// Intersection of line from (x, y) to circle center (cx, cy) with circle of radius r.
pub fn intersectLineCircle(x: f64, y: f64, cx: f64, cy: f64, r: f64): Point {
    const dx = x - cx;
    const dy = y - cy;
    const d = @sqrt(dx * dx + dy * dy);
    if (d <= EPSILON) return Point{ x: cx + r, y: cy };
    return Point{
        x: cx + (dx / d) * r,
        y: cy + (dy / d) * r,
    };
}

/// Exact intersection of line from (x, y) to rectangle center (cx, cy) with axis-aligned rectangle (w, h, padding).
pub fn intersectLineRectangle(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64): Point {
    const hw = w * 0.5 + padding;
    const hh = h * 0.5 + padding;
    const dx = x - cx;
    const dy = y - cy;
    if (absF64(dx) <= EPSILON && absF64(dy) <= EPSILON) {
        return Point{ x: cx + hw, y: cy };
    }
    const sx = if (absF64(dx) > EPSILON) hw / absF64(dx) else std.math.inf(f64);
    const sy = if (absF64(dy) > EPSILON) hh / absF64(dy) else std.math.inf(f64);
    const t = @min(sx, sy);
    return Point{
        x: cx + dx * t,
        y: cy + dy * t,
    };
}

/// Intersection of line from (x, y) to center (cx, cy) with rounded rectangle of corner radius r.
pub fn intersectLineRoundRectangle(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, rIn: f64, padding: f64): Point {
    const hw = w * 0.5 + padding;
    const hh = h * 0.5 + padding;
    const r = clampF64(rIn, 0.0, @min(hw, hh));
    const rectHit = intersectLineRectangle(x, y, cx, cy, w, h, padding);
    if (r <= EPSILON) return rectHit;

    const innerHw = hw - r;
    const innerHh = hh - r;
    const rx = rectHit.x - cx;
    const ry = rectHit.y - cy;

    // If hit falls on straight edge region, return directly
    if (absF64(rx) <= innerHw || absF64(ry) <= innerHh) {
        return rectHit;
    }

    // Otherwise intersect ray from (cx, cy) toward (x, y) with the corner circle
    const cornerCx = cx + (if (rx >= 0.0) innerHw else -innerHw);
    const cornerCy = cy + (if (ry >= 0.0) innerHh else -innerHh);

    const dx = x - cx;
    const dy = y - cy;
    const fx = cx - cornerCx;
    const fy = cy - cornerCy;
    const qa = dx * dx + dy * dy;
    const qb = 2.0 * (fx * dx + fy * dy);
    const qc = fx * fx + fy * fy - r * r;
    const disc = qb * qb - 4.0 * qa * qc;
    if (disc < 0.0 || qa <= EPSILON) return rectHit;

    const sqrtDisc = @sqrt(disc);
    const t1 = (-qb + sqrtDisc) / (2.0 * qa);
    const t2 = (-qb - sqrtDisc) / (2.0 * qa);
    const t = @max(t1, t2);
    if (t > 0.0) {
        return Point{ x: cx + dx * t, y: cy + dy * t };
    }
    return rectHit;
}

/// Closest intersection of ray from (cx, cy) toward (x, y) with polygon boundary.
pub fn intersectLinePolygon(x: f64, y: f64, cx: f64, cy: f64, pts: []const Point): Point {
    if (pts.len < 3) return Point{ x: cx, y: cy };
    const dx = x - cx;
    const dy = y - cy;
    if (absF64(dx) <= EPSILON && absF64(dy) <= EPSILON) return pts[0];

    let bestPt = Point{ x: cx, y: cy };
    let bestDistSq: f64 = -1.0;
    let i: usize = 0;
    while (i < pts.len) {
        const a = pts[i];
        const b = pts[(i + 1) % pts.len];
        if (hit := lineToRayIntersection(a.x, a.y, b.x, b.y, cx, cy, dx, dy)) {
            const d2 = sqdist(cx, cy, hit.x, hit.y);
            if (bestDistSq < 0.0 || d2 > bestDistSq) {
                bestDistSq = d2;
                bestPt = hit;
            }
        }
        i += 1;
    }
    return bestPt;
}

/// Intersect line from (x, y) to center (cx, cy) with a normalized polygon scaled by (w, h, padding).
pub fn intersectLineNormalizedPolygon(
    x: f64, y: f64,
    cx: f64, cy: f64,
    w: f64, h: f64,
    normPts: []const Point,
    padding: f64,
): Point {
    const hw = w * 0.5 + padding;
    const hh = h * 0.5 + padding;
    const dx = x - cx;
    const dy = y - cy;
    if (normPts.len < 3 || (absF64(dx) <= EPSILON && absF64(dy) <= EPSILON)) {
        return Point{ x: cx, y: cy };
    }

    let bestPt = Point{ x: cx, y: cy };
    let bestDistSq: f64 = -1.0;
    let i: usize = 0;
    while (i < normPts.len) {
        const na = normPts[i];
        const nb = normPts[(i + 1) % normPts.len];
        const ax = cx + na.x * hw;
        const ay = cy + na.y * hh;
        const bx = cx + nb.x * hw;
        const by = cy + nb.y * hh;
        if (hit := lineToRayIntersection(ax, ay, bx, by, cx, cy, dx, dy)) {
            const d2 = sqdist(cx, cy, hit.x, hit.y);
            if (bestDistSq < 0.0 || d2 > bestDistSq) {
                bestDistSq = d2;
                bestPt = hit;
            }
        }
        i += 1;
    }
    return bestPt;
}

/// Expand a convex/simple polygon outward by `pad` along vertex normals (Cytoscape `expandPolygon`).
pub fn expandPolygon(allocator: std.mem.Allocator, pts: []const Point, pad: f64): ![]Point {
    let out = try allocator.alloc(Point, pts.len);
    if (pts.len < 3 || absF64(pad) <= EPSILON) {
        @memcpy(out, pts);
        return out;
    }
    let cx: f64 = 0.0;
    let cy: f64 = 0.0;
    for (p of pts) {
        cx += p.x;
        cy += p.y;
    }
    cx /= @as(f64, @floatFromInt(pts.len));
    cy /= @as(f64, @floatFromInt(pts.len));

    let i: usize = 0;
    while (i < pts.len) {
        const p = pts[i];
        const dx = p.x - cx;
        const dy = p.y - cy;
        const d = @sqrt(dx * dx + dy * dy);
        if (d > EPSILON) {
            out[i] = Point{ x: p.x + (dx / d) * pad, y: p.y + (dy / d) * pad };
        } else {
            out[i] = p;
        }
        i += 1;
    }
    return out;
}

/// Compute 2D Convex Hull using Andrew's Monotone Chain algorithm (O(n log n)).
pub fn convexHull(allocator: std.mem.Allocator, input: []const Point): ![]Point {
    if (input.len <= 1) {
        return try allocator.dupe(Point, input);
    }
    let pts = try allocator.dupe(Point, input);
    defer allocator.free(pts);

    // Insertion sort by (x, y)
    let i: usize = 1;
    while (i < pts.len) {
        const cur = pts[i];
        let j = i;
        while (j > 0 && (pts[j - 1].x > cur.x || (pts[j - 1].x == cur.x && pts[j - 1].y > cur.y))) {
            pts[j] = pts[j - 1];
            j -= 1;
        }
        pts[j] = cur;
        i += 1;
    }

    let lower = std.ArrayListUnmanaged(Point).empty;
    defer lower.deinit(allocator);
    for (p of pts) {
        while (lower.items.len >= 2) {
            const o = lower.items[lower.items.len - 2];
            const a = lower.items[lower.items.len - 1];
            const crossVal = (a.x - o.x) * (p.y - o.y) - (a.y - o.y) * (p.x - o.x);
            if (crossVal <= 0.0) {
                * = lower.pop();
            } else {
                break;
            }
        }
        try lower.append(allocator, p);
    }

    let upper = std.ArrayListUnmanaged(Point).empty;
    defer upper.deinit(allocator);
    let idx: usize = pts.len;
    while (idx > 0) {
        idx -= 1;
        const p = pts[idx];
        while (upper.items.len >= 2) {
            const o = upper.items[upper.items.len - 2];
            const a = upper.items[upper.items.len - 1];
            const crossVal = (a.x - o.x) * (p.y - o.y) - (a.y - o.y) * (p.x - o.x);
            if (crossVal <= 0.0) {
                * = upper.pop();
            } else {
                break;
            }
        }
        try upper.append(allocator, p);
    }

    if (lower.items.len > 0) * = lower.pop();
    if (upper.items.len > 0) * = upper.pop();

    let hull = std.ArrayListUnmanaged(Point).empty;
    errdefer hull.deinit(allocator);
    try hull.appendSlice(allocator, lower.items);
    try hull.appendSlice(allocator, upper.items);
    return try hull.toOwnedSlice(allocator);
}

/// Polygon signed area (shoelace formula). Positive for CCW, negative for CW.
pub fn polygonSignedArea(pts: []const Point): f64 {
    if (pts.len < 3) return 0.0;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < pts.len) {
        const a = pts[i];
        const b = pts[(i + 1) % pts.len];
        sum += a.x * b.y - b.x * a.y;
        i += 1;
    }
    return sum * 0.5;
}

/// Polygon centroid.
pub fn polygonCentroid(pts: []const Point): Point {
    if (pts.len == 0) return Point.zero();
    if (pts.len < 3) {
        let sx: f64 = 0.0;
        let sy: f64 = 0.0;
        for (p of pts) {
            sx += p.x;
            sy += p.y;
        }
        const n = @as(f64, @floatFromInt(pts.len));
        return Point{ x: sx / n, y: sy / n };
    }
    let area6: f64 = 0.0;
    let cx: f64 = 0.0;
    let cy: f64 = 0.0;
    let i: usize = 0;
    while (i < pts.len) {
        const a = pts[i];
        const b = pts[(i + 1) % pts.len];
        const cross = a.x * b.y - b.x * a.y;
        area6 += cross;
        cx += (a.x + b.x) * cross;
        cy += (a.y + b.y) * cross;
        i += 1;
    }
    if (absF64(area6) <= EPSILON) return pts[0];
    const inv = 1.0 / (3.0 * area6);
    return Point{ x: cx * inv, y: cy * inv };
}

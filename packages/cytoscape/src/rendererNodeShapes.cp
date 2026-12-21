// Cytoscape Node Shapes: all 25 built-in node shapes with polygon generation, hit testing, line intersection, and SVG path emission
// Faithfully ported from cytoscape/src/extensions/renderer/base/node-shapes.mjs & canvas/node-shapes.mjs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Point, BoundingBox, PI, TWO_PI, EPSILON,
    pointInsideNormalizedPolygon, intersectLineEllipse, intersectLineRectangle,
    intersectLineRoundRectangle, intersectLineNormalizedPolygon,
} from "./math.cp";
import { eqlIgnoreCase, absF64, clampF64 } from "./util.cp";

pub enum NodeShapeKind {
    Ellipse,
    Triangle,
    RoundTriangle,
    Rectangle,
    RoundRectangle,
    BottomRoundRectangle,
    CutRectangle,
    Barrel,
    Rhomboid,
    Diamond,
    RoundDiamond,
    Pentagon,
    RoundPentagon,
    Hexagon,
    RoundHexagon,
    ConcaveHexagon,
    Heptagon,
    RoundHeptagon,
    Octagon,
    RoundOctagon,
    Star,
    Tag,
    RoundTag,
    Vee,
    Polygon,
}

pub fn parseNodeShapeKind(name: []const u8): NodeShapeKind {
    if (eqlIgnoreCase(name, "ellipse")) return NodeShapeKind.Ellipse;
    if (eqlIgnoreCase(name, "triangle")) return NodeShapeKind.Triangle;
    if (eqlIgnoreCase(name, "round-triangle")) return NodeShapeKind.RoundTriangle;
    if (eqlIgnoreCase(name, "rectangle") || eqlIgnoreCase(name, "rect")) return NodeShapeKind.Rectangle;
    if (eqlIgnoreCase(name, "round-rectangle") || eqlIgnoreCase(name, "roundrectangle")) return NodeShapeKind.RoundRectangle;
    if (eqlIgnoreCase(name, "bottom-round-rectangle")) return NodeShapeKind.BottomRoundRectangle;
    if (eqlIgnoreCase(name, "cut-rectangle")) return NodeShapeKind.CutRectangle;
    if (eqlIgnoreCase(name, "barrel")) return NodeShapeKind.Barrel;
    if (eqlIgnoreCase(name, "rhomboid")) return NodeShapeKind.Rhomboid;
    if (eqlIgnoreCase(name, "diamond")) return NodeShapeKind.Diamond;
    if (eqlIgnoreCase(name, "round-diamond")) return NodeShapeKind.RoundDiamond;
    if (eqlIgnoreCase(name, "pentagon")) return NodeShapeKind.Pentagon;
    if (eqlIgnoreCase(name, "round-pentagon")) return NodeShapeKind.RoundPentagon;
    if (eqlIgnoreCase(name, "hexagon")) return NodeShapeKind.Hexagon;
    if (eqlIgnoreCase(name, "round-hexagon")) return NodeShapeKind.RoundHexagon;
    if (eqlIgnoreCase(name, "concave-hexagon")) return NodeShapeKind.ConcaveHexagon;
    if (eqlIgnoreCase(name, "heptagon")) return NodeShapeKind.Heptagon;
    if (eqlIgnoreCase(name, "round-heptagon")) return NodeShapeKind.RoundHeptagon;
    if (eqlIgnoreCase(name, "octagon")) return NodeShapeKind.Octagon;
    if (eqlIgnoreCase(name, "round-octagon")) return NodeShapeKind.RoundOctagon;
    if (eqlIgnoreCase(name, "star")) return NodeShapeKind.Star;
    if (eqlIgnoreCase(name, "tag")) return NodeShapeKind.Tag;
    if (eqlIgnoreCase(name, "round-tag")) return NodeShapeKind.RoundTag;
    if (eqlIgnoreCase(name, "vee")) return NodeShapeKind.Vee;
    if (eqlIgnoreCase(name, "polygon")) return NodeShapeKind.Polygon;
    return NodeShapeKind.Ellipse;
}

pub fn nodeShapeName(kind: NodeShapeKind): []const u8 {
    switch (kind) {
        NodeShapeKind.Ellipse => return "ellipse",
        NodeShapeKind.Triangle => return "triangle",
        NodeShapeKind.RoundTriangle => return "round-triangle",
        NodeShapeKind.Rectangle => return "rectangle",
        NodeShapeKind.RoundRectangle => return "round-rectangle",
        NodeShapeKind.BottomRoundRectangle => return "bottom-round-rectangle",
        NodeShapeKind.CutRectangle => return "cut-rectangle",
        NodeShapeKind.Barrel => return "barrel",
        NodeShapeKind.Rhomboid => return "rhomboid",
        NodeShapeKind.Diamond => return "diamond",
        NodeShapeKind.RoundDiamond => return "round-diamond",
        NodeShapeKind.Pentagon => return "pentagon",
        NodeShapeKind.RoundPentagon => return "round-pentagon",
        NodeShapeKind.Hexagon => return "hexagon",
        NodeShapeKind.RoundHexagon => return "round-hexagon",
        NodeShapeKind.ConcaveHexagon => return "concave-hexagon",
        NodeShapeKind.Heptagon => return "heptagon",
        NodeShapeKind.RoundHeptagon => return "round-heptagon",
        NodeShapeKind.Octagon => return "octagon",
        NodeShapeKind.RoundOctagon => return "round-octagon",
        NodeShapeKind.Star => return "star",
        NodeShapeKind.Tag => return "tag",
        NodeShapeKind.RoundTag => return "round-tag",
        NodeShapeKind.Vee => return "vee",
        NodeShapeKind.Polygon => return "polygon",
    }
}

/// Generate normalized [-1, 1] vertices for a regular N-gon starting at `startAngle`.
pub fn generateRegularPolygon(allocator: std.mem.Allocator, sides: usize, startAngle: f64): ![]Point {
    let pts = try unsafe { allocator.alloc(Point, sides) };
    const step = TWO_PI / @as(f64, @floatFromInt(sides));
    let i: usize = 0;
    while (i < sides) {
        const theta = startAngle + @as(f64, @floatFromInt(i)) * step;
        pts[i] = Point{ x: @cos(theta), y: @sin(theta) };
        i += 1;
    }
    return pts;
}

/// Return normalized [-1, 1] polygon vertices for any polygonal Cytoscape node shape.
pub fn getShapeNormalizedPolygon(allocator: std.mem.Allocator, kind: NodeShapeKind): ![]Point {
    switch (kind) {
        NodeShapeKind.Triangle, NodeShapeKind.RoundTriangle => {
            let pts = try unsafe { allocator.alloc(Point, 3) };
            pts[0] = Point{ x: 0.0, y: -1.0 };
            pts[1] = Point{ x: 1.0, y: 1.0 };
            pts[2] = Point{ x: -1.0, y: 1.0 };
            return pts;
        },
        NodeShapeKind.Rectangle, NodeShapeKind.RoundRectangle, NodeShapeKind.BottomRoundRectangle, NodeShapeKind.Barrel => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -1.0, y: -1.0 };
            pts[1] = Point{ x: 1.0, y: -1.0 };
            pts[2] = Point{ x: 1.0, y: 1.0 };
            pts[3] = Point{ x: -1.0, y: 1.0 };
            return pts;
        },
        NodeShapeKind.CutRectangle => {
            let pts = try unsafe { allocator.alloc(Point, 8) };
            const c: f64 = 0.75;
            pts[0] = Point{ x: -c, y: -1.0 };
            pts[1] = Point{ x: c, y: -1.0 };
            pts[2] = Point{ x: 1.0, y: -c };
            pts[3] = Point{ x: 1.0, y: c };
            pts[4] = Point{ x: c, y: 1.0 };
            pts[5] = Point{ x: -c, y: 1.0 };
            pts[6] = Point{ x: -1.0, y: c };
            pts[7] = Point{ x: -1.0, y: -c };
            return pts;
        },
        NodeShapeKind.Rhomboid => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.33, y: -1.0 };
            pts[1] = Point{ x: 1.0, y: -1.0 };
            pts[2] = Point{ x: 0.33, y: 1.0 };
            pts[3] = Point{ x: -1.0, y: 1.0 };
            return pts;
        },
        NodeShapeKind.Diamond, NodeShapeKind.RoundDiamond => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: 0.0, y: -1.0 };
            pts[1] = Point{ x: 1.0, y: 0.0 };
            pts[2] = Point{ x: 0.0, y: 1.0 };
            pts[3] = Point{ x: -1.0, y: 0.0 };
            return pts;
        },
        NodeShapeKind.Pentagon, NodeShapeKind.RoundPentagon => {
            return try generateRegularPolygon(allocator, 5, -PI * 0.5);
        },
        NodeShapeKind.Hexagon, NodeShapeKind.RoundHexagon => {
            return try generateRegularPolygon(allocator, 6, 0.0);
        },
        NodeShapeKind.ConcaveHexagon => {
            let pts = try unsafe { allocator.alloc(Point, 6) };
            pts[0] = Point{ x: -1.0, y: -0.95 };
            pts[1] = Point{ x: 1.0, y: -0.95 };
            pts[2] = Point{ x: 0.75, y: 0.0 };
            pts[3] = Point{ x: 1.0, y: 0.95 };
            pts[4] = Point{ x: -1.0, y: 0.95 };
            pts[5] = Point{ x: -0.75, y: 0.0 };
            return pts;
        },
        NodeShapeKind.Heptagon, NodeShapeKind.RoundHeptagon => {
            return try generateRegularPolygon(allocator, 7, -PI * 0.5);
        },
        NodeShapeKind.Octagon, NodeShapeKind.RoundOctagon => {
            return try generateRegularPolygon(allocator, 8, PI / 8.0);
        },
        NodeShapeKind.Star => {
            // 5-pointed star (10 alternating outer/inner vertices)
            let pts = try unsafe { allocator.alloc(Point, 10) };
            const innerR: f64 = 0.42;
            let i: usize = 0;
            while (i < 10) {
                const theta = -PI * 0.5 + @as(f64, @floatFromInt(i)) * (TWO_PI / 10.0);
                const r = if (i % 2 == 0) 1.0 else innerR;
                pts[i] = Point{ x: r * @cos(theta), y: r * @sin(theta) };
                i += 1;
            }
            return pts;
        },
        NodeShapeKind.Tag, NodeShapeKind.RoundTag => {
            let pts = try unsafe { allocator.alloc(Point, 5) };
            pts[0] = Point{ x: -1.0, y: -1.0 };
            pts[1] = Point{ x: 0.25, y: -1.0 };
            pts[2] = Point{ x: 1.0, y: 0.0 };
            pts[3] = Point{ x: 0.25, y: 1.0 };
            pts[4] = Point{ x: -1.0, y: 1.0 };
            return pts;
        },
        NodeShapeKind.Vee => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -1.0, y: -1.0 };
            pts[1] = Point{ x: 0.0, y: -0.33 };
            pts[2] = Point{ x: 1.0, y: -1.0 };
            pts[3] = Point{ x: 0.0, y: 1.0 };
            return pts;
        },
        else => {
            return try generateRegularPolygon(allocator, 16, 0.0);
        },
    }
}

/// Default corner radius for rounded shapes matching Cytoscape `getRoundRectangleRadius(w, h)`.
pub fn getRoundRectangleRadius(w: f64, h: f64): f64 {
    return @min(w / 4.0, h / 4.0, 8.0);
}

/// Test whether model point `(x, y)` lies inside a node shape centered at `(cx, cy)` with `(w, h, padding)`.
pub fn checkPointInNodeShape(
    allocator: std.mem.Allocator,
    kind: NodeShapeKind,
    x: f64, y: f64,
    cx: f64, cy: f64,
    w: f64, h: f64,
    padding: f64,
    cornerRadius: f64,
): !bool {
    const hw = w * 0.5 + padding;
    const hh = h * 0.5 + padding;
    if (hw <= EPSILON || hh <= EPSILON) return false;

    // Fast AABB reject
    if (absF64(x - cx) > hw || absF64(y - cy) > hh) return false;

    switch (kind) {
        NodeShapeKind.Ellipse => {
            const nx = (x - cx) / hw;
            const ny = (y - cy) / hh;
            return (nx * nx + ny * ny) <= 1.0;
        },
        NodeShapeKind.Rectangle => {
            return true;
        },
        NodeShapeKind.RoundRectangle => {
            const r = if (cornerRadius >= 0.0) clampF64(cornerRadius, 0.0, @min(hw, hh)) else getRoundRectangleRadius(w, h);
            const dx = absF64(x - cx);
            const dy = absF64(y - cy);
            if (dx <= hw - r || dy <= hh - r) return true;
            const cxDist = dx - (hw - r);
            const cyDist = dy - (hh - r);
            return (cxDist * cxDist + cyDist * cyDist) <= r * r;
        },
        else => {
            const poly = try getShapeNormalizedPolygon(allocator, kind);
            defer { unsafe { allocator.free(poly); } }
            return pointInsideNormalizedPolygon(x, y, poly, cx, cy, w, h, padding);
        },
    }
}

/// Compute exact boundary intersection point of a ray from `(cx, cy)` toward `(x, y)` with the node shape.
pub fn intersectLineNodeShape(
    allocator: std.mem.Allocator,
    kind: NodeShapeKind,
    x: f64, y: f64,
    cx: f64, cy: f64,
    w: f64, h: f64,
    padding: f64,
    cornerRadius: f64,
): !Point {
    switch (kind) {
        NodeShapeKind.Ellipse => {
            return intersectLineEllipse(x, y, cx, cy, w, h, padding);
        },
        NodeShapeKind.Rectangle => {
            return intersectLineRectangle(x, y, cx, cy, w, h, padding);
        },
        NodeShapeKind.RoundRectangle => {
            const r = if (cornerRadius >= 0.0) cornerRadius else getRoundRectangleRadius(w, h);
            return intersectLineRoundRectangle(x, y, cx, cy, w, h, r, padding);
        },
        else => {
            const poly = try getShapeNormalizedPolygon(allocator, kind);
            defer { unsafe { allocator.free(poly); } }
            return intersectLineNormalizedPolygon(x, y, cx, cy, w, h, poly, padding);
        },
    }
}

/// Generate an SVG path `d` attribute string for the given node shape at `(cx, cy, w, h)`.
pub fn nodeShapeSvgPath(
    allocator: std.mem.Allocator,
    kind: NodeShapeKind,
    cx: f64, cy: f64,
    w: f64, h: f64,
    cornerRadius: f64,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    const hw = w * 0.5;
    const hh = h * 0.5;

    if (kind == NodeShapeKind.Ellipse) {
        const s = try std.fmt.allocPrint(
            allocator,
            "M {d:.2} {d:.2} A {d:.2} {d:.2} 0 1 0 {d:.2} {d:.2} A {d:.2} {d:.2} 0 1 0 {d:.2} {d:.2} Z",
            .{ cx - hw, cy, hw, hh, cx + hw, cy, hw, hh, cx - hw, cy },
        );
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(s);
        return try out.toOwnedSlice();
    }

    if (kind == NodeShapeKind.RoundRectangle) {
        const r = if (cornerRadius >= 0.0) clampF64(cornerRadius, 0.0, @min(hw, hh)) else getRoundRectangleRadius(w, h);
        const x1 = cx - hw;
        const y1 = cy - hh;
        const x2 = cx + hw;
        const y2 = cy + hh;
        const s = try std.fmt.allocPrint(
            allocator,
            "M {d:.2} {d:.2} H {d:.2} Q {d:.2} {d:.2} {d:.2} {d:.2} V {d:.2} Q {d:.2} {d:.2} {d:.2} {d:.2} H {d:.2} Q {d:.2} {d:.2} {d:.2} {d:.2} V {d:.2} Q {d:.2} {d:.2} {d:.2} {d:.2} Z",
            .{
                x1 + r, y1,
                x2 - r,
                x2, y1, x2, y1 + r,
                y2 - r,
                x2, y2, x2 - r, y2,
                x1 + r,
                x1, y2, x1, y2 - r,
                y1 + r,
                x1, y1, x1 + r, y1,
            },
        );
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(s);
        return try out.toOwnedSlice();
    }

    const poly = try getShapeNormalizedPolygon(allocator, kind);
    defer { unsafe { allocator.free(poly); } }

    let i: usize = 0;
    while (i < poly.len) {
        const px = cx + poly[i].x * hw;
        const py = cy + poly[i].y * hh;
        const cmd = if (i == 0) "M" else "L";
        const seg = try std.fmt.allocPrint(allocator, "{s} {d:.2} {d:.2} ", .{ cmd, px, py });
        defer { unsafe { allocator.free(seg); } }
        try out.appendSlice(seg);
        i += 1;
    }
    try out.appendByte('Z');
    return try out.toOwnedSlice();
}

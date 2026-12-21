// Cytoscape Edge Arrow Shapes: all 12 built-in arrow shapes, geometry transforms, gap calculation, and SVG path generation
// Ported from cytoscape/src/extensions/renderer/base/arrow-shapes.mjs & canvas/arrow-shapes.mjs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Point, PI, pointInsidePolygonPoints } from "./math.cp";
import { eqlIgnoreCase } from "./util.cp";

pub enum ArrowShapeKind {
    None,
    Triangle,
    TriangleTee,
    CircleTriangle,
    TriangleCross,
    TriangleBackcurve,
    Vee,
    Tee,
    Square,
    Circle,
    Diamond,
    Chevron,
}

pub fn parseArrowShapeKind(name: []const u8): ArrowShapeKind {
    if (eqlIgnoreCase(name, "triangle")) return ArrowShapeKind.Triangle;
    if (eqlIgnoreCase(name, "triangle-tee")) return ArrowShapeKind.TriangleTee;
    if (eqlIgnoreCase(name, "circle-triangle")) return ArrowShapeKind.CircleTriangle;
    if (eqlIgnoreCase(name, "triangle-cross")) return ArrowShapeKind.TriangleCross;
    if (eqlIgnoreCase(name, "triangle-backcurve")) return ArrowShapeKind.TriangleBackcurve;
    if (eqlIgnoreCase(name, "vee")) return ArrowShapeKind.Vee;
    if (eqlIgnoreCase(name, "tee")) return ArrowShapeKind.Tee;
    if (eqlIgnoreCase(name, "square")) return ArrowShapeKind.Square;
    if (eqlIgnoreCase(name, "circle")) return ArrowShapeKind.Circle;
    if (eqlIgnoreCase(name, "diamond")) return ArrowShapeKind.Diamond;
    if (eqlIgnoreCase(name, "chevron")) return ArrowShapeKind.Chevron;
    return ArrowShapeKind.None;
}

/// Base arrow size scaling matching Cytoscape `getArrowWidth(edgeWidth, scale)`.
pub fn getArrowWidth(edgeWidth: f64, scale: f64): f64 {
    return @max(std.math.pow(f64, edgeWidth * 13.37, 0.9), 29.0) * 0.25 * scale;
}

/// Gap spacing between edge line end and arrow tip so the line doesn't poke through the arrow.
pub fn arrowGapFactor(kind: ArrowShapeKind): f64 {
    switch (kind) {
        ArrowShapeKind.None => return 0.0,
        ArrowShapeKind.Triangle, ArrowShapeKind.TriangleTee, ArrowShapeKind.TriangleCross, ArrowShapeKind.CircleTriangle => return 0.25,
        ArrowShapeKind.TriangleBackcurve => return 0.22,
        ArrowShapeKind.Vee, ArrowShapeKind.Chevron => return 0.15,
        ArrowShapeKind.Tee => return 0.12,
        ArrowShapeKind.Square => return 0.25,
        ArrowShapeKind.Circle => return 0.25,
        ArrowShapeKind.Diamond => return 0.35,
    }
}

/// Return canonical unrotated arrow polygon vertices (tip at (0, 0), pointing along +Y toward 0, base at negative Y).
pub fn arrowCanonicalPolygon(allocator: std.mem.Allocator, kind: ArrowShapeKind): ![]Point {
    switch (kind) {
        ArrowShapeKind.Triangle, ArrowShapeKind.TriangleTee, ArrowShapeKind.TriangleCross, ArrowShapeKind.CircleTriangle => {
            let pts = try unsafe { allocator.alloc(Point, 3) };
            pts[0] = Point{ x: -0.15, y: -0.3 };
            pts[1] = Point{ x: 0.0, y: 0.0 };
            pts[2] = Point{ x: 0.15, y: -0.3 };
            return pts;
        },
        ArrowShapeKind.TriangleBackcurve => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.15, y: -0.3 };
            pts[1] = Point{ x: 0.0, y: 0.0 };
            pts[2] = Point{ x: 0.15, y: -0.3 };
            pts[3] = Point{ x: 0.0, y: -0.2 };
            return pts;
        },
        ArrowShapeKind.Vee => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.15, y: -0.3 };
            pts[1] = Point{ x: 0.0, y: 0.0 };
            pts[2] = Point{ x: 0.15, y: -0.3 };
            pts[3] = Point{ x: 0.0, y: -0.15 };
            return pts;
        },
        ArrowShapeKind.Tee => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.15, y: 0.0 };
            pts[1] = Point{ x: 0.15, y: 0.0 };
            pts[2] = Point{ x: 0.15, y: -0.06 };
            pts[3] = Point{ x: -0.15, y: -0.06 };
            return pts;
        },
        ArrowShapeKind.Square => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.15, y: 0.0 };
            pts[1] = Point{ x: 0.15, y: 0.0 };
            pts[2] = Point{ x: 0.15, y: -0.3 };
            pts[3] = Point{ x: -0.15, y: -0.3 };
            return pts;
        },
        ArrowShapeKind.Diamond => {
            let pts = try unsafe { allocator.alloc(Point, 4) };
            pts[0] = Point{ x: -0.15, y: -0.15 };
            pts[1] = Point{ x: 0.0, y: -0.3 };
            pts[2] = Point{ x: 0.15, y: -0.15 };
            pts[3] = Point{ x: 0.0, y: 0.0 };
            return pts;
        },
        ArrowShapeKind.Chevron => {
            let pts = try unsafe { allocator.alloc(Point, 6) };
            pts[0] = Point{ x: 0.0, y: 0.0 };
            pts[1] = Point{ x: -0.15, y: -0.15 };
            pts[2] = Point{ x: -0.1, y: -0.2 };
            pts[3] = Point{ x: 0.0, y: -0.1 };
            pts[4] = Point{ x: 0.1, y: -0.2 };
            pts[5] = Point{ x: 0.15, y: -0.15 };
            return pts;
        },
        ArrowShapeKind.Circle => {
            // 12-gon approximation centered at (0, -0.15) with radius 0.15
            let pts = try unsafe { allocator.alloc(Point, 12) };
            let i: usize = 0;
            while (i < 12) {
                const theta = @as(f64, @floatFromInt(i)) * (2.0 * PI / 12.0);
                pts[i] = Point{
                    x: 0.15 * @cos(theta),
                    y: -0.15 + 0.15 * @sin(theta),
                };
                i += 1;
            }
            return pts;
        },
        ArrowShapeKind.None => {
            return try unsafe { allocator.alloc(Point, 0) };
        },
    }
}

/// Transform canonical arrow vertices to world coordinates at tip `(tx, ty)`, pointing along `angleRad`, scaled by `size`.
pub fn transformArrowPolygon(
    allocator: std.mem.Allocator,
    kind: ArrowShapeKind,
    tip: Point,
    angleRad: f64,
    size: f64,
): ![]Point {
    const canon = try arrowCanonicalPolygon(allocator, kind);
    defer { unsafe { allocator.free(canon); } }

    let out = try unsafe { allocator.alloc(Point, canon.len) };
    // Rotate so canonical +Y aligns with `angleRad`
    const rot = angleRad - PI * 0.5;
    const cs = @cos(rot);
    const sn = @sin(rot);
    let i: usize = 0;
    while (i < canon.len) {
        const sx = canon[i].x * size;
        const sy = canon[i].y * size;
        out[i] = Point{
            x: tip.x + sx * cs - sy * sn,
            y: tip.y + sx * sn + sy * cs,
        };
        i += 1;
    }
    return out;
}

/// Hit test whether point `p` collides with the rendered arrow polygon.
pub fn collideArrowShape(
    allocator: std.mem.Allocator,
    kind: ArrowShapeKind,
    p: Point,
    tip: Point,
    angleRad: f64,
    size: f64,
): !bool {
    if (kind == ArrowShapeKind.None) return false;
    const poly = try transformArrowPolygon(allocator, kind, tip, angleRad, size);
    defer { unsafe { allocator.free(poly); } }
    return pointInsidePolygonPoints(p.x, p.y, poly);
}

/// Emit SVG path `d` attribute for an arrow at `tip` with `angleRad` and `size`.
pub fn arrowSvgPath(
    allocator: std.mem.Allocator,
    kind: ArrowShapeKind,
    tip: Point,
    angleRad: f64,
    size: f64,
): ![]u8 {
    if (kind == ArrowShapeKind.None) return try unsafe { allocator.dupe(u8, "") };
    const poly = try transformArrowPolygon(allocator, kind, tip, angleRad, size);
    defer { unsafe { allocator.free(poly); } }

    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < poly.len) {
        const cmd = if (i == 0) "M" else "L";
        const seg = try std.fmt.allocPrint(allocator, "{s} {d:.2} {d:.2} ", .{ cmd, poly[i].x, poly[i].y });
        defer { unsafe { allocator.free(seg); } }
        try out.appendSlice(seg);
        i += 1;
    }
    try out.appendByte('Z');
    return try out.toOwnedSlice();
}

// Cytoscape Retained Vector Path2D Builder:
// MoveTo, LineTo, QuadTo, CubicTo, Arc, RoundRect, Affine Transform, Flattening, BoundingBox, and SVG `d` Export
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { Point, BoundingBox, Matrix2D, qbezierPtAt, cbezierPtAt, TWO_PI } from "./math.cp";

pub enum PathCmdKind {
    MoveTo,
    LineTo,
    QuadTo,
    CubicTo,
    Close,
}

pub struct PathCmd {
    pub kind: PathCmdKind,
    pub p1: Point = Point.zero(),
    pub p2: Point = Point.zero(),
    pub p3: Point = Point.zero(),
}

pub struct Path2D {
    pub commands: ManagedVec<PathCmd> = ManagedVec<PathCmd>.init(std.heap.page_allocator),

    pub static fn init(): Path2D {
        return Path2D{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.commands.deinit();
    }

    pub fn clear(*_) {
        _.commands.clearRetainingCapacity();
    }

    pub fn moveTo(*_, allocator: std.mem.Allocator, x: f64, y: f64): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) _.commands.alloc = allocator;
        try _.commands.push(PathCmd{ kind: PathCmdKind.MoveTo, p1: Point{ x: x, y: y } });
    }

    pub fn lineTo(*_, allocator: std.mem.Allocator, x: f64, y: f64): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) _.commands.alloc = allocator;
        try _.commands.push(PathCmd{ kind: PathCmdKind.LineTo, p1: Point{ x: x, y: y } });
    }

    pub fn quadTo(*_, allocator: std.mem.Allocator, cx: f64, cy: f64, x: f64, y: f64): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) _.commands.alloc = allocator;
        try _.commands.push(PathCmd{
            kind: PathCmdKind.QuadTo,
            p1: Point{ x: cx, y: cy },
            p2: Point{ x: x, y: y },
        });
    }

    pub fn cubicTo(*_, allocator: std.mem.Allocator, c1x: f64, c1y: f64, c2x: f64, c2y: f64, x: f64, y: f64): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) _.commands.alloc = allocator;
        try _.commands.push(PathCmd{
            kind: PathCmdKind.CubicTo,
            p1: Point{ x: c1x, y: c1y },
            p2: Point{ x: c2x, y: c2y },
            p3: Point{ x: x, y: y },
        });
    }

    pub fn close(*_, allocator: std.mem.Allocator): !void {
        if (_.commands.capacity() == 0 && _.commands.length() == 0) _.commands.alloc = allocator;
        try _.commands.push(PathCmd{ kind: PathCmdKind.Close });
    }

    pub fn addRect(*_, allocator: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64): !void {
        try _.moveTo(allocator, x, y);
        try _.lineTo(allocator, x + w, y);
        try _.lineTo(allocator, x + w, y + h);
        try _.lineTo(allocator, x, y + h);
        try _.close(allocator);
    }

    pub fn addPolygon(*_, allocator: std.mem.Allocator, pts: []const Point): !void {
        if (pts.len == 0) return;
        try _.moveTo(allocator, pts[0].x, pts[0].y);
        let i: usize = 1;
        while (i < pts.len) {
            try _.lineTo(allocator, pts[i].x, pts[i].y);
            i += 1;
        }
        try _.close(allocator);
    }

    pub fn addCircle(*_, allocator: std.mem.Allocator, cx: f64, cy: f64, r: f64, segments: usize): !void {
        const segs = @max(segments, @as(usize, 8));
        const step = TWO_PI / @as(f64, @floatFromInt(segs));
        let i: usize = 0;
        while (i < segs) {
            const ang = @as(f64, @floatFromInt(i)) * step;
            const px = cx + r * @cos(ang);
            const py = cy + r * @sin(ang);
            if (i == 0) try _.moveTo(allocator, px, py) else try _.lineTo(allocator, px, py);
            i += 1;
        }
        try _.close(allocator);
    }

    /// Apply a 2D affine matrix transform in-place to all path vertices and control points.
    pub fn transform(*_, mat: Matrix2D) {
        let i: usize = 0;
        while (i < _.commands.items.len) {
            switch (_.commands.items[i].kind) {
                PathCmdKind.MoveTo, PathCmdKind.LineTo => {
                    _.commands.items[i].p1 = mat.apply(_.commands.items[i].p1);
                },
                PathCmdKind.QuadTo => {
                    _.commands.items[i].p1 = mat.apply(_.commands.items[i].p1);
                    _.commands.items[i].p2 = mat.apply(_.commands.items[i].p2);
                },
                PathCmdKind.CubicTo => {
                    _.commands.items[i].p1 = mat.apply(_.commands.items[i].p1);
                    _.commands.items[i].p2 = mat.apply(_.commands.items[i].p2);
                    _.commands.items[i].p3 = mat.apply(_.commands.items[i].p3);
                },
                PathCmdKind.Close => {},
            }
            i += 1;
        }
    }

    /// Flatten all curves into a dense polyline of `Point`s.
    pub fn flatten(allocator: std.mem.Allocator, curveSteps: usize): ![]Point {
        const steps = @max(curveSteps, @as(usize, 4));
        let out = ManagedVec<Point>.init(allocator);
        let cur = Point.zero();
        let startPt = Point.zero();

        for (cmd of _.commands.items) {
            switch (cmd.kind) {
                PathCmdKind.MoveTo => {
                    cur = cmd.p1;
                    startPt = cmd.p1;
                    try out.push(cur);
                },
                PathCmdKind.LineTo => {
                    cur = cmd.p1;
                    try out.push(cur);
                },
                PathCmdKind.QuadTo => {
                    let s: usize = 1;
                    while (s <= steps) {
                        const t = @as(f64, @floatFromInt(s)) / @as(f64, @floatFromInt(steps));
                        try out.push(qbezierPtAt(cur, cmd.p1, cmd.p2, t));
                        s += 1;
                    }
                    cur = cmd.p2;
                },
                PathCmdKind.CubicTo => {
                    let s: usize = 1;
                    while (s <= steps) {
                        const t = @as(f64, @floatFromInt(s)) / @as(f64, @floatFromInt(steps));
                        try out.push(cbezierPtAt(cur, cmd.p1, cmd.p2, cmd.p3, t));
                        s += 1;
                    }
                    cur = cmd.p3;
                },
                PathCmdKind.Close => {
                    try out.push(startPt);
                    cur = startPt;
                },
            }
        }
        return try out.toOwnedSlice();
    }

    /// Compute conservative bounding box over all vertices & control points.
    pub fn boundingBox(): BoundingBox {
        let bb = BoundingBox.empty();
        for (cmd of _.commands.items) {
            switch (cmd.kind) {
                PathCmdKind.MoveTo, PathCmdKind.LineTo => bb.includePoint(cmd.p1.x, cmd.p1.y),
                PathCmdKind.QuadTo => {
                    bb.includePoint(cmd.p1.x, cmd.p1.y);
                    bb.includePoint(cmd.p2.x, cmd.p2.y);
                },
                PathCmdKind.CubicTo => {
                    bb.includePoint(cmd.p1.x, cmd.p1.y);
                    bb.includePoint(cmd.p2.x, cmd.p2.y);
                    bb.includePoint(cmd.p3.x, cmd.p3.y);
                },
                PathCmdKind.Close => {},
            }
        }
        return bb;
    }

    /// Serialize to an SVG path `d` attribute string.
    pub fn toSvgPathD(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        for (cmd of _.commands.items) {
            switch (cmd.kind) {
                PathCmdKind.MoveTo => {
                    const s = try std.fmt.allocPrint(allocator, "M {d:.2} {d:.2} ", .{ cmd.p1.x, cmd.p1.y });
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(s);
                },
                PathCmdKind.LineTo => {
                    const s = try std.fmt.allocPrint(allocator, "L {d:.2} {d:.2} ", .{ cmd.p1.x, cmd.p1.y });
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(s);
                },
                PathCmdKind.QuadTo => {
                    const s = try std.fmt.allocPrint(allocator, "Q {d:.2} {d:.2} {d:.2} {d:.2} ", .{ cmd.p1.x, cmd.p1.y, cmd.p2.x, cmd.p2.y });
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(s);
                },
                PathCmdKind.CubicTo => {
                    const s = try std.fmt.allocPrint(allocator, "C {d:.2} {d:.2} {d:.2} {d:.2} {d:.2} {d:.2} ", .{ cmd.p1.x, cmd.p1.y, cmd.p2.x, cmd.p2.y, cmd.p3.x, cmd.p3.y });
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(s);
                },
                PathCmdKind.Close => {
                    try out.appendSlice("Z ");
                },
            }
        }
        return try out.toOwnedSlice();
    }
}

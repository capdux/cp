import {
    Point,
    LineSeg,
    OpKind,
    Op,
    OpSetType,
    OpSet,
    FillStyle,
    Options,
    lineLength,
    polygonHachureLines,
    parseSvgPathData,
} from "./core.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct EllipseParams {
    pub rx: f64,
    pub ry: f64,
    pub increment: f64,
}

pub struct EllipseResult {
    pub opset: OpSet,
    pub estimated_points: []Point,
}

pub fn randOffsetWithRange(min_v: f64, max_v: f64, o: *Options, roughness_gain: f64): f64 {
    return o.roughness * roughness_gain * ((o.nextRand() * (max_v - min_v)) + min_v);
}

pub fn randOffset(x: f64, o: *Options, roughness_gain: f64): f64 {
    return randOffsetWithRange(-x, x, o, roughness_gain);
}

fn appendLineOps(alloc: std.mem.Allocator, out: *std.ArrayList(Op), x1: f64, y1: f64, x2: f64, y2: f64, o: *Options, move_first: bool, overlay: bool): !void {
    const length_sq = (x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2);
    const length = @sqrt(length_sq);
    let roughness_gain: f64 = 1.0;
    if (length < 200.0) {
        roughness_gain = 1.0;
    } else if (length > 500.0) {
        roughness_gain = 0.4;
    } else {
        roughness_gain = (-0.0016668) * length + 1.233334;
    }

    let offset = o.max_randomness_offset;
    if (offset * offset * 100.0 > length_sq) {
        offset = length / 10.0;
    }
    const half_offset = offset / 2.0;
    const diverge_point = 0.2 + o.nextRand() * 0.2;
    let mid_disp_x = o.bowing * o.max_randomness_offset * (y2 - y1) / 200.0;
    let mid_disp_y = o.bowing * o.max_randomness_offset * (x1 - x2) / 200.0;
    mid_disp_x = randOffset(mid_disp_x, o, roughness_gain);
    mid_disp_y = randOffset(mid_disp_y, o, roughness_gain);

    const random_half = if (o.preserve_vertices) 0.0 else randOffset(half_offset, o, roughness_gain);
    const random_full = if (o.preserve_vertices) 0.0 else randOffset(offset, o, roughness_gain);

    if (move_first) {
        if (overlay) {
            try out.append(alloc, Op.move(x1 + random_half, y1 + random_half));
        } else {
            try out.append(alloc, Op.move(x1 + random_full, y1 + random_full));
        }
    }

    if (overlay) {
        try out.append(alloc, Op.bcurveTo(
            mid_disp_x + x1 + (x2 - x1) * diverge_point + randOffset(half_offset, o, roughness_gain),
            mid_disp_y + y1 + (y2 - y1) * diverge_point + randOffset(half_offset, o, roughness_gain),
            mid_disp_x + x1 + 2.0 * (x2 - x1) * diverge_point + randOffset(half_offset, o, roughness_gain),
            mid_disp_y + y1 + 2.0 * (y2 - y1) * diverge_point + randOffset(half_offset, o, roughness_gain),
            x2 + (if (o.preserve_vertices) 0.0 else randOffset(half_offset, o, roughness_gain)),
            y2 + (if (o.preserve_vertices) 0.0 else randOffset(half_offset, o, roughness_gain)),
        ));
    } else {
        try out.append(alloc, Op.bcurveTo(
            mid_disp_x + x1 + (x2 - x1) * diverge_point + randOffset(offset, o, roughness_gain),
            mid_disp_y + y1 + (y2 - y1) * diverge_point + randOffset(offset, o, roughness_gain),
            mid_disp_x + x1 + 2.0 * (x2 - x1) * diverge_point + randOffset(offset, o, roughness_gain),
            mid_disp_y + y1 + 2.0 * (y2 - y1) * diverge_point + randOffset(offset, o, roughness_gain),
            x2 + (if (o.preserve_vertices) 0.0 else randOffset(offset, o, roughness_gain)),
            y2 + (if (o.preserve_vertices) 0.0 else randOffset(offset, o, roughness_gain)),
        ));
    }
}

pub fn appendDoubleLine(alloc: std.mem.Allocator, out: *std.ArrayList(Op), x1: f64, y1: f64, x2: f64, y2: f64, o: *Options, is_fill: bool): !void {
    try appendLineOps(alloc, out, x1, y1, x2, y2, o, true, false);
    const disable = if (is_fill) o.disable_multi_stroke_fill else o.disable_multi_stroke;
    if (!disable) {
        let o2 = o.cloneAlterSeed();
        try appendLineOps(alloc, out, x1, y1, x2, y2, &o2, true, true);
    }
}

pub fn renderLine(alloc: std.mem.Allocator, x1: f64, y1: f64, x2: f64, y2: f64, o: *Options): !OpSet {
    let ops: std.ArrayList(Op) = .empty;
    try appendDoubleLine(alloc, &ops, x1, y1, x2, y2, o, false);
    return OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn renderLinearPath(alloc: std.mem.Allocator, points: []const Point, close: bool, o: *Options): !OpSet {
    if (points.len < 2) return OpSet{ .kind = OpSetType.path, .ops = &.{} };
    if (points.len == 2) return renderLine(alloc, points[0].x, points[0].y, points[1].x, points[1].y, o);
    let ops: std.ArrayList(Op) = .empty;
    for (i of 0..(points.len - 1)) {
        try appendDoubleLine(alloc, &ops, points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, o, false);
    }
    if (close) {
        const last = points[points.len - 1];
        try appendDoubleLine(alloc, &ops, last.x, last.y, points[0].x, points[0].y, o, false);
    }
    return OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn renderPolygon(alloc: std.mem.Allocator, points: []const Point, o: *Options): !OpSet {
    return renderLinearPath(alloc, points, true, o);
}

pub fn renderRectangle(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, o: *Options): !OpSet {
    const pts: [4]Point = .{
        Point.init(x, y),
        Point.init(x + width, y),
        Point.init(x + width, y + height),
        Point.init(x, y + height),
    };
    return renderPolygon(alloc, &pts, o);
}

fn appendCurveOps(alloc: std.mem.Allocator, out: *std.ArrayList(Op), points: []const Point, o: *Options): !void {
    const len = points.len;
    if (len < 2) return;
    if (len == 2) {
        try appendDoubleLine(alloc, out, points[0].x, points[0].y, points[1].x, points[1].y, o, false);
        return;
    }
    if (len == 3) {
        try out.append(alloc, Op.move(points[0].x, points[0].y));
        try out.append(alloc, Op.bcurveTo(points[1].x, points[1].y, points[2].x, points[2].y, points[2].x, points[2].y));
        return;
    }
    const s = 1.0 - o.curve_tightness;
    try out.append(alloc, Op.move(points[1].x, points[1].y));
    let i: usize = 1;
    while (i + 2 < len) {
        const p0 = points[i - 1];
        const p1 = points[i];
        const p2 = points[i + 1];
        const p3 = points[i + 2];
        const b1x = p1.x + (s * p2.x - s * p0.x) / 6.0;
        const b1y = p1.y + (s * p2.y - s * p0.y) / 6.0;
        const b2x = p2.x + (s * p1.x - s * p3.x) / 6.0;
        const b2y = p2.y + (s * p1.y - s * p3.y) / 6.0;
        try out.append(alloc, Op.bcurveTo(b1x, b1y, b2x, b2y, p2.x, p2.y));
        i += 1;
    }
}

fn appendCurveWithOffset(alloc: std.mem.Allocator, out: *std.ArrayList(Op), points: []const Point, offset: f64, o: *Options): !void {
    if (points.len == 0) return;
    let ps: std.ArrayList(Point) = .empty;
    defer ps.deinit(alloc);
    try ps.append(alloc, Point.init(points[0].x + randOffset(offset, o, 1.0), points[0].y + randOffset(offset, o, 1.0)));
    try ps.append(alloc, Point.init(points[0].x + randOffset(offset, o, 1.0), points[0].y + randOffset(offset, o, 1.0)));
    for (i of 1..points.len) {
        try ps.append(alloc, Point.init(points[i].x + randOffset(offset, o, 1.0), points[i].y + randOffset(offset, o, 1.0)));
        if (i == points.len - 1) {
            try ps.append(alloc, Point.init(points[i].x + randOffset(offset, o, 1.0), points[i].y + randOffset(offset, o, 1.0)));
        }
    }
    try appendCurveOps(alloc, out, ps.items, o);
}

pub fn renderCurve(alloc: std.mem.Allocator, points: []const Point, o: *Options): !OpSet {
    let ops: std.ArrayList(Op) = .empty;
    if (points.len > 0) {
        try appendCurveWithOffset(alloc, &ops, points, 1.0 * (1.0 + o.roughness * 0.2), o);
        if (!o.disable_multi_stroke) {
            let o2 = o.cloneAlterSeed();
            try appendCurveWithOffset(alloc, &ops, points, 1.5 * (1.0 + o.roughness * 0.22), &o2);
        }
    }
    return OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn generateEllipseParams(width: f64, height: f64, o: *Options): EllipseParams {
    const psq = @sqrt(std.math.pi * 2.0 * @sqrt((width * width + height * height) / 2.0));
    const step_count = @ceil(@max(@as(f64, @floatFromInt(o.curve_step_count)), (@as(f64, @floatFromInt(o.curve_step_count)) / @sqrt(200.0)) * psq));
    const increment = (std.math.pi * 2.0) / step_count;
    let rx = @abs(width / 2.0);
    let ry = @abs(height / 2.0);
    const curve_fit_randomness = 1.0 - o.curve_fitting;
    rx += randOffset(rx * curve_fit_randomness, o, 1.0);
    ry += randOffset(ry * curve_fit_randomness, o, 1.0);
    return EllipseParams{ .rx = rx, .ry = ry, .increment = increment };
}

fn computeEllipsePoints(alloc: std.mem.Allocator, increment: f64, cx: f64, cy: f64, rx: f64, ry: f64, offset: f64, overlap: f64, o: *Options): ![]Point {
    let pts: std.ArrayList(Point) = .empty;
    const rad_offset = randOffset(0.5, o, 1.0) - (std.math.pi / 2.0);
    try pts.append(alloc, Point.init(
        randOffset(offset, o, 1.0) + cx + 0.9 * rx * @cos(rad_offset - increment),
        randOffset(offset, o, 1.0) + cy + 0.9 * ry * @sin(rad_offset - increment),
    ));
    const end_angle = std.math.pi * 2.0 + rad_offset - 0.01;
    let angle = rad_offset;
    while (angle < end_angle) {
        try pts.append(alloc, Point.init(
            randOffset(offset, o, 1.0) + cx + rx * @cos(angle),
            randOffset(offset, o, 1.0) + cy + ry * @sin(angle),
        ));
        angle += increment;
    }
    try pts.append(alloc, Point.init(
        randOffset(offset, o, 1.0) + cx + rx * @cos(rad_offset + std.math.pi * 2.0 + overlap * 0.5),
        randOffset(offset, o, 1.0) + cy + ry * @sin(rad_offset + std.math.pi * 2.0 + overlap * 0.5),
    ));
    try pts.append(alloc, Point.init(
        randOffset(offset, o, 1.0) + cx + 0.98 * rx * @cos(rad_offset + overlap),
        randOffset(offset, o, 1.0) + cy + 0.98 * ry * @sin(rad_offset + overlap),
    ));
    try pts.append(alloc, Point.init(
        randOffset(offset, o, 1.0) + cx + 0.9 * rx * @cos(rad_offset + overlap * 0.5),
        randOffset(offset, o, 1.0) + cy + 0.9 * ry * @sin(rad_offset + overlap * 0.5),
    ));
    return pts.toOwnedSlice(alloc);
}

pub fn renderEllipseWithParams(alloc: std.mem.Allocator, x: f64, y: f64, o: *Options, params: EllipseParams): !EllipseResult {
    const offset = 1.0;
    const overlap = params.increment * randOffsetWithRange(0.1, randOffsetWithRange(0.4, 1.0, o, 1.0), o, 1.0);
    const pts1 = try computeEllipsePoints(alloc, params.increment, x, y, params.rx, params.ry, offset, overlap, o);
    let ops: std.ArrayList(Op) = .empty;
    try appendCurveOps(alloc, &ops, pts1, o);
    if (!o.disable_multi_stroke) {
        let o2 = o.cloneAlterSeed();
        const pts2 = try computeEllipsePoints(alloc, params.increment, x, y, params.rx, params.ry, 1.5, 0.0, &o2);
        defer { unsafe { alloc.free(pts2); } }
        try appendCurveOps(alloc, &ops, pts2, &o2);
    }
    return EllipseResult{
        .opset = OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) },
        .estimated_points = pts1,
    };
}

pub fn renderEllipse(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, o: *Options): !OpSet {
    const params = generateEllipseParams(width, height, o);
    const res = try renderEllipseWithParams(alloc, x, y, o, params);
    unsafe { alloc.free(res.estimated_points); }
    return res.opset;
}

pub fn renderArc(alloc: std.mem.Allocator, x: f64, y: f64, width: f64, height: f64, start: f64, stop: f64, closed: bool, rough_closure: bool, o: *Options): !OpSet {
    const rx = @abs(width / 2.0);
    const ry = @abs(height / 2.0);
    let strt = start;
    let stp = stop;
    while (stp < strt) stp += std.math.pi * 2.0;
    let ops: std.ArrayList(Op) = .empty;
    if ((stp - strt) > (std.math.pi * 2.0)) {
        const res = try renderEllipse(alloc, x, y, width, height, o);
        return res;
    }
    const increment = (stp - strt) / @as(f64, @floatFromInt(@max(o.curve_step_count, 4)));
    let pts = ManagedVec<Point>.init(alloc);
    let angle = strt;
    while (angle <= stp + 1e-6) {
        try pts.push(Point.init(
            x + rx * @cos(angle) + randOffset(1.0, o, 1.0),
            y + ry * @sin(angle) + randOffset(1.0, o, 1.0),
        ));
        angle += increment;
    }
    try appendCurveWithOffset(alloc, &ops, pts.items, 1.0, o);
    if (closed) {
        if (rough_closure) {
            try appendDoubleLine(alloc, &ops, x, y, x + rx * @cos(strt), y + ry * @sin(strt), o, false);
            try appendDoubleLine(alloc, &ops, x, y, x + rx * @cos(stp), y + ry * @sin(stp), o, false);
        } else {
            try ops.append(alloc, Op.lineTo(x, y));
            try ops.append(alloc, Op.lineTo(x + rx * @cos(strt), y + ry * @sin(strt)));
        }
    }
    return OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn renderSvgPath(alloc: std.mem.Allocator, d: []const u8, o: *Options): !OpSet {
    const cmds = try parseSvgPathData(alloc, d);
    defer { unsafe { alloc.free(cmds); } }
    let ops: std.ArrayList(Op) = .empty;
    let cx: f64 = 0.0;
    let cy: f64 = 0.0;
    let sx: f64 = 0.0;
    let sy: f64 = 0.0;
    for (c of cmds) {
        switch (c.cmd) {
            'M' => { cx = c.args[0]; cy = c.args[1]; sx = cx; sy = cy; try ops.append(alloc, Op.move(cx, cy)); },
            'm' => { cx += c.args[0]; cy += c.args[1]; sx = cx; sy = cy; try ops.append(alloc, Op.move(cx, cy)); },
            'L' => { try appendDoubleLine(alloc, &ops, cx, cy, c.args[0], c.args[1], o, false); cx = c.args[0]; cy = c.args[1]; },
            'l' => { try appendDoubleLine(alloc, &ops, cx, cy, cx + c.args[0], cy + c.args[1], o, false); cx += c.args[0]; cy += c.args[1]; },
            'H' => { try appendDoubleLine(alloc, &ops, cx, cy, c.args[0], cy, o, false); cx = c.args[0]; },
            'h' => { try appendDoubleLine(alloc, &ops, cx, cy, cx + c.args[0], cy, o, false); cx += c.args[0]; },
            'V' => { try appendDoubleLine(alloc, &ops, cx, cy, cx, c.args[0], o, false); cy = c.args[0]; },
            'v' => { try appendDoubleLine(alloc, &ops, cx, cy, cx, cy + c.args[0], o, false); cy += c.args[0]; },
            'C' => {
                try ops.append(alloc, Op.bcurveTo(
                    c.args[0] + randOffset(1.0, o, 1.0), c.args[1] + randOffset(1.0, o, 1.0),
                    c.args[2] + randOffset(1.0, o, 1.0), c.args[3] + randOffset(1.0, o, 1.0),
                    c.args[4], c.args[5],
                ));
                cx = c.args[4]; cy = c.args[5];
            },
            'c' => {
                try ops.append(alloc, Op.bcurveTo(
                    cx + c.args[0] + randOffset(1.0, o, 1.0), cy + c.args[1] + randOffset(1.0, o, 1.0),
                    cx + c.args[2] + randOffset(1.0, o, 1.0), cy + c.args[3] + randOffset(1.0, o, 1.0),
                    cx + c.args[4], cy + c.args[5],
                ));
                cx += c.args[4]; cy += c.args[5];
            },
            'Q' => {
                const cp1x = cx + (2.0 / 3.0) * (c.args[0] - cx);
                const cp1y = cy + (2.0 / 3.0) * (c.args[1] - cy);
                const cp2x = c.args[2] + (2.0 / 3.0) * (c.args[0] - c.args[2]);
                const cp2y = c.args[3] + (2.0 / 3.0) * (c.args[1] - c.args[3]);
                try ops.append(alloc, Op.bcurveTo(cp1x, cp1y, cp2x, cp2y, c.args[2], c.args[3]));
                cx = c.args[2]; cy = c.args[3];
            },
            'q' => {
                const qx = cx + c.args[0];
                const qy = cy + c.args[1];
                const ex = cx + c.args[2];
                const ey = cy + c.args[3];
                const cp1x = cx + (2.0 / 3.0) * (qx - cx);
                const cp1y = cy + (2.0 / 3.0) * (qy - cy);
                const cp2x = ex + (2.0 / 3.0) * (qx - ex);
                const cp2y = ey + (2.0 / 3.0) * (qy - ey);
                try ops.append(alloc, Op.bcurveTo(cp1x, cp1y, cp2x, cp2y, ex, ey));
                cx = ex; cy = ey;
            },
            'Z', 'z' => {
                if (@abs(cx - sx) > 1e-4 or @abs(cy - sy) > 1e-4) {
                    try appendDoubleLine(alloc, &ops, cx, cy, sx, sy, o, false);
                }
                cx = sx; cy = sy;
            },
            else => {},
        }
    }
    return OpSet{ .kind = OpSetType.path, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn solidFillPolygon(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    let ops: std.ArrayList(Op) = .empty;
    for (points of polygon_list) {
        if (points.len < 3) continue;
        const off = o.max_randomness_offset;
        try ops.append(alloc, Op.move(points[0].x + randOffset(off, o, 1.0), points[0].y + randOffset(off, o, 1.0)));
        for (i of 1..points.len) {
            try ops.append(alloc, Op.lineTo(points[i].x + randOffset(off, o, 1.0), points[i].y + randOffset(off, o, 1.0)));
        }
        try ops.append(alloc, Op.lineTo(points[0].x + randOffset(off, o, 1.0), points[0].y + randOffset(off, o, 1.0)));
    }
    return OpSet{ .kind = OpSetType.fillPath, .ops = try ops.toOwnedSlice(alloc) };
}

fn fillHachure(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    const lines = try polygonHachureLines(alloc, polygon_list, o.*);
    defer { unsafe { alloc.free(lines); } }
    let ops: std.ArrayList(Op) = .empty;
    for (ln of lines) {
        try appendDoubleLine(alloc, &ops, ln.p1.x, ln.p1.y, ln.p2.x, ln.p2.y, o, true);
    }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try ops.toOwnedSlice(alloc) };
}

fn fillCrossHatch(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    const first = try fillHachure(alloc, polygon_list, o);
    let o2 = o.*;
    o2.hachure_angle += 90.0;
    const second = try fillHachure(alloc, polygon_list, &o2);
    let combined: std.ArrayList(Op) = .empty;
    try combined.appendSlice(alloc, first.ops);
    try combined.appendSlice(alloc, second.ops);
    unsafe { alloc.free(first.ops); }
    unsafe { alloc.free(second.ops); }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try combined.toOwnedSlice(alloc) };
}

fn fillZigzag(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    const lines = try polygonHachureLines(alloc, polygon_list, o.*);
    defer { unsafe { alloc.free(lines); } }
    let ops: std.ArrayList(Op) = .empty;
    for (i of 0..lines.len) {
        const ln = lines[i];
        try appendDoubleLine(alloc, &ops, ln.p1.x, ln.p1.y, ln.p2.x, ln.p2.y, o, true);
        if (i + 1 < lines.len) {
            const nxt = lines[i + 1];
            try appendDoubleLine(alloc, &ops, ln.p2.x, ln.p2.y, nxt.p1.x, nxt.p1.y, o, true);
        }
    }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try ops.toOwnedSlice(alloc) };
}

fn fillDashed(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    const lines = try polygonHachureLines(alloc, polygon_list, o.*);
    defer { unsafe { alloc.free(lines); } }
    const offset = if (o.dash_offset < 0.0) (if (o.hachure_gap < 0.0) o.stroke_width * 4.0 else o.hachure_gap) else o.dash_offset;
    const gap = if (o.dash_gap < 0.0) (if (o.hachure_gap < 0.0) o.stroke_width * 4.0 else o.hachure_gap) else o.dash_gap;
    let ops: std.ArrayList(Op) = .empty;
    for (ln of lines) {
        const len = lineLength(ln);
        const count: usize = @intFromFloat(@max(1.0, @floor(len / (offset + gap))));
        const start_off = (len + gap - (@as(f64, @floatFromInt(count)) * (offset + gap))) / 2.0;
        const dx = ln.p2.x - ln.p1.x;
        const dy = ln.p2.y - ln.p1.y;
        const alpha = if (len > 1e-6) std.math.atan2(dy, dx) else 0.0;
        for (i of 0..count) {
            const lstart = @as(f64, @floatFromInt(i)) * (offset + gap) + start_off;
            const lend = lstart + offset;
            const sx = ln.p1.x + lstart * @cos(alpha);
            const sy = ln.p1.y + lstart * @sin(alpha);
            const ex = ln.p1.x + lend * @cos(alpha);
            const ey = ln.p1.y + lend * @sin(alpha);
            try appendDoubleLine(alloc, &ops, sx, sy, ex, ey, o, true);
        }
    }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try ops.toOwnedSlice(alloc) };
}

fn fillDots(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    let o_dot = o.*;
    o_dot.hachure_angle = 0.0;
    const lines = try polygonHachureLines(alloc, polygon_list, o_dot);
    defer { unsafe { alloc.free(lines); } }
    let gap = o.hachure_gap;
    if (gap < 0.0) gap = o.stroke_width * 4.0;
    gap = @max(gap, 1.0);
    let fweight = o.fill_weight;
    if (fweight < 0.0) fweight = o.stroke_width / 2.0;
    let ops: std.ArrayList(Op) = .empty;
    for (ln of lines) {
        const len = lineLength(ln);
        const count: usize = @intFromFloat(@max(1.0, @ceil(len / gap) - 1.0));
        const dx = (ln.p2.x - ln.p1.x) / @as(f64, @floatFromInt(count + 1));
        const dy = (ln.p2.y - ln.p1.y) / @as(f64, @floatFromInt(count + 1));
        for (i of 1..(count + 1)) {
            const cx = ln.p1.x + dx * @as(f64, @floatFromInt(i)) + randOffset(gap * 0.15, o, 1.0);
            const cy = ln.p1.y + dy * @as(f64, @floatFromInt(i)) + randOffset(gap * 0.15, o, 1.0);
            const el = try renderEllipse(alloc, cx, cy, fweight, fweight, o);
            try ops.appendSlice(alloc, el.ops);
            unsafe { alloc.free(el.ops); }
        }
    }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try ops.toOwnedSlice(alloc) };
}

fn fillZigzagLine(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    const lines = try polygonHachureLines(alloc, polygon_list, o.*);
    defer { unsafe { alloc.free(lines); } }
    const zo = if (o.zigzag_offset < 0.0) (if (o.hachure_gap < 0.0) o.stroke_width * 4.0 else o.hachure_gap) else o.zigzag_offset;
    let ops: std.ArrayList(Op) = .empty;
    for (ln of lines) {
        const len = lineLength(ln);
        const count: usize = @intFromFloat(@max(1.0, @round(len / (2.0 * zo))));
        const dx = (ln.p2.x - ln.p1.x) / @as(f64, @floatFromInt(count));
        const dy = (ln.p2.y - ln.p1.y) / @as(f64, @floatFromInt(count));
        for (i of 0..count) {
            const sx = ln.p1.x + dx * @as(f64, @floatFromInt(i));
            const sy = ln.p1.y + dy * @as(f64, @floatFromInt(i));
            const mx = sx + dx * 0.5 - dy * 0.25;
            const my = sy + dy * 0.5 + dx * 0.25;
            const ex = sx + dx;
            const ey = sy + dy;
            try appendDoubleLine(alloc, &ops, sx, sy, mx, my, o, true);
            try appendDoubleLine(alloc, &ops, mx, my, ex, ey, o, true);
        }
    }
    return OpSet{ .kind = OpSetType.fillSketch, .ops = try ops.toOwnedSlice(alloc) };
}

pub fn patternFillPolygons(alloc: std.mem.Allocator, polygon_list: []const []const Point, o: *Options): !OpSet {
    return switch (o.fill_style) {
        .solid => solidFillPolygon(alloc, polygon_list, o),
        .hachure => fillHachure(alloc, polygon_list, o),
        .cross_hatch => fillCrossHatch(alloc, polygon_list, o),
        .zigzag => fillZigzag(alloc, polygon_list, o),
        .dashed => fillDashed(alloc, polygon_list, o),
        .dots => fillDots(alloc, polygon_list, o),
        .zigzag_line => fillZigzagLine(alloc, polygon_list, o),
    };
}

// Pure CP vector geometry, Bezier curve evaluation/subdivision, shapes, watermarks, and multi-column text flow helpers for JsPDF.
const std = @import("std");
import {
    Color,
    GState,
    Matrix,
    PaintStyle,
    Point2D,
    Rect2D,
    TextAlign,
    TextOptions,
    JsPdfError,
} from "./types.cp";
import { JsPDF } from "./pdfCore.cp";

/// Evaluate a cubic Bezier curve at parameter `t` in [0, 1].
pub fn cubicBezierPoint(
    p0: Point2D,
    p1: Point2D,
    p2: Point2D,
    p3: Point2D,
    t: f64,
): Point2D {
    const mt = 1.0 - t;
    const mt2 = mt * mt;
    const mt3 = mt2 * mt;
    const t2 = t * t;
    const t3 = t2 * t;
    return .{
        .x = mt3 * p0.x + 3.0 * mt2 * t * p1.x + 3.0 * mt * t2 * p2.x + t3 * p3.x,
        .y = mt3 * p0.y + 3.0 * mt2 * t * p1.y + 3.0 * mt * t2 * p2.y + t3 * p3.y,
    };
}

/// Evaluate the first derivative (tangent vector) of a cubic Bezier curve at `t`.
pub fn cubicBezierDerivative(
    p0: Point2D,
    p1: Point2D,
    p2: Point2D,
    p3: Point2D,
    t: f64,
): Point2D {
    const mt = 1.0 - t;
    const a = 3.0 * mt * mt;
    const b = 6.0 * mt * t;
    const c = 3.0 * t * t;
    return .{
        .x = a * (p1.x - p0.x) + b * (p2.x - p1.x) + c * (p3.x - p2.x),
        .y = a * (p1.y - p0.y) + b * (p2.y - p1.y) + c * (p3.y - p2.y),
    };
}

/// Evaluate a quadratic Bezier curve at parameter `t` in [0, 1].
pub fn quadraticBezierPoint(p0: Point2D, p1: Point2D, p2: Point2D, t: f64): Point2D {
    const mt = 1.0 - t;
    return .{
        .x = mt * mt * p0.x + 2.0 * mt * t * p1.x + t * t * p2.x,
        .y = mt * mt * p0.y + 2.0 * mt * t * p1.y + t * t * p2.y,
    };
}

/// Split a cubic Bezier curve at parameter `t` using de Casteljau's algorithm into two cubic curves.
pub fn splitCubicBezier(
    p0: Point2D,
    p1: Point2D,
    p2: Point2D,
    p3: Point2D,
    t: f64,
): [2][4]Point2D {
    const lerp = struct {
        fn f(a: Point2D, b: Point2D, u: f64): Point2D {
            return .{ .x = a.x + (b.x - a.x) * u, .y = a.y + (b.y - a.y) * u };
        }
    }.f;
    const q0 = lerp(p0, p1, t);
    const q1 = lerp(p1, p2, t);
    const q2 = lerp(p2, p3, t);
    const r0 = lerp(q0, q1, t);
    const r1 = lerp(q1, q2, t);
    const s = lerp(r0, r1, t);
    return [
        [ p0, q0, r0, s ],
        [ s, r1, q2, p3 ],
    ];
}

/// Flatten a cubic Bezier curve into `steps + 1` polyline points.
pub fn flattenCubicBezier(
    alloc: std.mem.Allocator,
    p0: Point2D,
    p1: Point2D,
    p2: Point2D,
    p3: Point2D,
    steps: usize,
): ![]Point2D {
    const n = @max(steps, 1);
    let pts = try unsafe { alloc.alloc(Point2D, n + 1) };
    let i: usize = 0;
    while (i <= n) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        pts[i] = cubicBezierPoint(p0, p1, p2, p3, t);
        i += 1;
    }
    return pts;
}

/// Estimate arc length of a cubic Bezier curve by polygonal chord summation.
pub fn cubicBezierArcLength(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, steps: usize): f64 {
    const n = @max(steps, 4);
    let total: f64 = 0.0;
    let prev = p0;
    let i: usize = 1;
    while (i <= n) {
        const t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(n));
        const cur = cubicBezierPoint(p0, p1, p2, p3, t);
        const dx = cur.x - prev.x;
        const dy = cur.y - prev.y;
        total += @sqrt(dx * dx + dy * dy);
        prev = cur;
        i += 1;
    }
    return total;
}

/// Compute tight axis-aligned bounding box of a slice of 2D points.
pub fn computePointsBoundingBox(pts: []const Point2D): Rect2D {
    if (pts.len == 0) return .{};
    let min_x = pts[0].x;
    let max_x = pts[0].x;
    let min_y = pts[0].y;
    let max_y = pts[0].y;
    let i: usize = 1;
    while (i < pts.len) {
        if (pts[i].x < min_x) min_x = pts[i].x;
        if (pts[i].x > max_x) max_x = pts[i].x;
        if (pts[i].y < min_y) min_y = pts[i].y;
        if (pts[i].y > max_y) max_y = pts[i].y;
        i += 1;
    }
    return .{ .x = min_x, .y = min_y, .w = max_x - min_x, .h = max_y - min_y };
}

/// Draw a regular N-sided polygon centered at (cx, cy) with radius `r` and starting angle `start_angle_deg`.
pub fn drawRegularPolygon(
    doc: *JsPDF,
    cx: f64,
    cy: f64,
    r: f64,
    sides: usize,
    start_angle_deg: f64,
    style: PaintStyle,
): !void {
    if (sides < 3 or r <= 0.0) return JsPdfError.InvalidArgument;
    let pts = try unsafe { doc.alloc.alloc(Point2D, sides) };
    defer { unsafe { doc.alloc.free(pts); } }

    const base_rad = start_angle_deg * std.math.pi / 180.0;
    const step = 2.0 * std.math.pi / @as(f64, @floatFromInt(sides));
    let i: usize = 0;
    while (i < sides) {
        const a = base_rad + @as(f64, @floatFromInt(i)) * step;
        pts[i] = .{ .x = cx + r * @cos(a), .y = cy + r * @sin(a) };
        i += 1;
    }
    try doc.graphics.polygon(doc.alloc, doc.currentPageStream(), pts, style);
}

/// Draw a star polygon centered at (cx, cy) with `points` spikes, `outer_r`, and `inner_r`.
pub fn drawStar(
    doc: *JsPDF,
    cx: f64,
    cy: f64,
    outer_r: f64,
    inner_r: f64,
    points: usize,
    start_angle_deg: f64,
    style: PaintStyle,
): !void {
    if (points < 3 or outer_r <= 0.0 or inner_r <= 0.0) return JsPdfError.InvalidArgument;
    const total = points * 2;
    let pts = try unsafe { doc.alloc.alloc(Point2D, total) };
    defer { unsafe { doc.alloc.free(pts); } }

    const base_rad = start_angle_deg * std.math.pi / 180.0;
    const step = std.math.pi / @as(f64, @floatFromInt(points));
    let i: usize = 0;
    while (i < total) {
        const a = base_rad + @as(f64, @floatFromInt(i)) * step;
        const rad = if ((i % 2) == 0) outer_r else inner_r;
        pts[i] = .{ .x = cx + rad * @cos(a), .y = cy + rad * @sin(a) };
        i += 1;
    }
    try doc.graphics.polygon(doc.alloc, doc.currentPageStream(), pts, style);
}

/// Draw a directed arrow from (x1, y1) to (x2, y2) with head length `head_len` and half-angle `head_angle_deg`.
pub fn drawArrow(
    doc: *JsPDF,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    head_len: f64,
    head_angle_deg: f64,
): !void {
    try doc.line(x1, y1, x2, y2, PaintStyle.Stroke);
    const angle = std.math.atan2(y2 - y1, x2 - x1);
    const spread = head_angle_deg * std.math.pi / 180.0;
    const lx = x2 - head_len * @cos(angle - spread);
    const ly = y2 - head_len * @sin(angle - spread);
    const rx = x2 - head_len * @cos(angle + spread);
    const ry = y2 - head_len * @sin(angle + spread);
    try doc.moveTo(lx, ly);
    try doc.lineTo(x2, y2);
    try doc.lineTo(rx, ry);
    try doc.stroke();
}

/// Draw a circular sector / pie wedge centered at (cx, cy) from `start_deg` to `end_deg`.
pub fn drawPieSlice(
    doc: *JsPDF,
    cx: f64,
    cy: f64,
    r: f64,
    start_deg: f64,
    end_deg: f64,
    style: PaintStyle,
): !void {
    if (r <= 0.0) return;
    const start_rad = start_deg * std.math.pi / 180.0;
    const end_rad = end_deg * std.math.pi / 180.0;
    const sweep = end_rad - start_rad;
    if (@abs(sweep) < 1e-6) return;

    const segs: usize = @max(@as(usize, @intFromFloat(@ceil(@abs(sweep) / (std.math.pi / 2.0)))), 1);
    const delta = sweep / @as(f64, @floatFromInt(segs));
    const alpha = (4.0 / 3.0) * @tan(delta / 4.0);

    try doc.moveTo(cx, cy);
    try doc.lineTo(cx + r * @cos(start_rad), cy + r * @sin(start_rad));

    let cur = start_rad;
    let i: usize = 0;
    while (i < segs) {
        const next = cur + delta;
        const c1 = @cos(cur);
        const s1 = @sin(cur);
        const c2 = @cos(next);
        const s2 = @sin(next);
        const cp1x = cx + r * (c1 - alpha * s1);
        const cp1y = cy + r * (s1 + alpha * c1);
        const cp2x = cx + r * (c2 + alpha * s2);
        const cp2y = cy + r * (s2 - alpha * c2);
        const ex = cx + r * c2;
        const ey = cy + r * s2;
        try doc.curveTo(cp1x, cp1y, cp2x, cp2y, ex, ey);
        cur = next;
        i += 1;
    }
    try doc.close();
    try doc.graphics.emitPaintStyle(doc.alloc, doc.currentPageStream(), style);
}

/// Stamp a centered diagonal semi-transparent watermark across the current page.
pub fn drawWatermark(
    doc: *JsPDF,
    label: []const u8,
    font_size: f64,
    angle_deg: f64,
    opacity: f64,
    color: Color,
): !void {
    try doc.saveGraphicsState();
    try doc.setGState(GState.withOpacity(opacity, opacity));
    const saved_size = doc.getFontSize();
    doc.setFontSize(font_size);
    doc.setTextColor(color);

    let opts = TextOptions{};
    opts.align = TextAlign.Center;
    opts.angle = angle_deg;
    try doc.text(label, doc.getPageWidth() / 2.0, doc.getPageHeight() / 2.0, opts);

    doc.setFontSize(saved_size);
    try doc.restoreGraphicsState();
}

/// Draw a diagnostic coordinate grid across a rectangle (useful for form/layout alignment).
pub fn drawGrid(
    doc: *JsPDF,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    step_x: f64,
    step_y: f64,
    color: Color,
): !void {
    if (step_x <= 0.0 or step_y <= 0.0) return;
    try doc.saveGraphicsState();
    try doc.setDrawColor(color);
    try doc.setLineWidth(0.1);

    let cx = x;
    while (cx <= x + w + 1e-6) {
        try doc.line(cx, y, cx, y + h, PaintStyle.Stroke);
        cx += step_x;
    }
    let cy = y;
    while (cy <= y + h + 1e-6) {
        try doc.line(x, cy, x + w, cy, PaintStyle.Stroke);
        cy += step_y;
    }
    try doc.restoreGraphicsState();
}

/// Multi-column flowing text layout helper (distributes wrapped lines across `num_columns` columns with `gutter`).
pub fn drawMultiColumnText(
    doc: *JsPDF,
    content: []const u8,
    x: f64,
    y: f64,
    total_width: f64,
    col_height: f64,
    num_columns: usize,
    gutter: f64,
): !usize {
    if (num_columns == 0 or total_width <= 0.0) return 0;
    const col_w = (total_width - gutter * @as(f64, @floatFromInt(num_columns - 1))) / @as(f64, @floatFromInt(num_columns));
    if (col_w <= 1.0) return 0;

    const lines = try doc.splitTextToSize(content, col_w);
    defer {
        for (l of lines) unsafe { doc.alloc.free(l); }
        unsafe { doc.alloc.free(lines); }
    }

    const lh = doc.getLineHeight() / doc.scale_factor;
    const max_lines_per_col: usize = @max(@as(usize, @intFromFloat(@floor(col_height / @max(lh, 0.1)))), 1);

    let col: usize = 0;
    let line_in_col: usize = 0;
    let rendered: usize = 0;

    for (line of lines) {
        if (line_in_col >= max_lines_per_col) {
            col += 1;
            line_in_col = 0;
            if (col >= num_columns) break;
        }
        const cx = x + @as(f64, @floatFromInt(col)) * (col_w + gutter);
        const cy = y + @as(f64, @floatFromInt(line_in_col)) * lh;
        try doc.textSimple(line, cx, cy);
        line_in_col += 1;
        rendered += 1;
    }
    return rendered;
}

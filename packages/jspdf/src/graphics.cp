// Pure CP port of jsPDF 4.2.1 vector graphics, path drawing primitives, graphics states, patterns, and Form XObjects.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Color,
    Matrix,
    GState,
    LineCapStyle,
    LineJoinStyle,
    PaintStyle,
    ShadingPattern,
    TilingPattern,
    Point2D,
} from "./types.cp";
import { appendF2, appendF3, appendF5, transformY } from "./utils.cp";

/// Cubic Bezier approximation constant for 90-degree circular arcs: 4/3 * (sqrt(2) - 1).
pub const BEZIER_ARC_KAPPA: f64 = 4.0 / 3.0 * (@sqrt(2.0) - 1.0);

/// Path command segment for building complex vector paths.
pub enum PathOpKind {
    MoveTo,
    LineTo,
    CurveTo,
    Close,
}

/// A single low-level PDF path operation in user coordinates.
pub struct PathOp {
    kind: PathOpKind,
    x1: f64 = 0.0,
    y1: f64 = 0.0,
    x2: f64 = 0.0,
    y2: f64 = 0.0,
    x3: f64 = 0.0,
    y3: f64 = 0.0,
}

/// Saved graphics state snapshot for `saveGraphicsState` / `restoreGraphicsState`.
pub struct GraphicsStateSnapshot {
    line_width: f64 = 0.200025,
    line_cap: LineCapStyle = LineCapStyle.Butt,
    line_join: LineJoinStyle = LineJoinStyle.Miter,
    miter_limit: f64 = 10.0,
    draw_color: Color = Color.black(),
    fill_color: Color = Color.black(),
    text_color: Color = Color.black(),
    ctm: Matrix = Matrix.identity(),
}

/// Low-level PDF graphics operator emitter operating on a target content stream buffer.
pub struct GraphicsWriter {
    page_height_pt: f64,
    scale_factor: f64,
    state: GraphicsStateSnapshot = GraphicsStateSnapshot{},
    stack: std.ArrayListUnmanaged(GraphicsStateSnapshot) = std.ArrayListUnmanaged(GraphicsStateSnapshot).empty,

    pub static fn init(page_height_pt: f64, scale_factor: f64): GraphicsWriter {
        return .{
            .page_height_pt = page_height_pt,
            .scale_factor = scale_factor,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
    }

    pub fn updatePageMetrics(*_, page_height_pt: f64, scale_factor: f64) {
        _.page_height_pt = page_height_pt;
        _.scale_factor = scale_factor;
    }

    fn sx(x: f64): f64 {
        return x * _.scale_factor;
    }

    fn sy(y: f64): f64 {
        return transformY(y, _.page_height_pt, _.scale_factor);
    }

    /// Emit `q` (save graphics state).
    pub fn saveGraphicsState(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.stack.append(alloc, _.state);
        try out.appendSlice(alloc, "q\n");
    }

    /// Emit `Q` (restore graphics state).
    pub fn restoreGraphicsState(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.stack.items.len > 0) {
            _.state = _.stack.pop().?;
        }
        try out.appendSlice(alloc, "Q\n");
    }

    /// Emit `w` (set line width in user units).
    pub fn setLineWidth(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), width: f64): !void {
        _.state.line_width = width;
        try appendF2(alloc, out, width * _.scale_factor);
        try out.appendSlice(alloc, " w\n");
    }

    /// Emit `J` (set line cap style).
    pub fn setLineCap(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cap: LineCapStyle): !void {
        _.state.line_cap = cap;
        const s = try std.fmt.allocPrint(alloc, "{d} J\n", .{cap.pdfCode()});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    /// Emit `j` (set line join style).
    pub fn setLineJoin(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), join: LineJoinStyle): !void {
        _.state.line_join = join;
        const s = try std.fmt.allocPrint(alloc, "{d} j\n", .{join.pdfCode()});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    /// Emit `M` (set miter limit).
    pub fn setLineMiterLimit(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), limit: f64): !void {
        _.state.miter_limit = limit;
        try appendF2(alloc, out, limit * _.scale_factor);
        try out.appendSlice(alloc, " M\n");
    }

    /// Emit `d` (set line dash pattern `[a b ...] phase d`).
    pub fn setLineDashPattern(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        dash_array: []const f64,
        dash_phase: f64,
    ): !void {
        try out.append(alloc, '[');
        let i: usize = 0;
        while (i < dash_array.len) {
            if (i > 0) try out.append(alloc, ' ');
            try appendF2(alloc, out, dash_array[i] * _.scale_factor);
            i += 1;
        }
        try out.appendSlice(alloc, "] ");
        try appendF2(alloc, out, dash_phase * _.scale_factor);
        try out.appendSlice(alloc, " d\n");
    }

    /// Emit stroke color operator (`G`, `RG`, or `K`).
    pub fn setDrawColor(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), color: Color): !void {
        _.state.draw_color = color;
        const op = try color.toPdfOperator(alloc, true);
        defer { unsafe { alloc.free(op); } }
        try out.appendSlice(alloc, op);
        try out.append(alloc, '\n');
    }

    /// Emit fill color operator (`g`, `rg`, or `k`).
    pub fn setFillColor(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), color: Color): !void {
        _.state.fill_color = color;
        const op = try color.toPdfOperator(alloc, false);
        defer { unsafe { alloc.free(op); } }
        try out.appendSlice(alloc, op);
        try out.append(alloc, '\n');
    }

    /// Set text color (stored in state and emitted on text draw).
    pub fn setTextColor(*_, color: Color) {
        _.state.text_color = color;
    }

    /// Emit `/GSx gs` to activate a registered ExtGState resource.
    pub fn applyGStateRef(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), gs_id: []const u8): !void {
        try out.append(alloc, '/');
        try out.appendSlice(alloc, gs_id);
        try out.appendSlice(alloc, " gs\n");
    }

    /// Emit `a b c d e f cm` (concatenate current transformation matrix).
    pub fn setCurrentTransformationMatrix(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), m: Matrix): !void {
        _.state.ctm = _.state.ctm.multiply(m);
        const cm = try m.toPdfCm(alloc);
        defer { unsafe { alloc.free(cm); } }
        try out.appendSlice(alloc, cm);
        try out.append(alloc, '\n');
    }

    /// Emit `x y m` (moveTo).
    pub fn moveTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), x: f64, y: f64): !void {
        try appendF2(alloc, out, _.sx(x));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y));
        try out.appendSlice(alloc, " m\n");
    }

    /// Emit `x y l` (lineTo).
    pub fn lineTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), x: f64, y: f64): !void {
        try appendF2(alloc, out, _.sx(x));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y));
        try out.appendSlice(alloc, " l\n");
    }

    /// Emit `x1 y1 x2 y2 x3 y3 c` (cubic Bezier curveTo).
    pub fn curveTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        x1: f64,
        y1: f64,
        x2: f64,
        y2: f64,
        x3: f64,
        y3: f64,
    ): !void {
        try appendF2(alloc, out, _.sx(x1));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y1));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sx(x2));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y2));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sx(x3));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y3));
        try out.appendSlice(alloc, " c\n");
    }

    /// Emit `h` (close subpath).
    pub fn close(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "h\n");
    }

    /// Emit `S` (stroke current path).
    pub fn stroke(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "S\n");
    }

    /// Emit `f` (fill current path using nonzero winding rule).
    pub fn fill(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "f\n");
    }

    /// Emit `f*` (fill current path using even-odd rule).
    pub fn fillEvenOdd(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "f*\n");
    }

    /// Emit `B` (fill and stroke current path).
    pub fn fillStroke(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "B\n");
    }

    /// Emit `B*` (fill even-odd and stroke current path).
    pub fn fillStrokeEvenOdd(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "B*\n");
    }

    /// Emit `W n` (clip path nonzero winding).
    pub fn clip(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "W n\n");
    }

    /// Emit `W* n` (clip path even-odd).
    pub fn clipEvenOdd(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "W* n\n");
    }

    /// Emit `n` (discard current path without painting).
    pub fn discardPath(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "n\n");
    }

    /// Emit paint operator for a `PaintStyle`.
    pub fn emitPaintStyle(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), style: PaintStyle): !void {
        const op = style.pdfOperator();
        if (op.len > 0) {
            try out.appendSlice(alloc, op);
            try out.append(alloc, '\n');
        }
    }

    /// Draw a straight line segment from (x1, y1) to (x2, y2).
    pub fn line(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        x1: f64,
        y1: f64,
        x2: f64,
        y2: f64,
        style: PaintStyle,
    ): !void {
        try _.moveTo(alloc, out, x1, y1);
        try _.lineTo(alloc, out, x2, y2);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw a polyline/polycurve starting at (x, y) with relative deltas (matching jsPDF `lines`).
    pub fn lines(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        segments: []const []const f64,
        x: f64,
        y: f64,
        scale_x: f64,
        scale_y: f64,
        style: PaintStyle,
        closed: bool,
    ): !void {
        try _.moveTo(alloc, out, x, y);
        let cur_x = x;
        let cur_y = y;
        for (seg of segments) {
            if (seg.len == 2) {
                cur_x += seg[0] * scale_x;
                cur_y += seg[1] * scale_y;
                try _.lineTo(alloc, out, cur_x, cur_y);
            } else if (seg.len >= 6) {
                const cx1 = cur_x + seg[0] * scale_x;
                const cy1 = cur_y + seg[1] * scale_y;
                const cx2 = cur_x + seg[2] * scale_x;
                const cy2 = cur_y + seg[3] * scale_y;
                const ex = cur_x + seg[4] * scale_x;
                const ey = cur_y + seg[5] * scale_y;
                try _.curveTo(alloc, out, cx1, cy1, cx2, cy2, ex, ey);
                cur_x = ex;
                cur_y = ey;
            }
        }
        if (closed) try _.close(alloc, out);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw a rectangle at (x, y) with size (w, h).
    pub fn rect(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        style: PaintStyle,
    ): !void {
        try appendF2(alloc, out, _.sx(x));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sy(y));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, _.sx(w));
        try out.append(alloc, ' ');
        try appendF2(alloc, out, -_.sx(h));
        try out.appendSlice(alloc, " re\n");
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw a rounded rectangle at (x, y) with size (w, h) and corner radii (rx, ry).
    pub fn roundedRect(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        rx_in: f64,
        ry_in: f64,
        style: PaintStyle,
    ): !void {
        const rx = @min(@abs(rx_in), @abs(w) / 2.0);
        const ry = @min(@abs(ry_in), @abs(h) / 2.0);
        const kx = rx * BEZIER_ARC_KAPPA;
        const ky = ry * BEZIER_ARC_KAPPA;

        try _.moveTo(alloc, out, x + rx, y);
        try _.lineTo(alloc, out, x + w - rx, y);
        try _.curveTo(alloc, out, x + w - rx + kx, y, x + w, y + ry - ky, x + w, y + ry);
        try _.lineTo(alloc, out, x + w, y + h - ry);
        try _.curveTo(alloc, out, x + w, y + h - ry + ky, x + w - rx + kx, y + h, x + w - rx, y + h);
        try _.lineTo(alloc, out, x + rx, y + h);
        try _.curveTo(alloc, out, x + rx - kx, y + h, x, y + h - ry + ky, x, y + h - ry);
        try _.lineTo(alloc, out, x, y + ry);
        try _.curveTo(alloc, out, x, y + ry - ky, x + rx - kx, y, x + rx, y);
        try _.close(alloc, out);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw an ellipse centered at (cx, cy) with radii (rx, ry) using 4 cubic Bezier segments.
    pub fn ellipse(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        cx: f64,
        cy: f64,
        rx: f64,
        ry: f64,
        style: PaintStyle,
    ): !void {
        const lx = rx * BEZIER_ARC_KAPPA;
        const ly = ry * BEZIER_ARC_KAPPA;

        try _.moveTo(alloc, out, cx + rx, cy);
        try _.curveTo(alloc, out, cx + rx, cy - ly, cx + lx, cy - ry, cx, cy - ry);
        try _.curveTo(alloc, out, cx - lx, cy - ry, cx - rx, cy - ly, cx - rx, cy);
        try _.curveTo(alloc, out, cx - rx, cy + ly, cx - lx, cy + ry, cx, cy + ry);
        try _.curveTo(alloc, out, cx + lx, cy + ry, cx + rx, cy + ly, cx + rx, cy);
        try _.close(alloc, out);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw a circle centered at (cx, cy) with radius `r`.
    pub fn circle(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        cx: f64,
        cy: f64,
        r: f64,
        style: PaintStyle,
    ): !void {
        try _.ellipse(alloc, out, cx, cy, r, r, style);
    }

    /// Draw a triangle with vertices (x1, y1), (x2, y2), (x3, y3).
    pub fn triangle(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        x1: f64,
        y1: f64,
        x2: f64,
        y2: f64,
        x3: f64,
        y3: f64,
        style: PaintStyle,
    ): !void {
        try _.moveTo(alloc, out, x1, y1);
        try _.lineTo(alloc, out, x2, y2);
        try _.lineTo(alloc, out, x3, y3);
        try _.close(alloc, out);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Draw a closed polygon from a slice of 2D vertices.
    pub fn polygon(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        points: []const Point2D,
        style: PaintStyle,
    ): !void {
        if (points.len < 2) return;
        try _.moveTo(alloc, out, points[0].x, points[0].y);
        let i: usize = 1;
        while (i < points.len) {
            try _.lineTo(alloc, out, points[i].x, points[i].y);
            i += 1;
        }
        try _.close(alloc, out);
        try _.emitPaintStyle(alloc, out, style);
    }

    /// Emit a sequence of recorded `PathOp`s.
    pub fn emitPathOps(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ops: []const PathOp): !void {
        for (op of ops) {
            switch (op.kind) {
                .MoveTo => try _.moveTo(alloc, out, op.x1, op.y1),
                .LineTo => try _.lineTo(alloc, out, op.x1, op.y1),
                .CurveTo => try _.curveTo(alloc, out, op.x1, op.y1, op.x2, op.y2, op.x3, op.y3),
                .Close => try _.close(alloc, out),
            }
        }
    }
}

/// Registered Form XObject (reusable vector graphic group).
pub struct FormXObject {
    id: []u8,
    key: []u8,
    bbox: [4]f64,
    matrix: Matrix = Matrix.identity(),
    stream: []u8,
    object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.stream.len > 0) unsafe { alloc.free(_.stream); }
    }
}

/// Serialize a PDF ShadingPattern dictionary (Type 2 Axial or Type 3 Radial) with linear interpolation function.
pub fn serializeShadingPatternDict(alloc: std.mem.Allocator, pattern: ShadingPattern): ![]u8 {
    let out = OwnedBytes.init(alloc);

    const c0: [3]u8 = if (pattern.colors.len > 0) pattern.colors[0].color.toRgbBytes() else [ 0, 0, 0 ];
    const c1: [3]u8 = if (pattern.colors.len > 1) pattern.colors[pattern.colors.len - 1].color.toRgbBytes() else c0;

    try out.appendSlice("<< /Type /Pattern /PatternType 2 /Shading << /ShadingType ");
    const st = try std.fmt.allocPrint(alloc, "{d}", .{pattern.shading_type.pdfCode()});
    defer { unsafe { alloc.free(st); } }
    try out.appendSlice(st);
    try out.appendSlice(" /ColorSpace /DeviceRGB /Coords [");
    if (pattern.shading_type == .Axial) {
        const coords_s = try std.fmt.allocPrint(alloc, "{d:.3} {d:.3} {d:.3} {d:.3}", .{
            pattern.coords[0], pattern.coords[1], pattern.coords[2], pattern.coords[3],
        });
        defer { unsafe { alloc.free(coords_s); } }
        try out.appendSlice(coords_s);
    } else {
        const coords_s = try std.fmt.allocPrint(alloc, "{d:.3} {d:.3} {d:.3} {d:.3} {d:.3} {d:.3}", .{
            pattern.coords[0], pattern.coords[1], pattern.coords[2],
            pattern.coords[3], pattern.coords[4], pattern.coords[5],
        });
        defer { unsafe { alloc.free(coords_s); } }
        try out.appendSlice(coords_s);
    }
    try out.appendSlice("] /Extend [true true] /Function << /FunctionType 2 /Domain [0 1] /C0 [");
    const fn_s = try std.fmt.allocPrint(
        alloc,
        "{d:.3} {d:.3} {d:.3}] /C1 [{d:.3} {d:.3} {d:.3}] /N 1 >> >>",
        .{
            @as(f64, @floatFromInt(c0[0])) / 255.0,
            @as(f64, @floatFromInt(c0[1])) / 255.0,
            @as(f64, @floatFromInt(c0[2])) / 255.0,
            @as(f64, @floatFromInt(c1[0])) / 255.0,
            @as(f64, @floatFromInt(c1[1])) / 255.0,
            @as(f64, @floatFromInt(c1[2])) / 255.0,
        },
    );
    defer { unsafe { alloc.free(fn_s); } }
    try out.appendSlice(fn_s);

    if (!pattern.matrix.isIdentity()) {
        const m_str = try pattern.matrix.join(alloc, " ");
        defer { unsafe { alloc.free(m_str); } }
        try out.appendSlice(" /Matrix [");
        try out.appendSlice(m_str);
        try out.appendByte(']');
    }
    try out.appendSlice(" >>");
    return out.toOwnedSlice();
}

/// Serialize a PDF TilingPattern dictionary header.
pub fn serializeTilingPatternDict(alloc: std.mem.Allocator, pattern: TilingPattern): ![]u8 {
    const m_str = try pattern.matrix.join(alloc, " ");
    defer { unsafe { alloc.free(m_str); } }
    return std.fmt.allocPrint(
        alloc,
        "<< /Type /Pattern /PatternType 1 /PaintType {d} /TilingType {d} /BBox [{d:.3} {d:.3} {d:.3} {d:.3}] /XStep {d:.3} /YStep {d:.3} /Matrix [{s}] /Resources << >> /Length {d} >>",
        .{
            pattern.paint_type,
            pattern.tiling_type,
            pattern.bounding_box[0],
            pattern.bounding_box[1],
            pattern.bounding_box[2],
            pattern.bounding_box[3],
            pattern.x_step,
            pattern.y_step,
            m_str,
            pattern.stream.len,
        },
    );
}

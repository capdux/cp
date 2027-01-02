// Pure CP port of jsPDF 4.2.1 HTML5 Canvas 2D Context emulation (Context2D) on top of JsPDF.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Color,
    Matrix,
    GState,
    LineCapStyle,
    LineJoinStyle,
    PaintStyle,
    TextAlign,
    TextBaseline,
    TextOptions,
    TextRenderingMode,
    JsPdfError,
    clampF64,
} from "./types.cp";
import { parseColor } from "./utils.cp";
import { parseCssFont } from "./font.cp";
import { PathOp, PathOpKind, BEZIER_ARC_KAPPA } from "./graphics.cp";
import { JsPDF } from "./pdfCore.cp";

/// HTML5 Canvas 2D `TextMetrics` returned by `measureText`.
pub struct TextMetrics {
    width: f64,
}

/// Saved Canvas 2D context state snapshot (`save` / `restore`).
pub struct Context2DState {
    fill_style: Color = Color.black(),
    stroke_style: Color = Color.black(),
    line_width: f64 = 1.0,
    line_cap: LineCapStyle = LineCapStyle.Butt,
    line_join: LineJoinStyle = LineJoinStyle.Miter,
    miter_limit: f64 = 10.0,
    line_dash_offset: f64 = 0.0,
    global_alpha: f64 = 1.0,
    font_family: []const u8 = "helvetica",
    font_style: []const u8 = "normal",
    font_size_px: f64 = 10.0,
    text_align: TextAlign = TextAlign.Left,
    text_baseline: TextBaseline = TextBaseline.Alphabetic,
    transform: Matrix = Matrix.identity(),
}

/// HTML5 Canvas 2D Context emulation backed by `JsPDF` (matching jsPDF `context2d` module).
pub struct Context2D {
    doc: *JsPDF,
    state: Context2DState = Context2DState{},
    stack: ManagedVec<Context2DState>,
    path: ManagedVec<PathOp>,
    line_dash: ManagedVec<f64>,
    cur_x: f64 = 0.0,
    cur_y: f64 = 0.0,
    subpath_start_x: f64 = 0.0,
    subpath_start_y: f64 = 0.0,
    has_current_point: bool = false,
    auto_paging: bool = false,
    page_wrap_x_enabled: bool = false,
    page_wrap_y_enabled: bool = false,

    pub static fn init(doc: *JsPDF): Context2D {
        return .{
            .doc = doc,
            .stack = ManagedVec<Context2DState>.init(doc.alloc),
            .path = ManagedVec<PathOp>.init(doc.alloc),
            .line_dash = ManagedVec<f64>.init(doc.alloc),
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit();
        _.path.deinit();
        _.line_dash.deinit();
    }

    // -----------------------------------------------------------------------
    // State Stack (save, restore)
    // -----------------------------------------------------------------------

    pub fn save(*_): !void {
        try _.stack.push(_.state);
        try _.doc.saveGraphicsState();
    }

    pub fn restore(*_): !void {
        if (_.stack.items.len > 0) {
            _.state = _.stack.pop().?;
        }
        try _.doc.restoreGraphicsState();
    }

    // -----------------------------------------------------------------------
    // Style Setters (fillStyle, strokeStyle, lineWidth, lineCap, lineJoin, font, globalAlpha)
    // -----------------------------------------------------------------------

    pub fn setFillStyle(*_, css_color: []const u8) {
        if (c := parseColor(css_color)) {
            _.state.fill_style = c;
        }
    }

    pub fn setFillColor(*_, color: Color) {
        _.state.fill_style = color;
    }

    pub fn setStrokeStyle(*_, css_color: []const u8) {
        if (c := parseColor(css_color)) {
            _.state.stroke_style = c;
        }
    }

    pub fn setStrokeColor(*_, color: Color) {
        _.state.stroke_style = color;
    }

    pub fn setLineWidth(*_, width: f64) {
        if (width > 0.0) _.state.line_width = width;
    }

    pub fn setLineCap(*_, cap: LineCapStyle) {
        _.state.line_cap = cap;
    }

    pub fn setLineJoin(*_, join: LineJoinStyle) {
        _.state.line_join = join;
    }

    pub fn setMiterLimit(*_, limit: f64) {
        if (limit > 0.0) _.state.miter_limit = limit;
    }

    pub fn setGlobalAlpha(*_, alpha: f64) {
        _.state.global_alpha = clampF64(alpha, 0.0, 1.0);
    }

    pub fn setFont(*_, css_font: []const u8) {
        const parsed = parseCssFont(css_font);
        _.state.font_family = parsed.family;
        _.state.font_style = parsed.style;
        _.state.font_size_px = parsed.size_px;
    }

    pub fn setTextAlign(*_, align: TextAlign) {
        _.state.text_align = align;
    }

    pub fn setTextBaseline(*_, baseline: TextBaseline) {
        _.state.text_baseline = baseline;
    }

    pub fn setLineDash(*_, segments: []const f64): !void {
        _.line_dash.clearRetainingCapacity();
        try _.line_dash.appendSlice(segments);
    }

    pub fn getLineDash(): []const f64 {
        return _.line_dash.items;
    }

    pub fn setLineDashOffset(*_, offset: f64) {
        _.state.line_dash_offset = offset;
    }

    // -----------------------------------------------------------------------
    // 2D Transforms (translate, rotate, scale, transform, setTransform, resetTransform)
    // -----------------------------------------------------------------------

    pub fn translate(*_, tx: f64, ty: f64) {
        _.state.transform = _.state.transform.multiply(Matrix.translation(tx, ty));
    }

    pub fn rotate(*_, angle_rad: f64) {
        _.state.transform = _.state.transform.multiply(Matrix.rotation(angle_rad));
    }

    pub fn scale(*_, sx: f64, sy: f64) {
        _.state.transform = _.state.transform.multiply(Matrix.scaling(sx, sy));
    }

    pub fn transform(*_, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64) {
        _.state.transform = _.state.transform.multiply(Matrix.init(a, b, c, d, e, f));
    }

    pub fn setTransform(*_, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64) {
        _.state.transform = Matrix.init(a, b, c, d, e, f);
    }

    pub fn resetTransform(*_) {
        _.state.transform = Matrix.identity();
    }

    fn mapPoint(x: f64, y: f64): [2]f64 {
        return _.state.transform.applyToPoint(x, y);
    }

    // -----------------------------------------------------------------------
    // Path Construction (beginPath, closePath, moveTo, lineTo, quadraticCurveTo, bezierCurveTo, arc, arcTo, ellipse, rect)
    // -----------------------------------------------------------------------

    pub fn beginPath(*_) {
        _.path.clearRetainingCapacity();
        _.has_current_point = false;
    }

    pub fn closePath(*_): !void {
        try _.path.push(.{ .kind = .Close });
        _.cur_x = _.subpath_start_x;
        _.cur_y = _.subpath_start_y;
    }

    pub fn moveTo(*_, x: f64, y: f64): !void {
        const pt = _.mapPoint(x, y);
        try _.path.push(.{ .kind = .MoveTo, .x1 = pt[0], .y1 = pt[1] });
        _.cur_x = x;
        _.cur_y = y;
        _.subpath_start_x = x;
        _.subpath_start_y = y;
        _.has_current_point = true;
    }

    pub fn lineTo(*_, x: f64, y: f64): !void {
        if (!_.has_current_point) {
            try _.moveTo(x, y);
            return;
        }
        const pt = _.mapPoint(x, y);
        try _.path.push(.{ .kind = .LineTo, .x1 = pt[0], .y1 = pt[1] });
        _.cur_x = x;
        _.cur_y = y;
    }

    /// Quadratic Bezier curve elevated to exact cubic Bezier curve.
    pub fn quadraticCurveTo(*_, cpx: f64, cpy: f64, x: f64, y: f64): !void {
        const x0 = _.cur_x;
        const y0 = _.cur_y;
        const cp1x = x0 + (2.0 / 3.0) * (cpx - x0);
        const cp1y = y0 + (2.0 / 3.0) * (cpy - y0);
        const cp2x = x + (2.0 / 3.0) * (cpx - x);
        const cp2y = y + (2.0 / 3.0) * (cpy - y);
        try _.bezierCurveTo(cp1x, cp1y, cp2x, cp2y, x, y);
    }

    pub fn bezierCurveTo(*_, cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): !void {
        const p1 = _.mapPoint(cp1x, cp1y);
        const p2 = _.mapPoint(cp2x, cp2y);
        const p3 = _.mapPoint(x, y);
        try _.path.push(.{
            .kind = .CurveTo,
            .x1 = p1[0],
            .y1 = p1[1],
            .x2 = p2[0],
            .y2 = p2[1],
            .x3 = p3[0],
            .y3 = p3[1],
        });
        _.cur_x = x;
        _.cur_y = y;
        _.has_current_point = true;
    }

    /// Circular arc centered at (x, y) with radius `r` from `start_angle` to `end_angle` (radians).
    pub fn arc(*_, x: f64, y: f64, r: f64, start_angle: f64, end_angle: f64, counterclockwise: bool): !void {
        try _.ellipse(x, y, r, r, 0.0, start_angle, end_angle, counterclockwise);
    }

    /// Elliptical arc approximated with cubic Bezier segments (max 90 degrees per segment).
    pub fn ellipse(
        *_,
        cx: f64,
        cy: f64,
        rx: f64,
        ry: f64,
        rotation: f64,
        start_angle_in: f64,
        end_angle_in: f64,
        counterclockwise: bool,
    ): !void {
        if (rx <= 0.0 or ry <= 0.0) return;
        const two_pi = 2.0 * std.math.pi;
        let start_a = start_angle_in;
        let end_a = end_angle_in;

        if (!counterclockwise) {
            if (end_a - start_a >= two_pi) {
                end_a = start_a + two_pi;
            } else {
                while (end_a < start_a) end_a += two_pi;
            }
        } else {
            if (start_a - end_a >= two_pi) {
                end_a = start_a - two_pi;
            } else {
                while (end_a > start_a) end_a -= two_pi;
            }
        }

        const total_sweep = end_a - start_a;
        const abs_sweep = @abs(total_sweep);
        if (abs_sweep < 1e-9) return;

        const seg_count: usize = @max(@as(usize, @intFromFloat(@ceil(abs_sweep / (std.math.pi / 2.0)))), 1);
        const seg_angle = total_sweep / @as(f64, @floatFromInt(seg_count));
        const alpha = (4.0 / 3.0) * @tan(seg_angle / 4.0);
        const cos_rot = @cos(rotation);
        const sin_rot = @sin(rotation);

        let cur_a = start_a;
        let i: usize = 0;
        while (i < seg_count) {
            const next_a = cur_a + seg_angle;
            const c1 = @cos(cur_a);
            const s1 = @sin(cur_a);
            const c2 = @cos(next_a);
            const s2 = @sin(next_a);

            const sx_local = rx * c1;
            const sy_local = ry * s1;
            const ex_local = rx * c2;
            const ey_local = ry * s2;

            const cp1x_local = sx_local - alpha * rx * s1;
            const cp1y_local = sy_local + alpha * ry * c1;
            const cp2x_local = ex_local + alpha * rx * s2;
            const cp2y_local = ey_local - alpha * ry * c2;

            const sx_w = cx + sx_local * cos_rot - sy_local * sin_rot;
            const sy_w = cy + sx_local * sin_rot + sy_local * cos_rot;
            const cp1x_w = cx + cp1x_local * cos_rot - cp1y_local * sin_rot;
            const cp1y_w = cy + cp1x_local * sin_rot + cp1y_local * cos_rot;
            const cp2x_w = cx + cp2x_local * cos_rot - cp2y_local * sin_rot;
            const cp2y_w = cy + cp2x_local * sin_rot + cp2y_local * cos_rot;
            const ex_w = cx + ex_local * cos_rot - ey_local * sin_rot;
            const ey_w = cy + ex_local * sin_rot + ey_local * cos_rot;

            if (i == 0) {
                if (!_.has_current_point) {
                    try _.moveTo(sx_w, sy_w);
                } else {
                    try _.lineTo(sx_w, sy_w);
                }
            }
            try _.bezierCurveTo(cp1x_w, cp1y_w, cp2x_w, cp2y_w, ex_w, ey_w);
            cur_a = next_a;
            i += 1;
        }
    }

    /// Canvas 2D `arcTo(x1, y1, x2, y2, radius)`.
    pub fn arcTo(*_, x1: f64, y1: f64, x2: f64, y2: f64, radius: f64): !void {
        if (!_.has_current_point or radius <= 0.0) {
            try _.lineTo(x1, y1);
            return;
        }
        const x0 = _.cur_x;
        const y0 = _.cur_y;
        const dx1 = x0 - x1;
        const dy1 = y0 - y1;
        const dx2 = x2 - x1;
        const dy2 = y2 - y1;
        const len1 = @sqrt(dx1 * dx1 + dy1 * dy1);
        const len2 = @sqrt(dx2 * dx2 + dy2 * dy2);
        if (len1 < 1e-9 or len2 < 1e-9) {
            try _.lineTo(x1, y1);
            return;
        }
        const ux1 = dx1 / len1;
        const uy1 = dy1 / len1;
        const ux2 = dx2 / len2;
        const uy2 = dy2 / len2;
        const cross = ux1 * uy2 - uy1 * ux2;
        if (@abs(cross) < 1e-9) {
            try _.lineTo(x1, y1);
            return;
        }
        const dot = clampF64(ux1 * ux2 + uy1 * uy2, -1.0, 1.0);
        const half_angle = std.math.acos(dot) / 2.0;
        const dist = radius / @tan(half_angle);
        const t1x = x1 + ux1 * dist;
        const t1y = y1 + uy1 * dist;
        const t2x = x1 + ux2 * dist;
        const t2y = y1 + uy2 * dist;

        const sign: f64 = if (cross > 0.0) 1.0 else -1.0;
        const cx = t1x - uy1 * radius * sign;
        const cy = t1y + ux1 * radius * sign;

        const start_a = std.math.atan2(t1y - cy, t1x - cx);
        const end_a = std.math.atan2(t2y - cy, t2x - cx);
        try _.lineTo(t1x, t1y);
        try _.arc(cx, cy, radius, start_a, end_a, cross > 0.0);
    }

    pub fn rect(*_, x: f64, y: f64, w: f64, h: f64): !void {
        try _.moveTo(x, y);
        try _.lineTo(x + w, y);
        try _.lineTo(x + w, y + h);
        try _.lineTo(x, y + h);
        try _.closePath();
    }

    // -----------------------------------------------------------------------
    // Painting Operations (fill, stroke, clip, fillRect, strokeRect, clearRect)
    // -----------------------------------------------------------------------

    fn applyStrokeState(*_): !void {
        try _.doc.setDrawColor(_.state.stroke_style);
        try _.doc.setLineWidth(_.state.line_width);
        try _.doc.setLineCap(_.state.line_cap);
        try _.doc.setLineJoin(_.state.line_join);
        try _.doc.setLineMiterLimit(_.state.miter_limit);
        if (_.line_dash.items.len > 0) {
            try _.doc.setLineDashPattern(_.line_dash.items, _.state.line_dash_offset);
        }
        if (_.state.global_alpha < 0.999) {
            try _.doc.setGState(GState.withOpacity(_.state.global_alpha, _.state.global_alpha));
        }
    }

    fn applyFillState(*_): !void {
        try _.doc.setFillColor(_.state.fill_style);
        if (_.state.global_alpha < 0.999) {
            try _.doc.setGState(GState.withOpacity(_.state.global_alpha, _.state.global_alpha));
        }
    }

    pub fn stroke(*_): !void {
        if (_.path.items.len == 0) return;
        try _.applyStrokeState();
        try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), _.path.items);
        try _.doc.stroke();
    }

    pub fn fill(*_): !void {
        if (_.path.items.len == 0) return;
        try _.applyFillState();
        try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), _.path.items);
        try _.doc.fill();
    }

    pub fn fillEvenOdd(*_): !void {
        if (_.path.items.len == 0) return;
        try _.applyFillState();
        try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), _.path.items);
        try _.doc.graphics.fillEvenOdd(_.doc.alloc, _.doc.currentPageStream());
    }

    pub fn clip(*_): !void {
        if (_.path.items.len == 0) return;
        try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), _.path.items);
        try _.doc.clip();
    }

    pub fn fillRect(*_, x: f64, y: f64, w: f64, h: f64): !void {
        try _.applyFillState();
        if (_.state.transform.isIdentity()) {
            try _.doc.rect(x, y, w, h, PaintStyle.Fill);
        } else {
            let rect_ops = ManagedVec<PathOp>.init(_.doc.alloc);
            const p0 = _.mapPoint(x, y);
            const p1 = _.mapPoint(x + w, y);
            const p2 = _.mapPoint(x + w, y + h);
            const p3 = _.mapPoint(x, y + h);
            try rect_ops.push(.{ .kind = .MoveTo, .x1 = p0[0], .y1 = p0[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p1[0], .y1 = p1[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p2[0], .y1 = p2[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p3[0], .y1 = p3[1] });
            try rect_ops.push(.{ .kind = .Close });
            try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), rect_ops.items);
            try _.doc.fill();
        }
    }

    pub fn strokeRect(*_, x: f64, y: f64, w: f64, h: f64): !void {
        try _.applyStrokeState();
        if (_.state.transform.isIdentity()) {
            try _.doc.rect(x, y, w, h, PaintStyle.Stroke);
        } else {
            let rect_ops = ManagedVec<PathOp>.init(_.doc.alloc);
            const p0 = _.mapPoint(x, y);
            const p1 = _.mapPoint(x + w, y);
            const p2 = _.mapPoint(x + w, y + h);
            const p3 = _.mapPoint(x, y + h);
            try rect_ops.push(.{ .kind = .MoveTo, .x1 = p0[0], .y1 = p0[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p1[0], .y1 = p1[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p2[0], .y1 = p2[1] });
            try rect_ops.push(.{ .kind = .LineTo, .x1 = p3[0], .y1 = p3[1] });
            try rect_ops.push(.{ .kind = .Close });
            try _.doc.graphics.emitPathOps(_.doc.alloc, _.doc.currentPageStream(), rect_ops.items);
            try _.doc.stroke();
        }
    }

    pub fn clearRect(*_, x: f64, y: f64, w: f64, h: f64): !void {
        try _.doc.setFillColor(Color.white());
        try _.doc.rect(x, y, w, h, PaintStyle.Fill);
    }

    // -----------------------------------------------------------------------
    // Text Rendering & Measurement (fillText, strokeText, measureText)
    // -----------------------------------------------------------------------

    fn applyTextState(*_) {
        * = _.doc.setFont(_.state.font_family, _.state.font_style);
        // Convert CSS px to PDF pt (1px = 0.75pt)
        _.doc.setFontSize(_.state.font_size_px * 0.75);
        _.doc.setTextColor(_.state.fill_style);
    }

    pub fn fillText(*_, text_str: []const u8, x: f64, y: f64, max_width: f64): !void {
        _.applyTextState();
        const pt = _.mapPoint(x, y);
        let opts = TextOptions{};
        opts.align = _.state.text_align;
        opts.baseline = _.state.text_baseline;
        opts.max_width = max_width;
        opts.rendering_mode = TextRenderingMode.Fill;
        try _.doc.text(text_str, pt[0], pt[1], opts);
    }

    pub fn strokeText(*_, text_str: []const u8, x: f64, y: f64, max_width: f64): !void {
        _.applyTextState();
        try _.doc.setDrawColor(_.state.stroke_style);
        try _.doc.setLineWidth(_.state.line_width);
        const pt = _.mapPoint(x, y);
        let opts = TextOptions{};
        opts.align = _.state.text_align;
        opts.baseline = _.state.text_baseline;
        opts.max_width = max_width;
        opts.rendering_mode = TextRenderingMode.Stroke;
        try _.doc.text(text_str, pt[0], pt[1], opts);
    }

    pub fn measureText(*_, text_str: []const u8): TextMetrics {
        _.applyTextState();
        return .{ .width = _.doc.getTextWidth(text_str) };
    }

    pub fn drawImage(*_, raw_bytes: []const u8, x: f64, y: f64, w: f64, h: f64): !void {
        const pt = _.mapPoint(x, y);
        try _.doc.addImage(raw_bytes, pt[0], pt[1], w, h, "");
    }
}

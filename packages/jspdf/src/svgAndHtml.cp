// Pure CP port of jsPDF 4.2.1 SVG path (`d`) parser, SVG transform parser, HTML-to-PDF layout helper, and XMP metadata builder.
const std = @import("std");
import {
    Color,
    Matrix,
    PaintStyle,
    TextOptions,
    JsPdfError,
    clampF64,
} from "./types.cp";
import { parseColor, escapeXml } from "./utils.cp";
import { PathOp, PathOpKind } from "./graphics.cp";
import { JsPDF } from "./pdfCore.cp";

// ---------------------------------------------------------------------------
// SVG Path (`d` attribute) Tokenizer & Parser (M/m/L/l/H/h/V/v/C/c/S/s/Q/q/T/t/A/a/Z/z)
// ---------------------------------------------------------------------------

struct SvgNumberScanner {
    src: []const u8,
    pos: usize = 0,

    fn skipWsAndCommas(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == ',') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peekCommand(*_): u8? {
        _.skipWsAndCommas();
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        if ((c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z')) {
            return c;
        }
        return null;
    }

    fn nextNumber(*_): f64? {
        _.skipWsAndCommas();
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        if (_.src[_.pos] == '+' or _.src[_.pos] == '-') _.pos += 1;
        let has_digits = false;
        while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
            has_digits = true;
            _.pos += 1;
        }
        if (_.pos < _.src.len and _.src[_.pos] == '.') {
            _.pos += 1;
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                has_digits = true;
                _.pos += 1;
            }
        }
        if (!has_digits) {
            _.pos = start;
            return null;
        }
        if (_.pos < _.src.len and (_.src[_.pos] == 'e' or _.src[_.pos] == 'E')) {
            const exp_start = _.pos;
            _.pos += 1;
            if (_.pos < _.src.len and (_.src[_.pos] == '+' or _.src[_.pos] == '-')) _.pos += 1;
            let exp_digits = false;
            while (_.pos < _.src.len and _.src[_.pos] >= '0' and _.src[_.pos] <= '9') {
                exp_digits = true;
                _.pos += 1;
            }
            if (!exp_digits) _.pos = exp_start;
        }
        return std.fmt.parseFloat(f64, _.src[start.._.pos]) catch null;
    }

    fn nextFlag(*_): bool? {
        _.skipWsAndCommas();
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        if (c == '0') {
            _.pos += 1;
            return false;
        }
        if (c == '1') {
            _.pos += 1;
            return true;
        }
        return null;
    }
}

/// Parse an SVG path `d` attribute string into normalized absolute PDF `PathOp`s (MoveTo, LineTo, CurveTo, Close).
pub fn parseSvgPath(alloc: std.mem.Allocator, d_attr: []const u8): ![]PathOp {
    let ops = std.ArrayListUnmanaged(PathOp).empty;
    errdefer ops.deinit(alloc);

    let sc = SvgNumberScanner{ .src = d_attr };
    let cmd: u8 = 0;
    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;
    let last_ctrl_x: f64 = 0.0;
    let last_ctrl_y: f64 = 0.0;
    let last_cmd: u8 = 0;

    while (sc.pos < sc.src.len) {
        if (next_c := sc.peekCommand()) {
            cmd = next_c;
            sc.pos += 1;
        } else if (cmd == 0) {
            break;
        }

        switch (cmd) {
            'M', 'm' => {
                const nx = sc.nextNumber() orelse break;
                const ny = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                if (cmd == 'm') {
                    cur_x += nx;
                    cur_y += ny;
                } else {
                    cur_x = nx;
                    cur_y = ny;
                }
                start_x = cur_x;
                start_y = cur_y;
                try ops.append(alloc, .{ .kind = .MoveTo, .x1 = cur_x, .y1 = cur_y });
                last_cmd = cmd;
                // Subsequent coordinate pairs after M/m are treated as implicit L/l
                cmd = if (cmd == 'm') 'l' else 'L';
            },
            'L', 'l' => {
                const nx = sc.nextNumber() orelse break;
                const ny = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                if (cmd == 'l') {
                    cur_x += nx;
                    cur_y += ny;
                } else {
                    cur_x = nx;
                    cur_y = ny;
                }
                try ops.append(alloc, .{ .kind = .LineTo, .x1 = cur_x, .y1 = cur_y });
                last_cmd = cmd;
            },
            'H', 'h' => {
                const nx = sc.nextNumber() orelse break;
                cur_x = if (cmd == 'h') cur_x + nx else nx;
                try ops.append(alloc, .{ .kind = .LineTo, .x1 = cur_x, .y1 = cur_y });
                last_cmd = cmd;
            },
            'V', 'v' => {
                const ny = sc.nextNumber() orelse break;
                cur_y = if (cmd == 'v') cur_y + ny else ny;
                try ops.append(alloc, .{ .kind = .LineTo, .x1 = cur_x, .y1 = cur_y });
                last_cmd = cmd;
            },
            'C', 'c' => {
                const x1 = sc.nextNumber() orelse break;
                const y1 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const x2 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const y2 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const x3 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const y3 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const ax1 = if (cmd == 'c') cur_x + x1 else x1;
                const ay1 = if (cmd == 'c') cur_y + y1 else y1;
                const ax2 = if (cmd == 'c') cur_x + x2 else x2;
                const ay2 = if (cmd == 'c') cur_y + y2 else y2;
                const ax3 = if (cmd == 'c') cur_x + x3 else x3;
                const ay3 = if (cmd == 'c') cur_y + y3 else y3;
                try ops.append(alloc, .{ .kind = .CurveTo, .x1 = ax1, .y1 = ay1, .x2 = ax2, .y2 = ay2, .x3 = ax3, .y3 = ay3 });
                last_ctrl_x = ax2;
                last_ctrl_y = ay2;
                cur_x = ax3;
                cur_y = ay3;
                last_cmd = cmd;
            },
            'S', 's' => {
                const x2 = sc.nextNumber() orelse break;
                const y2 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const x3 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const y3 = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const reflect = last_cmd == 'C' or last_cmd == 'c' or last_cmd == 'S' or last_cmd == 's';
                const ax1 = if (reflect) 2.0 * cur_x - last_ctrl_x else cur_x;
                const ay1 = if (reflect) 2.0 * cur_y - last_ctrl_y else cur_y;
                const ax2 = if (cmd == 's') cur_x + x2 else x2;
                const ay2 = if (cmd == 's') cur_y + y2 else y2;
                const ax3 = if (cmd == 's') cur_x + x3 else x3;
                const ay3 = if (cmd == 's') cur_y + y3 else y3;
                try ops.append(alloc, .{ .kind = .CurveTo, .x1 = ax1, .y1 = ay1, .x2 = ax2, .y2 = ay2, .x3 = ax3, .y3 = ay3 });
                last_ctrl_x = ax2;
                last_ctrl_y = ay2;
                cur_x = ax3;
                cur_y = ay3;
                last_cmd = cmd;
            },
            'Q', 'q' => {
                const qx = sc.nextNumber() orelse break;
                const qy = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const ex = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const ey = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const cpx = if (cmd == 'q') cur_x + qx else qx;
                const cpy = if (cmd == 'q') cur_y + qy else qy;
                const aex = if (cmd == 'q') cur_x + ex else ex;
                const aey = if (cmd == 'q') cur_y + ey else ey;
                const cp1x = cur_x + (2.0 / 3.0) * (cpx - cur_x);
                const cp1y = cur_y + (2.0 / 3.0) * (cpy - cur_y);
                const cp2x = aex + (2.0 / 3.0) * (cpx - aex);
                const cp2y = aey + (2.0 / 3.0) * (cpy - aey);
                try ops.append(alloc, .{ .kind = .CurveTo, .x1 = cp1x, .y1 = cp1y, .x2 = cp2x, .y2 = cp2y, .x3 = aex, .y3 = aey });
                last_ctrl_x = cpx;
                last_ctrl_y = cpy;
                cur_x = aex;
                cur_y = aey;
                last_cmd = cmd;
            },
            'T', 't' => {
                const ex = sc.nextNumber() orelse break;
                const ey = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const reflect = last_cmd == 'Q' or last_cmd == 'q' or last_cmd == 'T' or last_cmd == 't';
                const cpx = if (reflect) 2.0 * cur_x - last_ctrl_x else cur_x;
                const cpy = if (reflect) 2.0 * cur_y - last_ctrl_y else cur_y;
                const aex = if (cmd == 't') cur_x + ex else ex;
                const aey = if (cmd == 't') cur_y + ey else ey;
                const cp1x = cur_x + (2.0 / 3.0) * (cpx - cur_x);
                const cp1y = cur_y + (2.0 / 3.0) * (cpy - cur_y);
                const cp2x = aex + (2.0 / 3.0) * (cpx - aex);
                const cp2y = aey + (2.0 / 3.0) * (cpy - aey);
                try ops.append(alloc, .{ .kind = .CurveTo, .x1 = cp1x, .y1 = cp1y, .x2 = cp2x, .y2 = cp2y, .x3 = aex, .y3 = aey });
                last_ctrl_x = cpx;
                last_ctrl_y = cpy;
                cur_x = aex;
                cur_y = aey;
                last_cmd = cmd;
            },
            'A', 'a' => {
                const rx_in = sc.nextNumber() orelse break;
                const ry_in = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const x_rot = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const large_arc = sc.nextFlag() orelse return JsPdfError.InvalidSvgPath;
                const sweep = sc.nextFlag() orelse return JsPdfError.InvalidSvgPath;
                const ex_in = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const ey_in = sc.nextNumber() orelse return JsPdfError.InvalidSvgPath;
                const aex = if (cmd == 'a') cur_x + ex_in else ex_in;
                const aey = if (cmd == 'a') cur_y + ey_in else ey_in;
                try appendSvgArcBeziers(alloc, &ops, cur_x, cur_y, rx_in, ry_in, x_rot, large_arc, sweep, aex, aey);
                cur_x = aex;
                cur_y = aey;
                last_cmd = cmd;
            },
            'Z', 'z' => {
                try ops.append(alloc, .{ .kind = .Close });
                cur_x = start_x;
                cur_y = start_y;
                last_cmd = cmd;
                cmd = 0;
            },
            else => return JsPdfError.InvalidSvgPath,
        }
    }
    return ops.toOwnedSlice(alloc);
}

/// Convert SVG endpoint-parameterized elliptical arc to cubic Bezier segments (W3C SVG 1.1 F.6.5).
fn appendSvgArcBeziers(
    alloc: std.mem.Allocator,
    ops: *std.ArrayListUnmanaged(PathOp),
    x1: f64,
    y1: f64,
    rx_in: f64,
    ry_in: f64,
    x_axis_rot_deg: f64,
    large_arc: bool,
    sweep: bool,
    x2: f64,
    y2: f64,
): !void {
    if (@abs(x1 - x2) < 1e-9 and @abs(y1 - y2) < 1e-9) return;
    let rx = @abs(rx_in);
    let ry = @abs(ry_in);
    if (rx < 1e-9 or ry < 1e-9) {
        try ops.append(alloc, .{ .kind = .LineTo, .x1 = x2, .y1 = y2 });
        return;
    }

    const phi = x_axis_rot_deg * std.math.pi / 180.0;
    const cos_phi = @cos(phi);
    const sin_phi = @sin(phi);

    const dx2 = (x1 - x2) / 2.0;
    const dy2 = (y1 - y2) / 2.0;
    const x1p = cos_phi * dx2 + sin_phi * dy2;
    const y1p = -sin_phi * dx2 + cos_phi * dy2;

    // Ensure radii are large enough
    const lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1.0) {
        const s = @sqrt(lambda);
        rx *= s;
        ry *= s;
    }

    const rx2 = rx * rx;
    const ry2 = ry * ry;
    const x1p2 = x1p * x1p;
    const y1p2 = y1p * y1p;
    const denom = rx2 * y1p2 + ry2 * x1p2;
    let num = rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2;
    if (num < 0.0) num = 0.0;
    const coef = (if (large_arc == sweep) @as(f64, -1.0) else @as(f64, 1.0)) * @sqrt(if (denom > 1e-12) num / denom else 0.0);

    const cxp = coef * (rx * y1p / ry);
    const cyp = coef * -(ry * x1p / rx);

    const cx = cos_phi * cxp - sin_phi * cyp + (x1 + x2) / 2.0;
    const cy = sin_phi * cxp + cos_phi * cyp + (y1 + y2) / 2.0;

    const ux = (x1p - cxp) / rx;
    const uy = (y1p - cyp) / ry;
    const vx = (-x1p - cxp) / rx;
    const vy = (-y1p - cyp) / ry;

    const theta1 = vectorAngle(1.0, 0.0, ux, uy);
    let dtheta = vectorAngle(ux, uy, vx, vy);
    if (!sweep and dtheta > 0.0) {
        dtheta -= 2.0 * std.math.pi;
    } else if (sweep and dtheta < 0.0) {
        dtheta += 2.0 * std.math.pi;
    }

    const segs: usize = @max(@as(usize, @intFromFloat(@ceil(@abs(dtheta) / (std.math.pi / 2.0)))), 1);
    const delta = dtheta / @as(f64, @floatFromInt(segs));
    const t = (4.0 / 3.0) * @tan(delta / 4.0);

    let a1 = theta1;
    let i: usize = 0;
    while (i < segs) {
        const a2 = a1 + delta;
        const c1 = @cos(a1);
        const s1 = @sin(a1);
        const c2 = @cos(a2);
        const s2 = @sin(a2);

        const p1x = rx * (c1 - t * s1);
        const p1y = ry * (s1 + t * c1);
        const p2x = rx * (c2 + t * s2);
        const p2y = ry * (s2 - t * c2);
        const p3x = rx * c2;
        const p3y = ry * s2;

        try ops.append(alloc, .{
            .kind = .CurveTo,
            .x1 = cx + cos_phi * p1x - sin_phi * p1y,
            .y1 = cy + sin_phi * p1x + cos_phi * p1y,
            .x2 = cx + cos_phi * p2x - sin_phi * p2y,
            .y2 = cy + sin_phi * p2x + cos_phi * p2y,
            .x3 = cx + cos_phi * p3x - sin_phi * p3y,
            .y3 = cy + sin_phi * p3x + cos_phi * p3y,
        });
        a1 = a2;
        i += 1;
    }
}

fn vectorAngle(ux: f64, uy: f64, vx: f64, vy: f64): f64 {
    const len_u = @sqrt(ux * ux + uy * uy);
    const len_v = @sqrt(vx * vx + vy * vy);
    const dot = clampF64((ux * vx + uy * vy) / @max(len_u * len_v, 1e-12), -1.0, 1.0);
    const sign: f64 = if (ux * vy - uy * vx < 0.0) -1.0 else 1.0;
    return sign * std.math.acos(dot);
}

/// Render an SVG path `d` attribute directly onto a `JsPDF` document with optional offset, scale, and PaintStyle.
pub fn renderSvgPath(
    doc: *JsPDF,
    d_attr: []const u8,
    offset_x: f64,
    offset_y: f64,
    scale_x: f64,
    scale_y: f64,
    style: PaintStyle,
): !void {
    const ops = try parseSvgPath(doc.alloc, d_attr);
    defer doc.alloc.free(ops);

    let transformed = try doc.alloc.alloc(PathOp, ops.len);
    defer doc.alloc.free(transformed);

    let i: usize = 0;
    while (i < ops.len) {
        let op = ops[i];
        op.x1 = offset_x + op.x1 * scale_x;
        op.y1 = offset_y + op.y1 * scale_y;
        op.x2 = offset_x + op.x2 * scale_x;
        op.y2 = offset_y + op.y2 * scale_y;
        op.x3 = offset_x + op.x3 * scale_x;
        op.y3 = offset_y + op.y3 * scale_y;
        transformed[i] = op;
        i += 1;
    }

    try doc.graphics.emitPathOps(doc.alloc, doc.currentPageStream(), transformed);
    try doc.graphics.emitPaintStyle(doc.alloc, doc.currentPageStream(), style);
}

/// Parse an SVG `transform` attribute string (`translate`, `scale`, `rotate`, `skewX`, `skewY`, `matrix`).
pub fn parseSvgTransform(transform_attr: []const u8): Matrix {
    let result = Matrix.identity();
    let pos: usize = 0;
    while (pos < transform_attr.len) {
        while (pos < transform_attr.len and (transform_attr[pos] == ' ' or transform_attr[pos] == ',' or transform_attr[pos] == '\t' or transform_attr[pos] == '\n')) {
            pos += 1;
        }
        if (pos >= transform_attr.len) break;
        const name_start = pos;
        while (pos < transform_attr.len and transform_attr[pos] != '(') {
            pos += 1;
        }
        if (pos >= transform_attr.len) break;
        const fn_name = std.mem.trim(u8, transform_attr[name_start..pos], " \t");
        pos += 1; // skip '('
        const args_start = pos;
        while (pos < transform_attr.len and transform_attr[pos] != ')') {
            pos += 1;
        }
        const args_str = transform_attr[args_start..pos];
        if (pos < transform_attr.len) pos += 1; // skip ')'

        let nums: [6]f64 = [0.0; 6];
        let count: usize = 0;
        let sc = SvgNumberScanner{ .src = args_str };
        while (count < 6) {
            if (n := sc.nextNumber()) {
                nums[count] = n;
                count += 1;
            } else {
                break;
            }
        }

        if (std.ascii.eqlIgnoreCase(fn_name, "translate") and count >= 1) {
            const ty = if (count >= 2) nums[1] else 0.0;
            result = result.multiply(Matrix.translation(nums[0], ty));
        } else if (std.ascii.eqlIgnoreCase(fn_name, "scale") and count >= 1) {
            const sy = if (count >= 2) nums[1] else nums[0];
            result = result.multiply(Matrix.scaling(nums[0], sy));
        } else if (std.ascii.eqlIgnoreCase(fn_name, "rotate") and count >= 1) {
            if (count >= 3) {
                result = result.multiply(Matrix.translation(nums[1], nums[2]))
                    .multiply(Matrix.rotationDeg(nums[0]))
                    .multiply(Matrix.translation(-nums[1], -nums[2]));
            } else {
                result = result.multiply(Matrix.rotationDeg(nums[0]));
            }
        } else if (std.ascii.eqlIgnoreCase(fn_name, "skewX") and count >= 1) {
            result = result.multiply(Matrix.skew(nums[0] * std.math.pi / 180.0, 0.0));
        } else if (std.ascii.eqlIgnoreCase(fn_name, "skewY") and count >= 1) {
            result = result.multiply(Matrix.skew(0.0, nums[0] * std.math.pi / 180.0));
        } else if (std.ascii.eqlIgnoreCase(fn_name, "matrix") and count == 6) {
            result = result.multiply(Matrix.init(nums[0], nums[1], nums[2], nums[3], nums[4], nums[5]));
        }
    }
    return result;
}

// ---------------------------------------------------------------------------
// HTML-to-PDF Layout Helper (matching jsPDF `html` / `fromHTML` flow layout)
// ---------------------------------------------------------------------------

/// Options for `htmlToPdf`.
pub struct HtmlRenderOptions {
    x: f64 = 15.0,
    y: f64 = 15.0,
    width: f64 = 180.0,
    base_font_size: f64 = 12.0,
    margin_bottom: f64 = 15.0,
    margin_top: f64 = 15.0,
    auto_paging: bool = true,
}

/// Decode common HTML entities (`&amp;`, `&lt;`, `&gt;`, `&quot;`, `&apos;`, `&nbsp;`).
pub fn decodeHtmlEntities(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (std.mem.startsWith(u8, input[i..], "&amp;")) {
                try out.append(alloc, '&');
                i += 5;
                continue;
            } else if (std.mem.startsWith(u8, input[i..], "&lt;")) {
                try out.append(alloc, '<');
                i += 4;
                continue;
            } else if (std.mem.startsWith(u8, input[i..], "&gt;")) {
                try out.append(alloc, '>');
                i += 4;
                continue;
            } else if (std.mem.startsWith(u8, input[i..], "&quot;")) {
                try out.append(alloc, '"');
                i += 6;
                continue;
            } else if (std.mem.startsWith(u8, input[i..], "&apos;")) {
                try out.append(alloc, '\'');
                i += 6;
                continue;
            } else if (std.mem.startsWith(u8, input[i..], "&nbsp;")) {
                try out.append(alloc, ' ');
                i += 6;
                continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Render a subset of HTML (`<h1>..<h6>`, `<p>`, `<br>`, `<hr>`, `<b>`/`<strong>`, `<i>`/`<em>`, `<ul>`/`<li>`, `<a href>`) into `JsPDF`.
/// Returns the final cursor Y coordinate in user units.
pub fn htmlToPdf(doc: *JsPDF, html: []const u8, opts: HtmlRenderOptions): !f64 {
    let cur_y = opts.y;
    let is_bold = false;
    let is_italic = false;
    let cur_font_size = opts.base_font_size;
    let indent: f64 = 0.0;
    let link_href: []u8 = "";
    defer if (link_href.len > 0) doc.alloc.free(link_href);

    const saved_size = doc.getFontSize();
    defer doc.setFontSize(saved_size);

    let pos: usize = 0;
    while (pos < html.len) {
        if (html[pos] == '<') {
            const close_idx = std.mem.indexOfScalarPos(u8, html, pos + 1, '>') orelse break;
            const raw_tag = std.mem.trim(u8, html[pos + 1 .. close_idx], " \t\r\n");
            pos = close_idx + 1;
            if (raw_tag.len == 0) continue;

            const is_closing = raw_tag[0] == '/';
            const tag_body = if (is_closing) std.mem.trim(u8, raw_tag[1..], " \t") else raw_tag;
            let name_end: usize = 0;
            while (name_end < tag_body.len and tag_body[name_end] != ' ' and tag_body[name_end] != '/' and tag_body[name_end] != '\t') {
                name_end += 1;
            }
            const tag_name = tag_body[0..name_end];

            if (std.ascii.eqlIgnoreCase(tag_name, "b") or std.ascii.eqlIgnoreCase(tag_name, "strong")) {
                is_bold = !is_closing;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "i") or std.ascii.eqlIgnoreCase(tag_name, "em")) {
                is_italic = !is_closing;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "h1")) {
                cur_font_size = if (is_closing) opts.base_font_size else opts.base_font_size * 2.0;
                is_bold = !is_closing;
                if (is_closing) cur_y += 4.0;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "h2")) {
                cur_font_size = if (is_closing) opts.base_font_size else opts.base_font_size * 1.5;
                is_bold = !is_closing;
                if (is_closing) cur_y += 3.0;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "h3")) {
                cur_font_size = if (is_closing) opts.base_font_size else opts.base_font_size * 1.25;
                is_bold = !is_closing;
                if (is_closing) cur_y += 2.5;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "p") or std.ascii.eqlIgnoreCase(tag_name, "div")) {
                if (is_closing) cur_y += 3.0;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "br")) {
                cur_y += cur_font_size * doc.getLineHeightFactor() / doc.scale_factor;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "hr")) {
                cur_y += 2.0;
                try doc.line(opts.x, cur_y, opts.x + opts.width, cur_y, PaintStyle.Stroke);
                cur_y += 4.0;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "ul") or std.ascii.eqlIgnoreCase(tag_name, "ol")) {
                indent = if (is_closing) 0.0 else 6.0;
                if (is_closing) cur_y += 2.0;
            } else if (std.ascii.eqlIgnoreCase(tag_name, "li")) {
                if (!is_closing) {
                    doc.setFontSize(cur_font_size);
                    try doc.textSimple("-", opts.x + @max(indent - 3.0, 0.0), cur_y);
                } else {
                    cur_y += 1.5;
                }
            } else if (std.ascii.eqlIgnoreCase(tag_name, "a")) {
                if (is_closing) {
                    if (link_href.len > 0) {
                        doc.alloc.free(link_href);
                        link_href = "";
                    }
                    doc.setTextColor(Color.black());
                } else {
                    if (link_href.len > 0) {
                        doc.alloc.free(link_href);
                        link_href = "";
                    }
                    const found_href = extractHtmlAttr(tag_body, "href");
                    if (found_href.len > 0) {
                        link_href = try doc.alloc.dupe(u8, found_href);
                    }
                    doc.setTextColor(Color.rgb(0, 0, 238));
                }
            }
        } else {
            const next_lt = std.mem.indexOfScalarPos(u8, html, pos, '<') orelse html.len;
            const raw_text = html[pos..next_lt];
            pos = next_lt;

            const decoded = try decodeHtmlEntities(doc.alloc, raw_text);
            defer doc.alloc.free(decoded);
            const trimmed = std.mem.trim(u8, decoded, " \t\r\n");
            if (trimmed.len == 0) continue;

            const style_name: []const u8 = if (is_bold and is_italic) "bolditalic" else if (is_bold) "bold" else if (is_italic) "italic" else "normal";
            * = doc.setFont("helvetica", style_name);
            doc.setFontSize(cur_font_size);

            const avail_w = @max(opts.width - indent, 10.0);
            const lines = try doc.splitTextToSize(trimmed, avail_w);
            defer {
                for (l of lines) doc.alloc.free(l);
                doc.alloc.free(lines);
            }

            const lh = doc.getLineHeight() / doc.scale_factor;
            for (line of lines) {
                if (opts.auto_paging and cur_y + lh > doc.getPageHeight() - opts.margin_bottom) {
                    try doc.addPage();
                    cur_y = opts.margin_top;
                }
                if (link_href.len > 0) {
                    * = try doc.textWithLink(line, opts.x + indent, cur_y, link_href);
                } else {
                    try doc.textSimple(line, opts.x + indent, cur_y);
                }
                cur_y += lh;
            }
        }
    }

    doc.setTextColor(Color.black());
    * = doc.setFont("helvetica", "normal");
    return cur_y;
}

fn extractHtmlAttr(tag_body: []const u8, attr_name: []const u8): []const u8 {
    let i: usize = 0;
    while (i + attr_name.len + 1 < tag_body.len) {
        if (std.ascii.eqlIgnoreCase(tag_body[i .. i + attr_name.len], attr_name) and tag_body[i + attr_name.len] == '=') {
            let v_start = i + attr_name.len + 1;
            if (v_start >= tag_body.len) return "";
            const quote = tag_body[v_start];
            if (quote == '"' or quote == '\'') {
                v_start += 1;
                const v_end = std.mem.indexOfScalarPos(u8, tag_body, v_start, quote) orelse tag_body.len;
                return tag_body[v_start..v_end];
            } else {
                let v_end = v_start;
                while (v_end < tag_body.len and tag_body[v_end] != ' ' and tag_body[v_end] != '>') v_end += 1;
                return tag_body[v_start..v_end];
            }
        }
        i += 1;
    }
    return "";
}

/// Build a standalone XMP XML metadata packet string.
pub fn buildXmpMetadataPacket(alloc: std.mem.Allocator, metadata: []const u8, namespace_uri: []const u8): ![]u8 {
    const esc = try escapeXml(alloc, metadata);
    defer alloc.free(esc);
    const ns = if (namespace_uri.len > 0) namespace_uri else "http://jspdf.default.namespaceuri/";
    return std.fmt.allocPrint(
        alloc,
        "<?xpacket begin=\"\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"><rdf:Description rdf:about=\"\" xmlns:jspdf=\"{s}\"><jspdf:metadata>{s}</jspdf:metadata></rdf:Description></rdf:RDF></x:xmpmeta>\n<?xpacket end=\"w\"?>",
        .{ ns, esc },
    );
}

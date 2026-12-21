// Source: cp/lib/svg/canvas.cp (SVG 1.1 Canvas, Path Builder & XSS-Safe Serializer)
// Pure CP zero-C-dependency vector graphics canvas with fluent path builder,
// hierarchical grouping, coordinate validation, and strict XML entity escaping.

const std = @import("std");
import { OwnedBytes } from "cap:col";

/// Error set for SVG canvas, path construction, and chart rendering.
pub err SvgError {
    InvalidDimensions,
    EmptySeries,
    InvalidValue,
    OutOfMemory,
}

/// 2D point in SVG user-space coordinates.
pub struct SvgPoint {
    x: f64 = 0.0;
    y: f64 = 0.0;
}

/// Visual presentation style attributes for SVG primitives.
pub struct SvgStyle {
    fill: string = "none";
    stroke: string = "none";
    stroke_width: f64 = 0.0;
    opacity: f64 = 1.0;
    font_size: f64 = 12.0;
    anchor: string = "";
}

fn isFinite(v: f64): bool {
    return !std.math.isNan(v) && !std.math.isInf(v);
}

fn appendSliceChecked(buf: *OwnedBytes, s: string): void ! SvgError {
    buf.appendSlice(s) catch return SvgError.OutOfMemory;
}

fn appendByteChecked(buf: *OwnedBytes, b: u8): void ! SvgError {
    buf.appendByte(b) catch return SvgError.OutOfMemory;
}

/// Formats a finite `f64` compactly (up to 2 decimal places, trimming trailing zeros).
pub fn appendFmtNum(buf: *OwnedBytes, val: f64): void ! SvgError {
    if (!isFinite(val)) {
        return SvgError.InvalidValue;
    }
    const clean = if (val > -0.000001 && val < 0.000001) 0.0 else val;
    let tmp: [64]u8 = undefined;
    let formatted: string = std.fmt.bufPrint(&tmp, "{d:.2}", .{clean}) catch return SvgError.OutOfMemory;

    // Trim trailing '0' after decimal point, and trailing '.' if whole number.
    let has_dot = false;
    for (ch of formatted) {
        if (ch == '.') {
            has_dot = true;
            break;
        }
    }
    if (has_dot) {
        let end = formatted.len;
        while (end > 0 && formatted[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 && formatted[end - 1] == '.') {
            end -= 1;
        }
        formatted = formatted[0..end];
    }
    if (std.mem.eql(u8, formatted, "-0")) {
        formatted = "0";
    }
    appendSliceChecked(buf, formatted)?;
}

/// Escapes XML special characters (`&`, `<`, `>`, `"`, `'`) for safe attribute values.
fn appendEscapedAttr(buf: *OwnedBytes, s: string): void ! SvgError {
    let i: usize = 0;
    let flush_start: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '&' || c == '<' || c == '>' || c == '"' || c == '\'') {
            if (i > flush_start) {
                appendSliceChecked(buf, s[flush_start..i])?;
            }
            switch (c) {
                '&' => appendSliceChecked(buf, "&amp;")?,
                '<' => appendSliceChecked(buf, "&lt;")?,
                '>' => appendSliceChecked(buf, "&gt;")?,
                '"' => appendSliceChecked(buf, "&quot;")?,
                '\'' => appendSliceChecked(buf, "&apos;")?,
                else => {},
            }
            flush_start = i + 1;
        }
    }
    if (i > flush_start) {
        appendSliceChecked(buf, s[flush_start..i])?;
    }
}

/// Escapes XML special characters (`&`, `<`, `>`, `"`, `'`) for safe element text content.
fn appendEscapedText(buf: *OwnedBytes, s: string): void ! SvgError {
    appendEscapedAttr(buf, s)?;
}

fn appendStyleAttrs(buf: *OwnedBytes, style: SvgStyle, include_text_attrs: bool): void ! SvgError {
    if (!isFinite(style.stroke_width) || !isFinite(style.opacity) || !isFinite(style.font_size)) {
        return SvgError.InvalidValue;
    }
    if (style.fill.len > 0) {
        appendSliceChecked(buf, " fill=\"")?;
        appendEscapedAttr(buf, style.fill)?;
        appendByteChecked(buf, '"')?;
    }
    if (style.stroke.len > 0 && !std.mem.eql(u8, style.stroke, "none")) {
        appendSliceChecked(buf, " stroke=\"")?;
        appendEscapedAttr(buf, style.stroke)?;
        appendByteChecked(buf, '"')?;
        if (style.stroke_width > 0.0) {
            appendSliceChecked(buf, " stroke-width=\"")?;
            appendFmtNum(buf, style.stroke_width)?;
            appendByteChecked(buf, '"')?;
        }
    }
    if (style.opacity < 0.9999) {
        appendSliceChecked(buf, " opacity=\"")?;
        appendFmtNum(buf, style.opacity)?;
        appendByteChecked(buf, '"')?;
    }
    if (include_text_attrs) {
        if (style.font_size > 0.0) {
            appendSliceChecked(buf, " font-size=\"")?;
            appendFmtNum(buf, style.font_size)?;
            appendByteChecked(buf, '"')?;
        }
        if (style.anchor.len > 0) {
            appendSliceChecked(buf, " text-anchor=\"")?;
            appendEscapedAttr(buf, style.anchor)?;
            appendByteChecked(buf, '"')?;
        }
    }
}

/// Fluent builder for SVG `<path d="...">` command strings.
pub struct SvgPathBuilder {
    alloc: std.mem.Allocator;
    buf: OwnedBytes;

    /// Initializes an empty `SvgPathBuilder`.
    pub static fn init(alloc: std.mem.Allocator): SvgPathBuilder {
        return SvgPathBuilder{
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    /// Releases the internal path command buffer.
    pub fn deinit(*_) {
        _.buf.deinit();
    }

    fn appendSep(*_): void ! SvgError {
        if (_.buf.length() > 0) {
            appendByteChecked(*_.buf, ' ')?;
        }
    }

    /// Appends an absolute `M x y` move-to command.
    pub fn moveTo(*_, x: f64, y: f64): void ! SvgError {
        if (!isFinite(x) || !isFinite(y)) return SvgError.InvalidValue;
        _.appendSep()?;
        appendSliceChecked(*_.buf, "M ")?;
        appendFmtNum(*_.buf, x)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, y)?;
    }

    /// Appends an absolute `L x y` line-to command.
    pub fn lineTo(*_, x: f64, y: f64): void ! SvgError {
        if (!isFinite(x) || !isFinite(y)) return SvgError.InvalidValue;
        _.appendSep()?;
        appendSliceChecked(*_.buf, "L ")?;
        appendFmtNum(*_.buf, x)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, y)?;
    }

    /// Appends an absolute cubic Bezier `C cx1 cy1 cx2 cy2 x y` command.
    pub fn curveTo(*_, cx1: f64, cy1: f64, cx2: f64, cy2: f64, x: f64, y: f64): void ! SvgError {
        if (!isFinite(cx1) || !isFinite(cy1) || !isFinite(cx2) || !isFinite(cy2) || !isFinite(x) || !isFinite(y)) {
            return SvgError.InvalidValue;
        }
        _.appendSep()?;
        appendSliceChecked(*_.buf, "C ")?;
        appendFmtNum(*_.buf, cx1)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, cy1)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, cx2)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, cy2)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, x)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, y)?;
    }

    /// Appends an absolute elliptical arc `A rx ry rot large sweep x y` command.
    pub fn arcTo(*_, rx: f64, ry: f64, x_axis_rotation: f64, large_arc: bool, sweep: bool, x: f64, y: f64): void ! SvgError {
        if (!isFinite(rx) || !isFinite(ry) || !isFinite(x_axis_rotation) || !isFinite(x) || !isFinite(y)) {
            return SvgError.InvalidValue;
        }
        _.appendSep()?;
        appendSliceChecked(*_.buf, "A ")?;
        appendFmtNum(*_.buf, rx)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, ry)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, x_axis_rotation)?;
        appendSliceChecked(*_.buf, if (large_arc) " 1 " else " 0 ")?;
        appendSliceChecked(*_.buf, if (sweep) "1 " else "0 ")?;
        appendFmtNum(*_.buf, x)?;
        appendByteChecked(*_.buf, ' ')?;
        appendFmtNum(*_.buf, y)?;
    }

    /// Appends a `Z` close-path command.
    pub fn close(*_): void ! SvgError {
        _.appendSep()?;
        appendByteChecked(*_.buf, 'Z')?;
    }

    /// Returns a read-only slice view of the built path data.
    pub fn slice(): string {
        return _.buf.asSlice();
    }

    /// Transfers ownership of the built path data buffer to the caller.
    pub fn toOwnedSlice(*_): ([]u8) ! SvgError {
        return _.buf.toOwnedSlice() catch SvgError.OutOfMemory;
    }
}

/// Vector SVG 1.1 drawing canvas with group hierarchy and XSS-safe XML output.
pub struct SvgCanvas {
    alloc: std.mem.Allocator;
    width: f64;
    height: f64;
    background: string = "";
    body: OwnedBytes;
    group_depth: usize = 0;

    /// Initializes a new `SvgCanvas` with positive finite dimensions `width` x `height`.
    pub static fn init(alloc: std.mem.Allocator, width: f64, height: f64): SvgCanvas ! SvgError {
        if (!isFinite(width) || !isFinite(height) || width <= 0.0 || height <= 0.0) {
            return SvgError.InvalidDimensions;
        }
        return SvgCanvas{
            alloc: alloc,
            width: width,
            height: height,
            background: "",
            body: OwnedBytes.init(alloc),
            group_depth: 0,
        };
    }

    /// Releases internal canvas buffers.
    pub fn deinit(*_) {
        _.body.deinit();
        _.group_depth = 0;
    }

    /// Sets an optional solid background color (rendered as a full-canvas `<rect>`).
    pub fn setBackground(*_, color: string) {
        _.background = color;
    }

    /// Opens a `<g>` group element with optional `id` and `transform` attributes.
    pub fn beginGroup(*_, id: string, transform: string): void ! SvgError {
        appendSliceChecked(*_.body, "  <g")?;
        if (id.len > 0) {
            appendSliceChecked(*_.body, " id=\"")?;
            appendEscapedAttr(*_.body, id)?;
            appendByteChecked(*_.body, '"')?;
        }
        if (transform.len > 0) {
            appendSliceChecked(*_.body, " transform=\"")?;
            appendEscapedAttr(*_.body, transform)?;
            appendByteChecked(*_.body, '"')?;
        }
        appendSliceChecked(*_.body, ">\n")?;
        _.group_depth += 1;
    }

    /// Closes the most recently opened `<g>` group element.
    pub fn endGroup(*_): void ! SvgError {
        if (_.group_depth > 0) {
            appendSliceChecked(*_.body, "  </g>\n")?;
            _.group_depth -= 1;
        }
    }

    /// Draws a rectangle `<rect>` with optional corner radius `rx`.
    pub fn rect(*_, x: f64, y: f64, w: f64, h: f64, rx: f64, style: SvgStyle): void ! SvgError {
        if (!isFinite(x) || !isFinite(y) || !isFinite(w) || !isFinite(h) || !isFinite(rx)) {
            return SvgError.InvalidValue;
        }
        appendSliceChecked(*_.body, "  <rect x=\"")?;
        appendFmtNum(*_.body, x)?;
        appendSliceChecked(*_.body, "\" y=\"")?;
        appendFmtNum(*_.body, y)?;
        appendSliceChecked(*_.body, "\" width=\"")?;
        appendFmtNum(*_.body, w)?;
        appendSliceChecked(*_.body, "\" height=\"")?;
        appendFmtNum(*_.body, h)?;
        appendByteChecked(*_.body, '"')?;
        if (rx > 0.0) {
            appendSliceChecked(*_.body, " rx=\"")?;
            appendFmtNum(*_.body, rx)?;
            appendByteChecked(*_.body, '"')?;
        }
        appendStyleAttrs(*_.body, style, false)?;
        appendSliceChecked(*_.body, "/>\n")?;
    }

    /// Draws a circle `<circle>`.
    pub fn circle(*_, cx: f64, cy: f64, r: f64, style: SvgStyle): void ! SvgError {
        if (!isFinite(cx) || !isFinite(cy) || !isFinite(r) || r < 0.0) {
            return SvgError.InvalidValue;
        }
        appendSliceChecked(*_.body, "  <circle cx=\"")?;
        appendFmtNum(*_.body, cx)?;
        appendSliceChecked(*_.body, "\" cy=\"")?;
        appendFmtNum(*_.body, cy)?;
        appendSliceChecked(*_.body, "\" r=\"")?;
        appendFmtNum(*_.body, r)?;
        appendByteChecked(*_.body, '"')?;
        appendStyleAttrs(*_.body, style, false)?;
        appendSliceChecked(*_.body, "/>\n")?;
    }

    /// Draws a straight line `<line>`.
    pub fn line(*_, x1: f64, y1: f64, x2: f64, y2: f64, style: SvgStyle): void ! SvgError {
        if (!isFinite(x1) || !isFinite(y1) || !isFinite(x2) || !isFinite(y2)) {
            return SvgError.InvalidValue;
        }
        appendSliceChecked(*_.body, "  <line x1=\"")?;
        appendFmtNum(*_.body, x1)?;
        appendSliceChecked(*_.body, "\" y1=\"")?;
        appendFmtNum(*_.body, y1)?;
        appendSliceChecked(*_.body, "\" x2=\"")?;
        appendFmtNum(*_.body, x2)?;
        appendSliceChecked(*_.body, "\" y2=\"")?;
        appendFmtNum(*_.body, y2)?;
        appendByteChecked(*_.body, '"')?;
        appendStyleAttrs(*_.body, style, false)?;
        appendSliceChecked(*_.body, "/>\n")?;
    }

    /// Draws a `<polyline>` connecting `points`.
    pub fn polyline(*_, points: []const SvgPoint, style: SvgStyle): void ! SvgError {
        appendSliceChecked(*_.body, "  <polyline points=\"")?;
        let i: usize = 0;
        while (i < points.len) : (i += 1) {
            const pt = points[i];
            if (!isFinite(pt.x) || !isFinite(pt.y)) {
                return SvgError.InvalidValue;
            }
            if (i > 0) {
                appendByteChecked(*_.body, ' ')?;
            }
            appendFmtNum(*_.body, pt.x)?;
            appendByteChecked(*_.body, ',')?;
            appendFmtNum(*_.body, pt.y)?;
        }
        appendByteChecked(*_.body, '"')?;
        appendStyleAttrs(*_.body, style, false)?;
        appendSliceChecked(*_.body, "/>\n")?;
    }

    /// Draws a `<path>` with raw `d` command string (attribute-escaped).
    pub fn path(*_, d: string, style: SvgStyle): void ! SvgError {
        appendSliceChecked(*_.body, "  <path d=\"")?;
        appendEscapedAttr(*_.body, d)?;
        appendByteChecked(*_.body, '"')?;
        appendStyleAttrs(*_.body, style, false)?;
        appendSliceChecked(*_.body, "/>\n")?;
    }

    /// Draws a `<text>` element with strict XML escaping on `content` to prevent XSS.
    pub fn text(*_, x: f64, y: f64, content: string, style: SvgStyle): void ! SvgError {
        if (!isFinite(x) || !isFinite(y)) {
            return SvgError.InvalidValue;
        }
        appendSliceChecked(*_.body, "  <text x=\"")?;
        appendFmtNum(*_.body, x)?;
        appendSliceChecked(*_.body, "\" y=\"")?;
        appendFmtNum(*_.body, y)?;
        appendByteChecked(*_.body, '"')?;
        appendStyleAttrs(*_.body, style, true)?;
        appendByteChecked(*_.body, '>')?;
        appendEscapedText(*_.body, content)?;
        appendSliceChecked(*_.body, "</text>\n")?;
    }

    /// Renders a complete, valid SVG 1.1 document string owned by the caller.
    pub fn render(alloc: std.mem.Allocator): ([]u8) ! SvgError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendSliceChecked(*out, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"")?;
        appendFmtNum(*out, _.width)?;
        appendSliceChecked(*out, "\" height=\"")?;
        appendFmtNum(*out, _.height)?;
        appendSliceChecked(*out, "\" viewBox=\"0 0 ")?;
        appendFmtNum(*out, _.width)?;
        appendByteChecked(*out, ' ')?;
        appendFmtNum(*out, _.height)?;
        appendSliceChecked(*out, "\">\n")?;

        if (_.background.len > 0) {
            appendSliceChecked(*out, "  <rect width=\"100%\" height=\"100%\" fill=\"")?;
            appendEscapedAttr(*out, _.background)?;
            appendSliceChecked(*out, "\"/>\n")?;
        }

        appendSliceChecked(*out, _.body.asSlice())?;

        let rem = _.group_depth;
        while (rem > 0) : (rem -= 1) {
            appendSliceChecked(*out, "  </g>\n")?;
        }

        appendSliceChecked(*out, "</svg>\n")?;
        return out.toOwnedSlice() catch SvgError.OutOfMemory;
    }
}

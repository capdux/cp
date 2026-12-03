// Source: crates.io/plotters-svg (https://github.com/plotters-rs/plotters)
// @cap/plotters-svg — Zero-heap pure CP SVG vector graphics drawing backend (Rust `plotters-svg` 0.3.7 parity)
//
// Full 1:1 port of Rust's `plotters-svg` 0.3.7 (`lib.rs`, `svg.rs`), preserving 100% of the
// zero-heap `SvgColor` / `SvgCanvas` / `psvgWrite*` API while adding the full `SVGBackend`,
// `DrawingBackend` trait hierarchy, `BackendColor` / `BackendCoord` / `ShapeStyle` / `TextStyle`,
// `SvgTag` stack management, XML `&apos;` escaping, `HPos`/`VPos`/`FontStyle`/`FontTransform`
// text rendering, Base64 PNG bitmap blitting (`@cfg(feature = "image")`), and debug bounds
// rendering (`@cfg(feature = "debug")`).

/// Maximum nesting depth for the SVG tag stack in `SVGBackend`.
pub const SVG_TAG_STACK_CAP: usize = 32;

/// Maximum number of SVG attributes passed to a single `openTag` call.
pub const SVG_MAX_ATTRS: usize = 16;

// ============================================================================
// Preserved Zero-Heap `SvgColor`, Low-Level Writers & `SvgCanvas` API
// ============================================================================

/// 24-bit sRGB color value for zero-heap SVG rendering.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SvgColor {
    /// Red channel (`0..=255`).
    pub r: u8,
    /// Green channel (`0..=255`).
    pub g: u8,
    /// Blue channel (`0..=255`).
    pub b: u8,

    /// Constructs an `SvgColor` from explicit RGB components.
    pub static fn rgb(r: u8, g: u8, b: u8): SvgColor {
        return SvgColor{ r: r, g: g, b: b };
    }

    /// Returns pure black `rgb(0,0,0)`.
    pub static fn black(): SvgColor {
        return SvgColor{ r: 0, g: 0, b: 0 };
    }

    /// Returns pure white `rgb(255,255,255)`.
    pub static fn white(): SvgColor {
        return SvgColor{ r: 255, g: 255, b: 255 };
    }

    /// Returns pure red `rgb(255,0,0)`.
    pub static fn red(): SvgColor {
        return SvgColor{ r: 255, g: 0, b: 0 };
    }

    /// Returns CSS green `rgb(0,128,0)`.
    pub static fn green(): SvgColor {
        return SvgColor{ r: 0, g: 128, b: 0 };
    }

    /// Returns pure blue `rgb(0,0,255)`.
    pub static fn blue(): SvgColor {
        return SvgColor{ r: 0, g: 0, b: 255 };
    }

    /// Converts this `SvgColor` into an opaque `BackendColor` (`alpha = 1.0`).
    pub fn toBackendColor(): BackendColor {
        return BackendColor.rgba(_.r, _.g, _.b, 1.0);
    }
}

impl Default for SvgColor {
    pub static fn default(): SvgColor {
        return SvgColor.black();
    }
}

/// Writes a single byte into `buf` at offset `pos`, returning the new offset.
/// Silently no-ops if `pos >= buf.len`.
pub fn psvgWriteByte(buf: []u8, pos: usize, b: u8): usize {
    if (pos < buf.len) {
        buf[pos] = b;
        return pos + 1;
    }
    return pos;
}

/// Writes raw bytes of `s` into `buf` starting at `pos`, returning the new offset.
pub fn psvgWriteStr(buf: []u8, pos: usize, s: string): usize {
    let w: usize = pos;
    let i: usize = 0;
    while (i < s.len && w < buf.len) {
        buf[w] = s[i];
        w += 1;
        i += 1;
    }
    return w;
}

/// Formats an unsigned 32-bit decimal integer into `buf` at `pos`.
pub fn psvgWriteU32(buf: []u8, pos: usize, val: u32): usize {
    if (val == 0) {
        return psvgWriteByte(buf, pos, 0x30);
    }
    const z: u8 = 0;
    let digits: [10]u8 = [z, z, z, z, z, z, z, z, z, z];
    let n: usize = 0;
    let v: u32 = val;
    while (v > 0 && n < 10) {
        digits[n] = (0x30 + (v % 10)) as u8;
        v = v / 10;
        n += 1;
    }
    let w: usize = pos;
    while (n > 0) {
        n -= 1;
        w = psvgWriteByte(buf, w, digits[n]);
    }
    return w;
}

/// Formats a signed 32-bit decimal integer into `buf` at `pos`.
pub fn psvgWriteI32(buf: []u8, pos: usize, val: i32): usize {
    if (val < 0) {
        const w1 = psvgWriteByte(buf, pos, 0x2D); // '-'
        const mag: u32 = ((0 as i64) - (val as i64)) as u32;
        return psvgWriteU32(buf, w1, mag);
    }
    return psvgWriteU32(buf, pos, val as u32);
}

/// Formats an `SvgColor` as `rgb(R,G,B)` into `buf` at `pos`.
pub fn psvgWriteRgb(buf: []u8, pos: usize, c: SvgColor): usize {
    let w: usize = psvgWriteStr(buf, pos, "rgb(");
    w = psvgWriteU32(buf, w, c.r as u32);
    w = psvgWriteByte(buf, w, 0x2C); // ','
    w = psvgWriteU32(buf, w, c.g as u32);
    w = psvgWriteByte(buf, w, 0x2C); // ','
    w = psvgWriteU32(buf, w, c.b as u32);
    w = psvgWriteByte(buf, w, 0x29); // ')'
    return w;
}

/// Writes XML-escaped text (`&`, `<`, `>`, `"`, `'`) into `buf` at `pos`.
pub fn psvgWriteXmlEscaped(buf: []u8, pos: usize, text: string): usize {
    let w: usize = pos;
    let i: usize = 0;
    while (i < text.len) {
        const ch: u8 = text[i];
        if (ch == 0x26) {
            // '&'
            w = psvgWriteStr(buf, w, "&amp;");
        } else if (ch == 0x3C) {
            // '<'
            w = psvgWriteStr(buf, w, "&lt;");
        } else if (ch == 0x3E) {
            // '>'
            w = psvgWriteStr(buf, w, "&gt;");
        } else if (ch == 0x22) {
            // '"'
            w = psvgWriteStr(buf, w, "&quot;");
        } else if (ch == 0x27) {
            // '\''
            w = psvgWriteStr(buf, w, "&#39;");
        } else {
            w = psvgWriteByte(buf, w, ch);
        }
        i += 1;
    }
    return w;
}

/// Writes XML-escaped text matching Rust `SVGBackend::escape_and_push` (`&apos;` for `'`).
pub fn psvgEscapeXmlApos(buf: []u8, pos: usize, text: string): usize {
    let w: usize = pos;
    let i: usize = 0;
    while (i < text.len) {
        const ch: u8 = text[i];
        if (ch == 0x3C) {
            w = psvgWriteStr(buf, w, "&lt;");
        } else if (ch == 0x3E) {
            w = psvgWriteStr(buf, w, "&gt;");
        } else if (ch == 0x26) {
            w = psvgWriteStr(buf, w, "&amp;");
        } else if (ch == 0x22) {
            w = psvgWriteStr(buf, w, "&quot;");
        } else if (ch == 0x27) {
            w = psvgWriteStr(buf, w, "&apos;");
        } else {
            w = psvgWriteByte(buf, w, ch);
        }
        i += 1;
    }
    return w;
}

/// Formats a single byte as two uppercase hexadecimal digits (`{:02X}`).
pub fn psvgWriteHexByte(buf: []u8, pos: usize, val: u8): usize {
    const hi: u8 = (val >> 4) & 0x0F;
    const lo: u8 = val & 0x0F;
    const hi_ch: u8 = if (hi < 10) { 0x30 + hi } else { 0x41 + (hi - 10) };
    const lo_ch: u8 = if (lo < 10) { 0x30 + lo } else { 0x41 + (lo - 10) };
    let w = psvgWriteByte(buf, pos, hi_ch);
    w = psvgWriteByte(buf, w, lo_ch);
    return w;
}

/// Formats a `BackendColor` as `#RRGGBB` uppercase hex (`svg.rs::make_svg_color`).
pub fn makeSvgColor(buf: []u8, pos: usize, color: BackendColor): usize {
    let w = psvgWriteByte(buf, pos, 0x23); // '#'
    w = psvgWriteHexByte(buf, w, color.rgb[0]);
    w = psvgWriteHexByte(buf, w, color.rgb[1]);
    w = psvgWriteHexByte(buf, w, color.rgb[2]);
    return w;
}

/// Formats an `f64` value with trimmed trailing zeros into `buf` at `pos` (up to 6 decimal places).
pub fn psvgWriteF64(buf: []u8, pos: usize, val: f64): usize {
    let w = pos;
    let v = val;
    if (v < 0.0) {
        w = psvgWriteByte(buf, w, 0x2D);
        v = -v;
    }
    let int_part: u32 = v as u32;
    let frac: f64 = v - (int_part as f64);
    let scaled: u32 = ((frac * 1000000.0) + 0.5) as u32;
    if (scaled >= 1000000) {
        int_part += 1;
        scaled = 0;
    }
    w = psvgWriteU32(buf, w, int_part);
    if (scaled == 0) {
        return w;
    }
    w = psvgWriteByte(buf, w, 0x2E); // '.'
    const z: u8 = 0;
    let frac_digits: [6]u8 = [z, z, z, z, z, z];
    let tmp = scaled;
    let idx: usize = 6;
    while (idx > 0) {
        idx -= 1;
        frac_digits[idx] = (0x30 + (tmp % 10)) as u8;
        tmp = tmp / 10;
    }
    let end_idx: usize = 6;
    while (end_idx > 1 && frac_digits[end_idx - 1] == 0x30) {
        end_idx -= 1;
    }
    let i: usize = 0;
    while (i < end_idx) {
        w = psvgWriteByte(buf, w, frac_digits[i]);
        i += 1;
    }
    return w;
}

/// Formats `color.alpha` as an SVG opacity attribute value (`svg.rs::make_svg_opacity`).
pub fn makeSvgOpacity(buf: []u8, pos: usize, color: BackendColor): usize {
    return psvgWriteF64(buf, pos, color.alpha);
}

/// Zero-heap SVG vector canvas writing directly into a caller-supplied `[]u8` buffer.
pub struct SvgCanvas {
    /// Caller-owned destination byte slice.
    pub buf: []u8,
    /// Current write cursor in bytes.
    pub pos: usize,
    /// Set to `true` if any write reached or exceeded `buf.len`.
    pub overflowed: bool,

    /// Creates a new `SvgCanvas` wrapping `buf`.
    pub static fn new(buf: []u8): SvgCanvas {
        return SvgCanvas{
            buf: buf,
            pos: 0,
            overflowed: false,
        };
    }

    /// Returns the number of bytes written so far.
    pub fn written(): usize {
        return _.pos;
    }

    /// Returns `true` if buffer capacity was exhausted during drawing.
    pub fn hasOverflow(): bool {
        return _.overflowed;
    }

    /// Returns the written SVG document prefix as a `string` slice.
    pub fn slice(): string {
        return _.buf[0.._.pos];
    }

    /// Emits the opening `<svg width="..." height="..." viewBox="0 0 W H" xmlns="...">` tag.
    pub fn begin(*_, width: u32, height: u32): bool {
        _.pos = 0;
        _.overflowed = false;
        let w: usize = 0;
        w = psvgWriteStr(_.buf, w, "<svg width=\"");
        w = psvgWriteU32(_.buf, w, width);
        w = psvgWriteStr(_.buf, w, "\" height=\"");
        w = psvgWriteU32(_.buf, w, height);
        w = psvgWriteStr(_.buf, w, "\" viewBox=\"0 0 ");
        w = psvgWriteU32(_.buf, w, width);
        w = psvgWriteByte(_.buf, w, 0x20);
        w = psvgWriteU32(_.buf, w, height);
        w = psvgWriteStr(_.buf, w, "\" xmlns=\"http://www.w3.org/2000/svg\">\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Emits the closing `</svg>\n` tag and returns the final byte length.
    pub fn end(*_): usize {
        const before = _.pos;
        _.pos = psvgWriteStr(_.buf, _.pos, "</svg>\n");
        if (_.pos - before < 7) {
            _.overflowed = true;
        }
        return _.pos;
    }

    /// Draws an axis-aligned rectangle with `fill` and optional black stroke border.
    pub fn drawRect(*_, x: i32, y: i32, w: u32, h: u32, fill: SvgColor, stroke_width: u32): bool {
        let p: usize = _.pos;
        p = psvgWriteStr(_.buf, p, "<rect x=\"");
        p = psvgWriteI32(_.buf, p, x);
        p = psvgWriteStr(_.buf, p, "\" y=\"");
        p = psvgWriteI32(_.buf, p, y);
        p = psvgWriteStr(_.buf, p, "\" width=\"");
        p = psvgWriteU32(_.buf, p, w);
        p = psvgWriteStr(_.buf, p, "\" height=\"");
        p = psvgWriteU32(_.buf, p, h);
        p = psvgWriteStr(_.buf, p, "\" fill=\"");
        p = psvgWriteRgb(_.buf, p, fill);
        p = psvgWriteByte(_.buf, p, 0x22);
        if (stroke_width > 0) {
            p = psvgWriteStr(_.buf, p, " stroke=\"rgb(0,0,0)\" stroke-width=\"");
            p = psvgWriteU32(_.buf, p, stroke_width);
            p = psvgWriteByte(_.buf, p, 0x22);
        }
        p = psvgWriteStr(_.buf, p, "/>\n");
        _.pos = p;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Draws a straight line segment from `(x1, y1)` to `(x2, y2)`.
    pub fn drawLine(*_, x1: i32, y1: i32, x2: i32, y2: i32, stroke: SvgColor, stroke_width: u32): bool {
        let p: usize = _.pos;
        p = psvgWriteStr(_.buf, p, "<line x1=\"");
        p = psvgWriteI32(_.buf, p, x1);
        p = psvgWriteStr(_.buf, p, "\" y1=\"");
        p = psvgWriteI32(_.buf, p, y1);
        p = psvgWriteStr(_.buf, p, "\" x2=\"");
        p = psvgWriteI32(_.buf, p, x2);
        p = psvgWriteStr(_.buf, p, "\" y2=\"");
        p = psvgWriteI32(_.buf, p, y2);
        p = psvgWriteStr(_.buf, p, "\" stroke=\"");
        p = psvgWriteRgb(_.buf, p, stroke);
        p = psvgWriteStr(_.buf, p, "\" stroke-width=\"");
        p = psvgWriteU32(_.buf, p, stroke_width);
        p = psvgWriteStr(_.buf, p, "\"/>\n");
        _.pos = p;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Draws a filled circle centered at `(cx, cy)` with radius `r`.
    pub fn drawCircle(*_, cx: i32, cy: i32, r: u32, fill: SvgColor): bool {
        let p: usize = _.pos;
        p = psvgWriteStr(_.buf, p, "<circle cx=\"");
        p = psvgWriteI32(_.buf, p, cx);
        p = psvgWriteStr(_.buf, p, "\" cy=\"");
        p = psvgWriteI32(_.buf, p, cy);
        p = psvgWriteStr(_.buf, p, "\" r=\"");
        p = psvgWriteU32(_.buf, p, r);
        p = psvgWriteStr(_.buf, p, "\" fill=\"");
        p = psvgWriteRgb(_.buf, p, fill);
        p = psvgWriteStr(_.buf, p, "\"/>\n");
        _.pos = p;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Draws an open polyline connecting `(xs[i], ys[i])` points.
    pub fn drawPolyline(*_, xs: []const i32, ys: []const i32, stroke: SvgColor, stroke_width: u32): bool {
        let n: usize = xs.len;
        if (ys.len < n) {
            n = ys.len;
        }
        let p: usize = _.pos;
        p = psvgWriteStr(_.buf, p, "<polyline fill=\"none\" stroke=\"");
        p = psvgWriteRgb(_.buf, p, stroke);
        p = psvgWriteStr(_.buf, p, "\" stroke-width=\"");
        p = psvgWriteU32(_.buf, p, stroke_width);
        p = psvgWriteStr(_.buf, p, "\" points=\"");
        let i: usize = 0;
        while (i < n) {
            if (i > 0) {
                p = psvgWriteByte(_.buf, p, 0x20);
            }
            p = psvgWriteI32(_.buf, p, xs[i]);
            p = psvgWriteByte(_.buf, p, 0x2C);
            p = psvgWriteI32(_.buf, p, ys[i]);
            i += 1;
        }
        p = psvgWriteStr(_.buf, p, "\"/>\n");
        _.pos = p;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Draws XML-escaped text at `(x, y)` with `font_size` and `fill`.
    pub fn drawText(*_, x: i32, y: i32, text: string, font_size: u32, fill: SvgColor): bool {
        let p: usize = _.pos;
        p = psvgWriteStr(_.buf, p, "<text x=\"");
        p = psvgWriteI32(_.buf, p, x);
        p = psvgWriteStr(_.buf, p, "\" y=\"");
        p = psvgWriteI32(_.buf, p, y);
        p = psvgWriteStr(_.buf, p, "\" font-size=\"");
        p = psvgWriteU32(_.buf, p, font_size);
        p = psvgWriteStr(_.buf, p, "\" fill=\"");
        p = psvgWriteRgb(_.buf, p, fill);
        p = psvgWriteStr(_.buf, p, "\">");
        p = psvgWriteXmlEscaped(_.buf, p, text);
        p = psvgWriteStr(_.buf, p, "</text>\n");
        _.pos = p;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }
}

// ============================================================================
// Plotters Backend Types (`plotters_backend` Contracts Used by `svg.rs`)
// ============================================================================

/// RGBA color value mirroring `plotters_backend::BackendColor`.
@[Copy, Clone, PartialEq, Debug]
pub struct BackendColor {
    /// Alpha channel in `0.0..=1.0` (`0.0` is fully transparent and skipped by `SVGBackend`).
    pub alpha: f64,
    /// RGB triple `[r, g, b]`.
    pub rgb: [3]u8,

    /// Constructs a `BackendColor` with explicit RGB and alpha.
    pub static fn rgba(r: u8, g: u8, b: u8, alpha: f64): BackendColor {
        return BackendColor{ alpha: alpha, rgb: [r, g, b] };
    }

    /// Constructs an opaque `BackendColor` (`alpha = 1.0`).
    pub static fn fromRgb(r: u8, g: u8, b: u8): BackendColor {
        return BackendColor{ alpha: 1.0, rgb: [r, g, b] };
    }

    /// Returns a copy of this color with its alpha multiplied by `value`.
    pub fn mix(value: f64): BackendColor {
        return BackendColor{ alpha: _.alpha * value, rgb: _.rgb };
    }

    /// Returns `true` if `alpha == 0.0` (transparent).
    pub fn isTransparent(): bool {
        return _.alpha == 0.0;
    }

    /// Converts RGB channels into an `SvgColor`.
    pub fn toSvgColor(): SvgColor {
        return SvgColor{ r: _.rgb[0], g: _.rgb[1], b: _.rgb[2] };
    }

    /// Opaque black `#000000`.
    pub static fn black(): BackendColor { return BackendColor.fromRgb(0, 0, 0); }

    /// Opaque white `#FFFFFF`.
    pub static fn white(): BackendColor { return BackendColor.fromRgb(255, 255, 255); }

    /// Opaque red `#FF0000`.
    pub static fn red(): BackendColor { return BackendColor.fromRgb(255, 0, 0); }

    /// Opaque green `#008000`.
    pub static fn green(): BackendColor { return BackendColor.fromRgb(0, 128, 0); }

    /// Opaque blue `#0000FF`.
    pub static fn blue(): BackendColor { return BackendColor.fromRgb(0, 0, 255); }

    /// Fully transparent black.
    pub static fn transparent(): BackendColor { return BackendColor.rgba(0, 0, 0, 0.0); }
}

impl Default for BackendColor {
    pub static fn default(): BackendColor {
        return BackendColor.black();
    }
}

/// 2D integer pixel coordinate mirroring `plotters_backend::BackendCoord = (i32, i32)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct BackendCoord {
    /// Horizontal coordinate.
    pub x: i32,
    /// Vertical coordinate.
    pub y: i32,

    /// Constructs a `BackendCoord`.
    pub static fn new(x: i32, y: i32): BackendCoord {
        return BackendCoord{ x: x, y: y };
    }

    /// Adds an offset `(dx, dy)` to this coordinate.
    pub fn offset(dx: i32, dy: i32): BackendCoord {
        return BackendCoord{ x: _.x + dx, y: _.y + dy };
    }
}

/// Dimensions tuple `(width, height)` returned by `DrawingBackend::getSize`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct BackendSize {
    /// Canvas width in pixels.
    pub width: u32,
    /// Canvas height in pixels.
    pub height: u32,

    /// Constructs a `BackendSize`.
    pub static fn new(width: u32, height: u32): BackendSize {
        return BackendSize{ width: width, height: height };
    }
}

/// Horizontal text anchor alignment mirroring `plotters_backend::text_anchor::HPos`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HPos {
    /// Anchor at the left edge (`text-anchor="start"`).
    Left,
    /// Anchor at the right edge (`text-anchor="end"`).
    Right,
    /// Anchor at the horizontal center (`text-anchor="middle"`).
    Center,
}

/// Returns the SVG `text-anchor` attribute value for `h_pos`.
pub fn hPosToSvgAnchor(h_pos: HPos): string {
    match (h_pos) {
        HPos.Left => return "start",
        HPos.Right => return "end",
        HPos.Center => return "middle",
    }
}

/// Vertical text anchor alignment mirroring `plotters_backend::text_anchor::VPos`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum VPos {
    /// Anchor at the top (`dy="0.76em"`).
    Top,
    /// Anchor at the vertical center (`dy="0.5ex"`).
    Center,
    /// Anchor at the bottom (`dy="-0.5ex"`).
    Bottom,
}

/// Returns the SVG `dy` attribute value for `v_pos`.
pub fn vPosToSvgDy(v_pos: VPos): string {
    match (v_pos) {
        VPos.Top => return "0.76em",
        VPos.Center => return "0.5ex",
        VPos.Bottom => return "-0.5ex",
    }
}

/// Combined text anchor position mirroring `plotters_backend::text_anchor::Pos`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Pos {
    /// Horizontal anchor alignment.
    pub h_pos: HPos,
    /// Vertical anchor alignment.
    pub v_pos: VPos,

    /// Creates a new `Pos` anchor.
    pub static fn new(h_pos: HPos, v_pos: VPos): Pos {
        return Pos{ h_pos: h_pos, v_pos: v_pos };
    }
}

impl Default for Pos {
    pub static fn default(): Pos {
        return Pos{ h_pos: HPos.Left, v_pos: VPos.Top };
    }
}

/// Font style enum mirroring `plotters_backend::FontStyle`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontStyle {
    /// Regular upright font weight.
    Normal,
    /// Oblique slanted style (`font-style="oblique"`).
    Oblique,
    /// Italic style (`font-style="italic"`).
    Italic,
    /// Bold font weight (`font-weight="bold"`).
    Bold,
}

/// Converts a `FontStyle` into its CSS/SVG string representation (`FontStyle::as_str`).
pub fn fontStyleAsStr(style: FontStyle): string {
    match (style) {
        FontStyle.Normal => return "normal",
        FontStyle.Oblique => return "oblique",
        FontStyle.Italic => return "italic",
        FontStyle.Bold => return "bold",
    }
}

/// Font rotation transform mirroring `plotters_backend::FontTransform`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontTransform {
    /// No rotation.
    None,
    /// Rotate 90 degrees clockwise around the anchor point.
    Rotate90,
    /// Rotate 180 degrees around the anchor point.
    Rotate180,
    /// Rotate 270 degrees clockwise around the anchor point.
    Rotate270,
}

/// Returns the clockwise rotation angle in degrees (`0`, `90`, `180`, or `270`).
pub fn fontTransformDegrees(trans: FontTransform): u32 {
    match (trans) {
        FontTransform.None => return 0,
        FontTransform.Rotate90 => return 90,
        FontTransform.Rotate180 => return 180,
        FontTransform.Rotate270 => return 270,
    }
}

/// Drawing error kind mirroring `plotters_backend::DrawingErrorKind<Error>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DrawingErrorKind {
    /// Backend I/O or rendering error.
    DrawingError,
    /// Font layout or metric error.
    FontError,
    /// Destination SVG buffer ran out of space.
    BufferOverflow,
    /// Invalid bitmap dimensions or payload.
    InvalidBitmap,
}

/// Returns a human-readable diagnostic message for a `DrawingErrorKind`.
pub fn drawingErrorMessage(err: DrawingErrorKind): string {
    match (err) {
        DrawingErrorKind.DrawingError => return "SVG backend drawing error",
        DrawingErrorKind.FontError => return "SVG backend font error",
        DrawingErrorKind.BufferOverflow => return "SVG output buffer overflow",
        DrawingErrorKind.InvalidBitmap => return "Invalid bitmap payload for SVG image",
    }
}

/// Stroke and fill style mirroring `plotters_backend::BackendStyle`.
@[Copy, Clone, PartialEq, Debug]
pub struct ShapeStyle {
    /// Shape color and opacity.
    pub color: BackendColor,
    /// Whether the shape is filled (`true`) or stroked (`false`).
    pub filled: bool,
    /// Stroke width in pixels.
    pub stroke_width: u32,

    /// Creates a stroked `ShapeStyle` with stroke width `1`.
    pub static fn new(color: BackendColor): ShapeStyle {
        return ShapeStyle{ color: color, filled: false, stroke_width: 1 };
    }

    /// Returns a copy with updated `stroke_width`.
    pub fn withStrokeWidth(width: u32): ShapeStyle {
        return ShapeStyle{ color: _.color, filled: _.filled, stroke_width: width };
    }

    /// Returns a filled copy of this style.
    pub fn asFilled(): ShapeStyle {
        return ShapeStyle{ color: _.color, filled: true, stroke_width: _.stroke_width };
    }
}

impl Default for ShapeStyle {
    pub static fn default(): ShapeStyle {
        return ShapeStyle.new(BackendColor.black());
    }
}

/// Text styling descriptor mirroring `plotters_backend::BackendTextStyle`.
@[Copy, Clone, PartialEq, Debug]
pub struct TextStyle {
    /// CSS/SVG font family name (e.g. `"sans-serif"`).
    pub font_family: string,
    /// Font size in logical points (scaled by `/ 1.24` when emitted to SVG, matching `svg.rs`).
    pub font_size: f64,
    /// Font weight/slant style.
    pub font_style: FontStyle,
    /// Text fill color and opacity.
    pub color: BackendColor,
    /// Anchor position (`HPos` + `VPos`).
    pub pos: Pos,
    /// Text rotation transform.
    pub transform: FontTransform,

    /// Creates a `TextStyle` with the given font family and size.
    pub static fn new(font_family: string, font_size: f64): TextStyle {
        return TextStyle{
            font_family: font_family,
            font_size: font_size,
            font_style: FontStyle.Normal,
            color: BackendColor.black(),
            pos: Pos.default(),
            transform: FontTransform.None,
        };
    }

    /// Returns a copy with updated color.
    pub fn withColor(c: BackendColor): TextStyle {
        return TextStyle{
            font_family: _.font_family,
            font_size: _.font_size,
            font_style: _.font_style,
            color: c,
            pos: _.pos,
            transform: _.transform,
        };
    }

    /// Returns a copy with updated anchor `Pos`.
    pub fn withPos(p: Pos): TextStyle {
        return TextStyle{
            font_family: _.font_family,
            font_size: _.font_size,
            font_style: _.font_style,
            color: _.color,
            pos: p,
            transform: _.transform,
        };
    }

    /// Returns a copy with updated `FontStyle`.
    pub fn withFontStyle(fs: FontStyle): TextStyle {
        return TextStyle{
            font_family: _.font_family,
            font_size: _.font_size,
            font_style: fs,
            color: _.color,
            pos: _.pos,
            transform: _.transform,
        };
    }

    /// Returns a copy with updated `FontTransform`.
    pub fn withTransform(t: FontTransform): TextStyle {
        return TextStyle{
            font_family: _.font_family,
            font_size: _.font_size,
            font_style: _.font_style,
            color: _.color,
            pos: _.pos,
            transform: t,
        };
    }
}

impl Default for TextStyle {
    pub static fn default(): TextStyle {
        return TextStyle.new("sans-serif", 12.0);
    }
}

// ============================================================================
// Plotters Traits (`BackendStyle`, `BackendTextStyle`, `DrawingBackend`, `DropBackend`)
// ============================================================================

/// Shape style trait mirroring `plotters_backend::BackendStyle`.
pub trait BackendStyle {
    /// Returns the style's `BackendColor`.
    fn styleColor(): BackendColor;
    /// Returns the style's stroke width in pixels.
    fn styleStrokeWidth(): u32;
}

impl BackendStyle for ShapeStyle {
    pub fn styleColor(): BackendColor {
        return _.color;
    }

    pub fn styleStrokeWidth(): u32 {
        return _.stroke_width;
    }
}

/// Text style trait mirroring `plotters_backend::BackendTextStyle`.
pub trait BackendTextStyle {
    /// Returns the text fill color.
    fn textColor(): BackendColor;
    /// Returns the font size in points.
    fn textSize(): f64;
    /// Returns the text anchor `Pos`.
    fn textAnchor(): Pos;
    /// Returns the font family name.
    fn textFamily(): string;
    /// Returns the `FontStyle`.
    fn textFontStyle(): FontStyle;
    /// Returns the `FontTransform`.
    fn textTransform(): FontTransform;
}

impl BackendTextStyle for TextStyle {
    pub fn textColor(): BackendColor {
        return _.color;
    }

    pub fn textSize(): f64 {
        return _.font_size;
    }

    pub fn textAnchor(): Pos {
        return _.pos;
    }

    pub fn textFamily(): string {
        return _.font_family;
    }

    pub fn textFontStyle(): FontStyle {
        return _.font_style;
    }

    pub fn textTransform(): FontTransform {
        return _.transform;
    }
}

/// Core vector drawing backend trait mirroring `plotters_backend::DrawingBackend`.
pub trait DrawingBackend {
    /// Returns the `(width, height)` of the drawing surface.
    fn getSize(): BackendSize;
    /// Ensures the backend is prepared for drawing operations.
    fn ensurePrepared(*_): DrawingErrorKind?;
    /// Finalizes and closes any open SVG tags (`present`).
    fn present(*_): DrawingErrorKind?;
    /// Draws a single 1x1 pixel at `point` with `color`.
    fn drawPixel(*_, point: BackendCoord, color: BackendColor): DrawingErrorKind?;
    /// Draws a styled line segment from `start` to `end_pt`.
    fn drawLineStyled(*_, start: BackendCoord, end_pt: BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    /// Draws a styled rectangle from `upper_left` to `bottom_right`.
    fn drawRectStyled(*_, upper_left: BackendCoord, bottom_right: BackendCoord, style: ShapeStyle, fill: bool): DrawingErrorKind?;
    /// Draws an open polyline through `points`.
    fn drawPath(*_, points: []const BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    /// Draws a filled polygon through `points`.
    fn fillPolygon(*_, points: []const BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    /// Draws a circle at `center` with `radius`, stroked or filled.
    fn drawCircleStyled(*_, center: BackendCoord, radius: u32, style: ShapeStyle, fill: bool): DrawingErrorKind?;
    /// Draws styled text at `pos` with anchor alignment, font weight/style, and rotation transform.
    fn drawTextStyled(*_, text: string, style: TextStyle, pos: BackendCoord): DrawingErrorKind?;
}

/// RAII finalization trait mirroring `impl Drop for SVGBackend<'_>` in `svg.rs`.
pub trait DropBackend {
    /// Finalizes the backend if `present()` has not yet been called, ignoring errors.
    fn dropBackend(*_);
}

// ============================================================================
// SVG Tag & Target Types (`svg.rs` lines 27–66)
// ============================================================================

/// Output target discriminant mirroring `svg.rs::Target<'a>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TargetKind {
    /// Buffered output intended to be written to a file path on `present()`.
    File,
    /// Caller-supplied in-memory buffer (`SVGBackend::withString`).
    Buffer,
}

/// SVG element tag enum mirroring `svg.rs::SVGTag`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SvgTag {
    /// `<svg>` root container.
    Svg,
    /// `<circle>` primitive.
    Circle,
    /// `<line>` primitive.
    Line,
    /// `<polygon>` filled primitive.
    Polygon,
    /// `<polyline>` stroked path primitive.
    Polyline,
    /// `<rect>` primitive.
    Rectangle,
    /// `<text>` element.
    Text,
    /// `<image>` embedded bitmap element.
    Image,
}

/// Returns the lowercase SVG element tag name (`SVGTag::to_tag_name`).
pub fn svgTagToName(tag: SvgTag): string {
    match (tag) {
        SvgTag.Svg => return "svg",
        SvgTag.Circle => return "circle",
        SvgTag.Line => return "line",
        SvgTag.Polyline => return "polyline",
        SvgTag.Rectangle => return "rect",
        SvgTag.Text => return "text",
        SvgTag.Image => return "image",
        SvgTag.Polygon => return "polygon",
    }
}

/// A single `(key, value)` XML attribute pair for `SVGBackend::openTag`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SvgAttr {
    /// Attribute name (e.g. `"fill"`, `"stroke-width"`).
    pub key: string,
    /// Unescaped attribute value (XML-escaped automatically on write).
    pub value: string,
}

// ============================================================================
// Base64 Encoding (1:1 Port of `svg.rs::cvt_base64` & `blit_bitmap` Encoder)
// ============================================================================

/// Converts a 6-bit value (`0..=63`) to its Base64 ASCII byte (`svg.rs::cvt_base64`).
pub fn cvtBase64(val: u8): u8 {
    if (val < 26) {
        return 0x41 + val; // 'A' + val
    }
    if (val < 52) {
        return 0x61 + (val - 26); // 'a' + val - 26
    }
    if (val < 62) {
        return 0x30 + (val - 52); // '0' + val - 52
    }
    if (val == 62) {
        return 0x2B; // '+'
    }
    return 0x2F; // '/'
}

/// Encodes `data` into Base64 into `dst` starting at `pos`, returning the new offset.
///
/// Mirrors the bit-accumulator Base64 encoder in `svg.rs` lines 480–520.
pub fn encodeBase64ToBuf(dst: []u8, pos: usize, data: []const u8): usize {
    let w = pos;
    let rem_bits: u8 = 0;
    let rem_num: u8 = 0;
    let i: usize = 0;
    while (i < data.len) {
        const byte = data[i];
        const shift_left: u3 = (6 - rem_num) as u3;
        const shift_right: u3 = (rem_num + 2) as u3;
        const val: u8 = (rem_bits << shift_left) | (byte >> shift_right);
        const mask: u8 = ((1 as u16 << (2 + rem_num)) - 1) as u8;
        rem_bits = byte & mask;
        rem_num += 2;
        w = psvgWriteByte(dst, w, cvtBase64(val));
        if (rem_num == 6) {
            w = psvgWriteByte(dst, w, cvtBase64(rem_bits));
            rem_bits = 0;
            rem_num = 0;
        }
        i += 1;
    }
    const padding = (3 - (data.len % 3)) % 3;
    if (padding > 0) {
        const shift_left: u3 = (6 - rem_num) as u3;
        const last_val: u8 = rem_bits << shift_left;
        w = psvgWriteByte(dst, w, cvtBase64(last_val));
        let p: usize = 0;
        while (p < padding) {
            w = psvgWriteByte(dst, w, 0x3D); // '='
            p += 1;
        }
    }
    return w;
}

/// Writes `"data:png;base64,"` followed by Base64-encoded PNG bytes into `dst` at `pos`.
pub fn encodePngDataUri(dst: []u8, pos: usize, png_bytes: []const u8): usize {
    let w = psvgWriteStr(dst, pos, "data:png;base64,");
    w = encodeBase64ToBuf(dst, w, png_bytes);
    return w;
}

// ============================================================================
// Full 1:1 `SVGBackend` (Port of `plotters_svg::SVGBackend<'a>` in `svg.rs`)
// ============================================================================

/// The Plotters SVG vector image drawing backend.
///
/// Direct 1:1 port of Rust's `plotters_svg::SVGBackend<'a>` (`svg.rs`).
/// Writes valid XML/SVG directly into a caller-supplied `[]u8` buffer without heap
/// allocation, maintaining an explicit `tag_stack` so `present()` / `dropBackend()`
/// closes every open element cleanly.
pub struct SVGBackend {
    /// Destination byte buffer.
    pub buf: []u8,
    /// Current write cursor in `buf`.
    pub pos: usize,
    /// Set to `true` if a write ran out of buffer space.
    pub overflowed: bool,
    /// Output target mode (`Buffer` or `File`).
    pub target_kind: TargetKind,
    /// Target file path when `target_kind == TargetKind.File`.
    pub file_path: string,
    /// Canvas width in pixels.
    pub width: u32,
    /// Canvas height in pixels.
    pub height: u32,
    /// Stack of open SVG tags awaiting `closeTag()`.
    pub tag_stack: [SVG_TAG_STACK_CAP]SvgTag,
    /// Current number of open tags on `tag_stack`.
    pub tag_depth: usize,
    /// Whether `present()` has already finalized the document.
    pub saved: bool,

    /// Creates a new `SVGBackend` writing into a caller-owned `[]u8` buffer and emits
    /// the root `<svg>` element (`SVGBackend::with_string`).
    pub static fn withString(buf: []u8, width: u32, height: u32): SVGBackend {
        let stack: [SVG_TAG_STACK_CAP]SvgTag = undefined;
        let ret = SVGBackend{
            buf: buf,
            pos: 0,
            overflowed: false,
            target_kind: TargetKind.Buffer,
            file_path: "",
            width: width,
            height: height,
            tag_stack: stack,
            tag_depth: 0,
            saved: false,
        };
        ret.initSvgFile();
        return ret;
    }

    /// Creates a new `SVGBackend` targeting a file path with an internal caller-owned buffer
    /// (`SVGBackend::new`).
    pub static fn newForFile(buf: []u8, path: string, width: u32, height: u32): SVGBackend {
        let stack: [SVG_TAG_STACK_CAP]SvgTag = undefined;
        let ret = SVGBackend{
            buf: buf,
            pos: 0,
            overflowed: false,
            target_kind: TargetKind.File,
            file_path: path,
            width: width,
            height: height,
            tag_stack: stack,
            tag_depth: 0,
            saved: false,
        };
        ret.initSvgFile();
        return ret;
    }

    /// Returns the number of bytes written to `buf`.
    pub fn written(): usize {
        return _.pos;
    }

    /// Returns `true` if the buffer overflowed during rendering.
    pub fn hasOverflow(): bool {
        return _.overflowed;
    }

    /// Returns `true` if `present()` has finalized the SVG output.
    pub fn isSaved(): bool {
        return _.saved;
    }

    /// Returns the current number of unclosed tags on `tag_stack`.
    pub fn tagDepth(): usize {
        return _.tag_depth;
    }

    /// Returns the rendered SVG document prefix as a `string`.
    pub fn slice(): string {
        return _.buf[0.._.pos];
    }

    /// Pushes XML-escaped text onto the backend buffer (`SVGBackend::escape_and_push`).
    pub fn escapeAndPush(*_, value: string) {
        _.pos = psvgEscapeXmlApos(_.buf, _.pos, value);
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
        }
    }

    /// Emits an opening SVG tag with XML-escaped attributes. If `close == true`, emits
    /// a self-closing `/>\n`; otherwise pushes `tag` onto `tag_stack` and emits `>\n`.
    ///
    /// Mirrors `SVGBackend::open_tag`.
    pub fn openTag(*_, tag: SvgTag, attrs: []const SvgAttr, close: bool): bool {
        let w = _.pos;
        w = psvgWriteByte(_.buf, w, 0x3C); // '<'
        w = psvgWriteStr(_.buf, w, svgTagToName(tag));
        let i: usize = 0;
        while (i < attrs.len) {
            w = psvgWriteByte(_.buf, w, 0x20); // ' '
            w = psvgWriteStr(_.buf, w, attrs[i].key);
            w = psvgWriteStr(_.buf, w, "=\"");
            w = psvgEscapeXmlApos(_.buf, w, attrs[i].value);
            w = psvgWriteByte(_.buf, w, 0x22); // '"'
            i += 1;
        }
        if (close) {
            w = psvgWriteStr(_.buf, w, "/>\n");
        } else {
            if (_.tag_depth < SVG_TAG_STACK_CAP) {
                _.tag_stack[_.tag_depth] = tag;
                _.tag_depth += 1;
            }
            w = psvgWriteStr(_.buf, w, ">\n");
        }
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return false;
        }
        return true;
    }

    /// Pops the top tag from `tag_stack` and writes `</tag>\n` (`SVGBackend::close_tag`).
    /// Returns `true` if a tag was closed, or `false` if the stack was empty.
    pub fn closeTag(*_): bool {
        if (_.tag_depth == 0) {
            return false;
        }
        _.tag_depth -= 1;
        const tag = _.tag_stack[_.tag_depth];
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "</");
        w = psvgWriteStr(_.buf, w, svgTagToName(tag));
        w = psvgWriteStr(_.buf, w, ">\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
        }
        return true;
    }

    /// Writes the root `<svg width="..." height="..." viewBox="0 0 W H" xmlns="...">\n` tag
    /// and pushes `SvgTag.Svg` onto `tag_stack` (`SVGBackend::init_svg_file`).
    pub fn initSvgFile(*_) {
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<svg width=\"");
        w = psvgWriteU32(_.buf, w, _.width);
        w = psvgWriteStr(_.buf, w, "\" height=\"");
        w = psvgWriteU32(_.buf, w, _.height);
        w = psvgWriteStr(_.buf, w, "\" viewBox=\"0 0 ");
        w = psvgWriteU32(_.buf, w, _.width);
        w = psvgWriteByte(_.buf, w, 0x20);
        w = psvgWriteU32(_.buf, w, _.height);
        w = psvgWriteStr(_.buf, w, "\" xmlns=\"http://www.w3.org/2000/svg\">\n");
        _.pos = w;
        if (_.tag_depth < SVG_TAG_STACK_CAP) {
            _.tag_stack[_.tag_depth] = SvgTag.Svg;
            _.tag_depth += 1;
        }
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
        }
    }

    /// Embeds a Base64-encoded PNG image as `<image x="..." y="..." width="..." height="..." href="data:png;base64,..."/>\n`.
    ///
    /// Mirrors `SVGBackend::blit_bitmap` (`svg.rs` lines 454–535).
    pub fn blitImageBase64(*_, pos: BackendCoord, img_w: u32, img_h: u32, png_bytes: []const u8): DrawingErrorKind? {
        if (img_w == 0 || img_h == 0) {
            return DrawingErrorKind.InvalidBitmap;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<image x=\"");
        w = psvgWriteI32(_.buf, w, pos.x);
        w = psvgWriteStr(_.buf, w, "\" y=\"");
        w = psvgWriteI32(_.buf, w, pos.y);
        w = psvgWriteStr(_.buf, w, "\" width=\"");
        w = psvgWriteU32(_.buf, w, img_w);
        w = psvgWriteStr(_.buf, w, "\" height=\"");
        w = psvgWriteU32(_.buf, w, img_h);
        w = psvgWriteStr(_.buf, w, "\" href=\"");
        w = encodePngDataUri(_.buf, w, png_bytes);
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }
}

impl DrawingBackend for SVGBackend {
    pub fn getSize(): BackendSize {
        return BackendSize{ width: _.width, height: _.height };
    }

    pub fn ensurePrepared(*_): DrawingErrorKind? {
        if (_.overflowed) {
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn present(*_): DrawingErrorKind? {
        if (!_.saved) {
            while (_.closeTag()) {}
            _.saved = true;
        }
        if (_.overflowed) {
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawPixel(*_, point: BackendCoord, color: BackendColor): DrawingErrorKind? {
        if (color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<rect x=\"");
        w = psvgWriteI32(_.buf, w, point.x);
        w = psvgWriteStr(_.buf, w, "\" y=\"");
        w = psvgWriteI32(_.buf, w, point.y);
        w = psvgWriteStr(_.buf, w, "\" width=\"1\" height=\"1\" stroke=\"none\" opacity=\"");
        w = makeSvgOpacity(_.buf, w, color);
        w = psvgWriteStr(_.buf, w, "\" fill=\"");
        w = makeSvgColor(_.buf, w, color);
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawLineStyled(*_, start: BackendCoord, end_pt: BackendCoord, style: ShapeStyle): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<line opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" stroke=\"");
        w = makeSvgColor(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" stroke-width=\"");
        w = psvgWriteU32(_.buf, w, style.stroke_width);
        w = psvgWriteStr(_.buf, w, "\" x1=\"");
        w = psvgWriteI32(_.buf, w, start.x);
        w = psvgWriteStr(_.buf, w, "\" y1=\"");
        w = psvgWriteI32(_.buf, w, start.y);
        w = psvgWriteStr(_.buf, w, "\" x2=\"");
        w = psvgWriteI32(_.buf, w, end_pt.x);
        w = psvgWriteStr(_.buf, w, "\" y2=\"");
        w = psvgWriteI32(_.buf, w, end_pt.y);
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawRectStyled(*_, upper_left: BackendCoord, bottom_right: BackendCoord, style: ShapeStyle, fill: bool): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<rect x=\"");
        w = psvgWriteI32(_.buf, w, upper_left.x);
        w = psvgWriteStr(_.buf, w, "\" y=\"");
        w = psvgWriteI32(_.buf, w, upper_left.y);
        w = psvgWriteStr(_.buf, w, "\" width=\"");
        w = psvgWriteI32(_.buf, w, bottom_right.x - upper_left.x);
        w = psvgWriteStr(_.buf, w, "\" height=\"");
        w = psvgWriteI32(_.buf, w, bottom_right.y - upper_left.y);
        w = psvgWriteStr(_.buf, w, "\" opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        if (!fill) {
            w = psvgWriteStr(_.buf, w, "\" fill=\"none\" stroke=\"");
            w = makeSvgColor(_.buf, w, style.color);
        } else {
            w = psvgWriteStr(_.buf, w, "\" fill=\"");
            w = makeSvgColor(_.buf, w, style.color);
            w = psvgWriteStr(_.buf, w, "\" stroke=\"none");
        }
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawPath(*_, points: []const BackendCoord, style: ShapeStyle): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<polyline fill=\"none\" opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" stroke=\"");
        w = makeSvgColor(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" stroke-width=\"");
        w = psvgWriteU32(_.buf, w, style.stroke_width);
        w = psvgWriteStr(_.buf, w, "\" points=\"");
        let i: usize = 0;
        while (i < points.len) {
            w = psvgWriteI32(_.buf, w, points[i].x);
            w = psvgWriteByte(_.buf, w, 0x2C); // ','
            w = psvgWriteI32(_.buf, w, points[i].y);
            w = psvgWriteByte(_.buf, w, 0x20); // ' '
            i += 1;
        }
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn fillPolygon(*_, points: []const BackendCoord, style: ShapeStyle): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<polygon opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" fill=\"");
        w = makeSvgColor(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" points=\"");
        let i: usize = 0;
        while (i < points.len) {
            w = psvgWriteI32(_.buf, w, points[i].x);
            w = psvgWriteByte(_.buf, w, 0x2C); // ','
            w = psvgWriteI32(_.buf, w, points[i].y);
            w = psvgWriteByte(_.buf, w, 0x20); // ' '
            i += 1;
        }
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawCircleStyled(*_, center: BackendCoord, radius: u32, style: ShapeStyle, fill: bool): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<circle cx=\"");
        w = psvgWriteI32(_.buf, w, center.x);
        w = psvgWriteStr(_.buf, w, "\" cy=\"");
        w = psvgWriteI32(_.buf, w, center.y);
        w = psvgWriteStr(_.buf, w, "\" r=\"");
        w = psvgWriteU32(_.buf, w, radius);
        w = psvgWriteStr(_.buf, w, "\" opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        if (!fill) {
            w = psvgWriteStr(_.buf, w, "\" fill=\"none\" stroke=\"");
            w = makeSvgColor(_.buf, w, style.color);
        } else {
            w = psvgWriteStr(_.buf, w, "\" fill=\"");
            w = makeSvgColor(_.buf, w, style.color);
            w = psvgWriteStr(_.buf, w, "\" stroke=\"none");
        }
        w = psvgWriteStr(_.buf, w, "\" stroke-width=\"");
        w = psvgWriteU32(_.buf, w, style.stroke_width);
        w = psvgWriteStr(_.buf, w, "\"/>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }

    pub fn drawTextStyled(*_, text: string, style: TextStyle, pos: BackendCoord): DrawingErrorKind? {
        if (style.color.alpha == 0.0) {
            return null;
        }
        const x0 = pos.x;
        const y0 = pos.y;
        const text_anchor = hPosToSvgAnchor(style.pos.h_pos);
        const dy = vPosToSvgDy(style.pos.v_pos);
        const svg_font_size = style.font_size / 1.24;

        let w = _.pos;
        w = psvgWriteStr(_.buf, w, "<text x=\"");
        w = psvgWriteI32(_.buf, w, x0);
        w = psvgWriteStr(_.buf, w, "\" y=\"");
        w = psvgWriteI32(_.buf, w, y0);
        w = psvgWriteStr(_.buf, w, "\" dy=\"");
        w = psvgWriteStr(_.buf, w, dy);
        w = psvgWriteStr(_.buf, w, "\" text-anchor=\"");
        w = psvgWriteStr(_.buf, w, text_anchor);
        w = psvgWriteStr(_.buf, w, "\" font-family=\"");
        w = psvgEscapeXmlApos(_.buf, w, style.font_family);
        w = psvgWriteStr(_.buf, w, "\" font-size=\"");
        w = psvgWriteF64(_.buf, w, svg_font_size);
        w = psvgWriteStr(_.buf, w, "\" opacity=\"");
        w = makeSvgOpacity(_.buf, w, style.color);
        w = psvgWriteStr(_.buf, w, "\" fill=\"");
        w = makeSvgColor(_.buf, w, style.color);
        w = psvgWriteByte(_.buf, w, 0x22); // '"'

        match (style.font_style) {
            FontStyle.Normal => {},
            FontStyle.Bold => {
                w = psvgWriteStr(_.buf, w, " font-weight=\"bold\"");
            },
            FontStyle.Italic => {
                w = psvgWriteStr(_.buf, w, " font-style=\"italic\"");
            },
            FontStyle.Oblique => {
                w = psvgWriteStr(_.buf, w, " font-style=\"oblique\"");
            },
        }

        const deg = fontTransformDegrees(style.transform);
        if (deg > 0) {
            w = psvgWriteStr(_.buf, w, " transform=\"rotate(");
            w = psvgWriteU32(_.buf, w, deg);
            w = psvgWriteStr(_.buf, w, ", ");
            w = psvgWriteI32(_.buf, w, x0);
            w = psvgWriteStr(_.buf, w, ", ");
            w = psvgWriteI32(_.buf, w, y0);
            w = psvgWriteStr(_.buf, w, ")\"");
        }

        w = psvgWriteStr(_.buf, w, ">\n");
        w = psvgEscapeXmlApos(_.buf, w, text);
        w = psvgWriteStr(_.buf, w, "\n</text>\n");
        _.pos = w;
        if (_.pos >= _.buf.len) {
            _.overflowed = true;
            return DrawingErrorKind.BufferOverflow;
        }
        return null;
    }
}

impl DropBackend for SVGBackend {
    pub fn dropBackend(*_) {
        if (!_.saved) {
            * = _.present();
        }
    }
}

// ============================================================================
// Feature-Gated Parity (`#[cfg(feature = "debug")]` & `#[cfg(feature = "image")]`)
// ============================================================================

/// Draws a red bounding rectangle and anchor marker circle around a text layout box.
///
/// Mirrors the `#[cfg(feature = "debug")]` block inside `SVGBackend::draw_text` (`svg.rs` lines 379–402).
@cfg(feature = "debug")
pub fn drawDebugTextBounds(
    backend: *SVGBackend,
    x0: i32,
    y0: i32,
    fx0: i32,
    fy0: i32,
    fx1: i32,
    fy1: i32,
    anchor: Pos,
): DrawingErrorKind? {
    let bx = x0;
    match (anchor.h_pos) {
        HPos.Left => { bx = x0; },
        HPos.Center => { bx = x0 - (fx1 / 2) + (fx0 / 2); },
        HPos.Right => { bx = x0 - fx1 + fx0; },
    }
    let by = y0;
    match (anchor.v_pos) {
        VPos.Top => { by = y0; },
        VPos.Center => { by = y0 - (fy1 / 2) + (fy0 / 2); },
        VPos.Bottom => { by = y0 - fy1 + fy0; },
    }
    const red_style = ShapeStyle.new(BackendColor.red());
    if (err := backend.drawRectStyled(
        BackendCoord.new(bx, by),
        BackendCoord.new(bx + fx1 - fx0, by + fy1 - fy0),
        red_style,
        false,
    )) {
        return err;
    }
    return backend.drawCircleStyled(BackendCoord.new(bx, by), 2, red_style, false);
}

/// Blits PNG-encoded bitmap bytes into `backend` as an inline Base64 `<image>` tag.
///
/// Mirrors `#[cfg(all(not(target_arch = "wasm32"), feature = "image"))] fn blit_bitmap`
/// (`svg.rs` lines 453–535).
@cfg(feature = "image")
pub fn blitBitmapPng(
    backend: *SVGBackend,
    pos: BackendCoord,
    img_w: u32,
    img_h: u32,
    png_bytes: []const u8,
): DrawingErrorKind? {
    return backend.blitImageBase64(pos, img_w, img_h, png_bytes);
}

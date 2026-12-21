// Source: cp/lib/gfx/raster2d_adv.cp (Production 2D Vector Paths, Strokes, Gradient Brushes & Gaussian Box Shadow)
// Pure CP advanced 2D software rendering module built on top of `Canvas2D` (`lib/gfx/raster2d.cp`).
// Features:
//   - `Path2D` (moveTo/lineTo/quadTo/cubicTo/closePath/rect/roundedRect) + adaptive Bezier flattening
//   - 4x vertical supersampled scanline rasterization with `FillRule.NonZero` and `FillRule.EvenOdd`
//   - Full `StrokeStyle` expander: `LineCap` (Butt/Round/Square), `LineJoin` (Miter/Round/Bevel + miter_limit),
//     and `dash_pattern` + `dash_offset`
//   - `Brush`: `Solid`, `LinearGradient`, `RadialGradient`, `ConicGradient` with `GradientStop` and
//     `SpreadMethod` (Pad/Repeat/Reflect)
//   - `drawBoxShadow`: separable 1D horizontal + vertical Gaussian blur over rounded-rect SDF coverage

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    RasterError,
    ColorRgba,
    ClipRect,
    Point2F,
    Canvas2D,
} from "./raster2d.cp";

const PI: f64 = 3.14159265358979323846;
const TWO_PI: f64 = 6.28318530717958647692;
const KAPPA: f64 = 0.5522847498307936; // 4/3 * (sqrt(2) - 1) for circular arc cubic Bezier

fn advClamp01(v: f64): f64 {
    if (v <= 0.0) return 0.0;
    if (v >= 1.0) return 1.0;
    return v;
}

fn advClampU8(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @as(u8, @intFromFloat(v + 0.5));
}

fn advFloorI32(v: f64): i32 {
    return @as(i32, @intFromFloat(std.math.floor(v)));
}

fn advCeilI32(v: f64): i32 {
    return @as(i32, @intFromFloat(std.math.ceil(v)));
}

fn advAbs(v: f64): f64 {
    return if (v < 0.0) -v else v;
}

fn advMin(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

fn advMax(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

// ============================================================================
// 1. Gradient Brushes (Solid, Linear, Radial, Conic)
// ============================================================================

/// How a gradient behaves outside the `[0.0, 1.0]` stop range.
pub enum SpreadMethod {
    Pad,
    Repeat,
    Reflect,
}

/// A single color stop along a gradient axis (`offset` in `0.0..=1.0`).
pub struct GradientStop {
    offset: f64 = 0.0,
    color: ColorRgba = ColorRgba.black(),

    pub static fn init(offset: f64, color: ColorRgba): GradientStop {
        return GradientStop{ offset: offset, color: color };
    }
}

/// Linear gradient from `(x0, y0)` to `(x1, y1)`.
pub struct LinearGradient {
    x0: f64 = 0.0,
    y0: f64 = 0.0,
    x1: f64 = 1.0,
    y1: f64 = 0.0,
    stops: []const GradientStop = [],
    spread: SpreadMethod = SpreadMethod.Pad,

    pub static fn init(
        x0: f64,
        y0: f64,
        x1: f64,
        y1: f64,
        stops: []const GradientStop,
        spread: SpreadMethod,
    ): LinearGradient {
        return LinearGradient{
            x0: x0,
            y0: y0,
            x1: x1,
            y1: y1,
            stops: stops,
            spread: spread,
        };
    }
}

/// Radial gradient centered at `(cx, cy)` with outer `radius`.
pub struct RadialGradient {
    cx: f64 = 0.0,
    cy: f64 = 0.0,
    radius: f64 = 1.0,
    stops: []const GradientStop = [],
    spread: SpreadMethod = SpreadMethod.Pad,

    pub static fn init(
        cx: f64,
        cy: f64,
        radius: f64,
        stops: []const GradientStop,
        spread: SpreadMethod,
    ): RadialGradient {
        return RadialGradient{
            cx: cx,
            cy: cy,
            radius: radius,
            stops: stops,
            spread: spread,
        };
    }
}

/// Conic (sweep) gradient centered at `(cx, cy)` starting at `start_angle` (radians).
pub struct ConicGradient {
    cx: f64 = 0.0,
    cy: f64 = 0.0,
    start_angle: f64 = 0.0,
    stops: []const GradientStop = [],
    spread: SpreadMethod = SpreadMethod.Pad,

    pub static fn init(
        cx: f64,
        cy: f64,
        start_angle: f64,
        stops: []const GradientStop,
        spread: SpreadMethod,
    ): ConicGradient {
        return ConicGradient{
            cx: cx,
            cy: cy,
            start_angle: start_angle,
            stops: stops,
            spread: spread,
        };
    }
}

/// Discriminator for `Brush`.
pub enum BrushKind {
    Solid,
    Linear,
    Radial,
    Conic,
}

fn applySpread(t: f64, spread: SpreadMethod): f64 {
    return switch (spread) {
        .Pad => advClamp01(t),
        .Repeat => t - std.math.floor(t),
        .Reflect => blk: {
            const p = t - 2.0 * std.math.floor(t * 0.5);
            break :blk if (p > 1.0) (2.0 - p) else p;
        },
    };
}

fn sampleStops(stops: []const GradientStop, t_in: f64, spread: SpreadMethod): ColorRgba {
    if (stops.len == 0) return ColorRgba.transparent();
    if (stops.len == 1) return stops[0].color;

    const t = applySpread(t_in, spread);

    if (t <= stops[0].offset) return stops[0].color;
    const last = stops.len - 1;
    if (t >= stops[last].offset) return stops[last].color;

    let i: usize = 0;
    while (i < last) : (i += 1) {
        const s0 = stops[i];
        const s1 = stops[i + 1];
        if (t >= s0.offset && t <= s1.offset) {
            const span = s1.offset - s0.offset;
            if (span <= 1e-9) return s1.color;
            const f = advClamp01((t - s0.offset) / span);
            return ColorRgba{
                r: advClampU8((s0.color.r as f64) * (1.0 - f) + (s1.color.r as f64) * f),
                g: advClampU8((s0.color.g as f64) * (1.0 - f) + (s1.color.g as f64) * f),
                b: advClampU8((s0.color.b as f64) * (1.0 - f) + (s1.color.b as f64) * f),
                a: advClampU8((s0.color.a as f64) * (1.0 - f) + (s1.color.a as f64) * f),
            };
        }
    }
    return stops[last].color;
}

/// Paint brush supporting solid colors and linear, radial, or conic gradients.
pub struct Brush {
    kind: BrushKind = BrushKind.Solid,
    solid: ColorRgba = ColorRgba.black(),
    linear: LinearGradient = LinearGradient{},
    radial: RadialGradient = RadialGradient{},
    conic: ConicGradient = ConicGradient{},

    pub static fn solidColor(color: ColorRgba): Brush {
        return Brush{
            kind: BrushKind.Solid,
            solid: color,
        };
    }

    pub static fn linearGradient(grad: LinearGradient): Brush {
        return Brush{
            kind: BrushKind.Linear,
            linear: grad,
        };
    }

    pub static fn radialGradient(grad: RadialGradient): Brush {
        return Brush{
            kind: BrushKind.Radial,
            radial: grad,
        };
    }

    pub static fn conicGradient(grad: ConicGradient): Brush {
        return Brush{
            kind: BrushKind.Conic,
            conic: grad,
        };
    }

    /// Evaluates the brush color at canvas coordinate `(x, y)`.
    pub fn sample(x: f64, y: f64): ColorRgba {
        return switch (_.kind) {
            .Solid => _.solid,
            .Linear => blk: {
                const dx = _.linear.x1 - _.linear.x0;
                const dy = _.linear.y1 - _.linear.y0;
                const len2 = dx * dx + dy * dy;
                if (len2 <= 1e-12) {
                    break :blk sampleStops(_.linear.stops, 0.0, _.linear.spread);
                }
                const t = ((x - _.linear.x0) * dx + (y - _.linear.y0) * dy) / len2;
                break :blk sampleStops(_.linear.stops, t, _.linear.spread);
            },
            .Radial => blk: {
                if (_.radial.radius <= 1e-9) {
                    break :blk sampleStops(_.radial.stops, 1.0, _.radial.spread);
                }
                const dx = x - _.radial.cx;
                const dy = y - _.radial.cy;
                const dist = std.math.sqrt(dx * dx + dy * dy);
                const t = dist / _.radial.radius;
                break :blk sampleStops(_.radial.stops, t, _.radial.spread);
            },
            .Conic => blk: {
                const dx = x - _.conic.cx;
                const dy = y - _.conic.cy;
                let angle = std.math.atan2(dy, dx) - _.conic.start_angle;
                // Normalize angle to [0, 2*PI)
                angle = angle - TWO_PI * std.math.floor(angle / TWO_PI);
                const t = angle / TWO_PI;
                break :blk sampleStops(_.conic.stops, t, _.conic.spread);
            },
        };
    }
}

/// Fills an axis-aligned rectangle using any `Brush` (solid or gradient) with sub-pixel edge AA.
pub fn fillRectWithBrush(canvas: *Canvas2D, x: f64, y: f64, w: f64, h: f64, brush: *const Brush) {
    if (w <= 0.0 || h <= 0.0) return;
    const x0 = x;
    const y0 = y;
    const x1 = x + w;
    const y1 = y + h;

    let min_x = advFloorI32(x0);
    let min_y = advFloorI32(y0);
    let max_x = advCeilI32(x1);
    let max_y = advCeilI32(y1);

    if (min_x < canvas.clip.x) min_x = canvas.clip.x;
    if (min_y < canvas.clip.y) min_y = canvas.clip.y;
    if (max_x > canvas.clip.x + canvas.clip.w) max_x = canvas.clip.x + canvas.clip.w;
    if (max_y > canvas.clip.y + canvas.clip.h) max_y = canvas.clip.y + canvas.clip.h;

    let py = min_y;
    while (py < max_y) : (py += 1) {
        const fy = py as f64;
        const cy = advClamp01(advMin(fy + 1.0, y1) - advMax(fy, y0));
        if (cy <= 0.0) continue;
        let px = min_x;
        while (px < max_x) : (px += 1) {
            const fx = px as f64;
            const cx = advClamp01(advMin(fx + 1.0, x1) - advMax(fx, x0));
            if (cx <= 0.0) continue;
            const col = brush.sample(fx + 0.5, fy + 0.5);
            if (col.a > 0) {
                canvas.blendPixel(px, py, col, cx * cy);
            }
        }
    }
}

/// Blits an 8-bit grayscale coverage mask onto `canvas`, sampling per-pixel color from `brush`
/// (supports solid colors and linear/radial/conic gradients, e.g. for gradient text rendering).
pub fn blitAlphaMaskWithBrush(
    canvas: *Canvas2D,
    dst_x: i32,
    dst_y: i32,
    mask_w: u32,
    mask_h: u32,
    mask: []const u8,
    brush: *const Brush,
) {
    if (mask_w == 0 || mask_h == 0) return;
    const needed = (@as(usize, mask_w)) * (@as(usize, mask_h));
    if (mask.len < needed) return;

    const clip_x0 = canvas.clip.x;
    const clip_y0 = canvas.clip.y;
    const clip_x1 = canvas.clip.x + canvas.clip.w;
    const clip_y1 = canvas.clip.y + canvas.clip.h;
    if (clip_x0 >= clip_x1 || clip_y0 >= clip_y1) return;

    let my: u32 = 0;
    while (my < mask_h) : (my += 1) {
        const py = dst_y + (my as i32);
        if (py < clip_y0 || py >= clip_y1) continue;
        const fy = (py as f64) + 0.5;
        const row_off = (my as usize) * (mask_w as usize);
        let mx: u32 = 0;
        while (mx < mask_w) : (mx += 1) {
            const alpha = mask[row_off + (mx as usize)];
            if (alpha == 0) continue;
            const px = dst_x + (mx as i32);
            if (px < clip_x0 || px >= clip_x1) continue;
            const col = brush.sample((px as f64) + 0.5, fy);
            if (col.a > 0) {
                canvas.blendPixel(px, py, col, (alpha as f64) / 255.0);
            }
        }
    }
}

struct SvgNumResult {
    val: f64 = 0.0,
    next_pos: usize = 0,
    ok: bool = false,
}

fn advParseSvgNumber(d: []const u8, start_pos: usize): SvgNumResult {
    let i = start_pos;
    while (i < d.len && (d[i] == ' ' || d[i] == '\t' || d[i] == '\r' || d[i] == '\n' || d[i] == ',')) : (i += 1) {}
    if (i >= d.len) {
        return SvgNumResult{ val: 0.0, next_pos: i, ok: false };
    }
    const start = i;
    if (d[i] == '+' || d[i] == '-') i += 1;
    let has_digit = false;
    while (i < d.len && d[i] >= '0' && d[i] <= '9') : (i += 1) {
        has_digit = true;
    }
    if (i < d.len && d[i] == '.') {
        i += 1;
        while (i < d.len && d[i] >= '0' && d[i] <= '9') : (i += 1) {
            has_digit = true;
        }
    }
    if (!has_digit) {
        return SvgNumResult{ val: 0.0, next_pos: start, ok: false };
    }
    if (i < d.len && (d[i] == 'e' || d[i] == 'E')) {
        const exp_start = i;
        i += 1;
        if (i < d.len && (d[i] == '+' || d[i] == '-')) i += 1;
        let has_exp_digit = false;
        while (i < d.len && d[i] >= '0' && d[i] <= '9') : (i += 1) {
            has_exp_digit = true;
        }
        if (!has_exp_digit) {
            i = exp_start;
        }
    }
    const parsed = std.fmt.parseFloat(f64, d[start..i]) catch {
        return SvgNumResult{ val: 0.0, next_pos: start, ok: false };
    };
    return SvgNumResult{ val: parsed, next_pos: i, ok: true };
}

// ============================================================================
// 2. Vector Path2D & Adaptive Curve Flattening
// ============================================================================

/// Command tag inside `Path2D`.
pub enum PathCmdKind {
    MoveTo,
    LineTo,
    QuadTo,
    CubicTo,
    Close,
}

/// Single vector path command.
pub struct PathCmd {
    kind: PathCmdKind = PathCmdKind.MoveTo,
    x1: f64 = 0.0,
    y1: f64 = 0.0,
    x2: f64 = 0.0,
    y2: f64 = 0.0,
    x3: f64 = 0.0,
    y3: f64 = 0.0,
}

/// Mutable 2D vector path supporting lines, quadratic/cubic Beziers, rects and rounded rects.
pub struct Path2D {
    cmds: ManagedVec<PathCmd> = ManagedVec<PathCmd>{
        alloc: undefined,
        buf: &.{},
        len: 0,
        items: &.{},
    },

    pub static fn init(): Path2D {
        return Path2D{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cmds.alloc = alloc;
        _.cmds.deinit();
    }

    pub fn clear(*_) {
        _.cmds.clearRetainingCapacity();
    }

    pub fn moveTo(*_, alloc: std.mem.Allocator, x: f64, y: f64): void ! RasterError {
        _.cmds.alloc = alloc;
        _.cmds.push(PathCmd{
            kind: PathCmdKind.MoveTo,
            x1: x,
            y1: y,
        }) catch return RasterError.OutOfMemory;
    }

    pub fn lineTo(*_, alloc: std.mem.Allocator, x: f64, y: f64): void ! RasterError {
        _.cmds.alloc = alloc;
        _.cmds.push(PathCmd{
            kind: PathCmdKind.LineTo,
            x1: x,
            y1: y,
        }) catch return RasterError.OutOfMemory;
    }

    pub fn quadTo(*_, alloc: std.mem.Allocator, cx: f64, cy: f64, x: f64, y: f64): void ! RasterError {
        _.cmds.alloc = alloc;
        _.cmds.push(PathCmd{
            kind: PathCmdKind.QuadTo,
            x1: cx,
            y1: cy,
            x2: x,
            y2: y,
        }) catch return RasterError.OutOfMemory;
    }

    pub fn cubicTo(
        *_,
        alloc: std.mem.Allocator,
        cx1: f64,
        cy1: f64,
        cx2: f64,
        cy2: f64,
        x: f64,
        y: f64,
    ): void ! RasterError {
        _.cmds.alloc = alloc;
        _.cmds.push(PathCmd{
            kind: PathCmdKind.CubicTo,
            x1: cx1,
            y1: cy1,
            x2: cx2,
            y2: cy2,
            x3: x,
            y3: y,
        }) catch return RasterError.OutOfMemory;
    }

    pub fn closePath(*_, alloc: std.mem.Allocator): void ! RasterError {
        _.cmds.alloc = alloc;
        _.cmds.push(PathCmd{
            kind: PathCmdKind.Close,
        }) catch return RasterError.OutOfMemory;
    }

    /// Appends a clockwise axis-aligned rectangle subpath.
    pub fn rect(*_, alloc: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64): void ! RasterError {
        if (w <= 0.0 || h <= 0.0) return;
        _.moveTo(alloc, x, y)?;
        _.lineTo(alloc, x + w, y)?;
        _.lineTo(alloc, x + w, y + h)?;
        _.lineTo(alloc, x, y + h)?;
        _.closePath(alloc)?;
    }

    /// Appends a clockwise rounded rectangle subpath using cubic Bezier circular arcs.
    pub fn roundedRect(*_, alloc: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64, radius: f64): void ! RasterError {
        if (w <= 0.0 || h <= 0.0) return;
        let r = radius;
        if (r < 0.0) r = 0.0;
        const max_r = advMin(w, h) * 0.5;
        if (r > max_r) r = max_r;
        if (r <= 1e-6) {
            _.rect(alloc, x, y, w, h)?;
            return;
        }
        const k = r * KAPPA;
        const x1 = x + w;
        const y1 = y + h;

        _.moveTo(alloc, x + r, y)?;
        _.lineTo(alloc, x1 - r, y)?;
        _.cubicTo(alloc, x1 - r + k, y, x1, y + r - k, x1, y + r)?;
        _.lineTo(alloc, x1, y1 - r)?;
        _.cubicTo(alloc, x1, y1 - r + k, x1 - r + k, y1, x1 - r, y1)?;
        _.lineTo(alloc, x + r, y1)?;
        _.cubicTo(alloc, x + r - k, y1, x, y1 - r + k, x, y1 - r)?;
        _.lineTo(alloc, x, y + r)?;
        _.cubicTo(alloc, x, y + r - k, x + r - k, y, x + r, y)?;
        _.closePath(alloc)?;
    }

    /// Appends a clockwise rounded rectangle subpath with four independent corner radii.
    /// Follows CSS Backgrounds & Borders Level 3 proportional corner scaling when
    /// adjacent radii sum exceeds the corresponding edge length.
    pub fn roundedRect4(
        *_,
        alloc: std.mem.Allocator,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        r_tl: f64,
        r_tr: f64,
        r_br: f64,
        r_bl: f64,
    ): void ! RasterError {
        if (w <= 0.0 || h <= 0.0) return;
        let tl = advMax(0.0, r_tl);
        let tr = advMax(0.0, r_tr);
        let br = advMax(0.0, r_br);
        let bl = advMax(0.0, r_bl);

        let scale: f64 = 1.0;
        if (tl + tr > 0.0) {
            const f_top = w / (tl + tr);
            if (f_top < scale) scale = f_top;
        }
        if (tr + br > 0.0) {
            const f_right = h / (tr + br);
            if (f_right < scale) scale = f_right;
        }
        if (br + bl > 0.0) {
            const f_bottom = w / (br + bl);
            if (f_bottom < scale) scale = f_bottom;
        }
        if (bl + tl > 0.0) {
            const f_left = h / (bl + tl);
            if (f_left < scale) scale = f_left;
        }
        tl *= scale;
        tr *= scale;
        br *= scale;
        bl *= scale;

        if (tl <= 1.0e-6 && tr <= 1.0e-6 && br <= 1.0e-6 && bl <= 1.0e-6) {
            _.rect(alloc, x, y, w, h)?;
            return;
        }

        const x1 = x + w;
        const y1 = y + h;

        _.moveTo(alloc, x + tl, y)?;
        _.lineTo(alloc, x1 - tr, y)?;
        if (tr > 1.0e-6) {
            const k = tr * KAPPA;
            _.cubicTo(alloc, x1 - tr + k, y, x1, y + tr - k, x1, y + tr)?;
        }
        _.lineTo(alloc, x1, y1 - br)?;
        if (br > 1.0e-6) {
            const k = br * KAPPA;
            _.cubicTo(alloc, x1, y1 - br + k, x1 - br + k, y1, x1 - br, y1)?;
        }
        _.lineTo(alloc, x + bl, y1)?;
        if (bl > 1.0e-6) {
            const k = bl * KAPPA;
            _.cubicTo(alloc, x + bl - k, y1, x, y1 - bl + k, x, y1 - bl)?;
        }
        _.lineTo(alloc, x, y + tl)?;
        if (tl > 1.0e-6) {
            const k = tl * KAPPA;
            _.cubicTo(alloc, x, y + tl - k, x + tl - k, y, x + tl, y)?;
        }
        _.closePath(alloc)?;
    }

    /// Appends a clockwise axis-aligned ellipse centered at `(cx, cy)` with radii `(rx, ry)`.
    pub fn ellipse(*_, alloc: std.mem.Allocator, cx: f64, cy: f64, rx: f64, ry: f64): void ! RasterError {
        if (rx <= 0.0 || ry <= 0.0) return;
        const kx = rx * KAPPA;
        const ky = ry * KAPPA;
        _.moveTo(alloc, cx + rx, cy)?;
        _.cubicTo(alloc, cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry)?;
        _.cubicTo(alloc, cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy)?;
        _.cubicTo(alloc, cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry)?;
        _.cubicTo(alloc, cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy)?;
        _.closePath(alloc)?;
    }

    /// Parses an SVG path data string `d` (supporting `M/m`, `L/l`, `H/h`, `V/v`, `C/c`, `Q/q`, `Z/z`)
    /// and appends the transformed commands `(offset_x + x * scale_x, offset_y + y * scale_y)`.
    pub fn parseSvgPath(
        *_,
        alloc: std.mem.Allocator,
        d: []const u8,
        offset_x: f64,
        offset_y: f64,
        scale_x: f64,
        scale_y: f64,
    ): void ! RasterError {
        if (d.len == 0) return;

        let cur_x: f64 = 0.0;
        let cur_y: f64 = 0.0;
        let start_x: f64 = 0.0;
        let start_y: f64 = 0.0;
        let cmd: u8 = 0;
        let pos: usize = 0;

        while (pos < d.len) {
            while (pos < d.len && (d[pos] == ' ' || d[pos] == '\t' || d[pos] == '\r' || d[pos] == '\n' || d[pos] == ',')) : (pos += 1) {}
            if (pos >= d.len) break;

            const ch = d[pos];
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) {
                cmd = ch;
                pos += 1;
                if (cmd == 'Z' || cmd == 'z') {
                    _.closePath(alloc)?;
                    cur_x = start_x;
                    cur_y = start_y;
                    continue;
                }
            }
            if (cmd == 0) break;

            if (cmd == 'M' || cmd == 'm') {
                const rx = advParseSvgNumber(d, pos);
                if (!rx.ok) break;
                pos = rx.next_pos;
                const ry = advParseSvgNumber(d, pos);
                if (!ry.ok) break;
                pos = ry.next_pos;
                if (cmd == 'M') {
                    cur_x = rx.val;
                    cur_y = ry.val;
                    cmd = 'L';
                } else {
                    cur_x += rx.val;
                    cur_y += ry.val;
                    cmd = 'l';
                }
                start_x = cur_x;
                start_y = cur_y;
                _.moveTo(alloc, offset_x + cur_x * scale_x, offset_y + cur_y * scale_y)?;
            } else if (cmd == 'L' || cmd == 'l') {
                const rx = advParseSvgNumber(d, pos);
                if (!rx.ok) break;
                pos = rx.next_pos;
                const ry = advParseSvgNumber(d, pos);
                if (!ry.ok) break;
                pos = ry.next_pos;
                if (cmd == 'L') {
                    cur_x = rx.val;
                    cur_y = ry.val;
                } else {
                    cur_x += rx.val;
                    cur_y += ry.val;
                }
                _.lineTo(alloc, offset_x + cur_x * scale_x, offset_y + cur_y * scale_y)?;
            } else if (cmd == 'H' || cmd == 'h') {
                const rx = advParseSvgNumber(d, pos);
                if (!rx.ok) break;
                pos = rx.next_pos;
                if (cmd == 'H') {
                    cur_x = rx.val;
                } else {
                    cur_x += rx.val;
                }
                _.lineTo(alloc, offset_x + cur_x * scale_x, offset_y + cur_y * scale_y)?;
            } else if (cmd == 'V' || cmd == 'v') {
                const ry = advParseSvgNumber(d, pos);
                if (!ry.ok) break;
                pos = ry.next_pos;
                if (cmd == 'V') {
                    cur_y = ry.val;
                } else {
                    cur_y += ry.val;
                }
                _.lineTo(alloc, offset_x + cur_x * scale_x, offset_y + cur_y * scale_y)?;
            } else if (cmd == 'C' || cmd == 'c') {
                const rx1 = advParseSvgNumber(d, pos);
                if (!rx1.ok) break;
                pos = rx1.next_pos;
                const ry1 = advParseSvgNumber(d, pos);
                if (!ry1.ok) break;
                pos = ry1.next_pos;
                const rx2 = advParseSvgNumber(d, pos);
                if (!rx2.ok) break;
                pos = rx2.next_pos;
                const ry2 = advParseSvgNumber(d, pos);
                if (!ry2.ok) break;
                pos = ry2.next_pos;
                const rx3 = advParseSvgNumber(d, pos);
                if (!rx3.ok) break;
                pos = rx3.next_pos;
                const ry3 = advParseSvgNumber(d, pos);
                if (!ry3.ok) break;
                pos = ry3.next_pos;
                let cx1 = rx1.val;
                let cy1 = ry1.val;
                let cx2 = rx2.val;
                let cy2 = ry2.val;
                let nx = rx3.val;
                let ny = ry3.val;
                if (cmd == 'c') {
                    cx1 += cur_x;
                    cy1 += cur_y;
                    cx2 += cur_x;
                    cy2 += cur_y;
                    nx += cur_x;
                    ny += cur_y;
                }
                cur_x = nx;
                cur_y = ny;
                _.cubicTo(
                    alloc,
                    offset_x + cx1 * scale_x,
                    offset_y + cy1 * scale_y,
                    offset_x + cx2 * scale_x,
                    offset_y + cy2 * scale_y,
                    offset_x + nx * scale_x,
                    offset_y + ny * scale_y,
                )?;
            } else if (cmd == 'Q' || cmd == 'q') {
                const rx1 = advParseSvgNumber(d, pos);
                if (!rx1.ok) break;
                pos = rx1.next_pos;
                const ry1 = advParseSvgNumber(d, pos);
                if (!ry1.ok) break;
                pos = ry1.next_pos;
                const rx2 = advParseSvgNumber(d, pos);
                if (!rx2.ok) break;
                pos = rx2.next_pos;
                const ry2 = advParseSvgNumber(d, pos);
                if (!ry2.ok) break;
                pos = ry2.next_pos;
                let cx1 = rx1.val;
                let cy1 = ry1.val;
                let nx = rx2.val;
                let ny = ry2.val;
                if (cmd == 'q') {
                    cx1 += cur_x;
                    cy1 += cur_y;
                    nx += cur_x;
                    ny += cur_y;
                }
                cur_x = nx;
                cur_y = ny;
                _.quadTo(
                    alloc,
                    offset_x + cx1 * scale_x,
                    offset_y + cy1 * scale_y,
                    offset_x + nx * scale_x,
                    offset_y + ny * scale_y,
                )?;
            } else {
                const rn = advParseSvgNumber(d, pos);
                if (rn.ok) {
                    pos = rn.next_pos;
                } else {
                    pos += 1;
                }
            }
        }
    }
}

struct FlattenedSubpath {
    points: ManagedVec<Point2F>,
    closed: bool = false,

    fn deinit(*_) {
        _.points.deinit();
    }
}

fn flattenQuadRecursive(
    pts: *ManagedVec<Point2F>,
    x0: f64,
    y0: f64,
    cx: f64,
    cy: f64,
    x1: f64,
    y1: f64,
    tol2: f64,
    depth: u32,
): void ! RasterError {
    // Midpoint deviation from chord: (x0 + x1 - 2*cx) / 4
    const dx = (x0 + x1 - 2.0 * cx) * 0.25;
    const dy = (y0 + y1 - 2.0 * cy) * 0.25;
    if (depth >= 10 || (dx * dx + dy * dy) <= tol2) {
        pts.push(Point2F.init(x1, y1)) catch return RasterError.OutOfMemory;
        return;
    }
    const q0x = (x0 + cx) * 0.5;
    const q0y = (y0 + cy) * 0.5;
    const q1x = (cx + x1) * 0.5;
    const q1y = (cy + y1) * 0.5;
    const mx = (q0x + q1x) * 0.5;
    const my = (q0y + q1y) * 0.5;
    flattenQuadRecursive(pts, x0, y0, q0x, q0y, mx, my, tol2, depth + 1)?;
    flattenQuadRecursive(pts, mx, my, q1x, q1y, x1, y1, tol2, depth + 1)?;
}

fn flattenCubicRecursive(
    pts: *ManagedVec<Point2F>,
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x3: f64,
    y3: f64,
    tol2: f64,
    depth: u32,
): void ! RasterError {
    // Wang/De Casteljau flatness bound: max deviation of control points from chord thirds
    const dx1 = 3.0 * x1 - 2.0 * x0 - x3;
    const dy1 = 3.0 * y1 - 2.0 * y0 - y3;
    const dx2 = 3.0 * x2 - x0 - 2.0 * x3;
    const dy2 = 3.0 * y2 - y0 - 2.0 * y3;
    const err1 = dx1 * dx1 + dy1 * dy1;
    const err2 = dx2 * dx2 + dy2 * dy2;
    const max_err = advMax(err1, err2);
    if (depth >= 10 || max_err <= 16.0 * tol2) {
        pts.push(Point2F.init(x3, y3)) catch return RasterError.OutOfMemory;
        return;
    }
    const x01 = (x0 + x1) * 0.5;
    const y01 = (y0 + y1) * 0.5;
    const x12 = (x1 + x2) * 0.5;
    const y12 = (y1 + y2) * 0.5;
    const x23 = (x2 + x3) * 0.5;
    const y23 = (y2 + y3) * 0.5;
    const x012 = (x01 + x12) * 0.5;
    const y012 = (y01 + y12) * 0.5;
    const x123 = (x12 + x23) * 0.5;
    const y123 = (y12 + y23) * 0.5;
    const xm = (x012 + x123) * 0.5;
    const ym = (y012 + y123) * 0.5;
    flattenCubicRecursive(pts, x0, y0, x01, y01, x012, y012, xm, ym, tol2, depth + 1)?;
    flattenCubicRecursive(pts, xm, ym, x123, y123, x23, y23, x3, y3, tol2, depth + 1)?;
}

fn flattenPath(
    alloc: std.mem.Allocator,
    path: *const Path2D,
    tolerance: f64,
): ManagedVec<FlattenedSubpath> ! RasterError {
    let subpaths = ManagedVec<FlattenedSubpath>.init(alloc);
    errdefer {
        let di: usize = 0;
        while (di < subpaths.items.len) : (di += 1) {
            subpaths.items[di].deinit();
        }
        subpaths.deinit();
    }

    const tol = if (tolerance > 1e-4) tolerance else 0.25;
    const tol2 = tol * tol;

    let has_cur = false;
    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;

    let ci: usize = 0;
    while (ci < path.cmds.items.len) : (ci += 1) {
        const cmd = path.cmds.items[ci];
        switch (cmd.kind) {
            .MoveTo => {
                let sp = FlattenedSubpath{ points: ManagedVec<Point2F>.init(alloc), closed: false };
                sp.points.push(Point2F.init(cmd.x1, cmd.y1)) catch {
                    sp.deinit();
                    return RasterError.OutOfMemory;
                };
                subpaths.push(sp) catch {
                    sp.deinit();
                    return RasterError.OutOfMemory;
                };
                cur_x = cmd.x1;
                cur_y = cmd.y1;
                start_x = cmd.x1;
                start_y = cmd.y1;
                has_cur = true;
            },
            .LineTo => {
                if (!has_cur) {
                    let sp = FlattenedSubpath{ points: ManagedVec<Point2F>.init(alloc), closed: false };
                    sp.points.push(Point2F.init(cmd.x1, cmd.y1)) catch {
                        sp.deinit();
                        return RasterError.OutOfMemory;
                    };
                    subpaths.push(sp) catch {
                        sp.deinit();
                        return RasterError.OutOfMemory;
                    };
                    start_x = cmd.x1;
                    start_y = cmd.y1;
                    has_cur = true;
                } else {
                    let sp = &subpaths.items[subpaths.items.len - 1];
                    sp.points.push(Point2F.init(cmd.x1, cmd.y1)) catch return RasterError.OutOfMemory;
                }
                cur_x = cmd.x1;
                cur_y = cmd.y1;
            },
            .QuadTo => {
                if (!has_cur) continue;
                let sp = &subpaths.items[subpaths.items.len - 1];
                flattenQuadRecursive(&sp.points, cur_x, cur_y, cmd.x1, cmd.y1, cmd.x2, cmd.y2, tol2, 0)?;
                cur_x = cmd.x2;
                cur_y = cmd.y2;
            },
            .CubicTo => {
                if (!has_cur) continue;
                let sp = &subpaths.items[subpaths.items.len - 1];
                flattenCubicRecursive(
                    &sp.points,
                    cur_x,
                    cur_y,
                    cmd.x1,
                    cmd.y1,
                    cmd.x2,
                    cmd.y2,
                    cmd.x3,
                    cmd.y3,
                    tol2,
                    0,
                )?;
                cur_x = cmd.x3;
                cur_y = cmd.y3;
            },
            .Close => {
                if (!has_cur || subpaths.items.len == 0) continue;
                let sp = &subpaths.items[subpaths.items.len - 1];
                sp.closed = true;
                cur_x = start_x;
                cur_y = start_y;
            },
        }
    }

    return subpaths;
}

// ============================================================================
// 3. Scanline AA Path Filling (FillRule.NonZero & FillRule.EvenOdd)
// ============================================================================

/// Winding rule for vector path filling.
pub enum FillRule {
    NonZero,
    EvenOdd,
}

struct DirEdge {
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    dir: i32, // +1 downward (y1 > y0), -1 upward (y1 < y0)
}

struct ScanHit {
    x: f64,
    dir: i32,
}

fn appendPolygonEdges(edges: *ManagedVec<DirEdge>, pts: []const Point2F): void ! RasterError {
    if (pts.len < 2) return;
    let i: usize = 0;
    while (i < pts.len) : (i += 1) {
        const a = pts[i];
        const b = pts[(i + 1) % pts.len];
        const dy = b.y - a.y;
        if (advAbs(dy) <= 1e-9) continue;
        const dir: i32 = if (dy > 0.0) 1 else -1;
        edges.push(DirEdge{
            x0: a.x,
            y0: a.y,
            x1: b.x,
            y1: b.y,
            dir: dir,
        }) catch return RasterError.OutOfMemory;
    }
}

fn fillEdgesWithBrush(
    canvas: *Canvas2D,
    edges: []const DirEdge,
    rule: FillRule,
    brush: *const Brush,
): void ! RasterError {
    if (edges.len == 0) return;

    let min_xf = advMin(edges[0].x0, edges[0].x1);
    let max_xf = advMax(edges[0].x0, edges[0].x1);
    let min_yf = advMin(edges[0].y0, edges[0].y1);
    let max_yf = advMax(edges[0].y0, edges[0].y1);

    let ei: usize = 1;
    while (ei < edges.len) : (ei += 1) {
        const e = edges[ei];
        min_xf = advMin(min_xf, advMin(e.x0, e.x1));
        max_xf = advMax(max_xf, advMax(e.x0, e.x1));
        min_yf = advMin(min_yf, advMin(e.y0, e.y1));
        max_yf = advMax(max_yf, advMax(e.y0, e.y1));
    }

    let min_x = advFloorI32(min_xf);
    let max_x = advCeilI32(max_xf);
    let min_y = advFloorI32(min_yf);
    let max_y = advCeilI32(max_yf);

    if (min_x < canvas.clip.x) min_x = canvas.clip.x;
    if (min_y < canvas.clip.y) min_y = canvas.clip.y;
    if (max_x > canvas.clip.x + canvas.clip.w) max_x = canvas.clip.x + canvas.clip.w;
    if (max_y > canvas.clip.y + canvas.clip.h) max_y = canvas.clip.y + canvas.clip.h;
    if (min_x >= max_x || min_y >= max_y) return;

    const span_w = (max_x - min_x) as usize;
    let row_cov = unsafe { canvas.allocator.alloc(f64, span_w) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            canvas.allocator.free(row_cov);
        }
    }

    let hits = ManagedVec<ScanHit>.init(canvas.allocator);
    defer hits.deinit();

    const sub_samples: i32 = 4;
    const sub_weight: f64 = 0.25;

    let py = min_y;
    while (py < max_y) : (py += 1) {
        @memset(row_cov, 0.0);

        let s: i32 = 0;
        while (s < sub_samples) : (s += 1) {
            const sy = (py as f64) + ((s as f64) + 0.5) * sub_weight;
            hits.clearRetainingCapacity();

            let i: usize = 0;
            while (i < edges.len) : (i += 1) {
                const e = edges[i];
                if ((e.y0 <= sy && e.y1 > sy) || (e.y1 <= sy && e.y0 > sy)) {
                    const t = (sy - e.y0) / (e.y1 - e.y0);
                    const ix = e.x0 + t * (e.x1 - e.x0);
                    hits.push(ScanHit{ x: ix, dir: e.dir }) catch return RasterError.OutOfMemory;
                }
            }

            // Insertion sort hits by x coordinate
            let a_idx: usize = 1;
            while (a_idx < hits.items.len) : (a_idx += 1) {
                const key = hits.items[a_idx];
                let b_idx = a_idx;
                while (b_idx > 0 && hits.items[b_idx - 1].x > key.x) : (b_idx -= 1) {
                    hits.items[b_idx] = hits.items[b_idx - 1];
                }
                hits.items[b_idx] = key;
            }

            if (rule == FillRule.EvenOdd) {
                let hi: usize = 0;
                while (hi + 1 < hits.items.len) : (hi += 2) {
                    const lx = hits.items[hi].x;
                    const rx = hits.items[hi + 1].x;
                    if (rx <= lx) continue;

                    let px0 = advFloorI32(lx);
                    let px1 = advCeilI32(rx);
                    if (px0 < min_x) px0 = min_x;
                    if (px1 > max_x) px1 = max_x;
                    let px = px0;
                    while (px < px1) : (px += 1) {
                        const fx = px as f64;
                        const c = advClamp01(advMin(fx + 1.0, rx) - advMax(fx, lx));
                        row_cov[(px - min_x) as usize] += c * sub_weight;
                    }
                }
            } else {
                // NonZero winding rule
                let winding: i32 = 0;
                let span_start: f64 = 0.0;
                let hi: usize = 0;
                while (hi < hits.items.len) : (hi += 1) {
                    const prev_w = winding;
                    winding += hits.items[hi].dir;
                    if (prev_w == 0 && winding != 0) {
                        span_start = hits.items[hi].x;
                    } else if (prev_w != 0 && winding == 0) {
                        const lx = span_start;
                        const rx = hits.items[hi].x;
                        if (rx > lx) {
                            let px0 = advFloorI32(lx);
                            let px1 = advCeilI32(rx);
                            if (px0 < min_x) px0 = min_x;
                            if (px1 > max_x) px1 = max_x;
                            let px = px0;
                            while (px < px1) : (px += 1) {
                                const fx = px as f64;
                                const c = advClamp01(advMin(fx + 1.0, rx) - advMax(fx, lx));
                                row_cov[(px - min_x) as usize] += c * sub_weight;
                            }
                        }
                    }
                }
            }
        }

        let xi: usize = 0;
        while (xi < span_w) : (xi += 1) {
            const cov = row_cov[xi];
            if (cov > 0.0) {
                const px = min_x + (xi as i32);
                const col = brush.sample((px as f64) + 0.5, (py as f64) + 0.5);
                if (col.a > 0) {
                    canvas.blendPixel(px, py, col, cov);
                }
            }
        }
    }
}

/// Fills a `Path2D` with a `Brush` using 4x vertical supersampled AA and the specified `FillRule`.
pub fn fillPathWithBrush(
    canvas: *Canvas2D,
    path: *const Path2D,
    rule: FillRule,
    brush: *const Brush,
): void ! RasterError {
    let subpaths = flattenPath(canvas.allocator, path, 0.25)?;
    defer {
        let di: usize = 0;
        while (di < subpaths.items.len) : (di += 1) {
            subpaths.items[di].deinit();
        }
        subpaths.deinit();
    }

    let edges = ManagedVec<DirEdge>.init(canvas.allocator);
    defer edges.deinit();

    let si: usize = 0;
    while (si < subpaths.items.len) : (si += 1) {
        const pts = subpaths.items[si].points.items;
        if (pts.len >= 3) {
            appendPolygonEdges(&edges, pts)?;
        }
    }

    fillEdgesWithBrush(canvas, edges.items, rule, brush)?;
}

/// Fills a `Path2D` with a solid `ColorRgba` using 4x vertical supersampled AA and `FillRule`.
pub fn fillPath(
    canvas: *Canvas2D,
    path: *const Path2D,
    rule: FillRule,
    color: ColorRgba,
): void ! RasterError {
    if (color.a == 0) return;
    const brush = Brush.solidColor(color);
    fillPathWithBrush(canvas, path, rule, &brush)?;
}

// ============================================================================
// 4. Vector Stroke Expander (LineCap, LineJoin, MiterLimit, DashPattern)
// ============================================================================

/// Shape drawn at the open endpoints of a stroked subpath.
pub enum LineCap {
    Butt,
    Round,
    Square,
}

/// Shape drawn at vertices joining two segments of a stroked subpath.
pub enum LineJoin {
    Miter,
    Round,
    Bevel,
}

/// Stroke rendering configuration.
pub struct StrokeStyle {
    line_width: f64 = 1.0,
    line_cap: LineCap = LineCap.Butt,
    line_join: LineJoin = LineJoin.Miter,
    miter_limit: f64 = 4.0,
    dash_pattern: []const f64 = [],
    dash_offset: f64 = 0.0,

    pub static fn init(line_width: f64): StrokeStyle {
        return StrokeStyle{ line_width: line_width };
    }
}

fn appendArcPoints(
    out: *ManagedVec<Point2F>,
    cx: f64,
    cy: f64,
    radius: f64,
    start_angle: f64,
    sweep: f64,
): void ! RasterError {
    const abs_sweep = advAbs(sweep);
    if (abs_sweep <= 1e-6) return;
    let steps = @as(usize, @intFromFloat(std.math.ceil(abs_sweep * advMax(radius, 2.0) / 1.5)));
    if (steps < 4) steps = 4;
    if (steps > 48) steps = 48;
    let k: usize = 1;
    while (k < steps) : (k += 1) {
        const ang = start_angle + sweep * ((k as f64) / (steps as f64));
        out.push(Point2F.init(
            cx + std.math.cos(ang) * radius,
            cy + std.math.sin(ang) * radius,
        )) catch return RasterError.OutOfMemory;
    }
}

/// Splits a flattened subpath into dashed open subpaths according to `pattern` and `dash_offset`.
fn dashSubpath(
    alloc: std.mem.Allocator,
    pts: []const Point2F,
    closed: bool,
    pattern: []const f64,
    dash_offset: f64,
): ManagedVec<FlattenedSubpath> ! RasterError {
    let result = ManagedVec<FlattenedSubpath>.init(alloc);
    errdefer {
        let di: usize = 0;
        while (di < result.items.len) : (di += 1) {
            result.items[di].deinit();
        }
        result.deinit();
    }

    if (pts.len < 2) return result;

    // Duplicate odd-length pattern per SVG/Canvas2D spec
    const eff_len = if ((pattern.len % 2) == 1) (pattern.len * 2) else pattern.len;
    let pat = unsafe { alloc.alloc(f64, eff_len) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(pat);
        }
    }

    let total_pat: f64 = 0.0;
    let pi: usize = 0;
    while (pi < eff_len) : (pi += 1) {
        const v = advMax(0.0, pattern[pi % pattern.len]);
        pat[pi] = v;
        total_pat += v;
    }
    if (total_pat <= 1e-9) return result;

    // Normalize dash_offset into [0, total_pat)
    let off = dash_offset - total_pat * std.math.floor(dash_offset / total_pat);
    let pat_idx: usize = 0;
    let draw_on = true;
    while (off >= pat[pat_idx] && pat[pat_idx] > 0.0) {
        off -= pat[pat_idx];
        pat_idx = (pat_idx + 1) % eff_len;
        draw_on = !draw_on;
    }
    let seg_rem = pat[pat_idx] - off;

    let cur_sp = ManagedVec<Point2F>.init(alloc);
    defer cur_sp.deinit();

    const num_segs = if (closed) pts.len else (pts.len - 1);
    let si: usize = 0;
    while (si < num_segs) : (si += 1) {
        let p0 = pts[si];
        const p1 = pts[(si + 1) % pts.len];
        const dx = p1.x - p0.x;
        const dy = p1.y - p0.y;
        let dist = std.math.sqrt(dx * dx + dy * dy);
        if (dist <= 1e-9) continue;

        const ux = dx / dist;
        const uy = dy / dist;

        if (draw_on && cur_sp.items.len == 0) {
            cur_sp.push(p0) catch return RasterError.OutOfMemory;
        }

        let guard: u32 = 0;
        while (dist > 1e-9 && guard < 100000) : (guard += 1) {
            if (seg_rem <= dist + 1e-9) {
                const step = advMin(seg_rem, dist);
                const nx = p0.x + ux * step;
                const ny = p0.y + uy * step;
                const np = Point2F.init(nx, ny);
                if (draw_on) {
                    cur_sp.push(np) catch return RasterError.OutOfMemory;
                    if (cur_sp.items.len >= 2) {
                        let out_sp = FlattenedSubpath{ points: ManagedVec<Point2F>.init(alloc), closed: false };
                        out_sp.points.ensureUnusedCapacity(cur_sp.items.len) catch {
                            out_sp.deinit();
                            return RasterError.OutOfMemory;
                        };
                        for (cp of cur_sp.items) {
                            out_sp.points.appendAssumeCapacity(cp);
                        }
                        result.push(out_sp) catch {
                            out_sp.deinit();
                            return RasterError.OutOfMemory;
                        };
                    }
                    cur_sp.clearRetainingCapacity();
                }
                p0 = np;
                dist -= step;
                pat_idx = (pat_idx + 1) % eff_len;
                draw_on = !draw_on;
                seg_rem = pat[pat_idx];
                // Skip zero-length pattern entries
                let zguard: usize = 0;
                while (seg_rem <= 1e-9 && zguard < eff_len) : (zguard += 1) {
                    pat_idx = (pat_idx + 1) % eff_len;
                    draw_on = !draw_on;
                    seg_rem = pat[pat_idx];
                }
                if (draw_on && dist > 1e-9) {
                    cur_sp.push(p0) catch return RasterError.OutOfMemory;
                }
            } else {
                if (draw_on) {
                    cur_sp.push(p1) catch return RasterError.OutOfMemory;
                }
                seg_rem -= dist;
                dist = 0.0;
            }
        }
    }

    if (draw_on && cur_sp.items.len >= 2) {
        let out_sp = FlattenedSubpath{ points: ManagedVec<Point2F>.init(alloc), closed: false };
        out_sp.points.ensureUnusedCapacity(cur_sp.items.len) catch {
            out_sp.deinit();
            return RasterError.OutOfMemory;
        };
        for (cp of cur_sp.items) {
            out_sp.points.appendAssumeCapacity(cp);
        }
        result.push(out_sp) catch {
            out_sp.deinit();
            return RasterError.OutOfMemory;
        };
    }

    return result;
}

/// Appends join vertices on the outer side of a bend at vertex `v` from normal `n0` to `n1`.
fn appendJoin(
    out: *ManagedVec<Point2F>,
    v: Point2F,
    n0x: f64,
    n0y: f64,
    n1x: f64,
    n1y: f64,
    half_w: f64,
    join: LineJoin,
    miter_limit: f64,
): void ! RasterError {
    const p_in = Point2F.init(v.x + n0x * half_w, v.y + n0y * half_w);
    const p_out = Point2F.init(v.x + n1x * half_w, v.y + n1y * half_w);

    const dot = n0x * n1x + n0y * n1y;
    const cross = n0x * n1y - n0y * n1x;

    // Nearly collinear
    if (dot > 0.9999) {
        out.push(p_out) catch return RasterError.OutOfMemory;
        return;
    }

    out.push(p_in) catch return RasterError.OutOfMemory;

    if (join == LineJoin.Bevel) {
        out.push(p_out) catch return RasterError.OutOfMemory;
        return;
    }

    if (join == LineJoin.Round) {
        const a0 = std.math.atan2(n0y, n0x);
        let a1 = std.math.atan2(n1y, n1x);
        let diff = a1 - a0;
        while (diff > PI) diff -= TWO_PI;
        while (diff < -PI) diff += TWO_PI;
        if (cross > 0.0 && diff < 0.0) diff += TWO_PI;
        if (cross < 0.0 && diff > 0.0) diff -= TWO_PI;
        appendArcPoints(out, v.x, v.y, half_w, a0, diff)?;
        out.push(p_out) catch return RasterError.OutOfMemory;
        return;
    }

    // LineJoin.Miter: compute bisector intersection
    const denom = 1.0 + dot;
    if (denom > 1e-6) {
        // miter_ratio = 1 / cos(theta/2) = sqrt(2 / (1 + dot))
        const miter_ratio = std.math.sqrt(2.0 / denom);
        const ml = if (miter_limit >= 1.0) miter_limit else 1.0;
        if (miter_ratio <= ml) {
            const scale = half_w / denom;
            const mx = v.x + (n0x + n1x) * scale;
            const my = v.y + (n0y + n1y) * scale;
            out.push(Point2F.init(mx, my)) catch return RasterError.OutOfMemory;
            out.push(p_out) catch return RasterError.OutOfMemory;
            return;
        }
    }
    // Fallback to Bevel if miter limit exceeded
    out.push(p_out) catch return RasterError.OutOfMemory;
}

/// Appends cap vertices at an open endpoint `p` transitioning from `(p + n_start * half_w)` to `(p - n_start * half_w)`.
fn appendCap(
    out: *ManagedVec<Point2F>,
    p: Point2F,
    tx: f64,
    ty: f64,
    nx: f64,
    ny: f64,
    half_w: f64,
    cap: LineCap,
): void ! RasterError {
    const p_left = Point2F.init(p.x + nx * half_w, p.y + ny * half_w);
    const p_right = Point2F.init(p.x - nx * half_w, p.y - ny * half_w);

    switch (cap) {
        .Butt => {
            out.push(p_left) catch return RasterError.OutOfMemory;
            out.push(p_right) catch return RasterError.OutOfMemory;
        },
        .Square => {
            out.push(Point2F.init(p_left.x + tx * half_w, p_left.y + ty * half_w)) catch return RasterError.OutOfMemory;
            out.push(Point2F.init(p_right.x + tx * half_w, p_right.y + ty * half_w)) catch return RasterError.OutOfMemory;
        },
        .Round => {
            out.push(p_left) catch return RasterError.OutOfMemory;
            const a0 = std.math.atan2(ny, nx);
            // Sweep toward (tx, ty) by +/- PI
            const cross = nx * ty - ny * tx;
            const sweep: f64 = if (cross >= 0.0) PI else -PI;
            appendArcPoints(out, p.x, p.y, half_w, a0, sweep)?;
            out.push(p_right) catch return RasterError.OutOfMemory;
        },
    }
}

/// Expands a single flattened subpath into stroke polygon edges appended to `edges`.
fn expandSubpathStroke(
    alloc: std.mem.Allocator,
    edges: *ManagedVec<DirEdge>,
    raw_pts: []const Point2F,
    closed: bool,
    style: StrokeStyle,
): void ! RasterError {
    if (raw_pts.len < 2) return;
    const half_w = style.line_width * 0.5;
    if (half_w <= 1e-6) return;

    // Filter consecutive duplicate points
    let pts = ManagedVec<Point2F>.init(alloc);
    defer pts.deinit();
    pts.push(raw_pts[0]) catch return RasterError.OutOfMemory;
    let ri: usize = 1;
    while (ri < raw_pts.len) : (ri += 1) {
        const last = pts.items[pts.items.len - 1];
        const dx = raw_pts[ri].x - last.x;
        const dy = raw_pts[ri].y - last.y;
        if (dx * dx + dy * dy > 1e-12) {
            pts.push(raw_pts[ri]) catch return RasterError.OutOfMemory;
        }
    }
    if (closed && pts.items.len > 1) {
        const first = pts.items[0];
        const last = pts.items[pts.items.len - 1];
        const dx = last.x - first.x;
        const dy = last.y - first.y;
        if (dx * dx + dy * dy <= 1e-12) {
            * = pts.pop();
        }
    }
    if (pts.items.len < 2) return;

    const n_pts = pts.items.len;
    const n_segs = if (closed) n_pts else (n_pts - 1);

    // Precompute unit tangents and left normals (-ty, tx) for each segment
    let txs = unsafe { alloc.alloc(f64, n_segs) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(txs);
        }
    }
    let tys = unsafe { alloc.alloc(f64, n_segs) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(tys);
        }
    }
    let nxs = unsafe { alloc.alloc(f64, n_segs) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(nxs);
        }
    }
    let nys = unsafe { alloc.alloc(f64, n_segs) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            alloc.free(nys);
        }
    }

    let si: usize = 0;
    while (si < n_segs) : (si += 1) {
        const a = pts.items[si];
        const b = pts.items[(si + 1) % n_pts];
        const dx = b.x - a.x;
        const dy = b.y - a.y;
        const len = std.math.sqrt(dx * dx + dy * dy);
        txs[si] = dx / len;
        tys[si] = dy / len;
        nxs[si] = -tys[si];
        nys[si] = txs[si];
    }

    if (!closed) {
        // Build one closed outline: left side forward -> end cap -> right side backward -> start cap
        let poly = ManagedVec<Point2F>.init(alloc);
        defer poly.deinit();

        // Start left point
        poly.push(Point2F.init(
            pts.items[0].x + nxs[0] * half_w,
            pts.items[0].y + nys[0] * half_w,
        )) catch return RasterError.OutOfMemory;

        // Forward joins along left side
        let vi: usize = 1;
        while (vi + 1 < n_pts) : (vi += 1) {
            const cross = txs[vi - 1] * tys[vi] - tys[vi - 1] * txs[vi];
            if (cross < 0.0) {
                // Left side is outer bend
                appendJoin(
                    &poly,
                    pts.items[vi],
                    nxs[vi - 1],
                    nys[vi - 1],
                    nxs[vi],
                    nys[vi],
                    half_w,
                    style.line_join,
                    style.miter_limit,
                )?;
            } else {
                // Inner bend: bevel directly through vertex & offset endpoints
                poly.push(Point2F.init(
                    pts.items[vi].x + nxs[vi - 1] * half_w,
                    pts.items[vi].y + nys[vi - 1] * half_w,
                )) catch return RasterError.OutOfMemory;
                poly.push(pts.items[vi]) catch return RasterError.OutOfMemory;
                poly.push(Point2F.init(
                    pts.items[vi].x + nxs[vi] * half_w,
                    pts.items[vi].y + nys[vi] * half_w,
                )) catch return RasterError.OutOfMemory;
            }
        }

        // End cap at pts[n_pts - 1]
        const last_seg = n_segs - 1;
        appendCap(
            &poly,
            pts.items[n_pts - 1],
            txs[last_seg],
            tys[last_seg],
            nxs[last_seg],
            nys[last_seg],
            half_w,
            style.line_cap,
        )?;

        // Backward joins along right side (-n)
        if (n_pts >= 3) {
            let bi: usize = n_pts - 2;
            while (bi >= 1) {
                const cross = txs[bi - 1] * tys[bi] - tys[bi - 1] * txs[bi];
                if (cross > 0.0) {
                    // Right side is outer bend
                    appendJoin(
                        &poly,
                        pts.items[bi],
                        -nxs[bi],
                        -nys[bi],
                        -nxs[bi - 1],
                        -nys[bi - 1],
                        half_w,
                        style.line_join,
                        style.miter_limit,
                    )?;
                } else {
                    poly.push(Point2F.init(
                        pts.items[bi].x - nxs[bi] * half_w,
                        pts.items[bi].y - nys[bi] * half_w,
                    )) catch return RasterError.OutOfMemory;
                    poly.push(pts.items[bi]) catch return RasterError.OutOfMemory;
                    poly.push(Point2F.init(
                        pts.items[bi].x - nxs[bi - 1] * half_w,
                        pts.items[bi].y - nys[bi - 1] * half_w,
                    )) catch return RasterError.OutOfMemory;
                }
                if (bi == 1) break;
                bi -= 1;
            }
        }

        // Start cap at pts[0] (reversed direction: tangent = -t[0], normal = -n[0])
        appendCap(
            &poly,
            pts.items[0],
            -txs[0],
            -tys[0],
            -nxs[0],
            -nys[0],
            half_w,
            style.line_cap,
        )?;

        appendPolygonEdges(edges, poly.items)?;
    } else {
        // Closed subpath: emit per-segment quads + outer join fans so NonZero fill handles
        // both CW and CCW closed shapes cleanly without self-intersection artifacts.
        let i: usize = 0;
        while (i < n_segs) : (i += 1) {
            const a = pts.items[i];
            const b = pts.items[(i + 1) % n_pts];
            const quad: [4]Point2F = [
                Point2F.init(a.x + nxs[i] * half_w, a.y + nys[i] * half_w),
                Point2F.init(b.x + nxs[i] * half_w, b.y + nys[i] * half_w),
                Point2F.init(b.x - nxs[i] * half_w, b.y - nys[i] * half_w),
                Point2F.init(a.x - nxs[i] * half_w, a.y - nys[i] * half_w),
            ];
            appendPolygonEdges(edges, quad[0..])?;

            // Emit join wedge at vertex b between segment i and segment next_i
            const next_i = (i + 1) % n_segs;
            const cross = txs[i] * tys[next_i] - tys[i] * txs[next_i];
            if (advAbs(cross) > 1e-6) {
                let join_poly = ManagedVec<Point2F>.init(alloc);
                defer join_poly.deinit();
                join_poly.push(b) catch return RasterError.OutOfMemory;
                if (cross < 0.0) {
                    appendJoin(
                        &join_poly,
                        b,
                        nxs[i],
                        nys[i],
                        nxs[next_i],
                        nys[next_i],
                        half_w,
                        style.line_join,
                        style.miter_limit,
                    )?;
                } else {
                    appendJoin(
                        &join_poly,
                        b,
                        -nxs[i],
                        -nys[i],
                        -nxs[next_i],
                        -nys[next_i],
                        half_w,
                        style.line_join,
                        style.miter_limit,
                    )?;
                }
                if (join_poly.items.len >= 3) {
                    // Ensure consistent positive winding for NonZero union
                    let area2: f64 = 0.0;
                    let ji: usize = 0;
                    while (ji < join_poly.items.len) : (ji += 1) {
                        const p0 = join_poly.items[ji];
                        const p1 = join_poly.items[(ji + 1) % join_poly.items.len];
                        area2 += (p0.x * p1.y - p1.x * p0.y);
                    }
                    if (area2 < 0.0) {
                        let lo: usize = 0;
                        let hi: usize = join_poly.items.len - 1;
                        while (lo < hi) {
                            const tmp = join_poly.items[lo];
                            join_poly.items[lo] = join_poly.items[hi];
                            join_poly.items[hi] = tmp;
                            lo += 1;
                            hi -= 1;
                        }
                    }
                    appendPolygonEdges(edges, join_poly.items)?;
                }
            }
        }
    }
}

/// Strokes a `Path2D` with `StrokeStyle` and a `Brush` (solid or gradient).
pub fn strokePathWithBrush(
    canvas: *Canvas2D,
    path: *const Path2D,
    style: StrokeStyle,
    brush: *const Brush,
): void ! RasterError {
    if (style.line_width <= 0.0) return;

    let subpaths = flattenPath(canvas.allocator, path, 0.25)?;
    defer {
        let di: usize = 0;
        while (di < subpaths.items.len) : (di += 1) {
            subpaths.items[di].deinit();
        }
        subpaths.deinit();
    }

    let edges = ManagedVec<DirEdge>.init(canvas.allocator);
    defer edges.deinit();

    const has_dash = style.dash_pattern.len > 0;

    let si: usize = 0;
    while (si < subpaths.items.len) : (si += 1) {
        const sp = subpaths.items[si];
        if (sp.points.items.len < 2) continue;
        if (has_dash) {
            let dashed = dashSubpath(canvas.allocator, sp.points.items, sp.closed, style.dash_pattern, style.dash_offset)?;
            defer {
                let ddi: usize = 0;
                while (ddi < dashed.items.len) : (ddi += 1) {
                    dashed.items[ddi].deinit();
                }
                dashed.deinit();
            }
            let di: usize = 0;
            while (di < dashed.items.len) : (di += 1) {
                expandSubpathStroke(canvas.allocator, &edges, dashed.items[di].points.items, false, style)?;
            }
        } else {
            expandSubpathStroke(canvas.allocator, &edges, sp.points.items, sp.closed, style)?;
        }
    }

    fillEdgesWithBrush(canvas, edges.items, FillRule.NonZero, brush)?;
}

/// Strokes a `Path2D` with `StrokeStyle` and a solid `ColorRgba`.
pub fn strokePath(
    canvas: *Canvas2D,
    path: *const Path2D,
    style: StrokeStyle,
    color: ColorRgba,
): void ! RasterError {
    if (style.line_width <= 0.0 || color.a == 0) return;
    const brush = Brush.solidColor(color);
    strokePathWithBrush(canvas, path, style, &brush)?;
}

// ============================================================================
// 5. Box Shadow with Separable 1D Gaussian Blur
// ============================================================================

/// Configuration for CSS-style outset box shadow rendering.
pub struct BoxShadowStyle {
    offset_x: f64 = 0.0,
    offset_y: f64 = 0.0,
    blur_radius: f64 = 0.0,
    spread_radius: f64 = 0.0,
    border_radius: f64 = 0.0,
    color: ColorRgba = ColorRgba.rgba(0, 0, 0, 128),
}

fn roundedRectSdfCoverage(px: f64, py: f64, cx: f64, cy: f64, hx: f64, hy: f64, r: f64): f64 {
    const dx = advAbs(px - cx) - hx;
    const dy = advAbs(py - cy) - hy;
    const ox = advMax(dx, 0.0);
    const oy = advMax(dy, 0.0);
    const outside = std.math.sqrt(ox * ox + oy * oy);
    const inside = advMin(advMax(dx, dy), 0.0);
    const dist = outside + inside - r;
    return advClamp01(0.5 - dist);
}

/// Draws a soft box shadow using a separable 1D horizontal + vertical Gaussian convolution
/// over a rounded-rectangle signed-distance coverage mask.
pub fn drawBoxShadow(
    canvas: *Canvas2D,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    style: BoxShadowStyle,
): void ! RasterError {
    if (style.color.a == 0) return;
    const sx = x + style.offset_x - style.spread_radius;
    const sy = y + style.offset_y - style.spread_radius;
    const sw = w + 2.0 * style.spread_radius;
    const sh = h + 2.0 * style.spread_radius;
    if (sw <= 0.0 || sh <= 0.0) return;

    let sr = if (style.border_radius > 0.0) advMax(0.0, style.border_radius + style.spread_radius) else 0.0;
    const max_r = advMin(sw, sh) * 0.5;
    if (sr > max_r) sr = max_r;

    if (style.blur_radius <= 1e-4) {
        canvas.fillRoundedRect(sx, sy, sw, sh, sr, style.color);
        return;
    }

    // CSS blur_radius corresponds to 2 * sigma
    const sigma = advMax(style.blur_radius * 0.5, 0.5);
    let kr_i32 = advCeilI32(3.0 * sigma);
    if (kr_i32 < 1) kr_i32 = 1;
    if (kr_i32 > 64) kr_i32 = 64;
    const kr = kr_i32 as usize;
    const klen = kr * 2 + 1;

    // Build normalized 1D Gaussian kernel
    let kernel = unsafe { canvas.allocator.alloc(f64, klen) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            canvas.allocator.free(kernel);
        }
    }
    const inv_2sig2 = 1.0 / (2.0 * sigma * sigma);
    let ksum: f64 = 0.0;
    let ki: usize = 0;
    while (ki < klen) : (ki += 1) {
        const d = (ki as f64) - (kr as f64);
        const w_val = std.math.exp(-(d * d) * inv_2sig2);
        kernel[ki] = w_val;
        ksum += w_val;
    }
    ki = 0;
    while (ki < klen) : (ki += 1) {
        kernel[ki] /= ksum;
    }

    // Compute visible output bounds clipped to canvas.clip
    let out_x0 = advFloorI32(sx) - kr_i32 - 1;
    let out_y0 = advFloorI32(sy) - kr_i32 - 1;
    let out_x1 = advCeilI32(sx + sw) + kr_i32 + 1;
    let out_y1 = advCeilI32(sy + sh) + kr_i32 + 1;

    if (out_x0 < canvas.clip.x) out_x0 = canvas.clip.x;
    if (out_y0 < canvas.clip.y) out_y0 = canvas.clip.y;
    if (out_x1 > canvas.clip.x + canvas.clip.w) out_x1 = canvas.clip.x + canvas.clip.w;
    if (out_y1 > canvas.clip.y + canvas.clip.h) out_y1 = canvas.clip.y + canvas.clip.h;
    if (out_x0 >= out_x1 || out_y0 >= out_y1) return;

    // Pad working buffer by kr on each side so border convolution samples exact SDF outside clip
    const buf_x0 = out_x0 - kr_i32;
    const buf_y0 = out_y0 - kr_i32;
    const buf_w = ((out_x1 - out_x0) + 2 * kr_i32) as usize;
    const buf_h = ((out_y1 - out_y0) + 2 * kr_i32) as usize;
    const buf_len = buf_w * buf_h;

    let buf_a = unsafe { canvas.allocator.alloc(f64, buf_len) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            canvas.allocator.free(buf_a);
        }
    }
    let buf_b = unsafe { canvas.allocator.alloc(f64, buf_len) } catch return RasterError.OutOfMemory;
    defer {
        unsafe {
            canvas.allocator.free(buf_b);
        }
    }

    const cx = sx + sw * 0.5;
    const cy = sy + sh * 0.5;
    const hx = sw * 0.5 - sr;
    const hy = sh * 0.5 - sr;

    // Step 1: Rasterize rounded-rect SDF coverage into buf_a
    let by: usize = 0;
    while (by < buf_h) : (by += 1) {
        const py = ((buf_y0 + (by as i32)) as f64) + 0.5;
        const row_off = by * buf_w;
        let bx: usize = 0;
        while (bx < buf_w) : (bx += 1) {
            const px = ((buf_x0 + (bx as i32)) as f64) + 0.5;
            buf_a[row_off + bx] = roundedRectSdfCoverage(px, py, cx, cy, hx, hy, sr);
        }
    }

    // Step 2: Horizontal 1D Gaussian pass (buf_a -> buf_b)
    const out_w = (out_x1 - out_x0) as usize;
    const out_h = (out_y1 - out_y0) as usize;
    @memset(buf_b, 0.0);

    by = 0;
    while (by < buf_h) : (by += 1) {
        const row_off = by * buf_w;
        let ox: usize = 0;
        while (ox < out_w) : (ox += 1) {
            const cx_idx = ox + kr;
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < klen) : (k += 1) {
                acc += buf_a[row_off + (cx_idx + k - kr)] * kernel[k];
            }
            buf_b[row_off + cx_idx] = acc;
        }
    }

    // Step 3: Vertical 1D Gaussian pass (buf_b -> canvas.blendPixel)
    let oy: usize = 0;
    while (oy < out_h) : (oy += 1) {
        const cy_idx = oy + kr;
        const dst_y = out_y0 + (oy as i32);
        let ox: usize = 0;
        while (ox < out_w) : (ox += 1) {
            const cx_idx = ox + kr;
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < klen) : (k += 1) {
                acc += buf_b[(cy_idx + k - kr) * buf_w + cx_idx] * kernel[k];
            }
            if (acc > 1e-4) {
                canvas.blendPixel(out_x0 + (ox as i32), dst_y, style.color, acc);
            }
        }
    }
}

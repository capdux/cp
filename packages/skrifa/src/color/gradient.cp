// COLRv1 gradient mathematics, color-line stop interpolation, and premultiplied
// Porter-Duff / blend-mode compositing (`RgbaF32`, `sampleColorLine`,
// `compositeRgba`).

const std = @import("std");
import { Extend, CompositeMode, ColorRecord } from "../../../read-fonts/src/index.cp";
import { ColorStop, Brush } from "./mod.cp";
import { PaletteResolver } from "./painter_svg.cp";

// ============================================================================
// RgbaF32 — Linear/sRGB Floating-Point RGBA Color
// ============================================================================

/// Floating-point RGBA color in `[0.0, 1.0]` per channel.
pub struct RgbaF32 {
    r: f32,
    g: f32,
    b: f32,
    a: f32,

    pub const TRANSPARENT: RgbaF32 = .{ .r = 0.0, .g = 0.0, .b = 0.0, .a = 0.0 };
    pub const BLACK: RgbaF32 = .{ .r = 0.0, .g = 0.0, .b = 0.0, .a = 1.0 };
    pub const WHITE: RgbaF32 = .{ .r = 1.0, .g = 1.0, .b = 1.0, .a = 1.0 };

    pub static fn fromRecord(rec: ColorRecord): RgbaF32 {
        return RgbaF32 {
            .r = rec.redF32(),
            .g = rec.greenF32(),
            .b = rec.blueF32(),
            .a = rec.alphaF32(),
        };
    }

    pub fn toU8(): [4]u8 {
        return .{
            @intFromFloat(@round(std.math.clamp(_.r, 0.0, 1.0) * 255.0)),
            @intFromFloat(@round(std.math.clamp(_.g, 0.0, 1.0) * 255.0)),
            @intFromFloat(@round(std.math.clamp(_.b, 0.0, 1.0) * 255.0)),
            @intFromFloat(@round(std.math.clamp(_.a, 0.0, 1.0) * 255.0)),
        };
    }

    /// Linearly interpolates between `self` and `other` in premultiplied alpha
    /// space (per OpenType COLRv1 / CSS Color 4 gradient interpolation rules).
    pub fn lerpPremul(other: RgbaF32, tIn: f32): RgbaF32 {
        const t = std.math.clamp(tIn, 0.0, 1.0);
        const u = 1.0 - t;
        const a = u * _.a + t * other.a;
        if (a <= 1e-6) return RgbaF32.TRANSPARENT;
        const pr = u * (_.r * _.a) + t * (other.r * other.a);
        const pg = u * (_.g * _.a) + t * (other.g * other.a);
        const pb = u * (_.b * _.a) + t * (other.b * other.a);
        return RgbaF32 {
            .r = std.math.clamp(pr / a, 0.0, 1.0),
            .g = std.math.clamp(pg / a, 0.0, 1.0),
            .b = std.math.clamp(pb / a, 0.0, 1.0),
            .a = std.math.clamp(a, 0.0, 1.0),
        };
    }
}

// ============================================================================
// Extend Mode & Color-Line Sampling
// ============================================================================

/// Applies COLRv1 `Extend` mode (`pad`, `repeat`, `reflect`) to parameter `t`.
pub fn applyExtend(t: f32, extend: Extend): f32 {
    return switch (extend) {
        .Pad => std.math.clamp(t, 0.0, 1.0),
        .Repeat => t - @floor(t),
        .Reflect => blk: {
            const p = t - 2.0 * @floor(t * 0.5);
            break :blk if (p <= 1.0) p else 2.0 - p;
        },
    };
}

/// Evaluates a slice of sorted `ColorStop`s at parameter `tRaw` using `extend`
/// and `palette`.
pub fn sampleColorLine(
    stops: []const ColorStop,
    extend: Extend,
    tRaw: f32,
    palette: PaletteResolver,
): RgbaF32 {
    if (stops.len == 0) return RgbaF32.TRANSPARENT;
    if (stops.len == 1) {
        return RgbaF32.fromRecord(palette.resolve(stops[0].paletteIndex, stops[0].alpha));
    }

    const t = applyExtend(tRaw, extend);
    if (t <= stops[0].offset) {
        return RgbaF32.fromRecord(palette.resolve(stops[0].paletteIndex, stops[0].alpha));
    }
    const last = stops.len - 1;
    if (t >= stops[last].offset) {
        return RgbaF32.fromRecord(palette.resolve(stops[last].paletteIndex, stops[last].alpha));
    }

    let i: usize = 0;
    while (i + 1 < stops.len) : (i += 1) {
        if (t >= stops[i].offset and t <= stops[i + 1].offset) {
            const span = stops[i + 1].offset - stops[i].offset;
            const localT = if (span > 1e-6) (t - stops[i].offset) / span else 0.0;
            const c0 = RgbaF32.fromRecord(palette.resolve(stops[i].paletteIndex, stops[i].alpha));
            const c1 = RgbaF32.fromRecord(palette.resolve(stops[i + 1].paletteIndex, stops[i + 1].alpha));
            return c0.lerpPremul(c1, localT);
        }
    }
    return RgbaF32.fromRecord(palette.resolve(stops[last].paletteIndex, stops[last].alpha));
}

/// Evaluates a linear, radial, or sweep `Brush` at 2D point `(x, y)`.
pub fn sampleBrushAt(brush: Brush, x: f32, y: f32, palette: PaletteResolver): RgbaF32 {
    switch (brush.kind) {
        .solid => return RgbaF32.fromRecord(palette.resolve(brush.paletteIndex, brush.alpha)),
        .linearGradient => {
            const dx = brush.x1 - brush.x0;
            const dy = brush.y1 - brush.y0;
            const lenSq = dx * dx + dy * dy;
            if (lenSq < 1e-12) return RgbaF32.TRANSPARENT;
            const t = ((x - brush.x0) * dx + (y - brush.y0) * dy) / lenSq;
            return sampleColorLine(brush.colorStops(), brush.extend, t, palette);
        },
        .radialGradient => {
            const cx = brush.x1 - brush.x0;
            const cy = brush.y1 - brush.y0;
            const dr = brush.r1 - brush.r0;
            const px = x - brush.x0;
            const py = y - brush.y0;
            const a = cx * cx + cy * cy - dr * dr;
            const b = -2.0 * (px * cx + py * cy + brush.r0 * dr);
            const c = px * px + py * py - brush.r0 * brush.r0;
            if (@abs(a) < 1e-9) {
                if (@abs(b) < 1e-9) return RgbaF32.TRANSPARENT;
                const t = -c / b;
                if (brush.r0 + t * dr < 0.0) return RgbaF32.TRANSPARENT;
                return sampleColorLine(brush.colorStops(), brush.extend, t, palette);
            }
            const disc = b * b - 4.0 * a * c;
            if (disc < 0.0) return RgbaF32.TRANSPARENT;
            const sq = @sqrt(disc);
            const t1 = (-b + sq) / (2.0 * a);
            const t2 = (-b - sq) / (2.0 * a);
            const t = if (brush.r0 + t1 * dr >= 0.0) t1 else if (brush.r0 + t2 * dr >= 0.0) t2 else return RgbaF32.TRANSPARENT;
            return sampleColorLine(brush.colorStops(), brush.extend, t, palette);
        },
        .sweepGradient => {
            const angRad = std.math.atan2(y - brush.y0, x - brush.x0);
            let deg = angRad * (180.0 / std.math.pi);
            if (deg < 0.0) deg += 360.0;
            const span = brush.endAngle - brush.startAngle;
            if (@abs(span) < 1e-6) return RgbaF32.TRANSPARENT;
            const t = (deg - brush.startAngle) / span;
            return sampleColorLine(brush.colorStops(), brush.extend, t, palette);
        },
    }
}

// ============================================================================
// Porter-Duff & Blend Mode Compositing (OpenType COLRv1 CompositeMode)
// ============================================================================

/// Composites `src` over `dst` using the specified COLRv1 `CompositeMode`.
pub fn compositeRgba(src: RgbaF32, dst: RgbaF32, mode: CompositeMode): RgbaF32 {
    const sa = src.a;
    const da = dst.a;
    const sr = src.r * sa;
    const sg = src.g * sa;
    const sb = src.b * sa;
    const dr = dst.r * da;
    const dg = dst.g * da;
    const db = dst.b * da;

    let outR: f32 = 0.0;
    let outG: f32 = 0.0;
    let outB: f32 = 0.0;
    let outA: f32 = 0.0;

    switch (mode) {
        .Clear => {},
        .Src => {
            outR = sr;
            outG = sg;
            outB = sb;
            outA = sa;
        },
        .Dest => {
            outR = dr;
            outG = dg;
            outB = db;
            outA = da;
        },
        .SrcOver => {
            outR = sr + dr * (1.0 - sa);
            outG = sg + dg * (1.0 - sa);
            outB = sb + db * (1.0 - sa);
            outA = sa + da * (1.0 - sa);
        },
        .DestOver => {
            outR = dr + sr * (1.0 - da);
            outG = dg + sg * (1.0 - da);
            outB = db + sb * (1.0 - da);
            outA = da + sa * (1.0 - da);
        },
        .SrcIn => {
            outR = sr * da;
            outG = sg * da;
            outB = sb * da;
            outA = sa * da;
        },
        .DestIn => {
            outR = dr * sa;
            outG = dg * sa;
            outB = db * sa;
            outA = da * sa;
        },
        .SrcOut => {
            outR = sr * (1.0 - da);
            outG = sg * (1.0 - da);
            outB = sb * (1.0 - da);
            outA = sa * (1.0 - da);
        },
        .DestOut => {
            outR = dr * (1.0 - sa);
            outG = dg * (1.0 - sa);
            outB = db * (1.0 - sa);
            outA = da * (1.0 - sa);
        },
        .SrcAtop => {
            outR = sr * da + dr * (1.0 - sa);
            outG = sg * da + dg * (1.0 - sa);
            outB = sb * da + db * (1.0 - sa);
            outA = da;
        },
        .DestAtop => {
            outR = dr * sa + sr * (1.0 - da);
            outG = dg * sa + sg * (1.0 - da);
            outB = db * sa + sb * (1.0 - da);
            outA = sa;
        },
        .Xor => {
            outR = sr * (1.0 - da) + dr * (1.0 - sa);
            outG = sg * (1.0 - da) + dg * (1.0 - sa);
            outB = sb * (1.0 - da) + db * (1.0 - sa);
            outA = sa + da - 2.0 * sa * da;
        },
        .Plus => {
            outR = @min(1.0, sr + dr);
            outG = @min(1.0, sg + dg);
            outB = @min(1.0, sb + db);
            outA = @min(1.0, sa + da);
        },
        .Multiply => {
            outR = sr * dr + sr * (1.0 - da) + dr * (1.0 - sa);
            outG = sg * dg + sg * (1.0 - da) + dg * (1.0 - sa);
            outB = sb * db + sb * (1.0 - da) + db * (1.0 - sa);
            outA = sa + da - sa * da;
        },
        .Screen => {
            outR = sr + dr - sr * dr;
            outG = sg + dg - sg * dg;
            outB = sb + db - sb * db;
            outA = sa + da - sa * da;
        },
        .Darken => {
            outR = @min(sr * da, dr * sa) + sr * (1.0 - da) + dr * (1.0 - sa);
            outG = @min(sg * da, dg * sa) + sg * (1.0 - da) + dg * (1.0 - sa);
            outB = @min(sb * da, db * sa) + sb * (1.0 - da) + db * (1.0 - sa);
            outA = sa + da - sa * da;
        },
        .Lighten => {
            outR = @max(sr * da, dr * sa) + sr * (1.0 - da) + dr * (1.0 - sa);
            outG = @max(sg * da, dg * sa) + sg * (1.0 - da) + dg * (1.0 - sa);
            outB = @max(sb * da, db * sa) + sb * (1.0 - da) + db * (1.0 - sa);
            outA = sa + da - sa * da;
        },
        else => {
            // Standard srcOver fallback for complex separable/HSL modes
            outR = sr + dr * (1.0 - sa);
            outG = sg + dg * (1.0 - sa);
            outB = sb + db * (1.0 - sa);
            outA = sa + da * (1.0 - sa);
        },
    }

    if (outA <= 1e-6) return RgbaF32.TRANSPARENT;
    return RgbaF32 {
        .r = std.math.clamp(outR / outA, 0.0, 1.0),
        .g = std.math.clamp(outG / outA, 0.0, 1.0),
        .b = std.math.clamp(outB / outA, 0.0, 1.0),
        .a = std.math.clamp(outA, 0.0, 1.0),
    };
}

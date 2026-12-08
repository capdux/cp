// Complete W3C / OpenType COLRv1 separable and non-separable HSL blend modes
// (`blendSeparable`, `blendHsl`, `compositeFullRgba`).

const std = @import("std");
import { CompositeMode } from "../../../read-fonts/src/index.cp";
import { RgbaF32, compositeRgba } from "./gradient.cp";

// ============================================================================
// Separable Blend Mode Channel Functions (W3C Compositing Level 1)
// ============================================================================

fn blendOverlayChannel(b: f32, s: f32): f32 {
    return if (b <= 0.5) 2.0 * b * s else 1.0 - 2.0 * (1.0 - b) * (1.0 - s);
}

fn blendColorDodgeChannel(b: f32, s: f32): f32 {
    if (b == 0.0) return 0.0;
    if (s >= 1.0) return 1.0;
    return @min(1.0, b / (1.0 - s));
}

fn blendColorBurnChannel(b: f32, s: f32): f32 {
    if (b >= 1.0) return 1.0;
    if (s <= 0.0) return 0.0;
    return 1.0 - @min(1.0, (1.0 - b) / s);
}

fn blendHardLightChannel(b: f32, s: f32): f32 {
    return if (s <= 0.5) 2.0 * b * s else 1.0 - 2.0 * (1.0 - b) * (1.0 - s);
}

fn blendSoftLightChannel(b: f32, s: f32): f32 {
    if (s <= 0.5) {
        return b - (1.0 - 2.0 * s) * b * (1.0 - b);
    }
    const d = if (b <= 0.25) ((16.0 * b - 12.0) * b + 4.0) * b else @sqrt(b);
    return b + (2.0 * s - 1.0) * (d - b);
}

fn blendDifferenceChannel(b: f32, s: f32): f32 {
    return @abs(b - s);
}

fn blendExclusionChannel(b: f32, s: f32): f32 {
    return b + s - 2.0 * b * s;
}

// ============================================================================
// Non-Separable HSL Blend Mode Helpers (W3C Compositing Level 1 §10.2)
// ============================================================================

fn rgbLum(c: [3]f32): f32 {
    return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
}

fn rgbSat(c: [3]f32): f32 {
    return @max(@max(c[0], c[1]), c[2]) - @min(@min(c[0], c[1]), c[2]);
}

fn clipColor(cIn: [3]f32): [3]f32 {
    const l = rgbLum(cIn);
    const n = @min(@min(cIn[0], cIn[1]), cIn[2]);
    const x = @max(@max(cIn[0], cIn[1]), cIn[2]);
    let r = cIn[0];
    let g = cIn[1];
    let b = cIn[2];
    if (n < 0.0 and (l - n) > 1e-6) {
        r = l + (((r - l) * l) / (l - n));
        g = l + (((g - l) * l) / (l - n));
        b = l + (((b - l) * l) / (l - n));
    }
    if (x > 1.0 and (x - l) > 1e-6) {
        r = l + (((r - l) * (1.0 - l)) / (x - l));
        g = l + (((g - l) * (1.0 - l)) / (x - l));
        b = l + (((b - l) * (1.0 - l)) / (x - l));
    }
    return .{ std.math.clamp(r, 0.0, 1.0), std.math.clamp(g, 0.0, 1.0), std.math.clamp(b, 0.0, 1.0) };
}

fn setLum(c: [3]f32, l: f32): [3]f32 {
    const d = l - rgbLum(c);
    return clipColor(.{ c[0] + d, c[1] + d, c[2] + d });
}

fn setSat(c: [3]f32, s: f32): [3]f32 {
    // Identify min, mid, max channel indices
    let idxMin: usize = 0;
    let idxMax: usize = 0;
    if (c[1] < c[idxMin]) idxMin = 1;
    if (c[2] < c[idxMin]) idxMin = 2;
    if (c[1] > c[idxMax]) idxMax = 1;
    if (c[2] > c[idxMax]) idxMax = 2;

    if (idxMin == idxMax or c[idxMax] <= c[idxMin]) {
        return .{ 0.0, 0.0, 0.0 };
    }
    const idxMid: usize = 3 - idxMin - idxMax;
    let out: [3]f32 = .{ 0.0, 0.0, 0.0 };
    out[idxMid] = ((c[idxMid] - c[idxMin]) * s) / (c[idxMax] - c[idxMin]);
    out[idxMax] = s;
    out[idxMin] = 0.0;
    return out;
}

// ============================================================================
// Full COLRv1 Compositor (All 28 OpenType CompositeModes)
// ============================================================================

/// Composites `src` over `dst` supporting all 28 OpenType COLRv1 `CompositeMode`s,
/// including all separable blend modes and non-separable HSL modes.
pub fn compositeFullRgba(src: RgbaF32, dst: RgbaF32, mode: CompositeMode): RgbaF32 {
    const sa = src.a;
    const da = dst.a;
    const outA = sa + da - sa * da;

    let blended: [3]f32 = .{ 0.0, 0.0, 0.0 };
    let isBlendMode = true;

    switch (mode) {
        .Overlay => {
            blended = .{
                blendOverlayChannel(dst.r, src.r),
                blendOverlayChannel(dst.g, src.g),
                blendOverlayChannel(dst.b, src.b),
            };
        },
        .ColorDodge => {
            blended = .{
                blendColorDodgeChannel(dst.r, src.r),
                blendColorDodgeChannel(dst.g, src.g),
                blendColorDodgeChannel(dst.b, src.b),
            };
        },
        .ColorBurn => {
            blended = .{
                blendColorBurnChannel(dst.r, src.r),
                blendColorBurnChannel(dst.g, src.g),
                blendColorBurnChannel(dst.b, src.b),
            };
        },
        .HardLight => {
            blended = .{
                blendHardLightChannel(dst.r, src.r),
                blendHardLightChannel(dst.g, src.g),
                blendHardLightChannel(dst.b, src.b),
            };
        },
        .SoftLight => {
            blended = .{
                blendSoftLightChannel(dst.r, src.r),
                blendSoftLightChannel(dst.g, src.g),
                blendSoftLightChannel(dst.b, src.b),
            };
        },
        .Difference => {
            blended = .{
                blendDifferenceChannel(dst.r, src.r),
                blendDifferenceChannel(dst.g, src.g),
                blendDifferenceChannel(dst.b, src.b),
            };
        },
        .Exclusion => {
            blended = .{
                blendExclusionChannel(dst.r, src.r),
                blendExclusionChannel(dst.g, src.g),
                blendExclusionChannel(dst.b, src.b),
            };
        },
        .HslHue => {
            const sRgb: [3]f32 = .{ src.r, src.g, src.b };
            const dRgb: [3]f32 = .{ dst.r, dst.g, dst.b };
            blended = setLum(setSat(sRgb, rgbSat(dRgb)), rgbLum(dRgb));
        },
        .HslSaturation => {
            const sRgb: [3]f32 = .{ src.r, src.g, src.b };
            const dRgb: [3]f32 = .{ dst.r, dst.g, dst.b };
            blended = setLum(setSat(dRgb, rgbSat(sRgb)), rgbLum(dRgb));
        },
        .HslColor => {
            const sRgb: [3]f32 = .{ src.r, src.g, src.b };
            const dRgb: [3]f32 = .{ dst.r, dst.g, dst.b };
            blended = setLum(sRgb, rgbLum(dRgb));
        },
        .HslLuminosity => {
            const sRgb: [3]f32 = .{ src.r, src.g, src.b };
            const dRgb: [3]f32 = .{ dst.r, dst.g, dst.b };
            blended = setLum(dRgb, rgbLum(sRgb));
        },
        else => {
            isBlendMode = false;
        },
    }

    if (!isBlendMode) {
        return compositeRgba(src, dst, mode);
    }

    if (outA <= 1e-6) return RgbaF32.TRANSPARENT;
    const pr = (1.0 - da) * (src.r * sa) + (1.0 - sa) * (dst.r * da) + sa * da * blended[0];
    const pg = (1.0 - da) * (src.g * sa) + (1.0 - sa) * (dst.g * da) + sa * da * blended[1];
    const pb = (1.0 - da) * (src.b * sa) + (1.0 - sa) * (dst.b * da) + sa * da * blended[2];
    return RgbaF32 {
        .r = std.math.clamp(pr / outA, 0.0, 1.0),
        .g = std.math.clamp(pg / outA, 0.0, 1.0),
        .b = std.math.clamp(pb / outA, 0.0, 1.0),
        .a = std.math.clamp(outA, 0.0, 1.0),
    };
}

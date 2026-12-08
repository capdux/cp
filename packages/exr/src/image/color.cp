// OpenEXR color-space chromaticity matrices (ImfChromaticities), HDR tone mapping, and alpha ops.
// Implements RGB <-> CIE XYZ 3x3 conversion matrices per OpenEXR `ImfChromaticities.cpp`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Vec2F32 } from "../math.cp";
import { Chromaticities, Matrix3x3 } from "../meta/attribute.cp";
import { RgbF32, RgbaF32, linearToSrgb, srgbToLinear } from "./recursive.cp";

/// Standard ITU-R BT.709 / sRGB chromaticities (OpenEXR default).
pub fn chromaticitiesRec709(): Chromaticities {
    return Chromaticities.rec709();
}

/// ITU-R BT.2020 wide-gamut UHDTV chromaticities (D65 white point).
pub fn chromaticitiesRec2020(): Chromaticities {
    return Chromaticities {
        red: Vec2F32.new(0.7080, 0.2920),
        green: Vec2F32.new(0.1700, 0.7970),
        blue: Vec2F32.new(0.1310, 0.0460),
        white: Vec2F32.new(0.3127, 0.3290),
    };
}

/// ACEScg (AP1 primaries, ACES D60 white point) chromaticities.
pub fn chromaticitiesAcesCg(): Chromaticities {
    return Chromaticities {
        red: Vec2F32.new(0.7130, 0.2930),
        green: Vec2F32.new(0.1650, 0.8300),
        blue: Vec2F32.new(0.1280, 0.0440),
        white: Vec2F32.new(0.32168, 0.33767),
    };
}

/// ACES 2065-1 (AP0 primaries, ACES D60 white point) chromaticities.
pub fn chromaticitiesAces2065(): Chromaticities {
    return Chromaticities {
        red: Vec2F32.new(0.7347, 0.2653),
        green: Vec2F32.new(0.0000, 1.0000),
        blue: Vec2F32.new(0.0001, -0.0770),
        white: Vec2F32.new(0.32168, 0.33767),
    };
}

/// Display P3 (DCI-P3 primaries, D65 white point) chromaticities.
pub fn chromaticitiesDisplayP3(): Chromaticities {
    return Chromaticities {
        red: Vec2F32.new(0.6800, 0.3200),
        green: Vec2F32.new(0.2650, 0.6900),
        blue: Vec2F32.new(0.1500, 0.0600),
        white: Vec2F32.new(0.3127, 0.3290),
    };
}

/// Compute the 3x3 matrix converting linear RGB to CIE XYZ given `chroma` and white luminance `Y`.
/// Follows OpenEXR `RGBtoXYZ(chromaticities, Y)` (row-major: `xyz = M * rgb`).
pub fn rgbToXyzMatrix(chroma: Chromaticities, white_luminance: f32): Matrix3x3 ! ExrError {
    const rx = chroma.red.x as f64;
    const ry = chroma.red.y as f64;
    const gx = chroma.green.x as f64;
    const gy = chroma.green.y as f64;
    const bx = chroma.blue.x as f64;
    const by = chroma.blue.y as f64;
    const wx = chroma.white.x as f64;
    const wy = chroma.white.y as f64;

    if (wy == 0.0) return ExrError.Invalid;

    const X = wx * (white_luminance as f64) / wy;
    const Y = white_luminance as f64;
    const Z = (1.0 - wx - wy) * (white_luminance as f64) / wy;

    const d = rx * (by - gy) + bx * (gy - ry) + gx * (ry - by);
    if (@abs(d) < 1e-12) return ExrError.Invalid;

    const Sr = (X * (by - gy) - gx * (Y * (by - 1.0) + by * (X + Z)) + bx * (Y * (gy - 1.0) + gy * (X + Z))) / d;
    const Sg = (X * (ry - by) + rx * (Y * (by - 1.0) + by * (X + Z)) - bx * (Y * (ry - 1.0) + ry * (X + Z))) / d;
    const Sb = (X * (gy - ry) - rx * (Y * (gy - 1.0) + gy * (X + Z)) + gx * (Y * (ry - 1.0) + ry * (X + Z))) / d;

    const rz = 1.0 - rx - ry;
    const gz = 1.0 - gx - gy;
    const bz = 1.0 - bx - by;

    return Matrix3x3 {
        data: [
            (Sr * rx) as f32, (Sg * gx) as f32, (Sb * bx) as f32,
            (Sr * ry) as f32, (Sg * gy) as f32, (Sb * by) as f32,
            (Sr * rz) as f32, (Sg * gz) as f32, (Sb * bz) as f32,
        ],
    };
}

/// Invert a 3x3 matrix (returns `ExrError.Invalid` if singular).
pub fn invertMatrix3x3(m: Matrix3x3): Matrix3x3 ! ExrError {
    const a = m.data[0] as f64;
    const b = m.data[1] as f64;
    const c = m.data[2] as f64;
    const d = m.data[3] as f64;
    const e = m.data[4] as f64;
    const f = m.data[5] as f64;
    const g = m.data[6] as f64;
    const h = m.data[7] as f64;
    const i = m.data[8] as f64;

    const c00 = e * i - f * h;
    const c01 = -(d * i - f * g);
    const c02 = d * h - e * g;
    const c10 = -(b * i - c * h);
    const c11 = a * i - c * g;
    const c12 = -(a * h - b * g);
    const c20 = b * f - c * e;
    const c21 = -(a * f - c * d);
    const c22 = a * e - b * d;

    const det = a * c00 + b * c01 + c * c02;
    if (@abs(det) < 1e-12) return ExrError.Invalid;
    const inv = 1.0 / det;

    return Matrix3x3 {
        data: [
            (c00 * inv) as f32, (c10 * inv) as f32, (c20 * inv) as f32,
            (c01 * inv) as f32, (c11 * inv) as f32, (c21 * inv) as f32,
            (c02 * inv) as f32, (c12 * inv) as f32, (c22 * inv) as f32,
        ],
    };
}

/// Compute the 3x3 matrix converting CIE XYZ back to linear RGB.
pub fn xyzToRgbMatrix(chroma: Chromaticities, white_luminance: f32): Matrix3x3 ! ExrError {
    const m = rgbToXyzMatrix(chroma, white_luminance) catch |e| return e;
    return invertMatrix3x3(m);
}

/// Multiply a 3x3 row-major matrix by an `RgbF32` color vector.
pub fn transformRgb(m: Matrix3x3, c: RgbF32): RgbF32 {
    return RgbF32.new(
        m.data[0] * c.r + m.data[1] * c.g + m.data[2] * c.b,
        m.data[3] * c.r + m.data[4] * c.g + m.data[5] * c.b,
        m.data[6] * c.r + m.data[7] * c.g + m.data[8] * c.b,
    );
}

/// Multiply two 3x3 row-major matrices (`A * B`).
pub fn mulMatrix3x3(a: Matrix3x3, b: Matrix3x3): Matrix3x3 {
    let out: [9]f32 = [0.0; 9];
    let r: usize = 0;
    while (r < 3) : (r += 1) {
        let c: usize = 0;
        while (c < 3) : (c += 1) {
            out[r * 3 + c] = a.data[r * 3 + 0] * b.data[0 * 3 + c] +
                a.data[r * 3 + 1] * b.data[1 * 3 + c] +
                a.data[r * 3 + 2] * b.data[2 * 3 + c];
        }
    }
    return Matrix3x3 { data: out };
}

/// Apply exposure adjustment in photographic stops (`color * 2^stops`).
pub fn applyExposureRgb(c: RgbF32, stops: f32): RgbF32 {
    const gain = std.math.pow(f32, 2.0, stops);
    return RgbF32.new(c.r * gain, c.g * gain, c.b * gain);
}

/// Simple Reinhard global tone mapping (`x / (1 + x)`).
pub fn toneMapReinhard(c: RgbF32): RgbF32 {
    const r = if (c.r > 0.0) c.r / (1.0 + c.r) else 0.0;
    const g = if (c.g > 0.0) c.g / (1.0 + c.g) else 0.0;
    const b = if (c.b > 0.0) c.b / (1.0 + c.b) else 0.0;
    return RgbF32.new(r, g, b);
}

/// Narkowicz ACES filmic tone-mapping approximation for HDR -> SDR display preview.
pub fn toneMapAcesFilmic(c: RgbF32): RgbF32 {
    return RgbF32.new(
        acesCurve(c.r),
        acesCurve(c.g),
        acesCurve(c.b),
    );
}

fn acesCurve(x_in: f32): f32 {
    const x = if (x_in > 0.0) x_in else 0.0;
    const num = x * (2.51 * x + 0.03);
    const den = x * (2.43 * x + 0.59) + 0.14;
    const v = num / den;
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

/// Convert a linear HDR `RgbaF32` pixel to 8-bit sRGB `[R, G, B, A]` after ACES tone mapping.
pub fn rgbaHdrToSrgb8(p: RgbaF32): [4]u8 {
    const tm = toneMapAcesFilmic(p.rgb());
    const r = linearToSrgb(tm.r);
    const g = linearToSrgb(tm.g);
    const b = linearToSrgb(tm.b);
    const a = if (p.a < 0.0) @as(f32, 0.0) else if (p.a > 1.0) @as(f32, 1.0) else p.a;
    return [
        @intFromFloat(@round(r * 255.0)),
        @intFromFloat(@round(g * 255.0)),
        @intFromFloat(@round(b * 255.0)),
        @intFromFloat(@round(a * 255.0)),
    ];
}

/// Convert an 8-bit sRGB `[R, G, B, A]` pixel into linear `RgbaF32`.
pub fn srgb8ToLinearRgba(rgba: [4]u8): RgbaF32 {
    return RgbaF32.new(
        srgbToLinear((rgba[0] as f32) / 255.0),
        srgbToLinear((rgba[1] as f32) / 255.0),
        srgbToLinear((rgba[2] as f32) / 255.0),
        (rgba[3] as f32) / 255.0,
    );
}

/// Premultiply straight (unassociated) RGBA by its alpha channel (OpenEXR convention).
pub fn premultiplyAlpha(p: RgbaF32): RgbaF32 {
    return RgbaF32.new(p.r * p.a, p.g * p.a, p.b * p.a, p.a);
}

/// Unpremultiply (straighten) a premultiplied RGBA pixel safely.
pub fn unpremultiplyAlpha(p: RgbaF32): RgbaF32 {
    if (p.a <= 1e-6) return RgbaF32.new(p.r, p.g, p.b, p.a);
    const inv = 1.0 / p.a;
    return RgbaF32.new(p.r * inv, p.g * inv, p.b * inv, p.a);
}

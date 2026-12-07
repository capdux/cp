// Lookup tables and color-space math for wezterm-color-types.
const std = @import("std");

pub const ALMOST_ONE: u32 = 0x3f7fffff;
pub const MINVAL: u32 = (127 - 13) << 23;

pub const F32_TO_U8_TABLE: [104]u32 = [
    0x0073000d, 0x007a000d, 0x0080000d, 0x0087000d, 0x008d000d, 0x0094000d, 0x009a000d,
    0x00a1000d, 0x00a7001a, 0x00b4001a, 0x00c1001a, 0x00ce001a, 0x00da001a, 0x00e7001a,
    0x00f4001a, 0x0101001a, 0x010e0033, 0x01280033, 0x01410033, 0x015b0033, 0x01750033,
    0x018f0033, 0x01a80033, 0x01c20033, 0x01dc0067, 0x020f0067, 0x02430067, 0x02760067,
    0x02aa0067, 0x02dd0067, 0x03110067, 0x03440067, 0x037800ce, 0x03df00ce, 0x044600ce,
    0x04ad00ce, 0x051400ce, 0x057b00c5, 0x05dd00bc, 0x063b00b5, 0x06970158, 0x07420142,
    0x07e30130, 0x087b0120, 0x090b0112, 0x09940106, 0x0a1700fc, 0x0a9500f2, 0x0b0f01cb,
    0x0bf401ae, 0x0ccb0195, 0x0d950180, 0x0e56016e, 0x0f0d015e, 0x0fbc0150, 0x10630143,
    0x11070264, 0x1238023e, 0x1357021d, 0x14660201, 0x156601e9, 0x165a01d3, 0x174401c0,
    0x182401af, 0x18fe0331, 0x1a9602fe, 0x1c1502d2, 0x1d7e02ad, 0x1ed4028d, 0x201a0270,
    0x21520256, 0x227d0240, 0x239f0443, 0x25c003fe, 0x27bf03c4, 0x29a10392, 0x2b6a0367,
    0x2d1d0341, 0x2ebe031f, 0x304d0300, 0x31d105b0, 0x34a80555, 0x37520507, 0x39d504c5,
    0x3c37048b, 0x3e7c0458, 0x40a8042a, 0x42bd0401, 0x44c20798, 0x488e071e, 0x4c1c06b6,
    0x4f76065d, 0x52a50610, 0x55ac05cc, 0x5892058f, 0x5b590559, 0x5e0c0a23, 0x631c0980,
    0x67db08f6, 0x6c55087f, 0x70940818, 0x74a007bd, 0x787d076c, 0x7c330723,
];

/// Convert from linear rgb in floating point form (0.0-1.0) to srgb in floating point (0.0-1.0)
pub fn linearF32ToSrgbF32(f: f32): f32 {
    if (f <= 0.04045) {
        return f * 12.92;
    }
    return std.math.pow(f32, f, 1.0 / 2.4) * 1.055 - 0.055;
}

/// Convert from srgb f32 (0.0-1.0) to linear f32 (0.0-1.0)
pub fn srgbF32ToLinearF32(v: f32): f32 {
    if (v <= 0.04045) {
        return v / 12.92;
    }
    return std.math.pow(f32, (v + 0.055) / 1.055, 2.4);
}

/// Convert from linear f32 (0.0-1.0) to sRGB u8 (0-255) using the fast lookup table
pub fn linearF32ToSrgb8UsingTable(f_in: f32): u8 {
    const minval: f32 = @bitCast(MINVAL);
    const almost_one: f32 = @bitCast(ALMOST_ONE);
    let f: f32 = f_in;
    if (f < minval) {
        f = minval;
    } else if (f > almost_one) {
        f = almost_one;
    }
    const f_bits: u32 = @bitCast(f);
    const idx: usize = @intCast((f_bits - MINVAL) >> 20);
    const tab: u32 = F32_TO_U8_TABLE[idx];
    const bias: u32 = (tab >> 16) << 9;
    const scale: u32 = tab & 0xffff;
    const t: u32 = (f_bits >> 12) & 0xff;
    return @truncate((bias + scale * t) >> 16);
}

/// Convert linear u8 (0-255) to sRGB u8 (0-255)
pub fn linearU8ToSrgb8(val: u8): u8 {
    const linear: f32 = @as(f32, @floatFromInt(val)) / 255.0;
    return linearF32ToSrgb8UsingTable(linear);
}

/// Convert sRGB u8 (0-255) to linear f32 (0.0-1.0)
pub fn srgb8ToLinearF32(val: u8): f32 {
    const c: f32 = @as(f32, @floatFromInt(val)) / 255.0;
    return srgbF32ToLinearF32(c);
}

/// Convert linear u8 (0-255) to linear f32 (0.0-1.0)
pub fn rgbToLinearF32(val: u8): f32 {
    return @as(f32, @floatFromInt(val)) / 255.0;
}

pub fn mapRange(x: f64, x1: f64, x2: f64, y1: f64, y2: f64): f64 {
    const a_slope = (y2 - y1) / (x2 - x1);
    const a_slope_intercept = y1 - (a_slope * x1);
    return x * a_slope + a_slope_intercept;
}

/// Convert an RGB color space hue angle to an RYB colorspace hue angle
pub fn rgbHueToRybHue(hue: f64): f64 {
    if (hue < 35.0) {
        return mapRange(hue, 0.0, 35.0, 0.0, 60.0);
    } else if (hue < 60.0) {
        return mapRange(hue, 35.0, 60.0, 60.0, 122.0);
    } else if (hue < 120.0) {
        return mapRange(hue, 60.0, 120.0, 122.0, 165.0);
    } else if (hue < 180.0) {
        return mapRange(hue, 120.0, 180.0, 165.0, 218.0);
    } else if (hue < 240.0) {
        return mapRange(hue, 180.0, 240.0, 218.0, 275.0);
    } else if (hue < 300.0) {
        return mapRange(hue, 240.0, 300.0, 275.0, 330.0);
    } else {
        return mapRange(hue, 300.0, 360.0, 330.0, 360.0);
    }
}

/// Convert an RYB color space hue angle to an RGB colorspace hue angle
pub fn rybHueToRgbHue(hue: f64): f64 {
    if (hue < 60.0) {
        return mapRange(hue, 0.0, 60.0, 0.0, 35.0);
    } else if (hue < 122.0) {
        return mapRange(hue, 60.0, 122.0, 35.0, 60.0);
    } else if (hue < 165.0) {
        return mapRange(hue, 122.0, 165.0, 60.0, 120.0);
    } else if (hue < 218.0) {
        return mapRange(hue, 165.0, 218.0, 120.0, 180.0);
    } else if (hue < 275.0) {
        return mapRange(hue, 218.0, 275.0, 180.0, 240.0);
    } else if (hue < 330.0) {
        return mapRange(hue, 275.0, 330.0, 240.0, 300.0);
    } else {
        return mapRange(hue, 330.0, 360.0, 300.0, 360.0);
    }
}

pub fn normalizeAngle(t_in: f64): f64 {
    let t = @rem(t_in, 360.0);
    if (t < 0.0) {
        t += 360.0;
    }
    return t;
}

pub fn applyScale(current: f64, factor: f64): f64 {
    const difference: f64 = if (factor >= 0.0) 1.0 - current else current;
    const delta = @max(difference, 0.0) * factor;
    return @max(current + delta, 0.0);
}

pub fn applyFixed(current: f64, amount: f64): f64 {
    return @max(current + amount, 0.0);
}

pub struct F64Quad {
    pub c0: f64,
    pub c1: f64,
    pub c2: f64,
    pub c3: f64,
}

/// Convert sRGB (0..1) to HSLA (h in 0..360, s in 0..1, l in 0..1, a in 0..1)
pub fn srgbToHsla(r: f64, g: f64, b: f64, a: f64): F64Quad {
    const max_v = @max(r, @max(g, b));
    const min_v = @min(r, @min(g, b));
    const l = (max_v + min_v) * 0.5;
    let h: f64 = 0.0;
    let s: f64 = 0.0;
    if (max_v != min_v) {
        const d = max_v - min_v;
        s = if (l > 0.5) d / (2.0 - max_v - min_v) else d / (max_v + min_v);
        if (max_v == r) {
            h = (g - b) / d + (if (g < b) 6.0 else 0.0);
        } else if (max_v == g) {
            h = (b - r) / d + 2.0;
        } else {
            h = (r - g) / d + 4.0;
        }
        h *= 60.0;
    }
    return F64Quad { c0: h, c1: s, c2: l, c3: a };
}

fn hueToRgb(p: f64, q: f64, t_in: f64): f64 {
    let t = t_in;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

/// Convert HSLA (h in degrees, s in 0..1, l in 0..1, a in 0..1) to sRGB (0..1)
pub fn hslaToSrgb(h_deg: f64, s_in: f64, l_in: f64, a_in: f64): F64Quad {
    const h = normalizeAngle(h_deg) / 360.0;
    const s = std.math.clamp(s_in, 0.0, 1.0);
    const l = std.math.clamp(l_in, 0.0, 1.0);
    const a = std.math.clamp(a_in, 0.0, 1.0);
    if (s == 0.0) {
        return F64Quad { c0: l, c1: l, c2: l, c3: a };
    }
    const q = if (l < 0.5) l * (1.0 + s) else l + s - l * s;
    const p = 2.0 * l - q;
    const r = hueToRgb(p, q, h + 1.0 / 3.0);
    const g = hueToRgb(p, q, h);
    const b = hueToRgb(p, q, h - 1.0 / 3.0);
    return F64Quad { c0: r, c1: g, c2: b, c3: a };
}

fn srgbChanToLinear64(c: f64): f64 {
    if (c <= 0.04045) {
        return c / 12.92;
    }
    return std.math.pow(f64, (c + 0.055) / 1.055, 2.4);
}

fn labF(t: f64): f64 {
    if (t > 0.008856451679035631) {
        return std.math.cbrt(t);
    }
    return t / 0.12841854934601665 + 4.0 / 29.0;
}

/// Convert sRGB (0..1) to CIE L*a*b* + alpha (D65 illuminant)
pub fn srgbToLaba(r: f64, g: f64, b: f64, a: f64): F64Quad {
    const lr = srgbChanToLinear64(r);
    const lg = srgbChanToLinear64(g);
    const lb = srgbChanToLinear64(b);
    // D65 reference white
    const x = (0.4124564 * lr + 0.3575761 * lg + 0.1804375 * lb) / 0.95047;
    const y = (0.2126729 * lr + 0.7151522 * lg + 0.0721750 * lb) / 1.00000;
    const z = (0.0193339 * lr + 0.1191920 * lg + 0.9503041 * lb) / 1.08883;
    const fx = labF(x);
    const fy = labF(y);
    const fz = labF(z);
    const lab_l = 116.0 * fy - 16.0;
    const lab_a = 500.0 * (fx - fy);
    const lab_b = 200.0 * (fy - fz);
    return F64Quad { c0: lab_l, c1: lab_a, c2: lab_b, c3: a };
}

// Source: crates.io/wezterm-color-types@0.3.0 (https://github.com/wez/wezterm, MIT) | Upstream LOC: 895 -> CP LOC: 1035 (115.6%)
//
// WezTerm sRGB, LinearRGBA, HSLA, and CIE Lab color types with CSS/X11 parsing,
// contrast ratio, RYB/RGB hue rotation, and CIEDE2000 perceptual Delta E.

const std = @import("std");
import { LabValue, DeltaE, DE2000 } from "../../deltae/src/index.cp";
import {
    ALMOST_ONE, MINVAL, F32_TO_U8_TABLE, F64Quad,
    linearF32ToSrgbF32, srgbF32ToLinearF32, linearF32ToSrgb8UsingTable,
    linearU8ToSrgb8, srgb8ToLinearF32, rgbToLinearF32,
    rgbHueToRybHue, rybHueToRgbHue, normalizeAngle, applyScale, applyFixed,
    srgbToHsla, hslaToSrgb, srgbToLaba,
} from "./tables.cp";
import { NamedRgba, lookupNamedColor } from "./named.cp";
import { ParseColorError, ParsedRgba, xParseColorComponent, parseColorString } from "./parser.cp";

export {
    ALMOST_ONE, MINVAL, F32_TO_U8_TABLE, F64Quad,
    linearF32ToSrgbF32, srgbF32ToLinearF32, linearF32ToSrgb8UsingTable,
    linearU8ToSrgb8, srgb8ToLinearF32, rgbToLinearF32,
    rgbHueToRybHue, rybHueToRgbHue, normalizeAngle, srgbToHsla, hslaToSrgb, srgbToLaba,
    NamedRgba, lookupNamedColor,
    ParseColorError, ParsedRgba, xParseColorComponent, parseColorString,
};

pub struct RgbaU8 {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
}

pub struct RgbaF32 {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
}

pub struct SrgbaTriad {
    pub first: SrgbaTuple,
    pub second: SrgbaTuple,
}

pub struct SrgbaSquare {
    pub first: SrgbaTuple,
    pub second: SrgbaTuple,
    pub third: SrgbaTuple,
}

/// A pixel holding SRGBA32 data in big endian format.
pub struct SrgbaPixel {
    pub word: u32,

    /// Create a pixel with the provided sRGBA values in u8 format.
    pub static fn rgba(red: u8, green: u8, blue: u8, alpha: u8): SrgbaPixel {
        const w: u32 = (@as(u32, blue) << 24) | (@as(u32, green) << 16) | (@as(u32, red) << 8) | @as(u32, alpha);
        return SrgbaPixel { word: std.mem.nativeToBig(u32, w) };
    }

    /// Create a pixel with the provided big-endian u32 SRGBA data.
    pub static fn withSrgbaU32(word_be: u32): SrgbaPixel {
        return SrgbaPixel { word: word_be };
    }

    /// Returns the unpacked sRGBA components as u8.
    pub fn asRgba(): RgbaU8 {
        const host = std.mem.bigToNative(u32, _.word);
        return RgbaU8 {
            r: @truncate(host >> 8),
            g: @truncate(host >> 16),
            b: @truncate(host >> 24),
            a: @truncate(host & 0xff),
        };
    }

    /// Returns RGBA channels in linear f32 format.
    pub fn toLinear(): LinearRgba {
        const c = _.asRgba();
        return LinearRgba.withSrgba(c.r, c.g, c.b, c.a);
    }

    /// Returns the underlying big-endian u32 SRGBA data.
    pub fn asSrgba32(): u32 {
        return _.word;
    }

    /// Returns the sRGBA components as normalized f32 values.
    pub fn asSrgbaTuple(): RgbaF32 {
        const c = _.asRgba();
        return RgbaF32 {
            r: @as(f32, @floatFromInt(c.r)) / 255.0,
            g: @as(f32, @floatFromInt(c.g)) / 255.0,
            b: @as(f32, @floatFromInt(c.b)) / 255.0,
            a: @as(f32, @floatFromInt(c.a)) / 255.0,
        };
    }

    pub fn eql(other: SrgbaPixel): bool {
        return _.word == other.word;
    }
}

/// A pixel value encoded as SRGBA RGBA values in f32 format (range: 0.0-1.0).
pub struct SrgbaTuple {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,

    pub static fn new(r: f32, g: f32, b: f32, a: f32): SrgbaTuple {
        return SrgbaTuple { r: r, g: g, b: b, a: a };
    }

    pub static fn default(): SrgbaTuple {
        return SrgbaTuple { r: 0.0, g: 0.0, b: 0.0, a: 0.0 };
    }

    pub static fn fromPixel(pixel: SrgbaPixel): SrgbaTuple {
        const t = pixel.asSrgbaTuple();
        return SrgbaTuple { r: t.r, g: t.g, b: t.b, a: t.a };
    }

    pub static fn fromRgbaU8(r: u8, g: u8, b: u8, a: u8): SrgbaTuple {
        return SrgbaTuple {
            r: @as(f32, @floatFromInt(r)) / 255.0,
            g: @as(f32, @floatFromInt(g)) / 255.0,
            b: @as(f32, @floatFromInt(b)) / 255.0,
            a: @as(f32, @floatFromInt(a)) / 255.0,
        };
    }

    pub static fn fromRgbU8(r: u8, g: u8, b: u8): SrgbaTuple {
        return SrgbaTuple.fromRgbaU8(r, g, b, 255);
    }

    /// Construct a color from an X11/SVG/CSS3 color name.
    pub static fn fromNamed(name: []const u8): SrgbaTuple? {
        const nc = lookupNamedColor(name) orelse return null;
        return SrgbaTuple { r: nc.r, g: nc.g, b: nc.b, a: nc.a };
    }

    /// Parse a color string (hex, X11 rgb:/rgba:, hsl:, CSS rgb()/rgba()/hsl()/hsla(), or named).
    pub static fn fromStr(s: []const u8): ParseColorError!SrgbaTuple {
        const p = try parseColorString(s);
        return SrgbaTuple { r: p.r, g: p.g, b: p.b, a: p.a };
    }

    pub static fn fromHsla(h: f64, s: f64, l: f64, a: f64): SrgbaTuple {
        const q = hslaToSrgb(h, s, l, a);
        return SrgbaTuple {
            r: @floatCast(q.c0),
            g: @floatCast(q.c1),
            b: @floatCast(q.c2),
            a: @floatCast(q.c3),
        };
    }

    pub fn premultiply(): SrgbaTuple {
        return SrgbaTuple { r: _.r * _.a, g: _.g * _.a, b: _.b * _.a, a: _.a };
    }

    pub fn demultiply(): SrgbaTuple {
        if (_.a != 0.0) {
            return SrgbaTuple { r: _.r / _.a, g: _.g / _.a, b: _.b / _.a, a: _.a };
        }
        return SrgbaTuple { r: _.r, g: _.g, b: _.b, a: _.a };
    }

    pub fn toTupleRgba(): RgbaF32 {
        return RgbaF32 { r: _.r, g: _.g, b: _.b, a: _.a };
    }

    pub fn asRgbaU8(): RgbaU8 {
        return RgbaU8 {
            r: @intFromFloat(std.math.clamp(_.r * 255.0, 0.0, 255.0)),
            g: @intFromFloat(std.math.clamp(_.g * 255.0, 0.0, 255.0)),
            b: @intFromFloat(std.math.clamp(_.b * 255.0, 0.0, 255.0)),
            a: @intFromFloat(std.math.clamp(_.a * 255.0, 0.0, 255.0)),
        };
    }

    pub fn toSrgbU8(): RgbaU8 {
        return _.asRgbaU8();
    }

    pub fn interpolate(other: SrgbaTuple, k_in: f64): SrgbaTuple {
        const k: f32 = @floatCast(k_in);
        const p0 = _.premultiply();
        const p1 = other.premultiply();
        const res = SrgbaTuple {
            r: p0.r + k * (p1.r - p0.r),
            g: p0.g + k * (p1.g - p0.g),
            b: p0.b + k * (p1.b - p0.b),
            a: p0.a + k * (p1.a - p0.a),
        };
        return res.demultiply();
    }

    pub fn mulAlpha(alpha: f32): SrgbaTuple {
        return SrgbaTuple { r: _.r, g: _.g, b: _.b, a: _.a * alpha };
    }

    pub fn toLinear(): LinearRgba {
        return LinearRgba {
            r: srgbF32ToLinearF32(_.r),
            g: srgbF32ToLinearF32(_.g),
            b: srgbF32ToLinearF32(_.b),
            a: _.a,
        };
    }

    /// Formats as `#RRGGBB` into `alloc`.
    pub fn toRgbString(alloc: std.mem.Allocator): ![]u8 {
        const c = _.asRgbaU8();
        return std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ c.r, c.g, c.b });
    }

    /// Formats as `rgba(R% G% B% A%)` into `alloc`.
    pub fn toRgbaString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "rgba({d}% {d}% {d}% {d}%)", .{
            _.r * 100.0,
            _.g * 100.0,
            _.b * 100.0,
            _.a * 100.0,
        });
    }

    /// Formats as `#RRGGBB` when opaque, otherwise `rgba(...)`.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        if (_.a == 1.0) {
            return _.toRgbString(alloc);
        }
        return _.toRgbaString(alloc);
    }

    /// Formats as `rgb:RRRR/GGGG/BBBB`.
    pub fn toX1116BitRgbString(alloc: std.mem.Allocator): ![]u8 {
        const r16: u16 = @intFromFloat(std.math.clamp(_.r * 65535.0, 0.0, 65535.0));
        const g16: u16 = @intFromFloat(std.math.clamp(_.g * 65535.0, 0.0, 65535.0));
        const b16: u16 = @intFromFloat(std.math.clamp(_.b * 65535.0, 0.0, 65535.0));
        return std.fmt.allocPrint(alloc, "rgb:{x:0>4}/{x:0>4}/{x:0>4}", .{ r16, g16, b16 });
    }

    pub fn toLaba(): F64Quad {
        return srgbToLaba(@floatCast(_.r), @floatCast(_.g), @floatCast(_.b), @floatCast(_.a));
    }

    pub fn toHsla(): F64Quad {
        return srgbToHsla(@floatCast(_.r), @floatCast(_.g), @floatCast(_.b), @floatCast(_.a));
    }

    pub fn saturate(factor: f64): SrgbaTuple {
        const q = _.toHsla();
        return SrgbaTuple.fromHsla(q.c0, applyScale(q.c1, factor), q.c2, q.c3);
    }

    pub fn saturateFixed(amount: f64): SrgbaTuple {
        const q = _.toHsla();
        return SrgbaTuple.fromHsla(q.c0, applyFixed(q.c1, amount), q.c2, q.c3);
    }

    pub fn lighten(factor: f64): SrgbaTuple {
        const q = _.toHsla();
        return SrgbaTuple.fromHsla(q.c0, q.c1, applyScale(q.c2, factor), q.c3);
    }

    pub fn lightenFixed(amount: f64): SrgbaTuple {
        const q = _.toHsla();
        return SrgbaTuple.fromHsla(q.c0, q.c1, applyFixed(q.c2, amount), q.c3);
    }

    pub fn adjustHueFixed(amount: f64): SrgbaTuple {
        const q = _.toHsla();
        return SrgbaTuple.fromHsla(normalizeAngle(q.c0 + amount), q.c1, q.c2, q.c3);
    }

    pub fn adjustHueFixedRyb(amount: f64): SrgbaTuple {
        const q = _.toHsla();
        const ryb = normalizeAngle(rgbHueToRybHue(q.c0) + amount);
        return SrgbaTuple.fromHsla(rybHueToRgbHue(ryb), q.c1, q.c2, q.c3);
    }

    pub fn complement(): SrgbaTuple {
        return _.adjustHueFixed(180.0);
    }

    pub fn complementRyb(): SrgbaTuple {
        return _.adjustHueFixedRyb(180.0);
    }

    pub fn triad(): SrgbaTriad {
        return SrgbaTriad { first: _.adjustHueFixed(120.0), second: _.adjustHueFixed(-120.0) };
    }

    pub fn square(): SrgbaSquare {
        return SrgbaSquare {
            first: _.adjustHueFixed(90.0),
            second: _.adjustHueFixed(270.0),
            third: _.adjustHueFixed(180.0),
        };
    }

    pub fn labValue(): LabValue {
        const q = _.toLaba();
        return LabValue { l: @floatCast(q.c0), a: @floatCast(q.c1), b: @floatCast(q.c2) };
    }

    /// Computes CIEDE2000 perceptual Delta E using the `deltae` package.
    pub fn deltaE(other: SrgbaTuple): f32 {
        return DeltaE.new(_.labValue(), other.labValue(), DE2000).value;
    }

    pub fn contrastRatio(other: SrgbaTuple): f64 {
        const l_a = _.toHsla().c2;
        const l_b = other.toHsla().c2;
        const a_lum = l_a + 0.05;
        const b_lum = l_b + 0.05;
        return if (a_lum > b_lum) a_lum / b_lum else b_lum / a_lum;
    }

    pub fn eql(other: SrgbaTuple): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a;
    }

    pub fn hashBits(): u64 {
        let h = std.hash.Wyhash.init(0);
        const r_bits: u32 = @bitCast(_.r);
        const g_bits: u32 = @bitCast(_.g);
        const b_bits: u32 = @bitCast(_.b);
        const a_bits: u32 = @bitCast(_.a);
        h.update(std.mem.asBytes(&r_bits));
        h.update(std.mem.asBytes(&g_bits));
        h.update(std.mem.asBytes(&b_bits));
        h.update(std.mem.asBytes(&a_bits));
        return h.final();
    }
}

/// A pixel value encoded as linear RGBA values in f32 format (range: 0.0-1.0).
pub struct LinearRgba {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,

    pub const TRANSPARENT: LinearRgba = LinearRgba { r: 0.0, g: 0.0, b: 0.0, a: 0.0 };

    pub static fn withSrgba(red: u8, green: u8, blue: u8, alpha: u8): LinearRgba {
        return LinearRgba {
            r: srgb8ToLinearF32(red),
            g: srgb8ToLinearF32(green),
            b: srgb8ToLinearF32(blue),
            a: rgbToLinearF32(alpha),
        };
    }

    pub static fn withRgba(red: u8, green: u8, blue: u8, alpha: u8): LinearRgba {
        return LinearRgba {
            r: rgbToLinearF32(red),
            g: rgbToLinearF32(green),
            b: rgbToLinearF32(blue),
            a: rgbToLinearF32(alpha),
        };
    }

    pub static fn withComponents(red: f32, green: f32, blue: f32, alpha: f32): LinearRgba {
        return LinearRgba { r: red, g: green, b: blue, a: alpha };
    }

    pub static fn fromArray(arr: [4]f32): LinearRgba {
        return LinearRgba { r: arr[0], g: arr[1], b: arr[2], a: arr[3] };
    }

    pub fn toArray(): [4]f32 {
        return [ _.r, _.g, _.b, _.a ];
    }

    pub fn isFullyTransparent(): bool {
        return _.a == 0.0;
    }

    pub fn whenFullyTransparent(other: LinearRgba): LinearRgba {
        if (_.isFullyTransparent()) return other;
        return LinearRgba { r: _.r, g: _.g, b: _.b, a: _.a };
    }

    pub fn mulAlpha(alpha: f32): LinearRgba {
        return LinearRgba { r: _.r, g: _.g, b: _.b, a: _.a * alpha };
    }

    pub fn srgbaPixel(): SrgbaPixel {
        return SrgbaPixel.rgba(
            linearF32ToSrgb8UsingTable(_.r),
            linearF32ToSrgb8UsingTable(_.g),
            linearF32ToSrgb8UsingTable(_.b),
            @intFromFloat(std.math.clamp(_.a * 255.0, 0.0, 255.0)),
        );
    }

    pub fn tuple(): RgbaF32 {
        return RgbaF32 { r: _.r, g: _.g, b: _.b, a: _.a };
    }

    pub fn toSrgb(): SrgbaTuple {
        return SrgbaTuple {
            r: linearF32ToSrgbF32(_.r),
            g: linearF32ToSrgbF32(_.g),
            b: linearF32ToSrgbF32(_.b),
            a: _.a,
        };
    }

    pub fn eql(other: LinearRgba): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a;
    }
}

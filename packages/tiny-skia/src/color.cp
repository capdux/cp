// Ported 1:1 from tiny-skia@0.12.0 `src/color.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { NormalizedF32, bound } from "tiny-skia-path";
import { approxPowf, saturateU8FromF32, saturateU8FromF64 } from "./math.cp";
import { Stage } from "./pipeline/stage.cp";

/// 8-bit type for an alpha value. 255 is 100% opaque, zero is 100% transparent.
pub type AlphaU8 = u8;

/// Represents fully transparent AlphaU8 value.
pub const ALPHA_U8_TRANSPARENT: AlphaU8 = 0x00;

/// Represents fully opaque AlphaU8 value.
pub const ALPHA_U8_OPAQUE: AlphaU8 = 0xFF;

/// Represents fully transparent Alpha value.
pub const ALPHA_TRANSPARENT: NormalizedF32 = NormalizedF32.ZERO;

/// Represents fully opaque Alpha value.
pub const ALPHA_OPAQUE: NormalizedF32 = NormalizedF32.ONE;

/// Return `a * b / 255`, rounding any fractional bits.
pub fn premultiplyU8(c: u8, a: u8): u8 {
    const prod: u32 = @as(u32, c) * @as(u32, a) + 128;
    return @intCast((prod + (prod >> 8)) >> 8);
}

fn colorF32ToU8(r: NormalizedF32, g: NormalizedF32, b: NormalizedF32, a: NormalizedF32): [4]u8 {
    return [
        saturateU8FromF32(r.get() * 255.0 + 0.5),
        saturateU8FromF32(g.get() * 255.0 + 0.5),
        saturateU8FromF32(b.get() * 255.0 + 0.5),
        saturateU8FromF32(a.get() * 255.0 + 0.5),
    ];
}

/// A 32-bit RGBA color value (byte order: RGBA).
pub struct ColorU8 {
    pub bytes: [4]u8,

    /// Creates a new color.
    pub static fn fromRgba(r: u8, g: u8, b: u8, a: u8): ColorU8 {
        return ColorU8 { bytes: [r, g, b, a] };
    }

    /// Returns color's red component.
    pub fn red(): u8 {
        return _.bytes[0];
    }

    /// Returns color's green component.
    pub fn green(): u8 {
        return _.bytes[1];
    }

    /// Returns color's blue component.
    pub fn blue(): u8 {
        return _.bytes[2];
    }

    /// Returns color's alpha component.
    pub fn alpha(): u8 {
        return _.bytes[3];
    }

    /// Check that color is opaque (`alpha == 255`).
    pub fn isOpaque(): bool {
        return _.alpha() == ALPHA_U8_OPAQUE;
    }

    /// Converts into a premultiplied color.
    pub fn premultiply(): PremultipliedColorU8 {
        const a = _.alpha();
        if (a != ALPHA_U8_OPAQUE) {
            return PremultipliedColorU8.fromRgbaUnchecked(
                premultiplyU8(_.red(), a),
                premultiplyU8(_.green(), a),
                premultiplyU8(_.blue(), a),
                a,
            );
        } else {
            return PremultipliedColorU8.fromRgbaUnchecked(_.red(), _.green(), _.blue(), a);
        }
    }

    pub fn eql(other: ColorU8): bool {
        return _.bytes[0] == other.bytes[0]
            && _.bytes[1] == other.bytes[1]
            && _.bytes[2] == other.bytes[2]
            && _.bytes[3] == other.bytes[3];
    }
}

/// A 32-bit premultiplied RGBA color value (byte order: RGBA).
pub struct PremultipliedColorU8 {
    pub bytes: [4]u8,

    /// A transparent color.
    pub const TRANSPARENT: PremultipliedColorU8 = PremultipliedColorU8 { bytes: [0, 0, 0, 0] };

    /// Creates a new premultiplied color. RGB components must be `<= alpha`.
    pub static fn fromRgba(r: u8, g: u8, b: u8, a: u8): PremultipliedColorU8? {
        if (r <= a && g <= a && b <= a) {
            return PremultipliedColorU8 { bytes: [r, g, b, a] };
        }
        return null;
    }

    /// Creates a new color without checking `r, g, b <= a`.
    pub static fn fromRgbaUnchecked(r: u8, g: u8, b: u8, a: u8): PremultipliedColorU8 {
        return PremultipliedColorU8 { bytes: [r, g, b, a] };
    }

    /// Creates a PremultipliedColorU8 from packed little-endian u32 (R in lowest byte).
    pub static fn fromU32(v: u32): PremultipliedColorU8 {
        return PremultipliedColorU8 {
            bytes: [
                @truncate(v & 0xFF),
                @truncate((v >> 8) & 0xFF),
                @truncate((v >> 16) & 0xFF),
                @truncate((v >> 24) & 0xFF),
            ],
        };
    }

    /// Packs this color into a little-endian u32 (R in lowest byte).
    pub fn toU32(): u32 {
        return @as(u32, _.bytes[0])
            | (@as(u32, _.bytes[1]) << 8)
            | (@as(u32, _.bytes[2]) << 16)
            | (@as(u32, _.bytes[3]) << 24);
    }

    /// Returns color's red component (`<= alpha`).
    pub fn red(): u8 {
        return _.bytes[0];
    }

    /// Returns color's green component (`<= alpha`).
    pub fn green(): u8 {
        return _.bytes[1];
    }

    /// Returns color's blue component (`<= alpha`).
    pub fn blue(): u8 {
        return _.bytes[2];
    }

    /// Returns color's alpha component.
    pub fn alpha(): u8 {
        return _.bytes[3];
    }

    /// Check that color is opaque (`alpha == 255`).
    pub fn isOpaque(): bool {
        return _.alpha() == ALPHA_U8_OPAQUE;
    }

    /// Returns a demultiplied color.
    pub fn demultiply(): ColorU8 {
        const alpha_val = _.alpha();
        if (alpha_val == ALPHA_U8_OPAQUE) {
            return ColorU8 { bytes: _.bytes };
        } else if (alpha_val == 0) {
            return ColorU8.fromRgba(0, 0, 0, 0);
        } else {
            const a: f64 = @as(f64, @floatFromInt(alpha_val)) / 255.0;
            return ColorU8.fromRgba(
                saturateU8FromF64(@as(f64, @floatFromInt(_.red())) / a + 0.5),
                saturateU8FromF64(@as(f64, @floatFromInt(_.green())) / a + 0.5),
                saturateU8FromF64(@as(f64, @floatFromInt(_.blue())) / a + 0.5),
                alpha_val,
            );
        }
    }

    pub fn eql(other: PremultipliedColorU8): bool {
        return _.bytes[0] == other.bytes[0]
            && _.bytes[1] == other.bytes[1]
            && _.bytes[2] == other.bytes[2]
            && _.bytes[3] == other.bytes[3];
    }
}

/// An RGBA color value holding four normalized floating point components in `0..=1`.
pub struct Color {
    r: NormalizedF32,
    g: NormalizedF32,
    b: NormalizedF32,
    a: NormalizedF32,

    /// A transparent color.
    pub const TRANSPARENT: Color = Color {
        r: NormalizedF32.ZERO,
        g: NormalizedF32.ZERO,
        b: NormalizedF32.ZERO,
        a: NormalizedF32.ZERO,
    };

    /// A black color.
    pub const BLACK: Color = Color {
        r: NormalizedF32.ZERO,
        g: NormalizedF32.ZERO,
        b: NormalizedF32.ZERO,
        a: NormalizedF32.ONE,
    };

    /// A white color.
    pub const WHITE: Color = Color {
        r: NormalizedF32.ONE,
        g: NormalizedF32.ONE,
        b: NormalizedF32.ONE,
        a: NormalizedF32.ONE,
    };

    /// Creates a new color from 4 components without bounds checks.
    pub static fn fromRgbaUnchecked(r: f32, g: f32, b: f32, a: f32): Color {
        return Color {
            r: NormalizedF32.newClamped(r),
            g: NormalizedF32.newClamped(g),
            b: NormalizedF32.newClamped(b),
            a: NormalizedF32.newClamped(a),
        };
    }

    /// Creates a new color from 4 components in `0..=1`.
    pub static fn fromRgba(r: f32, g: f32, b: f32, a: f32): Color? {
        const nr = NormalizedF32.new(r) orelse return null;
        const ng = NormalizedF32.new(g) orelse return null;
        const nb = NormalizedF32.new(b) orelse return null;
        const na = NormalizedF32.new(a) orelse return null;
        return Color { r: nr, g: ng, b: nb, a: na };
    }

    /// Creates a new color from 4 u8 components (divided by 255).
    pub static fn fromRgba8(r: u8, g: u8, b: u8, a: u8): Color {
        return Color {
            r: NormalizedF32.newU8(r),
            g: NormalizedF32.newU8(g),
            b: NormalizedF32.newU8(b),
            a: NormalizedF32.newU8(a),
        };
    }

    pub fn red(): f32 {
        return _.r.get();
    }

    pub fn green(): f32 {
        return _.g.get();
    }

    pub fn blue(): f32 {
        return _.b.get();
    }

    pub fn alpha(): f32 {
        return _.a.get();
    }

    pub fn setRed(*_, c: f32) {
        _.r = NormalizedF32.newClamped(c);
    }

    pub fn setGreen(*_, c: f32) {
        _.g = NormalizedF32.newClamped(c);
    }

    pub fn setBlue(*_, c: f32) {
        _.b = NormalizedF32.newClamped(c);
    }

    pub fn setAlpha(*_, c: f32) {
        _.a = NormalizedF32.newClamped(c);
    }

    /// Multiplies color's alpha by `opacity` (clamped to `0..=1`).
    pub fn applyOpacity(*_, opacity: f32) {
        _.a = NormalizedF32.newClamped(_.a.get() * bound(opacity, 0.0, 1.0));
    }

    /// Check that color is opaque (`alpha == 1.0`).
    pub fn isOpaque(): bool {
        return _.a.get() == ALPHA_OPAQUE.get();
    }

    /// Converts into a premultiplied color.
    pub fn premultiply(): PremultipliedColor {
        if (_.isOpaque()) {
            return PremultipliedColor {
                r: _.r,
                g: _.g,
                b: _.b,
                a: _.a,
            };
        } else {
            return PremultipliedColor {
                r: NormalizedF32.newClamped(_.r.get() * _.a.get()),
                g: NormalizedF32.newClamped(_.g.get() * _.a.get()),
                b: NormalizedF32.newClamped(_.b.get() * _.a.get()),
                a: _.a,
            };
        }
    }

    /// Converts into `ColorU8`.
    pub fn toColorU8(): ColorU8 {
        const c = colorF32ToU8(_.r, _.g, _.b, _.a);
        return ColorU8.fromRgba(c[0], c[1], c[2], c[3]);
    }

    pub fn eql(other: Color): bool {
        return _.r.get() == other.r.get()
            && _.g.get() == other.g.get()
            && _.b.get() == other.b.get()
            && _.a.get() == other.a.get();
    }
}

/// A premultiplied RGBA color value holding four normalized floating point components.
pub struct PremultipliedColor {
    r: NormalizedF32,
    g: NormalizedF32,
    b: NormalizedF32,
    a: NormalizedF32,

    pub const TRANSPARENT: PremultipliedColor = PremultipliedColor {
        r: NormalizedF32.ZERO,
        g: NormalizedF32.ZERO,
        b: NormalizedF32.ZERO,
        a: NormalizedF32.ZERO,
    };

    pub fn red(): f32 {
        return _.r.get();
    }

    pub fn green(): f32 {
        return _.g.get();
    }

    pub fn blue(): f32 {
        return _.b.get();
    }

    pub fn alpha(): f32 {
        return _.a.get();
    }

    /// Returns a demultiplied color.
    pub fn demultiply(): Color {
        const a = _.a.get();
        if (a == 0.0) {
            return Color.TRANSPARENT;
        } else {
            return Color {
                r: NormalizedF32.newClamped(_.r.get() / a),
                g: NormalizedF32.newClamped(_.g.get() / a),
                b: NormalizedF32.newClamped(_.b.get() / a),
                a: _.a,
            };
        }
    }

    /// Converts into `PremultipliedColorU8`.
    pub fn toColorU8(): PremultipliedColorU8 {
        const c = colorF32ToU8(_.r, _.g, _.b, _.a);
        return PremultipliedColorU8.fromRgbaUnchecked(c[0], c[1], c[2], c[3]);
    }

    pub fn eql(other: PremultipliedColor): bool {
        return _.r.get() == other.r.get()
            && _.g.get() == other.g.get()
            && _.b.get() == other.b.get()
            && _.a.get() == other.a.get();
    }
}

/// The colorspace used to interpret pixel values.
pub enum ColorSpace {
    /// Linear RGB, the default.
    Linear,
    /// Apply a gamma factor of 2.
    Gamma2,
    /// Apply a gamma factor of 2.2 ("simple sRGB").
    SimpleSRGB,
    /// Apply the full sRGB gamma function.
    FullSRGBGamma,

    pub static fn default(): ColorSpace {
        return ColorSpace.Linear;
    }

    pub fn expandChannel(x: NormalizedF32): NormalizedF32 {
        return switch (_) {
            .Linear => x,
            .Gamma2 => NormalizedF32.newClamped(x.get() * x.get()),
            .SimpleSRGB => NormalizedF32.newClamped(approxPowf(x.get(), 2.2)),
            .FullSRGBGamma => {
                const v = x.get();
                const out: f32 = if (v <= 0.04045)
                    v / 12.92
                else
                    approxPowf((v + 0.055) / 1.055, 2.4);
                return NormalizedF32.newClamped(out);
            },
        };
    }

    pub fn expandColor(color: Color): Color {
        return Color {
            r: _.expandChannel(color.r),
            g: _.expandChannel(color.g),
            b: _.expandChannel(color.b),
            a: color.a,
        };
    }

    pub fn compressChannel(x: NormalizedF32): NormalizedF32 {
        return switch (_) {
            .Linear => x,
            .Gamma2 => NormalizedF32.newClamped(@sqrt(x.get())),
            .SimpleSRGB => NormalizedF32.newClamped(approxPowf(x.get(), 0.45454545)),
            .FullSRGBGamma => {
                const v = x.get();
                const out: f32 = if (v <= 0.0031308)
                    v * 12.92
                else
                    approxPowf(v, 0.416666666) * 1.055 - 0.055;
                return NormalizedF32.newClamped(out);
            },
        };
    }

    pub fn expandStage(): Stage? {
        return switch (_) {
            .Linear => null,
            .Gamma2 => Stage.GammaExpand2,
            .SimpleSRGB => Stage.GammaExpand22,
            .FullSRGBGamma => Stage.GammaExpandSrgb,
        };
    }

    pub fn expandDestStage(): Stage? {
        return switch (_) {
            .Linear => null,
            .Gamma2 => Stage.GammaExpandDestination2,
            .SimpleSRGB => Stage.GammaExpandDestination22,
            .FullSRGBGamma => Stage.GammaExpandDestinationSrgb,
        };
    }

    pub fn compressStage(): Stage? {
        return switch (_) {
            .Linear => null,
            .Gamma2 => Stage.GammaCompress2,
            .SimpleSRGB => Stage.GammaCompress22,
            .FullSRGBGamma => Stage.GammaCompressSrgb,
        };
    }
}

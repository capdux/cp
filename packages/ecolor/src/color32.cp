// Compact 32-bit gamma-space premultiplied sRGBA color for ecolor (crates.io/ecolor@0.38.0)
// Mirrors upstream `ecolor/src/color32.rs`.

const std = @import("std");
import { fastRound, mulFracRound, lerpF32 } from "./gamma.cp";
import { Rgba } from "./rgba.cp";

/// Compact 32-bit sRGBA color with premultiplied alpha in gamma space (0..255).
/// An alpha of 0 represents either completely transparent or an additive color.
pub struct Color32 {
    pub bytes: [4]u8,

    // Standard CSS / egui named constants
    pub const TRANSPARENT: Color32 = Color32{ bytes: [0, 0, 0, 0] };
    pub const BLACK: Color32 = Color32{ bytes: [0, 0, 0, 255] };
    pub const DARK_GRAY: Color32 = Color32{ bytes: [96, 96, 96, 255] };
    pub const GRAY: Color32 = Color32{ bytes: [160, 160, 160, 255] };
    pub const LIGHT_GRAY: Color32 = Color32{ bytes: [220, 220, 220, 255] };
    pub const WHITE: Color32 = Color32{ bytes: [255, 255, 255, 255] };

    pub const BROWN: Color32 = Color32{ bytes: [165, 42, 42, 255] };
    pub const DARK_RED: Color32 = Color32{ bytes: [0x8B, 0, 0, 255] };
    pub const RED: Color32 = Color32{ bytes: [255, 0, 0, 255] };
    pub const LIGHT_RED: Color32 = Color32{ bytes: [255, 128, 128, 255] };

    pub const CYAN: Color32 = Color32{ bytes: [0, 255, 255, 255] };
    pub const MAGENTA: Color32 = Color32{ bytes: [255, 0, 255, 255] };
    pub const YELLOW: Color32 = Color32{ bytes: [255, 255, 0, 255] };

    pub const ORANGE: Color32 = Color32{ bytes: [255, 165, 0, 255] };
    pub const LIGHT_YELLOW: Color32 = Color32{ bytes: [255, 255, 0xE0, 255] };
    pub const KHAKI: Color32 = Color32{ bytes: [240, 230, 140, 255] };

    pub const DARK_GREEN: Color32 = Color32{ bytes: [0, 0x64, 0, 255] };
    pub const GREEN: Color32 = Color32{ bytes: [0, 255, 0, 255] };
    pub const LIGHT_GREEN: Color32 = Color32{ bytes: [0x90, 0xEE, 0x90, 255] };

    pub const DARK_BLUE: Color32 = Color32{ bytes: [0, 0, 0x8B, 255] };
    pub const BLUE: Color32 = Color32{ bytes: [0, 0, 255, 255] };
    pub const LIGHT_BLUE: Color32 = Color32{ bytes: [0xAD, 0xD8, 0xE6, 255] };

    pub const PURPLE: Color32 = Color32{ bytes: [0x80, 0, 0x80, 255] };
    pub const GOLD: Color32 = Color32{ bytes: [255, 215, 0, 255] };
    pub const DEBUG_COLOR: Color32 = Color32{ bytes: [0, 200, 0, 128] };
    pub const PLACEHOLDER: Color32 = Color32{ bytes: [64, 254, 0, 128] };

    /// From RGB with alpha = 255 (opaque).
    pub static fn fromRgb(r_in: u8, g_in: u8, b_in: u8): Color32 {
        return Color32{ bytes: [r_in, g_in, b_in, 255] };
    }

    /// From RGB as an additive color (alpha = 0).
    pub static fn fromRgbAdditive(r_in: u8, g_in: u8, b_in: u8): Color32 {
        return Color32{ bytes: [r_in, g_in, b_in, 0] };
    }

    /// From gamma-space sRGBA with premultiplied alpha.
    pub static fn fromRgbaPremultiplied(r_in: u8, g_in: u8, b_in: u8, a_in: u8): Color32 {
        return Color32{ bytes: [r_in, g_in, b_in, a_in] };
    }

    /// From gamma-space sRGBA with separate (unmultiplied) alpha.
    pub static fn fromRgbaUnmultiplied(r_in: u8, g_in: u8, b_in: u8, a_in: u8): Color32 {
        if (a_in == 0) {
            return Color32.TRANSPARENT;
        }
        if (a_in == 255) {
            return Color32.fromRgb(r_in, g_in, b_in);
        }
        return Color32.fromRgbaPremultiplied(
            mulFracRound(r_in, a_in),
            mulFracRound(g_in, a_in),
            mulFracRound(b_in, a_in),
            a_in,
        );
    }

    /// Opaque gray.
    pub static fn fromGray(l: u8): Color32 {
        return Color32{ bytes: [l, l, l, 255] };
    }

    /// Black with the given opacity.
    pub static fn fromBlackAlpha(a_in: u8): Color32 {
        return Color32{ bytes: [0, 0, 0, a_in] };
    }

    /// White with the given opacity (premultiplied).
    pub static fn fromWhiteAlpha(a_in: u8): Color32 {
        return Color32{ bytes: [a_in, a_in, a_in, a_in] };
    }

    /// Additive white (alpha = 0).
    pub static fn fromAdditiveLuminance(l: u8): Color32 {
        return Color32{ bytes: [l, l, l, 0] };
    }

    /// Converts from linear `Rgba` to gamma-space `Color32`.
    pub static fn fromRgba(rgba: Rgba): Color32 {
        return Color32{ bytes: rgba.toSrgbaPremultiplied() };
    }

    /// Converts this `Color32` to linear-space `Rgba`.
    pub fn toRgba(): Rgba {
        return Rgba.fromSrgbaPremultiplied(_.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3]);
    }

    pub fn r(): u8 { return _.bytes[0]; }
    pub fn g(): u8 { return _.bytes[1]; }
    pub fn b(): u8 { return _.bytes[2]; }
    pub fn a(): u8 { return _.bytes[3]; }

    pub fn isOpaque(): bool { return _.bytes[3] == 255; }
    pub fn isAdditive(): bool { return _.bytes[3] == 0; }

    /// Returns an opaque version of this color.
    pub fn toOpaque(): Color32 {
        return Color32.fromRgba(_.toRgba().toOpaque());
    }

    /// Returns an additive version of this color (alpha = 0).
    pub fn additive(): Color32 {
        return Color32{ bytes: [_.bytes[0], _.bytes[1], _.bytes[2], 0] };
    }

    /// Returns `[r, g, b, a]` (premultiplied).
    pub fn toArray(): [4]u8 { return _.bytes; }

    /// Converts to unmultiplied (separate alpha) sRGBA `[r, g, b, a]`.
    pub fn toSrgbaUnmultiplied(): [4]u8 {
        const a_val = _.bytes[3];
        if (a_val == 0 || a_val == 255) {
            return _.bytes;
        }
        const factor: f32 = 255.0 / @as(f32, @floatFromInt(a_val));
        return [
            fastRound(factor * @as(f32, @floatFromInt(_.bytes[0]))),
            fastRound(factor * @as(f32, @floatFromInt(_.bytes[1]))),
            fastRound(factor * @as(f32, @floatFromInt(_.bytes[2]))),
            a_val,
        ];
    }

    /// Fast gamma-space multiplication by `factor` (e.g. 0.5 for half opacity).
    pub fn gammaMultiply(factor: f32): Color32 {
        return Color32{
            bytes: [
                fastRound(@as(f32, @floatFromInt(_.bytes[0])) * factor),
                fastRound(@as(f32, @floatFromInt(_.bytes[1])) * factor),
                fastRound(@as(f32, @floatFromInt(_.bytes[2])) * factor),
                fastRound(@as(f32, @floatFromInt(_.bytes[3])) * factor),
            ],
        };
    }

    /// Fast integer gamma-space multiplication by `factor` in 0..255.
    pub fn gammaMultiplyU8(factor: u8): Color32 {
        const f: u32 = @as(u32, factor);
        return Color32{
            bytes: [
                @intCast((@as(u32, _.bytes[0]) * f + 127) / 255),
                @intCast((@as(u32, _.bytes[1]) * f + 127) / 255),
                @intCast((@as(u32, _.bytes[2]) * f + 127) / 255),
                @intCast((@as(u32, _.bytes[3]) * f + 127) / 255),
            ],
        };
    }

    /// Linear-space multiplication by `factor`.
    pub fn linearMultiply(factor: f32): Color32 {
        return Color32.fromRgba(_.toRgba().multiply(factor));
    }

    /// Normalized gamma-space `[0, 1]` floats without linear conversion.
    pub fn toNormalizedGammaF32(): [4]f32 {
        return [
            @as(f32, @floatFromInt(_.bytes[0])) / 255.0,
            @as(f32, @floatFromInt(_.bytes[1])) / 255.0,
            @as(f32, @floatFromInt(_.bytes[2])) / 255.0,
            @as(f32, @floatFromInt(_.bytes[3])) / 255.0,
        ];
    }

    /// Lerps this color towards `other` by `t` in gamma space.
    pub fn lerpToGamma(other: Color32, t: f32): Color32 {
        return Color32.fromRgbaPremultiplied(
            fastRound(lerpF32(@as(f32, @floatFromInt(_.bytes[0])), @as(f32, @floatFromInt(other.bytes[0])), t)),
            fastRound(lerpF32(@as(f32, @floatFromInt(_.bytes[1])), @as(f32, @floatFromInt(other.bytes[1])), t)),
            fastRound(lerpF32(@as(f32, @floatFromInt(_.bytes[2])), @as(f32, @floatFromInt(other.bytes[2])), t)),
            fastRound(lerpF32(@as(f32, @floatFromInt(_.bytes[3])), @as(f32, @floatFromInt(other.bytes[3])), t)),
        );
    }

    /// Saturating channel-wise addition.
    pub fn add(other: Color32): Color32 {
        return Color32{
            bytes: [
                _.bytes[0] +| other.bytes[0],
                _.bytes[1] +| other.bytes[1],
                _.bytes[2] +| other.bytes[2],
                _.bytes[3] +| other.bytes[3],
            ],
        };
    }

    /// Fast gamma-space component-wise multiplication.
    pub fn mul(other: Color32): Color32 {
        return Color32{
            bytes: [
                fastRound(@as(f32, @floatFromInt(_.bytes[0])) * @as(f32, @floatFromInt(other.bytes[0])) / 255.0),
                fastRound(@as(f32, @floatFromInt(_.bytes[1])) * @as(f32, @floatFromInt(other.bytes[1])) / 255.0),
                fastRound(@as(f32, @floatFromInt(_.bytes[2])) * @as(f32, @floatFromInt(other.bytes[2])) / 255.0),
                fastRound(@as(f32, @floatFromInt(_.bytes[3])) * @as(f32, @floatFromInt(other.bytes[3])) / 255.0),
            ],
        };
    }

    /// Blends `on_top` over `self` in gamma space (Porter-Duff source-over).
    pub fn blend(on_top: Color32): Color32 {
        return _.gammaMultiplyU8(255 - on_top.a()).add(on_top);
    }

    /// Perceptual intensity in `[0, 1]`.
    pub fn intensity(): f32 {
        return (@as(f32, @floatFromInt(_.bytes[0])) * 0.299 +
            @as(f32, @floatFromInt(_.bytes[1])) * 0.587 +
            @as(f32, @floatFromInt(_.bytes[2])) * 0.114) / 255.0;
    }

    /// Exact byte equality.
    pub fn eql(other: Color32): bool {
        return _.bytes[0] == other.bytes[0] &&
            _.bytes[1] == other.bytes[1] &&
            _.bytes[2] == other.bytes[2] &&
            _.bytes[3] == other.bytes[3];
    }
}

/// Grays out / tints `color` halfway towards `target` (used for disabled UI widgets).
pub fn tintColorTowards(color: Color32, target: Color32): Color32 {
    let r = color.r();
    let g = color.g();
    let b = color.b();
    let a = color.a();

    if (a == 0) {
        r /= 2;
        g /= 2;
        b /= 2;
    } else if (a < 170) {
        const div: u8 = @intCast((2 * 255) / @as(i32, a));
        r = r / 2 + target.r() / div;
        g = g / 2 + target.g() / div;
        b = b / 2 + target.b() / div;
        a /= 2;
    } else {
        r = r / 2 + target.r() / 2;
        g = g / 2 + target.g() / 2;
        b = b / 2 + target.b() / 2;
    }
    return Color32.fromRgbaPremultiplied(r, g, b, a);
}

// Linear-space premultiplied RGBA color for ecolor (crates.io/ecolor@0.38.0)
// Mirrors upstream `ecolor/src/rgba.rs`.

const std = @import("std");
import {
    fastRound,
    lerpF32,
    linearF32FromGammaU8,
    linearF32FromLinearU8,
    gammaU8FromLinearF32,
    linearU8FromLinearF32,
    linearFromGamma,
} from "./gamma.cp";

/// 0-1 linear space `RGBA` color with premultiplied alpha.
pub struct Rgba {
    pub channels: [4]f32,

    pub const TRANSPARENT: Rgba = Rgba{ channels: [0.0, 0.0, 0.0, 0.0] };
    pub const BLACK: Rgba = Rgba{ channels: [0.0, 0.0, 0.0, 1.0] };
    pub const WHITE: Rgba = Rgba{ channels: [1.0, 1.0, 1.0, 1.0] };
    pub const RED: Rgba = Rgba{ channels: [1.0, 0.0, 0.0, 1.0] };
    pub const GREEN: Rgba = Rgba{ channels: [0.0, 1.0, 0.0, 1.0] };
    pub const BLUE: Rgba = Rgba{ channels: [0.0, 0.0, 1.0, 1.0] };

    /// Creates a linear premultiplied `Rgba` color.
    pub static fn fromRgbaPremultiplied(r_in: f32, g_in: f32, b_in: f32, a_in: f32): Rgba {
        return Rgba{ channels: [r_in, g_in, b_in, a_in] };
    }

    /// Creates a linear `Rgba` color from unmultiplied components.
    pub static fn fromRgbaUnmultiplied(r_in: f32, g_in: f32, b_in: f32, a_in: f32): Rgba {
        return Rgba{ channels: [r_in * a_in, g_in * a_in, b_in * a_in, a_in] };
    }

    /// Opaque linear RGB color.
    pub static fn fromRgb(r_in: f32, g_in: f32, b_in: f32): Rgba {
        return Rgba{ channels: [r_in, g_in, b_in, 1.0] };
    }

    /// Opaque linear grayscale color.
    pub static fn fromGray(l: f32): Rgba {
        return Rgba{ channels: [l, l, l, 1.0] };
    }

    /// Linear luminance with separate alpha (premultiplied internally).
    pub static fn fromLuminanceAlpha(l: f32, a_in: f32): Rgba {
        return Rgba{ channels: [l * a_in, l * a_in, l * a_in, a_in] };
    }

    /// Transparent black with opacity `a_in`.
    pub static fn fromBlackAlpha(a_in: f32): Rgba {
        return Rgba{ channels: [0.0, 0.0, 0.0, a_in] };
    }

    /// Transparent white with opacity `a_in` (premultiplied).
    pub static fn fromWhiteAlpha(a_in: f32): Rgba {
        return Rgba{ channels: [a_in, a_in, a_in, a_in] };
    }

    /// Additive linear white (alpha = 0).
    pub static fn fromAdditiveLuminance(l: f32): Rgba {
        return Rgba{ channels: [l, l, l, 0.0] };
    }

    /// Converts from gamma-space premultiplied sRGBA bytes `[r_in, g_in, b_in, a_in]`.
    pub static fn fromSrgbaPremultiplied(r_in: u8, g_in: u8, b_in: u8, a_in: u8): Rgba {
        if (a_in == 0) {
            return Rgba{
                channels: [
                    linearF32FromGammaU8(r_in),
                    linearF32FromGammaU8(g_in),
                    linearF32FromGammaU8(b_in),
                    0.0,
                ],
            };
        }
        const af = linearF32FromLinearU8(a_in);
        return Rgba{
            channels: [
                linearFromGamma(@as(f32, @floatFromInt(r_in)) / (255.0 * af)) * af,
                linearFromGamma(@as(f32, @floatFromInt(g_in)) / (255.0 * af)) * af,
                linearFromGamma(@as(f32, @floatFromInt(b_in)) / (255.0 * af)) * af,
                af,
            ],
        };
    }

    /// Converts from gamma-space unmultiplied sRGBA bytes `[r_in, g_in, b_in, a_in]`.
    pub static fn fromSrgbaUnmultiplied(r_in: u8, g_in: u8, b_in: u8, a_in: u8): Rgba {
        const af = linearF32FromLinearU8(a_in);
        return Rgba{
            channels: [
                linearF32FromGammaU8(r_in) * af,
                linearF32FromGammaU8(g_in) * af,
                linearF32FromGammaU8(b_in) * af,
                af,
            ],
        };
    }

    /// Red channel (premultiplied, linear).
    pub fn r(): f32 { return _.channels[0]; }
    /// Green channel (premultiplied, linear).
    pub fn g(): f32 { return _.channels[1]; }
    /// Blue channel (premultiplied, linear).
    pub fn b(): f32 { return _.channels[2]; }
    /// Alpha channel (linear).
    pub fn a(): f32 { return _.channels[3]; }

    /// Returns the raw `[r, g, b, a]` array.
    pub fn toArray(): [4]f32 { return _.channels; }

    /// Returns an opaque version of this color (unmultiplying alpha if needed).
    pub fn toOpaque(): Rgba {
        const a_val = _.channels[3];
        if (a_val == 0.0) {
            return Rgba{ channels: [_.channels[0], _.channels[1], _.channels[2], 1.0] };
        }
        return Rgba{
            channels: [
                _.channels[0] / a_val,
                _.channels[1] / a_val,
                _.channels[2] / a_val,
                1.0,
            ],
        };
    }

    /// Multiplies all 4 channels by `factor` (linear alpha/opacity scaling).
    pub fn multiply(factor: f32): Rgba {
        return Rgba{
            channels: [
                _.channels[0] * factor,
                _.channels[1] * factor,
                _.channels[2] * factor,
                _.channels[3] * factor,
            ],
        };
    }

    /// Returns true if alpha >= 1.0.
    pub fn isOpaque(): bool {
        return _.channels[3] >= 1.0;
    }

    /// Returns true if alpha == 0.0 (additive or transparent).
    pub fn isAdditive(): bool {
        return _.channels[3] == 0.0;
    }

    /// Perceptual luminance intensity in linear space.
    pub fn intensity(): f32 {
        return 0.3 * _.channels[0] + 0.59 * _.channels[1] + 0.11 * _.channels[2];
    }

    /// Converts to gamma-space premultiplied sRGBA bytes `[r, g, b, a]`.
    pub fn toSrgbaPremultiplied(): [4]u8 {
        const r_val = _.channels[0];
        const g_val = _.channels[1];
        const b_val = _.channels[2];
        const a_val = _.channels[3];
        if (a_val == 0.0) {
            return [
                gammaU8FromLinearF32(r_val),
                gammaU8FromLinearF32(g_val),
                gammaU8FromLinearF32(b_val),
                0,
            ];
        }
        return [
            fastRound(@as(f32, @floatFromInt(gammaU8FromLinearF32(r_val / a_val))) * a_val),
            fastRound(@as(f32, @floatFromInt(gammaU8FromLinearF32(g_val / a_val))) * a_val),
            fastRound(@as(f32, @floatFromInt(gammaU8FromLinearF32(b_val / a_val))) * a_val),
            linearU8FromLinearF32(a_val),
        ];
    }

    /// Converts to gamma-space unmultiplied sRGBA bytes `[r, g, b, a]`.
    pub fn toSrgbaUnmultiplied(): [4]u8 {
        const r_val = _.channels[0];
        const g_val = _.channels[1];
        const b_val = _.channels[2];
        const a_val = _.channels[3];
        if (a_val == 0.0) {
            return [
                gammaU8FromLinearF32(r_val),
                gammaU8FromLinearF32(g_val),
                gammaU8FromLinearF32(b_val),
                0,
            ];
        }
        return [
            gammaU8FromLinearF32(r_val / a_val),
            gammaU8FromLinearF32(g_val / a_val),
            gammaU8FromLinearF32(b_val / a_val),
            linearU8FromLinearF32(a_val),
        ];
    }

    /// Component-wise addition.
    pub fn add(other: Rgba): Rgba {
        return Rgba{
            channels: [
                _.channels[0] + other.channels[0],
                _.channels[1] + other.channels[1],
                _.channels[2] + other.channels[2],
                _.channels[3] + other.channels[3],
            ],
        };
    }

    /// Component-wise multiplication.
    pub fn mul(other: Rgba): Rgba {
        return Rgba{
            channels: [
                _.channels[0] * other.channels[0],
                _.channels[1] * other.channels[1],
                _.channels[2] * other.channels[2],
                _.channels[3] * other.channels[3],
            ],
        };
    }

    /// Linear interpolation towards `other` by `t`.
    pub fn lerp(other: Rgba, t: f32): Rgba {
        return Rgba{
            channels: [
                lerpF32(_.channels[0], other.channels[0], t),
                lerpF32(_.channels[1], other.channels[1], t),
                lerpF32(_.channels[2], other.channels[2], t),
                lerpF32(_.channels[3], other.channels[3], t),
            ],
        };
    }

    /// Exact float equality.
    pub fn eql(other: Rgba): bool {
        return _.channels[0] == other.channels[0] &&
            _.channels[1] == other.channels[1] &&
            _.channels[2] == other.channels[2] &&
            _.channels[3] == other.channels[3];
    }

    /// Approximate equality within `eps` per channel.
    pub fn approxEql(other: Rgba, eps: f32): bool {
        return @abs(_.channels[0] - other.channels[0]) <= eps &&
            @abs(_.channels[1] - other.channels[1]) <= eps &&
            @abs(_.channels[2] - other.channels[2]) <= eps &&
            @abs(_.channels[3] - other.channels[3]) <= eps;
    }
}

// Color interoperability types mirroring upstream `ecolor/src/cint_impl.rs`
// Provides `EncodedSrgbU8`, `EncodedSrgbF32`, `LinearSrgbF32`, `AlphaSrgbU8`,
// `AlphaLinearF32`, `PremultipliedSrgbU8`, and `PremultipliedLinearF32`.

const std = @import("std");
import {
    linearF32FromGammaU8,
    gammaU8FromLinearF32,
    linearF32FromLinearU8,
    linearU8FromLinearF32,
    linearFromGamma,
    gammaFromLinear,
} from "./gamma.cp";
import { Rgba } from "./rgba.cp";
import { Color32 } from "./color32.cp";

/// Encoded sRGB triple in `u8` (0..255).
pub struct EncodedSrgbU8 {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn fromColor32(c: Color32): EncodedSrgbU8 {
        const u = c.toSrgbaUnmultiplied();
        return EncodedSrgbU8{ r: u[0], g: u[1], b: u[2] };
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgb(_.r, _.g, _.b);
    }

    pub fn toLinear(): LinearSrgbF32 {
        return LinearSrgbF32{
            r: linearF32FromGammaU8(_.r),
            g: linearF32FromGammaU8(_.g),
            b: linearF32FromGammaU8(_.b),
        };
    }

    pub fn toRgba(): Rgba {
        return Rgba.fromSrgbaUnmultiplied(_.r, _.g, _.b, 255);
    }
}

/// Encoded sRGB triple in `f32` (0..1, gamma-encoded).
pub struct EncodedSrgbF32 {
    pub r: f32,
    pub g: f32,
    pub b: f32,

    pub static fn fromLinear(lin: LinearSrgbF32): EncodedSrgbF32 {
        return EncodedSrgbF32{
            r: gammaFromLinear(lin.r),
            g: gammaFromLinear(lin.g),
            b: gammaFromLinear(lin.b),
        };
    }

    pub fn toLinear(): LinearSrgbF32 {
        return LinearSrgbF32{
            r: linearFromGamma(_.r),
            g: linearFromGamma(_.g),
            b: linearFromGamma(_.b),
        };
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgba(_.toLinear().toRgba());
    }
}

/// Linear sRGB triple in `f32` (0..1).
pub struct LinearSrgbF32 {
    pub r: f32,
    pub g: f32,
    pub b: f32,

    pub static fn fromRgba(c: Rgba): LinearSrgbF32 {
        const op = c.toOpaque();
        return LinearSrgbF32{ r: op.r(), g: op.g(), b: op.b() };
    }

    pub static fn fromColor32(c: Color32): LinearSrgbF32 {
        return LinearSrgbF32.fromRgba(c.toRgba());
    }

    pub fn toRgba(): Rgba {
        return Rgba.fromRgb(_.r, _.g, _.b);
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgba(_.toRgba());
    }

    pub fn toEncodedU8(): EncodedSrgbU8 {
        return EncodedSrgbU8{
            r: gammaU8FromLinearF32(_.r),
            g: gammaU8FromLinearF32(_.g),
            b: gammaU8FromLinearF32(_.b),
        };
    }
}

/// Unmultiplied alpha + encoded sRGB in `u8` (mirrors `cint::Alpha<EncodedSrgb<u8>>`).
pub struct AlphaSrgbU8 {
    pub color: EncodedSrgbU8,
    pub alpha: u8,

    pub static fn fromColor32(c: Color32): AlphaSrgbU8 {
        const u = c.toSrgbaUnmultiplied();
        return AlphaSrgbU8{
            color: EncodedSrgbU8{ r: u[0], g: u[1], b: u[2] },
            alpha: u[3],
        };
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgbaUnmultiplied(_.color.r, _.color.g, _.color.b, _.alpha);
    }

    pub fn toRgba(): Rgba {
        return Rgba.fromSrgbaUnmultiplied(_.color.r, _.color.g, _.color.b, _.alpha);
    }
}

/// Premultiplied alpha + encoded sRGB in `u8` (mirrors `cint::PremultipliedAlpha<EncodedSrgb<u8>>`).
pub struct PremultipliedSrgbU8 {
    pub color: EncodedSrgbU8,
    pub alpha: u8,

    pub static fn fromColor32(c: Color32): PremultipliedSrgbU8 {
        return PremultipliedSrgbU8{
            color: EncodedSrgbU8{ r: c.r(), g: c.g(), b: c.b() },
            alpha: c.a(),
        };
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgbaPremultiplied(_.color.r, _.color.g, _.color.b, _.alpha);
    }
}

/// Unmultiplied alpha + linear sRGB in `f32` (mirrors `cint::Alpha<LinearSrgb<f32>>`).
pub struct AlphaLinearF32 {
    pub color: LinearSrgbF32,
    pub alpha: f32,

    pub static fn fromRgba(c: Rgba): AlphaLinearF32 {
        const op = c.toOpaque();
        return AlphaLinearF32{
            color: LinearSrgbF32{ r: op.r(), g: op.g(), b: op.b() },
            alpha: c.a(),
        };
    }

    pub fn toRgba(): Rgba {
        return Rgba.fromRgbaUnmultiplied(_.color.r, _.color.g, _.color.b, _.alpha);
    }

    pub fn toColor32(): Color32 {
        return Color32.fromRgba(_.toRgba());
    }
}

/// Premultiplied alpha + linear sRGB in `f32` (mirrors `cint::PremultipliedAlpha<LinearSrgb<f32>>`).
pub struct PremultipliedLinearF32 {
    pub color: LinearSrgbF32,
    pub alpha: f32,

    pub static fn fromRgba(c: Rgba): PremultipliedLinearF32 {
        return PremultipliedLinearF32{
            color: LinearSrgbF32{ r: c.r(), g: c.g(), b: c.b() },
            alpha: c.a(),
        };
    }

    pub fn toRgba(): Rgba {
        return Rgba.fromRgbaPremultiplied(_.color.r, _.color.g, _.color.b, _.alpha);
    }

    pub fn toAlphaU8(): u8 {
        return linearU8FromLinearF32(_.alpha);
    }

    pub static fn alphaFromU8(a_u8: u8): f32 {
        return linearF32FromLinearU8(a_u8);
    }
}

// Source: crates.io/ecolor@0.38.0 (https://github.com/emilk/egui, MIT OR Apache-2.0) | Upstream LOC: 1575 -> CP LOC: 1338 (85.0%)
//
// egui color conversions and types: compact gamma-space premultiplied `Color32`,
// linear-space premultiplied `Rgba`, `Hsva`, perceptually-even `HsvaGamma`,
// CSS Color 4 `HexColor` / `hexColor`, and sRGB <-> linear transfer math.

const std = @import("std");
import * as gamma_mod from "./gamma.cp";
import * as rgba_mod from "./rgba.cp";
import * as color32_mod from "./color32.cp";
import * as hsva_mod from "./hsva.cp";
import * as hex_mod from "./hex_color.cp";
import * as cint_mod from "./cint_impl.cp";

// Gamma / sRGB transfer functions
pub const fastRound = gamma_mod.fastRound;
pub const mulFracRound = gamma_mod.mulFracRound;
pub const lerpF32 = gamma_mod.lerpF32;
pub const linearF32FromGammaU8 = gamma_mod.linearF32FromGammaU8;
pub const linearF32FromLinearU8 = gamma_mod.linearF32FromLinearU8;
pub const gammaU8FromLinearF32 = gamma_mod.gammaU8FromLinearF32;
pub const linearU8FromLinearF32 = gamma_mod.linearU8FromLinearF32;
pub const linearFromGamma = gamma_mod.linearFromGamma;
pub const gammaFromLinear = gamma_mod.gammaFromLinear;

// Core color types
pub const Rgba = rgba_mod.Rgba;
pub const Color32 = color32_mod.Color32;
pub const tintColorTowards = color32_mod.tintColorTowards;

// HSVA & HsvaGamma
pub const Hsv = hsva_mod.Hsv;
pub const Hsva = hsva_mod.Hsva;
pub const HsvaGamma = hsva_mod.HsvaGamma;
pub const hsvFromRgb = hsva_mod.hsvFromRgb;
pub const rgbFromHsv = hsva_mod.rgbFromHsv;

// HexColor & hexColor
pub const ParseHexColorError = hex_mod.ParseHexColorError;
pub const HexColorKind = hex_mod.HexColorKind;
pub const HexColor = hex_mod.HexColor;
pub const color32FromHex = hex_mod.color32FromHex;
pub const hexColor = hex_mod.hexColor;
pub const color32ToHex = hex_mod.color32ToHex;

// Color interop types (cint)
pub const EncodedSrgbU8 = cint_mod.EncodedSrgbU8;
pub const EncodedSrgbF32 = cint_mod.EncodedSrgbF32;
pub const LinearSrgbF32 = cint_mod.LinearSrgbF32;
pub const AlphaSrgbU8 = cint_mod.AlphaSrgbU8;
pub const PremultipliedSrgbU8 = cint_mod.PremultipliedSrgbU8;
pub const AlphaLinearF32 = cint_mod.AlphaLinearF32;
pub const PremultipliedLinearF32 = cint_mod.PremultipliedLinearF32;

// ---------------------------------------------------------------------------
// High-level Conversion & Color-Space Interop Helpers (cint-style interop)
// ---------------------------------------------------------------------------

/// Linear RGB triple (unmultiplied, 0..1).
pub struct LinearRgb {
    pub r: f32,
    pub g: f32,
    pub b: f32,

    pub static fn fromRgba(c: Rgba): LinearRgb {
        const op = c.toOpaque();
        return LinearRgb{ r: op.r(), g: op.g(), b: op.b() };
    }

    pub fn toRgba(alpha: f32): Rgba {
        return Rgba.fromRgbaUnmultiplied(_.r, _.g, _.b, alpha);
    }
}

/// Non-linear sRGB byte triple (unmultiplied, 0..255).
pub struct EncodedSrgb {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn fromColor32(c: Color32): EncodedSrgb {
        const u = c.toSrgbaUnmultiplied();
        return EncodedSrgb{ r: u[0], g: u[1], b: u[2] };
    }

    pub fn toColor32(alpha: u8): Color32 {
        return Color32.fromRgbaUnmultiplied(_.r, _.g, _.b, alpha);
    }
}

/// Computes the WCAG relative luminance of a `Color32` in `[0, 1]`.
pub fn relativeLuminance(c: Color32): f32 {
    const lin = c.toRgba().toOpaque();
    return 0.2126 * lin.r() + 0.7152 * lin.g() + 0.0722 * lin.b();
}

/// Computes the WCAG 2.1 contrast ratio between two `Color32` colors in `[1.0, 21.0]`.
pub fn contrastRatio(a: Color32, b: Color32): f32 {
    const la = relativeLuminance(a);
    const lb = relativeLuminance(b);
    const lighter = @max(la, lb);
    const darker = @min(la, lb);
    return (lighter + 0.05) / (darker + 0.05);
}

/// Premultiplied sRGBA conversion helper from `Color32` to `Rgba`.
pub fn rgbaFromColor32(c: Color32): Rgba {
    return c.toRgba();
}

/// Premultiplied sRGBA conversion helper from `Rgba` to `Color32`.
pub fn color32FromRgba(c: Rgba): Color32 {
    return Color32.fromRgba(c);
}

/// Computes a 256-entry sRGB u8 -> linear f32 lookup table at runtime.
pub fn buildSrgbToLinearLut(): [256]f32 {
    let lut: [256]f32 = undefined;
    for (i of 0..256) {
        lut[i] = linearF32FromGammaU8(@intCast(i));
    }
    return lut;
}

// Ported 1:1 from tiny-skia@0.12.0 `src/blend_mode.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { Stage } from "./pipeline/stage.cp";

/// A blending mode.
pub enum BlendMode {
    /// Replaces destination with zero: fully transparent.
    Clear,
    /// Replaces destination.
    Source,
    /// Preserves destination.
    Destination,
    /// Source over destination.
    SourceOver,
    /// Destination over source.
    DestinationOver,
    /// Source trimmed inside destination.
    SourceIn,
    /// Destination trimmed by source.
    DestinationIn,
    /// Source trimmed outside destination.
    SourceOut,
    /// Destination trimmed outside source.
    DestinationOut,
    /// Source inside destination blended with destination.
    SourceAtop,
    /// Destination inside source blended with source.
    DestinationAtop,
    /// Each of source and destination trimmed outside the other.
    Xor,
    /// Sum of colors.
    Plus,
    /// Product of premultiplied colors; darkens destination.
    Modulate,
    /// Multiply inverse of pixels, inverting result; brightens destination.
    Screen,
    /// Multiply or screen, depending on destination.
    Overlay,
    /// Darker of source and destination.
    Darken,
    /// Lighter of source and destination.
    Lighten,
    /// Brighten destination to reflect source.
    ColorDodge,
    /// Darken destination to reflect source.
    ColorBurn,
    /// Multiply or screen, depending on source.
    HardLight,
    /// Lighten or darken, depending on source.
    SoftLight,
    /// Subtract darker from lighter with higher contrast.
    Difference,
    /// Subtract darker from lighter with lower contrast.
    Exclusion,
    /// Multiply source with destination, darkening image.
    Multiply,
    /// Hue of source with saturation and luminosity of destination.
    Hue,
    /// Saturation of source with hue and luminosity of destination.
    Saturation,
    /// Hue and saturation of source with luminosity of destination.
    Color,
    /// Luminosity of source with hue and saturation of destination.
    Luminosity,

    pub static fn default(): BlendMode {
        return BlendMode.SourceOver;
    }

    pub fn shouldPreScaleCoverage(): bool {
        return switch (_) {
            .Destination,
            .DestinationOver,
            .Plus,
            .DestinationOut,
            .SourceAtop,
            .SourceOver,
            .Xor => true,
            else => false,
        };
    }

    pub fn toStage(): Stage? {
        return switch (_) {
            .Clear => Stage.Clear,
            .Source => null,
            .Destination => Stage.MoveDestinationToSource,
            .SourceOver => Stage.SourceOver,
            .DestinationOver => Stage.DestinationOver,
            .SourceIn => Stage.SourceIn,
            .DestinationIn => Stage.DestinationIn,
            .SourceOut => Stage.SourceOut,
            .DestinationOut => Stage.DestinationOut,
            .SourceAtop => Stage.SourceAtop,
            .DestinationAtop => Stage.DestinationAtop,
            .Xor => Stage.Xor,
            .Plus => Stage.Plus,
            .Modulate => Stage.Modulate,
            .Screen => Stage.Screen,
            .Overlay => Stage.Overlay,
            .Darken => Stage.Darken,
            .Lighten => Stage.Lighten,
            .ColorDodge => Stage.ColorDodge,
            .ColorBurn => Stage.ColorBurn,
            .HardLight => Stage.HardLight,
            .SoftLight => Stage.SoftLight,
            .Difference => Stage.Difference,
            .Exclusion => Stage.Exclusion,
            .Multiply => Stage.Multiply,
            .Hue => Stage.Hue,
            .Saturation => Stage.Saturation,
            .Color => Stage.Color,
            .Luminosity => Stage.Luminosity,
        };
    }
}

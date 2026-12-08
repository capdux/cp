// Ported 1:1 from tiny-skia@0.12.0 `src/painter.rs` (FillRule & Paint)
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { BlendMode } from "./blend_mode.cp";
import { Color, ColorSpace } from "./color.cp";
import { Shader } from "./shaders/mod.cp";

/// A path filling rule.
pub enum FillRule {
    /// Specifies that "inside" is computed by a non-zero sum of signed edge crossings.
    Winding,
    /// Specifies that "inside" is computed by an odd number of edge crossings.
    EvenOdd,

    pub static fn default(): FillRule {
        return FillRule.Winding;
    }
}

/// Controls how a shape should be painted.
pub struct Paint {
    /// A paint shader. Default: black color.
    pub shader: Shader,
    /// Paint blending mode. Default: SourceOver.
    pub blend_mode: BlendMode,
    /// Enables anti-aliased painting. Default: true.
    pub anti_alias: bool,
    /// Forces the high quality/precision rendering pipeline. Default: false.
    pub force_hq_pipeline: bool,
    /// The colorspace in which colors are blended. Default: Linear.
    pub colorspace: ColorSpace,

    pub static fn default(): Paint {
        return Paint {
            shader: Shader.solidColor(Color.BLACK),
            blend_mode: BlendMode.SourceOver,
            anti_alias: true,
            force_hq_pipeline: false,
            colorspace: ColorSpace.Linear,
        };
    }

    /// Sets a paint source to a solid color.
    pub fn setColor(*_, color: Color) {
        _.shader = Shader.solidColor(color);
    }

    /// Sets a paint source to a solid RGBA8 color.
    pub fn setColorRgba8(*_, r: u8, g: u8, b: u8, a: u8) {
        _.setColor(Color.fromRgba8(r, g, b, a));
    }

    /// Checks that the paint source is a solid color.
    pub fn isSolidColor(): bool {
        return _.shader.isSolidColor();
    }
}

// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/pattern.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { NormalizedF32, Transform } from "tiny-skia-path";
import { BlendMode } from "../blend_mode.cp";
import { ColorSpace } from "../color.cp";
import { RasterPipelineBuilder, SamplerCtx, TileCtx } from "../pipeline/ctx.cp";
import { SpreadMode, Stage } from "../pipeline/stage.cp";
import { PixmapRef } from "../pixmap.cp";

/// Controls how much filtering to do when transforming images.
pub enum FilterQuality {
    /// Nearest-neighbor. Low quality, fastest.
    Nearest,
    /// Bilinear filtering.
    Bilinear,
    /// Bicubic filtering. High quality.
    Bicubic,
}

/// Controls how a pixmap should be blended.
pub struct PixmapPaint {
    pub opacity: f32,
    pub blend_mode: BlendMode,
    pub quality: FilterQuality,

    pub static fn default(): PixmapPaint {
        return PixmapPaint {
            opacity: 1.0,
            blend_mode: BlendMode.SourceOver,
            quality: FilterQuality.Nearest,
        };
    }
}

/// A pattern shader backed by a `PixmapRef`.
pub struct Pattern {
    pub pixmap: PixmapRef,
    pub quality: FilterQuality,
    pub spread_mode: SpreadMode,
    pub opacity: NormalizedF32,
    pub transform: Transform,

    pub static fn new(
        pixmap: PixmapRef,
        spread_mode: SpreadMode,
        quality: FilterQuality,
        opacity: f32,
        transform: Transform,
    ): Pattern {
        return Pattern {
            pixmap: pixmap,
            spread_mode: spread_mode,
            quality: quality,
            opacity: NormalizedF32.newClamped(opacity),
            transform: transform,
        };
    }

    pub fn pushStages(cs: ColorSpace, p: *RasterPipelineBuilder): bool {
        const ts = _.transform.invert() orelse return false;

        p.push(Stage.SeedShader);
        p.pushTransform(ts);

        let quality = _.quality;
        if (ts.isIdentity() || ts.isTranslate()) {
            quality = FilterQuality.Nearest;
        }
        if (quality == FilterQuality.Bilinear) {
            if (ts.isTranslate() && ts.tx == @trunc(ts.tx) && ts.ty == @trunc(ts.ty)) {
                quality = FilterQuality.Nearest;
            }
        }

        const fw: f32 = @floatFromInt(_.pixmap.width());
        const fh: f32 = @floatFromInt(_.pixmap.height());

        switch (quality) {
            .Nearest => {
                p.ctx.limit_x = TileCtx { scale: fw, inv_scale: 1.0 / fw };
                p.ctx.limit_y = TileCtx { scale: fh, inv_scale: 1.0 / fh };
                switch (_.spread_mode) {
                    .Pad => {},
                    .Repeat => p.push(Stage.Repeat),
                    .Reflect => p.push(Stage.Reflect),
                }
                p.push(Stage.Gather);
            },
            .Bilinear => {
                p.ctx.sampler = SamplerCtx {
                    spread_mode: _.spread_mode,
                    inv_width: 1.0 / fw,
                    inv_height: 1.0 / fh,
                };
                p.push(Stage.Bilinear);
            },
            .Bicubic => {
                p.ctx.sampler = SamplerCtx {
                    spread_mode: _.spread_mode,
                    inv_width: 1.0 / fw,
                    inv_height: 1.0 / fh,
                };
                p.push(Stage.Bicubic);
                p.push(Stage.Clamp0);
                p.push(Stage.ClampA);
            },
        }

        if (_.opacity.get() != 1.0) {
            p.ctx.current_coverage = _.opacity.get();
            p.push(Stage.Scale1Float);
        }

        if (stage := cs.expandStage()) {
            p.push(stage);
        }

        return true;
    }
}

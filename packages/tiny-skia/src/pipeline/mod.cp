// Ported 1:1 from tiny-skia@0.12.0 `src/pipeline/mod.rs`
// Copyright 2016 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { ScreenIntRect } from "../geom.cp";
import { PixmapRef, SubPixmapMut } from "../pixmap.cp";
import {
    AAMaskCtx,
    Context,
    EvenlySpaced2StopGradientCtx,
    GradientColor,
    GradientCtx,
    MAX_STAGES,
    MaskCtx,
    RasterPipelineBuilder,
    SamplerCtx,
    TileCtx,
    TwoPointConicalGradientCtx,
    UniformColorCtx,
} from "./ctx.cp";
import * as highp from "./highp.cp";
import * as lowp from "./lowp.cp";
import { SpreadMode, Stage, STAGES_COUNT } from "./stage.cp";

export {
    Stage,
    STAGES_COUNT,
    SpreadMode,
    AAMaskCtx,
    MaskCtx,
    SamplerCtx,
    UniformColorCtx,
    GradientColor,
    EvenlySpaced2StopGradientCtx,
    GradientCtx,
    TwoPointConicalGradientCtx,
    TileCtx,
    Context,
    RasterPipelineBuilder,
};

pub enum RasterPipelineKind {
    High,
    Low,
}

pub struct RasterPipeline {
    pub kind: RasterPipelineKind,
    pub stages: [32]Stage,
    pub stage_len: usize,
    pub ctx: Context,

    pub static fn compile(builder: RasterPipelineBuilder): RasterPipeline {
        if (builder.stage_len == 0) {
            return RasterPipeline {
                kind: RasterPipelineKind.High,
                stages: [Stage.Clear; 32],
                stage_len: 0,
                ctx: Context.default(),
            };
        }

        let is_lowp_compatible = true;
        let i: usize = 0;
        while (i < builder.stage_len) {
            if (!lowp.isStageSupported(builder.stages[i])) {
                is_lowp_compatible = false;
                break;
            }
            i += 1;
        }

        const kind: RasterPipelineKind = if (builder.force_hq_pipeline || !is_lowp_compatible)
            RasterPipelineKind.High
        else
            RasterPipelineKind.Low;

        return RasterPipeline {
            kind: kind,
            stages: builder.stages,
            stage_len: builder.stage_len,
            ctx: builder.ctx,
        };
    }

    pub fn isEmpty(): bool {
        return _.stage_len == 0;
    }

    pub fn run(
        *_,
        rect: ScreenIntRect,
        aa_mask_ctx: AAMaskCtx,
        mask_ctx: MaskCtx,
        pixmap_src: PixmapRef,
        pixmap_dst: *SubPixmapMut,
    ) {
        if (_.stage_len == 0) return;
        const sl = _.stages[0.._.stage_len];
        switch (_.kind) {
            .High => {
                highp.start(sl, rect, aa_mask_ctx, mask_ctx, &_.ctx, pixmap_src, pixmap_dst);
            },
            .Low => {
                lowp.start(sl, rect, aa_mask_ctx, mask_ctx, &_.ctx, pixmap_dst);
            },
        }
    }
}

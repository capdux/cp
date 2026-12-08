// Ported 1:1 from tiny-skia@0.12.0 `src/pipeline/mod.rs` (Pipeline Context & Builder)
// Copyright 2016 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { NormalizedF32, Transform } from "tiny-skia-path";
import { Color, PremultipliedColor } from "../color.cp";
import { U32x8 } from "../wide/u32x8_t.cp";
import { SpreadMode, Stage } from "./stage.cp";

pub const MAX_STAGES: usize = 32;
pub const MAX_GRADIENT_STOPS: usize = 64;

pub struct AAMaskCtx {
    pub pixels: [2]u8,
    pub stride: u32,
    pub shift: usize,

    pub static fn default(): AAMaskCtx {
        return AAMaskCtx {
            pixels: [0, 0],
            stride: 0,
            shift: 0,
        };
    }

    pub fn copyAtXy(dx: usize, dy: usize, tail: usize): [2]u8 {
        const off_total = @as(usize, _.stride) * dy + dx;
        if (off_total < _.shift) return [0, 0];
        const offset = off_total - _.shift;
        if (offset == 0 && tail == 1) return [_.pixels[0], 0];
        if (offset == 0 && tail == 2) return [_.pixels[0], _.pixels[1]];
        if (offset == 1 && tail == 1) return [_.pixels[1], 0];
        return [0, 0];
    }
}

pub struct MaskCtx {
    pub data: []const u8,
    pub real_width: u32,

    pub static fn default(): MaskCtx {
        const empty: []const u8 = "";
        return MaskCtx {
            data: empty,
            real_width: 0,
        };
    }

    pub fn offset(dx: usize, dy: usize): usize {
        return @as(usize, _.real_width) * dy + dx;
    }
}

pub struct SamplerCtx {
    pub spread_mode: SpreadMode,
    pub inv_width: f32,
    pub inv_height: f32,

    pub static fn default(): SamplerCtx {
        return SamplerCtx {
            spread_mode: SpreadMode.Pad,
            inv_width: 0.0,
            inv_height: 0.0,
        };
    }
}

pub struct UniformColorCtx {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
    pub rgba: [4]u16,

    pub static fn default(): UniformColorCtx {
        return UniformColorCtx {
            r: 0.0,
            g: 0.0,
            b: 0.0,
            a: 0.0,
            rgba: [0, 0, 0, 0],
        };
    }
}

pub struct GradientColor {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,

    pub static fn default(): GradientColor {
        return GradientColor { r: 0.0, g: 0.0, b: 0.0, a: 0.0 };
    }

    pub static fn new(r: f32, g: f32, b: f32, a: f32): GradientColor {
        return GradientColor { r: r, g: g, b: b, a: a };
    }

    pub static fn fromColor(c: Color): GradientColor {
        return GradientColor {
            r: c.red(),
            g: c.green(),
            b: c.blue(),
            a: c.alpha(),
        };
    }
}

pub struct EvenlySpaced2StopGradientCtx {
    pub factor: GradientColor,
    pub bias: GradientColor,

    pub static fn default(): EvenlySpaced2StopGradientCtx {
        return EvenlySpaced2StopGradientCtx {
            factor: GradientColor.default(),
            bias: GradientColor.default(),
        };
    }
}

pub struct GradientCtx {
    pub len: usize,
    pub factors: [64]GradientColor,
    pub biases: [64]GradientColor,
    pub t_values: [64]NormalizedF32,

    pub static fn default(): GradientCtx {
        const zc = GradientColor.default();
        const zt = NormalizedF32.ZERO;
        return GradientCtx {
            len: 0,
            factors: [zc; 64],
            biases: [zc; 64],
            t_values: [zt; 64],
        };
    }

    pub fn pushEntry(*_, factor: GradientColor, bias: GradientColor, t: NormalizedF32) {
        if (_.len < MAX_GRADIENT_STOPS) {
            _.factors[_.len] = factor;
            _.biases[_.len] = bias;
            _.t_values[_.len] = t;
            _.len += 1;
        }
    }

    pub fn pushConstColor(*_, color: GradientColor, t: NormalizedF32) {
        _.pushEntry(GradientColor.new(0.0, 0.0, 0.0, 0.0), color, t);
    }
}

pub struct TwoPointConicalGradientCtx {
    pub mask: U32x8,
    pub p0: f32,
    pub p1: f32,

    pub static fn default(): TwoPointConicalGradientCtx {
        return TwoPointConicalGradientCtx {
            mask: U32x8.default(),
            p0: 0.0,
            p1: 0.0,
        };
    }
}

pub struct TileCtx {
    pub scale: f32,
    pub inv_scale: f32,

    pub static fn default(): TileCtx {
        return TileCtx { scale: 0.0, inv_scale: 0.0 };
    }
}

pub struct Context {
    pub current_coverage: f32,
    pub sampler: SamplerCtx,
    pub uniform_color: UniformColorCtx,
    pub evenly_spaced_2_stop_gradient: EvenlySpaced2StopGradientCtx,
    pub gradient: GradientCtx,
    pub two_point_conical_gradient: TwoPointConicalGradientCtx,
    pub limit_x: TileCtx,
    pub limit_y: TileCtx,
    pub transform: Transform,

    pub static fn default(): Context {
        return Context {
            current_coverage: 0.0,
            sampler: SamplerCtx.default(),
            uniform_color: UniformColorCtx.default(),
            evenly_spaced_2_stop_gradient: EvenlySpaced2StopGradientCtx.default(),
            gradient: GradientCtx.default(),
            two_point_conical_gradient: TwoPointConicalGradientCtx.default(),
            limit_x: TileCtx.default(),
            limit_y: TileCtx.default(),
            transform: Transform.identity(),
        };
    }
}

/// Builder for assembling a sequence of raster pipeline stages and their context.
pub struct RasterPipelineBuilder {
    pub stages: [32]Stage,
    pub stage_len: usize,
    pub force_hq_pipeline: bool,
    pub ctx: Context,

    pub static fn new(): RasterPipelineBuilder {
        return RasterPipelineBuilder {
            stages: [Stage.Clear; 32],
            stage_len: 0,
            force_hq_pipeline: false,
            ctx: Context.default(),
        };
    }

    pub fn setForceHqPipeline(*_, hq: bool) {
        _.force_hq_pipeline = hq;
    }

    pub fn push(*_, stage: Stage) {
        if (_.stage_len < MAX_STAGES) {
            _.stages[_.stage_len] = stage;
            _.stage_len += 1;
        }
    }

    pub fn pushTransform(*_, ts: Transform) {
        if (ts.isFinite() && !ts.isIdentity()) {
            _.push(Stage.Transform);
            _.ctx.transform = ts;
        }
    }

    pub fn pushUniformColor(*_, c: PremultipliedColor) {
        const r = c.red();
        const g = c.green();
        const b = c.blue();
        const a = c.alpha();
        const rgba: [4]u16 = [
            @intFromFloat(r * 255.0 + 0.5),
            @intFromFloat(g * 255.0 + 0.5),
            @intFromFloat(b * 255.0 + 0.5),
            @intFromFloat(a * 255.0 + 0.5),
        ];

        _.ctx.uniform_color = UniformColorCtx {
            r: r,
            g: g,
            b: b,
            a: a,
            rgba: rgba,
        };
        _.push(Stage.UniformColor);
    }

    pub fn stagesSlice(): []const Stage {
        return _.stages[0.._.stage_len];
    }
}

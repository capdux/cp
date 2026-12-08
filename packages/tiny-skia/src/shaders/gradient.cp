// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/gradient.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { NormalizedF32, Transform, bound, isNearlyEqual } from "tiny-skia-path";
import { Color, ColorSpace } from "../color.cp";
import {
    EvenlySpaced2StopGradientCtx,
    GradientColor,
    GradientCtx,
    MAX_GRADIENT_STOPS,
    RasterPipelineBuilder,
} from "../pipeline/ctx.cp";
import { SpreadMode, Stage } from "../pipeline/stage.cp";

pub const DEGENERATE_THRESHOLD: f32 = 1.0 / 32768.0;

/// A gradient color stop.
pub struct GradientStop {
    pub position: NormalizedF32,
    pub color: Color,

    /// Creates a new gradient stop (`position` clamped to `0..=1`).
    pub static fn new(position: f32, color: Color): GradientStop {
        return GradientStop {
            position: NormalizedF32.newClamped(position),
            color: color,
        };
    }

    pub fn eql(other: GradientStop): bool {
        return _.position.get() == other.position.get() && _.color.eql(other.color);
    }
}

/// Internal base gradient shared by Linear, Radial, and Sweep gradients.
pub struct Gradient {
    pub stops: [64]GradientStop,
    pub stop_len: usize,
    pub tile_mode: SpreadMode,
    pub transform: Transform,
    pub points_to_unit: Transform,
    pub colors_are_opaque: bool,
    pub has_uniform_stops: bool,

    pub static fn new(
        stops_in: []const GradientStop,
        tile_mode: SpreadMode,
        transform: Transform,
        points_to_unit: Transform,
    ): Gradient {
        let stops: [64]GradientStop = [GradientStop.new(0.0, Color.TRANSPARENT); 64];
        let count: usize = 0;

        const dummy_first = stops_in[0].position.get() != 0.0;
        const dummy_last = stops_in[stops_in.len - 1].position.get() != 1.0;

        if (dummy_first && count < MAX_GRADIENT_STOPS) {
            stops[count] = GradientStop.new(0.0, stops_in[0].color);
            count += 1;
        }

        let i: usize = 0;
        while (i < stops_in.len && count < MAX_GRADIENT_STOPS) {
            stops[count] = stops_in[i];
            count += 1;
            i += 1;
        }

        if (dummy_last && count < MAX_GRADIENT_STOPS) {
            stops[count] = GradientStop.new(1.0, stops_in[stops_in.len - 1].color);
            count += 1;
        }

        let colors_are_opaque = true;
        i = 0;
        while (i < count) {
            if (!stops[i].color.isOpaque()) {
                colors_are_opaque = false;
                break;
            }
            i += 1;
        }

        const start_index: usize = if (dummy_first) 0 else 1;
        let prev: f32 = 0.0;
        let has_uniform_stops = true;
        const uniform_step: f32 = if (start_index < count)
            stops[start_index].position.get() - prev
        else
            1.0;

        i = start_index;
        while (i < count) {
            const curr: f32 = if (i + 1 == count)
                1.0
            else
                bound(stops[i].position.get(), prev, 1.0);
            if (!isNearlyEqual(uniform_step, curr - prev)) {
                has_uniform_stops = false;
            }
            stops[i].position = NormalizedF32.newClamped(curr);
            prev = curr;
            i += 1;
        }

        return Gradient {
            stops: stops,
            stop_len: count,
            tile_mode: tile_mode,
            transform: transform,
            points_to_unit: points_to_unit,
            colors_are_opaque: colors_are_opaque,
            has_uniform_stops: has_uniform_stops,
        };
    }

    pub fn pushStagesBegin(p: *RasterPipelineBuilder): bool {
        p.push(Stage.SeedShader);
        const inv = _.transform.invert() orelse return false;
        const ts = inv.postConcat(_.points_to_unit);
        p.pushTransform(ts);
        return true;
    }

    pub fn pushStagesBody(p: *RasterPipelineBuilder, cs: ColorSpace) {
        switch (_.tile_mode) {
            .Reflect => p.push(Stage.ReflectX1),
            .Repeat => p.push(Stage.RepeatX1),
            .Pad => {
                if (_.has_uniform_stops) {
                    p.push(Stage.PadX1);
                }
            },
        }

        if (_.stop_len == 2) {
            const c0 = cs.expandColor(_.stops[0].color);
            const c1 = cs.expandColor(_.stops[1].color);

            p.ctx.evenly_spaced_2_stop_gradient = EvenlySpaced2StopGradientCtx {
                factor: GradientColor.new(
                    c1.red() - c0.red(),
                    c1.green() - c0.green(),
                    c1.blue() - c0.blue(),
                    c1.alpha() - c0.alpha(),
                ),
                bias: GradientColor.fromColor(c0),
            };
            p.push(Stage.EvenlySpaced2StopGradient);
        } else {
            let ctx = GradientCtx.default();
            let first_stop: usize = 0;
            let last_stop: usize = _.stop_len - 1;
            if (_.stop_len > 2) {
                first_stop = if (!_.stops[0].color.eql(_.stops[1].color)) 0 else 1;
                const len = _.stop_len;
                last_stop = if (!_.stops[len - 2].color.eql(_.stops[len - 1].color)) len - 1 else len - 2;
            }

            let t_l = _.stops[first_stop].position.get();
            let c_l = GradientColor.fromColor(cs.expandColor(_.stops[first_stop].color));
            ctx.pushConstColor(c_l, NormalizedF32.ZERO);

            let i = first_stop;
            while (i < last_stop) {
                const t_r = _.stops[i + 1].position.get();
                const c_r = GradientColor.fromColor(cs.expandColor(_.stops[i + 1].color));
                if (t_l < t_r) {
                    const inv_dt = 1.0 / (t_r - t_l);
                    const f = GradientColor.new(
                        (c_r.r - c_l.r) * inv_dt,
                        (c_r.g - c_l.g) * inv_dt,
                        (c_r.b - c_l.b) * inv_dt,
                        (c_r.a - c_l.a) * inv_dt,
                    );
                    const b = GradientColor.new(
                        c_l.r - f.r * t_l,
                        c_l.g - f.g * t_l,
                        c_l.b - f.b * t_l,
                        c_l.a - f.a * t_l,
                    );
                    ctx.pushEntry(f, b, NormalizedF32.newClamped(t_l));
                }
                t_l = t_r;
                c_l = c_r;
                i += 1;
            }

            ctx.pushConstColor(c_l, NormalizedF32.newClamped(t_l));
            p.push(Stage.Gradient);
            p.ctx.gradient = ctx;
        }

        if (!_.colors_are_opaque) {
            p.push(Stage.Premultiply);
        }
    }

    pub fn applyOpacity(*_, opacity: f32) {
        let opaque_all = true;
        let i: usize = 0;
        while (i < _.stop_len) {
            _.stops[i].color.applyOpacity(opacity);
            if (!_.stops[i].color.isOpaque()) {
                opaque_all = false;
            }
            i += 1;
        }
        _.colors_are_opaque = opaque_all;
    }
}

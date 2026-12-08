// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/sweep_gradient.rs`
// Copyright 2006 The Android Open Source Project
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { Point, Transform, isNearlyEqualWithinTolerance } from "tiny-skia-path";
import { ColorSpace } from "../color.cp";
import { RasterPipelineBuilder } from "../pipeline/ctx.cp";
import { SpreadMode, Stage } from "../pipeline/stage.cp";
import { DEGENERATE_THRESHOLD, Gradient, GradientStop } from "./gradient.cp";

/// A sweep (angular/conic) gradient shader.
pub struct SweepGradient {
    pub base: Gradient,
    t0: f32,
    t1: f32,

    pub static fn new(
        center: Point,
        start_angle: f32,
        end_angle: f32,
        stops: []const GradientStop,
        mode_in: SpreadMode,
        transform: Transform,
    ): SweepGradient? {
        if (!std.math.isFinite(start_angle) || !std.math.isFinite(end_angle) || start_angle > end_angle) {
            return null;
        }
        if (stops.len < 2) return null;
        * = transform.invert() orelse return null;

        let mode = mode_in;
        if (isNearlyEqualWithinTolerance(start_angle, end_angle, DEGENERATE_THRESHOLD)) {
            if (mode == SpreadMode.Pad && end_angle > DEGENERATE_THRESHOLD) {
                const front_color = stops[0].color;
                const back_color = stops[stops.len - 1].color;
                const new_stops: [3]GradientStop = [
                    GradientStop.new(0.0, front_color),
                    GradientStop.new(1.0, front_color),
                    GradientStop.new(1.0, back_color),
                ];
                return SweepGradient.new(center, 0.0, end_angle, new_stops[0..3], mode, transform);
            }
            return null;
        }

        if (start_angle <= 0.0 && end_angle >= 360.0) {
            mode = SpreadMode.Pad;
        }

        const t0 = start_angle / 360.0;
        const t1 = end_angle / 360.0;
        return SweepGradient {
            base: Gradient.new(stops, mode, transform, Transform.fromTranslate(-center.x, -center.y)),
            t0: t0,
            t1: t1,
        };
    }

    pub fn isOpaque(): bool {
        return _.base.colors_are_opaque;
    }

    pub fn pushStages(cs: ColorSpace, p: *RasterPipelineBuilder): bool {
        const scale = 1.0 / (_.t1 - _.t0);
        const bias = -scale * _.t0;
        p.ctx.two_point_conical_gradient.p0 = scale;
        p.ctx.two_point_conical_gradient.p1 = bias;

        if (!_.base.pushStagesBegin(p)) return false;
        p.push(Stage.XYToUnitAngle);
        if (scale != 1.0 || bias != 0.0) {
            p.push(Stage.ApplyConcentricScaleBias);
        }
        _.base.pushStagesBody(p, cs);
        return true;
    }
}

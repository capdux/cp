// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/linear_gradient.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { Point, Transform, invert, isNearlyZeroWithinTolerance } from "tiny-skia-path";
import { Color, ColorSpace } from "../color.cp";
import { RasterPipelineBuilder } from "../pipeline/ctx.cp";
import { SpreadMode } from "../pipeline/stage.cp";
import { F32x4 } from "../wide/f32x4_t.cp";
import { DEGENERATE_THRESHOLD, Gradient, GradientStop } from "./gradient.cp";

/// A linear gradient shader.
pub struct LinearGradient {
    pub base: Gradient,

    /// Creates a new `LinearGradient` (returns `null` if invalid or degenerate;
    /// use `Shader.linearGradient(...)` for automatic SolidColor fallback).
    pub static fn new(
        start: Point,
        end: Point,
        stops: []const GradientStop,
        mode: SpreadMode,
        transform: Transform,
    ): LinearGradient? {
        if (stops.len < 2) return null;
        const length = end.sub(start).length();
        if (!std.math.isFinite(length)) return null;
        if (isNearlyZeroWithinTolerance(length, DEGENERATE_THRESHOLD)) return null;
        * = transform.invert() orelse return null;

        const unit_ts = pointsToUnitTs(start, end);
        return LinearGradient {
            base: Gradient.new(stops, mode, transform, unit_ts),
        };
    }

    pub fn isOpaque(): bool {
        return _.base.colors_are_opaque;
    }

    pub fn pushStages(cs: ColorSpace, p: *RasterPipelineBuilder): bool {
        if (!_.base.pushStagesBegin(p)) return false;
        _.base.pushStagesBody(p, cs);
        return true;
    }
}

pub fn averageGradientColor(points: []const GradientStop): Color {
    let blend = F32x4.splat(0.0);
    const w_scale = F32x4.splat(0.5);

    let i: usize = 0;
    while (i + 1 < points.len) {
        const c0 = F32x4.new([
            points[i].color.red(),
            points[i].color.green(),
            points[i].color.blue(),
            points[i].color.alpha(),
        ]);
        const c1 = F32x4.new([
            points[i + 1].color.red(),
            points[i + 1].color.green(),
            points[i + 1].color.blue(),
            points[i + 1].color.alpha(),
        ]);
        const w = points[i + 1].position.get() - points[i].position.get();
        blend = blend.add(w_scale.mul(F32x4.splat(w)).mul(c1.add(c0)));
        i += 1;
    }

    if (points[0].position.get() > 0.0) {
        const c = F32x4.new([
            points[0].color.red(),
            points[0].color.green(),
            points[0].color.blue(),
            points[0].color.alpha(),
        ]);
        blend = blend.add(F32x4.splat(points[0].position.get()).mul(c));
    }

    const last_idx = points.len - 1;
    if (points[last_idx].position.get() < 1.0) {
        const c = F32x4.new([
            points[last_idx].color.red(),
            points[last_idx].color.green(),
            points[last_idx].color.blue(),
            points[last_idx].color.alpha(),
        ]);
        blend = blend.add(F32x4.splat(1.0 - points[last_idx].position.get()).mul(c));
    }

    return Color.fromRgbaUnchecked(blend.data[0], blend.data[1], blend.data[2], blend.data[3]);
}

fn pointsToUnitTs(start: Point, end: Point): Transform {
    let vec = end.sub(start);
    const mag = vec.length();
    const inv: f32 = if (mag != 0.0) invert(mag) else 0.0;
    vec.scale(inv);

    let ts = tsFromSinCosAt(-vec.y, vec.x, start.x, start.y);
    ts = ts.postTranslate(-start.x, -start.y);
    ts = ts.postScale(inv, inv);
    return ts;
}

fn tsFromSinCosAt(sin_v: f32, cos_v: f32, px: f32, py: f32): Transform {
    const cos_inv = 1.0 - cos_v;
    return Transform.fromRow(
        cos_v,
        sin_v,
        -sin_v,
        cos_v,
        sin_v * py + cos_inv * px,
        -sin_v * px + cos_inv * py,
    );
}

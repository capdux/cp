// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/mod.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { NormalizedF32, Point, Transform, bound, isNearlyZeroWithinTolerance } from "tiny-skia-path";
import { Color, ColorSpace } from "../color.cp";
import { RasterPipelineBuilder } from "../pipeline/ctx.cp";
import { SpreadMode } from "../pipeline/stage.cp";
import { PixmapRef } from "../pixmap.cp";
import { DEGENERATE_THRESHOLD, GradientStop } from "./gradient.cp";
import { LinearGradient, averageGradientColor } from "./linear_gradient.cp";
import { FilterQuality, Pattern, PixmapPaint } from "./pattern.cp";
import { RadialGradient } from "./radial_gradient.cp";
import { SweepGradient } from "./sweep_gradient.cp";

export {
    SpreadMode,
    GradientStop,
    LinearGradient,
    RadialGradient,
    SweepGradient,
    FilterQuality,
    PixmapPaint,
    Pattern,
};

/// A shader specifies the source color(s) for what is being drawn.
pub union(enum) Shader {
    SolidColor: Color,
    LinearGradient: LinearGradient,
    RadialGradient: RadialGradient,
    SweepGradient: SweepGradient,
    Pattern: Pattern,

    pub static fn solidColor(c: Color): Shader {
        return Shader { SolidColor: c };
    }

    pub static fn linearGradient(
        start: Point,
        end: Point,
        stops: []const GradientStop,
        mode: SpreadMode,
        ts: Transform,
    ): Shader? {
        if (stops.len == 0) return null;
        if (stops.len == 1) return Shader { SolidColor: stops[0].color };

        const length = end.sub(start).length();
        if (!std.math.isFinite(length)) return null;
        if (isNearlyZeroWithinTolerance(length, DEGENERATE_THRESHOLD)) {
            return switch (mode) {
                .Pad => Shader { SolidColor: stops[stops.len - 1].color },
                .Reflect, .Repeat => Shader { SolidColor: averageGradientColor(stops) },
            };
        }

        const lg = LinearGradient.new(start, end, stops, mode, ts) orelse return null;
        return Shader { LinearGradient: lg };
    }

    pub static fn radialGradient(
        start_point: Point,
        start_radius: f32,
        end_point: Point,
        end_radius: f32,
        stops: []const GradientStop,
        mode: SpreadMode,
        ts: Transform,
    ): Shader? {
        if (start_radius < 0.0 || end_radius < 0.0) return null;
        if (stops.len == 0) return null;
        if (stops.len == 1) return Shader { SolidColor: stops[0].color };
        const rg = RadialGradient.new(start_point, start_radius, end_point, end_radius, stops, mode, ts) orelse return null;
        return Shader { RadialGradient: rg };
    }

    pub static fn sweepGradient(
        center: Point,
        start_angle: f32,
        end_angle: f32,
        stops: []const GradientStop,
        mode: SpreadMode,
        ts: Transform,
    ): Shader? {
        if (stops.len == 0) return null;
        if (stops.len == 1) return Shader { SolidColor: stops[0].color };
        const sg = SweepGradient.new(center, start_angle, end_angle, stops, mode, ts) orelse return null;
        return Shader { SweepGradient: sg };
    }

    pub static fn pattern(
        pixmap: PixmapRef,
        spread_mode: SpreadMode,
        quality: FilterQuality,
        opacity: f32,
        ts: Transform,
    ): Shader {
        return Shader { Pattern: Pattern.new(pixmap, spread_mode, quality, opacity, ts) };
    }

    pub fn isOpaque(): bool {
        return switch (_) {
            .SolidColor => |c| c.isOpaque(),
            .LinearGradient => |g| g.isOpaque(),
            .RadialGradient => false,
            .SweepGradient => |g| g.isOpaque(),
            .Pattern => false,
        };
    }

    pub fn isSolidColor(): bool {
        return switch (_) {
            .SolidColor => true,
            else => false,
        };
    }

    pub fn pushStages(cs: ColorSpace, p: *RasterPipelineBuilder): bool {
        return switch (_) {
            .SolidColor => |color| {
                const c = cs.expandColor(color).premultiply();
                p.pushUniformColor(c);
                return true;
            },
            .LinearGradient => |g| g.pushStages(cs, p),
            .RadialGradient => |g| g.pushStages(cs, p),
            .SweepGradient => |g| g.pushStages(cs, p),
            .Pattern => |patt| patt.pushStages(cs, p),
        };
    }

    pub fn transform(*_, ts: Transform) {
        switch (_.*) {
            .SolidColor => {},
            .LinearGradient => |*g| {
                g.base.transform = g.base.transform.postConcat(ts);
            },
            .RadialGradient => |*g| {
                g.base.transform = g.base.transform.postConcat(ts);
            },
            .SweepGradient => |*g| {
                g.base.transform = g.base.transform.postConcat(ts);
            },
            .Pattern => |*p| {
                p.transform = p.transform.postConcat(ts);
            },
        }
    }

    pub fn applyOpacity(*_, opacity: f32) {
        switch (_.*) {
            .SolidColor => |*c| {
                c.applyOpacity(opacity);
            },
            .LinearGradient => |*g| {
                g.base.applyOpacity(opacity);
            },
            .RadialGradient => |*g| {
                g.base.applyOpacity(opacity);
            },
            .SweepGradient => |*g| {
                g.base.applyOpacity(opacity);
            },
            .Pattern => |*p| {
                p.opacity = NormalizedF32.newClamped(p.opacity.get() * bound(opacity, 0.0, 1.0));
            },
        }
    }
}

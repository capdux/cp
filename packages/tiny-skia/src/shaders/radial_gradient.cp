// Ported 1:1 from tiny-skia@0.12.0 `src/shaders/radial_gradient.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import {
    Point,
    Transform,
    invert,
    isNearlyEqual,
    isNearlyEqualWithinTolerance,
    isNearlyZero,
    isNearlyZeroWithinTolerance,
} from "tiny-skia-path";
import { ColorSpace } from "../color.cp";
import { RasterPipelineBuilder, TwoPointConicalGradientCtx } from "../pipeline/ctx.cp";
import { SpreadMode, Stage } from "../pipeline/stage.cp";
import { U32x8 } from "../wide/u32x8_t.cp";
import { DEGENERATE_THRESHOLD, Gradient, GradientStop } from "./gradient.cp";

struct FocalData {
    r1: f32,
    focal_x: f32,
    is_swapped: bool,

    pub static fn default(): FocalData {
        return FocalData { r1: 0.0, focal_x: 0.0, is_swapped: false };
    }

    pub fn set(*_, r0_in: f32, r1_in: f32, matrix: *Transform): bool {
        let r0 = r0_in;
        let r1 = r1_in;
        _.is_swapped = false;
        _.focal_x = r0 / (r0 - r1);

        if (isNearlyZero(_.focal_x - 1.0)) {
            matrix.* = matrix.postTranslate(-1.0, 0.0).postScale(-1.0, 1.0);
            const tmp = r0;
            r0 = r1;
            r1 = tmp;
            _.focal_x = 0.0;
            _.is_swapped = true;
        }

        const focal_matrix = tsFromPolyToPoly(
            Point.fromXy(_.focal_x, 0.0),
            Point.fromXy(1.0, 0.0),
            Point.fromXy(0.0, 0.0),
            Point.fromXy(1.0, 0.0),
        ) orelse return false;

        matrix.* = matrix.postConcat(focal_matrix);
        _.r1 = r1 / @abs(1.0 - _.focal_x);

        if (_.isFocalOnCircle()) {
            matrix.* = matrix.postScale(0.5, 0.5);
        } else {
            matrix.* = matrix.postScale(
                _.r1 / (_.r1 * _.r1 - 1.0),
                1.0 / @sqrt(@abs(_.r1 * _.r1 - 1.0)),
            );
        }

        const s = @abs(1.0 - _.focal_x);
        matrix.* = matrix.postScale(s, s);
        return true;
    }

    pub fn isFocalOnCircle(): bool {
        return isNearlyZero(1.0 - _.r1);
    }

    pub fn isWellBehaved(): bool {
        return !_.isFocalOnCircle() && _.r1 > 1.0;
    }

    pub fn isNativelyFocal(): bool {
        return isNearlyZero(_.focal_x);
    }
}

struct RadialPair {
    radius1: f32,
    radius2: f32,
}

union(enum) GradientType {
    Radial: RadialPair,
    Strip: f32,
    Focal: FocalData,
}

/// A 2-point conical / radial gradient shader.
pub struct RadialGradient {
    pub base: Gradient,
    gradient_type: GradientType,

    pub static fn new(
        start_point: Point,
        start_radius: f32,
        end_point: Point,
        end_radius: f32,
        stops: []const GradientStop,
        mode: SpreadMode,
        transform: Transform,
    ): RadialGradient? {
        if (start_radius < 0.0 || end_radius < 0.0) return null;
        if (stops.len < 2) return null;
        * = transform.invert() orelse return null;

        const length = start_point.sub(end_point).length();
        if (!std.math.isFinite(length)) return null;

        if (isNearlyZeroWithinTolerance(length, DEGENERATE_THRESHOLD)) {
            if (isNearlyEqualWithinTolerance(start_radius, end_radius, DEGENERATE_THRESHOLD)) {
                if (mode == SpreadMode.Pad && end_radius > DEGENERATE_THRESHOLD) {
                    const start_color = stops[0].color;
                    const end_color = stops[stops.len - 1].color;
                    const new_stops: [3]GradientStop = [
                        GradientStop.new(0.0, start_color),
                        GradientStop.new(1.0, start_color),
                        GradientStop.new(1.0, end_color),
                    ];
                    return RadialGradient.newRadialUnchecked(start_point, end_radius, new_stops[0..3], mode, transform);
                }
                return null;
            }
            if (isNearlyZeroWithinTolerance(start_radius, DEGENERATE_THRESHOLD)) {
                return RadialGradient.newRadialUnchecked(start_point, end_radius, stops, mode, transform);
            }
        }

        return createConical(start_point, start_radius, end_point, end_radius, stops, mode, transform);
    }

    static fn newRadialUnchecked(
        center: Point,
        radius: f32,
        stops: []const GradientStop,
        mode: SpreadMode,
        transform: Transform,
    ): RadialGradient {
        const inv = invert(radius);
        const points_to_unit = Transform.fromTranslate(-center.x, -center.y).postScale(inv, inv);
        return RadialGradient {
            base: Gradient.new(stops, mode, transform, points_to_unit),
            gradient_type: GradientType {
                Radial: RadialPair { radius1: 0.0, radius2: radius },
            },
        };
    }

    pub fn pushStages(cs: ColorSpace, p: *RasterPipelineBuilder): bool {
        let p0: f32 = 1.0;
        let p1: f32 = 0.0;
        switch (_.gradient_type) {
            .Radial => |rp| {
                if (rp.radius1 == 0.0) {
                    p0 = 1.0;
                    p1 = 0.0;
                } else {
                    const d_radius = rp.radius2 - rp.radius1;
                    const rmax = if (rp.radius1 > rp.radius2) rp.radius1 else rp.radius2;
                    p0 = rmax / d_radius;
                    p1 = -rp.radius1 / d_radius;
                }
            },
            .Strip => |scaled_r0| {
                p0 = scaled_r0 * scaled_r0;
                p1 = 0.0;
            },
            .Focal => |fd| {
                p0 = 1.0 / fd.r1;
                p1 = fd.focal_x;
            },
        }

        p.ctx.two_point_conical_gradient = TwoPointConicalGradientCtx {
            mask: U32x8.default(),
            p0: p0,
            p1: p1,
        };

        if (!_.base.pushStagesBegin(p)) return false;

        switch (_.gradient_type) {
            .Radial => {
                p.push(Stage.XYToRadius);
                if (p0 != 1.0 || p1 != 0.0) {
                    p.push(Stage.ApplyConcentricScaleBias);
                }
            },
            .Strip => {
                p.push(Stage.XYTo2PtConicalStrip);
                p.push(Stage.Mask2PtConicalNan);
            },
            .Focal => |fd| {
                if (fd.isFocalOnCircle()) {
                    p.push(Stage.XYTo2PtConicalFocalOnCircle);
                } else if (fd.isWellBehaved()) {
                    p.push(Stage.XYTo2PtConicalWellBehaved);
                } else if (fd.is_swapped || (1.0 - fd.focal_x) < 0.0) {
                    p.push(Stage.XYTo2PtConicalSmaller);
                } else {
                    p.push(Stage.XYTo2PtConicalGreater);
                }

                if (!fd.isWellBehaved()) {
                    p.push(Stage.Mask2PtConicalDegenerates);
                }
                if ((1.0 - fd.focal_x) < 0.0) {
                    p.push(Stage.NegateX);
                }
                if (!fd.isNativelyFocal()) {
                    p.push(Stage.Alter2PtConicalCompensateFocal);
                }
                if (fd.is_swapped) {
                    p.push(Stage.Alter2PtConicalUnswap);
                }
            },
        }

        _.base.pushStagesBody(p, cs);

        switch (_.gradient_type) {
            .Strip => p.push(Stage.ApplyVectorMask),
            .Focal => |fd| {
                if (!fd.isWellBehaved()) {
                    p.push(Stage.ApplyVectorMask);
                }
            },
            .Radial => {},
        }

        return true;
    }
}

fn createConical(
    c0: Point,
    r0: f32,
    c1: Point,
    r1: f32,
    stops: []const GradientStop,
    mode: SpreadMode,
    transform: Transform,
): RadialGradient? {
    let gradient_matrix = Transform.identity();
    let gradient_type = GradientType { Radial: RadialPair { radius1: r0, radius2: r1 } };

    if (isNearlyZero(c0.sub(c1).length())) {
        const rmax = if (r0 > r1) r0 else r1;
        if (isNearlyZero(rmax) || isNearlyEqual(r0, r1)) {
            return null;
        }
        const scale = 1.0 / rmax;
        gradient_matrix = Transform.fromTranslate(-c1.x, -c1.y).postScale(scale, scale);
        gradient_type = GradientType { Radial: RadialPair { radius1: r0, radius2: r1 } };
    } else {
        gradient_matrix = mapToUnitX(c0, c1) orelse return null;
        const d_center = c0.sub(c1).length();
        if (isNearlyZero(r0 - r1)) {
            gradient_type = GradientType { Strip: r0 / d_center };
        } else {
            let fd = FocalData.default();
            if (!fd.set(r0 / d_center, r1 / d_center, &gradient_matrix)) {
                return null;
            }
            gradient_type = GradientType { Focal: fd };
        }
    }

    return RadialGradient {
        base: Gradient.new(stops, mode, transform, gradient_matrix),
        gradient_type: gradient_type,
    };
}

fn mapToUnitX(origin: Point, x_is_one: Point): Transform? {
    return tsFromPolyToPoly(origin, x_is_one, Point.fromXy(0.0, 0.0), Point.fromXy(1.0, 0.0));
}

fn tsFromPolyToPoly(src1: Point, src2: Point, dst1: Point, dst2: Point): Transform? {
    const tmp = fromPoly2(src1, src2);
    const res = tmp.invert() orelse return null;
    const dst = fromPoly2(dst1, dst2);
    return dst.preConcat(res);
}

fn fromPoly2(p0: Point, p1: Point): Transform {
    return Transform.fromRow(
        p1.y - p0.y,
        p0.x - p1.x,
        p1.x - p0.x,
        p1.y - p0.y,
        p0.x,
        p0.y,
    );
}

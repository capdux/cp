// Ported 1:1 from tiny-skia@0.12.0 `src/path_geometry.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { NormalizedF32, NormalizedF32Exclusive, Point, path_geometry as pg } from "tiny-skia-path";
import { Cubic64 } from "./path64/cubic64.cp";
import { Point64 } from "./path64/point64.cp";
import * as lci from "./path64/line_cubic_intersections.cp";

pub const chopCubicAt2 = pg.chopCubicAt2;
pub const chopQuadAt = pg.chopQuadAt;
pub const findCubicMaxCurvature = pg.findCubicMaxCurvature;
pub const findUnitQuadRoots = pg.findUnitQuadRoots;
pub const newTValues = pg.newTValues;
pub const CubicCoeff = pg.CubicCoeff;
pub const QuadCoeff = pg.QuadCoeff;
pub const validUnitDivide = pg.validUnitDivide;

fn isNotMonotonic(a: f32, b: f32, c: f32): bool {
    const ab = a - b;
    let bc = b - c;
    if (ab < 0.0) {
        bc = -bc;
    }
    return ab == 0.0 || bc < 0.0;
}

/// Returns 0 for 1 quad, and 1 for two quads; result stored in `dst`.
pub fn chopQuadAtXExtrema(src: *const [3]Point, dst: *[5]Point): usize {
    const a = src[0].x;
    let b = src[1].x;
    const c = src[2].x;

    if (isNotMonotonic(a, b, c)) {
        if (t_value := validUnitDivide(a - b, a - b - b + c)) {
            chopQuadAt(src, t_value, dst);
            dst[1].x = dst[2].x;
            dst[3].x = dst[2].x;
            return 1;
        }
        b = if (@abs(a - b) < @abs(b - c)) a else c;
    }

    dst[0] = Point.fromXy(a, src[0].y);
    dst[1] = Point.fromXy(b, src[1].y);
    dst[2] = Point.fromXy(c, src[2].y);
    return 0;
}

/// Returns 0 for 1 quad, and 1 for two quads; result stored in `dst`.
pub fn chopQuadAtYExtrema(src: *const [3]Point, dst: *[5]Point): usize {
    const a = src[0].y;
    let b = src[1].y;
    const c = src[2].y;

    if (isNotMonotonic(a, b, c)) {
        if (t_value := validUnitDivide(a - b, a - b - b + c)) {
            chopQuadAt(src, t_value, dst);
            dst[1].y = dst[2].y;
            dst[3].y = dst[2].y;
            return 1;
        }
        b = if (@abs(a - b) < @abs(b - c)) a else c;
    }

    dst[0] = Point.fromXy(src[0].x, a);
    dst[1] = Point.fromXy(src[1].x, b);
    dst[2] = Point.fromXy(src[2].x, c);
    return 0;
}

fn findCubicExtrema(
    a: f32,
    b: f32,
    c: f32,
    d: f32,
    t_values: *[3]NormalizedF32Exclusive,
): []const NormalizedF32Exclusive {
    const na = d - a + 3.0 * (b - c);
    const nb = 2.0 * (a - b - b + c);
    const nc = b - a;
    const roots = findUnitQuadRoots(na, nb, nc, t_values);
    return t_values[0..roots];
}

pub fn chopCubicAtXExtrema(src: *const [4]Point, dst: *[10]Point): usize {
    let t_buf = newTValues();
    const t_values = findCubicExtrema(src[0].x, src[1].x, src[2].x, src[3].x, &t_buf);

    chopCubicAt(src, t_values, dst[0..10]);
    if (t_values.len > 0) {
        dst[2].x = dst[3].x;
        dst[4].x = dst[3].x;
        if (t_values.len == 2) {
            dst[5].x = dst[6].x;
            dst[7].x = dst[6].x;
        }
    }
    return t_values.len;
}

pub fn chopCubicAtYExtrema(src: *const [4]Point, dst: *[10]Point): usize {
    let t_buf = newTValues();
    const t_values = findCubicExtrema(src[0].y, src[1].y, src[2].y, src[3].y, &t_buf);

    chopCubicAt(src, t_values, dst[0..10]);
    if (t_values.len > 0) {
        dst[2].y = dst[3].y;
        dst[4].y = dst[3].y;
        if (t_values.len == 2) {
            dst[5].y = dst[6].y;
            dst[7].y = dst[6].y;
        }
    }
    return t_values.len;
}

pub fn chopCubicAt(src: *const [4]Point, t_values: []const NormalizedF32Exclusive, dst: []Point) {
    if (t_values.len == 0) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        return;
    }

    let t = t_values[0];
    let cur: [4]Point = [src[0], src[1], src[2], src[3]];
    let dst_offset: usize = 0;
    let i: usize = 0;
    while (i < t_values.len) {
        chopCubicAt2(&cur, t, dst[dst_offset..]);
        if (i == t_values.len - 1) {
            break;
        }

        dst_offset += 3;
        cur[0] = dst[dst_offset + 0];
        cur[1] = dst[dst_offset + 1];
        cur[2] = dst[dst_offset + 2];
        cur[3] = dst[dst_offset + 3];

        if (n := validUnitDivide(t_values[i + 1].get() - t_values[i].get(), 1.0 - t_values[i].get())) {
            t = n;
        } else {
            dst[dst_offset + 4] = cur[3];
            dst[dst_offset + 5] = cur[3];
            dst[dst_offset + 6] = cur[3];
            break;
        }
        i += 1;
    }
}

pub fn chopCubicAtMaxCurvature(
    src: *const [4]Point,
    t_values: *[3]NormalizedF32Exclusive,
    dst: []Point,
): usize {
    let roots_buf: [3]NormalizedF32 = [NormalizedF32.ZERO, NormalizedF32.ZERO, NormalizedF32.ZERO];
    const roots = findCubicMaxCurvature(src, &roots_buf);

    let count: usize = 0;
    let i: usize = 0;
    while (i < roots.len) {
        const r = roots[i].get();
        if (0.0 < r && r < 1.0) {
            t_values[count] = NormalizedF32Exclusive.newBounded(r);
            count += 1;
        }
        i += 1;
    }

    if (count == 0) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
    } else {
        chopCubicAt(src, t_values[0..count], dst);
    }

    return count + 1;
}

pub fn chopMonoCubicAtX(src: *const [4]Point, x: f32, dst: *[7]Point): bool {
    return cubicDchopAtIntercept(src, x, true, dst);
}

pub fn chopMonoCubicAtY(src: *const [4]Point, y: f32, dst: *[7]Point): bool {
    return cubicDchopAtIntercept(src, y, false, dst);
}

fn cubicDchopAtIntercept(
    src: *const [4]Point,
    intercept: f32,
    is_vertical: bool,
    dst: *[7]Point,
): bool {
    const pts: [4]Point64 = [
        Point64.fromPoint(src[0]),
        Point64.fromPoint(src[1]),
        Point64.fromPoint(src[2]),
        Point64.fromPoint(src[3]),
    ];

    const cubic = Cubic64.new(pts);
    let roots: [3]f64 = [0.0, 0.0, 0.0];
    const count: usize = if (is_vertical)
        lci.verticalIntersect(cubic, @floatCast(intercept), &roots)
    else
        lci.horizontalIntersect(cubic, @floatCast(intercept), &roots);

    if (count > 0) {
        const pair = cubic.chopAt(roots[0]);
        let i: usize = 0;
        while (i < 7) {
            dst[i] = pair.points[i].toPoint();
            i += 1;
        }
        return true;
    }
    return false;
}

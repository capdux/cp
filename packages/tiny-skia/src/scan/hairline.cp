// Ported 1:1 from tiny-skia@0.12.0 `src/scan/hairline.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import {
    F32x2,
    IntRect,
    LineCap,
    Path,
    PathSegment,
    PathVerb,
    Point,
    Rect,
    half,
    saturateFromF32,
} from "tiny-skia-path";
import { fdot16, fdot6 } from "../fixed_point.cp";
import { ScreenIntRect } from "../geom.cp";
import * as line_clipper from "../line_clipper.cp";
import { LENGTH_U32_ONE } from "../math.cp";
import * as path_geometry from "../path_geometry.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";

const FLOAT_PI: f32 = 3.14159265;
const MAX_CUBIC_SUBDIVIDE_LEVEL: u5 = 9;
const MAX_QUAD_SUBDIVIDE_LEVEL: u5 = 5;

pub type LineProc = *const fn ([]const Point, ScreenIntRect?, *RasterPipelineBlitter) void;

pub fn strokePath(
    path: *const Path,
    line_cap: LineCap,
    clip: ScreenIntRect,
    blitter: *RasterPipelineBlitter,
) {
    strokePathImpl(path, line_cap, clip, hairLineRgn, blitter);
}

fn hairLineRgn(points: []const Point, clip: ScreenIntRect?, blitter: *RasterPipelineBlitter) {
    const max_c: f32 = 32767.0;
    const fixed_bounds = Rect.fromLtrb(-max_c, -max_c, max_c, max_c).?;
    const clip_bounds: Rect? = if (c := clip) c.toRect() else null;

    if (points.len < 2) return;
    let i: usize = 0;
    while (i + 1 < points.len) {
        let pts: [2]Point = [Point.zero(), Point.zero()];
        const seg: [2]Point = [points[i], points[i + 1]];
        if (!line_clipper.intersect(&seg, fixed_bounds, &pts)) {
            i += 1;
            continue;
        }
        if (cb := clip_bounds) {
            const tmp = pts;
            if (!line_clipper.intersect(&tmp, cb, &pts)) {
                i += 1;
                continue;
            }
        }

        let x0 = fdot6.fromF32(pts[0].x);
        let y0 = fdot6.fromF32(pts[0].y);
        let x1 = fdot6.fromF32(pts[1].x);
        let y1 = fdot6.fromF32(pts[1].y);

        const dx = x1 -% x0;
        const dy = y1 -% y0;
        const adx: i32 = if (dx < 0) 0 -% dx else dx;
        const ady: i32 = if (dy < 0) 0 -% dy else dy;

        if (adx > ady) {
            if (x0 > x1) {
                const tx = x0; x0 = x1; x1 = tx;
                const ty = y0; y0 = y1; y1 = ty;
            }
            let ix0 = fdot6.round(x0);
            const ix1 = fdot6.round(x1);
            if (ix0 == ix1) {
                i += 1;
                continue;
            }

            const slope = fdot16.div(y1 -% y0, x1 -% x0);
            let start_y = fdot6.toFdot16(y0) +% ((slope *% ((32 -% x0) & 63)) >> 6);
            const max_y: i32 = if (cb := clip_bounds) fdot16.fromF32(cb.bottom()) else std.math.maxInt(i32);

            while (ix0 < ix1) {
                if (ix0 >= 0 && start_y >= 0 && start_y < max_y) {
                    blitter.blitH(@intCast(ix0), @intCast(start_y >> 16), LENGTH_U32_ONE);
                }
                start_y = start_y +% slope;
                ix0 += 1;
            }
        } else {
            if (y0 > y1) {
                const tx = x0; x0 = x1; x1 = tx;
                const ty = y0; y0 = y1; y1 = ty;
            }
            let iy0 = fdot6.round(y0);
            const iy1 = fdot6.round(y1);
            if (iy0 == iy1) {
                i += 1;
                continue;
            }

            const slope = fdot16.div(x1 -% x0, y1 -% y0);
            let start_x = fdot6.toFdot16(x0) +% ((slope *% ((32 -% y0) & 63)) >> 6);
            const max_x: i32 = if (cb := clip_bounds) fdot16.fromF32(cb.right()) else std.math.maxInt(i32);

            while (iy0 < iy1) {
                if (start_x >= 0 && start_x < max_x && iy0 >= 0) {
                    blitter.blitH(@intCast(start_x >> 16), @intCast(iy0), LENGTH_U32_ONE);
                }
                start_x = start_x +% slope;
                iy0 += 1;
            }
        }
        i += 1;
    }
}

pub fn strokePathImpl(
    path: *const Path,
    line_cap: LineCap,
    clip: ScreenIntRect,
    line_proc: LineProc,
    blitter: *RasterPipelineBlitter,
) {
    let inset_clip: IntRect? = null;
    let outset_clip: IntRect? = null;

    const cap_out: f32 = if (line_cap == LineCap.Butt) 1.0 else 2.0;
    const outset_r = path.bounds().outset(cap_out, cap_out) orelse return;
    const ibounds = outset_r.roundOut() orelse return;
    const clip_ir = clip.toIntRect();
    if (clip_ir.intersect(ibounds) == null) return;

    if (!clip_ir.contains(ibounds)) {
        outset_clip = clip_ir.makeOutset(1, 1) orelse return;
        inset_clip = clip_ir.inset(1, 1) orelse return;
    }

    const clip_opt: ScreenIntRect? = clip;
    let prev_verb = PathVerb.Move;
    let first_pt = Point.zero();
    let last_pt = Point.zero();

    let iter = path.segments();
    while (segment := iter.next()) {
        const verb = iter.currVerb();
        const next_verb = iter.nextVerb();
        let last_pt2 = last_pt;

        switch (segment) {
            .MoveTo => |p| {
                first_pt = p;
                last_pt = p;
                last_pt2 = p;
            },
            .LineTo => |p| {
                let points: [2]Point = [last_pt, p];
                if (line_cap != LineCap.Butt) {
                    extendPts(line_cap, prev_verb, next_verb, points[0..2]);
                }
                line_proc(points[0..2], clip_opt, blitter);
                last_pt = p;
                last_pt2 = points[0];
            },
            .QuadTo => |qp| {
                let points: [3]Point = [last_pt, qp.p0, qp.p1];
                if (line_cap != LineCap.Butt) {
                    extendPts(line_cap, prev_verb, next_verb, points[0..3]);
                }
                hairQuad(
                    &points,
                    clip_opt,
                    inset_clip,
                    outset_clip,
                    computeQuadLevel(&points),
                    line_proc,
                    blitter,
                );
                last_pt = qp.p1;
                last_pt2 = points[0];
            },
            .CubicTo => |cp| {
                let points: [4]Point = [last_pt, cp.p0, cp.p1, cp.p2];
                if (line_cap != LineCap.Butt) {
                    extendPts(line_cap, prev_verb, next_verb, points[0..4]);
                }
                hairCubic(&points, clip_opt, inset_clip, outset_clip, line_proc, blitter);
                last_pt = cp.p2;
                last_pt2 = points[0];
            },
            .Close => {
                let points: [2]Point = [last_pt, first_pt];
                if (line_cap != LineCap.Butt && prev_verb == PathVerb.Move) {
                    extendPts(line_cap, prev_verb, next_verb, points[0..2]);
                }
                line_proc(points[0..2], clip_opt, blitter);
                last_pt2 = points[0];
            },
        }

        if (line_cap != LineCap.Butt) {
            if (prev_verb == PathVerb.Move
                && (verb == PathVerb.Line || verb == PathVerb.Quad || verb == PathVerb.Cubic))
            {
                first_pt = last_pt2;
            }
            prev_verb = verb;
        }
    }
}

fn extendPts(
    line_cap: LineCap,
    prev_verb: PathVerb,
    next_verb: PathVerb?,
    points: []Point,
) {
    const cap_outset: f32 = if (line_cap == LineCap.Square) 0.5 else FLOAT_PI / 8.0;

    if (prev_verb == PathVerb.Move) {
        const first = points[0];
        let offset: usize = 0;
        let controls: usize = points.len - 1;
        let tangent = Point.zero();
        while (true) {
            offset += 1;
            tangent = first.sub(points[offset]);
            if (!tangent.isZero()) break;
            controls -= 1;
            if (controls == 0) break;
        }
        if (tangent.isZero()) {
            tangent = Point.fromXy(1.0, 0.0);
            controls = points.len - 1;
        } else {
            * = tangent.normalize();
        }
        offset = 0;
        while (true) {
            points[offset] = Point.fromXy(
                points[offset].x + tangent.x * cap_outset,
                points[offset].y + tangent.y * cap_outset,
            );
            offset += 1;
            controls += 1;
            if (controls >= points.len) break;
        }
    }

    let is_end = false;
    if (nv := next_verb) {
        if (nv == PathVerb.Move || nv == PathVerb.Close) is_end = true;
    } else {
        is_end = true;
    }

    if (is_end) {
        const last = points[points.len - 1];
        let offset: usize = points.len - 1;
        let controls: usize = points.len - 1;
        let tangent = Point.zero();
        while (true) {
            offset -= 1;
            tangent = last.sub(points[offset]);
            if (!tangent.isZero()) break;
            controls -= 1;
            if (controls == 0) break;
        }
        if (tangent.isZero()) {
            tangent = Point.fromXy(-1.0, 0.0);
            controls = points.len - 1;
        } else {
            * = tangent.normalize();
        }
        offset = points.len - 1;
        while (true) {
            points[offset] = Point.fromXy(
                points[offset].x + tangent.x * cap_outset,
                points[offset].y + tangent.y * cap_outset,
            );
            if (offset == 0) break;
            offset -= 1;
            controls += 1;
            if (controls >= points.len) break;
        }
    }
}

fn hairQuad(
    points: *const [3]Point,
    clip_in: ScreenIntRect?,
    inset_clip: IntRect?,
    outset_clip: IntRect?,
    level: u5,
    line_proc: LineProc,
    blitter: *RasterPipelineBlitter,
) {
    let clip = clip_in;
    if (ic := inset_clip) {
        const oc = outset_clip orelse return;
        const bounds = computeNocheckQuadBounds(points) orelse return;
        if (!geometricOverlap(oc.toRect(), bounds)) {
            return;
        } else if (geometricContains(ic.toRect(), bounds)) {
            clip = null;
        }
    }
    hairQuad2(points, clip, level, line_proc, blitter);
}

fn computeNocheckQuadBounds(points: *const [3]Point): Rect? {
    let min_v = points[0].toF32x2();
    let max_v = min_v;
    let i: usize = 1;
    while (i < 3) {
        const pair = points[i].toF32x2();
        min_v = min_v.min(pair);
        max_v = max_v.max(pair);
        i += 1;
    }
    return Rect.fromLtrb(min_v.x(), min_v.y(), max_v.x(), max_v.y());
}

fn geometricOverlap(a: Rect, b: Rect): bool {
    return a.left() < b.right() && b.left() < a.right() && a.top() < b.bottom() && b.top() < a.bottom();
}

fn geometricContains(outer: Rect, inner: Rect): bool {
    return inner.right() <= outer.right()
        && inner.left() >= outer.left()
        && inner.bottom() <= outer.bottom()
        && inner.top() >= outer.top();
}

fn hairQuad2(
    points: *const [3]Point,
    clip: ScreenIntRect?,
    level: u5,
    line_proc: LineProc,
    blitter: *RasterPipelineBlitter,
) {
    const coeff = path_geometry.QuadCoeff.fromPoints(points);
    const lines: usize = @as(usize, 1) << level;
    let tmp: [33]Point = [Point.zero(); 33];
    tmp[0] = points[0];

    let t = F32x2.default();
    const dt = F32x2.splat(1.0 / @as(f32, @floatFromInt(lines)));
    let i: usize = 1;
    while (i < lines) {
        t = t.add(dt);
        const v = coeff.a.mul(t).add(coeff.b).mul(t).add(coeff.c);
        tmp[i] = Point.fromXy(v.x(), v.y());
        i += 1;
    }
    tmp[lines] = points[2];
    line_proc(tmp[0 .. lines + 1], clip, blitter);
}

fn computeQuadLevel(points: *const [3]Point): u5 {
    const d = computeIntQuadDist(points);
    let level: u32 = (33 - @as(u32, @clz(d))) >> 1;
    if (level > @as(u32, MAX_QUAD_SUBDIVIDE_LEVEL)) {
        level = @as(u32, MAX_QUAD_SUBDIVIDE_LEVEL);
    }
    return @intCast(level);
}

fn computeIntQuadDist(points: *const [3]Point): u32 {
    const dx = @abs(half(points[0].x + points[2].x) - points[1].x);
    const dy = @abs(half(points[0].y + points[2].y) - points[1].y);
    const idx_i = saturateFromF32(@ceil(dx));
    const idy_i = saturateFromF32(@ceil(dy));
    const idx: u32 = if (idx_i < 0) 0 else @intCast(idx_i);
    const idy: u32 = if (idy_i < 0) 0 else @intCast(idy_i);
    if (idx > idy) return idx + (idy >> 1);
    return idy + (idx >> 1);
}

fn hairCubic(
    points: *const [4]Point,
    clip_in: ScreenIntRect?,
    inset_clip: IntRect?,
    outset_clip: IntRect?,
    line_proc: LineProc,
    blitter: *RasterPipelineBlitter,
) {
    let clip = clip_in;
    if (ic := inset_clip) {
        const oc = outset_clip orelse return;
        const bounds = computeNocheckCubicBounds(points) orelse return;
        if (!geometricOverlap(oc.toRect(), bounds)) {
            return;
        } else if (geometricContains(ic.toRect(), bounds)) {
            clip = null;
        }
    }

    if (quickCubicNicenessCheck(points)) {
        hairCubic2(points, clip, line_proc, blitter);
    } else {
        let tmp: [13]Point = [Point.zero(); 13];
        let t_values = path_geometry.newTValues();
        const count = path_geometry.chopCubicAtMaxCurvature(points, &t_values, tmp[0..13]);
        let i: usize = 0;
        while (i < count) {
            const off = i * 3;
            const seg: [4]Point = [tmp[off], tmp[off + 1], tmp[off + 2], tmp[off + 3]];
            hairCubic2(&seg, clip, line_proc, blitter);
            i += 1;
        }
    }
}

fn computeNocheckCubicBounds(points: *const [4]Point): Rect? {
    let min_v = points[0].toF32x2();
    let max_v = min_v;
    let i: usize = 1;
    while (i < 4) {
        const pair = points[i].toF32x2();
        min_v = min_v.min(pair);
        max_v = max_v.max(pair);
        i += 1;
    }
    return Rect.fromLtrb(min_v.x(), min_v.y(), max_v.x(), max_v.y());
}

fn quickCubicNicenessCheck(points: *const [4]Point): bool {
    return lt90(points[1], points[0], points[3])
        && lt90(points[2], points[0], points[3])
        && lt90(points[1], points[3], points[0])
        && lt90(points[2], points[3], points[0]);
}

fn lt90(p0: Point, pivot: Point, p2: Point): bool {
    return p0.sub(pivot).dot(p2.sub(pivot)) >= 0.0;
}

fn hairCubic2(
    points: *const [4]Point,
    clip: ScreenIntRect?,
    line_proc: LineProc,
    blitter: *RasterPipelineBlitter,
) {
    const lines = computeCubicSegments(points);
    if (lines == 1) {
        const seg: [2]Point = [points[0], points[3]];
        line_proc(seg[0..2], clip, blitter);
        return;
    }

    const coeff = path_geometry.CubicCoeff.fromPoints(points);
    let tmp: [513]Point = [Point.zero(); 513];
    const dt = F32x2.splat(1.0 / @as(f32, @floatFromInt(lines)));
    let t = F32x2.default();

    tmp[0] = points[0];
    let all_finite = tmp[0].isFinite() && points[3].isFinite();
    let i: usize = 1;
    while (i < lines) {
        t = t.add(dt);
        const v = coeff.a.mul(t).add(coeff.b).mul(t).add(coeff.c).mul(t).add(coeff.d);
        tmp[i] = Point.fromF32x2(v);
        if (!tmp[i].isFinite()) all_finite = false;
        i += 1;
    }

    if (all_finite) {
        tmp[lines] = points[3];
        line_proc(tmp[0 .. lines + 1], clip, blitter);
    }
}

fn computeCubicSegments(points: *const [4]Point): usize {
    const p0 = points[0].toF32x2();
    const p1 = points[1].toF32x2();
    const p2 = points[2].toF32x2();
    const p3 = points[3].toF32x2();

    const one_third = F32x2.splat(1.0 / 3.0);
    const two_third = F32x2.splat(2.0 / 3.0);
    const p13 = one_third.mul(p3).add(two_third.mul(p0));
    const p23 = one_third.mul(p0).add(two_third.mul(p3));

    const m: F32x2 = F32x2.max(p1.sub(p13).abs(), p2.sub(p23).abs());
    const diff = F32x2.maxComponent(m);
    let tol: f32 = 1.0 / 8.0;
    let i: u5 = 0;
    while (i < MAX_CUBIC_SUBDIVIDE_LEVEL) {
        if (diff < tol) {
            return @as(usize, 1) << i;
        }
        tol *= 4.0;
        i += 1;
    }
    return @as(usize, 1) << MAX_CUBIC_SUBDIVIDE_LEVEL;
}

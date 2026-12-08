// Ported 1:1 from tiny-skia@0.12.0 `src/edge_clipper.rs`
// Copyright 2009 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { NormalizedF32Exclusive, Path, Point, Rect, SCALAR_MAX } from "tiny-skia-path";
import { PathEdge, PathEdgeIter, edgeIter } from "./edge.cp";
import * as line_clipper from "./line_clipper.cp";
import * as path_geometry from "./path_geometry.cp";

pub const MAX_VERBS: usize = 18;

pub struct ClippedEdges {
    pub items: [18]PathEdge,
    pub len: usize,

    pub static fn empty(): ClippedEdges {
        const zero_edge = PathEdge { LineTo: [Point.zero(), Point.zero()] };
        return ClippedEdges {
            items: [
                zero_edge, zero_edge, zero_edge, zero_edge, zero_edge, zero_edge,
                zero_edge, zero_edge, zero_edge, zero_edge, zero_edge, zero_edge,
                zero_edge, zero_edge, zero_edge, zero_edge, zero_edge, zero_edge,
            ],
            len: 0,
        };
    }

    pub fn push(*_, edge: PathEdge) {
        if (_.len < MAX_VERBS) {
            _.items[_.len] = edge;
            _.len += 1;
        }
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(): []const PathEdge {
        return _.items[0.._.len];
    }
}

struct EdgeClipper {
    clip: Rect,
    can_cull_to_the_right: bool,
    edges: ClippedEdges,

    pub static fn new(clip: Rect, can_cull_to_the_right: bool): EdgeClipper {
        return EdgeClipper {
            clip: clip,
            can_cull_to_the_right: can_cull_to_the_right,
            edges: ClippedEdges.empty(),
        };
    }

    pub fn clipLine(*_, p0: Point, p1: Point): ClippedEdges? {
        let points: [4]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero()];
        const src: [2]Point = [p0, p1];
        const clipped = line_clipper.clip(&src, _.clip, _.can_cull_to_the_right, &points);
        if (clipped.len > 1) {
            let i: usize = 0;
            while (i < clipped.len - 1) {
                _.pushLine(clipped[i], clipped[i + 1]);
                i += 1;
            }
        }
        if (_.edges.isEmpty()) return null;
        return _.edges;
    }

    fn pushLine(*_, p0: Point, p1: Point) {
        _.edges.push(PathEdge { LineTo: [p0, p1] });
    }

    fn pushVline(*_, x: f32, y0_in: f32, y1_in: f32, reverse: bool) {
        const y0 = if (reverse) y1_in else y0_in;
        const y1 = if (reverse) y0_in else y1_in;
        _.edges.push(PathEdge { LineTo: [Point.fromXy(x, y0), Point.fromXy(x, y1)] });
    }

    pub fn clipQuad(*_, p0: Point, p1: Point, p2: Point): ClippedEdges? {
        const pts: [3]Point = [p0, p1, p2];
        const bounds = Rect.fromPoints(pts[0..3]) orelse return null;

        if (!quickReject(bounds, _.clip)) {
            let mono_y: [5]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero()];
            const count_y = path_geometry.chopQuadAtYExtrema(&pts, &mono_y);
            let y: usize = 0;
            while (y <= count_y) {
                let mono_x: [5]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero()];
                const y_pts: [3]Point = [mono_y[y * 2], mono_y[y * 2 + 1], mono_y[y * 2 + 2]];
                const count_x = path_geometry.chopQuadAtXExtrema(&y_pts, &mono_x);
                let x: usize = 0;
                while (x <= count_x) {
                    const x_pts: [3]Point = [mono_x[x * 2], mono_x[x * 2 + 1], mono_x[x * 2 + 2]];
                    _.clipMonoQuad(&x_pts);
                    x += 1;
                }
                y += 1;
            }
        }

        if (_.edges.isEmpty()) return null;
        return _.edges;
    }

    fn clipMonoQuad(*_, src: *const [3]Point) {
        let pts: [3]Point = [Point.zero(), Point.zero(), Point.zero()];
        let reverse = sortIncreasingY(src[0..3], pts[0..3]);

        if (pts[2].y <= _.clip.top() || pts[0].y >= _.clip.bottom()) {
            return;
        }

        chopQuadInY(_.clip, &pts);

        if (pts[0].x > pts[2].x) {
            const t = pts[0];
            pts[0] = pts[2];
            pts[2] = t;
            reverse = !reverse;
        }

        if (pts[2].x <= _.clip.left()) {
            _.pushVline(_.clip.left(), pts[0].y, pts[2].y, reverse);
            return;
        }
        if (pts[0].x >= _.clip.right()) {
            if (!_.can_cull_to_the_right) {
                _.pushVline(_.clip.right(), pts[0].y, pts[2].y, reverse);
            }
            return;
        }

        let t = NormalizedF32Exclusive.ANY;
        let tmp: [5]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero()];

        if (pts[0].x < _.clip.left()) {
            if (chopMonoQuadAtX(&pts, _.clip.left(), &t)) {
                path_geometry.chopQuadAt(&pts, t, &tmp);
                _.pushVline(_.clip.left(), tmp[0].y, tmp[2].y, reverse);
                tmp[2].x = _.clip.left();
                if (tmp[3].x < _.clip.left()) tmp[3].x = _.clip.left();
                pts[0] = tmp[2];
                pts[1] = tmp[3];
            } else {
                _.pushVline(_.clip.left(), pts[0].y, pts[2].y, reverse);
                return;
            }
        }

        if (pts[2].x > _.clip.right()) {
            if (chopMonoQuadAtX(&pts, _.clip.right(), &t)) {
                path_geometry.chopQuadAt(&pts, t, &tmp);
                if (tmp[1].x > _.clip.right()) tmp[1].x = _.clip.right();
                tmp[2].x = _.clip.right();
                const q: [3]Point = [tmp[0], tmp[1], tmp[2]];
                _.pushQuad(&q, reverse);
                _.pushVline(_.clip.right(), tmp[2].y, tmp[4].y, reverse);
            } else {
                if (pts[1].x > _.clip.right()) pts[1].x = _.clip.right();
                if (pts[2].x > _.clip.right()) pts[2].x = _.clip.right();
                _.pushQuad(&pts, reverse);
            }
        } else {
            _.pushQuad(&pts, reverse);
        }
    }

    fn pushQuad(*_, pts: *const [3]Point, reverse: bool) {
        if (reverse) {
            _.edges.push(PathEdge { QuadTo: [pts[2], pts[1], pts[0]] });
        } else {
            _.edges.push(PathEdge { QuadTo: [pts[0], pts[1], pts[2]] });
        }
    }

    pub fn clipCubic(*_, p0: Point, p1: Point, p2: Point, p3: Point): ClippedEdges? {
        const pts: [4]Point = [p0, p1, p2, p3];
        const bounds = Rect.fromPoints(pts[0..4]) orelse return null;

        if (bounds.bottom() > _.clip.top() && bounds.top() < _.clip.bottom()) {
            if (tooBigForReliableFloatMath(bounds)) {
                return _.clipLine(p0, p3);
            } else {
                let mono_y: [10]Point = [
                    Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                    Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                ];
                const count_y = path_geometry.chopCubicAtYExtrema(&pts, &mono_y);
                let y: usize = 0;
                while (y <= count_y) {
                    let mono_x: [10]Point = [
                        Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                        Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                    ];
                    const y_pts: [4]Point = [
                        mono_y[y * 3], mono_y[y * 3 + 1], mono_y[y * 3 + 2], mono_y[y * 3 + 3],
                    ];
                    const count_x = path_geometry.chopCubicAtXExtrema(&y_pts, &mono_x);
                    let x: usize = 0;
                    while (x <= count_x) {
                        const x_pts: [4]Point = [
                            mono_x[x * 3], mono_x[x * 3 + 1], mono_x[x * 3 + 2], mono_x[x * 3 + 3],
                        ];
                        _.clipMonoCubic(&x_pts);
                        x += 1;
                    }
                    y += 1;
                }
            }
        }

        if (_.edges.isEmpty()) return null;
        return _.edges;
    }

    fn clipMonoCubic(*_, src: *const [4]Point) {
        let pts: [4]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero()];
        let reverse = sortIncreasingY(src[0..4], pts[0..4]);

        if (pts[3].y <= _.clip.top() || pts[0].y >= _.clip.bottom()) {
            return;
        }

        chopCubicInY(_.clip, &pts);

        if (pts[0].x > pts[3].x) {
            const t0 = pts[0]; pts[0] = pts[3]; pts[3] = t0;
            const t1 = pts[1]; pts[1] = pts[2]; pts[2] = t1;
            reverse = !reverse;
        }

        if (pts[3].x <= _.clip.left()) {
            _.pushVline(_.clip.left(), pts[0].y, pts[3].y, reverse);
            return;
        }
        if (pts[0].x >= _.clip.right()) {
            if (!_.can_cull_to_the_right) {
                _.pushVline(_.clip.right(), pts[0].y, pts[3].y, reverse);
            }
            return;
        }

        if (pts[0].x < _.clip.left()) {
            let tmp: [7]Point = [
                Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                Point.zero(), Point.zero(), Point.zero(),
            ];
            chopMonoCubicAtX(&pts, _.clip.left(), &tmp);
            _.pushVline(_.clip.left(), tmp[0].y, tmp[3].y, reverse);
            tmp[3].x = _.clip.left();
            if (tmp[4].x < _.clip.left()) tmp[4].x = _.clip.left();
            pts[0] = tmp[3];
            pts[1] = tmp[4];
            pts[2] = tmp[5];
        }

        if (pts[3].x > _.clip.right()) {
            let tmp: [7]Point = [
                Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                Point.zero(), Point.zero(), Point.zero(),
            ];
            chopMonoCubicAtX(&pts, _.clip.right(), &tmp);
            tmp[3].x = _.clip.right();
            if (tmp[2].x > _.clip.right()) tmp[2].x = _.clip.right();
            const c: [4]Point = [tmp[0], tmp[1], tmp[2], tmp[3]];
            _.pushCubic(&c, reverse);
            _.pushVline(_.clip.right(), tmp[3].y, tmp[6].y, reverse);
        } else {
            _.pushCubic(&pts, reverse);
        }
    }

    fn pushCubic(*_, pts: *const [4]Point, reverse: bool) {
        if (reverse) {
            _.edges.push(PathEdge { CubicTo: [pts[3], pts[2], pts[1], pts[0]] });
        } else {
            _.edges.push(PathEdge { CubicTo: [pts[0], pts[1], pts[2], pts[3]] });
        }
    }
}

pub struct EdgeClipperIter {
    edge_iter: PathEdgeIter,
    clip: Rect,
    can_cull_to_the_right: bool,

    pub static fn new(path: *const Path, clip: Rect, can_cull_to_the_right: bool): EdgeClipperIter {
        return EdgeClipperIter {
            edge_iter: edgeIter(path),
            clip: clip,
            can_cull_to_the_right: can_cull_to_the_right,
        };
    }

    pub fn next(*_): ClippedEdges? {
        while (edge := _.edge_iter.next()) {
            let clipper = EdgeClipper.new(_.clip, _.can_cull_to_the_right);
            switch (edge) {
                .LineTo => |pts| {
                    if (edges := clipper.clipLine(pts[0], pts[1])) return edges;
                },
                .QuadTo => |pts| {
                    if (edges := clipper.clipQuad(pts[0], pts[1], pts[2])) return edges;
                },
                .CubicTo => |pts| {
                    if (edges := clipper.clipCubic(pts[0], pts[1], pts[2], pts[3])) return edges;
                },
            }
        }
        return null;
    }
}

fn quickReject(bounds: Rect, clip: Rect): bool {
    return bounds.top() >= clip.bottom() || bounds.bottom() <= clip.top();
}

fn sortIncreasingY(src: []const Point, dst: []Point): bool {
    if (src[0].y > src[src.len - 1].y) {
        let i: usize = 0;
        while (i < src.len) {
            dst[i] = src[src.len - 1 - i];
            i += 1;
        }
        return true;
    } else {
        let i: usize = 0;
        while (i < src.len) {
            dst[i] = src[i];
            i += 1;
        }
        return false;
    }
}

fn chopQuadInY(clip: Rect, pts: *[3]Point) {
    let t = NormalizedF32Exclusive.ANY;
    let tmp: [5]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero()];

    if (pts[0].y < clip.top()) {
        if (chopMonoQuadAtY(pts, clip.top(), &t)) {
            path_geometry.chopQuadAt(pts, t, &tmp);
            tmp[2].y = clip.top();
            if (tmp[3].y < clip.top()) tmp[3].y = clip.top();
            pts[0] = tmp[2];
            pts[1] = tmp[3];
        } else {
            let i: usize = 0;
            while (i < 3) {
                if (pts[i].y < clip.top()) pts[i].y = clip.top();
                i += 1;
            }
        }
    }

    if (pts[2].y > clip.bottom()) {
        if (chopMonoQuadAtY(pts, clip.bottom(), &t)) {
            path_geometry.chopQuadAt(pts, t, &tmp);
            if (tmp[1].y > clip.bottom()) tmp[1].y = clip.bottom();
            tmp[2].y = clip.bottom();
            pts[1] = tmp[1];
            pts[2] = tmp[2];
        } else {
            let i: usize = 0;
            while (i < 3) {
                if (pts[i].y > clip.bottom()) pts[i].y = clip.bottom();
                i += 1;
            }
        }
    }
}

fn chopMonoQuadAtX(pts: *const [3]Point, x: f32, t: *NormalizedF32Exclusive): bool {
    return chopMonoQuadAt(pts[0].x, pts[1].x, pts[2].x, x, t);
}

fn chopMonoQuadAtY(pts: *const [3]Point, y: f32, t: *NormalizedF32Exclusive): bool {
    return chopMonoQuadAt(pts[0].y, pts[1].y, pts[2].y, y, t);
}

fn chopMonoQuadAt(c0: f32, c1: f32, c2: f32, target: f32, t: *NormalizedF32Exclusive): bool {
    const a = c0 - c1 - c1 + c2;
    const b = 2.0 * (c1 - c0);
    const c = c0 - target;
    let roots = path_geometry.newTValues();
    const count = path_geometry.findUnitQuadRoots(a, b, c, &roots);
    if (count != 0) {
        t.* = roots[0];
        return true;
    }
    return false;
}

fn tooBigForReliableFloatMath(r: Rect): bool {
    const limit: f32 = @floatFromInt(@as(u32, 1) << 22);
    return r.left() < -limit || r.top() < -limit || r.right() > limit || r.bottom() > limit;
}

fn chopCubicInY(clip: Rect, pts: *[4]Point) {
    if (pts[0].y < clip.top()) {
        let tmp: [7]Point = [
            Point.zero(), Point.zero(), Point.zero(), Point.zero(),
            Point.zero(), Point.zero(), Point.zero(),
        ];
        chopMonoCubicAtY(pts, clip.top(), &tmp);
        if (tmp[3].y < clip.top() && tmp[4].y < clip.top() && tmp[5].y < clip.top()) {
            const tmp2: [4]Point = [tmp[3], tmp[4], tmp[5], tmp[6]];
            chopMonoCubicAtY(&tmp2, clip.top(), &tmp);
        }
        tmp[3].y = clip.top();
        if (tmp[4].y < clip.top()) tmp[4].y = clip.top();
        pts[0] = tmp[3];
        pts[1] = tmp[4];
        pts[2] = tmp[5];
    }

    if (pts[3].y > clip.bottom()) {
        let tmp: [7]Point = [
            Point.zero(), Point.zero(), Point.zero(), Point.zero(),
            Point.zero(), Point.zero(), Point.zero(),
        ];
        chopMonoCubicAtY(pts, clip.bottom(), &tmp);
        tmp[3].y = clip.bottom();
        if (tmp[2].y > clip.bottom()) tmp[2].y = clip.bottom();
        pts[1] = tmp[1];
        pts[2] = tmp[2];
        pts[3] = tmp[3];
    }
}

fn chopMonoCubicAtX(src: *const [4]Point, x: f32, dst: *[7]Point) {
    if (path_geometry.chopMonoCubicAtX(src, x, dst)) {
        return;
    }
    const vals: [4]f32 = [src[0].x, src[1].x, src[2].x, src[3].x];
    path_geometry.chopCubicAt2(src, monoCubicClosestT(&vals, x), dst[0..7]);
}

fn chopMonoCubicAtY(src: *const [4]Point, y: f32, dst: *[7]Point) {
    if (path_geometry.chopMonoCubicAtY(src, y, dst)) {
        return;
    }
    const vals: [4]f32 = [src[0].y, src[1].y, src[2].y, src[3].y];
    path_geometry.chopCubicAt2(src, monoCubicClosestT(&vals, y), dst[0..7]);
}

fn monoCubicClosestT(src: *const [4]f32, x_in: f32): NormalizedF32Exclusive {
    let t: f32 = 0.5;
    let last_t: f32 = 0.0;
    let best_t: f32 = t;
    let step: f32 = 0.25;
    const d = src[0];
    const a = src[3] + 3.0 * (src[1] - src[2]) - d;
    const b = 3.0 * (src[2] - src[1] - src[1] + d);
    const c = 3.0 * (src[1] - d);
    const x = x_in - d;
    let closest = SCALAR_MAX;

    while (true) {
        const loc = ((a * t + b) * t + c) * t;
        const dist = @abs(loc - x);
        if (closest > dist) {
            closest = dist;
            best_t = t;
        }
        last_t = t;
        t += if (loc < x) step else -step;
        step *= 0.5;
        if (!(closest > 0.25 && last_t != t)) {
            break;
        }
    }

    return NormalizedF32Exclusive.newBounded(best_t);
}

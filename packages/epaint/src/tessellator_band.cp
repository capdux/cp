// packages/epaint/src/tessellator_band.cp — Dedicated varying-width BandShape tessellator (pinches, inside/middle/outside strokes, caps & AA feathering)
const std = @import("std");
import { Pos2, pos2, Rangef, Rect, Rot2, Vec2, vec2, lerpF32 } from "../../emath/src/index.cp";
import { Color32 } from "../../ecolor/src/index.cp";
import { Mesh, Vertex } from "./mesh.cp";
import { Stroke, StrokeKind } from "./stroke.cp";
import { BandPoint, BandShape } from "./shapes/band_shape.cp";
import { PathPoint, PathType } from "./tessellator_core.cp";
import { strokePath } from "./tessellator_path.cp";
import { PathStroke } from "./stroke.cp";

/// A validated contiguous run of `BandPoint`s with strictly increasing X coordinates.
pub struct BandRun {
    start_idx: usize,
    end_idx: usize,
}

/// Split a `BandShape`'s point slice into contiguous valid runs where `p.isValid()` and `x` is strictly increasing.
pub fn splitBandRuns(alloc: std.mem.Allocator, points: []const BandPoint): std.ArrayListUnmanaged(BandRun)! {
    let runs: std.ArrayListUnmanaged(BandRun) = .empty;
    errdefer runs.deinit(alloc);

    let i: usize = 0;
    while (i < points.len) {
        if (!points[i].isValid()) {
            i += 1;
            continue;
        }
        const start = i;
        let end = i + 1;
        while (end < points.len && points[end].isValid() && points[end].x > points[end - 1].x) {
            end += 1;
        }
        if (end - start >= 2) {
            runs.append(alloc, BandRun{ start_idx: start, end_idx: end })?;
        }
        i = end;
    }
    return runs;
}

/// Outward normal along the top edge (`y.min`, pointing in `-Y` direction) of a band segment.
pub fn bandTopNormal(a: BandPoint, b: BandPoint): Vec2 {
    const dx = b.x - a.x;
    const dy = b.y.min - a.y.min;
    const len = @sqrt(dx * dx + dy * dy);
    if (len <= 1e-6) return vec2(0.0, -1.0);
    // For segment going +X, upward (-Y) normal is (dy, -dx) / len.
    return vec2(dy / len, -dx / len);
}

/// Outward normal along the bottom edge (`y.max`, pointing in `+Y` direction) of a band segment.
pub fn bandBottomNormal(a: BandPoint, b: BandPoint): Vec2 {
    const dx = b.x - a.x;
    const dy = b.y.max - a.y.max;
    const len = @sqrt(dx * dx + dy * dy);
    if (len <= 1e-6) return vec2(0.0, 1.0);
    // For segment going +X, downward (+Y) normal is (-dy, dx) / len.
    return vec2(-dy / len, dx / len);
}

/// Compute a mitered normal between two adjacent unit normals, clamped to prevent extreme spikes at sharp corners.
pub fn miterNormalClamped(n0: Vec2, n1: Vec2, max_miter: f32): Vec2 {
    const avg = n0.add(n1).scale(0.5);
    const len_sq = avg.lengthSq();
    if (len_sq < 1e-6) return n0;
    const scale = 1.0 / len_sq;
    const clamped = @min(scale, max_miter);
    return avg.scale(clamped);
}

/// Effective vertical thickness of a band at sample `pt`.
pub fn bandThickness(pt: BandPoint): f32 {
    return @max(0.0, pt.y.max - pt.y.min);
}

/// Evaluate the vertical extent of a band linearly interpolated between `a` and `b` at parameter `t` in `[0, 1]`.
pub fn lerpBandPoint(a: BandPoint, b: BandPoint, t: f32): BandPoint {
    return BandPoint{
        x: lerpF32(a.x, b.x, t),
        y: Rangef{
            min: lerpF32(a.y.min, b.y.min, t),
            max: lerpF32(a.y.max, b.y.max, t),
        },
    };
}

/// Compute the inner/outer vertical offsets for a `BandPoint` given `stroke` and `stroke_kind`.
pub struct BandStrokeProfile {
    /// Fill range (shrunk when stroke is inside or middle).
    fill_y: Rangef,
    /// Outer stroke boundary range.
    outer_y: Rangef,
    /// Inner stroke boundary range (equals fill_y when band is thick enough).
    inner_y: Rangef,
    /// True if the band is pinched (too thin to separate top and bottom strokes).
    is_pinched: bool,
}

/// Compute fill and stroke vertical profile at a single `BandPoint` sample.
pub fn computeBandStrokeProfile(pt: BandPoint, stroke_w: f32, kind: StrokeKind): BandStrokeProfile {
    const mid_y = 0.5 * (pt.y.min + pt.y.max);
    const thickness = bandThickness(pt);

    if (stroke_w <= 0.0) {
        return BandStrokeProfile{
            fill_y: pt.y,
            outer_y: pt.y,
            inner_y: pt.y,
            is_pinched: false,
        };
    }

    switch (kind) {
        .Inside => {
            if (thickness <= 2.0 * stroke_w) {
                const half = @max(0.5 * thickness, 0.5 * stroke_w);
                return BandStrokeProfile{
                    fill_y: Rangef{ min: mid_y, max: mid_y },
                    outer_y: Rangef{ min: mid_y - half, max: mid_y + half },
                    inner_y: Rangef{ min: mid_y, max: mid_y },
                    is_pinched: true,
                };
            }
            const inner = Rangef{ min: pt.y.min + stroke_w, max: pt.y.max - stroke_w };
            return BandStrokeProfile{
                fill_y: inner,
                outer_y: pt.y,
                inner_y: inner,
                is_pinched: false,
            };
        },
        .Middle => {
            const half_w = 0.5 * stroke_w;
            const outer = Rangef{ min: pt.y.min - half_w, max: pt.y.max + half_w };
            if (thickness <= stroke_w) {
                return BandStrokeProfile{
                    fill_y: Rangef{ min: mid_y, max: mid_y },
                    outer_y: outer,
                    inner_y: Rangef{ min: mid_y, max: mid_y },
                    is_pinched: true,
                };
            }
            const inner = Rangef{ min: pt.y.min + half_w, max: pt.y.max - half_w };
            return BandStrokeProfile{
                fill_y: inner,
                outer_y: outer,
                inner_y: inner,
                is_pinched: false,
            };
        },
        .Outside => {
            const outer = Rangef{ min: pt.y.min - stroke_w, max: pt.y.max + stroke_w };
            return BandStrokeProfile{
                fill_y: pt.y,
                outer_y: outer,
                inner_y: pt.y,
                is_pinched: false,
            };
        },
    }
}

/// Tessellate a single contiguous valid run of a `BandShape` with full quad-strip fill,
/// anti-aliased feathering fringes on top/bottom/caps, and optional outline stroke.
pub fn tessellateBandRun(
    alloc: std.mem.Allocator,
    pts: []const BandPoint,
    fill_color: Color32,
    stroke: Stroke,
    stroke_kind: StrokeKind,
    angle: f32,
    feathering: f32,
    out: *Mesh,
): ! {
    const n = pts.len;
    if (n < 2) return;

    const rot = Rot2.fromAngle(angle);
    const has_fill = !fill_color.eql(Color32.TRANSPARENT);
    const has_stroke = !stroke.isEmpty();
    if (!has_fill && !has_stroke) return;

    // 1. Precompute mitered top and bottom outward normals for each sample.
    let top_normals: std.ArrayListUnmanaged(Vec2) = .empty;
    defer top_normals.deinit(alloc);
    let bot_normals: std.ArrayListUnmanaged(Vec2) = .empty;
    defer bot_normals.deinit(alloc);
    top_normals.ensureTotalCapacity(alloc, n)?;
    bot_normals.ensureTotalCapacity(alloc, n)?;

    for (i of 0..n) {
        if (i == 0) {
            top_normals.appendAssumeCapacity(bandTopNormal(pts[0], pts[1]));
            bot_normals.appendAssumeCapacity(bandBottomNormal(pts[0], pts[1]));
        } else if (i + 1 == n) {
            top_normals.appendAssumeCapacity(bandTopNormal(pts[n - 2], pts[n - 1]));
            bot_normals.appendAssumeCapacity(bandBottomNormal(pts[n - 2], pts[n - 1]));
        } else {
            const tn0 = bandTopNormal(pts[i - 1], pts[i]);
            const tn1 = bandTopNormal(pts[i], pts[i + 1]);
            top_normals.appendAssumeCapacity(miterNormalClamped(tn0, tn1, 2.5));

            const bn0 = bandBottomNormal(pts[i - 1], pts[i]);
            const bn1 = bandBottomNormal(pts[i], pts[i + 1]);
            bot_normals.appendAssumeCapacity(miterNormalClamped(bn0, bn1, 2.5));
        }
    }

    // 2. Tessellate the filled band body as a triangle strip with optional AA feathering fringes.
    if (has_fill) {
        const use_feather = feathering > 0.0 && !has_stroke;
        const half_f = if (use_feather) 0.5 * feathering else 0.0;
        const base_idx: u32 = u32(out.vertices.items.len);

        if (use_feather) {
            // 4 vertices per column: outer_top (transparent), inner_top (fill), inner_bot (fill), outer_bot (transparent).
            out.reserveVertices(alloc, 4 * n)?;
            out.reserveTriangles(alloc, 6 * (n - 1) + 4)?;

            for (i of 0..n) {
                const pt = pts[i];
                const prof = computeBandStrokeProfile(pt, if (has_stroke) stroke.width else 0.0, stroke_kind);
                const tn = top_normals.items[i];
                const bn = bot_normals.items[i];

                const p_top = pos2(pt.x, prof.fill_y.min);
                const p_bot = pos2(pt.x, prof.fill_y.max);
                const thick = prof.fill_y.max - prof.fill_y.min;
                const col_alpha: f32 = if (thick < feathering) @max(0.0, thick / feathering) else 1.0;
                const fill_c = if (col_alpha < 1.0) fill_color.gammaMultiply(col_alpha) else fill_color;
                const inset = @min(half_f, 0.5 * thick);

                let cap_x: f32 = 0.0;
                if (i == 0) cap_x = -half_f;
                else if (i + 1 == n) cap_x = half_f;

                const out_top = Pos2.fromVec2(rot.mulVec(p_top.addVec(tn.scale(half_f)).addVec(vec2(cap_x, 0.0)).toVec2()));
                const in_top = Pos2.fromVec2(rot.mulVec(p_top.subVec(tn.scale(inset)).toVec2()));
                const in_bot = Pos2.fromVec2(rot.mulVec(p_bot.subVec(bn.scale(inset)).toVec2()));
                const out_bot = Pos2.fromVec2(rot.mulVec(p_bot.addVec(bn.scale(half_f)).addVec(vec2(cap_x, 0.0)).toVec2()));

                out.coloredVertex(alloc, out_top, Color32.TRANSPARENT)?;
                out.coloredVertex(alloc, in_top, fill_c)?;
                out.coloredVertex(alloc, in_bot, fill_c)?;
                out.coloredVertex(alloc, out_bot, Color32.TRANSPARENT)?;
            }

            // Left end-cap feathering.
            out.addTriangle(alloc, base_idx + 0, base_idx + 1, base_idx + 2)?;
            out.addTriangle(alloc, base_idx + 0, base_idx + 2, base_idx + 3)?;

            for (i of 0..(n - 1)) {
                const a = base_idx + u32(4 * i);
                const b = base_idx + u32(4 * (i + 1));
                // Top feather strip
                out.addTriangle(alloc, a + 0, a + 1, b + 0)?;
                out.addTriangle(alloc, a + 1, b + 0, b + 1)?;
                // Solid core strip
                out.addTriangle(alloc, a + 1, a + 2, b + 1)?;
                out.addTriangle(alloc, a + 2, b + 1, b + 2)?;
                // Bottom feather strip
                out.addTriangle(alloc, a + 2, a + 3, b + 2)?;
                out.addTriangle(alloc, a + 3, b + 2, b + 3)?;
            }

            // Right end-cap feathering.
            const e = base_idx + u32(4 * (n - 1));
            out.addTriangle(alloc, e + 0, e + 1, e + 2)?;
            out.addTriangle(alloc, e + 0, e + 2, e + 3)?;
        } else {
            // 2 vertices per column: top, bottom.
            out.reserveVertices(alloc, 2 * n)?;
            out.reserveTriangles(alloc, 2 * (n - 1))?;

            for (i of 0..n) {
                const pt = pts[i];
                const prof = computeBandStrokeProfile(pt, if (has_stroke) stroke.width else 0.0, stroke_kind);
                const p_top = Pos2.fromVec2(rot.mulVec(vec2(pt.x, prof.fill_y.min)));
                const p_bot = Pos2.fromVec2(rot.mulVec(vec2(pt.x, prof.fill_y.max)));
                out.coloredVertex(alloc, p_top, fill_color)?;
                out.coloredVertex(alloc, p_bot, fill_color)?;
            }

            for (i of 0..(n - 1)) {
                const a = base_idx + u32(2 * i);
                const b = base_idx + u32(2 * (i + 1));
                out.addTriangle(alloc, a + 0, a + 1, b + 0)?;
                out.addTriangle(alloc, a + 1, b + 0, b + 1)?;
            }
        }
    }

    // 3. Tessellate the outline stroke around the entire band loop (top edge + right cap + bottom edge + left cap).
    if (has_stroke) {
        let loop_pts: std.ArrayListUnmanaged(PathPoint) = .empty;
        defer loop_pts.deinit(alloc);
        loop_pts.ensureTotalCapacity(alloc, 2 * n)?;

        // Top edge left-to-right.
        for (i of 0..n) {
            const pt = pts[i];
            const p = Pos2.fromVec2(rot.mulVec(vec2(pt.x, pt.y.min)));
            const nrm = rot.mulVec(top_normals.items[i]);
            loop_pts.appendAssumeCapacity(PathPoint{ pos: p, normal: nrm });
        }
        // Bottom edge right-to-left.
        let j: usize = n;
        while (j > 0) {
            j -= 1;
            const pt = pts[j];
            const p = Pos2.fromVec2(rot.mulVec(vec2(pt.x, pt.y.max)));
            const nrm = rot.mulVec(bot_normals.items[j]);
            loop_pts.appendAssumeCapacity(PathPoint{ pos: p, normal: nrm });
        }

        const ps = PathStroke.fromStroke(stroke).withKind(stroke_kind);
        strokePath(alloc, feathering, loop_pts.items, .Closed, ps, out)?;
    }
}

/// Full multi-run `BandShape` tessellator handling discontinuities, pinches, and rotation.
pub fn tessellateBandFull(
    alloc: std.mem.Allocator,
    band: *const BandShape,
    feathering: f32,
    out: *Mesh,
): ! {
    if (!std.math.isFinite(band.angle) || band.points.items.len < 2) return;
    let runs = splitBandRuns(alloc, band.points.items)?;
    defer runs.deinit(alloc);

    for (run of runs.items) {
        const sub = band.points.items[run.start_idx..run.end_idx];
        tessellateBandRun(
            alloc,
            sub,
            band.fill,
            band.stroke,
            band.stroke_kind,
            band.angle,
            feathering,
            out,
        )?;
    }
}

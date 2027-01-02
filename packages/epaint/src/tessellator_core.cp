// packages/epaint/src/tessellator_core.cp — TessellationOptions, PathType, PathPoint, precomputed circle LUTs & Path builder (epaint::tessellator)
const std = @import("std");
import { Pos2, pos2, Vec2, vec2 } from "../../emath/src/index.cp";
import { CornerRadiusF32 } from "./corner_radius_f32.cp";
import { RoundedRect } from "./rounded_rect.cp";
import { OwnedList } from "./util.cp";

/// Precomputed unit-circle vertices for 8-segment circles.
pub const CIRCLE_8: [9]Vec2 = [
    Vec2{ x: 1.000000, y: 0.000000 },
    Vec2{ x: 0.707107, y: 0.707107 },
    Vec2{ x: 0.000000, y: 1.000000 },
    Vec2{ x: -0.707107, y: 0.707107 },
    Vec2{ x: -1.000000, y: 0.000000 },
    Vec2{ x: -0.707107, y: -0.707107 },
    Vec2{ x: 0.000000, y: -1.000000 },
    Vec2{ x: 0.707107, y: -0.707107 },
    Vec2{ x: 1.000000, y: 0.000000 },
];

/// Precomputed unit-circle vertices for 16-segment circles.
pub const CIRCLE_16: [17]Vec2 = [
    Vec2{ x: 1.000000, y: 0.000000 },
    Vec2{ x: 0.923880, y: 0.382683 },
    Vec2{ x: 0.707107, y: 0.707107 },
    Vec2{ x: 0.382683, y: 0.923880 },
    Vec2{ x: 0.000000, y: 1.000000 },
    Vec2{ x: -0.382684, y: 0.923880 },
    Vec2{ x: -0.707107, y: 0.707107 },
    Vec2{ x: -0.923880, y: 0.382683 },
    Vec2{ x: -1.000000, y: 0.000000 },
    Vec2{ x: -0.923880, y: -0.382683 },
    Vec2{ x: -0.707107, y: -0.707107 },
    Vec2{ x: -0.382684, y: -0.923880 },
    Vec2{ x: 0.000000, y: -1.000000 },
    Vec2{ x: 0.382684, y: -0.923879 },
    Vec2{ x: 0.707107, y: -0.707107 },
    Vec2{ x: 0.923880, y: -0.382683 },
    Vec2{ x: 1.000000, y: 0.000000 },
];

/// Precomputed unit-circle vertices for 32-segment circles.
pub const CIRCLE_32: [33]Vec2 = [
    Vec2{ x: 1.000000, y: 0.000000 },
    Vec2{ x: 0.980785, y: 0.195090 },
    Vec2{ x: 0.923880, y: 0.382683 },
    Vec2{ x: 0.831470, y: 0.555570 },
    Vec2{ x: 0.707107, y: 0.707107 },
    Vec2{ x: 0.555570, y: 0.831470 },
    Vec2{ x: 0.382683, y: 0.923880 },
    Vec2{ x: 0.195090, y: 0.980785 },
    Vec2{ x: 0.000000, y: 1.000000 },
    Vec2{ x: -0.195090, y: 0.980785 },
    Vec2{ x: -0.382683, y: 0.923880 },
    Vec2{ x: -0.555570, y: 0.831470 },
    Vec2{ x: -0.707107, y: 0.707107 },
    Vec2{ x: -0.831470, y: 0.555570 },
    Vec2{ x: -0.923880, y: 0.382683 },
    Vec2{ x: -0.980785, y: 0.195090 },
    Vec2{ x: -1.000000, y: 0.000000 },
    Vec2{ x: -0.980785, y: -0.195090 },
    Vec2{ x: -0.923880, y: -0.382683 },
    Vec2{ x: -0.831470, y: -0.555570 },
    Vec2{ x: -0.707107, y: -0.707107 },
    Vec2{ x: -0.555570, y: -0.831470 },
    Vec2{ x: -0.382683, y: -0.923880 },
    Vec2{ x: -0.195090, y: -0.980785 },
    Vec2{ x: 0.000000, y: -1.000000 },
    Vec2{ x: 0.195090, y: -0.980785 },
    Vec2{ x: 0.382683, y: -0.923880 },
    Vec2{ x: 0.555570, y: -0.831470 },
    Vec2{ x: 0.707107, y: -0.707107 },
    Vec2{ x: 0.831470, y: -0.555570 },
    Vec2{ x: 0.923880, y: -0.382683 },
    Vec2{ x: 0.980785, y: -0.195090 },
    Vec2{ x: 1.000000, y: 0.000000 },
];

/// Precomputed unit-circle vertices for 64-segment circles.
pub const CIRCLE_64: [65]Vec2 = [
    Vec2{ x: 1.000000, y: 0.000000 },
    Vec2{ x: 0.995185, y: 0.098017 },
    Vec2{ x: 0.980785, y: 0.195090 },
    Vec2{ x: 0.956940, y: 0.290285 },
    Vec2{ x: 0.923880, y: 0.382683 },
    Vec2{ x: 0.881921, y: 0.471397 },
    Vec2{ x: 0.831470, y: 0.555570 },
    Vec2{ x: 0.773010, y: 0.634393 },
    Vec2{ x: 0.707107, y: 0.707107 },
    Vec2{ x: 0.634393, y: 0.773010 },
    Vec2{ x: 0.555570, y: 0.831470 },
    Vec2{ x: 0.471397, y: 0.881921 },
    Vec2{ x: 0.382683, y: 0.923880 },
    Vec2{ x: 0.290285, y: 0.956940 },
    Vec2{ x: 0.195090, y: 0.980785 },
    Vec2{ x: 0.098017, y: 0.995185 },
    Vec2{ x: 0.000000, y: 1.000000 },
    Vec2{ x: -0.098017, y: 0.995185 },
    Vec2{ x: -0.195090, y: 0.980785 },
    Vec2{ x: -0.290285, y: 0.956940 },
    Vec2{ x: -0.382683, y: 0.923880 },
    Vec2{ x: -0.471397, y: 0.881921 },
    Vec2{ x: -0.555570, y: 0.831470 },
    Vec2{ x: -0.634393, y: 0.773010 },
    Vec2{ x: -0.707107, y: 0.707107 },
    Vec2{ x: -0.773010, y: 0.634393 },
    Vec2{ x: -0.831470, y: 0.555570 },
    Vec2{ x: -0.881921, y: 0.471397 },
    Vec2{ x: -0.923880, y: 0.382683 },
    Vec2{ x: -0.956940, y: 0.290285 },
    Vec2{ x: -0.980785, y: 0.195090 },
    Vec2{ x: -0.995185, y: 0.098017 },
    Vec2{ x: -1.000000, y: 0.000000 },
    Vec2{ x: -0.995185, y: -0.098017 },
    Vec2{ x: -0.980785, y: -0.195090 },
    Vec2{ x: -0.956940, y: -0.290285 },
    Vec2{ x: -0.923880, y: -0.382683 },
    Vec2{ x: -0.881921, y: -0.471397 },
    Vec2{ x: -0.831470, y: -0.555570 },
    Vec2{ x: -0.773010, y: -0.634393 },
    Vec2{ x: -0.707107, y: -0.707107 },
    Vec2{ x: -0.634393, y: -0.773010 },
    Vec2{ x: -0.555570, y: -0.831470 },
    Vec2{ x: -0.471397, y: -0.881921 },
    Vec2{ x: -0.382683, y: -0.923880 },
    Vec2{ x: -0.290285, y: -0.956940 },
    Vec2{ x: -0.195090, y: -0.980785 },
    Vec2{ x: -0.098017, y: -0.995185 },
    Vec2{ x: 0.000000, y: -1.000000 },
    Vec2{ x: 0.098017, y: -0.995185 },
    Vec2{ x: 0.195090, y: -0.980785 },
    Vec2{ x: 0.290285, y: -0.956940 },
    Vec2{ x: 0.382683, y: -0.923880 },
    Vec2{ x: 0.471397, y: -0.881921 },
    Vec2{ x: 0.555570, y: -0.831470 },
    Vec2{ x: 0.634393, y: -0.773010 },
    Vec2{ x: 0.707107, y: -0.707107 },
    Vec2{ x: 0.773010, y: -0.634393 },
    Vec2{ x: 0.831470, y: -0.555570 },
    Vec2{ x: 0.881921, y: -0.471397 },
    Vec2{ x: 0.923880, y: -0.382683 },
    Vec2{ x: 0.956940, y: -0.290285 },
    Vec2{ x: 0.980785, y: -0.195090 },
    Vec2{ x: 0.995185, y: -0.098017 },
    Vec2{ x: 1.000000, y: 0.000000 },
];

/// Whether a path is open-ended or closed into a loop.
pub enum PathType {
    Open,
    Closed,

    pub fn eq(other: PathType): bool {
        return _ == other;
    }
}

/// Tessellation quality and debug options.
pub struct TessellationOptions {
    /// Smooth out shape edges using anti-aliasing feathering (default true).
    feathering: bool = true,
    /// Width of feathering in physical pixels (default 1.0).
    feathering_size_in_pixels: f32 = 1.0,
    /// Cull shapes outside the clip rect before tessellating (default true).
    coarse_tessellation_culling: bool = true,
    /// Use pre-rasterized discs from the font atlas for small filled circles (default true).
    prerasterized_discs: bool = true,
    /// Align text to physical pixel grid (default true).
    round_text_to_pixels: bool = true,
    /// Align right-angled line segments to physical pixel grid (default true).
    round_line_segments_to_pixels: bool = true,
    /// Align rectangles to physical pixel grid (default true).
    round_rects_to_pixels: bool = true,
    /// Paint clip rectangles as debug outlines.
    debug_paint_clip_rects: bool = false,
    /// Paint text bounding boxes as debug outlines.
    debug_paint_text_rects: bool = false,
    /// Ignore clip rectangles during tessellation.
    debug_ignore_clip_rects: bool = false,
    /// Max distance between Bézier curve and flattened polyline (default 0.1).
    bezier_tolerance: f32 = 0.1,
    /// Float comparison epsilon (default 1e-5).
    epsilon: f32 = 1.0e-5,
    /// Parallel tessellation hint.
    parallel_tessellation: bool = true,
    /// Validate generated meshes.
    validate_meshes: bool = false,

    pub static fn default(): TessellationOptions {
        return TessellationOptions{
            feathering: true,
            feathering_size_in_pixels: 1.0,
            coarse_tessellation_culling: true,
            prerasterized_discs: true,
            round_text_to_pixels: true,
            round_line_segments_to_pixels: true,
            round_rects_to_pixels: true,
            debug_paint_clip_rects: false,
            debug_paint_text_rects: false,
            debug_ignore_clip_rects: false,
            bezier_tolerance: 0.1,
            epsilon: 1.0e-5,
            parallel_tessellation: true,
            validate_meshes: false,
        };
    }

    pub fn eq(other: TessellationOptions): bool {
        return _.feathering == other.feathering
            && _.feathering_size_in_pixels == other.feathering_size_in_pixels
            && _.coarse_tessellation_culling == other.coarse_tessellation_culling
            && _.prerasterized_discs == other.prerasterized_discs
            && _.round_text_to_pixels == other.round_text_to_pixels
            && _.round_line_segments_to_pixels == other.round_line_segments_to_pixels
            && _.round_rects_to_pixels == other.round_rects_to_pixels
            && _.debug_paint_clip_rects == other.debug_paint_clip_rects
            && _.debug_paint_text_rects == other.debug_paint_text_rects
            && _.debug_ignore_clip_rects == other.debug_ignore_clip_rects
            && _.bezier_tolerance == other.bezier_tolerance
            && _.epsilon == other.epsilon
            && _.parallel_tessellation == other.parallel_tessellation
            && _.validate_meshes == other.validate_meshes;
    }
}

/// A vertex along a 2D tessellation path paired with its outward normal.
pub struct PathPoint {
    pos: Pos2 = Pos2.ZERO,
    /// Outward normal used for stroke extrusion and anti-aliasing feathering.
    normal: Vec2 = Vec2.ZERO,
}

/// Connected 2D path scratchpad used during tessellation.
pub struct Path {
    points: OwnedList<PathPoint> = OwnedList<PathPoint>.init(),

    pub static fn default(): Path {
        return Path{ points: OwnedList<PathPoint>.init() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.points.deinit(alloc);
    }

    pub fn clear(*_) {
        _.points.clearRetainingCapacity();
    }

    pub fn reserve(*_, alloc: std.mem.Allocator, additional: usize): ! {
        _.points.ensureUnusedCapacity(alloc, additional)?;
    }

    pub fn len(): usize {
        return _.points.items.len;
    }

    pub fn addPoint(*_, alloc: std.mem.Allocator, pos: Pos2, normal: Vec2): ! {
        _.points.append(alloc, PathPoint{ pos: pos, normal: normal })?;
    }

    /// Append a circle centered at `center` with `radius` using adaptive precomputed LOD vertices.
    pub fn addCircle(*_, alloc: std.mem.Allocator, center: Pos2, radius: f32): ! {
        if (radius <= 2.0) {
            _.reserve(alloc, CIRCLE_8.len)?;
            for (n of CIRCLE_8) {
                _.points.appendAssumeCapacity(PathPoint{ pos: center.addVec(n.scale(radius)), normal: n });
            }
        } else if (radius <= 5.0) {
            _.reserve(alloc, CIRCLE_16.len)?;
            for (n of CIRCLE_16) {
                _.points.appendAssumeCapacity(PathPoint{ pos: center.addVec(n.scale(radius)), normal: n });
            }
        } else if (radius < 18.0) {
            _.reserve(alloc, CIRCLE_32.len)?;
            for (n of CIRCLE_32) {
                _.points.appendAssumeCapacity(PathPoint{ pos: center.addVec(n.scale(radius)), normal: n });
            }
        } else if (radius < 50.0) {
            _.reserve(alloc, CIRCLE_64.len)?;
            for (n of CIRCLE_64) {
                _.points.appendAssumeCapacity(PathPoint{ pos: center.addVec(n.scale(radius)), normal: n });
            }
        } else {
            const segs: usize = 128;
            _.reserve(alloc, segs + 1)?;
            const tau: f32 = 2.0 * std.math.pi;
            for (i of 0..(segs + 1)) {
                const a = tau * f32(i) / f32(segs);
                const n = vec2(@cos(a), @sin(a));
                _.points.appendAssumeCapacity(PathPoint{ pos: center.addVec(n.scale(radius)), normal: n });
            }
        }
    }

    /// Append a single line segment with its perpendicular normal.
    pub fn addLineSegment(*_, alloc: std.mem.Allocator, pts: [2]Pos2): ! {
        _.reserve(alloc, 2)?;
        const normal = pts[1].subPos(pts[0]).normalized().rot90();
        _.points.appendAssumeCapacity(PathPoint{ pos: pts[0], normal: normal });
        _.points.appendAssumeCapacity(PathPoint{ pos: pts[1], normal: normal });
    }

    /// Append an open polyline with miter joins and sharp-corner beveling.
    pub fn addOpenPoints(*_, alloc: std.mem.Allocator, pts: []const Pos2): ! {
        const n = pts.len;
        if (n < 2) return;
        if (n == 2) {
            const pair: [2]Pos2 = [pts[0], pts[1]];
            _.addLineSegment(alloc, pair)?;
            return;
        }
        _.reserve(alloc, n)?;
        let n0 = pts[1].subPos(pts[0]).normalized().rot90();
        _.addPoint(alloc, pts[0], n0)?;

        for (i of 1..(n - 1)) {
            let n1 = pts[i + 1].subPos(pts[i]).normalized().rot90();
            if (n0.eq(Vec2.ZERO)) {
                n0 = n1;
            } else if (n1.eq(Vec2.ZERO)) {
                n1 = n0;
            }
            const normal = n0.add(n1).scale(0.5);
            const length_sq = normal.lengthSq();
            if (length_sq < 0.5) {
                // Bevel sharp corners (< 90 degrees).
                const center_n = normal.normalized();
                const n0c = n0.add(center_n).scale(0.5);
                const n1c = n1.add(center_n).scale(0.5);
                const l0 = n0c.lengthSq();
                const l1 = n1c.lengthSq();
                _.addPoint(alloc, pts[i], if (l0 > 1e-6) n0c.divScalar(l0) else n0)?;
                _.addPoint(alloc, pts[i], if (l1 > 1e-6) n1c.divScalar(l1) else n1)?;
            } else {
                _.addPoint(alloc, pts[i], normal.divScalar(length_sq))?;
            }
            n0 = n1;
        }
        const last_n = pts[n - 1].subPos(pts[n - 2]).normalized().rot90();
        _.addPoint(alloc, pts[n - 1], last_n)?;
    }

    /// Append a closed polygon loop with mitered outward normals.
    pub fn addLineLoop(*_, alloc: std.mem.Allocator, pts: []const Pos2): ! {
        const n = pts.len;
        if (n < 2) return;
        _.reserve(alloc, n)?;

        let n0 = pts[0].subPos(pts[n - 1]).normalized().rot90();
        for (i of 0..n) {
            const next_i = if (i + 1 == n) 0 else i + 1;
            let n1 = pts[next_i].subPos(pts[i]).normalized().rot90();
            if (n0.eq(Vec2.ZERO)) {
                n0 = n1;
            } else if (n1.eq(Vec2.ZERO)) {
                n1 = n0;
            }
            const normal = n0.add(n1).scale(0.5);
            const length_sq = normal.lengthSq();
            if (length_sq > 1e-6) {
                _.addPoint(alloc, pts[i], normal.divScalar(length_sq))?;
            } else {
                _.addPoint(alloc, pts[i], n0)?;
            }
            n0 = n1;
        }
    }
}

/// Add one quadrant of a circle (0=SE, 1=SW, 2=NW, 3=NE) to a `Pos2` list.
pub fn addCircleQuadrant(alloc: std.mem.Allocator, out: *OwnedList<Pos2>, center: Pos2, radius: f32, quadrant: usize): ! {
    if (radius <= 0.0) {
        out.append(alloc, center)?;
    } else if (radius <= 2.0) {
        const off = quadrant * 2;
        for (k of 0..3) {
            out.append(alloc, center.addVec(CIRCLE_8[off + usize(k)].scale(radius)))?;
        }
    } else if (radius <= 5.0) {
        const off = quadrant * 4;
        for (k of 0..5) {
            out.append(alloc, center.addVec(CIRCLE_16[off + usize(k)].scale(radius)))?;
        }
    } else if (radius < 18.0) {
        const off = quadrant * 8;
        for (k of 0..9) {
            out.append(alloc, center.addVec(CIRCLE_32[off + usize(k)].scale(radius)))?;
        }
    } else if (radius < 50.0) {
        const off = quadrant * 16;
        for (k of 0..17) {
            out.append(alloc, center.addVec(CIRCLE_64[off + usize(k)].scale(radius)))?;
        }
    } else {
        const segs: usize = 32;
        const start_angle = @as(f32, @floatFromInt(quadrant)) * 0.5 * std.math.pi;
        for (i of 0..(segs + 1)) {
            const a = start_angle + (0.5 * std.math.pi) * @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(segs));
            out.append(alloc, center.addVec(vec2(@cos(a), @sin(a)).scale(radius)))?;
        }
    }
}

/// Populate `out` with the clockwise perimeter vertices of a `RoundedRect`.
pub fn roundedRectanglePath(alloc: std.mem.Allocator, out: *OwnedList<Pos2>, rr: RoundedRect): ! {
    out.clearRetainingCapacity();
    const parts = rr.intoParts();
    const rect = parts.rect;
    const cr = parts.corner_radius;
    const min = rect.min;
    const max = rect.max;

    if (cr.eq(CornerRadiusF32.ZERO)) {
        out.ensureUnusedCapacity(alloc, 4)?;
        out.appendAssumeCapacity(pos2(min.x, min.y));
        out.appendAssumeCapacity(pos2(max.x, min.y));
        out.appendAssumeCapacity(pos2(max.x, max.y));
        out.appendAssumeCapacity(pos2(min.x, max.y));
        return;
    }

    const eps = 1.1920929e-7 * rect.size().maxElem();
    addCircleQuadrant(alloc, out, pos2(max.x - cr.se, max.y - cr.se), cr.se, 0)?;
    if (rect.width() <= cr.se + cr.sw + eps && out.items.len > 0) * = out.pop();

    addCircleQuadrant(alloc, out, pos2(min.x + cr.sw, max.y - cr.sw), cr.sw, 1)?;
    if (rect.height() <= cr.sw + cr.nw + eps && out.items.len > 0) * = out.pop();

    addCircleQuadrant(alloc, out, pos2(min.x + cr.nw, min.y + cr.nw), cr.nw, 2)?;
    if (rect.width() <= cr.nw + cr.ne + eps && out.items.len > 0) * = out.pop();

    addCircleQuadrant(alloc, out, pos2(max.x - cr.ne, min.y + cr.ne), cr.ne, 3)?;
    if (rect.height() <= cr.ne + cr.se + eps && out.items.len > 0) * = out.pop();
}

/// Compute twice the signed clockwise area of a closed polygon in screen space (+X right, +Y down).
pub fn cwSignedArea(pts: []const PathPoint): f32 {
    const n = pts.len;
    if (n < 3) return 0.0;
    let area: f32 = 0.0;
    for (i of 0..n) {
        const iu = usize(i);
        const p0 = pts[iu].pos;
        const p1 = pts[(iu + 1) % n].pos;
        area += (p1.x - p0.x) * (p1.y + p0.y);
    }
    return -area;
}

/// Reverse a closed `PathPoint` slice and flip its normals if it is counter-clockwise.
pub fn ensureClockwise(pts: *[]PathPoint) {
    if (cwSignedArea(pts) < 0.0) {
        std.mem.reverse(PathPoint, pts);
        for (*p of pts) {
            p.normal = p.normal.neg();
        }
    }
}

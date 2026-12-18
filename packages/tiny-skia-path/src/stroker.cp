// Ported 1:1 from tiny-skia-path@0.12.0 `src/stroker.rs` (based on SkStroke.cpp)
const std = @import("std");
import { NonZeroPositiveF32, NormalizedF32 } from "strict-num";
import { NormalizedF32Exclusive } from "./floating_point.cp";
import { Point } from "./point.cp";
import { Transform } from "./transform.cp";
import { Path, PathBuilder, PathSegment, PathSegmentsIter } from "./path.cp";
import { StrokeDash } from "./dash.cp";
import {
    PathDirection,
    Conic,
    newTValues,
    chopCubicAt2,
    findUnitQuadRoots,
    findQuadMaxCurvature,
    evalQuadAt,
    evalQuadTangentAt,
    findCubicMaxCurvature,
    evalCubicPosAt,
    evalCubicTangentAt,
    findCubicInflections,
    findCubicCusp,
} from "./path_geometry.cp";
import {
    SCALAR_NEARLY_ZERO,
    SCALAR_ROOT_2_OVER_2,
    half,
    sqr,
    invert as scalarInvert,
    isFinite,
    isNearlyZero,
    f32Min,
    f32Max,
} from "./scalar.cp";

// ============================================================================
// Public Stroke Configuration Types
// ============================================================================

/// Draws at the beginning and end of an open path contour.
pub enum LineCap {
    /// No stroke extension.
    Butt,
    /// Adds semicircle cap.
    Round,
    /// Adds square extension.
    Square,
}

/// Specifies how corners are drawn when a shape is stroked.
pub enum LineJoin {
    /// Extends to miter limit, then switches to bevel.
    Miter,
    /// Extends to miter limit, then clips the corner.
    MiterClip,
    /// Adds circular arc join.
    Round,
    /// Connects outside edges directly.
    Bevel,
}

/// Stroke properties.
pub struct Stroke {
    /// Stroke thickness (>= 0.0; 0.0 = hairline). Default: `1.0`.
    pub width: f32,
    /// Limit at which a sharp corner is beveled/clipped. Default: `4.0`.
    pub miter_limit: f32,
    /// Line cap style. Default: `LineCap.Butt`.
    pub line_cap: LineCap,
    /// Line join style. Default: `LineJoin.Miter`.
    pub line_join: LineJoin,
    /// Optional stroke dash configuration. Default: `null`.
    pub dash: StrokeDash?,

    pub static fn default(): Stroke {
        return Stroke {
            width: 1.0,
            miter_limit: 4.0,
            line_cap: LineCap.Butt,
            line_join: LineJoin.Miter,
            dash: null,
        };
    }
}

// ============================================================================
// Internal Stroker Enums & Helpers
// ============================================================================

const QUAD_RECURSIVE_LIMIT: usize = 3;
const RECURSIVE_LIMITS: [4]i32 = [5 * 3, 26 * 3, 11 * 3, 11 * 3];

enum ReductionType {
    Point,
    Line,
    Quad,
    Degenerate,
    Degenerate2,
    Degenerate3,
}

enum StrokeType {
    Outer,
    Inner,
}

enum ResultType {
    Split,
    Degenerate,
    Quad,
}

enum IntersectRayType {
    CtrlPt,
    ResultType,
}

enum AngleType {
    Nearly180,
    Sharp,
    Shallow,
    NearlyLine,
}

struct SwappableBuilders {
    inner: *PathBuilder,
    outer: *PathBuilder,

    pub fn swap(*_) {
        const tmp = _.inner;
        _.inner = _.outer;
        _.outer = tmp;
    }
}

struct QuadLinearResult {
    reduction: Point,
    kind: ReductionType,
}

struct QuadConstruct {
    quad: [3]Point,
    tangent_start: Point,
    tangent_end: Point,
    start_t: NormalizedF32,
    mid_t: NormalizedF32,
    end_t: NormalizedF32,
    start_set: bool,
    end_set: bool,
    opposite_tangents: bool,

    pub static fn default(): QuadConstruct {
        return QuadConstruct {
            quad: [Point.zero(), Point.zero(), Point.zero()],
            tangent_start: Point.zero(),
            tangent_end: Point.zero(),
            start_t: NormalizedF32.ZERO,
            mid_t: NormalizedF32.ZERO,
            end_t: NormalizedF32.ZERO,
            start_set: false,
            end_set: false,
            opposite_tangents: false,
        };
    }

    pub fn init(*_, start: NormalizedF32, end: NormalizedF32): bool {
        _.start_t = start;
        _.mid_t = NormalizedF32.newClamped(half(start.get() + end.get()));
        _.end_t = end;
        _.start_set = false;
        _.end_set = false;
        return _.start_t.get() < _.mid_t.get() && _.mid_t.get() < _.end_t.get();
    }

    pub fn initWithStart(*_, parent: QuadConstruct): bool {
        if (!_.init(parent.start_t, parent.mid_t)) {
            return false;
        }
        _.quad[0] = parent.quad[0];
        _.tangent_start = parent.tangent_start;
        _.start_set = true;
        return true;
    }

    pub fn initWithEnd(*_, parent: QuadConstruct): bool {
        if (!_.init(parent.mid_t, parent.end_t)) {
            return false;
        }
        _.quad[2] = parent.quad[2];
        _.tangent_end = parent.tangent_end;
        _.end_set = true;
        return true;
    }
}

// ============================================================================
// PathStroker (mirrors `PathStroker` in `src/stroker.rs`)
// ============================================================================

/// Convenience free function mirroring `Path::stroke`.
pub fn strokePath(alloc: std.mem.Allocator, path: Path, stroke_cfg: Stroke, resolution_scale: f32): Path? {
    let stroker = PathStroker.init(alloc);
    defer stroker.deinit();
    return stroker.stroke(path, stroke_cfg, resolution_scale);
}

/// A reusable Bezier path stroker.
pub struct PathStroker {
    alloc: std.mem.Allocator,
    radius: f32,
    inv_miter_limit: f32,
    res_scale: f32,
    inv_res_scale: f32,
    inv_res_scale_squared: f32,

    first_normal: Point,
    prev_normal: Point,
    first_unit_normal: Point,
    prev_unit_normal: Point,

    first_pt: Point,
    prev_pt: Point,

    first_outer_pt: Point,
    first_outer_pt_index_in_contour: usize,
    segment_count: i32,
    prev_is_line: bool,

    active_cap: LineCap,
    active_join: LineJoin,

    inner: PathBuilder,
    outer: PathBuilder,
    cusper: PathBuilder,

    stroke_type: StrokeType,

    recursion_depth: i32,
    found_tangents: bool,
    join_completed: bool,

    /// Creates a new `PathStroker` backed by `alloc`.
    pub static fn init(alloc: std.mem.Allocator): PathStroker {
        return PathStroker {
            alloc: alloc,
            radius: 0.0,
            inv_miter_limit: 0.0,
            res_scale: 1.0,
            inv_res_scale: 1.0,
            inv_res_scale_squared: 1.0,

            first_normal: Point.zero(),
            prev_normal: Point.zero(),
            first_unit_normal: Point.zero(),
            prev_unit_normal: Point.zero(),

            first_pt: Point.zero(),
            prev_pt: Point.zero(),

            first_outer_pt: Point.zero(),
            first_outer_pt_index_in_contour: 0,
            segment_count: -1,
            prev_is_line: false,

            active_cap: LineCap.Butt,
            active_join: LineJoin.Miter,

            inner: PathBuilder.init(alloc),
            outer: PathBuilder.init(alloc),
            cusper: PathBuilder.init(alloc),

            stroke_type: StrokeType.Outer,

            recursion_depth: 0,
            found_tangents: false,
            join_completed: false,
        };
    }

    /// Free internal reusable buffers.
    pub fn deinit(*_) {
        _.inner.deinit();
        _.outer.deinit();
        _.cusper.deinit();
    }

    /// Computes a resolution scale from `ts`.
    pub static fn computeResolutionScale(ts: Transform): f32 {
        const sx = Point.fromXy(ts.sx, ts.kx).length();
        const sy = Point.fromXy(ts.ky, ts.sy).length();
        if (isFinite(sx) && isFinite(sy)) {
            const sc = f32Max(sx, sy);
            if (sc > 0.0) {
                return sc;
            }
        }
        return 1.0;
    }

    /// Stokes `path` using `stroke_cfg` and `resolution_scale`.
    /// Can be called multiple times to reuse allocated buffers.
    pub fn stroke(*_, path: Path, stroke_cfg: Stroke, resolution_scale: f32): Path? {
        const width = NonZeroPositiveF32.new(stroke_cfg.width) orelse return null;
        return _.strokeInner(
            path,
            width,
            stroke_cfg.miter_limit,
            stroke_cfg.line_cap,
            stroke_cfg.line_join,
            resolution_scale,
        );
    }

    fn strokeInner(
        *_,
        path: Path,
        width: NonZeroPositiveF32,
        miter_limit: f32,
        line_cap: LineCap,
        line_join_in: LineJoin,
        res_scale: f32,
    ): Path? {
        let line_join = line_join_in;
        let inv_miter_limit: f32 = 0.0;

        if (line_join == LineJoin.Miter) {
            if (miter_limit <= 1.0) {
                line_join = LineJoin.Bevel;
            } else {
                inv_miter_limit = scalarInvert(miter_limit);
            }
        }
        if (line_join == LineJoin.MiterClip) {
            inv_miter_limit = scalarInvert(miter_limit);
        }

        _.res_scale = res_scale;
        _.inv_res_scale = scalarInvert(res_scale * 4.0);
        _.inv_res_scale_squared = sqr(_.inv_res_scale);

        _.radius = half(width.get());
        _.inv_miter_limit = inv_miter_limit;

        _.first_normal = Point.zero();
        _.prev_normal = Point.zero();
        _.first_unit_normal = Point.zero();
        _.prev_unit_normal = Point.zero();

        _.first_pt = Point.zero();
        _.prev_pt = Point.zero();

        _.first_outer_pt = Point.zero();
        _.first_outer_pt_index_in_contour = 0;
        _.segment_count = -1;
        _.prev_is_line = false;

        _.active_cap = line_cap;
        _.active_join = line_join;

        _.inner.clear();
        _.inner.reserve(path.verbs().len, path.points().len);

        _.outer.clear();
        _.outer.reserve(path.verbs().len * 3, path.points().len * 3);

        _.cusper.clear();

        _.stroke_type = StrokeType.Outer;
        _.recursion_depth = 0;
        _.found_tangents = false;
        _.join_completed = false;

        let last_segment_is_line = false;
        let iter = path.segments();
        iter.setAutoClose(true);

        while (seg := iter.next()) {
            switch (seg) {
                .MoveTo => |p| {
                    _.moveTo(p);
                },
                .LineTo => |p| {
                    _.lineTo(p, &iter);
                    last_segment_is_line = true;
                },
                .QuadTo => |q| {
                    _.quadTo(q.p0, q.p1);
                    last_segment_is_line = false;
                },
                .CubicTo => |c| {
                    _.cubicTo(c.p0, c.p1, c.p2);
                    last_segment_is_line = false;
                },
                .Close => {
                    if (line_cap != LineCap.Butt) {
                        if (_.hasOnlyMoveTo()) {
                            _.lineTo(_.moveToPt(), null);
                            last_segment_is_line = true;
                            continue;
                        }
                        if (_.isCurrentContourEmpty()) {
                            last_segment_is_line = true;
                            continue;
                        }
                    }
                    _.close(last_segment_is_line);
                },
            }
        }

        return _.finish(last_segment_is_line);
    }

    fn builders(*_): SwappableBuilders {
        return SwappableBuilders {
            inner: &_.inner,
            outer: &_.outer,
        };
    }

    fn moveToPt(): Point {
        return _.first_pt;
    }

    fn moveTo(*_, p: Point) {
        if (_.segment_count > 0) {
            _.finishContour(false, false);
        }
        _.segment_count = 0;
        _.first_pt = p;
        _.prev_pt = p;
        _.join_completed = false;
    }

    fn lineTo(*_, p: Point, iter_opt: (*const PathSegmentsIter)?) {
        const teeny_line = _.prev_pt.equalsWithinTolerance(p, SCALAR_NEARLY_ZERO * _.inv_res_scale);
        if (_.active_cap == LineCap.Butt && teeny_line) {
            return;
        }
        if (teeny_line) {
            if (_.join_completed) {
                return;
            }
            if (it := iter_opt) {
                if (it.hasValidTangent()) {
                    return;
                }
            }
        }

        let normal = Point.zero();
        let unit_normal = Point.zero();
        if (!_.preJoinTo(p, true, &normal, &unit_normal)) {
            return;
        }

        _.outer.lineTo(p.x + normal.x, p.y + normal.y);
        _.inner.lineTo(p.x - normal.x, p.y - normal.y);
        _.postJoinTo(p, normal, unit_normal);
    }

    fn quadTo(*_, p1: Point, p2: Point) {
        const quad: [3]Point = [_.prev_pt, p1, p2];
        const linear = checkQuadLinear(&quad);
        if (linear.kind == ReductionType.Point || linear.kind == ReductionType.Line) {
            _.lineTo(p2, null);
            return;
        }
        if (linear.kind == ReductionType.Degenerate) {
            _.lineTo(linear.reduction, null);
            const save_join = _.active_join;
            _.active_join = LineJoin.Round;
            _.lineTo(p2, null);
            _.active_join = save_join;
            return;
        }

        let normal_ab = Point.zero();
        let unit_ab = Point.zero();
        let normal_bc = Point.zero();
        let unit_bc = Point.zero();
        if (!_.preJoinTo(p1, false, &normal_ab, &unit_ab)) {
            _.lineTo(p2, null);
            return;
        }

        let quad_points = QuadConstruct.default();
        _.initQuad(StrokeType.Outer, NormalizedF32.ZERO, NormalizedF32.ONE, &quad_points);
        * = _.quadStroke(&quad, &quad_points);
        _.initQuad(StrokeType.Inner, NormalizedF32.ZERO, NormalizedF32.ONE, &quad_points);
        * = _.quadStroke(&quad, &quad_points);

        const ok = setNormalUnitNormal(quad[1], quad[2], _.res_scale, _.radius, &normal_bc, &unit_bc);
        if (!ok) {
            normal_bc = normal_ab;
            unit_bc = unit_ab;
        }
        _.postJoinTo(p2, normal_bc, unit_bc);
    }

    fn cubicTo(*_, pt1: Point, pt2: Point, pt3: Point) {
        const cubic: [4]Point = [_.prev_pt, pt1, pt2, pt3];
        let reduction: [3]Point = [Point.zero(), Point.zero(), Point.zero()];
        let tangent_pt = Point.zero();
        const reduction_type = checkCubicLinear(&cubic, &reduction, &tangent_pt);

        if (reduction_type == ReductionType.Point || reduction_type == ReductionType.Line) {
            _.lineTo(pt3, null);
            return;
        }
        if (reduction_type == ReductionType.Degenerate
            || reduction_type == ReductionType.Degenerate2
            || reduction_type == ReductionType.Degenerate3)
        {
            _.lineTo(reduction[0], null);
            const save_join = _.active_join;
            _.active_join = LineJoin.Round;
            if (reduction_type == ReductionType.Degenerate2 || reduction_type == ReductionType.Degenerate3) {
                _.lineTo(reduction[1], null);
            }
            if (reduction_type == ReductionType.Degenerate3) {
                _.lineTo(reduction[2], null);
            }
            _.lineTo(pt3, null);
            _.active_join = save_join;
            return;
        }

        let normal_ab = Point.zero();
        let unit_ab = Point.zero();
        let normal_cd = Point.zero();
        let unit_cd = Point.zero();
        if (!_.preJoinTo(tangent_pt, false, &normal_ab, &unit_ab)) {
            _.lineTo(pt3, null);
            return;
        }

        let t_buf = newTValues();
        const t_values = findCubicInflections(&cubic, &t_buf);
        let last_t = NormalizedF32.ZERO;
        for (index of 0..(t_values.len + 1)) {
            const next_t = if (index < t_values.len)
                t_values[index].toNormalized()
            else
                NormalizedF32.ONE;

            let quad_points = QuadConstruct.default();
            _.initQuad(StrokeType.Outer, last_t, next_t, &quad_points);
            * = _.cubicStroke(&cubic, &quad_points);
            _.initQuad(StrokeType.Inner, last_t, next_t, &quad_points);
            * = _.cubicStroke(&cubic, &quad_points);
            last_t = next_t;
        }

        if (cusp := findCubicCusp(&cubic)) {
            const cusp_loc = evalCubicPosAt(&cubic, cusp.toNormalized());
            _.cusper.pushCircle(cusp_loc.x, cusp_loc.y, _.radius);
        }

        _.setCubicEndNormal(&cubic, normal_ab, unit_ab, &normal_cd, &unit_cd);
        _.postJoinTo(pt3, normal_cd, unit_cd);
    }

    fn cubicStroke(*_, cubic: *const [4]Point, quad_points: *QuadConstruct): bool {
        if (!_.found_tangents) {
            const result_type = _.tangentsMeet(cubic, quad_points);
            if (result_type != ResultType.Quad) {
                const ok = pointsWithinDist(quad_points.quad[0], quad_points.quad[2], _.inv_res_scale);
                if ((result_type == ResultType.Degenerate || ok) && _.cubicMidOnLine(cubic, quad_points)) {
                    _.addDegenerateLine(quad_points.*);
                    return true;
                }
            } else {
                _.found_tangents = true;
            }
        }

        if (_.found_tangents) {
            const result_type = _.compareQuadCubic(cubic, quad_points);
            if (result_type == ResultType.Quad) {
                const st = quad_points.quad;
                if (_.stroke_type == StrokeType.Outer) {
                    _.outer.quadTo(st[1].x, st[1].y, st[2].x, st[2].y);
                } else {
                    _.inner.quadTo(st[1].x, st[1].y, st[2].x, st[2].y);
                }
                return true;
            }
            if (result_type == ResultType.Degenerate) {
                if (!quad_points.opposite_tangents) {
                    _.addDegenerateLine(quad_points.*);
                    return true;
                }
            }
        }

        if (!isFinite(quad_points.quad[2].x) || !isFinite(quad_points.quad[2].y)) {
            return false;
        }

        _.recursion_depth += 1;
        const limit_idx: usize = if (_.found_tangents) 1 else 0;
        if (_.recursion_depth > RECURSIVE_LIMITS[limit_idx]) {
            return false;
        }

        let half_q = QuadConstruct.default();
        if (!half_q.initWithStart(quad_points.*)) {
            _.addDegenerateLine(quad_points.*);
            _.recursion_depth -= 1;
            return true;
        }
        if (!_.cubicStroke(cubic, &half_q)) {
            return false;
        }

        if (!half_q.initWithEnd(quad_points.*)) {
            _.addDegenerateLine(quad_points.*);
            _.recursion_depth -= 1;
            return true;
        }
        if (!_.cubicStroke(cubic, &half_q)) {
            return false;
        }

        _.recursion_depth -= 1;
        return true;
    }

    fn cubicMidOnLine(cubic: *const [4]Point, quad_points: *QuadConstruct): bool {
        let stroke_mid = Point.zero();
        _.cubicQuadMid(cubic, quad_points, &stroke_mid);
        const dist = ptToLine(stroke_mid, quad_points.quad[0], quad_points.quad[2]);
        return dist < _.inv_res_scale_squared;
    }

    fn cubicQuadMid(cubic: *const [4]Point, quad_points: *QuadConstruct, mid: *Point) {
        let cubic_mid_pt = Point.zero();
        _.cubicPerpRay(cubic, quad_points.mid_t, &cubic_mid_pt, mid, null);
    }

    fn cubicPerpRay(
        cubic: *const [4]Point,
        t: NormalizedF32,
        t_pt: *Point,
        on_pt: *Point,
        tangent: (*Point)?,
    ) {
        t_pt.* = evalCubicPosAt(cubic, t);
        let dxy = evalCubicTangentAt(cubic, t);

        let chopped: [7]Point = [Point.zero(); 7];
        if (dxy.x == 0.0 && dxy.y == 0.0) {
            let c_points: []const Point = cubic[0..];
            if (isNearlyZero(t.get())) {
                dxy = cubic[2].sub(cubic[0]);
            } else if (isNearlyZero(1.0 - t.get())) {
                dxy = cubic[3].sub(cubic[1]);
            } else {
                const tt = NormalizedF32Exclusive.new(t.get()).?;
                chopCubicAt2(cubic, tt, chopped[0..]);
                dxy = chopped[3].sub(chopped[2]);
                if (dxy.x == 0.0 && dxy.y == 0.0) {
                    dxy = chopped[3].sub(chopped[1]);
                    c_points = chopped[0..];
                }
            }
            if (dxy.x == 0.0 && dxy.y == 0.0) {
                dxy = c_points[3].sub(c_points[0]);
            }
        }

        _.setRayPoints(t_pt.*, &dxy, on_pt, tangent);
    }

    fn setCubicEndNormal(
        cubic: *const [4]Point,
        normal_ab: Point,
        unit_normal_ab: Point,
        normal_cd: *Point,
        unit_normal_cd: *Point,
    ) {
        let ab = cubic[1].sub(cubic[0]);
        let cd = cubic[3].sub(cubic[2]);
        let degenerate_ab = degenerateVector(ab);
        let degenerate_cb = degenerateVector(cd);

        if (degenerate_ab && degenerate_cb) {
            normal_cd.* = normal_ab;
            unit_normal_cd.* = unit_normal_ab;
            return;
        }
        if (degenerate_ab) {
            ab = cubic[2].sub(cubic[0]);
            degenerate_ab = degenerateVector(ab);
        }
        if (degenerate_cb) {
            cd = cubic[3].sub(cubic[1]);
            degenerate_cb = degenerateVector(cd);
        }
        if (degenerate_ab || degenerate_cb) {
            normal_cd.* = normal_ab;
            unit_normal_cd.* = unit_normal_ab;
            return;
        }
        * = setNormalUnitNormal2(cd, _.radius, normal_cd, unit_normal_cd);
    }

    fn compareQuadCubic(cubic: *const [4]Point, quad_points: *QuadConstruct): ResultType {
        _.cubicQuadEnds(cubic, quad_points);
        const result_type = _.intersectRay(IntersectRayType.CtrlPt, quad_points);
        if (result_type != ResultType.Quad) {
            return result_type;
        }
        let ray0 = Point.zero();
        let ray1 = Point.zero();
        _.cubicPerpRay(cubic, quad_points.mid_t, &ray1, &ray0, null);
        const st = quad_points.quad;
        const ray: [2]Point = [ray0, ray1];
        return _.strokeCloseEnough(&st, &ray, quad_points);
    }

    fn cubicQuadEnds(cubic: *const [4]Point, quad_points: *QuadConstruct) {
        if (!quad_points.start_set) {
            let cubic_start_pt = Point.zero();
            _.cubicPerpRay(
                cubic,
                quad_points.start_t,
                &cubic_start_pt,
                &quad_points.quad[0],
                &quad_points.tangent_start,
            );
            quad_points.start_set = true;
        }
        if (!quad_points.end_set) {
            let cubic_end_pt = Point.zero();
            _.cubicPerpRay(
                cubic,
                quad_points.end_t,
                &cubic_end_pt,
                &quad_points.quad[2],
                &quad_points.tangent_end,
            );
            quad_points.end_set = true;
        }
    }

    fn close(*_, is_line: bool) {
        _.finishContour(true, is_line);
    }

    fn finishContour(*_, close_flag: bool, curr_is_line: bool) {
        if (_.segment_count > 0) {
            if (close_flag) {
                applyJoin(
                    _.active_join,
                    _.prev_unit_normal,
                    _.prev_pt,
                    _.first_unit_normal,
                    _.radius,
                    _.inv_miter_limit,
                    _.prev_is_line,
                    curr_is_line,
                    _.builders(),
                );
                _.outer.close();

                const pt = _.inner.lastPoint() orelse Point.zero();
                _.outer.moveTo(pt.x, pt.y);
                _.outer.reversePathTo(_.inner);
                _.outer.close();
            } else {
                const pt = _.inner.lastPoint() orelse Point.zero();
                applyCap(
                    _.active_cap,
                    _.prev_pt,
                    _.prev_normal,
                    pt,
                    curr_is_line,
                    &_.outer,
                );
                _.outer.reversePathTo(_.inner);

                applyCap(
                    _.active_cap,
                    _.first_pt,
                    _.first_normal.neg(),
                    _.first_outer_pt,
                    _.prev_is_line,
                    &_.outer,
                );
                _.outer.close();
            }

            if (!_.cusper.isEmpty()) {
                _.outer.pushPathBuilder(_.cusper);
                _.cusper.clear();
            }
        }

        _.inner.clear();
        _.segment_count = -1;
        _.first_outer_pt_index_in_contour = _.outer.points().len;
    }

    fn preJoinTo(
        *_,
        p: Point,
        curr_is_line: bool,
        normal: *Point,
        unit_normal: *Point,
    ): bool {
        const prev_x = _.prev_pt.x;
        const prev_y = _.prev_pt.y;

        const normal_set = setNormalUnitNormal(_.prev_pt, p, _.res_scale, _.radius, normal, unit_normal);
        if (!normal_set) {
            if (_.active_cap == LineCap.Butt) {
                return false;
            }
            normal.* = Point.fromXy(_.radius, 0.0);
            unit_normal.* = Point.fromXy(1.0, 0.0);
        }

        if (_.segment_count == 0) {
            _.first_normal = normal.*;
            _.first_unit_normal = unit_normal.*;
            _.first_outer_pt = Point.fromXy(prev_x + normal.x, prev_y + normal.y);

            _.outer.moveTo(_.first_outer_pt.x, _.first_outer_pt.y);
            _.inner.moveTo(prev_x - normal.x, prev_y - normal.y);
        } else {
            applyJoin(
                _.active_join,
                _.prev_unit_normal,
                _.prev_pt,
                unit_normal.*,
                _.radius,
                _.inv_miter_limit,
                _.prev_is_line,
                curr_is_line,
                _.builders(),
            );
        }
        _.prev_is_line = curr_is_line;
        return true;
    }

    fn postJoinTo(*_, p: Point, normal: Point, unit_normal: Point) {
        _.join_completed = true;
        _.prev_pt = p;
        _.prev_unit_normal = unit_normal;
        _.prev_normal = normal;
        _.segment_count += 1;
    }

    fn initQuad(
        *_,
        stroke_type: StrokeType,
        start: NormalizedF32,
        end: NormalizedF32,
        quad_points: *QuadConstruct,
    ) {
        _.stroke_type = stroke_type;
        _.found_tangents = false;
        * = quad_points.init(start, end);
    }

    fn quadStroke(*_, quad: *const [3]Point, quad_points: *QuadConstruct): bool {
        const result_type = _.compareQuadQuad(quad, quad_points);
        if (result_type == ResultType.Quad) {
            if (_.stroke_type == StrokeType.Outer) {
                _.outer.quadTo(
                    quad_points.quad[1].x,
                    quad_points.quad[1].y,
                    quad_points.quad[2].x,
                    quad_points.quad[2].y,
                );
            } else {
                _.inner.quadTo(
                    quad_points.quad[1].x,
                    quad_points.quad[1].y,
                    quad_points.quad[2].x,
                    quad_points.quad[2].y,
                );
            }
            return true;
        }

        if (result_type == ResultType.Degenerate) {
            _.addDegenerateLine(quad_points.*);
            return true;
        }

        _.recursion_depth += 1;
        if (_.recursion_depth > RECURSIVE_LIMITS[QUAD_RECURSIVE_LIMIT]) {
            return false;
        }

        let half_q = QuadConstruct.default();
        * = half_q.initWithStart(quad_points.*);
        if (!_.quadStroke(quad, &half_q)) {
            return false;
        }

        * = half_q.initWithEnd(quad_points.*);
        if (!_.quadStroke(quad, &half_q)) {
            return false;
        }

        _.recursion_depth -= 1;
        return true;
    }

    fn compareQuadQuad(quad: *const [3]Point, quad_points: *QuadConstruct): ResultType {
        if (!quad_points.start_set) {
            let quad_start_pt = Point.zero();
            _.quadPerpRay(
                quad,
                quad_points.start_t,
                &quad_start_pt,
                &quad_points.quad[0],
                &quad_points.tangent_start,
            );
            quad_points.start_set = true;
        }
        if (!quad_points.end_set) {
            let quad_end_pt = Point.zero();
            _.quadPerpRay(
                quad,
                quad_points.end_t,
                &quad_end_pt,
                &quad_points.quad[2],
                &quad_points.tangent_end,
            );
            quad_points.end_set = true;
        }

        const result_type = _.intersectRay(IntersectRayType.CtrlPt, quad_points);
        if (result_type != ResultType.Quad) {
            return result_type;
        }

        let ray0 = Point.zero();
        let ray1 = Point.zero();
        _.quadPerpRay(quad, quad_points.mid_t, &ray1, &ray0, null);
        const st = quad_points.quad;
        const ray: [2]Point = [ray0, ray1];
        return _.strokeCloseEnough(&st, &ray, quad_points);
    }

    fn setRayPoints(tp: Point, dxy: *Point, on_p: *Point, tangent: (*Point)?) {
        if (!dxy.setLength(_.radius)) {
            dxy.* = Point.fromXy(_.radius, 0.0);
        }

        const axis_flip: f32 = if (_.stroke_type == StrokeType.Outer) 1.0 else -1.0;
        on_p.x = tp.x + axis_flip * dxy.y;
        on_p.y = tp.y - axis_flip * dxy.x;

        if (tan := tangent) {
            tan.x = on_p.x + dxy.x;
            tan.y = on_p.y + dxy.y;
        }
    }

    fn quadPerpRay(
        quad: *const [3]Point,
        t: NormalizedF32,
        tp: *Point,
        on_p: *Point,
        tangent: (*Point)?,
    ) {
        tp.* = evalQuadAt(quad, t);
        let dxy = evalQuadTangentAt(quad, t);
        if (dxy.isZero()) {
            dxy = quad[2].sub(quad[0]);
        }
        _.setRayPoints(tp.*, &dxy, on_p, tangent);
    }

    fn addDegenerateLine(*_, quad_points: QuadConstruct) {
        if (_.stroke_type == StrokeType.Outer) {
            _.outer.lineTo(quad_points.quad[2].x, quad_points.quad[2].y);
        } else {
            _.inner.lineTo(quad_points.quad[2].x, quad_points.quad[2].y);
        }
    }

    fn strokeCloseEnough(
        stroke_pts: *const [3]Point,
        ray: *const [2]Point,
        quad_points: *QuadConstruct,
    ): ResultType {
        const half_t = NormalizedF32.newClamped(0.5);
        const stroke_mid = evalQuadAt(stroke_pts, half_t);
        if (pointsWithinDist(ray[0], stroke_mid, _.inv_res_scale)) {
            if (sharpAngle(&quad_points.quad)) {
                return ResultType.Split;
            }
            return ResultType.Quad;
        }

        if (!ptInQuadBounds(stroke_pts, ray[0], _.inv_res_scale)) {
            return ResultType.Split;
        }

        let roots_buf = newTValues();
        const roots = intersectQuadRay(ray, stroke_pts, &roots_buf);
        if (roots.len != 1) {
            return ResultType.Split;
        }

        const quad_pt = evalQuadAt(stroke_pts, roots[0].toNormalized());
        const err = _.inv_res_scale * (1.0 - @abs(roots[0].get() - 0.5) * 2.0);
        if (pointsWithinDist(ray[0], quad_pt, err)) {
            if (sharpAngle(&quad_points.quad)) {
                return ResultType.Split;
            }
            return ResultType.Quad;
        }

        return ResultType.Split;
    }

    fn intersectRay(intersect_ray_type: IntersectRayType, quad_points: *QuadConstruct): ResultType {
        const start = quad_points.quad[0];
        const end = quad_points.quad[2];
        const a_len = quad_points.tangent_start.sub(start);
        const b_len = quad_points.tangent_end.sub(end);

        const denom = a_len.cross(b_len);
        if (denom == 0.0 || !isFinite(denom)) {
            quad_points.opposite_tangents = a_len.dot(b_len) < 0.0;
            return ResultType.Degenerate;
        }

        quad_points.opposite_tangents = false;
        const ab0 = start.sub(end);
        let numer_a = b_len.cross(ab0);
        const numer_b = a_len.cross(ab0);
        if ((numer_a >= 0.0) == (numer_b >= 0.0)) {
            const dist1 = ptToLine(start, end, quad_points.tangent_end);
            const dist2 = ptToLine(end, start, quad_points.tangent_start);
            if (f32Max(dist1, dist2) <= _.inv_res_scale_squared) {
                return ResultType.Degenerate;
            }
            return ResultType.Split;
        }

        numer_a /= denom;
        const valid_divide = numer_a > numer_a - 1.0;
        if (valid_divide) {
            if (intersect_ray_type == IntersectRayType.CtrlPt) {
                quad_points.quad[1].x = start.x * (1.0 - numer_a) + quad_points.tangent_start.x * numer_a;
                quad_points.quad[1].y = start.y * (1.0 - numer_a) + quad_points.tangent_start.y * numer_a;
            }
            return ResultType.Quad;
        }

        quad_points.opposite_tangents = a_len.dot(b_len) < 0.0;
        return ResultType.Degenerate;
    }

    fn tangentsMeet(cubic: *const [4]Point, quad_points: *QuadConstruct): ResultType {
        _.cubicQuadEnds(cubic, quad_points);
        return _.intersectRay(IntersectRayType.ResultType, quad_points);
    }

    fn finish(*_, is_line: bool): Path? {
        _.finishContour(false, is_line);
        let buf = _.outer;
        _.outer = PathBuilder.init(_.alloc);
        return buf.finish();
    }

    fn hasOnlyMoveTo(): bool {
        return _.segment_count == 0;
    }

    fn isCurrentContourEmpty(): bool {
        return _.inner.isZeroLengthSincePoint(0)
            && _.outer.isZeroLengthSincePoint(_.first_outer_pt_index_in_contour);
    }
}

// ============================================================================
// Cap & Join Procedures
// ============================================================================

fn applyCap(
    cap: LineCap,
    pivot: Point,
    normal: Point,
    stop: Point,
    has_other_path: bool,
    path: *PathBuilder,
) {
    switch (cap) {
        LineCap.Butt => {
            path.lineTo(stop.x, stop.y);
        },
        LineCap.Round => {
            let parallel = Point.fromXy(normal.x, normal.y);
            parallel.rotateCw();
            const projected_center = pivot.add(parallel);
            path.conicPointsTo(projected_center.add(normal), projected_center, SCALAR_ROOT_2_OVER_2);
            path.conicPointsTo(projected_center.sub(normal), stop, SCALAR_ROOT_2_OVER_2);
        },
        LineCap.Square => {
            let parallel = Point.fromXy(normal.x, normal.y);
            parallel.rotateCw();
            if (has_other_path) {
                path.setLastPoint(Point.fromXy(
                    pivot.x + normal.x + parallel.x,
                    pivot.y + normal.y + parallel.y,
                ));
                path.lineTo(
                    pivot.x - normal.x + parallel.x,
                    pivot.y - normal.y + parallel.y,
                );
            } else {
                path.lineTo(
                    pivot.x + normal.x + parallel.x,
                    pivot.y + normal.y + parallel.y,
                );
                path.lineTo(
                    pivot.x - normal.x + parallel.x,
                    pivot.y - normal.y + parallel.y,
                );
                path.lineTo(stop.x, stop.y);
            }
        },
    }
}

fn applyJoin(
    join: LineJoin,
    before_unit_normal: Point,
    pivot: Point,
    after_unit_normal: Point,
    radius: f32,
    inv_miter_limit: f32,
    prev_is_line: bool,
    curr_is_line: bool,
    builders_in: SwappableBuilders,
) {
    switch (join) {
        LineJoin.Miter => {
            miterJoinerInner(
                before_unit_normal,
                pivot,
                after_unit_normal,
                radius,
                inv_miter_limit,
                false,
                prev_is_line,
                curr_is_line,
                builders_in,
            );
        },
        LineJoin.MiterClip => {
            miterJoinerInner(
                before_unit_normal,
                pivot,
                after_unit_normal,
                radius,
                inv_miter_limit,
                true,
                prev_is_line,
                curr_is_line,
                builders_in,
            );
        },
        LineJoin.Round => {
            roundJoiner(before_unit_normal, pivot, after_unit_normal, radius, builders_in);
        },
        LineJoin.Bevel => {
            bevelJoiner(before_unit_normal, pivot, after_unit_normal, radius, builders_in);
        },
    }
}

fn isClockwise(before: Point, after: Point): bool {
    return before.x * after.y > before.y * after.x;
}

fn dotToAngleType(dot_v: f32): AngleType {
    if (dot_v >= 0.0) {
        return if (isNearlyZero(1.0 - dot_v)) AngleType.NearlyLine else AngleType.Shallow;
    }
    return if (isNearlyZero(1.0 + dot_v)) AngleType.Nearly180 else AngleType.Sharp;
}

fn handleInnerJoin(pivot: Point, after: Point, inner: *PathBuilder) {
    inner.lineTo(pivot.x, pivot.y);
    inner.lineTo(pivot.x - after.x, pivot.y - after.y);
}

fn bevelJoiner(
    before_unit_normal: Point,
    pivot: Point,
    after_unit_normal: Point,
    radius: f32,
    builders_in: SwappableBuilders,
) {
    let builders = SwappableBuilders { inner: builders_in.inner, outer: builders_in.outer };
    let after = after_unit_normal.scaled(radius);
    if (!isClockwise(before_unit_normal, after_unit_normal)) {
        builders.swap();
        after = after.neg();
    }
    builders.outer.lineTo(pivot.x + after.x, pivot.y + after.y);
    handleInnerJoin(pivot, after, builders.inner);
}

fn roundJoiner(
    before_unit_normal: Point,
    pivot: Point,
    after_unit_normal: Point,
    radius: f32,
    builders_in: SwappableBuilders,
) {
    const dot_prod = before_unit_normal.dot(after_unit_normal);
    const angle_type = dotToAngleType(dot_prod);
    if (angle_type == AngleType.NearlyLine) {
        return;
    }

    let builders = SwappableBuilders { inner: builders_in.inner, outer: builders_in.outer };
    let before = Point.fromXy(before_unit_normal.x, before_unit_normal.y);
    let after = Point.fromXy(after_unit_normal.x, after_unit_normal.y);
    let dir = PathDirection.CW;

    if (!isClockwise(before, after)) {
        builders.swap();
        before = before.neg();
        after = after.neg();
        dir = PathDirection.CCW;
    }

    const ts = Transform.fromRow(radius, 0.0, 0.0, radius, pivot.x, pivot.y);
    let conics_buf: [5]Conic = [Conic.default(); 5];
    if (conics := Conic.buildUnitArc(before, after, dir, ts, &conics_buf)) {
        for (i of 0..conics.len) {
            builders.outer.conicPointsTo(conics[i].points[1], conics[i].points[2], conics[i].weight);
        }
        after.scale(radius);
        handleInnerJoin(pivot, after, builders.inner);
    }
}

fn doBluntOrClipped(
    builders: SwappableBuilders,
    pivot: Point,
    radius: f32,
    prev_is_line: bool,
    curr_is_line: bool,
    before_in: Point,
    mid_in: Point,
    after_in: Point,
    inv_miter_limit: f32,
    miter_clip: bool,
) {
    let before = Point.fromXy(before_in.x, before_in.y);
    let mid = Point.fromXy(mid_in.x, mid_in.y);
    let after = Point.fromXy(after_in.x, after_in.y);
    after.scale(radius);

    if (miter_clip) {
        * = mid.normalize();
        const cos_beta = before.dot(mid);
        const sin_beta = before.cross(mid);
        const x = if (@abs(sin_beta) <= SCALAR_NEARLY_ZERO)
            1.0 / inv_miter_limit
        else
            ((1.0 / inv_miter_limit) - cos_beta) / sin_beta;

        before.scale(radius);
        let before_tangent = Point.fromXy(before.x, before.y);
        before_tangent.rotateCw();
        let after_tangent = Point.fromXy(after.x, after.y);
        after_tangent.rotateCcw();

        const c1 = pivot.add(before).add(before_tangent.scaled(x));
        const c2 = pivot.add(after).add(after_tangent.scaled(x));

        if (prev_is_line) {
            builders.outer.setLastPoint(c1);
        } else {
            builders.outer.lineTo(c1.x, c1.y);
        }
        builders.outer.lineTo(c2.x, c2.y);
    }

    if (!curr_is_line) {
        builders.outer.lineTo(pivot.x + after.x, pivot.y + after.y);
    }
    handleInnerJoin(pivot, after, builders.inner);
}

fn doMiter(
    builders: SwappableBuilders,
    pivot: Point,
    radius: f32,
    prev_is_line: bool,
    curr_is_line: bool,
    mid: Point,
    after_in: Point,
) {
    let after = Point.fromXy(after_in.x, after_in.y);
    after.scale(radius);

    if (prev_is_line) {
        builders.outer.setLastPoint(Point.fromXy(pivot.x + mid.x, pivot.y + mid.y));
    } else {
        builders.outer.lineTo(pivot.x + mid.x, pivot.y + mid.y);
    }
    if (!curr_is_line) {
        builders.outer.lineTo(pivot.x + after.x, pivot.y + after.y);
    }
    handleInnerJoin(pivot, after, builders.inner);
}

fn miterJoinerInner(
    before_unit_normal: Point,
    pivot: Point,
    after_unit_normal: Point,
    radius: f32,
    inv_miter_limit: f32,
    miter_clip: bool,
    prev_is_line: bool,
    curr_is_line_in: bool,
    builders_in: SwappableBuilders,
) {
    let curr_is_line = curr_is_line_in;
    let builders = SwappableBuilders { inner: builders_in.inner, outer: builders_in.outer };

    const dot_prod = before_unit_normal.dot(after_unit_normal);
    const angle_type = dotToAngleType(dot_prod);
    let before = Point.fromXy(before_unit_normal.x, before_unit_normal.y);
    let after = Point.fromXy(after_unit_normal.x, after_unit_normal.y);
    let mid = Point.zero();

    if (angle_type == AngleType.NearlyLine) {
        return;
    }

    if (angle_type == AngleType.Nearly180) {
        curr_is_line = false;
        mid = after.sub(before).scaled(radius / 2.0);
        doBluntOrClipped(
            builders,
            pivot,
            radius,
            prev_is_line,
            curr_is_line,
            before,
            mid,
            after,
            inv_miter_limit,
            miter_clip,
        );
        return;
    }

    const ccw = !isClockwise(before, after);
    if (ccw) {
        builders.swap();
        before = before.neg();
        after = after.neg();
    }

    if (dot_prod == 0.0 && inv_miter_limit <= SCALAR_ROOT_2_OVER_2) {
        mid = before.add(after).scaled(radius);
        doMiter(builders, pivot, radius, prev_is_line, curr_is_line, mid, after);
        return;
    }

    if (angle_type == AngleType.Sharp) {
        mid = Point.fromXy(after.y - before.y, before.x - after.x);
        if (ccw) {
            mid = mid.neg();
        }
    } else {
        mid = Point.fromXy(before.x + after.x, before.y + after.y);
    }

    const sin_half_angle = @sqrt(half(1.0 + dot_prod));
    if (sin_half_angle < inv_miter_limit) {
        curr_is_line = false;
        doBluntOrClipped(
            builders,
            pivot,
            radius,
            prev_is_line,
            curr_is_line,
            before,
            mid,
            after,
            inv_miter_limit,
            miter_clip,
        );
        return;
    }

    * = mid.setLength(radius / sin_half_angle);
    doMiter(builders, pivot, radius, prev_is_line, curr_is_line, mid, after);
}

// ============================================================================
// Geometry & Linear Reduction Helpers
// ============================================================================

fn setNormalUnitNormal(
    before: Point,
    after: Point,
    sc: f32,
    radius: f32,
    normal: *Point,
    unit_normal: *Point,
): bool {
    if (!unit_normal.setNormalize((after.x - before.x) * sc, (after.y - before.y) * sc)) {
        return false;
    }
    unit_normal.rotateCcw();
    normal.* = unit_normal.scaled(radius);
    return true;
}

fn setNormalUnitNormal2(vec: Point, radius: f32, normal: *Point, unit_normal: *Point): bool {
    if (!unit_normal.setNormalize(vec.x, vec.y)) {
        return false;
    }
    unit_normal.rotateCcw();
    normal.* = unit_normal.scaled(radius);
    return true;
}

fn degenerateVector(v: Point): bool {
    return !v.canNormalize();
}

fn checkQuadLinear(quad: *const [3]Point): QuadLinearResult {
    const degenerate_ab = degenerateVector(quad[1].sub(quad[0]));
    const degenerate_bc = degenerateVector(quad[2].sub(quad[1]));
    if (degenerate_ab && degenerate_bc) {
        return QuadLinearResult { reduction: Point.zero(), kind: ReductionType.Point };
    }
    if (degenerate_ab || degenerate_bc) {
        return QuadLinearResult { reduction: Point.zero(), kind: ReductionType.Line };
    }
    if (!quadInLine(quad)) {
        return QuadLinearResult { reduction: Point.zero(), kind: ReductionType.Quad };
    }
    const t = findQuadMaxCurvature(quad);
    if (t.get() == 0.0 || t.get() == 1.0) {
        return QuadLinearResult { reduction: Point.zero(), kind: ReductionType.Line };
    }
    return QuadLinearResult { reduction: evalQuadAt(quad, t), kind: ReductionType.Degenerate };
}

fn quadInLine(quad: *const [3]Point): bool {
    let pt_max: f32 = -1.0;
    let outer1: usize = 0;
    let outer2: usize = 0;
    for (index of 0..2) {
        for (inner of (index + 1)..3) {
            const test_diff = quad[inner].sub(quad[index]);
            const test_max = f32Max(@abs(test_diff.x), @abs(test_diff.y));
            if (pt_max < test_max) {
                outer1 = @as(usize, @intCast(index));
                outer2 = @as(usize, @intCast(inner));
                pt_max = test_max;
            }
        }
    }

    const mid = outer1 ^ outer2 ^ 3;
    const CURVATURE_SLOP: f32 = 0.000005;
    const line_slop = pt_max * pt_max * CURVATURE_SLOP;
    return ptToLine(quad[mid], quad[outer1], quad[outer2]) <= line_slop;
}

fn ptToLine(pt: Point, line_start: Point, line_end: Point): f32 {
    const dxy = line_end.sub(line_start);
    const ab0 = pt.sub(line_start);
    const numer = dxy.dot(ab0);
    const denom = dxy.dot(dxy);
    const t = numer / denom;
    if (t >= 0.0 && t <= 1.0) {
        const hit = Point.fromXy(
            line_start.x * (1.0 - t) + line_end.x * t,
            line_start.y * (1.0 - t) + line_end.y * t,
        );
        return hit.distanceToSqd(pt);
    }
    return pt.distanceToSqd(line_start);
}

fn intersectQuadRay(
    line: *const [2]Point,
    quad: *const [3]Point,
    roots: *[3]NormalizedF32Exclusive,
): []const NormalizedF32Exclusive {
    const vec = line[1].sub(line[0]);
    let r: [3]f32 = [0.0, 0.0, 0.0];
    for (n of 0..3) {
        r[n] = (quad[n].y - line[0].y) * vec.x - (quad[n].x - line[0].x) * vec.y;
    }
    let a = r[2];
    let b = r[1];
    const c = r[0];
    a += c - 2.0 * b;
    b -= c;
    const len = findUnitQuadRoots(a, 2.0 * b, c, roots);
    return roots[0..len];
}

fn pointsWithinDist(near_pt: Point, far_pt: Point, limit: f32): bool {
    return near_pt.distanceToSqd(far_pt) <= limit * limit;
}

fn sharpAngle(quad: *const [3]Point): bool {
    let smaller = quad[1].sub(quad[0]);
    let larger = quad[1].sub(quad[2]);
    const smaller_len = smaller.lengthSqd();
    let larger_len = larger.lengthSqd();
    if (smaller_len > larger_len) {
        const tmp = smaller;
        smaller = larger;
        larger = tmp;
        larger_len = smaller_len;
    }
    if (!smaller.setLength(larger_len)) {
        return false;
    }
    return smaller.dot(larger) > 0.0;
}

fn ptInQuadBounds(quad: *const [3]Point, pt: Point, inv_res_scale: f32): bool {
    const x_min = f32Min(f32Min(quad[0].x, quad[1].x), quad[2].x);
    if (pt.x + inv_res_scale < x_min) { return false; }

    const x_max = f32Max(f32Max(quad[0].x, quad[1].x), quad[2].x);
    if (pt.x - inv_res_scale > x_max) { return false; }

    const y_min = f32Min(f32Min(quad[0].y, quad[1].y), quad[2].y);
    if (pt.y + inv_res_scale < y_min) { return false; }

    const y_max = f32Max(f32Max(quad[0].y, quad[1].y), quad[2].y);
    if (pt.y - inv_res_scale > y_max) { return false; }

    return true;
}

fn checkCubicLinear(
    cubic: *const [4]Point,
    reduction: *[3]Point,
    tangent_pt: (*Point)?,
): ReductionType {
    const degenerate_ab = degenerateVector(cubic[1].sub(cubic[0]));
    const degenerate_bc = degenerateVector(cubic[2].sub(cubic[1]));
    const degenerate_cd = degenerateVector(cubic[3].sub(cubic[2]));
    if (degenerate_ab && degenerate_bc && degenerate_cd) {
        return ReductionType.Point;
    }

    const deg_count: i32 = (if (degenerate_ab) @as(i32, 1) else 0)
        + (if (degenerate_bc) @as(i32, 1) else 0)
        + (if (degenerate_cd) @as(i32, 1) else 0);
    if (deg_count == 2) {
        return ReductionType.Line;
    }

    if (!cubicInLine(cubic)) {
        if (tp := tangent_pt) {
            tp.* = if (degenerate_ab) cubic[2] else cubic[1];
        }
        return ReductionType.Quad;
    }

    let t_buf: [3]NormalizedF32 = [NormalizedF32.ZERO, NormalizedF32.ZERO, NormalizedF32.ZERO];
    const t_values = findCubicMaxCurvature(cubic, &t_buf);
    let r_count: usize = 0;
    for (i of 0..t_values.len) {
        const t = t_values[i];
        if (0.0 >= t.get() || t.get() >= 1.0) {
            continue;
        }
        reduction[r_count] = evalCubicPosAt(cubic, t);
        if (!reduction[r_count].eql(cubic[0]) && !reduction[r_count].eql(cubic[3])) {
            r_count += 1;
        }
    }

    switch (r_count) {
        0 => return ReductionType.Line,
        1 => return ReductionType.Degenerate,
        2 => return ReductionType.Degenerate2,
        else => return ReductionType.Degenerate3,
    }
}

fn cubicInLine(cubic: *const [4]Point): bool {
    let pt_max: f32 = -1.0;
    let outer1: usize = 0;
    let outer2: usize = 0;
    for (index of 0..3) {
        for (inner of (index + 1)..4) {
            const test_diff = cubic[inner].sub(cubic[index]);
            const test_max = f32Max(@abs(test_diff.x), @abs(test_diff.y));
            if (pt_max < test_max) {
                outer1 = @as(usize, @intCast(index));
                outer2 = @as(usize, @intCast(inner));
                pt_max = test_max;
            }
        }
    }

    const mid1: usize = (1 + (@as(usize, 2) >> @intCast(outer2))) >> @intCast(outer1);
    const mid2: usize = outer1 ^ outer2 ^ mid1;
    const line_slop = pt_max * pt_max * 0.00001;

    return ptToLine(cubic[mid1], cubic[outer1], cubic[outer2]) <= line_slop
        && ptToLine(cubic[mid2], cubic[outer1], cubic[outer2]) <= line_slop;
}

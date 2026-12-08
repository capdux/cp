// packages/epaint/src/shapes/bezier_shape.cp — CubicBezierShape & QuadraticBezierShape with Raph Levien flattening (epaint::shapes::bezier_shape)
const std = @import("std");
import { Pos2, pos2, Rect, RectTransform, fastMidpointF32 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { PathStroke } from "../stroke.cp";
import { PathShape } from "./path_shape.cp";

/// A quadratic Bézier curve defined by 3 points `[start, control, end]`.
pub struct QuadraticBezierShape {
    points: [3]Pos2 = [Pos2.ZERO, Pos2.ZERO, Pos2.ZERO],
    closed: bool = false,
    fill: Color32 = Color32.TRANSPARENT,
    stroke: PathStroke = PathStroke.NONE,

    pub static fn fromPointsStroke(
        points: [3]Pos2,
        closed: bool,
        fill_color: Color32,
        stroke_in: PathStroke,
    ): QuadraticBezierShape {
        return QuadraticBezierShape{
            points: points,
            closed: closed,
            fill: fill_color,
            stroke: stroke_in,
        };
    }

    pub fn transform(xform: RectTransform): QuadraticBezierShape {
        return QuadraticBezierShape{
            points: [
                xform.transformPos(_.points[0]),
                xform.transformPos(_.points[1]),
                xform.transformPos(_.points[2]),
            ],
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
    }

    /// Convert to a flattened `PathShape`.
    pub fn toPathShape(alloc: std.mem.Allocator, tolerance_opt: f32?): PathShape! {
        const pts = _.flatten(alloc, tolerance_opt)?;
        return PathShape{
            points: pts,
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
    }

    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        return _.logicalBoundingRect().expand(_.stroke.width * 0.5);
    }

    /// Exact tight bounding box by solving derivative roots for X and Y.
    pub fn logicalBoundingRect(): Rect {
        let min_x = @min(_.points[0].x, _.points[2].x);
        let max_x = @max(_.points[0].x, _.points[2].x);
        let min_y = @min(_.points[0].y, _.points[2].y);
        let max_y = @max(_.points[0].y, _.points[2].y);

        if (tx := quadraticLocalExtremum(_.points[0].x, _.points[1].x, _.points[2].x)) {
            const x = _.sample(tx).x;
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
        }
        if (ty := quadraticLocalExtremum(_.points[0].y, _.points[1].y, _.points[2].y)) {
            const y = _.sample(ty).y;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
        }

        return Rect.fromMinMax(pos2(min_x, min_y), pos2(max_x, max_y));
    }

    /// Evaluate the quadratic Bézier curve at `t` in `[0.0, 1.0]`.
    pub fn sample(t: f32): Pos2 {
        const h = 1.0 - t;
        const a = t * t;
        const b = 2.0 * t * h;
        const c = h * h;
        const v = _.points[2].toVec2().scale(a)
            .add(_.points[1].toVec2().scale(b))
            .add(_.points[0].toVec2().scale(c));
        return Pos2.fromVec2(v);
    }

    /// Flatten this quadratic Bézier curve into polyline vertices using Raph Levien's parabolic integral algorithm.
    pub fn flatten(alloc: std.mem.Allocator, tolerance_opt: f32?): std.ArrayListUnmanaged(Pos2)! {
        const raw_tol = tolerance_opt ?? (@abs(_.points[0].x - _.points[2].x) * 0.001);
        const tol = @max(raw_tol, 1e-4);
        let out: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer out.deinit(alloc);
        out.append(alloc, _.points[0])?;

        const params = FlatteningParameters.fromCurve(_, tol);
        if (params.is_point) {
            return out;
        }

        const count: u32 = params.count as u32;
        if (count > 1) {
            for (idx of 1..count) {
                const t = params.tAtIteration(f32(idx));
                out.append(alloc, _.sample(t))?;
            }
        }
        out.append(alloc, _.sample(1.0))?;
        return out;
    }

    pub fn eq(other: QuadraticBezierShape): bool {
        return _.points[0].eq(other.points[0])
            && _.points[1].eq(other.points[1])
            && _.points[2].eq(other.points[2])
            && _.closed == other.closed
            && _.fill.eql(other.fill)
            && _.stroke.eq(other.stroke);
    }
}

/// A cubic Bézier curve defined by 4 points `[start, ctrl1, ctrl2, end]`.
pub struct CubicBezierShape {
    points: [4]Pos2 = [Pos2.ZERO, Pos2.ZERO, Pos2.ZERO, Pos2.ZERO],
    closed: bool = false,
    fill: Color32 = Color32.TRANSPARENT,
    stroke: PathStroke = PathStroke.NONE,

    pub static fn fromPointsStroke(
        points: [4]Pos2,
        closed: bool,
        fill_color: Color32,
        stroke_in: PathStroke,
    ): CubicBezierShape {
        return CubicBezierShape{
            points: points,
            closed: closed,
            fill: fill_color,
            stroke: stroke_in,
        };
    }

    pub fn transform(xform: RectTransform): CubicBezierShape {
        return CubicBezierShape{
            points: [
                xform.transformPos(_.points[0]),
                xform.transformPos(_.points[1]),
                xform.transformPos(_.points[2]),
                xform.transformPos(_.points[3]),
            ],
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
    }

    pub fn visualBoundingRect(): Rect {
        if (_.fill.eql(Color32.TRANSPARENT) && _.stroke.isEmpty()) {
            return Rect.NOTHING;
        }
        return _.logicalBoundingRect().expand(_.stroke.width * 0.5);
    }

    /// Exact tight bounding box by finding cubic derivative roots in `(0, 1)`.
    pub fn logicalBoundingRect(): Rect {
        let min_x = @min(_.points[0].x, _.points[3].x);
        let max_x = @max(_.points[0].x, _.points[3].x);
        let min_y = @min(_.points[0].y, _.points[3].y);
        let max_y = @max(_.points[0].y, _.points[3].y);

        const rx = cubicLocalExtrema(_.points[0].x, _.points[1].x, _.points[2].x, _.points[3].x);
        for (i of 0..rx.len) {
            const x = _.sample(rx.roots[i]).x;
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
        }

        const ry = cubicLocalExtrema(_.points[0].y, _.points[1].y, _.points[2].y, _.points[3].y);
        for (i of 0..ry.len) {
            const y = _.sample(ry.roots[i]).y;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
        }

        return Rect.fromMinMax(pos2(min_x, min_y), pos2(max_x, max_y));
    }

    /// Split this cubic Bézier curve onto the sub-interval `[t_start, t_end]`.
    pub fn splitRange(t_start: f32, t_end: f32): CubicBezierShape {
        const p_from = _.sample(t_start);
        const p_to = _.sample(t_end);

        const d_from = _.points[1].subVec(_.points[0].toVec2());
        const d_ctrl = _.points[2].subVec(_.points[1].toVec2());
        const d_to = _.points[3].subVec(_.points[2].toVec2());
        const q = QuadraticBezierShape{
            points: [d_from, d_ctrl, d_to],
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
        const delta_t = t_end - t_start;
        const q_start = q.sample(t_start);
        const q_end = q.sample(t_end);
        const ctrl1 = p_from.addVec(q_start.toVec2().scale(delta_t));
        const ctrl2 = p_to.subVec(q_end.toVec2().scale(delta_t));

        return CubicBezierShape{
            points: [p_from, ctrl1, ctrl2, p_to],
            closed: _.closed,
            fill: _.fill,
            stroke: _.stroke,
        };
    }

    /// Number of quadratic Bézier segments needed to approximate this cubic within `tolerance`.
    pub fn numQuadratics(tolerance: f32): u32 {
        const tol = @max(tolerance, 1e-6);
        const x = _.points[0].x - 3.0 * _.points[1].x + 3.0 * _.points[2].x - _.points[3].x;
        const y = _.points[0].y - 3.0 * _.points[1].y + 3.0 * _.points[2].y - _.points[3].y;
        const err_sq = x * x + y * y;
        const n = @max(@ceil(std.math.pow(f32, err_sq / (432.0 * tol * tol), 1.0 / 6.0)), 1.0);
        return @min(@as(u32, @intFromFloat(n)), 1024);
    }

    /// Find the parameter `t` in `(epsilon, 1 - epsilon)` where the cubic crosses its baseline `P0 -> P3`.
    pub fn findCrossT(epsilon: f32): f32? {
        const p0 = _.points[0];
        const p1 = _.points[1];
        const p2 = _.points[2];
        const p3 = _.points[3];

        const a = (p3.x - 3.0 * p2.x + 3.0 * p1.x - p0.x) * (p3.y - p0.y)
            - (p3.y - 3.0 * p2.y + 3.0 * p1.y - p0.y) * (p3.x - p0.x);
        const c = 3.0 * ((p1.x - p0.x) * (p3.y - p0.y) - (p1.y - p0.y) * (p3.x - p0.x));
        if (a == 0.0) return null;
        const t = c / a;
        if (epsilon < t && t < 1.0 - epsilon) {
            return t;
        }
        return null;
    }

    /// Evaluate the cubic Bézier curve at `t` in `[0.0, 1.0]`.
    pub fn sample(t: f32): Pos2 {
        const h = 1.0 - t;
        const a = t * t * t;
        const b = 3.0 * t * t * h;
        const c = 3.0 * t * h * h;
        const d = h * h * h;
        const v = _.points[3].toVec2().scale(a)
            .add(_.points[2].toVec2().scale(b))
            .add(_.points[1].toVec2().scale(c))
            .add(_.points[0].toVec2().scale(d));
        return Pos2.fromVec2(v);
    }

    /// Flatten this cubic Bézier curve into polyline vertices.
    pub fn flatten(alloc: std.mem.Allocator, tolerance_opt: f32?): std.ArrayListUnmanaged(Pos2)! {
        const raw_tol = tolerance_opt ?? (@abs(_.points[0].x - _.points[3].x) * 0.001);
        const tol = @max(raw_tol, 1e-4);
        let out: std.ArrayListUnmanaged(Pos2) = .empty;
        errdefer out.deinit(alloc);
        out.append(alloc, _.points[0])?;

        const quad_tol = tol * 0.2;
        const flat_tol = tol * 0.8;
        const n = _.numQuadratics(quad_tol);
        const step = 1.0 / f32(n);
        let t0: f32 = 0.0;

        for (seg of 0..n) {
            const t1: f32 = if (seg + 1 == n) 1.0 else t0 + step;
            const sub = _.splitRange(t0, t1);
            const q = singleCurveApproximation(sub);
            const params = FlatteningParameters.fromCurve(q, flat_tol);
            if (!params.is_point) {
                const count: u32 = params.count as u32;
                if (count > 1) {
                    for (idx of 1..count) {
                        const t_sub = params.tAtIteration(f32(idx));
                        out.append(alloc, q.sample(t_sub))?;
                    }
                }
                out.append(alloc, q.sample(1.0))?;
            }
            t0 = t1;
        }
        return out;
    }

    /// Convert to one or two `PathShape`s (splitting at baseline crossing if `closed`).
    pub fn toPathShapes(alloc: std.mem.Allocator, tolerance_opt: f32?, epsilon_opt: f32?): std.ArrayListUnmanaged(PathShape)! {
        const raw_tol = tolerance_opt ?? (@abs(_.points[0].x - _.points[3].x) * 0.001);
        const tol = @max(raw_tol, 1e-4);
        const eps = epsilon_opt ?? 1.0e-5;

        let shapes: std.ArrayListUnmanaged(PathShape) = .empty;
        errdefer {
            for (*s of shapes.items) s.deinit(alloc);
            shapes.deinit(alloc);
        }

        if (_.closed) {
            if (cross := _.findCrossT(eps)) {
                const first_curve = _.splitRange(0.0, cross);
                const second_curve = _.splitRange(cross, 1.0);
                const pts1 = first_curve.flatten(alloc, tol)?;
                shapes.append(alloc, PathShape{ points: pts1, closed: true, fill: _.fill, stroke: _.stroke })?;
                const pts2 = second_curve.flatten(alloc, tol)?;
                shapes.append(alloc, PathShape{ points: pts2, closed: true, fill: _.fill, stroke: _.stroke })?;
                return shapes;
            }
        }

        const pts = _.flatten(alloc, tol)?;
        shapes.append(alloc, PathShape{ points: pts, closed: _.closed, fill: _.fill, stroke: _.stroke })?;
        return shapes;
    }

    pub fn eq(other: CubicBezierShape): bool {
        return _.points[0].eq(other.points[0])
            && _.points[1].eq(other.points[1])
            && _.points[2].eq(other.points[2])
            && _.points[3].eq(other.points[3])
            && _.closed == other.closed
            && _.fill.eql(other.fill)
            && _.stroke.eq(other.stroke);
    }
}

// ----------------------------------------------------------------------------
// Internal Raph Levien quadratic flattening & derivative extremum helpers
// ----------------------------------------------------------------------------

struct FlatteningParameters {
    count: f32,
    integral_from: f32,
    integral_step: f32,
    inv_integral_from: f32,
    div_inv_integral_diff: f32,
    is_point: bool,

    pub static fn fromCurve(curve: QuadraticBezierShape, tolerance: f32): FlatteningParameters {
        const p_from = curve.points[0];
        const ctrl = curve.points[1];
        const p_to = curve.points[2];

        const ddx = 2.0 * ctrl.x - p_from.x - p_to.x;
        const ddy = 2.0 * ctrl.y - p_from.y - p_to.y;
        const cross = (p_to.x - p_from.x) * ddy - (p_to.y - p_from.y) * ddx;
        const inv_cross = 1.0 / cross;
        const parabola_from = ((ctrl.x - p_from.x) * ddx + (ctrl.y - p_from.y) * ddy) * inv_cross;
        const parabola_to = ((p_to.x - ctrl.x) * ddx + (p_to.y - ctrl.y) * ddy) * inv_cross;
        const scale = @abs(cross) / (std.math.hypot(ddx, ddy) * @abs(parabola_to - parabola_from));

        const integral_from = approxParabolaIntegral(parabola_from);
        const integral_to = approxParabolaIntegral(parabola_to);
        const integral_diff = integral_to - integral_from;

        const inv_integral_from = approxParabolaInvIntegral(integral_from);
        const inv_integral_to = approxParabolaInvIntegral(integral_to);
        const div_inv_integral_diff = 1.0 / (inv_integral_to - inv_integral_from);

        let count = @ceil(0.5 * @abs(integral_diff) * @sqrt(scale / tolerance));
        let is_point = false;
        if (!std.math.isFinite(count)) {
            count = 0.0;
            is_point = std.math.hypot(p_to.x - p_from.x, p_to.y - p_from.y) < tolerance * tolerance;
        }
        const integral_step = if (count > 0.0) integral_diff / count else 0.0;

        return FlatteningParameters{
            count: count,
            integral_from: integral_from,
            integral_step: integral_step,
            inv_integral_from: inv_integral_from,
            div_inv_integral_diff: div_inv_integral_diff,
            is_point: is_point,
        };
    }

    pub fn tAtIteration(iteration: f32): f32 {
        const u = approxParabolaInvIntegral(_.integral_from + _.integral_step * iteration);
        return (u - _.inv_integral_from) * _.div_inv_integral_diff;
    }
}

fn approxParabolaIntegral(x: f32): f32 {
    const d: f32 = 0.67;
    const d4 = d * d * d * d;
    return x / (1.0 - d + @sqrt(@sqrt(d4 + 0.25 * x * x)));
}

fn approxParabolaInvIntegral(x: f32): f32 {
    const b: f32 = 0.39;
    return x * (1.0 - b + @sqrt(b * b + 0.25 * x * x));
}

fn singleCurveApproximation(curve: CubicBezierShape): QuadraticBezierShape {
    const c1_x = (curve.points[1].x * 3.0 - curve.points[0].x) * 0.5;
    const c1_y = (curve.points[1].y * 3.0 - curve.points[0].y) * 0.5;
    const c2_x = (curve.points[2].x * 3.0 - curve.points[3].x) * 0.5;
    const c2_y = (curve.points[2].y * 3.0 - curve.points[3].y) * 0.5;
    const c = pos2(fastMidpointF32(c1_x, c2_x), fastMidpointF32(c1_y, c2_y));
    return QuadraticBezierShape{
        points: [curve.points[0], c, curve.points[3]],
        closed: curve.closed,
        fill: curve.fill,
        stroke: curve.stroke,
    };
}

fn quadraticLocalExtremum(p0: f32, p1: f32, p2: f32): f32? {
    const denom = p0 - 2.0 * p1 + p2;
    if (@abs(denom) < 1e-12) return null;
    const t = (p0 - p1) / denom;
    if (t > 0.0 && t < 1.0) return t;
    return null;
}

struct CubicRoots {
    roots: [2]f32 = [0.0, 0.0],
    len: usize = 0,
}

fn cubicLocalExtrema(p0: f32, p1: f32, p2: f32, p3: f32): CubicRoots {
    let out = CubicRoots{ roots: [0.0, 0.0], len: 0 };
    const a = 3.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3);
    const b = 6.0 * (p0 - 2.0 * p1 + p2);
    const c = 3.0 * (p1 - p0);

    if (@abs(a) < 1e-12) {
        if (@abs(b) > 1e-12) {
            const t = -c / b;
            if (t > 0.0 && t < 1.0) {
                out.roots[0] = t;
                out.len = 1;
            }
        }
        return out;
    }

    const disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return out;
    const s = @sqrt(disc);
    const t1 = (-b - s) / (2.0 * a);
    const t2 = (-b + s) / (2.0 * a);
    if (t1 > 0.0 && t1 < 1.0) {
        out.roots[out.len] = t1;
        out.len += 1;
    }
    if (t2 > 0.0 && t2 < 1.0 && (out.len == 0 || @abs(t2 - t1) > 1e-6)) {
        out.roots[out.len] = t2;
        out.len += 1;
    }
    return out;
}

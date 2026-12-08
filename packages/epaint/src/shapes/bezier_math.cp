// packages/epaint/src/shapes/bezier_math.cp — Advanced Bézier geometry: de Casteljau subdivision, derivatives, curvature, tight bounds, inflection points, arc-length LUT & closest point (epaint::shapes::bezier_shape)
const std = @import("std");
import { Pos2, pos2, Rect, Vec2, vec2 } from "../../../emath/src/index.cp";
import { QuadraticBezierShape, CubicBezierShape } from "./bezier_shape.cp";

/// Pair of split quadratic Bézier control-point triples `[left, right]`.
pub struct QuadraticSplit {
    left: [3]Pos2,
    right: [3]Pos2,
}

/// Pair of split cubic Bézier control-point quadruples `[left, right]`.
pub struct CubicSplit {
    left: [4]Pos2,
    right: [4]Pos2,
}

/// Result of solving cubic Bézier inflection parameters (`0..=2` real roots in `(0, 1)`).
pub struct InflectionRoots {
    count: usize = 0,
    roots: [2]f32 = [0.0, 0.0],

    pub fn slice(): []const f32 {
        return _.roots[0.._.count];
    }
}

/// Result of a closest-point query on a Bézier curve.
pub struct ClosestBezierPoint {
    t: f32 = 0.0,
    point: Pos2 = Pos2.ZERO,
    distance: f32 = 0.0,
}

/// Linear interpolation between two `Pos2` points.
pub fn lerpPos2(a: Pos2, b: Pos2, t: f32): Pos2 {
    return pos2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

/// Evaluate a quadratic Bézier curve at parameter `t` in `[0, 1]`.
pub fn evalQuadratic(pts: [3]Pos2, t: f32): Pos2 {
    const u = 1.0 - t;
    const uu = u * u;
    const tt = t * t;
    const ut2 = 2.0 * u * t;
    return pos2(
        uu * pts[0].x + ut2 * pts[1].x + tt * pts[2].x,
        uu * pts[0].y + ut2 * pts[1].y + tt * pts[2].y,
    );
}

/// Evaluate a cubic Bézier curve at parameter `t` in `[0, 1]`.
pub fn evalCubic(pts: [4]Pos2, t: f32): Pos2 {
    const u = 1.0 - t;
    const uu = u * u;
    const uuu = uu * u;
    const tt = t * t;
    const ttt = tt * t;
    const c1 = 3.0 * uu * t;
    const c2 = 3.0 * u * tt;
    return pos2(
        uuu * pts[0].x + c1 * pts[1].x + c2 * pts[2].x + ttt * pts[3].x,
        uuu * pts[0].y + c1 * pts[1].y + c2 * pts[2].y + ttt * pts[3].y,
    );
}

/// First derivative `B'(t)` of a quadratic Bézier curve.
pub fn quadraticDerivative(pts: [3]Pos2, t: f32): Vec2 {
    const u = 1.0 - t;
    const d0 = pts[1].subPos(pts[0]).scale(2.0 * u);
    const d1 = pts[2].subPos(pts[1]).scale(2.0 * t);
    return d0.add(d1);
}

/// Second derivative `B''(t)` (constant) of a quadratic Bézier curve.
pub fn quadraticSecondDerivative(pts: [3]Pos2): Vec2 {
    const d0 = pts[1].subPos(pts[0]);
    const d1 = pts[2].subPos(pts[1]);
    return d1.sub(d0).scale(2.0);
}

/// First derivative `B'(t)` of a cubic Bézier curve.
pub fn cubicDerivative(pts: [4]Pos2, t: f32): Vec2 {
    const u = 1.0 - t;
    const d0 = pts[1].subPos(pts[0]).scale(3.0 * u * u);
    const d1 = pts[2].subPos(pts[1]).scale(6.0 * u * t);
    const d2 = pts[3].subPos(pts[2]).scale(3.0 * t * t);
    return d0.add(d1).add(d2);
}

/// Second derivative `B''(t)` of a cubic Bézier curve.
pub fn cubicSecondDerivative(pts: [4]Pos2, t: f32): Vec2 {
    const u = 1.0 - t;
    const a = pts[2].subPos(pts[1]).sub(pts[1].subPos(pts[0])).scale(6.0 * u);
    const b = pts[3].subPos(pts[2]).sub(pts[2].subPos(pts[1])).scale(6.0 * t);
    return a.add(b);
}

/// Unit tangent vector at parameter `t` for a cubic Bézier curve.
pub fn cubicTangent(pts: [4]Pos2, t: f32): Vec2 {
    const d = cubicDerivative(pts, t);
    const len = d.length();
    if (len > 1.0e-6) return d.scale(1.0 / len);
    // Fallback for degenerate endpoint control points
    const chord = pts[3].subPos(pts[0]);
    const clen = chord.length();
    if (clen > 1.0e-6) return chord.scale(1.0 / clen);
    return vec2(1.0, 0.0);
}

/// Left-hand unit normal vector at parameter `t` for a cubic Bézier curve.
pub fn cubicNormal(pts: [4]Pos2, t: f32): Vec2 {
    const tan = cubicTangent(pts, t);
    return vec2(-tan.y, tan.x);
}

/// Signed curvature `kappa(t) = (x' y'' - y' x'') / (x'^2 + y'^2)^(3/2)` of a cubic Bézier.
pub fn cubicCurvature(pts: [4]Pos2, t: f32): f32 {
    const d1 = cubicDerivative(pts, t);
    const d2 = cubicSecondDerivative(pts, t);
    const cross = d1.x * d2.y - d1.y * d2.x;
    const speed_sq = d1.x * d1.x + d1.y * d1.y;
    if (speed_sq <= 1.0e-10) return 0.0;
    return cross / (speed_sq * @sqrt(speed_sq));
}

/// Signed curvature of a quadratic Bézier curve at parameter `t`.
pub fn quadraticCurvature(pts: [3]Pos2, t: f32): f32 {
    const d1 = quadraticDerivative(pts, t);
    const d2 = quadraticSecondDerivative(pts);
    const cross = d1.x * d2.y - d1.y * d2.x;
    const speed_sq = d1.x * d1.x + d1.y * d1.y;
    if (speed_sq <= 1.0e-10) return 0.0;
    return cross / (speed_sq * @sqrt(speed_sq));
}

/// Split a quadratic Bézier curve at parameter `t` using de Casteljau's algorithm.
pub fn splitQuadraticAt(pts: [3]Pos2, t: f32): QuadraticSplit {
    const p01 = lerpPos2(pts[0], pts[1], t);
    const p12 = lerpPos2(pts[1], pts[2], t);
    const p012 = lerpPos2(p01, p12, t);
    return QuadraticSplit{
        left: [pts[0], p01, p012],
        right: [p012, p12, pts[2]],
    };
}

/// Split a cubic Bézier curve at parameter `t` using de Casteljau's algorithm.
pub fn splitCubicAt(pts: [4]Pos2, t: f32): CubicSplit {
    const p01 = lerpPos2(pts[0], pts[1], t);
    const p12 = lerpPos2(pts[1], pts[2], t);
    const p23 = lerpPos2(pts[2], pts[3], t);
    const p012 = lerpPos2(p01, p12, t);
    const p123 = lerpPos2(p12, p23, t);
    const p0123 = lerpPos2(p012, p123, t);
    return CubicSplit{
        left: [pts[0], p01, p012, p0123],
        right: [p0123, p123, p23, pts[3]],
    };
}

/// Extract the sub-curve of a quadratic Bézier on `[t0, t1]`.
pub fn subCurveQuadratic(pts: [3]Pos2, t0_in: f32, t1_in: f32): [3]Pos2 {
    const t0 = std.math.clamp(t0_in, 0.0, 1.0);
    const t1 = std.math.clamp(t1_in, t0, 1.0);
    const s1 = splitQuadraticAt(pts, t0).right;
    const denom = 1.0 - t0;
    if (denom <= 1.0e-6) return s1;
    const rel_t = std.math.clamp((t1 - t0) / denom, 0.0, 1.0);
    return splitQuadraticAt(s1, rel_t).left;
}

/// Extract the sub-curve of a cubic Bézier on `[t0, t1]`.
pub fn subCurveCubic(pts: [4]Pos2, t0_in: f32, t1_in: f32): [4]Pos2 {
    const t0 = std.math.clamp(t0_in, 0.0, 1.0);
    const t1 = std.math.clamp(t1_in, t0, 1.0);
    const s1 = splitCubicAt(pts, t0).right;
    const denom = 1.0 - t0;
    if (denom <= 1.0e-6) return s1;
    const rel_t = std.math.clamp((t1 - t0) / denom, 0.0, 1.0);
    return splitCubicAt(s1, rel_t).left;
}

/// Compute exact tight axis-aligned bounding box of a quadratic Bézier curve.
pub fn tightQuadraticBounds(pts: [3]Pos2): Rect {
    let rect = Rect.fromTwoPos(pts[0], pts[2]);
    // Derivative along x: 2*(1-t)*(p1-p0) + 2*t*(p2-p1) = 0 => t = (p0-p1)/(p0 - 2*p1 + p2)
    const dx = pts[0].x - 2.0 * pts[1].x + pts[2].x;
    if (@abs(dx) > 1.0e-6) {
        const tx = (pts[0].x - pts[1].x) / dx;
        if (tx > 0.0 && tx < 1.0) rect.extendWith(evalQuadratic(pts, tx));
    }
    const dy = pts[0].y - 2.0 * pts[1].y + pts[2].y;
    if (@abs(dy) > 1.0e-6) {
        const ty = (pts[0].y - pts[1].y) / dy;
        if (ty > 0.0 && ty < 1.0) rect.extendWith(evalQuadratic(pts, ty));
    }
    return rect;
}

/// Helper to solve 1D quadratic `a*t^2 + b*t + c = 0` for roots in `(0, 1)`.
fn solveQuadratic01(a: f32, b: f32, c: f32): InflectionRoots {
    let res = InflectionRoots{};
    if (@abs(a) <= 1.0e-6) {
        if (@abs(b) > 1.0e-6) {
            const t = -c / b;
            if (t > 0.0 && t < 1.0) {
                res.roots[0] = t;
                res.count = 1;
            }
        }
        return res;
    }
    const disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return res;
    const sq = @sqrt(disc);
    const t0 = (-b - sq) / (2.0 * a);
    const t1 = (-b + sq) / (2.0 * a);
    if (t0 > 0.0 && t0 < 1.0) {
        res.roots[res.count] = t0;
        res.count += 1;
    }
    if (t1 > 0.0 && t1 < 1.0 && (res.count == 0 || @abs(t1 - t0) > 1.0e-5)) {
        res.roots[res.count] = t1;
        res.count += 1;
    }
    if (res.count == 2 && res.roots[0] > res.roots[1]) {
        const tmp = res.roots[0];
        res.roots[0] = res.roots[1];
        res.roots[1] = tmp;
    }
    return res;
}

/// Compute exact tight axis-aligned bounding box of a cubic Bézier curve by solving `B'(t) = 0`.
pub fn tightCubicBounds(pts: [4]Pos2): Rect {
    let rect = Rect.fromTwoPos(pts[0], pts[3]);
    // B'(t) = 3*(a*t^2 + b*t + c) where:
    // a = -p0 + 3*p1 - 3*p2 + p3, b = 2*(p0 - 2*p1 + p2), c = p1 - p0
    const ax = -pts[0].x + 3.0 * pts[1].x - 3.0 * pts[2].x + pts[3].x;
    const bx = 2.0 * (pts[0].x - 2.0 * pts[1].x + pts[2].x);
    const cx = pts[1].x - pts[0].x;
    const rx = solveQuadratic01(ax, bx, cx);
    for (i of 0..rx.count) {
        rect.extendWith(evalCubic(pts, rx.roots[i]));
    }

    const ay = -pts[0].y + 3.0 * pts[1].y - 3.0 * pts[2].y + pts[3].y;
    const by = 2.0 * (pts[0].y - 2.0 * pts[1].y + pts[2].y);
    const cy = pts[1].y - pts[0].y;
    const ry = solveQuadratic01(ay, by, cy);
    for (i of 0..ry.count) {
        rect.extendWith(evalCubic(pts, ry.roots[i]));
    }
    return rect;
}

/// Solve for inflection points of a cubic Bézier curve in `(0, 1)` where `B'(t) x B''(t) = 0`.
pub fn cubicInflectionPoints(pts: [4]Pos2): InflectionRoots {
    // Express curve as B(t) = p0 + 3*a*t + 3*b*t^2 + c*t^3
    const a = pts[1].subPos(pts[0]);
    const b = pts[2].subPos(pts[1]).sub(a);
    const c = pts[3].subPos(pts[2]).sub(pts[2].subPos(pts[1])).sub(b);

    // Cross products:
    // (B' x B'') / 18 = (b x c) * t^2 + (a x c) * t + (a x b) = 0
    const coeff_a = b.x * c.y - b.y * c.x;
    const coeff_b = a.x * c.y - a.y * c.x;
    const coeff_c = a.x * b.y - a.y * b.x;
    return solveQuadratic01(coeff_a, coeff_b, coeff_c);
}

/// Flatness metric for a quadratic Bézier: distance from control point `p1` to midpoint of `[p0, p2]`.
pub fn quadraticFlatnessSq(pts: [3]Pos2): f32 {
    const mid = lerpPos2(pts[0], pts[2], 0.5);
    const d = pts[1].subPos(mid);
    return d.x * d.x + d.y * d.y;
}

/// Flatness metric for a cubic Bézier (upper bound on max deviation from chord `[p0, p3]`).
pub fn cubicFlatnessSq(pts: [4]Pos2): f32 {
    const ux = 3.0 * pts[1].x - 2.0 * pts[0].x - pts[3].x;
    const uy = 3.0 * pts[1].y - 2.0 * pts[0].y - pts[3].y;
    const vx = 3.0 * pts[2].x - 2.0 * pts[3].x - pts[0].x;
    const vy = 3.0 * pts[2].y - 2.0 * pts[3].y - pts[0].y;
    const mx = @max(ux * ux, vx * vx);
    const my = @max(uy * uy, vy * vy);
    return (mx + my) / 16.0;
}

fn flattenQuadRec(
    alloc: std.mem.Allocator,
    pts: [3]Pos2,
    tol_sq: f32,
    depth: usize,
    out: *std.ArrayListUnmanaged(Pos2),
): ! {
    if (depth >= 12 || quadraticFlatnessSq(pts) <= tol_sq) {
        try out.append(alloc, pts[2]);
        return;
    }
    const split = splitQuadraticAt(pts, 0.5);
    try flattenQuadRec(alloc, split.left, tol_sq, depth + 1, out);
    try flattenQuadRec(alloc, split.right, tol_sq, depth + 1, out);
}

/// Adaptively flatten a quadratic Bézier curve to a polyline within `tolerance` pixels.
pub fn flattenQuadraticAdaptive(
    alloc: std.mem.Allocator,
    pts: [3]Pos2,
    tolerance: f32,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    const tol = @max(1.0e-3, tolerance);
    try out.append(alloc, pts[0]);
    try flattenQuadRec(alloc, pts, tol * tol, 0, &out);
    return out;
}

fn flattenCubicRec(
    alloc: std.mem.Allocator,
    pts: [4]Pos2,
    tol_sq: f32,
    depth: usize,
    out: *std.ArrayListUnmanaged(Pos2),
): ! {
    if (depth >= 12 || cubicFlatnessSq(pts) <= tol_sq) {
        try out.append(alloc, pts[3]);
        return;
    }
    const split = splitCubicAt(pts, 0.5);
    try flattenCubicRec(alloc, split.left, tol_sq, depth + 1, out);
    try flattenCubicRec(alloc, split.right, tol_sq, depth + 1, out);
}

/// Adaptively flatten a cubic Bézier curve to a polyline within `tolerance` pixels.
pub fn flattenCubicAdaptive(
    alloc: std.mem.Allocator,
    pts: [4]Pos2,
    tolerance: f32,
): std.ArrayListUnmanaged(Pos2)! {
    let out: std.ArrayListUnmanaged(Pos2) = .empty;
    errdefer out.deinit(alloc);
    const tol = @max(1.0e-3, tolerance);
    try out.append(alloc, pts[0]);
    try flattenCubicRec(alloc, pts, tol * tol, 0, &out);
    return out;
}

/// Arc-length lookup table for uniform-speed sampling along a parametric curve.
pub struct ArcLengthLut {
    samples: std.ArrayListUnmanaged(f32) = .empty,
    total_length: f32 = 0.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.samples.deinit(alloc);
    }

    /// Map an arc-length distance `s` in `[0, total_length]` to parameter `t` in `[0, 1]`.
    pub fn tAtLength(s_in: f32): f32 {
        const n = _.samples.items.len;
        if (n < 2 || _.total_length <= 1.0e-6) return 0.0;
        const s = std.math.clamp(s_in, 0.0, _.total_length);
        // Binary search for interval `[lo, lo+1]` containing `s`
        let lo: usize = 0;
        let hi: usize = n - 1;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.samples.items[mid] <= s) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        const s0 = _.samples.items[lo];
        const s1 = _.samples.items[hi];
        const seg = s1 - s0;
        const frac = if (seg > 1.0e-6) (s - s0) / seg else 0.0;
        const denom = f32(n - 1);
        return (f32(lo) + frac) / denom;
    }

    /// Map normalized arc-length fraction `u` in `[0, 1]` to parameter `t` in `[0, 1]`.
    pub fn tAtFraction(u: f32): f32 {
        return _.tAtLength(std.math.clamp(u, 0.0, 1.0) * _.total_length);
    }
}

/// Build an `ArcLengthLut` for a quadratic Bézier curve using `steps` uniform parameter steps.
pub fn buildQuadraticArcLut(alloc: std.mem.Allocator, pts: [3]Pos2, steps_in: usize): ArcLengthLut! {
    const steps = @max(4, steps_in);
    let lut = ArcLengthLut{};
    errdefer lut.deinit(alloc);
    try lut.samples.ensureTotalCapacity(alloc, steps + 1);
    try lut.samples.append(alloc, 0.0);

    let prev = pts[0];
    let accum: f32 = 0.0;
    for (i of 1..(steps + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
        const cur = evalQuadratic(pts, t);
        accum += cur.subPos(prev).length();
        try lut.samples.append(alloc, accum);
        prev = cur;
    }
    lut.total_length = accum;
    return lut;
}

/// Build an `ArcLengthLut` for a cubic Bézier curve using `steps` uniform parameter steps.
pub fn buildCubicArcLut(alloc: std.mem.Allocator, pts: [4]Pos2, steps_in: usize): ArcLengthLut! {
    const steps = @max(4, steps_in);
    let lut = ArcLengthLut{};
    errdefer lut.deinit(alloc);
    try lut.samples.ensureTotalCapacity(alloc, steps + 1);
    try lut.samples.append(alloc, 0.0);

    let prev = pts[0];
    let accum: f32 = 0.0;
    for (i of 1..(steps + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
        const cur = evalCubic(pts, t);
        accum += cur.subPos(prev).length();
        try lut.samples.append(alloc, accum);
        prev = cur;
    }
    lut.total_length = accum;
    return lut;
}

/// Find the closest point on a quadratic Bézier curve to `query` via coarse search + Newton refinement.
pub fn closestPointOnQuadratic(pts: [3]Pos2, query: Pos2, coarse_steps_in: usize): ClosestBezierPoint {
    const steps = @max(8, coarse_steps_in);
    let best_t: f32 = 0.0;
    let best_pt = pts[0];
    let best_d2 = best_pt.subPos(query).lengthSq();

    for (i of 1..(steps + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
        const p = evalQuadratic(pts, t);
        const d2 = p.subPos(query).lengthSq();
        if (d2 < best_d2) {
            best_d2 = d2;
            best_t = t;
            best_pt = p;
        }
    }

    // 4 Newton-Raphson iterations on f(t) = (B(t) - Q) . B'(t) = 0
    let t = best_t;
    for (iter of 0..4) {
        * = iter;
        const p = evalQuadratic(pts, t);
        const diff = p.subPos(query);
        const d1 = quadraticDerivative(pts, t);
        const d2 = quadraticSecondDerivative(pts);
        const f_val = diff.dot(d1);
        const f_prime = d1.dot(d1) + diff.dot(d2);
        if (@abs(f_prime) <= 1.0e-8) break;
        t = std.math.clamp(t - f_val / f_prime, 0.0, 1.0);
    }
    const final_pt = evalQuadratic(pts, t);
    const final_d2 = final_pt.subPos(query).lengthSq();
    if (final_d2 < best_d2) {
        return ClosestBezierPoint{ t: t, point: final_pt, distance: @sqrt(final_d2) };
    }
    return ClosestBezierPoint{ t: best_t, point: best_pt, distance: @sqrt(best_d2) };
}

/// Find the closest point on a cubic Bézier curve to `query` via coarse search + Newton refinement.
pub fn closestPointOnCubic(pts: [4]Pos2, query: Pos2, coarse_steps_in: usize): ClosestBezierPoint {
    const steps = @max(12, coarse_steps_in);
    let best_t: f32 = 0.0;
    let best_pt = pts[0];
    let best_d2 = best_pt.subPos(query).lengthSq();

    for (i of 1..(steps + 1)) {
        const t = @as(f32, @floatFromInt(i)) / @as(f32, @floatFromInt(steps));
        const p = evalCubic(pts, t);
        const d2 = p.subPos(query).lengthSq();
        if (d2 < best_d2) {
            best_d2 = d2;
            best_t = t;
            best_pt = p;
        }
    }

    let t = best_t;
    for (iter of 0..5) {
        * = iter;
        const p = evalCubic(pts, t);
        const diff = p.subPos(query);
        const d1 = cubicDerivative(pts, t);
        const d2 = cubicSecondDerivative(pts, t);
        const f_val = diff.dot(d1);
        const f_prime = d1.dot(d1) + diff.dot(d2);
        if (@abs(f_prime) <= 1.0e-8) break;
        t = std.math.clamp(t - f_val / f_prime, 0.0, 1.0);
    }
    const final_pt = evalCubic(pts, t);
    const final_d2 = final_pt.subPos(query).lengthSq();
    if (final_d2 < best_d2) {
        return ClosestBezierPoint{ t: t, point: final_pt, distance: @sqrt(final_d2) };
    }
    return ClosestBezierPoint{ t: best_t, point: best_pt, distance: @sqrt(best_d2) };
}

/// Approximate a cubic Bézier curve with quadratic Bézier segments within `tolerance` (midpoint elevation).
pub fn cubicToQuadratics(
    alloc: std.mem.Allocator,
    pts: [4]Pos2,
    tolerance: f32,
): std.ArrayListUnmanaged([3]Pos2)! {
    let out: std.ArrayListUnmanaged([3]Pos2) = .empty;
    errdefer out.deinit(alloc);
    const tol = @max(1.0e-3, tolerance);
    try cubicToQuadRec(alloc, pts, tol * tol, 0, &out);
    return out;
}

fn cubicToQuadRec(
    alloc: std.mem.Allocator,
    pts: [4]Pos2,
    tol_sq: f32,
    depth: usize,
    out: *std.ArrayListUnmanaged([3]Pos2),
): ! {
    // Distance between the two candidate quadratic control points (3*p1 - p0)/2 and (3*p2 - p3)/2
    const c1 = pos2((3.0 * pts[1].x - pts[0].x) * 0.5, (3.0 * pts[1].y - pts[0].y) * 0.5);
    const c2 = pos2((3.0 * pts[2].x - pts[3].x) * 0.5, (3.0 * pts[2].y - pts[3].y) * 0.5);
    // Max error of midpoint quadratic approximation is |c2 - c1| / (6 * sqrt(3)) ~ |c2 - c1| / 10.392
    const err_sq = c2.subPos(c1).lengthSq() / 108.0;
    if (depth >= 8 || err_sq <= tol_sq) {
        const mid_ctrl = lerpPos2(c1, c2, 0.5);
        const q_seg: [3]Pos2 = [pts[0], mid_ctrl, pts[3]];
        try out.append(alloc, q_seg);
        return;
    }
    const split = splitCubicAt(pts, 0.5);
    try cubicToQuadRec(alloc, split.left, tol_sq, depth + 1, out);
    try cubicToQuadRec(alloc, split.right, tol_sq, depth + 1, out);
}

/// Elevate a quadratic Bézier curve to an exact degree-3 cubic Bézier curve.
pub fn elevateQuadraticToCubic(pts: [3]Pos2): [4]Pos2 {
    const c1 = pos2(
        pts[0].x + (2.0 / 3.0) * (pts[1].x - pts[0].x),
        pts[0].y + (2.0 / 3.0) * (pts[1].y - pts[0].y),
    );
    const c2 = pos2(
        pts[2].x + (2.0 / 3.0) * (pts[1].x - pts[2].x),
        pts[2].y + (2.0 / 3.0) * (pts[1].y - pts[2].y),
    );
    const out_c: [4]Pos2 = [pts[0], c1, c2, pts[2]];
    return out_c;
}

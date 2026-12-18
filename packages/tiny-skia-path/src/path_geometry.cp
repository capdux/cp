// Ported 1:1 from tiny-skia-path@0.12.0 `src/path_geometry.rs`
const std = @import("std");
import { NormalizedF32 } from "strict-num";
import { FLOAT_PI, NormalizedF32Exclusive } from "./floating_point.cp";
import { F32x2 } from "./f32x2_t.cp";
import { Point } from "./point.cp";
import {
    SCALAR_NEARLY_ZERO,
    SCALAR_ROOT_2_OVER_2,
    bound,
    invert as scalarInvert,
    isFinite,
    isNearlyZero,
} from "./scalar.cp";
import { Transform } from "./transform.cp";

/// Clockwise / counter-clockwise direction for closed contours and unit arcs.
pub enum PathDirection {
    CW,
    CCW,
}

/// Pair of `Conic`s returned by `Conic.chop()`.
pub struct ConicPair {
    pub first: Conic,
    pub second: Conic,
}

/// Quadratic Bezier polynomial coefficients: `eval(t) == A*t^2 + B*t + C`.
pub struct QuadCoeff {
    pub a: F32x2,
    pub b: F32x2,
    pub c: F32x2,

    pub static fn default(): QuadCoeff {
        return QuadCoeff {
            a: F32x2.default(),
            b: F32x2.default(),
            c: F32x2.default(),
        };
    }

    pub static fn fromPoints(points: *const [3]Point): QuadCoeff {
        const c = points[0].toF32x2();
        const p1 = points[1].toF32x2();
        const p2 = points[2].toF32x2();
        const b = times2(p1.sub(c));
        const a = p2.sub(times2(p1)).add(c);
        return QuadCoeff { a: a, b: b, c: c };
    }

    pub fn eval(t: F32x2): F32x2 {
        return _.a.mul(t).add(_.b).mul(t).add(_.c);
    }
}

/// Cubic Bezier polynomial coefficients: `eval(t) == A*t^3 + B*t^2 + C*t + D`.
pub struct CubicCoeff {
    pub a: F32x2,
    pub b: F32x2,
    pub c: F32x2,
    pub d: F32x2,

    pub static fn default(): CubicCoeff {
        return CubicCoeff {
            a: F32x2.default(),
            b: F32x2.default(),
            c: F32x2.default(),
            d: F32x2.default(),
        };
    }

    pub static fn fromPoints(points: *const [4]Point): CubicCoeff {
        const p0 = points[0].toF32x2();
        const p1 = points[1].toF32x2();
        const p2 = points[2].toF32x2();
        const p3 = points[3].toF32x2();
        const three = F32x2.splat(3.0);
        return CubicCoeff {
            a: p3.add(three.mul(p1.sub(p2))).sub(p0),
            b: three.mul(p2.sub(times2(p1)).add(p0)),
            c: three.mul(p1.sub(p0)),
            d: p0,
        };
    }

    pub fn eval(t: F32x2): F32x2 {
        return _.a.mul(t).add(_.b).mul(t).add(_.c).mul(t).add(_.d);
    }
}

pub fn newTValues(): [3]NormalizedF32Exclusive {
    return [NormalizedF32Exclusive.ANY, NormalizedF32Exclusive.ANY, NormalizedF32Exclusive.ANY];
}

fn interp(v0: F32x2, v1: F32x2, t: F32x2): F32x2 {
    return v0.add(v1.sub(v0).mul(t));
}

fn times2(val: F32x2): F32x2 {
    return val.add(val);
}

pub fn chopQuadAt(src: []const Point, t: NormalizedF32Exclusive, dst: *[5]Point) {
    const p0 = src[0].toF32x2();
    const p1 = src[1].toF32x2();
    const p2 = src[2].toF32x2();
    const tt = F32x2.splat(t.get());

    const p01 = interp(p0, p1, tt);
    const p12 = interp(p1, p2, tt);

    dst[0] = Point.fromF32x2(p0);
    dst[1] = Point.fromF32x2(p01);
    dst[2] = Point.fromF32x2(interp(p01, p12, tt));
    dst[3] = Point.fromF32x2(p12);
    dst[4] = Point.fromF32x2(p2);
}

pub fn validUnitDivide(numer_in: f32, denom_in: f32): NormalizedF32Exclusive? {
    let numer = numer_in;
    let denom = denom_in;
    if (numer < 0.0) {
        numer = -numer;
        denom = -denom;
    }
    if (denom == 0.0 || numer == 0.0 || numer >= denom) {
        return null;
    }
    const r = numer / denom;
    return NormalizedF32Exclusive.new(r);
}

/// Solve `a*t^2 + b*t + c = 0` for roots strictly in `(0, 1)`.
pub fn findUnitQuadRoots(a: f32, b: f32, c: f32, roots: *[3]NormalizedF32Exclusive): usize {
    if (a == 0.0) {
        if (r := validUnitDivide(-c, b)) {
            roots[0] = r;
            return 1;
        }
        return 0;
    }

    let dr: f64 = (b as f64) * (b as f64) - 4.0 * (a as f64) * (c as f64);
    if (dr < 0.0) {
        return 0;
    }
    dr = @sqrt(dr);
    const r: f32 = @floatCast(dr);
    if (!isFinite(r)) {
        return 0;
    }

    const q = if (b < 0.0) -(b - r) / 2.0 else -(b + r) / 2.0;

    let roots_offset: usize = 0;
    if (r0 := validUnitDivide(q, a)) {
        roots[roots_offset] = r0;
        roots_offset += 1;
    }
    if (r1 := validUnitDivide(c, q)) {
        roots[roots_offset] = r1;
        roots_offset += 1;
    }

    if (roots_offset == 2) {
        if (roots[0].get() > roots[1].get()) {
            const tmp = roots[0];
            roots[0] = roots[1];
            roots[1] = tmp;
        } else if (roots[0].eql(roots[1])) {
            roots_offset -= 1;
        }
    }

    return roots_offset;
}

pub fn chopCubicAt2(src: *const [4]Point, t: NormalizedF32Exclusive, dst: []Point) {
    const p0 = src[0].toF32x2();
    const p1 = src[1].toF32x2();
    const p2 = src[2].toF32x2();
    const p3 = src[3].toF32x2();
    const tt = F32x2.splat(t.get());

    const ab = interp(p0, p1, tt);
    const bc = interp(p1, p2, tt);
    const cd = interp(p2, p3, tt);
    const abc = interp(ab, bc, tt);
    const bcd = interp(bc, cd, tt);
    const abcd = interp(abc, bcd, tt);

    dst[0] = Point.fromF32x2(p0);
    dst[1] = Point.fromF32x2(ab);
    dst[2] = Point.fromF32x2(abc);
    dst[3] = Point.fromF32x2(abcd);
    dst[4] = Point.fromF32x2(bcd);
    dst[5] = Point.fromF32x2(cd);
    dst[6] = Point.fromF32x2(p3);
}

pub fn findQuadExtrema(a: f32, b: f32, c: f32): NormalizedF32Exclusive? {
    return validUnitDivide(a - b, a - b - b + c);
}

pub fn findQuadMaxCurvature(src: *const [3]Point): NormalizedF32 {
    const ax = src[1].x - src[0].x;
    const ay = src[1].y - src[0].y;
    const bx = src[0].x - src[1].x - src[1].x + src[2].x;
    const by = src[0].y - src[1].y - src[1].y + src[2].y;

    let numer = -(ax * bx + ay * by);
    let denom = bx * bx + by * by;
    if (denom < 0.0) {
        numer = -numer;
        denom = -denom;
    }

    if (numer <= 0.0) {
        return NormalizedF32.ZERO;
    }
    if (numer >= denom) {
        return NormalizedF32.ONE;
    }

    const t = numer / denom;
    return NormalizedF32.new(t).?;
}

pub fn evalQuadAt(src: *const [3]Point, t: NormalizedF32): Point {
    return Point.fromF32x2(QuadCoeff.fromPoints(src).eval(F32x2.splat(t.get())));
}

pub fn evalQuadTangentAt(src: *const [3]Point, tol: NormalizedF32): Point {
    if ((tol.get() == 0.0 && src[0].eql(src[1]))
        || (tol.get() == 1.0 && src[1].eql(src[2])))
    {
        return src[2].sub(src[0]);
    }

    const p0 = src[0].toF32x2();
    const p1 = src[1].toF32x2();
    const p2 = src[2].toF32x2();

    const b = p1.sub(p0);
    const a = p2.sub(p1).sub(b);
    const t = a.mul(F32x2.splat(tol.get())).add(b);
    return Point.fromF32x2(t.add(t));
}

fn formulateF1DotF2(src: [4]f32): [4]f32 {
    const a = src[1] - src[0];
    const b = src[2] - 2.0 * src[1] + src[0];
    const c = src[3] + 3.0 * (src[1] - src[2]) - src[0];
    return [c * c, 3.0 * b * c, 2.0 * b * b + c * a, a * b];
}

fn scalarCubeRoot(x: f32): f32 {
    return std.math.pow(f32, x, 0.3333333);
}

fn sortArray3(arr: *[3]NormalizedF32) {
    if (arr[0].get() > arr[1].get()) {
        const tmp = arr[0];
        arr[0] = arr[1];
        arr[1] = tmp;
    }
    if (arr[1].get() > arr[2].get()) {
        const tmp = arr[1];
        arr[1] = arr[2];
        arr[2] = tmp;
    }
    if (arr[0].get() > arr[1].get()) {
        const tmp = arr[0];
        arr[0] = arr[1];
        arr[1] = tmp;
    }
}

fn collapseDuplicates3(arr: *[3]NormalizedF32): usize {
    let len: usize = 3;
    if (arr[1].get() == arr[2].get()) {
        len = 2;
    }
    if (arr[0].get() == arr[1].get()) {
        len = 1;
    }
    return len;
}

fn solveCubicPoly(coeff: *const [4]f32, t_values: *[3]NormalizedF32): usize {
    if (isNearlyZero(coeff[0])) {
        let tmp_t = newTValues();
        const count = findUnitQuadRoots(coeff[1], coeff[2], coeff[3], &tmp_t);
        for (i of 0..count) {
            t_values[i] = tmp_t[i].toNormalized();
        }
        return count;
    }

    const inva = scalarInvert(coeff[0]);
    const a = coeff[1] * inva;
    const b = coeff[2] * inva;
    const c = coeff[3] * inva;

    const q = (a * a - b * 3.0) / 9.0;
    const r = (2.0 * a * a * a - 9.0 * a * b + 27.0 * c) / 54.0;

    const q3 = q * q * q;
    const r2_minus_q3 = r * r - q3;
    const adiv3 = a / 3.0;

    if (r2_minus_q3 < 0.0) {
        const theta = std.math.acos(bound(r / @sqrt(q3), -1.0, 1.0));
        const neg2_root_q = -2.0 * @sqrt(q);

        t_values[0] = NormalizedF32.newClamped(neg2_root_q * @cos(theta / 3.0) - adiv3);
        t_values[1] = NormalizedF32.newClamped(
            neg2_root_q * @cos((theta + 2.0 * FLOAT_PI) / 3.0) - adiv3,
        );
        t_values[2] = NormalizedF32.newClamped(
            neg2_root_q * @cos((theta - 2.0 * FLOAT_PI) / 3.0) - adiv3,
        );

        sortArray3(t_values);
        return collapseDuplicates3(t_values);
    }

    let root_a = @abs(r) + @sqrt(r2_minus_q3);
    root_a = scalarCubeRoot(root_a);
    if (r > 0.0) {
        root_a = -root_a;
    }
    if (root_a != 0.0) {
        root_a += q / root_a;
    }

    t_values[0] = NormalizedF32.newClamped(root_a - adiv3);
    return 1;
}

pub fn findCubicMaxCurvature(src: *const [4]Point, t_values: *[3]NormalizedF32): []const NormalizedF32 {
    let coeff_x = formulateF1DotF2([src[0].x, src[1].x, src[2].x, src[3].x]);
    const coeff_y = formulateF1DotF2([src[0].y, src[1].y, src[2].y, src[3].y]);
    for (i of 0..4) {
        coeff_x[i] += coeff_y[i];
    }
    const len = solveCubicPoly(&coeff_x, t_values);
    return t_values[0..len];
}

pub fn evalCubicPosAt(src: *const [4]Point, t: NormalizedF32): Point {
    return Point.fromF32x2(CubicCoeff.fromPoints(src).eval(F32x2.splat(t.get())));
}

fn evalCubicDerivative(src: *const [4]Point, t: NormalizedF32): Point {
    const p0 = src[0].toF32x2();
    const p1 = src[1].toF32x2();
    const p2 = src[2].toF32x2();
    const p3 = src[3].toF32x2();

    const coeff = QuadCoeff {
        a: p3.add(F32x2.splat(3.0).mul(p1.sub(p2))).sub(p0),
        b: times2(p2.sub(times2(p1)).add(p0)),
        c: p1.sub(p0),
    };
    return Point.fromF32x2(coeff.eval(F32x2.splat(t.get())));
}

pub fn evalCubicTangentAt(src: *const [4]Point, t: NormalizedF32): Point {
    if ((t.get() == 0.0 && src[0].eql(src[1])) || (t.get() == 1.0 && src[2].eql(src[3]))) {
        let tangent = if (t.get() == 0.0) src[2].sub(src[0]) else src[3].sub(src[1]);
        if (tangent.x == 0.0 && tangent.y == 0.0) {
            tangent = src[3].sub(src[0]);
        }
        return tangent;
    }
    return evalCubicDerivative(src, t);
}

pub fn findCubicExtrema(a: f32, b: f32, c: f32, d: f32, t_values: *[3]NormalizedF32Exclusive): usize {
    const aa = d - a + 3.0 * (b - c);
    const bb = 2.0 * (a - b - b + c);
    const cc = b - a;
    return findUnitQuadRoots(aa, bb, cc, t_values);
}

pub fn findCubicInflections(src: *const [4]Point, t_values: *[3]NormalizedF32Exclusive): []const NormalizedF32Exclusive {
    const ax = src[1].x - src[0].x;
    const ay = src[1].y - src[0].y;
    const bx = src[2].x - 2.0 * src[1].x + src[0].x;
    const by = src[2].y - 2.0 * src[1].y + src[0].y;
    const cx = src[3].x + 3.0 * (src[1].x - src[2].x) - src[0].x;
    const cy = src[3].y + 3.0 * (src[1].y - src[2].y) - src[0].y;

    const len = findUnitQuadRoots(
        bx * cy - by * cx,
        ax * cy - ay * cx,
        ax * by - ay * bx,
        t_values,
    );
    return t_values[0..len];
}

fn onSameSide(src: *const [4]Point, test_index: usize, line_index: usize): bool {
    const origin = src[line_index];
    const line = src[line_index + 1].sub(origin);
    let crosses: [2]f32 = [0.0, 0.0];
    for (index of 0..2) {
        const test_line = src[test_index + @as(usize, @intCast(index))].sub(origin);
        crosses[index] = line.cross(test_line);
    }
    return crosses[0] * crosses[1] >= 0.0;
}

fn calcCubicPrecision(src: *const [4]Point): f32 {
    return (src[1].distanceToSqd(src[0])
        + src[2].distanceToSqd(src[1])
        + src[3].distanceToSqd(src[2])) * 1e-8;
}

pub fn findCubicCusp(src: *const [4]Point): NormalizedF32Exclusive? {
    if (src[0].eql(src[1]) || src[2].eql(src[3])) {
        return null;
    }
    if (onSameSide(src, 0, 2) || onSameSide(src, 2, 0)) {
        return null;
    }

    let t_values: [3]NormalizedF32 = [NormalizedF32.ZERO, NormalizedF32.ZERO, NormalizedF32.ZERO];
    const max_curvature = findCubicMaxCurvature(src, &t_values);
    for (i of 0..max_curvature.len) {
        const test_t = max_curvature[i];
        if (0.0 >= test_t.get() || test_t.get() >= 1.0) {
            continue;
        }
        const d_pt = evalCubicDerivative(src, test_t);
        const d_pt_mag = d_pt.lengthSqd();
        const precision = calcCubicPrecision(src);
        if (d_pt_mag < precision) {
            return NormalizedF32Exclusive.newBounded(test_t.get());
        }
    }
    return null;
}

fn subdivideWeightValue(w: f32): f32 {
    return @sqrt(0.5 + w * 0.5);
}

fn between(a: f32, b: f32, c: f32): bool {
    return (a - b) * (c - b) <= 0.0;
}

fn subdivideConic(src: Conic, points: []Point, level_in: u8): []Point {
    if (level_in == 0) {
        points[0] = src.points[1];
        points[1] = src.points[2];
        return points[2..];
    }

    let dst = src.chop();
    const start_y = src.points[0].y;
    const end_y = src.points[2].y;
    if (between(start_y, src.points[1].y, end_y)) {
        const mid_y = dst.first.points[2].y;
        if (!between(start_y, mid_y, end_y)) {
            const closer_y = if (@abs(mid_y - start_y) < @abs(mid_y - end_y)) start_y else end_y;
            dst.first.points[2].y = closer_y;
            dst.second.points[0].y = closer_y;
        }
        if (!between(start_y, dst.first.points[1].y, dst.first.points[2].y)) {
            dst.first.points[1].y = start_y;
        }
        if (!between(dst.second.points[0].y, dst.second.points[1].y, end_y)) {
            dst.second.points[1].y = end_y;
        }
    }

    const next_level = level_in - 1;
    const rem = subdivideConic(dst.first, points, next_level);
    return subdivideConic(dst.second, rem, next_level);
}

/// Rational quadratic Bezier curve (conic section) used for circles/arcs/joins.
pub struct Conic {
    pub points: [3]Point,
    pub weight: f32,

    pub static fn default(): Conic {
        return Conic {
            points: [Point.zero(), Point.zero(), Point.zero()],
            weight: 0.0,
        };
    }

    pub static fn new(pt0: Point, pt1: Point, pt2: Point, weight: f32): Conic {
        return Conic {
            points: [pt0, pt1, pt2],
            weight: weight,
        };
    }

    pub static fn fromPoints(pts: []const Point, weight: f32): Conic {
        return Conic {
            points: [pts[0], pts[1], pts[2]],
            weight: weight,
        };
    }

    pub fn computeQuadPow2(tolerance: f32): u8? {
        if (tolerance < 0.0 || !isFinite(tolerance)) {
            return null;
        }
        if (!_.points[0].isFinite() || !_.points[1].isFinite() || !_.points[2].isFinite()) {
            return null;
        }

        const MAX_CONIC_TO_QUAD_POW2: usize = 4;
        const a = _.weight - 1.0;
        const k = a / (4.0 * (2.0 + a));
        const x = k * (_.points[0].x - 2.0 * _.points[1].x + _.points[2].x);
        const y = k * (_.points[0].y - 2.0 * _.points[1].y + _.points[2].y);

        let err = @sqrt(x * x + y * y);
        let pow2: u8 = 0;
        for (i of 0..MAX_CONIC_TO_QUAD_POW2) {
            * = i;
            if (err <= tolerance) {
                break;
            }
            err *= 0.25;
            pow2 += 1;
        }

        return if (pow2 > 1) pow2 else 1;
    }

    pub fn chopIntoQuadsPow2(pow2: u8, points: []Point): u8 {
        points[0] = _.points[0];
        * = subdivideConic(_, points[1..], pow2);

        const quad_count: usize = @as(usize, 1) << @intCast(pow2);
        const pt_count = 2 * quad_count + 1;
        let has_non_finite = false;
        for (i of 0..pt_count) {
            if (!points[i].isFinite()) {
                has_non_finite = true;
                break;
            }
        }
        if (has_non_finite) {
            for (i of 1..(pt_count - 1)) {
                points[i] = _.points[1];
            }
        }

        return @intCast(quad_count);
    }

    pub fn chop(): ConicPair {
        const sc = F32x2.splat(scalarInvert(1.0 + _.weight));
        const new_w = subdivideWeightValue(_.weight);

        const p0 = _.points[0].toF32x2();
        const p1 = _.points[1].toF32x2();
        const p2 = _.points[2].toF32x2();
        const ww = F32x2.splat(_.weight);

        const wp1 = ww.mul(p1);
        const m = p0.add(times2(wp1)).add(p2).mul(sc).mul(F32x2.splat(0.5));
        let m_pt = Point.fromF32x2(m);
        if (!m_pt.isFinite()) {
            const w_d: f64 = @floatCast(_.weight);
            const w_2 = w_d * 2.0;
            const scale_half = 1.0 / (1.0 + w_d) * 0.5;
            m_pt.x = (
                ((_.points[0].x as f64)
                + w_2 * (_.points[1].x as f64)
                + (_.points[2].x as f64)) * scale_half
            ) as f32;
            m_pt.y = (
                ((_.points[0].y as f64)
                + w_2 * (_.points[1].y as f64)
                + (_.points[2].y as f64)) * scale_half
            ) as f32;
        }

        return ConicPair {
            first: Conic {
                points: [_.points[0], Point.fromF32x2(p0.add(wp1).mul(sc)), m_pt],
                weight: new_w,
            },
            second: Conic {
                points: [m_pt, Point.fromF32x2(wp1.add(p2).mul(sc)), _.points[2]],
                weight: new_w,
            },
        };
    }

    pub static fn buildUnitArc(
        u_start: Point,
        u_stop: Point,
        dir: PathDirection,
        user_transform: Transform,
        dst: *[5]Conic,
    ): ([]const Conic)? {
        const x = u_start.dot(u_stop);
        let y = u_start.cross(u_stop);
        const abs_y = @abs(y);

        if (abs_y <= SCALAR_NEARLY_ZERO
            && x > 0.0
            && ((y >= 0.0 && dir == PathDirection.CW) || (y <= 0.0 && dir == PathDirection.CCW)))
        {
            return null;
        }

        if (dir == PathDirection.CCW) {
            y = -y;
        }

        let quadrant: usize = 0;
        if (y == 0.0) {
            quadrant = 2;
        } else if (x == 0.0) {
            quadrant = if (y > 0.0) 1 else 3;
        } else {
            if (y < 0.0) {
                quadrant += 2;
            }
            if ((x < 0.0) != (y < 0.0)) {
                quadrant += 1;
            }
        }

        const quadrant_points: [8]Point = [
            Point.fromXy(1.0, 0.0),
            Point.fromXy(1.0, 1.0),
            Point.fromXy(0.0, 1.0),
            Point.fromXy(-1.0, 1.0),
            Point.fromXy(-1.0, 0.0),
            Point.fromXy(-1.0, -1.0),
            Point.fromXy(0.0, -1.0),
            Point.fromXy(1.0, -1.0),
        ];

        const QUADRANT_WEIGHT: f32 = SCALAR_ROOT_2_OVER_2;
        let conic_count: usize = quadrant;
        for (i of 0..conic_count) {
            dst[i] = Conic.fromPoints(quadrant_points[(i * 2)..], QUADRANT_WEIGHT);
        }

        const final_pt = Point.fromXy(x, y);
        const last_q = quadrant_points[quadrant * 2];
        const dot_v = last_q.dot(final_pt);

        if (dot_v < 1.0) {
            let off_curve = Point.fromXy(last_q.x + x, last_q.y + y);
            const cos_theta_over_2 = @sqrt((1.0 + dot_v) / 2.0);
            * = off_curve.setLength(scalarInvert(cos_theta_over_2));
            if (!last_q.almostEqual(off_curve)) {
                dst[conic_count] = Conic.new(last_q, off_curve, final_pt, cos_theta_over_2);
                conic_count += 1;
            }
        }

        let ts = Transform.fromSinCos(u_start.y, u_start.x);
        if (dir == PathDirection.CCW) {
            ts = ts.preScale(1.0, -1.0);
        }
        ts = ts.postConcat(user_transform);

        for (i of 0..conic_count) {
            ts.mapPoints(dst[i].points[0..]);
        }

        if (conic_count == 0) {
            return null;
        }
        return dst[0..conic_count];
    }
}

/// Fixed-capacity quad buffer produced by converting a conic into quads.
pub struct AutoConicToQuads {
    pub points: [64]Point,
    pub len: u8,

    pub static fn compute(pt0: Point, pt1: Point, pt2: Point, weight: f32): AutoConicToQuads? {
        const conic = Conic.new(pt0, pt1, pt2, weight);
        const pow2 = conic.computeQuadPow2(0.25) orelse return null;
        let pts: [64]Point = [Point.zero(); 64];
        const count = conic.chopIntoQuadsPow2(pow2, pts[0..]);
        return AutoConicToQuads { points: pts, len: count };
    }
}

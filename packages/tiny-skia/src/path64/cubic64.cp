// Ported 1:1 from tiny-skia@0.12.0 `src/path64/cubic64.rs`
// Copyright 2012 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { Point64, SearchAxis } from "./point64.cp";
import * as quad64 from "./quad64.cp";
import {
    almostDequalUlps64,
    approximatelyEqual,
    approximatelyEqualHalf,
    approximatelyOneOrLess,
    approximatelyZero,
    approximatelyZeroOrMore,
    approximatelyZeroWhenComparedTo,
    between64,
    bound64,
    cubeRoot,
    interp64,
} from "./scalar64.cp";

pub const POINT_COUNT: usize = 4;
const PI: f64 = 3.141592653589793;

pub struct Cubic64Pair {
    pub points: [7]Point64,
}

pub struct CubicCoeffs {
    pub a: f64,
    pub b: f64,
    pub c: f64,
    pub d: f64,
}

pub struct Cubic64 {
    pub points: [4]Point64,

    pub static fn new(points: [4]Point64): Cubic64 {
        return Cubic64 { points: points };
    }

    pub fn asF64Slice(): [8]f64 {
        return [
            _.points[0].x,
            _.points[0].y,
            _.points[1].x,
            _.points[1].y,
            _.points[2].x,
            _.points[2].y,
            _.points[3].x,
            _.points[3].y,
        ];
    }

    pub fn pointAtT(t: f64): Point64 {
        if (t == 0.0) return _.points[0];
        if (t == 1.0) return _.points[3];

        const one_t = 1.0 - t;
        const one_t2 = one_t * one_t;
        const a = one_t2 * one_t;
        const b = 3.0 * one_t2 * t;
        const t2 = t * t;
        const c = 3.0 * one_t * t2;
        const d = t2 * t;
        return Point64.fromXy(
            a * _.points[0].x + b * _.points[1].x + c * _.points[2].x + d * _.points[3].x,
            a * _.points[0].y + b * _.points[1].y + c * _.points[2].y + d * _.points[3].y,
        );
    }

    pub fn searchRoots(
        extrema_in: usize,
        axis_intercept: f64,
        x_axis: SearchAxis,
        extreme_ts: *[6]f64,
        valid_roots: []f64,
    ): usize {
        let extrema = extrema_in;
        extrema += _.findInflections(extreme_ts[extrema..6]);
        extreme_ts[extrema] = 0.0;
        extrema += 1;
        extreme_ts[extrema] = 1.0;

        // Simple insertion sort on small array (len <= 6)
        sortF64Slice(extreme_ts[0..extrema]);

        let valid_count: usize = 0;
        let index: usize = 0;
        while (index < extrema) {
            const min_t = extreme_ts[index];
            index += 1;
            const max_t = extreme_ts[index];
            if (min_t == max_t) continue;

            const new_t = _.binarySearch(min_t, max_t, axis_intercept, x_axis);
            if (new_t >= 0.0) {
                if (valid_count >= 3) {
                    return 0;
                }
                valid_roots[valid_count] = new_t;
                valid_count += 1;
            }
        }
        return valid_count;
    }

    fn findInflections(t_values: []f64): usize {
        const ax = _.points[1].x - _.points[0].x;
        const ay = _.points[1].y - _.points[0].y;
        const bx = _.points[2].x - 2.0 * _.points[1].x + _.points[0].x;
        const by = _.points[2].y - 2.0 * _.points[1].y + _.points[0].y;
        const cx = _.points[3].x + 3.0 * (_.points[1].x - _.points[2].x) - _.points[0].x;
        const cy = _.points[3].y + 3.0 * (_.points[1].y - _.points[2].y) - _.points[0].y;
        return quad64.rootsValidT(
            bx * cy - by * cx,
            ax * cy - ay * cx,
            ax * by - ay * bx,
            t_values,
        );
    }

    fn binarySearch(min_t: f64, max_t: f64, axis_intercept: f64, x_axis: SearchAxis): f64 {
        let t = (min_t + max_t) / 2.0;
        let step = (t - min_t) / 2.0;
        let cubic_at_t = _.pointAtT(t);
        let calc_pos = cubic_at_t.axisCoord(x_axis);
        let calc_dist = calc_pos - axis_intercept;

        while (true) {
            const prior_t: f64 = if (t - step > min_t) t - step else min_t;
            const less_pt = _.pointAtT(prior_t);
            if (approximatelyEqualHalf(less_pt.x, cubic_at_t.x)
                && approximatelyEqualHalf(less_pt.y, cubic_at_t.y))
            {
                return -1.0;
            }

            const less_dist = less_pt.axisCoord(x_axis) - axis_intercept;
            const last_step = step;
            step /= 2.0;
            const ok_less: bool = if (calc_dist > 0.0)
                calc_dist > less_dist
            else
                calc_dist < less_dist;

            if (ok_less) {
                t = prior_t;
            } else {
                const next_t = t + last_step;
                if (next_t > max_t) {
                    return -1.0;
                }
                const more_pt = _.pointAtT(next_t);
                if (approximatelyEqualHalf(more_pt.x, cubic_at_t.x)
                    && approximatelyEqualHalf(more_pt.y, cubic_at_t.y))
                {
                    return -1.0;
                }

                const more_dist = more_pt.axisCoord(x_axis) - axis_intercept;
                const ok_more: bool = if (calc_dist > 0.0)
                    calc_dist <= more_dist
                else
                    calc_dist >= more_dist;
                if (ok_more) {
                    continue;
                }
                t = next_t;
            }

            cubic_at_t = _.pointAtT(t);
            calc_pos = cubic_at_t.axisCoord(x_axis);
            calc_dist = calc_pos - axis_intercept;
            if (approximatelyEqual(calc_pos, axis_intercept)) {
                break;
            }
        }
        return t;
    }

    pub fn chopAt(t: f64): Cubic64Pair {
        let dst: [7]Point64 = [
            Point64.zero(), Point64.zero(), Point64.zero(), Point64.zero(),
            Point64.zero(), Point64.zero(), Point64.zero(),
        ];
        if (t == 0.5) {
            dst[0] = _.points[0];
            dst[1].x = (_.points[0].x + _.points[1].x) / 2.0;
            dst[1].y = (_.points[0].y + _.points[1].y) / 2.0;
            dst[2].x = (_.points[0].x + 2.0 * _.points[1].x + _.points[2].x) / 4.0;
            dst[2].y = (_.points[0].y + 2.0 * _.points[1].y + _.points[2].y) / 4.0;
            dst[3].x = (_.points[0].x + 3.0 * (_.points[1].x + _.points[2].x) + _.points[3].x) / 8.0;
            dst[3].y = (_.points[0].y + 3.0 * (_.points[1].y + _.points[2].y) + _.points[3].y) / 8.0;
            dst[4].x = (_.points[1].x + 2.0 * _.points[2].x + _.points[3].x) / 4.0;
            dst[4].y = (_.points[1].y + 2.0 * _.points[2].y + _.points[3].y) / 4.0;
            dst[5].x = (_.points[2].x + _.points[3].x) / 2.0;
            dst[5].y = (_.points[2].y + _.points[3].y) / 2.0;
            dst[6] = _.points[3];
            return Cubic64Pair { points: dst };
        } else {
            interpCubicCoordsX(&_.points, t, &dst);
            interpCubicCoordsY(&_.points, t, &dst);
            return Cubic64Pair { points: dst };
        }
    }
}

pub fn coefficients(src: []const f64): CubicCoeffs {
    let a = src[6];
    let b = src[4] * 3.0;
    let c = src[2] * 3.0;
    const d = src[0];
    a -= d - c + b;
    b += 3.0 * d - 2.0 * c;
    c -= 3.0 * d;
    return CubicCoeffs { a: a, b: b, c: c, d: d };
}

pub fn rootsValidT(a: f64, b: f64, c: f64, d: f64, t: *[3]f64): usize {
    let s: [3]f64 = [0.0, 0.0, 0.0];
    const real_roots = rootsReal(a, b, c, d, &s);
    let found_roots = quad64.pushValidTs(s[0..3], real_roots, t[0..3]);

    let index: usize = 0;
    while (index < real_roots) {
        const t_value = s[index];
        if (!approximatelyOneOrLess(t_value) && between64(t_value, 1.0, 1.00005)) {
            let dup = false;
            let idx2: usize = 0;
            while (idx2 < found_roots) {
                if (approximatelyEqual(t[idx2], 1.0)) {
                    dup = true;
                    break;
                }
                idx2 += 1;
            }
            if (!dup && found_roots < 3) {
                t[found_roots] = 1.0;
                found_roots += 1;
            }
        } else if (!approximatelyZeroOrMore(t_value) && between64(t_value, -0.00005, 0.0)) {
            let dup = false;
            let idx2: usize = 0;
            while (idx2 < found_roots) {
                if (approximatelyEqual(t[idx2], 0.0)) {
                    dup = true;
                    break;
                }
                idx2 += 1;
            }
            if (!dup && found_roots < 3) {
                t[found_roots] = 0.0;
                found_roots += 1;
            }
        }
        index += 1;
    }

    return found_roots;
}

fn rootsReal(a_in: f64, b_in: f64, c_in: f64, d: f64, s: *[3]f64): usize {
    if (approximatelyZero(a_in)
        && approximatelyZeroWhenComparedTo(a_in, b_in)
        && approximatelyZeroWhenComparedTo(a_in, c_in)
        && approximatelyZeroWhenComparedTo(a_in, d))
    {
        return quad64.rootsReal(b_in, c_in, d, s);
    }

    if (approximatelyZeroWhenComparedTo(d, a_in)
        && approximatelyZeroWhenComparedTo(d, b_in)
        && approximatelyZeroWhenComparedTo(d, c_in))
    {
        let num = quad64.rootsReal(a_in, b_in, c_in, s);
        let i: usize = 0;
        while (i < num) {
            if (approximatelyZero(s[i])) return num;
            i += 1;
        }
        s[num] = 0.0;
        return num + 1;
    }

    if (approximatelyZero(a_in + b_in + c_in + d)) {
        let num = quad64.rootsReal(a_in, a_in + b_in, -d, s);
        let i: usize = 0;
        while (i < num) {
            if (almostDequalUlps64(s[i], 1.0)) return num;
            i += 1;
        }
        s[num] = 1.0;
        return num + 1;
    }

    const inv_a = 1.0 / a_in;
    const a = b_in * inv_a;
    const b = c_in * inv_a;
    const c = d * inv_a;

    const a2 = a * a;
    const q = (a2 - b * 3.0) / 9.0;
    const r = (2.0 * a2 * a - 9.0 * a * b + 27.0 * c) / 54.0;
    const r2 = r * r;
    const q3 = q * q * q;
    const r2_minus_q3 = r2 - q3;
    const adiv3 = a / 3.0;
    let offset: usize = 0;

    if (r2_minus_q3 < 0.0) {
        const theta = std.math.acos(bound64(r / @sqrt(q3), -1.0, 1.0));
        const neg2_root_q = -2.0 * @sqrt(q);

        let rr = neg2_root_q * @cos(theta / 3.0) - adiv3;
        s[offset] = rr;
        offset += 1;

        rr = neg2_root_q * @cos((theta + 2.0 * PI) / 3.0) - adiv3;
        if (!almostDequalUlps64(s[0], rr)) {
            s[offset] = rr;
            offset += 1;
        }

        rr = neg2_root_q * @cos((theta - 2.0 * PI) / 3.0) - adiv3;
        if (!almostDequalUlps64(s[0], rr) && (offset == 1 || !almostDequalUlps64(s[1], rr))) {
            s[offset] = rr;
            offset += 1;
        }
    } else {
        const sqrt_r2_minus_q3 = @sqrt(r2_minus_q3);
        let aa = @abs(r) + sqrt_r2_minus_q3;
        aa = cubeRoot(aa);
        if (r > 0.0) aa = -aa;
        if (aa != 0.0) aa += q / aa;

        let rr2 = aa - adiv3;
        s[offset] = rr2;
        offset += 1;
        if (almostDequalUlps64(rr2, q3)) {
            rr2 = -aa / 2.0 - adiv3;
            if (!almostDequalUlps64(s[0], rr2)) {
                s[offset] = rr2;
                offset += 1;
            }
        }
    }

    return offset;
}

pub fn findExtrema(src: []const f64, t_values: []f64): usize {
    const a = src[0];
    const b = src[2];
    const c = src[4];
    const d = src[6];
    const a2 = d - a + 3.0 * (b - c);
    const b2 = 2.0 * (a - b - b + c);
    const c2 = b - a;
    return quad64.rootsValidT(a2, b2, c2, t_values);
}

fn sortF64Slice(slice: []f64) {
    let i: usize = 1;
    while (i < slice.len) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1] > key) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
        i += 1;
    }
}

fn interpCubicCoordsX(src: *const [4]Point64, t: f64, dst: *[7]Point64) {
    const ab = interp64(src[0].x, src[1].x, t);
    const bc = interp64(src[1].x, src[2].x, t);
    const cd = interp64(src[2].x, src[3].x, t);
    const abc = interp64(ab, bc, t);
    const bcd = interp64(bc, cd, t);
    const abcd = interp64(abc, bcd, t);

    dst[0].x = src[0].x;
    dst[1].x = ab;
    dst[2].x = abc;
    dst[3].x = abcd;
    dst[4].x = bcd;
    dst[5].x = cd;
    dst[6].x = src[3].x;
}

fn interpCubicCoordsY(src: *const [4]Point64, t: f64, dst: *[7]Point64) {
    const ab = interp64(src[0].y, src[1].y, t);
    const bc = interp64(src[1].y, src[2].y, t);
    const cd = interp64(src[2].y, src[3].y, t);
    const abc = interp64(ab, bc, t);
    const bcd = interp64(bc, cd, t);
    const abcd = interp64(abc, bcd, t);

    dst[0].y = src[0].y;
    dst[1].y = ab;
    dst[2].y = abc;
    dst[3].y = abcd;
    dst[4].y = bcd;
    dst[5].y = cd;
    dst[6].y = src[3].y;
}

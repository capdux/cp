// Ported 1:1 from tiny-skia@0.12.0 `src/path64/line_cubic_intersections.rs`
// Copyright 2012 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import * as cubic64 from "./cubic64.cp";
import { Cubic64 } from "./cubic64.cp";
import { SearchAxis } from "./point64.cp";
import { approximatelyEqual } from "./scalar64.cp";

pub fn horizontalIntersect(cubic: Cubic64, axis_intercept: f64, roots: *[3]f64): usize {
    const sl = cubic.asF64Slice();
    const coeffs = cubic64.coefficients(sl[1..8]);
    let count = cubic64.rootsValidT(coeffs.a, coeffs.b, coeffs.c, coeffs.d - axis_intercept, roots);
    let index: usize = 0;
    while (index < count) {
        const calc_pt = cubic.pointAtT(roots[index]);
        if (!approximatelyEqual(calc_pt.y, axis_intercept)) {
            let extreme_ts: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            const extrema = cubic64.findExtrema(sl[1..8], extreme_ts[0..6]);
            count = cubic.searchRoots(extrema, axis_intercept, SearchAxis.Y, &extreme_ts, roots[0..3]);
            break;
        }
        index += 1;
    }
    return count;
}

pub fn verticalIntersect(cubic: Cubic64, axis_intercept: f64, roots: *[3]f64): usize {
    const sl = cubic.asF64Slice();
    const coeffs = cubic64.coefficients(sl[0..8]);
    let count = cubic64.rootsValidT(coeffs.a, coeffs.b, coeffs.c, coeffs.d - axis_intercept, roots);
    let index: usize = 0;
    while (index < count) {
        const calc_pt = cubic.pointAtT(roots[index]);
        if (!approximatelyEqual(calc_pt.x, axis_intercept)) {
            let extreme_ts: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            const extrema = cubic64.findExtrema(sl[0..8], extreme_ts[0..6]);
            count = cubic.searchRoots(extrema, axis_intercept, SearchAxis.X, &extreme_ts, roots[0..3]);
            break;
        }
        index += 1;
    }
    return count;
}

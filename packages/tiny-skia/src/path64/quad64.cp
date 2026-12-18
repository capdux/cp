// Ported 1:1 from tiny-skia@0.12.0 `src/path64/quad64.rs`
// Copyright 2012 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import {
    almostDequalUlps64,
    approximatelyEqual,
    approximatelyOneOrLess,
    approximatelyZero,
    approximatelyZeroInverse,
    approximatelyZeroOrMore,
    bound64,
} from "./scalar64.cp";

pub fn pushValidTs(s: []const f64, real_roots: usize, t: []f64): usize {
    let found_roots: usize = 0;
    let index: usize = 0;
    while (index < real_roots) {
        let t_value = s[index];
        if (approximatelyZeroOrMore(t_value) && approximatelyOneOrLess(t_value)) {
            t_value = bound64(t_value, 0.0, 1.0);
            let dup = false;
            let idx2: usize = 0;
            while (idx2 < found_roots) {
                if (approximatelyEqual(t[idx2], t_value)) {
                    dup = true;
                    break;
                }
                idx2 += 1;
            }
            if (!dup) {
                t[found_roots] = t_value;
                found_roots += 1;
            }
        }
        index += 1;
    }
    return found_roots;
}

pub fn rootsValidT(a: f64, b: f64, c: f64, t: []f64): usize {
    let s: [3]f64 = [0.0, 0.0, 0.0];
    const real_roots = rootsReal(a, b, c, &s);
    return pushValidTs(s[0..3], real_roots, t);
}

pub fn rootsReal(a: f64, b: f64, c: f64, s: *[3]f64): usize {
    if (a == 0.0) {
        return handleZero(b, c, s);
    }

    const p = b / (2.0 * a);
    const q = c / a;
    if (approximatelyZero(a) && (approximatelyZeroInverse(p) || approximatelyZeroInverse(q))) {
        return handleZero(b, c, s);
    }

    const p2 = p * p;
    if (!almostDequalUlps64(p2, q) && p2 < q) {
        return 0;
    }

    let sqrt_d: f64 = 0.0;
    if (p2 > q) {
        sqrt_d = @sqrt(p2 - q);
    }

    s[0] = sqrt_d - p;
    s[1] = -sqrt_d - p;
    return 1 + (if (!almostDequalUlps64(s[0], s[1])) @as(usize, 1) else @as(usize, 0));
}

fn handleZero(b: f64, c: f64, s: *[3]f64): usize {
    if (approximatelyZero(b)) {
        s[0] = 0.0;
        return if (c == 0.0) 1 else 0;
    } else {
        s[0] = -c / b;
        return 1;
    }
}

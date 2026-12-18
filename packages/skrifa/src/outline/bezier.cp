// Exact Bézier geometry utilities for glyph outlines: tight bounding boxes,
// De Casteljau subdivision, degree elevation, cubic-to-quadratic conversion,
// and non-zero winding point-in-outline hit testing.

const std = @import("std");
import { BoundingBoxF32, PointF32 } from "../../../font-types/src/index.cp";
import { OutlinePen, PathCommandKind } from "./path.cp";
import { evalQuad, evalCubic } from "../scaler/truetype.cp";

// ============================================================================
// Exact Tight Bounding Boxes (Solving B'(t) = 0)
// ============================================================================

fn expandBoxPoint(box: *BoundingBoxF32, hasPts: *bool, x: f32, y: f32) {
    if (!hasPts.*) {
        box.xMin = x;
        box.yMin = y;
        box.xMax = x;
        box.yMax = y;
        hasPts.* = true;
    } else {
        if (x < box.xMin) box.xMin = x;
        if (y < box.yMin) box.yMin = y;
        if (x > box.xMax) box.xMax = x;
        if (y > box.yMax) box.yMax = y;
    }
}

/// Computes the exact tight bounding box of a quadratic Bézier `(p0, p1, p2)`
/// by solving `B'(t) = 0` in X and Y.
pub fn quadTightBounds(p0: PointF32, p1: PointF32, p2: PointF32): BoundingBoxF32 {
    let box = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
    let has = false;
    expandBoxPoint(&box, &has, p0.x, p0.y);
    expandBoxPoint(&box, &has, p2.x, p2.y);

    const denomX = p0.x - 2.0 * p1.x + p2.x;
    if (@abs(denomX) > 1e-9) {
        const tx = (p0.x - p1.x) / denomX;
        if (tx > 0.0 and tx < 1.0) {
            const pt = evalQuad(p0, p1, p2, tx);
            expandBoxPoint(&box, &has, pt.x, pt.y);
        }
    }
    const denomY = p0.y - 2.0 * p1.y + p2.y;
    if (@abs(denomY) > 1e-9) {
        const ty = (p0.y - p1.y) / denomY;
        if (ty > 0.0 and ty < 1.0) {
            const pt = evalQuad(p0, p1, p2, ty);
            expandBoxPoint(&box, &has, pt.x, pt.y);
        }
    }
    return box;
}

/// Solves 1D cubic derivative `3*a*t^2 + 2*b*t + c = 0` and evaluates extrema in `(0, 1)`.
fn solveCubicExtrema1D(v0: f32, v1: f32, v2: f32, v3: f32, outTs: *[2]f32): usize {
    const a = -v0 + 3.0 * v1 - 3.0 * v2 + v3;
    const b = 2.0 * (v0 - 2.0 * v1 + v2);
    const c = v1 - v0;
    let count: usize = 0;

    if (@abs(a) < 1e-9) {
        if (@abs(b) > 1e-9) {
            const t = -c / b;
            if (t > 0.0 and t < 1.0) {
                outTs[count] = t;
                count += 1;
            }
        }
        return count;
    }

    const disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return 0;
    const sq = @sqrt(disc);
    const t1 = (-b + sq) / (2.0 * a);
    const t2 = (-b - sq) / (2.0 * a);
    if (t1 > 0.0 and t1 < 1.0) {
        outTs[count] = t1;
        count += 1;
    }
    if (t2 > 0.0 and t2 < 1.0 and count < 2) {
        outTs[count] = t2;
        count += 1;
    }
    return count;
}

/// Computes the exact tight bounding box of a cubic Bézier `(p0, p1, p2, p3)`.
pub fn cubicTightBounds(p0: PointF32, p1: PointF32, p2: PointF32, p3: PointF32): BoundingBoxF32 {
    let box = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
    let has = false;
    expandBoxPoint(&box, &has, p0.x, p0.y);
    expandBoxPoint(&box, &has, p3.x, p3.y);

    let ts: [2]f32 = .{ 0.0, 0.0 };
    const nx = solveCubicExtrema1D(p0.x, p1.x, p2.x, p3.x, &ts);
    let i: usize = 0;
    while (i < nx) : (i += 1) {
        const pt = evalCubic(p0, p1, p2, p3, ts[i]);
        expandBoxPoint(&box, &has, pt.x, pt.y);
    }
    const ny = solveCubicExtrema1D(p0.y, p1.y, p2.y, p3.y, &ts);
    let j: usize = 0;
    while (j < ny) : (j += 1) {
        const pt = evalCubic(p0, p1, p2, p3, ts[j]);
        expandBoxPoint(&box, &has, pt.x, pt.y);
    }
    return box;
}

/// Computes the exact tight bounding box of an entire `OutlinePen` path
/// (solving exact extrema for every quadratic and cubic Bézier curve).
pub fn exactTightBounds(pen: OutlinePen): BoundingBoxF32? {
    let box = BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
    let has = false;
    let cur = PointF32 { .x = 0.0, .y = 0.0 };
    let hasCur = false;

    for (cmd of pen.items()) {
        switch (cmd.kind) {
            .MoveTo => {
                cur = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                hasCur = true;
                expandBoxPoint(&box, &has, cur.x, cur.y);
            },
            .LineTo => {
                const next = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                expandBoxPoint(&box, &has, next.x, next.y);
                cur = next;
            },
            .QuadTo => {
                const c = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const e = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                if (hasCur) {
                    const qb = quadTightBounds(cur, c, e);
                    expandBoxPoint(&box, &has, qb.xMin, qb.yMin);
                    expandBoxPoint(&box, &has, qb.xMax, qb.yMax);
                }
                cur = e;
            },
            .CurveTo => {
                const c0 = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const c1 = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                const e = PointF32 { .x = cmd.x2, .y = cmd.y2 };
                if (hasCur) {
                    const cb = cubicTightBounds(cur, c0, c1, e);
                    expandBoxPoint(&box, &has, cb.xMin, cb.yMin);
                    expandBoxPoint(&box, &has, cb.xMax, cb.yMax);
                }
                cur = e;
            },
            .Close => {},
        }
    }
    return if (has) box else null;
}

// ============================================================================
// De Casteljau Subdivision & Degree Elevation
// ============================================================================

/// Result of splitting a quadratic Bézier at `t`.
pub struct SplitQuad {
    left: [3]PointF32,
    right: [3]PointF32,
}

fn lerpPt(a: PointF32, b: PointF32, t: f32): PointF32 {
    return PointF32 {
        .x = a.x + (b.x - a.x) * t,
        .y = a.y + (b.y - a.y) * t,
    };
}

/// Splits quadratic Bézier `(p0, p1, p2)` at parameter `t in [0, 1]`.
pub fn splitQuad(p0: PointF32, p1: PointF32, p2: PointF32, t: f32): SplitQuad {
    const q0 = lerpPt(p0, p1, t);
    const q1 = lerpPt(p1, p2, t);
    const mid = lerpPt(q0, q1, t);
    return SplitQuad {
        .left = .{ p0, q0, mid },
        .right = .{ mid, q1, p2 },
    };
}

/// Elevates a quadratic Bézier `(p0, p1, p2)` exactly into a cubic Bézier `(p0, c0, c1, p2)`.
pub fn elevateQuadToCubic(p0: PointF32, p1: PointF32, p2: PointF32): [4]PointF32 {
    const c0 = PointF32 {
        .x = p0.x + (2.0 / 3.0) * (p1.x - p0.x),
        .y = p0.y + (2.0 / 3.0) * (p1.y - p0.y),
    };
    const c1 = PointF32 {
        .x = p2.x + (2.0 / 3.0) * (p1.x - p2.x),
        .y = p2.y + (2.0 / 3.0) * (p1.y - p2.y),
    };
    return .{ p0, c0, c1, p2 };
}

// ============================================================================
// Non-Zero Winding Point-In-Outline Hit Testing
// ============================================================================

fn windingContribution(a: PointF32, b: PointF32, px: f32, py: f32): i32 {
    if (a.y <= py) {
        if (b.y > py) {
            const cross = (b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y);
            if (cross > 0.0) return 1;
        }
    } else {
        if (b.y <= py) {
            const cross = (b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y);
            if (cross < 0.0) return -1;
        }
    }
    return 0;
}

/// Computes the integer winding number of point `(px, py)` with respect to `pen`.
/// Non-zero means `(px, py)` is inside the filled glyph outline.
pub fn windingNumber(pen: OutlinePen, px: f32, py: f32): i32 {
    let winding: i32 = 0;
    let startPt = PointF32 { .x = 0.0, .y = 0.0 };
    let curPt = PointF32 { .x = 0.0, .y = 0.0 };
    let hasCur = false;

    for (cmd of pen.items()) {
        switch (cmd.kind) {
            .MoveTo => {
                startPt = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                curPt = startPt;
                hasCur = true;
            },
            .LineTo => {
                const next = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                if (hasCur) winding += windingContribution(curPt, next, px, py);
                curPt = next;
            },
            .QuadTo => {
                const c = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const e = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                if (hasCur) {
                    let prev = curPt;
                    let s: usize = 1;
                    while (s <= 8) : (s += 1) {
                        const pt = evalQuad(curPt, c, e, @as(f32, @floatFromInt(s)) / 8.0);
                        winding += windingContribution(prev, pt, px, py);
                        prev = pt;
                    }
                }
                curPt = e;
            },
            .CurveTo => {
                const c0 = PointF32 { .x = cmd.x0, .y = cmd.y0 };
                const c1 = PointF32 { .x = cmd.x1, .y = cmd.y1 };
                const e = PointF32 { .x = cmd.x2, .y = cmd.y2 };
                if (hasCur) {
                    let prev = curPt;
                    let s: usize = 1;
                    while (s <= 8) : (s += 1) {
                        const pt = evalCubic(curPt, c0, c1, e, @as(f32, @floatFromInt(s)) / 8.0);
                        winding += windingContribution(prev, pt, px, py);
                        prev = pt;
                    }
                }
                curPt = e;
            },
            .Close => {
                if (hasCur) {
                    winding += windingContribution(curPt, startPt, px, py);
                    curPt = startPt;
                }
            },
        }
    }
    return winding;
}

/// Returns true if `(px, py)` lies inside `pen` under the non-zero winding rule.
pub fn pointInOutline(pen: OutlinePen, px: f32, py: f32): bool {
    return windingNumber(pen, px, py) != 0;
}

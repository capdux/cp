// Vector, BezierCurve, Path, BoxSizing & BoundCurves (port of render/vector.ts, bezier-curve.ts, path.ts, box-sizing.ts, bound-curves.ts)
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Bounds } from "../css/layout/bounds.cp";
import { CSSParsedDeclaration } from "../css/declaration.cp";
import { getAbsoluteValue, getAbsoluteValueForTuple } from "../css/types/length.cp";

pub const KAPPA: f64 = 4.0 * ((1.4142135623730951 - 1.0) / 3.0);

pub struct Vector {
    pub x: f64,
    pub y: f64,

    pub static fn init(x: f64, y: f64): Vector {
        return Vector { x: x, y: y };
    }

    pub fn add(delta_x: f64, delta_y: f64): Vector {
        return Vector { x: _.x + delta_x, y: _.y + delta_y };
    }

    pub fn lerp(other: Vector, t: f64): Vector {
        return Vector {
            x: _.x + (other.x - _.x) * t,
            y: _.y + (other.y - _.y) * t,
        };
    }

    pub fn eql(other: Vector): bool {
        return _.x == other.x && _.y == other.y;
    }
}

pub struct BezierCurve {
    pub start: Vector,
    pub start_control: Vector,
    pub end_control: Vector,
    pub end: Vector,

    pub static fn init(start: Vector, start_control: Vector, end_control: Vector, end: Vector): BezierCurve {
        return BezierCurve {
            start: start,
            start_control: start_control,
            end_control: end_control,
            end: end,
        };
    }

    pub fn subdivide(t: f64, first_half: bool): BezierCurve {
        const ab = _.start.lerp(_.start_control, t);
        const bc = _.start_control.lerp(_.end_control, t);
        const cd = _.end_control.lerp(_.end, t);
        const abbc = ab.lerp(bc, t);
        const bccd = bc.lerp(cd, t);
        const dest = abbc.lerp(bccd, t);
        if (first_half) {
            return BezierCurve.init(_.start, ab, abbc, dest);
        }
        return BezierCurve.init(dest, bccd, cd, _.end);
    }

    pub fn add(delta_x: f64, delta_y: f64): BezierCurve {
        return BezierCurve.init(
            _.start.add(delta_x, delta_y),
            _.start_control.add(delta_x, delta_y),
            _.end_control.add(delta_x, delta_y),
            _.end.add(delta_x, delta_y),
        );
    }

    pub fn reverse(): BezierCurve {
        return BezierCurve.init(_.end, _.end_control, _.start_control, _.start);
    }

    pub fn eval(t: f64): Vector {
        const u = 1.0 - t;
        const tt = t * t;
        const uu = u * u;
        const uuu = uu * u;
        const ttt = tt * t;
        const x = uuu * _.start.x + 3.0 * uu * t * _.start_control.x + 3.0 * u * tt * _.end_control.x + ttt * _.end.x;
        const y = uuu * _.start.y + 3.0 * uu * t * _.start_control.y + 3.0 * u * tt * _.end_control.y + ttt * _.end.y;
        return Vector.init(x, y);
    }

    pub fn eql(other: BezierCurve): bool {
        return _.start.eql(other.start) &&
            _.start_control.eql(other.start_control) &&
            _.end_control.eql(other.end_control) &&
            _.end.eql(other.end);
    }
}

pub enum PathType {
    Vector,
    BezierCurve,
}

pub struct PathSegment {
    pub kind: PathType,
    pub vec: Vector = Vector.init(0.0, 0.0),
    pub curve: BezierCurve = BezierCurve.init(Vector.init(0.0, 0.0), Vector.init(0.0, 0.0), Vector.init(0.0, 0.0), Vector.init(0.0, 0.0)),

    pub static fn fromVector(v: Vector): PathSegment {
        return PathSegment { kind: PathType.Vector, vec: v };
    }

    pub static fn fromCurve(c: BezierCurve): PathSegment {
        return PathSegment { kind: PathType.BezierCurve, curve: c };
    }

    pub fn add(dx: f64, dy: f64): PathSegment {
        if (_.kind == PathType.Vector) {
            return PathSegment.fromVector(_.vec.add(dx, dy));
        }
        return PathSegment.fromCurve(_.curve.add(dx, dy));
    }

    pub fn reverse(): PathSegment {
        if (_.kind == PathType.Vector) return _;
        return PathSegment.fromCurve(_.curve.reverse());
    }

    pub fn eql(other: PathSegment): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == PathType.Vector) return _.vec.eql(other.vec);
        return _.curve.eql(other.curve);
    }
}

pub struct QuadPath {
    pub segments: [4]PathSegment,
}

pub fn equalQuadPath(a: QuadPath, b: QuadPath): bool {
    return a.segments[0].eql(b.segments[0]) &&
        a.segments[1].eql(b.segments[1]) &&
        a.segments[2].eql(b.segments[2]) &&
        a.segments[3].eql(b.segments[3]);
}

pub fn transformPath(alloc: std.mem.Allocator, path: []const PathSegment, delta_x: f64, delta_y: f64, delta_w: f64, delta_h: f64): !ManagedVec<PathSegment> {
    let out = ManagedVec<PathSegment>.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < path.len) {
        const seg = path[i];
        const shifted = switch (i) {
            0 => seg.add(delta_x, delta_y),
            1 => seg.add(delta_x + delta_w, delta_y),
            2 => seg.add(delta_x + delta_w, delta_y + delta_h),
            3 => seg.add(delta_x, delta_y + delta_h),
            else => seg,
        };
        try out.push(shifted);
        i += 1;
    }
    return out;
}

// --- Box Sizing (port of render/box-sizing.ts) ---
pub fn calculateBorderBox(bounds: Bounds): Bounds {
    return bounds;
}

pub fn calculatePaddingBox(bounds: Bounds, styles: *const CSSParsedDeclaration): Bounds {
    return bounds.add(
        styles.border_left_width,
        styles.border_top_width,
        -(styles.border_right_width + styles.border_left_width),
        -(styles.border_top_width + styles.border_bottom_width),
    );
}

pub fn calculateContentBox(bounds: Bounds, styles: *const CSSParsedDeclaration): Bounds {
    const pt = getAbsoluteValue(styles.padding_top, bounds.width);
    const pr = getAbsoluteValue(styles.padding_right, bounds.width);
    const pb = getAbsoluteValue(styles.padding_bottom, bounds.width);
    const pl = getAbsoluteValue(styles.padding_left, bounds.width);
    return bounds.add(
        pl + styles.border_left_width,
        pt + styles.border_top_width,
        -(styles.border_right_width + styles.border_left_width + pl + pr),
        -(styles.border_top_width + styles.border_bottom_width + pt + pb),
    );
}

// --- Bound Curves (port of render/bound-curves.ts) ---
pub enum Corner {
    TopLeft,
    TopRight,
    BottomRight,
    BottomLeft,
}

pub fn getCurvePoints(x: f64, y: f64, r1: f64, r2: f64, position: Corner): PathSegment {
    const kappa_x = r1 * KAPPA;
    const kappa_y = r2 * KAPPA;
    return switch (position) {
        Corner.TopLeft => PathSegment.fromCurve(BezierCurve.init(
            Vector.init(x, y + r2),
            Vector.init(x, y + r2 - kappa_y),
            Vector.init(x + r1 - kappa_x, y),
            Vector.init(x + r1, y),
        )),
        Corner.TopRight => PathSegment.fromCurve(BezierCurve.init(
            Vector.init(x, y),
            Vector.init(x + kappa_x, y),
            Vector.init(x + r1, y + r2 - kappa_y),
            Vector.init(x + r1, y + r2),
        )),
        Corner.BottomRight => PathSegment.fromCurve(BezierCurve.init(
            Vector.init(x + r1, y),
            Vector.init(x + r1, y + kappa_y),
            Vector.init(x + kappa_x, y + r2),
            Vector.init(x, y + r2),
        )),
        Corner.BottomLeft => PathSegment.fromCurve(BezierCurve.init(
            Vector.init(x + r1, y + r2),
            Vector.init(x + r1 - kappa_x, y + r2),
            Vector.init(x, y + kappa_y),
            Vector.init(x, y),
        )),
    };
}

pub struct BoundCurves {
    pub top_left_border_double_outer_box: PathSegment,
    pub top_right_border_double_outer_box: PathSegment,
    pub bottom_right_border_double_outer_box: PathSegment,
    pub bottom_left_border_double_outer_box: PathSegment,
    pub top_left_border_double_inner_box: PathSegment,
    pub top_right_border_double_inner_box: PathSegment,
    pub bottom_right_border_double_inner_box: PathSegment,
    pub bottom_left_border_double_inner_box: PathSegment,
    pub top_left_border_stroke: PathSegment,
    pub top_right_border_stroke: PathSegment,
    pub bottom_right_border_stroke: PathSegment,
    pub bottom_left_border_stroke: PathSegment,
    pub top_left_border_box: PathSegment,
    pub top_right_border_box: PathSegment,
    pub bottom_right_border_box: PathSegment,
    pub bottom_left_border_box: PathSegment,
    pub top_left_padding_box: PathSegment,
    pub top_right_padding_box: PathSegment,
    pub bottom_right_padding_box: PathSegment,
    pub bottom_left_padding_box: PathSegment,
    pub top_left_content_box: PathSegment,
    pub top_right_content_box: PathSegment,
    pub bottom_right_content_box: PathSegment,
    pub bottom_left_content_box: PathSegment,

    pub static fn init(bounds: Bounds, styles: *const CSSParsedDeclaration): BoundCurves {
        const tl = getAbsoluteValueForTuple(styles.border_top_left_radius, bounds.width, bounds.height);
        const tr = getAbsoluteValueForTuple(styles.border_top_right_radius, bounds.width, bounds.height);
        const br = getAbsoluteValueForTuple(styles.border_bottom_right_radius, bounds.width, bounds.height);
        const bl = getAbsoluteValueForTuple(styles.border_bottom_left_radius, bounds.width, bounds.height);

        let tlh = tl[0];
        let tlv = tl[1];
        let trh = tr[0];
        let trv = tr[1];
        let brh = br[0];
        let brv = br[1];
        let blh = bl[0];
        let blv = bl[1];

        let max_factor: f64 = 0.0;
        if (bounds.width > 0.0) {
            const f1 = (tlh + trh) / bounds.width;
            const f2 = (blh + brh) / bounds.width;
            if (f1 > max_factor) max_factor = f1;
            if (f2 > max_factor) max_factor = f2;
        }
        if (bounds.height > 0.0) {
            const f3 = (tlv + blv) / bounds.height;
            const f4 = (trv + brv) / bounds.height;
            if (f3 > max_factor) max_factor = f3;
            if (f4 > max_factor) max_factor = f4;
        }
        if (max_factor > 1.0) {
            tlh /= max_factor;
            tlv /= max_factor;
            trh /= max_factor;
            trv /= max_factor;
            brh /= max_factor;
            brv /= max_factor;
            blh /= max_factor;
            blv /= max_factor;
        }

        const top_w = bounds.width - trh;
        const right_h = bounds.height - brv;
        const bottom_w = bounds.width - brh;
        const left_h = bounds.height - blv;

        const btw = styles.border_top_width;
        const brw = styles.border_right_width;
        const bbw = styles.border_bottom_width;
        const blw = styles.border_left_width;

        const pt = getAbsoluteValue(styles.padding_top, bounds.width);
        const pr = getAbsoluteValue(styles.padding_right, bounds.width);
        const pb = getAbsoluteValue(styles.padding_bottom, bounds.width);
        const pl = getAbsoluteValue(styles.padding_left, bounds.width);

        return BoundCurves {
            top_left_border_double_outer_box: makeCorner(bounds.left + blw / 3.0, bounds.top + btw / 3.0, max0(tlh - blw / 3.0), max0(tlv - btw / 3.0), tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_border_double_outer_box: makeCorner(bounds.left + top_w, bounds.top + btw / 3.0, max0(trh - brw / 3.0), max0(trv - btw / 3.0), trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_border_double_outer_box: makeCorner(bounds.left + bottom_w, bounds.top + right_h, max0(brh - brw / 3.0), max0(brv - bbw / 3.0), brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_border_double_outer_box: makeCorner(bounds.left + blw / 3.0, bounds.top + left_h, max0(blh - blw / 3.0), max0(blv - bbw / 3.0), blh > 0.0 || blv > 0.0, Corner.BottomLeft),

            top_left_border_double_inner_box: makeCorner(bounds.left + (blw * 2.0) / 3.0, bounds.top + (btw * 2.0) / 3.0, max0(tlh - (blw * 2.0) / 3.0), max0(tlv - (btw * 2.0) / 3.0), tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_border_double_inner_box: makeCorner(bounds.left + top_w, bounds.top + (btw * 2.0) / 3.0, max0(trh - (brw * 2.0) / 3.0), max0(trv - (btw * 2.0) / 3.0), trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_border_double_inner_box: makeCorner(bounds.left + bottom_w, bounds.top + right_h, max0(brh - (brw * 2.0) / 3.0), max0(brv - (bbw * 2.0) / 3.0), brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_border_double_inner_box: makeCorner(bounds.left + (blw * 2.0) / 3.0, bounds.top + left_h, max0(blh - (blw * 2.0) / 3.0), max0(blv - (bbw * 2.0) / 3.0), blh > 0.0 || blv > 0.0, Corner.BottomLeft),

            top_left_border_stroke: makeCorner(bounds.left + blw / 2.0, bounds.top + btw / 2.0, max0(tlh - blw / 2.0), max0(tlv - btw / 2.0), tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_border_stroke: makeCorner(bounds.left + top_w, bounds.top + btw / 2.0, max0(trh - brw / 2.0), max0(trv - btw / 2.0), trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_border_stroke: makeCorner(bounds.left + bottom_w, bounds.top + right_h, max0(brh - brw / 2.0), max0(brv - bbw / 2.0), brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_border_stroke: makeCorner(bounds.left + blw / 2.0, bounds.top + left_h, max0(blh - blw / 2.0), max0(blv - bbw / 2.0), blh > 0.0 || blv > 0.0, Corner.BottomLeft),

            top_left_border_box: makeCorner(bounds.left, bounds.top, tlh, tlv, tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_border_box: makeCorner(bounds.left + top_w, bounds.top, trh, trv, trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_border_box: makeCorner(bounds.left + bottom_w, bounds.top + right_h, brh, brv, brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_border_box: makeCorner(bounds.left, bounds.top + left_h, blh, blv, blh > 0.0 || blv > 0.0, Corner.BottomLeft),

            top_left_padding_box: makeCorner(bounds.left + blw, bounds.top + btw, max0(tlh - blw), max0(tlv - btw), tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_padding_box: makeCorner(bounds.left + minF64(top_w, bounds.width - brw), bounds.top + btw, max0(trh - brw), max0(trv - btw), trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_padding_box: makeCorner(bounds.left + minF64(bottom_w, bounds.width - blw), bounds.top + minF64(right_h, bounds.height - bbw), max0(brh - brw), max0(brv - bbw), brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_padding_box: makeCorner(bounds.left + blw, bounds.top + minF64(left_h, bounds.height - bbw), max0(blh - blw), max0(blv - bbw), blh > 0.0 || blv > 0.0, Corner.BottomLeft),

            top_left_content_box: makeCorner(bounds.left + blw + pl, bounds.top + btw + pt, max0(tlh - (blw + pl)), max0(tlv - (btw + pt)), tlh > 0.0 || tlv > 0.0, Corner.TopLeft),
            top_right_content_box: makeCorner(bounds.left + minF64(top_w, bounds.width - (brw + pr)), bounds.top + btw + pt, max0(trh - (brw + pr)), max0(trv - (btw + pt)), trh > 0.0 || trv > 0.0, Corner.TopRight),
            bottom_right_content_box: makeCorner(bounds.left + minF64(bottom_w, bounds.width - (brw + pr)), bounds.top + minF64(right_h, bounds.height - (bbw + pb)), max0(brh - (brw + pr)), max0(brv - (bbw + pb)), brh > 0.0 || brv > 0.0, Corner.BottomRight),
            bottom_left_content_box: makeCorner(bounds.left + blw + pl, bounds.top + minF64(left_h, bounds.height - (bbw + pb)), max0(blh - (blw + pl)), max0(blv - (bbw + pb)), blh > 0.0 || blv > 0.0, Corner.BottomLeft),
        };
    }
}

fn max0(v: f64): f64 {
    return if (v > 0.0) v else 0.0;
}

fn minF64(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

fn makeCorner(x: f64, y: f64, rx: f64, ry: f64, rounded: bool, corner: Corner): PathSegment {
    if (rounded) {
        return getCurvePoints(x, y, rx, ry, corner);
    }
    return PathSegment.fromVector(Vector.init(x, y));
}

pub fn calculateBorderBoxPath(curves: BoundCurves): QuadPath {
    return QuadPath {
        segments: [
            curves.top_left_border_box,
            curves.top_right_border_box,
            curves.bottom_right_border_box,
            curves.bottom_left_border_box,
        ],
    };
}

pub fn calculatePaddingBoxPath(curves: BoundCurves): QuadPath {
    return QuadPath {
        segments: [
            curves.top_left_padding_box,
            curves.top_right_padding_box,
            curves.bottom_right_padding_box,
            curves.bottom_left_padding_box,
        ],
    };
}

pub fn calculateContentBoxPath(curves: BoundCurves): QuadPath {
    return QuadPath {
        segments: [
            curves.top_left_content_box,
            curves.top_right_content_box,
            curves.bottom_right_content_box,
            curves.bottom_left_content_box,
        ],
    };
}

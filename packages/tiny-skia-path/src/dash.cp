// Ported 1:1 from tiny-skia-path@0.12.0 `src/dash.rs`
const std = @import("std");
import { FiniteF32, NonZeroPositiveF32, NormalizedF32 } from "strict-num";
import { NormalizedF32Exclusive } from "./floating_point.cp";
import { Point } from "./point.cp";
import { Path, PathBuilder, PathSegment, PathSegmentsIter, PathVerb } from "./path.cp";
import {
    chopQuadAt,
    chopCubicAt2,
    evalQuadAt,
    evalQuadTangentAt,
    evalCubicPosAt,
    evalCubicTangentAt,
} from "./path_geometry.cp";
import { half, f32Max, isFinite, invert as scalarInvert } from "./scalar.cp";

const MAX_T_VALUE: u32 = 0x3FFFFFFF;

/// Stroke dashing configuration (`StrokeDash`).
///
/// Guarantees:
/// - Even number of intervals (>= 2), all finite and >= 0
/// - Total interval length is positive and finite
/// - Dash offset is finite and normalized into `[0, interval_len)`
pub struct StrokeDash {
    array_buf: []f32,
    alloc: std.mem.Allocator,
    offset: f32,
    interval_len: NonZeroPositiveF32,
    first_len: f32,
    first_index: usize,

    /// Creates a new `StrokeDash` by copying `dash_array` with `alloc`.
    pub static fn new(alloc: std.mem.Allocator, dash_array: []const f32, dash_offset_in: f32): StrokeDash? {
        const dash_offset_f = FiniteF32.new(dash_offset_in) orelse return null;

        if (dash_array.len < 2 || (dash_array.len % 2) != 0) {
            return null;
        }

        let sum: f32 = 0.0;
        for (i of 0..dash_array.len) {
            if (dash_array[i] < 0.0 || !isFinite(dash_array[i])) {
                return null;
            }
            sum += dash_array[i];
        }

        const interval_len = NonZeroPositiveF32.new(sum) orelse return null;
        const offset = adjustDashOffset(dash_offset_f.get(), interval_len.get());
        const first = findFirstInterval(dash_array, offset);

        const copy = unsafe { alloc.alloc(f32, dash_array.len) } catch return null;
        @memcpy(copy, dash_array);

        return StrokeDash {
            array_buf: copy,
            alloc: alloc,
            offset: offset,
            interval_len: interval_len,
            first_len: first.len,
            first_index: first.index,
        };
    }

    pub fn intervals(): []const f32 {
        return _.array_buf;
    }

    pub fn dashOffset(): f32 {
        return _.offset;
    }

    pub fn intervalLength(): f32 {
        return _.interval_len.get();
    }

    pub fn eql(other: StrokeDash): bool {
        if (_.offset != other.offset || _.interval_len.get() != other.interval_len.get()) {
            return false;
        }
        if (_.array_buf.len != other.array_buf.len) {
            return false;
        }
        for (i of 0.._.array_buf.len) {
            if (_.array_buf[i] != other.array_buf[i]) {
                return false;
            }
        }
        return true;
    }

    pub fn deinit(*_) {
        if (_.array_buf.len > 0) {
            unsafe { _.alloc.free(_.array_buf); }
            _.array_buf = &.{};
        }
    }
}

struct FirstInterval {
    len: f32,
    index: usize,
}

fn adjustDashOffset(offset_in: f32, len: f32): f32 {
    let offset = offset_in;
    if (offset < 0.0) {
        offset = -offset;
        if (offset > len) {
            offset = @mod(offset, len);
        }
        offset = len - offset;
        if (offset == len) {
            offset = 0.0;
        }
        return offset;
    } else if (offset >= len) {
        return @mod(offset, len);
    }
    return offset;
}

fn findFirstInterval(dash_array: []const f32, dash_offset_in: f32): FirstInterval {
    let dash_offset = dash_offset_in;
    for (i of 0..dash_array.len) {
        const gap = dash_array[i];
        if (dash_offset > gap || (dash_offset == gap && gap != 0.0)) {
            dash_offset -= gap;
        } else {
            return FirstInterval { len: gap - dash_offset, index: i };
        }
    }
    return FirstInterval { len: dash_array[0], index: 0 };
}

fn isEven(x: usize): bool {
    return (x % 2) == 0;
}

/// Converts `src` path into a dashed path (`Path::dash`).
///
/// Returns `null` if more than 1,000,000 dashes would be produced or if the
/// resulting path is empty or has invalid bounds.
pub fn dashPath(alloc: std.mem.Allocator, src: Path, dash: StrokeDash, res_scale: f32): Path? {
    let pb = PathBuilder.init(alloc);
    let dash_count: f32 = 0.0;
    let contour_iter = ContourMeasureIter.init(alloc, src, res_scale);

    while (contour_val := contour_iter.next()) {
        let contour = contour_val;
        defer contour.deinit();

        let skip_first_segment = contour.is_closed;
        let added_segment = false;
        const length = contour.length;
        let index = dash.first_index;

        const MAX_DASH_COUNT: f32 = 1000000.0;
        dash_count += length * @as(f32, @floatFromInt(dash.array_buf.len >> 1)) / dash.interval_len.get();
        if (dash_count > MAX_DASH_COUNT) {
            pb.deinit();
            return null;
        }

        let distance: f32 = 0.0;
        let d_len = dash.first_len;

        while (distance < length) {
            added_segment = false;
            if (isEven(index) && !skip_first_segment) {
                added_segment = true;
                contour.pushSegment(distance, distance + d_len, true, &pb);
            }

            distance += d_len;
            skip_first_segment = false;

            index += 1;
            if (index == dash.array_buf.len) {
                index = 0;
            }
            d_len = dash.array_buf[index];
        }

        if (contour.is_closed && isEven(dash.first_index) && dash.first_len >= 0.0) {
            contour.pushSegment(0.0, dash.first_len, !added_segment, &pb);
        }
    }

    return pb.finish();
}

// ============================================================================
// ContourMeasureIter & ContourMeasure
// ============================================================================

enum SegmentType {
    Line,
    Quad,
    Cubic,
}

struct Segment {
    distance: f32,
    point_index: usize,
    t_value: u32,
    kind: SegmentType,

    pub fn scalarT(): f32 {
        const MAX_T_RECIPROCAL: f32 = 1.0 / @as(f32, @floatFromInt(MAX_T_VALUE));
        return @as(f32, @floatFromInt(_.t_value)) * MAX_T_RECIPROCAL;
    }
}

struct SegIndexT {
    index: usize,
    t: NormalizedF32,
}

fn DynList(comptime T: type): type {
    return struct {
        const Self = @This();
        ptr: [*]T,
        len_val: usize,
        cap_val: usize,
        alloc: std.mem.Allocator,

        pub static fn init(alloc: std.mem.Allocator): Self {
            return Self { ptr: undefined, len_val: 0, cap_val: 0, alloc: alloc };
        }

        pub fn push(*_, item: T) {
            if (_.len_val == _.cap_val) {
                const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
                const new_buf = unsafe { _.alloc.alloc(T, new_cap) } catch @panic("tiny-skia-path: OOM");
                if (_.cap_val > 0) {
                    @memcpy(new_buf[0.._.len_val], _.ptr[0.._.len_val]);
                    unsafe { _.alloc.free(_.ptr[0.._.cap_val]); }
                }
                _.ptr = new_buf.ptr;
                _.cap_val = new_cap;
            }
            _.ptr[_.len_val] = item;
            _.len_val += 1;
        }

        pub fn len(): usize { return _.len_val; }
        pub fn isEmpty(): bool { return _.len_val == 0; }

        pub fn slice(): []const T {
            if (_.len_val == 0) { return &.{}; }
            return _.ptr[0.._.len_val];
        }

        pub fn deinit(*_) {
            if (_.cap_val > 0) {
                unsafe { _.alloc.free(_.ptr[0.._.cap_val]); }
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    };
}

struct ContourMeasureIter {
    alloc: std.mem.Allocator,
    iter: PathSegmentsIter,
    tolerance: f32,

    pub static fn init(alloc: std.mem.Allocator, path: Path, res_scale: f32): ContourMeasureIter {
        const CHEAP_DIST_LIMIT: f32 = 0.5;
        return ContourMeasureIter {
            alloc: alloc,
            iter: path.segments(),
            tolerance: CHEAP_DIST_LIMIT * scalarInvert(res_scale),
        };
    }

    pub fn next(*_): ContourMeasure? {
        let contour = ContourMeasure.init(_.alloc);

        let point_index: usize = 0;
        let distance: f32 = 0.0;
        let have_seen_close = false;
        let prev_p = Point.zero();

        while (seg := _.iter.next()) {
            switch (seg) {
                .MoveTo => |p0| {
                    contour.points.push(p0);
                    prev_p = p0;
                },
                .LineTo => |p0| {
                    const prev_d = distance;
                    distance = contour.computeLineSeg(prev_p, p0, distance, point_index);
                    if (distance > prev_d) {
                        contour.points.push(p0);
                        point_index += 1;
                    }
                    prev_p = p0;
                },
                .QuadTo => |q| {
                    const prev_d = distance;
                    distance = contour.computeQuadSegs(
                        prev_p,
                        q.p0,
                        q.p1,
                        distance,
                        0,
                        MAX_T_VALUE,
                        point_index,
                        _.tolerance,
                    );
                    if (distance > prev_d) {
                        contour.points.push(q.p0);
                        contour.points.push(q.p1);
                        point_index += 2;
                    }
                    prev_p = q.p1;
                },
                .CubicTo => |c| {
                    const prev_d = distance;
                    distance = contour.computeCubicSegs(
                        prev_p,
                        c.p0,
                        c.p1,
                        c.p2,
                        distance,
                        0,
                        MAX_T_VALUE,
                        point_index,
                        _.tolerance,
                    );
                    if (distance > prev_d) {
                        contour.points.push(c.p0);
                        contour.points.push(c.p1);
                        contour.points.push(c.p2);
                        point_index += 3;
                    }
                    prev_p = c.p2;
                },
                .Close => {
                    have_seen_close = true;
                },
            }

            if (nv := _.iter.nextVerb()) {
                if (nv == PathVerb.Move) {
                    break;
                }
            }
        }

        if (!isFinite(distance)) {
            contour.deinit();
            return null;
        }

        if (have_seen_close && !contour.points.isEmpty()) {
            const prev_d = distance;
            const pts = contour.points.slice();
            const first_pt = pts[0];
            distance = contour.computeLineSeg(pts[point_index], first_pt, distance, point_index);
            if (distance > prev_d) {
                contour.points.push(first_pt);
            }
        }

        contour.length = distance;
        contour.is_closed = have_seen_close;

        if (contour.points.isEmpty()) {
            contour.deinit();
            return null;
        }
        return contour;
    }
}

struct ContourMeasure {
    segments: DynList(Segment),
    points: DynList(Point),
    length: f32,
    is_closed: bool,

    pub static fn init(alloc: std.mem.Allocator): ContourMeasure {
        return ContourMeasure {
            segments: DynList(Segment).init(alloc),
            points: DynList(Point).init(alloc),
            length: 0.0,
            is_closed: false,
        };
    }

    pub fn deinit(*_) {
        _.segments.deinit();
        _.points.deinit();
    }

    pub fn pushSegment(start_d_in: f32, stop_d_in: f32, start_with_move_to: bool, pb: *PathBuilder) {
        let start_d = if (start_d_in < 0.0) 0.0 else start_d_in;
        let stop_d = if (stop_d_in > _.length) _.length else stop_d_in;

        if (!(start_d <= stop_d)) {
            return;
        }
        if (_.segments.isEmpty()) {
            return;
        }

        const start_info = _.distanceToSegment(start_d) orelse return;
        const seg_index = start_info.index;
        let start_t = start_info.t;
        const segs = _.segments.slice();
        const pts = _.points.slice();
        let seg = segs[seg_index];

        const stop_info = _.distanceToSegment(stop_d) orelse return;
        const stop_seg = segs[stop_info.index];
        const stop_t = stop_info.t;

        let p = Point.zero();
        if (start_with_move_to) {
            computePosTan(pts[seg.point_index..], seg.kind, start_t, &p, null);
            pb.moveTo(p.x, p.y);
        }

        if (seg.point_index == stop_seg.point_index) {
            segmentTo(pts[seg.point_index..], seg.kind, start_t, stop_t, pb);
        } else {
            let new_seg_index = seg_index;
            while (true) {
                segmentTo(pts[seg.point_index..], seg.kind, start_t, NormalizedF32.ONE, pb);

                const old_point_index = seg.point_index;
                while (true) {
                    new_seg_index += 1;
                    if (segs[new_seg_index].point_index != old_point_index) {
                        break;
                    }
                }
                seg = segs[new_seg_index];
                start_t = NormalizedF32.ZERO;

                if (seg.point_index >= stop_seg.point_index) {
                    break;
                }
            }

            segmentTo(pts[seg.point_index..], seg.kind, NormalizedF32.ZERO, stop_t, pb);
        }
    }

    fn distanceToSegment(distance: f32): SegIndexT? {
        const segs = _.segments.slice();
        let idx_signed = findSegment(segs, distance);
        idx_signed ^= idx_signed >> 31;
        const index: usize = @intCast(idx_signed);
        const seg = segs[index];

        let start_t: f32 = 0.0;
        let start_d: f32 = 0.0;
        if (index > 0) {
            start_d = segs[index - 1].distance;
            if (segs[index - 1].point_index == seg.point_index) {
                start_t = segs[index - 1].scalarT();
            }
        }

        const t_raw = start_t + (seg.scalarT() - start_t) * (distance - start_d) / (seg.distance - start_d);
        const t = NormalizedF32.new(t_raw) orelse return null;
        return SegIndexT { index: index, t: t };
    }

    fn computeLineSeg(*_, p0: Point, p1: Point, dist_in: f32, point_index: usize): f32 {
        const d = p0.distance(p1);
        const prev_d = dist_in;
        const distance = dist_in + d;
        if (distance > prev_d) {
            _.segments.push(Segment {
                distance: distance,
                point_index: point_index,
                t_value: MAX_T_VALUE,
                kind: SegmentType.Line,
            });
        }
        return distance;
    }

    fn computeQuadSegs(
        *_,
        p0: Point,
        p1: Point,
        p2: Point,
        dist_in: f32,
        min_t: u32,
        max_t: u32,
        point_index: usize,
        tolerance: f32,
    ): f32 {
        let distance = dist_in;
        if (tSpanBigEnough(max_t - min_t) != 0 && quadTooCurvy(p0, p1, p2, tolerance)) {
            let tmp: [5]Point = [Point.zero(); 5];
            const half_t = (min_t + max_t) >> 1;
            const quad_src: [3]Point = [p0, p1, p2];
            chopQuadAt(quad_src[0..], NormalizedF32Exclusive.HALF, &tmp);
            distance = _.computeQuadSegs(tmp[0], tmp[1], tmp[2], distance, min_t, half_t, point_index, tolerance);
            distance = _.computeQuadSegs(tmp[2], tmp[3], tmp[4], distance, half_t, max_t, point_index, tolerance);
        } else {
            const d = p0.distance(p2);
            const prev_d = distance;
            distance += d;
            if (distance > prev_d) {
                _.segments.push(Segment {
                    distance: distance,
                    point_index: point_index,
                    t_value: max_t,
                    kind: SegmentType.Quad,
                });
            }
        }
        return distance;
    }

    fn computeCubicSegs(
        *_,
        p0: Point,
        p1: Point,
        p2: Point,
        p3: Point,
        dist_in: f32,
        min_t: u32,
        max_t: u32,
        point_index: usize,
        tolerance: f32,
    ): f32 {
        let distance = dist_in;
        if (tSpanBigEnough(max_t - min_t) != 0 && cubicTooCurvy(p0, p1, p2, p3, tolerance)) {
            let tmp: [7]Point = [Point.zero(); 7];
            const half_t = (min_t + max_t) >> 1;
            const cubic_src: [4]Point = [p0, p1, p2, p3];
            chopCubicAt2(&cubic_src, NormalizedF32Exclusive.HALF, tmp[0..]);
            distance = _.computeCubicSegs(tmp[0], tmp[1], tmp[2], tmp[3], distance, min_t, half_t, point_index, tolerance);
            distance = _.computeCubicSegs(tmp[3], tmp[4], tmp[5], tmp[6], distance, half_t, max_t, point_index, tolerance);
        } else {
            const d = p0.distance(p3);
            const prev_d = distance;
            distance += d;
            if (distance > prev_d) {
                _.segments.push(Segment {
                    distance: distance,
                    point_index: point_index,
                    t_value: max_t,
                    kind: SegmentType.Cubic,
                });
            }
        }
        return distance;
    }
}

fn findSegment(base: []const Segment, key: f32): i32 {
    let lo: u32 = 0;
    let hi: u32 = @intCast(base.len - 1);

    while (lo < hi) {
        const mid = (hi + lo) >> 1;
        if (base[@as(usize, mid)].distance < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }

    if (base[@as(usize, hi)].distance < key) {
        hi += 1;
        hi = ~hi;
    } else if (key < base[@as(usize, hi)].distance) {
        hi = ~hi;
    }

    return @bitCast(hi);
}

fn computePosTan(
    points: []const Point,
    seg_kind: SegmentType,
    t: NormalizedF32,
    pos: (*Point)?,
    tangent: (*Point)?,
) {
    switch (seg_kind) {
        SegmentType.Line => {
            if (p := pos) {
                p.* = Point.fromXy(
                    interp(points[0].x, points[1].x, t),
                    interp(points[0].y, points[1].y, t),
                );
            }
            if (tan := tangent) {
                * = tan.setNormalize(points[1].x - points[0].x, points[1].y - points[0].y);
            }
        },
        SegmentType.Quad => {
            const src: [3]Point = [points[0], points[1], points[2]];
            if (p := pos) {
                p.* = evalQuadAt(&src, t);
            }
            if (tan := tangent) {
                tan.* = evalQuadTangentAt(&src, t);
                * = tan.normalize();
            }
        },
        SegmentType.Cubic => {
            const src: [4]Point = [points[0], points[1], points[2], points[3]];
            if (p := pos) {
                p.* = evalCubicPosAt(&src, t);
            }
            if (tan := tangent) {
                tan.* = evalCubicTangentAt(&src, t);
                * = tan.normalize();
            }
        },
    }
}

fn segmentTo(
    points: []const Point,
    seg_kind: SegmentType,
    start_t: NormalizedF32,
    stop_t: NormalizedF32,
    pb: *PathBuilder,
) {
    if (start_t.get() == stop_t.get()) {
        if (pt := pb.lastPoint()) {
            pb.lineTo(pt.x, pt.y);
        }
        return;
    }

    switch (seg_kind) {
        SegmentType.Line => {
            if (stop_t.get() == 1.0) {
                pb.lineTo(points[1].x, points[1].y);
            } else {
                pb.lineTo(
                    interp(points[0].x, points[1].x, stop_t),
                    interp(points[0].y, points[1].y, stop_t),
                );
            }
        },
        SegmentType.Quad => {
            let tmp0: [5]Point = [Point.zero(); 5];
            let tmp1: [5]Point = [Point.zero(); 5];
            if (start_t.get() == 0.0) {
                if (stop_t.get() == 1.0) {
                    pb.quadToPt(points[1], points[2]);
                } else {
                    const stop_tt = NormalizedF32Exclusive.newBounded(stop_t.get());
                    chopQuadAt(points, stop_tt, &tmp0);
                    pb.quadToPt(tmp0[1], tmp0[2]);
                }
            } else {
                const start_tt = NormalizedF32Exclusive.newBounded(start_t.get());
                chopQuadAt(points, start_tt, &tmp0);
                if (stop_t.get() == 1.0) {
                    pb.quadToPt(tmp0[3], tmp0[4]);
                } else {
                    const new_t = (stop_t.get() - start_t.get()) / (1.0 - start_t.get());
                    const new_tt = NormalizedF32Exclusive.newBounded(new_t);
                    chopQuadAt(tmp0[2..], new_tt, &tmp1);
                    pb.quadToPt(tmp1[1], tmp1[2]);
                }
            }
        },
        SegmentType.Cubic => {
            let tmp0: [7]Point = [Point.zero(); 7];
            let tmp1: [7]Point = [Point.zero(); 7];
            const src4: [4]Point = [points[0], points[1], points[2], points[3]];
            if (start_t.get() == 0.0) {
                if (stop_t.get() == 1.0) {
                    pb.cubicToPt(points[1], points[2], points[3]);
                } else {
                    const stop_tt = NormalizedF32Exclusive.newBounded(stop_t.get());
                    chopCubicAt2(&src4, stop_tt, tmp0[0..]);
                    pb.cubicToPt(tmp0[1], tmp0[2], tmp0[3]);
                }
            } else {
                const start_tt = NormalizedF32Exclusive.newBounded(start_t.get());
                chopCubicAt2(&src4, start_tt, tmp0[0..]);
                if (stop_t.get() == 1.0) {
                    pb.cubicToPt(tmp0[4], tmp0[5], tmp0[6]);
                } else {
                    const new_t = (stop_t.get() - start_t.get()) / (1.0 - start_t.get());
                    const new_tt = NormalizedF32Exclusive.newBounded(new_t);
                    const sub4: [4]Point = [tmp0[3], tmp0[4], tmp0[5], tmp0[6]];
                    chopCubicAt2(&sub4, new_tt, tmp1[0..]);
                    pb.cubicToPt(tmp1[1], tmp1[2], tmp1[3]);
                }
            }
        },
    }
}

fn tSpanBigEnough(t_span: u32): u32 {
    return t_span >> 10;
}

fn quadTooCurvy(p0: Point, p1: Point, p2: Point, tolerance: f32): bool {
    const dx = half(p1.x) - half(half(p0.x + p2.x));
    const dy = half(p1.y) - half(half(p0.y + p2.y));
    const dist = f32Max(@abs(dx), @abs(dy));
    return dist > tolerance;
}

fn cubicTooCurvy(p0: Point, p1: Point, p2: Point, p3: Point, tolerance: f32): bool {
    const n0 = cheapDistExceedsLimit(
        p1,
        interpSafe(p0.x, p3.x, 1.0 / 3.0),
        interpSafe(p0.y, p3.y, 1.0 / 3.0),
        tolerance,
    );
    const n1 = cheapDistExceedsLimit(
        p2,
        interpSafe(p0.x, p3.x, 2.0 / 3.0),
        interpSafe(p0.y, p3.y, 2.0 / 3.0),
        tolerance,
    );
    return n0 || n1;
}

fn cheapDistExceedsLimit(pt: Point, x: f32, y: f32, tolerance: f32): bool {
    const dist = f32Max(@abs(x - pt.x), @abs(y - pt.y));
    return dist > tolerance;
}

fn interp(a: f32, b: f32, t: NormalizedF32): f32 {
    return a + (b - a) * t.get();
}

fn interpSafe(a: f32, b: f32, t: f32): f32 {
    return a + (b - a) * t;
}

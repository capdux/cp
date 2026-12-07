// Tests for tiny-skia-path (crates.io/tiny-skia-path@0.12.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NormalizedF32,
    NormalizedF32Exclusive,
    bound,
    Point,
    F32x2,
    Transform,
    IntSize,
    Size,
    IntRect,
    Rect,
    NonZeroRect,
    PathVerb,
    PathSegment,
    PathBuilder,
    path_geometry,
    StrokeDash,
    dashPath,
    Stroke,
    LineCap,
    LineJoin,
    PathStroker,
    strokePath,
} from "tiny-skia-path";

fn approxEq(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

test("tiny-skia-path: Scalar, Point, Size, IntRect, Rect, NonZeroRect, Transform", () => {
    // Scalar::bound
    expect(bound(std.math.nan(f32), 0.0, 1.0)).toBe(1.0);
    expect(bound(std.math.inf(f32), 0.0, 1.0)).toBe(1.0);
    expect(bound(-std.math.inf(f32), 0.0, 1.0)).toBe(0.0);
    expect(bound(0.5, 0.0, 1.0)).toBe(0.5);

    // IntSize & Size
    expect(IntSize.fromWh(0, 0) == null).toBe(true);
    const isz = IntSize.fromWh(3, 4).?;
    expect(isz.toIntRect(1, 2).eql(IntRect.fromXywh(1, 2, 3, 4).?)).toBe(true);
    const sz = Size.fromWh(10.0, 20.0).?;
    expect(sz.scaleBy(2.0).?.width()).toBe(20.0);

    // IntRect intersection
    const r1 = IntRect.fromXywh(1, 2, 30, 40).?;
    const r2 = IntRect.fromXywh(11, 12, 50, 60).?;
    expect(r1.intersect(r2).?.eql(IntRect.fromXywh(11, 12, 20, 30).?)).toBe(true);
    expect(IntRect.fromXywh(std.math.maxInt(i32), 0, 1, 1) == null).toBe(true);

    // Rect & Transform
    expect(Rect.fromLtrb(10.0, 10.0, 5.0, 10.0) == null).toBe(true);
    const rect = Rect.fromLtrb(1.0, 2.0, 3.0, 4.0).?;
    const skew_x = Transform.fromSkew(1.0, 0.0);
    expect(rect.transform(skew_x).?.eql(Rect.fromLtrb(3.0, 2.0, 7.0, 4.0).?)).toBe(true);

    let ts = Transform.fromRow(1.2, 3.4, -5.6, -7.8, 1.2, 3.4);
    const pre = ts.preScale(2.0, -4.0);
    expect(approxEq(pre.sx, 2.4, 1e-5) && approxEq(pre.kx, 22.4, 1e-5)).toBe(true);

    const inv = Transform.fromTranslate(5.0, -3.0).preScale(2.0, 4.0).invert().?;
    let pt = Point.fromXy(10.0, 20.0);
    Transform.fromTranslate(5.0, -3.0).preScale(2.0, 4.0).mapPoint(&pt);
    inv.mapPoint(&pt);
    expect(approxEq(pt.x, 10.0, 1e-4) && approxEq(pt.y, 20.0, 1e-4)).toBe(true);

    const nzr = NonZeroRect.fromXywh(0.0, 0.0, 10.0, 20.0).?;
    expect(nzr.size().height()).toBe(20.0);
    const v = F32x2.new(3.0, -4.0).abs();
    expect(v.maxComponent()).toBe(4.0);
});

test("tiny-skia-path: path_geometry cubic evaluation & max curvature", () => {
    const src1: [4]Point = [
        Point.fromXy(30.0, 40.0),
        Point.fromXy(30.0, 40.0),
        Point.fromXy(171.0, 45.0),
        Point.fromXy(180.0, 155.0),
    ];
    expect(path_geometry.evalCubicPosAt(&src1, NormalizedF32.ZERO).eql(Point.fromXy(30.0, 40.0))).toBe(true);
    expect(path_geometry.evalCubicTangentAt(&src1, NormalizedF32.ZERO).eql(Point.fromXy(141.0, 5.0))).toBe(true);

    const src2: [4]Point = [
        Point.fromXy(20.0, 160.0),
        Point.fromXy(20.0001, 160.0),
        Point.fromXy(160.0, 20.0),
        Point.fromXy(160.0001, 20.0),
    ];
    let t_buf: [3]NormalizedF32 = [NormalizedF32.ZERO, NormalizedF32.ZERO, NormalizedF32.ZERO];
    const ts = path_geometry.findCubicMaxCurvature(&src2, &t_buf);
    expect(ts.len).toBe(3);
    expect(approxEq(ts[0].get(), 0.0, 1e-5)).toBe(true);
    expect(approxEq(ts[1].get(), 0.5, 1e-4)).toBe(true);
    expect(approxEq(ts[2].get(), 1.0, 1e-5)).toBe(true);
    expect(NormalizedF32Exclusive.new(0.5).?.get()).toBe(0.5);
});

test("tiny-skia-path: PathBuilder, circle, tight bounds, and StrokeDash", () => {
    const alloc = std.testing.allocator;

    // Circle path & tight bounds
    let circle = PathBuilder.fromCircle(alloc, 50.0, 50.0, 25.0).?;
    defer circle.deinit();
    const tight = circle.computeTightBounds().?;
    expect(approxEq(tight.left(), 25.0, 0.5)).toBe(true);
    expect(approxEq(tight.right(), 75.0, 0.5)).toBe(true);

    // Invalid StrokeDash cases
    const empty_d: [0]f32 = [];
    const odd_d: [3]f32 = [1.0, 2.0, 3.0];
    const neg_d: [2]f32 = [1.0, -2.0];
    expect(StrokeDash.new(alloc, empty_d[0..], 0.0) == null).toBe(true);
    expect(StrokeDash.new(alloc, odd_d[0..], 0.0) == null).toBe(true);
    expect(StrokeDash.new(alloc, neg_d[0..], 0.0) == null).toBe(true);

    // Upstream dash bug_26 test
    let pb = PathBuilder.init(alloc);
    pb.moveTo(665.54, 287.3);
    pb.lineTo(675.67, 273.04);
    pb.lineTo(675.52, 271.32);
    pb.lineTo(674.79, 269.61);
    pb.lineTo(674.05, 268.04);
    pb.lineTo(672.88, 266.47);
    pb.lineTo(671.27, 264.9);
    let path = pb.finish().?;
    defer path.deinit();

    const intervals: [2]f32 = [6.0, 4.5];
    let sd = StrokeDash.new(alloc, intervals[0..], 0.0).?;
    defer sd.deinit();

    let dashed = dashPath(alloc, path, sd, 1.0).?;
    defer dashed.deinit();
    expect(dashed.len() >= 2).toBe(true);
});

test("tiny-skia-path: PathStroker triangle auto_close, cubic/quad stroking, caps & joins", () => {
    const alloc = std.testing.allocator;

    // Upstream auto_close triangle test
    let pb = PathBuilder.init(alloc);
    pb.moveTo(10.0, 10.0);
    pb.lineTo(20.0, 50.0);
    pb.lineTo(30.0, 10.0);
    pb.close();
    let tri = pb.finish().?;
    defer tri.deinit();

    let stroker = PathStroker.init(alloc);
    defer stroker.deinit();

    const default_stroke = Stroke.default();
    let stroked = stroker.stroke(tri, default_stroke, 1.0).?;
    defer stroked.deinit();
    expect(stroked.len() >= 10).toBe(true);

    let iter = stroked.segments();
    iter.setAutoClose(true);
    const first_seg = iter.next().?;
    switch (first_seg) {
        .MoveTo => |p| {
            expect(approxEq(p.x, 10.485071, 1e-4)).toBe(true);
            expect(approxEq(p.y, 9.878732, 1e-4)).toBe(true);
        },
        else => expect(false).toBe(true),
    }

    // Round cap + Round join on quad curve
    let pb_q = PathBuilder.init(alloc);
    pb_q.moveTo(0.0, 0.0);
    pb_q.quadTo(50.0, 100.0, 100.0, 0.0);
    let quad_path = pb_q.finish().?;
    defer quad_path.deinit();

    let round_stroke = Stroke.default();
    round_stroke.width = 8.0;
    round_stroke.line_cap = LineCap.Round;
    round_stroke.line_join = LineJoin.Round;
    let quad_stroked = strokePath(alloc, quad_path, round_stroke, 1.0).?;
    defer quad_stroked.deinit();
    expect(quad_stroked.len() > 4).toBe(true);

    // Cubic stroke with Square cap + MiterClip join
    let pb_c = PathBuilder.init(alloc);
    pb_c.moveTo(10.0, 10.0);
    pb_c.cubicTo(40.0, 80.0, 80.0, -20.0, 120.0, 40.0);
    let cubic_path = pb_c.finish().?;
    defer cubic_path.deinit();

    let clip_stroke = Stroke.default();
    clip_stroke.width = 6.0;
    clip_stroke.line_cap = LineCap.Square;
    clip_stroke.line_join = LineJoin.MiterClip;
    let cubic_stroked = strokePath(alloc, cubic_path, clip_stroke, 1.0).?;
    defer cubic_stroked.deinit();
    expect(cubic_stroked.len() > 4).toBe(true);

    // Degenerate zero-length cubic returns null with Butt cap
    let pb_deg = PathBuilder.init(alloc);
    pb_deg.moveTo(51.0, 1511.5);
    pb_deg.cubicTo(51.0, 1511.5, 51.0, 1511.5, 51.0, 1511.5);
    let deg_path = pb_deg.finish().?;
    defer deg_path.deinit();
    expect(stroker.stroke(deg_path, default_stroke, 1.0) == null).toBe(true);
});

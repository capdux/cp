// cap/test/testPkgEmath.cp — Tests for emath package (crates.io/emath@0.38.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Vec2,
    vec2,
    Vec2b,
    vec2b,
    Pos2,
    pos2,
    vec2ToPos2,
    Rangef,
    rangef,
    Rot2,
    Rect,
    Align,
    Align2,
    centerSizeInRect,
    RectAlign,
    RectTransform,
    TSTransform,
    Easing,
    linear,
    quadraticIn,
    quadraticOut,
    cubicInOut,
    bounceOut,
    History,
    Numeric,
    numericToF64,
    numericFromF64,
    numericIsIntegral,
    OrderedF32,
    ordF32,
    lerpF32,
    remapF32,
    remapClampF32,
    almostEqual,
    normalizedAngle,
    roundUiF32,
    roundPosToPixels,
    bestInRangeF64,
    bestInRangeF32,
} from "emath";

test("emath: Vec2, Vec2b, Pos2 arithmetic & geometry", () => {
    const a = vec2(3.0, 4.0);
    expect(almostEqual(a.length(), 5.0, 1e-5)).toBe(true);
    expect(a.lengthSq() == 25.0).toBe(true);

    const n = a.normalized();
    expect(n.isNormalized()).toBe(true);
    expect(almostEqual(n.x, 0.6, 1e-5)).toBe(true);
    expect(almostEqual(n.y, 0.8, 1e-5)).toBe(true);

    const r90 = vec2(1.0, 0.0).rot90();
    expect(r90.eq(vec2(0.0, 1.0))).toBe(true);
    expect(r90.rot90CCW().eq(vec2(1.0, 0.0))).toBe(true);

    const b = vec2b(true, false);
    expect(b.any()).toBe(true);
    expect(b.all()).toBe(false);

    const p0 = pos2(10.0, 20.0);
    const p1 = p0.addVec(vec2(3.0, 4.0));
    expect(almostEqual(p0.distance(p1), 5.0, 1e-5)).toBe(true);
    expect(p1.subPos(p0).eq(vec2(3.0, 4.0))).toBe(true);
    expect(vec2ToPos2(vec2(1.0, 2.0)).eq(pos2(1.0, 2.0))).toBe(true);
    expect(p0.manhattanDistance(p1) == 7.0).toBe(true);
});

test("emath: Rangef & Rot2 operations", () => {
    let r = rangef(10.0, 20.0);
    expect(r.span() == 10.0).toBe(true);
    expect(r.center() == 15.0).toBe(true);
    expect(r.contains(15.0)).toBe(true);
    expect(r.clamp(25.0) == 20.0).toBe(true);
    expect(almostEqual(r.remap(15.0, rangef(0.0, 100.0)), 50.0, 1e-4)).toBe(true);
    expect(r.flipped().eq(rangef(20.0, 10.0))).toBe(true);

    const rot = Rot2.fromAngleDeg(90.0);
    expect(rot.isNormalized()).toBe(true);
    const v = rot.mulVec(vec2(1.0, 0.0));
    expect(v.approxEq(vec2(0.0, 1.0), 1e-4)).toBe(true);
    expect(rot.inverse().mulVec(v).approxEq(vec2(1.0, 0.0), 1e-4)).toBe(true);
    expect(rot.mulRot(rot).approxEq(Rot2.ROT_180, 1e-4)).toBe(true);
});

test("emath: Rect, rotateBb, intersectsRay, subtract", () => {
    const r = Rect.fromMinSize(pos2(0.0, 0.0), vec2(100.0, 50.0));
    expect(r.width() == 100.0).toBe(true);
    expect(r.height() == 50.0).toBe(true);
    expect(r.area() == 5000.0).toBe(true);
    expect(r.contains(pos2(50.0, 25.0))).toBe(true);
    expect(r.scaleFromCenter(2.0).size().eq(vec2(200.0, 100.0))).toBe(true);
    expect(r.squareProportions().eq(vec2(2.0, 1.0))).toBe(true);

    const bb = r.rotateBb(Rot2.ROT_90);
    expect(bb.approxEq(Rect.fromMinMax(pos2(-50.0, 0.0), pos2(0.0, 100.0)), 1e-3)).toBe(true);

    // Ray intersection
    expect(r.intersectsRay(pos2(-10.0, 25.0), vec2(1.0, 0.0))).toBe(true);
    expect(r.intersectsRay(pos2(-10.0, 25.0), vec2(-1.0, 0.0))).toBe(false);
    const hit = r.intersectsRayFromCenter(vec2(1.0, 0.0));
    expect(hit.approxEq(pos2(100.0, 25.0), 1e-3)).toBe(true);

    // Subtract a hole from the middle of a 100x100 square
    const big = Rect.fromMinSize(pos2(0.0, 0.0), vec2(100.0, 100.0));
    const hole: [1]Rect = [Rect.fromMinSize(pos2(25.0, 25.0), vec2(50.0, 50.0))];
    let parts = big.subtract(std.heap.page_allocator, &hole);
    defer parts.deinit(std.heap.page_allocator);
    let total_area: f32 = 0.0;
    let i: usize = 0;
    while (i < parts.items.len) {
        total_area += parts.items[i].area();
        i += 1;
    }
    expect(parts.items.len == 4).toBe(true);
    expect(almostEqual(total_area, 7500.0, 1e-2)).toBe(true);
});

test("emath: Align, Align2, RectAlign & findBestAlign", () => {
    expect(Align.Min.flipped() == .Max).toBe(true);
    expect(Align.Center.toFactor() == 0.5).toBe(true);

    const frame = Rect.fromMinSize(pos2(0.0, 0.0), vec2(200.0, 100.0));
    const centered = centerSizeInRect(vec2(40.0, 20.0), frame);
    expect(centered.min.eq(pos2(80.0, 40.0))).toBe(true);
    expect(centered.max.eq(pos2(120.0, 60.0))).toBe(true);

    const a2 = Align2.LEFT_TOP.withX(.Max);
    expect(a2.eq(Align2.RIGHT_TOP)).toBe(true);

    // Popup at bottom edge of screen should pick TOP_START from MENU_ALIGNS
    const screen = Rect.fromMinSize(pos2(0.0, 0.0), vec2(200.0, 200.0));
    const trigger = Rect.fromMinSize(pos2(10.0, 180.0), vec2(40.0, 15.0));
    const best = RectAlign.findBestAlign(
        &RectAlign.MENU_ALIGNS,
        screen,
        trigger,
        4.0,
        vec2(60.0, 50.0),
    );
    expect(best != null).toBe(true);
    expect(best.?.eq(RectAlign.TOP_START)).toBe(true);
});

test("emath: RectTransform, TSTransform, Easing, History, Numeric, OrderedFloat, smart_aim", () => {
    const from_r = Rect.fromMinSize(pos2(0.0, 0.0), vec2(10.0, 10.0));
    const to_r = Rect.fromMinSize(pos2(100.0, 200.0), vec2(200.0, 400.0));
    const rt = RectTransform.fromTo(from_r, to_r);
    const mapped = rt.transformPos(pos2(5.0, 5.0));
    expect(mapped.approxEq(pos2(200.0, 400.0), 1e-4)).toBe(true);
    expect(rt.inverseTransformPos(mapped).approxEq(pos2(5.0, 5.0), 1e-4)).toBe(true);

    const ts = TSTransform.init(vec2(10.0, 20.0), 2.0);
    const tp = ts.mulPos(pos2(3.0, 4.0));
    expect(tp.eq(pos2(16.0, 28.0))).toBe(true);
    expect(ts.inverseMulPos(tp).approxEq(pos2(3.0, 4.0), 1e-4)).toBe(true);

    // Easing
    expect(Easing.ALL.len == 22).toBe(true);
    expect(almostEqual(linear(0.5), 0.5, 1e-5)).toBe(true);
    expect(almostEqual(quadraticIn(0.5), 0.25, 1e-5)).toBe(true);
    expect(almostEqual(quadraticOut(0.5), 0.75, 1e-5)).toBe(true);
    expect(almostEqual(cubicInOut(0.5), 0.5, 1e-5)).toBe(true);
    expect(almostEqual(bounceOut(1.0), 1.0, 1e-5)).toBe(true);
    expect(Easing.fromName("CubicInOut") == .CubicInOut).toBe(true);

    // History
    let hist = History(f32).new(std.heap.page_allocator, 1, 10, 5.0);
    defer hist.deinit();
    hist.add(1.0, 10.0);
    hist.add(2.0, 20.0);
    hist.add(3.0, 30.0);
    expect(hist.len() == 3).toBe(true);
    expect(almostEqual(@floatCast(hist.average().?), 20.0, 1e-4)).toBe(true);
    expect(almostEqual(hist.meanTimeInterval().?, 1.0, 1e-4)).toBe(true);
    expect(almostEqual(@floatCast(hist.velocity().?), 10.0, 1e-4)).toBe(true);
    expect(almostEqual(@floatCast(hist.bandwidth().?), 20.0, 1e-4)).toBe(true);

    // Numeric & OrderedFloat & math_ext & gui_rounding & smart_aim
    expect(numericIsIntegral(i32)).toBe(true);
    expect(numericIsIntegral(f32)).toBe(false);
    expect(numericToF64(i32, 42) == 42.0).toBe(true);
    expect(numericFromF64(i32, 42.0) == 42).toBe(true);

    const o1 = ordF32(1.5);
    const o2 = ordF32(2.5);
    expect(o1.lt(o2)).toBe(true);

    expect(almostEqual(lerpF32(0.0, 10.0, 0.3), 3.0, 1e-5)).toBe(true);
    expect(almostEqual(remapF32(5.0, 0.0, 10.0, 100.0, 200.0), 150.0, 1e-4)).toBe(true);
    expect(almostEqual(remapClampF32(15.0, 0.0, 10.0, 100.0, 200.0), 200.0, 1e-4)).toBe(true);
    expect(almostEqual(normalizedAngle(3.0 * std.math.pi), std.math.pi, 1e-4)).toBe(true);
    expect(roundUiF32(1.4) == 45.0 / 32.0).toBe(true);
    expect(roundPosToPixels(pos2(1.2, 2.7), 2.0).eq(pos2(1.0, 2.5))).toBe(true);
    expect(bestInRangeF64(0.83, 1.354) == 1.0).toBe(true);
    expect(almostEqual(bestInRangeF32(0.37, 0.48), 0.4, 1e-5)).toBe(true);
});

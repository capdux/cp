// Tests for recharts-scale (npm/recharts-scale@0.4.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    getDigitCount,
    rangeStep,
    interpolateNumber,
    uninterpolateNumber,
    uninterpolateTruncation,
    getNiceTickValues,
    getTickValues,
    getTickValuesFixedDomain,
    NiceTickCache,
} from "recharts-scale";

fn approxEq(a: f64, b: f64): bool {
    return @abs(a - b) < 1e-9;
}

test("recharts-scale: arithmetic helpers and getDigitCount", () => {
    const alloc = std.testing.allocator;

    expect(getDigitCount(0.0)).toBe(1);
    expect(getDigitCount(5.0)).toBe(1);
    expect(getDigitCount(10.0)).toBe(2);
    expect(getDigitCount(125.0)).toBe(3);
    expect(getDigitCount(0.5)).toBe(0);
    expect(getDigitCount(0.05)).toBe(-1);

    expect(approxEq(interpolateNumber(0.0, 100.0, 0.25), 25.0)).toBe(true);
    expect(approxEq(uninterpolateNumber(0.0, 100.0, 25.0), 0.25)).toBe(true);
    expect(approxEq(uninterpolateTruncation(0.0, 100.0, 150.0), 1.0)).toBe(true);
    expect(approxEq(uninterpolateTruncation(0.0, 100.0, -20.0), 0.0)).toBe(true);

    const rs = try rangeStep(alloc, 0.0, 0.55, 0.1);
    defer alloc.free(rs);
    expect(rs.len).toBe(6);
    expect(approxEq(rs[3], 0.3)).toBe(true);
    expect(approxEq(rs[5], 0.5)).toBe(true);
});

test("recharts-scale: getNiceTickValues, getTickValues, and getTickValuesFixedDomain", () => {
    const alloc = std.testing.allocator;

    // Standard [0, 100] with 5 ticks -> [0, 25, 50, 75, 100]
    const t1 = try getNiceTickValues(alloc, 0.0, 100.0, 5, true);
    defer alloc.free(t1);
    expect(t1.len).toBe(5);
    expect(approxEq(t1[0], 0.0)).toBe(true);
    expect(approxEq(t1[1], 25.0)).toBe(true);
    expect(approxEq(t1[2], 50.0)).toBe(true);
    expect(approxEq(t1[3], 75.0)).toBe(true);
    expect(approxEq(t1[4], 100.0)).toBe(true);

    // Decimal range [0, 1] with 6 ticks -> [0, 0.2, 0.4, 0.6, 0.8, 1]
    const t2 = try getNiceTickValues(alloc, 0.0, 1.0, 6, true);
    defer alloc.free(t2);
    expect(t2.len).toBe(6);
    expect(approxEq(t2[1], 0.2)).toBe(true);
    expect(approxEq(t2[3], 0.6)).toBe(true);
    expect(approxEq(t2[5], 1.0)).toBe(true);

    // Reversed domain [100, 0] -> [100, 75, 50, 25, 0]
    const t3 = try getNiceTickValues(alloc, 100.0, 0.0, 5, true);
    defer alloc.free(t3);
    expect(t3.len).toBe(5);
    expect(approxEq(t3[0], 100.0)).toBe(true);
    expect(approxEq(t3[4], 0.0)).toBe(true);

    // Negative to positive crossing 0: [-5, 15] with 5 ticks -> [-5, 0, 5, 10, 15]
    const t4 = try getNiceTickValues(alloc, -5.0, 15.0, 5, true);
    defer alloc.free(t4);
    expect(t4.len).toBe(5);
    expect(approxEq(t4[0], -5.0)).toBe(true);
    expect(approxEq(t4[1], 0.0)).toBe(true);
    expect(approxEq(t4[4], 15.0)).toBe(true);

    // Single value [0, 0] with 5 ticks -> [0, 1, 2, 3, 4]
    const t5 = try getNiceTickValues(alloc, 0.0, 0.0, 5, true);
    defer alloc.free(t5);
    expect(t5.len).toBe(5);
    expect(approxEq(t5[0], 0.0)).toBe(true);
    expect(approxEq(t5[4], 4.0)).toBe(true);

    // Fixed domain [0, 97] with 5 ticks: endpoints 0 and 97 guaranteed
    const tf = try getTickValuesFixedDomain(alloc, 0.0, 97.0, 5, true);
    defer alloc.free(tf);
    expect(tf.len >= 2).toBe(true);
    expect(approxEq(tf[0], 0.0)).toBe(true);
    expect(approxEq(tf[tf.len - 1], 97.0)).toBe(true);

    // getTickValues stays within [min, max]
    const tv = try getTickValues(alloc, 0.0, 100.0, 5, true);
    defer alloc.free(tv);
    expect(tv.len).toBe(5);
    expect(approxEq(tv[0], 0.0)).toBe(true);
    expect(approxEq(tv[4], 100.0)).toBe(true);

    // NiceTickCache memoization
    let cache = NiceTickCache.init(alloc);
    defer cache.deinit();
    const c1 = try cache.get(0.0, 100.0, 5, true);
    const c2 = try cache.get(0.0, 100.0, 5, true);
    expect(c1.len).toBe(5);
    expect(c2.len).toBe(5);
    expect(approxEq(c2[2], 50.0)).toBe(true);
});

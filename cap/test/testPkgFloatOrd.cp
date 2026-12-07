// Tests for float-ord (crates.io/float-ord@0.3.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { FloatOrd, FloatOrd32, FloatOrd64, sort } from "float-ord";

test("float-ord: basic ordering of signs, zeros, and infinities", () => {
    const neg_inf = FloatOrd64.init(-std.math.inf(f64));
    const neg_two = FloatOrd64.init(-2.0);
    const neg_zero = FloatOrd64.init(-0.0);
    const pos_zero = FloatOrd64.init(0.0);
    const pos_two = FloatOrd64.init(2.0);
    const pos_inf = FloatOrd64.init(std.math.inf(f64));

    expect(neg_inf.lt(neg_two)).toBe(true);
    expect(neg_two.lt(neg_zero)).toBe(true);
    expect(neg_zero.lt(pos_zero)).toBe(true);
    expect(pos_zero.lt(pos_two)).toBe(true);
    expect(pos_two.lt(pos_inf)).toBe(true);
    expect(neg_zero.eql(pos_zero)).toBe(false);
    expect(pos_two.cmp(pos_two) == .eq).toBe(true);
});

test("float-ord: NaN ordering and equality", () => {
    const pos_nan = FloatOrd32.init(std.math.nan(f32));
    const neg_nan = FloatOrd32.init(-std.math.nan(f32));
    const pos_inf = FloatOrd32.init(std.math.inf(f32));
    const neg_inf = FloatOrd32.init(-std.math.inf(f32));

    expect(pos_nan.eql(pos_nan)).toBe(true);
    expect(neg_nan.lt(neg_inf)).toBe(true);
    expect(pos_inf.lt(pos_nan)).toBe(true);
});

test("float-ord: sort f64 and f32 slices in place", () => {
    let vals: [7]f64 = .{ 4.0, -5.0, 0.0, -0.0, -3.0, 2.0, -std.math.inf(f64) };
    sort(f64, &vals);
    expect(vals[0] == -std.math.inf(f64)).toBe(true);
    expect(vals[1] == -5.0).toBe(true);
    expect(vals[2] == -3.0).toBe(true);
    expect(FloatOrd64.init(vals[3]).eql(FloatOrd64.init(-0.0))).toBe(true);
    expect(FloatOrd64.init(vals[4]).eql(FloatOrd64.init(0.0))).toBe(true);
    expect(vals[5] == 2.0).toBe(true);
    expect(vals[6] == 4.0).toBe(true);

    let vals32: [5]f32 = .{ -5.0, 4.0, 1.0, -3.0, 2.0 };
    sort(f32, &vals32);
    expect(vals32[0] == -5.0).toBe(true);
    expect(vals32[1] == -3.0).toBe(true);
    expect(vals32[2] == 1.0).toBe(true);
    expect(vals32[3] == 2.0).toBe(true);
    expect(vals32[4] == 4.0).toBe(true);
});

test("float-ord: hashing consistency", () => {
    let h1 = std.hash.Wyhash.init(0);
    let h2 = std.hash.Wyhash.init(0);
    let h3 = std.hash.Wyhash.init(0);

    FloatOrd64.init(-0.0).hash(&h1);
    FloatOrd64.init(-0.0).hash(&h2);
    FloatOrd64.init(0.0).hash(&h3);

    expect(h1.final() == h2.final()).toBe(true);
    expect(h1.final() == h3.final()).toBe(false);
});

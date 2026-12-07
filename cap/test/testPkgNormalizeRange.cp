// Tests for normalize-range (npm/normalize-range@0.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { wrap, limit, testRange, validate, name, curry } from "normalize-range";

test("normalize-range: wrap and limit", () => {
    expect(wrap(0.0, 360.0, 370.0)).toBe(10.0);
    expect(wrap(0.0, 360.0, -10.0)).toBe(350.0);
    expect(wrap(10.0, 20.0, 25.0)).toBe(15.0);

    expect(limit(0.0, 100.0, 150.0)).toBe(100.0);
    expect(limit(0.0, 100.0, -5.0)).toBe(0.0);
    expect(limit(0.0, 100.0, 42.0)).toBe(42.0);
});

test("normalize-range: testRange, validate, name, and curry", () => {
    const alloc = std.testing.allocator;

    expect(testRange(0.0, 10.0, 0.0, false, false)).toBe(true);
    expect(testRange(0.0, 10.0, 0.0, true, false)).toBe(false);
    expect(testRange(0.0, 10.0, 10.0, false, true)).toBe(false);

    const okVal = try validate(0.0, 10.0, 5.0, false, true);
    expect(okVal).toBe(5.0);

    let failed = false;
    * = validate(0.0, 10.0, 10.0, false, true) catch { failed = true; };
    expect(failed).toBe(true);

    const range = curry(0.0, 360.0, false, true);
    expect(range.wrap(-90.0)).toBe(270.0);
    expect(range.limit(400.0)).toBe(360.0);
    expect(range.check(360.0)).toBe(false);
    expect(range.check(0.0)).toBe(true);

    const label = try range.name(alloc);
    defer alloc.free(label);
    expect(std.mem.eql(u8, label, "[0,360)")).toBe(true);

    const label2 = try name(alloc, 1.0, 5.0, true, false);
    defer alloc.free(label2);
    expect(std.mem.eql(u8, label2, "(1,5]")).toBe(true);
});

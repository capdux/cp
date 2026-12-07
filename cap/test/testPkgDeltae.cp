// cap/test/testPkgDeltae.cp — Tests for deltae package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LabValue,
    LchValue,
    XyzValue,
    Color,
    DEMethod,
    DeltaE,
    DE2000,
    DE1976,
    DE1994G,
    DE1994T,
    DECMC1,
    DECMC2,
    parseDEMethod,
    delta,
    deltaEq,
    deltaNe,
    roundF32,
} from "deltae";

fn approxEq(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

test("deltae: Lab parsing, validation, and DE2000 / DE1976 / DE1994 / CMC formulas", () => {
    const lab0 = LabValue.fromStr("89.73, 1.88, -6.96") catch unreachable;
    const lab1 = LabValue.new(95.08, -0.17, -10.81) catch unreachable;

    // Upstream doctest vectors:
    // de2000 == 5.316941, de1976 == 6.902716
    const de0 = DeltaE.new(lab0, lab1, DE2000);
    expect(approxEq(de0.value, 5.316941, 0.001)).toBe(true);

    const de76 = de0.withMethod(DE1976);
    expect(approxEq(de76.value, 6.902716, 0.001)).toBe(true);

    const de94g = de0.withMethod(DE1994G);
    const de94t = de0.withMethod(DE1994T);
    expect(de94g.value > 0.0 && de94t.value > 0.0).toBe(true);
    expect(de94t.value < de94g.value).toBe(true);

    const decmc1 = de0.withMethod(DECMC1);
    const decmc2 = de0.withMethod(DECMC2);
    expect(decmc1.value > 0.0 && decmc2.value > 0.0).toBe(true);
    expect(decmc2.value < decmc1.value).toBe(true);

    // Identical colors yield 0.0 across all methods
    expect(delta(lab0, lab0, DE2000).value == 0.0).toBe(true);
    expect(delta(lab0, lab0, DE1976).value == 0.0).toBe(true);
    expect(delta(lab0, lab0, DE1994G).value == 0.0).toBe(true);
    expect(delta(lab0, lab0, DECMC1).value == 0.0).toBe(true);

    // Out-of-bounds validation
    const bad_lab = LabValue.new(105.0, 0.0, 0.0);
    expect(bad_lab == error.OutOfBounds).toBe(true);
    const bad_fmt = LabValue.fromStr("10.0, 20.0");
    expect(bad_fmt == error.BadFormat).toBe(true);
});

test("deltae: Lab <-> Lch <-> XYZ roundtrip and cross-space DeltaE", () => {
    const lab0 = LabValue.new(89.73, 1.88, -6.96) catch unreachable;
    const lab1 = LabValue.new(95.08, -0.17, -10.81) catch unreachable;

    const lch0 = lab0.toLch();
    const xyz1 = lab1.toXyz();

    expect(approxEq(lch0.l, 89.73, 0.001)).toBe(true);
    expect(approxEq(lch0.c, 7.2094383, 0.001)).toBe(true);
    expect(approxEq(lch0.h, 285.11572, 0.01)).toBe(true);

    expect(approxEq(xyz1.x, 0.84574246, 0.001)).toBe(true);
    expect(approxEq(xyz1.y, 0.8780792, 0.001)).toBe(true);
    expect(approxEq(xyz1.z, 0.8542397, 0.001)).toBe(true);

    // Roundtrip Lab -> Lch -> Lab and Lab -> XYZ -> Lab
    const lab0_rt = lch0.toLab();
    expect(lab0_rt.roundTo(4).eql(lab0.roundTo(4))).toBe(true);
    const lab1_rt = xyz1.toLab();
    expect(lab1_rt.roundTo(3).eql(lab1.roundTo(3))).toBe(true);

    // Cross-space DeltaE using tagged Color
    const c0 = Color { .Lch = lch0 };
    const c1 = Color { .Xyz = xyz1 };
    const de_cross = DeltaE.fromColors(c0, c1, DE2000);
    const de_direct = DeltaE.new(lab0, lab1, DE2000);
    expect(approxEq(de_cross.value, de_direct.value, 0.001)).toBe(true);
    expect(deltaEq(Color { .Lab = lab0 }, c0, DE2000, 0.01)).toBe(true);
    expect(deltaNe(c0, c1, DE2000, 1.0)).toBe(true);
});

test("deltae: DEMethod string parsing, formatting, and rounding", () => {
    const alloc = std.testing.allocator;
    expect((parseDEMethod("DE2000") catch unreachable).eql(DE2000)).toBe(true);
    expect((parseDEMethod("76") catch unreachable).eql(DE1976)).toBe(true);
    expect((parseDEMethod("de1994g") catch unreachable).eql(DE1994G)).toBe(true);
    expect((parseDEMethod("94t") catch unreachable).eql(DE1994T)).toBe(true);
    expect((parseDEMethod("cmc1") catch unreachable).eql(DECMC1)).toBe(true);
    expect((parseDEMethod("cmc2") catch unreachable).eql(DECMC2)).toBe(true);

    const custom = parseDEMethod("cmc(1.5:2.5)") catch unreachable;
    expect(custom.eql(DEMethod.deCmc(1.5, 2.5))).toBe(true);

    const fmt_str = DECMC2.format(alloc) catch unreachable;
    defer alloc.free(fmt_str);
    expect(fmt_str).toBe("DECMC2");

    expect(approxEq(roundF32(1.2345679, 4), 1.2346, 0.00001)).toBe(true);
});

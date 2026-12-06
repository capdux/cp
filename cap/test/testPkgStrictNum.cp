// cap/test/testPkgStrictNum.cp — Comprehensive unit tests for strict-num package
// Covers:
//   1. FiniteF32 / FiniteF64 validation (NaN, +/-inf rejected), Ord, Eq, Hash, ApproxEq
//   2. PositiveF32 / PositiveF64 (>= 0.0) and ZERO constants
//   3. NonZeroPositiveF32 / NonZeroPositiveF64 (> 0.0, rejects 0.0 and negatives)
//   4. NormalizedF32 / NormalizedF64 (0.0..=1.0, newClamped, newU8/U16, toU8/U16, mul)
//   5. Serde deserialization helpers (deserializeF32/F64/I64/U64)

import { test, expect } from "cap:test";
import {
    Ordering,
    F32Margin,
    F64Margin,
    FiniteF32,
    FiniteF64,
    PositiveF32,
    PositiveF64,
    NonZeroPositiveF32,
    NonZeroPositiveF64,
    NormalizedF32,
    NormalizedF64,
} from "strict-num";

const std = @import("std");

test("strict-num: FiniteF32 and FiniteF64 validation, ordering, hash, approxEq", () => {
    expect(FiniteF32.new(std.math.nan(f32)) == null).toBe(true);
    expect(FiniteF32.new(std.math.inf(f32)) == null).toBe(true);
    expect(FiniteF32.new(-std.math.inf(f32)) == null).toBe(true);

    const a = FiniteF32.new(-1.5).?;
    const b = FiniteF32.new(2.5).?;
    expect(a.eqF32(-1.5)).toBe(true);
    expect(a.cmp(b) == .Less).toBe(true);
    expect(b.cmp(a) == .Greater).toBe(true);
    expect(a.cmp(a) == .Equal).toBe(true);
    expect(a.hash() == FiniteF32.newUnchecked(-1.5).hash()).toBe(true);
    expect(a.approxEq(FiniteF32.new(-1.5).?, F32Margin.default())).toBe(true);

    expect(FiniteF64.new(std.math.nan(f64)) == null).toBe(true);
    expect(FiniteF64.new(std.math.inf(f64)) == null).toBe(true);
    const d1 = FiniteF64.new(3.141592653589793).?;
    const d2 = FiniteF64.new(3.141592653589793).?;
    expect(d1.eq(d2)).toBe(true);
    expect(d1.approxEqUlps(d2, 2)).toBe(true);
});

test("strict-num: PositiveF32, PositiveF64, NonZeroPositiveF32, NonZeroPositiveF64", () => {
    expect(PositiveF32.ZERO.get() == 0.0).toBe(true);
    expect(PositiveF32.new(0.0) != null).toBe(true);
    expect(PositiveF32.new(-0.001) == null).toBe(true);
    expect(PositiveF32.new(std.math.inf(f32)) == null).toBe(true);

    expect(PositiveF64.ZERO.get() == 0.0).toBe(true);
    expect(PositiveF64.new(42.0).?.getFinite().eqF64(42.0)).toBe(true);
    expect(PositiveF64.new(-1.0) == null).toBe(true);

    expect(NonZeroPositiveF32.new(0.0) == null).toBe(true);
    expect(NonZeroPositiveF32.new(-1.0) == null).toBe(true);
    expect(NonZeroPositiveF32.new(0.5).?.eqF32(0.5)).toBe(true);

    expect(NonZeroPositiveF64.new(0.0) == null).toBe(true);
    expect(NonZeroPositiveF64.new(1.25).?.eqF64(1.25)).toBe(true);
});

test("strict-num: NormalizedF32 and NormalizedF64 clamping, u8/u16, mul, serde", () => {
    expect(NormalizedF32.new(-0.1) == null).toBe(true);
    expect(NormalizedF32.new(1.1) == null).toBe(true);
    expect(NormalizedF32.new(0.5) != null).toBe(true);

    expect(NormalizedF32.newClamped(-5.0).eq(NormalizedF32.ZERO)).toBe(true);
    expect(NormalizedF32.newClamped(5.0).eq(NormalizedF32.ONE)).toBe(true);
    expect(NormalizedF32.newClamped(std.math.nan(f32)).eq(NormalizedF32.ZERO)).toBe(true);

    const n8 = NormalizedF32.newU8(128);
    expect(n8.toU8()).toBe(128);
    const n16 = NormalizedF32.newU16(65535);
    expect(n16.toU16()).toBe(65535);

    const half = NormalizedF32.new(0.5).?;
    const quarter = half.mul(half);
    expect(quarter.eqF32(0.25)).toBe(true);

    const half64 = NormalizedF64.new(0.5).?;
    expect(half64.mul(half64).eqF64(0.25)).toBe(true);
    expect(NormalizedF64.newU8(255).toU8()).toBe(255);
    expect(NormalizedF64.newU16(32768).toU16()).toBe(32768);

    const de1 = try NormalizedF32.deserializeF32(0.75);
    expect(de1.eqF32(0.75)).toBe(true);
    const de2 = try PositiveF64.deserializeI64(10);
    expect(de2.eqF64(10.0)).toBe(true);
});

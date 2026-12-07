// Tests for num-order (crates.io/num-order@1.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Ordering,
    NumOrd,
    NumValue,
    NumHasher,
    Ratio,
    Complex32,
    Complex64,
    numPartialCmp,
    numCmp,
    numTotalCmp,
    totalOrderF32,
    totalOrderF64,
    numEq,
    numNe,
    numLt,
    numLe,
    numGt,
    numGe,
    numHash,
    numHash64,
    numHashKey,
    sortNumValues,
    sortNums,
    minNum,
    maxNum,
    clampNum,
} from "num-order";

test("num-order: cross-type integer and float exact ordering", () => {
    // Upstream doc examples
    expect(numEq(@as(u64, 3), @as(f32, 3.0))).toBe(true);
    expect(numLt(@as(f64, -4.7), @as(i8, -4))).toBe(true);
    expect(numGe(@as(i8, -3), @as(u16, 1))).toBe(false);

    // 40_000_000 is exact in f32, 40_000_001 rounds to 40_000_000.0 in f32
    expect(numCmp(@as(f32, 40000000.0), @as(u32, 40000000)) == Ordering.Equal).toBe(true);
    expect(numCmp(@as(f32, 40000001.0), @as(u32, 40000001)) == Ordering.Less).toBe(true);

    // NaN returns null for partialCmp
    const nan32 = std.math.nan(f32);
    expect(numPartialCmp(nan32, @as(u32, 40000002)) == null).toBe(true);
    expect(numEq(nan32, nan32)).toBe(false);
    expect(numNe(nan32, @as(i32, 0))).toBe(true);

    // Signed vs unsigned edge cases
    expect(numLt(@as(i128, -1), @as(u128, 0))).toBe(true);
    expect(numGt(@as(u128, std.math.maxInt(u128)), @as(i128, std.math.maxInt(i128)))).toBe(true);
    expect(numLt(@as(i64, std.math.maxInt(i64)), @as(f64, 9223372036854775808.0))).toBe(true);
    expect(numGt(@as(i64, std.math.maxInt(i64)), @as(f64, 9223372036854774784.0))).toBe(true);

    // -0.0 == +0.0 == 0
    expect(numEq(@as(f64, -0.0), @as(i32, 0))).toBe(true);
    expect(numEq(@as(f32, -0.0), @as(f64, 0.0))).toBe(true);

    // ±Inf
    const pinf = std.math.inf(f64);
    const ninf = -std.math.inf(f64);
    expect(numGt(pinf, @as(u128, std.math.maxInt(u128)))).toBe(true);
    expect(numLt(ninf, @as(i128, std.math.minInt(i128)))).toBe(true);
});

test("num-order: total ordering with NaN and Inf and NumValue sorting", () => {
    const nan = std.math.nan(f64);
    const nnan = -std.math.nan(f64);
    const pinf = std.math.inf(f64);
    const ninf = -std.math.inf(f64);

    expect(numTotalCmp(nnan, ninf) == Ordering.Less).toBe(true);
    expect(numTotalCmp(ninf, @as(i64, -1000)) == Ordering.Less).toBe(true);
    expect(numTotalCmp(@as(u64, 1000), pinf) == Ordering.Less).toBe(true);
    expect(numTotalCmp(pinf, nan) == Ordering.Less).toBe(true);
    expect(totalOrderF64(-0.0, 0.0) == Ordering.Less).toBe(true);
    expect(totalOrderF32(-0.0, 0.0) == Ordering.Less).toBe(true);

    let vals: [5]NumValue = [
        NumValue.from(@as(f64, pinf)),
        NumValue.from(@as(u32, 10)),
        NumValue.from(@as(i8, -5)),
        NumValue.from(@as(f32, 2.5)),
        NumValue.from(@as(f64, ninf)),
    ];
    sortNumValues(&vals);
    expect(vals[0].eql(NumValue.from(ninf))).toBe(true);
    expect(vals[1].eql(NumValue.from(@as(i32, -5)))).toBe(true);
    expect(vals[2].eql(NumValue.from(@as(f64, 2.5)))).toBe(true);
    expect(vals[3].eql(NumValue.from(@as(u64, 10)))).toBe(true);
    expect(vals[4].eql(NumValue.from(pinf))).toBe(true);

    let arr: [5]f64 = [ 3.0, nan, -1.0, ninf, 0.0 ];
    sortNums(f64, &arr);
    expect(arr[0] == ninf).toBe(true);
    expect(arr[1] == -1.0).toBe(true);
    expect(arr[2] == 0.0).toBe(true);
    expect(arr[3] == 3.0).toBe(true);
    expect(std.math.isNan(arr[4])).toBe(true);

    expect(minNum(f64, 2.0, 5.0) == 2.0).toBe(true);
    expect(maxNum(f64, 2.0, 5.0) == 5.0).toBe(true);
    expect(clampNum(i32, 15, 0, 10) == 10).toBe(true);
});

test("num-order: consistent cross-type hashing across int, float, Ratio, Complex", () => {
    // 3u64 == 3.0f32 == 3.0f64 == 3i8 == Ratio(6, 2) == Complex64(3.0, 0.0)
    const h_u64 = numHash64(@as(u64, 3));
    const h_f32 = numHash64(@as(f32, 3.0));
    const h_f64 = numHash64(@as(f64, 3.0));
    const h_i8 = numHash64(@as(i8, 3));
    const r3 = Ratio.new(6, 2);
    const c3 = Complex64.new(3.0, 0.0);

    expect(h_u64 == h_f32).toBe(true);
    expect(h_u64 == h_f64).toBe(true);
    expect(h_u64 == h_i8).toBe(true);
    expect(h_u64 == r3.hash64()).toBe(true);
    expect(h_u64 == c3.hash64()).toBe(true);

    // Fractional equality: 0.5f32 == 0.5f64 == Ratio(1, 2) == Ratio(-2, -4)
    const h_half_f32 = numHash64(@as(f32, 0.5));
    const h_half_f64 = numHash64(@as(f64, 0.5));
    const r_half = Ratio.new(1, 2);
    const r_half2 = Ratio.new(-2, -4);
    expect(h_half_f32 == h_half_f64).toBe(true);
    expect(h_half_f32 == r_half.hash64()).toBe(true);
    expect(r_half.hash64() == r_half2.hash64()).toBe(true);

    // Negative fraction: -1.25 == Ratio(-5, 4)
    expect(numHash64(@as(f64, -1.25)) == Ratio.new(-5, 4).hash64()).toBe(true);
    expect(Ratio.new(-5, 4).partialCmpF64(-1.25).? == Ordering.Equal).toBe(true);
    expect(Ratio.new(1, 3).partialCmpF64(0.3333333333333333).? == Ordering.Greater).toBe(true);

    // Zero hashes identically for -0.0, 0.0, 0u8, 0i128
    expect(numHashKey(@as(f64, -0.0)) == 0).toBe(true);
    expect(numHashKey(@as(u8, 0)) == 0).toBe(true);
    expect(numHashKey(@as(i128, 0)) == 0).toBe(true);

    // Streaming NumHasher & NumOrd wrapper
    let h1 = NumHasher.init();
    numHash(@as(u32, 42), &h1);
    let h2 = NumHasher.init();
    const wrapped = NumOrd(f64).init(42.0);
    wrapped.hashInto(&h2);
    expect(h1.finish() == h2.finish()).toBe(true);
    expect(wrapped.eq(@as(i16, 42))).toBe(true);

    // Complex32 vs Complex64
    expect(Complex32.new(1.5, 2.5).hash64() == Complex64.new(1.5, 2.5).hash64()).toBe(true);
});

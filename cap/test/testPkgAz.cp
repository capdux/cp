// Tests for az (crates.io/az@1.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    cast,
    checkedCast,
    strictCast,
    saturatingCast,
    wrappingCast,
    overflowingCast,
    checked_cast,
    saturating_cast,
    wrapping_cast,
    overflowing_cast,
    tryCast,
    CastError,
    Round,
    Floor,
    Ceil,
    Trunc,
    Wrapping,
    round,
    floor,
    ceil,
    trunc,
    roundCast,
    floorCast,
    ceilCast,
    truncCast,
    roundEven,
    az,
    fitsIn,
    isExactF32,
    isExactF64,
    saturatingCastSlice,
    checkedCastSlice,
    checkedToU8,
    saturatingToI16,
    wrappingToU32,
    overflowingToI8,
} from "az";

test("az: integer-to-integer cast, checked, saturating, wrapping, overflowing", () => {
    // Upstream doc examples
    expect(cast(u32, @as(i32, 12)) == 12).toBe(true);
    const wrapped_neg1: u32 = std.math.maxInt(u32);
    expect(wrappingCast(u32, @as(i32, -1)) == wrapped_neg1).toBe(true);
    const ov = overflowingCast(u32, @as(i32, -1));
    expect(ov.value == wrapped_neg1).toBe(true);
    expect(ov.overflow).toBe(true);

    // Wrapping<u32> destination
    expect(cast(Wrapping(u32), @as(i32, -1)).unwrap() == wrapped_neg1).toBe(true);

    // Checked & saturating
    expect(checked_cast(u8, @as(i32, 255)).? == 255).toBe(true);
    expect(checked_cast(u8, @as(i32, 256)) == null).toBe(true);
    expect(checked_cast(u8, @as(i32, -1)) == null).toBe(true);
    expect(saturating_cast(u8, @as(i32, 300)) == 255).toBe(true);
    expect(saturating_cast(u8, @as(i32, -50)) == 0).toBe(true);
    expect(saturating_cast(i8, @as(u16, 500)) == 127).toBe(true);
    expect(saturating_cast(i8, @as(i32, -500)) == -128).toBe(true);

    // bool -> int
    expect(cast(u8, true) == 1).toBe(true);
    expect(cast(i64, false) == 0).toBe(true);

    // Method-chaining Az wrapper & typed helpers
    expect(az(@as(i32, -1)).wrappingAs(u32) == wrapped_neg1).toBe(true);
    expect(az(@as(i32, 1000)).saturatingAs(u8) == 255).toBe(true);
    expect(checkedToU8(@as(i32, 100)).? == 100).toBe(true);
    expect(saturatingToI16(@as(i32, 99999)) == std.math.maxInt(i16)).toBe(true);
    expect(wrappingToU32(@as(i32, -1)) == wrapped_neg1).toBe(true);
    expect(overflowingToI8(@as(u16, 128)).overflow).toBe(true);
    expect(overflowingToI8(@as(u16, 128)).value == -128).toBe(true);
});

test("az: float-to-int trunc, round (ties-to-even), floor, ceil, NaN, Inf", () => {
    // Default trunc
    expect(cast(i32, @as(f64, 15.7)) == 15).toBe(true);
    expect(cast(i32, @as(f64, -15.7)) == -15).toBe(true);
    expect(truncCast(i32, @as(f32, -3.9)) == -3).toBe(true);

    // Round: nearest, ties to even!
    expect(cast(i32, round(@as(f64, 15.5))) == 16).toBe(true);
    expect(cast(i32, round(@as(f64, 14.5))) == 14).toBe(true);
    expect(cast(i32, round(@as(f64, -15.5))) == -16).toBe(true);
    expect(cast(i32, round(@as(f64, -14.5))) == -14).toBe(true);
    expect(roundCast(i32, @as(f32, 2.5)) == 2).toBe(true);
    expect(roundCast(i32, @as(f32, 3.5)) == 4).toBe(true);
    expect(roundEven(@as(f64, 2.5)) == 2.0).toBe(true);
    expect(roundEven(@as(f64, 3.5)) == 4.0).toBe(true);

    // Floor and Ceil
    expect(floorCast(i32, @as(f64, 2.1)) == 2).toBe(true);
    expect(floorCast(i32, @as(f64, -2.1)) == -3).toBe(true);
    expect(ceilCast(i32, @as(f64, 2.1)) == 3).toBe(true);
    expect(ceilCast(i32, @as(f64, -2.1)) == -2).toBe(true);
    expect(cast(i32, floor(@as(f64, -0.1))) == -1).toBe(true);
    expect(cast(i32, ceil(@as(f64, 0.1))) == 1).toBe(true);

    // Saturating, checked, NaN, Inf
    expect(saturatingCast(i32, @as(f64, 1.5e20)) == std.math.maxInt(i32)).toBe(true);
    expect(saturatingCast(i32, @as(f64, -1.5e20)) == std.math.minInt(i32)).toBe(true);
    expect(saturatingCast(u32, -std.math.inf(f64)) == 0).toBe(true);
    expect(saturatingCast(u32, std.math.inf(f64)) == std.math.maxInt(u32)).toBe(true);
    expect(checkedCast(i32, std.math.nan(f32)) == null).toBe(true);
    expect(checkedCast(i32, std.math.inf(f64)) == null).toBe(true);
    expect(checkedCast(Wrapping(i32), std.math.nan(f64)) == null).toBe(true);
    expect(checkedCast(Wrapping(u8), @as(f64, 260.0)).?.unwrap() == 4).toBe(true);
    expect(strictCast(i32, @as(f64, 42.9)) == 42).toBe(true);
});

test("az: tryCast error classification, exact float checks, and slice casts", () => {
    try std.testing.expectError(CastError.Underflow, tryCast(u8, @as(i32, -5)));
    try std.testing.expectError(CastError.Overflow, tryCast(u8, @as(i32, 300)));
    try std.testing.expectError(CastError.Nan, tryCast(i32, std.math.nan(f64)));
    try std.testing.expectError(CastError.Infinite, tryCast(i32, std.math.inf(f64)));
    expect((try tryCast(u8, @as(i32, 42))) == 42).toBe(true);

    expect(fitsIn(u8, @as(i32, 200))).toBe(true);
    expect(fitsIn(u8, @as(i32, 300))).toBe(false);
    expect(isExactF32(@as(u32, 16777216))).toBe(true);
    expect(isExactF32(@as(u32, 16777217))).toBe(false);
    expect(isExactF64(@as(u64, 9007199254740992))).toBe(true);
    expect(isExactF64(@as(u64, 9007199254740993))).toBe(false);

    const src: [4]i32 = [-10, 0, 100, 500];
    let dst: [4]u8 = undefined;
    saturatingCastSlice(u8, i32, &dst, &src);
    expect(dst[0] == 0).toBe(true);
    expect(dst[1] == 0).toBe(true);
    expect(dst[2] == 100).toBe(true);
    expect(dst[3] == 255).toBe(true);

    expect(checkedCastSlice(u8, i32, &dst, &src)).toBe(false);
    const ok_src: [3]i32 = [1, 2, 3];
    let ok_dst: [3]u8 = undefined;
    expect(checkedCastSlice(u8, i32, &ok_dst, &ok_src)).toBe(true);
    expect(ok_dst[2] == 3).toBe(true);
});

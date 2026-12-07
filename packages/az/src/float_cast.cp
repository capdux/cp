// Float target casts, IEEE-754 rounding helpers, and explicit typed converters for az
// Mirrors crates.io/az@1.3.0 src/float.rs + ergonomic typed cast APIs
const std = @import("std");
import { RoundMode, isRoundingWrapper } from "./float_decomp.cp";
import {
    OverflowingResult,
    intToIntCast,
    intToIntChecked,
    intToIntSaturating,
    intToIntWrapping,
    intToIntOverflowing,
    floatToIntCastMode,
    floatToIntCheckedMode,
    floatToIntSaturatingMode,
    floatToIntWrappingMode,
    floatToIntOverflowingMode,
} from "./int_cast.cp";

/// Convert any integer, bool, or float into a floating-point destination `Dst` (`f32` or `f64`).
pub fn toFloatCast(comptime Dst: type, src: anytype) -> Dst {
    const Src = @TypeOf(src);
    if (Src == Dst) return src;
    if (Src == bool) return if (src) 1.0 else 0.0;
    const si = @typeInfo(Src);
    if (si == .int) {
        return @floatFromInt(src);
    }
    if (si == .float) {
        return @floatCast(src);
    }
    if (comptime isRoundingWrapper(Src)) {
        return toFloatCast(Dst, src.value);
    }
    @compileError("az.toFloatCast: unsupported source type");
}

/// Checked conversion to float: always succeeds (mirrors upstream `az/src/float.rs`).
pub fn toFloatChecked(comptime Dst: type, src: anytype) -> Dst? {
    return toFloatCast(Dst, src);
}

/// Exact IEEE-754 round-to-nearest-even for `f64`.
pub fn roundEvenF64(x: f64) -> f64 {
    if (std.math.isNan(x) or std.math.isInf(x) or x == 0.0) return x;
    const ax = @abs(x);
    // Above 2^52, every f64 is already an integer.
    if (ax >= 4503599627370496.0) return x;
    const fl = @floor(x);
    const diff = x - fl;
    if (diff < 0.5) return fl;
    if (diff > 0.5) return fl + 1.0;
    // Exact tie: pick the even integer.
    const half = fl * 0.5;
    if (half == @floor(half)) {
        return fl;
    }
    return fl + 1.0;
}

/// Exact IEEE-754 round-to-nearest-even for `f32`.
pub fn roundEvenF32(x: f32) -> f32 {
    if (std.math.isNan(x) or std.math.isInf(x) or x == 0.0) return x;
    const ax = @abs(x);
    // Above 2^23, every f32 is already an integer.
    if (ax >= 8388608.0) return x;
    const fl = @floor(x);
    const diff = x - fl;
    if (diff < 0.5) return fl;
    if (diff > 0.5) return fl + 1.0;
    const half = fl * 0.5;
    if (half == @floor(half)) {
        return fl;
    }
    return fl + 1.0;
}

/// Round a float to nearest integer (ties to even), returning the same float type.
pub fn roundEven(x: anytype) -> @TypeOf(x) {
    const T = @TypeOf(x);
    if (T == f32) return roundEvenF32(x);
    if (T == f64) return roundEvenF64(x);
    @compileError("roundEven requires f32 or f64");
}

/// Round a float toward negative infinity (`floor`).
pub fn floorFloat(x: anytype) -> @TypeOf(x) {
    return @floor(x);
}

/// Round a float toward positive infinity (`ceil`).
pub fn ceilFloat(x: anytype) -> @TypeOf(x) {
    return @ceil(x);
}

/// Round a float toward zero (`trunc`).
pub fn truncFloat(x: anytype) -> @TypeOf(x) {
    return @trunc(x);
}

/// Round a float using the specified `RoundMode`, returning the same float type.
pub fn applyRoundMode(x: anytype, comptime mode: RoundMode) -> @TypeOf(x) {
    return switch (mode) {
        .Trunc => @trunc(x),
        .Round => roundEven(x),
        .Floor => @floor(x),
        .Ceil => @ceil(x),
    };
}

/// Helper dispatchers for float-to-int with explicit rounding mode.
pub fn roundCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntCastMode(Dst, @TypeOf(src), src, RoundMode.Round);
}

pub fn roundCheckedCast(comptime Dst: type, src: anytype) -> Dst? {
    return floatToIntCheckedMode(Dst, @TypeOf(src), src, RoundMode.Round);
}

pub fn roundSaturatingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntSaturatingMode(Dst, @TypeOf(src), src, RoundMode.Round);
}

pub fn roundWrappingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntWrappingMode(Dst, @TypeOf(src), src, RoundMode.Round);
}

pub fn roundOverflowingCast(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    return floatToIntOverflowingMode(Dst, @TypeOf(src), src, RoundMode.Round);
}

pub fn floorCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntCastMode(Dst, @TypeOf(src), src, RoundMode.Floor);
}

pub fn floorCheckedCast(comptime Dst: type, src: anytype) -> Dst? {
    return floatToIntCheckedMode(Dst, @TypeOf(src), src, RoundMode.Floor);
}

pub fn floorSaturatingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntSaturatingMode(Dst, @TypeOf(src), src, RoundMode.Floor);
}

pub fn floorWrappingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntWrappingMode(Dst, @TypeOf(src), src, RoundMode.Floor);
}

pub fn floorOverflowingCast(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    return floatToIntOverflowingMode(Dst, @TypeOf(src), src, RoundMode.Floor);
}

pub fn ceilCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntCastMode(Dst, @TypeOf(src), src, RoundMode.Ceil);
}

pub fn ceilCheckedCast(comptime Dst: type, src: anytype) -> Dst? {
    return floatToIntCheckedMode(Dst, @TypeOf(src), src, RoundMode.Ceil);
}

pub fn ceilSaturatingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntSaturatingMode(Dst, @TypeOf(src), src, RoundMode.Ceil);
}

pub fn ceilWrappingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntWrappingMode(Dst, @TypeOf(src), src, RoundMode.Ceil);
}

pub fn ceilOverflowingCast(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    return floatToIntOverflowingMode(Dst, @TypeOf(src), src, RoundMode.Ceil);
}

pub fn truncCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntCastMode(Dst, @TypeOf(src), src, RoundMode.Trunc);
}

pub fn truncCheckedCast(comptime Dst: type, src: anytype) -> Dst? {
    return floatToIntCheckedMode(Dst, @TypeOf(src), src, RoundMode.Trunc);
}

pub fn truncSaturatingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntSaturatingMode(Dst, @TypeOf(src), src, RoundMode.Trunc);
}

pub fn truncWrappingCast(comptime Dst: type, src: anytype) -> Dst {
    return floatToIntWrappingMode(Dst, @TypeOf(src), src, RoundMode.Trunc);
}

pub fn truncOverflowingCast(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    return floatToIntOverflowingMode(Dst, @TypeOf(src), src, RoundMode.Trunc);
}

/// Explicit typed convenience casts for common target types.
pub fn toI8(src: anytype) -> i8 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(i8, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(i8, src);
}
pub fn toI16(src: anytype) -> i16 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(i16, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(i16, src);
}
pub fn toI32(src: anytype) -> i32 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(i32, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(i32, src);
}
pub fn toI64(src: anytype) -> i64 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(i64, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(i64, src);
}
pub fn toI128(src: anytype) -> i128 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(i128, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(i128, src);
}
pub fn toIsize(src: anytype) -> isize {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(isize, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(isize, src);
}
pub fn toU8(src: anytype) -> u8 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(u8, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(u8, src);
}
pub fn toU16(src: anytype) -> u16 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(u16, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(u16, src);
}
pub fn toU32(src: anytype) -> u32 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(u32, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(u32, src);
}
pub fn toU64(src: anytype) -> u64 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(u64, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(u64, src);
}
pub fn toU128(src: anytype) -> u128 {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(u128, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(u128, src);
}
pub fn toUsize(src: anytype) -> usize {
    return if (@typeInfo(@TypeOf(src)) == .float) floatToIntCastMode(usize, @TypeOf(src), src, RoundMode.Trunc) else intToIntCast(usize, src);
}
pub fn toF32(src: anytype) -> f32 {
    return toFloatCast(f32, src);
}
pub fn toF64(src: anytype) -> f64 {
    return toFloatCast(f64, src);
}

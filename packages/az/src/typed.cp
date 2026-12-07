// Explicit typed converters and error-classified tryCast for az (crates.io/az@1.3.0)
const std = @import("std");
import { RoundMode, isRoundingWrapper, decomposeFloat } from "./float_decomp.cp";
import {
    OverflowingResult,
    intToIntChecked,
    intToIntSaturating,
    intToIntWrapping,
    intToIntOverflowing,
    intToIntStrict,
    floatToIntCheckedMode,
    floatToIntSaturatingMode,
    floatToIntWrappingMode,
    floatToIntOverflowingMode,
    floatToIntStrictMode,
} from "./int_cast.cp";
import {
    roundCast,
    floorCast,
    ceilCast,
    truncCast,
} from "./float_cast.cp";

/// Detailed error set returned by `tryCast`, distinguishing overflow direction and non-finite floats.
pub const CastError = error{
    Overflow,
    Underflow,
    Nan,
    Infinite,
};

/// Perform a checked cast returning a granular `CastError` on failure.
pub fn tryCast(comptime Dst: type, src: anytype) -> CastError!Dst {
    const Src = @TypeOf(src);
    const di = @typeInfo(Dst);

    if (di == .float) {
        if (Src == bool) return if (src) 1.0 else 0.0;
        if (@typeInfo(Src) == .int) return @floatFromInt(src);
        if (@typeInfo(Src) == .float) return @floatCast(src);
        if (comptime isRoundingWrapper(Src)) return tryCast(Dst, src.value);
        @compileError("az.tryCast: unsupported source type");
    }

    if (di == .int) {
        if (comptime isRoundingWrapper(Src)) {
            return tryFloatToIntMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return tryFloatToIntMode(Dst, Src, src, RoundMode.Trunc);
        }
        if (Src == bool) {
            return if (src) 1 else 0;
        }
        const res = intToIntOverflowing(Dst, src);
        if (!res.overflow) return res.value;
        const si = @typeInfo(Src).int;
        if (si.signedness == .signed and src < 0) {
            return CastError.Underflow;
        }
        return CastError.Overflow;
    }

    @compileError("az.tryCast: unsupported destination type");
}

fn tryFloatToIntMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> CastError!Dst {
    if (std.math.isNan(src)) return CastError.Nan;
    if (std.math.isInf(src)) return CastError.Infinite;
    if (v := floatToIntCheckedMode(Dst, SrcFloat, src, mode)) {
        return v;
    }
    return if (src < 0.0) CastError.Underflow else CastError.Overflow;
}

/// Internal dispatchers for arbitrary source (int, bool, float, or rounding wrapper) to integer `Dst`.
fn dispatchChecked(comptime Dst: type, src: anytype) -> Dst? {
    const Src = @TypeOf(src);
    if (comptime isRoundingWrapper(Src)) {
        return floatToIntCheckedMode(Dst, Src.InnerType, src.value, Src.round_mode);
    }
    if (@typeInfo(Src) == .float) {
        return floatToIntCheckedMode(Dst, Src, src, RoundMode.Trunc);
    }
    return intToIntChecked(Dst, src);
}

fn dispatchSaturating(comptime Dst: type, src: anytype) -> Dst {
    const Src = @TypeOf(src);
    if (comptime isRoundingWrapper(Src)) {
        return floatToIntSaturatingMode(Dst, Src.InnerType, src.value, Src.round_mode);
    }
    if (@typeInfo(Src) == .float) {
        return floatToIntSaturatingMode(Dst, Src, src, RoundMode.Trunc);
    }
    return intToIntSaturating(Dst, src);
}

fn dispatchWrapping(comptime Dst: type, src: anytype) -> Dst {
    const Src = @TypeOf(src);
    if (comptime isRoundingWrapper(Src)) {
        return floatToIntWrappingMode(Dst, Src.InnerType, src.value, Src.round_mode);
    }
    if (@typeInfo(Src) == .float) {
        return floatToIntWrappingMode(Dst, Src, src, RoundMode.Trunc);
    }
    return intToIntWrapping(Dst, src);
}

fn dispatchOverflowing(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    const Src = @TypeOf(src);
    if (comptime isRoundingWrapper(Src)) {
        return floatToIntOverflowingMode(Dst, Src.InnerType, src.value, Src.round_mode);
    }
    if (@typeInfo(Src) == .float) {
        return floatToIntOverflowingMode(Dst, Src, src, RoundMode.Trunc);
    }
    return intToIntOverflowing(Dst, src);
}

fn dispatchStrict(comptime Dst: type, src: anytype) -> Dst {
    const Src = @TypeOf(src);
    if (comptime isRoundingWrapper(Src)) {
        return floatToIntStrictMode(Dst, Src.InnerType, src.value, Src.round_mode);
    }
    if (@typeInfo(Src) == .float) {
        return floatToIntStrictMode(Dst, Src, src, RoundMode.Trunc);
    }
    return intToIntStrict(Dst, src);
}

// ============================================================================
// Checked typed converters (all 12 integer types)
// ============================================================================

pub fn checkedToI8(src: anytype) -> i8? {
    return dispatchChecked(i8, src);
}

pub fn checkedToI16(src: anytype) -> i16? {
    return dispatchChecked(i16, src);
}

pub fn checkedToI32(src: anytype) -> i32? {
    return dispatchChecked(i32, src);
}

pub fn checkedToI64(src: anytype) -> i64? {
    return dispatchChecked(i64, src);
}

pub fn checkedToI128(src: anytype) -> i128? {
    return dispatchChecked(i128, src);
}

pub fn checkedToIsize(src: anytype) -> isize? {
    return dispatchChecked(isize, src);
}

pub fn checkedToU8(src: anytype) -> u8? {
    return dispatchChecked(u8, src);
}

pub fn checkedToU16(src: anytype) -> u16? {
    return dispatchChecked(u16, src);
}

pub fn checkedToU32(src: anytype) -> u32? {
    return dispatchChecked(u32, src);
}

pub fn checkedToU64(src: anytype) -> u64? {
    return dispatchChecked(u64, src);
}

pub fn checkedToU128(src: anytype) -> u128? {
    return dispatchChecked(u128, src);
}

pub fn checkedToUsize(src: anytype) -> usize? {
    return dispatchChecked(usize, src);
}

// ============================================================================
// Saturating typed converters (all 12 integer types)
// ============================================================================

pub fn saturatingToI8(src: anytype) -> i8 {
    return dispatchSaturating(i8, src);
}

pub fn saturatingToI16(src: anytype) -> i16 {
    return dispatchSaturating(i16, src);
}

pub fn saturatingToI32(src: anytype) -> i32 {
    return dispatchSaturating(i32, src);
}

pub fn saturatingToI64(src: anytype) -> i64 {
    return dispatchSaturating(i64, src);
}

pub fn saturatingToI128(src: anytype) -> i128 {
    return dispatchSaturating(i128, src);
}

pub fn saturatingToIsize(src: anytype) -> isize {
    return dispatchSaturating(isize, src);
}

pub fn saturatingToU8(src: anytype) -> u8 {
    return dispatchSaturating(u8, src);
}

pub fn saturatingToU16(src: anytype) -> u16 {
    return dispatchSaturating(u16, src);
}

pub fn saturatingToU32(src: anytype) -> u32 {
    return dispatchSaturating(u32, src);
}

pub fn saturatingToU64(src: anytype) -> u64 {
    return dispatchSaturating(u64, src);
}

pub fn saturatingToU128(src: anytype) -> u128 {
    return dispatchSaturating(u128, src);
}

pub fn saturatingToUsize(src: anytype) -> usize {
    return dispatchSaturating(usize, src);
}

// ============================================================================
// Wrapping typed converters (all 12 integer types)
// ============================================================================

pub fn wrappingToI8(src: anytype) -> i8 {
    return dispatchWrapping(i8, src);
}

pub fn wrappingToI16(src: anytype) -> i16 {
    return dispatchWrapping(i16, src);
}

pub fn wrappingToI32(src: anytype) -> i32 {
    return dispatchWrapping(i32, src);
}

pub fn wrappingToI64(src: anytype) -> i64 {
    return dispatchWrapping(i64, src);
}

pub fn wrappingToI128(src: anytype) -> i128 {
    return dispatchWrapping(i128, src);
}

pub fn wrappingToIsize(src: anytype) -> isize {
    return dispatchWrapping(isize, src);
}

pub fn wrappingToU8(src: anytype) -> u8 {
    return dispatchWrapping(u8, src);
}

pub fn wrappingToU16(src: anytype) -> u16 {
    return dispatchWrapping(u16, src);
}

pub fn wrappingToU32(src: anytype) -> u32 {
    return dispatchWrapping(u32, src);
}

pub fn wrappingToU64(src: anytype) -> u64 {
    return dispatchWrapping(u64, src);
}

pub fn wrappingToU128(src: anytype) -> u128 {
    return dispatchWrapping(u128, src);
}

pub fn wrappingToUsize(src: anytype) -> usize {
    return dispatchWrapping(usize, src);
}

// ============================================================================
// Overflowing typed converters (all 12 integer types)
// ============================================================================

pub fn overflowingToI8(src: anytype) -> OverflowingResult(i8) {
    return dispatchOverflowing(i8, src);
}

pub fn overflowingToI16(src: anytype) -> OverflowingResult(i16) {
    return dispatchOverflowing(i16, src);
}

pub fn overflowingToI32(src: anytype) -> OverflowingResult(i32) {
    return dispatchOverflowing(i32, src);
}

pub fn overflowingToI64(src: anytype) -> OverflowingResult(i64) {
    return dispatchOverflowing(i64, src);
}

pub fn overflowingToI128(src: anytype) -> OverflowingResult(i128) {
    return dispatchOverflowing(i128, src);
}

pub fn overflowingToIsize(src: anytype) -> OverflowingResult(isize) {
    return dispatchOverflowing(isize, src);
}

pub fn overflowingToU8(src: anytype) -> OverflowingResult(u8) {
    return dispatchOverflowing(u8, src);
}

pub fn overflowingToU16(src: anytype) -> OverflowingResult(u16) {
    return dispatchOverflowing(u16, src);
}

pub fn overflowingToU32(src: anytype) -> OverflowingResult(u32) {
    return dispatchOverflowing(u32, src);
}

pub fn overflowingToU64(src: anytype) -> OverflowingResult(u64) {
    return dispatchOverflowing(u64, src);
}

pub fn overflowingToU128(src: anytype) -> OverflowingResult(u128) {
    return dispatchOverflowing(u128, src);
}

pub fn overflowingToUsize(src: anytype) -> OverflowingResult(usize) {
    return dispatchOverflowing(usize, src);
}

// ============================================================================
// Strict typed converters (all 12 integer types)
// ============================================================================

pub fn strictToI8(src: anytype) -> i8 {
    return dispatchStrict(i8, src);
}

pub fn strictToI16(src: anytype) -> i16 {
    return dispatchStrict(i16, src);
}

pub fn strictToI32(src: anytype) -> i32 {
    return dispatchStrict(i32, src);
}

pub fn strictToI64(src: anytype) -> i64 {
    return dispatchStrict(i64, src);
}

pub fn strictToI128(src: anytype) -> i128 {
    return dispatchStrict(i128, src);
}

pub fn strictToIsize(src: anytype) -> isize {
    return dispatchStrict(isize, src);
}

pub fn strictToU8(src: anytype) -> u8 {
    return dispatchStrict(u8, src);
}

pub fn strictToU16(src: anytype) -> u16 {
    return dispatchStrict(u16, src);
}

pub fn strictToU32(src: anytype) -> u32 {
    return dispatchStrict(u32, src);
}

pub fn strictToU64(src: anytype) -> u64 {
    return dispatchStrict(u64, src);
}

pub fn strictToU128(src: anytype) -> u128 {
    return dispatchStrict(u128, src);
}

pub fn strictToUsize(src: anytype) -> usize {
    return dispatchStrict(usize, src);
}

// ============================================================================
// Rounding typed converters (i32 / i64 / u32 / u64 / isize / usize)
// ============================================================================

pub fn roundToI32(src: anytype) -> i32 {
    return roundCast(i32, src);
}

pub fn roundToI64(src: anytype) -> i64 {
    return roundCast(i64, src);
}

pub fn roundToU32(src: anytype) -> u32 {
    return roundCast(u32, src);
}

pub fn roundToU64(src: anytype) -> u64 {
    return roundCast(u64, src);
}

pub fn floorToI32(src: anytype) -> i32 {
    return floorCast(i32, src);
}

pub fn floorToI64(src: anytype) -> i64 {
    return floorCast(i64, src);
}

pub fn floorToU32(src: anytype) -> u32 {
    return floorCast(u32, src);
}

pub fn floorToU64(src: anytype) -> u64 {
    return floorCast(u64, src);
}

pub fn ceilToI32(src: anytype) -> i32 {
    return ceilCast(i32, src);
}

pub fn ceilToI64(src: anytype) -> i64 {
    return ceilCast(i64, src);
}

pub fn ceilToU32(src: anytype) -> u32 {
    return ceilCast(u32, src);
}

pub fn ceilToU64(src: anytype) -> u64 {
    return ceilCast(u64, src);
}

pub fn truncToI32(src: anytype) -> i32 {
    return truncCast(i32, src);
}

pub fn truncToI64(src: anytype) -> i64 {
    return truncCast(i64, src);
}

pub fn truncToU32(src: anytype) -> u32 {
    return truncCast(u32, src);
}

pub fn truncToU64(src: anytype) -> u64 {
    return truncCast(u64, src);
}

/// Return the exact inclusive `[min, max]` range of integer type `T` as `i128` / `u128`.
pub fn intRangeSigned(comptime T: type) -> struct { min: i128, max: i128 } {
    return .{
        .min = @intCast(std.math.minInt(T)),
        .max = @intCast(std.math.maxInt(T)),
    };
}

/// Check if a value is representable exactly as an `f32` without rounding error.
pub fn isExactF32(val: anytype) -> bool {
    const T = @TypeOf(val);
    if (T == f32) return !std.math.isNan(val);
    if (@typeInfo(T) == .int) {
        const f: f32 = @floatFromInt(val);
        if (back := floatToIntCheckedMode(T, f32, f, RoundMode.Trunc)) {
            return back == val;
        }
        return false;
    }
    return false;
}

/// Check if a value is representable exactly as an `f64` without rounding error.
pub fn isExactF64(val: anytype) -> bool {
    const T = @TypeOf(val);
    if (T == f64) return !std.math.isNan(val);
    if (T == f32) return !std.math.isNan(val);
    if (@typeInfo(T) == .int) {
        const f: f64 = @floatFromInt(val);
        if (back := floatToIntCheckedMode(T, f64, f, RoundMode.Trunc)) {
            return back == val;
        }
        return false;
    }
    return false;
}

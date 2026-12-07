// Source: crates.io/az@1.3.0 (https://gitlab.com/tspiteri/az, MIT/Apache-2.0) | Upstream LOC: 2093 -> CP LOC: 1785 (85.3%)
// Explicit numeric casts: cast, checked_cast, strict_cast, saturating_cast,
// wrapping_cast, overflowing_cast, plus Round / Floor / Ceil / Trunc float rounding.
const std = @import("std");
import * as decomp from "./float_decomp.cp";
import * as icast from "./int_cast.cp";
import * as fcast from "./float_cast.cp";
import * as typed from "./typed.cp";

pub const CastError = typed.CastError;
pub const tryCast = typed.tryCast;
pub const isExactF32 = typed.isExactF32;
pub const isExactF64 = typed.isExactF64;
pub const checkedToI8 = typed.checkedToI8;
pub const checkedToI16 = typed.checkedToI16;
pub const checkedToI32 = typed.checkedToI32;
pub const checkedToI64 = typed.checkedToI64;
pub const checkedToI128 = typed.checkedToI128;
pub const checkedToIsize = typed.checkedToIsize;
pub const checkedToU8 = typed.checkedToU8;
pub const checkedToU16 = typed.checkedToU16;
pub const checkedToU32 = typed.checkedToU32;
pub const checkedToU64 = typed.checkedToU64;
pub const checkedToU128 = typed.checkedToU128;
pub const checkedToUsize = typed.checkedToUsize;
pub const saturatingToI8 = typed.saturatingToI8;
pub const saturatingToI16 = typed.saturatingToI16;
pub const saturatingToI32 = typed.saturatingToI32;
pub const saturatingToI64 = typed.saturatingToI64;
pub const saturatingToI128 = typed.saturatingToI128;
pub const saturatingToIsize = typed.saturatingToIsize;
pub const saturatingToU8 = typed.saturatingToU8;
pub const saturatingToU16 = typed.saturatingToU16;
pub const saturatingToU32 = typed.saturatingToU32;
pub const saturatingToU64 = typed.saturatingToU64;
pub const saturatingToU128 = typed.saturatingToU128;
pub const saturatingToUsize = typed.saturatingToUsize;
pub const wrappingToI8 = typed.wrappingToI8;
pub const wrappingToI16 = typed.wrappingToI16;
pub const wrappingToI32 = typed.wrappingToI32;
pub const wrappingToI64 = typed.wrappingToI64;
pub const wrappingToI128 = typed.wrappingToI128;
pub const wrappingToIsize = typed.wrappingToIsize;
pub const wrappingToU8 = typed.wrappingToU8;
pub const wrappingToU16 = typed.wrappingToU16;
pub const wrappingToU32 = typed.wrappingToU32;
pub const wrappingToU64 = typed.wrappingToU64;
pub const wrappingToU128 = typed.wrappingToU128;
pub const wrappingToUsize = typed.wrappingToUsize;
pub const overflowingToI8 = typed.overflowingToI8;
pub const overflowingToI16 = typed.overflowingToI16;
pub const overflowingToI32 = typed.overflowingToI32;
pub const overflowingToI64 = typed.overflowingToI64;
pub const overflowingToI128 = typed.overflowingToI128;
pub const overflowingToIsize = typed.overflowingToIsize;
pub const overflowingToU8 = typed.overflowingToU8;
pub const overflowingToU16 = typed.overflowingToU16;
pub const overflowingToU32 = typed.overflowingToU32;
pub const overflowingToU64 = typed.overflowingToU64;
pub const overflowingToU128 = typed.overflowingToU128;
pub const overflowingToUsize = typed.overflowingToUsize;
pub const strictToI8 = typed.strictToI8;
pub const strictToI16 = typed.strictToI16;
pub const strictToI32 = typed.strictToI32;
pub const strictToI64 = typed.strictToI64;
pub const strictToI128 = typed.strictToI128;
pub const strictToIsize = typed.strictToIsize;
pub const strictToU8 = typed.strictToU8;
pub const strictToU16 = typed.strictToU16;
pub const strictToU32 = typed.strictToU32;
pub const strictToU64 = typed.strictToU64;
pub const strictToU128 = typed.strictToU128;
pub const strictToUsize = typed.strictToUsize;
pub const roundToI32 = typed.roundToI32;
pub const roundToI64 = typed.roundToI64;
pub const roundToU32 = typed.roundToU32;
pub const roundToU64 = typed.roundToU64;
pub const floorToI32 = typed.floorToI32;
pub const floorToI64 = typed.floorToI64;
pub const floorToU32 = typed.floorToU32;
pub const floorToU64 = typed.floorToU64;
pub const ceilToI32 = typed.ceilToI32;
pub const ceilToI64 = typed.ceilToI64;
pub const ceilToU32 = typed.ceilToU32;
pub const ceilToU64 = typed.ceilToU64;
pub const truncToI32 = typed.truncToI32;
pub const truncToI64 = typed.truncToI64;
pub const truncToU32 = typed.truncToU32;
pub const truncToU64 = typed.truncToU64;

pub const RoundMode = decomp.RoundMode;
pub const Round = decomp.Round;
pub const Floor = decomp.Floor;
pub const Ceil = decomp.Ceil;
pub const Trunc = decomp.Trunc;
pub const Wrapping = decomp.Wrapping;
pub const OverflowingResult = icast.OverflowingResult;
pub const FloatKind = decomp.FloatKind;
pub const FloatDecomp = decomp.FloatDecomp;

pub const round = decomp.round;
pub const floor = decomp.floor;
pub const ceil = decomp.ceil;
pub const trunc = decomp.trunc;
pub const wrapping = decomp.wrapping;
pub const decomposeFloat = decomp.decomposeFloat;

pub const roundEven = fcast.roundEven;
pub const roundEvenF32 = fcast.roundEvenF32;
pub const roundEvenF64 = fcast.roundEvenF64;
pub const floorFloat = fcast.floorFloat;
pub const ceilFloat = fcast.ceilFloat;
pub const truncFloat = fcast.truncFloat;
pub const applyRoundMode = fcast.applyRoundMode;

pub const roundCast = fcast.roundCast;
pub const roundCheckedCast = fcast.roundCheckedCast;
pub const roundSaturatingCast = fcast.roundSaturatingCast;
pub const roundWrappingCast = fcast.roundWrappingCast;
pub const roundOverflowingCast = fcast.roundOverflowingCast;

pub const floorCast = fcast.floorCast;
pub const floorCheckedCast = fcast.floorCheckedCast;
pub const floorSaturatingCast = fcast.floorSaturatingCast;
pub const floorWrappingCast = fcast.floorWrappingCast;
pub const floorOverflowingCast = fcast.floorOverflowingCast;

pub const ceilCast = fcast.ceilCast;
pub const ceilCheckedCast = fcast.ceilCheckedCast;
pub const ceilSaturatingCast = fcast.ceilSaturatingCast;
pub const ceilWrappingCast = fcast.ceilWrappingCast;
pub const ceilOverflowingCast = fcast.ceilOverflowingCast;

pub const truncCast = fcast.truncCast;
pub const truncCheckedCast = fcast.truncCheckedCast;
pub const truncSaturatingCast = fcast.truncSaturatingCast;
pub const truncWrappingCast = fcast.truncWrappingCast;
pub const truncOverflowingCast = fcast.truncOverflowingCast;

pub const toI8 = fcast.toI8;
pub const toI16 = fcast.toI16;
pub const toI32 = fcast.toI32;
pub const toI64 = fcast.toI64;
pub const toI128 = fcast.toI128;
pub const toIsize = fcast.toIsize;
pub const toU8 = fcast.toU8;
pub const toU16 = fcast.toU16;
pub const toU32 = fcast.toU32;
pub const toU64 = fcast.toU64;
pub const toU128 = fcast.toU128;
pub const toUsize = fcast.toUsize;
pub const toF32 = fcast.toF32;
pub const toF64 = fcast.toF64;

/// Cast `src` to `Dst`.
/// - When `Dst` is `Wrapping(Inner)`, performs a wrapping cast.
/// - When `src` is `Round(f)`, `Floor(f)`, `Ceil(f)`, or `Trunc(f)`, applies that rounding mode.
/// - Panics in debug builds on overflow (matching upstream `az::cast`).
pub fn cast(comptime Dst: type, src: anytype) -> Dst {
    if (comptime decomp.isWrappingType(Dst)) {
        return Dst.init(wrappingCast(Dst.WrappedType, src));
    }
    const di = @typeInfo(Dst);
    if (di == .float) {
        return fcast.toFloatCast(Dst, src);
    }
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntCastMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntCastMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntCast(Dst, src);
    }
    @compileError("az.cast: unsupported destination type");
}

/// Checked cast `src` to `Dst`, returning `null` if the value does not fit or is NaN/±Inf.
/// Mirrors upstream `az::checked_cast`.
pub fn checkedCast(comptime Dst: type, src: anytype) -> Dst? {
    if (comptime decomp.isWrappingType(Dst)) {
        const Inner = Dst.WrappedType;
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            if (v := icast.floatToWrappingCheckedMode(Inner, Src.InnerType, src.value, Src.round_mode)) {
                return Dst.init(v);
            }
            return null;
        }
        if (@typeInfo(Src) == .float) {
            if (v := icast.floatToWrappingCheckedMode(Inner, Src, src, RoundMode.Trunc)) {
                return Dst.init(v);
            }
            return null;
        }
        return Dst.init(icast.intToIntWrapping(Inner, src));
    }

    const di = @typeInfo(Dst);
    if (di == .float) {
        return fcast.toFloatChecked(Dst, src);
    }
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntCheckedMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntCheckedMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntChecked(Dst, src);
    }
    @compileError("az.checkedCast: unsupported destination type");
}

/// Strict cast `src` to `Dst`: always panics on overflow, NaN, or ±Inf (even in release mode).
/// Mirrors upstream `az::strict_cast`.
pub fn strictCast(comptime Dst: type, src: anytype) -> Dst {
    if (comptime decomp.isWrappingType(Dst)) {
        return Dst.init(wrappingCast(Dst.WrappedType, src));
    }
    const di = @typeInfo(Dst);
    if (di == .float) {
        return fcast.toFloatCast(Dst, src);
    }
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntStrictMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntStrictMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntStrict(Dst, src);
    }
    @compileError("az.strictCast: unsupported destination type");
}

/// Alias for `strictCast` (mirrors upstream `az::unwrapped_cast`).
pub fn unwrappedCast(comptime Dst: type, src: anytype) -> Dst {
    return strictCast(Dst, src);
}

/// Saturating cast `src` to `Dst`, clamping out-of-range values to `[Dst.MIN, Dst.MAX]`.
/// Panics if `src` is `NaN`. Mirrors upstream `az::saturating_cast`.
pub fn saturatingCast(comptime Dst: type, src: anytype) -> Dst {
    const di = @typeInfo(Dst);
    if (di == .float) {
        return fcast.toFloatCast(Dst, src);
    }
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntSaturatingMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntSaturatingMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntSaturating(Dst, src);
    }
    @compileError("az.saturatingCast: unsupported destination type");
}

/// Wrapping cast `src` to `Dst`, returning the two's complement wrapped value.
/// Panics if `src` is `NaN` or `±Inf`. Mirrors upstream `az::wrapping_cast`.
pub fn wrappingCast(comptime Dst: type, src: anytype) -> Dst {
    const di = @typeInfo(Dst);
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntWrappingMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntWrappingMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntWrapping(Dst, src);
    }
    @compileError("az.wrappingCast: destination must be an integer type");
}

/// Overflowing cast `src` to `Dst`, returning `{ value, overflow }`.
/// Panics if `src` is `NaN` or `±Inf`. Mirrors upstream `az::overflowing_cast`.
pub fn overflowingCast(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    const di = @typeInfo(Dst);
    if (di == .int) {
        const Src = @TypeOf(src);
        if (comptime decomp.isRoundingWrapper(Src)) {
            return icast.floatToIntOverflowingMode(Dst, Src.InnerType, src.value, Src.round_mode);
        }
        if (@typeInfo(Src) == .float) {
            return icast.floatToIntOverflowingMode(Dst, Src, src, RoundMode.Trunc);
        }
        return icast.intToIntOverflowing(Dst, src);
    }
    @compileError("az.overflowingCast: destination must be an integer type");
}

/// Snake-case aliases matching exact upstream `az` function names.
pub const checked_cast = checkedCast;
pub const strict_cast = strictCast;
pub const unwrapped_cast = unwrappedCast;
pub const saturating_cast = saturatingCast;
pub const wrapping_cast = wrappingCast;
pub const overflowing_cast = overflowingCast;
pub const round_cast = roundCast;
pub const floor_cast = floorCast;
pub const ceil_cast = ceilCast;
pub const trunc_cast = truncCast;

/// Method-chaining wrapper mirroring Rust's `Az`, `CheckedAs`, `SaturatingAs`,
/// `WrappingAs`, `OverflowingAs`, and `StrictAs` traits.
pub fn Az(comptime T: type) -> type {
    return struct {
        const Self = @This();
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn az(comptime Dst: type) -> Dst {
            return cast(Dst, _.value);
        }

        pub fn checkedAs(comptime Dst: type) -> Dst? {
            return checkedCast(Dst, _.value);
        }

        pub fn strictAs(comptime Dst: type) -> Dst {
            return strictCast(Dst, _.value);
        }

        pub fn unwrappedAs(comptime Dst: type) -> Dst {
            return unwrappedCast(Dst, _.value);
        }

        pub fn saturatingAs(comptime Dst: type) -> Dst {
            return saturatingCast(Dst, _.value);
        }

        pub fn wrappingAs(comptime Dst: type) -> Dst {
            return wrappingCast(Dst, _.value);
        }

        pub fn overflowingAs(comptime Dst: type) -> OverflowingResult(Dst) {
            return overflowingCast(Dst, _.value);
        }

        pub fn roundAs(comptime Dst: type) -> Dst {
            return roundCast(Dst, _.value);
        }

        pub fn floorAs(comptime Dst: type) -> Dst {
            return floorCast(Dst, _.value);
        }

        pub fn ceilAs(comptime Dst: type) -> Dst {
            return ceilCast(Dst, _.value);
        }

        pub fn truncAs(comptime Dst: type) -> Dst {
            return truncCast(Dst, _.value);
        }
    };
}

/// Construct an `Az` method-chaining wrapper around `val`.
pub fn az(val: anytype) -> Az(@TypeOf(val)) {
    return Az(@TypeOf(val)).init(val);
}

/// Batch-cast a slice of `Src` into a destination slice of `Dst` using saturating casts.
pub fn saturatingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: []const Src) {
    const n = if (dst.len < src.len) dst.len else src.len;
    for (i of 0..n) {
        dst[i] = saturatingCast(Dst, src[i]);
    }
}

/// Batch-cast a slice of `Src` into a destination slice of `Dst` using wrapping casts.
pub fn wrappingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: []const Src) {
    const n = if (dst.len < src.len) dst.len else src.len;
    for (i of 0..n) {
        dst[i] = wrappingCast(Dst, src[i]);
    }
}

/// Batch-cast a slice of `Src` into `Dst` using checked casts; returns `false` if any element overflows.
pub fn checkedCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: []const Src) -> bool {
    const n = if (dst.len < src.len) dst.len else src.len;
    for (i of 0..n) {
        if (v := checkedCast(Dst, src[i])) {
            dst[i] = v;
        } else {
            return false;
        }
    }
    return true;
}

/// Check whether `val` fits losslessly (without overflow) in `Dst`.
pub fn fitsIn(comptime Dst: type, val: anytype) -> bool {
    return checkedCast(Dst, val) != null;
}

/// Clamp `val` into `[min_val, max_val]` in source type and then cast to `Dst`.
pub fn clampedCast(comptime Dst: type, val: anytype, min_val: @TypeOf(val), max_val: @TypeOf(val)) -> Dst {
    let clamped = val;
    if (clamped < min_val) clamped = min_val;
    if (clamped > max_val) clamped = max_val;
    return saturatingCast(Dst, clamped);
}

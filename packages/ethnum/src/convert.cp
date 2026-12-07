// Cross-type conversions (`AsU256`, `AsI256`), mixed signed/unsigned arithmetic helpers,
// and slice sum/product reductions (`ethnum::uint::convert`, `int::convert`, `uint::iter`, `int::iter`).

const std = @import("std");
import {
    TryFromIntError,
    OverflowResult,
} from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";

// ============================================================================
// Mixed `U256` + `I256` signed addition helpers (`U256::*_add_signed`)
// ============================================================================

/// Reinterpret a `U256`'s bit pattern as an `I256` (`U256::as_i256`).
pub fn u256AsI256(u: U256): I256 {
    return I256.fromU256Bits(u);
}

/// Fallibly convert an `I256` into a `U256` (`U256::try_from(I256)`).
pub fn u256TryFromI256(v: I256): TryFromIntError!U256 {
    return v.tryIntoU256();
}

/// Fallibly convert a `U256` into an `I256` (`I256::try_from(U256)`).
pub fn i256TryFromU256(v: U256): TryFromIntError!I256 {
    return I256.tryFromU256(v);
}

/// Wrapping addition of a signed `I256` to a `U256` (`U256::wrapping_add_signed`).
pub fn u256WrappingAddSigned(u: U256, rhs: I256): U256 {
    return u.wrappingAdd(rhs.asU256());
}

/// Overflowing addition of a signed `I256` to a `U256` (`U256::overflowing_add_signed`).
pub fn u256OverflowingAddSigned(u: U256, rhs: I256): OverflowResult(U256) {
    const res = u.overflowingAdd(rhs.asU256());
    return OverflowResult(U256){
        .value = res.value,
        .overflow = res.overflow != rhs.isNegative(),
    };
}

/// Checked addition of a signed `I256` to a `U256` (`U256::checked_add_signed`).
pub fn u256CheckedAddSigned(u: U256, rhs: I256): U256? {
    const res = u256OverflowingAddSigned(u, rhs);
    if (res.overflow) {
        return null;
    }
    return res.value;
}

/// Saturating addition of a signed `I256` to a `U256` (`U256::saturating_add_signed`).
pub fn u256SaturatingAddSigned(u: U256, rhs: I256): U256 {
    const res = u256OverflowingAddSigned(u, rhs);
    if (!res.overflow) {
        return res.value;
    }
    return if (rhs.isNegative()) U256.ZERO else U256.MAX;
}

// ============================================================================
// Generic `asU256` / `asI256` conversions (`ethnum::AsU256` / `ethnum::AsI256`)
// ============================================================================

/// Lossless or wrapping conversion from any primitive integer, bool, float, `U256`, or `I256`
/// into `U256` (mirrors `ethnum::AsU256::as_u256`).
pub fn asU256(val: anytype): U256 {
    const T = @TypeOf(val);
    if (T == U256) { return val; }
    if (T == I256) { return val.asU256(); }
    const info = @typeInfo(T);
    switch (info) {
        .bool => return U256.fromBool(val),
        .comptime_int => {
            if (val < 0) {
                return I256.fromNative(@intCast(val)).asU256();
            }
            return U256.fromNative(@intCast(val));
        },
        .int => |int_info| {
            if (int_info.signedness == .signed) {
                const widened: i256 = @intCast(val);
                return I256.fromNative(widened).asU256();
            }
            const widened: u256 = @intCast(val);
            return U256.fromNative(widened);
        },
        .float, .comptime_float => return U256.fromF64(@floatCast(val)),
        else => @compileError("asU256: unsupported source type"),
    }
}

/// Lossless or wrapping conversion from any primitive integer, bool, float, `U256`, or `I256`
/// into `I256` (mirrors `ethnum::AsI256::as_i256`).
pub fn asI256(val: anytype): I256 {
    const T = @TypeOf(val);
    if (T == I256) { return val; }
    if (T == U256) { return I256.fromU256Bits(val); }
    const info = @typeInfo(T);
    switch (info) {
        .bool => return I256.fromBool(val),
        .comptime_int => return I256.fromNative(@intCast(val)),
        .int => |int_info| {
            if (int_info.signedness == .signed) {
                const widened: i256 = @intCast(val);
                return I256.fromNative(widened);
            }
            const widened: u256 = @intCast(val);
            return I256.fromU256Bits(U256.fromNative(widened));
        },
        .float, .comptime_float => return I256.fromF64(@floatCast(val)),
        else => @compileError("asI256: unsupported source type"),
    }
}

// ============================================================================
// Slice reductions (`Sum` / `Product` equivalents from `uint/iter.rs`, `int/iter.rs`)
// ============================================================================

/// Sum a slice of `U256` values using wrapping addition.
pub fn sumU256(items: []const U256): U256 {
    let acc = U256.ZERO;
    for (i of 0..items.len) {
        acc = acc.wrappingAdd(items[i]);
    }
    return acc;
}

/// Checked sum of a slice of `U256` values (returns `null` on overflow).
pub fn checkedSumU256(items: []const U256): U256? {
    let acc = U256.ZERO;
    for (i of 0..items.len) {
        acc = acc.checkedAdd(items[i]) ?? return null;
    }
    return acc;
}

/// Product of a slice of `U256` values using wrapping multiplication.
pub fn productU256(items: []const U256): U256 {
    let acc = U256.ONE;
    for (i of 0..items.len) {
        acc = acc.wrappingMul(items[i]);
    }
    return acc;
}

/// Checked product of a slice of `U256` values (returns `null` on overflow).
pub fn checkedProductU256(items: []const U256): U256? {
    let acc = U256.ONE;
    for (i of 0..items.len) {
        acc = acc.checkedMul(items[i]) ?? return null;
    }
    return acc;
}

/// Sum a slice of `I256` values using wrapping addition.
pub fn sumI256(items: []const I256): I256 {
    let acc = I256.ZERO;
    for (i of 0..items.len) {
        acc = acc.wrappingAdd(items[i]);
    }
    return acc;
}

/// Checked sum of a slice of `I256` values (returns `null` on overflow).
pub fn checkedSumI256(items: []const I256): I256? {
    let acc = I256.ZERO;
    for (i of 0..items.len) {
        acc = acc.checkedAdd(items[i]) ?? return null;
    }
    return acc;
}

/// Product of a slice of `I256` values using wrapping multiplication.
pub fn productI256(items: []const I256): I256 {
    let acc = I256.ONE;
    for (i of 0..items.len) {
        acc = acc.wrappingMul(items[i]);
    }
    return acc;
}

/// Checked product of a slice of `I256` values (returns `null` on overflow).
pub fn checkedProductI256(items: []const I256): I256? {
    let acc = I256.ONE;
    for (i of 0..items.len) {
        acc = acc.checkedMul(items[i]) ?? return null;
    }
    return acc;
}

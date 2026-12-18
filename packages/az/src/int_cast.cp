// Integer-to-integer and float-to-integer cast implementations for az (crates.io/az@1.3.0)
const std = @import("std");
import {
    RoundMode,
    FloatKind,
    FloatDecomp,
    decomposeFloat,
    isRoundingWrapper,
} from "./float_decomp.cp";

/// Result of an overflowing cast: wrapped destination value plus overflow flag.
pub fn OverflowingResult(comptime Dst: type) -> type {
    return struct {
        value: Dst,
        overflow: bool,
    };
}

/// Exact overflowing cast between any two primitive integer types (or `bool` -> integer).
pub fn intToIntOverflowing(comptime Dst: type, src: anytype) -> OverflowingResult(Dst) {
    const Ov = OverflowingResult(Dst);
    const Src = @TypeOf(src);
    if (Src == bool) {
        return Ov {
            value: if (src) 1 else 0,
            overflow: false,
        };
    }

    const si = @typeInfo(Src).int;
    const di = @typeInfo(Dst).int;

    // Two's complement bit truncation / sign-or-zero extension gives the exact wrapped value.
    const wrapped: Dst = blk: {
        if (comptime si.bits == di.bits) {
            break :blk @bitCast(src);
        } else if (comptime si.bits > di.bits) {
            const SameSign = @Int(si.signedness, di.bits);
            const trunc_val: SameSign = @truncate(src);
            break :blk @bitCast(trunc_val);
        } else {
            // Widen preserving source signedness, then bitcast if signedness differs.
            const WideSame = @Int(si.signedness, di.bits);
            const widened: WideSame = @intCast(src);
            break :blk @bitCast(widened);
        }
    };

    // Determine exact mathematical overflow:
    const overflow: bool = blk: {
        if (comptime si.signedness == di.signedness) {
            if (comptime si.bits <= di.bits) {
                break :blk false;
            }
            const min_v: Src = @intCast(std.math.minInt(Dst));
            const max_v: Src = @intCast(std.math.maxInt(Dst));
            break :blk src < min_v or src > max_v;
        } else if (comptime si.signedness == .signed and di.signedness == .unsigned) {
            if (src < 0) break :blk true;
            if (comptime si.bits - 1 <= di.bits) break :blk false;
            const max_v: Src = @intCast(std.math.maxInt(Dst));
            break :blk src > max_v;
        } else {
            // unsigned -> signed
            if (comptime si.bits < di.bits) break :blk false;
            const max_v: Src = @intCast(std.math.maxInt(Dst));
            break :blk src > max_v;
        }
    };

    return Ov {
        value: wrapped,
        overflow: overflow,
    };
}

/// Saturating integer-to-integer (or `bool` -> integer) cast.
pub fn intToIntSaturating(comptime Dst: type, src: anytype) -> Dst {
    const res = intToIntOverflowing(Dst, src);
    if (!res.overflow) return res.value;
    const Src = @TypeOf(src);
    if (Src == bool) return res.value;
    const si = @typeInfo(Src).int;
    if (si.signedness == .signed and src < 0) {
        return std.math.minInt(Dst);
    }
    return std.math.maxInt(Dst);
}

/// Checked integer-to-integer (or `bool` -> integer) cast.
pub fn intToIntChecked(comptime Dst: type, src: anytype) -> Dst? {
    const res = intToIntOverflowing(Dst, src);
    if (res.overflow) return null;
    return res.value;
}

/// Wrapping integer-to-integer (or `bool` -> integer) cast.
pub fn intToIntWrapping(comptime Dst: type, src: anytype) -> Dst {
    return intToIntOverflowing(Dst, src).value;
}

/// Strict integer-to-integer cast: always panics on overflow.
pub fn intToIntStrict(comptime Dst: type, src: anytype) -> Dst {
    const res = intToIntOverflowing(Dst, src);
    if (res.overflow) {
        @panic("az.strictCast: integer overflow");
    }
    return res.value;
}

/// Default `az::cast` for integer-to-integer: asserts no overflow in debug, wraps in release.
pub fn intToIntCast(comptime Dst: type, src: anytype) -> Dst {
    const res = intToIntOverflowing(Dst, src);
    std.debug.assert(!res.overflow);
    return res.value;
}

/// Choose the unsigned/signed carrier width needed to decompose `Src` float for `Dst` integer.
fn viaUnsigned(comptime SrcFloat: type, comptime DstInt: type) -> type {
    const dbits = @bitSizeOf(DstInt);
    if (dbits > 64) return u128;
    if (SrcFloat == f64 or dbits > 32) return u64;
    return u32;
}

fn viaSigned(comptime SrcFloat: type, comptime DstInt: type) -> type {
    const dbits = @bitSizeOf(DstInt);
    if (dbits > 64) return i128;
    if (SrcFloat == f64 or dbits > 32) return i64;
    return i32;
}

/// Overflowing cast from a decomposed float into integer `Dst`.
/// Panics on NaN or Infinite (matching upstream `az::OverflowingCast` for floats).
pub fn floatToIntOverflowingMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> OverflowingResult(Dst) {
    const Ov = OverflowingResult(Dst);
    const ViaU = viaUnsigned(SrcFloat, Dst);
    const ViaI = viaSigned(SrcFloat, Dst);
    const f = decomposeFloat(SrcFloat, ViaU, src, mode);

    return switch (f.kind) {
        .Nan => @panic("az.overflowingCast: NaN"),
        .Infinite => @panic("az.overflowingCast: infinite"),
        .Overflowing => |ov| blk: {
            if (f.neg) {
                const i: ViaI = @bitCast(ov.abs);
                if (i == std.math.minInt(ViaI)) {
                    const r = intToIntOverflowing(Dst, i);
                    break :blk Ov {
                        value: r.value,
                        overflow: ov.overflow or r.overflow,
                    };
                } else if (i < 0) {
                    const w = intToIntWrapping(Dst, ov.abs);
                    const neg_w: Dst = @as(Dst, 0) -% w;
                    break :blk Ov {
                        value: neg_w,
                        overflow: true,
                    };
                } else {
                    const r = intToIntOverflowing(Dst, -i);
                    break :blk Ov {
                        value: r.value,
                        overflow: ov.overflow or r.overflow,
                    };
                }
            } else {
                const r = intToIntOverflowing(Dst, ov.abs);
                break :blk Ov {
                    value: r.value,
                    overflow: ov.overflow or r.overflow,
                };
            }
        },
    };
}

/// Checked cast from float with rounding mode to integer `Dst`.
/// Returns `null` on NaN, ±Inf, or out-of-range overflow.
pub fn floatToIntCheckedMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst? {
    const ViaU = viaUnsigned(SrcFloat, Dst);
    const ViaI = viaSigned(SrcFloat, Dst);
    const f = decomposeFloat(SrcFloat, ViaU, src, mode);

    return switch (f.kind) {
        .Nan, .Infinite => null,
        .Overflowing => |ov| blk: {
            if (ov.overflow) break :blk null;
            if (f.neg) {
                const i: ViaI = @bitCast(ov.abs);
                if (i == std.math.minInt(ViaI)) {
                    break :blk intToIntChecked(Dst, i);
                } else if (i < 0) {
                    break :blk null;
                } else {
                    break :blk intToIntChecked(Dst, -i);
                }
            } else {
                break :blk intToIntChecked(Dst, ov.abs);
            }
        },
    };
}

/// Saturating cast from float with rounding mode to integer `Dst`.
/// Panics on NaN (matching upstream `az::SaturatingCast` for floats); saturates ±Inf and out-of-range.
pub fn floatToIntSaturatingMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst {
    const ViaU = viaUnsigned(SrcFloat, Dst);
    const ViaI = viaSigned(SrcFloat, Dst);
    const f = decomposeFloat(SrcFloat, ViaU, src, mode);

    return switch (f.kind) {
        .Nan => @panic("az.saturatingCast: NaN"),
        .Infinite => if (f.neg) std.math.minInt(Dst) else std.math.maxInt(Dst),
        .Overflowing => |ov| blk: {
            if (ov.overflow) {
                break :blk if (f.neg) std.math.minInt(Dst) else std.math.maxInt(Dst);
            }
            if (f.neg) {
                const i: ViaI = @bitCast(ov.abs);
                if (i == std.math.minInt(ViaI)) {
                    break :blk intToIntSaturating(Dst, i);
                } else if (i < 0) {
                    break :blk std.math.minInt(Dst);
                } else {
                    break :blk intToIntSaturating(Dst, -i);
                }
            } else {
                break :blk intToIntSaturating(Dst, ov.abs);
            }
        },
    };
}

/// Wrapping cast from float with rounding mode to integer `Dst`.
/// Panics on NaN or ±Inf (matching upstream `az::WrappingCast` for floats).
pub fn floatToIntWrappingMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst {
    return floatToIntOverflowingMode(Dst, SrcFloat, src, mode).value;
}

/// Strict cast from float with rounding mode to integer `Dst`.
/// Panics on NaN, ±Inf, or overflow.
pub fn floatToIntStrictMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst {
    if (v := floatToIntCheckedMode(Dst, SrcFloat, src, mode)) {
        return v;
    }
    @panic("az.strictCast: float out of range or non-finite");
}

/// Default cast from float with rounding mode to integer `Dst`.
pub fn floatToIntCastMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst {
    const res = floatToIntOverflowingMode(Dst, SrcFloat, src, mode);
    std.debug.assert(!res.overflow);
    return res.value;
}

/// Checked cast from float with rounding mode to `Wrapping(Dst)`:
/// returns `null` only on NaN or ±Inf; finite overflows wrap.
pub fn floatToWrappingCheckedMode(
    comptime Dst: type,
    comptime SrcFloat: type,
    src: SrcFloat,
    comptime mode: RoundMode,
) -> Dst? {
    const ViaU = viaUnsigned(SrcFloat, Dst);
    const ViaI = viaSigned(SrcFloat, Dst);
    const f = decomposeFloat(SrcFloat, ViaU, src, mode);

    return switch (f.kind) {
        .Nan, .Infinite => null,
        .Overflowing => |ov| blk: {
            if (f.neg) {
                const i: ViaI = @bitCast(ov.abs);
                if (i == std.math.minInt(ViaI)) {
                    break :blk intToIntWrapping(Dst, i);
                } else if (i < 0) {
                    const w = intToIntWrapping(Dst, ov.abs);
                    break :blk @as(Dst, 0) -% w;
                } else {
                    break :blk intToIntWrapping(Dst, -i);
                }
            } else {
                break :blk intToIntWrapping(Dst, ov.abs);
            }
        },
    };
}

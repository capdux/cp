// Exact IEEE-754 float-to-integer bit decomposition and rounding wrappers
// Mirrors crates.io/az@1.3.0 src/int.rs Float<Uns> & Round<T>
const std = @import("std");

/// Rounding mode for floating-point to integer conversions.
pub enum RoundMode {
    /// Round toward zero (truncate fractional part). Default in `az`.
    Trunc,
    /// Round to nearest integer, with ties rounded to even (matches `az::Round`).
    Round,
    /// Round toward negative infinity (`floor`).
    Floor,
    /// Round toward positive infinity (`ceil`).
    Ceil,
}

/// Wrapper indicating round-to-nearest, ties-to-even when casting float to integer.
/// Mirrors upstream `az::Round<T>`.
pub fn Round(comptime T: type) -> type {
    return struct {
        const Self = @This();
        pub const InnerType = T;
        pub const round_mode: RoundMode = RoundMode.Round;
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn unwrap() -> T {
            return _.value;
        }
    };
}

/// Wrapper indicating round-toward-negative-infinity (`floor`) when casting float to integer.
pub fn Floor(comptime T: type) -> type {
    return struct {
        const Self = @This();
        pub const InnerType = T;
        pub const round_mode: RoundMode = RoundMode.Floor;
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn unwrap() -> T {
            return _.value;
        }
    };
}

/// Wrapper indicating round-toward-positive-infinity (`ceil`) when casting float to integer.
pub fn Ceil(comptime T: type) -> type {
    return struct {
        const Self = @This();
        pub const InnerType = T;
        pub const round_mode: RoundMode = RoundMode.Ceil;
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn unwrap() -> T {
            return _.value;
        }
    };
}

/// Wrapper indicating explicit round-toward-zero (`trunc`) when casting float to integer.
pub fn Trunc(comptime T: type) -> type {
    return struct {
        const Self = @This();
        pub const InnerType = T;
        pub const round_mode: RoundMode = RoundMode.Trunc;
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn unwrap() -> T {
            return _.value;
        }
    };
}

/// Wrapper indicating wrapping destination semantics (mirrors `core::num::Wrapping<T>`).
pub fn Wrapping(comptime T: type) -> type {
    return struct {
        const Self = @This();
        pub const WrappedType = T;
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn unwrap() -> T {
            return _.value;
        }
    };
}

/// Convenience constructors for rounding wrappers.
pub fn round(val: anytype) -> Round(@TypeOf(val)) {
    return Round(@TypeOf(val)).init(val);
}

pub fn floor(val: anytype) -> Floor(@TypeOf(val)) {
    return Floor(@TypeOf(val)).init(val);
}

pub fn ceil(val: anytype) -> Ceil(@TypeOf(val)) {
    return Ceil(@TypeOf(val)).init(val);
}

pub fn trunc(val: anytype) -> Trunc(@TypeOf(val)) {
    return Trunc(@TypeOf(val)).init(val);
}

pub fn wrapping(val: anytype) -> Wrapping(@TypeOf(val)) {
    return Wrapping(@TypeOf(val)).init(val);
}

/// Classification of a decomposed floating-point value.
pub fn FloatKind(comptime Uns: type) -> type {
    return union(enum) {
        Nan,
        Infinite,
        Overflowing: struct {
            abs: Uns,
            overflow: bool,
        },
    };
}

/// Sign + magnitude decomposition of an IEEE-754 float into an unsigned integer carrier `Uns`.
pub fn FloatDecomp(comptime Uns: type) -> type {
    return struct {
        neg: bool,
        kind: FloatKind(Uns),
    };
}

/// Decompose an `f32` or `f64` into sign + unsigned magnitude `Dst` using the specified `RoundMode`.
/// Exact bit-level algorithm mirroring upstream `az/src/int.rs` `from_for_float!`.
pub fn decomposeFloat(comptime Src: type, comptime Dst: type, src: Src, comptime mode: RoundMode) -> FloatDecomp(Dst) {
    const Res = FloatDecomp(Dst);
    const Kind = FloatKind(Dst);
    const Uns = if (Src == f32) u32 else if (Src == f64) u64 else @compileError("Expected f32 or f64");
    const PREC: i32 = if (Src == f32) 24 else 53;
    const SRC_NBITS: i32 = @bitSizeOf(Src);
    const DST_NBITS: i32 = @bitSizeOf(Dst);
    const MANT_NBITS: i32 = PREC - 1;
    const EXP_NBITS: i32 = SRC_NBITS - MANT_NBITS - 1;
    const EXP_BIAS: i32 = (@as(i32, 1) << @intCast(EXP_NBITS - 1)) - 1;

    const all_ones: Uns = ~@as(Uns, 0);
    const SIGN_MASK: Uns = ~(all_ones >> 1);
    const MANT_MASK: Uns = ~(all_ones << @intCast(MANT_NBITS));
    const EXP_MASK: Uns = ~(SIGN_MASK | MANT_MASK);

    const u: Uns = @bitCast(src);
    const neg: bool = (u & SIGN_MASK) != 0;
    const biased_exp: Uns = u & EXP_MASK;
    const mant_bits: Uns = u & MANT_MASK;

    if (biased_exp == EXP_MASK) {
        if (mant_bits == 0) {
            return Res { neg: neg, kind: Kind.Infinite };
        }
        return Res { neg: neg, kind: Kind.Nan };
    }

    // Exact zero (+0.0 or -0.0)
    if (biased_exp == 0 and mant_bits == 0) {
        return Res {
            neg: neg,
            kind: Kind { .Overflowing = .{ .abs = 0, .overflow = false } },
        };
    }

    const shift: i32 = @as(i32, @intCast(biased_exp >> @intCast(MANT_NBITS))) - (EXP_BIAS + MANT_NBITS);

    if (mode == RoundMode.Trunc) {
        if (shift < -MANT_NBITS) {
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = 0, .overflow = false } },
            };
        }
        if (shift >= DST_NBITS) {
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = 0, .overflow = true } },
            };
        }
        let significand: Dst = @intCast(mant_bits);
        significand |= @as(Dst, 1) << @intCast(MANT_NBITS);
        if (shift < 0) {
            const right: std.math.Log2Int(Dst) = @intCast(-shift);
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = significand >> right, .overflow = false } },
            };
        } else {
            const left: std.math.Log2Int(Dst) = @intCast(shift);
            const wrapped = significand << left;
            const overflow = (wrapped >> left) != significand;
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = wrapped, .overflow = overflow } },
            };
        }
    }

    if (mode == RoundMode.Round) {
        if (shift < -MANT_NBITS - 1) {
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = 0, .overflow = false } },
            };
        }
        if (shift >= DST_NBITS) {
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = 0, .overflow = true } },
            };
        }
        let significand: Dst = @intCast(mant_bits);
        significand |= @as(Dst, 1) << @intCast(MANT_NBITS);
        if (shift < 0) {
            const right: i32 = -shift;
            const round_shift: std.math.Log2Int(Dst) = @intCast(right - 1);
            const round_bit: Dst = @as(Dst, 1) << round_shift;
            // Exact ties-to-even condition from upstream az:
            // round up iff round_bit is set AND (sticky bits != 0 OR lsb is odd)
            const tie_or_above = (significand & round_bit) != 0;
            const mask_3rb: Dst = (round_bit *% @as(Dst, 3)) -% @as(Dst, 1);
            if (tie_or_above and (significand & mask_3rb) != 0) {
                significand +%= round_bit;
            }
            const right_u: std.math.Log2Int(Dst) = @intCast(right);
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = significand >> right_u, .overflow = false } },
            };
        } else {
            const left: std.math.Log2Int(Dst) = @intCast(shift);
            const wrapped = significand << left;
            const overflow = (wrapped >> left) != significand;
            return Res {
                neg: neg,
                kind: Kind { .Overflowing = .{ .abs = wrapped, .overflow = overflow } },
            };
        }
    }

    // Floor (round away from zero if neg and has fractional part)
    // Ceil (round away from zero if !neg and has fractional part)
    const round_away = (mode == RoundMode.Floor and neg) or (mode == RoundMode.Ceil and !neg);

    if (shift < -MANT_NBITS) {
        // 0 < |src| < 1 (subnormal or small normal)
        const abs_val: Dst = if (round_away) 1 else 0;
        return Res {
            neg: neg,
            kind: Kind { .Overflowing = .{ .abs = abs_val, .overflow = false } },
        };
    }

    if (shift >= DST_NBITS) {
        return Res {
            neg: neg,
            kind: Kind { .Overflowing = .{ .abs = 0, .overflow = true } },
        };
    }

    let significand: Dst = @intCast(mant_bits);
    significand |= @as(Dst, 1) << @intCast(MANT_NBITS);
    if (shift < 0) {
        const right: std.math.Log2Int(Dst) = @intCast(-shift);
        const frac_mask: Dst = (@as(Dst, 1) << right) - @as(Dst, 1);
        const has_frac = (significand & frac_mask) != 0;
        let q: Dst = significand >> right;
        if (has_frac and round_away) {
            q +%= @as(Dst, 1);
        }
        return Res {
            neg: neg,
            kind: Kind { .Overflowing = .{ .abs = q, .overflow = false } },
        };
    } else {
        const left: std.math.Log2Int(Dst) = @intCast(shift);
        const wrapped = significand << left;
        const overflow = (wrapped >> left) != significand;
        return Res {
            neg: neg,
            kind: Kind { .Overflowing = .{ .abs = wrapped, .overflow = overflow } },
        };
    }
}

/// Detect whether a type is one of our rounding wrappers (`Round`, `Floor`, `Ceil`, `Trunc`).
pub fn isRoundingWrapper(comptime T: type) -> bool {
    return switch (@typeInfo(T)) {
        .@"struct" => @hasDecl(T, "round_mode") and @hasDecl(T, "InnerType"),
        else => false,
    };
}

/// Detect whether a type is `Wrapping(Inner)`.
pub fn isWrappingType(comptime T: type) -> bool {
    return switch (@typeInfo(T)) {
        .@"struct" => @hasDecl(T, "WrappedType"),
        else => false,
    };
}

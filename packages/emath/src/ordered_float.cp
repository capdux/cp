// packages/emath/src/ordered_float.cp — Total-order & hashable float wrappers (emath::OrderedFloat)
const std = @import("std");

/// Ordering result for total float comparison.
pub enum FloatOrder {
    Less,
    Equal,
    Greater,
}

/// Canonicalize `f32` bits for total equality and hashing (`-0.0 == +0.0`, all NaNs equal).
pub fn canonicalF32Bits(v: f32): u32 {
    if (std.math.isNan(v)) return 0x7FC0_0000;
    if (v == 0.0) return 0;
    return @bitCast(v);
}

/// Canonicalize `f64` bits for total equality and hashing (`-0.0 == +0.0`, all NaNs equal).
pub fn canonicalF64Bits(v: f64): u64 {
    if (std.math.isNan(v)) return 0x7FF8_0000_0000_0000;
    if (v == 0.0) return 0;
    return @bitCast(v);
}

/// Total ordering of `f32` where `-0.0 == +0.0` and `NaN` sorts greater than `+inf`.
pub fn cmpF32Total(a: f32, b: f32): FloatOrder {
    const a_nan = std.math.isNan(a);
    const b_nan = std.math.isNan(b);
    if (a_nan and b_nan) return .Equal;
    if (a_nan) return .Greater;
    if (b_nan) return .Less;
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}

/// Total ordering of `f64` where `-0.0 == +0.0` and `NaN` sorts greater than `+inf`.
pub fn cmpF64Total(a: f64, b: f64): FloatOrder {
    const a_nan = std.math.isNan(a);
    const b_nan = std.math.isNan(b);
    if (a_nan and b_nan) return .Equal;
    if (a_nan) return .Greater;
    if (b_nan) return .Less;
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}

/// Generic totally-ordered, hashable float wrapper (`emath::OrderedFloat<T>`).
pub fn OrderedFloat(comptime T: type): type {
    return struct {
        const Self = @This();
        pub value: T,

        pub static fn init(v: T): Self {
            return Self{ .value = v };
        }

        pub fn intoInner(): T {
            return _.value;
        }

        pub fn isNan(): bool {
            return std.math.isNan(_.value);
        }

        pub fn isFinite(): bool {
            return std.math.isFinite(_.value);
        }

        pub fn isInfinite(): bool {
            return std.math.isInf(_.value);
        }

        pub fn cmp(other: Self): FloatOrder {
            if (T == f32) return cmpF32Total(_.value, other.value);
            return cmpF64Total(@floatCast(_.value), @floatCast(other.value));
        }

        pub fn eq(other: Self): bool {
            return _.cmp(other) == .Equal;
        }

        pub fn lt(other: Self): bool {
            return _.cmp(other) == .Less;
        }

        pub fn le(other: Self): bool {
            const o = _.cmp(other);
            return o == .Less or o == .Equal;
        }

        pub fn gt(other: Self): bool {
            return _.cmp(other) == .Greater;
        }

        pub fn ge(other: Self): bool {
            const o = _.cmp(other);
            return o == .Greater or o == .Equal;
        }

        pub fn min(other: Self): Self {
            return if (_.le(other)) _ else other;
        }

        pub fn max(other: Self): Self {
            return if (_.ge(other)) _ else other;
        }

        pub fn hash(): u64 {
            if (T == f32) {
                const bits: u64 = @as(u64, canonicalF32Bits(_.value));
                return bits *% 0x9E3779B97F4A7C15;
            }
            const bits = canonicalF64Bits(@floatCast(_.value));
            return bits *% 0x9E3779B97F4A7C15;
        }

        pub fn add(other: Self): Self { return Self{ .value = _.value + other.value }; }
        pub fn sub(other: Self): Self { return Self{ .value = _.value - other.value }; }
        pub fn mul(other: Self): Self { return Self{ .value = _.value * other.value }; }
        pub fn div(other: Self): Self { return Self{ .value = _.value / other.value }; }
        pub fn neg(): Self { return Self{ .value = -_.value }; }
    };
}

pub const OrderedF32 = OrderedFloat(f32);
pub const OrderedF64 = OrderedFloat(f64);

/// Helper to construct `OrderedF32`.
pub fn ordF32(v: f32): OrderedF32 {
    return OrderedF32.init(v);
}

/// Helper to construct `OrderedF64`.
pub fn ordF64(v: f64): OrderedF64 {
    return OrderedF64.init(v);
}

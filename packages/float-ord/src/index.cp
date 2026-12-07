// Source: crates.io/float-ord@0.3.2 (https://github.com/notriddle/rust-float-ord, MIT / Apache-2.0) | Upstream LOC: 75 -> CP LOC: 81 (108.0%)
// Order floating point numbers into this total ordering:
//   NaN | -Infinity | x < 0 | -0 | +0 | x > 0 | +Infinity | NaN

const std = @import("std");

/// Total ordering wrapper for IEEE 754 floating-point values (`f32` and `f64`).
/// Maps float bit patterns into a monotonically ordered unsigned integer key
/// so equality, total ordering, hashing, and sorting are consistent.
pub fn FloatOrd(comptime T: type): type {
    const IntType = switch (T) {
        f32 => u32,
        f64 => u64,
        else => @compileError("FloatOrd only supports f32 and f64"),
    };
    const bits: usize = @bitSizeOf(IntType);

    return struct {
        const Self = @This();

        /// Wrapped floating-point value.
        value: T,

        /// Construct a new FloatOrd wrapper.
        pub static fn init(value: T): Self {
            return Self { value: value };
        }

        /// Convert float bits to an order-preserving unsigned integer key.
        pub fn convert(): IntType {
            const u: IntType = @bitCast(_.value);
            const sign_bit: IntType = @as(IntType, 1) << (bits - 1);
            if ((u & sign_bit) == 0) {
                return u | sign_bit;
            }
            return ~u;
        }

        /// Total equality based on order-preserving bit conversion.
        pub fn eql(other: Self): bool {
            return _.convert() == other.convert();
        }

        /// Total three-way comparison.
        pub fn cmp(other: Self): std.math.Order {
            return std.math.order(_.convert(), other.convert());
        }

        /// Less-than comparison under total float ordering.
        pub fn lt(other: Self): bool {
            return _.convert() < other.convert();
        }

        /// Less-than-or-equal comparison under total float ordering.
        pub fn le(other: Self): bool {
            return _.convert() <= other.convert();
        }

        /// Hash the order-preserving bit representation into any Zig hasher.
        pub fn hash(hasher: anytype) {
            const key = _.convert();
            std.hash.autoHash(hasher, key);
        }
    };
}

/// Convenience alias for `FloatOrd(f32)`.
pub const FloatOrd32 = FloatOrd(f32);

/// Convenience alias for `FloatOrd(f64)`.
pub const FloatOrd64 = FloatOrd(f64);

/// Sort a slice of `f32` or `f64` values in place without heap allocation.
pub fn sort(comptime T: type, v: []T) {
    const Ctx = struct {
        pub static fn lessThan(_: void, a: T, b: T): bool {
            return FloatOrd(T).init(a).lt(FloatOrd(T).init(b));
        }
    };
    std.sort.pdq(T, v, {}, Ctx.lessThan);
}

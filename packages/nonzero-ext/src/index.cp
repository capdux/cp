// Source: crates.io/nonzero_ext@0.3.0 (https://github.com/antifuchs/nonzero_ext, Apache-2.0) | Upstream LOC: 344 -> CP LOC: 320 (93.0%)
// Generic non-zero integer types, NonZeroAble conversions, and compile-time checked constructors.

const std = @import("std");
import * as literals_mod from "./literals.cp";

pub const NonZeroLiteral = literals_mod.NonZeroLiteral;
pub const assertIntegerType = literals_mod.assertIntegerType;

/// Generic non-zero integer wrapper type guaranteeing `value != 0`.
pub fn NonZero(comptime T: type): type {
    assertIntegerType(T);
    return struct {
        value: T,

        pub const Primitive = T;
        pub const MIN_POSITIVE: @This() = @This(){ value: 1 };

        /// Creates a new non-zero integer if `n != 0`, otherwise returns `null`.
        pub static fn init(n: T): @This()? {
            if (n == 0) return null;
            return @This(){ value: n };
        }

        /// Creates a new non-zero integer without runtime checks (asserts in debug mode).
        pub static fn initUnchecked(n: T): @This() {
            std.debug.assert(n != 0);
            return @This(){ value: n };
        }

        /// Compile-time checked constructor equivalent to Rust's `nonzero!(n)`.
        pub static fn fromComptime(comptime n: T): @This() {
            const lit = NonZeroLiteral(T).init(n);
            return @This(){ value: lit.get() };
        }

        /// Creates a non-zero integer from a validated `NonZeroLiteral(T)`.
        pub static fn fromLiteral(lit: NonZeroLiteral(T)): @This() {
            return @This(){ value: lit.get() };
        }

        /// Returns the underlying primitive integer value.
        pub fn get(): T {
            return _.value;
        }

        /// Equality comparison between two non-zero integers.
        pub fn eql(other: @This()): bool {
            return _.value == other.value;
        }

        /// Ordering comparison between two non-zero integers.
        pub fn order(other: @This()): std.math.Order {
            return std.math.order(_.value, other.value);
        }

        /// Count the number of set bits in the underlying value.
        pub fn countOnes(): u32 {
            return @intCast(@popCount(_.value));
        }

        /// Count leading zero bits in the underlying value.
        pub fn leadingZeros(): u32 {
            return @intCast(@clz(_.value));
        }

        /// Count trailing zero bits in the underlying value.
        pub fn trailingZeros(): u32 {
            return @intCast(@ctz(_.value));
        }

        /// Checked addition returning `null` on overflow or if the result would be zero.
        pub fn checkedAdd(rhs: T): @This()? {
            const res = std.math.add(T, _.value, rhs) catch return null;
            return @This().init(res);
        }

        /// Checked subtraction returning `null` on overflow or if the result would be zero.
        pub fn checkedSub(rhs: T): @This()? {
            const res = std.math.sub(T, _.value, rhs) catch return null;
            return @This().init(res);
        }

        /// Checked multiplication with another `NonZero(T)`, returning `null` on overflow.
        pub fn checkedMul(rhs: @This()): @This()? {
            const res = std.math.mul(T, _.value, rhs.value) catch return null;
            return @This().init(res);
        }

        /// Saturating addition (clamps at maxInt/minInt; for unsigned always non-zero).
        pub fn saturatingAdd(rhs: T): @This()? {
            const sum = _.value +| rhs;
            return @This().init(sum);
        }

        /// Saturating multiplication with another `NonZero(T)`.
        pub fn saturatingMul(rhs: @This()): @This() {
            const prod = _.value *| rhs.value;
            return @This(){ value: prod };
        }

        /// Return true if the underlying unsigned value is a power of two.
        pub fn isPowerOfTwo(): bool {
            if (@typeInfo(T).int.signedness == .signed) {
                return _.value > 0 && (_.value & (_.value - 1)) == 0;
            }
            return (_.value & (_.value - 1)) == 0;
        }

        /// Checked absolute value for signed or unsigned integers.
        pub fn checkedAbs(): @This()? {
            if (@typeInfo(T).int.signedness == .unsigned) {
                return @This(){ value: _.value };
            }
            if (_.value == std.math.minInt(T)) return null;
            const v: T = if (_.value < 0) -_.value else _.value;
            return @This(){ value: v };
        }
    };
}

// Concrete NonZero unsigned integer types (matching Rust std::num::NonZeroU*)
pub const NonZeroU8 = NonZero(u8);
pub const NonZeroU16 = NonZero(u16);
pub const NonZeroU32 = NonZero(u32);
pub const NonZeroU64 = NonZero(u64);
pub const NonZeroU128 = NonZero(u128);
pub const NonZeroUsize = NonZero(usize);

// Concrete NonZero signed integer types (matching Rust std::num::NonZeroI*)
pub const NonZeroI8 = NonZero(i8);
pub const NonZeroI16 = NonZero(i16);
pub const NonZeroI32 = NonZero(i32);
pub const NonZeroI64 = NonZero(i64);
pub const NonZeroI128 = NonZero(i128);
pub const NonZeroIsize = NonZero(isize);

/// Generic conversion equivalent to `NonZeroAble::into_nonzero`.
pub fn intoNonZero(comptime T: type, n: T): NonZero(T)? {
    return NonZero(T).init(n);
}

/// Deprecated alias matching `NonZeroAble::as_nonzero`.
pub fn asNonZero(comptime T: type, n: T): NonZero(T)? {
    return intoNonZero(T, n);
}

/// Generic unchecked conversion equivalent to `NonZeroAble::into_nonzero_unchecked`.
pub fn intoNonZeroUnchecked(comptime T: type, n: T): NonZero(T) {
    return NonZero(T).initUnchecked(n);
}

/// Deprecated alias matching `NonZeroAble::as_nonzero_unchecked`.
pub fn asNonZeroUnchecked(comptime T: type, n: T): NonZero(T) {
    return intoNonZeroUnchecked(T, n);
}

/// Compile-time checked constructor equivalent to the `nonzero!` macro.
pub fn nonzero(comptime T: type, comptime n: T): NonZero(T) {
    return NonZero(T).fromComptime(n);
}

/// Filter a slice of integers, writing all non-zero elements into `out` and returning count.
pub fn filterNonZeros(comptime T: type, input: []const T, out: []NonZero(T)): usize {
    let count: usize = 0;
    for (v of input) {
        if (nz := NonZero(T).init(v)) {
            if (count < out.len) {
                out[count] = nz;
                count += 1;
            }
        }
    }
    return count;
}

/// Check whether all elements in a slice are non-zero.
pub fn allNonZero(comptime T: type, input: []const T): bool {
    for (v of input) {
        if (v == 0) return false;
    }
    return true;
}

/// Count how many non-zero elements are present in a slice.
pub fn countNonZero(comptime T: type, input: []const T): usize {
    let count: usize = 0;
    for (v of input) {
        if (v != 0) count += 1;
    }
    return count;
}

// Per-type runtime convenience constructors
pub fn nzU8(n: u8): NonZeroU8? {
    return NonZeroU8.init(n);
}

pub fn nzU16(n: u16): NonZeroU16? {
    return NonZeroU16.init(n);
}

pub fn nzU32(n: u32): NonZeroU32? {
    return NonZeroU32.init(n);
}

pub fn nzU64(n: u64): NonZeroU64? {
    return NonZeroU64.init(n);
}

pub fn nzU128(n: u128): NonZeroU128? {
    return NonZeroU128.init(n);
}

pub fn nzUsize(n: usize): NonZeroUsize? {
    return NonZeroUsize.init(n);
}

pub fn nzI8(n: i8): NonZeroI8? {
    return NonZeroI8.init(n);
}

pub fn nzI16(n: i16): NonZeroI16? {
    return NonZeroI16.init(n);
}

pub fn nzI32(n: i32): NonZeroI32? {
    return NonZeroI32.init(n);
}

pub fn nzI64(n: i64): NonZeroI64? {
    return NonZeroI64.init(n);
}

pub fn nzI128(n: i128): NonZeroI128? {
    return NonZeroI128.init(n);
}

pub fn nzIsize(n: isize): NonZeroIsize? {
    return NonZeroIsize.init(n);
}

// Per-type compile-time checked literal constructors
pub fn comptimeU8(comptime n: u8): NonZeroU8 {
    return NonZeroU8.fromComptime(n);
}

pub fn comptimeU16(comptime n: u16): NonZeroU16 {
    return NonZeroU16.fromComptime(n);
}

pub fn comptimeU32(comptime n: u32): NonZeroU32 {
    return NonZeroU32.fromComptime(n);
}

pub fn comptimeU64(comptime n: u64): NonZeroU64 {
    return NonZeroU64.fromComptime(n);
}

pub fn comptimeU128(comptime n: u128): NonZeroU128 {
    return NonZeroU128.fromComptime(n);
}

pub fn comptimeUsize(comptime n: usize): NonZeroUsize {
    return NonZeroUsize.fromComptime(n);
}

pub fn comptimeI8(comptime n: i8): NonZeroI8 {
    return NonZeroI8.fromComptime(n);
}

pub fn comptimeI16(comptime n: i16): NonZeroI16 {
    return NonZeroI16.fromComptime(n);
}

pub fn comptimeI32(comptime n: i32): NonZeroI32 {
    return NonZeroI32.fromComptime(n);
}

pub fn comptimeI64(comptime n: i64): NonZeroI64 {
    return NonZeroI64.fromComptime(n);
}

pub fn comptimeI128(comptime n: i128): NonZeroI128 {
    return NonZeroI128.fromComptime(n);
}

pub fn comptimeIsize(comptime n: isize): NonZeroIsize {
    return NonZeroIsize.fromComptime(n);
}

// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Numeric upper and lower bound traits (`Bounded`, `LowerBounded`, `UpperBounded`)
/// and exact primitive numeric range constants.
///
/// Mirrors `num-traits/src/bounds.rs` (v0.2.19).

import { Wrapping, FEATURE_I128 } from "./identities.cp";

// ============================================================================
// Exact Primitive Numeric Bound Constants
// ============================================================================

/// Minimum value of `u8` (`0`).
pub const U8_MIN: u8 = 0;
/// Maximum value of `u8` (`255`).
pub const U8_MAX: u8 = 255;

/// Minimum value of `u16` (`0`).
pub const U16_MIN: u16 = 0;
/// Maximum value of `u16` (`65535`).
pub const U16_MAX: u16 = 65535;

/// Minimum value of `u32` (`0`).
pub const U32_MIN: u32 = 0;
/// Maximum value of `u32` (`4294967295`).
pub const U32_MAX: u32 = 4294967295;

/// Minimum value of `u64` (`0`).
pub const U64_MIN: u64 = 0;
/// Maximum value of `u64` (`18446744073709551615`).
pub const U64_MAX: u64 = ~(0 as u64);

/// Minimum value of `usize` (`0`).
pub const USIZE_MIN: usize = 0;
/// Maximum value of `usize`.
pub const USIZE_MAX: usize = ~(0 as usize);

/// Minimum value of `u128` (`0`).
@cfg(FEATURE_I128)
pub const U128_MIN: u128 = 0;
/// Maximum value of `u128` (`2^128 - 1`).
@cfg(FEATURE_I128)
pub const U128_MAX: u128 = ~(0 as u128);

/// Minimum value of `i8` (`-128`).
pub const I8_MIN: i8 = -128;
/// Maximum value of `i8` (`127`).
pub const I8_MAX: i8 = 127;

/// Minimum value of `i16` (`-32768`).
pub const I16_MIN: i16 = -32768;
/// Maximum value of `i16` (`32767`).
pub const I16_MAX: i16 = 32767;

/// Minimum value of `i32` (`-2147483648`).
pub const I32_MIN: i32 = -2147483647 - 1;
/// Maximum value of `i32` (`2147483647`).
pub const I32_MAX: i32 = 2147483647;

/// Minimum value of `i64` (`-9223372036854775808`).
pub const I64_MIN: i64 = -9223372036854775807 - 1;
/// Maximum value of `i64` (`9223372036854775807`).
pub const I64_MAX: i64 = 9223372036854775807;

/// Minimum value of `isize`.
pub const ISIZE_MIN: isize = std.math.minInt(isize);
/// Maximum value of `isize`.
pub const ISIZE_MAX: isize = std.math.maxInt(isize);

/// Minimum value of `i128` (`-2^127`).
@cfg(FEATURE_I128)
pub const I128_MIN: i128 = std.math.minInt(i128);
/// Maximum value of `i128` (`2^127 - 1`).
@cfg(FEATURE_I128)
pub const I128_MAX: i128 = std.math.maxInt(i128);

/// Largest finite `f32` value (`3.40282347e+38`).
pub const F32_MAX: f32 = std.math.floatMax(f32);
/// Smallest finite `f32` value (`-3.40282347e+38`).
pub const F32_MIN: f32 = -std.math.floatMax(f32);
/// Smallest positive normal `f32` value (`1.17549435e-38`).
pub const F32_MIN_POSITIVE: f32 = std.math.floatMin(f32);
/// Machine epsilon for `f32` (`1.19209290e-07`).
pub const F32_EPSILON: f32 = std.math.floatEps(f32);

/// Largest finite `f64` value (`1.7976931348623157e+308`).
pub const F64_MAX: f64 = std.math.floatMax(f64);
/// Smallest finite `f64` value (`-1.7976931348623157e+308`).
pub const F64_MIN: f64 = -std.math.floatMax(f64);
/// Smallest positive normal `f64` value (`2.2250738585072014e-308`).
pub const F64_MIN_POSITIVE: f64 = std.math.floatMin(f64);
/// Machine epsilon for `f64` (`2.2204460492503131e-16`).
pub const F64_EPSILON: f64 = std.math.floatEps(f64);

// ============================================================================
// Bounded, LowerBounded, UpperBounded Traits
// ============================================================================

/// Numbers which have upper and lower bounds.
pub trait Bounded {
    /// Returns the smallest finite number this type can represent.
    static fn min_value(): Self;
    /// Returns the largest finite number this type can represent.
    static fn max_value(): Self;
}

/// Numbers which have lower bounds.
pub trait LowerBounded {
    /// Returns the smallest finite number this type can represent.
    static fn min_value(): Self;
}

/// Numbers which have upper bounds.
pub trait UpperBounded {
    /// Returns the largest finite number this type can represent.
    static fn max_value(): Self;
}

// ============================================================================
// Migrated Rust Macros (`bounded_impl!`, `for_each_tuple!`, `bounded_tuple!`)
// ============================================================================

/// Ported from Rust `macro_rules! bounded_impl!` (`num-traits/src/bounds.rs`).
/// Returns the minimum finite representable value of primitive numeric type `T`.
pub fn boundedMin(comptime T: type): T {
    if (T == f32) { return F32_MIN; }
    if (T == f64) { return F64_MIN; }
    return std.math.minInt(T);
}

/// Ported from Rust `macro_rules! bounded_impl!` (`num-traits/src/bounds.rs`).
/// Returns the maximum finite representable value of primitive numeric type `T`.
pub fn boundedMax(comptime T: type): T {
    if (T == f32) { return F32_MAX; }
    if (T == f64) { return F64_MAX; }
    return std.math.maxInt(T);
}

/// Bounded pair tuple mirroring `impl<A: Bounded, B: Bounded> Bounded for (A, B)`.
/// Ported from Rust `macro_rules! for_each_tuple_!`, `for_each_tuple!`, and `bounded_tuple!`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundedPair<A, B> {
    /// First bounded element.
    pub first: A,
    /// Second bounded element.
    pub second: B,

    /// Returns `(A::min_value(), B::min_value())`.
    pub static fn minValue(): BoundedPair<A, B> {
        return BoundedPair<A, B>{
            first: boundedMin(A),
            second: boundedMin(B),
        };
    }

    /// Returns `(A::max_value(), B::max_value())`.
    pub static fn maxValue(): BoundedPair<A, B> {
        return BoundedPair<A, B>{
            first: boundedMax(A),
            second: boundedMax(B),
        };
    }
}

/// Bounded triple tuple mirroring `impl<A, B, C> Bounded for (A, B, C)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundedTriple<A, B, C> {
    /// First bounded element.
    pub first: A,
    /// Second bounded element.
    pub second: B,
    /// Third bounded element.
    pub third: C,

    /// Returns `(A::min_value(), B::min_value(), C::min_value())`.
    pub static fn minValue(): BoundedTriple<A, B, C> {
        return BoundedTriple<A, B, C>{
            first: boundedMin(A),
            second: boundedMin(B),
            third: boundedMin(C),
        };
    }

    /// Returns `(A::max_value(), B::max_value(), C::max_value())`.
    pub static fn maxValue(): BoundedTriple<A, B, C> {
        return BoundedTriple<A, B, C>{
            first: boundedMax(A),
            second: boundedMax(B),
            third: boundedMax(C),
        };
    }
}

/// Bounded quad tuple mirroring `impl<A, B, C, D> Bounded for (A, B, C, D)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundedQuad<A, B, C, D> {
    /// First bounded element.
    pub first: A,
    /// Second bounded element.
    pub second: B,
    /// Third bounded element.
    pub third: C,
    /// Fourth bounded element.
    pub fourth: D,

    /// Returns `(A::min_value(), B::min_value(), C::min_value(), D::min_value())`.
    pub static fn minValue(): BoundedQuad<A, B, C, D> {
        return BoundedQuad<A, B, C, D>{
            first: boundedMin(A),
            second: boundedMin(B),
            third: boundedMin(C),
            fourth: boundedMin(D),
        };
    }

    /// Returns `(A::max_value(), B::max_value(), C::max_value(), D::max_value())`.
    pub static fn maxValue(): BoundedQuad<A, B, C, D> {
        return BoundedQuad<A, B, C, D>{
            first: boundedMax(A),
            second: boundedMax(B),
            third: boundedMax(C),
            fourth: boundedMax(D),
        };
    }
}

// ============================================================================
// Concrete Primitive Implementations
// ============================================================================

impl Bounded for usize {
    pub static fn min_value(): usize { return USIZE_MIN; }
    pub static fn max_value(): usize { return USIZE_MAX; }
}
impl LowerBounded for usize {
    pub static fn min_value(): usize { return USIZE_MIN; }
}
impl UpperBounded for usize {
    pub static fn max_value(): usize { return USIZE_MAX; }
}

impl Bounded for u8 {
    pub static fn min_value(): u8 { return U8_MIN; }
    pub static fn max_value(): u8 { return U8_MAX; }
}
impl LowerBounded for u8 {
    pub static fn min_value(): u8 { return U8_MIN; }
}
impl UpperBounded for u8 {
    pub static fn max_value(): u8 { return U8_MAX; }
}

impl Bounded for u16 {
    pub static fn min_value(): u16 { return U16_MIN; }
    pub static fn max_value(): u16 { return U16_MAX; }
}
impl LowerBounded for u16 {
    pub static fn min_value(): u16 { return U16_MIN; }
}
impl UpperBounded for u16 {
    pub static fn max_value(): u16 { return U16_MAX; }
}

impl Bounded for u32 {
    pub static fn min_value(): u32 { return U32_MIN; }
    pub static fn max_value(): u32 { return U32_MAX; }
}
impl LowerBounded for u32 {
    pub static fn min_value(): u32 { return U32_MIN; }
}
impl UpperBounded for u32 {
    pub static fn max_value(): u32 { return U32_MAX; }
}

impl Bounded for u64 {
    pub static fn min_value(): u64 { return U64_MIN; }
    pub static fn max_value(): u64 { return U64_MAX; }
}
impl LowerBounded for u64 {
    pub static fn min_value(): u64 { return U64_MIN; }
}
impl UpperBounded for u64 {
    pub static fn max_value(): u64 { return U64_MAX; }
}

@cfg(FEATURE_I128)
impl Bounded for u128 {
    pub static fn min_value(): u128 { return U128_MIN; }
    pub static fn max_value(): u128 { return U128_MAX; }
}
@cfg(FEATURE_I128)
impl LowerBounded for u128 {
    pub static fn min_value(): u128 { return U128_MIN; }
}
@cfg(FEATURE_I128)
impl UpperBounded for u128 {
    pub static fn max_value(): u128 { return U128_MAX; }
}

impl Bounded for isize {
    pub static fn min_value(): isize { return ISIZE_MIN; }
    pub static fn max_value(): isize { return ISIZE_MAX; }
}
impl LowerBounded for isize {
    pub static fn min_value(): isize { return ISIZE_MIN; }
}
impl UpperBounded for isize {
    pub static fn max_value(): isize { return ISIZE_MAX; }
}

impl Bounded for i8 {
    pub static fn min_value(): i8 { return I8_MIN; }
    pub static fn max_value(): i8 { return I8_MAX; }
}
impl LowerBounded for i8 {
    pub static fn min_value(): i8 { return I8_MIN; }
}
impl UpperBounded for i8 {
    pub static fn max_value(): i8 { return I8_MAX; }
}

impl Bounded for i16 {
    pub static fn min_value(): i16 { return I16_MIN; }
    pub static fn max_value(): i16 { return I16_MAX; }
}
impl LowerBounded for i16 {
    pub static fn min_value(): i16 { return I16_MIN; }
}
impl UpperBounded for i16 {
    pub static fn max_value(): i16 { return I16_MAX; }
}

impl Bounded for i32 {
    pub static fn min_value(): i32 { return I32_MIN; }
    pub static fn max_value(): i32 { return I32_MAX; }
}
impl LowerBounded for i32 {
    pub static fn min_value(): i32 { return I32_MIN; }
}
impl UpperBounded for i32 {
    pub static fn max_value(): i32 { return I32_MAX; }
}

impl Bounded for i64 {
    pub static fn min_value(): i64 { return I64_MIN; }
    pub static fn max_value(): i64 { return I64_MAX; }
}
impl LowerBounded for i64 {
    pub static fn min_value(): i64 { return I64_MIN; }
}
impl UpperBounded for i64 {
    pub static fn max_value(): i64 { return I64_MAX; }
}

@cfg(FEATURE_I128)
impl Bounded for i128 {
    pub static fn min_value(): i128 { return I128_MIN; }
    pub static fn max_value(): i128 { return I128_MAX; }
}
@cfg(FEATURE_I128)
impl LowerBounded for i128 {
    pub static fn min_value(): i128 { return I128_MIN; }
}
@cfg(FEATURE_I128)
impl UpperBounded for i128 {
    pub static fn max_value(): i128 { return I128_MAX; }
}

impl Bounded for f32 {
    pub static fn min_value(): f32 { return F32_MIN; }
    pub static fn max_value(): f32 { return F32_MAX; }
}
impl LowerBounded for f32 {
    pub static fn min_value(): f32 { return F32_MIN; }
}
impl UpperBounded for f32 {
    pub static fn max_value(): f32 { return F32_MAX; }
}

impl Bounded for f64 {
    pub static fn min_value(): f64 { return F64_MIN; }
    pub static fn max_value(): f64 { return F64_MAX; }
}
impl LowerBounded for f64 {
    pub static fn min_value(): f64 { return F64_MIN; }
}
impl UpperBounded for f64 {
    pub static fn max_value(): f64 { return F64_MAX; }
}

/// Returns `Wrapping<T>` holding `T`'s minimum finite value.
pub fn wrappingMinValue(comptime T: type): Wrapping<T> {
    return Wrapping<T>.new(boundedMin(T));
}

/// Returns `Wrapping<T>` holding `T`'s maximum finite value.
pub fn wrappingMaxValue(comptime T: type): Wrapping<T> {
    return Wrapping<T>.new(boundedMax(T));
}

/// Ported from Rust `macro_rules! test_wrapping_bounded!` (`num-traits/src/bounds.rs`).
/// Verifies that `Wrapping<T>` bounds match `T`'s bounds.
pub fn verifyWrappingBounded(comptime T: type): bool {
    return wrappingMinValue(T).value == boundedMin(T)
        && wrappingMaxValue(T).value == boundedMax(T);
}

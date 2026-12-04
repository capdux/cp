// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Signed and unsigned numeric classification traits (`Signed`, `Unsigned`)
/// and sign-related helper functions (`abs`, `abs_sub`, `signum`).
///
/// Mirrors `num-traits/src/sign.rs` (v0.2.19).

import { Wrapping, FEATURE_I128 } from "./identities.cp";

// ============================================================================
// Signed Trait
// ============================================================================

/// Useful functions for signed numbers (i.e. numbers that can be negative).
pub trait Signed {
    /// Computes the absolute value.
    ///
    /// For `f32` and `f64`, `NaN` will be returned if the number is `NaN`.
    /// For signed integers, `::MIN` will be returned if the number is `::MIN`.
    fn abs(): Self;

    /// The positive difference of two numbers.
    ///
    /// Returns `zero` if the number is less than or equal to `other`, otherwise the difference
    /// between `self` and `other` is returned.
    fn abs_sub(other: Self): Self;

    /// Returns the sign of the number.
    ///
    /// For `f32` and `f64`:
    /// * `1.0` if the number is positive, `+0.0` or `INFINITY`
    /// * `-1.0` if the number is negative, `-0.0` or `NEG_INFINITY`
    /// * `NaN` if the number is `NaN`
    ///
    /// For signed integers:
    /// * `0` if the number is zero
    /// * `1` if the number is positive
    /// * `-1` if the number is negative
    fn signum(): Self;

    /// Returns `true` if the number is positive and `false` if the number is zero or negative.
    fn is_positive(): bool;

    /// Returns `true` if the number is negative and `false` if the number is zero or positive.
    fn is_negative(): bool;
}

// ============================================================================
// Migrated Rust Macros (`signed_impl!`, `signed_float_impl!`, `empty_trait_impl!`)
// ============================================================================

/// Ported from Rust `macro_rules! signed_impl!` (`num-traits/src/sign.rs`).
/// Computes signed integer absolute value (returns `MIN` unchanged on `MIN` to avoid UB).
pub fn signedAbs(comptime T: type, x: T): T {
    if (x == std.math.minInt(T)) { return x; }
    if (x < 0) { return -x; }
    return x;
}

/// Ported from Rust `macro_rules! signed_impl!` (`num-traits/src/sign.rs`).
/// Returns `0` if `x <= y`, otherwise `x - y`.
pub fn signedAbsSub(comptime T: type, x: T, y: T): T {
    if (x <= y) { return 0; }
    return x - y;
}

/// Ported from Rust `macro_rules! signed_impl!` (`num-traits/src/sign.rs`).
/// Returns `1` if `x > 0`, `0` if `x == 0`, `-1` if `x < 0`.
pub fn signedSignum(comptime T: type, x: T): T {
    if (x > 0) { return 1; }
    if (x < 0) { return -1; }
    return 0;
}

/// Ported from Rust `macro_rules! signed_float_impl!` (`num-traits/src/sign.rs`).
/// Computes IEEE 754 float absolute value, preserving `NaN`.
pub fn signedFloatAbs(comptime T: type, x: T): T {
    return @abs(x);
}

/// Ported from Rust `macro_rules! signed_float_impl!` (`num-traits/src/sign.rs`).
/// Returns `0.0` if `x <= y`, otherwise `x - y`.
pub fn signedFloatAbsSub(comptime T: type, x: T, y: T): T {
    if (x <= y) { return 0.0; }
    return x - y;
}

/// Ported from Rust `macro_rules! signed_float_impl!` (`num-traits/src/sign.rs`).
/// IEEE 754 signum: returns `NaN` for `NaN`, `-1.0` for negative (incl. `-0.0`), `1.0` otherwise.
pub fn signedFloatSignum(comptime T: type, x: T): T {
    if (std.math.isNan(x)) { return x; }
    if (std.math.signbit(x)) { return -1.0; }
    return 1.0;
}

/// Ported from Rust `macro_rules! signed_float_impl!` (`num-traits/src/sign.rs`).
/// Returns `true` if `x` has a positive sign bit (including `+0.0` and `+inf`).
pub fn signedFloatIsPositive(comptime T: type, x: T): bool {
    return !std.math.signbit(x);
}

/// Ported from Rust `macro_rules! signed_float_impl!` (`num-traits/src/sign.rs`).
/// Returns `true` if `x` has a negative sign bit (including `-0.0` and `-inf`).
pub fn signedFloatIsNegative(comptime T: type, x: T): bool {
    return std.math.signbit(x);
}

// ============================================================================
// Concrete Signed Implementations (Integers + Floats)
// ============================================================================

impl Signed for isize {
    pub fn abs(): isize { return signedAbs(isize, _); }
    pub fn abs_sub(other: isize): isize { return signedAbsSub(isize, _, other); }
    pub fn signum(): isize { return signedSignum(isize, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

impl Signed for i8 {
    pub fn abs(): i8 { return signedAbs(i8, _); }
    pub fn abs_sub(other: i8): i8 { return signedAbsSub(i8, _, other); }
    pub fn signum(): i8 { return signedSignum(i8, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

impl Signed for i16 {
    pub fn abs(): i16 { return signedAbs(i16, _); }
    pub fn abs_sub(other: i16): i16 { return signedAbsSub(i16, _, other); }
    pub fn signum(): i16 { return signedSignum(i16, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

impl Signed for i32 {
    pub fn abs(): i32 { return signedAbs(i32, _); }
    pub fn abs_sub(other: i32): i32 { return signedAbsSub(i32, _, other); }
    pub fn signum(): i32 { return signedSignum(i32, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

impl Signed for i64 {
    pub fn abs(): i64 { return signedAbs(i64, _); }
    pub fn abs_sub(other: i64): i64 { return signedAbsSub(i64, _, other); }
    pub fn signum(): i64 { return signedSignum(i64, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

@cfg(FEATURE_I128)
impl Signed for i128 {
    pub fn abs(): i128 { return signedAbs(i128, _); }
    pub fn abs_sub(other: i128): i128 { return signedAbsSub(i128, _, other); }
    pub fn signum(): i128 { return signedSignum(i128, _); }
    pub fn is_positive(): bool { return _ > 0; }
    pub fn is_negative(): bool { return _ < 0; }
}

impl Signed for f32 {
    pub fn abs(): f32 { return signedFloatAbs(f32, _); }
    pub fn abs_sub(other: f32): f32 { return signedFloatAbsSub(f32, _, other); }
    pub fn signum(): f32 { return signedFloatSignum(f32, _); }
    pub fn is_positive(): bool { return signedFloatIsPositive(f32, _); }
    pub fn is_negative(): bool { return signedFloatIsNegative(f32, _); }
}

impl Signed for f64 {
    pub fn abs(): f64 { return signedFloatAbs(f64, _); }
    pub fn abs_sub(other: f64): f64 { return signedFloatAbsSub(f64, _, other); }
    pub fn signum(): f64 { return signedFloatSignum(f64, _); }
    pub fn is_positive(): bool { return signedFloatIsPositive(f64, _); }
    pub fn is_negative(): bool { return signedFloatIsNegative(f64, _); }
}

// ============================================================================
// Free Functions (`abs`, `abs_sub`, `signum`)
// ============================================================================

/// Computes the absolute value of `value`.
///
/// For `f32` and `f64`, `NaN` will be returned if the number is `NaN`.
/// For signed integers, `MIN` will be returned if the number is `MIN`.
pub fn abs(comptime T: type, value: T): T {
    if (T == f32 || T == f64) { return signedFloatAbs(T, value); }
    return signedAbs(T, value);
}

/// The positive difference of two numbers.
///
/// Returns zero if `x` is less than or equal to `y`, otherwise `x - y`.
pub fn abs_sub(comptime T: type, x: T, y: T): T {
    if (T == f32 || T == f64) { return signedFloatAbsSub(T, x, y); }
    return signedAbsSub(T, x, y);
}

/// Returns the sign of `value`.
pub fn signum(comptime T: type, value: T): T {
    if (T == f32 || T == f64) { return signedFloatSignum(T, value); }
    return signedSignum(T, value);
}

/// Computes `Wrapping(abs(w.value))`.
pub fn wrappingAbs(comptime T: type, w: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(signedAbs(T, w.value));
}

/// Computes `Wrapping(abs_sub(a.value, b.value))`.
pub fn wrappingAbsSub(comptime T: type, a: Wrapping<T>, b: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(signedAbsSub(T, a.value, b.value));
}

/// Computes `Wrapping(signum(w.value))`.
pub fn wrappingSignum(comptime T: type, w: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(signedSignum(T, w.value));
}

// ============================================================================
// Unsigned Marker Trait (ported from `empty_trait_impl!`)
// ============================================================================

/// A marker trait for values which cannot be negative.
pub trait Unsigned {}

/// Ported from Rust `macro_rules! empty_trait_impl!` (`num-traits/src/sign.rs`).
/// Compile-time check returning `true` when `T` is an unsigned integer primitive.
pub fn isUnsignedType(comptime T: type): bool {
    return T == usize || T == u8 || T == u16 || T == u32 || T == u64 || T == u128;
}

impl Unsigned for usize {}
impl Unsigned for u8 {}
impl Unsigned for u16 {}
impl Unsigned for u32 {}
impl Unsigned for u64 {}
@cfg(FEATURE_I128)
impl Unsigned for u128 {}

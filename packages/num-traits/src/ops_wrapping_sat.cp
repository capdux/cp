// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Wrapping, saturating, and overflowing arithmetic traits:
/// `WrappingAdd/Sub/Mul/Neg/Shl/Shr`, `Saturating`, `SaturatingAdd/Sub/Mul`,
/// and `OverflowingAdd/Sub/Mul`.
///
/// Mirrors `num-traits/src/ops/{wrapping.rs, saturating.rs, overflowing.rs}` (v0.2.19).

import { Wrapping, FEATURE_I128 } from "./identities.cp";

// ============================================================================
// Overflow Result Tuple Struct
// ============================================================================

/// Result of an overflowing arithmetic operation `(value, overflowed)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OverflowResult<T> {
    /// The wrapped result value.
    pub value: T,
    /// `true` if arithmetic overflow occurred.
    pub overflowed: bool,
}

// ============================================================================
// Wrapping Arithmetic Traits (6 traits)
// ============================================================================

/// Performs addition that wraps around on overflow.
pub trait WrappingAdd {
    /// Wrapping (modular) addition `self +% v`.
    fn wrapping_add(v: Self): Self;
}

/// Performs subtraction that wraps around on overflow.
pub trait WrappingSub {
    /// Wrapping (modular) subtraction `self -% v`.
    fn wrapping_sub(v: Self): Self;
}

/// Performs multiplication that wraps around on overflow.
pub trait WrappingMul {
    /// Wrapping (modular) multiplication `self *% v`.
    fn wrapping_mul(v: Self): Self;
}

/// Performs negation that does not panic (`-% self`).
pub trait WrappingNeg {
    /// Wrapping (modular) negation `0 -% self`.
    fn wrapping_neg(): Self;
}

/// Performs a panic-free left shift masking `rhs` by bit width.
pub trait WrappingShl {
    /// Panic-free bitwise shift-left `self << (rhs & (bits - 1))`.
    fn wrapping_shl(rhs: u32): Self;
}

/// Performs a panic-free right shift masking `rhs` by bit width.
pub trait WrappingShr {
    /// Panic-free bitwise shift-right `self >> (rhs & (bits - 1))`.
    fn wrapping_shr(rhs: u32): Self;
}

// ============================================================================
// Saturating Arithmetic Traits (4 traits)
// ============================================================================

/// Saturating math operations (deprecated in upstream in favor of `SaturatingAdd`/`Sub`/`Mul`).
pub trait Saturating {
    /// Saturating addition operator, clamping at numeric bounds.
    fn saturating_add(v: Self): Self;
    /// Saturating subtraction operator, clamping at numeric bounds.
    fn saturating_sub(v: Self): Self;
}

/// Performs addition that saturates at the numeric bounds instead of overflowing.
pub trait SaturatingAdd {
    /// Saturating addition `self +| v`.
    fn saturating_add(v: Self): Self;
}

/// Performs subtraction that saturates at the numeric bounds instead of overflowing.
pub trait SaturatingSub {
    /// Saturating subtraction `self -| v`.
    fn saturating_sub(v: Self): Self;
}

/// Performs multiplication that saturates at the numeric bounds instead of overflowing.
pub trait SaturatingMul {
    /// Saturating multiplication `self *| v`.
    fn saturating_mul(v: Self): Self;
}

// ============================================================================
// Overflowing Arithmetic Traits (3 traits)
// ============================================================================

/// Performs addition with a boolean flag for overflow.
pub trait OverflowingAdd {
    /// Returns `(wrapped_sum, overflowed)`.
    fn overflowing_add(v: Self): OverflowResult<Self>;
}

/// Performs subtraction with a boolean flag for overflow.
pub trait OverflowingSub {
    /// Returns `(wrapped_diff, overflowed)`.
    fn overflowing_sub(v: Self): OverflowResult<Self>;
}

/// Performs multiplication with a boolean flag for overflow.
pub trait OverflowingMul {
    /// Returns `(wrapped_prod, overflowed)`.
    fn overflowing_mul(v: Self): OverflowResult<Self>;
}

// ============================================================================
// Migrated Rust Macros (`wrapping_*`, `saturating_*`, `overflowing_impl!`)
// ============================================================================

/// Ported from Rust `macro_rules! wrapping_impl!` (`num-traits/src/ops/wrapping.rs`).
pub fn wrappingAdd(comptime T: type, a: T, b: T): T {
    let pair = @addWithOverflow(a, b);
    return pair[0];
}

/// Wrapping subtraction helper ported from `wrapping_impl!`.
pub fn wrappingSub(comptime T: type, a: T, b: T): T {
    let pair = @subWithOverflow(a, b);
    return pair[0];
}

/// Wrapping multiplication helper ported from `wrapping_impl!`.
pub fn wrappingMul(comptime T: type, a: T, b: T): T {
    let pair = @mulWithOverflow(a, b);
    return pair[0];
}

/// Ported from Rust `macro_rules! wrapping_unary_impl!` (`num-traits/src/ops/wrapping.rs`).
pub fn wrappingNeg(comptime T: type, a: T): T {
    let pair = @subWithOverflow(0 as T, a);
    return pair[0];
}

/// Ported from Rust `macro_rules! wrapping_shift_impl!` (`num-traits/src/ops/wrapping.rs`).
pub fn wrappingShl(comptime T: type, a: T, rhs: u32): T {
    let s = (rhs & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(T);
    return a << s;
}

/// Ported from Rust `macro_rules! wrapping_shift_impl!` (`num-traits/src/ops/wrapping.rs`).
pub fn wrappingShr(comptime T: type, a: T, rhs: u32): T {
    let s = (rhs & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(T);
    return a >> s;
}

/// Ported from Rust `macro_rules! saturating_impl!` & `deprecated_saturating_impl!`.
pub fn saturatingAdd(comptime T: type, a: T, b: T): T {
    let pair = @addWithOverflow(a, b);
    if (pair[1] == 0) { return pair[0]; }
    if (b >= (0 as T)) { return std.math.maxInt(T); }
    return std.math.minInt(T);
}

/// Saturating subtraction helper ported from `saturating_impl!`.
pub fn saturatingSub(comptime T: type, a: T, b: T): T {
    let pair = @subWithOverflow(a, b);
    if (pair[1] == 0) { return pair[0]; }
    if (b <= (0 as T)) { return std.math.maxInt(T); }
    return std.math.minInt(T);
}

/// Saturating multiplication helper ported from `saturating_impl!`.
pub fn saturatingMul(comptime T: type, a: T, b: T): T {
    let pair = @mulWithOverflow(a, b);
    if (pair[1] == 0) { return pair[0]; }
    let neg: bool = (a < (0 as T)) != (b < (0 as T));
    if (neg) { return std.math.minInt(T); }
    return std.math.maxInt(T);
}

/// Ported from Rust `macro_rules! overflowing_impl!` (`num-traits/src/ops/overflowing.rs`).
pub fn overflowingAdd(comptime T: type, a: T, b: T): OverflowResult<T> {
    let pair = @addWithOverflow(a, b);
    return OverflowResult<T>{ value: pair[0], overflowed: pair[1] != 0 };
}

/// Overflowing subtraction helper ported from `overflowing_impl!`.
pub fn overflowingSub(comptime T: type, a: T, b: T): OverflowResult<T> {
    let pair = @subWithOverflow(a, b);
    return OverflowResult<T>{ value: pair[0], overflowed: pair[1] != 0 };
}

/// Overflowing multiplication helper ported from `overflowing_impl!`.
pub fn overflowingMul(comptime T: type, a: T, b: T): OverflowResult<T> {
    let pair = @mulWithOverflow(a, b);
    return OverflowResult<T>{ value: pair[0], overflowed: pair[1] != 0 };
}

/// Wrapping<T> forwarding helpers mirroring `impl<T> Wrapping* for Wrapping<T>`.
pub fn wrappingAddBoxed(comptime T: type, a: Wrapping<T>, b: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(wrappingAdd(T, a.value, b.value));
}
pub fn wrappingSubBoxed(comptime T: type, a: Wrapping<T>, b: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(wrappingSub(T, a.value, b.value));
}
pub fn wrappingMulBoxed(comptime T: type, a: Wrapping<T>, b: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(wrappingMul(T, a.value, b.value));
}
pub fn wrappingNegBoxed(comptime T: type, a: Wrapping<T>): Wrapping<T> {
    return Wrapping<T>.new(wrappingNeg(T, a.value));
}
pub fn wrappingShlBoxed(comptime T: type, a: Wrapping<T>, rhs: u32): Wrapping<T> {
    return Wrapping<T>.new(wrappingShl(T, a.value, rhs));
}
pub fn wrappingShrBoxed(comptime T: type, a: Wrapping<T>, rhs: u32): Wrapping<T> {
    return Wrapping<T>.new(wrappingShr(T, a.value, rhs));
}

// ============================================================================
// Concrete Implementations: Wrapping* (all 12 integer primitives)
// ============================================================================

impl WrappingAdd for u8 { pub fn wrapping_add(v: u8): u8 { return wrappingAdd(u8, _, v); } }
impl WrappingAdd for u16 { pub fn wrapping_add(v: u16): u16 { return wrappingAdd(u16, _, v); } }
impl WrappingAdd for u32 { pub fn wrapping_add(v: u32): u32 { return wrappingAdd(u32, _, v); } }
impl WrappingAdd for u64 { pub fn wrapping_add(v: u64): u64 { return wrappingAdd(u64, _, v); } }
impl WrappingAdd for usize { pub fn wrapping_add(v: usize): usize { return wrappingAdd(usize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingAdd for u128 { pub fn wrapping_add(v: u128): u128 { return wrappingAdd(u128, _, v); } }
impl WrappingAdd for i8 { pub fn wrapping_add(v: i8): i8 { return wrappingAdd(i8, _, v); } }
impl WrappingAdd for i16 { pub fn wrapping_add(v: i16): i16 { return wrappingAdd(i16, _, v); } }
impl WrappingAdd for i32 { pub fn wrapping_add(v: i32): i32 { return wrappingAdd(i32, _, v); } }
impl WrappingAdd for i64 { pub fn wrapping_add(v: i64): i64 { return wrappingAdd(i64, _, v); } }
impl WrappingAdd for isize { pub fn wrapping_add(v: isize): isize { return wrappingAdd(isize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingAdd for i128 { pub fn wrapping_add(v: i128): i128 { return wrappingAdd(i128, _, v); } }

impl WrappingSub for u8 { pub fn wrapping_sub(v: u8): u8 { return wrappingSub(u8, _, v); } }
impl WrappingSub for u16 { pub fn wrapping_sub(v: u16): u16 { return wrappingSub(u16, _, v); } }
impl WrappingSub for u32 { pub fn wrapping_sub(v: u32): u32 { return wrappingSub(u32, _, v); } }
impl WrappingSub for u64 { pub fn wrapping_sub(v: u64): u64 { return wrappingSub(u64, _, v); } }
impl WrappingSub for usize { pub fn wrapping_sub(v: usize): usize { return wrappingSub(usize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingSub for u128 { pub fn wrapping_sub(v: u128): u128 { return wrappingSub(u128, _, v); } }
impl WrappingSub for i8 { pub fn wrapping_sub(v: i8): i8 { return wrappingSub(i8, _, v); } }
impl WrappingSub for i16 { pub fn wrapping_sub(v: i16): i16 { return wrappingSub(i16, _, v); } }
impl WrappingSub for i32 { pub fn wrapping_sub(v: i32): i32 { return wrappingSub(i32, _, v); } }
impl WrappingSub for i64 { pub fn wrapping_sub(v: i64): i64 { return wrappingSub(i64, _, v); } }
impl WrappingSub for isize { pub fn wrapping_sub(v: isize): isize { return wrappingSub(isize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingSub for i128 { pub fn wrapping_sub(v: i128): i128 { return wrappingSub(i128, _, v); } }

impl WrappingMul for u8 { pub fn wrapping_mul(v: u8): u8 { return wrappingMul(u8, _, v); } }
impl WrappingMul for u16 { pub fn wrapping_mul(v: u16): u16 { return wrappingMul(u16, _, v); } }
impl WrappingMul for u32 { pub fn wrapping_mul(v: u32): u32 { return wrappingMul(u32, _, v); } }
impl WrappingMul for u64 { pub fn wrapping_mul(v: u64): u64 { return wrappingMul(u64, _, v); } }
impl WrappingMul for usize { pub fn wrapping_mul(v: usize): usize { return wrappingMul(usize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingMul for u128 { pub fn wrapping_mul(v: u128): u128 { return wrappingMul(u128, _, v); } }
impl WrappingMul for i8 { pub fn wrapping_mul(v: i8): i8 { return wrappingMul(i8, _, v); } }
impl WrappingMul for i16 { pub fn wrapping_mul(v: i16): i16 { return wrappingMul(i16, _, v); } }
impl WrappingMul for i32 { pub fn wrapping_mul(v: i32): i32 { return wrappingMul(i32, _, v); } }
impl WrappingMul for i64 { pub fn wrapping_mul(v: i64): i64 { return wrappingMul(i64, _, v); } }
impl WrappingMul for isize { pub fn wrapping_mul(v: isize): isize { return wrappingMul(isize, _, v); } }
@cfg(FEATURE_I128)
impl WrappingMul for i128 { pub fn wrapping_mul(v: i128): i128 { return wrappingMul(i128, _, v); } }

impl WrappingNeg for u8 { pub fn wrapping_neg(): u8 { return wrappingNeg(u8, _); } }
impl WrappingNeg for u16 { pub fn wrapping_neg(): u16 { return wrappingNeg(u16, _); } }
impl WrappingNeg for u32 { pub fn wrapping_neg(): u32 { return wrappingNeg(u32, _); } }
impl WrappingNeg for u64 { pub fn wrapping_neg(): u64 { return wrappingNeg(u64, _); } }
impl WrappingNeg for usize { pub fn wrapping_neg(): usize { return wrappingNeg(usize, _); } }
@cfg(FEATURE_I128)
impl WrappingNeg for u128 { pub fn wrapping_neg(): u128 { return wrappingNeg(u128, _); } }
impl WrappingNeg for i8 { pub fn wrapping_neg(): i8 { return wrappingNeg(i8, _); } }
impl WrappingNeg for i16 { pub fn wrapping_neg(): i16 { return wrappingNeg(i16, _); } }
impl WrappingNeg for i32 { pub fn wrapping_neg(): i32 { return wrappingNeg(i32, _); } }
impl WrappingNeg for i64 { pub fn wrapping_neg(): i64 { return wrappingNeg(i64, _); } }
impl WrappingNeg for isize { pub fn wrapping_neg(): isize { return wrappingNeg(isize, _); } }
@cfg(FEATURE_I128)
impl WrappingNeg for i128 { pub fn wrapping_neg(): i128 { return wrappingNeg(i128, _); } }

impl WrappingShl for u8 { pub fn wrapping_shl(rhs: u32): u8 { return wrappingShl(u8, _, rhs); } }
impl WrappingShl for u16 { pub fn wrapping_shl(rhs: u32): u16 { return wrappingShl(u16, _, rhs); } }
impl WrappingShl for u32 { pub fn wrapping_shl(rhs: u32): u32 { return wrappingShl(u32, _, rhs); } }
impl WrappingShl for u64 { pub fn wrapping_shl(rhs: u32): u64 { return wrappingShl(u64, _, rhs); } }
impl WrappingShl for usize { pub fn wrapping_shl(rhs: u32): usize { return wrappingShl(usize, _, rhs); } }
@cfg(FEATURE_I128)
impl WrappingShl for u128 { pub fn wrapping_shl(rhs: u32): u128 { return wrappingShl(u128, _, rhs); } }
impl WrappingShl for i8 { pub fn wrapping_shl(rhs: u32): i8 { return wrappingShl(i8, _, rhs); } }
impl WrappingShl for i16 { pub fn wrapping_shl(rhs: u32): i16 { return wrappingShl(i16, _, rhs); } }
impl WrappingShl for i32 { pub fn wrapping_shl(rhs: u32): i32 { return wrappingShl(i32, _, rhs); } }
impl WrappingShl for i64 { pub fn wrapping_shl(rhs: u32): i64 { return wrappingShl(i64, _, rhs); } }
impl WrappingShl for isize { pub fn wrapping_shl(rhs: u32): isize { return wrappingShl(isize, _, rhs); } }
@cfg(FEATURE_I128)
impl WrappingShl for i128 { pub fn wrapping_shl(rhs: u32): i128 { return wrappingShl(i128, _, rhs); } }

impl WrappingShr for u8 { pub fn wrapping_shr(rhs: u32): u8 { return wrappingShr(u8, _, rhs); } }
impl WrappingShr for u16 { pub fn wrapping_shr(rhs: u32): u16 { return wrappingShr(u16, _, rhs); } }
impl WrappingShr for u32 { pub fn wrapping_shr(rhs: u32): u32 { return wrappingShr(u32, _, rhs); } }
impl WrappingShr for u64 { pub fn wrapping_shr(rhs: u32): u64 { return wrappingShr(u64, _, rhs); } }
impl WrappingShr for usize { pub fn wrapping_shr(rhs: u32): usize { return wrappingShr(usize, _, rhs); } }
@cfg(FEATURE_I128)
impl WrappingShr for u128 { pub fn wrapping_shr(rhs: u32): u128 { return wrappingShr(u128, _, rhs); } }
impl WrappingShr for i8 { pub fn wrapping_shr(rhs: u32): i8 { return wrappingShr(i8, _, rhs); } }
impl WrappingShr for i16 { pub fn wrapping_shr(rhs: u32): i16 { return wrappingShr(i16, _, rhs); } }
impl WrappingShr for i32 { pub fn wrapping_shr(rhs: u32): i32 { return wrappingShr(i32, _, rhs); } }
impl WrappingShr for i64 { pub fn wrapping_shr(rhs: u32): i64 { return wrappingShr(i64, _, rhs); } }
impl WrappingShr for isize { pub fn wrapping_shr(rhs: u32): isize { return wrappingShr(isize, _, rhs); } }
@cfg(FEATURE_I128)
impl WrappingShr for i128 { pub fn wrapping_shr(rhs: u32): i128 { return wrappingShr(i128, _, rhs); } }

// ============================================================================
// Concrete Implementations: Saturating* & Overflowing* (all 12 integer primitives)
// ============================================================================

impl Saturating for u8 {
    pub fn saturating_add(v: u8): u8 { return saturatingAdd(u8, _, v); }
    pub fn saturating_sub(v: u8): u8 { return saturatingSub(u8, _, v); }
}
impl Saturating for u16 {
    pub fn saturating_add(v: u16): u16 { return saturatingAdd(u16, _, v); }
    pub fn saturating_sub(v: u16): u16 { return saturatingSub(u16, _, v); }
}
impl Saturating for u32 {
    pub fn saturating_add(v: u32): u32 { return saturatingAdd(u32, _, v); }
    pub fn saturating_sub(v: u32): u32 { return saturatingSub(u32, _, v); }
}
impl Saturating for u64 {
    pub fn saturating_add(v: u64): u64 { return saturatingAdd(u64, _, v); }
    pub fn saturating_sub(v: u64): u64 { return saturatingSub(u64, _, v); }
}
impl Saturating for usize {
    pub fn saturating_add(v: usize): usize { return saturatingAdd(usize, _, v); }
    pub fn saturating_sub(v: usize): usize { return saturatingSub(usize, _, v); }
}
@cfg(FEATURE_I128)
impl Saturating for u128 {
    pub fn saturating_add(v: u128): u128 { return saturatingAdd(u128, _, v); }
    pub fn saturating_sub(v: u128): u128 { return saturatingSub(u128, _, v); }
}
impl Saturating for i8 {
    pub fn saturating_add(v: i8): i8 { return saturatingAdd(i8, _, v); }
    pub fn saturating_sub(v: i8): i8 { return saturatingSub(i8, _, v); }
}
impl Saturating for i16 {
    pub fn saturating_add(v: i16): i16 { return saturatingAdd(i16, _, v); }
    pub fn saturating_sub(v: i16): i16 { return saturatingSub(i16, _, v); }
}
impl Saturating for i32 {
    pub fn saturating_add(v: i32): i32 { return saturatingAdd(i32, _, v); }
    pub fn saturating_sub(v: i32): i32 { return saturatingSub(i32, _, v); }
}
impl Saturating for i64 {
    pub fn saturating_add(v: i64): i64 { return saturatingAdd(i64, _, v); }
    pub fn saturating_sub(v: i64): i64 { return saturatingSub(i64, _, v); }
}
impl Saturating for isize {
    pub fn saturating_add(v: isize): isize { return saturatingAdd(isize, _, v); }
    pub fn saturating_sub(v: isize): isize { return saturatingSub(isize, _, v); }
}
@cfg(FEATURE_I128)
impl Saturating for i128 {
    pub fn saturating_add(v: i128): i128 { return saturatingAdd(i128, _, v); }
    pub fn saturating_sub(v: i128): i128 { return saturatingSub(i128, _, v); }
}

impl SaturatingAdd for u8 { pub fn saturating_add(v: u8): u8 { return saturatingAdd(u8, _, v); } }
impl SaturatingAdd for u16 { pub fn saturating_add(v: u16): u16 { return saturatingAdd(u16, _, v); } }
impl SaturatingAdd for u32 { pub fn saturating_add(v: u32): u32 { return saturatingAdd(u32, _, v); } }
impl SaturatingAdd for u64 { pub fn saturating_add(v: u64): u64 { return saturatingAdd(u64, _, v); } }
impl SaturatingAdd for usize { pub fn saturating_add(v: usize): usize { return saturatingAdd(usize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingAdd for u128 { pub fn saturating_add(v: u128): u128 { return saturatingAdd(u128, _, v); } }
impl SaturatingAdd for i8 { pub fn saturating_add(v: i8): i8 { return saturatingAdd(i8, _, v); } }
impl SaturatingAdd for i16 { pub fn saturating_add(v: i16): i16 { return saturatingAdd(i16, _, v); } }
impl SaturatingAdd for i32 { pub fn saturating_add(v: i32): i32 { return saturatingAdd(i32, _, v); } }
impl SaturatingAdd for i64 { pub fn saturating_add(v: i64): i64 { return saturatingAdd(i64, _, v); } }
impl SaturatingAdd for isize { pub fn saturating_add(v: isize): isize { return saturatingAdd(isize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingAdd for i128 { pub fn saturating_add(v: i128): i128 { return saturatingAdd(i128, _, v); } }

impl SaturatingSub for u8 { pub fn saturating_sub(v: u8): u8 { return saturatingSub(u8, _, v); } }
impl SaturatingSub for u16 { pub fn saturating_sub(v: u16): u16 { return saturatingSub(u16, _, v); } }
impl SaturatingSub for u32 { pub fn saturating_sub(v: u32): u32 { return saturatingSub(u32, _, v); } }
impl SaturatingSub for u64 { pub fn saturating_sub(v: u64): u64 { return saturatingSub(u64, _, v); } }
impl SaturatingSub for usize { pub fn saturating_sub(v: usize): usize { return saturatingSub(usize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingSub for u128 { pub fn saturating_sub(v: u128): u128 { return saturatingSub(u128, _, v); } }
impl SaturatingSub for i8 { pub fn saturating_sub(v: i8): i8 { return saturatingSub(i8, _, v); } }
impl SaturatingSub for i16 { pub fn saturating_sub(v: i16): i16 { return saturatingSub(i16, _, v); } }
impl SaturatingSub for i32 { pub fn saturating_sub(v: i32): i32 { return saturatingSub(i32, _, v); } }
impl SaturatingSub for i64 { pub fn saturating_sub(v: i64): i64 { return saturatingSub(i64, _, v); } }
impl SaturatingSub for isize { pub fn saturating_sub(v: isize): isize { return saturatingSub(isize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingSub for i128 { pub fn saturating_sub(v: i128): i128 { return saturatingSub(i128, _, v); } }

impl SaturatingMul for u8 { pub fn saturating_mul(v: u8): u8 { return saturatingMul(u8, _, v); } }
impl SaturatingMul for u16 { pub fn saturating_mul(v: u16): u16 { return saturatingMul(u16, _, v); } }
impl SaturatingMul for u32 { pub fn saturating_mul(v: u32): u32 { return saturatingMul(u32, _, v); } }
impl SaturatingMul for u64 { pub fn saturating_mul(v: u64): u64 { return saturatingMul(u64, _, v); } }
impl SaturatingMul for usize { pub fn saturating_mul(v: usize): usize { return saturatingMul(usize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingMul for u128 { pub fn saturating_mul(v: u128): u128 { return saturatingMul(u128, _, v); } }
impl SaturatingMul for i8 { pub fn saturating_mul(v: i8): i8 { return saturatingMul(i8, _, v); } }
impl SaturatingMul for i16 { pub fn saturating_mul(v: i16): i16 { return saturatingMul(i16, _, v); } }
impl SaturatingMul for i32 { pub fn saturating_mul(v: i32): i32 { return saturatingMul(i32, _, v); } }
impl SaturatingMul for i64 { pub fn saturating_mul(v: i64): i64 { return saturatingMul(i64, _, v); } }
impl SaturatingMul for isize { pub fn saturating_mul(v: isize): isize { return saturatingMul(isize, _, v); } }
@cfg(FEATURE_I128)
impl SaturatingMul for i128 { pub fn saturating_mul(v: i128): i128 { return saturatingMul(i128, _, v); } }

impl OverflowingAdd for u8 { pub fn overflowing_add(v: u8): OverflowResult<u8> { return overflowingAdd(u8, _, v); } }
impl OverflowingAdd for u16 { pub fn overflowing_add(v: u16): OverflowResult<u16> { return overflowingAdd(u16, _, v); } }
impl OverflowingAdd for u32 { pub fn overflowing_add(v: u32): OverflowResult<u32> { return overflowingAdd(u32, _, v); } }
impl OverflowingAdd for u64 { pub fn overflowing_add(v: u64): OverflowResult<u64> { return overflowingAdd(u64, _, v); } }
impl OverflowingAdd for usize { pub fn overflowing_add(v: usize): OverflowResult<usize> { return overflowingAdd(usize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingAdd for u128 { pub fn overflowing_add(v: u128): OverflowResult<u128> { return overflowingAdd(u128, _, v); } }
impl OverflowingAdd for i8 { pub fn overflowing_add(v: i8): OverflowResult<i8> { return overflowingAdd(i8, _, v); } }
impl OverflowingAdd for i16 { pub fn overflowing_add(v: i16): OverflowResult<i16> { return overflowingAdd(i16, _, v); } }
impl OverflowingAdd for i32 { pub fn overflowing_add(v: i32): OverflowResult<i32> { return overflowingAdd(i32, _, v); } }
impl OverflowingAdd for i64 { pub fn overflowing_add(v: i64): OverflowResult<i64> { return overflowingAdd(i64, _, v); } }
impl OverflowingAdd for isize { pub fn overflowing_add(v: isize): OverflowResult<isize> { return overflowingAdd(isize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingAdd for i128 { pub fn overflowing_add(v: i128): OverflowResult<i128> { return overflowingAdd(i128, _, v); } }

impl OverflowingSub for u8 { pub fn overflowing_sub(v: u8): OverflowResult<u8> { return overflowingSub(u8, _, v); } }
impl OverflowingSub for u16 { pub fn overflowing_sub(v: u16): OverflowResult<u16> { return overflowingSub(u16, _, v); } }
impl OverflowingSub for u32 { pub fn overflowing_sub(v: u32): OverflowResult<u32> { return overflowingSub(u32, _, v); } }
impl OverflowingSub for u64 { pub fn overflowing_sub(v: u64): OverflowResult<u64> { return overflowingSub(u64, _, v); } }
impl OverflowingSub for usize { pub fn overflowing_sub(v: usize): OverflowResult<usize> { return overflowingSub(usize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingSub for u128 { pub fn overflowing_sub(v: u128): OverflowResult<u128> { return overflowingSub(u128, _, v); } }
impl OverflowingSub for i8 { pub fn overflowing_sub(v: i8): OverflowResult<i8> { return overflowingSub(i8, _, v); } }
impl OverflowingSub for i16 { pub fn overflowing_sub(v: i16): OverflowResult<i16> { return overflowingSub(i16, _, v); } }
impl OverflowingSub for i32 { pub fn overflowing_sub(v: i32): OverflowResult<i32> { return overflowingSub(i32, _, v); } }
impl OverflowingSub for i64 { pub fn overflowing_sub(v: i64): OverflowResult<i64> { return overflowingSub(i64, _, v); } }
impl OverflowingSub for isize { pub fn overflowing_sub(v: isize): OverflowResult<isize> { return overflowingSub(isize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingSub for i128 { pub fn overflowing_sub(v: i128): OverflowResult<i128> { return overflowingSub(i128, _, v); } }

impl OverflowingMul for u8 { pub fn overflowing_mul(v: u8): OverflowResult<u8> { return overflowingMul(u8, _, v); } }
impl OverflowingMul for u16 { pub fn overflowing_mul(v: u16): OverflowResult<u16> { return overflowingMul(u16, _, v); } }
impl OverflowingMul for u32 { pub fn overflowing_mul(v: u32): OverflowResult<u32> { return overflowingMul(u32, _, v); } }
impl OverflowingMul for u64 { pub fn overflowing_mul(v: u64): OverflowResult<u64> { return overflowingMul(u64, _, v); } }
impl OverflowingMul for usize { pub fn overflowing_mul(v: usize): OverflowResult<usize> { return overflowingMul(usize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingMul for u128 { pub fn overflowing_mul(v: u128): OverflowResult<u128> { return overflowingMul(u128, _, v); } }
impl OverflowingMul for i8 { pub fn overflowing_mul(v: i8): OverflowResult<i8> { return overflowingMul(i8, _, v); } }
impl OverflowingMul for i16 { pub fn overflowing_mul(v: i16): OverflowResult<i16> { return overflowingMul(i16, _, v); } }
impl OverflowingMul for i32 { pub fn overflowing_mul(v: i32): OverflowResult<i32> { return overflowingMul(i32, _, v); } }
impl OverflowingMul for i64 { pub fn overflowing_mul(v: i64): OverflowResult<i64> { return overflowingMul(i64, _, v); } }
impl OverflowingMul for isize { pub fn overflowing_mul(v: isize): OverflowResult<isize> { return overflowingMul(isize, _, v); } }
@cfg(FEATURE_I128)
impl OverflowingMul for i128 { pub fn overflowing_mul(v: i128): OverflowResult<i128> { return overflowingMul(i128, _, v); } }

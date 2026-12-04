// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Checked overflow-safe arithmetic traits (`CheckedAdd`, `CheckedSub`,
/// `CheckedMul`, `CheckedDiv`, `CheckedRem`, `CheckedNeg`, `CheckedShl`,
/// `CheckedShr`) for all 12 integer primitives.
///
/// Mirrors `num-traits/src/ops/checked.rs` (v0.2.19).

import { FEATURE_I128 } from "./identities.cp";

// ============================================================================
// Checked Arithmetic Traits (8 traits)
// ============================================================================

/// Performs addition that returns `null` instead of wrapping around on overflow.
pub trait CheckedAdd {
    /// Adds two numbers, checking for overflow. Returns `null` on overflow.
    fn checked_add(v: Self): Self?;
}

/// Performs subtraction that returns `null` instead of wrapping around on underflow.
pub trait CheckedSub {
    /// Subtracts two numbers, checking for underflow. Returns `null` on underflow.
    fn checked_sub(v: Self): Self?;
}

/// Performs multiplication that returns `null` instead of wrapping around on overflow.
pub trait CheckedMul {
    /// Multiplies two numbers, checking for overflow. Returns `null` on overflow.
    fn checked_mul(v: Self): Self?;
}

/// Performs division that returns `null` on division by zero or signed `MIN / -1` overflow.
pub trait CheckedDiv {
    /// Divides two numbers, returning `null` on division by zero or overflow.
    fn checked_div(v: Self): Self?;
}

/// Performs remainder that returns `null` on division by zero or signed `MIN % -1` overflow.
pub trait CheckedRem {
    /// Computes remainder `self % v`, returning `null` on division by zero or overflow.
    fn checked_rem(v: Self): Self?;
}

/// Performs negation that returns `null` if the result cannot be represented.
pub trait CheckedNeg {
    /// Negates `self`, returning `null` for signed `MIN` or non-zero unsigned values.
    fn checked_neg(): Self?;
}

/// Performs a left shift that returns `null` on shifts >= bit width.
pub trait CheckedShl {
    /// Checked shift left `self << rhs`. Returns `null` if `rhs >= bitWidth(Self)`.
    fn checked_shl(rhs: u32): Self?;
}

/// Performs a right shift that returns `null` on shifts >= bit width.
pub trait CheckedShr {
    /// Checked shift right `self >> rhs`. Returns `null` if `rhs >= bitWidth(Self)`.
    fn checked_shr(rhs: u32): Self?;
}

// ============================================================================
// Migrated Rust Macros (`checked_impl!`, `checked_impl_unary!`, `checked_shift_impl!`)
// ============================================================================

/// Ported from Rust `macro_rules! checked_impl!` (`num-traits/src/ops/checked.rs`).
/// Overflow-checked addition for any integer primitive `T`.
pub fn checkedAdd(comptime T: type, a: T, b: T): T? {
    let pair = @addWithOverflow(a, b);
    if (pair[1] != 0) { return null; }
    return pair[0];
}

/// Overflow-checked subtraction for any integer primitive `T`.
pub fn checkedSub(comptime T: type, a: T, b: T): T? {
    let pair = @subWithOverflow(a, b);
    if (pair[1] != 0) { return null; }
    return pair[0];
}

/// Overflow-checked multiplication for any integer primitive `T`.
pub fn checkedMul(comptime T: type, a: T, b: T): T? {
    let pair = @mulWithOverflow(a, b);
    if (pair[1] != 0) { return null; }
    return pair[0];
}

/// Overflow-checked division for unsigned integer primitive `T`.
pub fn checkedDivUnsigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    return a / b;
}

/// Overflow-checked division for signed integer primitive `T`.
pub fn checkedDivSigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    if (a == std.math.minInt(T) && b == (-1 as T)) { return null; }
    return @divTrunc(a, b);
}

/// Overflow-checked remainder for unsigned integer primitive `T`.
pub fn checkedRemUnsigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    return a % b;
}

/// Overflow-checked remainder for signed integer primitive `T`.
pub fn checkedRemSigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    if (a == std.math.minInt(T) && b == (-1 as T)) { return null; }
    return @rem(a, b);
}

/// Ported from Rust `macro_rules! checked_impl_unary!` (`num-traits/src/ops/checked.rs`).
/// Checked negation for unsigned integer primitive `T` (only `0` succeeds).
pub fn checkedNegUnsigned(comptime T: type, a: T): T? {
    if (a == (0 as T)) { return 0 as T; }
    return null;
}

/// Checked negation for signed integer primitive `T` (`MIN` returns `null`).
pub fn checkedNegSigned(comptime T: type, a: T): T? {
    if (a == std.math.minInt(T)) { return null; }
    return -a;
}

/// Ported from Rust `macro_rules! checked_shift_impl!` (`num-traits/src/ops/checked.rs`).
/// Checked left shift for integer primitive `T`.
pub fn checkedShl(comptime T: type, a: T, rhs: u32): T? {
    if (rhs >= (@bitSizeOf(T) as u32)) { return null; }
    let s = rhs as std.math.Log2Int(T);
    return a << s;
}

/// Checked right shift for integer primitive `T`.
pub fn checkedShr(comptime T: type, a: T, rhs: u32): T? {
    if (rhs >= (@bitSizeOf(T) as u32)) { return null; }
    let s = rhs as std.math.Log2Int(T);
    return a >> s;
}

// ============================================================================
// Concrete Implementations for All 12 Integer Primitives
// ============================================================================

impl CheckedAdd for u8 { pub fn checked_add(v: u8): u8? { return checkedAdd(u8, _, v); } }
impl CheckedAdd for u16 { pub fn checked_add(v: u16): u16? { return checkedAdd(u16, _, v); } }
impl CheckedAdd for u32 { pub fn checked_add(v: u32): u32? { return checkedAdd(u32, _, v); } }
impl CheckedAdd for u64 { pub fn checked_add(v: u64): u64? { return checkedAdd(u64, _, v); } }
impl CheckedAdd for usize { pub fn checked_add(v: usize): usize? { return checkedAdd(usize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedAdd for u128 { pub fn checked_add(v: u128): u128? { return checkedAdd(u128, _, v); } }
impl CheckedAdd for i8 { pub fn checked_add(v: i8): i8? { return checkedAdd(i8, _, v); } }
impl CheckedAdd for i16 { pub fn checked_add(v: i16): i16? { return checkedAdd(i16, _, v); } }
impl CheckedAdd for i32 { pub fn checked_add(v: i32): i32? { return checkedAdd(i32, _, v); } }
impl CheckedAdd for i64 { pub fn checked_add(v: i64): i64? { return checkedAdd(i64, _, v); } }
impl CheckedAdd for isize { pub fn checked_add(v: isize): isize? { return checkedAdd(isize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedAdd for i128 { pub fn checked_add(v: i128): i128? { return checkedAdd(i128, _, v); } }

impl CheckedSub for u8 { pub fn checked_sub(v: u8): u8? { return checkedSub(u8, _, v); } }
impl CheckedSub for u16 { pub fn checked_sub(v: u16): u16? { return checkedSub(u16, _, v); } }
impl CheckedSub for u32 { pub fn checked_sub(v: u32): u32? { return checkedSub(u32, _, v); } }
impl CheckedSub for u64 { pub fn checked_sub(v: u64): u64? { return checkedSub(u64, _, v); } }
impl CheckedSub for usize { pub fn checked_sub(v: usize): usize? { return checkedSub(usize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedSub for u128 { pub fn checked_sub(v: u128): u128? { return checkedSub(u128, _, v); } }
impl CheckedSub for i8 { pub fn checked_sub(v: i8): i8? { return checkedSub(i8, _, v); } }
impl CheckedSub for i16 { pub fn checked_sub(v: i16): i16? { return checkedSub(i16, _, v); } }
impl CheckedSub for i32 { pub fn checked_sub(v: i32): i32? { return checkedSub(i32, _, v); } }
impl CheckedSub for i64 { pub fn checked_sub(v: i64): i64? { return checkedSub(i64, _, v); } }
impl CheckedSub for isize { pub fn checked_sub(v: isize): isize? { return checkedSub(isize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedSub for i128 { pub fn checked_sub(v: i128): i128? { return checkedSub(i128, _, v); } }

impl CheckedMul for u8 { pub fn checked_mul(v: u8): u8? { return checkedMul(u8, _, v); } }
impl CheckedMul for u16 { pub fn checked_mul(v: u16): u16? { return checkedMul(u16, _, v); } }
impl CheckedMul for u32 { pub fn checked_mul(v: u32): u32? { return checkedMul(u32, _, v); } }
impl CheckedMul for u64 { pub fn checked_mul(v: u64): u64? { return checkedMul(u64, _, v); } }
impl CheckedMul for usize { pub fn checked_mul(v: usize): usize? { return checkedMul(usize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedMul for u128 { pub fn checked_mul(v: u128): u128? { return checkedMul(u128, _, v); } }
impl CheckedMul for i8 { pub fn checked_mul(v: i8): i8? { return checkedMul(i8, _, v); } }
impl CheckedMul for i16 { pub fn checked_mul(v: i16): i16? { return checkedMul(i16, _, v); } }
impl CheckedMul for i32 { pub fn checked_mul(v: i32): i32? { return checkedMul(i32, _, v); } }
impl CheckedMul for i64 { pub fn checked_mul(v: i64): i64? { return checkedMul(i64, _, v); } }
impl CheckedMul for isize { pub fn checked_mul(v: isize): isize? { return checkedMul(isize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedMul for i128 { pub fn checked_mul(v: i128): i128? { return checkedMul(i128, _, v); } }

impl CheckedDiv for u8 { pub fn checked_div(v: u8): u8? { return checkedDivUnsigned(u8, _, v); } }
impl CheckedDiv for u16 { pub fn checked_div(v: u16): u16? { return checkedDivUnsigned(u16, _, v); } }
impl CheckedDiv for u32 { pub fn checked_div(v: u32): u32? { return checkedDivUnsigned(u32, _, v); } }
impl CheckedDiv for u64 { pub fn checked_div(v: u64): u64? { return checkedDivUnsigned(u64, _, v); } }
impl CheckedDiv for usize { pub fn checked_div(v: usize): usize? { return checkedDivUnsigned(usize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedDiv for u128 { pub fn checked_div(v: u128): u128? { return checkedDivUnsigned(u128, _, v); } }
impl CheckedDiv for i8 { pub fn checked_div(v: i8): i8? { return checkedDivSigned(i8, _, v); } }
impl CheckedDiv for i16 { pub fn checked_div(v: i16): i16? { return checkedDivSigned(i16, _, v); } }
impl CheckedDiv for i32 { pub fn checked_div(v: i32): i32? { return checkedDivSigned(i32, _, v); } }
impl CheckedDiv for i64 { pub fn checked_div(v: i64): i64? { return checkedDivSigned(i64, _, v); } }
impl CheckedDiv for isize { pub fn checked_div(v: isize): isize? { return checkedDivSigned(isize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedDiv for i128 { pub fn checked_div(v: i128): i128? { return checkedDivSigned(i128, _, v); } }

impl CheckedRem for u8 { pub fn checked_rem(v: u8): u8? { return checkedRemUnsigned(u8, _, v); } }
impl CheckedRem for u16 { pub fn checked_rem(v: u16): u16? { return checkedRemUnsigned(u16, _, v); } }
impl CheckedRem for u32 { pub fn checked_rem(v: u32): u32? { return checkedRemUnsigned(u32, _, v); } }
impl CheckedRem for u64 { pub fn checked_rem(v: u64): u64? { return checkedRemUnsigned(u64, _, v); } }
impl CheckedRem for usize { pub fn checked_rem(v: usize): usize? { return checkedRemUnsigned(usize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedRem for u128 { pub fn checked_rem(v: u128): u128? { return checkedRemUnsigned(u128, _, v); } }
impl CheckedRem for i8 { pub fn checked_rem(v: i8): i8? { return checkedRemSigned(i8, _, v); } }
impl CheckedRem for i16 { pub fn checked_rem(v: i16): i16? { return checkedRemSigned(i16, _, v); } }
impl CheckedRem for i32 { pub fn checked_rem(v: i32): i32? { return checkedRemSigned(i32, _, v); } }
impl CheckedRem for i64 { pub fn checked_rem(v: i64): i64? { return checkedRemSigned(i64, _, v); } }
impl CheckedRem for isize { pub fn checked_rem(v: isize): isize? { return checkedRemSigned(isize, _, v); } }
@cfg(FEATURE_I128)
impl CheckedRem for i128 { pub fn checked_rem(v: i128): i128? { return checkedRemSigned(i128, _, v); } }

impl CheckedNeg for u8 { pub fn checked_neg(): u8? { return checkedNegUnsigned(u8, _); } }
impl CheckedNeg for u16 { pub fn checked_neg(): u16? { return checkedNegUnsigned(u16, _); } }
impl CheckedNeg for u32 { pub fn checked_neg(): u32? { return checkedNegUnsigned(u32, _); } }
impl CheckedNeg for u64 { pub fn checked_neg(): u64? { return checkedNegUnsigned(u64, _); } }
impl CheckedNeg for usize { pub fn checked_neg(): usize? { return checkedNegUnsigned(usize, _); } }
@cfg(FEATURE_I128)
impl CheckedNeg for u128 { pub fn checked_neg(): u128? { return checkedNegUnsigned(u128, _); } }
impl CheckedNeg for i8 { pub fn checked_neg(): i8? { return checkedNegSigned(i8, _); } }
impl CheckedNeg for i16 { pub fn checked_neg(): i16? { return checkedNegSigned(i16, _); } }
impl CheckedNeg for i32 { pub fn checked_neg(): i32? { return checkedNegSigned(i32, _); } }
impl CheckedNeg for i64 { pub fn checked_neg(): i64? { return checkedNegSigned(i64, _); } }
impl CheckedNeg for isize { pub fn checked_neg(): isize? { return checkedNegSigned(isize, _); } }
@cfg(FEATURE_I128)
impl CheckedNeg for i128 { pub fn checked_neg(): i128? { return checkedNegSigned(i128, _); } }

impl CheckedShl for u8 { pub fn checked_shl(rhs: u32): u8? { return checkedShl(u8, _, rhs); } }
impl CheckedShl for u16 { pub fn checked_shl(rhs: u32): u16? { return checkedShl(u16, _, rhs); } }
impl CheckedShl for u32 { pub fn checked_shl(rhs: u32): u32? { return checkedShl(u32, _, rhs); } }
impl CheckedShl for u64 { pub fn checked_shl(rhs: u32): u64? { return checkedShl(u64, _, rhs); } }
impl CheckedShl for usize { pub fn checked_shl(rhs: u32): usize? { return checkedShl(usize, _, rhs); } }
@cfg(FEATURE_I128)
impl CheckedShl for u128 { pub fn checked_shl(rhs: u32): u128? { return checkedShl(u128, _, rhs); } }
impl CheckedShl for i8 { pub fn checked_shl(rhs: u32): i8? { return checkedShl(i8, _, rhs); } }
impl CheckedShl for i16 { pub fn checked_shl(rhs: u32): i16? { return checkedShl(i16, _, rhs); } }
impl CheckedShl for i32 { pub fn checked_shl(rhs: u32): i32? { return checkedShl(i32, _, rhs); } }
impl CheckedShl for i64 { pub fn checked_shl(rhs: u32): i64? { return checkedShl(i64, _, rhs); } }
impl CheckedShl for isize { pub fn checked_shl(rhs: u32): isize? { return checkedShl(isize, _, rhs); } }
@cfg(FEATURE_I128)
impl CheckedShl for i128 { pub fn checked_shl(rhs: u32): i128? { return checkedShl(i128, _, rhs); } }

impl CheckedShr for u8 { pub fn checked_shr(rhs: u32): u8? { return checkedShr(u8, _, rhs); } }
impl CheckedShr for u16 { pub fn checked_shr(rhs: u32): u16? { return checkedShr(u16, _, rhs); } }
impl CheckedShr for u32 { pub fn checked_shr(rhs: u32): u32? { return checkedShr(u32, _, rhs); } }
impl CheckedShr for u64 { pub fn checked_shr(rhs: u32): u64? { return checkedShr(u64, _, rhs); } }
impl CheckedShr for usize { pub fn checked_shr(rhs: u32): usize? { return checkedShr(usize, _, rhs); } }
@cfg(FEATURE_I128)
impl CheckedShr for u128 { pub fn checked_shr(rhs: u32): u128? { return checkedShr(u128, _, rhs); } }
impl CheckedShr for i8 { pub fn checked_shr(rhs: u32): i8? { return checkedShr(i8, _, rhs); } }
impl CheckedShr for i16 { pub fn checked_shr(rhs: u32): i16? { return checkedShr(i16, _, rhs); } }
impl CheckedShr for i32 { pub fn checked_shr(rhs: u32): i32? { return checkedShr(i32, _, rhs); } }
impl CheckedShr for i64 { pub fn checked_shr(rhs: u32): i64? { return checkedShr(i64, _, rhs); } }
impl CheckedShr for isize { pub fn checked_shr(rhs: u32): isize? { return checkedShr(isize, _, rhs); } }
@cfg(FEATURE_I128)
impl CheckedShr for i128 { pub fn checked_shr(rhs: u32): i128? { return checkedShr(i128, _, rhs); } }

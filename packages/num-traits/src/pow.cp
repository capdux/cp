// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Exponentiation trait (`Pow<RHS>`), exponentiation by squaring (`pow`),
/// and overflow-checked exponentiation (`checked_pow`).
///
/// Mirrors `num-traits/src/pow.rs` (v0.2.19).

import { Wrapping, FEATURE_STD, FEATURE_I128 } from "./identities.cp";
import { checkedMul } from "./ops_checked.cp";
import { floatPowi } from "./float.cp";

// ============================================================================
// Pow<RHS> Trait
// ============================================================================

/// Binary operator for raising a value to a power (mirrors `num_traits::Pow<RHS>`).
pub trait Pow<RHS> {
    /// Returns `self` raised to the power `rhs`.
    fn pow(rhs: RHS): Self;
}

// ============================================================================
// Generic Exponentiation by Squaring (`pow`, `checked_pow`, `pow_impl!`)
// ============================================================================

/// Internal exponentiation-by-squaring helper avoiding method-name shadowing in `impl Pow`.
pub fn powBySquaring(comptime T: type, base: T, exp: usize): T {
    if (exp == 0) {
        return 1 as T;
    }
    let b: T = base;
    let e: usize = exp;
    while ((e & 1) == 0) {
        b = b * b;
        e = e >> 1;
    }
    if (e == 1) {
        return b;
    }
    let acc: T = b;
    while (e > 1) {
        e = e >> 1;
        b = b * b;
        if ((e & 1) == 1) {
            acc = acc * b;
        }
    }
    return acc;
}

/// Raises a value to the power of `exp` using exponentiation by squaring.
///
/// Note that `0^0` (`pow(T, 0, 0)`) returns `1`.
pub fn pow(comptime T: type, base: T, exp: usize): T {
    return powBySquaring(T, base, exp);
}

/// Raises an integer value to the power of `exp`, returning `null` if overflow occurs.
///
/// Note that `0^0` (`checked_pow(T, 0, 0)`) returns `1`.
pub fn checked_pow(comptime T: type, base: T, exp: usize): T? {
    if (exp == 0) {
        return 1 as T;
    }
    let b: T = base;
    let e: usize = exp;
    while ((e & 1) == 0) {
        let next_b = checkedMul(T, b, b);
        if (next_b == null) { return null; }
        b = next_b ?? (0 as T);
        e = e >> 1;
    }
    if (e == 1) {
        return b;
    }
    let acc: T = b;
    while (e > 1) {
        e = e >> 1;
        let next_b = checkedMul(T, b, b);
        if (next_b == null) { return null; }
        b = next_b ?? (0 as T);
        if ((e & 1) == 1) {
            let next_acc = checkedMul(T, acc, b);
            if (next_acc == null) { return null; }
            acc = next_acc ?? (0 as T);
        }
    }
    return acc;
}

/// Wrapping exponentiation by squaring for `Wrapping<T>`.
/// Ported from Rust `macro_rules! pow_impl!` (`num-traits/src/pow.rs`).
pub fn wrappingPow(comptime T: type, base: Wrapping<T>, exp: usize): Wrapping<T> {
    if (exp == 0) {
        return Wrapping<T>.new(1 as T);
    }
    let b: T = base.value;
    let e: usize = exp;
    while ((e & 1) == 0) {
        let pair = @mulWithOverflow(b, b);
        b = pair[0];
        e = e >> 1;
    }
    if (e == 1) {
        return Wrapping<T>.new(b);
    }
    let acc: T = b;
    while (e > 1) {
        e = e >> 1;
        let pb = @mulWithOverflow(b, b);
        b = pb[0];
        if ((e & 1) == 1) {
            let pa = @mulWithOverflow(acc, b);
            acc = pa[0];
        }
    }
    return Wrapping<T>.new(acc);
}

// ============================================================================
// Concrete `Pow` Implementations (all 12 integer primitives + `f32`/`f64`)
// ============================================================================

impl Pow<u32> for u8 { pub fn pow(rhs: u32): u8 { return powBySquaring(u8, _, rhs as usize); } }
impl Pow<u32> for i8 { pub fn pow(rhs: u32): i8 { return powBySquaring(i8, _, rhs as usize); } }
impl Pow<u32> for u16 { pub fn pow(rhs: u32): u16 { return powBySquaring(u16, _, rhs as usize); } }
impl Pow<u32> for i16 { pub fn pow(rhs: u32): i16 { return powBySquaring(i16, _, rhs as usize); } }
impl Pow<u32> for u32 { pub fn pow(rhs: u32): u32 { return powBySquaring(u32, _, rhs as usize); } }
impl Pow<u32> for i32 { pub fn pow(rhs: u32): i32 { return powBySquaring(i32, _, rhs as usize); } }
impl Pow<u32> for u64 { pub fn pow(rhs: u32): u64 { return powBySquaring(u64, _, rhs as usize); } }
impl Pow<u32> for i64 { pub fn pow(rhs: u32): i64 { return powBySquaring(i64, _, rhs as usize); } }
@cfg(FEATURE_I128)
impl Pow<u32> for u128 { pub fn pow(rhs: u32): u128 { return powBySquaring(u128, _, rhs as usize); } }
@cfg(FEATURE_I128)
impl Pow<u32> for i128 { pub fn pow(rhs: u32): i128 { return powBySquaring(i128, _, rhs as usize); } }
impl Pow<u32> for usize { pub fn pow(rhs: u32): usize { return powBySquaring(usize, _, rhs as usize); } }
impl Pow<u32> for isize { pub fn pow(rhs: u32): isize { return powBySquaring(isize, _, rhs as usize); } }

impl Pow<usize> for u8 { pub fn pow(rhs: usize): u8 { return powBySquaring(u8, _, rhs); } }
impl Pow<usize> for i8 { pub fn pow(rhs: usize): i8 { return powBySquaring(i8, _, rhs); } }
impl Pow<usize> for u16 { pub fn pow(rhs: usize): u16 { return powBySquaring(u16, _, rhs); } }
impl Pow<usize> for i16 { pub fn pow(rhs: usize): i16 { return powBySquaring(i16, _, rhs); } }
impl Pow<usize> for u32 { pub fn pow(rhs: usize): u32 { return powBySquaring(u32, _, rhs); } }
impl Pow<usize> for i32 { pub fn pow(rhs: usize): i32 { return powBySquaring(i32, _, rhs); } }
impl Pow<usize> for u64 { pub fn pow(rhs: usize): u64 { return powBySquaring(u64, _, rhs); } }
impl Pow<usize> for i64 { pub fn pow(rhs: usize): i64 { return powBySquaring(i64, _, rhs); } }
@cfg(FEATURE_I128)
impl Pow<usize> for u128 { pub fn pow(rhs: usize): u128 { return powBySquaring(u128, _, rhs); } }
@cfg(FEATURE_I128)
impl Pow<usize> for i128 { pub fn pow(rhs: usize): i128 { return powBySquaring(i128, _, rhs); } }
impl Pow<usize> for usize { pub fn pow(rhs: usize): usize { return powBySquaring(usize, _, rhs); } }
impl Pow<usize> for isize { pub fn pow(rhs: usize): isize { return powBySquaring(isize, _, rhs); } }

@cfg(FEATURE_STD)
impl Pow<i32> for f32 { pub fn pow(rhs: i32): f32 { return floatPowi(f32, _, rhs); } }
@cfg(FEATURE_STD)
impl Pow<i32> for f64 { pub fn pow(rhs: i32): f64 { return floatPowi(f64, _, rhs); } }
@cfg(FEATURE_STD)
impl Pow<f32> for f32 { pub fn pow(rhs: f32): f32 { return std.math.pow(f32, _, rhs); } }
@cfg(FEATURE_STD)
impl Pow<f64> for f64 { pub fn pow(rhs: f64): f64 { return std.math.pow(f64, _, rhs); } }

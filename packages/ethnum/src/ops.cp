// Compound assignment operators and mixed-width primitive arithmetic operations for `U256` and `I256`.
// Mirrors `crates.io/ethnum@1.5.3/src/macros/ops.rs`, `uint/ops.rs`, and `int/ops.rs`.

import {
    OverflowResult,
    DivRemResult,
} from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";

// ============================================================================
// In-place compound assignment operators for `U256` (`AddAssign`, `SubAssign`, ...)
// ============================================================================

pub fn u256AddAssign(dst: *U256, rhs: U256) {
    dst.* = dst.wrappingAdd(rhs);
}

pub fn u256SubAssign(dst: *U256, rhs: U256) {
    dst.* = dst.wrappingSub(rhs);
}

pub fn u256MulAssign(dst: *U256, rhs: U256) {
    dst.* = dst.wrappingMul(rhs);
}

pub fn u256DivAssign(dst: *U256, rhs: U256) {
    dst.* = dst.wrappingDiv(rhs);
}

pub fn u256RemAssign(dst: *U256, rhs: U256) {
    dst.* = dst.wrappingRem(rhs);
}

pub fn u256BitAndAssign(dst: *U256, rhs: U256) {
    dst.* = dst.bitAnd(rhs);
}

pub fn u256BitOrAssign(dst: *U256, rhs: U256) {
    dst.* = dst.bitOr(rhs);
}

pub fn u256BitXorAssign(dst: *U256, rhs: U256) {
    dst.* = dst.bitXor(rhs);
}

pub fn u256ShlAssign(dst: *U256, rhs: u32) {
    dst.* = dst.wrappingShl(rhs);
}

pub fn u256ShrAssign(dst: *U256, rhs: u32) {
    dst.* = dst.wrappingShr(rhs);
}

// ============================================================================
// In-place compound assignment operators for `I256`
// ============================================================================

pub fn i256AddAssign(dst: *I256, rhs: I256) {
    dst.* = dst.wrappingAdd(rhs);
}

pub fn i256SubAssign(dst: *I256, rhs: I256) {
    dst.* = dst.wrappingSub(rhs);
}

pub fn i256MulAssign(dst: *I256, rhs: I256) {
    dst.* = dst.wrappingMul(rhs);
}

pub fn i256DivAssign(dst: *I256, rhs: I256) {
    dst.* = dst.wrappingDiv(rhs);
}

pub fn i256RemAssign(dst: *I256, rhs: I256) {
    dst.* = dst.wrappingRem(rhs);
}

pub fn i256BitAndAssign(dst: *I256, rhs: I256) {
    dst.* = dst.bitAnd(rhs);
}

pub fn i256BitOrAssign(dst: *I256, rhs: I256) {
    dst.* = dst.bitOr(rhs);
}

pub fn i256BitXorAssign(dst: *I256, rhs: I256) {
    dst.* = dst.bitXor(rhs);
}

pub fn i256ShlAssign(dst: *I256, rhs: u32) {
    dst.* = dst.wrappingShl(rhs);
}

pub fn i256ShrAssign(dst: *I256, rhs: u32) {
    dst.* = dst.wrappingShr(rhs);
}

// ============================================================================
// Mixed-width `U256` + `u64` / `u128` arithmetic (matching `impl Add<u128> for U256`, etc.)
// ============================================================================

pub fn u256AddU64(a: U256, b: u64): U256 {
    return a.wrappingAdd(U256.fromU64(b));
}

pub fn u256SubU64(a: U256, b: u64): U256 {
    return a.wrappingSub(U256.fromU64(b));
}

pub fn u256MulU64(a: U256, b: u64): U256 {
    return a.wrappingMul(U256.fromU64(b));
}

pub fn u256DivU64(a: U256, b: u64): U256 {
    return a.wrappingDiv(U256.fromU64(b));
}

pub fn u256RemU64(a: U256, b: u64): u64 {
    return a.wrappingRem(U256.fromU64(b)).asU64();
}

pub fn u256CheckedAddU64(a: U256, b: u64): U256? {
    return a.checkedAdd(U256.fromU64(b));
}

pub fn u256CheckedSubU64(a: U256, b: u64): U256? {
    return a.checkedSub(U256.fromU64(b));
}

pub fn u256CheckedMulU64(a: U256, b: u64): U256? {
    return a.checkedMul(U256.fromU64(b));
}

pub fn u256CheckedDivU64(a: U256, b: u64): U256? {
    return a.checkedDiv(U256.fromU64(b));
}

pub fn u256SaturatingAddU64(a: U256, b: u64): U256 {
    return a.saturatingAdd(U256.fromU64(b));
}

pub fn u256SaturatingSubU64(a: U256, b: u64): U256 {
    return a.saturatingSub(U256.fromU64(b));
}

pub fn u256SaturatingMulU64(a: U256, b: u64): U256 {
    return a.saturatingMul(U256.fromU64(b));
}

pub fn u256AddU128(a: U256, b: u128): U256 {
    return a.wrappingAdd(U256.new(b));
}

pub fn u256SubU128(a: U256, b: u128): U256 {
    return a.wrappingSub(U256.new(b));
}

pub fn u256MulU128(a: U256, b: u128): U256 {
    return a.wrappingMul(U256.new(b));
}

pub fn u256DivU128(a: U256, b: u128): U256 {
    return a.wrappingDiv(U256.new(b));
}

pub fn u256RemU128(a: U256, b: u128): u128 {
    return a.wrappingRem(U256.new(b)).asU128();
}

pub fn u256CheckedAddU128(a: U256, b: u128): U256? {
    return a.checkedAdd(U256.new(b));
}

pub fn u256CheckedSubU128(a: U256, b: u128): U256? {
    return a.checkedSub(U256.new(b));
}

pub fn u256CheckedMulU128(a: U256, b: u128): U256? {
    return a.checkedMul(U256.new(b));
}

pub fn u256CheckedDivU128(a: U256, b: u128): U256? {
    return a.checkedDiv(U256.new(b));
}

pub fn u256SaturatingAddU128(a: U256, b: u128): U256 {
    return a.saturatingAdd(U256.new(b));
}

pub fn u256SaturatingSubU128(a: U256, b: u128): U256 {
    return a.saturatingSub(U256.new(b));
}

pub fn u256SaturatingMulU128(a: U256, b: u128): U256 {
    return a.saturatingMul(U256.new(b));
}

// ============================================================================
// Mixed-width `I256` + `i64` / `i128` arithmetic
// ============================================================================

pub fn i256AddI64(a: I256, b: i64): I256 {
    return a.wrappingAdd(I256.fromI64(b));
}

pub fn i256SubI64(a: I256, b: i64): I256 {
    return a.wrappingSub(I256.fromI64(b));
}

pub fn i256MulI64(a: I256, b: i64): I256 {
    return a.wrappingMul(I256.fromI64(b));
}

pub fn i256DivI64(a: I256, b: i64): I256 {
    return a.wrappingDiv(I256.fromI64(b));
}

pub fn i256RemI64(a: I256, b: i64): i64 {
    return a.wrappingRem(I256.fromI64(b)).asI64();
}

pub fn i256CheckedAddI64(a: I256, b: i64): I256? {
    return a.checkedAdd(I256.fromI64(b));
}

pub fn i256CheckedSubI64(a: I256, b: i64): I256? {
    return a.checkedSub(I256.fromI64(b));
}

pub fn i256CheckedMulI64(a: I256, b: i64): I256? {
    return a.checkedMul(I256.fromI64(b));
}

pub fn i256CheckedDivI64(a: I256, b: i64): I256? {
    return a.checkedDiv(I256.fromI64(b));
}

pub fn i256AddI128(a: I256, b: i128): I256 {
    return a.wrappingAdd(I256.new(b));
}

pub fn i256SubI128(a: I256, b: i128): I256 {
    return a.wrappingSub(I256.new(b));
}

pub fn i256MulI128(a: I256, b: i128): I256 {
    return a.wrappingMul(I256.new(b));
}

pub fn i256DivI128(a: I256, b: i128): I256 {
    return a.wrappingDiv(I256.new(b));
}

pub fn i256RemI128(a: I256, b: i128): i128 {
    return a.wrappingRem(I256.new(b)).asI128();
}

pub fn i256CheckedAddI128(a: I256, b: i128): I256? {
    return a.checkedAdd(I256.new(b));
}

pub fn i256CheckedSubI128(a: I256, b: i128): I256? {
    return a.checkedSub(I256.new(b));
}

pub fn i256CheckedMulI128(a: I256, b: i128): I256? {
    return a.checkedMul(I256.new(b));
}

pub fn i256CheckedDivI128(a: I256, b: i128): I256? {
    return a.checkedDiv(I256.new(b));
}

// ============================================================================
// Bit-level accessors & bit-slice extraction for `U256` and `I256`
// ============================================================================

/// Read bit `idx` (`0..255`, where 0 is LSB) of a `U256`. Returns `false` if `idx >= 256`.
pub fn u256Bit(v: U256, idx: u32): bool {
    if (idx >= 256) {
        return false;
    }
    return (v.wrappingShr(idx).asU8() & 1) == 1;
}

/// Return a copy of `v` with bit `idx` set to `1` (no-op if `idx >= 256`).
pub fn u256SetBit(v: U256, idx: u32): U256 {
    if (idx >= 256) {
        return v;
    }
    return v.bitOr(U256.ONE.wrappingShl(idx));
}

/// Return a copy of `v` with bit `idx` cleared to `0` (no-op if `idx >= 256`).
pub fn u256ClearBit(v: U256, idx: u32): U256 {
    if (idx >= 256) {
        return v;
    }
    return v.bitAnd(U256.ONE.wrappingShl(idx).bitNot());
}

/// Return a copy of `v` with bit `idx` toggled (no-op if `idx >= 256`).
pub fn u256ToggleBit(v: U256, idx: u32): U256 {
    if (idx >= 256) {
        return v;
    }
    return v.bitXor(U256.ONE.wrappingShl(idx));
}

/// Extract `width` bits starting at bit offset `start` (`(v >> start) & ((1 << width) - 1)`).
pub fn u256BitRange(v: U256, start: u32, width: u32): U256 {
    if (width == 0 || start >= 256) {
        return U256.ZERO;
    }
    const shifted = v.wrappingShr(start);
    if (width >= 256) {
        return shifted;
    }
    const mask = U256.ONE.wrappingShl(width).wrappingSub(U256.ONE);
    return shifted.bitAnd(mask);
}

/// Read bit `idx` (`0..255`) of an `I256`.
pub fn i256Bit(v: I256, idx: u32): bool {
    return u256Bit(v.asU256(), idx);
}

/// Unbounded logical left shift (`0` when `rhs >= 256`, matching Rust `unbounded_shl`).
pub fn u256UnboundedShl(v: U256, rhs: u32): U256 {
    if (rhs >= 256) { return U256.ZERO; }
    return v.wrappingShl(rhs);
}

/// Unbounded logical right shift (`0` when `rhs >= 256`, matching Rust `unbounded_shr`).
pub fn u256UnboundedShr(v: U256, rhs: u32): U256 {
    if (rhs >= 256) { return U256.ZERO; }
    return v.wrappingShr(rhs);
}

/// Unbounded left shift for `I256` (`0` when `rhs >= 256`).
pub fn i256UnboundedShl(v: I256, rhs: u32): I256 {
    if (rhs >= 256) { return I256.ZERO; }
    return v.wrappingShl(rhs);
}

/// Unbounded arithmetic right shift for `I256` (`-1` or `0` when `rhs >= 256`).
pub fn i256UnboundedShr(v: I256, rhs: u32): I256 {
    if (rhs >= 256) {
        return if (v.isNegative()) I256.MINUS_ONE else I256.ZERO;
    }
    return v.wrappingShr(rhs);
}

// Extended Rust 1.7x/1.8x 256-bit integer utilities: strict/error-returning arithmetic,
// `carryingMul`, `wideningMulAdd`, signed `divFloor`, `isMultipleOf`, signed subtraction on `U256`,
// range iterators (`U256Range`, `I256Range`), and ergonomic string parsing/formatting wrappers.

const std = @import("std");
import {
    Ordering,
    OverflowResult,
    WideningMulResult,
    TryFromIntError,
    ParseIntError,
    FormatError,
} from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";
import { U512 } from "./uint512.cp";
import {
    parseU256Dec,
    parseU256Hex,
    parseU256Prefixed,
    parseU256Radix,
    parseI256Dec,
    parseI256Hex,
    parseI256Prefixed,
    parseI256Radix,
} from "./parse.cp";
import {
    formatU256DecAlloc,
    formatU256HexPrefixedAlloc,
    formatI256DecAlloc,
} from "./fmt.cp";

/// Error set for strict arithmetic operations that fail instead of wrapping or panicking.
pub const ArithError = error{
    Overflow,
    Underflow,
    DivisionByZero,
    ShiftOverflow,
};

// ============================================================================
// Strict (error-returning) arithmetic for `U256`
// ============================================================================

pub fn u256StrictAdd(a: U256, b: U256): ArithError!U256 {
    return a.checkedAdd(b) ?? return ArithError.Overflow;
}

pub fn u256StrictSub(a: U256, b: U256): ArithError!U256 {
    return a.checkedSub(b) ?? return ArithError.Underflow;
}

pub fn u256StrictMul(a: U256, b: U256): ArithError!U256 {
    return a.checkedMul(b) ?? return ArithError.Overflow;
}

pub fn u256StrictDiv(a: U256, b: U256): ArithError!U256 {
    return a.checkedDiv(b) ?? return ArithError.DivisionByZero;
}

pub fn u256StrictRem(a: U256, b: U256): ArithError!U256 {
    return a.checkedRem(b) ?? return ArithError.DivisionByZero;
}

pub fn u256StrictPow(a: U256, exp: u32): ArithError!U256 {
    return a.checkedPow(exp) ?? return ArithError.Overflow;
}

pub fn u256StrictShl(a: U256, rhs: u32): ArithError!U256 {
    return a.checkedShl(rhs) ?? return ArithError.ShiftOverflow;
}

pub fn u256StrictShr(a: U256, rhs: u32): ArithError!U256 {
    return a.checkedShr(rhs) ?? return ArithError.ShiftOverflow;
}

// ============================================================================
// Strict (error-returning) arithmetic for `I256`
// ============================================================================

pub fn i256StrictAdd(a: I256, b: I256): ArithError!I256 {
    return a.checkedAdd(b) ?? return ArithError.Overflow;
}

pub fn i256StrictSub(a: I256, b: I256): ArithError!I256 {
    return a.checkedSub(b) ?? return ArithError.Overflow;
}

pub fn i256StrictMul(a: I256, b: I256): ArithError!I256 {
    return a.checkedMul(b) ?? return ArithError.Overflow;
}

pub fn i256StrictDiv(a: I256, b: I256): ArithError!I256 {
    if (b.isZero()) {
        return ArithError.DivisionByZero;
    }
    return a.checkedDiv(b) ?? return ArithError.Overflow;
}

pub fn i256StrictRem(a: I256, b: I256): ArithError!I256 {
    if (b.isZero()) {
        return ArithError.DivisionByZero;
    }
    return a.checkedRem(b) ?? return ArithError.Overflow;
}

pub fn i256StrictNeg(a: I256): ArithError!I256 {
    return a.checkedNeg() ?? return ArithError.Overflow;
}

pub fn i256StrictAbs(a: I256): ArithError!I256 {
    return a.checkedAbs() ?? return ArithError.Overflow;
}

pub fn i256StrictPow(a: I256, exp: u32): ArithError!I256 {
    return a.checkedPow(exp) ?? return ArithError.Overflow;
}

// ============================================================================
// Additional Rust 1.7x/1.8x helpers (`carryingMul`, `divFloor`, `isMultipleOf`, etc.)
// ============================================================================

/// Compute `a * b + carry` returning exact 512-bit `(low, high)` (`U256::carrying_mul`).
pub fn u256CarryingMul(a: U256, b: U256, carry: U256): WideningMulResult(U256) {
    const prod = U512.mulU256(a, b);
    const sum = prod.wrappingAdd(U512.fromU256(carry));
    return WideningMulResult(U256){ .low = sum.low, .high = sum.high };
}

/// Compute `a * b + add1 + add2` returning exact 512-bit `(low, high)` (`carrying_mul_add`).
pub fn u256CarryingMulAdd(a: U256, b: U256, add1: U256, add2: U256): WideningMulResult(U256) {
    const prod = U512.mulU256(a, b);
    const s1 = prod.wrappingAdd(U512.fromU256(add1));
    const s2 = s1.wrappingAdd(U512.fromU256(add2));
    return WideningMulResult(U256){ .low = s2.low, .high = s2.high };
}

/// Checked ceiling division `ceil(a / b)`, returning `null` if `b == 0`.
pub fn u256CheckedDivCeil(a: U256, b: U256): U256? {
    if (b.isZero()) {
        return null;
    }
    return a.divCeil(b);
}

/// Returns `true` if `a` is an exact multiple of `b` (`U256::is_multiple_of`).
pub fn u256IsMultipleOf(a: U256, b: U256): bool {
    if (b.isZero()) {
        return a.isZero();
    }
    return a.wrappingRem(b).isZero();
}

/// Signed floor division `floor(a / b)` (rounds toward negative infinity, `I256::div_floor`).
/// Caller must ensure `b != 0`.
pub fn i256DivFloor(a: I256, b: I256): I256 {
    const dm = a.wrappingDivRem(b);
    if (!dm.rem.isZero() && (a.isNegative() != b.isNegative())) {
        return dm.quot.wrappingSub(I256.ONE);
    }
    return dm.quot;
}

/// Signed ceiling division `ceil(a / b)` (rounds toward positive infinity, `I256::div_ceil`).
/// Caller must ensure `b != 0`.
pub fn i256DivCeil(a: I256, b: I256): I256 {
    const dm = a.wrappingDivRem(b);
    if (!dm.rem.isZero() && (a.isNegative() == b.isNegative())) {
        return dm.quot.wrappingAdd(I256.ONE);
    }
    return dm.quot;
}

/// Checked signed floor division, returning `null` on `b == 0` or `MIN / -1`.
pub fn i256CheckedDivFloor(a: I256, b: I256): I256? {
    if (b.isZero() || (a.eql(I256.MIN) && b.eql(I256.MINUS_ONE))) {
        return null;
    }
    return i256DivFloor(a, b);
}

/// Checked signed ceiling division, returning `null` on `b == 0` or `MIN / -1`.
pub fn i256CheckedDivCeil(a: I256, b: I256): I256? {
    if (b.isZero() || (a.eql(I256.MIN) && b.eql(I256.MINUS_ONE))) {
        return null;
    }
    return i256DivCeil(a, b);
}

/// Overflowing subtraction of a signed `I256` from a `U256` (`u - rhs`).
pub fn u256OverflowingSubSigned(u: U256, rhs: I256): OverflowResult(U256) {
    const res = u.overflowingSub(rhs.asU256());
    return OverflowResult(U256){
        .value = res.value,
        .overflow = res.overflow != rhs.isNegative(),
    };
}

/// Checked subtraction of a signed `I256` from a `U256`.
pub fn u256CheckedSubSigned(u: U256, rhs: I256): U256? {
    const res = u256OverflowingSubSigned(u, rhs);
    if (res.overflow) { return null; }
    return res.value;
}

/// Saturating subtraction of a signed `I256` from a `U256`.
pub fn u256SaturatingSubSigned(u: U256, rhs: I256): U256 {
    const res = u256OverflowingSubSigned(u, rhs);
    if (!res.overflow) { return res.value; }
    return if (rhs.isNegative()) U256.MAX else U256.ZERO;
}

// ============================================================================
// Range iterators (`U256Range`, `I256Range`)
// ============================================================================

/// Half-open stepping iterator `[start, end)` over `U256` values.
pub struct U256Range {
    cur: U256,
    end: U256,
    step: U256,
    done: bool,

    pub static fn init(start: U256, end: U256): U256Range {
        return U256Range{
            .cur = start,
            .end = end,
            .step = U256.ONE,
            .done = start.ge(end),
        };
    }

    pub static fn initStep(start: U256, end: U256, step: U256): U256Range {
        return U256Range{
            .cur = start,
            .end = end,
            .step = step,
            .done = start.ge(end) || step.isZero(),
        };
    }

    pub fn next(*_): U256? {
        if (_.done) {
            return null;
        }
        const out = _.cur;
        const adv = _.cur.overflowingAdd(_.step);
        if (adv.overflow || adv.value.ge(_.end)) {
            _.done = true;
        } else {
            _.cur = adv.value;
        }
        return out;
    }
}

/// Half-open stepping iterator `[start, end)` over `I256` values.
pub struct I256Range {
    cur: I256,
    end: I256,
    step: I256,
    done: bool,

    pub static fn init(start: I256, end: I256): I256Range {
        return I256Range{
            .cur = start,
            .end = end,
            .step = I256.ONE,
            .done = start.ge(end),
        };
    }

    pub static fn initStep(start: I256, end: I256, step: I256): I256Range {
        return I256Range{
            .cur = start,
            .end = end,
            .step = step,
            .done = start.ge(end) || !step.isPositive(),
        };
    }

    pub fn next(*_): I256? {
        if (_.done) {
            return null;
        }
        const out = _.cur;
        const adv = _.cur.overflowingAdd(_.step);
        if (adv.overflow || adv.value.ge(_.end)) {
            _.done = true;
        } else {
            _.cur = adv.value;
        }
        return out;
    }
}

// ============================================================================
// Ergonomic string wrappers matching `U256::from_str_*` & `I256::from_str_*`
// ============================================================================

pub fn u256FromStr(src: []const u8): ParseIntError!U256 {
    return parseU256Dec(src);
}

pub fn u256FromStrHex(src: []const u8): ParseIntError!U256 {
    return parseU256Hex(src);
}

pub fn u256FromStrPrefixed(src: []const u8): ParseIntError!U256 {
    return parseU256Prefixed(src);
}

pub fn u256FromStrRadix(src: []const u8, radix: u32): ParseIntError!U256 {
    return parseU256Radix(src, radix);
}

pub fn i256FromStr(src: []const u8): ParseIntError!I256 {
    return parseI256Dec(src);
}

pub fn i256FromStrHex(src: []const u8): ParseIntError!I256 {
    return parseI256Hex(src);
}

pub fn i256FromStrPrefixed(src: []const u8): ParseIntError!I256 {
    return parseI256Prefixed(src);
}

pub fn i256FromStrRadix(src: []const u8, radix: u32): ParseIntError!I256 {
    return parseI256Radix(src, radix);
}

pub fn u256ToString(alloc: std.mem.Allocator, v: U256): FormatError![]u8 {
    return formatU256DecAlloc(alloc, v);
}

pub fn u256ToHexString(alloc: std.mem.Allocator, v: U256): FormatError![]u8 {
    return formatU256HexPrefixedAlloc(alloc, v);
}

pub fn i256ToString(alloc: std.mem.Allocator, v: I256): FormatError![]u8 {
    return formatI256DecAlloc(alloc, v);
}

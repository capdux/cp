// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Numeric traits for generic mathematics — 1:1 CP port of Rust `num-traits` v0.2.19.
///
/// Aggregates all 10 modular submodules (`identities`, `bounds`, `sign`, `cast`,
/// `float`, `int`, `ops_checked`, `ops_wrapping_sat`, `ops_euclid_bytes`, `pow`),
/// defines the core `Num` / `NumOps` / `NumAssign` trait hierarchy, radix string
/// parsing (`from_str_radix`), `clamp` / `clamp_min` / `clamp_max`, and preserves
/// legacy `@cap/num-traits` exports as thin wrappers.

import { FEATURE_STD, FEATURE_I128, Wrapping } from "./identities.cp";
import { I64_MAX, I64_MIN, U64_MAX } from "./bounds.cp";
import { checkedAdd, checkedSub, checkedMul } from "./ops_checked.cp";
import { saturatingAdd, saturatingSub, saturatingMul } from "./ops_wrapping_sat.cp";
import { checked_pow } from "./pow.cp";
import { primCountOnes, primLeadingZeros, primTrailingZeros, primRotateLeft, primRotateRight } from "./int.cp";
import { floatPowi } from "./float.cp";

// ============================================================================
// Re-export All 10 Submodules (Single Source of Truth)
// ============================================================================

export * from "./identities.cp";
export * from "./bounds.cp";
export * from "./sign.cp";
export * from "./cast.cp";
export * from "./float.cp";
export * from "./int.cp";
export * from "./ops_checked.cp";
export * from "./ops_wrapping_sat.cp";
export * from "./ops_euclid_bytes.cp";
export * from "./pow.cp";

// ============================================================================
// Parse Error Types (`FloatErrorKind`, `ParseFloatError`, `IntErrorKind`, `ParseIntError`)
// ============================================================================

/// Categorizes errors returned when parsing a floating-point number with `from_str_radix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FloatErrorKind {
    /// Input string was empty (or contained only a sign).
    Empty,
    /// Input string contained an invalid digit or malformed exponent.
    Invalid,
}

/// Error returned when parsing a floating-point number fails (mirrors `num_traits::ParseFloatError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseFloatError {
    /// Specific parse failure category.
    pub kind: FloatErrorKind,

    /// Human-readable error message mirroring `fmt::Display for ParseFloatError`.
    pub fn description(): string {
        if (_.kind == FloatErrorKind.Empty) {
            return "cannot parse float from empty string";
        }
        return "invalid float literal";
    }
}

/// Categorizes errors returned when parsing an integer with `from_str_radix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IntErrorKind {
    /// Input string was empty.
    Empty,
    /// Input string contained a character outside the requested radix.
    InvalidDigit,
    /// Value exceeded the target integer type's maximum bound.
    PosOverflow,
    /// Value was below the target integer type's minimum bound.
    NegOverflow,
    /// Radix was outside `2..=36`.
    InvalidRadix,
}

/// Error returned when parsing an integer fails (mirrors `core::num::ParseIntError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseIntError {
    /// Specific parse failure category.
    pub kind: IntErrorKind,

    /// Human-readable error message.
    pub fn description(): string {
        return match (_.kind) {
            IntErrorKind.Empty => "cannot parse integer from empty string",
            IntErrorKind.InvalidDigit => "invalid digit found in string",
            IntErrorKind.PosOverflow => "number too large to fit in target type",
            IntErrorKind.NegOverflow => "number too small to fit in target type",
            IntErrorKind.InvalidRadix => "radix must be in 2..=36",
        };
    }
}

/// Tagged parse result `(value, err)` for `from_str_radix`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ParseResult<T, E> {
    /// Parsed value when `err == null`.
    pub value: T,
    /// Parse error when parsing failed, or `null` on success.
    pub err: E?,

    /// Constructs a successful `ParseResult`.
    pub static fn ok(v: T): ParseResult<T, E> {
        return ParseResult<T, E>{ value: v, err: null };
    }

    /// Constructs a failed `ParseResult`.
    pub static fn fail(e: E): ParseResult<T, E> {
        return ParseResult<T, E>{ value: 0 as T, err: e };
    }

    /// Returns `true` if parsing succeeded.
    pub fn isOk(): bool {
        return _.err == null;
    }

    /// Returns `true` if parsing failed.
    pub fn isErr(): bool {
        return _.err != null;
    }

    /// Returns the parsed value or `fallback` on error.
    pub fn unwrapOr(fallback: T): T {
        if (_.err != null) { return fallback; }
        return _.value;
    }
}

// ============================================================================
// Core Numeric Trait Hierarchy (`Num`, `NumOps`, `NumRef`, `RefNum`, `NumAssign*`)
// ============================================================================

/// The base trait for numeric types, covering `0` and `1` values,
/// comparisons, basic numeric operations, and radix string conversion.
pub trait Num {
    /// Convert from a string and radix (typically `2..=36`).
    static fn from_str_radix(src: string, radix: u32): Self?;
}

/// Generic trait for types implementing basic numeric operations (`+`, `-`, `*`, `/`, `%`).
pub trait NumOps {
    /// Addition `self + rhs`.
    fn num_add(rhs: Self): Self;
    /// Subtraction `self - rhs`.
    fn num_sub(rhs: Self): Self;
    /// Multiplication `self * rhs`.
    fn num_mul(rhs: Self): Self;
    /// Division `self / rhs`.
    fn num_div(rhs: Self): Self;
    /// Remainder `self % rhs`.
    fn num_rem(rhs: Self): Self;
}

/// The trait for `Num` types which also implement numeric operations taking
/// the second operand by reference (mirrors `num_traits::NumRef`).
pub trait NumRef {}

/// The trait for `Num` references which implement numeric operations
/// (mirrors `num_traits::RefNum<Base>`).
pub trait RefNum {}

/// Generic trait for types implementing numeric assignment operators (`+=`, `-=`, `*=`, `/=`, `%=`).
pub trait NumAssignOps {
    /// Computes `self + rhs` for `+=`.
    fn add_assign_val(rhs: Self): Self;
    /// Computes `self - rhs` for `-=`.
    fn sub_assign_val(rhs: Self): Self;
    /// Computes `self * rhs` for `*=`.
    fn mul_assign_val(rhs: Self): Self;
    /// Computes `self / rhs` for `/=`.
    fn div_assign_val(rhs: Self): Self;
    /// Computes `self % rhs` for `%=`.
    fn rem_assign_val(rhs: Self): Self;
}

/// The trait for `Num` types which also implement assignment operators (mirrors `num_traits::NumAssign`).
pub trait NumAssign {}

/// The trait for `NumAssign` types taking the second operand by reference (mirrors `num_traits::NumAssignRef`).
pub trait NumAssignRef {}

// ============================================================================
// Radix Parsing Engine (migrated `int_trait_impl!`, `float_trait_impl!`, `forward!`, `constant!`)
// ============================================================================

/// Converts a single ASCII byte into its digit value in `0..radix`, or `null`.
fn asciiDigitValue(ch: u8, radix: u32): u32? {
    let val: u32 = 255;
    if (ch >= 48 && ch <= 57) {
        val = (ch - 48) as u32;
    } else if (ch >= 65 && ch <= 90) {
        val = (ch - 65 + 10) as u32;
    } else if (ch >= 97 && ch <= 122) {
        val = (ch - 97 + 10) as u32;
    } else {
        return null;
    }
    if (val >= radix) { return null; }
    return val;
}

/// Case-insensitive ASCII string equality helper (mirrors `num-traits/src/lib.rs::str_to_ascii_lower_eq_str`).
fn strToAsciiLowerEq(a: string, b: string): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        let ca: u8 = a[i];
        let lower: u8 = if (ca >= 65 && ca <= 90) { ca | 32 } else { ca };
        if (lower != b[i]) { return false; }
        i = i + 1;
    }
    return true;
}

/// Ported from Rust `macro_rules! int_trait_impl!` (`num-traits/src/lib.rs`).
/// Parses an unsigned integer of type `T` from `src` in base `radix` (`2..=36`).
pub fn parseUnsignedRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseIntError> {
    if (radix < 2 || radix > 36) {
        return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.InvalidRadix });
    }
    if (src.len == 0) {
        return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.Empty });
    }
    let idx: usize = 0;
    if (src[0] == 43) {
        idx = 1;
        if (idx >= src.len) {
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.Empty });
        }
    }
    let acc: T = 0 as T;
    let r: T = radix as T;
    while (idx < src.len) {
        let d_opt = asciiDigitValue(src[idx], radix);
        if (d_opt == null) {
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.InvalidDigit });
        }
        let d: T = (d_opt ?? 0) as T;
        let mul_opt = checkedMul(T, acc, r);
        if (mul_opt == null) {
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.PosOverflow });
        }
        let add_opt = checkedAdd(T, mul_opt ?? (0 as T), d);
        if (add_opt == null) {
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.PosOverflow });
        }
        acc = add_opt ?? (0 as T);
        idx = idx + 1;
    }
    return ParseResult<T, ParseIntError>.ok(acc);
}

/// Ported from Rust `macro_rules! int_trait_impl!` (`num-traits/src/lib.rs`).
/// Parses a signed integer of type `T` from `src` in base `radix` (`2..=36`).
pub fn parseSignedRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseIntError> {
    if (radix < 2 || radix > 36) {
        return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.InvalidRadix });
    }
    if (src.len == 0) {
        return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.Empty });
    }
    let idx: usize = 0;
    let neg: bool = false;
    if (src[0] == 45) {
        neg = true;
        idx = 1;
    } else if (src[0] == 43) {
        idx = 1;
    }
    if (idx >= src.len) {
        return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.Empty });
    }
    let acc: T = 0 as T;
    let r: T = radix as T;
    while (idx < src.len) {
        let d_opt = asciiDigitValue(src[idx], radix);
        if (d_opt == null) {
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: IntErrorKind.InvalidDigit });
        }
        let d: T = (d_opt ?? 0) as T;
        let mul_opt = checkedMul(T, acc, r);
        if (mul_opt == null) {
            let err_kind = if (neg) { IntErrorKind.NegOverflow } else { IntErrorKind.PosOverflow };
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: err_kind });
        }
        let next_opt = if (neg) {
            checkedSub(T, mul_opt ?? (0 as T), d)
        } else {
            checkedAdd(T, mul_opt ?? (0 as T), d)
        };
        if (next_opt == null) {
            let err_kind = if (neg) { IntErrorKind.NegOverflow } else { IntErrorKind.PosOverflow };
            return ParseResult<T, ParseIntError>.fail(ParseIntError{ kind: err_kind });
        }
        acc = next_opt ?? (0 as T);
        idx = idx + 1;
    }
    return ParseResult<T, ParseIntError>.ok(acc);
}

/// Ported from Rust `macro_rules! float_trait_impl!` (`num-traits/src/lib.rs`).
/// Parses a floating-point value of type `T` (`f32` or `f64`) from `src` in base `radix` (`2..=36`).
pub fn parseFloatRadix(comptime T: type, src: string, radix: u32): ParseResult<T, ParseFloatError> {
    if (src.len == 0) {
        return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Empty });
    }
    if (radix < 2 || radix > 36) {
        return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Invalid });
    }
    if (strToAsciiLowerEq(src, "inf") || strToAsciiLowerEq(src, "infinity")) {
        return ParseResult<T, ParseFloatError>.ok(std.math.inf(T));
    }
    if (strToAsciiLowerEq(src, "-inf") || strToAsciiLowerEq(src, "-infinity")) {
        return ParseResult<T, ParseFloatError>.ok(-std.math.inf(T));
    }
    if (strToAsciiLowerEq(src, "nan")) {
        return ParseResult<T, ParseFloatError>.ok(std.math.nan(T));
    }
    if (strToAsciiLowerEq(src, "-nan")) {
        return ParseResult<T, ParseFloatError>.ok(-std.math.nan(T));
    }

    let idx: usize = 0;
    let is_positive: bool = true;
    if (src[0] == 45) {
        is_positive = false;
        idx = 1;
        if (idx >= src.len) {
            return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Empty });
        }
    } else if (src[0] == 43) {
        idx = 1;
        if (idx >= src.len) {
            return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Empty });
        }
    }

    let sig: T = if (is_positive) { 0.0 as T } else { -0.0 as T };
    let r: T = radix as T;
    let saw_dot: bool = false;
    let exp_char: u8 = 0;
    let exp_offset: usize = 0;

    while (idx < src.len) {
        let ch: u8 = src[idx];
        let d_opt = asciiDigitValue(ch, radix);
        if (d_opt != null) {
            let d: T = (d_opt ?? 0) as T;
            sig = sig * r;
            if (is_positive) {
                sig = sig + d;
            } else {
                sig = sig - d;
            }
            idx = idx + 1;
        } else if (ch == 46) {
            saw_dot = true;
            idx = idx + 1;
            break;
        } else if (ch == 101 || ch == 69 || ch == 112 || ch == 80) {
            exp_char = ch;
            exp_offset = idx + 1;
            break;
        } else {
            return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Invalid });
        }
    }

    if (saw_dot && exp_char == 0) {
        let power: T = 1.0 as T;
        while (idx < src.len) {
            let ch: u8 = src[idx];
            let d_opt = asciiDigitValue(ch, radix);
            if (d_opt != null) {
                let d: T = (d_opt ?? 0) as T;
                power = power / r;
                if (is_positive) {
                    sig = sig + d * power;
                } else {
                    sig = sig - d * power;
                }
                idx = idx + 1;
            } else if (ch == 101 || ch == 69 || ch == 112 || ch == 80) {
                exp_char = ch;
                exp_offset = idx + 1;
                break;
            } else {
                return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Invalid });
            }
        }
    }

    let exp_scale: T = 1.0 as T;
    if (exp_char != 0) {
        let base: T = 1.0 as T;
        if ((exp_char == 101 || exp_char == 69) && radix == 10) {
            base = 10.0 as T;
        } else if ((exp_char == 112 || exp_char == 80) && radix == 16) {
            base = 2.0 as T;
        } else {
            return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Invalid });
        }
        let exp_str: string = src[exp_offset..src.len];
        let exp_res = parseSignedRadix(i32, exp_str, 10);
        if (exp_res.isErr()) {
            return ParseResult<T, ParseFloatError>.fail(ParseFloatError{ kind: FloatErrorKind.Invalid });
        }
        exp_scale = floatPowi(T, base, exp_res.value);
    }

    return ParseResult<T, ParseFloatError>.ok(sig * exp_scale);
}

/// Ported from Rust `macro_rules! forward!` (`num-traits/src/macros.rs`).
/// Generic identity forwarding helper used for trait delegation.
pub fn forwardValue(comptime T: type, val: T): T {
    return val;
}

/// Ported from Rust `macro_rules! constant!` (`num-traits/src/macros.rs`).
/// Casts a compile-time constant expression to numeric type `T`.
pub fn constantValue(comptime T: type, val: f64): T {
    return val as T;
}

// ============================================================================
// Concrete `Num` Implementations for All 14 Primitives
// ============================================================================

impl Num for usize { pub static fn from_str_radix(src: string, radix: u32): usize? { let r = parseUnsignedRadix(usize, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for u8 { pub static fn from_str_radix(src: string, radix: u32): u8? { let r = parseUnsignedRadix(u8, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for u16 { pub static fn from_str_radix(src: string, radix: u32): u16? { let r = parseUnsignedRadix(u16, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for u32 { pub static fn from_str_radix(src: string, radix: u32): u32? { let r = parseUnsignedRadix(u32, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for u64 { pub static fn from_str_radix(src: string, radix: u32): u64? { let r = parseUnsignedRadix(u64, src, radix); if (r.isErr()) { return null; } return r.value; } }
@cfg(FEATURE_I128)
impl Num for u128 { pub static fn from_str_radix(src: string, radix: u32): u128? { let r = parseUnsignedRadix(u128, src, radix); if (r.isErr()) { return null; } return r.value; } }

impl Num for isize { pub static fn from_str_radix(src: string, radix: u32): isize? { let r = parseSignedRadix(isize, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for i8 { pub static fn from_str_radix(src: string, radix: u32): i8? { let r = parseSignedRadix(i8, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for i16 { pub static fn from_str_radix(src: string, radix: u32): i16? { let r = parseSignedRadix(i16, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for i32 { pub static fn from_str_radix(src: string, radix: u32): i32? { let r = parseSignedRadix(i32, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for i64 { pub static fn from_str_radix(src: string, radix: u32): i64? { let r = parseSignedRadix(i64, src, radix); if (r.isErr()) { return null; } return r.value; } }
@cfg(FEATURE_I128)
impl Num for i128 { pub static fn from_str_radix(src: string, radix: u32): i128? { let r = parseSignedRadix(i128, src, radix); if (r.isErr()) { return null; } return r.value; } }

impl Num for f32 { pub static fn from_str_radix(src: string, radix: u32): f32? { let r = parseFloatRadix(f32, src, radix); if (r.isErr()) { return null; } return r.value; } }
impl Num for f64 { pub static fn from_str_radix(src: string, radix: u32): f64? { let r = parseFloatRadix(f64, src, radix); if (r.isErr()) { return null; } return r.value; } }

impl NumRef for i32 {}
impl NumRef for i64 {}
impl NumRef for u32 {}
impl NumRef for u64 {}
impl NumRef for f32 {}
impl NumRef for f64 {}

impl RefNum for i32 {}
impl RefNum for i64 {}
impl RefNum for u32 {}
impl RefNum for u64 {}
impl RefNum for f32 {}
impl RefNum for f64 {}

impl NumAssign for i32 {}
impl NumAssign for i64 {}
impl NumAssign for u32 {}
impl NumAssign for u64 {}
impl NumAssign for f32 {}
impl NumAssign for f64 {}

impl NumAssignRef for i32 {}
impl NumAssignRef for i64 {}
impl NumAssignRef for u32 {}
impl NumAssignRef for u64 {}
impl NumAssignRef for f32 {}
impl NumAssignRef for f64 {}

// ============================================================================
// Clamp Helpers (`clamp`, `clamp_min`, `clamp_max`)
// ============================================================================

/// A value bounded by a minimum and a maximum (mirrors `num_traits::clamp`).
///
/// Preserves `NaN` when `input` is `NaN`.
pub fn clamp(comptime T: type, input: T, min_val: T, max_val: T): T {
    if (input < min_val) { return min_val; }
    if (input > max_val) { return max_val; }
    return input;
}

/// A value bounded below by `min_val` (mirrors `num_traits::clamp_min`).
///
/// Preserves `NaN` when `input` is `NaN`.
pub fn clamp_min(comptime T: type, input: T, min_val: T): T {
    if (input < min_val) { return min_val; }
    return input;
}

/// A value bounded above by `max_val` (mirrors `num_traits::clamp_max`).
///
/// Preserves `NaN` when `input` is `NaN`.
pub fn clamp_max(comptime T: type, input: T, max_val: T): T {
    if (input > max_val) { return max_val; }
    return input;
}

// ============================================================================
// Legacy `@cap/num-traits` Thin Backwards-Compatibility Wrappers
// ============================================================================

/// Checked signed 64-bit addition. Returns `null` on overflow or underflow.
pub fn checkedAddI64(a: i64, b: i64): i64? { return checkedAdd(i64, a, b); }

/// Checked signed 64-bit subtraction. Returns `null` on overflow or underflow.
pub fn checkedSubI64(a: i64, b: i64): i64? { return checkedSub(i64, a, b); }

/// Checked signed 64-bit multiplication. Returns `null` on overflow or underflow.
pub fn checkedMulI64(a: i64, b: i64): i64? { return checkedMul(i64, a, b); }

/// Checked unsigned 64-bit addition. Returns `null` on overflow.
pub fn checkedAddU64(a: u64, b: u64): u64? { return checkedAdd(u64, a, b); }

/// Checked unsigned 64-bit subtraction. Returns `null` on underflow.
pub fn checkedSubU64(a: u64, b: u64): u64? { return checkedSub(u64, a, b); }

/// Checked unsigned 64-bit multiplication. Returns `null` on overflow.
pub fn checkedMulU64(a: u64, b: u64): u64? { return checkedMul(u64, a, b); }

/// Saturating unsigned 64-bit addition, clamping at `U64_MAX`.
pub fn saturatingAddU64(a: u64, b: u64): u64 { return saturatingAdd(u64, a, b); }

/// Saturating unsigned 64-bit subtraction, clamping at `0`.
pub fn saturatingSubU64(a: u64, b: u64): u64 { return saturatingSub(u64, a, b); }

/// Saturating unsigned 64-bit multiplication, clamping at `U64_MAX`.
pub fn saturatingMulU64(a: u64, b: u64): u64 { return saturatingMul(u64, a, b); }

/// Saturating signed 64-bit addition, clamping at `[I64_MIN, I64_MAX]`.
pub fn saturatingAddI64(a: i64, b: i64): i64 { return saturatingAdd(i64, a, b); }

/// Saturating signed 64-bit subtraction, clamping at `[I64_MIN, I64_MAX]`.
pub fn saturatingSubI64(a: i64, b: i64): i64 { return saturatingSub(i64, a, b); }

/// Clamps `v` into the inclusive range `[lo, hi]`.
pub fn clampI64(v: i64, lo: i64, hi: i64): i64 { return clamp(i64, v, lo, hi); }

/// Clamps `v` into the inclusive range `[lo, hi]`, propagating `NaN`.
pub fn clampF64(v: f64, lo: f64, hi: f64): f64 { return clamp(f64, v, lo, hi); }

/// Returns `-1` if `v < 0`, `0` if `v == 0`, and `1` if `v > 0`.
pub fn signumI64(v: i64): i64 {
    if (v > 0) { return 1; }
    if (v < 0) { return -1; }
    return 0;
}

/// Computes `|a - b|` without underflow for unsigned 64-bit integers.
pub fn absDiffU64(a: u64, b: u64): u64 {
    return if (a >= b) { a - b } else { b - a };
}

/// Checked unsigned 64-bit exponentiation `base^exp`. Returns `null` on overflow.
pub fn checkedPowU64(base: u64, exp: u32): u64? { return checked_pow(u64, base, exp as usize); }

/// Returns `true` if `n` is an exact power of two (`n > 0` and `(n & (n - 1)) == 0`).
pub fn isPowerOfTwoU64(n: u64): bool { return n != 0 && (n & (n - 1)) == 0; }

/// Returns the smallest power of two `>= n`, or `null` if it exceeds `U64_MAX`.
pub fn nextPowerOfTwoU64(n: u64): u64? {
    if (n <= 1) { return 1; }
    let highest_pow2: u64 = (1 as u64) << 63;
    if (n > highest_pow2) { return null; }
    let x: u64 = n - 1;
    x = x | (x >> 1);
    x = x | (x >> 2);
    x = x | (x >> 4);
    x = x | (x >> 8);
    x = x | (x >> 16);
    x = x | (x >> 32);
    return x + 1;
}

/// Returns the number of set (`1`) bits in `n` (popcount).
pub fn countOnesU64(n: u64): u32 { return primCountOnes(u64, n); }

/// Returns the number of leading zero bits in `n` (`64` when `n == 0`).
pub fn leadingZerosU64(n: u64): u32 { return primLeadingZeros(u64, n); }

/// Returns the number of trailing zero bits in `n` (`64` when `n == 0`).
pub fn trailingZerosU64(n: u64): u32 { return primTrailingZeros(u64, n); }

/// Rotates the bits of `n` left by `k` positions (`k` modulo 64).
pub fn rotateLeftU64(n: u64, k: u32): u64 { return primRotateLeft(u64, n, k); }

/// Rotates the bits of `n` right by `k` positions (`k` modulo 64).
pub fn rotateRightU64(n: u64, k: u32): u64 { return primRotateRight(u64, n, k); }

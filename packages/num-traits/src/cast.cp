// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Numeric conversion traits (`ToPrimitive`, `FromPrimitive`, `NumCast`, `AsPrimitive`)
/// and generic `cast` helper across all 14 primitive numeric types.
///
/// Mirrors `num-traits/src/cast.rs` (v0.2.19).

import { Wrapping, FEATURE_I128 } from "./identities.cp";

// ============================================================================
// ToPrimitive Trait
// ============================================================================

/// A generic trait for converting a value to a primitive number.
///
/// A value can be represented by the target type when it lies within the range
/// of scalars supported by the target type. Conversions with possible precision
/// loss or truncation (such as float-to-int or `f64` to `f32`) are admitted.
pub trait ToPrimitive {
    /// Converts `self` to an `isize`, returning `null` if out of range.
    fn to_isize(): isize?;
    /// Converts `self` to an `i8`, returning `null` if out of range.
    fn to_i8(): i8?;
    /// Converts `self` to an `i16`, returning `null` if out of range.
    fn to_i16(): i16?;
    /// Converts `self` to an `i32`, returning `null` if out of range.
    fn to_i32(): i32?;
    /// Converts `self` to an `i64`, returning `null` if out of range.
    fn to_i64(): i64?;
    /// Converts `self` to an `i128`, returning `null` if out of range.
    fn to_i128(): i128?;
    /// Converts `self` to a `usize`, returning `null` if out of range.
    fn to_usize(): usize?;
    /// Converts `self` to a `u8`, returning `null` if out of range.
    fn to_u8(): u8?;
    /// Converts `self` to a `u16`, returning `null` if out of range.
    fn to_u16(): u16?;
    /// Converts `self` to a `u32`, returning `null` if out of range.
    fn to_u32(): u32?;
    /// Converts `self` to a `u64`, returning `null` if out of range.
    fn to_u64(): u64?;
    /// Converts `self` to a `u128`, returning `null` if out of range.
    fn to_u128(): u128?;
    /// Converts `self` to an `f32`, saturating large finite values to infinity.
    fn to_f32(): f32?;
    /// Converts `self` to an `f64`.
    fn to_f64(): f64?;
}

// ============================================================================
// Migrated Rust Macros (`impl_to_primitive_*`, `float_to_int_unchecked!`)
// ============================================================================

/// Ported from Rust `macro_rules! impl_to_primitive_int_to_int!` (`num-traits/src/cast.rs`).
/// Checked conversion from signed integer `Src` to signed integer `Dst`.
pub fn intToSigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (@sizeOf(Src) <= @sizeOf(Dst)) {
        return val as Dst;
    }
    let min_v: Src = std.math.minInt(Dst) as Src;
    let max_v: Src = std.math.maxInt(Dst) as Src;
    if (val >= min_v && val <= max_v) {
        return val as Dst;
    }
    return null;
}

/// Ported from Rust `macro_rules! impl_to_primitive_int_to_uint!` (`num-traits/src/cast.rs`).
/// Checked conversion from signed integer `Src` to unsigned integer `Dst`.
pub fn intToUnsigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (val < 0) {
        return null;
    }
    if (@sizeOf(Src) <= @sizeOf(Dst)) {
        return val as Dst;
    }
    let max_v: Src = std.math.maxInt(Dst) as Src;
    if (val <= max_v) {
        return val as Dst;
    }
    return null;
}

/// Ported from Rust `macro_rules! impl_to_primitive_uint_to_int!` (`num-traits/src/cast.rs`).
/// Checked conversion from unsigned integer `Src` to signed integer `Dst`.
pub fn uintToSigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (@sizeOf(Src) < @sizeOf(Dst)) {
        return val as Dst;
    }
    let max_v: Src = std.math.maxInt(Dst) as Src;
    if (val <= max_v) {
        return val as Dst;
    }
    return null;
}

/// Ported from Rust `macro_rules! impl_to_primitive_uint_to_uint!` (`num-traits/src/cast.rs`).
/// Checked conversion from unsigned integer `Src` to unsigned integer `Dst`.
pub fn uintToUnsigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (@sizeOf(Src) <= @sizeOf(Dst)) {
        return val as Dst;
    }
    let max_v: Src = std.math.maxInt(Dst) as Src;
    if (val <= max_v) {
        return val as Dst;
    }
    return null;
}

/// Ported from Rust `macro_rules! impl_to_primitive_float_to_float!` (`num-traits/src/cast.rs`).
/// Converts float `Src` to float `Dst` (preserving NaN, +-inf, saturating finite overflows).
pub fn floatToFloat(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    return val as Dst;
}

/// Ported from Rust `macro_rules! float_to_int_unchecked!` (`num-traits/src/cast.rs`).
/// Truncates an already range-checked finite float `val` to integer type `Dst`.
pub fn floatToIntUnchecked(comptime Src: type, comptime Dst: type, val: Src): Dst {
    return val as Dst;
}

/// Ported from Rust `macro_rules! impl_to_primitive_float_to_signed_int!` (`num-traits/src/cast.rs`).
/// Checked conversion from float `Src` to signed integer `Dst` in exclusive range `(MIN-1, MAX+1)`.
pub fn floatToSigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        return null;
    }
    if (@sizeOf(Src) > @sizeOf(Dst)) {
        let min_m1: Src = (std.math.minInt(Dst) as Src) - (1.0 as Src);
        let max_p1: Src = (std.math.maxInt(Dst) as Src) + (1.0 as Src);
        if (val > min_m1 && val < max_p1) {
            return floatToIntUnchecked(Src, Dst, val);
        }
    } else {
        let min_v: Src = std.math.minInt(Dst) as Src;
        let max_p1: Src = std.math.maxInt(Dst) as Src;
        if (val >= min_v && val < max_p1) {
            return floatToIntUnchecked(Src, Dst, val);
        }
    }
    return null;
}

/// Ported from Rust `macro_rules! impl_to_primitive_float_to_unsigned_int!` (`num-traits/src/cast.rs`).
/// Checked conversion from float `Src` to unsigned integer `Dst` in exclusive range `(-1, MAX+1)`.
pub fn floatToUnsigned(comptime Src: type, comptime Dst: type, val: Src): Dst? {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        return null;
    }
    if (@sizeOf(Src) > @sizeOf(Dst)) {
        let max_p1: Src = (std.math.maxInt(Dst) as Src) + (1.0 as Src);
        if (val > (-1.0 as Src) && val < max_p1) {
            return floatToIntUnchecked(Src, Dst, val);
        }
    } else {
        let max_p1: Src = std.math.maxInt(Dst) as Src;
        if (val > (-1.0 as Src) && val < max_p1) {
            return floatToIntUnchecked(Src, Dst, val);
        }
    }
    return null;
}

// ============================================================================
// Concrete `ToPrimitive` Implementations (all 14 primitives)
// ============================================================================

impl ToPrimitive for isize {
    pub fn to_isize(): isize? { return intToSigned(isize, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(isize, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(isize, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(isize, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(isize, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(isize, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(isize, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(isize, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(isize, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(isize, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(isize, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(isize, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for i8 {
    pub fn to_isize(): isize? { return intToSigned(i8, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(i8, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(i8, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(i8, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(i8, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(i8, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(i8, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(i8, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(i8, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(i8, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(i8, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(i8, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for i16 {
    pub fn to_isize(): isize? { return intToSigned(i16, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(i16, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(i16, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(i16, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(i16, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(i16, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(i16, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(i16, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(i16, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(i16, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(i16, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(i16, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for i32 {
    pub fn to_isize(): isize? { return intToSigned(i32, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(i32, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(i32, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(i32, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(i32, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(i32, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(i32, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(i32, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(i32, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(i32, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(i32, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(i32, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for i64 {
    pub fn to_isize(): isize? { return intToSigned(i64, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(i64, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(i64, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(i64, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(i64, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(i64, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(i64, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(i64, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(i64, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(i64, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(i64, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(i64, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

@cfg(FEATURE_I128)
impl ToPrimitive for i128 {
    pub fn to_isize(): isize? { return intToSigned(i128, isize, _); }
    pub fn to_i8(): i8? { return intToSigned(i128, i8, _); }
    pub fn to_i16(): i16? { return intToSigned(i128, i16, _); }
    pub fn to_i32(): i32? { return intToSigned(i128, i32, _); }
    pub fn to_i64(): i64? { return intToSigned(i128, i64, _); }
    pub fn to_i128(): i128? { return intToSigned(i128, i128, _); }
    pub fn to_usize(): usize? { return intToUnsigned(i128, usize, _); }
    pub fn to_u8(): u8? { return intToUnsigned(i128, u8, _); }
    pub fn to_u16(): u16? { return intToUnsigned(i128, u16, _); }
    pub fn to_u32(): u32? { return intToUnsigned(i128, u32, _); }
    pub fn to_u64(): u64? { return intToUnsigned(i128, u64, _); }
    pub fn to_u128(): u128? { return intToUnsigned(i128, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for usize {
    pub fn to_isize(): isize? { return uintToSigned(usize, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(usize, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(usize, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(usize, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(usize, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(usize, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(usize, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(usize, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(usize, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(usize, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(usize, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(usize, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for u8 {
    pub fn to_isize(): isize? { return uintToSigned(u8, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(u8, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(u8, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(u8, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(u8, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(u8, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(u8, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(u8, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(u8, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(u8, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(u8, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(u8, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for u16 {
    pub fn to_isize(): isize? { return uintToSigned(u16, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(u16, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(u16, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(u16, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(u16, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(u16, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(u16, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(u16, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(u16, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(u16, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(u16, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(u16, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for u32 {
    pub fn to_isize(): isize? { return uintToSigned(u32, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(u32, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(u32, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(u32, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(u32, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(u32, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(u32, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(u32, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(u32, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(u32, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(u32, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(u32, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for u64 {
    pub fn to_isize(): isize? { return uintToSigned(u64, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(u64, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(u64, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(u64, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(u64, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(u64, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(u64, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(u64, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(u64, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(u64, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(u64, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(u64, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

@cfg(FEATURE_I128)
impl ToPrimitive for u128 {
    pub fn to_isize(): isize? { return uintToSigned(u128, isize, _); }
    pub fn to_i8(): i8? { return uintToSigned(u128, i8, _); }
    pub fn to_i16(): i16? { return uintToSigned(u128, i16, _); }
    pub fn to_i32(): i32? { return uintToSigned(u128, i32, _); }
    pub fn to_i64(): i64? { return uintToSigned(u128, i64, _); }
    pub fn to_i128(): i128? { return uintToSigned(u128, i128, _); }
    pub fn to_usize(): usize? { return uintToUnsigned(u128, usize, _); }
    pub fn to_u8(): u8? { return uintToUnsigned(u128, u8, _); }
    pub fn to_u16(): u16? { return uintToUnsigned(u128, u16, _); }
    pub fn to_u32(): u32? { return uintToUnsigned(u128, u32, _); }
    pub fn to_u64(): u64? { return uintToUnsigned(u128, u64, _); }
    pub fn to_u128(): u128? { return uintToUnsigned(u128, u128, _); }
    pub fn to_f32(): f32? { return _ as f32; }
    pub fn to_f64(): f64? { return _ as f64; }
}

impl ToPrimitive for f32 {
    pub fn to_isize(): isize? { return floatToSigned(f32, isize, _); }
    pub fn to_i8(): i8? { return floatToSigned(f32, i8, _); }
    pub fn to_i16(): i16? { return floatToSigned(f32, i16, _); }
    pub fn to_i32(): i32? { return floatToSigned(f32, i32, _); }
    pub fn to_i64(): i64? { return floatToSigned(f32, i64, _); }
    pub fn to_i128(): i128? { return floatToSigned(f32, i128, _); }
    pub fn to_usize(): usize? { return floatToUnsigned(f32, usize, _); }
    pub fn to_u8(): u8? { return floatToUnsigned(f32, u8, _); }
    pub fn to_u16(): u16? { return floatToUnsigned(f32, u16, _); }
    pub fn to_u32(): u32? { return floatToUnsigned(f32, u32, _); }
    pub fn to_u64(): u64? { return floatToUnsigned(f32, u64, _); }
    pub fn to_u128(): u128? { return floatToUnsigned(f32, u128, _); }
    pub fn to_f32(): f32? { return floatToFloat(f32, f32, _); }
    pub fn to_f64(): f64? { return floatToFloat(f32, f64, _); }
}

impl ToPrimitive for f64 {
    pub fn to_isize(): isize? { return floatToSigned(f64, isize, _); }
    pub fn to_i8(): i8? { return floatToSigned(f64, i8, _); }
    pub fn to_i16(): i16? { return floatToSigned(f64, i16, _); }
    pub fn to_i32(): i32? { return floatToSigned(f64, i32, _); }
    pub fn to_i64(): i64? { return floatToSigned(f64, i64, _); }
    pub fn to_i128(): i128? { return floatToSigned(f64, i128, _); }
    pub fn to_usize(): usize? { return floatToUnsigned(f64, usize, _); }
    pub fn to_u8(): u8? { return floatToUnsigned(f64, u8, _); }
    pub fn to_u16(): u16? { return floatToUnsigned(f64, u16, _); }
    pub fn to_u32(): u32? { return floatToUnsigned(f64, u32, _); }
    pub fn to_u64(): u64? { return floatToUnsigned(f64, u64, _); }
    pub fn to_u128(): u128? { return floatToUnsigned(f64, u128, _); }
    pub fn to_f32(): f32? { return floatToFloat(f64, f32, _); }
    pub fn to_f64(): f64? { return floatToFloat(f64, f64, _); }
}

// ============================================================================
// FromPrimitive Trait & Implementations
// ============================================================================

/// A generic trait for converting a primitive number to a value of `Self`.
pub trait FromPrimitive {
    /// Converts an `isize` to `Self?`.
    static fn from_isize(n: isize): Self?;
    /// Converts an `i8` to `Self?`.
    static fn from_i8(n: i8): Self?;
    /// Converts an `i16` to `Self?`.
    static fn from_i16(n: i16): Self?;
    /// Converts an `i32` to `Self?`.
    static fn from_i32(n: i32): Self?;
    /// Converts an `i64` to `Self?`.
    static fn from_i64(n: i64): Self?;
    /// Converts an `i128` to `Self?`.
    static fn from_i128(n: i128): Self?;
    /// Converts a `usize` to `Self?`.
    static fn from_usize(n: usize): Self?;
    /// Converts a `u8` to `Self?`.
    static fn from_u8(n: u8): Self?;
    /// Converts a `u16` to `Self?`.
    static fn from_u16(n: u16): Self?;
    /// Converts a `u32` to `Self?`.
    static fn from_u32(n: u32): Self?;
    /// Converts a `u64` to `Self?`.
    static fn from_u64(n: u64): Self?;
    /// Converts a `u128` to `Self?`.
    static fn from_u128(n: u128): Self?;
    /// Converts an `f32` to `Self?`.
    static fn from_f32(n: f32): Self?;
    /// Converts an `f64` to `Self?`.
    static fn from_f64(n: f64): Self?;
}

/// Ported from Rust `macro_rules! impl_from_primitive!` (`num-traits/src/cast.rs`).
/// Generic checked conversion from primitive `Src` to primitive `Dst`.
pub fn castPrimitive(comptime Src: type, comptime Dst: type, n: Src): Dst? {
    if (Src == f32 || Src == f64) {
        if (Dst == f32 || Dst == f64) { return floatToFloat(Src, Dst, n); }
        if (Dst == u8 || Dst == u16 || Dst == u32 || Dst == u64 || Dst == u128 || Dst == usize) {
            return floatToUnsigned(Src, Dst, n);
        }
        return floatToSigned(Src, Dst, n);
    }
    if (Dst == f32 || Dst == f64) {
        return n as Dst;
    }
    if (Src == u8 || Src == u16 || Src == u32 || Src == u64 || Src == u128 || Src == usize) {
        if (Dst == u8 || Dst == u16 || Dst == u32 || Dst == u64 || Dst == u128 || Dst == usize) {
            return uintToUnsigned(Src, Dst, n);
        }
        return uintToSigned(Src, Dst, n);
    }
    if (Dst == u8 || Dst == u16 || Dst == u32 || Dst == u64 || Dst == u128 || Dst == usize) {
        return intToUnsigned(Src, Dst, n);
    }
    return intToSigned(Src, Dst, n);
}

impl FromPrimitive for isize {
    pub static fn from_isize(n: isize): isize? { return castPrimitive(isize, isize, n); }
    pub static fn from_i8(n: i8): isize? { return castPrimitive(i8, isize, n); }
    pub static fn from_i16(n: i16): isize? { return castPrimitive(i16, isize, n); }
    pub static fn from_i32(n: i32): isize? { return castPrimitive(i32, isize, n); }
    pub static fn from_i64(n: i64): isize? { return castPrimitive(i64, isize, n); }
    pub static fn from_i128(n: i128): isize? { return castPrimitive(i128, isize, n); }
    pub static fn from_usize(n: usize): isize? { return castPrimitive(usize, isize, n); }
    pub static fn from_u8(n: u8): isize? { return castPrimitive(u8, isize, n); }
    pub static fn from_u16(n: u16): isize? { return castPrimitive(u16, isize, n); }
    pub static fn from_u32(n: u32): isize? { return castPrimitive(u32, isize, n); }
    pub static fn from_u64(n: u64): isize? { return castPrimitive(u64, isize, n); }
    pub static fn from_u128(n: u128): isize? { return castPrimitive(u128, isize, n); }
    pub static fn from_f32(n: f32): isize? { return castPrimitive(f32, isize, n); }
    pub static fn from_f64(n: f64): isize? { return castPrimitive(f64, isize, n); }
}

impl FromPrimitive for i8 {
    pub static fn from_isize(n: isize): i8? { return castPrimitive(isize, i8, n); }
    pub static fn from_i8(n: i8): i8? { return castPrimitive(i8, i8, n); }
    pub static fn from_i16(n: i16): i8? { return castPrimitive(i16, i8, n); }
    pub static fn from_i32(n: i32): i8? { return castPrimitive(i32, i8, n); }
    pub static fn from_i64(n: i64): i8? { return castPrimitive(i64, i8, n); }
    pub static fn from_i128(n: i128): i8? { return castPrimitive(i128, i8, n); }
    pub static fn from_usize(n: usize): i8? { return castPrimitive(usize, i8, n); }
    pub static fn from_u8(n: u8): i8? { return castPrimitive(u8, i8, n); }
    pub static fn from_u16(n: u16): i8? { return castPrimitive(u16, i8, n); }
    pub static fn from_u32(n: u32): i8? { return castPrimitive(u32, i8, n); }
    pub static fn from_u64(n: u64): i8? { return castPrimitive(u64, i8, n); }
    pub static fn from_u128(n: u128): i8? { return castPrimitive(u128, i8, n); }
    pub static fn from_f32(n: f32): i8? { return castPrimitive(f32, i8, n); }
    pub static fn from_f64(n: f64): i8? { return castPrimitive(f64, i8, n); }
}

impl FromPrimitive for i16 {
    pub static fn from_isize(n: isize): i16? { return castPrimitive(isize, i16, n); }
    pub static fn from_i8(n: i8): i16? { return castPrimitive(i8, i16, n); }
    pub static fn from_i16(n: i16): i16? { return castPrimitive(i16, i16, n); }
    pub static fn from_i32(n: i32): i16? { return castPrimitive(i32, i16, n); }
    pub static fn from_i64(n: i64): i16? { return castPrimitive(i64, i16, n); }
    pub static fn from_i128(n: i128): i16? { return castPrimitive(i128, i16, n); }
    pub static fn from_usize(n: usize): i16? { return castPrimitive(usize, i16, n); }
    pub static fn from_u8(n: u8): i16? { return castPrimitive(u8, i16, n); }
    pub static fn from_u16(n: u16): i16? { return castPrimitive(u16, i16, n); }
    pub static fn from_u32(n: u32): i16? { return castPrimitive(u32, i16, n); }
    pub static fn from_u64(n: u64): i16? { return castPrimitive(u64, i16, n); }
    pub static fn from_u128(n: u128): i16? { return castPrimitive(u128, i16, n); }
    pub static fn from_f32(n: f32): i16? { return castPrimitive(f32, i16, n); }
    pub static fn from_f64(n: f64): i16? { return castPrimitive(f64, i16, n); }
}

impl FromPrimitive for i32 {
    pub static fn from_isize(n: isize): i32? { return castPrimitive(isize, i32, n); }
    pub static fn from_i8(n: i8): i32? { return castPrimitive(i8, i32, n); }
    pub static fn from_i16(n: i16): i32? { return castPrimitive(i16, i32, n); }
    pub static fn from_i32(n: i32): i32? { return castPrimitive(i32, i32, n); }
    pub static fn from_i64(n: i64): i32? { return castPrimitive(i64, i32, n); }
    pub static fn from_i128(n: i128): i32? { return castPrimitive(i128, i32, n); }
    pub static fn from_usize(n: usize): i32? { return castPrimitive(usize, i32, n); }
    pub static fn from_u8(n: u8): i32? { return castPrimitive(u8, i32, n); }
    pub static fn from_u16(n: u16): i32? { return castPrimitive(u16, i32, n); }
    pub static fn from_u32(n: u32): i32? { return castPrimitive(u32, i32, n); }
    pub static fn from_u64(n: u64): i32? { return castPrimitive(u64, i32, n); }
    pub static fn from_u128(n: u128): i32? { return castPrimitive(u128, i32, n); }
    pub static fn from_f32(n: f32): i32? { return castPrimitive(f32, i32, n); }
    pub static fn from_f64(n: f64): i32? { return castPrimitive(f64, i32, n); }
}

impl FromPrimitive for i64 {
    pub static fn from_isize(n: isize): i64? { return castPrimitive(isize, i64, n); }
    pub static fn from_i8(n: i8): i64? { return castPrimitive(i8, i64, n); }
    pub static fn from_i16(n: i16): i64? { return castPrimitive(i16, i64, n); }
    pub static fn from_i32(n: i32): i64? { return castPrimitive(i32, i64, n); }
    pub static fn from_i64(n: i64): i64? { return castPrimitive(i64, i64, n); }
    pub static fn from_i128(n: i128): i64? { return castPrimitive(i128, i64, n); }
    pub static fn from_usize(n: usize): i64? { return castPrimitive(usize, i64, n); }
    pub static fn from_u8(n: u8): i64? { return castPrimitive(u8, i64, n); }
    pub static fn from_u16(n: u16): i64? { return castPrimitive(u16, i64, n); }
    pub static fn from_u32(n: u32): i64? { return castPrimitive(u32, i64, n); }
    pub static fn from_u64(n: u64): i64? { return castPrimitive(u64, i64, n); }
    pub static fn from_u128(n: u128): i64? { return castPrimitive(u128, i64, n); }
    pub static fn from_f32(n: f32): i64? { return castPrimitive(f32, i64, n); }
    pub static fn from_f64(n: f64): i64? { return castPrimitive(f64, i64, n); }
}

@cfg(FEATURE_I128)
impl FromPrimitive for i128 {
    pub static fn from_isize(n: isize): i128? { return castPrimitive(isize, i128, n); }
    pub static fn from_i8(n: i8): i128? { return castPrimitive(i8, i128, n); }
    pub static fn from_i16(n: i16): i128? { return castPrimitive(i16, i128, n); }
    pub static fn from_i32(n: i32): i128? { return castPrimitive(i32, i128, n); }
    pub static fn from_i64(n: i64): i128? { return castPrimitive(i64, i128, n); }
    pub static fn from_i128(n: i128): i128? { return castPrimitive(i128, i128, n); }
    pub static fn from_usize(n: usize): i128? { return castPrimitive(usize, i128, n); }
    pub static fn from_u8(n: u8): i128? { return castPrimitive(u8, i128, n); }
    pub static fn from_u16(n: u16): i128? { return castPrimitive(u16, i128, n); }
    pub static fn from_u32(n: u32): i128? { return castPrimitive(u32, i128, n); }
    pub static fn from_u64(n: u64): i128? { return castPrimitive(u64, i128, n); }
    pub static fn from_u128(n: u128): i128? { return castPrimitive(u128, i128, n); }
    pub static fn from_f32(n: f32): i128? { return castPrimitive(f32, i128, n); }
    pub static fn from_f64(n: f64): i128? { return castPrimitive(f64, i128, n); }
}

impl FromPrimitive for usize {
    pub static fn from_isize(n: isize): usize? { return castPrimitive(isize, usize, n); }
    pub static fn from_i8(n: i8): usize? { return castPrimitive(i8, usize, n); }
    pub static fn from_i16(n: i16): usize? { return castPrimitive(i16, usize, n); }
    pub static fn from_i32(n: i32): usize? { return castPrimitive(i32, usize, n); }
    pub static fn from_i64(n: i64): usize? { return castPrimitive(i64, usize, n); }
    pub static fn from_i128(n: i128): usize? { return castPrimitive(i128, usize, n); }
    pub static fn from_usize(n: usize): usize? { return castPrimitive(usize, usize, n); }
    pub static fn from_u8(n: u8): usize? { return castPrimitive(u8, usize, n); }
    pub static fn from_u16(n: u16): usize? { return castPrimitive(u16, usize, n); }
    pub static fn from_u32(n: u32): usize? { return castPrimitive(u32, usize, n); }
    pub static fn from_u64(n: u64): usize? { return castPrimitive(u64, usize, n); }
    pub static fn from_u128(n: u128): usize? { return castPrimitive(u128, usize, n); }
    pub static fn from_f32(n: f32): usize? { return castPrimitive(f32, usize, n); }
    pub static fn from_f64(n: f64): usize? { return castPrimitive(f64, usize, n); }
}

impl FromPrimitive for u8 {
    pub static fn from_isize(n: isize): u8? { return castPrimitive(isize, u8, n); }
    pub static fn from_i8(n: i8): u8? { return castPrimitive(i8, u8, n); }
    pub static fn from_i16(n: i16): u8? { return castPrimitive(i16, u8, n); }
    pub static fn from_i32(n: i32): u8? { return castPrimitive(i32, u8, n); }
    pub static fn from_i64(n: i64): u8? { return castPrimitive(i64, u8, n); }
    pub static fn from_i128(n: i128): u8? { return castPrimitive(i128, u8, n); }
    pub static fn from_usize(n: usize): u8? { return castPrimitive(usize, u8, n); }
    pub static fn from_u8(n: u8): u8? { return castPrimitive(u8, u8, n); }
    pub static fn from_u16(n: u16): u8? { return castPrimitive(u16, u8, n); }
    pub static fn from_u32(n: u32): u8? { return castPrimitive(u32, u8, n); }
    pub static fn from_u64(n: u64): u8? { return castPrimitive(u64, u8, n); }
    pub static fn from_u128(n: u128): u8? { return castPrimitive(u128, u8, n); }
    pub static fn from_f32(n: f32): u8? { return castPrimitive(f32, u8, n); }
    pub static fn from_f64(n: f64): u8? { return castPrimitive(f64, u8, n); }
}

impl FromPrimitive for u16 {
    pub static fn from_isize(n: isize): u16? { return castPrimitive(isize, u16, n); }
    pub static fn from_i8(n: i8): u16? { return castPrimitive(i8, u16, n); }
    pub static fn from_i16(n: i16): u16? { return castPrimitive(i16, u16, n); }
    pub static fn from_i32(n: i32): u16? { return castPrimitive(i32, u16, n); }
    pub static fn from_i64(n: i64): u16? { return castPrimitive(i64, u16, n); }
    pub static fn from_i128(n: i128): u16? { return castPrimitive(i128, u16, n); }
    pub static fn from_usize(n: usize): u16? { return castPrimitive(usize, u16, n); }
    pub static fn from_u8(n: u8): u16? { return castPrimitive(u8, u16, n); }
    pub static fn from_u16(n: u16): u16? { return castPrimitive(u16, u16, n); }
    pub static fn from_u32(n: u32): u16? { return castPrimitive(u32, u16, n); }
    pub static fn from_u64(n: u64): u16? { return castPrimitive(u64, u16, n); }
    pub static fn from_u128(n: u128): u16? { return castPrimitive(u128, u16, n); }
    pub static fn from_f32(n: f32): u16? { return castPrimitive(f32, u16, n); }
    pub static fn from_f64(n: f64): u16? { return castPrimitive(f64, u16, n); }
}

impl FromPrimitive for u32 {
    pub static fn from_isize(n: isize): u32? { return castPrimitive(isize, u32, n); }
    pub static fn from_i8(n: i8): u32? { return castPrimitive(i8, u32, n); }
    pub static fn from_i16(n: i16): u32? { return castPrimitive(i16, u32, n); }
    pub static fn from_i32(n: i32): u32? { return castPrimitive(i32, u32, n); }
    pub static fn from_i64(n: i64): u32? { return castPrimitive(i64, u32, n); }
    pub static fn from_i128(n: i128): u32? { return castPrimitive(i128, u32, n); }
    pub static fn from_usize(n: usize): u32? { return castPrimitive(usize, u32, n); }
    pub static fn from_u8(n: u8): u32? { return castPrimitive(u8, u32, n); }
    pub static fn from_u16(n: u16): u32? { return castPrimitive(u16, u32, n); }
    pub static fn from_u32(n: u32): u32? { return castPrimitive(u32, u32, n); }
    pub static fn from_u64(n: u64): u32? { return castPrimitive(u64, u32, n); }
    pub static fn from_u128(n: u128): u32? { return castPrimitive(u128, u32, n); }
    pub static fn from_f32(n: f32): u32? { return castPrimitive(f32, u32, n); }
    pub static fn from_f64(n: f64): u32? { return castPrimitive(f64, u32, n); }
}

impl FromPrimitive for u64 {
    pub static fn from_isize(n: isize): u64? { return castPrimitive(isize, u64, n); }
    pub static fn from_i8(n: i8): u64? { return castPrimitive(i8, u64, n); }
    pub static fn from_i16(n: i16): u64? { return castPrimitive(i16, u64, n); }
    pub static fn from_i32(n: i32): u64? { return castPrimitive(i32, u64, n); }
    pub static fn from_i64(n: i64): u64? { return castPrimitive(i64, u64, n); }
    pub static fn from_i128(n: i128): u64? { return castPrimitive(i128, u64, n); }
    pub static fn from_usize(n: usize): u64? { return castPrimitive(usize, u64, n); }
    pub static fn from_u8(n: u8): u64? { return castPrimitive(u8, u64, n); }
    pub static fn from_u16(n: u16): u64? { return castPrimitive(u16, u64, n); }
    pub static fn from_u32(n: u32): u64? { return castPrimitive(u32, u64, n); }
    pub static fn from_u64(n: u64): u64? { return castPrimitive(u64, u64, n); }
    pub static fn from_u128(n: u128): u64? { return castPrimitive(u128, u64, n); }
    pub static fn from_f32(n: f32): u64? { return castPrimitive(f32, u64, n); }
    pub static fn from_f64(n: f64): u64? { return castPrimitive(f64, u64, n); }
}

@cfg(FEATURE_I128)
impl FromPrimitive for u128 {
    pub static fn from_isize(n: isize): u128? { return castPrimitive(isize, u128, n); }
    pub static fn from_i8(n: i8): u128? { return castPrimitive(i8, u128, n); }
    pub static fn from_i16(n: i16): u128? { return castPrimitive(i16, u128, n); }
    pub static fn from_i32(n: i32): u128? { return castPrimitive(i32, u128, n); }
    pub static fn from_i64(n: i64): u128? { return castPrimitive(i64, u128, n); }
    pub static fn from_i128(n: i128): u128? { return castPrimitive(i128, u128, n); }
    pub static fn from_usize(n: usize): u128? { return castPrimitive(usize, u128, n); }
    pub static fn from_u8(n: u8): u128? { return castPrimitive(u8, u128, n); }
    pub static fn from_u16(n: u16): u128? { return castPrimitive(u16, u128, n); }
    pub static fn from_u32(n: u32): u128? { return castPrimitive(u32, u128, n); }
    pub static fn from_u64(n: u64): u128? { return castPrimitive(u64, u128, n); }
    pub static fn from_u128(n: u128): u128? { return castPrimitive(u128, u128, n); }
    pub static fn from_f32(n: f32): u128? { return castPrimitive(f32, u128, n); }
    pub static fn from_f64(n: f64): u128? { return castPrimitive(f64, u128, n); }
}

impl FromPrimitive for f32 {
    pub static fn from_isize(n: isize): f32? { return castPrimitive(isize, f32, n); }
    pub static fn from_i8(n: i8): f32? { return castPrimitive(i8, f32, n); }
    pub static fn from_i16(n: i16): f32? { return castPrimitive(i16, f32, n); }
    pub static fn from_i32(n: i32): f32? { return castPrimitive(i32, f32, n); }
    pub static fn from_i64(n: i64): f32? { return castPrimitive(i64, f32, n); }
    pub static fn from_i128(n: i128): f32? { return castPrimitive(i128, f32, n); }
    pub static fn from_usize(n: usize): f32? { return castPrimitive(usize, f32, n); }
    pub static fn from_u8(n: u8): f32? { return castPrimitive(u8, f32, n); }
    pub static fn from_u16(n: u16): f32? { return castPrimitive(u16, f32, n); }
    pub static fn from_u32(n: u32): f32? { return castPrimitive(u32, f32, n); }
    pub static fn from_u64(n: u64): f32? { return castPrimitive(u64, f32, n); }
    pub static fn from_u128(n: u128): f32? { return castPrimitive(u128, f32, n); }
    pub static fn from_f32(n: f32): f32? { return castPrimitive(f32, f32, n); }
    pub static fn from_f64(n: f64): f32? { return castPrimitive(f64, f32, n); }
}

impl FromPrimitive for f64 {
    pub static fn from_isize(n: isize): f64? { return castPrimitive(isize, f64, n); }
    pub static fn from_i8(n: i8): f64? { return castPrimitive(i8, f64, n); }
    pub static fn from_i16(n: i16): f64? { return castPrimitive(i16, f64, n); }
    pub static fn from_i32(n: i32): f64? { return castPrimitive(i32, f64, n); }
    pub static fn from_i64(n: i64): f64? { return castPrimitive(i64, f64, n); }
    pub static fn from_i128(n: i128): f64? { return castPrimitive(i128, f64, n); }
    pub static fn from_usize(n: usize): f64? { return castPrimitive(usize, f64, n); }
    pub static fn from_u8(n: u8): f64? { return castPrimitive(u8, f64, n); }
    pub static fn from_u16(n: u16): f64? { return castPrimitive(u16, f64, n); }
    pub static fn from_u32(n: u32): f64? { return castPrimitive(u32, f64, n); }
    pub static fn from_u64(n: u64): f64? { return castPrimitive(u64, f64, n); }
    pub static fn from_u128(n: u128): f64? { return castPrimitive(u128, f64, n); }
    pub static fn from_f32(n: f32): f64? { return castPrimitive(f32, f64, n); }
    pub static fn from_f64(n: f64): f64? { return castPrimitive(f64, f64, n); }
}

// ============================================================================
// NumCast, AsPrimitive<T>, and Wrapping Helpers
// ============================================================================

/// Cast from one machine scalar `T` to another `U`, returning `null` if out of range.
pub fn cast(comptime T: type, comptime U: type, n: T): U? {
    return castPrimitive(T, U, n);
}

/// Ported from Rust `macro_rules! impl_to_primitive_wrapping!` and `impl_from_primitive_wrapping!`.
/// Casts a `Wrapping<Src>` value to primitive `Dst`.
pub fn wrappingToPrimitive(comptime Src: type, comptime Dst: type, w: Wrapping<Src>): Dst? {
    return castPrimitive(Src, Dst, w.value);
}

/// Ported from Rust `macro_rules! impl_from_primitive_wrapping!` (`num-traits/src/cast.rs`).
/// Casts a primitive `Src` value into `Wrapping<Dst>`.
pub fn wrappingFromPrimitive(comptime Src: type, comptime Dst: type, n: Src): Wrapping<Dst>? {
    let converted = castPrimitive(Src, Dst, n);
    if (converted == null) { return null; }
    return Wrapping<Dst>.new(converted ?? (0 as Dst));
}

/// An interface for casting between machine scalars (mirrors `num_traits::NumCast`).
pub trait NumCast {
    /// Creates a number from an `f64` value, returning `null` if out of range.
    static fn from_num(n: f64): Self?;
}

/// Ported from Rust `macro_rules! impl_num_cast!` (`num-traits/src/cast.rs`).
impl NumCast for u8 { pub static fn from_num(n: f64): u8? { return castPrimitive(f64, u8, n); } }
impl NumCast for u16 { pub static fn from_num(n: f64): u16? { return castPrimitive(f64, u16, n); } }
impl NumCast for u32 { pub static fn from_num(n: f64): u32? { return castPrimitive(f64, u32, n); } }
impl NumCast for u64 { pub static fn from_num(n: f64): u64? { return castPrimitive(f64, u64, n); } }
@cfg(FEATURE_I128)
impl NumCast for u128 { pub static fn from_num(n: f64): u128? { return castPrimitive(f64, u128, n); } }
impl NumCast for usize { pub static fn from_num(n: f64): usize? { return castPrimitive(f64, usize, n); } }
impl NumCast for i8 { pub static fn from_num(n: f64): i8? { return castPrimitive(f64, i8, n); } }
impl NumCast for i16 { pub static fn from_num(n: f64): i16? { return castPrimitive(f64, i16, n); } }
impl NumCast for i32 { pub static fn from_num(n: f64): i32? { return castPrimitive(f64, i32, n); } }
impl NumCast for i64 { pub static fn from_num(n: f64): i64? { return castPrimitive(f64, i64, n); } }
@cfg(FEATURE_I128)
impl NumCast for i128 { pub static fn from_num(n: f64): i128? { return castPrimitive(f64, i128, n); } }
impl NumCast for isize { pub static fn from_num(n: f64): isize? { return castPrimitive(f64, isize, n); } }
impl NumCast for f32 { pub static fn from_num(n: f64): f32? { return castPrimitive(f64, f32, n); } }
impl NumCast for f64 { pub static fn from_num(n: f64): f64? { return castPrimitive(f64, f64, n); } }

/// A generic interface for casting between machine scalars with the `as` operator,
/// admitting narrowing and precision loss (mirrors `num_traits::AsPrimitive<T>`).
pub trait AsPrimitive<T> {
    /// Convert `self` to `T` using the `as` operator.
    fn as_(): T;
}

/// Ported from Rust `macro_rules! impl_as_primitive!` (`num-traits/src/cast.rs`).
/// Unchecked `as` cast from primitive `Src` to primitive `Dst`.
pub fn asPrimitive(comptime Src: type, comptime Dst: type, val: Src): Dst {
    if (Src == bool) {
        return (if (val) { 1 } else { 0 }) as Dst;
    }
    return val as Dst;
}

impl AsPrimitive<f64> for i32 { pub fn as_(): f64 { return _ as f64; } }
impl AsPrimitive<f64> for i64 { pub fn as_(): f64 { return _ as f64; } }
impl AsPrimitive<f64> for u32 { pub fn as_(): f64 { return _ as f64; } }
impl AsPrimitive<f64> for u64 { pub fn as_(): f64 { return _ as f64; } }
impl AsPrimitive<f64> for f32 { pub fn as_(): f64 { return _ as f64; } }
impl AsPrimitive<f32> for f64 { pub fn as_(): f32 { return _ as f32; } }
impl AsPrimitive<i64> for f64 { pub fn as_(): i64 { return _ as i64; } }
impl AsPrimitive<i32> for f32 { pub fn as_(): i32 { return _ as i32; } }
impl AsPrimitive<usize> for u64 { pub fn as_(): usize { return _ as usize; } }
impl AsPrimitive<u64> for usize { pub fn as_(): u64 { return _ as u64; } }

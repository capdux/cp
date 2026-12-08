// packages/simba/src/scalar/subset.cp — SubsetOf and SupersetOf numeric conversion helpers.
// Ported from Rust `simba` 0.10.2 (`src/scalar/subset.rs`).

const std = @import("std");
import { Complex32, Complex64 } from "./complex.cp";

// ============================================================================
// Float <-> Float Subset / Superset Conversions
// ============================================================================

pub fn f32ToSupersetF64(x: f32): f64 {
    return x as f64;
}

pub fn f32FromSupersetF64(x: f64): f32? {
    if (f32IsInSubsetF64(x)) {
        return x as f32;
    }
    return null;
}

pub fn f32FromSupersetUncheckedF64(x: f64): f32 {
    return x as f32;
}

pub fn f32IsInSubsetF64(x: f64): bool {
    * = x;
    return true;
}

pub fn f64ToSupersetF32(x: f64): f32 {
    return x as f32;
}

pub fn f64FromSupersetF32(x: f32): f64? {
    return x as f64;
}

pub fn f64FromSupersetUncheckedF32(x: f32): f64 {
    return x as f64;
}

pub fn f64IsInSubsetF32(x: f32): bool {
    * = x;
    return true;
}

// ============================================================================
// Integer -> Float Subset / Superset Conversions
// ============================================================================

pub fn i8ToSupersetF32(x: i8): f32 { return x as f32; }
pub fn i8ToSupersetF64(x: i8): f64 { return x as f64; }
pub fn i16ToSupersetF32(x: i16): f32 { return x as f32; }
pub fn i16ToSupersetF64(x: i16): f64 { return x as f64; }
pub fn i32ToSupersetF32(x: i32): f32 { return x as f32; }
pub fn i32ToSupersetF64(x: i32): f64 { return x as f64; }
pub fn i64ToSupersetF32(x: i64): f32 { return x as f32; }
pub fn i64ToSupersetF64(x: i64): f64 { return x as f64; }
pub fn isizeToSupersetF64(x: isize): f64 { return x as f64; }

pub fn u8ToSupersetF32(x: u8): f32 { return x as f32; }
pub fn u8ToSupersetF64(x: u8): f64 { return x as f64; }
pub fn u16ToSupersetF32(x: u16): f32 { return x as f32; }
pub fn u16ToSupersetF64(x: u16): f64 { return x as f64; }
pub fn u32ToSupersetF32(x: u32): f32 { return x as f32; }
pub fn u32ToSupersetF64(x: u32): f64 { return x as f64; }
pub fn u64ToSupersetF32(x: u64): f32 { return x as f32; }
pub fn u64ToSupersetF64(x: u64): f64 { return x as f64; }
pub fn usizeToSupersetF64(x: usize): f64 { return x as f64; }

pub fn i32IsInSubsetF64(x: f64): bool {
    if (!std.math.isFinite(x)) {
        return false;
    }
    if (@trunc(x) != x) {
        return false;
    }
    return x >= -2147483648.0 && x <= 2147483647.0;
}

pub fn i32FromSupersetF64(x: f64): i32? {
    if (i32IsInSubsetF64(x)) {
        return x as i32;
    }
    return null;
}

pub fn i32FromSupersetUncheckedF64(x: f64): i32 {
    return x as i32;
}

pub fn u32IsInSubsetF64(x: f64): bool {
    if (!std.math.isFinite(x)) {
        return false;
    }
    if (@trunc(x) != x) {
        return false;
    }
    return x >= 0.0 && x <= 4294967295.0;
}

pub fn u32FromSupersetF64(x: f64): u32? {
    if (u32IsInSubsetF64(x)) {
        return x as u32;
    }
    return null;
}

pub fn u32FromSupersetUncheckedF64(x: f64): u32 {
    return x as u32;
}

pub fn i64IsInSubsetF64(x: f64): bool {
    if (!std.math.isFinite(x)) {
        return false;
    }
    return @trunc(x) == x && x >= -9223372036854775808.0 && x < 9223372036854775808.0;
}

pub fn i64FromSupersetF64(x: f64): i64? {
    if (i64IsInSubsetF64(x)) {
        return x as i64;
    }
    return null;
}

pub fn u64IsInSubsetF64(x: f64): bool {
    if (!std.math.isFinite(x)) {
        return false;
    }
    return @trunc(x) == x && x >= 0.0 && x < 18446744073709551616.0;
}

pub fn u64FromSupersetF64(x: f64): u64? {
    if (u64IsInSubsetF64(x)) {
        return x as u64;
    }
    return null;
}

// ============================================================================
// Unsigned <-> Signed Integer Subset / Superset Conversions
// ============================================================================

pub fn u8ToSupersetI8(x: u8): i8 { return @truncate(x as i16); }
pub fn u8ToSupersetI16(x: u8): i16 { return x as i16; }
pub fn u8ToSupersetI32(x: u8): i32 { return x as i32; }
pub fn u8ToSupersetI64(x: u8): i64 { return x as i64; }
pub fn u16ToSupersetI32(x: u16): i32 { return x as i32; }
pub fn u16ToSupersetI64(x: u16): i64 { return x as i64; }
pub fn u32ToSupersetI64(x: u32): i64 { return x as i64; }
pub fn i8ToSupersetI16(x: i8): i16 { return x as i16; }
pub fn i8ToSupersetI32(x: i8): i32 { return x as i32; }
pub fn i8ToSupersetI64(x: i8): i64 { return x as i64; }
pub fn i16ToSupersetI32(x: i16): i32 { return x as i32; }
pub fn i16ToSupersetI64(x: i16): i64 { return x as i64; }
pub fn i32ToSupersetI64(x: i32): i64 { return x as i64; }
pub fn u8ToSupersetU16(x: u8): u16 { return x as u16; }
pub fn u8ToSupersetU32(x: u8): u32 { return x as u32; }
pub fn u8ToSupersetU64(x: u8): u64 { return x as u64; }
pub fn u16ToSupersetU32(x: u16): u32 { return x as u32; }
pub fn u16ToSupersetU64(x: u16): u64 { return x as u64; }
pub fn u32ToSupersetU64(x: u32): u64 { return x as u64; }

pub fn u32IsInSubsetI32(x: i32): bool {
    return x >= 0;
}

pub fn u32FromSupersetI32(x: i32): u32? {
    if (x >= 0) {
        return x as u32;
    }
    return null;
}

pub fn u64IsInSubsetI64(x: i64): bool {
    return x >= 0;
}

pub fn u64FromSupersetI64(x: i64): u64? {
    if (x >= 0) {
        return x as u64;
    }
    return null;
}

pub fn i32IsInSubsetI64(x: i64): bool {
    return x >= -2147483648 && x <= 2147483647;
}

pub fn i32FromSupersetI64(x: i64): i32? {
    if (i32IsInSubsetI64(x)) {
        return x as i32;
    }
    return null;
}

pub fn u32IsInSubsetU64(x: u64): bool {
    return x <= 4294967295;
}

pub fn u32FromSupersetU64(x: u64): u32? {
    if (u32IsInSubsetU64(x)) {
        return x as u32;
    }
    return null;
}

pub fn u16IsInSubsetU32(x: u32): bool {
    return x <= 65535;
}

pub fn u16FromSupersetU32(x: u32): u16? {
    if (u16IsInSubsetU32(x)) {
        return x as u16;
    }
    return null;
}

pub fn u8IsInSubsetU32(x: u32): bool {
    return x <= 255;
}

pub fn u8FromSupersetU32(x: u32): u8? {
    if (u8IsInSubsetU32(x)) {
        return x as u8;
    }
    return null;
}

pub fn i16IsInSubsetI32(x: i32): bool {
    return x >= -32768 && x <= 32767;
}

pub fn i16FromSupersetI32(x: i32): i16? {
    if (i16IsInSubsetI32(x)) {
        return x as i16;
    }
    return null;
}

pub fn i8IsInSubsetI32(x: i32): bool {
    return x >= -128 && x <= 127;
}

pub fn i8FromSupersetI32(x: i32): i8? {
    if (i8IsInSubsetI32(x)) {
        return x as i8;
    }
    return null;
}

// ============================================================================
// Scalar <-> Complex Subset / Superset Conversions
// ============================================================================

pub fn f32ToSupersetComplex32(x: f32): Complex32 {
    return Complex32 { re: x, im: 0.0 };
}

pub fn f32IsInSubsetComplex32(c: Complex32): bool {
    return c.im == 0.0;
}

pub fn f32FromSupersetComplex32(c: Complex32): f32? {
    if (c.im == 0.0) {
        return c.re;
    }
    return null;
}

pub fn f32FromSupersetUncheckedComplex32(c: Complex32): f32 {
    return c.re;
}

pub fn f64ToSupersetComplex64(x: f64): Complex64 {
    return Complex64 { re: x, im: 0.0 };
}

pub fn f64IsInSubsetComplex64(c: Complex64): bool {
    return c.im == 0.0;
}

pub fn f64FromSupersetComplex64(c: Complex64): f64? {
    if (c.im == 0.0) {
        return c.re;
    }
    return null;
}

pub fn f64FromSupersetUncheckedComplex64(c: Complex64): f64 {
    return c.re;
}

pub fn f32ToSupersetComplex64(x: f32): Complex64 {
    return Complex64 { re: x as f64, im: 0.0 };
}

pub fn f32IsInSubsetComplex64(c: Complex64): bool {
    return c.im == 0.0;
}

pub fn f32FromSupersetComplex64(c: Complex64): f32? {
    if (c.im == 0.0) {
        return c.re as f32;
    }
    return null;
}

pub fn i32ToSupersetComplex64(x: i32): Complex64 {
    return Complex64 { re: x as f64, im: 0.0 };
}

pub fn i32IsInSubsetComplex64(c: Complex64): bool {
    return c.im == 0.0 && i32IsInSubsetF64(c.re);
}

pub fn i32FromSupersetComplex64(c: Complex64): i32? {
    if (i32IsInSubsetComplex64(c)) {
        return c.re as i32;
    }
    return null;
}

// ============================================================================
// Complex32 <-> Complex64 Subset / Superset Conversions
// ============================================================================

pub fn complex32ToSupersetComplex64(c: Complex32): Complex64 {
    return Complex64 { re: c.re as f64, im: c.im as f64 };
}

pub fn complex32IsInSubsetComplex64(c: Complex64): bool {
    * = c;
    return true;
}

pub fn complex32FromSupersetComplex64(c: Complex64): Complex32? {
    return Complex32 { re: c.re as f32, im: c.im as f32 };
}

pub fn complex32FromSupersetUncheckedComplex64(c: Complex64): Complex32 {
    return Complex32 { re: c.re as f32, im: c.im as f32 };
}

pub fn complex64ToSupersetComplex32(c: Complex64): Complex32 {
    return Complex32 { re: c.re as f32, im: c.im as f32 };
}

pub fn complex64FromSupersetComplex32(c: Complex32): Complex64? {
    return Complex64 { re: c.re as f64, im: c.im as f64 };
}

// ============================================================================
// SupersetOf Ergonomic Alias Functions
// ============================================================================

pub fn supersetToSubsetF32(x: f64): f32? { return f32FromSupersetF64(x); }
pub fn supersetToSubsetUncheckedF32(x: f64): f32 { return f32FromSupersetUncheckedF64(x); }
pub fn supersetFromSubsetF32(x: f32): f64 { return f32ToSupersetF64(x); }

pub fn supersetComplex64ToSubsetF64(c: Complex64): f64? { return f64FromSupersetComplex64(c); }
pub fn supersetComplex64ToSubsetUncheckedF64(c: Complex64): f64 { return f64FromSupersetUncheckedComplex64(c); }
pub fn supersetComplex64FromSubsetF64(x: f64): Complex64 { return f64ToSupersetComplex64(x); }

pub fn supersetComplex32ToSubsetF32(c: Complex32): f32? { return f32FromSupersetComplex32(c); }
pub fn supersetComplex32FromSubsetF32(x: f32): Complex32 { return f32ToSupersetComplex32(x); }

pub fn supersetComplex64ToSubsetComplex32(c: Complex64): Complex32? { return complex32FromSupersetComplex64(c); }
pub fn supersetComplex64FromSubsetComplex32(c: Complex32): Complex64 { return complex32ToSupersetComplex64(c); }

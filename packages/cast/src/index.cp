// Source: crates.io/cast (https://github.com/japaric/cast)
/// Ergonomic, zero-allocation checked cast functions for primitive numeric types
/// (1:1 port of Rust `cast` v0.3.0).
///
/// This library provides checked and lossless cast functions across all CP
/// primitive numeric types (`u8`, `u16`, `u32`, `u64`, `u128`, `usize`,
/// `i8`, `i16`, `i32`, `i64`, `i128`, `isize`, `f32`, `f64`).
///
/// - **Infallible operations** (such as lossless integer promotion `u8 -> u16`
///   or `f32 -> f64`) return the target primitive directly with zero overhead.
/// - **Fallible operations** (narrowing, sign changes, float-to-int, `f64 -> f32`,
///   and `u128 -> f32`) return `CastResult<T>` carrying an exact `CastError`
///   (`Overflow`, `Underflow`, `Infinite`, or `NaN`), or `T?` for ergonomic
///   optional callers.
/// - `#![no_std]` compatible core with `@cfg(FEATURE_STD)` gating for
///   `StdError` trait integration and `@cfg(TARGET_POINTER_WIDTH_64)` /
///   `@cfg(not(TARGET_POINTER_WIDTH_64))` pointer-width specialization.

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time pointer-width gate mirroring `#[cfg(target_pointer_width = "64")]`.
pub const TARGET_POINTER_WIDTH_64: bool = true;

// ---------------------------------------------------------------------------
// Error Type & Core Traits (`CastError` / `Error`, `Display`, `StdError`)
// ---------------------------------------------------------------------------

/// Cast errors returned by fallible numeric conversions (mirrors `cast::Error`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CastError {
    /// Source value is greater than the maximum value that the destination type can hold.
    Overflow,
    /// Source value is smaller than the minimum value that the destination type can hold.
    Underflow,
    /// Infinite value cast to a type that can only represent finite values.
    Infinite,
    /// NaN value cast to a type that cannot represent a NaN value.
    NaN,

    /// Private/internal description helper mirroring `cast::Error::description_helper`.
    pub fn descriptionHelper(): string {
        return match (_) {
            CastError.Infinite => "Cannot store infinite value in finite type",
            CastError.NaN => "Cannot store NaN in type which does not support it",
            CastError.Overflow => "Overflow during numeric conversion",
            CastError.Underflow => "Underflow during numeric conversion",
        };
    }
}

/// Alias for `CastError` matching upstream `cast::Error`.
pub type Error = CastError;

/// Format trait for human-readable display output (mirrors `core::fmt::Display`).
pub trait Display {
    /// Returns the human-readable description string for this value.
    fn fmt(): string;
}

impl Display for CastError {
    pub fn fmt(): string {
        return _.descriptionHelper();
    }
}

/// Standard library error trait (mirrors `std::error::Error` under `#[cfg(feature = "std")]`).
@cfg(FEATURE_STD)
pub trait StdError {
    /// Returns a short description of this error.
    fn description(): string;
}

@cfg(FEATURE_STD)
impl StdError for CastError {
    pub fn description(): string {
        return _.descriptionHelper();
    }
}

// ---------------------------------------------------------------------------
// Generic Checked Result & Conversion Traits (`CastResult<T>`, `From<Src>`, `Cast<Src>`)
// ---------------------------------------------------------------------------

/// Tagged result of a fallible numeric cast (mirrors `Result<T, cast::Error>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastResult<T> {
    /// Converted value when `err == null`; zero/undefined placeholder on error.
    pub value: T,
    /// Exact `CastError` if the conversion failed, or `null` on success.
    pub err: CastError?,

    /// Constructs a successful `CastResult<T>`.
    pub static fn ok(v: T): CastResult<T> {
        return CastResult<T>{ value: v, err: null };
    }

    /// Constructs a failed `CastResult<T>` with the given `CastError`.
    pub static fn fail(e: CastError): CastResult<T> {
        return CastResult<T>{ value: 0 as T, err: e };
    }

    /// Returns `true` if the cast succeeded.
    pub fn isOk(): bool {
        return _.err == null;
    }

    /// Returns `true` if the cast failed.
    pub fn isErr(): bool {
        return _.err != null;
    }

    /// Returns the converted value if `ok`, or `default_val` on error.
    pub fn unwrapOr(default_val: T): T {
        if (_.err != null) {
            return default_val;
        }
        return _.value;
    }

    /// Converts this `CastResult<T>` into an optional `T?` (`null` on error).
    pub fn toOption(): T? {
        if (_.err != null) {
            return null;
        }
        return _.value;
    }
}

/// The infallible "cast from" operation (mirrors lossless `cast::From<Src, Output = Self>`).
pub trait From<Src> {
    /// Performs a lossless, infallible cast from `Src` to `Self`.
    static fn from(src: Src): Self;
}

/// The fallible checked "cast from" operation (mirrors `cast::From<Src, Output = Result<Self, Error>>`).
pub trait Cast<Src> {
    /// Performs a checked cast from `Src` to `Self`, returning `CastResult<Self>`.
    static fn cast(src: Src): CastResult<Self>;
}

// ---------------------------------------------------------------------------
// Migrated Rust `macro_rules!` Core Cast Primitives (`cast-0.3.0/src/lib.rs`)
// ---------------------------------------------------------------------------

/// Ported from Rust macro_rules! promotion! (`cast-0.3.0/src/lib.rs`).
/// Losslessly promotes `src` from `Src` to `Dst` where `Dst` can hold every value of `Src`.
pub fn castPromote(comptime Src: type, comptime Dst: type, src: Src): Dst {
    return src as Dst;
}

/// Ported from Rust macro_rules! half_promotion! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from signed `Src` to unsigned `Dst` where `Dst` holds all non-negative values of `Src`.
pub fn castHalfPromote(comptime Src: type, comptime Dst: type, src: Src): CastResult<Dst> {
    if (src < 0) {
        return CastResult<Dst>.fail(CastError.Underflow);
    }
    return CastResult<Dst>.ok(src as Dst);
}

/// Ported from Rust macro_rules! from_unsigned! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from unsigned `Src` to smaller integer `Dst` with explicit upper bound `dst_max`.
pub fn castFromUnsigned(comptime Src: type, comptime Dst: type, src: Src, dst_max: Src): CastResult<Dst> {
    if (src > dst_max) {
        return CastResult<Dst>.fail(CastError.Overflow);
    }
    return CastResult<Dst>.ok(src as Dst);
}

/// Ported from Rust macro_rules! from_signed! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from signed `Src` to smaller integer `Dst` with explicit bounds `[dst_min, dst_max]`.
pub fn castFromSigned(comptime Src: type, comptime Dst: type, src: Src, dst_min: Src, dst_max: Src): CastResult<Dst> {
    if (src < dst_min) {
        return CastResult<Dst>.fail(CastError.Underflow);
    }
    if (src > dst_max) {
        return CastResult<Dst>.fail(CastError.Overflow);
    }
    return CastResult<Dst>.ok(src as Dst);
}

/// Ported from Rust macro_rules! from_float! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from `f64` to integer `Dst` with exact NaN, Infinity, 1-ULP upper-bound,
/// unsigned `-1.0` truncation, and signed lower-bound checks.
pub fn castFromF64(comptime Dst: type, src: f64, is_unsigned: bool, min_val: f64, max_val: f64): CastResult<Dst> {
    if (src != src) {
        return CastResult<Dst>.fail(CastError.NaN);
    }
    const pos_inf: f64 = std.math.inf(f64);
    if (src == pos_inf || src == -pos_inf) {
        return CastResult<Dst>.fail(CastError.Infinite);
    }
    if (src > max_val) {
        return CastResult<Dst>.fail(CastError.Overflow);
    }
    if (is_unsigned) {
        // Negative values in (-1.0, 0.0] truncate to 0, matching Rust `cast` semantics.
        if (src <= -1.0) {
            return CastResult<Dst>.fail(CastError.Underflow);
        }
        if (src < 0.0) {
            return CastResult<Dst>.ok(0 as Dst);
        }
        return CastResult<Dst>.ok(src as Dst);
    }
    if (src < min_val) {
        return CastResult<Dst>.fail(CastError.Underflow);
    }
    return CastResult<Dst>.ok(src as Dst);
}

/// Ported from Rust macro_rules! from_float! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from `f32` to integer `Dst` with exact NaN, Infinity, 1-ULP upper-bound,
/// unsigned `-1.0` truncation, and signed lower-bound checks.
pub fn castFromF32(comptime Dst: type, src: f32, is_unsigned: bool, min_val: f32, max_val: f32): CastResult<Dst> {
    if (src != src) {
        return CastResult<Dst>.fail(CastError.NaN);
    }
    const pos_inf: f32 = std.math.inf(f32);
    if (src == pos_inf || src == -pos_inf) {
        return CastResult<Dst>.fail(CastError.Infinite);
    }
    if (src > max_val) {
        return CastResult<Dst>.fail(CastError.Overflow);
    }
    if (is_unsigned) {
        if (src <= (-1.0 as f32)) {
            return CastResult<Dst>.fail(CastError.Underflow);
        }
        if (src < (0.0 as f32)) {
            return CastResult<Dst>.ok(0 as Dst);
        }
        return CastResult<Dst>.ok(src as Dst);
    }
    if (src < min_val) {
        return CastResult<Dst>.fail(CastError.Underflow);
    }
    return CastResult<Dst>.ok(src as Dst);
}

/// Ported from Rust macro_rules! from_float_dst! (`cast-0.3.0/src/lib.rs`).
/// Checked cast from `f32` to `u128` where `u128` holds all finite positive `f32` values
/// (overflow is mathematically impossible).
pub fn castFromFloatDstU128(src: f32): CastResult<u128> {
    if (src != src) {
        return CastResult<u128>.fail(CastError.NaN);
    }
    const pos_inf: f32 = std.math.inf(f32);
    if (src == pos_inf || src == -pos_inf) {
        return CastResult<u128>.fail(CastError.Infinite);
    }
    if (src <= (-1.0 as f32)) {
        return CastResult<u128>.fail(CastError.Underflow);
    }
    if (src < (0.0 as f32)) {
        return CastResult<u128>.ok(0 as u128);
    }
    return CastResult<u128>.ok(src as u128);
}

/// Computes the largest `f64` strictly below `x` by decrementing its IEEE-754 bit pattern by 1 ULP.
/// Mirrors `f64::from_bits(($dst::MAX as f64).to_bits() - 1)` in `cast-0.3.0/src/lib.rs`.
pub fn prevUlpF64(x: f64): f64 {
    const bits: u64 = @bitCast(x);
    return @bitCast(bits - (1 as u64));
}

/// Computes the largest `f32` strictly below `x` by decrementing its IEEE-754 bit pattern by 1 ULP.
/// Mirrors `f32::from_bits(($dst::MAX as f32).to_bits() - 1)` in `cast-0.3.0/src/lib.rs`.
pub fn prevUlpF32(x: f32): f32 {
    const bits: u32 = @bitCast(x);
    return @bitCast(bits - (1 as u32));
}

// ---------------------------------------------------------------------------
// Missing Piece: `f64 -> f32` Checked Narrowing (`cast-0.3.0/src/lib.rs:522`)
// ---------------------------------------------------------------------------

/// Checked cast `f64 -> f32` preserving `NaN`, `+inf`, and `-inf`, and returning
/// `Underflow`/`Overflow` for finite values outside `[f32::MIN, f32::MAX]`.
pub fn f32FromF64(src: f64): CastResult<f32> {
    const pos_inf: f64 = std.math.inf(f64);
    if (src != src || src == pos_inf || src == -pos_inf) {
        return CastResult<f32>.ok(src as f32);
    }
    const f32_max: f64 = std.math.floatMax(f32) as f64;
    const f32_min: f64 = -f32_max;
    if (src < f32_min) {
        return CastResult<f32>.fail(CastError.Underflow);
    }
    if (src > f32_max) {
        return CastResult<f32>.fail(CastError.Overflow);
    }
    return CastResult<f32>.ok(src as f32);
}

// ---------------------------------------------------------------------------
// Checked Cast Functions (`fns!` Equivalent Across All 14 Numeric Types)
// ---------------------------------------------------------------------------

/// Ported from Rust macro_rules! fns! (`cast-0.3.0/src/lib.rs`).
/// Checked cast `i8 -> u8` (half promotion).
pub fn castU8FromI8(src: i8): CastResult<u8> { return castHalfPromote(i8, u8, src); }
/// Checked cast `i16 -> u8`.
pub fn castU8FromI16(src: i16): CastResult<u8> { return castFromSigned(i16, u8, src, 0, 255); }
/// Checked cast `i32 -> u8`.
pub fn castU8FromI32(src: i32): CastResult<u8> { return castFromSigned(i32, u8, src, 0, 255); }
/// Checked cast `i64 -> u8`.
pub fn castU8FromI64(src: i64): CastResult<u8> { return castFromSigned(i64, u8, src, 0, 255); }
/// Checked cast `i128 -> u8`.
pub fn castU8FromI128(src: i128): CastResult<u8> { return castFromSigned(i128, u8, src, 0, 255); }
/// Checked cast `isize -> u8`.
pub fn castU8FromIsize(src: isize): CastResult<u8> { return castFromSigned(isize, u8, src, 0, 255); }
/// Checked cast `u16 -> u8`.
pub fn castU8FromU16(src: u16): CastResult<u8> { return castFromUnsigned(u16, u8, src, 255); }
/// Checked cast `u32 -> u8`.
pub fn castU8FromU32(src: u32): CastResult<u8> { return castFromUnsigned(u32, u8, src, 255); }
/// Checked cast `u64 -> u8`.
pub fn castU8FromU64(src: u64): CastResult<u8> { return castFromUnsigned(u64, u8, src, 255); }
/// Checked cast `u128 -> u8`.
pub fn castU8FromU128(src: u128): CastResult<u8> { return castFromUnsigned(u128, u8, src, 255); }
/// Checked cast `usize -> u8`.
pub fn castU8FromUsize(src: usize): CastResult<u8> { return castFromUnsigned(usize, u8, src, 255); }
/// Checked cast `f32 -> u8`.
pub fn castU8FromF32(src: f32): CastResult<u8> { return castFromF32(u8, src, true, 0.0 as f32, 255.0 as f32); }
/// Checked cast `f64 -> u8`.
pub fn castU8FromF64(src: f64): CastResult<u8> { return castFromF64(u8, src, true, 0.0, 255.0); }

/// Checked cast `i8 -> u16` (half promotion).
pub fn castU16FromI8(src: i8): CastResult<u16> { return castHalfPromote(i8, u16, src); }
/// Checked cast `i16 -> u16` (half promotion).
pub fn castU16FromI16(src: i16): CastResult<u16> { return castHalfPromote(i16, u16, src); }
/// Checked cast `i32 -> u16`.
pub fn castU16FromI32(src: i32): CastResult<u16> { return castFromSigned(i32, u16, src, 0, 65535); }
/// Checked cast `i64 -> u16`.
pub fn castU16FromI64(src: i64): CastResult<u16> { return castFromSigned(i64, u16, src, 0, 65535); }
/// Checked cast `i128 -> u16`.
pub fn castU16FromI128(src: i128): CastResult<u16> { return castFromSigned(i128, u16, src, 0, 65535); }
/// Checked cast `u32 -> u16`.
pub fn castU16FromU32(src: u32): CastResult<u16> { return castFromUnsigned(u32, u16, src, 65535); }
/// Checked cast `u64 -> u16`.
pub fn castU16FromU64(src: u64): CastResult<u16> { return castFromUnsigned(u64, u16, src, 65535); }
/// Checked cast `u128 -> u16`.
pub fn castU16FromU128(src: u128): CastResult<u16> { return castFromUnsigned(u128, u16, src, 65535); }
/// Checked cast `usize -> u16`.
pub fn castU16FromUsize(src: usize): CastResult<u16> { return castFromUnsigned(usize, u16, src, 65535); }
/// Checked cast `f32 -> u16`.
pub fn castU16FromF32(src: f32): CastResult<u16> { return castFromF32(u16, src, true, 0.0 as f32, 65535.0 as f32); }
/// Checked cast `f64 -> u16`.
pub fn castU16FromF64(src: f64): CastResult<u16> { return castFromF64(u16, src, true, 0.0, 65535.0); }

/// Checked cast `i32 -> u32` (half promotion).
pub fn castU32FromI32(src: i32): CastResult<u32> { return castHalfPromote(i32, u32, src); }
/// Checked cast `i64 -> u32`.
pub fn castU32FromI64(src: i64): CastResult<u32> { return castFromSigned(i64, u32, src, 0, 4294967295); }
/// Checked cast `i128 -> u32`.
pub fn castU32FromI128(src: i128): CastResult<u32> { return castFromSigned(i128, u32, src, 0, 4294967295); }
/// Checked cast `u64 -> u32`.
pub fn castU32FromU64(src: u64): CastResult<u32> { return castFromUnsigned(u64, u32, src, 4294967295); }
/// Checked cast `u128 -> u32`.
pub fn castU32FromU128(src: u128): CastResult<u32> { return castFromUnsigned(u128, u32, src, 4294967295); }
/// Checked cast `f32 -> u32` (uses 1-ULP guard since `u32::MAX` rounds up in `f32`).
pub fn castU32FromF32(src: f32): CastResult<u32> {
    const max_f: f32 = prevUlpF32((4294967295 as u32) as f32);
    return castFromF32(u32, src, true, 0.0 as f32, max_f);
}
/// Checked cast `f64 -> u32`.
pub fn castU32FromF64(src: f64): CastResult<u32> { return castFromF64(u32, src, true, 0.0, 4294967295.0); }

/// Checked cast `i64 -> u64` (half promotion).
pub fn castU64FromI64(src: i64): CastResult<u64> { return castHalfPromote(i64, u64, src); }
/// Checked cast `i128 -> u64`.
pub fn castU64FromI128(src: i128): CastResult<u64> {
    return castFromSigned(i128, u64, src, 0, std.math.maxInt(u64) as i128);
}
/// Checked cast `u128 -> u64`.
pub fn castU64FromU128(src: u128): CastResult<u64> {
    return castFromUnsigned(u128, u64, src, std.math.maxInt(u64) as u128);
}
/// Checked cast `f32 -> u64` (uses 1-ULP guard).
pub fn castU64FromF32(src: f32): CastResult<u64> {
    const max_f: f32 = prevUlpF32((std.math.maxInt(u64)) as f32);
    return castFromF32(u64, src, true, 0.0 as f32, max_f);
}
/// Checked cast `f64 -> u64` (uses 1-ULP guard).
pub fn castU64FromF64(src: f64): CastResult<u64> {
    const max_f: f64 = prevUlpF64((std.math.maxInt(u64)) as f64);
    return castFromF64(u64, src, true, 0.0, max_f);
}

/// Checked cast `i128 -> u128` (half promotion).
pub fn castU128FromI128(src: i128): CastResult<u128> { return castHalfPromote(i128, u128, src); }
/// Checked cast `f32 -> u128` (overflow-free `from_float_dst!`).
pub fn castU128FromF32(src: f32): CastResult<u128> { return castFromFloatDstU128(src); }
/// Checked cast `f64 -> u128` (uses 1-ULP guard).
pub fn castU128FromF64(src: f64): CastResult<u128> {
    const max_f: f64 = prevUlpF64((std.math.maxInt(u128)) as f64);
    return castFromF64(u128, src, true, 0.0, max_f);
}

/// Checked cast `u8 -> i8`.
pub fn castI8FromU8(src: u8): CastResult<i8> { return castFromUnsigned(u8, i8, src, 127); }
/// Checked cast `u16 -> i8`.
pub fn castI8FromU16(src: u16): CastResult<i8> { return castFromUnsigned(u16, i8, src, 127); }
/// Checked cast `u32 -> i8`.
pub fn castI8FromU32(src: u32): CastResult<i8> { return castFromUnsigned(u32, i8, src, 127); }
/// Checked cast `u64 -> i8`.
pub fn castI8FromU64(src: u64): CastResult<i8> { return castFromUnsigned(u64, i8, src, 127); }
/// Checked cast `u128 -> i8`.
pub fn castI8FromU128(src: u128): CastResult<i8> { return castFromUnsigned(u128, i8, src, 127); }
/// Checked cast `i16 -> i8`.
pub fn castI8FromI16(src: i16): CastResult<i8> { return castFromSigned(i16, i8, src, -128, 127); }
/// Checked cast `i32 -> i8`.
pub fn castI8FromI32(src: i32): CastResult<i8> { return castFromSigned(i32, i8, src, -128, 127); }
/// Checked cast `i64 -> i8`.
pub fn castI8FromI64(src: i64): CastResult<i8> { return castFromSigned(i64, i8, src, -128, 127); }
/// Checked cast `i128 -> i8`.
pub fn castI8FromI128(src: i128): CastResult<i8> { return castFromSigned(i128, i8, src, -128, 127); }
/// Checked cast `f32 -> i8`.
pub fn castI8FromF32(src: f32): CastResult<i8> { return castFromF32(i8, src, false, -128.0 as f32, 127.0 as f32); }
/// Checked cast `f64 -> i8`.
pub fn castI8FromF64(src: f64): CastResult<i8> { return castFromF64(i8, src, false, -128.0, 127.0); }

/// Checked cast `u16 -> i16`.
pub fn castI16FromU16(src: u16): CastResult<i16> { return castFromUnsigned(u16, i16, src, 32767); }
/// Checked cast `u32 -> i16`.
pub fn castI16FromU32(src: u32): CastResult<i16> { return castFromUnsigned(u32, i16, src, 32767); }
/// Checked cast `u64 -> i16`.
pub fn castI16FromU64(src: u64): CastResult<i16> { return castFromUnsigned(u64, i16, src, 32767); }
/// Checked cast `i32 -> i16`.
pub fn castI16FromI32(src: i32): CastResult<i16> { return castFromSigned(i32, i16, src, -32768, 32767); }
/// Checked cast `i64 -> i16`.
pub fn castI16FromI64(src: i64): CastResult<i16> { return castFromSigned(i64, i16, src, -32768, 32767); }
/// Checked cast `i128 -> i16`.
pub fn castI16FromI128(src: i128): CastResult<i16> { return castFromSigned(i128, i16, src, -32768, 32767); }
/// Checked cast `f32 -> i16`.
pub fn castI16FromF32(src: f32): CastResult<i16> { return castFromF32(i16, src, false, -32768.0 as f32, 32767.0 as f32); }
/// Checked cast `f64 -> i16`.
pub fn castI16FromF64(src: f64): CastResult<i16> { return castFromF64(i16, src, false, -32768.0, 32767.0); }

/// Checked cast `u32 -> i32`.
pub fn castI32FromU32(src: u32): CastResult<i32> { return castFromUnsigned(u32, i32, src, 2147483647); }
/// Checked cast `u64 -> i32`.
pub fn castI32FromU64(src: u64): CastResult<i32> { return castFromUnsigned(u64, i32, src, 2147483647); }
/// Checked cast `u128 -> i32`.
pub fn castI32FromU128(src: u128): CastResult<i32> { return castFromUnsigned(u128, i32, src, 2147483647); }
/// Checked cast `i64 -> i32`.
pub fn castI32FromI64(src: i64): CastResult<i32> { return castFromSigned(i64, i32, src, -2147483648, 2147483647); }
/// Checked cast `i128 -> i32`.
pub fn castI32FromI128(src: i128): CastResult<i32> { return castFromSigned(i128, i32, src, -2147483648, 2147483647); }
/// Checked cast `f32 -> i32` (uses 1-ULP guard since `i32::MAX` rounds up in `f32`).
pub fn castI32FromF32(src: f32): CastResult<i32> {
    const max_f: f32 = prevUlpF32((2147483647 as i32) as f32);
    return castFromF32(i32, src, false, -2147483648.0 as f32, max_f);
}
/// Checked cast `f64 -> i32`.
pub fn castI32FromF64(src: f64): CastResult<i32> { return castFromF64(i32, src, false, -2147483648.0, 2147483647.0); }

/// Checked cast `u64 -> i64`.
pub fn castI64FromU64(src: u64): CastResult<i64> {
    return castFromUnsigned(u64, i64, src, std.math.maxInt(i64) as u64);
}
/// Checked cast `u128 -> i64`.
pub fn castI64FromU128(src: u128): CastResult<i64> {
    return castFromUnsigned(u128, i64, src, std.math.maxInt(i64) as u128);
}
/// Checked cast `i128 -> i64`.
pub fn castI64FromI128(src: i128): CastResult<i64> {
    return castFromSigned(i128, i64, src, std.math.minInt(i64) as i128, std.math.maxInt(i64) as i128);
}
/// Checked cast `f32 -> i64` (uses 1-ULP guard).
pub fn castI64FromF32(src: f32): CastResult<i64> {
    const max_f: f32 = prevUlpF32((std.math.maxInt(i64)) as f32);
    return castFromF32(i64, src, false, (std.math.minInt(i64)) as f32, max_f);
}
/// Checked cast `f64 -> i64` (uses 1-ULP guard).
pub fn castI64FromF64(src: f64): CastResult<i64> {
    const max_f: f64 = prevUlpF64((std.math.maxInt(i64)) as f64);
    return castFromF64(i64, src, false, (std.math.minInt(i64)) as f64, max_f);
}

/// Checked cast `u128 -> i128`.
pub fn castI128FromU128(src: u128): CastResult<i128> {
    return castFromUnsigned(u128, i128, src, std.math.maxInt(i128) as u128);
}
/// Checked cast `f32 -> i128` (uses 1-ULP guard).
pub fn castI128FromF32(src: f32): CastResult<i128> {
    const max_f: f32 = prevUlpF32((std.math.maxInt(i128)) as f32);
    return castFromF32(i128, src, false, (std.math.minInt(i128)) as f32, max_f);
}
/// Checked cast `f64 -> i128` (uses 1-ULP guard).
pub fn castI128FromF64(src: f64): CastResult<i128> {
    const max_f: f64 = prevUlpF64((std.math.maxInt(i128)) as f64);
    return castFromF64(i128, src, false, (std.math.minInt(i128)) as f64, max_f);
}

/// Checked cast `u128 -> f32` (mirrors `from_unsigned! { u128 => f32 }` in `cast-0.3.0/src/lib.rs:507`).
pub fn castF32FromU128(src: u128): CastResult<f32> {
    const f32_max_u128: u128 = std.math.maxInt(u128);
    // `f32::MAX` (~3.4028235e38) exceeds `u128::MAX` (~3.4028237e38 is slightly above f32::MAX)
    const max_exact: u128 = ((0xFFFFFF as u128) << 104);
    if (src > max_exact) {
        return CastResult<f32>.fail(CastError.Overflow);
    }
    * = f32_max_u128;
    return CastResult<f32>.ok(src as f32);
}

// ---------------------------------------------------------------------------
// Pointer-Width Gated `usize` / `isize` Conversions (`mod _64` / `mod _32`)
// ---------------------------------------------------------------------------

/// Checked cast `i64 -> usize` on 64-bit targets (half promotion, mirrors `mod _64`).
@cfg(TARGET_POINTER_WIDTH_64)
pub fn castUsizeFromI64(src: i64): CastResult<usize> {
    return castHalfPromote(i64, usize, src);
}

/// Checked cast `u64 -> isize` on 64-bit targets (mirrors `mod _64`).
@cfg(TARGET_POINTER_WIDTH_64)
pub fn castIsizeFromU64(src: u64): CastResult<isize> {
    return castFromUnsigned(u64, isize, src, std.math.maxInt(isize) as u64);
}

/// Lossless promotion `u64 -> usize` on 64-bit targets (mirrors `mod _64`).
@cfg(TARGET_POINTER_WIDTH_64)
pub fn castUsizeFromU64(src: u64): usize {
    return castPromote(u64, usize, src);
}

/// Lossless promotion `i64 -> isize` on 64-bit targets (mirrors `mod _64`).
@cfg(TARGET_POINTER_WIDTH_64)
pub fn castIsizeFromI64(src: i64): isize {
    return castPromote(i64, isize, src);
}

/// Checked cast `i64 -> usize` on 32-bit targets (mirrors `mod _32`).
@cfg(not(TARGET_POINTER_WIDTH_64))
pub fn castUsizeFromI64(src: i64): CastResult<usize> {
    return castFromSigned(i64, usize, src, 0, std.math.maxInt(usize) as i64);
}

/// Checked cast `u64 -> isize` on 32-bit targets (mirrors `mod _32`).
@cfg(not(TARGET_POINTER_WIDTH_64))
pub fn castIsizeFromU64(src: u64): CastResult<isize> {
    return castFromUnsigned(u64, isize, src, std.math.maxInt(isize) as u64);
}

// ---------------------------------------------------------------------------
// Typed Wrapper Structs Implementing `From<Src>` and `Cast<Src>` Traits
// ---------------------------------------------------------------------------

/// Trait-bearing wrapper around `u8` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastU8 {
    /// Underlying `u8` value.
    pub value: u8,
}

impl From<u8> for CastU8 {
    pub static fn from(src: u8): CastU8 { return CastU8{ value: src }; }
}

impl Cast<i64> for CastU8 {
    pub static fn cast(src: i64): CastResult<CastU8> {
        const r = castU8FromI64(src);
        if (r.err != null) { return CastResult<CastU8>{ value: CastU8{ value: 0 }, err: r.err }; }
        return CastResult<CastU8>{ value: CastU8{ value: r.value }, err: null };
    }
}

impl Cast<u64> for CastU8 {
    pub static fn cast(src: u64): CastResult<CastU8> {
        const r = castU8FromU64(src);
        if (r.err != null) { return CastResult<CastU8>{ value: CastU8{ value: 0 }, err: r.err }; }
        return CastResult<CastU8>{ value: CastU8{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `u16` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastU16 {
    /// Underlying `u16` value.
    pub value: u16,
}

impl From<u8> for CastU16 {
    pub static fn from(src: u8): CastU16 { return CastU16{ value: src as u16 }; }
}

impl Cast<i64> for CastU16 {
    pub static fn cast(src: i64): CastResult<CastU16> {
        const r = castU16FromI64(src);
        if (r.err != null) { return CastResult<CastU16>{ value: CastU16{ value: 0 }, err: r.err }; }
        return CastResult<CastU16>{ value: CastU16{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `u32` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastU32 {
    /// Underlying `u32` value.
    pub value: u32,
}

impl From<u16> for CastU32 {
    pub static fn from(src: u16): CastU32 { return CastU32{ value: src as u32 }; }
}

impl Cast<i64> for CastU32 {
    pub static fn cast(src: i64): CastResult<CastU32> {
        const r = castU32FromI64(src);
        if (r.err != null) { return CastResult<CastU32>{ value: CastU32{ value: 0 }, err: r.err }; }
        return CastResult<CastU32>{ value: CastU32{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `u64` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastU64 {
    /// Underlying `u64` value.
    pub value: u64,
}

impl From<u32> for CastU64 {
    pub static fn from(src: u32): CastU64 { return CastU64{ value: src as u64 }; }
}

impl Cast<i64> for CastU64 {
    pub static fn cast(src: i64): CastResult<CastU64> {
        const r = castU64FromI64(src);
        if (r.err != null) { return CastResult<CastU64>{ value: CastU64{ value: 0 }, err: r.err }; }
        return CastResult<CastU64>{ value: CastU64{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `i32` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastI32 {
    /// Underlying `i32` value.
    pub value: i32,
}

impl From<i16> for CastI32 {
    pub static fn from(src: i16): CastI32 { return CastI32{ value: src as i32 }; }
}

impl Cast<i64> for CastI32 {
    pub static fn cast(src: i64): CastResult<CastI32> {
        const r = castI32FromI64(src);
        if (r.err != null) { return CastResult<CastI32>{ value: CastI32{ value: 0 }, err: r.err }; }
        return CastResult<CastI32>{ value: CastI32{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `i64` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CastI64 {
    /// Underlying `i64` value.
    pub value: i64,
}

impl From<i32> for CastI64 {
    pub static fn from(src: i32): CastI64 { return CastI64{ value: src as i64 }; }
}

impl Cast<u64> for CastI64 {
    pub static fn cast(src: u64): CastResult<CastI64> {
        const r = castI64FromU64(src);
        if (r.err != null) { return CastResult<CastI64>{ value: CastI64{ value: 0 }, err: r.err }; }
        return CastResult<CastI64>{ value: CastI64{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `f32` implementing `From<Src>` and `Cast<Src>`.
@[Copy, Clone, PartialEq, Debug]
pub struct CastF32 {
    /// Underlying `f32` value.
    pub value: f32,
}

impl From<i16> for CastF32 {
    pub static fn from(src: i16): CastF32 { return CastF32{ value: src as f32 }; }
}

impl Cast<f64> for CastF32 {
    pub static fn cast(src: f64): CastResult<CastF32> {
        const r = f32FromF64(src);
        if (r.err != null) { return CastResult<CastF32>{ value: CastF32{ value: 0.0 as f32 }, err: r.err }; }
        return CastResult<CastF32>{ value: CastF32{ value: r.value }, err: null };
    }
}

/// Trait-bearing wrapper around `f64` implementing `From<Src>`.
@[Copy, Clone, PartialEq, Debug]
pub struct CastF64 {
    /// Underlying `f64` value.
    pub value: f64,
}

impl From<f32> for CastF64 {
    pub static fn from(src: f32): CastF64 { return CastF64{ value: src as f64 }; }
}

// ---------------------------------------------------------------------------
// Migrated Rust Test Property Macros (`cast-0.3.0/src/test.rs`)
// ---------------------------------------------------------------------------

/// Ported from Rust macro_rules! promote_and_back! (`cast-0.3.0/src/test.rs`).
/// Verifies that promoting `src` to `Dst` and casting back to `Src` round-trips cleanly.
pub fn verifyPromoteAndBack(comptime Src: type, comptime Dst: type, src: Src): bool {
    const promoted: Dst = src as Dst;
    const back: Src = promoted as Src;
    return back == src;
}

/// Ported from Rust macro_rules! symmetric_cast_between! (`cast-0.3.0/src/test.rs`).
/// Verifies symmetric signed/unsigned cast consistency for `i64 <-> u64`.
pub fn verifySymmetricCastI64U64(v: i64): bool {
    const r = castU64FromI64(v);
    if (v < 0) {
        return r.err != null && (r.err ?? CastError.Overflow) == CastError.Underflow;
    }
    const back = castI64FromU64(r.value);
    return back.isOk() && back.value == v;
}

/// Ported from Rust macro_rules! from_float! (`cast-0.3.0/src/test.rs`).
/// Verifies that `f64 -> i32` checked conversion matches exact boundary invariants.
pub fn verifyFromFloatF64ToI32(v: f64): bool {
    const r = castI32FromF64(v);
    if (v != v) {
        return (r.err ?? CastError.Overflow) == CastError.NaN;
    }
    const pos_inf: f64 = std.math.inf(f64);
    if (v == pos_inf || v == -pos_inf) {
        return (r.err ?? CastError.Overflow) == CastError.Infinite;
    }
    if (v < -2147483648.0) {
        return (r.err ?? CastError.Overflow) == CastError.Underflow;
    }
    if (v > 2147483647.0) {
        return (r.err ?? CastError.Underflow) == CastError.Overflow;
    }
    return r.isOk() && r.value == (v as i32);
}

// ---------------------------------------------------------------------------
// Preserved Optional API (100% Backwards-Compatible with Existing CP Callers)
// ---------------------------------------------------------------------------

/// Checked cast `i64 -> u8` (returns `null` on negative or > 255).
pub fn u8FromI64(v: i64): u8? {
    if (v < 0 || v > 255) {
        return null;
    }
    return v as u8;
}

/// Checked cast `u64 -> u8`.
pub fn u8FromU64(v: u64): u8? {
    if (v > 255) {
        return null;
    }
    return v as u8;
}

/// Checked cast `i64 -> u16`.
pub fn u16FromI64(v: i64): u16? {
    if (v < 0 || v > 65535) {
        return null;
    }
    return v as u16;
}

/// Checked cast `i64 -> u32`.
pub fn u32FromI64(v: i64): u32? {
    if (v < 0 || v > 4294967295) {
        return null;
    }
    return v as u32;
}

/// Checked cast `u64 -> u32`.
pub fn u32FromU64(v: u64): u32? {
    if (v > 4294967295) {
        return null;
    }
    return v as u32;
}

/// Checked cast `u64 -> i32`.
pub fn i32FromU64(v: u64): i32? {
    if (v > 2147483647) {
        return null;
    }
    return v as i32;
}

/// Checked cast `i64 -> i32`.
pub fn i32FromI64(v: i64): i32? {
    if (v < -2147483648 || v > 2147483647) {
        return null;
    }
    return v as i32;
}

/// Checked cast `i64 -> u64`.
pub fn u64FromI64(v: i64): u64? {
    if (v < 0) {
        return null;
    }
    return v as u64;
}

/// Checked cast `u64 -> i64`.
pub fn i64FromU64(v: u64): i64? {
    const max_i64: u64 = ((0x7FFFFFFF as u64) << 32) | (0xFFFFFFFF as u64);
    if (v > max_i64) {
        return null;
    }
    return v as i64;
}

/// Checked cast `i64 -> usize`.
pub fn usizeFromI64(v: i64): usize? {
    if (v < 0) {
        return null;
    }
    return v as usize;
}

/// Checked cast `f64 -> u32` (rejects NaN, Inf, negative, and > u32::MAX).
pub fn u32FromF64(v: f64): u32? {
    if (v != v) {
        return null; // NaN
    }
    if (v < 0.0 || v > 4294967295.0) {
        return null;
    }
    return v as u32;
}

/// Checked cast `f64 -> i32` (rejects NaN, Inf, < i32::MIN, > i32::MAX).
pub fn i32FromF64(v: f64): i32? {
    if (v != v) {
        return null; // NaN
    }
    if (v < -2147483648.0 || v > 2147483647.0) {
        return null;
    }
    return v as i32;
}

/// Checked cast `f64 -> u8`.
pub fn u8FromF64(v: f64): u8? {
    if (v != v || v < 0.0 || v > 255.0) {
        return null;
    }
    return v as u8;
}

/// Diagnoses exact `CastError` for `f64 -> i32` conversion.
pub fn checkF64ToI32(v: f64): CastError? {
    if (v != v) {
        return .NaN;
    }
    const pos_inf: f64 = std.math.inf(f64);
    if (v == pos_inf || v == -pos_inf) {
        return .Infinite;
    }
    if (v < -2147483648.0) {
        return .Underflow;
    }
    if (v > 2147483647.0) {
        return .Overflow;
    }
    return null;
}

export {
    FEATURE_STD,
    TARGET_POINTER_WIDTH_64,
    CastError,
    Error,
    Display,
    StdError,
    CastResult,
    From,
    Cast,
    castPromote,
    castHalfPromote,
    castFromUnsigned,
    castFromSigned,
    castFromF64,
    castFromF32,
    castFromFloatDstU128,
    prevUlpF64,
    prevUlpF32,
    f32FromF64,
    castU8FromI8,
    castU8FromI16,
    castU8FromI32,
    castU8FromI64,
    castU8FromI128,
    castU8FromIsize,
    castU8FromU16,
    castU8FromU32,
    castU8FromU64,
    castU8FromU128,
    castU8FromUsize,
    castU8FromF32,
    castU8FromF64,
    castU16FromI8,
    castU16FromI16,
    castU16FromI32,
    castU16FromI64,
    castU16FromI128,
    castU16FromU32,
    castU16FromU64,
    castU16FromU128,
    castU16FromUsize,
    castU16FromF32,
    castU16FromF64,
    castU32FromI32,
    castU32FromI64,
    castU32FromI128,
    castU32FromU64,
    castU32FromU128,
    castU32FromF32,
    castU32FromF64,
    castU64FromI64,
    castU64FromI128,
    castU64FromU128,
    castU64FromF32,
    castU64FromF64,
    castU128FromI128,
    castU128FromF32,
    castU128FromF64,
    castI8FromU8,
    castI8FromU16,
    castI8FromU32,
    castI8FromU64,
    castI8FromU128,
    castI8FromI16,
    castI8FromI32,
    castI8FromI64,
    castI8FromI128,
    castI8FromF32,
    castI8FromF64,
    castI16FromU16,
    castI16FromU32,
    castI16FromU64,
    castI16FromI32,
    castI16FromI64,
    castI16FromI128,
    castI16FromF32,
    castI16FromF64,
    castI32FromU32,
    castI32FromU64,
    castI32FromU128,
    castI32FromI64,
    castI32FromI128,
    castI32FromF32,
    castI32FromF64,
    castI64FromU64,
    castI64FromU128,
    castI64FromI128,
    castI64FromF32,
    castI64FromF64,
    castI128FromU128,
    castI128FromF32,
    castI128FromF64,
    castF32FromU128,
    castUsizeFromI64,
    castIsizeFromU64,
    castUsizeFromU64,
    castIsizeFromI64,
    CastU8,
    CastU16,
    CastU32,
    CastU64,
    CastI32,
    CastI64,
    CastF32,
    CastF64,
    verifyPromoteAndBack,
    verifySymmetricCastI64U64,
    verifyFromFloatF64ToI32,
    u8FromI64,
    u8FromU64,
    u16FromI64,
    u32FromI64,
    u32FromU64,
    i32FromU64,
    i32FromI64,
    u64FromI64,
    i64FromU64,
    usizeFromI64,
    u32FromF64,
    i32FromF64,
    u8FromF64,
    checkF64ToI32,
};

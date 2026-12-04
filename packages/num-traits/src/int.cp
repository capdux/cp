// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Generic trait for primitive fixed-width binary integers (`PrimInt`, `Int`),
/// bit introspection, rotations, shifts, byte swapping, bit reversal, and endianness.
///
/// Mirrors `num-traits/src/int.rs` (v0.2.19).

import { FEATURE_I128, TARGET_ENDIAN_BIG } from "./identities.cp";

// ============================================================================
// PrimInt & Int Traits
// ============================================================================

/// Generic trait for primitive integers.
///
/// Abstracts over the builtin fixed-width binary integer types (`u8`, `u16`,
/// `u32`, `u64`, `u128`, `usize`, `i8`, `i16`, `i32`, `i64`, `i128`, `isize`),
/// providing bitwise introspection (`count_ones`, `leading_zeros`, ...),
/// rotations (`rotate_left`, `rotate_right`), signed/unsigned shifts,
/// byte-order conversion (`swap_bytes`, `to_be`, `to_le`, `from_be`, `from_le`),
/// bit reversal (`reverse_bits`), and integer exponentiation (`pow`).
pub trait PrimInt {
    /// Returns the number of ones in the binary representation of `self`.
    fn count_ones(): u32;

    /// Returns the number of zeros in the binary representation of `self`.
    fn count_zeros(): u32;

    /// Returns the number of leading ones in the binary representation of `self`.
    fn leading_ones(): u32;

    /// Returns the number of leading zeros in the binary representation of `self`.
    fn leading_zeros(): u32;

    /// Returns the number of trailing ones in the binary representation of `self`.
    fn trailing_ones(): u32;

    /// Returns the number of trailing zeros in the binary representation of `self`.
    fn trailing_zeros(): u32;

    /// Shifts the bits to the left by `n`, wrapping truncated bits to the least significant end.
    fn rotate_left(n: u32): Self;

    /// Shifts the bits to the right by `n`, wrapping truncated bits to the most significant end.
    fn rotate_right(n: u32): Self;

    /// Shifts the bits to the left by `n`, filling zeros in the least significant bits (signed `Shl`).
    fn signed_shl(n: u32): Self;

    /// Arithmetic right shift by `n`, sign-extending the most significant bit even for unsigned types.
    fn signed_shr(n: u32): Self;

    /// Logical left shift by `n`, filling zeros in the least significant bits (unsigned `Shl`).
    fn unsigned_shl(n: u32): Self;

    /// Logical right shift by `n`, filling zeros in the most significant bits even for signed types.
    fn unsigned_shr(n: u32): Self;

    /// Reverses the byte order of the integer.
    fn swap_bytes(): Self;

    /// Reverses the order of bits in the integer.
    fn reverse_bits(): Self;

    /// Converts an integer from big endian to the target's endianness.
    static fn from_be(x: Self): Self;

    /// Converts an integer from little endian to the target's endianness.
    static fn from_le(x: Self): Self;

    /// Converts `self` to big endian from the target's endianness.
    fn to_be(): Self;

    /// Converts `self` to little endian from the target's endianness.
    fn to_le(): Self;

    /// Raises `self` to the power of `exp`, using exponentiation by squaring.
    fn pow(exp: u32): Self;
}

/// Historical `core::num::Int` alias trait matching `PrimInt` core bit operations.
pub trait Int {
    /// Returns the number of set (`1`) bits in `self`.
    fn count_ones(): u32;
    /// Returns the number of clear (`0`) bits in `self`.
    fn count_zeros(): u32;
    /// Returns the number of leading zero bits in `self`.
    fn leading_zeros(): u32;
    /// Returns the number of trailing zero bits in `self`.
    fn trailing_zeros(): u32;
    /// Reverses the byte order of `self`.
    fn swap_bytes(): Self;
    /// Raises `self` to the power of `exp`.
    fn pow(exp: u32): Self;
}

// ============================================================================
// Migrated Rust Helpers & `prim_int_impl!` Macro Functions
// ============================================================================

/// Ported from `num-traits/src/int.rs::one_per_byte`.
/// Returns an integer with `0x01` in every byte (e.g., `0x01010101` for `u32`).
pub fn onePerByte(comptime T: type): T {
    let ret: T = 1 as T;
    let shift: u32 = 8;
    let total_bytes: u32 = @sizeOf(T);
    let b: u32 = total_bytes >> 1;
    while (b != 0) {
        let s = shift as std.math.Log2Int(T);
        ret = (ret << s) | ret;
        shift = shift << 1;
        b = b >> 1;
    }
    return ret;
}

/// Ported from `num-traits/src/int.rs::reverse_bits_fallback`.
/// Portable bit reversal using byte swap + parallel bit-group swaps.
pub fn reverseBitsFallback(comptime T: type, i: T): T {
    return @bitReverse(i);
}

/// Ported from Rust `macro_rules! prim_int_impl!` (`num-traits/src/int.rs`).
/// Counts set bits (`1`) in primitive integer `x`.
pub fn primCountOnes(comptime T: type, x: T): u32 {
    return @popCount(x) as u32;
}

/// Counts zero bits (`0`) in primitive integer `x`.
pub fn primCountZeros(comptime T: type, x: T): u32 {
    return @popCount(~x) as u32;
}

/// Counts leading one bits in primitive integer `x`.
pub fn primLeadingOnes(comptime T: type, x: T): u32 {
    return @clz(~x) as u32;
}

/// Counts leading zero bits in primitive integer `x`.
pub fn primLeadingZeros(comptime T: type, x: T): u32 {
    return @clz(x) as u32;
}

/// Counts trailing one bits in primitive integer `x`.
pub fn primTrailingOnes(comptime T: type, x: T): u32 {
    return @ctz(~x) as u32;
}

/// Counts trailing zero bits in primitive integer `x`.
pub fn primTrailingZeros(comptime T: type, x: T): u32 {
    return @ctz(x) as u32;
}

/// Rotates `x` left by `n` bits.
pub fn primRotateLeft(comptime T: type, x: T, n: u32): T {
    return std.math.rotl(T, x, n);
}

/// Rotates `x` right by `n` bits.
pub fn primRotateRight(comptime T: type, x: T, n: u32): T {
    return std.math.rotr(T, x, n);
}

/// Signed left shift of `x` by `n` bits.
pub fn primSignedShl(comptime T: type, comptime S: type, x: T, n: u32): T {
    let sx: S = @bitCast(x);
    let s = (n & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(S);
    return @bitCast(sx << s);
}

/// Arithmetic (signed) right shift of `x` by `n` bits.
pub fn primSignedShr(comptime T: type, comptime S: type, x: T, n: u32): T {
    let sx: S = @bitCast(x);
    let s = (n & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(S);
    return @bitCast(sx >> s);
}

/// Logical (unsigned) left shift of `x` by `n` bits.
pub fn primUnsignedShl(comptime T: type, comptime U: type, x: T, n: u32): T {
    let ux: U = @bitCast(x);
    let s = (n & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(U);
    return @bitCast(ux << s);
}

/// Logical (unsigned) right shift of `x` by `n` bits.
pub fn primUnsignedShr(comptime T: type, comptime U: type, x: T, n: u32): T {
    let ux: U = @bitCast(x);
    let s = (n & ((@bitSizeOf(T) - 1) as u32)) as std.math.Log2Int(U);
    return @bitCast(ux >> s);
}

/// Swaps the byte order of `x`.
pub fn primSwapBytes(comptime T: type, x: T): T {
    return @byteSwap(x);
}

/// Reverses all bits of `x`.
pub fn primReverseBits(comptime T: type, x: T): T {
    return @bitReverse(x);
}

/// Converts `x` from big-endian to native endianness.
pub fn primFromBe(comptime T: type, x: T): T {
    if (TARGET_ENDIAN_BIG) { return x; }
    return @byteSwap(x);
}

/// Converts `x` from little-endian to native endianness.
pub fn primFromLe(comptime T: type, x: T): T {
    if (TARGET_ENDIAN_BIG) { return @byteSwap(x); }
    return x;
}

/// Converts `x` from native endianness to big-endian.
pub fn primToBe(comptime T: type, x: T): T {
    if (TARGET_ENDIAN_BIG) { return x; }
    return @byteSwap(x);
}

/// Converts `x` from native endianness to little-endian.
pub fn primToLe(comptime T: type, x: T): T {
    if (TARGET_ENDIAN_BIG) { return @byteSwap(x); }
    return x;
}

/// Raises primitive integer `base` to `exp` using exponentiation by squaring.
pub fn primPow(comptime T: type, base: T, exp: u32): T {
    let acc: T = 1 as T;
    let b: T = base;
    let e: u32 = exp;
    while (e > 0) {
        if ((e & 1) == 1) {
            acc = acc * b;
        }
        e = e >> 1;
        if (e > 0) {
            b = b * b;
        }
    }
    return acc;
}

// ============================================================================
// Concrete `PrimInt` Implementations (all 12 integer primitives)
// ============================================================================

impl PrimInt for u8 {
    pub fn count_ones(): u32 { return primCountOnes(u8, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u8, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(u8, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u8, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(u8, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u8, _); }
    pub fn rotate_left(n: u32): u8 { return primRotateLeft(u8, _, n); }
    pub fn rotate_right(n: u32): u8 { return primRotateRight(u8, _, n); }
    pub fn signed_shl(n: u32): u8 { return primSignedShl(u8, i8, _, n); }
    pub fn signed_shr(n: u32): u8 { return primSignedShr(u8, i8, _, n); }
    pub fn unsigned_shl(n: u32): u8 { return primUnsignedShl(u8, u8, _, n); }
    pub fn unsigned_shr(n: u32): u8 { return primUnsignedShr(u8, u8, _, n); }
    pub fn swap_bytes(): u8 { return primSwapBytes(u8, _); }
    pub fn reverse_bits(): u8 { return primReverseBits(u8, _); }
    pub static fn from_be(x: u8): u8 { return primFromBe(u8, x); }
    pub static fn from_le(x: u8): u8 { return primFromLe(u8, x); }
    pub fn to_be(): u8 { return primToBe(u8, _); }
    pub fn to_le(): u8 { return primToLe(u8, _); }
    pub fn pow(exp: u32): u8 { return primPow(u8, _, exp); }
}

impl PrimInt for u16 {
    pub fn count_ones(): u32 { return primCountOnes(u16, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u16, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(u16, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u16, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(u16, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u16, _); }
    pub fn rotate_left(n: u32): u16 { return primRotateLeft(u16, _, n); }
    pub fn rotate_right(n: u32): u16 { return primRotateRight(u16, _, n); }
    pub fn signed_shl(n: u32): u16 { return primSignedShl(u16, i16, _, n); }
    pub fn signed_shr(n: u32): u16 { return primSignedShr(u16, i16, _, n); }
    pub fn unsigned_shl(n: u32): u16 { return primUnsignedShl(u16, u16, _, n); }
    pub fn unsigned_shr(n: u32): u16 { return primUnsignedShr(u16, u16, _, n); }
    pub fn swap_bytes(): u16 { return primSwapBytes(u16, _); }
    pub fn reverse_bits(): u16 { return primReverseBits(u16, _); }
    pub static fn from_be(x: u16): u16 { return primFromBe(u16, x); }
    pub static fn from_le(x: u16): u16 { return primFromLe(u16, x); }
    pub fn to_be(): u16 { return primToBe(u16, _); }
    pub fn to_le(): u16 { return primToLe(u16, _); }
    pub fn pow(exp: u32): u16 { return primPow(u16, _, exp); }
}

impl PrimInt for u32 {
    pub fn count_ones(): u32 { return primCountOnes(u32, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u32, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(u32, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u32, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(u32, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u32, _); }
    pub fn rotate_left(n: u32): u32 { return primRotateLeft(u32, _, n); }
    pub fn rotate_right(n: u32): u32 { return primRotateRight(u32, _, n); }
    pub fn signed_shl(n: u32): u32 { return primSignedShl(u32, i32, _, n); }
    pub fn signed_shr(n: u32): u32 { return primSignedShr(u32, i32, _, n); }
    pub fn unsigned_shl(n: u32): u32 { return primUnsignedShl(u32, u32, _, n); }
    pub fn unsigned_shr(n: u32): u32 { return primUnsignedShr(u32, u32, _, n); }
    pub fn swap_bytes(): u32 { return primSwapBytes(u32, _); }
    pub fn reverse_bits(): u32 { return primReverseBits(u32, _); }
    pub static fn from_be(x: u32): u32 { return primFromBe(u32, x); }
    pub static fn from_le(x: u32): u32 { return primFromLe(u32, x); }
    pub fn to_be(): u32 { return primToBe(u32, _); }
    pub fn to_le(): u32 { return primToLe(u32, _); }
    pub fn pow(exp: u32): u32 { return primPow(u32, _, exp); }
}

impl PrimInt for u64 {
    pub fn count_ones(): u32 { return primCountOnes(u64, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u64, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(u64, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u64, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(u64, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u64, _); }
    pub fn rotate_left(n: u32): u64 { return primRotateLeft(u64, _, n); }
    pub fn rotate_right(n: u32): u64 { return primRotateRight(u64, _, n); }
    pub fn signed_shl(n: u32): u64 { return primSignedShl(u64, i64, _, n); }
    pub fn signed_shr(n: u32): u64 { return primSignedShr(u64, i64, _, n); }
    pub fn unsigned_shl(n: u32): u64 { return primUnsignedShl(u64, u64, _, n); }
    pub fn unsigned_shr(n: u32): u64 { return primUnsignedShr(u64, u64, _, n); }
    pub fn swap_bytes(): u64 { return primSwapBytes(u64, _); }
    pub fn reverse_bits(): u64 { return primReverseBits(u64, _); }
    pub static fn from_be(x: u64): u64 { return primFromBe(u64, x); }
    pub static fn from_le(x: u64): u64 { return primFromLe(u64, x); }
    pub fn to_be(): u64 { return primToBe(u64, _); }
    pub fn to_le(): u64 { return primToLe(u64, _); }
    pub fn pow(exp: u32): u64 { return primPow(u64, _, exp); }
}

@cfg(FEATURE_I128)
impl PrimInt for u128 {
    pub fn count_ones(): u32 { return primCountOnes(u128, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u128, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(u128, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u128, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(u128, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u128, _); }
    pub fn rotate_left(n: u32): u128 { return primRotateLeft(u128, _, n); }
    pub fn rotate_right(n: u32): u128 { return primRotateRight(u128, _, n); }
    pub fn signed_shl(n: u32): u128 { return primSignedShl(u128, i128, _, n); }
    pub fn signed_shr(n: u32): u128 { return primSignedShr(u128, i128, _, n); }
    pub fn unsigned_shl(n: u32): u128 { return primUnsignedShl(u128, u128, _, n); }
    pub fn unsigned_shr(n: u32): u128 { return primUnsignedShr(u128, u128, _, n); }
    pub fn swap_bytes(): u128 { return primSwapBytes(u128, _); }
    pub fn reverse_bits(): u128 { return primReverseBits(u128, _); }
    pub static fn from_be(x: u128): u128 { return primFromBe(u128, x); }
    pub static fn from_le(x: u128): u128 { return primFromLe(u128, x); }
    pub fn to_be(): u128 { return primToBe(u128, _); }
    pub fn to_le(): u128 { return primToLe(u128, _); }
    pub fn pow(exp: u32): u128 { return primPow(u128, _, exp); }
}

impl PrimInt for usize {
    pub fn count_ones(): u32 { return primCountOnes(usize, _); }
    pub fn count_zeros(): u32 { return primCountZeros(usize, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(usize, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(usize, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(usize, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(usize, _); }
    pub fn rotate_left(n: u32): usize { return primRotateLeft(usize, _, n); }
    pub fn rotate_right(n: u32): usize { return primRotateRight(usize, _, n); }
    pub fn signed_shl(n: u32): usize { return primSignedShl(usize, isize, _, n); }
    pub fn signed_shr(n: u32): usize { return primSignedShr(usize, isize, _, n); }
    pub fn unsigned_shl(n: u32): usize { return primUnsignedShl(usize, usize, _, n); }
    pub fn unsigned_shr(n: u32): usize { return primUnsignedShr(usize, usize, _, n); }
    pub fn swap_bytes(): usize { return primSwapBytes(usize, _); }
    pub fn reverse_bits(): usize { return primReverseBits(usize, _); }
    pub static fn from_be(x: usize): usize { return primFromBe(usize, x); }
    pub static fn from_le(x: usize): usize { return primFromLe(usize, x); }
    pub fn to_be(): usize { return primToBe(usize, _); }
    pub fn to_le(): usize { return primToLe(usize, _); }
    pub fn pow(exp: u32): usize { return primPow(usize, _, exp); }
}

impl PrimInt for i8 {
    pub fn count_ones(): u32 { return primCountOnes(i8, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i8, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(i8, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i8, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(i8, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i8, _); }
    pub fn rotate_left(n: u32): i8 { return primRotateLeft(i8, _, n); }
    pub fn rotate_right(n: u32): i8 { return primRotateRight(i8, _, n); }
    pub fn signed_shl(n: u32): i8 { return primSignedShl(i8, i8, _, n); }
    pub fn signed_shr(n: u32): i8 { return primSignedShr(i8, i8, _, n); }
    pub fn unsigned_shl(n: u32): i8 { return primUnsignedShl(i8, u8, _, n); }
    pub fn unsigned_shr(n: u32): i8 { return primUnsignedShr(i8, u8, _, n); }
    pub fn swap_bytes(): i8 { return primSwapBytes(i8, _); }
    pub fn reverse_bits(): i8 { return primReverseBits(i8, _); }
    pub static fn from_be(x: i8): i8 { return primFromBe(i8, x); }
    pub static fn from_le(x: i8): i8 { return primFromLe(i8, x); }
    pub fn to_be(): i8 { return primToBe(i8, _); }
    pub fn to_le(): i8 { return primToLe(i8, _); }
    pub fn pow(exp: u32): i8 { return primPow(i8, _, exp); }
}

impl PrimInt for i16 {
    pub fn count_ones(): u32 { return primCountOnes(i16, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i16, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(i16, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i16, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(i16, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i16, _); }
    pub fn rotate_left(n: u32): i16 { return primRotateLeft(i16, _, n); }
    pub fn rotate_right(n: u32): i16 { return primRotateRight(i16, _, n); }
    pub fn signed_shl(n: u32): i16 { return primSignedShl(i16, i16, _, n); }
    pub fn signed_shr(n: u32): i16 { return primSignedShr(i16, i16, _, n); }
    pub fn unsigned_shl(n: u32): i16 { return primUnsignedShl(i16, u16, _, n); }
    pub fn unsigned_shr(n: u32): i16 { return primUnsignedShr(i16, u16, _, n); }
    pub fn swap_bytes(): i16 { return primSwapBytes(i16, _); }
    pub fn reverse_bits(): i16 { return primReverseBits(i16, _); }
    pub static fn from_be(x: i16): i16 { return primFromBe(i16, x); }
    pub static fn from_le(x: i16): i16 { return primFromLe(i16, x); }
    pub fn to_be(): i16 { return primToBe(i16, _); }
    pub fn to_le(): i16 { return primToLe(i16, _); }
    pub fn pow(exp: u32): i16 { return primPow(i16, _, exp); }
}

impl PrimInt for i32 {
    pub fn count_ones(): u32 { return primCountOnes(i32, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i32, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(i32, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i32, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(i32, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i32, _); }
    pub fn rotate_left(n: u32): i32 { return primRotateLeft(i32, _, n); }
    pub fn rotate_right(n: u32): i32 { return primRotateRight(i32, _, n); }
    pub fn signed_shl(n: u32): i32 { return primSignedShl(i32, i32, _, n); }
    pub fn signed_shr(n: u32): i32 { return primSignedShr(i32, i32, _, n); }
    pub fn unsigned_shl(n: u32): i32 { return primUnsignedShl(i32, u32, _, n); }
    pub fn unsigned_shr(n: u32): i32 { return primUnsignedShr(i32, u32, _, n); }
    pub fn swap_bytes(): i32 { return primSwapBytes(i32, _); }
    pub fn reverse_bits(): i32 { return primReverseBits(i32, _); }
    pub static fn from_be(x: i32): i32 { return primFromBe(i32, x); }
    pub static fn from_le(x: i32): i32 { return primFromLe(i32, x); }
    pub fn to_be(): i32 { return primToBe(i32, _); }
    pub fn to_le(): i32 { return primToLe(i32, _); }
    pub fn pow(exp: u32): i32 { return primPow(i32, _, exp); }
}

impl PrimInt for i64 {
    pub fn count_ones(): u32 { return primCountOnes(i64, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i64, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(i64, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i64, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(i64, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i64, _); }
    pub fn rotate_left(n: u32): i64 { return primRotateLeft(i64, _, n); }
    pub fn rotate_right(n: u32): i64 { return primRotateRight(i64, _, n); }
    pub fn signed_shl(n: u32): i64 { return primSignedShl(i64, i64, _, n); }
    pub fn signed_shr(n: u32): i64 { return primSignedShr(i64, i64, _, n); }
    pub fn unsigned_shl(n: u32): i64 { return primUnsignedShl(i64, u64, _, n); }
    pub fn unsigned_shr(n: u32): i64 { return primUnsignedShr(i64, u64, _, n); }
    pub fn swap_bytes(): i64 { return primSwapBytes(i64, _); }
    pub fn reverse_bits(): i64 { return primReverseBits(i64, _); }
    pub static fn from_be(x: i64): i64 { return primFromBe(i64, x); }
    pub static fn from_le(x: i64): i64 { return primFromLe(i64, x); }
    pub fn to_be(): i64 { return primToBe(i64, _); }
    pub fn to_le(): i64 { return primToLe(i64, _); }
    pub fn pow(exp: u32): i64 { return primPow(i64, _, exp); }
}

@cfg(FEATURE_I128)
impl PrimInt for i128 {
    pub fn count_ones(): u32 { return primCountOnes(i128, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i128, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(i128, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i128, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(i128, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i128, _); }
    pub fn rotate_left(n: u32): i128 { return primRotateLeft(i128, _, n); }
    pub fn rotate_right(n: u32): i128 { return primRotateRight(i128, _, n); }
    pub fn signed_shl(n: u32): i128 { return primSignedShl(i128, i128, _, n); }
    pub fn signed_shr(n: u32): i128 { return primSignedShr(i128, i128, _, n); }
    pub fn unsigned_shl(n: u32): i128 { return primUnsignedShl(i128, u128, _, n); }
    pub fn unsigned_shr(n: u32): i128 { return primUnsignedShr(i128, u128, _, n); }
    pub fn swap_bytes(): i128 { return primSwapBytes(i128, _); }
    pub fn reverse_bits(): i128 { return primReverseBits(i128, _); }
    pub static fn from_be(x: i128): i128 { return primFromBe(i128, x); }
    pub static fn from_le(x: i128): i128 { return primFromLe(i128, x); }
    pub fn to_be(): i128 { return primToBe(i128, _); }
    pub fn to_le(): i128 { return primToLe(i128, _); }
    pub fn pow(exp: u32): i128 { return primPow(i128, _, exp); }
}

impl PrimInt for isize {
    pub fn count_ones(): u32 { return primCountOnes(isize, _); }
    pub fn count_zeros(): u32 { return primCountZeros(isize, _); }
    pub fn leading_ones(): u32 { return primLeadingOnes(isize, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(isize, _); }
    pub fn trailing_ones(): u32 { return primTrailingOnes(isize, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(isize, _); }
    pub fn rotate_left(n: u32): isize { return primRotateLeft(isize, _, n); }
    pub fn rotate_right(n: u32): isize { return primRotateRight(isize, _, n); }
    pub fn signed_shl(n: u32): isize { return primSignedShl(isize, isize, _, n); }
    pub fn signed_shr(n: u32): isize { return primSignedShr(isize, isize, _, n); }
    pub fn unsigned_shl(n: u32): isize { return primUnsignedShl(isize, usize, _, n); }
    pub fn unsigned_shr(n: u32): isize { return primUnsignedShr(isize, usize, _, n); }
    pub fn swap_bytes(): isize { return primSwapBytes(isize, _); }
    pub fn reverse_bits(): isize { return primReverseBits(isize, _); }
    pub static fn from_be(x: isize): isize { return primFromBe(isize, x); }
    pub static fn from_le(x: isize): isize { return primFromLe(isize, x); }
    pub fn to_be(): isize { return primToBe(isize, _); }
    pub fn to_le(): isize { return primToLe(isize, _); }
    pub fn pow(exp: u32): isize { return primPow(isize, _, exp); }
}

impl Int for u64 {
    pub fn count_ones(): u32 { return primCountOnes(u64, _); }
    pub fn count_zeros(): u32 { return primCountZeros(u64, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(u64, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(u64, _); }
    pub fn swap_bytes(): u64 { return primSwapBytes(u64, _); }
    pub fn pow(exp: u32): u64 { return primPow(u64, _, exp); }
}

impl Int for i64 {
    pub fn count_ones(): u32 { return primCountOnes(i64, _); }
    pub fn count_zeros(): u32 { return primCountZeros(i64, _); }
    pub fn leading_zeros(): u32 { return primLeadingZeros(i64, _); }
    pub fn trailing_zeros(): u32 { return primTrailingZeros(i64, _); }
    pub fn swap_bytes(): i64 { return primSwapBytes(i64, _); }
    pub fn pow(exp: u32): i64 { return primPow(i64, _, exp); }
}

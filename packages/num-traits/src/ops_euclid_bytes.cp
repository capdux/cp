// Source: crates.io/num-traits (https://github.com/rust-num/num-traits)
/// Euclidean division (`Euclid`, `CheckedEuclid`), endian byte serialization
/// (`NumBytes`, `ToBytes`, `FromBytes`), multiplicative inverse (`Inv`), and
/// fused multiply-add (`MulAdd`, `MulAddAssign`).
///
/// Mirrors `num-traits/src/ops/{euclid.rs, bytes.rs, inv.rs, mul_add.rs}` (v0.2.19).

import { FEATURE_STD, FEATURE_I128, TARGET_POINTER_WIDTH_64, TARGET_ENDIAN_BIG } from "./identities.cp";

// ============================================================================
// Euclidean Division Traits (`Euclid`, `CheckedEuclid`)
// ============================================================================

/// Pair `(quotient, remainder)` returned by Euclidean division.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DivRemResult<T> {
    /// Euclidean quotient.
    pub quot: T,
    /// Non-negative Euclidean remainder.
    pub rem: T,
}

/// Euclidean division and least non-negative remainder (mirrors `num_traits::Euclid`).
pub trait Euclid {
    /// Calculates Euclidean division `self.div_euclid(v)`.
    fn div_euclid(v: Self): Self;
    /// Calculates the least non-negative remainder `self.rem_euclid(v)`.
    fn rem_euclid(v: Self): Self;
    /// Returns both quotient and remainder `(div_euclid, rem_euclid)`.
    fn div_rem_euclid(v: Self): DivRemResult<Self>;
}

/// Checked Euclidean division returning `null` on division by zero or signed overflow.
pub trait CheckedEuclid {
    /// Checked Euclidean division, returning `null` on zero divisor or `MIN / -1`.
    fn checked_div_euclid(v: Self): Self?;
    /// Checked Euclidean remainder, returning `null` on zero divisor or `MIN % -1`.
    fn checked_rem_euclid(v: Self): Self?;
    /// Checked `(quot, rem)` pair.
    fn checked_div_rem_euclid(v: Self): DivRemResult<Self>?;
}

// ============================================================================
// Migrated Euclid Macros (`euclid_forward_impl!`, `checked_euclid_forward_impl!`)
// ============================================================================

/// Ported from Rust `macro_rules! euclid_forward_impl!` (`num-traits/src/ops/euclid.rs`).
pub fn euclidDivUnsigned(comptime T: type, a: T, b: T): T {
    return a / b;
}

/// Unsigned Euclidean remainder helper.
pub fn euclidRemUnsigned(comptime T: type, a: T, b: T): T {
    return a % b;
}

/// Signed Euclidean division helper (floor-toward-negative-infinity for positive divisor).
pub fn euclidDivSigned(comptime T: type, a: T, b: T): T {
    let q: T = @divTrunc(a, b);
    let r: T = @rem(a, b);
    if (r < (0 as T)) {
        if (b > (0 as T)) { return q - (1 as T); }
        return q + (1 as T);
    }
    return q;
}

/// Signed Euclidean remainder helper (always `0 <= r < |b|`).
pub fn euclidRemSigned(comptime T: type, a: T, b: T): T {
    let r: T = @rem(a, b);
    if (r < (0 as T)) {
        if (b > (0 as T)) { return r + b; }
        return r - b;
    }
    return r;
}

/// Floating-point Euclidean division helper.
pub fn euclidDivFloat(comptime T: type, a: T, b: T): T {
    let q: T = @trunc(a / b);
    let r: T = @rem(a, b);
    if (r < (0.0 as T)) {
        if (b > (0.0 as T)) { return q - (1.0 as T); }
        return q + (1.0 as T);
    }
    return q;
}

/// Floating-point Euclidean remainder helper.
pub fn euclidRemFloat(comptime T: type, a: T, b: T): T {
    let r: T = @rem(a, b);
    if (r < (0.0 as T)) { return r + @abs(b); }
    return r;
}

/// Ported from Rust `macro_rules! checked_euclid_forward_impl!` (`num-traits/src/ops/euclid.rs`).
pub fn checkedEuclidDivUnsigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    return a / b;
}

/// Checked unsigned Euclidean remainder.
pub fn checkedEuclidRemUnsigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    return a % b;
}

/// Checked signed Euclidean division.
pub fn checkedEuclidDivSigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    if (a == std.math.minInt(T) && b == (-1 as T)) { return null; }
    return euclidDivSigned(T, a, b);
}

/// Checked signed Euclidean remainder.
pub fn checkedEuclidRemSigned(comptime T: type, a: T, b: T): T? {
    if (b == (0 as T)) { return null; }
    if (a == std.math.minInt(T) && b == (-1 as T)) { return null; }
    return euclidRemSigned(T, a, b);
}

/// Checked signed `(quot, rem)` Euclidean division pair.
pub fn checkedEuclidDivRemSigned(comptime T: type, a: T, b: T): DivRemResult<T>? {
    if (b == (0 as T)) { return null; }
    if (a == std.math.minInt(T) && b == (-1 as T)) { return null; }
    return DivRemResult<T>{ quot: euclidDivSigned(T, a, b), rem: euclidRemSigned(T, a, b) };
}

/// Checked unsigned `(quot, rem)` Euclidean division pair.
pub fn checkedEuclidDivRemUnsigned(comptime T: type, a: T, b: T): DivRemResult<T>? {
    if (b == (0 as T)) { return null; }
    return DivRemResult<T>{ quot: a / b, rem: a % b };
}

impl Euclid for u8 {
    pub fn div_euclid(v: u8): u8 { return euclidDivUnsigned(u8, _, v); }
    pub fn rem_euclid(v: u8): u8 { return euclidRemUnsigned(u8, _, v); }
    pub fn div_rem_euclid(v: u8): DivRemResult<u8> { return DivRemResult<u8>{ quot: _ / v, rem: _ % v }; }
}
impl Euclid for u16 {
    pub fn div_euclid(v: u16): u16 { return euclidDivUnsigned(u16, _, v); }
    pub fn rem_euclid(v: u16): u16 { return euclidRemUnsigned(u16, _, v); }
    pub fn div_rem_euclid(v: u16): DivRemResult<u16> { return DivRemResult<u16>{ quot: _ / v, rem: _ % v }; }
}
impl Euclid for u32 {
    pub fn div_euclid(v: u32): u32 { return euclidDivUnsigned(u32, _, v); }
    pub fn rem_euclid(v: u32): u32 { return euclidRemUnsigned(u32, _, v); }
    pub fn div_rem_euclid(v: u32): DivRemResult<u32> { return DivRemResult<u32>{ quot: _ / v, rem: _ % v }; }
}
impl Euclid for u64 {
    pub fn div_euclid(v: u64): u64 { return euclidDivUnsigned(u64, _, v); }
    pub fn rem_euclid(v: u64): u64 { return euclidRemUnsigned(u64, _, v); }
    pub fn div_rem_euclid(v: u64): DivRemResult<u64> { return DivRemResult<u64>{ quot: _ / v, rem: _ % v }; }
}
impl Euclid for usize {
    pub fn div_euclid(v: usize): usize { return euclidDivUnsigned(usize, _, v); }
    pub fn rem_euclid(v: usize): usize { return euclidRemUnsigned(usize, _, v); }
    pub fn div_rem_euclid(v: usize): DivRemResult<usize> { return DivRemResult<usize>{ quot: _ / v, rem: _ % v }; }
}
@cfg(FEATURE_I128)
impl Euclid for u128 {
    pub fn div_euclid(v: u128): u128 { return euclidDivUnsigned(u128, _, v); }
    pub fn rem_euclid(v: u128): u128 { return euclidRemUnsigned(u128, _, v); }
    pub fn div_rem_euclid(v: u128): DivRemResult<u128> { return DivRemResult<u128>{ quot: _ / v, rem: _ % v }; }
}
impl Euclid for i8 {
    pub fn div_euclid(v: i8): i8 { return euclidDivSigned(i8, _, v); }
    pub fn rem_euclid(v: i8): i8 { return euclidRemSigned(i8, _, v); }
    pub fn div_rem_euclid(v: i8): DivRemResult<i8> { return DivRemResult<i8>{ quot: euclidDivSigned(i8, _, v), rem: euclidRemSigned(i8, _, v) }; }
}
impl Euclid for i16 {
    pub fn div_euclid(v: i16): i16 { return euclidDivSigned(i16, _, v); }
    pub fn rem_euclid(v: i16): i16 { return euclidRemSigned(i16, _, v); }
    pub fn div_rem_euclid(v: i16): DivRemResult<i16> { return DivRemResult<i16>{ quot: euclidDivSigned(i16, _, v), rem: euclidRemSigned(i16, _, v) }; }
}
impl Euclid for i32 {
    pub fn div_euclid(v: i32): i32 { return euclidDivSigned(i32, _, v); }
    pub fn rem_euclid(v: i32): i32 { return euclidRemSigned(i32, _, v); }
    pub fn div_rem_euclid(v: i32): DivRemResult<i32> { return DivRemResult<i32>{ quot: euclidDivSigned(i32, _, v), rem: euclidRemSigned(i32, _, v) }; }
}
impl Euclid for i64 {
    pub fn div_euclid(v: i64): i64 { return euclidDivSigned(i64, _, v); }
    pub fn rem_euclid(v: i64): i64 { return euclidRemSigned(i64, _, v); }
    pub fn div_rem_euclid(v: i64): DivRemResult<i64> { return DivRemResult<i64>{ quot: euclidDivSigned(i64, _, v), rem: euclidRemSigned(i64, _, v) }; }
}
impl Euclid for isize {
    pub fn div_euclid(v: isize): isize { return euclidDivSigned(isize, _, v); }
    pub fn rem_euclid(v: isize): isize { return euclidRemSigned(isize, _, v); }
    pub fn div_rem_euclid(v: isize): DivRemResult<isize> { return DivRemResult<isize>{ quot: euclidDivSigned(isize, _, v), rem: euclidRemSigned(isize, _, v) }; }
}
@cfg(FEATURE_I128)
impl Euclid for i128 {
    pub fn div_euclid(v: i128): i128 { return euclidDivSigned(i128, _, v); }
    pub fn rem_euclid(v: i128): i128 { return euclidRemSigned(i128, _, v); }
    pub fn div_rem_euclid(v: i128): DivRemResult<i128> { return DivRemResult<i128>{ quot: euclidDivSigned(i128, _, v), rem: euclidRemSigned(i128, _, v) }; }
}
impl Euclid for f32 {
    pub fn div_euclid(v: f32): f32 { return euclidDivFloat(f32, _, v); }
    pub fn rem_euclid(v: f32): f32 { return euclidRemFloat(f32, _, v); }
    pub fn div_rem_euclid(v: f32): DivRemResult<f32> { return DivRemResult<f32>{ quot: euclidDivFloat(f32, _, v), rem: euclidRemFloat(f32, _, v) }; }
}
impl Euclid for f64 {
    pub fn div_euclid(v: f64): f64 { return euclidDivFloat(f64, _, v); }
    pub fn rem_euclid(v: f64): f64 { return euclidRemFloat(f64, _, v); }
    pub fn div_rem_euclid(v: f64): DivRemResult<f64> { return DivRemResult<f64>{ quot: euclidDivFloat(f64, _, v), rem: euclidRemFloat(f64, _, v) }; }
}

impl CheckedEuclid for u8 {
    pub fn checked_div_euclid(v: u8): u8? { return checkedEuclidDivUnsigned(u8, _, v); }
    pub fn checked_rem_euclid(v: u8): u8? { return checkedEuclidRemUnsigned(u8, _, v); }
    pub fn checked_div_rem_euclid(v: u8): DivRemResult<u8>? { return checkedEuclidDivRemUnsigned(u8, _, v); }
}
impl CheckedEuclid for u16 {
    pub fn checked_div_euclid(v: u16): u16? { return checkedEuclidDivUnsigned(u16, _, v); }
    pub fn checked_rem_euclid(v: u16): u16? { return checkedEuclidRemUnsigned(u16, _, v); }
    pub fn checked_div_rem_euclid(v: u16): DivRemResult<u16>? { return checkedEuclidDivRemUnsigned(u16, _, v); }
}
impl CheckedEuclid for u32 {
    pub fn checked_div_euclid(v: u32): u32? { return checkedEuclidDivUnsigned(u32, _, v); }
    pub fn checked_rem_euclid(v: u32): u32? { return checkedEuclidRemUnsigned(u32, _, v); }
    pub fn checked_div_rem_euclid(v: u32): DivRemResult<u32>? { return checkedEuclidDivRemUnsigned(u32, _, v); }
}
impl CheckedEuclid for u64 {
    pub fn checked_div_euclid(v: u64): u64? { return checkedEuclidDivUnsigned(u64, _, v); }
    pub fn checked_rem_euclid(v: u64): u64? { return checkedEuclidRemUnsigned(u64, _, v); }
    pub fn checked_div_rem_euclid(v: u64): DivRemResult<u64>? { return checkedEuclidDivRemUnsigned(u64, _, v); }
}
impl CheckedEuclid for usize {
    pub fn checked_div_euclid(v: usize): usize? { return checkedEuclidDivUnsigned(usize, _, v); }
    pub fn checked_rem_euclid(v: usize): usize? { return checkedEuclidRemUnsigned(usize, _, v); }
    pub fn checked_div_rem_euclid(v: usize): DivRemResult<usize>? { return checkedEuclidDivRemUnsigned(usize, _, v); }
}
@cfg(FEATURE_I128)
impl CheckedEuclid for u128 {
    pub fn checked_div_euclid(v: u128): u128? { return checkedEuclidDivUnsigned(u128, _, v); }
    pub fn checked_rem_euclid(v: u128): u128? { return checkedEuclidRemUnsigned(u128, _, v); }
    pub fn checked_div_rem_euclid(v: u128): DivRemResult<u128>? { return checkedEuclidDivRemUnsigned(u128, _, v); }
}
impl CheckedEuclid for i8 {
    pub fn checked_div_euclid(v: i8): i8? { return checkedEuclidDivSigned(i8, _, v); }
    pub fn checked_rem_euclid(v: i8): i8? { return checkedEuclidRemSigned(i8, _, v); }
    pub fn checked_div_rem_euclid(v: i8): DivRemResult<i8>? { return checkedEuclidDivRemSigned(i8, _, v); }
}
impl CheckedEuclid for i16 {
    pub fn checked_div_euclid(v: i16): i16? { return checkedEuclidDivSigned(i16, _, v); }
    pub fn checked_rem_euclid(v: i16): i16? { return checkedEuclidRemSigned(i16, _, v); }
    pub fn checked_div_rem_euclid(v: i16): DivRemResult<i16>? { return checkedEuclidDivRemSigned(i16, _, v); }
}
impl CheckedEuclid for i32 {
    pub fn checked_div_euclid(v: i32): i32? { return checkedEuclidDivSigned(i32, _, v); }
    pub fn checked_rem_euclid(v: i32): i32? { return checkedEuclidRemSigned(i32, _, v); }
    pub fn checked_div_rem_euclid(v: i32): DivRemResult<i32>? { return checkedEuclidDivRemSigned(i32, _, v); }
}
impl CheckedEuclid for i64 {
    pub fn checked_div_euclid(v: i64): i64? { return checkedEuclidDivSigned(i64, _, v); }
    pub fn checked_rem_euclid(v: i64): i64? { return checkedEuclidRemSigned(i64, _, v); }
    pub fn checked_div_rem_euclid(v: i64): DivRemResult<i64>? { return checkedEuclidDivRemSigned(i64, _, v); }
}
impl CheckedEuclid for isize {
    pub fn checked_div_euclid(v: isize): isize? { return checkedEuclidDivSigned(isize, _, v); }
    pub fn checked_rem_euclid(v: isize): isize? { return checkedEuclidRemSigned(isize, _, v); }
    pub fn checked_div_rem_euclid(v: isize): DivRemResult<isize>? { return checkedEuclidDivRemSigned(isize, _, v); }
}
@cfg(FEATURE_I128)
impl CheckedEuclid for i128 {
    pub fn checked_div_euclid(v: i128): i128? { return checkedEuclidDivSigned(i128, _, v); }
    pub fn checked_rem_euclid(v: i128): i128? { return checkedEuclidRemSigned(i128, _, v); }
    pub fn checked_div_rem_euclid(v: i128): DivRemResult<i128>? { return checkedEuclidDivRemSigned(i128, _, v); }
}

// ============================================================================
// Endian Byte Serialization Traits (`NumBytes`, `ToBytes`, `FromBytes`)
// ============================================================================

/// Fixed-capacity byte buffer up to 16 bytes for zero-allocation `ToBytes`/`FromBytes`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteRepr {
    /// Raw byte storage (active prefix is `data[0..len]`).
    pub data: [16]u8,
    /// Number of valid bytes (`1`, `2`, `4`, `8`, or `16`).
    pub len: u8,

    /// Returns the active byte slice `data[0..len]`.
    pub fn asSlice(): []u8 {
        return _.data[0..(_.len as usize)];
    }
}

/// Marker trait for byte-array representations of numeric values (mirrors `num_traits::ops::bytes::NumBytes`).
pub trait NumBytes {
    /// Returns the byte length of this representation.
    fn byte_len(): usize;
}

impl NumBytes for ByteRepr {
    pub fn byte_len(): usize { return _.len as usize; }
}

/// Converts a number to its big-endian, little-endian, or native-endian byte representation.
pub trait ToBytes {
    /// Return the memory representation as bytes in big-endian byte order.
    fn to_be_bytes(): ByteRepr;
    /// Return the memory representation as bytes in little-endian byte order.
    fn to_le_bytes(): ByteRepr;
    /// Return the memory representation as bytes in native byte order.
    fn to_ne_bytes(): ByteRepr;
}

/// Creates a number from its big-endian, little-endian, or native-endian byte representation.
pub trait FromBytes {
    /// Create a number from its big-endian byte representation.
    static fn from_be_bytes(bytes: ByteRepr): Self;
    /// Create a number from its little-endian byte representation.
    static fn from_le_bytes(bytes: ByteRepr): Self;
    /// Create a number from its native-endian byte representation.
    static fn from_ne_bytes(bytes: ByteRepr): Self;
}

/// Ported from Rust `macro_rules! int_to_from_bytes_impl!` & `float_to_from_bytes_impl!`.
pub fn toBeBytes(comptime T: type, val: T): ByteRepr {
    let n: usize = @sizeOf(T);
    let raw = std.mem.asBytes(&val);
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < n) {
        if (TARGET_ENDIAN_BIG) {
            out[i] = raw[i];
        } else {
            out[i] = raw[n - 1 - i];
        }
        i = i + 1;
    }
    return ByteRepr{ data: out, len: n as u8 };
}

/// Little-endian byte serialization helper ported from `int_to_from_bytes_impl!`.
pub fn toLeBytes(comptime T: type, val: T): ByteRepr {
    let n: usize = @sizeOf(T);
    let raw = std.mem.asBytes(&val);
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < n) {
        if (TARGET_ENDIAN_BIG) {
            out[i] = raw[n - 1 - i];
        } else {
            out[i] = raw[i];
        }
        i = i + 1;
    }
    return ByteRepr{ data: out, len: n as u8 };
}

/// Native-endian byte serialization helper ported from `int_to_from_bytes_impl!`.
pub fn toNeBytes(comptime T: type, val: T): ByteRepr {
    if (TARGET_ENDIAN_BIG) { return toBeBytes(T, val); }
    return toLeBytes(T, val);
}

/// Big-endian byte deserialization helper ported from `int_to_from_bytes_impl!`.
pub fn fromBeBytes(comptime T: type, bytes: ByteRepr): T {
    let n: usize = @sizeOf(T);
    let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < n) {
        if (TARGET_ENDIAN_BIG) {
            buf[i] = bytes.data[i];
        } else {
            buf[n - 1 - i] = bytes.data[i];
        }
        i = i + 1;
    }
    return std.mem.bytesToValue(T, buf[0..n]);
}

/// Little-endian byte deserialization helper ported from `int_to_from_bytes_impl!`.
pub fn fromLeBytes(comptime T: type, bytes: ByteRepr): T {
    let n: usize = @sizeOf(T);
    let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < n) {
        if (TARGET_ENDIAN_BIG) {
            buf[n - 1 - i] = bytes.data[i];
        } else {
            buf[i] = bytes.data[i];
        }
        i = i + 1;
    }
    return std.mem.bytesToValue(T, buf[0..n]);
}

/// Native-endian byte deserialization helper ported from `int_to_from_bytes_impl!`.
pub fn fromNeBytes(comptime T: type, bytes: ByteRepr): T {
    if (TARGET_ENDIAN_BIG) { return fromBeBytes(T, bytes); }
    return fromLeBytes(T, bytes);
}

impl ToBytes for u8 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(u8, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(u8, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(u8, _); }
}
impl FromBytes for u8 {
    pub static fn from_be_bytes(bytes: ByteRepr): u8 { return fromBeBytes(u8, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): u8 { return fromLeBytes(u8, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): u8 { return fromNeBytes(u8, bytes); }
}

impl ToBytes for u16 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(u16, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(u16, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(u16, _); }
}
impl FromBytes for u16 {
    pub static fn from_be_bytes(bytes: ByteRepr): u16 { return fromBeBytes(u16, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): u16 { return fromLeBytes(u16, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): u16 { return fromNeBytes(u16, bytes); }
}

impl ToBytes for u32 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(u32, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(u32, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(u32, _); }
}
impl FromBytes for u32 {
    pub static fn from_be_bytes(bytes: ByteRepr): u32 { return fromBeBytes(u32, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): u32 { return fromLeBytes(u32, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): u32 { return fromNeBytes(u32, bytes); }
}

impl ToBytes for u64 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(u64, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(u64, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(u64, _); }
}
impl FromBytes for u64 {
    pub static fn from_be_bytes(bytes: ByteRepr): u64 { return fromBeBytes(u64, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): u64 { return fromLeBytes(u64, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): u64 { return fromNeBytes(u64, bytes); }
}

@cfg(FEATURE_I128)
impl ToBytes for u128 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(u128, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(u128, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(u128, _); }
}
@cfg(FEATURE_I128)
impl FromBytes for u128 {
    pub static fn from_be_bytes(bytes: ByteRepr): u128 { return fromBeBytes(u128, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): u128 { return fromLeBytes(u128, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): u128 { return fromNeBytes(u128, bytes); }
}

impl ToBytes for usize {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(usize, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(usize, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(usize, _); }
}
impl FromBytes for usize {
    pub static fn from_be_bytes(bytes: ByteRepr): usize { return fromBeBytes(usize, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): usize { return fromLeBytes(usize, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): usize { return fromNeBytes(usize, bytes); }
}

impl ToBytes for i8 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(i8, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(i8, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(i8, _); }
}
impl FromBytes for i8 {
    pub static fn from_be_bytes(bytes: ByteRepr): i8 { return fromBeBytes(i8, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): i8 { return fromLeBytes(i8, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): i8 { return fromNeBytes(i8, bytes); }
}

impl ToBytes for i16 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(i16, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(i16, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(i16, _); }
}
impl FromBytes for i16 {
    pub static fn from_be_bytes(bytes: ByteRepr): i16 { return fromBeBytes(i16, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): i16 { return fromLeBytes(i16, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): i16 { return fromNeBytes(i16, bytes); }
}

impl ToBytes for i32 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(i32, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(i32, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(i32, _); }
}
impl FromBytes for i32 {
    pub static fn from_be_bytes(bytes: ByteRepr): i32 { return fromBeBytes(i32, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): i32 { return fromLeBytes(i32, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): i32 { return fromNeBytes(i32, bytes); }
}

impl ToBytes for i64 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(i64, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(i64, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(i64, _); }
}
impl FromBytes for i64 {
    pub static fn from_be_bytes(bytes: ByteRepr): i64 { return fromBeBytes(i64, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): i64 { return fromLeBytes(i64, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): i64 { return fromNeBytes(i64, bytes); }
}

@cfg(FEATURE_I128)
impl ToBytes for i128 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(i128, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(i128, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(i128, _); }
}
@cfg(FEATURE_I128)
impl FromBytes for i128 {
    pub static fn from_be_bytes(bytes: ByteRepr): i128 { return fromBeBytes(i128, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): i128 { return fromLeBytes(i128, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): i128 { return fromNeBytes(i128, bytes); }
}

impl ToBytes for isize {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(isize, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(isize, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(isize, _); }
}
impl FromBytes for isize {
    pub static fn from_be_bytes(bytes: ByteRepr): isize { return fromBeBytes(isize, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): isize { return fromLeBytes(isize, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): isize { return fromNeBytes(isize, bytes); }
}

impl ToBytes for f32 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(f32, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(f32, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(f32, _); }
}
impl FromBytes for f32 {
    pub static fn from_be_bytes(bytes: ByteRepr): f32 { return fromBeBytes(f32, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): f32 { return fromLeBytes(f32, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): f32 { return fromNeBytes(f32, bytes); }
}

impl ToBytes for f64 {
    pub fn to_be_bytes(): ByteRepr { return toBeBytes(f64, _); }
    pub fn to_le_bytes(): ByteRepr { return toLeBytes(f64, _); }
    pub fn to_ne_bytes(): ByteRepr { return toNeBytes(f64, _); }
}
impl FromBytes for f64 {
    pub static fn from_be_bytes(bytes: ByteRepr): f64 { return fromBeBytes(f64, bytes); }
    pub static fn from_le_bytes(bytes: ByteRepr): f64 { return fromLeBytes(f64, bytes); }
    pub static fn from_ne_bytes(bytes: ByteRepr): f64 { return fromNeBytes(f64, bytes); }
}

// ============================================================================
// Multiplicative Inverse (`Inv`) & Fused Multiply-Add (`MulAdd`, `MulAddAssign`)
// ============================================================================

/// Unary operator for retrieving the multiplicative inverse (reciprocal) of a value.
pub trait Inv {
    /// Returns the multiplicative inverse `1 / self`.
    fn inv(): Self;
}

impl Inv for f32 {
    pub fn inv(): f32 { return 1.0 / _; }
}

impl Inv for f64 {
    pub fn inv(): f64 { return 1.0 / _; }
}

/// Fused multiply-add: computes `(self * a) + b` with a single rounding error for floats.
pub trait MulAdd {
    /// Performs the fused multiply-add operation `(self * a) + b`.
    fn mul_add(a: Self, b: Self): Self;
}

/// In-place fused multiply-add assignment: `self = (self * a) + b`.
pub trait MulAddAssign {
    /// Computes `(self * a) + b` for assignment targets.
    fn mul_add_assign_val(a: Self, b: Self): Self;
}

/// Ported from Rust `macro_rules! mul_add_impl!` & `mul_add_assign_impl!`.
pub fn mulAddInt(comptime T: type, x: T, a: T, b: T): T {
    return (x * a) + b;
}

@cfg(FEATURE_STD)
impl MulAdd for f32 { pub fn mul_add(a: f32, b: f32): f32 { return @mulAdd(f32, _, a, b); } }
@cfg(FEATURE_STD)
impl MulAdd for f64 { pub fn mul_add(a: f64, b: f64): f64 { return @mulAdd(f64, _, a, b); } }
impl MulAdd for isize { pub fn mul_add(a: isize, b: isize): isize { return mulAddInt(isize, _, a, b); } }
impl MulAdd for i8 { pub fn mul_add(a: i8, b: i8): i8 { return mulAddInt(i8, _, a, b); } }
impl MulAdd for i16 { pub fn mul_add(a: i16, b: i16): i16 { return mulAddInt(i16, _, a, b); } }
impl MulAdd for i32 { pub fn mul_add(a: i32, b: i32): i32 { return mulAddInt(i32, _, a, b); } }
impl MulAdd for i64 { pub fn mul_add(a: i64, b: i64): i64 { return mulAddInt(i64, _, a, b); } }
@cfg(FEATURE_I128)
impl MulAdd for i128 { pub fn mul_add(a: i128, b: i128): i128 { return mulAddInt(i128, _, a, b); } }
impl MulAdd for usize { pub fn mul_add(a: usize, b: usize): usize { return mulAddInt(usize, _, a, b); } }
impl MulAdd for u8 { pub fn mul_add(a: u8, b: u8): u8 { return mulAddInt(u8, _, a, b); } }
impl MulAdd for u16 { pub fn mul_add(a: u16, b: u16): u16 { return mulAddInt(u16, _, a, b); } }
impl MulAdd for u32 { pub fn mul_add(a: u32, b: u32): u32 { return mulAddInt(u32, _, a, b); } }
impl MulAdd for u64 { pub fn mul_add(a: u64, b: u64): u64 { return mulAddInt(u64, _, a, b); } }
@cfg(FEATURE_I128)
impl MulAdd for u128 { pub fn mul_add(a: u128, b: u128): u128 { return mulAddInt(u128, _, a, b); } }

@cfg(FEATURE_STD)
impl MulAddAssign for f32 { pub fn mul_add_assign_val(a: f32, b: f32): f32 { return @mulAdd(f32, _, a, b); } }
@cfg(FEATURE_STD)
impl MulAddAssign for f64 { pub fn mul_add_assign_val(a: f64, b: f64): f64 { return @mulAdd(f64, _, a, b); } }
impl MulAddAssign for isize { pub fn mul_add_assign_val(a: isize, b: isize): isize { return mulAddInt(isize, _, a, b); } }
impl MulAddAssign for i8 { pub fn mul_add_assign_val(a: i8, b: i8): i8 { return mulAddInt(i8, _, a, b); } }
impl MulAddAssign for i16 { pub fn mul_add_assign_val(a: i16, b: i16): i16 { return mulAddInt(i16, _, a, b); } }
impl MulAddAssign for i32 { pub fn mul_add_assign_val(a: i32, b: i32): i32 { return mulAddInt(i32, _, a, b); } }
impl MulAddAssign for i64 { pub fn mul_add_assign_val(a: i64, b: i64): i64 { return mulAddInt(i64, _, a, b); } }
@cfg(FEATURE_I128)
impl MulAddAssign for i128 { pub fn mul_add_assign_val(a: i128, b: i128): i128 { return mulAddInt(i128, _, a, b); } }
impl MulAddAssign for usize { pub fn mul_add_assign_val(a: usize, b: usize): usize { return mulAddInt(usize, _, a, b); } }
impl MulAddAssign for u8 { pub fn mul_add_assign_val(a: u8, b: u8): u8 { return mulAddInt(u8, _, a, b); } }
impl MulAddAssign for u16 { pub fn mul_add_assign_val(a: u16, b: u16): u16 { return mulAddInt(u16, _, a, b); } }
impl MulAddAssign for u32 { pub fn mul_add_assign_val(a: u32, b: u32): u32 { return mulAddInt(u32, _, a, b); } }
impl MulAddAssign for u64 { pub fn mul_add_assign_val(a: u64, b: u64): u64 { return mulAddInt(u64, _, a, b); } }
@cfg(FEATURE_I128)
impl MulAddAssign for u128 { pub fn mul_add_assign_val(a: u128, b: u128): u128 { return mulAddInt(u128, _, a, b); } }

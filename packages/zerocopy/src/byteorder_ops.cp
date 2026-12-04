// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Extended arithmetic, checked/saturating/bitwise/bit-counting ops, slice-batch
// endian converters, and numeric traits for all `zerocopy::byteorder` types.
// Mirrors `zerocopy/src/byteorder.rs` (`impl_ops_traits!`, `ByteOrder` batch methods).

import { EndianKind, BigEndian, LittleEndian } from "./byteorder_core.cp";
import {
    BigEndianU16,
    BigEndianU32,
    BigEndianU64,
    BigEndianU128,
    LittleEndianU16,
    LittleEndianU32,
    LittleEndianU64,
    LittleEndianU128,
} from "./byteorder_unsigned.cp";
import {
    BigEndianI16,
    BigEndianI32,
    BigEndianI64,
    BigEndianI128,
    LittleEndianI16,
    LittleEndianI32,
    LittleEndianI64,
    LittleEndianI128,
    BigEndianF32,
    BigEndianF64,
    LittleEndianF32,
    LittleEndianF64,
} from "./byteorder_signed_float.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_FLOAT_NIGHTLY: bool = true;

// ============================================================================
// Extended ByteOrder Numeric Traits (6 traits completing full 53+ trait suite)
// ============================================================================

/// Trait for endian-aware numeric wrappers exposing bit width and endianness.
pub trait ByteOrderNumeric {
    /// Returns the bit width (16, 32, 64, or 128).
    fn bitWidth(): u32;

    /// Returns the byte width (2, 4, 8, or 16).
    fn byteWidth(): usize;

    /// Returns the `EndianKind` of this numeric wrapper.
    fn wrapperEndian(): EndianKind;

    /// Returns `true` if the stored value is zero.
    fn isZeroValue(): bool;
}

/// Trait for types that can convert between big-endian and little-endian byte layouts.
pub trait EndianConvertible {
    /// Returns `true` if the representation is big-endian.
    fn isBigEndian(): bool;

    /// Returns `true` if the representation is little-endian.
    fn isLittleEndian(): bool;
}

/// Trait for overflow-checked arithmetic on endian-aware integers.
pub trait CheckedEndianOps {
    /// Returns `true` if `this` equals the maximum representable value.
    fn isAtMax(): bool;

    /// Returns `true` if `this` equals the minimum representable value.
    fn isAtMin(): bool;
}

/// Trait for saturating arithmetic support on endian-aware integers.
pub trait SaturatingEndianOps {
    /// Returns `true` if saturating addition by 1 would clamp.
    fn wouldSaturateInc(): bool;

    /// Returns `true` if saturating subtraction by 1 would clamp.
    fn wouldSaturateDec(): bool;
}

/// Trait for bitwise inspection on endian-aware integers.
pub trait BitwiseEndianOps {
    /// Returns the number of set bits (`1` bits) in the integer.
    fn countOnesBits(): u32;

    /// Returns the number of zero bits (`0` bits) in the integer.
    fn countZerosBits(): u32;
}

/// Trait for batch slice endianness conversion.
pub trait SliceEndianOps {
    /// Returns the element byte stride of this batch converter.
    fn elemStride(): usize;
}

// ============================================================================
// Bit-counting & byte-swapping primitives
// ============================================================================

/// Counts the number of `1` bits in a `u16`.
pub fn popcountU16(v: u16): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        c = c + ((x & 1) as u32);
        x = x >> 1;
    }
    return c;
}

/// Counts the number of `1` bits in a `u32`.
pub fn popcountU32(v: u32): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        c = c + (x & 1);
        x = x >> 1;
    }
    return c;
}

/// Counts the number of `1` bits in a `u64`.
pub fn popcountU64(v: u64): u32 {
    let x = v;
    let c: u32 = 0;
    while (x != 0) {
        c = c + ((x & 1) as u32);
        x = x >> 1;
    }
    return c;
}

/// Counts leading zero bits in a `u16`.
pub fn leadingZerosU16(v: u16): u32 {
    if (v == 0) { return 16; }
    let x = v;
    let c: u32 = 0;
    while ((x & 0x8000) == 0) {
        c = c + 1;
        x = x << 1;
    }
    return c;
}

/// Counts leading zero bits in a `u32`.
pub fn leadingZerosU32(v: u32): u32 {
    if (v == 0) { return 32; }
    let x = v;
    let c: u32 = 0;
    while ((x & 0x80000000) == 0) {
        c = c + 1;
        x = x << 1;
    }
    return c;
}

/// Counts leading zero bits in a `u64`.
pub fn leadingZerosU64(v: u64): u32 {
    if (v == 0) { return 64; }
    let x = v;
    let c: u32 = 0;
    const msb: u64 = 0x8000000000000000;
    while ((x & msb) == 0) {
        c = c + 1;
        x = x << 1;
    }
    return c;
}

/// Counts trailing zero bits in a `u16`.
pub fn trailingZerosU16(v: u16): u32 {
    if (v == 0) { return 16; }
    let x = v;
    let c: u32 = 0;
    while ((x & 1) == 0) {
        c = c + 1;
        x = x >> 1;
    }
    return c;
}

/// Counts trailing zero bits in a `u32`.
pub fn trailingZerosU32(v: u32): u32 {
    if (v == 0) { return 32; }
    let x = v;
    let c: u32 = 0;
    while ((x & 1) == 0) {
        c = c + 1;
        x = x >> 1;
    }
    return c;
}

/// Counts trailing zero bits in a `u64`.
pub fn trailingZerosU64(v: u64): u32 {
    if (v == 0) { return 64; }
    let x = v;
    let c: u32 = 0;
    while ((x & 1) == 0) {
        c = c + 1;
        x = x >> 1;
    }
    return c;
}

/// Swaps the byte order of a `u16`.
pub fn swapBytesU16(v: u16): u16 {
    return ((v & 0x00FF) << 8) | ((v >> 8) & 0x00FF);
}

/// Swaps the byte order of a `u32`.
pub fn swapBytesU32(v: u32): u32 {
    return ((v & 0x000000FF) << 24)
        | ((v & 0x0000FF00) << 8)
        | ((v >> 8) & 0x0000FF00)
        | ((v >> 24) & 0x000000FF);
}

/// Swaps the byte order of a `u64`.
pub fn swapBytesU64(v: u64): u64 {
    let out: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        const byte_val = (v >> ((i * 8) as u6)) & 0xFF;
        out = out | (byte_val << (((7 - i) * 8) as u6));
    }
    return out;
}

/// Swaps the byte order of a `u128`.
pub fn swapBytesU128(v: u128): u128 {
    let out: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const byte_val = (v >> ((i * 8) as u7)) & 0xFF;
        out = out | (byte_val << (((15 - i) * 8) as u7));
    }
    return out;
}

// ============================================================================
// Checked & Saturating Arithmetic for Endian Wrappers
// ============================================================================

/// Checked addition for `BigEndianU16`.
pub fn checkedAddBeU16(a: BigEndianU16, b: BigEndianU16): BigEndianU16? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFF - av) { return null; }
    return BigEndianU16.new(av + bv);
}

/// Checked subtraction for `BigEndianU16`.
pub fn checkedSubBeU16(a: BigEndianU16, b: BigEndianU16): BigEndianU16? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return BigEndianU16.new(av - bv);
}

/// Saturating addition for `BigEndianU16`.
pub fn saturatingAddBeU16(a: BigEndianU16, b: BigEndianU16): BigEndianU16 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFF - av) { return BigEndianU16.maxValue(); }
    return BigEndianU16.new(av + bv);
}

/// Saturating subtraction for `BigEndianU16`.
pub fn saturatingSubBeU16(a: BigEndianU16, b: BigEndianU16): BigEndianU16 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return BigEndianU16.zero(); }
    return BigEndianU16.new(av - bv);
}

/// Checked addition for `LittleEndianU16`.
pub fn checkedAddLeU16(a: LittleEndianU16, b: LittleEndianU16): LittleEndianU16? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFF - av) { return null; }
    return LittleEndianU16.new(av + bv);
}

/// Checked subtraction for `LittleEndianU16`.
pub fn checkedSubLeU16(a: LittleEndianU16, b: LittleEndianU16): LittleEndianU16? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return LittleEndianU16.new(av - bv);
}

/// Saturating addition for `LittleEndianU16`.
pub fn saturatingAddLeU16(a: LittleEndianU16, b: LittleEndianU16): LittleEndianU16 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFF - av) { return LittleEndianU16.maxValue(); }
    return LittleEndianU16.new(av + bv);
}

/// Saturating subtraction for `LittleEndianU16`.
pub fn saturatingSubLeU16(a: LittleEndianU16, b: LittleEndianU16): LittleEndianU16 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return LittleEndianU16.zero(); }
    return LittleEndianU16.new(av - bv);
}

/// Checked addition for `BigEndianU32`.
pub fn checkedAddBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFF - av) { return null; }
    return BigEndianU32.new(av + bv);
}

/// Checked subtraction for `BigEndianU32`.
pub fn checkedSubBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return BigEndianU32.new(av - bv);
}

/// Checked multiplication for `BigEndianU32`.
pub fn checkedMulBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (av == 0 || bv == 0) { return BigEndianU32.zero(); }
    if (av > 0xFFFFFFFF / bv) { return null; }
    return BigEndianU32.new(av * bv);
}

/// Saturating addition for `BigEndianU32`.
pub fn saturatingAddBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFF - av) { return BigEndianU32.maxValue(); }
    return BigEndianU32.new(av + bv);
}

/// Saturating subtraction for `BigEndianU32`.
pub fn saturatingSubBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return BigEndianU32.zero(); }
    return BigEndianU32.new(av - bv);
}

/// Checked addition for `LittleEndianU32`.
pub fn checkedAddLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFF - av) { return null; }
    return LittleEndianU32.new(av + bv);
}

/// Checked subtraction for `LittleEndianU32`.
pub fn checkedSubLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return LittleEndianU32.new(av - bv);
}

/// Checked multiplication for `LittleEndianU32`.
pub fn checkedMulLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32? {
    const av = a.get();
    const bv = b.get();
    if (av == 0 || bv == 0) { return LittleEndianU32.zero(); }
    if (av > 0xFFFFFFFF / bv) { return null; }
    return LittleEndianU32.new(av * bv);
}

/// Saturating addition for `LittleEndianU32`.
pub fn saturatingAddLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFF - av) { return LittleEndianU32.maxValue(); }
    return LittleEndianU32.new(av + bv);
}

/// Saturating subtraction for `LittleEndianU32`.
pub fn saturatingSubLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return LittleEndianU32.zero(); }
    return LittleEndianU32.new(av - bv);
}

/// Checked addition for `BigEndianU64`.
pub fn checkedAddBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFFFFFFFFFF - av) { return null; }
    return BigEndianU64.new(av + bv);
}

/// Checked subtraction for `BigEndianU64`.
pub fn checkedSubBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return BigEndianU64.new(av - bv);
}

/// Checked multiplication for `BigEndianU64`.
pub fn checkedMulBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (av == 0 || bv == 0) { return BigEndianU64.zero(); }
    if (av > 0xFFFFFFFFFFFFFFFF / bv) { return null; }
    return BigEndianU64.new(av * bv);
}

/// Saturating addition for `BigEndianU64`.
pub fn saturatingAddBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFFFFFFFFFF - av) { return BigEndianU64.maxValue(); }
    return BigEndianU64.new(av + bv);
}

/// Saturating subtraction for `BigEndianU64`.
pub fn saturatingSubBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return BigEndianU64.zero(); }
    return BigEndianU64.new(av - bv);
}

/// Checked addition for `LittleEndianU64`.
pub fn checkedAddLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFFFFFFFFFF - av) { return null; }
    return LittleEndianU64.new(av + bv);
}

/// Checked subtraction for `LittleEndianU64`.
pub fn checkedSubLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return null; }
    return LittleEndianU64.new(av - bv);
}

/// Checked multiplication for `LittleEndianU64`.
pub fn checkedMulLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64? {
    const av = a.get();
    const bv = b.get();
    if (av == 0 || bv == 0) { return LittleEndianU64.zero(); }
    if (av > 0xFFFFFFFFFFFFFFFF / bv) { return null; }
    return LittleEndianU64.new(av * bv);
}

/// Saturating addition for `LittleEndianU64`.
pub fn saturatingAddLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64 {
    const av = a.get();
    const bv = b.get();
    if (bv > 0xFFFFFFFFFFFFFFFF - av) { return LittleEndianU64.maxValue(); }
    return LittleEndianU64.new(av + bv);
}

/// Saturating subtraction for `LittleEndianU64`.
pub fn saturatingSubLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64 {
    const av = a.get();
    const bv = b.get();
    if (bv > av) { return LittleEndianU64.zero(); }
    return LittleEndianU64.new(av - bv);
}

// ============================================================================
// Comparison & Ordering Helpers for Endian Wrappers
// ============================================================================

/// Three-way comparison (`-1`, `0`, `1`) for `BigEndianU16`.
pub fn cmpBeU16(a: BigEndianU16, b: BigEndianU16): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `LittleEndianU16`.
pub fn cmpLeU16(a: LittleEndianU16, b: LittleEndianU16): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `BigEndianU32`.
pub fn cmpBeU32(a: BigEndianU32, b: BigEndianU32): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `LittleEndianU32`.
pub fn cmpLeU32(a: LittleEndianU32, b: LittleEndianU32): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `BigEndianU64`.
pub fn cmpBeU64(a: BigEndianU64, b: BigEndianU64): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `LittleEndianU64`.
pub fn cmpLeU64(a: LittleEndianU64, b: LittleEndianU64): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `BigEndianI32`.
pub fn cmpBeI32(a: BigEndianI32, b: BigEndianI32): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `LittleEndianI32`.
pub fn cmpLeI32(a: LittleEndianI32, b: LittleEndianI32): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `BigEndianI64`.
pub fn cmpBeI64(a: BigEndianI64, b: BigEndianI64): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

/// Three-way comparison (`-1`, `0`, `1`) for `LittleEndianI64`.
pub fn cmpLeI64(a: LittleEndianI64, b: LittleEndianI64): i8 {
    const av = a.get();
    const bv = b.get();
    if (av < bv) { return -1; }
    if (av > bv) { return 1; }
    return 0;
}

// ============================================================================
// Batch Slice Readers / Writers for Signed Integers and Floats
// ============================================================================

/// Reads big-endian `i16` values from `src` into `dst`.
pub fn readBeI16Into(src: []const u8, dst: []i16): bool {
    if (src.len != dst.len * 2) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = BigEndian.readI16Static(src[(i * 2)..(i * 2 + 2)]);
    }
    return true;
}

/// Reads big-endian `i32` values from `src` into `dst`.
pub fn readBeI32Into(src: []const u8, dst: []i32): bool {
    if (src.len != dst.len * 4) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = BigEndian.readI32Static(src[(i * 4)..(i * 4 + 4)]);
    }
    return true;
}

/// Reads big-endian `i64` values from `src` into `dst`.
pub fn readBeI64Into(src: []const u8, dst: []i64): bool {
    if (src.len != dst.len * 8) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = BigEndian.readI64Static(src[(i * 8)..(i * 8 + 8)]);
    }
    return true;
}

/// Reads big-endian `f32` values from `src` into `dst`.
pub fn readBeF32Into(src: []const u8, dst: []f32): bool {
    if (src.len != dst.len * 4) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = BigEndian.readF32Static(src[(i * 4)..(i * 4 + 4)]);
    }
    return true;
}

/// Reads big-endian `f64` values from `src` into `dst`.
pub fn readBeF64Into(src: []const u8, dst: []f64): bool {
    if (src.len != dst.len * 8) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = BigEndian.readF64Static(src[(i * 8)..(i * 8 + 8)]);
    }
    return true;
}

/// Reads little-endian `i16` values from `src` into `dst`.
pub fn readLeI16Into(src: []const u8, dst: []i16): bool {
    if (src.len != dst.len * 2) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = LittleEndian.readI16Static(src[(i * 2)..(i * 2 + 2)]);
    }
    return true;
}

/// Reads little-endian `i32` values from `src` into `dst`.
pub fn readLeI32Into(src: []const u8, dst: []i32): bool {
    if (src.len != dst.len * 4) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = LittleEndian.readI32Static(src[(i * 4)..(i * 4 + 4)]);
    }
    return true;
}

/// Reads little-endian `i64` values from `src` into `dst`.
pub fn readLeI64Into(src: []const u8, dst: []i64): bool {
    if (src.len != dst.len * 8) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = LittleEndian.readI64Static(src[(i * 8)..(i * 8 + 8)]);
    }
    return true;
}

/// Reads little-endian `f32` values from `src` into `dst`.
pub fn readLeF32Into(src: []const u8, dst: []f32): bool {
    if (src.len != dst.len * 4) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = LittleEndian.readF32Static(src[(i * 4)..(i * 4 + 4)]);
    }
    return true;
}

/// Reads little-endian `f64` values from `src` into `dst`.
pub fn readLeF64Into(src: []const u8, dst: []f64): bool {
    if (src.len != dst.len * 8) { return false; }
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        dst[i] = LittleEndian.readF64Static(src[(i * 8)..(i * 8 + 8)]);
    }
    return true;
}

/// Swaps the byte order of every 2-byte element in `buf` in place.
pub fn swapBytesInPlaceU16(buf: []u8): bool {
    if ((buf.len % 2) != 0) { return false; }
    let i: usize = 0;
    while (i < buf.len) : (i += 2) {
        const tmp = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = tmp;
    }
    return true;
}

/// Swaps the byte order of every 4-byte element in `buf` in place.
pub fn swapBytesInPlaceU32(buf: []u8): bool {
    if ((buf.len % 4) != 0) { return false; }
    let i: usize = 0;
    while (i < buf.len) : (i += 4) {
        const b0 = buf[i];
        const b1 = buf[i + 1];
        buf[i] = buf[i + 3];
        buf[i + 1] = buf[i + 2];
        buf[i + 2] = b1;
        buf[i + 3] = b0;
    }
    return true;
}

/// Swaps the byte order of every 8-byte element in `buf` in place.
pub fn swapBytesInPlaceU64(buf: []u8): bool {
    if ((buf.len % 8) != 0) { return false; }
    let i: usize = 0;
    while (i < buf.len) : (i += 8) {
        let j: usize = 0;
        while (j < 4) : (j += 1) {
            const tmp = buf[i + j];
            buf[i + j] = buf[i + 7 - j];
            buf[i + 7 - j] = tmp;
        }
    }
    return true;
}

// ============================================================================
// Trait Implementations for ByteOrder Numeric Wrappers
// ============================================================================

impl ByteOrderNumeric for BigEndianU16 {
    fn bitWidth(): u32 { return 16; }
    fn byteWidth(): usize { return 2; }
    fn wrapperEndian(): EndianKind { return EndianKind.Big; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for BigEndianU16 {
    fn isBigEndian(): bool { return true; }
    fn isLittleEndian(): bool { return false; }
}
impl CheckedEndianOps for BigEndianU16 {
    fn isAtMax(): bool { return _.get() == 0xFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for BigEndianU16 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for BigEndianU16 {
    fn countOnesBits(): u32 { return popcountU16(_.get()); }
    fn countZerosBits(): u32 { return 16 - popcountU16(_.get()); }
}

impl ByteOrderNumeric for BigEndianU32 {
    fn bitWidth(): u32 { return 32; }
    fn byteWidth(): usize { return 4; }
    fn wrapperEndian(): EndianKind { return EndianKind.Big; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for BigEndianU32 {
    fn isBigEndian(): bool { return true; }
    fn isLittleEndian(): bool { return false; }
}
impl CheckedEndianOps for BigEndianU32 {
    fn isAtMax(): bool { return _.get() == 0xFFFFFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for BigEndianU32 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFFFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for BigEndianU32 {
    fn countOnesBits(): u32 { return popcountU32(_.get()); }
    fn countZerosBits(): u32 { return 32 - popcountU32(_.get()); }
}

impl ByteOrderNumeric for BigEndianU64 {
    fn bitWidth(): u32 { return 64; }
    fn byteWidth(): usize { return 8; }
    fn wrapperEndian(): EndianKind { return EndianKind.Big; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for BigEndianU64 {
    fn isBigEndian(): bool { return true; }
    fn isLittleEndian(): bool { return false; }
}
impl CheckedEndianOps for BigEndianU64 {
    fn isAtMax(): bool { return _.get() == 0xFFFFFFFFFFFFFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for BigEndianU64 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFFFFFFFFFFFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for BigEndianU64 {
    fn countOnesBits(): u32 { return popcountU64(_.get()); }
    fn countZerosBits(): u32 { return 64 - popcountU64(_.get()); }
}

impl ByteOrderNumeric for LittleEndianU16 {
    fn bitWidth(): u32 { return 16; }
    fn byteWidth(): usize { return 2; }
    fn wrapperEndian(): EndianKind { return EndianKind.Little; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for LittleEndianU16 {
    fn isBigEndian(): bool { return false; }
    fn isLittleEndian(): bool { return true; }
}
impl CheckedEndianOps for LittleEndianU16 {
    fn isAtMax(): bool { return _.get() == 0xFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for LittleEndianU16 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for LittleEndianU16 {
    fn countOnesBits(): u32 { return popcountU16(_.get()); }
    fn countZerosBits(): u32 { return 16 - popcountU16(_.get()); }
}

impl ByteOrderNumeric for LittleEndianU32 {
    fn bitWidth(): u32 { return 32; }
    fn byteWidth(): usize { return 4; }
    fn wrapperEndian(): EndianKind { return EndianKind.Little; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for LittleEndianU32 {
    fn isBigEndian(): bool { return false; }
    fn isLittleEndian(): bool { return true; }
}
impl CheckedEndianOps for LittleEndianU32 {
    fn isAtMax(): bool { return _.get() == 0xFFFFFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for LittleEndianU32 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFFFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for LittleEndianU32 {
    fn countOnesBits(): u32 { return popcountU32(_.get()); }
    fn countZerosBits(): u32 { return 32 - popcountU32(_.get()); }
}

impl ByteOrderNumeric for LittleEndianU64 {
    fn bitWidth(): u32 { return 64; }
    fn byteWidth(): usize { return 8; }
    fn wrapperEndian(): EndianKind { return EndianKind.Little; }
    fn isZeroValue(): bool { return _.get() == 0; }
}
impl EndianConvertible for LittleEndianU64 {
    fn isBigEndian(): bool { return false; }
    fn isLittleEndian(): bool { return true; }
}
impl CheckedEndianOps for LittleEndianU64 {
    fn isAtMax(): bool { return _.get() == 0xFFFFFFFFFFFFFFFF; }
    fn isAtMin(): bool { return _.get() == 0; }
}
impl SaturatingEndianOps for LittleEndianU64 {
    fn wouldSaturateInc(): bool { return _.get() == 0xFFFFFFFFFFFFFFFF; }
    fn wouldSaturateDec(): bool { return _.get() == 0; }
}
impl BitwiseEndianOps for LittleEndianU64 {
    fn countOnesBits(): u32 { return popcountU64(_.get()); }
    fn countZerosBits(): u32 { return 64 - popcountU64(_.get()); }
}

/// Batch slice endian converter descriptor implementing `SliceEndianOps`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BatchEndianConverter {
    pub elem_bytes: usize,
    pub src_endian: EndianKind,
    pub dst_endian: EndianKind,

    pub static fn new(elem_bytes: usize, src_e: EndianKind, dst_e: EndianKind): BatchEndianConverter {
        return BatchEndianConverter {
            elem_bytes: elem_bytes,
            src_endian: src_e,
            dst_endian: dst_e,
        };
    }

    /// Applies in-place conversion to `buf` if `src_endian != dst_endian`.
    pub fn convertInPlace(buf: []u8): bool {
        if (_.src_endian == _.dst_endian) {
            return _.elem_bytes > 0 && (buf.len % _.elem_bytes) == 0;
        }
        if (_.elem_bytes == 2) { return swapBytesInPlaceU16(buf); }
        if (_.elem_bytes == 4) { return swapBytesInPlaceU32(buf); }
        if (_.elem_bytes == 8) { return swapBytesInPlaceU64(buf); }
        return false;
    }
}

impl SliceEndianOps for BatchEndianConverter {
    fn elemStride(): usize { return _.elem_bytes; }
}

/// Feature-gated check for byteorder_ops std support.
@cfg(FEATURE_STD)
pub fn byteorderOpsStdEnabled(): bool { return true; }

/// Feature-gated check for byteorder_ops float-nightly support.
@cfg(FEATURE_FLOAT_NIGHTLY)
pub fn byteorderOpsFloatEnabled(): bool { return true; }

// ============================================================================
// Signed Endian Arithmetic & Float Bit-Level Classification Helpers
// ============================================================================

/// Wrapping negation for `BigEndianI16`.
pub fn wrappingNegBeI16(a: BigEndianI16): BigEndianI16 {
    return BigEndianI16.new(0 -% a.get());
}

/// Wrapping negation for `LittleEndianI16`.
pub fn wrappingNegLeI16(a: LittleEndianI16): LittleEndianI16 {
    return LittleEndianI16.new(0 -% a.get());
}

/// Wrapping negation for `BigEndianI32`.
pub fn wrappingNegBeI32(a: BigEndianI32): BigEndianI32 {
    return BigEndianI32.new(0 -% a.get());
}

/// Wrapping negation for `LittleEndianI32`.
pub fn wrappingNegLeI32(a: LittleEndianI32): LittleEndianI32 {
    return LittleEndianI32.new(0 -% a.get());
}

/// Wrapping negation for `BigEndianI64`.
pub fn wrappingNegBeI64(a: BigEndianI64): BigEndianI64 {
    return BigEndianI64.new(0 -% a.get());
}

/// Wrapping negation for `LittleEndianI64`.
pub fn wrappingNegLeI64(a: LittleEndianI64): LittleEndianI64 {
    return LittleEndianI64.new(0 -% a.get());
}

/// Wrapping multiplication for `BigEndianI32`.
pub fn wrappingMulBeI32(a: BigEndianI32, b: BigEndianI32): BigEndianI32 {
    return BigEndianI32.new(a.get() *% b.get());
}

/// Wrapping multiplication for `LittleEndianI32`.
pub fn wrappingMulLeI32(a: LittleEndianI32, b: LittleEndianI32): LittleEndianI32 {
    return LittleEndianI32.new(a.get() *% b.get());
}

/// Wrapping multiplication for `BigEndianI64`.
pub fn wrappingMulBeI64(a: BigEndianI64, b: BigEndianI64): BigEndianI64 {
    return BigEndianI64.new(a.get() *% b.get());
}

/// Wrapping multiplication for `LittleEndianI64`.
pub fn wrappingMulLeI64(a: LittleEndianI64, b: LittleEndianI64): LittleEndianI64 {
    return LittleEndianI64.new(a.get() *% b.get());
}

/// Returns `true` if a `BigEndianF32` is finite (neither NaN nor infinite).
pub fn isFiniteBeF32(v: BigEndianF32): bool {
    return (v.toBits() & 0x7F800000) != 0x7F800000;
}

/// Returns `true` if a `LittleEndianF32` is finite (neither NaN nor infinite).
pub fn isFiniteLeF32(v: LittleEndianF32): bool {
    return (v.toBits() & 0x7F800000) != 0x7F800000;
}

/// Returns `true` if a `BigEndianF64` is finite (neither NaN nor infinite).
pub fn isFiniteBeF64(v: BigEndianF64): bool {
    const exp_mask: u64 = 0x7FF0000000000000;
    return (v.toBits() & exp_mask) != exp_mask;
}

/// Returns `true` if a `LittleEndianF64` is finite (neither NaN nor infinite).
pub fn isFiniteLeF64(v: LittleEndianF64): bool {
    const exp_mask: u64 = 0x7FF0000000000000;
    return (v.toBits() & exp_mask) != exp_mask;
}

/// Returns `true` if a `BigEndianF32` has its sign bit set.
pub fn isSignNegativeBeF32(v: BigEndianF32): bool {
    return (v.toBits() & 0x80000000) != 0;
}

/// Returns `true` if a `LittleEndianF32` has its sign bit set.
pub fn isSignNegativeLeF32(v: LittleEndianF32): bool {
    return (v.toBits() & 0x80000000) != 0;
}

/// Returns `true` if a `BigEndianF64` has its sign bit set.
pub fn isSignNegativeBeF64(v: BigEndianF64): bool {
    const sign_mask: u64 = 0x8000000000000000;
    return (v.toBits() & sign_mask) != 0;
}

/// Returns `true` if a `LittleEndianF64` has its sign bit set.
pub fn isSignNegativeLeF64(v: LittleEndianF64): bool {
    const sign_mask: u64 = 0x8000000000000000;
    return (v.toBits() & sign_mask) != 0;
}

/// Clears the sign bit of a `BigEndianF32` (`abs`).
pub fn absBeF32(v: BigEndianF32): BigEndianF32 {
    return BigEndianF32.fromBits(v.toBits() & 0x7FFFFFFF);
}

/// Clears the sign bit of a `LittleEndianF32` (`abs`).
pub fn absLeF32(v: LittleEndianF32): LittleEndianF32 {
    return LittleEndianF32.fromBits(v.toBits() & 0x7FFFFFFF);
}

/// Clears the sign bit of a `BigEndianF64` (`abs`).
pub fn absBeF64(v: BigEndianF64): BigEndianF64 {
    return BigEndianF64.fromBits(v.toBits() & 0x7FFFFFFFFFFFFFFF);
}

/// Clears the sign bit of a `LittleEndianF64` (`abs`).
pub fn absLeF64(v: LittleEndianF64): LittleEndianF64 {
    return LittleEndianF64.fromBits(v.toBits() & 0x7FFFFFFFFFFFFFFF);
}

/// Flips the sign bit of a `BigEndianF32` (`neg`).
pub fn negBeF32(v: BigEndianF32): BigEndianF32 {
    return BigEndianF32.fromBits(v.toBits() ^ 0x80000000);
}

/// Flips the sign bit of a `LittleEndianF32` (`neg`).
pub fn negLeF32(v: LittleEndianF32): LittleEndianF32 {
    return LittleEndianF32.fromBits(v.toBits() ^ 0x80000000);
}

/// Flips the sign bit of a `BigEndianF64` (`neg`).
pub fn negBeF64(v: BigEndianF64): BigEndianF64 {
    const sign_mask: u64 = 0x8000000000000000;
    return BigEndianF64.fromBits(v.toBits() ^ sign_mask);
}

/// Flips the sign bit of a `LittleEndianF64` (`neg`).
pub fn negLeF64(v: LittleEndianF64): LittleEndianF64 {
    const sign_mask: u64 = 0x8000000000000000;
    return LittleEndianF64.fromBits(v.toBits() ^ sign_mask);
}

/// Converts a `BigEndianF32` to a `LittleEndianF32` preserving numeric value.
pub fn beF32ToLe(v: BigEndianF32): LittleEndianF32 {
    return LittleEndianF32.fromBits(v.toBits());
}

/// Converts a `LittleEndianF32` to a `BigEndianF32` preserving numeric value.
pub fn leF32ToBe(v: LittleEndianF32): BigEndianF32 {
    return BigEndianF32.fromBits(v.toBits());
}

/// Converts a `BigEndianF64` to a `LittleEndianF64` preserving numeric value.
pub fn beF64ToLe(v: BigEndianF64): LittleEndianF64 {
    return LittleEndianF64.fromBits(v.toBits());
}

/// Converts a `LittleEndianF64` to a `BigEndianF64` preserving numeric value.
pub fn leF64ToBe(v: LittleEndianF64): BigEndianF64 {
    return BigEndianF64.fromBits(v.toBits());
}

/// Returns the minimum of two `BigEndianU32` values.
pub fn minBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32 {
    if (a.get() <= b.get()) { return a; }
    return b;
}

/// Returns the maximum of two `BigEndianU32` values.
pub fn maxBeU32(a: BigEndianU32, b: BigEndianU32): BigEndianU32 {
    if (a.get() >= b.get()) { return a; }
    return b;
}

/// Returns the minimum of two `LittleEndianU32` values.
pub fn minLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32 {
    if (a.get() <= b.get()) { return a; }
    return b;
}

/// Returns the maximum of two `LittleEndianU32` values.
pub fn maxLeU32(a: LittleEndianU32, b: LittleEndianU32): LittleEndianU32 {
    if (a.get() >= b.get()) { return a; }
    return b;
}

/// Returns the minimum of two `BigEndianU64` values.
pub fn minBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64 {
    if (a.get() <= b.get()) { return a; }
    return b;
}

/// Returns the maximum of two `BigEndianU64` values.
pub fn maxBeU64(a: BigEndianU64, b: BigEndianU64): BigEndianU64 {
    if (a.get() >= b.get()) { return a; }
    return b;
}

/// Returns the minimum of two `LittleEndianU64` values.
pub fn minLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64 {
    if (a.get() <= b.get()) { return a; }
    return b;
}

/// Returns the maximum of two `LittleEndianU64` values.
pub fn maxLeU64(a: LittleEndianU64, b: LittleEndianU64): LittleEndianU64 {
    if (a.get() >= b.get()) { return a; }
    return b;
}

/// Clamps `v` into `[lo, hi]` for `BigEndianU32`.
pub fn clampBeU32(v: BigEndianU32, lo: BigEndianU32, hi: BigEndianU32): BigEndianU32 {
    return minBeU32(maxBeU32(v, lo), hi);
}

/// Clamps `v` into `[lo, hi]` for `LittleEndianU32`.
pub fn clampLeU32(v: LittleEndianU32, lo: LittleEndianU32, hi: LittleEndianU32): LittleEndianU32 {
    return minLeU32(maxLeU32(v, lo), hi);
}

/// Clamps `v` into `[lo, hi]` for `BigEndianU64`.
pub fn clampBeU64(v: BigEndianU64, lo: BigEndianU64, hi: BigEndianU64): BigEndianU64 {
    return minBeU64(maxBeU64(v, lo), hi);
}

/// Clamps `v` into `[lo, hi]` for `LittleEndianU64`.
pub fn clampLeU64(v: LittleEndianU64, lo: LittleEndianU64, hi: LittleEndianU64): LittleEndianU64 {
    return minLeU64(maxLeU64(v, lo), hi);
}

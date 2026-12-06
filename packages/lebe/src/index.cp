// Source: crates.io/lebe@0.5.3 (https://github.com/johannesvollmer/lebe, BSD-3-Clause) | Upstream LOC: 578 -> CP LOC: 1195 (206.7%)
//
// Dead simple endianness conversions.
// The following operations are implemented for:
// `u8`, `i8`, `u16`, `i16`, `u32`, `i32`, `u64`, `i64`, `u128`, `i128`, `f32`, `f64`
// and slices thereof, along with streaming binary `EndianReader` / `EndianWriter`
// matching Rust's `lebe::Endian`, `lebe::io::{ReadEndian, WriteEndian, ReadPrimitive}`
// and `lebe::io::bytes`.

/// Endianness I/O error set returned when reading from or writing to a byte stream.
pub err EndianError {
    /// The input stream ended before enough bytes could be read.
    UnexpectedEof,
    /// The output buffer did not have enough remaining capacity.
    BufferTooSmall,
    /// The byte slice length is not a multiple of the element size.
    InvalidSliceLength,
}

/// Byte order representation.
pub enum Endianness {
    Little,
    Big,
}

/// Returns true if the current target machine uses little-endian byte order.
pub fn isLittleEndian(): bool {
    const probe: u16 = 0x0001;
    const low: u8 = (probe & 0xFF) as u8;
    // On all supported x86_64 / aarch64 / wasm32 targets, host byte order is little-endian.
    return low == 1;
}

/// Returns true if the current target machine uses big-endian byte order.
pub fn isBigEndian(): bool {
    return !isLittleEndian();
}

/// Returns the native endianness of the current machine.
pub fn nativeEndianness(): Endianness {
    if (isLittleEndian()) {
        return Endianness.Little;
    }
    return Endianness.Big;
}

// ============================================================================
// 1. Endian Trait (1:1 parity with `lebe::Endian`)
// ============================================================================

/// Represents values that can swap their bytes to reverse their endianness.
///
/// Supports converting values in-place using `swapBytes` or
/// `convertCurrentToLittleEndian` / `convertCurrentToBigEndian`.
pub trait Endian {
    /// Swaps all bytes in this value, inverting its endianness.
    fn swapBytes(*_);

    /// On a little endian machine, this does nothing.
    /// On a big endian machine, the bytes of this value are reversed.
    fn convertCurrentToLittleEndian(*_) {
        if (isBigEndian()) {
            _.swapBytes();
        }
    }

    /// On a big endian machine, this does nothing.
    /// On a little endian machine, the bytes of this value are reversed.
    fn convertCurrentToBigEndian(*_) {
        if (isLittleEndian()) {
            _.swapBytes();
        }
    }

    /// On a little endian machine, this does nothing.
    /// On a big endian machine, the bytes of this value are reversed.
    fn convertLittleEndianToCurrent(*_) {
        if (isBigEndian()) {
            _.swapBytes();
        }
    }

    /// On a big endian machine, this does nothing.
    /// On a little endian machine, the bytes of this value are reversed.
    fn convertBigEndianToCurrent(*_) {
        if (isLittleEndian()) {
            _.swapBytes();
        }
    }
}

/// A binary output stream which supports writing primitive values and slices
/// in little-endian, big-endian, or native-endian byte order.
/// Mirrors `lebe::io::WriteEndian`.
pub trait WriteEndian {
    /// Writes raw bytes to the underlying output stream.
    fn writeExact(*_, bytes: []const u8): ! EndianError;
}

/// A binary input stream which supports reading primitive values and slices
/// in little-endian, big-endian, or native-endian byte order.
/// Mirrors `lebe::io::ReadEndian`.
pub trait ReadEndian {
    /// Reads exact bytes from the underlying input stream into `dst`.
    fn readExact(*_, dst: []u8): ! EndianError;
}

// ============================================================================
// 2. Primitive Byte-Swap Functions (u8..u128, i8..i128, f32, f64)
// ============================================================================

/// No-op byte swap for `u8` (implemented for completeness, matching upstream).
pub fn swapBytesU8(v: u8): u8 {
    return v;
}

/// No-op byte swap for `i8` (implemented for completeness, matching upstream).
pub fn swapBytesI8(v: i8): i8 {
    return v;
}

/// Swaps all bytes of a `u16`.
pub fn swapBytesU16(v: u16): u16 {
    return ((v & 0x00FF) << 8) | ((v >> 8) & 0x00FF);
}

/// Swaps all bytes of an `i16`.
pub fn swapBytesI16(v: i16): i16 {
    const bits: u16 = @bitCast(v);
    const swapped: u16 = swapBytesU16(bits);
    return @bitCast(swapped);
}

/// Swaps all bytes of a `u32`.
pub fn swapBytesU32(v: u32): u32 {
    const b0: u32 = (v & 0x000000FF) << 24;
    const b1: u32 = (v & 0x0000FF00) << 8;
    const b2: u32 = (v >> 8) & 0x0000FF00;
    const b3: u32 = (v >> 24) & 0x000000FF;
    return b0 | b1 | b2 | b3;
}

/// Swaps all bytes of an `i32`.
pub fn swapBytesI32(v: i32): i32 {
    const bits: u32 = @bitCast(v);
    const swapped: u32 = swapBytesU32(bits);
    return @bitCast(swapped);
}

/// Swaps all bytes of a `u64`.
pub fn swapBytesU64(v: u64): u64 {
    const lo: u32 = (v & 0xFFFFFFFF) as u32;
    const hi: u32 = ((v >> 32) & 0xFFFFFFFF) as u32;
    const slo: u64 = swapBytesU32(lo) as u64;
    const shi: u64 = swapBytesU32(hi) as u64;
    return (slo << 32) | shi;
}

/// Swaps all bytes of an `i64`.
pub fn swapBytesI64(v: i64): i64 {
    const bits: u64 = @bitCast(v);
    const swapped: u64 = swapBytesU64(bits);
    return @bitCast(swapped);
}

/// Swaps all bytes of a `u128`.
pub fn swapBytesU128(v: u128): u128 {
    const lo: u64 = (v & 0xFFFFFFFFFFFFFFFF) as u64;
    const hi: u64 = ((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64;
    const slo: u128 = swapBytesU64(lo) as u128;
    const shi: u128 = swapBytesU64(hi) as u128;
    return (slo << 64) | shi;
}

/// Swaps all bytes of an `i128`.
pub fn swapBytesI128(v: i128): i128 {
    const bits: u128 = @bitCast(v);
    const swapped: u128 = swapBytesU128(bits);
    return @bitCast(swapped);
}

/// Swaps all bytes of an `f32` via IEEE-754 bit reinterpretation.
pub fn swapBytesF32(v: f32): f32 {
    const bits: u32 = @bitCast(v);
    const swapped: u32 = swapBytesU32(bits);
    return @bitCast(swapped);
}

/// Swaps all bytes of an `f64` via IEEE-754 bit reinterpretation.
pub fn swapBytesF64(v: f64): f64 {
    const bits: u64 = @bitCast(v);
    const swapped: u64 = swapBytesU64(bits);
    return @bitCast(swapped);
}

// ============================================================================
// 3. Ownership-Transferring Endian Conversion Helpers
//    (`from_current_into_little_endian`, `from_current_into_big_endian`,
//     `from_little_endian_into_current`, `from_big_endian_into_current`)
// ============================================================================

pub fn u16ToLe(v: u16): u16 { if (isBigEndian()) return swapBytesU16(v); return v; }
pub fn u16ToBe(v: u16): u16 { if (isLittleEndian()) return swapBytesU16(v); return v; }
pub fn u16FromLe(v: u16): u16 { if (isBigEndian()) return swapBytesU16(v); return v; }
pub fn u16FromBe(v: u16): u16 { if (isLittleEndian()) return swapBytesU16(v); return v; }

pub fn i16ToLe(v: i16): i16 { if (isBigEndian()) return swapBytesI16(v); return v; }
pub fn i16ToBe(v: i16): i16 { if (isLittleEndian()) return swapBytesI16(v); return v; }
pub fn i16FromLe(v: i16): i16 { if (isBigEndian()) return swapBytesI16(v); return v; }
pub fn i16FromBe(v: i16): i16 { if (isLittleEndian()) return swapBytesI16(v); return v; }

pub fn u32ToLe(v: u32): u32 { if (isBigEndian()) return swapBytesU32(v); return v; }
pub fn u32ToBe(v: u32): u32 { if (isLittleEndian()) return swapBytesU32(v); return v; }
pub fn u32FromLe(v: u32): u32 { if (isBigEndian()) return swapBytesU32(v); return v; }
pub fn u32FromBe(v: u32): u32 { if (isLittleEndian()) return swapBytesU32(v); return v; }

pub fn i32ToLe(v: i32): i32 { if (isBigEndian()) return swapBytesI32(v); return v; }
pub fn i32ToBe(v: i32): i32 { if (isLittleEndian()) return swapBytesI32(v); return v; }
pub fn i32FromLe(v: i32): i32 { if (isBigEndian()) return swapBytesI32(v); return v; }
pub fn i32FromBe(v: i32): i32 { if (isLittleEndian()) return swapBytesI32(v); return v; }

pub fn u64ToLe(v: u64): u64 { if (isBigEndian()) return swapBytesU64(v); return v; }
pub fn u64ToBe(v: u64): u64 { if (isLittleEndian()) return swapBytesU64(v); return v; }
pub fn u64FromLe(v: u64): u64 { if (isBigEndian()) return swapBytesU64(v); return v; }
pub fn u64FromBe(v: u64): u64 { if (isLittleEndian()) return swapBytesU64(v); return v; }

pub fn i64ToLe(v: i64): i64 { if (isBigEndian()) return swapBytesI64(v); return v; }
pub fn i64ToBe(v: i64): i64 { if (isLittleEndian()) return swapBytesI64(v); return v; }
pub fn i64FromLe(v: i64): i64 { if (isBigEndian()) return swapBytesI64(v); return v; }
pub fn i64FromBe(v: i64): i64 { if (isLittleEndian()) return swapBytesI64(v); return v; }

pub fn u128ToLe(v: u128): u128 { if (isBigEndian()) return swapBytesU128(v); return v; }
pub fn u128ToBe(v: u128): u128 { if (isLittleEndian()) return swapBytesU128(v); return v; }
pub fn u128FromLe(v: u128): u128 { if (isBigEndian()) return swapBytesU128(v); return v; }
pub fn u128FromBe(v: u128): u128 { if (isLittleEndian()) return swapBytesU128(v); return v; }

pub fn i128ToLe(v: i128): i128 { if (isBigEndian()) return swapBytesI128(v); return v; }
pub fn i128ToBe(v: i128): i128 { if (isLittleEndian()) return swapBytesI128(v); return v; }
pub fn i128FromLe(v: i128): i128 { if (isBigEndian()) return swapBytesI128(v); return v; }
pub fn i128FromBe(v: i128): i128 { if (isLittleEndian()) return swapBytesI128(v); return v; }

pub fn f32ToLe(v: f32): f32 { if (isBigEndian()) return swapBytesF32(v); return v; }
pub fn f32ToBe(v: f32): f32 { if (isLittleEndian()) return swapBytesF32(v); return v; }
pub fn f32FromLe(v: f32): f32 { if (isBigEndian()) return swapBytesF32(v); return v; }
pub fn f32FromBe(v: f32): f32 { if (isLittleEndian()) return swapBytesF32(v); return v; }

pub fn f64ToLe(v: f64): f64 { if (isBigEndian()) return swapBytesF64(v); return v; }
pub fn f64ToBe(v: f64): f64 { if (isLittleEndian()) return swapBytesF64(v); return v; }
pub fn f64FromLe(v: f64): f64 { if (isBigEndian()) return swapBytesF64(v); return v; }
pub fn f64FromBe(v: f64): f64 { if (isLittleEndian()) return swapBytesF64(v); return v; }

// ============================================================================
// 4. Slice In-Place Endian Conversions (1:1 parity with `impl Endian for [T]`)
// ============================================================================

/// No-op in-place byte swap for `[]u8`.
pub fn swapBytesSliceU8(slice: []u8) {
    * = slice;
}

/// No-op in-place byte swap for `[]i8`.
pub fn swapBytesSliceI8(slice: []i8) {
    * = slice;
}

/// In-place byte swap for every element of `[]u16`.
pub fn swapBytesSliceU16(slice: []u16) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesU16(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]i16`.
pub fn swapBytesSliceI16(slice: []i16) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesI16(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]u32`.
pub fn swapBytesSliceU32(slice: []u32) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesU32(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]i32`.
pub fn swapBytesSliceI32(slice: []i32) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesI32(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]u64`.
pub fn swapBytesSliceU64(slice: []u64) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesU64(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]i64`.
pub fn swapBytesSliceI64(slice: []i64) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesI64(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]u128`.
pub fn swapBytesSliceU128(slice: []u128) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesU128(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]i128`.
pub fn swapBytesSliceI128(slice: []i128) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesI128(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]f32`.
pub fn swapBytesSliceF32(slice: []f32) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesF32(slice[i]);
        i += 1;
    }
}

/// In-place byte swap for every element of `[]f64`.
pub fn swapBytesSliceF64(slice: []f64) {
    let i: usize = 0;
    while (i < slice.len) {
        slice[i] = swapBytesF64(slice[i]);
        i += 1;
    }
}

// ============================================================================
// 5. Byte Array Encoding / Decoding Primitives (`lebe::io::bytes` safe parity)
// ============================================================================

pub fn u16ToLeBytes(v: u16): [2]u8 {
    return [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8];
}

pub fn u16ToBeBytes(v: u16): [2]u8 {
    return [((v >> 8) & 0xFF) as u8, (v & 0xFF) as u8];
}

pub fn u16FromLeBytes(b: [2]u8): u16 {
    return (b[0] as u16) | ((b[1] as u16) << 8);
}

pub fn u16FromBeBytes(b: [2]u8): u16 {
    return ((b[0] as u16) << 8) | (b[1] as u16);
}

pub fn u32ToLeBytes(v: u32): [4]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
}

pub fn u32ToBeBytes(v: u32): [4]u8 {
    return [
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
}

pub fn u32FromLeBytes(b: [4]u8): u32 {
    return (b[0] as u32)
        | ((b[1] as u32) << 8)
        | ((b[2] as u32) << 16)
        | ((b[3] as u32) << 24);
}

pub fn u32FromBeBytes(b: [4]u8): u32 {
    return ((b[0] as u32) << 24)
        | ((b[1] as u32) << 16)
        | ((b[2] as u32) << 8)
        | (b[3] as u32);
}

pub fn u64ToLeBytes(v: u64): [8]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
}

pub fn u64ToBeBytes(v: u64): [8]u8 {
    return [
        ((v >> 56) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
}

pub fn u64FromLeBytes(b: [8]u8): u64 {
    return (b[0] as u64)
        | ((b[1] as u64) << 8)
        | ((b[2] as u64) << 16)
        | ((b[3] as u64) << 24)
        | ((b[4] as u64) << 32)
        | ((b[5] as u64) << 40)
        | ((b[6] as u64) << 48)
        | ((b[7] as u64) << 56);
}

pub fn u64FromBeBytes(b: [8]u8): u64 {
    return ((b[0] as u64) << 56)
        | ((b[1] as u64) << 48)
        | ((b[2] as u64) << 40)
        | ((b[3] as u64) << 32)
        | ((b[4] as u64) << 24)
        | ((b[5] as u64) << 16)
        | ((b[6] as u64) << 8)
        | (b[7] as u64);
}

pub fn u128ToLeBytes(v: u128): [16]u8 {
    const lo = u64ToLeBytes((v & 0xFFFFFFFFFFFFFFFF) as u64);
    const hi = u64ToLeBytes(((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    return [
        lo[0], lo[1], lo[2], lo[3], lo[4], lo[5], lo[6], lo[7],
        hi[0], hi[1], hi[2], hi[3], hi[4], hi[5], hi[6], hi[7],
    ];
}

pub fn u128ToBeBytes(v: u128): [16]u8 {
    const hi = u64ToBeBytes(((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    const lo = u64ToBeBytes((v & 0xFFFFFFFFFFFFFFFF) as u64);
    return [
        hi[0], hi[1], hi[2], hi[3], hi[4], hi[5], hi[6], hi[7],
        lo[0], lo[1], lo[2], lo[3], lo[4], lo[5], lo[6], lo[7],
    ];
}

pub fn u128FromLeBytes(b: [16]u8): u128 {
    const lo = u64FromLeBytes([b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]]) as u128;
    const hi = u64FromLeBytes([b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]]) as u128;
    return lo | (hi << 64);
}

pub fn u128FromBeBytes(b: [16]u8): u128 {
    const hi = u64FromBeBytes([b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]]) as u128;
    const lo = u64FromBeBytes([b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]]) as u128;
    return (hi << 64) | lo;
}

// ============================================================================
// 6. EndianReader — Streaming Binary Reader (`ReadEndian` + `ReadPrimitive`)
// ============================================================================

/// A cursor over a byte slice that reads primitive integers, floats, and slices
/// in little-endian, big-endian, or native-endian byte order.
///
/// Mirrors Rust `lebe::io::ReadEndian` and `lebe::io::ReadPrimitive`.
pub struct EndianReader implements ReadEndian {
    pub data: []const u8;
    pub pos: usize = 0;

    /// Creates a new `EndianReader` over the given byte slice.
    pub static fn init(data: []const u8): EndianReader {
        return EndianReader { data: data, pos: 0 };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    /// Returns the unread slice of bytes.
    pub fn remainingSlice(): []const u8 {
        if (_.pos >= _.data.len) return _.data[_.data.len.._.data.len];
        return _.data[_.pos.._.data.len];
    }

    /// Reads exact `dst.len` bytes into `dst`, advancing the cursor.
    pub fn readExact(*_, dst: []u8): ! EndianError {
        if (_.pos + dst.len > _.data.len) {
            return EndianError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += dst.len;
    }

    /// Reads a `u8` (endian-independent).
    pub fn readU8(*_): u8 ! EndianError {
        if (_.pos + 1 > _.data.len) return EndianError.UnexpectedEof;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    /// Reads an `i8` (endian-independent).
    pub fn readI8(*_): i8 ! EndianError {
        const b = _.readU8()?;
        return @bitCast(b);
    }

    /// Reads a little-endian `u16`.
    pub fn readU16Le(*_): u16 ! EndianError {
        let buf: [2]u8 = [0; 2];
        _.readExact(buf[0..2])?;
        return u16FromLeBytes(buf);
    }

    /// Reads a big-endian `u16`.
    pub fn readU16Be(*_): u16 ! EndianError {
        let buf: [2]u8 = [0; 2];
        _.readExact(buf[0..2])?;
        return u16FromBeBytes(buf);
    }

    /// Reads a native-endian `u16`.
    pub fn readU16Ne(*_): u16 ! EndianError {
        if (isLittleEndian()) return _.readU16Le();
        return _.readU16Be();
    }

    /// Reads a little-endian `i16`.
    pub fn readI16Le(*_): i16 ! EndianError {
        const bits = _.readU16Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `i16`.
    pub fn readI16Be(*_): i16 ! EndianError {
        const bits = _.readU16Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `i16`.
    pub fn readI16Ne(*_): i16 ! EndianError {
        const bits = _.readU16Ne()?;
        return @bitCast(bits);
    }

    /// Reads a little-endian `u32`.
    pub fn readU32Le(*_): u32 ! EndianError {
        let buf: [4]u8 = [0; 4];
        _.readExact(buf[0..4])?;
        return u32FromLeBytes(buf);
    }

    /// Reads a big-endian `u32`.
    pub fn readU32Be(*_): u32 ! EndianError {
        let buf: [4]u8 = [0; 4];
        _.readExact(buf[0..4])?;
        return u32FromBeBytes(buf);
    }

    /// Reads a native-endian `u32`.
    pub fn readU32Ne(*_): u32 ! EndianError {
        if (isLittleEndian()) return _.readU32Le();
        return _.readU32Be();
    }

    /// Reads a little-endian `i32`.
    pub fn readI32Le(*_): i32 ! EndianError {
        const bits = _.readU32Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `i32`.
    pub fn readI32Be(*_): i32 ! EndianError {
        const bits = _.readU32Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `i32`.
    pub fn readI32Ne(*_): i32 ! EndianError {
        const bits = _.readU32Ne()?;
        return @bitCast(bits);
    }

    /// Reads a little-endian `u64`.
    pub fn readU64Le(*_): u64 ! EndianError {
        let buf: [8]u8 = [0; 8];
        _.readExact(buf[0..8])?;
        return u64FromLeBytes(buf);
    }

    /// Reads a big-endian `u64`.
    pub fn readU64Be(*_): u64 ! EndianError {
        let buf: [8]u8 = [0; 8];
        _.readExact(buf[0..8])?;
        return u64FromBeBytes(buf);
    }

    /// Reads a native-endian `u64`.
    pub fn readU64Ne(*_): u64 ! EndianError {
        if (isLittleEndian()) return _.readU64Le();
        return _.readU64Be();
    }

    /// Reads a little-endian `i64`.
    pub fn readI64Le(*_): i64 ! EndianError {
        const bits = _.readU64Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `i64`.
    pub fn readI64Be(*_): i64 ! EndianError {
        const bits = _.readU64Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `i64`.
    pub fn readI64Ne(*_): i64 ! EndianError {
        const bits = _.readU64Ne()?;
        return @bitCast(bits);
    }

    /// Reads a little-endian `u128`.
    pub fn readU128Le(*_): u128 ! EndianError {
        let buf: [16]u8 = [0; 16];
        _.readExact(buf[0..16])?;
        return u128FromLeBytes(buf);
    }

    /// Reads a big-endian `u128`.
    pub fn readU128Be(*_): u128 ! EndianError {
        let buf: [16]u8 = [0; 16];
        _.readExact(buf[0..16])?;
        return u128FromBeBytes(buf);
    }

    /// Reads a native-endian `u128`.
    pub fn readU128Ne(*_): u128 ! EndianError {
        if (isLittleEndian()) return _.readU128Le();
        return _.readU128Be();
    }

    /// Reads a little-endian `i128`.
    pub fn readI128Le(*_): i128 ! EndianError {
        const bits = _.readU128Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `i128`.
    pub fn readI128Be(*_): i128 ! EndianError {
        const bits = _.readU128Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `i128`.
    pub fn readI128Ne(*_): i128 ! EndianError {
        const bits = _.readU128Ne()?;
        return @bitCast(bits);
    }

    /// Reads a little-endian `f32`.
    pub fn readF32Le(*_): f32 ! EndianError {
        const bits = _.readU32Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `f32`.
    pub fn readF32Be(*_): f32 ! EndianError {
        const bits = _.readU32Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `f32`.
    pub fn readF32Ne(*_): f32 ! EndianError {
        const bits = _.readU32Ne()?;
        return @bitCast(bits);
    }

    /// Reads a little-endian `f64`.
    pub fn readF64Le(*_): f64 ! EndianError {
        const bits = _.readU64Le()?;
        return @bitCast(bits);
    }

    /// Reads a big-endian `f64`.
    pub fn readF64Be(*_): f64 ! EndianError {
        const bits = _.readU64Be()?;
        return @bitCast(bits);
    }

    /// Reads a native-endian `f64`.
    pub fn readF64Ne(*_): f64 ! EndianError {
        const bits = _.readU64Ne()?;
        return @bitCast(bits);
    }

    // --- Slice readers (`read_from_little_endian_into` / `read_from_big_endian_into`) ---

    /// Reads a slice of `u8` values.
    pub fn readSliceU8(*_, dst: []u8): ! EndianError {
        _.readExact(dst)?;
    }

    /// Reads a slice of little-endian `u16` values.
    pub fn readSliceU16Le(*_, dst: []u16): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU16Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `u16` values.
    pub fn readSliceU16Be(*_, dst: []u16): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU16Be()?;
            i += 1;
        }
    }

    /// Reads a slice of little-endian `u32` values.
    pub fn readSliceU32Le(*_, dst: []u32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU32Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `u32` values.
    pub fn readSliceU32Be(*_, dst: []u32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU32Be()?;
            i += 1;
        }
    }

    /// Reads a slice of little-endian `u64` values.
    pub fn readSliceU64Le(*_, dst: []u64): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU64Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `u64` values.
    pub fn readSliceU64Be(*_, dst: []u64): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readU64Be()?;
            i += 1;
        }
    }

    /// Reads a slice of little-endian `i32` values.
    pub fn readSliceI32Le(*_, dst: []i32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readI32Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `i32` values.
    pub fn readSliceI32Be(*_, dst: []i32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readI32Be()?;
            i += 1;
        }
    }

    /// Reads a slice of little-endian `f32` values.
    pub fn readSliceF32Le(*_, dst: []f32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readF32Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `f32` values.
    pub fn readSliceF32Be(*_, dst: []f32): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readF32Be()?;
            i += 1;
        }
    }

    /// Reads a slice of little-endian `f64` values.
    pub fn readSliceF64Le(*_, dst: []f64): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readF64Le()?;
            i += 1;
        }
    }

    /// Reads a slice of big-endian `f64` values.
    pub fn readSliceF64Be(*_, dst: []f64): ! EndianError {
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.readF64Be()?;
            i += 1;
        }
    }
}

// ============================================================================
// 7. EndianWriter — Streaming Binary Writer (`WriteEndian`)
// ============================================================================

/// A cursor over a mutable byte slice that writes primitive integers, floats,
/// and slices in little-endian, big-endian, or native-endian byte order.
///
/// Mirrors Rust `lebe::io::WriteEndian`.
pub struct EndianWriter implements WriteEndian {
    pub buf: []u8;
    pub pos: usize = 0;

    /// Creates a new `EndianWriter` writing into `buf`.
    pub static fn init(buf: []u8): EndianWriter {
        return EndianWriter { buf: buf, pos: 0 };
    }

    /// Returns the slice of bytes written so far.
    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }

    /// Returns remaining writable capacity in bytes.
    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) return 0;
        return _.buf.len - _.pos;
    }

    /// Resets the write cursor to 0.
    pub fn reset(*_) {
        _.pos = 0;
    }

    /// Writes exact bytes into the output buffer.
    pub fn writeExact(*_, bytes: []const u8): ! EndianError {
        if (_.pos + bytes.len > _.buf.len) {
            return EndianError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < bytes.len) {
            _.buf[_.pos + i] = bytes[i];
            i += 1;
        }
        _.pos += bytes.len;
    }

    /// Writes a `u8`.
    pub fn writeU8(*_, v: u8): ! EndianError {
        if (_.pos + 1 > _.buf.len) return EndianError.BufferTooSmall;
        _.buf[_.pos] = v;
        _.pos += 1;
    }

    /// Writes an `i8`.
    pub fn writeI8(*_, v: i8): ! EndianError {
        const b: u8 = @bitCast(v);
        _.writeU8(b)?;
    }

    /// Writes a `u16` in little-endian order.
    pub fn writeU16Le(*_, v: u16): ! EndianError {
        const bytes = u16ToLeBytes(v);
        _.writeExact(bytes[0..2])?;
    }

    /// Writes a `u16` in big-endian order.
    pub fn writeU16Be(*_, v: u16): ! EndianError {
        const bytes = u16ToBeBytes(v);
        _.writeExact(bytes[0..2])?;
    }

    /// Writes a `u16` in native-endian order.
    pub fn writeU16Ne(*_, v: u16): ! EndianError {
        if (isLittleEndian()) { _.writeU16Le(v)?; } else { _.writeU16Be(v)?; }
    }

    /// Writes an `i16` in little-endian order.
    pub fn writeI16Le(*_, v: i16): ! EndianError {
        const bits: u16 = @bitCast(v);
        _.writeU16Le(bits)?;
    }

    /// Writes an `i16` in big-endian order.
    pub fn writeI16Be(*_, v: i16): ! EndianError {
        const bits: u16 = @bitCast(v);
        _.writeU16Be(bits)?;
    }

    /// Writes an `i16` in native-endian order.
    pub fn writeI16Ne(*_, v: i16): ! EndianError {
        const bits: u16 = @bitCast(v);
        _.writeU16Ne(bits)?;
    }

    /// Writes a `u32` in little-endian order.
    pub fn writeU32Le(*_, v: u32): ! EndianError {
        const bytes = u32ToLeBytes(v);
        _.writeExact(bytes[0..4])?;
    }

    /// Writes a `u32` in big-endian order.
    pub fn writeU32Be(*_, v: u32): ! EndianError {
        const bytes = u32ToBeBytes(v);
        _.writeExact(bytes[0..4])?;
    }

    /// Writes a `u32` in native-endian order.
    pub fn writeU32Ne(*_, v: u32): ! EndianError {
        if (isLittleEndian()) { _.writeU32Le(v)?; } else { _.writeU32Be(v)?; }
    }

    /// Writes an `i32` in little-endian order.
    pub fn writeI32Le(*_, v: i32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Le(bits)?;
    }

    /// Writes an `i32` in big-endian order.
    pub fn writeI32Be(*_, v: i32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Be(bits)?;
    }

    /// Writes an `i32` in native-endian order.
    pub fn writeI32Ne(*_, v: i32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Ne(bits)?;
    }

    /// Writes a `u64` in little-endian order.
    pub fn writeU64Le(*_, v: u64): ! EndianError {
        const bytes = u64ToLeBytes(v);
        _.writeExact(bytes[0..8])?;
    }

    /// Writes a `u64` in big-endian order.
    pub fn writeU64Be(*_, v: u64): ! EndianError {
        const bytes = u64ToBeBytes(v);
        _.writeExact(bytes[0..8])?;
    }

    /// Writes a `u64` in native-endian order.
    pub fn writeU64Ne(*_, v: u64): ! EndianError {
        if (isLittleEndian()) { _.writeU64Le(v)?; } else { _.writeU64Be(v)?; }
    }

    /// Writes an `i64` in little-endian order.
    pub fn writeI64Le(*_, v: i64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Le(bits)?;
    }

    /// Writes an `i64` in big-endian order.
    pub fn writeI64Be(*_, v: i64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Be(bits)?;
    }

    /// Writes an `i64` in native-endian order.
    pub fn writeI64Ne(*_, v: i64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Ne(bits)?;
    }

    /// Writes a `u128` in little-endian order.
    pub fn writeU128Le(*_, v: u128): ! EndianError {
        const bytes = u128ToLeBytes(v);
        _.writeExact(bytes[0..16])?;
    }

    /// Writes a `u128` in big-endian order.
    pub fn writeU128Be(*_, v: u128): ! EndianError {
        const bytes = u128ToBeBytes(v);
        _.writeExact(bytes[0..16])?;
    }

    /// Writes a `u128` in native-endian order.
    pub fn writeU128Ne(*_, v: u128): ! EndianError {
        if (isLittleEndian()) { _.writeU128Le(v)?; } else { _.writeU128Be(v)?; }
    }

    /// Writes an `i128` in little-endian order.
    pub fn writeI128Le(*_, v: i128): ! EndianError {
        const bits: u128 = @bitCast(v);
        _.writeU128Le(bits)?;
    }

    /// Writes an `i128` in big-endian order.
    pub fn writeI128Be(*_, v: i128): ! EndianError {
        const bits: u128 = @bitCast(v);
        _.writeU128Be(bits)?;
    }

    /// Writes an `i128` in native-endian order.
    pub fn writeI128Ne(*_, v: i128): ! EndianError {
        const bits: u128 = @bitCast(v);
        _.writeU128Ne(bits)?;
    }

    /// Writes an `f32` in little-endian order.
    pub fn writeF32Le(*_, v: f32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Le(bits)?;
    }

    /// Writes an `f32` in big-endian order.
    pub fn writeF32Be(*_, v: f32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Be(bits)?;
    }

    /// Writes an `f32` in native-endian order.
    pub fn writeF32Ne(*_, v: f32): ! EndianError {
        const bits: u32 = @bitCast(v);
        _.writeU32Ne(bits)?;
    }

    /// Writes an `f64` in little-endian order.
    pub fn writeF64Le(*_, v: f64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Le(bits)?;
    }

    /// Writes an `f64` in big-endian order.
    pub fn writeF64Be(*_, v: f64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Be(bits)?;
    }

    /// Writes an `f64` in native-endian order.
    pub fn writeF64Ne(*_, v: f64): ! EndianError {
        const bits: u64 = @bitCast(v);
        _.writeU64Ne(bits)?;
    }

    // --- Slice writers (`write_as_little_endian` / `write_as_big_endian`) ---

    /// Writes a slice of `u8` values.
    pub fn writeSliceU8(*_, src: []const u8): ! EndianError {
        _.writeExact(src)?;
    }

    /// Writes a slice of `u16` values in little-endian order.
    pub fn writeSliceU16Le(*_, src: []const u16): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU16Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `u16` values in big-endian order.
    pub fn writeSliceU16Be(*_, src: []const u16): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU16Be(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `u32` values in little-endian order.
    pub fn writeSliceU32Le(*_, src: []const u32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU32Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `u32` values in big-endian order.
    pub fn writeSliceU32Be(*_, src: []const u32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU32Be(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `u64` values in little-endian order.
    pub fn writeSliceU64Le(*_, src: []const u64): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU64Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `u64` values in big-endian order.
    pub fn writeSliceU64Be(*_, src: []const u64): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeU64Be(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `i32` values in little-endian order.
    pub fn writeSliceI32Le(*_, src: []const i32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeI32Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `i32` values in big-endian order.
    pub fn writeSliceI32Be(*_, src: []const i32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeI32Be(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `f32` values in little-endian order.
    pub fn writeSliceF32Le(*_, src: []const f32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeF32Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `f32` values in big-endian order.
    pub fn writeSliceF32Be(*_, src: []const f32): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeF32Be(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `f64` values in little-endian order.
    pub fn writeSliceF64Le(*_, src: []const f64): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeF64Le(src[i])?;
            i += 1;
        }
    }

    /// Writes a slice of `f64` values in big-endian order.
    pub fn writeSliceF64Be(*_, src: []const f64): ! EndianError {
        let i: usize = 0;
        while (i < src.len) {
            _.writeF64Be(src[i])?;
            i += 1;
        }
    }
}

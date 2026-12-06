// Source: crates.io/endi@1.1.1 (https://github.com/zeenix/endi, MIT) | Upstream LOC: 225 -> CP LOC: 514 (228.4%)
//
// # endi
//
// A simple endian-handling library providing `Endian` (`Little` / `Big`),
// constants `LE`, `BE`, `NATIVE_ENDIAN`, `NETWORK_ENDIAN`, slice-based
// typed read/write operations (`u8..u128`, `i8..i128`, `f32`, `f64`),
// and streaming `ReadBytes` / `WriteBytes` traits with `ByteReader` / `ByteWriter`.

/// Errors returned by streaming endian byte I/O operations.
pub err EndiError {
    /// The input slice did not contain enough remaining bytes.
    UnexpectedEof,
    /// The output slice did not have enough remaining capacity.
    BufferTooSmall,
}

/// The endian of the data.
pub enum Endian {
    /// Little endian.
    Little,
    /// Big endian.
    Big,

    /// The native endian of the current target architecture.
    pub static fn native(): Endian {
        const probe: u16 = 0x0001;
        const low: u8 = (probe & 0xFF) as u8;
        if (low == 1) {
            return Endian.Little;
        }
        return Endian.Big;
    }

    // ========================================================================
    // Reading (Unsigned integers)
    // ========================================================================

    /// Read a `u8` from a byte slice.
    pub fn readU8(buf: []const u8): u8 {
        return buf[0];
    }

    /// Read a `u16` from a byte slice.
    pub fn readU16(buf: []const u8): u16 {
        if (_ == Endian.Little) {
            return (buf[0] as u16) | ((buf[1] as u16) << 8);
        }
        return ((buf[0] as u16) << 8) | (buf[1] as u16);
    }

    /// Read a `u32` from a byte slice.
    pub fn readU32(buf: []const u8): u32 {
        if (_ == Endian.Little) {
            return (buf[0] as u32)
                | ((buf[1] as u32) << 8)
                | ((buf[2] as u32) << 16)
                | ((buf[3] as u32) << 24);
        }
        return ((buf[0] as u32) << 24)
            | ((buf[1] as u32) << 16)
            | ((buf[2] as u32) << 8)
            | (buf[3] as u32);
    }

    /// Read a `u64` from a byte slice.
    pub fn readU64(buf: []const u8): u64 {
        if (_ == Endian.Little) {
            return (buf[0] as u64)
                | ((buf[1] as u64) << 8)
                | ((buf[2] as u64) << 16)
                | ((buf[3] as u64) << 24)
                | ((buf[4] as u64) << 32)
                | ((buf[5] as u64) << 40)
                | ((buf[6] as u64) << 48)
                | ((buf[7] as u64) << 56);
        }
        return ((buf[0] as u64) << 56)
            | ((buf[1] as u64) << 48)
            | ((buf[2] as u64) << 40)
            | ((buf[3] as u64) << 32)
            | ((buf[4] as u64) << 24)
            | ((buf[5] as u64) << 16)
            | ((buf[6] as u64) << 8)
            | (buf[7] as u64);
    }

    /// Read a `u128` from a byte slice.
    pub fn readU128(buf: []const u8): u128 {
        if (_ == Endian.Little) {
            const lo: u128 = _.readU64(buf[0..8]) as u128;
            const hi: u128 = _.readU64(buf[8..16]) as u128;
            return lo | (hi << 64);
        }
        const hi: u128 = _.readU64(buf[0..8]) as u128;
        const lo: u128 = _.readU64(buf[8..16]) as u128;
        return (hi << 64) | lo;
    }

    // ========================================================================
    // Reading (Signed integers)
    // ========================================================================

    /// Read an `i8` from a byte slice.
    pub fn readI8(buf: []const u8): i8 {
        return @bitCast(_.readU8(buf));
    }

    /// Read an `i16` from a byte slice.
    pub fn readI16(buf: []const u8): i16 {
        return @bitCast(_.readU16(buf));
    }

    /// Read an `i32` from a byte slice.
    pub fn readI32(buf: []const u8): i32 {
        return @bitCast(_.readU32(buf));
    }

    /// Read an `i64` from a byte slice.
    pub fn readI64(buf: []const u8): i64 {
        return @bitCast(_.readU64(buf));
    }

    /// Read an `i128` from a byte slice.
    pub fn readI128(buf: []const u8): i128 {
        return @bitCast(_.readU128(buf));
    }

    // ========================================================================
    // Reading (Floating point numbers)
    // ========================================================================

    /// Read an `f32` from a byte slice.
    pub fn readF32(buf: []const u8): f32 {
        const bits: u32 = _.readU32(buf);
        return @bitCast(bits);
    }

    /// Read an `f64` from a byte slice.
    pub fn readF64(buf: []const u8): f64 {
        const bits: u64 = _.readU64(buf);
        return @bitCast(bits);
    }

    // ========================================================================
    // Writing (Unsigned integers)
    // ========================================================================

    /// Write a `u8` into a mutable byte slice.
    pub fn writeU8(buf: []u8, n: u8) {
        buf[0] = n;
    }

    /// Write a `u16` into a mutable byte slice.
    pub fn writeU16(buf: []u8, n: u16) {
        if (_ == Endian.Little) {
            buf[0] = (n & 0xFF) as u8;
            buf[1] = ((n >> 8) & 0xFF) as u8;
        } else {
            buf[0] = ((n >> 8) & 0xFF) as u8;
            buf[1] = (n & 0xFF) as u8;
        }
    }

    /// Write a `u32` into a mutable byte slice.
    pub fn writeU32(buf: []u8, n: u32) {
        if (_ == Endian.Little) {
            buf[0] = (n & 0xFF) as u8;
            buf[1] = ((n >> 8) & 0xFF) as u8;
            buf[2] = ((n >> 16) & 0xFF) as u8;
            buf[3] = ((n >> 24) & 0xFF) as u8;
        } else {
            buf[0] = ((n >> 24) & 0xFF) as u8;
            buf[1] = ((n >> 16) & 0xFF) as u8;
            buf[2] = ((n >> 8) & 0xFF) as u8;
            buf[3] = (n & 0xFF) as u8;
        }
    }

    /// Write a `u64` into a mutable byte slice.
    pub fn writeU64(buf: []u8, n: u64) {
        if (_ == Endian.Little) {
            buf[0] = (n & 0xFF) as u8;
            buf[1] = ((n >> 8) & 0xFF) as u8;
            buf[2] = ((n >> 16) & 0xFF) as u8;
            buf[3] = ((n >> 24) & 0xFF) as u8;
            buf[4] = ((n >> 32) & 0xFF) as u8;
            buf[5] = ((n >> 40) & 0xFF) as u8;
            buf[6] = ((n >> 48) & 0xFF) as u8;
            buf[7] = ((n >> 56) & 0xFF) as u8;
        } else {
            buf[0] = ((n >> 56) & 0xFF) as u8;
            buf[1] = ((n >> 48) & 0xFF) as u8;
            buf[2] = ((n >> 40) & 0xFF) as u8;
            buf[3] = ((n >> 32) & 0xFF) as u8;
            buf[4] = ((n >> 24) & 0xFF) as u8;
            buf[5] = ((n >> 16) & 0xFF) as u8;
            buf[6] = ((n >> 8) & 0xFF) as u8;
            buf[7] = (n & 0xFF) as u8;
        }
    }

    /// Write a `u128` into a mutable byte slice.
    pub fn writeU128(buf: []u8, n: u128) {
        const lo: u64 = (n & 0xFFFFFFFFFFFFFFFF) as u64;
        const hi: u64 = ((n >> 64) & 0xFFFFFFFFFFFFFFFF) as u64;
        if (_ == Endian.Little) {
            _.writeU64(buf[0..8], lo);
            _.writeU64(buf[8..16], hi);
        } else {
            _.writeU64(buf[0..8], hi);
            _.writeU64(buf[8..16], lo);
        }
    }

    // ========================================================================
    // Writing (Signed integers)
    // ========================================================================

    /// Write an `i8` into a mutable byte slice.
    pub fn writeI8(buf: []u8, n: i8) {
        const bits: u8 = @bitCast(n);
        _.writeU8(buf, bits);
    }

    /// Write an `i16` into a mutable byte slice.
    pub fn writeI16(buf: []u8, n: i16) {
        const bits: u16 = @bitCast(n);
        _.writeU16(buf, bits);
    }

    /// Write an `i32` into a mutable byte slice.
    pub fn writeI32(buf: []u8, n: i32) {
        const bits: u32 = @bitCast(n);
        _.writeU32(buf, bits);
    }

    /// Write an `i64` into a mutable byte slice.
    pub fn writeI64(buf: []u8, n: i64) {
        const bits: u64 = @bitCast(n);
        _.writeU64(buf, bits);
    }

    /// Write an `i128` into a mutable byte slice.
    pub fn writeI128(buf: []u8, n: i128) {
        const bits: u128 = @bitCast(n);
        _.writeU128(buf, bits);
    }

    // ========================================================================
    // Writing (Floating point numbers)
    // ========================================================================

    /// Write an `f32` into a mutable byte slice.
    pub fn writeF32(buf: []u8, n: f32) {
        const bits: u32 = @bitCast(n);
        _.writeU32(buf, bits);
    }

    /// Write an `f64` into a mutable byte slice.
    pub fn writeF64(buf: []u8, n: f64) {
        const bits: u64 = @bitCast(n);
        _.writeU64(buf, bits);
    }
}

/// Alias for `Endian.Little`.
pub const LE: Endian = Endian.Little;
/// Alias for `Endian.Big`.
pub const BE: Endian = Endian.Big;
/// Same as the return value of `Endian.native()`.
pub const NATIVE_ENDIAN: Endian = Endian.Little;
/// Alias for `Endian.Big`.
pub const NETWORK_ENDIAN: Endian = Endian.Big;

// ============================================================================
// Streaming I/O Traits (1:1 parity with `endi::io::{ReadBytes, WriteBytes}`)
// ============================================================================

/// A trait for reading endian-encoded primitive values from a byte stream.
pub trait ReadBytes {
    /// Read a `u8`.
    fn readU8(*_, endian: Endian): u8 ! EndiError;
    /// Read a `u16`.
    fn readU16(*_, endian: Endian): u16 ! EndiError;
    /// Read a `u32`.
    fn readU32(*_, endian: Endian): u32 ! EndiError;
    /// Read a `u64`.
    fn readU64(*_, endian: Endian): u64 ! EndiError;
    /// Read a `u128`.
    fn readU128(*_, endian: Endian): u128 ! EndiError;

    /// Read an `i8`.
    fn readI8(*_, endian: Endian): i8 ! EndiError;
    /// Read an `i16`.
    fn readI16(*_, endian: Endian): i16 ! EndiError;
    /// Read an `i32`.
    fn readI32(*_, endian: Endian): i32 ! EndiError;
    /// Read an `i64`.
    fn readI64(*_, endian: Endian): i64 ! EndiError;
    /// Read an `i128`.
    fn readI128(*_, endian: Endian): i128 ! EndiError;

    /// Read an `f32`.
    fn readF32(*_, endian: Endian): f32 ! EndiError;
    /// Read an `f64`.
    fn readF64(*_, endian: Endian): f64 ! EndiError;
}

/// A trait for writing endian-encoded primitive values into a byte stream.
pub trait WriteBytes {
    /// Write a `u8`.
    fn writeU8(*_, endian: Endian, n: u8): ! EndiError;
    /// Write a `u16`.
    fn writeU16(*_, endian: Endian, n: u16): ! EndiError;
    /// Write a `u32`.
    fn writeU32(*_, endian: Endian, n: u32): ! EndiError;
    /// Write a `u64`.
    fn writeU64(*_, endian: Endian, n: u64): ! EndiError;
    /// Write a `u128`.
    fn writeU128(*_, endian: Endian, n: u128): ! EndiError;

    /// Write an `i8`.
    fn writeI8(*_, endian: Endian, n: i8): ! EndiError;
    /// Write an `i16`.
    fn writeI16(*_, endian: Endian, n: i16): ! EndiError;
    /// Write an `i32`.
    fn writeI32(*_, endian: Endian, n: i32): ! EndiError;
    /// Write an `i64`.
    fn writeI64(*_, endian: Endian, n: i64): ! EndiError;
    /// Write an `i128`.
    fn writeI128(*_, endian: Endian, n: i128): ! EndiError;

    /// Write an `f32`.
    fn writeF32(*_, endian: Endian, n: f32): ! EndiError;
    /// Write an `f64`.
    fn writeF64(*_, endian: Endian, n: f64): ! EndiError;
}

// ============================================================================
// Concrete Slice-Backed Reader & Writer
// ============================================================================

/// Cursor-based reader over a `[]const u8` slice implementing `ReadBytes`.
pub struct ByteReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): ByteReader {
        return ByteReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    fn take(*_, count: usize): []const u8 ! EndiError {
        if (_.pos + count > _.data.len) {
            return EndiError.UnexpectedEof;
        }
        const slice = _.data[_.pos.._.pos + count];
        _.pos += count;
        return slice;
    }

    pub fn readU8(*_, endian: Endian): u8 ! EndiError {
        const s = _.take(1)?;
        return endian.readU8(s);
    }

    pub fn readU16(*_, endian: Endian): u16 ! EndiError {
        const s = _.take(2)?;
        return endian.readU16(s);
    }

    pub fn readU32(*_, endian: Endian): u32 ! EndiError {
        const s = _.take(4)?;
        return endian.readU32(s);
    }

    pub fn readU64(*_, endian: Endian): u64 ! EndiError {
        const s = _.take(8)?;
        return endian.readU64(s);
    }

    pub fn readU128(*_, endian: Endian): u128 ! EndiError {
        const s = _.take(16)?;
        return endian.readU128(s);
    }

    pub fn readI8(*_, endian: Endian): i8 ! EndiError {
        const s = _.take(1)?;
        return endian.readI8(s);
    }

    pub fn readI16(*_, endian: Endian): i16 ! EndiError {
        const s = _.take(2)?;
        return endian.readI16(s);
    }

    pub fn readI32(*_, endian: Endian): i32 ! EndiError {
        const s = _.take(4)?;
        return endian.readI32(s);
    }

    pub fn readI64(*_, endian: Endian): i64 ! EndiError {
        const s = _.take(8)?;
        return endian.readI64(s);
    }

    pub fn readI128(*_, endian: Endian): i128 ! EndiError {
        const s = _.take(16)?;
        return endian.readI128(s);
    }

    pub fn readF32(*_, endian: Endian): f32 ! EndiError {
        const s = _.take(4)?;
        return endian.readF32(s);
    }

    pub fn readF64(*_, endian: Endian): f64 ! EndiError {
        const s = _.take(8)?;
        return endian.readF64(s);
    }
}

/// Cursor-based writer over a `[]u8` slice implementing `WriteBytes`.
pub struct ByteWriter {
    pub buf: []u8,
    pub pos: usize,

    pub static fn init(buf: []u8): ByteWriter {
        return ByteWriter { buf: buf, pos: 0 };
    }

    pub fn written(): []const u8 {
        return _.buf[0.._.pos];
    }

    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) return 0;
        return _.buf.len - _.pos;
    }

    fn reserve(*_, count: usize): []u8 ! EndiError {
        if (_.pos + count > _.buf.len) {
            return EndiError.BufferTooSmall;
        }
        const slice = _.buf[_.pos.._.pos + count];
        _.pos += count;
        return slice;
    }

    pub fn writeU8(*_, endian: Endian, n: u8): ! EndiError {
        const s = _.reserve(1)?;
        endian.writeU8(s, n);
    }

    pub fn writeU16(*_, endian: Endian, n: u16): ! EndiError {
        const s = _.reserve(2)?;
        endian.writeU16(s, n);
    }

    pub fn writeU32(*_, endian: Endian, n: u32): ! EndiError {
        const s = _.reserve(4)?;
        endian.writeU32(s, n);
    }

    pub fn writeU64(*_, endian: Endian, n: u64): ! EndiError {
        const s = _.reserve(8)?;
        endian.writeU64(s, n);
    }

    pub fn writeU128(*_, endian: Endian, n: u128): ! EndiError {
        const s = _.reserve(16)?;
        endian.writeU128(s, n);
    }

    pub fn writeI8(*_, endian: Endian, n: i8): ! EndiError {
        const s = _.reserve(1)?;
        endian.writeI8(s, n);
    }

    pub fn writeI16(*_, endian: Endian, n: i16): ! EndiError {
        const s = _.reserve(2)?;
        endian.writeI16(s, n);
    }

    pub fn writeI32(*_, endian: Endian, n: i32): ! EndiError {
        const s = _.reserve(4)?;
        endian.writeI32(s, n);
    }

    pub fn writeI64(*_, endian: Endian, n: i64): ! EndiError {
        const s = _.reserve(8)?;
        endian.writeI64(s, n);
    }

    pub fn writeI128(*_, endian: Endian, n: i128): ! EndiError {
        const s = _.reserve(16)?;
        endian.writeI128(s, n);
    }

    pub fn writeF32(*_, endian: Endian, n: f32): ! EndiError {
        const s = _.reserve(4)?;
        endian.writeF32(s, n);
    }

    pub fn writeF64(*_, endian: Endian, n: f64): ! EndiError {
        const s = _.reserve(8)?;
        endian.writeF64(s, n);
    }
}

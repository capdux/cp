// Source: crates.io/object (https://github.com/gimli-rs/object)
// Types for compile-time and run-time endianness mirroring `object::endian`.

import { Endianness } from "./common.cp";
import { Pod } from "./pod.cp";

const FEATURE_OBJECT_ENDIAN: bool = true;

/// Migrates `src/endian.rs::unsafe_impl_endian_pod!` macro for unaligned endian integer wrappers.
macro UnsafeImplEndianPod(target) {}

/// Swap the byte order of a `u16`.
pub fn bswap16(v: u16): u16 {
    return ((v & 0x00FF) << 8) | ((v >> 8) & 0x00FF);
}

/// Swap the byte order of a `u32`.
pub fn bswap32(v: u32): u32 {
    return ((v & 0x000000FF) << 24)
        | ((v & 0x0000FF00) << 8)
        | ((v >> 8) & 0x0000FF00)
        | ((v >> 24) & 0x000000FF);
}

/// Swap the byte order of a `u64`.
pub fn bswap64(v: u64): u64 {
    return ((v & 0x00000000000000FF) << 56)
        | ((v & 0x000000000000FF00) << 40)
        | ((v & 0x0000000000FF0000) << 24)
        | ((v & 0x00000000FF000000) << 8)
        | ((v >> 8) & 0x00000000FF000000)
        | ((v >> 24) & 0x0000000000FF0000)
        | ((v >> 40) & 0x000000000000FF00)
        | ((v >> 56) & 0x00000000000000FF);
}

/// Decode a `u16` from little-endian bytes.
pub fn u16FromLeBytes(b: [2]u8): u16 {
    return (b[0] as u16) | ((b[1] as u16) << 8);
}

/// Decode a `u16` from big-endian bytes.
pub fn u16FromBeBytes(b: [2]u8): u16 {
    return ((b[0] as u16) << 8) | (b[1] as u16);
}

/// Encode a `u16` into little-endian bytes.
pub fn u16ToLeBytes(v: u16): [2]u8 {
    const out: [2]u8 = [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8];
    return out;
}

/// Encode a `u16` into big-endian bytes.
pub fn u16ToBeBytes(v: u16): [2]u8 {
    const out: [2]u8 = [((v >> 8) & 0xFF) as u8, (v & 0xFF) as u8];
    return out;
}

/// Decode a `u32` from little-endian bytes.
pub fn u32FromLeBytes(b: [4]u8): u32 {
    return (b[0] as u32)
        | ((b[1] as u32) << 8)
        | ((b[2] as u32) << 16)
        | ((b[3] as u32) << 24);
}

/// Decode a `u32` from big-endian bytes.
pub fn u32FromBeBytes(b: [4]u8): u32 {
    return ((b[0] as u32) << 24)
        | ((b[1] as u32) << 16)
        | ((b[2] as u32) << 8)
        | (b[3] as u32);
}

/// Encode a `u32` into little-endian bytes.
pub fn u32ToLeBytes(v: u32): [4]u8 {
    const out: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    return out;
}

/// Encode a `u32` into big-endian bytes.
pub fn u32ToBeBytes(v: u32): [4]u8 {
    const out: [4]u8 = [
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
    return out;
}

/// Decode a `u64` from little-endian bytes.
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

/// Decode a `u64` from big-endian bytes.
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

/// Encode a `u64` into little-endian bytes.
pub fn u64ToLeBytes(v: u64): [8]u8 {
    const out: [8]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
    return out;
}

/// Encode a `u64` into big-endian bytes.
pub fn u64ToBeBytes(v: u64): [8]u8 {
    const out: [8]u8 = [
        ((v >> 56) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
    return out;
}

/// A trait for using an endianness specification.
///
/// Provides methods for converting between the specified endianness and
/// the native endianness of the target machine.
pub trait Endian {
    /// Return true for big-endian byte order.
    fn isBigEndian(): bool;

    /// Return true for little-endian byte order.
    fn isLittleEndian(): bool;

    /// Convert an unaligned unsigned 16-bit integer to native endian.
    fn readU16Bytes(n: [2]u8): u16;

    /// Convert an unaligned unsigned 32-bit integer to native endian.
    fn readU32Bytes(n: [4]u8): u32;

    /// Convert an unaligned unsigned 64-bit integer to native endian.
    fn readU64Bytes(n: [8]u8): u64;

    /// Convert an unaligned signed 16-bit integer to native endian.
    fn readI16Bytes(n: [2]u8): i16;

    /// Convert an unaligned signed 32-bit integer to native endian.
    fn readI32Bytes(n: [4]u8): i32;

    /// Convert an unaligned signed 64-bit integer to native endian.
    fn readI64Bytes(n: [8]u8): i64;

    /// Convert an unsigned 16-bit integer from native endian to unaligned bytes.
    fn writeU16Bytes(n: u16): [2]u8;

    /// Convert an unsigned 32-bit integer from native endian to unaligned bytes.
    fn writeU32Bytes(n: u32): [4]u8;

    /// Convert an unsigned 64-bit integer from native endian to unaligned bytes.
    fn writeU64Bytes(n: u64): [8]u8;

    /// Convert a signed 16-bit integer from native endian to unaligned bytes.
    fn writeI16Bytes(n: i16): [2]u8;

    /// Convert a signed 32-bit integer from native endian to unaligned bytes.
    fn writeI32Bytes(n: i32): [4]u8;

    /// Convert a signed 64-bit integer from native endian to unaligned bytes.
    fn writeI64Bytes(n: i64): [8]u8;
}

/// Compile-time little-endian marker type.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct LittleEndian {
    /// Zero-sized marker field.
    pub _marker: u8 = 0,

    /// Create a `LittleEndian` specification.
    pub static fn new(): LittleEndian {
        return LittleEndian { _marker: 0 };
    }
}

impl Endian for LittleEndian {
    fn isBigEndian(): bool { return false; }
    fn isLittleEndian(): bool { return true; }
    fn readU16Bytes(n: [2]u8): u16 { return u16FromLeBytes(n); }
    fn readU32Bytes(n: [4]u8): u32 { return u32FromLeBytes(n); }
    fn readU64Bytes(n: [8]u8): u64 { return u64FromLeBytes(n); }
    fn readI16Bytes(n: [2]u8): i16 { return u16FromLeBytes(n) as i16; }
    fn readI32Bytes(n: [4]u8): i32 { return u32FromLeBytes(n) as i32; }
    fn readI64Bytes(n: [8]u8): i64 { return u64FromLeBytes(n) as i64; }
    fn writeU16Bytes(n: u16): [2]u8 { return u16ToLeBytes(n); }
    fn writeU32Bytes(n: u32): [4]u8 { return u32ToLeBytes(n); }
    fn writeU64Bytes(n: u64): [8]u8 { return u64ToLeBytes(n); }
    fn writeI16Bytes(n: i16): [2]u8 { return u16ToLeBytes(n as u16); }
    fn writeI32Bytes(n: i32): [4]u8 { return u32ToLeBytes(n as u32); }
    fn writeI64Bytes(n: i64): [8]u8 { return u64ToLeBytes(n as u64); }
}

/// Compile-time big-endian marker type.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct BigEndian {
    /// Zero-sized marker field.
    pub _marker: u8 = 0,

    /// Create a `BigEndian` specification.
    pub static fn new(): BigEndian {
        return BigEndian { _marker: 0 };
    }
}

impl Endian for BigEndian {
    fn isBigEndian(): bool { return true; }
    fn isLittleEndian(): bool { return false; }
    fn readU16Bytes(n: [2]u8): u16 { return u16FromBeBytes(n); }
    fn readU32Bytes(n: [4]u8): u32 { return u32FromBeBytes(n); }
    fn readU64Bytes(n: [8]u8): u64 { return u64FromBeBytes(n); }
    fn readI16Bytes(n: [2]u8): i16 { return u16FromBeBytes(n) as i16; }
    fn readI32Bytes(n: [4]u8): i32 { return u32FromBeBytes(n) as i32; }
    fn readI64Bytes(n: [8]u8): i64 { return u64FromBeBytes(n) as i64; }
    fn writeU16Bytes(n: u16): [2]u8 { return u16ToBeBytes(n); }
    fn writeU32Bytes(n: u32): [4]u8 { return u32ToBeBytes(n); }
    fn writeU64Bytes(n: u64): [8]u8 { return u64ToBeBytes(n); }
    fn writeI16Bytes(n: i16): [2]u8 { return u16ToBeBytes(n as u16); }
    fn writeI32Bytes(n: i32): [4]u8 { return u32ToBeBytes(n as u32); }
    fn writeI64Bytes(n: i64): [8]u8 { return u64ToBeBytes(n as u64); }
}

/// Runtime endianness specification implementing `Endian`.
impl Endian for Endianness {
    fn isBigEndian(): bool { return _ == Endianness.Big; }
    fn isLittleEndian(): bool { return _ == Endianness.Little; }
    fn readU16Bytes(n: [2]u8): u16 {
        if (_ == Endianness.Big) { return u16FromBeBytes(n); }
        return u16FromLeBytes(n);
    }
    fn readU32Bytes(n: [4]u8): u32 {
        if (_ == Endianness.Big) { return u32FromBeBytes(n); }
        return u32FromLeBytes(n);
    }
    fn readU64Bytes(n: [8]u8): u64 {
        if (_ == Endianness.Big) { return u64FromBeBytes(n); }
        return u64FromLeBytes(n);
    }
    fn readI16Bytes(n: [2]u8): i16 {
        return _.readU16Bytes(n) as i16;
    }
    fn readI32Bytes(n: [4]u8): i32 {
        return _.readU32Bytes(n) as i32;
    }
    fn readI64Bytes(n: [8]u8): i64 {
        return _.readU64Bytes(n) as i64;
    }
    fn writeU16Bytes(n: u16): [2]u8 {
        if (_ == Endianness.Big) { return u16ToBeBytes(n); }
        return u16ToLeBytes(n);
    }
    fn writeU32Bytes(n: u32): [4]u8 {
        if (_ == Endianness.Big) { return u32ToBeBytes(n); }
        return u32ToLeBytes(n);
    }
    fn writeU64Bytes(n: u64): [8]u8 {
        if (_ == Endianness.Big) { return u64ToBeBytes(n); }
        return u64ToLeBytes(n);
    }
    fn writeI16Bytes(n: i16): [2]u8 {
        return _.writeU16Bytes(n as u16);
    }
    fn writeI32Bytes(n: i32): [4]u8 {
        return _.writeU32Bytes(n as u32);
    }
    fn writeI64Bytes(n: i64): [8]u8 {
        return _.writeU64Bytes(n as u64);
    }
}

/// An unaligned 16-bit unsigned integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U16Bytes {
    /// Raw byte storage.
    pub bytes: [2]u8 = [0, 0],

    /// Construct from a native `u16` using the given endianness.
    pub static fn new(e: Endianness, n: u16): U16Bytes {
        const b: [2]u8 = e.writeU16Bytes(n);
        return U16Bytes { bytes: b };
    }

    /// Construct from raw bytes.
    pub static fn fromBytes(b: [2]u8): U16Bytes {
        return U16Bytes { bytes: b };
    }

    /// Read as a native `u16` using the given endianness.
    pub fn get(e: Endianness): u16 {
        return e.readU16Bytes(_.bytes);
    }

    /// Set from a native `u16` using the given endianness.
    pub fn set(*_, e: Endianness, n: u16) {
        _.bytes = e.writeU16Bytes(n);
    }
}

impl Pod for U16Bytes {
    fn podSize(): usize { return 2; }
    fn podAlign(): usize { return 1; }
}

/// An unaligned 32-bit unsigned integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U32Bytes {
    /// Raw byte storage.
    pub bytes: [4]u8 = [0, 0, 0, 0],

    /// Construct from a native `u32` using the given endianness.
    pub static fn new(e: Endianness, n: u32): U32Bytes {
        const b: [4]u8 = e.writeU32Bytes(n);
        return U32Bytes { bytes: b };
    }

    /// Construct from raw bytes.
    pub static fn fromBytes(b: [4]u8): U32Bytes {
        return U32Bytes { bytes: b };
    }

    /// Read as a native `u32` using the given endianness.
    pub fn get(e: Endianness): u32 {
        return e.readU32Bytes(_.bytes);
    }

    /// Set from a native `u32` using the given endianness.
    pub fn set(*_, e: Endianness, n: u32) {
        _.bytes = e.writeU32Bytes(n);
    }
}

impl Pod for U32Bytes {
    fn podSize(): usize { return 4; }
    fn podAlign(): usize { return 1; }
}

/// An unaligned 64-bit unsigned integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U64Bytes {
    /// Raw byte storage.
    pub bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],

    /// Construct from a native `u64` using the given endianness.
    pub static fn new(e: Endianness, n: u64): U64Bytes {
        const b: [8]u8 = e.writeU64Bytes(n);
        return U64Bytes { bytes: b };
    }

    /// Construct from raw bytes.
    pub static fn fromBytes(b: [8]u8): U64Bytes {
        return U64Bytes { bytes: b };
    }

    /// Read as a native `u64` using the given endianness.
    pub fn get(e: Endianness): u64 {
        return e.readU64Bytes(_.bytes);
    }

    /// Set from a native `u64` using the given endianness.
    pub fn set(*_, e: Endianness, n: u64) {
        _.bytes = e.writeU64Bytes(n);
    }
}

impl Pod for U64Bytes {
    fn podSize(): usize { return 8; }
    fn podAlign(): usize { return 1; }
}

/// An unaligned 16-bit signed integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I16Bytes {
    /// Raw byte storage.
    pub bytes: [2]u8 = [0, 0],

    /// Construct from a native `i16` using the given endianness.
    pub static fn new(e: Endianness, n: i16): I16Bytes {
        const b: [2]u8 = e.writeI16Bytes(n);
        return I16Bytes { bytes: b };
    }

    /// Read as a native `i16` using the given endianness.
    pub fn get(e: Endianness): i16 {
        return e.readI16Bytes(_.bytes);
    }

    /// Set from a native `i16` using the given endianness.
    pub fn set(*_, e: Endianness, n: i16) {
        _.bytes = e.writeI16Bytes(n);
    }
}

impl Pod for I16Bytes {
    fn podSize(): usize { return 2; }
    fn podAlign(): usize { return 1; }
}

/// An unaligned 32-bit signed integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I32Bytes {
    /// Raw byte storage.
    pub bytes: [4]u8 = [0, 0, 0, 0],

    /// Construct from a native `i32` using the given endianness.
    pub static fn new(e: Endianness, n: i32): I32Bytes {
        const b: [4]u8 = e.writeI32Bytes(n);
        return I32Bytes { bytes: b };
    }

    /// Read as a native `i32` using the given endianness.
    pub fn get(e: Endianness): i32 {
        return e.readI32Bytes(_.bytes);
    }

    /// Set from a native `i32` using the given endianness.
    pub fn set(*_, e: Endianness, n: i32) {
        _.bytes = e.writeI32Bytes(n);
    }
}

impl Pod for I32Bytes {
    fn podSize(): usize { return 4; }
    fn podAlign(): usize { return 1; }
}

/// An unaligned 64-bit signed integer with explicit byte order.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I64Bytes {
    /// Raw byte storage.
    pub bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],

    /// Construct from a native `i64` using the given endianness.
    pub static fn new(e: Endianness, n: i64): I64Bytes {
        const b: [8]u8 = e.writeI64Bytes(n);
        return I64Bytes { bytes: b };
    }

    /// Read as a native `i64` using the given endianness.
    pub fn get(e: Endianness): i64 {
        return e.readI64Bytes(_.bytes);
    }

    /// Set from a native `i64` using the given endianness.
    pub fn set(*_, e: Endianness, n: i64) {
        _.bytes = e.writeI64Bytes(n);
    }
}

impl Pod for I64Bytes {
    fn podSize(): usize { return 8; }
    fn podAlign(): usize { return 1; }
}

/// Aligned 16-bit unsigned integer with explicit byte order (`U16`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U16 {
    /// Raw byte storage.
    pub bytes: [2]u8 = [0, 0],

    /// Construct from a native `u16`.
    pub static fn new(e: Endianness, n: u16): U16 {
        const b: [2]u8 = e.writeU16Bytes(n);
        return U16 { bytes: b };
    }
    /// Read as a native `u16`.
    pub fn get(e: Endianness): u16 { return e.readU16Bytes(_.bytes); }
    /// Set from a native `u16`.
    pub fn set(*_, e: Endianness, n: u16) { _.bytes = e.writeU16Bytes(n); }
}

/// Aligned 32-bit unsigned integer with explicit byte order (`U32`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U32 {
    /// Raw byte storage.
    pub bytes: [4]u8 = [0, 0, 0, 0],

    /// Construct from a native `u32`.
    pub static fn new(e: Endianness, n: u32): U32 {
        const b: [4]u8 = e.writeU32Bytes(n);
        return U32 { bytes: b };
    }
    /// Read as a native `u32`.
    pub fn get(e: Endianness): u32 { return e.readU32Bytes(_.bytes); }
    /// Set from a native `u32`.
    pub fn set(*_, e: Endianness, n: u32) { _.bytes = e.writeU32Bytes(n); }
}

/// Aligned 64-bit unsigned integer with explicit byte order (`U64`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct U64 {
    /// Raw byte storage.
    pub bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],

    /// Construct from a native `u64`.
    pub static fn new(e: Endianness, n: u64): U64 {
        const b: [8]u8 = e.writeU64Bytes(n);
        return U64 { bytes: b };
    }
    /// Read as a native `u64`.
    pub fn get(e: Endianness): u64 { return e.readU64Bytes(_.bytes); }
    /// Set from a native `u64`.
    pub fn set(*_, e: Endianness, n: u64) { _.bytes = e.writeU64Bytes(n); }
}

/// Aligned 16-bit signed integer with explicit byte order (`I16`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I16 {
    /// Raw byte storage.
    pub bytes: [2]u8 = [0, 0],

    /// Construct from a native `i16`.
    pub static fn new(e: Endianness, n: i16): I16 {
        const b: [2]u8 = e.writeI16Bytes(n);
        return I16 { bytes: b };
    }
    /// Read as a native `i16`.
    pub fn get(e: Endianness): i16 { return e.readI16Bytes(_.bytes); }
    /// Set from a native `i16`.
    pub fn set(*_, e: Endianness, n: i16) { _.bytes = e.writeI16Bytes(n); }
}

/// Aligned 32-bit signed integer with explicit byte order (`I32`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I32 {
    /// Raw byte storage.
    pub bytes: [4]u8 = [0, 0, 0, 0],

    /// Construct from a native `i32`.
    pub static fn new(e: Endianness, n: i32): I32 {
        const b: [4]u8 = e.writeI32Bytes(n);
        return I32 { bytes: b };
    }
    /// Read as a native `i32`.
    pub fn get(e: Endianness): i32 { return e.readI32Bytes(_.bytes); }
    /// Set from a native `i32`.
    pub fn set(*_, e: Endianness, n: i32) { _.bytes = e.writeI32Bytes(n); }
}

/// Aligned 64-bit signed integer with explicit byte order (`I64`).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct I64 {
    /// Raw byte storage.
    pub bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],

    /// Construct from a native `i64`.
    pub static fn new(e: Endianness, n: i64): I64 {
        const b: [8]u8 = e.writeI64Bytes(n);
        return I64 { bytes: b };
    }
    /// Read as a native `i64`.
    pub fn get(e: Endianness): i64 { return e.readI64Bytes(_.bytes); }
    /// Set from a native `i64`.
    pub fn set(*_, e: Endianness, n: i64) { _.bytes = e.writeI64Bytes(n); }
}

// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Unaligned endian-aware signed integer (`I16`, `I32`, `I64`, `I128`) and
// floating-point (`F32`, `F64`) wrappers.
// Mirrors `zerocopy/src/byteorder.rs` (Part 3: signed & float unaligned wrappers).

import { DstLayout } from "./layout.cp";
import {
    KnownLayout,
    Immutable,
    TryFromBytes,
    FromZeros,
    FromBytes,
    IntoBytes,
    Unaligned,
} from "./traits_core.cp";
import { EndianKind, BigEndian, LittleEndian } from "./byteorder_core.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_FLOAT_NIGHTLY: bool = true;

// ============================================================================
// Big-endian signed unaligned wrappers: BigEndianI16..I128
// ============================================================================

/// A 16-bit signed integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::I16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianI16 {
    pub bytes: [2]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianI16 {
        const b: [2]u8 = [0, 0];
        return BigEndianI16 { bytes: b };
    }

    /// Minimum representable value (`-32768`).
    pub static fn minValue(): BigEndianI16 {
        const b: [2]u8 = [0x80, 0x00];
        return BigEndianI16 { bytes: b };
    }

    /// Maximum representable value (`32767`).
    pub static fn maxValue(): BigEndianI16 {
        const b: [2]u8 = [0x7F, 0xFF];
        return BigEndianI16 { bytes: b };
    }

    /// Constructs a `BigEndianI16` from a host `i16`.
    pub static fn new(n: i16): BigEndianI16 {
        const raw: u16 = @bitCast(n);
        const b: [2]u8 = [((raw >> 8) & 0xFF) as u8, (raw & 0xFF) as u8];
        return BigEndianI16 { bytes: b };
    }

    /// Parses a `BigEndianI16` from a byte slice of length `>= 2`.
    pub static fn fromBytes(buf: []const u8): BigEndianI16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return BigEndianI16 { bytes: b };
    }

    /// Returns the host `i16` value.
    pub fn get(): i16 {
        const raw: u16 = ((_.bytes[0] as u16) << 8) | (_.bytes[1] as u16);
        const res: i16 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i16`.
    pub fn set(*_, n: i16) {
        const raw: u16 = @bitCast(n);
        _.bytes[0] = ((raw >> 8) & 0xFF) as u8;
        _.bytes[1] = (raw & 0xFF) as u8;
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [2]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianI16): BigEndianI16 {
        return BigEndianI16.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianI16): BigEndianI16 {
        return BigEndianI16.new(_.get() -% rhs.get());
    }

    /// Converts to a `LittleEndianI16` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianI16 {
        return LittleEndianI16.new(_.get());
    }
}

impl KnownLayout for BigEndianI16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianI16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianI16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianI16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for BigEndianI16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 1); }
}
impl IntoBytes for BigEndianI16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}
impl Unaligned for BigEndianI16 { fn isUnalignedType(): bool { return true; } }

/// A 32-bit signed integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::I32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianI32 {
    pub bytes: [4]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianI32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return BigEndianI32 { bytes: b };
    }

    /// Minimum representable value (`i32::MIN`).
    pub static fn minValue(): BigEndianI32 {
        const b: [4]u8 = [0x80, 0x00, 0x00, 0x00];
        return BigEndianI32 { bytes: b };
    }

    /// Maximum representable value (`i32::MAX`).
    pub static fn maxValue(): BigEndianI32 {
        const b: [4]u8 = [0x7F, 0xFF, 0xFF, 0xFF];
        return BigEndianI32 { bytes: b };
    }

    /// Constructs a `BigEndianI32` from a host `i32`.
    pub static fn new(n: i32): BigEndianI32 {
        const raw: u32 = @bitCast(n);
        const b: [4]u8 = [
            ((raw >> 24) & 0xFF) as u8,
            ((raw >> 16) & 0xFF) as u8,
            ((raw >> 8) & 0xFF) as u8,
            (raw & 0xFF) as u8,
        ];
        return BigEndianI32 { bytes: b };
    }

    /// Parses a `BigEndianI32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): BigEndianI32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return BigEndianI32 { bytes: b };
    }

    /// Returns the host `i32` value.
    pub fn get(): i32 {
        const raw: u32 = ((_.bytes[0] as u32) << 24)
            | ((_.bytes[1] as u32) << 16)
            | ((_.bytes[2] as u32) << 8)
            | (_.bytes[3] as u32);
        const res: i32 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i32`.
    pub fn set(*_, n: i32) {
        const raw: u32 = @bitCast(n);
        _.bytes[0] = ((raw >> 24) & 0xFF) as u8;
        _.bytes[1] = ((raw >> 16) & 0xFF) as u8;
        _.bytes[2] = ((raw >> 8) & 0xFF) as u8;
        _.bytes[3] = (raw & 0xFF) as u8;
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianI32): BigEndianI32 {
        return BigEndianI32.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianI32): BigEndianI32 {
        return BigEndianI32.new(_.get() -% rhs.get());
    }

    /// Converts to a `LittleEndianI32` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianI32 {
        return LittleEndianI32.new(_.get());
    }
}

impl KnownLayout for BigEndianI32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianI32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianI32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianI32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for BigEndianI32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 1); }
}
impl IntoBytes for BigEndianI32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}
impl Unaligned for BigEndianI32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit signed integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::I64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianI64 {
    pub bytes: [8]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianI64 {
        const b: [8]u8 = [0; 8];
        return BigEndianI64 { bytes: b };
    }

    /// Constructs a `BigEndianI64` from a host `i64`.
    pub static fn new(n: i64): BigEndianI64 {
        const raw: u64 = @bitCast(n);
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[7 - i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return BigEndianI64 { bytes: b };
    }

    /// Parses a `BigEndianI64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): BigEndianI64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return BigEndianI64 { bytes: b };
    }

    /// Returns the host `i64` value.
    pub fn get(): i64 {
        let raw: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            raw = (raw << 8) | (_.bytes[i] as u64);
        }
        const res: i64 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i64`.
    pub fn set(*_, n: i64) {
        const raw: u64 = @bitCast(n);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[7 - i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianI64): BigEndianI64 {
        return BigEndianI64.new(_.get() +% rhs.get());
    }

    /// Converts to a `LittleEndianI64` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianI64 {
        return LittleEndianI64.new(_.get());
    }
}

impl KnownLayout for BigEndianI64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianI64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianI64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianI64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for BigEndianI64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 1); }
}
impl IntoBytes for BigEndianI64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}
impl Unaligned for BigEndianI64 { fn isUnalignedType(): bool { return true; } }

/// A 128-bit signed integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::I128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianI128 {
    pub bytes: [16]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianI128 {
        const b: [16]u8 = [0; 16];
        return BigEndianI128 { bytes: b };
    }

    /// Constructs a `BigEndianI128` from a host `i128`.
    pub static fn new(n: i128): BigEndianI128 {
        const raw: u128 = @bitCast(n);
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[15 - i] = ((raw >> ((i * 8) as u7)) & 0xFF) as u8;
        }
        return BigEndianI128 { bytes: b };
    }

    /// Returns the host `i128` value.
    pub fn get(): i128 {
        let raw: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            raw = (raw << 8) | (_.bytes[i] as u128);
        }
        const res: i128 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i128`.
    pub fn set(*_, n: i128) {
        const raw: u128 = @bitCast(n);
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.bytes[15 - i] = ((raw >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [16]u8 { return _.bytes; }
}

impl KnownLayout for BigEndianI128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianI128 { fn isImmutable(): bool { return true; } }
impl Unaligned for BigEndianI128 { fn isUnalignedType(): bool { return true; } }

// ============================================================================
// Little-endian signed unaligned wrappers: LittleEndianI16..I128
// ============================================================================

/// A 16-bit signed integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::I16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianI16 {
    pub bytes: [2]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianI16 {
        const b: [2]u8 = [0, 0];
        return LittleEndianI16 { bytes: b };
    }

    /// Constructs a `LittleEndianI16` from a host `i16`.
    pub static fn new(n: i16): LittleEndianI16 {
        const raw: u16 = @bitCast(n);
        const b: [2]u8 = [(raw & 0xFF) as u8, ((raw >> 8) & 0xFF) as u8];
        return LittleEndianI16 { bytes: b };
    }

    /// Parses a `LittleEndianI16` from a byte slice of length `>= 2`.
    pub static fn fromBytes(buf: []const u8): LittleEndianI16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return LittleEndianI16 { bytes: b };
    }

    /// Returns the host `i16` value.
    pub fn get(): i16 {
        const raw: u16 = (_.bytes[0] as u16) | ((_.bytes[1] as u16) << 8);
        const res: i16 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i16`.
    pub fn set(*_, n: i16) {
        const raw: u16 = @bitCast(n);
        _.bytes[0] = (raw & 0xFF) as u8;
        _.bytes[1] = ((raw >> 8) & 0xFF) as u8;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [2]u8 { return _.bytes; }

    /// Converts to a `BigEndianI16` with the same numeric value.
    pub fn toBigEndian(): BigEndianI16 {
        return BigEndianI16.new(_.get());
    }
}

impl KnownLayout for LittleEndianI16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianI16 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianI16 { fn isUnalignedType(): bool { return true; } }

/// A 32-bit signed integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::I32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianI32 {
    pub bytes: [4]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianI32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return LittleEndianI32 { bytes: b };
    }

    /// Constructs a `LittleEndianI32` from a host `i32`.
    pub static fn new(n: i32): LittleEndianI32 {
        const raw: u32 = @bitCast(n);
        const b: [4]u8 = [
            (raw & 0xFF) as u8,
            ((raw >> 8) & 0xFF) as u8,
            ((raw >> 16) & 0xFF) as u8,
            ((raw >> 24) & 0xFF) as u8,
        ];
        return LittleEndianI32 { bytes: b };
    }

    /// Parses a `LittleEndianI32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): LittleEndianI32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return LittleEndianI32 { bytes: b };
    }

    /// Returns the host `i32` value.
    pub fn get(): i32 {
        const raw: u32 = (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
        const res: i32 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i32`.
    pub fn set(*_, n: i32) {
        const raw: u32 = @bitCast(n);
        _.bytes[0] = (raw & 0xFF) as u8;
        _.bytes[1] = ((raw >> 8) & 0xFF) as u8;
        _.bytes[2] = ((raw >> 16) & 0xFF) as u8;
        _.bytes[3] = ((raw >> 24) & 0xFF) as u8;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }

    /// Converts to a `BigEndianI32` with the same numeric value.
    pub fn toBigEndian(): BigEndianI32 {
        return BigEndianI32.new(_.get());
    }
}

impl KnownLayout for LittleEndianI32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianI32 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianI32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit signed integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::I64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianI64 {
    pub bytes: [8]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianI64 {
        const b: [8]u8 = [0; 8];
        return LittleEndianI64 { bytes: b };
    }

    /// Constructs a `LittleEndianI64` from a host `i64`.
    pub static fn new(n: i64): LittleEndianI64 {
        const raw: u64 = @bitCast(n);
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return LittleEndianI64 { bytes: b };
    }

    /// Parses a `LittleEndianI64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): LittleEndianI64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return LittleEndianI64 { bytes: b };
    }

    /// Returns the host `i64` value.
    pub fn get(): i64 {
        let raw: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            raw = raw | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        const res: i64 = @bitCast(raw);
        return res;
    }

    /// Updates the stored value from a host `i64`.
    pub fn set(*_, n: i64) {
        const raw: u64 = @bitCast(n);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }

    /// Converts to a `BigEndianI64` with the same numeric value.
    pub fn toBigEndian(): BigEndianI64 {
        return BigEndianI64.new(_.get());
    }
}

impl KnownLayout for LittleEndianI64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianI64 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianI64 { fn isUnalignedType(): bool { return true; } }

/// A 128-bit signed integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::I128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianI128 {
    pub bytes: [16]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianI128 {
        const b: [16]u8 = [0; 16];
        return LittleEndianI128 { bytes: b };
    }

    /// Constructs a `LittleEndianI128` from a host `i128`.
    pub static fn new(n: i128): LittleEndianI128 {
        const raw: u128 = @bitCast(n);
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = ((raw >> ((i * 8) as u7)) & 0xFF) as u8;
        }
        return LittleEndianI128 { bytes: b };
    }

    /// Returns the host `i128` value.
    pub fn get(): i128 {
        let raw: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            raw = raw | ((_.bytes[i] as u128) << ((i * 8) as u7));
        }
        const res: i128 = @bitCast(raw);
        return res;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [16]u8 { return _.bytes; }
}

impl KnownLayout for LittleEndianI128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianI128 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianI128 { fn isUnalignedType(): bool { return true; } }

// ============================================================================
// Floating-point unaligned wrappers: BigEndianF32/F64, LittleEndianF32/F64
// ============================================================================

/// A 32-bit IEEE-754 float stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::F32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianF32 {
    pub bytes: [4]u8,

    /// Zero constant (`0.0`).
    pub static fn zero(): BigEndianF32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return BigEndianF32 { bytes: b };
    }

    /// Constructs a `BigEndianF32` from raw IEEE-754 `u32` bits.
    pub static fn fromBits(bits: u32): BigEndianF32 {
        const b: [4]u8 = [
            ((bits >> 24) & 0xFF) as u8,
            ((bits >> 16) & 0xFF) as u8,
            ((bits >> 8) & 0xFF) as u8,
            (bits & 0xFF) as u8,
        ];
        return BigEndianF32 { bytes: b };
    }

    /// Constructs a `BigEndianF32` from a host `f32`.
    pub static fn new(n: f32): BigEndianF32 {
        const bits: u32 = @bitCast(n);
        return BigEndianF32.fromBits(bits);
    }

    /// Parses a `BigEndianF32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): BigEndianF32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return BigEndianF32 { bytes: b };
    }

    /// Returns the raw IEEE-754 `u32` bit pattern.
    pub fn toBits(): u32 {
        return ((_.bytes[0] as u32) << 24)
            | ((_.bytes[1] as u32) << 16)
            | ((_.bytes[2] as u32) << 8)
            | (_.bytes[3] as u32);
    }

    /// Returns the host `f32` value.
    pub fn get(): f32 {
        const bits = _.toBits();
        const res: f32 = @bitCast(bits);
        return res;
    }

    /// Updates the stored value from a host `f32`.
    pub fn set(*_, n: f32) {
        const bits: u32 = @bitCast(n);
        _.bytes[0] = ((bits >> 24) & 0xFF) as u8;
        _.bytes[1] = ((bits >> 16) & 0xFF) as u8;
        _.bytes[2] = ((bits >> 8) & 0xFF) as u8;
        _.bytes[3] = (bits & 0xFF) as u8;
    }

    /// Returns `true` if the stored float is NaN.
    pub fn isNan(): bool {
        const bits = _.toBits();
        return ((bits & 0x7F800000) == 0x7F800000) && ((bits & 0x007FFFFF) != 0);
    }

    /// Returns `true` if the stored float is positive or negative infinity.
    pub fn isInfinite(): bool {
        const bits = _.toBits();
        return (bits & 0x7FFFFFFF) == 0x7F800000;
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }
}

impl KnownLayout for BigEndianF32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianF32 { fn isImmutable(): bool { return true; } }
impl Unaligned for BigEndianF32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit IEEE-754 float stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::F64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianF64 {
    pub bytes: [8]u8,

    /// Zero constant (`0.0`).
    pub static fn zero(): BigEndianF64 {
        const b: [8]u8 = [0; 8];
        return BigEndianF64 { bytes: b };
    }

    /// Constructs a `BigEndianF64` from raw IEEE-754 `u64` bits.
    pub static fn fromBits(bits: u64): BigEndianF64 {
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[7 - i] = ((bits >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return BigEndianF64 { bytes: b };
    }

    /// Constructs a `BigEndianF64` from a host `f64`.
    pub static fn new(n: f64): BigEndianF64 {
        const bits: u64 = @bitCast(n);
        return BigEndianF64.fromBits(bits);
    }

    /// Parses a `BigEndianF64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): BigEndianF64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return BigEndianF64 { bytes: b };
    }

    /// Returns the raw IEEE-754 `u64` bit pattern.
    pub fn toBits(): u64 {
        let bits: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            bits = (bits << 8) | (_.bytes[i] as u64);
        }
        return bits;
    }

    /// Returns the host `f64` value.
    pub fn get(): f64 {
        const bits = _.toBits();
        const res: f64 = @bitCast(bits);
        return res;
    }

    /// Updates the stored value from a host `f64`.
    pub fn set(*_, n: f64) {
        const bits: u64 = @bitCast(n);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[7 - i] = ((bits >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }
}

impl KnownLayout for BigEndianF64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianF64 { fn isImmutable(): bool { return true; } }
impl Unaligned for BigEndianF64 { fn isUnalignedType(): bool { return true; } }

/// A 32-bit IEEE-754 float stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::F32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianF32 {
    pub bytes: [4]u8,

    /// Zero constant (`0.0`).
    pub static fn zero(): LittleEndianF32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return LittleEndianF32 { bytes: b };
    }

    /// Constructs a `LittleEndianF32` from raw IEEE-754 `u32` bits.
    pub static fn fromBits(bits: u32): LittleEndianF32 {
        const b: [4]u8 = [
            (bits & 0xFF) as u8,
            ((bits >> 8) & 0xFF) as u8,
            ((bits >> 16) & 0xFF) as u8,
            ((bits >> 24) & 0xFF) as u8,
        ];
        return LittleEndianF32 { bytes: b };
    }

    /// Constructs a `LittleEndianF32` from a host `f32`.
    pub static fn new(n: f32): LittleEndianF32 {
        const bits: u32 = @bitCast(n);
        return LittleEndianF32.fromBits(bits);
    }

    /// Parses a `LittleEndianF32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): LittleEndianF32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return LittleEndianF32 { bytes: b };
    }

    /// Returns the raw IEEE-754 `u32` bit pattern.
    pub fn toBits(): u32 {
        return (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
    }

    /// Returns the host `f32` value.
    pub fn get(): f32 {
        const bits = _.toBits();
        const res: f32 = @bitCast(bits);
        return res;
    }

    /// Updates the stored value from a host `f32`.
    pub fn set(*_, n: f32) {
        const bits: u32 = @bitCast(n);
        _.bytes[0] = (bits & 0xFF) as u8;
        _.bytes[1] = ((bits >> 8) & 0xFF) as u8;
        _.bytes[2] = ((bits >> 16) & 0xFF) as u8;
        _.bytes[3] = ((bits >> 24) & 0xFF) as u8;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }
}

impl KnownLayout for LittleEndianF32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianF32 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianF32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit IEEE-754 float stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::F64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianF64 {
    pub bytes: [8]u8,

    /// Zero constant (`0.0`).
    pub static fn zero(): LittleEndianF64 {
        const b: [8]u8 = [0; 8];
        return LittleEndianF64 { bytes: b };
    }

    /// Constructs a `LittleEndianF64` from raw IEEE-754 `u64` bits.
    pub static fn fromBits(bits: u64): LittleEndianF64 {
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((bits >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return LittleEndianF64 { bytes: b };
    }

    /// Constructs a `LittleEndianF64` from a host `f64`.
    pub static fn new(n: f64): LittleEndianF64 {
        const bits: u64 = @bitCast(n);
        return LittleEndianF64.fromBits(bits);
    }

    /// Parses a `LittleEndianF64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): LittleEndianF64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return LittleEndianF64 { bytes: b };
    }

    /// Returns the raw IEEE-754 `u64` bit pattern.
    pub fn toBits(): u64 {
        let bits: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            bits = bits | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        return bits;
    }

    /// Returns the host `f64` value.
    pub fn get(): f64 {
        const bits = _.toBits();
        const res: f64 = @bitCast(bits);
        return res;
    }

    /// Updates the stored value from a host `f64`.
    pub fn set(*_, n: f64) {
        const bits: u64 = @bitCast(n);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((bits >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }
}

impl KnownLayout for LittleEndianF64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianF64 { fn isImmutable(): bool { return true; } }
impl Unaligned for LittleEndianF64 { fn isUnalignedType(): bool { return true; } }

// --- NativeEndian & NetworkEndian aliases + dynamic-endian I16/I32/I64/I128/F32/F64 ---

pub type NetworkEndianI16 = BigEndianI16;
pub type NetworkEndianI32 = BigEndianI32;
pub type NetworkEndianI64 = BigEndianI64;
pub type NetworkEndianI128 = BigEndianI128;
pub type NetworkEndianF32 = BigEndianF32;
pub type NetworkEndianF64 = BigEndianF64;

pub type NativeEndianI16 = LittleEndianI16;
pub type NativeEndianI32 = LittleEndianI32;
pub type NativeEndianI64 = LittleEndianI64;
pub type NativeEndianI128 = LittleEndianI128;
pub type NativeEndianF32 = LittleEndianF32;
pub type NativeEndianF64 = LittleEndianF64;

/// Dynamic-endianness unaligned `I16` wrapper (`zerocopy::byteorder::I16<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct I16 {
    pub bytes: [2]u8,
    pub endian: EndianKind,

    pub static fn new(n: i16, endian: EndianKind): I16 {
        if (endian == EndianKind.Big) { return I16 { bytes: BigEndianI16.new(n).bytes, endian: endian }; }
        return I16 { bytes: LittleEndianI16.new(n).bytes, endian: endian };
    }
    pub fn get(): i16 {
        if (_.endian == EndianKind.Big) { const v = BigEndianI16 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianI16 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [2]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `I32` wrapper (`zerocopy::byteorder::I32<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct I32 {
    pub bytes: [4]u8,
    pub endian: EndianKind,

    pub static fn new(n: i32, endian: EndianKind): I32 {
        if (endian == EndianKind.Big) { return I32 { bytes: BigEndianI32.new(n).bytes, endian: endian }; }
        return I32 { bytes: LittleEndianI32.new(n).bytes, endian: endian };
    }
    pub fn get(): i32 {
        if (_.endian == EndianKind.Big) { const v = BigEndianI32 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianI32 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [4]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `I64` wrapper (`zerocopy::byteorder::I64<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct I64 {
    pub bytes: [8]u8,
    pub endian: EndianKind,

    pub static fn new(n: i64, endian: EndianKind): I64 {
        if (endian == EndianKind.Big) { return I64 { bytes: BigEndianI64.new(n).bytes, endian: endian }; }
        return I64 { bytes: LittleEndianI64.new(n).bytes, endian: endian };
    }
    pub fn get(): i64 {
        if (_.endian == EndianKind.Big) { const v = BigEndianI64 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianI64 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [8]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `I128` wrapper (`zerocopy::byteorder::I128<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct I128 {
    pub bytes: [16]u8,
    pub endian: EndianKind,

    pub static fn new(n: i128, endian: EndianKind): I128 {
        if (endian == EndianKind.Big) { return I128 { bytes: BigEndianI128.new(n).bytes, endian: endian }; }
        return I128 { bytes: LittleEndianI128.new(n).bytes, endian: endian };
    }
    pub fn get(): i128 {
        if (_.endian == EndianKind.Big) { const v = BigEndianI128 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianI128 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [16]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `F32` wrapper (`zerocopy::byteorder::F32<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct F32 {
    pub bytes: [4]u8,
    pub endian: EndianKind,

    pub static fn new(n: f32, endian: EndianKind): F32 {
        if (endian == EndianKind.Big) { return F32 { bytes: BigEndianF32.new(n).bytes, endian: endian }; }
        return F32 { bytes: LittleEndianF32.new(n).bytes, endian: endian };
    }
    pub fn get(): f32 {
        if (_.endian == EndianKind.Big) { const v = BigEndianF32 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianF32 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [4]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `F64` wrapper (`zerocopy::byteorder::F64<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct F64 {
    pub bytes: [8]u8,
    pub endian: EndianKind,

    pub static fn new(n: f64, endian: EndianKind): F64 {
        if (endian == EndianKind.Big) { return F64 { bytes: BigEndianF64.new(n).bytes, endian: endian }; }
        return F64 { bytes: LittleEndianF64.new(n).bytes, endian: endian };
    }
    pub fn get(): f64 {
        if (_.endian == EndianKind.Big) { const v = BigEndianF64 { bytes: _.bytes }; return v.get(); }
        const v = LittleEndianF64 { bytes: _.bytes };
        return v.get();
    }
    pub fn toBytes(): [8]u8 { return _.bytes; }
}

/// Feature-gated helper verifying float-nightly byteorder wrappers.
@cfg(FEATURE_FLOAT_NIGHTLY)
pub fn byteorderFloatWrappersEnabled(): bool {
    return true;
}

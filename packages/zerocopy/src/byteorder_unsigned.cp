// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Unaligned endian-aware unsigned integer wrappers (`U16`, `U32`, `U64`, `U128`).
// Mirrors `zerocopy/src/byteorder.rs` (Part 2: big_endian / little_endian / native_endian / network_endian unsigned types).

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

// ============================================================================
// Big-endian unsigned unaligned wrappers: BigEndianU16..U128
// ============================================================================

/// A 16-bit unsigned integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::U16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianU16 {
    pub bytes: [2]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianU16 {
        const b: [2]u8 = [0, 0];
        return BigEndianU16 { bytes: b };
    }

    /// Maximum representable value (`0xFFFF`).
    pub static fn maxValue(): BigEndianU16 {
        const b: [2]u8 = [0xFF, 0xFF];
        return BigEndianU16 { bytes: b };
    }

    /// Constructs a `BigEndianU16` from a host `u16`.
    pub static fn new(n: u16): BigEndianU16 {
        const b: [2]u8 = [((n >> 8) & 0xFF) as u8, (n & 0xFF) as u8];
        return BigEndianU16 { bytes: b };
    }

    /// Constructs a `BigEndianU16` from raw bytes `[2]u8`.
    pub static fn fromBytesArray(raw: [2]u8): BigEndianU16 {
        return BigEndianU16 { bytes: raw };
    }

    /// Parses a `BigEndianU16` from a byte slice of length `>= 2`.
    pub static fn fromBytes(buf: []const u8): BigEndianU16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return BigEndianU16 { bytes: b };
    }

    /// Returns the host `u16` value.
    pub fn get(): u16 {
        return ((_.bytes[0] as u16) << 8) | (_.bytes[1] as u16);
    }

    /// Updates the stored value from a host `u16`.
    pub fn set(*_, n: u16) {
        _.bytes[0] = ((n >> 8) & 0xFF) as u8;
        _.bytes[1] = (n & 0xFF) as u8;
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [2]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianU16): BigEndianU16 {
        return BigEndianU16.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianU16): BigEndianU16 {
        return BigEndianU16.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: BigEndianU16): BigEndianU16 {
        return BigEndianU16.new(_.get() *% rhs.get());
    }

    /// Bitwise AND.
    pub fn bitAnd(rhs: BigEndianU16): BigEndianU16 {
        const b: [2]u8 = [_.bytes[0] & rhs.bytes[0], _.bytes[1] & rhs.bytes[1]];
        return BigEndianU16 { bytes: b };
    }

    /// Bitwise OR.
    pub fn bitOr(rhs: BigEndianU16): BigEndianU16 {
        const b: [2]u8 = [_.bytes[0] | rhs.bytes[0], _.bytes[1] | rhs.bytes[1]];
        return BigEndianU16 { bytes: b };
    }

    /// Bitwise XOR.
    pub fn bitXor(rhs: BigEndianU16): BigEndianU16 {
        const b: [2]u8 = [_.bytes[0] ^ rhs.bytes[0], _.bytes[1] ^ rhs.bytes[1]];
        return BigEndianU16 { bytes: b };
    }

    /// Swaps byte order and returns a `LittleEndianU16` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianU16 {
        return LittleEndianU16.new(_.get());
    }
}

impl KnownLayout for BigEndianU16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianU16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianU16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianU16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for BigEndianU16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 1); }
}
impl IntoBytes for BigEndianU16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}
impl Unaligned for BigEndianU16 { fn isUnalignedType(): bool { return true; } }

/// A 32-bit unsigned integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::U32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianU32 {
    pub bytes: [4]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianU32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return BigEndianU32 { bytes: b };
    }

    /// Maximum representable value (`0xFFFFFFFF`).
    pub static fn maxValue(): BigEndianU32 {
        const b: [4]u8 = [0xFF, 0xFF, 0xFF, 0xFF];
        return BigEndianU32 { bytes: b };
    }

    /// Constructs a `BigEndianU32` from a host `u32`.
    pub static fn new(n: u32): BigEndianU32 {
        const b: [4]u8 = [
            ((n >> 24) & 0xFF) as u8,
            ((n >> 16) & 0xFF) as u8,
            ((n >> 8) & 0xFF) as u8,
            (n & 0xFF) as u8,
        ];
        return BigEndianU32 { bytes: b };
    }

    /// Constructs a `BigEndianU32` from raw bytes `[4]u8`.
    pub static fn fromBytesArray(raw: [4]u8): BigEndianU32 {
        return BigEndianU32 { bytes: raw };
    }

    /// Parses a `BigEndianU32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): BigEndianU32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return BigEndianU32 { bytes: b };
    }

    /// Returns the host `u32` value.
    pub fn get(): u32 {
        return ((_.bytes[0] as u32) << 24)
            | ((_.bytes[1] as u32) << 16)
            | ((_.bytes[2] as u32) << 8)
            | (_.bytes[3] as u32);
    }

    /// Updates the stored value from a host `u32`.
    pub fn set(*_, n: u32) {
        _.bytes[0] = ((n >> 24) & 0xFF) as u8;
        _.bytes[1] = ((n >> 16) & 0xFF) as u8;
        _.bytes[2] = ((n >> 8) & 0xFF) as u8;
        _.bytes[3] = (n & 0xFF) as u8;
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianU32): BigEndianU32 {
        return BigEndianU32.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianU32): BigEndianU32 {
        return BigEndianU32.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: BigEndianU32): BigEndianU32 {
        return BigEndianU32.new(_.get() *% rhs.get());
    }

    /// Bitwise AND.
    pub fn bitAnd(rhs: BigEndianU32): BigEndianU32 {
        const b: [4]u8 = [
            _.bytes[0] & rhs.bytes[0],
            _.bytes[1] & rhs.bytes[1],
            _.bytes[2] & rhs.bytes[2],
            _.bytes[3] & rhs.bytes[3],
        ];
        return BigEndianU32 { bytes: b };
    }

    /// Bitwise OR.
    pub fn bitOr(rhs: BigEndianU32): BigEndianU32 {
        const b: [4]u8 = [
            _.bytes[0] | rhs.bytes[0],
            _.bytes[1] | rhs.bytes[1],
            _.bytes[2] | rhs.bytes[2],
            _.bytes[3] | rhs.bytes[3],
        ];
        return BigEndianU32 { bytes: b };
    }

    /// Bitwise XOR.
    pub fn bitXor(rhs: BigEndianU32): BigEndianU32 {
        const b: [4]u8 = [
            _.bytes[0] ^ rhs.bytes[0],
            _.bytes[1] ^ rhs.bytes[1],
            _.bytes[2] ^ rhs.bytes[2],
            _.bytes[3] ^ rhs.bytes[3],
        ];
        return BigEndianU32 { bytes: b };
    }

    /// Converts to a `LittleEndianU32` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianU32 {
        return LittleEndianU32.new(_.get());
    }
}

impl KnownLayout for BigEndianU32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianU32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianU32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianU32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for BigEndianU32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 1); }
}
impl IntoBytes for BigEndianU32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}
impl Unaligned for BigEndianU32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit unsigned integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::U64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianU64 {
    pub bytes: [8]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianU64 {
        const b: [8]u8 = [0; 8];
        return BigEndianU64 { bytes: b };
    }

    /// Maximum representable value (`0xFFFFFFFFFFFFFFFF`).
    pub static fn maxValue(): BigEndianU64 {
        const b: [8]u8 = [0xFF; 8];
        return BigEndianU64 { bytes: b };
    }

    /// Constructs a `BigEndianU64` from a host `u64`.
    pub static fn new(n: u64): BigEndianU64 {
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[7 - i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return BigEndianU64 { bytes: b };
    }

    /// Constructs a `BigEndianU64` from raw bytes `[8]u8`.
    pub static fn fromBytesArray(raw: [8]u8): BigEndianU64 {
        return BigEndianU64 { bytes: raw };
    }

    /// Parses a `BigEndianU64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): BigEndianU64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return BigEndianU64 { bytes: b };
    }

    /// Returns the host `u64` value.
    pub fn get(): u64 {
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = (v << 8) | (_.bytes[i] as u64);
        }
        return v;
    }

    /// Updates the stored value from a host `u64`.
    pub fn set(*_, n: u64) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[7 - i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianU64): BigEndianU64 {
        return BigEndianU64.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianU64): BigEndianU64 {
        return BigEndianU64.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: BigEndianU64): BigEndianU64 {
        return BigEndianU64.new(_.get() *% rhs.get());
    }

    /// Converts to a `LittleEndianU64` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianU64 {
        return LittleEndianU64.new(_.get());
    }
}

impl KnownLayout for BigEndianU64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianU64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianU64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianU64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for BigEndianU64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 1); }
}
impl IntoBytes for BigEndianU64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}
impl Unaligned for BigEndianU64 { fn isUnalignedType(): bool { return true; } }

/// A 128-bit unsigned integer stored in big-endian byte order with alignment 1
/// (`zerocopy::byteorder::big_endian::U128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndianU128 {
    pub bytes: [16]u8,

    /// Zero constant (`0`).
    pub static fn zero(): BigEndianU128 {
        const b: [16]u8 = [0; 16];
        return BigEndianU128 { bytes: b };
    }

    /// Maximum representable value (`u128::MAX`).
    pub static fn maxValue(): BigEndianU128 {
        const b: [16]u8 = [0xFF; 16];
        return BigEndianU128 { bytes: b };
    }

    /// Constructs a `BigEndianU128` from a host `u128`.
    pub static fn new(n: u128): BigEndianU128 {
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[15 - i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
        return BigEndianU128 { bytes: b };
    }

    /// Parses a `BigEndianU128` from a byte slice of length `>= 16`.
    pub static fn fromBytes(buf: []const u8): BigEndianU128? {
        if (buf.len < 16) { return null; }
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = buf[i];
        }
        return BigEndianU128 { bytes: b };
    }

    /// Returns the host `u128` value.
    pub fn get(): u128 {
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            v = (v << 8) | (_.bytes[i] as u128);
        }
        return v;
    }

    /// Updates the stored value from a host `u128`.
    pub fn set(*_, n: u128) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.bytes[15 - i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    /// Returns the raw big-endian byte array.
    pub fn toBytes(): [16]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: BigEndianU128): BigEndianU128 {
        return BigEndianU128.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: BigEndianU128): BigEndianU128 {
        return BigEndianU128.new(_.get() -% rhs.get());
    }

    /// Converts to a `LittleEndianU128` with the same numeric value.
    pub fn toLittleEndian(): LittleEndianU128 {
        return LittleEndianU128.new(_.get());
    }
}

impl KnownLayout for BigEndianU128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for BigEndianU128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for BigEndianU128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for BigEndianU128 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for BigEndianU128 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 1); }
}
impl IntoBytes for BigEndianU128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}
impl Unaligned for BigEndianU128 { fn isUnalignedType(): bool { return true; } }

// ============================================================================
// Little-endian unsigned unaligned wrappers: LittleEndianU16..U128
// ============================================================================

/// A 16-bit unsigned integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::U16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianU16 {
    pub bytes: [2]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianU16 {
        const b: [2]u8 = [0, 0];
        return LittleEndianU16 { bytes: b };
    }

    /// Maximum representable value (`0xFFFF`).
    pub static fn maxValue(): LittleEndianU16 {
        const b: [2]u8 = [0xFF, 0xFF];
        return LittleEndianU16 { bytes: b };
    }

    /// Constructs a `LittleEndianU16` from a host `u16`.
    pub static fn new(n: u16): LittleEndianU16 {
        const b: [2]u8 = [(n & 0xFF) as u8, ((n >> 8) & 0xFF) as u8];
        return LittleEndianU16 { bytes: b };
    }

    /// Constructs a `LittleEndianU16` from raw bytes `[2]u8`.
    pub static fn fromBytesArray(raw: [2]u8): LittleEndianU16 {
        return LittleEndianU16 { bytes: raw };
    }

    /// Parses a `LittleEndianU16` from a byte slice of length `>= 2`.
    pub static fn fromBytes(buf: []const u8): LittleEndianU16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return LittleEndianU16 { bytes: b };
    }

    /// Returns the host `u16` value.
    pub fn get(): u16 {
        return (_.bytes[0] as u16) | ((_.bytes[1] as u16) << 8);
    }

    /// Updates the stored value from a host `u16`.
    pub fn set(*_, n: u16) {
        _.bytes[0] = (n & 0xFF) as u8;
        _.bytes[1] = ((n >> 8) & 0xFF) as u8;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [2]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: LittleEndianU16): LittleEndianU16 {
        return LittleEndianU16.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: LittleEndianU16): LittleEndianU16 {
        return LittleEndianU16.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: LittleEndianU16): LittleEndianU16 {
        return LittleEndianU16.new(_.get() *% rhs.get());
    }

    /// Converts to a `BigEndianU16` with the same numeric value.
    pub fn toBigEndian(): BigEndianU16 {
        return BigEndianU16.new(_.get());
    }
}

impl KnownLayout for LittleEndianU16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianU16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for LittleEndianU16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for LittleEndianU16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for LittleEndianU16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 1); }
}
impl IntoBytes for LittleEndianU16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}
impl Unaligned for LittleEndianU16 { fn isUnalignedType(): bool { return true; } }

/// A 32-bit unsigned integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::U32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianU32 {
    pub bytes: [4]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianU32 {
        const b: [4]u8 = [0, 0, 0, 0];
        return LittleEndianU32 { bytes: b };
    }

    /// Maximum representable value (`0xFFFFFFFF`).
    pub static fn maxValue(): LittleEndianU32 {
        const b: [4]u8 = [0xFF, 0xFF, 0xFF, 0xFF];
        return LittleEndianU32 { bytes: b };
    }

    /// Constructs a `LittleEndianU32` from a host `u32`.
    pub static fn new(n: u32): LittleEndianU32 {
        const b: [4]u8 = [
            (n & 0xFF) as u8,
            ((n >> 8) & 0xFF) as u8,
            ((n >> 16) & 0xFF) as u8,
            ((n >> 24) & 0xFF) as u8,
        ];
        return LittleEndianU32 { bytes: b };
    }

    /// Constructs a `LittleEndianU32` from raw bytes `[4]u8`.
    pub static fn fromBytesArray(raw: [4]u8): LittleEndianU32 {
        return LittleEndianU32 { bytes: raw };
    }

    /// Parses a `LittleEndianU32` from a byte slice of length `>= 4`.
    pub static fn fromBytes(buf: []const u8): LittleEndianU32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return LittleEndianU32 { bytes: b };
    }

    /// Returns the host `u32` value.
    pub fn get(): u32 {
        return (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
    }

    /// Updates the stored value from a host `u32`.
    pub fn set(*_, n: u32) {
        _.bytes[0] = (n & 0xFF) as u8;
        _.bytes[1] = ((n >> 8) & 0xFF) as u8;
        _.bytes[2] = ((n >> 16) & 0xFF) as u8;
        _.bytes[3] = ((n >> 24) & 0xFF) as u8;
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [4]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: LittleEndianU32): LittleEndianU32 {
        return LittleEndianU32.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: LittleEndianU32): LittleEndianU32 {
        return LittleEndianU32.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: LittleEndianU32): LittleEndianU32 {
        return LittleEndianU32.new(_.get() *% rhs.get());
    }

    /// Converts to a `BigEndianU32` with the same numeric value.
    pub fn toBigEndian(): BigEndianU32 {
        return BigEndianU32.new(_.get());
    }
}

impl KnownLayout for LittleEndianU32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianU32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for LittleEndianU32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for LittleEndianU32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for LittleEndianU32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 1); }
}
impl IntoBytes for LittleEndianU32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}
impl Unaligned for LittleEndianU32 { fn isUnalignedType(): bool { return true; } }

/// A 64-bit unsigned integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::U64`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianU64 {
    pub bytes: [8]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianU64 {
        const b: [8]u8 = [0; 8];
        return LittleEndianU64 { bytes: b };
    }

    /// Maximum representable value (`0xFFFFFFFFFFFFFFFF`).
    pub static fn maxValue(): LittleEndianU64 {
        const b: [8]u8 = [0xFF; 8];
        return LittleEndianU64 { bytes: b };
    }

    /// Constructs a `LittleEndianU64` from a host `u64`.
    pub static fn new(n: u64): LittleEndianU64 {
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return LittleEndianU64 { bytes: b };
    }

    /// Constructs a `LittleEndianU64` from raw bytes `[8]u8`.
    pub static fn fromBytesArray(raw: [8]u8): LittleEndianU64 {
        return LittleEndianU64 { bytes: raw };
    }

    /// Parses a `LittleEndianU64` from a byte slice of length `>= 8`.
    pub static fn fromBytes(buf: []const u8): LittleEndianU64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return LittleEndianU64 { bytes: b };
    }

    /// Returns the host `u64` value.
    pub fn get(): u64 {
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = v | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        return v;
    }

    /// Updates the stored value from a host `u64`.
    pub fn set(*_, n: u64) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [8]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: LittleEndianU64): LittleEndianU64 {
        return LittleEndianU64.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: LittleEndianU64): LittleEndianU64 {
        return LittleEndianU64.new(_.get() -% rhs.get());
    }

    /// Wrapping multiplication.
    pub fn wrappingMul(rhs: LittleEndianU64): LittleEndianU64 {
        return LittleEndianU64.new(_.get() *% rhs.get());
    }

    /// Converts to a `BigEndianU64` with the same numeric value.
    pub fn toBigEndian(): BigEndianU64 {
        return BigEndianU64.new(_.get());
    }
}

impl KnownLayout for LittleEndianU64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianU64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for LittleEndianU64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for LittleEndianU64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for LittleEndianU64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 1); }
}
impl IntoBytes for LittleEndianU64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}
impl Unaligned for LittleEndianU64 { fn isUnalignedType(): bool { return true; } }

/// A 128-bit unsigned integer stored in little-endian byte order with alignment 1
/// (`zerocopy::byteorder::little_endian::U128`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndianU128 {
    pub bytes: [16]u8,

    /// Zero constant (`0`).
    pub static fn zero(): LittleEndianU128 {
        const b: [16]u8 = [0; 16];
        return LittleEndianU128 { bytes: b };
    }

    /// Maximum representable value (`u128::MAX`).
    pub static fn maxValue(): LittleEndianU128 {
        const b: [16]u8 = [0xFF; 16];
        return LittleEndianU128 { bytes: b };
    }

    /// Constructs a `LittleEndianU128` from a host `u128`.
    pub static fn new(n: u128): LittleEndianU128 {
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
        return LittleEndianU128 { bytes: b };
    }

    /// Parses a `LittleEndianU128` from a byte slice of length `>= 16`.
    pub static fn fromBytes(buf: []const u8): LittleEndianU128? {
        if (buf.len < 16) { return null; }
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = buf[i];
        }
        return LittleEndianU128 { bytes: b };
    }

    /// Returns the host `u128` value.
    pub fn get(): u128 {
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            v = v | ((_.bytes[i] as u128) << ((i * 8) as u7));
        }
        return v;
    }

    /// Updates the stored value from a host `u128`.
    pub fn set(*_, n: u128) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.bytes[i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    /// Returns the raw little-endian byte array.
    pub fn toBytes(): [16]u8 { return _.bytes; }

    /// Wrapping addition.
    pub fn wrappingAdd(rhs: LittleEndianU128): LittleEndianU128 {
        return LittleEndianU128.new(_.get() +% rhs.get());
    }

    /// Wrapping subtraction.
    pub fn wrappingSub(rhs: LittleEndianU128): LittleEndianU128 {
        return LittleEndianU128.new(_.get() -% rhs.get());
    }

    /// Converts to a `BigEndianU128` with the same numeric value.
    pub fn toBigEndian(): BigEndianU128 {
        return BigEndianU128.new(_.get());
    }
}

impl KnownLayout for LittleEndianU128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for LittleEndianU128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for LittleEndianU128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for LittleEndianU128 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for LittleEndianU128 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 1); }
}
impl IntoBytes for LittleEndianU128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}
impl Unaligned for LittleEndianU128 { fn isUnalignedType(): bool { return true; } }

// --- NativeEndian and NetworkEndian aliases ---

pub type NetworkEndianU16 = BigEndianU16;
pub type NetworkEndianU32 = BigEndianU32;
pub type NetworkEndianU64 = BigEndianU64;
pub type NetworkEndianU128 = BigEndianU128;

pub type NativeEndianU16 = LittleEndianU16;
pub type NativeEndianU32 = LittleEndianU32;
pub type NativeEndianU64 = LittleEndianU64;
pub type NativeEndianU128 = LittleEndianU128;

/// Dynamic-endianness unaligned `U16` wrapper (`zerocopy::byteorder::U16<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U16 {
    pub bytes: [2]u8,
    pub endian: EndianKind,

    pub static fn new(n: u16, endian: EndianKind): U16 {
        if (endian == EndianKind.Big) {
            return U16 { bytes: BigEndianU16.new(n).bytes, endian: endian };
        }
        return U16 { bytes: LittleEndianU16.new(n).bytes, endian: endian };
    }

    pub fn get(): u16 {
        if (_.endian == EndianKind.Big) {
            const v = BigEndianU16 { bytes: _.bytes };
            return v.get();
        }
        const v = LittleEndianU16 { bytes: _.bytes };
        return v.get();
    }

    pub fn set(*_, n: u16) {
        if (_.endian == EndianKind.Big) {
            _.bytes = BigEndianU16.new(n).bytes;
        } else {
            _.bytes = LittleEndianU16.new(n).bytes;
        }
    }

    pub fn toBytes(): [2]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `U32` wrapper (`zerocopy::byteorder::U32<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U32 {
    pub bytes: [4]u8,
    pub endian: EndianKind,

    pub static fn new(n: u32, endian: EndianKind): U32 {
        if (endian == EndianKind.Big) {
            return U32 { bytes: BigEndianU32.new(n).bytes, endian: endian };
        }
        return U32 { bytes: LittleEndianU32.new(n).bytes, endian: endian };
    }

    pub fn get(): u32 {
        if (_.endian == EndianKind.Big) {
            const v = BigEndianU32 { bytes: _.bytes };
            return v.get();
        }
        const v = LittleEndianU32 { bytes: _.bytes };
        return v.get();
    }

    pub fn set(*_, n: u32) {
        if (_.endian == EndianKind.Big) {
            _.bytes = BigEndianU32.new(n).bytes;
        } else {
            _.bytes = LittleEndianU32.new(n).bytes;
        }
    }

    pub fn toBytes(): [4]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `U64` wrapper (`zerocopy::byteorder::U64<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U64 {
    pub bytes: [8]u8,
    pub endian: EndianKind,

    pub static fn new(n: u64, endian: EndianKind): U64 {
        if (endian == EndianKind.Big) {
            return U64 { bytes: BigEndianU64.new(n).bytes, endian: endian };
        }
        return U64 { bytes: LittleEndianU64.new(n).bytes, endian: endian };
    }

    pub fn get(): u64 {
        if (_.endian == EndianKind.Big) {
            const v = BigEndianU64 { bytes: _.bytes };
            return v.get();
        }
        const v = LittleEndianU64 { bytes: _.bytes };
        return v.get();
    }

    pub fn set(*_, n: u64) {
        if (_.endian == EndianKind.Big) {
            _.bytes = BigEndianU64.new(n).bytes;
        } else {
            _.bytes = LittleEndianU64.new(n).bytes;
        }
    }

    pub fn toBytes(): [8]u8 { return _.bytes; }
}

/// Dynamic-endianness unaligned `U128` wrapper (`zerocopy::byteorder::U128<O>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U128 {
    pub bytes: [16]u8,
    pub endian: EndianKind,

    pub static fn new(n: u128, endian: EndianKind): U128 {
        if (endian == EndianKind.Big) {
            return U128 { bytes: BigEndianU128.new(n).bytes, endian: endian };
        }
        return U128 { bytes: LittleEndianU128.new(n).bytes, endian: endian };
    }

    pub fn get(): u128 {
        if (_.endian == EndianKind.Big) {
            const v = BigEndianU128 { bytes: _.bytes };
            return v.get();
        }
        const v = LittleEndianU128 { bytes: _.bytes };
        return v.get();
    }

    pub fn set(*_, n: u128) {
        if (_.endian == EndianKind.Big) {
            _.bytes = BigEndianU128.new(n).bytes;
        } else {
            _.bytes = LittleEndianU128.new(n).bytes;
        }
    }

    pub fn toBytes(): [16]u8 { return _.bytes; }
}

/// Feature-gated helper indicating unsigned byteorder std support.
@cfg(FEATURE_STD)
pub fn byteorderUnsignedStdEnabled(): bool {
    return true;
}

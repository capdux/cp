// Font scalar types: `FWord`, `UfWord`, `Uint24`, `Int24`, `LongDateTime`,
// and table offsets (`Offset16`, `Offset24`, `Offset32`, `NullableOffset16`,
// `NullableOffset24`, `NullableOffset32`).
//
// Ported 1:1 from `font_types::{fword, uint24, int24, longdatetime, offset}`
// (crates.io/font-types@0.12.7).

const std = @import("std");
import { readBeU16, writeBeU16, readBeI16, writeBeI16, readBeU32, writeBeU32, readBeI64, writeBeI64 } from "./raw.cp";
import { Fixed, F48Dot16 } from "./fixed.cp";

/// Error returned when converting an integer into a 24-bit scalar fails due to overflow.
pub err TryFromUint24Error {
    Overflow,
}

/// 16-bit signed quantity in font design units.
pub struct FWord {
    pub raw: i16;
    pub const RAW_BYTE_LEN: usize = 2;

    pub static fn new(raw: i16): FWord {
        return FWord { raw: raw };
    }

    pub fn toI16(): i16 {
        return _.raw;
    }

    /// Converts this number to a 16.16 fixed point value.
    pub fn toFixed(): Fixed {
        return Fixed.fromI32(@as(i32, _.raw));
    }

    /// Applies an item variation delta unscaled, returning a single precision float.
    pub fn applyDelta(delta: F48Dot16): f32 {
        return @as(f32, @floatFromInt(_.raw)) + (delta.toF64() as f32);
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeI16(_.raw);
    }

    pub static fn fromBeBytes(bytes: [2]u8): FWord {
        return FWord { raw: readBeI16(bytes) };
    }

    pub static fn read(slice: []const u8): FWord? {
        if (slice.len != 2) return null;
        return FWord.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: FWord): bool {
        return _.raw == other.raw;
    }
}

/// 16-bit unsigned quantity in font design units.
pub struct UfWord {
    pub raw: u16;
    pub const RAW_BYTE_LEN: usize = 2;

    pub static fn new(raw: u16): UfWord {
        return UfWord { raw: raw };
    }

    pub fn toU16(): u16 {
        return _.raw;
    }

    /// Converts this number to a 16.16 fixed point value.
    pub fn toFixed(): Fixed {
        return Fixed.fromI32(@as(i32, _.raw));
    }

    /// Applies an item variation delta unscaled, returning a single precision float.
    pub fn applyDelta(delta: F48Dot16): f32 {
        return @as(f32, @floatFromInt(_.raw)) + (delta.toF64() as f32);
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeU16(_.raw);
    }

    pub static fn fromBeBytes(bytes: [2]u8): UfWord {
        return UfWord { raw: readBeU16(bytes) };
    }

    pub static fn read(slice: []const u8): UfWord? {
        if (slice.len != 2) return null;
        return UfWord.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: UfWord): bool {
        return _.raw == other.raw;
    }
}

/// 24-bit unsigned integer (`0..=0xFFFFFF`).
pub struct Uint24 {
    pub raw: u32;
    pub const RAW_BYTE_LEN: usize = 3;

    pub const MIN: Uint24 = Uint24 { raw: 0 };
    pub const MAX: Uint24 = Uint24 { raw: 0xFFFFFF };

    /// Create from a `u32`, saturating on overflow.
    pub static fn new(val: u32): Uint24 {
        if (val > 0xFFFFFF) return Uint24.MAX;
        return Uint24 { raw: val };
    }

    /// Create from a `u32`, returning `null` if the value overflows 24 bits.
    pub static fn checkedNew(val: u32): Uint24? {
        if (val > 0xFFFFFF) return null;
        return Uint24 { raw: val };
    }

    /// Fallible conversion from `usize`.
    pub static fn tryFromUsize(val: usize): Uint24! {
        if (val > 0xFFFFFF) return TryFromUint24Error.Overflow;
        return Uint24 { raw: @as(u32, @intCast(val)) };
    }

    pub fn toU32(): u32 {
        return _.raw;
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw);
    }

    pub fn toBeBytes(): [3]u8 {
        const b = writeBeU32(_.raw);
        return [b[1], b[2], b[3]];
    }

    pub static fn fromBeBytes(bytes: [3]u8): Uint24 {
        const v: u32 = (@as(u32, bytes[0]) << 16) | (@as(u32, bytes[1]) << 8) | @as(u32, bytes[2]);
        return Uint24 { raw: v };
    }

    pub static fn read(slice: []const u8): Uint24? {
        if (slice.len != 3) return null;
        return Uint24.fromBeBytes([slice[0], slice[1], slice[2]]);
    }

    pub fn eql(other: Uint24): bool {
        return _.raw == other.raw;
    }
}

/// 24-bit signed integer (`-0x800000..=0x7FFFFF`).
pub struct Int24 {
    pub raw: i32;
    pub const RAW_BYTE_LEN: usize = 3;

    pub const MIN: Int24 = Int24 { raw: -0x800000 };
    pub const MAX: Int24 = Int24 { raw: 0x7FFFFF };

    /// Create from an `i32`, saturating on overflow or underflow.
    pub static fn new(val: i32): Int24 {
        if (val > 0x7FFFFF) return Int24.MAX;
        if (val < -0x800000) return Int24.MIN;
        return Int24 { raw: val };
    }

    /// Create from an `i32`, returning `null` if out of 24-bit signed range.
    pub static fn checkedNew(val: i32): Int24? {
        if (val > 0x7FFFFF || val < -0x800000) return null;
        return Int24 { raw: val };
    }

    pub fn toI32(): i32 {
        return _.raw;
    }

    pub fn toBeBytes(): [3]u8 {
        const u: u32 = @as(u32, @bitCast(_.raw));
        const b = writeBeU32(u);
        return [b[1], b[2], b[3]];
    }

    pub static fn fromBeBytes(bytes: [3]u8): Int24 {
        const signExt: u32 = if ((bytes[0] & 0x80) != 0) 0xFF000000 else 0;
        const combined: u32 = signExt |
            (@as(u32, bytes[0]) << 16) |
            (@as(u32, bytes[1]) << 8) |
            @as(u32, bytes[2]);
        return Int24.new(@as(i32, @bitCast(combined)));
    }

    pub static fn read(slice: []const u8): Int24? {
        if (slice.len != 3) return null;
        return Int24.fromBeBytes([slice[0], slice[1], slice[2]]);
    }

    pub fn eql(other: Int24): bool {
        return _.raw == other.raw;
    }
}

/// A simple datetime type: seconds since 12:00 midnight, January 1, 1904, UTC.
pub struct LongDateTime {
    pub secs: i64;
    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn new(secs: i64): LongDateTime {
        return LongDateTime { secs: secs };
    }

    pub fn asSecs(): i64 {
        return _.secs;
    }

    pub fn toBeBytes(): [8]u8 {
        return writeBeI64(_.secs);
    }

    pub static fn fromBeBytes(bytes: [8]u8): LongDateTime {
        return LongDateTime { secs: readBeI64(bytes) };
    }

    pub static fn read(slice: []const u8): LongDateTime? {
        if (slice.len != 8) return null;
        return LongDateTime.fromBeBytes([
            slice[0], slice[1], slice[2], slice[3],
            slice[4], slice[5], slice[6], slice[7],
        ]);
    }

    pub fn eql(other: LongDateTime): bool {
        return _.secs == other.secs;
    }
}

/// A 16-bit offset to a font table.
pub struct Offset16 {
    pub raw: u16;
    pub const RAW_BYTE_LEN: usize = 2;
    pub const NULL: Offset16 = Offset16 { raw: 0 };

    pub static fn new(raw: u16): Offset16 {
        return Offset16 { raw: raw };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn toU32(): u32 {
        return @as(u32, _.raw);
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw);
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeU16(_.raw);
    }

    pub static fn fromBeBytes(bytes: [2]u8): Offset16 {
        return Offset16 { raw: readBeU16(bytes) };
    }

    pub static fn read(slice: []const u8): Offset16? {
        if (slice.len != 2) return null;
        return Offset16.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: Offset16): bool {
        return _.raw == other.raw;
    }
}

/// A 24-bit offset to a font table.
pub struct Offset24 {
    pub raw: Uint24;
    pub const RAW_BYTE_LEN: usize = 3;
    pub const NULL: Offset24 = Offset24 { raw: Uint24.MIN };

    pub static fn new(raw: Uint24): Offset24 {
        return Offset24 { raw: raw };
    }

    pub fn isNull(): bool {
        return _.raw.toU32() == 0;
    }

    pub fn toU32(): u32 {
        return _.raw.toU32();
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw.toU32());
    }

    pub fn toBeBytes(): [3]u8 {
        return _.raw.toBeBytes();
    }

    pub static fn fromBeBytes(bytes: [3]u8): Offset24 {
        return Offset24 { raw: Uint24.fromBeBytes(bytes) };
    }

    pub static fn read(slice: []const u8): Offset24? {
        if (slice.len != 3) return null;
        return Offset24.fromBeBytes([slice[0], slice[1], slice[2]]);
    }

    pub fn eql(other: Offset24): bool {
        return _.raw.eql(other.raw);
    }
}

/// A 32-bit offset to a font table.
pub struct Offset32 {
    pub raw: u32;
    pub const RAW_BYTE_LEN: usize = 4;
    pub const NULL: Offset32 = Offset32 { raw: 0 };

    pub static fn new(raw: u32): Offset32 {
        return Offset32 { raw: raw };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn toU32(): u32 {
        return _.raw;
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw);
    }

    pub fn toBeBytes(): [4]u8 {
        return writeBeU32(_.raw);
    }

    pub static fn fromBeBytes(bytes: [4]u8): Offset32 {
        return Offset32 { raw: readBeU32(bytes) };
    }

    pub static fn read(slice: []const u8): Offset32? {
        if (slice.len != 4) return null;
        return Offset32.fromBeBytes([slice[0], slice[1], slice[2], slice[3]]);
    }

    pub fn eql(other: Offset32): bool {
        return _.raw == other.raw;
    }
}

/// A nullable 16-bit table offset (`Nullable<Offset16>`).
pub struct NullableOffset16 {
    pub inner: Offset16;
    pub const RAW_BYTE_LEN: usize = 2;
    pub const NULL: NullableOffset16 = NullableOffset16 { inner: Offset16.NULL };

    pub static fn new(off: Offset16): NullableOffset16 {
        return NullableOffset16 { inner: off };
    }

    pub fn offset(): Offset16 {
        return _.inner;
    }

    pub fn isNull(): bool {
        return _.inner.isNull();
    }

    pub fn toU32(): u32 {
        return _.inner.toU32();
    }

    pub fn toBeBytes(): [2]u8 {
        return _.inner.toBeBytes();
    }

    pub static fn fromBeBytes(bytes: [2]u8): NullableOffset16 {
        return NullableOffset16 { inner: Offset16.fromBeBytes(bytes) };
    }

    pub fn eql(other: NullableOffset16): bool {
        return _.inner.eql(other.inner);
    }
}

/// A nullable 24-bit table offset (`Nullable<Offset24>`).
pub struct NullableOffset24 {
    pub inner: Offset24;
    pub const RAW_BYTE_LEN: usize = 3;
    pub const NULL: NullableOffset24 = NullableOffset24 { inner: Offset24.NULL };

    pub static fn new(off: Offset24): NullableOffset24 {
        return NullableOffset24 { inner: off };
    }

    pub fn offset(): Offset24 {
        return _.inner;
    }

    pub fn isNull(): bool {
        return _.inner.isNull();
    }

    pub fn toU32(): u32 {
        return _.inner.toU32();
    }

    pub fn toBeBytes(): [3]u8 {
        return _.inner.toBeBytes();
    }

    pub static fn fromBeBytes(bytes: [3]u8): NullableOffset24 {
        return NullableOffset24 { inner: Offset24.fromBeBytes(bytes) };
    }

    pub fn eql(other: NullableOffset24): bool {
        return _.inner.eql(other.inner);
    }
}

/// A nullable 32-bit table offset (`Nullable<Offset32>`).
pub struct NullableOffset32 {
    pub inner: Offset32;
    pub const RAW_BYTE_LEN: usize = 4;
    pub const NULL: NullableOffset32 = NullableOffset32 { inner: Offset32.NULL };

    pub static fn new(off: Offset32): NullableOffset32 {
        return NullableOffset32 { inner: off };
    }

    pub fn offset(): Offset32 {
        return _.inner;
    }

    pub fn isNull(): bool {
        return _.inner.isNull();
    }

    pub fn toU32(): u32 {
        return _.inner.toU32();
    }

    pub fn toBeBytes(): [4]u8 {
        return _.inner.toBeBytes();
    }

    pub static fn fromBeBytes(bytes: [4]u8): NullableOffset32 {
        return NullableOffset32 { inner: Offset32.fromBeBytes(bytes) };
    }

    pub fn eql(other: NullableOffset32): bool {
        return _.inner.eql(other.inner);
    }
}

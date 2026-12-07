// Raw big-endian scalar helpers and bounds-checked table data reader.
//
// Ported 1:1 from `font_types::raw` and `font_types::table_data`
// (crates.io/font-types@0.12.7).

const std = @import("std");

/// Read a big-endian `u16` from 2 bytes.
pub fn readBeU16(bytes: [2]u8): u16 {
    return (@as(u16, bytes[0]) << 8) | @as(u16, bytes[1]);
}

/// Write a `u16` as 2 big-endian bytes.
pub fn writeBeU16(val: u16): [2]u8 {
    return [
        @as(u8, @truncate(val >> 8)),
        @as(u8, @truncate(val)),
    ];
}

/// Read a big-endian `i16` from 2 bytes.
pub fn readBeI16(bytes: [2]u8): i16 {
    return @as(i16, @bitCast(readBeU16(bytes)));
}

/// Write an `i16` as 2 big-endian bytes.
pub fn writeBeI16(val: i16): [2]u8 {
    return writeBeU16(@as(u16, @bitCast(val)));
}

/// Read a big-endian `u32` from 4 bytes.
pub fn readBeU32(bytes: [4]u8): u32 {
    return (@as(u32, bytes[0]) << 24) |
        (@as(u32, bytes[1]) << 16) |
        (@as(u32, bytes[2]) << 8) |
        @as(u32, bytes[3]);
}

/// Write a `u32` as 4 big-endian bytes.
pub fn writeBeU32(val: u32): [4]u8 {
    return [
        @as(u8, @truncate(val >> 24)),
        @as(u8, @truncate(val >> 16)),
        @as(u8, @truncate(val >> 8)),
        @as(u8, @truncate(val)),
    ];
}

/// Read a big-endian `i32` from 4 bytes.
pub fn readBeI32(bytes: [4]u8): i32 {
    return @as(i32, @bitCast(readBeU32(bytes)));
}

/// Write an `i32` as 4 big-endian bytes.
pub fn writeBeI32(val: i32): [4]u8 {
    return writeBeU32(@as(u32, @bitCast(val)));
}

/// Read a big-endian `u64` from 8 bytes.
pub fn readBeU64(bytes: [8]u8): u64 {
    return (@as(u64, bytes[0]) << 56) |
        (@as(u64, bytes[1]) << 48) |
        (@as(u64, bytes[2]) << 40) |
        (@as(u64, bytes[3]) << 32) |
        (@as(u64, bytes[4]) << 24) |
        (@as(u64, bytes[5]) << 16) |
        (@as(u64, bytes[6]) << 8) |
        @as(u64, bytes[7]);
}

/// Write a `u64` as 8 big-endian bytes.
pub fn writeBeU64(val: u64): [8]u8 {
    return [
        @as(u8, @truncate(val >> 56)),
        @as(u8, @truncate(val >> 48)),
        @as(u8, @truncate(val >> 40)),
        @as(u8, @truncate(val >> 32)),
        @as(u8, @truncate(val >> 24)),
        @as(u8, @truncate(val >> 16)),
        @as(u8, @truncate(val >> 8)),
        @as(u8, @truncate(val)),
    ];
}

/// Read a big-endian `i64` from 8 bytes.
pub fn readBeI64(bytes: [8]u8): i64 {
    return @as(i64, @bitCast(readBeU64(bytes)));
}

/// Write an `i64` as 8 big-endian bytes.
pub fn writeBeI64(val: i64): [8]u8 {
    return writeBeU64(@as(u64, @bitCast(val)));
}

/// Big-endian wrapper for a 16-bit unsigned integer (`BigEndian<u16>`).
pub struct BeU16 {
    pub raw: [2]u8;
    pub const RAW_BYTE_LEN: usize = 2;

    pub static fn new(raw: [2]u8): BeU16 {
        return BeU16 { raw: raw };
    }

    pub static fn fromVal(val: u16): BeU16 {
        return BeU16 { raw: writeBeU16(val) };
    }

    pub static fn fromSlice(slice: []const u8): BeU16? {
        if (slice.len != 2) return null;
        return BeU16 { raw: [slice[0], slice[1]] };
    }

    pub fn get(): u16 {
        return readBeU16(_.raw);
    }

    pub fn set(*_, value: u16) {
        _.raw = writeBeU16(value);
    }

    pub fn eql(other: BeU16): bool {
        return _.get() == other.get();
    }
}

/// Big-endian wrapper for a 16-bit signed integer (`BigEndian<i16>`).
pub struct BeI16 {
    pub raw: [2]u8;
    pub const RAW_BYTE_LEN: usize = 2;

    pub static fn new(raw: [2]u8): BeI16 {
        return BeI16 { raw: raw };
    }

    pub static fn fromVal(val: i16): BeI16 {
        return BeI16 { raw: writeBeI16(val) };
    }

    pub static fn fromSlice(slice: []const u8): BeI16? {
        if (slice.len != 2) return null;
        return BeI16 { raw: [slice[0], slice[1]] };
    }

    pub fn get(): i16 {
        return readBeI16(_.raw);
    }

    pub fn set(*_, value: i16) {
        _.raw = writeBeI16(value);
    }

    pub fn eql(other: BeI16): bool {
        return _.get() == other.get();
    }
}

/// Big-endian wrapper for a 32-bit unsigned integer (`BigEndian<u32>`).
pub struct BeU32 {
    pub raw: [4]u8;
    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn new(raw: [4]u8): BeU32 {
        return BeU32 { raw: raw };
    }

    pub static fn fromVal(val: u32): BeU32 {
        return BeU32 { raw: writeBeU32(val) };
    }

    pub static fn fromSlice(slice: []const u8): BeU32? {
        if (slice.len != 4) return null;
        return BeU32 { raw: [slice[0], slice[1], slice[2], slice[3]] };
    }

    pub fn get(): u32 {
        return readBeU32(_.raw);
    }

    pub fn set(*_, value: u32) {
        _.raw = writeBeU32(value);
    }

    pub fn eql(other: BeU32): bool {
        return _.get() == other.get();
    }
}

/// Big-endian wrapper for a 32-bit signed integer (`BigEndian<i32>`).
pub struct BeI32 {
    pub raw: [4]u8;
    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn new(raw: [4]u8): BeI32 {
        return BeI32 { raw: raw };
    }

    pub static fn fromVal(val: i32): BeI32 {
        return BeI32 { raw: writeBeI32(val) };
    }

    pub static fn fromSlice(slice: []const u8): BeI32? {
        if (slice.len != 4) return null;
        return BeI32 { raw: [slice[0], slice[1], slice[2], slice[3]] };
    }

    pub fn get(): i32 {
        return readBeI32(_.raw);
    }

    pub fn set(*_, value: i32) {
        _.raw = writeBeI32(value);
    }

    pub fn eql(other: BeI32): bool {
        return _.get() == other.get();
    }
}

/// Big-endian wrapper for a 64-bit signed integer (`BigEndian<i64>`).
pub struct BeI64 {
    pub raw: [8]u8;
    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn new(raw: [8]u8): BeI64 {
        return BeI64 { raw: raw };
    }

    pub static fn fromVal(val: i64): BeI64 {
        return BeI64 { raw: writeBeI64(val) };
    }

    pub static fn fromSlice(slice: []const u8): BeI64? {
        if (slice.len != 8) return null;
        return BeI64 {
            raw: [
                slice[0], slice[1], slice[2], slice[3],
                slice[4], slice[5], slice[6], slice[7],
            ],
        };
    }

    pub fn get(): i64 {
        return readBeI64(_.raw);
    }

    pub fn set(*_, value: i64) {
        _.raw = writeBeI64(value);
    }

    pub fn eql(other: BeI64): bool {
        return _.get() == other.get();
    }
}

/// The bytes of a font table whose start holds a fixed-size header of at least `headerLen` bytes.
///
/// Mirrors `font_types::TableDataRef`.
pub struct TableDataRef {
    pub bytes: []const u8;
    pub headerLen: usize;

    /// Create a `TableDataRef` if `data.len >= minHeaderLen`, or `null` if too short.
    pub static fn new(raw_bytes: []const u8, minHeaderLen: usize): TableDataRef? {
        if (raw_bytes.len < minHeaderLen) return null;
        return TableDataRef {
            bytes: raw_bytes,
            headerLen: minHeaderLen,
        };
    }

    /// Return the header slice `bytes[0..headerLen]`.
    pub fn headerBytes(): []const u8 {
        return _.bytes[0.._.headerLen];
    }

    /// Return all bytes in the table, including the header.
    pub fn data(): []const u8 {
        return _.bytes;
    }

    /// Read a big-endian `u16` at byte offset `offset`, or `null` if out of bounds.
    pub fn readU16At(offset: usize): u16? {
        if (offset + 2 > _.bytes.len) return null;
        return readBeU16([_.bytes[offset], _.bytes[offset + 1]]);
    }

    /// Read a big-endian `i16` at byte offset `offset`, or `null` if out of bounds.
    pub fn readI16At(offset: usize): i16? {
        if (offset + 2 > _.bytes.len) return null;
        return readBeI16([_.bytes[offset], _.bytes[offset + 1]]);
    }

    /// Read a big-endian `u32` at byte offset `offset`, or `null` if out of bounds.
    pub fn readU32At(offset: usize): u32? {
        if (offset + 4 > _.bytes.len) return null;
        return readBeU32([_.bytes[offset], _.bytes[offset + 1], _.bytes[offset + 2], _.bytes[offset + 3]]);
    }

    /// Read a big-endian `i32` at byte offset `offset`, or `null` if out of bounds.
    pub fn readI32At(offset: usize): i32? {
        if (offset + 4 > _.bytes.len) return null;
        return readBeI32([_.bytes[offset], _.bytes[offset + 1], _.bytes[offset + 2], _.bytes[offset + 3]]);
    }
}

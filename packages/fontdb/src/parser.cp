// Embedded binary parser & OpenType/TrueType/TTC table directory reader.
// Mirrors `src/ttf_parser/parser.rs` and `src/ttf_parser/mod.rs`.

const std = @import("std");

/// A 4-byte OpenType table tag (big-endian `u32`).
pub struct Tag {
    pub raw: u32,

    pub static fn fromBytes(b: [4]u8): Tag {
        return Tag {
            raw: ((b[0] as u32) << 24) |
                ((b[1] as u32) << 16) |
                ((b[2] as u32) << 8) |
                (b[3] as u32),
        };
    }

    pub static fn fromSlice(s: []const u8): Tag? {
        if (s.len != 4) {
            return null;
        }
        return Tag.fromBytes([ s[0], s[1], s[2], s[3] ]);
    }

    pub fn toBytes(): [4]u8 {
        return [
            @intCast((_.raw >> 24) & 0xFF),
            @intCast((_.raw >> 16) & 0xFF),
            @intCast((_.raw >> 8) & 0xFF),
            @intCast(_.raw & 0xFF),
        ];
    }

    pub fn eql(other: Tag): bool {
        return _.raw == other.raw;
    }
}

/// Well-known OpenType table tags.
pub const TAG_NAME: Tag = Tag.fromBytes([ 'n', 'a', 'm', 'e' ]);
pub const TAG_OS2: Tag = Tag.fromBytes([ 'O', 'S', '/', '2' ]);
pub const TAG_POST: Tag = Tag.fromBytes([ 'p', 'o', 's', 't' ]);
pub const TAG_HEAD: Tag = Tag.fromBytes([ 'h', 'e', 'a', 'd' ]);
pub const TAG_HHEA: Tag = Tag.fromBytes([ 'h', 'h', 'e', 'a' ]);
pub const TAG_MAXP: Tag = Tag.fromBytes([ 'm', 'a', 'x', 'p' ]);
pub const TAG_STAT: Tag = Tag.fromBytes([ 'S', 'T', 'A', 'T' ]);
pub const TAG_FVAR: Tag = Tag.fromBytes([ 'f', 'v', 'a', 'r' ]);

/// Magic numbers for OpenType / TrueType / TTC files.
pub const MAGIC_TRUE_TYPE: u32 = 0x00010000;
pub const MAGIC_OPEN_TYPE: u32 = 0x4F54544F; // "OTTO"
pub const MAGIC_APPLE_TRUE: u32 = 0x74727565; // "true"
pub const MAGIC_TTC: u32 = 0x74746366; // "ttcf"

/// Errors returned while parsing a font binary container.
pub const FaceParsingError = error{
    /// Unrecognized magic bytes at start of font data.
    UnknownMagic,
    /// The requested face index is outside the collection bounds.
    FaceIndexOutOfBounds,
    /// Binary stream ended unexpectedly.
    MalformedFont,
    /// Table directory or offset is invalid.
    InvalidTableRecord,
    /// Font has no tables.
    NoTables,
};

/// Big-endian binary reader cursor (mirrors `ttf_parser::parser::Stream`).
pub struct Stream {
    data: []const u8,
    offset: usize,

    pub static fn init(data: []const u8): Stream {
        return Stream { data: data, offset: 0 };
    }

    pub static fn initAt(data: []const u8, offset: usize): Stream {
        return Stream { data: data, offset: offset };
    }

    pub fn pos(): usize {
        return _.offset;
    }

    pub fn remaining(): usize {
        if (_.offset >= _.data.len) {
            return 0;
        }
        return _.data.len - _.offset;
    }

    pub fn atEnd(): bool {
        return _.offset >= _.data.len;
    }

    pub fn tail(): ([]const u8)? {
        if (_.offset > _.data.len) {
            return null;
        }
        return _.data[_.offset..];
    }

    pub fn advance(*_, n: usize): bool {
        if (n > _.remaining()) {
            return false;
        }
        _.offset += n;
        return true;
    }

    pub fn skip(*_, n: usize): void ! FaceParsingError {
        if (!_.advance(n)) {
            return FaceParsingError.MalformedFont;
        }
    }

    pub fn readBytes(*_, n: usize): ([]const u8)? {
        if (n > _.remaining()) {
            return null;
        }
        const slice = _.data[_.offset .. _.offset + n];
        _.offset += n;
        return slice;
    }

    pub fn readU8(*_): u8? {
        if (_.remaining() < 1) {
            return null;
        }
        const v = _.data[_.offset];
        _.offset += 1;
        return v;
    }

    pub fn readI8(*_): i8? {
        const v = _.readU8() orelse return null;
        return @bitCast(v);
    }

    pub fn readU16(*_): u16? {
        if (_.remaining() < 2) {
            return null;
        }
        const b0 = _.data[_.offset] as u16;
        const b1 = _.data[_.offset + 1] as u16;
        _.offset += 2;
        return (b0 << 8) | b1;
    }

    pub fn readI16(*_): i16? {
        const v = _.readU16() orelse return null;
        return @bitCast(v);
    }

    pub fn readU32(*_): u32? {
        if (_.remaining() < 4) {
            return null;
        }
        const b0 = _.data[_.offset] as u32;
        const b1 = _.data[_.offset + 1] as u32;
        const b2 = _.data[_.offset + 2] as u32;
        const b3 = _.data[_.offset + 3] as u32;
        _.offset += 4;
        return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    }

    pub fn readI32(*_): i32? {
        const v = _.readU32() orelse return null;
        return @bitCast(v);
    }

    pub fn readTag(*_): Tag? {
        const v = _.readU32() orelse return null;
        return Tag { raw: v };
    }

    pub fn readFixed(*_): f32? {
        const v = _.readI32() orelse return null;
        return @as(f32, @floatFromInt(v)) / 65536.0;
    }
}

/// Big-endian helper to read a `u16` at `offset` in `data`.
pub fn readU16At(data: []const u8, offset: usize): u16? {
    if (offset + 2 > data.len) {
        return null;
    }
    return ((data[offset] as u16) << 8) | (data[offset + 1] as u16);
}

/// Big-endian helper to read an `i16` at `offset` in `data`.
pub fn readI16At(data: []const u8, offset: usize): i16? {
    const v = readU16At(data, offset) orelse return null;
    return @bitCast(v);
}

/// Big-endian helper to read a `u32` at `offset` in `data`.
pub fn readU32At(data: []const u8, offset: usize): u32? {
    if (offset + 4 > data.len) {
        return null;
    }
    return ((data[offset] as u32) << 24) |
        ((data[offset + 1] as u32) << 16) |
        ((data[offset + 2] as u32) << 8) |
        (data[offset + 3] as u32);
}

/// A single entry in the OpenType SFNT Table Directory (16 bytes).
pub struct TableRecord {
    pub tag: Tag,
    pub checksum: u32,
    pub offset: u32,
    pub length: u32,
}

/// Returns the number of fonts in a TrueType Collection (`ttcf`), or `null` if not a collection.
pub fn fontsInCollection(data: []const u8): u32? {
    let s = Stream.init(data);
    const magic = s.readU32() orelse return null;
    if (magic != MAGIC_TTC) {
        return null;
    }
    // Skip majorVersion (u16) and minorVersion (u16)
    * = s.readU32() orelse return null;
    return s.readU32();
}

/// A lightweight zero-copy view of a single SFNT font face's table directory.
/// Mirrors `ttf_parser::RawFace<'a>`.
pub struct RawFace {
    data: []const u8,
    records_offset: usize,
    num_tables: u16,

    /// Parse a single font face at `index` from TTF, OTF, or TTC binary data.
    pub static fn parse(data: []const u8, index: u32): RawFace ! FaceParsingError {
        let s = Stream.init(data);
        const magic = s.readU32() orelse return FaceParsingError.UnknownMagic;

        if (magic == MAGIC_TTC) {
            // TrueType Collection header:
            // u32 tag ("ttcf"), u16 major, u16 minor, u32 numFonts, u32 tableDirectoryOffsets[numFonts]
            const version = s.readU32() orelse return FaceParsingError.MalformedFont;
            if (version != 0x00010000 && version != 0x00020000) {
                return FaceParsingError.UnknownMagic;
            }
            const num_fonts = s.readU32() orelse return FaceParsingError.MalformedFont;
            if (index >= num_fonts) {
                return FaceParsingError.FaceIndexOutOfBounds;
            }
            const offset_pos: usize = 12 + (index as usize) * 4;
            const face_offset = readU32At(data, offset_pos) orelse return FaceParsingError.MalformedFont;
            s = Stream.initAt(data, face_offset as usize);
            const sub_magic = s.readU32() orelse return FaceParsingError.MalformedFont;
            if (sub_magic != MAGIC_TRUE_TYPE && sub_magic != MAGIC_OPEN_TYPE && sub_magic != MAGIC_APPLE_TRUE) {
                return FaceParsingError.UnknownMagic;
            }
        } else if (magic == MAGIC_TRUE_TYPE || magic == MAGIC_OPEN_TYPE || magic == MAGIC_APPLE_TRUE) {
            if (index != 0) {
                return FaceParsingError.FaceIndexOutOfBounds;
            }
        } else {
            return FaceParsingError.UnknownMagic;
        }

        const num_tables = s.readU16() orelse return FaceParsingError.MalformedFont;
        if (num_tables == 0) {
            return FaceParsingError.NoTables;
        }
        // Skip searchRange (u16), entrySelector (u16), rangeShift (u16)
        if (!s.advance(6)) {
            return FaceParsingError.MalformedFont;
        }

        const records_offset = s.pos();
        const records_bytes = (num_tables as usize) * 16;
        if (records_offset + records_bytes > data.len) {
            return FaceParsingError.MalformedFont;
        }

        return RawFace {
            data: data,
            records_offset: records_offset,
            num_tables: num_tables,
        };
    }

    /// Return the number of tables in this SFNT face.
    pub fn tableCount(): u16 {
        return _.num_tables;
    }

    /// Read the `i`-th `TableRecord`.
    pub fn tableRecordAt(i: usize): TableRecord? {
        if (i >= (_.num_tables as usize)) {
            return null;
        }
        const base = _.records_offset + i * 16;
        const tag_raw = readU32At(_.data, base) orelse return null;
        const checksum = readU32At(_.data, base + 4) orelse return null;
        const offset = readU32At(_.data, base + 8) orelse return null;
        const length = readU32At(_.data, base + 12) orelse return null;
        return TableRecord {
            tag: Tag { raw: tag_raw },
            checksum: checksum,
            offset: offset,
            length: length,
        };
    }

    /// Look up the raw byte slice of a table by `Tag` (binary search with linear fallback).
    pub fn table(tag: Tag): ([]const u8)? {
        const count = _.num_tables as usize;
        // Binary search (OpenType spec mandates sorted table directory)
        let lo: usize = 0;
        let hi: usize = count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.tableRecordAt(mid) orelse break;
            if (rec.tag.raw == tag.raw) {
                return _.sliceRecord(rec);
            } else if (rec.tag.raw < tag.raw) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        // Linear fallback for non-compliant unsorted fonts
        for (i of 0..count) {
            const rec = _.tableRecordAt(i) orelse continue;
            if (rec.tag.raw == tag.raw) {
                return _.sliceRecord(rec);
            }
        }
        return null;
    }

    fn sliceRecord(rec: TableRecord): ([]const u8)? {
        const start = rec.offset as usize;
        const len = rec.length as usize;
        const end = std.math.add(usize, start, len) catch return null;
        if (end > _.data.len) {
            return null;
        }
        return _.data[start..end];
    }
}

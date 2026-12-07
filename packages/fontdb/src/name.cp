// OpenType `name` table parser and UTF-16BE / MacRoman string decoder.
// Mirrors `src/ttf_parser/name.rs`.

const std = @import("std");
import { Language } from "./language.cp";
import { Stream, readU16At } from "./parser.cp";

/// Standard OpenType `name` record IDs.
pub const NAME_ID_COPYRIGHT: u16 = 0;
pub const NAME_ID_FAMILY: u16 = 1;
pub const NAME_ID_SUBFAMILY: u16 = 2;
pub const NAME_ID_UNIQUE_ID: u16 = 3;
pub const NAME_ID_FULL_NAME: u16 = 4;
pub const NAME_ID_VERSION: u16 = 5;
pub const NAME_ID_POST_SCRIPT_NAME: u16 = 6;
pub const NAME_ID_TRADEMARK: u16 = 7;
pub const NAME_ID_MANUFACTURER: u16 = 8;
pub const NAME_ID_DESIGNER: u16 = 9;
pub const NAME_ID_TYPOGRAPHIC_FAMILY: u16 = 16;
pub const NAME_ID_TYPOGRAPHIC_SUBFAMILY: u16 = 17;
pub const NAME_ID_COMPATIBLE_FULL: u16 = 18;
pub const NAME_ID_WWS_FAMILY: u16 = 21;
pub const NAME_ID_WWS_SUBFAMILY: u16 = 22;

/// OpenType `name` table Platform ID.
pub enum PlatformId {
    Unicode,
    Macintosh,
    Iso,
    Windows,
    Custom,

    pub static fn fromU16(v: u16): PlatformId? {
        return switch (v) {
            0 => .Unicode,
            1 => .Macintosh,
            2 => .Iso,
            3 => .Windows,
            4 => .Custom,
            else => null,
        };
    }
}

/// A single OpenType `name` record pointing into the `name` table's string storage.
pub struct NameRecord {
    pub platform_id: PlatformId,
    pub encoding_id: u16,
    pub language_id: u16,
    pub name_id: u16,
    pub raw_bytes: []const u8,

    /// Return true if this record is encoded in UTF-16BE (Unicode or Windows BMP/Full).
    pub fn isUnicode(): bool {
        return switch (_.platform_id) {
            .Unicode => true,
            .Windows => _.encoding_id == 0 || _.encoding_id == 1 || _.encoding_id == 10,
            else => false,
        };
    }

    /// Return the `Language` of this name record.
    pub fn language(): Language {
        if (_.platform_id == .Windows) {
            return Language.fromWindowsId(_.language_id);
        }
        if (_.platform_id == .Macintosh && _.language_id == 0) {
            return .English_UnitedStates;
        }
        return .Unknown;
    }

    /// Decode this name record into an owned UTF-8 string.
    /// Supports UTF-16BE (with surrogate pairs) and Macintosh Roman ASCII/Latin fallback.
    pub fn toUtf8(alloc: std.mem.Allocator): ([]u8)? {
        if (_.isUnicode()) {
            return decodeUtf16Be(alloc, _.raw_bytes);
        }
        if (_.platform_id == .Macintosh && _.encoding_id == 0) {
            return decodeMacRoman(alloc, _.raw_bytes);
        }
        return null;
    }
}

/// Decode big-endian UTF-16 bytes into an allocated UTF-8 slice.
pub fn decodeUtf16Be(alloc: std.mem.Allocator, bytes: []const u8): ([]u8)? {
    if ((bytes.len & 1) != 0) {
        return null;
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i + 1 < bytes.len) {
        const unit: u16 = ((bytes[i] as u16) << 8) | (bytes[i + 1] as u16);
        i += 2;
        let cp: u21 = 0;
        if (unit >= 0xD800 && unit <= 0xDBFF) {
            // High surrogate
            if (i + 1 >= bytes.len) {
                out.deinit(alloc);
                return null;
            }
            const low: u16 = ((bytes[i] as u16) << 8) | (bytes[i + 1] as u16);
            if (low < 0xDC00 || low > 0xDFFF) {
                out.deinit(alloc);
                return null;
            }
            i += 2;
            const hi_bits: u21 = @intCast(unit - 0xD800);
            const lo_bits: u21 = @intCast(low - 0xDC00);
            cp = 0x10000 + (hi_bits << 10) + lo_bits;
        } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
            // Unpaired low surrogate
            out.deinit(alloc);
            return null;
        } else {
            cp = @intCast(unit);
        }

        let utf8_buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch {
            out.deinit(alloc);
            return null;
        };
        out.appendSlice(alloc, utf8_buf[0..n]) catch {
            out.deinit(alloc);
            return null;
        };
    }

    return out.toOwnedSlice(alloc) catch null;
}

/// Decode Macintosh Roman bytes into UTF-8 (ASCII bytes pass through directly).
pub fn decodeMacRoman(alloc: std.mem.Allocator, bytes: []const u8): ([]u8)? {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    for (i of 0..bytes.len) {
        const b = bytes[i];
        if (b < 0x80) {
            out.append(alloc, b) catch {
                out.deinit(alloc);
                return null;
            };
        } else {
            // Map high bytes to Latin-1 / replacement
            let utf8_buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(@as(u21, b), &utf8_buf) catch continue;
            out.appendSlice(alloc, utf8_buf[0..n]) catch {
                out.deinit(alloc);
                return null;
            };
        }
    }

    return out.toOwnedSlice(alloc) catch null;
}

/// Parsed OpenType `name` table view (mirrors `ttf_parser::name::Table`).
pub struct NameTable {
    data: []const u8,
    count: u16,
    storage_offset: u16,

    /// Parse a `name` table from raw table bytes.
    pub static fn parse(data: []const u8): NameTable? {
        let s = Stream.init(data);
        * = s.readU16() orelse return null; // format (0 or 1)
        const count = s.readU16() orelse return null;
        const storage_offset = s.readU16() orelse return null;
        if ((storage_offset as usize) > data.len) {
            return null;
        }
        const records_end = 6 + (count as usize) * 12;
        if (records_end > data.len) {
            return null;
        }
        return NameTable {
            data: data,
            count: count,
            storage_offset: storage_offset,
        };
    }

    /// Return the total number of name records in this table.
    pub fn len(): usize {
        return _.count as usize;
    }

    /// Read the `i`-th `NameRecord`, returning `null` if out of bounds or invalid.
    pub fn get(i: usize): NameRecord? {
        if (i >= (_.count as usize)) {
            return null;
        }
        const base = 6 + i * 12;
        const platform_raw = readU16At(_.data, base) orelse return null;
        const platform_id = PlatformId.fromU16(platform_raw) orelse return null;
        const encoding_id = readU16At(_.data, base + 2) orelse return null;
        const language_id = readU16At(_.data, base + 4) orelse return null;
        const name_id = readU16At(_.data, base + 6) orelse return null;
        const length = readU16At(_.data, base + 8) orelse return null;
        const str_offset = readU16At(_.data, base + 10) orelse return null;

        const start = (_.storage_offset as usize) + (str_offset as usize);
        const end = start + (length as usize);
        if (end > _.data.len) {
            return null;
        }

        return NameRecord {
            platform_id: platform_id,
            encoding_id: encoding_id,
            language_id: language_id,
            name_id: name_id,
            raw_bytes: _.data[start..end],
        };
    }

    /// Find the first decodable UTF-8 string matching `name_id` (preferring Windows/Unicode).
    pub fn findFirstUtf8(alloc: std.mem.Allocator, name_id: u16): ([]u8)? {
        // First pass: prefer Unicode / Windows UTF-16BE
        for (i of 0.._.len()) {
            const rec = _.get(i) orelse continue;
            if (rec.name_id == name_id && rec.isUnicode()) {
                if (s := rec.toUtf8(alloc)) {
                    if (s.len > 0) {
                        return s;
                    }
                    alloc.free(s);
                }
            }
        }
        // Second pass: MacRoman fallback
        for (i of 0.._.len()) {
            const rec = _.get(i) orelse continue;
            if (rec.name_id == name_id && !rec.isUnicode()) {
                if (s := rec.toUtf8(alloc)) {
                    if (s.len > 0) {
                        return s;
                    }
                    alloc.free(s);
                }
            }
        }
        return null;
    }
}

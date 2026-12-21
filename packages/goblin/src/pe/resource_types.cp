import { ManagedVec } from "cap:col";
// goblin/src/pe/resource_types.cp — Win32 Resource Language IDs, Icon/Cursor Groups, String Bundles & Dialog Headers

import { GoblinError } from "../error.cp";
import { LE, greadU8, greadU16, greadI16, greadU32, checkedAdd } from "../container.cp";

// Primary Win32 Language Identifiers (LANG_*)
pub const LANG_NEUTRAL: u16 = 0x00;
pub const LANG_ARABIC: u16 = 0x01;
pub const LANG_BULGARIAN: u16 = 0x02;
pub const LANG_CATALAN: u16 = 0x03;
pub const LANG_CHINESE: u16 = 0x04;
pub const LANG_CZECH: u16 = 0x05;
pub const LANG_DANISH: u16 = 0x06;
pub const LANG_GERMAN: u16 = 0x07;
pub const LANG_GREEK: u16 = 0x08;
pub const LANG_ENGLISH: u16 = 0x09;
pub const LANG_SPANISH: u16 = 0x0a;
pub const LANG_FINNISH: u16 = 0x0b;
pub const LANG_FRENCH: u16 = 0x0c;
pub const LANG_HEBREW: u16 = 0x0d;
pub const LANG_HUNGARIAN: u16 = 0x0e;
pub const LANG_ICELANDIC: u16 = 0x0f;
pub const LANG_ITALIAN: u16 = 0x10;
pub const LANG_JAPANESE: u16 = 0x11;
pub const LANG_KOREAN: u16 = 0x12;
pub const LANG_DUTCH: u16 = 0x13;
pub const LANG_NORWEGIAN: u16 = 0x14;
pub const LANG_POLISH: u16 = 0x15;
pub const LANG_PORTUGUESE: u16 = 0x16;
pub const LANG_ROMANIAN: u16 = 0x18;
pub const LANG_RUSSIAN: u16 = 0x19;
pub const LANG_CROATIAN: u16 = 0x1a;
pub const LANG_SLOVAK: u16 = 0x1b;
pub const LANG_SWEDISH: u16 = 0x1d;
pub const LANG_THAI: u16 = 0x1e;
pub const LANG_TURKISH: u16 = 0x1f;
pub const LANG_UKRAINIAN: u16 = 0x22;
pub const LANG_VIETNAMESE: u16 = 0x2a;
pub const LANG_HINDI: u16 = 0x39;
pub const LANG_INVARIANT: u16 = 0x7f;

pub fn primaryLangId(lang_id: u32): u16 {
    return @truncate(lang_id & 0x03ff);
}

pub fn subLangId(lang_id: u32): u16 {
    return @truncate((lang_id >> 10) & 0x3f);
}

pub fn langIdToStr(lang_id: u32): []const u8 {
    switch (primaryLangId(lang_id)) {
        LANG_NEUTRAL => return "NEUTRAL",
        LANG_ARABIC => return "ARABIC",
        LANG_BULGARIAN => return "BULGARIAN",
        LANG_CATALAN => return "CATALAN",
        LANG_CHINESE => return "CHINESE",
        LANG_CZECH => return "CZECH",
        LANG_DANISH => return "DANISH",
        LANG_GERMAN => return "GERMAN",
        LANG_GREEK => return "GREEK",
        LANG_ENGLISH => return "ENGLISH",
        LANG_SPANISH => return "SPANISH",
        LANG_FINNISH => return "FINNISH",
        LANG_FRENCH => return "FRENCH",
        LANG_HEBREW => return "HEBREW",
        LANG_HUNGARIAN => return "HUNGARIAN",
        LANG_ICELANDIC => return "ICELANDIC",
        LANG_ITALIAN => return "ITALIAN",
        LANG_JAPANESE => return "JAPANESE",
        LANG_KOREAN => return "KOREAN",
        LANG_DUTCH => return "DUTCH",
        LANG_NORWEGIAN => return "NORWEGIAN",
        LANG_POLISH => return "POLISH",
        LANG_PORTUGUESE => return "PORTUGUESE",
        LANG_ROMANIAN => return "ROMANIAN",
        LANG_RUSSIAN => return "RUSSIAN",
        LANG_CROATIAN => return "CROATIAN",
        LANG_SLOVAK => return "SLOVAK",
        LANG_SWEDISH => return "SWEDISH",
        LANG_THAI => return "THAI",
        LANG_TURKISH => return "TURKISH",
        LANG_UKRAINIAN => return "UKRAINIAN",
        LANG_VIETNAMESE => return "VIETNAMESE",
        LANG_HINDI => return "HINDI",
        LANG_INVARIANT => return "INVARIANT",
        else => return "UNKNOWN_LANG",
    }
}

/// `GRPICONDIRENTRY` (14 bytes) inside an `RT_GROUP_ICON` resource.
pub struct GrpIconDirEntry {
    pub width: u8;
    pub height: u8;
    pub color_count: u8;
    pub reserved: u8;
    pub planes: u16;
    pub bit_count: u16;
    pub bytes_in_res: u32;
    pub id: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !GrpIconDirEntry {
        const end = try checkedAdd(offset.*, 14);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const width = try greadU8(bytes, offset);
        const height = try greadU8(bytes, offset);
        const color_count = try greadU8(bytes, offset);
        const reserved = try greadU8(bytes, offset);
        const planes = try greadU16(bytes, offset, LE);
        const bit_count = try greadU16(bytes, offset, LE);
        const bytes_in_res = try greadU32(bytes, offset, LE);
        const id = try greadU16(bytes, offset, LE);
        return GrpIconDirEntry{
            width: width,
            height: height,
            color_count: color_count,
            reserved: reserved,
            planes: planes,
            bit_count: bit_count,
            bytes_in_res: bytes_in_res,
            id: id,
        };
    }
}

/// `GRPICONDIR` header + entries for `RT_GROUP_ICON`.
pub struct GrpIconDir {
    pub reserved: u16;
    pub typ: u16;
    pub count: u16;
    pub entries: std.ArrayListUnmanaged(GrpIconDirEntry);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !GrpIconDir {
        if (bytes.len < 6) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const reserved = try greadU16(bytes, *off, LE);
        const typ = try greadU16(bytes, *off, LE);
        const count = try greadU16(bytes, *off, LE);

        let entries = ManagedVec<GrpIconDirEntry>.init(allocator);
        let i: u16 = 0;
        while (i < count) {
            const e = try GrpIconDirEntry.parse(bytes, *off);
            entries.push(e) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return GrpIconDir{
            reserved: reserved,
            typ: typ,
            count: count,
            entries: entries,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }
}

/// Parses an `RT_STRING` resource bundle (up to 16 length-prefixed UTF-16LE strings).
pub fn parseStringTableBundle(allocator: std.mem.Allocator, bytes: []const u8): !std.ArrayListUnmanaged([]u8) {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe { allocator.free(out.items[k]); }
            k += 1;
        }
        out.deinit(allocator);
    }

    let off: usize = 0;
    let slot: usize = 0;
    while (slot < 16 and off + 2 <= bytes.len) {
        const char_len: usize = @as(usize, try greadU16(bytes, *off, LE));
        const end = try checkedAdd(off, char_len * 2);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let sbuf = std.ArrayListUnmanaged(u8).empty;
        errdefer sbuf.deinit(allocator);
        let i: usize = 0;
        while (i < char_len) {
            const unit = try greadU16(bytes, *off, LE);
            if (unit < 0x80) {
                sbuf.append(allocator, @truncate(unit)) catch return GoblinError.OutOfMemory;
            } else if (unit < 0x800) {
                sbuf.append(allocator, @truncate(0xc0 | (unit >> 6))) catch return GoblinError.OutOfMemory;
                sbuf.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
            } else {
                sbuf.append(allocator, @truncate(0xe0 | (unit >> 12))) catch return GoblinError.OutOfMemory;
                sbuf.append(allocator, @truncate(0x80 | ((unit >> 6) & 0x3f))) catch return GoblinError.OutOfMemory;
                sbuf.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }
        const owned = sbuf.toOwnedSlice(allocator) catch return GoblinError.OutOfMemory;
        out.append(allocator, owned) catch {
            unsafe { allocator.free(owned); }
            return GoblinError.OutOfMemory;
        };
        slot += 1;
    }
    return out;
}

/// Standard Win32 `DLGTEMPLATE` header (18 bytes) inside `RT_DIALOG`.
pub struct DialogTemplateHeader {
    pub style: u32;
    pub dw_extended_style: u32;
    pub cdit: u16;
    pub x: i16;
    pub y: i16;
    pub cx: i16;
    pub cy: i16;

    pub static fn parse(bytes: []const u8): !DialogTemplateHeader {
        if (bytes.len < 18) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const style = try greadU32(bytes, *off, LE);
        const ex_style = try greadU32(bytes, *off, LE);
        const cdit = try greadU16(bytes, *off, LE);
        const x = try greadI16(bytes, *off, LE);
        const y = try greadI16(bytes, *off, LE);
        const cx = try greadI16(bytes, *off, LE);
        const cy = try greadI16(bytes, *off, LE);
        return DialogTemplateHeader{
            style: style,
            dw_extended_style: ex_style,
            cdit: cdit,
            x: x,
            y: y,
            cx: cx,
            cy: cy,
        };
    }
}

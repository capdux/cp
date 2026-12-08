// OpenType / TrueType platform, encoding, and language ID tables.
// Ported from fontkit@3.0.0 src/encodings.js.

const std = @import("std");

pub const PLATFORM_UNICODE: u16 = 0;
pub const PLATFORM_MACINTOSH: u16 = 1;
pub const PLATFORM_ISO: u16 = 2;
pub const PLATFORM_WINDOWS: u16 = 3;
pub const PLATFORM_CUSTOM: u16 = 4;

/// Return the canonical encoding name for a (platformID, encodingID, languageID) tuple.
pub fn getEncoding(platformID: u16, encodingID: u16, languageID: u16): []const u8 {
    if (platformID == PLATFORM_UNICODE) {
        return "utf16be";
    }
    if (platformID == PLATFORM_WINDOWS) {
        if (encodingID == 0 or encodingID == 1 or encodingID == 10) return "utf16be";
        if (encodingID == 2) return "shift_jis";
        if (encodingID == 3) return "gb18030";
        if (encodingID == 4) return "big5";
        if (encodingID == 5) return "euc-kr";
        if (encodingID == 6) return "johab";
        return "utf16be";
    }
    if (platformID == PLATFORM_MACINTOSH) {
        if (encodingID == 0) {
            if (languageID == 15) return "x-mac-icelandic";
            if (languageID == 17) return "x-mac-turkish";
            if (languageID == 18) return "x-mac-croatian";
            if (languageID == 37) return "x-mac-romanian";
            return "macintosh";
        }
        if (encodingID == 1) return "shift_jis";
        if (encodingID == 2) return "big5";
        if (encodingID == 3) return "euc-kr";
        if (encodingID == 4) return "x-mac-arabic";
        if (encodingID == 5) return "x-mac-hebrew";
        if (encodingID == 6) return "x-mac-greek";
        if (encodingID == 7) return "x-mac-cyrillic";
        if (encodingID == 25) return "gb18030";
        if (encodingID == 29) return "x-mac-ce";
        return "macintosh";
    }
    if (platformID == PLATFORM_ISO) {
        if (encodingID == 0) return "ascii";
        if (encodingID == 1) return "utf16be";
        if (encodingID == 2) return "iso-8859-1";
    }
    return "ascii";
}

/// Check whether an encoding name is a single-byte encoding.
pub fn isSingleByteEncoding(encoding: []const u8): bool {
    return std.mem.eql(u8, encoding, "ascii") or
        std.mem.eql(u8, encoding, "macintosh") or
        std.mem.eql(u8, encoding, "iso-8859-1") or
        std.mem.eql(u8, encoding, "x-mac-roman") or
        std.mem.eql(u8, encoding, "x-mac-icelandic") or
        std.mem.eql(u8, encoding, "x-mac-turkish") or
        std.mem.eql(u8, encoding, "x-mac-croatian") or
        std.mem.eql(u8, encoding, "x-mac-romanian") or
        std.mem.eql(u8, encoding, "x-mac-ce") or
        std.mem.eql(u8, encoding, "x-mac-cyrillic") or
        std.mem.eql(u8, encoding, "x-mac-greek") or
        std.mem.eql(u8, encoding, "x-mac-hebrew") or
        std.mem.eql(u8, encoding, "x-mac-arabic");
}

/// Map a MacRoman byte (0x80..0xFF) to its Unicode code point.
pub const MAC_ROMAN_HIGH: [128]u16 = [
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,
    0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
    0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,
    0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
    0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,
    0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
    0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
    0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
    0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,
    0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,
    0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,
    0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,
    0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,
];

/// Map a Macintosh or Windows language ID to a BCP-47 language tag.
pub fn getLanguageTag(platformID: u16, languageID: u16): []const u8 {
    if (platformID == PLATFORM_MACINTOSH) {
        if (languageID == 0) return "en";
        if (languageID == 1) return "fr";
        if (languageID == 2) return "de";
        if (languageID == 3) return "it";
        if (languageID == 4) return "nl";
        if (languageID == 5) return "sv";
        if (languageID == 6) return "es";
        if (languageID == 7) return "da";
        if (languageID == 8) return "pt";
        if (languageID == 9) return "no";
        if (languageID == 10) return "he";
        if (languageID == 11) return "ja";
        if (languageID == 12) return "ar";
        if (languageID == 13) return "fi";
        if (languageID == 14) return "el";
        if (languageID == 15) return "is";
        if (languageID == 17) return "tr";
        if (languageID == 18) return "hr";
        if (languageID == 19) return "zh-Hant";
        if (languageID == 21) return "hi";
        if (languageID == 22) return "th";
        if (languageID == 23) return "ko";
        if (languageID == 25) return "pl";
        if (languageID == 26) return "hu";
        if (languageID == 32) return "ru";
        if (languageID == 33) return "zh-Hans";
        if (languageID == 37) return "ro";
        if (languageID == 38) return "cs";
        if (languageID == 39) return "sk";
        if (languageID == 45) return "uk";
        if (languageID == 80) return "vi";
        return "en";
    }
    if (platformID == PLATFORM_WINDOWS) {
        if (languageID == 0x0409 or languageID == 0x0809 or languageID == 0x0C09) return "en";
        if (languageID == 0x040C) return "fr";
        if (languageID == 0x0407) return "de";
        if (languageID == 0x0410) return "it";
        if (languageID == 0x0413) return "nl";
        if (languageID == 0x041D) return "sv";
        if (languageID == 0x040A or languageID == 0x0C0A) return "es";
        if (languageID == 0x0406) return "da";
        if (languageID == 0x0416 or languageID == 0x0816) return "pt";
        if (languageID == 0x0414) return "no";
        if (languageID == 0x040D) return "he";
        if (languageID == 0x0411) return "ja";
        if (languageID == 0x0401) return "ar";
        if (languageID == 0x040B) return "fi";
        if (languageID == 0x0408) return "el";
        if (languageID == 0x041F) return "tr";
        if (languageID == 0x0404) return "zh-Hant";
        if (languageID == 0x0804) return "zh-Hans";
        if (languageID == 0x0439) return "hi";
        if (languageID == 0x041E) return "th";
        if (languageID == 0x0412) return "ko";
        if (languageID == 0x0415) return "pl";
        if (languageID == 0x040E) return "hu";
        if (languageID == 0x0419) return "ru";
        if (languageID == 0x0418) return "ro";
        if (languageID == 0x0405) return "cs";
        if (languageID == 0x041B) return "sk";
        if (languageID == 0x0422) return "uk";
        if (languageID == 0x042A) return "vi";
        return "en";
    }
    return "en";
}

/// Decode a name table byte slice according to platformID/encodingID/languageID into UTF-8.
pub fn decodeNameString(allocator: std.mem.Allocator, platformID: u16, encodingID: u16, languageID: u16, raw: []const u8): ![]u8 {
    const enc = getEncoding(platformID, encodingID, languageID);
    if (std.mem.eql(u8, enc, "utf16be")) {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i + 1 < raw.len) {
            const unit = (@as(u32, raw[i]) << 8) | @as(u32, raw[i + 1]);
            i += 2;
            let cp: u32 = unit;
            if (unit >= 0xD800 and unit <= 0xDBFF and i + 1 < raw.len) {
                const low = (@as(u32, raw[i]) << 8) | @as(u32, raw[i + 1]);
                if (low >= 0xDC00 and low <= 0xDFFF) {
                    cp = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                    i += 2;
                }
            }
            if (cp < 0x80) {
                try out.append(allocator, @as(u8, @intCast(cp)));
            } else if (cp < 0x800) {
                try out.append(allocator, @as(u8, @intCast(0xC0 | (cp >> 6))));
                try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
            } else if (cp < 0x10000) {
                try out.append(allocator, @as(u8, @intCast(0xE0 | (cp >> 12))));
                try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
                try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
            } else {
                try out.append(allocator, @as(u8, @intCast(0xF0 | (cp >> 18))));
                try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))));
                try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
                try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    // Single-byte MacRoman / ASCII decoding
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < raw.len) {
        const b = raw[i];
        if (b < 0x80) {
            try out.append(allocator, b);
        } else {
            const cp: u32 = @as(u32, MAC_ROMAN_HIGH[@as(usize, b - 0x80)]);
            if (cp < 0x800) {
                try out.append(allocator, @as(u8, @intCast(0xC0 | (cp >> 6))));
                try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
            } else {
                try out.append(allocator, @as(u8, @intCast(0xE0 | (cp >> 12))));
                try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
                try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
            }
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

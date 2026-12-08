// packages/nodemailer/src/charset_codec.cp
// Email MIME charset normalization, BOM detection/stripping, and legacy
// 8-bit (ISO-8859-1 / Windows-1252 / US-ASCII) to UTF-8 transcoders.

import { trim } from "cap:ascii";

const std = @import("std");

pub const EmailCharset = enum(u8) {
    utf8 = 0,
    us_ascii = 1,
    iso_8859_1 = 2,
    windows_1252 = 3,
    utf16_le = 4,
    utf16_be = 5,
    unknown = 6,

    pub fn canonicalName(): []const u8 {
        return switch (_) {
            .utf8 => "utf-8",
            .us_ascii => "us-ascii",
            .iso_8859_1 => "iso-8859-1",
            .windows_1252 => "windows-1252",
            .utf16_le => "utf-16le",
            .utf16_be => "utf-16be",
            .unknown => "utf-8",
        };
    }
};

pub fn resolveEmailCharset(name: []const u8): EmailCharset {
    const c = trim(name);
    if (std.ascii.eqlIgnoreCase(c, "utf-8") or std.ascii.eqlIgnoreCase(c, "utf8")) return .utf8;
    if (std.ascii.eqlIgnoreCase(c, "us-ascii") or std.ascii.eqlIgnoreCase(c, "ascii") or std.ascii.eqlIgnoreCase(c, "ansi_x3.4-1968")) return .us_ascii;
    if (std.ascii.eqlIgnoreCase(c, "iso-8859-1") or std.ascii.eqlIgnoreCase(c, "latin1") or std.ascii.eqlIgnoreCase(c, "latin-1") or std.ascii.eqlIgnoreCase(c, "iso_8859-1")) return .iso_8859_1;
    if (std.ascii.eqlIgnoreCase(c, "windows-1252") or std.ascii.eqlIgnoreCase(c, "cp1252") or std.ascii.eqlIgnoreCase(c, "win-1252") or std.ascii.eqlIgnoreCase(c, "x-cp1252")) return .windows_1252;
    if (std.ascii.eqlIgnoreCase(c, "utf-16le") or std.ascii.eqlIgnoreCase(c, "utf16le")) return .utf16_le;
    if (std.ascii.eqlIgnoreCase(c, "utf-16be") or std.ascii.eqlIgnoreCase(c, "utf16be")) return .utf16_be;
    return .unknown;
}

/// Windows-1252 0x80..0x9F code point mapping table.
const WIN1252_HIGH_MAP: [32]u21 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
];

pub fn stripBom(data: []const u8): []const u8 {
    if (data.len >= 3 and data[0] == 0xEF and data[1] == 0xBB and data[2] == 0xBF) {
        return data[3..];
    }
    if (data.len >= 2 and ((data[0] == 0xFF and data[1] == 0xFE) or (data[0] == 0xFE and data[1] == 0xFF))) {
        return data[2..];
    }
    return data;
}

pub fn detectBomCharset(data: []const u8): EmailCharset? {
    if (data.len >= 3 and data[0] == 0xEF and data[1] == 0xBB and data[2] == 0xBF) return .utf8;
    if (data.len >= 2 and data[0] == 0xFF and data[1] == 0xFE) return .utf16_le;
    if (data.len >= 2 and data[0] == 0xFE and data[1] == 0xFF) return .utf16_be;
    return null;
}

pub fn decodeLatin1ToUtf8(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let buf: [4]u8 = undefined;
    for (b of input) {
        if (b < 0x80) {
            try out.append(alloc, b);
        } else {
            const n = std.unicode.utf8Encode(@as(u21, b), &buf) catch 1;
            try out.appendSlice(alloc, buf[0..n]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn decodeWindows1252ToUtf8(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let buf: [4]u8 = undefined;
    for (b of input) {
        if (b < 0x80) {
            try out.append(alloc, b);
        } else if (b >= 0x80 and b <= 0x9F) {
            const cp = WIN1252_HIGH_MAP[usize(b - 0x80)];
            const n = std.unicode.utf8Encode(cp, &buf) catch 1;
            try out.appendSlice(alloc, buf[0..n]);
        } else {
            const n = std.unicode.utf8Encode(@as(u21, b), &buf) catch 1;
            try out.appendSlice(alloc, buf[0..n]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn decodeUtf16ToUtf8(alloc: std.mem.Allocator, input: []const u8, is_le: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let buf: [4]u8 = undefined;
    let i: usize = 0;
    while (i + 1 < input.len) {
        const u: u16 = if (is_le)
            u16(input[i]) | (u16(input[i + 1]) << 8)
        else
            (u16(input[i]) << 8) | u16(input[i + 1]);
        i += 2;
        if (u >= 0xD800 and u <= 0xDBFF and i + 1 < input.len) {
            const low_unit: u16 = if (is_le)
                u16(input[i]) | (u16(input[i + 1]) << 8)
            else
                (u16(input[i]) << 8) | u16(input[i + 1]);
            if (low_unit >= 0xDC00 and low_unit <= 0xDFFF) {
                i += 2;
                const cp: u21 = (@as(u21, u - 0xD800) << 10) + @as(u21, low_unit - 0xDC00) + 0x10000;
                const n = std.unicode.utf8Encode(cp, &buf) catch continue;
                try out.appendSlice(alloc, buf[0..n]);
                continue;
            }
        }
        const n = std.unicode.utf8Encode(@as(u21, u), &buf) catch continue;
        try out.appendSlice(alloc, buf[0..n]);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn decodeEmailText(alloc: std.mem.Allocator, raw: []const u8, charset_name: []const u8): ![]u8 {
    const bom_cs = detectBomCharset(raw);
    const data = stripBom(raw);
    const cs = bom_cs orelse resolveEmailCharset(charset_name);
    return switch (cs) {
        .utf8, .us_ascii, .unknown => try alloc.dupe(u8, data),
        .iso_8859_1 => try decodeLatin1ToUtf8(alloc, data),
        .windows_1252 => try decodeWindows1252ToUtf8(alloc, data),
        .utf16_le => try decodeUtf16ToUtf8(alloc, data, true),
        .utf16_be => try decodeUtf16ToUtf8(alloc, data, false),
    };
}

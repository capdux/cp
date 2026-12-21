// attohttpc/src/charsets.cp
// Text charset detection and decoding matching crates.io/attohttpc@0.32.0 (src/charsets.rs).

const std = @import("std");
import { eqIgnoreCase, isSpace } from "cap:ascii";
import { encodeCodepoint } from "cap:utf8";

/// Supported character encodings for HTTP text responses (`attohttpc::Charset`).
pub enum Charset: u8 {
    Utf8 = 0,
    Iso8859_1 = 1,
    Windows1252 = 2,
    Ascii = 3,
    Utf16Le = 4,
    Utf16Be = 5,
}

/// Windows-1252 C1 range (0x80..=0x9F) Unicode codepoint mapping.
const WIN1252_C1: [32]u32 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
];

/// Canonical name for a `Charset`.
pub fn charsetName(cs: Charset): []const u8 {
    return switch (cs) {
        Charset.Utf8 => "utf-8",
        Charset.Iso8859_1 => "iso-8859-1",
        Charset.Windows1252 => "windows-1252",
        Charset.Ascii => "us-ascii",
        Charset.Utf16Le => "utf-16le",
        Charset.Utf16Be => "utf-16be",
    };
}

/// Parses an IANA charset label into a `Charset` variant, or `null` if unknown.
pub fn parseCharsetLabel(raw: []const u8): Charset? {
    const label = std.mem.trim(u8, raw, " \t\r\n\"'");
    if (eqIgnoreCase(label, "utf-8") or eqIgnoreCase(label, "utf8")) return Charset.Utf8;
    if (eqIgnoreCase(label, "iso-8859-1") or eqIgnoreCase(label, "latin1") or eqIgnoreCase(label, "latin-1")) return Charset.Iso8859_1;
    if (eqIgnoreCase(label, "windows-1252") or eqIgnoreCase(label, "cp1252") or eqIgnoreCase(label, "x-cp1252")) return Charset.Windows1252;
    if (eqIgnoreCase(label, "us-ascii") or eqIgnoreCase(label, "ascii")) return Charset.Ascii;
    if (eqIgnoreCase(label, "utf-16le") or eqIgnoreCase(label, "utf-16")) return Charset.Utf16Le;
    if (eqIgnoreCase(label, "utf-16be")) return Charset.Utf16Be;
    return null;
}

/// Extracts `charset=...` from an HTTP `Content-Type` header value.
pub fn extractCharsetFromContentType(content_type: []const u8): Charset? {
    let i: usize = 0;
    while (i < content_type.len) {
        while (i < content_type.len and content_type[i] != ';') i += 1;
        if (i >= content_type.len) break;
        i += 1; // skip ';'
        while (i < content_type.len and isSpace(content_type[i])) i += 1;
        const param_start = i;
        while (i < content_type.len and content_type[i] != '=' and content_type[i] != ';') i += 1;
        const param_name = std.mem.trim(u8, content_type[param_start..i], " \t");
        if (i < content_type.len and content_type[i] == '=') {
            i += 1;
            const val_start = i;
            while (i < content_type.len and content_type[i] != ';') i += 1;
            if (eqIgnoreCase(param_name, "charset")) {
                return parseCharsetLabel(content_type[val_start..i]);
            }
        }
    }
    return null;
}

/// Detects a leading Unicode BOM and returns the detected charset and BOM byte length.
pub struct BomDetection {
    pub charset: Charset?,
    pub bom_len: usize,
}

pub fn detectBom(bytes: []const u8): BomDetection {
    if (bytes.len >= 3 and bytes[0] == 0xEF and bytes[1] == 0xBB and bytes[2] == 0xBF) {
        return BomDetection { charset: Charset.Utf8, bom_len: 3 };
    }
    if (bytes.len >= 2 and bytes[0] == 0xFF and bytes[1] == 0xFE) {
        return BomDetection { charset: Charset.Utf16Le, bom_len: 2 };
    }
    if (bytes.len >= 2 and bytes[0] == 0xFE and bytes[1] == 0xFF) {
        return BomDetection { charset: Charset.Utf16Be, bom_len: 2 };
    }
    return BomDetection { charset: null, bom_len: 0 };
}

fn appendCodepoint(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cp: u32): !void {
    let tmp: [4]u8 = undefined;
    const n = encodeCodepoint(cp, tmp[0..]);
    if (n > 0) {
        try out.appendSlice(allocator, tmp[0..n]);
    } else {
        try out.appendSlice(allocator, "\xEF\xBF\xBD");
    }
}

/// Decodes raw bytes using `charset` (with BOM sniffing override) into a newly allocated UTF-8 string.
pub fn decodeToUtf8Alloc(allocator: std.mem.Allocator, raw: []const u8, default_charset: Charset): ![]u8 {
    const bom = detectBom(raw);
    const cs = bom.charset ?? default_charset;
    const data = raw[bom.bom_len..];

    if (cs == Charset.Utf8) {
        return unsafe { allocator.dupe(u8, data) };
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    if (cs == Charset.Ascii) {
        for (b of data) {
            if (b < 0x80) {
                try out.append(allocator, b);
            } else {
                try out.appendSlice(allocator, "\xEF\xBF\xBD");
            }
        }
        return out.toOwnedSlice(allocator);
    }

    if (cs == Charset.Iso8859_1) {
        for (b of data) {
            if (b < 0x80) {
                try out.append(allocator, b);
            } else {
                try appendCodepoint(allocator, &out, b as u32);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    if (cs == Charset.Windows1252) {
        for (b of data) {
            if (b < 0x80) {
                try out.append(allocator, b);
            } else if (b >= 0x80 and b <= 0x9F) {
                try appendCodepoint(allocator, &out, WIN1252_C1[(b - 0x80) as usize]);
            } else {
                try appendCodepoint(allocator, &out, b as u32);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    // UTF-16LE / UTF-16BE
    const is_be = cs == Charset.Utf16Be;
    let i: usize = 0;
    while (i + 1 < data.len) {
        const u: u16 = if (is_be)
            (((data[i] as u16) << 8) | (data[i + 1] as u16))
        else
            ((data[i] as u16) | ((data[i + 1] as u16) << 8));
        i += 2;
        if (u >= 0xD800 and u <= 0xDBFF and i + 1 < data.len) {
            const lo: u16 = if (is_be)
                (((data[i] as u16) << 8) | (data[i + 1] as u16))
            else
                ((data[i] as u16) | ((data[i + 1] as u16) << 8));
            if (lo >= 0xDC00 and lo <= 0xDFFF) {
                i += 2;
                const cp: u32 = 0x10000 + ((((u - 0xD800) as u32) << 10) | ((lo - 0xDC00) as u32));
                try appendCodepoint(allocator, &out, cp);
                continue;
            }
        }
        try appendCodepoint(allocator, &out, u as u32);
    }
    return out.toOwnedSlice(allocator);
}

export {
    Charset,
    charsetName,
    parseCharsetLabel,
    extractCharsetFromContentType,
    BomDetection,
    detectBom,
    decodeToUtf8Alloc,
};

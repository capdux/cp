// KaTeX Unicode Accents Mapping
// Ported from src/unicodeAccents.js
const std = @import("std");

pub struct UnicodeAccentEntry {
    codepoint: u32,
    utf8: []const u8,
    textCmd: []const u8,
    mathCmd: ([]const u8)?,
}

pub const UNICODE_ACCENTS: [12]UnicodeAccentEntry = [
    UnicodeAccentEntry{ codepoint: 0x0300, utf8: "\xcc\x80", textCmd: "\\`", mathCmd: "\\grave" },
    UnicodeAccentEntry{ codepoint: 0x0301, utf8: "\xcc\x81", textCmd: "\\'", mathCmd: "\\acute" },
    UnicodeAccentEntry{ codepoint: 0x0302, utf8: "\xcc\x82", textCmd: "\\^", mathCmd: "\\hat" },
    UnicodeAccentEntry{ codepoint: 0x0303, utf8: "\xcc\x83", textCmd: "\\~", mathCmd: "\\tilde" },
    UnicodeAccentEntry{ codepoint: 0x0304, utf8: "\xcc\x84", textCmd: "\\=", mathCmd: "\\bar" },
    UnicodeAccentEntry{ codepoint: 0x0306, utf8: "\xcc\x86", textCmd: "\\u", mathCmd: "\\breve" },
    UnicodeAccentEntry{ codepoint: 0x0307, utf8: "\xcc\x87", textCmd: "\\.", mathCmd: "\\dot" },
    UnicodeAccentEntry{ codepoint: 0x0308, utf8: "\xcc\x88", textCmd: "\\\"", mathCmd: "\\ddot" },
    UnicodeAccentEntry{ codepoint: 0x030A, utf8: "\xcc\x8a", textCmd: "\\r", mathCmd: "\\mathring" },
    UnicodeAccentEntry{ codepoint: 0x030B, utf8: "\xcc\x8b", textCmd: "\\H", mathCmd: null },
    UnicodeAccentEntry{ codepoint: 0x030C, utf8: "\xcc\x8c", textCmd: "\\v", mathCmd: "\\check" },
    UnicodeAccentEntry{ codepoint: 0x0327, utf8: "\xcc\xa7", textCmd: "\\c", mathCmd: null },
];

pub fn lookupUnicodeAccentByCodepoint(cp: u32): UnicodeAccentEntry? {
    for (entry of UNICODE_ACCENTS) {
        if (entry.codepoint == cp) return entry;
    }
    return null;
}

pub fn lookupUnicodeAccentByUtf8(s: []const u8): UnicodeAccentEntry? {
    for (entry of UNICODE_ACCENTS) {
        if (std.mem.eql(u8, entry.utf8, s)) return entry;
    }
    return null;
}

pub fn isCombiningAccentCodepoint(cp: u32): bool {
    return lookupUnicodeAccentByCodepoint(cp) != null;
}

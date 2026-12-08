// KaTeX Unicode Subscript and Superscript Helpers
// Ported from src/unicodeSupOrSub.ts
const std = @import("std");

pub struct UnicodeScriptEntry {
    codepoint: u32,
    replacement: []const u8,
    isSub: bool,
}

pub const UNICODE_SUB_AND_SUP: [102]UnicodeScriptEntry = [
    // Subscripts
    UnicodeScriptEntry{ codepoint: 0x208A, replacement: "+", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x208B, replacement: "-", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x208C, replacement: "=", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x208D, replacement: "(", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x208E, replacement: ")", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2080, replacement: "0", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2081, replacement: "1", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2082, replacement: "2", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2083, replacement: "3", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2084, replacement: "4", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2085, replacement: "5", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2086, replacement: "6", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2087, replacement: "7", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2088, replacement: "8", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2089, replacement: "9", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2090, replacement: "a", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2091, replacement: "e", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2095, replacement: "h", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D62, replacement: "i", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2C7C, replacement: "j", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2096, replacement: "k", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2097, replacement: "l", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2098, replacement: "m", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2099, replacement: "n", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2092, replacement: "o", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x209A, replacement: "p", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D63, replacement: "r", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x209B, replacement: "s", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x209C, replacement: "t", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D64, replacement: "u", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D65, replacement: "v", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x2093, replacement: "x", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D66, replacement: "\xce\xb2", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D67, replacement: "\xce\xb3", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D68, replacement: "\xcf\x81", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D69, replacement: "\xcf\x95", isSub: true },
    UnicodeScriptEntry{ codepoint: 0x1D6A, replacement: "\xcf\x87", isSub: true },
    // Superscripts
    UnicodeScriptEntry{ codepoint: 0x207A, replacement: "+", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x207B, replacement: "-", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x207C, replacement: "=", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x207D, replacement: "(", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x207E, replacement: ")", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2070, replacement: "0", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x00B9, replacement: "1", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x00B2, replacement: "2", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x00B3, replacement: "3", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2074, replacement: "4", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2075, replacement: "5", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2076, replacement: "6", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2077, replacement: "7", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2078, replacement: "8", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2079, replacement: "9", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D2C, replacement: "A", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D2E, replacement: "B", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D30, replacement: "D", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D31, replacement: "E", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D33, replacement: "G", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D34, replacement: "H", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D35, replacement: "I", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D36, replacement: "J", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D37, replacement: "K", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D38, replacement: "L", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D39, replacement: "M", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D3A, replacement: "N", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D3C, replacement: "O", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D3E, replacement: "P", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D3F, replacement: "R", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D40, replacement: "T", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D41, replacement: "U", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2C7D, replacement: "V", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D42, replacement: "W", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D43, replacement: "a", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D47, replacement: "b", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D9C, replacement: "c", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D48, replacement: "d", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D49, replacement: "e", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1DA0, replacement: "f", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D4D, replacement: "g", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02B0, replacement: "h", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x2071, replacement: "i", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02B2, replacement: "j", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D4F, replacement: "k", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02E1, replacement: "l", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D50, replacement: "m", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x207F, replacement: "n", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D52, replacement: "o", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D56, replacement: "p", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02B3, replacement: "r", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02E2, replacement: "s", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D57, replacement: "t", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D58, replacement: "u", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D5B, replacement: "v", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02B7, replacement: "w", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02E3, replacement: "x", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x02B8, replacement: "y", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1DBB, replacement: "z", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D5D, replacement: "\xce\xb2", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D5E, replacement: "\xce\xb3", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D5F, replacement: "\xce\xb4", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D60, replacement: "\xcf\x95", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1D61, replacement: "\xcf\x87", isSub: false },
    UnicodeScriptEntry{ codepoint: 0x1DBF, replacement: "\xce\xb8", isSub: false },
];

pub fn lookupUnicodeSupOrSub(cp: u32): UnicodeScriptEntry? {
    for (entry of UNICODE_SUB_AND_SUP) {
        if (entry.codepoint == cp) return entry;
    }
    return null;
}

pub fn isUnicodeSub(cp: u32): bool {
    if (e := lookupUnicodeSupOrSub(cp)) {
        return e.isSub;
    }
    return false;
}

pub fn isUnicodeSup(cp: u32): bool {
    if (e := lookupUnicodeSupOrSub(cp)) {
        return !e.isSub;
    }
    return false;
}

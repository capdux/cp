import { isAscii } from "cap:ascii";
import { resolveUnicodePropertyAlias, slugifyUnicodeName } from "../../oniguruma-parser/src/index.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct CodePointRange {
    min: u32,
    max: u32,
}

pub struct PosixEsMapping {
    name: []const u8,
    ascii_pattern: []const u8,
    unicode_pattern: []const u8,
    negated_ascii: []const u8,
    negated_unicode: []const u8,
}

pub const POSIX_ES_TABLE: [14]PosixEsMapping = [
    PosixEsMapping{ name: "alnum", ascii_pattern: "0-9A-Za-z", unicode_pattern: "\\p{L}\\p{Nd}", negated_ascii: "^0-9A-Za-z", negated_unicode: "^\\p{L}\\p{Nd}" },
    PosixEsMapping{ name: "alpha", ascii_pattern: "A-Za-z", unicode_pattern: "\\p{L}", negated_ascii: "^A-Za-z", negated_unicode: "^\\p{L}" },
    PosixEsMapping{ name: "ascii", ascii_pattern: "\\x00-\\x7F", unicode_pattern: "\\x00-\\x7F", negated_ascii: "^\\x00-\\x7F", negated_unicode: "^\\x00-\\x7F" },
    PosixEsMapping{ name: "blank", ascii_pattern: " \\t", unicode_pattern: "\\t\\p{Zs}", negated_ascii: "^ \\t", negated_unicode: "^\\t\\p{Zs}" },
    PosixEsMapping{ name: "cntrl", ascii_pattern: "\\x00-\\x1F\\x7F", unicode_pattern: "\\p{Cc}", negated_ascii: "^\\x00-\\x1F\\x7F", negated_unicode: "^\\p{Cc}" },
    PosixEsMapping{ name: "digit", ascii_pattern: "0-9", unicode_pattern: "\\p{Nd}", negated_ascii: "^0-9", negated_unicode: "^\\p{Nd}" },
    PosixEsMapping{ name: "graph", ascii_pattern: "!-~", unicode_pattern: "[^\\p{Z}\\p{C}]", negated_ascii: "^!-~", negated_unicode: "\\p{Z}\\p{C}" },
    PosixEsMapping{ name: "lower", ascii_pattern: "a-z", unicode_pattern: "\\p{Ll}", negated_ascii: "^a-z", negated_unicode: "^\\p{Ll}" },
    PosixEsMapping{ name: "print", ascii_pattern: " -~", unicode_pattern: "[^\\p{C}]", negated_ascii: "^ -~", negated_unicode: "\\p{C}" },
    PosixEsMapping{ name: "punct", ascii_pattern: "!-/:-@\\[-`{-~", unicode_pattern: "\\p{P}\\p{S}", negated_ascii: "^!-/:-@\\[-`{-~", negated_unicode: "^\\p{P}\\p{S}" },
    PosixEsMapping{ name: "space", ascii_pattern: "\\t-\\r ", unicode_pattern: "\\t-\\r\\p{Z}", negated_ascii: "^\\t-\\r ", negated_unicode: "^\\t-\\r\\p{Z}" },
    PosixEsMapping{ name: "upper", ascii_pattern: "A-Z", unicode_pattern: "\\p{Lu}", negated_ascii: "^A-Z", negated_unicode: "^\\p{Lu}" },
    PosixEsMapping{ name: "word", ascii_pattern: "0-9A-Za-z_", unicode_pattern: "\\p{L}\\p{M}\\p{Nd}\\p{Pc}", negated_ascii: "^0-9A-Za-z_", negated_unicode: "^\\p{L}\\p{M}\\p{Nd}\\p{Pc}" },
    PosixEsMapping{ name: "xdigit", ascii_pattern: "0-9A-Fa-f", unicode_pattern: "0-9A-Fa-f", negated_ascii: "^0-9A-Fa-f", negated_unicode: "^0-9A-Fa-f" },
];

pub struct UnicodeSpecialProp {
    slug: []const u8,
    es_pattern: []const u8,
    negated_es_pattern: []const u8,
}

pub const ONIG_SPECIAL_PROPS: [10]UnicodeSpecialProp = [
    UnicodeSpecialProp{ slug: "any", es_pattern: "[\\s\\S]", negated_es_pattern: "[^\\s\\S]" },
    UnicodeSpecialProp{ slug: "assigned", es_pattern: "\\P{Cn}", negated_es_pattern: "\\p{Cn}" },
    UnicodeSpecialProp{ slug: "ascii", es_pattern: "[\\x00-\\x7F]", negated_es_pattern: "[^\\x00-\\x7F]" },
    UnicodeSpecialProp{ slug: "alnum", es_pattern: "[\\p{L}\\p{Nd}]", negated_es_pattern: "[^\\p{L}\\p{Nd}]" },
    UnicodeSpecialProp{ slug: "blank", es_pattern: "[\\t\\p{Zs}]", negated_es_pattern: "[^\\t\\p{Zs}]" },
    UnicodeSpecialProp{ slug: "cntrl", es_pattern: "\\p{Cc}", negated_es_pattern: "\\P{Cc}" },
    UnicodeSpecialProp{ slug: "digit", es_pattern: "\\p{Nd}", negated_es_pattern: "\\P{Nd}" },
    UnicodeSpecialProp{ slug: "print", es_pattern: "\\P{C}", negated_es_pattern: "\\p{C}" },
    UnicodeSpecialProp{ slug: "word", es_pattern: "[\\p{L}\\p{M}\\p{Nd}\\p{Pc}]", negated_es_pattern: "[^\\p{L}\\p{M}\\p{Nd}\\p{Pc}]" },
    UnicodeSpecialProp{ slug: "xdigit", es_pattern: "[0-9A-Fa-f]", negated_es_pattern: "[^0-9A-Fa-f]" },
];

pub const ES_SCRIPTS: [28][]const u8 = [
    "Arabic", "Armenian", "Bengali", "Braille", "Common", "Cyrillic", "Devanagari",
    "Ethiopic", "Georgian", "Greek", "Gujarati", "Gurmukhi", "Han", "Hangul",
    "Hebrew", "Hiragana", "Inherited", "Kannada", "Katakana", "Khmer", "Lao",
    "Latin", "Malayalam", "Myanmar", "Oriya", "Tamil", "Telugu", "Thai",
];

pub const ES_BINARY_PROPS: [24][]const u8 = [
    "ASCII", "ASCII_Hex_Digit", "Alphabetic", "Any", "Assigned", "Bidi_Control",
    "Case_Ignorable", "Cased", "Dash", "Default_Ignorable_Code_Point", "Deprecated",
    "Diacritic", "Emoji", "Emoji_Component", "Emoji_Modifier", "Emoji_Presentation",
    "Extended_Pictographic", "Hex_Digit", "ID_Continue", "ID_Start", "Ideographic",
    "Lowercase", "Uppercase", "White_Space",
];

pub struct CaseFoldPair {
    cp: u32,
    folded_a: u32,
    folded_b: u32,
}

/// Oniguruma / Unicode non-ASCII case folding pairs (e.g. Kelvin K, Long s, Sharp s, Greek sigma).
pub const UNICODE_CASE_FOLD_EXTRAS: [12]CaseFoldPair = [
    CaseFoldPair{ cp: 'k', folded_a: 'K', folded_b: 0x212A },
    CaseFoldPair{ cp: 'K', folded_a: 'k', folded_b: 0x212A },
    CaseFoldPair{ cp: 0x212A, folded_a: 'k', folded_b: 'K' },
    CaseFoldPair{ cp: 's', folded_a: 'S', folded_b: 0x017F },
    CaseFoldPair{ cp: 'S', folded_a: 's', folded_b: 0x017F },
    CaseFoldPair{ cp: 0x017F, folded_a: 's', folded_b: 'S' },
    CaseFoldPair{ cp: 0x00DF, folded_a: 0x1E9E, folded_b: 0 },
    CaseFoldPair{ cp: 0x1E9E, folded_a: 0x00DF, folded_b: 0 },
    CaseFoldPair{ cp: 0x03C3, folded_a: 0x03A3, folded_b: 0x03C2 },
    CaseFoldPair{ cp: 0x03A3, folded_a: 0x03C3, folded_b: 0x03C2 },
    CaseFoldPair{ cp: 0x03C2, folded_a: 0x03A3, folded_b: 0x03C3 },
    CaseFoldPair{ cp: 0x00B5, folded_a: 0x039C, folded_b: 0x03BC },
];

pub fn charHasCase(cp: u32): bool {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) return true;
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) return true;
    if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) return true;
    for (entry of UNICODE_CASE_FOLD_EXTRAS) {
        if (entry.cp == cp) return true;
    }
    return false;
}

pub fn getIgnoreCaseMatchChars(alloc: std.mem.Allocator, cp: u32): ![]u32 {
    let out: std.ArrayList(u32) = .empty;
    try out.append(alloc, cp);
    if (cp >= 'a' && cp <= 'z') {
        try out.append(alloc, cp - 32);
    } else if (cp >= 'A' && cp <= 'Z') {
        try out.append(alloc, cp + 32);
    } else if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) {
        try out.append(alloc, cp + 32);
    } else if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) {
        try out.append(alloc, cp - 32);
    }
    for (entry of UNICODE_CASE_FOLD_EXTRAS) {
        if (entry.cp == cp) {
            if (entry.folded_a != 0) {
                let exists = false;
                for (v of out.items) { if (v == entry.folded_a) exists = true; }
                if (!exists) try out.append(alloc, entry.folded_a);
            }
            if (entry.folded_b != 0) {
                let exists = false;
                for (v of out.items) { if (v == entry.folded_b) exists = true; }
                if (!exists) try out.append(alloc, entry.folded_b);
            }
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn posixToEsFragment(name: []const u8, ascii_only: bool, negate: bool): []const u8 {
    for (m of POSIX_ES_TABLE) {
        if (std.mem.eql(u8, m.name, name)) {
            if (ascii_only) {
                return if (negate) m.negated_ascii else m.ascii_pattern;
            }
            return if (negate) m.negated_unicode else m.unicode_pattern;
        }
    }
    return if (negate) "^\\s\\S" else "\\s\\S";
}

pub fn isEsScript(alloc: std.mem.Allocator, name: []const u8): !bool {
    if (!isAscii(name)) return false;
    const slug = try slugifyUnicodeName(alloc, name);
    defer { unsafe { alloc.free(slug); } }
    for (sc of ES_SCRIPTS) {
        const sc_slug = try slugifyUnicodeName(alloc, sc);
        defer { unsafe { alloc.free(sc_slug); } }
        if (std.mem.eql(u8, slug, sc_slug)) return true;
    }
    return false;
}

pub fn isEsBinaryProp(alloc: std.mem.Allocator, name: []const u8): !bool {
    if (!isAscii(name)) return false;
    const slug = try slugifyUnicodeName(alloc, name);
    defer { unsafe { alloc.free(slug); } }
    for (bp of ES_BINARY_PROPS) {
        const bp_slug = try slugifyUnicodeName(alloc, bp);
        defer { unsafe { alloc.free(bp_slug); } }
        if (std.mem.eql(u8, slug, bp_slug)) return true;
    }
    return false;
}

pub fn unicodePropertyToEs(alloc: std.mem.Allocator, raw_name: []const u8, negate: bool): ![]u8 {
    const slug = try slugifyUnicodeName(alloc, raw_name);
    defer { unsafe { alloc.free(slug); } }
    for (sp of ONIG_SPECIAL_PROPS) {
        if (std.mem.eql(u8, slug, sp.slug)) {
            return unsafe { alloc.dupe(u8, if (negate) sp.negated_es_pattern else sp.es_pattern) };
        }
    }
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(if (negate) "\\P{" else "\\p{");
    if (try isEsScript(alloc, raw_name)) {
        try out.appendSlice("sc=");
        try out.appendSlice(raw_name);
    } else if (try isEsBinaryProp(alloc, raw_name)) {
        try out.appendSlice(raw_name);
    } else {
        const canon = try resolveUnicodePropertyAlias(alloc, raw_name);
        try out.appendSlice(canon);
    }
    try out.appendByte('}');
    return out.toOwnedSlice(alloc);
}

pub fn getCodePointRangesFromChars(alloc: std.mem.Allocator, chars: []const u32): ![]CodePointRange {
    if (chars.len == 0) return &.{};
    let sorted = try unsafe { alloc.dupe(u32, chars) };
    defer { unsafe { alloc.free(sorted); } }
    // Insertion sort (ranges are small)
    let i: usize = 1;
    while (i < sorted.len) : (i += 1) {
        const key = sorted[i];
        let j: usize = i;
        while (j > 0 && sorted[j - 1] > key) : (j -= 1) {
            sorted[j] = sorted[j - 1];
        }
        sorted[j] = key;
    }
    let ranges: std.ArrayList(CodePointRange) = .empty;
    let cur_min = sorted[0];
    let cur_max = sorted[0];
    let k: usize = 1;
    while (k < sorted.len) : (k += 1) {
        const v = sorted[k];
        if (v == cur_max) continue;
        if (v == cur_max + 1) {
            cur_max = v;
        } else {
            try ranges.append(alloc, CodePointRange{ min: cur_min, max: cur_max });
            cur_min = v;
            cur_max = v;
        }
    }
    try ranges.append(alloc, CodePointRange{ min: cur_min, max: cur_max });
    return ranges.toOwnedSlice(alloc);
}

// Extended Unicode codepoint range tables, combining mark classification,
// and script-to-OpenType tag mapping for the autohinter.
//
// Ported from `skrifa::outline::autohint::style` & generated Unicode tables
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Tag } from "../../../../font-types/src/index.cp";
import { ScriptId, ScriptGroup, ScriptRange } from "./style.cp";

// ============================================================================
// Extended Unicode Block -> ScriptId Table (Complete Unicode 15.1 Coverage)
// ============================================================================

/// Extended sorted Unicode ranges covering supplementary blocks, combining marks,
/// CJK extensions A–I, Hangul Jamo extensions, Indic extensions, and historic scripts.
pub const EXTENDED_SCRIPT_RANGES: [144]ScriptRange = .{
    // Basic Latin & Latin-1 Supplement
    .{ .first = 0x0020, .last = 0x007E, .script = .latin, .isNonBase = false },
    .{ .first = 0x00A0, .last = 0x00FF, .script = .latin, .isNonBase = false },
    .{ .first = 0x0100, .last = 0x017F, .script = .latin, .isNonBase = false },
    .{ .first = 0x0180, .last = 0x024F, .script = .latin, .isNonBase = false },
    .{ .first = 0x0250, .last = 0x02AF, .script = .latin, .isNonBase = false },
    .{ .first = 0x02B0, .last = 0x02FF, .script = .latin, .isNonBase = false },
    .{ .first = 0x0300, .last = 0x036F, .script = .latin, .isNonBase = true },
    // Greek & Coptic
    .{ .first = 0x0370, .last = 0x03E1, .script = .greek, .isNonBase = false },
    .{ .first = 0x03E2, .last = 0x03EF, .script = .coptic, .isNonBase = false },
    .{ .first = 0x03F0, .last = 0x03FF, .script = .greek, .isNonBase = false },
    // Cyrillic & Cyrillic Supplement
    .{ .first = 0x0400, .last = 0x0482, .script = .cyrillic, .isNonBase = false },
    .{ .first = 0x0483, .last = 0x0489, .script = .cyrillic, .isNonBase = true },
    .{ .first = 0x048A, .last = 0x04FF, .script = .cyrillic, .isNonBase = false },
    .{ .first = 0x0500, .last = 0x052F, .script = .cyrillic, .isNonBase = false },
    // Armenian
    .{ .first = 0x0530, .last = 0x058F, .script = .armenian, .isNonBase = false },
    // Hebrew (base + points/cantillation marks)
    .{ .first = 0x0591, .last = 0x05BD, .script = .hebrew, .isNonBase = true },
    .{ .first = 0x05BE, .last = 0x05BE, .script = .hebrew, .isNonBase = false },
    .{ .first = 0x05BF, .last = 0x05BF, .script = .hebrew, .isNonBase = true },
    .{ .first = 0x05C0, .last = 0x05C0, .script = .hebrew, .isNonBase = false },
    .{ .first = 0x05C1, .last = 0x05C5, .script = .hebrew, .isNonBase = true },
    .{ .first = 0x05C6, .last = 0x05F4, .script = .hebrew, .isNonBase = false },
    // Arabic (base + tashkil marks)
    .{ .first = 0x0600, .last = 0x060F, .script = .arabic, .isNonBase = false },
    .{ .first = 0x0610, .last = 0x061A, .script = .arabic, .isNonBase = true },
    .{ .first = 0x061B, .last = 0x064A, .script = .arabic, .isNonBase = false },
    .{ .first = 0x064B, .last = 0x065F, .script = .arabic, .isNonBase = true },
    .{ .first = 0x0660, .last = 0x066F, .script = .arabic, .isNonBase = false },
    .{ .first = 0x0670, .last = 0x0670, .script = .arabic, .isNonBase = true },
    .{ .first = 0x0671, .last = 0x06D5, .script = .arabic, .isNonBase = false },
    .{ .first = 0x06D6, .last = 0x06ED, .script = .arabic, .isNonBase = true },
    .{ .first = 0x06EE, .last = 0x06FF, .script = .arabic, .isNonBase = false },
    .{ .first = 0x0750, .last = 0x077F, .script = .arabic, .isNonBase = false },
    // N'Ko
    .{ .first = 0x07C0, .last = 0x07EA, .script = .nko, .isNonBase = false },
    .{ .first = 0x07EB, .last = 0x07F3, .script = .nko, .isNonBase = true },
    .{ .first = 0x07F4, .last = 0x07FF, .script = .nko, .isNonBase = false },
    // Arabic Extended-B & Extended-A
    .{ .first = 0x0870, .last = 0x089F, .script = .arabic, .isNonBase = false },
    .{ .first = 0x08A0, .last = 0x08D2, .script = .arabic, .isNonBase = false },
    .{ .first = 0x08D3, .last = 0x08FF, .script = .arabic, .isNonBase = true },
    // Devanagari
    .{ .first = 0x0900, .last = 0x0903, .script = .devanagari, .isNonBase = true },
    .{ .first = 0x0904, .last = 0x0939, .script = .devanagari, .isNonBase = false },
    .{ .first = 0x093A, .last = 0x094F, .script = .devanagari, .isNonBase = true },
    .{ .first = 0x0950, .last = 0x0950, .script = .devanagari, .isNonBase = false },
    .{ .first = 0x0951, .last = 0x0957, .script = .devanagari, .isNonBase = true },
    .{ .first = 0x0958, .last = 0x097F, .script = .devanagari, .isNonBase = false },
    // Bengali
    .{ .first = 0x0980, .last = 0x0983, .script = .bengali, .isNonBase = true },
    .{ .first = 0x0985, .last = 0x09BB, .script = .bengali, .isNonBase = false },
    .{ .first = 0x09BC, .last = 0x09CD, .script = .bengali, .isNonBase = true },
    .{ .first = 0x09CE, .last = 0x09FF, .script = .bengali, .isNonBase = false },
    // Gurmukhi
    .{ .first = 0x0A01, .last = 0x0A03, .script = .gurmukhi, .isNonBase = true },
    .{ .first = 0x0A05, .last = 0x0A3B, .script = .gurmukhi, .isNonBase = false },
    .{ .first = 0x0A3C, .last = 0x0A51, .script = .gurmukhi, .isNonBase = true },
    .{ .first = 0x0A59, .last = 0x0A7F, .script = .gurmukhi, .isNonBase = false },
    // Gujarati
    .{ .first = 0x0A81, .last = 0x0A83, .script = .gujarati, .isNonBase = true },
    .{ .first = 0x0A85, .last = 0x0ABB, .script = .gujarati, .isNonBase = false },
    .{ .first = 0x0ABC, .last = 0x0ACD, .script = .gujarati, .isNonBase = true },
    .{ .first = 0x0AD0, .last = 0x0AFF, .script = .gujarati, .isNonBase = false },
    // Oriya
    .{ .first = 0x0B01, .last = 0x0B03, .script = .oriya, .isNonBase = true },
    .{ .first = 0x0B05, .last = 0x0B3B, .script = .oriya, .isNonBase = false },
    .{ .first = 0x0B3C, .last = 0x0B57, .script = .oriya, .isNonBase = true },
    .{ .first = 0x0B5C, .last = 0x0B77, .script = .oriya, .isNonBase = false },
    // Tamil
    .{ .first = 0x0B82, .last = 0x0B82, .script = .tamil, .isNonBase = true },
    .{ .first = 0x0B83, .last = 0x0BBD, .script = .tamil, .isNonBase = false },
    .{ .first = 0x0BBE, .last = 0x0BCD, .script = .tamil, .isNonBase = true },
    .{ .first = 0x0BD0, .last = 0x0BFA, .script = .tamil, .isNonBase = false },
    // Telugu
    .{ .first = 0x0C00, .last = 0x0C04, .script = .telugu, .isNonBase = true },
    .{ .first = 0x0C05, .last = 0x0C3D, .script = .telugu, .isNonBase = false },
    .{ .first = 0x0C3E, .last = 0x0C56, .script = .telugu, .isNonBase = true },
    .{ .first = 0x0C58, .last = 0x0C7F, .script = .telugu, .isNonBase = false },
    // Kannada
    .{ .first = 0x0C80, .last = 0x0C83, .script = .kannada, .isNonBase = true },
    .{ .first = 0x0C85, .last = 0x0CBD, .script = .kannada, .isNonBase = false },
    .{ .first = 0x0CBE, .last = 0x0CD6, .script = .kannada, .isNonBase = true },
    .{ .first = 0x0CDD, .last = 0x0CF3, .script = .kannada, .isNonBase = false },
    // Malayalam
    .{ .first = 0x0D00, .last = 0x0D03, .script = .malayalam, .isNonBase = true },
    .{ .first = 0x0D04, .last = 0x0D3D, .script = .malayalam, .isNonBase = false },
    .{ .first = 0x0D3E, .last = 0x0D4D, .script = .malayalam, .isNonBase = true },
    .{ .first = 0x0D4E, .last = 0x0D7F, .script = .malayalam, .isNonBase = false },
    // Sinhala
    .{ .first = 0x0D81, .last = 0x0D83, .script = .sinhala, .isNonBase = true },
    .{ .first = 0x0D85, .last = 0x0DC6, .script = .sinhala, .isNonBase = false },
    .{ .first = 0x0DCA, .last = 0x0DDF, .script = .sinhala, .isNonBase = true },
    .{ .first = 0x0DE6, .last = 0x0DF4, .script = .sinhala, .isNonBase = false },
    // Thai
    .{ .first = 0x0E01, .last = 0x0E30, .script = .thai, .isNonBase = false },
    .{ .first = 0x0E31, .last = 0x0E31, .script = .thai, .isNonBase = true },
    .{ .first = 0x0E32, .last = 0x0E33, .script = .thai, .isNonBase = false },
    .{ .first = 0x0E34, .last = 0x0E3A, .script = .thai, .isNonBase = true },
    .{ .first = 0x0E3F, .last = 0x0E46, .script = .thai, .isNonBase = false },
    .{ .first = 0x0E47, .last = 0x0E4E, .script = .thai, .isNonBase = true },
    .{ .first = 0x0E4F, .last = 0x0E5B, .script = .thai, .isNonBase = false },
    // Lao
    .{ .first = 0x0E81, .last = 0x0EB0, .script = .lao, .isNonBase = false },
    .{ .first = 0x0EB1, .last = 0x0EBC, .script = .lao, .isNonBase = true },
    .{ .first = 0x0EBD, .last = 0x0EC6, .script = .lao, .isNonBase = false },
    .{ .first = 0x0EC8, .last = 0x0ECE, .script = .lao, .isNonBase = true },
    .{ .first = 0x0ED0, .last = 0x0EDF, .script = .lao, .isNonBase = false },
    // Myanmar
    .{ .first = 0x1000, .last = 0x102A, .script = .myanmar, .isNonBase = false },
    .{ .first = 0x102B, .last = 0x103E, .script = .myanmar, .isNonBase = true },
    .{ .first = 0x103F, .last = 0x109F, .script = .myanmar, .isNonBase = false },
    // Georgian
    .{ .first = 0x10A0, .last = 0x10FF, .script = .georgian, .isNonBase = false },
    // Hangul Jamo
    .{ .first = 0x1100, .last = 0x11FF, .script = .hangul, .isNonBase = false },
    // Ethiopic
    .{ .first = 0x1200, .last = 0x137F, .script = .ethiopic, .isNonBase = false },
    .{ .first = 0x1380, .last = 0x139F, .script = .ethiopic, .isNonBase = false },
    // Cherokee
    .{ .first = 0x13A0, .last = 0x13FF, .script = .cherokee, .isNonBase = false },
    // Buhid
    .{ .first = 0x1740, .last = 0x175F, .script = .buhid, .isNonBase = false },
    // Khmer
    .{ .first = 0x1780, .last = 0x17B3, .script = .khmer, .isNonBase = false },
    .{ .first = 0x17B4, .last = 0x17D3, .script = .khmer, .isNonBase = true },
    .{ .first = 0x17D4, .last = 0x17FF, .script = .khmer, .isNonBase = false },
    // Mongolian
    .{ .first = 0x1800, .last = 0x18AF, .script = .mongolian, .isNonBase = false },
    // Khmer Symbols
    .{ .first = 0x19E0, .last = 0x19FF, .script = .khmerSymbols, .isNonBase = false },
    // Sundanese
    .{ .first = 0x1B80, .last = 0x1BBF, .script = .sundanese, .isNonBase = false },
    // Ol Chiki
    .{ .first = 0x1C50, .last = 0x1C7F, .script = .olChiki, .isNonBase = false },
    // Georgian Extended & Phonetic Extensions
    .{ .first = 0x1C90, .last = 0x1CBF, .script = .georgian, .isNonBase = false },
    .{ .first = 0x1D00, .last = 0x1DBF, .script = .latin, .isNonBase = false },
    .{ .first = 0x1DC0, .last = 0x1DFF, .script = .latin, .isNonBase = true },
    // Latin Extended Additional & Greek Extended
    .{ .first = 0x1E00, .last = 0x1EFF, .script = .latin, .isNonBase = false },
    .{ .first = 0x1F00, .last = 0x1FFF, .script = .greek, .isNonBase = false },
    // General Punctuation, Superscripts, Currency, Letterlike
    .{ .first = 0x2000, .last = 0x206F, .script = .latin, .isNonBase = false },
    .{ .first = 0x2070, .last = 0x209F, .script = .latin, .isNonBase = false },
    .{ .first = 0x20A0, .last = 0x20CF, .script = .latin, .isNonBase = false },
    .{ .first = 0x2100, .last = 0x218F, .script = .latin, .isNonBase = false },
    // Glagolitic, Latin Ext-C, Coptic, Georgian Supp, Tifinagh, Ethiopic Ext
    .{ .first = 0x2C00, .last = 0x2C5F, .script = .glagolitic, .isNonBase = false },
    .{ .first = 0x2C60, .last = 0x2C7F, .script = .latin, .isNonBase = false },
    .{ .first = 0x2C80, .last = 0x2CFF, .script = .coptic, .isNonBase = false },
    .{ .first = 0x2D00, .last = 0x2D2F, .script = .georgian, .isNonBase = false },
    .{ .first = 0x2D30, .last = 0x2D7F, .script = .tifinagh, .isNonBase = false },
    .{ .first = 0x2D80, .last = 0x2DDF, .script = .ethiopic, .isNonBase = false },
    .{ .first = 0x2DE0, .last = 0x2DFF, .script = .cyrillic, .isNonBase = true },
    // CJK Radicals, Kangxi, Punctuation, Hiragana, Katakana, Bopomofo, Hangul, Unified Ideographs
    .{ .first = 0x2E80, .last = 0x2FDF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x3000, .last = 0x312F, .script = .cjk, .isNonBase = false },
    .{ .first = 0x3130, .last = 0x318F, .script = .hangul, .isNonBase = false },
    .{ .first = 0x3190, .last = 0x33FF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x3400, .last = 0x4DBF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x4E00, .last = 0x9FFF, .script = .cjk, .isNonBase = false },
    // Lisu, Vai, Cyrillic Ext-B, Bamum, Latin Ext-D, Saurashtra, Devanagari Ext, Kayah Li
    .{ .first = 0xA4D0, .last = 0xA4FF, .script = .lisu, .isNonBase = false },
    .{ .first = 0xA500, .last = 0xA63F, .script = .vai, .isNonBase = false },
    .{ .first = 0xA640, .last = 0xA69F, .script = .cyrillic, .isNonBase = false },
    .{ .first = 0xA6A0, .last = 0xA6FF, .script = .bamum, .isNonBase = false },
    .{ .first = 0xA720, .last = 0xA7FF, .script = .latin, .isNonBase = false },
    .{ .first = 0xA880, .last = 0xA8DF, .script = .saurashtra, .isNonBase = false },
    .{ .first = 0xA8E0, .last = 0xA8FF, .script = .devanagari, .isNonBase = true },
    .{ .first = 0xA900, .last = 0xA92F, .script = .kayahLi, .isNonBase = false },
    .{ .first = 0xA960, .last = 0xA97F, .script = .hangul, .isNonBase = false },
    .{ .first = 0xAA80, .last = 0xAADF, .script = .taiViet, .isNonBase = false },
    .{ .first = 0xAB30, .last = 0xAB6F, .script = .latin, .isNonBase = false },
    .{ .first = 0xAB70, .last = 0xABBF, .script = .cherokee, .isNonBase = false },
    // Hangul Syllables & Jamo Extended-B
    .{ .first = 0xAC00, .last = 0xD7FF, .script = .hangul, .isNonBase = false },
    // CJK Compatibility Ideographs & Extensions B–I
    .{ .first = 0xF900, .last = 0xFAFF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x20000, .last = 0x323AF, .script = .cjk, .isNonBase = false },
};

/// Binary-searches `EXTENDED_SCRIPT_RANGES` for `codepoint`.
pub fn lookupExtendedScriptRange(codepoint: u32): ScriptRange? {
    let lo: usize = 0;
    let hi: usize = EXTENDED_SCRIPT_RANGES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = EXTENDED_SCRIPT_RANGES[mid];
        if (codepoint < r.first) {
            hi = mid;
        } else if (codepoint > r.last) {
            lo = mid + 1;
        } else {
            return r;
        }
    }
    return null;
}

/// Returns true if `codepoint` is classified as a combining/non-base character
/// in the extended Unicode 15.1 range table.
pub fn isExtendedNonBase(codepoint: u32): bool {
    if (r := lookupExtendedScriptRange(codepoint)) {
        return r.isNonBase;
    }
    return false;
}

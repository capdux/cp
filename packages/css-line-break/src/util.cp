const std = @import("std");
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";

pub const LETTER_NUMBER_MODIFIER: u8 = 50;

// Non-tailorable Line Breaking Classes
pub const BK: u8 = 1;
pub const CR: u8 = 2;
pub const LF: u8 = 3;
pub const CM: u8 = 4;
pub const NL: u8 = 5;
pub const SG: u8 = 6;
pub const WJ: u8 = 7;
pub const ZW: u8 = 8;
pub const GL: u8 = 9;
pub const SP: u8 = 10;
pub const ZWJ: u8 = 11;

// Break Opportunities
pub const B2: u8 = 12;
pub const BA: u8 = 13;
pub const BB: u8 = 14;
pub const HY: u8 = 15;
pub const CB: u8 = 16;

// Characters Prohibiting Certain Breaks
pub const CL: u8 = 17;
pub const CP: u8 = 18;
pub const EX: u8 = 19;
pub const IN: u8 = 20;
pub const NS: u8 = 21;
pub const OP: u8 = 22;
pub const QU: u8 = 23;

// Numeric Context
pub const IS: u8 = 24;
pub const NU: u8 = 25;
pub const PO: u8 = 26;
pub const PR: u8 = 27;
pub const SY: u8 = 28;

// Other Characters
pub const AI: u8 = 29;
pub const AL: u8 = 30;
pub const CJ: u8 = 31;
pub const EB: u8 = 32;
pub const EM: u8 = 33;
pub const H2: u8 = 34;
pub const H3: u8 = 35;
pub const HL: u8 = 36;
pub const ID: u8 = 37;
pub const JL: u8 = 38;
pub const JV: u8 = 39;
pub const JT: u8 = 40;
pub const RI: u8 = 41;
pub const SA: u8 = 42;
pub const XX: u8 = 43;

pub fn toCodePoints(allocator: std.mem.Allocator, str: []const u8): ![]u32 {
    let list = std.ArrayList(u32).empty;
    errdefer list.deinit(allocator);
    let offset: usize = 0;
    while (offset < str.len) {
        const decoded = decodeCodepoint(str, offset);
        const step = if (decoded.len == 0) 1 else decoded.len;
        try list.append(allocator, decoded.codepoint);
        offset += step;
    }
    return try list.toOwnedSlice(allocator);
}

pub fn fromCodePoint(allocator: std.mem.Allocator, codePoints: []const u32): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let buf: [4]u8 = undefined;
    for (cp of codePoints) {
        const n = encodeCodepoint(cp, &buf);
        if (n > 0) {
            try out.appendSlice(allocator, buf[0..n]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn lookupClassWithCategory(cp: u32): u8 {
    // Hard breaks & whitespace
    if (cp == 0x000A) return LF;
    if (cp == 0x000D) return CR;
    if (cp == 0x000B || cp == 0x000C || cp == 0x2028 || cp == 0x2029) return BK;
    if (cp == 0x0085) return NL;
    if (cp == 0x0020) return SP;
    if (cp == 0x200B) return ZW;
    if (cp == 0x200D) return ZWJ;
    if (cp == 0x2060 || cp == 0xFEFF) return WJ;
    if (cp == 0x00A0 || cp == 0x202F || cp == 0x2011) return GL;
    if (cp == 0x0009 || cp == 0x00AD || cp == 0x2010 || cp == 0x2013 || cp == 0x2000 || cp == 0x2002 || cp == 0x2003) return BA;
    if (cp == 0x2014) return B2;
    if (cp == 0x002D) return HY;
    if (cp == 0xFFFC) return CB;
    if (cp == 0x2026 || cp == 0x2024 || cp == 0x2025) return IN;

    // ASCII fast path
    if (cp < 0x0080) {
        if (cp >= '0' && cp <= '9') return NU + LETTER_NUMBER_MODIFIER;
        if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')) return AL + LETTER_NUMBER_MODIFIER;
        if (cp == '(' || cp == '[' || cp == '{') return OP;
        if (cp == ')') return CP;
        if (cp == ']' || cp == '}') return CL;
        if (cp == '!' || cp == '?') return EX;
        if (cp == ',' || cp == '.' || cp == ':' || cp == ';') return IS;
        if (cp == '/') return SY;
        if (cp == '"' || cp == '\'') return QU;
        if (cp == '$') return PR;
        if (cp == '%') return PO;
        if (cp == '|') return BA;
        if (cp < 0x0020 || cp == 0x007F) return CM;
        return AL;
    }

    // Combining marks
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x20D0 && cp <= 0x20FF) || (cp >= 0xFE00 && cp <= 0xFE0F)) {
        return CM;
    }

    // Currency & numeric prefix/postfix
    if (cp == 0x00A3 || cp == 0x00A5 || cp == 0x20AC || cp == 0x00B1) return PR;
    if (cp == 0x00B0 || cp == 0x2030 || cp == 0x2032 || cp == 0x2033) return PO;
    if (cp == 0x00AB || cp == 0x00BB || cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D) return QU;
    if (cp == 0x2329 || cp == 0xFF08 || cp == 0x3008 || cp == 0x300A || cp == 0x300C || cp == 0x300E || cp == 0x3010) return OP;
    if (cp == 0x232A || cp == 0xFF09 || cp == 0x3009 || cp == 0x300B || cp == 0x300D || cp == 0x300F || cp == 0x3011 ||
        cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E) return CL;
    if (cp == 0xFF01 || cp == 0xFF1F || cp == 0xFF1A || cp == 0xFF1B) return EX;

    // Conditional Japanese Starters (CJ) & Nonstarters (NS)
    if (cp == 0x3041 || cp == 0x3043 || cp == 0x3045 || cp == 0x3047 || cp == 0x3049 ||
        cp == 0x3063 || cp == 0x3083 || cp == 0x3085 || cp == 0x3087 || cp == 0x308E ||
        cp == 0x30A1 || cp == 0x30A3 || cp == 0x30A5 || cp == 0x30A7 || cp == 0x30A9 ||
        cp == 0x30C3 || cp == 0x30E3 || cp == 0x30E5 || cp == 0x30E7 || cp == 0x30EE ||
        cp == 0x30FC) {
        return CJ;
    }
    if (cp == 0x301C || cp == 0x30A0 || cp == 0x3005 || cp == 0x303B || cp == 0x309D || cp == 0x309E) return NS;

    // Hebrew letters (HL)
    if (cp >= 0x05D0 && cp <= 0x05EA) return HL + LETTER_NUMBER_MODIFIER;

    // Hangul Jamo & Syllables
    if (cp >= 0x1100 && cp <= 0x115F) return JL + LETTER_NUMBER_MODIFIER;
    if (cp >= 0x1160 && cp <= 0x11A7) return JV + LETTER_NUMBER_MODIFIER;
    if (cp >= 0x11A8 && cp <= 0x11FF) return JT + LETTER_NUMBER_MODIFIER;
    if (cp >= 0xAC00 && cp <= 0xD7A3) {
        const sIndex = cp - 0xAC00;
        return (if (sIndex % 28 == 0) H2 else H3) + LETTER_NUMBER_MODIFIER;
    }

    // CJK Unified Ideographs & Kana (ID)
    if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) ||
        (cp >= 0x3040 && cp <= 0x309F) || (cp >= 0x30A0 && cp <= 0x30FF) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0x20000 && cp <= 0x2FFFD)) {
        return ID + LETTER_NUMBER_MODIFIER;
    }

    // Southeast Asian (Thai/Lao/Myanmar/Khmer)
    if ((cp >= 0x0E00 && cp <= 0x0E7F) || (cp >= 0x0E80 && cp <= 0x0EFF) ||
        (cp >= 0x1000 && cp <= 0x109F) || (cp >= 0x1780 && cp <= 0x17FF)) {
        return SA + LETTER_NUMBER_MODIFIER;
    }

    // Regional indicators
    if (cp >= 0x1F1E6 && cp <= 0x1F1FF) return RI;

    // Emoji modifiers & bases
    if (cp >= 0x1F3FB && cp <= 0x1F3FF) return EM;
    if ((cp >= 0x1F300 && cp <= 0x1F9FF) || (cp >= 0x2600 && cp <= 0x27BF)) return EB;

    // Surrogates
    if (cp >= 0xD800 && cp <= 0xDFFF) return SG;

    // Latin/Greek/Cyrillic/Arabic letters
    if ((cp >= 0x00C0 && cp <= 0x024F) || (cp >= 0x0370 && cp <= 0x052F) ||
        (cp >= 0x0600 && cp <= 0x06FF)) {
        return AL + LETTER_NUMBER_MODIFIER;
    }

    return AL;
}

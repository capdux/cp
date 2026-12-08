// HangulShaper and ThaiShaper implementations.
// Ported from fontkit@3.0.0 shapers/HangulShaper.js and shapers/ThaiShaper.js.

const std = @import("std");
import { GlyphInfo, ShapingPlan } from "./layout.cp";
import { DefaultShaper } from "./shaper_default.cp";

// ============================================================================
// HangulShaper
// ============================================================================

pub const HANGUL_BASE: u32 = 0xAC00;
pub const HANGUL_END: u32 = 0xD7A4;
pub const L_BASE: u32 = 0x1100;
pub const V_BASE: u32 = 0x1161;
pub const T_BASE: u32 = 0x11A7;
pub const L_COUNT: u32 = 19;
pub const V_COUNT: u32 = 21;
pub const T_COUNT: u32 = 28;
pub const L_END: u32 = 0x1112;
pub const V_END: u32 = 0x1175;
pub const T_END: u32 = 0x11C2;
pub const DOTTED_CIRCLE: u32 = 0x25CC;

pub const HANGUL_X: usize = 0;
pub const HANGUL_L: usize = 1;
pub const HANGUL_V: usize = 2;
pub const HANGUL_T: usize = 3;
pub const HANGUL_LV: usize = 4;
pub const HANGUL_LVT: usize = 5;
pub const HANGUL_M: usize = 6;

/// Classify a Unicode code point for Hangul syllable state machine.
pub fn getHangulType(code: u32): usize {
    if ((code >= 0x1100 and code <= 0x115F) or (code >= 0xA960 and code <= 0xA97C)) return HANGUL_L;
    if ((code >= 0x1160 and code <= 0x11A7) or (code >= 0xD7B0 and code <= 0xD7C6)) return HANGUL_V;
    if ((code >= 0x11A8 and code <= 0x11FF) or (code >= 0xD7CB and code <= 0xD7FB)) return HANGUL_T;
    if (code >= HANGUL_BASE and code < HANGUL_END) {
        return if (((code - HANGUL_BASE) % T_COUNT) == 0) HANGUL_LV else HANGUL_LVT;
    }
    if (code == 0x302E or code == 0x302F) return HANGUL_M;
    return HANGUL_X;
}

pub struct HangulDecomposed {
    pub l: u32,
    pub v: u32,
    pub t: u32,
    pub hasT: bool,
}

/// Decompose a precomposed Hangul syllable (U+AC00..U+D7A3) into L, V, optional T Jamo.
pub fn decomposeHangulSyllable(code: u32): HangulDecomposed? {
    if (code < HANGUL_BASE or code >= HANGUL_END) return null;
    const sIdx = code - HANGUL_BASE;
    const tIdx = sIdx % T_COUNT;
    const vIdx = (sIdx / T_COUNT) % V_COUNT;
    const lIdx = sIdx / (V_COUNT * T_COUNT);
    return HangulDecomposed {
        l: L_BASE + lIdx,
        v: V_BASE + vIdx,
        t: if (tIdx > 0) T_BASE + tIdx else 0,
        hasT: tIdx > 0,
    };
}

/// Compose L + V (+ optional T) Jamo into a precomposed Hangul syllable.
pub fn composeHangulSyllable(l: u32, v: u32, t: u32): u32? {
    if (l < L_BASE or l > L_END or v < V_BASE or v > V_END) return null;
    const lIdx = l - L_BASE;
    const vIdx = v - V_BASE;
    let tIdx: u32 = 0;
    if (t > T_BASE and t <= T_END) {
        tIdx = t - T_BASE;
    }
    return HANGUL_BASE + (lIdx * V_COUNT + vIdx) * T_COUNT + tIdx;
}

pub const HANGUL_FEATURES: [3][]const u8 = ["ljmo", "vjmo", "tjmo"];

pub struct HangulShaper {
    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
        try plan.addFeatures(&HANGUL_FEATURES);
    }

    /// Reorder Hangul tone marks (U+302E, U+302F) to the start of the syllable.
    pub static fn reorderToneMarks(glyphs: *[]GlyphInfo) {
        let i: usize = 1;
        while (i < glyphs.len) {
            const cp = glyphs[i].codePoint;
            if (cp == 0x302E or cp == 0x302F) {
                let start = i;
                while (start > 0 and getHangulType(glyphs[start - 1].codePoint) != HANGUL_X) {
                    start -= 1;
                }
                const mark = glyphs[i];
                let j = i;
                while (j > start) {
                    glyphs[j] = glyphs[j - 1];
                    j -= 1;
                }
                glyphs[start] = mark;
            }
            i += 1;
        }
    }
}

// ============================================================================
// ThaiShaper
// ============================================================================

pub fn isThaiSaraAm(u: u32): bool {
    return u == 0x0E33 or u == 0x0EB3;
}

pub fn nikhahitFromSaraAm(u: u32): u32 {
    return if (u == 0x0E33) 0x0E4D else 0x0ECD;
}

pub fn saraAaFromSaraAm(u: u32): u32 {
    return if (u == 0x0E33) 0x0E32 else 0x0EB2;
}

pub fn isThaiAboveBaseMark(u: u32): bool {
    return (u >= 0x0E48 and u <= 0x0E4B) or (u >= 0x0EC8 and u <= 0x0ECB);
}

// Thai PUA shaping action codes
pub const THAI_NOP: u8 = 0;
pub const THAI_SD: u8 = 1;  // Shift down
pub const THAI_SL: u8 = 2;  // Shift left
pub const THAI_SDL: u8 = 3; // Shift down + left
pub const THAI_RD: u8 = 4;  // Remove descender

// Thai consonant categories
pub const THAI_NC: usize = 0; // Normal consonant
pub const THAI_AC: usize = 1; // Ascender consonant
pub const THAI_RC: usize = 2; // Descender consonant
pub const THAI_DC: usize = 3; // Split descender consonant
pub const THAI_NOT_CONSONANT: usize = 4;

pub fn getThaiConsonantType(u: u32): usize {
    if (u == 0x0E1B or u == 0x0E1D or u == 0x0E1F) return THAI_AC;
    if (u == 0x0E0D or u == 0x0E10) return THAI_RC;
    if (u == 0x0E0E or u == 0x0E0F) return THAI_DC;
    if (u >= 0x0E01 and u <= 0x0E2E) return THAI_NC;
    return THAI_NOT_CONSONANT;
}

/// Map a Thai mark + PUA shaping action to its Windows/Mac PUA presentation code point.
pub fn thaiPuaMap(u: u32, action: u8): u32 {
    if (action == THAI_SD) {
        if (u == 0x0E48) return 0xF70A;
        if (u == 0x0E49) return 0xF70B;
        if (u == 0x0E4A) return 0xF70C;
        if (u == 0x0E4B) return 0xF70D;
        if (u == 0x0E4C) return 0xF70E;
    } else if (action == THAI_SL) {
        if (u == 0x0E31) return 0xF710;
        if (u == 0x0E34) return 0xF701;
        if (u == 0x0E35) return 0xF702;
        if (u == 0x0E36) return 0xF703;
        if (u == 0x0E37) return 0xF704;
        if (u == 0x0E47) return 0xF712;
        if (u == 0x0E48) return 0xF713;
        if (u == 0x0E49) return 0xF714;
        if (u == 0x0E4A) return 0xF715;
        if (u == 0x0E4B) return 0xF716;
        if (u == 0x0E4C) return 0xF717;
        if (u == 0x0E4D) return 0xF711;
    } else if (action == THAI_SDL) {
        if (u == 0x0E48) return 0xF705;
        if (u == 0x0E49) return 0xF706;
        if (u == 0x0E4A) return 0xF707;
        if (u == 0x0E4B) return 0xF708;
        if (u == 0x0E4C) return 0xF709;
    } else if (action == THAI_RD) {
        if (u == 0x0E0D) return 0xF70F;
        if (u == 0x0E10) return 0xF700;
    }
    return u;
}

pub struct ThaiShaper {
    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
    }

    /// Decompose Sara Am (U+0E33 / U+0EB3) into Nikhahit + Sara Aa and reorder tone marks before Nikhahit.
    pub static fn preprocess(allocator: std.mem.Allocator, glyphs: *std.ArrayListUnmanaged(GlyphInfo)): !void {
        let i: usize = 0;
        while (i < glyphs.items.len) {
            const cp = glyphs.items[i].codePoint;
            if (isThaiSaraAm(cp)) {
                const nikhahit = nikhahitFromSaraAm(cp);
                const saraAa = saraAaFromSaraAm(cp);
                let extra = glyphs.items[i];
                glyphs.items[i].codePoint = nikhahit;
                extra.codePoint = saraAa;
                try glyphs.insert(allocator, i + 1, extra);
                // Reorder Nikhahit before preceding above-base tone marks
                let j = i;
                while (j > 0 and isThaiAboveBaseMark(glyphs.items[j - 1].codePoint)) {
                    const tmp = glyphs.items[j];
                    glyphs.items[j] = glyphs.items[j - 1];
                    glyphs.items[j - 1] = tmp;
                    j -= 1;
                }
                i += 2;
            } else {
                i += 1;
            }
        }
    }
}

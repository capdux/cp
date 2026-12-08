// ArabicShaper and HebrewShaper implementations.
// Ported from fontkit@3.0.0 shapers/ArabicShaper.js and shapers/HebrewShaper.js.

const std = @import("std");
import { GlyphInfo, ShapingPlan } from "./layout.cp";
import { DefaultShaper } from "./shaper_default.cp";

// Arabic joining action codes
pub const ARABIC_NONE: u8 = 0;
pub const ARABIC_ISOL: u8 = 1;
pub const ARABIC_FINA: u8 = 2;
pub const ARABIC_MEDI: u8 = 3;
pub const ARABIC_INIT: u8 = 4;

// Arabic joining types (column indices into STATE_TABLE)
pub const JOIN_U: usize = 0; // Non-joining
pub const JOIN_L: usize = 1; // Left-joining
pub const JOIN_R: usize = 2; // Right-joining
pub const JOIN_D: usize = 3; // Dual-joining
pub const JOIN_C: usize = 4; // Join-causing (e.g. Tatweel, ZWJ)
pub const JOIN_T: usize = 5; // Transparent (combining marks)

pub struct ArabicStateEntry {
    pub prevAction: u8,
    pub curAction: u8,
    pub nextState: usize,
}

/// Authentic Arabic joining finite state machine (6 states x 6 joining classes).
pub const ARABIC_STATE_TABLE: [7][6]ArabicStateEntry = [
    // State 0: prev was U, not willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
    ],
    // State 1: prev was R or ISOL/ALAPH, not willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 6 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 1 },
    ],
    // State 2: prev was D/L in ISOL form, willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_INIT, curAction: ARABIC_FINA, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_INIT, curAction: ARABIC_FINA, nextState: 3 },
        ArabicStateEntry { prevAction: ARABIC_INIT, curAction: ARABIC_FINA, nextState: 4 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 2 },
    ],
    // State 3: prev was D in FINA form, willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_MEDI, curAction: ARABIC_FINA, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_MEDI, curAction: ARABIC_FINA, nextState: 3 },
        ArabicStateEntry { prevAction: ARABIC_MEDI, curAction: ARABIC_FINA, nextState: 4 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 3 },
    ],
    // State 4: prev was FINA ALAPH, not willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 6 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 4 },
    ],
    // State 5: prev was MEDI, willing to join
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 3 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 4 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 5 },
    ],
    // State 6: prev was C (join-causing)
    [
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 0 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_ISOL, nextState: 2 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 1 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 3 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_FINA, nextState: 6 },
        ArabicStateEntry { prevAction: ARABIC_NONE, curAction: ARABIC_NONE, nextState: 6 },
    ],
];

/// Determine the Arabic joining class for a Unicode code point.
pub fn getArabicJoiningClass(cp: u32): usize {
    if (cp == 0x200D or cp == 0x0640) return JOIN_C;
    if (cp == 0x200C) return JOIN_U;
    if ((cp >= 0x064B and cp <= 0x065F) or cp == 0x0670 or (cp >= 0x06D6 and cp <= 0x06ED)) return JOIN_T;
    // Right-joining Arabic letters (Alef, Dal, Thal, Reh, Zain, Waw, Teh Marbuta, etc.)
    if (cp == 0x0622 or cp == 0x0623 or cp == 0x0624 or cp == 0x0625 or cp == 0x0627 or
        cp == 0x0629 or (cp >= 0x062F and cp <= 0x0632) or cp == 0x0648 or cp == 0x0671 or
        cp == 0x06C0 or cp == 0x06C3 or cp == 0x06D2 or cp == 0x06D3)
    {
        return JOIN_R;
    }
    // Dual-joining Arabic letters
    if ((cp >= 0x0626 and cp <= 0x064A) or (cp >= 0x0679 and cp <= 0x06B9) or cp == 0x06CC) {
        return JOIN_D;
    }
    return JOIN_U;
}

pub fn arabicActionFeature(action: u8): []const u8 {
    if (action == ARABIC_ISOL) return "isol";
    if (action == ARABIC_FINA) return "fina";
    if (action == ARABIC_MEDI) return "medi";
    if (action == ARABIC_INIT) return "init";
    return "";
}

pub const ARABIC_FEATURES: [10][]const u8 = [
    "stch", "ccmp", "locl", "isol", "fina", "medi", "init", "rlig", "calt", "liga",
];

pub struct ArabicShaper {
    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
        try plan.addFeatures(&ARABIC_FEATURES);
    }

    /// Assign Arabic joining forms (isol/fina/medi/init) to each glyph's `shaperCategory`.
    pub static fn assignJoiningForms(glyphs: *[]GlyphInfo) {
        let state: usize = 0;
        let prevIdx: usize? = null;
        let i: usize = 0;
        while (i < glyphs.len) {
            const cls = getArabicJoiningClass(glyphs[i].codePoint);
            if (cls == JOIN_T) {
                glyphs[i].shaperCategory = ARABIC_NONE;
                i += 1;
                continue;
            }
            const entry = ARABIC_STATE_TABLE[state][cls];
            if (entry.prevAction != ARABIC_NONE) {
                if (pIdx := prevIdx) {
                    glyphs[pIdx].shaperCategory = entry.prevAction;
                }
            }
            glyphs[i].shaperCategory = entry.curAction;
            state = entry.nextState;
            prevIdx = i;
            i += 1;
        }
    }
}

// ============================================================================
// HebrewShaper
// ============================================================================

/// Compose a Hebrew base letter + Dagesh (U+05BC) or Shin/Sin dot into its Presentation Form.
pub fn composeHebrewPair(a: u32, b: u32): u32? {
    // Dagesh (0x05BC)
    if (b == 0x05BC) {
        if (a >= 0x05D0 and a <= 0x05EA) {
            const idx = a - 0x05D0;
            const dageshTable: [27]u32 = [
                0xFB30, 0xFB31, 0xFB32, 0xFB33, 0xFB34, 0xFB35, 0xFB36, 0,
                0xFB38, 0xFB39, 0xFB3A, 0xFB3B, 0xFB3C, 0, 0xFB3E, 0,
                0xFB40, 0xFB41, 0, 0xFB43, 0xFB44, 0, 0xFB46, 0xFB47,
                0xFB48, 0xFB49, 0xFB4A,
            ];
            const mapped = dageshTable[@as(usize, idx)];
            if (mapped != 0) return mapped;
        }
    }
    // Shin dot (0x05C1) / Sin dot (0x05C2)
    if (a == 0x05E9 and b == 0x05C1) return 0xFB2A;
    if (a == 0x05E9 and b == 0x05C2) return 0xFB2B;
    if (a == 0xFB49 and b == 0x05C1) return 0xFB2C;
    if (a == 0xFB49 and b == 0x05C2) return 0xFB2D;
    // Rafe (0x05BF)
    if (a == 0x05D1 and b == 0x05BF) return 0xFB4C;
    if (a == 0x05DB and b == 0x05BF) return 0xFB4D;
    if (a == 0x05E4 and b == 0x05BF) return 0xFB4E;
    // Holam (0x05B9) on Vav
    if (a == 0x05D5 and b == 0x05B9) return 0xFB4B;
    // Patah / Qamats on Alef
    if (a == 0x05D0 and b == 0x05B7) return 0xFB2E;
    if (a == 0x05D0 and b == 0x05B8) return 0xFB2F;
    return null;
}

pub fn isHebrewPatahOrQamats(cp: u32): bool {
    return cp == 0x05B7 or cp == 0x05B8;
}

pub fn isHebrewShevaOrHiriq(cp: u32): bool {
    return cp == 0x05B0 or cp == 0x05B4;
}

pub fn isHebrewMetegOrBelow(cp: u32): bool {
    return cp == 0x05BD or (cp >= 0x0591 and cp <= 0x05AF);
}

pub struct HebrewShaper {
    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
    }

    /// Reorder Hebrew marks (Sheva/Hiriq + Patah/Qamats + Meteg) to canonical visual order.
    pub static fn reorderMarks(glyphs: *[]GlyphInfo) {
        if (glyphs.len < 2) return;
        let i: usize = 0;
        while (i + 1 < glyphs.len) {
            const a = glyphs[i].codePoint;
            const b = glyphs[i + 1].codePoint;
            if (isHebrewMetegOrBelow(a) and (isHebrewPatahOrQamats(b) or isHebrewShevaOrHiriq(b))) {
                const tmp = glyphs[i];
                glyphs[i] = glyphs[i + 1];
                glyphs[i + 1] = tmp;
            }
            i += 1;
        }
    }
}

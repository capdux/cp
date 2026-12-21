// IndicShaper, MyanmarShaper, and UniversalShaper (USE) backed by authentic DFA tables.
// Ported from fontkit@3.0.0 shapers/{IndicShaper,MyanmarShaper,UniversalShaper}.js.

const std = @import("std");
import { StateMachine, UnicodeTrie, DfaMatch } from "./utils.cp";
import { GlyphInfo, ShapingPlan } from "./layout.cp";
import { DefaultShaper } from "./shaper_default.cp";
import {
    INDIC_NUM_STATES,
    INDIC_NUM_COLS,
    INDIC_TRIE_BASE64,
    getIndicTransition,
    isIndicAccepting,
    getIndicTag,
} from "./indic_data.cp";
import {
    MYANMAR_NUM_STATES,
    MYANMAR_NUM_COLS,
    getMyanmarTransition,
    isMyanmarAccepting,
    getMyanmarTag,
} from "./myanmar_data.cp";
import {
    USE_NUM_STATES,
    USE_NUM_COLS,
    USE_CATEGORIES,
    getUseTransition,
    isUseAccepting,
    getUseTag,
    lookupUseDecomposition,
} from "./use_data_2.cp";

// ============================================================================
// IndicShaper
// ============================================================================

pub const INDIC_FEATURES: [17][]const u8 = [
    "locl", "ccmp", "nukt", "akhn", "rphf", "rkrf", "pref", "blwf",
    "abvf", "half", "pstf", "vatu", "cjct", "init", "pres", "abvs", "blws",
];

pub struct IndicConfig {
    pub script: []const u8,
    pub hasOldSpec: bool,
    pub virama: u32,
    pub rephPos: u8,
    pub rephMode: u8,
}

pub const INDIC_CONFIGS: [10]IndicConfig = [
    IndicConfig { script: "dev2", hasOldSpec: true, virama: 0x094D, rephPos: 10, rephMode: 0 },
    IndicConfig { script: "bng2", hasOldSpec: true, virama: 0x09CD, rephPos: 6, rephMode: 0 },
    IndicConfig { script: "gur2", hasOldSpec: true, virama: 0x0A4D, rephPos: 10, rephMode: 0 },
    IndicConfig { script: "gjr2", hasOldSpec: true, virama: 0x0ACD, rephPos: 10, rephMode: 0 },
    IndicConfig { script: "ory2", hasOldSpec: true, virama: 0x0B4D, rephPos: 6, rephMode: 0 },
    IndicConfig { script: "tml2", hasOldSpec: true, virama: 0x0BCD, rephPos: 11, rephMode: 0 },
    IndicConfig { script: "tel2", hasOldSpec: true, virama: 0x0C4D, rephPos: 11, rephMode: 1 },
    IndicConfig { script: "knd2", hasOldSpec: true, virama: 0x0CCD, rephPos: 11, rephMode: 1 },
    IndicConfig { script: "mlm2", hasOldSpec: true, virama: 0x0D4D, rephPos: 6, rephMode: 2 },
    IndicConfig { script: "sinh", hasOldSpec: false, virama: 0x0DCA, rephPos: 6, rephMode: 1 },
];

pub fn getIndicConfig(script: []const u8): IndicConfig {
    let i: usize = 0;
    while (i < INDIC_CONFIGS.len) {
        if (std.mem.eql(u8, INDIC_CONFIGS[i].script, script)) return INDIC_CONFIGS[i];
        i += 1;
    }
    return INDIC_CONFIGS[0];
}

pub struct IndicShaper {
    pub static fn stateMachine(): StateMachine {
        return StateMachine {
            numStates: INDIC_NUM_STATES,
            numCols: INDIC_NUM_COLS,
            transitionFn: getIndicTransition,
            acceptingFn: isIndicAccepting,
            tagFn: getIndicTag,
        };
    }

    pub static fn loadTrie(allocator: std.mem.Allocator): !UnicodeTrie {
        return try UnicodeTrie.fromBase64(allocator, INDIC_TRIE_BASE64);
    }

    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
        try plan.addFeatures(&INDIC_FEATURES);
    }

    /// Match Indic syllables across category bytes using the authentic 617-state Indic DFA.
    pub static fn matchSyllables(allocator: std.mem.Allocator, categories: []const u8): ![]DfaMatch {
        const sm = IndicShaper.stateMachine();
        return try sm.match(allocator, categories);
    }

    /// Segment Indic glyphs into syllables using the Indic UnicodeTrie and DFA.
    pub static fn setupSyllables(allocator: std.mem.Allocator, glyphs: *[]GlyphInfo): !void {
        if (glyphs.len == 0) return;
        let trie = try IndicShaper.loadTrie(allocator);
        defer trie.deinit();

        let cats = try unsafe { allocator.alloc(u8, glyphs.len) };
        defer { unsafe { allocator.free(cats); } }
        let i: usize = 0;
        while (i < glyphs.len) {
            const val = trie.get(glyphs[i].codePoint);
            const cat = @as(u8, @truncate(val & 0x7F));
            const pos = @as(u16, @truncate((val >> 8) & 0xFF));
            cats[i] = if (cat < INDIC_NUM_COLS) cat else 0;
            glyphs[i].shaperCategory = @as(u16, cat);
            glyphs[i].shaperPosition = pos;
            i += 1;
        }

        const matches = try IndicShaper.matchSyllables(allocator, cats);
        defer { unsafe { allocator.free(matches); } }
        let m: usize = 0;
        while (m < matches.len) {
            const mt = matches[m];
            let g = mt.start;
            while (g <= mt.end and g < glyphs.len) {
                glyphs[g].syllableIndex = @as(u16, @intCast(m + 1));
                g += 1;
            }
            m += 1;
        }
    }
}

// ============================================================================
// MyanmarShaper
// ============================================================================

pub const MYANMAR_X: u8 = 0;
pub const MYANMAR_C: u8 = 1;
pub const MYANMAR_IV: u8 = 2;
pub const MYANMAR_H: u8 = 4;
pub const MYANMAR_ZWNJ: u8 = 5;
pub const MYANMAR_ZWJ: u8 = 6;
pub const MYANMAR_RA: u8 = 11;
pub const MYANMAR_VABV: u8 = 13;
pub const MYANMAR_VBLW: u8 = 14;
pub const MYANMAR_VPRE: u8 = 15;
pub const MYANMAR_VPST: u8 = 16;
pub const MYANMAR_AS: u8 = 17;
pub const MYANMAR_MH: u8 = 18;
pub const MYANMAR_MR: u8 = 19;
pub const MYANMAR_MW: u8 = 20;
pub const MYANMAR_MY: u8 = 21;

pub const MYANMAR_FEATURES: [12][]const u8 = [
    "locl", "ccmp", "rphf", "pref", "blwf", "pstf",
    "pres", "abvs", "blws", "psts", "kern", "mark",
];

/// Classify a Myanmar Unicode code point into its DFA column category (0..25).
pub fn lookupMyanmarCategory(cp: u32): u8 {
    if (cp == 0x1004 or cp == 0x101B or cp == 0x105A) return MYANMAR_RA;
    if (cp >= 0x1000 and cp <= 0x1021) return MYANMAR_C;
    if (cp >= 0x1022 and cp <= 0x102A) return MYANMAR_IV;
    if (cp == 0x102B or cp == 0x102C) return MYANMAR_VPST;
    if (cp == 0x102D or cp == 0x102E or cp == 0x1032) return MYANMAR_VABV;
    if (cp == 0x102F or cp == 0x1030) return MYANMAR_VBLW;
    if (cp == 0x1031) return MYANMAR_VPRE;
    if (cp == 0x1039) return MYANMAR_H;
    if (cp == 0x103A) return MYANMAR_AS;
    if (cp == 0x103B) return MYANMAR_MY;
    if (cp == 0x103C) return MYANMAR_MR;
    if (cp == 0x103D) return MYANMAR_MW;
    if (cp == 0x103E) return MYANMAR_MH;
    if (cp == 0x200C) return MYANMAR_ZWNJ;
    if (cp == 0x200D) return MYANMAR_ZWJ;
    return MYANMAR_X;
}

pub struct MyanmarShaper {
    pub static fn stateMachine(): StateMachine {
        return StateMachine {
            numStates: MYANMAR_NUM_STATES,
            numCols: MYANMAR_NUM_COLS,
            transitionFn: getMyanmarTransition,
            acceptingFn: isMyanmarAccepting,
            tagFn: getMyanmarTag,
        };
    }

    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
        try plan.addFeatures(&MYANMAR_FEATURES);
    }

    /// Match Myanmar syllables using the authentic 65-state Myanmar DFA.
    pub static fn matchSyllables(allocator: std.mem.Allocator, categories: []const u8): ![]DfaMatch {
        const sm = MyanmarShaper.stateMachine();
        return try sm.match(allocator, categories);
    }

    pub static fn setupSyllables(allocator: std.mem.Allocator, glyphs: *[]GlyphInfo): !void {
        if (glyphs.len == 0) return;
        let cats = try unsafe { allocator.alloc(u8, glyphs.len) };
        defer { unsafe { allocator.free(cats); } }
        let i: usize = 0;
        while (i < glyphs.len) {
            const cat = lookupMyanmarCategory(glyphs[i].codePoint);
            cats[i] = cat;
            glyphs[i].shaperCategory = @as(u16, cat);
            i += 1;
        }
        const matches = try MyanmarShaper.matchSyllables(allocator, cats);
        defer { unsafe { allocator.free(matches); } }
        let m: usize = 0;
        while (m < matches.len) {
            const mt = matches[m];
            let g = mt.start;
            while (g <= mt.end and g < glyphs.len) {
                glyphs[g].syllableIndex = @as(u16, @intCast(m + 1));
                g += 1;
            }
            m += 1;
        }
    }
}

// ============================================================================
// UniversalShaper (USE)
// ============================================================================

pub const USE_FEATURES: [16][]const u8 = [
    "locl", "ccmp", "nukt", "akhn", "rphf", "pref", "rkrf", "abvf",
    "blwf", "half", "pstf", "vatu", "cjct", "pres", "abvs", "blws",
];

pub struct UniversalShaper {
    pub static fn stateMachine(): StateMachine {
        return StateMachine {
            numStates: USE_NUM_STATES,
            numCols: USE_NUM_COLS,
            transitionFn: getUseTransition,
            acceptingFn: isUseAccepting,
            tagFn: getUseTag,
        };
    }

    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try DefaultShaper.planFeatures(plan);
        try plan.addFeatures(&USE_FEATURES);
    }

    /// Match USE syllables using the authentic 61-state Universal Shaping Engine DFA.
    pub static fn matchSyllables(allocator: std.mem.Allocator, categories: []const u8): ![]DfaMatch {
        const sm = UniversalShaper.stateMachine();
        return try sm.match(allocator, categories);
    }

    pub static fn categoryName(catIdx: usize): []const u8 {
        if (catIdx < USE_CATEGORIES.len) return USE_CATEGORIES[catIdx];
        return "O";
    }

    pub static fn hasDecomposition(cp: u32): bool {
        return lookupUseDecomposition(cp) != null;
    }
}

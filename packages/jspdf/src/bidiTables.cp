// Pure CP port of jsPDF 4.2.1 Unicode BiDi Engine (UAX #9 range tables, Bidi_Mirrored pairs, and multi-pass resolver).
const std = @import("std");

/// Full UAX #9 Unicode Bidirectional character types.
pub enum Uax9Type {
    L, // Left-to-Right
    R, // Right-to-Left
    AL, // Arabic Letter
    EN, // European Number
    ES, // European Separator
    ET, // European Terminator
    AN, // Arabic Number
    CS, // Common Separator
    NSM, // Nonspacing Mark
    BN, // Boundary Neutral
    B, // Paragraph Separator
    S, // Segment Separator
    WS, // Whitespace
    ON, // Other Neutral
}

/// Code point range entry for UAX #9 character classification.
pub struct BidiRangeEntry {
    start: u21,
    end: u21,
    bidi_type: Uax9Type,
}

/// Core BMP Unicode BiDi classification table covering Latin, Hebrew, Arabic, Syriac, Thaana, NKo, Digits, Punctuation, and Presentation Forms.
pub const BIDI_RANGE_TABLE: []const BidiRangeEntry = &.{
    .{ .start = 0x0009, .end = 0x0009, .bidi_type = .S },
    .{ .start = 0x000A, .end = 0x000A, .bidi_type = .B },
    .{ .start = 0x000B, .end = 0x000B, .bidi_type = .S },
    .{ .start = 0x000C, .end = 0x000C, .bidi_type = .WS },
    .{ .start = 0x000D, .end = 0x000D, .bidi_type = .B },
    .{ .start = 0x001C, .end = 0x001E, .bidi_type = .B },
    .{ .start = 0x001F, .end = 0x001F, .bidi_type = .S },
    .{ .start = 0x0020, .end = 0x0020, .bidi_type = .WS },
    .{ .start = 0x0023, .end = 0x0025, .bidi_type = .ET },
    .{ .start = 0x002B, .end = 0x002B, .bidi_type = .ES },
    .{ .start = 0x002C, .end = 0x002C, .bidi_type = .CS },
    .{ .start = 0x002D, .end = 0x002D, .bidi_type = .ES },
    .{ .start = 0x002E, .end = 0x002F, .bidi_type = .CS },
    .{ .start = 0x0030, .end = 0x0039, .bidi_type = .EN },
    .{ .start = 0x003A, .end = 0x003A, .bidi_type = .CS },
    .{ .start = 0x0041, .end = 0x005A, .bidi_type = .L },
    .{ .start = 0x0061, .end = 0x007A, .bidi_type = .L },
    .{ .start = 0x0085, .end = 0x0085, .bidi_type = .B },
    .{ .start = 0x00A0, .end = 0x00A0, .bidi_type = .CS },
    .{ .start = 0x00A2, .end = 0x00A5, .bidi_type = .ET },
    .{ .start = 0x00AA, .end = 0x00AA, .bidi_type = .L },
    .{ .start = 0x00B0, .end = 0x00B1, .bidi_type = .ET },
    .{ .start = 0x00B2, .end = 0x00B3, .bidi_type = .EN },
    .{ .start = 0x00B5, .end = 0x00B5, .bidi_type = .L },
    .{ .start = 0x00B9, .end = 0x00B9, .bidi_type = .EN },
    .{ .start = 0x00BA, .end = 0x00BA, .bidi_type = .L },
    .{ .start = 0x00C0, .end = 0x00D6, .bidi_type = .L },
    .{ .start = 0x00D8, .end = 0x00F6, .bidi_type = .L },
    .{ .start = 0x00F8, .end = 0x02B8, .bidi_type = .L },
    .{ .start = 0x0300, .end = 0x036F, .bidi_type = .NSM },
    .{ .start = 0x0370, .end = 0x052F, .bidi_type = .L },
    .{ .start = 0x0591, .end = 0x05BD, .bidi_type = .NSM },
    .{ .start = 0x05BE, .end = 0x05BE, .bidi_type = .R },
    .{ .start = 0x05BF, .end = 0x05BF, .bidi_type = .NSM },
    .{ .start = 0x05C0, .end = 0x05C0, .bidi_type = .R },
    .{ .start = 0x05C1, .end = 0x05C2, .bidi_type = .NSM },
    .{ .start = 0x05C3, .end = 0x05C3, .bidi_type = .R },
    .{ .start = 0x05C4, .end = 0x05C5, .bidi_type = .NSM },
    .{ .start = 0x05C6, .end = 0x05C6, .bidi_type = .R },
    .{ .start = 0x05C7, .end = 0x05C7, .bidi_type = .NSM },
    .{ .start = 0x05D0, .end = 0x05F4, .bidi_type = .R },
    .{ .start = 0x0600, .end = 0x0605, .bidi_type = .AN },
    .{ .start = 0x0608, .end = 0x0608, .bidi_type = .AL },
    .{ .start = 0x0609, .end = 0x060A, .bidi_type = .ET },
    .{ .start = 0x060B, .end = 0x060B, .bidi_type = .AL },
    .{ .start = 0x060C, .end = 0x060C, .bidi_type = .CS },
    .{ .start = 0x060D, .end = 0x060D, .bidi_type = .AL },
    .{ .start = 0x0610, .end = 0x061A, .bidi_type = .NSM },
    .{ .start = 0x061B, .end = 0x064A, .bidi_type = .AL },
    .{ .start = 0x064B, .end = 0x065F, .bidi_type = .NSM },
    .{ .start = 0x0660, .end = 0x0669, .bidi_type = .AN },
    .{ .start = 0x066A, .end = 0x066A, .bidi_type = .ET },
    .{ .start = 0x066B, .end = 0x066C, .bidi_type = .AN },
    .{ .start = 0x066D, .end = 0x066F, .bidi_type = .AL },
    .{ .start = 0x0670, .end = 0x0670, .bidi_type = .NSM },
    .{ .start = 0x0671, .end = 0x06D5, .bidi_type = .AL },
    .{ .start = 0x06D6, .end = 0x06DC, .bidi_type = .NSM },
    .{ .start = 0x06DD, .end = 0x06DD, .bidi_type = .AN },
    .{ .start = 0x06DF, .end = 0x06E4, .bidi_type = .NSM },
    .{ .start = 0x06E5, .end = 0x06E6, .bidi_type = .AL },
    .{ .start = 0x06E7, .end = 0x06E8, .bidi_type = .NSM },
    .{ .start = 0x06EA, .end = 0x06ED, .bidi_type = .NSM },
    .{ .start = 0x06EE, .end = 0x06EF, .bidi_type = .AL },
    .{ .start = 0x06F0, .end = 0x06F9, .bidi_type = .EN },
    .{ .start = 0x06FA, .end = 0x070D, .bidi_type = .AL },
    .{ .start = 0x0710, .end = 0x0710, .bidi_type = .AL },
    .{ .start = 0x0711, .end = 0x0711, .bidi_type = .NSM },
    .{ .start = 0x0712, .end = 0x072F, .bidi_type = .AL },
    .{ .start = 0x0730, .end = 0x074A, .bidi_type = .NSM },
    .{ .start = 0x074D, .end = 0x07A5, .bidi_type = .AL },
    .{ .start = 0x07A6, .end = 0x07B0, .bidi_type = .NSM },
    .{ .start = 0x07B1, .end = 0x07B1, .bidi_type = .AL },
    .{ .start = 0x07C0, .end = 0x07EA, .bidi_type = .R },
    .{ .start = 0x07EB, .end = 0x07F3, .bidi_type = .NSM },
    .{ .start = 0x07F4, .end = 0x07F5, .bidi_type = .R },
    .{ .start = 0x07FA, .end = 0x07FA, .bidi_type = .R },
    .{ .start = 0x0800, .end = 0x0815, .bidi_type = .R },
    .{ .start = 0x0816, .end = 0x082D, .bidi_type = .NSM },
    .{ .start = 0x0830, .end = 0x0858, .bidi_type = .R },
    .{ .start = 0x08A0, .end = 0x08BD, .bidi_type = .AL },
    .{ .start = 0x0900, .end = 0x1FFF, .bidi_type = .L },
    .{ .start = 0x2000, .end = 0x200A, .bidi_type = .WS },
    .{ .start = 0x200B, .end = 0x200D, .bidi_type = .BN },
    .{ .start = 0x200E, .end = 0x200E, .bidi_type = .L },
    .{ .start = 0x200F, .end = 0x200F, .bidi_type = .R },
    .{ .start = 0x2028, .end = 0x2028, .bidi_type = .WS },
    .{ .start = 0x2029, .end = 0x2029, .bidi_type = .B },
    .{ .start = 0x20A0, .end = 0x20CF, .bidi_type = .ET },
    .{ .start = 0x3040, .end = 0xA4CF, .bidi_type = .L },
    .{ .start = 0xAC00, .end = 0xD7AF, .bidi_type = .L },
    .{ .start = 0xFB1D, .end = 0xFB1D, .bidi_type = .R },
    .{ .start = 0xFB1E, .end = 0xFB1E, .bidi_type = .NSM },
    .{ .start = 0xFB1F, .end = 0xFB28, .bidi_type = .R },
    .{ .start = 0xFB2A, .end = 0xFB4F, .bidi_type = .R },
    .{ .start = 0xFB50, .end = 0xFD3D, .bidi_type = .AL },
    .{ .start = 0xFD50, .end = 0xFDFC, .bidi_type = .AL },
    .{ .start = 0xFE70, .end = 0xFEFC, .bidi_type = .AL },
    .{ .start = 0xFEFF, .end = 0xFEFF, .bidi_type = .BN },
    .{ .start = 0xFF10, .end = 0xFF19, .bidi_type = .EN },
    .{ .start = 0xFF21, .end = 0xFF3A, .bidi_type = .L },
    .{ .start = 0xFF41, .end = 0xFF5A, .bidi_type = .L },
};

/// Unicode Bidi_Mirrored glyph pair entry.
pub struct BidiMirrorPair {
    a: u21,
    b: u21,
}

pub const BIDI_MIRROR_PAIRS: []const BidiMirrorPair = &.{
    .{ .a = 0x0028, .b = 0x0029 }, // ( )
    .{ .a = 0x003C, .b = 0x003E }, // < >
    .{ .a = 0x005B, .b = 0x005D }, // [ ]
    .{ .a = 0x007B, .b = 0x007D }, // { }
    .{ .a = 0x00AB, .b = 0x00BB }, // « »
    .{ .a = 0x2039, .b = 0x203A }, // ‹ ›
    .{ .a = 0x2045, .b = 0x2046 }, // ⁅ ⁆
    .{ .a = 0x207D, .b = 0x207E }, // ⁽ ⁾
    .{ .a = 0x208D, .b = 0x208E }, // ₍ ₎
    .{ .a = 0x2264, .b = 0x2265 }, // ≤ ≥
    .{ .a = 0x226A, .b = 0x226B }, // ≪ ≫
    .{ .a = 0x2329, .b = 0x232A }, // 〈 〉
    .{ .a = 0x2768, .b = 0x2769 }, // ❨ ❩
    .{ .a = 0x276A, .b = 0x276B }, // ❪ ❫
    .{ .a = 0x276C, .b = 0x276D }, // ❬ ❭
    .{ .a = 0x276E, .b = 0x276F }, // ❮ ❯
    .{ .a = 0x2770, .b = 0x2771 }, // ❰ ❱
    .{ .a = 0x2772, .b = 0x2773 }, // ❲ ❳
    .{ .a = 0x2774, .b = 0x2775 }, // ❴ ❵
    .{ .a = 0x27E6, .b = 0x27E7 }, // ⟦ ⟧
    .{ .a = 0x27E8, .b = 0x27E9 }, // ⟨ ⟩
    .{ .a = 0x27EA, .b = 0x27EB }, // ⟪ ⟫
    .{ .a = 0x3008, .b = 0x3009 }, // 〈 〉
    .{ .a = 0x300A, .b = 0x300B }, // 《 》
    .{ .a = 0x300C, .b = 0x300D }, // 「 」
    .{ .a = 0x300E, .b = 0x300F }, // 『 』
    .{ .a = 0x3010, .b = 0x3011 }, // 【 】
    .{ .a = 0xFF08, .b = 0xFF09 }, // （ ）
    .{ .a = 0xFF1C, .b = 0xFF1E }, // ＜ ＞
    .{ .a = 0xFF3B, .b = 0xFF3D }, // ［ ］
    .{ .a = 0xFF5B, .b = 0xFF5D }, // ｛ ｝
};

/// Binary search `BIDI_RANGE_TABLE` for the UAX #9 character type of `cp`.
pub fn getUax9Type(cp: u21): Uax9Type {
    let lo: usize = 0;
    let hi: usize = BIDI_RANGE_TABLE.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const e = BIDI_RANGE_TABLE[mid];
        if (cp < e.start) {
            hi = mid;
        } else if (cp > e.end) {
            lo = mid + 1;
        } else {
            return e.bidi_type;
        }
    }
    return .ON;
}

/// Lookup mirrored counterpart for a Bidi_Mirrored character.
pub fn getUax9Mirror(cp: u21): u21 {
    for (pair of BIDI_MIRROR_PAIRS) {
        if (pair.a == cp) return pair.b;
        if (pair.b == cp) return pair.a;
    }
    return cp;
}

/// Resolve UAX #9 embedding levels for an array of code points (Weak W1-W7, Neutral N1-N2, Implicit I1-I2).
pub fn resolveUax9Levels(alloc: std.mem.Allocator, cps: []const u21, base_rtl: bool): ![]u8 {
    const n = cps.len;
    let levels = try unsafe { alloc.alloc(u8, n) };
    errdefer { unsafe { alloc.free(levels); } }
    if (n == 0) return levels;

    let types = try unsafe { alloc.alloc(Uax9Type, n) };
    defer { unsafe { alloc.free(types); } }

    const base_level: u8 = if (base_rtl) 1 else 0;
    const sor: Uax9Type = if (base_rtl) .R else .L;

    let i: usize = 0;
    while (i < n) {
        types[i] = getUax9Type(cps[i]);
        levels[i] = base_level;
        i += 1;
    }

    // W1: Examine each nonspacing mark (NSM)
    let prev_t: Uax9Type = sor;
    i = 0;
    while (i < n) {
        if (types[i] == .NSM) {
            types[i] = prev_t;
        } else {
            prev_t = types[i];
        }
        i += 1;
    }

    // W2: Search backward from each EN until first strong type; if AL, change EN -> AN
    let last_strong: Uax9Type = sor;
    i = 0;
    while (i < n) {
        const t = types[i];
        if (t == .L or t == .R or t == .AL) {
            last_strong = t;
        } else if (t == .EN and last_strong == .AL) {
            types[i] = .AN;
        }
        i += 1;
    }

    // W3: Change all ALs to R
    i = 0;
    while (i < n) {
        if (types[i] == .AL) types[i] = .R;
        i += 1;
    }

    // W4: Single ES between two ENs becomes EN; single CS between two ENs/ANs becomes that type
    i = 1;
    while (i + 1 < n) {
        if (types[i] == .ES and types[i - 1] == .EN and types[i + 1] == .EN) {
            types[i] = .EN;
        } else if (types[i] == .CS) {
            if (types[i - 1] == .EN and types[i + 1] == .EN) {
                types[i] = .EN;
            } else if (types[i - 1] == .AN and types[i + 1] == .AN) {
                types[i] = .AN;
            }
        }
        i += 1;
    }

    // W5: Sequence of ETs adjacent to EN changes to EN
    i = 0;
    while (i < n) {
        if (types[i] == .ET) {
            const run_start = i;
            while (i < n and types[i] == .ET) i += 1;
            const before_en = run_start > 0 and types[run_start - 1] == .EN;
            const after_en = i < n and types[i] == .EN;
            if (before_en or after_en) {
                let k = run_start;
                while (k < i) {
                    types[k] = .EN;
                    k += 1;
                }
            }
        } else {
            i += 1;
        }
    }

    // W6: Remaining ES, ET, CS become ON
    i = 0;
    while (i < n) {
        if (types[i] == .ES or types[i] == .ET or types[i] == .CS) {
            types[i] = .ON;
        }
        i += 1;
    }

    // W7: Search backward from each EN; if last strong type is L, change EN -> L
    last_strong = sor;
    i = 0;
    while (i < n) {
        if (types[i] == .L or types[i] == .R) {
            last_strong = types[i];
        } else if (types[i] == .EN and last_strong == .L) {
            types[i] = .L;
        }
        i += 1;
    }

    // N1 & N2: Resolve neutrals (ON, WS, S, B, BN)
    i = 0;
    while (i < n) {
        const t = types[i];
        if (t == .ON or t == .WS or t == .S or t == .B or t == .BN) {
            const run_start = i;
            while (i < n and (types[i] == .ON or types[i] == .WS or types[i] == .S or types[i] == .B or types[i] == .BN)) {
                i += 1;
            }
            const left_dir: Uax9Type = if (run_start > 0)
                (if (types[run_start - 1] == .L) .L else .R)
            else
                sor;
            const right_dir: Uax9Type = if (i < n)
                (if (types[i] == .L) .L else .R)
            else
                sor;
            const resolved: Uax9Type = if (left_dir == right_dir) left_dir else sor;
            let k = run_start;
            while (k < i) {
                types[k] = resolved;
                k += 1;
            }
        } else {
            i += 1;
        }
    }

    // I1 & I2: Implicit embedding levels
    i = 0;
    while (i < n) {
        if (base_level == 0) {
            if (types[i] == .R) {
                levels[i] = 1;
            } else if (types[i] == .AN or types[i] == .EN) {
                levels[i] = 2;
            }
        } else {
            if (types[i] == .L or types[i] == .EN or types[i] == .AN) {
                levels[i] = 2;
            }
        }
        i += 1;
    }
    return levels;
}

/// Apply UAX #9 L2 level-run reversal to produce visual code point ordering.
pub fn reorderUax9Visual(alloc: std.mem.Allocator, cps: []const u21, base_rtl: bool, mirror: bool): ![]u21 {
    const levels = try resolveUax9Levels(alloc, cps, base_rtl);
    defer { unsafe { alloc.free(levels); } }

    let out = try unsafe { alloc.dupe(u21, cps) };
    errdefer { unsafe { alloc.free(out); } }

    let max_level: u8 = 0;
    let i: usize = 0;
    while (i < levels.len) {
        if (levels[i] > max_level) max_level = levels[i];
        if (mirror and (levels[i] % 2) == 1) {
            out[i] = getUax9Mirror(out[i]);
        }
        i += 1;
    }

    let lvl: u8 = max_level;
    while (lvl >= 1) {
        let pos: usize = 0;
        while (pos < out.len) {
            if (levels[pos] >= lvl) {
                const start = pos;
                while (pos < out.len and levels[pos] >= lvl) pos += 1;
                std.mem.reverse(u21, out[start..pos]);
            } else {
                pos += 1;
            }
        }
        lvl -= 1;
    }
    return out;
}

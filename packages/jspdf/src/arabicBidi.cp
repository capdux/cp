// Pure CP port of jsPDF 4.2.1 Arabic contextual shaping parser & Unicode BiDi reordering engine.
const std = @import("std");
import { JsPdfError } from "./types.cp";

/// Arabic contextual presentation forms for a base Unicode code point.
pub struct ArabicFormEntry {
    base: u16,
    isolated: u16,
    final: u16,
    initial: u16,
    medial: u16,
    form_count: u8,
}

/// Complete Arabic Presentation Forms-B substitution table ported 1:1 from jsPDF `arabicSubstitionA`.
pub const ARABIC_SUBSTITUTION_TABLE: []const ArabicFormEntry = &.{
    .{ .base = 0x0621, .isolated = 0xFE80, .final = 0, .initial = 0, .medial = 0, .form_count = 1 },
    .{ .base = 0x0622, .isolated = 0xFE81, .final = 0xFE82, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0623, .isolated = 0xFE83, .final = 0xFE84, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0624, .isolated = 0xFE85, .final = 0xFE86, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0625, .isolated = 0xFE87, .final = 0xFE88, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0626, .isolated = 0xFE89, .final = 0xFE8A, .initial = 0xFE8B, .medial = 0xFE8C, .form_count = 4 },
    .{ .base = 0x0627, .isolated = 0xFE8D, .final = 0xFE8E, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0628, .isolated = 0xFE8F, .final = 0xFE90, .initial = 0xFE91, .medial = 0xFE92, .form_count = 4 },
    .{ .base = 0x0629, .isolated = 0xFE93, .final = 0xFE94, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x062A, .isolated = 0xFE95, .final = 0xFE96, .initial = 0xFE97, .medial = 0xFE98, .form_count = 4 },
    .{ .base = 0x062B, .isolated = 0xFE99, .final = 0xFE9A, .initial = 0xFE9B, .medial = 0xFE9C, .form_count = 4 },
    .{ .base = 0x062C, .isolated = 0xFE9D, .final = 0xFE9E, .initial = 0xFE9F, .medial = 0xFEA0, .form_count = 4 },
    .{ .base = 0x062D, .isolated = 0xFEA1, .final = 0xFEA2, .initial = 0xFEA3, .medial = 0xFEA4, .form_count = 4 },
    .{ .base = 0x062E, .isolated = 0xFEA5, .final = 0xFEA6, .initial = 0xFEA7, .medial = 0xFEA8, .form_count = 4 },
    .{ .base = 0x062F, .isolated = 0xFEA9, .final = 0xFEAA, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0630, .isolated = 0xFEAB, .final = 0xFEAC, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0631, .isolated = 0xFEAD, .final = 0xFEAE, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0632, .isolated = 0xFEAF, .final = 0xFEB0, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0633, .isolated = 0xFEB1, .final = 0xFEB2, .initial = 0xFEB3, .medial = 0xFEB4, .form_count = 4 },
    .{ .base = 0x0634, .isolated = 0xFEB5, .final = 0xFEB6, .initial = 0xFEB7, .medial = 0xFEB8, .form_count = 4 },
    .{ .base = 0x0635, .isolated = 0xFEB9, .final = 0xFEBA, .initial = 0xFEBB, .medial = 0xFEBC, .form_count = 4 },
    .{ .base = 0x0636, .isolated = 0xFEBD, .final = 0xFEBE, .initial = 0xFEBF, .medial = 0xFEC0, .form_count = 4 },
    .{ .base = 0x0637, .isolated = 0xFEC1, .final = 0xFEC2, .initial = 0xFEC3, .medial = 0xFEC4, .form_count = 4 },
    .{ .base = 0x0638, .isolated = 0xFEC5, .final = 0xFEC6, .initial = 0xFEC7, .medial = 0xFEC8, .form_count = 4 },
    .{ .base = 0x0639, .isolated = 0xFEC9, .final = 0xFECA, .initial = 0xFECB, .medial = 0xFECC, .form_count = 4 },
    .{ .base = 0x063A, .isolated = 0xFECD, .final = 0xFECE, .initial = 0xFECF, .medial = 0xFED0, .form_count = 4 },
    .{ .base = 0x0641, .isolated = 0xFED1, .final = 0xFED2, .initial = 0xFED3, .medial = 0xFED4, .form_count = 4 },
    .{ .base = 0x0642, .isolated = 0xFED5, .final = 0xFED6, .initial = 0xFED7, .medial = 0xFED8, .form_count = 4 },
    .{ .base = 0x0643, .isolated = 0xFED9, .final = 0xFEDA, .initial = 0xFEDB, .medial = 0xFEDC, .form_count = 4 },
    .{ .base = 0x0644, .isolated = 0xFEDD, .final = 0xFEDE, .initial = 0xFEDF, .medial = 0xFEE0, .form_count = 4 },
    .{ .base = 0x0645, .isolated = 0xFEE1, .final = 0xFEE2, .initial = 0xFEE3, .medial = 0xFEE4, .form_count = 4 },
    .{ .base = 0x0646, .isolated = 0xFEE5, .final = 0xFEE6, .initial = 0xFEE7, .medial = 0xFEE8, .form_count = 4 },
    .{ .base = 0x0647, .isolated = 0xFEE9, .final = 0xFEEA, .initial = 0xFEEB, .medial = 0xFEEC, .form_count = 4 },
    .{ .base = 0x0648, .isolated = 0xFEED, .final = 0xFEEE, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0649, .isolated = 0xFEEF, .final = 0xFEF0, .initial = 0xFBE8, .medial = 0xFBE9, .form_count = 4 },
    .{ .base = 0x064A, .isolated = 0xFEF1, .final = 0xFEF2, .initial = 0xFEF3, .medial = 0xFEF4, .form_count = 4 },
    .{ .base = 0x0671, .isolated = 0xFB50, .final = 0xFB51, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0677, .isolated = 0xFBDD, .final = 0, .initial = 0, .medial = 0, .form_count = 1 },
    .{ .base = 0x0679, .isolated = 0xFB66, .final = 0xFB67, .initial = 0xFB68, .medial = 0xFB69, .form_count = 4 },
    .{ .base = 0x067A, .isolated = 0xFB5E, .final = 0xFB5F, .initial = 0xFB60, .medial = 0xFB61, .form_count = 4 },
    .{ .base = 0x067B, .isolated = 0xFB52, .final = 0xFB53, .initial = 0xFB54, .medial = 0xFB55, .form_count = 4 },
    .{ .base = 0x067E, .isolated = 0xFB56, .final = 0xFB57, .initial = 0xFB58, .medial = 0xFB59, .form_count = 4 },
    .{ .base = 0x067F, .isolated = 0xFB62, .final = 0xFB63, .initial = 0xFB64, .medial = 0xFB65, .form_count = 4 },
    .{ .base = 0x0680, .isolated = 0xFB5A, .final = 0xFB5B, .initial = 0xFB5C, .medial = 0xFB5D, .form_count = 4 },
    .{ .base = 0x0683, .isolated = 0xFB76, .final = 0xFB77, .initial = 0xFB78, .medial = 0xFB79, .form_count = 4 },
    .{ .base = 0x0684, .isolated = 0xFB72, .final = 0xFB73, .initial = 0xFB74, .medial = 0xFB75, .form_count = 4 },
    .{ .base = 0x0686, .isolated = 0xFB7A, .final = 0xFB7B, .initial = 0xFB7C, .medial = 0xFB7D, .form_count = 4 },
    .{ .base = 0x0687, .isolated = 0xFB7E, .final = 0xFB7F, .initial = 0xFB80, .medial = 0xFB81, .form_count = 4 },
    .{ .base = 0x0688, .isolated = 0xFB88, .final = 0xFB89, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x068C, .isolated = 0xFB84, .final = 0xFB85, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x068D, .isolated = 0xFB82, .final = 0xFB83, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x068E, .isolated = 0xFB86, .final = 0xFB87, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0691, .isolated = 0xFB8C, .final = 0xFB8D, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x0698, .isolated = 0xFB8A, .final = 0xFB8B, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06A4, .isolated = 0xFB6A, .final = 0xFB6B, .initial = 0xFB6C, .medial = 0xFB6D, .form_count = 4 },
    .{ .base = 0x06A6, .isolated = 0xFB6E, .final = 0xFB6F, .initial = 0xFB70, .medial = 0xFB71, .form_count = 4 },
    .{ .base = 0x06A9, .isolated = 0xFB8E, .final = 0xFB8F, .initial = 0xFB90, .medial = 0xFB91, .form_count = 4 },
    .{ .base = 0x06AD, .isolated = 0xFBD3, .final = 0xFBD4, .initial = 0xFBD5, .medial = 0xFBD6, .form_count = 4 },
    .{ .base = 0x06AF, .isolated = 0xFB92, .final = 0xFB93, .initial = 0xFB94, .medial = 0xFB95, .form_count = 4 },
    .{ .base = 0x06B1, .isolated = 0xFB9A, .final = 0xFB9B, .initial = 0xFB9C, .medial = 0xFB9D, .form_count = 4 },
    .{ .base = 0x06B3, .isolated = 0xFB96, .final = 0xFB97, .initial = 0xFB98, .medial = 0xFB99, .form_count = 4 },
    .{ .base = 0x06BA, .isolated = 0xFB9E, .final = 0xFB9F, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06BB, .isolated = 0xFBA0, .final = 0xFBA1, .initial = 0xFBA2, .medial = 0xFBA3, .form_count = 4 },
    .{ .base = 0x06BE, .isolated = 0xFBAA, .final = 0xFBAB, .initial = 0xFBAC, .medial = 0xFBAD, .form_count = 4 },
    .{ .base = 0x06C0, .isolated = 0xFBA4, .final = 0xFBA5, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06C1, .isolated = 0xFBA6, .final = 0xFBA7, .initial = 0xFBA8, .medial = 0xFBA9, .form_count = 4 },
    .{ .base = 0x06C5, .isolated = 0xFBE0, .final = 0xFBE1, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06C6, .isolated = 0xFBD9, .final = 0xFBDA, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06C7, .isolated = 0xFBD7, .final = 0xFBD8, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06C8, .isolated = 0xFBDB, .final = 0xFBDC, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06C9, .isolated = 0xFBE2, .final = 0xFBE3, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06CB, .isolated = 0xFBDE, .final = 0xFBDF, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06CC, .isolated = 0xFBFC, .final = 0xFBFD, .initial = 0xFBFE, .medial = 0xFBFF, .form_count = 4 },
    .{ .base = 0x06D0, .isolated = 0xFBE4, .final = 0xFBE5, .initial = 0xFBE6, .medial = 0xFBE7, .form_count = 4 },
    .{ .base = 0x06D2, .isolated = 0xFBAE, .final = 0xFBAF, .initial = 0, .medial = 0, .form_count = 2 },
    .{ .base = 0x06D3, .isolated = 0xFBB0, .final = 0xFBB1, .initial = 0, .medial = 0, .form_count = 2 },
};

/// Two-character Arabic ligature mapping (Lam-Alef & Shadda+Diacritic).
pub struct ArabicLigature2 {
    first: u16,
    second: u16,
    ligature: u16,
}

pub const ARABIC_LIGATURES_2: []const ArabicLigature2 = &.{
    .{ .first = 0xFEDF, .second = 0xFE82, .ligature = 0xFEF5 }, // LAM+ALEF MADDA isolated
    .{ .first = 0xFEDF, .second = 0xFE84, .ligature = 0xFEF7 }, // LAM+ALEF HAMZA ABOVE isolated
    .{ .first = 0xFEDF, .second = 0xFE88, .ligature = 0xFEF9 }, // LAM+ALEF HAMZA BELOW isolated
    .{ .first = 0xFEDF, .second = 0xFE8E, .ligature = 0xFEFB }, // LAM+ALEF isolated
    .{ .first = 0xFEE0, .second = 0xFE82, .ligature = 0xFEF6 }, // LAM+ALEF MADDA final
    .{ .first = 0xFEE0, .second = 0xFE84, .ligature = 0xFEF8 }, // LAM+ALEF HAMZA ABOVE final
    .{ .first = 0xFEE0, .second = 0xFE88, .ligature = 0xFEFA }, // LAM+ALEF HAMZA BELOW final
    .{ .first = 0xFEE0, .second = 0xFE8E, .ligature = 0xFEFC }, // LAM+ALEF final
    .{ .first = 0x0651, .second = 0x064C, .ligature = 0xFC5E }, // Shadda + Dammatan
    .{ .first = 0x0651, .second = 0x064D, .ligature = 0xFC5F }, // Shadda + Kasratan
    .{ .first = 0x0651, .second = 0x064E, .ligature = 0xFC60 }, // Shadda + Fatha
    .{ .first = 0x0651, .second = 0x064F, .ligature = 0xFC61 }, // Shadda + Damma
    .{ .first = 0x0651, .second = 0x0650, .ligature = 0xFC62 }, // Shadda + Kasra
};

/// Lookup Arabic substitution entry for a Unicode code point.
pub fn lookupArabicForm(cp: u21): ArabicFormEntry? {
    if (cp < 0x0621 or cp > 0x06D3) return null;
    const target: u16 = @intCast(cp);
    for (entry of ARABIC_SUBSTITUTION_TABLE) {
        if (entry.base == target) return entry;
    }
    return null;
}

pub fn isArabicLetter(cp: u21): bool {
    return cp >= 0x0600 and cp <= 0x06FF and lookupArabicForm(cp) != null;
}

pub fn isArabicEndLetter(cp: u21): bool {
    if (entry := lookupArabicForm(cp)) {
        return entry.form_count <= 2;
    }
    return false;
}

pub fn isArabicAlfLetter(cp: u21): bool {
    return cp == 0x0622 or cp == 0x0623 or cp == 0x0625 or cp == 0x0627;
}

pub fn isArabicDiacritic(cp: u21): bool {
    return (cp >= 0x064B and cp <= 0x0655) or cp == 0x0670;
}

/// Contextual form index: -1 = unchanged, 0 = isolated, 1 = final, 2 = initial, 3 = medial.
pub fn getCorrectArabicForm(cur: u21, before: u21, next: u21): i8 {
    const entry = lookupArabicForm(cur) orelse return -1;
    const has_final = entry.form_count >= 2;
    const has_medial = entry.form_count == 4;
    const before_is_ar = isArabicLetter(before);
    const next_is_ar = isArabicLetter(next);
    const before_is_end = isArabicEndLetter(before);
    const cur_is_end = isArabicEndLetter(cur);

    if (!has_final or
        (!before_is_ar and !next_is_ar) or
        (!next_is_ar and before_is_end) or
        (cur_is_end and !before_is_ar) or
        (cur_is_end and isArabicAlfLetter(before)) or
        (cur_is_end and before_is_end))
    {
        return 0; // isolated
    }
    if (has_medial and before_is_ar and !before_is_end and next_is_ar) {
        return 3; // medial
    }
    if (entry.form_count >= 3 and (!before_is_ar or before_is_end) and next_is_ar) {
        return 2; // initial
    }
    return 1; // final
}

/// Resolve 2-char and 4-char (Allah) Arabic ligatures on a code point array.
pub fn resolveArabicLigatures(alloc: std.mem.Allocator, cps: []const u21): ![]u21 {
    let out = std.ArrayListUnmanaged(u21).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < cps.len) {
        // Check 4-char Allah ligature: 0xFE8D 0xFEDF 0xFEE0 0xFEEA -> 0xFDF2
        if (i + 3 < cps.len and
            cps[i] == 0xFE8D and cps[i + 1] == 0xFEDF and
            cps[i + 2] == 0xFEE0 and cps[i + 3] == 0xFEEA)
        {
            try out.append(alloc, 0xFDF2);
            i += 4;
            continue;
        }
        // Check 2-char ligatures
        if (i + 1 < cps.len and cps[i] <= 0xFFFF and cps[i + 1] <= 0xFFFF) {
            const c1: u16 = @intCast(cps[i]);
            const c2: u16 = @intCast(cps[i + 1]);
            let matched = false;
            for (lig of ARABIC_LIGATURES_2) {
                if (lig.first == c1 and lig.second == c2) {
                    try out.append(alloc, lig.ligature);
                    i += 2;
                    matched = true;
                    break;
                }
            }
            if (matched) continue;
        }
        try out.append(alloc, cps[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Shape UTF-8 Arabic text into contextual Unicode Presentation Forms-B + ligatures (jsPDF `processArabic`).
pub fn processArabic(alloc: std.mem.Allocator, utf8_text: []const u8): ![]u8 {
    // Decode UTF-8 to code points
    let cps = std.ArrayListUnmanaged(u21).empty;
    defer cps.deinit(alloc);
    let i: usize = 0;
    while (i < utf8_text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(utf8_text[i]) catch 1;
        const end = @min(i + seq_len, utf8_text.len);
        const cp: u21 = std.unicode.utf8Decode(utf8_text[i..end]) catch utf8_text[i];
        try cps.append(alloc, cp);
        i = end;
    }

    let shaped = try alloc.alloc(u21, cps.items.len);
    defer alloc.free(shaped);

    let idx: usize = 0;
    while (idx < cps.items.len) {
        const cur = cps.items[idx];
        const before: u21 = if (idx > 0) cps.items[idx - 1] else 0;
        const next: u21 = if (idx + 1 < cps.items.len) cps.items[idx + 1] else 0;
        const form = getCorrectArabicForm(cur, before, next);
        if (form >= 0) {
            const entry = lookupArabicForm(cur).?;
            shaped[idx] = switch (form) {
                0 => entry.isolated,
                1 => if (entry.final != 0) entry.final else entry.isolated,
                2 => if (entry.initial != 0) entry.initial else entry.isolated,
                3 => if (entry.medial != 0) entry.medial else entry.isolated,
                else => cur,
            };
        } else {
            shaped[idx] = cur;
        }
        idx += 1;
    }

    const with_ligs = try resolveArabicLigatures(alloc, shaped);
    defer alloc.free(with_ligs);

    // Re-encode to UTF-8
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (cp of with_ligs) {
        let buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &buf) catch 0;
        if (n > 0) try out.appendSlice(alloc, buf[0..n]);
    }
    return out.toOwnedSlice(alloc);
}

// ---------------------------------------------------------------------------
// Unicode BiDi Reordering Engine (matching jsPDF `BidiEngine`)
// ---------------------------------------------------------------------------

/// Simplified Unicode BiDi character direction class.
pub enum BidiClass {
    L, // Left-to-Right
    R, // Right-to-Left (Hebrew, etc.)
    AL, // Arabic Letter
    EN, // European Number
    AN, // Arabic-Indic Number
    WS, // Whitespace
    ON, // Other Neutral
}

/// Classify a Unicode code point into its BiDi direction class.
pub fn classifyBidiChar(cp: u21): BidiClass {
    if ((cp >= 0x0590 and cp <= 0x05FF) or (cp >= 0xFB1D and cp <= 0xFB4F)) return .R;
    if ((cp >= 0x0600 and cp <= 0x06FF) or (cp >= 0x0750 and cp <= 0x077F) or
        (cp >= 0xFB50 and cp <= 0xFDFF) or (cp >= 0xFE70 and cp <= 0xFEFF))
    {
        if (cp >= 0x0660 and cp <= 0x0669) return .AN;
        return .AL;
    }
    if (cp >= '0' and cp <= '9') return .EN;
    if (cp == ' ' or cp == '\t' or cp == '\r' or cp == '\n') return .WS;
    if ((cp >= 'A' and cp <= 'Z') or (cp >= 'a' and cp <= 'z') or (cp >= 0x00C0 and cp <= 0x024F)) {
        return .L;
    }
    return .ON;
}

/// Mirror symmetric brackets for RTL visual rendering (e.g. `(` <-> `)`, `[` <-> `]`, `{` <-> `}`).
pub fn mirrorBidiChar(cp: u21): u21 {
    return switch (cp) {
        '(' => ')',
        ')' => '(',
        '[' => ']',
        ']' => '[',
        '{' => '}',
        '}' => '{',
        '<' => '>',
        '>' => '<',
        0x00AB => 0x00BB,
        0x00BB => 0x00AB,
        else => cp,
    };
}

/// Options for BiDi logical-to-visual reordering.
pub struct BidiOptions {
    is_input_rtl: bool = false,
    is_symmetric_swapping: bool = true,
}

/// Perform BiDi logical-to-visual reordering on a UTF-8 string (keeping LTR/number runs intact inside RTL text).
pub fn doBidiReorder(alloc: std.mem.Allocator, utf8_text: []const u8, opts: BidiOptions): ![]u8 {
    let cps = std.ArrayListUnmanaged(u21).empty;
    defer cps.deinit(alloc);
    let has_rtl = opts.is_input_rtl;

    let i: usize = 0;
    while (i < utf8_text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(utf8_text[i]) catch 1;
        const end = @min(i + seq_len, utf8_text.len);
        const cp: u21 = std.unicode.utf8Decode(utf8_text[i..end]) catch utf8_text[i];
        const cls = classifyBidiChar(cp);
        if (cls == .R or cls == .AL) has_rtl = true;
        try cps.append(alloc, cp);
        i = end;
    }

    if (!has_rtl or cps.items.len <= 1) {
        return alloc.dupe(u8, utf8_text);
    }

    // Reverse full sequence for RTL base direction, then restore LTR/number runs
    let visual = try alloc.dupe(u21, cps.items);
    defer alloc.free(visual);

    if (opts.is_input_rtl) {
        std.mem.reverse(u21, visual);
        if (opts.is_symmetric_swapping) {
            let k: usize = 0;
            while (k < visual.len) {
                visual[k] = mirrorBidiChar(visual[k]);
                k += 1;
            }
        }
        // Re-reverse contiguous LTR/number runs so Latin words & numbers read left-to-right
        let pos: usize = 0;
        while (pos < visual.len) {
            const cls = classifyBidiChar(visual[pos]);
            if (cls == .L or cls == .EN or cls == .AN) {
                const run_start = pos;
                while (pos < visual.len) {
                    const c2 = classifyBidiChar(visual[pos]);
                    if (c2 == .L or c2 == .EN or c2 == .AN) {
                        pos += 1;
                    } else {
                        break;
                    }
                }
                std.mem.reverse(u21, visual[run_start..pos]);
            } else {
                pos += 1;
            }
        }
    } else {
        // LTR base direction: reverse only contiguous RTL runs
        let pos: usize = 0;
        while (pos < visual.len) {
            const cls = classifyBidiChar(visual[pos]);
            if (cls == .R or cls == .AL) {
                const run_start = pos;
                while (pos < visual.len) {
                    const c2 = classifyBidiChar(visual[pos]);
                    if (c2 == .R or c2 == .AL or c2 == .WS) {
                        pos += 1;
                    } else {
                        break;
                    }
                }
                // Trim trailing whitespace from RTL run
                let run_end = pos;
                while (run_end > run_start and classifyBidiChar(visual[run_end - 1]) == .WS) {
                    run_end -= 1;
                }
                if (run_end > run_start) {
                    std.mem.reverse(u21, visual[run_start..run_end]);
                }
            } else {
                pos += 1;
            }
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (cp of visual) {
        let buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &buf) catch 0;
        if (n > 0) try out.appendSlice(alloc, buf[0..n]);
    }
    return out.toOwnedSlice(alloc);
}

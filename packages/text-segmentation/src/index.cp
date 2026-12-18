// Source: npm/text-segmentation@1.0.3 (https://github.com/niklasvh/text-segmentation, MIT) | Upstream LOC: 233 -> CP LOC: 252 (108.2%)
const std = @import("std");
import {
    GraphemeCat,
    Graphemes,
    grapheme_category,
    decode_utf8_at,
    new_graphemes,
    new_unicode_words,
    new_word_bounds,
    new_unicode_sentences,
    new_sentence_bounds,
    countGraphemes,
} from "unicode-segmentation";

/// UAX #29 grapheme cluster break property classes (matching upstream `classes`).
pub enum GraphemeClass: u8 {
    Other = 0,
    Prepend = 1,
    CR = 2,
    LF = 3,
    Control = 4,
    Extend = 5,
    Regional_Indicator = 6,
    SpacingMark = 7,
    L = 8,
    V = 9,
    T = 10,
    LV = 11,
    LVT = 12,
    ZWJ = 13,
    Extended_Pictographic = 14,
    RI = 15,
}

/// Break indicator constants from Unicode UAX #29 test format.
pub const BREAK_NOT_ALLOWED: []const u8 = "\xc3\x97"; // "×"
pub const BREAK_ALLOWED: []const u8 = "\xc3\xb7"; // "÷"

/// Decode a UTF-8 string into an owned slice of Unicode scalar code points.
pub fn toCodePoints(alloc: std.mem.Allocator, str: []const u8): ([]u32) ! anyerror {
    let list = std.ArrayList(u32).empty;
    errdefer list.deinit(alloc);

    let pos: usize = 0;
    while (pos < str.len) {
        const decoded = decode_utf8_at(str, pos);
        try list.append(alloc, decoded.cp);
        pos += if (decoded.len > 0) decoded.len else 1;
    }
    return try list.toOwnedSlice(alloc);
}

/// Encode a slice of Unicode scalar code points into a UTF-8 byte slice.
pub fn fromCodePoint(alloc: std.mem.Allocator, code_points: []const u32): ([]u8) ! anyerror {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let buf: [4]u8 = [0, 0, 0, 0];
    for (cp of code_points) {
        if (cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF)) {
            const n = std.unicode.utf8Encode(@intCast(cp), &buf) catch continue;
            try out.appendSlice(alloc, buf[0..n]);
        } else {
            // Replacement character U+FFFD for invalid surrogate/out-of-range scalar
            try out.appendSlice(alloc, "\xef\xbf\xbd");
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Map a Unicode scalar code point to its UAX #29 `GraphemeClass` via `unicode-segmentation`.
pub fn codePointToClass(code_point: u32): GraphemeClass {
    return switch (grapheme_category(code_point).cat) {
        .GC_Any => .Other,
        .GC_Prepend => .Prepend,
        .GC_CR => .CR,
        .GC_LF => .LF,
        .GC_Control => .Control,
        .GC_Extend => .Extend,
        .GC_Regional_Indicator => .RI,
        .GC_SpacingMark => .SpacingMark,
        .GC_L => .L,
        .GC_V => .V,
        .GC_T => .T,
        .GC_LV => .LV,
        .GC_LVT => .LVT,
        .GC_ZWJ => .ZWJ,
        .GC_Extended_Pictographic => .Extended_Pictographic,
        .GC_InCB_Consonant => .Other,
    };
}

/// Evaluate UAX #29 grapheme cluster break rules (GB1..GB12) at `index` in `code_points`.
/// Returns `BREAK_ALLOWED` ("÷") or `BREAK_NOT_ALLOWED` ("×").
pub fn graphemeBreakAtIndex(code_points: []const u32, index: usize): []const u8 {
    // GB1 / GB2: Break at the start and end of text.
    if (index == 0 || index >= code_points.len) {
        return BREAK_ALLOWED;
    }

    const current = codePointToClass(code_points[index - 1]);
    const next = codePointToClass(code_points[index]);

    // GB3: Do not break between a CR and LF.
    if (current == .CR && next == .LF) {
        return BREAK_NOT_ALLOWED;
    }
    // GB4 / GB5: Otherwise, break before and after controls.
    if (current == .CR || current == .LF || current == .Control) {
        return BREAK_ALLOWED;
    }
    if (next == .CR || next == .LF || next == .Control) {
        return BREAK_ALLOWED;
    }
    // GB6..GB8: Do not break Hangul syllable sequences.
    if (current == .L && (next == .L || next == .V || next == .LV || next == .LVT)) {
        return BREAK_NOT_ALLOWED;
    }
    if ((current == .LV || current == .V) && (next == .V || next == .T)) {
        return BREAK_NOT_ALLOWED;
    }
    if ((current == .LVT || current == .T) && next == .T) {
        return BREAK_NOT_ALLOWED;
    }
    // GB9 / GB9a / GB9b: Do not break before Extend/ZWJ/SpacingMark or after Prepend.
    if (next == .ZWJ || next == .Extend || next == .SpacingMark) {
        return BREAK_NOT_ALLOWED;
    }
    if (current == .Prepend) {
        return BREAK_NOT_ALLOWED;
    }
    // GB11: Do not break within emoji ZWJ sequences.
    if (current == .ZWJ && next == .Extended_Pictographic) {
        let prev_idx: usize = index - 1;
        while (prev_idx > 0) {
            prev_idx -= 1;
            const prev = codePointToClass(code_points[prev_idx]);
            if (prev == .Extend) continue;
            if (prev == .Extended_Pictographic) return BREAK_NOT_ALLOWED;
            break;
        }
    }
    // GB12 / GB13: Do not break within emoji regional indicator flag pairs.
    if ((current == .RI || current == .Regional_Indicator) &&
        (next == .RI || next == .Regional_Indicator))
    {
        let ri_count: usize = 0;
        let prev_idx: usize = index - 1;
        while (prev_idx > 0) {
            prev_idx -= 1;
            const prev = codePointToClass(code_points[prev_idx]);
            if (prev == .RI || prev == .Regional_Indicator) {
                ri_count += 1;
            } else {
                break;
            }
        }
        if (ri_count % 2 == 0) {
            return BREAK_NOT_ALLOWED;
        }
    }
    return BREAK_ALLOWED;
}

/// Iterator over UAX #29 extended grapheme clusters backed by `unicode-segmentation`.
pub struct GraphemeBreaker {
    src: []const u8,
    inner: Graphemes,

    pub static fn init(str: []const u8): GraphemeBreaker {
        return GraphemeBreaker {
            src: str,
            inner: new_graphemes(str, true),
        };
    }

    /// Return the next extended grapheme cluster slice, or `null` when exhausted.
    pub fn next(*_): ([]const u8)? {
        return _.inner.next();
    }

    /// Reset the breaker to the start of the input string.
    pub fn reset(*_) {
        _.inner = new_graphemes(_.src, true);
    }
}

/// Split a UTF-8 string into its UAX #29 extended grapheme clusters.
pub fn splitGraphemes(alloc: std.mem.Allocator, str: []const u8): ([][]const u8) ! anyerror {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let breaker = GraphemeBreaker.init(str);
    while (g := breaker.next()) {
        try out.append(alloc, g);
    }
    return try out.toOwnedSlice(alloc);
}

/// Count extended grapheme clusters in `str` without heap allocation.
pub fn graphemeCount(str: []const u8): usize {
    return countGraphemes(str);
}

/// Split a UTF-8 string into UAX #29 alphanumeric Unicode words.
pub fn splitWords(alloc: std.mem.Allocator, str: []const u8): ([][]const u8) ! anyerror {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let it = new_unicode_words(str);
    while (w := it.next()) {
        try out.append(alloc, w);
    }
    return try out.toOwnedSlice(alloc);
}

/// Split a UTF-8 string on all UAX #29 word boundaries (preserving whitespace/punctuation).
pub fn splitWordBounds(alloc: std.mem.Allocator, str: []const u8): ([][]const u8) ! anyerror {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let it = new_word_bounds(str);
    while (w := it.next()) {
        try out.append(alloc, w);
    }
    return try out.toOwnedSlice(alloc);
}

/// Split a UTF-8 string into UAX #29 sentences containing alphanumeric text.
pub fn splitSentences(alloc: std.mem.Allocator, str: []const u8): ([][]const u8) ! anyerror {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let it = new_unicode_sentences(str);
    while (s := it.next()) {
        try out.append(alloc, s);
    }
    return try out.toOwnedSlice(alloc);
}

/// Split a UTF-8 string on all UAX #29 sentence boundaries.
pub fn splitSentenceBounds(alloc: std.mem.Allocator, str: []const u8): ([][]const u8) ! anyerror {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let it = new_sentence_bounds(str);
    while (s := it.next()) {
        try out.append(alloc, s);
    }
    return try out.toOwnedSlice(alloc);
}

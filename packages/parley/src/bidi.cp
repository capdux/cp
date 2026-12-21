import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley_engine/src/bidi.rs
// Lightweight Unicode UAX #9 BiDi resolution, UTF-8 decoding, and script classification.

import { BaseDirection } from "./style.cp";

/// A single UTF-8 decoded Unicode scalar value together with its byte span `[byte_start, byte_end)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodedChar {
    /// Decoded Unicode codepoint (`U+FFFD` on malformed UTF-8 sequences).
    cp: u32 = 0;
    /// Inclusive starting byte offset within the source UTF-8 buffer.
    byte_start: usize = 0;
    /// Exclusive ending byte offset within the source UTF-8 buffer.
    byte_end: usize = 0;
}

/// Decodes a single UTF-8 codepoint starting at `offset`.
///
/// Validates UTF-8 overlong encodings, UTF-16 surrogate ranges (`U+D800..=U+DFFF`),
/// and the maximum Unicode scalar value (`U+10FFFF`). On invalid sequences, emits
/// `U+FFFD` (replacement character) and advances by 1 byte.
pub fn decodeUtf8Next(text: []const u8, offset: usize): DecodedChar {
    if (offset >= text.len) {
        return DecodedChar{ cp: 0, byte_start: offset, byte_end: offset };
    }
    const b0 = text[offset];
    if (b0 < 0x80) {
        return DecodedChar{
            cp: b0 as u32,
            byte_start: offset,
            byte_end: offset + 1,
        };
    }
    if ((b0 & 0xE0) == 0xC0 && offset + 1 < text.len) {
        const b1 = text[offset + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            if (cp >= 0x80) {
                return DecodedChar{ cp: cp, byte_start: offset, byte_end: offset + 2 };
            }
        }
    } else if ((b0 & 0xF0) == 0xE0 && offset + 2 < text.len) {
        const b1 = text[offset + 1];
        const b2 = text[offset + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x0F) as u32) << 12)
                | (((b1 & 0x3F) as u32) << 6)
                | ((b2 & 0x3F) as u32);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                return DecodedChar{ cp: cp, byte_start: offset, byte_end: offset + 3 };
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && offset + 3 < text.len) {
        const b1 = text[offset + 1];
        const b2 = text[offset + 2];
        const b3 = text[offset + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = (((b0 & 0x07) as u32) << 18)
                | (((b1 & 0x3F) as u32) << 12)
                | (((b2 & 0x3F) as u32) << 6)
                | ((b3 & 0x3F) as u32);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return DecodedChar{ cp: cp, byte_start: offset, byte_end: offset + 4 };
            }
        }
    }
    return DecodedChar{
        cp: 0xFFFD,
        byte_start: offset,
        byte_end: offset + 1,
    };
}

/// Lightweight Unicode Bidirectional Algorithm (UAX #9) character class.
///
/// Covers the core strong, weak, and neutral categories used by [`resolveBidiParagraph`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiClass {
    /// Strong left-to-right (`L`).
    L,
    /// Strong right-to-left (`R`, e.g., Hebrew).
    R,
    /// Strong Arabic right-to-left letter (`AL`).
    AL,
    /// Weak European number (`EN`, ASCII digits `'0'..'9'`).
    EN,
    /// Weak Arabic-Indic number (`AN`).
    AN,
    /// Weak European number separator (`ES`, `'+'` / `'-'`).
    ES,
    /// Weak European number terminator (`ET`, currency / percent / hash signs).
    ET,
    /// Weak common number separator (`CS`, `','`, `'.'`, `':'`, `'/'`).
    CS,
    /// Weak nonspacing combining mark (`NSM`).
    NSM,
    /// Paragraph separator (`B`).
    B,
    /// Segment separator (`S`, horizontal/vertical tab).
    S,
    /// Whitespace (`WS`).
    WS,
    /// Other neutral (`ON`, punctuation, symbols, emoji).
    ON,
}

/// Coarse Unicode script classification used by lightweight run segmentation and shaping fallback.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ScriptKind {
    /// Latin script (`A-Z`, `a-z`, Latin-1 / Extended).
    Latin,
    /// Arabic script blocks.
    Arabic,
    /// Hebrew script block (`U+0590..=U+05FF`).
    Hebrew,
    /// CJK Unified Ideographs and compatibility ideographs.
    Cjk,
    /// Korean Hangul syllables (`U+AC00..=U+D7AF`).
    Hangul,
    /// Japanese Hiragana and Katakana (`U+3040..=U+30FF`).
    Kana,
    /// Emoji and symbol pictographs.
    Emoji,
    /// Common or inherited script characters.
    Common,
}

/// Returns `true` if `cp` falls within common Unicode emoji and pictograph blocks.
pub fn isEmoji(cp: u32): bool {
    return (cp >= 0x1F300 && cp <= 0x1FAFF)
        || (cp >= 0x2600 && cp <= 0x27BF)
        || (cp >= 0x2300 && cp <= 0x23FF);
}

/// Returns `true` if `cp` is an ideographic, Kana, or Hangul codepoint that permits
/// inter-character line breaking under UAX #14.
pub fn isCjkBreakable(cp: u32): bool {
    return (cp >= 0x4E00 && cp <= 0x9FFF)
        || (cp >= 0x3400 && cp <= 0x4DBF)
        || (cp >= 0x3040 && cp <= 0x30FF)
        || (cp >= 0xAC00 && cp <= 0xD7AF)
        || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0x20000 && cp <= 0x2A6DF);
}

/// Returns `true` if `cp` is an inline whitespace character (space, tab, form feed,
/// vertical tab, or ideographic space `U+3000`).
pub fn isWhitespace(cp: u32): bool {
    return cp == 0x20 || cp == 0x09 || cp == 0x0C || cp == 0x0B || cp == 0x3000;
}

/// Classifies a Unicode scalar value into a coarse [`ScriptKind`] bucket.
pub fn classifyScript(cp: u32): ScriptKind {
    if (isEmoji(cp)) return .Emoji;
    if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0xF900 && cp <= 0xFAFF)) {
        return .Cjk;
    }
    if (cp >= 0x3040 && cp <= 0x30FF) return .Kana;
    if (cp >= 0xAC00 && cp <= 0xD7AF) return .Hangul;
    if (cp >= 0x0590 && cp <= 0x05FF) return .Hebrew;
    if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) || (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF)) {
        return .Arabic;
    }
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= 0x00C0 && cp <= 0x024F)) {
        return .Latin;
    }
    return .Common;
}

/// Classifies a Unicode scalar value into its UAX #9 [`BidiClass`].
pub fn classifyBidi(cp: u32): BidiClass {
    if (cp == 0x0A || cp == 0x0D || cp == 0x85 || cp == 0x2029) return .B;
    if (cp == 0x09 || cp == 0x0B || cp == 0x1F) return .S;
    if (cp == 0x20 || cp == 0x0C || cp == 0x2000 || cp == 0x3000) return .WS;
    if (cp >= '0' && cp <= '9') return .EN;
    if (cp >= 0x0660 && cp <= 0x0669) return .AN;
    if (cp == '+' || cp == '-') return .ES;
    if (cp == '#' || cp == '$' || cp == '%' || cp == 0x00A2 || cp == 0x00A3 || cp == 0x20AC) return .ET;
    if (cp == ',' || cp == '.' || cp == ':' || cp == '/') return .CS;
    if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x0591 && cp <= 0x05BD) || (cp >= 0x064B && cp <= 0x065F)) {
        return .NSM;
    }
    // Hebrew strong R
    if ((cp >= 0x0590 && cp <= 0x05FF) || cp == 0x200F) return .R;
    // Arabic strong AL
    if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) || (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF)) {
        return .AL;
    }
    // Common ASCII punctuation & symbols -> ON
    if ((cp >= 0x21 && cp <= 0x2F) || (cp >= 0x3A && cp <= 0x40) || (cp >= 0x5B && cp <= 0x60) || (cp >= 0x7B && cp <= 0x7E)) {
        return .ON;
    }
    if (isEmoji(cp)) return .ON;
    // Strong LTR (Latin, Greek, Cyrillic, CJK, Kana, Hangul, etc.)
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= 0x00C0 && cp <= 0x058F) || (cp >= 0x0900 && cp <= 0x1FFF) || isCjkBreakable(cp)) {
        return .L;
    }
    return .ON;
}

/// Result of resolving a paragraph's Unicode Bidirectional Algorithm (UAX #9) embedding levels.
///
/// Owns the decoded character slice and per-character resolved embedding levels; callers must
/// invoke [`BidiParagraph.deinit`] to release the backing buffers.
pub struct BidiParagraph {
    /// Allocator backing `chars` and `levels`.
    alloc: std.mem.Allocator;
    /// Resolved paragraph base embedding level (`0` for LTR, `1` for RTL).
    base_level: u8 = 0;
    /// Decoded UTF-8 characters in logical order.
    chars: []DecodedChar = [];
    /// Resolved UAX #9 embedding level for each entry in `chars`.
    levels: []u8 = [];

    /// Frees the owned `chars` and `levels` buffers and resets slices to empty.
    pub fn deinit(*_) {
        if (_.chars.len > 0) unsafe { _.alloc.free(_.chars); }
        if (_.levels.len > 0) unsafe { _.alloc.free(_.levels); }
        _.chars = [];
        _.levels = [];
    }

    /// Returns `true` if the paragraph base embedding level is odd (right-to-left).
    pub fn isRtl(): bool {
        return (_.base_level & 1) == 1;
    }
}

/// Returns `true` if `c` is a strong directional BiDi class (`L`, `R`, or `AL`).
fn isStrongDir(c: BidiClass): bool {
    return c == .L || c == .R || c == .AL;
}

/// Returns `true` if `c` behaves as a neutral or separator during UAX #9 rules N1/N2.
fn isNeutralLike(c: BidiClass): bool {
    return c == .WS || c == .ON || c == .S || c == .B || c == .ES || c == .ET || c == .CS;
}

/// Resolves UAX #9 lightweight BiDi embedding levels for a single paragraph.
///
/// Executes the core UAX #9 pipeline:
/// - **P2 / P3**: Determines paragraph base embedding level from `base_dir` (or first strong character when `.Auto`).
/// - **W1 – W7**: Resolves weak types (`NSM`, `EN`/`AN`, `AL -> R`, `ES`/`ET`/`CS`).
/// - **N1 / N2**: Resolves neutral runs from surrounding strong directions or embedding direction.
/// - **I1 / I2**: Assigns final implicit embedding levels for even (LTR) and odd (RTL) paragraphs.
pub fn resolveBidiParagraph(
    alloc: std.mem.Allocator,
    text: []const u8,
    base_dir: BaseDirection
): BidiParagraph! {
    let char_list = ManagedVec<DecodedChar>.init(alloc);

    let off: usize = 0;
    while (off < text.len) {
        const dc = decodeUtf8Next(text, off);
        try char_list.push(dc);
        off = dc.byte_end;
    }

    const n = char_list.items.len;
    const chars = try unsafe { alloc.alloc(DecodedChar, n) };
    errdefer { unsafe { alloc.free(chars); } }
    if (n > 0) {
        @memcpy(chars, char_list.items);
    }

    let levels = try unsafe { alloc.alloc(u8, n) };
    errdefer { unsafe { alloc.free(levels); } }

    let classes = try unsafe { alloc.alloc(BidiClass, n) };
    defer { unsafe { alloc.free(classes); } }

    let i: usize = 0;
    while (i < n) : (i += 1) {
        classes[i] = classifyBidi(chars[i].cp);
    }

    // P2/P3: Paragraph base level
    let base_level: u8 = 0;
    switch (base_dir) {
        .Ltr => { base_level = 0; },
        .Rtl => { base_level = 1; },
        .Auto => {
            let k: usize = 0;
            while (k < n) : (k += 1) {
                if (classes[k] == .L) {
                    base_level = 0;
                    break;
                }
                if (classes[k] == .R || classes[k] == .AL) {
                    base_level = 1;
                    break;
                }
            }
        },
    }

    // W1: NSM takes previous class
    let prev_cls: BidiClass = if (base_level == 1) .R else .L;
    i = 0;
    while (i < n) : (i += 1) {
        if (classes[i] == .NSM) {
            classes[i] = prev_cls;
        } else {
            prev_cls = classes[i];
        }
    }

    // W2: EN following AL becomes AN
    let last_strong: BidiClass = if (base_level == 1) .R else .L;
    i = 0;
    while (i < n) : (i += 1) {
        if (isStrongDir(classes[i])) {
            last_strong = classes[i];
        } else if (classes[i] == .EN && last_strong == .AL) {
            classes[i] = .AN;
        }
    }

    // W3: AL -> R
    i = 0;
    while (i < n) : (i += 1) {
        if (classes[i] == .AL) {
            classes[i] = .R;
        }
    }

    // W4: Single ES between ENs -> EN; single CS between ENs/ANs -> EN/AN
    i = 1;
    while (i + 1 < n) : (i += 1) {
        if (classes[i] == .ES && classes[i - 1] == .EN && classes[i + 1] == .EN) {
            classes[i] = .EN;
        } else if (classes[i] == .CS) {
            if (classes[i - 1] == .EN && classes[i + 1] == .EN) {
                classes[i] = .EN;
            } else if (classes[i - 1] == .AN && classes[i + 1] == .AN) {
                classes[i] = .AN;
            }
        }
    }

    // W5/W6: ET adjacent to EN -> EN; remaining ES/ET/CS -> ON
    i = 0;
    while (i < n) : (i += 1) {
        if (classes[i] == .ET) {
            const left_en = i > 0 && classes[i - 1] == .EN;
            const right_en = (i + 1 < n) && classes[i + 1] == .EN;
            if (left_en || right_en) {
                classes[i] = .EN;
            } else {
                classes[i] = .ON;
            }
        } else if (classes[i] == .ES || classes[i] == .CS) {
            classes[i] = .ON;
        }
    }

    // W7: EN preceded by strong L -> L
    last_strong = if (base_level == 1) .R else .L;
    i = 0;
    while (i < n) : (i += 1) {
        if (classes[i] == .L || classes[i] == .R) {
            last_strong = classes[i];
        } else if (classes[i] == .EN && last_strong == .L) {
            classes[i] = .L;
        }
    }

    // N1/N2: Neutral resolution
    const embed_dir: BidiClass = if (base_level == 1) .R else .L;
    i = 0;
    while (i < n) {
        if (!isNeutralLike(classes[i])) {
            i += 1;
            continue;
        }
        let run_end = i + 1;
        while (run_end < n && isNeutralLike(classes[run_end])) : (run_end += 1) {}

        const before_dir: BidiClass = if (i == 0)
            embed_dir
        else if (classes[i - 1] == .L)
            .L
        else
            .R;

        const after_dir: BidiClass = if (run_end >= n)
            embed_dir
        else if (classes[run_end] == .L)
            .L
        else
            .R;

        const resolved: BidiClass = if (before_dir == after_dir) before_dir else embed_dir;
        let k = i;
        while (k < run_end) : (k += 1) {
            classes[k] = resolved;
        }
        i = run_end;
    }

    // I1/I2: Implicit levels
    i = 0;
    while (i < n) : (i += 1) {
        if ((base_level & 1) == 0) {
            // Even (LTR) base
            if (classes[i] == .R) {
                levels[i] = base_level + 1;
            } else if (classes[i] == .AN || classes[i] == .EN) {
                levels[i] = base_level + 2;
            } else {
                levels[i] = base_level;
            }
        } else {
            // Odd (RTL) base
            if (classes[i] == .L || classes[i] == .EN || classes[i] == .AN) {
                levels[i] = base_level + 1;
            } else {
                levels[i] = base_level;
            }
        }
    }

    return BidiParagraph{
        alloc: alloc,
        base_level: base_level,
        chars: chars,
        levels: levels,
    };
}

/// Applies UAX #9 Rule L2 visual reordering to a sequence of BiDi embedding levels.
/// Returns a newly allocated slice of logical indices in visual left-to-right order.
pub fn reorderVisualRuns(alloc: std.mem.Allocator, levels: []const u8): []usize! {
    const n = levels.len;
    let order = try unsafe { alloc.alloc(usize, n) };
    let i: usize = 0;
    let max_level: u8 = 0;
    let min_odd: u8 = 255;
    while (i < n) : (i += 1) {
        order[i] = i;
        const lv = levels[i];
        if (lv > max_level) max_level = lv;
        if ((lv & 1) == 1 && lv < min_odd) min_odd = lv;
    }

    if (min_odd == 255 || max_level == 0) {
        return order;
    }

    let cur_level: i32 = max_level as i32;
    const stop_level: i32 = min_odd as i32;
    while (cur_level >= stop_level) : (cur_level -= 1) {
        const target = cur_level as u8;
        let idx: usize = 0;
        while (idx < n) {
            if (levels[order[idx]] >= target) {
                let end = idx + 1;
                while (end < n && levels[order[end]] >= target) : (end += 1) {}
                // Reverse order[idx..end]
                let lo = idx;
                let hi = end - 1;
                while (lo < hi) {
                    const tmp = order[lo];
                    order[lo] = order[hi];
                    order[hi] = tmp;
                    lo += 1;
                    hi -= 1;
                }
                idx = end;
            } else {
                idx += 1;
            }
        }
    }
    return order;
}

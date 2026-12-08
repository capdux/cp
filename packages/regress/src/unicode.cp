// packages/regress/src/unicode.cp — UTF-8 codec, ECMAScript character classes, Unicode case folding & property queries
const std = @import("std");
import {
    Interval,
    FoldRange,
    EmojiSeq,
    MAX_CODEPOINT,
    intervalsContain,
    foldWithTable,
} from "./codepointset.cp";
import {
    foldsTable,
    toUppercaseTable,
    lookupUnicodeProperty,
} from "./unicodetables.cp";
import { BASIC_EMOJI } from "./utab_emoji_01.cp";
import { EMOJI_KEYCAP_SEQUENCE } from "./utab_emoji_02.cp";
import { RGI_EMOJI_FLAG_SEQUENCE } from "./utab_emoji_03.cp";
import { RGI_EMOJI_MODIFIER_SEQUENCE } from "./utab_emoji_04.cp";
import { RGI_EMOJI_TAG_SEQUENCE } from "./utab_emoji_05.cp";
import { RGI_EMOJI_ZWJ_SEQUENCE_P1 } from "./utab_emoji_06.cp";
import { RGI_EMOJI_ZWJ_SEQUENCE_P2 } from "./utab_emoji_07.cp";
import { RGI_EMOJI_P1 } from "./utab_emoji_08.cp";
import { RGI_EMOJI_P2 } from "./utab_emoji_09.cp";
import { RGI_EMOJI_P3 } from "./utab_emoji_10.cp";

/// Decoded UTF-8 code point and byte length.
pub struct DecodedChar {
    pub cp: u32,
    pub len: usize,
}

/// Decode one UTF-8 code point starting at `s[pos..]`.
/// Returns `null` if `pos >= s.len`. Invalid UTF-8 bytes fall back to single-byte code point.
pub fn decodeUtf8At(s: []const u8, pos: usize): DecodedChar? {
    if (pos >= s.len) return null;
    const b0: u32 = s[pos];
    if (b0 < 0x80) {
        return DecodedChar { cp: b0, len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 and pos + 1 < s.len) {
        const b1: u32 = s[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            return DecodedChar {
                cp: ((b0 & 0x1F) << 6) | (b1 & 0x3F),
                len: 2,
            };
        }
    }
    if ((b0 & 0xF0) == 0xE0 and pos + 2 < s.len) {
        const b1: u32 = s[pos + 1];
        const b2: u32 = s[pos + 2];
        if ((b1 & 0xC0) == 0x80 and (b2 & 0xC0) == 0x80) {
            return DecodedChar {
                cp: ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F),
                len: 3,
            };
        }
    }
    if ((b0 & 0xF8) == 0xF0 and pos + 3 < s.len) {
        const b1: u32 = s[pos + 1];
        const b2: u32 = s[pos + 2];
        const b3: u32 = s[pos + 3];
        if ((b1 & 0xC0) == 0x80 and (b2 & 0xC0) == 0x80 and (b3 & 0xC0) == 0x80) {
            return DecodedChar {
                cp: ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F),
                len: 4,
            };
        }
    }
    return DecodedChar { cp: b0, len: 1 };
}

/// Decode the UTF-8 code point immediately BEFORE `pos` (for lookbehind and `\b`).
pub fn decodeUtf8Prev(s: []const u8, pos: usize): DecodedChar? {
    if (pos == 0 or pos > s.len) return null;
    let start = pos - 1;
    let back: usize = 0;
    while (start > 0 and back < 3 and (s[start] & 0xC0) == 0x80) {
        start -= 1;
        back += 1;
    }
    const decChar = decodeUtf8At(s, start) orelse return null;
    if (start + decChar.len == pos) {
        return decChar;
    }
    return DecodedChar { cp: s[pos - 1], len: 1 };
}

/// Fold a code point for case-insensitive matching.
/// When `unicode` is true, uses full Unicode 16 Simple Case Folding (`FOLDS`).
/// When `unicode` is false, uses ECMAScript legacy uppercase canonicalization (`TO_UPPERCASE`).
pub fn foldCodePoint(cp: u32, unicode: bool): u32 {
    if (unicode) {
        return foldWithTable(foldsTable(), cp);
    }
    // ASCII fast path
    if (cp >= 'a' and cp <= 'z') return cp - 32;
    if (cp < 0x80) return cp;
    return foldWithTable(toUppercaseTable(), cp);
}

/// Case-insensitive comparison of two code points under `unicode` mode.
pub fn charsEqualICase(a: u32, b: u32, unicode: bool): bool {
    if (a == b) return true;
    return foldCodePoint(a, unicode) == foldCodePoint(b, unicode);
}

/// ECMAScript LineTerminator: `\n`, `\r`, U+2028 (LS), U+2029 (PS).
pub fn isLineTerminator(cp: u32): bool {
    return cp == '\n' or cp == '\r' or cp == 0x2028 or cp == 0x2029;
}

/// ECMAScript ASCII word character `\w`: `[A-Za-z0-9_]`.
pub fn isAsciiWordChar(cp: u32): bool {
    return (cp >= 'a' and cp <= 'z')
        or (cp >= 'A' and cp <= 'Z')
        or (cp >= '0' and cp <= '9')
        or cp == '_';
}

/// ECMAScript Unicode word character (`\w` under `ui` flags includes Kelvin sign U+212A and long s U+017F).
pub fn isWordChar(cp: u32, icase: bool, unicode: bool): bool {
    if (isAsciiWordChar(cp)) return true;
    if (icase and unicode) {
        return cp == 0x017F or cp == 0x212A;
    }
    return false;
}

/// ECMAScript `\d`: `[0-9]`.
pub fn isAsciiDigitCp(cp: u32): bool {
    return cp >= '0' and cp <= '9';
}

/// ECMAScript `\s` whitespace (ASCII whitespace + U+00A0, U+1680, U+2000..U+200A, U+2028, U+2029, U+202F, U+205F, U+3000, U+FEFF).
pub fn isWhitespaceCp(cp: u32): bool {
    if (cp <= 0x20) {
        return cp == ' ' or cp == '\t' or cp == '\n' or cp == 0x0B or cp == 0x0C or cp == '\r';
    }
    if (cp < 0xA0) return false;
    return cp == 0x00A0
        or cp == 0x1680
        or (cp >= 0x2000 and cp <= 0x200A)
        or cp == 0x2028
        or cp == 0x2029
        or cp == 0x202F
        or cp == 0x205F
        or cp == 0x3000
        or cp == 0xFEFF;
}

/// Check if `cp` matches the named Unicode property (e.g., `"Letter"`, `"Lu"`, `"Greek"`, `"Emoji"`).
pub fn codePointHasUnicodeProperty(cp: u32, propName: []const u8): bool? {
    const ranges = lookupUnicodeProperty(propName) orelse return null;
    return intervalsContain(ranges, cp);
}

/// Unicode string property enum (mirrors `regress::UnicodeStringProperty`).
pub enum UnicodeStringProperty {
    BasicEmoji,
    EmojiKeycapSequence,
    RGIEmojiFlagSequence,
    RGIEmojiModifierSequence,
    RGIEmojiTagSequence,
    RGIEmojiZWJSequence,
    RGIEmoji,

    pub static fn fromStr(s: []const u8): UnicodeStringProperty? {
        if (std.mem.eql(u8, s, "Basic_Emoji")) return .BasicEmoji;
        if (std.mem.eql(u8, s, "Emoji_Keycap_Sequence")) return .EmojiKeycapSequence;
        if (std.mem.eql(u8, s, "RGI_Emoji_Flag_Sequence")) return .RGIEmojiFlagSequence;
        if (std.mem.eql(u8, s, "RGI_Emoji_Modifier_Sequence")) return .RGIEmojiModifierSequence;
        if (std.mem.eql(u8, s, "RGI_Emoji_Tag_Sequence")) return .RGIEmojiTagSequence;
        if (std.mem.eql(u8, s, "RGI_Emoji_ZWJ_Sequence")) return .RGIEmojiZWJSequence;
        if (std.mem.eql(u8, s, "RGI_Emoji")) return .RGIEmoji;
        return null;
    }

    pub fn sequenceCount(): usize {
        return switch (_) {
            .BasicEmoji => BASIC_EMOJI.len,
            .EmojiKeycapSequence => EMOJI_KEYCAP_SEQUENCE.len,
            .RGIEmojiFlagSequence => RGI_EMOJI_FLAG_SEQUENCE.len,
            .RGIEmojiModifierSequence => RGI_EMOJI_MODIFIER_SEQUENCE.len,
            .RGIEmojiTagSequence => RGI_EMOJI_TAG_SEQUENCE.len,
            .RGIEmojiZWJSequence => RGI_EMOJI_ZWJ_SEQUENCE_P1.len + RGI_EMOJI_ZWJ_SEQUENCE_P2.len,
            .RGIEmoji => RGI_EMOJI_P1.len + RGI_EMOJI_P2.len + RGI_EMOJI_P3.len,
        };
    }
}

/// Check whether a code-point sequence matches any entry in a `UnicodeStringProperty`.
pub fn matchesUnicodeStringProperty(prop: UnicodeStringProperty, cps: []const u32): bool {
    return switch (prop) {
        .BasicEmoji => sliceHasEmojiSeq(BASIC_EMOJI[0..], cps),
        .EmojiKeycapSequence => sliceHasEmojiSeq(EMOJI_KEYCAP_SEQUENCE[0..], cps),
        .RGIEmojiFlagSequence => sliceHasEmojiSeq(RGI_EMOJI_FLAG_SEQUENCE[0..], cps),
        .RGIEmojiModifierSequence => sliceHasEmojiSeq(RGI_EMOJI_MODIFIER_SEQUENCE[0..], cps),
        .RGIEmojiTagSequence => sliceHasEmojiSeq(RGI_EMOJI_TAG_SEQUENCE[0..], cps),
        .RGIEmojiZWJSequence => sliceHasEmojiSeq(RGI_EMOJI_ZWJ_SEQUENCE_P1[0..], cps)
            or sliceHasEmojiSeq(RGI_EMOJI_ZWJ_SEQUENCE_P2[0..], cps),
        .RGIEmoji => sliceHasEmojiSeq(RGI_EMOJI_P1[0..], cps)
            or sliceHasEmojiSeq(RGI_EMOJI_P2[0..], cps)
            or sliceHasEmojiSeq(RGI_EMOJI_P3[0..], cps),
    };
}

fn sliceHasEmojiSeq(table: []const EmojiSeq, cps: []const u32): bool {
    let i: usize = 0;
    while (i < table.len) {
        const entry = table[i];
        if (@as(usize, @intCast(entry.len)) == cps.len) {
            let eq = true;
            let j: usize = 0;
            while (j < cps.len) {
                if (entry.cps[j] != cps[j]) {
                    eq = false;
                    break;
                }
                j += 1;
            }
            if (eq) return true;
        }
        i += 1;
    }
    return false;
}

// packages/chumsky/src/combinator_match.cp — O(1) 256-bit ByteSet, KeywordTrie, and Unicode char classes
// High-performance matching primitives for chumsky::primitive::one_of/none_of and chumsky::text::unicode.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit, isPrintable, toLowerByte } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { SimpleSpan } from "./span.cp";

/// 256-bit ASCII/byte lookup set for O(1) membership testing in `one_of`, `none_of`, and scanners.
pub struct ByteSet {
    words: [4]u64 = [0, 0, 0, 0],

    static fn empty(): ByteSet {
        return ByteSet{ words: [0, 0, 0, 0] };
    }

    static fn full(): ByteSet {
        return ByteSet{ words: [0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF] };
    }

    static fn fromBytes(bytes: []const u8): ByteSet {
        let s = ByteSet.empty();
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            s.insert(bytes[i]);
        }
        return s;
    }

    static fn fromRange(lo: u8, hi: u8): ByteSet {
        let s = ByteSet.empty();
        if (lo > hi) return s;
        let cur: u16 = u16(lo);
        const end_v: u16 = u16(hi);
        while (cur <= end_v) : (cur += 1) {
            s.insert(cur as u8);
        }
        return s;
    }

    static fn asciiDigits(): ByteSet {
        return ByteSet.fromRange('0', '9');
    }

    static fn asciiHexDigits(): ByteSet {
        let s = ByteSet.fromRange('0', '9');
        s.unionInPlace(ByteSet.fromRange('a', 'f'));
        s.unionInPlace(ByteSet.fromRange('A', 'F'));
        return s;
    }

    static fn asciiAlpha(): ByteSet {
        let s = ByteSet.fromRange('a', 'z');
        s.unionInPlace(ByteSet.fromRange('A', 'Z'));
        return s;
    }

    static fn asciiAlnum(): ByteSet {
        let s = ByteSet.asciiAlpha();
        s.unionInPlace(ByteSet.asciiDigits());
        return s;
    }

    static fn asciiIdentStart(): ByteSet {
        let s = ByteSet.asciiAlpha();
        s.insert('_');
        return s;
    }

    static fn asciiIdentContinue(): ByteSet {
        let s = ByteSet.asciiAlnum();
        s.insert('_');
        return s;
    }

    static fn asciiWhitespace(): ByteSet {
        return ByteSet.fromBytes(" \t\n\r\x0b\x0c");
    }

    static fn inlineWhitespace(): ByteSet {
        return ByteSet.fromBytes(" \t");
    }

    fn insert(*_, b: u8) {
        const idx = usize(b >> 6);
        const bit: u6 = (b & 63) as u6;
        _.words[idx] |= (u64(1) << bit);
    }

    fn remove(*_, b: u8) {
        const idx = usize(b >> 6);
        const bit: u6 = (b & 63) as u6;
        _.words[idx] &= ~(u64(1) << bit);
    }

    fn contains(b: u8): bool {
        const idx = usize(b >> 6);
        const bit: u6 = (b & 63) as u6;
        return (_.words[idx] & (u64(1) << bit)) != 0;
    }

    fn unionWith(other: ByteSet): ByteSet {
        return ByteSet{
            words: [
                _.words[0] | other.words[0],
                _.words[1] | other.words[1],
                _.words[2] | other.words[2],
                _.words[3] | other.words[3],
            ],
        };
    }

    fn unionInPlace(*_, other: ByteSet) {
        _.words[0] |= other.words[0];
        _.words[1] |= other.words[1];
        _.words[2] |= other.words[2];
        _.words[3] |= other.words[3];
    }

    fn intersectWith(other: ByteSet): ByteSet {
        return ByteSet{
            words: [
                _.words[0] & other.words[0],
                _.words[1] & other.words[1],
                _.words[2] & other.words[2],
                _.words[3] & other.words[3],
            ],
        };
    }

    fn invert(): ByteSet {
        return ByteSet{
            words: [
                ~_.words[0],
                ~_.words[1],
                ~_.words[2],
                ~_.words[3],
            ],
        };
    }

    fn count(): usize {
        return usize(@popCount(_.words[0])) +
            usize(@popCount(_.words[1])) +
            usize(@popCount(_.words[2])) +
            usize(@popCount(_.words[3]));
    }

    fn isEmpty(): bool {
        return (_.words[0] | _.words[1] | _.words[2] | _.words[3]) == 0;
    }

    /// Scan forward in `data` starting at `offset` while bytes belong to this `ByteSet`.
    fn scanWhile(data: []const u8, offset: usize): usize {
        let i = offset;
        while (i < data.len && _.contains(data[i])) : (i += 1) {}
        return i;
    }

    /// Scan forward in `data` starting at `offset` until a byte belonging to this `ByteSet` is found.
    fn scanUntil(data: []const u8, offset: usize): usize {
        let i = offset;
        while (i < data.len && !_.contains(data[i])) : (i += 1) {}
        return i;
    }

    fn eq(other: ByteSet): bool {
        return _.words[0] == other.words[0] &&
            _.words[1] == other.words[1] &&
            _.words[2] == other.words[2] &&
            _.words[3] == other.words[3];
    }
}

/// Result of a longest-prefix match in `KeywordTrie`.
pub struct TrieMatch {
    tag: u32,
    len: usize,
    word: string,

    static fn init(tag: u32, len: usize, word: string): TrieMatch {
        return TrieMatch{ tag: tag, len: len, word: word };
    }
}

/// Entry stored inside a `KeywordTrie`.
pub struct TrieEntry {
    word: string,
    tag: u32,
    case_insensitive: bool = false,
}

/// Multi-keyword longest-prefix matcher for fast lexer/combinator dispatch.
pub struct KeywordTrie {
    entries: std.ArrayListUnmanaged(TrieEntry) = .empty,

    static fn init(): KeywordTrie {
        return KeywordTrie{ entries: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    fn insert(*_, alloc: std.mem.Allocator, word: string, tag: u32)! {
        try _.entries.append(alloc, TrieEntry{
            word: word,
            tag: tag,
            case_insensitive: false,
        });
    }

    fn insertCaseInsensitive(*_, alloc: std.mem.Allocator, word: string, tag: u32)! {
        try _.entries.append(alloc, TrieEntry{
            word: word,
            tag: tag,
            case_insensitive: true,
        });
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    /// Find the longest matching keyword prefix at `data[offset..]`.
    fn matchPrefix(data: []const u8, offset: usize): TrieMatch? {
        if (offset >= data.len) return null;
        const rem = data[offset..];
        let best: TrieMatch? = null;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.word.len == 0 || e.word.len > rem.len) continue;
            if (best != null && e.word.len <= best.?.len) continue;
            let matched = true;
            let k: usize = 0;
            while (k < e.word.len) : (k += 1) {
                const a = if (e.case_insensitive) toLowerByte(rem[k]) else rem[k];
                const b = if (e.case_insensitive) toLowerByte(e.word[k]) else e.word[k];
                if (a != b) {
                    matched = false;
                    break;
                }
            }
            if (matched) {
                best = TrieMatch.init(e.tag, e.word.len, e.word);
            }
        }
        return best;
    }

    /// Match an exact keyword at `data[offset..]` ensuring the following byte is not an identifier char.
    fn matchKeyword(data: []const u8, offset: usize): TrieMatch? {
        const m_opt = _.matchPrefix(data, offset);
        if (m := m_opt) {
            const end_off = offset + m.len;
            if (end_off < data.len) {
                const next_b = data[end_off];
                if (isAlnum(next_b) || next_b == '_') {
                    return null;
                }
            }
            return m;
        }
        return null;
    }
}

/// Inclusive Unicode scalar range `[lo, hi]` for UAX #31 / character class tables.
pub struct UnicodeRange {
    lo: u32,
    hi: u32,

    static fn init(lo: u32, hi: u32): UnicodeRange {
        return UnicodeRange{ lo: lo, hi: hi };
    }

    fn contains(cp: u32): bool {
        return cp >= _.lo && cp <= _.hi;
    }
}

/// Unicode character category classification for `chumsky::text::unicode`.
pub enum UnicodeCategory {
    Letter,
    Digit,
    Whitespace,
    Punctuation,
    Symbol,
    Control,
    Other,
}

/// Classify a Unicode scalar value into a coarse `UnicodeCategory`.
pub fn classifyUnicode(cp: u32): UnicodeCategory {
    if (cp < 0x80) {
        const b = cp as u8;
        if (isAlpha(b)) return .Letter;
        if (isDigit(b)) return .Digit;
        if (isSpace(b)) return .Whitespace;
        if (b <= 0x1F || b == 0x7F) return .Control;
        if (b == '+' || b == '=' || b == '<' || b == '>' || b == '|' || b == '~' || b == '^' || b == '$' || b == '`') return .Symbol;
        return .Punctuation;
    }
    if (cp == 0x0085 || cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000) {
        return .Whitespace;
    }
    if ((cp >= 0x00C0 && cp <= 0x02FF) || (cp >= 0x0370 && cp <= 0x1FFF) || (cp >= 0x3040 && cp <= 0x9FFF) || (cp >= 0xAC00 && cp <= 0xD7AF)) {
        return .Letter;
    }
    if (cp >= 0x0660 && cp <= 0x0669) return .Digit;
    if (cp >= 0x2010 && cp <= 0x206F) return .Punctuation;
    if (cp >= 0x2190 && cp <= 0x2BFF) return .Symbol;
    if (cp >= 0x0080 && cp <= 0x009F) return .Control;
    return .Other;
}

/// Count UTF-8 scalar values in `text`.
pub fn countUtf8Codepoints(text: string): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const d = decodeCodepoint(text, i);
        i += if (d.valid && d.len > 0) d.len else 1;
        count += 1;
    }
    return count;
}

/// Find the byte offset of the `n`-th UTF-8 scalar value in `text`, or `null` if out of bounds.
pub fn nthCodepointOffset(text: string, n: usize): usize? {
    let count: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (count == n) return i;
        const d = decodeCodepoint(text, i);
        i += if (d.valid && d.len > 0) d.len else 1;
        count += 1;
    }
    if (count == n) return text.len;
    return null;
}

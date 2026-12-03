// Source: crates.io/heck (https://github.com/withoutboats/heck)
/// **heck** is a zero-allocation case conversion library (1:1 port of Rust `heck` v0.5.0).
///
/// This library exists to provide case conversion between common cases like
/// `UpperCamelCase` and `snake_case`. It is Unicode-aware, internally consistent,
/// and accelerated with comptime 256-entry ASCII class/case lookup tables and
/// 16-lane `@Vector(16, u8)` SIMD case folding.
///
/// ## Definition of a word boundary
///
/// Word boundaries are defined by non-alphanumeric characters, as well as within
/// alphanumeric runs in the following manner:
///
/// 1. If an uppercase character is followed by lowercase letters, a word boundary
///    is considered to be just prior to that uppercase character.
/// 2. If multiple uppercase characters are consecutive, they are considered to be
///    within a single word, except that the last will be part of the next word if
///    it is followed by lowercase characters (see rule 1).
///
/// That is, `"HelloWorld"` is segmented `Hello|World` whereas `"XMLHttpRequest"`
/// is segmented `XML|Http|Request`.
///
/// Characters not within words (such as spaces, punctuation, and underscores) are
/// not included in the output string except as they are part of the target case.
/// Multiple adjacent word boundaries are folded into one, and leading or trailing
/// word boundary indicators are dropped.
///
/// ### Cases contained in this library:
///
/// 1. `UpperCamelCase` (alias `PascalCase`)
/// 2. `lowerCamelCase`
/// 3. `snake_case` (alias `snek_case`)
/// 4. `kebab-case`
/// 5. `SHOUTY_SNAKE_CASE` (alias `SHOUTY_SNEK_CASE`)
/// 6. `Title Case`
/// 7. `SHOUTY-KEBAB-CASE`
/// 8. `Train-Case`

/// Compile-time feature flag mirroring Cargo's `unicode` feature (`#[cfg(feature = "unicode")]`).
pub const FEATURE_UNICODE: bool = true;

type HckVec16 = @Vector(16, u8);

// ---------------------------------------------------------------------------
// Core Algorithm Types (`WordMode`, `CaseStyle`, `FmtBuffer`)
// ---------------------------------------------------------------------------

/// Tracks the current mode of the word-boundary transformation algorithm as it
/// scans the input string (mirrors `heck::WordMode`).
///
/// The mode is a tri-state tracking the case of the last cased character of the
/// current word:
/// - `Boundary`: no lowercase or uppercase character seen since the previous boundary.
/// - `Lowercase`: the previous cased character in the current word is lowercase.
/// - `Uppercase`: the previous cased character in the current word is uppercase.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum WordMode {
    /// There have been no lowercase or uppercase characters in the current word.
    Boundary,
    /// The previous cased character in the current word is lowercase.
    Lowercase,
    /// The previous cased character in the current word is uppercase.
    Uppercase,
}

/// Identifies one of the 8 canonical case styles supported by `heck` v0.5.0.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum CaseStyle {
    /// `UpperCamelCase` (`PascalCase`).
    UpperCamel,
    /// `lowerCamelCase` (`camelCase`).
    LowerCamel,
    /// `snake_case` (`snek_case`).
    Snake,
    /// `SHOUTY_SNAKE_CASE` (`SHOUTY_SNEK_CASE`).
    ShoutySnake,
    /// `kebab-case`.
    Kebab,
    /// `SHOUTY-KEBAB-CASE`.
    ShoutyKebab,
    /// `Title Case`.
    Title,
    /// `Train-Case`.
    Train,
}

/// Zero-allocation byte buffer formatter mirroring `core::fmt::Formatter` for
/// `heck`'s `As*` display wrappers and word transformation pipeline.
@[Copy, Clone, Debug]
pub struct FmtBuffer {
    /// Destination byte slice receiving formatted UTF-8 output.
    pub buf: []u8,
    /// Current write cursor within `buf`.
    pub pos: usize,

    /// Creates a new `FmtBuffer` writing into `out` starting at offset 0.
    pub static fn new(out: []u8): FmtBuffer {
        return FmtBuffer{ buf: out, pos: 0 };
    }

    /// Returns the number of bytes written so far.
    pub fn written(): usize {
        return _.pos;
    }

    /// Returns the number of remaining writable bytes in the buffer.
    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) {
            return 0;
        }
        return _.buf.len - _.pos;
    }

    /// Returns `true` if no further bytes can be written.
    pub fn isFull(): bool {
        return _.pos >= _.buf.len;
    }

    /// Appends a single byte if capacity remains; returns `true` on success.
    pub fn writeByte(*_, b: u8): bool {
        if (_.pos >= _.buf.len) {
            return false;
        }
        _.buf[_.pos] = b;
        _.pos += 1;
        return true;
    }

    /// Appends a UTF-8 string slice, truncating cleanly if capacity is exhausted.
    pub fn writeStr(*_, s: string): usize {
        let count: usize = 0;
        while (count < s.len && _.pos < _.buf.len) {
            _.buf[_.pos] = s[count];
            _.pos += 1;
            count += 1;
        }
        return count;
    }

    /// Encodes and appends a single Unicode scalar value as UTF-8.
    pub fn writeCodepoint(*_, cp: u32): usize {
        const n = hckEncodeUtf8(cp, _.buf, _.pos);
        _.pos += n;
        return n;
    }

    /// Returns the written prefix slice.
    pub fn asSlice(): []const u8 {
        return _.buf[0.._.pos];
    }
}

// ---------------------------------------------------------------------------
// Private UTF-8 & Case Helpers (prefixed with hck)
// ---------------------------------------------------------------------------

@[Copy, Clone, PartialEq, Eq, Debug]
struct HckRune {
    cp: u32,
    len: usize,
}

const HCK_CLS_SEP: u8 = 0;
const HCK_CLS_LOWER: u8 = 1;
const HCK_CLS_UPPER: u8 = 2;
const HCK_CLS_DIGIT: u8 = 3;

const HCK_STYLE_LOWER: u8 = 0;
const HCK_STYLE_UPPER: u8 = 1;
const HCK_STYLE_CAPITALIZE: u8 = 2;
const HCK_STYLE_LOWER_CAMEL: u8 = 3;

fn hckBuildAsciiClsLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let tbl: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        let cls = HCK_CLS_SEP;
        if (i >= 0x41 && i <= 0x5A) {
            cls = HCK_CLS_UPPER;
        } else if (i >= 0x61 && i <= 0x7A) {
            cls = HCK_CLS_LOWER;
        } else if (i >= 0x30 && i <= 0x39) {
            cls = HCK_CLS_DIGIT;
        }
        tbl[i] = cls;
        i += 1;
    }
    return tbl;
}

fn hckBuildLowerLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let tbl: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        tbl[i] = if (i >= 0x41 && i <= 0x5A) { (i + 32) as u8 } else { i as u8 };
        i += 1;
    }
    return tbl;
}

fn hckBuildUpperLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let tbl: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        tbl[i] = if (i >= 0x61 && i <= 0x7A) { (i - 32) as u8 } else { i as u8 };
        i += 1;
    }
    return tbl;
}

const HCK_ASCII_CLS_LUT: [256]u8 = hckBuildAsciiClsLut();
const HCK_LOWER_LUT: [256]u8 = hckBuildLowerLut();
const HCK_UPPER_LUT: [256]u8 = hckBuildUpperLut();

fn hckDecodeUtf8(src: string, offset: usize): HckRune {
    if (offset >= src.len) {
        return HckRune{ cp: 0, len: 0 };
    }
    const b0 = src[offset];
    if (b0 < (0x80 as u8)) {
        return HckRune{ cp: b0 as u32, len: 1 };
    }
    if ((b0 & (0xE0 as u8)) == (0xC0 as u8) && offset + 1 < src.len) {
        const b1 = src[offset + 1];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp: u32 = (((b0 & (0x1F as u8)) as u32) << (6 as u5))
                | ((b1 & (0x3F as u8)) as u32);
            if (cp >= (0x80 as u32)) {
                return HckRune{ cp: cp, len: 2 };
            }
        }
    }
    if ((b0 & (0xF0 as u8)) == (0xE0 as u8) && offset + 2 < src.len) {
        const b1 = src[offset + 1];
        const b2 = src[offset + 2];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8) && (b2 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp: u32 = (((b0 & (0x0F as u8)) as u32) << (12 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b2 & (0x3F as u8)) as u32);
            if (cp >= (0x800 as u32) && !(cp >= (0xD800 as u32) && cp <= (0xDFFF as u32))) {
                return HckRune{ cp: cp, len: 3 };
            }
        }
    }
    if ((b0 & (0xF8 as u8)) == (0xF0 as u8) && offset + 3 < src.len) {
        const b1 = src[offset + 1];
        const b2 = src[offset + 2];
        const b3 = src[offset + 3];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)
            && (b2 & (0xC0 as u8)) == (0x80 as u8)
            && (b3 & (0xC0 as u8)) == (0x80 as u8))
        {
            const cp: u32 = (((b0 & (0x07 as u8)) as u32) << (18 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (12 as u5))
                | (((b2 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b3 & (0x3F as u8)) as u32);
            if (cp >= (0x10000 as u32) && cp <= (0x10FFFF as u32)) {
                return HckRune{ cp: cp, len: 4 };
            }
        }
    }
    return HckRune{ cp: 0xFFFD as u32, len: 1 };
}

@cfg(FEATURE_UNICODE)
fn hckClassifyUnicode(cp: u32): u8 {
    // Latin-1 Supplement uppercase/lowercase letters
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) { return HCK_CLS_UPPER; }
    if ((cp >= 0x00DF && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FF)) { return HCK_CLS_LOWER; }
    // Greek & Cyrillic basic letters
    if ((cp >= 0x0391 && cp <= 0x03AB) || (cp >= 0x0410 && cp <= 0x042F)) { return HCK_CLS_UPPER; }
    if ((cp >= 0x03B1 && cp <= 0x03CB) || (cp >= 0x0430 && cp <= 0x044F)) { return HCK_CLS_LOWER; }
    // Arabic letters, Latin Extended, CJK / Hangul / Hiragana / Katakana, ligatures
    if ((cp >= 0x0100 && cp <= 0x024F)
        || (cp >= 0x0620 && cp <= 0x06FF)
        || (cp >= 0x3040 && cp <= 0x30FF)
        || (cp >= 0x3400 && cp <= 0x9FFF)
        || (cp >= 0xAC00 && cp <= 0xD7A3)
        || (cp >= 0xFB00 && cp <= 0xFB06))
    {
        return HCK_CLS_LOWER;
    }
    return HCK_CLS_SEP;
}

@cfg(not(FEATURE_UNICODE))
fn hckClassifyUnicode(cp: u32): u8 {
    * = cp;
    return HCK_CLS_SEP;
}

fn hckClassify(cp: u32): u8 {
    if (cp < 0x80) {
        return HCK_ASCII_CLS_LUT[cp as usize];
    }
    return hckClassifyUnicode(cp);
}

fn hckToLowerCp(cp: u32): u32 {
    if (cp < 0x80) { return HCK_LOWER_LUT[cp as usize] as u32; }
    if ((cp >= 0x00C0 && cp <= 0x00D6) || (cp >= 0x00D8 && cp <= 0x00DE)) { return cp + 32; }
    if (cp >= 0x0391 && cp <= 0x03AB) { return cp + 32; }
    if (cp >= 0x0410 && cp <= 0x042F) { return cp + 32; }
    return cp;
}

fn hckToUpperCp(cp: u32): u32 {
    if (cp < 0x80) { return HCK_UPPER_LUT[cp as usize] as u32; }
    if ((cp >= 0x00E0 && cp <= 0x00F6) || (cp >= 0x00F8 && cp <= 0x00FE)) { return cp - 32; }
    if (cp >= 0x03B1 && cp <= 0x03CB) { return cp - 32; }
    if (cp >= 0x0430 && cp <= 0x044F) { return cp - 32; }
    return cp;
}

fn hckEncodeUtf8(cp: u32, out: []u8, pos: usize): usize {
    if (cp < 0x80) {
        if (pos + 1 > out.len) { return 0; }
        out[pos] = cp as u8;
        return 1;
    }
    if (cp < 0x800) {
        if (pos + 2 > out.len) { return 0; }
        out[pos] = (0xC0 as u8) | ((cp >> (6 as u5)) as u8);
        out[pos + 1] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
        return 2;
    }
    if (cp < 0x10000) {
        if (pos + 3 > out.len) { return 0; }
        out[pos] = (0xE0 as u8) | ((cp >> (12 as u5)) as u8);
        out[pos + 1] = (0x80 as u8) | (((cp >> (6 as u5)) & (0x3F as u32)) as u8);
        out[pos + 2] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
        return 3;
    }
    if (pos + 4 > out.len) { return 0; }
    out[pos] = (0xF0 as u8) | ((cp >> (18 as u5)) as u8);
    out[pos + 1] = (0x80 as u8) | (((cp >> (12 as u5)) & (0x3F as u32)) as u8);
    out[pos + 2] = (0x80 as u8) | (((cp >> (6 as u5)) & (0x3F as u32)) as u8);
    out[pos + 3] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
    return 4;
}

fn hckEmitWord(src: string, start: usize, end: usize, out: []u8, wpos: usize, word_idx: usize, sep: u8, style: u8): usize {
    let w: usize = wpos;
    if (word_idx > 0 && sep != (0 as u8)) {
        if (w >= out.len) {
            return w;
        }
        out[w] = sep;
        w += 1;
    }

    let cur: usize = start;
    let is_first_char: bool = true;
    const upper_all = style == HCK_STYLE_UPPER;
    const cap_first = style == HCK_STYLE_CAPITALIZE || (style == HCK_STYLE_LOWER_CAMEL && word_idx > 0);

    // 16-lane SIMD ASCII case-folding fast path
    const v_A: HckVec16 = @splat(65 as u8);
    const v_Z: HckVec16 = @splat(90 as u8);
    const v_a: HckVec16 = @splat(97 as u8);
    const v_z: HckVec16 = @splat(122 as u8);
    const v_32: HckVec16 = @splat(32 as u8);
    const v_0: HckVec16 = @splat(0 as u8);
    const v_1: HckVec16 = @splat(1 as u8);

    while (cur + 16 <= end && w + 16 <= out.len) {
        const v: HckVec16 = src[cur .. cur + 16][0..16].*;
        if (@reduce(.Max, v) >= (128 as u8)) {
            break;
        }
        let folded: HckVec16 = v;
        if (upper_all) {
            const is_lo = (@select(u8, v >= v_a, v_1, v_0) & @select(u8, v <= v_z, v_1, v_0)) == v_1;
            folded = v - @select(u8, is_lo, v_32, v_0);
        } else {
            const is_up = (@select(u8, v >= v_A, v_1, v_0) & @select(u8, v <= v_Z, v_1, v_0)) == v_1;
            folded = v + @select(u8, is_up, v_32, v_0);
        }
        const arr: [16]u8 = folded;
        @memcpy(out[w .. w + 16], arr[0..16]);
        if (is_first_char && cap_first) {
            out[w] = HCK_UPPER_LUT[src[cur] as usize];
        }
        is_first_char = false;
        w += 16;
        cur += 16;
    }

    while (cur < end) {
        const b0 = src[cur];
        if (b0 < (0x80 as u8)) {
            if (w >= out.len) {
                return w;
            }
            if (upper_all || (is_first_char && cap_first)) {
                out[w] = HCK_UPPER_LUT[b0 as usize];
            } else {
                out[w] = HCK_LOWER_LUT[b0 as usize];
            }
            w += 1;
            is_first_char = false;
            cur += 1;
            continue;
        }

        const r = hckDecodeUtf8(src, cur);
        if (r.len == 0) {
            break;
        }
        let mapped: u32 = r.cp;
        if (upper_all || (is_first_char && cap_first)) {
            mapped = hckToUpperCp(r.cp);
        } else if (r.cp == (0x03A3 as u32) && cur + r.len >= end) {
            // Greek capital sigma 'Σ' at end of word maps to final sigma 'ς' (U+03C2),
            // matching `heck::lowercase` in Rust `heck-0.5.0/src/lib.rs`.
            mapped = 0x03C2 as u32;
        } else {
            mapped = hckToLowerCp(r.cp);
        }

        const written: usize = hckEncodeUtf8(mapped, out, w);
        if (written == 0) {
            return w;
        }
        w += written;
        is_first_char = false;
        cur += r.len;
    }
    return w;
}

fn hckConvert(src: string, out: []u8, sep: u8, style: u8): usize {
    if (src.len == 0 || out.len == 0) {
        return 0;
    }

    let pos: usize = 0;
    let w: usize = 0;
    let word_idx: usize = 0;

    while (pos < src.len) {
        // Skip leading/inter-word separators
        const r0 = hckDecodeUtf8(src, pos);
        if (r0.len == 0) {
            break;
        }
        const c0: u8 = hckClassify(r0.cp);
        if (c0 == HCK_CLS_SEP) {
            pos += r0.len;
            continue;
        }

        // Segment one heck word starting at `pos`
        const word_start: usize = pos;
        let cur: usize = pos + r0.len;
        let prev_cls: u8 = c0;
        let prev_pos: usize = pos;
        let upper_run: usize = if (c0 == HCK_CLS_UPPER) { 1 as usize } else { 0 as usize };

        while (cur < src.len) {
            const rn = hckDecodeUtf8(src, cur);
            if (rn.len == 0) {
                break;
            }
            const cn: u8 = hckClassify(rn.cp);
            if (cn == HCK_CLS_SEP) {
                break;
            }

            // Boundary 1: lowercase or digit followed by uppercase (e.g., fooBar, foo2Bar)
            if (cn == HCK_CLS_UPPER && (prev_cls == HCK_CLS_LOWER || prev_cls == HCK_CLS_DIGIT)) {
                break;
            }

            // Boundary 2: acronym followed by capitalized word (e.g., XMLHttp -> XML + Http)
            if (cn == HCK_CLS_LOWER && prev_cls == HCK_CLS_UPPER && upper_run >= 2) {
                cur = prev_pos;
                break;
            }

            if (cn == HCK_CLS_UPPER) {
                upper_run += 1;
            } else {
                upper_run = 0;
            }
            prev_pos = cur;
            prev_cls = cn;
            cur += rn.len;
        }

        w = hckEmitWord(src, word_start, cur, out, w, word_idx, sep, style);
        word_idx += 1;
        pos = cur;
    }

    return w;
}

// ---------------------------------------------------------------------------
// Core Word Transformation Helpers (mirroring `heck/src/lib.rs`)
// ---------------------------------------------------------------------------

/// Writes `word` in lowercase into `f`, mapping word-final Greek `'Σ'` (U+03A3)
/// to final sigma `'ς'` (U+03C2) (mirrors `heck::lowercase`).
pub fn lowercaseWord(word: string, f: *FmtBuffer): usize {
    const before = f.pos;
    f.pos = hckEmitWord(word, 0, word.len, f.buf, f.pos, 0, 0 as u8, HCK_STYLE_LOWER);
    return f.pos - before;
}

/// Writes `word` in uppercase into `f` (mirrors `heck::uppercase`).
pub fn uppercaseWord(word: string, f: *FmtBuffer): usize {
    const before = f.pos;
    f.pos = hckEmitWord(word, 0, word.len, f.buf, f.pos, 0, 0 as u8, HCK_STYLE_UPPER);
    return f.pos - before;
}

/// Writes `word` with its first Unicode scalar value uppercased and remaining
/// characters lowercased into `f` (mirrors `heck::capitalize`).
pub fn capitalizeWord(word: string, f: *FmtBuffer): usize {
    const before = f.pos;
    f.pos = hckEmitWord(word, 0, word.len, f.buf, f.pos, 0, 0 as u8, HCK_STYLE_CAPITALIZE);
    return f.pos - before;
}

/// Classifies the `WordMode` transition for a single Unicode scalar value
/// (mirrors the mode-tracking state machine in `heck::transform`).
pub fn nextWordMode(cp: u32, current: WordMode): WordMode {
    const cls = hckClassify(cp);
    if (cls == HCK_CLS_LOWER) {
        return WordMode.Lowercase;
    }
    if (cls == HCK_CLS_UPPER) {
        return WordMode.Uppercase;
    }
    return current;
}

/// Converts `src` into `out` according to the specified `CaseStyle`.
pub fn toCaseStyle(src: string, style: CaseStyle, out: []u8): usize {
    return match (style) {
        CaseStyle.UpperCamel => hckConvert(src, out, 0 as u8, HCK_STYLE_CAPITALIZE),
        CaseStyle.LowerCamel => hckConvert(src, out, 0 as u8, HCK_STYLE_LOWER_CAMEL),
        CaseStyle.Snake => hckConvert(src, out, '_' as u8, HCK_STYLE_LOWER),
        CaseStyle.ShoutySnake => hckConvert(src, out, '_' as u8, HCK_STYLE_UPPER),
        CaseStyle.Kebab => hckConvert(src, out, '-' as u8, HCK_STYLE_LOWER),
        CaseStyle.ShoutyKebab => hckConvert(src, out, '-' as u8, HCK_STYLE_UPPER),
        CaseStyle.Title => hckConvert(src, out, ' ' as u8, HCK_STYLE_CAPITALIZE),
        CaseStyle.Train => hckConvert(src, out, '-' as u8, HCK_STYLE_CAPITALIZE),
    };
}

// ---------------------------------------------------------------------------
// Public Case Conversion API (8 heck v0.5 Styles + 3 Aliases, Zero-Heap)
// ---------------------------------------------------------------------------

/// Converts `src` to `UpperCamelCase` (`PascalCase`).
pub fn toUpperCamelCase(src: string, out: []u8): usize {
    return hckConvert(src, out, 0 as u8, HCK_STYLE_CAPITALIZE);
}

/// Converts `src` to `PascalCase` (alias for `toUpperCamelCase`).
pub fn toPascalCase(src: string, out: []u8): usize {
    return hckConvert(src, out, 0 as u8, HCK_STYLE_CAPITALIZE);
}

/// Converts `src` to `lowerCamelCase` (`camelCase`).
pub fn toLowerCamelCase(src: string, out: []u8): usize {
    return hckConvert(src, out, 0 as u8, HCK_STYLE_LOWER_CAMEL);
}

/// Converts `src` to `snake_case`.
pub fn toSnakeCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '_' as u8, HCK_STYLE_LOWER);
}

/// Converts `src` to `snek_case` (alias for `toSnakeCase`).
pub fn toSnekCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '_' as u8, HCK_STYLE_LOWER);
}

/// Converts `src` to `SHOUTY_SNAKE_CASE`.
pub fn toShoutySnakeCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '_' as u8, HCK_STYLE_UPPER);
}

/// Converts `src` to `SHOUTY_SNEK_CASE` (alias for `toShoutySnakeCase`).
pub fn toShoutySnekCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '_' as u8, HCK_STYLE_UPPER);
}

/// Converts `src` to `kebab-case`.
pub fn toKebabCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '-' as u8, HCK_STYLE_LOWER);
}

/// Converts `src` to `SHOUTY-KEBAB-CASE`.
pub fn toShoutyKebabCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '-' as u8, HCK_STYLE_UPPER);
}

/// Converts `src` to `Title Case`.
pub fn toTitleCase(src: string, out: []u8): usize {
    return hckConvert(src, out, ' ' as u8, HCK_STYLE_CAPITALIZE);
}

/// Converts `src` to `Train-Case`.
pub fn toTrainCase(src: string, out: []u8): usize {
    return hckConvert(src, out, '-' as u8, HCK_STYLE_CAPITALIZE);
}

// ---------------------------------------------------------------------------
// Formatting & Case-Conversion Traits (All 11 Rust `heck` v0.5 Traits + `Display`)
// ---------------------------------------------------------------------------

/// Format trait for writing a case-converted view into a byte buffer
/// (mirrors `core::fmt::Display` implemented by `As*` wrappers in `heck`).
pub trait Display {
    /// Writes the formatted representation into `out` and returns bytes written.
    fn fmt(out: []u8): usize;
}

/// This trait defines a lower camel case conversion (`heck::ToLowerCamelCase`).
///
/// In `lowerCamelCase`, word boundaries are indicated by capital letters,
/// excepting the first word.
pub trait ToLowerCamelCase {
    /// Convert this value to `lowerCamelCase` into `out`, returning bytes written.
    fn to_lower_camel_case(out: []u8): usize;
}

/// This trait defines an upper camel case conversion (`heck::ToUpperCamelCase`).
///
/// In `UpperCamelCase`, word boundaries are indicated by capital letters,
/// including the first word.
pub trait ToUpperCamelCase {
    /// Convert this value to `UpperCamelCase` into `out`, returning bytes written.
    fn to_upper_camel_case(out: []u8): usize;
}

/// `ToPascalCase` is an alias for `ToUpperCamelCase` (`heck::ToPascalCase`).
pub trait ToPascalCase {
    /// Convert this value to `PascalCase` into `out`, returning bytes written.
    fn to_pascal_case(out: []u8): usize;
}

/// This trait defines a kebab case conversion (`heck::ToKebabCase`).
///
/// In `kebab-case`, word boundaries are indicated by hyphens.
pub trait ToKebabCase {
    /// Convert this value to `kebab-case` into `out`, returning bytes written.
    fn to_kebab_case(out: []u8): usize;
}

/// This trait defines a shouty kebab case conversion (`heck::ToShoutyKebabCase`).
///
/// In `SHOUTY-KEBAB-CASE`, word boundaries are indicated by hyphens and all
/// words are in uppercase.
pub trait ToShoutyKebabCase {
    /// Convert this value to `SHOUTY-KEBAB-CASE` into `out`, returning bytes written.
    fn to_shouty_kebab_case(out: []u8): usize;
}

/// This trait defines a snake case conversion (`heck::ToSnakeCase`).
///
/// In `snake_case`, word boundaries are indicated by underscores.
pub trait ToSnakeCase {
    /// Convert this value to `snake_case` into `out`, returning bytes written.
    fn to_snake_case(out: []u8): usize;
}

/// Oh heck, `ToSnekCase` is an alias for `ToSnakeCase` (`heck::ToSnekCase`).
pub trait ToSnekCase {
    /// Convert this value to `snek_case` into `out`, returning bytes written.
    fn to_snek_case(out: []u8): usize;
}

/// This trait defines a shouty snake case conversion (`heck::ToShoutySnakeCase`).
///
/// In `SHOUTY_SNAKE_CASE`, word boundaries are indicated by underscores and all
/// words are in uppercase.
pub trait ToShoutySnakeCase {
    /// Convert this value to `SHOUTY_SNAKE_CASE` into `out`, returning bytes written.
    fn to_shouty_snake_case(out: []u8): usize;
}

/// Oh heck, `ToShoutySnekCase` is an alias for `ToShoutySnakeCase` (`heck::ToShoutySnekCase`).
pub trait ToShoutySnekCase {
    /// CONVERT THIS VALUE TO `SHOUTY_SNEK_CASE` INTO `out`, RETURNING BYTES WRITTEN.
    fn TO_SHOUTY_SNEK_CASE(out: []u8): usize;
}

/// This trait defines a title case conversion (`heck::ToTitleCase`).
///
/// In `Title Case`, word boundaries are indicated by spaces, and every word is
/// capitalized.
pub trait ToTitleCase {
    /// Convert this value to `Title Case` into `out`, returning bytes written.
    fn to_title_case(out: []u8): usize;
}

/// This trait defines a train case conversion (`heck::ToTrainCase`).
///
/// In `Train-Case`, word boundaries are indicated by hyphens and words start
/// with capital letters.
pub trait ToTrainCase {
    /// Convert this value to `Train-Case` into `out`, returning bytes written.
    fn to_train_case(out: []u8): usize;
}

// ---------------------------------------------------------------------------
// `HeckStr`: Zero-Cost String View Implementing All 11 `To*Case` Traits
// ---------------------------------------------------------------------------

/// Zero-cost borrowed string wrapper implementing all 11 `heck` case-conversion
/// traits (mirrors `impl To*Case for str` in Rust `heck` v0.5.0).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HeckStr {
    /// Underlying UTF-8 string slice.
    pub inner: string,

    /// Wraps a `string` slice in a `HeckStr`.
    pub static fn new(s: string): HeckStr {
        return HeckStr{ inner: s };
    }

    /// Returns the wrapped `string` slice.
    pub fn asStr(): string {
        return _.inner;
    }

    /// Returns the byte length of the wrapped string.
    pub fn len(): usize {
        return _.inner.len;
    }

    /// Returns `true` if the wrapped string is empty.
    pub fn isEmpty(): bool {
        return _.inner.len == 0;
    }
}

impl ToLowerCamelCase for HeckStr {
    pub fn to_lower_camel_case(out: []u8): usize {
        return hckConvert(_.inner, out, 0 as u8, HCK_STYLE_LOWER_CAMEL);
    }
}

impl ToUpperCamelCase for HeckStr {
    pub fn to_upper_camel_case(out: []u8): usize {
        return hckConvert(_.inner, out, 0 as u8, HCK_STYLE_CAPITALIZE);
    }
}

impl ToPascalCase for HeckStr {
    pub fn to_pascal_case(out: []u8): usize {
        return hckConvert(_.inner, out, 0 as u8, HCK_STYLE_CAPITALIZE);
    }
}

impl ToKebabCase for HeckStr {
    pub fn to_kebab_case(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_LOWER);
    }
}

impl ToShoutyKebabCase for HeckStr {
    pub fn to_shouty_kebab_case(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_UPPER);
    }
}

impl ToSnakeCase for HeckStr {
    pub fn to_snake_case(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_LOWER);
    }
}

impl ToSnekCase for HeckStr {
    pub fn to_snek_case(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_LOWER);
    }
}

impl ToShoutySnakeCase for HeckStr {
    pub fn to_shouty_snake_case(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_UPPER);
    }
}

impl ToShoutySnekCase for HeckStr {
    pub fn TO_SHOUTY_SNEK_CASE(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_UPPER);
    }
}

impl ToTitleCase for HeckStr {
    pub fn to_title_case(out: []u8): usize {
        return hckConvert(_.inner, out, ' ' as u8, HCK_STYLE_CAPITALIZE);
    }
}

impl ToTrainCase for HeckStr {
    pub fn to_train_case(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_CAPITALIZE);
    }
}

// ---------------------------------------------------------------------------
// `As*` Zero-Allocation Display Wrapper Structs (All 8 + 3 Type Aliases)
// ---------------------------------------------------------------------------

/// This wrapper performs a `kebab-case` conversion in `Display`
/// (mirrors `heck::AsKebabCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsKebabCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `kebab-case` formatting.
    pub static fn new(s: string): AsKebabCase {
        return AsKebabCase{ inner: s };
    }
}

impl Display for AsKebabCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_LOWER);
    }
}

/// This wrapper performs a `lowerCamelCase` conversion in `Display`
/// (mirrors `heck::AsLowerCamelCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsLowerCamelCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `lowerCamelCase` formatting.
    pub static fn new(s: string): AsLowerCamelCase {
        return AsLowerCamelCase{ inner: s };
    }
}

impl Display for AsLowerCamelCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, 0 as u8, HCK_STYLE_LOWER_CAMEL);
    }
}

/// This wrapper performs an `UpperCamelCase` conversion in `Display`
/// (mirrors `heck::AsUpperCamelCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsUpperCamelCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `UpperCamelCase` formatting.
    pub static fn new(s: string): AsUpperCamelCase {
        return AsUpperCamelCase{ inner: s };
    }
}

impl Display for AsUpperCamelCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, 0 as u8, HCK_STYLE_CAPITALIZE);
    }
}

/// Type alias for `AsUpperCamelCase` (mirrors `pub use AsUpperCamelCase as AsPascalCase`).
pub type AsPascalCase = AsUpperCamelCase;

/// This wrapper performs a `SHOUTY-KEBAB-CASE` conversion in `Display`
/// (mirrors `heck::AsShoutyKebabCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsShoutyKebabCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `SHOUTY-KEBAB-CASE` formatting.
    pub static fn new(s: string): AsShoutyKebabCase {
        return AsShoutyKebabCase{ inner: s };
    }
}

impl Display for AsShoutyKebabCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_UPPER);
    }
}

/// This wrapper performs a `snake_case` conversion in `Display`
/// (mirrors `heck::AsSnakeCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsSnakeCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `snake_case` formatting.
    pub static fn new(s: string): AsSnakeCase {
        return AsSnakeCase{ inner: s };
    }
}

impl Display for AsSnakeCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_LOWER);
    }
}

/// Type alias for `AsSnakeCase` (mirrors `pub use AsSnakeCase as AsSnekCase`).
pub type AsSnekCase = AsSnakeCase;

/// This wrapper performs a `SHOUTY_SNAKE_CASE` conversion in `Display`
/// (mirrors `heck::AsShoutySnakeCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsShoutySnakeCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `SHOUTY_SNAKE_CASE` formatting.
    pub static fn new(s: string): AsShoutySnakeCase {
        return AsShoutySnakeCase{ inner: s };
    }
}

impl Display for AsShoutySnakeCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, '_' as u8, HCK_STYLE_UPPER);
    }
}

/// Type alias for `AsShoutySnakeCase` (mirrors `pub use AsShoutySnakeCase as AsShoutySnekCase`).
pub type AsShoutySnekCase = AsShoutySnakeCase;

/// This wrapper performs a `Title Case` conversion in `Display`
/// (mirrors `heck::AsTitleCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsTitleCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `Title Case` formatting.
    pub static fn new(s: string): AsTitleCase {
        return AsTitleCase{ inner: s };
    }
}

impl Display for AsTitleCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, ' ' as u8, HCK_STYLE_CAPITALIZE);
    }
}

/// This wrapper performs a `Train-Case` conversion in `Display`
/// (mirrors `heck::AsTrainCase`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsTrainCase {
    /// Underlying source string slice.
    pub inner: string,

    /// Wraps `s` for lazy `Train-Case` formatting.
    pub static fn new(s: string): AsTrainCase {
        return AsTrainCase{ inner: s };
    }
}

impl Display for AsTrainCase {
    pub fn fmt(out: []u8): usize {
        return hckConvert(_.inner, out, '-' as u8, HCK_STYLE_CAPITALIZE);
    }
}

// ---------------------------------------------------------------------------
// Migrated Rust `macro_rules! t!` Verification Helpers (All 8 Case Modules)
// ---------------------------------------------------------------------------

fn hckSliceEq(a: []const u8, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/kebab.rs`).
/// Verifies that converting `input` to `kebab-case` equals `expected`.
pub fn assertKebabCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toKebabCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/lower_camel.rs`).
/// Verifies that converting `input` to `lowerCamelCase` equals `expected`.
pub fn assertLowerCamelCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toLowerCamelCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/upper_camel.rs`).
/// Verifies that converting `input` to `UpperCamelCase` equals `expected`.
pub fn assertUpperCamelCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toUpperCamelCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/snake.rs`).
/// Verifies that converting `input` to `snake_case` equals `expected`.
pub fn assertSnakeCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toSnakeCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/shouty_kebab.rs`).
/// Verifies that converting `input` to `SHOUTY-KEBAB-CASE` equals `expected`.
pub fn assertShoutyKebabCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toShoutyKebabCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/shouty_snake.rs`).
/// Verifies that converting `input` to `SHOUTY_SNAKE_CASE` equals `expected`.
pub fn assertShoutySnakeCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toShoutySnakeCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/title.rs`).
/// Verifies that converting `input` to `Title Case` equals `expected`.
pub fn assertTitleCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toTitleCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Ported from Rust macro_rules! t! (`heck-0.5.0/src/train.rs`).
/// Verifies that converting `input` to `Train-Case` equals `expected`.
pub fn assertTrainCase(input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toTrainCase(input, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

/// Unicode-gated case conversion assertion helper (mirrors `#[cfg(feature = "unicode")]`
/// in `heck-0.5.0/src/train.rs`).
@cfg(FEATURE_UNICODE)
pub fn assertUnicodeCaseConversion(style: CaseStyle, input: string, expected: string): bool {
    let buf: [256]u8 = undefined;
    const n = toCaseStyle(input, style, buf[0..256]);
    return hckSliceEq(buf[0..n], expected);
}

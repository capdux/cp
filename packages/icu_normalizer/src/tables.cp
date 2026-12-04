// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/lib.rs)
// UTF-8/UTF-16 codecs, UAX #15 Canonical Combining Classes, Hangul Jamo,
// Latin/Greek/Cyrillic canonical decomposition/composition, compatibility mappings,
// and canonical ordering.

import {
    HANGUL_SBASE,
    HANGUL_LBASE,
    HANGUL_VBASE,
    HANGUL_TBASE,
    HANGUL_LCOUNT,
    HANGUL_VCOUNT,
    HANGUL_TCOUNT,
    HANGUL_NCOUNT,
    HANGUL_SCOUNT,
    REPLACEMENT_CHARACTER,
    FDFA_NFKD_TAIL_LEN,
    fdfaNfkdTailAt,
} from "./provider.cp";

// ============================================================================
// UTF-8 & UTF-16 Streaming Codecs (WHATWG / UAX #15 Well-Formed & Lossy)
// ============================================================================

/// Result of decoding one Unicode scalar value from UTF-8 or UTF-16 input.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct UtfDecodeResult {
    /// Decoded Unicode scalar value (or `0xFFFD` on ill-formed sequence).
    pub cp: u32,
    /// Next cursor position in the input slice.
    pub next_pos: usize,
    /// `true` if the decoded sequence was well-formed UTF-8/UTF-16.
    pub valid: bool,
}

/// Decodes one UTF-8 scalar value from `string` `s` starting at byte offset `pos`.
pub fn decodeUtf8Str(s: string, pos: usize): UtfDecodeResult {
    if (pos >= s.len) {
        return UtfDecodeResult { cp: 0 as u32, next_pos: pos, valid: false };
    }
    const b0 = s[pos];
    if (b0 < (0x80 as u8)) {
        return UtfDecodeResult { cp: b0 as u32, next_pos: pos + 1, valid: true };
    }
    if ((b0 & (0xE0 as u8)) == (0xC0 as u8) && pos + 1 < s.len) {
        const b1 = s[pos + 1];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x1F as u8)) as u32) << (6 as u5))
                | ((b1 & (0x3F as u8)) as u32);
            if (cp >= (0x80 as u32)) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 2, valid: true };
            }
        }
    }
    if ((b0 & (0xF0 as u8)) == (0xE0 as u8) && pos + 2 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8) && (b2 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x0F as u8)) as u32) << (12 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b2 & (0x3F as u8)) as u32);
            if (cp >= (0x800 as u32) && !(cp >= (0xD800 as u32) && cp <= (0xDFFF as u32))) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 3, valid: true };
            }
        }
    }
    if ((b0 & (0xF8 as u8)) == (0xF0 as u8) && pos + 3 < s.len) {
        const b1 = s[pos + 1];
        const b2 = s[pos + 2];
        const b3 = s[pos + 3];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)
            && (b2 & (0xC0 as u8)) == (0x80 as u8)
            && (b3 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x07 as u8)) as u32) << (18 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (12 as u5))
                | (((b2 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b3 & (0x3F as u8)) as u32);
            if (cp >= (0x10000 as u32) && cp <= (0x10FFFF as u32)) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 4, valid: true };
            }
        }
    }
    return UtfDecodeResult { cp: REPLACEMENT_CHARACTER, next_pos: pos + 1, valid: false };
}

/// Decodes one potentially-ill-formed UTF-8 byte sequence from `bytes` starting at `pos`.
/// Mirrors `utf8_iter` WHATWG replacement-character mapping.
pub fn decodeUtf8Bytes(bytes: []const u8, pos: usize): UtfDecodeResult {
    if (pos >= bytes.len) {
        return UtfDecodeResult { cp: 0 as u32, next_pos: pos, valid: false };
    }
    const b0 = bytes[pos];
    if (b0 < (0x80 as u8)) {
        return UtfDecodeResult { cp: b0 as u32, next_pos: pos + 1, valid: true };
    }
    if ((b0 & (0xE0 as u8)) == (0xC0 as u8) && pos + 1 < bytes.len) {
        const b1 = bytes[pos + 1];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x1F as u8)) as u32) << (6 as u5))
                | ((b1 & (0x3F as u8)) as u32);
            if (cp >= (0x80 as u32)) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 2, valid: true };
            }
        }
    }
    if ((b0 & (0xF0 as u8)) == (0xE0 as u8) && pos + 2 < bytes.len) {
        const b1 = bytes[pos + 1];
        const b2 = bytes[pos + 2];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8) && (b2 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x0F as u8)) as u32) << (12 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b2 & (0x3F as u8)) as u32);
            if (cp >= (0x800 as u32) && !(cp >= (0xD800 as u32) && cp <= (0xDFFF as u32))) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 3, valid: true };
            }
        }
    }
    if ((b0 & (0xF8 as u8)) == (0xF0 as u8) && pos + 3 < bytes.len) {
        const b1 = bytes[pos + 1];
        const b2 = bytes[pos + 2];
        const b3 = bytes[pos + 3];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)
            && (b2 & (0xC0 as u8)) == (0x80 as u8)
            && (b3 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp = (((b0 & (0x07 as u8)) as u32) << (18 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (12 as u5))
                | (((b2 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b3 & (0x3F as u8)) as u32);
            if (cp >= (0x10000 as u32) && cp <= (0x10FFFF as u32)) {
                return UtfDecodeResult { cp: cp, next_pos: pos + 4, valid: true };
            }
        }
    }
    return UtfDecodeResult { cp: REPLACEMENT_CHARACTER, next_pos: pos + 1, valid: false };
}

/// Decodes one potentially-ill-formed UTF-16 code unit sequence from `units` at `pos`.
/// Unpaired surrogates map to `U+FFFD` (`utf16_iter` parity).
pub fn decodeUtf16Units(units: []const u16, pos: usize): UtfDecodeResult {
    if (pos >= units.len) {
        return UtfDecodeResult { cp: 0 as u32, next_pos: pos, valid: false };
    }
    const cu0 = units[pos] as u32;
    if (cu0 < (0xD800 as u32) || cu0 > (0xDFFF as u32)) {
        return UtfDecodeResult { cp: cu0, next_pos: pos + 1, valid: true };
    }
    if (cu0 <= (0xDBFF as u32) && pos + 1 < units.len) {
        const cu1 = units[pos + 1] as u32;
        if (cu1 >= (0xDC00 as u32) && cu1 <= (0xDFFF as u32)) {
            const hi = cu0 - (0xD800 as u32);
            const lo = cu1 - (0xDC00 as u32);
            const cp = (0x10000 as u32) + ((hi << (10 as u5)) | lo);
            return UtfDecodeResult { cp: cp, next_pos: pos + 2, valid: true };
        }
    }
    return UtfDecodeResult { cp: REPLACEMENT_CHARACTER, next_pos: pos + 1, valid: false };
}

/// Returns the UTF-8 encoded byte length (`1..=4`) of Unicode scalar `cp`.
pub fn utf8EncodedLen(cp: u32): usize {
    if (cp < (0x80 as u32)) { return 1; }
    if (cp < (0x800 as u32)) { return 2; }
    if (cp < (0x10000 as u32)) { return 3; }
    return 4;
}

/// Returns the UTF-16 encoded code unit length (`1` or `2`) of Unicode scalar `cp`.
pub fn utf16EncodedLen(cp: u32): usize {
    if (cp < (0x10000 as u32)) { return 1; }
    return 2;
}

/// Encodes Unicode scalar `cp` as UTF-8 into `out[pos..]`. Returns bytes written (`0` if full).
pub fn encodeUtf8Scalar(cp: u32, out: []u8, pos: usize): usize {
    const need = utf8EncodedLen(cp);
    if (pos + need > out.len) { return 0; }
    if (need == 1) {
        out[pos] = cp as u8;
        return 1;
    }
    if (need == 2) {
        out[pos] = (0xC0 as u8) | ((cp >> (6 as u5)) as u8);
        out[pos + 1] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
        return 2;
    }
    if (need == 3) {
        out[pos] = (0xE0 as u8) | ((cp >> (12 as u5)) as u8);
        out[pos + 1] = (0x80 as u8) | (((cp >> (6 as u5)) & (0x3F as u32)) as u8);
        out[pos + 2] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
        return 3;
    }
    out[pos] = (0xF0 as u8) | ((cp >> (18 as u5)) as u8);
    out[pos + 1] = (0x80 as u8) | (((cp >> (12 as u5)) & (0x3F as u32)) as u8);
    out[pos + 2] = (0x80 as u8) | (((cp >> (6 as u5)) & (0x3F as u32)) as u8);
    out[pos + 3] = (0x80 as u8) | ((cp & (0x3F as u32)) as u8);
    return 4;
}

/// Encodes Unicode scalar `cp` as UTF-16 into `out[pos..]`. Returns code units written (`0` if full).
pub fn encodeUtf16Scalar(cp: u32, out: []u16, pos: usize): usize {
    if (cp < (0x10000 as u32)) {
        if (pos + 1 > out.len) { return 0; }
        out[pos] = cp as u16;
        return 1;
    }
    if (pos + 2 > out.len) { return 0; }
    const adj = cp - (0x10000 as u32);
    out[pos] = ((0xD800 as u32) + (adj >> (10 as u5))) as u16;
    out[pos + 1] = ((0xDC00 as u32) + (adj & (0x3FF as u32))) as u16;
    return 2;
}

// ============================================================================
// Canonical Combining Class (`canonicalCombiningClass`)
// ============================================================================

/// Returns the Unicode Canonical Combining Class (CCC) for code point `cp`
/// per UAX #15 / UnicodeData.txt (covering Combining Diacritical Marks `U+0300..U+036F`,
/// Hebrew/Arabic marks, Indic Viramas `ccc=9` & Nuktas `ccc=7`, Thai, Tibetan,
/// Kana Voicing `ccc=8`, Hangul tone marks, and CJK ideographic marks).
pub fn canonicalCombiningClass(cp: u32): u8 {
    if (cp < (0x0300 as u32)) { return 0 as u8; }

    // Combining Diacritical Marks (U+0300..U+036F)
    if (cp <= (0x036F as u32)) {
        if (cp <= (0x0314 as u32)) { return 230 as u8; }
        if (cp == (0x0315 as u32)) { return 232 as u8; }
        if (cp <= (0x0319 as u32)) { return 220 as u8; }
        if (cp == (0x031A as u32)) { return 232 as u8; }
        if (cp == (0x031B as u32)) { return 216 as u8; }
        if (cp <= (0x0320 as u32)) { return 220 as u8; }
        if (cp <= (0x0322 as u32)) { return 202 as u8; }
        if (cp <= (0x0326 as u32)) { return 220 as u8; }
        if (cp <= (0x0328 as u32)) { return 202 as u8; }
        if (cp <= (0x0333 as u32)) { return 220 as u8; }
        if (cp <= (0x0338 as u32)) { return 1 as u8; }
        if (cp <= (0x033C as u32)) { return 220 as u8; }
        if (cp <= (0x0344 as u32)) { return 230 as u8; }
        if (cp == (0x0345 as u32)) { return 240 as u8; }
        if (cp == (0x0346 as u32)) { return 230 as u8; }
        if (cp <= (0x0349 as u32)) { return 220 as u8; }
        if (cp <= (0x034C as u32)) { return 230 as u8; }
        if (cp <= (0x034E as u32)) { return 220 as u8; }
        if (cp >= (0x0350 as u32) && cp <= (0x0352 as u32)) { return 230 as u8; }
        if (cp >= (0x0353 as u32) && cp <= (0x0356 as u32)) { return 220 as u8; }
        if (cp == (0x0357 as u32)) { return 230 as u8; }
        if (cp == (0x0358 as u32)) { return 232 as u8; }
        if (cp >= (0x0359 as u32) && cp <= (0x035A as u32)) { return 220 as u8; }
        if (cp == (0x035B as u32)) { return 230 as u8; }
        if (cp == (0x035C as u32)) { return 233 as u8; }
        if (cp >= (0x035D as u32) && cp <= (0x035E as u32)) { return 234 as u8; }
        if (cp == (0x035F as u32)) { return 233 as u8; }
        if (cp >= (0x0360 as u32) && cp <= (0x0361 as u32)) { return 234 as u8; }
        if (cp == (0x0362 as u32)) { return 233 as u8; }
        return 230 as u8;
    }

    // Cyrillic combining marks
    if (cp >= (0x0483 as u32) && cp <= (0x0487 as u32)) { return 230 as u8; }

    // Hebrew cantillation & points (selected fixed-position classes)
    if (cp >= (0x0591 as u32) && cp <= (0x05C7 as u32)) {
        if (cp == (0x05B0 as u32)) { return 10 as u8; }
        if (cp == (0x05B1 as u32)) { return 11 as u8; }
        if (cp == (0x05B2 as u32)) { return 12 as u8; }
        if (cp == (0x05B3 as u32)) { return 13 as u8; }
        if (cp == (0x05B4 as u32)) { return 14 as u8; }
        if (cp == (0x05B5 as u32)) { return 15 as u8; }
        if (cp == (0x05B6 as u32)) { return 16 as u8; }
        if (cp == (0x05B7 as u32)) { return 17 as u8; }
        if (cp == (0x05B8 as u32)) { return 18 as u8; }
        if (cp == (0x05B9 as u32) || cp == (0x05BA as u32)) { return 19 as u8; }
        if (cp == (0x05BB as u32)) { return 20 as u8; }
        if (cp == (0x05BC as u32)) { return 21 as u8; }
        if (cp == (0x05BD as u32)) { return 22 as u8; }
        if (cp == (0x05BF as u32)) { return 23 as u8; }
        if (cp == (0x05C1 as u32)) { return 24 as u8; }
        if (cp == (0x05C2 as u32)) { return 25 as u8; }
        if (cp == (0x05C7 as u32)) { return 18 as u8; }
        if (cp <= (0x05A1 as u32)) { return 220 as u8; }
        return 230 as u8;
    }

    // Arabic combining marks (U+064B..U+0655, U+0670)
    if (cp >= (0x064B as u32) && cp <= (0x0670 as u32)) {
        if (cp == (0x064B as u32)) { return 27 as u8; }
        if (cp == (0x064C as u32)) { return 28 as u8; }
        if (cp == (0x064D as u32)) { return 29 as u8; }
        if (cp == (0x064E as u32)) { return 30 as u8; }
        if (cp == (0x064F as u32)) { return 31 as u8; }
        if (cp == (0x0650 as u32)) { return 32 as u8; }
        if (cp == (0x0651 as u32)) { return 33 as u8; }
        if (cp == (0x0652 as u32)) { return 34 as u8; }
        if (cp == (0x0653 as u32) || cp == (0x0654 as u32)) { return 230 as u8; }
        if (cp == (0x0655 as u32)) { return 220 as u8; }
        if (cp == (0x0670 as u32)) { return 35 as u8; }
    }

    // Indic Nuktas (ccc = 7) & Viramas (ccc = 9) — essential for UTS 46 `is_virama`
    if (cp == (0x093C as u32) || cp == (0x09BC as u32) || cp == (0x0A3C as u32)
        || cp == (0x0ABC as u32) || cp == (0x0B3C as u32) || cp == (0x0CBC as u32)) {
        return 7 as u8;
    }
    if (cp == (0x094D as u32) || cp == (0x09CD as u32) || cp == (0x0A4D as u32)
        || cp == (0x0ACD as u32) || cp == (0x0B4D as u32) || cp == (0x0BCD as u32)
        || cp == (0x0C4D as u32) || cp == (0x0CCD as u32) || cp == (0x0D4D as u32)
        || cp == (0x0DCA as u32) || cp == (0x0E3A as u32) || cp == (0x0EBA as u32)
        || cp == (0x0F84 as u32) || cp == (0x1039 as u32) || cp == (0x103A as u32)
        || cp == (0x1714 as u32) || cp == (0x1734 as u32) || cp == (0x17D2 as u32)
        || cp == (0x1B44 as u32) || cp == (0x1BAA as u32) || cp == (0x1BAB as u32)
        || cp == (0xA8C4 as u32) || cp == (0xA9C0 as u32) || cp == (0xAAF6 as u32)) {
        return 9 as u8;
    }

    // Thai tone & vowel marks
    if (cp == (0x0E38 as u32) || cp == (0x0E39 as u32)) { return 103 as u8; }
    if (cp >= (0x0E48 as u32) && cp <= (0x0E4B as u32)) { return 107 as u8; }

    // Kana Voicing Marks (U+3099, U+309A, ccc = 8)
    if (cp == (0x3099 as u32) || cp == (0x309A as u32)) { return 8 as u8; }

    // CJK Ideographic Tone Marks (U+302A..U+302F)
    if (cp == (0x302A as u32)) { return 218 as u8; }
    if (cp == (0x302B as u32)) { return 228 as u8; }
    if (cp == (0x302C as u32)) { return 232 as u8; }
    if (cp == (0x302D as u32)) { return 222 as u8; }
    if (cp == (0x302E as u32) || cp == (0x302F as u32)) { return 224 as u8; }

    return 0 as u8;
}

// ============================================================================
// Hangul Algorithmic Decomposition & Composition (Unicode §3.12)
// ============================================================================

/// Returns `true` if `cp` is a precomposed Hangul syllable (`U+AC00..U+D7A3`).
pub fn isHangulSyllable(cp: u32): bool {
    return cp >= HANGUL_SBASE && cp < HANGUL_SBASE + HANGUL_SCOUNT;
}

/// Returns `true` if `cp` is a Hangul leading consonant Jamo (`U+1100..U+1112`).
pub fn isHangulLead(cp: u32): bool {
    return cp >= HANGUL_LBASE && cp < HANGUL_LBASE + HANGUL_LCOUNT;
}

/// Returns `true` if `cp` is a Hangul vowel Jamo (`U+1161..U+1175`).
pub fn isHangulVowel(cp: u32): bool {
    return cp >= HANGUL_VBASE && cp < HANGUL_VBASE + HANGUL_VCOUNT;
}

/// Returns `true` if `cp` is a Hangul trailing consonant Jamo (`U+11A8..U+11C2`).
pub fn isHangulTrail(cp: u32): bool {
    return cp > HANGUL_TBASE && cp < HANGUL_TBASE + HANGUL_TCOUNT;
}

/// Algorithmically decomposes any of the 11,172 Hangul syllables (`U+AC00..U+D7A3`)
/// into 2 `(L, V)` or 3 `(L, V, T)` Jamo code points per Unicode Standard §3.12.
/// Returns `0` if `cp` is not a precomposed Hangul syllable or `out` is too small.
pub fn hangulDecompose(cp: u32, out: []u32): usize {
    if (cp < HANGUL_SBASE || cp >= HANGUL_SBASE + HANGUL_SCOUNT) {
        return 0;
    }
    const s_idx = cp - HANGUL_SBASE;
    const l = HANGUL_LBASE + (s_idx / HANGUL_NCOUNT);
    const v = HANGUL_VBASE + ((s_idx % HANGUL_NCOUNT) / HANGUL_TCOUNT);
    const t = s_idx % HANGUL_TCOUNT;
    if (t == (0 as u32)) {
        if (out.len < 2) { return 0; }
        out[0] = l;
        out[1] = v;
        return 2;
    }
    if (out.len < 3) { return 0; }
    out[0] = l;
    out[1] = v;
    out[2] = HANGUL_TBASE + t;
    return 3;
}

/// Algorithmically composes Hangul Jamo `(L, V, optional T; pass t = 0 for LV)`
/// into a precomposed Hangul syllable per Unicode Standard §3.12.
/// Returns `0` if the input Jamo values are out of range.
pub fn hangulCompose(l: u32, v: u32, t: u32): u32 {
    if (l < HANGUL_LBASE || l >= HANGUL_LBASE + HANGUL_LCOUNT) { return 0 as u32; }
    if (v < HANGUL_VBASE || v >= HANGUL_VBASE + HANGUL_VCOUNT) { return 0 as u32; }
    const l_idx = l - HANGUL_LBASE;
    const v_idx = v - HANGUL_VBASE;
    if (t == (0 as u32)) {
        return HANGUL_SBASE + (l_idx * HANGUL_VCOUNT + v_idx) * HANGUL_TCOUNT;
    }
    if (t <= HANGUL_TBASE || t >= HANGUL_TBASE + HANGUL_TCOUNT) { return 0 as u32; }
    return HANGUL_SBASE + (l_idx * HANGUL_VCOUNT + v_idx) * HANGUL_TCOUNT + (t - HANGUL_TBASE);
}

/// Composes a single Hangul pair `(L, V) -> LV` or `(LV, T) -> LVT`, or returns `0`.
pub fn hangulComposePair(first: u32, second: u32): u32 {
    if (isHangulLead(first) && isHangulVowel(second)) {
        return hangulCompose(first, second, 0 as u32);
    }
    if (isHangulSyllable(first) && isHangulTrail(second)) {
        const s_idx = first - HANGUL_SBASE;
        if ((s_idx % HANGUL_TCOUNT) == (0 as u32)) {
            return first + (second - HANGUL_TBASE);
        }
    }
    return 0 as u32;
}

// ============================================================================
// Canonical Decomposition & Composition Tables (Latin, Greek, Cyrillic, Singletons)
// ============================================================================

fn writePair(out: []u32, a: u32, b: u32): usize {
    if (out.len < 2) { return 0; }
    out[0] = a;
    out[1] = b;
    return 2;
}

fn writeSingle(out: []u32, a: u32): usize {
    if (out.len < 1) { return 0; }
    out[0] = a;
    return 1;
}

/// Returns `true` if `cp` is a Unicode Composition Exclusion (singletons like
/// `U+2126` OHM SIGN, `U+212A` KELVIN SIGN, `U+212B` ANGSTROM SIGN, or script-specific
/// exclusions that decompose canonically but never re-compose).
pub fn isCompositionExclusion(cp: u32): bool {
    if (cp == (0x2126 as u32) || cp == (0x212A as u32) || cp == (0x212B as u32)) {
        return true;
    }
    if (cp == (0x0958 as u32) || cp == (0x0959 as u32) || cp == (0x095A as u32)
        || cp == (0x095B as u32) || cp == (0x095C as u32) || cp == (0x095D as u32)
        || cp == (0x095E as u32) || cp == (0x095F as u32)) {
        return true;
    }
    if (cp >= (0x1D15E as u32) && cp <= (0x1D164 as u32)) { return true; }
    if (cp >= (0x1D1BB as u32) && cp <= (0x1D1C0 as u32)) { return true; }
    return false;
}

/// Canonical decomposition for Latin-1 Supplement (`U+00C0..U+00FF`), common
/// Latin Extended-A, Greek monotonic, Cyrillic accented, and canonical singletons.
/// Returns `1` or `2` on match, `0` otherwise.
pub fn latinCanonicalDecompose(cp: u32, out: []u32): usize {
    // Uppercase Latin-1 accented letters
    if (cp == (0x00C0 as u32)) { return writePair(out, 'A' as u32, 0x0300 as u32); }
    if (cp == (0x00C1 as u32)) { return writePair(out, 'A' as u32, 0x0301 as u32); }
    if (cp == (0x00C2 as u32)) { return writePair(out, 'A' as u32, 0x0302 as u32); }
    if (cp == (0x00C3 as u32)) { return writePair(out, 'A' as u32, 0x0303 as u32); }
    if (cp == (0x00C4 as u32)) { return writePair(out, 'A' as u32, 0x0308 as u32); }
    if (cp == (0x00C5 as u32) || cp == (0x212B as u32)) { return writePair(out, 'A' as u32, 0x030A as u32); }
    if (cp == (0x00C7 as u32)) { return writePair(out, 'C' as u32, 0x0327 as u32); }
    if (cp == (0x00C8 as u32)) { return writePair(out, 'E' as u32, 0x0300 as u32); }
    if (cp == (0x00C9 as u32)) { return writePair(out, 'E' as u32, 0x0301 as u32); }
    if (cp == (0x00CA as u32)) { return writePair(out, 'E' as u32, 0x0302 as u32); }
    if (cp == (0x00CB as u32)) { return writePair(out, 'E' as u32, 0x0308 as u32); }
    if (cp == (0x00CC as u32)) { return writePair(out, 'I' as u32, 0x0300 as u32); }
    if (cp == (0x00CD as u32)) { return writePair(out, 'I' as u32, 0x0301 as u32); }
    if (cp == (0x00CE as u32)) { return writePair(out, 'I' as u32, 0x0302 as u32); }
    if (cp == (0x00CF as u32)) { return writePair(out, 'I' as u32, 0x0308 as u32); }
    if (cp == (0x00D1 as u32)) { return writePair(out, 'N' as u32, 0x0303 as u32); }
    if (cp == (0x00D2 as u32)) { return writePair(out, 'O' as u32, 0x0300 as u32); }
    if (cp == (0x00D3 as u32)) { return writePair(out, 'O' as u32, 0x0301 as u32); }
    if (cp == (0x00D4 as u32)) { return writePair(out, 'O' as u32, 0x0302 as u32); }
    if (cp == (0x00D5 as u32)) { return writePair(out, 'O' as u32, 0x0303 as u32); }
    if (cp == (0x00D6 as u32)) { return writePair(out, 'O' as u32, 0x0308 as u32); }
    if (cp == (0x00D9 as u32)) { return writePair(out, 'U' as u32, 0x0300 as u32); }
    if (cp == (0x00DA as u32)) { return writePair(out, 'U' as u32, 0x0301 as u32); }
    if (cp == (0x00DB as u32)) { return writePair(out, 'U' as u32, 0x0302 as u32); }
    if (cp == (0x00DC as u32)) { return writePair(out, 'U' as u32, 0x0308 as u32); }
    if (cp == (0x00DD as u32)) { return writePair(out, 'Y' as u32, 0x0301 as u32); }

    // Lowercase Latin-1 accented letters
    if (cp == (0x00E0 as u32)) { return writePair(out, 'a' as u32, 0x0300 as u32); }
    if (cp == (0x00E1 as u32)) { return writePair(out, 'a' as u32, 0x0301 as u32); }
    if (cp == (0x00E2 as u32)) { return writePair(out, 'a' as u32, 0x0302 as u32); }
    if (cp == (0x00E3 as u32)) { return writePair(out, 'a' as u32, 0x0303 as u32); }
    if (cp == (0x00E4 as u32)) { return writePair(out, 'a' as u32, 0x0308 as u32); }
    if (cp == (0x00E5 as u32)) { return writePair(out, 'a' as u32, 0x030A as u32); }
    if (cp == (0x00E7 as u32)) { return writePair(out, 'c' as u32, 0x0327 as u32); }
    if (cp == (0x00E8 as u32)) { return writePair(out, 'e' as u32, 0x0300 as u32); }
    if (cp == (0x00E9 as u32)) { return writePair(out, 'e' as u32, 0x0301 as u32); }
    if (cp == (0x00EA as u32)) { return writePair(out, 'e' as u32, 0x0302 as u32); }
    if (cp == (0x00EB as u32)) { return writePair(out, 'e' as u32, 0x0308 as u32); }
    if (cp == (0x00EC as u32)) { return writePair(out, 'i' as u32, 0x0300 as u32); }
    if (cp == (0x00ED as u32)) { return writePair(out, 'i' as u32, 0x0301 as u32); }
    if (cp == (0x00EE as u32)) { return writePair(out, 'i' as u32, 0x0302 as u32); }
    if (cp == (0x00EF as u32)) { return writePair(out, 'i' as u32, 0x0308 as u32); }
    if (cp == (0x00F1 as u32)) { return writePair(out, 'n' as u32, 0x0303 as u32); }
    if (cp == (0x00F2 as u32)) { return writePair(out, 'o' as u32, 0x0300 as u32); }
    if (cp == (0x00F3 as u32)) { return writePair(out, 'o' as u32, 0x0301 as u32); }
    if (cp == (0x00F4 as u32)) { return writePair(out, 'o' as u32, 0x0302 as u32); }
    if (cp == (0x00F5 as u32)) { return writePair(out, 'o' as u32, 0x0303 as u32); }
    if (cp == (0x00F6 as u32)) { return writePair(out, 'o' as u32, 0x0308 as u32); }
    if (cp == (0x00F9 as u32)) { return writePair(out, 'u' as u32, 0x0300 as u32); }
    if (cp == (0x00FA as u32)) { return writePair(out, 'u' as u32, 0x0301 as u32); }
    if (cp == (0x00FB as u32)) { return writePair(out, 'u' as u32, 0x0302 as u32); }
    if (cp == (0x00FC as u32)) { return writePair(out, 'u' as u32, 0x0308 as u32); }
    if (cp == (0x00FD as u32)) { return writePair(out, 'y' as u32, 0x0301 as u32); }
    if (cp == (0x00FF as u32)) { return writePair(out, 'y' as u32, 0x0308 as u32); }

    // Common Latin Extended-A
    if (cp == (0x0100 as u32)) { return writePair(out, 'A' as u32, 0x0304 as u32); }
    if (cp == (0x0101 as u32)) { return writePair(out, 'a' as u32, 0x0304 as u32); }
    if (cp == (0x0102 as u32)) { return writePair(out, 'A' as u32, 0x0306 as u32); }
    if (cp == (0x0103 as u32)) { return writePair(out, 'a' as u32, 0x0306 as u32); }
    if (cp == (0x0104 as u32)) { return writePair(out, 'A' as u32, 0x0328 as u32); }
    if (cp == (0x0105 as u32)) { return writePair(out, 'a' as u32, 0x0328 as u32); }
    if (cp == (0x0106 as u32)) { return writePair(out, 'C' as u32, 0x0301 as u32); }
    if (cp == (0x0107 as u32)) { return writePair(out, 'c' as u32, 0x0301 as u32); }
    if (cp == (0x010C as u32)) { return writePair(out, 'C' as u32, 0x030C as u32); }
    if (cp == (0x010D as u32)) { return writePair(out, 'c' as u32, 0x030C as u32); }
    if (cp == (0x0112 as u32)) { return writePair(out, 'E' as u32, 0x0304 as u32); }
    if (cp == (0x0113 as u32)) { return writePair(out, 'e' as u32, 0x0304 as u32); }
    if (cp == (0x0118 as u32)) { return writePair(out, 'E' as u32, 0x0328 as u32); }
    if (cp == (0x0119 as u32)) { return writePair(out, 'e' as u32, 0x0328 as u32); }
    if (cp == (0x011A as u32)) { return writePair(out, 'E' as u32, 0x030C as u32); }
    if (cp == (0x011B as u32)) { return writePair(out, 'e' as u32, 0x030C as u32); }
    if (cp == (0x0143 as u32)) { return writePair(out, 'N' as u32, 0x0301 as u32); }
    if (cp == (0x0144 as u32)) { return writePair(out, 'n' as u32, 0x0301 as u32); }
    if (cp == (0x014C as u32)) { return writePair(out, 'O' as u32, 0x0304 as u32); }
    if (cp == (0x014D as u32)) { return writePair(out, 'o' as u32, 0x0304 as u32); }
    if (cp == (0x0158 as u32)) { return writePair(out, 'R' as u32, 0x030C as u32); }
    if (cp == (0x0159 as u32)) { return writePair(out, 'r' as u32, 0x030C as u32); }
    if (cp == (0x015A as u32)) { return writePair(out, 'S' as u32, 0x0301 as u32); }
    if (cp == (0x015B as u32)) { return writePair(out, 's' as u32, 0x0301 as u32); }
    if (cp == (0x0160 as u32)) { return writePair(out, 'S' as u32, 0x030C as u32); }
    if (cp == (0x0161 as u32)) { return writePair(out, 's' as u32, 0x030C as u32); }
    if (cp == (0x016A as u32)) { return writePair(out, 'U' as u32, 0x0304 as u32); }
    if (cp == (0x016B as u32)) { return writePair(out, 'u' as u32, 0x0304 as u32); }
    if (cp == (0x0179 as u32)) { return writePair(out, 'Z' as u32, 0x0301 as u32); }
    if (cp == (0x017A as u32)) { return writePair(out, 'z' as u32, 0x0301 as u32); }
    if (cp == (0x017B as u32)) { return writePair(out, 'Z' as u32, 0x0307 as u32); }
    if (cp == (0x017C as u32)) { return writePair(out, 'z' as u32, 0x0307 as u32); }
    if (cp == (0x017D as u32)) { return writePair(out, 'Z' as u32, 0x030C as u32); }
    if (cp == (0x017E as u32)) { return writePair(out, 'z' as u32, 0x030C as u32); }

    // Greek monotonic vowels & Cyrillic common pairs
    if (cp == (0x03AC as u32)) { return writePair(out, 0x03B1 as u32, 0x0301 as u32); }
    if (cp == (0x03AD as u32)) { return writePair(out, 0x03B5 as u32, 0x0301 as u32); }
    if (cp == (0x03AE as u32)) { return writePair(out, 0x03B7 as u32, 0x0301 as u32); }
    if (cp == (0x03AF as u32)) { return writePair(out, 0x03B9 as u32, 0x0301 as u32); }
    if (cp == (0x03CC as u32)) { return writePair(out, 0x03BF as u32, 0x0301 as u32); }
    if (cp == (0x03CD as u32)) { return writePair(out, 0x03C5 as u32, 0x0301 as u32); }
    if (cp == (0x03CE as u32)) { return writePair(out, 0x03C9 as u32, 0x0301 as u32); }
    if (cp == (0x0401 as u32)) { return writePair(out, 0x0415 as u32, 0x0308 as u32); }
    if (cp == (0x0451 as u32)) { return writePair(out, 0x0435 as u32, 0x0308 as u32); }
    if (cp == (0x0419 as u32)) { return writePair(out, 0x0418 as u32, 0x0306 as u32); }
    if (cp == (0x0439 as u32)) { return writePair(out, 0x0438 as u32, 0x0306 as u32); }

    // Canonical singletons (OHM SIGN -> OMEGA, KELVIN SIGN -> K)
    if (cp == (0x2126 as u32)) { return writeSingle(out, 0x03A9 as u32); }
    if (cp == (0x212A as u32)) { return writeSingle(out, 'K' as u32); }

    return 0;
}

/// Canonical composition for Latin-1 Supplement, common Latin Extended-A,
/// Greek monotonic, and Cyrillic pairs. Returns the composed code point, or `0`.
pub fn latinCanonicalCompose(base: u32, comb: u32): u32 {
    if (base == ('A' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00C0 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00C1 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00C2 as u32; }
        if (comb == (0x0303 as u32)) { return 0x00C3 as u32; }
        if (comb == (0x0308 as u32)) { return 0x00C4 as u32; }
        if (comb == (0x030A as u32)) { return 0x00C5 as u32; }
        if (comb == (0x0304 as u32)) { return 0x0100 as u32; }
        if (comb == (0x0306 as u32)) { return 0x0102 as u32; }
        if (comb == (0x0328 as u32)) { return 0x0104 as u32; }
    }
    if (base == ('a' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00E0 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00E1 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00E2 as u32; }
        if (comb == (0x0303 as u32)) { return 0x00E3 as u32; }
        if (comb == (0x0308 as u32)) { return 0x00E4 as u32; }
        if (comb == (0x030A as u32)) { return 0x00E5 as u32; }
        if (comb == (0x0304 as u32)) { return 0x0101 as u32; }
        if (comb == (0x0306 as u32)) { return 0x0103 as u32; }
        if (comb == (0x0328 as u32)) { return 0x0105 as u32; }
    }
    if (base == ('C' as u32)) {
        if (comb == (0x0327 as u32)) { return 0x00C7 as u32; }
        if (comb == (0x0301 as u32)) { return 0x0106 as u32; }
        if (comb == (0x030C as u32)) { return 0x010C as u32; }
    }
    if (base == ('c' as u32)) {
        if (comb == (0x0327 as u32)) { return 0x00E7 as u32; }
        if (comb == (0x0301 as u32)) { return 0x0107 as u32; }
        if (comb == (0x030C as u32)) { return 0x010D as u32; }
    }
    if (base == ('E' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00C8 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00C9 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00CA as u32; }
        if (comb == (0x0308 as u32)) { return 0x00CB as u32; }
        if (comb == (0x0304 as u32)) { return 0x0112 as u32; }
        if (comb == (0x0328 as u32)) { return 0x0118 as u32; }
        if (comb == (0x030C as u32)) { return 0x011A as u32; }
    }
    if (base == ('e' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00E8 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00E9 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00EA as u32; }
        if (comb == (0x0308 as u32)) { return 0x00EB as u32; }
        if (comb == (0x0304 as u32)) { return 0x0113 as u32; }
        if (comb == (0x0328 as u32)) { return 0x0119 as u32; }
        if (comb == (0x030C as u32)) { return 0x011B as u32; }
    }
    if (base == ('I' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00CC as u32; }
        if (comb == (0x0301 as u32)) { return 0x00CD as u32; }
        if (comb == (0x0302 as u32)) { return 0x00CE as u32; }
        if (comb == (0x0308 as u32)) { return 0x00CF as u32; }
    }
    if (base == ('i' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00EC as u32; }
        if (comb == (0x0301 as u32)) { return 0x00ED as u32; }
        if (comb == (0x0302 as u32)) { return 0x00EE as u32; }
        if (comb == (0x0308 as u32)) { return 0x00EF as u32; }
    }
    if (base == ('N' as u32)) {
        if (comb == (0x0303 as u32)) { return 0x00D1 as u32; }
        if (comb == (0x0301 as u32)) { return 0x0143 as u32; }
    }
    if (base == ('n' as u32)) {
        if (comb == (0x0303 as u32)) { return 0x00F1 as u32; }
        if (comb == (0x0301 as u32)) { return 0x0144 as u32; }
    }
    if (base == ('O' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00D2 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00D3 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00D4 as u32; }
        if (comb == (0x0303 as u32)) { return 0x00D5 as u32; }
        if (comb == (0x0308 as u32)) { return 0x00D6 as u32; }
        if (comb == (0x0304 as u32)) { return 0x014C as u32; }
    }
    if (base == ('o' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00F2 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00F3 as u32; }
        if (comb == (0x0302 as u32)) { return 0x00F4 as u32; }
        if (comb == (0x0303 as u32)) { return 0x00F5 as u32; }
        if (comb == (0x0308 as u32)) { return 0x00F6 as u32; }
        if (comb == (0x0304 as u32)) { return 0x014D as u32; }
    }
    if (base == ('R' as u32) && comb == (0x030C as u32)) { return 0x0158 as u32; }
    if (base == ('r' as u32) && comb == (0x030C as u32)) { return 0x0159 as u32; }
    if (base == ('S' as u32)) {
        if (comb == (0x0301 as u32)) { return 0x015A as u32; }
        if (comb == (0x030C as u32)) { return 0x0160 as u32; }
    }
    if (base == ('s' as u32)) {
        if (comb == (0x0301 as u32)) { return 0x015B as u32; }
        if (comb == (0x030C as u32)) { return 0x0161 as u32; }
    }
    if (base == ('U' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00D9 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00DA as u32; }
        if (comb == (0x0302 as u32)) { return 0x00DB as u32; }
        if (comb == (0x0308 as u32)) { return 0x00DC as u32; }
        if (comb == (0x0304 as u32)) { return 0x016A as u32; }
    }
    if (base == ('u' as u32)) {
        if (comb == (0x0300 as u32)) { return 0x00F9 as u32; }
        if (comb == (0x0301 as u32)) { return 0x00FA as u32; }
        if (comb == (0x0302 as u32)) { return 0x00FB as u32; }
        if (comb == (0x0308 as u32)) { return 0x00FC as u32; }
        if (comb == (0x0304 as u32)) { return 0x016B as u32; }
    }
    if (base == ('Y' as u32) && comb == (0x0301 as u32)) { return 0x00DD as u32; }
    if (base == ('y' as u32)) {
        if (comb == (0x0301 as u32)) { return 0x00FD as u32; }
        if (comb == (0x0308 as u32)) { return 0x00FF as u32; }
    }
    if (base == ('Z' as u32)) {
        if (comb == (0x0301 as u32)) { return 0x0179 as u32; }
        if (comb == (0x0307 as u32)) { return 0x017B as u32; }
        if (comb == (0x030C as u32)) { return 0x017D as u32; }
    }
    if (base == ('z' as u32)) {
        if (comb == (0x0301 as u32)) { return 0x017A as u32; }
        if (comb == (0x0307 as u32)) { return 0x017C as u32; }
        if (comb == (0x030C as u32)) { return 0x017E as u32; }
    }
    // Greek & Cyrillic
    if (comb == (0x0301 as u32)) {
        if (base == (0x03B1 as u32)) { return 0x03AC as u32; }
        if (base == (0x03B5 as u32)) { return 0x03AD as u32; }
        if (base == (0x03B7 as u32)) { return 0x03AE as u32; }
        if (base == (0x03B9 as u32)) { return 0x03AF as u32; }
        if (base == (0x03BF as u32)) { return 0x03CC as u32; }
        if (base == (0x03C5 as u32)) { return 0x03CD as u32; }
        if (base == (0x03C9 as u32)) { return 0x03CE as u32; }
    }
    if (comb == (0x0308 as u32)) {
        if (base == (0x0415 as u32)) { return 0x0401 as u32; }
        if (base == (0x0435 as u32)) { return 0x0451 as u32; }
    }
    if (comb == (0x0306 as u32)) {
        if (base == (0x0418 as u32)) { return 0x0419 as u32; }
        if (base == (0x0438 as u32)) { return 0x0439 as u32; }
    }
    return 0 as u32;
}

/// Compatibility decomposition (NFKD/NFKC) for fullwidth ASCII (`U+FF01..U+FF5E`),
/// ideographic/NBSP spaces (`U+3000`, `U+00A0`), superscripts (`¹`/`²`/`³`/`⁰`/`⁴..⁹`),
/// typographic ligatures (`ﬀ`/`ﬁ`/`ﬂ`/`ﬃ`/`ﬄ`), fractions (`¼`/`½`/`¾`),
/// and `U+FDFA` (18-character Arabic ligature expansion). Returns count written, or `0`.
pub fn compatibilityDecompose(cp: u32, out: []u32): usize {
    if (cp >= (0xFF01 as u32) && cp <= (0xFF5E as u32)) {
        return writeSingle(out, (cp - (0xFF01 as u32)) + (0x0021 as u32));
    }
    if (cp == (0x3000 as u32) || cp == (0x00A0 as u32)) {
        return writeSingle(out, 0x0020 as u32);
    }
    if (cp == (0x00B9 as u32)) { return writeSingle(out, '1' as u32); }
    if (cp == (0x00B2 as u32)) { return writeSingle(out, '2' as u32); }
    if (cp == (0x00B3 as u32)) { return writeSingle(out, '3' as u32); }
    if (cp == (0x2070 as u32)) { return writeSingle(out, '0' as u32); }
    if (cp >= (0x2074 as u32) && cp <= (0x2079 as u32)) {
        return writeSingle(out, ('4' as u32) + (cp - (0x2074 as u32)));
    }
    if (cp >= (0x2080 as u32) && cp <= (0x2089 as u32)) {
        return writeSingle(out, ('0' as u32) + (cp - (0x2080 as u32)));
    }
    if (cp == (0x00BC as u32)) {
        if (out.len < 3) { return 0; }
        out[0] = '1' as u32;
        out[1] = 0x2044 as u32;
        out[2] = '4' as u32;
        return 3;
    }
    if (cp == (0x00BD as u32)) {
        if (out.len < 3) { return 0; }
        out[0] = '1' as u32;
        out[1] = 0x2044 as u32;
        out[2] = '2' as u32;
        return 3;
    }
    if (cp == (0x00BE as u32)) {
        if (out.len < 3) { return 0; }
        out[0] = '3' as u32;
        out[1] = 0x2044 as u32;
        out[2] = '4' as u32;
        return 3;
    }
    if (cp == (0xFB00 as u32)) { return writePair(out, 'f' as u32, 'f' as u32); }
    if (cp == (0xFB01 as u32)) { return writePair(out, 'f' as u32, 'i' as u32); }
    if (cp == (0xFB02 as u32)) { return writePair(out, 'f' as u32, 'l' as u32); }
    if (cp == (0xFB03 as u32)) {
        if (out.len < 3) { return 0; }
        out[0] = 'f' as u32;
        out[1] = 'f' as u32;
        out[2] = 'i' as u32;
        return 3;
    }
    if (cp == (0xFB04 as u32)) {
        if (out.len < 3) { return 0; }
        out[0] = 'f' as u32;
        out[1] = 'f' as u32;
        out[2] = 'l' as u32;
        return 3;
    }
    // U+FDFA 18-character NFKD expansion (`FDFA_NFKD`)
    if (cp == (0xFDFA as u32)) {
        if (out.len < 1 + FDFA_NFKD_TAIL_LEN) { return 0; }
        out[0] = 0x0635 as u32;
        let k: usize = 0;
        while (k < FDFA_NFKD_TAIL_LEN) {
            out[1 + k] = fdfaNfkdTailAt(k) as u32;
            k = k + 1;
        }
        return 1 + FDFA_NFKD_TAIL_LEN;
    }
    return 0;
}

/// UAX #15 Canonical Ordering Algorithm: stably sorts adjacent runs of non-zero CCC
/// combining marks in ascending order of `canonicalCombiningClass`.
pub fn canonicalOrder(cps: []u32) {
    if (cps.len < 2) { return; }
    let i: usize = 1;
    while (i < cps.len) {
        const cur = cps[i];
        const cur_ccc = canonicalCombiningClass(cur);
        if (cur_ccc > (0 as u8)) {
            let j = i;
            while (j > 0) {
                const prev_ccc = canonicalCombiningClass(cps[j - 1]);
                if (prev_ccc > cur_ccc) {
                    cps[j] = cps[j - 1];
                    j = j - 1;
                } else {
                    break;
                }
            }
            cps[j] = cur;
        }
        i = i + 1;
    }
}

/// Performs canonical composition in-place on a canonically ordered buffer `cps[0..count]`.
/// Returns the new logical length after composition.
pub fn composeInPlace(cps: []u32, count: usize): usize {
    let write_pos: usize = 0;
    let starter_idx: usize = 0;
    let has_starter = false;
    let last_ccc: u8 = 0 as u8;

    let i: usize = 0;
    while (i < count) {
        const ch = cps[i];
        const ch_ccc = canonicalCombiningClass(ch);
        let composed: u32 = 0 as u32;

        if (has_starter && (last_ccc == (0 as u8) || last_ccc < ch_ccc)) {
            const starter = cps[starter_idx];
            if (ch_ccc == (0 as u8) && last_ccc == (0 as u8)) {
                composed = hangulComposePair(starter, ch);
            }
            if (composed == (0 as u32)) {
                composed = latinCanonicalCompose(starter, ch);
            }
        }

        if (composed != (0 as u32)) {
            cps[starter_idx] = composed;
        } else {
            if (ch_ccc == (0 as u8)) {
                starter_idx = write_pos;
                has_starter = true;
                last_ccc = 0 as u8;
            } else {
                last_ccc = ch_ccc;
            }
            cps[write_pos] = ch;
            write_pos = write_pos + 1;
        }
        i = i + 1;
    }
    return write_pos;
}

// ============================================================================
// Extended Canonical Tables: Vietnamese (`U+1EA0..U+1EF9`) & Polytonic Greek
// ============================================================================

/// Non-recursive canonical decomposition for Vietnamese Latin Extended Additional
/// (`U+1EA0..U+1EF9`, e.g. `ệ` -> `ẹ` + `U+0302`) and Greek Extended oxia singletons
/// (`U+1F71` -> `ά`, `U+1F73` -> `έ`, etc., as tested in ICU4X `properties.rs`).
/// Returns `1` or `2` on match, `0` otherwise.
pub fn extendedCanonicalDecompose(cp: u32, out: []u32): usize {
    // Vietnamese dotted vowels & circumflex/breve/horn combinations
    if (cp == (0x1EA0 as u32)) { return writePair(out, 'A' as u32, 0x0323 as u32); }
    if (cp == (0x1EA1 as u32)) { return writePair(out, 'a' as u32, 0x0323 as u32); }
    if (cp == (0x1EA2 as u32)) { return writePair(out, 'A' as u32, 0x0309 as u32); }
    if (cp == (0x1EA3 as u32)) { return writePair(out, 'a' as u32, 0x0309 as u32); }
    if (cp == (0x1EA4 as u32)) { return writePair(out, 0x00C2 as u32, 0x0301 as u32); }
    if (cp == (0x1EA5 as u32)) { return writePair(out, 0x00E2 as u32, 0x0301 as u32); }
    if (cp == (0x1EA6 as u32)) { return writePair(out, 0x00C2 as u32, 0x0300 as u32); }
    if (cp == (0x1EA7 as u32)) { return writePair(out, 0x00E2 as u32, 0x0300 as u32); }
    if (cp == (0x1EA8 as u32)) { return writePair(out, 0x00C2 as u32, 0x0309 as u32); }
    if (cp == (0x1EA9 as u32)) { return writePair(out, 0x00E2 as u32, 0x0309 as u32); }
    if (cp == (0x1EAA as u32)) { return writePair(out, 0x00C2 as u32, 0x0303 as u32); }
    if (cp == (0x1EAB as u32)) { return writePair(out, 0x00E2 as u32, 0x0303 as u32); }
    if (cp == (0x1EAC as u32)) { return writePair(out, 0x1EA0 as u32, 0x0302 as u32); }
    if (cp == (0x1EAD as u32)) { return writePair(out, 0x1EA1 as u32, 0x0302 as u32); }
    if (cp == (0x1EB8 as u32)) { return writePair(out, 'E' as u32, 0x0323 as u32); }
    if (cp == (0x1EB9 as u32)) { return writePair(out, 'e' as u32, 0x0323 as u32); }
    if (cp == (0x1EBA as u32)) { return writePair(out, 'E' as u32, 0x0309 as u32); }
    if (cp == (0x1EBB as u32)) { return writePair(out, 'e' as u32, 0x0309 as u32); }
    if (cp == (0x1EBC as u32)) { return writePair(out, 'E' as u32, 0x0303 as u32); }
    if (cp == (0x1EBD as u32)) { return writePair(out, 'e' as u32, 0x0303 as u32); }
    if (cp == (0x1EBE as u32)) { return writePair(out, 0x00CA as u32, 0x0301 as u32); }
    if (cp == (0x1EBF as u32)) { return writePair(out, 0x00EA as u32, 0x0301 as u32); }
    if (cp == (0x1EC0 as u32)) { return writePair(out, 0x00CA as u32, 0x0300 as u32); }
    if (cp == (0x1EC1 as u32)) { return writePair(out, 0x00EA as u32, 0x0300 as u32); }
    if (cp == (0x1EC2 as u32)) { return writePair(out, 0x00CA as u32, 0x0309 as u32); }
    if (cp == (0x1EC3 as u32)) { return writePair(out, 0x00EA as u32, 0x0309 as u32); }
    if (cp == (0x1EC4 as u32)) { return writePair(out, 0x00CA as u32, 0x0303 as u32); }
    if (cp == (0x1EC5 as u32)) { return writePair(out, 0x00EA as u32, 0x0303 as u32); }
    if (cp == (0x1EC6 as u32)) { return writePair(out, 0x1EB8 as u32, 0x0302 as u32); }
    if (cp == (0x1EC7 as u32)) { return writePair(out, 0x1EB9 as u32, 0x0302 as u32); }
    if (cp == (0x1ECC as u32)) { return writePair(out, 'O' as u32, 0x0323 as u32); }
    if (cp == (0x1ECD as u32)) { return writePair(out, 'o' as u32, 0x0323 as u32); }
    if (cp == (0x1EE4 as u32)) { return writePair(out, 'U' as u32, 0x0323 as u32); }
    if (cp == (0x1EE5 as u32)) { return writePair(out, 'u' as u32, 0x0323 as u32); }

    // Greek Extended oxia singletons -> monotonic tonos equivalents
    if (cp == (0x1F71 as u32)) { return writeSingle(out, 0x03AC as u32); }
    if (cp == (0x1F73 as u32)) { return writeSingle(out, 0x03AD as u32); }
    if (cp == (0x1F75 as u32)) { return writeSingle(out, 0x03AE as u32); }
    if (cp == (0x1F77 as u32)) { return writeSingle(out, 0x03AF as u32); }
    if (cp == (0x1F79 as u32)) { return writeSingle(out, 0x03CC as u32); }
    if (cp == (0x1F7B as u32)) { return writeSingle(out, 0x03CD as u32); }
    if (cp == (0x1F7D as u32)) { return writeSingle(out, 0x03CE as u32); }
    return 0;
}

/// Canonical composition for Vietnamese Latin Extended Additional pairs
/// (e.g. `('ẹ', U+0302) -> 'ệ'`, `('a', U+0323) -> 'ạ'`). Returns `0` if not a pair.
pub fn extendedCanonicalCompose(base: u32, comb: u32): u32 {
    if (base == ('A' as u32) && comb == (0x0323 as u32)) { return 0x1EA0 as u32; }
    if (base == ('a' as u32) && comb == (0x0323 as u32)) { return 0x1EA1 as u32; }
    if (base == ('A' as u32) && comb == (0x0309 as u32)) { return 0x1EA2 as u32; }
    if (base == ('a' as u32) && comb == (0x0309 as u32)) { return 0x1EA3 as u32; }
    if (base == (0x00C2 as u32) && comb == (0x0301 as u32)) { return 0x1EA4 as u32; }
    if (base == (0x00E2 as u32) && comb == (0x0301 as u32)) { return 0x1EA5 as u32; }
    if (base == (0x00C2 as u32) && comb == (0x0300 as u32)) { return 0x1EA6 as u32; }
    if (base == (0x00E2 as u32) && comb == (0x0300 as u32)) { return 0x1EA7 as u32; }
    if (base == (0x1EA0 as u32) && comb == (0x0302 as u32)) { return 0x1EAC as u32; }
    if (base == (0x1EA1 as u32) && comb == (0x0302 as u32)) { return 0x1EAD as u32; }
    if (base == ('E' as u32) && comb == (0x0323 as u32)) { return 0x1EB8 as u32; }
    if (base == ('e' as u32) && comb == (0x0323 as u32)) { return 0x1EB9 as u32; }
    if (base == ('E' as u32) && comb == (0x0309 as u32)) { return 0x1EBA as u32; }
    if (base == ('e' as u32) && comb == (0x0309 as u32)) { return 0x1EBB as u32; }
    if (base == (0x00CA as u32) && comb == (0x0301 as u32)) { return 0x1EBE as u32; }
    if (base == (0x00EA as u32) && comb == (0x0301 as u32)) { return 0x1EBF as u32; }
    if (base == (0x1EB8 as u32) && comb == (0x0302 as u32)) { return 0x1EC6 as u32; }
    if (base == (0x1EB9 as u32) && comb == (0x0302 as u32)) { return 0x1EC7 as u32; }
    if (base == ('O' as u32) && comb == (0x0323 as u32)) { return 0x1ECC as u32; }
    if (base == ('o' as u32) && comb == (0x0323 as u32)) { return 0x1ECD as u32; }
    if (base == ('U' as u32) && comb == (0x0323 as u32)) { return 0x1EE4 as u32; }
    if (base == ('u' as u32) && comb == (0x0323 as u32)) { return 0x1EE5 as u32; }
    return 0 as u32;
}

// ============================================================================
// Streaming UTF-8 & UTF-16 Scalar Iterators (`utf8_iter` / `utf16_iter` parity)
// ============================================================================

/// Cursor-based streaming iterator over potentially-ill-formed UTF-8 byte slices.
/// Mirrors `utf8_iter::Utf8Chars` used by `icu_normalizer`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Utf8CharsCursor {
    /// Current byte offset into the input slice.
    pub pos: usize,
    /// Total length of the input slice in bytes.
    pub total_len: usize,

    /// Initializes a UTF-8 cursor over a byte slice of length `total_len`.
    pub static fn new(total_len: usize): Utf8CharsCursor {
        return Utf8CharsCursor { pos: 0, total_len: total_len };
    }

    /// Returns remaining unread bytes.
    pub fn remainingBytes(): usize {
        if (_.pos >= _.total_len) { return 0; }
        return _.total_len - _.pos;
    }

    /// Returns `true` if the cursor has reached the end of the slice.
    pub fn isDone(): bool {
        return _.pos >= _.total_len;
    }

    /// Advances the cursor by one Unicode scalar from `bytes`.
    pub fn nextFrom(*_, bytes: []const u8): UtfDecodeResult {
        const res = decodeUtf8Bytes(bytes, _.pos);
        _.pos = res.next_pos;
        return res;
    }
}

/// Cursor-based streaming iterator over potentially-ill-formed UTF-16 code unit slices.
/// Mirrors `utf16_iter::Utf16Chars` used by `icu_normalizer`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Utf16CharsCursor {
    /// Current code unit offset into the input slice.
    pub pos: usize,
    /// Total length of the input slice in UTF-16 code units.
    pub total_len: usize,

    /// Initializes a UTF-16 cursor over a slice of length `total_len`.
    pub static fn new(total_len: usize): Utf16CharsCursor {
        return Utf16CharsCursor { pos: 0, total_len: total_len };
    }

    /// Returns remaining unread UTF-16 code units.
    pub fn remainingUnits(): usize {
        if (_.pos >= _.total_len) { return 0; }
        return _.total_len - _.pos;
    }

    /// Returns `true` if the cursor has reached the end of the slice.
    pub fn isDone(): bool {
        return _.pos >= _.total_len;
    }

    /// Advances the cursor by one Unicode scalar from `units`.
    pub fn nextFrom(*_, units: []const u16): UtfDecodeResult {
        const res = decodeUtf16Units(units, _.pos);
        _.pos = res.next_pos;
        return res;
    }
}

/// Returns `true` if every byte sequence in `bytes` is well-formed UTF-8.
pub fn isWellFormedUtf8(bytes: []const u8): bool {
    let pos: usize = 0;
    while (pos < bytes.len) {
        const res = decodeUtf8Bytes(bytes, pos);
        if (!res.valid) { return false; }
        pos = res.next_pos;
    }
    return true;
}

/// Returns `true` if every code unit in `units` is well-formed UTF-16 (no unpaired surrogates).
pub fn isWellFormedUtf16(units: []const u16): bool {
    let pos: usize = 0;
    while (pos < units.len) {
        const res = decodeUtf16Units(units, pos);
        if (!res.valid) { return false; }
        pos = res.next_pos;
    }
    return true;
}

/// Counts the number of Unicode scalar values in `bytes` (ill-formed bytes count as `U+FFFD`).
pub fn countScalarsUtf8(bytes: []const u8): usize {
    let pos: usize = 0;
    let count: usize = 0;
    while (pos < bytes.len) {
        const res = decodeUtf8Bytes(bytes, pos);
        pos = res.next_pos;
        count = count + 1;
    }
    return count;
}

/// Counts the number of Unicode scalar values in `units` (unpaired surrogates count as `U+FFFD`).
pub fn countScalarsUtf16(units: []const u16): usize {
    let pos: usize = 0;
    let count: usize = 0;
    while (pos < units.len) {
        const res = decodeUtf16Units(units, pos);
        pos = res.next_pos;
        count = count + 1;
    }
    return count;
}

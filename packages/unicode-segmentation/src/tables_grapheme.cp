// Source: crates.io/unicode-segmentation (https://github.com/unicode-rs/unicode-segmentation)
// UAX #29 Unicode 18.0.0 core utilities, General_Category=N, DerivedCoreProperties=Alphabetic,
// Indic_Conjunct_Break=Linker, and Grapheme_Cluster_Break tables.
// Generated 1:1 from Rust `unicode-segmentation/src/tables.rs`.

/// The version of [Unicode](http://www.unicode.org/)
/// that this version of unicode-segmentation is based on.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnicodeVersion {
    pub major: u64,
    pub minor: u64,
    pub patch: u64,
}

/// Unicode version tuple `(18, 0, 0)` matching Rust `UNICODE_VERSION`.
pub const UNICODE_VERSION: UnicodeVersion = UnicodeVersion{ major: 18, minor: 0, patch: 0 };

/// Major component of `UNICODE_VERSION`.
pub const UNICODE_VERSION_MAJOR: u64 = 18;
/// Minor component of `UNICODE_VERSION`.
pub const UNICODE_VERSION_MINOR: u64 = 0;
/// Patch component of `UNICODE_VERSION`.
pub const UNICODE_VERSION_PATCH: u64 = 0;

// ---------------------------------------------------------------------------
// UTF-8 & ASCII String Helpers (shared across grapheme, word, sentence)
// ---------------------------------------------------------------------------

/// Decoded Unicode scalar value and its UTF-8 byte length.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8Char {
    pub cp: u32,
    pub len: usize,
}

/// Returns the UTF-8 encoded byte length of a Unicode scalar value.
pub fn utf8_len(cp: u32): usize {
    if (cp < 0x80) { return 1; }
    if (cp < 0x800) { return 2; }
    if (cp < 0x10000) { return 3; }
    return 4;
}

/// Returns `true` if `offset` lies on a UTF-8 codepoint boundary in `s`.
pub fn is_char_boundary(s: string, offset: usize): bool {
    if (offset == 0 || offset == s.len) {
        return true;
    }
    if (offset > s.len) {
        return false;
    }
    return (s[offset] & (0xC0 as u8)) != (0x80 as u8);
}

/// Decode one UTF-8 scalar value starting at `offset` in `s`.
/// Returns `len == 0` when `offset >= s.len`, or U+FFFD with `len == 1` on malformed bytes.
pub fn decode_utf8_at(s: string, offset: usize): Utf8Char {
    if (offset >= s.len) {
        return Utf8Char{ cp: 0, len: 0 };
    }
    const b0 = s[offset];
    if (b0 < (0x80 as u8)) {
        return Utf8Char{ cp: b0 as u32, len: 1 };
    }
    if ((b0 & (0xE0 as u8)) == (0xC0 as u8) && offset + 1 < s.len) {
        const b1 = s[offset + 1];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp: u32 = (((b0 & (0x1F as u8)) as u32) << (6 as u5))
                | ((b1 & (0x3F as u8)) as u32);
            if (cp >= (0x80 as u32)) {
                return Utf8Char{ cp: cp, len: 2 };
            }
        }
    }
    if ((b0 & (0xF0 as u8)) == (0xE0 as u8) && offset + 2 < s.len) {
        const b1 = s[offset + 1];
        const b2 = s[offset + 2];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8) && (b2 & (0xC0 as u8)) == (0x80 as u8)) {
            const cp: u32 = (((b0 & (0x0F as u8)) as u32) << (12 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b2 & (0x3F as u8)) as u32);
            if (cp >= (0x800 as u32) && !(cp >= (0xD800 as u32) && cp <= (0xDFFF as u32))) {
                return Utf8Char{ cp: cp, len: 3 };
            }
        }
    }
    if ((b0 & (0xF8 as u8)) == (0xF0 as u8) && offset + 3 < s.len) {
        const b1 = s[offset + 1];
        const b2 = s[offset + 2];
        const b3 = s[offset + 3];
        if ((b1 & (0xC0 as u8)) == (0x80 as u8)
            && (b2 & (0xC0 as u8)) == (0x80 as u8)
            && (b3 & (0xC0 as u8)) == (0x80 as u8))
        {
            const cp: u32 = (((b0 & (0x07 as u8)) as u32) << (18 as u5))
                | (((b1 & (0x3F as u8)) as u32) << (12 as u5))
                | (((b2 & (0x3F as u8)) as u32) << (6 as u5))
                | ((b3 & (0x3F as u8)) as u32);
            if (cp >= (0x10000 as u32) && cp <= (0x10FFFF as u32)) {
                return Utf8Char{ cp: cp, len: 4 };
            }
        }
    }
    return Utf8Char{ cp: 0xFFFD as u32, len: 1 };
}

/// Decode the UTF-8 scalar value immediately preceding `end` in `s`.
/// Returns `len == 0` when `end == 0`.
pub fn decode_utf8_rev_at(s: string, end: usize): Utf8Char {
    if (end == 0 || end > s.len) {
        return Utf8Char{ cp: 0, len: 0 };
    }
    let pos: usize = end - 1;
    let steps: usize = 0;
    while (pos > 0 && steps < 3 && (s[pos] & (0xC0 as u8)) == (0x80 as u8)) {
        pos -= 1;
        steps += 1;
    }
    const decoded = decode_utf8_at(s, pos);
    if (pos + decoded.len == end) {
        return decoded;
    }
    return Utf8Char{ cp: 0xFFFD as u32, len: 1 };
}

/// Returns `true` if every byte in `s` is ASCII (`< 0x80`).
pub fn is_ascii_str(s: string): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= (0x80 as u8)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if `b` is an ASCII alphabetic byte (`A-Z` or `a-z`).
pub fn is_ascii_alphabetic_byte(b: u8): bool {
    return (b >= (0x41 as u8) && b <= (0x5A as u8))
        || (b >= (0x61 as u8) && b <= (0x7A as u8));
}

/// Returns `true` if `b` is an ASCII decimal digit (`0-9`).
pub fn is_ascii_digit_byte(b: u8): bool {
    return b >= (0x30 as u8) && b <= (0x39 as u8);
}

/// Returns `true` if `b` is an ASCII alphanumeric byte.
pub fn is_ascii_alphanumeric_byte(b: u8): bool {
    return is_ascii_alphabetic_byte(b) || is_ascii_digit_byte(b);
}

// ---------------------------------------------------------------------------
// Core Table Search & Alphanumeric Classification (`tables::util`)
// ---------------------------------------------------------------------------

/// Inclusive codepoint range `[lo, hi]`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CharRange {
    pub lo: u32,
    pub hi: u32,
}

/// Binary search a sorted slice of inclusive codepoint ranges.
pub fn bsearch_range_table(c: u32, r: []const CharRange): bool {
    let lo: usize = 0;
    let hi: usize = r.len;
    while (lo < hi) {
        const mid: usize = lo + ((hi - lo) >> 1);
        const entry = r[mid];
        if (entry.lo <= c && c <= entry.hi) {
            return true;
        } else if (entry.hi < c) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

/// Returns `true` if `c` has the Unicode `Alphabetic` derived property.
pub fn is_alphabetic(c: u32): bool {
    if ((c >= 0x61 && c <= 0x7A) || (c >= 0x41 && c <= 0x5A)) {
        return true;
    }
    if (c > 0x7F) {
        return derived_property_alphabetic(c);
    }
    return false;
}

/// Returns `true` if `c` has Unicode `General_Category=Number`.
pub fn is_numeric(c: u32): bool {
    if (c >= 0x30 && c <= 0x39) {
        return true;
    }
    if (c > 0x7F) {
        return general_category_N(c);
    }
    return false;
}

/// Returns `true` if `c` is Unicode `Alphabetic` or `General_Category=Number`.
pub fn is_alphanumeric(c: u32): bool {
    return is_alphabetic(c) || is_numeric(c);
}

/// Returns `true` if `s` contains at least one Unicode alphanumeric codepoint.
pub fn has_alphanumeric_str(s: string): bool {
    let pos: usize = 0;
    while (pos < s.len) {
        const r = decode_utf8_at(s, pos);
        if (r.len == 0) { break; }
        if (is_alphanumeric(r.cp)) {
            return true;
        }
        pos += r.len;
    }
    return false;
}

/// Returns `true` if `s` contains at least one ASCII alphanumeric byte.
pub fn has_ascii_alphanumeric_str(s: string): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (is_ascii_alphanumeric_byte(s[i])) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ---------------------------------------------------------------------------
// `tables::general_category` (Unicode 18.0.0 General_Category=Number)
// ---------------------------------------------------------------------------

const N_TABLE: [CharRange; 148] = [
    CharRange{ lo: 0x30, hi: 0x39 }, CharRange{ lo: 0xB2, hi: 0xB3 }, CharRange{ lo: 0xB9, hi: 0xB9 }, CharRange{ lo: 0xBC, hi: 0xBE },
    CharRange{ lo: 0x660, hi: 0x669 }, CharRange{ lo: 0x6F0, hi: 0x6F9 }, CharRange{ lo: 0x7C0, hi: 0x7C9 }, CharRange{ lo: 0x966, hi: 0x96F },
    CharRange{ lo: 0x9E6, hi: 0x9EF }, CharRange{ lo: 0x9F4, hi: 0x9F9 }, CharRange{ lo: 0xA66, hi: 0xA6F }, CharRange{ lo: 0xAE6, hi: 0xAEF },
    CharRange{ lo: 0xB66, hi: 0xB6F }, CharRange{ lo: 0xB72, hi: 0xB77 }, CharRange{ lo: 0xBE6, hi: 0xBF2 }, CharRange{ lo: 0xC66, hi: 0xC6F },
    CharRange{ lo: 0xC78, hi: 0xC7E }, CharRange{ lo: 0xCE6, hi: 0xCEF }, CharRange{ lo: 0xD58, hi: 0xD5E }, CharRange{ lo: 0xD66, hi: 0xD78 },
    CharRange{ lo: 0xDE6, hi: 0xDEF }, CharRange{ lo: 0xE50, hi: 0xE59 }, CharRange{ lo: 0xED0, hi: 0xED9 }, CharRange{ lo: 0xF20, hi: 0xF33 },
    CharRange{ lo: 0x1040, hi: 0x1049 }, CharRange{ lo: 0x1090, hi: 0x1099 }, CharRange{ lo: 0x1369, hi: 0x137C }, CharRange{ lo: 0x16EE, hi: 0x16F0 },
    CharRange{ lo: 0x17E0, hi: 0x17E9 }, CharRange{ lo: 0x17F0, hi: 0x17F9 }, CharRange{ lo: 0x1810, hi: 0x1819 }, CharRange{ lo: 0x1946, hi: 0x194F },
    CharRange{ lo: 0x19D0, hi: 0x19DA }, CharRange{ lo: 0x1A80, hi: 0x1A89 }, CharRange{ lo: 0x1A90, hi: 0x1A99 }, CharRange{ lo: 0x1B50, hi: 0x1B59 },
    CharRange{ lo: 0x1BB0, hi: 0x1BB9 }, CharRange{ lo: 0x1C40, hi: 0x1C49 }, CharRange{ lo: 0x1C50, hi: 0x1C59 }, CharRange{ lo: 0x2070, hi: 0x2070 },
    CharRange{ lo: 0x2074, hi: 0x2079 }, CharRange{ lo: 0x2080, hi: 0x2089 }, CharRange{ lo: 0x2150, hi: 0x2182 }, CharRange{ lo: 0x2185, hi: 0x2189 },
    CharRange{ lo: 0x2460, hi: 0x249B }, CharRange{ lo: 0x24EA, hi: 0x24FF }, CharRange{ lo: 0x2776, hi: 0x2793 }, CharRange{ lo: 0x2CFD, hi: 0x2CFD },
    CharRange{ lo: 0x3007, hi: 0x3007 }, CharRange{ lo: 0x3021, hi: 0x3029 }, CharRange{ lo: 0x3038, hi: 0x303A }, CharRange{ lo: 0x3192, hi: 0x3195 },
    CharRange{ lo: 0x3220, hi: 0x3229 }, CharRange{ lo: 0x3248, hi: 0x324F }, CharRange{ lo: 0x3251, hi: 0x325F }, CharRange{ lo: 0x3280, hi: 0x3289 },
    CharRange{ lo: 0x32B1, hi: 0x32BF }, CharRange{ lo: 0xA620, hi: 0xA629 }, CharRange{ lo: 0xA6E6, hi: 0xA6EF }, CharRange{ lo: 0xA830, hi: 0xA835 },
    CharRange{ lo: 0xA8D0, hi: 0xA8D9 }, CharRange{ lo: 0xA900, hi: 0xA909 }, CharRange{ lo: 0xA9D0, hi: 0xA9D9 }, CharRange{ lo: 0xA9F0, hi: 0xA9F9 },
    CharRange{ lo: 0xAA50, hi: 0xAA59 }, CharRange{ lo: 0xABF0, hi: 0xABF9 }, CharRange{ lo: 0xFF10, hi: 0xFF19 }, CharRange{ lo: 0x10107, hi: 0x10133 },
    CharRange{ lo: 0x10140, hi: 0x10178 }, CharRange{ lo: 0x1018A, hi: 0x1018B }, CharRange{ lo: 0x102E1, hi: 0x102FB }, CharRange{ lo: 0x10320, hi: 0x10323 },
    CharRange{ lo: 0x10341, hi: 0x10341 }, CharRange{ lo: 0x1034A, hi: 0x1034A }, CharRange{ lo: 0x103D1, hi: 0x103D5 }, CharRange{ lo: 0x104A0, hi: 0x104A9 },
    CharRange{ lo: 0x10858, hi: 0x1085F }, CharRange{ lo: 0x10879, hi: 0x1087F }, CharRange{ lo: 0x108A7, hi: 0x108AF }, CharRange{ lo: 0x108FB, hi: 0x108FF },
    CharRange{ lo: 0x10916, hi: 0x1091B }, CharRange{ lo: 0x109BC, hi: 0x109BD }, CharRange{ lo: 0x109C0, hi: 0x109CF }, CharRange{ lo: 0x109D2, hi: 0x109FF },
    CharRange{ lo: 0x10A40, hi: 0x10A48 }, CharRange{ lo: 0x10A7D, hi: 0x10A7E }, CharRange{ lo: 0x10A9D, hi: 0x10A9F }, CharRange{ lo: 0x10AEB, hi: 0x10AEF },
    CharRange{ lo: 0x10B58, hi: 0x10B5F }, CharRange{ lo: 0x10B78, hi: 0x10B7F }, CharRange{ lo: 0x10BA9, hi: 0x10BAF }, CharRange{ lo: 0x10CFA, hi: 0x10CFF },
    CharRange{ lo: 0x10D30, hi: 0x10D39 }, CharRange{ lo: 0x10D40, hi: 0x10D49 }, CharRange{ lo: 0x10E60, hi: 0x10E7E }, CharRange{ lo: 0x10F1D, hi: 0x10F26 },
    CharRange{ lo: 0x10F51, hi: 0x10F54 }, CharRange{ lo: 0x10FC5, hi: 0x10FCB }, CharRange{ lo: 0x11052, hi: 0x1106F }, CharRange{ lo: 0x110F0, hi: 0x110F9 },
    CharRange{ lo: 0x11136, hi: 0x1113F }, CharRange{ lo: 0x111D0, hi: 0x111D9 }, CharRange{ lo: 0x111E1, hi: 0x111F4 }, CharRange{ lo: 0x112F0, hi: 0x112F9 },
    CharRange{ lo: 0x11450, hi: 0x11459 }, CharRange{ lo: 0x114D0, hi: 0x114D9 }, CharRange{ lo: 0x11650, hi: 0x11659 }, CharRange{ lo: 0x116C0, hi: 0x116C9 },
    CharRange{ lo: 0x116D0, hi: 0x116E3 }, CharRange{ lo: 0x11730, hi: 0x1173B }, CharRange{ lo: 0x118E0, hi: 0x118F2 }, CharRange{ lo: 0x11950, hi: 0x11959 },
    CharRange{ lo: 0x11BF0, hi: 0x11BF9 }, CharRange{ lo: 0x11C50, hi: 0x11C6C }, CharRange{ lo: 0x11D50, hi: 0x11D59 }, CharRange{ lo: 0x11DA0, hi: 0x11DA9 },
    CharRange{ lo: 0x11DE0, hi: 0x11DE9 }, CharRange{ lo: 0x11F50, hi: 0x11F59 }, CharRange{ lo: 0x11FC0, hi: 0x11FD4 }, CharRange{ lo: 0x12400, hi: 0x1246F },
    CharRange{ lo: 0x12475, hi: 0x1247F }, CharRange{ lo: 0x12550, hi: 0x12686 }, CharRange{ lo: 0x16130, hi: 0x16139 }, CharRange{ lo: 0x16A60, hi: 0x16A69 },
    CharRange{ lo: 0x16AC0, hi: 0x16AC9 }, CharRange{ lo: 0x16B50, hi: 0x16B59 }, CharRange{ lo: 0x16B5B, hi: 0x16B61 }, CharRange{ lo: 0x16D70, hi: 0x16D79 },
    CharRange{ lo: 0x16E80, hi: 0x16E96 }, CharRange{ lo: 0x16FF4, hi: 0x16FF6 }, CharRange{ lo: 0x1CCF0, hi: 0x1CCF9 }, CharRange{ lo: 0x1D2C0, hi: 0x1D2D3 },
    CharRange{ lo: 0x1D2E0, hi: 0x1D2F3 }, CharRange{ lo: 0x1D360, hi: 0x1D378 }, CharRange{ lo: 0x1D7CE, hi: 0x1D7FF }, CharRange{ lo: 0x1E140, hi: 0x1E149 },
    CharRange{ lo: 0x1E2F0, hi: 0x1E2F9 }, CharRange{ lo: 0x1E4F0, hi: 0x1E4F9 }, CharRange{ lo: 0x1E5F1, hi: 0x1E5FA }, CharRange{ lo: 0x1E8C7, hi: 0x1E8CF },
    CharRange{ lo: 0x1E950, hi: 0x1E959 }, CharRange{ lo: 0x1EC71, hi: 0x1ECAB }, CharRange{ lo: 0x1ECAD, hi: 0x1ECAF }, CharRange{ lo: 0x1ECB1, hi: 0x1ECB4 },
    CharRange{ lo: 0x1ED01, hi: 0x1ED2D }, CharRange{ lo: 0x1ED2F, hi: 0x1ED3D }, CharRange{ lo: 0x1F100, hi: 0x1F10C }, CharRange{ lo: 0x1FBF0, hi: 0x1FBF9 },
];

/// Returns `true` if `c` is in Unicode `General_Category=Number`.
pub fn general_category_N(c: u32): bool {
    return bsearch_range_table(c, N_TABLE[0..N_TABLE.len]);
}

// ---------------------------------------------------------------------------
// `tables::derived_property` (Unicode 18.0.0 Alphabetic)
// ---------------------------------------------------------------------------

const ALPHABETIC_TABLE: [CharRange; 775] = [
    CharRange{ lo: 0x41, hi: 0x5A }, CharRange{ lo: 0x61, hi: 0x7A }, CharRange{ lo: 0xAA, hi: 0xAA }, CharRange{ lo: 0xB5, hi: 0xB5 },
    CharRange{ lo: 0xBA, hi: 0xBA }, CharRange{ lo: 0xC0, hi: 0xD6 }, CharRange{ lo: 0xD8, hi: 0xF6 }, CharRange{ lo: 0xF8, hi: 0x2C1 },
    CharRange{ lo: 0x2C6, hi: 0x2D1 }, CharRange{ lo: 0x2E0, hi: 0x2E4 }, CharRange{ lo: 0x2EC, hi: 0x2EC }, CharRange{ lo: 0x2EE, hi: 0x2EE },
    CharRange{ lo: 0x345, hi: 0x345 }, CharRange{ lo: 0x363, hi: 0x374 }, CharRange{ lo: 0x376, hi: 0x377 }, CharRange{ lo: 0x37A, hi: 0x37D },
    CharRange{ lo: 0x37F, hi: 0x37F }, CharRange{ lo: 0x386, hi: 0x386 }, CharRange{ lo: 0x388, hi: 0x38A }, CharRange{ lo: 0x38C, hi: 0x38C },
    CharRange{ lo: 0x38E, hi: 0x3A1 }, CharRange{ lo: 0x3A3, hi: 0x3F5 }, CharRange{ lo: 0x3F7, hi: 0x481 }, CharRange{ lo: 0x48A, hi: 0x52F },
    CharRange{ lo: 0x531, hi: 0x556 }, CharRange{ lo: 0x558, hi: 0x559 }, CharRange{ lo: 0x560, hi: 0x588 }, CharRange{ lo: 0x58B, hi: 0x58C },
    CharRange{ lo: 0x5B0, hi: 0x5BD }, CharRange{ lo: 0x5BF, hi: 0x5BF }, CharRange{ lo: 0x5C1, hi: 0x5C2 }, CharRange{ lo: 0x5C4, hi: 0x5C5 },
    CharRange{ lo: 0x5C7, hi: 0x5C9 }, CharRange{ lo: 0x5D0, hi: 0x5EA }, CharRange{ lo: 0x5EF, hi: 0x5F2 }, CharRange{ lo: 0x610, hi: 0x61A },
    CharRange{ lo: 0x620, hi: 0x657 }, CharRange{ lo: 0x659, hi: 0x65F }, CharRange{ lo: 0x66E, hi: 0x6D3 }, CharRange{ lo: 0x6D5, hi: 0x6DC },
    CharRange{ lo: 0x6E1, hi: 0x6E8 }, CharRange{ lo: 0x6ED, hi: 0x6EF }, CharRange{ lo: 0x6FA, hi: 0x6FC }, CharRange{ lo: 0x6FF, hi: 0x6FF },
    CharRange{ lo: 0x710, hi: 0x73F }, CharRange{ lo: 0x74D, hi: 0x7B1 }, CharRange{ lo: 0x7CA, hi: 0x7EA }, CharRange{ lo: 0x7F4, hi: 0x7F5 },
    CharRange{ lo: 0x7FA, hi: 0x7FA }, CharRange{ lo: 0x800, hi: 0x817 }, CharRange{ lo: 0x81A, hi: 0x82C }, CharRange{ lo: 0x840, hi: 0x858 },
    CharRange{ lo: 0x860, hi: 0x86A }, CharRange{ lo: 0x870, hi: 0x887 }, CharRange{ lo: 0x889, hi: 0x88F }, CharRange{ lo: 0x897, hi: 0x897 },
    CharRange{ lo: 0x8A0, hi: 0x8C9 }, CharRange{ lo: 0x8D4, hi: 0x8DF }, CharRange{ lo: 0x8E3, hi: 0x8E9 }, CharRange{ lo: 0x8F0, hi: 0x93B },
    CharRange{ lo: 0x93D, hi: 0x94C }, CharRange{ lo: 0x94E, hi: 0x950 }, CharRange{ lo: 0x955, hi: 0x963 }, CharRange{ lo: 0x971, hi: 0x983 },
    CharRange{ lo: 0x985, hi: 0x98C }, CharRange{ lo: 0x98F, hi: 0x990 }, CharRange{ lo: 0x993, hi: 0x9A8 }, CharRange{ lo: 0x9AA, hi: 0x9B0 },
    CharRange{ lo: 0x9B2, hi: 0x9B2 }, CharRange{ lo: 0x9B6, hi: 0x9B9 }, CharRange{ lo: 0x9BD, hi: 0x9C4 }, CharRange{ lo: 0x9C7, hi: 0x9C8 },
    CharRange{ lo: 0x9CB, hi: 0x9CC }, CharRange{ lo: 0x9CE, hi: 0x9CE }, CharRange{ lo: 0x9D7, hi: 0x9D7 }, CharRange{ lo: 0x9DC, hi: 0x9DD },
    CharRange{ lo: 0x9DF, hi: 0x9E3 }, CharRange{ lo: 0x9F0, hi: 0x9F1 }, CharRange{ lo: 0x9FC, hi: 0x9FC }, CharRange{ lo: 0xA01, hi: 0xA03 },
    CharRange{ lo: 0xA05, hi: 0xA0A }, CharRange{ lo: 0xA0F, hi: 0xA10 }, CharRange{ lo: 0xA13, hi: 0xA28 }, CharRange{ lo: 0xA2A, hi: 0xA30 },
    CharRange{ lo: 0xA32, hi: 0xA33 }, CharRange{ lo: 0xA35, hi: 0xA36 }, CharRange{ lo: 0xA38, hi: 0xA39 }, CharRange{ lo: 0xA3E, hi: 0xA42 },
    CharRange{ lo: 0xA47, hi: 0xA48 }, CharRange{ lo: 0xA4B, hi: 0xA4C }, CharRange{ lo: 0xA51, hi: 0xA51 }, CharRange{ lo: 0xA59, hi: 0xA5C },
    CharRange{ lo: 0xA5E, hi: 0xA5E }, CharRange{ lo: 0xA70, hi: 0xA75 }, CharRange{ lo: 0xA81, hi: 0xA83 }, CharRange{ lo: 0xA85, hi: 0xA8D },
    CharRange{ lo: 0xA8F, hi: 0xA91 }, CharRange{ lo: 0xA93, hi: 0xAA8 }, CharRange{ lo: 0xAAA, hi: 0xAB0 }, CharRange{ lo: 0xAB2, hi: 0xAB3 },
    CharRange{ lo: 0xAB5, hi: 0xAB9 }, CharRange{ lo: 0xABD, hi: 0xAC5 }, CharRange{ lo: 0xAC7, hi: 0xAC9 }, CharRange{ lo: 0xACB, hi: 0xACC },
    CharRange{ lo: 0xAD0, hi: 0xAD0 }, CharRange{ lo: 0xAE0, hi: 0xAE3 }, CharRange{ lo: 0xAF9, hi: 0xAFC }, CharRange{ lo: 0xB01, hi: 0xB03 },
    CharRange{ lo: 0xB05, hi: 0xB0C }, CharRange{ lo: 0xB0F, hi: 0xB10 }, CharRange{ lo: 0xB13, hi: 0xB28 }, CharRange{ lo: 0xB2A, hi: 0xB30 },
    CharRange{ lo: 0xB32, hi: 0xB33 }, CharRange{ lo: 0xB35, hi: 0xB39 }, CharRange{ lo: 0xB3D, hi: 0xB44 }, CharRange{ lo: 0xB47, hi: 0xB48 },
    CharRange{ lo: 0xB4B, hi: 0xB4C }, CharRange{ lo: 0xB56, hi: 0xB57 }, CharRange{ lo: 0xB5C, hi: 0xB5D }, CharRange{ lo: 0xB5F, hi: 0xB63 },
    CharRange{ lo: 0xB71, hi: 0xB71 }, CharRange{ lo: 0xB82, hi: 0xB83 }, CharRange{ lo: 0xB85, hi: 0xB8A }, CharRange{ lo: 0xB8E, hi: 0xB90 },
    CharRange{ lo: 0xB92, hi: 0xB95 }, CharRange{ lo: 0xB99, hi: 0xB9A }, CharRange{ lo: 0xB9C, hi: 0xB9C }, CharRange{ lo: 0xB9E, hi: 0xB9F },
    CharRange{ lo: 0xBA3, hi: 0xBA4 }, CharRange{ lo: 0xBA8, hi: 0xBAA }, CharRange{ lo: 0xBAE, hi: 0xBB9 }, CharRange{ lo: 0xBBE, hi: 0xBC2 },
    CharRange{ lo: 0xBC6, hi: 0xBC8 }, CharRange{ lo: 0xBCA, hi: 0xBCC }, CharRange{ lo: 0xBD0, hi: 0xBD0 }, CharRange{ lo: 0xBD7, hi: 0xBD7 },
    CharRange{ lo: 0xC00, hi: 0xC0C }, CharRange{ lo: 0xC0E, hi: 0xC10 }, CharRange{ lo: 0xC12, hi: 0xC28 }, CharRange{ lo: 0xC2A, hi: 0xC39 },
    CharRange{ lo: 0xC3D, hi: 0xC44 }, CharRange{ lo: 0xC46, hi: 0xC48 }, CharRange{ lo: 0xC4A, hi: 0xC4C }, CharRange{ lo: 0xC55, hi: 0xC56 },
    CharRange{ lo: 0xC58, hi: 0xC5A }, CharRange{ lo: 0xC5C, hi: 0xC5D }, CharRange{ lo: 0xC60, hi: 0xC63 }, CharRange{ lo: 0xC80, hi: 0xC83 },
    CharRange{ lo: 0xC85, hi: 0xC8C }, CharRange{ lo: 0xC8E, hi: 0xC90 }, CharRange{ lo: 0xC92, hi: 0xCA8 }, CharRange{ lo: 0xCAA, hi: 0xCB3 },
    CharRange{ lo: 0xCB5, hi: 0xCB9 }, CharRange{ lo: 0xCBD, hi: 0xCC4 }, CharRange{ lo: 0xCC6, hi: 0xCC8 }, CharRange{ lo: 0xCCA, hi: 0xCCC },
    CharRange{ lo: 0xCD5, hi: 0xCD6 }, CharRange{ lo: 0xCDC, hi: 0xCDE }, CharRange{ lo: 0xCE0, hi: 0xCE3 }, CharRange{ lo: 0xCF1, hi: 0xCF3 },
    CharRange{ lo: 0xD00, hi: 0xD0C }, CharRange{ lo: 0xD0E, hi: 0xD10 }, CharRange{ lo: 0xD12, hi: 0xD3A }, CharRange{ lo: 0xD3D, hi: 0xD44 },
    CharRange{ lo: 0xD46, hi: 0xD48 }, CharRange{ lo: 0xD4A, hi: 0xD4C }, CharRange{ lo: 0xD4E, hi: 0xD4E }, CharRange{ lo: 0xD54, hi: 0xD57 },
    CharRange{ lo: 0xD5F, hi: 0xD63 }, CharRange{ lo: 0xD7A, hi: 0xD7F }, CharRange{ lo: 0xD81, hi: 0xD83 }, CharRange{ lo: 0xD85, hi: 0xD96 },
    CharRange{ lo: 0xD9A, hi: 0xDB1 }, CharRange{ lo: 0xDB3, hi: 0xDBB }, CharRange{ lo: 0xDBD, hi: 0xDBD }, CharRange{ lo: 0xDC0, hi: 0xDC6 },
    CharRange{ lo: 0xDCF, hi: 0xDD4 }, CharRange{ lo: 0xDD6, hi: 0xDD6 }, CharRange{ lo: 0xDD8, hi: 0xDDF }, CharRange{ lo: 0xDF2, hi: 0xDF3 },
    CharRange{ lo: 0xE01, hi: 0xE3A }, CharRange{ lo: 0xE40, hi: 0xE46 }, CharRange{ lo: 0xE4D, hi: 0xE4D }, CharRange{ lo: 0xE81, hi: 0xE82 },
    CharRange{ lo: 0xE84, hi: 0xE84 }, CharRange{ lo: 0xE86, hi: 0xE8A }, CharRange{ lo: 0xE8C, hi: 0xEA3 }, CharRange{ lo: 0xEA5, hi: 0xEA5 },
    CharRange{ lo: 0xEA7, hi: 0xEB9 }, CharRange{ lo: 0xEBB, hi: 0xEBD }, CharRange{ lo: 0xEC0, hi: 0xEC4 }, CharRange{ lo: 0xEC6, hi: 0xEC6 },
    CharRange{ lo: 0xECD, hi: 0xECD }, CharRange{ lo: 0xEDC, hi: 0xEDF }, CharRange{ lo: 0xF00, hi: 0xF00 }, CharRange{ lo: 0xF40, hi: 0xF47 },
    CharRange{ lo: 0xF49, hi: 0xF6C }, CharRange{ lo: 0xF71, hi: 0xF83 }, CharRange{ lo: 0xF88, hi: 0xF97 }, CharRange{ lo: 0xF99, hi: 0xFBC },
    CharRange{ lo: 0x1000, hi: 0x1036 }, CharRange{ lo: 0x1038, hi: 0x1038 }, CharRange{ lo: 0x103B, hi: 0x103F }, CharRange{ lo: 0x1050, hi: 0x108F },
    CharRange{ lo: 0x109A, hi: 0x109D }, CharRange{ lo: 0x10A0, hi: 0x10C5 }, CharRange{ lo: 0x10C7, hi: 0x10C7 }, CharRange{ lo: 0x10CD, hi: 0x10CD },
    CharRange{ lo: 0x10D0, hi: 0x10FA }, CharRange{ lo: 0x10FC, hi: 0x1248 }, CharRange{ lo: 0x124A, hi: 0x124D }, CharRange{ lo: 0x1250, hi: 0x1256 },
    CharRange{ lo: 0x1258, hi: 0x1258 }, CharRange{ lo: 0x125A, hi: 0x125D }, CharRange{ lo: 0x1260, hi: 0x1288 }, CharRange{ lo: 0x128A, hi: 0x128D },
    CharRange{ lo: 0x1290, hi: 0x12B0 }, CharRange{ lo: 0x12B2, hi: 0x12B5 }, CharRange{ lo: 0x12B8, hi: 0x12BE }, CharRange{ lo: 0x12C0, hi: 0x12C0 },
    CharRange{ lo: 0x12C2, hi: 0x12C5 }, CharRange{ lo: 0x12C8, hi: 0x12D6 }, CharRange{ lo: 0x12D8, hi: 0x1310 }, CharRange{ lo: 0x1312, hi: 0x1315 },
    CharRange{ lo: 0x1318, hi: 0x135A }, CharRange{ lo: 0x1380, hi: 0x138F }, CharRange{ lo: 0x13A0, hi: 0x13F5 }, CharRange{ lo: 0x13F8, hi: 0x13FD },
    CharRange{ lo: 0x1401, hi: 0x166C }, CharRange{ lo: 0x166F, hi: 0x167F }, CharRange{ lo: 0x1681, hi: 0x169A }, CharRange{ lo: 0x16A0, hi: 0x16EA },
    CharRange{ lo: 0x16EE, hi: 0x16F8 }, CharRange{ lo: 0x1700, hi: 0x1713 }, CharRange{ lo: 0x171F, hi: 0x1733 }, CharRange{ lo: 0x1740, hi: 0x1753 },
    CharRange{ lo: 0x1760, hi: 0x176C }, CharRange{ lo: 0x176E, hi: 0x1770 }, CharRange{ lo: 0x1772, hi: 0x1773 }, CharRange{ lo: 0x1780, hi: 0x17B3 },
    CharRange{ lo: 0x17B6, hi: 0x17C8 }, CharRange{ lo: 0x17D7, hi: 0x17D7 }, CharRange{ lo: 0x17DC, hi: 0x17DC }, CharRange{ lo: 0x1820, hi: 0x1878 },
    CharRange{ lo: 0x1880, hi: 0x18AA }, CharRange{ lo: 0x18B0, hi: 0x18F5 }, CharRange{ lo: 0x1900, hi: 0x191E }, CharRange{ lo: 0x1920, hi: 0x192B },
    CharRange{ lo: 0x1930, hi: 0x1938 }, CharRange{ lo: 0x1950, hi: 0x196D }, CharRange{ lo: 0x1970, hi: 0x1974 }, CharRange{ lo: 0x1980, hi: 0x19AB },
    CharRange{ lo: 0x19B0, hi: 0x19C9 }, CharRange{ lo: 0x1A00, hi: 0x1A1B }, CharRange{ lo: 0x1A20, hi: 0x1A5E }, CharRange{ lo: 0x1A61, hi: 0x1A74 },
    CharRange{ lo: 0x1AA7, hi: 0x1AA7 }, CharRange{ lo: 0x1ABF, hi: 0x1AC0 }, CharRange{ lo: 0x1ACC, hi: 0x1ACE }, CharRange{ lo: 0x1B00, hi: 0x1B33 },
    CharRange{ lo: 0x1B35, hi: 0x1B43 }, CharRange{ lo: 0x1B45, hi: 0x1B4C }, CharRange{ lo: 0x1B80, hi: 0x1BA9 }, CharRange{ lo: 0x1BAC, hi: 0x1BAF },
    CharRange{ lo: 0x1BBA, hi: 0x1BE5 }, CharRange{ lo: 0x1BE7, hi: 0x1BF1 }, CharRange{ lo: 0x1C00, hi: 0x1C36 }, CharRange{ lo: 0x1C4D, hi: 0x1C4F },
    CharRange{ lo: 0x1C5A, hi: 0x1C7D }, CharRange{ lo: 0x1C80, hi: 0x1C8A }, CharRange{ lo: 0x1C90, hi: 0x1CBA }, CharRange{ lo: 0x1CBD, hi: 0x1CBF },
    CharRange{ lo: 0x1CE9, hi: 0x1CEC }, CharRange{ lo: 0x1CEE, hi: 0x1CF3 }, CharRange{ lo: 0x1CF5, hi: 0x1CF6 }, CharRange{ lo: 0x1CFA, hi: 0x1CFA },
    CharRange{ lo: 0x1D00, hi: 0x1DBF }, CharRange{ lo: 0x1DD3, hi: 0x1DF4 }, CharRange{ lo: 0x1E00, hi: 0x1F15 }, CharRange{ lo: 0x1F18, hi: 0x1F1D },
    CharRange{ lo: 0x1F20, hi: 0x1F45 }, CharRange{ lo: 0x1F48, hi: 0x1F4D }, CharRange{ lo: 0x1F50, hi: 0x1F57 }, CharRange{ lo: 0x1F59, hi: 0x1F59 },
    CharRange{ lo: 0x1F5B, hi: 0x1F5B }, CharRange{ lo: 0x1F5D, hi: 0x1F5D }, CharRange{ lo: 0x1F5F, hi: 0x1F7D }, CharRange{ lo: 0x1F80, hi: 0x1FB4 },
    CharRange{ lo: 0x1FB6, hi: 0x1FBC }, CharRange{ lo: 0x1FBE, hi: 0x1FBE }, CharRange{ lo: 0x1FC2, hi: 0x1FC4 }, CharRange{ lo: 0x1FC6, hi: 0x1FCC },
    CharRange{ lo: 0x1FD0, hi: 0x1FD3 }, CharRange{ lo: 0x1FD6, hi: 0x1FDB }, CharRange{ lo: 0x1FE0, hi: 0x1FEC }, CharRange{ lo: 0x1FF2, hi: 0x1FF4 },
    CharRange{ lo: 0x1FF6, hi: 0x1FFC }, CharRange{ lo: 0x2071, hi: 0x2071 }, CharRange{ lo: 0x207F, hi: 0x207F }, CharRange{ lo: 0x208F, hi: 0x209F },
    CharRange{ lo: 0x2102, hi: 0x2102 }, CharRange{ lo: 0x2107, hi: 0x2107 }, CharRange{ lo: 0x210A, hi: 0x2113 }, CharRange{ lo: 0x2115, hi: 0x2115 },
    CharRange{ lo: 0x2119, hi: 0x211D }, CharRange{ lo: 0x2124, hi: 0x2124 }, CharRange{ lo: 0x2126, hi: 0x2126 }, CharRange{ lo: 0x2128, hi: 0x2128 },
    CharRange{ lo: 0x212A, hi: 0x212D }, CharRange{ lo: 0x212F, hi: 0x2139 }, CharRange{ lo: 0x213C, hi: 0x213F }, CharRange{ lo: 0x2145, hi: 0x2149 },
    CharRange{ lo: 0x214E, hi: 0x214E }, CharRange{ lo: 0x2160, hi: 0x2188 }, CharRange{ lo: 0x24B6, hi: 0x24E9 }, CharRange{ lo: 0x2C00, hi: 0x2CE4 },
    CharRange{ lo: 0x2CEB, hi: 0x2CEE }, CharRange{ lo: 0x2CF2, hi: 0x2CF3 }, CharRange{ lo: 0x2D00, hi: 0x2D25 }, CharRange{ lo: 0x2D27, hi: 0x2D27 },
    CharRange{ lo: 0x2D2D, hi: 0x2D2D }, CharRange{ lo: 0x2D30, hi: 0x2D67 }, CharRange{ lo: 0x2D6F, hi: 0x2D6F }, CharRange{ lo: 0x2D80, hi: 0x2D96 },
    CharRange{ lo: 0x2DA0, hi: 0x2DA6 }, CharRange{ lo: 0x2DA8, hi: 0x2DAE }, CharRange{ lo: 0x2DB0, hi: 0x2DB6 }, CharRange{ lo: 0x2DB8, hi: 0x2DBE },
    CharRange{ lo: 0x2DC0, hi: 0x2DC6 }, CharRange{ lo: 0x2DC8, hi: 0x2DCE }, CharRange{ lo: 0x2DD0, hi: 0x2DD6 }, CharRange{ lo: 0x2DD8, hi: 0x2DDE },
    CharRange{ lo: 0x2DE0, hi: 0x2DFF }, CharRange{ lo: 0x2E2F, hi: 0x2E2F }, CharRange{ lo: 0x3005, hi: 0x3007 }, CharRange{ lo: 0x3021, hi: 0x3029 },
    CharRange{ lo: 0x3031, hi: 0x3035 }, CharRange{ lo: 0x3038, hi: 0x303C }, CharRange{ lo: 0x3041, hi: 0x3096 }, CharRange{ lo: 0x309D, hi: 0x309F },
    CharRange{ lo: 0x30A1, hi: 0x30FA }, CharRange{ lo: 0x30FC, hi: 0x30FF }, CharRange{ lo: 0x3105, hi: 0x312F }, CharRange{ lo: 0x3131, hi: 0x318E },
    CharRange{ lo: 0x31A0, hi: 0x31BF }, CharRange{ lo: 0x31F0, hi: 0x31FF }, CharRange{ lo: 0x3400, hi: 0x4DBF }, CharRange{ lo: 0x4E00, hi: 0xA48C },
    CharRange{ lo: 0xA4D0, hi: 0xA4FD }, CharRange{ lo: 0xA500, hi: 0xA60C }, CharRange{ lo: 0xA610, hi: 0xA61F }, CharRange{ lo: 0xA62A, hi: 0xA62B },
    CharRange{ lo: 0xA640, hi: 0xA66E }, CharRange{ lo: 0xA674, hi: 0xA67B }, CharRange{ lo: 0xA67F, hi: 0xA6EF }, CharRange{ lo: 0xA717, hi: 0xA71F },
    CharRange{ lo: 0xA722, hi: 0xA788 }, CharRange{ lo: 0xA78B, hi: 0xA7DD }, CharRange{ lo: 0xA7E2, hi: 0xA7E2 }, CharRange{ lo: 0xA7F1, hi: 0xA805 },
    CharRange{ lo: 0xA807, hi: 0xA827 }, CharRange{ lo: 0xA840, hi: 0xA873 }, CharRange{ lo: 0xA880, hi: 0xA8C3 }, CharRange{ lo: 0xA8C5, hi: 0xA8C5 },
    CharRange{ lo: 0xA8F2, hi: 0xA8F7 }, CharRange{ lo: 0xA8FB, hi: 0xA8FB }, CharRange{ lo: 0xA8FD, hi: 0xA8FF }, CharRange{ lo: 0xA90A, hi: 0xA92A },
    CharRange{ lo: 0xA930, hi: 0xA952 }, CharRange{ lo: 0xA960, hi: 0xA97C }, CharRange{ lo: 0xA980, hi: 0xA9B2 }, CharRange{ lo: 0xA9B4, hi: 0xA9BF },
    CharRange{ lo: 0xA9CF, hi: 0xA9CF }, CharRange{ lo: 0xA9E0, hi: 0xA9EF }, CharRange{ lo: 0xA9FA, hi: 0xA9FE }, CharRange{ lo: 0xAA00, hi: 0xAA36 },
    CharRange{ lo: 0xAA40, hi: 0xAA4D }, CharRange{ lo: 0xAA60, hi: 0xAA76 }, CharRange{ lo: 0xAA7A, hi: 0xAABE }, CharRange{ lo: 0xAAC0, hi: 0xAAC0 },
    CharRange{ lo: 0xAAC2, hi: 0xAAC2 }, CharRange{ lo: 0xAADB, hi: 0xAADD }, CharRange{ lo: 0xAAE0, hi: 0xAAEF }, CharRange{ lo: 0xAAF2, hi: 0xAAF5 },
    CharRange{ lo: 0xAB01, hi: 0xAB06 }, CharRange{ lo: 0xAB09, hi: 0xAB0E }, CharRange{ lo: 0xAB11, hi: 0xAB16 }, CharRange{ lo: 0xAB20, hi: 0xAB26 },
    CharRange{ lo: 0xAB28, hi: 0xAB2E }, CharRange{ lo: 0xAB30, hi: 0xAB5A }, CharRange{ lo: 0xAB5C, hi: 0xAB69 }, CharRange{ lo: 0xAB6C, hi: 0xAB6D },
    CharRange{ lo: 0xAB70, hi: 0xABEA }, CharRange{ lo: 0xAC00, hi: 0xD7A3 }, CharRange{ lo: 0xD7B0, hi: 0xD7C6 }, CharRange{ lo: 0xD7CB, hi: 0xD7FB },
    CharRange{ lo: 0xF900, hi: 0xFA6D }, CharRange{ lo: 0xFA70, hi: 0xFAD9 }, CharRange{ lo: 0xFB00, hi: 0xFB06 }, CharRange{ lo: 0xFB13, hi: 0xFB17 },
    CharRange{ lo: 0xFB1D, hi: 0xFB28 }, CharRange{ lo: 0xFB2A, hi: 0xFB36 }, CharRange{ lo: 0xFB38, hi: 0xFB3C }, CharRange{ lo: 0xFB3E, hi: 0xFB3E },
    CharRange{ lo: 0xFB40, hi: 0xFB41 }, CharRange{ lo: 0xFB43, hi: 0xFB44 }, CharRange{ lo: 0xFB46, hi: 0xFBB1 }, CharRange{ lo: 0xFBD3, hi: 0xFD3D },
    CharRange{ lo: 0xFD50, hi: 0xFD8F }, CharRange{ lo: 0xFD92, hi: 0xFDC7 }, CharRange{ lo: 0xFDF0, hi: 0xFDFB }, CharRange{ lo: 0xFE70, hi: 0xFE74 },
    CharRange{ lo: 0xFE76, hi: 0xFEFC }, CharRange{ lo: 0xFF21, hi: 0xFF3A }, CharRange{ lo: 0xFF41, hi: 0xFF5A }, CharRange{ lo: 0xFF66, hi: 0xFFBE },
    CharRange{ lo: 0xFFC2, hi: 0xFFC7 }, CharRange{ lo: 0xFFCA, hi: 0xFFCF }, CharRange{ lo: 0xFFD2, hi: 0xFFD7 }, CharRange{ lo: 0xFFDA, hi: 0xFFDC },
    CharRange{ lo: 0x10000, hi: 0x1000B }, CharRange{ lo: 0x1000D, hi: 0x10026 }, CharRange{ lo: 0x10028, hi: 0x1003A }, CharRange{ lo: 0x1003C, hi: 0x1003D },
    CharRange{ lo: 0x1003F, hi: 0x1004D }, CharRange{ lo: 0x10050, hi: 0x1005D }, CharRange{ lo: 0x10080, hi: 0x100FA }, CharRange{ lo: 0x10140, hi: 0x10174 },
    CharRange{ lo: 0x10280, hi: 0x1029C }, CharRange{ lo: 0x102A0, hi: 0x102D0 }, CharRange{ lo: 0x10300, hi: 0x1031F }, CharRange{ lo: 0x1032D, hi: 0x1034A },
    CharRange{ lo: 0x10350, hi: 0x1037A }, CharRange{ lo: 0x10380, hi: 0x1039D }, CharRange{ lo: 0x103A0, hi: 0x103C3 }, CharRange{ lo: 0x103C8, hi: 0x103CF },
    CharRange{ lo: 0x103D1, hi: 0x103D5 }, CharRange{ lo: 0x10400, hi: 0x1049D }, CharRange{ lo: 0x104B0, hi: 0x104D3 }, CharRange{ lo: 0x104D8, hi: 0x104FB },
    CharRange{ lo: 0x10500, hi: 0x10527 }, CharRange{ lo: 0x10530, hi: 0x10563 }, CharRange{ lo: 0x10570, hi: 0x1057A }, CharRange{ lo: 0x1057C, hi: 0x1058A },
    CharRange{ lo: 0x1058C, hi: 0x10592 }, CharRange{ lo: 0x10594, hi: 0x10595 }, CharRange{ lo: 0x10597, hi: 0x105A1 }, CharRange{ lo: 0x105A3, hi: 0x105B1 },
    CharRange{ lo: 0x105B3, hi: 0x105B9 }, CharRange{ lo: 0x105BB, hi: 0x105BC }, CharRange{ lo: 0x105C0, hi: 0x105F3 }, CharRange{ lo: 0x10600, hi: 0x10736 },
    CharRange{ lo: 0x10740, hi: 0x10755 }, CharRange{ lo: 0x10760, hi: 0x10767 }, CharRange{ lo: 0x10780, hi: 0x10785 }, CharRange{ lo: 0x10787, hi: 0x107B0 },
    CharRange{ lo: 0x107B2, hi: 0x107BF }, CharRange{ lo: 0x10800, hi: 0x10805 }, CharRange{ lo: 0x10808, hi: 0x10808 }, CharRange{ lo: 0x1080A, hi: 0x10835 },
    CharRange{ lo: 0x10837, hi: 0x10838 }, CharRange{ lo: 0x1083C, hi: 0x1083C }, CharRange{ lo: 0x1083F, hi: 0x10855 }, CharRange{ lo: 0x10860, hi: 0x10876 },
    CharRange{ lo: 0x10880, hi: 0x1089E }, CharRange{ lo: 0x108E0, hi: 0x108F2 }, CharRange{ lo: 0x108F4, hi: 0x108F5 }, CharRange{ lo: 0x10900, hi: 0x10915 },
    CharRange{ lo: 0x10920, hi: 0x10939 }, CharRange{ lo: 0x10940, hi: 0x10959 }, CharRange{ lo: 0x10980, hi: 0x109B7 }, CharRange{ lo: 0x109BE, hi: 0x109BF },
    CharRange{ lo: 0x10A00, hi: 0x10A03 }, CharRange{ lo: 0x10A05, hi: 0x10A06 }, CharRange{ lo: 0x10A0C, hi: 0x10A13 }, CharRange{ lo: 0x10A15, hi: 0x10A17 },
    CharRange{ lo: 0x10A19, hi: 0x10A35 }, CharRange{ lo: 0x10A60, hi: 0x10A7C }, CharRange{ lo: 0x10A80, hi: 0x10A9C }, CharRange{ lo: 0x10AC0, hi: 0x10AC7 },
    CharRange{ lo: 0x10AC9, hi: 0x10AE4 }, CharRange{ lo: 0x10B00, hi: 0x10B35 }, CharRange{ lo: 0x10B40, hi: 0x10B55 }, CharRange{ lo: 0x10B60, hi: 0x10B72 },
    CharRange{ lo: 0x10B80, hi: 0x10B91 }, CharRange{ lo: 0x10C00, hi: 0x10C48 }, CharRange{ lo: 0x10C80, hi: 0x10CB2 }, CharRange{ lo: 0x10CC0, hi: 0x10CF2 },
    CharRange{ lo: 0x10D00, hi: 0x10D27 }, CharRange{ lo: 0x10D4A, hi: 0x10D65 }, CharRange{ lo: 0x10D69, hi: 0x10D69 }, CharRange{ lo: 0x10D6F, hi: 0x10D85 },
    CharRange{ lo: 0x10E80, hi: 0x10EA9 }, CharRange{ lo: 0x10EAB, hi: 0x10EAC }, CharRange{ lo: 0x10EB0, hi: 0x10EB1 }, CharRange{ lo: 0x10EC2, hi: 0x10EC7 },
    CharRange{ lo: 0x10ECB, hi: 0x10ECD }, CharRange{ lo: 0x10ED9, hi: 0x10EEE }, CharRange{ lo: 0x10EF3, hi: 0x10EF3 }, CharRange{ lo: 0x10EF5, hi: 0x10EF5 },
    CharRange{ lo: 0x10EF7, hi: 0x10EF8 }, CharRange{ lo: 0x10EFA, hi: 0x10EFC }, CharRange{ lo: 0x10F00, hi: 0x10F1C }, CharRange{ lo: 0x10F27, hi: 0x10F27 },
    CharRange{ lo: 0x10F30, hi: 0x10F45 }, CharRange{ lo: 0x10F70, hi: 0x10F81 }, CharRange{ lo: 0x10FB0, hi: 0x10FC4 }, CharRange{ lo: 0x10FE0, hi: 0x10FF6 },
    CharRange{ lo: 0x11000, hi: 0x11045 }, CharRange{ lo: 0x11071, hi: 0x11075 }, CharRange{ lo: 0x11080, hi: 0x110B8 }, CharRange{ lo: 0x110C2, hi: 0x110C2 },
    CharRange{ lo: 0x110D0, hi: 0x110E8 }, CharRange{ lo: 0x11100, hi: 0x11132 }, CharRange{ lo: 0x11144, hi: 0x11147 }, CharRange{ lo: 0x11150, hi: 0x11172 },
    CharRange{ lo: 0x11176, hi: 0x11176 }, CharRange{ lo: 0x11180, hi: 0x111BF }, CharRange{ lo: 0x111C1, hi: 0x111C4 }, CharRange{ lo: 0x111CE, hi: 0x111CF },
    CharRange{ lo: 0x111DA, hi: 0x111DA }, CharRange{ lo: 0x111DC, hi: 0x111DC }, CharRange{ lo: 0x11200, hi: 0x11211 }, CharRange{ lo: 0x11213, hi: 0x11234 },
    CharRange{ lo: 0x11237, hi: 0x11237 }, CharRange{ lo: 0x1123E, hi: 0x11241 }, CharRange{ lo: 0x11280, hi: 0x11286 }, CharRange{ lo: 0x11288, hi: 0x11288 },
    CharRange{ lo: 0x1128A, hi: 0x1128D }, CharRange{ lo: 0x1128F, hi: 0x1129D }, CharRange{ lo: 0x1129F, hi: 0x112A8 }, CharRange{ lo: 0x112B0, hi: 0x112E8 },
    CharRange{ lo: 0x11300, hi: 0x11303 }, CharRange{ lo: 0x11305, hi: 0x1130C }, CharRange{ lo: 0x1130F, hi: 0x11310 }, CharRange{ lo: 0x11313, hi: 0x11328 },
    CharRange{ lo: 0x1132A, hi: 0x11330 }, CharRange{ lo: 0x11332, hi: 0x11333 }, CharRange{ lo: 0x11335, hi: 0x11339 }, CharRange{ lo: 0x1133D, hi: 0x11344 },
    CharRange{ lo: 0x11347, hi: 0x11348 }, CharRange{ lo: 0x1134B, hi: 0x1134C }, CharRange{ lo: 0x11350, hi: 0x11350 }, CharRange{ lo: 0x11357, hi: 0x11357 },
    CharRange{ lo: 0x1135D, hi: 0x11363 }, CharRange{ lo: 0x11380, hi: 0x11389 }, CharRange{ lo: 0x1138B, hi: 0x1138B }, CharRange{ lo: 0x1138E, hi: 0x1138E },
    CharRange{ lo: 0x11390, hi: 0x113B5 }, CharRange{ lo: 0x113B7, hi: 0x113C0 }, CharRange{ lo: 0x113C2, hi: 0x113C2 }, CharRange{ lo: 0x113C5, hi: 0x113C5 },
    CharRange{ lo: 0x113C7, hi: 0x113CA }, CharRange{ lo: 0x113CC, hi: 0x113CD }, CharRange{ lo: 0x113D1, hi: 0x113D1 }, CharRange{ lo: 0x113D3, hi: 0x113D3 },
    CharRange{ lo: 0x11400, hi: 0x11441 }, CharRange{ lo: 0x11443, hi: 0x11445 }, CharRange{ lo: 0x11447, hi: 0x1144A }, CharRange{ lo: 0x1145F, hi: 0x11461 },
    CharRange{ lo: 0x11480, hi: 0x114C1 }, CharRange{ lo: 0x114C4, hi: 0x114C5 }, CharRange{ lo: 0x114C7, hi: 0x114C7 }, CharRange{ lo: 0x11580, hi: 0x115B5 },
    CharRange{ lo: 0x115B8, hi: 0x115BE }, CharRange{ lo: 0x115D8, hi: 0x115DD }, CharRange{ lo: 0x11600, hi: 0x1163E }, CharRange{ lo: 0x11640, hi: 0x11640 },
    CharRange{ lo: 0x11644, hi: 0x11644 }, CharRange{ lo: 0x11680, hi: 0x116B5 }, CharRange{ lo: 0x116B8, hi: 0x116B8 }, CharRange{ lo: 0x11700, hi: 0x1171A },
    CharRange{ lo: 0x1171D, hi: 0x1172A }, CharRange{ lo: 0x11740, hi: 0x11746 }, CharRange{ lo: 0x11800, hi: 0x11838 }, CharRange{ lo: 0x118A0, hi: 0x118DF },
    CharRange{ lo: 0x118FF, hi: 0x11906 }, CharRange{ lo: 0x11909, hi: 0x11909 }, CharRange{ lo: 0x1190C, hi: 0x11913 }, CharRange{ lo: 0x11915, hi: 0x11916 },
    CharRange{ lo: 0x11918, hi: 0x11935 }, CharRange{ lo: 0x11937, hi: 0x11938 }, CharRange{ lo: 0x1193B, hi: 0x1193C }, CharRange{ lo: 0x1193F, hi: 0x11942 },
    CharRange{ lo: 0x119A0, hi: 0x119A7 }, CharRange{ lo: 0x119AA, hi: 0x119D7 }, CharRange{ lo: 0x119DA, hi: 0x119DF }, CharRange{ lo: 0x119E1, hi: 0x119E1 },
    CharRange{ lo: 0x119E3, hi: 0x119E4 }, CharRange{ lo: 0x11A00, hi: 0x11A32 }, CharRange{ lo: 0x11A35, hi: 0x11A3E }, CharRange{ lo: 0x11A50, hi: 0x11A97 },
    CharRange{ lo: 0x11A9D, hi: 0x11A9D }, CharRange{ lo: 0x11AB0, hi: 0x11AF8 }, CharRange{ lo: 0x11B0A, hi: 0x11B0A }, CharRange{ lo: 0x11B60, hi: 0x11B67 },
    CharRange{ lo: 0x11BC0, hi: 0x11BE0 }, CharRange{ lo: 0x11C00, hi: 0x11C08 }, CharRange{ lo: 0x11C0A, hi: 0x11C36 }, CharRange{ lo: 0x11C38, hi: 0x11C3E },
    CharRange{ lo: 0x11C40, hi: 0x11C40 }, CharRange{ lo: 0x11C72, hi: 0x11C8F }, CharRange{ lo: 0x11C92, hi: 0x11CA7 }, CharRange{ lo: 0x11CA9, hi: 0x11CB6 },
    CharRange{ lo: 0x11D00, hi: 0x11D06 }, CharRange{ lo: 0x11D08, hi: 0x11D09 }, CharRange{ lo: 0x11D0B, hi: 0x11D36 }, CharRange{ lo: 0x11D3A, hi: 0x11D3A },
    CharRange{ lo: 0x11D3C, hi: 0x11D3D }, CharRange{ lo: 0x11D3F, hi: 0x11D41 }, CharRange{ lo: 0x11D43, hi: 0x11D43 }, CharRange{ lo: 0x11D46, hi: 0x11D47 },
    CharRange{ lo: 0x11D60, hi: 0x11D65 }, CharRange{ lo: 0x11D67, hi: 0x11D68 }, CharRange{ lo: 0x11D6A, hi: 0x11D8E }, CharRange{ lo: 0x11D90, hi: 0x11D91 },
    CharRange{ lo: 0x11D93, hi: 0x11D96 }, CharRange{ lo: 0x11D98, hi: 0x11D98 }, CharRange{ lo: 0x11DB0, hi: 0x11DDB }, CharRange{ lo: 0x11DF0, hi: 0x11DF1 },
    CharRange{ lo: 0x11EE0, hi: 0x11EF6 }, CharRange{ lo: 0x11F00, hi: 0x11F10 }, CharRange{ lo: 0x11F12, hi: 0x11F3A }, CharRange{ lo: 0x11F3E, hi: 0x11F40 },
    CharRange{ lo: 0x11FB0, hi: 0x11FB0 }, CharRange{ lo: 0x12000, hi: 0x12399 }, CharRange{ lo: 0x12400, hi: 0x1246F }, CharRange{ lo: 0x12475, hi: 0x12543 },
    CharRange{ lo: 0x12550, hi: 0x12686 }, CharRange{ lo: 0x12F90, hi: 0x12FF0 }, CharRange{ lo: 0x13000, hi: 0x1342F }, CharRange{ lo: 0x13441, hi: 0x13446 },
    CharRange{ lo: 0x13460, hi: 0x143FA }, CharRange{ lo: 0x14400, hi: 0x14646 }, CharRange{ lo: 0x16100, hi: 0x1612E }, CharRange{ lo: 0x16800, hi: 0x16A38 },
    CharRange{ lo: 0x16A40, hi: 0x16A5E }, CharRange{ lo: 0x16A70, hi: 0x16ABE }, CharRange{ lo: 0x16AD0, hi: 0x16AED }, CharRange{ lo: 0x16B00, hi: 0x16B2F },
    CharRange{ lo: 0x16B40, hi: 0x16B43 }, CharRange{ lo: 0x16B63, hi: 0x16B77 }, CharRange{ lo: 0x16B7D, hi: 0x16B8F }, CharRange{ lo: 0x16D40, hi: 0x16D6C },
    CharRange{ lo: 0x16E40, hi: 0x16E7F }, CharRange{ lo: 0x16EA0, hi: 0x16EB8 }, CharRange{ lo: 0x16EBB, hi: 0x16ED3 }, CharRange{ lo: 0x16F00, hi: 0x16F4A },
    CharRange{ lo: 0x16F4F, hi: 0x16F87 }, CharRange{ lo: 0x16F8F, hi: 0x16F9F }, CharRange{ lo: 0x16FE0, hi: 0x16FE1 }, CharRange{ lo: 0x16FE3, hi: 0x16FE3 },
    CharRange{ lo: 0x16FF0, hi: 0x16FF6 }, CharRange{ lo: 0x17000, hi: 0x18CDA }, CharRange{ lo: 0x18CFF, hi: 0x18D20 }, CharRange{ lo: 0x18D80, hi: 0x18DF2 },
    CharRange{ lo: 0x18E00, hi: 0x19191 }, CharRange{ lo: 0x191A0, hi: 0x191D2 }, CharRange{ lo: 0x1AFF0, hi: 0x1AFF3 }, CharRange{ lo: 0x1AFF5, hi: 0x1AFFB },
    CharRange{ lo: 0x1AFFD, hi: 0x1AFFE }, CharRange{ lo: 0x1B000, hi: 0x1B128 }, CharRange{ lo: 0x1B132, hi: 0x1B132 }, CharRange{ lo: 0x1B150, hi: 0x1B152 },
    CharRange{ lo: 0x1B155, hi: 0x1B155 }, CharRange{ lo: 0x1B164, hi: 0x1B168 }, CharRange{ lo: 0x1B170, hi: 0x1B2FB }, CharRange{ lo: 0x1BC00, hi: 0x1BC6A },
    CharRange{ lo: 0x1BC70, hi: 0x1BC7C }, CharRange{ lo: 0x1BC80, hi: 0x1BC88 }, CharRange{ lo: 0x1BC90, hi: 0x1BC99 }, CharRange{ lo: 0x1BC9E, hi: 0x1BC9E },
    CharRange{ lo: 0x1D400, hi: 0x1D454 }, CharRange{ lo: 0x1D456, hi: 0x1D49C }, CharRange{ lo: 0x1D49E, hi: 0x1D49F }, CharRange{ lo: 0x1D4A2, hi: 0x1D4A2 },
    CharRange{ lo: 0x1D4A5, hi: 0x1D4A6 }, CharRange{ lo: 0x1D4A9, hi: 0x1D4AC }, CharRange{ lo: 0x1D4AE, hi: 0x1D4B9 }, CharRange{ lo: 0x1D4BB, hi: 0x1D4BB },
    CharRange{ lo: 0x1D4BD, hi: 0x1D4C3 }, CharRange{ lo: 0x1D4C5, hi: 0x1D505 }, CharRange{ lo: 0x1D507, hi: 0x1D50A }, CharRange{ lo: 0x1D50D, hi: 0x1D514 },
    CharRange{ lo: 0x1D516, hi: 0x1D51C }, CharRange{ lo: 0x1D51E, hi: 0x1D539 }, CharRange{ lo: 0x1D53B, hi: 0x1D53E }, CharRange{ lo: 0x1D540, hi: 0x1D544 },
    CharRange{ lo: 0x1D546, hi: 0x1D546 }, CharRange{ lo: 0x1D54A, hi: 0x1D550 }, CharRange{ lo: 0x1D552, hi: 0x1D6A6 }, CharRange{ lo: 0x1D6A8, hi: 0x1D6C0 },
    CharRange{ lo: 0x1D6C2, hi: 0x1D6DA }, CharRange{ lo: 0x1D6DC, hi: 0x1D6FA }, CharRange{ lo: 0x1D6FC, hi: 0x1D714 }, CharRange{ lo: 0x1D716, hi: 0x1D734 },
    CharRange{ lo: 0x1D736, hi: 0x1D74E }, CharRange{ lo: 0x1D750, hi: 0x1D76E }, CharRange{ lo: 0x1D770, hi: 0x1D788 }, CharRange{ lo: 0x1D78A, hi: 0x1D7A8 },
    CharRange{ lo: 0x1D7AA, hi: 0x1D7C2 }, CharRange{ lo: 0x1D7C4, hi: 0x1D7CB }, CharRange{ lo: 0x1DF00, hi: 0x1DF81 }, CharRange{ lo: 0x1DF90, hi: 0x1DF96 },
    CharRange{ lo: 0x1DFCD, hi: 0x1E006 }, CharRange{ lo: 0x1E008, hi: 0x1E018 }, CharRange{ lo: 0x1E01B, hi: 0x1E021 }, CharRange{ lo: 0x1E023, hi: 0x1E024 },
    CharRange{ lo: 0x1E026, hi: 0x1E02A }, CharRange{ lo: 0x1E030, hi: 0x1E06D }, CharRange{ lo: 0x1E08F, hi: 0x1E08F }, CharRange{ lo: 0x1E100, hi: 0x1E12C },
    CharRange{ lo: 0x1E137, hi: 0x1E13D }, CharRange{ lo: 0x1E14E, hi: 0x1E14E }, CharRange{ lo: 0x1E290, hi: 0x1E2AD }, CharRange{ lo: 0x1E2C0, hi: 0x1E2EB },
    CharRange{ lo: 0x1E4D0, hi: 0x1E4EB }, CharRange{ lo: 0x1E5D0, hi: 0x1E5ED }, CharRange{ lo: 0x1E5F0, hi: 0x1E5F0 }, CharRange{ lo: 0x1E6C0, hi: 0x1E6DE },
    CharRange{ lo: 0x1E6E0, hi: 0x1E6F5 }, CharRange{ lo: 0x1E6FE, hi: 0x1E6FF }, CharRange{ lo: 0x1E7E0, hi: 0x1E7E6 }, CharRange{ lo: 0x1E7E8, hi: 0x1E7EB },
    CharRange{ lo: 0x1E7ED, hi: 0x1E7EE }, CharRange{ lo: 0x1E7F0, hi: 0x1E7FE }, CharRange{ lo: 0x1E800, hi: 0x1E8C4 }, CharRange{ lo: 0x1E900, hi: 0x1E943 },
    CharRange{ lo: 0x1E947, hi: 0x1E947 }, CharRange{ lo: 0x1E94B, hi: 0x1E94B }, CharRange{ lo: 0x1EE00, hi: 0x1EE03 }, CharRange{ lo: 0x1EE05, hi: 0x1EE1F },
    CharRange{ lo: 0x1EE21, hi: 0x1EE22 }, CharRange{ lo: 0x1EE24, hi: 0x1EE24 }, CharRange{ lo: 0x1EE27, hi: 0x1EE27 }, CharRange{ lo: 0x1EE29, hi: 0x1EE32 },
    CharRange{ lo: 0x1EE34, hi: 0x1EE37 }, CharRange{ lo: 0x1EE39, hi: 0x1EE39 }, CharRange{ lo: 0x1EE3B, hi: 0x1EE3B }, CharRange{ lo: 0x1EE42, hi: 0x1EE42 },
    CharRange{ lo: 0x1EE47, hi: 0x1EE47 }, CharRange{ lo: 0x1EE49, hi: 0x1EE49 }, CharRange{ lo: 0x1EE4B, hi: 0x1EE4B }, CharRange{ lo: 0x1EE4D, hi: 0x1EE4F },
    CharRange{ lo: 0x1EE51, hi: 0x1EE52 }, CharRange{ lo: 0x1EE54, hi: 0x1EE54 }, CharRange{ lo: 0x1EE57, hi: 0x1EE57 }, CharRange{ lo: 0x1EE59, hi: 0x1EE59 },
    CharRange{ lo: 0x1EE5B, hi: 0x1EE5B }, CharRange{ lo: 0x1EE5D, hi: 0x1EE5D }, CharRange{ lo: 0x1EE5F, hi: 0x1EE5F }, CharRange{ lo: 0x1EE61, hi: 0x1EE62 },
    CharRange{ lo: 0x1EE64, hi: 0x1EE64 }, CharRange{ lo: 0x1EE67, hi: 0x1EE6A }, CharRange{ lo: 0x1EE6C, hi: 0x1EE72 }, CharRange{ lo: 0x1EE74, hi: 0x1EE77 },
    CharRange{ lo: 0x1EE79, hi: 0x1EE7C }, CharRange{ lo: 0x1EE7E, hi: 0x1EE7E }, CharRange{ lo: 0x1EE80, hi: 0x1EE89 }, CharRange{ lo: 0x1EE8B, hi: 0x1EE9B },
    CharRange{ lo: 0x1EEA1, hi: 0x1EEA3 }, CharRange{ lo: 0x1EEA5, hi: 0x1EEA9 }, CharRange{ lo: 0x1EEAB, hi: 0x1EEBB }, CharRange{ lo: 0x1F130, hi: 0x1F149 },
    CharRange{ lo: 0x1F150, hi: 0x1F169 }, CharRange{ lo: 0x1F170, hi: 0x1F189 }, CharRange{ lo: 0x20000, hi: 0x2A6DF }, CharRange{ lo: 0x2A700, hi: 0x2B81E },
    CharRange{ lo: 0x2B820, hi: 0x2CEAD }, CharRange{ lo: 0x2CEB0, hi: 0x2EBE0 }, CharRange{ lo: 0x2EBF0, hi: 0x2EE5D }, CharRange{ lo: 0x2F800, hi: 0x2FA1D },
    CharRange{ lo: 0x30000, hi: 0x3134A }, CharRange{ lo: 0x31350, hi: 0x33479 }, CharRange{ lo: 0x3D000, hi: 0x3FC3F },
];

/// Returns `true` if `c` has Unicode `DerivedCoreProperties=Alphabetic`.
pub fn derived_property_alphabetic(c: u32): bool {
    return bsearch_range_table(c, ALPHABETIC_TABLE[0..ALPHABETIC_TABLE.len]);
}

// ---------------------------------------------------------------------------
// `tables::is_incb_linker` (Unicode 18.0.0 Indic_Conjunct_Break=Linker)
// ---------------------------------------------------------------------------

/// Returns `true` if `c` has `Indic_Conjunct_Break=Linker` (Unicode 18.0.0, GB9c).
pub fn is_incb_linker(c: u32): bool {
    return c == 0x94D || c == 0x9CD || c == 0xACD || c == 0xB4D
        || c == 0xC4D || c == 0xD4D || c == 0x1039 || c == 0x17D2
        || c == 0x1A60 || c == 0x1B44 || c == 0x1BAB
        || (c >= 0x1CF5 && c <= 0x1CF6)
        || c == 0xA9C0 || c == 0xAAF6 || c == 0x10A3F || c == 0x11133
        || c == 0x113D0 || c == 0x1193E || c == 0x11A3A || c == 0x11A47
        || c == 0x11A99 || c == 0x11F42;
}

// ---------------------------------------------------------------------------
// `tables::grapheme` (Unicode 18.0.0 Grapheme_Cluster_Break)
// ---------------------------------------------------------------------------

/// UAX #29 Grapheme Cluster Break property category.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GraphemeCat: u8 {
    GC_Any = 0,
    GC_CR = 1,
    GC_Control = 2,
    GC_Extend = 3,
    GC_Extended_Pictographic = 4,
    GC_InCB_Consonant = 5,
    GC_L = 6,
    GC_LF = 7,
    GC_LV = 8,
    GC_LVT = 9,
    GC_Prepend = 10,
    GC_Regional_Indicator = 11,
    GC_SpacingMark = 12,
    GC_T = 13,
    GC_V = 14,
    GC_ZWJ = 15,
}

/// Table entry mapping `[lo, hi]` to a `GraphemeCat`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GraphemeCatEntry {
    pub lo: u32,
    pub hi: u32,
    pub cat: GraphemeCat,
}

/// Lookup result carrying cached `[lo, hi]` bounds and `GraphemeCat`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GraphemeCatRange {
    pub lo: u32,
    pub hi: u32,
    pub cat: GraphemeCat,
}

fn bsearch_grapheme_range_value_table(
    c: u32,
    r: []const GraphemeCatEntry,
    default_lower: u32,
    default_upper: u32,
): GraphemeCatRange {
    let lo: usize = 0;
    let hi: usize = r.len;
    while (lo < hi) {
        const mid: usize = lo + ((hi - lo) >> 1);
        const entry = r[mid];
        if (entry.lo <= c && c <= entry.hi) {
            return GraphemeCatRange{ lo: entry.lo, hi: entry.hi, cat: entry.cat };
        } else if (entry.hi < c) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const lower: u32 = if (lo > 0) r[lo - 1].hi + 1 else default_lower;
    const upper: u32 = if (lo < r.len) r[lo].lo - 1 else default_upper;
    return GraphemeCatRange{ lo: lower, hi: upper, cat: .GC_Any };
}

/// Look up the UAX #29 `GraphemeCat` and its containing range for codepoint `c`.
pub fn grapheme_category(c: u32): GraphemeCatRange {
    const lookup_interval: u32 = 0x80;
    const idx: usize = (c / lookup_interval) as usize;
    let range_lo: usize = 1620;
    let range_hi: usize = 1626;
    if (idx + 1 < GRAPHEME_CAT_LOOKUP.len) {
        range_lo = GRAPHEME_CAT_LOOKUP[idx] as usize;
        range_hi = (GRAPHEME_CAT_LOOKUP[idx + 1] as usize) + 1;
    }
    const lower: u32 = (idx as u32) * lookup_interval;
    const upper: u32 = lower + lookup_interval - 1;
    return bsearch_grapheme_range_value_table(c, GRAPHEME_CAT_TABLE[range_lo..range_hi], lower, upper);
}

const GRAPHEME_CAT_LOOKUP: [u16; 1024] = [
    0, 5, 9, 9, 9, 9, 9, 10, 10, 10, 11, 11, 16, 21, 26, 29,
    32, 37, 41, 56, 75, 85, 101, 119, 128, 141, 154, 167, 177, 181, 185, 192,
    197, 214, 221, 222, 224, 224, 224, 225, 225, 225, 225, 225, 225, 225, 225, 229,
    238, 241, 243, 251, 251, 265, 266, 275, 291, 295, 303, 303, 304, 304, 304, 304,
    304, 312, 313, 315, 317, 317, 317, 319, 322, 322, 323, 323, 327, 348, 365, 383,
    387, 387, 387, 388, 388, 388, 388, 392, 392, 392, 393, 394, 395, 395, 395, 395,
    395, 398, 399, 399, 399, 399, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401,
    401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 401, 403, 405, 405,
    405, 412, 417, 422, 437, 450, 461, 461, 469, 478, 488, 496, 506, 514, 524, 533,
    542, 552, 560, 570, 578, 588, 597, 606, 616, 624, 634, 642, 652, 661, 670, 680,
    688, 698, 706, 716, 725, 734, 744, 752, 762, 770, 780, 789, 798, 808, 816, 826,
    834, 844, 853, 862, 872, 880, 890, 898, 908, 917, 926, 936, 944, 954, 962, 972,
    981, 990, 1000, 1008, 1018, 1026, 1036, 1045, 1054, 1064, 1072, 1082, 1090, 1100, 1109, 1118,
    1128, 1136, 1146, 1154, 1164, 1173, 1182, 1192, 1200, 1210, 1218, 1228, 1237, 1246, 1256, 1264,
    1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269,
    1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269,
    1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269,
    1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269, 1269,
    1269, 1269, 1269, 1269, 1269, 1269, 1269, 1270, 1270, 1270, 1270, 1270, 1270, 1272, 1273, 1273,
    1275, 1275, 1275, 1275, 1276, 1276, 1277, 1278, 1278, 1278, 1278, 1278, 1278, 1278, 1278, 1278,
    1278, 1278, 1278, 1278, 1278, 1287, 1288, 1288, 1288, 1288, 1288, 1290, 1290, 1290, 1293, 1294,
    1295, 1301, 1310, 1319, 1329, 1335, 1338, 1352, 1368, 1375, 1386, 1386, 1394, 1400, 1405, 1411,
    1411, 1415, 1415, 1429, 1435, 1446, 1451, 1458, 1458, 1463, 1470, 1476, 1484, 1484, 1486, 1496,
    1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496,
    1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496,
    1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1496, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499, 1499,
    1499, 1499, 1499, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502, 1502,
    1502, 1502, 1502, 1502, 1502, 1502, 1503, 1504, 1504, 1504, 1504, 1506, 1506, 1506, 1506, 1507,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511,
    1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1511, 1513, 1513, 1513, 1513, 1513, 1513,
    1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513,
    1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1513, 1515,
    1515, 1515, 1515, 1519, 1522, 1526, 1527, 1527, 1527, 1527, 1527, 1527, 1527, 1527, 1527, 1527,
    1527, 1527, 1527, 1527, 1527, 1530, 1533, 1533, 1533, 1533, 1533, 1533, 1533, 1533, 1533, 1533,
    1533, 1538, 1539, 1540, 1540, 1540, 1542, 1542, 1542, 1542, 1543, 1543, 1544, 1544, 1548, 1548,
    1548, 1548, 1549, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550, 1550,
    1550, 1552, 1557, 1559, 1563, 1569, 1569, 1570, 1577, 1577, 1578, 1583, 1599, 1600, 1606, 1606,
    1607, 1610, 1615, 1617, 1618, 1619, 1620, 1620, 1620, 1620, 1620, 1620, 1620, 1620, 1620, 1620,
];

const GRAPHEME_CAT_TABLE: [GraphemeCatEntry; 1626] = [
    GraphemeCatEntry{ lo: 0x0, hi: 0x9, cat: .GC_Control }, GraphemeCatEntry{ lo: 0xA, hi: 0xA, cat: .GC_LF }, GraphemeCatEntry{ lo: 0xB, hi: 0xC, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0xD, hi: 0xD, cat: .GC_CR }, GraphemeCatEntry{ lo: 0xE, hi: 0x1F, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x7F, hi: 0x9F, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0xA9, hi: 0xA9, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0xAD, hi: 0xAD, cat: .GC_Control }, GraphemeCatEntry{ lo: 0xAE, hi: 0xAE, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x300, hi: 0x36F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x483, hi: 0x489, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x591, hi: 0x5BD, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x5BF, hi: 0x5BF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x5C1, hi: 0x5C2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x5C4, hi: 0x5C5, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x5C7, hi: 0x5C9, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x600, hi: 0x605, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x610, hi: 0x61A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x61C, hi: 0x61C, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x64B, hi: 0x65F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x670, hi: 0x670, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x6D6, hi: 0x6DC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x6DD, hi: 0x6DD, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x6DF, hi: 0x6E4, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x6E7, hi: 0x6E8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x6EA, hi: 0x6ED, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x70F, hi: 0x70F, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0x711, hi: 0x711, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x730, hi: 0x74A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x7A6, hi: 0x7B0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x7EB, hi: 0x7F3, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x7FD, hi: 0x7FD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x816, hi: 0x819, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x81B, hi: 0x823, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x825, hi: 0x827, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x829, hi: 0x82D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x859, hi: 0x85B, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x890, hi: 0x891, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x897, hi: 0x89F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x8CA, hi: 0x8E1, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x8E2, hi: 0x8E2, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x8E3, hi: 0x902, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x903, hi: 0x903, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x915, hi: 0x939, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x93A, hi: 0x93A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x93B, hi: 0x93B, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x93C, hi: 0x93C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x93E, hi: 0x940, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x941, hi: 0x948, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x949, hi: 0x94C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x94D, hi: 0x94D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x94E, hi: 0x94F, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x951, hi: 0x957, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x958, hi: 0x95F, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x962, hi: 0x963, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x978, hi: 0x97F, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x981, hi: 0x981, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x982, hi: 0x983, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x995, hi: 0x9A8, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x9AA, hi: 0x9B0, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x9B2, hi: 0x9B2, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x9B6, hi: 0x9B9, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x9BC, hi: 0x9BC, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x9BE, hi: 0x9BE, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x9BF, hi: 0x9C0, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x9C1, hi: 0x9C4, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x9C7, hi: 0x9C8, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x9CB, hi: 0x9CC, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x9CD, hi: 0x9CD, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x9D7, hi: 0x9D7, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x9DC, hi: 0x9DD, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x9DF, hi: 0x9DF, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x9E2, hi: 0x9E3, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x9F0, hi: 0x9F1, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x9FE, hi: 0x9FE, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA01, hi: 0xA02, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA03, hi: 0xA03, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA3C, hi: 0xA3C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA3E, hi: 0xA40, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA41, hi: 0xA42, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA47, hi: 0xA48, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA4B, hi: 0xA4D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA51, hi: 0xA51, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA70, hi: 0xA71, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA75, hi: 0xA75, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA81, hi: 0xA82, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA83, hi: 0xA83, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xA95, hi: 0xAA8, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAAA, hi: 0xAB0, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAB2, hi: 0xAB3, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xAB5, hi: 0xAB9, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xABC, hi: 0xABC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xABE, hi: 0xAC0, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xAC1, hi: 0xAC5, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAC7, hi: 0xAC8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAC9, hi: 0xAC9, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xACB, hi: 0xACC, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xACD, hi: 0xACD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAE2, hi: 0xAE3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xAF9, hi: 0xAF9, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAFA, hi: 0xAFF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xB01, hi: 0xB01, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xB02, hi: 0xB03, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xB15, hi: 0xB28, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xB2A, hi: 0xB30, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xB32, hi: 0xB33, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xB35, hi: 0xB39, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xB3C, hi: 0xB3C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xB3E, hi: 0xB3F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xB40, hi: 0xB40, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xB41, hi: 0xB44, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xB47, hi: 0xB48, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xB4B, hi: 0xB4C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xB4D, hi: 0xB4D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xB53, hi: 0xB57, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xB5C, hi: 0xB5D, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xB5F, hi: 0xB5F, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xB62, hi: 0xB63, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xB71, hi: 0xB71, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xB82, hi: 0xB82, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xBBE, hi: 0xBBE, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xBBF, hi: 0xBBF, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xBC0, hi: 0xBC0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xBC1, hi: 0xBC2, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xBC6, hi: 0xBC8, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xBCA, hi: 0xBCC, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xBCD, hi: 0xBCD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xBD7, hi: 0xBD7, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC00, hi: 0xC00, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xC01, hi: 0xC03, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xC04, hi: 0xC04, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC15, hi: 0xC28, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xC2A, hi: 0xC39, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xC3C, hi: 0xC3C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC3E, hi: 0xC40, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xC41, hi: 0xC44, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xC46, hi: 0xC48, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC4A, hi: 0xC4D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xC55, hi: 0xC56, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC58, hi: 0xC5A, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xC62, hi: 0xC63, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xC81, hi: 0xC81, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xC82, hi: 0xC83, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xCBC, hi: 0xCBC, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xCBE, hi: 0xCBE, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xCBF, hi: 0xCC0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xCC1, hi: 0xCC1, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xCC2, hi: 0xCC2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xCC3, hi: 0xCC4, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xCC6, hi: 0xCC8, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xCCA, hi: 0xCCD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xCD5, hi: 0xCD6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xCE2, hi: 0xCE3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xCF3, hi: 0xCF3, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xD00, hi: 0xD01, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD02, hi: 0xD03, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xD15, hi: 0xD3A, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xD3B, hi: 0xD3C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD3E, hi: 0xD3E, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xD3F, hi: 0xD40, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xD41, hi: 0xD44, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD46, hi: 0xD48, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xD4A, hi: 0xD4C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xD4D, hi: 0xD4D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD4E, hi: 0xD4E, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0xD57, hi: 0xD57, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD62, hi: 0xD63, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xD81, hi: 0xD81, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xD82, hi: 0xD83, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xDCA, hi: 0xDCA, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xDCF, hi: 0xDCF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xDD0, hi: 0xDD1, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xDD2, hi: 0xDD4, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xDD6, hi: 0xDD6, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xDD8, hi: 0xDDE, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xDDF, hi: 0xDDF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xDF2, hi: 0xDF3, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xE31, hi: 0xE31, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xE33, hi: 0xE33, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xE34, hi: 0xE3A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xE47, hi: 0xE4E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xEB1, hi: 0xEB1, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xEB3, hi: 0xEB3, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xEB4, hi: 0xEBC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xEC8, hi: 0xECE, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF18, hi: 0xF19, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xF35, hi: 0xF35, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF37, hi: 0xF37, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF39, hi: 0xF39, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xF3E, hi: 0xF3F, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xF71, hi: 0xF7E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF7F, hi: 0xF7F, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xF80, hi: 0xF84, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF86, hi: 0xF87, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xF8D, hi: 0xF97, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xF99, hi: 0xFBC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xFC6, hi: 0xFC6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1000, hi: 0x102A, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x102D, hi: 0x1030, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1031, hi: 0x1031, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1032, hi: 0x1037, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1039, hi: 0x103A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x103B, hi: 0x103C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x103D, hi: 0x103E, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x103F, hi: 0x103F, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1050, hi: 0x1055, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1056, hi: 0x1057, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1058, hi: 0x1059, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x105A, hi: 0x105D, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x105E, hi: 0x1060, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1061, hi: 0x1061, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1065, hi: 0x1066, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x106E, hi: 0x1070, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x1071, hi: 0x1074, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1075, hi: 0x1081, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1082, hi: 0x1082, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1084, hi: 0x1084, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1085, hi: 0x1086, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x108D, hi: 0x108D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x108E, hi: 0x108E, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x109D, hi: 0x109D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1100, hi: 0x115F, cat: .GC_L },
    GraphemeCatEntry{ lo: 0x1160, hi: 0x11A7, cat: .GC_V }, GraphemeCatEntry{ lo: 0x11A8, hi: 0x11FF, cat: .GC_T }, GraphemeCatEntry{ lo: 0x135D, hi: 0x135F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1712, hi: 0x1715, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1732, hi: 0x1734, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1752, hi: 0x1753, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1772, hi: 0x1773, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1780, hi: 0x17B3, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x17B4, hi: 0x17B5, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x17B6, hi: 0x17B6, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x17B7, hi: 0x17BD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x17BE, hi: 0x17C5, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x17C6, hi: 0x17C6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x17C7, hi: 0x17C8, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x17C9, hi: 0x17D3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x17DD, hi: 0x17DD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x180B, hi: 0x180D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x180E, hi: 0x180E, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0x180F, hi: 0x180F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1885, hi: 0x1886, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x18A9, hi: 0x18A9, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1920, hi: 0x1922, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1923, hi: 0x1926, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1927, hi: 0x1928, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1929, hi: 0x192B, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1930, hi: 0x1931, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1932, hi: 0x1932, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1933, hi: 0x1938, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1939, hi: 0x193B, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A17, hi: 0x1A18, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1A19, hi: 0x1A1A, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1A1B, hi: 0x1A1B, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A20, hi: 0x1A54, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x1A55, hi: 0x1A55, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1A56, hi: 0x1A56, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A57, hi: 0x1A57, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1A58, hi: 0x1A5E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A60, hi: 0x1A60, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A62, hi: 0x1A62, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1A65, hi: 0x1A6C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1A6D, hi: 0x1A72, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1A73, hi: 0x1A7C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1A7F, hi: 0x1A7F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1AB0, hi: 0x1AF0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1B00, hi: 0x1B03, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1B04, hi: 0x1B04, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1B0B, hi: 0x1B0C, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1B13, hi: 0x1B33, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x1B34, hi: 0x1B3D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1B3E, hi: 0x1B41, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1B42, hi: 0x1B44, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1B45, hi: 0x1B4C, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1B6B, hi: 0x1B73, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1B80, hi: 0x1B81, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1B82, hi: 0x1B82, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1B83, hi: 0x1BA0, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1BA1, hi: 0x1BA1, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1BA2, hi: 0x1BA5, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1BA6, hi: 0x1BA7, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1BA8, hi: 0x1BAD, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1BAE, hi: 0x1BAF, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1BBB, hi: 0x1BBD, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1BE6, hi: 0x1BE6, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1BE7, hi: 0x1BE7, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1BE8, hi: 0x1BE9, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1BEA, hi: 0x1BEC, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1BED, hi: 0x1BED, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1BEE, hi: 0x1BEE, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1BEF, hi: 0x1BF3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1C24, hi: 0x1C2B, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1C2C, hi: 0x1C33, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1C34, hi: 0x1C35, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1C36, hi: 0x1C37, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1CD0, hi: 0x1CD2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1CD4, hi: 0x1CE0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1CE1, hi: 0x1CE1, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1CE2, hi: 0x1CE8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1CED, hi: 0x1CED, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1CF4, hi: 0x1CF4, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1CF7, hi: 0x1CF7, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1CF8, hi: 0x1CF9, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1DC0, hi: 0x1DFF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x200B, hi: 0x200B, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x200C, hi: 0x200C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x200D, hi: 0x200D, cat: .GC_ZWJ }, GraphemeCatEntry{ lo: 0x200E, hi: 0x200F, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x2028, hi: 0x202E, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0x203C, hi: 0x203C, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2049, hi: 0x2049, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2060, hi: 0x206F, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0x20D0, hi: 0x20F0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x2122, hi: 0x2122, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2139, hi: 0x2139, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2194, hi: 0x2199, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x21A9, hi: 0x21AA, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x231A, hi: 0x231B, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2328, hi: 0x2328, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x23CF, hi: 0x23CF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x23E9, hi: 0x23F3, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x23F8, hi: 0x23FA, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x24C2, hi: 0x24C2, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x25AA, hi: 0x25AB, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x25B6, hi: 0x25B6, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x25C0, hi: 0x25C0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x25FB, hi: 0x25FE, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2600, hi: 0x2604, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x260E, hi: 0x260E, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2611, hi: 0x2611, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2614, hi: 0x2615, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2618, hi: 0x2618, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x261D, hi: 0x261D, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2620, hi: 0x2620, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2622, hi: 0x2623, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2626, hi: 0x2626, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x262A, hi: 0x262A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x262E, hi: 0x262F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2638, hi: 0x263A, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2640, hi: 0x2640, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2642, hi: 0x2642, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2648, hi: 0x2653, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x265F, hi: 0x2660, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2663, hi: 0x2663, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2665, hi: 0x2666, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2668, hi: 0x2668, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x267B, hi: 0x267B, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x267E, hi: 0x267F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2692, hi: 0x2697, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2699, hi: 0x2699, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x269B, hi: 0x269C, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x26A0, hi: 0x26A1, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26A7, hi: 0x26A7, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26AA, hi: 0x26AB, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x26B0, hi: 0x26B1, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26BD, hi: 0x26BE, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26C4, hi: 0x26C5, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x26C8, hi: 0x26C8, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26CE, hi: 0x26CF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26D1, hi: 0x26D1, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x26D3, hi: 0x26D4, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26E9, hi: 0x26EA, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26F0, hi: 0x26F5, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x26F7, hi: 0x26FA, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x26FD, hi: 0x26FD, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2702, hi: 0x2702, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2705, hi: 0x2705, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2708, hi: 0x270D, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x270F, hi: 0x270F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2712, hi: 0x2712, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2714, hi: 0x2714, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2716, hi: 0x2716, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x271D, hi: 0x271D, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2721, hi: 0x2721, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2728, hi: 0x2728, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2733, hi: 0x2734, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2744, hi: 0x2744, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2747, hi: 0x2747, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x274C, hi: 0x274C, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x274E, hi: 0x274E, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2753, hi: 0x2755, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2757, hi: 0x2757, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2763, hi: 0x2764, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2795, hi: 0x2797, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x27A1, hi: 0x27A1, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x27B0, hi: 0x27B0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x27BF, hi: 0x27BF, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2934, hi: 0x2935, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2B05, hi: 0x2B07, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2B1B, hi: 0x2B1C, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x2B50, hi: 0x2B50, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2B55, hi: 0x2B55, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x2CEF, hi: 0x2CF1, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x2D7F, hi: 0x2D7F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x2DE0, hi: 0x2DFF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x302A, hi: 0x302F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x3030, hi: 0x3030, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x303D, hi: 0x303D, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x3099, hi: 0x309A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x3297, hi: 0x3297, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x3299, hi: 0x3299, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0xA66F, hi: 0xA672, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA674, hi: 0xA67D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA69E, hi: 0xA69F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA6F0, hi: 0xA6F1, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA802, hi: 0xA802, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA806, hi: 0xA806, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA80B, hi: 0xA80B, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA823, hi: 0xA824, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA825, hi: 0xA826, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA827, hi: 0xA827, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xA82C, hi: 0xA82C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA880, hi: 0xA881, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA8B4, hi: 0xA8C3, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xA8C4, hi: 0xA8C5, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA8E0, hi: 0xA8F1, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA8FF, hi: 0xA8FF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA926, hi: 0xA92D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA947, hi: 0xA951, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA952, hi: 0xA952, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xA953, hi: 0xA953, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA960, hi: 0xA97C, cat: .GC_L }, GraphemeCatEntry{ lo: 0xA980, hi: 0xA982, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA983, hi: 0xA983, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA989, hi: 0xA98B, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xA98F, hi: 0xA9B2, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xA9B3, hi: 0xA9B3, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA9B4, hi: 0xA9B5, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA9B6, hi: 0xA9B9, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA9BA, hi: 0xA9BB, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xA9BC, hi: 0xA9BD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA9BE, hi: 0xA9BF, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xA9C0, hi: 0xA9C0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xA9E0, hi: 0xA9E4, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xA9E5, hi: 0xA9E5, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xA9E7, hi: 0xA9EF, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xA9FA, hi: 0xA9FE, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAA29, hi: 0xAA2E, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xAA2F, hi: 0xAA30, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xAA31, hi: 0xAA32, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAA33, hi: 0xAA34, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xAA35, hi: 0xAA36, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAA43, hi: 0xAA43, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAA4C, hi: 0xAA4C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xAA4D, hi: 0xAA4D, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xAA60, hi: 0xAA6F, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAA71, hi: 0xAA73, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xAA7A, hi: 0xAA7A, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0xAA7C, hi: 0xAA7C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAA7E, hi: 0xAA7F, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xAAB0, hi: 0xAAB0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAAB2, hi: 0xAAB4, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAAB7, hi: 0xAAB8, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xAABE, hi: 0xAABF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAAC1, hi: 0xAAC1, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAAE0, hi: 0xAAEA, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xAAEB, hi: 0xAAEB, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xAAEC, hi: 0xAAED, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAAEE, hi: 0xAAEF, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xAAF5, hi: 0xAAF5, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xAAF6, hi: 0xAAF6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xABC0, hi: 0xABDA, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0xABE3, hi: 0xABE4, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xABE5, hi: 0xABE5, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xABE6, hi: 0xABE7, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xABE8, hi: 0xABE8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xABE9, hi: 0xABEA, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0xABEC, hi: 0xABEC, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0xABED, hi: 0xABED, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xAC00, hi: 0xAC00, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAC01, hi: 0xAC1B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAC1C, hi: 0xAC1C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAC1D, hi: 0xAC37, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAC38, hi: 0xAC38, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAC39, hi: 0xAC53, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAC54, hi: 0xAC54, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAC55, hi: 0xAC6F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAC70, hi: 0xAC70, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAC71, hi: 0xAC8B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAC8C, hi: 0xAC8C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAC8D, hi: 0xACA7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xACA8, hi: 0xACA8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xACA9, hi: 0xACC3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xACC4, hi: 0xACC4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xACC5, hi: 0xACDF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xACE0, hi: 0xACE0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xACE1, hi: 0xACFB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xACFC, hi: 0xACFC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xACFD, hi: 0xAD17, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAD18, hi: 0xAD18, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAD19, hi: 0xAD33, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAD34, hi: 0xAD34, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAD35, hi: 0xAD4F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAD50, hi: 0xAD50, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAD51, hi: 0xAD6B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAD6C, hi: 0xAD6C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAD6D, hi: 0xAD87, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAD88, hi: 0xAD88, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAD89, hi: 0xADA3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xADA4, hi: 0xADA4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xADA5, hi: 0xADBF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xADC0, hi: 0xADC0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xADC1, hi: 0xADDB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xADDC, hi: 0xADDC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xADDD, hi: 0xADF7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xADF8, hi: 0xADF8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xADF9, hi: 0xAE13, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAE14, hi: 0xAE14, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAE15, hi: 0xAE2F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAE30, hi: 0xAE30, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAE31, hi: 0xAE4B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAE4C, hi: 0xAE4C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAE4D, hi: 0xAE67, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAE68, hi: 0xAE68, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAE69, hi: 0xAE83, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAE84, hi: 0xAE84, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAE85, hi: 0xAE9F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAEA0, hi: 0xAEA0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAEA1, hi: 0xAEBB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAEBC, hi: 0xAEBC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAEBD, hi: 0xAED7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAED8, hi: 0xAED8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAED9, hi: 0xAEF3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAEF4, hi: 0xAEF4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAEF5, hi: 0xAF0F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAF10, hi: 0xAF10, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAF11, hi: 0xAF2B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAF2C, hi: 0xAF2C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAF2D, hi: 0xAF47, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAF48, hi: 0xAF48, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAF49, hi: 0xAF63, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAF64, hi: 0xAF64, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAF65, hi: 0xAF7F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAF80, hi: 0xAF80, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAF81, hi: 0xAF9B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAF9C, hi: 0xAF9C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAF9D, hi: 0xAFB7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xAFB8, hi: 0xAFB8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAFB9, hi: 0xAFD3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAFD4, hi: 0xAFD4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xAFD5, hi: 0xAFEF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xAFF0, hi: 0xAFF0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xAFF1, hi: 0xB00B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB00C, hi: 0xB00C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB00D, hi: 0xB027, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB028, hi: 0xB028, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB029, hi: 0xB043, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB044, hi: 0xB044, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB045, hi: 0xB05F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB060, hi: 0xB060, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB061, hi: 0xB07B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB07C, hi: 0xB07C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB07D, hi: 0xB097, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB098, hi: 0xB098, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB099, hi: 0xB0B3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB0B4, hi: 0xB0B4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB0B5, hi: 0xB0CF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB0D0, hi: 0xB0D0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB0D1, hi: 0xB0EB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB0EC, hi: 0xB0EC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB0ED, hi: 0xB107, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB108, hi: 0xB108, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB109, hi: 0xB123, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB124, hi: 0xB124, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB125, hi: 0xB13F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB140, hi: 0xB140, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB141, hi: 0xB15B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB15C, hi: 0xB15C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB15D, hi: 0xB177, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB178, hi: 0xB178, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB179, hi: 0xB193, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB194, hi: 0xB194, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB195, hi: 0xB1AF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB1B0, hi: 0xB1B0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB1B1, hi: 0xB1CB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB1CC, hi: 0xB1CC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB1CD, hi: 0xB1E7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB1E8, hi: 0xB1E8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB1E9, hi: 0xB203, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB204, hi: 0xB204, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB205, hi: 0xB21F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB220, hi: 0xB220, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB221, hi: 0xB23B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB23C, hi: 0xB23C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB23D, hi: 0xB257, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB258, hi: 0xB258, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB259, hi: 0xB273, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB274, hi: 0xB274, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB275, hi: 0xB28F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB290, hi: 0xB290, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB291, hi: 0xB2AB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB2AC, hi: 0xB2AC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB2AD, hi: 0xB2C7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB2C8, hi: 0xB2C8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB2C9, hi: 0xB2E3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB2E4, hi: 0xB2E4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB2E5, hi: 0xB2FF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB300, hi: 0xB300, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB301, hi: 0xB31B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB31C, hi: 0xB31C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB31D, hi: 0xB337, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB338, hi: 0xB338, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB339, hi: 0xB353, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB354, hi: 0xB354, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB355, hi: 0xB36F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB370, hi: 0xB370, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB371, hi: 0xB38B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB38C, hi: 0xB38C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB38D, hi: 0xB3A7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB3A8, hi: 0xB3A8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB3A9, hi: 0xB3C3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB3C4, hi: 0xB3C4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB3C5, hi: 0xB3DF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB3E0, hi: 0xB3E0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB3E1, hi: 0xB3FB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB3FC, hi: 0xB3FC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB3FD, hi: 0xB417, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB418, hi: 0xB418, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB419, hi: 0xB433, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB434, hi: 0xB434, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB435, hi: 0xB44F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB450, hi: 0xB450, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB451, hi: 0xB46B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB46C, hi: 0xB46C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB46D, hi: 0xB487, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB488, hi: 0xB488, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB489, hi: 0xB4A3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB4A4, hi: 0xB4A4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB4A5, hi: 0xB4BF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB4C0, hi: 0xB4C0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB4C1, hi: 0xB4DB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB4DC, hi: 0xB4DC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB4DD, hi: 0xB4F7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB4F8, hi: 0xB4F8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB4F9, hi: 0xB513, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB514, hi: 0xB514, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB515, hi: 0xB52F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB530, hi: 0xB530, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB531, hi: 0xB54B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB54C, hi: 0xB54C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB54D, hi: 0xB567, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB568, hi: 0xB568, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB569, hi: 0xB583, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB584, hi: 0xB584, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB585, hi: 0xB59F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB5A0, hi: 0xB5A0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB5A1, hi: 0xB5BB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB5BC, hi: 0xB5BC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB5BD, hi: 0xB5D7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB5D8, hi: 0xB5D8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB5D9, hi: 0xB5F3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB5F4, hi: 0xB5F4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB5F5, hi: 0xB60F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB610, hi: 0xB610, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB611, hi: 0xB62B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB62C, hi: 0xB62C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB62D, hi: 0xB647, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB648, hi: 0xB648, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB649, hi: 0xB663, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB664, hi: 0xB664, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB665, hi: 0xB67F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB680, hi: 0xB680, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB681, hi: 0xB69B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB69C, hi: 0xB69C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB69D, hi: 0xB6B7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB6B8, hi: 0xB6B8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB6B9, hi: 0xB6D3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB6D4, hi: 0xB6D4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB6D5, hi: 0xB6EF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB6F0, hi: 0xB6F0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB6F1, hi: 0xB70B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB70C, hi: 0xB70C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB70D, hi: 0xB727, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB728, hi: 0xB728, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB729, hi: 0xB743, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB744, hi: 0xB744, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB745, hi: 0xB75F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB760, hi: 0xB760, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB761, hi: 0xB77B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB77C, hi: 0xB77C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB77D, hi: 0xB797, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB798, hi: 0xB798, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB799, hi: 0xB7B3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB7B4, hi: 0xB7B4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB7B5, hi: 0xB7CF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB7D0, hi: 0xB7D0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB7D1, hi: 0xB7EB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB7EC, hi: 0xB7EC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB7ED, hi: 0xB807, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB808, hi: 0xB808, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB809, hi: 0xB823, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB824, hi: 0xB824, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB825, hi: 0xB83F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB840, hi: 0xB840, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB841, hi: 0xB85B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB85C, hi: 0xB85C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB85D, hi: 0xB877, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB878, hi: 0xB878, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB879, hi: 0xB893, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB894, hi: 0xB894, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB895, hi: 0xB8AF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB8B0, hi: 0xB8B0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB8B1, hi: 0xB8CB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB8CC, hi: 0xB8CC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB8CD, hi: 0xB8E7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB8E8, hi: 0xB8E8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB8E9, hi: 0xB903, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB904, hi: 0xB904, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB905, hi: 0xB91F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB920, hi: 0xB920, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB921, hi: 0xB93B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB93C, hi: 0xB93C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB93D, hi: 0xB957, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB958, hi: 0xB958, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB959, hi: 0xB973, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB974, hi: 0xB974, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB975, hi: 0xB98F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB990, hi: 0xB990, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB991, hi: 0xB9AB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB9AC, hi: 0xB9AC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xB9AD, hi: 0xB9C7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xB9C8, hi: 0xB9C8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB9C9, hi: 0xB9E3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xB9E4, hi: 0xB9E4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xB9E5, hi: 0xB9FF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBA00, hi: 0xBA00, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBA01, hi: 0xBA1B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBA1C, hi: 0xBA1C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBA1D, hi: 0xBA37, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBA38, hi: 0xBA38, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBA39, hi: 0xBA53, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBA54, hi: 0xBA54, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBA55, hi: 0xBA6F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBA70, hi: 0xBA70, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBA71, hi: 0xBA8B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBA8C, hi: 0xBA8C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBA8D, hi: 0xBAA7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBAA8, hi: 0xBAA8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBAA9, hi: 0xBAC3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBAC4, hi: 0xBAC4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBAC5, hi: 0xBADF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBAE0, hi: 0xBAE0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBAE1, hi: 0xBAFB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBAFC, hi: 0xBAFC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBAFD, hi: 0xBB17, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBB18, hi: 0xBB18, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBB19, hi: 0xBB33, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBB34, hi: 0xBB34, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBB35, hi: 0xBB4F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBB50, hi: 0xBB50, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBB51, hi: 0xBB6B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBB6C, hi: 0xBB6C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBB6D, hi: 0xBB87, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBB88, hi: 0xBB88, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBB89, hi: 0xBBA3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBBA4, hi: 0xBBA4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBBA5, hi: 0xBBBF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBBC0, hi: 0xBBC0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBBC1, hi: 0xBBDB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBBDC, hi: 0xBBDC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBBDD, hi: 0xBBF7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBBF8, hi: 0xBBF8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBBF9, hi: 0xBC13, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBC14, hi: 0xBC14, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBC15, hi: 0xBC2F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBC30, hi: 0xBC30, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBC31, hi: 0xBC4B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBC4C, hi: 0xBC4C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBC4D, hi: 0xBC67, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBC68, hi: 0xBC68, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBC69, hi: 0xBC83, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBC84, hi: 0xBC84, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBC85, hi: 0xBC9F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBCA0, hi: 0xBCA0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBCA1, hi: 0xBCBB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBCBC, hi: 0xBCBC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBCBD, hi: 0xBCD7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBCD8, hi: 0xBCD8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBCD9, hi: 0xBCF3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBCF4, hi: 0xBCF4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBCF5, hi: 0xBD0F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBD10, hi: 0xBD10, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBD11, hi: 0xBD2B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBD2C, hi: 0xBD2C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBD2D, hi: 0xBD47, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBD48, hi: 0xBD48, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBD49, hi: 0xBD63, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBD64, hi: 0xBD64, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBD65, hi: 0xBD7F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBD80, hi: 0xBD80, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBD81, hi: 0xBD9B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBD9C, hi: 0xBD9C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBD9D, hi: 0xBDB7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBDB8, hi: 0xBDB8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBDB9, hi: 0xBDD3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBDD4, hi: 0xBDD4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBDD5, hi: 0xBDEF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBDF0, hi: 0xBDF0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBDF1, hi: 0xBE0B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBE0C, hi: 0xBE0C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBE0D, hi: 0xBE27, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBE28, hi: 0xBE28, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBE29, hi: 0xBE43, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBE44, hi: 0xBE44, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBE45, hi: 0xBE5F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBE60, hi: 0xBE60, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBE61, hi: 0xBE7B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBE7C, hi: 0xBE7C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBE7D, hi: 0xBE97, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBE98, hi: 0xBE98, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBE99, hi: 0xBEB3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBEB4, hi: 0xBEB4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBEB5, hi: 0xBECF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBED0, hi: 0xBED0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBED1, hi: 0xBEEB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBEEC, hi: 0xBEEC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBEED, hi: 0xBF07, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBF08, hi: 0xBF08, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBF09, hi: 0xBF23, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBF24, hi: 0xBF24, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBF25, hi: 0xBF3F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBF40, hi: 0xBF40, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBF41, hi: 0xBF5B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBF5C, hi: 0xBF5C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBF5D, hi: 0xBF77, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBF78, hi: 0xBF78, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBF79, hi: 0xBF93, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBF94, hi: 0xBF94, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBF95, hi: 0xBFAF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBFB0, hi: 0xBFB0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBFB1, hi: 0xBFCB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xBFCC, hi: 0xBFCC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xBFCD, hi: 0xBFE7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xBFE8, hi: 0xBFE8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xBFE9, hi: 0xC003, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC004, hi: 0xC004, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC005, hi: 0xC01F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC020, hi: 0xC020, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC021, hi: 0xC03B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC03C, hi: 0xC03C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC03D, hi: 0xC057, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC058, hi: 0xC058, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC059, hi: 0xC073, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC074, hi: 0xC074, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC075, hi: 0xC08F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC090, hi: 0xC090, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC091, hi: 0xC0AB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC0AC, hi: 0xC0AC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC0AD, hi: 0xC0C7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC0C8, hi: 0xC0C8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC0C9, hi: 0xC0E3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC0E4, hi: 0xC0E4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC0E5, hi: 0xC0FF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC100, hi: 0xC100, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC101, hi: 0xC11B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC11C, hi: 0xC11C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC11D, hi: 0xC137, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC138, hi: 0xC138, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC139, hi: 0xC153, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC154, hi: 0xC154, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC155, hi: 0xC16F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC170, hi: 0xC170, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC171, hi: 0xC18B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC18C, hi: 0xC18C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC18D, hi: 0xC1A7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC1A8, hi: 0xC1A8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC1A9, hi: 0xC1C3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC1C4, hi: 0xC1C4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC1C5, hi: 0xC1DF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC1E0, hi: 0xC1E0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC1E1, hi: 0xC1FB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC1FC, hi: 0xC1FC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC1FD, hi: 0xC217, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC218, hi: 0xC218, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC219, hi: 0xC233, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC234, hi: 0xC234, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC235, hi: 0xC24F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC250, hi: 0xC250, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC251, hi: 0xC26B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC26C, hi: 0xC26C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC26D, hi: 0xC287, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC288, hi: 0xC288, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC289, hi: 0xC2A3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC2A4, hi: 0xC2A4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC2A5, hi: 0xC2BF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC2C0, hi: 0xC2C0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC2C1, hi: 0xC2DB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC2DC, hi: 0xC2DC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC2DD, hi: 0xC2F7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC2F8, hi: 0xC2F8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC2F9, hi: 0xC313, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC314, hi: 0xC314, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC315, hi: 0xC32F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC330, hi: 0xC330, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC331, hi: 0xC34B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC34C, hi: 0xC34C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC34D, hi: 0xC367, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC368, hi: 0xC368, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC369, hi: 0xC383, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC384, hi: 0xC384, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC385, hi: 0xC39F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC3A0, hi: 0xC3A0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC3A1, hi: 0xC3BB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC3BC, hi: 0xC3BC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC3BD, hi: 0xC3D7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC3D8, hi: 0xC3D8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC3D9, hi: 0xC3F3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC3F4, hi: 0xC3F4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC3F5, hi: 0xC40F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC410, hi: 0xC410, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC411, hi: 0xC42B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC42C, hi: 0xC42C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC42D, hi: 0xC447, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC448, hi: 0xC448, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC449, hi: 0xC463, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC464, hi: 0xC464, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC465, hi: 0xC47F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC480, hi: 0xC480, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC481, hi: 0xC49B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC49C, hi: 0xC49C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC49D, hi: 0xC4B7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC4B8, hi: 0xC4B8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC4B9, hi: 0xC4D3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC4D4, hi: 0xC4D4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC4D5, hi: 0xC4EF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC4F0, hi: 0xC4F0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC4F1, hi: 0xC50B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC50C, hi: 0xC50C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC50D, hi: 0xC527, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC528, hi: 0xC528, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC529, hi: 0xC543, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC544, hi: 0xC544, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC545, hi: 0xC55F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC560, hi: 0xC560, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC561, hi: 0xC57B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC57C, hi: 0xC57C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC57D, hi: 0xC597, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC598, hi: 0xC598, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC599, hi: 0xC5B3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC5B4, hi: 0xC5B4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC5B5, hi: 0xC5CF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC5D0, hi: 0xC5D0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC5D1, hi: 0xC5EB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC5EC, hi: 0xC5EC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC5ED, hi: 0xC607, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC608, hi: 0xC608, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC609, hi: 0xC623, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC624, hi: 0xC624, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC625, hi: 0xC63F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC640, hi: 0xC640, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC641, hi: 0xC65B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC65C, hi: 0xC65C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC65D, hi: 0xC677, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC678, hi: 0xC678, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC679, hi: 0xC693, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC694, hi: 0xC694, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC695, hi: 0xC6AF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC6B0, hi: 0xC6B0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC6B1, hi: 0xC6CB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC6CC, hi: 0xC6CC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC6CD, hi: 0xC6E7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC6E8, hi: 0xC6E8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC6E9, hi: 0xC703, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC704, hi: 0xC704, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC705, hi: 0xC71F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC720, hi: 0xC720, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC721, hi: 0xC73B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC73C, hi: 0xC73C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC73D, hi: 0xC757, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC758, hi: 0xC758, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC759, hi: 0xC773, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC774, hi: 0xC774, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC775, hi: 0xC78F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC790, hi: 0xC790, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC791, hi: 0xC7AB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC7AC, hi: 0xC7AC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC7AD, hi: 0xC7C7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC7C8, hi: 0xC7C8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC7C9, hi: 0xC7E3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC7E4, hi: 0xC7E4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC7E5, hi: 0xC7FF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC800, hi: 0xC800, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC801, hi: 0xC81B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC81C, hi: 0xC81C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC81D, hi: 0xC837, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC838, hi: 0xC838, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC839, hi: 0xC853, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC854, hi: 0xC854, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC855, hi: 0xC86F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC870, hi: 0xC870, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC871, hi: 0xC88B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC88C, hi: 0xC88C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC88D, hi: 0xC8A7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC8A8, hi: 0xC8A8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC8A9, hi: 0xC8C3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC8C4, hi: 0xC8C4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC8C5, hi: 0xC8DF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC8E0, hi: 0xC8E0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC8E1, hi: 0xC8FB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC8FC, hi: 0xC8FC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC8FD, hi: 0xC917, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC918, hi: 0xC918, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC919, hi: 0xC933, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC934, hi: 0xC934, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC935, hi: 0xC94F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC950, hi: 0xC950, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC951, hi: 0xC96B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC96C, hi: 0xC96C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC96D, hi: 0xC987, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC988, hi: 0xC988, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC989, hi: 0xC9A3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC9A4, hi: 0xC9A4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC9A5, hi: 0xC9BF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC9C0, hi: 0xC9C0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xC9C1, hi: 0xC9DB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xC9DC, hi: 0xC9DC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC9DD, hi: 0xC9F7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xC9F8, hi: 0xC9F8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xC9F9, hi: 0xCA13, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCA14, hi: 0xCA14, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCA15, hi: 0xCA2F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCA30, hi: 0xCA30, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCA31, hi: 0xCA4B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCA4C, hi: 0xCA4C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCA4D, hi: 0xCA67, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCA68, hi: 0xCA68, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCA69, hi: 0xCA83, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCA84, hi: 0xCA84, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCA85, hi: 0xCA9F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCAA0, hi: 0xCAA0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCAA1, hi: 0xCABB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCABC, hi: 0xCABC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCABD, hi: 0xCAD7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCAD8, hi: 0xCAD8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCAD9, hi: 0xCAF3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCAF4, hi: 0xCAF4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCAF5, hi: 0xCB0F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCB10, hi: 0xCB10, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCB11, hi: 0xCB2B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCB2C, hi: 0xCB2C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCB2D, hi: 0xCB47, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCB48, hi: 0xCB48, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCB49, hi: 0xCB63, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCB64, hi: 0xCB64, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCB65, hi: 0xCB7F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCB80, hi: 0xCB80, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCB81, hi: 0xCB9B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCB9C, hi: 0xCB9C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCB9D, hi: 0xCBB7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCBB8, hi: 0xCBB8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCBB9, hi: 0xCBD3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCBD4, hi: 0xCBD4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCBD5, hi: 0xCBEF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCBF0, hi: 0xCBF0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCBF1, hi: 0xCC0B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCC0C, hi: 0xCC0C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCC0D, hi: 0xCC27, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCC28, hi: 0xCC28, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCC29, hi: 0xCC43, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCC44, hi: 0xCC44, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCC45, hi: 0xCC5F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCC60, hi: 0xCC60, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCC61, hi: 0xCC7B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCC7C, hi: 0xCC7C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCC7D, hi: 0xCC97, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCC98, hi: 0xCC98, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCC99, hi: 0xCCB3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCCB4, hi: 0xCCB4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCCB5, hi: 0xCCCF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCCD0, hi: 0xCCD0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCCD1, hi: 0xCCEB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCCEC, hi: 0xCCEC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCCED, hi: 0xCD07, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCD08, hi: 0xCD08, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCD09, hi: 0xCD23, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCD24, hi: 0xCD24, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCD25, hi: 0xCD3F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCD40, hi: 0xCD40, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCD41, hi: 0xCD5B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCD5C, hi: 0xCD5C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCD5D, hi: 0xCD77, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCD78, hi: 0xCD78, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCD79, hi: 0xCD93, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCD94, hi: 0xCD94, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCD95, hi: 0xCDAF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCDB0, hi: 0xCDB0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCDB1, hi: 0xCDCB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCDCC, hi: 0xCDCC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCDCD, hi: 0xCDE7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCDE8, hi: 0xCDE8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCDE9, hi: 0xCE03, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCE04, hi: 0xCE04, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCE05, hi: 0xCE1F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCE20, hi: 0xCE20, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCE21, hi: 0xCE3B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCE3C, hi: 0xCE3C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCE3D, hi: 0xCE57, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCE58, hi: 0xCE58, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCE59, hi: 0xCE73, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCE74, hi: 0xCE74, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCE75, hi: 0xCE8F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCE90, hi: 0xCE90, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCE91, hi: 0xCEAB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCEAC, hi: 0xCEAC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCEAD, hi: 0xCEC7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCEC8, hi: 0xCEC8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCEC9, hi: 0xCEE3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCEE4, hi: 0xCEE4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCEE5, hi: 0xCEFF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCF00, hi: 0xCF00, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCF01, hi: 0xCF1B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCF1C, hi: 0xCF1C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCF1D, hi: 0xCF37, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCF38, hi: 0xCF38, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCF39, hi: 0xCF53, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCF54, hi: 0xCF54, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCF55, hi: 0xCF6F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCF70, hi: 0xCF70, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCF71, hi: 0xCF8B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCF8C, hi: 0xCF8C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCF8D, hi: 0xCFA7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCFA8, hi: 0xCFA8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCFA9, hi: 0xCFC3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCFC4, hi: 0xCFC4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCFC5, hi: 0xCFDF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xCFE0, hi: 0xCFE0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xCFE1, hi: 0xCFFB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xCFFC, hi: 0xCFFC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xCFFD, hi: 0xD017, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD018, hi: 0xD018, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD019, hi: 0xD033, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD034, hi: 0xD034, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD035, hi: 0xD04F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD050, hi: 0xD050, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD051, hi: 0xD06B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD06C, hi: 0xD06C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD06D, hi: 0xD087, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD088, hi: 0xD088, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD089, hi: 0xD0A3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD0A4, hi: 0xD0A4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD0A5, hi: 0xD0BF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD0C0, hi: 0xD0C0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD0C1, hi: 0xD0DB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD0DC, hi: 0xD0DC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD0DD, hi: 0xD0F7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD0F8, hi: 0xD0F8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD0F9, hi: 0xD113, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD114, hi: 0xD114, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD115, hi: 0xD12F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD130, hi: 0xD130, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD131, hi: 0xD14B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD14C, hi: 0xD14C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD14D, hi: 0xD167, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD168, hi: 0xD168, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD169, hi: 0xD183, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD184, hi: 0xD184, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD185, hi: 0xD19F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD1A0, hi: 0xD1A0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD1A1, hi: 0xD1BB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD1BC, hi: 0xD1BC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD1BD, hi: 0xD1D7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD1D8, hi: 0xD1D8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD1D9, hi: 0xD1F3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD1F4, hi: 0xD1F4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD1F5, hi: 0xD20F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD210, hi: 0xD210, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD211, hi: 0xD22B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD22C, hi: 0xD22C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD22D, hi: 0xD247, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD248, hi: 0xD248, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD249, hi: 0xD263, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD264, hi: 0xD264, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD265, hi: 0xD27F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD280, hi: 0xD280, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD281, hi: 0xD29B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD29C, hi: 0xD29C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD29D, hi: 0xD2B7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD2B8, hi: 0xD2B8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD2B9, hi: 0xD2D3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD2D4, hi: 0xD2D4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD2D5, hi: 0xD2EF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD2F0, hi: 0xD2F0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD2F1, hi: 0xD30B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD30C, hi: 0xD30C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD30D, hi: 0xD327, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD328, hi: 0xD328, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD329, hi: 0xD343, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD344, hi: 0xD344, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD345, hi: 0xD35F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD360, hi: 0xD360, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD361, hi: 0xD37B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD37C, hi: 0xD37C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD37D, hi: 0xD397, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD398, hi: 0xD398, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD399, hi: 0xD3B3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD3B4, hi: 0xD3B4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD3B5, hi: 0xD3CF, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD3D0, hi: 0xD3D0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD3D1, hi: 0xD3EB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD3EC, hi: 0xD3EC, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD3ED, hi: 0xD407, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD408, hi: 0xD408, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD409, hi: 0xD423, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD424, hi: 0xD424, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD425, hi: 0xD43F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD440, hi: 0xD440, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD441, hi: 0xD45B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD45C, hi: 0xD45C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD45D, hi: 0xD477, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD478, hi: 0xD478, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD479, hi: 0xD493, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD494, hi: 0xD494, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD495, hi: 0xD4AF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD4B0, hi: 0xD4B0, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD4B1, hi: 0xD4CB, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD4CC, hi: 0xD4CC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD4CD, hi: 0xD4E7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD4E8, hi: 0xD4E8, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD4E9, hi: 0xD503, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD504, hi: 0xD504, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD505, hi: 0xD51F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD520, hi: 0xD520, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD521, hi: 0xD53B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD53C, hi: 0xD53C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD53D, hi: 0xD557, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD558, hi: 0xD558, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD559, hi: 0xD573, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD574, hi: 0xD574, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD575, hi: 0xD58F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD590, hi: 0xD590, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD591, hi: 0xD5AB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD5AC, hi: 0xD5AC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD5AD, hi: 0xD5C7, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD5C8, hi: 0xD5C8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD5C9, hi: 0xD5E3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD5E4, hi: 0xD5E4, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD5E5, hi: 0xD5FF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD600, hi: 0xD600, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD601, hi: 0xD61B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD61C, hi: 0xD61C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD61D, hi: 0xD637, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD638, hi: 0xD638, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD639, hi: 0xD653, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD654, hi: 0xD654, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD655, hi: 0xD66F, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD670, hi: 0xD670, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD671, hi: 0xD68B, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD68C, hi: 0xD68C, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD68D, hi: 0xD6A7, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD6A8, hi: 0xD6A8, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD6A9, hi: 0xD6C3, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD6C4, hi: 0xD6C4, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD6C5, hi: 0xD6DF, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD6E0, hi: 0xD6E0, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD6E1, hi: 0xD6FB, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD6FC, hi: 0xD6FC, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD6FD, hi: 0xD717, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD718, hi: 0xD718, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD719, hi: 0xD733, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD734, hi: 0xD734, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD735, hi: 0xD74F, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD750, hi: 0xD750, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD751, hi: 0xD76B, cat: .GC_LVT },
    GraphemeCatEntry{ lo: 0xD76C, hi: 0xD76C, cat: .GC_LV }, GraphemeCatEntry{ lo: 0xD76D, hi: 0xD787, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD788, hi: 0xD788, cat: .GC_LV },
    GraphemeCatEntry{ lo: 0xD789, hi: 0xD7A3, cat: .GC_LVT }, GraphemeCatEntry{ lo: 0xD7B0, hi: 0xD7C6, cat: .GC_V }, GraphemeCatEntry{ lo: 0xD7CB, hi: 0xD7FB, cat: .GC_T },
    GraphemeCatEntry{ lo: 0xFB1E, hi: 0xFB1E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xFE00, hi: 0xFE0F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xFE20, hi: 0xFE2F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xFEFF, hi: 0xFEFF, cat: .GC_Control }, GraphemeCatEntry{ lo: 0xFF9E, hi: 0xFF9F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xFFF0, hi: 0xFFFB, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0x101FD, hi: 0x101FD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x102E0, hi: 0x102E0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10376, hi: 0x1037A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x10A00, hi: 0x10A00, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x10A01, hi: 0x10A03, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10A05, hi: 0x10A06, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x10A0C, hi: 0x10A0F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10A10, hi: 0x10A13, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x10A15, hi: 0x10A17, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x10A19, hi: 0x10A35, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x10A38, hi: 0x10A3A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10A3F, hi: 0x10A3F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x10AE5, hi: 0x10AE6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10D24, hi: 0x10D27, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10D69, hi: 0x10D6D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x10EAB, hi: 0x10EAC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10ECB, hi: 0x10ECF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10EF0, hi: 0x10EFF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x10F46, hi: 0x10F50, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x10F82, hi: 0x10F85, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11000, hi: 0x11000, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11001, hi: 0x11001, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11002, hi: 0x11002, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11038, hi: 0x11046, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11070, hi: 0x11070, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11073, hi: 0x11074, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1107F, hi: 0x11081, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11082, hi: 0x11082, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x110B0, hi: 0x110B2, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x110B3, hi: 0x110B6, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x110B7, hi: 0x110B8, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x110B9, hi: 0x110BA, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x110BD, hi: 0x110BD, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0x110C2, hi: 0x110C2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x110CD, hi: 0x110CD, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x11100, hi: 0x11102, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11103, hi: 0x11126, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11127, hi: 0x1112B, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1112C, hi: 0x1112C, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1112D, hi: 0x11134, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11144, hi: 0x11144, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11145, hi: 0x11146, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11147, hi: 0x11147, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11173, hi: 0x11173, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11180, hi: 0x11181, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11182, hi: 0x11182, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x111B3, hi: 0x111B5, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x111B6, hi: 0x111BE, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x111BF, hi: 0x111BF, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x111C0, hi: 0x111C0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x111C2, hi: 0x111C3, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0x111C9, hi: 0x111CC, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x111CE, hi: 0x111CE, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x111CF, hi: 0x111CF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1122C, hi: 0x1122E, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1122F, hi: 0x11231, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11232, hi: 0x11233, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11234, hi: 0x11237, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1123E, hi: 0x1123E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11241, hi: 0x11241, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x112DF, hi: 0x112DF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x112E0, hi: 0x112E2, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x112E3, hi: 0x112EA, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11300, hi: 0x11301, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11302, hi: 0x11303, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1133B, hi: 0x1133C, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1133E, hi: 0x1133E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1133F, hi: 0x1133F, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11340, hi: 0x11340, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11341, hi: 0x11344, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11347, hi: 0x11348, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1134B, hi: 0x1134C, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1134D, hi: 0x1134D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11357, hi: 0x11357, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11362, hi: 0x11363, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11366, hi: 0x1136C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11370, hi: 0x11374, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11380, hi: 0x11389, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x1138B, hi: 0x1138B, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1138E, hi: 0x1138E, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11390, hi: 0x113B5, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x113B8, hi: 0x113B8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x113B9, hi: 0x113BA, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x113BB, hi: 0x113C0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x113C2, hi: 0x113C2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x113C5, hi: 0x113C5, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x113C7, hi: 0x113C9, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x113CA, hi: 0x113CA, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x113CC, hi: 0x113CD, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x113CE, hi: 0x113D0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x113D1, hi: 0x113D1, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x113D2, hi: 0x113D2, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x113E1, hi: 0x113E2, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11435, hi: 0x11437, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11438, hi: 0x1143F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11440, hi: 0x11441, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11442, hi: 0x11444, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11445, hi: 0x11445, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11446, hi: 0x11446, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1145E, hi: 0x1145E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x114B0, hi: 0x114B0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x114B1, hi: 0x114B2, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x114B3, hi: 0x114B8, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x114B9, hi: 0x114B9, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x114BA, hi: 0x114BA, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x114BB, hi: 0x114BC, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x114BD, hi: 0x114BD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x114BE, hi: 0x114BE, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x114BF, hi: 0x114C0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x114C1, hi: 0x114C1, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x114C2, hi: 0x114C3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x115AF, hi: 0x115AF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x115B0, hi: 0x115B1, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x115B2, hi: 0x115B5, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x115B8, hi: 0x115BB, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x115BC, hi: 0x115BD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x115BE, hi: 0x115BE, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x115BF, hi: 0x115C0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x115DC, hi: 0x115DD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11630, hi: 0x11632, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11633, hi: 0x1163A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1163B, hi: 0x1163C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1163D, hi: 0x1163D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1163E, hi: 0x1163E, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1163F, hi: 0x11640, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x116AB, hi: 0x116AB, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x116AC, hi: 0x116AC, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x116AD, hi: 0x116AD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x116AE, hi: 0x116AF, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x116B0, hi: 0x116B7, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1171D, hi: 0x1171D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1171E, hi: 0x1171E, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x1171F, hi: 0x1171F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11722, hi: 0x11725, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11726, hi: 0x11726, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11727, hi: 0x1172B, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1182C, hi: 0x1182E, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1182F, hi: 0x11837, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11838, hi: 0x11838, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11839, hi: 0x1183A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11900, hi: 0x11906, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x11909, hi: 0x11909, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x1190C, hi: 0x11913, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11915, hi: 0x11916, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x11918, hi: 0x1192F, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11930, hi: 0x11930, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11931, hi: 0x11935, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11937, hi: 0x11938, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1193B, hi: 0x1193E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1193F, hi: 0x1193F, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0x11940, hi: 0x11940, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11941, hi: 0x11941, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x11942, hi: 0x11942, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11943, hi: 0x11943, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x119D1, hi: 0x119D3, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x119D4, hi: 0x119D7, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x119DA, hi: 0x119DB, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x119DC, hi: 0x119DF, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x119E0, hi: 0x119E0, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x119E4, hi: 0x119E4, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11A00, hi: 0x11A00, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11A01, hi: 0x11A0A, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11A0B, hi: 0x11A32, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11A33, hi: 0x11A38, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11A39, hi: 0x11A39, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11A3B, hi: 0x11A3E, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11A47, hi: 0x11A47, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11A50, hi: 0x11A50, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x11A51, hi: 0x11A56, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11A57, hi: 0x11A58, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11A59, hi: 0x11A5B, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11A5C, hi: 0x11A83, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11A84, hi: 0x11A89, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x11A8A, hi: 0x11A96, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11A97, hi: 0x11A97, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11A98, hi: 0x11A99, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11B0A, hi: 0x11B0A, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x11B60, hi: 0x11B60, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11B61, hi: 0x11B61, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11B62, hi: 0x11B64, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11B65, hi: 0x11B65, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11B66, hi: 0x11B66, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11B67, hi: 0x11B67, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11C2F, hi: 0x11C2F, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11C30, hi: 0x11C36, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11C38, hi: 0x11C3D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11C3E, hi: 0x11C3E, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11C3F, hi: 0x11C3F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11C92, hi: 0x11CA7, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11CA9, hi: 0x11CA9, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11CAA, hi: 0x11CB0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11CB1, hi: 0x11CB1, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11CB2, hi: 0x11CB3, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11CB4, hi: 0x11CB4, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11CB5, hi: 0x11CB6, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11D31, hi: 0x11D36, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11D3A, hi: 0x11D3A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11D3C, hi: 0x11D3D, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11D3F, hi: 0x11D45, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11D46, hi: 0x11D46, cat: .GC_Prepend }, GraphemeCatEntry{ lo: 0x11D47, hi: 0x11D47, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11D8A, hi: 0x11D8E, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11D90, hi: 0x11D91, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11D93, hi: 0x11D94, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11D95, hi: 0x11D95, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11D96, hi: 0x11D96, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11D97, hi: 0x11D97, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11DF0, hi: 0x11DF0, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11DF1, hi: 0x11DF1, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11EF3, hi: 0x11EF4, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x11EF5, hi: 0x11EF6, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11F00, hi: 0x11F01, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11F02, hi: 0x11F02, cat: .GC_Prepend },
    GraphemeCatEntry{ lo: 0x11F03, hi: 0x11F03, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11F04, hi: 0x11F10, cat: .GC_InCB_Consonant }, GraphemeCatEntry{ lo: 0x11F12, hi: 0x11F33, cat: .GC_InCB_Consonant },
    GraphemeCatEntry{ lo: 0x11F34, hi: 0x11F35, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x11F36, hi: 0x11F3A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11F3E, hi: 0x11F3F, cat: .GC_SpacingMark },
    GraphemeCatEntry{ lo: 0x11F40, hi: 0x11F42, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x11F5A, hi: 0x11F5A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x13430, hi: 0x1343F, cat: .GC_Control },
    GraphemeCatEntry{ lo: 0x13440, hi: 0x13440, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x13447, hi: 0x13455, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1611E, hi: 0x16129, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1612A, hi: 0x1612C, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x1612D, hi: 0x1612F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x16AF0, hi: 0x16AF4, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x16B30, hi: 0x16B36, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x16D63, hi: 0x16D63, cat: .GC_V }, GraphemeCatEntry{ lo: 0x16D67, hi: 0x16D6A, cat: .GC_V },
    GraphemeCatEntry{ lo: 0x16F4F, hi: 0x16F4F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x16F51, hi: 0x16F87, cat: .GC_SpacingMark }, GraphemeCatEntry{ lo: 0x16F8F, hi: 0x16F92, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x16FE4, hi: 0x16FE4, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x16FF0, hi: 0x16FF1, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1BC9D, hi: 0x1BC9E, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1BCA0, hi: 0x1BCA3, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x1CF00, hi: 0x1CF2D, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1CF30, hi: 0x1CF46, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1D127, hi: 0x1D128, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D165, hi: 0x1D169, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D16D, hi: 0x1D172, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1D173, hi: 0x1D17A, cat: .GC_Control }, GraphemeCatEntry{ lo: 0x1D17B, hi: 0x1D182, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D185, hi: 0x1D18B, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1D1AA, hi: 0x1D1AD, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D242, hi: 0x1D244, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D250, hi: 0x1D252, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1D25B, hi: 0x1D25C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D25F, hi: 0x1D25F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1D280, hi: 0x1D281, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1DA00, hi: 0x1DA36, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1DA3B, hi: 0x1DA6C, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1DA75, hi: 0x1DA75, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1DA84, hi: 0x1DA84, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1DA9B, hi: 0x1DA9F, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1DAA1, hi: 0x1DAAF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E000, hi: 0x1E006, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E008, hi: 0x1E018, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E01B, hi: 0x1E021, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E023, hi: 0x1E024, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E026, hi: 0x1E02A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E08F, hi: 0x1E08F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E130, hi: 0x1E136, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E2AE, hi: 0x1E2AE, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E2EC, hi: 0x1E2EF, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E4EC, hi: 0x1E4EF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E5EE, hi: 0x1E5EF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E6E3, hi: 0x1E6E3, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E6E6, hi: 0x1E6E6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E6EE, hi: 0x1E6EF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E6F5, hi: 0x1E6F5, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0x1E8D0, hi: 0x1E8D6, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1E944, hi: 0x1E94A, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1F004, hi: 0x1F004, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F02C, hi: 0x1F02F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F094, hi: 0x1F09F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F0AF, hi: 0x1F0B0, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F0C0, hi: 0x1F0C0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F0CF, hi: 0x1F0D0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F0F6, hi: 0x1F0FF, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F170, hi: 0x1F171, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F17E, hi: 0x1F17F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F18E, hi: 0x1F18E, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F191, hi: 0x1F19A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F1AF, hi: 0x1F1E5, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F1E6, hi: 0x1F1FF, cat: .GC_Regional_Indicator },
    GraphemeCatEntry{ lo: 0x1F201, hi: 0x1F20F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F21A, hi: 0x1F21A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F22F, hi: 0x1F22F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F232, hi: 0x1F23A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F23C, hi: 0x1F23F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F249, hi: 0x1F25F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F266, hi: 0x1F321, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F324, hi: 0x1F393, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F396, hi: 0x1F397, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F399, hi: 0x1F39B, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F39E, hi: 0x1F3F0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F3F3, hi: 0x1F3F5, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F3F7, hi: 0x1F3FA, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F3FB, hi: 0x1F3FF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0x1F400, hi: 0x1F4FD, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F4FF, hi: 0x1F53D, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F549, hi: 0x1F54E, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F550, hi: 0x1F567, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F56F, hi: 0x1F570, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F573, hi: 0x1F57A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F587, hi: 0x1F587, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F58A, hi: 0x1F58D, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F590, hi: 0x1F590, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F595, hi: 0x1F596, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F5A4, hi: 0x1F5A5, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5A8, hi: 0x1F5A8, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5B1, hi: 0x1F5B2, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F5BC, hi: 0x1F5BC, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5C2, hi: 0x1F5C4, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5D1, hi: 0x1F5D3, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F5DC, hi: 0x1F5DE, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5E1, hi: 0x1F5E1, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5E3, hi: 0x1F5E3, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F5E8, hi: 0x1F5E8, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5EF, hi: 0x1F5EF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F5F3, hi: 0x1F5F3, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F5FA, hi: 0x1F64F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F680, hi: 0x1F6C5, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F6CB, hi: 0x1F6D2, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F6D5, hi: 0x1F6E5, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F6E9, hi: 0x1F6E9, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F6EB, hi: 0x1F6F0, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F6F3, hi: 0x1F6FF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F7DC, hi: 0x1F7F0, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F80C, hi: 0x1F80F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F848, hi: 0x1F84F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F85A, hi: 0x1F85F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F888, hi: 0x1F88F, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F8AE, hi: 0x1F8AF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F8BC, hi: 0x1F8BF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F8C2, hi: 0x1F8CF, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F8D9, hi: 0x1F8FF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F90C, hi: 0x1F93A, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1F93C, hi: 0x1F945, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1F947, hi: 0x1F9FF, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1FA58, hi: 0x1FA5F, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0x1FA6E, hi: 0x1FAFF, cat: .GC_Extended_Pictographic },
    GraphemeCatEntry{ lo: 0x1FC00, hi: 0x1FFFD, cat: .GC_Extended_Pictographic }, GraphemeCatEntry{ lo: 0xE0000, hi: 0xE001F, cat: .GC_Control }, GraphemeCatEntry{ lo: 0xE0020, hi: 0xE007F, cat: .GC_Extend },
    GraphemeCatEntry{ lo: 0xE0080, hi: 0xE00FF, cat: .GC_Control }, GraphemeCatEntry{ lo: 0xE0100, hi: 0xE01EF, cat: .GC_Extend }, GraphemeCatEntry{ lo: 0xE01F0, hi: 0xE0FFF, cat: .GC_Control },
];

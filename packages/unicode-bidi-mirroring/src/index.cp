// Source: crates.io/unicode-bidi-mirroring@0.4.0 (https://github.com/RazrFalcon/unicode-bidi-mirroring, MIT/Apache-2.0) | Upstream LOC: 394 -> CP LOC: 446 (113.2%)
//
// Implements Unicode Bidi Mirroring (UAX #44 BidiMirroring.txt) property detection.

/// Unicode version tuple.
pub struct UnicodeVersion {
    pub major: u8,
    pub minor: u8,
    pub patch: u8,
}

/// The Unicode version supported by this table (16.0.0).
pub const UNICODE_VERSION: UnicodeVersion = UnicodeVersion { major: 16, minor: 0, patch: 0 };

/// A bidirectional mirroring pair of Unicode scalar values.
pub struct MirrorPair {
    pub first: u21,
    pub second: u21,
}

const PAIRS: [214]MirrorPair = [
    MirrorPair { first: 0x0028, second: 0x0029 },
    MirrorPair { first: 0x003C, second: 0x003E },
    MirrorPair { first: 0x005B, second: 0x005D },
    MirrorPair { first: 0x007B, second: 0x007D },
    MirrorPair { first: 0x00AB, second: 0x00BB },
    MirrorPair { first: 0x0F3A, second: 0x0F3B },
    MirrorPair { first: 0x0F3C, second: 0x0F3D },
    MirrorPair { first: 0x169B, second: 0x169C },
    MirrorPair { first: 0x2039, second: 0x203A },
    MirrorPair { first: 0x2045, second: 0x2046 },
    MirrorPair { first: 0x207D, second: 0x207E },
    MirrorPair { first: 0x208D, second: 0x208E },
    MirrorPair { first: 0x2208, second: 0x220B },
    MirrorPair { first: 0x2209, second: 0x220C },
    MirrorPair { first: 0x220A, second: 0x220D },
    MirrorPair { first: 0x2215, second: 0x29F5 },
    MirrorPair { first: 0x221F, second: 0x2BFE },
    MirrorPair { first: 0x2220, second: 0x29A3 },
    MirrorPair { first: 0x2221, second: 0x299B },
    MirrorPair { first: 0x2222, second: 0x29A0 },
    MirrorPair { first: 0x2224, second: 0x2AEE },
    MirrorPair { first: 0x223C, second: 0x223D },
    MirrorPair { first: 0x2243, second: 0x22CD },
    MirrorPair { first: 0x2245, second: 0x224C },
    MirrorPair { first: 0x2252, second: 0x2253 },
    MirrorPair { first: 0x2254, second: 0x2255 },
    MirrorPair { first: 0x2264, second: 0x2265 },
    MirrorPair { first: 0x2266, second: 0x2267 },
    MirrorPair { first: 0x2268, second: 0x2269 },
    MirrorPair { first: 0x226A, second: 0x226B },
    MirrorPair { first: 0x226E, second: 0x226F },
    MirrorPair { first: 0x2270, second: 0x2271 },
    MirrorPair { first: 0x2272, second: 0x2273 },
    MirrorPair { first: 0x2274, second: 0x2275 },
    MirrorPair { first: 0x2276, second: 0x2277 },
    MirrorPair { first: 0x2278, second: 0x2279 },
    MirrorPair { first: 0x227A, second: 0x227B },
    MirrorPair { first: 0x227C, second: 0x227D },
    MirrorPair { first: 0x227E, second: 0x227F },
    MirrorPair { first: 0x2280, second: 0x2281 },
    MirrorPair { first: 0x2282, second: 0x2283 },
    MirrorPair { first: 0x2284, second: 0x2285 },
    MirrorPair { first: 0x2286, second: 0x2287 },
    MirrorPair { first: 0x2288, second: 0x2289 },
    MirrorPair { first: 0x228A, second: 0x228B },
    MirrorPair { first: 0x228F, second: 0x2290 },
    MirrorPair { first: 0x2291, second: 0x2292 },
    MirrorPair { first: 0x2298, second: 0x29B8 },
    MirrorPair { first: 0x22A2, second: 0x22A3 },
    MirrorPair { first: 0x22A6, second: 0x2ADE },
    MirrorPair { first: 0x22A8, second: 0x2AE4 },
    MirrorPair { first: 0x22A9, second: 0x2AE3 },
    MirrorPair { first: 0x22AB, second: 0x2AE5 },
    MirrorPair { first: 0x22B0, second: 0x22B1 },
    MirrorPair { first: 0x22B2, second: 0x22B3 },
    MirrorPair { first: 0x22B4, second: 0x22B5 },
    MirrorPair { first: 0x22B6, second: 0x22B7 },
    MirrorPair { first: 0x22B8, second: 0x27DC },
    MirrorPair { first: 0x22C9, second: 0x22CA },
    MirrorPair { first: 0x22CB, second: 0x22CC },
    MirrorPair { first: 0x22D0, second: 0x22D1 },
    MirrorPair { first: 0x22D6, second: 0x22D7 },
    MirrorPair { first: 0x22D8, second: 0x22D9 },
    MirrorPair { first: 0x22DA, second: 0x22DB },
    MirrorPair { first: 0x22DC, second: 0x22DD },
    MirrorPair { first: 0x22DE, second: 0x22DF },
    MirrorPair { first: 0x22E0, second: 0x22E1 },
    MirrorPair { first: 0x22E2, second: 0x22E3 },
    MirrorPair { first: 0x22E4, second: 0x22E5 },
    MirrorPair { first: 0x22E6, second: 0x22E7 },
    MirrorPair { first: 0x22E8, second: 0x22E9 },
    MirrorPair { first: 0x22EA, second: 0x22EB },
    MirrorPair { first: 0x22EC, second: 0x22ED },
    MirrorPair { first: 0x22F0, second: 0x22F1 },
    MirrorPair { first: 0x22F2, second: 0x22FA },
    MirrorPair { first: 0x22F3, second: 0x22FB },
    MirrorPair { first: 0x22F4, second: 0x22FC },
    MirrorPair { first: 0x22F6, second: 0x22FD },
    MirrorPair { first: 0x22F7, second: 0x22FE },
    MirrorPair { first: 0x2308, second: 0x2309 },
    MirrorPair { first: 0x230A, second: 0x230B },
    MirrorPair { first: 0x2329, second: 0x232A },
    MirrorPair { first: 0x2768, second: 0x2769 },
    MirrorPair { first: 0x276A, second: 0x276B },
    MirrorPair { first: 0x276C, second: 0x276D },
    MirrorPair { first: 0x276E, second: 0x276F },
    MirrorPair { first: 0x2770, second: 0x2771 },
    MirrorPair { first: 0x2772, second: 0x2773 },
    MirrorPair { first: 0x2774, second: 0x2775 },
    MirrorPair { first: 0x27C3, second: 0x27C4 },
    MirrorPair { first: 0x27C5, second: 0x27C6 },
    MirrorPair { first: 0x27C8, second: 0x27C9 },
    MirrorPair { first: 0x27CB, second: 0x27CD },
    MirrorPair { first: 0x27D5, second: 0x27D6 },
    MirrorPair { first: 0x27DD, second: 0x27DE },
    MirrorPair { first: 0x27E2, second: 0x27E3 },
    MirrorPair { first: 0x27E4, second: 0x27E5 },
    MirrorPair { first: 0x27E6, second: 0x27E7 },
    MirrorPair { first: 0x27E8, second: 0x27E9 },
    MirrorPair { first: 0x27EA, second: 0x27EB },
    MirrorPair { first: 0x27EC, second: 0x27ED },
    MirrorPair { first: 0x27EE, second: 0x27EF },
    MirrorPair { first: 0x2983, second: 0x2984 },
    MirrorPair { first: 0x2985, second: 0x2986 },
    MirrorPair { first: 0x2987, second: 0x2988 },
    MirrorPair { first: 0x2989, second: 0x298A },
    MirrorPair { first: 0x298B, second: 0x298C },
    MirrorPair { first: 0x298D, second: 0x2990 },
    MirrorPair { first: 0x298E, second: 0x298F },
    MirrorPair { first: 0x2991, second: 0x2992 },
    MirrorPair { first: 0x2993, second: 0x2994 },
    MirrorPair { first: 0x2995, second: 0x2996 },
    MirrorPair { first: 0x2997, second: 0x2998 },
    MirrorPair { first: 0x29A4, second: 0x29A5 },
    MirrorPair { first: 0x29A8, second: 0x29A9 },
    MirrorPair { first: 0x29AA, second: 0x29AB },
    MirrorPair { first: 0x29AC, second: 0x29AD },
    MirrorPair { first: 0x29AE, second: 0x29AF },
    MirrorPair { first: 0x29C0, second: 0x29C1 },
    MirrorPair { first: 0x29C4, second: 0x29C5 },
    MirrorPair { first: 0x29CF, second: 0x29D0 },
    MirrorPair { first: 0x29D1, second: 0x29D2 },
    MirrorPair { first: 0x29D4, second: 0x29D5 },
    MirrorPair { first: 0x29D8, second: 0x29D9 },
    MirrorPair { first: 0x29DA, second: 0x29DB },
    MirrorPair { first: 0x29E8, second: 0x29E9 },
    MirrorPair { first: 0x29F8, second: 0x29F9 },
    MirrorPair { first: 0x29FC, second: 0x29FD },
    MirrorPair { first: 0x2A2B, second: 0x2A2C },
    MirrorPair { first: 0x2A2D, second: 0x2A2E },
    MirrorPair { first: 0x2A34, second: 0x2A35 },
    MirrorPair { first: 0x2A3C, second: 0x2A3D },
    MirrorPair { first: 0x2A64, second: 0x2A65 },
    MirrorPair { first: 0x2A79, second: 0x2A7A },
    MirrorPair { first: 0x2A7B, second: 0x2A7C },
    MirrorPair { first: 0x2A7D, second: 0x2A7E },
    MirrorPair { first: 0x2A7F, second: 0x2A80 },
    MirrorPair { first: 0x2A81, second: 0x2A82 },
    MirrorPair { first: 0x2A83, second: 0x2A84 },
    MirrorPair { first: 0x2A85, second: 0x2A86 },
    MirrorPair { first: 0x2A87, second: 0x2A88 },
    MirrorPair { first: 0x2A89, second: 0x2A8A },
    MirrorPair { first: 0x2A8B, second: 0x2A8C },
    MirrorPair { first: 0x2A8D, second: 0x2A8E },
    MirrorPair { first: 0x2A8F, second: 0x2A90 },
    MirrorPair { first: 0x2A91, second: 0x2A92 },
    MirrorPair { first: 0x2A93, second: 0x2A94 },
    MirrorPair { first: 0x2A95, second: 0x2A96 },
    MirrorPair { first: 0x2A97, second: 0x2A98 },
    MirrorPair { first: 0x2A99, second: 0x2A9A },
    MirrorPair { first: 0x2A9B, second: 0x2A9C },
    MirrorPair { first: 0x2A9D, second: 0x2A9E },
    MirrorPair { first: 0x2A9F, second: 0x2AA0 },
    MirrorPair { first: 0x2AA1, second: 0x2AA2 },
    MirrorPair { first: 0x2AA6, second: 0x2AA7 },
    MirrorPair { first: 0x2AA8, second: 0x2AA9 },
    MirrorPair { first: 0x2AAA, second: 0x2AAB },
    MirrorPair { first: 0x2AAC, second: 0x2AAD },
    MirrorPair { first: 0x2AAF, second: 0x2AB0 },
    MirrorPair { first: 0x2AB1, second: 0x2AB2 },
    MirrorPair { first: 0x2AB3, second: 0x2AB4 },
    MirrorPair { first: 0x2AB5, second: 0x2AB6 },
    MirrorPair { first: 0x2AB7, second: 0x2AB8 },
    MirrorPair { first: 0x2AB9, second: 0x2ABA },
    MirrorPair { first: 0x2ABB, second: 0x2ABC },
    MirrorPair { first: 0x2ABD, second: 0x2ABE },
    MirrorPair { first: 0x2ABF, second: 0x2AC0 },
    MirrorPair { first: 0x2AC1, second: 0x2AC2 },
    MirrorPair { first: 0x2AC3, second: 0x2AC4 },
    MirrorPair { first: 0x2AC5, second: 0x2AC6 },
    MirrorPair { first: 0x2AC7, second: 0x2AC8 },
    MirrorPair { first: 0x2AC9, second: 0x2ACA },
    MirrorPair { first: 0x2ACB, second: 0x2ACC },
    MirrorPair { first: 0x2ACD, second: 0x2ACE },
    MirrorPair { first: 0x2ACF, second: 0x2AD0 },
    MirrorPair { first: 0x2AD1, second: 0x2AD2 },
    MirrorPair { first: 0x2AD3, second: 0x2AD4 },
    MirrorPair { first: 0x2AD5, second: 0x2AD6 },
    MirrorPair { first: 0x2AEC, second: 0x2AED },
    MirrorPair { first: 0x2AF7, second: 0x2AF8 },
    MirrorPair { first: 0x2AF9, second: 0x2AFA },
    MirrorPair { first: 0x2E02, second: 0x2E03 },
    MirrorPair { first: 0x2E04, second: 0x2E05 },
    MirrorPair { first: 0x2E09, second: 0x2E0A },
    MirrorPair { first: 0x2E0C, second: 0x2E0D },
    MirrorPair { first: 0x2E1C, second: 0x2E1D },
    MirrorPair { first: 0x2E20, second: 0x2E21 },
    MirrorPair { first: 0x2E22, second: 0x2E23 },
    MirrorPair { first: 0x2E24, second: 0x2E25 },
    MirrorPair { first: 0x2E26, second: 0x2E27 },
    MirrorPair { first: 0x2E28, second: 0x2E29 },
    MirrorPair { first: 0x2E55, second: 0x2E56 },
    MirrorPair { first: 0x2E57, second: 0x2E58 },
    MirrorPair { first: 0x2E59, second: 0x2E5A },
    MirrorPair { first: 0x2E5B, second: 0x2E5C },
    MirrorPair { first: 0x3008, second: 0x3009 },
    MirrorPair { first: 0x300A, second: 0x300B },
    MirrorPair { first: 0x300C, second: 0x300D },
    MirrorPair { first: 0x300E, second: 0x300F },
    MirrorPair { first: 0x3010, second: 0x3011 },
    MirrorPair { first: 0x3014, second: 0x3015 },
    MirrorPair { first: 0x3016, second: 0x3017 },
    MirrorPair { first: 0x3018, second: 0x3019 },
    MirrorPair { first: 0x301A, second: 0x301B },
    MirrorPair { first: 0xFE59, second: 0xFE5A },
    MirrorPair { first: 0xFE5B, second: 0xFE5C },
    MirrorPair { first: 0xFE5D, second: 0xFE5E },
    MirrorPair { first: 0xFE64, second: 0xFE65 },
    MirrorPair { first: 0xFF08, second: 0xFF09 },
    MirrorPair { first: 0xFF1C, second: 0xFF1E },
    MirrorPair { first: 0xFF3B, second: 0xFF3D },
    MirrorPair { first: 0xFF5B, second: 0xFF5D },
    MirrorPair { first: 0xFF5F, second: 0xFF60 },
    MirrorPair { first: 0xFF62, second: 0xFF63 },
];

const OTHER: [126]u21 = [
    0x2140,
    0x2201,
    0x2202,
    0x2203,
    0x2204,
    0x2211,
    0x2216,
    0x221A,
    0x221B,
    0x221C,
    0x221D,
    0x2226,
    0x222B,
    0x222C,
    0x222D,
    0x222E,
    0x222F,
    0x2230,
    0x2231,
    0x2232,
    0x2233,
    0x2239,
    0x223B,
    0x223E,
    0x223F,
    0x2240,
    0x2241,
    0x2242,
    0x2244,
    0x2246,
    0x2247,
    0x2248,
    0x2249,
    0x224A,
    0x224B,
    0x225F,
    0x2260,
    0x2262,
    0x226D,
    0x228C,
    0x22A7,
    0x22AA,
    0x22AC,
    0x22AD,
    0x22AE,
    0x22AF,
    0x22BE,
    0x22BF,
    0x22F5,
    0x22F8,
    0x22F9,
    0x22FF,
    0x2320,
    0x2321,
    0x27C0,
    0x27CC,
    0x27D3,
    0x27D4,
    0x299C,
    0x299D,
    0x299E,
    0x299F,
    0x29A2,
    0x29A6,
    0x29A7,
    0x29C2,
    0x29C3,
    0x29C9,
    0x29CE,
    0x29DC,
    0x29E1,
    0x29E3,
    0x29E4,
    0x29E5,
    0x29F4,
    0x29F6,
    0x29F7,
    0x2A0A,
    0x2A0B,
    0x2A0C,
    0x2A0D,
    0x2A0E,
    0x2A0F,
    0x2A10,
    0x2A11,
    0x2A12,
    0x2A13,
    0x2A14,
    0x2A15,
    0x2A16,
    0x2A17,
    0x2A18,
    0x2A19,
    0x2A1A,
    0x2A1B,
    0x2A1C,
    0x2A1E,
    0x2A1F,
    0x2A20,
    0x2A21,
    0x2A24,
    0x2A26,
    0x2A29,
    0x2A3E,
    0x2A57,
    0x2A58,
    0x2A6A,
    0x2A6B,
    0x2A6C,
    0x2A6D,
    0x2A6F,
    0x2A70,
    0x2A73,
    0x2A74,
    0x2AA3,
    0x2ADC,
    0x2AE2,
    0x2AE6,
    0x2AF3,
    0x2AFB,
    0x2AFD,
    0x1D6DB,
    0x1D715,
    0x1D74F,
    0x1D789,
    0x1D7C3,
];

fn binarySearchFirst(c: u21): usize? {
    let lo: usize = 0;
    let hi: usize = PAIRS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const v = PAIRS[mid].first;
        if (v == c) {
            return mid;
        } else if (v < c) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

fn binarySearchSecond(c: u21): usize? {
    let lo: usize = 0;
    let hi: usize = PAIRS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const v = PAIRS[mid].second;
        if (v == c) {
            return mid;
        } else if (v < c) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

fn binarySearchOther(c: u21): bool {
    let lo: usize = 0;
    let hi: usize = OTHER.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const v = OTHER[mid];
        if (v == c) {
            return true;
        } else if (v < c) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

/// Returns a bidi mirrored character.
/// Based on https://www.unicode.org/Public/UNIDATA/BidiMirroring.txt.
pub fn getMirrored(c: u21): u21? {
    if (idx := binarySearchFirst(c)) {
        return PAIRS[idx].second;
    }
    if (idx := binarySearchSecond(c)) {
        return PAIRS[idx].first;
    }
    return null;
}

/// Checks that character has the Bidi_Mirrored property.
/// Based on https://www.unicode.org/Public/UNIDATA/BidiMirroring.txt.
pub fn isMirroring(c: u21): bool {
    if (binarySearchFirst(c) != null) { return true; }
    if (binarySearchSecond(c) != null) { return true; }
    return binarySearchOther(c);
}

/// Rust-style snake_case alias for `getMirrored`.
pub fn get_mirrored(c: u21): u21? {
    return getMirrored(c);
}

/// Rust-style snake_case alias for `isMirroring`.
pub fn is_mirroring(c: u21): bool {
    return isMirroring(c);
}

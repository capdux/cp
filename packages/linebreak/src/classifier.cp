// Compact Unicode UAX #14 codepoint classifier + trie property bits (linebreak@2.2.0)
import {
    OP, CL, CP, QU, GL, NS, EX, SY, IS, PR, PO, NU, AL, HL, ID, IN, HY, BA, BB, B2,
    ZW, CM, WJ, H2, H3, JL, JV, JT, RI, EB, EM, ZWJ, CB, AK, AP, AS, VF, VI, BK, CJ,
    CR, LF, NL, SP, HH,
    INITIAL_PUNCTUATION, FINAL_PUNCTUATION, EAST_ASIAN, UNASSIGNED_EXTENDED_PICTOGRAPHIC
} from "./classes.cp";

pub fn classifyCodePoint(cp: u32): u16 {
    // ASCII fast path
    if (cp < 0x80) {
        if (cp == 0x0A) return LF as u16;
        if (cp == 0x0D) return CR as u16;
        if (cp == 0x0B || cp == 0x0C) return BK as u16;
        if (cp == 0x20) return SP as u16;
        if (cp == 0x09) return BA as u16;
        if (cp == 0x21 || cp == 0x3F) return EX as u16; // ! ?
        if (cp == 0x22 || cp == 0x27) return QU as u16; // " '
        if (cp == 0x24 || cp == 0x2B || cp == 0x5C) return PR as u16; // $ + backslash
        if (cp == 0x25) return PO as u16; // %
        if (cp == 0x28 || cp == 0x5B || cp == 0x7B) return OP as u16; // ( [ {
        if (cp == 0x29 || cp == 0x5D) return CP as u16; // ) ]
        if (cp == 0x7D) return CL as u16; // }
        if (cp == 0x2C || cp == 0x2E || cp == 0x3A || cp == 0x3B) return IS as u16; // , . : ;
        if (cp == 0x2D) return HY as u16; // -
        if (cp == 0x2F) return SY as u16; // /
        if (cp >= 0x30 && cp <= 0x39) return NU as u16;
        if (cp == 0x7C) return BA as u16; // |
        return AL as u16;
    }

    // Control & special spaces / joiners
    if (cp == 0x0085) return NL as u16;
    if (cp == 0x2028 || cp == 0x2029) return BK as u16;
    if (cp == 0x00A0 || cp == 0x202F || cp == 0x034F) return GL as u16;
    if (cp == 0x2060 || cp == 0xFEFF) return WJ as u16;
    if (cp == 0x200B) return ZW as u16;
    if (cp == 0x200D) return ZWJ as u16;
    if (cp == 0xFFFC) return CB as u16;

    // Quotation marks (with Pi / Pf flags for LB15a/LB15b/LB19a)
    if (cp == 0x00AB || cp == 0x2018 || cp == 0x201C || cp == 0x2039) {
        return (QU as u16) | INITIAL_PUNCTUATION;
    }
    if (cp == 0x00BB || cp == 0x2019 || cp == 0x201D || cp == 0x203A) {
        return (QU as u16) | FINAL_PUNCTUATION;
    }

    // Common Unicode punctuation
    if (cp == 0x00AD || cp == 0x2010 || cp == 0x2012 || cp == 0x2013) return BA as u16;
    if (cp == 0x2011) return GL as u16;
    if (cp == 0x2014) return B2 as u16; // em dash
    if (cp == 0x2024 || cp == 0x2025 || cp == 0x2026) return IN as u16;
    if (cp == 0x2000 || (cp >= 0x2002 && cp <= 0x200A)) return BA as u16;
    if (cp == 0x00B4) return BB as u16;
    if (cp == 0x00A3 || cp == 0x20AC || cp == 0x00A5) return PR as u16;
    if (cp == 0x00B0 || cp == 0x00A2 || cp == 0x2030) return PO as u16;
    if (cp == 0x058A || cp == 0x1806) return HH as u16;

    // Combining marks (Latin, Greek, General, Variation Selectors)
    if ((cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) ||
        (cp >= 0xFE20 && cp <= 0xFE2F)) {
        return CM as u16;
    }

    // Hebrew letters
    if (cp >= 0x05D0 && cp <= 0x05EA) return HL as u16;

    // Devanagari / Brahmic Aksara core subset
    if (cp == 0x1B05 || cp == 0x1B06) return AK as u16;
    if (cp == 0x1B44) return VI as u16;
    if (cp == 0x0915 || cp == 0x0916) return AK as u16;
    if (cp == 0x094D) return VI as u16;

    // Hangul Jamo & Syllables
    if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0xA960 && cp <= 0xA97C)) {
        return (JL as u16) | EAST_ASIAN;
    }
    if ((cp >= 0x1160 && cp <= 0x11A7) || (cp >= 0xD7B0 && cp <= 0xD7C6)) {
        return (JV as u16) | EAST_ASIAN;
    }
    if ((cp >= 0x11A8 && cp <= 0x11FF) || (cp >= 0xD7CB && cp <= 0xD7FB)) {
        return (JT as u16) | EAST_ASIAN;
    }
    if (cp >= 0xAC00 && cp <= 0xD7A3) {
        const cls: u16 = if ((cp - 0xAC00) % 28 == 0) H2 as u16 else H3 as u16;
        return cls | EAST_ASIAN;
    }

    // CJK punctuation & fullwidth brackets (East Asian)
    if (cp == 0x3001 || cp == 0x3002 || cp == 0xFF0C || cp == 0xFF0E ||
        cp == 0x3009 || cp == 0x300B || cp == 0x300D || cp == 0x300F ||
        cp == 0x3011 || cp == 0xFF09 || cp == 0xFF3D || cp == 0xFF5D) {
        return (CL as u16) | EAST_ASIAN;
    }
    if (cp == 0x3008 || cp == 0x300A || cp == 0x300C || cp == 0x300E ||
        cp == 0x3010 || cp == 0xFF08 || cp == 0xFF3B || cp == 0xFF5B) {
        return (OP as u16) | EAST_ASIAN;
    }
    if (cp == 0xFF01 || cp == 0xFF1F || cp == 0xFF1A || cp == 0xFF1B) {
        return (EX as u16) | EAST_ASIAN;
    }
    if (cp == 0x30FC || cp == 0x3005 || cp == 0x303B) {
        return (NS as u16) | EAST_ASIAN;
    }
    if (cp == 0x3041 || cp == 0x3043 || cp == 0x3045 || cp == 0x3047 || cp == 0x3049 || cp == 0x3063) {
        return (CJ as u16) | EAST_ASIAN;
    }

    // CJK Ideographs, Hiragana, Katakana, Fullwidth
    if ((cp >= 0x3040 && cp <= 0x30FF) ||
        (cp >= 0x3400 && cp <= 0x4DBF) ||
        (cp >= 0x4E00 && cp <= 0x9FFF) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0x20000 && cp <= 0x2FA1F)) {
        return (ID as u16) | EAST_ASIAN;
    }

    // Regional Indicators
    if (cp >= 0x1F1E6 && cp <= 0x1F1FF) return RI as u16;

    // Emoji Modifiers & Emoji Base
    if (cp >= 0x1F3FB && cp <= 0x1F3FF) return EM as u16;
    if ((cp >= 0x1F466 && cp <= 0x1F487) || (cp >= 0x1F600 && cp <= 0x1F64F) ||
        (cp >= 0x1F900 && cp <= 0x1F9FF)) {
        return (EB as u16) | EAST_ASIAN;
    }
    if (cp >= 0x1FA70 && cp <= 0x1FAFF) {
        return (ID as u16) | UNASSIGNED_EXTENDED_PICTOGRAPHIC;
    }

    return AL as u16;
}

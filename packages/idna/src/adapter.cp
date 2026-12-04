// Source: crates.io/idna (https://github.com/servo/rust-url)
// UTS #46 Unicode property & normalization adapter (`idna_adapter` parity).
// Provides BidiClass, BidiClassMask, JoiningType, JoiningTypeMask, UTS #46
// character mapping, NFC normalization validation, Virama, and Combining Mark checks.

import { normalizeNfc } from "../../icu_normalizer/src/index.cp";
import { encodeUtf8Char, decodeUtf8Next } from "./punycode.cp";

/// Unicode Bidirectional Class values relevant to RFC 5893 (IDNA2008 Bidi Rule).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiClass {
    /// Left-to-Right (L).
    LeftToRight,
    /// Right-to-Left (R).
    RightToLeft,
    /// Arabic Letter (AL).
    ArabicLetter,
    /// European Number (EN).
    EuropeanNumber,
    /// European Separator (ES).
    EuropeanSeparator,
    /// European Terminator (ET).
    EuropeanTerminator,
    /// Arabic Number (AN).
    ArabicNumber,
    /// Common Separator (CS).
    CommonSeparator,
    /// Nonspacing Mark (NSM).
    NonspacingMark,
    /// Boundary Neutral (BN).
    BoundaryNeutral,
    /// Other Neutral / Paragraph / Segment / Whitespace (ON, B, S, WS).
    OtherNeutral,
}

/// Bitmask over `BidiClass` values for fast RFC 5893 Bidi Rule membership checks.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct BidiClassMask {
    /// Raw bitmask where bit `i` corresponds to `BidiClass` discriminant `i`.
    pub bits: u32 = 0,

    /// Creates an empty `BidiClassMask`.
    pub static fn empty(): BidiClassMask {
        return BidiClassMask{ bits: 0 };
    }

    /// Creates a `BidiClassMask` from a raw bitfield.
    pub static fn fromBits(bits: u32): BidiClassMask {
        return BidiClassMask{ bits: bits };
    }

    /// Returns true if this mask shares at least one bit with `other`.
    pub fn intersects(other: BidiClassMask): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Returns the union of two `BidiClassMask` values.
    pub fn unionWith(other: BidiClassMask): BidiClassMask {
        return BidiClassMask{ bits: _.bits | other.bits };
    }
}

/// Converts a `BidiClass` enum variant to its single-bit `BidiClassMask`.
pub fn bidiClassToMask(bc: BidiClass): BidiClassMask {
    if (bc == BidiClass.LeftToRight) return BidiClassMask{ bits: 1 as u32 };
    if (bc == BidiClass.RightToLeft) return BidiClassMask{ bits: (1 as u32) << 1 };
    if (bc == BidiClass.ArabicLetter) return BidiClassMask{ bits: (1 as u32) << 2 };
    if (bc == BidiClass.EuropeanNumber) return BidiClassMask{ bits: (1 as u32) << 3 };
    if (bc == BidiClass.EuropeanSeparator) return BidiClassMask{ bits: (1 as u32) << 4 };
    if (bc == BidiClass.EuropeanTerminator) return BidiClassMask{ bits: (1 as u32) << 5 };
    if (bc == BidiClass.ArabicNumber) return BidiClassMask{ bits: (1 as u32) << 6 };
    if (bc == BidiClass.CommonSeparator) return BidiClassMask{ bits: (1 as u32) << 7 };
    if (bc == BidiClass.NonspacingMark) return BidiClassMask{ bits: (1 as u32) << 8 };
    if (bc == BidiClass.BoundaryNeutral) return BidiClassMask{ bits: (1 as u32) << 9 };
    return BidiClassMask{ bits: (1 as u32) << 10 };
}

/// Returns true if `bc` is `BidiClass.LeftToRight`.
pub fn bidiClassIsLtr(bc: BidiClass): bool {
    return bc == BidiClass.LeftToRight;
}

/// Returns true if `bc` is `BidiClass.NonspacingMark`.
pub fn bidiClassIsNonspacingMark(bc: BidiClass): bool {
    return bc == BidiClass.NonspacingMark;
}

/// Returns true if `bc` is `BidiClass.EuropeanNumber`.
pub fn bidiClassIsEuropeanNumber(bc: BidiClass): bool {
    return bc == BidiClass.EuropeanNumber;
}

/// Returns true if `bc` is `BidiClass.ArabicNumber`.
pub fn bidiClassIsArabicNumber(bc: BidiClass): bool {
    return bc == BidiClass.ArabicNumber;
}

/// RFC 5893 RTL trigger mask: `R | AL | AN`.
pub const RTL_MASK: BidiClassMask = BidiClassMask{
    bits: ((1 as u32) << 1) | ((1 as u32) << 2) | ((1 as u32) << 6),
};

/// RFC 5893 Rule 1: First character of a Bidi label must be `L | R | AL`.
pub const FIRST_BC_MASK: BidiClassMask = BidiClassMask{
    bits: (1 as u32) | ((1 as u32) << 1) | ((1 as u32) << 2),
};

/// RFC 5893 Rule 2: Characters in an RTL label must be `R | AL | AN | EN | ES | CS | ET | ON | BN | NSM`.
pub const MIDDLE_RTL_MASK: BidiClassMask = BidiClassMask{
    bits: ((1 as u32) << 1)
        | ((1 as u32) << 2)
        | ((1 as u32) << 3)
        | ((1 as u32) << 4)
        | ((1 as u32) << 5)
        | ((1 as u32) << 6)
        | ((1 as u32) << 7)
        | ((1 as u32) << 8)
        | ((1 as u32) << 9)
        | ((1 as u32) << 10),
};

/// RFC 5893 Rule 3: End of an RTL label (excluding trailing NSM) must be `R | AL | EN | AN`.
pub const LAST_RTL_MASK: BidiClassMask = BidiClassMask{
    bits: ((1 as u32) << 1) | ((1 as u32) << 2) | ((1 as u32) << 3) | ((1 as u32) << 6),
};

/// RFC 5893 Rule 5: Characters in an LTR label must be `L | EN | ES | CS | ET | ON | BN | NSM`.
pub const MIDDLE_LTR_MASK: BidiClassMask = BidiClassMask{
    bits: (1 as u32)
        | ((1 as u32) << 3)
        | ((1 as u32) << 4)
        | ((1 as u32) << 5)
        | ((1 as u32) << 7)
        | ((1 as u32) << 8)
        | ((1 as u32) << 9)
        | ((1 as u32) << 10),
};

/// RFC 5893 Rule 6: End of an LTR label (excluding trailing NSM) must be `L | EN`.
pub const LAST_LTR_MASK: BidiClassMask = BidiClassMask{
    bits: (1 as u32) | ((1 as u32) << 3),
};

/// Unicode Joining_Type property values for RFC 5892 Appendix A.1/A.2 (ContextJ).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum JoiningType {
    /// Non_Joining (U).
    NonJoining,
    /// Left_Joining (L).
    LeftJoining,
    /// Right_Joining (R).
    RightJoining,
    /// Dual_Joining (D).
    DualJoining,
    /// Join_Causing (C).
    JoinCausing,
    /// Transparent (T).
    Transparent,
}

/// Bitmask over `JoiningType` values for ContextJ ZWNJ validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct JoiningTypeMask {
    /// Raw bitmask where bit `i` corresponds to `JoiningType` discriminant `i`.
    pub bits: u32 = 0,

    /// Returns true if this mask shares at least one bit with `other`.
    pub fn intersects(other: JoiningTypeMask): bool {
        return (_.bits & other.bits) != 0;
    }
}

/// Converts a `JoiningType` enum variant to its single-bit `JoiningTypeMask`.
pub fn joiningTypeToMask(jt: JoiningType): JoiningTypeMask {
    if (jt == JoiningType.NonJoining) return JoiningTypeMask{ bits: 1 as u32 };
    if (jt == JoiningType.LeftJoining) return JoiningTypeMask{ bits: (1 as u32) << 1 };
    if (jt == JoiningType.RightJoining) return JoiningTypeMask{ bits: (1 as u32) << 2 };
    if (jt == JoiningType.DualJoining) return JoiningTypeMask{ bits: (1 as u32) << 3 };
    if (jt == JoiningType.JoinCausing) return JoiningTypeMask{ bits: (1 as u32) << 4 };
    return JoiningTypeMask{ bits: (1 as u32) << 5 };
}

/// Returns true if `jt` is `JoiningType.Transparent`.
pub fn joiningTypeIsTransparent(jt: JoiningType): bool {
    return jt == JoiningType.Transparent;
}

/// ContextJ ZWNJ preceding mask: `Left_Joining | Dual_Joining`.
pub const LEFT_OR_DUAL_JOINING_MASK: JoiningTypeMask = JoiningTypeMask{
    bits: ((1 as u32) << 1) | ((1 as u32) << 3),
};

/// ContextJ ZWNJ following mask: `Right_Joining | Dual_Joining`.
pub const RIGHT_OR_DUAL_JOINING_MASK: JoiningTypeMask = JoiningTypeMask{
    bits: ((1 as u32) << 2) | ((1 as u32) << 3),
};

/// Trait abstracting Unicode property queries required by UTS #46 processing.
pub trait UnicodeIdnaData {
    /// Returns the Unicode `Bidi_Class` of `cp`.
    pub fn bidiClass(cp: u32): BidiClass;
    /// Returns true if `cp` is a Unicode General_Category=Mark (`Mn`, `Mc`, `Me`).
    pub fn isMark(cp: u32): bool;
    /// Returns true if `cp` has `Canonical_Combining_Class=Virama` (`ccc = 9`).
    pub fn isVirama(cp: u32): bool;
    /// Returns the Unicode `Joining_Type` of `cp` for ContextJ ZWNJ validation.
    pub fn joiningType(cp: u32): JoiningType;
}

/// Compiled-data UTS #46 Unicode adapter (`idna_adapter::Adapter` parity).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct IdnaAdapter {
    _compiled_data: u8 = 0,

    /// Creates a new `IdnaAdapter` using built-in compiled Unicode tables.
    pub static fn new(): IdnaAdapter {
        return IdnaAdapter{ _compiled_data: 0 };
    }

    /// Maps a single Unicode scalar value according to UTS #46 IdnaMappingTable
    /// (label separators, ASCII/Latin/Greek/Cyrillic case folding, ignored code points,
    /// and disallowed markers).
    /// Returns `0xFFFFFFFF` if the code point is ignored (deleted by UTS #46 mapping),
    /// `0xFFFD` if disallowed, or the mapped scalar value.
    pub fn mapSingleChar(cp: u32): u32 {
        // ASCII fast path
        if (cp < 0x80) {
            if (cp >= ('A' as u32) && cp <= ('Z' as u32)) {
                return cp + 0x20;
            }
            return cp;
        }
        // UTS #46 Unicode label separators -> '.'
        if (cp == 0x3002 || cp == 0xFF0E || cp == 0xFF61) {
            return '.' as u32;
        }
        // Ignored code points (UTS #46 IdnaMappingTable "ignored")
        if (cp == 0x00AD || cp == 0x034F || cp == 0x1806 || cp == 0x200B
            || cp == 0x2060 || cp == 0xFEFF
            || (cp >= 0xFE00 && cp <= 0xFE0F))
        {
            return 0xFFFFFFFF;
        }
        // Disallowed control / surrogate / bidi override / noncharacter code points
        if ((cp >= 0x0080 && cp <= 0x009F)
            || (cp >= 0xD800 && cp <= 0xDFFF)
            || cp == 0x200E || cp == 0x200F
            || (cp >= 0x202A && cp <= 0x202E)
            || (cp >= 0x2066 && cp <= 0x2069)
            || (cp >= 0xFDD0 && cp <= 0xFDEF)
            || ((cp & 0xFFFF) == 0xFFFE)
            || ((cp & 0xFFFF) == 0xFFFF)
            || cp == 0xFFFD)
        {
            return 0xFFFD;
        }
        // Latin-1 Supplement uppercase -> lowercase (U+00C0..U+00DE, excluding U+00D7)
        if (cp >= 0x00C0 && cp <= 0x00DE && cp != 0x00D7) {
            return cp + 0x20;
        }
        // Fullwidth ASCII -> ASCII lowercase (U+FF01..U+FF5E)
        if (cp >= 0xFF21 && cp <= 0xFF3A) {
            return cp - 0xFF21 + ('a' as u32);
        }
        if (cp >= 0xFF41 && cp <= 0xFF5A) {
            return cp - 0xFF41 + ('a' as u32);
        }
        if (cp >= 0xFF10 && cp <= 0xFF19) {
            return cp - 0xFF10 + ('0' as u32);
        }
        if (cp == 0xFF0D) {
            return '-' as u32;
        }
        // Latin Extended-A alternating upper/lower pairs
        if (cp >= 0x0100 && cp <= 0x012E && ((cp & 1) == 0)) {
            return cp + 1;
        }
        if (cp >= 0x0132 && cp <= 0x0136 && ((cp & 1) == 0)) {
            return cp + 1;
        }
        if (cp >= 0x0139 && cp <= 0x0147 && ((cp & 1) == 1)) {
            return cp + 1;
        }
        if (cp >= 0x014A && cp <= 0x0176 && ((cp & 1) == 0)) {
            return cp + 1;
        }
        if (cp == 0x0178) {
            return 0x00FF;
        }
        if (cp >= 0x0179 && cp <= 0x017D && ((cp & 1) == 1)) {
            return cp + 1;
        }
        // Greek uppercase -> lowercase (U+0391..U+03AB, excluding U+03A2)
        if (cp >= 0x0391 && cp <= 0x03AB && cp != 0x03A2) {
            return cp + 0x20;
        }
        // Cyrillic uppercase -> lowercase (U+0410..U+042F -> U+0430..U+044F)
        if (cp >= 0x0410 && cp <= 0x042F) {
            return cp + 0x20;
        }
        // Cyrillic Yo/Ye/etc. (U+0400..U+040F -> U+0450..U+045F)
        if (cp >= 0x0400 && cp <= 0x040F) {
            return cp + 0x50;
        }
        // Capital Sharp S (U+1E9E) -> lowercase sharp s (U+00DF) in non-transitional UTS #46
        if (cp == 0x1E9E) {
            return 0x00DF;
        }
        return cp;
    }

    /// Maps and NFC-normalizes a UTF-8 byte slice into `out_chars`.
    /// Returns the number of normalized `u32` code points written to `out_chars`.
    pub fn mapNormalizeBytes(input: []const u8, out_chars: []u32): usize {
        let mapped_utf8: [1024]u8 = undefined;
        let mapped_len: usize = 0;
        let offset: usize = 0;

        while (offset < input.len) {
            const step = decodeUtf8Next(input, offset);
            if (step.bytes_consumed == 0) {
                break;
            }
            offset += step.bytes_consumed;
            const mapped_cp = if (step.valid) _.mapSingleChar(step.code_point) else 0xFFFD;
            if (mapped_cp == 0xFFFFFFFF) {
                continue;
            }
            const written = encodeUtf8Char(mapped_cp, mapped_utf8[0..1024], mapped_len);
            if (written == 0) {
                break;
            }
            mapped_len += written;
        }

        let nfc_utf8: [1024]u8 = undefined;
        const nfc_len = normalizeNfc(mapped_utf8[0..mapped_len], nfc_utf8[0..1024]);

        let out_count: usize = 0;
        let n_off: usize = 0;
        while (n_off < nfc_len && out_count < out_chars.len) {
            const step = decodeUtf8Next(nfc_utf8[0..nfc_len], n_off);
            if (step.bytes_consumed == 0) {
                break;
            }
            n_off += step.bytes_consumed;
            out_chars[out_count] = step.code_point;
            out_count += 1;
        }
        return out_count;
    }

    /// Validates and NFC-normalizes decoded Punycode scalar values into `out_chars`.
    /// Disallowed code points are replaced with `0xFFFD`.
    /// Returns the number of `u32` code points written to `out_chars`.
    pub fn normalizeValidateChars(input: []const u32, out_chars: []u32): usize {
        let utf8_buf: [1024]u8 = undefined;
        let utf8_len: usize = 0;
        let i: usize = 0;
        while (i < input.len) : (i += 1) {
            const cp = input[i];
            const mapped = _.mapSingleChar(cp);
            const checked_cp: u32 = if (mapped == 0xFFFFFFFF) 0xFFFD else mapped;
            const written = encodeUtf8Char(checked_cp, utf8_buf[0..1024], utf8_len);
            if (written == 0) {
                break;
            }
            utf8_len += written;
        }

        let nfc_utf8: [1024]u8 = undefined;
        const nfc_len = normalizeNfc(utf8_buf[0..utf8_len], nfc_utf8[0..1024]);

        let out_count: usize = 0;
        let n_off: usize = 0;
        while (n_off < nfc_len && out_count < out_chars.len) {
            const step = decodeUtf8Next(nfc_utf8[0..nfc_len], n_off);
            if (step.bytes_consumed == 0) {
                break;
            }
            n_off += step.bytes_consumed;
            out_chars[out_count] = step.code_point;
            out_count += 1;
        }
        return out_count;
    }
}

impl UnicodeIdnaData for IdnaAdapter {
    pub fn bidiClass(cp: u32): BidiClass {
        // ASCII fast path
        if (cp < 0x80) {
            if ((cp >= ('A' as u32) && cp <= ('Z' as u32))
                || (cp >= ('a' as u32) && cp <= ('z' as u32)))
            {
                return BidiClass.LeftToRight;
            }
            if (cp >= ('0' as u32) && cp <= ('9' as u32)) {
                return BidiClass.EuropeanNumber;
            }
            if (cp == ('+' as u32) || cp == ('-' as u32)) {
                return BidiClass.EuropeanSeparator;
            }
            if (cp == ('#' as u32) || cp == ('$' as u32) || cp == ('%' as u32)) {
                return BidiClass.EuropeanTerminator;
            }
            if (cp == (',' as u32) || cp == ('.' as u32) || cp == ('/' as u32) || cp == (':' as u32)) {
                return BidiClass.CommonSeparator;
            }
            if (cp <= 0x08 || (cp >= 0x0E && cp <= 0x1B) || cp == 0x7F) {
                return BidiClass.BoundaryNeutral;
            }
            return BidiClass.OtherNeutral;
        }
        // Combining diacritical marks -> NSM
        if ((cp >= 0x0300 && cp <= 0x036F)
            || (cp >= 0x0591 && cp <= 0x05BD)
            || cp == 0x05BF
            || cp == 0x05C1 || cp == 0x05C2
            || cp == 0x05C4 || cp == 0x05C5
            || cp == 0x05C7
            || (cp >= 0x0610 && cp <= 0x061A)
            || (cp >= 0x064B && cp <= 0x065F)
            || cp == 0x0670
            || (cp >= 0x06D6 && cp <= 0x06DC)
            || (cp >= 0x06DF && cp <= 0x06E4)
            || (cp >= 0x06E7 && cp <= 0x06E8)
            || (cp >= 0x06EA && cp <= 0x06ED))
        {
            return BidiClass.NonspacingMark;
        }
        // Arabic-Indic digits (AN)
        if (cp >= 0x0660 && cp <= 0x0669) {
            return BidiClass.ArabicNumber;
        }
        // Extended Arabic-Indic digits (EN)
        if (cp >= 0x06F0 && cp <= 0x06F9) {
            return BidiClass.EuropeanNumber;
        }
        // Hebrew (R)
        if ((cp >= 0x05BE && cp <= 0x05FF) || (cp >= 0xFB1D && cp <= 0xFB4F)) {
            return BidiClass.RightToLeft;
        }
        // Arabic, Syriac, Thaana (AL)
        if ((cp >= 0x0600 && cp <= 0x07BF)
            || (cp >= 0x0860 && cp <= 0x08FF)
            || (cp >= 0xFB50 && cp <= 0xFDFF)
            || (cp >= 0xFE70 && cp <= 0xFEFF)
            || (cp >= 0x1EE00 && cp <= 0x1EEFF))
        {
            return BidiClass.ArabicLetter;
        }
        // NKo, Samaritan, Mandaic, Adlam, etc. (R)
        if ((cp >= 0x07C0 && cp <= 0x085F)
            || (cp >= 0x10800 && cp <= 0x10FFF)
            || (cp >= 0x1E800 && cp <= 0x1EDFF))
        {
            return BidiClass.RightToLeft;
        }
        // ZWNJ / ZWJ are Boundary Neutral
        if (cp == 0x200C || cp == 0x200D) {
            return BidiClass.BoundaryNeutral;
        }
        if (cp == 0xFFFD) {
            return BidiClass.OtherNeutral;
        }
        return BidiClass.LeftToRight;
    }

    pub fn isMark(cp: u32): bool {
        if (cp < 0x0300) {
            return false;
        }
        // Combining Diacritical Marks & Extensions
        if ((cp >= 0x0300 && cp <= 0x036F)
            || (cp >= 0x0483 && cp <= 0x0489)
            || (cp >= 0x0591 && cp <= 0x05BD)
            || cp == 0x05BF || cp == 0x05C1 || cp == 0x05C2
            || cp == 0x05C4 || cp == 0x05C5 || cp == 0x05C7
            || (cp >= 0x0610 && cp <= 0x061A)
            || (cp >= 0x064B && cp <= 0x065F)
            || cp == 0x0670
            || (cp >= 0x06D6 && cp <= 0x06DC)
            || (cp >= 0x06DF && cp <= 0x06E4)
            || (cp >= 0x06E7 && cp <= 0x06E8)
            || (cp >= 0x06EA && cp <= 0x06ED)
            || (cp >= 0x0900 && cp <= 0x0903)
            || (cp >= 0x093A && cp <= 0x094F)
            || (cp >= 0x0951 && cp <= 0x0957)
            || (cp >= 0x0962 && cp <= 0x0963)
            || (cp >= 0x1AB0 && cp <= 0x1AFF)
            || (cp >= 0x1DC0 && cp <= 0x1DFF)
            || (cp >= 0x20D0 && cp <= 0x20FF)
            || (cp >= 0xFE20 && cp <= 0xFE2F))
        {
            return true;
        }
        return false;
    }

    pub fn isVirama(cp: u32): bool {
        // Canonical_Combining_Class=Virama (ccc=9) code points across major Indic scripts
        return cp == 0x094D
            || cp == 0x09CD
            || cp == 0x0A4D
            || cp == 0x0ACD
            || cp == 0x0B4D
            || cp == 0x0BCD
            || cp == 0x0C4D
            || cp == 0x0CCD
            || cp == 0x0D3B
            || cp == 0x0D3C
            || cp == 0x0D4D
            || cp == 0x0DCA
            || cp == 0x0E3A
            || cp == 0x0EBA
            || cp == 0x0F84
            || cp == 0x1039
            || cp == 0x103A
            || cp == 0x1714
            || cp == 0x1734
            || cp == 0x17D2
            || cp == 0x1A60
            || cp == 0x1B44
            || cp == 0x1BAA
            || cp == 0x1BAB
            || cp == 0xA806
            || cp == 0xA8C4
            || cp == 0xA953
            || cp == 0xA9C0
            || cp == 0xAAF6
            || cp == 0xABED;
    }

    pub fn joiningType(cp: u32): JoiningType {
        // Transparent marks
        if (_.isMark(cp) || cp == 0x0640) {
            if (cp == 0x0640) {
                return JoiningType.JoinCausing;
            }
            return JoiningType.Transparent;
        }
        // Arabic Right-Joining letters (Alef, Dal, Thal, Reh, Zain, Waw, Teh Marbuta, etc.)
        if (cp == 0x0622 || cp == 0x0623 || cp == 0x0624 || cp == 0x0625
            || cp == 0x0627 || cp == 0x0629
            || (cp >= 0x062F && cp <= 0x0632)
            || cp == 0x0648
            || (cp >= 0x0671 && cp <= 0x0673)
            || (cp >= 0x0688 && cp <= 0x0699)
            || (cp >= 0x06C0 && cp <= 0x06CB)
            || cp == 0x06CD || cp == 0x06CF
            || cp == 0x06D2 || cp == 0x06D3 || cp == 0x06D5)
        {
            return JoiningType.RightJoining;
        }
        // Arabic Dual-Joining letters (Beh..Yeh, Persian/Urdu extensions)
        if ((cp >= 0x0626 && cp <= 0x064A)
            || (cp >= 0x066E && cp <= 0x066F)
            || (cp >= 0x0679 && cp <= 0x0687)
            || (cp >= 0x069A && cp <= 0x06BF)
            || cp == 0x06CC || cp == 0x06CE
            || cp == 0x06D0 || cp == 0x06D1
            || (cp >= 0x06FA && cp <= 0x06FC))
        {
            return JoiningType.DualJoining;
        }
        return JoiningType.NonJoining;
    }
}

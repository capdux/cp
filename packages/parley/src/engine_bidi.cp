import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley_engine/src/bidi.rs
// Copyright 2021 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// 1:1 pure CP port of parley_engine/src/bidi.rs.

//! Unicode bidirectional algorithm (UAX #9).

import { BaseDirection } from "./style.cp";
import { decodeUtf8Next } from "./bidi.cp";

// ============================================================================
// Core BiDi Types (UAX #9)
// ============================================================================

/// Represents a Unicode Bidirectional Algorithm embedding level (`0..=125`).
///
/// Even levels denote left-to-right runs and odd levels denote right-to-left runs
/// per UAX #9 BD2.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiLevel {
    /// Raw embedding level value in `0..=MAX_VALUE`.
    value: u8 = 0;

    /// Maximum valid explicit embedding level defined by UAX #9 (BD2).
    pub const MAX_VALUE: u8 = 125;
    /// Maximum valid `EngineBidiLevel`.
    pub const MAX: EngineBidiLevel = EngineBidiLevel{ value: 125 };

    /// Creates a new `EngineBidiLevel` from a raw `u8`.
    pub static fn new(level: u8): EngineBidiLevel {
        return EngineBidiLevel{ value: level };
    }

    /// Returns the raw `u8` level value.
    pub fn toU8(): u8 {
        return _.value;
    }

    /// Returns `true` if the level is even (left-to-right).
    pub fn isLtr(): bool {
        return (_.value & 1) == 0;
    }

    /// Returns `true` if the level is odd (right-to-left).
    pub fn isRtl(): bool {
        return (_.value & 1) != 0;
    }

    /// Returns the least even level greater than this level.
    pub fn nextEven(): EngineBidiLevel {
        return EngineBidiLevel{ value: (_.value + 2) & 0xFE };
    }

    /// Returns the least odd level greater than this level.
    pub fn nextOdd(): EngineBidiLevel {
        return EngineBidiLevel{ value: (_.value + 1) | 1 };
    }

    /// Returns the maximum of two bidi levels.
    pub fn max(other: EngineBidiLevel): EngineBidiLevel {
        return if (_.value >= other.value) _ else other;
    }
}

/// Complete UAX #9 `Bidi_Class` property values.
///
/// Matches the 23 bidirectional character categories defined in Unicode Standard Annex #9
/// Table 4 (Strong, Weak, Neutral, and Explicit Formatting types).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineBidiClass: u8 {
    /// Strong left-to-right (`L`).
    LeftToRight = 0,
    /// Strong right-to-left (`R`).
    RightToLeft = 1,
    /// Weak European number (`EN`).
    EuropeanNumber = 2,
    /// Weak European number separator (`ES`).
    EuropeanSeparator = 3,
    /// Weak European number terminator (`ET`).
    EuropeanTerminator = 4,
    /// Weak Arabic number (`AN`).
    ArabicNumber = 5,
    /// Weak common number separator (`CS`).
    CommonSeparator = 6,
    /// Paragraph separator (`B`).
    ParagraphSeparator = 7,
    /// Segment separator (`S`).
    SegmentSeparator = 8,
    /// Whitespace (`WS`).
    WhiteSpace = 9,
    /// Other neutral (`ON`).
    OtherNeutral = 10,
    /// Explicit left-to-right embedding (`LRE`, `U+202A`).
    LeftToRightEmbedding = 11,
    /// Explicit left-to-right override (`LRO`, `U+202D`).
    LeftToRightOverride = 12,
    /// Strong Arabic right-to-left letter (`AL`).
    ArabicLetter = 13,
    /// Explicit right-to-left embedding (`RLE`, `U+202B`).
    RightToLeftEmbedding = 14,
    /// Explicit right-to-left override (`RLO`, `U+202E`).
    RightToLeftOverride = 15,
    /// Explicit pop directional format (`PDF`, `U+202C`).
    PopDirectionalFormat = 16,
    /// Weak nonspacing mark (`NSM`).
    NonspacingMark = 17,
    /// Weak boundary neutral (`BN`).
    BoundaryNeutral = 18,
    /// Explicit first strong isolate (`FSI`, `U+2068`).
    FirstStrongIsolate = 19,
    /// Explicit left-to-right isolate (`LRI`, `U+2066`).
    LeftToRightIsolate = 20,
    /// Explicit right-to-left isolate (`RLI`, `U+2067`).
    RightToLeftIsolate = 21,
    /// Explicit pop directional isolate (`PDI`, `U+2069`).
    PopDirectionalIsolate = 22,
}

/// UAX #9 `Bidi_Paired_Bracket_Type` property values used by rule N0 (BD16).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineBidiPairedBracketType: u8 {
    /// Not a paired bracket character (`n`).
    None = 0,
    /// Opening paired bracket (`o`).
    Open = 1,
    /// Closing paired bracket (`c`).
    Close = 2,
}

/// Mirroring glyph and paired bracket metadata for a Unicode scalar value.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiMirroringGlyph {
    /// Canonical paired mirroring scalar value if this character is mirrored, or `null`.
    mirroring_glyph: u32? = null;
    /// Whether the character is an opening bracket, closing bracket, or neither.
    paired_bracket_type: EngineBidiPairedBracketType = .None;
}

/// Precomputed per-character bidi input item for `EngineBidiResolver.resolve`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiCharInput {
    /// Unicode scalar value of the character.
    cp: u32 = 0;
    /// Initial UAX #9 `Bidi_Class` for the character.
    bidi_class: EngineBidiClass = .OtherNeutral;
    /// Paired bracket and mirroring metadata for rule N0.
    bracket: EngineBidiMirroringGlyph = EngineBidiMirroringGlyph{};
}

/// Recorded bracket occurrence in the input character stream.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiBracketEntry {
    /// Logical character index within the resolved text.
    index: usize = 0;
    /// Unicode scalar value of the bracket character.
    cp: u32 = 0;
    /// Mirroring glyph and open/close bracket classification.
    bracket: EngineBidiMirroringGlyph = EngineBidiMirroringGlyph{};
}

/// Matched opening/closing bracket pair indices produced by UAX #9 BD16.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiBracketPair {
    /// Logical index of the opening bracket.
    open: usize = 0;
    /// Logical index of the closing bracket.
    close: usize = 0;
}

// ============================================================================
// Bitmask Helpers & Classification Constants
// ============================================================================

/// Turns a bidi class into a single bit, for cheap set membership testing.
pub fn engineBidiMask(t: EngineBidiClass): u32 {
    const bit: u5 = switch (t) {
        .LeftToRight => 0,
        .RightToLeft => 1,
        .EuropeanNumber => 2,
        .EuropeanSeparator => 3,
        .EuropeanTerminator => 4,
        .ArabicNumber => 5,
        .CommonSeparator => 6,
        .ParagraphSeparator => 7,
        .SegmentSeparator => 8,
        .WhiteSpace => 9,
        .OtherNeutral => 10,
        .LeftToRightEmbedding => 11,
        .LeftToRightOverride => 12,
        .ArabicLetter => 13,
        .RightToLeftEmbedding => 14,
        .RightToLeftOverride => 15,
        .PopDirectionalFormat => 16,
        .NonspacingMark => 17,
        .BoundaryNeutral => 18,
        .FirstStrongIsolate => 19,
        .LeftToRightIsolate => 20,
        .RightToLeftIsolate => 21,
        .PopDirectionalIsolate => 22,
    };
    return (@as(u32, 1)) << bit;
}

/// Bitmask matching explicit embedding and override initiators (`RLE`, `LRE`, `RLO`, `LRO`).
pub const ENGINE_BIDI_OVERRIDE_MASK: u32 =
    (@as(u32, 1) << 14) | (@as(u32, 1) << 11) | (@as(u32, 1) << 15) | (@as(u32, 1) << 12);

/// Bitmask matching explicit directional isolate initiators (`RLI`, `LRI`, `FSI`).
pub const ENGINE_BIDI_ISOLATE_MASK: u32 =
    (@as(u32, 1) << 21) | (@as(u32, 1) << 20) | (@as(u32, 1) << 19);

/// Bitmask matching all explicit directional formatting initiators (`OVERRIDE_MASK | ISOLATE_MASK`).
pub const ENGINE_BIDI_EXPLICIT_MASK: u32 =
    ENGINE_BIDI_OVERRIDE_MASK | ENGINE_BIDI_ISOLATE_MASK;

/// Bitmask matching explicit right-to-left initiators (`RLE`, `RLO`, `RLI`).
pub const ENGINE_BIDI_RTL_MASK: u32 =
    (@as(u32, 1) << 14) | (@as(u32, 1) << 15) | (@as(u32, 1) << 21);

/// Bitmask matching formatting characters logically removed by UAX #9 rule X9 (`RLE`, `LRE`, `RLO`, `LRO`, `PDF`, `BN`).
pub const ENGINE_BIDI_REMOVED_BY_X9_MASK: u32 =
    ENGINE_BIDI_OVERRIDE_MASK | (@as(u32, 1) << 16) | (@as(u32, 1) << 18);

/// Bitmask matching any class that triggers full UAX #9 BiDi resolution (explicit controls, `R`, `AL`, `AN`).
pub const ENGINE_BIDI_BIDI_MASK: u32 =
    ENGINE_BIDI_EXPLICIT_MASK | (@as(u32, 1) << 1) | (@as(u32, 1) << 13) | (@as(u32, 1) << 5);

/// Bitmask matching classes reset to the paragraph base level at line ends per UAX #9 rule L1 and § 5.2.
pub const ENGINE_BIDI_RESET_MASK: u32 =
    ENGINE_BIDI_ISOLATE_MASK
    | ENGINE_BIDI_REMOVED_BY_X9_MASK
    | (@as(u32, 1) << 22)
    | (@as(u32, 1) << 9)
    | (@as(u32, 1) << 8)
    | (@as(u32, 1) << 7);

/// Returns a default bidi type for a level.
pub fn engineBidiTypeFromLevel(level: EngineBidiLevel): EngineBidiClass {
    if (level.isLtr()) {
        return .LeftToRight;
    } else {
        return .RightToLeft;
    }
}

/// Returns whether the character needs bidirectional resolution.
pub fn engineBidiNeedsResolution(bidi_class: EngineBidiClass): bool {
    return (engineBidiMask(bidi_class) & ENGINE_BIDI_BIDI_MASK) != 0;
}

/// Returns whether `ty` is an explicit isolate initiator (LRI, RLI, FSI).
pub fn engineBidiIsIsolateInitiator(ty: EngineBidiClass): bool {
    return (engineBidiMask(ty) & ENGINE_BIDI_ISOLATE_MASK) != 0;
}

/// Returns whether `ty` is removed by UAX #9 rule X9 (LRE, RLE, LRO, RLO, PDF, BN).
pub fn engineBidiIsRemovedByX9(ty: EngineBidiClass): bool {
    return (engineBidiMask(ty) & ENGINE_BIDI_REMOVED_BY_X9_MASK) != 0;
}

/// Whether UAX #9 rule L1 resets characters of this class to the paragraph level when they
/// are part of the whitespace ending a line.
///
/// Following UAX #9 § 5.2, this includes the characters removed by rule X9.
pub fn engineBidiIsResetAtLineEnd(ty: EngineBidiClass): bool {
    return (engineBidiMask(ty) & ENGINE_BIDI_RESET_MASK) != 0;
}

/// Advances from `offset` while `types[idx] == ty`, returning the exclusive end index.
fn engineBidiFindLimit(types: []const EngineBidiClass, offset: usize, ty: EngineBidiClass): usize {
    let idx = offset;
    while (idx < types.len) {
        if (types[idx] != ty) {
            break;
        }
        idx += 1;
    }
    return idx;
}

/// Advances from `offset` while `engineBidiMask(types[idx]) & mask_bits != 0`, returning the exclusive end index.
fn engineBidiFindLimitByMask(types: []const EngineBidiClass, offset: usize, mask_bits: u32): usize {
    let idx = offset;
    while (idx < types.len) {
        if ((engineBidiMask(types[idx]) & mask_bits) == 0) {
            break;
        }
        idx += 1;
    }
    return idx;
}

// ============================================================================
// Unicode UAX #9 Codepoint Classification & Paired Bracket Lookup
// ============================================================================

/// Classifies a Unicode scalar value into its full UAX #9 `EngineBidiClass`.
pub fn engineBidiClassForCodepoint(cp: u32): EngineBidiClass {
    // Explicit directional formatting characters (X1-X8)
    if (cp == 0x202A) return .LeftToRightEmbedding;
    if (cp == 0x202B) return .RightToLeftEmbedding;
    if (cp == 0x202C) return .PopDirectionalFormat;
    if (cp == 0x202D) return .LeftToRightOverride;
    if (cp == 0x202E) return .RightToLeftOverride;
    if (cp == 0x2066) return .LeftToRightIsolate;
    if (cp == 0x2067) return .RightToLeftIsolate;
    if (cp == 0x2068) return .FirstStrongIsolate;
    if (cp == 0x2069) return .PopDirectionalIsolate;

    // Paragraph & segment separators
    if (cp == 0x000A || cp == 0x000D || cp == 0x001C || cp == 0x001D || cp == 0x001E || cp == 0x0085 || cp == 0x2029) {
        return .ParagraphSeparator;
    }
    if (cp == 0x0009 || cp == 0x000B || cp == 0x001F) {
        return .SegmentSeparator;
    }

    // Whitespace
    if (cp == 0x000C || cp == 0x0020 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x205F || cp == 0x3000) {
        return .WhiteSpace;
    }

    // Boundary Neutral (default ignorables, control chars, ZWSP/WJ/FEFF)
    if (cp <= 0x0008 || (cp >= 0x000E && cp <= 0x001B) || (cp >= 0x007F && cp <= 0x0084) || (cp >= 0x0086 && cp <= 0x009F)
        || cp == 0x00AD || cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x2060
        || (cp >= 0x2061 && cp <= 0x2064) || cp == 0xFEFF) {
        return .BoundaryNeutral;
    }

    // Explicit directional marks
    if (cp == 0x200E) return .LeftToRight;
    if (cp == 0x200F) return .RightToLeft;
    if (cp == 0x061C) return .ArabicLetter;

    // ASCII fast path
    if (cp < 0x80) {
        if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')) return .LeftToRight;
        if (cp >= '0' && cp <= '9') return .EuropeanNumber;
        if (cp == '+' || cp == '-') return .EuropeanSeparator;
        if (cp == '#' || cp == '$' || cp == '%') return .EuropeanTerminator;
        if (cp == ',' || cp == '.' || cp == '/' || cp == ':') return .CommonSeparator;
        return .OtherNeutral;
    }

    // Common non-ASCII numeric / separator / terminator classes
    if (cp == 0x00A0 || cp == 0x060C || cp == 0x202F || cp == 0x2044 || cp == 0xFE50 || cp == 0xFE52 || cp == 0xFE55 || cp == 0xFF0C || cp == 0xFF0E || cp == 0xFF0F || cp == 0xFF1A) {
        return .CommonSeparator;
    }
    if (cp == 0x00A2 || cp == 0x00A3 || cp == 0x00A4 || cp == 0x00A5 || cp == 0x00B0 || cp == 0x00B1 || cp == 0x2030 || cp == 0x2031 || (cp >= 0x20A0 && cp <= 0x20CF)) {
        return .EuropeanTerminator;
    }
    if ((cp >= 0x0660 && cp <= 0x0669) || cp == 0x066B || cp == 0x066C) {
        return .ArabicNumber;
    }
    if (cp >= 0x06F0 && cp <= 0x06F9) {
        return .EuropeanNumber;
    }

    // Nonspacing combining marks
    if ((cp >= 0x0300 && cp <= 0x036F)
        || (cp >= 0x0483 && cp <= 0x0489)
        || (cp >= 0x0591 && cp <= 0x05BD)
        || cp == 0x05BF || cp == 0x05C1 || cp == 0x05C2 || cp == 0x05C4 || cp == 0x05C5 || cp == 0x05C7
        || (cp >= 0x0610 && cp <= 0x061A)
        || (cp >= 0x064B && cp <= 0x065F)
        || cp == 0x0670
        || (cp >= 0x06D6 && cp <= 0x06DC)
        || (cp >= 0x06DF && cp <= 0x06E4)
        || cp == 0x06E7 || cp == 0x06E8
        || (cp >= 0x06EA && cp <= 0x06ED)
        || (cp >= 0x0730 && cp <= 0x074A)
        || (cp >= 0x20D0 && cp <= 0x20FF)
        || (cp >= 0xFE00 && cp <= 0xFE0F)
        || (cp >= 0xFE20 && cp <= 0xFE2F)) {
        return .NonspacingMark;
    }

    // Strong RTL scripts: Hebrew, Syriac, Thaana, NKo, Samaritan, Mandaic, etc.
    if ((cp >= 0x0590 && cp <= 0x05FF)
        || (cp >= 0x07C0 && cp <= 0x085F)
        || (cp >= 0xFB1D && cp <= 0xFB4F)
        || (cp >= 0x10800 && cp <= 0x10FFF)
        || (cp >= 0x1E800 && cp <= 0x1EEFF)) {
        return .RightToLeft;
    }

    // Arabic Letter (AL) scripts: Arabic, Syriac, Thaana, Arabic Presentation Forms
    if ((cp >= 0x0600 && cp <= 0x06FF)
        || (cp >= 0x0700 && cp <= 0x07BF)
        || (cp >= 0x0860 && cp <= 0x08FF)
        || (cp >= 0xFB50 && cp <= 0xFDFF)
        || (cp >= 0xFE70 && cp <= 0xFEFF)) {
        return .ArabicLetter;
    }

    // Common neutral punctuation, symbols, and emoji ranges
    if ((cp >= 0x2010 && cp <= 0x2027)
        || (cp >= 0x2032 && cp <= 0x205E)
        || (cp >= 0x2190 && cp <= 0x2BFF)
        || (cp >= 0x3001 && cp <= 0x303F)
        || (cp >= 0xFF01 && cp <= 0xFF0B)
        || (cp >= 0xFF1B && cp <= 0xFF20)
        || (cp >= 0xFF3B && cp <= 0xFF40)
        || (cp >= 0xFF5B && cp <= 0xFF65)
        || (cp >= 0x1F300 && cp <= 0x1FAFF)) {
        return .OtherNeutral;
    }

    return .LeftToRight;
}

/// Returns the paired bracket type and mirroring glyph for UAX #9 rule N0.
pub fn engineBidiMirroringGlyph(cp: u32): EngineBidiMirroringGlyph {
    return switch (cp) {
        '(' => EngineBidiMirroringGlyph{ mirroring_glyph: ')', paired_bracket_type: .Open },
        ')' => EngineBidiMirroringGlyph{ mirroring_glyph: '(', paired_bracket_type: .Close },
        '[' => EngineBidiMirroringGlyph{ mirroring_glyph: ']', paired_bracket_type: .Open },
        ']' => EngineBidiMirroringGlyph{ mirroring_glyph: '[', paired_bracket_type: .Close },
        '{' => EngineBidiMirroringGlyph{ mirroring_glyph: '}', paired_bracket_type: .Open },
        '}' => EngineBidiMirroringGlyph{ mirroring_glyph: '{', paired_bracket_type: .Close },
        0x0F3A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x0F3B, paired_bracket_type: .Open },
        0x0F3B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x0F3A, paired_bracket_type: .Close },
        0x0F3C => EngineBidiMirroringGlyph{ mirroring_glyph: 0x0F3D, paired_bracket_type: .Open },
        0x0F3D => EngineBidiMirroringGlyph{ mirroring_glyph: 0x0F3C, paired_bracket_type: .Close },
        0x169B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x169C, paired_bracket_type: .Open },
        0x169C => EngineBidiMirroringGlyph{ mirroring_glyph: 0x169B, paired_bracket_type: .Close },
        0x2045 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2046, paired_bracket_type: .Open },
        0x2046 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2045, paired_bracket_type: .Close },
        0x207D => EngineBidiMirroringGlyph{ mirroring_glyph: 0x207E, paired_bracket_type: .Open },
        0x207E => EngineBidiMirroringGlyph{ mirroring_glyph: 0x207D, paired_bracket_type: .Close },
        0x208D => EngineBidiMirroringGlyph{ mirroring_glyph: 0x208E, paired_bracket_type: .Open },
        0x208E => EngineBidiMirroringGlyph{ mirroring_glyph: 0x208D, paired_bracket_type: .Close },
        0x2308 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2309, paired_bracket_type: .Open },
        0x2309 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2308, paired_bracket_type: .Close },
        0x230A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x230B, paired_bracket_type: .Open },
        0x230B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x230A, paired_bracket_type: .Close },
        0x2329 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x232A, paired_bracket_type: .Open },
        0x232A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2329, paired_bracket_type: .Close },
        0x2768 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2769, paired_bracket_type: .Open },
        0x2769 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2768, paired_bracket_type: .Close },
        0x276A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276B, paired_bracket_type: .Open },
        0x276B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276A, paired_bracket_type: .Close },
        0x276C => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276D, paired_bracket_type: .Open },
        0x276D => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276C, paired_bracket_type: .Close },
        0x276E => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276F, paired_bracket_type: .Open },
        0x276F => EngineBidiMirroringGlyph{ mirroring_glyph: 0x276E, paired_bracket_type: .Close },
        0x2770 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2771, paired_bracket_type: .Open },
        0x2771 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2770, paired_bracket_type: .Close },
        0x2772 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2773, paired_bracket_type: .Open },
        0x2773 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2772, paired_bracket_type: .Close },
        0x2774 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2775, paired_bracket_type: .Open },
        0x2775 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x2774, paired_bracket_type: .Close },
        0x27E6 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27E7, paired_bracket_type: .Open },
        0x27E7 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27E6, paired_bracket_type: .Close },
        0x27E8 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27E9, paired_bracket_type: .Open },
        0x27E9 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27E8, paired_bracket_type: .Close },
        0x27EA => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27EB, paired_bracket_type: .Open },
        0x27EB => EngineBidiMirroringGlyph{ mirroring_glyph: 0x27EA, paired_bracket_type: .Close },
        0x3008 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3009, paired_bracket_type: .Open },
        0x3009 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3008, paired_bracket_type: .Close },
        0x300A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300B, paired_bracket_type: .Open },
        0x300B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300A, paired_bracket_type: .Close },
        0x300C => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300D, paired_bracket_type: .Open },
        0x300D => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300C, paired_bracket_type: .Close },
        0x300E => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300F, paired_bracket_type: .Open },
        0x300F => EngineBidiMirroringGlyph{ mirroring_glyph: 0x300E, paired_bracket_type: .Close },
        0x3010 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3011, paired_bracket_type: .Open },
        0x3011 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3010, paired_bracket_type: .Close },
        0x3014 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3015, paired_bracket_type: .Open },
        0x3015 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3014, paired_bracket_type: .Close },
        0x3016 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3017, paired_bracket_type: .Open },
        0x3017 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3016, paired_bracket_type: .Close },
        0x3018 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3019, paired_bracket_type: .Open },
        0x3019 => EngineBidiMirroringGlyph{ mirroring_glyph: 0x3018, paired_bracket_type: .Close },
        0x301A => EngineBidiMirroringGlyph{ mirroring_glyph: 0x301B, paired_bracket_type: .Open },
        0x301B => EngineBidiMirroringGlyph{ mirroring_glyph: 0x301A, paired_bracket_type: .Close },
        0xFF08 => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF09, paired_bracket_type: .Open },
        0xFF09 => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF08, paired_bracket_type: .Close },
        0xFF3B => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF3D, paired_bracket_type: .Open },
        0xFF3D => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF3B, paired_bracket_type: .Close },
        0xFF5B => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF5D, paired_bracket_type: .Open },
        0xFF5D => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF5B, paired_bracket_type: .Close },
        0xFF5F => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF60, paired_bracket_type: .Open },
        0xFF60 => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF5F, paired_bracket_type: .Close },
        0xFF62 => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF63, paired_bracket_type: .Open },
        0xFF63 => EngineBidiMirroringGlyph{ mirroring_glyph: 0xFF62, paired_bracket_type: .Close },
        else => EngineBidiMirroringGlyph{},
    };
}

// ============================================================================
// Internal Run, Explicit Level Stack (max depth 125), & Bracket Stack (max 63)
// ============================================================================

/// A level run within a paragraph, optionally chained into an isolating run sequence (UAX #9 BD7 / BD13).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiRun {
    /// Uniform embedding level of every character in this level run.
    level: EngineBidiLevel = EngineBidiLevel{};
    /// `true` if the last non-X9 character in this run is an isolate initiator (`LRI`/`RLI`/`FSI`).
    ends_with_isolate: bool = false;
    /// `true` if the first non-X9 character in this run is `PopDirectionalIsolate` (`PDI`).
    starts_with_pdi: bool = false;
    /// Start-of-sequence directional type (`L` or `R`) computed per UAX #9 X10.
    sos: EngineBidiClass = .OtherNeutral;
    /// End-of-sequence directional type (`L` or `R`) computed per UAX #9 X10.
    eos: EngineBidiClass = .OtherNeutral;
    /// Inclusive logical start index of the run.
    start: usize = 0;
    /// Exclusive logical end index of the run.
    end: usize = 0;
    /// `true` if this run has already been chained as a continuation of an earlier isolating run sequence.
    in_sequence: bool = false;
    /// Index of the next run in the same isolating run sequence, or `null` if this run terminates the sequence.
    next: usize? = null;

    /// Creates a new level run spanning `start..end`.
    pub static fn new(level: EngineBidiLevel, start: usize, end: usize): EngineBidiRun {
        return EngineBidiRun{
            level: level,
            ends_with_isolate: false,
            starts_with_pdi: false,
            sos: .OtherNeutral,
            eos: .OtherNeutral,
            start: start,
            end: end,
            in_sequence: false,
            next: null,
        };
    }
}

/// Maximum explicit embedding/isolate stack depth per UAX #9 (125).
pub const ENGINE_BIDI_MAX_STACK: usize = 125;

/// Fixed-capacity directional status stack for UAX #9 rules X1–X8.
pub struct EngineBidiStack {
    embedding_level: [ENGINE_BIDI_MAX_STACK + 1]EngineBidiLevel = undefined;
    override_status: [ENGINE_BIDI_MAX_STACK + 1]EngineBidiClass = undefined;
    isolate_status: [ENGINE_BIDI_MAX_STACK + 1]bool = undefined;
    depth: usize = 0;

    /// Initializes an empty directional status stack.
    pub static fn new(): EngineBidiStack {
        let s = EngineBidiStack{ depth: 0 };
        let i: usize = 0;
        while (i <= ENGINE_BIDI_MAX_STACK) : (i += 1) {
            s.embedding_level[i] = EngineBidiLevel.new(0);
            s.override_status[i] = .OtherNeutral;
            s.isolate_status[i] = false;
        }
        return s;
    }

    /// Pushes a directional status entry onto the stack.
    pub fn push(*_, level: EngineBidiLevel, override_status: EngineBidiClass, isolate_status: bool) {
        const d = _.depth;
        _.embedding_level[d] = level;
        _.override_status[d] = override_status;
        _.isolate_status[d] = isolate_status;
        _.depth += 1;
    }

    /// Pops the top directional status entry, preserving the base entry.
    pub fn pop(*_) {
        if (_.depth > 1) {
            _.depth -= 1;
        }
    }

    /// Returns the current embedding level on top of the stack.
    pub fn embeddingLevel(): EngineBidiLevel {
        return _.embedding_level[_.depth - 1];
    }

    /// Returns the current directional override status on top of the stack.
    pub fn overrideStatus(): EngineBidiClass {
        return _.override_status[_.depth - 1];
    }

    /// Returns the current directional isolate status on top of the stack.
    pub fn isolateStatus(): bool {
        return _.isolate_status[_.depth - 1];
    }
}

/// Maximum paired bracket stack depth defined by UAX #9 BD16 (63).
pub const ENGINE_BIDI_MAX_BRACKET_STACK: usize = 63;

/// Single opener entry stored in `EngineBidiBracketStack`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBidiBracketOpener {
    /// Index of the opening bracket within the current isolating run sequence.
    offset: usize = 0;
    /// Expected closing bracket Unicode scalar value.
    closer: u32 = 0;
}

/// Fixed-capacity paired bracket stack for UAX #9 rule N0 / BD16.
pub struct EngineBidiBracketStack {
    openers: [ENGINE_BIDI_MAX_BRACKET_STACK]EngineBidiBracketOpener = undefined;
    depth: usize = 0;

    /// Creates an empty bracket stack.
    pub static fn new(): EngineBidiBracketStack {
        let s = EngineBidiBracketStack{ depth: 0 };
        let i: usize = 0;
        while (i < ENGINE_BIDI_MAX_BRACKET_STACK) : (i += 1) {
            s.openers[i] = EngineBidiBracketOpener{ offset: 0, closer: 0 };
        }
        return s;
    }

    /// Pushes an opening bracket offset and its expected closing scalar value.
    pub fn push(*_, offset: usize, closer: u32) {
        _.openers[_.depth] = EngineBidiBracketOpener{ offset: offset, closer: closer };
        _.depth += 1;
    }

    /// Searches top-down for a matching opening bracket and pops down to it.
    pub fn findAndPop(*_, closer: u32): usize? {
        if (_.depth == 0) {
            return null;
        }
        let i = _.depth;
        while (i > 0) {
            i -= 1;
            const c = _.openers[i].closer;
            if (c == closer
                || (c == 0x232A && closer == 0x3009)
                || (c == 0x3009 && closer == 0x232A)) {
                _.depth = i;
                return _.openers[i].offset;
            }
        }
        return null;
    }
}

// ============================================================================
// EngineBidiResolver
// ============================================================================

/// Resolver for the Unicode Bidirectional Algorithm (UAX #9).
///
/// Reuses internal scratch buffers across calls to [`EngineBidiResolver.resolve`] and
/// [`EngineBidiResolver.resolveText`]. Implements:
/// - **P1 – P3**: Paragraph splitting and base embedding level detection.
/// - **X1 – X10**: Explicit embeddings, overrides, isolates, X9 retention, and isolating run sequences.
/// - **W1 – W7**: Weak type resolution.
/// - **N0 – N2**: Paired bracket algorithm (BD16) and neutral resolution.
/// - **I1 – I2**: Implicit embedding level assignment.
/// - **L1**: Paragraph/segment separator and trailing whitespace level reset.
pub struct EngineBidiResolver {
    /// Backing allocator for all reusable scratch lists.
    allocator: std.mem.Allocator;
    /// Resolved base embedding level of the text.
    base_level: EngineBidiLevel = EngineBidiLevel{};
    /// Resolved embedding levels indexed by logical character position.
    levels: ManagedVec<EngineBidiLevel> = ManagedVec<EngineBidiLevel>.init(std.heap.page_allocator);
    /// Original unmutated `Bidi_Class` per input character.
    initial_types: ManagedVec<EngineBidiClass> = ManagedVec<EngineBidiClass>.init(std.heap.page_allocator);
    /// Working `Bidi_Class` buffer mutated during X1–X8 and per-sequence W1–N2 passes.
    types: ManagedVec<EngineBidiClass> = ManagedVec<EngineBidiClass>.init(std.heap.page_allocator);
    /// Sorted list of paired bracket occurrences in the input stream.
    brackets: ManagedVec<EngineBidiBracketEntry> = ManagedVec<EngineBidiBracketEntry>.init(std.heap.page_allocator);
    /// Matched opening/closing bracket pairs resolved during N0.
    bracket_pairs: ManagedVec<EngineBidiBracketPair> = ManagedVec<EngineBidiBracketPair>.init(std.heap.page_allocator);
    /// Level runs partitioned per paragraph for isolating run sequence construction (X10).
    runs: ManagedVec<EngineBidiRun> = ManagedVec<EngineBidiRun>.init(std.heap.page_allocator);
    /// Mapping from isolating run sequence positions back to logical character indices.
    indices: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);
    /// Internal resolver status flags (bit 0 = fast all-LTR path taken).
    flags: u16 = 0;

    /// Creates a new `EngineBidiResolver` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): EngineBidiResolver {
        return EngineBidiResolver{
            allocator: allocator,
            levels: ManagedVec<EngineBidiLevel>.init(allocator),
            initial_types: ManagedVec<EngineBidiClass>.init(allocator),
            types: ManagedVec<EngineBidiClass>.init(allocator),
            brackets: ManagedVec<EngineBidiBracketEntry>.init(allocator),
            bracket_pairs: ManagedVec<EngineBidiBracketPair>.init(allocator),
            runs: ManagedVec<EngineBidiRun>.init(allocator),
            indices: ManagedVec<usize>.init(allocator),
        };
    }

    /// Releases all internal buffers owned by the resolver.
    pub fn deinit(*_) {
        _.levels.deinit();
        _.initial_types.deinit();
        _.types.deinit();
        _.brackets.deinit();
        _.bracket_pairs.deinit();
        _.runs.deinit();
        _.indices.deinit();
    }

    /// Returns the base level of the text.
    pub fn baseLevel(): EngineBidiLevel {
        return _.base_level;
    }

    /// Returns a slice of the resolved embedding levels per input character.
    pub fn levelsSlice(): []const EngineBidiLevel {
        return _.levels.items;
    }

    /// Returns `true` if the last resolution took the fast all-LTR path.
    pub fn isSimpleLtr(): bool {
        return (_.flags & 1) != 0;
    }

    /// Clears the resolver state.
    pub fn clear(*_) {
        _.initial_types.clearRetainingCapacity();
        _.levels.clearRetainingCapacity();
        _.types.clearRetainingCapacity();
        _.brackets.clearRetainingCapacity();
        _.bracket_pairs.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.indices.clearRetainingCapacity();
        _.flags = 0;
        _.base_level = EngineBidiLevel.new(0);
    }

    /// Resolves UTF-8 text with the specified base direction by classifying codepoints on the fly.
    pub fn resolveText(*_, text: []const u8, base_direction: BaseDirection): void! {
        let inputs = ManagedVec<EngineBidiCharInput>.init(_.allocator);
        let offset: usize = 0;
        while (offset < text.len) {
            const decoded = decodeUtf8Next(text, offset);
            inputs.push(EngineBidiCharInput{
                cp: decoded.cp,
                bidi_class: engineBidiClassForCodepoint(decoded.cp),
                bracket: engineBidiMirroringGlyph(decoded.cp),
            })?;
            offset = if (decoded.byte_end > offset) decoded.byte_end else offset + 1;
        }
        _.resolve(inputs.items, base_direction)?;
    }

    /// Resolves text with the specified base direction and precomputed types.
    pub fn resolve(*_, chars: []const EngineBidiCharInput, base_direction: BaseDirection): void! {
        _.clear();
        let needs_bidi = false;
        const len = chars.len;
        let idx: usize = 0;
        while (idx < len) : (idx += 1) {
            const item = chars[idx];
            const t = item.bidi_class;
            _.initial_types.push(t)?;

            if (item.bracket.paired_bracket_type != .None) {
                _.brackets.push(EngineBidiBracketEntry{
                    index: idx,
                    cp: item.cp,
                    bracket: item.bracket,
                })?;
            }

            needs_bidi = needs_bidi || ((engineBidiMask(t) & ENGINE_BIDI_BIDI_MASK) != 0);
        }
        _.base_level = switch (base_direction) {
            .Auto => EngineBidiResolver.defaultLevel(_.initial_types.items),
            .Ltr => EngineBidiLevel.new(0),
            .Rtl => EngineBidiLevel.new(1),
        };
        if (!needs_bidi && _.base_level.value == 0) {
            _.flags |= 1;
            _.levels.reserve(len)?;
            let k: usize = 0;
            while (k < len) : (k += 1) {
                _.levels.push(_.base_level)?;
            }
            return;
        }
        _.types.appendSlice(_.initial_types.items)?;
        _.levels.reserve(len)?;
        let z: usize = 0;
        while (z < len) : (z += 1) {
            _.levels.push(EngineBidiLevel.new(0))?;
        }

        let start: usize = 0;
        while (start < len) {
            // Each paragraph is handled separately, see UAX #9 P1:
            // <https://unicode.org/reports/tr9/#P1>.
            const end = _.resolveLevels(start);
            _.resolveRuns(start, end)?;
            let run_idx: usize = 0;
            while (run_idx < _.runs.items.len) : (run_idx += 1) {
                if (_.runs.items[run_idx].in_sequence) {
                    continue;
                }
                _.types.truncate(len);
                _.indices.clearRetainingCapacity();
                let cur = run_idx;
                const level = _.runs.items[run_idx].level;
                const sos = _.runs.items[run_idx].sos;
                let eos = _.runs.items[run_idx].eos;
                while (true) {
                    const run = _.runs.items[cur];
                    let pos = run.start;
                    while (pos < run.end) : (pos += 1) {
                        const ty = _.types.items[pos];
                        if (!engineBidiIsRemovedByX9(ty)) {
                            _.types.push(ty)?;
                            _.indices.push(pos)?;
                        }
                    }
                    eos = run.eos;
                    if (next_run := run.next) {
                        cur = next_run;
                    } else {
                        break;
                    }
                }
                _.resolveSequence(level.toU8(), sos, eos, _.indices.items.len)?;
            }
            start = end;
        }

        // UAX #9 Rule L1 (clauses 1-3) and X9 retained formatting levels.
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const t = _.initial_types.items[i];
            if (t == .SegmentSeparator || t == .ParagraphSeparator) {
                _.levels.items[i] = _.base_level;
                let j = i;
                while (j > 0) {
                    j -= 1;
                    const tj = _.initial_types.items[j];
                    if (engineBidiIsRemovedByX9(tj)) {
                        continue;
                    } else if (tj == .WhiteSpace
                        || engineBidiIsIsolateInitiator(tj)
                        || tj == .PopDirectionalIsolate) {
                        _.levels.items[j] = _.base_level;
                    } else {
                        break;
                    }
                }
            } else if (engineBidiIsRemovedByX9(t)) {
                if (i == 0) {
                    _.levels.items[i] = _.base_level;
                } else {
                    _.levels.items[i] = _.levels.items[i - 1];
                }
            }
        }
    }

    /// Applies UAX #9 Rule L1 (clause 4) to reset trailing whitespace/isolates/X9
    /// characters at the end of a wrapped line `line_start..line_end` to `base_level`.
    pub fn resetLineEndLevels(*_, line_start: usize, line_end: usize) {
        const end = if (line_end <= _.levels.items.len) line_end else _.levels.items.len;
        let i = end;
        while (i > line_start) {
            i -= 1;
            const t = _.initial_types.items[i];
            if (engineBidiIsResetAtLineEnd(t)) {
                _.levels.items[i] = _.base_level;
            } else {
                break;
            }
        }
    }

    /// Determines the paragraph embedding level per UAX #9 rules P2–P3.
    pub static fn defaultLevel(types: []const EngineBidiClass): EngineBidiLevel {
        let isolates: usize = 0;
        let i: usize = 0;
        while (i < types.len) : (i += 1) {
            const ty = types[i];
            switch (ty) {
                .RightToLeftIsolate, .LeftToRightIsolate, .FirstStrongIsolate => {
                    isolates += 1;
                },
                .PopDirectionalIsolate => {
                    if (isolates > 0) {
                        isolates -= 1;
                    }
                },
                .ParagraphSeparator => {
                    isolates = 0;
                },
                .LeftToRight, .RightToLeft, .ArabicLetter => {
                    if (isolates == 0) {
                        return if (ty == .LeftToRight) EngineBidiLevel.new(0) else EngineBidiLevel.new(1);
                    }
                },
                else => {},
            }
        }
        return EngineBidiLevel.new(0);
    }

    /// Determines the directional level for a First Strong Isolate (FSI) up to its matching PDI.
    pub static fn defaultLevelUntilPdi(types: []const EngineBidiClass): u8 {
        let isolates: usize = 0;
        let i: usize = 0;
        while (i < types.len) : (i += 1) {
            const ty = types[i];
            switch (ty) {
                .RightToLeftIsolate, .LeftToRightIsolate, .FirstStrongIsolate => {
                    isolates += 1;
                },
                .PopDirectionalIsolate => {
                    if (isolates > 0) {
                        isolates -= 1;
                    } else {
                        return 0;
                    }
                },
                .ParagraphSeparator => {
                    return 0;
                },
                .LeftToRight, .RightToLeft, .ArabicLetter => {
                    if (isolates == 0) {
                        return if (ty == .LeftToRight) 0 else 1;
                    }
                },
                else => {},
            }
        }
        return 0;
    }

    /// Resolves the levels of the paragraph starting at `start`, and returns the exclusive index of
    /// that paragraph's end.
    fn resolveLevels(*_, start: usize): usize {
        const base = _.base_level;
        const len = _.initial_types.items.len;
        let stack = EngineBidiStack.new();
        let overflow_isolates: usize = 0;
        let overflow_embedding: usize = 0;
        let valid_isolates: usize = 0;
        stack.push(base, .OtherNeutral, false);

        let i = start;
        while (i < len) : (i += 1) {
            const t = _.types.items[i];
            const tmask = engineBidiMask(t);
            if ((tmask & ENGINE_BIDI_EXPLICIT_MASK) != 0) {
                const is_isolate = (tmask & ENGINE_BIDI_ISOLATE_MASK) != 0;
                const is_rtl = if (t == .FirstStrongIsolate)
                    EngineBidiResolver.defaultLevelUntilPdi(_.initial_types.items[i + 1 ..]) == 1
                else
                    (tmask & ENGINE_BIDI_RTL_MASK) != 0;
                if (is_isolate) {
                    _.levels.items[i] = stack.embeddingLevel();
                    const os = stack.overrideStatus();
                    if (os != .OtherNeutral) {
                        _.types.items[i] = os;
                    }
                }
                const new_level = if (is_rtl)
                    stack.embeddingLevel().nextOdd()
                else
                    stack.embeddingLevel().nextEven();
                if (new_level.value <= EngineBidiLevel.MAX_VALUE
                    && overflow_isolates == 0
                    && overflow_embedding == 0) {
                    if (is_isolate) {
                        valid_isolates += 1;
                    }
                    const next_override: EngineBidiClass = if (t == .LeftToRightOverride)
                        .LeftToRight
                    else if (t == .RightToLeftOverride)
                        .RightToLeft
                    else
                        .OtherNeutral;
                    stack.push(new_level, next_override, is_isolate);
                } else if (is_isolate) {
                    overflow_isolates += 1;
                } else if (overflow_isolates == 0) {
                    overflow_embedding += 1;
                }
            } else if (t == .PopDirectionalIsolate) {
                if (overflow_isolates > 0) {
                    overflow_isolates -= 1;
                } else if (valid_isolates == 0) {
                    // empty
                } else {
                    overflow_embedding = 0;
                    while (!stack.isolateStatus()) {
                        stack.pop();
                    }
                    stack.pop();
                    valid_isolates -= 1;
                }
                _.levels.items[i] = stack.embeddingLevel();
                if (stack.overrideStatus() != .OtherNeutral) {
                    _.types.items[i] = stack.overrideStatus();
                }
            } else if (t == .PopDirectionalFormat) {
                _.levels.items[i] = stack.embeddingLevel();
                if (overflow_isolates > 0) {
                    // empty
                } else if (overflow_embedding > 0) {
                    overflow_embedding -= 1;
                } else if (!stack.isolateStatus() && stack.depth >= 2) {
                    stack.pop();
                }
            } else if (t == .ParagraphSeparator) {
                _.levels.items[i] = base;
                return i + 1;
            } else if (t != .BoundaryNeutral) {
                _.levels.items[i] = stack.embeddingLevel();
                if (stack.overrideStatus() != .OtherNeutral) {
                    _.types.items[i] = stack.overrideStatus();
                }
            }
        }
        return len;
    }

    /// Computes level runs and chains them into isolating run sequences (UAX #9 X10).
    fn resolveRuns(*_, para_start: usize, para_end: usize): void! {
        _.runs.clearRetainingCapacity();
        let start = para_start;
        while (start < para_end) {
            if (!engineBidiIsRemovedByX9(_.types.items[start])) {
                break;
            }
            start += 1;
        }
        if (start == para_end) {
            return;
        }
        let level = _.levels.items[start];
        let offset = para_start;
        let i = start + 1;
        while (i < para_end) : (i += 1) {
            if (engineBidiIsRemovedByX9(_.types.items[i])) {
                continue;
            }
            if (_.levels.items[i].value != level.value) {
                _.runs.push(EngineBidiRun.new(level, offset, i))?;
                offset = i;
                level = _.levels.items[i];
            }
        }
        if (offset < para_end) {
            _.runs.push(EngineBidiRun.new(level, offset, para_end))?;
        }

        let r: usize = 0;
        while (r < _.runs.items.len) : (r += 1) {
            while (_.runs.items[r].start < _.runs.items[r].end) {
                if (engineBidiIsRemovedByX9(_.types.items[_.runs.items[r].start])) {
                    _.runs.items[r].start += 1;
                } else {
                    break;
                }
            }
            while (_.runs.items[r].end > _.runs.items[r].start) {
                if (engineBidiIsRemovedByX9(_.types.items[_.runs.items[r].end - 1])) {
                    _.runs.items[r].end -= 1;
                } else {
                    break;
                }
            }
            if (_.runs.items[r].start == _.runs.items[r].end) {
                continue;
            }
            if (_.types.items[_.runs.items[r].start] == .PopDirectionalIsolate) {
                _.runs.items[r].starts_with_pdi = true;
            }
            let prev_level = _.base_level;
            let p = _.runs.items[r].start;
            while (p > para_start) {
                p -= 1;
                if (!engineBidiIsRemovedByX9(_.types.items[p])) {
                    prev_level = _.levels.items[p];
                    break;
                }
            }
            _.runs.items[r].sos = engineBidiTypeFromLevel(prev_level.max(_.runs.items[r].level));
            if (engineBidiIsIsolateInitiator(_.initial_types.items[_.runs.items[r].end - 1])) {
                _.runs.items[r].ends_with_isolate = true;
                _.runs.items[r].eos = engineBidiTypeFromLevel(_.base_level.max(_.runs.items[r].level));
            } else {
                let next_level = _.base_level;
                let n = _.runs.items[r].end;
                while (n < para_end) : (n += 1) {
                    if (!engineBidiIsRemovedByX9(_.types.items[n])) {
                        next_level = _.levels.items[n];
                        break;
                    }
                }
                _.runs.items[r].eos = engineBidiTypeFromLevel(next_level.max(_.runs.items[r].level));
            }
        }

        let a: usize = 0;
        while (a < _.runs.items.len) : (a += 1) {
            if (_.runs.items[a].ends_with_isolate) {
                const run_level = _.runs.items[a].level;
                let b = a + 1;
                while (b < _.runs.items.len) : (b += 1) {
                    if (_.runs.items[b].starts_with_pdi && _.runs.items[b].level.value == run_level.value) {
                        _.runs.items[a].next = b;
                        _.runs.items[b].in_sequence = true;
                        break;
                    }
                }
            }
        }
    }

    /// Binary searches `_.brackets` for the entry matching character index `target`.
    fn findBracketIndex(target: usize): usize? {
        let lo: usize = 0;
        let hi: usize = _.brackets.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.brackets.items[mid].index;
            if (cur == target) {
                return mid;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Resolves weak types (W1–W7), paired brackets (N0), neutral types (N1–N2),
    /// and implicit levels (I1–I2) for an isolating run sequence.
    fn resolveSequence(*_, level: u8, sos: EngineBidiClass, eos: EngineBidiClass, len: usize): void! {
        if (len == 0) {
            return;
        }
        const W1_MASK: u32 =
            (@as(u32, 1) << 20) | (@as(u32, 1) << 21) | (@as(u32, 1) << 19) | (@as(u32, 1) << 22);
        const W2_MASK: u32 =
            (@as(u32, 1) << 0) | (@as(u32, 1) << 1) | (@as(u32, 1) << 13);
        const W4_MASK: u32 =
            (@as(u32, 1) << 3) | (@as(u32, 1) << 6);

        let prev = sos;
        let prev_strong = prev;
        const seq_base = _.initial_types.items.len;
        let types = _.types.items[seq_base .. seq_base + len];

        let i: usize = 0;
        while (i < len) : (i += 1) {
            let t = types[i];
            const tmask = engineBidiMask(t);
            if (t == .NonspacingMark) {
                // W1
                types[i] = prev;
            } else {
                if ((tmask & W1_MASK) != 0) {
                    prev = .OtherNeutral;
                    continue;
                }
                if (t == .EuropeanNumber) {
                    // W2
                    if (prev_strong == .ArabicLetter) {
                        t = .ArabicNumber;
                        types[i] = t;
                    }
                } else if ((tmask & W2_MASK) != 0) {
                    prev_strong = t;
                    // W3
                    if (t == .ArabicLetter) {
                        t = .RightToLeft;
                        types[i] = t;
                    }
                } else if ((tmask & W4_MASK) != 0 && i + 1 < len) {
                    // W4
                    let next = types[i + 1];
                    if (next == .EuropeanNumber && prev_strong == .ArabicLetter) {
                        next = .ArabicNumber;
                    }
                    if (prev == .EuropeanNumber && next == .EuropeanNumber) {
                        t = .EuropeanNumber;
                        types[i] = t;
                    } else if (t == .CommonSeparator
                        && prev == .ArabicNumber
                        && next == .ArabicNumber) {
                        t = .ArabicNumber;
                        types[i] = t;
                    }
                }
                prev = t;
            }
        }

        // W5
        i = 0;
        while (i < len) {
            if (types[i] == .EuropeanTerminator) {
                const limit = engineBidiFindLimit(types, i, .EuropeanTerminator);
                let t = if (i == 0) sos else types[i - 1];
                if (t != .EuropeanNumber) {
                    t = if (limit == len) eos else types[limit];
                }
                if (t == .EuropeanNumber) {
                    let j = i;
                    while (j < limit) : (j += 1) {
                        types[j] = .EuropeanNumber;
                    }
                }
                i = limit;
            }
            i += 1;
        }

        // W6, W7
        const W6_MASK: u32 = (@as(u32, 1) << 3) | (@as(u32, 1) << 4) | (@as(u32, 1) << 6);
        prev_strong = sos;
        i = 0;
        while (i < len) : (i += 1) {
            const t = types[i];
            if ((engineBidiMask(t) & W6_MASK) != 0) {
                // W6
                types[i] = .OtherNeutral;
            } else if (t == .EuropeanNumber) {
                // W7
                if (prev_strong == .LeftToRight) {
                    types[i] = .LeftToRight;
                }
            } else if (t == .LeftToRight || t == .RightToLeft) {
                prev_strong = t;
            }
        }

        // N0 (Paired Brackets Algorithm, BD16)
        if (_.brackets.items.len > 0) {
            const base_brackets = _.bracket_pairs.items.len;
            let bracket_stack = EngineBidiBracketStack.new();
            i = 0;
            while (i < len) : (i += 1) {
                if (types[i] != .OtherNeutral) {
                    continue;
                }
                const char_index = _.indices.items[i];
                if (bidx := _.findBracketIndex(char_index)) {
                    const entry = _.brackets.items[bidx];
                    switch (entry.bracket.paired_bracket_type) {
                        .Open => {
                            if (bracket_stack.depth == ENGINE_BIDI_MAX_BRACKET_STACK) {
                                break;
                            }
                            if (closer_cp := entry.bracket.mirroring_glyph) {
                                bracket_stack.push(i, closer_cp);
                            }
                        },
                        .Close => {
                            if (open_idx := bracket_stack.findAndPop(entry.cp)) {
                                _.bracket_pairs.push(EngineBidiBracketPair{
                                    open: open_idx,
                                    close: i,
                                })?;
                            }
                        },
                        .None => {},
                    }
                }
            }
            if (_.bracket_pairs.items.len > base_brackets) {
                const embed_dir: EngineBidiClass = if ((level & 1) != 0) .RightToLeft else .LeftToRight;
                let pairs = _.bracket_pairs.items[base_brackets..];
                // Insertion sort by opening index (pairs count is small in practice).
                let s: usize = 1;
                while (s < pairs.len) : (s += 1) {
                    const key = pairs[s];
                    let k = s;
                    while (k > 0 && pairs[k - 1].open > key.open) {
                        pairs[k] = pairs[k - 1];
                        k -= 1;
                    }
                    pairs[k] = key;
                }

                let p: usize = 0;
                while (p < pairs.len) : (p += 1) {
                    const open_pos = pairs[p].open;
                    const close_pos = pairs[p].close;
                    let pair_dir: EngineBidiClass = .OtherNeutral;

                    let scan = open_pos + 1;
                    while (scan < close_pos) : (scan += 1) {
                        const dir: EngineBidiClass = switch (types[scan]) {
                            .EuropeanNumber, .ArabicNumber, .ArabicLetter, .RightToLeft => .RightToLeft,
                            .LeftToRight => .LeftToRight,
                            else => .OtherNeutral,
                        };
                        if (dir == .OtherNeutral) {
                            continue;
                        }
                        pair_dir = dir;
                        if (dir == embed_dir) {
                            break;
                        }
                    }
                    if (pair_dir == .OtherNeutral) {
                        pairs[p].open = _.indices.items[open_pos];
                        pairs[p].close = _.indices.items[close_pos];
                        continue;
                    }
                    if (pair_dir != embed_dir) {
                        pair_dir = sos;
                        let back = open_pos;
                        while (back > 0) {
                            back -= 1;
                            const dir: EngineBidiClass = switch (types[back]) {
                                .EuropeanNumber, .ArabicNumber, .ArabicLetter, .RightToLeft => .RightToLeft,
                                .LeftToRight => .LeftToRight,
                                else => .OtherNeutral,
                            };
                            if (dir != .OtherNeutral) {
                                pair_dir = dir;
                                break;
                            }
                        }
                        if (pair_dir == embed_dir || pair_dir == .OtherNeutral) {
                            pair_dir = embed_dir;
                        }
                    }
                    types[open_pos] = pair_dir;
                    types[close_pos] = pair_dir;

                    let nsm_a = open_pos + 1;
                    while (nsm_a < close_pos) : (nsm_a += 1) {
                        const idx_a = _.indices.items[nsm_a];
                        if (_.initial_types.items[idx_a] == .NonspacingMark) {
                            types[nsm_a] = pair_dir;
                        } else {
                            break;
                        }
                    }
                    let nsm_b = close_pos + 1;
                    while (nsm_b < len) : (nsm_b += 1) {
                        const idx_b = _.indices.items[nsm_b];
                        if (_.initial_types.items[idx_b] == .NonspacingMark) {
                            types[nsm_b] = pair_dir;
                        } else {
                            break;
                        }
                    }
                    pairs[p].open = _.indices.items[open_pos];
                    pairs[p].close = _.indices.items[close_pos];
                }
            }
        }

        // N1, N2
        const N_MASK: u32 =
            (@as(u32, 1) << 7)
            | (@as(u32, 1) << 8)
            | (@as(u32, 1) << 9)
            | (@as(u32, 1) << 10)
            | (@as(u32, 1) << 21)
            | (@as(u32, 1) << 20)
            | (@as(u32, 1) << 19)
            | (@as(u32, 1) << 22);
        i = 0;
        while (i < len) {
            const t = types[i];
            if ((engineBidiMask(t) & N_MASK) != 0) {
                const offset = i;
                const limit = engineBidiFindLimitByMask(types, offset, N_MASK);
                let leading: EngineBidiClass = .OtherNeutral;
                let trailing: EngineBidiClass = .OtherNeutral;
                if (offset == 0) {
                    leading = sos;
                } else {
                    leading = types[offset - 1];
                    if (leading == .ArabicNumber || leading == .EuropeanNumber) {
                        leading = .RightToLeft;
                    }
                }
                if (limit == len) {
                    trailing = eos;
                } else {
                    trailing = types[limit];
                    if (trailing == .ArabicNumber || trailing == .EuropeanNumber) {
                        trailing = .RightToLeft;
                    }
                }
                const resolved: EngineBidiClass = if (leading == trailing)
                    // N1
                    leading
                else if ((level & 1) != 0)
                    // N2
                    .RightToLeft
                else
                    .LeftToRight;
                let j = offset;
                while (j < limit) : (j += 1) {
                    types[j] = resolved;
                }
                i = limit - 1;
            }
            i += 1;
        }

        // Implicit levels (I1, I2)
        if ((level & 1) == 0) {
            // I1
            i = 0;
            while (i < len) : (i += 1) {
                const char_index = _.indices.items[i];
                const t = types[i];
                if (t == .RightToLeft) {
                    _.levels.items[char_index] = EngineBidiLevel.new(level + 1);
                } else if (t != .LeftToRight) {
                    _.levels.items[char_index] = EngineBidiLevel.new(level + 2);
                } else {
                    _.levels.items[char_index] = EngineBidiLevel.new(level);
                }
            }
        } else {
            // I2
            i = 0;
            while (i < len) : (i += 1) {
                const char_index = _.indices.items[i];
                const t = types[i];
                if (t != .RightToLeft) {
                    _.levels.items[char_index] = EngineBidiLevel.new(level + 1);
                } else {
                    _.levels.items[char_index] = EngineBidiLevel.new(level);
                }
            }
        }
    }
}

// ============================================================================
// UAX #9 Rule L2 Visual Reordering
// ============================================================================

/// Computes a visual ordering for a sequence of bidi runs based on raw `u8` levels (UAX #9 L2).
pub fn engineBidiReorder(order: []usize, levels: []const u8) {
    const len = order.len;
    if (len == 0) {
        return;
    }
    let max_level: u8 = 0;
    let lowest_odd_level: u8 = 255;
    let i: usize = 0;
    while (i < len) : (i += 1) {
        order[i] = i;
        const lv = if (i < levels.len) levels[i] else 0;
        if (lv > max_level) {
            max_level = lv;
        }
        if ((lv & 1) != 0 && lv < lowest_odd_level) {
            lowest_odd_level = lv;
        }
    }
    if (lowest_odd_level > max_level) {
        return;
    }
    let level_cur: u8 = max_level;
    while (true) {
        let pos: usize = 0;
        while (pos < len) {
            const pos_lv = if (pos < levels.len) levels[pos] else 0;
            if (pos_lv >= level_cur) {
                let end = pos + 1;
                while (end < len) {
                    const end_lv = if (end < levels.len) levels[end] else 0;
                    if (end_lv < level_cur) {
                        break;
                    }
                    end += 1;
                }
                let j = pos;
                let k = end - 1;
                while (j < k) {
                    const tmp = order[j];
                    order[j] = order[k];
                    order[k] = tmp;
                    j += 1;
                    k -= 1;
                }
                pos = end;
            }
            pos += 1;
        }
        if (level_cur == lowest_odd_level) {
            break;
        }
        level_cur -= 1;
    }
}

/// Computes a visual ordering for a sequence of `EngineBidiLevel` entries (UAX #9 L2).
pub fn engineBidiReorderLevels(order: []usize, levels: []const EngineBidiLevel) {
    const len = order.len;
    if (len == 0) {
        return;
    }
    let max_level: u8 = 0;
    let lowest_odd_level: u8 = 255;
    let i: usize = 0;
    while (i < len) : (i += 1) {
        order[i] = i;
        const lv = if (i < levels.len) levels[i].value else 0;
        if (lv > max_level) {
            max_level = lv;
        }
        if ((lv & 1) != 0 && lv < lowest_odd_level) {
            lowest_odd_level = lv;
        }
    }
    if (lowest_odd_level > max_level) {
        return;
    }
    let level_cur: u8 = max_level;
    while (true) {
        let pos: usize = 0;
        while (pos < len) {
            const pos_lv = if (pos < levels.len) levels[pos].value else 0;
            if (pos_lv >= level_cur) {
                let end = pos + 1;
                while (end < len) {
                    const end_lv = if (end < levels.len) levels[end].value else 0;
                    if (end_lv < level_cur) {
                        break;
                    }
                    end += 1;
                }
                let j = pos;
                let k = end - 1;
                while (j < k) {
                    const tmp = order[j];
                    order[j] = order[k];
                    order[k] = tmp;
                    j += 1;
                    k -= 1;
                }
                pos = end;
            }
            pos += 1;
        }
        if (level_cur == lowest_odd_level) {
            break;
        }
        level_cur -= 1;
    }
}

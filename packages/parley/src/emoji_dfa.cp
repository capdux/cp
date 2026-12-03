// Source: /data/dev/capsurf/vendor/parley/parley_emoji/src/lib.rs, types.rs, dfa.rs
// Copyright 2026 Christian Hansen and the Parley Authors
// SPDX-License-Identifier: MIT
//
// Adapted from <https://github.com/chansen/c-emoji> and `vendor/parley/parley_emoji/src/{lib,types,dfa}.rs`.
//
/// Emoji presentation resolution for text layout, translated from Christian Hansen's `c-emoji`.
///
/// Some Unicode characters and sequences can be displayed either as ordinary
/// text glyphs or as emoji. This module determines the preferred presentation
/// of a grapheme cluster from its Unicode emoji properties, variation selectors,
/// and sequence structure. The implementation recognizes the emoji
/// sequences defined by Unicode Technical Standard #51 (UTS #51).
///
/// In Parley, this impacts font selection for these clusters.
///
/// # Features
///
/// - `std` (enabled by default): Provided for forward compatibility with upstream `parley_emoji`.

const FEATURE_STD: bool = true;

@cfg(feature = "std")
const EMOJI_STD_COMPAT_ENABLED: bool = true;

/// Internal DFA state for Unicode emoji sequence recognition.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum EmojiState: u8 {
    /// No valid transition
    Reject = 0,
    /// Not inside any sequence
    Start = 1,

    /// Accepting — a complete sequence ends here (may be extended)
    Terminal = 2,
    /// Accepting — inside an emoji or emoji presentation sequence
    Emoji = 3,
    /// Accepting — inside an emoji modifier base sequence
    EmojiModifierBase = 4,
    /// Accepting — optional ZWJ continuation after VS16 or skin tone modifier
    OptionalZwj = 5,
    /// Accepting — keycap base followed by variation selector
    KeycapVs = 6,
    /// Accepting — black flag tag base (U+1F3F4)
    TagBase = 7,
    /// Accepting — first regional indicator
    RegionalIndicator = 8,

    /// Pending — inside a valid prefix, no complete sequence yet
    TagSpec = 9,
    /// Pending — tag base immediately followed by tag terminator without tag spec
    TagEmpty = 10,
    /// Pending — keycap base awaiting VS15/VS16 or combining enclosing keycap
    KeycapBase = 11,
    /// Pending — after ZWJ awaiting next emoji ZWJ element
    Zwj = 12,
}

pub const EMOJI_STATE_TERMINAL: u8 = 2;
pub const EMOJI_STATE_REGIONAL_INDICATOR: u8 = 8;

/// Converts a raw `u8` transition table entry back into an [`EmojiState`].
pub fn emojiStateFromU8(value: u8): EmojiState {
    return match (value) {
        1 => EmojiState.Start,
        2 => EmojiState.Terminal,
        3 => EmojiState.Emoji,
        4 => EmojiState.EmojiModifierBase,
        5 => EmojiState.OptionalZwj,
        6 => EmojiState.KeycapVs,
        7 => EmojiState.TagBase,
        8 => EmojiState.RegionalIndicator,
        9 => EmojiState.TagSpec,
        10 => EmojiState.TagEmpty,
        11 => EmojiState.KeycapBase,
        12 => EmojiState.Zwj,
        else => EmojiState.Reject,
    };
}

/// Returns true if the emoji state is rejected.
pub fn emojiStateIsRejected(state: EmojiState): bool {
    return state == EmojiState.Reject;
}

/// Returns true if the emoji state is started.
pub fn emojiStateIsStarted(state: EmojiState): bool {
    return state == EmojiState.Start;
}

/// Returns true if the emoji state is accepting.
pub fn emojiStateIsAccepting(state: EmojiState): bool {
    const curr: u8 = @intFromEnum(state);
    return EMOJI_STATE_TERMINAL <= curr && curr <= EMOJI_STATE_REGIONAL_INDICATOR;
}

/// Represents the category of an emoji segmentation.
///
/// <https://unicode.org/reports/tr51/#Definitions>
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum EmojiSegmentationCategory: u8 {
    /// Emoji property
    Emoji = 0,
    /// Emoji presentation property
    EmojiPresentation = 1,
    /// Emoji modifier property
    EmojiModifier = 2,
    /// Emoji modifier base property
    EmojiModifierBase = 3,
    /// `[0-9]` `#` `*`
    KeycapBase = 4,
    /// `0x20E3`
    KeycapEnd = 5,
    /// `0x1F3F4`
    TagBase = 6,
    /// `[0xE0030-0xE0039]` or `[0xE0061-0xE007A]`
    TagSpec = 7,
    /// `0xE007F`
    TagEnd = 8,
    /// Regional Indicator character
    RegionalIndicator = 9,
    /// `0xFE0E`
    Vs15 = 10,
    /// `0xFE0F`
    Vs16 = 11,
    /// `0x200D`
    Zwj = 12,
    /// Other character
    Other = 13,
}

/// Returns the category of the given codepoint and its UTS #51 properties.
///
/// The boolean arguments are the character's `Emoji`, `Emoji_Presentation`,
/// `Emoji_Modifier`, `Emoji_Modifier_Base` and `Regional_Indicator` properties.
///
/// <https://www.unicode.org/reports/tr51/tr51-29.html#Emoji_Properties>
pub fn emojiSegmentationCategoryFromCodepoint(
    cp: u32,
    is_emoji: bool,
    is_emoji_presentation: bool,
    is_emoji_modifier: bool,
    is_emoji_modifier_base: bool,
    is_regional_indicator: bool,
): EmojiSegmentationCategory {
    if ((cp >= 0x30 && cp <= 0x39) || cp == 0x23 || cp == 0x2A) {
        return EmojiSegmentationCategory.KeycapBase;
    }
    if (cp == 0x200D) return EmojiSegmentationCategory.Zwj;
    if (cp == 0x20E3) return EmojiSegmentationCategory.KeycapEnd;
    if (cp == 0xFE0E) return EmojiSegmentationCategory.Vs15;
    if (cp == 0xFE0F) return EmojiSegmentationCategory.Vs16;
    if (cp == 0x1F3F4) return EmojiSegmentationCategory.TagBase;
    if ((cp >= 0xE0030 && cp <= 0xE0039) || (cp >= 0xE0061 && cp <= 0xE007A)) {
        return EmojiSegmentationCategory.TagSpec;
    }
    if (cp == 0xE007F) return EmojiSegmentationCategory.TagEnd;

    if (is_regional_indicator) {
        return EmojiSegmentationCategory.RegionalIndicator;
    }
    if (is_emoji_modifier_base) {
        return EmojiSegmentationCategory.EmojiModifierBase;
    }
    if (is_emoji_modifier) {
        return EmojiSegmentationCategory.EmojiModifier;
    }
    if (is_emoji_presentation) {
        return EmojiSegmentationCategory.EmojiPresentation;
    }
    if (is_emoji) {
        return EmojiSegmentationCategory.Emoji;
    }
    return EmojiSegmentationCategory.Other;
}

/// Returns true if the category is a presentation selector, VS15 or VS16.
///
/// e.g.
///  - `U+270C + U+FE0E`: force text presentation
///  - `U+270C + U+FE0F`: force emoji presentation
pub fn emojiCategoryIsPresentationSelector(category: EmojiSegmentationCategory): bool {
    return category == EmojiSegmentationCategory.Vs15 || category == EmojiSegmentationCategory.Vs16;
}

/// High-level Unicode Emoji classification for standalone UTS #51 scanning.
///
/// Covers Regional Indicator, Keycap Base, Combining Enclosing Keycap,
/// Variation Selector 15/16, Zero Width Joiner, Skin Tone Modifier,
/// Tag Base/Spec/Term, Emoji Modifier Base, Emoji Presentation,
/// Extended Pictographic, and default Emoji characters.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum EmojiClass: u8 {
    /// Non-emoji character
    Other = 0,
    /// Regional Indicator (`U+1F1E6..=U+1F1FF`)
    RegionalIndicator = 1,
    /// Keycap base (`[0-9]`, `#`, `*`)
    KeycapBase = 2,
    /// Combining Enclosing Keycap (`U+20E3`)
    CombiningEnclosingKeycap = 3,
    /// Text presentation variation selector (`U+FE0E`)
    VariationSelector15 = 4,
    /// Emoji presentation variation selector (`U+FE0F`)
    VariationSelector16 = 5,
    /// Zero Width Joiner (`U+200D`)
    ZeroWidthJoiner = 6,
    /// Fitzpatrick Skin Tone Modifier (`U+1F3FB..=U+1F3FF`)
    SkinToneModifier = 7,
    /// Black Flag Tag Base (`U+1F3F4`)
    TagBase = 8,
    /// Tag Spec character (`U+E0030..=U+E0039`, `U+E0061..=U+E007A`)
    TagSpec = 9,
    /// Cancel Tag terminator (`U+E007F`)
    TagTerm = 10,
    /// Emoji Modifier Base (characters accepting Fitzpatrick skin tone modifiers)
    EmojiModifierBase = 11,
    /// Default Emoji_Presentation character
    EmojiPresentation = 12,
    /// Extended_Pictographic character (defaults to text presentation unless VS16/ZWJ)
    ExtendedPictographic = 13,
    /// Basic Emoji property character
    Emoji = 14,
}

/// Returns true if `cp` is a Unicode Regional Indicator (`U+1F1E6..=U+1F1FF`).
pub fn isRegionalIndicator(cp: u32): bool {
    return cp >= 0x1F1E6 && cp <= 0x1F1FF;
}

/// Returns true if `cp` is a Fitzpatrick Skin Tone Modifier (`U+1F3FB..=U+1F3FF`).
pub fn isEmojiModifier(cp: u32): bool {
    return cp >= 0x1F3FB && cp <= 0x1F3FF;
}

/// Returns true if `cp` has the UTS #51 `Emoji_Modifier_Base` property.
pub fn isEmojiModifierBase(cp: u32): bool {
    if (cp == 0x261D || cp == 0x26F9) return true;
    if (cp >= 0x270A && cp <= 0x270D) return true;
    if (cp == 0x1F385 || (cp >= 0x1F3C2 && cp <= 0x1F3C4) || cp == 0x1F3C7) return true;
    if (cp >= 0x1F3CA && cp <= 0x1F3CC) return true;
    if ((cp >= 0x1F442 && cp <= 0x1F443) || (cp >= 0x1F446 && cp <= 0x1F450)) return true;
    if ((cp >= 0x1F466 && cp <= 0x1F478) || cp == 0x1F47C) return true;
    if ((cp >= 0x1F481 && cp <= 0x1F483) || (cp >= 0x1F485 && cp <= 0x1F487)) return true;
    if (cp == 0x1F48F || cp == 0x1F491 || cp == 0x1F4AA) return true;
    if (cp >= 0x1F574 && cp <= 0x1F575) return true;
    if (cp == 0x1F57A || cp == 0x1F590 || (cp >= 0x1F595 && cp <= 0x1F596)) return true;
    if (cp >= 0x1F645 && cp <= 0x1F647) return true;
    if (cp >= 0x1F64B && cp <= 0x1F64F) return true;
    if (cp == 0x1F6A3 || (cp >= 0x1F6B4 && cp <= 0x1F6B6) || cp == 0x1F6C0 || cp == 0x1F6CC) return true;
    if (cp == 0x1F90C || cp == 0x1F90F || (cp >= 0x1F918 && cp <= 0x1F91F)) return true;
    if (cp == 0x1F926 || (cp >= 0x1F930 && cp <= 0x1F939) || (cp >= 0x1F93C && cp <= 0x1F93E)) return true;
    if (cp == 0x1F977 || (cp >= 0x1F9B5 && cp <= 0x1F9B6) || (cp >= 0x1F9B8 && cp <= 0x1F9B9)) return true;
    if (cp == 0x1F9BB || (cp >= 0x1F9CD && cp <= 0x1F9CF) || (cp >= 0x1F9D1 && cp <= 0x1F9DD)) return true;
    if (cp >= 0x1FAC3 && cp <= 0x1FAC5) return true;
    if (cp >= 0x1FAF0 && cp <= 0x1FAF8) return true;
    return false;
}

/// Returns true if `cp` has the UTS #51 `Emoji_Presentation` property (defaults to color emoji).
pub fn isEmojiPresentation(cp: u32): bool {
    if (cp == 0x231A || cp == 0x231B || (cp >= 0x23E9 && cp <= 0x23EC)) return true;
    if (cp == 0x23F0 || cp == 0x23F3 || cp == 0x25FD || cp == 0x25FE) return true;
    if (cp == 0x2614 || cp == 0x2615 || (cp >= 0x2648 && cp <= 0x2653)) return true;
    if (cp == 0x267F || cp == 0x2693 || cp == 0x26A1 || cp == 0x26AA || cp == 0x26AB) return true;
    if (cp == 0x26BD || cp == 0x26BE || cp == 0x26C4 || cp == 0x26C5 || cp == 0x26CE) return true;
    if (cp == 0x26D4 || cp == 0x26EA || cp == 0x26F2 || cp == 0x26F3 || cp == 0x26F5) return true;
    if (cp == 0x26FA || cp == 0x26FD || cp == 0x2705 || cp == 0x270A || cp == 0x270B) return true;
    if (cp == 0x2728 || cp == 0x274C || cp == 0x274E || (cp >= 0x2753 && cp <= 0x2755)) return true;
    if (cp == 0x2757 || (cp >= 0x2795 && cp <= 0x2797) || cp == 0x27B0 || cp == 0x27BF) return true;
    if (cp == 0x2B1B || cp == 0x2B1C || cp == 0x2B50 || cp == 0x2B55) return true;
    if (cp == 0x1F004 || cp == 0x1F0CF || cp == 0x1F18E || (cp >= 0x1F191 && cp <= 0x1F19A)) return true;
    if (cp >= 0x1F1E6 && cp <= 0x1F1FF) return true;
    if (cp == 0x1F201 || cp == 0x1F21A || cp == 0x1F22F || (cp >= 0x1F232 && cp <= 0x1F236)) return true;
    if (cp >= 0x1F238 && cp <= 0x1F23A) return true;
    if (cp == 0x1F250 || cp == 0x1F251) return true;
    if (cp >= 0x1F300 && cp <= 0x1F320) return true;
    if (cp >= 0x1F32D && cp <= 0x1F335) return true;
    if (cp >= 0x1F337 && cp <= 0x1F37C) return true;
    if (cp >= 0x1F37E && cp <= 0x1F393) return true;
    if (cp >= 0x1F3A0 && cp <= 0x1F3CA) return true;
    if (cp >= 0x1F3CF && cp <= 0x1F3D3) return true;
    if (cp >= 0x1F3E0 && cp <= 0x1F3F0) return true;
    if (cp == 0x1F3F4 || (cp >= 0x1F3F8 && cp <= 0x1F43E)) return true;
    if (cp == 0x1F440 || (cp >= 0x1F442 && cp <= 0x1F4FC)) return true;
    if (cp >= 0x1F4FF && cp <= 0x1F53D) return true;
    if (cp >= 0x1F54B && cp <= 0x1F54E) return true;
    if (cp >= 0x1F550 && cp <= 0x1F567) return true;
    if (cp == 0x1F57A || cp == 0x1F595 || cp == 0x1F596 || cp == 0x1F5A4) return true;
    if (cp >= 0x1F5FB && cp <= 0x1F64F) return true;
    if (cp >= 0x1F680 && cp <= 0x1F6C5) return true;
    if (cp == 0x1F6CC || (cp >= 0x1F6D0 && cp <= 0x1F6D2) || (cp >= 0x1F6D5 && cp <= 0x1F6D7)) return true;
    if (cp >= 0x1F6DC && cp <= 0x1F6DF) return true;
    if (cp == 0x1F6EB || cp == 0x1F6EC || (cp >= 0x1F6F4 && cp <= 0x1F6FC)) return true;
    if (cp >= 0x1F7E0 && cp <= 0x1F7EB) return true;
    if (cp == 0x1F7F0) return true;
    if (cp >= 0x1F90C && cp <= 0x1F93A) return true;
    if (cp >= 0x1F93C && cp <= 0x1F945) return true;
    if (cp >= 0x1F947 && cp <= 0x1FAFF) return true;
    return false;
}

/// Returns true if `cp` has the UTS #51 `Extended_Pictographic` or `Emoji` property.
pub fn isExtendedPictographic(cp: u32): bool {
    if (isEmojiPresentation(cp)) return true;
    if (cp == 0x00A9 || cp == 0x00AE || cp == 0x203C || cp == 0x2049) return true;
    if (cp == 0x2122 || cp == 0x2139 || (cp >= 0x2194 && cp <= 0x2199) || cp == 0x21A9 || cp == 0x21AA) return true;
    if (cp == 0x2328 || cp == 0x23CF || (cp >= 0x23ED && cp <= 0x23EF) || cp == 0x23F1 || cp == 0x23F2) return true;
    if (cp >= 0x23F8 && cp <= 0x23FA) return true;
    if (cp == 0x24C2 || cp == 0x25AA || cp == 0x25AB || cp == 0x25B6 || cp == 0x25C0) return true;
    if (cp >= 0x25FB && cp <= 0x25FE) return true;
    if (cp >= 0x2600 && cp <= 0x27BF) return true;
    if (cp == 0x2934 || cp == 0x2935 || (cp >= 0x2B05 && cp <= 0x2B07)) return true;
    if (cp == 0x3030 || cp == 0x303D || cp == 0x3297 || cp == 0x3299) return true;
    if (cp >= 0x1F000 && cp <= 0x1FAFF) return true;
    return false;
}

/// Classifies a single Unicode scalar value into [`EmojiClass`] using built-in UTS #51 ranges.
pub fn classifyEmojiCodepoint(cp: u32): EmojiClass {
    if ((cp >= 0x30 && cp <= 0x39) || cp == 0x23 || cp == 0x2A) {
        return EmojiClass.KeycapBase;
    }
    if (cp == 0x200D) return EmojiClass.ZeroWidthJoiner;
    if (cp == 0x20E3) return EmojiClass.CombiningEnclosingKeycap;
    if (cp == 0xFE0E) return EmojiClass.VariationSelector15;
    if (cp == 0xFE0F) return EmojiClass.VariationSelector16;
    if (cp == 0x1F3F4) return EmojiClass.TagBase;
    if ((cp >= 0xE0030 && cp <= 0xE0039) || (cp >= 0xE0061 && cp <= 0xE007A)) {
        return EmojiClass.TagSpec;
    }
    if (cp == 0xE007F) return EmojiClass.TagTerm;
    if (isRegionalIndicator(cp)) return EmojiClass.RegionalIndicator;
    if (isEmojiModifierBase(cp)) return EmojiClass.EmojiModifierBase;
    if (isEmojiModifier(cp)) return EmojiClass.SkinToneModifier;
    if (isEmojiPresentation(cp)) return EmojiClass.EmojiPresentation;
    if (isExtendedPictographic(cp)) return EmojiClass.ExtendedPictographic;
    return EmojiClass.Other;
}

/// Converts an [`EmojiClass`] into the DFA's [`EmojiSegmentationCategory`].
pub fn emojiClassToCategory(cls: EmojiClass): EmojiSegmentationCategory {
    return match (cls) {
        .Other => EmojiSegmentationCategory.Other,
        .RegionalIndicator => EmojiSegmentationCategory.RegionalIndicator,
        .KeycapBase => EmojiSegmentationCategory.KeycapBase,
        .CombiningEnclosingKeycap => EmojiSegmentationCategory.KeycapEnd,
        .VariationSelector15 => EmojiSegmentationCategory.Vs15,
        .VariationSelector16 => EmojiSegmentationCategory.Vs16,
        .ZeroWidthJoiner => EmojiSegmentationCategory.Zwj,
        .SkinToneModifier => EmojiSegmentationCategory.EmojiModifier,
        .TagBase => EmojiSegmentationCategory.TagBase,
        .TagSpec => EmojiSegmentationCategory.TagSpec,
        .TagTerm => EmojiSegmentationCategory.TagEnd,
        .EmojiModifierBase => EmojiSegmentationCategory.EmojiModifierBase,
        .EmojiPresentation => EmojiSegmentationCategory.EmojiPresentation,
        .ExtendedPictographic => EmojiSegmentationCategory.Emoji,
        .Emoji => EmojiSegmentationCategory.Emoji,
    };
}

/// Convenience helper: classifies a Unicode scalar value directly into [`EmojiSegmentationCategory`].
pub fn emojiSegmentationCategoryForScalar(cp: u32): EmojiSegmentationCategory {
    return emojiClassToCategory(classifyEmojiCodepoint(cp));
}

/// Represents the category of an emoji sequence.
///
/// <https://www.unicode.org/reports/tr51/tr51-29.html#Emoji_Sequences>
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum EmojiSequence: u8 {
    /// Emoji basic sequence
    Basic = 0,
    /// Emoji modifier sequence
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_modifier_sequence>
    Modifier = 1,
    /// Emoji flag sequence
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_flag_sequence>
    Flag = 2,
    /// Emoji tag sequence
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_tag_sequence>
    Tag = 3,
    /// Emoji keycap sequence
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_keycap_sequence>
    Keycap = 4,
    /// Emoji ZWJ sequence
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_zwj_sequence>
    Zwj = 5,
}

/// Represents presentation style for displaying emojis.
///
/// <https://www.unicode.org/reports/tr51/tr51-29.html#Presentation_Style>
@[Copy, Clone, PartialEq, Eq, Default, Debug]
pub enum EmojiPresentationStyle: u8 {
    /// Represents default presentation.
    Default = 0,
    /// Represents a text presentation.
    Text = 1,
    /// Represents an emoji presentation.
    Emoji = 2,
}

/// Returns true if the presentation style is an emoji presentation.
pub fn emojiPresentationStyleIsEmoji(style: EmojiPresentationStyle): bool {
    return style == EmojiPresentationStyle.Emoji;
}

const N_STATES: usize = 13;
const N_CATEGORIES: usize = 14;

/// The transition table for Emoji DFA.
///
/// Rows correspond to [`EmojiState`] (`0..13`) and columns correspond to
/// [`EmojiSegmentationCategory`] (`0..14`):
/// `[Emoji, EmojiPresentation, EmojiModifier, EmojiModifierBase, KeycapBase,
///   KeycapEnd, TagBase, TagSpec, TagEnd, RegionalIndicator, Vs15, Vs16, Zwj, Other]`
///
/// <https://unicode.org/reports/tr51/#Definitions>
pub const DFA_TRANS: [13][14]u8 = [
    // 0: Reject
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    // 1: Start -> Emoji(3), EmojiPres(3), EmojiMod(2), EmojiModBase(4), KeycapBase(11), TagBase(7), RI(8)
    [3, 3, 2, 4, 11, 0, 7, 0, 0, 8, 0, 0, 0, 0],
    // 2: Terminal
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    // 3: Emoji -> Vs15(2), Vs16(5), Zwj(12)
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 5, 12, 0],
    // 4: EmojiModifierBase -> EmojiMod(5), Vs15(2), Vs16(5), Zwj(12)
    [0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 2, 5, 12, 0],
    // 5: OptionalZwj -> Zwj(12)
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 0],
    // 6: KeycapVs -> KeycapEnd(2)
    [0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0],
    // 7: TagBase -> TagSpec(9), TagEnd(10), Vs15(2), Vs16(5), Zwj(12)
    [0, 0, 0, 0, 0, 0, 0, 9, 10, 0, 2, 5, 12, 0],
    // 8: RegionalIndicator -> RegionalIndicator(2)
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0],
    // 9: TagSpec -> TagSpec(9), TagEnd(2)
    [0, 0, 0, 0, 0, 0, 0, 9, 2, 0, 0, 0, 0, 0],
    // 10: TagEmpty
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    // 11: KeycapBase -> KeycapEnd(2), Vs15(6), Vs16(6)
    [0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 6, 6, 0, 0],
    // 12: Zwj -> Emoji(3), EmojiPres(3), EmojiModBase(4)
    [3, 3, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
];

/// Recognizes Unicode emoji sequences according to UTS #51.
@[Copy, Clone, Debug, Default]
pub struct EmojiDFA {
    /// The current emoji state.
    pub state: EmojiState = EmojiState.Start,
    /// Bitmask of visited [`EmojiState`] values.
    pub recorded_states: u16 = 0,
    /// Bitmask of visited [`EmojiSegmentationCategory`] values.
    pub recorded_categories: u16 = 0,

    /// Creates a new [`EmojiDFA`].
    pub static fn init(): EmojiDFA {
        return EmojiDFA{
            state: EmojiState.Start,
            recorded_states: 0,
            recorded_categories: 0,
        };
    }

    /// Resets this [`EmojiDFA`] back to its initial [`EmojiState.Start`] state.
    pub fn reset(*_) {
        _.state = EmojiState.Start;
        _.recorded_states = 0;
        _.recorded_categories = 0;
    }

    /// Updates the emoji state with [`EmojiSegmentationCategory`].
    pub static fn step(state: EmojiState, category: EmojiSegmentationCategory): EmojiState {
        const s_idx: usize = @intFromEnum(state) as usize;
        const c_idx: usize = @intFromEnum(category) as usize;
        return emojiStateFromU8(DFA_TRANS[s_idx][c_idx]);
    }

    /// Records the emoji state and segmentation category with [`EmojiSegmentationCategory`].
    pub fn stepRecord(*_, category: EmojiSegmentationCategory) {
        const curr = _.state;
        const next = EmojiDFA.step(curr, category);
        if (emojiStateIsRejected(next)) {
            return;
        }
        const next_u4: u4 = @intCast(@intFromEnum(next));
        const cat_u4: u4 = @intCast(@intFromEnum(category));
        _.recorded_states |= (1 as u16) << next_u4;
        _.recorded_categories |= (1 as u16) << cat_u4;
        _.state = next;
    }

    /// Attempts to advance the DFA by one category, returning `true` if accepted/pending
    /// or `false` if rejected (leaving state unchanged).
    pub fn tryStepRecord(*_, category: EmojiSegmentationCategory): bool {
        const next = EmojiDFA.step(_.state, category);
        if (emojiStateIsRejected(next)) {
            return false;
        }
        const next_u4: u4 = @intCast(@intFromEnum(next));
        const cat_u4: u4 = @intCast(@intFromEnum(category));
        _.recorded_states |= (1 as u16) << next_u4;
        _.recorded_categories |= (1 as u16) << cat_u4;
        _.state = next;
        return true;
    }

    /// Returns `true` if `state` has been visited in the current sequence.
    pub fn containsState(state: EmojiState): bool {
        const s_u4: u4 = @intCast(@intFromEnum(state));
        return (_.recorded_states & ((1 as u16) << s_u4)) != 0;
    }

    /// Returns `true` if `category` has been recorded in the current sequence.
    pub fn containsCategory(category: EmojiSegmentationCategory): bool {
        const c_u4: u4 = @intCast(@intFromEnum(category));
        return (_.recorded_categories & ((1 as u16) << c_u4)) != 0;
    }

    /// Returns `true` if the current DFA state is an accepting state.
    pub fn isAccepting(): bool {
        return emojiStateIsAccepting(_.state);
    }

    /// Returns the [`EmojiSequence`].
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#Emoji_Sequences>
    pub fn sequence(): EmojiSequence {
        if (_.containsCategory(EmojiSegmentationCategory.Zwj)) {
            return EmojiSequence.Zwj;
        }

        if (_.containsCategory(EmojiSegmentationCategory.TagBase) &&
            _.containsCategory(EmojiSegmentationCategory.TagEnd))
        {
            return EmojiSequence.Tag;
        }

        if (_.containsState(EmojiState.RegionalIndicator) &&
            _.containsState(EmojiState.Terminal))
        {
            return EmojiSequence.Flag;
        }

        if (_.containsCategory(EmojiSegmentationCategory.EmojiModifierBase) &&
            _.containsCategory(EmojiSegmentationCategory.EmojiModifier))
        {
            return EmojiSequence.Modifier;
        }

        if (_.containsCategory(EmojiSegmentationCategory.KeycapEnd)) {
            return EmojiSequence.Keycap;
        }

        return EmojiSequence.Basic;
    }

    /// Returns the emoji presentation style.
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#Presentation_Style>
    pub fn presentationStyle(leading_is_emoji_presentation: bool): EmojiPresentationStyle {
        // Emoji presentation with variation selectors
        if (_.containsCategory(EmojiSegmentationCategory.Vs15)) {
            return EmojiPresentationStyle.Text;
        }
        if (_.containsCategory(EmojiSegmentationCategory.Vs16)) {
            return EmojiPresentationStyle.Emoji;
        }

        // Resolves presentation
        const seq = _.sequence();
        if (seq == EmojiSequence.Basic && !leading_is_emoji_presentation) {
            return EmojiPresentationStyle.Text;
        }
        return EmojiPresentationStyle.Emoji;
    }

    /// Returns true if the emoji has variation selector.
    ///
    /// - `emoji_character + VS15`
    /// - `emoji_character + VS16`
    ///
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_text_presentation_selector>
    /// <https://www.unicode.org/reports/tr51/tr51-29.html#def_emoji_presentation_selector>
    pub fn hasVs(): bool {
        const seq = _.sequence();
        if (seq == EmojiSequence.Basic || seq == EmojiSequence.Keycap) {
            return _.containsCategory(EmojiSegmentationCategory.Vs15) ||
                _.containsCategory(EmojiSegmentationCategory.Vs16);
        }
        return false;
    }
}

/// CamelCase alias for [`EmojiDFA`].
pub type EmojiDfa = EmojiDFA;

/// A decoded UTF-8 codepoint and its byte length.
struct DecodedScalar {
    cp: u32 = 0,
    len: usize = 0,
}

fn decodeUtf8Scalar(bytes: []const u8, offset: usize): DecodedScalar {
    if (offset >= bytes.len) {
        return DecodedScalar{ cp: 0, len: 0 };
    }
    const b0: u8 = bytes[offset];
    if (b0 < 0x80) {
        return DecodedScalar{ cp: b0 as u32, len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && offset + 1 < bytes.len) {
        const b1: u8 = bytes[offset + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
            return DecodedScalar{ cp: cp, len: 2 };
        }
    }
    if ((b0 & 0xF0) == 0xE0 && offset + 2 < bytes.len) {
        const b1: u8 = bytes[offset + 1];
        const b2: u8 = bytes[offset + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
            return DecodedScalar{ cp: cp, len: 3 };
        }
    }
    if ((b0 & 0xF8) == 0xF0 && offset + 3 < bytes.len) {
        const b1: u8 = bytes[offset + 1];
        const b2: u8 = bytes[offset + 2];
        const b3: u8 = bytes[offset + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp: u32 = (((b0 & 0x07) as u32) << 18) | (((b1 & 0x3F) as u32) << 12) | (((b2 & 0x3F) as u32) << 6) | ((b3 & 0x3F) as u32);
            return DecodedScalar{ cp: cp, len: 4 };
        }
    }
    return DecodedScalar{ cp: 0xFFFD, len: 1 };
}

/// A single segmented emoji run produced by [`EmojiRunIter`].
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct EmojiRun {
    /// Start byte offset in the source UTF-8 buffer.
    pub start: usize = 0,
    /// End byte offset (exclusive) in the source UTF-8 buffer.
    pub end: usize = 0,
    /// The recognized UTS #51 sequence category.
    pub sequence: EmojiSequence = EmojiSequence.Basic,
    /// Resolved presentation style (`Text` or `Emoji`).
    pub presentation: EmojiPresentationStyle = EmojiPresentationStyle.Default,
    /// Whether the sequence contains a variation selector (VS15/VS16).
    pub has_vs: bool = false,
}

/// Streaming UTF-8 iterator that extracts complete UTS #51 emoji sequences
/// (RGI Emoji, flag sequences, skin tone modifier sequences, ZWJ sequences,
/// keycap sequences, tag sequences, and VS15/VS16 presentation sequences)
/// using [`EmojiDFA`].
@[Copy, Clone, Debug]
pub struct EmojiRunIter {
    bytes: []const u8,
    cursor: usize = 0,

    /// Creates a new [`EmojiRunIter`] over UTF-8 `bytes`.
    pub static fn init(bytes: []const u8): EmojiRunIter {
        return EmojiRunIter{
            bytes: bytes,
            cursor: 0,
        };
    }

    /// Returns the next valid emoji sequence run, or `null` when exhausted.
    pub fn next(*_): EmojiRun? {
        while (_.cursor < _.bytes.len) {
            const start = _.cursor;
            const first = decodeUtf8Scalar(_.bytes, start);
            if (first.len == 0) return null;

            const first_cat = emojiSegmentationCategoryForScalar(first.cp);
            let dfa = EmojiDFA.init();
            if (!dfa.tryStepRecord(first_cat)) {
                _.cursor = start + first.len;
                continue;
            }

            const leading_is_emoji_pres = isEmojiPresentation(first.cp);
            let scan_pos = start + first.len;
            let best_end: usize = 0;
            let best_dfa = dfa;
            let has_accept = false;

            if (dfa.isAccepting()) {
                best_end = scan_pos;
                best_dfa = dfa;
                has_accept = true;
            }

            while (scan_pos < _.bytes.len) {
                const decoded = decodeUtf8Scalar(_.bytes, scan_pos);
                if (decoded.len == 0) break;
                const cat = emojiSegmentationCategoryForScalar(decoded.cp);
                if (!dfa.tryStepRecord(cat)) {
                    break;
                }
                scan_pos += decoded.len;
                if (dfa.isAccepting()) {
                    best_end = scan_pos;
                    best_dfa = dfa;
                    has_accept = true;
                }
            }

            if (has_accept) {
                _.cursor = best_end;
                return EmojiRun{
                    start: start,
                    end: best_end,
                    sequence: best_dfa.sequence(),
                    presentation: best_dfa.presentationStyle(leading_is_emoji_pres),
                    has_vs: best_dfa.hasVs(),
                };
            }

            // Incomplete pending prefix (e.g., bare keycap digit '0'-'9' without U+20E3)
            _.cursor = start + first.len;
        }
        return null;
    }
}

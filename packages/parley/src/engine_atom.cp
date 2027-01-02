import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley_engine/src/shape/{atom,cluster,data,cache}.rs
// Copyright 2025-2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Pure CP 1:1 port of `parley_engine/src/shape/{atom,data,cache}.rs`.
// Provides shaping atoms, grapheme/cluster cursors, compact flat shaping data
// storage, and font/shaping result reuse caches.

import {
    FontVariation,
    FontFeature,
    nearlyEqF32,
    nearlyEqOptF32,
} from "./resolve.cp";

import {
    Synthesis,
} from "./fontique_charmap.cp";

// ============================================================================
// Core Range, Whitespace, Font Instance & Atom Classification Types
// ============================================================================

/// A half-open range `[start, end)` of `u32` indices into character, cluster,
/// or atom storage arrays.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomRange {
    /// Inclusive start index.
    start: u32 = 0;
    /// Exclusive end index.
    end: u32 = 0;

    /// Creates a new half-open range `[start, end)`.
    static fn new(start: u32, end: u32): AtomRange {
        return AtomRange{
            start: start,
            end: end,
        };
    }

    /// Creates an empty range `[0, 0)`.
    static fn empty(): AtomRange {
        return AtomRange{
            start: 0,
            end: 0,
        };
    }

    /// Returns the number of elements spanned by this range.
    fn len(): u32 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    /// Returns `true` if the range contains no elements.
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns `true` if `index` lies within `[start, end)`.
    fn contains(index: u32): bool {
        return index >= _.start && index < _.end;
    }

    /// Returns `true` if this range overlaps `other`.
    fn overlaps(other: AtomRange): bool {
        if (_.isEmpty() || other.isEmpty()) return false;
        return _.start < other.end && other.start < _.end;
    }

    /// Returns a new range shifted by `delta`.
    fn offsetBy(delta: u32): AtomRange {
        return AtomRange{
            start: _.start + delta,
            end: _.end + delta,
        };
    }

    /// Returns `true` if two ranges have identical bounds.
    fn eql(other: AtomRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A half-open range `[start, end)` of `usize` indices into byte, glyph,
/// feature, or normalized variation coordinate buffers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineUsizeRange {
    /// Inclusive start index.
    start: usize = 0;
    /// Exclusive end index.
    end: usize = 0;

    /// Creates a new half-open range `[start, end)`.
    static fn new(start: usize, end: usize): EngineUsizeRange {
        return EngineUsizeRange{
            start: start,
            end: end,
        };
    }

    /// Creates an empty range `[0, 0)`.
    static fn empty(): EngineUsizeRange {
        return EngineUsizeRange{
            start: 0,
            end: 0,
        };
    }

    /// Returns the number of elements spanned by this range.
    fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    /// Returns `true` if the range contains no elements.
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns a new range shifted by `delta`.
    fn offsetBy(delta: usize): EngineUsizeRange {
        return EngineUsizeRange{
            start: _.start + delta,
            end: _.end + delta,
        };
    }

    /// Returns `true` if two ranges have identical bounds.
    fn eql(other: EngineUsizeRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A text range tracking both UTF-8 byte offsets and Unicode scalar value
/// (character) offsets in the source text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineTextRange {
    /// Byte range into the source UTF-8 text.
    byte_range: EngineUsizeRange = EngineUsizeRange.empty();
    /// Character (Unicode scalar value) range into the source text.
    char_range: EngineUsizeRange = EngineUsizeRange.empty();

    /// Creates a new `EngineTextRange`.
    static fn new(byte_range: EngineUsizeRange, char_range: EngineUsizeRange): EngineTextRange {
        return EngineTextRange{
            byte_range: byte_range,
            char_range: char_range,
        };
    }

    /// Returns `true` if two text ranges are equal.
    fn eql(other: EngineTextRange): bool {
        return _.byte_range.eql(other.byte_range) && _.char_range.eql(other.char_range);
    }
}

/// Whitespace classification for a character in `parley_engine` (3-bit packed).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EngineWhitespace {
    /// Not whitespace.
    None,
    /// ASCII space (`U+0020`).
    Space,
    /// No-break space (`U+00A0`).
    NoBreakSpace,
    /// Ideographic space (`U+3000`).
    IdeographicSpace,
    /// Any other Unicode space separator (`Zs`).
    OtherSpaceSeparator,
    /// Horizontal tab (`U+0009`).
    Tab,
    /// Mandatory line break (`\n`, `\r`, `U+000B`, `U+000C`, `U+0085`, `U+2028`, `U+2029`).
    Newline,
    /// Other ASCII control whitespace.
    ControlWhitespace,

    /// Converts a 3-bit integer encoding back to `EngineWhitespace`.
    static fn fromU8(v: u8): EngineWhitespace {
        return switch (v & 0b111) {
            0 => .None,
            1 => .Space,
            2 => .NoBreakSpace,
            3 => .IdeographicSpace,
            4 => .OtherSpaceSeparator,
            5 => .Tab,
            6 => .Newline,
            else => .ControlWhitespace,
        };
    }

    /// Encodes `EngineWhitespace` as a 3-bit integer (`0..=7`).
    fn toU8(): u8 {
        return switch (_) {
            .None => 0,
            .Space => 1,
            .NoBreakSpace => 2,
            .IdeographicSpace => 3,
            .OtherSpaceSeparator => 4,
            .Tab => 5,
            .Newline => 6,
            .ControlWhitespace => 7,
        };
    }

    /// Classifies a Unicode scalar value into its `EngineWhitespace` class.
    static fn fromChar(cp: u32): EngineWhitespace {
        if (cp == 0x0020) return .Space;
        if (cp == 0x0009) return .Tab;
        if (cp == 0x000A || cp == 0x000D || cp == 0x000B || cp == 0x000C ||
            cp == 0x0085 || cp == 0x2028 || cp == 0x2029) {
            return .Newline;
        }
        if (cp == 0x00A0) return .NoBreakSpace;
        if (cp == 0x3000) return .IdeographicSpace;
        if (cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x202F || cp == 0x205F) {
            return .OtherSpaceSeparator;
        }
        if (cp < 0x0020) return .ControlWhitespace;
        return .None;
    }

    /// Returns `true` if this class represents any whitespace.
    fn isWhitespace(): bool {
        return _ != .None;
    }

    /// Returns `true` if this class is a mandatory newline.
    fn isNewline(): bool {
        return _ == .Newline;
    }
}

/// Semantic classification of a [`ShapingAtom`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AtomKind {
    /// Standard single-cluster, single-grapheme atom.
    Normal,
    /// Multi-grapheme ligature cluster (cannot be split without reshaping).
    Ligature,
    /// Multi-cluster composite grapheme (e.g. monotone-characters cluster split).
    ComplexGrapheme,
    /// Atom sitting on a font/run boundary where a grapheme continues across edges.
    FontBoundary,
    /// Inline object placeholder (`U+FFFC`).
    InlineObject,
    /// Whitespace atom.
    Whitespace,
    /// Mandatory line break atom.
    Newline,
    /// Default-ignorable codepoint atom.
    DefaultIgnorable,
}

/// Normalized variation axis coordinate in 2.14 fixed-point format (`F2Dot14`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineNormalizedCoord {
    /// Raw 2.14 fixed-point bits.
    bits: i16 = 0;

    /// Constructs a normalized coordinate from its raw `i16` bit representation.
    static fn fromBits(bits: i16): EngineNormalizedCoord {
        return EngineNormalizedCoord{ bits: bits };
    }

    /// Returns the raw `i16` bit representation.
    fn toBits(): i16 {
        return _.bits;
    }

    /// Converts the 2.14 fixed-point coordinate to `f32` in `[-1.0, 1.0]`.
    fn toF32(): f32 {
        return (_.bits as f32) / 16384.0;
    }

    /// Returns `true` if two normalized coordinates are equal.
    fn eql(other: EngineNormalizedCoord): bool {
        return _.bits == other.bits;
    }
}

/// Font face identity and synthesis metadata stored in [`ShapedText`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineFontInstance {
    /// The font collection's blob ID.
    font_blob_id: u64 = 0;
    /// The font's index in the font collection.
    font_index: u32 = 0;
    /// Synthesized style properties (embolden, oblique, variation coords).
    synthesis: Synthesis = Synthesis{};
    /// Units per em of the font face (default 1000).
    units_per_em: u16 = 1000;

    /// Creates a new `EngineFontInstance`.
    static fn new(
        font_blob_id: u64,
        font_index: u32,
        synthesis: Synthesis,
        units_per_em: u16,
    ): EngineFontInstance {
        return EngineFontInstance{
            font_blob_id: font_blob_id,
            font_index: font_index,
            synthesis: synthesis,
            units_per_em: if (units_per_em == 0) 1000 else units_per_em,
        };
    }

    /// Returns `true` if two font instances refer to the same face and synthesis.
    fn eql(other: EngineFontInstance): bool {
        return _.font_blob_id == other.font_blob_id &&
            _.font_index == other.font_index &&
            _.units_per_em == other.units_per_em &&
            _.synthesis.eql(other.synthesis);
    }
}

// ============================================================================
// Shape Data Structures (`shape/data.rs`)
// ============================================================================

/// Returns the UTF-8 byte length of a Unicode scalar value (`1..=4`).
pub fn utf8LenForCodepoint(cp: u32): u8 {
    if (cp <= 0x7F) return 1;
    if (cp <= 0x7FF) return 2;
    if (cp <= 0xFFFF) return 3;
    return 4;
}

/// Properties of an [`EngineCharacter`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineCharacterFlags {
    /// Packed 8-bit character property flags.
    bits: u8 = 0;

    /// Bits 0..2: the UTF-8 length of the source character minus one.
    ///
    /// (Note the UTF-8 length of any character is between 1 and 4 inclusive.)
    const LEN_UTF8_MASK: u8 = 0b11;
    /// Whether the source character is an emoji.
    const EMOJI: u8 = 1 << 2;
    /// Whether there is a word boundary before the character.
    const WORD_BOUNDARY: u8 = 1 << 3;
    /// Whether there is a soft wrap opportunity before the character.
    const SOFT_WRAP_OPPORTUNITY: u8 = 1 << 4;
    /// Whether the character stands in for an inline object.
    const INLINE_OBJECT: u8 = 1 << 5;
    /// Whether the character has the `Default_Ignorable_Code_Point` unicode property.
    const DEFAULT_IGNORABLE: u8 = 1 << 6;
    /// Whether UAX #9 rule L1 resets the character's bidi level at the end of a line.
    const BIDI_RESET_AT_LINE_END: u8 = 1 << 7;

    /// Constructs packed `EngineCharacterFlags` for `source_char` and its analysis flags.
    static fn new(
        source_char: u32,
        is_word_boundary: bool,
        is_soft_wrap_opportunity: bool,
        is_default_ignorable: bool,
    ): EngineCharacterFlags {
        let is_emoji_cp = (source_char >= 0x1F600 && source_char <= 0x1F64F) ||
            (source_char >= 0x1F300 && source_char <= 0x1F5FF) ||
            (source_char >= 0x1F680 && source_char <= 0x1F6FF) ||
            (source_char >= 0x2600 && source_char <= 0x26FF) ||
            (source_char >= 0x2700 && source_char <= 0x27BF);
        let len_utf8: u8 = utf8LenForCodepoint(source_char);
        let b: u8 = (len_utf8 - 1) |
            (if (is_emoji_cp) EngineCharacterFlags.EMOJI else 0) |
            (if (is_word_boundary) EngineCharacterFlags.WORD_BOUNDARY else 0) |
            (if (is_soft_wrap_opportunity) EngineCharacterFlags.SOFT_WRAP_OPPORTUNITY else 0) |
            (if (is_default_ignorable) EngineCharacterFlags.DEFAULT_IGNORABLE else 0);
        return EngineCharacterFlags{ bits: b };
    }

    /// Whether there is a soft wrap opportunity before this character ([UAX #14][line-breaking]).
    ///
    /// Note mandatory breaks (like `\n`) are encoded as [`EngineWhitespace`].
    ///
    /// [line-breaking]: https://www.unicode.org/reports/tr14/
    fn isSoftWrapOpportunity(): bool {
        return (_.bits & EngineCharacterFlags.SOFT_WRAP_OPPORTUNITY) != 0;
    }

    /// Returns if there is a word boundary before the character.
    fn isWordBoundary(): bool {
        return (_.bits & EngineCharacterFlags.WORD_BOUNDARY) != 0;
    }

    /// Returns if the character is an emoji.
    fn isEmoji(): bool {
        return (_.bits & EngineCharacterFlags.EMOJI) != 0;
    }

    /// Returns if the character is default ignorable.
    ///
    /// These are the characters with the Unicode `Default_Ignorable_Code_Point` property.
    /// This property is used in Parley to disable letter-spacing for some atoms, matching Blink.
    fn isDefaultIgnorable(): bool {
        return (_.bits & EngineCharacterFlags.DEFAULT_IGNORABLE) != 0;
    }

    /// Returns these flags, marking whether the character stands in for an inline object.
    fn withInlineObject(is_inline_object: bool): EngineCharacterFlags {
        let cleared: u8 = _.bits & (~EngineCharacterFlags.INLINE_OBJECT);
        let next_bits: u8 = cleared | (if (is_inline_object) EngineCharacterFlags.INLINE_OBJECT else 0);
        return EngineCharacterFlags{ bits: next_bits };
    }

    /// Returns these flags, marking whether the character is
    /// reset at the end of a line (`isBidiResetAtLineEnd`).
    fn withBidiResetAtLineEnd(is_reset: bool): EngineCharacterFlags {
        let cleared: u8 = _.bits & (~EngineCharacterFlags.BIDI_RESET_AT_LINE_END);
        let next_bits: u8 = cleared | (if (is_reset) EngineCharacterFlags.BIDI_RESET_AT_LINE_END else 0);
        return EngineCharacterFlags{ bits: next_bits };
    }

    /// Returns if UAX #9 rule L1 resets this character to the paragraph's bidi level when it
    /// is part of the whitespace ending a line.
    ///
    /// These are the whitespace, separator and isolate formatting characters, and the characters
    /// removed by rule X9. Such a line's whitespace then ends up at the line's end edge.
    fn isBidiResetAtLineEnd(): bool {
        return (_.bits & EngineCharacterFlags.BIDI_RESET_AT_LINE_END) != 0;
    }

    /// Returns if the character stands in for an inline object.
    fn isInlineObject(): bool {
        return (_.bits & EngineCharacterFlags.INLINE_OBJECT) != 0;
    }

    /// Returns the number of bytes the source character would need if encoded in UTF-8.
    ///
    /// That number of bytes is always between 1 and 4, inclusive.
    fn lenUtf8(): usize {
        return ((_.bits & EngineCharacterFlags.LEN_UTF8_MASK) as usize) + 1;
    }

    /// Returns `true` if two flag sets are equal.
    fn eql(other: EngineCharacterFlags): bool {
        return _.bits == other.bits;
    }
}

/// Data for a single character of the source text.
///
/// This is a character in the Unicode scalar value sense, i.e., it corresponds to a single `char`
/// of the source text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineCharacter {
    /// Byte offset of this character in the source UTF-8 text.
    text_byte_start: u32 = 0;
    /// Style index for this character.
    style_index: u16 = 0;
    /// The whitespace class of this character.
    whitespace: EngineWhitespace = .None;
    /// Properties of this character.
    flags: EngineCharacterFlags = EngineCharacterFlags{};
    /// Whether this character begins a grapheme cluster.
    grapheme_start: bool = true;

    /// The byte range of this character in the source text.
    fn textByteRange(): EngineUsizeRange {
        let start: usize = _.text_byte_start as usize;
        return EngineUsizeRange.new(start, start + _.flags.lenUtf8());
    }

    /// Returns if this character is any whitespace.
    fn isWhitespace(): bool {
        return _.whitespace != .None;
    }

    /// Returns `true` if two character entries are identical.
    fn eql(other: EngineCharacter): bool {
        return _.text_byte_start == other.text_byte_start &&
            _.style_index == other.style_index &&
            _.whitespace == other.whitespace &&
            _.flags.eql(other.flags) &&
            _.grapheme_start == other.grapheme_start;
    }
}

/// Packed 32-bit flags for [`ShapedClusterData`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapedClusterFlags {
    /// Raw packed flag bits.
    bits: u32 = 0;

    /// Bits 0..8: glyph count (0..=255).
    const GLYPH_LEN_MASK: u32 = 0x00FF;
    /// Bit 8: single zero-offset glyph stored inline in `glyph_offset`.
    const INLINE_GLYPH: u32 = 1 << 8;
    /// Bit 9: logical start of this cluster also starts a grapheme.
    const GRAPHEME_START: u32 = 1 << 9;
    /// Whether a soft wrap opportunity exists before the cluster's first character.
    const SOFT_WRAP_BEFORE: u32 = 1 << 10;
    /// Whether there's a soft wrap opportunity at any of the cluster's characters except its first.
    const INTERNAL_SOFT_WRAP: u32 = 1 << 11;
    /// [`EngineWhitespace`] class of the cluster's first character (3 bits).
    const WHITESPACE_SHIFT: u5 = 12;
    const WHITESPACE_MASK: u32 = 0b111 << 12;
    /// Whether the cluster is an inline object.
    const INLINE_OBJECT: u32 = 1 << 15;
    /// Whether the text can be broken logically before this cluster without reshaping.
    const SAFE_TO_BREAK_BEFORE: u32 = 1 << 16;
    /// Whether shaping did not look across this cluster's logical start.
    const SAFE_TO_CONCAT_BEFORE: u32 = 1 << 17;
    /// Whether the cluster's first character is default ignorable.
    const DEFAULT_IGNORABLE: u32 = 1 << 18;

    /// Constructs flags initialized with `glyph_len`.
    static fn new(glyph_len: u8): ShapedClusterFlags {
        return ShapedClusterFlags{ bits: glyph_len as u32 };
    }

    /// Sets or clears the inline-glyph bit.
    fn withInlineGlyph(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.INLINE_GLYPH);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.INLINE_GLYPH else 0),
        };
    }

    /// Sets or clears the grapheme-start bit.
    fn withGraphemeStart(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.GRAPHEME_START);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.GRAPHEME_START else 0),
        };
    }

    /// Sets or clears the safe-to-break-before bit.
    fn withSafeToBreakBefore(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.SAFE_TO_BREAK_BEFORE);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.SAFE_TO_BREAK_BEFORE else 0),
        };
    }

    /// Sets or clears the safe-to-concat-before bit.
    fn withSafeToConcatBefore(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.SAFE_TO_CONCAT_BEFORE);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.SAFE_TO_CONCAT_BEFORE else 0),
        };
    }

    /// Sets or clears the inline-object bit.
    fn withInlineObject(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.INLINE_OBJECT);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.INLINE_OBJECT else 0),
        };
    }

    /// Caches first-character properties (soft wrap, whitespace, default ignorable).
    fn withFirstChar(
        soft_wrap_opportunity: bool,
        ws: EngineWhitespace,
        default_ignorable: bool,
    ): ShapedClusterFlags {
        let mask: u32 = ShapedClusterFlags.SOFT_WRAP_BEFORE |
            ShapedClusterFlags.WHITESPACE_MASK |
            ShapedClusterFlags.DEFAULT_IGNORABLE;
        let cleared: u32 = _.bits & (~mask);
        let ws_bits: u32 = (ws.toU8() as u32) << ShapedClusterFlags.WHITESPACE_SHIFT;
        let next_bits: u32 = cleared |
            (if (soft_wrap_opportunity) ShapedClusterFlags.SOFT_WRAP_BEFORE else 0) |
            ws_bits |
            (if (default_ignorable) ShapedClusterFlags.DEFAULT_IGNORABLE else 0);
        return ShapedClusterFlags{ bits: next_bits };
    }

    /// Sets or clears the internal-soft-wrap-opportunity bit.
    fn withInternalSoftWrapOpportunity(set: bool): ShapedClusterFlags {
        let cleared: u32 = _.bits & (~ShapedClusterFlags.INTERNAL_SOFT_WRAP);
        return ShapedClusterFlags{
            bits: cleared | (if (set) ShapedClusterFlags.INTERNAL_SOFT_WRAP else 0),
        };
    }

    /// Returns whether a soft wrap opportunity exists before the cluster's first character.
    fn isSoftWrapOpportunityBefore(): bool {
        return (_.bits & ShapedClusterFlags.SOFT_WRAP_BEFORE) != 0;
    }

    /// Returns whether there is a soft wrap opportunity inside the cluster after its first char.
    fn hasInternalSoftWrapOpportunity(): bool {
        return (_.bits & ShapedClusterFlags.INTERNAL_SOFT_WRAP) != 0;
    }

    /// Returns the cached whitespace class of the cluster's first character.
    fn whitespace(): EngineWhitespace {
        let raw: u8 = ((_.bits & ShapedClusterFlags.WHITESPACE_MASK) >> ShapedClusterFlags.WHITESPACE_SHIFT) as u8;
        return EngineWhitespace.fromU8(raw);
    }

    /// Returns whether the cluster's first character is default ignorable.
    fn isDefaultIgnorable(): bool {
        return (_.bits & ShapedClusterFlags.DEFAULT_IGNORABLE) != 0;
    }

    /// Returns the number of glyphs in this cluster (`0..=255`).
    fn glyphLen(): u8 {
        return (_.bits & ShapedClusterFlags.GLYPH_LEN_MASK) as u8;
    }

    /// Returns whether the cluster's single glyph is stored inline in `glyph_offset`.
    fn hasInlineGlyph(): bool {
        return (_.bits & ShapedClusterFlags.INLINE_GLYPH) != 0;
    }

    /// Returns whether the cluster's logical start also starts a grapheme.
    fn isGraphemeStart(): bool {
        return (_.bits & ShapedClusterFlags.GRAPHEME_START) != 0;
    }

    /// Returns whether text can be broken before this cluster without reshaping.
    fn isSafeToBreakBefore(): bool {
        return (_.bits & ShapedClusterFlags.SAFE_TO_BREAK_BEFORE) != 0;
    }

    /// Returns whether shaping did not look across this cluster's logical start.
    fn isSafeToConcatBefore(): bool {
        return (_.bits & ShapedClusterFlags.SAFE_TO_CONCAT_BEFORE) != 0;
    }

    /// Returns whether this cluster represents an inline object.
    fn isInlineObject(): bool {
        return (_.bits & ShapedClusterFlags.INLINE_OBJECT) != 0;
    }

    /// Returns `true` if two flag values are identical.
    fn eql(other: ShapedClusterFlags): bool {
        return _.bits == other.bits;
    }
}

/// A single positioned glyph stored in flat shaping arrays.
@[Copy, Clone, PartialEq, Debug]
pub struct ShapedGlyphData {
    /// Font-specific glyph identifier.
    id: u32 = 0;
    /// Horizontal offset from the current pen position in layout pixels.
    x: f32 = 0.0;
    /// Vertical offset from the current pen position in layout pixels (Y-down).
    y: f32 = 0.0;
    /// Horizontal advance width in layout pixels.
    advance: f32 = 0.0;

    /// Creates a new `ShapedGlyphData`.
    static fn new(id: u32, x: f32, y: f32, advance: f32): ShapedGlyphData {
        return ShapedGlyphData{
            id: id,
            x: x,
            y: y,
            advance: advance,
        };
    }

    /// Returns `true` if two glyphs have equal id and positioning.
    fn eql(other: ShapedGlyphData): bool {
        return _.id == other.id &&
            nearlyEqF32(_.x, other.x) &&
            nearlyEqF32(_.y, other.y) &&
            nearlyEqF32(_.advance, other.advance);
    }
}

/// A span of characters and the glyphs they shaped into.
///
/// Shaping may reorder, compose, decompose, etc.; there is no finer-grained correspondence between
/// characters and glyphs. For example, a base letter with a combining mark may shape into a single
/// glyph, a single character may shape into multiple glyphs, and a ligature may combine multiple
/// characters into shared glyphs.
///
/// Shaped cluster boundaries are not necessarily [`EngineGrapheme`] boundaries. The
/// shared boundaries are encoded by [`ShapingAtom`]s.
///
/// For more information about clusters, see HarfBuzz's cluster documentation.
@[Copy, Clone, PartialEq, Debug]
pub struct ShapedClusterData {
    /// The characters of this cluster, as a range into `ShapedText.characters`.
    chars_range: AtomRange = AtomRange.empty();

    /// Style index for this cluster.
    style_index: u16 = 0;

    /// The index into the glyph array where this cluster's glyphs start.
    ///
    /// If [`hasInlineGlyph`] is `true`, this is a glyph identifier instead. For more, see
    /// the documentation on that method.
    glyph_offset: u32 = 0;

    /// Packed cluster flags.
    flags: ShapedClusterFlags = ShapedClusterFlags{};

    /// Advance width for this cluster.
    advance: f32 = 0.0;

    /// The characters of this cluster, as a range into `ShapedText.characters`.
    ///
    /// This is also the range of character positions in the source text (in the Unicode scalar
    /// value sense).
    fn charsRange(): AtomRange {
        return _.chars_range;
    }

    /// The number of glyphs of this cluster.
    fn glyphLen(): u8 {
        return _.flags.glyphLen();
    }

    /// Whether this cluster's glyph is stored inline in `glyph_offset`.
    ///
    /// This is only possible if [`glyphLen`] is one, and the glyph has no offset.
    /// `glyph_offset` then encodes the glyph identifier rather than an index into the glyph
    /// array. The glyph's advance then is this cluster's advance.
    fn hasInlineGlyph(): bool {
        return _.flags.hasInlineGlyph();
    }

    /// Whether this shaped cluster's logical start also starts a grapheme.
    fn isGraphemeStart(): bool {
        return _.flags.isGraphemeStart();
    }

    /// Whether the text can be broken logically before this shaped cluster without reshaping.
    ///
    /// If so, reshaping the text on either side of the break would result in the same glyphs and
    /// advances. For example, if a font kerns the glyphs of "To", the "o" is not safe to break
    /// before. Breaking inside a shaped cluster (such as between the letters of an "ffi" ligature)
    /// always requires shaping.
    fn isSafeToBreakBefore(): bool {
        return _.flags.isSafeToBreakBefore();
    }

    /// Whether shaping did not look across this shaped cluster's logical start.
    ///
    /// For example, if a font kerns "T" with some letters but not "e", the "e" in "Te" is safe to
    /// break before, but not to concatenate before: say "To" would get kerning applied,
    /// concatenating the "T" with "o" instead would miss that kern.
    ///
    /// If concatenating is safe for this cluster, [`isSafeToBreakBefore`] will also be true.
    fn isSafeToConcatBefore(): bool {
        return _.flags.isSafeToConcatBefore();
    }

    /// Whether a soft wrap opportunity exists before this cluster's first character.
    ///
    /// This is `EngineCharacter.flags`' soft-wrap bit of the first character of `charsRange()`,
    /// cached here so that measuring text does not need to touch the character array.
    fn isSoftWrapOpportunityBefore(): bool {
        return _.flags.isSoftWrapOpportunityBefore();
    }

    /// Whether there's a soft wrap opportunity at any of the cluster's characters except its first,
    /// such as between the letters of a ligature.
    ///
    /// This is `EngineCharacter.flags`' soft-wrap bit of those characters, cached here so that if
    /// you're breaking lines by walking shaped clusters, you only need to look for such
    /// opportunities in clusters that have them.
    fn hasInternalSoftWrapOpportunity(): bool {
        return _.flags.hasInternalSoftWrapOpportunity();
    }

    /// The [`EngineWhitespace`] class of this cluster's first character.
    ///
    /// Cached here so that measuring text does not need to read the character array.
    fn whitespace(): EngineWhitespace {
        return _.flags.whitespace();
    }

    /// Whether this cluster's first character's `isDefaultIgnorable` flag is `true`.
    ///
    /// Cached here so that measuring text does not need to read the character array.
    fn isDefaultIgnorable(): bool {
        return _.flags.isDefaultIgnorable();
    }

    /// Whether this cluster is an inline object.
    ///
    /// An inline object's cluster consists of just its U+FFFC OBJECT REPLACEMENT CHARACTER,
    /// and it is a [`ShapingAtom`] of its own. It has no glyphs, and its advance is zero until
    /// the caller, which lays out the inline object, sets it with `setInlineObjectAdvance`.
    fn isInlineObject(): bool {
        return _.flags.isInlineObject();
    }

    /// The number of characters in this cluster.
    fn charLen(): u32 {
        return _.chars_range.len();
    }

    /// The number of graphemes this cluster overlaps.
    fn graphemesOverlapped(characters: []const EngineCharacter): u32 {
        let start: usize = (_.chars_range.start as usize) + 1;
        let end: usize = _.chars_range.end as usize;
        let graphemes: u32 = 1;
        let i: usize = start;
        while (i < end && i < characters.len) {
            if (characters[i].grapheme_start) {
                graphemes += 1;
            }
            i += 1;
        }
        return graphemes;
    }

    /// Returns `true` if two shaped clusters are equal.
    fn eql(other: ShapedClusterData): bool {
        return _.chars_range.eql(other.chars_range) &&
            _.style_index == other.style_index &&
            _.glyph_offset == other.glyph_offset &&
            _.flags.eql(other.flags) &&
            nearlyEqF32(_.advance, other.advance);
    }
}

/// Metrics that apply to the glyphs of a font.
///
/// These metrics are scaled by the font size.
///
/// The `underline_*` and `strikethrough_*` fields are derived if not set by the font.
@[Copy, Clone, PartialEq, Debug]
pub struct EngineFontMetrics {
    /// Distance from the baseline to the top of the alignment box.
    ascent: f32 = 0.0;
    /// Distance from the baseline to the bottom of the alignment box.
    descent: f32 = 0.0;
    /// Recommended additional spacing between lines.
    leading: f32 = 0.0;
    /// Offset of the top of underline decoration from the baseline.
    underline_offset: f32 = 0.0;
    /// Thickness of the underline decoration.
    underline_size: f32 = 0.0;
    /// Offset of the top of strikethrough decoration from the baseline.
    strikethrough_offset: f32 = 0.0;
    /// Thickness of the strikethrough decoration.
    strikethrough_size: f32 = 0.0;
    /// Distance from the baseline to the top of a typical English capital.
    cap_height: f32? = null;
    /// Distance from the baseline to the top of the lowercase "x" or similar character.
    x_height: f32? = null;

    /// Metrics to use when no font is available at all.
    ///
    /// These roughly match common Latin fonts, so that a layout without fonts still has plausible
    /// line heights.
    static fn fallback(font_size: f32): EngineFontMetrics {
        return EngineFontMetrics{
            ascent: font_size * 0.8,
            descent: font_size * 0.2,
            leading: 0.0,
            underline_offset: 0.0,
            underline_size: 0.0,
            strikethrough_offset: 0.0,
            strikethrough_size: 0.0,
            cap_height: null,
            x_height: null,
        };
    }

    /// Builds scaled `EngineFontMetrics` from raw scaled ascender/descender/line-gap
    /// and optional underline/strikethrough/x-height/cap-height metrics (HarfBuzz fallback rules).
    static fn fromScaledMetrics(
        font_size: f32,
        ascender: f32,
        descender: f32,
        line_gap: f32,
        underline_pos: f32?,
        underline_thickness: f32?,
        strike_pos: f32?,
        strike_thickness: f32?,
        x_height: f32?,
        cap_height: f32?,
    ): EngineFontMetrics {
        let fallback_decoration_size: f32 = font_size / 18.0;
        let u_off: f32 = underline_pos ?? (-fallback_decoration_size);
        let u_size: f32 = underline_thickness ?? fallback_decoration_size;
        let s_off: f32 = strike_pos ?? (ascender / 2.0);
        let s_size: f32 = strike_thickness ?? fallback_decoration_size;
        return EngineFontMetrics{
            ascent: ascender,
            descent: -descender,
            leading: line_gap,
            underline_offset: u_off,
            underline_size: u_size,
            strikethrough_offset: s_off,
            strikethrough_size: s_size,
            cap_height: cap_height,
            x_height: x_height,
        };
    }

    /// Returns `true` if two `EngineFontMetrics` values are equal.
    fn eql(other: EngineFontMetrics): bool {
        return nearlyEqF32(_.ascent, other.ascent) &&
            nearlyEqF32(_.descent, other.descent) &&
            nearlyEqF32(_.leading, other.leading) &&
            nearlyEqF32(_.underline_offset, other.underline_offset) &&
            nearlyEqF32(_.underline_size, other.underline_size) &&
            nearlyEqF32(_.strikethrough_offset, other.strikethrough_offset) &&
            nearlyEqF32(_.strikethrough_size, other.strikethrough_size) &&
            nearlyEqOptF32(_.cap_height, other.cap_height) &&
            nearlyEqOptF32(_.x_height, other.x_height);
    }
}

/// One shaped run, belonging to a [`ShapedText`] or [`EngineShapeData`].
@[Copy, Clone, PartialEq, Debug]
pub struct ShapedRunData {
    /// The range of text this run corresponds to.
    range: EngineTextRange = EngineTextRange{};
    /// Font size in layout pixels.
    font_size: f32 = 16.0;
    /// This run's font, as an index into `fonts`.
    font_index: usize = 0;
    /// This run's characters, as a range into `characters`.
    characters_range: AtomRange = AtomRange.empty();
    /// This run's shaped clusters, as a range into `shaped_clusters`.
    shaped_clusters_range: AtomRange = AtomRange.empty();
    /// This run's glyphs, as a range into `glyphs`.
    glyphs_range: EngineUsizeRange = EngineUsizeRange.empty();
    /// The normalized variation coords of this run, as a range into `normalized_coords`.
    normalized_coords_range: EngineUsizeRange = EngineUsizeRange.empty();
    /// The font features this run was shaped with, as a range into `features`.
    features_range: EngineUsizeRange = EngineUsizeRange.empty();
    /// The bidi level of the run (odd = RTL, even = LTR).
    bidi_level: u8 = 0;
    /// The OpenType 4-byte script tag this run was shaped with.
    script_tag: u32 = 0x4C61746E; // "Latn"
    /// Optional packed language tag this run was shaped with.
    language_tag: u32? = null;
    /// The font metrics of this run.
    font_metrics: EngineFontMetrics = EngineFontMetrics.fallback(16.0);

    /// Returns `true` if this run has right-to-left bidi direction.
    fn isRtl(): bool {
        return (_.bidi_level & 1) == 1;
    }

    /// Returns `true` if two shaped runs are identical.
    fn eql(other: ShapedRunData): bool {
        let lang_eq: bool = false;
        if (a := _.language_tag) {
            if (b := other.language_tag) {
                lang_eq = (a == b);
            } else {
                lang_eq = false;
            }
        } else {
            lang_eq = (other.language_tag == null);
        }
        return _.range.eql(other.range) &&
            nearlyEqF32(_.font_size, other.font_size) &&
            _.font_index == other.font_index &&
            _.characters_range.eql(other.characters_range) &&
            _.shaped_clusters_range.eql(other.shaped_clusters_range) &&
            _.glyphs_range.eql(other.glyphs_range) &&
            _.normalized_coords_range.eql(other.normalized_coords_range) &&
            _.features_range.eql(other.features_range) &&
            _.bidi_level == other.bidi_level &&
            _.script_tag == other.script_tag &&
            lang_eq &&
            _.font_metrics.eql(other.font_metrics);
    }
}

/// Compact flat-array storage for shaped characters, clusters, glyphs, runs,
/// fonts, normalized variation coordinates, and OpenType features.
pub struct EngineShapeData {
    /// Flat array of shaped runs in logical order.
    runs: ManagedVec<ShapedRunData> = ManagedVec<ShapedRunData>.init(std.heap.page_allocator);
    /// Flat array of source characters in logical order.
    characters: ManagedVec<EngineCharacter> = ManagedVec<EngineCharacter>.init(std.heap.page_allocator);
    /// Flat array of shaped clusters in logical order.
    shaped_clusters: ManagedVec<ShapedClusterData> = ManagedVec<ShapedClusterData>.init(std.heap.page_allocator);
    /// Flat array of non-inlined shaped glyphs.
    glyphs: ManagedVec<ShapedGlyphData> = ManagedVec<ShapedGlyphData>.init(std.heap.page_allocator);
    /// Deduplicated font instances referenced by `runs`.
    fonts: ManagedVec<EngineFontInstance> = ManagedVec<EngineFontInstance>.init(std.heap.page_allocator);
    /// Flat array of normalized variation coordinates sliced by `runs`.
    normalized_coords: ManagedVec<EngineNormalizedCoord> = ManagedVec<EngineNormalizedCoord>.init(std.heap.page_allocator);
    /// Flat array of OpenType features sliced by `runs`.
    features: ManagedVec<FontFeature> = ManagedVec<FontFeature>.init(std.heap.page_allocator);

    /// Creates an empty `EngineShapeData` container.
    static fn init(): EngineShapeData {
        return EngineShapeData{};
    }

    /// Releases all backing memory owned by this container.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.runs.deinit();
        _.characters.deinit();
        _.shaped_clusters.deinit();
        _.glyphs.deinit();
        _.fonts.deinit();
        _.normalized_coords.deinit();
        _.features.deinit();
    }

    /// Clears all arrays while retaining allocated capacity.
    fn clear(*_) {
        _.runs.clearRetainingCapacity();
        _.characters.clearRetainingCapacity();
        _.shaped_clusters.clearRetainingCapacity();
        _.glyphs.clearRetainingCapacity();
        _.fonts.clearRetainingCapacity();
        _.normalized_coords.clearRetainingCapacity();
        _.features.clearRetainingCapacity();
    }

    /// Reserves speculative capacity for `additional_chars` characters, clusters, and glyphs.
    fn reserve(*_, allocator: std.mem.Allocator, additional_chars: usize): void! {
        if (_.characters.buf.len == 0) _.characters.alloc = allocator;
        if (_.shaped_clusters.buf.len == 0) _.shaped_clusters.alloc = allocator;
        if (_.glyphs.buf.len == 0) _.glyphs.alloc = allocator;
        try _.characters.ensureUnusedCapacity(additional_chars);
        try _.shaped_clusters.ensureUnusedCapacity(additional_chars);
        try _.glyphs.ensureUnusedCapacity(additional_chars);
    }

    /// Returns a [`ShapedSlice`] covering all clusters of the run at `run_index`.
    fn runSlice(run_index: u32): ShapedSlice {
        let run = _.runs.items[run_index as usize];
        return ShapedSlice{
            characters: _.characters.items,
            shaped_clusters: _.shaped_clusters.items,
            glyphs: _.glyphs.items,
            clusters: run.shaped_clusters_range,
        };
    }

    /// Returns a [`ShapedSlice`] covering an arbitrary cluster range.
    fn clusterSlice(clusters: AtomRange): ShapedSlice {
        return ShapedSlice{
            characters: _.characters.items,
            shaped_clusters: _.shaped_clusters.items,
            glyphs: _.glyphs.items,
            clusters: clusters,
        };
    }

    /// Maps a logical character index to the containing run index using binary search.
    fn findRunForChar(char_idx: u32): u32? {
        let items = _.runs.items;
        if (items.len == 0) return null;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            if (items[mid].characters_range.end <= char_idx) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < items.len && items[lo].characters_range.contains(char_idx)) {
            return lo as u32;
        }
        return null;
    }

    /// Maps a logical character index to the containing shaped cluster index using binary search.
    fn findClusterForChar(char_idx: u32): u32? {
        let items = _.shaped_clusters.items;
        if (items.len == 0) return null;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            if (items[mid].chars_range.start <= char_idx) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        let idx: usize = lo - 1;
        if (items[idx].chars_range.end <= char_idx) return null;
        return idx as u32;
    }

    /// Interns `font` into `fonts`, returning its deduplicated index.
    fn internFont(*_, allocator: std.mem.Allocator, font: EngineFontInstance): usize! {
        let i: usize = 0;
        while (i < _.fonts.items.len) {
            if (_.fonts.items[i].eql(font)) {
                return i;
            }
            i += 1;
        }
        let idx: usize = _.fonts.items.len;
        if (_.fonts.buf.len == 0) _.fonts.alloc = allocator;
        try _.fonts.push(font);
        return idx;
    }
}

// ============================================================================
// Shaped Slice, Atoms, and Grapheme Cursors (`shape/atom.rs`)
// ============================================================================

/// An iterator over the glyphs of a single [`ShapedClusterData`], in visual left-to-right order.
///
/// See [`ShapedSlice.shapedClusterGlyphs`]. The default value yields no glyphs.
@[Copy, Clone, Debug]
pub struct ShapedClusterGlyphs {
    /// The cluster's glyph if it is stored inline.
    inline_glyph: ShapedGlyphData? = null;
    /// The cluster's glyphs in the glyph array.
    stored: []const ShapedGlyphData = &.{};
    /// Current cursor index into `stored`.
    cursor: usize = 0;

    /// An empty iterator that does not return any glyphs.
    ///
    /// This can be used to store a value of this type before actually having access to any shaped
    /// clusters.
    static fn empty(): ShapedClusterGlyphs {
        return ShapedClusterGlyphs{
            inline_glyph: null,
            stored: &.{},
            cursor: 0,
        };
    }

    /// Returns the next glyph in visual left-to-right order, or `null` when exhausted.
    fn next(*_): ShapedGlyphData? {
        if (g := _.inline_glyph) {
            _.inline_glyph = null;
            return g;
        }
        if (_.cursor < _.stored.len) {
            let g = _.stored[_.cursor];
            _.cursor += 1;
            return g;
        }
        return null;
    }

    /// Advances the iterator by `n` elements and returns the `n`th glyph, or `null`.
    fn nth(*_, n: usize): ShapedGlyphData? {
        if (g := _.inline_glyph) {
            _.inline_glyph = null;
            if (n == 0) return g;
            let skip: usize = n - 1;
            if (_.cursor + skip >= _.stored.len) {
                _.cursor = _.stored.len;
                return null;
            }
            _.cursor += skip;
            let out = _.stored[_.cursor];
            _.cursor += 1;
            return out;
        }
        if (_.cursor + n >= _.stored.len) {
            _.cursor = _.stored.len;
            return null;
        }
        _.cursor += n;
        let out = _.stored[_.cursor];
        _.cursor += 1;
        return out;
    }

    /// Returns the exact number of glyphs remaining in this iterator.
    fn remainingLen(): usize {
        let inline_count: usize = if (_.inline_glyph != null) 1 else 0;
        let stored_rem: usize = if (_.cursor < _.stored.len) (_.stored.len - _.cursor) else 0;
        return inline_count + stored_rem;
    }
}

/// A slice of shaped text.
///
/// Note that character and cluster indices (including those given out by [`ShapingAtom`] and
/// [`EngineGrapheme`]) are absolute into the underlying storage.
///
/// The slice's edges are guaranteed to be shaped cluster edges, but not necessarily grapheme
/// boundaries. See [`graphemeContinuesBefore`] and [`graphemeContinuesAfter`].
@[Copy, Clone, Debug]
pub struct ShapedSlice {
    /// Characters of shaped text.
    ///
    /// Most character indices (like `ShapedClusterData.chars_range`) index into this array.
    characters: []const EngineCharacter = &.{};

    /// Underlying shaped clusters array.
    shaped_clusters: []const ShapedClusterData = &.{};

    /// Underlying shaped glyphs array.
    glyphs: []const ShapedGlyphData = &.{};

    /// The range of `shaped_clusters` this slice covers.
    clusters: AtomRange = AtomRange.empty();

    /// The character range of this slice.
    ///
    /// This indexes into `characters`.
    fn charRange(): AtomRange {
        if (_.clusters.start == _.clusters.end) {
            return AtomRange.empty();
        }
        let first = _.shaped_clusters[_.clusters.start as usize].chars_range.start;
        let last = _.shaped_clusters[(_.clusters.end as usize) - 1].chars_range.end;
        return AtomRange.new(first, last);
    }

    /// The [`EngineCharacter`]s spanned by this shaped slice.
    fn charactersSlice(): []const EngineCharacter {
        return _.charactersIn(_.charRange());
    }

    /// Whether the grapheme containing this slice's first character began before the slice.
    ///
    /// The slice's first [`ShapingAtom`] and [`EngineGrapheme`] then hold only this slice's part
    /// of the grapheme.
    ///
    /// A grapheme spanning across a slice's edge can happen in a few cases. For example, a grapheme
    /// can span across a [`ShapedRunData`] (e.g., because of a grapheme spanning a script change).
    /// You can also use [`narrow`] to narrow a slice to any arbitrary shaped cluster boundary.
    ///
    /// This is `false` for an empty slice.
    fn graphemeContinuesBefore(): bool {
        let char_range = _.charRange();
        return !char_range.isEmpty() && !_.characters[char_range.start as usize].grapheme_start;
    }

    /// Whether the grapheme containing this slice's last character continues after the slice.
    ///
    /// See [`graphemeContinuesBefore`]. This is `false` for an empty slice.
    fn graphemeContinuesAfter(): bool {
        let char_range = _.charRange();
        if (char_range.isEmpty()) return false;
        let end_idx: usize = char_range.end as usize;
        if (end_idx >= _.characters.len) return false;
        return !_.characters[end_idx].grapheme_start;
    }

    /// The [`EngineCharacter`]s within this slice spanned by `chars_range`.
    ///
    /// Note that `chars_range` is an absolute range over the source text.
    fn charactersIn(chars_range: AtomRange): []const EngineCharacter {
        if (chars_range.isEmpty()) return &.{};
        return _.characters[(chars_range.start as usize)..(chars_range.end as usize)];
    }

    /// The cluster range of this slice.
    ///
    /// This indexes into `shaped_clusters`.
    fn shapedClustersRange(): AtomRange {
        return _.clusters;
    }

    /// The [`ShapedClusterData`]s spanned by this shaped slice.
    fn shapedClustersSlice(): []const ShapedClusterData {
        return _.shapedClustersIn(_.clusters);
    }

    /// The [`ShapedClusterData`]s spanned by `clusters_range`.
    fn shapedClustersIn(clusters_range: AtomRange): []const ShapedClusterData {
        if (clusters_range.isEmpty()) return &.{};
        return _.shaped_clusters[(clusters_range.start as usize)..(clusters_range.end as usize)];
    }

    /// The byte range in the source text of the given range of `characters`.
    ///
    /// If `chars` is empty, this is the empty range at the byte position of `chars.start`; see
    /// [`textByteAt`].
    fn textByteRange(chars: AtomRange): EngineUsizeRange {
        if (chars.isEmpty()) {
            let pos = _.textByteAt(chars.start);
            return EngineUsizeRange.new(pos, pos);
        }
        let first = _.characters[chars.start as usize];
        let last = _.characters[(chars.end as usize) - 1];
        return EngineUsizeRange.new(first.text_byte_start as usize, last.textByteRange().end);
    }

    /// The byte position in the source text of the character boundary at `char_idx`.
    ///
    /// `char_idx` must be within this slice's [`charRange`].
    fn textByteAt(char_idx: u32): usize {
        let char_range = _.charRange();
        if (char_range.isEmpty()) return 0;
        if (char_idx == char_range.end) {
            // The character after this boundary is outside this slice, and may not exist. We use
            // the boundary behind the last character of this slice instead.
            return _.characters[(char_idx as usize) - 1].textByteRange().end;
        }
        return _.characters[char_idx as usize].text_byte_start as usize;
    }

    /// Get an iterator over glyphs in visual left-to-right order of the shaped cluster with the
    /// given index.
    fn shapedClusterGlyphs(cluster_idx: u32): ShapedClusterGlyphs {
        let sc = _.shaped_clusters[cluster_idx as usize];
        if (sc.hasInlineGlyph()) {
            return ShapedClusterGlyphs{
                inline_glyph: ShapedGlyphData{
                    id: sc.glyph_offset,
                    x: 0.0,
                    y: 0.0,
                    advance: sc.advance,
                },
                stored: &.{},
                cursor: 0,
            };
        }
        let start: usize = sc.glyph_offset as usize;
        let glen: usize = sc.glyphLen() as usize;
        if (glen == 0 || start >= _.glyphs.len) {
            return ShapedClusterGlyphs.empty();
        }
        let end: usize = if (start + glen <= _.glyphs.len) (start + glen) else _.glyphs.len;
        return ShapedClusterGlyphs{
            inline_glyph: null,
            stored: _.glyphs[start..end],
            cursor: 0,
        };
    }

    /// Get a cursor to walk atoms from the logical start of this slice.
    ///
    /// The cursor cannot go outside this slice, so the first step can only be taken forwards.
    /// Immediately going backwards will return `null`.
    fn atomsStart(): ShapingAtoms {
        return _.atomsFrom(_.clusters.start);
    }

    /// Get a cursor to walk atoms from the logical end of this slice.
    ///
    /// The cursor cannot go outside this slice, so the first step can only be taken backwards.
    /// Immediately going forwards will return `null`.
    fn atomsEnd(): ShapingAtoms {
        return _.atomsFrom(_.clusters.end);
    }

    /// Get a cursor to walk atoms of this slice, starting at the atom boundary at `cluster`.
    ///
    /// `cluster` indexes into `shaped_clusters`, must be either a cluster of this slice or
    /// the end of the slice, and must be an atom boundary (i.e.,
    /// `ShapedClusterData.isGraphemeStart` must be `true`).
    ///
    /// To find the atom containing an arbitrary position, use [`atomAtChar`] or
    /// [`atomAtTextByte`] instead.
    fn atomsFrom(cluster: u32): ShapingAtoms {
        return ShapingAtoms{
            slice: _,
            cluster_idx: cluster,
        };
    }

    /// Get the atom containing the character at `char_index`.
    ///
    /// `char_index` is a character index into the source text (in the Unicode scalar value sense).
    ///
    /// To start walking from the returned atom, call [`ShapingAtom.cursorBefore`] or
    /// [`ShapingAtom.cursorAfter`].
    fn atomAtChar(char_index: u32): ShapingAtom? {
        let sub = _.shapedClustersSlice();
        if (sub.len == 0) return null;

        let lo: usize = 0;
        let hi: usize = sub.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            if (sub[mid].chars_range.start <= char_index) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        let local_idx: usize = lo - 1;
        if (sub[local_idx].chars_range.end <= char_index) {
            return null;
        }

        let idx: u32 = (local_idx as u32) + _.clusters.start;
        while (idx > _.clusters.start && !_.shaped_clusters[idx as usize].isGraphemeStart()) {
            idx -= 1;
        }

        let cursor = _.atomsFrom(idx);
        return cursor.next();
    }

    /// Get the atom containing the character at `text_byte`.
    ///
    /// `text_byte` is a byte into the source text.
    ///
    /// To start walking from the returned atom, call [`ShapingAtom.cursorBefore`] or
    /// [`ShapingAtom.cursorAfter`].
    fn atomAtTextByte(text_byte: u32): ShapingAtom? {
        let sub = _.shapedClustersSlice();
        if (sub.len == 0) return null;

        let lo: usize = 0;
        let hi: usize = sub.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            let first_char_start = _.characters[sub[mid].chars_range.start as usize].text_byte_start;
            if (first_char_start <= text_byte) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        let local_idx: usize = lo - 1;
        let last_character = _.characters[(sub[local_idx].chars_range.end as usize) - 1];
        if (last_character.textByteRange().end <= (text_byte as usize)) {
            return null;
        }

        let idx: u32 = (local_idx as u32) + _.clusters.start;
        while (idx > _.clusters.start && !_.shaped_clusters[idx as usize].isGraphemeStart()) {
            idx -= 1;
        }

        let cursor = _.atomsFrom(idx);
        return cursor.next();
    }

    /// Narrow the shaped slice to the given range of clusters.
    ///
    /// The range indexes into `shaped_clusters` and must be a subrange of
    /// [`shapedClustersRange`].
    ///
    /// If either side of the narrowed slice is not at a grapheme boundary (i.e.,
    /// `ShapedClusterData.isGraphemeStart` is `false`), the narrowed slice reports that through
    /// [`graphemeContinuesBefore`] and/or [`graphemeContinuesAfter`].
    fn narrow(clusters: AtomRange): ShapedSlice {
        return ShapedSlice{
            characters: _.characters,
            shaped_clusters: _.shaped_clusters,
            glyphs: _.glyphs,
            clusters: clusters,
        };
    }

    /// Get a cursor to walk graphemes from the logical start of this slice.
    fn graphemesStart(): EngineGraphemes {
        let char_range = _.charRange();
        let cluster_idx = _.clusters.start;
        return EngineGraphemes{
            slice: _,
            char_idx: char_range.start,
            cluster_idx: cluster_idx,
            partial_advance: _.partialAdvanceAt(cluster_idx),
        };
    }

    /// Get a cursor to walk graphemes from the logical end of this slice.
    fn graphemesEnd(): EngineGraphemes {
        let char_range = _.charRange();
        let cluster_idx: u32 = if (_.clusters.end > _.clusters.start + 1)
            (_.clusters.end - 1)
        else
            _.clusters.start;
        return EngineGraphemes{
            slice: _,
            char_idx: char_range.end,
            cluster_idx: cluster_idx,
            partial_advance: _.partialAdvanceAt(cluster_idx),
        };
    }

    /// Returns the advance share of `cluster_idx` per grapheme it overlaps.
    fn partialAdvanceAt(cluster_idx: u32): f32 {
        if (_.clusters.start == _.clusters.end) {
            return 0.0;
        }
        let cluster = _.shaped_clusters[cluster_idx as usize];
        let gcount = cluster.graphemesOverlapped(_.characters);
        if (gcount == 0) return cluster.advance;
        return cluster.advance / (gcount as f32);
    }

    /// Classifies the semantic [`AtomKind`] of an atom spanning `clusters` / `chars`.
    fn classifyAtomKind(clusters: AtomRange, chars: AtomRange): AtomKind {
        if (clusters.isEmpty() || chars.isEmpty()) return .Normal;
        let first_cluster = _.shaped_clusters[clusters.start as usize];
        if (first_cluster.isInlineObject()) return .InlineObject;
        let ws = first_cluster.whitespace();
        if (ws == .Newline) return .Newline;
        if (ws != .None) return .Whitespace;
        if (first_cluster.isDefaultIgnorable()) return .DefaultIgnorable;
        let cont_before = !_.characters[chars.start as usize].grapheme_start;
        let cont_after = (chars.end as usize) < _.characters.len &&
            !_.characters[chars.end as usize].grapheme_start;
        if (cont_before || cont_after) return .FontBoundary;
        if (clusters.len() > 1) return .ComplexGrapheme;
        if (first_cluster.graphemesOverlapped(_.characters) > 1) return .Ligature;
        return .Normal;
    }
}

/// A [`ShapingAtom`] cursor.
///
/// This cursor can walk forwards and backwards over atoms.
@[Copy, Clone, Debug]
pub struct ShapingAtoms {
    /// The underlying shaped slice.
    slice: ShapedSlice = ShapedSlice{};
    /// The gap we're pointing at into `slice.shaped_clusters`.
    cluster_idx: u32 = 0;

    /// Get the atom logically preceding the cursor.
    ///
    /// See also [`next`].
    fn prev(*_): ShapingAtom? {
        let end = _.cluster_idx;
        let bound = _.slice.clusters.start;
        if (end == bound) {
            return null;
        }

        let idx: u32 = end - 1;
        let advance: f32 = _.slice.shaped_clusters[idx as usize].advance;
        while (idx > bound && !_.slice.shaped_clusters[idx as usize].isGraphemeStart()) {
            idx -= 1;
            advance += _.slice.shaped_clusters[idx as usize].advance;
        }
        _.cluster_idx = idx;
        let clusters_range = AtomRange.new(idx, end);
        let chars_range = AtomRange.new(
            _.slice.shaped_clusters[idx as usize].chars_range.start,
            _.slice.shaped_clusters[(end as usize) - 1].chars_range.end,
        );
        return ShapingAtom{
            slice: _.slice,
            clusters: clusters_range,
            chars: chars_range,
            advance: advance,
            kind: _.slice.classifyAtomKind(clusters_range, chars_range),
        };
    }

    /// Get the atom logically following the cursor.
    ///
    /// See also [`prev`].
    fn next(*_): ShapingAtom? {
        let start = _.cluster_idx;
        let bound = _.slice.clusters.end;
        if (start == bound) {
            return null;
        }

        let advance: f32 = _.slice.shaped_clusters[start as usize].advance;
        let idx: u32 = start + 1;
        while (idx < bound && !_.slice.shaped_clusters[idx as usize].isGraphemeStart()) {
            advance += _.slice.shaped_clusters[idx as usize].advance;
            idx += 1;
        }
        _.cluster_idx = idx;
        let clusters_range = AtomRange.new(start, idx);
        let chars_range = AtomRange.new(
            _.slice.shaped_clusters[start as usize].chars_range.start,
            _.slice.shaped_clusters[(idx as usize) - 1].chars_range.end,
        );
        return ShapingAtom{
            slice: _.slice,
            clusters: clusters_range,
            chars: chars_range,
            advance: advance,
            kind: _.slice.classifyAtomKind(clusters_range, chars_range),
        };
    }

    /// Resets the cursor to the logical start of the slice.
    fn resetToStart(*_) {
        _.cluster_idx = _.slice.clusters.start;
    }

    /// Resets the cursor to the logical end of the slice.
    fn resetToEnd(*_) {
        _.cluster_idx = _.slice.clusters.end;
    }
}

/// An atom of shaped text.
///
/// This is the smallest span of text where both edges are a [`ShapedClusterData`] boundary and
/// either an [`EngineGrapheme`] boundary or the edge of the [`ShapedSlice`] this atom was walked
/// from.
///
/// An atom cannot be broken without reshaping. Check [`isSafeToBreakBefore`] to see if
/// you can break the text before this atom without requiring reshaping.
@[Copy, Clone, Debug]
pub struct ShapingAtom {
    /// Backing shaped slice.
    slice: ShapedSlice = ShapedSlice{};

    /// The clusters this atom spans inside `ShapedSlice.shaped_clusters`.
    clusters: AtomRange = AtomRange.empty();

    /// The characters this atom spans inside `ShapedSlice.characters`.
    chars: AtomRange = AtomRange.empty();

    /// Cached total advance width of this atom.
    advance: f32 = 0.0;

    /// Semantic classification of this atom (ligature, composite grapheme, font boundary, etc.).
    kind: AtomKind = .Normal;

    /// The range of characters into the underlying [`ShapedSlice`] this atom spans.
    ///
    /// You can use [`ShapedSlice.textByteRange`] to turn this into a byte range of the source
    /// text.
    fn charRange(): AtomRange {
        return _.chars;
    }

    /// The [`EngineCharacter`]s from the underlying [`ShapedSlice`] this atom spans.
    fn characters(): []const EngineCharacter {
        return _.slice.charactersIn(_.chars);
    }

    /// The range of [`ShapedClusterData`] into the underlying [`ShapedSlice`] this atom spans.
    fn shapedClustersRange(): AtomRange {
        return _.clusters;
    }

    /// The [`ShapedClusterData`]s from the underlying [`ShapedSlice`] this atom spans.
    fn shapedClusters(): []const ShapedClusterData {
        return _.slice.shapedClustersIn(_.clusters);
    }

    /// This atom as a [`ShapedSlice`].
    fn asSlice(): ShapedSlice {
        return ShapedSlice{
            characters: _.slice.characters,
            shaped_clusters: _.slice.shaped_clusters,
            glyphs: _.slice.glyphs,
            clusters: _.clusters,
        };
    }

    /// Get a cursor to walk graphemes from the logical start of this atom.
    fn graphemesStart(): EngineGraphemes {
        return _.asSlice().graphemesStart();
    }

    /// Get a cursor to walk graphemes from the logical end of this atom.
    fn graphemesEnd(): EngineGraphemes {
        return _.asSlice().graphemesEnd();
    }

    /// Whether there is a soft wrap opportunity logically before this atom.
    fn isSoftWrapOpportunityBefore(): bool {
        return _.slice.characters[_.chars.start as usize].flags.isSoftWrapOpportunity();
    }

    /// Whether the text can be broken logically before this atom without reshaping.
    ///
    /// See also [`ShapedClusterData.isSafeToBreakBefore`].
    fn isSafeToBreakBefore(): bool {
        return _.slice.shaped_clusters[_.clusters.start as usize].isSafeToBreakBefore();
    }

    /// Whether shaping did not look across this atom's logical start.
    ///
    /// See also [`ShapedClusterData.isSafeToConcatBefore`].
    fn isSafeToConcatBefore(): bool {
        return _.slice.shaped_clusters[_.clusters.start as usize].isSafeToConcatBefore();
    }

    /// Whether this atom is an inline object.
    ///
    /// See [`ShapedClusterData.isInlineObject`].
    fn isInlineObject(): bool {
        return _.slice.shaped_clusters[_.clusters.start as usize].isInlineObject();
    }

    /// Whether this atom represents an unsplittable unit (multi-char ligature or multi-cluster
    /// composite grapheme) that requires reshaping if split internally.
    fn isUnsplittable(): bool {
        return _.chars.len() > 1 || _.clusters.len() > 1 || _.kind == .Ligature || _.kind == .ComplexGrapheme;
    }

    /// Returns the semantic [`AtomKind`] of this atom.
    fn atomKind(): AtomKind {
        return _.kind;
    }

    /// The atom's total advance.
    ///
    /// This is the sum of the atom's clusters' advances.
    fn advanceWidth(): f32 {
        return _.advance;
    }

    /// Whether this atom's grapheme began before the atom's first character.
    ///
    /// This can only be `true` for the first atom of a slice; see
    /// [`ShapedSlice.graphemeContinuesBefore`].
    fn graphemeContinuesBefore(): bool {
        return !_.slice.characters[_.chars.start as usize].grapheme_start;
    }

    /// Whether this atom's grapheme continues after the atom's last character.
    ///
    /// This can only be `true` for the last atom of a slice; see
    /// [`ShapedSlice.graphemeContinuesAfter`].
    fn graphemeContinuesAfter(): bool {
        let end_idx: usize = _.chars.end as usize;
        if (end_idx >= _.slice.characters.len) return false;
        return !_.slice.characters[end_idx].grapheme_start;
    }

    /// Get a cursor to walk atoms, starting logically before this atom.
    fn cursorBefore(): ShapingAtoms {
        return ShapingAtoms{
            slice: _.slice,
            cluster_idx: _.clusters.start,
        };
    }

    /// Get a cursor to walk atoms, starting logically after this atom.
    fn cursorAfter(): ShapingAtoms {
        return ShapingAtoms{
            slice: _.slice,
            cluster_idx: _.clusters.end,
        };
    }
}

/// Packed 16-bit flags for [`EngineGrapheme`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineGraphemeFlags {
    /// Raw packed flag bits.
    bits: u16 = 0;

    const SOFT_WRAP_OPPORTUNITY: u16 = 1 << 0;
    const WHITESPACE_SHIFT: u4 = 1;
    const WHITESPACE_MASK: u16 = 0b111 << 1;
    const ATOM_START: u16 = 1 << 4;
    const ATOM_END: u16 = 1 << 5;
    const CONTINUES_BEFORE: u16 = 1 << 6;
    const CONTINUES_AFTER: u16 = 1 << 7;

    /// Constructs packed `EngineGraphemeFlags`.
    static fn new(
        is_soft_wrap_opportunity: bool,
        ws: EngineWhitespace,
        atom_start: bool,
        atom_end: bool,
        continues_before: bool,
        continues_after: bool,
    ): EngineGraphemeFlags {
        let b: u16 = (if (is_soft_wrap_opportunity) EngineGraphemeFlags.SOFT_WRAP_OPPORTUNITY else 0) |
            ((ws.toU8() as u16) << EngineGraphemeFlags.WHITESPACE_SHIFT) |
            (if (atom_start) EngineGraphemeFlags.ATOM_START else 0) |
            (if (atom_end) EngineGraphemeFlags.ATOM_END else 0) |
            (if (continues_before) EngineGraphemeFlags.CONTINUES_BEFORE else 0) |
            (if (continues_after) EngineGraphemeFlags.CONTINUES_AFTER else 0);
        return EngineGraphemeFlags{ bits: b };
    }

    /// Whether there is a soft wrap opportunity before this grapheme.
    fn isSoftWrapOpportunityBefore(): bool {
        return (_.bits & EngineGraphemeFlags.SOFT_WRAP_OPPORTUNITY) != 0;
    }

    /// Returns the whitespace class of this grapheme's first character.
    fn whitespace(): EngineWhitespace {
        let raw: u8 = ((_.bits & EngineGraphemeFlags.WHITESPACE_MASK) >> EngineGraphemeFlags.WHITESPACE_SHIFT) as u8;
        return EngineWhitespace.fromU8(raw);
    }

    /// Whether this grapheme starts an atom.
    fn isAtomStart(): bool {
        return (_.bits & EngineGraphemeFlags.ATOM_START) != 0;
    }

    /// Whether this grapheme ends an atom.
    fn isAtomEnd(): bool {
        return (_.bits & EngineGraphemeFlags.ATOM_END) != 0;
    }

    /// Whether the text-wide grapheme began before this slice view.
    fn continuesBefore(): bool {
        return (_.bits & EngineGraphemeFlags.CONTINUES_BEFORE) != 0;
    }

    /// Whether the text-wide grapheme continues after this slice view.
    fn continuesAfter(): bool {
        return (_.bits & EngineGraphemeFlags.CONTINUES_AFTER) != 0;
    }

    /// Returns `true` if two flag values are equal.
    fn eql(other: EngineGraphemeFlags): bool {
        return _.bits == other.bits;
    }
}

/// A grapheme of shaped text.
///
/// This encodes extended grapheme clusters as in UAX #29 § 3.
///
/// Graphemes usually are the units of caret movement, selection, and hit testing. A grapheme's
/// edges are not necessarily [`ShapedClusterData`] edges:
///
/// - a cluster can span multiple graphemes (e.g. a ligature)
///   - where `ShapedClusterData.advance` is split evenly over the graphemes it overlaps.
/// - a grapheme can span multiple shaped clusters, due to shaping with `harfrust`'s
///   monotone characters cluster level
///   - where [`advanceWidth`] is the sum of shaped cluster advances.
///
/// A combination of these is also possible, e.g., a grapheme containing multiple shaped clusters
/// and crossing a shaped cluster boundary on one or both sides.
///
/// This is a [`ShapedSlice`]'s view of a grapheme: a slice's first and last `EngineGrapheme` may
/// cover only part of a text-wide grapheme. See [`continuesBefore`] and [`continuesAfter`].
@[Copy, Clone, PartialEq, Debug]
pub struct EngineGrapheme {
    /// The characters this grapheme spans inside `ShapedSlice.characters`.
    chars: AtomRange = AtomRange.empty();

    /// Advance width of this grapheme.
    advance: f32 = 0.0;

    /// Packed grapheme flags.
    flags: EngineGraphemeFlags = EngineGraphemeFlags{};

    /// The range of characters into the underlying [`ShapedSlice`] this grapheme spans.
    fn charRange(): AtomRange {
        return _.chars;
    }

    /// The advance of the grapheme.
    ///
    /// This is the sum of the grapheme's clusters advances. If clusters cross the boundaries of
    /// this grapheme, this includes partial cluster advances. A cluster's advance is split evenly
    /// over the graphemes it overlaps.
    fn advanceWidth(): f32 {
        return _.advance;
    }

    /// Whether there is a soft wrap opportunity logically before this grapheme.
    fn isSoftWrapOpportunityBefore(): bool {
        return _.flags.isSoftWrapOpportunityBefore();
    }

    /// The whitespace class of this grapheme's first logical character.
    fn whitespace(): EngineWhitespace {
        return _.flags.whitespace();
    }

    /// Whether this grapheme's logical start is also the logical start of a [`ShapingAtom`].
    fn isAtomStart(): bool {
        return _.flags.isAtomStart();
    }

    /// Whether this grapheme's logical end is also the logical end of a [`ShapingAtom`].
    fn isAtomEnd(): bool {
        return _.flags.isAtomEnd();
    }

    /// Whether the text-wide grapheme this grapheme is part of began before it.
    ///
    /// This can only be `true` for the first [`EngineGrapheme`] of a slice; see
    /// [`ShapedSlice.graphemeContinuesBefore`].
    fn continuesBefore(): bool {
        return _.flags.continuesBefore();
    }

    /// Whether the text-wide grapheme this grapheme is part of continues after it.
    ///
    /// This can only be `true` for the last [`EngineGrapheme`] of a slice; see
    /// [`ShapedSlice.graphemeContinuesAfter`].
    fn continuesAfter(): bool {
        return _.flags.continuesAfter();
    }

    /// Returns `true` if two graphemes are equal.
    fn eql(other: EngineGrapheme): bool {
        return _.chars.eql(other.chars) &&
            nearlyEqF32(_.advance, other.advance) &&
            _.flags.eql(other.flags);
    }
}

/// An [`EngineGrapheme`] cursor.
///
/// This cursor can walk forwards and backwards over graphemes.
@[Copy, Clone, Debug]
pub struct EngineGraphemes {
    /// Backing shaped slice.
    slice: ShapedSlice = ShapedSlice{};

    /// The gap we're pointing at into `ShapedSlice.characters`.
    char_idx: u32 = 0;

    /// The gap we're pointing at into `ShapedSlice.shaped_clusters`.
    cluster_idx: u32 = 0;

    /// The partial advance of `cluster_idx` shared among the graphemes it overlaps.
    partial_advance: f32 = 0.0;

    /// Get the grapheme logically preceding the cursor.
    ///
    /// See also [`next`].
    fn prev(*_): EngineGrapheme? {
        let char_start = _.slice.charRange().start;
        if (_.char_idx == char_start) {
            return null;
        }
        let grapheme_end = _.char_idx;
        let idx: u32 = grapheme_end - 1;
        if (idx < _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.start) {
            _.cluster_idx -= 1;
            _.partial_advance = _.slice.partialAdvanceAt(_.cluster_idx);
        }
        let is_atom_end: bool = grapheme_end == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.end;
        let advance: f32 = _.partial_advance;
        while (idx > char_start && !_.slice.characters[idx as usize].grapheme_start) {
            idx -= 1;
            if (idx < _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.start) {
                // The grapheme continues into the preceding cluster.
                _.cluster_idx -= 1;
                _.partial_advance = _.slice.partialAdvanceAt(_.cluster_idx);
                advance += _.partial_advance;
            }
        }
        let is_atom_start: bool = idx == char_start ||
            idx == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.start;
        let first_char = _.slice.characters[idx as usize];
        _.char_idx = idx;
        let cont_after: bool = (grapheme_end as usize) < _.slice.characters.len &&
            !_.slice.characters[grapheme_end as usize].grapheme_start;
        return EngineGrapheme{
            chars: AtomRange.new(idx, grapheme_end),
            advance: advance,
            flags: EngineGraphemeFlags.new(
                first_char.flags.isSoftWrapOpportunity(),
                first_char.whitespace,
                is_atom_start,
                is_atom_end,
                !first_char.grapheme_start,
                cont_after,
            ),
        };
    }

    /// Get the grapheme logically following the cursor.
    ///
    /// See also [`prev`].
    fn next(*_): EngineGrapheme? {
        let char_end = _.slice.charRange().end;
        if (_.char_idx == char_end) {
            return null;
        }
        let grapheme_start = _.char_idx;
        let is_atom_start: bool = grapheme_start == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.start;

        let advance: f32 = _.partial_advance;
        let idx: u32 = grapheme_start + 1;
        while (idx < char_end && !_.slice.characters[idx as usize].grapheme_start) {
            if (idx == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.end) {
                // The grapheme continues into the next cluster.
                _.cluster_idx += 1;
                _.partial_advance = _.slice.partialAdvanceAt(_.cluster_idx);
                advance += _.partial_advance;
            }
            idx += 1;
        }
        // If we stopped exactly on a cluster edge, the next cluster's share
        // belongs to the *next* grapheme: advance the lockstep without taking it.
        let is_atom_end: bool = idx == char_end ||
            idx == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.end;
        if (idx < char_end && idx == _.slice.shaped_clusters[_.cluster_idx as usize].chars_range.end) {
            _.cluster_idx += 1;
            _.partial_advance = _.slice.partialAdvanceAt(_.cluster_idx);
        }
        let first_char = _.slice.characters[grapheme_start as usize];
        _.char_idx = idx;
        let cont_after: bool = (idx as usize) < _.slice.characters.len &&
            !_.slice.characters[idx as usize].grapheme_start;
        return EngineGrapheme{
            chars: AtomRange.new(grapheme_start, idx),
            advance: advance,
            flags: EngineGraphemeFlags.new(
                first_char.flags.isSoftWrapOpportunity(),
                first_char.whitespace,
                is_atom_start,
                is_atom_end,
                !first_char.grapheme_start,
                cont_after,
            ),
        };
    }

    /// Upper bound on the number of graphemes remaining from `char_idx` to the end of `characters`.
    fn maxRemaining(): usize {
        if ((_.char_idx as usize) >= _.slice.characters.len) return 0;
        return _.slice.characters.len - (_.char_idx as usize);
    }
}

// ============================================================================
// Shape Cache Keys & Bounded LRU Shape Cache (`shape/cache.rs`)
// ============================================================================

/// Lookup key identifying a base font face in a font collection.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapeDataKey {
    /// The font collection's blob ID.
    font_blob_id: u64 = 0;
    /// The font's index in the font collection.
    font_index: u32 = 0;

    /// Creates a new `ShapeDataKey`.
    static fn new(font_blob_id: u64, font_index: u32): ShapeDataKey {
        return ShapeDataKey{
            font_blob_id: font_blob_id,
            font_index: font_index,
        };
    }

    /// Returns `true` if two keys refer to the same font face.
    fn eql(other: ShapeDataKey): bool {
        return _.font_blob_id == other.font_blob_id && _.font_index == other.font_index;
    }

    /// Computes a 64-bit FNV-1a hash of this key.
    fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        h = (h ^ _.font_blob_id) *% 0x100000001b3;
        h = (h ^ (_.font_index as u64)) *% 0x100000001b3;
        return h;
    }
}

/// Borrowed lookup key identifying a configured font shaping instance
/// (face + synthesis + variation settings).
@[Copy, Clone, Debug]
pub struct ShapeInstanceKey {
    /// The font collection's blob ID.
    font_blob_id: u64 = 0;
    /// The font's index in the font collection.
    font_index: u32 = 0;
    /// Synthesized style parameters.
    synthesis: Synthesis = Synthesis{};
    /// Optional variation axis settings.
    variations: []const FontVariation = &.{};

    /// Creates a new `ShapeInstanceKey`.
    static fn new(
        font_blob_id: u64,
        font_index: u32,
        synthesis: Synthesis,
        variations: []const FontVariation,
    ): ShapeInstanceKey {
        return ShapeInstanceKey{
            font_blob_id: font_blob_id,
            font_index: font_index,
            synthesis: synthesis,
            variations: variations,
        };
    }

    /// Returns `true` if this borrowed key matches an owned [`ShapeInstanceId`].
    fn matchesId(id: *const ShapeInstanceId): bool {
        if (_.font_blob_id != id.font_blob_id || _.font_index != id.font_index) {
            return false;
        }
        if (!_.synthesis.eql(id.synthesis)) {
            return false;
        }
        if (_.variations.len != id.variations.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.variations.len) {
            if (!_.variations[i].eql(id.variations.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Owned identifier for a configured font shaping instance stored in caches.
pub struct ShapeInstanceId {
    /// The font collection's blob ID.
    font_blob_id: u64 = 0;
    /// The font's index in the font collection.
    font_index: u32 = 0;
    /// Synthesized style parameters.
    synthesis: Synthesis = Synthesis{};
    /// Owned copy of variation axis settings.
    variations: ManagedVec<FontVariation> = ManagedVec<FontVariation>.init(std.heap.page_allocator);

    /// Clones a borrowed [`ShapeInstanceKey`] into an owned `ShapeInstanceId`.
    static fn fromKey(allocator: std.mem.Allocator, key: ShapeInstanceKey): ShapeInstanceId! {
        let vars = ManagedVec<FontVariation>.init(allocator);
        if (key.variations.len > 0) {
            try vars.reserve(key.variations.len);
            let i: usize = 0;
            while (i < key.variations.len) {
                try vars.push(key.variations[i]);
                i += 1;
            }
        }
        return ShapeInstanceId{
            font_blob_id: key.font_blob_id,
            font_index: key.font_index,
            synthesis: key.synthesis,
            variations: vars,
        };
    }

    /// Releases owned variation slice memory.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.variations.deinit();
    }

    /// Returns `true` if this owned ID matches the borrowed [`ShapeInstanceKey`].
    fn matchesKey(key: ShapeInstanceKey): bool {
        return key.matchesId(_);
    }
}

/// Computes a 64-bit FNV-1a hash of a byte slice.
pub fn fnv1aHashBytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < bytes.len) {
        h = (h ^ (bytes[i] as u64)) *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Computes a 64-bit FNV-1a hash of a slice of OpenType [`FontFeature`]s.
pub fn hashFontFeatures(features: []const FontFeature): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < features.len) {
        h = (h ^ (features[i].tag as u64)) *% 0x100000001b3;
        h = (h ^ (features[i].value as u64)) *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Computes a 64-bit FNV-1a hash of a slice of [`FontVariation`]s.
pub fn hashFontVariations(variations: []const FontVariation): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < variations.len) {
        h = (h ^ (variations[i].tag as u64)) *% 0x100000001b3;
        let val_bits: u32 = @bitCast(variations[i].value);
        h = (h ^ (val_bits as u64)) *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Composite cache key for reusing shaped run/fragment results.
///
/// Keyed by source text hash + length, font blob ID & index, quantized font size,
/// bidi level, script tag, OpenType feature hash, and variation axis hash.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapeCacheKey {
    /// 64-bit hash of the shaped UTF-8 text slice.
    text_hash: u64 = 0;
    /// Byte length of the shaped UTF-8 text slice.
    text_len: u32 = 0;
    /// Font collection blob ID.
    font_blob_id: u64 = 0;
    /// Font face index within the blob.
    font_index: u32 = 0;
    /// Bit-cast IEEE-754 `f32` font size.
    font_size_bits: u32 = 0;
    /// Bidi embedding level (determines LTR vs RTL shaping).
    bidi_level: u8 = 0;
    /// OpenType 4-byte script tag.
    script_tag: u32 = 0;
    /// Hash of active OpenType features.
    features_hash: u64 = 0;
    /// Hash of active font variation settings.
    variations_hash: u64 = 0;

    /// Computes a `ShapeCacheKey` from run shaping parameters.
    static fn compute(
        text: []const u8,
        font_blob_id: u64,
        font_index: u32,
        font_size: f32,
        bidi_level: u8,
        script_tag: u32,
        features: []const FontFeature,
        variations: []const FontVariation,
    ): ShapeCacheKey {
        let size_bits: u32 = @bitCast(font_size);
        return ShapeCacheKey{
            text_hash: fnv1aHashBytes(text),
            text_len: text.len as u32,
            font_blob_id: font_blob_id,
            font_index: font_index,
            font_size_bits: size_bits,
            bidi_level: bidi_level,
            script_tag: script_tag,
            features_hash: hashFontFeatures(features),
            variations_hash: hashFontVariations(variations),
        };
    }

    /// Returns `true` if two cache keys are identical.
    fn eql(other: ShapeCacheKey): bool {
        return _.text_hash == other.text_hash &&
            _.text_len == other.text_len &&
            _.font_blob_id == other.font_blob_id &&
            _.font_index == other.font_index &&
            _.font_size_bits == other.font_size_bits &&
            _.bidi_level == other.bidi_level &&
            _.script_tag == other.script_tag &&
            _.features_hash == other.features_hash &&
            _.variations_hash == other.variations_hash;
    }

    /// Computes a combined 64-bit hash of the key.
    fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        h = (h ^ _.text_hash) *% 0x100000001b3;
        h = (h ^ (_.text_len as u64)) *% 0x100000001b3;
        h = (h ^ _.font_blob_id) *% 0x100000001b3;
        h = (h ^ (_.font_index as u64)) *% 0x100000001b3;
        h = (h ^ (_.font_size_bits as u64)) *% 0x100000001b3;
        h = (h ^ (_.bidi_level as u64)) *% 0x100000001b3;
        h = (h ^ (_.script_tag as u64)) *% 0x100000001b3;
        h = (h ^ _.features_hash) *% 0x100000001b3;
        h = (h ^ _.variations_hash) *% 0x100000001b3;
        return h;
    }
}

/// Cached shaping output entry stored inside [`EngineShapeCache`].
pub struct ShapeCacheEntry {
    /// Lookup key for this cached shaping result.
    key: ShapeCacheKey = ShapeCacheKey{};
    /// Cached shaped clusters (relative char/glyph offsets).
    clusters: ManagedVec<ShapedClusterData> = ManagedVec<ShapedClusterData>.init(std.heap.page_allocator);
    /// Cached non-inlined shaped glyphs.
    glyphs: ManagedVec<ShapedGlyphData> = ManagedVec<ShapedGlyphData>.init(std.heap.page_allocator);
    /// Total summed advance width of the cached clusters.
    total_advance: f32 = 0.0;
    /// Monotonic LRU access stamp.
    last_used_tick: u64 = 0;

    /// Releases owned cluster and glyph buffers.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.clusters.deinit();
        _.glyphs.deinit();
    }
}

/// Bounded LRU cache mapping [`ShapeCacheKey`] to reusable shaped clusters and glyphs,
/// plus tracked [`ShapeDataKey`] / [`ShapeInstanceId`] font-face entries.
pub struct EngineShapeCache {
    /// Cached shaping entries.
    entries: ManagedVec<ShapeCacheEntry> = ManagedVec<ShapeCacheEntry>.init(std.heap.page_allocator);
    /// Maximum number of entries retained before LRU eviction.
    max_entries: usize = 64;
    /// Monotonic logical clock incremented on every lookup/insert.
    tick: u64 = 0;
    /// Total cache hits recorded.
    hits: u64 = 0;
    /// Total cache misses recorded.
    misses: u64 = 0;

    /// Creates a new `EngineShapeCache` with the specified entry limit.
    static fn init(max_entries: usize): EngineShapeCache {
        return EngineShapeCache{
            max_entries: if (max_entries == 0) 16 else max_entries,
        };
    }

    /// Releases all cached entries and backing storage.
    fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Drops all cached entries while keeping the cache capacity limit.
    fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
        _.tick = 0;
    }

    /// Looks up `key` in the cache, updating its LRU timestamp on hit.
    ///
    /// Returns the index into `entries` on hit, or `null` on miss.
    fn lookup(*_, key: ShapeCacheKey): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.eql(key)) {
                _.tick += 1;
                _.entries.items[i].last_used_tick = _.tick;
                _.hits += 1;
                return i;
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    /// Returns a read-only pointer to the cached entry at `index`.
    fn entryAt(*_, index: usize): *const ShapeCacheEntry {
        return &_.entries.items[index];
    }

    /// Inserts or updates a shaping result for `key`, evicting the least-recently-used
    /// entry if the cache is full.
    fn insert(
        *_,
        allocator: std.mem.Allocator,
        key: ShapeCacheKey,
        clusters: []const ShapedClusterData,
        glyphs: []const ShapedGlyphData,
        total_advance: f32,
    ): usize! {
        // Update existing entry if present.
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.eql(key)) {
                if (_.entries.items[i].clusters.buf.len == 0) _.entries.items[i].clusters.alloc = allocator;
                if (_.entries.items[i].glyphs.buf.len == 0) _.entries.items[i].glyphs.alloc = allocator;
                _.entries.items[i].clusters.clearRetainingCapacity();
                _.entries.items[i].glyphs.clearRetainingCapacity();
                let ci: usize = 0;
                while (ci < clusters.len) {
                    try _.entries.items[i].clusters.push(clusters[ci]);
                    ci += 1;
                }
                let gi: usize = 0;
                while (gi < glyphs.len) {
                    try _.entries.items[i].glyphs.push(glyphs[gi]);
                    gi += 1;
                }
                _.entries.items[i].total_advance = total_advance;
                _.tick += 1;
                _.entries.items[i].last_used_tick = _.tick;
                return i;
            }
            i += 1;
        }

        // Evict LRU slot if full.
        if (_.entries.items.len >= _.max_entries) {
            let oldest_idx: usize = 0;
            let oldest_tick: u64 = _.entries.items[0].last_used_tick;
            let j: usize = 1;
            while (j < _.entries.items.len) {
                if (_.entries.items[j].last_used_tick < oldest_tick) {
                    oldest_tick = _.entries.items[j].last_used_tick;
                    oldest_idx = j;
                }
                j += 1;
            }
            _.entries.items[oldest_idx].key = key;
            if (_.entries.items[oldest_idx].clusters.buf.len == 0) _.entries.items[oldest_idx].clusters.alloc = allocator;
            if (_.entries.items[oldest_idx].glyphs.buf.len == 0) _.entries.items[oldest_idx].glyphs.alloc = allocator;
            _.entries.items[oldest_idx].clusters.clearRetainingCapacity();
            _.entries.items[oldest_idx].glyphs.clearRetainingCapacity();
            let ci: usize = 0;
            while (ci < clusters.len) {
                try _.entries.items[oldest_idx].clusters.push(clusters[ci]);
                ci += 1;
            }
            let gi: usize = 0;
            while (gi < glyphs.len) {
                try _.entries.items[oldest_idx].glyphs.push(glyphs[gi]);
                gi += 1;
            }
            _.entries.items[oldest_idx].total_advance = total_advance;
            _.tick += 1;
            _.entries.items[oldest_idx].last_used_tick = _.tick;
            return oldest_idx;
        }

        let entry = ShapeCacheEntry{
            key: key,
            clusters: ManagedVec<ShapedClusterData>.init(allocator),
            glyphs: ManagedVec<ShapedGlyphData>.init(allocator),
            total_advance: total_advance,
            last_used_tick: _.tick + 1,
        };
        _.tick += 1;
        let ci: usize = 0;
        while (ci < clusters.len) {
            try entry.clusters.push(clusters[ci]);
            ci += 1;
        }
        let gi: usize = 0;
        while (gi < glyphs.len) {
            try entry.glyphs.push(glyphs[gi]);
            gi += 1;
        }
        let idx: usize = _.entries.items.len;
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(entry);
        return idx;
    }

    /// Returns the current number of cached entries.
    fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns the configured maximum number of cached entries.
    fn capacity(): usize {
        return _.max_entries;
    }

    /// Returns total recorded cache hits.
    fn hitCount(): u64 {
        return _.hits;
    }

    /// Returns total recorded cache misses.
    fn missCount(): u64 {
        return _.misses;
    }
}

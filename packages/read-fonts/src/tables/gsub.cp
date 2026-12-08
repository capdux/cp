// OpenType `GSUB` (Glyph Substitution) table reader.
//
// Ported from `read_fonts::tables::gsub` (crates.io/read-fonts@0.47.0).
// Supports GSUB versions 1.0 and 1.1 (FeatureVariations) and all 8 GSUB lookup types:
// - Type 1: `SingleSubst` (Format 1 & 2)
// - Type 2: `MultipleSubst`, `Sequence`
// - Type 3: `AlternateSubst`, `AlternateSet`
// - Type 4: `LigatureSubst`, `LigatureSet`, `Ligature`
// - Type 5: `ContextSubst` (Format 1, 2, 3)
// - Type 6: `ChainedContextSubst` (Format 1, 2, 3)
// - Type 7: `ExtensionSubst` (Format 1)
// - Type 8: `ReverseChainSingleSubst` (Format 1)

import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    GlyphId16Array,
    TagArray,
    Offset16Array,
    Offset32Array,
    Limits,
} from "../font_data.cp";
import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset32,
    Version16Dot16,
    MajorMinor,
} from "../../../font-types/src/index.cp";
import {
    ScriptList,
    FeatureList,
    LookupList,
    LookupHeader,
    LookupFlag,
    CoverageTable,
    ClassDef,
    FeatureVariations,
    SequenceLookupRecord,
    SequenceLookupRecordArray,
    ContextFormat,
} from "./layout_common.cp";

// ============================================================================
// GsubLookupType — GSUB Lookup Type Discriminant
// ============================================================================

/// OpenType GSUB lookup type identifiers (1..=8).
pub enum GsubLookupType {
    /// Lookup Type 1: Single Substitution.
    Single,
    /// Lookup Type 2: Multiple Substitution (one-to-many).
    Multiple,
    /// Lookup Type 3: Alternate Substitution.
    Alternate,
    /// Lookup Type 4: Ligature Substitution (many-to-one).
    Ligature,
    /// Lookup Type 5: Contextual Substitution.
    Context,
    /// Lookup Type 6: Chained Contextual Substitution.
    ChainedContext,
    /// Lookup Type 7: Extension Substitution (32-bit offset wrapper).
    Extension,
    /// Lookup Type 8: Reverse Chaining Contextual Single Substitution.
    ReverseChainSingle,
}

/// Convert a raw GSUB lookup type `u16` (`1..=8`) to `GsubLookupType`.
pub fn gsubLookupTypeFromU16(raw: u16): GsubLookupType? {
    if (raw == 1) return GsubLookupType.Single;
    if (raw == 2) return GsubLookupType.Multiple;
    if (raw == 3) return GsubLookupType.Alternate;
    if (raw == 4) return GsubLookupType.Ligature;
    if (raw == 5) return GsubLookupType.Context;
    if (raw == 6) return GsubLookupType.ChainedContext;
    if (raw == 7) return GsubLookupType.Extension;
    if (raw == 8) return GsubLookupType.ReverseChainSingle;
    return null;
}

/// Convert a `GsubLookupType` variant to its OpenType numeric ID (`1..=8`).
pub fn gsubLookupTypeToU16(ty: GsubLookupType): u16 {
    switch (ty) {
        GsubLookupType.Single => return 1,
        GsubLookupType.Multiple => return 2,
        GsubLookupType.Alternate => return 3,
        GsubLookupType.Ligature => return 4,
        GsubLookupType.Context => return 5,
        GsubLookupType.ChainedContext => return 6,
        GsubLookupType.Extension => return 7,
        GsubLookupType.ReverseChainSingle => return 8,
    }
}

// ============================================================================
// Lookup Type 1: SingleSubst (Format 1 & Format 2)
// ============================================================================

/// Format discriminant for `SingleSubst`.
pub enum SingleSubstFormat {
    Format1,
    Format2,
}

/// `SingleSubst` Format 1: calculates substitute glyph ID by adding `deltaGlyphId` (mod 65536).
pub struct SingleSubstFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub deltaGlyphId: i16;

    pub static fn read(data: FontData): SingleSubstFormat1! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const delta = try data.readI16(4);
        return SingleSubstFormat1 {
            data: data,
            coverageOffset: covOff,
            deltaGlyphId: delta,
        };
    }

    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    /// Apply this Format 1 single substitution to `gid`, returning `null` if not covered.
    pub fn substitute(gid: GlyphId16): GlyphId16? {
        const cov = _.coverage() catch return null;
        if (covIdx := cov.get(gid)) {
            * = covIdx;
            const sum: i32 = @as(i32, gid.raw) + @as(i32, _.deltaGlyphId);
            const wrapped: u16 = @as(u16, @truncate(@as(u32, @bitCast(sum))));
            return GlyphId16.new(wrapped);
        }
        return null;
    }
}

/// `SingleSubst` Format 2: explicit array of substitute glyph IDs indexed by coverage index.
pub struct SingleSubstFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub glyphCount: u16;

    pub static fn read(data: FontData): SingleSubstFormat2! {
        const fmt = try data.readU16(0);
        if (fmt != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return SingleSubstFormat2 {
            data: data,
            coverageOffset: covOff,
            glyphCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    pub fn substituteGlyphIds(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 6, @as(usize, _.glyphCount));
    }

    /// Apply this Format 2 single substitution to `gid`, returning `null` if not covered.
    pub fn substitute(gid: GlyphId16): GlyphId16? {
        const cov = _.coverage() catch return null;
        if (covIdx := cov.get(gid)) {
            const arr = _.substituteGlyphIds() catch return null;
            return arr.get(@as(usize, covIdx));
        }
        return null;
    }
}

/// Unified `SingleSubst` subtable (Format 1 or Format 2).
pub struct SingleSubst {
    pub data: FontData;
    pub format: SingleSubstFormat;

    pub static fn read(data: FontData): SingleSubst! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try SingleSubstFormat1.read(data);
            return SingleSubst { data: data, format: SingleSubstFormat.Format1 };
        } else if (fmt == 2) {
            * = try SingleSubstFormat2.read(data);
            return SingleSubst { data: data, format: SingleSubstFormat.Format2 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): SingleSubstFormat1? {
        if (_.format == SingleSubstFormat.Format1) {
            return SingleSubstFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): SingleSubstFormat2? {
        if (_.format == SingleSubstFormat.Format2) {
            return SingleSubstFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn coverage(): CoverageTable! {
        const covOff = try _.data.readOffset16(2);
        const sub = try _.data.resolveOffset16(covOff);
        return CoverageTable.read(sub);
    }

    /// Substitute `gid` if covered, returning `null` otherwise.
    pub fn substitute(gid: GlyphId16): GlyphId16? {
        switch (_.format) {
            SingleSubstFormat.Format1 => {
                const f1 = SingleSubstFormat1.read(_.data) catch return null;
                return f1.substitute(gid);
            },
            SingleSubstFormat.Format2 => {
                const f2 = SingleSubstFormat2.read(_.data) catch return null;
                return f2.substitute(gid);
            },
        }
    }
}

// ============================================================================
// Lookup Type 2: MultipleSubst & Sequence
// ============================================================================

/// Replacement glyph sequence for a single input glyph in `MultipleSubst`.
pub struct Sequence {
    pub data: FontData;
    pub glyphCount: u16;

    pub static fn read(data: FontData): Sequence! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return Sequence { data: data, glyphCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.glyphCount);
    }

    pub fn isEmpty(): bool {
        return _.glyphCount == 0;
    }

    pub fn substituteGlyphIds(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 2, @as(usize, _.glyphCount));
    }

    pub fn getGlyph(index: usize): GlyphId16? {
        if (index >= @as(usize, _.glyphCount)) return null;
        return _.data.readGlyphId16(2 + index * 2) catch return null;
    }
}

/// `MultipleSubst` Format 1: replaces a single glyph with a `Sequence` of glyphs.
pub struct MultipleSubst {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub sequenceCount: u16;

    pub static fn read(data: FontData): MultipleSubst! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return MultipleSubst {
            data: data,
            coverageOffset: covOff,
            sequenceCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.sequenceCount);
    }

    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    pub fn sequenceOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.sequenceCount));
    }

    pub fn getSequence(index: usize): Sequence! {
        const offsets = try _.sequenceOffsets();
        const sub = try offsets.resolve(index);
        return Sequence.read(sub);
    }

    /// Look up the replacement `Sequence` for `gid`, returning `null` if not covered.
    pub fn substituteForGlyph(gid: GlyphId16): Sequence?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            if (@as(usize, covIdx) >= @as(usize, _.sequenceCount)) {
                return ReadError.OutOfBounds;
            }
            return try _.getSequence(@as(usize, covIdx));
        }
        return null;
    }
}

// ============================================================================
// Lookup Type 3: AlternateSubst & AlternateSet
// ============================================================================

/// Set of alternate glyphs for a single input glyph in `AlternateSubst`.
pub struct AlternateSet {
    pub data: FontData;
    pub glyphCount: u16;

    pub static fn read(data: FontData): AlternateSet! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return AlternateSet { data: data, glyphCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.glyphCount);
    }

    pub fn isEmpty(): bool {
        return _.glyphCount == 0;
    }

    pub fn alternateGlyphIds(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 2, @as(usize, _.glyphCount));
    }

    pub fn getAlternate(index: usize): GlyphId16? {
        if (index >= @as(usize, _.glyphCount)) return null;
        return _.data.readGlyphId16(2 + index * 2) catch return null;
    }
}

/// `AlternateSubst` Format 1: maps a glyph to an `AlternateSet` of stylistic choices.
pub struct AlternateSubst {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub alternateSetCount: u16;

    pub static fn read(data: FontData): AlternateSubst! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return AlternateSubst {
            data: data,
            coverageOffset: covOff,
            alternateSetCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.alternateSetCount);
    }

    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    pub fn alternateSetOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.alternateSetCount));
    }

    pub fn getAlternateSet(index: usize): AlternateSet! {
        const offsets = try _.alternateSetOffsets();
        const sub = try offsets.resolve(index);
        return AlternateSet.read(sub);
    }

    /// Look up the `AlternateSet` for `gid`, returning `null` if not covered.
    pub fn alternatesForGlyph(gid: GlyphId16): AlternateSet?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            if (@as(usize, covIdx) >= @as(usize, _.alternateSetCount)) {
                return ReadError.OutOfBounds;
            }
            return try _.getAlternateSet(@as(usize, covIdx));
        }
        return null;
    }

    /// Select the `altIndex`-th alternate glyph for `gid`, or `null` if unavailable.
    pub fn selectAlternate(gid: GlyphId16, altIndex: usize): GlyphId16?! {
        if (set := try _.alternatesForGlyph(gid)) {
            return set.getAlternate(altIndex);
        }
        return null;
    }
}

// ============================================================================
// Lookup Type 4: LigatureSubst, LigatureSet, Ligature
// ============================================================================

/// Single ligature rule replacing a sequence of input glyphs with `ligatureGlyph`.
pub struct Ligature {
    pub data: FontData;
    pub ligatureGlyph: GlyphId16;
    pub componentCount: u16;

    pub static fn read(data: FontData): Ligature! {
        const ligGlyph = try data.readGlyphId16(0);
        const compCount = try data.readU16(2);
        if (compCount == 0) {
            return ReadError.MalformedData;
        }
        const tailCount = @as(usize, compCount) - 1;
        const needed = 4 + tailCount * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return Ligature {
            data: data,
            ligatureGlyph: ligGlyph,
            componentCount: compCount,
        };
    }

    /// Trailing component glyph IDs (`componentCount - 1` entries, excluding the first glyph).
    pub fn componentGlyphIds(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 4, @as(usize, _.componentCount) - 1);
    }

    /// Returns `true` if `following` begins with all trailing component glyph IDs of this ligature.
    pub fn matchesComponents(following: []const GlyphId16): bool {
        const tailLen = @as(usize, _.componentCount) - 1;
        if (following.len < tailLen) {
            return false;
        }
        let i: usize = 0;
        while (i < tailLen) {
            const expected = _.data.readGlyphId16(4 + i * 2) catch return false;
            if (following[i].raw != expected.raw) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Ordered list of `Ligature` rules sharing the same first input glyph.
pub struct LigatureSet {
    pub data: FontData;
    pub ligatureCount: u16;

    pub static fn read(data: FontData): LigatureSet! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return LigatureSet { data: data, ligatureCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.ligatureCount);
    }

    pub fn ligatureOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 2, @as(usize, _.ligatureCount));
    }

    pub fn getLigature(index: usize): Ligature! {
        const offsets = try _.ligatureOffsets();
        const sub = try offsets.resolve(index);
        return Ligature.read(sub);
    }

    /// Return the first `Ligature` in preference order matching `following` glyphs.
    pub fn matchLigature(following: []const GlyphId16): Ligature?! {
        let i: usize = 0;
        while (i < @as(usize, _.ligatureCount)) {
            const lig = try _.getLigature(i);
            if (lig.matchesComponents(following)) {
                return lig;
            }
            i += 1;
        }
        return null;
    }
}

/// `LigatureSubst` Format 1: maps covered first glyphs to their `LigatureSet` tables.
pub struct LigatureSubst {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub ligatureSetCount: u16;

    pub static fn read(data: FontData): LigatureSubst! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return LigatureSubst {
            data: data,
            coverageOffset: covOff,
            ligatureSetCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.ligatureSetCount);
    }

    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    pub fn ligatureSetOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.ligatureSetCount));
    }

    pub fn getLigatureSet(index: usize): LigatureSet! {
        const offsets = try _.ligatureSetOffsets();
        const sub = try offsets.resolve(index);
        return LigatureSet.read(sub);
    }

    /// Look up the `LigatureSet` for `firstGlyph`, returning `null` if not covered.
    pub fn ligatureSetForGlyph(firstGlyph: GlyphId16): LigatureSet?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(firstGlyph)) {
            if (@as(usize, covIdx) >= @as(usize, _.ligatureSetCount)) {
                return ReadError.OutOfBounds;
            }
            return try _.getLigatureSet(@as(usize, covIdx));
        }
        return null;
    }

    /// Match a ligature starting with `firstGlyph` followed by `following`.
    pub fn matchLigature(firstGlyph: GlyphId16, following: []const GlyphId16): Ligature?! {
        if (set := try _.ligatureSetForGlyph(firstGlyph)) {
            return set.matchLigature(following);
        }
        return null;
    }
}

// ============================================================================
// Lookup Type 5: ContextSubst (Format 1, 2, 3)
// ============================================================================

/// Sequence rule inside `ContextSubstFormat1`.
pub struct SubstSequenceRule {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): SubstSequenceRule! {
        const glyphCount = try data.readU16(0);
        const seqLookupCount = try data.readU16(2);
        if (glyphCount == 0) return ReadError.MalformedData;
        const needed = 4 + (@as(usize, glyphCount) - 1) * 2 + @as(usize, seqLookupCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return SubstSequenceRule {
            data: data,
            glyphCount: glyphCount,
            seqLookupCount: seqLookupCount,
        };
    }

    pub fn inputSequence(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 4, @as(usize, _.glyphCount) - 1);
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        const off = 4 + (@as(usize, _.glyphCount) - 1) * 2;
        return SequenceLookupRecordArray.new(_.data, off, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `SubstSequenceRule`s for a single first glyph.
pub struct SubstSequenceRuleSet {
    pub data: FontData;
    pub seqRuleCount: u16;

    pub static fn read(data: FontData): SubstSequenceRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return SubstSequenceRuleSet { data: data, seqRuleCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.seqRuleCount);
    }

    pub fn getRule(index: usize): SubstSequenceRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.seqRuleCount));
        return SubstSequenceRule.read(try offsets.resolve(index));
    }
}

/// Class-based sequence rule inside `ContextSubstFormat2`.
pub struct SubstClassSequenceRule {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): SubstClassSequenceRule! {
        const glyphCount = try data.readU16(0);
        const seqLookupCount = try data.readU16(2);
        if (glyphCount == 0) return ReadError.MalformedData;
        const needed = 4 + (@as(usize, glyphCount) - 1) * 2 + @as(usize, seqLookupCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return SubstClassSequenceRule {
            data: data,
            glyphCount: glyphCount,
            seqLookupCount: seqLookupCount,
        };
    }

    pub fn inputSequence(): U16Array! {
        return U16Array.new(_.data, 4, @as(usize, _.glyphCount) - 1);
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        const off = 4 + (@as(usize, _.glyphCount) - 1) * 2;
        return SequenceLookupRecordArray.new(_.data, off, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `SubstClassSequenceRule`s for a single starting glyph class.
pub struct SubstClassSequenceRuleSet {
    pub data: FontData;
    pub classSeqRuleCount: u16;

    pub static fn read(data: FontData): SubstClassSequenceRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return SubstClassSequenceRuleSet { data: data, classSeqRuleCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.classSeqRuleCount);
    }

    pub fn getRule(index: usize): SubstClassSequenceRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.classSeqRuleCount));
        return SubstClassSequenceRule.read(try offsets.resolve(index));
    }
}

/// `ContextSubst` Format 1 (simple glyph contexts).
pub struct ContextSubstFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub seqRuleSetCount: u16;

    pub static fn read(data: FontData): ContextSubstFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ContextSubstFormat1 {
            data: data,
            coverageOffset: covOff,
            seqRuleSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getRuleSet(index: usize): SubstSequenceRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 6, @as(usize, _.seqRuleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try SubstSequenceRuleSet.read(sub);
        }
        return null;
    }
}

/// `ContextSubst` Format 2 (class-based glyph contexts).
pub struct ContextSubstFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub classDefOffset: Offset16;
    pub classSeqRuleSetCount: u16;

    pub static fn read(data: FontData): ContextSubstFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const clsOff = try data.readOffset16(4);
        const count = try data.readU16(6);
        if (8 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ContextSubstFormat2 {
            data: data,
            coverageOffset: covOff,
            classDefOffset: clsOff,
            classSeqRuleSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn classDef(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.classDefOffset));
    }

    pub fn getClassRuleSet(index: usize): SubstClassSequenceRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 8, @as(usize, _.classSeqRuleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try SubstClassSequenceRuleSet.read(sub);
        }
        return null;
    }
}

/// `ContextSubst` Format 3 (coverage-based glyph contexts).
pub struct ContextSubstFormat3 {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): ContextSubstFormat3! {
        if ((try data.readU16(0)) != 3) return ReadError.InvalidFormat;
        const glyphCount = try data.readU16(2);
        const seqCount = try data.readU16(4);
        const needed = 6 + @as(usize, glyphCount) * 2 + @as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return ContextSubstFormat3 {
            data: data,
            glyphCount: glyphCount,
            seqLookupCount: seqCount,
        };
    }

    pub fn coverageOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.glyphCount));
    }

    pub fn getCoverage(index: usize): CoverageTable! {
        const offsets = try _.coverageOffsets();
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        const off = 6 + @as(usize, _.glyphCount) * 2;
        return SequenceLookupRecordArray.new(_.data, off, @as(usize, _.seqLookupCount));
    }
}

/// Unified `ContextSubst` (GSUB Lookup Type 5) supporting Formats 1, 2, and 3.
pub struct ContextSubst {
    pub data: FontData;
    pub format: ContextFormat;

    pub static fn read(data: FontData): ContextSubst! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ContextSubstFormat1.read(data);
            return ContextSubst { data: data, format: ContextFormat.Format1 };
        } else if (fmt == 2) {
            * = try ContextSubstFormat2.read(data);
            return ContextSubst { data: data, format: ContextFormat.Format2 };
        } else if (fmt == 3) {
            * = try ContextSubstFormat3.read(data);
            return ContextSubst { data: data, format: ContextFormat.Format3 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): ContextSubstFormat1? {
        if (_.format == ContextFormat.Format1) {
            return ContextSubstFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): ContextSubstFormat2? {
        if (_.format == ContextFormat.Format2) {
            return ContextSubstFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat3(): ContextSubstFormat3? {
        if (_.format == ContextFormat.Format3) {
            return ContextSubstFormat3.read(_.data) catch return null;
        }
        return null;
    }
}

// ============================================================================
// Lookup Type 6: ChainedContextSubst (Format 1, 2, 3)
// ============================================================================

/// Chained sequence rule inside `ChainedContextSubstFormat1`.
pub struct ChainedSubstRule {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputOffset: usize;
    pub lookaheadOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedSubstRule! {
        let cur = data.cursor();
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const inCount = try cur.readU16();
        if (inCount == 0) return ReadError.MalformedData;
        const inputOff = cur.position();
        try cur.advance((@as(usize, inCount) - 1) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const seqCount = try cur.readU16();
        const seqOff = cur.position();
        try cur.advance(@as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN);
        return ChainedSubstRule {
            data: data,
            backtrackGlyphCount: btCount,
            inputGlyphCount: inCount,
            lookaheadGlyphCount: laCount,
            seqLookupCount: seqCount,
            inputOffset: inputOff,
            lookaheadOffset: laOff,
            seqLookupOffset: seqOff,
        };
    }

    pub fn backtrackSequence(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 2, @as(usize, _.backtrackGlyphCount));
    }

    pub fn inputSequence(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, _.inputOffset, @as(usize, _.inputGlyphCount) - 1);
    }

    pub fn lookaheadSequence(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, _.lookaheadOffset, @as(usize, _.lookaheadGlyphCount));
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, _.seqLookupOffset, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `ChainedSubstRule`s.
pub struct ChainedSubstRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): ChainedSubstRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedSubstRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.ruleCount);
    }

    pub fn getRule(index: usize): ChainedSubstRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return ChainedSubstRule.read(try offsets.resolve(index));
    }
}

/// Class-based chained sequence rule inside `ChainedContextSubstFormat2`.
pub struct ChainedSubstClassRule {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputOffset: usize;
    pub lookaheadOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedSubstClassRule! {
        let cur = data.cursor();
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const inCount = try cur.readU16();
        if (inCount == 0) return ReadError.MalformedData;
        const inputOff = cur.position();
        try cur.advance((@as(usize, inCount) - 1) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const seqCount = try cur.readU16();
        const seqOff = cur.position();
        try cur.advance(@as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN);
        return ChainedSubstClassRule {
            data: data,
            backtrackGlyphCount: btCount,
            inputGlyphCount: inCount,
            lookaheadGlyphCount: laCount,
            seqLookupCount: seqCount,
            inputOffset: inputOff,
            lookaheadOffset: laOff,
            seqLookupOffset: seqOff,
        };
    }

    pub fn backtrackSequence(): U16Array! {
        return U16Array.new(_.data, 2, @as(usize, _.backtrackGlyphCount));
    }

    pub fn inputSequence(): U16Array! {
        return U16Array.new(_.data, _.inputOffset, @as(usize, _.inputGlyphCount) - 1);
    }

    pub fn lookaheadSequence(): U16Array! {
        return U16Array.new(_.data, _.lookaheadOffset, @as(usize, _.lookaheadGlyphCount));
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, _.seqLookupOffset, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `ChainedSubstClassRule`s.
pub struct ChainedSubstClassRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): ChainedSubstClassRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedSubstClassRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize {
        return @as(usize, _.ruleCount);
    }

    pub fn getRule(index: usize): ChainedSubstClassRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return ChainedSubstClassRule.read(try offsets.resolve(index));
    }
}

/// `ChainedContextSubst` Format 1 (simple glyph contexts).
pub struct ChainedContextSubstFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub ruleSetCount: u16;

    pub static fn read(data: FontData): ChainedContextSubstFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedContextSubstFormat1 {
            data: data,
            coverageOffset: covOff,
            ruleSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getRuleSet(index: usize): ChainedSubstRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 6, @as(usize, _.ruleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try ChainedSubstRuleSet.read(sub);
        }
        return null;
    }
}

/// `ChainedContextSubst` Format 2 (class-based glyph contexts).
pub struct ChainedContextSubstFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub backtrackClassDefOffset: Offset16;
    pub inputClassDefOffset: Offset16;
    pub lookaheadClassDefOffset: Offset16;
    pub classRuleSetCount: u16;

    pub static fn read(data: FontData): ChainedContextSubstFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const btOff = try data.readOffset16(4);
        const inOff = try data.readOffset16(6);
        const laOff = try data.readOffset16(8);
        const count = try data.readU16(10);
        if (12 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedContextSubstFormat2 {
            data: data,
            coverageOffset: covOff,
            backtrackClassDefOffset: btOff,
            inputClassDefOffset: inOff,
            lookaheadClassDefOffset: laOff,
            classRuleSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn backtrackClassDef(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.backtrackClassDefOffset));
    }

    pub fn inputClassDef(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.inputClassDefOffset));
    }

    pub fn lookaheadClassDef(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.lookaheadClassDefOffset));
    }

    pub fn getClassRuleSet(index: usize): ChainedSubstClassRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 12, @as(usize, _.classRuleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try ChainedSubstClassRuleSet.read(sub);
        }
        return null;
    }
}

/// `ChainedContextSubst` Format 3 (coverage-based glyph contexts).
pub struct ChainedContextSubstFormat3 {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputCoveragesOffset: usize;
    pub lookaheadCoveragesOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedContextSubstFormat3! {
        let cur = data.cursor();
        if ((try cur.readU16()) != 3) return ReadError.InvalidFormat;
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const inCount = try cur.readU16();
        const inOff = cur.position();
        try cur.advance(@as(usize, inCount) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const seqCount = try cur.readU16();
        const seqOff = cur.position();
        try cur.advance(@as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN);
        return ChainedContextSubstFormat3 {
            data: data,
            backtrackGlyphCount: btCount,
            inputGlyphCount: inCount,
            lookaheadGlyphCount: laCount,
            seqLookupCount: seqCount,
            inputCoveragesOffset: inOff,
            lookaheadCoveragesOffset: laOff,
            seqLookupOffset: seqOff,
        };
    }

    pub fn getBacktrackCoverage(index: usize): CoverageTable! {
        const offsets = try Offset16Array.new(_.data, 4, @as(usize, _.backtrackGlyphCount));
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn getInputCoverage(index: usize): CoverageTable! {
        const offsets = try Offset16Array.new(_.data, _.inputCoveragesOffset, @as(usize, _.inputGlyphCount));
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn getLookaheadCoverage(index: usize): CoverageTable! {
        const offsets = try Offset16Array.new(_.data, _.lookaheadCoveragesOffset, @as(usize, _.lookaheadGlyphCount));
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, _.seqLookupOffset, @as(usize, _.seqLookupCount));
    }
}

/// Unified `ChainedContextSubst` (GSUB Lookup Type 6) supporting Formats 1, 2, and 3.
pub struct ChainedContextSubst {
    pub data: FontData;
    pub format: ContextFormat;

    pub static fn read(data: FontData): ChainedContextSubst! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ChainedContextSubstFormat1.read(data);
            return ChainedContextSubst { data: data, format: ContextFormat.Format1 };
        } else if (fmt == 2) {
            * = try ChainedContextSubstFormat2.read(data);
            return ChainedContextSubst { data: data, format: ContextFormat.Format2 };
        } else if (fmt == 3) {
            * = try ChainedContextSubstFormat3.read(data);
            return ChainedContextSubst { data: data, format: ContextFormat.Format3 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): ChainedContextSubstFormat1? {
        if (_.format == ContextFormat.Format1) {
            return ChainedContextSubstFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): ChainedContextSubstFormat2? {
        if (_.format == ContextFormat.Format2) {
            return ChainedContextSubstFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat3(): ChainedContextSubstFormat3? {
        if (_.format == ContextFormat.Format3) {
            return ChainedContextSubstFormat3.read(_.data) catch return null;
        }
        return null;
    }
}

// ============================================================================
// Lookup Type 7: ExtensionSubst & Lookup Type 8: ReverseChainSingleSubst
// ============================================================================

/// `ExtensionSubst` Format 1 (GSUB Lookup Type 7): 32-bit offset indirection to another subtable.
pub struct ExtensionSubst {
    pub data: FontData;
    pub extensionLookupType: u16;
    pub extensionOffset: Offset32;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): ExtensionSubst! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const extType = try data.readU16(2);
        if (extType == 7) {
            // Extension subtable cannot point to another Extension subtable.
            return ReadError.MalformedData;
        }
        const extOff = try data.readOffset32(4);
        return ExtensionSubst {
            data: data,
            extensionLookupType: extType,
            extensionOffset: extOff,
        };
    }

    pub fn lookupType(): GsubLookupType? {
        return gsubLookupTypeFromU16(_.extensionLookupType);
    }

    /// Resolve the wrapped subtable's `FontData` via the 32-bit offset.
    pub fn extensionData(): FontData! {
        return _.data.resolveOffset32(_.extensionOffset);
    }
}

/// `ReverseChainSingleSubst` Format 1 (GSUB Lookup Type 8).
pub struct ReverseChainSingleSubst {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub backtrackGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub glyphCount: u16;
    pub lookaheadCoveragesOffset: usize;
    pub substituteGlyphIdsOffset: usize;

    pub static fn read(data: FontData): ReverseChainSingleSubst! {
        let cur = data.cursor();
        if ((try cur.readU16()) != 1) return ReadError.InvalidFormat;
        const covOff = try cur.readOffset16();
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const glyphCount = try cur.readU16();
        const substOff = cur.position();
        try cur.advance(@as(usize, glyphCount) * 2);
        return ReverseChainSingleSubst {
            data: data,
            coverageOffset: covOff,
            backtrackGlyphCount: btCount,
            lookaheadGlyphCount: laCount,
            glyphCount: glyphCount,
            lookaheadCoveragesOffset: laOff,
            substituteGlyphIdsOffset: substOff,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn backtrackCoverageOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.backtrackGlyphCount));
    }

    pub fn lookaheadCoverageOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, _.lookaheadCoveragesOffset, @as(usize, _.lookaheadGlyphCount));
    }

    pub fn getBacktrackCoverage(index: usize): CoverageTable! {
        const offsets = try _.backtrackCoverageOffsets();
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn getLookaheadCoverage(index: usize): CoverageTable! {
        const offsets = try _.lookaheadCoverageOffsets();
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn substituteGlyphIds(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, _.substituteGlyphIdsOffset, @as(usize, _.glyphCount));
    }

    /// Look up the direct substitute glyph for `gid` (ignoring backtrack/lookahead context).
    pub fn substituteForGlyph(gid: GlyphId16): GlyphId16?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            const arr = try _.substituteGlyphIds();
            return arr.get(@as(usize, covIdx));
        }
        return null;
    }
}

// ============================================================================
// Resolved GSUB Subtable Descriptor & Top-Level `Gsub` Table
// ============================================================================

/// Result of unwrapping a GSUB subtable (automatically following Extension Type 7).
pub struct ResolvedGsubSubtable {
    pub lookupType: GsubLookupType;
    pub data: FontData;
}

/// Top-level OpenType `GSUB` (Glyph Substitution) table reader (v1.0 and v1.1).
pub struct Gsub {
    pub data: FontData;
    pub version: MajorMinor;
    pub scriptListOffset: Offset16;
    pub featureListOffset: Offset16;
    pub lookupListOffset: Offset16;
    pub featureVariationsOffset: Offset32;

    pub const HEADER_V1_0_LEN: usize = 10;
    pub const HEADER_V1_1_LEN: usize = 14;

    /// Parse a `GSUB` table from raw `FontData` (supports v1.0 and v1.1).
    pub static fn read(data: FontData): Gsub! {
        if (data.len() < Gsub.HEADER_V1_0_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) {
            return ReadError.InvalidVersion;
        }
        const scriptOff = try data.readOffset16(4);
        const featureOff = try data.readOffset16(6);
        const lookupOff = try data.readOffset16(8);
        let fvOff = Offset32.NULL;
        if (ver.minor >= 1) {
            if (data.len() < Gsub.HEADER_V1_1_LEN) {
                return ReadError.OutOfBounds;
            }
            fvOff = try data.readOffset32(10);
        }
        return Gsub {
            data: data,
            version: ver,
            scriptListOffset: scriptOff,
            featureListOffset: featureOff,
            lookupListOffset: lookupOff,
            featureVariationsOffset: fvOff,
        };
    }

    pub fn scriptList(): ScriptList! {
        return ScriptList.read(try _.data.resolveOffset16(_.scriptListOffset));
    }

    pub fn featureList(): FeatureList! {
        return FeatureList.read(try _.data.resolveOffset16(_.featureListOffset));
    }

    pub fn lookupList(): LookupList! {
        return LookupList.read(try _.data.resolveOffset16(_.lookupListOffset));
    }

    /// Resolve the optional `FeatureVariations` table (present in GSUB v1.1+).
    pub fn featureVariations(): FeatureVariations?! {
        if (_.version.minor < 1) {
            return null;
        }
        if (sub := try _.data.resolveNullableOffset32(_.featureVariationsOffset)) {
            return try FeatureVariations.read(sub);
        }
        return null;
    }

    /// Resolve a `LookupHeader` by index from the GSUB `LookupList`.
    pub fn getLookup(lookupIndex: usize): LookupHeader! {
        const ll = try _.lookupList();
        return ll.getLookup(lookupIndex);
    }

    /// Unwrap a subtable of `lookup`, following `ExtensionSubst` (Type 7) if needed.
    pub fn resolveSubtable(lookup: LookupHeader, subtableIndex: usize): ResolvedGsubSubtable! {
        const rawSub = try lookup.subtableData(subtableIndex);
        const baseType = gsubLookupTypeFromU16(lookup.lookupType) orelse return ReadError.InvalidFormat;
        if (baseType == GsubLookupType.Extension) {
            const ext = try ExtensionSubst.read(rawSub);
            const innerType = ext.lookupType() orelse return ReadError.InvalidFormat;
            const innerData = try ext.extensionData();
            return ResolvedGsubSubtable {
                lookupType: innerType,
                data: innerData,
            };
        }
        return ResolvedGsubSubtable {
            lookupType: baseType,
            data: rawSub,
        };
    }

    /// Apply a `SingleSubst` lookup (including Extension-wrapped SingleSubst) to `gid`.
    /// Returns the substituted `GlyphId16` or `null` if no subtable covers `gid`.
    pub fn applySingleSubst(lookupIndex: usize, gid: GlyphId16): GlyphId16?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GsubLookupType.Single) {
                const sub = try SingleSubst.read(resolved.data);
                if (outGid := sub.substitute(gid)) {
                    return outGid;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Convenience helper to match a ligature using a `LigatureSubst` lookup at `lookupIndex`.
    pub fn applyLigatureSubst(
        lookupIndex: usize,
        firstGlyph: GlyphId16,
        following: []const GlyphId16,
    ): Ligature?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GsubLookupType.Ligature) {
                const sub = try LigatureSubst.read(resolved.data);
                if (lig := try sub.matchLigature(firstGlyph, following)) {
                    return lig;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Convenience helper to look up a `MultipleSubst` expansion sequence for `gid`.
    pub fn applyMultipleSubst(lookupIndex: usize, gid: GlyphId16): Sequence?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GsubLookupType.Multiple) {
                const sub = try MultipleSubst.read(resolved.data);
                if (seq := try sub.substituteForGlyph(gid)) {
                    return seq;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Convenience helper to select an alternate glyph for `gid` from an `AlternateSubst` lookup.
    pub fn applyAlternateSubst(lookupIndex: usize, gid: GlyphId16, altIndex: usize): GlyphId16?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GsubLookupType.Alternate) {
                const sub = try AlternateSubst.read(resolved.data);
                if (alt := try sub.selectAlternate(gid, altIndex)) {
                    return alt;
                }
            }
            i += 1;
        }
        return null;
    }
}

/// Standalone helper to apply a `SingleSubst` lookup directly on a `Gsub` table.
pub fn applySingleSubst(gsub: Gsub, lookupIndex: usize, gid: GlyphId16): GlyphId16?! {
    return gsub.applySingleSubst(lookupIndex, gid);
}

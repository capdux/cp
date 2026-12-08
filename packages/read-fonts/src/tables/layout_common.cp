// OpenType Layout Common Table Formats (OTL).
//
// Ported from `read_fonts::tables::layout` (crates.io/read-fonts@0.47.0).
// Provides shared structures used across GDEF, GSUB, GPOS, BASE, JSTF, and MATH:
// - ScriptList, ScriptRecord, Script, LangSysRecord, LangSys
// - FeatureList, FeatureRecord, Feature, FeatureParams (Size, StylisticSet, CharacterVariant)
// - LookupList, LookupHeader, LookupFlag
// - CoverageTable (Format 1 & 2, binary search), RangeRecord
// - ClassDef (Format 1 & 2, binary search), ClassRangeRecord
// - DeviceOrVariationIndex, DeviceTable, VariationIndex
// - SequenceLookupRecord, SequenceContext (Format 1..3), ChainedSequenceContext (Format 1..3)
// - ConditionSet, Condition (Format 1..5), FeatureVariations, FeatureVariationRecord, FeatureTableSubstitution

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

// ============================================================================
// Constants & Discriminant Enums
// ============================================================================

/// Sentinel value indicating no required feature in a `LangSys` table.
pub const NO_REQUIRED_FEATURE: u16 = 0xFFFF;

/// Well-known OpenType script tags.
pub const SCRIPT_DFLT: Tag = Tag.new(['D', 'F', 'L', 'T']);
pub const SCRIPT_LATN: Tag = Tag.new(['l', 'a', 't', 'n']);
pub const SCRIPT_ARAB: Tag = Tag.new(['a', 'r', 'a', 'b']);
pub const SCRIPT_DEVA: Tag = Tag.new(['d', 'e', 'v', 'a']);
pub const SCRIPT_HANI: Tag = Tag.new(['h', 'a', 'n', 'i']);
pub const SCRIPT_CYRL: Tag = Tag.new(['c', 'y', 'r', 'l']);
pub const SCRIPT_GREK: Tag = Tag.new(['g', 'r', 'e', 'k']);
pub const SCRIPT_HEBR: Tag = Tag.new(['h', 'e', 'b', 'r']);
pub const SCRIPT_THAI: Tag = Tag.new(['t', 'h', 'a', 'i']);

/// Well-known feature tags with structured `FeatureParams` subtables.
pub const FEATURE_SIZE: Tag = Tag.new(['s', 'i', 'z', 'e']);

/// Format discriminant for `CoverageTable`.
pub enum CoverageFormat {
    Format1,
    Format2,
}

/// Format discriminant for `ClassDef`.
pub enum ClassDefFormat {
    Format1,
    Format2,
}

/// Delta format discriminant for `DeviceTable` / `VariationIndex`.
pub enum DeltaFormat {
    Local2BitDeltas,
    Local4BitDeltas,
    Local8BitDeltas,
    VariationIndex,
}

/// Discriminant for `FeatureParams`.
pub enum FeatureParamsKind {
    None,
    Size,
    StylisticSet,
    CharacterVariant,
}

/// Format discriminant for `Condition` tables (OpenType 1.8 / 1.9.1).
pub enum ConditionFormat {
    Format1,
    Format2,
    Format3,
    Format4,
    Format5,
}

/// Format discriminant for `SequenceContext` / `ChainedSequenceContext`.
pub enum ContextFormat {
    Format1,
    Format2,
    Format3,
}

// ============================================================================
// LookupFlag — 16-bit Bitfield for Lookup Traversal Control
// ============================================================================

/// OpenType LookupFlag bitfield controlling glyph filtering and direction.
pub struct LookupFlag {
    pub bits: u16;

    /// Bit 0: Position the last glyph in a cursive attachment at the baseline.
    pub const RIGHT_TO_LEFT: u16 = 0x0001;
    /// Bit 1: Skip over base glyphs (GDEF class 1).
    pub const IGNORE_BASE_GLYPHS: u16 = 0x0002;
    /// Bit 2: Skip over ligatures (GDEF class 2).
    pub const IGNORE_LIGATURES: u16 = 0x0004;
    /// Bit 3: Skip over all combining marks (GDEF class 3).
    pub const IGNORE_MARKS: u16 = 0x0008;
    /// Bit 4: Lookup table includes a trailing `markFilteringSet` index.
    pub const USE_MARK_FILTERING_SET: u16 = 0x0010;
    /// Bits 5..7: Reserved for future use.
    pub const RESERVED_MASK: u16 = 0x00E0;
    /// Bits 8..15: If non-zero, skip marks of attachment type different from this value.
    pub const MARK_ATTACHMENT_TYPE_MASK: u16 = 0xFF00;

    pub const EMPTY: LookupFlag = LookupFlag { bits: 0 };

    pub static fn fromBits(bits: u16): LookupFlag {
        return LookupFlag { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn isRightToLeft(): bool {
        return (_.bits & LookupFlag.RIGHT_TO_LEFT) != 0;
    }

    pub fn ignoreBaseGlyphs(): bool {
        return (_.bits & LookupFlag.IGNORE_BASE_GLYPHS) != 0;
    }

    pub fn ignoreLigatures(): bool {
        return (_.bits & LookupFlag.IGNORE_LIGATURES) != 0;
    }

    pub fn ignoreMarks(): bool {
        return (_.bits & LookupFlag.IGNORE_MARKS) != 0;
    }

    pub fn useMarkFilteringSet(): bool {
        return (_.bits & LookupFlag.USE_MARK_FILTERING_SET) != 0;
    }

    /// Return the 8-bit mark attachment class filter (0 means unfiltered).
    pub fn markAttachmentType(): u8 {
        return @as(u8, @truncate((_.bits & LookupFlag.MARK_ATTACHMENT_TYPE_MASK) >> 8));
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn unionWith(other: LookupFlag): LookupFlag {
        return LookupFlag { bits: _.bits | other.bits };
    }

    pub fn intersectionWith(other: LookupFlag): LookupFlag {
        return LookupFlag { bits: _.bits & other.bits };
    }

    pub fn eql(other: LookupFlag): bool {
        return _.bits == other.bits;
    }
}

// ============================================================================
// ScriptList, ScriptRecord, Script, LangSysRecord, LangSys
// ============================================================================

/// Entry in a `ScriptList` mapping a 4-byte script tag to a `Script` table offset.
pub struct ScriptRecord {
    pub scriptTag: Tag;
    pub scriptOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): ScriptRecord! {
        const tag = try data.readTag(offset);
        const off = try data.readOffset16(offset + 4);
        return ScriptRecord {
            scriptTag: tag,
            scriptOffset: off,
        };
    }

    /// Resolve the `Script` table relative to the owning `ScriptList` data.
    pub fn resolve(scriptListData: FontData): Script! {
        const sub = try scriptListData.resolveOffset16(_.scriptOffset);
        return Script.read(sub);
    }
}

/// OpenType `ScriptList` table containing sorted `ScriptRecord` entries.
pub struct ScriptList {
    pub data: FontData;
    pub count: u16;

    pub static fn read(data: FontData): ScriptList! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * ScriptRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ScriptList {
            data: data,
            count: count,
        };
    }

    pub fn scriptCount(): u16 {
        return _.count;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Read the `ScriptRecord` at `index`.
    pub fn getRecord(index: usize): ScriptRecord! {
        if (index >= @as(usize, _.count)) {
            return ReadError.OutOfBounds;
        }
        return ScriptRecord.read(_.data, 2 + index * ScriptRecord.BYTE_LEN);
    }

    /// Resolve the `Script` table at `index`.
    pub fn getScript(index: usize): Script! {
        const rec = try _.getRecord(index);
        return rec.resolve(_.data);
    }

    /// Binary-search for a script record index by `tag` (with linear fallback if unsorted).
    pub fn findScriptIndex(tag: Tag): usize? {
        const target = tag.toU32();
        let lo: usize = 0;
        let hi: usize = @as(usize, _.count);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.getRecord(mid) catch return null;
            const cur = rec.scriptTag.toU32();
            if (cur == target) {
                return mid;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        // Fallback linear scan for fonts with slightly unsorted script records.
        let i: usize = 0;
        while (i < @as(usize, _.count)) {
            const rec = _.getRecord(i) catch return null;
            if (rec.scriptTag.toU32() == target) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Look up and resolve a `Script` table by `tag`.
    pub fn findScript(tag: Tag): Script?! {
        if (idx := _.findScriptIndex(tag)) {
            return try _.getScript(idx);
        }
        return null;
    }

    /// Select the first matching script from a preference list, falling back to `DFLT`.
    pub fn selectScript(tags: []const Tag): Script?! {
        let i: usize = 0;
        while (i < tags.len) {
            if (s := try _.findScript(tags[i])) {
                return s;
            }
            i += 1;
        }
        return _.findScript(SCRIPT_DFLT);
    }
}

/// Entry in a `Script` table mapping a 4-byte language system tag to a `LangSys` offset.
pub struct LangSysRecord {
    pub langSysTag: Tag;
    pub langSysOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): LangSysRecord! {
        const tag = try data.readTag(offset);
        const off = try data.readOffset16(offset + 4);
        return LangSysRecord {
            langSysTag: tag,
            langSysOffset: off,
        };
    }

    /// Resolve the `LangSys` table relative to the owning `Script` table data.
    pub fn resolve(scriptData: FontData): LangSys! {
        const sub = try scriptData.resolveOffset16(_.langSysOffset);
        return LangSys.read(sub);
    }
}

/// OpenType `Script` table referencing a default `LangSys` and tagged language systems.
pub struct Script {
    pub data: FontData;
    pub defaultLangSysOffset: Offset16;
    pub count: u16;

    pub static fn read(data: FontData): Script! {
        const defaultOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * LangSysRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Script {
            data: data,
            defaultLangSysOffset: defaultOff,
            count: count,
        };
    }

    /// Resolve the optional default `LangSys` table.
    pub fn defaultLangSys(): LangSys?! {
        if (sub := try _.data.resolveNullableOffset16(_.defaultLangSysOffset)) {
            return try LangSys.read(sub);
        }
        return null;
    }

    pub fn langSysCount(): u16 {
        return _.count;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    /// Read the `LangSysRecord` at `index`.
    pub fn getLangSysRecord(index: usize): LangSysRecord! {
        if (index >= @as(usize, _.count)) {
            return ReadError.OutOfBounds;
        }
        return LangSysRecord.read(_.data, 4 + index * LangSysRecord.BYTE_LEN);
    }

    /// Resolve the `LangSys` table at `index`.
    pub fn getLangSys(index: usize): LangSys! {
        const rec = try _.getLangSysRecord(index);
        return rec.resolve(_.data);
    }

    /// Binary-search for a `LangSysRecord` index matching `tag`.
    pub fn findLangSysIndex(tag: Tag): usize? {
        const target = tag.toU32();
        let lo: usize = 0;
        let hi: usize = @as(usize, _.count);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.getLangSysRecord(mid) catch return null;
            const cur = rec.langSysTag.toU32();
            if (cur == target) {
                return mid;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let i: usize = 0;
        while (i < @as(usize, _.count)) {
            const rec = _.getLangSysRecord(i) catch return null;
            if (rec.langSysTag.toU32() == target) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Resolve a `LangSys` table matching `tag`, or `null` if not present.
    pub fn findLangSys(tag: Tag): LangSys?! {
        if (idx := _.findLangSysIndex(tag)) {
            return try _.getLangSys(idx);
        }
        return null;
    }

    /// Resolve `LangSys` for `tag`, falling back to `defaultLangSys()`.
    pub fn langSysForTag(tag: Tag): LangSys?! {
        if (ls := try _.findLangSys(tag)) {
            return ls;
        }
        return _.defaultLangSys();
    }
}

/// OpenType `LangSys` (Language System) table listing active feature indices.
pub struct LangSys {
    pub data: FontData;
    pub lookupOrderOffset: Offset16;
    pub requiredFeatureIndexRaw: u16;
    pub featureIndexCount: u16;

    pub static fn read(data: FontData): LangSys! {
        const lookupOrder = try data.readOffset16(0);
        const reqIdx = try data.readU16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return LangSys {
            data: data,
            lookupOrderOffset: lookupOrder,
            requiredFeatureIndexRaw: reqIdx,
            featureIndexCount: count,
        };
    }

    /// Required feature index, or `null` when set to `0xFFFF`.
    pub fn requiredFeatureIndex(): u16? {
        if (_.requiredFeatureIndexRaw == NO_REQUIRED_FEATURE) {
            return null;
        }
        return _.requiredFeatureIndexRaw;
    }

    pub fn featureCount(): u16 {
        return _.featureIndexCount;
    }

    pub fn len(): usize {
        return @as(usize, _.featureIndexCount);
    }

    /// Zero-copy array of feature indices into the parent `FeatureList`.
    pub fn featureIndices(): U16Array! {
        return U16Array.new(_.data, 6, @as(usize, _.featureIndexCount));
    }

    /// Get the feature index at `index`.
    pub fn getFeatureIndex(index: usize): u16? {
        if (index >= @as(usize, _.featureIndexCount)) {
            return null;
        }
        return _.data.readU16(6 + index * 2) catch return null;
    }

    /// Returns `true` if `featureIdx` is referenced by this `LangSys` (either required or optional).
    pub fn containsFeatureIndex(featureIdx: u16): bool {
        if (_.requiredFeatureIndexRaw == featureIdx && featureIdx != NO_REQUIRED_FEATURE) {
            return true;
        }
        let i: usize = 0;
        while (i < @as(usize, _.featureIndexCount)) {
            const v = _.getFeatureIndex(i) orelse return false;
            if (v == featureIdx) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

// ============================================================================
// FeatureList, FeatureRecord, Feature, FeatureParams
// ============================================================================

/// Entry in a `FeatureList` mapping a 4-byte feature tag to a `Feature` table offset.
pub struct FeatureRecord {
    pub featureTag: Tag;
    pub featureOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): FeatureRecord! {
        const tag = try data.readTag(offset);
        const off = try data.readOffset16(offset + 4);
        return FeatureRecord {
            featureTag: tag,
            featureOffset: off,
        };
    }

    /// Resolve the `Feature` table relative to the owning `FeatureList` data.
    pub fn resolve(featureListData: FontData): Feature! {
        const sub = try featureListData.resolveOffset16(_.featureOffset);
        return Feature.read(sub);
    }
}

/// OpenType `FeatureList` table containing `FeatureRecord` entries.
pub struct FeatureList {
    pub data: FontData;
    pub count: u16;

    pub static fn read(data: FontData): FeatureList! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * FeatureRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return FeatureList {
            data: data,
            count: count,
        };
    }

    pub fn featureCount(): u16 {
        return _.count;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Read the `FeatureRecord` at `index`.
    pub fn getRecord(index: usize): FeatureRecord! {
        if (index >= @as(usize, _.count)) {
            return ReadError.OutOfBounds;
        }
        return FeatureRecord.read(_.data, 2 + index * FeatureRecord.BYTE_LEN);
    }

    /// Resolve the `Feature` table at `index`.
    pub fn getFeature(index: usize): Feature! {
        const rec = try _.getRecord(index);
        return rec.resolve(_.data);
    }

    /// Return the first feature record index matching `tag`.
    pub fn findFeatureIndex(tag: Tag): usize? {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.count)) {
            const rec = _.getRecord(i) catch return null;
            if (rec.featureTag.toU32() == target) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Resolve the first `Feature` table matching `tag`.
    pub fn findFeature(tag: Tag): Feature?! {
        if (idx := _.findFeatureIndex(tag)) {
            return try _.getFeature(idx);
        }
        return null;
    }

    /// Count how many `FeatureRecord`s share the given `tag`.
    pub fn countFeaturesWithTag(tag: Tag): usize {
        const target = tag.toU32();
        let matched: usize = 0;
        let i: usize = 0;
        while (i < @as(usize, _.count)) {
            const rec = _.getRecord(i) catch break;
            if (rec.featureTag.toU32() == target) {
                matched += 1;
            }
            i += 1;
        }
        return matched;
    }
}

/// Parameters for the optical `'size'` feature.
pub struct SizeParams {
    /// Design size in decipoints (tenths of a typographical point).
    pub designSize: u16;
    /// Subfamily identifier shared across optical size variants (0 if none).
    pub subfamilyIdentifier: u16;
    /// Name ID in the `name` table describing the subfamily.
    pub subfamilyNameId: NameId;
    /// Smallest size of the optical range in decipoints (exclusive).
    pub rangeStart: u16;
    /// Largest size of the optical range in decipoints (inclusive).
    pub rangeEnd: u16;

    pub const BYTE_LEN: usize = 10;

    pub static fn read(data: FontData): SizeParams! {
        const designSize = try data.readU16(0);
        const subfamilyId = try data.readU16(2);
        const subfamilyNameId = try data.readNameId(4);
        const rangeStart = try data.readU16(6);
        const rangeEnd = try data.readU16(8);
        return SizeParams {
            designSize: designSize,
            subfamilyIdentifier: subfamilyId,
            subfamilyNameId: subfamilyNameId,
            rangeStart: rangeStart,
            rangeEnd: rangeEnd,
        };
    }

    /// Design size converted to points (`f32`).
    pub fn designSizePoints(): f32 {
        return @as(f32, @floatFromInt(_.designSize)) / 10.0;
    }

    /// Range start converted to points (`f32`).
    pub fn rangeStartPoints(): f32 {
        return @as(f32, @floatFromInt(_.rangeStart)) / 10.0;
    }

    /// Range end converted to points (`f32`).
    pub fn rangeEndPoints(): f32 {
        return @as(f32, @floatFromInt(_.rangeEnd)) / 10.0;
    }
}

/// Parameters for Stylistic Set (`ss01`..`ss20`) features.
pub struct StylisticSetParams {
    /// Format version (must be 0).
    pub version: u16;
    /// Name ID in the `name` table for the UI label of this stylistic set.
    pub uiNameId: NameId;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): StylisticSetParams! {
        const version = try data.readU16(0);
        const uiNameId = try data.readNameId(2);
        return StylisticSetParams {
            version: version,
            uiNameId: uiNameId,
        };
    }
}

/// Parameters for Character Variant (`cv01`..`cv99`) features.
pub struct CharacterVariantParams {
    pub data: FontData;
    /// Format number (set to 0).
    pub format: u16;
    /// Name ID for UI label text (0 if none).
    pub featUiLabelNameId: NameId;
    /// Name ID for tooltip text (0 if none).
    pub featUiTooltipTextNameId: NameId;
    /// Name ID for sample text (0 if none).
    pub sampleTextNameId: NameId;
    /// Number of named parameters.
    pub numNamedParameters: u16;
    /// First Name ID for parameter UI names (0 if none).
    pub firstParamUiNameId: NameId;
    /// Number of Unicode scalar values listed in `character`.
    pub charCount: u16;

    pub static fn read(data: FontData): CharacterVariantParams! {
        const format = try data.readU16(0);
        const labelId = try data.readNameId(2);
        const tooltipId = try data.readNameId(4);
        const sampleId = try data.readNameId(6);
        const numNamed = try data.readU16(8);
        const firstParam = try data.readNameId(10);
        const charCount = try data.readU16(12);
        const needed = 14 + @as(usize, charCount) * 3;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return CharacterVariantParams {
            data: data,
            format: format,
            featUiLabelNameId: labelId,
            featUiTooltipTextNameId: tooltipId,
            sampleTextNameId: sampleId,
            numNamedParameters: numNamed,
            firstParamUiNameId: firstParam,
            charCount: charCount,
        };
    }

    /// Read the `index`-th 24-bit Unicode scalar value.
    pub fn character(index: usize): u32? {
        if (index >= @as(usize, _.charCount)) {
            return null;
        }
        const u24Val = _.data.readUint24(14 + index * 3) catch return null;
        return u24Val.toU32();
    }

    /// Return the `NameId` for the `paramIndex`-th named parameter, if in bounds.
    pub fn paramUiNameId(paramIndex: u16): NameId? {
        if (paramIndex >= _.numNamedParameters || _.firstParamUiNameId.toU16() == 0) {
            return null;
        }
        return _.firstParamUiNameId.checkedAdd(paramIndex);
    }
}

/// Returns `true` if `tag` is a Stylistic Set tag (`ss01`..`ss20`).
pub fn isStylisticSetTag(tag: Tag): bool {
    const b = tag.raw;
    if (b[0] != 's' || b[1] != 's') return false;
    if (b[2] == '0' && b[3] >= '1' && b[3] <= '9') return true;
    if (b[2] == '1' && b[3] >= '0' && b[3] <= '9') return true;
    if (b[2] == '2' && b[3] == '0') return true;
    return false;
}

/// Returns `true` if `tag` is a Character Variant tag (`cv01`..`cv99`).
pub fn isCharacterVariantTag(tag: Tag): bool {
    const b = tag.raw;
    if (b[0] != 'c' || b[1] != 'v') return false;
    if (b[2] < '0' || b[2] > '9' || b[3] < '0' || b[3] > '9') return false;
    if (b[2] == '0' && b[3] == '0') return false;
    return true;
}

/// Parsed `FeatureParams` subtable discriminated by `FeatureParamsKind`.
pub struct FeatureParams {
    pub kind: FeatureParamsKind;
    pub size: SizeParams?;
    pub stylisticSet: StylisticSetParams?;
    pub characterVariant: CharacterVariantParams?;

    pub static fn readForTag(data: FontData, tag: Tag): FeatureParams! {
        if (tag.toU32() == FEATURE_SIZE.toU32()) {
            const sp = try SizeParams.read(data);
            return FeatureParams {
                kind: FeatureParamsKind.Size,
                size: sp,
                stylisticSet: null,
                characterVariant: null,
            };
        }
        if (isStylisticSetTag(tag)) {
            const ss = try StylisticSetParams.read(data);
            return FeatureParams {
                kind: FeatureParamsKind.StylisticSet,
                size: null,
                stylisticSet: ss,
                characterVariant: null,
            };
        }
        if (isCharacterVariantTag(tag)) {
            const cv = try CharacterVariantParams.read(data);
            return FeatureParams {
                kind: FeatureParamsKind.CharacterVariant,
                size: null,
                stylisticSet: null,
                characterVariant: cv,
            };
        }
        return FeatureParams {
            kind: FeatureParamsKind.None,
            size: null,
            stylisticSet: null,
            characterVariant: null,
        };
    }

    pub fn asSize(): SizeParams? {
        return _.size;
    }

    pub fn asStylisticSet(): StylisticSetParams? {
        return _.stylisticSet;
    }

    pub fn asCharacterVariant(): CharacterVariantParams? {
        return _.characterVariant;
    }
}

/// OpenType `Feature` table listing lookup indices in the parent `LookupList`.
pub struct Feature {
    pub data: FontData;
    pub featureParamsOffset: Offset16;
    pub lookupIndexCount: u16;

    pub static fn read(data: FontData): Feature! {
        const paramsOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Feature {
            data: data,
            featureParamsOffset: paramsOff,
            lookupIndexCount: count,
        };
    }

    pub fn hasFeatureParams(): bool {
        return !_.featureParamsOffset.isNull();
    }

    /// Resolve raw `FeatureParams` subtable bytes, or `null` if offset is 0.
    pub fn featureParamsData(): FontData?! {
        return _.data.resolveNullableOffset16(_.featureParamsOffset);
    }

    /// Parse `FeatureParams` according to the owning `FeatureRecord`'s `tag`.
    pub fn featureParams(tag: Tag): FeatureParams?! {
        if (sub := try _.featureParamsData()) {
            return try FeatureParams.readForTag(sub, tag);
        }
        return null;
    }

    pub fn lookupCount(): u16 {
        return _.lookupIndexCount;
    }

    pub fn len(): usize {
        return @as(usize, _.lookupIndexCount);
    }

    /// Zero-copy array of lookup indices into the parent `LookupList`.
    pub fn lookupListIndices(): U16Array! {
        return U16Array.new(_.data, 4, @as(usize, _.lookupIndexCount));
    }

    /// Get the lookup index at `index`.
    pub fn getLookupIndex(index: usize): u16? {
        if (index >= @as(usize, _.lookupIndexCount)) {
            return null;
        }
        return _.data.readU16(4 + index * 2) catch return null;
    }
}

// ============================================================================
// LookupList & LookupHeader
// ============================================================================

/// Header of an OpenType GSUB/GPOS `Lookup` table.
pub struct LookupHeader {
    pub data: FontData;
    pub lookupType: u16;
    pub lookupFlag: LookupFlag;
    pub subtableCount: u16;
    pub markFilteringSet: u16?;

    pub static fn read(data: FontData): LookupHeader! {
        const lookupType = try data.readU16(0);
        const flagBits = try data.readU16(2);
        const flag = LookupFlag.fromBits(flagBits);
        const subtableCount = try data.readU16(4);
        const subtableArrayEnd = 6 + @as(usize, subtableCount) * 2;
        if (subtableArrayEnd > data.len()) {
            return ReadError.OutOfBounds;
        }
        let markSet: u16? = null;
        if (flag.useMarkFilteringSet()) {
            markSet = try data.readU16(subtableArrayEnd);
        }
        return LookupHeader {
            data: data,
            lookupType: lookupType,
            lookupFlag: flag,
            subtableCount: subtableCount,
            markFilteringSet: markSet,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.subtableCount);
    }

    pub fn isEmpty(): bool {
        return _.subtableCount == 0;
    }

    pub fn hasMarkFilteringSet(): bool {
        return _.lookupFlag.useMarkFilteringSet();
    }

    /// Zero-copy array of `Offset16` subtable offsets relative to this `LookupHeader`.
    pub fn subtableOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 6, @as(usize, _.subtableCount));
    }

    /// Resolve the raw `FontData` for subtable `index`.
    pub fn subtableData(index: usize): FontData! {
        const offsets = try _.subtableOffsets();
        return offsets.resolve(index);
    }
}

/// OpenType `LookupList` table indexing all lookups in GSUB or GPOS.
pub struct LookupList {
    pub data: FontData;
    pub count: u16;

    pub static fn read(data: FontData): LookupList! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return LookupList {
            data: data,
            count: count,
        };
    }

    pub fn lookupCount(): u16 {
        return _.count;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Zero-copy array of `Offset16` offsets to individual `Lookup` tables.
    pub fn lookupOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 2, @as(usize, _.count));
    }

    /// Resolve the raw `FontData` for lookup `index`.
    pub fn getLookupData(index: usize): FontData! {
        const offsets = try _.lookupOffsets();
        return offsets.resolve(index);
    }

    /// Resolve and parse the `LookupHeader` at `index`.
    pub fn getLookup(index: usize): LookupHeader! {
        const sub = try _.getLookupData(index);
        return LookupHeader.read(sub);
    }
}

// ============================================================================
// CoverageTable (Format 1 & Format 2) and RangeRecord
// ============================================================================

/// Inclusive glyph range record in `CoverageFormat2`.
pub struct RangeRecord {
    pub startGlyphId: GlyphId16;
    pub endGlyphId: GlyphId16;
    pub startCoverageIndex: u16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): RangeRecord! {
        const startGid = try data.readGlyphId16(offset);
        const endGid = try data.readGlyphId16(offset + 2);
        const startIdx = try data.readU16(offset + 4);
        return RangeRecord {
            startGlyphId: startGid,
            endGlyphId: endGid,
            startCoverageIndex: startIdx,
        };
    }

    /// Returns `true` if `gid` falls within `[startGlyphId, endGlyphId]`.
    pub fn contains(gid: GlyphId16): bool {
        return gid.raw >= _.startGlyphId.raw && gid.raw <= _.endGlyphId.raw;
    }

    /// Compute the coverage index for `gid` if contained in this range.
    pub fn coverageIndexFor(gid: GlyphId16): u16? {
        if (!_.contains(gid)) {
            return null;
        }
        const delta = gid.raw - _.startGlyphId.raw;
        const idx = @as(u32, _.startCoverageIndex) + @as(u32, delta);
        if (idx > 0xFFFF) {
            return null;
        }
        return @as(u16, @truncate(idx));
    }

    /// Number of glyphs covered by this range (0 if `endGlyphId < startGlyphId`).
    pub fn glyphCount(): u32 {
        if (_.endGlyphId.raw < _.startGlyphId.raw) {
            return 0;
        }
        return @as(u32, _.endGlyphId.raw - _.startGlyphId.raw) + 1;
    }
}

/// `Coverage` table Format 1: sorted array of individual `GlyphId16` values.
pub struct CoverageFormat1 {
    pub data: FontData;
    pub glyphCount: u16;

    pub static fn read(data: FontData): CoverageFormat1! {
        const format = try data.readU16(0);
        if (format != 1) {
            return ReadError.InvalidFormat;
        }
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return CoverageFormat1 {
            data: data,
            glyphCount: count,
        };
    }

    pub fn glyphArray(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 4, @as(usize, _.glyphCount));
    }

    pub fn glyphAt(index: usize): GlyphId16? {
        if (index >= @as(usize, _.glyphCount)) {
            return null;
        }
        return _.data.readGlyphId16(4 + index * 2) catch return null;
    }

    /// Binary search for `gid`, returning its coverage index if present.
    pub fn get(gid: GlyphId16): u16? {
        const arr = _.glyphArray() catch return null;
        if (idx := arr.binarySearch(gid)) {
            if (idx <= 0xFFFF) {
                return @as(u16, @truncate(idx));
            }
        }
        return null;
    }

    pub fn population(): usize {
        return @as(usize, _.glyphCount);
    }
}

/// `Coverage` table Format 2: sorted array of contiguous `RangeRecord` entries.
pub struct CoverageFormat2 {
    pub data: FontData;
    pub rangeCount: u16;

    pub static fn read(data: FontData): CoverageFormat2! {
        const format = try data.readU16(0);
        if (format != 2) {
            return ReadError.InvalidFormat;
        }
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * RangeRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return CoverageFormat2 {
            data: data,
            rangeCount: count,
        };
    }

    pub fn getRange(index: usize): RangeRecord? {
        if (index >= @as(usize, _.rangeCount)) {
            return null;
        }
        return RangeRecord.read(_.data, 4 + index * RangeRecord.BYTE_LEN) catch return null;
    }

    /// Binary search ranges for `gid`, returning its coverage index if present.
    pub fn get(gid: GlyphId16): u16? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.rangeCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.getRange(mid) orelse return null;
            if (gid.raw < rec.startGlyphId.raw) {
                hi = mid;
            } else if (gid.raw > rec.endGlyphId.raw) {
                lo = mid + 1;
            } else {
                return rec.coverageIndexFor(gid);
            }
        }
        return null;
    }

    /// Total number of glyphs covered across all ranges.
    pub fn population(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < @as(usize, _.rangeCount)) {
            if (rec := _.getRange(i)) {
                total += @as(usize, rec.glyphCount());
            }
            i += 1;
        }
        return total;
    }
}

/// OpenType `CoverageTable` (Format 1 or Format 2) mapping `GlyphId16` to coverage index.
pub struct CoverageTable {
    pub data: FontData;
    pub format: CoverageFormat;
    pub count: u16;

    pub static fn read(data: FontData): CoverageTable! {
        const fmt = try data.readU16(0);
        const count = try data.readU16(2);
        if (fmt == 1) {
            const needed = 4 + @as(usize, count) * 2;
            if (needed > data.len()) {
                return ReadError.OutOfBounds;
            }
            return CoverageTable {
                data: data,
                format: CoverageFormat.Format1,
                count: count,
            };
        } else if (fmt == 2) {
            const needed = 4 + @as(usize, count) * RangeRecord.BYTE_LEN;
            if (needed > data.len()) {
                return ReadError.OutOfBounds;
            }
            return CoverageTable {
                data: data,
                format: CoverageFormat.Format2,
                count: count,
            };
        }
        return ReadError.InvalidFormat;
    }

    /// Look up the coverage index of `gid` using O(log n) binary search.
    pub fn get(gid: GlyphId16): u16? {
        switch (_.format) {
            CoverageFormat.Format1 => {
                const f1 = CoverageFormat1 { data: _.data, glyphCount: _.count };
                return f1.get(gid);
            },
            CoverageFormat.Format2 => {
                const f2 = CoverageFormat2 { data: _.data, rangeCount: _.count };
                return f2.get(gid);
            },
        }
    }

    /// Convenience lookup taking a raw `u16` glyph ID.
    pub fn getU16(gid: u16): u16? {
        return _.get(GlyphId16.new(gid));
    }

    /// Returns `true` if `gid` is present in this coverage table.
    pub fn contains(gid: GlyphId16): bool {
        if (idx := _.get(gid)) {
            * = idx;
            return true;
        }
        return false;
    }

    /// Total number of glyphs covered by this table.
    pub fn population(): usize {
        switch (_.format) {
            CoverageFormat.Format1 => return @as(usize, _.count),
            CoverageFormat.Format2 => {
                const f2 = CoverageFormat2 { data: _.data, rangeCount: _.count };
                return f2.population();
            },
        }
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn asFormat1(): CoverageFormat1? {
        if (_.format == CoverageFormat.Format1) {
            return CoverageFormat1 { data: _.data, glyphCount: _.count };
        }
        return null;
    }

    pub fn asFormat2(): CoverageFormat2? {
        if (_.format == CoverageFormat.Format2) {
            return CoverageFormat2 { data: _.data, rangeCount: _.count };
        }
        return null;
    }

    /// First (lowest) glyph ID in this coverage table, or `null` if empty.
    pub fn firstGlyph(): GlyphId16? {
        if (_.count == 0) return null;
        switch (_.format) {
            CoverageFormat.Format1 => {
                const f1 = CoverageFormat1 { data: _.data, glyphCount: _.count };
                return f1.glyphAt(0);
            },
            CoverageFormat.Format2 => {
                const f2 = CoverageFormat2 { data: _.data, rangeCount: _.count };
                if (rec := f2.getRange(0)) {
                    return rec.startGlyphId;
                }
                return null;
            },
        }
    }

    /// Last (highest) glyph ID in this coverage table, or `null` if empty.
    pub fn lastGlyph(): GlyphId16? {
        if (_.count == 0) return null;
        const lastIdx = @as(usize, _.count) - 1;
        switch (_.format) {
            CoverageFormat.Format1 => {
                const f1 = CoverageFormat1 { data: _.data, glyphCount: _.count };
                return f1.glyphAt(lastIdx);
            },
            CoverageFormat.Format2 => {
                const f2 = CoverageFormat2 { data: _.data, rangeCount: _.count };
                if (rec := f2.getRange(lastIdx)) {
                    return rec.endGlyphId;
                }
                return null;
            },
        }
    }
}

// ============================================================================
// ClassDef (Format 1 & Format 2) and ClassRangeRecord
// ============================================================================

/// Inclusive glyph range record in `ClassDefFormat2`.
pub struct ClassRangeRecord {
    pub startGlyphId: GlyphId16;
    pub endGlyphId: GlyphId16;
    pub classValue: u16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): ClassRangeRecord! {
        const startGid = try data.readGlyphId16(offset);
        const endGid = try data.readGlyphId16(offset + 2);
        const cls = try data.readU16(offset + 4);
        return ClassRangeRecord {
            startGlyphId: startGid,
            endGlyphId: endGid,
            classValue: cls,
        };
    }

    pub fn contains(gid: GlyphId16): bool {
        return gid.raw >= _.startGlyphId.raw && gid.raw <= _.endGlyphId.raw;
    }

    pub fn glyphCount(): u32 {
        if (_.endGlyphId.raw < _.startGlyphId.raw) {
            return 0;
        }
        return @as(u32, _.endGlyphId.raw - _.startGlyphId.raw) + 1;
    }
}

/// `ClassDef` Format 1: dense array of class values starting at `startGlyphId`.
pub struct ClassDefFormat1 {
    pub data: FontData;
    pub startGlyphId: GlyphId16;
    pub glyphCount: u16;

    pub static fn read(data: FontData): ClassDefFormat1! {
        const fmt = try data.readU16(0);
        if (fmt != 1) {
            return ReadError.InvalidFormat;
        }
        const startGid = try data.readGlyphId16(2);
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ClassDefFormat1 {
            data: data,
            startGlyphId: startGid,
            glyphCount: count,
        };
    }

    pub fn classValueArray(): U16Array! {
        return U16Array.new(_.data, 6, @as(usize, _.glyphCount));
    }

    /// Return the class value for `gid` (0 if outside the covered glyph range).
    pub fn get(gid: GlyphId16): u16 {
        if (gid.raw < _.startGlyphId.raw) {
            return 0;
        }
        const idx = @as(usize, gid.raw - _.startGlyphId.raw);
        if (idx >= @as(usize, _.glyphCount)) {
            return 0;
        }
        return _.data.readU16(6 + idx * 2) catch return 0;
    }

    /// Highest class value present in this table.
    pub fn maxClass(): u16 {
        let maxVal: u16 = 0;
        let i: usize = 0;
        while (i < @as(usize, _.glyphCount)) {
            const v = _.data.readU16(6 + i * 2) catch break;
            if (v > maxVal) {
                maxVal = v;
            }
            i += 1;
        }
        return maxVal;
    }
}

/// `ClassDef` Format 2: sorted array of `ClassRangeRecord` ranges.
pub struct ClassDefFormat2 {
    pub data: FontData;
    pub classRangeCount: u16;

    pub static fn read(data: FontData): ClassDefFormat2! {
        const fmt = try data.readU16(0);
        if (fmt != 2) {
            return ReadError.InvalidFormat;
        }
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * ClassRangeRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ClassDefFormat2 {
            data: data,
            classRangeCount: count,
        };
    }

    pub fn getRange(index: usize): ClassRangeRecord? {
        if (index >= @as(usize, _.classRangeCount)) {
            return null;
        }
        return ClassRangeRecord.read(_.data, 4 + index * ClassRangeRecord.BYTE_LEN) catch return null;
    }

    /// Binary search for `gid`'s class value (returns 0 if unassigned).
    pub fn get(gid: GlyphId16): u16 {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.classRangeCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.getRange(mid) orelse return 0;
            if (gid.raw < rec.startGlyphId.raw) {
                hi = mid;
            } else if (gid.raw > rec.endGlyphId.raw) {
                lo = mid + 1;
            } else {
                return rec.classValue;
            }
        }
        return 0;
    }

    /// Highest class value across all ranges.
    pub fn maxClass(): u16 {
        let maxVal: u16 = 0;
        let i: usize = 0;
        while (i < @as(usize, _.classRangeCount)) {
            if (rec := _.getRange(i)) {
                if (rec.classValue > maxVal) {
                    maxVal = rec.classValue;
                }
            }
            i += 1;
        }
        return maxVal;
    }
}

/// OpenType `ClassDef` table (Format 1 or Format 2) assigning a `u16` class to each glyph.
pub struct ClassDef {
    pub data: FontData;
    pub format: ClassDefFormat;

    pub static fn read(data: FontData): ClassDef! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ClassDefFormat1.read(data);
            return ClassDef {
                data: data,
                format: ClassDefFormat.Format1,
            };
        } else if (fmt == 2) {
            * = try ClassDefFormat2.read(data);
            return ClassDef {
                data: data,
                format: ClassDefFormat.Format2,
            };
        }
        return ReadError.InvalidFormat;
    }

    /// Return the class ID for `gid` (0 is the default class for unlisted glyphs).
    pub fn get(gid: GlyphId16): u16 {
        switch (_.format) {
            ClassDefFormat.Format1 => {
                const f1 = ClassDefFormat1.read(_.data) catch return 0;
                return f1.get(gid);
            },
            ClassDefFormat.Format2 => {
                const f2 = ClassDefFormat2.read(_.data) catch return 0;
                return f2.get(gid);
            },
        }
    }

    /// Convenience lookup taking a raw `u16` glyph ID.
    pub fn getU16(gid: u16): u16 {
        return _.get(GlyphId16.new(gid));
    }

    pub fn asFormat1(): ClassDefFormat1? {
        if (_.format == ClassDefFormat.Format1) {
            return ClassDefFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): ClassDefFormat2? {
        if (_.format == ClassDefFormat.Format2) {
            return ClassDefFormat2.read(_.data) catch return null;
        }
        return null;
    }

    /// Highest class value defined in this `ClassDef`.
    pub fn maxClass(): u16 {
        switch (_.format) {
            ClassDefFormat.Format1 => {
                const f1 = ClassDefFormat1.read(_.data) catch return 0;
                return f1.maxClass();
            },
            ClassDefFormat.Format2 => {
                const f2 = ClassDefFormat2.read(_.data) catch return 0;
                return f2.maxClass();
            },
        }
    }
}

// ============================================================================
// DeviceTable, VariationIndex, DeviceOrVariationIndex
// ============================================================================

/// OpenType `DeviceTable` storing pixel-size-specific signed delta adjustments.
pub struct DeviceTable {
    pub data: FontData;
    pub startSize: u16;
    pub endSize: u16;
    pub deltaFormat: DeltaFormat;
    pub wordCount: usize;

    pub static fn read(data: FontData): DeviceTable! {
        const startSize = try data.readU16(0);
        const endSize = try data.readU16(2);
        const rawFmt = try data.readU16(4);
        let fmt: DeltaFormat = DeltaFormat.Local2BitDeltas;
        let bitsPerValue: usize = 2;
        if (rawFmt == 1) {
            fmt = DeltaFormat.Local2BitDeltas;
            bitsPerValue = 2;
        } else if (rawFmt == 2) {
            fmt = DeltaFormat.Local4BitDeltas;
            bitsPerValue = 4;
        } else if (rawFmt == 3) {
            fmt = DeltaFormat.Local8BitDeltas;
            bitsPerValue = 8;
        } else {
            return ReadError.InvalidFormat;
        }
        let wordCount: usize = 0;
        if (endSize >= startSize) {
            const numValues = @as(usize, endSize - startSize) + 1;
            const totalBits = numValues * bitsPerValue;
            wordCount = (totalBits + 15) / 16;
        }
        const needed = 6 + wordCount * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return DeviceTable {
            data: data,
            startSize: startSize,
            endSize: endSize,
            deltaFormat: fmt,
            wordCount: wordCount,
        };
    }

    pub fn deltaValues(): U16Array! {
        return U16Array.new(_.data, 6, _.wordCount);
    }

    /// Decode the signed pixel delta at `ppemSize` (returns 0 if out of `[startSize, endSize]`).
    pub fn deltaAt(ppemSize: u16): i8 {
        if (ppemSize < _.startSize || ppemSize > _.endSize) {
            return 0;
        }
        const idx = @as(usize, ppemSize - _.startSize);
        switch (_.deltaFormat) {
            DeltaFormat.Local2BitDeltas => {
                const wordIdx = idx / 8;
                const bitShift: u4 = @as(u4, @truncate(14 - (idx % 8) * 2));
                const word = _.data.readU16(6 + wordIdx * 2) catch return 0;
                const raw = @as(u8, @truncate((word >> bitShift) & 0x3));
                if (raw >= 2) {
                    return @as(i8, @intCast(@as(i16, raw) - 4));
                }
                return @as(i8, @intCast(raw));
            },
            DeltaFormat.Local4BitDeltas => {
                const wordIdx = idx / 4;
                const bitShift: u4 = @as(u4, @truncate(12 - (idx % 4) * 4));
                const word = _.data.readU16(6 + wordIdx * 2) catch return 0;
                const raw = @as(u8, @truncate((word >> bitShift) & 0xF));
                if (raw >= 8) {
                    return @as(i8, @intCast(@as(i16, raw) - 16));
                }
                return @as(i8, @intCast(raw));
            },
            DeltaFormat.Local8BitDeltas => {
                const wordIdx = idx / 2;
                const bitShift: u4 = @as(u4, @truncate(8 - (idx % 2) * 8));
                const word = _.data.readU16(6 + wordIdx * 2) catch return 0;
                const raw = @as(u8, @truncate((word >> bitShift) & 0xFF));
                return @as(i8, @bitCast(raw));
            },
            DeltaFormat.VariationIndex => return 0,
        }
    }
}

/// OpenType `VariationIndex` table (deltaFormat == 0x8000) referencing an `ItemVariationStore` entry.
pub struct VariationIndex {
    pub deltaSetOuterIndex: u16;
    pub deltaSetInnerIndex: u16;
    pub deltaFormat: u16;

    pub const FORMAT_DISCRIMINANT: u16 = 0x8000;
    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): VariationIndex! {
        const outer = try data.readU16(0);
        const inner = try data.readU16(2);
        const fmt = try data.readU16(4);
        if (fmt != VariationIndex.FORMAT_DISCRIMINANT) {
            return ReadError.InvalidFormat;
        }
        return VariationIndex {
            deltaSetOuterIndex: outer,
            deltaSetInnerIndex: inner,
            deltaFormat: fmt,
        };
    }

    pub fn outerIndex(): u16 {
        return _.deltaSetOuterIndex;
    }

    pub fn innerIndex(): u16 {
        return _.deltaSetInnerIndex;
    }

    /// Pack `(outer, inner)` into a single 32-bit `DeltaSetIndex` key.
    pub fn toPackedU32(): u32 {
        return (@as(u32, _.deltaSetOuterIndex) << 16) | @as(u32, _.deltaSetInnerIndex);
    }
}

/// Discriminated wrapper for either a `DeviceTable` or a `VariationIndex`.
pub struct DeviceOrVariationIndex {
    pub data: FontData;
    pub isVariation: bool;
    pub device: DeviceTable?;
    pub variation: VariationIndex?;

    pub static fn read(data: FontData): DeviceOrVariationIndex! {
        const rawFmt = try data.readU16(4);
        if (rawFmt == VariationIndex.FORMAT_DISCRIMINANT) {
            const vi = try VariationIndex.read(data);
            return DeviceOrVariationIndex {
                data: data,
                isVariation: true,
                device: null,
                variation: vi,
            };
        }
        const dev = try DeviceTable.read(data);
        return DeviceOrVariationIndex {
            data: data,
            isVariation: false,
            device: dev,
            variation: null,
        };
    }

    pub fn asDevice(): DeviceTable? {
        return _.device;
    }

    pub fn asVariationIndex(): VariationIndex? {
        return _.variation;
    }

    /// Return the pixel delta at `ppemSize` if this is a `DeviceTable`, else 0.
    pub fn deltaAt(ppemSize: u16): i8 {
        if (dev := _.device) {
            return dev.deltaAt(ppemSize);
        }
        return 0;
    }
}

// ============================================================================
// SequenceLookupRecord & Contextual / Chained Contextual Lookup Tables
// ============================================================================

/// Specifies a nested lookup to apply at `sequenceIndex` within a matched input glyph sequence.
pub struct SequenceLookupRecord {
    /// Zero-based index into the input glyph sequence.
    pub sequenceIndex: u16;
    /// Index into the parent GSUB or GPOS `LookupList`.
    pub lookupListIndex: u16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): SequenceLookupRecord! {
        const seqIdx = try data.readU16(offset);
        const lookupIdx = try data.readU16(offset + 2);
        return SequenceLookupRecord {
            sequenceIndex: seqIdx,
            lookupListIndex: lookupIdx,
        };
    }
}

/// Zero-copy array view over `SequenceLookupRecord` entries.
pub struct SequenceLookupRecordArray {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): SequenceLookupRecordArray! {
        const sub = try data.readSubData(offset, count * SequenceLookupRecord.BYTE_LEN);
        return SequenceLookupRecordArray {
            data: sub,
            count: count,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): SequenceLookupRecord? {
        if (index >= _.count) return null;
        return SequenceLookupRecord.read(_.data, index * SequenceLookupRecord.BYTE_LEN) catch return null;
    }
}

// ============================================================================
// Condition (Format 1..5), ConditionSet, FeatureVariations
// ============================================================================

/// `Condition` Format 1: font variation axis range check.
pub struct ConditionFormat1 {
    pub axisIndex: u16;
    pub filterRangeMinValue: F2Dot14;
    pub filterRangeMaxValue: F2Dot14;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): ConditionFormat1! {
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        const axisIndex = try data.readU16(2);
        const minVal = try data.readF2Dot14(4);
        const maxVal = try data.readF2Dot14(6);
        return ConditionFormat1 {
            axisIndex: axisIndex,
            filterRangeMinValue: minVal,
            filterRangeMaxValue: maxVal,
        };
    }

    /// Evaluate whether the normalized coordinate at `axisIndex` falls in `[min, max]`.
    pub fn evaluate(coords: []const F2Dot14): bool {
        const idx = @as(usize, _.axisIndex);
        let coord: i16 = 0;
        if (idx < coords.len) {
            coord = coords[idx].toBits();
        }
        return coord >= _.filterRangeMinValue.toBits() && coord <= _.filterRangeMaxValue.toBits();
    }
}

/// `Condition` Format 2: variation store delta threshold check (`varIdx`).
pub struct ConditionFormat2 {
    pub varIdx: u32;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): ConditionFormat2! {
        const fmt = try data.readU16(0);
        if (fmt != 2) return ReadError.InvalidFormat;
        const varIdx = try data.readU32(2);
        return ConditionFormat2 { varIdx: varIdx };
    }

    pub fn deltaSetOuterIndex(): u16 {
        return @as(u16, @truncate(_.varIdx >> 16));
    }

    pub fn deltaSetInnerIndex(): u16 {
        return @as(u16, @truncate(_.varIdx & 0xFFFF));
    }
}

/// `Condition` Format 3: logical AND of child conditions (OpenType 1.9.1).
pub struct ConditionFormat3 {
    pub data: FontData;
    pub conditionCount: u8;

    pub static fn read(data: FontData): ConditionFormat3! {
        const fmt = try data.readU16(0);
        if (fmt != 3) return ReadError.InvalidFormat;
        const count = try data.readU8(2);
        const needed = 3 + @as(usize, count) * 3;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return ConditionFormat3 {
            data: data,
            conditionCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.conditionCount);
    }

    /// Resolve child condition at `index` (24-bit offset relative to this table).
    pub fn getCondition(index: usize): Condition! {
        if (index >= @as(usize, _.conditionCount)) {
            return ReadError.OutOfBounds;
        }
        const off = try _.data.readOffset24(3 + index * 3);
        const sub = try _.data.resolveOffset24(off);
        return Condition.read(sub);
    }
}

/// `Condition` Format 4: logical OR of child conditions (OpenType 1.9.1).
pub struct ConditionFormat4 {
    pub data: FontData;
    pub conditionCount: u8;

    pub static fn read(data: FontData): ConditionFormat4! {
        const fmt = try data.readU16(0);
        if (fmt != 4) return ReadError.InvalidFormat;
        const count = try data.readU8(2);
        const needed = 3 + @as(usize, count) * 3;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return ConditionFormat4 {
            data: data,
            conditionCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.conditionCount);
    }

    /// Resolve child condition at `index` (24-bit offset relative to this table).
    pub fn getCondition(index: usize): Condition! {
        if (index >= @as(usize, _.conditionCount)) {
            return ReadError.OutOfBounds;
        }
        const off = try _.data.readOffset24(3 + index * 3);
        const sub = try _.data.resolveOffset24(off);
        return Condition.read(sub);
    }
}

/// `Condition` Format 5: logical NOT of a single child condition (OpenType 1.9.1).
pub struct ConditionFormat5 {
    pub data: FontData;
    pub conditionOffset: u32;

    pub static fn read(data: FontData): ConditionFormat5! {
        const fmt = try data.readU16(0);
        if (fmt != 5) return ReadError.InvalidFormat;
        const off = try data.readOffset24(2);
        if (off.isNull()) return ReadError.NullOffset;
        if (off.toU32() > data.len()) return ReadError.OutOfBounds;
        return ConditionFormat5 {
            data: data,
            conditionOffset: off.toU32(),
        };
    }

    pub fn childCondition(): Condition! {
        const sub = try _.data.splitOffChecked(@as(usize, _.conditionOffset));
        return Condition.read(sub);
    }
}

/// Unified `Condition` table supporting OpenType Formats 1 through 5.
pub struct Condition {
    pub data: FontData;
    pub format: ConditionFormat;

    pub static fn read(data: FontData): Condition! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ConditionFormat1.read(data);
            return Condition { data: data, format: ConditionFormat.Format1 };
        } else if (fmt == 2) {
            * = try ConditionFormat2.read(data);
            return Condition { data: data, format: ConditionFormat.Format2 };
        } else if (fmt == 3) {
            * = try ConditionFormat3.read(data);
            return Condition { data: data, format: ConditionFormat.Format3 };
        } else if (fmt == 4) {
            * = try ConditionFormat4.read(data);
            return Condition { data: data, format: ConditionFormat.Format4 };
        } else if (fmt == 5) {
            * = try ConditionFormat5.read(data);
            return Condition { data: data, format: ConditionFormat.Format5 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): ConditionFormat1? {
        if (_.format == ConditionFormat.Format1) {
            return ConditionFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): ConditionFormat2? {
        if (_.format == ConditionFormat.Format2) {
            return ConditionFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat3(): ConditionFormat3? {
        if (_.format == ConditionFormat.Format3) {
            return ConditionFormat3.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat4(): ConditionFormat4? {
        if (_.format == ConditionFormat.Format4) {
            return ConditionFormat4.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat5(): ConditionFormat5? {
        if (_.format == ConditionFormat.Format5) {
            return ConditionFormat5.read(_.data) catch return null;
        }
        return null;
    }

    /// Evaluate this condition against normalized design-space coordinates with bounded recursion.
    pub fn evaluate(coords: []const F2Dot14): bool {
        return _.evaluateWithDepth(coords, 0);
    }

    pub fn evaluateWithDepth(coords: []const F2Dot14, depth: usize): bool {
        if (depth >= Limits.MAX_NESTING_LEVEL) {
            return false;
        }
        switch (_.format) {
            ConditionFormat.Format1 => {
                const c1 = ConditionFormat1.read(_.data) catch return false;
                return c1.evaluate(coords);
            },
            ConditionFormat.Format2 => {
                // Format 2 requires an ItemVariationStore delta evaluation; default false without store.
                return false;
            },
            ConditionFormat.Format3 => {
                const c3 = ConditionFormat3.read(_.data) catch return false;
                let i: usize = 0;
                while (i < c3.len()) {
                    const child = c3.getCondition(i) catch return false;
                    if (!child.evaluateWithDepth(coords, depth + 1)) {
                        return false;
                    }
                    i += 1;
                }
                return true;
            },
            ConditionFormat.Format4 => {
                const c4 = ConditionFormat4.read(_.data) catch return false;
                let i: usize = 0;
                while (i < c4.len()) {
                    const child = c4.getCondition(i) catch return false;
                    if (child.evaluateWithDepth(coords, depth + 1)) {
                        return true;
                    }
                    i += 1;
                }
                return false;
            },
            ConditionFormat.Format5 => {
                const c5 = ConditionFormat5.read(_.data) catch return false;
                const child = c5.childCondition() catch return false;
                return !child.evaluateWithDepth(coords, depth + 1);
            },
        }
    }
}

/// OpenType `ConditionSet` table: logical conjunction (AND) of `Condition` subtables.
pub struct ConditionSet {
    pub data: FontData;
    pub conditionCount: u16;

    pub static fn read(data: FontData): ConditionSet! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 4;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ConditionSet {
            data: data,
            conditionCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.conditionCount);
    }

    pub fn isEmpty(): bool {
        return _.conditionCount == 0;
    }

    pub fn conditionOffsets(): Offset32Array! {
        return Offset32Array.new(_.data, 2, @as(usize, _.conditionCount));
    }

    pub fn getCondition(index: usize): Condition! {
        const offsets = try _.conditionOffsets();
        const sub = try offsets.resolve(index);
        return Condition.read(sub);
    }

    /// Evaluate whether all conditions in this set are satisfied for `coords`.
    pub fn evaluate(coords: []const F2Dot14): bool {
        let i: usize = 0;
        while (i < @as(usize, _.conditionCount)) {
            const cond = _.getCondition(i) catch return false;
            if (!cond.evaluate(coords)) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Record inside `FeatureTableSubstitution` mapping a `featureIndex` to an alternate `Feature`.
pub struct FeatureTableSubstitutionRecord {
    pub featureIndex: u16;
    pub alternateFeatureOffset: Offset32;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): FeatureTableSubstitutionRecord! {
        const featureIdx = try data.readU16(offset);
        const altOff = try data.readOffset32(offset + 2);
        return FeatureTableSubstitutionRecord {
            featureIndex: featureIdx,
            alternateFeatureOffset: altOff,
        };
    }

    pub fn resolve(substitutionData: FontData): Feature! {
        const sub = try substitutionData.resolveOffset32(_.alternateFeatureOffset);
        return Feature.read(sub);
    }
}

/// OpenType `FeatureTableSubstitution` table overriding features for a variation region.
pub struct FeatureTableSubstitution {
    pub data: FontData;
    pub version: MajorMinor;
    pub substitutionCount: u16;

    pub static fn read(data: FontData): FeatureTableSubstitution! {
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) {
            return ReadError.InvalidVersion;
        }
        const count = try data.readU16(4);
        const needed = 6 + @as(usize, count) * FeatureTableSubstitutionRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return FeatureTableSubstitution {
            data: data,
            version: ver,
            substitutionCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.substitutionCount);
    }

    pub fn getRecord(index: usize): FeatureTableSubstitutionRecord! {
        if (index >= @as(usize, _.substitutionCount)) {
            return ReadError.OutOfBounds;
        }
        return FeatureTableSubstitutionRecord.read(
            _.data,
            6 + index * FeatureTableSubstitutionRecord.BYTE_LEN,
        );
    }

    pub fn getAlternateFeature(index: usize): Feature! {
        const rec = try _.getRecord(index);
        return rec.resolve(_.data);
    }

    /// Find an alternate `Feature` table for `featureIndex`, if substituted.
    pub fn findAlternateFeature(featureIndex: u16): Feature?! {
        let i: usize = 0;
        while (i < @as(usize, _.substitutionCount)) {
            const rec = try _.getRecord(i);
            if (rec.featureIndex == featureIndex) {
                return try rec.resolve(_.data);
            }
            i += 1;
        }
        return null;
    }
}

/// Record inside `FeatureVariations` pairing a `ConditionSet` with a `FeatureTableSubstitution`.
pub struct FeatureVariationRecord {
    pub conditionSetOffset: Offset32;
    pub featureTableSubstitutionOffset: Offset32;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): FeatureVariationRecord! {
        const condOff = try data.readOffset32(offset);
        const substOff = try data.readOffset32(offset + 4);
        return FeatureVariationRecord {
            conditionSetOffset: condOff,
            featureTableSubstitutionOffset: substOff,
        };
    }

    pub fn resolveConditionSet(fvData: FontData): ConditionSet?! {
        if (sub := try fvData.resolveNullableOffset32(_.conditionSetOffset)) {
            return try ConditionSet.read(sub);
        }
        return null;
    }

    pub fn resolveSubstitution(fvData: FontData): FeatureTableSubstitution?! {
        if (sub := try fvData.resolveNullableOffset32(_.featureTableSubstitutionOffset)) {
            return try FeatureTableSubstitution.read(sub);
        }
        return null;
    }
}

/// OpenType `FeatureVariations` table (GSUB/GPOS v1.1+) enabling variation-dependent features.
pub struct FeatureVariations {
    pub data: FontData;
    pub version: MajorMinor;
    pub featureVariationRecordCount: u32;

    pub static fn read(data: FontData): FeatureVariations! {
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) {
            return ReadError.InvalidVersion;
        }
        const count = try data.readU32(4);
        const needed = 8 + @as(usize, count) * FeatureVariationRecord.BYTE_LEN;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return FeatureVariations {
            data: data,
            version: ver,
            featureVariationRecordCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.featureVariationRecordCount);
    }

    pub fn isEmpty(): bool {
        return _.featureVariationRecordCount == 0;
    }

    pub fn getRecord(index: usize): FeatureVariationRecord! {
        if (index >= @as(usize, _.featureVariationRecordCount)) {
            return ReadError.OutOfBounds;
        }
        return FeatureVariationRecord.read(
            _.data,
            8 + index * FeatureVariationRecord.BYTE_LEN,
        );
    }

    pub fn getConditionSet(index: usize): ConditionSet?! {
        const rec = try _.getRecord(index);
        return rec.resolveConditionSet(_.data);
    }

    pub fn getFeatureTableSubstitution(index: usize): FeatureTableSubstitution?! {
        const rec = try _.getRecord(index);
        return rec.resolveSubstitution(_.data);
    }

    /// Find the first `FeatureTableSubstitution` whose `ConditionSet` matches `coords`.
    /// Per the OpenType spec, a null `conditionSetOffset` matches unconditionally.
    pub fn findSubstitution(coords: []const F2Dot14): FeatureTableSubstitution?! {
        let i: usize = 0;
        while (i < @as(usize, _.featureVariationRecordCount)) {
            const rec = try _.getRecord(i);
            let matched = true;
            if (condSet := try rec.resolveConditionSet(_.data)) {
                matched = condSet.evaluate(coords);
            }
            if (matched) {
                return rec.resolveSubstitution(_.data);
            }
            i += 1;
        }
        return null;
    }
}

// OpenType `GPOS` (Glyph Positioning) table reader.
//
// Ported from `read_fonts::tables::gpos` (crates.io/read-fonts@0.47.0).
// Supports GPOS versions 1.0 and 1.1 (FeatureVariations) and all 9 GPOS lookup types:
// - Shared: `ValueFormat`, `ValueRecord`, `AnchorTable` (Format 1..3),
//   `MarkArray`/`MarkRecord`, `BaseArray`/`BaseRecord`, `LigatureArray`/`LigatureAttach`/`ComponentRecord`
// - Type 1: `SinglePos` (Format 1 & 2)
// - Type 2: `PairPos` (Format 1 & 2), `PairSet`, `PairValueRecord`, `Class1Record`, `Class2Record`
// - Type 3: `CursivePos`, `EntryExitRecord`
// - Type 4: `MarkBasePos`
// - Type 5: `MarkLigPos`
// - Type 6: `MarkMarkPos`
// - Type 7: `ContextPos` (Format 1, 2, 3)
// - Type 8: `ChainedContextPos` (Format 1, 2, 3)
// - Type 9: `ExtensionPos` (Format 1)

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
    DeviceOrVariationIndex,
    FeatureVariations,
    SequenceLookupRecord,
    SequenceLookupRecordArray,
    ContextFormat,
} from "./layout_common.cp";

// ============================================================================
// GposLookupType — GPOS Lookup Type Discriminant
// ============================================================================

/// OpenType GPOS lookup type identifiers (1..=9).
pub enum GposLookupType {
    /// Lookup Type 1: Single Adjustment Positioning.
    Single,
    /// Lookup Type 2: Pair Adjustment Positioning (Kerning).
    Pair,
    /// Lookup Type 3: Cursive Attachment Positioning.
    Cursive,
    /// Lookup Type 4: Mark-to-Base Attachment Positioning.
    MarkToBase,
    /// Lookup Type 5: Mark-to-Ligature Attachment Positioning.
    MarkToLigature,
    /// Lookup Type 6: Mark-to-Mark Attachment Positioning.
    MarkToMark,
    /// Lookup Type 7: Contextual Positioning.
    Context,
    /// Lookup Type 8: Chained Contextual Positioning.
    ChainedContext,
    /// Lookup Type 9: Extension Positioning (32-bit offset wrapper).
    Extension,
}

pub fn gposLookupTypeFromU16(raw: u16): GposLookupType? {
    if (raw == 1) return GposLookupType.Single;
    if (raw == 2) return GposLookupType.Pair;
    if (raw == 3) return GposLookupType.Cursive;
    if (raw == 4) return GposLookupType.MarkToBase;
    if (raw == 5) return GposLookupType.MarkToLigature;
    if (raw == 6) return GposLookupType.MarkToMark;
    if (raw == 7) return GposLookupType.Context;
    if (raw == 8) return GposLookupType.ChainedContext;
    if (raw == 9) return GposLookupType.Extension;
    return null;
}

pub fn gposLookupTypeToU16(ty: GposLookupType): u16 {
    switch (ty) {
        GposLookupType.Single => return 1,
        GposLookupType.Pair => return 2,
        GposLookupType.Cursive => return 3,
        GposLookupType.MarkToBase => return 4,
        GposLookupType.MarkToLigature => return 5,
        GposLookupType.MarkToMark => return 6,
        GposLookupType.Context => return 7,
        GposLookupType.ChainedContext => return 8,
        GposLookupType.Extension => return 9,
    }
}

// ============================================================================
// ValueFormat & ValueRecord
// ============================================================================

/// 16-bit bitmask describing which fields are serialized in a GPOS `ValueRecord`.
pub struct ValueFormat {
    pub bits: u16;

    pub const X_PLACEMENT: u16 = 0x0001;
    pub const Y_PLACEMENT: u16 = 0x0002;
    pub const X_ADVANCE: u16 = 0x0004;
    pub const Y_ADVANCE: u16 = 0x0008;
    pub const X_PLACEMENT_DEVICE: u16 = 0x0010;
    pub const Y_PLACEMENT_DEVICE: u16 = 0x0020;
    pub const X_ADVANCE_DEVICE: u16 = 0x0040;
    pub const Y_ADVANCE_DEVICE: u16 = 0x0080;
    pub const ALL_KNOWN_MASK: u16 = 0x00FF;

    pub const EMPTY: ValueFormat = ValueFormat { bits: 0 };

    pub static fn fromBits(bits: u16): ValueFormat {
        return ValueFormat { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isEmpty(): bool {
        return (_.bits & ValueFormat.ALL_KNOWN_MASK) == 0;
    }

    pub fn hasXPlacement(): bool { return (_.bits & ValueFormat.X_PLACEMENT) != 0; }
    pub fn hasYPlacement(): bool { return (_.bits & ValueFormat.Y_PLACEMENT) != 0; }
    pub fn hasXAdvance(): bool { return (_.bits & ValueFormat.X_ADVANCE) != 0; }
    pub fn hasYAdvance(): bool { return (_.bits & ValueFormat.Y_ADVANCE) != 0; }
    pub fn hasXPlacementDevice(): bool { return (_.bits & ValueFormat.X_PLACEMENT_DEVICE) != 0; }
    pub fn hasYPlacementDevice(): bool { return (_.bits & ValueFormat.Y_PLACEMENT_DEVICE) != 0; }
    pub fn hasXAdvanceDevice(): bool { return (_.bits & ValueFormat.X_ADVANCE_DEVICE) != 0; }
    pub fn hasYAdvanceDevice(): bool { return (_.bits & ValueFormat.Y_ADVANCE_DEVICE) != 0; }

    /// Serialized byte length of a `ValueRecord` with this format (`popcount(bits & 0xFF) * 2`).
    pub fn recordByteLen(): usize {
        const masked = _.bits & ValueFormat.ALL_KNOWN_MASK;
        let count: usize = 0;
        let i: u4 = 0;
        while (i < 8) {
            if (((masked >> i) & 1) != 0) {
                count += 1;
            }
            i += 1;
        }
        return count * 2;
    }
}

/// Decoded GPOS `ValueRecord` containing optional placement, advance, and device offsets.
pub struct ValueRecord {
    pub xPlacement: i16?;
    pub yPlacement: i16?;
    pub xAdvance: i16?;
    pub yAdvance: i16?;
    pub xPlacementDeviceOffset: Offset16?;
    pub yPlacementDeviceOffset: Offset16?;
    pub xAdvanceDeviceOffset: Offset16?;
    pub yAdvanceDeviceOffset: Offset16?;

    pub const EMPTY: ValueRecord = ValueRecord {
        xPlacement: null,
        yPlacement: null,
        xAdvance: null,
        yAdvance: null,
        xPlacementDeviceOffset: null,
        yPlacementDeviceOffset: null,
        xAdvanceDeviceOffset: null,
        yAdvanceDeviceOffset: null,
    };

    /// Read a `ValueRecord` from `data` at `offset` according to `format`.
    pub static fn read(data: FontData, offset: usize, format: ValueFormat): ValueRecord! {
        let cur = try data.cursorAt(offset);
        return ValueRecord.readFromCursor(&cur, format);
    }

    /// Read a `ValueRecord` sequentially from `cur` according to `format`.
    pub static fn readFromCursor(cur: *Cursor, format: ValueFormat): ValueRecord! {
        let rec = ValueRecord.EMPTY;
        if (format.hasXPlacement()) { rec.xPlacement = try cur.readI16(); }
        if (format.hasYPlacement()) { rec.yPlacement = try cur.readI16(); }
        if (format.hasXAdvance()) { rec.xAdvance = try cur.readI16(); }
        if (format.hasYAdvance()) { rec.yAdvance = try cur.readI16(); }
        if (format.hasXPlacementDevice()) { rec.xPlacementDeviceOffset = try cur.readOffset16(); }
        if (format.hasYPlacementDevice()) { rec.yPlacementDeviceOffset = try cur.readOffset16(); }
        if (format.hasXAdvanceDevice()) { rec.xAdvanceDeviceOffset = try cur.readOffset16(); }
        if (format.hasYAdvanceDevice()) { rec.yAdvanceDeviceOffset = try cur.readOffset16(); }
        return rec;
    }

    pub fn xPlacementOrZero(): i16 { return _.xPlacement orelse 0; }
    pub fn yPlacementOrZero(): i16 { return _.yPlacement orelse 0; }
    pub fn xAdvanceOrZero(): i16 { return _.xAdvance orelse 0; }
    pub fn yAdvanceOrZero(): i16 { return _.yAdvance orelse 0; }

    pub fn resolveXPlacementDevice(baseData: FontData): DeviceOrVariationIndex?! {
        if (off := _.xPlacementDeviceOffset) {
            if (sub := try baseData.resolveNullableOffset16(off)) {
                return try DeviceOrVariationIndex.read(sub);
            }
        }
        return null;
    }

    pub fn resolveYPlacementDevice(baseData: FontData): DeviceOrVariationIndex?! {
        if (off := _.yPlacementDeviceOffset) {
            if (sub := try baseData.resolveNullableOffset16(off)) {
                return try DeviceOrVariationIndex.read(sub);
            }
        }
        return null;
    }

    pub fn resolveXAdvanceDevice(baseData: FontData): DeviceOrVariationIndex?! {
        if (off := _.xAdvanceDeviceOffset) {
            if (sub := try baseData.resolveNullableOffset16(off)) {
                return try DeviceOrVariationIndex.read(sub);
            }
        }
        return null;
    }

    pub fn resolveYAdvanceDevice(baseData: FontData): DeviceOrVariationIndex?! {
        if (off := _.yAdvanceDeviceOffset) {
            if (sub := try baseData.resolveNullableOffset16(off)) {
                return try DeviceOrVariationIndex.read(sub);
            }
        }
        return null;
    }
}

// ============================================================================
// AnchorTable (Format 1, Format 2, Format 3)
// ============================================================================

/// Format discriminant for OpenType `AnchorTable`.
pub enum AnchorFormat {
    /// Format 1: Design units `(xCoordinate, yCoordinate)`.
    Format1,
    /// Format 2: Design units plus contour `anchorPoint` index.
    Format2,
    /// Format 3: Design units plus optional X and Y `DeviceOrVariationIndex` tables.
    Format3,
}

/// `AnchorTable` Format 1.
pub struct AnchorFormat1 {
    pub xCoordinate: i16;
    pub yCoordinate: i16;

    pub static fn read(data: FontData): AnchorFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        return AnchorFormat1 {
            xCoordinate: try data.readI16(2),
            yCoordinate: try data.readI16(4),
        };
    }
}

/// `AnchorTable` Format 2.
pub struct AnchorFormat2 {
    pub xCoordinate: i16;
    pub yCoordinate: i16;
    pub anchorPoint: u16;

    pub static fn read(data: FontData): AnchorFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        return AnchorFormat2 {
            xCoordinate: try data.readI16(2),
            yCoordinate: try data.readI16(4),
            anchorPoint: try data.readU16(6),
        };
    }
}

/// `AnchorTable` Format 3.
pub struct AnchorFormat3 {
    pub data: FontData;
    pub xCoordinate: i16;
    pub yCoordinate: i16;
    pub xDeviceOffset: Offset16;
    pub yDeviceOffset: Offset16;

    pub static fn read(data: FontData): AnchorFormat3! {
        if ((try data.readU16(0)) != 3) return ReadError.InvalidFormat;
        return AnchorFormat3 {
            data: data,
            xCoordinate: try data.readI16(2),
            yCoordinate: try data.readI16(4),
            xDeviceOffset: try data.readOffset16(6),
            yDeviceOffset: try data.readOffset16(8),
        };
    }

    pub fn xDevice(): DeviceOrVariationIndex?! {
        if (sub := try _.data.resolveNullableOffset16(_.xDeviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }

    pub fn yDevice(): DeviceOrVariationIndex?! {
        if (sub := try _.data.resolveNullableOffset16(_.yDeviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }
}

/// Unified `AnchorTable` supporting Formats 1, 2, and 3.
pub struct AnchorTable {
    pub data: FontData;
    pub format: AnchorFormat;
    pub xCoordinate: i16;
    pub yCoordinate: i16;
    pub anchorPointVal: u16?;
    pub xDeviceOffset: Offset16;
    pub yDeviceOffset: Offset16;

    pub static fn read(data: FontData): AnchorTable! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            const f1 = try AnchorFormat1.read(data);
            return AnchorTable {
                data: data,
                format: AnchorFormat.Format1,
                xCoordinate: f1.xCoordinate,
                yCoordinate: f1.yCoordinate,
                anchorPointVal: null,
                xDeviceOffset: Offset16.NULL,
                yDeviceOffset: Offset16.NULL,
            };
        } else if (fmt == 2) {
            const f2 = try AnchorFormat2.read(data);
            return AnchorTable {
                data: data,
                format: AnchorFormat.Format2,
                xCoordinate: f2.xCoordinate,
                yCoordinate: f2.yCoordinate,
                anchorPointVal: f2.anchorPoint,
                xDeviceOffset: Offset16.NULL,
                yDeviceOffset: Offset16.NULL,
            };
        } else if (fmt == 3) {
            const f3 = try AnchorFormat3.read(data);
            return AnchorTable {
                data: data,
                format: AnchorFormat.Format3,
                xCoordinate: f3.xCoordinate,
                yCoordinate: f3.yCoordinate,
                anchorPointVal: null,
                xDeviceOffset: f3.xDeviceOffset,
                yDeviceOffset: f3.yDeviceOffset,
            };
        }
        return ReadError.InvalidFormat;
    }

    pub fn anchorPoint(): u16? {
        return _.anchorPointVal;
    }

    pub fn xDevice(): DeviceOrVariationIndex?! {
        if (_.format != AnchorFormat.Format3) return null;
        if (sub := try _.data.resolveNullableOffset16(_.xDeviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }

    pub fn yDevice(): DeviceOrVariationIndex?! {
        if (_.format != AnchorFormat.Format3) return null;
        if (sub := try _.data.resolveNullableOffset16(_.yDeviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }
}

// ============================================================================
// MarkArray, BaseArray, LigatureArray (Attachment Tables)
// ============================================================================

/// Entry in a `MarkArray` specifying mark class and anchor offset.
pub struct MarkRecord {
    pub markClass: u16;
    pub markAnchorOffset: Offset16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): MarkRecord! {
        return MarkRecord {
            markClass: try data.readU16(offset),
            markAnchorOffset: try data.readOffset16(offset + 2),
        };
    }

    pub fn resolveAnchor(markArrayData: FontData): AnchorTable! {
        return AnchorTable.read(try markArrayData.resolveOffset16(_.markAnchorOffset));
    }
}

/// Array of `MarkRecord`s indexed by mark coverage index.
pub struct MarkArray {
    pub data: FontData;
    pub markCount: u16;

    pub static fn read(data: FontData): MarkArray! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * MarkRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MarkArray { data: data, markCount: count };
    }

    pub fn len(): usize { return @as(usize, _.markCount); }

    pub fn getRecord(index: usize): MarkRecord! {
        if (index >= @as(usize, _.markCount)) return ReadError.OutOfBounds;
        return MarkRecord.read(_.data, 2 + index * MarkRecord.BYTE_LEN);
    }

    pub fn getAnchor(index: usize): AnchorTable! {
        const rec = try _.getRecord(index);
        return rec.resolveAnchor(_.data);
    }
}

/// Row of anchor offsets for a single base glyph (one per mark class).
pub struct BaseRecord {
    pub baseArrayData: FontData;
    pub recordOffset: usize;
    pub markClassCount: u16;

    pub fn anchorOffset(markClass: usize): Offset16! {
        if (markClass >= @as(usize, _.markClassCount)) return ReadError.OutOfBounds;
        return _.baseArrayData.readOffset16(_.recordOffset + markClass * 2);
    }

    pub fn resolveAnchor(markClass: usize): AnchorTable?! {
        const off = try _.anchorOffset(markClass);
        if (sub := try _.baseArrayData.resolveNullableOffset16(off)) {
            return try AnchorTable.read(sub);
        }
        return null;
    }
}

/// Array of `BaseRecord` rows indexed by base coverage index.
pub struct BaseArray {
    pub data: FontData;
    pub baseCount: u16;
    pub markClassCount: u16;

    pub static fn read(data: FontData, markClassCount: u16): BaseArray! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * @as(usize, markClassCount) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return BaseArray {
            data: data,
            baseCount: count,
            markClassCount: markClassCount,
        };
    }

    pub fn len(): usize { return @as(usize, _.baseCount); }

    pub fn getBaseRecord(index: usize): BaseRecord! {
        if (index >= @as(usize, _.baseCount)) return ReadError.OutOfBounds;
        const off = 2 + index * @as(usize, _.markClassCount) * 2;
        return BaseRecord {
            baseArrayData: _.data,
            recordOffset: off,
            markClassCount: _.markClassCount,
        };
    }
}

/// Row of anchor offsets for a single component within a `LigatureAttach` table.
pub struct ComponentRecord {
    pub ligAttachData: FontData;
    pub recordOffset: usize;
    pub markClassCount: u16;

    pub fn ligatureAnchorOffset(markClass: usize): Offset16! {
        if (markClass >= @as(usize, _.markClassCount)) return ReadError.OutOfBounds;
        return _.ligAttachData.readOffset16(_.recordOffset + markClass * 2);
    }

    pub fn resolveAnchor(markClass: usize): AnchorTable?! {
        const off = try _.ligatureAnchorOffset(markClass);
        if (sub := try _.ligAttachData.resolveNullableOffset16(off)) {
            return try AnchorTable.read(sub);
        }
        return null;
    }
}

/// Attachment matrix for one ligature glyph (`componentCount` rows x `markClassCount` cols).
pub struct LigatureAttach {
    pub data: FontData;
    pub componentCount: u16;
    pub markClassCount: u16;

    pub static fn read(data: FontData, markClassCount: u16): LigatureAttach! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * @as(usize, markClassCount) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return LigatureAttach {
            data: data,
            componentCount: count,
            markClassCount: markClassCount,
        };
    }

    pub fn len(): usize { return @as(usize, _.componentCount); }

    pub fn getComponentRecord(componentIndex: usize): ComponentRecord! {
        if (componentIndex >= @as(usize, _.componentCount)) return ReadError.OutOfBounds;
        const off = 2 + componentIndex * @as(usize, _.markClassCount) * 2;
        return ComponentRecord {
            ligAttachData: _.data,
            recordOffset: off,
            markClassCount: _.markClassCount,
        };
    }
}

/// Array of `LigatureAttach` tables indexed by ligature coverage index.
pub struct LigatureArray {
    pub data: FontData;
    pub ligatureCount: u16;
    pub markClassCount: u16;

    pub static fn read(data: FontData, markClassCount: u16): LigatureArray! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return LigatureArray {
            data: data,
            ligatureCount: count,
            markClassCount: markClassCount,
        };
    }

    pub fn len(): usize { return @as(usize, _.ligatureCount); }

    pub fn getLigatureAttach(index: usize): LigatureAttach! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ligatureCount));
        const sub = try offsets.resolve(index);
        return LigatureAttach.read(sub, _.markClassCount);
    }
}

// ============================================================================
// Lookup Type 1: SinglePos (Format 1 & Format 2)
// ============================================================================

pub enum SinglePosFormat {
    Format1,
    Format2,
}

/// `SinglePos` Format 1: single shared `ValueRecord` applied to all covered glyphs.
pub struct SinglePosFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub valueFormat: ValueFormat;

    pub static fn read(data: FontData): SinglePosFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const vf = ValueFormat.fromBits(try data.readU16(4));
        if (6 + vf.recordByteLen() > data.len()) return ReadError.OutOfBounds;
        return SinglePosFormat1 {
            data: data,
            coverageOffset: covOff,
            valueFormat: vf,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn valueRecord(): ValueRecord! {
        return ValueRecord.read(_.data, 6, _.valueFormat);
    }

    pub fn positionForGlyph(gid: GlyphId16): ValueRecord?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            * = covIdx;
            return try _.valueRecord();
        }
        return null;
    }
}

/// `SinglePos` Format 2: per-glyph `ValueRecord` array indexed by coverage index.
pub struct SinglePosFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub valueFormat: ValueFormat;
    pub valueCount: u16;

    pub static fn read(data: FontData): SinglePosFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const vf = ValueFormat.fromBits(try data.readU16(4));
        const count = try data.readU16(6);
        const needed = 8 + @as(usize, count) * vf.recordByteLen();
        if (needed > data.len()) return ReadError.OutOfBounds;
        return SinglePosFormat2 {
            data: data,
            coverageOffset: covOff,
            valueFormat: vf,
            valueCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getValueRecord(index: usize): ValueRecord! {
        if (index >= @as(usize, _.valueCount)) return ReadError.OutOfBounds;
        const off = 8 + index * _.valueFormat.recordByteLen();
        return ValueRecord.read(_.data, off, _.valueFormat);
    }

    pub fn positionForGlyph(gid: GlyphId16): ValueRecord?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            return try _.getValueRecord(@as(usize, covIdx));
        }
        return null;
    }
}

/// Unified `SinglePos` subtable (Format 1 or Format 2).
pub struct SinglePos {
    pub data: FontData;
    pub format: SinglePosFormat;

    pub static fn read(data: FontData): SinglePos! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try SinglePosFormat1.read(data);
            return SinglePos { data: data, format: SinglePosFormat.Format1 };
        } else if (fmt == 2) {
            * = try SinglePosFormat2.read(data);
            return SinglePos { data: data, format: SinglePosFormat.Format2 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): SinglePosFormat1? {
        if (_.format == SinglePosFormat.Format1) {
            return SinglePosFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): SinglePosFormat2? {
        if (_.format == SinglePosFormat.Format2) {
            return SinglePosFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn positionForGlyph(gid: GlyphId16): ValueRecord?! {
        switch (_.format) {
            SinglePosFormat.Format1 => {
                const f1 = try SinglePosFormat1.read(_.data);
                return f1.positionForGlyph(gid);
            },
            SinglePosFormat.Format2 => {
                const f2 = try SinglePosFormat2.read(_.data);
                return f2.positionForGlyph(gid);
            },
        }
    }
}

// ============================================================================
// Lookup Type 2: PairPos (Format 1 & 2), PairSet, PairValueRecord, Class1/2Record
// ============================================================================

pub enum PairPosFormat {
    Format1,
    Format2,
}

/// Adjustment pair returned by `PairPos` lookups.
pub struct PairAdjustment {
    pub value1: ValueRecord;
    pub value2: ValueRecord;
}

/// Entry inside a `PairSet` for a specific `secondGlyph`.
pub struct PairValueRecord {
    pub secondGlyph: GlyphId16;
    pub valueRecord1: ValueRecord;
    pub valueRecord2: ValueRecord;

    pub static fn read(
        data: FontData,
        offset: usize,
        vf1: ValueFormat,
        vf2: ValueFormat,
    ): PairValueRecord! {
        let cur = try data.cursorAt(offset);
        const second = try cur.readGlyphId16();
        const v1 = try ValueRecord.readFromCursor(&cur, vf1);
        const v2 = try ValueRecord.readFromCursor(&cur, vf2);
        return PairValueRecord {
            secondGlyph: second,
            valueRecord1: v1,
            valueRecord2: v2,
        };
    }
}

/// Sorted list of `PairValueRecord`s sharing the same first glyph (`PairPosFormat1`).
pub struct PairSet {
    pub data: FontData;
    pub pairValueCount: u16;
    pub valueFormat1: ValueFormat;
    pub valueFormat2: ValueFormat;
    pub recordStride: usize;

    pub static fn read(data: FontData, vf1: ValueFormat, vf2: ValueFormat): PairSet! {
        const count = try data.readU16(0);
        const stride = 2 + vf1.recordByteLen() + vf2.recordByteLen();
        if (2 + @as(usize, count) * stride > data.len()) {
            return ReadError.OutOfBounds;
        }
        return PairSet {
            data: data,
            pairValueCount: count,
            valueFormat1: vf1,
            valueFormat2: vf2,
            recordStride: stride,
        };
    }

    pub fn len(): usize { return @as(usize, _.pairValueCount); }

    pub fn getRecord(index: usize): PairValueRecord! {
        if (index >= @as(usize, _.pairValueCount)) return ReadError.OutOfBounds;
        return PairValueRecord.read(
            _.data,
            2 + index * _.recordStride,
            _.valueFormat1,
            _.valueFormat2,
        );
    }

    /// Binary search for `secondGlyph` in this `PairSet`.
    pub fn findSecondGlyph(secondGlyph: GlyphId16): PairValueRecord?! {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.pairValueCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const curGid = try _.data.readGlyphId16(2 + mid * _.recordStride);
            if (curGid.raw == secondGlyph.raw) {
                return try _.getRecord(mid);
            } else if (curGid.raw < secondGlyph.raw) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }
}

/// `PairPos` Format 1: glyph-pair kerning via `PairSet` tables.
pub struct PairPosFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub valueFormat1: ValueFormat;
    pub valueFormat2: ValueFormat;
    pub pairSetCount: u16;

    pub static fn read(data: FontData): PairPosFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const vf1 = ValueFormat.fromBits(try data.readU16(4));
        const vf2 = ValueFormat.fromBits(try data.readU16(6));
        const count = try data.readU16(8);
        if (10 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return PairPosFormat1 {
            data: data,
            coverageOffset: covOff,
            valueFormat1: vf1,
            valueFormat2: vf2,
            pairSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getPairSet(index: usize): PairSet! {
        const offsets = try Offset16Array.new(_.data, 10, @as(usize, _.pairSetCount));
        const sub = try offsets.resolve(index);
        return PairSet.read(sub, _.valueFormat1, _.valueFormat2);
    }

    pub fn adjustmentForPair(first: GlyphId16, second: GlyphId16): PairAdjustment?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(first)) {
            if (@as(usize, covIdx) >= @as(usize, _.pairSetCount)) return ReadError.OutOfBounds;
            const ps = try _.getPairSet(@as(usize, covIdx));
            if (rec := try ps.findSecondGlyph(second)) {
                return PairAdjustment { value1: rec.valueRecord1, value2: rec.valueRecord2 };
            }
        }
        return null;
    }
}

/// Entry inside a `Class1Record` containing positioning for a `(class1, class2)` pair.
pub struct Class2Record {
    pub valueRecord1: ValueRecord;
    pub valueRecord2: ValueRecord;
}

/// Row of `Class2Record`s for a single first-glyph class in `PairPosFormat2`.
pub struct Class1Record {
    pub data: FontData;
    pub rowOffset: usize;
    pub class2Count: u16;
    pub valueFormat1: ValueFormat;
    pub valueFormat2: ValueFormat;
    pub class2Stride: usize;

    pub fn len(): usize { return @as(usize, _.class2Count); }

    pub fn getClass2Record(class2: usize): Class2Record! {
        if (class2 >= @as(usize, _.class2Count)) return ReadError.OutOfBounds;
        let cur = try _.data.cursorAt(_.rowOffset + class2 * _.class2Stride);
        const v1 = try ValueRecord.readFromCursor(&cur, _.valueFormat1);
        const v2 = try ValueRecord.readFromCursor(&cur, _.valueFormat2);
        return Class2Record { valueRecord1: v1, valueRecord2: v2 };
    }
}

/// `PairPos` Format 2: class-pair kerning matrix (`class1Count x class2Count`).
pub struct PairPosFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub valueFormat1: ValueFormat;
    pub valueFormat2: ValueFormat;
    pub classDef1Offset: Offset16;
    pub classDef2Offset: Offset16;
    pub class1Count: u16;
    pub class2Count: u16;
    pub class2Stride: usize;
    pub class1Stride: usize;

    pub static fn read(data: FontData): PairPosFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const vf1 = ValueFormat.fromBits(try data.readU16(4));
        const vf2 = ValueFormat.fromBits(try data.readU16(6));
        const cd1Off = try data.readOffset16(8);
        const cd2Off = try data.readOffset16(10);
        const c1Count = try data.readU16(12);
        const c2Count = try data.readU16(14);
        const c2Stride = vf1.recordByteLen() + vf2.recordByteLen();
        const c1Stride = @as(usize, c2Count) * c2Stride;
        const needed = 16 + @as(usize, c1Count) * c1Stride;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return PairPosFormat2 {
            data: data,
            coverageOffset: covOff,
            valueFormat1: vf1,
            valueFormat2: vf2,
            classDef1Offset: cd1Off,
            classDef2Offset: cd2Off,
            class1Count: c1Count,
            class2Count: c2Count,
            class2Stride: c2Stride,
            class1Stride: c1Stride,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn classDef1(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.classDef1Offset));
    }

    pub fn classDef2(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.classDef2Offset));
    }

    pub fn getClass1Record(class1: usize): Class1Record! {
        if (class1 >= @as(usize, _.class1Count)) return ReadError.OutOfBounds;
        return Class1Record {
            data: _.data,
            rowOffset: 16 + class1 * _.class1Stride,
            class2Count: _.class2Count,
            valueFormat1: _.valueFormat1,
            valueFormat2: _.valueFormat2,
            class2Stride: _.class2Stride,
        };
    }

    pub fn adjustmentForPair(first: GlyphId16, second: GlyphId16): PairAdjustment?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(first)) {
            * = covIdx;
            const cd1 = try _.classDef1();
            const cd2 = try _.classDef2();
            const c1 = @as(usize, cd1.get(first));
            const c2 = @as(usize, cd2.get(second));
            if (c1 >= @as(usize, _.class1Count) || c2 >= @as(usize, _.class2Count)) {
                return null;
            }
            const row = try _.getClass1Record(c1);
            const cell = try row.getClass2Record(c2);
            return PairAdjustment { value1: cell.valueRecord1, value2: cell.valueRecord2 };
        }
        return null;
    }
}

/// Unified `PairPos` subtable (Format 1 or Format 2).
pub struct PairPos {
    pub data: FontData;
    pub format: PairPosFormat;

    pub static fn read(data: FontData): PairPos! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try PairPosFormat1.read(data);
            return PairPos { data: data, format: PairPosFormat.Format1 };
        } else if (fmt == 2) {
            * = try PairPosFormat2.read(data);
            return PairPos { data: data, format: PairPosFormat.Format2 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): PairPosFormat1? {
        if (_.format == PairPosFormat.Format1) {
            return PairPosFormat1.read(_.data) catch return null;
        }
        return null;
    }

    pub fn asFormat2(): PairPosFormat2? {
        if (_.format == PairPosFormat.Format2) {
            return PairPosFormat2.read(_.data) catch return null;
        }
        return null;
    }

    pub fn adjustmentForPair(first: GlyphId16, second: GlyphId16): PairAdjustment?! {
        switch (_.format) {
            PairPosFormat.Format1 => {
                const f1 = try PairPosFormat1.read(_.data);
                return f1.adjustmentForPair(first, second);
            },
            PairPosFormat.Format2 => {
                const f2 = try PairPosFormat2.read(_.data);
                return f2.adjustmentForPair(first, second);
            },
        }
    }
}

// ============================================================================
// Lookup Type 3: CursivePos & EntryExitRecord
// ============================================================================

/// Entry and exit anchor offset pair in `CursivePos`.
pub struct EntryExitRecord {
    pub entryAnchorOffset: Offset16;
    pub exitAnchorOffset: Offset16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): EntryExitRecord! {
        return EntryExitRecord {
            entryAnchorOffset: try data.readOffset16(offset),
            exitAnchorOffset: try data.readOffset16(offset + 2),
        };
    }

    pub fn entryAnchor(cursiveData: FontData): AnchorTable?! {
        if (sub := try cursiveData.resolveNullableOffset16(_.entryAnchorOffset)) {
            return try AnchorTable.read(sub);
        }
        return null;
    }

    pub fn exitAnchor(cursiveData: FontData): AnchorTable?! {
        if (sub := try cursiveData.resolveNullableOffset16(_.exitAnchorOffset)) {
            return try AnchorTable.read(sub);
        }
        return null;
    }
}

/// `CursivePos` Format 1 (GPOS Lookup Type 3).
pub struct CursivePos {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub entryExitCount: u16;

    pub static fn read(data: FontData): CursivePos! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * EntryExitRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return CursivePos {
            data: data,
            coverageOffset: covOff,
            entryExitCount: count,
        };
    }

    pub fn len(): usize { return @as(usize, _.entryExitCount); }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getEntryExitRecord(index: usize): EntryExitRecord! {
        if (index >= @as(usize, _.entryExitCount)) return ReadError.OutOfBounds;
        return EntryExitRecord.read(_.data, 6 + index * EntryExitRecord.BYTE_LEN);
    }

    pub fn recordForGlyph(gid: GlyphId16): EntryExitRecord?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            return try _.getEntryExitRecord(@as(usize, covIdx));
        }
        return null;
    }
}

// ============================================================================
// Lookup Types 4, 5, 6: MarkBasePos, MarkLigPos, MarkMarkPos
// ============================================================================

/// `MarkBasePos` Format 1 (GPOS Lookup Type 4): Mark-to-Base attachment.
pub struct MarkBasePos {
    pub data: FontData;
    pub markCoverageOffset: Offset16;
    pub baseCoverageOffset: Offset16;
    pub markClassCount: u16;
    pub markArrayOffset: Offset16;
    pub baseArrayOffset: Offset16;

    pub static fn read(data: FontData): MarkBasePos! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        return MarkBasePos {
            data: data,
            markCoverageOffset: try data.readOffset16(2),
            baseCoverageOffset: try data.readOffset16(4),
            markClassCount: try data.readU16(6),
            markArrayOffset: try data.readOffset16(8),
            baseArrayOffset: try data.readOffset16(10),
        };
    }

    pub fn markCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.markCoverageOffset));
    }

    pub fn baseCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.baseCoverageOffset));
    }

    pub fn markArray(): MarkArray! {
        return MarkArray.read(try _.data.resolveOffset16(_.markArrayOffset));
    }

    pub fn baseArray(): BaseArray! {
        return BaseArray.read(try _.data.resolveOffset16(_.baseArrayOffset), _.markClassCount);
    }
}

/// `MarkLigPos` Format 1 (GPOS Lookup Type 5): Mark-to-Ligature attachment.
pub struct MarkLigPos {
    pub data: FontData;
    pub markCoverageOffset: Offset16;
    pub ligatureCoverageOffset: Offset16;
    pub markClassCount: u16;
    pub markArrayOffset: Offset16;
    pub ligatureArrayOffset: Offset16;

    pub static fn read(data: FontData): MarkLigPos! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        return MarkLigPos {
            data: data,
            markCoverageOffset: try data.readOffset16(2),
            ligatureCoverageOffset: try data.readOffset16(4),
            markClassCount: try data.readU16(6),
            markArrayOffset: try data.readOffset16(8),
            ligatureArrayOffset: try data.readOffset16(10),
        };
    }

    pub fn markCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.markCoverageOffset));
    }

    pub fn ligatureCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.ligatureCoverageOffset));
    }

    pub fn markArray(): MarkArray! {
        return MarkArray.read(try _.data.resolveOffset16(_.markArrayOffset));
    }

    pub fn ligatureArray(): LigatureArray! {
        return LigatureArray.read(try _.data.resolveOffset16(_.ligatureArrayOffset), _.markClassCount);
    }
}

/// `MarkMarkPos` Format 1 (GPOS Lookup Type 6): Mark-to-Mark attachment.
pub struct MarkMarkPos {
    pub data: FontData;
    pub mark1CoverageOffset: Offset16;
    pub mark2CoverageOffset: Offset16;
    pub markClassCount: u16;
    pub mark1ArrayOffset: Offset16;
    pub mark2ArrayOffset: Offset16;

    pub static fn read(data: FontData): MarkMarkPos! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        return MarkMarkPos {
            data: data,
            mark1CoverageOffset: try data.readOffset16(2),
            mark2CoverageOffset: try data.readOffset16(4),
            markClassCount: try data.readU16(6),
            mark1ArrayOffset: try data.readOffset16(8),
            mark2ArrayOffset: try data.readOffset16(10),
        };
    }

    pub fn mark1Coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.mark1CoverageOffset));
    }

    pub fn mark2Coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.mark2CoverageOffset));
    }

    pub fn mark1Array(): MarkArray! {
        return MarkArray.read(try _.data.resolveOffset16(_.mark1ArrayOffset));
    }

    /// Mark2Array has identical binary layout to `BaseArray` (rows of `markClassCount` anchors).
    pub fn mark2Array(): BaseArray! {
        return BaseArray.read(try _.data.resolveOffset16(_.mark2ArrayOffset), _.markClassCount);
    }
}

// ============================================================================
// Lookup Types 7, 8, 9: ContextPos, ChainedContextPos, ExtensionPos
// ============================================================================

/// Sequence rule inside `ContextPosFormat1`.
pub struct PosSequenceRule {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): PosSequenceRule! {
        const glyphCount = try data.readU16(0);
        const seqCount = try data.readU16(2);
        if (glyphCount == 0) return ReadError.MalformedData;
        const needed = 4 + (@as(usize, glyphCount) - 1) * 2 + @as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return PosSequenceRule { data: data, glyphCount: glyphCount, seqLookupCount: seqCount };
    }

    pub fn inputSequence(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 4, @as(usize, _.glyphCount) - 1);
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, 4 + (@as(usize, _.glyphCount) - 1) * 2, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `PosSequenceRule`s.
pub struct PosSequenceRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): PosSequenceRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return PosSequenceRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize { return @as(usize, _.ruleCount); }

    pub fn getRule(index: usize): PosSequenceRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return PosSequenceRule.read(try offsets.resolve(index));
    }
}

/// Class-based sequence rule inside `ContextPosFormat2`.
pub struct PosClassSequenceRule {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): PosClassSequenceRule! {
        const glyphCount = try data.readU16(0);
        const seqCount = try data.readU16(2);
        if (glyphCount == 0) return ReadError.MalformedData;
        const needed = 4 + (@as(usize, glyphCount) - 1) * 2 + @as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return PosClassSequenceRule { data: data, glyphCount: glyphCount, seqLookupCount: seqCount };
    }

    pub fn inputSequence(): U16Array! {
        return U16Array.new(_.data, 4, @as(usize, _.glyphCount) - 1);
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, 4 + (@as(usize, _.glyphCount) - 1) * 2, @as(usize, _.seqLookupCount));
    }
}

/// Ordered set of `PosClassSequenceRule`s.
pub struct PosClassSequenceRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): PosClassSequenceRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return PosClassSequenceRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize { return @as(usize, _.ruleCount); }

    pub fn getRule(index: usize): PosClassSequenceRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return PosClassSequenceRule.read(try offsets.resolve(index));
    }
}

/// `ContextPos` Format 1.
pub struct ContextPosFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub ruleSetCount: u16;

    pub static fn read(data: FontData): ContextPosFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ContextPosFormat1 { data: data, coverageOffset: covOff, ruleSetCount: count };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getRuleSet(index: usize): PosSequenceRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 6, @as(usize, _.ruleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try PosSequenceRuleSet.read(sub);
        }
        return null;
    }
}

/// `ContextPos` Format 2.
pub struct ContextPosFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub classDefOffset: Offset16;
    pub classRuleSetCount: u16;

    pub static fn read(data: FontData): ContextPosFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const clsOff = try data.readOffset16(4);
        const count = try data.readU16(6);
        if (8 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ContextPosFormat2 {
            data: data,
            coverageOffset: covOff,
            classDefOffset: clsOff,
            classRuleSetCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn classDef(): ClassDef! {
        return ClassDef.read(try _.data.resolveOffset16(_.classDefOffset));
    }

    pub fn getClassRuleSet(index: usize): PosClassSequenceRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 8, @as(usize, _.classRuleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try PosClassSequenceRuleSet.read(sub);
        }
        return null;
    }
}

/// `ContextPos` Format 3.
pub struct ContextPosFormat3 {
    pub data: FontData;
    pub glyphCount: u16;
    pub seqLookupCount: u16;

    pub static fn read(data: FontData): ContextPosFormat3! {
        if ((try data.readU16(0)) != 3) return ReadError.InvalidFormat;
        const glyphCount = try data.readU16(2);
        const seqCount = try data.readU16(4);
        const needed = 6 + @as(usize, glyphCount) * 2 + @as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return ContextPosFormat3 { data: data, glyphCount: glyphCount, seqLookupCount: seqCount };
    }

    pub fn getCoverage(index: usize): CoverageTable! {
        const offsets = try Offset16Array.new(_.data, 6, @as(usize, _.glyphCount));
        return CoverageTable.read(try offsets.resolve(index));
    }

    pub fn seqLookupRecords(): SequenceLookupRecordArray! {
        return SequenceLookupRecordArray.new(_.data, 6 + @as(usize, _.glyphCount) * 2, @as(usize, _.seqLookupCount));
    }
}

/// Unified `ContextPos` (GPOS Lookup Type 7) supporting Formats 1, 2, and 3.
pub struct ContextPos {
    pub data: FontData;
    pub format: ContextFormat;

    pub static fn read(data: FontData): ContextPos! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ContextPosFormat1.read(data);
            return ContextPos { data: data, format: ContextFormat.Format1 };
        } else if (fmt == 2) {
            * = try ContextPosFormat2.read(data);
            return ContextPos { data: data, format: ContextFormat.Format2 };
        } else if (fmt == 3) {
            * = try ContextPosFormat3.read(data);
            return ContextPos { data: data, format: ContextFormat.Format3 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): ContextPosFormat1? {
        if (_.format == ContextFormat.Format1) return ContextPosFormat1.read(_.data) catch return null;
        return null;
    }

    pub fn asFormat2(): ContextPosFormat2? {
        if (_.format == ContextFormat.Format2) return ContextPosFormat2.read(_.data) catch return null;
        return null;
    }

    pub fn asFormat3(): ContextPosFormat3? {
        if (_.format == ContextFormat.Format3) return ContextPosFormat3.read(_.data) catch return null;
        return null;
    }
}

/// Chained sequence rule inside `ChainedContextPosFormat1`.
pub struct ChainedPosRule {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputOffset: usize;
    pub lookaheadOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedPosRule! {
        let cur = data.cursor();
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const inCount = try cur.readU16();
        if (inCount == 0) return ReadError.MalformedData;
        const inOff = cur.position();
        try cur.advance((@as(usize, inCount) - 1) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const seqCount = try cur.readU16();
        const seqOff = cur.position();
        try cur.advance(@as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN);
        return ChainedPosRule {
            data: data,
            backtrackGlyphCount: btCount,
            inputGlyphCount: inCount,
            lookaheadGlyphCount: laCount,
            seqLookupCount: seqCount,
            inputOffset: inOff,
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

/// Ordered set of `ChainedPosRule`s.
pub struct ChainedPosRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): ChainedPosRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedPosRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize { return @as(usize, _.ruleCount); }

    pub fn getRule(index: usize): ChainedPosRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return ChainedPosRule.read(try offsets.resolve(index));
    }
}

/// Class-based chained rule inside `ChainedContextPosFormat2`.
pub struct ChainedPosClassRule {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputOffset: usize;
    pub lookaheadOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedPosClassRule! {
        let cur = data.cursor();
        const btCount = try cur.readU16();
        try cur.advance(@as(usize, btCount) * 2);
        const inCount = try cur.readU16();
        if (inCount == 0) return ReadError.MalformedData;
        const inOff = cur.position();
        try cur.advance((@as(usize, inCount) - 1) * 2);
        const laCount = try cur.readU16();
        const laOff = cur.position();
        try cur.advance(@as(usize, laCount) * 2);
        const seqCount = try cur.readU16();
        const seqOff = cur.position();
        try cur.advance(@as(usize, seqCount) * SequenceLookupRecord.BYTE_LEN);
        return ChainedPosClassRule {
            data: data,
            backtrackGlyphCount: btCount,
            inputGlyphCount: inCount,
            lookaheadGlyphCount: laCount,
            seqLookupCount: seqCount,
            inputOffset: inOff,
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

/// Ordered set of `ChainedPosClassRule`s.
pub struct ChainedPosClassRuleSet {
    pub data: FontData;
    pub ruleCount: u16;

    pub static fn read(data: FontData): ChainedPosClassRuleSet! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedPosClassRuleSet { data: data, ruleCount: count };
    }

    pub fn len(): usize { return @as(usize, _.ruleCount); }

    pub fn getRule(index: usize): ChainedPosClassRule! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.ruleCount));
        return ChainedPosClassRule.read(try offsets.resolve(index));
    }
}

/// `ChainedContextPos` Format 1.
pub struct ChainedContextPosFormat1 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub ruleSetCount: u16;

    pub static fn read(data: FontData): ChainedContextPosFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedContextPosFormat1 { data: data, coverageOffset: covOff, ruleSetCount: count };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getRuleSet(index: usize): ChainedPosRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 6, @as(usize, _.ruleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try ChainedPosRuleSet.read(sub);
        }
        return null;
    }
}

/// `ChainedContextPos` Format 2.
pub struct ChainedContextPosFormat2 {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub backtrackClassDefOffset: Offset16;
    pub inputClassDefOffset: Offset16;
    pub lookaheadClassDefOffset: Offset16;
    pub classRuleSetCount: u16;

    pub static fn read(data: FontData): ChainedContextPosFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        const covOff = try data.readOffset16(2);
        const btOff = try data.readOffset16(4);
        const inOff = try data.readOffset16(6);
        const laOff = try data.readOffset16(8);
        const count = try data.readU16(10);
        if (12 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ChainedContextPosFormat2 {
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

    pub fn getClassRuleSet(index: usize): ChainedPosClassRuleSet?! {
        const offsets = try Offset16Array.new(_.data, 12, @as(usize, _.classRuleSetCount));
        if (sub := try offsets.resolveNullable(index)) {
            return try ChainedPosClassRuleSet.read(sub);
        }
        return null;
    }
}

/// `ChainedContextPos` Format 3.
pub struct ChainedContextPosFormat3 {
    pub data: FontData;
    pub backtrackGlyphCount: u16;
    pub inputGlyphCount: u16;
    pub lookaheadGlyphCount: u16;
    pub seqLookupCount: u16;
    pub inputCoveragesOffset: usize;
    pub lookaheadCoveragesOffset: usize;
    pub seqLookupOffset: usize;

    pub static fn read(data: FontData): ChainedContextPosFormat3! {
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
        return ChainedContextPosFormat3 {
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

/// Unified `ChainedContextPos` (GPOS Lookup Type 8) supporting Formats 1, 2, and 3.
pub struct ChainedContextPos {
    pub data: FontData;
    pub format: ContextFormat;

    pub static fn read(data: FontData): ChainedContextPos! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            * = try ChainedContextPosFormat1.read(data);
            return ChainedContextPos { data: data, format: ContextFormat.Format1 };
        } else if (fmt == 2) {
            * = try ChainedContextPosFormat2.read(data);
            return ChainedContextPos { data: data, format: ContextFormat.Format2 };
        } else if (fmt == 3) {
            * = try ChainedContextPosFormat3.read(data);
            return ChainedContextPos { data: data, format: ContextFormat.Format3 };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): ChainedContextPosFormat1? {
        if (_.format == ContextFormat.Format1) return ChainedContextPosFormat1.read(_.data) catch return null;
        return null;
    }

    pub fn asFormat2(): ChainedContextPosFormat2? {
        if (_.format == ContextFormat.Format2) return ChainedContextPosFormat2.read(_.data) catch return null;
        return null;
    }

    pub fn asFormat3(): ChainedContextPosFormat3? {
        if (_.format == ContextFormat.Format3) return ChainedContextPosFormat3.read(_.data) catch return null;
        return null;
    }
}

/// `ExtensionPos` Format 1 (GPOS Lookup Type 9): 32-bit offset wrapper.
pub struct ExtensionPos {
    pub data: FontData;
    pub extensionLookupType: u16;
    pub extensionOffset: Offset32;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): ExtensionPos! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        const extType = try data.readU16(2);
        if (extType == 9) return ReadError.MalformedData;
        return ExtensionPos {
            data: data,
            extensionLookupType: extType,
            extensionOffset: try data.readOffset32(4),
        };
    }

    pub fn lookupType(): GposLookupType? {
        return gposLookupTypeFromU16(_.extensionLookupType);
    }

    pub fn extensionData(): FontData! {
        return _.data.resolveOffset32(_.extensionOffset);
    }
}

// ============================================================================
// Resolved GPOS Subtable & Top-Level `Gpos` Table
// ============================================================================

/// Result of unwrapping a GPOS subtable (automatically following Extension Type 9).
pub struct ResolvedGposSubtable {
    pub lookupType: GposLookupType;
    pub data: FontData;
}

/// Top-level OpenType `GPOS` (Glyph Positioning) table reader (v1.0 and v1.1).
pub struct Gpos {
    pub data: FontData;
    pub version: MajorMinor;
    pub scriptListOffset: Offset16;
    pub featureListOffset: Offset16;
    pub lookupListOffset: Offset16;
    pub featureVariationsOffset: Offset32;

    pub const HEADER_V1_0_LEN: usize = 10;
    pub const HEADER_V1_1_LEN: usize = 14;

    pub static fn read(data: FontData): Gpos! {
        if (data.len() < Gpos.HEADER_V1_0_LEN) return ReadError.OutOfBounds;
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) return ReadError.InvalidVersion;
        const scriptOff = try data.readOffset16(4);
        const featureOff = try data.readOffset16(6);
        const lookupOff = try data.readOffset16(8);
        let fvOff = Offset32.NULL;
        if (ver.minor >= 1) {
            if (data.len() < Gpos.HEADER_V1_1_LEN) return ReadError.OutOfBounds;
            fvOff = try data.readOffset32(10);
        }
        return Gpos {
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

    pub fn featureVariations(): FeatureVariations?! {
        if (_.version.minor < 1) return null;
        if (sub := try _.data.resolveNullableOffset32(_.featureVariationsOffset)) {
            return try FeatureVariations.read(sub);
        }
        return null;
    }

    pub fn getLookup(lookupIndex: usize): LookupHeader! {
        const ll = try _.lookupList();
        return ll.getLookup(lookupIndex);
    }

    /// Unwrap a subtable of `lookup`, following `ExtensionPos` (Type 9) if needed.
    pub fn resolveSubtable(lookup: LookupHeader, subtableIndex: usize): ResolvedGposSubtable! {
        const rawSub = try lookup.subtableData(subtableIndex);
        const baseType = gposLookupTypeFromU16(lookup.lookupType) orelse return ReadError.InvalidFormat;
        if (baseType == GposLookupType.Extension) {
            const ext = try ExtensionPos.read(rawSub);
            const innerType = ext.lookupType() orelse return ReadError.InvalidFormat;
            return ResolvedGposSubtable {
                lookupType: innerType,
                data: try ext.extensionData(),
            };
        }
        return ResolvedGposSubtable {
            lookupType: baseType,
            data: rawSub,
        };
    }

    /// Apply a `SinglePos` lookup at `lookupIndex` to `gid`.
    pub fn applySinglePos(lookupIndex: usize, gid: GlyphId16): ValueRecord?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GposLookupType.Single) {
                const sub = try SinglePos.read(resolved.data);
                if (val := try sub.positionForGlyph(gid)) {
                    return val;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Apply a `PairPos` lookup at `lookupIndex` to `(first, second)`.
    pub fn applyPairPos(lookupIndex: usize, first: GlyphId16, second: GlyphId16): PairAdjustment?! {
        const lookup = try _.getLookup(lookupIndex);
        let i: usize = 0;
        while (i < lookup.len()) {
            const resolved = try _.resolveSubtable(lookup, i);
            if (resolved.lookupType == GposLookupType.Pair) {
                const sub = try PairPos.read(resolved.data);
                if (adj := try sub.adjustmentForPair(first, second)) {
                    return adj;
                }
            }
            i += 1;
        }
        return null;
    }
}

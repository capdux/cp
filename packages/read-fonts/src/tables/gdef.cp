// OpenType `GDEF` (Glyph Definition) table reader.
//
// Ported from `read_fonts::tables::gdef` (crates.io/read-fonts@0.47.0).
// Supports GDEF versions 1.0, 1.2 (MarkGlyphSets), and 1.3 (ItemVariationStore):
// - `Gdef`
// - `GlyphClassDef`
// - `AttachList`, `AttachPoint`
// - `LigCaretList`, `LigGlyph`, `CaretValue` (Format 1, 2, 3)
// - `MarkGlyphSets`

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
    CoverageTable,
    ClassDef,
    DeviceOrVariationIndex,
    DeviceTable,
    VariationIndex,
    LookupFlag,
} from "./layout_common.cp";

// ============================================================================
// GlyphClassDef — Standard OpenType GDEF Glyph Class Values
// ============================================================================

/// OpenType GDEF glyph class values as defined in the `GlyphClassDef` table.
pub enum GlyphClassDef {
    /// Class 0: Glyph is not assigned to any GDEF class.
    Unassigned,
    /// Class 1: Base glyph (single character, spacing glyph).
    Base,
    /// Class 2: Ligature glyph (multiple character, spacing glyph).
    Ligature,
    /// Class 3: Mark glyph (non-spacing combining glyph).
    Mark,
    /// Class 4: Component glyph (part of single character, spacing glyph).
    Component,
}

/// Convert a raw GDEF class `u16` to `GlyphClassDef` (unknown values map to `Unassigned`).
pub fn glyphClassFromU16(raw: u16): GlyphClassDef {
    if (raw == 1) return GlyphClassDef.Base;
    if (raw == 2) return GlyphClassDef.Ligature;
    if (raw == 3) return GlyphClassDef.Mark;
    if (raw == 4) return GlyphClassDef.Component;
    return GlyphClassDef.Unassigned;
}

/// Convert a `GlyphClassDef` enum variant to its numeric OpenType class ID (`0..=4`).
pub fn glyphClassToU16(cls: GlyphClassDef): u16 {
    switch (cls) {
        GlyphClassDef.Unassigned => return 0,
        GlyphClassDef.Base => return 1,
        GlyphClassDef.Ligature => return 2,
        GlyphClassDef.Mark => return 3,
        GlyphClassDef.Component => return 4,
    }
}

/// Returns `true` if `cls` is `GlyphClassDef.Base`.
pub fn isBaseClass(cls: GlyphClassDef): bool {
    return cls == GlyphClassDef.Base;
}

/// Returns `true` if `cls` is `GlyphClassDef.Ligature`.
pub fn isLigatureClass(cls: GlyphClassDef): bool {
    return cls == GlyphClassDef.Ligature;
}

/// Returns `true` if `cls` is `GlyphClassDef.Mark`.
pub fn isMarkClass(cls: GlyphClassDef): bool {
    return cls == GlyphClassDef.Mark;
}

/// Returns `true` if `cls` is `GlyphClassDef.Component`.
pub fn isComponentClass(cls: GlyphClassDef): bool {
    return cls == GlyphClassDef.Component;
}

// ============================================================================
// AttachList & AttachPoint — Glyph Attachment Contour Point Lists
// ============================================================================

/// Attachment Point Table listing contour point indices for a single glyph.
pub struct AttachPoint {
    pub data: FontData;
    pub pointCount: u16;

    pub static fn read(data: FontData): AttachPoint! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return AttachPoint {
            data: data,
            pointCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.pointCount);
    }

    pub fn isEmpty(): bool {
        return _.pointCount == 0;
    }

    /// Zero-copy array of contour point indices in ascending numerical order.
    pub fn pointIndices(): U16Array! {
        return U16Array.new(_.data, 2, @as(usize, _.pointCount));
    }

    /// Read the `index`-th contour point index, or `null` if out of bounds.
    pub fn getPoint(index: usize): u16? {
        if (index >= @as(usize, _.pointCount)) {
            return null;
        }
        return _.data.readU16(2 + index * 2) catch return null;
    }

    /// Binary-search for a contour point index in this `AttachPoint` table.
    pub fn containsPoint(pointIndex: u16): bool {
        const arr = _.pointIndices() catch return false;
        if (idx := arr.binarySearch(pointIndex)) {
            * = idx;
            return true;
        }
        return false;
    }
}

/// Attachment Point List Table mapping covered glyphs to their `AttachPoint` tables.
pub struct AttachList {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub glyphCount: u16;

    pub static fn read(data: FontData): AttachList! {
        const covOff = try data.readOffset16(0);
        const glyphCount = try data.readU16(2);
        const needed = 4 + @as(usize, glyphCount) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return AttachList {
            data: data,
            coverageOffset: covOff,
            glyphCount: glyphCount,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.glyphCount);
    }

    pub fn isEmpty(): bool {
        return _.glyphCount == 0;
    }

    /// Resolve the `CoverageTable` listing glyphs with attachment points.
    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    /// Zero-copy array of `Offset16` offsets to `AttachPoint` subtables.
    pub fn attachPointOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 4, @as(usize, _.glyphCount));
    }

    /// Resolve the `AttachPoint` table at coverage `index`.
    pub fn getAttachPoint(index: usize): AttachPoint! {
        const offsets = try _.attachPointOffsets();
        const sub = try offsets.resolve(index);
        return AttachPoint.read(sub);
    }

    /// Look up the `AttachPoint` table for `gid`, returning `null` if not covered.
    pub fn attachPointForGlyph(gid: GlyphId16): AttachPoint?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            if (@as(usize, covIdx) >= @as(usize, _.glyphCount)) {
                return ReadError.OutOfBounds;
            }
            return try _.getAttachPoint(@as(usize, covIdx));
        }
        return null;
    }
}

// ============================================================================
// LigCaretList, LigGlyph, CaretValue (Format 1, Format 2, Format 3)
// ============================================================================

/// Format discriminant for OpenType `CaretValue` tables.
pub enum CaretValueFormat {
    /// Format 1: Design units coordinate only.
    Format1,
    /// Format 2: Contour point index.
    Format2,
    /// Format 3: Design units coordinate + `DeviceTable` or `VariationIndex`.
    Format3,
}

/// `CaretValue` Format 1: caret position specified in design units.
pub struct CaretValueFormat1 {
    pub coordinate: i16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): CaretValueFormat1! {
        const fmt = try data.readU16(0);
        if (fmt != 1) {
            return ReadError.InvalidFormat;
        }
        const coord = try data.readI16(2);
        return CaretValueFormat1 { coordinate: coord };
    }
}

/// `CaretValue` Format 2: caret position specified as a glyph contour point index.
pub struct CaretValueFormat2 {
    pub caretValuePointIndex: u16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): CaretValueFormat2! {
        const fmt = try data.readU16(0);
        if (fmt != 2) {
            return ReadError.InvalidFormat;
        }
        const ptIdx = try data.readU16(2);
        return CaretValueFormat2 { caretValuePointIndex: ptIdx };
    }
}

/// `CaretValue` Format 3: design units coordinate plus a `DeviceTable` or `VariationIndex`.
pub struct CaretValueFormat3 {
    pub data: FontData;
    pub coordinate: i16;
    pub deviceOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): CaretValueFormat3! {
        const fmt = try data.readU16(0);
        if (fmt != 3) {
            return ReadError.InvalidFormat;
        }
        const coord = try data.readI16(2);
        const devOff = try data.readOffset16(4);
        return CaretValueFormat3 {
            data: data,
            coordinate: coord,
            deviceOffset: devOff,
        };
    }

    /// Resolve the `DeviceTable` or `VariationIndex` table referenced by `deviceOffset`.
    pub fn device(): DeviceOrVariationIndex! {
        const sub = try _.data.resolveOffset16(_.deviceOffset);
        return DeviceOrVariationIndex.read(sub);
    }

    /// Resolve the nullable `DeviceTable` / `VariationIndex` (gracefully handles null offset).
    pub fn deviceNullable(): DeviceOrVariationIndex?! {
        if (sub := try _.data.resolveNullableOffset16(_.deviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }

    /// Compute the pixel-adjusted coordinate at `ppemSize` when backed by a `DeviceTable`.
    pub fn adjustedCoordinate(ppemSize: u16): i32 {
        let base: i32 = @as(i32, _.coordinate);
        if (dev := _.deviceNullable() catch return base) {
            base += @as(i32, dev.deltaAt(ppemSize));
        }
        return base;
    }
}

/// Unified `CaretValue` table supporting OpenType Formats 1, 2, and 3.
pub struct CaretValue {
    pub data: FontData;
    pub format: CaretValueFormat;
    pub coordinateVal: i16;
    pub pointIndexVal: u16;
    pub deviceOffsetVal: Offset16;

    pub static fn read(data: FontData): CaretValue! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            const f1 = try CaretValueFormat1.read(data);
            return CaretValue {
                data: data,
                format: CaretValueFormat.Format1,
                coordinateVal: f1.coordinate,
                pointIndexVal: 0,
                deviceOffsetVal: Offset16.NULL,
            };
        } else if (fmt == 2) {
            const f2 = try CaretValueFormat2.read(data);
            return CaretValue {
                data: data,
                format: CaretValueFormat.Format2,
                coordinateVal: 0,
                pointIndexVal: f2.caretValuePointIndex,
                deviceOffsetVal: Offset16.NULL,
            };
        } else if (fmt == 3) {
            const f3 = try CaretValueFormat3.read(data);
            return CaretValue {
                data: data,
                format: CaretValueFormat.Format3,
                coordinateVal: f3.coordinate,
                pointIndexVal: 0,
                deviceOffsetVal: f3.deviceOffset,
            };
        }
        return ReadError.InvalidFormat;
    }

    pub fn asFormat1(): CaretValueFormat1? {
        if (_.format == CaretValueFormat.Format1) {
            return CaretValueFormat1 { coordinate: _.coordinateVal };
        }
        return null;
    }

    pub fn asFormat2(): CaretValueFormat2? {
        if (_.format == CaretValueFormat.Format2) {
            return CaretValueFormat2 { caretValuePointIndex: _.pointIndexVal };
        }
        return null;
    }

    pub fn asFormat3(): CaretValueFormat3? {
        if (_.format == CaretValueFormat.Format3) {
            return CaretValueFormat3 {
                data: _.data,
                coordinate: _.coordinateVal,
                deviceOffset: _.deviceOffsetVal,
            };
        }
        return null;
    }

    /// Return the design-unit coordinate for Format 1 or Format 3, or `null` for Format 2.
    pub fn coordinate(): i16? {
        switch (_.format) {
            CaretValueFormat.Format1 => return _.coordinateVal,
            CaretValueFormat.Format2 => return null,
            CaretValueFormat.Format3 => return _.coordinateVal,
        }
    }

    /// Return the contour point index for Format 2, or `null` for Formats 1 and 3.
    pub fn pointIndex(): u16? {
        if (_.format == CaretValueFormat.Format2) {
            return _.pointIndexVal;
        }
        return null;
    }

    /// Resolve the `DeviceOrVariationIndex` table for Format 3, or `null` for other formats.
    pub fn device(): DeviceOrVariationIndex?! {
        if (_.format != CaretValueFormat.Format3) {
            return null;
        }
        if (sub := try _.data.resolveNullableOffset16(_.deviceOffsetVal)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }

    /// Resolve a design-unit or pixel-adjusted coordinate at `ppemSize` (returns `null` for Format 2).
    pub fn resolvedCoordinate(ppemSize: u16): i32? {
        switch (_.format) {
            CaretValueFormat.Format1 => return @as(i32, _.coordinateVal),
            CaretValueFormat.Format2 => return null,
            CaretValueFormat.Format3 => {
                const f3 = CaretValueFormat3 {
                    data: _.data,
                    coordinate: _.coordinateVal,
                    deviceOffset: _.deviceOffsetVal,
                };
                return f3.adjustedCoordinate(ppemSize);
            },
        }
    }
}

/// Ligature Glyph Table listing `CaretValue` tables for each component boundary in a ligature.
pub struct LigGlyph {
    pub data: FontData;
    pub caretCount: u16;

    pub static fn read(data: FontData): LigGlyph! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return LigGlyph {
            data: data,
            caretCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.caretCount);
    }

    pub fn isEmpty(): bool {
        return _.caretCount == 0;
    }

    /// Zero-copy array of `Offset16` offsets to `CaretValue` tables.
    pub fn caretValueOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 2, @as(usize, _.caretCount));
    }

    /// Resolve the `index`-th `CaretValue` table.
    pub fn getCaretValue(index: usize): CaretValue! {
        const offsets = try _.caretValueOffsets();
        const sub = try offsets.resolve(index);
        return CaretValue.read(sub);
    }
}

/// Ligature Caret List Table mapping covered ligature glyphs to their `LigGlyph` tables.
pub struct LigCaretList {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub ligGlyphCount: u16;

    pub static fn read(data: FontData): LigCaretList! {
        const covOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * 2;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return LigCaretList {
            data: data,
            coverageOffset: covOff,
            ligGlyphCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.ligGlyphCount);
    }

    pub fn isEmpty(): bool {
        return _.ligGlyphCount == 0;
    }

    /// Resolve the `CoverageTable` listing covered ligature glyphs.
    pub fn coverage(): CoverageTable! {
        const sub = try _.data.resolveOffset16(_.coverageOffset);
        return CoverageTable.read(sub);
    }

    /// Zero-copy array of `Offset16` offsets to `LigGlyph` tables.
    pub fn ligGlyphOffsets(): Offset16Array! {
        return Offset16Array.new(_.data, 4, @as(usize, _.ligGlyphCount));
    }

    /// Resolve the `LigGlyph` table at coverage `index`.
    pub fn getLigGlyph(index: usize): LigGlyph! {
        const offsets = try _.ligGlyphOffsets();
        const sub = try offsets.resolve(index);
        return LigGlyph.read(sub);
    }

    /// Look up the `LigGlyph` caret table for `gid`, returning `null` if not covered.
    pub fn ligGlyphForGlyph(gid: GlyphId16): LigGlyph?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            if (@as(usize, covIdx) >= @as(usize, _.ligGlyphCount)) {
                return ReadError.OutOfBounds;
            }
            return try _.getLigGlyph(@as(usize, covIdx));
        }
        return null;
    }
}

// ============================================================================
// MarkGlyphSets — GDEF v1.2+ Mark Filtering Coverage Sets
// ============================================================================

/// Mark Glyph Sets Table (GDEF v1.2+) defining coverage-based mark filtering sets.
pub struct MarkGlyphSets {
    pub data: FontData;
    pub format: u16;
    pub markGlyphSetCount: u16;

    pub static fn read(data: FontData): MarkGlyphSets! {
        const format = try data.readU16(0);
        if (format != 1) {
            return ReadError.InvalidFormat;
        }
        const count = try data.readU16(2);
        const needed = 4 + @as(usize, count) * 4;
        if (needed > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MarkGlyphSets {
            data: data,
            format: format,
            markGlyphSetCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.markGlyphSetCount);
    }

    pub fn isEmpty(): bool {
        return _.markGlyphSetCount == 0;
    }

    /// Zero-copy array of `Offset32` offsets to `CoverageTable`s.
    pub fn coverageOffsets(): Offset32Array! {
        return Offset32Array.new(_.data, 4, @as(usize, _.markGlyphSetCount));
    }

    /// Resolve the `CoverageTable` for mark glyph set `index`.
    pub fn getCoverage(index: usize): CoverageTable! {
        const offsets = try _.coverageOffsets();
        const sub = try offsets.resolve(index);
        return CoverageTable.read(sub);
    }

    /// Returns `true` if `gid` is a member of mark glyph set `setIndex`.
    pub fn contains(setIndex: u16, gid: GlyphId16): bool {
        if (@as(usize, setIndex) >= @as(usize, _.markGlyphSetCount)) {
            return false;
        }
        const cov = _.getCoverage(@as(usize, setIndex)) catch return false;
        return cov.contains(gid);
    }

    /// Returns the coverage index of `gid` within mark glyph set `setIndex`, if present.
    pub fn getGlyphIndex(setIndex: u16, gid: GlyphId16): u16? {
        if (@as(usize, setIndex) >= @as(usize, _.markGlyphSetCount)) {
            return null;
        }
        const cov = _.getCoverage(@as(usize, setIndex)) catch return null;
        return cov.get(gid);
    }
}

// ============================================================================
// Gdef — Top-Level OpenType `GDEF` Table (Versions 1.0, 1.2, 1.3)
// ============================================================================

/// Summary metadata extracted from a parsed `Gdef` table header.
pub struct GdefSummary {
    pub version: MajorMinor;
    pub hasGlyphClassDef: bool;
    pub hasAttachList: bool;
    pub hasLigCaretList: bool;
    pub hasMarkAttachClassDef: bool;
    pub hasMarkGlyphSets: bool;
    pub hasItemVarStore: bool;
    pub markGlyphSetCount: u16;
}

/// Top-level OpenType `GDEF` (Glyph Definition) table reader.
pub struct Gdef {
    pub data: FontData;
    pub version: MajorMinor;
    pub glyphClassDefOffset: Offset16;
    pub attachListOffset: Offset16;
    pub ligCaretListOffset: Offset16;
    pub markAttachClassDefOffset: Offset16;
    pub markGlyphSetsDefOffset: Offset16;
    pub itemVarStoreOffset: Offset32;

    pub const HEADER_V1_0_LEN: usize = 12;
    pub const HEADER_V1_2_LEN: usize = 14;
    pub const HEADER_V1_3_LEN: usize = 18;

    /// Parse a `GDEF` table from raw `FontData` (supports v1.0, v1.2, and v1.3).
    pub static fn read(data: FontData): Gdef! {
        if (data.len() < Gdef.HEADER_V1_0_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) {
            return ReadError.InvalidVersion;
        }
        const glyphClassOff = try data.readOffset16(4);
        const attachListOff = try data.readOffset16(6);
        const ligCaretOff = try data.readOffset16(8);
        const markAttachOff = try data.readOffset16(10);

        let markSetsOff = Offset16.NULL;
        let itemVarOff = Offset32.NULL;

        if (ver.minor >= 2) {
            if (data.len() < Gdef.HEADER_V1_2_LEN) {
                return ReadError.OutOfBounds;
            }
            markSetsOff = try data.readOffset16(12);
        }
        if (ver.minor >= 3) {
            if (data.len() < Gdef.HEADER_V1_3_LEN) {
                return ReadError.OutOfBounds;
            }
            itemVarOff = try data.readOffset32(14);
        }

        return Gdef {
            data: data,
            version: ver,
            glyphClassDefOffset: glyphClassOff,
            attachListOffset: attachListOff,
            ligCaretListOffset: ligCaretOff,
            markAttachClassDefOffset: markAttachOff,
            markGlyphSetsDefOffset: markSetsOff,
            itemVarStoreOffset: itemVarOff,
        };
    }

    /// Resolve the optional `GlyphClassDef` `ClassDef` table.
    pub fn glyphClassDef(): ClassDef?! {
        if (sub := try _.data.resolveNullableOffset16(_.glyphClassDefOffset)) {
            return try ClassDef.read(sub);
        }
        return null;
    }

    /// Resolve the optional `AttachList` table.
    pub fn attachList(): AttachList?! {
        if (sub := try _.data.resolveNullableOffset16(_.attachListOffset)) {
            return try AttachList.read(sub);
        }
        return null;
    }

    /// Resolve the optional `LigCaretList` table.
    pub fn ligCaretList(): LigCaretList?! {
        if (sub := try _.data.resolveNullableOffset16(_.ligCaretListOffset)) {
            return try LigCaretList.read(sub);
        }
        return null;
    }

    /// Resolve the optional `MarkAttachClassDef` `ClassDef` table.
    pub fn markAttachClassDef(): ClassDef?! {
        if (sub := try _.data.resolveNullableOffset16(_.markAttachClassDefOffset)) {
            return try ClassDef.read(sub);
        }
        return null;
    }

    /// Resolve the optional `MarkGlyphSets` table (present in GDEF v1.2+).
    pub fn markGlyphSetsDef(): MarkGlyphSets?! {
        if (_.version.minor < 2) {
            return null;
        }
        if (sub := try _.data.resolveNullableOffset16(_.markGlyphSetsDefOffset)) {
            return try MarkGlyphSets.read(sub);
        }
        return null;
    }

    /// Resolve the raw `ItemVariationStore` bytes (present in GDEF v1.3+).
    pub fn itemVarStoreData(): FontData?! {
        if (_.version.minor < 3) {
            return null;
        }
        return _.data.resolveNullableOffset32(_.itemVarStoreOffset);
    }

    /// Return the `GlyphClassDef` classification for `gid` (`Unassigned` if absent).
    pub fn glyphClass(gid: GlyphId16): GlyphClassDef {
        if (cd := _.glyphClassDef() catch return GlyphClassDef.Unassigned) {
            return glyphClassFromU16(cd.get(gid));
        }
        return GlyphClassDef.Unassigned;
    }

    /// Convenience glyph class lookup taking a raw `u16` glyph ID.
    pub fn glyphClassU16(gid: u16): GlyphClassDef {
        return _.glyphClass(GlyphId16.new(gid));
    }

    pub fn isBase(gid: GlyphId16): bool {
        return _.glyphClass(gid) == GlyphClassDef.Base;
    }

    pub fn isLigature(gid: GlyphId16): bool {
        return _.glyphClass(gid) == GlyphClassDef.Ligature;
    }

    pub fn isMark(gid: GlyphId16): bool {
        return _.glyphClass(gid) == GlyphClassDef.Mark;
    }

    pub fn isComponent(gid: GlyphId16): bool {
        return _.glyphClass(gid) == GlyphClassDef.Component;
    }

    /// Return the mark attachment class for `gid` (0 if unassigned or table absent).
    pub fn markAttachmentClass(gid: GlyphId16): u16 {
        if (cd := _.markAttachClassDef() catch return 0) {
            return cd.get(gid);
        }
        return 0;
    }

    /// Returns `true` if `gid` belongs to mark glyph filtering set `setIndex`.
    pub fn isMarkInSet(setIndex: u16, gid: GlyphId16): bool {
        if (mgs := _.markGlyphSetsDef() catch return false) {
            return mgs.contains(setIndex, gid);
        }
        return false;
    }

    /// Evaluate standard OpenType lookup filtering (`LookupFlag` + optional `markFilteringSet`).
    /// Returns `true` if `gid` should be skipped during lookup matching.
    pub fn shouldSkipGlyph(gid: GlyphId16, flag: LookupFlag, markFilteringSet: u16?): bool {
        const cls = _.glyphClass(gid);
        switch (cls) {
            GlyphClassDef.Base => {
                if (flag.ignoreBaseGlyphs()) return true;
            },
            GlyphClassDef.Ligature => {
                if (flag.ignoreLigatures()) return true;
            },
            GlyphClassDef.Mark => {
                if (flag.ignoreMarks()) return true;
                const attachType = flag.markAttachmentType();
                if (attachType != 0) {
                    const glyphAttach = _.markAttachmentClass(gid);
                    if (glyphAttach != @as(u16, attachType)) {
                        return true;
                    }
                }
                if (flag.useMarkFilteringSet()) {
                    if (setIdx := markFilteringSet) {
                        if (!_.isMarkInSet(setIdx, gid)) {
                            return true;
                        }
                    }
                }
            },
            GlyphClassDef.Component => {},
            GlyphClassDef.Unassigned => {},
        }
        return false;
    }

    /// Look up attachment contour points for `gid`, if present in `AttachList`.
    pub fn attachPointForGlyph(gid: GlyphId16): AttachPoint?! {
        if (al := try _.attachList()) {
            return al.attachPointForGlyph(gid);
        }
        return null;
    }

    /// Look up ligature caret positions for `gid`, if present in `LigCaretList`.
    pub fn ligGlyphForGlyph(gid: GlyphId16): LigGlyph?! {
        if (lcl := try _.ligCaretList()) {
            return lcl.ligGlyphForGlyph(gid);
        }
        return null;
    }

    /// Compute a lightweight summary of which subtables are populated in this `GDEF` table.
    pub fn summary(): GdefSummary {
        let mgsCount: u16 = 0;
        if (mgs := _.markGlyphSetsDef() catch null) {
            mgsCount = mgs.markGlyphSetCount;
        }
        return GdefSummary {
            version: _.version,
            hasGlyphClassDef: !_.glyphClassDefOffset.isNull(),
            hasAttachList: !_.attachListOffset.isNull(),
            hasLigCaretList: !_.ligCaretListOffset.isNull(),
            hasMarkAttachClassDef: !_.markAttachClassDefOffset.isNull(),
            hasMarkGlyphSets: _.version.minor >= 2 && !_.markGlyphSetsDefOffset.isNull(),
            hasItemVarStore: _.version.minor >= 3 && !_.itemVarStoreOffset.isNull(),
            markGlyphSetCount: mgsCount,
        };
    }
}

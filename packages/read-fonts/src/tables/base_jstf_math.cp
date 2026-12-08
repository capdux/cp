// OpenType `BASE` (Baseline), `JSTF` (Justification), and `MATH` (Mathematical Typesetting) tables.
//
// Ported from `read_fonts::tables::{base, jstf, math}` (crates.io/read-fonts@0.47.0):
// - BASE: `Base`, `BaseAxis`, `BaseTagList`, `BaseScriptList`, `BaseScriptRecord`, `BaseScript`,
//         `BaseLangSysRecord`, `BaseValues`, `MinMax`, `FeatMinMaxRecord`, `BaseCoord` (Format 1..3)
// - JSTF: `Jstf`, `JstfScriptRecord`, `JstfScript`, `JstfLangSysRecord`, `JstfLangSys`,
//         `JstfPriority`, `JstfModList`, `ExtenderGlyphList`
// - MATH: `Math`, `MathConstants`, `MathGlyphInfo`, `MathVariants`, `MathValueRecord`,
//         `MathItalicsCorrectionInfo`, `MathTopAccentAttachment`, `MathKernInfo`, `MathKernInfoRecord`,
//         `MathKern`, `MathGlyphConstruction`, `GlyphVariantRecord`, `GlyphAssembly`, `GlyphPartRecord`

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
    DeviceOrVariationIndex,
} from "./layout_common.cp";

// ============================================================================
// PART 1: OpenType `BASE` (Baseline) Table
// ============================================================================

/// Format discriminant for `BaseCoord` tables.
pub enum BaseCoordFormat {
    Format1,
    Format2,
    Format3,
}

/// `BaseCoord` Format 1: design units coordinate only.
pub struct BaseCoordFormat1 {
    pub coordinate: i16;

    pub static fn read(data: FontData): BaseCoordFormat1! {
        if ((try data.readU16(0)) != 1) return ReadError.InvalidFormat;
        return BaseCoordFormat1 { coordinate: try data.readI16(2) };
    }
}

/// `BaseCoord` Format 2: coordinate plus reference glyph and contour point.
pub struct BaseCoordFormat2 {
    pub coordinate: i16;
    pub referenceGlyph: GlyphId16;
    pub baseCoordPoint: u16;

    pub static fn read(data: FontData): BaseCoordFormat2! {
        if ((try data.readU16(0)) != 2) return ReadError.InvalidFormat;
        return BaseCoordFormat2 {
            coordinate: try data.readI16(2),
            referenceGlyph: try data.readGlyphId16(4),
            baseCoordPoint: try data.readU16(6),
        };
    }
}

/// `BaseCoord` Format 3: coordinate plus `DeviceTable` or `VariationIndex`.
pub struct BaseCoordFormat3 {
    pub data: FontData;
    pub coordinate: i16;
    pub deviceOffset: Offset16;

    pub static fn read(data: FontData): BaseCoordFormat3! {
        if ((try data.readU16(0)) != 3) return ReadError.InvalidFormat;
        return BaseCoordFormat3 {
            data: data,
            coordinate: try data.readI16(2),
            deviceOffset: try data.readOffset16(4),
        };
    }

    pub fn device(): DeviceOrVariationIndex?! {
        if (sub := try _.data.resolveNullableOffset16(_.deviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }
}

/// Unified `BaseCoord` table supporting Formats 1, 2, and 3.
pub struct BaseCoord {
    pub data: FontData;
    pub format: BaseCoordFormat;
    pub coordinate: i16;
    pub referenceGlyphVal: GlyphId16?;
    pub baseCoordPointVal: u16?;
    pub deviceOffsetVal: Offset16;

    pub static fn read(data: FontData): BaseCoord! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            const f1 = try BaseCoordFormat1.read(data);
            return BaseCoord {
                data: data,
                format: BaseCoordFormat.Format1,
                coordinate: f1.coordinate,
                referenceGlyphVal: null,
                baseCoordPointVal: null,
                deviceOffsetVal: Offset16.NULL,
            };
        } else if (fmt == 2) {
            const f2 = try BaseCoordFormat2.read(data);
            return BaseCoord {
                data: data,
                format: BaseCoordFormat.Format2,
                coordinate: f2.coordinate,
                referenceGlyphVal: f2.referenceGlyph,
                baseCoordPointVal: f2.baseCoordPoint,
                deviceOffsetVal: Offset16.NULL,
            };
        } else if (fmt == 3) {
            const f3 = try BaseCoordFormat3.read(data);
            return BaseCoord {
                data: data,
                format: BaseCoordFormat.Format3,
                coordinate: f3.coordinate,
                referenceGlyphVal: null,
                baseCoordPointVal: null,
                deviceOffsetVal: f3.deviceOffset,
            };
        }
        return ReadError.InvalidFormat;
    }

    pub fn referenceGlyph(): GlyphId16? { return _.referenceGlyphVal; }
    pub fn baseCoordPoint(): u16? { return _.baseCoordPointVal; }

    pub fn device(): DeviceOrVariationIndex?! {
        if (_.format != BaseCoordFormat.Format3) return null;
        if (sub := try _.data.resolveNullableOffset16(_.deviceOffsetVal)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }
}

/// Feature-specific min/max extent override inside `MinMax`.
pub struct FeatMinMaxRecord {
    pub featureTableTag: Tag;
    pub minCoordOffset: Offset16;
    pub maxCoordOffset: Offset16;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): FeatMinMaxRecord! {
        return FeatMinMaxRecord {
            featureTableTag: try data.readTag(offset),
            minCoordOffset: try data.readOffset16(offset + 4),
            maxCoordOffset: try data.readOffset16(offset + 6),
        };
    }

    pub fn minCoord(minMaxData: FontData): BaseCoord?! {
        if (sub := try minMaxData.resolveNullableOffset16(_.minCoordOffset)) {
            return try BaseCoord.read(sub);
        }
        return null;
    }

    pub fn maxCoord(minMaxData: FontData): BaseCoord?! {
        if (sub := try minMaxData.resolveNullableOffset16(_.maxCoordOffset)) {
            return try BaseCoord.read(sub);
        }
        return null;
    }
}

/// `MinMax` table specifying minimum and maximum extent coordinates for a script/langsys.
pub struct MinMax {
    pub data: FontData;
    pub minCoordOffset: Offset16;
    pub maxCoordOffset: Offset16;
    pub featMinMaxCount: u16;

    pub static fn read(data: FontData): MinMax! {
        const minOff = try data.readOffset16(0);
        const maxOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * FeatMinMaxRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MinMax {
            data: data,
            minCoordOffset: minOff,
            maxCoordOffset: maxOff,
            featMinMaxCount: count,
        };
    }

    pub fn minCoord(): BaseCoord?! {
        if (sub := try _.data.resolveNullableOffset16(_.minCoordOffset)) {
            return try BaseCoord.read(sub);
        }
        return null;
    }

    pub fn maxCoord(): BaseCoord?! {
        if (sub := try _.data.resolveNullableOffset16(_.maxCoordOffset)) {
            return try BaseCoord.read(sub);
        }
        return null;
    }

    pub fn getFeatRecord(index: usize): FeatMinMaxRecord! {
        if (index >= @as(usize, _.featMinMaxCount)) return ReadError.OutOfBounds;
        return FeatMinMaxRecord.read(_.data, 6 + index * FeatMinMaxRecord.BYTE_LEN);
    }

    pub fn findFeatRecord(tag: Tag): FeatMinMaxRecord?! {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.featMinMaxCount)) {
            const rec = try _.getFeatRecord(i);
            if (rec.featureTableTag.toU32() == target) return rec;
            i += 1;
        }
        return null;
    }
}

/// `BaseValues` table listing default baseline index and baseline `BaseCoord` tables.
pub struct BaseValues {
    pub data: FontData;
    pub defaultBaselineIndex: u16;
    pub baseCoordCount: u16;

    pub static fn read(data: FontData): BaseValues! {
        const defIdx = try data.readU16(0);
        const count = try data.readU16(2);
        if (4 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return BaseValues {
            data: data,
            defaultBaselineIndex: defIdx,
            baseCoordCount: count,
        };
    }

    pub fn len(): usize { return @as(usize, _.baseCoordCount); }

    pub fn getBaseCoord(index: usize): BaseCoord! {
        const offsets = try Offset16Array.new(_.data, 4, @as(usize, _.baseCoordCount));
        return BaseCoord.read(try offsets.resolve(index));
    }

    pub fn defaultBaseCoord(): BaseCoord! {
        return _.getBaseCoord(@as(usize, _.defaultBaselineIndex));
    }
}

/// Language-system-specific `MinMax` record inside `BaseScript`.
pub struct BaseLangSysRecord {
    pub baseLangSysTag: Tag;
    pub minMaxOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): BaseLangSysRecord! {
        return BaseLangSysRecord {
            baseLangSysTag: try data.readTag(offset),
            minMaxOffset: try data.readOffset16(offset + 4),
        };
    }

    pub fn resolve(baseScriptData: FontData): MinMax! {
        return MinMax.read(try baseScriptData.resolveOffset16(_.minMaxOffset));
    }
}

/// `BaseScript` table holding baseline values and language-specific `MinMax` tables.
pub struct BaseScript {
    pub data: FontData;
    pub baseValuesOffset: Offset16;
    pub defaultMinMaxOffset: Offset16;
    pub baseLangSysCount: u16;

    pub static fn read(data: FontData): BaseScript! {
        const bvOff = try data.readOffset16(0);
        const mmOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * BaseLangSysRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return BaseScript {
            data: data,
            baseValuesOffset: bvOff,
            defaultMinMaxOffset: mmOff,
            baseLangSysCount: count,
        };
    }

    pub fn baseValues(): BaseValues?! {
        if (sub := try _.data.resolveNullableOffset16(_.baseValuesOffset)) {
            return try BaseValues.read(sub);
        }
        return null;
    }

    pub fn defaultMinMax(): MinMax?! {
        if (sub := try _.data.resolveNullableOffset16(_.defaultMinMaxOffset)) {
            return try MinMax.read(sub);
        }
        return null;
    }

    pub fn getLangSysRecord(index: usize): BaseLangSysRecord! {
        if (index >= @as(usize, _.baseLangSysCount)) return ReadError.OutOfBounds;
        return BaseLangSysRecord.read(_.data, 6 + index * BaseLangSysRecord.BYTE_LEN);
    }

    pub fn findMinMax(langSysTag: Tag): MinMax?! {
        const target = langSysTag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.baseLangSysCount)) {
            const rec = try _.getLangSysRecord(i);
            if (rec.baseLangSysTag.toU32() == target) {
                return try rec.resolve(_.data);
            }
            i += 1;
        }
        return _.defaultMinMax();
    }
}

/// Entry in `BaseScriptList` mapping a script tag to a `BaseScript` table.
pub struct BaseScriptRecord {
    pub baseScriptTag: Tag;
    pub baseScriptOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): BaseScriptRecord! {
        return BaseScriptRecord {
            baseScriptTag: try data.readTag(offset),
            baseScriptOffset: try data.readOffset16(offset + 4),
        };
    }

    pub fn resolve(listData: FontData): BaseScript! {
        return BaseScript.read(try listData.resolveOffset16(_.baseScriptOffset));
    }
}

/// `BaseScriptList` table containing sorted `BaseScriptRecord`s.
pub struct BaseScriptList {
    pub data: FontData;
    pub baseScriptCount: u16;

    pub static fn read(data: FontData): BaseScriptList! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * BaseScriptRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return BaseScriptList { data: data, baseScriptCount: count };
    }

    pub fn len(): usize { return @as(usize, _.baseScriptCount); }

    pub fn getRecord(index: usize): BaseScriptRecord! {
        if (index >= @as(usize, _.baseScriptCount)) return ReadError.OutOfBounds;
        return BaseScriptRecord.read(_.data, 2 + index * BaseScriptRecord.BYTE_LEN);
    }

    pub fn getBaseScript(index: usize): BaseScript! {
        const rec = try _.getRecord(index);
        return rec.resolve(_.data);
    }

    pub fn findBaseScript(tag: Tag): BaseScript?! {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.baseScriptCount)) {
            const rec = try _.getRecord(i);
            if (rec.baseScriptTag.toU32() == target) {
                return try rec.resolve(_.data);
            }
            i += 1;
        }
        return null;
    }
}

/// `BaseTagList` table listing supported baseline tags (e.g. `romn`, `ideo`, `hang`).
pub struct BaseTagList {
    pub data: FontData;
    pub baseTagCount: u16;

    pub static fn read(data: FontData): BaseTagList! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 4 > data.len()) return ReadError.OutOfBounds;
        return BaseTagList { data: data, baseTagCount: count };
    }

    pub fn len(): usize { return @as(usize, _.baseTagCount); }

    pub fn baselineTags(): TagArray! {
        return TagArray.new(_.data, 2, @as(usize, _.baseTagCount));
    }

    pub fn getTag(index: usize): Tag? {
        if (index >= @as(usize, _.baseTagCount)) return null;
        return _.data.readTag(2 + index * 4) catch return null;
    }

    pub fn findTagIndex(tag: Tag): usize? {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.baseTagCount)) {
            const t = _.getTag(i) orelse return null;
            if (t.toU32() == target) return i;
            i += 1;
        }
        return null;
    }
}

/// `BaseAxis` table defining horizontal or vertical baseline tags and scripts.
pub struct BaseAxis {
    pub data: FontData;
    pub baseTagListOffset: Offset16;
    pub baseScriptListOffset: Offset16;

    pub static fn read(data: FontData): BaseAxis! {
        return BaseAxis {
            data: data,
            baseTagListOffset: try data.readOffset16(0),
            baseScriptListOffset: try data.readOffset16(2),
        };
    }

    pub fn baseTagList(): BaseTagList?! {
        if (sub := try _.data.resolveNullableOffset16(_.baseTagListOffset)) {
            return try BaseTagList.read(sub);
        }
        return null;
    }

    pub fn baseScriptList(): BaseScriptList! {
        return BaseScriptList.read(try _.data.resolveOffset16(_.baseScriptListOffset));
    }
}

/// Top-level OpenType `BASE` (Baseline) table reader (v1.0 and v1.1).
pub struct Base {
    pub data: FontData;
    pub version: MajorMinor;
    pub horizAxisOffset: Offset16;
    pub vertAxisOffset: Offset16;
    pub itemVarStoreOffset: Offset32;

    pub static fn read(data: FontData): Base! {
        if (data.len() < 8) return ReadError.OutOfBounds;
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) return ReadError.InvalidVersion;
        const hOff = try data.readOffset16(4);
        const vOff = try data.readOffset16(6);
        let ivsOff = Offset32.NULL;
        if (ver.minor >= 1) {
            if (data.len() < 12) return ReadError.OutOfBounds;
            ivsOff = try data.readOffset32(8);
        }
        return Base {
            data: data,
            version: ver,
            horizAxisOffset: hOff,
            vertAxisOffset: vOff,
            itemVarStoreOffset: ivsOff,
        };
    }

    pub fn horizAxis(): BaseAxis?! {
        if (sub := try _.data.resolveNullableOffset16(_.horizAxisOffset)) {
            return try BaseAxis.read(sub);
        }
        return null;
    }

    pub fn vertAxis(): BaseAxis?! {
        if (sub := try _.data.resolveNullableOffset16(_.vertAxisOffset)) {
            return try BaseAxis.read(sub);
        }
        return null;
    }

    pub fn itemVarStoreData(): FontData?! {
        if (_.version.minor < 1) return null;
        return _.data.resolveNullableOffset32(_.itemVarStoreOffset);
    }
}

// ============================================================================
// PART 2: OpenType `JSTF` (Justification) Table
// ============================================================================

/// List of GSUB or GPOS lookup indices to enable or disable during justification.
pub struct JstfModList {
    pub data: FontData;
    pub lookupCount: u16;

    pub static fn read(data: FontData): JstfModList! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return JstfModList { data: data, lookupCount: count };
    }

    pub fn len(): usize { return @as(usize, _.lookupCount); }

    pub fn lookupIndices(): U16Array! {
        return U16Array.new(_.data, 2, @as(usize, _.lookupCount));
    }

    pub fn getLookupIndex(index: usize): u16? {
        if (index >= @as(usize, _.lookupCount)) return null;
        return _.data.readU16(2 + index * 2) catch return null;
    }
}

/// List of extender glyph IDs (such as Arabic kashida) for a `JstfScript`.
pub struct ExtenderGlyphList {
    pub data: FontData;
    pub glyphCount: u16;

    pub static fn read(data: FontData): ExtenderGlyphList! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return ExtenderGlyphList { data: data, glyphCount: count };
    }

    pub fn len(): usize { return @as(usize, _.glyphCount); }

    pub fn extenderGlyphs(): GlyphId16Array! {
        return GlyphId16Array.new(_.data, 2, @as(usize, _.glyphCount));
    }

    pub fn getGlyph(index: usize): GlyphId16? {
        if (index >= @as(usize, _.glyphCount)) return null;
        return _.data.readGlyphId16(2 + index * 2) catch return null;
    }
}

/// `JstfPriority` table specifying shrinkage and extension lookup modifications.
pub struct JstfPriority {
    pub data: FontData;
    pub shrinkageEnableGsubOffset: Offset16;
    pub shrinkageDisableGsubOffset: Offset16;
    pub shrinkageEnableGposOffset: Offset16;
    pub shrinkageDisableGposOffset: Offset16;
    pub shrinkageJstfMaxOffset: Offset16;
    pub extensionEnableGsubOffset: Offset16;
    pub extensionDisableGsubOffset: Offset16;
    pub extensionEnableGposOffset: Offset16;
    pub extensionDisableGposOffset: Offset16;
    pub extensionJstfMaxOffset: Offset16;

    pub const BYTE_LEN: usize = 20;

    pub static fn read(data: FontData): JstfPriority! {
        if (data.len() < JstfPriority.BYTE_LEN) return ReadError.OutOfBounds;
        return JstfPriority {
            data: data,
            shrinkageEnableGsubOffset: try data.readOffset16(0),
            shrinkageDisableGsubOffset: try data.readOffset16(2),
            shrinkageEnableGposOffset: try data.readOffset16(4),
            shrinkageDisableGposOffset: try data.readOffset16(6),
            shrinkageJstfMaxOffset: try data.readOffset16(8),
            extensionEnableGsubOffset: try data.readOffset16(10),
            extensionDisableGsubOffset: try data.readOffset16(12),
            extensionEnableGposOffset: try data.readOffset16(14),
            extensionDisableGposOffset: try data.readOffset16(16),
            extensionJstfMaxOffset: try data.readOffset16(18),
        };
    }

    pub fn shrinkageEnableGsub(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.shrinkageEnableGsubOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn shrinkageDisableGsub(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.shrinkageDisableGsubOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn shrinkageEnableGpos(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.shrinkageEnableGposOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn shrinkageDisableGpos(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.shrinkageDisableGposOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn shrinkageJstfMaxData(): FontData?! {
        return _.data.resolveNullableOffset16(_.shrinkageJstfMaxOffset);
    }

    pub fn extensionEnableGsub(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.extensionEnableGsubOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn extensionDisableGsub(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.extensionDisableGsubOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn extensionEnableGpos(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.extensionEnableGposOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn extensionDisableGpos(): JstfModList?! {
        if (sub := try _.data.resolveNullableOffset16(_.extensionDisableGposOffset)) {
            return try JstfModList.read(sub);
        }
        return null;
    }

    pub fn extensionJstfMaxData(): FontData?! {
        return _.data.resolveNullableOffset16(_.extensionJstfMaxOffset);
    }
}

/// `JstfLangSys` table containing ordered `JstfPriority` levels.
pub struct JstfLangSys {
    pub data: FontData;
    pub priorityCount: u16;

    pub static fn read(data: FontData): JstfLangSys! {
        const count = try data.readU16(0);
        if (2 + @as(usize, count) * 2 > data.len()) return ReadError.OutOfBounds;
        return JstfLangSys { data: data, priorityCount: count };
    }

    pub fn len(): usize { return @as(usize, _.priorityCount); }

    pub fn getPriority(index: usize): JstfPriority! {
        const offsets = try Offset16Array.new(_.data, 2, @as(usize, _.priorityCount));
        return JstfPriority.read(try offsets.resolve(index));
    }
}

/// Language system record inside `JstfScript`.
pub struct JstfLangSysRecord {
    pub jstfLangSysTag: Tag;
    pub jstfLangSysOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): JstfLangSysRecord! {
        return JstfLangSysRecord {
            jstfLangSysTag: try data.readTag(offset),
            jstfLangSysOffset: try data.readOffset16(offset + 4),
        };
    }

    pub fn resolve(scriptData: FontData): JstfLangSys! {
        return JstfLangSys.read(try scriptData.resolveOffset16(_.jstfLangSysOffset));
    }
}

/// `JstfScript` table containing extender glyphs and language-specific justification rules.
pub struct JstfScript {
    pub data: FontData;
    pub extenderGlyphOffset: Offset16;
    pub defJstfLangSysOffset: Offset16;
    pub jstfLangSysCount: u16;

    pub static fn read(data: FontData): JstfScript! {
        const extOff = try data.readOffset16(0);
        const defOff = try data.readOffset16(2);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * JstfLangSysRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return JstfScript {
            data: data,
            extenderGlyphOffset: extOff,
            defJstfLangSysOffset: defOff,
            jstfLangSysCount: count,
        };
    }

    pub fn extenderGlyphs(): ExtenderGlyphList?! {
        if (sub := try _.data.resolveNullableOffset16(_.extenderGlyphOffset)) {
            return try ExtenderGlyphList.read(sub);
        }
        return null;
    }

    pub fn defaultLangSys(): JstfLangSys?! {
        if (sub := try _.data.resolveNullableOffset16(_.defJstfLangSysOffset)) {
            return try JstfLangSys.read(sub);
        }
        return null;
    }

    pub fn getLangSysRecord(index: usize): JstfLangSysRecord! {
        if (index >= @as(usize, _.jstfLangSysCount)) return ReadError.OutOfBounds;
        return JstfLangSysRecord.read(_.data, 6 + index * JstfLangSysRecord.BYTE_LEN);
    }

    pub fn findLangSys(tag: Tag): JstfLangSys?! {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.jstfLangSysCount)) {
            const rec = try _.getLangSysRecord(i);
            if (rec.jstfLangSysTag.toU32() == target) {
                return try rec.resolve(_.data);
            }
            i += 1;
        }
        return _.defaultLangSys();
    }
}

/// Script record inside the top-level `Jstf` table.
pub struct JstfScriptRecord {
    pub jstfScriptTag: Tag;
    pub jstfScriptOffset: Offset16;

    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): JstfScriptRecord! {
        return JstfScriptRecord {
            jstfScriptTag: try data.readTag(offset),
            jstfScriptOffset: try data.readOffset16(offset + 4),
        };
    }

    pub fn resolve(jstfData: FontData): JstfScript! {
        return JstfScript.read(try jstfData.resolveOffset16(_.jstfScriptOffset));
    }
}

/// Top-level OpenType `JSTF` (Justification) table reader.
pub struct Jstf {
    pub data: FontData;
    pub version: MajorMinor;
    pub jstfScriptCount: u16;

    pub static fn read(data: FontData): Jstf! {
        if (data.len() < 6) return ReadError.OutOfBounds;
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) return ReadError.InvalidVersion;
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * JstfScriptRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Jstf {
            data: data,
            version: ver,
            jstfScriptCount: count,
        };
    }

    pub fn len(): usize { return @as(usize, _.jstfScriptCount); }

    pub fn getRecord(index: usize): JstfScriptRecord! {
        if (index >= @as(usize, _.jstfScriptCount)) return ReadError.OutOfBounds;
        return JstfScriptRecord.read(_.data, 6 + index * JstfScriptRecord.BYTE_LEN);
    }

    pub fn getScript(index: usize): JstfScript! {
        const rec = try _.getRecord(index);
        return rec.resolve(_.data);
    }

    pub fn findScript(tag: Tag): JstfScript?! {
        const target = tag.toU32();
        let i: usize = 0;
        while (i < @as(usize, _.jstfScriptCount)) {
            const rec = try _.getRecord(i);
            if (rec.jstfScriptTag.toU32() == target) {
                return try rec.resolve(_.data);
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// PART 3: OpenType `MATH` (Mathematical Typesetting) Table
// ============================================================================

/// `MathValueRecord`: signed design-unit value paired with an optional `DeviceOrVariationIndex`.
pub struct MathValueRecord {
    pub value: FWord;
    pub deviceOffset: Offset16;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): MathValueRecord! {
        return MathValueRecord {
            value: try data.readFWord(offset),
            deviceOffset: try data.readOffset16(offset + 2),
        };
    }

    pub fn valueI16(): i16 {
        return _.value.toI16();
    }

    pub fn resolveDevice(parentData: FontData): DeviceOrVariationIndex?! {
        if (sub := try parentData.resolveNullableOffset16(_.deviceOffset)) {
            return try DeviceOrVariationIndex.read(sub);
        }
        return null;
    }
}

/// `MathConstants` table containing all 56 OpenType MATH layout parameters.
pub struct MathConstants {
    pub data: FontData;

    pub const BYTE_LEN: usize = 214;

    pub static fn read(data: FontData): MathConstants! {
        if (data.len() < MathConstants.BYTE_LEN) return ReadError.OutOfBounds;
        return MathConstants { data: data };
    }

    pub fn scriptPercentScaleDown(): i16! { return _.data.readI16(0); }
    pub fn scriptScriptPercentScaleDown(): i16! { return _.data.readI16(2); }
    pub fn delimitedSubFormulaMinHeight(): UfWord! { return _.data.readUfWord(4); }
    pub fn displayOperatorMinHeight(): UfWord! { return _.data.readUfWord(6); }

    pub fn mathLeading(): MathValueRecord! { return MathValueRecord.read(_.data, 8); }
    pub fn axisHeight(): MathValueRecord! { return MathValueRecord.read(_.data, 12); }
    pub fn accentBaseHeight(): MathValueRecord! { return MathValueRecord.read(_.data, 16); }
    pub fn flattenedAccentBaseHeight(): MathValueRecord! { return MathValueRecord.read(_.data, 20); }
    pub fn subscriptShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 24); }
    pub fn subscriptTopMax(): MathValueRecord! { return MathValueRecord.read(_.data, 28); }
    pub fn subscriptBaselineDropMin(): MathValueRecord! { return MathValueRecord.read(_.data, 32); }
    pub fn superscriptShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 36); }
    pub fn superscriptShiftUpCramped(): MathValueRecord! { return MathValueRecord.read(_.data, 40); }
    pub fn superscriptBottomMin(): MathValueRecord! { return MathValueRecord.read(_.data, 44); }
    pub fn superscriptBaselineDropMax(): MathValueRecord! { return MathValueRecord.read(_.data, 48); }
    pub fn subSuperscriptGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 52); }
    pub fn superscriptBottomMaxWithSubscript(): MathValueRecord! { return MathValueRecord.read(_.data, 56); }
    pub fn spaceAfterScript(): MathValueRecord! { return MathValueRecord.read(_.data, 60); }
    pub fn upperLimitGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 64); }
    pub fn upperLimitBaselineRiseMin(): MathValueRecord! { return MathValueRecord.read(_.data, 68); }
    pub fn lowerLimitGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 72); }
    pub fn lowerLimitBaselineDropMin(): MathValueRecord! { return MathValueRecord.read(_.data, 76); }
    pub fn stackTopShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 80); }
    pub fn stackTopDisplayStyleShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 84); }
    pub fn stackBottomShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 88); }
    pub fn stackBottomDisplayStyleShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 92); }
    pub fn stackGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 96); }
    pub fn stackDisplayStyleGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 100); }
    pub fn stretchStackTopShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 104); }
    pub fn stretchStackBottomShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 108); }
    pub fn stretchStackGapAboveMin(): MathValueRecord! { return MathValueRecord.read(_.data, 112); }
    pub fn stretchStackGapBelowMin(): MathValueRecord! { return MathValueRecord.read(_.data, 116); }
    pub fn fractionNumeratorShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 120); }
    pub fn fractionNumeratorDisplayStyleShiftUp(): MathValueRecord! { return MathValueRecord.read(_.data, 124); }
    pub fn fractionDenominatorShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 128); }
    pub fn fractionDenominatorDisplayStyleShiftDown(): MathValueRecord! { return MathValueRecord.read(_.data, 132); }
    pub fn fractionNumeratorGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 136); }
    pub fn fractionNumDisplayStyleGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 140); }
    pub fn fractionRuleThickness(): MathValueRecord! { return MathValueRecord.read(_.data, 144); }
    pub fn fractionDenominatorGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 148); }
    pub fn fractionDenomDisplayStyleGapMin(): MathValueRecord! { return MathValueRecord.read(_.data, 152); }
    pub fn skewedFractionHorizontalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 156); }
    pub fn skewedFractionVerticalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 160); }
    pub fn overbarVerticalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 164); }
    pub fn overbarRuleThickness(): MathValueRecord! { return MathValueRecord.read(_.data, 168); }
    pub fn overbarExtraAscender(): MathValueRecord! { return MathValueRecord.read(_.data, 172); }
    pub fn underbarVerticalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 176); }
    pub fn underbarRuleThickness(): MathValueRecord! { return MathValueRecord.read(_.data, 180); }
    pub fn underbarExtraDescender(): MathValueRecord! { return MathValueRecord.read(_.data, 184); }
    pub fn radicalVerticalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 188); }
    pub fn radicalDisplayStyleVerticalGap(): MathValueRecord! { return MathValueRecord.read(_.data, 192); }
    pub fn radicalRuleThickness(): MathValueRecord! { return MathValueRecord.read(_.data, 196); }
    pub fn radicalExtraAscender(): MathValueRecord! { return MathValueRecord.read(_.data, 200); }
    pub fn radicalKernBeforeDegree(): MathValueRecord! { return MathValueRecord.read(_.data, 204); }
    pub fn radicalKernAfterDegree(): MathValueRecord! { return MathValueRecord.read(_.data, 208); }
    pub fn radicalDegreeBottomRaisePercent(): i16! { return _.data.readI16(212); }
}

/// `MathItalicsCorrectionInfo` table mapping covered glyphs to italic correction values.
pub struct MathItalicsCorrectionInfo {
    pub data: FontData;
    pub coverageOffset: Offset16;
    pub italicsCorrectionCount: u16;

    pub static fn read(data: FontData): MathItalicsCorrectionInfo! {
        const covOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        if (4 + @as(usize, count) * MathValueRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MathItalicsCorrectionInfo {
            data: data,
            coverageOffset: covOff,
            italicsCorrectionCount: count,
        };
    }

    pub fn coverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.coverageOffset));
    }

    pub fn getItalicsCorrection(index: usize): MathValueRecord! {
        if (index >= @as(usize, _.italicsCorrectionCount)) return ReadError.OutOfBounds;
        return MathValueRecord.read(_.data, 4 + index * MathValueRecord.BYTE_LEN);
    }

    pub fn italicsCorrectionForGlyph(gid: GlyphId16): MathValueRecord?! {
        const cov = try _.coverage();
        if (covIdx := cov.get(gid)) {
            return try _.getItalicsCorrection(@as(usize, covIdx));
        }
        return null;
    }
}

/// `MathTopAccentAttachment` table mapping covered glyphs to top accent X positions.
pub struct MathTopAccentAttachment {
    pub data: FontData;
    pub topAccentCoverageOffset: Offset16;
    pub topAccentAttachmentCount: u16;

    pub static fn read(data: FontData): MathTopAccentAttachment! {
        const covOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        if (4 + @as(usize, count) * MathValueRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MathTopAccentAttachment {
            data: data,
            topAccentCoverageOffset: covOff,
            topAccentAttachmentCount: count,
        };
    }

    pub fn topAccentCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.topAccentCoverageOffset));
    }

    pub fn getTopAccentAttachment(index: usize): MathValueRecord! {
        if (index >= @as(usize, _.topAccentAttachmentCount)) return ReadError.OutOfBounds;
        return MathValueRecord.read(_.data, 4 + index * MathValueRecord.BYTE_LEN);
    }

    pub fn topAccentForGlyph(gid: GlyphId16): MathValueRecord?! {
        const cov = try _.topAccentCoverage();
        if (covIdx := cov.get(gid)) {
            return try _.getTopAccentAttachment(@as(usize, covIdx));
        }
        return null;
    }
}

/// `MathKern` table storing piecewise-constant corner kerning heights and values.
pub struct MathKern {
    pub data: FontData;
    pub heightCount: u16;

    pub static fn read(data: FontData): MathKern! {
        const count = try data.readU16(0);
        const needed = 2 + @as(usize, count) * MathValueRecord.BYTE_LEN + (@as(usize, count) + 1) * MathValueRecord.BYTE_LEN;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return MathKern { data: data, heightCount: count };
    }

    pub fn correctionHeight(index: usize): MathValueRecord! {
        if (index >= @as(usize, _.heightCount)) return ReadError.OutOfBounds;
        return MathValueRecord.read(_.data, 2 + index * MathValueRecord.BYTE_LEN);
    }

    pub fn kernValue(index: usize): MathValueRecord! {
        if (index > @as(usize, _.heightCount)) return ReadError.OutOfBounds;
        const baseOff = 2 + @as(usize, _.heightCount) * MathValueRecord.BYTE_LEN;
        return MathValueRecord.read(_.data, baseOff + index * MathValueRecord.BYTE_LEN);
    }

    /// Evaluate the math kerning value at vertical `correctionHeight` (design units).
    pub fn kernAtHeight(height: i16): MathValueRecord! {
        let i: usize = 0;
        while (i < @as(usize, _.heightCount)) {
            const h = try _.correctionHeight(i);
            if (height < h.valueI16()) {
                return _.kernValue(i);
            }
            i += 1;
        }
        return _.kernValue(@as(usize, _.heightCount));
    }
}

/// Four-corner `MathKern` offset record inside `MathKernInfo`.
pub struct MathKernInfoRecord {
    pub topRightMathKernOffset: Offset16;
    pub topLeftMathKernOffset: Offset16;
    pub bottomRightMathKernOffset: Offset16;
    pub bottomLeftMathKernOffset: Offset16;

    pub const BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): MathKernInfoRecord! {
        return MathKernInfoRecord {
            topRightMathKernOffset: try data.readOffset16(offset),
            topLeftMathKernOffset: try data.readOffset16(offset + 2),
            bottomRightMathKernOffset: try data.readOffset16(offset + 4),
            bottomLeftMathKernOffset: try data.readOffset16(offset + 6),
        };
    }

    pub fn topRightMathKern(kernInfoData: FontData): MathKern?! {
        if (sub := try kernInfoData.resolveNullableOffset16(_.topRightMathKernOffset)) {
            return try MathKern.read(sub);
        }
        return null;
    }

    pub fn topLeftMathKern(kernInfoData: FontData): MathKern?! {
        if (sub := try kernInfoData.resolveNullableOffset16(_.topLeftMathKernOffset)) {
            return try MathKern.read(sub);
        }
        return null;
    }

    pub fn bottomRightMathKern(kernInfoData: FontData): MathKern?! {
        if (sub := try kernInfoData.resolveNullableOffset16(_.bottomRightMathKernOffset)) {
            return try MathKern.read(sub);
        }
        return null;
    }

    pub fn bottomLeftMathKern(kernInfoData: FontData): MathKern?! {
        if (sub := try kernInfoData.resolveNullableOffset16(_.bottomLeftMathKernOffset)) {
            return try MathKern.read(sub);
        }
        return null;
    }
}

/// `MathKernInfo` table mapping covered glyphs to four-corner `MathKernInfoRecord`s.
pub struct MathKernInfo {
    pub data: FontData;
    pub mathKernCoverageOffset: Offset16;
    pub mathKernCount: u16;

    pub static fn read(data: FontData): MathKernInfo! {
        const covOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        if (4 + @as(usize, count) * MathKernInfoRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MathKernInfo {
            data: data,
            mathKernCoverageOffset: covOff,
            mathKernCount: count,
        };
    }

    pub fn mathKernCoverage(): CoverageTable! {
        return CoverageTable.read(try _.data.resolveOffset16(_.mathKernCoverageOffset));
    }

    pub fn getRecord(index: usize): MathKernInfoRecord! {
        if (index >= @as(usize, _.mathKernCount)) return ReadError.OutOfBounds;
        return MathKernInfoRecord.read(_.data, 4 + index * MathKernInfoRecord.BYTE_LEN);
    }

    pub fn recordForGlyph(gid: GlyphId16): MathKernInfoRecord?! {
        const cov = try _.mathKernCoverage();
        if (covIdx := cov.get(gid)) {
            return try _.getRecord(@as(usize, covIdx));
        }
        return null;
    }
}

/// `MathGlyphInfo` table aggregating italics correction, top accent, extended shapes, and kerning.
pub struct MathGlyphInfo {
    pub data: FontData;
    pub mathItalicsCorrectionInfoOffset: Offset16;
    pub mathTopAccentAttachmentOffset: Offset16;
    pub extendedShapeCoverageOffset: Offset16;
    pub mathKernInfoOffset: Offset16;

    pub static fn read(data: FontData): MathGlyphInfo! {
        if (data.len() < 8) return ReadError.OutOfBounds;
        return MathGlyphInfo {
            data: data,
            mathItalicsCorrectionInfoOffset: try data.readOffset16(0),
            mathTopAccentAttachmentOffset: try data.readOffset16(2),
            extendedShapeCoverageOffset: try data.readOffset16(4),
            mathKernInfoOffset: try data.readOffset16(6),
        };
    }

    pub fn mathItalicsCorrectionInfo(): MathItalicsCorrectionInfo?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathItalicsCorrectionInfoOffset)) {
            return try MathItalicsCorrectionInfo.read(sub);
        }
        return null;
    }

    pub fn mathTopAccentAttachment(): MathTopAccentAttachment?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathTopAccentAttachmentOffset)) {
            return try MathTopAccentAttachment.read(sub);
        }
        return null;
    }

    pub fn extendedShapeCoverage(): CoverageTable?! {
        if (sub := try _.data.resolveNullableOffset16(_.extendedShapeCoverageOffset)) {
            return try CoverageTable.read(sub);
        }
        return null;
    }

    pub fn mathKernInfo(): MathKernInfo?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathKernInfoOffset)) {
            return try MathKernInfo.read(sub);
        }
        return null;
    }

    /// Returns `true` if `gid` is marked as an extended shape in `extendedShapeCoverage`.
    pub fn isExtendedShape(gid: GlyphId16): bool {
        if (cov := _.extendedShapeCoverage() catch return false) {
            return cov.contains(gid);
        }
        return false;
    }
}

/// Pre-designed size variant glyph inside `MathGlyphConstruction`.
pub struct GlyphVariantRecord {
    pub variantGlyph: GlyphId16;
    pub advanceMeasurement: UfWord;

    pub const BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): GlyphVariantRecord! {
        return GlyphVariantRecord {
            variantGlyph: try data.readGlyphId16(offset),
            advanceMeasurement: try data.readUfWord(offset + 2),
        };
    }
}

/// Component glyph part inside `GlyphAssembly` for extensible math operators/delimiters.
pub struct GlyphPartRecord {
    pub glyphId: GlyphId16;
    pub startConnectorLength: UfWord;
    pub endConnectorLength: UfWord;
    pub fullAdvance: UfWord;
    pub partFlags: u16;

    pub const EXTENDER_FLAG: u16 = 0x0001;
    pub const BYTE_LEN: usize = 10;

    pub static fn read(data: FontData, offset: usize): GlyphPartRecord! {
        return GlyphPartRecord {
            glyphId: try data.readGlyphId16(offset),
            startConnectorLength: try data.readUfWord(offset + 2),
            endConnectorLength: try data.readUfWord(offset + 4),
            fullAdvance: try data.readUfWord(offset + 6),
            partFlags: try data.readU16(offset + 8),
        };
    }

    /// Returns `true` if this part may be repeated to stretch the assembled glyph.
    pub fn isExtender(): bool {
        return (_.partFlags & GlyphPartRecord.EXTENDER_FLAG) != 0;
    }
}

/// `GlyphAssembly` table specifying how to assemble arbitrarily large math glyphs from parts.
pub struct GlyphAssembly {
    pub data: FontData;
    pub italicsCorrection: MathValueRecord;
    pub partCount: u16;

    pub static fn read(data: FontData): GlyphAssembly! {
        const ic = try MathValueRecord.read(data, 0);
        const count = try data.readU16(4);
        if (6 + @as(usize, count) * GlyphPartRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return GlyphAssembly {
            data: data,
            italicsCorrection: ic,
            partCount: count,
        };
    }

    pub fn len(): usize { return @as(usize, _.partCount); }

    pub fn getPart(index: usize): GlyphPartRecord! {
        if (index >= @as(usize, _.partCount)) return ReadError.OutOfBounds;
        return GlyphPartRecord.read(_.data, 6 + index * GlyphPartRecord.BYTE_LEN);
    }
}

/// `MathGlyphConstruction` table listing discrete size variants and an optional `GlyphAssembly`.
pub struct MathGlyphConstruction {
    pub data: FontData;
    pub glyphAssemblyOffset: Offset16;
    pub variantCount: u16;

    pub static fn read(data: FontData): MathGlyphConstruction! {
        const asmOff = try data.readOffset16(0);
        const count = try data.readU16(2);
        if (4 + @as(usize, count) * GlyphVariantRecord.BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return MathGlyphConstruction {
            data: data,
            glyphAssemblyOffset: asmOff,
            variantCount: count,
        };
    }

    pub fn len(): usize { return @as(usize, _.variantCount); }

    pub fn glyphAssembly(): GlyphAssembly?! {
        if (sub := try _.data.resolveNullableOffset16(_.glyphAssemblyOffset)) {
            return try GlyphAssembly.read(sub);
        }
        return null;
    }

    pub fn getVariant(index: usize): GlyphVariantRecord! {
        if (index >= @as(usize, _.variantCount)) return ReadError.OutOfBounds;
        return GlyphVariantRecord.read(_.data, 4 + index * GlyphVariantRecord.BYTE_LEN);
    }
}

/// `MathVariants` table defining vertical and horizontal glyph constructions.
pub struct MathVariants {
    pub data: FontData;
    pub minConnectorOverlap: UfWord;
    pub vertGlyphCoverageOffset: Offset16;
    pub horizGlyphCoverageOffset: Offset16;
    pub vertGlyphCount: u16;
    pub horizGlyphCount: u16;

    pub static fn read(data: FontData): MathVariants! {
        if (data.len() < 10) return ReadError.OutOfBounds;
        const minOverlap = try data.readUfWord(0);
        const vertCovOff = try data.readOffset16(2);
        const horizCovOff = try data.readOffset16(4);
        const vertCount = try data.readU16(6);
        const horizCount = try data.readU16(8);
        const needed = 10 + (@as(usize, vertCount) + @as(usize, horizCount)) * 2;
        if (needed > data.len()) return ReadError.OutOfBounds;
        return MathVariants {
            data: data,
            minConnectorOverlap: minOverlap,
            vertGlyphCoverageOffset: vertCovOff,
            horizGlyphCoverageOffset: horizCovOff,
            vertGlyphCount: vertCount,
            horizGlyphCount: horizCount,
        };
    }

    pub fn vertGlyphCoverage(): CoverageTable?! {
        if (sub := try _.data.resolveNullableOffset16(_.vertGlyphCoverageOffset)) {
            return try CoverageTable.read(sub);
        }
        return null;
    }

    pub fn horizGlyphCoverage(): CoverageTable?! {
        if (sub := try _.data.resolveNullableOffset16(_.horizGlyphCoverageOffset)) {
            return try CoverageTable.read(sub);
        }
        return null;
    }

    pub fn getVertGlyphConstruction(index: usize): MathGlyphConstruction! {
        const offsets = try Offset16Array.new(_.data, 10, @as(usize, _.vertGlyphCount));
        return MathGlyphConstruction.read(try offsets.resolve(index));
    }

    pub fn getHorizGlyphConstruction(index: usize): MathGlyphConstruction! {
        const off = 10 + @as(usize, _.vertGlyphCount) * 2;
        const offsets = try Offset16Array.new(_.data, off, @as(usize, _.horizGlyphCount));
        return MathGlyphConstruction.read(try offsets.resolve(index));
    }

    pub fn vertConstructionForGlyph(gid: GlyphId16): MathGlyphConstruction?! {
        if (cov := try _.vertGlyphCoverage()) {
            if (covIdx := cov.get(gid)) {
                return try _.getVertGlyphConstruction(@as(usize, covIdx));
            }
        }
        return null;
    }

    pub fn horizConstructionForGlyph(gid: GlyphId16): MathGlyphConstruction?! {
        if (cov := try _.horizGlyphCoverage()) {
            if (covIdx := cov.get(gid)) {
                return try _.getHorizGlyphConstruction(@as(usize, covIdx));
            }
        }
        return null;
    }
}

/// Top-level OpenType `MATH` (Mathematical Typesetting) table reader.
pub struct MathTable {
    pub data: FontData;
    pub version: MajorMinor;
    pub mathConstantsOffset: Offset16;
    pub mathGlyphInfoOffset: Offset16;
    pub mathVariantsOffset: Offset16;

    pub const HEADER_LEN: usize = 10;

    pub static fn read(data: FontData): MathTable! {
        if (data.len() < MathTable.HEADER_LEN) return ReadError.OutOfBounds;
        const ver = try data.readMajorMinor(0);
        if (ver.major != 1) return ReadError.InvalidVersion;
        return MathTable {
            data: data,
            version: ver,
            mathConstantsOffset: try data.readOffset16(4),
            mathGlyphInfoOffset: try data.readOffset16(6),
            mathVariantsOffset: try data.readOffset16(8),
        };
    }

    pub fn mathConstants(): MathConstants?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathConstantsOffset)) {
            return try MathConstants.read(sub);
        }
        return null;
    }

    pub fn mathGlyphInfo(): MathGlyphInfo?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathGlyphInfoOffset)) {
            return try MathGlyphInfo.read(sub);
        }
        return null;
    }

    pub fn mathVariants(): MathVariants?! {
        if (sub := try _.data.resolveNullableOffset16(_.mathVariantsOffset)) {
            return try MathVariants.read(sub);
        }
        return null;
    }
}

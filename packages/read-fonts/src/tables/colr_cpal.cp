// Color font tables: `CPAL` (Color Palette) and `COLR` (Color Table v0 & v1).
//
// Ported from `read_fonts::tables::{cpal, colr}` (crates.io/read-fonts@0.47.0).
// Supports CPAL v0/v1, COLRv0 layered glyphs, and all 32 COLRv1 Paint formats,
// ClipList/ClipBox (Format 1 & 2), ColorLine/VarColorLine, Affine2x3/VarAffine2x3,
// Extend modes, CompositeMode (Porter-Duff & separable/non-separable blend modes),
// and safe cycle/depth-limited paint graph inspection.

import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    GlyphId16Array,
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
    Uint24,
    Int24,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset24,
    Offset32,
    Version16Dot16,
    MajorMinor,
} from "../../../font-types/src/index.cp";

// ============================================================================
// CPAL — Color Palette Table
// ============================================================================

/// Special palette index in `COLR` indicating the current text foreground color.
pub const FOREGROUND_COLOR_INDEX: u16 = 0xFFFF;

/// Palette type flags defined in CPAL version 1 (`paletteTypesArray`).
pub struct PaletteType {
    pub bits: u32;

    /// Palette is appropriate to use when displaying the font on a light background.
    pub const USABLE_WITH_LIGHT_BACKGROUND: u32 = 0x0001;
    /// Palette is appropriate to use when displaying the font on a dark background.
    pub const USABLE_WITH_DARK_BACKGROUND: u32 = 0x0002;

    pub static fn fromBits(bits: u32): PaletteType {
        return PaletteType { bits: bits };
    }

    pub fn toBits(): u32 {
        return _.bits;
    }

    pub fn isUsableWithLightBackground(): bool {
        return (_.bits & PaletteType.USABLE_WITH_LIGHT_BACKGROUND) != 0;
    }

    pub fn isUsableWithDarkBackground(): bool {
        return (_.bits & PaletteType.USABLE_WITH_DARK_BACKGROUND) != 0;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn eql(other: PaletteType): bool {
        return _.bits == other.bits;
    }
}

/// A single BGRA color entry in the `CPAL` table's color records array.
///
/// OpenType stores channels in `[blue, green, red, alpha]` byte order (4 bytes).
pub struct ColorRecord {
    pub blue: u8;
    pub green: u8;
    pub red: u8;
    pub alpha: u8;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn new(red: u8, green: u8, blue: u8, alpha: u8): ColorRecord {
        return ColorRecord {
            blue: blue,
            green: green,
            red: red,
            alpha: alpha,
        };
    }

    pub static fn read(data: FontData, offset: usize): ColorRecord! {
        const b = try data.readU8(offset);
        const g = try data.readU8(offset + 1);
        const r = try data.readU8(offset + 2);
        const a = try data.readU8(offset + 3);
        return ColorRecord {
            blue: b,
            green: g,
            red: r,
            alpha: a,
        };
    }

    /// Convert to packed `0xRRGGBBAA` 32-bit integer.
    pub fn toRgbaU32(): u32 {
        return (@as(u32, _.red) << 24) |
            (@as(u32, _.green) << 16) |
            (@as(u32, _.blue) << 8) |
            @as(u32, _.alpha);
    }

    /// Convert to packed `0xAARRGGBB` 32-bit integer.
    pub fn toArgbU32(): u32 {
        return (@as(u32, _.alpha) << 24) |
            (@as(u32, _.red) << 16) |
            (@as(u32, _.green) << 8) |
            @as(u32, _.blue);
    }

    /// Normalized red component in `[0.0, 1.0]`.
    pub fn redF32(): f32 {
        return @as(f32, @floatFromInt(_.red)) / 255.0;
    }

    /// Normalized green component in `[0.0, 1.0]`.
    pub fn greenF32(): f32 {
        return @as(f32, @floatFromInt(_.green)) / 255.0;
    }

    /// Normalized blue component in `[0.0, 1.0]`.
    pub fn blueF32(): f32 {
        return @as(f32, @floatFromInt(_.blue)) / 255.0;
    }

    /// Normalized alpha component in `[0.0, 1.0]`.
    pub fn alphaF32(): f32 {
        return @as(f32, @floatFromInt(_.alpha)) / 255.0;
    }

    /// Multiply this color's alpha by a normalized factor in `[0.0, 1.0]`.
    pub fn withMultipliedAlpha(factor: f32): ColorRecord {
        let clamped = factor;
        if (clamped < 0.0) clamped = 0.0;
        if (clamped > 1.0) clamped = 1.0;
        const scaled = _.alphaF32() * clamped * 255.0 + 0.5;
        let outA: u8 = 0;
        if (scaled >= 255.0) {
            outA = 255;
        } else if (scaled > 0.0) {
            outA = @as(u8, @intFromFloat(scaled));
        }
        return ColorRecord {
            blue: _.blue,
            green: _.green,
            red: _.red,
            alpha: outA,
        };
    }

    pub fn eql(other: ColorRecord): bool {
        return _.blue == other.blue &&
            _.green == other.green &&
            _.red == other.red &&
            _.alpha == other.alpha;
    }
}

/// The `CPAL` (Color Palette) table — version 0 or version 1.
pub struct Cpal {
    pub data: FontData;
    pub version: u16;
    pub numPaletteEntries: u16;
    pub numPalettes: u16;
    pub numColorRecords: u16;
    pub colorRecordsArrayOffset: Offset32;
    pub colorRecordIndicesOffset: usize;
    pub paletteTypesArrayOffset: Offset32;
    pub paletteLabelsArrayOffset: Offset32;
    pub paletteEntryLabelsArrayOffset: Offset32;

    pub const TAG: Tag = Tag.new(['C', 'P', 'A', 'L']);
    pub const MIN_HEADER_SIZE_V0: usize = 12;

    /// Parse a `CPAL` table from `data`.
    pub static fn read(data: FontData): Cpal! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version > 1) {
            return ReadError.InvalidVersion;
        }
        const numPaletteEntries = try cur.readU16();
        const numPalettes = try cur.readU16();
        const numColorRecords = try cur.readU16();
        const colorRecordsArrayOffset = try cur.readOffset32();

        const indicesOffset = cur.position();
        const indicesByteLen = @as(usize, numPalettes) * 2;
        try cur.advance(indicesByteLen);

        let typesOff = Offset32.NULL;
        let labelsOff = Offset32.NULL;
        let entryLabelsOff = Offset32.NULL;
        if (version >= 1) {
            typesOff = try cur.readOffset32();
            labelsOff = try cur.readOffset32();
            entryLabelsOff = try cur.readOffset32();
        }

        // Validate color records array bounds when non-empty.
        if (numColorRecords > 0) {
            const colorRecBase = colorRecordsArrayOffset.toUsize();
            const colorRecBytes = @as(usize, numColorRecords) * ColorRecord.RAW_BYTE_LEN;
            if (colorRecBase > data.len() || colorRecBytes > data.len() - colorRecBase) {
                return ReadError.OutOfBounds;
            }
        }

        return Cpal {
            data: data,
            version: version,
            numPaletteEntries: numPaletteEntries,
            numPalettes: numPalettes,
            numColorRecords: numColorRecords,
            colorRecordsArrayOffset: colorRecordsArrayOffset,
            colorRecordIndicesOffset: indicesOffset,
            paletteTypesArrayOffset: typesOff,
            paletteLabelsArrayOffset: labelsOff,
            paletteEntryLabelsArrayOffset: entryLabelsOff,
        };
    }

    /// Number of color entries per palette.
    pub fn paletteEntryCount(): u16 {
        return _.numPaletteEntries;
    }

    /// Number of palettes defined in this table.
    pub fn paletteCount(): u16 {
        return _.numPalettes;
    }

    /// Total number of `ColorRecord` entries in the shared color records array.
    pub fn colorRecordCount(): u16 {
        return _.numColorRecords;
    }

    /// Read the starting color record index for `paletteIndex`.
    pub fn colorRecordIndex(paletteIndex: u16): u16? {
        if (paletteIndex >= _.numPalettes) return null;
        const off = _.colorRecordIndicesOffset + @as(usize, paletteIndex) * 2;
        return _.data.readU16(off) catch return null;
    }

    /// Return the `U16Array` of starting indices for all palettes.
    pub fn colorRecordIndices(): U16Array! {
        return U16Array.new(_.data, _.colorRecordIndicesOffset, @as(usize, _.numPalettes));
    }

    /// Read a `ColorRecord` directly by its index in the flat color records array.
    pub fn colorRecord(recordIndex: usize): ColorRecord? {
        if (recordIndex >= @as(usize, _.numColorRecords)) return null;
        const base = _.colorRecordsArrayOffset.toUsize();
        const off = base + recordIndex * ColorRecord.RAW_BYTE_LEN;
        return ColorRecord.read(_.data, off) catch return null;
    }

    /// Resolve the `ColorRecord` for `(paletteIndex, entryIndex)`.
    pub fn paletteEntry(paletteIndex: u16, entryIndex: u16): ColorRecord? {
        if (entryIndex >= _.numPaletteEntries) return null;
        const baseIdx = _.colorRecordIndex(paletteIndex) orelse return null;
        const idx = @as(usize, baseIdx) + @as(usize, entryIndex);
        return _.colorRecord(idx);
    }

    /// Read the `PaletteType` flags for `paletteIndex` (CPAL v1 only).
    pub fn paletteType(paletteIndex: u16): PaletteType? {
        if (_.version < 1 || _.paletteTypesArrayOffset.isNull()) return null;
        if (paletteIndex >= _.numPalettes) return null;
        const off = _.paletteTypesArrayOffset.toUsize() + @as(usize, paletteIndex) * 4;
        const raw = _.data.readU32(off) catch return null;
        return PaletteType.fromBits(raw);
    }

    /// Return the `U32Array` of palette types (CPAL v1 only), or `null` if absent.
    pub fn paletteTypesArray(): U32Array?! {
        if (_.version < 1 || _.paletteTypesArrayOffset.isNull()) return null;
        return try U32Array.new(_.data, _.paletteTypesArrayOffset.toUsize(), @as(usize, _.numPalettes));
    }

    /// Read the `NameId` label for `paletteIndex` (CPAL v1 only).
    pub fn paletteLabel(paletteIndex: u16): NameId? {
        if (_.version < 1 || _.paletteLabelsArrayOffset.isNull()) return null;
        if (paletteIndex >= _.numPalettes) return null;
        const off = _.paletteLabelsArrayOffset.toUsize() + @as(usize, paletteIndex) * 2;
        const raw = _.data.readU16(off) catch return null;
        if (raw == 0xFFFF) return null;
        return NameId.new(raw);
    }

    /// Return the `U16Array` of palette label `NameId`s (CPAL v1 only).
    pub fn paletteLabelsArray(): U16Array?! {
        if (_.version < 1 || _.paletteLabelsArrayOffset.isNull()) return null;
        return try U16Array.new(_.data, _.paletteLabelsArrayOffset.toUsize(), @as(usize, _.numPalettes));
    }

    /// Read the `NameId` label for `entryIndex` across palettes (CPAL v1 only).
    pub fn paletteEntryLabel(entryIndex: u16): NameId? {
        if (_.version < 1 || _.paletteEntryLabelsArrayOffset.isNull()) return null;
        if (entryIndex >= _.numPaletteEntries) return null;
        const off = _.paletteEntryLabelsArrayOffset.toUsize() + @as(usize, entryIndex) * 2;
        const raw = _.data.readU16(off) catch return null;
        if (raw == 0xFFFF) return null;
        return NameId.new(raw);
    }

    /// Return the `U16Array` of palette entry label `NameId`s (CPAL v1 only).
    pub fn paletteEntryLabelsArray(): U16Array?! {
        if (_.version < 1 || _.paletteEntryLabelsArrayOffset.isNull()) return null;
        return try U16Array.new(
            _.data,
            _.paletteEntryLabelsArrayOffset.toUsize(),
            @as(usize, _.numPaletteEntries),
        );
    }

    /// Find the first palette index matching the requested light/dark flags.
    pub fn findPaletteWithFlags(mask: u32): u16? {
        if (_.version < 1 || _.paletteTypesArrayOffset.isNull()) {
            if (_.numPalettes > 0 && mask == 0) return 0;
            return null;
        }
        let i: u16 = 0;
        while (i < _.numPalettes) {
            if (pt := _.paletteType(i)) {
                if (pt.contains(mask)) return i;
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// COLR v0 Records: BaseGlyphRecord & LayerRecord
// ============================================================================

/// A COLRv0 `BaseGlyphRecord` mapping a base glyph to a contiguous slice of layers.
pub struct BaseGlyphRecord {
    pub glyphId: GlyphId16;
    pub firstLayerIndex: u16;
    pub numLayers: u16;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): BaseGlyphRecord! {
        return BaseGlyphRecord {
            glyphId: try data.readGlyphId16(offset),
            firstLayerIndex: try data.readU16(offset + 2),
            numLayers: try data.readU16(offset + 4),
        };
    }

    /// Exclusive end index in the COLRv0 layer records array.
    pub fn endLayerIndex(): usize {
        return @as(usize, _.firstLayerIndex) + @as(usize, _.numLayers);
    }

    pub fn eql(other: BaseGlyphRecord): bool {
        return _.glyphId.eql(other.glyphId) &&
            _.firstLayerIndex == other.firstLayerIndex &&
            _.numLayers == other.numLayers;
    }
}

/// A COLRv0 `LayerRecord` pairing a layer glyph ID with a `CPAL` palette entry index.
pub struct LayerRecord {
    pub glyphId: GlyphId16;
    pub paletteIndex: u16;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): LayerRecord! {
        return LayerRecord {
            glyphId: try data.readGlyphId16(offset),
            paletteIndex: try data.readU16(offset + 2),
        };
    }

    /// Returns `true` if this layer uses the text foreground color (`0xFFFF`).
    pub fn usesForegroundColor(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    pub fn eql(other: LayerRecord): bool {
        return _.glyphId.eql(other.glyphId) && _.paletteIndex == other.paletteIndex;
    }
}

// ============================================================================
// COLR v1 Structural Lists: BaseGlyphList, LayerList, ClipList, ClipBox
// ============================================================================

/// A single entry in `BaseGlyphList`, pairing a base glyph ID with its root `Paint` offset.
pub struct BaseGlyphPaintRecord {
    pub glyphId: GlyphId16;
    pub paintOffset: Offset32;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): BaseGlyphPaintRecord! {
        return BaseGlyphPaintRecord {
            glyphId: try data.readGlyphId16(offset),
            paintOffset: try data.readOffset32(offset + 2),
        };
    }
}

/// COLRv1 `BaseGlyphList` — sorted array of `BaseGlyphPaintRecord`s.
pub struct BaseGlyphList {
    pub data: FontData;
    pub numBaseGlyphPaintRecords: u32;

    pub static fn read(data: FontData): BaseGlyphList! {
        const count = try data.readU32(0);
        const required = 4 + @as(usize, count) * BaseGlyphPaintRecord.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return BaseGlyphList {
            data: data,
            numBaseGlyphPaintRecords: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numBaseGlyphPaintRecords);
    }

    pub fn isEmpty(): bool {
        return _.numBaseGlyphPaintRecords == 0;
    }

    pub fn get(index: usize): BaseGlyphPaintRecord? {
        if (index >= _.len()) return null;
        const off = 4 + index * BaseGlyphPaintRecord.RAW_BYTE_LEN;
        return BaseGlyphPaintRecord.read(_.data, off) catch return null;
    }

    /// Resolve the root `Paint` table for the record at `index`.
    pub fn paintAt(index: usize): Paint! {
        const rec = _.get(index) orelse return ReadError.OutOfBounds;
        const paintData = try _.data.resolveOffset32(rec.paintOffset);
        return Paint.read(paintData);
    }

    /// Binary search for `glyphId` in the sorted `BaseGlyphPaintRecord` array.
    pub fn findRecord(glyphId: GlyphId16): BaseGlyphPaintRecord? {
        let lo: usize = 0;
        let hi: usize = _.len();
        const target = glyphId.toU16();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.get(mid) orelse return null;
            const cur = rec.glyphId.toU16();
            if (cur == target) {
                return rec;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Binary search for `glyphId` and resolve its root `Paint` table.
    pub fn findPaint(glyphId: GlyphId16): Paint?! {
        if (rec := _.findRecord(glyphId)) {
            const paintData = try _.data.resolveOffset32(rec.paintOffset);
            return try Paint.read(paintData);
        }
        return null;
    }
}

/// COLRv1 `LayerList` — indexed array of `Offset32` references to `Paint` tables.
pub struct LayerList {
    pub data: FontData;
    pub numLayers: u32;

    pub static fn read(data: FontData): LayerList! {
        const count = try data.readU32(0);
        const required = 4 + @as(usize, count) * 4;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return LayerList {
            data: data,
            numLayers: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numLayers);
    }

    pub fn isEmpty(): bool {
        return _.numLayers == 0;
    }

    pub fn paintOffset(index: usize): Offset32? {
        if (index >= _.len()) return null;
        return _.data.readOffset32(4 + index * 4) catch return null;
    }

    /// Resolve the `Paint` table at `index`.
    pub fn paint(index: usize): Paint! {
        const off = _.paintOffset(index) orelse return ReadError.OutOfBounds;
        const paintData = try _.data.resolveOffset32(off);
        return Paint.read(paintData);
    }

    /// Return an `Offset32Array` view over the paint offsets.
    pub fn offsets(): Offset32Array! {
        return Offset32Array.new(_.data, 4, _.len());
    }
}

/// A `Clip` record in `ClipList` associating a range of glyph IDs with a `ClipBox`.
pub struct Clip {
    pub startGlyphId: GlyphId16;
    pub endGlyphId: GlyphId16;
    pub clipBoxOffset: Offset24;

    pub const RAW_BYTE_LEN: usize = 7;

    pub static fn read(data: FontData, offset: usize): Clip! {
        return Clip {
            startGlyphId: try data.readGlyphId16(offset),
            endGlyphId: try data.readGlyphId16(offset + 2),
            clipBoxOffset: try data.readOffset24(offset + 4),
        };
    }

    /// Returns `true` if `glyphId` falls within `[startGlyphId, endGlyphId]`.
    pub fn contains(glyphId: GlyphId16): bool {
        const g = glyphId.toU16();
        return g >= _.startGlyphId.toU16() && g <= _.endGlyphId.toU16();
    }
}

/// A COLRv1 `ClipBox` (Format 1 static or Format 2 variable).
pub struct ClipBox {
    pub format: u8;
    pub xMin: FWord;
    pub yMin: FWord;
    pub xMax: FWord;
    pub yMax: FWord;
    /// Present when `format == 2`; `0` when `format == 1`.
    pub varIndexBase: u32;
    pub isVariable: bool;

    pub static fn read(data: FontData): ClipBox! {
        let cur = data.cursor();
        const format = try cur.readU8();
        if (format != 1 && format != 2) {
            return ReadError.InvalidFormat;
        }
        const xMin = try cur.readFWord();
        const yMin = try cur.readFWord();
        const xMax = try cur.readFWord();
        const yMax = try cur.readFWord();
        let varIndexBase: u32 = 0;
        let isVar = false;
        if (format == 2) {
            varIndexBase = try cur.readU32();
            isVar = true;
        }
        return ClipBox {
            format: format,
            xMin: xMin,
            yMin: yMin,
            xMax: xMax,
            yMax: yMax,
            varIndexBase: varIndexBase,
            isVariable: isVar,
        };
    }

    pub fn width(): i32 {
        return @as(i32, _.xMax.toI16()) - @as(i32, _.xMin.toI16());
    }

    pub fn height(): i32 {
        return @as(i32, _.yMax.toI16()) - @as(i32, _.yMin.toI16());
    }
}

/// COLRv1 `ClipList` (Format 1) — sorted non-overlapping glyph ranges mapped to `ClipBox`es.
pub struct ClipList {
    pub data: FontData;
    pub format: u8;
    pub numClips: u32;

    pub static fn read(data: FontData): ClipList! {
        let cur = data.cursor();
        const format = try cur.readU8();
        if (format != 1) {
            return ReadError.InvalidFormat;
        }
        const numClips = try cur.readU32();
        const required = 5 + @as(usize, numClips) * Clip.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ClipList {
            data: data,
            format: format,
            numClips: numClips,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numClips);
    }

    pub fn isEmpty(): bool {
        return _.numClips == 0;
    }

    pub fn get(index: usize): Clip? {
        if (index >= _.len()) return null;
        const off = 5 + index * Clip.RAW_BYTE_LEN;
        return Clip.read(_.data, off) catch return null;
    }

    /// Resolve the `ClipBox` for a `Clip` record.
    pub fn resolveClipBox(clip: Clip): ClipBox! {
        const sub = try _.data.resolveOffset24(clip.clipBoxOffset);
        return ClipBox.read(sub);
    }

    /// Binary search for the `ClipBox` covering `glyphId`.
    pub fn clipBoxForGlyph(glyphId: GlyphId16): ClipBox?! {
        let lo: usize = 0;
        let hi: usize = _.len();
        const target = glyphId.toU16();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.get(mid) orelse return null;
            if (target < rec.startGlyphId.toU16()) {
                hi = mid;
            } else if (target > rec.endGlyphId.toU16()) {
                lo = mid + 1;
            } else {
                return try _.resolveClipBox(rec);
            }
        }
        return null;
    }
}

// ============================================================================
// COLR v1 Gradient Color Lines, Extend Modes & Composite Modes
// ============================================================================

/// Gradient extend mode for `ColorLine` and `VarColorLine`.
pub enum Extend {
    Pad,
    Repeat,
    Reflect,
}

pub fn extendFromU8(raw: u8): Extend! {
    return switch (raw) {
        0 => Extend.Pad,
        1 => Extend.Repeat,
        2 => Extend.Reflect,
        else => ReadError.InvalidFormat,
    };
}

pub fn extendToU8(ext: Extend): u8 {
    return switch (ext) {
        Extend.Pad => 0,
        Extend.Repeat => 1,
        Extend.Reflect => 2,
    };
}

/// Static gradient color stop (6 bytes).
pub struct ColorStop {
    pub stopOffset: F2Dot14;
    pub paletteIndex: u16;
    pub alpha: F2Dot14;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): ColorStop! {
        return ColorStop {
            stopOffset: try data.readF2Dot14(offset),
            paletteIndex: try data.readU16(offset + 2),
            alpha: try data.readF2Dot14(offset + 4),
        };
    }

    pub fn usesForegroundColor(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    pub fn stopOffsetF32(): f32 {
        return _.stopOffset.toF32();
    }

    pub fn alphaF32(): f32 {
        return _.alpha.toF32();
    }
}

/// Variable gradient color stop (10 bytes).
pub struct VarColorStop {
    pub stopOffset: F2Dot14;
    pub paletteIndex: u16;
    pub alpha: F2Dot14;
    pub varIndexBase: u32;

    pub const RAW_BYTE_LEN: usize = 10;

    pub static fn read(data: FontData, offset: usize): VarColorStop! {
        return VarColorStop {
            stopOffset: try data.readF2Dot14(offset),
            paletteIndex: try data.readU16(offset + 2),
            alpha: try data.readF2Dot14(offset + 4),
            varIndexBase: try data.readU32(offset + 6),
        };
    }

    pub fn usesForegroundColor(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    pub fn stopOffsetF32(): f32 {
        return _.stopOffset.toF32();
    }

    pub fn alphaF32(): f32 {
        return _.alpha.toF32();
    }
}

/// Static gradient `ColorLine` table.
pub struct ColorLine {
    pub data: FontData;
    pub extend: Extend;
    pub numStops: u16;

    pub static fn read(data: FontData): ColorLine! {
        let cur = data.cursor();
        const extRaw = try cur.readU8();
        const ext = try extendFromU8(extRaw);
        const numStops = try cur.readU16();
        const required = 3 + @as(usize, numStops) * ColorStop.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ColorLine {
            data: data,
            extend: ext,
            numStops: numStops,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numStops);
    }

    pub fn isEmpty(): bool {
        return _.numStops == 0;
    }

    pub fn stop(index: usize): ColorStop? {
        if (index >= _.len()) return null;
        const off = 3 + index * ColorStop.RAW_BYTE_LEN;
        return ColorStop.read(_.data, off) catch return null;
    }
}

/// Variable gradient `VarColorLine` table.
pub struct VarColorLine {
    pub data: FontData;
    pub extend: Extend;
    pub numStops: u16;

    pub static fn read(data: FontData): VarColorLine! {
        let cur = data.cursor();
        const extRaw = try cur.readU8();
        const ext = try extendFromU8(extRaw);
        const numStops = try cur.readU16();
        const required = 3 + @as(usize, numStops) * VarColorStop.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return VarColorLine {
            data: data,
            extend: ext,
            numStops: numStops,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numStops);
    }

    pub fn isEmpty(): bool {
        return _.numStops == 0;
    }

    pub fn stop(index: usize): VarColorStop? {
        if (index >= _.len()) return null;
        const off = 3 + index * VarColorStop.RAW_BYTE_LEN;
        return VarColorStop.read(_.data, off) catch return null;
    }
}

/// Porter-Duff compositing and CSS/PDF blend modes used by `PaintComposite` (Format 32).
pub enum CompositeMode {
    Clear,
    Src,
    Dest,
    SrcOver,
    DestOver,
    SrcIn,
    DestIn,
    SrcOut,
    DestOut,
    SrcAtop,
    DestAtop,
    Xor,
    Plus,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Multiply,
    HslHue,
    HslSaturation,
    HslColor,
    HslLuminosity,
}

pub fn compositeModeFromU8(raw: u8): CompositeMode! {
    return switch (raw) {
        0 => CompositeMode.Clear,
        1 => CompositeMode.Src,
        2 => CompositeMode.Dest,
        3 => CompositeMode.SrcOver,
        4 => CompositeMode.DestOver,
        5 => CompositeMode.SrcIn,
        6 => CompositeMode.DestIn,
        7 => CompositeMode.SrcOut,
        8 => CompositeMode.DestOut,
        9 => CompositeMode.SrcAtop,
        10 => CompositeMode.DestAtop,
        11 => CompositeMode.Xor,
        12 => CompositeMode.Plus,
        13 => CompositeMode.Screen,
        14 => CompositeMode.Overlay,
        15 => CompositeMode.Darken,
        16 => CompositeMode.Lighten,
        17 => CompositeMode.ColorDodge,
        18 => CompositeMode.ColorBurn,
        19 => CompositeMode.HardLight,
        20 => CompositeMode.SoftLight,
        21 => CompositeMode.Difference,
        22 => CompositeMode.Exclusion,
        23 => CompositeMode.Multiply,
        24 => CompositeMode.HslHue,
        25 => CompositeMode.HslSaturation,
        26 => CompositeMode.HslColor,
        27 => CompositeMode.HslLuminosity,
        else => ReadError.InvalidFormat,
    };
}

pub fn compositeModeToU8(mode: CompositeMode): u8 {
    return switch (mode) {
        CompositeMode.Clear => 0,
        CompositeMode.Src => 1,
        CompositeMode.Dest => 2,
        CompositeMode.SrcOver => 3,
        CompositeMode.DestOver => 4,
        CompositeMode.SrcIn => 5,
        CompositeMode.DestIn => 6,
        CompositeMode.SrcOut => 7,
        CompositeMode.DestOut => 8,
        CompositeMode.SrcAtop => 9,
        CompositeMode.DestAtop => 10,
        CompositeMode.Xor => 11,
        CompositeMode.Plus => 12,
        CompositeMode.Screen => 13,
        CompositeMode.Overlay => 14,
        CompositeMode.Darken => 15,
        CompositeMode.Lighten => 16,
        CompositeMode.ColorDodge => 17,
        CompositeMode.ColorBurn => 18,
        CompositeMode.HardLight => 19,
        CompositeMode.SoftLight => 20,
        CompositeMode.Difference => 21,
        CompositeMode.Exclusion => 22,
        CompositeMode.Multiply => 23,
        CompositeMode.HslHue => 24,
        CompositeMode.HslSaturation => 25,
        CompositeMode.HslColor => 26,
        CompositeMode.HslLuminosity => 27,
    };
}

// ============================================================================
// COLR v1 Affine Transforms: Affine2x3 & VarAffine2x3
// ============================================================================

/// 2x3 affine transformation matrix (6 × `Fixed`, 24 bytes).
pub struct Affine2x3 {
    pub xx: Fixed;
    pub yx: Fixed;
    pub xy: Fixed;
    pub yy: Fixed;
    pub dx: Fixed;
    pub dy: Fixed;

    pub const RAW_BYTE_LEN: usize = 24;

    pub static fn identity(): Affine2x3 {
        return Affine2x3 {
            xx: Fixed.ONE,
            yx: Fixed.ZERO,
            xy: Fixed.ZERO,
            yy: Fixed.ONE,
            dx: Fixed.ZERO,
            dy: Fixed.ZERO,
        };
    }

    pub static fn read(data: FontData): Affine2x3! {
        let cur = data.cursor();
        return Affine2x3 {
            xx: try cur.readFixed(),
            yx: try cur.readFixed(),
            xy: try cur.readFixed(),
            yy: try cur.readFixed(),
            dx: try cur.readFixed(),
            dy: try cur.readFixed(),
        };
    }

    /// Return the 6 matrix components as `f32` in `[xx, yx, xy, yy, dx, dy]` order.
    pub fn toF32Array(): [6]f32 {
        return [
            _.xx.toF32(),
            _.yx.toF32(),
            _.xy.toF32(),
            _.yy.toF32(),
            _.dx.toF32(),
            _.dy.toF32(),
        ];
    }

    /// Transform a 2D point `(x, y)` using this affine matrix.
    pub fn transformPoint(x: f32, y: f32): [2]f32 {
        const nx = _.xx.toF32() * x + _.xy.toF32() * y + _.dx.toF32();
        const ny = _.yx.toF32() * x + _.yy.toF32() * y + _.dy.toF32();
        return [nx, ny];
    }

    pub fn isIdentity(): bool {
        return _.xx.eql(Fixed.ONE) &&
            _.yx.eql(Fixed.ZERO) &&
            _.xy.eql(Fixed.ZERO) &&
            _.yy.eql(Fixed.ONE) &&
            _.dx.eql(Fixed.ZERO) &&
            _.dy.eql(Fixed.ZERO);
    }
}

/// Variable 2x3 affine transformation matrix (28 bytes).
pub struct VarAffine2x3 {
    pub xx: Fixed;
    pub yx: Fixed;
    pub xy: Fixed;
    pub yy: Fixed;
    pub dx: Fixed;
    pub dy: Fixed;
    pub varIndexBase: u32;

    pub const RAW_BYTE_LEN: usize = 28;

    pub static fn read(data: FontData): VarAffine2x3! {
        let cur = data.cursor();
        return VarAffine2x3 {
            xx: try cur.readFixed(),
            yx: try cur.readFixed(),
            xy: try cur.readFixed(),
            yy: try cur.readFixed(),
            dx: try cur.readFixed(),
            dy: try cur.readFixed(),
            varIndexBase: try cur.readU32(),
        };
    }

    /// Extract the base (default-instance) `Affine2x3`.
    pub fn baseAffine(): Affine2x3 {
        return Affine2x3 {
            xx: _.xx,
            yx: _.yx,
            xy: _.xy,
            yy: _.yy,
            dx: _.dx,
            dy: _.dy,
        };
    }
}

// ============================================================================
// COLR v1 PaintFormat & All 32 Paint Table Types
// ============================================================================

/// Discriminant for all 32 COLRv1 `Paint` table formats (1..=32).
pub enum PaintFormat {
    ColrLayers,
    Solid,
    VarSolid,
    LinearGradient,
    VarLinearGradient,
    RadialGradient,
    VarRadialGradient,
    SweepGradient,
    VarSweepGradient,
    Glyph,
    ColrGlyph,
    Transform,
    VarTransform,
    Translate,
    VarTranslate,
    Scale,
    VarScale,
    ScaleAroundCenter,
    VarScaleAroundCenter,
    ScaleUniform,
    VarScaleUniform,
    ScaleUniformAroundCenter,
    VarScaleUniformAroundCenter,
    Rotate,
    VarRotate,
    RotateAroundCenter,
    VarRotateAroundCenter,
    Skew,
    VarSkew,
    SkewAroundCenter,
    VarSkewAroundCenter,
    Composite,
}

pub fn paintFormatFromU8(raw: u8): PaintFormat! {
    return switch (raw) {
        1 => PaintFormat.ColrLayers,
        2 => PaintFormat.Solid,
        3 => PaintFormat.VarSolid,
        4 => PaintFormat.LinearGradient,
        5 => PaintFormat.VarLinearGradient,
        6 => PaintFormat.RadialGradient,
        7 => PaintFormat.VarRadialGradient,
        8 => PaintFormat.SweepGradient,
        9 => PaintFormat.VarSweepGradient,
        10 => PaintFormat.Glyph,
        11 => PaintFormat.ColrGlyph,
        12 => PaintFormat.Transform,
        13 => PaintFormat.VarTransform,
        14 => PaintFormat.Translate,
        15 => PaintFormat.VarTranslate,
        16 => PaintFormat.Scale,
        17 => PaintFormat.VarScale,
        18 => PaintFormat.ScaleAroundCenter,
        19 => PaintFormat.VarScaleAroundCenter,
        20 => PaintFormat.ScaleUniform,
        21 => PaintFormat.VarScaleUniform,
        22 => PaintFormat.ScaleUniformAroundCenter,
        23 => PaintFormat.VarScaleUniformAroundCenter,
        24 => PaintFormat.Rotate,
        25 => PaintFormat.VarRotate,
        26 => PaintFormat.RotateAroundCenter,
        27 => PaintFormat.VarRotateAroundCenter,
        28 => PaintFormat.Skew,
        29 => PaintFormat.VarSkew,
        30 => PaintFormat.SkewAroundCenter,
        31 => PaintFormat.VarSkewAroundCenter,
        32 => PaintFormat.Composite,
        else => ReadError.InvalidFormat,
    };
}

pub fn paintFormatToU8(fmt: PaintFormat): u8 {
    return switch (fmt) {
        PaintFormat.ColrLayers => 1,
        PaintFormat.Solid => 2,
        PaintFormat.VarSolid => 3,
        PaintFormat.LinearGradient => 4,
        PaintFormat.VarLinearGradient => 5,
        PaintFormat.RadialGradient => 6,
        PaintFormat.VarRadialGradient => 7,
        PaintFormat.SweepGradient => 8,
        PaintFormat.VarSweepGradient => 9,
        PaintFormat.Glyph => 10,
        PaintFormat.ColrGlyph => 11,
        PaintFormat.Transform => 12,
        PaintFormat.VarTransform => 13,
        PaintFormat.Translate => 14,
        PaintFormat.VarTranslate => 15,
        PaintFormat.Scale => 16,
        PaintFormat.VarScale => 17,
        PaintFormat.ScaleAroundCenter => 18,
        PaintFormat.VarScaleAroundCenter => 19,
        PaintFormat.ScaleUniform => 20,
        PaintFormat.VarScaleUniform => 21,
        PaintFormat.ScaleUniformAroundCenter => 22,
        PaintFormat.VarScaleUniformAroundCenter => 23,
        PaintFormat.Rotate => 24,
        PaintFormat.VarRotate => 25,
        PaintFormat.RotateAroundCenter => 26,
        PaintFormat.VarRotateAroundCenter => 27,
        PaintFormat.Skew => 28,
        PaintFormat.VarSkew => 29,
        PaintFormat.SkewAroundCenter => 30,
        PaintFormat.VarSkewAroundCenter => 31,
        PaintFormat.Composite => 32,
    };
}

/// Format 1: `PaintColrLayers` — renders a contiguous range of layers from `LayerList`.
pub struct PaintColrLayers {
    pub data: FontData;
    pub numLayers: u8;
    pub firstLayerIndex: u32;

    pub const FORMAT: u8 = 1;
    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): PaintColrLayers! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintColrLayers.FORMAT) return ReadError.InvalidFormat;
        return PaintColrLayers {
            data: data,
            numLayers: try cur.readU8(),
            firstLayerIndex: try cur.readU32(),
        };
    }

    pub fn endLayerIndex(): usize {
        return @as(usize, _.firstLayerIndex) + @as(usize, _.numLayers);
    }
}

/// Format 2: `PaintSolid` — solid color from `CPAL` with static alpha.
pub struct PaintSolid {
    pub data: FontData;
    pub paletteIndex: u16;
    pub alpha: F2Dot14;

    pub const FORMAT: u8 = 2;
    pub const BYTE_LEN: usize = 5;

    pub static fn read(data: FontData): PaintSolid! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintSolid.FORMAT) return ReadError.InvalidFormat;
        return PaintSolid {
            data: data,
            paletteIndex: try cur.readU16(),
            alpha: try cur.readF2Dot14(),
        };
    }

    pub fn usesForegroundColor(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    pub fn alphaF32(): f32 {
        return _.alpha.toF32();
    }
}

/// Format 3: `PaintVarSolid` — solid color from `CPAL` with variable alpha.
pub struct PaintVarSolid {
    pub data: FontData;
    pub paletteIndex: u16;
    pub alpha: F2Dot14;
    pub varIndexBase: u32;

    pub const FORMAT: u8 = 3;
    pub const BYTE_LEN: usize = 9;

    pub static fn read(data: FontData): PaintVarSolid! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintVarSolid.FORMAT) return ReadError.InvalidFormat;
        return PaintVarSolid {
            data: data,
            paletteIndex: try cur.readU16(),
            alpha: try cur.readF2Dot14(),
            varIndexBase: try cur.readU32(),
        };
    }

    pub fn usesForegroundColor(): bool {
        return _.paletteIndex == FOREGROUND_COLOR_INDEX;
    }

    pub fn alphaF32(): f32 {
        return _.alpha.toF32();
    }
}

/// Format 4: `PaintLinearGradient` — static linear gradient defined by 3 control points.
pub struct PaintLinearGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub x0: FWord;
    pub y0: FWord;
    pub x1: FWord;
    pub y1: FWord;
    pub x2: FWord;
    pub y2: FWord;

    pub const FORMAT: u8 = 4;
    pub const BYTE_LEN: usize = 16;

    pub static fn read(data: FontData): PaintLinearGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintLinearGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintLinearGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            x0: try cur.readFWord(),
            y0: try cur.readFWord(),
            x1: try cur.readFWord(),
            y1: try cur.readFWord(),
            x2: try cur.readFWord(),
            y2: try cur.readFWord(),
        };
    }

    pub fn colorLine(): ColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return ColorLine.read(sub);
    }
}

/// Format 5: `PaintVarLinearGradient` — variable linear gradient.
pub struct PaintVarLinearGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub x0: FWord;
    pub y0: FWord;
    pub x1: FWord;
    pub y1: FWord;
    pub x2: FWord;
    pub y2: FWord;
    pub varIndexBase: u32;

    pub const FORMAT: u8 = 5;
    pub const BYTE_LEN: usize = 20;

    pub static fn read(data: FontData): PaintVarLinearGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintVarLinearGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintVarLinearGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            x0: try cur.readFWord(),
            y0: try cur.readFWord(),
            x1: try cur.readFWord(),
            y1: try cur.readFWord(),
            x2: try cur.readFWord(),
            y2: try cur.readFWord(),
            varIndexBase: try cur.readU32(),
        };
    }

    pub fn colorLine(): VarColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return VarColorLine.read(sub);
    }
}

/// Format 6: `PaintRadialGradient` — static radial gradient defined by two circles.
pub struct PaintRadialGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub x0: FWord;
    pub y0: FWord;
    pub radius0: UfWord;
    pub x1: FWord;
    pub y1: FWord;
    pub radius1: UfWord;

    pub const FORMAT: u8 = 6;
    pub const BYTE_LEN: usize = 16;

    pub static fn read(data: FontData): PaintRadialGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintRadialGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintRadialGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            x0: try cur.readFWord(),
            y0: try cur.readFWord(),
            radius0: try cur.readUfWord(),
            x1: try cur.readFWord(),
            y1: try cur.readFWord(),
            radius1: try cur.readUfWord(),
        };
    }

    pub fn colorLine(): ColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return ColorLine.read(sub);
    }
}

/// Format 7: `PaintVarRadialGradient` — variable radial gradient.
pub struct PaintVarRadialGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub x0: FWord;
    pub y0: FWord;
    pub radius0: UfWord;
    pub x1: FWord;
    pub y1: FWord;
    pub radius1: UfWord;
    pub varIndexBase: u32;

    pub const FORMAT: u8 = 7;
    pub const BYTE_LEN: usize = 20;

    pub static fn read(data: FontData): PaintVarRadialGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintVarRadialGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintVarRadialGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            x0: try cur.readFWord(),
            y0: try cur.readFWord(),
            radius0: try cur.readUfWord(),
            x1: try cur.readFWord(),
            y1: try cur.readFWord(),
            radius1: try cur.readUfWord(),
            varIndexBase: try cur.readU32(),
        };
    }

    pub fn colorLine(): VarColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return VarColorLine.read(sub);
    }
}

/// Format 8: `PaintSweepGradient` — static conical/sweep gradient.
pub struct PaintSweepGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub centerX: FWord;
    pub centerY: FWord;
    pub startAngle: F2Dot14;
    pub endAngle: F2Dot14;

    pub const FORMAT: u8 = 8;
    pub const BYTE_LEN: usize = 12;

    pub static fn read(data: FontData): PaintSweepGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintSweepGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintSweepGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            centerX: try cur.readFWord(),
            centerY: try cur.readFWord(),
            startAngle: try cur.readF2Dot14(),
            endAngle: try cur.readF2Dot14(),
        };
    }

    pub fn colorLine(): ColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return ColorLine.read(sub);
    }

    /// Start angle in degrees (`F2Dot14 * 180.0`).
    pub fn startAngleDegrees(): f32 {
        return _.startAngle.toF32() * 180.0;
    }

    /// End angle in degrees (`F2Dot14 * 180.0`).
    pub fn endAngleDegrees(): f32 {
        return _.endAngle.toF32() * 180.0;
    }
}

/// Format 9: `PaintVarSweepGradient` — variable conical/sweep gradient.
pub struct PaintVarSweepGradient {
    pub data: FontData;
    pub colorLineOffset: Offset24;
    pub centerX: FWord;
    pub centerY: FWord;
    pub startAngle: F2Dot14;
    pub endAngle: F2Dot14;
    pub varIndexBase: u32;

    pub const FORMAT: u8 = 9;
    pub const BYTE_LEN: usize = 16;

    pub static fn read(data: FontData): PaintVarSweepGradient! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintVarSweepGradient.FORMAT) return ReadError.InvalidFormat;
        return PaintVarSweepGradient {
            data: data,
            colorLineOffset: try cur.readOffset24(),
            centerX: try cur.readFWord(),
            centerY: try cur.readFWord(),
            startAngle: try cur.readF2Dot14(),
            endAngle: try cur.readF2Dot14(),
            varIndexBase: try cur.readU32(),
        };
    }

    pub fn colorLine(): VarColorLine! {
        const sub = try _.data.resolveOffset24(_.colorLineOffset);
        return VarColorLine.read(sub);
    }

    pub fn startAngleDegrees(): f32 {
        return _.startAngle.toF32() * 180.0;
    }

    pub fn endAngleDegrees(): f32 {
        return _.endAngle.toF32() * 180.0;
    }
}

/// Format 10: `PaintGlyph` — clips child `Paint` to the outline of `glyphId`.
pub struct PaintGlyph {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub glyphId: GlyphId16;

    pub const FORMAT: u8 = 10;
    pub const BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): PaintGlyph! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintGlyph.FORMAT) return ReadError.InvalidFormat;
        return PaintGlyph {
            data: data,
            paintOffset: try cur.readOffset24(),
            glyphId: try cur.readGlyphId16(),
        };
    }

    pub fn paint(): Paint! {
        const sub = try _.data.resolveOffset24(_.paintOffset);
        return Paint.read(sub);
    }
}

/// Format 11: `PaintColrGlyph` — references another COLRv1 base glyph's paint subtree.
pub struct PaintColrGlyph {
    pub data: FontData;
    pub glyphId: GlyphId16;

    pub const FORMAT: u8 = 11;
    pub const BYTE_LEN: usize = 3;

    pub static fn read(data: FontData): PaintColrGlyph! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintColrGlyph.FORMAT) return ReadError.InvalidFormat;
        return PaintColrGlyph {
            data: data,
            glyphId: try cur.readGlyphId16(),
        };
    }
}

/// Format 12: `PaintTransform` — applies a static `Affine2x3` transform to child `Paint`.
pub struct PaintTransform {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub transformOffset: Offset24;

    pub const FORMAT: u8 = 12;
    pub const BYTE_LEN: usize = 7;

    pub static fn read(data: FontData): PaintTransform! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintTransform.FORMAT) return ReadError.InvalidFormat;
        return PaintTransform {
            data: data,
            paintOffset: try cur.readOffset24(),
            transformOffset: try cur.readOffset24(),
        };
    }

    pub fn paint(): Paint! {
        const sub = try _.data.resolveOffset24(_.paintOffset);
        return Paint.read(sub);
    }

    pub fn transform(): Affine2x3! {
        const sub = try _.data.resolveOffset24(_.transformOffset);
        return Affine2x3.read(sub);
    }
}

/// Format 13: `PaintVarTransform` — applies a variable `VarAffine2x3` transform.
pub struct PaintVarTransform {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub transformOffset: Offset24;

    pub const FORMAT: u8 = 13;
    pub const BYTE_LEN: usize = 7;

    pub static fn read(data: FontData): PaintVarTransform! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PaintVarTransform.FORMAT) return ReadError.InvalidFormat;
        return PaintVarTransform {
            data: data,
            paintOffset: try cur.readOffset24(),
            transformOffset: try cur.readOffset24(),
        };
    }

    pub fn paint(): Paint! {
        const sub = try _.data.resolveOffset24(_.paintOffset);
        return Paint.read(sub);
    }

    pub fn transform(): VarAffine2x3! {
        const sub = try _.data.resolveOffset24(_.transformOffset);
        return VarAffine2x3.read(sub);
    }
}

/// Format 14: `PaintTranslate` — static 2D translation.
pub struct PaintTranslate {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub dx: FWord;
    pub dy: FWord;
    pub const FORMAT: u8 = 14;
    pub const BYTE_LEN: usize = 8;
    pub static fn read(data: FontData): PaintTranslate! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintTranslate.FORMAT) return ReadError.InvalidFormat;
        return PaintTranslate { data: data, paintOffset: try cur.readOffset24(), dx: try cur.readFWord(), dy: try cur.readFWord() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 15: `PaintVarTranslate` — variable 2D translation.
pub struct PaintVarTranslate {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub dx: FWord;
    pub dy: FWord;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 15;
    pub const BYTE_LEN: usize = 12;
    pub static fn read(data: FontData): PaintVarTranslate! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarTranslate.FORMAT) return ReadError.InvalidFormat;
        return PaintVarTranslate { data: data, paintOffset: try cur.readOffset24(), dx: try cur.readFWord(), dy: try cur.readFWord(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 16: `PaintScale` — static non-uniform scale around origin.
pub struct PaintScale {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scaleX: F2Dot14;
    pub scaleY: F2Dot14;
    pub const FORMAT: u8 = 16;
    pub const BYTE_LEN: usize = 8;
    pub static fn read(data: FontData): PaintScale! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintScale.FORMAT) return ReadError.InvalidFormat;
        return PaintScale { data: data, paintOffset: try cur.readOffset24(), scaleX: try cur.readF2Dot14(), scaleY: try cur.readF2Dot14() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 17: `PaintVarScale` — variable non-uniform scale around origin.
pub struct PaintVarScale {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scaleX: F2Dot14;
    pub scaleY: F2Dot14;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 17;
    pub const BYTE_LEN: usize = 12;
    pub static fn read(data: FontData): PaintVarScale! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarScale.FORMAT) return ReadError.InvalidFormat;
        return PaintVarScale { data: data, paintOffset: try cur.readOffset24(), scaleX: try cur.readF2Dot14(), scaleY: try cur.readF2Dot14(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 18: `PaintScaleAroundCenter` — static non-uniform scale around `(centerX, centerY)`.
pub struct PaintScaleAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scaleX: F2Dot14;
    pub scaleY: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub const FORMAT: u8 = 18;
    pub const BYTE_LEN: usize = 12;
    pub static fn read(data: FontData): PaintScaleAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintScaleAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintScaleAroundCenter { data: data, paintOffset: try cur.readOffset24(), scaleX: try cur.readF2Dot14(), scaleY: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 19: `PaintVarScaleAroundCenter` — variable non-uniform scale around center.
pub struct PaintVarScaleAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scaleX: F2Dot14;
    pub scaleY: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 19;
    pub const BYTE_LEN: usize = 16;
    pub static fn read(data: FontData): PaintVarScaleAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarScaleAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintVarScaleAroundCenter { data: data, paintOffset: try cur.readOffset24(), scaleX: try cur.readF2Dot14(), scaleY: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 20: `PaintScaleUniform` — static uniform scale around origin.
pub struct PaintScaleUniform {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scale: F2Dot14;
    pub const FORMAT: u8 = 20;
    pub const BYTE_LEN: usize = 6;
    pub static fn read(data: FontData): PaintScaleUniform! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintScaleUniform.FORMAT) return ReadError.InvalidFormat;
        return PaintScaleUniform { data: data, paintOffset: try cur.readOffset24(), scale: try cur.readF2Dot14() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 21: `PaintVarScaleUniform` — variable uniform scale around origin.
pub struct PaintVarScaleUniform {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scale: F2Dot14;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 21;
    pub const BYTE_LEN: usize = 10;
    pub static fn read(data: FontData): PaintVarScaleUniform! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarScaleUniform.FORMAT) return ReadError.InvalidFormat;
        return PaintVarScaleUniform { data: data, paintOffset: try cur.readOffset24(), scale: try cur.readF2Dot14(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 22: `PaintScaleUniformAroundCenter` — static uniform scale around center.
pub struct PaintScaleUniformAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scale: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub const FORMAT: u8 = 22;
    pub const BYTE_LEN: usize = 10;
    pub static fn read(data: FontData): PaintScaleUniformAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintScaleUniformAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintScaleUniformAroundCenter { data: data, paintOffset: try cur.readOffset24(), scale: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 23: `PaintVarScaleUniformAroundCenter` — variable uniform scale around center.
pub struct PaintVarScaleUniformAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub scale: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 23;
    pub const BYTE_LEN: usize = 14;
    pub static fn read(data: FontData): PaintVarScaleUniformAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarScaleUniformAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintVarScaleUniformAroundCenter { data: data, paintOffset: try cur.readOffset24(), scale: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
}

/// Format 24: `PaintRotate` — static rotation around origin (`angle * 180°`).
pub struct PaintRotate {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub angle: F2Dot14;
    pub const FORMAT: u8 = 24;
    pub const BYTE_LEN: usize = 6;
    pub static fn read(data: FontData): PaintRotate! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintRotate.FORMAT) return ReadError.InvalidFormat;
        return PaintRotate { data: data, paintOffset: try cur.readOffset24(), angle: try cur.readF2Dot14() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn angleDegrees(): f32 { return _.angle.toF32() * 180.0; }
}

/// Format 25: `PaintVarRotate` — variable rotation around origin.
pub struct PaintVarRotate {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub angle: F2Dot14;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 25;
    pub const BYTE_LEN: usize = 10;
    pub static fn read(data: FontData): PaintVarRotate! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarRotate.FORMAT) return ReadError.InvalidFormat;
        return PaintVarRotate { data: data, paintOffset: try cur.readOffset24(), angle: try cur.readF2Dot14(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn angleDegrees(): f32 { return _.angle.toF32() * 180.0; }
}

/// Format 26: `PaintRotateAroundCenter` — static rotation around `(centerX, centerY)`.
pub struct PaintRotateAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub angle: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub const FORMAT: u8 = 26;
    pub const BYTE_LEN: usize = 10;
    pub static fn read(data: FontData): PaintRotateAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintRotateAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintRotateAroundCenter { data: data, paintOffset: try cur.readOffset24(), angle: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn angleDegrees(): f32 { return _.angle.toF32() * 180.0; }
}

/// Format 27: `PaintVarRotateAroundCenter` — variable rotation around center.
pub struct PaintVarRotateAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub angle: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 27;
    pub const BYTE_LEN: usize = 14;
    pub static fn read(data: FontData): PaintVarRotateAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarRotateAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintVarRotateAroundCenter { data: data, paintOffset: try cur.readOffset24(), angle: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn angleDegrees(): f32 { return _.angle.toF32() * 180.0; }
}

/// Format 28: `PaintSkew` — static skew around origin.
pub struct PaintSkew {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub xSkewAngle: F2Dot14;
    pub ySkewAngle: F2Dot14;
    pub const FORMAT: u8 = 28;
    pub const BYTE_LEN: usize = 8;
    pub static fn read(data: FontData): PaintSkew! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintSkew.FORMAT) return ReadError.InvalidFormat;
        return PaintSkew { data: data, paintOffset: try cur.readOffset24(), xSkewAngle: try cur.readF2Dot14(), ySkewAngle: try cur.readF2Dot14() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn xSkewDegrees(): f32 { return _.xSkewAngle.toF32() * 180.0; }
    pub fn ySkewDegrees(): f32 { return _.ySkewAngle.toF32() * 180.0; }
}

/// Format 29: `PaintVarSkew` — variable skew around origin.
pub struct PaintVarSkew {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub xSkewAngle: F2Dot14;
    pub ySkewAngle: F2Dot14;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 29;
    pub const BYTE_LEN: usize = 12;
    pub static fn read(data: FontData): PaintVarSkew! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarSkew.FORMAT) return ReadError.InvalidFormat;
        return PaintVarSkew { data: data, paintOffset: try cur.readOffset24(), xSkewAngle: try cur.readF2Dot14(), ySkewAngle: try cur.readF2Dot14(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn xSkewDegrees(): f32 { return _.xSkewAngle.toF32() * 180.0; }
    pub fn ySkewDegrees(): f32 { return _.ySkewAngle.toF32() * 180.0; }
}

/// Format 30: `PaintSkewAroundCenter` — static skew around `(centerX, centerY)`.
pub struct PaintSkewAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub xSkewAngle: F2Dot14;
    pub ySkewAngle: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub const FORMAT: u8 = 30;
    pub const BYTE_LEN: usize = 12;
    pub static fn read(data: FontData): PaintSkewAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintSkewAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintSkewAroundCenter { data: data, paintOffset: try cur.readOffset24(), xSkewAngle: try cur.readF2Dot14(), ySkewAngle: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn xSkewDegrees(): f32 { return _.xSkewAngle.toF32() * 180.0; }
    pub fn ySkewDegrees(): f32 { return _.ySkewAngle.toF32() * 180.0; }
}

/// Format 31: `PaintVarSkewAroundCenter` — variable skew around center.
pub struct PaintVarSkewAroundCenter {
    pub data: FontData;
    pub paintOffset: Offset24;
    pub xSkewAngle: F2Dot14;
    pub ySkewAngle: F2Dot14;
    pub centerX: FWord;
    pub centerY: FWord;
    pub varIndexBase: u32;
    pub const FORMAT: u8 = 31;
    pub const BYTE_LEN: usize = 16;
    pub static fn read(data: FontData): PaintVarSkewAroundCenter! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintVarSkewAroundCenter.FORMAT) return ReadError.InvalidFormat;
        return PaintVarSkewAroundCenter { data: data, paintOffset: try cur.readOffset24(), xSkewAngle: try cur.readF2Dot14(), ySkewAngle: try cur.readF2Dot14(), centerX: try cur.readFWord(), centerY: try cur.readFWord(), varIndexBase: try cur.readU32() };
    }
    pub fn paint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.paintOffset)); }
    pub fn xSkewDegrees(): f32 { return _.xSkewAngle.toF32() * 180.0; }
    pub fn ySkewDegrees(): f32 { return _.ySkewAngle.toF32() * 180.0; }
}

/// Format 32: `PaintComposite` — composites `sourcePaint` over `backdropPaint` using `compositeMode`.
pub struct PaintComposite {
    pub data: FontData;
    pub sourcePaintOffset: Offset24;
    pub compositeMode: CompositeMode;
    pub backdropPaintOffset: Offset24;
    pub const FORMAT: u8 = 32;
    pub const BYTE_LEN: usize = 8;
    pub static fn read(data: FontData): PaintComposite! {
        let cur = data.cursor();
        if (try cur.readU8() != PaintComposite.FORMAT) return ReadError.InvalidFormat;
        const srcOff = try cur.readOffset24();
        const mode = try compositeModeFromU8(try cur.readU8());
        const dstOff = try cur.readOffset24();
        return PaintComposite { data: data, sourcePaintOffset: srcOff, compositeMode: mode, backdropPaintOffset: dstOff };
    }
    pub fn sourcePaint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.sourcePaintOffset)); }
    pub fn backdropPaint(): Paint! { return Paint.read(try _.data.resolveOffset24(_.backdropPaintOffset)); }
}

// ============================================================================
// Unified `Paint` Handle (Zero-Copy Discriminated View over All 32 Formats)
// ============================================================================

/// Zero-copy COLRv1 `Paint` table handle supporting all 32 OpenType Paint formats.
pub struct Paint {
    pub format: PaintFormat;
    pub rawFormat: u8;
    pub data: FontData;

    /// Validate the format byte and minimum byte length, returning a `Paint` handle.
    pub static fn read(data: FontData): Paint! {
        const rawFmt = try data.readU8(0);
        const fmt = try paintFormatFromU8(rawFmt);
        const minLen = Paint.minByteLenForFormat(fmt);
        if (data.len() < minLen) {
            return ReadError.OutOfBounds;
        }
        return Paint {
            format: fmt,
            rawFormat: rawFmt,
            data: data,
        };
    }

    /// Minimum fixed byte length of a given `PaintFormat`.
    pub static fn minByteLenForFormat(fmt: PaintFormat): usize {
        return switch (fmt) {
            PaintFormat.ColrLayers => PaintColrLayers.BYTE_LEN,
            PaintFormat.Solid => PaintSolid.BYTE_LEN,
            PaintFormat.VarSolid => PaintVarSolid.BYTE_LEN,
            PaintFormat.LinearGradient => PaintLinearGradient.BYTE_LEN,
            PaintFormat.VarLinearGradient => PaintVarLinearGradient.BYTE_LEN,
            PaintFormat.RadialGradient => PaintRadialGradient.BYTE_LEN,
            PaintFormat.VarRadialGradient => PaintVarRadialGradient.BYTE_LEN,
            PaintFormat.SweepGradient => PaintSweepGradient.BYTE_LEN,
            PaintFormat.VarSweepGradient => PaintVarSweepGradient.BYTE_LEN,
            PaintFormat.Glyph => PaintGlyph.BYTE_LEN,
            PaintFormat.ColrGlyph => PaintColrGlyph.BYTE_LEN,
            PaintFormat.Transform => PaintTransform.BYTE_LEN,
            PaintFormat.VarTransform => PaintVarTransform.BYTE_LEN,
            PaintFormat.Translate => PaintTranslate.BYTE_LEN,
            PaintFormat.VarTranslate => PaintVarTranslate.BYTE_LEN,
            PaintFormat.Scale => PaintScale.BYTE_LEN,
            PaintFormat.VarScale => PaintVarScale.BYTE_LEN,
            PaintFormat.ScaleAroundCenter => PaintScaleAroundCenter.BYTE_LEN,
            PaintFormat.VarScaleAroundCenter => PaintVarScaleAroundCenter.BYTE_LEN,
            PaintFormat.ScaleUniform => PaintScaleUniform.BYTE_LEN,
            PaintFormat.VarScaleUniform => PaintVarScaleUniform.BYTE_LEN,
            PaintFormat.ScaleUniformAroundCenter => PaintScaleUniformAroundCenter.BYTE_LEN,
            PaintFormat.VarScaleUniformAroundCenter => PaintVarScaleUniformAroundCenter.BYTE_LEN,
            PaintFormat.Rotate => PaintRotate.BYTE_LEN,
            PaintFormat.VarRotate => PaintVarRotate.BYTE_LEN,
            PaintFormat.RotateAroundCenter => PaintRotateAroundCenter.BYTE_LEN,
            PaintFormat.VarRotateAroundCenter => PaintVarRotateAroundCenter.BYTE_LEN,
            PaintFormat.Skew => PaintSkew.BYTE_LEN,
            PaintFormat.VarSkew => PaintVarSkew.BYTE_LEN,
            PaintFormat.SkewAroundCenter => PaintSkewAroundCenter.BYTE_LEN,
            PaintFormat.VarSkewAroundCenter => PaintVarSkewAroundCenter.BYTE_LEN,
            PaintFormat.Composite => PaintComposite.BYTE_LEN,
        };
    }

    /// Returns `true` if this paint format carries variation deltas (`Var*`).
    pub fn isVariable(): bool {
        return switch (_.format) {
            PaintFormat.VarSolid,
            PaintFormat.VarLinearGradient,
            PaintFormat.VarRadialGradient,
            PaintFormat.VarSweepGradient,
            PaintFormat.VarTransform,
            PaintFormat.VarTranslate,
            PaintFormat.VarScale,
            PaintFormat.VarScaleAroundCenter,
            PaintFormat.VarScaleUniform,
            PaintFormat.VarScaleUniformAroundCenter,
            PaintFormat.VarRotate,
            PaintFormat.VarRotateAroundCenter,
            PaintFormat.VarSkew,
            PaintFormat.VarSkewAroundCenter => true,
            else => false,
        };
    }

    /// Returns `true` if this paint is a leaf color/gradient fill (formats 2..9).
    pub fn isFill(): bool {
        return _.rawFormat >= 2 && _.rawFormat <= 9;
    }

    /// Returns `true` if this paint is a transform wrapper (formats 12..31).
    pub fn isTransform(): bool {
        return _.rawFormat >= 12 && _.rawFormat <= 31;
    }

    pub fn asColrLayers(): PaintColrLayers! { return PaintColrLayers.read(_.data); }
    pub fn asSolid(): PaintSolid! { return PaintSolid.read(_.data); }
    pub fn asVarSolid(): PaintVarSolid! { return PaintVarSolid.read(_.data); }
    pub fn asLinearGradient(): PaintLinearGradient! { return PaintLinearGradient.read(_.data); }
    pub fn asVarLinearGradient(): PaintVarLinearGradient! { return PaintVarLinearGradient.read(_.data); }
    pub fn asRadialGradient(): PaintRadialGradient! { return PaintRadialGradient.read(_.data); }
    pub fn asVarRadialGradient(): PaintVarRadialGradient! { return PaintVarRadialGradient.read(_.data); }
    pub fn asSweepGradient(): PaintSweepGradient! { return PaintSweepGradient.read(_.data); }
    pub fn asVarSweepGradient(): PaintVarSweepGradient! { return PaintVarSweepGradient.read(_.data); }
    pub fn asGlyph(): PaintGlyph! { return PaintGlyph.read(_.data); }
    pub fn asColrGlyph(): PaintColrGlyph! { return PaintColrGlyph.read(_.data); }
    pub fn asTransform(): PaintTransform! { return PaintTransform.read(_.data); }
    pub fn asVarTransform(): PaintVarTransform! { return PaintVarTransform.read(_.data); }
    pub fn asTranslate(): PaintTranslate! { return PaintTranslate.read(_.data); }
    pub fn asVarTranslate(): PaintVarTranslate! { return PaintVarTranslate.read(_.data); }
    pub fn asScale(): PaintScale! { return PaintScale.read(_.data); }
    pub fn asVarScale(): PaintVarScale! { return PaintVarScale.read(_.data); }
    pub fn asScaleAroundCenter(): PaintScaleAroundCenter! { return PaintScaleAroundCenter.read(_.data); }
    pub fn asVarScaleAroundCenter(): PaintVarScaleAroundCenter! { return PaintVarScaleAroundCenter.read(_.data); }
    pub fn asScaleUniform(): PaintScaleUniform! { return PaintScaleUniform.read(_.data); }
    pub fn asVarScaleUniform(): PaintVarScaleUniform! { return PaintVarScaleUniform.read(_.data); }
    pub fn asScaleUniformAroundCenter(): PaintScaleUniformAroundCenter! { return PaintScaleUniformAroundCenter.read(_.data); }
    pub fn asVarScaleUniformAroundCenter(): PaintVarScaleUniformAroundCenter! { return PaintVarScaleUniformAroundCenter.read(_.data); }
    pub fn asRotate(): PaintRotate! { return PaintRotate.read(_.data); }
    pub fn asVarRotate(): PaintVarRotate! { return PaintVarRotate.read(_.data); }
    pub fn asRotateAroundCenter(): PaintRotateAroundCenter! { return PaintRotateAroundCenter.read(_.data); }
    pub fn asVarRotateAroundCenter(): PaintVarRotateAroundCenter! { return PaintVarRotateAroundCenter.read(_.data); }
    pub fn asSkew(): PaintSkew! { return PaintSkew.read(_.data); }
    pub fn asVarSkew(): PaintVarSkew! { return PaintVarSkew.read(_.data); }
    pub fn asSkewAroundCenter(): PaintSkewAroundCenter! { return PaintSkewAroundCenter.read(_.data); }
    pub fn asVarSkewAroundCenter(): PaintVarSkewAroundCenter! { return PaintVarSkewAroundCenter.read(_.data); }
    pub fn asComposite(): PaintComposite! { return PaintComposite.read(_.data); }

    /// For single-child paint nodes (`PaintGlyph` and formats 12..31), resolve the child `Paint`.
    pub fn childPaint(): Paint?! {
        if (_.rawFormat == 10 || (_.rawFormat >= 12 && _.rawFormat <= 31)) {
            const off = try _.data.readOffset24(1);
            const sub = try _.data.resolveOffset24(off);
            return try Paint.read(sub);
        }
        return null;
    }
}

// ============================================================================
// COLR — Color Table (Version 0 & Version 1)
// ============================================================================

/// Summary statistics gathered during a safe COLRv1 paint graph validation walk.
pub struct PaintGraphStats {
    pub nodeCount: usize;
    pub maxDepth: usize;
    pub hasVariablePaints: bool;
    pub glyphRefs: usize;
    pub colrGlyphRefs: usize;
    pub compositeNodes: usize;
    pub gradientNodes: usize;
}

/// The `COLR` (Color) table — supports both COLRv0 and COLRv1.
pub struct Colr {
    pub data: FontData;
    pub version: u16;
    pub numBaseGlyphRecords: u16;
    pub baseGlyphRecordsOffset: Offset32;
    pub layerRecordsOffset: Offset32;
    pub numLayerRecords: u16;
    // Version 1 optional offsets (Offset32.NULL for version 0)
    pub baseGlyphListOffset: Offset32;
    pub layerListOffset: Offset32;
    pub clipListOffset: Offset32;
    pub varIdxMapOffset: Offset32;
    pub itemVariationStoreOffset: Offset32;

    pub const TAG: Tag = Tag.new(['C', 'O', 'L', 'R']);
    pub const V0_HEADER_LEN: usize = 14;
    pub const V1_HEADER_LEN: usize = 34;

    /// Parse a `COLR` table from `data`.
    pub static fn read(data: FontData): Colr! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version > 1) {
            return ReadError.InvalidVersion;
        }
        const numBaseGlyphRecords = try cur.readU16();
        const baseGlyphRecordsOffset = try cur.readOffset32();
        const layerRecordsOffset = try cur.readOffset32();
        const numLayerRecords = try cur.readU16();

        let baseGlyphListOffset = Offset32.NULL;
        let layerListOffset = Offset32.NULL;
        let clipListOffset = Offset32.NULL;
        let varIdxMapOffset = Offset32.NULL;
        let itemVariationStoreOffset = Offset32.NULL;

        if (version >= 1) {
            baseGlyphListOffset = try cur.readOffset32();
            layerListOffset = try cur.readOffset32();
            clipListOffset = try cur.readOffset32();
            varIdxMapOffset = try cur.readOffset32();
            itemVariationStoreOffset = try cur.readOffset32();
        }

        // Validate COLRv0 arrays if non-empty.
        if (numBaseGlyphRecords > 0) {
            if (baseGlyphRecordsOffset.isNull()) return ReadError.NullOffset;
            const bOff = baseGlyphRecordsOffset.toUsize();
            const bLen = @as(usize, numBaseGlyphRecords) * BaseGlyphRecord.RAW_BYTE_LEN;
            if (bOff > data.len() || bLen > data.len() - bOff) {
                return ReadError.OutOfBounds;
            }
        }
        if (numLayerRecords > 0) {
            if (layerRecordsOffset.isNull()) return ReadError.NullOffset;
            const lOff = layerRecordsOffset.toUsize();
            const lLen = @as(usize, numLayerRecords) * LayerRecord.RAW_BYTE_LEN;
            if (lOff > data.len() || lLen > data.len() - lOff) {
                return ReadError.OutOfBounds;
            }
        }

        return Colr {
            data: data,
            version: version,
            numBaseGlyphRecords: numBaseGlyphRecords,
            baseGlyphRecordsOffset: baseGlyphRecordsOffset,
            layerRecordsOffset: layerRecordsOffset,
            numLayerRecords: numLayerRecords,
            baseGlyphListOffset: baseGlyphListOffset,
            layerListOffset: layerListOffset,
            clipListOffset: clipListOffset,
            varIdxMapOffset: varIdxMapOffset,
            itemVariationStoreOffset: itemVariationStoreOffset,
        };
    }

    pub fn isV1(): bool {
        return _.version >= 1;
    }

    // ---- COLRv0 Accessors ----

    /// Read the COLRv0 `BaseGlyphRecord` at `index`.
    pub fn baseGlyphRecord(index: usize): BaseGlyphRecord? {
        if (index >= @as(usize, _.numBaseGlyphRecords)) return null;
        if (_.baseGlyphRecordsOffset.isNull()) return null;
        const off = _.baseGlyphRecordsOffset.toUsize() + index * BaseGlyphRecord.RAW_BYTE_LEN;
        return BaseGlyphRecord.read(_.data, off) catch return null;
    }

    /// Binary search the sorted COLRv0 `BaseGlyphRecord` table for `glyphId`.
    pub fn findV0BaseGlyph(glyphId: GlyphId16): BaseGlyphRecord? {
        if (_.numBaseGlyphRecords == 0 || _.baseGlyphRecordsOffset.isNull()) return null;
        let lo: usize = 0;
        let hi: usize = @as(usize, _.numBaseGlyphRecords);
        const target = glyphId.toU16();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.baseGlyphRecord(mid) orelse return null;
            const cur = rec.glyphId.toU16();
            if (cur == target) {
                return rec;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Read a COLRv0 `LayerRecord` at `index`.
    pub fn layerRecord(index: usize): LayerRecord? {
        if (index >= @as(usize, _.numLayerRecords)) return null;
        if (_.layerRecordsOffset.isNull()) return null;
        const off = _.layerRecordsOffset.toUsize() + index * LayerRecord.RAW_BYTE_LEN;
        return LayerRecord.read(_.data, off) catch return null;
    }

    /// Read the `i`-th layer (0-based relative to `rec.firstLayerIndex`) of a COLRv0 base glyph.
    pub fn v0GlyphLayer(rec: BaseGlyphRecord, layerOffset: usize): LayerRecord? {
        if (layerOffset >= @as(usize, rec.numLayers)) return null;
        return _.layerRecord(@as(usize, rec.firstLayerIndex) + layerOffset);
    }

    // ---- COLRv1 Accessors ----

    /// Resolve the COLRv1 `BaseGlyphList`, or `null` if not present.
    pub fn baseGlyphList(): BaseGlyphList?! {
        if (_.version < 1 || _.baseGlyphListOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.baseGlyphListOffset);
        return try BaseGlyphList.read(sub);
    }

    /// Resolve the COLRv1 `LayerList`, or `null` if not present.
    pub fn layerList(): LayerList?! {
        if (_.version < 1 || _.layerListOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.layerListOffset);
        return try LayerList.read(sub);
    }

    /// Resolve the COLRv1 `ClipList`, or `null` if not present.
    pub fn clipList(): ClipList?! {
        if (_.version < 1 || _.clipListOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.clipListOffset);
        return try ClipList.read(sub);
    }

    /// Return the raw `FontData` slice for `DeltaSetIndexMap`, if present.
    pub fn varIndexMapData(): FontData?! {
        if (_.version < 1 || _.varIdxMapOffset.isNull()) return null;
        return try _.data.resolveOffset32(_.varIdxMapOffset);
    }

    /// Return the raw `FontData` slice for `ItemVariationStore`, if present.
    pub fn itemVariationStoreData(): FontData?! {
        if (_.version < 1 || _.itemVariationStoreOffset.isNull()) return null;
        return try _.data.resolveOffset32(_.itemVariationStoreOffset);
    }

    /// Look up a COLRv1 root `Paint` for `glyphId`.
    pub fn v1Paint(glyphId: GlyphId16): Paint?! {
        if (bgl := try _.baseGlyphList()) {
            return bgl.findPaint(glyphId);
        }
        return null;
    }

    /// Look up the COLRv1 `ClipBox` for `glyphId`, if a `ClipList` is present.
    pub fn v1ClipBox(glyphId: GlyphId16): ClipBox?! {
        if (cl := try _.clipList()) {
            return cl.clipBoxForGlyph(glyphId);
        }
        return null;
    }

    /// Returns `true` if `glyphId` has either a COLRv1 or COLRv0 color representation.
    pub fn containsGlyph(glyphId: GlyphId16): bool {
        if (_.version >= 1 && !_.baseGlyphListOffset.isNull()) {
            const bglOpt = _.baseGlyphList() catch null;
            if (bgl := bglOpt) {
                if (bgl.findRecord(glyphId) != null) return true;
            }
        }
        return _.findV0BaseGlyph(glyphId) != null;
    }

    /// Validate and collect statistics on a COLRv1 paint subgraph rooted at `glyphId`,
    /// enforcing `Limits.MAX_COLR_DEPTH` and `Limits.MAX_COLR_VISITS`.
    pub fn validatePaintGraph(glyphId: GlyphId16): PaintGraphStats! {
        const rootOpt = try _.v1Paint(glyphId);
        const root = rootOpt orelse return ReadError.GlyphNotFound;
        const layers = try _.layerList();
        const bgl = try _.baseGlyphList();

        let stats = PaintGraphStats {
            nodeCount: 0,
            maxDepth: 0,
            hasVariablePaints: false,
            glyphRefs: 0,
            colrGlyphRefs: 0,
            compositeNodes: 0,
            gradientNodes: 0,
        };
        try _.walkPaint(root, 0, layers, bgl, &stats);
        return stats;
    }

    fn walkPaint(
        paint: Paint,
        depth: usize,
        layers: LayerList?,
        bgl: BaseGlyphList?,
        stats: *PaintGraphStats,
    ): void! {
        if (depth > Limits.MAX_COLR_DEPTH) {
            return ReadError.NestingLimitExceeded;
        }
        if (stats.nodeCount >= Limits.MAX_COLR_VISITS) {
            return ReadError.CycleDetected;
        }
        stats.nodeCount += 1;
        if (depth > stats.maxDepth) {
            stats.maxDepth = depth;
        }
        if (paint.isVariable()) {
            stats.hasVariablePaints = true;
        }

        switch (paint.format) {
            PaintFormat.ColrLayers => {
                const pl = try paint.asColrLayers();
                const ll = layers orelse return ReadError.NullOffset;
                const start = @as(usize, pl.firstLayerIndex);
                const end = pl.endLayerIndex();
                if (end > ll.len()) return ReadError.OutOfBounds;
                let idx = start;
                while (idx < end) {
                    const child = try ll.paint(idx);
                    try _.walkPaint(child, depth + 1, layers, bgl, stats);
                    idx += 1;
                }
            },
            PaintFormat.Solid => {
                * = try paint.asSolid();
            },
            PaintFormat.VarSolid => {
                * = try paint.asVarSolid();
            },
            PaintFormat.LinearGradient => {
                stats.gradientNodes += 1;
                const lg = try paint.asLinearGradient();
                * = try lg.colorLine();
            },
            PaintFormat.VarLinearGradient => {
                stats.gradientNodes += 1;
                const lg = try paint.asVarLinearGradient();
                * = try lg.colorLine();
            },
            PaintFormat.RadialGradient => {
                stats.gradientNodes += 1;
                const rg = try paint.asRadialGradient();
                * = try rg.colorLine();
            },
            PaintFormat.VarRadialGradient => {
                stats.gradientNodes += 1;
                const rg = try paint.asVarRadialGradient();
                * = try rg.colorLine();
            },
            PaintFormat.SweepGradient => {
                stats.gradientNodes += 1;
                const sg = try paint.asSweepGradient();
                * = try sg.colorLine();
            },
            PaintFormat.VarSweepGradient => {
                stats.gradientNodes += 1;
                const sg = try paint.asVarSweepGradient();
                * = try sg.colorLine();
            },
            PaintFormat.Glyph => {
                stats.glyphRefs += 1;
                const pg = try paint.asGlyph();
                const child = try pg.paint();
                try _.walkPaint(child, depth + 1, layers, bgl, stats);
            },
            PaintFormat.ColrGlyph => {
                stats.colrGlyphRefs += 1;
                const pcg = try paint.asColrGlyph();
                const list = bgl orelse return ReadError.NullOffset;
                const targetOpt = try list.findPaint(pcg.glyphId);
                const target = targetOpt orelse return ReadError.GlyphNotFound;
                try _.walkPaint(target, depth + 1, layers, bgl, stats);
            },
            PaintFormat.Transform => {
                const pt = try paint.asTransform();
                * = try pt.transform();
                const child = try pt.paint();
                try _.walkPaint(child, depth + 1, layers, bgl, stats);
            },
            PaintFormat.VarTransform => {
                const pt = try paint.asVarTransform();
                * = try pt.transform();
                const child = try pt.paint();
                try _.walkPaint(child, depth + 1, layers, bgl, stats);
            },
            PaintFormat.Composite => {
                stats.compositeNodes += 1;
                const pc = try paint.asComposite();
                const src = try pc.sourcePaint();
                const dst = try pc.backdropPaint();
                try _.walkPaint(src, depth + 1, layers, bgl, stats);
                try _.walkPaint(dst, depth + 1, layers, bgl, stats);
            },
            else => {
                if (child := try paint.childPaint()) {
                    try _.walkPaint(child, depth + 1, layers, bgl, stats);
                }
            },
        }
    }
}

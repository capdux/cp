// Bitmap, SVG, and Metadata font tables:
// `sbix`, `CBLC`/`CBDT`, `EBLC`/`EBDT`, `SVG `, and `meta`.
//
// Ported from `read_fonts::tables::{sbix, bitmap, cblc, cbdt, eblc, ebdt, svg, meta}`
// (crates.io/read-fonts@0.47.0).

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
// sbix — Standard Bitmap Graphics Table
// ============================================================================

/// Known graphic payload formats stored in `sbix` glyph records.
pub enum GraphicType {
    Jpg,
    Png,
    Tiff,
    Mask,
    Dupe,
    Flip,
    Unknown,
}

pub fn graphicTypeFromTag(tag: Tag): GraphicType {
    if (tag.eqlStr("jpg ")) return GraphicType.Jpg;
    if (tag.eqlStr("png ")) return GraphicType.Png;
    if (tag.eqlStr("tiff")) return GraphicType.Tiff;
    if (tag.eqlStr("mask")) return GraphicType.Mask;
    if (tag.eqlStr("dupe")) return GraphicType.Dupe;
    if (tag.eqlStr("flip")) return GraphicType.Flip;
    return GraphicType.Unknown;
}

pub fn graphicTypeToTag(gt: GraphicType): Tag {
    return switch (gt) {
        GraphicType.Jpg => Tag.new(['j', 'p', 'g', ' ']),
        GraphicType.Png => Tag.new(['p', 'n', 'g', ' ']),
        GraphicType.Tiff => Tag.new(['t', 'i', 'f', 'f']),
        GraphicType.Mask => Tag.new(['m', 'a', 's', 'k']),
        GraphicType.Dupe => Tag.new(['d', 'u', 'p', 'e']),
        GraphicType.Flip => Tag.new(['f', 'l', 'i', 'p']),
        GraphicType.Unknown => Tag.new(['?', '?', '?', '?']),
    };
}

/// A single bitmap glyph record inside an `SbixStrike`.
pub struct SbixGlyph {
    pub originOffsetX: i16;
    pub originOffsetY: i16;
    pub graphicTypeTag: Tag;
    pub graphicType: GraphicType;
    pub data: FontData;

    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): SbixGlyph! {
        let cur = data.cursor();
        const originX = try cur.readI16();
        const originY = try cur.readI16();
        const tag = try cur.readTag();
        const payload = cur.remainingData();
        return SbixGlyph {
            originOffsetX: originX,
            originOffsetY: originY,
            graphicTypeTag: tag,
            graphicType: graphicTypeFromTag(tag),
            data: payload,
        };
    }

    /// Raw image payload bytes (PNG/JPEG/TIFF/mask or 2-byte duplicate glyph ID).
    pub fn payloadBytes(): []const u8 {
        return _.data.asBytes();
    }

    /// If `graphicType == GraphicType.Dupe`, return the referenced `GlyphId16`.
    pub fn duplicateGlyphId(): GlyphId16? {
        if (_.graphicType != GraphicType.Dupe) return null;
        return _.data.readGlyphId16(0) catch return null;
    }

    /// Returns `true` if the payload begins with the 8-byte PNG signature.
    pub fn hasPngSignature(): bool {
        const b = _.data.asBytes();
        if (b.len < 8) return false;
        return b[0] == 0x89 && b[1] == 0x50 && b[2] == 0x4E && b[3] == 0x47 &&
            b[4] == 0x0D && b[5] == 0x0A && b[6] == 0x1A && b[7] == 0x0A;
    }

    /// Returns `true` if the payload begins with the JPEG SOI marker (`FF D8`).
    pub fn hasJpegSignature(): bool {
        const b = _.data.asBytes();
        if (b.len < 2) return false;
        return b[0] == 0xFF && b[1] == 0xD8;
    }
}

/// A single PPEM strike table inside `sbix`.
pub struct SbixStrike {
    pub data: FontData;
    pub ppem: u16;
    pub ppi: u16;
    pub numGlyphs: u16;

    pub const HEADER_LEN: usize = 4;

    /// Parse an `SbixStrike` given `numGlyphs` from `maxp`.
    pub static fn read(data: FontData, numGlyphs: u16): SbixStrike! {
        let cur = data.cursor();
        const ppem = try cur.readU16();
        const ppi = try cur.readU16();
        const offsetCount = @as(usize, numGlyphs) + 1;
        const required = SbixStrike.HEADER_LEN + offsetCount * 4;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return SbixStrike {
            data: data,
            ppem: ppem,
            ppi: ppi,
            numGlyphs: numGlyphs,
        };
    }

    /// Return the `U32Array` of `(numGlyphs + 1)` glyph data offsets.
    pub fn glyphDataOffsets(): U32Array! {
        return U32Array.new(_.data, SbixStrike.HEADER_LEN, @as(usize, _.numGlyphs) + 1);
    }

    /// Raw glyph data range `[start, end)` for `glyphId`, or `null` if glyph has no bitmap.
    pub fn glyphDataRange(glyphId: GlyphId16): ([2]usize)? {
        const gid = glyphId.toU16();
        if (gid >= _.numGlyphs) return null;
        const offStart = SbixStrike.HEADER_LEN + @as(usize, gid) * 4;
        const start = _.data.readU32(offStart) catch return null;
        const end = _.data.readU32(offStart + 4) catch return null;
        if (end <= start) return null;
        return [@as(usize, start), @as(usize, end)];
    }

    /// Read the direct `SbixGlyph` for `glyphId` without following `dupe` indirections.
    pub fn glyphDataRaw(glyphId: GlyphId16): SbixGlyph?! {
        const range = _.glyphDataRange(glyphId) orelse return null;
        const sub = try _.data.sliceRangeChecked(range[0], range[1]);
        return try SbixGlyph.read(sub);
    }

    /// Read the `SbixGlyph` for `glyphId`, automatically following `dupe` indirections
    /// up to `Limits.MAX_NESTING_LEVEL` to prevent cycles.
    pub fn glyphData(glyphId: GlyphId16): SbixGlyph?! {
        let current = glyphId;
        let depth: usize = 0;
        while (depth < Limits.MAX_NESTING_LEVEL) {
            const gOpt = try _.glyphDataRaw(current);
            const g = gOpt orelse return null;
            if (g.graphicType != GraphicType.Dupe) {
                return g;
            }
            const nextGid = g.duplicateGlyphId() orelse return ReadError.MalformedData;
            if (nextGid.eql(current)) {
                return ReadError.CycleDetected;
            }
            current = nextGid;
            depth += 1;
        }
        return ReadError.CycleDetected;
    }

    /// Count how many glyphs in this strike contain non-empty bitmap data.
    pub fn populatedGlyphCount(): usize {
        let count: usize = 0;
        let i: u16 = 0;
        while (i < _.numGlyphs) {
            if (_.glyphDataRange(GlyphId16.new(i)) != null) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }
}

/// The `sbix` (Standard Bitmap Graphics) table.
pub struct Sbix {
    pub data: FontData;
    pub version: u16;
    pub flags: u16;
    pub numStrikes: u32;
    pub numGlyphs: u16;

    pub const TAG: Tag = Tag.new(['s', 'b', 'i', 'x']);
    pub const FLAG_DRAW_OUTLINES: u16 = 0x0002;
    pub const HEADER_LEN: usize = 8;

    /// Parse an `sbix` table using `numGlyphs` from `maxp`.
    pub static fn read(data: FontData, numGlyphs: u16): Sbix! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version != 1) {
            return ReadError.InvalidVersion;
        }
        const flags = try cur.readU16();
        const numStrikes = try cur.readU32();
        const required = Sbix.HEADER_LEN + @as(usize, numStrikes) * 4;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Sbix {
            data: data,
            version: version,
            flags: flags,
            numStrikes: numStrikes,
            numGlyphs: numGlyphs,
        };
    }

    pub fn strikeCount(): usize {
        return @as(usize, _.numStrikes);
    }

    pub fn shouldDrawOutlines(): bool {
        return (_.flags & Sbix.FLAG_DRAW_OUTLINES) != 0;
    }

    /// Return the `Offset32Array` of strike offsets.
    pub fn strikeOffsets(): Offset32Array! {
        return Offset32Array.new(_.data, Sbix.HEADER_LEN, @as(usize, _.numStrikes));
    }

    /// Resolve the `SbixStrike` at `index`.
    pub fn strike(index: usize): SbixStrike! {
        if (index >= @as(usize, _.numStrikes)) return ReadError.OutOfBounds;
        const off = try _.data.readOffset32(Sbix.HEADER_LEN + index * 4);
        const sub = try _.data.resolveOffset32(off);
        return SbixStrike.read(sub, _.numGlyphs);
    }

    /// Select the best strike for a requested `targetPpem`: prefers the smallest
    /// strike with `ppem >= targetPpem`, falling back to the largest available strike.
    pub fn bestStrikeForPpem(targetPpem: u16): SbixStrike?! {
        if (_.numStrikes == 0) return null;
        let bestAboveIdx: usize? = null;
        let bestAbovePpem: u16 = 0xFFFF;
        let largestIdx: usize = 0;
        let largestPpem: u16 = 0;

        let i: usize = 0;
        while (i < @as(usize, _.numStrikes)) {
            const s = try _.strike(i);
            if (s.ppem >= targetPpem && s.ppem <= bestAbovePpem) {
                bestAbovePpem = s.ppem;
                bestAboveIdx = i;
            }
            if (s.ppem >= largestPpem) {
                largestPpem = s.ppem;
                largestIdx = i;
            }
            i += 1;
        }
        if (idx := bestAboveIdx) {
            return try _.strike(idx);
        }
        return try _.strike(largestIdx);
    }
}

// ============================================================================
// Shared SBIT Structures: SbitLineMetrics, BigGlyphMetrics, SmallGlyphMetrics,
// BitmapSize, IndexSubtableArray, IndexSubtable (Formats 1..5), BitmapLocation
// ============================================================================

/// Line-level bitmap metrics embedded in `BitmapSize` (12 bytes).
pub struct SbitLineMetrics {
    pub ascender: i8;
    pub descender: i8;
    pub widthMax: u8;
    pub caretSlopeNumerator: i8;
    pub caretSlopeDenominator: i8;
    pub caretOffset: i8;
    pub minOriginSb: i8;
    pub minAdvanceSb: i8;
    pub maxBeforeBl: i8;
    pub minAfterBl: i8;
    pub pad1: i8;
    pub pad2: i8;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn read(data: FontData, offset: usize): SbitLineMetrics! {
        let cur = try data.cursorAt(offset);
        return SbitLineMetrics {
            ascender: try cur.readI8(),
            descender: try cur.readI8(),
            widthMax: try cur.readU8(),
            caretSlopeNumerator: try cur.readI8(),
            caretSlopeDenominator: try cur.readI8(),
            caretOffset: try cur.readI8(),
            minOriginSb: try cur.readI8(),
            minAdvanceSb: try cur.readI8(),
            maxBeforeBl: try cur.readI8(),
            minAfterBl: try cur.readI8(),
            pad1: try cur.readI8(),
            pad2: try cur.readI8(),
        };
    }

    pub fn lineHeight(): i16 {
        return @as(i16, _.ascender) - @as(i16, _.descender);
    }
}

/// Full horizontal & vertical bitmap glyph metrics (8 bytes).
pub struct BigGlyphMetrics {
    pub height: u8;
    pub width: u8;
    pub horiBearingX: i8;
    pub horiBearingY: i8;
    pub horiAdvance: u8;
    pub vertBearingX: i8;
    pub vertBearingY: i8;
    pub vertAdvance: u8;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn zero(): BigGlyphMetrics {
        return BigGlyphMetrics {
            height: 0,
            width: 0,
            horiBearingX: 0,
            horiBearingY: 0,
            horiAdvance: 0,
            vertBearingX: 0,
            vertBearingY: 0,
            vertAdvance: 0,
        };
    }

    pub static fn read(data: FontData, offset: usize): BigGlyphMetrics! {
        let cur = try data.cursorAt(offset);
        return BigGlyphMetrics {
            height: try cur.readU8(),
            width: try cur.readU8(),
            horiBearingX: try cur.readI8(),
            horiBearingY: try cur.readI8(),
            horiAdvance: try cur.readU8(),
            vertBearingX: try cur.readI8(),
            vertBearingY: try cur.readI8(),
            vertAdvance: try cur.readU8(),
        };
    }

    /// Convert to `SmallGlyphMetrics` using horizontal bearings and advance.
    pub fn toSmallHori(): SmallGlyphMetrics {
        return SmallGlyphMetrics {
            height: _.height,
            width: _.width,
            bearingX: _.horiBearingX,
            bearingY: _.horiBearingY,
            advance: _.horiAdvance,
        };
    }
}

/// Compact single-direction bitmap glyph metrics (5 bytes).
pub struct SmallGlyphMetrics {
    pub height: u8;
    pub width: u8;
    pub bearingX: i8;
    pub bearingY: i8;
    pub advance: u8;

    pub const RAW_BYTE_LEN: usize = 5;

    pub static fn zero(): SmallGlyphMetrics {
        return SmallGlyphMetrics {
            height: 0,
            width: 0,
            bearingX: 0,
            bearingY: 0,
            advance: 0,
        };
    }

    pub static fn read(data: FontData, offset: usize): SmallGlyphMetrics! {
        let cur = try data.cursorAt(offset);
        return SmallGlyphMetrics {
            height: try cur.readU8(),
            width: try cur.readU8(),
            bearingX: try cur.readI8(),
            bearingY: try cur.readI8(),
            advance: try cur.readU8(),
        };
    }

    /// Promote to `BigGlyphMetrics` (populating horizontal fields).
    pub fn toBigHori(): BigGlyphMetrics {
        return BigGlyphMetrics {
            height: _.height,
            width: _.width,
            horiBearingX: _.bearingX,
            horiBearingY: _.bearingY,
            horiAdvance: _.advance,
            vertBearingX: 0,
            vertBearingY: 0,
            vertAdvance: 0,
        };
    }
}

/// A single `BitmapSize` strike descriptor in `CBLC` / `EBLC` (48 bytes).
pub struct BitmapSize {
    pub indexSubtableArrayOffset: u32;
    pub indexTablesSize: u32;
    pub numberOfIndexSubtables: u32;
    pub colorRef: u32;
    pub hori: SbitLineMetrics;
    pub vert: SbitLineMetrics;
    pub startGlyphIndex: GlyphId16;
    pub endGlyphIndex: GlyphId16;
    pub ppemX: u8;
    pub ppemY: u8;
    pub bitDepth: u8;
    pub flags: i8;

    pub const RAW_BYTE_LEN: usize = 48;
    pub const FLAG_HORIZONTAL: i8 = 0x01;
    pub const FLAG_VERTICAL: i8 = 0x02;

    pub static fn read(data: FontData, offset: usize): BitmapSize! {
        let cur = try data.cursorAt(offset);
        const arrayOff = try cur.readU32();
        const tablesSize = try cur.readU32();
        const numSubtables = try cur.readU32();
        const colorRef = try cur.readU32();
        const hori = try SbitLineMetrics.read(data, offset + 16);
        const vert = try SbitLineMetrics.read(data, offset + 28);
        try cur.seek(offset + 40);
        const startGid = try cur.readGlyphId16();
        const endGid = try cur.readGlyphId16();
        const ppemX = try cur.readU8();
        const ppemY = try cur.readU8();
        const bitDepth = try cur.readU8();
        const flags = try cur.readI8();
        return BitmapSize {
            indexSubtableArrayOffset: arrayOff,
            indexTablesSize: tablesSize,
            numberOfIndexSubtables: numSubtables,
            colorRef: colorRef,
            hori: hori,
            vert: vert,
            startGlyphIndex: startGid,
            endGlyphIndex: endGid,
            ppemX: ppemX,
            ppemY: ppemY,
            bitDepth: bitDepth,
            flags: flags,
        };
    }

    pub fn isHorizontal(): bool {
        return (_.flags & BitmapSize.FLAG_HORIZONTAL) != 0;
    }

    pub fn isVertical(): bool {
        return (_.flags & BitmapSize.FLAG_VERTICAL) != 0;
    }

    pub fn containsGlyph(glyphId: GlyphId16): bool {
        const g = glyphId.toU16();
        return g >= _.startGlyphIndex.toU16() && g <= _.endGlyphIndex.toU16();
    }

    /// Resolve the `IndexSubtableArray` for this strike from the parent `CBLC`/`EBLC` table data.
    pub fn subtableArray(tableData: FontData): IndexSubtableArray! {
        const start = @as(usize, _.indexSubtableArrayOffset);
        const size = @as(usize, _.indexTablesSize);
        const sub = try tableData.readSubData(start, size);
        return IndexSubtableArray.read(sub, _.numberOfIndexSubtables);
    }

    /// Look up the `BitmapLocation` for `glyphId` within this strike.
    pub fn location(tableData: FontData, glyphId: GlyphId16): BitmapLocation?! {
        if (!_.containsGlyph(glyphId)) return null;
        const arr = try _.subtableArray(tableData);
        return arr.location(glyphId);
    }
}

/// An 8-byte entry inside `IndexSubtableArray`.
pub struct IndexSubtableRecord {
    pub firstGlyphIndex: GlyphId16;
    pub lastGlyphIndex: GlyphId16;
    pub additionalOffsetToIndexSubtable: u32;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): IndexSubtableRecord! {
        return IndexSubtableRecord {
            firstGlyphIndex: try data.readGlyphId16(offset),
            lastGlyphIndex: try data.readGlyphId16(offset + 2),
            additionalOffsetToIndexSubtable: try data.readU32(offset + 4),
        };
    }

    pub fn containsGlyph(glyphId: GlyphId16): bool {
        const g = glyphId.toU16();
        return g >= _.firstGlyphIndex.toU16() && g <= _.lastGlyphIndex.toU16();
    }
}

/// Resolved location of a single glyph's bitmap payload inside `CBDT` / `EBDT`.
pub struct BitmapLocation {
    pub glyphId: GlyphId16;
    pub imageFormat: u16;
    pub dataOffset: usize;
    pub dataSize: usize;
    pub hasSharedMetrics: bool;
    pub sharedMetrics: BigGlyphMetrics;

    pub fn isEmpty(): bool {
        return _.dataSize == 0;
    }

    pub fn endOffset(): usize {
        return _.dataOffset + _.dataSize;
    }
}

/// Sparse `(glyphId, sbitOffset)` pair used by `IndexSubtable` Format 4.
pub struct GlyphIdOffsetPair {
    pub glyphId: GlyphId16;
    pub sbitOffset: u16;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): GlyphIdOffsetPair! {
        return GlyphIdOffsetPair {
            glyphId: try data.readGlyphId16(offset),
            sbitOffset: try data.readU16(offset + 2),
        };
    }
}

/// Discriminant for the 5 OpenType SBIT `IndexSubtable` formats (1..=5).
pub enum IndexSubtableFormat {
    Format1,
    Format2,
    Format3,
    Format4,
    Format5,
}

pub fn indexSubtableFormatFromU16(raw: u16): IndexSubtableFormat! {
    return switch (raw) {
        1 => IndexSubtableFormat.Format1,
        2 => IndexSubtableFormat.Format2,
        3 => IndexSubtableFormat.Format3,
        4 => IndexSubtableFormat.Format4,
        5 => IndexSubtableFormat.Format5,
        else => ReadError.InvalidFormat,
    };
}

/// An SBIT `IndexSubtable` supporting all 5 formats (Formats 1, 2, 3, 4, and 5).
pub struct IndexSubtable {
    pub data: FontData;
    pub format: IndexSubtableFormat;
    pub indexFormat: u16;
    pub imageFormat: u16;
    pub imageDataOffset: u32;
    pub firstGlyphIndex: GlyphId16;
    pub lastGlyphIndex: GlyphId16;

    pub const HEADER_LEN: usize = 8;

    pub static fn read(
        data: FontData,
        firstGlyphIndex: GlyphId16,
        lastGlyphIndex: GlyphId16,
    ): IndexSubtable! {
        let cur = data.cursor();
        const indexFormat = try cur.readU16();
        const fmt = try indexSubtableFormatFromU16(indexFormat);
        const imageFormat = try cur.readU16();
        const imageDataOffset = try cur.readU32();
        if (lastGlyphIndex.toU16() < firstGlyphIndex.toU16()) {
            return ReadError.MalformedData;
        }
        return IndexSubtable {
            data: data,
            format: fmt,
            indexFormat: indexFormat,
            imageFormat: imageFormat,
            imageDataOffset: imageDataOffset,
            firstGlyphIndex: firstGlyphIndex,
            lastGlyphIndex: lastGlyphIndex,
        };
    }

    /// Number of glyphs in the `[firstGlyphIndex..=lastGlyphIndex]` range.
    pub fn rangeGlyphCount(): usize {
        return @as(usize, _.lastGlyphIndex.toU16()) - @as(usize, _.firstGlyphIndex.toU16()) + 1;
    }

    /// Resolve the `BitmapLocation` for `glyphId` across Formats 1..5.
    pub fn location(glyphId: GlyphId16): BitmapLocation?! {
        const g = glyphId.toU16();
        const first = _.firstGlyphIndex.toU16();
        const last = _.lastGlyphIndex.toU16();
        if (g < first || g > last) return null;

        return switch (_.format) {
            IndexSubtableFormat.Format1 => _.locationFormat1(glyphId, @as(usize, g - first)),
            IndexSubtableFormat.Format2 => _.locationFormat2(glyphId, @as(usize, g - first)),
            IndexSubtableFormat.Format3 => _.locationFormat3(glyphId, @as(usize, g - first)),
            IndexSubtableFormat.Format4 => _.locationFormat4(glyphId),
            IndexSubtableFormat.Format5 => _.locationFormat5(glyphId),
        };
    }

    fn locationFormat1(glyphId: GlyphId16, index: usize): BitmapLocation?! {
        const offPos = IndexSubtable.HEADER_LEN + index * 4;
        const startRel = try _.data.readU32(offPos);
        const endRel = try _.data.readU32(offPos + 4);
        if (endRel < startRel) return ReadError.MalformedData;
        if (endRel == startRel) return null;
        return BitmapLocation {
            glyphId: glyphId,
            imageFormat: _.imageFormat,
            dataOffset: @as(usize, _.imageDataOffset) + @as(usize, startRel),
            dataSize: @as(usize, endRel - startRel),
            hasSharedMetrics: false,
            sharedMetrics: BigGlyphMetrics.zero(),
        };
    }

    fn locationFormat2(glyphId: GlyphId16, index: usize): BitmapLocation?! {
        const imageSize = try _.data.readU32(IndexSubtable.HEADER_LEN);
        const metrics = try BigGlyphMetrics.read(_.data, IndexSubtable.HEADER_LEN + 4);
        if (imageSize == 0) return null;
        return BitmapLocation {
            glyphId: glyphId,
            imageFormat: _.imageFormat,
            dataOffset: @as(usize, _.imageDataOffset) + index * @as(usize, imageSize),
            dataSize: @as(usize, imageSize),
            hasSharedMetrics: true,
            sharedMetrics: metrics,
        };
    }

    fn locationFormat3(glyphId: GlyphId16, index: usize): BitmapLocation?! {
        const offPos = IndexSubtable.HEADER_LEN + index * 2;
        const startRel = try _.data.readU16(offPos);
        const endRel = try _.data.readU16(offPos + 2);
        if (endRel < startRel) return ReadError.MalformedData;
        if (endRel == startRel) return null;
        return BitmapLocation {
            glyphId: glyphId,
            imageFormat: _.imageFormat,
            dataOffset: @as(usize, _.imageDataOffset) + @as(usize, startRel),
            dataSize: @as(usize, endRel - startRel),
            hasSharedMetrics: false,
            sharedMetrics: BigGlyphMetrics.zero(),
        };
    }

    fn locationFormat4(glyphId: GlyphId16): BitmapLocation?! {
        const numGlyphs = try _.data.readU32(IndexSubtable.HEADER_LEN);
        const arrayStart = IndexSubtable.HEADER_LEN + 4;
        const required = arrayStart + (@as(usize, numGlyphs) + 1) * GlyphIdOffsetPair.RAW_BYTE_LEN;
        if (required > _.data.len()) return ReadError.OutOfBounds;

        // Binary search the sorted glyphArray[0..numGlyphs].
        let lo: usize = 0;
        let hi: usize = @as(usize, numGlyphs);
        const target = glyphId.toU16();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const pair = try GlyphIdOffsetPair.read(_.data, arrayStart + mid * 4);
            const cur = pair.glyphId.toU16();
            if (cur == target) {
                const nextPair = try GlyphIdOffsetPair.read(_.data, arrayStart + (mid + 1) * 4);
                if (nextPair.sbitOffset < pair.sbitOffset) return ReadError.MalformedData;
                if (nextPair.sbitOffset == pair.sbitOffset) return null;
                return BitmapLocation {
                    glyphId: glyphId,
                    imageFormat: _.imageFormat,
                    dataOffset: @as(usize, _.imageDataOffset) + @as(usize, pair.sbitOffset),
                    dataSize: @as(usize, nextPair.sbitOffset - pair.sbitOffset),
                    hasSharedMetrics: false,
                    sharedMetrics: BigGlyphMetrics.zero(),
                };
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn locationFormat5(glyphId: GlyphId16): BitmapLocation?! {
        const imageSize = try _.data.readU32(IndexSubtable.HEADER_LEN);
        const metrics = try BigGlyphMetrics.read(_.data, IndexSubtable.HEADER_LEN + 4);
        const numGlyphs = try _.data.readU32(IndexSubtable.HEADER_LEN + 12);
        const arrayStart = IndexSubtable.HEADER_LEN + 16;
        const glyphs = try GlyphId16Array.new(_.data, arrayStart, @as(usize, numGlyphs));
        if (idx := glyphs.binarySearch(glyphId)) {
            if (imageSize == 0) return null;
            return BitmapLocation {
                glyphId: glyphId,
                imageFormat: _.imageFormat,
                dataOffset: @as(usize, _.imageDataOffset) + idx * @as(usize, imageSize),
                dataSize: @as(usize, imageSize),
                hasSharedMetrics: true,
                sharedMetrics: metrics,
            };
        }
        return null;
    }
}

/// Array of `IndexSubtableRecord`s and their associated `IndexSubtable` bodies.
pub struct IndexSubtableArray {
    pub data: FontData;
    pub count: u32;

    pub static fn read(data: FontData, count: u32): IndexSubtableArray! {
        const required = @as(usize, count) * IndexSubtableRecord.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return IndexSubtableArray {
            data: data,
            count: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn record(index: usize): IndexSubtableRecord? {
        if (index >= _.len()) return null;
        return IndexSubtableRecord.read(_.data, index * IndexSubtableRecord.RAW_BYTE_LEN) catch return null;
    }

    /// Resolve the `IndexSubtable` at `index`.
    pub fn subtable(index: usize): IndexSubtable! {
        const rec = _.record(index) orelse return ReadError.OutOfBounds;
        const sub = try _.data.splitOffChecked(@as(usize, rec.additionalOffsetToIndexSubtable));
        return IndexSubtable.read(sub, rec.firstGlyphIndex, rec.lastGlyphIndex);
    }

    /// Find the `BitmapLocation` for `glyphId` by searching the subtable records.
    pub fn location(glyphId: GlyphId16): BitmapLocation?! {
        let i: usize = 0;
        while (i < _.len()) {
            const rec = _.record(i) orelse break;
            if (rec.containsGlyph(glyphId)) {
                const sub = try _.subtable(i);
                return sub.location(glyphId);
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// BitmapData — Decoded CBDT / EBDT Glyph Bitmap Payload
// ============================================================================

/// Encoding format of a glyph's bitmap payload inside `CBDT` / `EBDT`.
pub enum BitmapContentKind {
    ByteAlignedMask,
    BitAlignedMask,
    Png,
    CompositeComponents,
    RawUnknown,
}

/// Component record for composite bitmap glyphs (formats 8 and 9).
pub struct EbdtComponent {
    pub glyphId: GlyphId16;
    pub xOffset: i8;
    pub yOffset: i8;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): EbdtComponent! {
        return EbdtComponent {
            glyphId: try data.readGlyphId16(offset),
            xOffset: try data.readI8(offset + 2),
            yOffset: try data.readI8(offset + 3),
        };
    }
}

/// Decoded glyph bitmap record extracted from `CBDT` or `EBDT` using a `BitmapLocation`.
pub struct BitmapData {
    pub imageFormat: u16;
    pub contentKind: BitmapContentKind;
    pub hasBigMetrics: bool;
    pub smallMetrics: SmallGlyphMetrics;
    pub bigMetrics: BigGlyphMetrics;
    pub payload: FontData;
    pub componentCount: u16;

    /// Parse a glyph bitmap record at `loc` within `bitmapDataTable` (`CBDT` or `EBDT`).
    pub static fn extract(bitmapDataTable: FontData, loc: BitmapLocation): BitmapData! {
        const slice = try bitmapDataTable.readSubData(loc.dataOffset, loc.dataSize);
        let cur = slice.cursor();

        // Formats 1 & 2: SmallGlyphMetrics + byte/bit-aligned image data
        if (loc.imageFormat == 1 || loc.imageFormat == 2) {
            const sm = try SmallGlyphMetrics.read(slice, 0);
            try cur.advance(SmallGlyphMetrics.RAW_BYTE_LEN);
            const kind = if (loc.imageFormat == 1) BitmapContentKind.ByteAlignedMask else BitmapContentKind.BitAlignedMask;
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: kind,
                hasBigMetrics: false,
                smallMetrics: sm,
                bigMetrics: sm.toBigHori(),
                payload: cur.remainingData(),
                componentCount: 0,
            };
        }

        // Format 5: Bit-aligned image data only (metrics from IndexSubtable Format 2/5)
        if (loc.imageFormat == 5) {
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.BitAlignedMask,
                hasBigMetrics: loc.hasSharedMetrics,
                smallMetrics: loc.sharedMetrics.toSmallHori(),
                bigMetrics: loc.sharedMetrics,
                payload: slice,
                componentCount: 0,
            };
        }

        // Formats 6 & 7: BigGlyphMetrics + byte/bit-aligned image data
        if (loc.imageFormat == 6 || loc.imageFormat == 7) {
            const bm = try BigGlyphMetrics.read(slice, 0);
            try cur.advance(BigGlyphMetrics.RAW_BYTE_LEN);
            const kind = if (loc.imageFormat == 6) BitmapContentKind.ByteAlignedMask else BitmapContentKind.BitAlignedMask;
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: kind,
                hasBigMetrics: true,
                smallMetrics: bm.toSmallHori(),
                bigMetrics: bm,
                payload: cur.remainingData(),
                componentCount: 0,
            };
        }

        // Format 8: SmallGlyphMetrics + 1 pad byte + numComponents + EbdtComponent[]
        if (loc.imageFormat == 8) {
            const sm = try SmallGlyphMetrics.read(slice, 0);
            try cur.advance(SmallGlyphMetrics.RAW_BYTE_LEN + 1);
            const numComp = try cur.readU16();
            const compData = try cur.readSubData(@as(usize, numComp) * EbdtComponent.RAW_BYTE_LEN);
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.CompositeComponents,
                hasBigMetrics: false,
                smallMetrics: sm,
                bigMetrics: sm.toBigHori(),
                payload: compData,
                componentCount: numComp,
            };
        }

        // Format 9: BigGlyphMetrics + numComponents + EbdtComponent[]
        if (loc.imageFormat == 9) {
            const bm = try BigGlyphMetrics.read(slice, 0);
            try cur.advance(BigGlyphMetrics.RAW_BYTE_LEN);
            const numComp = try cur.readU16();
            const compData = try cur.readSubData(@as(usize, numComp) * EbdtComponent.RAW_BYTE_LEN);
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.CompositeComponents,
                hasBigMetrics: true,
                smallMetrics: bm.toSmallHori(),
                bigMetrics: bm,
                payload: compData,
                componentCount: numComp,
            };
        }

        // Format 17 (CBDT): SmallGlyphMetrics + u32 dataLen + PNG bytes
        if (loc.imageFormat == 17) {
            const sm = try SmallGlyphMetrics.read(slice, 0);
            try cur.advance(SmallGlyphMetrics.RAW_BYTE_LEN);
            const dataLen = try cur.readU32();
            const pngData = try cur.readSubData(@as(usize, dataLen));
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.Png,
                hasBigMetrics: false,
                smallMetrics: sm,
                bigMetrics: sm.toBigHori(),
                payload: pngData,
                componentCount: 0,
            };
        }

        // Format 18 (CBDT): BigGlyphMetrics + u32 dataLen + PNG bytes
        if (loc.imageFormat == 18) {
            const bm = try BigGlyphMetrics.read(slice, 0);
            try cur.advance(BigGlyphMetrics.RAW_BYTE_LEN);
            const dataLen = try cur.readU32();
            const pngData = try cur.readSubData(@as(usize, dataLen));
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.Png,
                hasBigMetrics: true,
                smallMetrics: bm.toSmallHori(),
                bigMetrics: bm,
                payload: pngData,
                componentCount: 0,
            };
        }

        // Format 19 (CBDT): Metrics in CBLC + u32 dataLen + PNG bytes
        if (loc.imageFormat == 19) {
            const dataLen = try cur.readU32();
            const pngData = try cur.readSubData(@as(usize, dataLen));
            return BitmapData {
                imageFormat: loc.imageFormat,
                contentKind: BitmapContentKind.Png,
                hasBigMetrics: loc.hasSharedMetrics,
                smallMetrics: loc.sharedMetrics.toSmallHori(),
                bigMetrics: loc.sharedMetrics,
                payload: pngData,
                componentCount: 0,
            };
        }

        return ReadError.InvalidFormat;
    }

    /// Raw image or mask bytes.
    pub fn bytes(): []const u8 {
        return _.payload.asBytes();
    }

    /// Read the `i`-th `EbdtComponent` for composite formats 8 and 9.
    pub fn component(index: usize): EbdtComponent? {
        if (_.contentKind != BitmapContentKind.CompositeComponents) return null;
        if (index >= @as(usize, _.componentCount)) return null;
        return EbdtComponent.read(_.payload, index * EbdtComponent.RAW_BYTE_LEN) catch return null;
    }

    /// Width in pixels from the active metrics.
    pub fn width(): u8 {
        return if (_.hasBigMetrics) _.bigMetrics.width else _.smallMetrics.width;
    }

    /// Height in pixels from the active metrics.
    pub fn height(): u8 {
        return if (_.hasBigMetrics) _.bigMetrics.height else _.smallMetrics.height;
    }
}

// ============================================================================
// CBLC, CBDT, EBLC, EBDT Tables
// ============================================================================

/// The `CBLC` (Color Bitmap Location) table — version 3.0.
pub struct Cblc {
    pub data: FontData;
    pub majorVersion: u16;
    pub minorVersion: u16;
    pub numSizes: u32;

    pub const TAG: Tag = Tag.new(['C', 'B', 'L', 'C']);
    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): Cblc! {
        let cur = data.cursor();
        const major = try cur.readU16();
        const minor = try cur.readU16();
        if (major != 3 || minor != 0) {
            return ReadError.InvalidVersion;
        }
        const numSizes = try cur.readU32();
        const required = Cblc.HEADER_LEN + @as(usize, numSizes) * BitmapSize.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Cblc {
            data: data,
            majorVersion: major,
            minorVersion: minor,
            numSizes: numSizes,
        };
    }

    pub fn sizeCount(): usize {
        return @as(usize, _.numSizes);
    }

    pub fn bitmapSize(index: usize): BitmapSize? {
        if (index >= _.sizeCount()) return null;
        const off = Cblc.HEADER_LEN + index * BitmapSize.RAW_BYTE_LEN;
        return BitmapSize.read(_.data, off) catch return null;
    }

    /// Locate `glyphId` in strike `sizeIndex`.
    pub fn location(sizeIndex: usize, glyphId: GlyphId16): BitmapLocation?! {
        const bs = _.bitmapSize(sizeIndex) orelse return ReadError.OutOfBounds;
        return bs.location(_.data, glyphId);
    }

    /// Find the strike index whose `ppemY` best matches `targetPpem`.
    pub fn bestSizeIndexForPpem(targetPpem: u8): usize? {
        if (_.numSizes == 0) return null;
        let bestAboveIdx: usize? = null;
        let bestAbovePpem: u8 = 255;
        let largestIdx: usize = 0;
        let largestPpem: u8 = 0;
        let i: usize = 0;
        while (i < _.sizeCount()) {
            if (bs := _.bitmapSize(i)) {
                if (bs.ppemY >= targetPpem && bs.ppemY <= bestAbovePpem) {
                    bestAbovePpem = bs.ppemY;
                    bestAboveIdx = i;
                }
                if (bs.ppemY >= largestPpem) {
                    largestPpem = bs.ppemY;
                    largestIdx = i;
                }
            }
            i += 1;
        }
        if (idx := bestAboveIdx) return idx;
        return largestIdx;
    }
}

/// The `CBDT` (Color Bitmap Data) table — version 3.0.
pub struct Cbdt {
    pub data: FontData;
    pub majorVersion: u16;
    pub minorVersion: u16;

    pub const TAG: Tag = Tag.new(['C', 'B', 'D', 'T']);
    pub const HEADER_LEN: usize = 4;

    pub static fn read(data: FontData): Cbdt! {
        let cur = data.cursor();
        const major = try cur.readU16();
        const minor = try cur.readU16();
        if (major != 3 || minor != 0) {
            return ReadError.InvalidVersion;
        }
        return Cbdt {
            data: data,
            majorVersion: major,
            minorVersion: minor,
        };
    }

    /// Extract a glyph's `BitmapData` using a `BitmapLocation` obtained from `Cblc`.
    pub fn dataForLocation(loc: BitmapLocation): BitmapData! {
        return BitmapData.extract(_.data, loc);
    }
}

/// The `EBLC` (Embedded Bitmap Location) table — version 2.0.
pub struct Eblc {
    pub data: FontData;
    pub majorVersion: u16;
    pub minorVersion: u16;
    pub numSizes: u32;

    pub const TAG: Tag = Tag.new(['E', 'B', 'L', 'C']);
    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): Eblc! {
        let cur = data.cursor();
        const major = try cur.readU16();
        const minor = try cur.readU16();
        if (major != 2 || minor != 0) {
            return ReadError.InvalidVersion;
        }
        const numSizes = try cur.readU32();
        const required = Eblc.HEADER_LEN + @as(usize, numSizes) * BitmapSize.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Eblc {
            data: data,
            majorVersion: major,
            minorVersion: minor,
            numSizes: numSizes,
        };
    }

    pub fn sizeCount(): usize {
        return @as(usize, _.numSizes);
    }

    pub fn bitmapSize(index: usize): BitmapSize? {
        if (index >= _.sizeCount()) return null;
        const off = Eblc.HEADER_LEN + index * BitmapSize.RAW_BYTE_LEN;
        return BitmapSize.read(_.data, off) catch return null;
    }

    /// Locate `glyphId` in strike `sizeIndex`.
    pub fn location(sizeIndex: usize, glyphId: GlyphId16): BitmapLocation?! {
        const bs = _.bitmapSize(sizeIndex) orelse return ReadError.OutOfBounds;
        return bs.location(_.data, glyphId);
    }

    /// Find the strike index whose `ppemY` best matches `targetPpem`.
    pub fn bestSizeIndexForPpem(targetPpem: u8): usize? {
        if (_.numSizes == 0) return null;
        let bestAboveIdx: usize? = null;
        let bestAbovePpem: u8 = 255;
        let largestIdx: usize = 0;
        let largestPpem: u8 = 0;
        let i: usize = 0;
        while (i < _.sizeCount()) {
            if (bs := _.bitmapSize(i)) {
                if (bs.ppemY >= targetPpem && bs.ppemY <= bestAbovePpem) {
                    bestAbovePpem = bs.ppemY;
                    bestAboveIdx = i;
                }
                if (bs.ppemY >= largestPpem) {
                    largestPpem = bs.ppemY;
                    largestIdx = i;
                }
            }
            i += 1;
        }
        if (idx := bestAboveIdx) return idx;
        return largestIdx;
    }
}

/// The `EBDT` (Embedded Bitmap Data) table — version 2.0.
pub struct Ebdt {
    pub data: FontData;
    pub majorVersion: u16;
    pub minorVersion: u16;

    pub const TAG: Tag = Tag.new(['E', 'B', 'D', 'T']);
    pub const HEADER_LEN: usize = 4;

    pub static fn read(data: FontData): Ebdt! {
        let cur = data.cursor();
        const major = try cur.readU16();
        const minor = try cur.readU16();
        if (major != 2 || minor != 0) {
            return ReadError.InvalidVersion;
        }
        return Ebdt {
            data: data,
            majorVersion: major,
            minorVersion: minor,
        };
    }

    /// Extract a glyph's `BitmapData` using a `BitmapLocation` obtained from `Eblc`.
    pub fn dataForLocation(loc: BitmapLocation): BitmapData! {
        return BitmapData.extract(_.data, loc);
    }
}

// ============================================================================
// SVG  — Scalable Vector Graphics Table
// ============================================================================

/// A single entry in `SvgDocumentList` mapping a glyph range to an SVG document (12 bytes).
pub struct SvgDocumentRecord {
    pub startGlyphId: GlyphId16;
    pub endGlyphId: GlyphId16;
    pub svgDocOffset: u32;
    pub svgDocLength: u32;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn read(data: FontData, offset: usize): SvgDocumentRecord! {
        let cur = try data.cursorAt(offset);
        const startGid = try cur.readGlyphId16();
        const endGid = try cur.readGlyphId16();
        const docOff = try cur.readU32();
        const docLen = try cur.readU32();
        if (endGid.toU16() < startGid.toU16()) {
            return ReadError.MalformedData;
        }
        return SvgDocumentRecord {
            startGlyphId: startGid,
            endGlyphId: endGid,
            svgDocOffset: docOff,
            svgDocLength: docLen,
        };
    }

    pub fn containsGlyph(glyphId: GlyphId16): bool {
        const g = glyphId.toU16();
        return g >= _.startGlyphId.toU16() && g <= _.endGlyphId.toU16();
    }

    pub fn glyphCount(): usize {
        return @as(usize, _.endGlyphId.toU16()) - @as(usize, _.startGlyphId.toU16()) + 1;
    }
}

/// The `SVGDocumentList` subtable containing sorted `SvgDocumentRecord`s and SVG payloads.
pub struct SvgDocumentList {
    pub data: FontData;
    pub numEntries: u16;

    pub const HEADER_LEN: usize = 2;

    pub static fn read(data: FontData): SvgDocumentList! {
        const numEntries = try data.readU16(0);
        const required = SvgDocumentList.HEADER_LEN + @as(usize, numEntries) * SvgDocumentRecord.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return SvgDocumentList {
            data: data,
            numEntries: numEntries,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numEntries);
    }

    pub fn isEmpty(): bool {
        return _.numEntries == 0;
    }

    pub fn record(index: usize): SvgDocumentRecord? {
        if (index >= _.len()) return null;
        const off = SvgDocumentList.HEADER_LEN + index * SvgDocumentRecord.RAW_BYTE_LEN;
        return SvgDocumentRecord.read(_.data, off) catch return null;
    }

    /// Resolve the raw SVG document bytes (UTF-8 XML or gzip-compressed XML) for `rec`.
    pub fn documentBytes(rec: SvgDocumentRecord): ([]const u8)! {
        return _.data.readBytes(@as(usize, rec.svgDocOffset), @as(usize, rec.svgDocLength));
    }

    /// Binary search for the `SvgDocumentRecord` covering `glyphId`.
    pub fn findRecord(glyphId: GlyphId16): SvgDocumentRecord? {
        let lo: usize = 0;
        let hi: usize = _.len();
        const target = glyphId.toU16();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.record(mid) orelse return null;
            if (target < rec.startGlyphId.toU16()) {
                hi = mid;
            } else if (target > rec.endGlyphId.toU16()) {
                lo = mid + 1;
            } else {
                return rec;
            }
        }
        return null;
    }

    /// Look up and return the SVG document bytes for `glyphId`, or `null` if not present.
    pub fn glyphData(glyphId: GlyphId16): ([]const u8)?! {
        if (rec := _.findRecord(glyphId)) {
            return try _.documentBytes(rec);
        }
        return null;
    }

    /// Returns `true` if `bytes` starts with the gzip magic header (`0x1F 0x8B`).
    pub static fn isGzipCompressed(bytes: []const u8): bool {
        return bytes.len >= 2 && bytes[0] == 0x1F && bytes[1] == 0x8B;
    }
}

/// The `SVG ` (Scalable Vector Graphics) table.
pub struct Svg {
    pub data: FontData;
    pub version: u16;
    pub svgDocumentListOffset: Offset32;
    pub reserved: u32;

    pub const TAG: Tag = Tag.new(['S', 'V', 'G', ' ']);
    pub const HEADER_LEN: usize = 10;

    pub static fn read(data: FontData): Svg! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version != 0) {
            return ReadError.InvalidVersion;
        }
        const docListOff = try cur.readOffset32();
        const reserved = try cur.readU32();
        return Svg {
            data: data,
            version: version,
            svgDocumentListOffset: docListOff,
            reserved: reserved,
        };
    }

    /// Resolve the `SvgDocumentList` subtable.
    pub fn documentList(): SvgDocumentList! {
        const sub = try _.data.resolveOffset32(_.svgDocumentListOffset);
        return SvgDocumentList.read(sub);
    }

    /// Convenience helper: return the SVG document bytes for `glyphId`.
    pub fn glyphData(glyphId: GlyphId16): ([]const u8)?! {
        const list = try _.documentList();
        return list.glyphData(glyphId);
    }
}

// ============================================================================
// meta — Font Metadata Table
// ============================================================================

/// Discriminant for decoded `meta` table values.
pub enum MetadataKind {
    /// Comma-separated list of BCP-47 script-language tags (`dlng` or `slng`).
    ScriptLangTags,
    /// UTF-8 text metadata (e.g. `desc`).
    Text,
    /// Uninterpreted raw binary payload (e.g. `appl`, `bild`, custom tags).
    Binary,
}

/// Decoded value of a `meta` table entry.
pub struct MetadataValue {
    pub tag: Tag;
    pub kind: MetadataKind;
    pub data: FontData;

    pub static fn fromRecord(tag: Tag, data: FontData): MetadataValue {
        let kind = MetadataKind.Binary;
        if (tag.eqlStr("dlng") || tag.eqlStr("slng")) {
            kind = MetadataKind.ScriptLangTags;
        } else if (tag.eqlStr("desc")) {
            kind = MetadataKind.Text;
        }
        return MetadataValue {
            tag: tag,
            kind: kind,
            data: data,
        };
    }

    pub fn asBytes(): []const u8 {
        return _.data.asBytes();
    }

    pub fn len(): usize {
        return _.data.len();
    }

    pub fn isScriptLangTags(): bool {
        return _.kind == MetadataKind.ScriptLangTags;
    }

    /// Count comma-separated script-language tags (trimmed of ASCII whitespace).
    pub fn scriptLangTagCount(): usize {
        if (!_.isScriptLangTags()) return 0;
        const bytes = _.data.asBytes();
        if (bytes.len == 0) return 0;
        let count: usize = 0;
        let i: usize = 0;
        let inToken = false;
        while (i < bytes.len) {
            const c = bytes[i];
            if (c == ',') {
                inToken = false;
            } else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                if (!inToken) {
                    count += 1;
                    inToken = true;
                }
            }
            i += 1;
        }
        return count;
    }

    /// Retrieve the `index`-th trimmed script-language tag slice from a `dlng`/`slng` payload.
    pub fn scriptLangTagAt(index: usize): ([]const u8)? {
        if (!_.isScriptLangTags()) return null;
        const bytes = _.data.asBytes();
        let currentIdx: usize = 0;
        let pos: usize = 0;
        while (pos < bytes.len) {
            // Find end of comma-delimited segment.
            let segEnd = pos;
            while (segEnd < bytes.len && bytes[segEnd] != ',') {
                segEnd += 1;
            }
            // Trim leading/trailing ASCII whitespace.
            let s = pos;
            while (s < segEnd && (bytes[s] == ' ' || bytes[s] == '\t' || bytes[s] == '\r' || bytes[s] == '\n')) {
                s += 1;
            }
            let e = segEnd;
            while (e > s && (bytes[e - 1] == ' ' || bytes[e - 1] == '\t' || bytes[e - 1] == '\r' || bytes[e - 1] == '\n')) {
                e -= 1;
            }
            if (e > s) {
                if (currentIdx == index) {
                    return bytes[s..e];
                }
                currentIdx += 1;
            }
            pos = if (segEnd < bytes.len) segEnd + 1 else bytes.len;
        }
        return null;
    }
}

/// A single 12-byte `DataMapRecord` in the `meta` table.
pub struct DataMapRecord {
    pub tag: Tag;
    pub dataOffset: Offset32;
    pub dataLength: u32;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn read(data: FontData, offset: usize): DataMapRecord! {
        let cur = try data.cursorAt(offset);
        return DataMapRecord {
            tag: try cur.readTag(),
            dataOffset: try cur.readOffset32(),
            dataLength: try cur.readU32(),
        };
    }

    /// Resolve this record's payload slice relative to the `meta` table base.
    pub fn resolveValue(metaData: FontData): MetadataValue! {
        const sub = try metaData.readSubData(_.dataOffset.toUsize(), @as(usize, _.dataLength));
        return MetadataValue.fromRecord(_.tag, sub);
    }
}

/// The `meta` (Metadata) table.
pub struct Meta {
    pub data: FontData;
    pub version: u32;
    pub flags: u32;
    pub reserved: u32;
    pub dataMapsCount: u32;

    pub const TAG: Tag = Tag.new(['m', 'e', 't', 'a']);
    pub const TAG_DLNG: Tag = Tag.new(['d', 'l', 'n', 'g']);
    pub const TAG_SLNG: Tag = Tag.new(['s', 'l', 'n', 'g']);
    pub const HEADER_LEN: usize = 16;

    pub static fn read(data: FontData): Meta! {
        let cur = data.cursor();
        const version = try cur.readU32();
        if (version != 1) {
            return ReadError.InvalidVersion;
        }
        const flags = try cur.readU32();
        const reserved = try cur.readU32();
        const count = try cur.readU32();
        const required = Meta.HEADER_LEN + @as(usize, count) * DataMapRecord.RAW_BYTE_LEN;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Meta {
            data: data,
            version: version,
            flags: flags,
            reserved: reserved,
            dataMapsCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.dataMapsCount);
    }

    pub fn isEmpty(): bool {
        return _.dataMapsCount == 0;
    }

    pub fn dataMap(index: usize): DataMapRecord? {
        if (index >= _.len()) return null;
        const off = Meta.HEADER_LEN + index * DataMapRecord.RAW_BYTE_LEN;
        return DataMapRecord.read(_.data, off) catch return null;
    }

    /// Look up a `DataMapRecord` by `tag`.
    pub fn findRecord(tag: Tag): DataMapRecord? {
        let i: usize = 0;
        while (i < _.len()) {
            const rec = _.dataMap(i) orelse break;
            if (rec.tag.eql(tag)) return rec;
            i += 1;
        }
        return null;
    }

    /// Resolve the `MetadataValue` for `tag`, or `null` if absent.
    pub fn valueForTag(tag: Tag): MetadataValue?! {
        if (rec := _.findRecord(tag)) {
            return try rec.resolveValue(_.data);
        }
        return null;
    }

    /// Convenience helper for `dlng` (design languages).
    pub fn designLanguages(): MetadataValue?! {
        return _.valueForTag(Meta.TAG_DLNG);
    }

    /// Convenience helper for `slng` (supported languages).
    pub fn supportedLanguages(): MetadataValue?! {
        return _.valueForTag(Meta.TAG_SLNG);
    }
}

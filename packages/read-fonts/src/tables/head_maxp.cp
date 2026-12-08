// OpenType core header, glyph profile, and device/hinting metadata tables:
// `head`, `maxp`, `gasp`, `hdmx`, `LTSH`, `PCLT`, `VDMX`, and `DSIG`.
//
// Ported from `read_fonts::tables::{head, maxp, gasp, hdmx, dsig}`
// (crates.io/read-fonts@0.47.0) plus OpenType spec readers for `LTSH`, `PCLT`, and `VDMX`.

const std = @import("std");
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
    checkedMulUsize,
    checkedAddUsize,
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
    LongDateTime,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
} from "../../../font-types/src/index.cp";

// ============================================================================
// `head` — Font Header Table
// ============================================================================

/// Magic number stored in every valid OpenType/TrueType `head` table (`0x5F0F3CF5`).
pub const HEAD_MAGIC_NUMBER: u32 = 0x5F0F3CF5;

/// Fixed byte length of the `head` table (54 bytes).
pub const HEAD_MIN_BYTE_LEN: usize = 54;

/// Format of offsets stored in the `loca` table, indicated by `head.indexToLocFormat`.
pub enum IndexToLocFormat {
    /// Short 16-bit offsets (actual offset = stored value * 2).
    Short,
    /// Long 32-bit offsets (actual offset = stored value).
    Long,
}

/// Helper methods for converting `IndexToLocFormat` to/from raw `i16`.
pub fn indexToLocFormatFromI16(raw: i16): IndexToLocFormat! {
    if (raw == 0) return IndexToLocFormat.Short;
    if (raw == 1) return IndexToLocFormat.Long;
    return ReadError.InvalidFormat;
}

pub fn indexToLocFormatToI16(fmt: IndexToLocFormat): i16 {
    return switch (fmt) {
        .Short => 0,
        .Long => 1,
    };
}

/// Bitflags for the `head.macStyle` field.
pub struct MacStyle {
    pub bits: u16;

    pub const EMPTY: MacStyle = MacStyle { bits: 0 };
    pub const BOLD: MacStyle = MacStyle { bits: 0x0001 };
    pub const ITALIC: MacStyle = MacStyle { bits: 0x0002 };
    pub const UNDERLINE: MacStyle = MacStyle { bits: 0x0004 };
    pub const OUTLINE: MacStyle = MacStyle { bits: 0x0008 };
    pub const SHADOW: MacStyle = MacStyle { bits: 0x0010 };
    pub const CONDENSED: MacStyle = MacStyle { bits: 0x0020 };
    pub const EXTENDED: MacStyle = MacStyle { bits: 0x0040 };
    pub const ALL: MacStyle = MacStyle { bits: 0x007F };

    pub static fn fromBits(bits: u16): MacStyle {
        return MacStyle { bits: bits };
    }

    pub static fn fromBitsTruncate(bits: u16): MacStyle {
        return MacStyle { bits: bits & MacStyle.ALL.bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(other: MacStyle): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: MacStyle): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn unionWith(other: MacStyle): MacStyle {
        return MacStyle { bits: _.bits | other.bits };
    }

    pub fn intersection(other: MacStyle): MacStyle {
        return MacStyle { bits: _.bits & other.bits };
    }

    pub fn difference(other: MacStyle): MacStyle {
        return MacStyle { bits: _.bits & ~other.bits };
    }

    pub fn isBold(): bool {
        return _.contains(MacStyle.BOLD);
    }

    pub fn isItalic(): bool {
        return _.contains(MacStyle.ITALIC);
    }

    pub fn isUnderline(): bool {
        return _.contains(MacStyle.UNDERLINE);
    }

    pub fn isOutline(): bool {
        return _.contains(MacStyle.OUTLINE);
    }

    pub fn isShadow(): bool {
        return _.contains(MacStyle.SHADOW);
    }

    pub fn isCondensed(): bool {
        return _.contains(MacStyle.CONDENSED);
    }

    pub fn isExtended(): bool {
        return _.contains(MacStyle.EXTENDED);
    }

    pub fn eql(other: MacStyle): bool {
        return _.bits == other.bits;
    }
}

/// Bitflags for the `head.flags` field.
pub struct HeadFlags {
    pub bits: u16;

    pub const EMPTY: HeadFlags = HeadFlags { bits: 0 };
    /// Bit 0: Baseline for font at y=0.
    pub const BASELINE_AT_Y0: HeadFlags = HeadFlags { bits: 1 << 0 };
    /// Bit 1: Left sidebearing point at x=0.
    pub const LSB_AT_X0: HeadFlags = HeadFlags { bits: 1 << 1 };
    /// Bit 2: Instructions may depend on point size.
    pub const INSTRUCTIONS_DEPEND_ON_POINT_SIZE: HeadFlags = HeadFlags { bits: 1 << 2 };
    /// Bit 3: Force ppem to integer values for all internal scaler math.
    pub const FORCE_PPEM_TO_INTEGER: HeadFlags = HeadFlags { bits: 1 << 3 };
    /// Bit 4: Instructions may alter advance width.
    pub const INSTRUCTIONS_MAY_ALTER_ADVANCE: HeadFlags = HeadFlags { bits: 1 << 4 };
    /// Bit 5: Font designed for vertical layout (Apple AAT).
    pub const APPLE_VERTICAL_LAYOUT: HeadFlags = HeadFlags { bits: 1 << 5 };
    /// Bit 7: Font requires layout for correct linguistic rendering (Apple AAT).
    pub const APPLE_REQUIRES_LAYOUT: HeadFlags = HeadFlags { bits: 1 << 7 };
    /// Bit 8: AAT font with metamorphosis effects by default.
    pub const APPLE_GX_METAMORPHOSIS: HeadFlags = HeadFlags { bits: 1 << 8 };
    /// Bit 9: Font contains strong right-to-left glyphs (Apple AAT).
    pub const APPLE_STRONG_RTL: HeadFlags = HeadFlags { bits: 1 << 9 };
    /// Bit 10: Font contains Indic-style rearrangement effects (Apple AAT).
    pub const APPLE_INDIC_REARRANGEMENT: HeadFlags = HeadFlags { bits: 1 << 10 };
    /// Bit 11: Font data is lossless (Agfa MicroType Express).
    pub const FONT_DATA_LOSSLESS: HeadFlags = HeadFlags { bits: 1 << 11 };
    /// Bit 12: Font converted (produce compatible metrics).
    pub const FONT_CONVERTED: HeadFlags = HeadFlags { bits: 1 << 12 };
    /// Bit 13: Font optimized for ClearType.
    pub const OPTIMIZED_FOR_CLEARTYPE: HeadFlags = HeadFlags { bits: 1 << 13 };
    /// Bit 14: Last Resort font.
    pub const LAST_RESORT_FONT: HeadFlags = HeadFlags { bits: 1 << 14 };

    pub static fn fromBits(bits: u16): HeadFlags {
        return HeadFlags { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(other: HeadFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: HeadFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn unionWith(other: HeadFlags): HeadFlags {
        return HeadFlags { bits: _.bits | other.bits };
    }

    pub fn hasBaselineAtY0(): bool {
        return _.contains(HeadFlags.BASELINE_AT_Y0);
    }

    pub fn hasLsbAtX0(): bool {
        return _.contains(HeadFlags.LSB_AT_X0);
    }

    pub fn instructionsDependOnPointSize(): bool {
        return _.contains(HeadFlags.INSTRUCTIONS_DEPEND_ON_POINT_SIZE);
    }

    pub fn forcePpemToInteger(): bool {
        return _.contains(HeadFlags.FORCE_PPEM_TO_INTEGER);
    }

    pub fn instructionsMayAlterAdvance(): bool {
        return _.contains(HeadFlags.INSTRUCTIONS_MAY_ALTER_ADVANCE);
    }

    pub fn isOptimizedForClearType(): bool {
        return _.contains(HeadFlags.OPTIMIZED_FOR_CLEARTYPE);
    }

    pub fn isLastResortFont(): bool {
        return _.contains(HeadFlags.LAST_RESORT_FONT);
    }

    pub fn eql(other: HeadFlags): bool {
        return _.bits == other.bits;
    }
}

/// The OpenType [`head`](https://learn.microsoft.com/en-us/typography/opentype/spec/head) table.
///
/// Stores global font metadata including units per em, bounding box, timestamps,
/// style flags, and `loca` table offset format.
pub struct Head {
    pub data: FontData;

    /// Byte offsets for every field in the 54-byte `head` header.
    pub const VERSION_OFFSET: usize = 0;
    pub const FONT_REVISION_OFFSET: usize = 4;
    pub const CHECKSUM_ADJUSTMENT_OFFSET: usize = 8;
    pub const MAGIC_NUMBER_OFFSET: usize = 12;
    pub const FLAGS_OFFSET: usize = 16;
    pub const UNITS_PER_EM_OFFSET: usize = 18;
    pub const CREATED_OFFSET: usize = 20;
    pub const MODIFIED_OFFSET: usize = 28;
    pub const X_MIN_OFFSET: usize = 36;
    pub const Y_MIN_OFFSET: usize = 38;
    pub const X_MAX_OFFSET: usize = 40;
    pub const Y_MAX_OFFSET: usize = 42;
    pub const MAC_STYLE_OFFSET: usize = 44;
    pub const LOWEST_REC_PPEM_OFFSET: usize = 46;
    pub const FONT_DIRECTION_HINT_OFFSET: usize = 48;
    pub const INDEX_TO_LOC_FORMAT_OFFSET: usize = 50;
    pub const GLYPH_DATA_FORMAT_OFFSET: usize = 52;

    /// Parse and validate a `head` table from `FontData`.
    pub static fn read(data: FontData): Head! {
        if (data.len() < HEAD_MIN_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(Head.VERSION_OFFSET);
        if (!ver.compatible(MajorMinor.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        return Head { data: data };
    }

    /// Parse a `head` table and additionally verify the magic number and `unitsPerEm` bounds.
    pub static fn readStrict(data: FontData): Head! {
        const head = try Head.read(data);
        if (!head.hasValidMagicNumber()) {
            return ReadError.MalformedData;
        }
        const upem = head.unitsPerEm();
        if (upem < 16 || upem > 16384) {
            return ReadError.MalformedData;
        }
        const rawFmt = head.indexToLocFormatRaw();
        if (rawFmt != 0 && rawFmt != 1) {
            return ReadError.InvalidFormat;
        }
        return head;
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Major/minor version of the font header table (`1.0`).
    pub fn version(): MajorMinor {
        return _.data.readMajorMinor(Head.VERSION_OFFSET) catch return MajorMinor.VERSION_1_0;
    }

    /// Set by font manufacturer (`Fixed` 16.16).
    pub fn fontRevision(): Fixed {
        return _.data.readFixed(Head.FONT_REVISION_OFFSET) catch return Fixed.ZERO;
    }

    /// Checksum adjustment for the entire font file (`0xB1B0AFBA - fileChecksum`).
    pub fn checksumAdjustment(): u32 {
        return _.data.readU32(Head.CHECKSUM_ADJUSTMENT_OFFSET) catch return 0;
    }

    /// Magic number (expected `0x5F0F3CF5`).
    pub fn magicNumber(): u32 {
        return _.data.readU32(Head.MAGIC_NUMBER_OFFSET) catch return 0;
    }

    /// Returns `true` if `magicNumber == 0x5F0F3CF5`.
    pub fn hasValidMagicNumber(): bool {
        return _.magicNumber() == HEAD_MAGIC_NUMBER;
    }

    /// Raw 16-bit `flags` value.
    pub fn flagsRaw(): u16 {
        return _.data.readU16(Head.FLAGS_OFFSET) catch return 0;
    }

    /// Typed `HeadFlags` bitmask.
    pub fn flags(): HeadFlags {
        return HeadFlags.fromBits(_.flagsRaw());
    }

    /// Valid range is from 16 to 16384 (typically 1000 or 2048).
    pub fn unitsPerEm(): u16 {
        return _.data.readU16(Head.UNITS_PER_EM_OFFSET) catch return 0;
    }

    /// Number of seconds since 12:00 midnight 1904-01-01 UTC.
    pub fn created(): LongDateTime {
        return _.data.readLongDateTime(Head.CREATED_OFFSET) catch return LongDateTime.new(0);
    }

    /// Number of seconds since 12:00 midnight 1904-01-01 UTC.
    pub fn modified(): LongDateTime {
        return _.data.readLongDateTime(Head.MODIFIED_OFFSET) catch return LongDateTime.new(0);
    }

    /// Minimum x coordinate across all glyph bounding boxes.
    pub fn xMin(): i16 {
        return _.data.readI16(Head.X_MIN_OFFSET) catch return 0;
    }

    /// Minimum y coordinate across all glyph bounding boxes.
    pub fn yMin(): i16 {
        return _.data.readI16(Head.Y_MIN_OFFSET) catch return 0;
    }

    /// Maximum x coordinate across all glyph bounding boxes.
    pub fn xMax(): i16 {
        return _.data.readI16(Head.X_MAX_OFFSET) catch return 0;
    }

    /// Maximum y coordinate across all glyph bounding boxes.
    pub fn yMax(): i16 {
        return _.data.readI16(Head.Y_MAX_OFFSET) catch return 0;
    }

    /// Width of the global font bounding box (`xMax - xMin`).
    pub fn bboxWidth(): i32 {
        return @as(i32, _.xMax()) - @as(i32, _.xMin());
    }

    /// Height of the global font bounding box (`yMax - yMin`).
    pub fn bboxHeight(): i32 {
        return @as(i32, _.yMax()) - @as(i32, _.yMin());
    }

    /// Macintosh style bitflags.
    pub fn macStyle(): MacStyle {
        const raw = _.data.readU16(Head.MAC_STYLE_OFFSET) catch return MacStyle.EMPTY;
        return MacStyle.fromBits(raw);
    }

    /// Smallest readable size in pixels.
    pub fn lowestRecPpem(): u16 {
        return _.data.readU16(Head.LOWEST_REC_PPEM_OFFSET) catch return 0;
    }

    /// Deprecated font direction hint (set to 2).
    pub fn fontDirectionHint(): i16 {
        return _.data.readI16(Head.FONT_DIRECTION_HINT_OFFSET) catch return 2;
    }

    /// Raw `indexToLocFormat` integer (0 for short offsets, 1 for long offsets).
    pub fn indexToLocFormatRaw(): i16 {
        return _.data.readI16(Head.INDEX_TO_LOC_FORMAT_OFFSET) catch return 0;
    }

    /// Parsed `IndexToLocFormat` enum (`Short` or `Long`).
    pub fn indexToLocFormat(): IndexToLocFormat! {
        return indexToLocFormatFromI16(_.indexToLocFormatRaw());
    }

    /// Returns `true` if `loca` uses 32-bit long offsets.
    pub fn usesLongLocaOffsets(): bool {
        return _.indexToLocFormatRaw() == 1;
    }

    /// Glyph data format (0 for current format).
    pub fn glyphDataFormat(): i16 {
        return _.data.readI16(Head.GLYPH_DATA_FORMAT_OFFSET) catch return 0;
    }
}

// ============================================================================
// `maxp` — Maximum Profile Table (Version 0.5 and Version 1.0)
// ============================================================================

/// Minimum byte length of a `maxp` v0.5 table (CFF / CFF2 fonts).
pub const MAXP_V05_BYTE_LEN: usize = 6;

/// Minimum byte length of a `maxp` v1.0 table (TrueType outlines).
pub const MAXP_V10_BYTE_LEN: usize = 32;

/// `maxp` Version 0.5 view (used by CFF / CFF2 OpenType fonts).
pub struct Maxp05 {
    pub data: FontData;

    pub static fn read(data: FontData): Maxp05! {
        if (data.len() < MAXP_V05_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = Version16Dot16.fromBits(try data.readU32(0));
        if (!ver.eql(Version16Dot16.VERSION_0_5)) {
            return ReadError.InvalidVersion;
        }
        return Maxp05 { data: data };
    }

    pub fn version(): Version16Dot16 {
        return Version16Dot16.fromBits(_.data.readU32(0) catch return Version16Dot16.VERSION_0_5.raw);
    }

    pub fn numGlyphs(): u16 {
        return _.data.readU16(4) catch return 0;
    }
}

/// `maxp` Version 1.0 view (used by TrueType outline fonts).
pub struct Maxp10 {
    pub data: FontData;

    pub static fn read(data: FontData): Maxp10! {
        if (data.len() < MAXP_V10_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = Version16Dot16.fromBits(try data.readU32(0));
        if (!ver.eql(Version16Dot16.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        return Maxp10 { data: data };
    }

    pub fn version(): Version16Dot16 {
        return Version16Dot16.fromBits(_.data.readU32(0) catch return Version16Dot16.VERSION_1_0.raw);
    }

    /// Number of glyphs in the font.
    pub fn numGlyphs(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    /// Maximum points in a non-composite glyph.
    pub fn maxPoints(): u16 {
        return _.data.readU16(6) catch return 0;
    }

    /// Maximum contours in a non-composite glyph.
    pub fn maxContours(): u16 {
        return _.data.readU16(8) catch return 0;
    }

    /// Maximum points in a composite glyph.
    pub fn maxCompositePoints(): u16 {
        return _.data.readU16(10) catch return 0;
    }

    /// Maximum contours in a composite glyph.
    pub fn maxCompositeContours(): u16 {
        return _.data.readU16(12) catch return 0;
    }

    /// 1 if instructions do not use the twilight zone (Z0), or 2 if they do.
    pub fn maxZones(): u16 {
        return _.data.readU16(14) catch return 0;
    }

    /// Maximum points used in Z0.
    pub fn maxTwilightPoints(): u16 {
        return _.data.readU16(16) catch return 0;
    }

    /// Number of Storage Area locations.
    pub fn maxStorage(): u16 {
        return _.data.readU16(18) catch return 0;
    }

    /// Number of FDEFs, equal to the highest function number + 1.
    pub fn maxFunctionDefs(): u16 {
        return _.data.readU16(20) catch return 0;
    }

    /// Number of IDEFs.
    pub fn maxInstructionDefs(): u16 {
        return _.data.readU16(22) catch return 0;
    }

    /// Maximum stack depth across Font Program, CVT Program and all glyph instructions.
    pub fn maxStackElements(): u16 {
        return _.data.readU16(24) catch return 0;
    }

    /// Maximum byte count for glyph instructions.
    pub fn maxSizeOfInstructions(): u16 {
        return _.data.readU16(26) catch return 0;
    }

    /// Maximum number of components referenced at top level for any composite glyph.
    pub fn maxComponentElements(): u16 {
        return _.data.readU16(28) catch return 0;
    }

    /// Maximum levels of recursion; 1 for simple components.
    pub fn maxComponentDepth(): u16 {
        return _.data.readU16(30) catch return 0;
    }

    /// Maximum points across both simple and composite glyphs.
    pub fn totalMaxPoints(): u16 {
        const simple = _.maxPoints();
        const comp = _.maxCompositePoints();
        return if (simple > comp) simple else comp;
    }

    /// Maximum contours across both simple and composite glyphs.
    pub fn totalMaxContours(): u16 {
        const simple = _.maxContours();
        const comp = _.maxCompositeContours();
        return if (simple > comp) simple else comp;
    }
}

/// The OpenType [`maxp`](https://learn.microsoft.com/en-us/typography/opentype/spec/maxp) table.
///
/// Supports both Version 0.5 (CFF/CFF2) and Version 1.0 (TrueType). Version 1.0
/// fields return `null` when the table is Version 0.5.
pub struct Maxp {
    pub data: FontData;
    pub ver: Version16Dot16;

    /// Parse a `maxp` table (v0.5 or v1.0) from `FontData`.
    pub static fn read(data: FontData): Maxp! {
        if (data.len() < MAXP_V05_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = Version16Dot16.fromBits(try data.readU32(0));
        if (ver.eql(Version16Dot16.VERSION_0_5)) {
            return Maxp { data: data, ver: ver };
        }
        if (ver.eql(Version16Dot16.VERSION_1_0)) {
            if (data.len() < MAXP_V10_BYTE_LEN) {
                return ReadError.OutOfBounds;
            }
            return Maxp { data: data, ver: ver };
        }
        return ReadError.InvalidVersion;
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    pub fn version(): Version16Dot16 {
        return _.ver;
    }

    pub fn isVersion05(): bool {
        return _.ver.eql(Version16Dot16.VERSION_0_5);
    }

    pub fn isVersion10(): bool {
        return _.ver.eql(Version16Dot16.VERSION_1_0);
    }

    pub fn asV05(): Maxp05? {
        if (!_.isVersion05()) return null;
        return Maxp05 { data: _.data };
    }

    pub fn asV10(): Maxp10? {
        if (!_.isVersion10()) return null;
        return Maxp10 { data: _.data };
    }

    /// The number of glyphs in the font (present in both v0.5 and v1.0).
    pub fn numGlyphs(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    pub fn maxPoints(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(6) catch return null;
    }

    pub fn maxContours(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(8) catch return null;
    }

    pub fn maxCompositePoints(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(10) catch return null;
    }

    pub fn maxCompositeContours(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(12) catch return null;
    }

    pub fn maxZones(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(14) catch return null;
    }

    pub fn maxTwilightPoints(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(16) catch return null;
    }

    pub fn maxStorage(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(18) catch return null;
    }

    pub fn maxFunctionDefs(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(20) catch return null;
    }

    pub fn maxInstructionDefs(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(22) catch return null;
    }

    pub fn maxStackElements(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(24) catch return null;
    }

    pub fn maxSizeOfInstructions(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(26) catch return null;
    }

    pub fn maxComponentElements(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(28) catch return null;
    }

    pub fn maxComponentDepth(): u16? {
        if (!_.isVersion10()) return null;
        return _.data.readU16(30) catch return null;
    }
}

// ============================================================================
// `gasp` — Grid-fitting and Scan-conversion Procedure Table
// ============================================================================

/// Behavior bitflags for a single `GaspRange` entry.
pub struct GaspRangeBehavior {
    pub bits: u16;

    pub const EMPTY: GaspRangeBehavior = GaspRangeBehavior { bits: 0 };
    /// Use gridfitting (hinting).
    pub const GASP_GRIDFIT: GaspRangeBehavior = GaspRangeBehavior { bits: 0x0001 };
    /// Use grayscale rendering.
    pub const GASP_DOGRAY: GaspRangeBehavior = GaspRangeBehavior { bits: 0x0002 };
    /// Use gridfitting with ClearType symmetric smoothing (gasp version 1).
    pub const GASP_SYMMETRIC_GRIDFIT: GaspRangeBehavior = GaspRangeBehavior { bits: 0x0004 };
    /// Use smoothing along multiple axes with ClearType (gasp version 1).
    pub const GASP_SYMMETRIC_SMOOTHING: GaspRangeBehavior = GaspRangeBehavior { bits: 0x0008 };
    pub const ALL: GaspRangeBehavior = GaspRangeBehavior { bits: 0x000F };

    pub static fn fromBits(bits: u16): GaspRangeBehavior {
        return GaspRangeBehavior { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn contains(other: GaspRangeBehavior): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn gridfit(): bool {
        return _.contains(GaspRangeBehavior.GASP_GRIDFIT);
    }

    pub fn doGray(): bool {
        return _.contains(GaspRangeBehavior.GASP_DOGRAY);
    }

    pub fn symmetricGridfit(): bool {
        return _.contains(GaspRangeBehavior.GASP_SYMMETRIC_GRIDFIT);
    }

    pub fn symmetricSmoothing(): bool {
        return _.contains(GaspRangeBehavior.GASP_SYMMETRIC_SMOOTHING);
    }

    pub fn eql(other: GaspRangeBehavior): bool {
        return _.bits == other.bits;
    }
}

/// A single range record in the `gasp` table (4 bytes).
pub struct GaspRange {
    /// Upper limit of range, in PPEM (inclusive).
    pub rangeMaxPpem: u16;
    /// Flags describing desired rasterizer behavior.
    pub rangeGaspBehavior: GaspRangeBehavior;

    pub const RAW_BYTE_LEN: usize = 4;

    pub fn isSentinel(): bool {
        return _.rangeMaxPpem == 0xFFFF;
    }
}

/// The OpenType [`gasp`](https://learn.microsoft.com/en-us/typography/opentype/spec/gasp) table.
pub struct Gasp {
    pub data: FontData;
    pub ver: u16;
    pub count: u16;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): Gasp! {
        if (data.len() < Gasp.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        const rangeCount = try data.readU16(2);
        const rangesBytes = try checkedMulUsize(@as(usize, rangeCount), GaspRange.RAW_BYTE_LEN);
        const totalBytes = try checkedAddUsize(Gasp.HEADER_BYTE_LEN, rangesBytes);
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return Gasp {
            data: data,
            ver: ver,
            count: rangeCount,
        };
    }

    pub fn version(): u16 {
        return _.ver;
    }

    pub fn numRanges(): u16 {
        return _.count;
    }

    pub fn range(index: usize): GaspRange? {
        if (index >= @as(usize, _.count)) return null;
        const off = Gasp.HEADER_BYTE_LEN + index * GaspRange.RAW_BYTE_LEN;
        const maxPpem = _.data.readU16(off) catch return null;
        const beh = _.data.readU16(off + 2) catch return null;
        return GaspRange {
            rangeMaxPpem: maxPpem,
            rangeGaspBehavior: GaspRangeBehavior.fromBits(beh),
        };
    }

    /// Look up the rasterizer behavior flags applicable for a given `ppem` size.
    /// Ranges are sorted by ascending `rangeMaxPpem`; returns the first range
    /// where `ppem <= rangeMaxPpem`.
    pub fn behaviorForPpem(ppem: u16): GaspRangeBehavior? {
        let i: usize = 0;
        const n = @as(usize, _.count);
        while (i < n) {
            if (r := _.range(i)) {
                if (ppem <= r.rangeMaxPpem) {
                    return r.rangeGaspBehavior;
                }
            }
            i += 1;
        }
        return null;
    }

    pub fn iter(): GaspRangeIter {
        return GaspRangeIter { gasp: _, index: 0 };
    }
}

/// Iterator over `GaspRange` entries in a `Gasp` table.
pub struct GaspRangeIter {
    pub gasp: Gasp;
    pub index: usize;

    pub fn next(*_): GaspRange? {
        const r = _.gasp.range(_.index) orelse return null;
        _.index += 1;
        return r;
    }
}

// ============================================================================
// `hdmx` — Horizontal Device Metrics Table
// ============================================================================

/// A single pixel-size device width record inside the `hdmx` table.
pub struct HdmxDeviceRecord {
    /// Pixel size for following widths (as ppem).
    pub pixelSize: u8;
    /// Maximum width in pixels across all glyphs at this size.
    pub maxWidth: u8;
    /// Array of glyph widths indexed by glyph ID (`len == numGlyphs`).
    pub widths: []const u8;

    /// Width of a specific glyph ID at this pixel size, or `null` if out of range.
    pub fn widthForGlyph(gid: GlyphId): u8? {
        const idx = @as(usize, gid.toU32());
        if (idx >= _.widths.len) return null;
        return _.widths[idx];
    }

    pub fn widthForGlyph16(gid: GlyphId16): u8? {
        const idx = gid.toUsize();
        if (idx >= _.widths.len) return null;
        return _.widths[idx];
    }
}

/// The OpenType [`hdmx`](https://learn.microsoft.com/en-us/typography/opentype/spec/hdmx) table.
pub struct Hdmx {
    pub data: FontData;
    pub ver: u16;
    pub numRecs: u16;
    pub sizeDeviceRec: u32;
    pub numGlyphs: u16;

    pub const HEADER_BYTE_LEN: usize = 8;

    /// Parse an `hdmx` table using `numGlyphs` from `maxp`.
    pub static fn read(data: FontData, numGlyphs: u16): Hdmx! {
        if (data.len() < Hdmx.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        const numRecs = try data.readU16(2);
        const sizeDeviceRec = try data.readU32(4);
        const minRecSize = try checkedAddUsize(2, @as(usize, numGlyphs));
        if (@as(usize, sizeDeviceRec) < minRecSize) {
            return ReadError.MalformedData;
        }
        const totalRecBytes = try checkedMulUsize(@as(usize, numRecs), @as(usize, sizeDeviceRec));
        const totalBytes = try checkedAddUsize(Hdmx.HEADER_BYTE_LEN, totalRecBytes);
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return Hdmx {
            data: data,
            ver: ver,
            numRecs: numRecs,
            sizeDeviceRec: sizeDeviceRec,
            numGlyphs: numGlyphs,
        };
    }

    pub fn version(): u16 {
        return _.ver;
    }

    pub fn numRecords(): u16 {
        return _.numRecs;
    }

    pub fn sizeDeviceRecord(): u32 {
        return _.sizeDeviceRec;
    }

    /// Read the device record at `index`.
    pub fn record(index: usize): HdmxDeviceRecord? {
        if (index >= @as(usize, _.numRecs)) return null;
        const off = Hdmx.HEADER_BYTE_LEN + index * @as(usize, _.sizeDeviceRec);
        const px = _.data.readU8(off) catch return null;
        const maxW = _.data.readU8(off + 1) catch return null;
        const widths = _.data.readBytes(off + 2, @as(usize, _.numGlyphs)) catch return null;
        return HdmxDeviceRecord {
            pixelSize: px,
            maxWidth: maxW,
            widths: widths,
        };
    }

    /// Binary search for the device record that exactly matches `ppem`.
    pub fn recordForSize(ppem: u8): HdmxDeviceRecord? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.numRecs);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.record(mid) orelse return null;
            if (rec.pixelSize == ppem) {
                return rec;
            } else if (rec.pixelSize < ppem) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Convenience lookup for a glyph's pixel width at `ppem`.
    pub fn widthFor(ppem: u8, gid: GlyphId): u8? {
        const rec = _.recordForSize(ppem) orelse return null;
        return rec.widthForGlyph(gid);
    }

    pub fn iter(): HdmxRecordIter {
        return HdmxRecordIter { hdmx: _, index: 0 };
    }
}

/// Iterator over all `HdmxDeviceRecord` entries in an `Hdmx` table.
pub struct HdmxRecordIter {
    pub hdmx: Hdmx;
    pub index: usize;

    pub fn next(*_): HdmxDeviceRecord? {
        const rec = _.hdmx.record(_.index) orelse return null;
        _.index += 1;
        return rec;
    }
}

// ============================================================================
// `LTSH` — Linear Threshold Table
// ============================================================================

/// The OpenType [`LTSH`](https://learn.microsoft.com/en-us/typography/opentype/spec/ltsh) table.
///
/// Records the pixel-per-em (`yPels`) threshold above which each glyph scales linearly.
pub struct Ltsh {
    pub data: FontData;
    pub ver: u16;
    pub count: u16;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): Ltsh! {
        if (data.len() < Ltsh.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        const glyphCount = try data.readU16(2);
        const totalBytes = try checkedAddUsize(Ltsh.HEADER_BYTE_LEN, @as(usize, glyphCount));
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return Ltsh {
            data: data,
            ver: ver,
            count: glyphCount,
        };
    }

    pub fn version(): u16 {
        return _.ver;
    }

    pub fn numGlyphs(): u16 {
        return _.count;
    }

    /// Raw slice of per-glyph vertical pixel thresholds (`len == numGlyphs`).
    pub fn yPels(): []const u8 {
        return _.data.readBytes(Ltsh.HEADER_BYTE_LEN, @as(usize, _.count)) catch return "";
    }

    /// Vertical pixel threshold for `gid`, or `null` if out of bounds.
    pub fn thresholdForGlyph(gid: GlyphId): u8? {
        const idx = @as(usize, gid.toU32());
        if (idx >= @as(usize, _.count)) return null;
        return _.data.readU8(Ltsh.HEADER_BYTE_LEN + idx) catch return null;
    }

    /// Returns `true` if `gid` scales linearly at `ppem` (`ppem >= yPels[gid]`).
    pub fn isLinearAt(gid: GlyphId, ppem: u16): bool {
        if (t := _.thresholdForGlyph(gid)) {
            return ppem >= @as(u16, t);
        }
        return false;
    }
}

// ============================================================================
// `PCLT` — PCL 5 Table
// ============================================================================

/// Fixed byte length of the `PCLT` table (54 bytes).
pub const PCLT_BYTE_LEN: usize = 54;

/// The OpenType [`PCLT`](https://learn.microsoft.com/en-us/typography/opentype/spec/pclt) table.
///
/// Strongly discouraged for new fonts, but widely present in legacy HP PCL 5 fonts.
pub struct Pclt {
    pub data: FontData;

    pub const VERSION_OFFSET: usize = 0;
    pub const FONT_NUMBER_OFFSET: usize = 4;
    pub const PITCH_OFFSET: usize = 8;
    pub const X_HEIGHT_OFFSET: usize = 10;
    pub const STYLE_OFFSET: usize = 12;
    pub const TYPE_FAMILY_OFFSET: usize = 14;
    pub const CAP_HEIGHT_OFFSET: usize = 16;
    pub const SYMBOL_SET_OFFSET: usize = 18;
    pub const TYPEFACE_OFFSET: usize = 20;
    pub const CHARACTER_COMPLEMENT_OFFSET: usize = 36;
    pub const FILE_NAME_OFFSET: usize = 44;
    pub const STROKE_WEIGHT_OFFSET: usize = 50;
    pub const WIDTH_TYPE_OFFSET: usize = 51;
    pub const SERIF_STYLE_OFFSET: usize = 52;
    pub const RESERVED_OFFSET: usize = 53;

    pub static fn read(data: FontData): Pclt! {
        if (data.len() < PCLT_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(Pclt.VERSION_OFFSET);
        if (!ver.compatible(MajorMinor.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        return Pclt { data: data };
    }

    pub fn version(): MajorMinor {
        return _.data.readMajorMinor(Pclt.VERSION_OFFSET) catch return MajorMinor.VERSION_1_0;
    }

    pub fn fontNumber(): u32 {
        return _.data.readU32(Pclt.FONT_NUMBER_OFFSET) catch return 0;
    }

    /// Width of the space character in FUnits.
    pub fn pitch(): u16 {
        return _.data.readU16(Pclt.PITCH_OFFSET) catch return 0;
    }

    /// Height of the lowercase 'x' in FUnits.
    pub fn xHeight(): u16 {
        return _.data.readU16(Pclt.X_HEIGHT_OFFSET) catch return 0;
    }

    /// Encodes posture, width, and structure bits.
    pub fn style(): u16 {
        return _.data.readU16(Pclt.STYLE_OFFSET) catch return 0;
    }

    /// Posture bits (bits 0..1 of `style`): 0 = upright, 1 = oblique, 2 = italic.
    pub fn posture(): u8 {
        return @as(u8, @truncate(_.style() & 0x0003));
    }

    /// Appearance width bits (bits 2..4 of `style`).
    pub fn appearanceWidth(): u8 {
        return @as(u8, @truncate((_.style() >> 2) & 0x0007));
    }

    /// Structure bits (bits 5..9 of `style`).
    pub fn structure(): u8 {
        return @as(u8, @truncate((_.style() >> 5) & 0x001F));
    }

    /// Typeface family value (vendor code in bits 12..15, family code in bits 0..11).
    pub fn typeFamily(): u16 {
        return _.data.readU16(Pclt.TYPE_FAMILY_OFFSET) catch return 0;
    }

    /// Vendor code (upper 4 bits of `typeFamily`).
    pub fn vendorCode(): u8 {
        return @as(u8, @truncate((_.typeFamily() >> 12) & 0x0F));
    }

    /// Family code (lower 12 bits of `typeFamily`).
    pub fn familyCode(): u16 {
        return _.typeFamily() & 0x0FFF;
    }

    /// Height of the uppercase 'H' in FUnits.
    pub fn capHeight(): u16 {
        return _.data.readU16(Pclt.CAP_HEIGHT_OFFSET) catch return 0;
    }

    /// PCL symbol set identifier.
    pub fn symbolSet(): u16 {
        return _.data.readU16(Pclt.SYMBOL_SET_OFFSET) catch return 0;
    }

    /// 16-byte ASCII typeface name (space-padded).
    pub fn typeface(): []const u8 {
        return _.data.readBytes(Pclt.TYPEFACE_OFFSET, 16) catch return "";
    }

    /// 8-byte character complement bitfield.
    pub fn characterComplement(): []const u8 {
        return _.data.readBytes(Pclt.CHARACTER_COMPLEMENT_OFFSET, 8) catch return "";
    }

    /// 6-byte ASCII file name (space-padded).
    pub fn fileName(): []const u8 {
        return _.data.readBytes(Pclt.FILE_NAME_OFFSET, 6) catch return "";
    }

    /// Stroke weight (`-7` ultra thin to `+7` ultra black, `0` medium).
    pub fn strokeWeight(): i8 {
        return _.data.readI8(Pclt.STROKE_WEIGHT_OFFSET) catch return 0;
    }

    /// Width type (`-5` ultra compressed to `+5` ultra expanded, `0` normal).
    pub fn widthType(): i8 {
        return _.data.readI8(Pclt.WIDTH_TYPE_OFFSET) catch return 0;
    }

    /// Serif style byte (bits 0..5 style, bits 6..7 sans/serif).
    pub fn serifStyle(): u8 {
        return _.data.readU8(Pclt.SERIF_STYLE_OFFSET) catch return 0;
    }

    /// Reserved byte (should be 0).
    pub fn reserved(): u8 {
        return _.data.readU8(Pclt.RESERVED_OFFSET) catch return 0;
    }
}

// ============================================================================
// `VDMX` — Vertical Device Metrics Table
// ============================================================================

/// Aspect ratio range record in the `VDMX` header (4 bytes).
pub struct VdmxRatio {
    /// Character set (0 = Windows ANSI, 1 = all glyphs).
    pub bCharSet: u8;
    /// Value to use for x-Ratio.
    pub xRatio: u8;
    /// Starting y-Ratio value.
    pub yStartRatio: u8;
    /// Ending y-Ratio value.
    pub yEndRatio: u8;

    pub const RAW_BYTE_LEN: usize = 4;

    /// Returns `true` if this ratio matches all aspect ratios (`xRatio == 0 && yStartRatio == 0 && yEndRatio == 0`).
    pub fn matchesAllRatios(): bool {
        return _.xRatio == 0 && _.yStartRatio == 0 && _.yEndRatio == 0;
    }

    /// Returns `true` if the given `(xRes, yRes)` device aspect ratio falls within this range.
    pub fn matchesAspect(xRes: u32, yRes: u32): bool {
        if (_.matchesAllRatios()) return true;
        if (_.xRatio == 0 || xRes == 0) return false;
        const lhsStart = @as(u64, xRes) * @as(u64, _.yStartRatio);
        const lhsEnd = @as(u64, xRes) * @as(u64, _.yEndRatio);
        const rhs = @as(u64, yRes) * @as(u64, _.xRatio);
        return rhs >= lhsStart && rhs <= lhsEnd;
    }
}

/// A single vertical extent entry inside a `VdmxGroup` (6 bytes).
pub struct VdmxVTable {
    /// yPel height to which values apply.
    pub yPelHeight: u16;
    /// Maximum y value (in pels) for this height.
    pub yMax: i16;
    /// Minimum y value (in pels) for this height.
    pub yMin: i16;

    pub const RAW_BYTE_LEN: usize = 6;

    /// Total vertical span in pixels (`yMax - yMin`).
    pub fn pixelHeight(): i32 {
        return @as(i32, _.yMax) - @as(i32, _.yMin);
    }
}

/// A `VdmxGroup` containing sorted `VdmxVTable` entries for a range of pel heights.
pub struct VdmxGroup {
    pub data: FontData;
    pub recs: u16;
    pub startSize: u8;
    pub endSize: u8;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): VdmxGroup! {
        if (data.len() < VdmxGroup.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const recs = try data.readU16(0);
        const startSize = try data.readU8(2);
        const endSize = try data.readU8(3);
        const entriesBytes = try checkedMulUsize(@as(usize, recs), VdmxVTable.RAW_BYTE_LEN);
        const totalBytes = try checkedAddUsize(VdmxGroup.HEADER_BYTE_LEN, entriesBytes);
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return VdmxGroup {
            data: data,
            recs: recs,
            startSize: startSize,
            endSize: endSize,
        };
    }

    pub fn numEntries(): u16 {
        return _.recs;
    }

    /// Read the `VdmxVTable` entry at `index`.
    pub fn entry(index: usize): VdmxVTable? {
        if (index >= @as(usize, _.recs)) return null;
        const off = VdmxGroup.HEADER_BYTE_LEN + index * VdmxVTable.RAW_BYTE_LEN;
        const yPel = _.data.readU16(off) catch return null;
        const yMax = _.data.readI16(off + 2) catch return null;
        const yMin = _.data.readI16(off + 4) catch return null;
        return VdmxVTable {
            yPelHeight: yPel,
            yMax: yMax,
            yMin: yMin,
        };
    }

    /// Binary search for the `VdmxVTable` entry matching `yPelHeight`.
    pub fn findByHeight(yPelHeight: u16): VdmxVTable? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.recs);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const e = _.entry(mid) orelse return null;
            if (e.yPelHeight == yPelHeight) {
                return e;
            } else if (e.yPelHeight < yPelHeight) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    pub fn iter(): VdmxVTableIter {
        return VdmxVTableIter { group: _, index: 0 };
    }
}

/// Iterator over `VdmxVTable` entries in a `VdmxGroup`.
pub struct VdmxVTableIter {
    pub group: VdmxGroup;
    pub index: usize;

    pub fn next(*_): VdmxVTable? {
        const e = _.group.entry(_.index) orelse return null;
        _.index += 1;
        return e;
    }
}

/// The OpenType [`VDMX`](https://learn.microsoft.com/en-us/typography/opentype/spec/vdmx) table.
pub struct Vdmx {
    pub data: FontData;
    pub ver: u16;
    pub numRecs: u16;
    pub numRatios: u16;

    pub const HEADER_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): Vdmx! {
        if (data.len() < Vdmx.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        const numRecs = try data.readU16(2);
        const numRatios = try data.readU16(4);
        const ratioBytes = try checkedMulUsize(@as(usize, numRatios), VdmxRatio.RAW_BYTE_LEN);
        const offsetBytes = try checkedMulUsize(@as(usize, numRatios), 2);
        const headerTotal = try checkedAddUsize(Vdmx.HEADER_BYTE_LEN, try checkedAddUsize(ratioBytes, offsetBytes));
        if (data.len() < headerTotal) {
            return ReadError.OutOfBounds;
        }
        return Vdmx {
            data: data,
            ver: ver,
            numRecs: numRecs,
            numRatios: numRatios,
        };
    }

    pub fn version(): u16 {
        return _.ver;
    }

    pub fn numGroups(): u16 {
        return _.numRecs;
    }

    pub fn ratioCount(): u16 {
        return _.numRatios;
    }

    /// Read the `VdmxRatio` at `index`.
    pub fn ratio(index: usize): VdmxRatio? {
        if (index >= @as(usize, _.numRatios)) return null;
        const off = Vdmx.HEADER_BYTE_LEN + index * VdmxRatio.RAW_BYTE_LEN;
        const cs = _.data.readU8(off) catch return null;
        const xr = _.data.readU8(off + 1) catch return null;
        const ys = _.data.readU8(off + 2) catch return null;
        const ye = _.data.readU8(off + 3) catch return null;
        return VdmxRatio {
            bCharSet: cs,
            xRatio: xr,
            yStartRatio: ys,
            yEndRatio: ye,
        };
    }

    /// Offset from the beginning of the `VDMX` table to the `VdmxGroup` for ratio `index`.
    pub fn groupOffset(index: usize): Offset16? {
        if (index >= @as(usize, _.numRatios)) return null;
        const offsetsStart = Vdmx.HEADER_BYTE_LEN + @as(usize, _.numRatios) * VdmxRatio.RAW_BYTE_LEN;
        const raw = _.data.readU16(offsetsStart + index * 2) catch return null;
        return Offset16.new(raw);
    }

    /// Resolve the `VdmxGroup` corresponding to ratio `index`.
    pub fn groupForRatio(index: usize): VdmxGroup! {
        const off = _.groupOffset(index) orelse return ReadError.OutOfBounds;
        const sub = try _.data.resolveOffset16(off);
        return VdmxGroup.read(sub);
    }

    /// Find the first `VdmxGroup` matching the given `(xRes, yRes)` device aspect ratio.
    pub fn groupForAspect(xRes: u32, yRes: u32): VdmxGroup?! {
        let i: usize = 0;
        const n = @as(usize, _.numRatios);
        while (i < n) {
            if (r := _.ratio(i)) {
                if (r.matchesAspect(xRes, yRes)) {
                    return try _.groupForRatio(i);
                }
            }
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// `DSIG` — Digital Signature Table
// ============================================================================

/// Signature record in the `DSIG` header (12 bytes).
pub struct DsigSignatureRecord {
    /// Format of the signature (1 = PKCS#7 whole-font signature).
    pub format: u32;
    /// Length of signature block in bytes.
    pub length: u32;
    /// Offset to the signature block from the beginning of the `DSIG` table.
    pub signatureBlockOffset: Offset32;

    pub const RAW_BYTE_LEN: usize = 12;

    /// Resolve the referenced `DsigSignatureBlock` from the `DSIG` table data.
    pub fn signatureBlock(tableData: FontData): DsigSignatureBlock! {
        const sub = try tableData.resolveOffset32(_.signatureBlockOffset);
        return DsigSignatureBlock.read(sub);
    }
}

/// Format 1 signature block inside the `DSIG` table.
pub struct DsigSignatureBlock {
    pub data: FontData;
    pub reserved1: u16;
    pub reserved2: u16;
    pub signatureLength: u32;

    pub const HEADER_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): DsigSignatureBlock! {
        if (data.len() < DsigSignatureBlock.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const r1 = try data.readU16(0);
        const r2 = try data.readU16(2);
        const sigLen = try data.readU32(4);
        const totalBytes = try checkedAddUsize(DsigSignatureBlock.HEADER_BYTE_LEN, @as(usize, sigLen));
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return DsigSignatureBlock {
            data: data,
            reserved1: r1,
            reserved2: r2,
            signatureLength: sigLen,
        };
    }

    /// Raw PKCS#7 signature payload bytes.
    pub fn signatureBytes(): []const u8 {
        return _.data.readBytes(DsigSignatureBlock.HEADER_BYTE_LEN, @as(usize, _.signatureLength)) catch return "";
    }
}

/// Permission flags for the `DSIG` table.
pub struct DsigPermissionFlags {
    pub bits: u16;

    pub const EMPTY: DsigPermissionFlags = DsigPermissionFlags { bits: 0 };
    /// Bit 0: Cannot be resigned.
    pub const CANNOT_BE_RESIGNED: DsigPermissionFlags = DsigPermissionFlags { bits: 0x0001 };

    pub static fn fromBits(bits: u16): DsigPermissionFlags {
        return DsigPermissionFlags { bits: bits };
    }

    pub fn cannotBeResigned(): bool {
        return (_.bits & DsigPermissionFlags.CANNOT_BE_RESIGNED.bits) != 0;
    }
}

/// The OpenType [`DSIG`](https://learn.microsoft.com/en-us/typography/opentype/spec/dsig) table.
pub struct Dsig {
    pub data: FontData;
    pub ver: u32;
    pub numSigs: u16;
    pub rawFlags: u16;

    pub const HEADER_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): Dsig! {
        if (data.len() < Dsig.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU32(0);
        const numSigs = try data.readU16(4);
        const rawFlags = try data.readU16(6);
        const recBytes = try checkedMulUsize(@as(usize, numSigs), DsigSignatureRecord.RAW_BYTE_LEN);
        const totalBytes = try checkedAddUsize(Dsig.HEADER_BYTE_LEN, recBytes);
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return Dsig {
            data: data,
            ver: ver,
            numSigs: numSigs,
            rawFlags: rawFlags,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Version number of the `DSIG` table (`0x00000001`).
    pub fn version(): u32 {
        return _.ver;
    }

    /// Number of signatures in the table (may be 0 for a stub `DSIG` table).
    pub fn numSignatures(): u16 {
        return _.numSigs;
    }

    /// Raw permission flags.
    pub fn flagsRaw(): u16 {
        return _.rawFlags;
    }

    /// Typed permission flags.
    pub fn flags(): DsigPermissionFlags {
        return DsigPermissionFlags.fromBits(_.rawFlags);
    }

    /// Returns `true` if this is a stub `DSIG` table with zero signatures.
    pub fn isEmpty(): bool {
        return _.numSigs == 0;
    }

    /// Read the `DsigSignatureRecord` at `index`.
    pub fn signatureRecord(index: usize): DsigSignatureRecord? {
        if (index >= @as(usize, _.numSigs)) return null;
        const off = Dsig.HEADER_BYTE_LEN + index * DsigSignatureRecord.RAW_BYTE_LEN;
        const fmt = _.data.readU32(off) catch return null;
        const len = _.data.readU32(off + 4) catch return null;
        const blkOff = _.data.readOffset32(off + 8) catch return null;
        return DsigSignatureRecord {
            format: fmt,
            length: len,
            signatureBlockOffset: blkOff,
        };
    }

    /// Resolve the `DsigSignatureBlock` at `index`.
    pub fn signatureBlock(index: usize): DsigSignatureBlock! {
        const rec = _.signatureRecord(index) orelse return ReadError.OutOfBounds;
        return rec.signatureBlock(_.data);
    }

    pub fn iter(): DsigRecordIter {
        return DsigRecordIter { dsig: _, index: 0 };
    }
}

/// Iterator over `DsigSignatureRecord` entries in a `Dsig` table.
pub struct DsigRecordIter {
    pub dsig: Dsig;
    pub index: usize;

    pub fn next(*_): DsigSignatureRecord? {
        const rec = _.dsig.signatureRecord(_.index) orelse return null;
        _.index += 1;
        return rec;
    }
}

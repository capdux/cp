// OpenType `OS/2` (OS/2 and Windows Metrics) table — Versions 0 through 5.
//
// Ported from `read_fonts::tables::os2` (crates.io/read-fonts@0.47.0).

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
// `SelectionFlags` (`OS/2.fsSelection`)
// ============================================================================

/// Font selection bitflags (`OS/2.fsSelection`).
pub struct SelectionFlags {
    pub bits: u16;

    pub const EMPTY: SelectionFlags = SelectionFlags { bits: 0 };
    /// Bit 0: Font contains italic or oblique glyphs.
    pub const ITALIC: SelectionFlags = SelectionFlags { bits: 0x0001 };
    /// Bit 1: Glyphs are underscored.
    pub const UNDERSCORE: SelectionFlags = SelectionFlags { bits: 0x0002 };
    /// Bit 2: Glyphs have their foreground and background reversed.
    pub const NEGATIVE: SelectionFlags = SelectionFlags { bits: 0x0004 };
    /// Bit 3: Outline (hollow) glyphs.
    pub const OUTLINED: SelectionFlags = SelectionFlags { bits: 0x0008 };
    /// Bit 4: Glyphs are overstruck.
    pub const STRIKEOUT: SelectionFlags = SelectionFlags { bits: 0x0010 };
    /// Bit 5: Glyphs are emboldened.
    pub const BOLD: SelectionFlags = SelectionFlags { bits: 0x0020 };
    /// Bit 6: Glyphs are in the standard weight/style for the font.
    pub const REGULAR: SelectionFlags = SelectionFlags { bits: 0x0040 };
    /// Bit 7: Strongly recommended to use `sTypoAscender`, `sTypoDescender`, `sTypoLineGap` for line spacing (v4+).
    pub const USE_TYPO_METRICS: SelectionFlags = SelectionFlags { bits: 0x0080 };
    /// Bit 8: Font has `name` table strings consistent with WWS family model (v4+).
    pub const WWS: SelectionFlags = SelectionFlags { bits: 0x0100 };
    /// Bit 9: Font contains oblique glyphs (v4+).
    pub const OBLIQUE: SelectionFlags = SelectionFlags { bits: 0x0200 };
    pub const ALL: SelectionFlags = SelectionFlags { bits: 0x03FF };

    pub static fn fromBits(bits: u16): SelectionFlags {
        return SelectionFlags { bits: bits };
    }

    pub static fn fromBitsTruncate(bits: u16): SelectionFlags {
        return SelectionFlags { bits: bits & SelectionFlags.ALL.bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(other: SelectionFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: SelectionFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn unionWith(other: SelectionFlags): SelectionFlags {
        return SelectionFlags { bits: _.bits | other.bits };
    }

    pub fn intersection(other: SelectionFlags): SelectionFlags {
        return SelectionFlags { bits: _.bits & other.bits };
    }

    pub fn difference(other: SelectionFlags): SelectionFlags {
        return SelectionFlags { bits: _.bits & ~other.bits };
    }

    pub fn isItalic(): bool {
        return _.contains(SelectionFlags.ITALIC);
    }

    pub fn isUnderscore(): bool {
        return _.contains(SelectionFlags.UNDERSCORE);
    }

    pub fn isNegative(): bool {
        return _.contains(SelectionFlags.NEGATIVE);
    }

    pub fn isOutlined(): bool {
        return _.contains(SelectionFlags.OUTLINED);
    }

    pub fn isStrikeout(): bool {
        return _.contains(SelectionFlags.STRIKEOUT);
    }

    pub fn isBold(): bool {
        return _.contains(SelectionFlags.BOLD);
    }

    pub fn isRegular(): bool {
        return _.contains(SelectionFlags.REGULAR);
    }

    pub fn useTypoMetrics(): bool {
        return _.contains(SelectionFlags.USE_TYPO_METRICS);
    }

    pub fn isWws(): bool {
        return _.contains(SelectionFlags.WWS);
    }

    pub fn isOblique(): bool {
        return _.contains(SelectionFlags.OBLIQUE);
    }

    pub fn eql(other: SelectionFlags): bool {
        return _.bits == other.bits;
    }
}

// ============================================================================
// `FsType` (`OS/2.fsType` — Embedding Licensing Rights)
// ============================================================================

/// Embedding licensing rights bitfield (`OS/2.fsType`).
pub struct FsType {
    pub bits: u16;

    /// Usage permission bits mask (bits 0..3).
    pub const USAGE_PERMISSIONS_MASK: u16 = 0x000F;
    /// Installable embedding (0x0000 in bits 0..3).
    pub const INSTALLABLE: u16 = 0x0000;
    /// Bit 1: Restricted License embedding.
    pub const RESTRICTED_LICENSE: u16 = 0x0002;
    /// Bit 2: Preview & Print embedding.
    pub const PREVIEW_AND_PRINT: u16 = 0x0004;
    /// Bit 3: Editable embedding.
    pub const EDITABLE: u16 = 0x0008;
    /// Bit 8: No subsetting.
    pub const NO_SUBSETTING: u16 = 0x0100;
    /// Bit 9: Bitmap embedding only.
    pub const BITMAP_EMBEDDING_ONLY: u16 = 0x0200;

    pub static fn fromBits(bits: u16): FsType {
        return FsType { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn usagePermissions(): u16 {
        return _.bits & FsType.USAGE_PERMISSIONS_MASK;
    }

    pub fn isInstallable(): bool {
        return _.usagePermissions() == FsType.INSTALLABLE;
    }

    pub fn isRestrictedLicense(): bool {
        return (_.bits & FsType.RESTRICTED_LICENSE) != 0;
    }

    pub fn isPreviewAndPrint(): bool {
        return (_.bits & FsType.PREVIEW_AND_PRINT) != 0;
    }

    pub fn isEditable(): bool {
        return (_.bits & FsType.EDITABLE) != 0;
    }

    pub fn noSubsetting(): bool {
        return (_.bits & FsType.NO_SUBSETTING) != 0;
    }

    pub fn bitmapEmbeddingOnly(): bool {
        return (_.bits & FsType.BITMAP_EMBEDDING_ONLY) != 0;
    }

    pub fn eql(other: FsType): bool {
        return _.bits == other.bits;
    }
}

// ============================================================================
// `Panose` — 10-Byte PANOSE Classification
// ============================================================================

/// 10-byte PANOSE classification vector stored in `OS/2.panose`.
pub struct Panose {
    pub bytes: [10]u8;

    pub const RAW_BYTE_LEN: usize = 10;

    pub static fn fromBytes(raw: [10]u8): Panose {
        return Panose { bytes: raw };
    }

    pub static fn fromSlice(slice: []const u8): Panose! {
        if (slice.len < 10) return ReadError.OutOfBounds;
        return Panose {
            bytes: [
                slice[0], slice[1], slice[2], slice[3], slice[4],
                slice[5], slice[6], slice[7], slice[8], slice[9],
            ],
        };
    }

    pub fn asBytes(): [10]u8 {
        return _.bytes;
    }

    /// Byte 0: Family Type (0=Any, 1=No Fit, 2=Latin Text, 3=Latin Hand Written, 4=Latin Decorative, 5=Latin Symbol).
    pub fn familyType(): u8 {
        return _.bytes[0];
    }

    /// Byte 1: Serif Style.
    pub fn serifStyle(): u8 {
        return _.bytes[1];
    }

    /// Byte 2: Weight.
    pub fn weight(): u8 {
        return _.bytes[2];
    }

    /// Byte 3: Proportion (9 = Monospaced for Latin Text).
    pub fn proportion(): u8 {
        return _.bytes[3];
    }

    /// Byte 4: Contrast.
    pub fn contrast(): u8 {
        return _.bytes[4];
    }

    /// Byte 5: Stroke Variation.
    pub fn strokeVariation(): u8 {
        return _.bytes[5];
    }

    /// Byte 6: Arm Style.
    pub fn armStyle(): u8 {
        return _.bytes[6];
    }

    /// Byte 7: Letterform.
    pub fn letterform(): u8 {
        return _.bytes[7];
    }

    /// Byte 8: Midline.
    pub fn midline(): u8 {
        return _.bytes[8];
    }

    /// Byte 9: X-Height.
    pub fn xHeight(): u8 {
        return _.bytes[9];
    }

    /// Returns `true` if classified as Latin Text Monospaced (`familyType == 2 && proportion == 9`).
    pub fn isMonospace(): bool {
        return _.bytes[0] == 2 && _.bytes[3] == 9;
    }

    pub fn eql(other: Panose): bool {
        let i: usize = 0;
        while (i < 10) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// `UnicodeRange` & Spec Table (`OS2_UNICODE_RANGES`)
// ============================================================================

/// A single `(startCodepoint, endCodepoint, bitIndex)` mapping entry from the OpenType `OS/2` spec.
pub struct Os2UnicodeRangeEntry {
    pub start: u32;
    pub end: u32;
    pub bit: u8;
}

/// Complete 169-entry OpenType `OS/2` Unicode range table sorted by ascending `start` codepoint.
pub const OS2_UNICODE_RANGES: [169]Os2UnicodeRangeEntry = [
    Os2UnicodeRangeEntry { start: 0x0000, end: 0x007F, bit: 0 },
    Os2UnicodeRangeEntry { start: 0x0080, end: 0x00FF, bit: 1 },
    Os2UnicodeRangeEntry { start: 0x0100, end: 0x017F, bit: 2 },
    Os2UnicodeRangeEntry { start: 0x0180, end: 0x024F, bit: 3 },
    Os2UnicodeRangeEntry { start: 0x0250, end: 0x02AF, bit: 4 },
    Os2UnicodeRangeEntry { start: 0x02B0, end: 0x02FF, bit: 5 },
    Os2UnicodeRangeEntry { start: 0x0300, end: 0x036F, bit: 6 },
    Os2UnicodeRangeEntry { start: 0x0370, end: 0x03FF, bit: 7 },
    Os2UnicodeRangeEntry { start: 0x0400, end: 0x04FF, bit: 9 },
    Os2UnicodeRangeEntry { start: 0x0500, end: 0x052F, bit: 9 },
    Os2UnicodeRangeEntry { start: 0x0530, end: 0x058F, bit: 10 },
    Os2UnicodeRangeEntry { start: 0x0590, end: 0x05FF, bit: 11 },
    Os2UnicodeRangeEntry { start: 0x0600, end: 0x06FF, bit: 13 },
    Os2UnicodeRangeEntry { start: 0x0700, end: 0x074F, bit: 71 },
    Os2UnicodeRangeEntry { start: 0x0750, end: 0x077F, bit: 13 },
    Os2UnicodeRangeEntry { start: 0x0780, end: 0x07BF, bit: 72 },
    Os2UnicodeRangeEntry { start: 0x07C0, end: 0x07FF, bit: 14 },
    Os2UnicodeRangeEntry { start: 0x0900, end: 0x097F, bit: 15 },
    Os2UnicodeRangeEntry { start: 0x0980, end: 0x09FF, bit: 16 },
    Os2UnicodeRangeEntry { start: 0x0A00, end: 0x0A7F, bit: 17 },
    Os2UnicodeRangeEntry { start: 0x0A80, end: 0x0AFF, bit: 18 },
    Os2UnicodeRangeEntry { start: 0x0B00, end: 0x0B7F, bit: 19 },
    Os2UnicodeRangeEntry { start: 0x0B80, end: 0x0BFF, bit: 20 },
    Os2UnicodeRangeEntry { start: 0x0C00, end: 0x0C7F, bit: 21 },
    Os2UnicodeRangeEntry { start: 0x0C80, end: 0x0CFF, bit: 22 },
    Os2UnicodeRangeEntry { start: 0x0D00, end: 0x0D7F, bit: 23 },
    Os2UnicodeRangeEntry { start: 0x0D80, end: 0x0DFF, bit: 73 },
    Os2UnicodeRangeEntry { start: 0x0E00, end: 0x0E7F, bit: 24 },
    Os2UnicodeRangeEntry { start: 0x0E80, end: 0x0EFF, bit: 25 },
    Os2UnicodeRangeEntry { start: 0x0F00, end: 0x0FFF, bit: 70 },
    Os2UnicodeRangeEntry { start: 0x1000, end: 0x109F, bit: 74 },
    Os2UnicodeRangeEntry { start: 0x10A0, end: 0x10FF, bit: 26 },
    Os2UnicodeRangeEntry { start: 0x1100, end: 0x11FF, bit: 28 },
    Os2UnicodeRangeEntry { start: 0x1200, end: 0x137F, bit: 75 },
    Os2UnicodeRangeEntry { start: 0x1380, end: 0x139F, bit: 75 },
    Os2UnicodeRangeEntry { start: 0x13A0, end: 0x13FF, bit: 76 },
    Os2UnicodeRangeEntry { start: 0x1400, end: 0x167F, bit: 77 },
    Os2UnicodeRangeEntry { start: 0x1680, end: 0x169F, bit: 78 },
    Os2UnicodeRangeEntry { start: 0x16A0, end: 0x16FF, bit: 79 },
    Os2UnicodeRangeEntry { start: 0x1700, end: 0x171F, bit: 84 },
    Os2UnicodeRangeEntry { start: 0x1720, end: 0x173F, bit: 84 },
    Os2UnicodeRangeEntry { start: 0x1740, end: 0x175F, bit: 84 },
    Os2UnicodeRangeEntry { start: 0x1760, end: 0x177F, bit: 84 },
    Os2UnicodeRangeEntry { start: 0x1780, end: 0x17FF, bit: 80 },
    Os2UnicodeRangeEntry { start: 0x1800, end: 0x18AF, bit: 81 },
    Os2UnicodeRangeEntry { start: 0x1900, end: 0x194F, bit: 93 },
    Os2UnicodeRangeEntry { start: 0x1950, end: 0x197F, bit: 94 },
    Os2UnicodeRangeEntry { start: 0x1980, end: 0x19DF, bit: 95 },
    Os2UnicodeRangeEntry { start: 0x19E0, end: 0x19FF, bit: 80 },
    Os2UnicodeRangeEntry { start: 0x1A00, end: 0x1A1F, bit: 96 },
    Os2UnicodeRangeEntry { start: 0x1B00, end: 0x1B7F, bit: 27 },
    Os2UnicodeRangeEntry { start: 0x1B80, end: 0x1BBF, bit: 112 },
    Os2UnicodeRangeEntry { start: 0x1C00, end: 0x1C4F, bit: 113 },
    Os2UnicodeRangeEntry { start: 0x1C50, end: 0x1C7F, bit: 114 },
    Os2UnicodeRangeEntry { start: 0x1D00, end: 0x1D7F, bit: 4 },
    Os2UnicodeRangeEntry { start: 0x1D80, end: 0x1DBF, bit: 4 },
    Os2UnicodeRangeEntry { start: 0x1DC0, end: 0x1DFF, bit: 6 },
    Os2UnicodeRangeEntry { start: 0x1E00, end: 0x1EFF, bit: 29 },
    Os2UnicodeRangeEntry { start: 0x1F00, end: 0x1FFF, bit: 30 },
    Os2UnicodeRangeEntry { start: 0x2000, end: 0x206F, bit: 31 },
    Os2UnicodeRangeEntry { start: 0x2070, end: 0x209F, bit: 32 },
    Os2UnicodeRangeEntry { start: 0x20A0, end: 0x20CF, bit: 33 },
    Os2UnicodeRangeEntry { start: 0x20D0, end: 0x20FF, bit: 34 },
    Os2UnicodeRangeEntry { start: 0x2100, end: 0x214F, bit: 35 },
    Os2UnicodeRangeEntry { start: 0x2150, end: 0x218F, bit: 36 },
    Os2UnicodeRangeEntry { start: 0x2190, end: 0x21FF, bit: 37 },
    Os2UnicodeRangeEntry { start: 0x2200, end: 0x22FF, bit: 38 },
    Os2UnicodeRangeEntry { start: 0x2300, end: 0x23FF, bit: 39 },
    Os2UnicodeRangeEntry { start: 0x2400, end: 0x243F, bit: 40 },
    Os2UnicodeRangeEntry { start: 0x2440, end: 0x245F, bit: 41 },
    Os2UnicodeRangeEntry { start: 0x2460, end: 0x24FF, bit: 42 },
    Os2UnicodeRangeEntry { start: 0x2500, end: 0x257F, bit: 43 },
    Os2UnicodeRangeEntry { start: 0x2580, end: 0x259F, bit: 44 },
    Os2UnicodeRangeEntry { start: 0x25A0, end: 0x25FF, bit: 45 },
    Os2UnicodeRangeEntry { start: 0x2600, end: 0x26FF, bit: 46 },
    Os2UnicodeRangeEntry { start: 0x2700, end: 0x27BF, bit: 47 },
    Os2UnicodeRangeEntry { start: 0x27C0, end: 0x27EF, bit: 38 },
    Os2UnicodeRangeEntry { start: 0x27F0, end: 0x27FF, bit: 37 },
    Os2UnicodeRangeEntry { start: 0x2800, end: 0x28FF, bit: 82 },
    Os2UnicodeRangeEntry { start: 0x2900, end: 0x297F, bit: 37 },
    Os2UnicodeRangeEntry { start: 0x2980, end: 0x29FF, bit: 38 },
    Os2UnicodeRangeEntry { start: 0x2A00, end: 0x2AFF, bit: 38 },
    Os2UnicodeRangeEntry { start: 0x2B00, end: 0x2BFF, bit: 37 },
    Os2UnicodeRangeEntry { start: 0x2C00, end: 0x2C5F, bit: 97 },
    Os2UnicodeRangeEntry { start: 0x2C60, end: 0x2C7F, bit: 29 },
    Os2UnicodeRangeEntry { start: 0x2C80, end: 0x2CFF, bit: 8 },
    Os2UnicodeRangeEntry { start: 0x2D00, end: 0x2D2F, bit: 26 },
    Os2UnicodeRangeEntry { start: 0x2D30, end: 0x2D7F, bit: 98 },
    Os2UnicodeRangeEntry { start: 0x2D80, end: 0x2DDF, bit: 75 },
    Os2UnicodeRangeEntry { start: 0x2DE0, end: 0x2DFF, bit: 9 },
    Os2UnicodeRangeEntry { start: 0x2E00, end: 0x2E7F, bit: 31 },
    Os2UnicodeRangeEntry { start: 0x2E80, end: 0x2EFF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x2F00, end: 0x2FDF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x2FF0, end: 0x2FFF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x3000, end: 0x303F, bit: 48 },
    Os2UnicodeRangeEntry { start: 0x3040, end: 0x309F, bit: 49 },
    Os2UnicodeRangeEntry { start: 0x30A0, end: 0x30FF, bit: 50 },
    Os2UnicodeRangeEntry { start: 0x3100, end: 0x312F, bit: 51 },
    Os2UnicodeRangeEntry { start: 0x3130, end: 0x318F, bit: 52 },
    Os2UnicodeRangeEntry { start: 0x3190, end: 0x319F, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x31A0, end: 0x31BF, bit: 51 },
    Os2UnicodeRangeEntry { start: 0x31C0, end: 0x31EF, bit: 61 },
    Os2UnicodeRangeEntry { start: 0x31F0, end: 0x31FF, bit: 50 },
    Os2UnicodeRangeEntry { start: 0x3200, end: 0x32FF, bit: 54 },
    Os2UnicodeRangeEntry { start: 0x3300, end: 0x33FF, bit: 55 },
    Os2UnicodeRangeEntry { start: 0x3400, end: 0x4DBF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x4DC0, end: 0x4DFF, bit: 99 },
    Os2UnicodeRangeEntry { start: 0x4E00, end: 0x9FFF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0xA000, end: 0xA48F, bit: 83 },
    Os2UnicodeRangeEntry { start: 0xA490, end: 0xA4CF, bit: 83 },
    Os2UnicodeRangeEntry { start: 0xA500, end: 0xA63F, bit: 12 },
    Os2UnicodeRangeEntry { start: 0xA640, end: 0xA69F, bit: 9 },
    Os2UnicodeRangeEntry { start: 0xA700, end: 0xA71F, bit: 5 },
    Os2UnicodeRangeEntry { start: 0xA720, end: 0xA7FF, bit: 29 },
    Os2UnicodeRangeEntry { start: 0xA800, end: 0xA82F, bit: 100 },
    Os2UnicodeRangeEntry { start: 0xA840, end: 0xA87F, bit: 53 },
    Os2UnicodeRangeEntry { start: 0xA880, end: 0xA8DF, bit: 115 },
    Os2UnicodeRangeEntry { start: 0xA900, end: 0xA92F, bit: 116 },
    Os2UnicodeRangeEntry { start: 0xA930, end: 0xA95F, bit: 117 },
    Os2UnicodeRangeEntry { start: 0xAA00, end: 0xAA5F, bit: 118 },
    Os2UnicodeRangeEntry { start: 0xAC00, end: 0xD7AF, bit: 56 },
    Os2UnicodeRangeEntry { start: 0xD800, end: 0xDFFF, bit: 57 },
    Os2UnicodeRangeEntry { start: 0xE000, end: 0xF8FF, bit: 60 },
    Os2UnicodeRangeEntry { start: 0xF900, end: 0xFAFF, bit: 61 },
    Os2UnicodeRangeEntry { start: 0xFB00, end: 0xFB4F, bit: 62 },
    Os2UnicodeRangeEntry { start: 0xFB50, end: 0xFDFF, bit: 63 },
    Os2UnicodeRangeEntry { start: 0xFE00, end: 0xFE0F, bit: 91 },
    Os2UnicodeRangeEntry { start: 0xFE10, end: 0xFE1F, bit: 65 },
    Os2UnicodeRangeEntry { start: 0xFE20, end: 0xFE2F, bit: 64 },
    Os2UnicodeRangeEntry { start: 0xFE30, end: 0xFE4F, bit: 65 },
    Os2UnicodeRangeEntry { start: 0xFE50, end: 0xFE6F, bit: 66 },
    Os2UnicodeRangeEntry { start: 0xFE70, end: 0xFEFF, bit: 67 },
    Os2UnicodeRangeEntry { start: 0xFF00, end: 0xFFEF, bit: 68 },
    Os2UnicodeRangeEntry { start: 0xFFF0, end: 0xFFFF, bit: 69 },
    Os2UnicodeRangeEntry { start: 0x10000, end: 0x1007F, bit: 101 },
    Os2UnicodeRangeEntry { start: 0x10080, end: 0x100FF, bit: 101 },
    Os2UnicodeRangeEntry { start: 0x10100, end: 0x1013F, bit: 101 },
    Os2UnicodeRangeEntry { start: 0x10140, end: 0x1018F, bit: 102 },
    Os2UnicodeRangeEntry { start: 0x10190, end: 0x101CF, bit: 119 },
    Os2UnicodeRangeEntry { start: 0x101D0, end: 0x101FF, bit: 120 },
    Os2UnicodeRangeEntry { start: 0x10280, end: 0x1029F, bit: 121 },
    Os2UnicodeRangeEntry { start: 0x102A0, end: 0x102DF, bit: 121 },
    Os2UnicodeRangeEntry { start: 0x10300, end: 0x1032F, bit: 85 },
    Os2UnicodeRangeEntry { start: 0x10330, end: 0x1034F, bit: 86 },
    Os2UnicodeRangeEntry { start: 0x10380, end: 0x1039F, bit: 103 },
    Os2UnicodeRangeEntry { start: 0x103A0, end: 0x103DF, bit: 104 },
    Os2UnicodeRangeEntry { start: 0x10400, end: 0x1044F, bit: 87 },
    Os2UnicodeRangeEntry { start: 0x10450, end: 0x1047F, bit: 105 },
    Os2UnicodeRangeEntry { start: 0x10480, end: 0x104AF, bit: 106 },
    Os2UnicodeRangeEntry { start: 0x10800, end: 0x1083F, bit: 107 },
    Os2UnicodeRangeEntry { start: 0x10900, end: 0x1091F, bit: 58 },
    Os2UnicodeRangeEntry { start: 0x10920, end: 0x1093F, bit: 121 },
    Os2UnicodeRangeEntry { start: 0x10A00, end: 0x10A5F, bit: 108 },
    Os2UnicodeRangeEntry { start: 0x12000, end: 0x123FF, bit: 110 },
    Os2UnicodeRangeEntry { start: 0x12400, end: 0x1247F, bit: 110 },
    Os2UnicodeRangeEntry { start: 0x1D000, end: 0x1D0FF, bit: 88 },
    Os2UnicodeRangeEntry { start: 0x1D100, end: 0x1D1FF, bit: 88 },
    Os2UnicodeRangeEntry { start: 0x1D200, end: 0x1D24F, bit: 88 },
    Os2UnicodeRangeEntry { start: 0x1D300, end: 0x1D35F, bit: 109 },
    Os2UnicodeRangeEntry { start: 0x1D360, end: 0x1D37F, bit: 111 },
    Os2UnicodeRangeEntry { start: 0x1D400, end: 0x1D7FF, bit: 89 },
    Os2UnicodeRangeEntry { start: 0x1F000, end: 0x1F02F, bit: 122 },
    Os2UnicodeRangeEntry { start: 0x1F030, end: 0x1F09F, bit: 122 },
    Os2UnicodeRangeEntry { start: 0x20000, end: 0x2A6DF, bit: 59 },
    Os2UnicodeRangeEntry { start: 0x2F800, end: 0x2FA1F, bit: 61 },
    Os2UnicodeRangeEntry { start: 0xE0000, end: 0xE007F, bit: 92 },
    Os2UnicodeRangeEntry { start: 0xE0100, end: 0xE01EF, bit: 91 },
    Os2UnicodeRangeEntry { start: 0xF0000, end: 0xFFFFD, bit: 90 },
    Os2UnicodeRangeEntry { start: 0x100000, end: 0x10FFFD, bit: 90 },
];

/// 128-bit Unicode character range bitfield (`ulUnicodeRange1..4`).
pub struct UnicodeRange {
    pub range1: u32;
    pub range2: u32;
    pub range3: u32;
    pub range4: u32;

    pub static fn new(r1: u32, r2: u32, r3: u32, r4: u32): UnicodeRange {
        return UnicodeRange {
            range1: r1,
            range2: r2,
            range3: r3,
            range4: r4,
        };
    }

    /// Test whether Unicode range `bit` (`0..127`) is set.
    pub fn isBitSet(bit: u8): bool {
        if (bit < 32) {
            return (_.range1 & (@as(u32, 1) << @as(u5, @intCast(bit)))) != 0;
        }
        if (bit < 64) {
            return (_.range2 & (@as(u32, 1) << @as(u5, @intCast(bit - 32)))) != 0;
        }
        if (bit < 96) {
            return (_.range3 & (@as(u32, 1) << @as(u5, @intCast(bit - 64)))) != 0;
        }
        if (bit < 128) {
            return (_.range4 & (@as(u32, 1) << @as(u5, @intCast(bit - 96)))) != 0;
        }
        return false;
    }

    /// Binary search `OS2_UNICODE_RANGES` for the `OS/2` Unicode range bit of `codepoint`.
    pub static fn bitForCodepoint(codepoint: u32): u8? {
        let lo: usize = 0;
        let hi: usize = OS2_UNICODE_RANGES.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = OS2_UNICODE_RANGES[mid];
            if (codepoint < entry.start) {
                hi = mid;
            } else if (codepoint > entry.end) {
                lo = mid + 1;
            } else {
                return entry.bit;
            }
        }
        return null;
    }

    /// Returns `true` if this `UnicodeRange` declares support for `codepoint`'s Unicode block.
    pub fn containsCodepoint(codepoint: u32): bool {
        if (bit := UnicodeRange.bitForCodepoint(codepoint)) {
            return _.isBitSet(bit);
        }
        return false;
    }

    pub fn isEmpty(): bool {
        return _.range1 == 0 && _.range2 == 0 && _.range3 == 0 && _.range4 == 0;
    }

    pub fn eql(other: UnicodeRange): bool {
        return _.range1 == other.range1
            && _.range2 == other.range2
            && _.range3 == other.range3
            && _.range4 == other.range4;
    }
}

// ============================================================================
// `CodePageRange` (`ulCodePageRange1..2`)
// ============================================================================

/// 64-bit Windows Code Page character range bitfield (`ulCodePageRange1..2`, OS/2 v1+).
pub struct CodePageRange {
    pub range1: u32;
    pub range2: u32;

    pub const BIT_LATIN_1: u8 = 0;
    pub const BIT_LATIN_2_EASTERN_EUROPE: u8 = 1;
    pub const BIT_CYRILLIC: u8 = 2;
    pub const BIT_GREEK: u8 = 3;
    pub const BIT_TURKISH: u8 = 4;
    pub const BIT_HEBREW: u8 = 5;
    pub const BIT_ARABIC: u8 = 6;
    pub const BIT_WINDOWS_BALTIC: u8 = 7;
    pub const BIT_VIETNAMESE: u8 = 8;
    pub const BIT_THAI: u8 = 16;
    pub const BIT_JIS_JAPAN: u8 = 17;
    pub const BIT_CHINESE_SIMPLIFIED: u8 = 18;
    pub const BIT_KOREAN_WANSUNG: u8 = 19;
    pub const BIT_CHINESE_TRADITIONAL: u8 = 20;
    pub const BIT_KOREAN_JOHAB: u8 = 21;
    pub const BIT_MACINTOSH: u8 = 29;
    pub const BIT_OEM: u8 = 30;
    pub const BIT_SYMBOL: u8 = 31;

    pub static fn new(r1: u32, r2: u32): CodePageRange {
        return CodePageRange { range1: r1, range2: r2 };
    }

    pub fn isBitSet(bit: u8): bool {
        if (bit < 32) {
            return (_.range1 & (@as(u32, 1) << @as(u5, @intCast(bit)))) != 0;
        }
        if (bit < 64) {
            return (_.range2 & (@as(u32, 1) << @as(u5, @intCast(bit - 32)))) != 0;
        }
        return false;
    }

    pub fn isEmpty(): bool {
        return _.range1 == 0 && _.range2 == 0;
    }

    pub fn eql(other: CodePageRange): bool {
        return _.range1 == other.range1 && _.range2 == other.range2;
    }
}

// ============================================================================
// `Os2` — Complete `OS/2` Table Reader (Versions 0, 1, 2, 3, 4, 5)
// ============================================================================

/// Byte lengths for each `OS/2` table version.
pub const OS2_V0_BYTE_LEN: usize = 78;
pub const OS2_V1_BYTE_LEN: usize = 86;
pub const OS2_V2_BYTE_LEN: usize = 96;
pub const OS2_V5_BYTE_LEN: usize = 100;

/// The OpenType [`OS/2`](https://learn.microsoft.com/en-us/typography/opentype/spec/os2) table.
///
/// Supports Versions 0, 1, 2, 3, 4, and 5. Version-gated fields return `null`
/// on earlier versions or truncated buffers.
pub struct Os2 {
    pub data: FontData;
    pub ver: u16;

    // Version 0 fields (0..78)
    pub const VERSION_OFFSET: usize = 0;
    pub const X_AVG_CHAR_WIDTH_OFFSET: usize = 2;
    pub const US_WEIGHT_CLASS_OFFSET: usize = 4;
    pub const US_WIDTH_CLASS_OFFSET: usize = 6;
    pub const FS_TYPE_OFFSET: usize = 8;
    pub const Y_SUBSCRIPT_X_SIZE_OFFSET: usize = 10;
    pub const Y_SUBSCRIPT_Y_SIZE_OFFSET: usize = 12;
    pub const Y_SUBSCRIPT_X_OFFSET_OFFSET: usize = 14;
    pub const Y_SUBSCRIPT_Y_OFFSET_OFFSET: usize = 16;
    pub const Y_SUPERSCRIPT_X_SIZE_OFFSET: usize = 18;
    pub const Y_SUPERSCRIPT_Y_SIZE_OFFSET: usize = 20;
    pub const Y_SUPERSCRIPT_X_OFFSET_OFFSET: usize = 22;
    pub const Y_SUPERSCRIPT_Y_OFFSET_OFFSET: usize = 24;
    pub const Y_STRIKEOUT_SIZE_OFFSET: usize = 26;
    pub const Y_STRIKEOUT_POSITION_OFFSET: usize = 28;
    pub const S_FAMILY_CLASS_OFFSET: usize = 30;
    pub const PANOSE_OFFSET: usize = 32;
    pub const UL_UNICODE_RANGE_1_OFFSET: usize = 42;
    pub const UL_UNICODE_RANGE_2_OFFSET: usize = 46;
    pub const UL_UNICODE_RANGE_3_OFFSET: usize = 50;
    pub const UL_UNICODE_RANGE_4_OFFSET: usize = 54;
    pub const ACH_VEND_ID_OFFSET: usize = 58;
    pub const FS_SELECTION_OFFSET: usize = 62;
    pub const US_FIRST_CHAR_INDEX_OFFSET: usize = 64;
    pub const US_LAST_CHAR_INDEX_OFFSET: usize = 66;
    pub const S_TYPO_ASCENDER_OFFSET: usize = 68;
    pub const S_TYPO_DESCENDER_OFFSET: usize = 70;
    pub const S_TYPO_LINE_GAP_OFFSET: usize = 72;
    pub const US_WIN_ASCENT_OFFSET: usize = 74;
    pub const US_WIN_DESCENT_OFFSET: usize = 76;

    // Version 1 fields (78..86)
    pub const UL_CODE_PAGE_RANGE_1_OFFSET: usize = 78;
    pub const UL_CODE_PAGE_RANGE_2_OFFSET: usize = 82;

    // Version 2, 3, 4 fields (86..96)
    pub const SX_HEIGHT_OFFSET: usize = 86;
    pub const S_CAP_HEIGHT_OFFSET: usize = 88;
    pub const US_DEFAULT_CHAR_OFFSET: usize = 90;
    pub const US_BREAK_CHAR_OFFSET: usize = 92;
    pub const US_MAX_CONTEXT_OFFSET: usize = 94;

    // Version 5 fields (96..100)
    pub const US_LOWER_OPTICAL_POINT_SIZE_OFFSET: usize = 96;
    pub const US_UPPER_OPTICAL_POINT_SIZE_OFFSET: usize = 98;

    /// Parse an `OS/2` table (Versions 0..=5).
    /// Note: Some legacy Apple TrueType v0 tables are 68 bytes (missing the last 5 v0 fields);
    /// we accept `>= 68` bytes for v0 and check bounds on individual accessors, while requiring
    /// `>= 78` for v1+ base fields.
    pub static fn read(data: FontData): Os2! {
        if (data.len() < 68) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(Os2.VERSION_OFFSET);
        if (ver >= 1 && data.len() < OS2_V0_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        return Os2 {
            data: data,
            ver: ver,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// `OS/2` table version (`0`, `1`, `2`, `3`, `4`, or `5`).
    pub fn version(): u16 {
        return _.ver;
    }

    /// Average weighted escapement (`xAvgCharWidth`).
    pub fn xAvgCharWidth(): i16 {
        return _.data.readI16(Os2.X_AVG_CHAR_WIDTH_OFFSET) catch return 0;
    }

    /// Visual weight class (`100` Thin .. `900` Black, `400` Regular, `700` Bold).
    pub fn usWeightClass(): u16 {
        return _.data.readU16(Os2.US_WEIGHT_CLASS_OFFSET) catch return 400;
    }

    /// Relative aspect ratio width class (`1` Ultra-condensed .. `9` Ultra-expanded, `5` Medium).
    pub fn usWidthClass(): u16 {
        return _.data.readU16(Os2.US_WIDTH_CLASS_OFFSET) catch return 5;
    }

    /// Raw `fsType` embedding licensing rights bitfield.
    pub fn fsTypeRaw(): u16 {
        return _.data.readU16(Os2.FS_TYPE_OFFSET) catch return 0;
    }

    /// Typed `FsType` embedding licensing rights.
    pub fn fsType(): FsType {
        return FsType.fromBits(_.fsTypeRaw());
    }

    pub fn ySubscriptXSize(): i16 {
        return _.data.readI16(Os2.Y_SUBSCRIPT_X_SIZE_OFFSET) catch return 0;
    }

    pub fn ySubscriptYSize(): i16 {
        return _.data.readI16(Os2.Y_SUBSCRIPT_Y_SIZE_OFFSET) catch return 0;
    }

    pub fn ySubscriptXOffset(): i16 {
        return _.data.readI16(Os2.Y_SUBSCRIPT_X_OFFSET_OFFSET) catch return 0;
    }

    pub fn ySubscriptYOffset(): i16 {
        return _.data.readI16(Os2.Y_SUBSCRIPT_Y_OFFSET_OFFSET) catch return 0;
    }

    pub fn ySuperscriptXSize(): i16 {
        return _.data.readI16(Os2.Y_SUPERSCRIPT_X_SIZE_OFFSET) catch return 0;
    }

    pub fn ySuperscriptYSize(): i16 {
        return _.data.readI16(Os2.Y_SUPERSCRIPT_Y_SIZE_OFFSET) catch return 0;
    }

    pub fn ySuperscriptXOffset(): i16 {
        return _.data.readI16(Os2.Y_SUPERSCRIPT_X_OFFSET_OFFSET) catch return 0;
    }

    pub fn ySuperscriptYOffset(): i16 {
        return _.data.readI16(Os2.Y_SUPERSCRIPT_Y_OFFSET_OFFSET) catch return 0;
    }

    pub fn yStrikeoutSize(): i16 {
        return _.data.readI16(Os2.Y_STRIKEOUT_SIZE_OFFSET) catch return 0;
    }

    pub fn yStrikeoutPosition(): i16 {
        return _.data.readI16(Os2.Y_STRIKEOUT_POSITION_OFFSET) catch return 0;
    }

    /// IBM font-family class and subclass (`sFamilyClass`).
    pub fn sFamilyClass(): i16 {
        return _.data.readI16(Os2.S_FAMILY_CLASS_OFFSET) catch return 0;
    }

    /// High byte of `sFamilyClass`: IBM font class ID.
    pub fn familyClassId(): u8 {
        const raw = @as(u16, @bitCast(_.sFamilyClass()));
        return @as(u8, @truncate(raw >> 8));
    }

    /// Low byte of `sFamilyClass`: IBM font subclass ID.
    pub fn familySubclassId(): u8 {
        const raw = @as(u16, @bitCast(_.sFamilyClass()));
        return @as(u8, @truncate(raw & 0xFF));
    }

    /// 10-byte `Panose` classification vector.
    pub fn panose(): Panose {
        const slice = _.data.readBytes(Os2.PANOSE_OFFSET, 10) catch return Panose { bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
        return Panose.fromSlice(slice) catch return Panose { bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub fn ulUnicodeRange1(): u32 {
        return _.data.readU32(Os2.UL_UNICODE_RANGE_1_OFFSET) catch return 0;
    }

    pub fn ulUnicodeRange2(): u32 {
        return _.data.readU32(Os2.UL_UNICODE_RANGE_2_OFFSET) catch return 0;
    }

    pub fn ulUnicodeRange3(): u32 {
        return _.data.readU32(Os2.UL_UNICODE_RANGE_3_OFFSET) catch return 0;
    }

    pub fn ulUnicodeRange4(): u32 {
        return _.data.readU32(Os2.UL_UNICODE_RANGE_4_OFFSET) catch return 0;
    }

    /// Combined 128-bit `UnicodeRange` bitfield.
    pub fn unicodeRange(): UnicodeRange {
        return UnicodeRange.new(
            _.ulUnicodeRange1(),
            _.ulUnicodeRange2(),
            _.ulUnicodeRange3(),
            _.ulUnicodeRange4(),
        );
    }

    /// 4-character font vendor identifier (`achVendID`).
    pub fn achVendId(): Tag {
        return _.data.readTag(Os2.ACH_VEND_ID_OFFSET) catch return Tag.defaultTag();
    }

    /// Typed `SelectionFlags` (`fsSelection`).
    pub fn fsSelection(): SelectionFlags {
        const raw = _.data.readU16(Os2.FS_SELECTION_OFFSET) catch return SelectionFlags.EMPTY;
        return SelectionFlags.fromBits(raw);
    }

    /// Minimum Unicode index (character code) in this font.
    pub fn usFirstCharIndex(): u16 {
        return _.data.readU16(Os2.US_FIRST_CHAR_INDEX_OFFSET) catch return 0;
    }

    /// Maximum Unicode index (character code) in this font.
    pub fn usLastCharIndex(): u16 {
        return _.data.readU16(Os2.US_LAST_CHAR_INDEX_OFFSET) catch return 0;
    }

    /// Typographic ascender (`sTypoAscender`).
    pub fn sTypoAscender(): i16 {
        return _.data.readI16(Os2.S_TYPO_ASCENDER_OFFSET) catch return 0;
    }

    /// Typographic descender (`sTypoDescender`).
    pub fn sTypoDescender(): i16 {
        return _.data.readI16(Os2.S_TYPO_DESCENDER_OFFSET) catch return 0;
    }

    /// Typographic line gap (`sTypoLineGap`).
    pub fn sTypoLineGap(): i16 {
        return _.data.readI16(Os2.S_TYPO_LINE_GAP_OFFSET) catch return 0;
    }

    /// Recommended typographic line height (`sTypoAscender - sTypoDescender + sTypoLineGap`).
    pub fn typoLineHeight(): i32 {
        return @as(i32, _.sTypoAscender()) - @as(i32, _.sTypoDescender()) + @as(i32, _.sTypoLineGap());
    }

    /// Windows "usWinAscent" metric (above baseline).
    pub fn usWinAscent(): u16 {
        return _.data.readU16(Os2.US_WIN_ASCENT_OFFSET) catch return 0;
    }

    /// Windows "usWinDescent" metric (positive magnitude below baseline).
    pub fn usWinDescent(): u16 {
        return _.data.readU16(Os2.US_WIN_DESCENT_OFFSET) catch return 0;
    }

    // ---- Version 1+ fields ----

    /// Code Page Character Range Bits 0-31 (Version 1+).
    pub fn ulCodePageRange1(): u32? {
        if (_.ver < 1 || _.data.len() < OS2_V1_BYTE_LEN) return null;
        return _.data.readU32(Os2.UL_CODE_PAGE_RANGE_1_OFFSET) catch return null;
    }

    /// Code Page Character Range Bits 32-63 (Version 1+).
    pub fn ulCodePageRange2(): u32? {
        if (_.ver < 1 || _.data.len() < OS2_V1_BYTE_LEN) return null;
        return _.data.readU32(Os2.UL_CODE_PAGE_RANGE_2_OFFSET) catch return null;
    }

    /// Combined 64-bit `CodePageRange` (Version 1+).
    pub fn codePageRange(): CodePageRange? {
        const r1 = _.ulCodePageRange1() orelse return null;
        const r2 = _.ulCodePageRange2() orelse return null;
        return CodePageRange.new(r1, r2);
    }

    // ---- Version 2+ fields ----

    /// Distance between baseline and approximate height of non-ascending lowercase letters (Version 2+).
    pub fn sxHeight(): i16? {
        if (_.ver < 2 || _.data.len() < OS2_V2_BYTE_LEN) return null;
        return _.data.readI16(Os2.SX_HEIGHT_OFFSET) catch return null;
    }

    /// Distance between baseline and approximate height of uppercase letters (Version 2+).
    pub fn sCapHeight(): i16? {
        if (_.ver < 2 || _.data.len() < OS2_V2_BYTE_LEN) return null;
        return _.data.readI16(Os2.S_CAP_HEIGHT_OFFSET) catch return null;
    }

    /// Default character for glyphs not in the font (Version 2+).
    pub fn usDefaultChar(): u16? {
        if (_.ver < 2 || _.data.len() < OS2_V2_BYTE_LEN) return null;
        return _.data.readU16(Os2.US_DEFAULT_CHAR_OFFSET) catch return null;
    }

    /// Break character used for word separation, typically `0x0020` (Version 2+).
    pub fn usBreakChar(): u16? {
        if (_.ver < 2 || _.data.len() < OS2_V2_BYTE_LEN) return null;
        return _.data.readU16(Os2.US_BREAK_CHAR_OFFSET) catch return null;
    }

    /// Maximum length of a target glyph context for OpenType Layout (Version 2+).
    pub fn usMaxContext(): u16? {
        if (_.ver < 2 || _.data.len() < OS2_V2_BYTE_LEN) return null;
        return _.data.readU16(Os2.US_MAX_CONTEXT_OFFSET) catch return null;
    }

    // ---- Version 5+ fields ----

    /// Lower value of the size range for which this font was designed, in TWIPs (1/20 pt) (Version 5+).
    pub fn usLowerOpticalPointSize(): u16? {
        if (_.ver < 5 || _.data.len() < OS2_V5_BYTE_LEN) return null;
        return _.data.readU16(Os2.US_LOWER_OPTICAL_POINT_SIZE_OFFSET) catch return null;
    }

    /// Upper value of the size range for which this font was designed, in TWIPs (1/20 pt) (Version 5+).
    pub fn usUpperOpticalPointSize(): u16? {
        if (_.ver < 5 || _.data.len() < OS2_V5_BYTE_LEN) return null;
        return _.data.readU16(Os2.US_UPPER_OPTICAL_POINT_SIZE_OFFSET) catch return null;
    }

    /// Lower optical size in points (`usLowerOpticalPointSize / 20.0`), if present.
    pub fn lowerOpticalPointSizePt(): f32? {
        const twips = _.usLowerOpticalPointSize() orelse return null;
        return @as(f32, @floatFromInt(twips)) / 20.0;
    }

    /// Upper optical size in points (`usUpperOpticalPointSize / 20.0`), if present.
    pub fn upperOpticalPointSizePt(): f32? {
        const twips = _.usUpperOpticalPointSize() orelse return null;
        return @as(f32, @floatFromInt(twips)) / 20.0;
    }

    /// Human-readable CSS/OpenType weight class name.
    pub fn weightClassName(): []const u8 {
        const w = _.usWeightClass();
        if (w <= 150) return "Thin";
        if (w <= 250) return "ExtraLight";
        if (w <= 350) return "Light";
        if (w <= 450) return "Regular";
        if (w <= 550) return "Medium";
        if (w <= 650) return "SemiBold";
        if (w <= 750) return "Bold";
        if (w <= 850) return "ExtraBold";
        return "Black";
    }

    /// Human-readable OpenType width class name (`1..=9`).
    pub fn widthClassName(): []const u8 {
        return switch (_.usWidthClass()) {
            1 => "UltraCondensed",
            2 => "ExtraCondensed",
            3 => "Condensed",
            4 => "SemiCondensed",
            5 => "Normal",
            6 => "SemiExpanded",
            7 => "Expanded",
            8 => "ExtraExpanded",
            9 => "UltraExpanded",
            else => "Normal",
        };
    }
}

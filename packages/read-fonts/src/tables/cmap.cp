// OpenType `cmap` (Character to Glyph Index Mapping) table — Formats 0, 2, 4, 6, 8, 10, 12, 13, 14.
//
// Ported from `read_fonts::tables::cmap` (crates.io/read-fonts@0.47.0).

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
// Encoding Constants & Shared Types
// ============================================================================

pub const CMAP_PLATFORM_UNICODE: u16 = 0;
pub const CMAP_PLATFORM_MACINTOSH: u16 = 1;
pub const CMAP_PLATFORM_ISO: u16 = 2;
pub const CMAP_PLATFORM_WINDOWS: u16 = 3;
pub const CMAP_PLATFORM_CUSTOM: u16 = 4;

pub const WINDOWS_SYMBOL_ENCODING: u16 = 0;
pub const WINDOWS_UNICODE_BMP_ENCODING: u16 = 1;
pub const WINDOWS_UNICODE_FULL_ENCODING: u16 = 10;

pub const UNICODE_1_0_ENCODING: u16 = 0;
pub const UNICODE_1_1_ENCODING: u16 = 1;
pub const UNICODE_ISO_ENCODING: u16 = 2;
pub const UNICODE_2_0_BMP_ENCODING: u16 = 3;
pub const UNICODE_2_0_FULL_ENCODING: u16 = 4;
pub const UNICODE_VARIATION_SEQUENCES_ENCODING: u16 = 5;
pub const UNICODE_FULL_ENCODING: u16 = 6;

/// A `(codepoint, glyphId)` mapping pair yielded by cmap iterators.
pub struct CmapMapping {
    pub codepoint: u32;
    pub glyphId: GlyphId;

    pub fn eql(other: CmapMapping): bool {
        return _.codepoint == other.codepoint && _.glyphId.eql(other.glyphId);
    }
}

/// Bounds applied when iterating over potentially huge Format 12/13 ranges.
pub struct CmapIterLimits {
    /// Maximum Unicode codepoint to emit (default `0x10FFFF`).
    pub maxChar: u32;
    /// Maximum number of glyphs in the font (default `0xFFFFFFFF`).
    pub glyphCount: u32;

    pub static fn defaultLimits(): CmapIterLimits {
        return CmapIterLimits {
            maxChar: 0x10FFFF,
            glyphCount: 0xFFFFFFFF,
        };
    }

    pub static fn unbounded(): CmapIterLimits {
        return CmapIterLimits {
            maxChar: 0xFFFFFFFF,
            glyphCount: 0xFFFFFFFF,
        };
    }

    pub static fn forGlyphCount(numGlyphs: u32): CmapIterLimits {
        return CmapIterLimits {
            maxChar: 0x10FFFF,
            glyphCount: numGlyphs,
        };
    }
}

/// Discriminant for `MapVariant`.
pub enum MapVariantKind {
    /// The variation selector should be ignored and the nominal cmap mapping used.
    UseDefault,
    /// Use the explicit variant `GlyphId`.
    Variant,
}

/// Result of mapping a `(codepoint, variationSelector)` pair in `Cmap14`.
pub struct MapVariant {
    pub kind: MapVariantKind;
    pub glyphId: GlyphId;

    pub static fn useDefault(): MapVariant {
        return MapVariant {
            kind: MapVariantKind.UseDefault,
            glyphId: GlyphId.NOTDEF,
        };
    }

    pub static fn variant(gid: GlyphId): MapVariant {
        return MapVariant {
            kind: MapVariantKind.Variant,
            glyphId: gid,
        };
    }

    pub fn isUseDefault(): bool {
        return _.kind == MapVariantKind.UseDefault;
    }

    pub fn isVariant(): bool {
        return _.kind == MapVariantKind.Variant;
    }

    pub fn variantGlyph(): GlyphId? {
        if (_.kind == MapVariantKind.Variant) {
            return _.glyphId;
        }
        return null;
    }

    pub fn eql(other: MapVariant): bool {
        return _.kind == other.kind && _.glyphId.eql(other.glyphId);
    }
}

// ============================================================================
// `SequentialMapGroup` & `ConstantMapGroup` (Formats 8, 12, 13)
// ============================================================================

/// A 12-byte sequential mapping group used by `cmap` Formats 8 and 12.
///
/// Codepoints in `[startCharCode..=endCharCode]` map sequentially to
/// `startGlyphId + (cp - startCharCode)`.
pub struct SequentialMapGroup {
    pub startCharCode: u32;
    pub endCharCode: u32;
    pub startGlyphId: u32;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn readAt(data: FontData, offset: usize): SequentialMapGroup! {
        const s = try data.readU32(offset);
        const e = try data.readU32(offset + 4);
        const g = try data.readU32(offset + 8);
        return SequentialMapGroup {
            startCharCode: s,
            endCharCode: e,
            startGlyphId: g,
        };
    }

    pub fn mapCodepoint(cp: u32): GlyphId? {
        if (cp < _.startCharCode || cp > _.endCharCode) return null;
        const delta = cp - _.startCharCode;
        return GlyphId.new(_.startGlyphId +% delta);
    }
}

/// A 12-byte constant mapping group used by `cmap` Format 13.
///
/// Every codepoint in `[startCharCode..=endCharCode]` maps to the same `glyphId`.
pub struct ConstantMapGroup {
    pub startCharCode: u32;
    pub endCharCode: u32;
    pub glyphId: u32;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn readAt(data: FontData, offset: usize): ConstantMapGroup! {
        const s = try data.readU32(offset);
        const e = try data.readU32(offset + 4);
        const g = try data.readU32(offset + 8);
        return ConstantMapGroup {
            startCharCode: s,
            endCharCode: e,
            glyphId: g,
        };
    }

    pub fn mapCodepoint(cp: u32): GlyphId? {
        if (cp < _.startCharCode || cp > _.endCharCode) return null;
        return GlyphId.new(_.glyphId);
    }
}

// ============================================================================
// `Cmap0` — Format 0: Byte Encoding Table
// ============================================================================

/// `cmap` Format 0 subtable (262 bytes): maps single-byte character codes `0..=255`
/// directly to 8-bit glyph IDs.
pub struct Cmap0 {
    pub data: FontData;

    pub const BYTE_LEN: usize = 262;
    pub const GLYPH_ID_ARRAY_OFFSET: usize = 6;

    pub static fn read(data: FontData): Cmap0! {
        if (data.len() < Cmap0.BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 0) {
            return ReadError.InvalidFormat;
        }
        return Cmap0 { data: data };
    }

    pub fn format(): u16 {
        return 0;
    }

    pub fn length(): u16 {
        return _.data.readU16(2) catch return 0;
    }

    pub fn language(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    pub fn glyphIdArray(): []const u8 {
        return _.data.readBytes(Cmap0.GLYPH_ID_ARRAY_OFFSET, 256) catch return "";
    }

    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        if (codepoint >= 256) return null;
        const arr = _.glyphIdArray();
        if (arr.len < 256) return null;
        return GlyphId.new(@as(u32, arr[@as(usize, codepoint)]));
    }

    pub fn iter(): Cmap0Iter {
        return Cmap0Iter {
            glyphIds: _.glyphIdArray(),
            pos: 0,
        };
    }
}

/// Iterator over all `(codepoint, glyphId)` pairs in a `Cmap0` subtable.
pub struct Cmap0Iter {
    pub glyphIds: []const u8;
    pub pos: u32;

    pub fn next(*_): CmapMapping? {
        const idx = @as(usize, _.pos);
        if (idx >= _.glyphIds.len) return null;
        const cp = _.pos;
        _.pos += 1;
        return CmapMapping {
            codepoint: cp,
            glyphId: GlyphId.new(@as(u32, _.glyphIds[idx])),
        };
    }
}

// ============================================================================
// `Cmap2` — Format 2: High-Byte Mapping Through Table
// ============================================================================

/// 8-byte `SubHeader` record inside a `cmap` Format 2 subtable.
pub struct Cmap2SubHeader {
    pub firstCode: u16;
    pub entryCount: u16;
    pub idDelta: i16;
    pub idRangeOffset: u16;

    pub const RAW_BYTE_LEN: usize = 8;
}

/// `cmap` Format 2 subtable (mixed 8/16-bit CJK encoding).
pub struct Cmap2 {
    pub data: FontData;

    pub const HEADER_BYTE_LEN: usize = 518; // 6 + 256 * 2
    pub const SUB_HEADER_KEYS_OFFSET: usize = 6;
    pub const SUB_HEADERS_OFFSET: usize = 518;

    pub static fn read(data: FontData): Cmap2! {
        if (data.len() < Cmap2.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 2) {
            return ReadError.InvalidFormat;
        }
        return Cmap2 { data: data };
    }

    pub fn format(): u16 {
        return 2;
    }

    pub fn length(): u16 {
        return _.data.readU16(2) catch return 0;
    }

    pub fn language(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    /// Read the subHeaderKey (byte offset into subHeaders array, multiple of 8) for `highByte`.
    pub fn subHeaderKey(highByte: u8): u16 {
        const off = Cmap2.SUB_HEADER_KEYS_OFFSET + @as(usize, highByte) * 2;
        return _.data.readU16(off) catch return 0;
    }

    /// Read the `Cmap2SubHeader` at byte offset `keyOffset` (multiple of 8) from `SUB_HEADERS_OFFSET`.
    pub fn subHeaderByKey(keyOffset: u16): Cmap2SubHeader? {
        const off = Cmap2.SUB_HEADERS_OFFSET + @as(usize, keyOffset);
        const fc = _.data.readU16(off) catch return null;
        const ec = _.data.readU16(off + 2) catch return null;
        const delta = _.data.readI16(off + 4) catch return null;
        const rangeOff = _.data.readU16(off + 6) catch return null;
        return Cmap2SubHeader {
            firstCode: fc,
            entryCount: ec,
            idDelta: delta,
            idRangeOffset: rangeOff,
        };
    }

    /// Map an 8-bit or 16-bit character code using Format 2 subheader lookup.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        if (codepoint > 0xFFFF) return null;
        const hi: u8 = @as(u8, @truncate(codepoint >> 8));
        const lo: u8 = @as(u8, @truncate(codepoint & 0xFF));
        const key: u16 = if (hi == 0) _.subHeaderKey(lo) else _.subHeaderKey(hi);
        const subCode: u16 = if (hi == 0) @as(u16, lo) else @as(u16, lo);
        const sh = _.subHeaderByKey(key) orelse return null;
        if (subCode < sh.firstCode) return null;
        const rel = subCode - sh.firstCode;
        if (rel >= sh.entryCount) return null;
        const rangeOffsetFieldPos = Cmap2.SUB_HEADERS_OFFSET + @as(usize, key) + 6;
        const glyphIdxPos = rangeOffsetFieldPos + @as(usize, sh.idRangeOffset) + @as(usize, rel) * 2;
        const rawGid = _.data.readU16(glyphIdxPos) catch return null;
        if (rawGid == 0) return GlyphId.NOTDEF;
        if (key == 0) {
            return GlyphId.fromU16(rawGid);
        }
        const deltaU16 = @as(u16, @bitCast(sh.idDelta));
        return GlyphId.fromU16(rawGid +% deltaU16);
    }
}

// ============================================================================
// `Cmap4` — Format 4: Segment Mapping to Delta Values (BMP Unicode)
// ============================================================================

/// `cmap` Format 4 subtable (the primary 16-bit BMP Unicode mapping format).
pub struct Cmap4 {
    pub data: FontData;
    pub segCount: usize;
    pub endCodeOffset: usize;
    pub startCodeOffset: usize;
    pub idDeltaOffset: usize;
    pub idRangeOffsetOffset: usize;
    pub glyphIdArrayOffset: usize;
    pub glyphIdArrayLen: usize;

    pub const HEADER_BYTE_LEN: usize = 14;

    pub static fn read(data: FontData): Cmap4! {
        if (data.len() < Cmap4.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 4) {
            return ReadError.InvalidFormat;
        }
        const segX2 = try data.readU16(6);
        if ((segX2 & 1) != 0 || segX2 == 0) {
            return ReadError.MalformedData;
        }
        const segCount = @as(usize, segX2 / 2);
        const endCodeOff: usize = 14;
        const startCodeOff = try checkedAddUsize(endCodeOff, try checkedAddUsize(segCount * 2, 2));
        const idDeltaOff = try checkedAddUsize(startCodeOff, segCount * 2);
        const idRangeOff = try checkedAddUsize(idDeltaOff, segCount * 2);
        const glyphArrOff = try checkedAddUsize(idRangeOff, segCount * 2);
        if (data.len() < glyphArrOff) {
            return ReadError.OutOfBounds;
        }
        const remBytes = data.len() - glyphArrOff;
        return Cmap4 {
            data: data,
            segCount: segCount,
            endCodeOffset: endCodeOff,
            startCodeOffset: startCodeOff,
            idDeltaOffset: idDeltaOff,
            idRangeOffsetOffset: idRangeOff,
            glyphIdArrayOffset: glyphArrOff,
            glyphIdArrayLen: remBytes / 2,
        };
    }

    pub fn format(): u16 {
        return 4;
    }

    pub fn length(): u16 {
        return _.data.readU16(2) catch return 0;
    }

    pub fn language(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    pub fn segCountX2(): u16 {
        return @as(u16, @intCast(_.segCount * 2));
    }

    pub fn searchRange(): u16 {
        return _.data.readU16(8) catch return 0;
    }

    pub fn entrySelector(): u16 {
        return _.data.readU16(10) catch return 0;
    }

    pub fn rangeShift(): u16 {
        return _.data.readU16(12) catch return 0;
    }

    pub fn endCode(segIndex: usize): u16? {
        if (segIndex >= _.segCount) return null;
        return _.data.readU16(_.endCodeOffset + segIndex * 2) catch return null;
    }

    pub fn startCode(segIndex: usize): u16? {
        if (segIndex >= _.segCount) return null;
        return _.data.readU16(_.startCodeOffset + segIndex * 2) catch return null;
    }

    pub fn idDelta(segIndex: usize): i16? {
        if (segIndex >= _.segCount) return null;
        return _.data.readI16(_.idDeltaOffset + segIndex * 2) catch return null;
    }

    pub fn idRangeOffset(segIndex: usize): u16? {
        if (segIndex >= _.segCount) return null;
        return _.data.readU16(_.idRangeOffsetOffset + segIndex * 2) catch return null;
    }

    pub fn glyphIdArrayEntry(index: usize): u16? {
        if (index >= _.glyphIdArrayLen) return null;
        return _.data.readU16(_.glyphIdArrayOffset + index * 2) catch return null;
    }

    /// Resolve a codepoint within a known segment `segIndex`.
    pub fn mapInSegment(segIndex: usize, codepoint16: u16): GlyphId? {
        const sc = _.startCode(segIndex) orelse return null;
        const ec = _.endCode(segIndex) orelse return null;
        if (codepoint16 < sc || codepoint16 > ec) return null;
        const delta = _.idDelta(segIndex) orelse return null;
        const deltaU16 = @as(u16, @bitCast(delta));
        const rangeOff = _.idRangeOffset(segIndex) orelse return null;
        if (rangeOff == 0) {
            return GlyphId.fromU16(codepoint16 +% deltaU16);
        }
        // Spec formula: *(idRangeOffset[i]/2 + (c - startCode[i]) + &idRangeOffset[i])
        const rangeFieldByteOff = _.idRangeOffsetOffset + segIndex * 2;
        const targetByteOff = rangeFieldByteOff + @as(usize, rangeOff) + @as(usize, codepoint16 - sc) * 2;
        const rawGid = _.data.readU16(targetByteOff) catch return null;
        if (rawGid == 0) {
            return GlyphId.NOTDEF;
        }
        return GlyphId.fromU16(rawGid +% deltaU16);
    }

    /// Binary search `endCode` segments to map `codepoint` to a `GlyphId`.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        if (codepoint > 0xFFFF) return null;
        const cp16 = @as(u16, @intCast(codepoint));
        let lo: usize = 0;
        let hi: usize = _.segCount;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ec = _.endCode(mid) orelse return null;
            if (ec < cp16) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo >= _.segCount) return null;
        return _.mapInSegment(lo, cp16);
    }

    pub fn iter(): Cmap4Iter {
        let it = Cmap4Iter {
            cmap: _,
            segIndex: 0,
            curCode: 0,
            curEnd: 0,
            done: false,
        };
        it.loadSegment(0);
        return it;
    }
}

/// Iterator over all `(codepoint, glyphId)` pairs in a `Cmap4` subtable.
pub struct Cmap4Iter {
    pub cmap: Cmap4;
    pub segIndex: usize;
    pub curCode: u32;
    pub curEnd: u32;
    pub done: bool;

    fn loadSegment(*_, idx: usize) {
        let s = idx;
        while (s < _.cmap.segCount) {
            const sc = _.cmap.startCode(s) orelse {
                _.done = true;
                return;
            };
            const ec = _.cmap.endCode(s) orelse {
                _.done = true;
                return;
            };
            // Skip sentinel 0xFFFF segment or inverted segments
            if (sc == 0xFFFF && ec == 0xFFFF) {
                s += 1;
                continue;
            }
            if (sc <= ec) {
                _.segIndex = s;
                _.curCode = @as(u32, sc);
                _.curEnd = @as(u32, ec);
                return;
            }
            s += 1;
        }
        _.done = true;
    }

    pub fn next(*_): CmapMapping? {
        while (!_.done) {
            if (_.curCode <= _.curEnd) {
                const cp = _.curCode;
                _.curCode += 1;
                if (gid := _.cmap.mapInSegment(_.segIndex, @as(u16, @intCast(cp)))) {
                    return CmapMapping { codepoint: cp, glyphId: gid };
                }
                continue;
            }
            _.loadSegment(_.segIndex + 1);
        }
        return null;
    }
}

// ============================================================================
// `Cmap6` — Format 6: Trimmed Table Mapping
// ============================================================================

/// `cmap` Format 6 subtable: contiguous 16-bit range mapped directly to `u16` glyph IDs.
pub struct Cmap6 {
    pub data: FontData;
    pub firstCodeVal: u16;
    pub entryCountVal: u16;

    pub const HEADER_BYTE_LEN: usize = 10;

    pub static fn read(data: FontData): Cmap6! {
        if (data.len() < Cmap6.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 6) {
            return ReadError.InvalidFormat;
        }
        const fc = try data.readU16(6);
        const ec = try data.readU16(8);
        const arrBytes = try checkedMulUsize(@as(usize, ec), 2);
        const total = try checkedAddUsize(Cmap6.HEADER_BYTE_LEN, arrBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap6 {
            data: data,
            firstCodeVal: fc,
            entryCountVal: ec,
        };
    }

    pub fn format(): u16 {
        return 6;
    }

    pub fn length(): u16 {
        return _.data.readU16(2) catch return 0;
    }

    pub fn language(): u16 {
        return _.data.readU16(4) catch return 0;
    }

    pub fn firstCode(): u16 {
        return _.firstCodeVal;
    }

    pub fn entryCount(): u16 {
        return _.entryCountVal;
    }

    pub fn glyphIdArray(): U16Array {
        return U16Array.new(_.data, Cmap6.HEADER_BYTE_LEN, @as(usize, _.entryCountVal)) catch return U16Array { data: FontData.EMPTY, count: 0 };
    }

    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        const fc = @as(u32, _.firstCodeVal);
        if (codepoint < fc) return null;
        const idx = @as(usize, codepoint - fc);
        if (idx >= @as(usize, _.entryCountVal)) return null;
        const gid = _.data.readU16(Cmap6.HEADER_BYTE_LEN + idx * 2) catch return null;
        return GlyphId.fromU16(gid);
    }

    pub fn iter(): Cmap6Iter {
        return Cmap6Iter {
            cmap: _,
            index: 0,
        };
    }
}

/// Iterator over all `(codepoint, glyphId)` pairs in a `Cmap6` subtable.
pub struct Cmap6Iter {
    pub cmap: Cmap6;
    pub index: usize;

    pub fn next(*_): CmapMapping? {
        if (_.index >= @as(usize, _.cmap.entryCountVal)) return null;
        const gid = _.cmap.data.readU16(Cmap6.HEADER_BYTE_LEN + _.index * 2) catch return null;
        const cp = @as(u32, _.cmap.firstCodeVal) + @as(u32, @intCast(_.index));
        _.index += 1;
        return CmapMapping {
            codepoint: cp,
            glyphId: GlyphId.fromU16(gid),
        };
    }
}

// ============================================================================
// `Cmap8` — Format 8: Mixed 16-bit and 32-bit Coverage
// ============================================================================

/// `cmap` Format 8 subtable (discouraged mixed 16/32-bit UTF-16 coverage).
pub struct Cmap8 {
    pub data: FontData;
    pub groupCount: u32;

    pub const IS32_OFFSET: usize = 12;
    pub const IS32_BYTE_LEN: usize = 8192;
    pub const NUM_GROUPS_OFFSET: usize = 8204;
    pub const GROUPS_OFFSET: usize = 8208;

    pub static fn read(data: FontData): Cmap8! {
        if (data.len() < Cmap8.GROUPS_OFFSET) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 8) {
            return ReadError.InvalidFormat;
        }
        const grpCount = try data.readU32(Cmap8.NUM_GROUPS_OFFSET);
        const groupsBytes = try checkedMulUsize(@as(usize, grpCount), SequentialMapGroup.RAW_BYTE_LEN);
        const total = try checkedAddUsize(Cmap8.GROUPS_OFFSET, groupsBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap8 {
            data: data,
            groupCount: grpCount,
        };
    }

    pub fn format(): u16 {
        return 8;
    }

    pub fn length(): u32 {
        return _.data.readU32(4) catch return 0;
    }

    pub fn language(): u32 {
        return _.data.readU32(8) catch return 0;
    }

    /// 8192-byte packed bit array indicating whether a 16-bit code unit starts a 32-bit character.
    pub fn is32(): []const u8 {
        return _.data.readBytes(Cmap8.IS32_OFFSET, Cmap8.IS32_BYTE_LEN) catch return "";
    }

    pub fn numGroups(): u32 {
        return _.groupCount;
    }

    pub fn group(index: usize): SequentialMapGroup? {
        if (index >= @as(usize, _.groupCount)) return null;
        return SequentialMapGroup.readAt(_.data, Cmap8.GROUPS_OFFSET + index * SequentialMapGroup.RAW_BYTE_LEN) catch return null;
    }

    /// Binary search `SequentialMapGroup` entries for `codepoint`.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.groupCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const g = _.group(mid) orelse return null;
            if (codepoint < g.startCharCode) {
                hi = mid;
            } else if (codepoint > g.endCharCode) {
                lo = mid + 1;
            } else {
                return g.mapCodepoint(codepoint);
            }
        }
        return null;
    }
}

// ============================================================================
// `Cmap10` — Format 10: Trimmed Array (32-bit)
// ============================================================================

/// `cmap` Format 10 subtable: contiguous 32-bit character code range mapped to `u16` glyph IDs.
pub struct Cmap10 {
    pub data: FontData;
    pub startChar: u32;
    pub charCount: u32;

    pub const HEADER_BYTE_LEN: usize = 20;

    pub static fn read(data: FontData): Cmap10! {
        if (data.len() < Cmap10.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 10) {
            return ReadError.InvalidFormat;
        }
        const sc = try data.readU32(12);
        const nc = try data.readU32(16);
        const arrBytes = try checkedMulUsize(@as(usize, nc), 2);
        const total = try checkedAddUsize(Cmap10.HEADER_BYTE_LEN, arrBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap10 {
            data: data,
            startChar: sc,
            charCount: nc,
        };
    }

    pub fn format(): u16 {
        return 10;
    }

    pub fn length(): u32 {
        return _.data.readU32(4) catch return 0;
    }

    pub fn language(): u32 {
        return _.data.readU32(8) catch return 0;
    }

    pub fn startCharCode(): u32 {
        return _.startChar;
    }

    pub fn numChars(): u32 {
        return _.charCount;
    }

    pub fn glyphIdArray(): U16Array {
        return U16Array.new(_.data, Cmap10.HEADER_BYTE_LEN, @as(usize, _.charCount)) catch return U16Array { data: FontData.EMPTY, count: 0 };
    }

    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        if (codepoint < _.startChar) return null;
        const idx = @as(usize, codepoint - _.startChar);
        if (idx >= @as(usize, _.charCount)) return null;
        const gid = _.data.readU16(Cmap10.HEADER_BYTE_LEN + idx * 2) catch return null;
        return GlyphId.fromU16(gid);
    }

    pub fn iter(): Cmap10Iter {
        return Cmap10Iter {
            cmap: _,
            index: 0,
        };
    }
}

/// Iterator over all `(codepoint, glyphId)` pairs in a `Cmap10` subtable.
pub struct Cmap10Iter {
    pub cmap: Cmap10;
    pub index: usize;

    pub fn next(*_): CmapMapping? {
        if (_.index >= @as(usize, _.cmap.charCount)) return null;
        const gid = _.cmap.data.readU16(Cmap10.HEADER_BYTE_LEN + _.index * 2) catch return null;
        const cp = _.cmap.startChar +% @as(u32, @intCast(_.index));
        _.index += 1;
        return CmapMapping {
            codepoint: cp,
            glyphId: GlyphId.fromU16(gid),
        };
    }
}

// ============================================================================
// `Cmap12` — Format 12: Segmented Coverage (Full Unicode 32-bit)
// ============================================================================

/// `cmap` Format 12 subtable (standard full-Unicode 32-bit segmented coverage).
pub struct Cmap12 {
    pub data: FontData;
    pub groupCount: u32;

    pub const HEADER_BYTE_LEN: usize = 16;

    pub static fn read(data: FontData): Cmap12! {
        if (data.len() < Cmap12.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 12) {
            return ReadError.InvalidFormat;
        }
        const grpCount = try data.readU32(12);
        const groupsBytes = try checkedMulUsize(@as(usize, grpCount), SequentialMapGroup.RAW_BYTE_LEN);
        const total = try checkedAddUsize(Cmap12.HEADER_BYTE_LEN, groupsBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap12 {
            data: data,
            groupCount: grpCount,
        };
    }

    pub fn format(): u16 {
        return 12;
    }

    pub fn length(): u32 {
        return _.data.readU32(4) catch return 0;
    }

    pub fn language(): u32 {
        return _.data.readU32(8) catch return 0;
    }

    pub fn numGroups(): u32 {
        return _.groupCount;
    }

    pub fn group(index: usize): SequentialMapGroup? {
        if (index >= @as(usize, _.groupCount)) return null;
        return SequentialMapGroup.readAt(_.data, Cmap12.HEADER_BYTE_LEN + index * SequentialMapGroup.RAW_BYTE_LEN) catch return null;
    }

    /// Binary search `SequentialMapGroup` entries for `codepoint`.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.groupCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const g = _.group(mid) orelse return null;
            if (codepoint < g.startCharCode) {
                hi = mid;
            } else if (codepoint > g.endCharCode) {
                lo = mid + 1;
            } else {
                return g.mapCodepoint(codepoint);
            }
        }
        return null;
    }

    pub fn iter(): Cmap12Iter {
        return _.iterWithLimits(CmapIterLimits.defaultLimits());
    }

    pub fn iterWithLimits(limits: CmapIterLimits): Cmap12Iter {
        let it = Cmap12Iter {
            cmap: _,
            limits: limits,
            groupIndex: 0,
            curCode: 0,
            curEnd: 0,
            curGlyph: 0,
            done: false,
        };
        it.loadGroup(0);
        return it;
    }
}

/// Iterator over `(codepoint, glyphId)` pairs in a `Cmap12` subtable.
pub struct Cmap12Iter {
    pub cmap: Cmap12;
    pub limits: CmapIterLimits;
    pub groupIndex: usize;
    pub curCode: u32;
    pub curEnd: u32;
    pub curGlyph: u32;
    pub done: bool;

    fn loadGroup(*_, idx: usize) {
        let i = idx;
        const n = @as(usize, _.cmap.groupCount);
        while (i < n) {
            const g = _.cmap.group(i) orelse {
                _.done = true;
                return;
            };
            if (g.startCharCode <= g.endCharCode && g.startCharCode <= _.limits.maxChar && g.startGlyphId < _.limits.glyphCount) {
                let clampedEnd = if (g.endCharCode > _.limits.maxChar) _.limits.maxChar else g.endCharCode;
                const maxDelta = _.limits.glyphCount - 1 - g.startGlyphId;
                if (clampedEnd - g.startCharCode > maxDelta) {
                    clampedEnd = g.startCharCode + maxDelta;
                }
                _.groupIndex = i;
                _.curCode = g.startCharCode;
                _.curEnd = clampedEnd;
                _.curGlyph = g.startGlyphId;
                return;
            }
            i += 1;
        }
        _.done = true;
    }

    pub fn next(*_): CmapMapping? {
        if (_.done) return null;
        const cp = _.curCode;
        const gid = _.curGlyph;
        if (_.curCode < _.curEnd) {
            _.curCode += 1;
            _.curGlyph += 1;
        } else {
            _.loadGroup(_.groupIndex + 1);
        }
        return CmapMapping {
            codepoint: cp,
            glyphId: GlyphId.new(gid),
        };
    }
}

// ============================================================================
// `Cmap13` — Format 13: Many-to-One Range Mappings
// ============================================================================

/// `cmap` Format 13 subtable (used by Last Resort fonts where entire Unicode ranges
/// map to a single glyph ID).
pub struct Cmap13 {
    pub data: FontData;
    pub groupCount: u32;

    pub const HEADER_BYTE_LEN: usize = 16;

    pub static fn read(data: FontData): Cmap13! {
        if (data.len() < Cmap13.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 13) {
            return ReadError.InvalidFormat;
        }
        const grpCount = try data.readU32(12);
        const groupsBytes = try checkedMulUsize(@as(usize, grpCount), ConstantMapGroup.RAW_BYTE_LEN);
        const total = try checkedAddUsize(Cmap13.HEADER_BYTE_LEN, groupsBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap13 {
            data: data,
            groupCount: grpCount,
        };
    }

    pub fn format(): u16 {
        return 13;
    }

    pub fn length(): u32 {
        return _.data.readU32(4) catch return 0;
    }

    pub fn language(): u32 {
        return _.data.readU32(8) catch return 0;
    }

    pub fn numGroups(): u32 {
        return _.groupCount;
    }

    pub fn group(index: usize): ConstantMapGroup? {
        if (index >= @as(usize, _.groupCount)) return null;
        return ConstantMapGroup.readAt(_.data, Cmap13.HEADER_BYTE_LEN + index * ConstantMapGroup.RAW_BYTE_LEN) catch return null;
    }

    /// Binary search `ConstantMapGroup` entries for `codepoint`.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.groupCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const g = _.group(mid) orelse return null;
            if (codepoint < g.startCharCode) {
                hi = mid;
            } else if (codepoint > g.endCharCode) {
                lo = mid + 1;
            } else {
                return g.mapCodepoint(codepoint);
            }
        }
        return null;
    }

    pub fn iter(): Cmap13Iter {
        return _.iterWithLimits(CmapIterLimits.defaultLimits());
    }

    pub fn iterWithLimits(limits: CmapIterLimits): Cmap13Iter {
        let it = Cmap13Iter {
            cmap: _,
            limits: limits,
            groupIndex: 0,
            curCode: 0,
            curEnd: 0,
            curGlyph: 0,
            done: false,
        };
        it.loadGroup(0);
        return it;
    }
}

/// Iterator over `(codepoint, glyphId)` pairs in a `Cmap13` subtable.
pub struct Cmap13Iter {
    pub cmap: Cmap13;
    pub limits: CmapIterLimits;
    pub groupIndex: usize;
    pub curCode: u32;
    pub curEnd: u32;
    pub curGlyph: u32;
    pub done: bool;

    fn loadGroup(*_, idx: usize) {
        let i = idx;
        const n = @as(usize, _.cmap.groupCount);
        while (i < n) {
            const g = _.cmap.group(i) orelse {
                _.done = true;
                return;
            };
            if (g.startCharCode <= g.endCharCode && g.startCharCode <= _.limits.maxChar && g.glyphId < _.limits.glyphCount) {
                const clampedEnd = if (g.endCharCode > _.limits.maxChar) _.limits.maxChar else g.endCharCode;
                _.groupIndex = i;
                _.curCode = g.startCharCode;
                _.curEnd = clampedEnd;
                _.curGlyph = g.glyphId;
                return;
            }
            i += 1;
        }
        _.done = true;
    }

    pub fn next(*_): CmapMapping? {
        if (_.done) return null;
        const cp = _.curCode;
        const gid = _.curGlyph;
        if (_.curCode < _.curEnd) {
            _.curCode += 1;
        } else {
            _.loadGroup(_.groupIndex + 1);
        }
        return CmapMapping {
            codepoint: cp,
            glyphId: GlyphId.new(gid),
        };
    }
}

// ============================================================================
// `Cmap14` — Format 14: Unicode Variation Sequences (UVS)
// ============================================================================

/// A 4-byte `UnicodeRange` entry inside `DefaultUvs`.
pub struct UvsUnicodeRange {
    /// First Unicode scalar value in this range (24-bit unsigned).
    pub startUnicodeValue: u32;
    /// Number of additional consecutive values in this range (`0` = 1 codepoint).
    pub additionalCount: u8;

    pub const RAW_BYTE_LEN: usize = 4;

    pub fn endUnicodeValue(): u32 {
        return _.startUnicodeValue + @as(u32, _.additionalCount);
    }

    pub fn contains(codepoint: u32): bool {
        return codepoint >= _.startUnicodeValue && codepoint <= _.endUnicodeValue();
    }
}

/// `DefaultUVS` subtable referenced by a `VariationSelectorRecord`.
pub struct DefaultUvs {
    pub data: FontData;
    pub rangeCount: u32;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): DefaultUvs! {
        if (data.len() < DefaultUvs.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const count = try data.readU32(0);
        const bytesLen = try checkedMulUsize(@as(usize, count), UvsUnicodeRange.RAW_BYTE_LEN);
        const total = try checkedAddUsize(DefaultUvs.HEADER_BYTE_LEN, bytesLen);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return DefaultUvs {
            data: data,
            rangeCount: count,
        };
    }

    pub fn numUnicodeValueRanges(): u32 {
        return _.rangeCount;
    }

    pub fn range(index: usize): UvsUnicodeRange? {
        if (index >= @as(usize, _.rangeCount)) return null;
        const off = DefaultUvs.HEADER_BYTE_LEN + index * UvsUnicodeRange.RAW_BYTE_LEN;
        const startVal = (_.data.readUint24(off) catch return null).toU32();
        const addCount = _.data.readU8(off + 3) catch return null;
        return UvsUnicodeRange {
            startUnicodeValue: startVal,
            additionalCount: addCount,
        };
    }

    /// Binary search for whether `codepoint` is covered by a default UVS range.
    pub fn contains(codepoint: u32): bool {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.rangeCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const r = _.range(mid) orelse return false;
            if (codepoint < r.startUnicodeValue) {
                hi = mid;
            } else if (codepoint > r.endUnicodeValue()) {
                lo = mid + 1;
            } else {
                return true;
            }
        }
        return false;
    }
}

/// A 5-byte `UVSMapping` entry inside `NonDefaultUvs`.
pub struct UvsMapping {
    /// Base Unicode scalar value (24-bit unsigned).
    pub unicodeValue: u32;
    /// Alternate glyph ID for this variation sequence.
    pub glyphId: GlyphId16;

    pub const RAW_BYTE_LEN: usize = 5;
}

/// `NonDefaultUVS` subtable referenced by a `VariationSelectorRecord`.
pub struct NonDefaultUvs {
    pub data: FontData;
    pub mappingCount: u32;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): NonDefaultUvs! {
        if (data.len() < NonDefaultUvs.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const count = try data.readU32(0);
        const bytesLen = try checkedMulUsize(@as(usize, count), UvsMapping.RAW_BYTE_LEN);
        const total = try checkedAddUsize(NonDefaultUvs.HEADER_BYTE_LEN, bytesLen);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return NonDefaultUvs {
            data: data,
            mappingCount: count,
        };
    }

    pub fn numUvsMappings(): u32 {
        return _.mappingCount;
    }

    pub fn mapping(index: usize): UvsMapping? {
        if (index >= @as(usize, _.mappingCount)) return null;
        const off = NonDefaultUvs.HEADER_BYTE_LEN + index * UvsMapping.RAW_BYTE_LEN;
        const cp = (_.data.readUint24(off) catch return null).toU32();
        const gid = _.data.readGlyphId16(off + 3) catch return null;
        return UvsMapping {
            unicodeValue: cp,
            glyphId: gid,
        };
    }

    /// Binary search for a non-default variant glyph ID for `codepoint`.
    pub fn lookup(codepoint: u32): GlyphId? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.mappingCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const m = _.mapping(mid) orelse return null;
            if (codepoint < m.unicodeValue) {
                hi = mid;
            } else if (codepoint > m.unicodeValue) {
                lo = mid + 1;
            } else {
                return m.glyphId.toGlyphId();
            }
        }
        return null;
    }
}

/// An 11-byte `VariationSelector` record in a `Cmap14` subtable.
pub struct VariationSelectorRecord {
    /// 24-bit Unicode variation selector codepoint (e.g. `0xFE0E`, `0xFE0F`, `0xE0100`).
    pub varSelector: u32;
    /// Nullable 32-bit offset from start of `Cmap14` to `DefaultUvs`.
    pub defaultUvsOffset: Offset32;
    /// Nullable 32-bit offset from start of `Cmap14` to `NonDefaultUvs`.
    pub nonDefaultUvsOffset: Offset32;

    pub const RAW_BYTE_LEN: usize = 11;

    pub fn defaultUvs(cmap14Data: FontData): DefaultUvs?! {
        if (_.defaultUvsOffset.isNull()) return null;
        const sub = try cmap14Data.resolveOffset32(_.defaultUvsOffset);
        return try DefaultUvs.read(sub);
    }

    pub fn nonDefaultUvs(cmap14Data: FontData): NonDefaultUvs?! {
        if (_.nonDefaultUvsOffset.isNull()) return null;
        const sub = try cmap14Data.resolveOffset32(_.nonDefaultUvsOffset);
        return try NonDefaultUvs.read(sub);
    }
}

/// `cmap` Format 14 subtable: Unicode Variation Sequences.
pub struct Cmap14 {
    pub data: FontData;
    pub numRecords: u32;

    pub const HEADER_BYTE_LEN: usize = 10;

    pub static fn read(data: FontData): Cmap14! {
        if (data.len() < Cmap14.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const fmt = try data.readU16(0);
        if (fmt != 14) {
            return ReadError.InvalidFormat;
        }
        const count = try data.readU32(6);
        const recsBytes = try checkedMulUsize(@as(usize, count), VariationSelectorRecord.RAW_BYTE_LEN);
        const total = try checkedAddUsize(Cmap14.HEADER_BYTE_LEN, recsBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap14 {
            data: data,
            numRecords: count,
        };
    }

    pub fn format(): u16 {
        return 14;
    }

    pub fn length(): u32 {
        return _.data.readU32(2) catch return 0;
    }

    pub fn numVarSelectorRecords(): u32 {
        return _.numRecords;
    }

    pub fn varSelectorRecord(index: usize): VariationSelectorRecord? {
        if (index >= @as(usize, _.numRecords)) return null;
        const off = Cmap14.HEADER_BYTE_LEN + index * VariationSelectorRecord.RAW_BYTE_LEN;
        const sel = (_.data.readUint24(off) catch return null).toU32();
        const defOff = _.data.readOffset32(off + 3) catch return null;
        const nonDefOff = _.data.readOffset32(off + 7) catch return null;
        return VariationSelectorRecord {
            varSelector: sel,
            defaultUvsOffset: defOff,
            nonDefaultUvsOffset: nonDefOff,
        };
    }

    /// Binary search for the `VariationSelectorRecord` matching `selector`.
    pub fn findSelector(selector: u32): VariationSelectorRecord? {
        let lo: usize = 0;
        let hi: usize = @as(usize, _.numRecords);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.varSelectorRecord(mid) orelse return null;
            if (selector < rec.varSelector) {
                hi = mid;
            } else if (selector > rec.varSelector) {
                lo = mid + 1;
            } else {
                return rec;
            }
        }
        return null;
    }

    /// Map a `(codepoint, selector)` Unicode Variation Sequence.
    pub fn mapVariant(codepoint: u32, selector: u32): MapVariant? {
        const rec = _.findSelector(selector) orelse return null;
        if (defUvs := (rec.defaultUvs(_.data) catch null)) {
            if (defUvs.contains(codepoint)) {
                return MapVariant.useDefault();
            }
        }
        if (nonDefUvs := (rec.nonDefaultUvs(_.data) catch null)) {
            if (gid := nonDefUvs.lookup(codepoint)) {
                return MapVariant.variant(gid);
            }
        }
        return null;
    }

    pub fn iterSelectors(): Cmap14SelectorIter {
        return Cmap14SelectorIter { cmap14: _, index: 0 };
    }
}

/// Iterator over `VariationSelectorRecord` entries in a `Cmap14` subtable.
pub struct Cmap14SelectorIter {
    pub cmap14: Cmap14;
    pub index: usize;

    pub fn next(*_): VariationSelectorRecord? {
        const rec = _.cmap14.varSelectorRecord(_.index) orelse return null;
        _.index += 1;
        return rec;
    }
}

// ============================================================================
// `CmapSubtable` — Unified Wrapper Over Formats 0, 2, 4, 6, 8, 10, 12, 13, 14
// ============================================================================

/// Supported `cmap` subtable format tags.
pub enum CmapSubtableFormat {
    Format0,
    Format2,
    Format4,
    Format6,
    Format8,
    Format10,
    Format12,
    Format13,
    Format14,
}

/// Unified `cmap` subtable handle dispatching to Formats 0, 2, 4, 6, 8, 10, 12, 13, or 14.
pub struct CmapSubtable {
    pub fmt: CmapSubtableFormat;
    pub data: FontData;

    /// Parse and validate any supported `cmap` subtable format from `data`.
    pub static fn read(data: FontData): CmapSubtable! {
        const rawFmt = try data.readU16(0);
        if (rawFmt == 0) {
            * = try Cmap0.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format0, data: data };
        }
        if (rawFmt == 2) {
            * = try Cmap2.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format2, data: data };
        }
        if (rawFmt == 4) {
            * = try Cmap4.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format4, data: data };
        }
        if (rawFmt == 6) {
            * = try Cmap6.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format6, data: data };
        }
        if (rawFmt == 8) {
            * = try Cmap8.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format8, data: data };
        }
        if (rawFmt == 10) {
            * = try Cmap10.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format10, data: data };
        }
        if (rawFmt == 12) {
            * = try Cmap12.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format12, data: data };
        }
        if (rawFmt == 13) {
            * = try Cmap13.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format13, data: data };
        }
        if (rawFmt == 14) {
            * = try Cmap14.read(data);
            return CmapSubtable { fmt: CmapSubtableFormat.Format14, data: data };
        }
        return ReadError.InvalidFormat;
    }

    pub fn format(): CmapSubtableFormat {
        return _.fmt;
    }

    pub fn formatNumber(): u16 {
        return switch (_.fmt) {
            .Format0 => 0,
            .Format2 => 2,
            .Format4 => 4,
            .Format6 => 6,
            .Format8 => 8,
            .Format10 => 10,
            .Format12 => 12,
            .Format13 => 13,
            .Format14 => 14,
        };
    }

    pub fn asFormat0(): Cmap0? {
        if (_.fmt != CmapSubtableFormat.Format0) return null;
        return Cmap0.read(_.data) catch return null;
    }

    pub fn asFormat2(): Cmap2? {
        if (_.fmt != CmapSubtableFormat.Format2) return null;
        return Cmap2.read(_.data) catch return null;
    }

    pub fn asFormat4(): Cmap4? {
        if (_.fmt != CmapSubtableFormat.Format4) return null;
        return Cmap4.read(_.data) catch return null;
    }

    pub fn asFormat6(): Cmap6? {
        if (_.fmt != CmapSubtableFormat.Format6) return null;
        return Cmap6.read(_.data) catch return null;
    }

    pub fn asFormat8(): Cmap8? {
        if (_.fmt != CmapSubtableFormat.Format8) return null;
        return Cmap8.read(_.data) catch return null;
    }

    pub fn asFormat10(): Cmap10? {
        if (_.fmt != CmapSubtableFormat.Format10) return null;
        return Cmap10.read(_.data) catch return null;
    }

    pub fn asFormat12(): Cmap12? {
        if (_.fmt != CmapSubtableFormat.Format12) return null;
        return Cmap12.read(_.data) catch return null;
    }

    pub fn asFormat13(): Cmap13? {
        if (_.fmt != CmapSubtableFormat.Format13) return null;
        return Cmap13.read(_.data) catch return null;
    }

    pub fn asFormat14(): Cmap14? {
        if (_.fmt != CmapSubtableFormat.Format14) return null;
        return Cmap14.read(_.data) catch return null;
    }

    pub fn language(): u32 {
        return switch (_.fmt) {
            .Format0 => if (s := _.asFormat0()) @as(u32, s.language()) else 0,
            .Format2 => if (s := _.asFormat2()) @as(u32, s.language()) else 0,
            .Format4 => if (s := _.asFormat4()) @as(u32, s.language()) else 0,
            .Format6 => if (s := _.asFormat6()) @as(u32, s.language()) else 0,
            .Format8 => if (s := _.asFormat8()) s.language() else 0,
            .Format10 => if (s := _.asFormat10()) s.language() else 0,
            .Format12 => if (s := _.asFormat12()) s.language() else 0,
            .Format13 => if (s := _.asFormat13()) s.language() else 0,
            .Format14 => 0,
        };
    }

    /// Map `codepoint` to a nominal `GlyphId` using this subtable.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        return switch (_.fmt) {
            .Format0 => if (s := _.asFormat0()) s.mapCodepoint(codepoint) else null,
            .Format2 => if (s := _.asFormat2()) s.mapCodepoint(codepoint) else null,
            .Format4 => if (s := _.asFormat4()) s.mapCodepoint(codepoint) else null,
            .Format6 => if (s := _.asFormat6()) s.mapCodepoint(codepoint) else null,
            .Format8 => if (s := _.asFormat8()) s.mapCodepoint(codepoint) else null,
            .Format10 => if (s := _.asFormat10()) s.mapCodepoint(codepoint) else null,
            .Format12 => if (s := _.asFormat12()) s.mapCodepoint(codepoint) else null,
            .Format13 => if (s := _.asFormat13()) s.mapCodepoint(codepoint) else null,
            .Format14 => null,
        };
    }

    /// Return an iterator over all `(codepoint, glyphId)` pairs using default limits.
    pub fn iter(): CmapSubtableIter {
        return _.iterWithLimits(CmapIterLimits.defaultLimits());
    }

    /// Return an iterator over `(codepoint, glyphId)` pairs bounded by `limits`.
    pub fn iterWithLimits(limits: CmapIterLimits): CmapSubtableIter {
        let res = CmapSubtableIter {
            activeFmt: 0,
            iter0: Cmap0Iter { glyphIds: "", pos: 0 },
            iter4: Cmap4Iter {
                cmap: Cmap4 {
                    data: FontData.EMPTY,
                    segCount: 0,
                    endCodeOffset: 0,
                    startCodeOffset: 0,
                    idDeltaOffset: 0,
                    idRangeOffsetOffset: 0,
                    glyphIdArrayOffset: 0,
                    glyphIdArrayLen: 0,
                },
                segIndex: 0,
                curCode: 0,
                curEnd: 0,
                done: true,
            },
            iter6: Cmap6Iter {
                cmap: Cmap6 { data: FontData.EMPTY, firstCodeVal: 0, entryCountVal: 0 },
                index: 0,
            },
            iter10: Cmap10Iter {
                cmap: Cmap10 { data: FontData.EMPTY, startChar: 0, charCount: 0 },
                index: 0,
            },
            iter12: Cmap12Iter {
                cmap: Cmap12 { data: FontData.EMPTY, groupCount: 0 },
                limits: limits,
                groupIndex: 0,
                curCode: 0,
                curEnd: 0,
                curGlyph: 0,
                done: true,
            },
            iter13: Cmap13Iter {
                cmap: Cmap13 { data: FontData.EMPTY, groupCount: 0 },
                limits: limits,
                groupIndex: 0,
                curCode: 0,
                curEnd: 0,
                curGlyph: 0,
                done: true,
            },
        };
        if (s0 := _.asFormat0()) {
            res.activeFmt = 1;
            res.iter0 = s0.iter();
        } else if (s4 := _.asFormat4()) {
            res.activeFmt = 4;
            res.iter4 = s4.iter();
        } else if (s6 := _.asFormat6()) {
            res.activeFmt = 6;
            res.iter6 = s6.iter();
        } else if (s10 := _.asFormat10()) {
            res.activeFmt = 10;
            res.iter10 = s10.iter();
        } else if (s12 := _.asFormat12()) {
            res.activeFmt = 12;
            res.iter12 = s12.iterWithLimits(limits);
        } else if (s13 := _.asFormat13()) {
            res.activeFmt = 13;
            res.iter13 = s13.iterWithLimits(limits);
        }
        return res;
    }
}

/// Unified iterator over `(codepoint, glyphId)` pairs from a `CmapSubtable`.
pub struct CmapSubtableIter {
    /// 0 = empty/unsupported, 1 = fmt0, 4 = fmt4, 6 = fmt6, 10 = fmt10, 12 = fmt12, 13 = fmt13.
    pub activeFmt: u8;
    pub iter0: Cmap0Iter;
    pub iter4: Cmap4Iter;
    pub iter6: Cmap6Iter;
    pub iter10: Cmap10Iter;
    pub iter12: Cmap12Iter;
    pub iter13: Cmap13Iter;

    pub fn next(*_): CmapMapping? {
        if (_.activeFmt == 1) return _.iter0.next();
        if (_.activeFmt == 4) return _.iter4.next();
        if (_.activeFmt == 6) return _.iter6.next();
        if (_.activeFmt == 10) return _.iter10.next();
        if (_.activeFmt == 12) return _.iter12.next();
        if (_.activeFmt == 13) return _.iter13.next();
        return null;
    }
}

// ============================================================================
// `EncodingRecord` & `Cmap` — Top-Level Character to Glyph Index Mapping Table
// ============================================================================

/// An 8-byte encoding record in the `cmap` table header.
pub struct EncodingRecord {
    pub platformId: u16;
    pub encodingId: u16;
    pub subtableOffset: Offset32;

    pub const RAW_BYTE_LEN: usize = 8;

    pub fn isSymbol(): bool {
        return _.platformId == CMAP_PLATFORM_WINDOWS && _.encodingId == WINDOWS_SYMBOL_ENCODING;
    }

    pub fn isMacRoman(): bool {
        return _.platformId == CMAP_PLATFORM_MACINTOSH && _.encodingId == 0;
    }

    pub fn isUnicode(): bool {
        if (_.platformId == CMAP_PLATFORM_UNICODE) return true;
        if (_.platformId == CMAP_PLATFORM_WINDOWS) {
            return _.encodingId == WINDOWS_UNICODE_BMP_ENCODING || _.encodingId == WINDOWS_UNICODE_FULL_ENCODING;
        }
        return false;
    }

    pub fn isVariationSequences(): bool {
        return _.platformId == CMAP_PLATFORM_UNICODE && _.encodingId == UNICODE_VARIATION_SEQUENCES_ENCODING;
    }

    /// Resolve and parse the referenced `CmapSubtable` from the `cmap` table's `FontData`.
    pub fn subtable(tableData: FontData): CmapSubtable! {
        const sub = try tableData.resolveOffset32(_.subtableOffset);
        return CmapSubtable.read(sub);
    }
}

/// Selected best subtable result returned by `Cmap.bestSubtable()`.
pub struct BestCmapSubtable {
    pub index: u16;
    pub record: EncodingRecord;
    pub subtable: CmapSubtable;
}

/// Selected UVS subtable result returned by `Cmap.uvsSubtable()`.
pub struct UvsCmapSubtable {
    pub index: u16;
    pub subtable: Cmap14;
}

/// The OpenType [`cmap`](https://learn.microsoft.com/en-us/typography/opentype/spec/cmap) table.
pub struct Cmap {
    pub data: FontData;
    pub ver: u16;
    pub tableCount: u16;

    pub const HEADER_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData): Cmap! {
        if (data.len() < Cmap.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        const tblCount = try data.readU16(2);
        const recsBytes = try checkedMulUsize(@as(usize, tblCount), EncodingRecord.RAW_BYTE_LEN);
        const total = try checkedAddUsize(Cmap.HEADER_BYTE_LEN, recsBytes);
        if (data.len() < total) {
            return ReadError.OutOfBounds;
        }
        return Cmap {
            data: data,
            ver: ver,
            tableCount: tblCount,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Table version number (`0`).
    pub fn version(): u16 {
        return _.ver;
    }

    /// Number of `EncodingRecord` entries.
    pub fn numTables(): u16 {
        return _.tableCount;
    }

    /// Read the `EncodingRecord` at `index`.
    pub fn encodingRecord(index: usize): EncodingRecord? {
        if (index >= @as(usize, _.tableCount)) return null;
        const off = Cmap.HEADER_BYTE_LEN + index * EncodingRecord.RAW_BYTE_LEN;
        const pid = _.data.readU16(off) catch return null;
        const eid = _.data.readU16(off + 2) catch return null;
        const subOff = _.data.readOffset32(off + 4) catch return null;
        return EncodingRecord {
            platformId: pid,
            encodingId: eid,
            subtableOffset: subOff,
        };
    }

    /// Resolve the `CmapSubtable` at `index`.
    pub fn subtable(index: u16): CmapSubtable! {
        const rec = _.encodingRecord(@as(usize, index)) orelse return ReadError.OutOfBounds;
        return rec.subtable(_.data);
    }

    fn findSubtable(platformId: u16, encodingId: u16): BestCmapSubtable? {
        let i: usize = 0;
        const n = @as(usize, _.tableCount);
        while (i < n) {
            if (rec := _.encodingRecord(i)) {
                if (rec.platformId == platformId && rec.encodingId == encodingId) {
                    if (sub := (rec.subtable(_.data) catch null)) {
                        const ok = switch (sub.fmt) {
                            .Format0, .Format4, .Format6, .Format10, .Format12, .Format13 => true,
                            .Format2, .Format8, .Format14 => false,
                        };
                        if (ok) {
                            return BestCmapSubtable {
                                index: @as(u16, @intCast(i)),
                                record: rec,
                                subtable: sub,
                            };
                        }
                    }
                }
            }
            i += 1;
        }
        return null;
    }

    /// Select the most comprehensive character-to-glyph subtable following HarfBuzz priority:
    /// Windows Symbol > 32-bit Unicode (Win 10, Uni 6, Uni 4) > 16-bit BMP (Win 1, Uni 3, 2, 1, 0) > MacRoman.
    pub fn bestSubtable(): BestCmapSubtable? {
        if (r := _.findSubtable(CMAP_PLATFORM_WINDOWS, WINDOWS_SYMBOL_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_WINDOWS, WINDOWS_UNICODE_FULL_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_FULL_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_2_0_FULL_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_WINDOWS, WINDOWS_UNICODE_BMP_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_2_0_BMP_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_ISO_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_1_1_ENCODING)) return r;
        if (r := _.findSubtable(CMAP_PLATFORM_UNICODE, UNICODE_1_0_ENCODING)) return r;
        return _.findSubtable(CMAP_PLATFORM_MACINTOSH, 0);
    }

    /// Return the Format 14 Unicode Variation Sequences subtable, if present
    /// (reverse scan matching FreeType / HarfBuzz / read-fonts).
    pub fn uvsSubtable(): UvsCmapSubtable? {
        let i: usize = @as(usize, _.tableCount);
        while (i > 0) {
            i -= 1;
            if (rec := _.encodingRecord(i)) {
                if (rec.isVariationSequences()) {
                    if (sub := (rec.subtable(_.data) catch null)) {
                        if (f14 := sub.asFormat14()) {
                            return UvsCmapSubtable {
                                index: @as(u16, @intCast(i)),
                                subtable: f14,
                            };
                        }
                    }
                }
            }
        }
        return null;
    }

    /// Map a Unicode `codepoint` to a nominal `GlyphId` using the best available subtable,
    /// falling back to scanning all subtables if `bestSubtable()` yields no match.
    pub fn mapCodepoint(codepoint: u32): GlyphId? {
        if (best := _.bestSubtable()) {
            if (gid := best.subtable.mapCodepoint(codepoint)) {
                return gid;
            }
        }
        let i: usize = 0;
        const n = @as(usize, _.tableCount);
        while (i < n) {
            if (rec := _.encodingRecord(i)) {
                if (sub := (rec.subtable(_.data) catch null)) {
                    if (gid := sub.mapCodepoint(codepoint)) {
                        return gid;
                    }
                }
            }
            i += 1;
        }
        return null;
    }

    /// Map a `(codepoint, selector)` Unicode Variation Sequence using the Format 14 subtable.
    pub fn mapVariant(codepoint: u32, selector: u32): MapVariant? {
        const uvs = _.uvsSubtable() orelse return null;
        return uvs.subtable.mapVariant(codepoint, selector);
    }

    pub fn iterRecords(): EncodingRecordIter {
        return EncodingRecordIter { cmap: _, index: 0 };
    }
}

/// Iterator over all `EncodingRecord` entries in a `Cmap` table.
pub struct EncodingRecordIter {
    pub cmap: Cmap;
    pub index: usize;

    pub fn next(*_): EncodingRecord? {
        const rec = _.cmap.encodingRecord(_.index) orelse return null;
        _.index += 1;
        return rec;
    }
}

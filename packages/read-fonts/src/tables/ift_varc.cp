// Incremental Font Transfer (`IFT ` / `IFTX`) and Variable Composites (`VARC`) tables.
//
// Ported from `read_fonts::tables::{ift, varc}` (crates.io/read-fonts@0.47.0).
// Covers IFT Format 1 & Format 2 patch maps, GlyphMap, FeatureMap, MappingEntries,
// EntryData, IdDelta, PatchFormat, PatchUrlTemplate, and VARC variable composite
// glyphs, VarcFlags, AxisIndicesList, ConditionList, MultiItemVariationStore,
// MultiItemVariationData, SparseVariationRegionList, and PackedDeltasVarc.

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
// IFT — Incremental Font Transfer (`IFT ` / `IFTX`)
// ============================================================================

/// 128-bit compatibility identifier stored in IFT patch maps and patch files.
pub struct CompatibilityId {
    pub bytes: [16]u8;

    pub const RAW_BYTE_LEN: usize = 16;

    pub static fn read(data: FontData, offset: usize): CompatibilityId! {
        const slice = try data.readBytes(offset, 16);
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = slice[i];
            i += 1;
        }
        return CompatibilityId { bytes: out };
    }

    pub fn eql(other: CompatibilityId): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }

    pub fn isZero(): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] != 0) return false;
            i += 1;
        }
        return true;
    }
}

/// IFT patch encoding format discriminant (RFC / W3C IFT specification).
pub enum PatchFormat {
    /// Table-keyed binary patch (`format = 1` or `2`).
    TableKeyedFull,
    TableKeyedPartial,
    /// Glyph-keyed binary patch (`format = 3`).
    GlyphKeyed,
    /// Reserved / unknown format byte.
    Unknown,
}

pub fn patchFormatFromU8(raw: u8): PatchFormat {
    return switch (raw) {
        1 => PatchFormat.TableKeyedFull,
        2 => PatchFormat.TableKeyedPartial,
        3 => PatchFormat.GlyphKeyed,
        else => PatchFormat.Unknown,
    };
}

pub fn patchFormatToU8(fmt: PatchFormat): u8 {
    return switch (fmt) {
        PatchFormat.TableKeyedFull => 1,
        PatchFormat.TableKeyedPartial => 2,
        PatchFormat.GlyphKeyed => 3,
        PatchFormat.Unknown => 0,
    };
}

/// Bitflags controlling which optional fields are present in an IFT Format 2 `EntryData`.
pub struct EntryFormatFlags {
    pub bits: u8;

    pub const FEATURES_AND_DESIGN_SPACE: u8 = 0x01;
    pub const COPY_INDICES: u8 = 0x02;
    pub const ENTRY_ID_DELTA: u8 = 0x04;
    pub const PATCH_FORMAT: u8 = 0x08;
    pub const CODEPOINTS_BIT_1: u8 = 0x10;
    pub const CODEPOINTS_BIT_2: u8 = 0x20;
    pub const IGNORED: u8 = 0x40;

    pub static fn fromBits(bits: u8): EntryFormatFlags {
        return EntryFormatFlags { bits: bits };
    }

    pub fn hasFeaturesAndDesignSpace(): bool {
        return (_.bits & EntryFormatFlags.FEATURES_AND_DESIGN_SPACE) != 0;
    }

    pub fn hasCopyIndices(): bool {
        return (_.bits & EntryFormatFlags.COPY_INDICES) != 0;
    }

    pub fn hasEntryIdDelta(): bool {
        return (_.bits & EntryFormatFlags.ENTRY_ID_DELTA) != 0;
    }

    pub fn hasPatchFormat(): bool {
        return (_.bits & EntryFormatFlags.PATCH_FORMAT) != 0;
    }

    pub fn isIgnored(): bool {
        return (_.bits & EntryFormatFlags.IGNORED) != 0;
    }

    /// Codepoint bias mode encoded in bits 4..5 (`0..=3`).
    pub fn codepointBiasMode(): u8 {
        return (_.bits >> 4) & 0x03;
    }
}

/// Signed delta applied to the running entry ID in IFT Format 2 `MappingEntries`.
pub struct IdDelta {
    pub delta: i32;
    pub isNegative: bool;

    pub static fn fromSigned(delta: i32): IdDelta {
        return IdDelta {
            delta: delta,
            isNegative: delta < 0,
        };
    }

    /// Decode an IFT `Int24` delta value (`bit 0 = sign`, bits 1..23 = magnitude or signed 24-bit).
    pub static fn readInt24(cur: *Cursor): IdDelta! {
        const raw = try cur.readInt24();
        return IdDelta.fromSigned(raw.toI32());
    }

    /// Apply this delta to `baseId`, returning `ReadError.Overflow` if the result is negative.
    pub fn apply(baseId: u32): u32! {
        const next = @as(i64, @intCast(baseId)) + @as(i64, _.delta);
        if (next < 0 || next > 0xFFFFFFFF) {
            return ReadError.Overflow;
        }
        return @as(u32, @intCast(next));
    }
}

/// Design-space axis range `[start, end]` for an IFT entry (12 bytes).
pub struct DesignSpaceSegment {
    pub axisTag: Tag;
    pub start: Fixed;
    pub end: Fixed;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn read(cur: *Cursor): DesignSpaceSegment! {
        const tag = try cur.readTag();
        const start = try cur.readFixed();
        const end = try cur.readFixed();
        if (start.toBits() > end.toBits()) {
            return ReadError.MalformedData;
        }
        return DesignSpaceSegment {
            axisTag: tag,
            start: start,
            end: end,
        };
    }

    pub fn contains(coord: Fixed): bool {
        const bits = coord.toBits();
        return bits >= _.start.toBits() && bits <= _.end.toBits();
    }
}

/// RFC 6570-style URI template stored in IFT patch maps for constructing patch URLs.
pub struct PatchUrlTemplate {
    pub bytes: []const u8;

    pub static fn new(bytes: []const u8): PatchUrlTemplate {
        return PatchUrlTemplate { bytes: bytes };
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Returns `true` if the template contains a `{id}` or `{id64}` expansion variable.
    pub fn hasIdPlaceholder(): bool {
        if (_.bytes.len < 4) return false;
        let i: usize = 0;
        while (i + 3 < _.bytes.len) {
            if (_.bytes[i] == '{' && _.bytes[i + 1] == 'i' && _.bytes[i + 2] == 'd') {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Count `{...}` expansion expressions present in the URI template.
    pub fn placeholderCount(): usize {
        let count: usize = 0;
        let inBrace = false;
        let i: usize = 0;
        while (i < _.bytes.len) {
            if (_.bytes[i] == '{') {
                inBrace = true;
            } else if (_.bytes[i] == '}' && inBrace) {
                count += 1;
                inBrace = false;
            }
            i += 1;
        }
        return count;
    }
}

/// `GlyphMap` subtable used by IFT `PatchMapFormat1`.
///
/// Maps glyph IDs `[firstMappedGlyph..numGlyphs)` to 1-byte or 2-byte entry indices.
pub struct GlyphMap {
    pub data: FontData;
    pub firstMappedGlyph: GlyphId16;
    pub entryIndexWidth: usize;
    pub glyphCount: usize;

    pub static fn read(data: FontData, numGlyphs: usize, maxEntryIndex: u16): GlyphMap! {
        const firstMapped = try data.readGlyphId16(0);
        const width: usize = if (maxEntryIndex < 256) 1 else 2;
        const firstIdx = firstMapped.toUsize();
        const mappedCount = if (numGlyphs > firstIdx) numGlyphs - firstIdx else 0;
        const required = 2 + mappedCount * width;
        if (required > data.len()) {
            return ReadError.OutOfBounds;
        }
        return GlyphMap {
            data: data,
            firstMappedGlyph: firstMapped,
            entryIndexWidth: width,
            glyphCount: mappedCount,
        };
    }

    pub fn len(): usize {
        return _.glyphCount;
    }

    /// Look up the entry index for `glyphId`, returning `null` if unmapped (0 or out of range).
    pub fn entryIndex(glyphId: GlyphId16): u16? {
        const g = glyphId.toUsize();
        const first = _.firstMappedGlyph.toUsize();
        if (g < first) return null;
        const idx = g - first;
        if (idx >= _.glyphCount) return null;
        const off = 2 + idx * _.entryIndexWidth;
        const val: u16 = if (_.entryIndexWidth == 1)
            @as(u16, _.data.readU8(off) catch return null)
        else
            (_.data.readU16(off) catch return null);
        if (val == 0) return null;
        return val;
    }
}

/// A feature record inside IFT `FeatureMap`.
pub struct IftFeatureRecord {
    pub featureTag: Tag;
    pub firstNewEntryIndex: u16;
    pub entryMapCount: u16;

    pub static fn read(data: FontData, offset: usize, indexWidth: usize): IftFeatureRecord! {
        const tag = try data.readTag(offset);
        let firstNew: u16 = 0;
        let mapCount: u16 = 0;
        if (indexWidth == 1) {
            firstNew = @as(u16, try data.readU8(offset + 4));
            mapCount = @as(u16, try data.readU8(offset + 5));
        } else {
            firstNew = try data.readU16(offset + 4);
            mapCount = try data.readU16(offset + 6);
        }
        return IftFeatureRecord {
            featureTag: tag,
            firstNewEntryIndex: firstNew,
            entryMapCount: mapCount,
        };
    }
}

/// An entry index range `[firstEntryIndex..=lastEntryIndex]` in IFT `FeatureMap`.
pub struct EntryMapRecord {
    pub firstEntryIndex: u16;
    pub lastEntryIndex: u16;

    pub static fn read(data: FontData, offset: usize, indexWidth: usize): EntryMapRecord! {
        if (indexWidth == 1) {
            return EntryMapRecord {
                firstEntryIndex: @as(u16, try data.readU8(offset)),
                lastEntryIndex: @as(u16, try data.readU8(offset + 1)),
            };
        }
        return EntryMapRecord {
            firstEntryIndex: try data.readU16(offset),
            lastEntryIndex: try data.readU16(offset + 2),
        };
    }

    pub fn contains(entryIndex: u16): bool {
        return entryIndex >= _.firstEntryIndex && entryIndex <= _.lastEntryIndex;
    }
}

/// `FeatureMap` subtable used by IFT `PatchMapFormat1`.
pub struct FeatureMap {
    pub data: FontData;
    pub featureCount: u16;
    pub entryIndexWidth: usize;
    pub entryMapRecordsOffset: usize;

    pub static fn read(data: FontData, maxEntryIndex: u16): FeatureMap! {
        const featureCount = try data.readU16(0);
        const width: usize = if (maxEntryIndex < 256) 1 else 2;
        const recSize = 4 + width * 2;
        const mapOff = 2 + @as(usize, featureCount) * recSize;
        if (mapOff > data.len()) {
            return ReadError.OutOfBounds;
        }
        return FeatureMap {
            data: data,
            featureCount: featureCount,
            entryIndexWidth: width,
            entryMapRecordsOffset: mapOff,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.featureCount);
    }

    pub fn featureRecord(index: usize): IftFeatureRecord? {
        if (index >= _.len()) return null;
        const recSize = 4 + _.entryIndexWidth * 2;
        return IftFeatureRecord.read(_.data, 2 + index * recSize, _.entryIndexWidth) catch return null;
    }

    /// Binary search for `featureTag` in the sorted `featureRecords` array.
    pub fn findFeature(featureTag: Tag): IftFeatureRecord? {
        let lo: usize = 0;
        let hi: usize = _.len();
        const target = featureTag.toU32();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.featureRecord(mid) orelse return null;
            const cur = rec.featureTag.toU32();
            if (cur == target) return rec;
            if (cur < target) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    /// Read the `recordIndex`-th `EntryMapRecord` from the trailing entry map records array.
    pub fn entryMapRecord(recordIndex: usize): EntryMapRecord? {
        const stride = _.entryIndexWidth * 2;
        const off = _.entryMapRecordsOffset + recordIndex * stride;
        return EntryMapRecord.read(_.data, off, _.entryIndexWidth) catch return null;
    }
}

/// IFT Format 1 Patch Map table (direct glyph-to-entry-index mapping).
pub struct PatchMapFormat1 {
    pub data: FontData;
    pub format: u8;
    pub compatibilityId: CompatibilityId;
    pub maxEntryIndex: u16;
    pub maxGlyphMapEntryIndex: u16;
    pub glyphCount: Uint24;
    pub glyphMapOffset: Offset32;
    pub featureMapOffset: Offset32;
    pub appliedEntriesBitMapOffset: usize;
    pub appliedEntriesBitMapLen: usize;
    pub urlTemplateOffset: usize;
    pub urlTemplateLength: u16;
    pub patchFormat: PatchFormat;
    pub rawPatchFormat: u8;

    pub const FORMAT: u8 = 1;

    pub static fn read(data: FontData): PatchMapFormat1! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PatchMapFormat1.FORMAT) return ReadError.InvalidFormat;
        try cur.advance(3); // reserved
        const compatId = try CompatibilityId.read(data, cur.position());
        try cur.advance(CompatibilityId.RAW_BYTE_LEN);
        const maxEntry = try cur.readU16();
        const maxGlyphMapEntry = try cur.readU16();
        const glyphCount = try cur.readUint24();
        const glyphMapOff = try cur.readOffset32();
        const featureMapOff = try cur.readOffset32();

        const bitMapLen = (@as(usize, maxEntry) / 8) + 1;
        const bitMapOff = cur.position();
        try cur.advance(bitMapLen);

        const urlLen = try cur.readU16();
        const urlOff = cur.position();
        try cur.advance(@as(usize, urlLen));
        const rawPatchFmt = try cur.readU8();

        return PatchMapFormat1 {
            data: data,
            format: fmt,
            compatibilityId: compatId,
            maxEntryIndex: maxEntry,
            maxGlyphMapEntryIndex: maxGlyphMapEntry,
            glyphCount: glyphCount,
            glyphMapOffset: glyphMapOff,
            featureMapOffset: featureMapOff,
            appliedEntriesBitMapOffset: bitMapOff,
            appliedEntriesBitMapLen: bitMapLen,
            urlTemplateOffset: urlOff,
            urlTemplateLength: urlLen,
            patchFormat: patchFormatFromU8(rawPatchFmt),
            rawPatchFormat: rawPatchFmt,
        };
    }

    pub fn urlTemplate(): PatchUrlTemplate! {
        const bytes = try _.data.readBytes(_.urlTemplateOffset, @as(usize, _.urlTemplateLength));
        return PatchUrlTemplate.new(bytes);
    }

    pub fn glyphMap(): GlyphMap! {
        const sub = try _.data.resolveOffset32(_.glyphMapOffset);
        return GlyphMap.read(sub, _.glyphCount.toUsize(), _.maxEntryIndex);
    }

    pub fn featureMap(): FeatureMap?! {
        if (_.featureMapOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.featureMapOffset);
        return try FeatureMap.read(sub, _.maxEntryIndex);
    }

    /// Returns `true` if `entryIndex` has already been applied (bit set in `appliedEntriesBitMap`).
    pub fn isEntryApplied(entryIndex: u16): bool {
        const byteIdx = @as(usize, entryIndex) / 8;
        if (byteIdx >= _.appliedEntriesBitMapLen) return false;
        const bitIdx: u3 = @as(u3, @truncate(entryIndex & 7));
        const b = _.data.readU8(_.appliedEntriesBitMapOffset + byteIdx) catch return false;
        return ((b >> bitIdx) & 1) != 0;
    }
}

/// Decoded single entry from IFT Format 2 `MappingEntries`.
pub struct EntryData {
    pub formatFlags: EntryFormatFlags;
    pub entryId: u32;
    pub hasIdDelta: bool;
    pub idDelta: IdDelta;
    pub patchFormat: PatchFormat;
    pub rawPatchFormat: u8;
    pub featureTagCount: usize;
    pub featureTagsOffset: usize;
    pub designSpaceCount: usize;
    pub designSpaceOffset: usize;
    pub copyIndexCount: usize;
    pub copyIndicesOffset: usize;
    pub codepointBias: u32;
    pub codepointDataOffset: usize;
    pub codepointDataLen: usize;
    pub data: FontData;

    /// Parse one sequential `EntryData` starting at `cur`, updating `cur` to the next entry.
    pub static fn readNext(
        cur: *Cursor,
        prevEntryId: u32,
        defaultPatchFormat: u8,
        entryCount: u32,
    ): EntryData! {
        const startPos = cur.position();
        const flagsRaw = try cur.readU8();
        const flags = EntryFormatFlags.fromBits(flagsRaw);

        let featCount: usize = 0;
        let featOff: usize = 0;
        let dsCount: usize = 0;
        let dsOff: usize = 0;
        if (flags.hasFeaturesAndDesignSpace()) {
            const fc = try cur.readU8();
            featCount = @as(usize, fc);
            featOff = cur.position();
            try cur.advance(featCount * 4);
            const dsc = try cur.readU16();
            dsCount = @as(usize, dsc);
            dsOff = cur.position();
            try cur.advance(dsCount * DesignSpaceSegment.RAW_BYTE_LEN);
        }

        let copyCount: usize = 0;
        let copyOff: usize = 0;
        if (flags.hasCopyIndices()) {
            const cc = try cur.readU8();
            copyCount = @as(usize, cc);
            copyOff = cur.position();
            const idxSize: usize = if (entryCount <= 65535) 2 else 3;
            try cur.advance(copyCount * idxSize);
        }

        let hasDelta = false;
        let delta = IdDelta.fromSigned(1);
        let entryId = prevEntryId + 1;
        if (flags.hasEntryIdDelta()) {
            hasDelta = true;
            delta = try IdDelta.readInt24(cur);
            entryId = try delta.apply(prevEntryId);
        }

        let rawFmt = defaultPatchFormat;
        if (flags.hasPatchFormat()) {
            rawFmt = try cur.readU8();
        }

        let bias: u32 = 0;
        const biasMode = flags.codepointBiasMode();
        if (biasMode == 1) {
            bias = @as(u32, try cur.readU16());
        } else if (biasMode == 2) {
            bias = (try cur.readUint24()).toU32();
        } else if (biasMode == 3) {
            bias = try cur.readU32();
        }

        const cpStart = cur.position();
        let cpLen: usize = 0;
        if (biasMode != 0) {
            // Sparse bitset header: first byte encodes tree height (low 2 bits) and branching factor.
            if (!cur.isEmpty()) {
                const headerByte = try cur.readU8();
                * = headerByte;
                cpLen = cur.position() - cpStart;
            }
        }

        const totalLen = cur.position() - startPos;
        const entrySlice = try cur.data.readSubData(startPos, totalLen);

        return EntryData {
            formatFlags: flags,
            entryId: entryId,
            hasIdDelta: hasDelta,
            idDelta: delta,
            patchFormat: patchFormatFromU8(rawFmt),
            rawPatchFormat: rawFmt,
            featureTagCount: featCount,
            featureTagsOffset: featOff,
            designSpaceCount: dsCount,
            designSpaceOffset: dsOff,
            copyIndexCount: copyCount,
            copyIndicesOffset: copyOff,
            codepointBias: bias,
            codepointDataOffset: cpStart,
            codepointDataLen: cpLen,
            data: entrySlice,
        };
    }

    pub fn isIgnored(): bool {
        return _.formatFlags.isIgnored();
    }

    pub fn featureTagAt(tableData: FontData, index: usize): Tag? {
        if (index >= _.featureTagCount) return null;
        return tableData.readTag(_.featureTagsOffset + index * 4) catch return null;
    }

    pub fn designSpaceSegmentAt(tableData: FontData, index: usize): DesignSpaceSegment? {
        if (index >= _.designSpaceCount) return null;
        let cur = tableData.cursorAt(_.designSpaceOffset + index * DesignSpaceSegment.RAW_BYTE_LEN) catch return null;
        return DesignSpaceSegment.read(&cur) catch return null;
    }
}

/// Sequential container of `EntryData` records referenced by `PatchMapFormat2`.
pub struct MappingEntries {
    pub data: FontData;
    pub entryCount: u32;
    pub defaultPatchFormat: u8;

    pub static fn new(data: FontData, entryCount: u32, defaultPatchFormat: u8): MappingEntries {
        return MappingEntries {
            data: data,
            entryCount: entryCount,
            defaultPatchFormat: defaultPatchFormat,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.entryCount);
    }

    pub fn isEmpty(): bool {
        return _.entryCount == 0;
    }

    /// Decode the `index`-th `EntryData` sequentially from the start of the stream.
    pub fn entryAt(index: usize): EntryData! {
        if (index >= _.len()) return ReadError.OutOfBounds;
        let cur = _.data.cursor();
        let prevId: u32 = 0;
        let i: usize = 0;
        while (i <= index) {
            const entry = try EntryData.readNext(&cur, prevId, _.defaultPatchFormat, _.entryCount);
            prevId = entry.entryId;
            if (i == index) return entry;
            i += 1;
        }
        return ReadError.OutOfBounds;
    }
}

/// IFT Format 2 Patch Map table (compact delta-encoded mapping entries with codepoints/features/design space).
pub struct PatchMapFormat2 {
    pub data: FontData;
    pub format: u8;
    pub fieldFlags: u8;
    pub compatibilityId: CompatibilityId;
    pub defaultPatchFormat: PatchFormat;
    pub rawDefaultPatchFormat: u8;
    pub entryCount: Uint24;
    pub entriesOffset: Offset32;
    pub entryIdStringDataOffset: Offset32;
    pub urlTemplateLength: u16;
    pub urlTemplateOffset: usize;

    pub const FORMAT: u8 = 2;

    pub static fn read(data: FontData): PatchMapFormat2! {
        let cur = data.cursor();
        const fmt = try cur.readU8();
        if (fmt != PatchMapFormat2.FORMAT) return ReadError.InvalidFormat;
        try cur.advance(3); // reserved
        const fieldFlags = try cur.readU8();
        const compatId = try CompatibilityId.read(data, cur.position());
        try cur.advance(CompatibilityId.RAW_BYTE_LEN);
        const rawDefaultFmt = try cur.readU8();
        const entryCount = try cur.readUint24();
        const entriesOff = try cur.readOffset32();
        const idStrOff = try cur.readOffset32();
        const urlLen = try cur.readU16();
        const urlOff = cur.position();
        try cur.advance(@as(usize, urlLen));

        return PatchMapFormat2 {
            data: data,
            format: fmt,
            fieldFlags: fieldFlags,
            compatibilityId: compatId,
            defaultPatchFormat: patchFormatFromU8(rawDefaultFmt),
            rawDefaultPatchFormat: rawDefaultFmt,
            entryCount: entryCount,
            entriesOffset: entriesOff,
            entryIdStringDataOffset: idStrOff,
            urlTemplateLength: urlLen,
            urlTemplateOffset: urlOff,
        };
    }

    pub fn urlTemplate(): PatchUrlTemplate! {
        const bytes = try _.data.readBytes(_.urlTemplateOffset, @as(usize, _.urlTemplateLength));
        return PatchUrlTemplate.new(bytes);
    }

    pub fn entries(): MappingEntries! {
        const sub = try _.data.resolveOffset32(_.entriesOffset);
        return MappingEntries.new(sub, _.entryCount.toU32(), _.rawDefaultPatchFormat);
    }

    pub fn entryIdStringData(): FontData?! {
        if (_.entryIdStringDataOffset.isNull()) return null;
        return try _.data.resolveOffset32(_.entryIdStringDataOffset);
    }
}

/// Discriminant for IFT table formats (Format 1 or Format 2).
pub enum IftFormat {
    Format1,
    Format2,
}

/// Top-level `IFT ` / `IFTX` Incremental Font Transfer table handle.
pub struct Ift {
    pub data: FontData;
    pub format: IftFormat;
    pub rawFormat: u8;

    pub const TAG: Tag = Tag.new(['I', 'F', 'T', ' ']);
    pub const TAG_EXTENDED: Tag = Tag.new(['I', 'F', 'T', 'X']);

    pub static fn read(data: FontData): Ift! {
        const rawFmt = try data.readU8(0);
        const fmt = switch (rawFmt) {
            1 => IftFormat.Format1,
            2 => IftFormat.Format2,
            else => return ReadError.InvalidFormat,
        };
        return Ift {
            data: data,
            format: fmt,
            rawFormat: rawFmt,
        };
    }

    pub fn asFormat1(): PatchMapFormat1! {
        return PatchMapFormat1.read(_.data);
    }

    pub fn asFormat2(): PatchMapFormat2! {
        return PatchMapFormat2.read(_.data);
    }

    pub fn compatibilityId(): CompatibilityId! {
        return switch (_.format) {
            IftFormat.Format1 => (try _.asFormat1()).compatibilityId,
            IftFormat.Format2 => (try _.asFormat2()).compatibilityId,
        };
    }

    pub fn urlTemplate(): PatchUrlTemplate! {
        return switch (_.format) {
            IftFormat.Format1 => (try _.asFormat1()).urlTemplate(),
            IftFormat.Format2 => (try _.asFormat2()).urlTemplate(),
        };
    }
}

// ============================================================================
// VARC — Variable Composites / Components Table
// ============================================================================

/// Read a VARC variable-length unsigned 32-bit integer (`uint32var`, 1..5 bytes).
pub fn readVarUint32(cur: *Cursor): u32! {
    const b0 = try cur.readU8();
    if (b0 < 0x80) {
        return @as(u32, b0);
    }
    if (b0 < 0xC0) {
        const b1 = try cur.readU8();
        return ((@as(u32, b0 & 0x3F)) << 8) | @as(u32, b1);
    }
    if (b0 < 0xE0) {
        const b1 = try cur.readU8();
        const b2 = try cur.readU8();
        return ((@as(u32, b0 & 0x1F)) << 16) | (@as(u32, b1) << 8) | @as(u32, b2);
    }
    if (b0 < 0xF0) {
        const b1 = try cur.readU8();
        const b2 = try cur.readU8();
        const b3 = try cur.readU8();
        return ((@as(u32, b0 & 0x0F)) << 24) | (@as(u32, b1) << 16) | (@as(u32, b2) << 8) | @as(u32, b3);
    }
    return cur.readU32();
}

/// Bitflags for a `VarcComponent` record (stored as a variable-length `u32`).
pub struct VarcFlags {
    pub bits: u32;

    pub const RESET_UNSPECIFIED_AXES: u32 = 0x00000001;
    pub const HAVE_AXES: u32 = 0x00000002;
    pub const AXIS_VALUES_HAVE_VARIATION: u32 = 0x00000004;
    pub const TRANSFORM_HAS_VARIATION: u32 = 0x00000008;
    pub const HAVE_TRANSLATE_X: u32 = 0x00000010;
    pub const HAVE_TRANSLATE_Y: u32 = 0x00000020;
    pub const HAVE_ROTATION: u32 = 0x00000040;
    pub const HAVE_CONDITION: u32 = 0x00000080;
    pub const HAVE_SCALE_X: u32 = 0x00000100;
    pub const HAVE_SCALE_Y: u32 = 0x00000200;
    pub const HAVE_TCENTER_X: u32 = 0x00000400;
    pub const HAVE_TCENTER_Y: u32 = 0x00000800;
    pub const GID_IS_24BIT: u32 = 0x00001000;
    pub const HAVE_SKEW_X: u32 = 0x00002000;
    pub const HAVE_SKEW_Y: u32 = 0x00004000;
    pub const RESERVED_MASK: u32 = 0xFFFF8000;

    pub static fn fromBits(bits: u32): VarcFlags {
        return VarcFlags { bits: bits };
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn resetUnspecifiedAxes(): bool { return _.contains(VarcFlags.RESET_UNSPECIFIED_AXES); }
    pub fn haveAxes(): bool { return _.contains(VarcFlags.HAVE_AXES); }
    pub fn axisValuesHaveVariation(): bool { return _.contains(VarcFlags.AXIS_VALUES_HAVE_VARIATION); }
    pub fn transformHasVariation(): bool { return _.contains(VarcFlags.TRANSFORM_HAS_VARIATION); }
    pub fn haveTranslateX(): bool { return _.contains(VarcFlags.HAVE_TRANSLATE_X); }
    pub fn haveTranslateY(): bool { return _.contains(VarcFlags.HAVE_TRANSLATE_Y); }
    pub fn haveRotation(): bool { return _.contains(VarcFlags.HAVE_ROTATION); }
    pub fn haveCondition(): bool { return _.contains(VarcFlags.HAVE_CONDITION); }
    pub fn haveScaleX(): bool { return _.contains(VarcFlags.HAVE_SCALE_X); }
    pub fn haveScaleY(): bool { return _.contains(VarcFlags.HAVE_SCALE_Y); }
    pub fn haveTCenterX(): bool { return _.contains(VarcFlags.HAVE_TCENTER_X); }
    pub fn haveTCenterY(): bool { return _.contains(VarcFlags.HAVE_TCENTER_Y); }
    pub fn gidIs24Bit(): bool { return _.contains(VarcFlags.GID_IS_24BIT); }
    pub fn haveSkewX(): bool { return _.contains(VarcFlags.HAVE_SKEW_X); }
    pub fn haveSkewY(): bool { return _.contains(VarcFlags.HAVE_SKEW_Y); }
}

/// Decomposed 2D transform stored in a `VarcComponent`.
pub struct DecomposedTransform {
    pub translateX: f32;
    pub translateY: f32;
    pub rotation: f32;
    pub scaleX: f32;
    pub scaleY: f32;
    pub skewX: f32;
    pub skewY: f32;
    pub centerX: f32;
    pub centerY: f32;

    pub static fn identity(): DecomposedTransform {
        return DecomposedTransform {
            translateX: 0.0,
            translateY: 0.0,
            rotation: 0.0,
            scaleX: 1.0,
            scaleY: 1.0,
            skewX: 0.0,
            skewY: 0.0,
            centerX: 0.0,
            centerY: 0.0,
        };
    }
}

/// Packed delta stream used in VARC (`PackedDeltas`) for axis values and multi-item variation data.
///
/// Mirrors TrueType/gvar packed delta runs: control byte encodes run count (bits 0..5 + 1)
/// and element encoding in bits 6..7 (`0x80` = zero run, `0x40` = 16-bit signed, `0xC0` = 32-bit signed, `0x00` = 8-bit signed).
pub struct PackedDeltasVarc {
    pub data: FontData;

    pub const DELTAS_ARE_ZERO: u8 = 0x80;
    pub const DELTAS_ARE_WORDS: u8 = 0x40;
    pub const DELTAS_ARE_LONGS: u8 = 0xC0;
    pub const DELTA_RUN_COUNT_MASK: u8 = 0x3F;

    pub static fn new(data: FontData): PackedDeltasVarc {
        return PackedDeltasVarc { data: data };
    }

    /// Count total number of deltas encoded in this packed stream.
    pub fn count(): usize! {
        let cur = _.data.cursor();
        let total: usize = 0;
        while (!cur.isEmpty()) {
            const ctrl = try cur.readU8();
            const runLen = @as(usize, ctrl & PackedDeltasVarc.DELTA_RUN_COUNT_MASK) + 1;
            const mode = ctrl & 0xC0;
            if (mode == PackedDeltasVarc.DELTAS_ARE_ZERO) {
                // 0 bytes of payload
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_WORDS) {
                try cur.advance(runLen * 2);
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_LONGS) {
                try cur.advance(runLen * 4);
            } else {
                try cur.advance(runLen);
            }
            total += runLen;
        }
        return total;
    }

    /// Decode the `targetIndex`-th delta as `i32` without heap allocation.
    pub fn get(targetIndex: usize): i32! {
        let cur = _.data.cursor();
        let idx: usize = 0;
        while (!cur.isEmpty()) {
            const ctrl = try cur.readU8();
            const runLen = @as(usize, ctrl & PackedDeltasVarc.DELTA_RUN_COUNT_MASK) + 1;
            const mode = ctrl & 0xC0;
            if (targetIndex < idx + runLen) {
                const offsetInRun = targetIndex - idx;
                if (mode == PackedDeltasVarc.DELTAS_ARE_ZERO) {
                    return 0;
                } else if (mode == PackedDeltasVarc.DELTAS_ARE_WORDS) {
                    try cur.advance(offsetInRun * 2);
                    return @as(i32, try cur.readI16());
                } else if (mode == PackedDeltasVarc.DELTAS_ARE_LONGS) {
                    try cur.advance(offsetInRun * 4);
                    return try cur.readI32();
                } else {
                    try cur.advance(offsetInRun);
                    return @as(i32, try cur.readI8());
                }
            }
            if (mode == PackedDeltasVarc.DELTAS_ARE_ZERO) {
                // nothing to skip
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_WORDS) {
                try cur.advance(runLen * 2);
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_LONGS) {
                try cur.advance(runLen * 4);
            } else {
                try cur.advance(runLen);
            }
            idx += runLen;
        }
        return ReadError.OutOfBounds;
    }

    /// Advance a cursor past exactly `numValues` packed deltas, returning the consumed sub-slice.
    pub static fn consumeValues(cur: *Cursor, numValues: usize): PackedDeltasVarc! {
        const start = cur.position();
        let remaining = numValues;
        while (remaining > 0) {
            const ctrl = try cur.readU8();
            const runLen = @as(usize, ctrl & PackedDeltasVarc.DELTA_RUN_COUNT_MASK) + 1;
            if (runLen > remaining) return ReadError.MalformedData;
            const mode = ctrl & 0xC0;
            if (mode == PackedDeltasVarc.DELTAS_ARE_ZERO) {
                // 0 bytes
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_WORDS) {
                try cur.advance(runLen * 2);
            } else if (mode == PackedDeltasVarc.DELTAS_ARE_LONGS) {
                try cur.advance(runLen * 4);
            } else {
                try cur.advance(runLen);
            }
            remaining -= runLen;
        }
        const sub = try cur.data.readSubData(start, cur.position() - start);
        return PackedDeltasVarc.new(sub);
    }
}

/// Generic OpenType `Index2` (32-bit offset-indexed byte blob array) used by `VARC`.
pub struct VarcIndex2 {
    pub data: FontData;
    pub count: u32;
    pub offSize: u8;
    pub offsetsStart: usize;
    pub dataStart: usize;

    pub static fn read(data: FontData): VarcIndex2! {
        let cur = data.cursor();
        const count = try cur.readU32();
        if (count == 0) {
            return VarcIndex2 {
                data: data,
                count: 0,
                offSize: 0,
                offsetsStart: 4,
                dataStart: 4,
            };
        }
        const offSize = try cur.readU8();
        if (offSize < 1 || offSize > 4) return ReadError.MalformedData;
        const offsetsStart = cur.position();
        const offsetsLen = (@as(usize, count) + 1) * @as(usize, offSize);
        if (offsetsStart + offsetsLen > data.len()) return ReadError.OutOfBounds;
        return VarcIndex2 {
            data: data,
            count: count,
            offSize: offSize,
            offsetsStart: offsetsStart,
            dataStart: offsetsStart + offsetsLen,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    fn readIndexOffset(idx: usize): usize! {
        const pos = _.offsetsStart + idx * @as(usize, _.offSize);
        return switch (_.offSize) {
            1 => @as(usize, try _.data.readU8(pos)),
            2 => @as(usize, try _.data.readU16(pos)),
            3 => (try _.data.readUint24(pos)).toUsize(),
            4 => @as(usize, try _.data.readU32(pos)),
            else => ReadError.MalformedData,
        };
    }

    /// Return the `index`-th item slice (1-based CFF/Index2 offsets adjusted to 0-based).
    pub fn get(index: usize): FontData! {
        if (index >= _.len()) return ReadError.OutOfBounds;
        const start = try _.readIndexOffset(index);
        const end = try _.readIndexOffset(index + 1);
        if (start == 0 || end < start) return ReadError.MalformedData;
        const absStart = _.dataStart + (start - 1);
        const absEnd = _.dataStart + (end - 1);
        return _.data.sliceRangeChecked(absStart, absEnd);
    }
}

/// `AxisIndicesList` (`Index2` of packed axis-index deltas) in `VARC`.
pub struct AxisIndicesList {
    pub index: VarcIndex2;

    pub static fn read(data: FontData): AxisIndicesList! {
        return AxisIndicesList { index: try VarcIndex2.read(data) };
    }

    pub fn len(): usize {
        return _.index.len();
    }

    /// Return the `PackedDeltasVarc` encoding the sorted axis indices at `idx`.
    pub fn get(idx: usize): PackedDeltasVarc! {
        const sub = try _.index.get(idx);
        return PackedDeltasVarc.new(sub);
    }
}

/// `ConditionList` in `VARC` — array of `Offset32` references to OpenType `Condition` tables.
pub struct ConditionList {
    pub data: FontData;
    pub conditionCount: u32;

    pub static fn read(data: FontData): ConditionList! {
        const count = try data.readU32(0);
        const required = 4 + @as(usize, count) * 4;
        if (required > data.len()) return ReadError.OutOfBounds;
        return ConditionList {
            data: data,
            conditionCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.conditionCount);
    }

    pub fn conditionOffset(index: usize): Offset32? {
        if (index >= _.len()) return null;
        return _.data.readOffset32(4 + index * 4) catch return null;
    }

    /// Return the raw `FontData` for the `index`-th condition table.
    pub fn conditionData(index: usize): FontData! {
        const off = _.conditionOffset(index) orelse return ReadError.OutOfBounds;
        return _.data.resolveOffset32(off);
    }

    /// Read the format discriminant (`u16`) of the `index`-th condition table.
    pub fn conditionFormat(index: usize): u16! {
        const sub = try _.conditionData(index);
        return sub.readU16(0);
    }
}

/// Sparse region axis coordinates inside `MultiItemVariationStore` (8 bytes).
pub struct SparseRegionAxisCoordinates {
    pub axisIndex: u16;
    pub startCoord: F2Dot14;
    pub peakCoord: F2Dot14;
    pub endCoord: F2Dot14;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): SparseRegionAxisCoordinates! {
        return SparseRegionAxisCoordinates {
            axisIndex: try data.readU16(offset),
            startCoord: try data.readF2Dot14(offset + 2),
            peakCoord: try data.readF2Dot14(offset + 4),
            endCoord: try data.readF2Dot14(offset + 6),
        };
    }

    /// Compute the scalar contribution in `[0.0, 1.0]` for a normalized axis coordinate.
    pub fn computeScalar(coord: F2Dot14): f32 {
        const start = _.startCoord.toF32();
        const peak = _.peakCoord.toF32();
        const end = _.endCoord.toF32();
        const v = coord.toF32();
        if (peak == 0.0 || v == peak) return 1.0;
        if (v <= start || v >= end) return 0.0;
        if (v < peak) {
            return (v - start) / (peak - start);
        }
        return (end - v) / (end - peak);
    }
}

/// A single `SparseVariationRegion` inside `SparseVariationRegionList`.
pub struct SparseVariationRegion {
    pub data: FontData;
    pub regionAxisCount: u16;

    pub static fn read(data: FontData): SparseVariationRegion! {
        const count = try data.readU16(0);
        const required = 2 + @as(usize, count) * SparseRegionAxisCoordinates.RAW_BYTE_LEN;
        if (required > data.len()) return ReadError.OutOfBounds;
        return SparseVariationRegion {
            data: data,
            regionAxisCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.regionAxisCount);
    }

    pub fn axisCoord(index: usize): SparseRegionAxisCoordinates? {
        if (index >= _.len()) return null;
        return SparseRegionAxisCoordinates.read(_.data, 2 + index * SparseRegionAxisCoordinates.RAW_BYTE_LEN) catch return null;
    }
}

/// `MultiItemVariationData` subtable inside `MultiItemVariationStore`.
pub struct MultiItemVariationData {
    pub data: FontData;
    pub format: u8;
    pub regionIndexCount: u16;
    pub regionIndicesOffset: usize;
    pub deltaSetsOffset: usize;

    pub static fn read(data: FontData): MultiItemVariationData! {
        let cur = data.cursor();
        const format = try cur.readU8();
        if (format != 1) return ReadError.InvalidFormat;
        const regionCount = try cur.readU16();
        const regionOff = cur.position();
        try cur.advance(@as(usize, regionCount) * 2);
        const deltaSetsOff = cur.position();
        return MultiItemVariationData {
            data: data,
            format: format,
            regionIndexCount: regionCount,
            regionIndicesOffset: regionOff,
            deltaSetsOffset: deltaSetsOff,
        };
    }

    pub fn regionIndices(): U16Array! {
        return U16Array.new(_.data, _.regionIndicesOffset, @as(usize, _.regionIndexCount));
    }

    /// Resolve the `VarcIndex2` containing per-item packed delta rows.
    pub fn deltaSets(): VarcIndex2! {
        const sub = try _.data.splitOffChecked(_.deltaSetsOffset);
        return VarcIndex2.read(sub);
    }

    /// Retrieve the `PackedDeltasVarc` for item `innerIndex`.
    pub fn deltaSet(innerIndex: usize): PackedDeltasVarc! {
        const sets = try _.deltaSets();
        const row = try sets.get(innerIndex);
        return PackedDeltasVarc.new(row);
    }
}

/// `MultiItemVariationStore` used by `VARC` for multi-valued component variations.
pub struct MultiItemVariationStore {
    pub data: FontData;
    pub format: u16;
    pub regionListOffset: Offset32;
    pub variationDataCount: u16;

    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): MultiItemVariationStore! {
        let cur = data.cursor();
        const format = try cur.readU16();
        if (format != 1) return ReadError.InvalidFormat;
        const regionListOff = try cur.readOffset32();
        const varDataCount = try cur.readU16();
        const required = MultiItemVariationStore.HEADER_LEN + @as(usize, varDataCount) * 4;
        if (required > data.len()) return ReadError.OutOfBounds;
        return MultiItemVariationStore {
            data: data,
            format: format,
            regionListOffset: regionListOff,
            variationDataCount: varDataCount,
        };
    }

    pub fn variationDataCountUsize(): usize {
        return @as(usize, _.variationDataCount);
    }

    /// Resolve the `index`-th `MultiItemVariationData` subtable (may be null offset).
    pub fn variationData(index: usize): MultiItemVariationData?! {
        if (index >= _.variationDataCountUsize()) return ReadError.OutOfBounds;
        const off = try _.data.readOffset32(MultiItemVariationStore.HEADER_LEN + index * 4);
        if (off.isNull()) return null;
        const sub = try _.data.resolveOffset32(off);
        return try MultiItemVariationData.read(sub);
    }

    /// Number of sparse variation regions in the region list.
    pub fn regionCount(): u16! {
        const rl = try _.data.resolveOffset32(_.regionListOffset);
        return rl.readU16(0);
    }

    /// Resolve the `index`-th `SparseVariationRegion` from the region list.
    pub fn region(index: usize): SparseVariationRegion! {
        const rl = try _.data.resolveOffset32(_.regionListOffset);
        const count = try rl.readU16(0);
        if (index >= @as(usize, count)) return ReadError.OutOfBounds;
        const off = try rl.readOffset32(2 + index * 4);
        const sub = try rl.resolveOffset32(off);
        return SparseVariationRegion.read(sub);
    }
}

/// A single decoded component inside a `VARC` variable composite glyph.
pub struct VarcComponent {
    pub flags: VarcFlags;
    pub glyphId: GlyphId;
    pub conditionIndex: u32?;
    pub axisIndicesIndex: u32?;
    pub axisValues: PackedDeltasVarc?;
    pub axisValuesVarIndex: u32?;
    pub transformVarIndex: u32?;
    pub transform: DecomposedTransform;

    /// Decode one `VarcComponent` sequentially from `cur`.
    pub static fn readNext(cur: *Cursor): VarcComponent! {
        const rawFlags = try readVarUint32(cur);
        const flags = VarcFlags.fromBits(rawFlags);

        const gid: GlyphId = if (flags.gidIs24Bit())
            GlyphId.new((try cur.readUint24()).toU32())
        else
            GlyphId.fromU16(try cur.readU16());

        let condIdx: u32? = null;
        if (flags.haveCondition()) {
            condIdx = try readVarUint32(cur);
        }

        let axisIndicesIdx: u32? = null;
        let axisValuesOpt: PackedDeltasVarc? = null;
        let axisVarIdx: u32? = null;
        if (flags.haveAxes()) {
            axisIndicesIdx = try readVarUint32(cur);
            // Axis values are stored as packed deltas; length is determined when paired with AxisIndicesList.
            const avStart = cur.position();
            if (!cur.isEmpty()) {
                const ctrl = try cur.readU8();
                const runLen = @as(usize, ctrl & PackedDeltasVarc.DELTA_RUN_COUNT_MASK) + 1;
                const mode = ctrl & 0xC0;
                if (mode == PackedDeltasVarc.DELTAS_ARE_WORDS) {
                    try cur.advance(runLen * 2);
                } else if (mode == PackedDeltasVarc.DELTAS_ARE_LONGS) {
                    try cur.advance(runLen * 4);
                } else if (mode == 0) {
                    try cur.advance(runLen);
                }
                const avSub = try cur.data.readSubData(avStart, cur.position() - avStart);
                axisValuesOpt = PackedDeltasVarc.new(avSub);
            }
        }
        if (flags.axisValuesHaveVariation()) {
            axisVarIdx = try readVarUint32(cur);
        }

        let transformVarIdx: u32? = null;
        if (flags.transformHasVariation()) {
            transformVarIdx = try readVarUint32(cur);
        }

        let xform = DecomposedTransform.identity();
        if (flags.haveTranslateX()) {
            xform.translateX = @as(f32, @floatFromInt(try cur.readI16()));
        }
        if (flags.haveTranslateY()) {
            xform.translateY = @as(f32, @floatFromInt(try cur.readI16()));
        }
        if (flags.haveRotation()) {
            xform.rotation = (try cur.readF2Dot14()).toF32() * 180.0;
        }
        if (flags.haveScaleX()) {
            xform.scaleX = @as(f32, @floatFromInt(try cur.readI16())) / 1024.0;
            if (!flags.haveScaleY()) {
                xform.scaleY = xform.scaleX;
            }
        }
        if (flags.haveScaleY()) {
            xform.scaleY = @as(f32, @floatFromInt(try cur.readI16())) / 1024.0;
        }
        if (flags.haveTCenterX()) {
            xform.centerX = @as(f32, @floatFromInt(try cur.readI16()));
        }
        if (flags.haveTCenterY()) {
            xform.centerY = @as(f32, @floatFromInt(try cur.readI16()));
        }
        if (flags.haveSkewX()) {
            xform.skewX = (try cur.readF2Dot14()).toF32() * 180.0;
        }
        if (flags.haveSkewY()) {
            xform.skewY = (try cur.readF2Dot14()).toF32() * 180.0;
        }

        return VarcComponent {
            flags: flags,
            glyphId: gid,
            conditionIndex: condIdx,
            axisIndicesIndex: axisIndicesIdx,
            axisValues: axisValuesOpt,
            axisValuesVarIndex: axisVarIdx,
            transformVarIndex: transformVarIdx,
            transform: xform,
        };
    }
}

/// The `VARC` (Variable Composites / Components) table.
pub struct Varc {
    pub data: FontData;
    pub version: MajorMinor;
    pub coverageOffset: Offset32;
    pub multiVarStoreOffset: Offset32;
    pub conditionListOffset: Offset32;
    pub axisIndicesListOffset: Offset32;
    pub varCompositeGlyphsOffset: Offset32;

    pub const TAG: Tag = Tag.new(['V', 'A', 'R', 'C']);
    pub const HEADER_LEN: usize = 24;

    pub static fn read(data: FontData): Varc! {
        let cur = data.cursor();
        const version = try cur.readMajorMinor();
        if (version.major != 1) return ReadError.InvalidVersion;
        const covOff = try cur.readOffset32();
        const varStoreOff = try cur.readOffset32();
        const condListOff = try cur.readOffset32();
        const axisListOff = try cur.readOffset32();
        const glyphsOff = try cur.readOffset32();
        return Varc {
            data: data,
            version: version,
            coverageOffset: covOff,
            multiVarStoreOffset: varStoreOff,
            conditionListOffset: condListOff,
            axisIndicesListOffset: axisListOff,
            varCompositeGlyphsOffset: glyphsOff,
        };
    }

    pub fn coverageData(): FontData! {
        return _.data.resolveOffset32(_.coverageOffset);
    }

    pub fn multiVarStore(): MultiItemVariationStore?! {
        if (_.multiVarStoreOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.multiVarStoreOffset);
        return try MultiItemVariationStore.read(sub);
    }

    pub fn conditionList(): ConditionList?! {
        if (_.conditionListOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.conditionListOffset);
        return try ConditionList.read(sub);
    }

    pub fn axisIndicesList(): AxisIndicesList?! {
        if (_.axisIndicesListOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.axisIndicesListOffset);
        return try AxisIndicesList.read(sub);
    }

    pub fn varCompositeGlyphs(): VarcIndex2! {
        const sub = try _.data.resolveOffset32(_.varCompositeGlyphsOffset);
        return VarcIndex2.read(sub);
    }

    /// Look up the coverage index of `glyphId` in the VARC Coverage table (Format 1 or 2).
    pub fn coverageIndex(glyphId: GlyphId16): usize?! {
        const cov = try _.coverageData();
        const fmt = try cov.readU16(0);
        const target = glyphId.toU16();
        if (fmt == 1) {
            const count = try cov.readU16(2);
            const arr = try GlyphId16Array.new(cov, 4, @as(usize, count));
            return arr.binarySearch(glyphId);
        } else if (fmt == 2) {
            const rangeCount = try cov.readU16(2);
            let lo: usize = 0;
            let hi: usize = @as(usize, rangeCount);
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const recOff = 4 + mid * 6;
                const startG = try cov.readU16(recOff);
                const endG = try cov.readU16(recOff + 2);
                const startCovIdx = try cov.readU16(recOff + 4);
                if (target < startG) {
                    hi = mid;
                } else if (target > endG) {
                    lo = mid + 1;
                } else {
                    return @as(usize, startCovIdx) + @as(usize, target - startG);
                }
            }
            return null;
        }
        return ReadError.InvalidFormat;
    }

    /// Return the raw variable-composite component stream `FontData` for `glyphId`.
    pub fn glyphData(glyphId: GlyphId16): FontData?! {
        const covIdxOpt = try _.coverageIndex(glyphId);
        const covIdx = covIdxOpt orelse return null;
        const glyphs = try _.varCompositeGlyphs();
        return try glyphs.get(covIdx);
    }
}

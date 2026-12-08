// Source: crates.io/read-fonts@0.47.0 (https://github.com/googlefonts/fontations, MIT OR Apache-2.0)
//
// High-level font source, error model, glyph naming, style metrics, and scaled metrics:
// - `ModelError`, `ModelErrorKind`, `ModelErrorDetail`, `mapReadError` (`model/error.rs`)
// - `FontFormat`, `TableDirectoryEntry`, `FontBlob` (`model/font.rs`)
// - `GlyphNameSource`, `GlyphNameBuf`, `GlyphNameEntry`, `GlyphNamesIter`, `GlyphNames`
// - `ScriptMetrics`, `CaretMetrics`, `StyleMetrics`
// - `ScaledGlyphMetric`, `ScaledMetrics`

const std = @import("std");

import {
    Tag,
    Fixed,
    F2Dot14,
    GlyphId,
    GlyphId16,
    NameId,
    BoundingBoxF32,
    TTC_HEADER_TAG,
    TT_SFNT_VERSION,
    TRUE_SFNT_VERSION,
    CFF_SFNT_VERSION,
    readBeU16,
    readBeU32,
} from "../../../font-types/src/index.cp";

import {
    FontData,
    ReadError,
    TAG_HEAD,
    TAG_MAXP,
    TAG_HHEA,
    TAG_HMTX,
    TAG_VHEA,
    TAG_VMTX,
    TAG_OS2,
    TAG_POST,
    TAG_NAME,
    TAG_CMAP,
    TAG_FVAR,
    TAG_AVAR,
    TAG_HVAR,
    TAG_VVAR,
    TAG_MVAR,
    TAG_LOCA,
    TAG_GLYF,
    TAG_CFF,
    TAG_CFF2,
} from "../font_data.cp";

import {
    Head,
    Maxp,
} from "../tables/head_maxp.cp";

import {
    Hhea,
    Hmtx,
    Vhea,
    Vmtx,
} from "../tables/metrics_tables.cp";

import {
    Name,
    Post,
} from "../tables/name_post.cp";

import {
    Os2,
} from "../tables/os2.cp";

import {
    Cmap,
} from "../tables/cmap.cp";

import {
    Fvar,
    Avar,
} from "../tables/fvar_avar_stat.cp";

import {
    Hvar,
    Vvar,
    Mvar,
    MvarTags,
} from "../tables/gvar_hvar_vvar_mvar.cp";

import {
    Loca,
    Glyf,
} from "../tables/loca_glyf.cp";

import {
    FloatItemDelta,
} from "../tables/variations.cp";

import {
    Cff,
} from "../ps/cff_tables.cp";

import {
    Charset,
} from "../ps/cff_core.cp";

import {
    Size,
    LocationRef,
    FontAttributes,
    Charmap,
    DecorationMetrics,
    Metrics,
    GlyphMetrics,
    LocalizedStrings,
    VariationSpace,
} from "./metrics_charmap.cp";

// ============================================================================
// Internal Numeric & Parsing Helpers
// ============================================================================

fn fixedToF32(v: Fixed): f32 {
    return @as(f32, @floatFromInt(v.bits)) / 65536.0;
}

fn deltaToF32(deltaOpt: FloatItemDelta?): f32 {
    if (d := deltaOpt) {
        return @floatCast(d.toF64());
    }
    return 0.0;
}

fn mvarDelta(mvarOpt: Mvar?, tagVal: Tag, locRef: LocationRef): f32 {
    if (locRef.isDefault()) return 0.0;
    const mvar = mvarOpt orelse return 0.0;
    return deltaToF32(mvar.metricDeltaExact(tagVal, locRef.asSlice()));
}

fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn readU16BeAt(bytes: []const u8, offset: usize): u16? {
    if (offset + 2 > bytes.len) return null;
    const hi: u16 = @as(u16, bytes[offset]);
    const lo: u16 = @as(u16, bytes[offset + 1]);
    return (hi << 8) | lo;
}

fn readU32BeAt(bytes: []const u8, offset: usize): u32? {
    if (offset + 4 > bytes.len) return null;
    const b0: u32 = @as(u32, bytes[offset]);
    const b1: u32 = @as(u32, bytes[offset + 1]);
    const b2: u32 = @as(u32, bytes[offset + 2]);
    const b3: u32 = @as(u32, bytes[offset + 3]);
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

fn parseDecimalU32(slice: []const u8): u32? {
    if (slice.len == 0 || slice.len > 10) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < slice.len) {
        const ch = slice[i];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + @as(u64, ch - '0');
        if (acc > 0xFFFFFFFF) return null;
        i += 1;
    }
    return @intCast(acc);
}

// ============================================================================
// Section 1: High-Level Model Errors (`model/error.rs`)
// ============================================================================

/// High-level error set returned by font model operations.
pub err ModelError {
    /// Required OpenType table is not present in the font.
    TableNotFound,
    /// Attempted to read past the end of the font or table buffer.
    OutOfBounds,
    /// Unrecognized or corrupt container/table binary format.
    InvalidFormat,
    /// Requested collection index is out of range for a TTC/OTC file.
    InvalidCollectionIndex,
    /// Table or subtable offset is invalid or misaligned.
    InvalidOffset,
    /// Table version is unsupported or malformed.
    InvalidVersion,
    /// Magic number or header signature mismatch.
    InvalidMagic,
    /// Glyph ID exceeds `maxp.numGlyphs`.
    InvalidGlyphId,
    /// Variation axis index exceeds `fvar.axisCount`.
    InvalidAxisIndex,
    /// Font format is recognized but not supported by this operation.
    UnsupportedFormat,
    /// Character or string encoding is unsupported.
    UnsupportedEncoding,
    /// A table required for the requested model computation is missing.
    MissingRequiredTable,
    /// Global or glyph metrics data is invalid or inconsistent.
    InvalidMetrics,
    /// Variation store or delta data is malformed.
    InvalidVariationData,
    /// Generic malformed binary structure.
    MalformedData,
    /// Output buffer supplied by caller is too small.
    BufferTooSmall,
    /// Heap allocation failed.
    AllocationFailed,
}

/// Discriminant enum mirroring `ModelError` for structured diagnostics.
pub enum ModelErrorKind {
    TableNotFound,
    OutOfBounds,
    InvalidFormat,
    InvalidCollectionIndex,
    InvalidOffset,
    InvalidVersion,
    InvalidMagic,
    InvalidGlyphId,
    InvalidAxisIndex,
    UnsupportedFormat,
    UnsupportedEncoding,
    MissingRequiredTable,
    InvalidMetrics,
    InvalidVariationData,
    MalformedData,
    BufferTooSmall,
    AllocationFailed,
}

/// Maps a low-level `ReadError` into the high-level `ModelError` set.
pub fn mapReadError(errVal: ReadError): ModelError {
    return switch (errVal) {
        ReadError.OutOfBounds => ModelError.OutOfBounds,
        ReadError.InvalidFormat => ModelError.InvalidFormat,
        ReadError.InvalidOffset => ModelError.InvalidOffset,
        ReadError.NullOffset => ModelError.InvalidOffset,
        ReadError.InvalidSfnt => ModelError.InvalidFormat,
        ReadError.InvalidTtc => ModelError.InvalidFormat,
        ReadError.InvalidCollectionIndex => ModelError.InvalidCollectionIndex,
        ReadError.TableIsMissing => ModelError.TableNotFound,
        ReadError.ValidationError => ModelError.MalformedData,
        ReadError.MalformedData => ModelError.MalformedData,
        ReadError.InvalidVersion => ModelError.InvalidVersion,
        else => ModelError.MalformedData,
    };
}

/// Structured diagnostic payload describing a font model error with table context.
pub struct ModelErrorDetail {
    pub kind: ModelErrorKind;
    pub tableTag: Tag?;
    pub offset: usize;
    pub message: []const u8;

    pub static fn new(kindVal: ModelErrorKind, tagOpt: Tag?, offsetVal: usize, msg: []const u8): ModelErrorDetail {
        return ModelErrorDetail {
            kind: kindVal,
            tableTag: tagOpt,
            offset: offsetVal,
            message: msg,
        };
    }

    pub static fn tableMissing(tagVal: Tag): ModelErrorDetail {
        return ModelErrorDetail {
            kind: ModelErrorKind.TableNotFound,
            tableTag: tagVal,
            offset: 0,
            message: "required OpenType table not found",
        };
    }

    pub static fn outOfBounds(tagOpt: Tag?, offsetVal: usize): ModelErrorDetail {
        return ModelErrorDetail {
            kind: ModelErrorKind.OutOfBounds,
            tableTag: tagOpt,
            offset: offsetVal,
            message: "read exceeded table or font buffer bounds",
        };
    }

    pub static fn invalidCollectionIndex(idx: u32): ModelErrorDetail {
        return ModelErrorDetail {
            kind: ModelErrorKind.InvalidCollectionIndex,
            tableTag: null,
            offset: @as(usize, idx),
            message: "font collection index out of bounds",
        };
    }

    pub fn toModelError(): ModelError {
        return switch (_.kind) {
            .TableNotFound => ModelError.TableNotFound,
            .OutOfBounds => ModelError.OutOfBounds,
            .InvalidFormat => ModelError.InvalidFormat,
            .InvalidCollectionIndex => ModelError.InvalidCollectionIndex,
            .InvalidOffset => ModelError.InvalidOffset,
            .InvalidVersion => ModelError.InvalidVersion,
            .InvalidMagic => ModelError.InvalidMagic,
            .InvalidGlyphId => ModelError.InvalidGlyphId,
            .InvalidAxisIndex => ModelError.InvalidAxisIndex,
            .UnsupportedFormat => ModelError.UnsupportedFormat,
            .UnsupportedEncoding => ModelError.UnsupportedEncoding,
            .MissingRequiredTable => ModelError.MissingRequiredTable,
            .InvalidMetrics => ModelError.InvalidMetrics,
            .InvalidVariationData => ModelError.InvalidVariationData,
            .MalformedData => ModelError.MalformedData,
            .BufferTooSmall => ModelError.BufferTooSmall,
            .AllocationFailed => ModelError.AllocationFailed,
        };
    }

    /// Returns `true` if the caller can reasonably recover by falling back to defaults.
    pub fn isRecoverable(): bool {
        return switch (_.kind) {
            .TableNotFound, .MissingRequiredTable, .UnsupportedEncoding, .InvalidGlyphId => true,
            else => false,
        };
    }

    pub fn summary(): []const u8 {
        if (_.message.len > 0) return _.message;
        return switch (_.kind) {
            .TableNotFound => "table not found",
            .OutOfBounds => "out of bounds",
            .InvalidFormat => "invalid font format",
            .InvalidCollectionIndex => "invalid collection index",
            .InvalidOffset => "invalid offset",
            .InvalidVersion => "invalid version",
            .InvalidMagic => "invalid magic number",
            .InvalidGlyphId => "invalid glyph id",
            .InvalidAxisIndex => "invalid axis index",
            .UnsupportedFormat => "unsupported font format",
            .UnsupportedEncoding => "unsupported encoding",
            .MissingRequiredTable => "missing required table",
            .InvalidMetrics => "invalid metrics",
            .InvalidVariationData => "invalid variation data",
            .MalformedData => "malformed font data",
            .BufferTooSmall => "buffer too small",
            .AllocationFailed => "allocation failed",
        };
    }
}

// ============================================================================
// Section 2: Font Container Format & `FontBlob` (`model/font.rs`)
// ============================================================================

/// High-level container/outline format of a font binary buffer.
pub enum FontFormat {
    /// SFNT container with TrueType (`glyf`/`loca`) outlines (`0x00010000` or `true`).
    TrueType,
    /// SFNT container with CFF version 1 outlines (`OTTO` + `CFF ` table).
    OpenTypeCff,
    /// SFNT container with CFF version 2 variable outlines (`OTTO` + `CFF2` table).
    OpenTypeCff2,
    /// TrueType / OpenType Font Collection (`ttcf`).
    TrueTypeCollection,
    /// PostScript Type 1 font (PFB binary `0x80 0x01` or PFA ASCII `%!PS-AdobeFont` / `%!FontType1`).
    Type1,
    /// Unrecognized or truncated binary data.
    Unknown,
}

/// Detects the top-level `FontFormat` from the leading magic bytes of a font buffer.
pub fn detectFontFormat(bytes: []const u8): FontFormat {
    if (bytes.len < 4) return FontFormat.Unknown;

    // PFB binary Type 1: starts with 0x80, 0x01 (ASCII segment marker)
    if (bytes[0] == 0x80 && bytes[1] == 0x01) {
        return FontFormat.Type1;
    }
    // PFA ASCII Type 1: starts with "%!PS-AdobeFont" or "%!FontType1"
    if (bytes[0] == '%' && bytes[1] == '!') {
        if (bytes.len >= 11) {
            if (bytesEql(bytes[0..11], "%!FontType1")) {
                return FontFormat.Type1;
            }
        }
        if (bytes.len >= 14) {
            if (bytesEql(bytes[0..14], "%!PS-AdobeFont")) {
                return FontFormat.Type1;
            }
        }
    }

    const magicTag = Tag.new([bytes[0], bytes[1], bytes[2], bytes[3]]);
    if (magicTag.eql(TTC_HEADER_TAG)) {
        return FontFormat.TrueTypeCollection;
    }
    if (magicTag.eql(TT_SFNT_VERSION) || magicTag.eql(TRUE_SFNT_VERSION)) {
        return FontFormat.TrueType;
    }
    if (magicTag.eql(CFF_SFNT_VERSION)) {
        // Peek table directory to distinguish CFF2 vs CFF1 when possible.
        if (bytes.len >= 12) {
            if (numTables := readU16BeAt(bytes, 4)) {
                let i: usize = 0;
                const count = @as(usize, numTables);
                while (i < count) {
                    const recOff = 12 + i * 16;
                    if (recOff + 4 > bytes.len) break;
                    const t = Tag.new([bytes[recOff], bytes[recOff + 1], bytes[recOff + 2], bytes[recOff + 3]]);
                    if (t.eql(TAG_CFF2)) {
                        return FontFormat.OpenTypeCff2;
                    }
                    i += 1;
                }
            }
        }
        return FontFormat.OpenTypeCff;
    }
    // Apple `typ1` SFNT wrapper
    if (bytes[0] == 't' && bytes[1] == 'y' && bytes[2] == 'p' && bytes[3] == '1') {
        return FontFormat.Type1;
    }

    return FontFormat.Unknown;
}

/// Returns a human-readable name for a `FontFormat`.
pub fn fontFormatName(fmtVal: FontFormat): []const u8 {
    return switch (fmtVal) {
        .TrueType => "TrueType",
        .OpenTypeCff => "OpenType CFF",
        .OpenTypeCff2 => "OpenType CFF2",
        .TrueTypeCollection => "TrueType Collection",
        .Type1 => "PostScript Type 1",
        .Unknown => "Unknown",
    };
}

/// Returns the conventional file extension (without leading dot) for a `FontFormat`.
pub fn fontFormatExtension(fmtVal: FontFormat): []const u8 {
    return switch (fmtVal) {
        .TrueType => "ttf",
        .OpenTypeCff => "otf",
        .OpenTypeCff2 => "otf",
        .TrueTypeCollection => "ttc",
        .Type1 => "pfb",
        .Unknown => "bin",
    };
}

/// Returns `true` if `fmtVal` is a single-face SFNT container (`ttf` / `otf`).
pub fn isSfntFormat(fmtVal: FontFormat): bool {
    return switch (fmtVal) {
        .TrueType, .OpenTypeCff, .OpenTypeCff2 => true,
        else => false,
    };
}

/// Returns `true` if `fmtVal` is a multi-face font collection (`ttc` / `otc`).
pub fn isCollectionFormat(fmtVal: FontFormat): bool {
    return fmtVal == FontFormat.TrueTypeCollection;
}

/// A 16-byte OpenType table directory record inside an SFNT header.
pub struct TableDirectoryEntry {
    pub tag: Tag;
    pub checksum: u32;
    pub offset: u32;
    pub length: u32;

    pub const RAW_BYTE_LEN: usize = 16;

    pub fn endOffset(): usize {
        return @as(usize, _.offset) + @as(usize, _.length);
    }

    pub fn sliceFrom(bytes: []const u8): ([]const u8)! {
        const start = @as(usize, _.offset);
        const lenVal = @as(usize, _.length);
        if (start > bytes.len || lenVal > bytes.len - start) {
            return ModelError.OutOfBounds;
        }
        return bytes[start..(start + lenVal)];
    }

    pub fn eql(other: TableDirectoryEntry): bool {
        return _.tag.eql(other.tag) &&
            _.checksum == other.checksum &&
            _.offset == other.offset &&
            _.length == other.length;
    }
}

fn detectCollectionFontCount(bytes: []const u8, fmtVal: FontFormat): u32 {
    if (fmtVal == FontFormat.TrueTypeCollection) {
        // TTC header: tag(4), majorVersion(2), minorVersion(2), numFonts(4)
        const count = readU32BeAt(bytes, 8) orelse return 0;
        // Sanity check that the offset table fits in the buffer
        const headerBytes: u64 = 12 + @as(u64, count) * 4;
        if (headerBytes > @as(u64, bytes.len)) {
            return 0;
        }
        return count;
    }
    if (fmtVal == FontFormat.Unknown) return 0;
    return 1;
}

/// Owned or borrowed font binary buffer with container format detection, TTC collection
/// indexing, SFNT table directory lookup, and high-level model factory methods.
pub struct FontBlob {
    pub dataBytes: []const u8;
    pub ownedBuf: ([]u8)?;
    pub allocatorOpt: std.mem.Allocator?;
    pub detectedFormat: FontFormat;
    pub collectionCount: u32;

    /// Wraps a borrowed byte slice without copying or taking ownership.
    pub static fn fromBorrowed(bytes: []const u8): FontBlob {
        const fmtVal = detectFontFormat(bytes);
        const countVal = detectCollectionFontCount(bytes, fmtVal);
        return FontBlob {
            dataBytes: bytes,
            ownedBuf: null,
            allocatorOpt: null,
            detectedFormat: fmtVal,
            collectionCount: countVal,
        };
    }

    /// Takes ownership of an allocated mutable byte buffer (`deinit` will free it).
    pub static fn fromOwned(alloc: std.mem.Allocator, buf: []u8): FontBlob {
        const fmtVal = detectFontFormat(buf);
        const countVal = detectCollectionFontCount(buf, fmtVal);
        return FontBlob {
            dataBytes: buf,
            ownedBuf: buf,
            allocatorOpt: alloc,
            detectedFormat: fmtVal,
            collectionCount: countVal,
        };
    }

    /// Clones a borrowed byte slice into a newly owned `FontBlob`.
    pub static fn cloneFromSlice(alloc: std.mem.Allocator, bytes: []const u8): FontBlob! {
        const copy = alloc.dupe(u8, bytes) catch return ModelError.AllocationFailed;
        return FontBlob.fromOwned(alloc, copy);
    }

    /// Releases the owned buffer if this `FontBlob` owns its memory.
    pub fn deinit(*_) {
        if (buf := _.ownedBuf) {
            if (alloc := _.allocatorOpt) {
                alloc.free(buf);
            }
        }
        _.dataBytes = &.{};
        _.ownedBuf = null;
        _.allocatorOpt = null;
        _.detectedFormat = FontFormat.Unknown;
        _.collectionCount = 0;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.dataBytes;
    }

    /// Wraps the entire buffer as a `FontData`.
    pub fn asFontData(): FontData {
        return FontData.new(_.dataBytes);
    }

    /// Byte length of the underlying buffer.
    pub fn len(): usize {
        return _.dataBytes.len;
    }

    /// Returns `true` if the buffer is empty.
    pub fn isEmpty(): bool {
        return _.dataBytes.len == 0;
    }

    /// Returns `true` if this `FontBlob` owns its heap allocation.
    pub fn isOwned(): bool {
        return _.ownedBuf != null;
    }

    /// Returns the top-level detected `FontFormat`.
    pub fn format(): FontFormat {
        return _.detectedFormat;
    }

    /// Returns `true` if this blob is a TrueType/OpenType font collection (`ttcf`).
    pub fn isCollection(): bool {
        return _.detectedFormat == FontFormat.TrueTypeCollection;
    }

    /// Number of faces contained in this blob (`1` for single fonts, `numFonts` for TTC/OTC, `0` if invalid).
    pub fn fontCount(): u32 {
        return _.collectionCount;
    }

    /// Resolves the byte offset of the SFNT table directory header for `fontIndex`.
    pub fn sfntOffset(fontIndex: u32): usize! {
        if (_.detectedFormat == FontFormat.TrueTypeCollection) {
            if (fontIndex >= _.collectionCount) {
                return ModelError.InvalidCollectionIndex;
            }
            const offPos = 12 + @as(usize, fontIndex) * 4;
            const faceOff = readU32BeAt(_.dataBytes, offPos) orelse return ModelError.OutOfBounds;
            const faceOffUsize = @as(usize, faceOff);
            if (faceOffUsize + 12 > _.dataBytes.len) {
                return ModelError.OutOfBounds;
            }
            return faceOffUsize;
        }
        if (!isSfntFormat(_.detectedFormat)) {
            return ModelError.UnsupportedFormat;
        }
        if (fontIndex != 0) {
            return ModelError.InvalidCollectionIndex;
        }
        if (_.dataBytes.len < 12) {
            return ModelError.OutOfBounds;
        }
        return 0;
    }

    /// Detects the effective `FontFormat` of a specific face `fontIndex` (useful inside TTC/OTC collections).
    pub fn faceFormat(fontIndex: u32): FontFormat {
        const off = _.sfntOffset(fontIndex) catch return FontFormat.Unknown;
        return detectFontFormat(_.dataBytes[off..]);
    }

    /// Returns the number of SFNT tables declared for face `fontIndex`.
    pub fn numTables(fontIndex: u32): u16! {
        const off = try _.sfntOffset(fontIndex);
        return readU16BeAt(_.dataBytes, off + 4) orelse return ModelError.OutOfBounds;
    }

    /// Reads the `TableDirectoryEntry` at `recordIndex` for face `fontIndex`.
    pub fn tableRecord(fontIndex: u32, recordIndex: usize): TableDirectoryEntry! {
        const off = try _.sfntOffset(fontIndex);
        const count = readU16BeAt(_.dataBytes, off + 4) orelse return ModelError.OutOfBounds;
        if (recordIndex >= @as(usize, count)) {
            return ModelError.OutOfBounds;
        }
        const recOff = off + 12 + recordIndex * TableDirectoryEntry.RAW_BYTE_LEN;
        if (recOff + TableDirectoryEntry.RAW_BYTE_LEN > _.dataBytes.len) {
            return ModelError.OutOfBounds;
        }
        const tagVal = Tag.new([
            _.dataBytes[recOff],
            _.dataBytes[recOff + 1],
            _.dataBytes[recOff + 2],
            _.dataBytes[recOff + 3],
        ]);
        const csum = readU32BeAt(_.dataBytes, recOff + 4) orelse return ModelError.OutOfBounds;
        const tblOff = readU32BeAt(_.dataBytes, recOff + 8) orelse return ModelError.OutOfBounds;
        const tblLen = readU32BeAt(_.dataBytes, recOff + 12) orelse return ModelError.OutOfBounds;
        return TableDirectoryEntry {
            tag: tagVal,
            checksum: csum,
            offset: tblOff,
            length: tblLen,
        };
    }

    /// Looks up a `TableDirectoryEntry` by `tagVal` for face `fontIndex` (binary search with linear fallback).
    pub fn findTable(fontIndex: u32, tagVal: Tag): TableDirectoryEntry? {
        const off = _.sfntOffset(fontIndex) catch return null;
        const countU16 = readU16BeAt(_.dataBytes, off + 4) orelse return null;
        const count = @as(usize, countU16);
        const dirStart = off + 12;
        if (dirStart + count * TableDirectoryEntry.RAW_BYTE_LEN > _.dataBytes.len) {
            return null;
        }

        // Fast path: standard SFNT tables are sorted ascending by tag (u32).
        const targetRaw = tagVal.toBeU32();
        let lo: usize = 0;
        let hi: usize = count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = dirStart + mid * TableDirectoryEntry.RAW_BYTE_LEN;
            const curRaw = readU32BeAt(_.dataBytes, recOff) orelse break;
            if (curRaw == targetRaw) {
                return _.tableRecord(fontIndex, mid) catch return null;
            }
            if (curRaw < targetRaw) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }

        // Fallback: linear scan for non-conforming unsorted directories.
        let i: usize = 0;
        while (i < count) {
            const recOff = dirStart + i * TableDirectoryEntry.RAW_BYTE_LEN;
            const curRaw = readU32BeAt(_.dataBytes, recOff) orelse return null;
            if (curRaw == targetRaw) {
                return _.tableRecord(fontIndex, i) catch return null;
            }
            i += 1;
        }
        return null;
    }

    /// Returns `true` if face `fontIndex` contains a table with tag `tagVal`.
    pub fn hasTable(fontIndex: u32, tagVal: Tag): bool {
        return _.findTable(fontIndex, tagVal) != null;
    }

    /// Returns the raw `FontData` slice for table `tagVal` in face `fontIndex`.
    pub fn tableData(fontIndex: u32, tagVal: Tag): FontData! {
        const rec = _.findTable(fontIndex, tagVal) orelse return ModelError.TableNotFound;
        const slice = try rec.sliceFrom(_.dataBytes);
        return FontData.new(slice);
    }

    /// Optional variant of `tableData` returning `null` if the table is absent or out of bounds.
    pub fn tableDataOpt(fontIndex: u32, tagVal: Tag): FontData? {
        return _.tableData(fontIndex, tagVal) catch return null;
    }

    // ------------------------------------------------------------------------
    // Typed Table Accessors for Face `fontIndex`
    // ------------------------------------------------------------------------

    pub fn head(fontIndex: u32): Head! {
        const td = try _.tableData(fontIndex, TAG_HEAD);
        return Head.read(td) catch (e) return mapReadError(e);
    }

    pub fn maxp(fontIndex: u32): Maxp! {
        const td = try _.tableData(fontIndex, TAG_MAXP);
        return Maxp.read(td) catch (e) return mapReadError(e);
    }

    pub fn hhea(fontIndex: u32): Hhea! {
        const td = try _.tableData(fontIndex, TAG_HHEA);
        return Hhea.read(td) catch (e) return mapReadError(e);
    }

    pub fn hmtx(fontIndex: u32): Hmtx! {
        const hh = try _.hhea(fontIndex);
        const td = try _.tableData(fontIndex, TAG_HMTX);
        return Hmtx.read(td, hh.numberOfHMetrics()) catch (e) return mapReadError(e);
    }

    pub fn vhea(fontIndex: u32): Vhea! {
        const td = try _.tableData(fontIndex, TAG_VHEA);
        return Vhea.read(td) catch (e) return mapReadError(e);
    }

    pub fn vmtx(fontIndex: u32): Vmtx! {
        const vh = try _.vhea(fontIndex);
        const td = try _.tableData(fontIndex, TAG_VMTX);
        return Vmtx.read(td, vh.numberOfLongVerMetrics()) catch (e) return mapReadError(e);
    }

    pub fn os2(fontIndex: u32): Os2! {
        const td = try _.tableData(fontIndex, TAG_OS2);
        return Os2.read(td) catch (e) return mapReadError(e);
    }

    pub fn post(fontIndex: u32): Post! {
        const td = try _.tableData(fontIndex, TAG_POST);
        return Post.read(td) catch (e) return mapReadError(e);
    }

    pub fn name(fontIndex: u32): Name! {
        const td = try _.tableData(fontIndex, TAG_NAME);
        return Name.read(td) catch (e) return mapReadError(e);
    }

    pub fn cmap(fontIndex: u32): Cmap! {
        const td = try _.tableData(fontIndex, TAG_CMAP);
        return Cmap.read(td) catch (e) return mapReadError(e);
    }

    pub fn fvar(fontIndex: u32): Fvar! {
        const td = try _.tableData(fontIndex, TAG_FVAR);
        return Fvar.read(td) catch (e) return mapReadError(e);
    }

    pub fn avar(fontIndex: u32): Avar! {
        const td = try _.tableData(fontIndex, TAG_AVAR);
        return Avar.read(td) catch (e) return mapReadError(e);
    }

    pub fn hvar(fontIndex: u32): Hvar! {
        const td = try _.tableData(fontIndex, TAG_HVAR);
        return Hvar.read(td) catch (e) return mapReadError(e);
    }

    pub fn vvar(fontIndex: u32): Vvar! {
        const td = try _.tableData(fontIndex, TAG_VVAR);
        return Vvar.read(td) catch (e) return mapReadError(e);
    }

    pub fn mvar(fontIndex: u32): Mvar! {
        const td = try _.tableData(fontIndex, TAG_MVAR);
        return Mvar.read(td) catch (e) return mapReadError(e);
    }

    pub fn loca(fontIndex: u32): Loca! {
        const hd = try _.head(fontIndex);
        const td = try _.tableData(fontIndex, TAG_LOCA);
        return Loca.readFromFormat(td, hd.indexToLocFormatRaw()) catch (e) return mapReadError(e);
    }

    pub fn glyf(fontIndex: u32): Glyf! {
        const td = try _.tableData(fontIndex, TAG_GLYF);
        return Glyf.read(td) catch (e) return mapReadError(e);
    }

    pub fn cff(fontIndex: u32): Cff! {
        const td = try _.tableData(fontIndex, TAG_CFF);
        return Cff.read(td) catch return ModelError.MalformedData;
    }

    // ------------------------------------------------------------------------
    // High-Level Model Constructors for Face `fontIndex`
    // ------------------------------------------------------------------------

    /// Extracts primary `FontAttributes` (`stretch`, `style`, `weight`) for face `fontIndex`.
    pub fn attributes(fontIndex: u32): FontAttributes {
        const os2Opt: Os2? = _.os2(fontIndex) catch null;
        const headOpt: Head? = _.head(fontIndex) catch null;
        const postOpt: Post? = _.post(fontIndex) catch null;
        const fvarOpt: Fvar? = _.fvar(fontIndex) catch null;
        return FontAttributes.fromTables(os2Opt, headOpt, postOpt, fvarOpt);
    }

    /// Constructs a high-level `Charmap` for face `fontIndex`.
    pub fn charmap(fontIndex: u32): Charmap {
        const cmapTbl = _.cmap(fontIndex) catch return Charmap.empty();
        return Charmap.fromCmap(cmapTbl);
    }

    /// Computes global `Metrics` for face `fontIndex` at `sizeVal` and variation `locRef`.
    pub fn metrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): Metrics! {
        const hd = try _.head(fontIndex);
        const mp = try _.maxp(fontIndex);
        const hhOpt: Hhea? = _.hhea(fontIndex) catch null;
        const os2Opt: Os2? = _.os2(fontIndex) catch null;
        const postOpt: Post? = _.post(fontIndex) catch null;
        const mvarOpt: Mvar? = _.mvar(fontIndex) catch null;
        return Metrics.compute(hd, mp, hhOpt, os2Opt, postOpt, mvarOpt, sizeVal, locRef);
    }

    /// Constructs a `GlyphMetrics` evaluator for face `fontIndex` at `sizeVal` and `locRef`.
    pub fn glyphMetrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): GlyphMetrics! {
        const hd = try _.head(fontIndex);
        const mp = try _.maxp(fontIndex);
        const hmtxOpt: Hmtx? = _.hmtx(fontIndex) catch null;
        const vmtxOpt: Vmtx? = _.vmtx(fontIndex) catch null;
        const hvarOpt: Hvar? = _.hvar(fontIndex) catch null;
        const vvarOpt: Vvar? = _.vvar(fontIndex) catch null;
        const locaOpt: Loca? = _.loca(fontIndex) catch null;
        const glyfOpt: Glyf? = _.glyf(fontIndex) catch null;
        const hheaOpt: Hhea? = _.hhea(fontIndex) catch null;
        const vheaOpt: Vhea? = _.vhea(fontIndex) catch null;
        const os2Opt: Os2? = _.os2(fontIndex) catch null;
        return GlyphMetrics.new(
            hd,
            mp,
            hmtxOpt,
            vmtxOpt,
            hvarOpt,
            vvarOpt,
            locaOpt,
            glyfOpt,
            hheaOpt,
            vheaOpt,
            os2Opt,
            sizeVal,
            locRef,
        );
    }

    /// Returns a `LocalizedStrings` iterator for `targetId` in face `fontIndex`.
    pub fn localizedStrings(fontIndex: u32, targetId: NameId): LocalizedStrings {
        const nameOpt: Name? = _.name(fontIndex) catch null;
        return LocalizedStrings.new(nameOpt, targetId);
    }

    /// Returns the `VariationSpace` (`fvar` + `avar`) for face `fontIndex`.
    pub fn variationSpace(fontIndex: u32): VariationSpace {
        const fvarOpt: Fvar? = _.fvar(fontIndex) catch null;
        const avarOpt: Avar? = _.avar(fontIndex) catch null;
        return VariationSpace.new(fvarOpt, avarOpt);
    }

    /// Returns a unified `GlyphNames` resolver (`post` -> `CFF` -> `gidNNNNN`) for face `fontIndex`.
    pub fn glyphNames(fontIndex: u32): GlyphNames {
        const mpOpt: Maxp? = _.maxp(fontIndex) catch null;
        const gcount: u32 = if (mp := mpOpt) @as(u32, mp.numGlyphs()) else 0;
        const postOpt: Post? = _.post(fontIndex) catch null;
        const cffOpt: Cff? = _.cff(fontIndex) catch null;
        return GlyphNames.fromTables(postOpt, cffOpt, gcount);
    }

    /// Computes `StyleMetrics` for face `fontIndex` at variation `locRef`.
    pub fn styleMetrics(fontIndex: u32, locRef: LocationRef): StyleMetrics! {
        const hd = try _.head(fontIndex);
        const hheaOpt: Hhea? = _.hhea(fontIndex) catch null;
        const vheaOpt: Vhea? = _.vhea(fontIndex) catch null;
        const os2Opt: Os2? = _.os2(fontIndex) catch null;
        const postOpt: Post? = _.post(fontIndex) catch null;
        const mvarOpt: Mvar? = _.mvar(fontIndex) catch null;
        return StyleMetrics.compute(hd, hheaOpt, vheaOpt, os2Opt, postOpt, mvarOpt, locRef);
    }

    /// Computes combined `ScaledMetrics` for face `fontIndex` at `sizeVal` and `locRef`.
    pub fn scaledMetrics(fontIndex: u32, sizeVal: Size, locRef: LocationRef): ScaledMetrics! {
        const hd = try _.head(fontIndex);
        const mp = try _.maxp(fontIndex);
        const hheaOpt: Hhea? = _.hhea(fontIndex) catch null;
        const hmtxOpt: Hmtx? = _.hmtx(fontIndex) catch null;
        const vheaOpt: Vhea? = _.vhea(fontIndex) catch null;
        const vmtxOpt: Vmtx? = _.vmtx(fontIndex) catch null;
        const os2Opt: Os2? = _.os2(fontIndex) catch null;
        const postOpt: Post? = _.post(fontIndex) catch null;
        const hvarOpt: Hvar? = _.hvar(fontIndex) catch null;
        const vvarOpt: Vvar? = _.vvar(fontIndex) catch null;
        const mvarOpt: Mvar? = _.mvar(fontIndex) catch null;
        const locaOpt: Loca? = _.loca(fontIndex) catch null;
        const glyfOpt: Glyf? = _.glyf(fontIndex) catch null;
        return ScaledMetrics.compute(
            hd,
            mp,
            hheaOpt,
            hmtxOpt,
            vheaOpt,
            vmtxOpt,
            os2Opt,
            postOpt,
            hvarOpt,
            vvarOpt,
            mvarOpt,
            locaOpt,
            glyfOpt,
            sizeVal,
            locRef,
        );
    }
}

// ============================================================================
// Section 3: Unified Glyph Names (`GlyphNames`)
// ============================================================================

/// Identifies the backing table providing glyph names.
pub enum GlyphNameSource {
    /// Names come from the OpenType `post` table (format 1.0 or 2.0).
    Post,
    /// Names come from the CFF version 1 `Charset` + `String INDEX`.
    Cff,
    /// No explicit name table is available; synthesized as `gidNNNNN`.
    Fallback,
}

/// Stack-allocated scratch buffer for formatting fallback `gidNNNNN` names without heap allocation.
pub struct GlyphNameBuf {
    pub bytes: [32]u8;
    pub length: usize;

    pub static fn new(): GlyphNameBuf {
        return GlyphNameBuf {
            bytes: std.mem.zeroes([32]u8),
            length: 0,
        };
    }

    pub fn asSlice(): []const u8 {
        return _.bytes[0.._.length];
    }
}

/// Entry yielded by `GlyphNamesIter`.
pub struct GlyphNameEntry {
    pub gid: GlyphId;
    pub explicitName: ([]const u8)?;
    pub source: GlyphNameSource;
}

/// Iterator over all glyph IDs `0..glyphCount` with their resolved explicit names.
pub struct GlyphNamesIter {
    pub resolver: GlyphNames;
    pub current: u32;

    pub fn next(*_): GlyphNameEntry? {
        if (_.current >= _.resolver.glyphCount) return null;
        const gid = GlyphId.new(_.current);
        _.current += 1;
        const nm = _.resolver.get(gid);
        const src = if (nm != null) _.resolver.sourceKind else GlyphNameSource.Fallback;
        return GlyphNameEntry {
            gid: gid,
            explicitName: nm,
            source: src,
        };
    }
}

/// Unified glyph name resolver supporting `post`, `CFF `, and fallback `gidNNNNN` naming.
///
/// Precedence matches `skrifa::GlyphNames`:
/// 1. `post` table (when format 1.0 or 2.0 provides explicit glyph names)
/// 2. `CFF ` table charset + string index (non-CID CFF1 fonts)
/// 3. Fallback synthesized name (`gid00000` .. `gid65535`, or `gid<decimal>` for >5 digits).
pub struct GlyphNames {
    pub postOpt: Post?;
    pub cffOpt: Cff?;
    pub cffCharsetOpt: Charset?;
    pub glyphCount: u32;
    pub sourceKind: GlyphNameSource;

    /// Constructs a `GlyphNames` resolver from optional `post` and `CFF ` tables.
    pub static fn fromTables(postArg: Post?, cffArg: Cff?, totalGlyphs: u32): GlyphNames {
        if (post := postArg) {
            if (post.numNames() > 0) {
                return GlyphNames {
                    postOpt: post,
                    cffOpt: null,
                    cffCharsetOpt: null,
                    glyphCount: totalGlyphs,
                    sourceKind: GlyphNameSource.Post,
                };
            }
        }
        if (cff := cffArg) {
            const charsetOpt: Charset? = cff.charset(0) catch null;
            if (cs := charsetOpt) {
                return GlyphNames {
                    postOpt: null,
                    cffOpt: cff,
                    cffCharsetOpt: cs,
                    glyphCount: totalGlyphs,
                    sourceKind: GlyphNameSource.Cff,
                };
            }
        }
        return GlyphNames {
            postOpt: null,
            cffOpt: null,
            cffCharsetOpt: null,
            glyphCount: totalGlyphs,
            sourceKind: GlyphNameSource.Fallback,
        };
    }

    pub static fn fromPost(postArg: Post, totalGlyphs: u32): GlyphNames {
        return GlyphNames.fromTables(postArg, null, totalGlyphs);
    }

    pub static fn fromCff(cffArg: Cff, totalGlyphs: u32): GlyphNames {
        return GlyphNames.fromTables(null, cffArg, totalGlyphs);
    }

    pub static fn fallbackOnly(totalGlyphs: u32): GlyphNames {
        return GlyphNames {
            postOpt: null,
            cffOpt: null,
            cffCharsetOpt: null,
            glyphCount: totalGlyphs,
            sourceKind: GlyphNameSource.Fallback,
        };
    }

    /// Returns the active `GlyphNameSource`.
    pub fn source(): GlyphNameSource {
        return _.sourceKind;
    }

    /// Returns `true` if explicit glyph names come from `post` or `CFF `.
    pub fn hasExplicitNames(): bool {
        return _.sourceKind != GlyphNameSource.Fallback;
    }

    /// Returns the total glyph count configured for this resolver.
    pub fn numGlyphs(): u32 {
        return _.glyphCount;
    }

    /// Looks up the explicit borrowed glyph name for `gid`, or `null` if fallback naming is required.
    pub fn get(gid: GlyphId): ([]const u8)? {
        if (_.glyphCount > 0 && gid.toU32() >= _.glyphCount) {
            return null;
        }
        return switch (_.sourceKind) {
            .Post => {
                const post = _.postOpt orelse return null;
                return post.glyphName(gid);
            },
            .Cff => {
                const cff = _.cffOpt orelse return null;
                const cs = _.cffCharsetOpt orelse return null;
                const sid = cs.stringId(gid) orelse return null;
                return cff.string(sid);
            },
            .Fallback => null,
        };
    }

    /// Formats a fallback glyph name `"gidNNNNN"` (zero-padded to at least 5 digits) into `scratch`.
    pub static fn formatFallbackGid(gid: GlyphId, scratch: *GlyphNameBuf): []const u8 {
        const raw = gid.toU32();
        scratch.bytes[0] = 'g';
        scratch.bytes[1] = 'i';
        scratch.bytes[2] = 'd';

        let digits: [10]u8 = undefined;
        let dCount: usize = 0;
        let v: u32 = raw;
        if (v == 0) {
            digits[0] = '0';
            dCount = 1;
        } else {
            while (v > 0) {
                digits[dCount] = '0' + @as(u8, @intCast(v % 10));
                v /= 10;
                dCount += 1;
            }
        }

        let pos: usize = 3;
        // Pad with leading zeros up to 5 digits (`gid00000` .. `gid65535`).
        let pad: usize = if (dCount < 5) (5 - dCount) else 0;
        while (pad > 0) {
            scratch.bytes[pos] = '0';
            pos += 1;
            pad -= 1;
        }
        // Emit reversed decimal digits.
        let k: usize = dCount;
        while (k > 0) {
            k -= 1;
            scratch.bytes[pos] = digits[k];
            pos += 1;
        }
        scratch.length = pos;
        return scratch.bytes[0..pos];
    }

    /// Resolves the glyph name for `gid`, falling back to `"gidNNNNN"` written into `scratch`.
    pub fn getOrFallback(gid: GlyphId, scratch: *GlyphNameBuf): []const u8 {
        if (explicit := _.get(gid)) {
            return explicit;
        }
        return GlyphNames.formatFallbackGid(gid, scratch);
    }

    /// Resolves the glyph name for `gid` into a newly allocated UTF-8/ASCII slice.
    pub fn getAlloc(alloc: std.mem.Allocator, gid: GlyphId): ([]u8)! {
        let scratch = GlyphNameBuf.new();
        const slice = _.getOrFallback(gid, &scratch);
        return alloc.dupe(u8, slice) catch return ModelError.AllocationFailed;
    }

    /// Reverse lookup: finds the `GlyphId` matching `targetName`.
    /// Scans explicit names first, and falls back to parsing `"gidNNNNN"`.
    pub fn glyphIdByName(targetName: []const u8): GlyphId? {
        if (targetName.len == 0) return null;
        if (_.hasExplicitNames() && _.glyphCount > 0) {
            let i: u32 = 0;
            while (i < _.glyphCount) {
                const gid = GlyphId.new(i);
                if (nm := _.get(gid)) {
                    if (bytesEql(nm, targetName)) {
                        return gid;
                    }
                }
                i += 1;
            }
        }
        // Fallback: parse "gidNNNNN"
        if (targetName.len >= 4 && targetName[0] == 'g' && targetName[1] == 'i' && targetName[2] == 'd') {
            if (parsed := parseDecimalU32(targetName[3..])) {
                if (_.glyphCount == 0 || parsed < _.glyphCount) {
                    return GlyphId.new(parsed);
                }
            }
        }
        return null;
    }

    /// Returns an iterator over all glyph IDs `0..glyphCount`.
    pub fn iter(): GlyphNamesIter {
        return GlyphNamesIter {
            resolver: _,
            current: 0,
        };
    }
}

// ============================================================================
// Section 4: Style & Decoration Metrics (`ScriptMetrics`, `CaretMetrics`, `StyleMetrics`)
// ============================================================================

/// Subscript or superscript sizing and offset metrics from `OS/2` + `MVAR`.
pub struct ScriptMetrics {
    pub xSize: f32;
    pub ySize: f32;
    pub xOffset: f32;
    pub yOffset: f32;

    pub static fn new(xSizeVal: f32, ySizeVal: f32, xOffsetVal: f32, yOffsetVal: f32): ScriptMetrics {
        return ScriptMetrics {
            xSize: xSizeVal,
            ySize: ySizeVal,
            xOffset: xOffsetVal,
            yOffset: yOffsetVal,
        };
    }

    pub fn scale(factor: f32): ScriptMetrics {
        return ScriptMetrics {
            xSize: _.xSize * factor,
            ySize: _.ySize * factor,
            xOffset: _.xOffset * factor,
            yOffset: _.yOffset * factor,
        };
    }

    pub fn eql(other: ScriptMetrics): bool {
        return _.xSize == other.xSize &&
            _.ySize == other.ySize &&
            _.xOffset == other.xOffset &&
            _.yOffset == other.yOffset;
    }
}

/// Text cursor (caret) slope and offset metrics from `hhea`/`vhea` + `MVAR`.
pub struct CaretMetrics {
    pub slopeRise: f32;
    pub slopeRun: f32;
    pub offset: f32;

    pub static fn new(riseVal: f32, runVal: f32, offsetVal: f32): CaretMetrics {
        return CaretMetrics {
            slopeRise: riseVal,
            slopeRun: runVal,
            offset: offsetVal,
        };
    }

    pub static fn upright(): CaretMetrics {
        return CaretMetrics {
            slopeRise: 1.0,
            slopeRun: 0.0,
            offset: 0.0,
        };
    }

    /// Returns `true` if the caret is strictly vertical (`slopeRun == 0`).
    pub fn isUpright(): bool {
        return _.slopeRun == 0.0;
    }

    /// Returns the caret slant angle in radians (`atan2(slopeRun, slopeRise)`).
    pub fn angleRadians(): f32 {
        if (_.slopeRun == 0.0 && _.slopeRise == 0.0) return 0.0;
        return std.math.atan2(_.slopeRun, _.slopeRise);
    }

    /// Returns the caret slant angle in degrees.
    pub fn angleDegrees(): f32 {
        return _.angleRadians() * (180.0 / 3.14159265358979323846);
    }

    /// Scales the caret offset (slope rise/run ratio is scale-invariant).
    pub fn scale(factor: f32): CaretMetrics {
        return CaretMetrics {
            slopeRise: _.slopeRise,
            slopeRun: _.slopeRun,
            offset: _.offset * factor,
        };
    }

    pub fn eql(other: CaretMetrics): bool {
        return _.slopeRise == other.slopeRise &&
            _.slopeRun == other.slopeRun &&
            _.offset == other.offset;
    }
}

/// Comprehensive style, caret, decoration, and sub/superscript metrics assembled from
/// `OS/2`, `hhea`, `vhea`, `post`, `head`, and `MVAR` at a variation `LocationRef`.
pub struct StyleMetrics {
    pub unitsPerEm: u16;
    pub italicAngle: f32;
    pub horizontalCaret: CaretMetrics;
    pub verticalCaret: CaretMetrics?;
    pub underline: DecorationMetrics?;
    pub strikeout: DecorationMetrics?;
    pub subscript: ScriptMetrics?;
    pub superscript: ScriptMetrics?;
    pub isItalic: bool;
    pub isOblique: bool;
    pub isBold: bool;
    pub isMonospace: bool;
    pub useTypoMetrics: bool;

    /// Computes unscaled `StyleMetrics` in font design units with `MVAR` variation deltas applied.
    pub static fn compute(
        headTbl: Head,
        hheaOpt: Hhea?,
        vheaOpt: Vhea?,
        os2Opt: Os2?,
        postOpt: Post?,
        mvarOpt: Mvar?,
        locRef: LocationRef,
    ): StyleMetrics {
        const upem = headTbl.unitsPerEm();
        const macStyle = headTbl.macStyle();

        let italicAngleVal: f32 = 0.0;
        let underlineOpt: DecorationMetrics? = null;
        let strikeoutOpt: DecorationMetrics? = null;
        let subOpt: ScriptMetrics? = null;
        let supOpt: ScriptMetrics? = null;
        let italicFlag = macStyle.isItalic();
        let obliqueFlag = false;
        let boldFlag = macStyle.isBold();
        let monoFlag = false;
        let typoFlag = false;

        // Horizontal caret from `hhea` + `MVAR.{hcrs,hcrn,hcof}`
        let hCaret = CaretMetrics.upright();
        if (hhea := hheaOpt) {
            const rise = @as(f32, @floatFromInt(hhea.caretSlopeRise())) + mvarDelta(mvarOpt, MvarTags.HCRS, locRef);
            const run = @as(f32, @floatFromInt(hhea.caretSlopeRun())) + mvarDelta(mvarOpt, MvarTags.HCRN, locRef);
            const off = @as(f32, @floatFromInt(hhea.caretOffset())) + mvarDelta(mvarOpt, MvarTags.HCOF, locRef);
            hCaret = CaretMetrics.new(rise, run, off);
        }

        // Vertical caret from `vhea` + `MVAR.{vcrs,vcrn,vcof}`
        let vCaretOpt: CaretMetrics? = null;
        if (vhea := vheaOpt) {
            const vRise = @as(f32, @floatFromInt(vhea.caretSlopeRise())) + mvarDelta(mvarOpt, MvarTags.VCRS, locRef);
            const vRun = @as(f32, @floatFromInt(vhea.caretSlopeRun())) + mvarDelta(mvarOpt, MvarTags.VCRN, locRef);
            const vOff = @as(f32, @floatFromInt(vhea.caretOffset())) + mvarDelta(mvarOpt, MvarTags.VCOF, locRef);
            vCaretOpt = CaretMetrics.new(vRise, vRun, vOff);
        }

        // `post` italic angle, monospace flag, underline + `MVAR.{undo,unds}`
        if (post := postOpt) {
            italicAngleVal = fixedToF32(post.italicAngle());
            if (post.isMonospace()) {
                monoFlag = true;
            }
            const uOff = @as(f32, @floatFromInt(post.underlinePosition().raw)) + mvarDelta(mvarOpt, MvarTags.UNDO, locRef);
            const uThick = @as(f32, @floatFromInt(post.underlineThickness().raw)) + mvarDelta(mvarOpt, MvarTags.UNDS, locRef);
            underlineOpt = DecorationMetrics.new(uOff, uThick);
        }

        // `OS/2` flags, strikeout, subscript, superscript + `MVAR`
        if (os2 := os2Opt) {
            const sel = os2.fsSelection();
            if (sel.isItalic()) italicFlag = true;
            if (sel.isOblique()) obliqueFlag = true;
            if (sel.isBold()) boldFlag = true;
            if (sel.useTypoMetrics()) typoFlag = true;
            if (os2.panose().isMonospace()) monoFlag = true;

            const sOff = @as(f32, @floatFromInt(os2.yStrikeoutPosition())) + mvarDelta(mvarOpt, MvarTags.STRO, locRef);
            const sThick = @as(f32, @floatFromInt(os2.yStrikeoutSize())) + mvarDelta(mvarOpt, MvarTags.STRS, locRef);
            strikeoutOpt = DecorationMetrics.new(sOff, sThick);

            subOpt = ScriptMetrics.new(
                @as(f32, @floatFromInt(os2.ySubscriptXSize())) + mvarDelta(mvarOpt, MvarTags.SBXS, locRef),
                @as(f32, @floatFromInt(os2.ySubscriptYSize())) + mvarDelta(mvarOpt, MvarTags.SBYS, locRef),
                @as(f32, @floatFromInt(os2.ySubscriptXOffset())) + mvarDelta(mvarOpt, MvarTags.SBXO, locRef),
                @as(f32, @floatFromInt(os2.ySubscriptYOffset())) + mvarDelta(mvarOpt, MvarTags.SBYO, locRef),
            );

            supOpt = ScriptMetrics.new(
                @as(f32, @floatFromInt(os2.ySuperscriptXSize())) + mvarDelta(mvarOpt, MvarTags.SPXS, locRef),
                @as(f32, @floatFromInt(os2.ySuperscriptYSize())) + mvarDelta(mvarOpt, MvarTags.SPYS, locRef),
                @as(f32, @floatFromInt(os2.ySuperscriptXOffset())) + mvarDelta(mvarOpt, MvarTags.SPXO, locRef),
                @as(f32, @floatFromInt(os2.ySuperscriptYOffset())) + mvarDelta(mvarOpt, MvarTags.SPYO, locRef),
            );
        }

        return StyleMetrics {
            unitsPerEm: upem,
            italicAngle: italicAngleVal,
            horizontalCaret: hCaret,
            verticalCaret: vCaretOpt,
            underline: underlineOpt,
            strikeout: strikeoutOpt,
            subscript: subOpt,
            superscript: supOpt,
            isItalic: italicFlag,
            isOblique: obliqueFlag,
            isBold: boldFlag,
            isMonospace: monoFlag,
            useTypoMetrics: typoFlag,
        };
    }

    /// Scales all linear dimensions in `StyleMetrics` by `factor`.
    pub fn scale(factor: f32): StyleMetrics {
        return StyleMetrics {
            unitsPerEm: _.unitsPerEm,
            italicAngle: _.italicAngle,
            horizontalCaret: _.horizontalCaret.scale(factor),
            verticalCaret: if (vc := _.verticalCaret) vc.scale(factor) else null,
            underline: if (ul := _.underline) ul.scale(factor) else null,
            strikeout: if (st := _.strikeout) st.scale(factor) else null,
            subscript: if (sb := _.subscript) sb.scale(factor) else null,
            superscript: if (sp := _.superscript) sp.scale(factor) else null,
            isItalic: _.isItalic,
            isOblique: _.isOblique,
            isBold: _.isBold,
            isMonospace: _.isMonospace,
            useTypoMetrics: _.useTypoMetrics,
        };
    }

    /// Scales `StyleMetrics` to a target `Size` using `unitsPerEm`.
    pub fn scaleToSize(sizeVal: Size): StyleMetrics {
        return _.scale(sizeVal.linearScale(_.unitsPerEm));
    }
}

// ============================================================================
// Section 5: Scaled Metrics Bundle (`ScaledGlyphMetric`, `ScaledMetrics`)
// ============================================================================

/// Snapshot of all scaled per-glyph metrics for a single `GlyphId`.
pub struct ScaledGlyphMetric {
    pub gid: GlyphId;
    pub advanceWidth: f32;
    pub leftSideBearing: f32;
    pub advanceHeight: f32?;
    pub topSideBearing: f32?;
    pub bounds: BoundingBoxF32?;
}

/// Unified font-size-scaled metrics facade combining global `Metrics`, per-glyph `GlyphMetrics`,
/// and scaled `StyleMetrics` for a specific `Size` and variation `LocationRef`.
pub struct ScaledMetrics {
    pub size: Size;
    pub unitsPerEm: u16;
    pub scaleFactor: f32;
    pub global: Metrics;
    pub glyphs: GlyphMetrics;
    pub style: StyleMetrics;

    /// Computes a complete `ScaledMetrics` bundle from font tables at `sizeVal` and `locRef`.
    pub static fn compute(
        headTbl: Head,
        maxpTbl: Maxp,
        hheaOpt: Hhea?,
        hmtxOpt: Hmtx?,
        vheaOpt: Vhea?,
        vmtxOpt: Vmtx?,
        os2Opt: Os2?,
        postOpt: Post?,
        hvarOpt: Hvar?,
        vvarOpt: Vvar?,
        mvarOpt: Mvar?,
        locaOpt: Loca?,
        glyfOpt: Glyf?,
        sizeVal: Size,
        locRef: LocationRef,
    ): ScaledMetrics {
        const upem = headTbl.unitsPerEm();
        const factor = sizeVal.linearScale(upem);
        const globalM = Metrics.compute(headTbl, maxpTbl, hheaOpt, os2Opt, postOpt, mvarOpt, sizeVal, locRef);
        const glyphM = GlyphMetrics.new(
            headTbl,
            maxpTbl,
            hmtxOpt,
            vmtxOpt,
            hvarOpt,
            vvarOpt,
            locaOpt,
            glyfOpt,
            hheaOpt,
            vheaOpt,
            os2Opt,
            sizeVal,
            locRef,
        );
        const unscaledStyle = StyleMetrics.compute(headTbl, hheaOpt, vheaOpt, os2Opt, postOpt, mvarOpt, locRef);
        const scaledStyle = unscaledStyle.scale(factor);
        return ScaledMetrics {
            size: sizeVal,
            unitsPerEm: upem,
            scaleFactor: factor,
            global: globalM,
            glyphs: glyphM,
            style: scaledStyle,
        };
    }

    /// Scales a design-unit `f32` value to the configured `Size`.
    pub fn scaleValue(designUnits: f32): f32 {
        return designUnits * _.scaleFactor;
    }

    /// Scales a design-unit `i16` value to the configured `Size`.
    pub fn scaleI16(designUnits: i16): f32 {
        return @as(f32, @floatFromInt(designUnits)) * _.scaleFactor;
    }

    /// Scales a design-unit `u16` value to the configured `Size`.
    pub fn scaleU16(designUnits: u16): f32 {
        return @as(f32, @floatFromInt(designUnits)) * _.scaleFactor;
    }

    /// Converts a scaled value back into font design units (returns `0.0` if `scaleFactor == 0`).
    pub fn unscaleValue(scaledVal: f32): f32 {
        if (_.scaleFactor == 0.0) return 0.0;
        return scaledVal / _.scaleFactor;
    }

    /// Scaled horizontal advance width for `gid`.
    pub fn advanceWidth(gid: GlyphId): f32? {
        return _.glyphs.advanceWidth(gid);
    }

    /// Scaled left side bearing for `gid`.
    pub fn leftSideBearing(gid: GlyphId): f32? {
        return _.glyphs.leftSideBearing(gid);
    }

    /// Scaled vertical advance height for `gid`.
    pub fn advanceHeight(gid: GlyphId): f32? {
        return _.glyphs.advanceHeight(gid);
    }

    /// Scaled top side bearing for `gid`.
    pub fn topSideBearing(gid: GlyphId): f32? {
        return _.glyphs.topSideBearing(gid);
    }

    /// Scaled outline bounding box for `gid`.
    pub fn glyphBounds(gid: GlyphId): BoundingBoxF32? {
        return _.glyphs.bounds(gid);
    }

    /// Collects all scaled per-glyph metrics for `gid` in a single snapshot.
    pub fn glyphMetric(gid: GlyphId): ScaledGlyphMetric? {
        const advW = _.glyphs.advanceWidth(gid) orelse return null;
        const lsb = _.glyphs.leftSideBearing(gid) orelse 0.0;
        return ScaledGlyphMetric {
            gid: gid,
            advanceWidth: advW,
            leftSideBearing: lsb,
            advanceHeight: _.glyphs.advanceHeight(gid),
            topSideBearing: _.glyphs.topSideBearing(gid),
            bounds: _.glyphs.bounds(gid),
        };
    }

    /// Sums the scaled horizontal advance widths for a run of glyph IDs.
    pub fn measureRunWidth(gids: []const GlyphId): f32 {
        let total: f32 = 0.0;
        let i: usize = 0;
        while (i < gids.len) {
            if (adv := _.glyphs.advanceWidth(gids[i])) {
                total += adv;
            }
            i += 1;
        }
        return total;
    }

    /// Sums the scaled vertical advance heights for a vertical run of glyph IDs.
    pub fn measureRunHeight(gids: []const GlyphId): f32 {
        let total: f32 = 0.0;
        let i: usize = 0;
        while (i < gids.len) {
            if (adv := _.glyphs.advanceHeight(gids[i])) {
                total += adv;
            }
            i += 1;
        }
        return total;
    }

    /// Scaled typographic line height (`ascent - descent + leading`).
    pub fn lineHeight(): f32 {
        return _.global.lineHeight();
    }

    /// Scaled typographic ascender.
    pub fn ascent(): f32 {
        return _.global.ascent;
    }

    /// Scaled typographic descender.
    pub fn descent(): f32 {
        return _.global.descent;
    }

    /// Scaled recommended line gap.
    pub fn leading(): f32 {
        return _.global.leading;
    }

    /// Scaled cap height, if available.
    pub fn capHeight(): f32? {
        return _.global.capHeight;
    }

    /// Scaled x-height, if available.
    pub fn xHeight(): f32? {
        return _.global.xHeight;
    }

    /// Scaled underline decoration metrics, if available.
    pub fn underline(): DecorationMetrics? {
        return _.style.underline;
    }

    /// Scaled strikeout decoration metrics, if available.
    pub fn strikeout(): DecorationMetrics? {
        return _.style.strikeout;
    }
}

// Binary OpenType / TrueType table encoders (`buildHeadTable`, `buildMaxpTable`,
// `buildHheaTable`, `buildHmtxTable`, `buildOs2Table`, `buildPostTable`,
// `buildNameTable`, `buildCmap4Table`, `buildSimpleGlyph`, `buildCompositeGlyph`,
// `buildFvarTable`, `buildColrV0Table`, `buildCpalTable`, `buildSbixTable`).
//
// Pairs with `SfntBuilder` to construct valid binary SFNT fonts in memory.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Tag, Fixed } from "../../../font-types/src/index.cp";

// ============================================================================
// Big-Endian Write Helpers
// ============================================================================

fn appendU16(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: u16): void! {
    let tmp: [2]u8 = undefined;
    std.mem.writeInt(u16, &tmp, v, .big);
    try buf.appendSlice(allocator, &tmp);
}

fn appendI16(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: i16): void! {
    let tmp: [2]u8 = undefined;
    std.mem.writeInt(i16, &tmp, v, .big);
    try buf.appendSlice(allocator, &tmp);
}

fn appendU32(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .big);
    try buf.appendSlice(allocator, &tmp);
}

fn appendI32(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: i32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(i32, &tmp, v, .big);
    try buf.appendSlice(allocator, &tmp);
}

// ============================================================================
// Core SFNT Table Encoders (`head`, `maxp`, `hhea`, `hmtx`, `OS/2`, `post`)
// ============================================================================

/// Builds a 54-byte OpenType `head` table.
pub fn buildHeadTable(
    allocator: std.mem.Allocator,
    unitsPerEm: u16,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
    macStyle: u16,
    indexToLocFormat: i16,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, 54) };
    @memset(out, 0);
    std.mem.writeInt(u32, out[0..4], 0x0001_0000, .big);   // majorVersion=1, minorVersion=0
    std.mem.writeInt(u32, out[4..8], 0x0001_0000, .big);   // fontRevision=1.0
    std.mem.writeInt(u32, out[12..16], 0x5F0F_3CF5, .big); // magicNumber
    std.mem.writeInt(u16, out[16..18], 0x000B, .big);      // flags
    std.mem.writeInt(u16, out[18..20], unitsPerEm, .big);
    std.mem.writeInt(i16, out[36..38], xMin, .big);
    std.mem.writeInt(i16, out[38..40], yMin, .big);
    std.mem.writeInt(i16, out[40..42], xMax, .big);
    std.mem.writeInt(i16, out[42..44], yMax, .big);
    std.mem.writeInt(u16, out[44..46], macStyle, .big);
    std.mem.writeInt(u16, out[46..48], 8, .big);           // lowestRecPPEM
    std.mem.writeInt(i16, out[48..50], 2, .big);           // fontDirectionHint
    std.mem.writeInt(i16, out[50..52], indexToLocFormat, .big);
    return out;
}

/// Builds a 32-byte TrueType `maxp` v1.0 table.
pub fn buildMaxpV10Table(
    allocator: std.mem.Allocator,
    numGlyphs: u16,
    maxPoints: u16,
    maxContours: u16,
    maxStackElements: u16,
    maxStorage: u16,
    maxTwilightPoints: u16,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, 32) };
    @memset(out, 0);
    std.mem.writeInt(u32, out[0..4], 0x0001_0000, .big);
    std.mem.writeInt(u16, out[4..6], numGlyphs, .big);
    std.mem.writeInt(u16, out[6..8], maxPoints, .big);
    std.mem.writeInt(u16, out[8..10], maxContours, .big);
    std.mem.writeInt(u16, out[10..12], maxPoints, .big);
    std.mem.writeInt(u16, out[12..14], maxContours, .big);
    std.mem.writeInt(u16, out[14..16], 2, .big); // maxZones
    std.mem.writeInt(u16, out[16..18], maxTwilightPoints, .big);
    std.mem.writeInt(u16, out[18..20], maxStorage, .big);
    std.mem.writeInt(u16, out[20..22], 16, .big); // maxFunctionDefs
    std.mem.writeInt(u16, out[22..24], 4, .big);  // maxInstructionDefs
    std.mem.writeInt(u16, out[24..26], maxStackElements, .big);
    std.mem.writeInt(u16, out[26..28], 1024, .big);
    std.mem.writeInt(u16, out[28..30], 8, .big);
    std.mem.writeInt(u16, out[30..32], 4, .big);
    return out;
}

/// Builds a 36-byte OpenType `hhea` table.
pub fn buildHheaTable(
    allocator: std.mem.Allocator,
    ascender: i16,
    descender: i16,
    lineGap: i16,
    advanceWidthMax: u16,
    numberOfHMetrics: u16,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, 36) };
    @memset(out, 0);
    std.mem.writeInt(u32, out[0..4], 0x0001_0000, .big);
    std.mem.writeInt(i16, out[4..6], ascender, .big);
    std.mem.writeInt(i16, out[6..8], descender, .big);
    std.mem.writeInt(i16, out[8..10], lineGap, .big);
    std.mem.writeInt(u16, out[10..12], advanceWidthMax, .big);
    std.mem.writeInt(i16, out[18..20], 1, .big); // caretSlopeRise
    std.mem.writeInt(u16, out[34..36], numberOfHMetrics, .big);
    return out;
}

/// Entry for `buildHmtxTable`.
pub struct HmtxEntry {
    advanceWidth: u16,
    lsb: i16,
}

/// Builds an `hmtx` table from a slice of `HmtxEntry` records.
pub fn buildHmtxTable(allocator: std.mem.Allocator, entries: []const HmtxEntry): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    for (e of entries) {
        try appendU16(allocator, &buf, e.advanceWidth);
        try appendI16(allocator, &buf, e.lsb);
    }
    return buf.toOwnedSlice(allocator);
}

/// Builds a 96-byte OpenType `OS/2` v4 table.
pub fn buildOs2V4Table(
    allocator: std.mem.Allocator,
    xAvgCharWidth: i16,
    usWeightClass: u16,
    usWidthClass: u16,
    fsSelection: u16,
    sTypoAscender: i16,
    sTypoDescender: i16,
    sTypoLineGap: i16,
    sxHeight: i16,
    sCapHeight: i16,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, 96) };
    @memset(out, 0);
    std.mem.writeInt(u16, out[0..2], 4, .big); // version 4
    std.mem.writeInt(i16, out[2..4], xAvgCharWidth, .big);
    std.mem.writeInt(u16, out[4..6], usWeightClass, .big);
    std.mem.writeInt(u16, out[6..8], usWidthClass, .big);
    std.mem.writeInt(i16, out[26..28], 50, .big);  // yStrikeoutSize
    std.mem.writeInt(i16, out[28..30], 260, .big); // yStrikeoutPosition
    std.mem.writeInt(u16, out[62..64], fsSelection, .big);
    std.mem.writeInt(u16, out[64..66], 0x0020, .big); // usFirstCharIndex
    std.mem.writeInt(u16, out[66..68], 0x007E, .big); // usLastCharIndex
    std.mem.writeInt(i16, out[68..70], sTypoAscender, .big);
    std.mem.writeInt(i16, out[70..72], sTypoDescender, .big);
    std.mem.writeInt(i16, out[72..74], sTypoLineGap, .big);
    std.mem.writeInt(u16, out[74..76], @intCast(@max(0, sTypoAscender)), .big);
    std.mem.writeInt(u16, out[76..78], @intCast(@max(0, -sTypoDescender)), .big);
    std.mem.writeInt(i16, out[86..88], sxHeight, .big);
    std.mem.writeInt(i16, out[88..90], sCapHeight, .big);
    return out;
}

/// Builds a 32-byte `post` v3.0 table (no glyph names) with italic angle and underline metrics.
pub fn buildPostV3Table(
    allocator: std.mem.Allocator,
    italicAngleDeg: f32,
    underlinePos: i16,
    underlineThickness: i16,
    isFixedPitch: u32,
): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, 32) };
    @memset(out, 0);
    std.mem.writeInt(u32, out[0..4], 0x0003_0000, .big); // version 3.0
    const angleFixed = Fixed.fromF64(@as(f64, italicAngleDeg)).toBits();
    std.mem.writeInt(i32, out[4..8], angleFixed, .big);
    std.mem.writeInt(i16, out[8..10], underlinePos, .big);
    std.mem.writeInt(i16, out[10..12], underlineThickness, .big);
    std.mem.writeInt(u32, out[12..16], isFixedPitch, .big);
    return out;
}

// ============================================================================
// `name` Table Encoder (Format 0, Windows UTF-16BE English)
// ============================================================================

/// Entry for `buildNameTable`.
pub struct NameTableEntry {
    nameId: u16,
    asciiText: []const u8,
}

/// Builds an OpenType `name` format-0 table with Windows UTF-16BE (en-US, 0x0409) records.
pub fn buildNameTable(allocator: std.mem.Allocator, entries: []const NameTableEntry): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);
    let storage = OwnedBytes.init(allocator);

    const count: u16 = @intCast(entries.len);
    const storageOffset: u16 = @intCast(6 + entries.len * 12);
    try appendU16(allocator, &buf, 0); // format 0
    try appendU16(allocator, &buf, count);
    try appendU16(allocator, &buf, storageOffset);

    for (e of entries) {
        const strOff: u16 = @intCast(storage.items.len);
        const strLen: u16 = @intCast(e.asciiText.len * 2);
        try appendU16(allocator, &buf, 3);      // platformID = Windows
        try appendU16(allocator, &buf, 1);      // encodingID = Unicode BMP
        try appendU16(allocator, &buf, 0x0409); // languageID = en-US
        try appendU16(allocator, &buf, e.nameId);
        try appendU16(allocator, &buf, strLen);
        try appendU16(allocator, &buf, strOff);

        for (ch of e.asciiText) {
            try storage.appendByte(0);
            try storage.appendByte(ch);
        }
    }

    try buf.appendSlice(allocator, storage.items);
    return buf.toOwnedSlice(allocator);
}

// ============================================================================
// `cmap` Format 4 Encoder
// ============================================================================

/// Single BMP mapping segment `(startCode..=endCode) -> startGlyphId + (cp - startCode)`.
pub struct Cmap4Segment {
    startCode: u16,
    endCode: u16,
    idDelta: i16,
}

/// Builds an OpenType `cmap` table containing a single Windows Unicode BMP
/// (platform 3, encoding 1) format-4 subtable.
pub fn buildCmap4Table(allocator: std.mem.Allocator, segs: []const Cmap4Segment): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    const segCount: u16 = @intCast(segs.len + 1); // +1 for 0xFFFF sentinel
    const segCountX2: u16 = segCount * 2;
    const subLen: u16 = 16 + segCount * 8;

    // cmap header (4 bytes) + 1 EncodingRecord (8 bytes) = 12 bytes
    try appendU16(allocator, &buf, 0);  // version
    try appendU16(allocator, &buf, 1);  // numTables
    try appendU16(allocator, &buf, 3);  // platformID = Windows
    try appendU16(allocator, &buf, 1);  // encodingID = Unicode BMP
    try appendU32(allocator, &buf, 12); // subtableOffset

    // Format 4 header
    try appendU16(allocator, &buf, 4);        // format
    try appendU16(allocator, &buf, subLen);   // length
    try appendU16(allocator, &buf, 0);        // language
    try appendU16(allocator, &buf, segCountX2);
    try appendU16(allocator, &buf, 2);        // searchRange
    try appendU16(allocator, &buf, 0);        // entrySelector
    try appendU16(allocator, &buf, segCountX2 - 2);

    // endCode array
    for (s of segs) try appendU16(allocator, &buf, s.endCode);
    try appendU16(allocator, &buf, 0xFFFF);
    try appendU16(allocator, &buf, 0); // reservedPad

    // startCode array
    for (s of segs) try appendU16(allocator, &buf, s.startCode);
    try appendU16(allocator, &buf, 0xFFFF);

    // idDelta array
    for (s of segs) try appendI16(allocator, &buf, s.idDelta);
    try appendI16(allocator, &buf, 1);

    // idRangeOffset array (all zeros)
    let i: usize = 0;
    while (i < segCount) : (i += 1) {
        try appendU16(allocator, &buf, 0);
    }

    return buf.toOwnedSlice(allocator);
}

// ============================================================================
// TrueType Simple Glyph Encoder (`glyf` rectangle / triangle + instructions)
// ============================================================================

/// Encodes a TrueType simple rectangular glyph `(xMin, yMin, xMax, yMax)` with
/// optional TrueType bytecode `instructions`.
pub fn buildSimpleRectGlyph(
    allocator: std.mem.Allocator,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
    instructions: []const u8,
): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    // Glyph header (10 bytes): 1 contour
    try appendI16(allocator, &buf, 1);
    try appendI16(allocator, &buf, xMin);
    try appendI16(allocator, &buf, yMin);
    try appendI16(allocator, &buf, xMax);
    try appendI16(allocator, &buf, yMax);

    // endPtsOfContours[0] = 3 (4 points)
    try appendU16(allocator, &buf, 3);

    // instructions
    try appendU16(allocator, &buf, @intCast(instructions.len));
    if (instructions.len > 0) {
        try buf.appendSlice(allocator, instructions);
    }

    // 4 on-curve flags (0x01 = ON_CURVE, 16-bit signed dx/dy)
    try buf.appendSlice(allocator, &.{ 0x01, 0x01, 0x01, 0x01 });

    // Clockwise rectangle: (xMin, yMin) -> (xMin, yMax) -> (xMax, yMax) -> (xMax, yMin)
    // X deltas: xMin, 0, (xMax - xMin), 0
    try appendI16(allocator, &buf, xMin);
    try appendI16(allocator, &buf, 0);
    try appendI16(allocator, &buf, xMax - xMin);
    try appendI16(allocator, &buf, 0);

    // Y deltas: yMin, (yMax - yMin), 0, -(yMax - yMin)
    try appendI16(allocator, &buf, yMin);
    try appendI16(allocator, &buf, yMax - yMin);
    try appendI16(allocator, &buf, 0);
    try appendI16(allocator, &buf, -(yMax - yMin));

    // Pad to 4-byte boundary for clean loca offsets
    while ((buf.items.len & 3) != 0) {
        try buf.append(allocator, 0);
    }
    return buf.toOwnedSlice(allocator);
}

/// Encodes a TrueType composite glyph placing `compGid` at offset `(dx, dy)`.
pub fn buildCompositeGlyphSingle(
    allocator: std.mem.Allocator,
    compGid: u16,
    dx: i16,
    dy: i16,
    xMin: i16,
    yMin: i16,
    xMax: i16,
    yMax: i16,
): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    try appendI16(allocator, &buf, -1); // composite
    try appendI16(allocator, &buf, xMin);
    try appendI16(allocator, &buf, yMin);
    try appendI16(allocator, &buf, xMax);
    try appendI16(allocator, &buf, yMax);

    // flags = ARGS_ARE_WORDS (0x0001) | ARGS_ARE_XY_VALUES (0x0002)
    try appendU16(allocator, &buf, 0x0003);
    try appendU16(allocator, &buf, compGid);
    try appendI16(allocator, &buf, dx);
    try appendI16(allocator, &buf, dy);

    while ((buf.items.len & 3) != 0) {
        try buf.append(allocator, 0);
    }
    return buf.toOwnedSlice(allocator);
}

// ============================================================================
// `fvar` Table Encoder
// ============================================================================

/// Axis definition for `buildFvarTable`.
pub struct FvarAxisSpec {
    tag: Tag,
    minVal: f32,
    defaultVal: f32,
    maxVal: f32,
    nameId: u16,
}

/// Builds a minimal OpenType `fvar` table with the given axes and 0 named instances.
pub fn buildFvarTable(allocator: std.mem.Allocator, axes: []const FvarAxisSpec): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    try appendU16(allocator, &buf, 1); // majorVersion
    try appendU16(allocator, &buf, 0); // minorVersion
    try appendU16(allocator, &buf, 16); // axesArrayOffset
    try appendU16(allocator, &buf, 2); // reserved
    try appendU16(allocator, &buf, @intCast(axes.len));
    try appendU16(allocator, &buf, 20); // axisSize
    try appendU16(allocator, &buf, 0);  // instanceCount
    try appendU16(allocator, &buf, @intCast(4 + axes.len * 4)); // instanceSize

    for (ax of axes) {
        try appendU32(allocator, &buf, ax.tag.toU32());
        try appendI32(allocator, &buf, Fixed.fromF64(@as(f64, ax.minVal)).toBits());
        try appendI32(allocator, &buf, Fixed.fromF64(@as(f64, ax.defaultVal)).toBits());
        try appendI32(allocator, &buf, Fixed.fromF64(@as(f64, ax.maxVal)).toBits());
        try appendU16(allocator, &buf, 0); // flags
        try appendU16(allocator, &buf, ax.nameId);
    }
    return buf.toOwnedSlice(allocator);
}

// ============================================================================
// `CPAL` & `COLR` v0 Table Encoders
// ============================================================================

/// Builds a `CPAL` v0 table with a single palette of `[r, g, b, a]` colors.
pub fn buildCpalTable(allocator: std.mem.Allocator, colorsRgba: []const [4]u8): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    const n: u16 = @intCast(colorsRgba.len);
    try appendU16(allocator, &buf, 0);  // version
    try appendU16(allocator, &buf, n);  // numPaletteEntries
    try appendU16(allocator, &buf, 1);  // numPalettes
    try appendU16(allocator, &buf, n);  // numColorRecords
    try appendU32(allocator, &buf, 14); // colorRecordsArrayOffset
    try appendU16(allocator, &buf, 0);  // colorRecordIndices[0]

    // CPAL stores colors in BGRA order
    for (c of colorsRgba) {
        try buf.appendSlice(allocator, &.{ c[2], c[1], c[0], c[3] });
    }
    return buf.toOwnedSlice(allocator);
}

/// Builds a `COLR` v0 table mapping a single `baseGid` to `(layerGid, paletteIdx)` layers.
pub fn buildColrV0Table(
    allocator: std.mem.Allocator,
    baseGid: u16,
    layerGids: []const u16,
    paletteIndices: []const u16,
): ([]u8)! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(allocator);

    const nLayers: u16 = @intCast(@min(layerGids.len, paletteIndices.len));
    // Header (14 bytes) + 1 BaseGlyphRecord (6 bytes) = 20 bytes
    try appendU16(allocator, &buf, 0);       // version 0
    try appendU16(allocator, &buf, 1);       // numBaseGlyphRecords
    try appendU32(allocator, &buf, 14);      // baseGlyphRecordsOffset
    try appendU32(allocator, &buf, 20);      // layerRecordsOffset
    try appendU16(allocator, &buf, nLayers); // numLayerRecords

    // BaseGlyphRecord
    try appendU16(allocator, &buf, baseGid);
    try appendU16(allocator, &buf, 0);       // firstLayerIndex
    try appendU16(allocator, &buf, nLayers);

    // LayerRecords
    let i: usize = 0;
    while (i < nLayers) : (i += 1) {
        try appendU16(allocator, &buf, layerGids[i]);
        try appendU16(allocator, &buf, paletteIndices[i]);
    }
    return buf.toOwnedSlice(allocator);
}

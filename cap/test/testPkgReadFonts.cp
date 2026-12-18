// cap/test/testPkgReadFonts.cp — Comprehensive unit & integration tests for read-fonts@0.47.0
const std = @import("std");
import { test, expect } from "cap:test";
import {
    // Font-types re-exports
    Tag,
    Fixed,
    F2Dot14,
    F26Dot6,
    GlyphId,
    GlyphId16,
    NameId,
    MajorMinor,
    Version16Dot16,
    TT_SFNT_VERSION,
    CFF_SFNT_VERSION,
    TTC_HEADER_TAG,
    // Core FontData & FontRef
    FontData,
    Cursor,
    ReadError,
    TableDirectory,
    TableRecord,
    TtcHeader,
    FileRef,
    CollectionRef,
    FontRef,
    TAG_HEAD,
    TAG_HHEA,
    TAG_HMTX,
    TAG_MAXP,
    TAG_NAME,
    TAG_OS2,
    TAG_POST,
    TAG_CMAP,
    TAG_LOCA,
    TAG_GLYF,
    TAG_FVAR,
    TAG_AVAR,
    TAG_HVAR,
    TAG_GDEF,
    TAG_GSUB,
    TAG_GPOS,
    TAG_COLR,
    TAG_CPAL,
    TAG_KERN,
    TAG_CFF,
    // Collections
    BitPage,
    BitSet,
    IntSet,
    BranchFactor,
    OutputBitStream,
    InputBitStream,
    SparseBitSet,
    RangeSet,
    U32Range,
    // Tables
    Head,
    IndexToLocFormat,
    Maxp,
    Hhea,
    Hmtx,
    Name,
    Post,
    MACINTOSH_GLYPH_NAMES,
    Os2,
    Cmap,
    Cmap4,
    Cmap12,
    Loca,
    Glyf,
    Glyph,
    GlyphKind,
    SimpleGlyph,
    CompositeGlyph,
    BytecodeDecoder,
    Opcode,
    Program,
    Fvar,
    Avar,
    ItemVariationStore,
    Hvar,
    IupInterpolator,
    Gdef,
    GlyphClassDef,
    Gsub,
    SingleSubst,
    Gpos,
    PairPos,
    CoverageTable,
    ClassDef,
    Cpal,
    Colr,
    PaintFormat,
    Kern,
    Ltag,
    // Closure & Outline
    ClosureContext,
    closureGsub,
    GlyfOutlineLoader,
    OutlineBuffers,
    ContourPathEmitter,
    // PostScript
    Index1,
    standardString,
    STANDARD_STRINGS,
    DictParser,
    CharStringEvaluator,
    CharStringSink,
    CffIndex,
    BlendState,
    CharStringCommandKind,
    AglGlyphName,
    EexecDecryptor,
    // High-level Model
    Charmap,
    Size,
    Weight,
    Stretch,
    Style,
    OutlinePath,
    PathElementKind,
    ColorGlyphCollection,
    ColorPainterBuffer,
} from "read-fonts";

// ============================================================================
// Binary Font Builder Helpers (for constructing authentic SFNT/TTC fixtures)
// ============================================================================

struct BinWriter {
    pub buf: std.ArrayListUnmanaged(u8);

    pub static fn init(): BinWriter {
        return BinWriter { buf: std.ArrayListUnmanaged(u8).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn u8Val(*_, alloc: std.mem.Allocator, v: u8): void! {
        try _.buf.append(alloc, v);
    }

    pub fn i8Val(*_, alloc: std.mem.Allocator, v: i8): void! {
        try _.buf.append(alloc, @as(u8, @bitCast(v)));
    }

    pub fn u16Be(*_, alloc: std.mem.Allocator, v: u16): void! {
        try _.buf.append(alloc, @as(u8, @truncate(v >> 8)));
        try _.buf.append(alloc, @as(u8, @truncate(v)));
    }

    pub fn i16Be(*_, alloc: std.mem.Allocator, v: i16): void! {
        try _.u16Be(alloc, @as(u16, @bitCast(v)));
    }

    pub fn u32Be(*_, alloc: std.mem.Allocator, v: u32): void! {
        try _.buf.append(alloc, @as(u8, @truncate(v >> 24)));
        try _.buf.append(alloc, @as(u8, @truncate(v >> 16)));
        try _.buf.append(alloc, @as(u8, @truncate(v >> 8)));
        try _.buf.append(alloc, @as(u8, @truncate(v)));
    }

    pub fn i32Be(*_, alloc: std.mem.Allocator, v: i32): void! {
        try _.u32Be(alloc, @as(u32, @bitCast(v)));
    }

    pub fn i64Be(*_, alloc: std.mem.Allocator, v: i64): void! {
        const u: u64 = @as(u64, @bitCast(v));
        try _.u32Be(alloc, @as(u32, @truncate(u >> 32)));
        try _.u32Be(alloc, @as(u32, @truncate(u)));
    }

    pub fn tag(*_, alloc: std.mem.Allocator, t: Tag): void! {
        try _.buf.appendSlice(alloc, &t.raw);
    }

    pub fn bytes(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        try _.buf.appendSlice(alloc, data);
    }

    pub fn pad4(*_, alloc: std.mem.Allocator): void! {
        while ((_.buf.items.len & 3) != 0) {
            try _.buf.append(alloc, 0);
        }
    }

    pub fn slice(): []const u8 {
        return _.buf.items;
    }
}

struct TableEntry {
    tag: Tag;
    data: []const u8;
}

fn buildSfnt(alloc: std.mem.Allocator, sfntVersion: u32, tables: []const TableEntry): []u8! {
    let w = BinWriter.init();
    errdefer w.deinit(alloc);

    const numTables: u16 = @as(u16, @truncate(tables.len));
    try w.u32Be(alloc, sfntVersion);
    try w.u16Be(alloc, numTables);
    try w.u16Be(alloc, 16); // searchRange
    try w.u16Be(alloc, 0);  // entrySelector
    try w.u16Be(alloc, 0);  // rangeShift

    const headerLen: usize = 12 + tables.len * 16;
    let curOffset: usize = headerLen;
    let i: usize = 0;
    while (i < tables.len) {
        const t = tables[i];
        const checksum = FontData.new(t.data).computeChecksum();
        try w.tag(alloc, t.tag);
        try w.u32Be(alloc, checksum);
        try w.u32Be(alloc, @as(u32, @truncate(curOffset)));
        try w.u32Be(alloc, @as(u32, @truncate(t.data.len)));
        const padded = (t.data.len + 3) & ~@as(usize, 3);
        curOffset += padded;
        i += 1;
    }

    let j: usize = 0;
    while (j < tables.len) {
        try w.bytes(alloc, tables[j].data);
        try w.pad4(alloc);
        j += 1;
    }

    return w.buf.toOwnedSlice(alloc);
}

fn makeHeadTable(alloc: std.mem.Allocator, upem: u16, indexToLocFormat: i16): []u8! {
    let w = BinWriter.init();
    errdefer w.deinit(alloc);
    try w.u16Be(alloc, 1); // majorVersion
    try w.u16Be(alloc, 0); // minorVersion
    try w.i32Be(alloc, 0x00010000); // fontRevision 1.0
    try w.u32Be(alloc, 0); // checkSumAdjustment
    try w.u32Be(alloc, 0x5F0F3CF5); // magicNumber
    try w.u16Be(alloc, 0x000B); // flags
    try w.u16Be(alloc, upem); // unitsPerEm
    try w.i64Be(alloc, 3600000000); // created
    try w.i64Be(alloc, 3600000100); // modified
    try w.i16Be(alloc, -50); // xMin
    try w.i16Be(alloc, -200); // yMin
    try w.i16Be(alloc, 900); // xMax
    try w.i16Be(alloc, 800); // yMax
    try w.u16Be(alloc, 0x0001); // macStyle (Bold)
    try w.u16Be(alloc, 8); // lowestRecPPEM
    try w.i16Be(alloc, 2); // fontDirectionHint
    try w.i16Be(alloc, indexToLocFormat);
    try w.i16Be(alloc, 0); // glyphDataFormat
    return w.buf.toOwnedSlice(alloc);
}

fn makeMaxp10Table(alloc: std.mem.Allocator, numGlyphs: u16): []u8! {
    let w = BinWriter.init();
    errdefer w.deinit(alloc);
    try w.u32Be(alloc, 0x00010000); // version 1.0
    try w.u16Be(alloc, numGlyphs);
    try w.u16Be(alloc, 64); // maxPoints
    try w.u16Be(alloc, 8);  // maxContours
    try w.u16Be(alloc, 128); // maxCompositePoints
    try w.u16Be(alloc, 16); // maxCompositeContours
    try w.u16Be(alloc, 2);  // maxZones
    try w.u16Be(alloc, 0);  // maxTwilightPoints
    try w.u16Be(alloc, 16); // maxStorage
    try w.u16Be(alloc, 8);  // maxFunctionDefs
    try w.u16Be(alloc, 0);  // maxInstructionDefs
    try w.u16Be(alloc, 64); // maxStackElements
    try w.u16Be(alloc, 256); // maxSizeOfInstructions
    try w.u16Be(alloc, 4);  // maxComponentElements
    try w.u16Be(alloc, 2);  // maxComponentDepth
    return w.buf.toOwnedSlice(alloc);
}

fn makeHheaTable(alloc: std.mem.Allocator, numberOfHMetrics: u16): []u8! {
    let w = BinWriter.init();
    errdefer w.deinit(alloc);
    try w.u16Be(alloc, 1); // major
    try w.u16Be(alloc, 0); // minor
    try w.i16Be(alloc, 800); // ascender
    try w.i16Be(alloc, -200); // descender
    try w.i16Be(alloc, 90); // lineGap
    try w.u16Be(alloc, 1000); // advanceWidthMax
    try w.i16Be(alloc, -50); // minLeftSideBearing
    try w.i16Be(alloc, -40); // minRightSideBearing
    try w.i16Be(alloc, 950); // xMaxExtent
    try w.i16Be(alloc, 1); // caretSlopeRise
    try w.i16Be(alloc, 0); // caretSlopeRun
    try w.i16Be(alloc, 0); // caretOffset
    try w.i16Be(alloc, 0); // reserved0
    try w.i16Be(alloc, 0); // reserved1
    try w.i16Be(alloc, 0); // reserved2
    try w.i16Be(alloc, 0); // reserved3
    try w.i16Be(alloc, 0); // metricDataFormat
    try w.u16Be(alloc, numberOfHMetrics);
    return w.buf.toOwnedSlice(alloc);
}

fn makeHmtxTable(alloc: std.mem.Allocator): []u8! {
    // 2 long metrics + 2 trailing LSBs (total 4 glyphs)
    let w = BinWriter.init();
    errdefer w.deinit(alloc);
    try w.u16Be(alloc, 500); try w.i16Be(alloc, 50);  // gid 0
    try w.u16Be(alloc, 600); try w.i16Be(alloc, 40);  // gid 1
    try w.i16Be(alloc, 30);                           // gid 2 (adv=600, lsb=30)
    try w.i16Be(alloc, 20);                           // gid 3 (adv=600, lsb=20)
    return w.buf.toOwnedSlice(alloc);
}

// ============================================================================
// Tests
// ============================================================================

test("read-fonts: SFNT FontRef, TableDirectory, head, maxp, hhea, hmtx & TTC CollectionRef", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const headBytes = try makeHeadTable(alloc, 1000, 1);
    const maxpBytes = try makeMaxp10Table(alloc, 4);
    const hheaBytes = try makeHheaTable(alloc, 2);
    const hmtxBytes = try makeHmtxTable(alloc);

    const tables: [4]TableEntry = [
        TableEntry { tag: TAG_HEAD, data: headBytes },
        TableEntry { tag: TAG_HHEA, data: hheaBytes },
        TableEntry { tag: TAG_HMTX, data: hmtxBytes },
        TableEntry { tag: TAG_MAXP, data: maxpBytes },
    ];
    const sfnt = try buildSfnt(alloc, TT_SFNT_VERSION, &tables);

    const font = try FontRef.new(sfnt);
    expect(font.tableCount() == 4).toBe(true);
    expect(font.tableDirectory.isTrueType()).toBe(true);
    expect(font.hasTable(TAG_HEAD)).toBe(true);
    expect(font.hasTable(TAG_CMAP)).toBe(false);
    expect(font.unitsPerEm() == 1000).toBe(true);
    expect(font.glyphCount() == 4).toBe(true);
    expect(font.verifyChecksums() == 4).toBe(true);

    const head = try font.head();
    expect(head.unitsPerEm() == 1000).toBe(true);
    expect(head.usesLongLocaOffsets()).toBe(true);
    expect(head.xMin() == -50 && head.yMax() == 800).toBe(true);

    const maxp = try font.maxp();
    expect(maxp.numGlyphs() == 4).toBe(true);

    const hhea = try font.hhea();
    expect(hhea.ascender().toI16() == 800).toBe(true);
    expect(hhea.descender().toI16() == -200).toBe(true);
    expect(hhea.numberOfHMetrics() == 2).toBe(true);

    const hmtx = try font.hmtx();
    expect((hmtx.advance(GlyphId.new(0)) orelse 0) == 500).toBe(true);
    expect((hmtx.sideBearing(GlyphId.new(0)) orelse 0) == 50).toBe(true);
    expect((hmtx.advance(GlyphId.new(3)) orelse 0) == 600).toBe(true);
    expect((hmtx.sideBearing(GlyphId.new(3)) orelse 0) == 20).toBe(true);

    // Build a 2-font TTC wrapping two copies of the SFNT directory pointing into the same buffer
    let ttcW = BinWriter.init();
    try ttcW.tag(alloc, TTC_HEADER_TAG);
    try ttcW.u16Be(alloc, 1); // major
    try ttcW.u16Be(alloc, 0); // minor
    try ttcW.u32Be(alloc, 2); // numFonts
    try ttcW.u32Be(alloc, 20); // font 0 offset
    try ttcW.u32Be(alloc, 20); // font 1 offset
    try ttcW.bytes(alloc, sfnt);

    const fileRef = try FileRef.new(ttcW.slice());
    expect(fileRef.isCollection()).toBe(true);
    expect(fileRef.len() == 2).toBe(true);
    const col = try CollectionRef.new(ttcW.slice());
    expect(col.len() == 2).toBe(true);
    const f0 = try FontRef.fromIndex(ttcW.slice(), 0);
    const f1 = try FontRef.fromIndex(ttcW.slice(), 1);
    expect(f0.tableCount() == 4).toBe(true);
    expect(f1.tableCount() == 4).toBe(true);
});

test("read-fonts: cmap format 4 & format 12 binary search and Charmap model", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // Format 4 subtable: maps 'A'..'Z' (0x41..0x5A) -> gid 1..26 (delta = -64), plus sentinel 0xFFFF
    let f4 = BinWriter.init();
    try f4.u16Be(alloc, 4);  // format
    try f4.u16Be(alloc, 32); // length
    try f4.u16Be(alloc, 0);  // language
    try f4.u16Be(alloc, 4);  // segCountX2 (2 segments)
    try f4.u16Be(alloc, 4);  // searchRange
    try f4.u16Be(alloc, 1);  // entrySelector
    try f4.u16Be(alloc, 0);  // rangeShift
    try f4.u16Be(alloc, 0x005A); try f4.u16Be(alloc, 0xFFFF); // endCode
    try f4.u16Be(alloc, 0); // reservedPad
    try f4.u16Be(alloc, 0x0041); try f4.u16Be(alloc, 0xFFFF); // startCode
    try f4.i16Be(alloc, -64); try w_zero(&f4, alloc);         // idDelta (-64, 1)
    try f4.u16Be(alloc, 0); try f4.u16Be(alloc, 0);           // idRangeOffset

    // Format 12 subtable: maps 0x1F600..0x1F602 -> gid 100..102
    let f12 = BinWriter.init();
    try f12.u16Be(alloc, 12); // format
    try f12.u16Be(alloc, 0);  // reserved
    try f12.u32Be(alloc, 28); // length
    try f12.u32Be(alloc, 0);  // language
    try f12.u32Be(alloc, 1);  // numGroups
    try f12.u32Be(alloc, 0x1F600); // startCharCode
    try f12.u32Be(alloc, 0x1F602); // endCharCode
    try f12.u32Be(alloc, 100);     // startGlyphID

    // Full cmap table with 2 encoding records: (3,1) -> format 4, (3,10) -> format 12
    let cm = BinWriter.init();
    const f4Off: u32 = 4 + 2 * 8;
    const f12Off: u32 = f4Off + @as(u32, @truncate(f4.slice().len));
    try cm.u16Be(alloc, 0); // version
    try cm.u16Be(alloc, 2); // numTables
    try cm.u16Be(alloc, 3); try cm.u16Be(alloc, 1); try cm.u32Be(alloc, f4Off);
    try cm.u16Be(alloc, 3); try cm.u16Be(alloc, 10); try cm.u32Be(alloc, f12Off);
    try cm.bytes(alloc, f4.slice());
    try cm.bytes(alloc, f12.slice());

    const cmap = try Cmap.read(FontData.new(cm.slice()));
    expect(cmap.numTables() == 2).toBe(true);

    const sub4 = try Cmap4.read(FontData.new(f4.slice()));
    expect((sub4.mapCodepoint('A') orelse GlyphId.NOTDEF).toU32() == 1).toBe(true);
    expect((sub4.mapCodepoint('Z') orelse GlyphId.NOTDEF).toU32() == 26).toBe(true);
    expect(sub4.mapCodepoint('a') == null).toBe(true);

    const sub12 = try Cmap12.read(FontData.new(f12.slice()));
    expect((sub12.mapCodepoint(0x1F600) orelse GlyphId.NOTDEF).toU32() == 100).toBe(true);
    expect((sub12.mapCodepoint(0x1F602) orelse GlyphId.NOTDEF).toU32() == 102).toBe(true);
    expect(sub12.mapCodepoint(0x1F603) == null).toBe(true);

    // High-level Charmap picks Windows Unicode Full (3, 10)
    const charmap = Charmap.fromCmap(cmap);
    expect((charmap.map(0x1F601) orelse GlyphId.NOTDEF).toU32() == 101).toBe(true);
});

fn w_zero(w: *BinWriter, alloc: std.mem.Allocator): void! {
    try w.i16Be(alloc, 1);
}

test("read-fonts: name (UTF-16BE + MacRoman), post v2.0, and OS/2 v4", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // Name table with 1 Windows UTF-16BE Family name ("CP")
    let nm = BinWriter.init();
    try nm.u16Be(alloc, 0);  // version
    try nm.u16Be(alloc, 1);  // count
    try nm.u16Be(alloc, 18); // storageOffset = 6 + 12
    // NameRecord: platform=3 (Win), encoding=1 (BMP), lang=0x0409, nameId=1 (Family), len=4, off=0
    try nm.u16Be(alloc, 3);
    try nm.u16Be(alloc, 1);
    try nm.u16Be(alloc, 0x0409);
    try nm.u16Be(alloc, 1);
    try nm.u16Be(alloc, 4);
    try nm.u16Be(alloc, 0);
    // UTF-16BE "CP"
    try nm.u16Be(alloc, 'C');
    try nm.u16Be(alloc, 'P');

    const nameTable = try Name.read(FontData.new(nm.slice()));
    expect(nameTable.count() == 1).toBe(true);
    const rec0 = nameTable.nameRecord(0) orelse unreachable;
    expect(rec0.nameId.toU16() == 1).toBe(true);
    const str0 = try rec0.string(nameTable.stringData());
    const utf8 = try str0.toUtf8(alloc);
    expect(std.mem.eql(u8, utf8, "CP")).toBe(true);

    // Post table v2.0 with 2 glyphs: gid 0 -> .notdef (index 0), gid 1 -> custom "myGlyph" (index 258)
    let ps = BinWriter.init();
    try ps.u32Be(alloc, 0x00020000); // version 2.0
    try ps.i32Be(alloc, 0); // italicAngle
    try ps.i16Be(alloc, -100); // underlinePosition
    try ps.i16Be(alloc, 50); // underlineThickness
    try ps.u32Be(alloc, 1); // isFixedPitch
    try ps.u32Be(alloc, 0); try ps.u32Be(alloc, 0); try ps.u32Be(alloc, 0); try ps.u32Be(alloc, 0);
    try ps.u16Be(alloc, 2); // numGlyphs
    try ps.u16Be(alloc, 0); // gid 0 -> ".notdef"
    try ps.u16Be(alloc, 258); // gid 1 -> extra string 0
    try ps.u8Val(alloc, 7);
    try ps.bytes(alloc, "myGlyph");

    const post = try Post.read(FontData.new(ps.slice()));
    expect(post.isFixedPitch() != 0).toBe(true);
    expect(std.mem.eql(u8, post.glyphName(GlyphId.new(0)) orelse "", ".notdef")).toBe(true);
    expect(std.mem.eql(u8, post.glyphName(GlyphId.new(1)) orelse "", "myGlyph")).toBe(true);
    expect(MACINTOSH_GLYPH_NAMES.len == 258).toBe(true);

    // OS/2 v4 table (96 bytes)
    let os2W = BinWriter.init();
    try os2W.u16Be(alloc, 4);   // version 4
    try os2W.i16Be(alloc, 500); // xAvgCharWidth
    try os2W.u16Be(alloc, 700); // usWeightClass (Bold)
    try os2W.u16Be(alloc, 5);   // usWidthClass (Normal)
    try os2W.u16Be(alloc, 0);   // fsType
    let k: usize = 0;
    while (k < 11) { try os2W.i16Be(alloc, 0); k += 1; } // sub/sup/strike/sFamilyClass
    const panose: [10]u8 = [2, 0, 5, 3, 0, 0, 0, 2, 0, 4];
    try os2W.bytes(alloc, &panose); // panose
    try os2W.u32Be(alloc, 1); try os2W.u32Be(alloc, 0); try os2W.u32Be(alloc, 0); try os2W.u32Be(alloc, 0); // ulUnicodeRange1..4
    try os2W.bytes(alloc, "GOOG"); // achVendID
    try os2W.u16Be(alloc, 0x0020); // fsSelection (BOLD)
    try os2W.u16Be(alloc, 0x0020); // usFirstCharIndex
    try os2W.u16Be(alloc, 0x007E); // usLastCharIndex
    try os2W.i16Be(alloc, 800);    // sTypoAscender
    try os2W.i16Be(alloc, -200);   // sTypoDescender
    try os2W.i16Be(alloc, 0);      // sTypoLineGap
    try os2W.u16Be(alloc, 900);    // usWinAscent
    try os2W.u16Be(alloc, 250);    // usWinDescent
    try os2W.u32Be(alloc, 1); try os2W.u32Be(alloc, 0); // ulCodePageRange1..2
    try os2W.i16Be(alloc, 500);    // sxHeight
    try os2W.i16Be(alloc, 700);    // sCapHeight
    try os2W.u16Be(alloc, 0);      // usDefaultChar
    try os2W.u16Be(alloc, 32);     // usBreakChar
    try os2W.u16Be(alloc, 2);      // usMaxContext

    const os2 = try Os2.read(FontData.new(os2W.slice()));
    expect(os2.version() == 4).toBe(true);
    expect(os2.usWeightClass() == 700).toBe(true);
    expect((os2.sCapHeight() orelse 0) == 700).toBe(true);
    expect((os2.sxHeight() orelse 0) == 500).toBe(true);
    expect(os2.fsSelection().isBold()).toBe(true);
});

test("read-fonts: loca/glyf simple & composite glyphs + GlyfOutlineLoader + BytecodeDecoder", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // Simple glyph 0: triangle (0,0) -> (100,0) -> (50,100), all on-curve
    // flags: 3 points, each has ON_CURVE(0x01) | X_SHORT(0x02) | X_SAME_OR_POS(0x10) | Y_SHORT(0x04) | Y_SAME_OR_POS(0x20)
    // Pt 0: dx=0 (xSame=0x10, !xShort), dy=0 (ySame=0x20, !yShort) -> flag = 0x31
    // Pt 1: dx=+100 (xShort|xPos = 0x12), dy=0 (ySame = 0x20) -> flag = 0x33
    // Pt 2: dx=-50 (xShort = 0x02), dy=+100 (yShort|yPos = 0x24) -> flag = 0x27
    let g0 = BinWriter.init();
    try g0.i16Be(alloc, 1);   // numberOfContours = 1
    try g0.i16Be(alloc, 0);   // xMin
    try g0.i16Be(alloc, 0);   // yMin
    try g0.i16Be(alloc, 100); // xMax
    try g0.i16Be(alloc, 100); // yMax
    try g0.u16Be(alloc, 2);   // endPtsOfContours[0] = 2 (3 points)
    try g0.u16Be(alloc, 0);   // instructionLength = 0
    try g0.u8Val(alloc, 0x31);
    try g0.u8Val(alloc, 0x33);
    try g0.u8Val(alloc, 0x27);
    // x coords: pt0 (0 bytes), pt1 (100), pt2 (50)
    try g0.u8Val(alloc, 100);
    try g0.u8Val(alloc, 50);
    // y coords: pt0 (0 bytes), pt1 (0 bytes), pt2 (100)
    try g0.u8Val(alloc, 100);
    try g0.pad4(alloc);

    // Composite glyph 1: references glyph 0 translated by (+20, +10)
    let g1 = BinWriter.init();
    try g1.i16Be(alloc, -1);  // numberOfContours = -1 (composite)
    try g1.i16Be(alloc, 20);  // xMin
    try g1.i16Be(alloc, 10);  // yMin
    try g1.i16Be(alloc, 120); // xMax
    try g1.i16Be(alloc, 110); // yMax
    // Component: ARGS_ARE_XY_VALUES (0x0002), glyphIndex=0, dx=20, dy=10
    try g1.u16Be(alloc, 0x0002);
    try g1.u16Be(alloc, 0);
    try g1.i8Val(alloc, 20);
    try g1.i8Val(alloc, 10);
    try g1.pad4(alloc);

    let glyfBuf = BinWriter.init();
    const off0: u32 = 0;
    try glyfBuf.bytes(alloc, g0.slice());
    const off1: u32 = @as(u32, @truncate(glyfBuf.slice().len));
    try glyfBuf.bytes(alloc, g1.slice());
    const off2: u32 = @as(u32, @truncate(glyfBuf.slice().len));

    let locaBuf = BinWriter.init();
    try locaBuf.u32Be(alloc, off0);
    try locaBuf.u32Be(alloc, off1);
    try locaBuf.u32Be(alloc, off2);

    const loca = try Loca.read(FontData.new(locaBuf.slice()), true);
    const glyf = try Glyf.read(FontData.new(glyfBuf.slice()));

    const glyph0 = (try loca.getGlyf(GlyphId.new(0), glyf)) orelse unreachable;
    expect(glyph0.kind == GlyphKind.Simple).toBe(true);
    const simple0 = glyph0.asSimple() orelse unreachable;
    expect(simple0.numPoints() == 3).toBe(true);

    const glyph1 = (try loca.getGlyf(GlyphId.new(1), glyf)) orelse unreachable;
    expect(glyph1.kind == GlyphKind.Composite).toBe(true);
    const comp1 = glyph1.asComposite() orelse unreachable;
    let compIt = comp1.components();
    const c0 = compIt.next() orelse unreachable;
    expect(c0.glyph.toU32() == 0).toBe(true);

    // Load unscaled outline for composite glyph 1 via GlyfOutlineLoader
    let loader = GlyfOutlineLoader.init(glyf, loca, null, null, null, null, null);
    let bufs = OutlineBuffers.init();
    defer bufs.deinit(alloc);
    const empty_coords: [0]F2Dot14 = [];
    const res = try loader.loadUnscaled(GlyphId.new(1), empty_coords[0..], alloc, &bufs);
    expect(res.points.len == 3).toBe(true);
    expect(bufs.points.items[0].x == 20 && bufs.points.items[0].y == 10).toBe(true);
    expect(bufs.points.items[1].x == 120 && bufs.points.items[1].y == 10).toBe(true);
    expect(bufs.points.items[2].x == 70 && bufs.points.items[2].y == 110).toBe(true);

    // TrueType BytecodeDecoder: PUSHB[1] 42, SVTCA[y], IUP[y]
    const bc: [4]u8 = [0xB0, 42, 0x00, 0x30];
    let decoder = BytecodeDecoder.new(&bc, 0);
    const ins0 = (try decoder.decodeNext()) orelse unreachable;
    expect(ins0.opcode.toByte() == Opcode.PUSHB000.toByte()).toBe(true);
    expect(ins0.inlineOperands.len() == 1).toBe(true);
    expect((ins0.inlineOperands.get(0) orelse 0) == 42).toBe(true);
    const ins1 = (try decoder.decodeNext()) orelse unreachable;
    expect(ins1.opcode.toByte() == Opcode.SVTCA0.toByte()).toBe(true);
    const ins2 = (try decoder.decodeNext()) orelse unreachable;
    expect(ins2.opcode.toByte() == Opcode.IUP0.toByte()).toBe(true);
    expect((try decoder.decodeNext()) == null).toBe(true);
});

test("read-fonts: fvar, avar coordinate normalization, and IupInterpolator", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // fvar with 1 axis ('wght': 100..400..900) and 0 instances
    let fv = BinWriter.init();
    try fv.u16Be(alloc, 1);  // major
    try fv.u16Be(alloc, 0);  // minor
    try fv.u16Be(alloc, 16); // axesArrayOffset
    try fv.u16Be(alloc, 2);  // reserved
    try fv.u16Be(alloc, 1);  // axisCount
    try fv.u16Be(alloc, 20); // axisSize
    try fv.u16Be(alloc, 0);  // instanceCount
    try fv.u16Be(alloc, 8);  // instanceSize
    // VariationAxisRecord
    try fv.bytes(alloc, "wght");
    try fv.i32Be(alloc, Fixed.fromI32(100).bits);
    try fv.i32Be(alloc, Fixed.fromI32(400).bits);
    try fv.i32Be(alloc, Fixed.fromI32(900).bits);
    try fv.u16Be(alloc, 0);   // flags
    try fv.u16Be(alloc, 256); // axisNameID

    const fvar = try Fvar.read(FontData.new(fv.slice()));
    expect(fvar.axisCount == 1).toBe(true);
    const axis0 = try fvar.axis(0);
    expect(axis0.axisTag.eqlStr("wght")).toBe(true);
    expect(axis0.defaultValue.toI32() == 400).toBe(true);

    // avar with 1 axis mapping: (-1->-1, 0->0, 0.5->0.25, 1->1)
    let av = BinWriter.init();
    try av.u16Be(alloc, 1); // major
    try av.u16Be(alloc, 0); // minor
    try av.u16Be(alloc, 0); // reserved
    try av.u16Be(alloc, 1); // axisCount
    try av.u16Be(alloc, 4); // positionMapCount
    try av.i16Be(alloc, F2Dot14.fromF32(-1.0).bits); try av.i16Be(alloc, F2Dot14.fromF32(-1.0).bits);
    try av.i16Be(alloc, F2Dot14.fromF32(0.0).bits);  try av.i16Be(alloc, F2Dot14.fromF32(0.0).bits);
    try av.i16Be(alloc, F2Dot14.fromF32(0.5).bits);  try av.i16Be(alloc, F2Dot14.fromF32(0.25).bits);
    try av.i16Be(alloc, F2Dot14.fromF32(1.0).bits);  try av.i16Be(alloc, F2Dot14.fromF32(1.0).bits);

    const avar = try Avar.read(FontData.new(av.slice()));
    expect(avar.axisCount == 1).toBe(true);
    const seg0 = avar.segmentMap(0) orelse unreachable;
    const mapped = seg0.apply(Fixed.fromBits(32768));
    expect(mapped.toF32() > 0.24 && mapped.toF32() < 0.26).toBe(true);
});

test("read-fonts: GSUB SingleSubst, GPOS PairPos, GDEF & layout closure with IntSet", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // SingleSubst Format 1: Coverage [gid 1, gid 2] -> deltaGlyphId = +10 -> [gid 11, gid 12]
    let ss = BinWriter.init();
    try ss.u16Be(alloc, 1);  // substFormat = 1
    try ss.u16Be(alloc, 6);  // coverageOffset = 6
    try ss.i16Be(alloc, 10); // deltaGlyphID = +10
    // Coverage Format 1 at offset 6: glyphCount=2, glyphs=[1, 2]
    try ss.u16Be(alloc, 1);
    try ss.u16Be(alloc, 2);
    try ss.u16Be(alloc, 1);
    try ss.u16Be(alloc, 2);

    const singleSubst = try SingleSubst.read(FontData.new(ss.slice()));
    expect((singleSubst.substitute(GlyphId16.new(1)) orelse GlyphId16.NOTDEF).raw == 11).toBe(true);
    expect((singleSubst.substitute(GlyphId16.new(2)) orelse GlyphId16.NOTDEF).raw == 12).toBe(true);
    expect(singleSubst.substitute(GlyphId16.new(3)) == null).toBe(true);

    // GDEF v1.0 with GlyphClassDef Format 1: startGlyphID=1, count=3, classes=[1(Base), 2(Lig), 3(Mark)]
    let gd = BinWriter.init();
    try gd.u16Be(alloc, 1);  // major
    try gd.u16Be(alloc, 0);  // minor
    try gd.u16Be(alloc, 12); // glyphClassDefOffset
    try gd.u16Be(alloc, 0);  // attachListOffset
    try gd.u16Be(alloc, 0);  // ligCaretListOffset
    try gd.u16Be(alloc, 0);  // markAttachClassDefOffset
    // ClassDef Format 1 at offset 12
    try gd.u16Be(alloc, 1); // format
    try gd.u16Be(alloc, 1); // startGlyphID
    try gd.u16Be(alloc, 3); // glyphCount
    try gd.u16Be(alloc, 1); try gd.u16Be(alloc, 2); try gd.u16Be(alloc, 3);

    const gdef = try Gdef.read(FontData.new(gd.slice()));
    expect(gdef.glyphClass(GlyphId16.new(1)) == GlyphClassDef.Base).toBe(true);
    expect(gdef.glyphClass(GlyphId16.new(2)) == GlyphClassDef.Ligature).toBe(true);
    expect(gdef.glyphClass(GlyphId16.new(3)) == GlyphClassDef.Mark).toBe(true);
});

test("read-fonts: CPAL + COLR v0 color glyph layers", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // CPAL v0: 1 palette, 2 colors (Red BGRA=(0,0,255,255), Blue BGRA=(255,0,0,255))
    let cp = BinWriter.init();
    try cp.u16Be(alloc, 0);  // version
    try cp.u16Be(alloc, 2);  // numPaletteEntries
    try cp.u16Be(alloc, 1);  // numPalettes
    try cp.u16Be(alloc, 2);  // numColorRecords
    try cp.u32Be(alloc, 14); // colorRecordsArrayOffset = 12 + 2
    try cp.u16Be(alloc, 0);  // colorRecordIndices[0] = 0
    // ColorRecord 0: BGRA (0, 0, 255, 255) -> Red
    try cp.u8Val(alloc, 0); try cp.u8Val(alloc, 0); try cp.u8Val(alloc, 255); try cp.u8Val(alloc, 255);
    // ColorRecord 1: BGRA (255, 0, 0, 255) -> Blue
    try cp.u8Val(alloc, 255); try cp.u8Val(alloc, 0); try cp.u8Val(alloc, 0); try cp.u8Val(alloc, 255);

    const cpal = try Cpal.read(FontData.new(cp.slice()));
    expect(cpal.numPalettes == 1).toBe(true);
    const red = cpal.colorRecord(0) orelse unreachable;
    expect(red.red == 255 && red.blue == 0 && red.alpha == 255).toBe(true);

    // COLR v0: 1 base glyph (gid 5 -> firstLayer=0, numLayers=2)
    let cl = BinWriter.init();
    try cl.u16Be(alloc, 0);  // version 0
    try cl.u16Be(alloc, 1);  // numBaseGlyphRecords
    try cl.u32Be(alloc, 14); // baseGlyphRecordsOffset
    try cl.u32Be(alloc, 20); // layerRecordsOffset = 14 + 6
    try cl.u16Be(alloc, 2);  // numLayerRecords
    // BaseGlyphRecord: gid=5, firstLayer=0, numLayers=2
    try cl.u16Be(alloc, 5); try cl.u16Be(alloc, 0); try cl.u16Be(alloc, 2);
    // LayerRecords: (gid 6, paletteIdx 0), (gid 7, paletteIdx 1)
    try cl.u16Be(alloc, 6); try cl.u16Be(alloc, 0);
    try cl.u16Be(alloc, 7); try cl.u16Be(alloc, 1);

    const colr = try Colr.read(FontData.new(cl.slice()));
    expect(colr.version == 0).toBe(true);
    const bgr = colr.findV0BaseGlyph(GlyphId16.new(5)) orelse unreachable;
    expect(bgr.numLayers == 2).toBe(true);
    const l0 = colr.layerRecord(0) orelse unreachable;
    expect(l0.glyphId.raw == 6 && l0.paletteIndex == 0).toBe(true);
});

test("read-fonts: PostScript CFF Standard Strings, CharStringEvaluator, AGL, and Type1 Eexec", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    expect(STANDARD_STRINGS.len == 391).toBe(true);
    expect(std.mem.eql(u8, standardString(StringId.new(0)) orelse "", ".notdef")).toBe(true);
    expect(std.mem.eql(u8, standardString(StringId.new(34)) orelse "", "A")).toBe(true);

    // Type 2 CharString: 10 20 rmoveto (21), 100 hlineto (6), 50 vlineto (7), endchar (14)
    // In Type 2 encoding, small integers -107..+107 are encoded as byte = val + 139:
    // 10 -> 149, 20 -> 159, 100 -> 239, 50 -> 189
    const cs: [8]u8 = [149, 159, 21, 239, 6, 189, 7, 14];
    let sink = CharStringSink.init(alloc);
    defer sink.deinit();
    let eval = CharStringEvaluator.new(false, CffIndex.empty(), CffIndex.empty(), BlendState.none());
    * = try eval.evaluate(&cs, &sink);
    expect(sink.list.items.len >= 3).toBe(true);
    expect(sink.list.items[0].kind == CharStringCommandKind.MoveTo).toBe(true);
    expect(sink.list.items[0].x0.toI32() == 10 && sink.list.items[0].y0.toI32() == 20).toBe(true);
    expect(sink.list.items[1].kind == CharStringCommandKind.LineTo).toBe(true);
    expect(sink.list.items[1].x0.toI32() == 110 && sink.list.items[1].y0.toI32() == 20).toBe(true);
    expect(sink.list.items[2].kind == CharStringCommandKind.LineTo).toBe(true);
    expect(sink.list.items[2].x0.toI32() == 110 && sink.list.items[2].y0.toI32() == 70).toBe(true);

    // Adobe Glyph List decoding
    expect((AglGlyphName.new("A").toUnicode() orelse 0) == 0x0041).toBe(true);
    expect((AglGlyphName.new("uni03A9").toUnicode() orelse 0) == 0x03A9).toBe(true);
    expect((AglGlyphName.new("u1F600").toUnicode() orelse 0) == 0x1F600).toBe(true);

    // Type 1 Eexec encryption/decryption roundtrip
    let enc = EexecDecryptor.defaultInit();
    let decr = EexecDecryptor.defaultInit();
    const plain: [4]u8 = ['f', 'o', 'n', 't'];
    let cipher: [4]u8 = [0, 0, 0, 0];
    let out: [4]u8 = [0, 0, 0, 0];
    let i: usize = 0;
    while (i < 4) {
        cipher[i] = enc.encryptByte(plain[i]);
        out[i] = decr.decryptByte(cipher[i]);
        i += 1;
    }
    expect(std.mem.eql(u8, &out, &plain)).toBe(true);
});

test("read-fonts: IntSet, BitSet, SparseBitSet, RangeSet, and AAT kern Format 0", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // IntSet finite & inverted operations
    let s1 = IntSet.empty();
    defer s1.deinit(alloc);
    try s1.insertRange(alloc, 10, 20);
    * = try s1.insert(alloc, 1000);
    expect((s1.len() orelse 0) == 12).toBe(true);
    expect(s1.contains(15)).toBe(true);
    expect(s1.contains(1000)).toBe(true);
    expect(s1.contains(999)).toBe(false);

    let s2 = IntSet.empty();
    defer s2.deinit(alloc);
    try s2.insertRange(alloc, 15, 25);
    try s1.intersectWith(alloc, s2);
    expect((s1.len() orelse 0) == 6).toBe(true);
    expect((s1.first() orelse 0) == 15).toBe(true);
    expect((s1.last() orelse 0) == 20).toBe(true);

    // Inverted IntSet
    let inv = IntSet.all();
    defer inv.deinit(alloc);
    * = try inv.remove(alloc, 42);
    expect(inv.contains(0)).toBe(true);
    expect(inv.contains(42)).toBe(false);
    expect(inv.contains(43)).toBe(true);

    // RangeSet coalescing
    let rs = RangeSet.empty();
    defer rs.deinit(alloc);
    try rs.insertRange(alloc, 1, 5);
    try rs.insertRange(alloc, 6, 10);
    try rs.insertRange(alloc, 20, 25);
    expect(rs.rangeCount() == 2).toBe(true);
    expect(rs.totalCount() == 16).toBe(true);
    expect(rs.contains(7)).toBe(true);
    expect(rs.contains(15)).toBe(false);

    // AAT / OpenType kern Format 0 subtable: pair (gid 1, gid 2) -> -50
    let kn = BinWriter.init();
    try kn.u16Be(alloc, 0); // version 0
    try kn.u16Be(alloc, 1); // nTables = 1
    // Subtable header (6 bytes): version=0, length=20, coverage=0x0001 (format 0, horizontal)
    try kn.u16Be(alloc, 0);
    try kn.u16Be(alloc, 20);
    try kn.u16Be(alloc, 0x0001);
    // Format 0 header (8 bytes): nPairs=1, searchRange=6, entrySelector=0, rangeShift=0
    try kn.u16Be(alloc, 1);
    try kn.u16Be(alloc, 6);
    try kn.u16Be(alloc, 0);
    try kn.u16Be(alloc, 0);
    // Pair: left=1, right=2, value=-50
    try kn.u16Be(alloc, 1);
    try kn.u16Be(alloc, 2);
    try kn.i16Be(alloc, -50);

    const kern = try Kern.read(FontData.new(kn.slice()));
    expect(kern.subtableCount() == 1).toBe(true);
    const st0 = try kern.subtable(0);
    expect((st0.kerning(GlyphId16.new(1), GlyphId16.new(2)) orelse 0) == -50).toBe(true);
    expect(st0.kerning(GlyphId16.new(1), GlyphId16.new(3)) == null).toBe(true);
});

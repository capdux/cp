// Comprehensive unit tests for pure-CP `fontkit@3.0.0` package.

const std = @import("std");
import { compressZlib } from "cap:deflate";
import {
    DecodeStream,
    EncodeStream,
    decodeBase64,
    encodeBase64,
    computeTableChecksum,
    utf8ToCodePoints,
    BBox,
    Point,
    Path,
    TTFGlyphEncoder,
    SerializedTable,
    assembleSfnt,
    TTFFont,
    TTFSubset,
    TrueTypeCollection,
    WOFFFont,
    WOFF2Font,
    FontFormatKind,
    detectFormat,
    create,
    getEncoding,
    getStandardGlyphName,
    getCffStandardString,
    mapOTToAAT,
    mapAATToOT,
    scriptForCodePoint,
    directionForScript,
    chooseShaper,
    ShaperKind,
    GlyphInfo,
    ArabicShaper,
    ARABIC_INIT,
    ARABIC_MEDI,
    ARABIC_FINA,
    ARABIC_ISOL,
    composeHebrewPair,
    HebrewShaper,
    decomposeHangulSyllable,
    composeHangulSyllable,
    HangulShaper,
    ThaiShaper,
    thaiPuaMap,
    THAI_SD,
    IndicShaper,
    MyanmarShaper,
    lookupMyanmarCategory,
    UniversalShaper,
} from "fontkit";

/// Build a valid synthetic TrueType SFNT font with 3 glyphs (.notdef, 'A', 'V'),
/// cmap format 4, simple triangle outline for 'A', name table, kern pair ('A','V' -> -80),
/// and fvar weight axis.
fn buildSyntheticTTF(allocator: std.mem.Allocator): ![]u8 {
    // 1. head (54 bytes, indexToLocFormat = 1)
    let head = EncodeStream.init(allocator);
    defer head.deinit();
    try head.writeI32(0x00010000);
    try head.writeI32(0x00010000);
    try head.writeU32(0);
    try head.writeU32(0x5F0F3CF5);
    try head.writeU16(0);
    try head.writeU16(1000); // unitsPerEm
    try head.writeI32(0);
    try head.writeI32(0);
    try head.writeI32(0);
    try head.writeI32(0);
    try head.writeI16(0);
    try head.writeI16(-200);
    try head.writeI16(800);
    try head.writeI16(800);
    try head.writeU16(0);
    try head.writeU16(8);
    try head.writeI16(2);
    try head.writeI16(1); // long loca
    try head.writeI16(0);

    // 2. hhea (36 bytes)
    let hhea = EncodeStream.init(allocator);
    defer hhea.deinit();
    try hhea.writeI32(0x00010000);
    try hhea.writeI16(800);  // ascent
    try hhea.writeI16(-200); // descent
    try hhea.writeI16(100);  // lineGap
    try hhea.writeU16(700);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(700);
    try hhea.writeI16(1);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeI16(0);
    try hhea.writeU16(3); // numberOfMetrics

    // 3. maxp (32 bytes, 3 glyphs)
    let maxp = EncodeStream.init(allocator);
    defer maxp.deinit();
    try maxp.writeI32(0x00010000);
    try maxp.writeU16(3); // numGlyphs
    try maxp.writeU16(4);
    try maxp.writeU16(1);
    let k: usize = 0;
    while (k < 11) {
        try maxp.writeU16(0);
        k += 1;
    }

    // 4. hmtx (3 metrics)
    let hmtx = EncodeStream.init(allocator);
    defer hmtx.deinit();
    try hmtx.writeU16(500);
    try hmtx.writeI16(0);
    try hmtx.writeU16(650); // 'A'
    try hmtx.writeI16(20);
    try hmtx.writeU16(620); // 'V'
    try hmtx.writeI16(15);

    // 5. glyf + loca: glyph 0 empty, glyph 1 ('A') triangle, glyph 2 ('V') empty
    const pts: [3]Point = [
        Point.init(true, false, 0.0, 0.0),
        Point.init(true, false, 300.0, 700.0),
        Point.init(true, true, 600.0, 0.0),
    ];
    const glyphABytes = try TTFGlyphEncoder.encodeSimpleGlyph(allocator, 0, 0, 600, 700, &pts);
    defer allocator.free(glyphABytes);

    let loca = EncodeStream.init(allocator);
    defer loca.deinit();
    try loca.writeU32(0); // gid 0 start
    try loca.writeU32(0); // gid 1 start
    try loca.writeU32(@as(u32, @intCast(glyphABytes.len))); // gid 2 start
    try loca.writeU32(@as(u32, @intCast(glyphABytes.len))); // end

    // 6. cmap format 4 mapping 'A'(65)->1, 'V'(86)->2
    let cmap = EncodeStream.init(allocator);
    defer cmap.deinit();
    try cmap.writeU16(0);  // version
    try cmap.writeU16(1);  // numSubtables
    try cmap.writeU16(3);  // Windows
    try cmap.writeU16(1);  // Unicode BMP
    try cmap.writeU32(12); // subtable offset
    // Format 4 header (3 segments: 'A', 'V', sentinel 0xFFFF)
    try cmap.writeU16(4);  // format
    try cmap.writeU16(40); // length
    try cmap.writeU16(0);  // language
    try cmap.writeU16(6);  // segCountX2 = 3*2
    try cmap.writeU16(4);  // searchRange
    try cmap.writeU16(1);  // entrySelector
    try cmap.writeU16(2);  // rangeShift
    // endCodes
    try cmap.writeU16(65);
    try cmap.writeU16(86);
    try cmap.writeU16(0xFFFF);
    try cmap.writeU16(0); // reservedPad
    // startCodes
    try cmap.writeU16(65);
    try cmap.writeU16(86);
    try cmap.writeU16(0xFFFF);
    // idDeltas
    try cmap.writeI16(-64); // 65 - 64 = 1
    try cmap.writeI16(-84); // 86 - 84 = 2
    try cmap.writeI16(1);
    // idRangeOffsets
    try cmap.writeU16(0);
    try cmap.writeU16(0);
    try cmap.writeU16(0);

    // 7. kern format 0: ('A'=1, 'V'=2) -> -80
    let kern = EncodeStream.init(allocator);
    defer kern.deinit();
    try kern.writeU16(0);  // version
    try kern.writeU16(1);  // nTables
    try kern.writeU16(0);  // subtable version
    try kern.writeU16(20); // length
    try kern.writeU16(1);  // coverage: format 0, horizontal
    try kern.writeU16(1);  // nPairs
    try kern.writeU16(6);  // searchRange
    try kern.writeU16(0);  // entrySelector
    try kern.writeU16(0);  // rangeShift
    try kern.writeU16(1);  // left 'A'
    try kern.writeU16(2);  // right 'V'
    try kern.writeI16(-80);

    // 8. name table (MacRoman familyName="TestFont", postscriptName="TestFont-Regular")
    let nameTbl = EncodeStream.init(allocator);
    defer nameTbl.deinit();
    const fam = "TestFont";
    const ps = "TestFont-Regular";
    try nameTbl.writeU16(0);  // format
    try nameTbl.writeU16(2);  // count
    try nameTbl.writeU16(30); // stringOffset = 6 + 2*12
    // Record 1: familyName (nameID 1)
    try nameTbl.writeU16(1); // Mac
    try nameTbl.writeU16(0); // Roman
    try nameTbl.writeU16(0); // English
    try nameTbl.writeU16(1); // nameID 1
    try nameTbl.writeU16(@as(u16, @intCast(fam.len)));
    try nameTbl.writeU16(0);
    // Record 2: postscriptName (nameID 6)
    try nameTbl.writeU16(1);
    try nameTbl.writeU16(0);
    try nameTbl.writeU16(0);
    try nameTbl.writeU16(6);
    try nameTbl.writeU16(@as(u16, @intCast(ps.len)));
    try nameTbl.writeU16(@as(u16, @intCast(fam.len)));
    try nameTbl.writeBytes(fam);
    try nameTbl.writeBytes(ps);

    // 9. fvar (1 axis: 'wght' 100..400..900)
    let fvar = EncodeStream.init(allocator);
    defer fvar.deinit();
    try fvar.writeU16(1);
    try fvar.writeU16(0);
    try fvar.writeU16(16); // axesArrayOffset
    try fvar.writeU16(2);  // reserved
    try fvar.writeU16(1);  // axisCount
    try fvar.writeU16(20); // axisSize
    try fvar.writeU16(0);  // instanceCount
    try fvar.writeU16(8);  // instanceSize
    const wghtTag: [4]u8 = ['w', 'g', 'h', 't'];
    try fvar.writeTag(wghtTag);
    try fvar.writeI32(100 * 65536);
    try fvar.writeI32(400 * 65536);
    try fvar.writeI32(900 * 65536);
    try fvar.writeU16(0);
    try fvar.writeU16(256);

    const tables: [9]SerializedTable = [
        SerializedTable { tag: ['c', 'm', 'a', 'p'], data: try cmap.toOwnedSlice() },
        SerializedTable { tag: ['f', 'v', 'a', 'r'], data: try fvar.toOwnedSlice() },
        SerializedTable { tag: ['g', 'l', 'y', 'f'], data: try allocator.dupe(u8, glyphABytes) },
        SerializedTable { tag: ['h', 'e', 'a', 'd'], data: try head.toOwnedSlice() },
        SerializedTable { tag: ['h', 'h', 'e', 'a'], data: try hhea.toOwnedSlice() },
        SerializedTable { tag: ['h', 'm', 't', 'x'], data: try hmtx.toOwnedSlice() },
        SerializedTable { tag: ['k', 'e', 'r', 'n'], data: try kern.toOwnedSlice() },
        SerializedTable { tag: ['l', 'o', 'c', 'a'], data: try loca.toOwnedSlice() },
        SerializedTable { tag: ['m', 'a', 'x', 'p'], data: try maxp.toOwnedSlice() },
    ];
    defer {
        let t: usize = 0;
        while (t < tables.len) {
            allocator.free(tables[t].data);
            t += 1;
        }
    }
    const nameData = try nameTbl.toOwnedSlice();
    defer allocator.free(nameData);

    const allTables: [10]SerializedTable = [
        tables[0], tables[1], tables[2], tables[3], tables[4],
        tables[5], tables[6], tables[7], tables[8],
        SerializedTable { tag: ['n', 'a', 'm', 'e'], data: nameData },
    ];
    const sfntVer: [4]u8 = [0x00, 0x01, 0x00, 0x00];
    return try assembleSfnt(allocator, sfntVer, &allTables);
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Base64 & UTF-8 round-trip
    const b64 = try encodeBase64(alloc, "fontkit");
    defer alloc.free(b64);
    if (!std.mem.eql(u8, b64, "Zm9udGtpdA==")) return error.BadBase64Encode;
    const decoded = try decodeBase64(alloc, b64);
    defer alloc.free(decoded);
    if (!std.mem.eql(u8, decoded, "fontkit")) return error.BadBase64Decode;

    // 2. Path, BBox, transform, SVG
    let path = Path.init(alloc);
    defer path.deinit();
    try path.moveTo(0.0, 0.0);
    try path.lineTo(100.0, 0.0);
    try path.quadraticCurveTo(100.0, 100.0, 0.0, 100.0);
    try path.closePath();
    const pb = path.bbox();
    if (pb.minX != 0.0 or pb.maxX != 100.0 or pb.minY != 0.0 or pb.maxY != 100.0) return error.BadPathBBox;
    const svg = try path.toSVG(alloc);
    defer alloc.free(svg);
    if (!std.mem.eql(u8, svg, "M0 0L100 0Q100 100 0 100Z")) return error.BadPathSVG;

    // 3. Synthetic TTF parsing, metadata, cmap, outline, kerning layout, variations
    const ttfBytes = try buildSyntheticTTF(alloc);
    defer alloc.free(ttfBytes);
    if (detectFormat(ttfBytes) != FontFormatKind.TTF) return error.BadFormatDetect;

    let font = try create(alloc, ttfBytes, null);
    defer font.deinit();
    if (font.unitsPerEm() != 1000) return error.BadUnitsPerEm;
    if (font.ascent() != 800 or font.descent() != -200) return error.BadMetrics;
    if (font.numGlyphs() != 3) return error.BadNumGlyphs;
    if (!std.mem.eql(u8, font.familyName() orelse "", "TestFont")) return error.BadFamilyName;
    if (!std.mem.eql(u8, font.postscriptName() orelse "", "TestFont-Regular")) return error.BadPostscriptName;
    if (font.glyphIdForCodePoint('A') != 1 or font.glyphIdForCodePoint('V') != 2) return error.BadCmapLookup;
    if (!font.hasGlyphForCodePoint('A') or font.hasGlyphForCodePoint('Z')) return error.BadHasGlyph;

    let glyphPath = try font.getGlyphPath(alloc, 1);
    defer glyphPath.deinit();
    const gSvg = try glyphPath.toSVG(alloc);
    defer alloc.free(gSvg);
    if (!std.mem.eql(u8, gSvg, "M0 0L300 700L600 0Z")) return error.BadTTFGlyphPath;

    // Layout with kerning ('A' advance 650 + kern -80 = 570, 'V' advance 620 -> total 1190)
    const emptyFeats: [0][]const u8 = [];
    let run = try font.layout(alloc, "AV", &emptyFeats);
    defer run.deinit();
    if (run.glyphs.len != 2) return error.BadLayoutCount;
    if (run.advanceWidth() != 1190) return error.BadKernedAdvance;

    // Variations normalization (wght=650 between 400 and 900 -> 0.5)
    const userCoords: [1]f64 = [650.0];
    let vp = try font.normalizeVariationCoords(alloc, &userCoords);
    defer vp.deinit();
    if (@abs(vp.normalizedCoords[0] - 0.5) > 1e-6) return error.BadVariationNorm;

    // 4. TTFSubset round-trip
    let sub = try TTFSubset.init(alloc, &font);
    defer sub.deinit();
    const subGidA = try sub.includeGlyph(1);
    if (subGidA != 1) return error.BadSubsetGid;
    const subBytes = try sub.encode();
    defer alloc.free(subBytes);
    let subFont = try TTFFont.parse(alloc, subBytes);
    defer subFont.deinit();
    if (subFont.numGlyphs() != 2) return error.BadSubsetNumGlyphs;

    // 5. WOFF1 container with cap:zlib compressed table
    let woff = EncodeStream.init(alloc);
    defer woff.deinit();
    const origDir = font.directory;
    const nTables = origDir.tables.len;
    const woffMagic: [4]u8 = ['w', 'O', 'F', 'F'];
    const woffFlavor: [4]u8 = [0x00, 0x01, 0x00, 0x00];
    try woff.writeTag(woffMagic);
    try woff.writeTag(woffFlavor);
    try woff.writeU32(0); // length placeholder
    try woff.writeU16(@as(u16, @intCast(nTables)));
    try woff.writeU16(0);
    try woff.writeU32(@as(u32, @intCast(ttfBytes.len)));
    try woff.writeU16(1);
    try woff.writeU16(0);
    let z: usize = 0;
    while (z < 5) {
        try woff.writeU32(0);
        z += 1;
    }
    let compBufs = try alloc.alloc([]u8, nTables);
    defer {
        let idx: usize = 0;
        while (idx < nTables) {
            alloc.free(compBufs[idx]);
            idx += 1;
        }
        alloc.free(compBufs);
    }
    let dataOff: u32 = 44 + @as(u32, @intCast(nTables)) * 20;
    let ti: usize = 0;
    while (ti < nTables) {
        const te = origDir.tables[ti];
        const rawTbl = ttfBytes[@as(usize, te.offset)..(@as(usize, te.offset) + @as(usize, te.length))];
        const zData = try compressZlib(alloc, rawTbl);
        if (zData.len < rawTbl.len) {
            compBufs[ti] = zData;
        } else {
            alloc.free(zData);
            compBufs[ti] = try alloc.dupe(u8, rawTbl);
        }
        try woff.writeTag(te.tag);
        try woff.writeU32(dataOff);
        try woff.writeU32(@as(u32, @intCast(compBufs[ti].len)));
        try woff.writeU32(te.length);
        try woff.writeU32(te.checkSum);
        dataOff += @as(u32, @intCast(((compBufs[ti].len + 3) / 4) * 4));
        ti += 1;
    }
    ti = 0;
    while (ti < nTables) {
        try woff.writeBytes(compBufs[ti]);
        try woff.padTo4();
        ti += 1;
    }
    const woffBytes = try woff.toOwnedSlice();
    defer alloc.free(woffBytes);
    if (detectFormat(woffBytes) != FontFormatKind.WOFF) return error.BadWoffDetect;
    let wf = try WOFFFont.parse(alloc, woffBytes);
    defer wf.deinit();
    if (wf.ttf.unitsPerEm() != 1000 or wf.ttf.numGlyphs() != 3) return error.BadWoffParse;

    // 6. Script detection & Shapers (Arabic, Hebrew, Hangul, Thai, Indic, Myanmar, USE)
    if (!std.mem.eql(u8, scriptForCodePoint(0x0628), "arab")) return error.BadArabicScript;
    if (!std.mem.eql(u8, directionForScript("arab"), "rtl")) return error.BadRtlDirection;
    if (chooseShaper("dev2") != ShaperKind.Indic) return error.BadIndicChoose;

    // Arabic joining: Beh(0628) + Seen(0633) + Alef(0627) -> INIT, MEDI, FINA
    let arGlyphs: [3]GlyphInfo = [
        GlyphInfo.init(1, 0x0628, 0),
        GlyphInfo.init(2, 0x0633, 1),
        GlyphInfo.init(3, 0x0627, 2),
    ];
    let arSlice: []GlyphInfo = arGlyphs[0..];
    ArabicShaper.assignJoiningForms(arSlice);
    if (arGlyphs[0].shaperCategory != ARABIC_INIT or
        arGlyphs[1].shaperCategory != ARABIC_MEDI or
        arGlyphs[2].shaperCategory != ARABIC_FINA) return error.BadArabicJoining;

    // Hebrew composition
    if ((composeHebrewPair(0x05D0, 0x05BC) orelse 0) != 0xFB30) return error.BadHebrewCompose;

    // Hangul decompose & compose round-trip ('한' = U+D55C)
    const hd = decomposeHangulSyllable(0xD55C) orelse return error.BadHangulDecomp;
    const hc = composeHangulSyllable(hd.l, hd.v, hd.t) orelse return error.BadHangulComp;
    if (hc != 0xD55C) return error.BadHangulRoundtrip;

    // Thai PUA mapping
    if (thaiPuaMap(0x0E48, THAI_SD) != 0xF70A) return error.BadThaiPua;

    // Authentic DFA state machines (Indic, Myanmar, USE)
    const myCats: [2]u8 = [lookupMyanmarCategory(0x1000), lookupMyanmarCategory(0x102C)];
    const myMatches = try MyanmarShaper.matchSyllables(alloc, &myCats);
    defer alloc.free(myMatches);
    if (myMatches.len == 0) return error.BadMyanmarDfa;

    const indicTrie = try IndicShaper.loadTrie(alloc);
    defer {
        let t = indicTrie;
        t.deinit();
    }
    if (indicTrie.get(0x0915) == 0) return error.BadIndicTrie;

    if (!UniversalShaper.hasDecomposition(0x09CB)) return error.BadUseDecomp;

    // AAT feature mapping & standard names
    const aatLiga = mapOTToAAT("liga", true) orelse return error.BadAatMap;
    if (aatLiga.featureType != 1 or aatLiga.onSetting != 2) return error.BadAatLiga;
    if (!std.mem.eql(u8, mapAATToOT(1, 2) orelse "", "liga")) return error.BadAatReverseMap;
    if (!std.mem.eql(u8, getStandardGlyphName(0), ".notdef")) return error.BadStdName;
    if (!std.mem.eql(u8, getCffStandardString(1) orelse "", "space")) return error.BadCffStdStr;
    if (!std.mem.eql(u8, getEncoding(3, 1, 0), "utf16be")) return error.BadEncoding;
    * = ARABIC_ISOL;
}

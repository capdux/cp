// cap/test/testPkgSkrifa.cp — Comprehensive test suite for `skrifa@0.50.0` (100% pure-CP port).

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Tag,
    Fixed,
    F2Dot14,
    GlyphId,
    PointI32,
    PointF32,
    BoundingBoxF32,
    FontRef,
    ColorRecord,
    Extend,
    CompositeMode,
    Stretch,
    Style,
    Weight,
    Attributes,
    Size,
    Location,
    LocationRef,
    VariationSetting,
    variationSetting,
    Decycler,
    DefaultDecycler,
    DecyclerError,
    StringId,
    STRING_ID_FAMILY_NAME,
    STRING_ID_SUBFAMILY_NAME,
    LocalizedStrings,
    AxisCollection,
    Charmap,
    MappingIndex,
    GlyphNames,
    Metrics,
    GlyphMetrics,
    MetadataProvider,
    BitmapStrikes,
    BitmapData,
    PngHeaderInfo,
    decodeRawBitmapToRgba,
    ColorGlyphCollection,
    ColorGlyphFormat,
    ColorPainter,
    ColorOpKind,
    ColorStop,
    Transform,
    Brush,
    BoundsEvaluator,
    PaletteResolver,
    serializeColorOpsToSvg,
    RgbaF32,
    sampleColorLine,
    compositeFullRgba,
    OutlinePen,
    OutlineGlyphCollection,
    OutlineGlyphFormat,
    DrawSettings,
    HintingMode,
    Target,
    HintEngine,
    BytecodeBuilder,
    Zone,
    RoundState,
    ProgramStats,
    HintTraceLog,
    runStandaloneWithTrace,
    ClearTypeState,
    CowSlice,
    CffOutlines,
    CffCharStringHinter,
    HintParams,
    BlueZones,
    HintMap,
    StemHint,
    HintMask,
    DarkeningParams,
    NormalizedFontMatrix,
    FIXED_ONE,
    f32ToFixed,
    fixedToF32,
    AutohintInstance,
    AutohintContext,
    AutohintOutline,
    AxisHints,
    Scale,
    ScaledBlue,
    ScaledStyleMetrics,
    BlueProperty,
    BlueZoneMatcher,
    ShaperMode,
    scriptForCodepoint,
    extendedBlueZoneSpecs,
    clusterWidths,
    Context,
    TrueTypeScaler,
    PostScriptScaler,
    analyzePath,
    exactTightBounds,
    pointInOutline,
    Rasterizer,
    GlyphOutlineCache,
    TextRunMetrics,
    ReverseCharmap,
    ScriptCoverageProfile,
    FontHealthReport,
    FontSummary,
    SfntBuilder,
    HmtxEntry,
    NameTableEntry,
    Cmap4Segment,
    FvarAxisSpec,
    buildHeadTable,
    buildMaxpV10Table,
    buildHheaTable,
    buildHmtxTable,
    buildOs2V4Table,
    buildPostV3Table,
    buildNameTable,
    buildCmap4Table,
    buildSimpleRectGlyph,
    buildCompositeGlyphSingle,
    buildFvarTable,
    buildCpalTable,
    buildColrV0Table,
    buildCffRectCharString,
    buildMinimalCffTable,
} from "skrifa";

fn approxEq(a: f32, b: f32, eps: f32): bool {
    return @abs(a - b) <= eps;
}

// ============================================================================
// Helper: Build Complete In-Memory TrueType SFNT Font
// ============================================================================

fn buildTestTrueTypeFont(allocator: std.mem.Allocator): ([]u8)! {
    const g1 = try buildSimpleRectGlyph(allocator, 50, 0, 550, 700, "");
    defer allocator.free(g1);
    const g2 = try buildSimpleRectGlyph(allocator, 100, 0, 400, 500, "");
    defer allocator.free(g2);
    const g3 = try buildCompositeGlyphSingle(allocator, 1, 20, 30, 70, 30, 570, 730);
    defer allocator.free(g3);

    let glyfBuf = std.ArrayListUnmanaged(u8).empty;
    defer glyfBuf.deinit(allocator);
    let locaBuf = std.ArrayListUnmanaged(u8).empty;
    defer locaBuf.deinit(allocator);

    let offTmp: [4]u8 = undefined;
    // gid 0: empty
    std.mem.writeInt(u32, &offTmp, 0, .big);
    try locaBuf.appendSlice(allocator, &offTmp);
    // gid 1
    std.mem.writeInt(u32, &offTmp, 0, .big);
    try locaBuf.appendSlice(allocator, &offTmp);
    try glyfBuf.appendSlice(allocator, g1);
    // gid 2
    std.mem.writeInt(u32, &offTmp, @intCast(glyfBuf.items.len), .big);
    try locaBuf.appendSlice(allocator, &offTmp);
    try glyfBuf.appendSlice(allocator, g2);
    // gid 3
    std.mem.writeInt(u32, &offTmp, @intCast(glyfBuf.items.len), .big);
    try locaBuf.appendSlice(allocator, &offTmp);
    try glyfBuf.appendSlice(allocator, g3);
    // sentinel end offset
    std.mem.writeInt(u32, &offTmp, @intCast(glyfBuf.items.len), .big);
    try locaBuf.appendSlice(allocator, &offTmp);

    const head = try buildHeadTable(allocator, 1000, 50, 0, 570, 730, 0, 1);
    defer allocator.free(head);
    const maxp = try buildMaxpV10Table(allocator, 4, 16, 4, 64, 16, 16);
    defer allocator.free(maxp);
    const hhea = try buildHheaTable(allocator, 800, -200, 100, 650, 4);
    defer allocator.free(hhea);
    const hmtxEntries: [4]HmtxEntry = [
        HmtxEntry { .advanceWidth = 500, .lsb = 0 },
        HmtxEntry { .advanceWidth = 600, .lsb = 50 },
        HmtxEntry { .advanceWidth = 550, .lsb = 100 },
        HmtxEntry { .advanceWidth = 650, .lsb = 70 },
    ];
    const hmtx = try buildHmtxTable(allocator, &hmtxEntries);
    defer allocator.free(hmtx);

    // OS/2: weight=700 (Bold), widthClass=3 (Condensed), fsSelection=0x0280 (USE_TYPO_METRICS | OBLIQUE)
    const os2 = try buildOs2V4Table(allocator, 550, 700, 3, 0x0280, 820, -180, 50, 500, 700);
    defer allocator.free(os2);
    const post = try buildPostV3Table(allocator, -12.0, -100, 50, 0);
    defer allocator.free(post);

    const nameEntries: [2]NameTableEntry = [
        NameTableEntry { .nameId = 1, .asciiText = "SkrifaTestSans" },
        NameTableEntry { .nameId = 2, .asciiText = "Bold Oblique" },
    ];
    const nameTbl = try buildNameTable(allocator, &nameEntries);
    defer allocator.free(nameTbl);

    const cmapSegs: [1]Cmap4Segment = [
        Cmap4Segment { .startCode = 'A', .endCode = 'C', .idDelta = -64 },
    ];
    const cmapTbl = try buildCmap4Table(allocator, &cmapSegs);
    defer allocator.free(cmapTbl);

    const fvarAxes: [2]FvarAxisSpec = [
        FvarAxisSpec { .tag = Tag.new(['w', 'g', 'h', 't']), .minVal = 100.0, .defaultVal = 400.0, .maxVal = 900.0, .nameId = 256 },
        FvarAxisSpec { .tag = Tag.new(['w', 'd', 't', 'h']), .minVal = 75.0, .defaultVal = 100.0, .maxVal = 125.0, .nameId = 257 },
    ];
    const fvarTbl = try buildFvarTable(allocator, &fvarAxes);
    defer allocator.free(fvarTbl);

    let cpalColors: [2][4]u8 = std.mem.zeroes([2][4]u8);
    cpalColors[0] = [255, 0, 0, 255];
    cpalColors[1] = [0, 0, 255, 255];
    const cpalTbl = try buildCpalTable(allocator, &cpalColors);
    defer allocator.free(cpalTbl);

    const colrLayers: [2]u16 = [1, 2];
    const colrPal: [2]u16 = [0, 1];
    const colrTbl = try buildColrV0Table(allocator, 3, &colrLayers, &colrPal);
    defer allocator.free(colrTbl);

    let builder = SfntBuilder.initTrueType(allocator);
    defer builder.deinit();
    try builder.addTable(Tag.new(['h', 'e', 'a', 'd']), head);
    try builder.addTable(Tag.new(['m', 'a', 'x', 'p']), maxp);
    try builder.addTable(Tag.new(['h', 'h', 'e', 'a']), hhea);
    try builder.addTable(Tag.new(['h', 'm', 't', 'x']), hmtx);
    try builder.addTable(Tag.new(['O', 'S', '/', '2']), os2);
    try builder.addTable(Tag.new(['p', 'o', 's', 't']), post);
    try builder.addTable(Tag.new(['n', 'a', 'm', 'e']), nameTbl);
    try builder.addTable(Tag.new(['c', 'm', 'a', 'p']), cmapTbl);
    try builder.addTable(Tag.new(['l', 'o', 'c', 'a']), locaBuf.items);
    try builder.addTable(Tag.new(['g', 'l', 'y', 'f']), glyfBuf.items);
    try builder.addTable(Tag.new(['f', 'v', 'a', 'r']), fvarTbl);
    try builder.addTable(Tag.new(['C', 'P', 'A', 'L']), cpalTbl);
    try builder.addTable(Tag.new(['C', 'O', 'L', 'R']), colrTbl);

    return builder.build();
}

// ============================================================================
// Helper: Build Minimal In-Memory OpenType CFF1 Font
// ============================================================================

fn buildTestCffFont(allocator: std.mem.Allocator): ([]u8)! {
    const head = try buildHeadTable(allocator, 1000, 0, 0, 600, 700, 0, 0);
    defer allocator.free(head);
    const maxp = try buildMaxpV10Table(allocator, 2, 8, 2, 32, 8, 8);
    defer allocator.free(maxp);
    const hhea = try buildHheaTable(allocator, 800, -200, 0, 600, 2);
    defer allocator.free(hhea);
    const hmtxEntries: [2]HmtxEntry = [
        HmtxEntry { .advanceWidth = 500, .lsb = 0 },
        HmtxEntry { .advanceWidth = 600, .lsb = 50 },
    ];
    const hmtx = try buildHmtxTable(allocator, &hmtxEntries);
    defer allocator.free(hmtx);

    const cs0 = try buildCffRectCharString(allocator, 0, 0, 100, 100, false);
    defer allocator.free(cs0);
    const cs1 = try buildCffRectCharString(allocator, 50, 0, 550, 700, true);
    defer allocator.free(cs1);
    const csList: [2]([]const u8) = [cs0, cs1];
    const cffTbl = try buildMinimalCffTable(allocator, "SkrifaCffTest", &csList, 500, 500);
    defer allocator.free(cffTbl);

    let builder = SfntBuilder.initOpenTypeCff(allocator);
    defer builder.deinit();
    try builder.addTable(Tag.new(['h', 'e', 'a', 'd']), head);
    try builder.addTable(Tag.new(['m', 'a', 'x', 'p']), maxp);
    try builder.addTable(Tag.new(['h', 'h', 'e', 'a']), hhea);
    try builder.addTable(Tag.new(['h', 'm', 't', 'x']), hmtx);
    try builder.addTable(Tag.new(['C', 'F', 'F', ' ']), cffTbl);
    return builder.build();
}

// ============================================================================
// Test 1: Attributes, Size, Location, MetadataProvider, LocalizedStrings, GlyphNames
// ============================================================================

test("skrifa: Attributes, Size, Location, MetadataProvider, LocalizedStrings, GlyphNames", () => {
    const allocator = std.testing.allocator;
    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);

    const font = FontRef.new(fontBytes) catch @panic("FontRef.new failed");
    const meta = MetadataProvider.new(font);

    const attrs = meta.attributes();
    expect(attrs.weight.eql(Weight.BOLD)).toBe(true);
    expect(attrs.stretch.eql(Stretch.CONDENSED)).toBe(true);
    expect(attrs.style.isOblique()).toBe(true);
    expect(approxEq(attrs.style.obliqueAngle().?, -12.0, 0.01)).toBe(true);

    let famStrings = meta.localizedStrings(STRING_ID_FAMILY_NAME);
    const fam = famStrings.englishOrFirst().?;
    expect(fam.eqlAscii("SkrifaTestSans")).toBe(true);

    const sz = Size.new(16.0);
    expect(approxEq(sz.linearScale(1000), 0.016, 1e-6)).toBe(true);
    expect(Size.unscaled().isUnscaled()).toBe(true);

    const axes = meta.axes();
    expect(axes.len()).toBe(2);
    const settings: [2]VariationSetting = [
        variationSetting(['w', 'g', 'h', 't'], 900.0),
        variationSetting(['w', 'd', 't', 'h'], 75.0),
    ];
    let loc = axes.location(allocator, &settings) catch @panic("axes.location failed");
    defer loc.deinit(allocator);
    expect(loc.len()).toBe(2);
    expect(loc.coords()[0].toBits()).toBe(16384);
    expect(loc.coords()[1].toBits()).toBe(-16384);

    const gnames = meta.glyphNames();
    const gn1 = gnames.get(GlyphId.new(1)).?;
    expect(gn1.isSynthesized()).toBe(true);
    expect(gn1.eql("gid1")).toBe(true);
});

// ============================================================================
// Test 2: Metrics, GlyphMetrics, Charmap, ReverseCharmap, TextRunMetrics
// ============================================================================

test("skrifa: Metrics, GlyphMetrics, Charmap, ReverseCharmap, TextRunMetrics, FontHealthReport", () => {
    const allocator = std.testing.allocator;
    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);

    const font = FontRef.new(fontBytes) catch @panic("FontRef.new failed");
    const defLoc = LocationRef.defaultVal();

    const mUnscaled = Metrics.new(font, Size.unscaled(), defLoc);
    expect(mUnscaled.unitsPerEm).toBe(1000);
    expect(approxEq(mUnscaled.ascent, 820.0, 0.01)).toBe(true);
    expect(approxEq(mUnscaled.descent, -180.0, 0.01)).toBe(true);
    expect(approxEq(mUnscaled.xHeight.?, 500.0, 0.01)).toBe(true);
    expect(approxEq(mUnscaled.capHeight.?, 700.0, 0.01)).toBe(true);

    const m20 = Metrics.new(font, Size.new(20.0), defLoc);
    expect(approxEq(m20.ascent, 16.4, 0.01)).toBe(true);

    const gm = GlyphMetrics.new(font, Size.new(20.0), defLoc);
    expect(approxEq(gm.advanceWidth(GlyphId.new(1)).?, 12.0, 0.01)).toBe(true);
    expect(approxEq(gm.leftSideBearing(GlyphId.new(1)).?, 1.0, 0.01)).toBe(true);
    const b1 = gm.bounds(GlyphId.new(1)).?;
    expect(approxEq(b1.xMin, 1.0, 0.01)).toBe(true);
    expect(approxEq(b1.xMax, 11.0, 0.01)).toBe(true);
    expect(approxEq(b1.yMax, 14.0, 0.01)).toBe(true);

    const idx = MappingIndex.new(font);
    const cmap = idx.charmap(font);
    expect(cmap.map('A').?.toU32()).toBe(1);
    expect(cmap.map('B').?.toU32()).toBe(2);
    expect(cmap.map('C').?.toU32()).toBe(3);
    expect(cmap.map('Z') == null).toBe(true);

    let rev = ReverseCharmap.build(allocator, font) catch @panic("ReverseCharmap failed");
    defer rev.deinit();
    expect(rev.codepointFor(GlyphId.new(1)).?).toBe('A');
    const prof = ScriptCoverageProfile.compute(font);
    expect(prof.totalMapped).toBe(3);

    const runM = TextRunMetrics.measureUtf8(font, "ABC", Size.unscaled(), defLoc);
    expect(approxEq(runM.totalAdvance, 1800.0, 0.01)).toBe(true);
    expect(runM.mappedCount).toBe(3);

    const health = FontHealthReport.check(font);
    expect(health.isMinimallyValid()).toBe(true);
    const summary = FontSummary.inspect(font);
    expect(summary.hasGlyf and summary.hasColr and summary.isVariable).toBe(true);
});

// ============================================================================
// Test 3: TrueType Simple & Composite Outlines, Bezier, Rasterizer, Scaler & Cache
// ============================================================================

test("skrifa: TrueType Simple & Composite Outlines, Bezier, Rasterizer, Scaler & Cache", () => {
    const allocator = std.testing.allocator;
    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);

    const font = FontRef.new(fontBytes) catch @panic("FontRef.new failed");
    const outlines = OutlineGlyphCollection.new(font);
    expect(outlines.format().? == OutlineGlyphFormat.glyf).toBe(true);

    let pen = OutlinePen.init(allocator);
    defer pen.deinit();
    const g1 = outlines.get(GlyphId.new(1)).?;
    * = g1.draw(allocator, DrawSettings.unhinted(Size.unscaled(), LocationRef.defaultVal()), &pen) catch @panic("draw g1 failed");
    expect(pen.contours()).toBe(1);
    const tight = exactTightBounds(pen).?;
    expect(approxEq(tight.xMin, 50.0, 0.5)).toBe(true);
    expect(approxEq(tight.xMax, 550.0, 0.5)).toBe(true);
    expect(approxEq(tight.yMax, 700.0, 0.5)).toBe(true);

    const stats = analyzePath(pen);
    expect(@abs(stats.signedArea) > 300000.0).toBe(true);
    expect(pointInOutline(pen, 300.0, 350.0)).toBe(true);
    expect(pointInOutline(pen, 10.0, 10.0)).toBe(false);

    let ctx = Context.new(allocator);
    defer ctx.deinit();
    let builder = ctx.newScaler(font);
    * = builder.size(Size.new(20.0));
    let scaler = builder.build() catch @panic("scaler.build failed");
    defer scaler.deinit();

    let compPen = OutlinePen.init(allocator);
    defer compPen.deinit();
    * = scaler.outline(GlyphId.new(3), &compPen) catch @panic("scaler.outline failed");
    expect(compPen.contours()).toBe(1);
    expect(compPen.len() >= 4).toBe(true);

    let mask = (Rasterizer.rasterizePen(allocator, compPen) catch @panic("rasterize failed")).?;
    defer mask.deinit();
    expect(mask.width > 0 and mask.height > 0).toBe(true);
    expect(mask.coveredPixelCount() > 0).toBe(true);

    let cache = GlyphOutlineCache.init(allocator, 8) catch @panic("cache init failed");
    defer cache.deinit();
    const ds = DrawSettings.unhinted(Size.new(16.0), LocationRef.defaultVal());
    * = cache.getOrDraw(outlines, GlyphId.new(1), ds) catch @panic("cache 1 failed");
    * = cache.getOrDraw(outlines, GlyphId.new(1), ds) catch @panic("cache 2 failed");
    expect(cache.misses).toBe(1);
    expect(cache.hits).toBe(1);
});

// ============================================================================
// Test 4: TrueType Hinting VM
// ============================================================================

test("skrifa: TrueType Hinting VM (BytecodeBuilder, Stack, Arithmetic, Control Flow, MDAP, IUP)", () => {
    const allocator = std.testing.allocator;
    let engine = HintEngine.init(allocator, true) catch @panic("HintEngine.init failed");
    defer engine.deinit();

    let bc = BytecodeBuilder.init(allocator);
    defer bc.deinit();
    bc.pushInt(10) catch @panic("bc");
    bc.pushInt(20) catch @panic("bc");
    bc.add() catch @panic("bc");
    bc.dup() catch @panic("bc");
    bc.pushInt(30) catch @panic("bc");
    bc.op(0x54) catch @panic("bc");
    bc.ifOp() catch @panic("bc");
    bc.pushInt(100) catch @panic("bc");
    bc.elseOp() catch @panic("bc");
    bc.pushInt(200) catch @panic("bc");
    bc.eifOp() catch @panic("bc");
    bc.svtcaY() catch @panic("bc");
    bc.pushInt(0) catch @panic("bc");
    bc.mdap(true) catch @panic("bc");
    bc.iupY() catch @panic("bc");

    const pstats = ProgramStats.analyze(bc.slice());
    expect(pstats.isBalanced).toBe(true);
    expect(pstats.ifCount).toBe(1);
    expect(pstats.iupCount).toBe(1);

    let pts: [2]PointI32 = [PointI32 { .x = 0, .y = 96 }, PointI32 { .x = 64, .y = 96 }];
    let orig: [2]PointI32 = [PointI32 { .x = 0, .y = 96 }, PointI32 { .x = 64, .y = 96 }];
    const FlagT = @TypeOf(Zone.empty().flags[0]);
    let flags: [2]FlagT = std.mem.zeroes([2]FlagT);
    let touched: [2]u8 = std.mem.zeroes([2]u8);
    const contours: [1]u16 = [1];

    let zone = Zone {
        .unscaled = &orig,
        .original = &orig,
        .points = &pts,
        .flags = &flags,
        .touched = &touched,
        .contours = &contours,
    };

    let trace = HintTraceLog.init(allocator, 64);
    defer trace.deinit();
    runStandaloneWithTrace(&engine, bc.slice(), &zone, &trace) catch @panic("VM run failed");
    expect(trace.len() >= 10).toBe(true);

    expect(engine.stack.pop() catch -1).toBe(100);
    expect(engine.stack.pop() catch -1).toBe(30);
    expect(zone.points[0].y).toBe(128);
    expect(zone.points[1].y).toBe(128);

    const baseCvt: [3]i32 = [64, 128, 192];
    let cow = CowSlice.fromBase(allocator, &baseCvt);
    defer cow.deinit();
    cow.set(1, 256) catch @panic("cow set");
    expect(cow.get(1).?).toBe(256);
    cow.reset();
    expect(cow.get(1).?).toBe(128);

    const ct = ClearTypeState.fromTarget(Target.SMOOTH_NORMAL);
    expect(ct.inBackwardCompatibility()).toBe(true);
});

// ============================================================================
// Test 5: CFF1 Outlines, CFF Stem Hinter, BlueZones, HintMap & DarkeningParams
// ============================================================================

test("skrifa: CFF1 Outlines, CFF Stem Hinter, BlueZones, HintMap & DarkeningParams", () => {
    const allocator = std.testing.allocator;
    const cffFontBytes = buildTestCffFont(allocator) catch @panic("buildTestCffFont failed");
    defer allocator.free(cffFontBytes);

    const font = FontRef.new(cffFontBytes) catch @panic("CFF FontRef failed");
    const outlines = OutlineGlyphCollection.new(font);
    expect(outlines.format().? == OutlineGlyphFormat.cff).toBe(true);

    let pen = OutlinePen.init(allocator);
    defer pen.deinit();
    const g1 = outlines.get(GlyphId.new(1)).?;
    * = g1.draw(allocator, DrawSettings.hinted(Size.new(20.0), LocationRef.defaultVal(), HintingMode.SMOOTH_NORMAL), &pen) catch @panic("CFF draw failed");
    expect(pen.contours()).toBe(1);
    expect(pen.len() >= 4).toBe(true);

    let blues = BlueZones.empty();
    blues.scaleY = f32ToFixed(0.02);
    blues.addZone(-10 * FIXED_ONE, 0, true);
    blues.addZone(700 * FIXED_ONE, 720 * FIXED_ONE, false);

    let hmap = HintMap.init(blues.scaleY, 0);
    const stems: [1]StemHint = [StemHint.new(0, 700 * FIXED_ONE, false)];
    hmap.build(&stems, HintMask.allActive(1), blues);
    expect(hmap.len()).toBe(2);
    expect(approxEq(fixedToF32(hmap.map(700 * FIXED_ONE)), 14.0, 0.05)).toBe(true);

    const darken = DarkeningParams.DEFAULT.evaluate(f32ToFixed(0.012), 80 * FIXED_ONE);
    expect(darken > 0).toBe(true);
    const nfm = NormalizedFontMatrix.fromRaw([0.001, 0.0, 0.0, 0.001, 0.0, 0.0], 16.0, 1000);
    expect(nfm.isStandard).toBe(true);
});

// ============================================================================
// Test 6: Autohinter
// ============================================================================

test("skrifa: Autohinter (Segments, Edges, BlueZones, AutohintInstance & AutohintContext)", () => {
    const allocator = std.testing.allocator;
    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);
    const font = FontRef.new(fontBytes) catch @panic("FontRef failed");

    expect(@intFromEnum(scriptForCodepoint('A')) == @intFromEnum(scriptForCodepoint('z'))).toBe(true);
    expect(extendedBlueZoneSpecs(scriptForCodepoint(0x0915)).len >= 2).toBe(true);

    let clustered: [16]i32 = std.mem.zeroes([16]i32);
    const rawW: [4]i32 = [80, 84, 150, 154];
    expect(clusterWidths(&rawW, 1000, &clustered)).toBe(2);

    const outlines = OutlineGlyphCollection.new(font);
    const g1 = outlines.get(GlyphId.new(1)).?;
    let autoPen = OutlinePen.init(allocator);
    defer autoPen.deinit();
    * = g1.draw(allocator, DrawSettings.hinted(Size.new(20.0), LocationRef.defaultVal(), HintingMode.SMOOTH_LIGHT), &autoPen) catch @panic("autohint draw failed");
    expect(autoPen.contours()).toBe(1);
    expect(autoPen.len() >= 4).toBe(true);

    let unscaledPen = OutlinePen.init(allocator);
    defer unscaledPen.deinit();
    * = g1.draw(allocator, DrawSettings.unhinted(Size.unscaled(), LocationRef.defaultVal()), &unscaledPen) catch @panic("unscaled draw failed");

    let ctx = AutohintContext.new(allocator, font, Size.new(20.0), LocationRef.defaultVal(), Target.SMOOTH_NORMAL, ShaperMode.bestEffort) catch @panic("AutohintContext failed");
    defer ctx.deinit();
    let ctxPen = OutlinePen.init(allocator);
    defer ctxPen.deinit();
    const hm = ctx.hintGlyph(GlyphId.new(1), unscaledPen, &ctxPen) catch @panic("hintGlyph failed");
    expect(hm.hEdgeCount >= 2).toBe(true);
    expect(hm.vEdgeCount >= 2).toBe(true);
});

// ============================================================================
// Test 7: ColorGlyphCollection (COLRv0 + CPAL), ColorPainter, SVG & Gradients
// ============================================================================

test("skrifa: ColorGlyphCollection (COLRv0 + CPAL), ColorPainter, SVG, Gradients & Compositing", () => {
    const allocator = std.testing.allocator;
    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);
    const font = FontRef.new(fontBytes) catch @panic("FontRef failed");

    const colrs = ColorGlyphCollection.new(font);
    expect(colrs.hasColorGlyphs()).toBe(true);

    const cg = colrs.get(GlyphId.new(3)).?;
    expect(cg.format() == ColorGlyphFormat.colrV0).toBe(true);

    let painter = ColorPainter.init(allocator);
    defer painter.deinit();
    cg.paint(LocationRef.defaultVal(), &painter) catch @panic("paint failed");
    expect(painter.countKind(.fillGlyph)).toBe(2);

    const palette = PaletteResolver.new(colrs.cpal(), 0, ColorRecord { .blue = 0, .green = 0, .red = 0, .alpha = 255 });
    const svg = serializeColorOpsToSvg(allocator, painter, palette) catch @panic("svg failed");
    defer allocator.free(svg);
    expect(std.mem.indexOf(u8, svg, "rgba(255,0,0") != null).toBe(true);
    expect(std.mem.indexOf(u8, svg, "rgba(0,0,255") != null).toBe(true);

    const stops: [2]ColorStop = [
        ColorStop { .offset = 0.0, .alpha = 1.0, .paletteIndex = 0 },
        ColorStop { .offset = 1.0, .alpha = 1.0, .paletteIndex = 1 },
    ];
    const mid = sampleColorLine(&stops, .Pad, 0.5, palette);
    expect(approxEq(mid.r, 0.5, 0.02)).toBe(true);
    expect(approxEq(mid.b, 0.5, 0.02)).toBe(true);

    const blended = compositeFullRgba(
        RgbaF32 { .r = 1.0, .g = 0.0, .b = 0.0, .a = 0.5 },
        RgbaF32 { .r = 0.0, .g = 0.0, .b = 1.0, .a = 1.0 },
        .SrcOver,
    );
    expect(approxEq(blended.r, 0.5, 0.02)).toBe(true);
    expect(approxEq(blended.b, 0.5, 0.02)).toBe(true);
});

// ============================================================================
// Test 8: BitmapStrikes, PNG Header, Raw Raster Decoder & Decycler
// ============================================================================

test("skrifa: BitmapStrikes, PNG Header, Raw Raster Decoder & Decycler", () => {
    const allocator = std.testing.allocator;

    let decycler = DefaultDecycler.new();
    decycler.enter(1) catch @panic("enter 1");
    decycler.enter(2) catch @panic("enter 2");
    decycler.enter(3) catch @panic("enter 3");
    expect(decycler.currentDepth()).toBe(3);
    let sawCycle = false;
    decycler.enter(2) catch {
        sawCycle = true;
    };
    expect(sawCycle).toBe(true);
    decycler.exit();
    decycler.exit();
    decycler.exit();
    expect(decycler.isEmpty()).toBe(true);

    let fakePng: [29]u8 = std.mem.zeroes([29]u8);
    fakePng[0] = 0x89;
    fakePng[1] = 'P';
    fakePng[2] = 'N';
    fakePng[3] = 'G';
    fakePng[4] = 0x0D;
    fakePng[5] = 0x0A;
    fakePng[6] = 0x1A;
    fakePng[7] = 0x0A;
    fakePng[11] = 13;
    fakePng[12] = 'I';
    fakePng[13] = 'H';
    fakePng[14] = 'D';
    fakePng[15] = 'R';
    fakePng[19] = 32; // width = 32
    fakePng[23] = 24; // height = 24
    fakePng[24] = 8;
    fakePng[25] = 6;
    const pngInfo = PngHeaderInfo.parse(&fakePng).?;
    expect(pngInfo.width).toBe(32);
    expect(pngInfo.height).toBe(24);

    let rawBits: [2]u8 = std.mem.zeroes([2]u8);
    rawBits[0] = 0x80;
    rawBits[1] = 0x40;
    const bd = BitmapData {
        .kind = .rawRaster,
        .bytes = &rawBits,
        .bitDepth = 1,
        .width = 2,
        .height = 2,
        .isAligned = true,
    };
    let img = (decodeRawBitmapToRgba(allocator, bd, [255, 255, 255, 255]) catch @panic("decode raw failed")).?;
    defer img.deinit();
    expect(img.pixelAt(0, 0).?[3]).toBe(255);
    expect(img.pixelAt(1, 0).?[3]).toBe(0);
    expect(img.pixelAt(0, 1).?[3]).toBe(0);
    expect(img.pixelAt(1, 1).?[3]).toBe(255);

    const fontBytes = buildTestTrueTypeFont(allocator) catch @panic("build font failed");
    defer allocator.free(fontBytes);
    const font = FontRef.new(fontBytes) catch @panic("FontRef failed");
    const strikes = BitmapStrikes.new(font);
    expect(strikes.isEmpty()).toBe(true);
});

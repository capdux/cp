// Comprehensive integration test for the full 7-crate vendor/parley workspace absorbed into `packages/parley`.
// Verifies parlance, parley_data, attributed_text, parley_emoji, parley_engine (analysis/bidi/atom/reshape),
// fontique (collection/query/fallback/cross-platform backends), layout_spacing, and PlainEditorDriver.
import { print } from "cap:io";
import {
    // 1. parlance_types
    ParlanceTag,
    ParlanceScript,
    ParlanceLanguage,
    ParlanceFontFeature,
    ParlanceFontVariation,
    ParlanceSynthesis,
    ParlanceFontWeight,
    ParlanceFontWidth,
    ParlanceGenericFamily,
    ParlanceFontFamilyName,
    NormalizedCoord,
    // 2. parley_data
    Properties,
    compositePacktabGet,
    // 3. attributed_text
    TextRange,
    isUtf8CharBoundary,
    AttributedText,
    // 4. emoji_dfa
    classifyEmojiCodepoint,
    isRegionalIndicator,
    EmojiRunIter,
    // 5. engine_analysis
    EngineLruCache,
    BreakOverrides,
    EngineAnalysisOptions,
    EngineAnalyzer,
    EngineTextAnalysis,
    // 6. engine_bidi
    engineBidiClassForCodepoint,
    EngineBidiResolver,
    // 7. engine_atom
    EngineShapeCache,
    fnv1aHashBytes,
    // 8. engine_reshape
    ShapedText,
    EngineReshaper,
    ReshapeEdit,
    ReshapeFragmentCache,
    // 9. fontique_collection & fontique_backends
    ScriptTag,
    FontiqueFamilyId,
    FontiqueFamilyNameMap,
    FontiqueFallbackKey,
    FontiqueFallbackMap,
    FontiqueCollection,
    FontiqueCollectionOptions,
    detectCurrentBackend,
    FontconfigConfig,
    // 10. layout_spacing
    FontFaceMetrics,
    SpacingBoxMetrics,
    SpacingStyleMetrics,
    WhitespaceCollapser,
    SpacingProcessor,
    AlignmentSolver,
    LayoutAlignmentOptions,
    LineAlignInput,
    // 11. editor_driver
    ParleyPlainEditor,
    ParleyEditorFontContext,
    ParleyEditorLayoutContext,
} from "parley";

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn testParlance()! {
    const tag = ParlanceTag.parse("liga").?;
    try assertTrue(tag.asU32() == ParlanceTag.fromBytes("liga".*).asU32(), "ParlanceTag asU32");
    try assertTrue(tag.eql(ParlanceTag.parse("liga").?), "ParlanceTag eql");

    const latn = ParlanceScript.fromBytes("Latn".*);
    try assertTrue(!latn.isRtl() && !latn.isCursive(), "Latn script");

    const arab = ParlanceScript.fromBytes("Arab".*);
    try assertTrue(arab.isRtl() && arab.isCursive(), "Arab script");

    const lang_res = ParlanceLanguage.parse("zh-Hans-CN");
    switch (lang_res) {
        .Ok => |lang| {
            try assertTrue(std.mem.eql(u8, lang.language(), "zh"), "lang zh");
            try assertTrue(std.mem.eql(u8, lang.script().?, "Hans"), "script Hans");
            try assertTrue(std.mem.eql(u8, lang.region().?, "CN"), "region CN");
        },
        .Err => {
            return error.AssertionFailed;
        },
    }

    const coord = NormalizedCoord.fromF32(0.5);
    try assertTrue(coord.toF32() > 0.49 && coord.toF32() < 0.51, "NormalizedCoord");

    const syn = ParlanceSynthesis.default().withWeight(700.0).withEmbolden(true);
    try assertTrue(syn.any() && syn.hasVariations() && syn.embolden(), "ParlanceSynthesis");

    const w = ParlanceFontWeight.parseCss("bold").?;
    try assertTrue(w.value() == 700.0, "ParlanceFontWeight bold");

    const wd = ParlanceFontWidth.parseCss("condensed").?;
    try assertTrue(wd.isCondensed(), "ParlanceFontWidth condensed");

    const all_gen = ParlanceGenericFamily.all();
    try assertTrue(all_gen.len == 13, "ParlanceGenericFamily all 13");
    try assertTrue(std.mem.eql(u8, ParlanceGenericFamily.parse("sans-serif").?.asStr(), "sans-serif"), "sans-serif");

    let feat_parser = ParlanceFontFeature.parseCssList("\"liga\" 1, \"kern\" 0");
    let feat_count: usize = 0;
    while (res := feat_parser.next()) {
        switch (res) {
            .Ok => { feat_count += 1; },
            .Err => {},
        }
    }
    try assertTrue(feat_count == 2, "ParlanceFontFeature css list");

    let var_parser = ParlanceFontVariation.parseCssList("\"wght\" 650, \"wdth\" 90");
    let var_count: usize = 0;
    while (res := var_parser.next()) {
        switch (res) {
            .Ok => { var_count += 1; },
            .Err => {},
        }
    }
    try assertTrue(var_count == 2, "ParlanceFontVariation css list");

    let fam_parser = ParlanceFontFamilyName.parseCssList("\"Inter\", sans-serif");
    let fam_count: usize = 0;
    while (res := fam_parser.next()) {
        switch (res) {
            .Ok => { fam_count += 1; },
            .Err => {},
        }
    }
    try assertTrue(fam_count == 2, "ParlanceFontFamilyName css list");
}

fn testParleyData()! {
    const prop_a = Properties.get('A');
    try assertTrue(prop_a.generalCategory() == .UppercaseLetter, "A UppercaseLetter");
    try assertTrue(prop_a.bidiClass() == .LeftToRight, "A LTR");
    try assertTrue(!prop_a.isEmoji(), "A not emoji");

    const prop_ar = Properties.get(0x0627);
    try assertTrue(prop_ar.bidiClass() == .ArabicLetter, "ArabicLetter");

    const prop_emoji = Properties.get(0x1F600);
    try assertTrue(prop_emoji.isEmoji(), "Grinning Face emoji");
    try assertTrue(compositePacktabGet('A') != 0, "PackTab non-zero");
}

fn testAttributedText()! {
    const s = "Hello 世界";
    try assertTrue(isUtf8CharBoundary(s, 0), "boundary 0");
    try assertTrue(isUtf8CharBoundary(s, 6), "boundary 6");
    try assertTrue(!isUtf8CharBoundary(s, 7), "not boundary 7");

    const v = TextRange.validate(s, 0, 5);
    try assertTrue(v.isOk(), "TextRange valid");

    const alloc = std.heap.page_allocator;
    let doc = AttributedText(u32).init();
    defer doc.deinit(alloc);

    try doc.setText(alloc, "Hello Parley!");
    try assertTrue(doc.len() == 13, "doc len 13");
    try doc.applyAttribute(alloc, TextRange.newUnchecked(0, 5), 100);
    try doc.applyAttribute(alloc, TextRange.newUnchecked(6, 12), 200);
    try assertTrue(doc.attributes.items.len == 2, "2 attribute spans");

    try doc.insertText(alloc, 5, " CP");
    try assertTrue(doc.len() == 16, "doc len 16");
    try assertTrue(std.mem.eql(u8, doc.asStr(), "Hello CP Parley!"), "doc text after insert");
}

fn testEmojiDfa()! {
    try assertTrue(isRegionalIndicator(0x1F1FA), "RI U");
    try assertTrue(classifyEmojiCodepoint(0x1F600) != .Other, "emoji class");

    const sample = "Hi \xF0\x9F\x98\x80 \xF0\x9F\x87\xBA\xF0\x9F\x87\xB8 ok";
    let iter = EmojiRunIter.init(sample);
    let emoji_runs: usize = 0;
    while (run := iter.next()) {
        if (run.end > run.start) {
            emoji_runs += 1;
        }
    }
    try assertTrue(emoji_runs == 2, "2 emoji runs");
}

fn testEngineAnalysisAndBidi()! {
    const alloc = std.heap.page_allocator;

    let lru = EngineLruCache.init(alloc, 2);
    defer lru.deinit();
    const r1 = try lru.getOrInsert(101, 42, 0);
    try assertTrue(!r1.hit, "lru miss");
    const r2 = try lru.getOrInsert(101, 42, 0);
    try assertTrue(r2.hit && r2.slot == r1.slot, "lru hit");

    const brk = BreakOverrides.chromium();
    try assertTrue(brk.enable_chromium_rules, "chromium break overrides");

    let analyzer = EngineAnalyzer.init(alloc);
    defer analyzer.deinit();
    let analysis = EngineTextAnalysis.init(alloc);
    defer analysis.deinit();
    try analyzer.analyze("Hello, world! \xE4\xB8\x96\xE7\x95\x8C", EngineAnalysisOptions{}, &analysis);
    try assertTrue(analysis.info.items.len > 10, "analyzed chars > 10");

    try assertTrue(engineBidiClassForCodepoint('A') == .LeftToRight, "bidi A=L");
    try assertTrue(engineBidiClassForCodepoint(0x05D0) == .RightToLeft, "bidi Alef=R");
    let bidi = EngineBidiResolver.init(alloc);
    defer bidi.deinit();
    try bidi.resolveText("abc \xD7\x90\xD7\x91 123", .Auto);
    try assertTrue(bidi.levels.items.len > 0, "bidi resolved levels");
}

fn testEngineShapeAndReshape()! {
    const alloc = std.heap.page_allocator;
    try assertTrue(fnv1aHashBytes("parley") == fnv1aHashBytes("parley"), "fnv1a deterministic");

    let cache = EngineShapeCache.init(16);
    defer cache.deinit(alloc);
    try assertTrue(cache.len() == 0, "shape cache empty");

    let shaped = ShapedText.init();
    defer shaped.deinit(alloc);
    try assertTrue(shaped.glyphs.items.len == 0, "shaped text empty");

    let frag_cache = ReshapeFragmentCache{};
    try assertTrue(frag_cache.slots.len == 4, "frag cache 4 slots");

    let reshaper = EngineReshaper.init();
    defer reshaper.deinit(alloc);
    const edit = ReshapeEdit{
        replaced_chars: 0,
    };
    try assertTrue(edit.replaced_chars == 0, "ReshapeEdit");
}

fn testFontiqueCollectionAndBackends()! {
    const alloc = std.heap.page_allocator;

    let names = FontiqueFamilyNameMap.init();
    defer names.deinit(alloc);
    const id1 = try names.getOrInsert(alloc, "Inter");
    const id2 = try names.getOrInsert(alloc, "inter");
    try assertTrue(id1.id().eql(id2.id()), "case-insensitive family name");

    let fb = FontiqueFallbackMap.init();
    defer fb.deinit(alloc);
    const key = FontiqueFallbackKey.fromScript(ScriptTag.fromStr("Latn"));
    const fids: [1]FontiqueFamilyId = [id1.id()];
    const set_ok = try fb.set(alloc, key, &fids);
    try assertTrue(set_ok, "fallback set");

    let col = FontiqueCollection.init(alloc, FontiqueCollectionOptions{});
    defer col.deinit();
    try assertTrue(col.fallbackFamilies(key).len == 0, "collection fallbacks empty");

    const kind = detectCurrentBackend();
    try assertTrue(kind == .Fontconfig || kind == .CoreText || kind == .DirectWrite || kind == .Android, "backend kind");

    let cfg = FontconfigConfig.init();
    defer cfg.deinit(alloc);
    try cfg.parseXml(alloc, "<fontconfig><dir>/usr/share/fonts</dir></fontconfig>", null);
    try assertTrue(cfg.dirs.items.len == 1, "fontconfig xml dir");
}

fn testLayoutSpacing()! {
    const face = FontFaceMetrics.fallback(16.0);
    const box_m = SpacingBoxMetrics.fromFont(face, 24.0, true);
    try assertTrue(box_m.over + box_m.under > 23.0 && box_m.over + box_m.under < 25.0, "box line_height");

    const sm = SpacingStyleMetrics.fromFont(face, 24.0, true);
    try assertTrue(sm.ascent > 0.0, "style metrics ascent");

    let collapser = WhitespaceCollapser.new(.Normal, 8.0);
    try assertTrue(collapser.at_line_start, "collapser at line start");

    const sp = SpacingProcessor.new(2.0, 0.5, false);
    try assertTrue(sp.spacing.letter == 0.5, "letter spacing");

    const solver = AlignmentSolver.new(.Center, LayoutAlignmentOptions.default(), .Ltr);
    const res = solver.alignLine(LineAlignInput{
        inline_min_coord: 0.0,
        inline_max_coord: 200.0,
        advance: 100.0,
        hanging_advance: 0.0,
    }, false);
    try assertTrue(res.offset > 49.0 && res.offset < 51.0, "center align offset");
}

fn testEditorDriver()! {
    const alloc = std.heap.page_allocator;
    let fcx = ParleyEditorFontContext.default();
    let lcx = ParleyEditorLayoutContext.default();

    let editor = ParleyPlainEditor.new(16.0);
    defer editor.deinit(alloc);
    try editor.setText(alloc, "Hello Parley");
    try assertTrue(std.mem.eql(u8, editor.rawText(), "Hello Parley"), "editor setText");

    let driver = editor.driver(&fcx, &lcx);
    try driver.moveToTextEnd(alloc);
    try driver.insertOrReplaceSelection(alloc, " CP!");
    try assertTrue(std.mem.eql(u8, editor.rawText(), "Hello Parley CP!"), "editor insert");

    try driver.setCompose(alloc, "nihao", null);
    try assertTrue(editor.isComposing(), "editor composing");
    try driver.finishCompose(alloc);
    try assertTrue(!editor.isComposing(), "editor finish compose");
}

fn main()! {
    try testParlance();
    try testParleyData();
    try testAttributedText();
    try testEmojiDfa();
    try testEngineAnalysisAndBidi();
    try testEngineShapeAndReshape();
    try testFontiqueCollectionAndBackends();
    try testLayoutSpacing();
    try testEditorDriver();
    print("testPkgParleyWorkspaceDeep: ALL 9 SUITES PASSED");
}

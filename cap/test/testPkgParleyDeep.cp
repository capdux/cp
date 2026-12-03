// Comprehensive deep unit tests for pure CP parley rich-text inline layout engine + fontique.

import { test, expect_eq } from "cap:test";
import {
    GenericFamily,
    FontFamily,
    FontStack,
    FontWeight,
    FontStyle,
    FontWidth,
    LineHeight,
    OverflowWrap,
    WordBreak,
    WhiteSpaceCollapse,
    TextWrapMode,
    BaseDirection,
    Alignment,
    AlignmentOptions,
    IndentOptions,
    VerticalAlign,
    TextBrush,
    TextStyle,
    InlineBoxKind,
    InlineBox,
    FontMetrics,
    FontContext,
    decodeUtf8Next,
    classifyBidi,
    classifyScript,
    resolveBidiParagraph,
    reorderVisualRuns,
    Glyph,
    GlyphRun,
    PositionedInlineBox,
    PositionedLayoutItem,
    BreakReason,
    YieldData,
    ContentWidths,
    LineMetrics,
    Line,
    Layout,
    LineBreaker,
    RangedBuilder,
    LayoutContext,
} from "../../packages/parley/src/index.cp";

fn writeU16BE(buf: []u8, off: usize, v: u16) {
    buf[off] = ((v >> 8) & 0xFF) as u8;
    buf[off + 1] = (v & 0xFF) as u8;
}

fn writeI16BE(buf: []u8, off: usize, v: i16) {
    const u: u16 = @bitCast(v);
    writeU16BE(buf, off, u);
}

fn writeU32BE(buf: []u8, off: usize, v: u32) {
    buf[off] = ((v >> 24) & 0xFF) as u8;
    buf[off + 1] = ((v >> 16) & 0xFF) as u8;
    buf[off + 2] = ((v >> 8) & 0xFF) as u8;
    buf[off + 3] = (v & 0xFF) as u8;
}

fn approxEq(a: f32, b: f32, eps: f32): bool {
    const d = a - b;
    return (if (d >= 0.0) d else -d) <= eps;
}

/// Builds a valid minimal TrueType font binary with head, hhea, maxp, hmtx, cmap (format 4), and kern (format 0).
/// Covers ASCII range [start_cp..end_cp] mapped to glyph IDs 1..(end_cp - start_cp + 1).
fn buildSyntheticTtf(
    alloc: std.mem.Allocator,
    upem: u16,
    ascender: i16,
    descender: i16,
    line_gap: i16,
    advance_width: u16,
    start_cp: u16,
    end_cp: u16,
    kern_av: i16
): []u8! {
    const glyph_span = (end_cp - start_cp + 1) as usize;
    const num_glyphs: u16 = (glyph_span + 1) as u16; // +1 for .notdef (gid 0)

    // Table sizes:
    // head: 54 bytes (padded to 56)
    // hhea: 36 bytes
    // maxp: 6 bytes (padded to 8)
    // hmtx: num_glyphs * 4 bytes
    // cmap: 4 (header) + 8 (record) + 14 (fmt4 header) + 4 (endCode: 2 segs) + 2 (reservedPad) + 4 (startCode) + 4 (idDelta) + 4 (idRangeOffset) = 44 bytes
    // kern: 4 (header) + 14 (subtable header) + 6 (1 pair) = 24 bytes
    const num_tables: u16 = 6;
    const header_size: usize = 12 + (num_tables as usize) * 16; // 108 bytes

    const head_off: usize = header_size;
    const head_len: usize = 54;
    const hhea_off: usize = head_off + 56;
    const hhea_len: usize = 36;
    const maxp_off: usize = hhea_off + 36;
    const maxp_len: usize = 6;
    const hmtx_off: usize = maxp_off + 8;
    const hmtx_len: usize = (num_glyphs as usize) * 4;
    const cmap_off: usize = hmtx_off + hmtx_len;
    const cmap_len: usize = 44;
    const kern_off: usize = cmap_off + cmap_len;
    const kern_len: usize = 24;
    const total_size: usize = kern_off + kern_len;

    let buf = try alloc.alloc(u8, total_size);
    @memset(buf, 0);

    // Offset Table
    writeU32BE(buf, 0, 0x00010000); // TrueType sfnt version
    writeU16BE(buf, 4, num_tables);

    // Table Directory entries (sorted by tag)
    const tags: [6][4]u8 = [
        ['c', 'm', 'a', 'p'],
        ['h', 'e', 'a', 'd'],
        ['h', 'h', 'e', 'a'],
        ['h', 'm', 't', 'x'],
        ['k', 'e', 'r', 'n'],
        ['m', 'a', 'x', 'p'],
    ];
    const offs: [6]u32 = [
        cmap_off as u32,
        head_off as u32,
        hhea_off as u32,
        hmtx_off as u32,
        kern_off as u32,
        maxp_off as u32,
    ];
    const lens: [6]u32 = [
        cmap_len as u32,
        head_len as u32,
        hhea_len as u32,
        hmtx_len as u32,
        kern_len as u32,
        maxp_len as u32,
    ];

    let ti: usize = 0;
    while (ti < 6) : (ti += 1) {
        const rec_off = 12 + ti * 16;
        buf[rec_off] = tags[ti][0];
        buf[rec_off + 1] = tags[ti][1];
        buf[rec_off + 2] = tags[ti][2];
        buf[rec_off + 3] = tags[ti][3];
        writeU32BE(buf, rec_off + 4, 0);
        writeU32BE(buf, rec_off + 8, offs[ti]);
        writeU32BE(buf, rec_off + 12, lens[ti]);
    }

    // head table
    writeU32BE(buf, head_off + 12, 0x5F0F3CF5); // magicNumber
    writeU16BE(buf, head_off + 18, upem);

    // hhea table
    writeI16BE(buf, hhea_off + 4, ascender);
    writeI16BE(buf, hhea_off + 6, descender);
    writeI16BE(buf, hhea_off + 8, line_gap);
    writeU16BE(buf, hhea_off + 10, advance_width);
    writeU16BE(buf, hhea_off + 34, num_glyphs);

    // maxp table
    writeU32BE(buf, maxp_off, 0x00010000);
    writeU16BE(buf, maxp_off + 4, num_glyphs);

    // hmtx table
    let gi: usize = 0;
    while (gi < (num_glyphs as usize)) : (gi += 1) {
        writeU16BE(buf, hmtx_off + gi * 4, advance_width);
        writeI16BE(buf, hmtx_off + gi * 4 + 2, 0);
    }

    // cmap table (Platform 3, Encoding 1 -> Format 4)
    writeU16BE(buf, cmap_off, 0); // version
    writeU16BE(buf, cmap_off + 2, 1); // numTables
    writeU16BE(buf, cmap_off + 4, 3); // platformID = Windows
    writeU16BE(buf, cmap_off + 6, 1); // encodingID = Unicode BMP
    writeU32BE(buf, cmap_off + 8, 12); // subtable offset

    const sub = cmap_off + 12;
    writeU16BE(buf, sub, 4); // format 4
    writeU16BE(buf, sub + 2, 32); // length
    writeU16BE(buf, sub + 4, 0); // language
    writeU16BE(buf, sub + 6, 4); // segCountX2 = 2 * 2
    writeU16BE(buf, sub + 8, 4); // searchRange
    writeU16BE(buf, sub + 10, 1); // entrySelector
    writeU16BE(buf, sub + 12, 0); // rangeShift
    // endCode[2]
    writeU16BE(buf, sub + 14, end_cp);
    writeU16BE(buf, sub + 16, 0xFFFF);
    // reservedPad
    writeU16BE(buf, sub + 18, 0);
    // startCode[2]
    writeU16BE(buf, sub + 20, start_cp);
    writeU16BE(buf, sub + 22, 0xFFFF);
    // idDelta[2]: map start_cp -> gid 1 (delta = (1 - start_cp) mod 65536)
    const delta_u32: u32 = (65536 + 1 - (start_cp as u32)) & 0xFFFF;
    writeU16BE(buf, sub + 24, delta_u32 as u16);
    writeU16BE(buf, sub + 26, 1);
    // idRangeOffset[2]
    writeU16BE(buf, sub + 28, 0);
    writeU16BE(buf, sub + 30, 0);

    // kern table (Format 0 with 1 pair: 'A' + 'V' if in range)
    writeU16BE(buf, kern_off, 0); // version
    writeU16BE(buf, kern_off + 2, 1); // nTables
    const ksub = kern_off + 4;
    writeU16BE(buf, ksub, 0); // subtable version
    writeU16BE(buf, ksub + 2, 20); // length
    writeU16BE(buf, ksub + 4, 0x0001); // coverage: format 0, horizontal
    writeU16BE(buf, ksub + 6, 1); // nPairs
    writeU16BE(buf, ksub + 8, 6); // searchRange
    writeU16BE(buf, ksub + 10, 0); // entrySelector
    writeU16BE(buf, ksub + 12, 0); // rangeShift
    const gid_a: u16 = if ('A' >= start_cp && 'A' <= end_cp) (('A' - start_cp + 1) as u16) else 1;
    const gid_v: u16 = if ('V' >= start_cp && 'V' <= end_cp) (('V' - start_cp + 1) as u16) else 2;
    writeU16BE(buf, ksub + 14, gid_a);
    writeU16BE(buf, ksub + 16, gid_v);
    writeI16BE(buf, ksub + 18, kern_av);

    return buf;
}

test("parley: FontContext synthetic TTF registration, metrics, kerning, and fallback chain", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    // Register Regular (400) Latin font: upem=1000, asc=800, desc=-200, gap=100, adv=500, kern('A','V')=-80
    const ttf_reg = try buildSyntheticTtf(alloc, 1000, 800, -200, 100, 500, 0x20, 0x7E, -80);
    defer alloc.free(ttf_reg);
    const id_reg = try fctx.registerFontBytes("Inter", FontWeight.NORMAL, FontStyle.normal(), ttf_reg);

    // Register Bold (700) Latin font with wider advance=600
    const ttf_bold = try buildSyntheticTtf(alloc, 1000, 850, -200, 100, 600, 0x20, 0x7E, -60);
    defer alloc.free(ttf_bold);
    const id_bold = try fctx.registerFontBytes("Inter", FontWeight.BOLD, FontStyle.normal(), ttf_bold);

    // Register CJK-only fallback font covering U+4E00..U+4E20 with advance=1000
    const ttf_cjk = try buildSyntheticTtf(alloc, 1000, 880, -120, 0, 1000, 0x4E00, 0x4E20, 0);
    defer alloc.free(ttf_cjk);
    const id_cjk = try fctx.registerFontBytes("Noto CJK", FontWeight.NORMAL, FontStyle.normal(), ttf_cjk);

    try fctx.registerGenericAlias(.SansSerif, "Inter");
    expect_eq(fctx.faceCount(), 3);

    // Weight matching via generic alias
    const stack_sans = FontStack.fromGeneric(.SansSerif);
    const resolved_reg = fctx.resolveFont(stack_sans, FontWeight.NORMAL, FontStyle.normal(), 'A');
    expect_eq(resolved_reg.?, id_reg);

    const resolved_bold = fctx.resolveFont(stack_sans, FontWeight.BOLD, FontStyle.normal(), 'A');
    expect_eq(resolved_bold.?, id_bold);

    // Cmap fallback: '一' (U+4E00) is not in Inter, must fall back to Noto CJK
    const resolved_cjk = fctx.resolveFont(stack_sans, FontWeight.NORMAL, FontStyle.normal(), 0x4E00);
    expect_eq(resolved_cjk.?, id_cjk);

    // Verify real TTF metrics scaled to 20px
    const m20 = fctx.scaledMetrics(id_reg, 20.0);
    expect_eq(approxEq(m20.ascent, 16.0, 0.01), true);
    expect_eq(approxEq(m20.descent, 4.0, 0.01), true);
    expect_eq(approxEq(m20.leading, 2.0, 0.01), true);
    expect_eq(approxEq(m20.line_height, 22.0, 0.01), true);

    // Verify real hmtx glyph advance & kerning
    const ga = fctx.measureGlyph(id_reg, 20.0, 'A', false);
    const gv = fctx.measureGlyph(id_reg, 20.0, 'V', false);
    expect_eq(ga.is_fallback, false);
    expect_eq(approxEq(ga.advance, 10.0, 0.01), true);
    const kern = fctx.measureKerning(id_reg, 20.0, ga.glyph_id, gv.glyph_id);
    expect_eq(approxEq(kern, -1.6, 0.01), true);

    // Fallback metrics when no font is matched
    const fb = FontMetrics.fallback(16.0);
    expect_eq(approxEq(fb.ascent, 12.8, 0.01), true);
    expect_eq(approxEq(fb.descent, 3.2, 0.01), true);
    expect_eq(approxEq(fb.line_height, 19.2, 0.01), true);

    // Fault-tolerant system font scan must never crash
    const sys_loaded = fctx.registerSystemFonts();
    expect_eq(sys_loaded >= 0, true);
});

test("parley: RangedBuilder multi-style spans, kerning, and WhiteSpaceCollapse", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    const ttf = try buildSyntheticTtf(alloc, 1000, 800, -200, 0, 500, 0x20, 0x7E, -100);
    defer alloc.free(ttf);
    * = try fctx.registerFontBytes("TestSans", FontWeight.NORMAL, FontStyle.normal(), ttf);
    try fctx.registerGenericAlias(.SansSerif, "TestSans");

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();

    let def_style = TextStyle.default();
    def_style.font_size = 20.0;
    def_style.brush = TextBrush.withUserId(0x112233FF, 1);
    builder.pushDefaultStyle(def_style);

    let hi_style = def_style;
    hi_style.font_size = 30.0;
    hi_style.underline = true;
    hi_style.brush = TextBrush.withUserId(0xFF0000FF, 2);
    try builder.pushStyleRange(3, 6, hi_style);

    let layout = Layout.init(alloc);
    defer layout.deinit();

    // "AV   hi" -> multiple spaces collapsed into 1 space
    try builder.buildInto(&fctx, "AV   hi", &layout);
    try layout.breakAllLines(null);

    expect_eq(layout.lineCount(), 1);
    const line = &layout.lines()[0];
    // Expect at least 2 distinct GlyphRuns due to different font_size/brush/underline
    expect_eq(line.items.len >= 2, true);

    // Verify kerning applied between 'A' (10px) and 'V' (10px - 2px kern = 8px)
    switch (line.items[0]) {
        .GlyphRun => |gr| {
            expect_eq(gr.style.brush.user_id, 1);
            expect_eq(approxEq(gr.glyphs[0].advance, 10.0, 0.01), true);
            expect_eq(approxEq(gr.glyphs[1].advance, 8.0, 0.01), true);
        },
        .InlineBox => {
            expect_eq(false, true);
        },
    }
});

test("parley: InlineBox mixing and VerticalAlign baseline positioning", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();

    let st = TextStyle.default();
    st.font_size = 20.0;
    st.line_height = LineHeight.absolute(40.0);
    builder.pushDefaultStyle(st);

    // Insert 4 inline boxes with different VerticalAlign modes
    try builder.pushInlineBox(InlineBox{
        id: 101,
        index: 2,
        width: 24.0,
        height: 16.0,
        kind: .InPlace,
        vertical_align: .Baseline,
    });
    try builder.pushInlineBox(InlineBox{
        id: 102,
        index: 4,
        width: 20.0,
        height: 12.0,
        kind: .InPlace,
        vertical_align: .Top,
    });
    try builder.pushInlineBox(InlineBox{
        id: 103,
        index: 6,
        width: 20.0,
        height: 12.0,
        kind: .InPlace,
        vertical_align: .Bottom,
    });
    try builder.pushInlineBox(InlineBox{
        id: 104,
        index: 6,
        width: 10.0,
        height: 10.0,
        kind: .Custom,
        vertical_align: VerticalAlign{ Offset: 5.0 },
    });

    let layout = Layout.init(alloc);
    defer layout.deinit();

    try builder.buildInto(&fctx, "Hi  go", &layout);
    try layout.breakAllLines(null);

    expect_eq(layout.lineCount(), 1);
    const ln = &layout.lines()[0];

    let found_base = false;
    let found_top = false;
    let found_bot = false;
    let found_off = false;
    let y_base: f32 = 0.0;
    let y_top: f32 = 0.0;
    let y_bot: f32 = 0.0;
    let y_off: f32 = 0.0;

    for (it of ln.items) {
        switch (it) {
            .InlineBox => |ib| {
                if (ib.id == 101) { found_base = true; y_base = ib.y; }
                if (ib.id == 102) { found_top = true; y_top = ib.y; }
                if (ib.id == 103) { found_bot = true; y_bot = ib.y; }
                if (ib.id == 104) { found_off = true; y_off = ib.y; }
            },
            .GlyphRun => {},
        }
    }

    expect_eq(found_base && found_top && found_bot && found_off, true);
    // Top must be at line top (0.0), Bottom at line_height - box_height (40 - 12 = 28)
    expect_eq(approxEq(y_top, 0.0, 0.01), true);
    expect_eq(approxEq(y_bot, 28.0, 0.01), true);
    // Baseline box sits at baseline - height
    expect_eq(approxEq(y_base, ln.metrics.baseline - 16.0, 0.01), true);
    // Offset(5.0) shifts upward by 5px relative to baseline - height
    expect_eq(approxEq(y_off, ln.metrics.baseline - 10.0 - 5.0, 0.01), true);
});

test("parley: min-content and max-content ContentWidths with InlineBox and explicit breaks", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    // Monospace synthetic TTF: every glyph = 10px at font_size=20
    const ttf = try buildSyntheticTtf(alloc, 1000, 800, -200, 0, 500, 0x20, 0x7E, 0);
    defer alloc.free(ttf);
    * = try fctx.registerFontBytes("MonoTest", FontWeight.NORMAL, FontStyle.normal(), ttf);
    try fctx.registerGenericAlias(.Monospace, "MonoTest");

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();

    let st = TextStyle.default();
    st.font_stack = FontStack.fromGeneric(.Monospace);
    st.font_size = 20.0;
    st.white_space_collapse = .PreserveBreaks;
    builder.pushDefaultStyle(st);

    // Inline box of width 75px
    try builder.pushInlineBox(InlineBox{
        id: 1,
        index: 5,
        width: 75.0,
        height: 20.0,
        kind: .InPlace,
        vertical_align: VerticalAlign.default(),
    });

    let layout = Layout.init(alloc);
    defer layout.deinit();

    // Line 1: "hi" (20) + " " (10) + "ab" (20) + [75] = 125px
    // Line 2: "superlong" (90px)
    try builder.buildInto(&fctx, "hi ab\nsuperlong", &layout);
    const cw = layout.calculateContentWidths(IndentOptions.default());

    // Longest unbreakable token is "superlong" = 90px (> 75px inline box)
    expect_eq(approxEq(cw.min, 90.0, 0.01), true);
    // Longest line without wrapping is Line 1 = 125px
    expect_eq(approxEq(cw.max, 125.0, 0.01), true);
});

test("parley: incremental LineBreaker with varying per-line widths (float avoidance) and maxHeight", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    const ttf = try buildSyntheticTtf(alloc, 1000, 800, -200, 0, 500, 0x20, 0x7E, 0);
    defer alloc.free(ttf);
    * = try fctx.registerFontBytes("MonoTest", FontWeight.NORMAL, FontStyle.normal(), ttf);
    try fctx.registerGenericAlias(.Monospace, "MonoTest");

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();
    let st = TextStyle.default();
    st.font_stack = FontStack.fromGeneric(.Monospace);
    st.font_size = 20.0; // 10px per char
    builder.pushDefaultStyle(st);

    let layout = Layout.init(alloc);
    defer layout.deinit();

    // "one two three four five"
    try builder.buildInto(&fctx, "one two three four five", &layout);

    // Line 0: narrow float slot = 45px -> fits "one" (30px)
    // Line 1: wide slot = 160px -> fits "two three four" (140px)
    // Line 2: remaining "five" (40px)
    let breaker = layout.breakLines();
    const y0 = try breaker.breakNext(45.0);
    expect_eq(y0 != null, true);
    const y1 = try breaker.breakNext(160.0);
    expect_eq(y1 != null, true);
    const y2 = try breaker.breakNext(160.0);
    expect_eq(y2 != null, true);
    const y3 = try breaker.breakNext(160.0);
    expect_eq(y3 == null, true);
    breaker.finish();

    expect_eq(layout.lineCount(), 3);
    expect_eq(approxEq(layout.lines()[0].metrics.advance, 30.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[1].metrics.advance, 140.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[2].metrics.advance, 40.0, 0.01), true);

    // Test maxHeight yielding MaxHeightExceeded
    let breaker2 = layout.breakLines();
    breaker2.setMaxHeight(25.0); // line_height is 20px -> 2nd line exceeds 25px
    const m0 = try breaker2.breakNext(45.0);
    expect_eq(m0 != null, true);
    const m1 = try breaker2.breakNext(160.0);
    let hit_max_h = false;
    if (yd := m1) {
        switch (yd) {
            .MaxHeightExceeded => { hit_max_h = true; },
            else => {},
        }
    }
    expect_eq(hit_max_h, true);
    breaker2.finish();
    expect_eq(layout.lineCount(), 1);
});

test("parley: OverflowWrap, WordBreak, and CJK line breaking", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    const ttf = try buildSyntheticTtf(alloc, 1000, 800, -200, 0, 500, 0x20, 0x7E, 0);
    defer alloc.free(ttf);
    * = try fctx.registerFontBytes("MonoTest", FontWeight.NORMAL, FontStyle.normal(), ttf);
    try fctx.registerGenericAlias(.Monospace, "MonoTest");

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    // 1. OverflowWrap.BreakWord emergency breaks an overlong word
    {
        let builder = lctx.rangedBuilder(.Ltr);
        defer builder.deinit();
        let st = TextStyle.default();
        st.font_stack = FontStack.fromGeneric(.Monospace);
        st.font_size = 20.0; // 10px/char
        st.overflow_wrap = .BreakWord;
        builder.pushDefaultStyle(st);

        let layout = Layout.init(alloc);
        defer layout.deinit();
        try builder.buildInto(&fctx, "abcdefghij", &layout); // 100px
        try layout.breakAllLines(45.0); // 4 chars per line -> 3 lines (4, 4, 2)

        expect_eq(layout.lineCount(), 3);
        expect_eq(layout.lines()[0].break_reason == .Emergency, true);
        expect_eq(approxEq(layout.lines()[0].metrics.advance, 40.0, 0.01), true);
    }

    // 2. CJK breaking: Normal allows breaking between CJK characters; KeepAll does not
    {
        let builder = lctx.rangedBuilder(.Ltr);
        defer builder.deinit();
        let st = TextStyle.default();
        st.font_size = 20.0; // fallback CJK advance = 20px each
        st.word_break = .Normal;
        builder.pushDefaultStyle(st);

        let layout = Layout.init(alloc);
        defer layout.deinit();
        try builder.buildInto(&fctx, "人工智能排版", &layout); // 6 chars * 20px = 120px
        try layout.breakAllLines(65.0); // 3 chars per line -> 2 lines

        expect_eq(layout.lineCount(), 2);
        expect_eq(approxEq(layout.lines()[0].metrics.advance, 60.0, 0.01), true);
        expect_eq(approxEq(layout.lines()[1].metrics.advance, 60.0, 0.01), true);
    }

    {
        let builder = lctx.rangedBuilder(.Ltr);
        defer builder.deinit();
        let st = TextStyle.default();
        st.font_size = 20.0;
        st.word_break = .KeepAll;
        st.overflow_wrap = .Normal;
        builder.pushDefaultStyle(st);

        let layout = Layout.init(alloc);
        defer layout.deinit();
        try builder.buildInto(&fctx, "人工智能排版", &layout);
        try layout.breakAllLines(65.0); // KeepAll + Normal overflow_wrap keeps on 1 line

        expect_eq(layout.lineCount(), 1);
    }
});

test("parley: BiDi LTR/RTL/Auto paragraph detection and UAX #9 L2 visual reordering", () => {
    const alloc = std.heap.page_allocator;

    // Auto detects RTL when starting with Hebrew ("שלום")
    let p_rtl = try resolveBidiParagraph(alloc, "שלום abc", .Auto);
    defer p_rtl.deinit();
    expect_eq(p_rtl.base_level, 1);
    expect_eq(p_rtl.isRtl(), true);

    // Auto detects LTR when starting with Latin ("hi שלום")
    let p_ltr = try resolveBidiParagraph(alloc, "hi שלום", .Auto);
    defer p_ltr.deinit();
    expect_eq(p_ltr.base_level, 0);
    expect_eq(p_ltr.isRtl(), false);

    // Verify L2 visual reorder of levels [0, 0, 1, 1, 1] -> [0, 1, 4, 3, 2]
    const lvls: [5]u8 = [0, 0, 1, 1, 1];
    const order = try reorderVisualRuns(alloc, lvls[0..5]);
    defer alloc.free(order);
    expect_eq(order[0], 0);
    expect_eq(order[1], 1);
    expect_eq(order[2], 4);
    expect_eq(order[3], 3);
    expect_eq(order[4], 2);

    // Full layout with mixed LTR + Hebrew verifies GlyphRun.is_rtl separation
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();
    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();
    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();
    builder.pushDefaultStyle(TextStyle.default());

    let layout = Layout.init(alloc);
    defer layout.deinit();
    try builder.buildInto(&fctx, "ab של", &layout);
    try layout.breakAllLines(null);

    expect_eq(layout.lineCount(), 1);
    let saw_ltr = false;
    let saw_rtl = false;
    for (it of layout.lines()[0].items) {
        switch (it) {
            .GlyphRun => |gr| {
                if (gr.is_rtl) saw_rtl = true else saw_ltr = true;
            },
            .InlineBox => {},
        }
    }
    expect_eq(saw_ltr && saw_rtl, true);
});

test("parley: Alignment (Start, End, Center, Justify), RTL mirroring, and text-indent", () => {
    const alloc = std.heap.page_allocator;
    let fctx = FontContext.init(alloc);
    defer fctx.deinit();

    const ttf = try buildSyntheticTtf(alloc, 1000, 800, -200, 0, 500, 0x20, 0x7E, 0);
    defer alloc.free(ttf);
    * = try fctx.registerFontBytes("MonoTest", FontWeight.NORMAL, FontStyle.normal(), ttf);
    try fctx.registerGenericAlias(.Monospace, "MonoTest");

    let lctx = LayoutContext.init(alloc);
    defer lctx.deinit();

    let builder = lctx.rangedBuilder(.Ltr);
    defer builder.deinit();
    let st = TextStyle.default();
    st.font_stack = FontStack.fromGeneric(.Monospace);
    st.font_size = 20.0; // 10px per char
    builder.pushDefaultStyle(st);

    let layout = Layout.init(alloc);
    defer layout.deinit();

    // "aa bb cc dd" -> at max_advance=60px:
    // Line 0: "aa bb" (50px) + trailing space
    // Line 1: "cc dd" (50px) (last line)
    try builder.buildInto(&fctx, "aa bb cc dd", &layout);
    try layout.breakAllLines(60.0);
    expect_eq(layout.lineCount(), 2);

    // Center alignment inside 100px container -> offset = (100 - 50) / 2 = 25.0
    layout.alignLines(100.0, .Center, AlignmentOptions.default());
    expect_eq(approxEq(layout.lines()[0].metrics.offset, 25.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[1].metrics.offset, 25.0, 0.01), true);

    // End alignment in LTR -> offset = 100 - 50 = 50.0
    layout.alignLines(100.0, .End, AlignmentOptions.default());
    expect_eq(approxEq(layout.lines()[0].metrics.offset, 50.0, 0.01), true);

    // Justify alignment in 100px container:
    // Line 0 (non-last) stretches to 100px; Line 1 (last line) stays at Start (0px, advance 50px)
    layout.alignLines(100.0, .Justify, AlignmentOptions.default());
    expect_eq(approxEq(layout.lines()[0].metrics.offset, 0.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[0].metrics.advance, 100.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[1].metrics.offset, 0.0, 0.01), true);
    expect_eq(approxEq(layout.lines()[1].metrics.advance, 50.0, 0.01), true);

    // RTL Start alignment mirrors to Right edge
    let rtl_builder = lctx.rangedBuilder(.Rtl);
    defer rtl_builder.deinit();
    rtl_builder.pushDefaultStyle(st);

    let rtl_layout = Layout.init(alloc);
    defer rtl_layout.deinit();
    try rtl_builder.buildInto(&fctx, "hi", &rtl_layout); // 20px
    rtl_layout.setTextIndent(10.0, IndentOptions.default());
    try rtl_layout.breakAllLines(100.0);
    rtl_layout.alignLines(100.0, .Start, AlignmentOptions.default());
    // RTL Start -> Right edge minus advance (20) minus indent (10) = 70.0
    expect_eq(approxEq(rtl_layout.lines()[0].metrics.offset, 70.0, 0.01), true);

    // LTR first-line text-indent
    let ind_layout = Layout.init(alloc);
    defer ind_layout.deinit();
    try builder.buildInto(&fctx, "aa bb cc dd", &ind_layout);
    ind_layout.setTextIndent(15.0, IndentOptions.default());
    try ind_layout.breakAllLines(70.0);
    ind_layout.alignLines(100.0, .Start, AlignmentOptions.default());
    expect_eq(approxEq(ind_layout.lines()[0].metrics.offset, 15.0, 0.01), true);
    expect_eq(approxEq(ind_layout.lines()[1].metrics.offset, 0.0, 0.01), true);
});

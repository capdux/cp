// Comprehensive unit tests for cap:css CSS Grid Level 1 & Level 2 Typed Template Parser
// (lib/css/gridTemplate.cp) with std.testing.allocator 0-byte leak verification.

const std = @import("std");
import { test, expect, expectError } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    GridTemplateError,
    GridTrackUnit,
    GridTrackBreadth,
    GridTrackSizingKind,
    GridTrackSizingFunc,
    GridRepeatMode,
    GridRepeatKind,
    GridLineNames,
    GridTrackEntryKind,
    GridTrackEntry,
    GridSubgridItemKind,
    GridSubgridLineList,
    GridTemplateTrackListKind,
    GridTemplateTrackList,
    GridAreaRect,
    GridTemplateAreas,
    GridLinePlacementKind,
    GridLinePlacement,
    GridTrackPlacementPair,
    GridAreaShorthand,
    parseGridTemplateTracks,
    parseGridAutoTracks,
    serializeGridTemplateTracks,
    parseGridTemplateAreas,
    parseGridLinePlacement,
    parseGridTrackPlacementPair,
    parseGridAreaShorthand,
} from "../../lib/css/gridTemplate.cp";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const d = if (a >= b) a - b else b - a;
    return d <= eps;
}

// ============================================================================
// 1. Track Units, Sizing Functions, Repeat & Serialization
// ============================================================================

test("gridTemplate: basic tracks, units, minmax, fit-content, calc and serialization", () => {
    const alloc = std.testing.allocator;

    const none_list = parseGridTemplateTracks(alloc, "  NONE  ")?;
    expect(none_list.isNone()).toBe(true);
    const none_ser = serializeGridTemplateTracks(alloc, &none_list)?;
    expect(none_ser.asSlice()).toEqual("none");

    const list = parseGridTemplateTracks(
        alloc,
        "100px 25% 1.5fr 2em 1.25rem 10vw 20vh auto min-content max-content 0 calc(100% - 20px)",
    )?;
    expect(list.isExplicit()).toBe(true);
    expect(list.entryCount()).toBe(12);
    expect(list.lineSlotCount()).toBe(13);

    const e0 = list.entryAt(0).?;
    expect(e0.kind == .Track).toBe(true);
    expect(e0.sizing.kind == .Single).toBe(true);
    expect(e0.sizing.breadth.unit == .Px).toBe(true);
    expect(approxEq(e0.sizing.breadth.value, 100.0, 1e-6)).toBe(true);

    expect(list.entryAt(1).?.sizing.breadth.unit == .Percent).toBe(true);
    expect(list.entryAt(2).?.sizing.breadth.unit == .Fr).toBe(true);
    expect(approxEq(list.entryAt(2).?.sizing.breadth.value, 1.5, 1e-6)).toBe(true);
    expect(list.entryAt(3).?.sizing.breadth.unit == .Em).toBe(true);
    expect(list.entryAt(4).?.sizing.breadth.unit == .Rem).toBe(true);
    expect(list.entryAt(5).?.sizing.breadth.unit == .Vw).toBe(true);
    expect(list.entryAt(6).?.sizing.breadth.unit == .Vh).toBe(true);
    expect(list.entryAt(7).?.sizing.breadth.unit == .Auto).toBe(true);
    expect(list.entryAt(8).?.sizing.breadth.unit == .MinContent).toBe(true);
    expect(list.entryAt(9).?.sizing.breadth.unit == .MaxContent).toBe(true);
    expect(list.entryAt(10).?.sizing.breadth.unit == .Px).toBe(true);
    expect(approxEq(list.entryAt(10).?.sizing.breadth.value, 0.0, 1e-6)).toBe(true);

    const e11 = list.entryAt(11).?;
    expect(e11.sizing.breadth.unit == .Calc).toBe(true);
    expect(list.breadthCalcExpr(e11.sizing.breadth)).toEqual("calc(100% - 20px)");

    const ser = list.serialize(alloc)?;
    expect(ser.asSlice()).toEqual(
        "100px 25% 1.5fr 2em 1.25rem 10vw 20vh auto min-content max-content 0px calc(100% - 20px)",
    );

    // fit-content & minmax combinations
    const mm_fc = parseGridTemplateTracks(
        alloc,
        "fit-content(40%) minmax(min-content, max-content) minmax(calc(10% + 5px), 2fr) fit-content(calc(50% - 10px))",
    )?;
    expect(mm_fc.entryCount()).toBe(4);

    const fc0 = mm_fc.entryAt(0).?.sizing;
    expect(fc0.kind == .FitContent).toBe(true);
    const fc0_lim = fc0.fitContentLimit().?;
    expect(fc0_lim.unit == .Percent).toBe(true);
    expect(approxEq(fc0_lim.value, 40.0, 1e-6)).toBe(true);

    const mm1 = mm_fc.entryAt(1).?.sizing;
    expect(mm1.kind == .MinMax).toBe(true);
    expect(mm1.minBreadth().unit == .MinContent).toBe(true);
    expect(mm1.maxBreadth().unit == .MaxContent).toBe(true);

    const mm2 = mm_fc.entryAt(2).?.sizing;
    expect(mm2.kind == .MinMax).toBe(true);
    expect(mm2.minBreadth().unit == .Calc).toBe(true);
    expect(mm_fc.breadthCalcExpr(mm2.minBreadth())).toEqual("calc(10% + 5px)");
    expect(mm2.maxBreadth().unit == .Fr).toBe(true);

    const ser_mm = serializeGridTemplateTracks(alloc, &mm_fc)?;
    expect(ser_mm.asSlice()).toEqual(
        "fit-content(40%) minmax(min-content, max-content) minmax(calc(10% + 5px), 2fr) fit-content(calc(50% - 10px))",
    );
});

test("gridTemplate: repeat(N), repeat(auto-fill), repeat(auto-fit) with inner line names", () => {
    const alloc = std.testing.allocator;

    const r1 = parseGridTemplateTracks(alloc, "repeat(3, 1fr)")?;
    expect(r1.entryCount()).toBe(1);
    expect(r1.staticTrackCount()).toBe(3);
    expect(r1.hasAutoRepeat()).toBe(false);
    const e1 = r1.entryAt(0).?;
    expect(e1.kind == .Repeat).toBe(true);
    expect(e1.repeat_kind.mode == .Fixed).toBe(true);
    expect(e1.repeat_kind.count).toBe(3);
    expect(r1.repeatTracksOf(e1).len).toBe(1);
    expect(r1.repeatTracksOf(e1)[0].breadth.unit == .Fr).toBe(true);
    const s_r1 = r1.serialize(alloc)?;
    expect(s_r1.asSlice()).toEqual("repeat(3, 1fr)");

    const r2 = parseGridTemplateTracks(alloc, "repeat(auto-fill, minmax(100px, 1fr))")?;
    expect(r2.hasAutoRepeat()).toBe(true);
    expect(r2.hasAutoFit()).toBe(false);
    const e2 = r2.entryAt(0).?;
    expect(e2.repeat_kind.mode == .AutoFill).toBe(true);
    const rt2 = r2.repeatTracksOf(e2);
    expect(rt2.len).toBe(1);
    expect(rt2[0].kind == .MinMax).toBe(true);
    expect(rt2[0].minBreadth().unit == .Px).toBe(true);
    expect(rt2[0].maxBreadth().unit == .Fr).toBe(true);
    const s_r2 = r2.serialize(alloc)?;
    expect(s_r2.asSlice()).toEqual("repeat(auto-fill, minmax(100px, 1fr))");

    const r3 = parseGridTemplateTracks(alloc, "repeat(auto-fit, [a] 50px [b])")?;
    expect(r3.hasAutoRepeat()).toBe(true);
    expect(r3.hasAutoFit()).toBe(true);
    const e3 = r3.entryAt(0).?;
    expect(e3.repeat_kind.mode == .AutoFit).toBe(true);
    const rl3 = r3.repeatLineNamesOf(e3);
    expect(rl3.len).toBe(2);
    expect(r3.lineNameCount(rl3[0])).toBe(1);
    expect(r3.lineNameAt(rl3[0], 0)).toEqual("a");
    expect(r3.lineNameCount(rl3[1])).toBe(1);
    expect(r3.lineNameAt(rl3[1], 0)).toEqual("b");
    const s_r3 = r3.serialize(alloc)?;
    expect(s_r3.asSlice()).toEqual("repeat(auto-fit, [a] 50px [b])");
});

// ============================================================================
// 2. Named Lines, Adjacent Merging & Auto Tracks
// ============================================================================

test("gridTemplate: named lines, duplicate names, adjacent block merging and auto tracks", () => {
    const alloc = std.testing.allocator;

    const named = parseGridTemplateTracks(
        alloc,
        "[header-start main-start] 1fr [main-end]",
    )?;
    expect(named.entryCount()).toBe(1);
    expect(named.lineSlotCount()).toBe(2);

    const s0 = named.lineSlotAt(0);
    expect(named.lineNameCount(s0)).toBe(2);
    expect(named.lineNameAt(s0, 0)).toEqual("header-start");
    expect(named.lineNameAt(s0, 1)).toEqual("main-start");
    expect(named.hasLineName(s0, "main-start")).toBe(true);
    expect(named.hasLineName(s0, "missing")).toBe(false);

    const s1 = named.lineSlotAt(1);
    expect(named.lineNameCount(s1)).toBe(1);
    expect(named.lineNameAt(s1, 0)).toEqual("main-end");
    const s_named = named.serialize(alloc)?;
    expect(s_named.asSlice()).toEqual("[header-start main-start] 1fr [main-end]");

    // Merge adjacent `[a] [b c]` blocks and preserve duplicate names
    const merged = parseGridTemplateTracks(alloc, "[a] [b a] 100px [d] [e]")?;
    expect(merged.lineNameCount(merged.lineSlotAt(0))).toBe(3);
    expect(merged.lineNameAt(merged.lineSlotAt(0), 0)).toEqual("a");
    expect(merged.lineNameAt(merged.lineSlotAt(0), 1)).toEqual("b");
    expect(merged.lineNameAt(merged.lineSlotAt(0), 2)).toEqual("a");
    expect(merged.lineNameCount(merged.lineSlotAt(1))).toBe(2);
    expect(merged.lineNameAt(merged.lineSlotAt(1), 0)).toEqual("d");
    expect(merged.lineNameAt(merged.lineSlotAt(1), 1)).toEqual("e");
    const s_merged = merged.serialize(alloc)?;
    expect(s_merged.asSlice()).toEqual("[a b a] 100px [d e]");

    // grid-auto-columns / grid-auto-rows
    const auto_tracks = parseGridAutoTracks(alloc, "50px minmax(100px, auto) fit-content(30%) 1fr")?;
    expect(auto_tracks.entryCount()).toBe(4);
    expect(auto_tracks.entryAt(0).?.sizing.breadth.unit == .Px).toBe(true);
    expect(auto_tracks.entryAt(1).?.sizing.kind == .MinMax).toBe(true);
    expect(auto_tracks.entryAt(2).?.sizing.kind == .FitContent).toBe(true);
    expect(auto_tracks.entryAt(3).?.sizing.breadth.unit == .Fr).toBe(true);

    // Invalid track & auto-track rejections
    expectError(parseGridTemplateTracks(alloc, "repeat(2, repeat(2, 1fr))"), GridTemplateError.NestedRepeatNotAllowed);
    expectError(parseGridTemplateTracks(alloc, "repeat(auto-fill, 10px) repeat(auto-fit, 20px)"), GridTemplateError.MultipleAutoRepeatNotAllowed);
    expectError(parseGridTemplateTracks(alloc, "repeat(0, 1fr)"), GridTemplateError.InvalidRepeatCount);
    expectError(parseGridTemplateTracks(alloc, "repeat(auto-fill, 1fr)"), GridTemplateError.InvalidRepeatTrackList);
    expectError(parseGridTemplateTracks(alloc, "minmax(1fr, 100px)"), GridTemplateError.InvalidMinMax);
    expectError(parseGridTemplateTracks(alloc, "fit-content(1fr)"), GridTemplateError.InvalidFitContent);
    expectError(parseGridTemplateTracks(alloc, "[span] 1fr"), GridTemplateError.InvalidLineNames);
    expectError(parseGridTemplateTracks(alloc, "[only-line]"), GridTemplateError.InvalidTrackSizing);
    expectError(parseGridAutoTracks(alloc, "repeat(2, 100px)"), GridTemplateError.InvalidTrackSizing);
    expectError(parseGridAutoTracks(alloc, "[a] 100px"), GridTemplateError.UnexpectedToken);
    expectError(parseGridAutoTracks(alloc, "subgrid"), GridTemplateError.InvalidTrackSizing);
});

// ============================================================================
// 3. CSS Grid Level 2 `subgrid`
// ============================================================================

test("gridTemplate: subgrid line-name lists and repeat(N / auto-fill)", () => {
    const alloc = std.testing.allocator;

    const sg0 = parseGridTemplateTracks(alloc, "subgrid")?;
    expect(sg0.isSubgrid()).toBe(true);
    expect(sg0.subgrid.itemCount()).toBe(0);
    expect(sg0.subgrid.hasAutoFill()).toBe(false);
    const s_sg0 = sg0.serialize(alloc)?;
    expect(s_sg0.asSlice()).toEqual("subgrid");

    // Distinct adjacent `[a] [b c]` must NOT merge in subgrid
    const sg1 = parseGridTemplateTracks(alloc, "subgrid [a] [b c]")?;
    expect(sg1.isSubgrid()).toBe(true);
    expect(sg1.subgrid.itemCount()).toBe(2);
    expect(sg1.subgrid.items.items[0].kind == .LineNames).toBe(true);
    expect(sg1.lineNameCount(sg1.subgrid.items.items[0].line_names)).toBe(1);
    expect(sg1.lineNameAt(sg1.subgrid.items.items[0].line_names, 0)).toEqual("a");
    expect(sg1.lineNameCount(sg1.subgrid.items.items[1].line_names)).toBe(2);
    expect(sg1.lineNameAt(sg1.subgrid.items.items[1].line_names, 0)).toEqual("b");
    expect(sg1.lineNameAt(sg1.subgrid.items.items[1].line_names, 1)).toEqual("c");
    const s_sg1 = sg1.serialize(alloc)?;
    expect(s_sg1.asSlice()).toEqual("subgrid [a] [b c]");

    const sg2 = parseGridTemplateTracks(alloc, "subgrid repeat(2, [x y])")?;
    expect(sg2.subgrid.itemCount()).toBe(1);
    const it2 = sg2.subgrid.items.items[0];
    expect(it2.kind == .Repeat).toBe(true);
    expect(it2.repeat_kind.mode == .Fixed).toBe(true);
    expect(it2.repeat_kind.count).toBe(2);
    const rl2 = sg2.subgrid.repeatLinesOf(it2);
    expect(rl2.len).toBe(1);
    expect(sg2.lineNameAt(rl2[0], 0)).toEqual("x");
    expect(sg2.lineNameAt(rl2[0], 1)).toEqual("y");
    const s_sg2 = sg2.serialize(alloc)?;
    expect(s_sg2.asSlice()).toEqual("subgrid repeat(2, [x y])");

    const sg3 = parseGridTemplateTracks(alloc, "subgrid [start] repeat(auto-fill, [col] []) [end]")?;
    expect(sg3.subgrid.hasAutoFill()).toBe(true);
    expect(sg3.subgrid.itemCount()).toBe(3);
    const s_sg3 = sg3.serialize(alloc)?;
    expect(s_sg3.asSlice()).toEqual("subgrid [start] repeat(auto-fill, [col] []) [end]");

    // Invalid subgrid cases
    expectError(parseGridTemplateTracks(alloc, "subgrid repeat(auto-fit, [a])"), GridTemplateError.InvalidSubgridSyntax);
    expectError(
        parseGridTemplateTracks(alloc, "subgrid repeat(auto-fill, [a]) repeat(auto-fill, [b])"),
        GridTemplateError.MultipleAutoRepeatNotAllowed,
    );
    expectError(parseGridTemplateTracks(alloc, "subgrid 100px"), GridTemplateError.InvalidSubgridSyntax);
});

// ============================================================================
// 4. `grid-template-areas` Solid Rectangle Parsing & Error Validation
// ============================================================================

test("gridTemplate: grid-template-areas valid rectangles and malformed rejections", () => {
    const alloc = std.testing.allocator;

    const none_areas = parseGridTemplateAreas(alloc, "none")?;
    expect(none_areas.isNone()).toBe(true);
    expect(none_areas.areaCount()).toBe(0);

    const areas = parseGridTemplateAreas(
        alloc,
        "\"header header header\" \"nav main .\" 'footer footer ...'",
    )?;
    expect(areas.rows).toBe(3);
    expect(areas.cols).toBe(3);
    expect(areas.areaCount()).toBe(4);

    const hdr = areas.findArea("header").?;
    expect(hdr.name).toEqual("header");
    expect(hdr.row_start).toBe(1);
    expect(hdr.row_end).toBe(2);
    expect(hdr.col_start).toBe(1);
    expect(hdr.col_end).toBe(4);

    const nav = areas.findArea("nav").?;
    expect(nav.row_start).toBe(2);
    expect(nav.row_end).toBe(3);
    expect(nav.col_start).toBe(1);
    expect(nav.col_end).toBe(2);

    const main_area = areas.findArea("main").?;
    expect(main_area.row_start).toBe(2);
    expect(main_area.row_end).toBe(3);
    expect(main_area.col_start).toBe(2);
    expect(main_area.col_end).toBe(3);

    const ftr = areas.findArea("footer").?;
    expect(ftr.row_start).toBe(3);
    expect(ftr.row_end).toBe(4);
    expect(ftr.col_start).toBe(1);
    expect(ftr.col_end).toBe(3);

    expect(areas.findArea("nonexistent") == null).toBe(true);

    // 2x2 solid rectangle + compact dot tokenization `...a...`
    const rect2 = parseGridTemplateAreas(alloc, "\"...a...\" \". a .\"")?;
    expect(rect2.rows).toBe(2);
    expect(rect2.cols).toBe(3);
    const a_rect = rect2.findArea("a").?;
    expect(a_rect.row_start).toBe(1);
    expect(a_rect.row_end).toBe(3);
    expect(a_rect.col_start).toBe(2);
    expect(a_rect.col_end).toBe(3);

    // Malformed area templates
    expectError(parseGridTemplateAreas(alloc, "\"a b\" \"a\""), GridTemplateError.InconsistentAreaColumns);
    expectError(parseGridTemplateAreas(alloc, "\"a a\" \"a b\""), GridTemplateError.NonRectangularArea);
    expectError(parseGridTemplateAreas(alloc, "\"a b a\""), GridTemplateError.NonRectangularArea);
    expectError(parseGridTemplateAreas(alloc, "\"a a a\" \"a . a\" \"a a a\""), GridTemplateError.NonRectangularArea);
    expectError(parseGridTemplateAreas(alloc, "\"   \""), GridTemplateError.EmptyAreaRow);
    expectError(parseGridTemplateAreas(alloc, "\"a b"), GridTemplateError.UnclosedQuote);
});

// ============================================================================
// 5. `grid-line`, `grid-column`/`grid-row`, and `grid-area` Shorthands
// ============================================================================

test("gridTemplate: grid-line placement, grid-column/row pairs, and grid-area 1..4 expansion", () => {
    const alloc = std.testing.allocator;

    // Single <grid-line> forms
    const p_auto = parseGridLinePlacement(alloc, "auto")?;
    expect(p_auto.kind == .Auto).toBe(true);

    const p_line = parseGridLinePlacement(alloc, "-2")?;
    expect(p_line.kind == .Line).toBe(true);
    expect(p_line.index).toBe(-2);

    const p_bare = parseGridLinePlacement(alloc, "header-start")?;
    expect(p_bare.kind == .Named).toBe(true);
    expect(p_bare.name()).toEqual("header-start");
    expect(p_bare.index).toBe(0);
    expect(p_bare.isBareCustomIdent()).toBe(true);
    expect(p_bare.effectiveIndex()).toBe(1);

    const p_named_idx = parseGridLinePlacement(alloc, "col -3")?;
    expect(p_named_idx.kind == .Named).toBe(true);
    expect(p_named_idx.name()).toEqual("col");
    expect(p_named_idx.index).toBe(-3);
    expect(p_named_idx.isBareCustomIdent()).toBe(false);

    const p_span = parseGridLinePlacement(alloc, "span 3")?;
    expect(p_span.kind == .Span).toBe(true);
    expect(p_span.span).toBe(3);

    const p_span_named = parseGridLinePlacement(alloc, "col 2 span")?;
    expect(p_span_named.kind == .SpanNamed).toBe(true);
    expect(p_span_named.span).toBe(2);
    expect(p_span_named.name()).toEqual("col");

    const p_span_ident_only = parseGridLinePlacement(alloc, "span main")?;
    expect(p_span_ident_only.kind == .SpanNamed).toBe(true);
    expect(p_span_ident_only.span).toBe(1);
    expect(p_span_ident_only.name()).toEqual("main");

    // Placement errors
    expectError(parseGridLinePlacement(alloc, "0"), GridTemplateError.InvalidPlacement);
    expectError(parseGridLinePlacement(alloc, "span"), GridTemplateError.InvalidPlacement);
    expectError(parseGridLinePlacement(alloc, "span 0"), GridTemplateError.InvalidSpanCount);
    expectError(parseGridLinePlacement(alloc, "span -2"), GridTemplateError.InvalidSpanCount);
    expectError(parseGridLinePlacement(alloc, "auto 1"), GridTemplateError.InvalidPlacement);

    // grid-column / grid-row pairs
    const pair1 = parseGridTrackPlacementPair(alloc, "1 / 3")?;
    expect(pair1.start.kind == .Line).toBe(true);
    expect(pair1.start.index).toBe(1);
    expect(pair1.end.kind == .Line).toBe(true);
    expect(pair1.end.index).toBe(3);

    const pair2 = parseGridTrackPlacementPair(alloc, "span 2 / -1")?;
    expect(pair2.start.kind == .Span).toBe(true);
    expect(pair2.start.span).toBe(2);
    expect(pair2.end.kind == .Line).toBe(true);
    expect(pair2.end.index).toBe(-1);

    const pair3 = parseGridTrackPlacementPair(alloc, "header-start / span 2 col")?;
    expect(pair3.start.kind == .Named).toBe(true);
    expect(pair3.start.name()).toEqual("header-start");
    expect(pair3.end.kind == .SpanNamed).toBe(true);
    expect(pair3.end.span).toBe(2);
    expect(pair3.end.name()).toEqual("col");

    // Omitted second line: bare ident duplicates, numeric defaults to auto
    const pair_ident = parseGridTrackPlacementPair(alloc, "sidebar")?;
    expect(pair_ident.start.name()).toEqual("sidebar");
    expect(pair_ident.end.kind == .Named).toBe(true);
    expect(pair_ident.end.name()).toEqual("sidebar");

    const pair_num = parseGridTrackPlacementPair(alloc, "2")?;
    expect(pair_num.start.index).toBe(2);
    expect(pair_num.end.isAuto()).toBe(true);

    // grid-area 1..4 segment `/` expansion
    const ga1 = parseGridAreaShorthand(alloc, "header")?;
    expect(ga1.row_start.name()).toEqual("header");
    expect(ga1.col_start.name()).toEqual("header");
    expect(ga1.row_end.name()).toEqual("header");
    expect(ga1.col_end.name()).toEqual("header");

    const ga1_num = parseGridAreaShorthand(alloc, "2")?;
    expect(ga1_num.row_start.index).toBe(2);
    expect(ga1_num.col_start.isAuto()).toBe(true);
    expect(ga1_num.row_end.isAuto()).toBe(true);
    expect(ga1_num.col_end.isAuto()).toBe(true);

    const ga2 = parseGridAreaShorthand(alloc, "hdr / main")?;
    expect(ga2.row_start.name()).toEqual("hdr");
    expect(ga2.col_start.name()).toEqual("main");
    expect(ga2.row_end.name()).toEqual("hdr");
    expect(ga2.col_end.name()).toEqual("main");

    const ga3 = parseGridAreaShorthand(alloc, "1 / main / -1")?;
    expect(ga3.row_start.index).toBe(1);
    expect(ga3.col_start.name()).toEqual("main");
    expect(ga3.row_end.index).toBe(-1);
    expect(ga3.col_end.name()).toEqual("main");

    const ga4 = parseGridAreaShorthand(alloc, "1 / span 2 / -1 / col-end")?;
    expect(ga4.row_start.index).toBe(1);
    expect(ga4.col_start.kind == .Span).toBe(true);
    expect(ga4.col_start.span).toBe(2);
    expect(ga4.row_end.index).toBe(-1);
    expect(ga4.col_end.kind == .Named).toBe(true);
    expect(ga4.col_end.name()).toEqual("col-end");

    expectError(parseGridAreaShorthand(alloc, "1 / 2 / 3 / 4 / 5"), GridTemplateError.InvalidGridAreaShorthand);
});

// ============================================================================
// 6. DebugAllocator 0-Byte Leak Audit (Success + Error Paths + Comments/Units)
// ============================================================================

test("gridTemplate: DebugAllocator 0-byte leak audit across success and error paths", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        // Comments, absolute unit normalization (1in=96px, 12pt=16px, 2pc=32px), empty []
        const t1 = parseGridTemplateTracks(
            alloc,
            "/* lead */ [] [col-a] [col-b] 1in 12pt 2pc repeat(2, [r0] minmax(10px, 1fr) [r1]) [end]",
        )?;
        expect(t1.entryCount()).toBe(4);
        expect(t1.staticTrackCount()).toBe(5);
        expect(approxEq(t1.entryAt(0).?.sizing.breadth.value, 96.0, 1e-6)).toBe(true);
        expect(approxEq(t1.entryAt(1).?.sizing.breadth.value, 16.0, 1e-6)).toBe(true);
        expect(approxEq(t1.entryAt(2).?.sizing.breadth.value, 32.0, 1e-6)).toBe(true);
        const s1 = t1.serialize(alloc)?;
        expect(s1.asSlice()).toEqual("[col-a col-b] 96px 16px 32px repeat(2, [r0] minmax(10px, 1fr) [r1]) [end]");

        const sg = parseGridTemplateTracks(alloc, "subgrid [a] repeat(2, [b c]) repeat(auto-fill, [d])")?;
        const s_sg = sg.serialize(alloc)?;
        expect(s_sg.asSlice()).toEqual("subgrid [a] repeat(2, [b c]) repeat(auto-fill, [d])");

        const ar = parseGridTemplateAreas(alloc, "\"h h\" \"a b\" \"a b\"")?;
        expect(ar.rows).toBe(3);
        expect(ar.cols).toBe(2);
        expect(ar.findArea("a").?.row_end).toBe(4);

        const pair = parseGridTrackPlacementPair(alloc, "/* c */ header-start / span 2 col")?;
        expect(pair.start.name()).toEqual("header-start");
        expect(pair.end.name()).toEqual("col");

        const ga = parseGridAreaShorthand(alloc, "main / sidebar")?;
        expect(ga.row_end.name()).toEqual("main");
        expect(ga.col_end.name()).toEqual("sidebar");

        // Error paths that allocate intermediate pools before returning errors must also leak 0 bytes
        expectError(parseGridTemplateTracks(alloc, "[a b c] 100px repeat(2, [x] repeat(2, 1fr))"), GridTemplateError.NestedRepeatNotAllowed);
        expectError(parseGridTemplateTracks(alloc, "subgrid [a] repeat(auto-fill, [b]) repeat(auto-fill, [c])"), GridTemplateError.MultipleAutoRepeatNotAllowed);
        expectError(parseGridTemplateAreas(alloc, "\"a a b\" \"a c b\" \"a a c\""), GridTemplateError.NonRectangularArea);
        expectError(parseGridTrackPlacementPair(alloc, "header-start / span 0"), GridTemplateError.InvalidSpanCount);
        expectError(parseGridAreaShorthand(alloc, "header / 2 / span -1"), GridTemplateError.InvalidSpanCount);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

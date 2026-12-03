// Origin: Pure-CP Package Test Suite (packages/taffy) | Created: 2026-12-03
// Comprehensive verification suite for @cap/taffy (Block, Flexbox, CSS Grid, and nested mixed layouts).

import { test, expect_eq, expect_true } from "cap:test";
import {
    Point,
    Size,
    Rect,
    Line,
    AvailableSpace,
    Layout,
    Display,
    BoxSizing,
    Position,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    Dimension,
    LengthPercentage,
    LengthPercentageAuto,
    TrackSizingFunction,
    GridPlacement,
    Style,
    TaffyTree,
    NodeId,
    length,
    percent,
    auto,
    lpLength,
    lpaLength,
    lpaAuto,
    fr,
    trackLength,
    trackPercent,
    trackAuto,
    gridLine,
    gridSpan,
    gridAuto,
} from "../../packages/taffy/src/index.cp";

fn approxEq(a: f32, b: f32): bool {
    const diff = if (a >= b) (a - b) else (b - a);
    return diff < 0.01;
}

// ============================================================================
// Test 1: Block layout — vertical stacking, auto-width, margin/padding/border, auto-margin center, Display.None, Absolute
// ============================================================================
test("taffy: block layout stacking, padding/border, auto-margin centering, hidden and absolute", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Child 1: auto width (should stretch to inner width 300 - 20 - 4 = 276), height 40
    let c1_s = Style.default();
    c1_s.size.height = length(40.0);
    const c1 = tree.newLeaf(c1_s) catch unreachable;

    // Child 2: fixed 100x30 with auto left/right margin -> centered horizontally, top margin 10
    let c2_s = Style.default();
    c2_s.size = Size<Dimension>{ width: length(100.0), height: length(30.0) };
    c2_s.margin = Rect<LengthPercentageAuto>{
        left: lpaAuto(),
        right: lpaAuto(),
        top: lpaLength(10.0),
        bottom: lpaLength(5.0),
    };
    const c2 = tree.newLeaf(c2_s) catch unreachable;

    // Child 3: Display.None (ignored in flow, zeroed layout)
    let c3_s = Style.default();
    c3_s.display = .None;
    c3_s.size = Size<Dimension>{ width: length(50.0), height: length(50.0) };
    const c3 = tree.newLeaf(c3_s) catch unreachable;

    // Child 4: Position.Absolute pinned bottom-right (right=8, bottom=6)
    let c4_s = Style.default();
    c4_s.position = .Absolute;
    c4_s.size = Size<Dimension>{ width: length(20.0), height: length(12.0) };
    c4_s.inset.right = lpaLength(8.0);
    c4_s.inset.bottom = lpaLength(6.0);
    const c4 = tree.newLeaf(c4_s) catch unreachable;

    let root_s = Style.default();
    root_s.display = .Block;
    root_s.size.width = length(300.0);
    root_s.padding = Rect<LengthPercentage>.all(lpLength(10.0));
    root_s.border = Rect<LengthPercentage>.all(lpLength(2.0));
    const kids: [4]NodeId = [c1, c2, c3, c4];
    const root = tree.newWithChildren(root_s, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const rlay = tree.layout(root) catch unreachable;
    const l1 = tree.layout(c1) catch unreachable;
    const l2 = tree.layout(c2) catch unreachable;
    const l3 = tree.layout(c3) catch unreachable;
    const l4 = tree.layout(c4) catch unreachable;

    // Root: width=300, height = pb_h(24) + c1(40) + c2(10+30+5=45) = 109
    expect_true(approxEq(rlay.size.width, 300.0));
    expect_true(approxEq(rlay.size.height, 109.0));

    // c1: x=12, y=12, w=276, h=40
    expect_true(approxEq(l1.location.x, 12.0));
    expect_true(approxEq(l1.location.y, 12.0));
    expect_true(approxEq(l1.size.width, 276.0));
    expect_true(approxEq(l1.size.height, 40.0));

    // c2: centered in 276 -> free=176 -> x = 12 + 88 = 100, y = 12 + 40 + 10 = 62
    expect_true(approxEq(l2.location.x, 100.0));
    expect_true(approxEq(l2.location.y, 62.0));
    expect_true(approxEq(l2.size.width, 100.0));
    expect_true(approxEq(l2.size.height, 30.0));

    // c3: Display.None -> 0x0
    expect_true(approxEq(l3.size.width, 0.0));
    expect_true(approxEq(l3.size.height, 0.0));

    // c4: absolute right=8, bottom=6 inside border(2) -> x = 300 - 2 - 8 - 20 = 270, y = 109 - 2 - 6 - 12 = 89
    expect_true(approxEq(l4.location.x, 270.0));
    expect_true(approxEq(l4.location.y, 89.0));
});

// ============================================================================
// Test 2: Flexbox Row — flex_grow, flex_shrink, gap, padding, align_items & align_self
// ============================================================================
test("taffy: flexbox row grow, gap, align_items center and align_self override", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Container: 340x100, padding 10 all -> inner 320x80, gap.width = 10 (2 gaps = 20 -> 300 available)
    // Item A: fixed 60x20
    // Item B: flex_grow 1, height 40 -> gets (300 - 60) * 1/3 = 80
    // Item C: flex_grow 2, height 30, align_self FlexEnd -> gets (300 - 60) * 2/3 = 160
    let sa = Style.default();
    sa.size = Size<Dimension>{ width: length(60.0), height: length(20.0) };
    const a = tree.newLeaf(sa) catch unreachable;

    let sb = Style.default();
    sb.flex_grow = 1.0;
    sb.size.height = length(40.0);
    const b = tree.newLeaf(sb) catch unreachable;

    let sc = Style.default();
    sc.flex_grow = 2.0;
    sc.size.height = length(30.0);
    sc.align_self = .FlexEnd;
    const c = tree.newLeaf(sc) catch unreachable;

    let root_s = Style.default();
    root_s.display = .Flex;
    root_s.flex_direction = .Row;
    root_s.align_items = .Center;
    root_s.size = Size<Dimension>{ width: length(340.0), height: length(100.0) };
    root_s.padding = Rect<LengthPercentage>.all(lpLength(10.0));
    root_s.gap.width = lpLength(10.0);
    const kids: [3]NodeId = [a, b, c];
    const root = tree.newWithChildren(root_s, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(500.0),
        height: AvailableSpace.definite(500.0),
    }) catch unreachable;

    const la = tree.layout(a) catch unreachable;
    const lb = tree.layout(b) catch unreachable;
    const lc = tree.layout(c) catch unreachable;

    // A: x=10, y=10 + (80-20)/2 = 40, w=60, h=20
    expect_true(approxEq(la.location.x, 10.0));
    expect_true(approxEq(la.location.y, 40.0));
    expect_true(approxEq(la.size.width, 60.0));
    expect_true(approxEq(la.size.height, 20.0));

    // B: x=10+60+10 = 80, y=10 + (80-40)/2 = 30, w=80, h=40
    expect_true(approxEq(lb.location.x, 80.0));
    expect_true(approxEq(lb.location.y, 30.0));
    expect_true(approxEq(lb.size.width, 80.0));
    expect_true(approxEq(lb.size.height, 40.0));

    // C: x=80+80+10 = 170, y=10 + (80-30) = 60, w=160, h=30
    expect_true(approxEq(lc.location.x, 170.0));
    expect_true(approxEq(lc.location.y, 60.0));
    expect_true(approxEq(lc.size.width, 160.0));
    expect_true(approxEq(lc.size.height, 30.0));
});

// ============================================================================
// Test 3: Flexbox shrink & column + justify_content SpaceBetween
// ============================================================================
test("taffy: flexbox shrink and column space-between", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Part A: Flex shrink in 150px row with two 100px items (shrink 1 vs shrink 3)
    // Overflow = -50. Scaled factors: 100*1=100, 100*3=300 (total 400).
    // Item 1 shrinks by 50 * (100/400) = 12.5 -> 87.5
    // Item 2 shrinks by 50 * (300/400) = 37.5 -> 62.5
    let s1 = Style.default();
    s1.size = Size<Dimension>{ width: length(100.0), height: length(20.0) };
    s1.flex_shrink = 1.0;
    const n1 = tree.newLeaf(s1) catch unreachable;

    let s2 = Style.default();
    s2.size = Size<Dimension>{ width: length(100.0), height: length(20.0) };
    s2.flex_shrink = 3.0;
    const n2 = tree.newLeaf(s2) catch unreachable;

    let row_s = Style.default();
    row_s.display = .Flex;
    row_s.flex_direction = .Row;
    row_s.size = Size<Dimension>{ width: length(150.0), height: length(40.0) };
    const rkids: [2]NodeId = [n1, n2];
    const row = tree.newWithChildren(row_s, rkids[0..]) catch unreachable;

    tree.computeLayout(row, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.definite(200.0),
    }) catch unreachable;

    const l1 = tree.layout(n1) catch unreachable;
    const l2 = tree.layout(n2) catch unreachable;
    expect_true(approxEq(l1.size.width, 87.5));
    expect_true(approxEq(l2.size.width, 62.5));
    expect_true(approxEq(l2.location.x, 87.5));

    // Part B: Flex column with justify_content = SpaceBetween in 200px height
    let cs1 = Style.default();
    cs1.size = Size<Dimension>{ width: length(50.0), height: length(20.0) };
    const cn1 = tree.newLeaf(cs1) catch unreachable;
    const cn2 = tree.newLeaf(cs1) catch unreachable;
    const cn3 = tree.newLeaf(cs1) catch unreachable;

    let col_s = Style.default();
    col_s.display = .Flex;
    col_s.flex_direction = .Column;
    col_s.justify_content = .SpaceBetween;
    col_s.size = Size<Dimension>{ width: length(100.0), height: length(200.0) };
    const ckids: [3]NodeId = [cn1, cn2, cn3];
    const col = tree.newWithChildren(col_s, ckids[0..]) catch unreachable;

    tree.computeLayout(col, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.definite(200.0),
    }) catch unreachable;

    // 3 items of 20px = 60px, free = 140px -> gap = 70px -> y = 0, 90, 180
    expect_true(approxEq((tree.layout(cn1) catch unreachable).location.y, 0.0));
    expect_true(approxEq((tree.layout(cn2) catch unreachable).location.y, 90.0));
    expect_true(approxEq((tree.layout(cn3) catch unreachable).location.y, 180.0));
});

// ============================================================================
// Test 4: Flexbox Wrap with main and cross gap
// ============================================================================
test("taffy: flexbox wrap multi-line with gap", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Container width 220, gap=(10, 15). 4 items each 100x30.
    // Line 1: item0 (0..100) + gap(10) + item1 (110..210) <= 220 -> fits 2 items
    // Line 2: item2 (0..100) + gap(10) + item3 (110..210) at y = 30 + 15 = 45
    let is = Style.default();
    is.size = Size<Dimension>{ width: length(100.0), height: length(30.0) };
    const i0 = tree.newLeaf(is) catch unreachable;
    const i1 = tree.newLeaf(is) catch unreachable;
    const i2 = tree.newLeaf(is) catch unreachable;
    const i3 = tree.newLeaf(is) catch unreachable;

    let wrap_s = Style.default();
    wrap_s.display = .Flex;
    wrap_s.flex_direction = .Row;
    wrap_s.flex_wrap = .Wrap;
    wrap_s.size.width = length(220.0);
    wrap_s.gap = Size<LengthPercentage>{ width: lpLength(10.0), height: lpLength(15.0) };
    const kids: [4]NodeId = [i0, i1, i2, i3];
    const root = tree.newWithChildren(wrap_s, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const rl = tree.layout(root) catch unreachable;
    expect_true(approxEq(rl.size.width, 220.0));
    expect_true(approxEq(rl.size.height, 75.0)); // 30 + 15 + 30

    const l0 = tree.layout(i0) catch unreachable;
    const l1 = tree.layout(i1) catch unreachable;
    const l2 = tree.layout(i2) catch unreachable;
    const l3 = tree.layout(i3) catch unreachable;

    expect_true(approxEq(l0.location.x, 0.0));
    expect_true(approxEq(l0.location.y, 0.0));
    expect_true(approxEq(l1.location.x, 110.0));
    expect_true(approxEq(l1.location.y, 0.0));
    expect_true(approxEq(l2.location.x, 0.0));
    expect_true(approxEq(l2.location.y, 45.0));
    expect_true(approxEq(l3.location.x, 110.0));
    expect_true(approxEq(l3.location.y, 45.0));
});

// ============================================================================
// Test 5: CSS Grid — fixed, fr, auto, percent tracks, column/row span, and gap
// ============================================================================
test("taffy: css grid tracks (fixed/fr/auto/percent), span, and gap", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Grid container: 420x260, gap = (10, 10)
    // Columns: [100px, 1fr, 2fr] -> 2 gaps = 20 -> remaining = 420 - 20 - 100 = 300 -> 1fr=100, 2fr=200
    //   col offsets: 0 (w=100), 110 (w=100), 220 (w=200)
    // Rows: [50px, auto, 1fr]
    //   Header: col 1..4 (span 3), row 1 -> x=0, y=0, w=420, h=50
    //   Sidebar: col 1, row 2..4 (span 2) -> x=0, y=60, w=100, h=200
    //   Auto-placed MainA: row 2 (auto height gets 60 from MainA), col 2 -> x=110, y=60, w=100, h=60
    //   Auto-placed MainB: row 2, col 3 -> x=220, y=60, w=200, h=60
    //   Row 3 (1fr): remaining height = 260 - 20(gaps) - 50 - 60 = 130, offset = 50 + 10 + 60 + 10 = 130
    //   Auto-placed FooterSpan: col span 2 -> placed at col 2..4, row 3 -> x=110, y=130, w=310 (100+10+200), h=130

    let header_s = Style.default();
    header_s.grid_column = Line<GridPlacement>{ start: gridLine(1), end: gridSpan(3) };
    header_s.grid_row = Line<GridPlacement>{ start: gridLine(1), end: gridAuto() };
    const header = tree.newLeaf(header_s) catch unreachable;

    let side_s = Style.default();
    side_s.grid_column = Line<GridPlacement>{ start: gridLine(1), end: gridAuto() };
    side_s.grid_row = Line<GridPlacement>{ start: gridLine(2), end: gridSpan(2) };
    const sidebar = tree.newLeaf(side_s) catch unreachable;

    let main_a_s = Style.default();
    main_a_s.size.height = length(60.0);
    const main_a = tree.newLeaf(main_a_s) catch unreachable;

    let main_b_s = Style.default();
    const main_b = tree.newLeaf(main_b_s) catch unreachable;

    let foot_s = Style.default();
    foot_s.grid_column = Line<GridPlacement>{ start: gridAuto(), end: gridSpan(2) };
    const foot = tree.newLeaf(foot_s) catch unreachable;

    const cols: [3]TrackSizingFunction = [trackLength(100.0), fr(1.0), fr(2.0)];
    const rows: [3]TrackSizingFunction = [trackLength(50.0), trackAuto(), fr(1.0)];

    let grid_s = Style.default();
    grid_s.display = .Grid;
    grid_s.size = Size<Dimension>{ width: length(420.0), height: length(260.0) };
    grid_s.gap = Size<LengthPercentage>{ width: lpLength(10.0), height: lpLength(10.0) };
    grid_s.grid_template_columns = cols[0..];
    grid_s.grid_template_rows = rows[0..];

    const kids: [5]NodeId = [header, sidebar, main_a, main_b, foot];
    const grid = tree.newWithChildren(grid_s, kids[0..]) catch unreachable;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(500.0),
        height: AvailableSpace.definite(500.0),
    }) catch unreachable;

    const lh = tree.layout(header) catch unreachable;
    const ls = tree.layout(sidebar) catch unreachable;
    const la = tree.layout(main_a) catch unreachable;
    const lb = tree.layout(main_b) catch unreachable;
    const lf = tree.layout(foot) catch unreachable;

    // Header spans all 3 columns: w = 100 + 10 + 100 + 10 + 200 = 420
    expect_true(approxEq(lh.location.x, 0.0));
    expect_true(approxEq(lh.location.y, 0.0));
    expect_true(approxEq(lh.size.width, 420.0));
    expect_true(approxEq(lh.size.height, 50.0));

    // Sidebar spans row 2 and row 3: h = 60 + 10 + 130 = 200
    expect_true(approxEq(ls.location.x, 0.0));
    expect_true(approxEq(ls.location.y, 60.0));
    expect_true(approxEq(ls.size.width, 100.0));
    expect_true(approxEq(ls.size.height, 200.0));

    // MainA at col 2, row 2
    expect_true(approxEq(la.location.x, 110.0));
    expect_true(approxEq(la.location.y, 60.0));
    expect_true(approxEq(la.size.width, 100.0));
    expect_true(approxEq(la.size.height, 60.0));

    // MainB at col 3, row 2
    expect_true(approxEq(lb.location.x, 220.0));
    expect_true(approxEq(lb.location.y, 60.0));
    expect_true(approxEq(lb.size.width, 200.0));
    expect_true(approxEq(lb.size.height, 60.0));

    // Footer spans col 2..3 at row 3: w = 100 + 10 + 200 = 310, h = 130
    expect_true(approxEq(lf.location.x, 110.0));
    expect_true(approxEq(lf.location.y, 130.0));
    expect_true(approxEq(lf.size.width, 310.0));
    expect_true(approxEq(lf.size.height, 130.0));
});

// ============================================================================
// Test 6: Nested mixed layout (Block -> Flex Header + Grid Body -> Flex Cards) + setStyle/setChildren
// ============================================================================
test("taffy: nested mixed Block + Flex + Grid layout and dynamic setStyle", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Flex Header: height 48, 2 children: logo(80px) + spacer(grow=1) + button(60px)
    let logo_s = Style.default();
    logo_s.size = Size<Dimension>{ width: length(80.0), height: length(32.0) };
    const logo = tree.newLeaf(logo_s) catch unreachable;

    let spacer_s = Style.default();
    spacer_s.flex_grow = 1.0;
    const spacer = tree.newLeaf(spacer_s) catch unreachable;

    let btn_s = Style.default();
    btn_s.size = Size<Dimension>{ width: length(60.0), height: length(32.0) };
    const btn = tree.newLeaf(btn_s) catch unreachable;

    let hdr_s = Style.default();
    hdr_s.display = .Flex;
    hdr_s.flex_direction = .Row;
    hdr_s.align_items = .Center;
    hdr_s.size.height = length(48.0);
    const hdr_kids: [3]NodeId = [logo, spacer, btn];
    const hdr = tree.newWithChildren(hdr_s, hdr_kids[0..]) catch unreachable;

    // Nested Flex card container inside Grid col 2 (width will be 300px)
    let card_s = Style.default();
    card_s.size = Size<Dimension>{ width: length(140.0), height: length(40.0) };
    const card1 = tree.newLeaf(card_s) catch unreachable;
    const card2 = tree.newLeaf(card_s) catch unreachable;
    const card3 = tree.newLeaf(card_s) catch unreachable;

    let cards_wrap_s = Style.default();
    cards_wrap_s.display = .Flex;
    cards_wrap_s.flex_wrap = .Wrap;
    cards_wrap_s.gap = Size<LengthPercentage>{ width: lpLength(10.0), height: lpLength(10.0) };
    const card_kids: [3]NodeId = [card1, card2, card3];
    const cards_box = tree.newWithChildren(cards_wrap_s, card_kids[0..]) catch unreachable;

    // Grid Body: 2 columns [25%, 1fr], auto row
    let nav_s = Style.default();
    nav_s.size.height = length(50.0);
    const nav = tree.newLeaf(nav_s) catch unreachable;

    const gcols: [2]TrackSizingFunction = [trackPercent(0.25), fr(1.0)];
    let body_s = Style.default();
    body_s.display = .Grid;
    body_s.grid_template_columns = gcols[0..];
    const body_kids: [2]NodeId = [nav, cards_box];
    const body = tree.newWithChildren(body_s, body_kids[0..]) catch unreachable;

    // Root Block: width 400
    let root_s = Style.default();
    root_s.display = .Block;
    root_s.size.width = length(400.0);
    const root_kids: [2]NodeId = [hdr, body];
    const root = tree.newWithChildren(root_s, root_kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    // Header: w=400, h=48; spacer gets 400 - 80 - 60 = 260; btn at x=340, y=8
    const lhdr = tree.layout(hdr) catch unreachable;
    const lbtn = tree.layout(btn) catch unreachable;
    expect_true(approxEq(lhdr.size.width, 400.0));
    expect_true(approxEq(lhdr.size.height, 48.0));
    expect_true(approxEq(lbtn.location.x, 340.0));
    expect_true(approxEq(lbtn.location.y, 8.0));

    // Grid body: col1 = 25% of 400 = 100, col2 = 300
    // cards_box (300px wide): 2 cards (140+10+140=290) on line 1, card3 on line 2 -> height = 40 + 10 + 40 = 90
    const lnav = tree.layout(nav) catch unreachable;
    const lcards = tree.layout(cards_box) catch unreachable;
    const lc3 = tree.layout(card3) catch unreachable;
    expect_true(approxEq(lnav.size.width, 100.0));
    expect_true(approxEq(lcards.location.x, 100.0));
    expect_true(approxEq(lcards.size.width, 300.0));
    expect_true(approxEq(lcards.size.height, 90.0));
    expect_true(approxEq(lc3.location.x, 0.0));
    expect_true(approxEq(lc3.location.y, 50.0));

    // Root total height = 48 + 90 = 138
    const lroot = tree.layout(root) catch unreachable;
    expect_true(approxEq(lroot.size.height, 138.0));

    // Verify dynamic setStyle updates layout
    hdr_s.size.height = length(64.0);
    tree.setStyle(hdr, hdr_s) catch unreachable;
    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;
    const lroot2 = tree.layout(root) catch unreachable;
    expect_true(approxEq(lroot2.size.height, 154.0));
    expect_eq(tree.childCount(root), 2);
});

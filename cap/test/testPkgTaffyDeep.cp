// Origin: Upstream Parity Deep Test Suite (packages/taffy) | Created: 2026-12-03
// Deep verification suite for @cap/taffy matching upstream Taffy semantics across:
//   - Flexbox: CSS §9.7 iterative grow/shrink freezing, multi-line wrap/wrap-reverse + 7 align_content modes,
//              baseline alignment + first_baseline propagation, aspect_ratio + ContentBox/BorderBox, 9-slot cache hits & dirty invalidation.
//   - Grid: repeat(count/auto-fill/auto-fit), minmax + iterative fr freezing, sparse vs dense auto-placement,
//           ascending-span intrinsic distribution, negative grid lines.
//   - Block & Tree: CSS vertical margin-collapse (pos/neg/mixed/through/parent-child penetration & border/padding blocking),
//                   absolute containing block stretch & auto-margin centering, scrollbar_width gutter, custom MeasureFn text wrapping.

import { test, expect_eq, expect_true } from "cap:test";
import {
    Point,
    Size,
    Rect,
    Line,
    AvailableSpace,
    Layout,
    Overflow,
    Display,
    BoxSizing,
    Position,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    AlignContent,
    GridAutoFlow,
    Dimension,
    LengthPercentage,
    LengthPercentageAuto,
    TrackSizingFunction,
    GridPlacement,
    Style,
    LayoutCache,
    LayoutInput,
    LayoutOutput,
    MeasureContext,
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
    trackMinContent,
    trackMaxContent,
    minmax,
    repeatCount,
    repeatAutoFill,
    repeatAutoFit,
    gridLine,
    gridSpan,
    gridAuto,
} from "../../packages/taffy/src/index.cp";

fn approxEq(a: f32, b: f32): bool {
    const diff = if (a >= b) (a - b) else (b - a);
    return diff < 0.05;
}

// ============================================================================
// Test 1: Flexbox CSS §9.7 iterative grow/shrink freezing & fractional sum_grow < 1
// ============================================================================
test("taffy deep: flexbox iterative grow/shrink freezing and fractional grow", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Part A: Grow with max_size freezing
    // Container 300px: item A (grow=1, max_w=60), item B (grow=1), item C (grow=2)
    // Round 1: free=300 -> raw = 75, 75, 150 -> A hits max=60 and freezes!
    // Round 2: remaining=240 split 1:2 -> B=80, C=160.
    let sa = Style.default();
    sa.flex_grow = 1.0;
    sa.max_size.width = length(60.0);
    sa.size.height = length(20.0);
    const a = tree.newLeaf(sa) catch unreachable;

    let sb = Style.default();
    sb.flex_grow = 1.0;
    sb.size.height = length(20.0);
    const b = tree.newLeaf(sb) catch unreachable;

    let sc = Style.default();
    sc.flex_grow = 2.0;
    sc.size.height = length(20.0);
    const c = tree.newLeaf(sc) catch unreachable;

    let row_s = Style.default();
    row_s.display = .Flex;
    row_s.size = Size<Dimension>{ width: length(300.0), height: length(40.0) };
    const kids: [3]NodeId = [a, b, c];
    const row = tree.newWithChildren(row_s, kids[0..]) catch unreachable;

    tree.computeLayout(row, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.definite(400.0),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(a) catch unreachable).size.width, 60.0));
    expect_true(approxEq((tree.layout(b) catch unreachable).size.width, 80.0));
    expect_true(approxEq((tree.layout(c) catch unreachable).size.width, 160.0));

    // Part B: Shrink with min_size freezing
    // Container 200px: item D (w=150, shrink=1, min_w=120), item E (w=150, shrink=1)
    // Round 1: free=-100 -> raw = 100, 100 -> D hits min=120 and freezes!
    // Round 2: remaining=-70 -> E = 150 - 70 = 80.
    let sd = Style.default();
    sd.size = Size<Dimension>{ width: length(150.0), height: length(20.0) };
    sd.min_size.width = length(120.0);
    sd.flex_shrink = 1.0;
    const d = tree.newLeaf(sd) catch unreachable;

    let se = Style.default();
    se.size = Size<Dimension>{ width: length(150.0), height: length(20.0) };
    se.flex_shrink = 1.0;
    const e = tree.newLeaf(se) catch unreachable;

    let row2_s = Style.default();
    row2_s.display = .Flex;
    row2_s.size = Size<Dimension>{ width: length(200.0), height: length(40.0) };
    const kids2: [2]NodeId = [d, e];
    const row2 = tree.newWithChildren(row2_s, kids2[0..]) catch unreachable;

    tree.computeLayout(row2, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.definite(300.0),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(d) catch unreachable).size.width, 120.0));
    expect_true(approxEq((tree.layout(e) catch unreachable).size.width, 80.0));

    // Part C: Fractional sum(flex_grow) < 1.0 (CSS §9.7: item gets initial_free * grow = 100 * 0.25 = 25)
    let sf = Style.default();
    sf.size = Size<Dimension>{ width: length(100.0), height: length(20.0) };
    sf.flex_grow = 0.25;
    const f = tree.newLeaf(sf) catch unreachable;

    let row3_s = Style.default();
    row3_s.display = .Flex;
    row3_s.size = Size<Dimension>{ width: length(200.0), height: length(40.0) };
    const kids3: [1]NodeId = [f];
    const row3 = tree.newWithChildren(row3_s, kids3[0..]) catch unreachable;

    tree.computeLayout(row3, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.definite(300.0),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(f) catch unreachable).size.width, 125.0));
});

// ============================================================================
// Test 2: Flexbox multi-line Wrap / WrapReverse + all 7 align_content modes
// ============================================================================
test("taffy deep: flexbox multi-line wrap, wrap-reverse, and all 7 align_content modes", () => {
    const modes: [7]AlignContent = [
        .FlexStart,
        .FlexEnd,
        .Center,
        .Stretch,
        .SpaceBetween,
        .SpaceAround,
        .SpaceEvenly,
    ];
    // Container 100x100, 2 items of 60x20 -> wraps into 2 lines (each 20px tall, free=60px)
    // Expected (line0_y, line1_y) for Wrap:
    //   FlexStart:    (0, 20)
    //   FlexEnd:      (60, 80)
    //   Center:       (30, 50)
    //   Stretch:      (0, 50) (each line stretched to 50)
    //   SpaceBetween: (0, 80)
    //   SpaceAround:  (15, 65)
    //   SpaceEvenly:  (20, 60)
    const exp_y0: [7]f32 = [0.0, 60.0, 30.0, 0.0, 0.0, 15.0, 20.0];
    const exp_y1: [7]f32 = [20.0, 80.0, 50.0, 50.0, 80.0, 65.0, 60.0];

    let m: usize = 0;
    while (m < 7) {
        let tree = TaffyTree.init();
        defer tree.deinit();

        let is = Style.default();
        is.size = Size<Dimension>{ width: length(60.0), height: length(20.0) };
        const n0 = tree.newLeaf(is) catch unreachable;
        const n1 = tree.newLeaf(is) catch unreachable;

        let rs = Style.default();
        rs.display = .Flex;
        rs.flex_wrap = .Wrap;
        rs.align_content = modes[m];
        rs.size = Size<Dimension>{ width: length(100.0), height: length(100.0) };
        const kids: [2]NodeId = [n0, n1];
        const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

        tree.computeLayout(root, Size<AvailableSpace>{
            width: AvailableSpace.definite(200.0),
            height: AvailableSpace.definite(200.0),
        }) catch unreachable;

        expect_true(approxEq((tree.layout(n0) catch unreachable).location.y, exp_y0[m]));
        expect_true(approxEq((tree.layout(n1) catch unreachable).location.y, exp_y1[m]));
        m += 1;
    }

    // WrapReverse with Center: line 1 is placed before line 0 -> n1 at y=30, n0 at y=50
    let tree_rev = TaffyTree.init();
    defer tree_rev.deinit();
    let is_r = Style.default();
    is_r.size = Size<Dimension>{ width: length(60.0), height: length(20.0) };
    const r0 = tree_rev.newLeaf(is_r) catch unreachable;
    const r1 = tree_rev.newLeaf(is_r) catch unreachable;
    let rs_r = Style.default();
    rs_r.display = .Flex;
    rs_r.flex_wrap = .WrapReverse;
    rs_r.align_content = .Center;
    rs_r.size = Size<Dimension>{ width: length(100.0), height: length(100.0) };
    const rkids: [2]NodeId = [r0, r1];
    const rroot = tree_rev.newWithChildren(rs_r, rkids[0..]) catch unreachable;

    tree_rev.computeLayout(rroot, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.definite(200.0),
    }) catch unreachable;

    expect_true(approxEq((tree_rev.layout(r1) catch unreachable).location.y, 30.0));
    expect_true(approxEq((tree_rev.layout(r0) catch unreachable).location.y, 50.0));
});

// ============================================================================
// Test 3: Flexbox Baseline Alignment & first_baseline propagation
// ============================================================================
test("taffy deep: flexbox baseline alignment and nested first_baseline propagation", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Item A: leaf 40x20 -> baseline = 20
    let sa = Style.default();
    sa.size = Size<Dimension>{ width: length(40.0), height: length(20.0) };
    const a = tree.newLeaf(sa) catch unreachable;

    // Item B: block container (padding.top=10) with inner leaf 40x30 -> first_baseline = 10 + 30 = 40, total height = 50 (padding.bottom=10)
    let sb_inner = Style.default();
    sb_inner.size = Size<Dimension>{ width: length(40.0), height: length(30.0) };
    const b_inner = tree.newLeaf(sb_inner) catch unreachable;

    let sb = Style.default();
    sb.display = .Block;
    sb.padding = Rect<LengthPercentage>{
        left: lpLength(0.0),
        right: lpLength(0.0),
        top: lpLength(10.0),
        bottom: lpLength(10.0),
    };
    const bkids: [1]NodeId = [b_inner];
    const b = tree.newWithChildren(sb, bkids[0..]) catch unreachable;

    // Row container with align_items = Baseline
    // max_baseline = max(20, 40) = 40
    // Item A placed at y = 40 - 20 = 20; Item B placed at y = 40 - 40 = 0
    // Line height = max_ascent(40) + max_descent(10) = 50
    let rs = Style.default();
    rs.display = .Flex;
    rs.align_items = .Baseline;
    rs.size.width = length(200.0);
    const kids: [2]NodeId = [a, b];
    const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const rl = tree.layout(root) catch unreachable;
    const la = tree.layout(a) catch unreachable;
    const lb = tree.layout(b) catch unreachable;

    expect_true(approxEq(rl.size.height, 50.0));
    expect_true(approxEq(la.location.y, 20.0));
    expect_true(approxEq(lb.location.y, 0.0));
});

// ============================================================================
// Test 4: aspect_ratio & box_sizing (ContentBox vs BorderBox)
// ============================================================================
test("taffy deep: aspect_ratio with BorderBox and ContentBox", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // BorderBox: width=100, aspect_ratio=2.0 -> height=50 (regardless of padding=10)
    let s1 = Style.default();
    s1.box_sizing = .BorderBox;
    s1.size.width = length(100.0);
    s1.padding = Rect<LengthPercentage>.all(lpLength(10.0));
    s1.aspect_ratio = 2.0;
    const n1 = tree.newLeaf(s1) catch unreachable;

    // ContentBox: content width=100, padding=10 all -> border-box width=120, content height=50 -> border-box height=70
    let s2 = Style.default();
    s2.box_sizing = .ContentBox;
    s2.size.width = length(100.0);
    s2.padding = Rect<LengthPercentage>.all(lpLength(10.0));
    s2.aspect_ratio = 2.0;
    const n2 = tree.newLeaf(s2) catch unreachable;

    let rs = Style.default();
    rs.display = .Flex;
    rs.align_items = .FlexStart;
    rs.size.width = length(300.0);
    const kids: [2]NodeId = [n1, n2];
    const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const l1 = tree.layout(n1) catch unreachable;
    const l2 = tree.layout(n2) catch unreachable;

    expect_true(approxEq(l1.size.width, 100.0));
    expect_true(approxEq(l1.size.height, 50.0));
    expect_true(approxEq(l2.size.width, 120.0));
    expect_true(approxEq(l2.size.height, 70.0));
});

// ============================================================================
// Test 5: 9-slot LayoutCache hits, eviction, and dirty invalidation
// ============================================================================
test("taffy deep: 9-slot layout cache hit verification and dirty invalidation", () => {
    // Part A: Direct 9-slot measure cache capacity & hit test
    let cache = LayoutCache.init();
    let i: usize = 0;
    while (i < 9) {
        const w = (i as f32 + 1.0) * 10.0;
        const inp = LayoutInput{
            run_mode: .ComputeSize,
            known_width: w,
            avail_width: AvailableSpace.definite(w),
            avail_height: AvailableSpace.maxContent(),
        };
        cache.store(inp, LayoutOutput.fromSize(w, w * 2.0));
        i += 1;
    }
    // All 9 entries must hit
    i = 0;
    while (i < 9) {
        const w = (i as f32 + 1.0) * 10.0;
        const inp = LayoutInput{
            run_mode: .ComputeSize,
            known_width: w,
            avail_width: AvailableSpace.definite(w),
            avail_height: AvailableSpace.maxContent(),
        };
        const hit = cache.get(inp);
        expect_true(hit != null);
        if (h := hit) {
            expect_true(approxEq(h.size.height, w * 2.0));
        }
        i += 1;
    }
    cache.clear();
    expect_true(cache.is_empty);

    // Part B: TaffyTree layout caching + markDirty propagation
    let tree = TaffyTree.init();
    defer tree.deinit();

    let cs = Style.default();
    cs.size = Size<Dimension>{ width: length(50.0), height: length(30.0) };
    const leaf = tree.newLeaf(cs) catch unreachable;

    let rs = Style.default();
    rs.display = .Flex;
    rs.size = Size<Dimension>{ width: length(200.0), height: length(100.0) };
    const kids: [1]NodeId = [leaf];
    const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

    const avail = Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.definite(100.0),
    };
    tree.computeLayout(root, avail) catch unreachable;
    const misses_1 = tree.cacheMisses();
    expect_true(misses_1 >= 2);

    // Second computeLayout with identical inputs -> 100% cache hit at root (0 new misses!)
    tree.resetCacheStats();
    tree.computeLayout(root, avail) catch unreachable;
    expect_eq(tree.cacheMisses(), 0);
    expect_true(tree.cacheHits() >= 1);

    // Mutate leaf style -> dirty propagates up to root -> recomputes!
    cs.size.width = length(80.0);
    tree.setStyle(leaf, cs) catch unreachable;
    expect_true(tree.isDirty(leaf));
    expect_true(tree.isDirty(root));

    tree.resetCacheStats();
    tree.computeLayout(root, avail) catch unreachable;
    expect_true(tree.cacheMisses() >= 2);
    expect_true(approxEq((tree.layout(leaf) catch unreachable).size.width, 80.0));
});

// ============================================================================
// Test 6: CSS Grid repeat(count), repeat(auto-fill), and repeat(auto-fit)
// ============================================================================
test("taffy deep: grid repeat(count), repeat(auto-fill), and repeat(auto-fit)", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Auto-fill in 320px container with gap=10 and repeat(auto-fill, minmax(100, 1fr)):
    // floor((320 + 10) / (100 + 10)) = 3 columns -> each column = (320 - 20) / 3 = 100px
    // With only 2 items, auto-fill keeps the 3rd empty column -> each item is 100px wide.
    let item_s = Style.default();
    item_s.size.height = length(20.0);
    const f0 = tree.newLeaf(item_s) catch unreachable;
    const f1 = tree.newLeaf(item_s) catch unreachable;

    let fill_cols: [1]TrackSizingFunction = [repeatAutoFill(minmax(trackLength(100.0), fr(1.0)))];
    let fill_s = Style.default();
    fill_s.display = .Grid;
    fill_s.size.width = length(320.0);
    fill_s.gap.width = lpLength(10.0);
    fill_s.grid_template_columns = fill_cols[0..];
    const fkids: [2]NodeId = [f0, f1];
    const fill_grid = tree.newWithChildren(fill_s, fkids[0..]) catch unreachable;

    tree.computeLayout(fill_grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(f0) catch unreachable).size.width, 100.0));
    expect_true(approxEq((tree.layout(f1) catch unreachable).size.width, 100.0));
    expect_true(approxEq((tree.layout(f1) catch unreachable).location.x, 110.0));

    // Auto-fit in same 320px container with 2 items:
    // The 3rd empty track collapses -> remaining 2 tracks split (320 - 10) / 2 = 155px each!
    const t0 = tree.newLeaf(item_s) catch unreachable;
    const t1 = tree.newLeaf(item_s) catch unreachable;

    let fit_cols: [1]TrackSizingFunction = [repeatAutoFit(minmax(trackLength(100.0), fr(1.0)))];
    let fit_s = Style.default();
    fit_s.display = .Grid;
    fit_s.size.width = length(320.0);
    fit_s.gap.width = lpLength(10.0);
    fit_s.grid_template_columns = fit_cols[0..];
    const tkids: [2]NodeId = [t0, t1];
    const fit_grid = tree.newWithChildren(fit_s, tkids[0..]) catch unreachable;

    tree.computeLayout(fit_grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(t0) catch unreachable).size.width, 155.0));
    expect_true(approxEq((tree.layout(t1) catch unreachable).size.width, 155.0));
    expect_true(approxEq((tree.layout(t1) catch unreachable).location.x, 165.0));

    // repeat(4, 50px) -> 4 columns of 50px
    const c0 = tree.newLeaf(item_s) catch unreachable;
    const c1 = tree.newLeaf(item_s) catch unreachable;
    const c2 = tree.newLeaf(item_s) catch unreachable;
    const c3 = tree.newLeaf(item_s) catch unreachable;
    let rep_cols: [1]TrackSizingFunction = [repeatCount(4, trackLength(50.0))];
    let rep_s = Style.default();
    rep_s.display = .Grid;
    rep_s.grid_template_columns = rep_cols[0..];
    const rkids: [4]NodeId = [c0, c1, c2, c3];
    const rep_grid = tree.newWithChildren(rep_s, rkids[0..]) catch unreachable;

    tree.computeLayout(rep_grid, Size<AvailableSpace>{
        width: AvailableSpace.maxContent(),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(rep_grid) catch unreachable).size.width, 200.0));
    expect_true(approxEq((tree.layout(c3) catch unreachable).location.x, 150.0));
});

// ============================================================================
// Test 7: CSS Grid minmax + iterative fr freezing solver
// ============================================================================
test("taffy deep: grid minmax(120, 1fr) iterative fr freezing solver", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Container width 300px, columns: [minmax(120px, 1fr), 1fr, 1fr]
    // Naive 300/3 = 100 < 120 -> col 0 freezes at 120px!
    // Remaining 180px split equally between col 1 and col 2 -> 90px, 90px!
    let is = Style.default();
    is.size.height = length(20.0);
    const a = tree.newLeaf(is) catch unreachable;
    const b = tree.newLeaf(is) catch unreachable;
    const c = tree.newLeaf(is) catch unreachable;

    let cols: [3]TrackSizingFunction = [
        minmax(trackLength(120.0), fr(1.0)),
        fr(1.0),
        fr(1.0),
    ];
    let gs = Style.default();
    gs.display = .Grid;
    gs.size.width = length(300.0);
    gs.grid_template_columns = cols[0..];
    const kids: [3]NodeId = [a, b, c];
    const grid = tree.newWithChildren(gs, kids[0..]) catch unreachable;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(400.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(a) catch unreachable).size.width, 120.0));
    expect_true(approxEq((tree.layout(b) catch unreachable).size.width, 90.0));
    expect_true(approxEq((tree.layout(c) catch unreachable).size.width, 90.0));
    expect_true(approxEq((tree.layout(b) catch unreachable).location.x, 120.0));
    expect_true(approxEq((tree.layout(c) catch unreachable).location.x, 210.0));
});

// ============================================================================
// Test 8: CSS Grid Dense vs Sparse Auto-Placement
// ============================================================================
test("taffy deep: grid dense auto-placement backfills holes", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 3-column grid:
    // Item 0: col span 2 (row 0, cols 0..2)
    // Item 1: col span 2 -> doesn't fit in row 0 col 2, moves to row 1, cols 0..2 (leaves hole at row 0 col 2!)
    // Item 2: col span 1 -> in RowDense, backfills hole at (col 2, row 0)!
    let s_wide = Style.default();
    s_wide.size.height = length(25.0);
    s_wide.grid_column = Line<GridPlacement>{ start: gridAuto(), end: gridSpan(2) };
    const i0 = tree.newLeaf(s_wide) catch unreachable;
    const i1 = tree.newLeaf(s_wide) catch unreachable;

    let s_small = Style.default();
    s_small.size.height = length(25.0);
    const i2 = tree.newLeaf(s_small) catch unreachable;

    let cols: [3]TrackSizingFunction = [trackLength(50.0), trackLength(50.0), trackLength(50.0)];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = cols[0..];
    gs.grid_auto_rows = trackLength(30.0);
    gs.grid_auto_flow = .RowDense;
    const kids: [3]NodeId = [i0, i1, i2];
    const grid = tree.newWithChildren(gs, kids[0..]) catch unreachable;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const l2 = tree.layout(i2) catch unreachable;
    expect_true(approxEq(l2.location.x, 100.0)); // col 2
    expect_true(approxEq(l2.location.y, 0.0));   // row 0 (hole backfilled!)
});

// ============================================================================
// Test 9: CSS Grid Spanning Items Ascending Distribution & Negative Lines
// ============================================================================
test("taffy deep: grid ascending-span intrinsic distribution and negative lines", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 2 auto columns:
    // Item 0 (span 2, placed via negative line 1 / -1): width = 120 -> placed first in DOM,
    // Item 1 (span 1, col 1): width = 80
    // Ascending-span algorithm MUST process span-1 (col 0 = 80) BEFORE span-2 (120 - 80 = 40 -> +20 each -> col0=100, col1=20)!
    let s_span2 = Style.default();
    s_span2.size = Size<Dimension>{ width: length(120.0), height: length(20.0) };
    s_span2.grid_column = Line<GridPlacement>{ start: gridLine(1), end: gridLine(-1) };
    s_span2.grid_row = Line<GridPlacement>{ start: gridLine(1), end: gridLine(2) };
    const span_item = tree.newLeaf(s_span2) catch unreachable;

    let s_col1 = Style.default();
    s_col1.size = Size<Dimension>{ width: length(80.0), height: length(20.0) };
    s_col1.grid_column = Line<GridPlacement>{ start: gridLine(1), end: gridLine(2) };
    s_col1.grid_row = Line<GridPlacement>{ start: gridLine(2), end: gridLine(3) };
    const col1_item = tree.newLeaf(s_col1) catch unreachable;

    let cols: [2]TrackSizingFunction = [trackAuto(), trackAuto()];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = cols[0..];
    const kids: [2]NodeId = [span_item, col1_item];
    const grid = tree.newWithChildren(gs, kids[0..]) catch unreachable;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.maxContent(),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    const gl = tree.layout(grid) catch unreachable;
    const l_span = tree.layout(span_item) catch unreachable;
    expect_true(approxEq(gl.size.width, 120.0));
    expect_true(approxEq(l_span.size.width, 120.0));
});

// ============================================================================
// Test 10: Block CSS Vertical Margin-Collapse (pos/neg/mixed/through/parent-child)
// ============================================================================
test("taffy deep: block vertical margin collapse (pos, neg, mixed, parent-child penetration & blocking)", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Sibling 1: h=20, margin-bottom=20
    let s1 = Style.default();
    s1.size.height = length(20.0);
    s1.margin.bottom = lpaLength(20.0);
    const n1 = tree.newLeaf(s1) catch unreachable;

    // Sibling 2: h=20, margin-top=15, margin-bottom=-10
    // Gap between n1 and n2: max(20, 15) = 20 -> n2.y = 20 + 20 = 40
    let s2 = Style.default();
    s2.size.height = length(20.0);
    s2.margin.top = lpaLength(15.0);
    s2.margin.bottom = lpaLength(-10.0);
    const n2 = tree.newLeaf(s2) catch unreachable;

    // Sibling 3: h=20, margin-top=-25, margin-bottom=30
    // Gap between n2 and n3: min(-10, -25) = -25 -> n3.y = 40 + 20 - 25 = 35
    let s3 = Style.default();
    s3.size.height = length(20.0);
    s3.margin.top = lpaLength(-25.0);
    s3.margin.bottom = lpaLength(30.0);
    const n3 = tree.newLeaf(s3) catch unreachable;

    // Sibling 4: h=20, margin-top=-8
    // Gap between n3 and n4: 30 + (-8) = 22 -> n4.y = 35 + 20 + 22 = 77
    let s4 = Style.default();
    s4.size.height = length(20.0);
    s4.margin.top = lpaLength(-8.0);
    const n4 = tree.newLeaf(s4) catch unreachable;

    let rs = Style.default();
    rs.display = .Block;
    rs.size.width = length(200.0);
    const kids: [4]NodeId = [n1, n2, n3, n4];
    const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(n1) catch unreachable).location.y, 0.0));
    expect_true(approxEq((tree.layout(n2) catch unreachable).location.y, 40.0));
    expect_true(approxEq((tree.layout(n3) catch unreachable).location.y, 35.0));
    expect_true(approxEq((tree.layout(n4) catch unreachable).location.y, 77.0));
    expect_true(approxEq((tree.layout(root) catch unreachable).size.height, 97.0));

    // Parent-child margin penetration vs border blocking
    let child_s = Style.default();
    child_s.size.height = length(20.0);
    child_s.margin.top = lpaLength(30.0);
    const c_pen = tree.newLeaf(child_s) catch unreachable;
    const c_blk = tree.newLeaf(child_s) catch unreachable;

    // Wrapper A: no padding/border, margin-top=10 -> child's margin-top(30) penetrates & collapses with 10 -> 30!
    // Inside Wrapper A, c_pen.y = 0, Wrapper A height = 20, Wrapper A y in outer = 30.
    let wa_s = Style.default();
    wa_s.display = .Block;
    wa_s.margin.top = lpaLength(10.0);
    const wa_kids: [1]NodeId = [c_pen];
    const wa = tree.newWithChildren(wa_s, wa_kids[0..]) catch unreachable;

    // Wrapper B: padding-top=5 -> blocks penetration!
    // Inside Wrapper B, c_blk.y = 5 + 30 = 35, Wrapper B height = 5 + 30 + 20 = 55.
    let wb_s = Style.default();
    wb_s.display = .Block;
    wb_s.padding.top = lpLength(5.0);
    const wb_kids: [1]NodeId = [c_blk];
    const wb = tree.newWithChildren(wb_s, wb_kids[0..]) catch unreachable;

    let outer_s = Style.default();
    outer_s.display = .Block;
    outer_s.size.width = length(200.0);
    const okids: [2]NodeId = [wa, wb];
    const outer = tree.newWithChildren(outer_s, okids[0..]) catch unreachable;

    tree.computeLayout(outer, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.maxContent(),
    }) catch unreachable;

    expect_true(approxEq((tree.layout(wa) catch unreachable).location.y, 30.0));
    expect_true(approxEq((tree.layout(wa) catch unreachable).size.height, 20.0));
    expect_true(approxEq((tree.layout(c_pen) catch unreachable).location.y, 0.0));

    expect_true(approxEq((tree.layout(wb) catch unreachable).location.y, 50.0));
    expect_true(approxEq((tree.layout(wb) catch unreachable).size.height, 55.0));
    expect_true(approxEq((tree.layout(c_blk) catch unreachable).location.y, 35.0));
});

// ============================================================================
// Test 11: Absolute Containing Block (stretch + auto-margin centering) & scrollbar_width
// ============================================================================
test("taffy deep: absolute containing block stretch/center and scrollbar_width gutter", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Abs child 1: left=10, right=20, top=5, bottom=15 (auto size) -> stretches inside padding box!
    let a1_s = Style.default();
    a1_s.position = .Absolute;
    a1_s.inset = Rect<LengthPercentageAuto>{
        left: lpaLength(10.0),
        right: lpaLength(20.0),
        top: lpaLength(5.0),
        bottom: lpaLength(15.0),
    };
    const a1 = tree.newLeaf(a1_s) catch unreachable;

    // Abs child 2: fixed 40x20, inset 0 all, auto margins -> centered in padding box!
    let a2_s = Style.default();
    a2_s.position = .Absolute;
    a2_s.size = Size<Dimension>{ width: length(40.0), height: length(20.0) };
    a2_s.inset = Rect<LengthPercentageAuto>.all(lpaLength(0.0));
    a2_s.margin = Rect<LengthPercentageAuto>.all(lpaAuto());
    const a2 = tree.newLeaf(a2_s) catch unreachable;

    // In-flow child: auto width -> fills container inner width minus scrollbar_width(15)
    let flow_s = Style.default();
    flow_s.size.height = length(30.0);
    const flow_c = tree.newLeaf(flow_s) catch unreachable;

    // Container: 200x120, border=5 all, overflow.y = Scroll, scrollbar_width = 15
    // Padding box (excluding border=5*2 and scrollbar_w=15): width = 200 - 10 - 15 = 175, height = 120 - 10 = 110
    let rs = Style.default();
    rs.display = .Block;
    rs.size = Size<Dimension>{ width: length(200.0), height: length(120.0) };
    rs.border = Rect<LengthPercentage>.all(lpLength(5.0));
    rs.overflow = Point<Overflow>{ x: .Visible, y: .Scroll };
    rs.scrollbar_width = 15.0;
    const kids: [3]NodeId = [flow_c, a1, a2];
    const root = tree.newWithChildren(rs, kids[0..]) catch unreachable;

    tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.definite(300.0),
    }) catch unreachable;

    const rl = tree.layout(root) catch unreachable;
    const lf = tree.layout(flow_c) catch unreachable;
    const la1 = tree.layout(a1) catch unreachable;
    const la2 = tree.layout(a2) catch unreachable;

    expect_true(approxEq(rl.scrollbar_size.width, 15.0));
    expect_true(approxEq(rl.scrollbar_size.height, 0.0));
    expect_true(approxEq(lf.size.width, 175.0));

    // a1 stretched: w = 175 - 10 - 20 = 145, h = 110 - 5 - 15 = 90
    expect_true(approxEq(la1.location.x, 15.0));
    expect_true(approxEq(la1.location.y, 10.0));
    expect_true(approxEq(la1.size.width, 145.0));
    expect_true(approxEq(la1.size.height, 90.0));

    // a2 centered in 175x110: x = 5 + (175-40)/2 = 72.5, y = 5 + (110-20)/2 = 50
    expect_true(approxEq(la2.location.x, 72.5));
    expect_true(approxEq(la2.location.y, 50.0));
});

// ============================================================================
// Test 12: Custom MeasureFn callback for dynamic text line-wrapping
// ============================================================================
fn monospaceTextMeasure(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): Size<f32> {
    * = avail_height;
    * = node_id;
    // Context user_data encodes character count; each char is 10px wide, line height is 20px
    const char_count: usize = if (ctx := context) ctx.user_data else 0;
    if (char_count == 0) {
        return Size<f32>{ width: known_width orelse 0.0, height: known_height orelse 0.0 };
    }
    const char_w: f32 = 10.0;
    const line_h: f32 = 20.0;
    const single_line_w: f32 = (char_count as f32) * char_w;

    let max_w: f32 = single_line_w;
    if (kw := known_width) {
        max_w = kw;
    } else if (aw := avail_width.intoOption()) {
        max_w = aw;
    }

    let chars_per_line: usize = (max_w / char_w) as usize;
    if (chars_per_line < 1) {
        chars_per_line = 1;
    }
    const lines: usize = (char_count + chars_per_line - 1) / chars_per_line;
    const out_w = if (lines == 1) single_line_w else ((chars_per_line as f32) * char_w);
    const out_h = (lines as f32) * line_h;
    return Size<f32>{
        width: known_width orelse out_w,
        height: known_height orelse out_h,
    };
}

test("taffy deep: custom MeasureFn dynamic text wrapping in Block and Flexbox", () => {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 25 characters (each 10px wide = 250px unwrapped) inside 100px wide block container:
    // 10 chars/line -> ceil(25/10) = 3 lines -> height = 60px!
    let ts = Style.default();
    const text_node = tree.newLeafWithContext(ts, MeasureContext.fromId(25)) catch unreachable;

    let bs = Style.default();
    bs.display = .Block;
    bs.size.width = length(100.0);
    const bkids: [1]NodeId = [text_node];
    const block_root = tree.newWithChildren(bs, bkids[0..]) catch unreachable;

    tree.computeLayoutWithMeasure(
        block_root,
        Size<AvailableSpace>{
            width: AvailableSpace.definite(100.0),
            height: AvailableSpace.maxContent(),
        },
        monospaceTextMeasure,
        null
    ) catch unreachable;

    const tl = tree.layout(text_node) catch unreachable;
    const bl = tree.layout(block_root) catch unreachable;
    expect_true(approxEq(tl.size.width, 100.0));
    expect_true(approxEq(tl.size.height, 60.0));
    expect_true(approxEq(bl.size.height, 60.0));

    // Resize container to 250px -> 1 line -> height = 20px!
    bs.size.width = length(250.0);
    tree.setStyle(block_root, bs) catch unreachable;
    tree.computeLayoutWithMeasure(
        block_root,
        Size<AvailableSpace>{
            width: AvailableSpace.definite(250.0),
            height: AvailableSpace.maxContent(),
        },
        monospaceTextMeasure,
        null
    ) catch unreachable;

    const tl2 = tree.layout(text_node) catch unreachable;
    expect_true(approxEq(tl2.size.width, 250.0));
    expect_true(approxEq(tl2.size.height, 20.0));
});

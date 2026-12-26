// Comprehensive unit tests for CSS Grid Baseline Alignment & Track Sizing Shim in @cap/taffy:
// 1. FirstBaseline vs LastBaseline sharing groups & auto/definite row track sizing shims
// 2. Column-axis justify-self: baseline / last baseline & column track sizing shims
// 3. vertical-lr & vertical-rl writing modes (container & item) & baseline sharing compatibility
// 4. Orthogonal items, synthesized baselines, cyclic % / auto-margin / replaced / overflow skip rules,
//    and multi-span (span > 1) baseline participation & grouping.
const std = @import("std");
import {
    AlignContent,
    AlignItems,
    AlignSelf,
    AvailableSpace,
    Contain,
    Dimension,
    Direction,
    Display,
    FlexDirection,
    FlexWrap,
    GridPlacement,
    JustifyContent,
    LeafMeasureOutput,
    LengthPercentage,
    LengthPercentageAuto,
    Line,
    MeasureContext,
    NodeId,
    Overflow,
    Point,
    Rect,
    Size,
    Style,
    TaffyTree,
    TrackSizingFunction,
    WritingMode,
    parseAlignContent,
    parseWritingMode,
} from "../../packages/taffy/src/index.cp";

struct LeafSpec {
    w: f32 = 0.0;
    h: f32 = 0.0;
    fb_x: f32? = null;
    lb_x: f32? = null;
    fb_y: f32? = null;
    lb_y: f32? = null;
}

const MAX_SPECS: usize = 64;
struct TestMeasureCtx {
    specs: [MAX_SPECS]LeafSpec = [LeafSpec{}; MAX_SPECS];
}

fn testMeasureWithBaselines(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_w;
    * = avail_h;
    * = node_id;
    if (mc := context) {
        if (mc.user_data != 0 && (mc.tag as usize) < MAX_SPECS) {
            const ctx: *const TestMeasureCtx = unsafe { @ptrFromInt(mc.user_data) };
            const sp = ctx.specs[mc.tag as usize];
            return LeafMeasureOutput{
                size: Size<f32>{
                    width: known_w orelse sp.w,
                    height: known_h orelse sp.h,
                },
                first_baseline_x: sp.fb_x,
                last_baseline_x: sp.lb_x,
                first_baseline_y: sp.fb_y,
                last_baseline_y: sp.lb_y,
            };
        }
    }
    return LeafMeasureOutput{};
}

fn specCtx(ctx: *const TestMeasureCtx, tag: u32): MeasureContext {
    return MeasureContext.withTag(unsafe { @intFromPtr(ctx) }, tag);
}

fn pxTracks(vals: []const f32, out: []TrackSizingFunction): []const TrackSizingFunction {
    let i: usize = 0;
    while (i < vals.len) : (i += 1) {
        out[i] = TrackSizingFunction.length(vals[i]);
    }
    return out[0..vals.len];
}

// ----------------------------------------------------------------------------
// Suite 1: FirstBaseline vs LastBaseline sharing groups & row track expansion
// ----------------------------------------------------------------------------
fn testFirstAndLastBaselineRowShim(): !void {
    let mctx = TestMeasureCtx{};
    // Item A (LastBaseline): h=40, margin={top:5, bottom:5}, fb_y=12, lb_y=32 -> descent = 5 + (40 - 32) = 13
    mctx.specs[0] = LeafSpec{ w: 50.0, h: 40.0, fb_y: 12.0, lb_y: 32.0 };
    // Item B (LastBaseline): h=50, margin={top:0, bottom:10}, fb_y=10, lb_y=20 -> descent = 10 + (50 - 20) = 40
    mctx.specs[1] = LeafSpec{ w: 50.0, h: 50.0, fb_y: 10.0, lb_y: 20.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let sa = Style.default();
    sa.align_self = .LastBaseline;
    sa.margin = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.zero(),
        right: LengthPercentageAuto.zero(),
        top: LengthPercentageAuto.length(5.0),
        bottom: LengthPercentageAuto.length(5.0),
    };
    const na = try tree.newLeafWithContext(sa, specCtx(&mctx, 0));

    let sb = Style.default();
    sb.align_self = .LastBaseline;
    sb.margin = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.zero(),
        right: LengthPercentageAuto.zero(),
        top: LengthPercentageAuto.zero(),
        bottom: LengthPercentageAuto.length(10.0),
    };
    const nb = try tree.newLeafWithContext(sb, specCtx(&mctx, 1));

    let cols: [2]TrackSizingFunction = [TrackSizingFunction.length(60.0), TrackSizingFunction.length(60.0)];
    let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    let ch: [2]u32 = [na, nb];
    const grid = try tree.newWithChildren(gs, &ch);

    try tree.computeLayoutWithBaselines(
        grid,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );

    const gl = try tree.layout(grid);
    const al = try tree.layout(na);
    const bl = try tree.layout(nb);
    // max_descent = 40; A shim = 40 - 13 = 27 -> A contrib = 5 + 40 + 5 + 27 = 77; B contrib = 60 -> row height = 77.
    try std.testing.expectApproxEqAbs(@as(f32, 77.0), gl.size.height, 0.01);
    // A: y = 77 - 5 - 27 - 40 = 5 (last baseline at 5 + 32 = 37)
    // B: y = 77 - 10 - 0 - 50 = 17 (last baseline at 17 + 20 = 37)
    try std.testing.expectApproxEqAbs(@as(f32, 5.0), al.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 17.0), bl.location.y, 0.01);

    // Sub-case 1b: Mixed FirstBaseline + LastBaseline in the SAME auto row must stay in SEPARATE groups!
    // First group: F1 (h=40, fb_y=10 -> asc=10), F2 (h=30, fb_y=25 -> asc=25) -> max_asc=25, F1 shim=15 -> total=55
    // Last group:  L1 (h=40, lb_y=35 -> desc=5), L2 (h=40, lb_y=15 -> desc=25) -> max_desc=25, L1 shim=20 -> total=60
    // Row height = max(55, 60) = 60. F1 y=15 (bl=25), F2 y=0 (bl=25); L1 y=0 (lb=35), L2 y=20 (lb=35).
    mctx.specs[2] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 10.0, lb_y: 35.0 };
    mctx.specs[3] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 25.0, lb_y: 25.0 };
    mctx.specs[4] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 10.0, lb_y: 35.0 };
    mctx.specs[5] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 10.0, lb_y: 15.0 };

    let sf = Style.default();
    sf.align_self = .Baseline;
    const f1 = try tree.newLeafWithContext(sf, specCtx(&mctx, 2));
    const f2 = try tree.newLeafWithContext(sf, specCtx(&mctx, 3));

    let sl = Style.default();
    sl.align_self = .LastBaseline;
    const l1 = try tree.newLeafWithContext(sl, specCtx(&mctx, 4));
    const l2 = try tree.newLeafWithContext(sl, specCtx(&mctx, 5));

    let cols4: [4]TrackSizingFunction = [
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
    ];
    let gs2 = Style.default();
    gs2.display = .Grid;
    gs2.grid_template_columns = &cols4;
    gs2.grid_template_rows = &rows;
    let ch4: [4]u32 = [f1, f2, l1, l2];
    const grid2 = try tree.newWithChildren(gs2, &ch4);

    try tree.computeLayoutWithBaselines(
        grid2,
        Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );

    const g2l = try tree.layout(grid2);
    const f1l = try tree.layout(f1);
    const f2l = try tree.layout(f2);
    const l1l = try tree.layout(l1);
    const l2l = try tree.layout(l2);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), g2l.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 15.0), f1l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), f2l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), l2l.location.y, 0.01);

    // Sub-case 1c: Definite 100px row with LastBaseline group sits flush at bottom (y_end = 100)
    let rows_def: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    let gs3 = Style.default();
    gs3.display = .Grid;
    gs3.grid_template_columns = &cols;
    gs3.grid_template_rows = &rows_def;
    const l1b = try tree.newLeafWithContext(sl, specCtx(&mctx, 4));
    const l2b = try tree.newLeafWithContext(sl, specCtx(&mctx, 5));
    let ch_def: [2]u32 = [l1b, l2b];
    const grid3 = try tree.newWithChildren(gs3, &ch_def);
    try tree.computeLayoutWithBaselines(
        grid3,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.definite(100.0) },
        testMeasureWithBaselines,
        null
    );
    const l1bl = try tree.layout(l1b);
    const l2bl = try tree.layout(l2b);
    // max_descent = 25 -> L1b y = 100 - 20 - 40 = 40 (last bl = 75), L2b y = 100 - 0 - 40 = 60 (last bl = 75)
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1bl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l2bl.location.y, 0.01);

    // Sub-case 1d: Block containers propagate distinct first_baseline_y and last_baseline_y into Grid
    let blk_c1_s = Style.default();
    blk_c1_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(15.0) };
    let blk_c2_s = Style.default();
    blk_c2_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(25.0) };
    const bc1 = try tree.newLeaf(blk_c1_s);
    const bc2 = try tree.newLeaf(blk_c2_s);
    let blk_a_s = Style.default();
    blk_a_s.display = .Block;
    blk_a_s.align_self = .LastBaseline;
    blk_a_s.padding.bottom = LengthPercentage.length(20.0);
    // Block A: children at [0..15] and [15..40], padding-bottom=20 -> h=60, first_bl=15, last_bl=40 -> descent=20
    let blk_a_ch: [2]u32 = [bc1, bc2];
    const blk_a = try tree.newWithChildren(blk_a_s, &blk_a_ch);

    const bc3 = try tree.newLeaf(blk_c1_s);
    let blk_b_s = Style.default();
    blk_b_s.display = .Block;
    blk_b_s.align_self = .LastBaseline;
    blk_b_s.size.height = Dimension.length(50.0);
    // Block B: child [0..15] inside h=50 -> last_bl=15 -> descent=35
    let blk_b_ch: [1]u32 = [bc3];
    const blk_b = try tree.newWithChildren(blk_b_s, &blk_b_ch);

    let ch_blk: [2]u32 = [blk_a, blk_b];
    const grid_blk = try tree.newWithChildren(gs, &ch_blk);
    try tree.computeLayout(
        grid_blk,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() }
    );
    const gbl_lay = try tree.layout(grid_blk);
    const ba_lay = try tree.layout(blk_a);
    const bb_lay = try tree.layout(blk_b);
    // max_descent = max(20, 35) = 35 -> A shim = 15 -> A contrib = 60 + 15 = 75 -> row h = 75
    // A y = 75 - 15 - 60 = 0 (last bl = 40); B y = 75 - 0 - 50 = 25 (last bl = 25 + 15 = 40)
    try std.testing.expectApproxEqAbs(@as(f32, 75.0), gbl_lay.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), ba_lay.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 25.0), bb_lay.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 2: Column-axis justify-self: baseline / last baseline & column shim
// ----------------------------------------------------------------------------
fn testColumnAxisJustifyBaselineAndShim(): !void {
    let mctx = TestMeasureCtx{};
    // WPT grid-baseline-justify-001 exact geometry:
    // Horizontal grid with 1 auto column, 3 vertical-rl items (justify-self: baseline), border L/R = 10px:
    // Item 1: content w=60 (border-box w=80), content fb_x=44 -> border-box fb_x=54 (from right = 26)
    // Item 2: content w=40 (border-box w=60), content fb_x=8  -> border-box fb_x=18 (from right = 42)
    // Item 3: content w=10 (border-box w=30), content fb_x=2  -> border-box fb_x=12 (from right = 18)
    mctx.specs[0] = LeafSpec{ w: 60.0, h: 20.0, fb_x: 44.0, lb_x: 4.0 };
    mctx.specs[1] = LeafSpec{ w: 40.0, h: 40.0, fb_x: 8.0, lb_x: 8.0 };
    mctx.specs[2] = LeafSpec{ w: 10.0, h: 10.0, fb_x: 2.0, lb_x: 2.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let item_s = Style.default();
    item_s.writing_mode = .VerticalRl;
    item_s.justify_self = .Baseline;
    item_s.align_self = .Start;
    item_s.border = Rect<LengthPercentage>{
        left: LengthPercentage.length(10.0),
        right: LengthPercentage.length(10.0),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    const n1 = try tree.newLeafWithContext(item_s, specCtx(&mctx, 0));
    const n2 = try tree.newLeafWithContext(item_s, specCtx(&mctx, 1));
    const n3 = try tree.newLeafWithContext(item_s, specCtx(&mctx, 2));

    let cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let rows: [3]TrackSizingFunction = [
        TrackSizingFunction.maxContent(),
        TrackSizingFunction.maxContent(),
        TrackSizingFunction.maxContent(),
    ];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    let ch: [3]u32 = [n1, n2, n3];
    const grid = try tree.newWithChildren(gs, &ch);

    try tree.computeLayoutWithBaselines(
        grid,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );

    const gl = try tree.layout(grid);
    const l1 = try tree.layout(n1);
    const l2 = try tree.layout(n2);
    const l3 = try tree.layout(n3);

    // max_from_right = 42 -> shims: n1=16 (80+16=96), n2=0 (60), n3=24 (30+24=54) -> col width = 96!
    try std.testing.expectApproxEqAbs(@as(f32, 96.0), gl.size.width, 0.01);
    // All baselines align at x = 96 - 42 = 54:
    // n1: x = 96 - 16 - 80 = 0  (bl = 0 + 54 = 54)
    // n2: x = 96 - 0  - 60 = 36 (bl = 36 + 18 = 54)
    // n3: x = 96 - 24 - 30 = 42 (bl = 42 + 12 = 54)
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 36.0), l2.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 42.0), l3.location.x, 0.01);

    // Sub-case 2b: Column-axis justify-self: last baseline on vertical-lr items (aligns to RIGHT)
    // Item A: w=50, lb_x=40 (from right = 10); Item B: w=60, lb_x=20 (from right = 40)
    // max_from_right = 40 -> A shim = 30 -> A contrib = 80 -> col width = 80; A x=0 (lb=40), B x=20 (lb=40)
    mctx.specs[3] = LeafSpec{ w: 50.0, h: 20.0, fb_x: 10.0, lb_x: 40.0 };
    mctx.specs[4] = LeafSpec{ w: 60.0, h: 20.0, fb_x: 10.0, lb_x: 20.0 };

    let vlr_lb = Style.default();
    vlr_lb.writing_mode = .VerticalLr;
    vlr_lb.justify_self = .LastBaseline;
    vlr_lb.align_self = .Start;
    const va = try tree.newLeafWithContext(vlr_lb, specCtx(&mctx, 3));
    const vb = try tree.newLeafWithContext(vlr_lb, specCtx(&mctx, 4));
    let rows2: [2]TrackSizingFunction = [TrackSizingFunction.length(30.0), TrackSizingFunction.length(30.0)];
    let gs2 = Style.default();
    gs2.display = .Grid;
    gs2.grid_template_columns = &cols;
    gs2.grid_template_rows = &rows2;
    let ch2: [2]u32 = [va, vb];
    const grid2 = try tree.newWithChildren(gs2, &ch2);

    try tree.computeLayoutWithBaselines(
        grid2,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );
    const g2l = try tree.layout(grid2);
    const val = try tree.layout(va);
    const vbl = try tree.layout(vb);
    try std.testing.expectApproxEqAbs(@as(f32, 80.0), g2l.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), val.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), vbl.location.x, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 3: vertical-lr & vertical-rl writing modes (WPT synthesized-001 exact)
// ----------------------------------------------------------------------------
fn testVerticalWritingModesAndSynthesis(): !void {
    // 3a. WritingMode CSS parser coverage
    try std.testing.expectEqual(WritingMode.HorizontalTb, try parseWritingMode("horizontal-tb"));
    try std.testing.expectEqual(WritingMode.VerticalLr, try parseWritingMode("vertical-lr"));
    try std.testing.expectEqual(WritingMode.VerticalRl, try parseWritingMode("vertical-rl"));

    let mctx = TestMeasureCtx{};
    // WPT grid-column-axis-self-baseline-synthesized-001:
    // Case A: VerticalLR grid (physical X = block axis: 200px, 100px; physical Y = inline axis: 100px, 200px)
    // Item 1 (horizontal-tb, w=200, h=100): orthogonal -> synthesized vertical baseline = 0.0 (left edge)
    // Item 2 (vertical-lr, w=125 = paddingLeft 25 + content 100, content fb_x=10 -> border-box fb_x=35)
    mctx.specs[0] = LeafSpec{ w: 200.0, h: 100.0, fb_y: 12.0, lb_y: 80.0 };
    mctx.specs[1] = LeafSpec{ w: 100.0, h: 200.0, fb_x: 10.0, lb_x: 60.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let s_h = Style.default();
    s_h.writing_mode = .HorizontalTb;
    s_h.size = Size<Dimension>{ width: Dimension.length(200.0), height: Dimension.length(100.0) };
    const h_item = try tree.newLeafWithContext(s_h, specCtx(&mctx, 0));

    let s_vlr = Style.default();
    s_vlr.writing_mode = .VerticalLr;
    s_vlr.padding.left = LengthPercentage.length(25.0);
    const vlr_item = try tree.newLeafWithContext(s_vlr, specCtx(&mctx, 1));

    let cols_x: [2]TrackSizingFunction = [TrackSizingFunction.length(200.0), TrackSizingFunction.length(100.0)];
    let rows_y: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(200.0)];
    let gs_vlr = Style.default();
    gs_vlr.display = .Grid;
    gs_vlr.writing_mode = .VerticalLr;
    gs_vlr.direction = .Ltr;
    gs_vlr.grid_template_columns = &cols_x;
    gs_vlr.grid_template_rows = &rows_y;
    gs_vlr.justify_items = .Baseline;
    gs_vlr.align_items = .Start;

    let s_h_placed = s_h;
    s_h_placed.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    s_h_placed.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    try tree.setStyle(h_item, s_h_placed);

    let s_vlr_placed = s_vlr;
    s_vlr_placed.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    s_vlr_placed.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    try tree.setStyle(vlr_item, s_vlr_placed);

    let ch_v: [2]u32 = [h_item, vlr_item];
    const grid_vlr = try tree.newWithChildren(gs_vlr, &ch_v);

    try tree.computeLayoutWithBaselines(
        grid_vlr,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(300.0) },
        testMeasureWithBaselines,
        null
    );

    const hl = try tree.layout(h_item);
    const vlrl = try tree.layout(vlr_item);
    // In vertical-lr: max_from_left = max(0, 35) = 35 -> horizontal item shifts to x=35, vertical-lr item at x=0!
    try std.testing.expectApproxEqAbs(@as(f32, 35.0), hl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), vlrl.location.x, 0.01);

    // Case B: VerticalRL grid (physical X = block axis right-to-left: track 0 = [100, 300], track 1 = [0, 100])
    // Item 1 (horizontal-tb, w=200): synthesized bl_x = 0.0 -> from right = 200
    // Item 2 (vertical-rl, paddingRight=25, content w=100, content fb_x=60 -> border-box w=125, fb_x=60 -> from right = 65)
    mctx.specs[2] = LeafSpec{ w: 100.0, h: 200.0, fb_x: 60.0, lb_x: 10.0 };
    const h_item_rl = try tree.newLeafWithContext(s_h_placed, specCtx(&mctx, 0));

    let s_vrl = Style.default();
    s_vrl.writing_mode = .VerticalRl;
    s_vrl.padding.right = LengthPercentage.length(25.0);
    s_vrl.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    s_vrl.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    const vrl_item = try tree.newLeafWithContext(s_vrl, specCtx(&mctx, 2));

    let gs_vrl = gs_vlr;
    gs_vrl.writing_mode = .VerticalRl;
    gs_vrl.direction = .Rtl;
    let ch_rl: [2]u32 = [h_item_rl, vrl_item];
    const grid_vrl = try tree.newWithChildren(gs_vrl, &ch_rl);

    try tree.computeLayoutWithBaselines(
        grid_vrl,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(300.0) },
        testMeasureWithBaselines,
        null
    );

    const hrl_l = try tree.layout(h_item_rl);
    const vrl_l = try tree.layout(vrl_item);
    // Track 0 in RTL is [100, 300]: max_from_right = max(200, 65) = 200
    // Horizontal item: shim=0 -> x = 300 - 200 = 100
    // VerticalRL item: shim=135 -> x = 300 - 135 - 125 = 40 (matches WPT data-offset-x="40"!)
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), hrl_l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), vrl_l.location.x, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 4: Orthogonal synthesis, incompatible groups, multi-span & skip rules
// ----------------------------------------------------------------------------
fn testOrthogonalMultiSpanAndSkipRules(): !void {
    let mctx = TestMeasureCtx{};
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 4a. Horizontal grid + vertical orthogonal item (align-items: baseline):
    // Vertical item (h=200) synthesizes horizontal baseline at height=200 (ignoring fb_x);
    // Horizontal item (h=100, fb_y=40) shifts to y = 200 - 40 = 160!
    mctx.specs[0] = LeafSpec{ w: 100.0, h: 200.0, fb_x: 50.0, fb_y: 10.0 };
    mctx.specs[1] = LeafSpec{ w: 200.0, h: 100.0, fb_y: 40.0, lb_y: 80.0 };

    let sv = Style.default();
    sv.writing_mode = .VerticalRl;
    const nv = try tree.newLeafWithContext(sv, specCtx(&mctx, 0));
    let sh = Style.default();
    sh.writing_mode = .HorizontalTb;
    const nh = try tree.newLeafWithContext(sh, specCtx(&mctx, 1));

    let cols_a: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(200.0)];
    let rows_a: [1]TrackSizingFunction = [TrackSizingFunction.length(200.0)];
    let gsa = Style.default();
    gsa.display = .Grid;
    gsa.grid_template_columns = &cols_a;
    gsa.grid_template_rows = &rows_a;
    gsa.align_items = .Baseline;
    let cha: [2]u32 = [nv, nh];
    const ga = try tree.newWithChildren(gsa, &cha);

    try tree.computeLayoutWithBaselines(
        ga,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(200.0) },
        testMeasureWithBaselines,
        null
    );
    const nvl = try tree.layout(nv);
    const nhl = try tree.layout(nh);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), nvl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 160.0), nhl.location.y, 0.01);

    // 4b. Incompatible sharing groups on column axis (WPT grid-row-axis-self-baseline-synthesized-001):
    // Horizontal LTR grid (col0 = 200px, justify-items: baseline):
    // Horizontal item (w=200) -> LEFT group; VerticalRL item (w=125, fb_x=60) -> RIGHT group (does NOT share!).
    // Expected: Horizontal item x=0, VerticalRL item aligns to right edge x = 200 - 125 = 75!
    mctx.specs[2] = LeafSpec{ w: 200.0, h: 100.0, fb_y: 12.0 };
    mctx.specs[3] = LeafSpec{ w: 125.0, h: 200.0, fb_x: 60.0 };
    const h_inc = try tree.newLeafWithContext(sh, specCtx(&mctx, 2));
    const vrl_inc = try tree.newLeafWithContext(sv, specCtx(&mctx, 3));

    let cols_b: [1]TrackSizingFunction = [TrackSizingFunction.length(200.0)];
    let rows_b: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(200.0)];
    let gsb = Style.default();
    gsb.display = .Grid;
    gsb.grid_template_columns = &cols_b;
    gsb.grid_template_rows = &rows_b;
    gsb.justify_items = .Baseline;
    gsb.align_items = .Start;
    let chb: [2]u32 = [h_inc, vrl_inc];
    const gb = try tree.newWithChildren(gsb, &chb);
    try tree.computeLayoutWithBaselines(
        gb,
        Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.definite(300.0) },
        testMeasureWithBaselines,
        null
    );
    const h_incl = try tree.layout(h_inc);
    const vrl_incl = try tree.layout(vrl_inc);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), h_incl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 75.0), vrl_incl.location.x, 0.01);

    // 4c. Multi-span (span > 1) baseline grouping (WPT grid-justify-baseline-005 exact!):
    // 3 columns of 50px each (total 150px), 4 rows of 50px, all items vertical-rl (w=40, fb_x=30, lb_x=10):
    // Row 1: col 3, justify-self: baseline, margin-right=10 -> RIGHT group of col 2 -> x = 150 - 10 - 40 = 100
    // Row 2: span 3, justify-self: baseline                 -> RIGHT group of col 2 -> shim=10 -> x = 100
    // Row 3: col 1, justify-self: last baseline, margin-left=10 -> LEFT group of col 0 -> x = 10
    // Row 4: span 3, justify-self: last baseline            -> LEFT group of col 0 -> shim=10 -> x = 10
    mctx.specs[4] = LeafSpec{ w: 40.0, h: 40.0, fb_x: 30.0, lb_x: 10.0 };

    let sp1 = Style.default();
    sp1.writing_mode = .VerticalRl;
    sp1.justify_self = .Baseline;
    sp1.align_self = .Start;
    sp1.margin.right = LengthPercentageAuto.length(10.0);
    sp1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    sp1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
    const m1 = try tree.newLeafWithContext(sp1, specCtx(&mctx, 4));

    let sp2 = Style.default();
    sp2.writing_mode = .VerticalRl;
    sp2.justify_self = .Baseline;
    sp2.align_self = .Start;
    sp2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    sp2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(3) };
    const m2 = try tree.newLeafWithContext(sp2, specCtx(&mctx, 4));

    let sp3 = Style.default();
    sp3.writing_mode = .VerticalRl;
    sp3.justify_self = .LastBaseline;
    sp3.align_self = .Start;
    sp3.margin.left = LengthPercentageAuto.length(10.0);
    sp3.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
    sp3.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    const m3 = try tree.newLeafWithContext(sp3, specCtx(&mctx, 4));

    let sp4 = Style.default();
    sp4.writing_mode = .VerticalRl;
    sp4.justify_self = .LastBaseline;
    sp4.align_self = .Start;
    sp4.grid_row = Line<GridPlacement>{ start: GridPlacement.line(4), end: GridPlacement.line(5) };
    sp4.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(3) };
    const m4 = try tree.newLeafWithContext(sp4, specCtx(&mctx, 4));

    let cols_c: [3]TrackSizingFunction = [
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
    ];
    let rows_c: [4]TrackSizingFunction = [
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
    ];
    let gsc = Style.default();
    gsc.display = .Grid;
    gsc.grid_template_columns = &cols_c;
    gsc.grid_template_rows = &rows_c;
    let chc: [4]u32 = [m1, m2, m3, m4];
    const gc = try tree.newWithChildren(gsc, &chc);
    try tree.computeLayoutWithBaselines(
        gc,
        Size<AvailableSpace>{ width: AvailableSpace.definite(150.0), height: AvailableSpace.definite(200.0) },
        testMeasureWithBaselines,
        null
    );
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), (try tree.layout(m1)).location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), (try tree.layout(m2)).location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 10.0), (try tree.layout(m3)).location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 10.0), (try tree.layout(m4)).location.x, 0.01);

    // 4d. Multi-row span 2 with LastBaseline shares row_end - 1 (row 1), NOT row 0!
    // Row 0 = 40px, Row 1 = 40px (total 80px).
    // Item R1 (row 1 only, align_self: LastBaseline, h=40, lb_y=10 -> descent=30)
    // Item Span (rows 0..2, align_self: LastBaseline, h=60, lb_y=50 -> descent=10)
    // Both join row_last[1]: max_descent=30 -> Span gets shim=20 -> y = 80 - 20 - 60 = 0 (lb at 50); R1 y = 40 (lb at 50)!
    mctx.specs[5] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 10.0, lb_y: 10.0 };
    mctx.specs[6] = LeafSpec{ w: 40.0, h: 60.0, fb_y: 10.0, lb_y: 50.0 };
    let sr1 = Style.default();
    sr1.align_self = .LastBaseline;
    sr1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    sr1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    const nr1 = try tree.newLeafWithContext(sr1, specCtx(&mctx, 5));

    let sspan = Style.default();
    sspan.align_self = .LastBaseline;
    sspan.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    sspan.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(2) };
    const nspan = try tree.newLeafWithContext(sspan, specCtx(&mctx, 6));

    let cols_d: [2]TrackSizingFunction = [TrackSizingFunction.length(50.0), TrackSizingFunction.length(50.0)];
    let rows_d: [2]TrackSizingFunction = [TrackSizingFunction.length(40.0), TrackSizingFunction.length(40.0)];
    let gsd = Style.default();
    gsd.display = .Grid;
    gsd.grid_template_columns = &cols_d;
    gsd.grid_template_rows = &rows_d;
    let chd: [2]u32 = [nr1, nspan];
    const gd = try tree.newWithChildren(gsd, &chd);
    try tree.computeLayoutWithBaselines(
        gd,
        Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(80.0) },
        testMeasureWithBaselines,
        null
    );
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), (try tree.layout(nr1)).location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(nspan)).location.y, 0.01);

    // 4e. Skip rules: cyclic percentage height (empty 200% in auto row) & auto-margin skip baseline
    let s_fixed = Style.default();
    s_fixed.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(50.0) };
    s_fixed.align_self = .Baseline;
    const n_fixed = try tree.newLeaf(s_fixed);

    let s_pct = Style.default();
    s_pct.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.percent(2.0) };
    s_pct.align_self = .Baseline;
    const n_pct = try tree.newLeaf(s_pct);

    let s_autom = Style.default();
    s_autom.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(20.0) };
    s_autom.align_self = .Baseline;
    s_autom.margin.top = LengthPercentageAuto.auto();
    const n_autom = try tree.newLeaf(s_autom);

    let cols_e: [3]TrackSizingFunction = [
        TrackSizingFunction.length(100.0),
        TrackSizingFunction.length(100.0),
        TrackSizingFunction.length(100.0),
    ];
    let rows_e: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let gse = Style.default();
    gse.display = .Grid;
    gse.grid_template_columns = &cols_e;
    gse.grid_template_rows = &rows_e;
    let che: [3]u32 = [n_fixed, n_pct, n_autom];
    const ge = try tree.newWithChildren(gse, &che);
    try tree.computeLayout(
        ge,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.maxContent() }
    );
    const gel = try tree.layout(ge);
    const pctl = try tree.layout(n_pct);
    const automl = try tree.layout(n_autom);
    // Row stays 50px; cyclic % item skips baseline (y=0, resolves 200% of 50 = 100px); auto-margin top pushes to y=30
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), gel.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), pctl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), pctl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 30.0), automl.location.y, 0.01);

    // 4f. Replaced / overflow:hidden / contain:layout synthesize border-box edge even if measure returns fb_y
    mctx.specs[7] = LeafSpec{ w: 50.0, h: 80.0, fb_y: 10.0, lb_y: 10.0 };
    mctx.specs[8] = LeafSpec{ w: 50.0, h: 40.0, fb_y: 20.0, lb_y: 20.0 };
    let s_rep = Style.default();
    s_rep.is_replaced = true;
    s_rep.align_self = .Baseline;
    const n_rep = try tree.newLeafWithContext(s_rep, specCtx(&mctx, 7));

    let s_ov = Style.default();
    s_ov.overflow = Point<Overflow>{ x: .Hidden, y: .Hidden };
    s_ov.align_self = .Baseline;
    const n_ov = try tree.newLeafWithContext(s_ov, specCtx(&mctx, 7));

    let s_cnt = Style.default();
    s_cnt.contain = Contain.layout();
    s_cnt.align_self = .Baseline;
    const n_cnt = try tree.newLeafWithContext(s_cnt, specCtx(&mctx, 7));

    let s_txt = Style.default();
    s_txt.align_self = .Baseline;
    const n_txt = try tree.newLeafWithContext(s_txt, specCtx(&mctx, 8));

    let cols_f: [4]TrackSizingFunction = [
        TrackSizingFunction.length(60.0),
        TrackSizingFunction.length(60.0),
        TrackSizingFunction.length(60.0),
        TrackSizingFunction.length(60.0),
    ];
    let gsf = Style.default();
    gsf.display = .Grid;
    gsf.grid_template_columns = &cols_f;
    gsf.grid_template_rows = &rows_e;
    let chf: [4]u32 = [n_rep, n_ov, n_cnt, n_txt];
    const gf = try tree.newWithChildren(gsf, &chf);
    try tree.computeLayoutWithBaselines(
        gf,
        Size<AvailableSpace>{ width: AvailableSpace.definite(240.0), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );
    // Replaced, overflow:hidden, contain:layout all synthesize baseline = height (80);
    // text item (fb_y=20, h=40) gets shim = 80 - 20 = 60 -> y = 60, total row height = 60 + 40 = 100!
    const gfl = try tree.layout(gf);
    const txtl = try tree.layout(n_txt);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), gfl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), txtl.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 5: Column-baseline pre-pass uses definite row track span height (WPT
// grid-self-baseline-changes-grid-area-size-007 / 010 + multi-row span with gap)
// ----------------------------------------------------------------------------
struct WrapMeasureCtx {
    seen_first_avail_h: [8]f32 = [-1.0; 8];
    seen_any_definite: [8]bool = [false; 8];
}

fn verticalWrapMeasureWithBaselines(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_w;
    * = node_id;
    let tag: usize = 0;
    if (mc := context) {
        tag = mc.tag as usize;
        if (mc.user_data != 0 && tag < 8) {
            const ctx: *WrapMeasureCtx = unsafe { @ptrFromInt(mc.user_data) };
            if (!ctx.seen_any_definite[tag]) {
                if (ah := avail_h.intoOption()) {
                    ctx.seen_first_avail_h[tag] = ah;
                    ctx.seen_any_definite[tag] = true;
                }
            }
        }
    }
    let max_inline_h: f32 = 10000.0;
    if (kh := known_h) {
        max_inline_h = kh;
    } else if (ah := avail_h.intoOption()) {
        max_inline_h = ah;
    } else if (avail_h.kind == .MinContent) {
        max_inline_h = 0.0;
    }

    if (tag == 0) {
        // Simulates vertical-lr 10px Ahem text "XX XXXX XX" (words: 20, 40, 20; space: 10):
        // - Under max_inline_h = 50px: wraps to 3 lines ("XX" | "XXXX" | "XX") -> w=30, h=40, fb_x=5, lb_x=25.
        // - Under max_inline_h >= 100px: fits on 1 line -> w=10, h=100, fb_x=5, lb_x=5.
        let lines: f32 = 1.0;
        let max_line_h: f32 = 20.0;
        let cur_h: f32 = 20.0;
        // word 2: "XXXX" (40px) + 10px space
        if (cur_h + 10.0 + 40.0 <= max_inline_h) {
            cur_h += 50.0;
        } else {
            lines += 1.0;
            cur_h = 40.0;
        }
        if (cur_h > max_line_h) {
            max_line_h = cur_h;
        }
        // word 3: "XX" (20px) + 10px space
        if (cur_h + 10.0 + 20.0 <= max_inline_h) {
            cur_h += 30.0;
        } else {
            lines += 1.0;
            cur_h = 20.0;
        }
        if (cur_h > max_line_h) {
            max_line_h = cur_h;
        }
        const content_w = lines * 10.0;
        return LeafMeasureOutput{
            size: Size<f32>{
                width: known_w orelse content_w,
                height: known_h orelse max_line_h,
            },
            first_baseline_x: 5.0,
            last_baseline_x: content_w - 5.0,
        };
    }
    if (tag == 1) {
        // Simulates vertical-lr 20px Ahem text "X" -> w=20, h=20, central baseline fb_x=10
        return LeafMeasureOutput{
            size: Size<f32>{
                width: known_w orelse 20.0,
                height: known_h orelse 20.0,
            },
            first_baseline_x: 10.0,
            last_baseline_x: 10.0,
        };
    }
    // tag == 2: Simulates vertical-lr 10px Ahem text "XX X" (40px <= 50px -> 1 line, w=10, fb_x=5)
    const lines2: f32 = if (40.0 <= max_inline_h) 1.0 else 2.0;
    const w2 = lines2 * 10.0;
    const h2: f32 = if (40.0 <= max_inline_h) 40.0 else 20.0;
    return LeafMeasureOutput{
        size: Size<f32>{
            width: known_w orelse w2,
            height: known_h orelse h2,
        },
        first_baseline_x: 5.0,
        last_baseline_x: w2 - 5.0,
    };
}

fn testColumnBaselineUsesDefiniteRowTrackHeight(): !void {
    // 5a. WPT grid-self-baseline-changes-grid-area-size-007:
    // width: 100px; height: 100px; grid-auto-rows: 50px; justify-items: baseline; justify-content: start;
    // Item 1 (r1, c1): vertical-lr "XX XXXX XX" -> must receive avail_height == 50.0 (NOT container 100.0!),
    //   wrapping into 3 lines (w=30, fb_x=5).
    // Item 2 (r2, c1): vertical-lr 20px "X" -> w=20, fb_x=10.
    // Col 1 baseline group: max_fb_x=10 -> Item 1 shim = 5 -> Col 1 width = 30 + 5 = 35!
    // Item 3 (r1, c2): vertical-lr "XX X" -> w=10 placed at x = 35!
    {
        let wctx = WrapMeasureCtx{};
        let tree = TaffyTree.init();
        defer tree.deinit();

        let s1 = Style.default();
        s1.writing_mode = .VerticalLr;
        s1.justify_self = .Baseline;
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n1 = try tree.newLeafWithContext(s1, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 0));

        let s2 = Style.default();
        s2.writing_mode = .VerticalLr;
        s2.justify_self = .Baseline;
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n2 = try tree.newLeafWithContext(s2, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 1));

        let s3 = Style.default();
        s3.writing_mode = .VerticalLr;
        s3.justify_self = .Baseline;
        s3.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        s3.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        const n3 = try tree.newLeafWithContext(s3, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 2));

        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(100.0) };
        gs.grid_auto_rows = TrackSizingFunction.length(50.0);
        gs.justify_content = .Start;
        let ch: [3]u32 = [n1, n2, n3];
        const grid = try tree.newWithChildren(gs, &ch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(100.0) },
            verticalWrapMeasureWithBaselines,
            null
        );

        const l1 = try tree.layout(n1);
        const l2 = try tree.layout(n2);
        const l3 = try tree.layout(n3);
        try std.testing.expect(wctx.seen_any_definite[0]);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), wctx.seen_first_avail_h[0], 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 5.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), l2.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 35.0), l3.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), l3.size.width, 0.01);
    }

    // 5b. Auto-sized grid (WPT 010: height: auto; grid-auto-rows: 50px;) under both MaxContent and MinContent width
    {
        let wctx = WrapMeasureCtx{};
        let tree = TaffyTree.init();
        defer tree.deinit();

        let s1 = Style.default();
        s1.writing_mode = .VerticalLr;
        s1.justify_self = .Baseline;
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n1 = try tree.newLeafWithContext(s1, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 0));

        let s2 = Style.default();
        s2.writing_mode = .VerticalLr;
        s2.justify_self = .Baseline;
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n2 = try tree.newLeafWithContext(s2, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 1));

        let s3 = Style.default();
        s3.writing_mode = .VerticalLr;
        s3.justify_self = .Baseline;
        s3.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        s3.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        const n3 = try tree.newLeafWithContext(s3, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 2));

        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_auto_rows = TrackSizingFunction.length(50.0);
        gs.justify_content = .Start;
        let ch: [3]u32 = [n1, n2, n3];
        const grid = try tree.newWithChildren(gs, &ch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.minContent(), height: AvailableSpace.maxContent() },
            verticalWrapMeasureWithBaselines,
            null
        );

        const gl = try tree.layout(grid);
        const l1 = try tree.layout(n1);
        const l3 = try tree.layout(n3);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), wctx.seen_first_avail_h[0], 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 45.0), gl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 5.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 35.0), l3.location.x, 0.01);
    }

    // 5c. Multi-row definite span with row-gap (20px + 10px gap + 20px = 50px inside 120px tall grid)
    {
        let wctx = WrapMeasureCtx{};
        let tree = TaffyTree.init();
        defer tree.deinit();

        let s1 = Style.default();
        s1.writing_mode = .VerticalLr;
        s1.justify_self = .Baseline;
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n1 = try tree.newLeafWithContext(s1, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 0));

        let s2 = Style.default();
        s2.writing_mode = .VerticalLr;
        s2.justify_self = .Baseline;
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.auto() };
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.auto() };
        const n2 = try tree.newLeafWithContext(s2, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 1));

        let s3 = Style.default();
        s3.writing_mode = .VerticalLr;
        s3.justify_self = .Baseline;
        s3.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        s3.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        const n3 = try tree.newLeafWithContext(s3, MeasureContext.withTag(unsafe { @intFromPtr(&wctx) }, 2));

        let rows3: [3]TrackSizingFunction = [
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(30.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(120.0) };
        gs.grid_template_rows = &rows3;
        gs.gap = Size<LengthPercentage>{ width: LengthPercentage.zero(), height: LengthPercentage.length(10.0) };
        gs.justify_content = .Start;
        let ch: [3]u32 = [n1, n2, n3];
        const grid = try tree.newWithChildren(gs, &ch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(120.0) },
            verticalWrapMeasureWithBaselines,
            null
        );

        const l1 = try tree.layout(n1);
        const l3 = try tree.layout(n3);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), wctx.seen_first_avail_h[0], 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 5.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 35.0), l3.location.x, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 6: Flex container 4-baseline propagation (first/last Y & first/last X)
// into outer CSS Grid (row/column, wrap/wrap-reverse, vertical-lr/rl, contain)
// ----------------------------------------------------------------------------
fn testFlexContainerBaselinesInGrid(): !void {
    let mctx = TestMeasureCtx{};
    // 6a. Row Flex (FirstBaseline) + Column Flex (LastBaseline) inside CSS Grid
    {
        // Row flex children: A (h=20, fb_y=14), B (h=30, fb_y=24) -> aligned at 24 + pad_top(10) = 34, h=60
        mctx.specs[0] = LeafSpec{ w: 40.0, h: 20.0, fb_y: 14.0, lb_y: 14.0 };
        mctx.specs[1] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 24.0, lb_y: 24.0 };
        // Row 1 peer: h=40, fb_y=12, lb_y=32
        mctx.specs[2] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 12.0, lb_y: 32.0 };
        // Column flex children: C (h=20, fb_y=15, lb_y=15), D (h=30, fb_y=10, lb_y=20)
        // With pad_top=5, pad_bottom=15 -> total h=70, first_bl_y=20, last_bl_y=5+20+20=45 (descent=25)
        mctx.specs[3] = LeafSpec{ w: 40.0, h: 20.0, fb_y: 15.0, lb_y: 15.0 };
        mctx.specs[4] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 10.0, lb_y: 20.0 };
        // Row 2 peer: h=40, fb_y=10, lb_y=35 (descent=5)
        mctx.specs[5] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 10.0, lb_y: 35.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        let bl_leaf = Style.default();
        bl_leaf.align_self = .Baseline;
        const fa = try tree.newLeafWithContext(bl_leaf, specCtx(&mctx, 0));
        const fb = try tree.newLeafWithContext(bl_leaf, specCtx(&mctx, 1));
        let row_flex_s = Style.default();
        row_flex_s.display = .Flex;
        row_flex_s.flex_direction = .Row;
        row_flex_s.align_self = .Baseline;
        row_flex_s.padding = Rect<LengthPercentage>{
            left: LengthPercentage.zero(),
            right: LengthPercentage.zero(),
            top: LengthPercentage.length(10.0),
            bottom: LengthPercentage.length(20.0),
        };
        let rf_ch: [2]u32 = [fa, fb];
        const row_flex = try tree.newWithChildren(row_flex_s, &rf_ch);

        let r1_peer_s = Style.default();
        r1_peer_s.align_self = .Baseline;
        const r1_peer = try tree.newLeafWithContext(r1_peer_s, specCtx(&mctx, 2));

        const fc = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 3));
        const fd = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 4));
        let col_flex_s = Style.default();
        col_flex_s.display = .Flex;
        col_flex_s.flex_direction = .Column;
        col_flex_s.align_self = .LastBaseline;
        col_flex_s.padding = Rect<LengthPercentage>{
            left: LengthPercentage.zero(),
            right: LengthPercentage.zero(),
            top: LengthPercentage.length(5.0),
            bottom: LengthPercentage.length(15.0),
        };
        let cf_ch: [2]u32 = [fc, fd];
        const col_flex = try tree.newWithChildren(col_flex_s, &cf_ch);

        let r2_peer_s = Style.default();
        r2_peer_s.align_self = .LastBaseline;
        const r2_peer = try tree.newLeafWithContext(r2_peer_s, specCtx(&mctx, 5));

        let cols: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(100.0)];
        let rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let gch: [4]u32 = [row_flex, r1_peer, col_flex, r2_peer];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );

        const gl = try tree.layout(grid);
        const rfl = try tree.layout(row_flex);
        const r1pl = try tree.layout(r1_peer);
        const cfl = try tree.layout(col_flex);
        const r2pl = try tree.layout(r2_peer);

        // Row 1: row_flex first_bl=34 (h=60), r1_peer first_bl=12 (h=40) -> r1_peer shim=22 -> row1 h=62
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), rfl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 22.0), r1pl.location.y, 0.01);
        // Row 2 starts at y=62: col_flex last_bl=45 (h=70, desc=25), r2_peer last_bl=35 (h=40, desc=5)
        // -> r2_peer shim=20 -> row2 h=70, col_flex y=62, r2_peer y=62 + (70 - 20 - 40) = 72
        try std.testing.expectApproxEqAbs(@as(f32, 132.0), gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 62.0), cfl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 72.0), r2pl.location.y, 0.01);
    }

    // 6b. Multi-line flex-wrap: wrap & wrap-reverse propagate true first/last visual line baselines
    {
        // Line A: w=50, h=20, fb_y=12, lb_y=12; Line B: w=50, h=30, fb_y=10, lb_y=22
        mctx.specs[6] = LeafSpec{ w: 50.0, h: 20.0, fb_y: 12.0, lb_y: 12.0 };
        mctx.specs[7] = LeafSpec{ w: 50.0, h: 30.0, fb_y: 10.0, lb_y: 22.0 };
        // Peer: h=30, fb_y=20, lb_y=10 (descent=20)
        mctx.specs[8] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 20.0, lb_y: 10.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        const w1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 6));
        const w2 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 7));
        let wf_s = Style.default();
        wf_s.display = .Flex;
        wf_s.flex_direction = .Row;
        wf_s.flex_wrap = .Wrap;
        wf_s.size.width = Dimension.length(60.0);
        wf_s.align_self = .LastBaseline;
        let wf_ch: [2]u32 = [w1, w2];
        const wf = try tree.newWithChildren(wf_s, &wf_ch);

        let peer_lb_s = Style.default();
        peer_lb_s.align_self = .LastBaseline;
        const peer_lb = try tree.newLeafWithContext(peer_lb_s, specCtx(&mctx, 8));

        // Wrap-reverse container (Line B on top y=0..30 fb_y=10, Line A on bottom y=30..50 lb_y=42)
        const wr1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 6));
        const wr2 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 7));
        let wrf_s = Style.default();
        wrf_s.display = .Flex;
        wrf_s.flex_direction = .Row;
        wrf_s.flex_wrap = .WrapReverse;
        wrf_s.size.width = Dimension.length(60.0);
        wrf_s.align_self = .Baseline;
        let wrf_ch: [2]u32 = [wr1, wr2];
        const wrf = try tree.newWithChildren(wrf_s, &wrf_ch);

        let peer_fb_s = Style.default();
        peer_fb_s.align_self = .Baseline;
        const peer_fb = try tree.newLeafWithContext(peer_fb_s, specCtx(&mctx, 8));

        let cols: [2]TrackSizingFunction = [TrackSizingFunction.length(80.0), TrackSizingFunction.length(80.0)];
        let rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let gch: [4]u32 = [wf, peer_lb, wrf, peer_fb];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(160.0), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );

        const wfl = try tree.layout(wf);
        const plbl = try tree.layout(peer_lb);
        const wrfl = try tree.layout(wrf);
        const pfbl = try tree.layout(peer_fb);

        // Row 1 (LastBaseline): wf h=50 last_bl=20+22=42 (desc=8), peer h=30 last_bl=10 (desc=20)
        // -> wf shim=12 -> row1 h=62; wf y=0 (last_bl=42), peer y=62-30=32 (last_bl=42)
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), wfl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 32.0), plbl.location.y, 0.01);
        // Row 2 (FirstBaseline, starts at y=62): wrf (wrap-reverse) first_bl=10 (Line B on top!),
        // peer first_bl=20 -> wrf shim=10 -> wrf y=62+10=72, peer y=62
        try std.testing.expectApproxEqAbs(@as(f32, 72.0), wrfl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 62.0), pfbl.location.y, 0.01);
    }

    // 6c. Vertical-lr & vertical-rl Flex wrappers (CapSurf IFC flex pattern) propagate first/last_baseline_x
    {
        // vertical-lr leaf 1: w=24, h=24, fb_x=12, lb_x=12 inside flex with border_left=4, pad_left=30, pad_right=6
        // -> flex w=64, fb_x=4+30+12=46
        mctx.specs[9] = LeafSpec{ w: 24.0, h: 24.0, fb_x: 12.0, lb_x: 12.0 };
        // vertical-lr leaf 2: w=48, h=48, fb_x=24, lb_x=24 inside flex with pad_left=6
        // -> flex w=54, fb_x=6+24=30
        mctx.specs[10] = LeafSpec{ w: 48.0, h: 48.0, fb_x: 24.0, lb_x: 24.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        let vl_leaf_s = Style.default();
        vl_leaf_s.writing_mode = .VerticalLr;
        const vl1 = try tree.newLeafWithContext(vl_leaf_s, specCtx(&mctx, 9));
        const vl2 = try tree.newLeafWithContext(vl_leaf_s, specCtx(&mctx, 10));

        let flex_vl1_s = Style.default();
        flex_vl1_s.display = .Flex;
        flex_vl1_s.flex_direction = .Column;
        flex_vl1_s.writing_mode = .VerticalLr;
        flex_vl1_s.justify_self = .Baseline;
        flex_vl1_s.align_self = .Start;
        flex_vl1_s.border.left = LengthPercentage.length(4.0);
        flex_vl1_s.padding.left = LengthPercentage.length(30.0);
        flex_vl1_s.padding.right = LengthPercentage.length(6.0);
        let fv1_ch: [1]u32 = [vl1];
        const flex_vl1 = try tree.newWithChildren(flex_vl1_s, &fv1_ch);

        let flex_vl2_s = Style.default();
        flex_vl2_s.display = .Flex;
        flex_vl2_s.flex_direction = .Column;
        flex_vl2_s.writing_mode = .VerticalLr;
        flex_vl2_s.justify_self = .Baseline;
        flex_vl2_s.align_self = .Start;
        flex_vl2_s.padding.left = LengthPercentage.length(6.0);
        let fv2_ch: [1]u32 = [vl2];
        const flex_vl2 = try tree.newWithChildren(flex_vl2_s, &fv2_ch);

        let cols1: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let rows2: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols1;
        gs.grid_template_rows = &rows2;
        let gch: [2]u32 = [flex_vl1, flex_vl2];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );

        const gl = try tree.layout(grid);
        const l1 = try tree.layout(flex_vl1);
        const l2 = try tree.layout(flex_vl2);
        // max_fb_x = max(46, 30) = 46 -> l2 shim = 16 -> col width = max(64, 54+16) = 70
        try std.testing.expectApproxEqAbs(@as(f32, 70.0), gl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), l2.location.x, 0.01);

        // Multi-line vertical-rl column-wrap flex:
        // Left line (line 0, x=0..20): w=20, h=25, fb_x=10 -> bl=10
        // Right line (line 1, x=20..40): w=20, h=25, fb_x=10 -> bl=30
        // In vertical-rl: first_baseline_x = 30 (from right = 10), last_baseline_x = 10 (from left = 10).
        mctx.specs[11] = LeafSpec{ w: 20.0, h: 25.0, fb_x: 10.0, lb_x: 10.0 };
        mctx.specs[12] = LeafSpec{ w: 30.0, h: 25.0, fb_x: 5.0, lb_x: 5.0 };

        let vrl_leaf_s = Style.default();
        vrl_leaf_s.writing_mode = .VerticalRl;
        const vr1 = try tree.newLeafWithContext(vrl_leaf_s, specCtx(&mctx, 11));
        const vr2 = try tree.newLeafWithContext(vrl_leaf_s, specCtx(&mctx, 11));
        let vrl_flex_s = Style.default();
        vrl_flex_s.display = .Flex;
        vrl_flex_s.flex_direction = .Column;
        vrl_flex_s.flex_wrap = .Wrap;
        vrl_flex_s.writing_mode = .VerticalRl;
        vrl_flex_s.size.height = Dimension.length(30.0);
        vrl_flex_s.justify_self = .Baseline;
        vrl_flex_s.align_self = .Start;
        let vrl_fch: [2]u32 = [vr1, vr2];
        const vrl_flex = try tree.newWithChildren(vrl_flex_s, &vrl_fch);

        let vrl_peer_s = Style.default();
        vrl_peer_s.writing_mode = .VerticalRl;
        vrl_peer_s.justify_self = .Baseline;
        vrl_peer_s.align_self = .Start;
        const vrl_peer = try tree.newLeafWithContext(vrl_peer_s, specCtx(&mctx, 12));

        let gch2: [2]u32 = [vrl_flex, vrl_peer];
        const grid_vrl = try tree.newWithChildren(gs, &gch2);
        try tree.computeLayoutWithBaselines(
            grid_vrl,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const gvrl_l = try tree.layout(grid_vrl);
        const vrl_fl = try tree.layout(vrl_flex);
        const vrl_pl = try tree.layout(vrl_peer);
        // vrl_flex: w=40, first_bl_x=30 -> from right = 10
        // vrl_peer: w=30, first_bl_x=5  -> from right = 25
        // max_from_right = 25 -> vrl_flex shim = 15 -> col width = max(40+15, 30) = 55!
        // vrl_flex x = 55 - 15 - 40 = 0 (bl = 30); vrl_peer x = 55 - 0 - 30 = 25 (bl = 25+5 = 30)!
        try std.testing.expectApproxEqAbs(@as(f32, 55.0), gvrl_l.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), vrl_fl.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 25.0), vrl_pl.location.x, 0.01);
    }

    // 6d. contain: layout on Flex container suppresses all 4 baselines (grid synthesizes border-box edge)
    {
        mctx.specs[13] = LeafSpec{ w: 40.0, h: 60.0, fb_x: 20.0, lb_x: 20.0, fb_y: 10.0, lb_y: 10.0 };
        mctx.specs[14] = LeafSpec{ w: 40.0, h: 30.0, fb_x: 15.0, lb_x: 15.0, fb_y: 20.0, lb_y: 20.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        const inner = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 13));
        let cflex_s = Style.default();
        cflex_s.display = .Flex;
        cflex_s.contain = Contain.layout();
        cflex_s.align_self = .Baseline;
        let cf_ch: [1]u32 = [inner];
        const cflex = try tree.newWithChildren(cflex_s, &cf_ch);

        let peer_s = Style.default();
        peer_s.align_self = .Baseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 14));

        let cols2: [2]TrackSizingFunction = [TrackSizingFunction.length(60.0), TrackSizingFunction.length(60.0)];
        let rows1: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols2;
        gs.grid_template_rows = &rows1;
        let gch: [2]u32 = [cflex, peer];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // contain:layout flex (h=60) synthesizes baseline=60 (NOT inner fb_y=10);
        // peer (fb_y=20, h=30) gets shim = 60 - 20 = 40 -> y = 40, row h = 70!
        const gl = try tree.layout(grid);
        const pl = try tree.layout(peer);
        try std.testing.expectApproxEqAbs(@as(f32, 70.0), gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), pl.location.y, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 7: Container Baseline Exclusion for Auto Margins (WPT grid-baseline-001)
//          & Vertical-RL Column Baseline Justify Parity (WPT grid-baseline-justify-001 .self)
// ----------------------------------------------------------------------------
fn testContainerBaselineAutoMarginExclusion(): !void {
    let mctx = TestMeasureCtx{};

    // 7a. WPT grid-baseline-001: inner grid has row height=40;
    //     child 0: regular item (h=16, fb_y=12) at y=0 -> baseline = 12
    //     child 1: align-self: baseline + margin-top: auto (h=16, fb_y=12) -> pushed to y=24, baseline=36
    //     Because child 1 has margin-top: auto, it MUST NOT participate as an explicit baseline item,
    //     so inner grid's container first_baseline_y = 12 (child 0), NOT 36 (child 1)!
    //     Verified by nesting inner grid inside an outer baseline-aligned grid alongside a peer (fb_y=20):
    //     inner grid shim = 20 - 12 = 8 (if bug existed: inner grid bl=36 -> peer shimmed by 16 instead!).
    {
        mctx.specs[0] = LeafSpec{ w: 40.0, h: 16.0, fb_y: 12.0, lb_y: 12.0 };
        mctx.specs[1] = LeafSpec{ w: 40.0, h: 16.0, fb_y: 12.0, lb_y: 12.0 };
        mctx.specs[2] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 20.0, lb_y: 20.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        let c0_s = Style.default();
        c0_s.align_self = .Start;
        const c0 = try tree.newLeafWithContext(c0_s, specCtx(&mctx, 0));

        let c1_s = Style.default();
        c1_s.align_self = .Baseline;
        c1_s.margin.top = LengthPercentageAuto.auto();
        const c1 = try tree.newLeafWithContext(c1_s, specCtx(&mctx, 1));

        let ig_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let ig_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(40.0)];
        let ig_s = Style.default();
        ig_s.display = .Grid;
        ig_s.grid_template_columns = &ig_cols;
        ig_s.grid_template_rows = &ig_rows;
        ig_s.align_self = .Baseline;
        let ig_ch: [2]u32 = [c0, c1];
        const inner_grid = try tree.newWithChildren(ig_s, &ig_ch);

        let peer_s = Style.default();
        peer_s.align_self = .Baseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 2));

        let og_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let og_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let og_s = Style.default();
        og_s.display = .Grid;
        og_s.grid_template_columns = &og_cols;
        og_s.grid_template_rows = &og_rows;
        let og_ch: [2]u32 = [inner_grid, peer];
        const outer_grid = try tree.newWithChildren(og_s, &og_ch);

        try tree.computeLayoutWithBaselines(
            outer_grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const igl = try tree.layout(inner_grid);
        const pl = try tree.layout(peer);
        const c1l = try tree.layout(c1);
        // c1 is pushed to bottom of 40px row by margin-top: auto (y=24)
        try std.testing.expectApproxEqAbs(@as(f32, 24.0), c1l.location.y, 0.01);
        // inner_grid baseline is 12 (from c0, ignoring auto-margin c1) -> shifted down by 20-12 = 8; peer stays at y=0!
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), igl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), pl.location.y, 0.01);
    }

    // 7b. LastBaseline exclusion with margin-bottom: auto:
    //     child 0: align-self: last-baseline, margin-bottom: 0 (h=16, lb_y=12) -> at bottom y=24, bl=36 (descent=4)
    //     child 1: align-self: last-baseline, margin-bottom: auto (h=16, lb_y=12) -> pushed to top y=0, bl=12 (descent=28)
    //     Because child 1 has margin-bottom: auto, it MUST NOT override inner grid's last_baseline_y (36, descent=4)!
    {
        mctx.specs[3] = LeafSpec{ w: 40.0, h: 16.0, fb_y: 12.0, lb_y: 12.0 };
        mctx.specs[4] = LeafSpec{ w: 40.0, h: 16.0, fb_y: 12.0, lb_y: 12.0 };
        mctx.specs[5] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 10.0, lb_y: 10.0 }; // descent = 20

        let tree = TaffyTree.init();
        defer tree.deinit();

        let c0_s = Style.default();
        c0_s.align_self = .LastBaseline;
        const c0 = try tree.newLeafWithContext(c0_s, specCtx(&mctx, 3));

        let c1_s = Style.default();
        c1_s.align_self = .LastBaseline;
        c1_s.margin.bottom = LengthPercentageAuto.auto();
        const c1 = try tree.newLeafWithContext(c1_s, specCtx(&mctx, 4));

        let ig_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let ig_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(40.0)];
        let ig_s = Style.default();
        ig_s.display = .Grid;
        ig_s.grid_template_columns = &ig_cols;
        ig_s.grid_template_rows = &ig_rows;
        ig_s.align_self = .LastBaseline;
        let ig_ch: [2]u32 = [c0, c1];
        const inner_grid = try tree.newWithChildren(ig_s, &ig_ch);

        let peer_s = Style.default();
        peer_s.align_self = .LastBaseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 5));

        let og_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let og_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let og_s = Style.default();
        og_s.display = .Grid;
        og_s.grid_template_columns = &og_cols;
        og_s.grid_template_rows = &og_rows;
        let og_ch: [2]u32 = [inner_grid, peer];
        const outer_grid = try tree.newWithChildren(og_s, &og_ch);

        try tree.computeLayoutWithBaselines(
            outer_grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // inner_grid (h=40, lb_y=36, descent=4) vs peer (h=30, lb_y=10, descent=20):
        // max_descent = 20 -> inner_grid shim = 16 -> outer row h = max(40+16, 30) = 56!
        // inner_grid y = 56 - 16 - 40 = 0 (lb = 36); peer y = 56 - 0 - 30 = 26 (lb = 26+10 = 36)!
        const ogl = try tree.layout(outer_grid);
        const igl = try tree.layout(inner_grid);
        const pl = try tree.layout(peer);
        try std.testing.expectApproxEqAbs(@as(f32, 56.0), ogl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), igl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 26.0), pl.location.y, 0.01);
    }

    // 7c. WPT grid-baseline-justify-001 (.self): vertical-rl items in horizontal-tb auto-width grid
    //     Item 1: w=80, fb_x=54 (from_right=26) -> shim=16 -> right=16, x=0
    //     Item 2: w=60, fb_x=18 (from_right=42) -> shim=0  -> right=0,  x=36
    //     Item 3: w=30, fb_x=12 (from_right=18) -> shim=24 -> right=24, x=42
    //     Total column width = 96px!
    {
        mctx.specs[6] = LeafSpec{ w: 80.0, h: 20.0, fb_x: 54.0, lb_x: 54.0 };
        mctx.specs[7] = LeafSpec{ w: 60.0, h: 40.0, fb_x: 18.0, lb_x: 18.0 };
        mctx.specs[8] = LeafSpec{ w: 30.0, h: 10.0, fb_x: 12.0, lb_x: 12.0 };
        mctx.specs[9] = LeafSpec{ w: 20.0, h: 10.0 };

        let tree = TaffyTree.init();
        defer tree.deinit();

        let s1 = Style.default();
        s1.writing_mode = .VerticalRl;
        s1.justify_self = .Baseline;
        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 6));

        let s2 = Style.default();
        s2.writing_mode = .VerticalRl;
        s2.justify_self = .Baseline;
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 7));

        let s3 = Style.default();
        s3.writing_mode = .VerticalRl;
        s3.justify_self = .Baseline;
        const n3 = try tree.newLeafWithContext(s3, specCtx(&mctx, 8));

        let s4 = Style.default();
        s4.writing_mode = .VerticalRl;
        s4.justify_self = .Stretch;
        const n4 = try tree.newLeafWithContext(s4, specCtx(&mctx, 9));

        let cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let rows: [4]TrackSizingFunction = [
            TrackSizingFunction.maxContent(),
            TrackSizingFunction.maxContent(),
            TrackSizingFunction.maxContent(),
            TrackSizingFunction.maxContent(),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let gch: [4]u32 = [n1, n2, n3, n4];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const gl = try tree.layout(grid);
        const l1 = try tree.layout(n1);
        const l2 = try tree.layout(n2);
        const l3 = try tree.layout(n3);
        const l4 = try tree.layout(n4);
        try std.testing.expectApproxEqAbs(@as(f32, 96.0), gl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), l2.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 42.0), l3.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 96.0), l4.size.width, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 8: ComputeSize Container Baseline Estimation with Stretched Grid Items
//          (WPT css/css-grid/subgrid/repeat-auto-fill-{001,002,003}.html)
// ----------------------------------------------------------------------------
fn testComputeSizeBaselineStretchedItem(): !void {
    let mctx = TestMeasureCtx{};
    // Sibling whitespace text leaf: font 10px/1 monospace -> h=10, first_baseline_y=8.0
    mctx.specs[0] = LeafSpec{ w: 10.0, h: 10.0, fb_y: 8.0, lb_y: 8.0 };

    // 8a. repeat-auto-fill-001-ref.html chain:
    //     Row Flex (align-items: baseline) containing:
    //       - text leaf (h=10, fb_y=8.0)
    //       - .grid (border-top: 1px) -> .subgrid (grid-template-columns: subgrid, grid-auto-rows: 8px, height: auto)
    //           -> empty <div> (height: auto, align-self: stretch)
    //     Under ComputeSize, empty <div> stretches to area_h=8.0 -> .subgrid est_fb_y=8.0 -> .grid est_fb_y=9.0.
    //     In the row Flex, max_bl = max(8.0, 9.0) = 9.0 -> .grid sits at y=0.0 (NOT pushed down 7px!), text at y=1.0!
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        const text_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 0));

        // Empty <div> with height: auto and default stretch alignment
        const empty_div = try tree.newLeaf(Style.default());

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(2) };
        sg_s.grid_auto_rows = TrackSizingFunction.length(8.0);
        let sg_ch: [1]u32 = [empty_div];
        const subgrid = try tree.newWithChildren(sg_s, &sg_ch);

        let g_cols: [2]TrackSizingFunction = [
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
        ];
        let g_s = Style.default();
        g_s.display = .Grid;
        g_s.grid_template_columns = &g_cols;
        g_s.border.top = LengthPercentage.length(1.0);
        let g_ch: [1]u32 = [subgrid];
        const grid = try tree.newWithChildren(g_s, &g_ch);

        let flex_s = Style.default();
        flex_s.display = .Flex;
        flex_s.flex_direction = .Row;
        flex_s.align_items = .Baseline;
        let f_ch: [2]u32 = [text_leaf, grid];
        const row_flex = try tree.newWithChildren(flex_s, &f_ch);

        try tree.computeLayoutWithBaselines(
            row_flex,
            Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );

        const tl = try tree.layout(text_leaf);
        const gl = try tree.layout(grid);
        const sgl = try tree.layout(subgrid);
        const dl = try tree.layout(empty_div);

        try std.testing.expectApproxEqAbs(@as(f32, 8.0), dl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), sgl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 9.0), gl.size.height, 0.01);
        // .grid est_fb_y == 9.0 >= text fb_y == 8.0 -> .grid y == 0.0 (not pushed down 7px), text y == 1.0!
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), gl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 1.0), tl.location.y, 0.01);
    }

    // 8b. Stretch clamping with max-height (5px) vs non-stretched align-self: start (0px)
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        const text_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 0));

        // Clamped stretched child: max-height=5px inside 8px row -> est_fb_y = 1 + 5 = 6.0 -> pushed down by 8 - 6 = 2px
        let clamped_s = Style.default();
        clamped_s.max_size.height = Dimension.length(5.0);
        const clamped_div = try tree.newLeaf(clamped_s);

        let sg1_s = Style.default();
        sg1_s.display = .Grid;
        sg1_s.grid_subgrid_columns = true;
        sg1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(2) };
        sg1_s.grid_auto_rows = TrackSizingFunction.length(8.0);
        let sg1_ch: [1]u32 = [clamped_div];
        const sg1 = try tree.newWithChildren(sg1_s, &sg1_ch);

        // Non-stretched child: align-self: start -> height=0 inside 8px row -> est_fb_y = 1 + 0 = 1.0 -> pushed down by 7px
        let unstretched_s = Style.default();
        unstretched_s.align_self = .Start;
        const unstretched_div = try tree.newLeaf(unstretched_s);

        let sg2_ch: [1]u32 = [unstretched_div];
        const sg2 = try tree.newWithChildren(sg1_s, &sg2_ch);

        let g_cols: [2]TrackSizingFunction = [
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
        ];
        let g_s = Style.default();
        g_s.display = .Grid;
        g_s.grid_template_columns = &g_cols;
        g_s.border.top = LengthPercentage.length(1.0);
        let g1_ch: [1]u32 = [sg1];
        const grid1 = try tree.newWithChildren(g_s, &g1_ch);
        let g2_ch: [1]u32 = [sg2];
        const grid2 = try tree.newWithChildren(g_s, &g2_ch);

        let flex_s = Style.default();
        flex_s.display = .Flex;
        flex_s.flex_direction = .Row;
        flex_s.align_items = .Baseline;
        let f_ch: [3]u32 = [text_leaf, grid1, grid2];
        const row_flex = try tree.newWithChildren(flex_s, &f_ch);

        try tree.computeLayoutWithBaselines(
            row_flex,
            Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );

        const tl = try tree.layout(text_leaf);
        const g1l = try tree.layout(grid1);
        const g2l = try tree.layout(grid2);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), tl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 2.0), g1l.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 7.0), g2l.location.y, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 9: Block Container Baseline Propagation Skips Empty Blocks
//          (CSS Box Alignment §9.3 / WPT subgrid-baseline-001-ref.html)
// ----------------------------------------------------------------------------
fn testBlockSkipsEmptyChildForRealBaseline(): !void {
    let mctx = TestMeasureCtx{};
    // 9a. Leading empty block <z> (h=10, no baseline) + <x> (h=128, fb_y=102.4, lb_y=102.4)
    //     inside Block container with padding-top: 20 -> real first_baseline_y = 20 + 10 + 102.4 = 132.4!
    //     Verified against baseline-aligned peer (h=16, fb_y=12.8) in outer Grid:
    //     peer shifts down by 132.4 - 12.8 = 119.6 (NOT 30 - 12.8 = 17.2 from empty <z>!).
    mctx.specs[0] = LeafSpec{ w: 60.0, h: 128.0, fb_y: 102.4, lb_y: 102.4 };
    mctx.specs[1] = LeafSpec{ w: 40.0, h: 16.0, fb_y: 12.8, lb_y: 12.8 };
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        let empty_z_s = Style.default();
        empty_z_s.display = .Block;
        empty_z_s.size = Size<Dimension>{ width: Dimension.length(60.0), height: Dimension.length(10.0) };
        const empty_z = try tree.newLeaf(empty_z_s);

        const real_x = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 0));

        let blk_s = Style.default();
        blk_s.display = .Block;
        blk_s.padding.top = LengthPercentage.length(20.0);
        blk_s.align_self = .Baseline;
        let blk_ch: [2]u32 = [empty_z, real_x];
        const blk = try tree.newWithChildren(blk_s, &blk_ch);

        let peer_s = Style.default();
        peer_s.align_self = .Baseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 1));

        let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let gch: [2]u32 = [peer, blk];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const pl = try tree.layout(peer);
        const bl = try tree.layout(blk);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), bl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 119.6), pl.location.y, 0.05);
    }

    // 9b. Trailing empty block <z> (h=30) after real-baseline child <x> (h=20, fb_y=12, lb_y=12):
    //     Block total h=50, real last_baseline_y = 12 (descent = 38), NOT overwritten by trailing empty <z> (50, descent = 0)!
    mctx.specs[2] = LeafSpec{ w: 40.0, h: 20.0, fb_y: 12.0, lb_y: 12.0 };
    mctx.specs[3] = LeafSpec{ w: 40.0, h: 30.0, fb_y: 20.0, lb_y: 20.0 }; // descent = 10
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        const real_x = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2));
        let empty_z_s = Style.default();
        empty_z_s.display = .Block;
        empty_z_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(30.0) };
        const empty_z = try tree.newLeaf(empty_z_s);

        let blk_s = Style.default();
        blk_s.display = .Block;
        blk_s.align_self = .LastBaseline;
        let blk_ch: [2]u32 = [real_x, empty_z];
        const blk = try tree.newWithChildren(blk_s, &blk_ch);

        let peer_s = Style.default();
        peer_s.align_self = .LastBaseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 3));

        let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let gch: [2]u32 = [blk, peer];
        const grid = try tree.newWithChildren(gs, &gch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // blk descent = 50 - 12 = 38, peer descent = 30 - 20 = 10 -> peer shim = 28 -> row h = max(50, 30+28) = 58!
        // blk y = 58 - 0 - 50 = 8 (lb at 8+12=20); peer y = 58 - 28 - 30 = 0 (lb at 20)!
        const gl = try tree.layout(grid);
        const bl = try tree.layout(blk);
        const pl = try tree.layout(peer);
        try std.testing.expectApproxEqAbs(@as(f32, 58.0), gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), bl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), pl.location.y, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 10: WPT grid-baseline-001.html Case 1 & 2 — ComputeSize baseline estimation
//           must prefer the single `align-self: baseline` item in row 0 over an earlier
//           `align-self: end` item (even when `first_count == 1` cleared `first_has`)!
// ----------------------------------------------------------------------------
fn testComputeSizePrefersSingleBaselineItemInRow0(): !void {
    let mctx = TestMeasureCtx{};
    // item 0 ("below"): align-self: end, h=20, fb_y=15 inside a 50px row -> y=30, baseline=45
    // item 1 (single baseline item): align-self: baseline, h=20, fb_y=12 -> y=0, baseline=12
    // peer in outer baseline-aligned Row Flex: h=40, fb_y=25 -> if grid returns 12, grid shifts to y=13;
    // if grid wrongly picked item 0 (baseline=45), peer would shift down by 20px and grid would sit at y=0!
    mctx.specs[0] = LeafSpec{ w: 40.0, h: 20.0, fb_y: 15.0, lb_y: 15.0 };
    mctx.specs[1] = LeafSpec{ w: 40.0, h: 20.0, fb_y: 12.0, lb_y: 12.0 };
    mctx.specs[2] = LeafSpec{ w: 40.0, h: 40.0, fb_y: 25.0, lb_y: 25.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let s0 = Style.default();
    s0.align_self = .End;
    const item0 = try tree.newLeafWithContext(s0, specCtx(&mctx, 0));

    let s1 = Style.default();
    s1.align_self = .Baseline;
    const item1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 1));

    let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
    let rows: [1]TrackSizingFunction = [TrackSizingFunction.length(50.0)];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    let gch: [2]u32 = [item0, item1];
    const inner_grid = try tree.newWithChildren(gs, &gch);

    const peer = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2));

    let flex_s = Style.default();
    flex_s.display = .Flex;
    flex_s.align_items = .Baseline;
    let fch: [2]u32 = [peer, inner_grid];
    const row_flex = try tree.newWithChildren(flex_s, &fch);

    try tree.computeLayoutWithBaselines(
        row_flex,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );

    const pl = try tree.layout(peer);
    const gl = try tree.layout(inner_grid);
    // Peer baseline = 25, inner_grid baseline = 12 (from item1, NOT 45 from item0) ->
    // peer sits at y=0, inner_grid shifts down by 25 - 12 = 13!
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), pl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 13.0), gl.location.y, 0.01);
}

// Regression test for CSS Grid §10.6 cyclic baseline exclusion in ComputeSize & PerformLayout:
// An orthogonal item with percentage height (`height: 20%`, `writing-mode: vertical-rl`) in an
// intrinsic `auto` row does NOT participate in baseline alignment and MUST NOT be preferred over
// an earlier non-baseline item in row 0 when selecting the grid container's baseline.
fn testCyclicPercentBaselineExcludedFromContainerBaseline(): !void {
    let mctx = TestMeasureCtx{};
    // 0: item0 (col 0, align-self: start, height 40, baseline 30)
    mctx.specs[0] = LeafSpec{ w: 30.0, h: 40.0, fb_y: 30.0, lb_y: 30.0 };
    // 1: item1 (col 1, align-self: baseline, vertical-rl + height: 20% -> cyclic, excluded!)
    mctx.specs[1] = LeafSpec{ w: 20.0, h: 20.0, fb_y: null, lb_y: null };
    // 2: peer in outer baseline-aligned flex row (height 40, baseline 30)
    mctx.specs[2] = LeafSpec{ w: 20.0, h: 40.0, fb_y: 30.0, lb_y: 30.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let s0 = Style.default();
    s0.align_self = .Start;
    const item0 = try tree.newLeafWithContext(s0, specCtx(&mctx, 0));

    let s1 = Style.default();
    s1.align_self = .Baseline;
    s1.writing_mode = .VerticalRl;
    s1.size.height = Dimension.percent(0.2);
    const item1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 1));

    let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
    let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let gs = Style.default();
    gs.display = .Grid;
    gs.size.height = Dimension.length(100.0);
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    let gch: [2]u32 = [item0, item1];
    const inner_grid = try tree.newWithChildren(gs, &gch);

    const peer = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2));

    let flex_s = Style.default();
    flex_s.display = .Flex;
    flex_s.align_items = .Baseline;
    let fch: [2]u32 = [peer, inner_grid];
    const row_flex = try tree.newWithChildren(flex_s, &fch);

    try tree.computeLayoutWithBaselines(
        row_flex,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.maxContent() },
        testMeasureWithBaselines,
        null
    );

    const pl = try tree.layout(peer);
    const gl = try tree.layout(inner_grid);
    // item1 is cyclic and excluded -> inner_grid uses item0's baseline (30), matching peer (30) -> y=0!
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), pl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), gl.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 12: Native content-baseline (align-content: baseline / last baseline)
// & mixed self-baseline / content-baseline sharing groups (WPT
// grid-item-content-baseline-001..004 & grid-item-mixed-baseline-001..004)
// ----------------------------------------------------------------------------
fn testContentBaselineAndMixedBaseline(): !void {
    try std.testing.expectEqual(AlignContent.Baseline, try parseAlignContent("baseline"));
    try std.testing.expectEqual(AlignContent.Baseline, try parseAlignContent("first baseline"));
    try std.testing.expectEqual(AlignContent.LastBaseline, try parseAlignContent("last baseline"));

    let mctx = TestMeasureCtx{};
    // Horizontal Ahem specs: 20px (fb=16, lb=16), 30px 2-line (fb=24, lb=54), 10px (fb=8, lb=8), 15px 2-line (fb=12, lb=27)
    mctx.specs[0] = LeafSpec{ w: 20.0, h: 20.0, fb_y: 16.0, lb_y: 16.0 };
    mctx.specs[1] = LeafSpec{ w: 30.0, h: 60.0, fb_y: 24.0, lb_y: 54.0 };
    mctx.specs[2] = LeafSpec{ w: 10.0, h: 10.0, fb_y: 8.0, lb_y: 8.0 };
    mctx.specs[3] = LeafSpec{ w: 15.0, h: 30.0, fb_y: 12.0, lb_y: 27.0 };
    // Vertical-LR sideways specs
    mctx.specs[4] = LeafSpec{ w: 20.0, h: 20.0, fb_x: 4.0, lb_x: 4.0 };
    mctx.specs[5] = LeafSpec{ w: 60.0, h: 30.0, fb_x: 6.0, lb_x: 36.0 };
    mctx.specs[6] = LeafSpec{ w: 10.0, h: 10.0, fb_x: 2.0, lb_x: 2.0 };
    mctx.specs[7] = LeafSpec{ w: 30.0, h: 15.0, fb_x: 3.0, lb_x: 18.0 };
    // Vertical-RL sideways specs
    mctx.specs[8] = LeafSpec{ w: 20.0, h: 20.0, fb_x: 4.0, lb_x: 4.0 };
    mctx.specs[9] = LeafSpec{ w: 60.0, h: 30.0, fb_x: 36.0, lb_x: 6.0 };
    mctx.specs[10] = LeafSpec{ w: 10.0, h: 10.0, fb_x: 2.0, lb_x: 2.0 };
    mctx.specs[11] = LeafSpec{ w: 30.0, h: 15.0, fb_x: 18.0, lb_x: 3.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    const b1 = Rect<LengthPercentage>{
        left: LengthPercentage.length(1.0),
        right: LengthPercentage.length(1.0),
        top: LengthPercentage.length(1.0),
        bottom: LengthPercentage.length(1.0),
    };

    // 12a. Horizontal content-baseline (first & last baseline + stretch)
    {
        let s1 = Style.default();
        s1.border = b1;
        s1.align_content = .Baseline;
        s1.align_self = .Start;
        let s2 = Style.default();
        s2.border = b1;
        s2.align_content = .Baseline;
        s2.align_self = .Start;
        let s3 = Style.default();
        s3.border = b1;
        s3.align_content = .Baseline;
        s3.align_self = .Stretch;
        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 0));
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 1));
        const n3 = try tree.newLeafWithContext(s3, specCtx(&mctx, 2));
        let cols: [3]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [3]u32 = [n1, n2, n3];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const l1 = try tree.layout(n1);
        const l2 = try tree.layout(n2);
        const l3 = try tree.layout(n3);
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), l1.padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), l3.padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 62.0), l3.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 44.0), l3.contentBoxHeight(), 0.01);

        // Idempotency: second layout pass must not double-apply padding shim
        try tree.markDirty(g);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), (try tree.layout(n1)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), (try tree.layout(n3)).padding.top, 0.01);
    }

    // 12b. Vertical-LR & Vertical-RL last baseline (WPT content-baseline-003 Row 2)
    {
        let s1 = Style.default();
        s1.writing_mode = .VerticalLr;
        s1.border = b1;
        s1.align_content = .LastBaseline;
        s1.justify_self = .End;
        s1.align_self = .End;
        s1.padding.left = LengthPercentage.length(15.0);
        s1.margin.left = LengthPercentageAuto.length(5.0);
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };

        let s2 = Style.default();
        s2.writing_mode = .VerticalLr;
        s2.border = b1;
        s2.align_content = .LastBaseline;
        s2.justify_self = .End;
        s2.align_self = .End;
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };

        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 4));
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 5));
        let cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.writing_mode = .VerticalLr;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [2]u32 = [n1, n2];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // .pbs on left does not affect right-side last-baseline alignment: pad.right = 8px on A, 0px on M<br>N
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), (try tree.layout(n1)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(n2)).padding.right, 0.01);
    }

    // 12c. Opposite writing-mode content-baseline: grid vl + vr fb pbs & grid vr + vl lb pbe
    {
        let s1 = Style.default();
        s1.writing_mode = .VerticalRl;
        s1.border = b1;
        s1.align_content = .Baseline;
        s1.justify_self = .End;
        s1.align_self = .End;
        s1.padding.right = LengthPercentage.length(15.0);
        s1.margin.right = LengthPercentageAuto.length(5.0);
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };

        let s2 = Style.default();
        s2.writing_mode = .VerticalRl;
        s2.border = b1;
        s2.align_content = .Baseline;
        s2.justify_self = .End;
        s2.align_self = .End;
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };

        let s3 = Style.default();
        s3.writing_mode = .VerticalRl;
        s3.border = b1;
        s3.align_content = .Baseline;
        s3.justify_self = .Stretch;
        s3.align_self = .Stretch;
        s3.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s3.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };

        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 8));
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 9));
        const n3 = try tree.newLeafWithContext(s3, specCtx(&mctx, 10));
        let cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let rows: [3]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.writing_mode = .VerticalLr;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [3]u32 = [n1, n2, n3];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 15.0), (try tree.layout(n1)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 7.0), (try tree.layout(n2)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 23.0), (try tree.layout(n3)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 44.0), (try tree.layout(n3)).contentBoxWidth(), 0.01);
    }

    // 12d. Mixed self-baseline & content-baseline sharing a SINGLE group (both directions + last baseline)
    {
        // Horizontal last baseline: .slb pbe (30px, pad.bottom=7, margin.bottom=3 -> descent=17) + .lb (15px -> descent=4)
        let s1 = Style.default();
        s1.border = b1;
        s1.align_self = .LastBaseline;
        s1.padding.bottom = LengthPercentage.length(7.0);
        s1.margin.bottom = LengthPercentageAuto.length(3.0);
        let s2 = Style.default();
        s2.border = b1;
        s2.align_content = .LastBaseline;
        s2.align_self = .End;
        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 1));
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 3));
        let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [2]u32 = [n1, n2];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 7.0), (try tree.layout(n1)).padding.bottom, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 13.0), (try tree.layout(n2)).padding.bottom, 0.01);
    }
    {
        // Vertical-LR mixed last baseline: .slb (30px, metric=25) + .lb (15px, metric=13) -> .lb pad.right=12
        let s1 = Style.default();
        s1.writing_mode = .VerticalLr;
        s1.border = b1;
        s1.justify_self = .LastBaseline;
        s1.align_self = .End;
        s1.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s1.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        let s2 = Style.default();
        s2.writing_mode = .VerticalLr;
        s2.border = b1;
        s2.align_content = .LastBaseline;
        s2.justify_self = .End;
        s2.align_self = .End;
        s2.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        s2.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        const n1 = try tree.newLeafWithContext(s1, specCtx(&mctx, 5));
        const n2 = try tree.newLeafWithContext(s2, specCtx(&mctx, 7));
        let cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.writing_mode = .VerticalLr;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [2]u32 = [n1, n2];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 12.0), (try tree.layout(n2)).padding.right, 0.01);
    }
    {
        // Reverse direction: content-baseline item drives max ascent (25), self-baseline item (ascent=9) gets y=16 shim!
        let s_cb = Style.default();
        s_cb.border = b1;
        s_cb.align_content = .Baseline;
        s_cb.align_self = .Start;
        let s_sb = Style.default();
        s_sb.border = b1;
        s_sb.align_self = .Baseline;
        const n_cb = try tree.newLeafWithContext(s_cb, specCtx(&mctx, 1));
        const n_sb = try tree.newLeafWithContext(s_sb, specCtx(&mctx, 2));
        let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [2]u32 = [n_cb, n_sb];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(n_cb)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(n_cb)).location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(n_sb)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), (try tree.layout(n_sb)).location.y, 0.01);
    }

    // 12e. Non-leaf Block container item with align-content: baseline shifts inner child location.y by shim
    {
        const inner_small = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2));
        let blk_s = Style.default();
        blk_s.display = .Block;
        blk_s.border = b1;
        blk_s.align_content = .Baseline;
        blk_s.align_self = .Start;
        let bch: [1]u32 = [inner_small];
        const blk_item = try tree.newWithChildren(blk_s, &bch);

        let peer_s = Style.default();
        peer_s.border = b1;
        peer_s.align_self = .Baseline;
        const peer = try tree.newLeafWithContext(peer_s, specCtx(&mctx, 1));

        let cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let ch: [2]u32 = [blk_item, peer];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // peer ascent = 25, blk_item ascent = 9 -> shim = 16 -> blk_item pad.top = 16, inner_small.y = 1 (border) + 16 = 17!
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), (try tree.layout(blk_item)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 17.0), (try tree.layout(inner_small)).location.y, 0.01);
    }

    // 12f. Flex-lowered IFC block container (`display: .Flex` + `is_block_container: true`)
    // participates in Pass 7a-3 content-baseline padding shim without confusing flex_direction
    {
        const inner_a = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2)); // h=16, fb_y=8
        let ifc_s = Style.default();
        ifc_s.display = .Flex;
        ifc_s.flex_direction = .Column;
        ifc_s.is_block_container = true;
        ifc_s.border = b1;
        ifc_s.align_content = .Baseline;
        ifc_s.align_self = .Start;
        let ich: [1]u32 = [inner_a];
        const ifc_item = try tree.newWithChildren(ifc_s, &ich);

        const inner_b = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 1)); // h=40, fb_y=24
        let ifc_peer_s = Style.default();
        ifc_peer_s.display = .Flex;
        ifc_peer_s.flex_direction = .Row;
        ifc_peer_s.is_block_container = true;
        ifc_peer_s.border = b1;
        ifc_peer_s.align_content = .Baseline;
        ifc_peer_s.align_self = .Start;
        let ipch: [1]u32 = [inner_b];
        const ifc_peer = try tree.newWithChildren(ifc_peer_s, &ipch);

        // Plain Flex container (is_block_container = false) must NOT participate in content-baseline
        const inner_plain = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 2));
        let plain_flex_s = Style.default();
        plain_flex_s.display = .Flex;
        plain_flex_s.flex_direction = .Column;
        plain_flex_s.border = b1;
        plain_flex_s.align_content = .Baseline;
        plain_flex_s.align_self = .Start;
        let pfch: [1]u32 = [inner_plain];
        const plain_flex = try tree.newWithChildren(plain_flex_s, &pfch);

        let cols3: [3]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols3;
        gs.grid_template_rows = &rows;
        let ch: [3]u32 = [ifc_item, ifc_peer, plain_flex];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // ifc_peer ascent = 1 + 24 = 25, ifc_item ascent = 1 + 8 = 9 -> shim = 16
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), (try tree.layout(ifc_item)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(ifc_item)).location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 17.0), (try tree.layout(inner_a)).location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(ifc_peer)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(plain_flex)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 1.0), (try tree.layout(inner_plain)).location.y, 0.01);
    }

    // 12g. Mixed self-last-baseline (.slb.pbe) + content-last-baseline (.lb) with IFC-lowered Flex
    // containers in a 100px row (WPT grid-item-mixed-baseline-002/003 Row 2 Col 2, exact 0px)
    {
        mctx.specs[12] = LeafSpec{ w: 30.0, h: 30.0, fb_y: 24.0, lb_y: 24.0 };
        mctx.specs[13] = LeafSpec{ w: 15.0, h: 15.0, fb_y: 12.0, lb_y: 12.0 };
        const a1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 12));
        const b1_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 12));
        let slb_s = Style.default();
        slb_s.display = .Flex;
        slb_s.flex_direction = .Column;
        slb_s.is_block_container = true;
        slb_s.border = b1;
        slb_s.padding.bottom = LengthPercentage.length(7.0);
        slb_s.margin.bottom = LengthPercentageAuto.length(3.0);
        slb_s.align_self = .LastBaseline;
        slb_s.align_content = .End;
        let slb_ch: [2]u32 = [a1, b1_leaf];
        const slb_n = try tree.newWithChildren(slb_s, &slb_ch);

        const m1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 13));
        const n1_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 13));
        let lb_s = Style.default();
        lb_s.display = .Flex;
        lb_s.flex_direction = .Column;
        lb_s.is_block_container = true;
        lb_s.border = b1;
        lb_s.align_content = .LastBaseline;
        lb_s.align_self = .End;
        lb_s.justify_self = .End;
        let lb_ch: [2]u32 = [m1, n1_leaf];
        const lb_n = try tree.newWithChildren(lb_s, &lb_ch);

        let cols2: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let rows100: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols2;
        gs.grid_template_rows = &rows100;
        let ch: [2]u32 = [slb_n, lb_n];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        const l_slb = try tree.layout(slb_n);
        const l_lb = try tree.layout(lb_n);
        try std.testing.expectApproxEqAbs(@as(f32, 28.0), l_slb.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 69.0), l_slb.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 7.0), l_slb.padding.bottom, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 55.0), l_lb.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 45.0), l_lb.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 13.0), l_lb.padding.bottom, 0.01);
    }

    // 12h. Vertical-LR & Vertical-RL IFC-lowered Flex content-baseline with stretch in 100px track
    // (WPT grid-item-content-baseline-001/002 Row 1 vl & vr, exact 0px)
    {
        mctx.specs[14] = LeafSpec{ w: 20.0, h: 20.0, fb_x: 4.0, lb_x: 4.0 };
        mctx.specs[15] = LeafSpec{ w: 30.0, h: 30.0, fb_x: 6.0, lb_x: 6.0 };
        mctx.specs[16] = LeafSpec{ w: 10.0, h: 10.0, fb_x: 2.0, lb_x: 2.0 };

        // Vertical-RL 100px col: RowReverse flex containers
        const va0 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 14));
        const va1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 14));
        let vr1_s = Style.default();
        vr1_s.display = .Flex;
        vr1_s.flex_direction = .RowReverse;
        vr1_s.is_block_container = true;
        vr1_s.writing_mode = .VerticalRl;
        vr1_s.border = b1;
        vr1_s.align_content = .Baseline;
        vr1_s.align_self = .Start;
        vr1_s.justify_self = .Start;
        vr1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        vr1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        let vch1: [2]u32 = [va0, va1];
        const vr1 = try tree.newWithChildren(vr1_s, &vch1);

        const vm0 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 15));
        const vm1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 15));
        let vr2_s = vr1_s;
        vr2_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        let vch2: [2]u32 = [vm0, vm1];
        const vr2 = try tree.newWithChildren(vr2_s, &vch2);

        const vx0 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 16));
        const vx1 = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 16));
        let vr3_s = vr1_s;
        vr3_s.align_self = .Stretch;
        vr3_s.justify_self = .Stretch;
        vr3_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
        let vch3: [2]u32 = [vx0, vx1];
        const vr3 = try tree.newWithChildren(vr3_s, &vch3);

        let cols100: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let rows3: [3]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.writing_mode = .VerticalRl;
        gs.direction = .Rtl;
        gs.grid_template_columns = &cols100;
        gs.grid_template_rows = &rows3;
        let ch: [3]u32 = [vr1, vr2, vr3];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 8.0), (try tree.layout(vr1)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(vr2)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), (try tree.layout(vr3)).padding.right, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), (try tree.layout(vr3)).size.width, 0.01);
        // Stretched vr3 first line X placed at 100 - 1(border) - 16(pad.right) - 10(w) = 73 -> baseline at 75!
        try std.testing.expectApproxEqAbs(@as(f32, 73.0), (try tree.layout(vx0)).location.x, 0.01);
    }

    // 12i. Cyclic percentage size exclusion for content-baseline (WPT grid-baseline-align-cycles-001)
    // A horizontal item with `height: 20%` and `align-content: baseline` in an `auto` row must NOT
    // participate in baseline alignment or receive extra padding shims.
    {
        let s_idx = Style.default();
        s_idx.display = .Flex;
        s_idx.flex_direction = .Column;
        s_idx.is_block_container = true;
        s_idx.border.top = LengthPercentage.length(20.0);
        s_idx.border.bottom = LengthPercentage.length(20.0);
        s_idx.padding.top = LengthPercentage.length(20.0);
        s_idx.padding.bottom = LengthPercentage.length(20.0);
        s_idx.align_content = .Baseline;
        const c_idx_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 0));
        let c_idx_ch: [1]u32 = [c_idx_leaf];
        const n_idx = try tree.newWithChildren(s_idx, &c_idx_ch);

        let s_pct = Style.default();
        s_pct.display = .Flex;
        s_pct.flex_direction = .Column;
        s_pct.is_block_container = true;
        s_pct.border.top = LengthPercentage.length(20.0);
        s_pct.border.bottom = LengthPercentage.length(20.0);
        s_pct.size.height = Dimension.percent(0.2);
        s_pct.align_content = .Baseline;
        const c_pct_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 0));
        let c_pct_ch: [1]u32 = [c_pct_leaf];
        const n_pct = try tree.newWithChildren(s_pct, &c_pct_ch);

        let cols2: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size.height = Dimension.length(100.0);
        gs.grid_template_columns = &cols2;
        let ch: [2]u32 = [n_idx, n_pct];
        const g = try tree.newWithChildren(gs, &ch);
        try tree.computeLayoutWithBaselines(
            g,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        // n_pct is cyclic in auto row -> excluded -> 0px extra top padding (falls back to start)
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(n_pct)).padding.top, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), (try tree.layout(n_idx)).padding.top, 0.01);

        // Symmetric vertical-lr column-axis cyclic % width exclusion for content_col_bl
        let v_idx = Style.default();
        v_idx.display = .Flex;
        v_idx.flex_direction = .Row;
        v_idx.is_block_container = true;
        v_idx.writing_mode = .VerticalLr;
        v_idx.border = b1;
        v_idx.padding.left = LengthPercentage.length(15.0);
        v_idx.align_content = .Baseline;
        v_idx.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        v_idx.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        const vi_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 4));
        let vi_ch: [1]u32 = [vi_leaf];
        const nv_idx = try tree.newWithChildren(v_idx, &vi_ch);

        let v_pct = Style.default();
        v_pct.display = .Flex;
        v_pct.flex_direction = .Row;
        v_pct.is_block_container = true;
        v_pct.writing_mode = .VerticalLr;
        v_pct.border = b1;
        v_pct.size.width = Dimension.percent(0.2);
        v_pct.align_content = .Baseline;
        v_pct.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        v_pct.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        const vp_leaf = try tree.newLeafWithContext(Style.default(), specCtx(&mctx, 4));
        let vp_ch: [1]u32 = [vp_leaf];
        const nv_pct = try tree.newWithChildren(v_pct, &vp_ch);

        let vcols1: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let vrows2: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let vgs = Style.default();
        vgs.display = .Grid;
        vgs.writing_mode = .VerticalLr;
        vgs.size.width = Dimension.length(100.0);
        vgs.grid_template_columns = &vcols1;
        vgs.grid_template_rows = &vrows2;
        let vch: [2]u32 = [nv_idx, nv_pct];
        const vg = try tree.newWithChildren(vgs, &vch);
        try tree.computeLayoutWithBaselines(
            vg,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() },
            testMeasureWithBaselines,
            null
        );
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(nv_pct)).padding.left, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 15.0), (try tree.layout(nv_idx)).padding.left, 0.01);
    }
}

pub fn main(): !void {
    try testFirstAndLastBaselineRowShim();
    try testColumnAxisJustifyBaselineAndShim();
    try testVerticalWritingModesAndSynthesis();
    try testOrthogonalMultiSpanAndSkipRules();
    try testColumnBaselineUsesDefiniteRowTrackHeight();
    try testFlexContainerBaselinesInGrid();
    try testContainerBaselineAutoMarginExclusion();
    try testComputeSizeBaselineStretchedItem();
    try testBlockSkipsEmptyChildForRealBaseline();
    try testComputeSizePrefersSingleBaselineItemInRow0();
    try testCyclicPercentBaselineExcludedFromContainerBaseline();
    try testContentBaselineAndMixedBaseline();
    std.debug.print("testTaffyGridBaseline: ALL 12 SUITES PASSED\n", .{});
}

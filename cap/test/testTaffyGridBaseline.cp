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

pub fn main(): !void {
    try testFirstAndLastBaselineRowShim();
    try testColumnAxisJustifyBaselineAndShim();
    try testVerticalWritingModesAndSynthesis();
    try testOrthogonalMultiSpanAndSkipRules();
    try testColumnBaselineUsesDefiniteRowTrackHeight();
    std.debug.print("testTaffyGridBaseline: ALL 5 SUITES PASSED\n", .{});
}

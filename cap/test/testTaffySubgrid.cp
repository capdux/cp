// Comprehensive unit tests for native CSS Grid Level 2 Subgrid in @cap/taffy:
// 1. Single-axis (columns / rows) & dual-axis subgrid track sharing + reverse auto-track expansion + MBP & custom gap
// 2. Two-level nested subgrid (Outer Grid -> Middle Subgrid -> Inner Subgrid) with accumulated MBP
// 3. Inherited named grid lines + subgrid own named lines + repeat(auto-fill, [a] [b]) + negative lines + span <name>
// 4. Out-of-bounds placement clamping & clamped grid-template-areas (CSS Grid L2 §2.2 / WPT line-names-013)
// 5. Orthogonal writing-mode subgrid axis mapping (horizontal <-> vertical-lr / vertical-rl & 3-level nesting)
// 6. Cross-subgrid baseline alignment with subgrid border/padding/margin injection
const std = @import("std");
import { WallClock } from "cap:time";
import {
    AlignContent,
    AlignItems,
    AlignSelf,
    AvailableSpace,
    Contain,
    Dimension,
    Direction,
    Display,
    GridAutoFlow,
    GridPlacement,
    JustifyContent,
    LeafMeasureOutput,
    LengthPercentage,
    LengthPercentageAuto,
    Line,
    MeasureContext,
    NamedGridLine,
    NodeId,
    Position,
    Rect,
    Size,
    Style,
    TaffyTree,
    TrackSizingFunction,
    WritingMode,
    isSubgridTemplate,
    subgridLineNamesAfterKeyword,
} from "../../packages/taffy/src/index.cp";

struct SgLeafSpec {
    w: f32 = 0.0;
    h: f32 = 0.0;
    fb_y: f32? = null;
    lb_y: f32? = null;
}

struct SgMeasureCtx {
    specs: [16]SgLeafSpec = [SgLeafSpec{}; 16];
}

fn sgMeasureBaselines(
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
        if (mc.user_data != 0 && (mc.tag as usize) < 16) {
            const ctx: *const SgMeasureCtx = unsafe { @ptrFromInt(mc.user_data) };
            const sp = ctx.specs[mc.tag as usize];
            return LeafMeasureOutput{
                size: Size<f32>{
                    width: known_w orelse sp.w,
                    height: known_h orelse sp.h,
                },
                first_baseline_y: sp.fb_y,
                last_baseline_y: sp.lb_y orelse sp.fb_y,
            };
        }
    }
    return LeafMeasureOutput{};
}

// Simulates vertical-lr Ahem "X X X X" (4 glyphs x 25px = 100px inline):
// wraps across columns when definite avail_h < 100px (e.g. avail_h=25 -> 4 lines -> w=100, h=25).
fn sgMeasureVerticalWrap(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_w;
    * = node_id;
    * = context;
    const glyph: f32 = 25.0;
    const count: f32 = 4.0;
    const limit_h: f32 = known_h orelse (avail_h.intoOption() orelse 10000.0);
    const per_line_raw = @floor(limit_h / glyph);
    const per_line: f32 = if (per_line_raw >= 1.0) per_line_raw else 1.0;
    const lines = @ceil(count / per_line);
    const w = known_w orelse (lines * glyph);
    const h = known_h orelse (@min(count, per_line) * glyph);
    return LeafMeasureOutput{ size: Size<f32>{ width: w, height: h } };
}

// Simulates horizontal wrapping text (160px single line -> 2 lines of 20px at avail_w=80px).
fn sgMeasureHorizWrap(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_h;
    * = node_id;
    * = context;
    const total_w: f32 = 160.0;
    const line_h: f32 = 20.0;
    const limit_w: f32 = known_w orelse (avail_w.intoOption() orelse total_w);
    const lines: f32 = if (limit_w <= 0.0) 8.0 else @ceil(total_w / limit_w);
    const w = known_w orelse @min(total_w, limit_w);
    const h = known_h orelse (lines * line_h);
    return LeafMeasureOutput{ size: Size<f32>{ width: w, height: h } };
}

// Simulates long wrappable paragraph (WPT auto-track-sizing-001 & subgrid-item-block-size-001):
// min-content word width = 80px, max-content unwrapped width = 640px, line-height = 20px.
// When measured at definite avail_w W (e.g. 160px), wraps into ceil(640 / max(80, W)) lines!
fn sgMeasureLongTextWrap(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_h;
    * = node_id;
    * = context;
    const min_word_w: f32 = 80.0;
    const max_line_w: f32 = 640.0;
    const line_h: f32 = 20.0;
    if (known_w == null && avail_w.isMinContent()) {
        return LeafMeasureOutput{
            size: Size<f32>{ width: min_word_w, height: known_h orelse (8.0 * line_h) },
        };
    }
    if (known_w == null && avail_w.isMaxContent()) {
        return LeafMeasureOutput{
            size: Size<f32>{ width: max_line_w, height: known_h orelse line_h },
        };
    }
    const eff_w: f32 = @max(min_word_w, known_w orelse (avail_w.intoOption() orelse max_line_w));
    const lines: f32 = @ceil(max_line_w / eff_w);
    return LeafMeasureOutput{
        size: Size<f32>{
            width: known_w orelse @min(max_line_w, eff_w),
            height: known_h orelse (lines * line_h),
        },
    };
}

fn sgCtx(ctx: *const SgMeasureCtx, tag: u32): MeasureContext {
    return MeasureContext.withTag(unsafe { @intFromPtr(ctx) }, tag);
}

fn fixedLeaf(tree: *TaffyTree, w: f32, h: f32): u32! {
    let s = Style.default();
    s.size = Size<Dimension>{ width: Dimension.length(w), height: Dimension.length(h) };
    return try tree.newLeaf(s);
}

// ----------------------------------------------------------------------------
// Suite 1: Single-axis (cols/rows) & dual-axis subgrid + reverse sizing + MBP + gap
// ----------------------------------------------------------------------------
fn testSingleAndDualAxisSubgridWithMbp(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 1a. Column subgrid spanning 3 auto columns with gap=10 and MBP (left=5+3+7=15, right=4+2+6=12)
    // Parent row 0 items: w=40, w=50, w=30
    // Subgrid (row 1, cols 1..4) children: w=60, w=80, w=50
    // Expected parent col widths: col0=max(40, 60+15)=75, col1=max(50, 80)=80, col2=max(30, 50+12)=62
    // Total parent width = 75 + 10 + 80 + 10 + 62 = 237
    const p0 = try fixedLeaf(&tree, 40.0, 20.0);
    const p1 = try fixedLeaf(&tree, 50.0, 20.0);
    const p2 = try fixedLeaf(&tree, 30.0, 20.0);

    const sc0 = try fixedLeaf(&tree, 60.0, 25.0);
    const sc1 = try fixedLeaf(&tree, 80.0, 30.0);
    const sc2 = try fixedLeaf(&tree, 50.0, 20.0);

    let sg_s = Style.default();
    sg_s.display = .Grid;
    sg_s.grid_subgrid_columns = true;
    sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(4) };
    sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    sg_s.margin = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.length(5.0),
        right: LengthPercentageAuto.length(4.0),
        top: LengthPercentageAuto.zero(),
        bottom: LengthPercentageAuto.zero(),
    };
    sg_s.border = Rect<LengthPercentage>{
        left: LengthPercentage.length(3.0),
        right: LengthPercentage.length(2.0),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    sg_s.padding = Rect<LengthPercentage>{
        left: LengthPercentage.length(7.0),
        right: LengthPercentage.length(6.0),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    let sg_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    sg_s.grid_template_rows = &sg_rows;
    let sg_ch: [3]u32 = [sc0, sc1, sc2];
    const subgrid = try tree.newWithChildren(sg_s, &sg_ch);

    let p_cols: [3]TrackSizingFunction = [
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
    ];
    let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
    let p_s = Style.default();
    p_s.display = .Grid;
    p_s.grid_template_columns = &p_cols;
    p_s.grid_template_rows = &p_rows;
    p_s.gap = Size<LengthPercentage>{ width: LengthPercentage.length(10.0), height: LengthPercentage.zero() };
    let p_ch: [4]u32 = [p0, p1, p2, subgrid];
    const root = try tree.newWithChildren(p_s, &p_ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
    );

    const rl = try tree.layout(root);
    const sgl = try tree.layout(subgrid);
    const p1l = try tree.layout(p1);
    const p2l = try tree.layout(p2);
    const sc0l = try tree.layout(sc0);
    const sc1l = try tree.layout(sc1);
    const sc2l = try tree.layout(sc2);

    try std.testing.expectApproxEqAbs(@as(f32, 237.0), rl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), rl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 5.0), sgl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 228.0), sgl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 30.0), sgl.size.height, 0.01);
    // Verify exact pixel alignment between parent col 1/2 and subgrid child 1/2 in root coordinates:
    try std.testing.expectApproxEqAbs(@as(f32, 85.0), p1l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 175.0), p2l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 15.0), sgl.location.x + sc0l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 85.0), sgl.location.x + sc1l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 175.0), sgl.location.x + sc2l.location.x, 0.01);

    // 1b. Row-axis subgrid (`grid_subgrid_rows = true`, standalone columns) expanding parent auto rows
    const r_sib0 = try fixedLeaf(&tree, 50.0, 20.0);
    const r_sib1 = try fixedLeaf(&tree, 50.0, 25.0);
    const r_sc0 = try fixedLeaf(&tree, 40.0, 45.0);
    const r_sc1 = try fixedLeaf(&tree, 40.0, 35.0);

    let rsg_s = Style.default();
    rsg_s.display = .Grid;
    rsg_s.grid_subgrid_rows = true;
    rsg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    rsg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    rsg_s.padding = Rect<LengthPercentage>{
        left: LengthPercentage.zero(),
        right: LengthPercentage.zero(),
        top: LengthPercentage.length(10.0),
        bottom: LengthPercentage.length(6.0),
    };
    let rsg_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(80.0)];
    rsg_s.grid_template_columns = &rsg_cols;
    let rsg_ch: [2]u32 = [r_sc0, r_sc1];
    const r_subgrid = try tree.newWithChildren(rsg_s, &rsg_ch);

    let rp_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(50.0), TrackSizingFunction.length(80.0)];
    let rp_rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
    let rp_s = Style.default();
    rp_s.display = .Grid;
    rp_s.grid_template_columns = &rp_cols;
    rp_s.grid_template_rows = &rp_rows;
    rp_s.gap = Size<LengthPercentage>{ width: LengthPercentage.zero(), height: LengthPercentage.length(8.0) };

    let r_sib0_s = try tree.style(r_sib0);
    r_sib0_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    r_sib0_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    try tree.setStyle(r_sib0, r_sib0_s);

    let r_sib1_s = try tree.style(r_sib1);
    r_sib1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    r_sib1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    try tree.setStyle(r_sib1, r_sib1_s);

    let rp_ch: [3]u32 = [r_sib0, r_sib1, r_subgrid];
    const r_root = try tree.newWithChildren(rp_s, &rp_ch);
    try tree.computeLayout(
        r_root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(130.0), height: AvailableSpace.maxContent() }
    );
    // row0 = max(20, 45+10) = 55, row1 = max(25, 35+6) = 41, gap = 8 -> total = 104
    const rrl = try tree.layout(r_root);
    const rsgl = try tree.layout(r_subgrid);
    const rsc1l = try tree.layout(r_sc1);
    const rsib1l = try tree.layout(r_sib1);
    try std.testing.expectApproxEqAbs(@as(f32, 104.0), rrl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 63.0), rsib1l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 63.0), rsgl.location.y + rsc1l.location.y, 0.01);

    // 1c. Dual-axis subgrid + empty subgrid edge strut + custom subgrid gap override
    let empty_sg_s = Style.default();
    empty_sg_s.display = .Grid;
    empty_sg_s.grid_subgrid_columns = true;
    empty_sg_s.grid_subgrid_rows = true;
    empty_sg_s.padding = Rect<LengthPercentage>{
        left: LengthPercentage.length(12.0),
        right: LengthPercentage.length(8.0),
        top: LengthPercentage.length(14.0),
        bottom: LengthPercentage.length(6.0),
    };
    const empty_sg = try tree.newLeaf(empty_sg_s);
    let e_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let e_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let e_root_s = Style.default();
    e_root_s.display = .Grid;
    e_root_s.grid_template_columns = &e_cols;
    e_root_s.grid_template_rows = &e_rows;
    let e_ch: [1]u32 = [empty_sg];
    const e_root = try tree.newWithChildren(e_root_s, &e_ch);
    try tree.computeLayout(
        e_root,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
    );
    const erl = try tree.layout(e_root);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), erl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), erl.size.height, 0.01);

    // Custom subgrid gap override: parent col_gap=10, subgrid col_gap=20 on fixed 100px+100px tracks
    let g_c0 = try fixedLeaf(&tree, 50.0, 20.0);
    let g_c1 = try fixedLeaf(&tree, 50.0, 20.0);
    let g_c0_s = try tree.style(g_c0);
    g_c0_s.size.width = Dimension.auto();
    try tree.setStyle(g_c0, g_c0_s);
    let g_c1_s = try tree.style(g_c1);
    g_c1_s.size.width = Dimension.auto();
    try tree.setStyle(g_c1, g_c1_s);

    let cg_sg_s = Style.default();
    cg_sg_s.display = .Grid;
    cg_sg_s.grid_subgrid_columns = true;
    cg_sg_s.grid_subgrid_column_gap_inherit = false;
    cg_sg_s.gap.width = LengthPercentage.length(20.0);
    cg_sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    let cg_ch: [2]u32 = [g_c0, g_c1];
    const cg_sg = try tree.newWithChildren(cg_sg_s, &cg_ch);

    let cg_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(100.0)];
    let cg_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(20.0)];
    let cg_root_s = Style.default();
    cg_root_s.display = .Grid;
    cg_root_s.grid_template_columns = &cg_cols;
    cg_root_s.grid_template_rows = &cg_rows;
    cg_root_s.gap.width = LengthPercentage.length(10.0);
    let cg_rch: [1]u32 = [cg_sg];
    const cg_root = try tree.newWithChildren(cg_root_s, &cg_rch);
    try tree.computeLayout(
        cg_root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(210.0), height: AvailableSpace.definite(20.0) }
    );
    const gc0l = try tree.layout(g_c0);
    const gc1l = try tree.layout(g_c1);
    // half_diff = (20 - 10) / 2 = 5 -> track0 = [0..95] (w=95), track1 = [115..210] (w=95), gap = 20!
    try std.testing.expectApproxEqAbs(@as(f32, 95.0), gc0l.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 115.0), gc1l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 95.0), gc1l.size.width, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 2: Nested Two-Level Subgrid (Outer -> Middle -> Inner)
// ----------------------------------------------------------------------------
fn testNestedTwoLevelSubgrid(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Outer: 3 auto columns, col_gap=10
    // Middle subgrid: cols 1..4, padding left/right = 10
    // Inner subgrid: local cols 1..3 inside middle, padding left/right = 5
    // Inner child 0: w=40 (touches middle left 10 + inner left 5 = 15 -> col0 = 55)
    // Inner child 1: w=70 (touches inner right 5 -> col1 = 75)
    // Middle child 2: w=30 at local col 3 (touches middle right 10 -> col2 = 40)
    // Outer width = 55 + 10 + 75 + 10 + 40 = 190
    const ic0 = try fixedLeaf(&tree, 40.0, 20.0);
    const ic1 = try fixedLeaf(&tree, 70.0, 20.0);
    let inner_s = Style.default();
    inner_s.display = .Grid;
    inner_s.grid_subgrid_columns = true;
    inner_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    inner_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    inner_s.padding = Rect<LengthPercentage>{
        left: LengthPercentage.length(5.0),
        right: LengthPercentage.length(5.0),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    let inner_ch: [2]u32 = [ic0, ic1];
    const inner_sg = try tree.newWithChildren(inner_s, &inner_ch);

    const mc2 = try fixedLeaf(&tree, 30.0, 20.0);
    let mc2_s = try tree.style(mc2);
    mc2_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
    mc2_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    try tree.setStyle(mc2, mc2_s);

    let mid_s = Style.default();
    mid_s.display = .Grid;
    mid_s.grid_subgrid_columns = true;
    mid_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(4) };
    mid_s.padding = Rect<LengthPercentage>{
        left: LengthPercentage.length(10.0),
        right: LengthPercentage.length(10.0),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    let mid_ch: [2]u32 = [inner_sg, mc2];
    const mid_sg = try tree.newWithChildren(mid_s, &mid_ch);

    let o_cols: [3]TrackSizingFunction = [
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
    ];
    let o_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let outer_s = Style.default();
    outer_s.display = .Grid;
    outer_s.grid_template_columns = &o_cols;
    outer_s.grid_template_rows = &o_rows;
    outer_s.gap.width = LengthPercentage.length(10.0);
    let o_ch: [1]u32 = [mid_sg];
    const outer = try tree.newWithChildren(outer_s, &o_ch);

    try tree.computeLayout(
        outer,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
    );

    const ol = try tree.layout(outer);
    const ml = try tree.layout(mid_sg);
    const il = try tree.layout(inner_sg);
    const ic0l = try tree.layout(ic0);
    const ic1l = try tree.layout(ic1);
    const mc2l = try tree.layout(mc2);

    try std.testing.expectApproxEqAbs(@as(f32, 190.0), ol.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 190.0), ml.size.width, 0.01);
    // Inner spans cols 0..2 inside middle (middle content starts at x=10; col0=55, gap=10, col1=75 -> end=140 -> inner width=130)
    try std.testing.expectApproxEqAbs(@as(f32, 130.0), il.size.width, 0.01);
    // Absolute X in outer: ic0 at 10+5=15, ic1 at 55+10=65, mc2 at 55+10+75+10=150!
    try std.testing.expectApproxEqAbs(@as(f32, 15.0), ml.location.x + il.location.x + ic0l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 65.0), ml.location.x + il.location.x + ic1l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 150.0), ml.location.x + mc2l.location.x, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 3: Inherited Named Lines + Subgrid Own Lines + repeat(auto-fill, [a] [b])
// ----------------------------------------------------------------------------
fn testInheritedNamedLinesAndAutoFillRepeat(): !void {
    // Parser helpers
    try std.testing.expect(isSubgridTemplate("subgrid"));
    try std.testing.expect(isSubgridTemplate("  SUBGRID [a] repeat(auto-fill, [b]) "));
    try std.testing.expect(!isSubgridTemplate("100px 200px"));
    try std.testing.expect(std.mem.eql(u8, "[a] repeat(auto-fill, [b])", subgridLineNamesAfterKeyword("subgrid [a] repeat(auto-fill, [b])")));

    let tree = TaffyTree.init();
    defer tree.deinit();

    // Parent: 5 columns of 50px each (total 250px)
    // Parent named lines: [p-start] at 1, [mid] at 3, [p-end] at 6
    // Subgrid spans cols 2..6 (span=4, parent lines 2..6 -> local lines 1..5):
    //   Inherited: [mid] -> local line 2, [p-end] -> local line 5
    //   Subgrid raw: "[s0] repeat(auto-fill, [a] [b])"
    //   Expanded (total_lines=5): 1=[s0], 2=[a, mid], 3=[b], 4=[a], 5=[b, p-end]
    let c1_s = Style.default();
    c1_s.size.height = Dimension.length(20.0);
    c1_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("mid", 1),
        end: GridPlacement.namedLine("b", 2),
    };
    c1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    const c1 = try tree.newLeaf(c1_s);

    let c2_s = Style.default();
    c2_s.size.height = Dimension.length(20.0);
    c2_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("a", 2),
        end: GridPlacement.namedLine("p-end", 1),
    };
    c2_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    const c2 = try tree.newLeaf(c2_s);

    let c3_s = Style.default();
    c3_s.size.height = Dimension.length(20.0);
    c3_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("s0", 1),
        end: GridPlacement.namedSpan("a", 2),
    };
    c3_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
    const c3 = try tree.newLeaf(c3_s);

    let c4_s = Style.default();
    c4_s.size.height = Dimension.length(20.0);
    c4_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.line(-2),
        end: GridPlacement.line(-1),
    };
    c4_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(4), end: GridPlacement.line(5) };
    const c4 = try tree.newLeaf(c4_s);

    let sg_s = Style.default();
    sg_s.display = .Grid;
    sg_s.grid_subgrid_columns = true;
    sg_s.grid_subgrid_column_line_names_raw = "[s0] repeat(auto-fill, [a] [b])";
    sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(6) };
    let sg_ch: [4]u32 = [c1, c2, c3, c4];
    const sg = try tree.newWithChildren(sg_s, &sg_ch);

    let p_cols: [5]TrackSizingFunction = [
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
        TrackSizingFunction.length(50.0),
    ];
    let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let p_names: [3]NamedGridLine = [
        NamedGridLine{ name: "p-start", line: 1 },
        NamedGridLine{ name: "mid", line: 3 },
        NamedGridLine{ name: "p-end", line: 6 },
    ];
    let p_s = Style.default();
    p_s.display = .Grid;
    p_s.grid_template_columns = &p_cols;
    p_s.grid_template_rows = &p_rows;
    p_s.grid_template_column_names = &p_names;
    let p_ch: [1]u32 = [sg];
    const root = try tree.newWithChildren(p_s, &p_ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(250.0), height: AvailableSpace.maxContent() }
    );

    const c1l = try tree.layout(c1);
    const c2l = try tree.layout(c2);
    const c3l = try tree.layout(c3);
    const c4l = try tree.layout(c4);

    // c1: mid(line 2) .. b 2nd(line 5) -> cols [1..4) -> x=50, w=150
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), c1l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 150.0), c1l.size.width, 0.01);
    // c2: a 2nd(line 4) .. p-end(line 5) -> cols [3..4) -> x=150, w=50
    try std.testing.expectApproxEqAbs(@as(f32, 150.0), c2l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), c2l.size.width, 0.01);
    // c3: s0(line 1) .. span 2 a(line 4) -> cols [0..3) -> x=0, w=150
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), c3l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 150.0), c3l.size.width, 0.01);
    // c4: -2 .. -1 (lines 4..5) -> cols [3..4) -> x=150, w=50
    try std.testing.expectApproxEqAbs(@as(f32, 150.0), c4l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), c4l.size.width, 0.01);

    // Also test structured `grid_subgrid_column_repeat_names` + `grid_subgrid_column_repeat_period`
    let rep_pats: [2]NamedGridLine = [
        NamedGridLine{ name: "x", line: 1 },
        NamedGridLine{ name: "y", line: 2 },
    ];
    let sc_st_s = Style.default();
    sc_st_s.size.height = Dimension.length(10.0);
    sc_st_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("y", 1),
        end: GridPlacement.namedLine("y", 2),
    };
    const sc_st = try tree.newLeaf(sc_st_s);
    let sg2_s = Style.default();
    sg2_s.display = .Grid;
    sg2_s.grid_subgrid_columns = true;
    sg2_s.grid_subgrid_column_repeat_names = &rep_pats;
    sg2_s.grid_subgrid_column_repeat_period = 2;
    sg2_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(5) };
    let sg2_ch: [1]u32 = [sc_st];
    const sg2 = try tree.newWithChildren(sg2_s, &sg2_ch);
    let p2_ch: [1]u32 = [sg2];
    const root2 = try tree.newWithChildren(p_s, &p2_ch);
    try tree.computeLayout(
        root2,
        Size<AvailableSpace>{ width: AvailableSpace.definite(250.0), height: AvailableSpace.maxContent() }
    );
    // span=4 (5 lines): lines 1=x, 2=y, 3=x, 4=y -> y 1st(line 2) .. y 2nd(line 4) -> cols [1..3) -> x=50, w=100
    const sc_stl = try tree.layout(sc_st);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), sc_stl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), sc_stl.size.width, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 4: Out-of-bounds clamping & clamped grid-template-areas (CSS Grid L2 §2.2)
// ----------------------------------------------------------------------------
fn testSubgridClampingAndAreas(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 4a. Out-of-bounds explicit line & oversized span clamped to explicit 2x2 subgrid (no implicit tracks)
    let oob_s = Style.default();
    oob_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(5), end: GridPlacement.line(8) };
    oob_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(10), end: GridPlacement.line(12) };
    const oob = try tree.newLeaf(oob_s);

    let bigsp_s = Style.default();
    bigsp_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(5) };
    bigsp_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    const bigsp = try tree.newLeaf(bigsp_s);

    let sg_s = Style.default();
    sg_s.display = .Grid;
    sg_s.grid_subgrid_columns = true;
    sg_s.grid_subgrid_rows = true;
    sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    let sg_ch: [2]u32 = [oob, bigsp];
    const sg = try tree.newWithChildren(sg_s, &sg_ch);

    let cols: [2]TrackSizingFunction = [TrackSizingFunction.length(50.0), TrackSizingFunction.length(60.0)];
    let rows: [2]TrackSizingFunction = [TrackSizingFunction.length(40.0), TrackSizingFunction.length(50.0)];
    let p_s = Style.default();
    p_s.display = .Grid;
    p_s.grid_template_columns = &cols;
    p_s.grid_template_rows = &rows;
    let p_ch: [1]u32 = [sg];
    const root = try tree.newWithChildren(p_s, &p_ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(110.0), height: AvailableSpace.definite(90.0) }
    );
    const sgl = try tree.layout(sg);
    const oobl = try tree.layout(oob);
    const bigspl = try tree.layout(bigsp);

    try std.testing.expectApproxEqAbs(@as(f32, 110.0), sgl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 90.0), sgl.size.height, 0.01);
    // oob clamped to last col [1..2) (x=50, w=60) and last row [1..2) (y=40, h=50)
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), oobl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), oobl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), oobl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), oobl.size.height, 0.01);
    // bigsp span 5 clamped to span 2 -> w=110
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), bigspl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 110.0), bigspl.size.width, 0.01);

    // 4b. WPT line-names-013: subgrid's own oversized grid-template-areas clamped to subgrid span (1 row)
    let item_s = Style.default();
    item_s.grid_area = "item";
    const item = try tree.newLeaf(item_s);

    let areas: [2]string = ["item item", "item item"];
    let sg_a_s = Style.default();
    sg_a_s.display = .Grid;
    sg_a_s.grid_subgrid_rows = true;
    sg_a_s.grid_template_areas = &areas;
    let sg_a_ch: [1]u32 = [item];
    const sg_a = try tree.newWithChildren(sg_a_s, &sg_a_ch);

    let p_cols_a: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    let p_rows_a: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.length(100.0)];
    let p_a_s = Style.default();
    p_a_s.display = .Grid;
    p_a_s.grid_template_columns = &p_cols_a;
    p_a_s.grid_template_rows = &p_rows_a;
    let p_a_ch: [1]u32 = [sg_a];
    const root_a = try tree.newWithChildren(p_a_s, &p_a_ch);

    try tree.computeLayout(
        root_a,
        Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(200.0) }
    );
    const iteml = try tree.layout(item);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), iteml.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), iteml.size.height, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 5: Orthogonal Writing-Mode Subgrid Axis Mapping
// ----------------------------------------------------------------------------
fn testOrthogonalWritingModeSubgrid(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 5a. Horizontal parent (`rows: [auto, auto, auto]`, `cols: [120px]`) +
    //     VerticalLR subgrid (`grid_subgrid_logical_axes = true`, `grid_subgrid_columns = true`)
    //     => Subgrid's logical CSS columns map to physical Y (sharing parent's 3 auto rows)!
    let v0_s = Style.default();
    v0_s.size = Size<Dimension>{ width: Dimension.length(60.0), height: Dimension.length(45.0) };
    v0_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    const v0 = try tree.newLeaf(v0_s);

    let v1_s = Style.default();
    v1_s.size = Size<Dimension>{ width: Dimension.length(60.0), height: Dimension.length(75.0) };
    v1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    const v1 = try tree.newLeaf(v1_s);

    let v2_s = Style.default();
    v2_s.size = Size<Dimension>{ width: Dimension.length(60.0), height: Dimension.length(30.0) };
    v2_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
    const v2 = try tree.newLeaf(v2_s);

    let vsg_s = Style.default();
    vsg_s.display = .Grid;
    vsg_s.writing_mode = .VerticalLr;
    vsg_s.grid_subgrid_logical_axes = true;
    vsg_s.grid_subgrid_columns = true;
    vsg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(4) };
    let vsg_ch: [3]u32 = [v0, v1, v2];
    const vsg = try tree.newWithChildren(vsg_s, &vsg_ch);

    let h_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(120.0)];
    let h_rows: [3]TrackSizingFunction = [
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
        TrackSizingFunction.auto(),
    ];
    let hp_s = Style.default();
    hp_s.display = .Grid;
    hp_s.writing_mode = .HorizontalTb;
    hp_s.grid_template_columns = &h_cols;
    hp_s.grid_template_rows = &h_rows;
    let hp_ch: [1]u32 = [vsg];
    const hroot = try tree.newWithChildren(hp_s, &hp_ch);

    try tree.computeLayout(
        hroot,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() }
    );
    const hrl = try tree.layout(hroot);
    const v0l = try tree.layout(v0);
    const v1l = try tree.layout(v1);
    const v2l = try tree.layout(v2);

    try std.testing.expectApproxEqAbs(@as(f32, 150.0), hrl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), v0l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 45.0), v1l.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 120.0), v2l.location.y, 0.01);

    // 5b. Horizontal LTR parent (`cols: [auto, auto]`) + VerticalRL subgrid (`grid_subgrid_logical_axes = true`, `grid_subgrid_rows = true`)
    //     => Logical rows of VerticalRL map to physical X right-to-left!
    //     Logical row 1 (w=80) -> rightmost parent col 1; Logical row 2 (w=40) -> leftmost parent col 0!
    let vr0_s = Style.default();
    vr0_s.size = Size<Dimension>{ width: Dimension.length(80.0), height: Dimension.length(30.0) };
    vr0_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
    const vr0 = try tree.newLeaf(vr0_s);

    let vr1_s = Style.default();
    vr1_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(30.0) };
    vr1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
    const vr1 = try tree.newLeaf(vr1_s);

    let vrl_sg_s = Style.default();
    vrl_sg_s.display = .Grid;
    vrl_sg_s.writing_mode = .VerticalRl;
    vrl_sg_s.grid_subgrid_logical_axes = true;
    vrl_sg_s.grid_subgrid_rows = true;
    vrl_sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
    let vrl_ch: [2]u32 = [vr0, vr1];
    const vrl_sg = try tree.newWithChildren(vrl_sg_s, &vrl_ch);

    let p2_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
    let p2_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(40.0)];
    let p2_s = Style.default();
    p2_s.display = .Grid;
    p2_s.grid_template_columns = &p2_cols;
    p2_s.grid_template_rows = &p2_rows;
    let p2_ch: [1]u32 = [vrl_sg];
    const p2_root = try tree.newWithChildren(p2_s, &p2_ch);

    try tree.computeLayout(
        p2_root,
        Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.definite(40.0) }
    );
    const p2rl = try tree.layout(p2_root);
    const vr0l = try tree.layout(vr0);
    const vr1l = try tree.layout(vr1);
    // col0=40 (vr1 at x=0), col1=80 (vr0 at x=40), total width=120!
    try std.testing.expectApproxEqAbs(@as(f32, 120.0), p2rl.size.width, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), vr0l.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), vr1l.location.x, 0.01);

    // 5c. 3-level orthogonal nesting (WPT orthogonal-writing-mode-001 test 3 pattern):
    //     Outer HorizontalTb (auto rows) -> Middle VerticalLr (logical cols = subgrid) -> Inner HorizontalTb (rows = subgrid)
    let deep_leaf_s = Style.default();
    deep_leaf_s.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(100.0) };
    deep_leaf_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.span(2) };
    const deep_leaf = try tree.newLeaf(deep_leaf_s);

    let inner_hl_s = Style.default();
    inner_hl_s.display = .Grid;
    inner_hl_s.writing_mode = .HorizontalTb;
    inner_hl_s.grid_subgrid_rows = true;
    // Note: child of transposed VerticalLr middle grid uses logical grid_column to span middle's physical Y rows!
    inner_hl_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(3) };
    let inner_hl_ch: [1]u32 = [deep_leaf];
    const inner_hl = try tree.newWithChildren(inner_hl_s, &inner_hl_ch);

    let mid_vlr_s = Style.default();
    mid_vlr_s.display = .Grid;
    mid_vlr_s.writing_mode = .VerticalLr;
    mid_vlr_s.grid_subgrid_logical_axes = true;
    mid_vlr_s.grid_subgrid_columns = true;
    mid_vlr_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(3) };
    let mid_vlr_ch: [1]u32 = [inner_hl];
    const mid_vlr = try tree.newWithChildren(mid_vlr_s, &mid_vlr_ch);

    let o3_ch: [1]u32 = [mid_vlr];
    const o3_root = try tree.newWithChildren(hp_s, &o3_ch);
    try tree.computeLayout(
        o3_root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() }
    );
    const o3rl = try tree.layout(o3_root);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), o3rl.size.height, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 6: Cross-Subgrid Baseline Alignment with Subgrid MBP
// ----------------------------------------------------------------------------
fn testSubgridCrossBoundaryBaseline(): !void {
    let mctx = SgMeasureCtx{};
    // Direct child A (col 0): h=40, first_bl_y=35 -> ascent = 35
    mctx.specs[0] = SgLeafSpec{ w: 50.0, h: 40.0, fb_y: 35.0 };
    // Subgrid child B (col 1 inside subgrid with padding.top=15): h=30, first_bl_y=10
    // In parent: ascent = 15 + 10 = 25 -> shim = 35 - 25 = 10 -> total row h = 15 + 10 + 30 = 55!
    mctx.specs[1] = SgLeafSpec{ w: 50.0, h: 30.0, fb_y: 10.0 };

    let tree = TaffyTree.init();
    defer tree.deinit();

    let sa = Style.default();
    sa.align_self = .Baseline;
    const na = try tree.newLeafWithContext(sa, sgCtx(&mctx, 0));

    let sb = Style.default();
    sb.align_self = .Baseline;
    const nb = try tree.newLeafWithContext(sb, sgCtx(&mctx, 1));

    let sg_s = Style.default();
    sg_s.display = .Grid;
    sg_s.grid_subgrid_rows = true;
    sg_s.padding.top = LengthPercentage.length(15.0);
    let sg_ch: [1]u32 = [nb];
    const sg = try tree.newWithChildren(sg_s, &sg_ch);

    let cols: [2]TrackSizingFunction = [TrackSizingFunction.length(60.0), TrackSizingFunction.length(60.0)];
    let rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    let ch: [2]u32 = [na, sg];
    const root = try tree.newWithChildren(gs, &ch);

    try tree.computeLayoutWithBaselines(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() },
        sgMeasureBaselines,
        null
    );

    const rl = try tree.layout(root);
    const al = try tree.layout(na);
    const sgl = try tree.layout(sg);
    const bl = try tree.layout(nb);

    try std.testing.expectApproxEqAbs(@as(f32, 55.0), rl.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), al.location.y, 0.01);
    // B's y inside subgrid = padding.top (15) + shim (10) = 25 -> B's baseline in root = 0 + 25 + 10 = 35 == A's baseline!
    try std.testing.expectApproxEqAbs(@as(f32, 25.0), sgl.location.y + bl.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 7: Family 1 Performance & Placement (repeat(100, ...) + repeat(auto-fill/auto-fit))
// ----------------------------------------------------------------------------
fn testSubgridRepeat100PerformanceAndAutoFit(): !void {
    const t0_ns = WallClock.nowUnixNs();
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 7a. Stress 28 grids combining parent repeat(auto-fit, 10px) + repeat(100, 10px)
    //     and subgrid repeat(auto-fill, [y]) repeat(100, [z]) with 10 named children each.
    let rep_unit_y: [1]TrackSizingFunction = [TrackSizingFunction.length(10.0)];
    let rep_unit_z: [1]TrackSizingFunction = [TrackSizingFunction.length(10.0)];
    let parent_cols_100: [2]TrackSizingFunction = [
        TrackSizingFunction.repeatAutoFitTracks(&rep_unit_y),
        TrackSizingFunction.repeatTracks(100, &rep_unit_z),
    ];
    let p_names_100: [102]NamedGridLine = undefined;
    p_names_100[0] = NamedGridLine{ name: "y", line: 1 };
    let ni: usize = 0;
    while (ni < 101) : (ni += 1) {
        p_names_100[1 + ni] = NamedGridLine{ name: "z", line: (2 + ni) as u16 };
    }

    let g_idx: usize = 0;
    while (g_idx < 28) : (g_idx += 1) {
        let sg_kids: [10]u32 = undefined;
        let ki: usize = 0;
        while (ki < 10) : (ki += 1) {
            let ks = Style.default();
            ks.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(8.0) };
            const nth: i16 = if (ki < 5) ((5 - ki) as i16) else (-((ki - 4) as i16));
            ks.grid_column = Line<GridPlacement>{
                start: GridPlacement.namedLine("y", nth),
                end: GridPlacement.auto(),
            };
            sg_kids[ki] = try tree.newLeaf(ks);
        }

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.span(4) };
        sg_s.grid_subgrid_column_line_names_raw = if (g_idx % 3 == 0)
            "repeat(auto-fill, [y]) repeat(100, [z])"
        else if (g_idx % 3 == 1)
            "repeat(100, [x]) repeat(auto-fill, [y])"
        else
            "repeat(auto-fill, [y]) [z] [z]";
        const sg = try tree.newWithChildren(sg_s, &sg_kids);

        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.auto() };
        gs.grid_template_columns = &parent_cols_100;
        gs.grid_template_column_names = &p_names_100;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(50.0), height: AvailableSpace.maxContent() }
        );

        // Verify exact placement on g_idx == 2 (fill-3a: [y] [y] [y] [z] [z] across 4 x 10px cols)
        if (g_idx == 2) {
            // ki=4 is `y 1` -> line 1 -> col 0 (x=0)
            // ki=3 is `y 2` -> line 2 -> col 1 (x=10)
            // ki=2 is `y 3` -> line 3 -> col 2 (x=20)
            // ki=5 is `y -1` -> line 3 -> col 2 (x=20)
            // ki=6 is `y -2` -> line 2 -> col 1 (x=10)
            // ki=7 is `y -3` -> line 1 -> col 0 (x=0)
            try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(sg_kids[4])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 10.0), (try tree.layout(sg_kids[3])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 20.0), (try tree.layout(sg_kids[2])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 20.0), (try tree.layout(sg_kids[5])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 10.0), (try tree.layout(sg_kids[6])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(sg_kids[7])).location.x, 0.01);
        }
        // Verify g_idx == 0 (fill-0k: [z] [z] [z] [z] [z], zero [y] -> y 1 clamps to col 3 (x=30), y -1 clamps to col 0 (x=0))
        if (g_idx == 0) {
            try std.testing.expectApproxEqAbs(@as(f32, 30.0), (try tree.layout(sg_kids[4])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(sg_kids[5])).location.x, 0.01);
        }
    }
    const elapsed_ms = @divTrunc(WallClock.nowUnixNs() - t0_ns, 1000000);
    std.debug.print("  [perf] 28x repeat(100) subgrids laid out in {d}ms\n", .{ elapsed_ms });
    try std.testing.expect(elapsed_ms < 500);
}

// ----------------------------------------------------------------------------
// Suite 8: Family 2 Standalone-Axis Sizing (003, 004, 007, 009, 010/012/013) & auto-track-sizing-002
// ----------------------------------------------------------------------------
fn testSubgridStandaloneAxisSizingAndAutoTrack002(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 8a. WPT standalone-axis-size-003: subgrid width: 100px with overflowing 200px child -> grid width = 100px
    {
        const w200 = try fixedLeaf(&tree, 200.0, 0.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.auto() };
        sg_s.grid_subgrid_rows = true;
        let sg_ch: [1]u32 = [w200];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let rows: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_rows = &rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
    }

    // 8b. WPT standalone-axis-size-004: minmax(auto, 100px) col + subgrid width: 100% + w200 -> clamped to 100px!
    {
        const w200 = try fixedLeaf(&tree, 200.0, 0.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.size = Size<Dimension>{ width: Dimension.percent(1.0), height: Dimension.auto() };
        sg_s.grid_subgrid_rows = true;
        let sg_ch: [1]u32 = [w200];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let cols: [1]TrackSizingFunction = [TrackSizingFunction.minmax(TrackSizingFunction.auto(), TrackSizingFunction.length(100.0))];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        const sgl = try tree.layout(sg);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.width, 0.01);
    }

    // 8c. WPT standalone-axis-size-007: row-subgrid spanning 2 rows with grid-auto-flow: column wraps 4 items into 2x2 (100x100)
    {
        const c0 = try fixedLeaf(&tree, 50.0, 50.0);
        const c1 = try fixedLeaf(&tree, 50.0, 50.0);
        const c2 = try fixedLeaf(&tree, 50.0, 50.0);
        const c3 = try fixedLeaf(&tree, 50.0, 50.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_auto_flow = .Column;
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        let sg_ch: [4]u32 = [c0, c1, c2, c3];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let rows: [2]TrackSizingFunction = [TrackSizingFunction.length(50.0), TrackSizingFunction.length(50.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_rows = &rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
    }

    // 8d. WPT standalone-axis-size-009: minmax(auto, 100px) row + subgrid height: 100% + h200 -> clamped to 100px!
    {
        const h200 = try fixedLeaf(&tree, 0.0, 200.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.percent(1.0) };
        sg_s.grid_subgrid_columns = true;
        let sg_ch: [1]u32 = [h200];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let rows: [1]TrackSizingFunction = [TrackSizingFunction.minmax(TrackSizingFunction.auto(), TrackSizingFunction.length(100.0))];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
    }

    // 8e. WPT standalone-axis-size-013 (also covers 010 & 012):
    //     3-level nested subgrid where outer col-subgrid owns `height: 100px; grid-template-rows: repeat(4, 1fr)` (=25px/row),
    //     middle & inner inherit both cols & rows, and vertical-lr leaf wraps 4x25px glyphs into 100px width!
    {
        let ls = Style.default();
        ls.writing_mode = .VerticalLr;
        const leaf = try tree.newLeafWithContext(ls, MeasureContext{});

        let sg3_s = Style.default();
        sg3_s.display = .Grid;
        sg3_s.grid_subgrid_columns = true;
        sg3_s.grid_subgrid_rows = true;
        let sg3_ch: [1]u32 = [leaf];
        const sg3 = try tree.newWithChildren(sg3_s, &sg3_ch);

        let sg2_s = Style.default();
        sg2_s.display = .Grid;
        sg2_s.grid_subgrid_columns = true;
        sg2_s.grid_subgrid_rows = true;
        let sg2_ch: [1]u32 = [sg3];
        const sg2 = try tree.newWithChildren(sg2_s, &sg2_ch);

        let r_1fr: [1]TrackSizingFunction = [TrackSizingFunction.fr(1.0)];
        let sg1_rows: [1]TrackSizingFunction = [TrackSizingFunction.repeatTracks(4, &r_1fr)];
        let sg1_s = Style.default();
        sg1_s.display = .Grid;
        sg1_s.grid_subgrid_columns = true;
        sg1_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(100.0) };
        sg1_s.grid_template_rows = &sg1_rows;
        let sg1_ch: [1]u32 = [sg2];
        const sg1 = try tree.newWithChildren(sg1_s, &sg1_ch);

        let gs = Style.default();
        gs.display = .Grid;
        let g_ch: [1]u32 = [sg1];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.minContent(), height: AvailableSpace.maxContent() },
            sgMeasureVerticalWrap,
            null
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
    }

    // 8f. WPT auto-track-sizing-002: nested mixed subgrid (cols=subgrid -> cols=100%, rows=subgrid)
    //     resolves 80px standalone col width so 160px text wraps to 2 lines (40px tall) in parent auto row!
    {
        const leaf = try tree.newLeafWithContext(Style.default(), MeasureContext{});

        let inner_cols: [1]TrackSizingFunction = [TrackSizingFunction.percent(1.0)];
        let inner_s = Style.default();
        inner_s.display = .Grid;
        inner_s.grid_template_columns = &inner_cols;
        inner_s.grid_subgrid_rows = true;
        inner_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        let inner_ch: [1]u32 = [leaf];
        const inner_sg = try tree.newWithChildren(inner_s, &inner_ch);

        let mid_s = Style.default();
        mid_s.display = .Grid;
        mid_s.grid_subgrid_columns = true;
        mid_s.grid_subgrid_rows = true;
        mid_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        let mid_ch: [1]u32 = [inner_sg];
        const mid_sg = try tree.newWithChildren(mid_s, &mid_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(40.0), TrackSizingFunction.length(40.0)];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [mid_sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(80.0), height: AvailableSpace.maxContent() },
            sgMeasureHorizWrap,
            null
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), rl.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 9: Family 3 Named Lines Dedup, Area Merge, Per-Axis Areas, Abspos & Nested RTL/LTR
// ----------------------------------------------------------------------------
fn testSubgridLineNamesDeduplicationAreasAndInvalid(): !void {
    // 9a. WPT line-names-012 invalid subgrid syntax rejection
    try std.testing.expect(!isSubgridTemplate("subgrid [a][a] 30px"));
    try std.testing.expect(!isSubgridTemplate("subgrid repeat(auto-fill, [a]) repeat(auto-fill, [b])"));
    try std.testing.expect(!isSubgridTemplate("subgrid repeat(2, 10px)"));
    try std.testing.expect(isSubgridTemplate("subgrid repeat(2, [a] [b]) repeat(auto-fill, [c])"));

    let tree = TaffyTree.init();
    defer tree.deinit();

    // 9b. WPT line-names-004: deduplicate same-line `[b]` inherited + subgrid own on line 5 -> {2, 4, 5}
    {
        let c1_s = Style.default();
        c1_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(10.0) };
        c1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.namedLine("b", -2), end: GridPlacement.auto() };
        const c1 = try tree.newLeaf(c1_s);

        let c2_s = Style.default();
        c2_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(10.0) };
        c2_s.grid_column = Line<GridPlacement>{ start: GridPlacement.namedLine("b", -3), end: GridPlacement.auto() };
        const c2 = try tree.newLeaf(c2_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(5) };
        sg_s.grid_subgrid_column_line_names_raw = "[] [] [] [] [b]";
        let sg_ch: [2]u32 = [c1, c2];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [4]TrackSizingFunction = [
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
        ];
        let p_names: [3]NamedGridLine = [
            NamedGridLine{ name: "b", line: 2 },
            NamedGridLine{ name: "b", line: 4 },
            NamedGridLine{ name: "b", line: 5 },
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_column_names = &p_names;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(80.0), height: AvailableSpace.maxContent() }
        );
        // Unique [b] lines = {2, 4, 5}: b -2 => line 4 (col 3, x=60), b -3 => line 2 (col 1, x=20)!
        try std.testing.expectApproxEqAbs(@as(f32, 60.0), (try tree.layout(c1)).location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), (try tree.layout(c2)).location.x, 0.01);
    }

    // 9c. WPT line-names-005 + line-names-010 Case 12:
    //     Parent has `grid-template-areas: "a b c d"` on row 1, rows = 40px 40px.
    //     Dual-axis subgrid on row 2 still inherits column area line `c` (col 3 = x=80)!
    {
        let xs = Style.default();
        xs.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(20.0) };
        xs.grid_column = Line<GridPlacement>{
            start: GridPlacement.namedLine("c", 1),
            end: GridPlacement.namedLine("c", 1),
        };
        const x_leaf = try tree.newLeaf(xs);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(5) };
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        let sg_ch: [1]u32 = [x_leaf];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [4]TrackSizingFunction = [
            TrackSizingFunction.length(40.0),
            TrackSizingFunction.length(40.0),
            TrackSizingFunction.length(40.0),
            TrackSizingFunction.length(40.0),
        ];
        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.length(40.0), TrackSizingFunction.length(40.0)];
        let p_areas: [1]string = ["a b c d"];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        gs.grid_template_areas = &p_areas;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(160.0), height: AvailableSpace.definite(80.0) }
        );
        const xl = try tree.layout(x_leaf);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), xl.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), xl.size.width, 0.01);
    }

    // 9d. WPT line-names-008: position: absolute child inside subgrid resolves inherited named lines
    //     and falls back out-of-range named lines to padding-box edge!
    {
        let abs_s = Style.default();
        abs_s.position = .Absolute;
        abs_s.grid_column = Line<GridPlacement>{
            start: GridPlacement.namedLine("a", 1),
            end: GridPlacement.namedLine("a", 2),
        };
        abs_s.inset = Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(0.0),
            right: LengthPercentageAuto.length(0.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        };
        const abs_child = try tree.newLeaf(abs_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.position = .Relative;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(4) };
        let sg_ch: [1]u32 = [abs_child];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(50.0),
            TrackSizingFunction.length(20.0),
        ];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(40.0)];
        let p_names: [2]NamedGridLine = [
            NamedGridLine{ name: "a", line: 1 },
            NamedGridLine{ name: "a", line: 3 },
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        gs.grid_template_column_names = &p_names;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(40.0) }
        );
        const al = try tree.layout(abs_child);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), al.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), al.size.width, 0.01);
    }

    // 9e. WPT line-names-012: nested LTR -> RTL -> LTR subgrid flips inherited named lines twice back to physical left!
    {
        let leaf_s = Style.default();
        leaf_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(15.0) };
        leaf_s.grid_column = Line<GridPlacement>{
            start: GridPlacement.namedLine("a", 1),
            end: GridPlacement.auto(),
        };
        const leaf = try tree.newLeaf(leaf_s);

        let inner_ltr_s = Style.default();
        inner_ltr_s.display = .Grid;
        inner_ltr_s.direction = .Ltr;
        inner_ltr_s.grid_subgrid_columns = true;
        inner_ltr_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(5) };
        let inner_ch: [1]u32 = [leaf];
        const inner_ltr = try tree.newWithChildren(inner_ltr_s, &inner_ch);

        let mid_rtl_s = Style.default();
        mid_rtl_s.display = .Grid;
        mid_rtl_s.direction = .Rtl;
        mid_rtl_s.grid_subgrid_columns = true;
        mid_rtl_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(5) };
        let mid_ch: [1]u32 = [inner_ltr];
        const mid_rtl = try tree.newWithChildren(mid_rtl_s, &mid_ch);

        let p_cols: [4]TrackSizingFunction = [
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
            TrackSizingFunction.length(20.0),
        ];
        let p_names: [1]NamedGridLine = [NamedGridLine{ name: "a", line: 1 }];
        let gs = Style.default();
        gs.display = .Grid;
        gs.direction = .Ltr;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_column_names = &p_names;
        let g_ch: [1]u32 = [mid_rtl];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(80.0), height: AvailableSpace.maxContent() }
        );
        const ll = try tree.layout(leaf);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), ll.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), ll.size.width, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 10: Family 4 Gap Variations, Abspos MBP Deficit Carry & Cross-Subgrid Baseline Order
// ----------------------------------------------------------------------------
fn testSubgridGapVariationsAbsPosDeficitAndBaselineOrder(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 10a. WPT grid-gap-smaller-001: subgrid gap=0 inside parent gap=20 (negative half_diff=-10 reduces virtual track contributions!)
    {
        const c0 = try fixedLeaf(&tree, 40.0, 20.0);
        const c1 = try fixedLeaf(&tree, 40.0, 20.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_gap_inherit = false;
        sg_s.gap.width = LengthPercentage.length(0.0);
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        let sg_ch: [2]u32 = [c0, c1];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.gap.width = LengthPercentage.length(20.0);
        gs.grid_template_columns = &p_cols;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        // Each parent col = max(0, 40 - 10) = 30; parent total = 30 + 20 + 30 = 80!
        // Inside subgrid (gap=0): c0=[0..40], c1=[40..80]!
        const rl = try tree.layout(root);
        const l0 = try tree.layout(c0);
        const l1 = try tree.layout(c1);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l0.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.location.x, 0.01);
    }

    // 10b. WPT grid-gap-002: empty bottom row edge strut uses ONLY border_bottom (40px), NOT +half_diff!
    {
        let c0_s = Style.default();
        c0_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(20.0) };
        c0_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        const c0 = try tree.newLeaf(c0_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_subgrid_row_gap_inherit = false;
        sg_s.gap.height = LengthPercentage.length(50.0);
        sg_s.border.bottom = LengthPercentage.length(40.0);
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        let sg_ch: [1]u32 = [c0];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.gap.height = LengthPercentage.length(10.0);
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        // Row 0 = 20 + half_diff(20) = 40; parent gap = 10; Row 1 (empty) = border.bottom(40) ONLY -> total = 90!
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 90.0), rl.size.height, 0.01);
    }

    // 10c. WPT grid-gap-008: orthogonal vertical-lr + rtl subgrid with column-gap: 10% (50px of 500px -> half_diff=25px)
    {
        const span_leaf = try fixedLeaf(&tree, 50.0, 24.0);
        let sg_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(50.0)];
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.writing_mode = .VerticalLr;
        sg_s.direction = .Rtl;
        sg_s.grid_subgrid_logical_axes = true;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_gap_inherit = false;
        sg_s.gap.width = LengthPercentage.percent(0.10);
        sg_s.grid_template_rows = &sg_rows;
        sg_s.justify_content = .End;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        let sg_ch: [1]u32 = [span_leaf];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(200.0), TrackSizingFunction.auto()];
        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(300.0), height: Dimension.length(500.0) };
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(500.0) }
        );
        // Subgrid inherits rows [0..100] & [100..500] with 10% of 500px = 50px gap (half_diff = 25px) ->
        // physical tracks [0..75] & [125..500]; vertical-lr + rtl flips local track 0 to [125..500] -> y = 125!
        const sl = try tree.layout(span_leaf);
        try std.testing.expectApproxEqAbs(@as(f32, 125.0), sl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), sl.size.width, 0.01);
    }

    // 10d. WPT abs-pos-002: RTL subgrid with padding.right + border.right = 36px > 30px rightmost track
    //      carries -6px deficit cleanly into adjacent track!
    {
        let child_s = Style.default();
        child_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(20.0) };
        child_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        const c_mid = try tree.newLeaf(child_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.direction = .Rtl;
        sg_s.grid_subgrid_columns = true;
        sg_s.padding.right = LengthPercentage.length(20.0);
        sg_s.border.right = LengthPercentage.length(16.0);
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(4) };
        let sg_ch: [1]u32 = [c_mid];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(90.0), height: AvailableSpace.maxContent() }
        );
        // Physical tracks [0..30], [30..60], [60..90] clamped to [0..54] (90 - 36):
        // track 0 (RTL col 3) = [0..30] (w=30), track 1 (RTL col 2) = [30..54] (w=24), track 2 (RTL col 1) = [54..54] (w=0)!
        const ml = try tree.layout(c_mid);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), ml.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 24.0), ml.size.width, 0.01);
    }

    // 10e. WPT baseline-001: DOM-order-independent cross-subgrid FirstBaseline & LastBaseline sharing
    //      (subgrid appears BEFORE parent sibling in DOM!)
    {
        let mctx = SgMeasureCtx{};
        // Subgrid child (col 0, DOM-first): h=30, fb_y=10, lb_y=20
        mctx.specs[0] = SgLeafSpec{ w: 40.0, h: 30.0, fb_y: 10.0, lb_y: 20.0 };
        // Parent sibling (col 1, DOM-second): h=50, fb_y=35, lb_y=40
        mctx.specs[1] = SgLeafSpec{ w: 40.0, h: 50.0, fb_y: 35.0, lb_y: 40.0 };

        let sb = Style.default();
        sb.align_self = .Baseline;
        const n_sub = try tree.newLeafWithContext(sb, sgCtx(&mctx, 0));

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.padding.top = LengthPercentage.length(5.0);
        let sg_ch: [1]u32 = [n_sub];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let sp = Style.default();
        sp.align_self = .Baseline;
        const n_par = try tree.newLeafWithContext(sp, sgCtx(&mctx, 1));

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(50.0), TrackSizingFunction.length(50.0)];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        // Subgrid FIRST, parent sibling SECOND!
        let g_ch: [2]u32 = [sg, n_par];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.maxContent() },
            sgMeasureBaselines,
            null
        );
        const sgl = try tree.layout(sg);
        const subl = try tree.layout(n_sub);
        const parl = try tree.layout(n_par);
        // Parent sibling baseline = parl.y (0) + 35 = 35.
        // Subgrid child baseline = sgl.y (0) + subl.y (25) + 10 = 35!
        try std.testing.expectApproxEqAbs(@as(f32, 35.0), parl.location.y + 35.0, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 35.0), sgl.location.y + subl.location.y + 10.0, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 11: Last-3 Parity Cases (grid-gap-012, standalone-axis-size-003 multi-span, baseline-001)
// ----------------------------------------------------------------------------
fn testSubgridLastThreeParityCases(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 11a. WPT grid-gap-012: gap (250px) > 2x track size (100px) -> Track 1 offset=225, Track 2 offset=325 (NOT clamped to 300!)
    {
        let c1_s = Style.default();
        c1_s.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(100.0) };
        c1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        const c1 = try tree.newLeaf(c1_s);

        let c2_s = Style.default();
        c2_s.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(100.0) };
        c2_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.line(4) };
        const c2 = try tree.newLeaf(c2_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_gap_inherit = false;
        sg_s.gap.width = LengthPercentage.length(250.0);
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(3) };
        let sg_ch: [2]u32 = [c1, c2];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.length(100.0),
            TrackSizingFunction.length(100.0),
            TrackSizingFunction.length(100.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(300.0), height: Dimension.auto() };
        gs.grid_template_columns = &p_cols;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.maxContent() }
        );
        const l1 = try tree.layout(c1);
        const l2 = try tree.layout(c2);
        // Union of c1 [225..325] and c2 [325..425] matches grid-gap-012-ref.html (left=225, width=200)!
        try std.testing.expectApproxEqAbs(@as(f32, 225.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 325.0), l2.location.x, 0.01);
    }

    // 11b. WPT standalone-axis-size-003 (both single-span & multi-span): definite width 100px on row-subgrid
    //      prevents overflowing 200px child from leaking into outer column tracks!
    {
        const w200 = try fixedLeaf(&tree, 200.0, 0.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.auto() };
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(3) };
        let sg_ch: [1]u32 = [w200];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.auto(), TrackSizingFunction.auto()];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        const sgl = try tree.layout(sg);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.width, 0.01);
    }

    // 11c. WPT baseline-001 (FirstBaseline & LastBaseline): subgrid preserves align_self=.Baseline/.LastBaseline
    //      while still stretching its border-box across spanned rows 3..5; <y> (row 4) aligns with <x> (subgrid row 2)!
    {
        let mctx = SgMeasureCtx{};
        // tag 0: <y> (16px Ahem, baseline = 12.8)
        mctx.specs[0] = SgLeafSpec{ w: 30.0, h: 16.0, fb_y: 12.8, lb_y: 12.8 };
        // tag 1: <x> with text (128px Ahem, baseline = 102.4)
        mctx.specs[1] = SgLeafSpec{ w: 256.0, h: 128.0, fb_y: 102.4, lb_y: 102.4 };
        // tag 2: empty <x> (min-height 10px, synthesized baseline = 10.0)
        mctx.specs[2] = SgLeafSpec{ w: 20.0, h: 10.0, fb_y: null, lb_y: null };

        let mode_i: usize = 0;
        while (mode_i < 2) : (mode_i += 1) {
            const bl_mode: AlignItems = if (mode_i == 0) .Baseline else .LastBaseline;

            let ys = Style.default();
            ys.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
            ys.grid_row = Line<GridPlacement>{ start: GridPlacement.line(4), end: GridPlacement.line(5) };
            const y_node = try tree.newLeafWithContext(ys, sgCtx(&mctx, 0));

            let x1_s = Style.default();
            x1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
            const x1 = try tree.newLeafWithContext(x1_s, sgCtx(&mctx, 1));

            let x2_s = Style.default();
            const x2 = try tree.newLeafWithContext(x2_s, sgCtx(&mctx, 2));

            let sg_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
            let sg_s = Style.default();
            sg_s.display = .Grid;
            sg_s.grid_subgrid_rows = true;
            sg_s.grid_template_columns = &sg_cols;
            sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.span(4) };
            sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.span(2) };
            sg_s.align_items = bl_mode;
            sg_s.justify_items = .Start;
            let sg_ch: [2]u32 = [x1, x2];
            const sg = try tree.newWithChildren(sg_s, &sg_ch);

            let p_rows: [6]TrackSizingFunction = [
                TrackSizingFunction.length(20.0),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.length(30.0),
            ];
            let p_cols: [6]TrackSizingFunction = [
                TrackSizingFunction.length(30.0),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.auto(),
                TrackSizingFunction.length(20.0),
            ];
            let gs = Style.default();
            gs.display = .Grid;
            gs.grid_template_rows = &p_rows;
            gs.grid_template_columns = &p_cols;
            gs.align_items = bl_mode;
            gs.justify_items = .Start;
            gs.align_content = .Start;
            gs.justify_content = .Start;
            let g_ch: [2]u32 = [y_node, sg];
            const root = try tree.newWithChildren(gs, &g_ch);

            try tree.computeLayoutWithBaselines(
                root,
                Size<AvailableSpace>{ width: AvailableSpace.definite(600.0), height: AvailableSpace.maxContent() },
                sgMeasureBaselines,
                null
            );

            const sgl = try tree.layout(sg);
            const yl = try tree.layout(y_node);
            const x1l = try tree.layout(x1);
            // Subgrid stretches across row 3 (10px) + row 4 (128px) = 138px starting at y = 20px!
            try std.testing.expectApproxEqAbs(@as(f32, 20.0), sgl.location.y, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 138.0), sgl.size.height, 0.01);
            // <y> baseline (yl.y + 12.8) MUST match <x1> baseline (sgl.y + x1l.y + 102.4 == 132.4)!
            try std.testing.expectApproxEqAbs(@as(f32, 132.4), sgl.location.y + x1l.location.y + 102.4, 0.05);
            try std.testing.expectApproxEqAbs(@as(f32, 132.4), yl.location.y + 12.8, 0.05);
        }
    }
}

// ----------------------------------------------------------------------------
// Suite 12: Row-Subgrid Standalone Auto-Column CSS Grid §11.5 Wrapping
//           (WPT auto-track-sizing-001 & subgrid-item-block-size-001)
// ----------------------------------------------------------------------------
fn testRowSubgridStandaloneColMinMaxWrapping(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 12a. WPT subgrid-item-block-size-001 pattern:
    //      Outer grid: width=560px, repeat(3, 1fr), col-gap=40px -> each col = (560-80)/3 = 160px!
    //      Card subgrid: grid-row: span 3; grid-template-rows: subgrid; grid-template-columns: auto;
    //      Long paragraph inside card row 2: min-content=80px, max-content=640px, line_h=20px.
    //      Per CSS Grid §11.5: base_size=80, growth_limit=640 -> maximizeTracks(160) -> standalone_area_w=160!
    //      At width 160px, 640px text wraps to 4 lines = 80px tall (NOT 1 line = 20px!).
    {
        const header_leaf = try fixedLeaf(&tree, 60.0, 20.0);
        const body_leaf = try tree.newLeafWithContext(Style.default(), MeasureContext{});
        const footer_leaf = try fixedLeaf(&tree, 60.0, 20.0);

        let sg_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_template_columns = &sg_cols;
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(3) };
        let sg_ch: [3]u32 = [header_leaf, body_leaf, footer_leaf];
        const card = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
        ];
        let p_rows: [3]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(560.0), height: Dimension.auto() };
        gs.gap.width = LengthPercentage.length(40.0);
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [card];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(560.0), height: AvailableSpace.maxContent() },
            sgMeasureLongTextWrap,
            null
        );
        const rl = try tree.layout(root);
        const bl = try tree.layout(body_leaf);
        // Header (20) + wrapped Body (4 lines * 20 = 80) + Footer (20) = 120px!
        try std.testing.expectApproxEqAbs(@as(f32, 160.0), bl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), bl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 120.0), rl.size.height, 0.01);
    }

    // 12b. WPT auto-track-sizing-001 pattern:
    //      Outer grid: width=200px, grid-template-columns: auto; row-subgrid with padding+border+margin = 40px -> sub_inner_w = 160px!
    //      Long paragraph inside row-subgrid wraps at 160px -> 4 lines = 80px + vertical MBP (20px) = 100px total parent row!
    {
        const text_leaf = try tree.newLeafWithContext(Style.default(), MeasureContext{});

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.padding = Rect<LengthPercentage>{
            left: LengthPercentage.length(10.0),
            right: LengthPercentage.length(10.0),
            top: LengthPercentage.length(5.0),
            bottom: LengthPercentage.length(5.0),
        };
        sg_s.border = Rect<LengthPercentage>{
            left: LengthPercentage.length(5.0),
            right: LengthPercentage.length(5.0),
            top: LengthPercentage.length(5.0),
            bottom: LengthPercentage.length(5.0),
        };
        sg_s.margin = Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(5.0),
            right: LengthPercentageAuto.length(5.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        };
        let sg_ch: [1]u32 = [text_leaf];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(200.0), height: Dimension.auto() };
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() },
            sgMeasureLongTextWrap,
            null
        );
        const rl = try tree.layout(root);
        const tl = try tree.layout(text_leaf);
        // sub_inner_w = 200 - (10+10+5+5+5+5) = 160 -> text wraps to 4 lines (80px) + vertical MBP (20px) = 100px!
        try std.testing.expectApproxEqAbs(@as(f32, 160.0), tl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), tl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
    }

    // 12c. Exact 3-column WPT subgrid-item-block-size-001.html (test) parity:
    //      Card 1 (col 1, empty h2=4px, inner=68px, footer=36px), Items 1..3 (col 2, 18px),
    //      Card 2 (col 3, h2=28px, inner=132px, footer=20px), gap=40px, grid-auto-flow: dense.
    //      Verify BOTH Card 1 (empty h2) AND Card 2 share IDENTICAL parent row boundaries:
    //      Row 1 y=0..28 (28px), Row 2 y=68..200 (132px), Row 3 y=240..276 (36px), total=276px!
    {
        let h2_1_s = Style.default();
        h2_1_s.border.bottom = LengthPercentage.length(4.0);
        const h2_1 = try tree.newLeaf(h2_1_s);
        const p_1 = try fixedLeaf(&tree, 100.0, 48.0);
        let inner_1_s = Style.default();
        inner_1_s.display = .Block;
        inner_1_s.padding = Rect<LengthPercentage>{
            left: LengthPercentage.length(10.0),
            right: LengthPercentage.length(10.0),
            top: LengthPercentage.length(10.0),
            bottom: LengthPercentage.length(10.0),
        };
        let i1_ch: [1]u32 = [p_1];
        const inner_1 = try tree.newWithChildren(inner_1_s, &i1_ch);
        let footer_1_s = Style.default();
        footer_1_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(36.0) };
        const footer_1 = try tree.newLeaf(footer_1_s);

        let sg_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let card1_s = Style.default();
        card1_s.display = .Grid;
        card1_s.grid_subgrid_rows = true;
        card1_s.grid_template_columns = &sg_cols;
        card1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(3) };
        let c1_ch: [3]u32 = [h2_1, inner_1, footer_1];
        const card1 = try tree.newWithChildren(card1_s, &c1_ch);

        let item_s = Style.default();
        item_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.auto() };
        item_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(18.0) };
        const it1 = try tree.newLeaf(item_s);
        const it2 = try tree.newLeaf(item_s);
        const it3 = try tree.newLeaf(item_s);

        let h2_2_s = Style.default();
        h2_2_s.border.bottom = LengthPercentage.length(4.0);
        h2_2_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(28.0) };
        const h2_2 = try tree.newLeaf(h2_2_s);
        const inner_2 = try fixedLeaf(&tree, 150.0, 132.0);
        const footer_2 = try fixedLeaf(&tree, 20.0, 20.0);
        let c2_ch: [3]u32 = [h2_2, inner_2, footer_2];
        const card2 = try tree.newWithChildren(card1_s, &c2_ch);

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(600.0), height: Dimension.auto() };
        gs.gap = Size<LengthPercentage>{ width: LengthPercentage.length(40.0), height: LengthPercentage.length(40.0) };
        gs.grid_auto_flow = .RowDense;
        gs.grid_template_columns = &p_cols;
        let g_ch: [5]u32 = [card1, it1, it2, it3, card2];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(600.0), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 276.0), rl.size.height, 0.01);
        // Card 1 (col 1, empty h2) MUST have identical row boundaries to Card 2 & Col 2!
        const h2_1_l = try tree.layout(h2_1);
        const inner_1_l = try tree.layout(inner_1);
        const footer_1_l = try tree.layout(footer_1);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), h2_1_l.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 28.0), h2_1_l.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 68.0), inner_1_l.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 132.0), inner_1_l.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 240.0), footer_1_l.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), footer_1_l.size.height, 0.01);
    }

    // 12d. Exact 3-column WPT subgrid-item-block-size-001-ref.html (ref) parity:
    //      Outer grid: repeat(3, 1fr), col_gap=40, row_gap=0, grid-auto-flow: dense.
    //      3 non-subgrid cards spanning 3 rows each with `grid-template-rows: repeat(3, auto); row-gap: 40px;`
    //      and children (28px, 132px, 36px) -> total height MUST be 276px (NO +16px inflation)!
    {
        let card_rows_unit: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let card_rows: [1]TrackSizingFunction = [TrackSizingFunction.repeatTracks(3, &card_rows_unit)];
        let card_cols: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let card_s = Style.default();
        card_s.display = .Grid;
        card_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(3) };
        card_s.grid_template_rows = &card_rows;
        card_s.grid_template_columns = &card_cols;
        card_s.gap.height = LengthPercentage.length(40.0);

        let cards: [3]u32 = undefined;
        let ci: usize = 0;
        while (ci < 3) : (ci += 1) {
            const r1 = try fixedLeaf(&tree, 120.0, 28.0);
            const r2 = try fixedLeaf(&tree, 150.0, 132.0);
            const r3 = try fixedLeaf(&tree, 120.0, 36.0);
            let ch: [3]u32 = [r1, r2, r3];
            cards[ci] = try tree.newWithChildren(card_s, &ch);
        }

        let p_cols: [3]TrackSizingFunction = [
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
            TrackSizingFunction.fr(1.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.size = Size<Dimension>{ width: Dimension.length(600.0), height: Dimension.auto() };
        gs.gap = Size<LengthPercentage>{ width: LengthPercentage.length(40.0), height: LengthPercentage.length(0.0) };
        gs.grid_auto_flow = .RowDense;
        gs.grid_template_columns = &p_cols;
        const root = try tree.newWithChildren(gs, &cards);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(600.0), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 276.0), rl.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 13: WPT repeat-auto-fill-001 ALL 28 patterns (0a..0m, 1a..1e, 2a..2d, 3a..3c, 4a..4b, 5)
// ----------------------------------------------------------------------------
fn testSubgridRepeatAutoFill001MissingLine(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    const patterns: [28]string = [
        "repeat(auto-fill, [y]) [z] [z] [z] [z] [z]", // 0a
        "[x] repeat(auto-fill, [y]) [z] [z] [z] [z]", // 0b
        "[x] [x] repeat(auto-fill, [y]) [z] [z] [z]", // 0c
        "[x] [x] [x] repeat(auto-fill, [y]) [z] [z]", // 0d
        "[x] [x] [x] [x] repeat(auto-fill, [y]) [z]", // 0e
        "[x] [x] [x] [x] [x] repeat(auto-fill, [y])", // 0f
        "[x] [x] [x] [x] [x] repeat(auto-fill, [y]) [z] [z]", // 0g
        "[x] [x] [x] [x] [x] [x] [x] repeat(auto-fill, [y]) [z] [z]", // 0h
        "[x] [x] [x] [x] [x] [x] [x] repeat(auto-fill, [y]) [z]", // 0i
        "[x] [x] [x] [x] [x] [x] [x] repeat(auto-fill, [y])", // 0j
        "repeat(auto-fill, [y]) repeat(100, [z])", // 0k
        "[x] repeat(auto-fill, [y]) repeat(100, [z])", // 0l
        "repeat(100, [x]) repeat(auto-fill, [y])", // 0m
        "repeat(auto-fill, [y]) [z] [z] [z] [z]", // 1a
        "[x] repeat(auto-fill, [y]) [z] [z] [z]", // 1b
        "[x] [x] repeat(auto-fill, [y]) [z] [z]", // 1c
        "[x] [x] [x] repeat(auto-fill, [y]) [z]", // 1d
        "[x] [x] [x] [x] repeat(auto-fill, [y])", // 1e
        "repeat(auto-fill, [y]) [z] [z] [z]", // 2a
        "[x] repeat(auto-fill, [y]) [z] [z]", // 2b
        "[x] [x] repeat(auto-fill, [y]) [z]", // 2c
        "[x] [x] [x] repeat(auto-fill, [y])", // 2d
        "repeat(auto-fill, [y]) [z] [z]", // 3a
        "[x] repeat(auto-fill, [y]) [z]", // 3b
        "[x] [x] repeat(auto-fill, [y])", // 3c
        "repeat(auto-fill, [y]) [z]", // 4a
        "[x] repeat(auto-fill, [y])", // 4b
        "repeat(auto-fill, [y])", // 5
    ];

    // Expected 1-based column for each of the 10 children (y 5,4,3,2,1,-1,-2,-3,-4,-5) from repeat-auto-fill-001-ref.html
    const ref_cols: [28][10]i16 = [
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0a
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0b
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0c
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0d
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0e
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0f
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0g
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0h
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0i
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0j
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0k
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0l
        [4, 4, 4, 4, 4, 1, 1, 1, 1, 1], // 0m
        [4, 4, 4, 4, 1, 1, 1, 1, 1, 1], // 1a
        [4, 4, 4, 4, 2, 2, 1, 1, 1, 1], // 1b
        [4, 4, 4, 4, 3, 3, 1, 1, 1, 1], // 1c
        [4, 4, 4, 4, 4, 4, 1, 1, 1, 1], // 1d
        [4, 4, 4, 4, 4, 4, 1, 1, 1, 1], // 1e
        [4, 4, 4, 2, 1, 2, 1, 1, 1, 1], // 2a
        [4, 4, 4, 3, 2, 3, 2, 1, 1, 1], // 2b
        [4, 4, 4, 4, 3, 4, 3, 1, 1, 1], // 2c
        [4, 4, 4, 4, 4, 4, 4, 1, 1, 1], // 2d
        [4, 4, 3, 2, 1, 3, 2, 1, 1, 1], // 3a
        [4, 4, 4, 3, 2, 4, 3, 2, 1, 1], // 3b
        [4, 4, 4, 4, 3, 4, 4, 3, 1, 1], // 3c
        [4, 4, 3, 2, 1, 4, 3, 2, 1, 1], // 4a
        [4, 4, 4, 3, 2, 4, 4, 3, 2, 1], // 4b
        [4, 4, 3, 2, 1, 4, 4, 3, 2, 1], // 5
    ];

    const vals: [10]i16 = [5, 4, 3, 2, 1, -1, -2, -3, -4, -5];
    let pi: usize = 0;
    while (pi < 28) : (pi += 1) {
        let sg_kids: [10]u32 = [0; 10];
        let ref_kids: [10]u32 = [0; 10];
        let ki: usize = 0;
        while (ki < 10) : (ki += 1) {
            let ks = Style.default();
            ks.grid_column = Line<GridPlacement>{
                start: GridPlacement.namedLine("y", vals[ki]),
                end: GridPlacement.auto(),
            };
            sg_kids[ki] = try tree.newLeaf(ks);

            let rks = Style.default();
            rks.grid_column = Line<GridPlacement>{
                start: GridPlacement.line(ref_cols[pi][ki]),
                end: GridPlacement.auto(),
            };
            ref_kids[ki] = try tree.newLeaf(rks);
        }

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_line_names_raw = patterns[pi];
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.span(4) };
        sg_s.grid_auto_rows = TrackSizingFunction.length(8.0);
        const sg = try tree.newWithChildren(sg_s, &sg_kids);

        let rsg_s = sg_s;
        rsg_s.grid_subgrid_column_line_names_raw = "";
        const rsg = try tree.newWithChildren(rsg_s, &ref_kids);

        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_auto_columns = TrackSizingFunction.length(15.0);
        gs.border = Rect<LengthPercentage>{
            left: LengthPercentage.length(1.0),
            right: LengthPercentage.length(1.0),
            top: LengthPercentage.length(1.0),
            bottom: LengthPercentage.length(1.0),
        };
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);
        let rg_ch: [1]u32 = [rsg];
        const rroot = try tree.newWithChildren(gs, &rg_ch);

        try tree.computeLayout(root, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() });
        try tree.computeLayout(rroot, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() });

        const rl = try tree.layout(root);
        const rrl = try tree.layout(rroot);
        try std.testing.expectApproxEqAbs(rrl.size.width, rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(rrl.size.height, rl.size.height, 0.01);
        if (pi == 0) {
            // fill-0a under CSS Grid §8.5 Step 4 sparse cursor:
            // y 5..y 1 at col 4 rows 0..4, then y -1..y -5 at col 1 rows 5..9 -> 10 rows * 8px + 2px border = 82px!
            try std.testing.expectApproxEqAbs(@as(f32, 92.0), rl.size.width, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 82.0), rl.size.height, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 45.0), (try tree.layout(sg_kids[4])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 32.0), (try tree.layout(sg_kids[4])).location.y, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 0.0), (try tree.layout(sg_kids[5])).location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 40.0), (try tree.layout(sg_kids[5])).location.y, 0.01);
        }

        ki = 0;
        while (ki < 10) : (ki += 1) {
            const l = try tree.layout(sg_kids[ki]);
            const rkl = try tree.layout(ref_kids[ki]);
            try std.testing.expectApproxEqAbs(rkl.location.x, l.location.x, 0.01);
            try std.testing.expectApproxEqAbs(rkl.location.y, l.location.y, 0.01);
        }
    }
}

// ----------------------------------------------------------------------------
// Suite 14: CSS Grid L2 §2.1 Containment & Subgrid (WPT independent-formatting-context.html)
//           contain: size / inline-size KEEP subgrid; contain: layout / paint PROHIBIT subgrid
// ----------------------------------------------------------------------------
fn testSubgridContainmentRules(): !void {
    // Direct Contain.prohibitsSubgrid() unit assertions
    try std.testing.expect(!Contain.none().prohibitsSubgrid());
    try std.testing.expect(!Contain.size().prohibitsSubgrid());
    try std.testing.expect(!Contain.inlineSize().prohibitsSubgrid());
    try std.testing.expect(!Contain.style().prohibitsSubgrid());
    try std.testing.expect(Contain.layout().prohibitsSubgrid());
    try std.testing.expect(Contain.paint().prohibitsSubgrid());
    try std.testing.expect(Contain.content().prohibitsSubgrid());
    try std.testing.expect(Contain.strict().prohibitsSubgrid());

    // Layout check: parent grid has 2 columns [30px, 70px]; subgrid spans both cols (100px total)
    // with 2 children placed in col 1 and col 2.
    // - With contain: size / inline-size: subgrid stays ACTIVE -> child 0 width=30, child 1 at x=30 width=70!
    // - With contain: layout / paint: subgrid is PROHIBITED (falls back to standalone grid without
    //   inheriting parent [30px, 70px] tracks) -> child 0 & child 1 do NOT inherit [30px, 70px]!
    const modes: [4]Contain = [Contain.size(), Contain.inlineSize(), Contain.layout(), Contain.paint()];
    const expect_subgrid: [4]bool = [true, true, false, false];
    let mi: usize = 0;
    while (mi < 4) : (mi += 1) {
        let tree = TaffyTree.init();
        defer tree.deinit();

        let c0_s = Style.default();
        c0_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(20.0) };
        c0_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.line(2) };
        const c0 = try tree.newLeaf(c0_s);

        let c1_s = Style.default();
        c1_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(20.0) };
        c1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(2), end: GridPlacement.line(3) };
        const c1 = try tree.newLeaf(c1_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.contain = modes[mi];
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(2) };
        let sg_ch: [2]u32 = [c0, c1];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(70.0),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.maxContent() }
        );

        const l0 = try tree.layout(c0);
        const l1 = try tree.layout(c1);
        if (expect_subgrid[mi]) {
            try std.testing.expectApproxEqAbs(@as(f32, 30.0), l0.size.width, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 70.0), l1.size.width, 0.01);
        } else {
            // Independent grid splits 100px across 2 auto tracks equally (50px / 50px) instead of [30px, 70px]
            try std.testing.expectApproxEqAbs(@as(f32, 50.0), l0.size.width, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 50.0), l1.location.x, 0.01);
            try std.testing.expectApproxEqAbs(@as(f32, 50.0), l1.size.width, 0.01);
        }
    }
}

// ----------------------------------------------------------------------------
// Suite 15: Subgrid Regression Guards (standalone-axis-size-007 exact 100x100,
//           baseline-001 non-stretch subgrid ComputeSize, auto-track-sizing-002 nesting)
// ----------------------------------------------------------------------------
fn testSubgridRegressionGuards(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 15a. WPT standalone-axis-size-007 exact: auto-row parent + row-subgrid (span 2, auto-flow: column)
    //      with two 100x50 children -> 1 col x 2 rows = 100x100!
    {
        const w1 = try fixedLeaf(&tree, 100.0, 50.0);
        const w2 = try fixedLeaf(&tree, 100.0, 50.0);
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_auto_flow = .Column;
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        let sg_ch: [2]u32 = [w1, w2];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let gs = Style.default();
        gs.display = .Grid;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const rl = try tree.layout(root);
        const sgl = try tree.layout(sg);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), rl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.height, 0.01);
    }

    // 15b. WPT baseline-001 guard: non-stretch (align-self: baseline, justify-self: start) row-subgrid
    //      under ComputeSize does NOT get force-stretched in ComputeSize baseline estimation
    {
        let c0_s = Style.default();
        c0_s.size = Size<Dimension>{ width: Dimension.length(20.0), height: Dimension.length(10.0) };
        c0_s.align_self = .Baseline;
        c0_s.justify_self = .Start;
        const c0 = try tree.newLeaf(c0_s);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_rows = true;
        sg_s.align_self = .Baseline;
        sg_s.justify_self = .Start;
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(1), end: GridPlacement.span(2) };
        let sg_ch: [1]u32 = [c0];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.length(30.0), TrackSizingFunction.length(40.0)];
        let p_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        gs.align_items = .Baseline;
        gs.justify_items = .Start;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.maxContent() }
        );
        const sgl = try tree.layout(sg);
        const l0 = try tree.layout(c0);
        try std.testing.expectApproxEqAbs(@as(f32, 70.0), sgl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), l0.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), l0.size.height, 0.01);
    }

    // 15c. WPT auto-track-sizing-002 Article 1..5: 100px col + margins totaling 20px -> 80px inner width -> 2 lines (40px)
    {
        let p_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
        let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.auto()];
        let inner_cols_100: [1]TrackSizingFunction = [TrackSizingFunction.percent(1.0)];

        // Article 2: outer subgrid (rows: subgrid, cols: 100%, margin 0 5 0 10) -> inner (rows: subgrid, cols: 100%, margin 0 5 0 0)
        const leaf = try tree.newLeafWithContext(Style.default(), MeasureContext{});
        let inner_s = Style.default();
        inner_s.display = .Grid;
        inner_s.grid_subgrid_rows = true;
        inner_s.grid_template_columns = &inner_cols_100;
        inner_s.margin.right = LengthPercentageAuto.length(5.0);
        let in_ch: [1]u32 = [leaf];
        const inner = try tree.newWithChildren(inner_s, &in_ch);

        let outer_sg_s = Style.default();
        outer_sg_s.display = .Grid;
        outer_sg_s.grid_subgrid_rows = true;
        outer_sg_s.grid_template_columns = &inner_cols_100;
        outer_sg_s.margin.left = LengthPercentageAuto.length(10.0);
        outer_sg_s.margin.right = LengthPercentageAuto.length(5.0);
        let osg_ch: [1]u32 = [inner];
        const outer_sg = try tree.newWithChildren(outer_sg_s, &osg_ch);

        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [outer_sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.maxContent() },
            sgMeasureHorizWrap,
            null
        );
        const rl = try tree.layout(root);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), rl.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 16: WPT subgrid-stretch.html (CSS Grid L2 §2.6 — subgrid ALWAYS stretches
//           in its subgridded axis, ignoring explicit size/min/max & align-self: baseline,
//           including under ComputeSize baseline estimation inside an outer row Flex!)
// ----------------------------------------------------------------------------
fn testSubgridStretchAlwaysIgnoresSizeAndBaseline(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 4 row-subgrid cases inside 100x100 grids (height:50, height:150, max-height:50, min-height:150)
    // with align-self: baseline, plus 4 col-subgrid cases (width:50, width:150, max-width:50, min-width:150)
    // with justify-self: baseline — all placed side-by-side inside a baseline-aligned Row Flex!
    // Every single grid MUST produce est_fb_y == 100.0 (so all 8 sit flush at y == 0.0) and every subgrid == 100x100!
    let p_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    let p_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];

    let grids: [8]u32 = [0; 8];
    let subgrids: [8]u32 = [0; 8];
    let ci: usize = 0;
    while (ci < 8) : (ci += 1) {
        let sg_s = Style.default();
        sg_s.display = .Grid;
        if (ci < 4) {
            sg_s.grid_subgrid_rows = true;
            sg_s.align_self = .Baseline;
            if (ci == 0) sg_s.size.height = Dimension.length(50.0)
            else if (ci == 1) sg_s.size.height = Dimension.length(150.0)
            else if (ci == 2) sg_s.max_size.height = Dimension.length(50.0)
            else sg_s.min_size.height = Dimension.length(150.0);
        } else {
            sg_s.grid_subgrid_columns = true;
            sg_s.justify_self = .Baseline;
            if (ci == 4) sg_s.size.width = Dimension.length(50.0)
            else if (ci == 5) sg_s.size.width = Dimension.length(150.0)
            else if (ci == 6) sg_s.max_size.width = Dimension.length(50.0)
            else sg_s.min_size.width = Dimension.length(150.0);
        }
        const sg = try tree.newLeaf(sg_s);
        subgrids[ci] = sg;

        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        grids[ci] = try tree.newWithChildren(gs, &g_ch);
    }

    let flex_s = Style.default();
    flex_s.display = .Flex;
    flex_s.align_items = .Baseline;
    const row_flex = try tree.newWithChildren(flex_s, &grids);

    try tree.computeLayout(
        row_flex,
        Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() }
    );

    ci = 0;
    while (ci < 8) : (ci += 1) {
        const gl = try tree.layout(grids[ci]);
        const sgl = try tree.layout(subgrids[ci]);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), gl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), sgl.size.height, 0.01);
    }
}

fn makeOrtho004SgStyle(
    wm: WritingMode,
    dir: Direction,
    c0: i16,
    c1: i16,
    bdr: Rect<LengthPercentage>,
    pad: Rect<LengthPercentage>,
    mrg: Rect<LengthPercentageAuto>
): Style {
    let s = Style.default();
    s.display = .Grid;
    s.writing_mode = wm;
    s.direction = dir;
    s.grid_subgrid_logical_axes = true;
    s.grid_subgrid_columns = true;
    s.grid_subgrid_rows = true;
    s.grid_column = Line<GridPlacement>{ start: GridPlacement.line(c0), end: GridPlacement.line(c1) };
    s.grid_row = Line<GridPlacement>{ start: GridPlacement.line(3), end: GridPlacement.span(3) };
    s.border = bdr;
    s.padding = pad;
    s.margin = mrg;
    return s;
}

// Suite 17: WPT subgrid-no-items-on-edges-002 (multi-level inherited gap half_diff)
//           & WPT orthogonal-writing-mode-004 Block 7 & 8 (vlr direction:rtl + vrl uneven rows)
// ----------------------------------------------------------------------------
fn testSubgridNestedGapHalfDiffAndOrtho004(): !void {
    // 17a. WPT subgrid-no-items-on-edges-002.html:
    //   Outer 2x4 auto grid (gap 0) -> L0 subgrid (4x2, gap 20px 10px, pad 11/3/9/7)
    //   -> two L1 2x2 subgrids (inherit gap, pad 11/3/9/7)
    //   -> eight L2 1x1 empty subgrids (inherit gap, pad 11/3/9/7).
    //   Ancestor col_half_diff=5 / row_half_diff=10 must accumulate across L1 into L2 so
    //   cols = 29+23+27+21 = 100px and rows = 52+48 = 100px (100x100 exact).
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        const sg_pad = Rect<LengthPercentage>{
            top: LengthPercentage.length(11.0),
            right: LengthPercentage.length(3.0),
            bottom: LengthPercentage.length(9.0),
            left: LengthPercentage.length(7.0),
        };

        let l2_s = Style.default();
        l2_s.display = .Grid;
        l2_s.grid_subgrid_columns = true;
        l2_s.grid_subgrid_rows = true;
        l2_s.grid_subgrid_column_gap_inherit = true;
        l2_s.grid_subgrid_row_gap_inherit = true;
        l2_s.padding = sg_pad;

        let l1_a_ch: [4]u32 = [
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
        ];
        let l1_b_ch: [4]u32 = [
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
            try tree.newLeaf(l2_s),
        ];

        let l1_s = Style.default();
        l1_s.display = .Grid;
        l1_s.grid_subgrid_columns = true;
        l1_s.grid_subgrid_rows = true;
        l1_s.grid_subgrid_column_gap_inherit = true;
        l1_s.grid_subgrid_row_gap_inherit = true;
        l1_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        l1_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        l1_s.padding = sg_pad;

        const l1_a = try tree.newWithChildren(l1_s, &l1_a_ch);
        const l1_b = try tree.newWithChildren(l1_s, &l1_b_ch);

        let l0_s = Style.default();
        l0_s.display = .Grid;
        l0_s.grid_subgrid_columns = true;
        l0_s.grid_subgrid_rows = true;
        l0_s.grid_subgrid_column_gap_inherit = false;
        l0_s.grid_subgrid_row_gap_inherit = false;
        l0_s.gap = Size<LengthPercentage>{
            width: LengthPercentage.length(10.0),
            height: LengthPercentage.length(20.0),
        };
        l0_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(4) };
        l0_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        l0_s.padding = sg_pad;
        let l0_ch: [2]u32 = [l1_a, l1_b];
        const l0 = try tree.newWithChildren(l0_s, &l0_ch);

        let cols: [4]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let rows: [2]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_rows = &rows;
        let g_ch: [1]u32 = [l0];
        const grid = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }
        );
        const gl = try tree.layout(grid);
        const l0l = try tree.layout(l0);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), gl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), l0l.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), l0l.size.height, 0.01);
    }

    // 17b. WPT orthogonal-writing-mode-004.html Block 7 & Block 8 + ref parity:
    //   vlr (vertical-lr; direction: rtl; flip_row=true) & vrl (vertical-rl; direction: ltr)
    //   sharing uneven row tracks (Block 7: 23/20/21, Block 8: 43/20/21).
    {
        let tree = TaffyTree.init();
        defer tree.deinit();

        const sg_border = Rect<LengthPercentage>{
            top: LengthPercentage.length(1.0),
            right: LengthPercentage.length(5.0),
            bottom: LengthPercentage.length(3.0),
            left: LengthPercentage.length(7.0),
        };
        const sg_pad = Rect<LengthPercentage>{
            top: LengthPercentage.length(5.0),
            right: LengthPercentage.length(7.0),
            bottom: LengthPercentage.length(3.0),
            left: LengthPercentage.length(1.0),
        };
        const sg_margin = Rect<LengthPercentageAuto>{
            top: LengthPercentageAuto.length(7.0),
            right: LengthPercentageAuto.length(3.0),
            bottom: LengthPercentageAuto.length(5.0),
            left: LengthPercentageAuto.length(1.0),
        };

        let mctx = SgMeasureCtx{};
        mctx.specs[0] = SgLeafSpec{ w: 10.0, h: 10.0 };
        mctx.specs[1] = SgLeafSpec{ w: 10.0, h: 20.0 };
        mctx.specs[2] = SgLeafSpec{ w: 10.0, h: 30.0 };
        const ctx_addr: usize = unsafe { @intFromPtr(&mctx) };

        let rows: [5]TrackSizingFunction = [
            TrackSizingFunction.length(2.0),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let cols: [12]TrackSizingFunction = [
            TrackSizingFunction.length(10.0),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let gs = Style.default();
        gs.display = .Grid;
        gs.justify_content = .Start;
        gs.align_content = .Start;
        gs.grid_template_rows = &rows;
        gs.grid_template_columns = &cols;

        // Block 7: vlr (X=10x10, E=10x10) + vrl (X=10x10, EE=10x20) -> rows 2, 0, 23, 20, 21 (total 66)
        const b7_vlr_x = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        const b7_vlr_e = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        let b7_vlr_ch: [2]u32 = [b7_vlr_x, b7_vlr_e];
        const b7_vlr = try tree.newWithChildren(makeOrtho004SgStyle(.VerticalLr, .Rtl, 2, 5, sg_border, sg_pad, sg_margin), &b7_vlr_ch);

        const b7_vrl_x = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        const b7_vrl_ee = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 1 });
        let b7_vrl_ch: [2]u32 = [b7_vrl_x, b7_vrl_ee];
        const b7_vrl = try tree.newWithChildren(makeOrtho004SgStyle(.VerticalRl, .Ltr, 5, 8, sg_border, sg_pad, sg_margin), &b7_vrl_ch);

        let b7_ch: [2]u32 = [b7_vlr, b7_vrl];
        const b7_grid = try tree.newWithChildren(gs, &b7_ch);
        try tree.computeLayoutWithBaselines(
            b7_grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() },
            sgMeasureBaselines,
            null
        );
        const b7_gl = try tree.layout(b7_grid);
        const b7_vlr_l = try tree.layout(b7_vlr);
        const b7_vlr_xl = try tree.layout(b7_vlr_x);
        const b7_vlr_el = try tree.layout(b7_vlr_e);
        const b7_vrl_xl = try tree.layout(b7_vrl_x);
        const b7_vrl_eel = try tree.layout(b7_vrl_ee);
        try std.testing.expectApproxEqAbs(@as(f32, 66.0), b7_gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 52.0), b7_vlr_l.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), b7_vlr_xl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), b7_vlr_xl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), b7_vlr_el.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), b7_vlr_el.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 6.0), b7_vrl_xl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 16.0), b7_vrl_eel.location.y, 0.01);

        // Block 8: vlr (X, E) + vrl1 (X, EE) + vrl2 (XXX=10x30, E=10x10) -> rows 2, 0, 43, 20, 21 (total 86)
        const b8_vlr_x = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        const b8_vlr_e = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        let b8_vlr_ch: [2]u32 = [b8_vlr_x, b8_vlr_e];
        const b8_vlr = try tree.newWithChildren(makeOrtho004SgStyle(.VerticalLr, .Rtl, 2, 5, sg_border, sg_pad, sg_margin), &b8_vlr_ch);

        const b8_vrl1_x = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        const b8_vrl1_ee = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 1 });
        let b8_vrl1_ch: [2]u32 = [b8_vrl1_x, b8_vrl1_ee];
        const b8_vrl1 = try tree.newWithChildren(makeOrtho004SgStyle(.VerticalRl, .Ltr, 5, 8, sg_border, sg_pad, sg_margin), &b8_vrl1_ch);

        const b8_vrl2_xxx = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 2 });
        const b8_vrl2_e = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        let b8_vrl2_ch: [2]u32 = [b8_vrl2_xxx, b8_vrl2_e];
        const b8_vrl2 = try tree.newWithChildren(makeOrtho004SgStyle(.VerticalRl, .Ltr, 8, 11, sg_border, sg_pad, sg_margin), &b8_vrl2_ch);

        let b8_ch: [3]u32 = [b8_vlr, b8_vrl1, b8_vrl2];
        const b8_grid = try tree.newWithChildren(gs, &b8_ch);
        try tree.computeLayoutWithBaselines(
            b8_grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() },
            sgMeasureBaselines,
            null
        );
        const b8_gl = try tree.layout(b8_grid);
        const b8_vlr_l = try tree.layout(b8_vlr);
        const b8_vlr_xl = try tree.layout(b8_vlr_x);
        const b8_vlr_el = try tree.layout(b8_vlr_e);
        const b8_vrl1_xl = try tree.layout(b8_vrl1_x);
        const b8_vrl1_eel = try tree.layout(b8_vrl1_ee);
        const b8_vrl2_xxxl = try tree.layout(b8_vrl2_xxx);
        const b8_vrl2_el = try tree.layout(b8_vrl2_e);
        try std.testing.expectApproxEqAbs(@as(f32, 86.0), b8_gl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 72.0), b8_vlr_l.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 56.0), b8_vlr_xl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), b8_vlr_xl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), b8_vlr_el.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), b8_vlr_el.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 6.0), b8_vrl1_xl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), b8_vrl1_eel.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 6.0), b8_vrl2_xxxl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 36.0), b8_vrl2_el.location.y, 0.01);

        // Block 8 ref parity: pre-transposed non-subgrid vlr (grid-template-columns: 10px 20px)
        // stretched to 72px height (60px inner) must place X at y=56..66 and E at y=36..56 (bottom-up)!
        const ref_x = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        const ref_e = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: ctx_addr, tag: 0 });
        let ref_ch: [2]u32 = [ref_x, ref_e];
        let ref_rows: [2]TrackSizingFunction = [
            TrackSizingFunction.length(10.0),
            TrackSizingFunction.length(20.0),
        ];
        let ref_cols: [4]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let ref_s = Style.default();
        ref_s.display = .Grid;
        ref_s.writing_mode = .VerticalLr;
        ref_s.direction = .Rtl;
        ref_s.grid_auto_flow = .Column;
        ref_s.grid_template_rows = &ref_rows;
        ref_s.grid_template_columns = &ref_cols;
        ref_s.size.width = Dimension.length(30.0);
        ref_s.size.height = Dimension.length(72.0);
        ref_s.border = sg_border;
        ref_s.padding = sg_pad;
        const ref_vlr = try tree.newWithChildren(ref_s, &ref_ch);
        try tree.computeLayoutWithBaselines(
            ref_vlr,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() },
            sgMeasureBaselines,
            null
        );
        const ref_xl = try tree.layout(ref_x);
        const ref_el = try tree.layout(ref_e);
        try std.testing.expectApproxEqAbs(b8_vlr_xl.location.y, ref_xl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(b8_vlr_xl.size.height, ref_xl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(b8_vlr_el.location.y, ref_el.location.y, 0.01);
        try std.testing.expectApproxEqAbs(b8_vlr_el.size.height, ref_el.size.height, 0.01);
    }
}

// Suite 18: WPT line-names-010.html Case 12 — per-axis inherited named area (`row_start == 0`)
//           resolving `grid-column: c`, `grid-column: c-start / c-end`, and `grid-area: c`
//           inside a dual-axis subgrid at `grid-column: a / d; grid-row: 2`.
// ----------------------------------------------------------------------------
fn testSubgridLineNames010Case12PerAxisArea(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Test all 3 ways an item in row-2 subgrid can target column area 'c' (col 3 = x=60..90):
    //   1) grid-column: c (NamedLine("c", 1) / NamedLine("c", 1))
    //   2) grid-column: c-start / c-end
    //   3) grid_area: "c" (single-axis valid inherited area where row_start == 0)
    let x1_s = Style.default();
    x1_s.size = Size<Dimension>{ width: Dimension.length(10.0), height: Dimension.length(10.0) };
    x1_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("c", 1),
        end: GridPlacement.namedLine("c", 1),
    };
    const x1 = try tree.newLeaf(x1_s);

    let x2_s = Style.default();
    x2_s.size = Size<Dimension>{ width: Dimension.length(10.0), height: Dimension.length(10.0) };
    x2_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("c-start", 1),
        end: GridPlacement.namedLine("c-end", 1),
    };
    const x2 = try tree.newLeaf(x2_s);

    let x3_s = Style.default();
    x3_s.size = Size<Dimension>{ width: Dimension.length(10.0), height: Dimension.length(10.0) };
    x3_s.grid_area = "c";
    const x3 = try tree.newLeaf(x3_s);

    let sg_s = Style.default();
    sg_s.display = .Grid;
    sg_s.grid_subgrid_columns = true;
    sg_s.grid_subgrid_rows = true;
    sg_s.grid_column = Line<GridPlacement>{
        start: GridPlacement.namedLine("a", 1),
        end: GridPlacement.namedLine("d", 1),
    };
    sg_s.grid_row = Line<GridPlacement>{
        start: GridPlacement.line(2),
        end: GridPlacement.auto(),
    };
    let sg_ch: [3]u32 = [x1, x2, x3];
    const sg = try tree.newWithChildren(sg_s, &sg_ch);

    let cols: [4]TrackSizingFunction = [
        TrackSizingFunction.length(30.0),
        TrackSizingFunction.length(30.0),
        TrackSizingFunction.length(30.0),
        TrackSizingFunction.length(30.0),
    ];
    let rows: [2]TrackSizingFunction = [
        TrackSizingFunction.length(20.0),
        TrackSizingFunction.length(20.0),
    ];
    let areas_raw: [1]string = ["a b c d"];
    let gs = Style.default();
    gs.display = .Grid;
    gs.grid_template_columns = &cols;
    gs.grid_template_rows = &rows;
    gs.grid_template_areas = &areas_raw;
    let g_ch: [1]u32 = [sg];
    const root = try tree.newWithChildren(gs, &g_ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.definite(40.0) }
    );

    const sgl = try tree.layout(sg);
    const l1 = try tree.layout(x1);
    const l2 = try tree.layout(x2);
    const l3 = try tree.layout(x3);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), sgl.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), sgl.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 120.0), sgl.size.width, 0.01);
    // All 3 items must land in col 3 (x = 60.0) and stay in row 0 of subgrid (y = 0.0)!
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l1.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l2.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l3.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l3.location.y, 0.01);
}

// Measure function recording the exact width constraint passed during row intrinsic sizing
// (simulates monospace text wrapping at 8px/char, 16px line-height, 38 chars = 304px total).
struct AutoTrack002Probe {
    last_known_w: f32 = -1.0;
    last_avail_w: f32 = -1.0;
}

fn measureAutoTrack002Text(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_h;
    * = node_id;
    const eff_w: f32 = known_w orelse (avail_w.intoOption() orelse 304.0);
    if (mc := context) {
        if (mc.user_data != 0) {
            const p: *AutoTrack002Probe = unsafe { @ptrFromInt(mc.user_data) };
            if (kw := known_w) p.last_known_w = kw;
            if (aw := avail_w.intoOption()) p.last_avail_w = aw;
        }
    }
    const lines = @ceil(304.0 / @max(@as(f32, 8.0), eff_w));
    return LeafMeasureOutput{
        size: Size<f32>{
            width: known_w orelse @min(@as(f32, 304.0), eff_w),
            height: known_h orelse (lines * 16.0),
        },
    };
}

// Suite 19: WPT auto-track-sizing-002.html — ALL 5 articles (including Article 5 nested
//           dual-axis subgrid_columns + ancestor margin accumulation must NOT double-subtract
//           margin; leaf text measure must receive exact known_width == 80.0 & avail_width == 80.0).
// ----------------------------------------------------------------------------
fn testSubgridAutoTrackSizing002NoDoubleMargin(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let outer_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    let pct_cols: [1]TrackSizingFunction = [TrackSizingFunction.percent(1.0)];

    // Test Articles 2..5 (Article 5 is outer_sub_cols=true, inner_sub_cols=true)
    let mode: usize = 0;
    while (mode < 4) : (mode += 1) {
        const outer_sub_cols = (mode == 1 || mode == 3);
        const inner_sub_cols = (mode == 2 || mode == 3);

        let probe = AutoTrack002Probe{};
        const p_addr: usize = unsafe { @intFromPtr(&probe) };
        const leaf = try tree.newLeafWithContext(Style.default(), MeasureContext{ user_data: p_addr, tag: 0 });

        let inner_s = Style.default();
        inner_s.display = .Grid;
        inner_s.grid_subgrid_rows = true;
        inner_s.grid_subgrid_columns = inner_sub_cols;
        if (!inner_sub_cols) {
            inner_s.grid_template_columns = &pct_cols;
        }
        inner_s.margin = Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(0.0),
            right: LengthPercentageAuto.length(5.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        };
        let inner_ch: [1]u32 = [leaf];
        const inner_sg = try tree.newWithChildren(inner_s, &inner_ch);

        let outer_s = Style.default();
        outer_s.display = .Grid;
        outer_s.grid_subgrid_rows = true;
        outer_s.grid_subgrid_columns = outer_sub_cols;
        if (!outer_sub_cols) {
            outer_s.grid_template_columns = &pct_cols;
        }
        outer_s.margin = Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(10.0),
            right: LengthPercentageAuto.length(5.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        };
        let outer_ch: [1]u32 = [inner_sg];
        const outer_sg = try tree.newWithChildren(outer_s, &outer_ch);

        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &outer_cols;
        let g_ch: [1]u32 = [outer_sg];
        const grid = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayoutWithBaselines(
            grid,
            Size<AvailableSpace>{ width: AvailableSpace.definite(260.0), height: AvailableSpace.maxContent() },
            measureAutoTrack002Text,
            null
        );

        const gl = try tree.layout(grid);
        const ll = try tree.layout(leaf);
        // 100px - outer(10+5) - inner(0+5) = 80px exact in ALL 4 combinations!
        // 304px / 80px = ceil(3.8) = 4 lines * 16px = 64px (double-margin 60px would yield 6 lines = 96px!).
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), probe.last_known_w, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), probe.last_avail_w, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 80.0), ll.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 64.0), gl.size.height, 0.01);
    }
}

// Suite 20: WPT line-names-010.html Case 10 & CSS Grid §8.3 bare `<custom-ident>` priority
//           (`a-start`/`a-end` take precedence over explicit `[a]` on start/end edges).
// ----------------------------------------------------------------------------
fn testSubgridLineNames010Case10BareIdentPriority(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 20a. Case 10: outer `grid-template-areas: 'a a a'` (cols 1..4), subgrid at cols 2 / span 2
    //      with `grid: auto / subgrid [a]` (explicit `[a]` at line 1, inherited area 'a' at 1..3).
    //      `<x style="grid-column: a">` must resolve to 1 / 3 (width 60.0), NOT 1 / 2 (width 30.0)!
    {
        let xs = Style.default();
        xs.size.height = Dimension.length(10.0);
        xs.grid_column = Line<GridPlacement>{
            start: GridPlacement.namedLine("a", 1),
            end: GridPlacement.namedLine("a", 1),
        };
        const x = try tree.newLeaf(xs);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_line_names_raw = "[a]";
        sg_s.grid_column = Line<GridPlacement>{
            start: GridPlacement.line(2),
            end: GridPlacement.span(2),
        };
        let sg_ch: [1]u32 = [x];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let cols: [4]TrackSizingFunction = [
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
        ];
        let areas_raw: [1]string = ["a a a ."];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_areas = &areas_raw;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(120.0), height: AvailableSpace.maxContent() }
        );
        const xl = try tree.layout(x);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), xl.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 60.0), xl.size.width, 0.01);
    }

    // 20b. Symmetric start-edge check: outer `grid-template-areas: '. a a'` (cols 2..4),
    //      subgrid at cols 1 / 4 with `grid: auto / subgrid [a]` (explicit `[a]` at line 1,
    //      inherited area 'a' at 2..4). `<x style="grid-column: a">` must prioritize `a-start` (line 2)
    //      over explicit `[a]` (line 1), landing at x=30.0 with width=60.0 (2 / 4)!
    {
        let xs = Style.default();
        xs.size.height = Dimension.length(10.0);
        xs.grid_column = Line<GridPlacement>{
            start: GridPlacement.namedLine("a", 1),
            end: GridPlacement.namedLine("a", 1),
        };
        const x = try tree.newLeaf(xs);

        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_line_names_raw = "[a]";
        sg_s.grid_column = Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.line(4),
        };
        let sg_ch: [1]u32 = [x];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let cols: [3]TrackSizingFunction = [
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
            TrackSizingFunction.length(30.0),
        ];
        let areas_raw: [1]string = [". a a"];
        let gs = Style.default();
        gs.display = .Grid;
        gs.grid_template_columns = &cols;
        gs.grid_template_areas = &areas_raw;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(90.0), height: AvailableSpace.maxContent() }
        );
        const xl = try tree.layout(x);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), xl.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 60.0), xl.size.width, 0.01);
    }
}

// Suite 21: WPT auto-track-sizing-002.html — ALL 5 inline-grid <article> boxes inside a
//           baseline-aligned Row Flex must propagate identical `first_baseline_y` through
//           ComputeSize subgrid context inheritance and sit flush at `location.y == 0.0`!
// ----------------------------------------------------------------------------
fn measureAutoTrack002BaselineText(
    known_w: f32?,
    known_h: f32?,
    avail_w: AvailableSpace,
    avail_h: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): LeafMeasureOutput {
    * = avail_h;
    * = node_id;
    * = context;
    const eff_w: f32 = known_w orelse (avail_w.intoOption() orelse 304.0);
    const lines = @ceil(304.0 / @max(@as(f32, 8.0), eff_w));
    const h = known_h orelse (lines * 16.0);
    // First-line baseline at 12px (last-line baseline at h - 4px)
    return LeafMeasureOutput{
        size: Size<f32>{
            width: known_w orelse @min(@as(f32, 304.0), eff_w),
            height: h,
        },
        first_baseline_y: 12.0,
        last_baseline_y: @max(@as(f32, 12.0), h - 4.0),
    };
}

fn testSubgridAutoTrackSizing002BaselineAlignment(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let outer_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    let pct_cols: [1]TrackSizingFunction = [TrackSizingFunction.percent(1.0)];
    const grid_pad = Rect<LengthPercentage>{
        top: LengthPercentage.length(1.0),
        bottom: LengthPercentage.length(1.0),
        left: LengthPercentage.length(5.0),
        right: LengthPercentage.length(5.0),
    };
    const grid_bdr = Rect<LengthPercentage>{
        top: LengthPercentage.length(1.0),
        bottom: LengthPercentage.length(1.0),
        left: LengthPercentage.length(1.0),
        right: LengthPercentage.length(1.0),
    };

    let articles: [5]u32 = [0; 5];
    let ai: usize = 0;
    while (ai < 5) : (ai += 1) {
        const leaf = try tree.newLeaf(Style.default());
        let g_child: u32 = 0;
        if (ai == 0) {
            // Article 1: single subgrid (rows:subgrid, cols:100%, margin: 0 10 0 10)
            let sg_s = Style.default();
            sg_s.display = .Grid;
            sg_s.grid_subgrid_rows = true;
            sg_s.grid_template_columns = &pct_cols;
            sg_s.margin = Rect<LengthPercentageAuto>{
                left: LengthPercentageAuto.length(10.0),
                right: LengthPercentageAuto.length(10.0),
                top: LengthPercentageAuto.length(0.0),
                bottom: LengthPercentageAuto.length(0.0),
            };
            let ch: [1]u32 = [leaf];
            g_child = try tree.newWithChildren(sg_s, &ch);
        } else {
            // Articles 2..5: nested outer (m: 0 5 0 10) -> inner (m: 0 5 0 0)
            const outer_sub_cols = (ai == 2 || ai == 4);
            const inner_sub_cols = (ai == 3 || ai == 4);
            let inner_s = Style.default();
            inner_s.display = .Grid;
            inner_s.grid_subgrid_rows = true;
            inner_s.grid_subgrid_columns = inner_sub_cols;
            if (!inner_sub_cols) inner_s.grid_template_columns = &pct_cols;
            inner_s.margin = Rect<LengthPercentageAuto>{
                left: LengthPercentageAuto.length(0.0),
                right: LengthPercentageAuto.length(5.0),
                top: LengthPercentageAuto.length(0.0),
                bottom: LengthPercentageAuto.length(0.0),
            };
            let ich: [1]u32 = [leaf];
            const inner_sg = try tree.newWithChildren(inner_s, &ich);

            let outer_s = Style.default();
            outer_s.display = .Grid;
            outer_s.grid_subgrid_rows = true;
            outer_s.grid_subgrid_columns = outer_sub_cols;
            if (!outer_sub_cols) outer_s.grid_template_columns = &pct_cols;
            outer_s.margin = Rect<LengthPercentageAuto>{
                left: LengthPercentageAuto.length(10.0),
                right: LengthPercentageAuto.length(5.0),
                top: LengthPercentageAuto.length(0.0),
                bottom: LengthPercentageAuto.length(0.0),
            };
            let och: [1]u32 = [inner_sg];
            g_child = try tree.newWithChildren(outer_s, &och);
        }

        let gs = Style.default();
        gs.display = .Grid;
        gs.padding = grid_pad;
        gs.border = grid_bdr;
        gs.grid_template_columns = &outer_cols;
        let gch: [1]u32 = [g_child];
        articles[ai] = try tree.newWithChildren(gs, &gch);
    }

    let flex_s = Style.default();
    flex_s.display = .Flex;
    flex_s.align_items = .Baseline;
    const row_flex = try tree.newWithChildren(flex_s, &articles);

    try tree.computeLayoutWithBaselines(
        row_flex,
        Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() },
        measureAutoTrack002BaselineText,
        null
    );

    ai = 0;
    while (ai < 5) : (ai += 1) {
        const al = try tree.layout(articles[ai]);
        try std.testing.expectApproxEqAbs(@as(f32, 112.0), al.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 68.0), al.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), al.location.y, 0.01);
    }
}

// Suite 22: WPT grid-gap-008.html & grid-gap-009.html — vertical-lr + direction:rtl
//           orthogonal subgrids with percentage column-gap / row-gap & exact physical Y mirroring!
// ----------------------------------------------------------------------------
fn testSubgridGridGap008And009VlrRtl(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    const g_bdr = Rect<LengthPercentage>{
        top: LengthPercentage.length(3.0),
        bottom: LengthPercentage.length(3.0),
        left: LengthPercentage.length(3.0),
        right: LengthPercentage.length(3.0),
    };

    // 22a. WPT grid-gap-008.html:
    //   .grid { width: 300px; height: 500px; border: 3px; grid: 100px auto / 200px auto }
    //   .subgrid.vlr { writing-mode: vertical-lr; direction: rtl; grid: 50px / subgrid;
    //                  column-gap: 10%; grid-area: span 2 / span 2; justify-content: end; }
    //   span (hl) -> width=50px, y = 3 + 100 + 25 = 128px (relative to subgrid: y = 125px)!
    {
        let sp8_s = Style.default();
        sp8_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(24.0) };
        const span_leaf = try tree.newLeaf(sp8_s);
        let sg_rows: [1]TrackSizingFunction = [TrackSizingFunction.length(50.0)];
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.writing_mode = .VerticalLr;
        sg_s.direction = .Rtl;
        sg_s.grid_subgrid_logical_axes = true;
        sg_s.grid_subgrid_columns = true;
        sg_s.grid_subgrid_column_gap_inherit = false;
        sg_s.gap.width = LengthPercentage.percent(0.10);
        sg_s.grid_template_rows = &sg_rows;
        sg_s.justify_content = .End;
        sg_s.align_content = .Start;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        let sg_ch: [1]u32 = [span_leaf];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(200.0), TrackSizingFunction.auto()];
        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.border = g_bdr;
        gs.size = Size<Dimension>{ width: Dimension.length(306.0), height: Dimension.length(506.0) };
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() }
        );
        const sgl = try tree.layout(sg);
        const sl = try tree.layout(span_leaf);
        try std.testing.expectApproxEqAbs(@as(f32, 3.0), sgl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 125.0), sl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 128.0), sgl.location.y + sl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), sl.size.width, 0.01);
    }

    // 22b. WPT grid-gap-009.html:
    //   .grid { width: 300px; height: 400px; border: 3px; grid: 100px auto / 200px auto }
    //   .subgrid.vlr { writing-mode: vertical-lr; direction: rtl; grid: subgrid / 50px;
    //                  row-gap: 10%; grid-area: span 2 / span 2; }
    //   span (hl) -> width = 200 - 15 = 185px, height = 50px, y = 3 + 400 - 50 = 353px (rel y = 350px)!
    {
        let sp_s = Style.default();
        sp_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
        const span_leaf = try tree.newLeaf(sp_s);

        let sg_cols: [1]TrackSizingFunction = [TrackSizingFunction.length(50.0)];
        let sg_s = Style.default();
        sg_s.display = .Grid;
        sg_s.writing_mode = .VerticalLr;
        sg_s.direction = .Rtl;
        sg_s.grid_subgrid_logical_axes = true;
        sg_s.grid_subgrid_rows = true;
        sg_s.grid_subgrid_row_gap_inherit = false;
        sg_s.gap.height = LengthPercentage.percent(0.10);
        sg_s.grid_template_columns = &sg_cols;
        sg_s.justify_content = .Stretch;
        sg_s.align_content = .Stretch;
        sg_s.grid_column = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        sg_s.grid_row = Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.span(2) };
        let sg_ch: [1]u32 = [span_leaf];
        const sg = try tree.newWithChildren(sg_s, &sg_ch);

        let p_cols: [2]TrackSizingFunction = [TrackSizingFunction.length(200.0), TrackSizingFunction.auto()];
        let p_rows: [2]TrackSizingFunction = [TrackSizingFunction.length(100.0), TrackSizingFunction.auto()];
        let gs = Style.default();
        gs.display = .Grid;
        gs.border = g_bdr;
        gs.size = Size<Dimension>{ width: Dimension.length(306.0), height: Dimension.length(406.0) };
        gs.grid_template_columns = &p_cols;
        gs.grid_template_rows = &p_rows;
        let g_ch: [1]u32 = [sg];
        const root = try tree.newWithChildren(gs, &g_ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.maxContent() }
        );
        const sgl = try tree.layout(sg);
        const sl = try tree.layout(span_leaf);
        try std.testing.expectApproxEqAbs(@as(f32, 3.0), sgl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 350.0), sl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 353.0), sgl.location.y + sl.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 185.0), sl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), sl.size.height, 0.01);
    }
}

pub fn main(): !void {
    try testSingleAndDualAxisSubgridWithMbp();
    try testNestedTwoLevelSubgrid();
    try testInheritedNamedLinesAndAutoFillRepeat();
    try testSubgridClampingAndAreas();
    try testOrthogonalWritingModeSubgrid();
    try testSubgridCrossBoundaryBaseline();
    try testSubgridRepeat100PerformanceAndAutoFit();
    try testSubgridStandaloneAxisSizingAndAutoTrack002();
    try testSubgridLineNamesDeduplicationAreasAndInvalid();
    try testSubgridGapVariationsAbsPosDeficitAndBaselineOrder();
    try testSubgridLastThreeParityCases();
    try testRowSubgridStandaloneColMinMaxWrapping();
    try testSubgridRepeatAutoFill001MissingLine();
    try testSubgridContainmentRules();
    try testSubgridRegressionGuards();
    try testSubgridStretchAlwaysIgnoresSizeAndBaseline();
    try testSubgridNestedGapHalfDiffAndOrtho004();
    try testSubgridLineNames010Case12PerAxisArea();
    try testSubgridAutoTrackSizing002NoDoubleMargin();
    try testSubgridLineNames010Case10BareIdentPriority();
    try testSubgridAutoTrackSizing002BaselineAlignment();
    try testSubgridGridGap008And009VlrRtl();
    std.debug.print("testTaffySubgrid: ALL 22 SUITES PASSED\n", .{});
}

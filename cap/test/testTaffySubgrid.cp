// Comprehensive unit tests for native CSS Grid Level 2 Subgrid in @cap/taffy:
// 1. Single-axis (columns / rows) & dual-axis subgrid track sharing + reverse auto-track expansion + MBP & custom gap
// 2. Two-level nested subgrid (Outer Grid -> Middle Subgrid -> Inner Subgrid) with accumulated MBP
// 3. Inherited named grid lines + subgrid own named lines + repeat(auto-fill, [a] [b]) + negative lines + span <name>
// 4. Out-of-bounds placement clamping & clamped grid-template-areas (CSS Grid L2 §2.2 / WPT line-names-013)
// 5. Orthogonal writing-mode subgrid axis mapping (horizontal <-> vertical-lr / vertical-rl & 3-level nesting)
// 6. Cross-subgrid baseline alignment with subgrid border/padding/margin injection
const std = @import("std");
import {
    AlignItems,
    AlignSelf,
    AvailableSpace,
    Dimension,
    Direction,
    Display,
    GridPlacement,
    LeafMeasureOutput,
    LengthPercentage,
    LengthPercentageAuto,
    Line,
    MeasureContext,
    NamedGridLine,
    NodeId,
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
                last_baseline_y: sp.fb_y,
            };
        }
    }
    return LeafMeasureOutput{};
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

pub fn main(): !void {
    try testSingleAndDualAxisSubgridWithMbp();
    try testNestedTwoLevelSubgrid();
    try testInheritedNamedLinesAndAutoFillRepeat();
    try testSubgridClampingAndAreas();
    try testOrthogonalWritingModeSubgrid();
    try testSubgridCrossBoundaryBaseline();
    std.debug.print("testTaffySubgrid: ALL 6 SUITES PASSED\n", .{});
}

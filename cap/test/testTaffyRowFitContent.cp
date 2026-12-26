// Unit tests for CSS Grid `grid-template-rows: fit-content()` parity (WPT grid-template-rows-fit-content-001):
// 1. fit-content(0px) single & double track (min-content floor overrides 0px clamp)
// 2. fit-content(40px) single & double track (spanning item & single+spanning item)
// 3. fit-content(40px) + max-content & min-content + fit-content(40px)
// 4. min-content + fit-content(30px) + max-content (span-1 min-content row probe + isMaxContentMaxTrack)
// 5. span-2 multi-item batched distribution (max-content + fit-content(110px) & fit-content(110px) + min-content)
// 6. Wrapping item with horizontal margins inside fit-content(0px) row track (avail_width margin subtraction)
const std = @import("std");
import {
    AlignContent,
    AlignItems,
    AlignSelf,
    AvailableSpace,
    Dimension,
    Display,
    GridPlacement,
    JustifyContent,
    LengthPercentage,
    LengthPercentageAuto,
    Line,
    MeasureContext,
    NodeId,
    Position,
    Size,
    Style,
    TaffyTree,
    TrackSizingFunction,
    WritingMode,
} from "../../packages/taffy/src/index.cp";

// Encodes (min_h, max_h) in MeasureContext.user_data for vertical-lr inline items:
//   min_h = (user_data >> 16) & 0xFFFF
//   max_h = user_data & 0xFFFF
fn encodeMinMax(min_h: usize, max_h: usize): MeasureContext {
    return MeasureContext.fromId((min_h << 16) | max_h);
}

fn verticalItemMeasure(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): Size<f32> {
    * = avail_width;
    * = node_id;
    const raw: usize = if (c := context) c.user_data else 0;
    const min_h: f32 = ((raw >> 16) & 0xFFFF) as f32;
    const max_h: f32 = (raw & 0xFFFF) as f32;
    let out_h: f32 = max_h;
    if (kh := known_height) {
        out_h = kh;
    } else if (avail_height.isMinContent()) {
        out_h = min_h;
    } else if (avail_height.isMaxContent()) {
        out_h = max_h;
    } else if (ah := avail_height.intoOption()) {
        out_h = if (ah < min_h) min_h else if (ah > max_h) max_h else ah;
    }
    return Size<f32>{
        width: known_width orelse 10.0,
        height: out_h,
    };
}

// Horizontal wrapping item: 8 chars * 10px = 80px unwrapped, 20px line height.
// At avail_width = 60px -> 6 chars/line -> 2 lines -> 40px height.
// At avail_width = 100px -> 10 chars/line -> 1 line -> 20px height.
fn wrappingItemMeasure(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): Size<f32> {
    * = avail_height;
    * = node_id;
    const chars: usize = if (c := context) c.user_data else 8;
    const char_w: f32 = 10.0;
    const line_h: f32 = 20.0;
    const single_w: f32 = (chars as f32) * char_w;
    let max_w: f32 = single_w;
    if (kw := known_width) {
        max_w = kw;
    } else if (aw := avail_width.intoOption()) {
        max_w = aw;
    }
    let cpl: usize = (max_w / char_w) as usize;
    if (cpl < 1) {
        cpl = 1;
    }
    const lines: usize = (chars + cpl - 1) / cpl;
    const out_w: f32 = if (lines == 1) single_w else ((cpl as f32) * char_w);
    const out_h: f32 = (lines as f32) * line_h;
    return Size<f32>{
        width: known_width orelse out_w,
        height: known_height orelse out_h,
    };
}

fn makeRowProbe(tree: *TaffyTree, row_start: i16, row_end: i16): !NodeId {
    let s = Style.default();
    s.position = .Absolute;
    s.inset.left = LengthPercentageAuto.length(0.0);
    s.inset.top = LengthPercentageAuto.length(0.0);
    s.inset.bottom = LengthPercentageAuto.length(0.0);
    s.size.width = Dimension.length(5.0);
    s.grid_row = Line<GridPlacement>{
        start: GridPlacement.line(row_start),
        end: GridPlacement.line(row_end),
    };
    return tree.newLeaf(s);
}

fn makeGridStyle(rows: []const TrackSizingFunction): Style {
    let s = Style.default();
    s.display = .Grid;
    s.justify_content = .Start;
    s.align_content = .Start;
    s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(100.0) };
    s.gap.height = LengthPercentage.length(5.0);
    s.grid_template_rows = rows;
    return s;
}

fn makeGridItem(tree: *TaffyTree, row_start: i16, row_end: i16, col_start: i16, min_h: usize, max_h: usize): !NodeId {
    let s = Style.default();
    s.grid_row = Line<GridPlacement>{
        start: GridPlacement.line(row_start),
        end: GridPlacement.line(row_end),
    };
    s.grid_column = Line<GridPlacement>{
        start: GridPlacement.line(col_start),
        end: GridPlacement.auto(),
    };
    return tree.newLeafWithContext(s, encodeMinMax(min_h, max_h));
}

// ----------------------------------------------------------------------------
// Suite 1: fit-content(0px) single & double track
// ----------------------------------------------------------------------------
fn testFitContentZero(): !void {
    // 1a. grid-template-rows: fit-content(0px); item "XXX" (30/30) -> 30px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeGridItem(&tree, 1, 2, 1, 30, 30);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const rows: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(0.0)];
        let ch: [2]NodeId = [item, p1];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.size.height, 0.01);
    }

    // 1b. grid-template-rows: repeat(2, fit-content(0px)); item "XXX" (row 1) + spanningItem "XXX" (1/-1) -> 30px 0px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeGridItem(&tree, 1, 2, 1, 30, 30);
        const span_item = try makeGridItem(&tree, 1, 3, 2, 30, 30);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(0.0),
            TrackSizingFunction.fitContentPx(0.0),
        ];
        let ch: [4]NodeId = [item, span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 2: fit-content(40px) single & double track
// ----------------------------------------------------------------------------
fn testFitContent40(): !void {
    // 2a. fit-content(40px), item "XXX XXX" (min=30, max=70) -> 40px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeGridItem(&tree, 1, 2, 1, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const rows: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(40.0)];
        let ch: [2]NodeId = [item, p1];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.size.height, 0.01);
    }

    // 2b. repeat(2, fit-content(40px)), spanningItem "XXX XXX" (min=30, max=70) -> 32.5px 32.5px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const span_item = try makeGridItem(&tree, 1, 3, 2, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(40.0),
            TrackSizingFunction.fitContentPx(40.0),
        ];
        let ch: [3]NodeId = [span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 32.5), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 32.5), l2.size.height, 0.01);
    }

    // 2c. repeat(2, fit-content(40px)), item "XXX XXX" (row 1) + spanningItem "XXX XXX" (1/3) -> 40px 25px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeGridItem(&tree, 1, 2, 1, 30, 70);
        const span_item = try makeGridItem(&tree, 1, 3, 2, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(40.0),
            TrackSizingFunction.fitContentPx(40.0),
        ];
        let ch: [4]NodeId = [item, span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 25.0), l2.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 3: fit-content(40px) + max-content & min-content + fit-content(40px)
// ----------------------------------------------------------------------------
fn testFitContentWithMaxAndMinContent(): !void {
    // 3a. fit-content(40px) max-content; spanningItem "XXX XX XXX" (min=30, max=100) -> 12.5px 82.5px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const span_item = try makeGridItem(&tree, 1, 3, 2, 30, 100);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(40.0),
            TrackSizingFunction.maxContent(),
        ];
        let ch: [3]NodeId = [span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 12.5), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 82.5), l2.size.height, 0.01);
    }

    // 3b. min-content fit-content(40px); spanningItem "XXX XX XXX" (min=30, max=100) -> 12.5px 40px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const span_item = try makeGridItem(&tree, 1, 3, 2, 30, 100);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.minContent(),
            TrackSizingFunction.fitContentPx(40.0),
        ];
        let ch: [3]NodeId = [span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 12.5), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l2.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 4: min-content + fit-content(30px) + max-content (span-1 min-content)
// ----------------------------------------------------------------------------
fn testMinContentSingleTrackAndThreeTrackSpan(): !void {
    // min-content fit-content(30px) max-content;
    // item in row 1: "XXX XX" (min=30, max=60); spanningItem (1/4): "XXX XX XXX" (min=30, max=100)
    // Expected: 30px 0px 60px
    let tree = TaffyTree.init();
    defer tree.deinit();
    const item = try makeGridItem(&tree, 1, 2, 1, 30, 60);
    const span_item = try makeGridItem(&tree, 1, 4, 2, 30, 100);
    const p1 = try makeRowProbe(&tree, 1, 2);
    const p2 = try makeRowProbe(&tree, 2, 3);
    const p3 = try makeRowProbe(&tree, 3, 4);
    const rows: [3]TrackSizingFunction = [
        TrackSizingFunction.minContent(),
        TrackSizingFunction.fitContentPx(30.0),
        TrackSizingFunction.maxContent(),
    ];
    let ch: [5]NodeId = [item, span_item, p1, p2, p3];
    const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
    try tree.computeLayoutWithMeasure(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
        verticalItemMeasure,
        null
    );
    const l1 = try tree.layout(p1);
    const l2 = try tree.layout(p2);
    const l3 = try tree.layout(p3);
    try std.testing.expectApproxEqAbs(@as(f32, 30.0), l1.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l3.size.height, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 5: span-2 multi-item batched distribution
// ----------------------------------------------------------------------------
fn testSpanTwoMultiItemBatch(): !void {
    // 5a. max-content fit-content(110px);
    // spanningItem 1 (col 1): "XX XX XX XX" (min=20, max=110)
    // spanningItem 2 (col 2): "XXX XXX"     (min=30, max=70)
    // Expected: 92.5px 12.5px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const s1 = try makeGridItem(&tree, 1, 3, 1, 20, 110);
        const s2 = try makeGridItem(&tree, 1, 3, 2, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.maxContent(),
            TrackSizingFunction.fitContentPx(110.0),
        ];
        let ch: [4]NodeId = [s1, s2, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 92.5), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 12.5), l2.size.height, 0.01);
    }

    // 5b. fit-content(110px) min-content;
    // Same two spanning items (min=20/max=110, min=30/max=70) inside 100px container -> 82.5px 12.5px
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const s1 = try makeGridItem(&tree, 1, 3, 1, 20, 110);
        const s2 = try makeGridItem(&tree, 1, 3, 2, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(110.0),
            TrackSizingFunction.minContent(),
        ];
        let ch: [4]NodeId = [s1, s2, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            verticalItemMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        try std.testing.expectApproxEqAbs(@as(f32, 82.5), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 12.5), l2.size.height, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 6: Wrapping item with horizontal margins inside fit-content(0px) row
// ----------------------------------------------------------------------------
fn testWrappingItemHorizontalMarginInFitContentRow(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 100px wide column, item has margin-left: 20px, margin-right: 20px -> avail_width = 60px!
    // 8 chars * 10px = 80px -> at 60px wraps to 2 lines (40px height); at 100px would be 1 line (20px).
    // Row track is fit-content(0px), so its height equals min_c_h (must be 40px, not 20px!).
    let item_s = Style.default();
    item_s.justify_self = .Start;
    item_s.margin.left = LengthPercentageAuto.length(20.0);
    item_s.margin.right = LengthPercentageAuto.length(20.0);
    const item = try tree.newLeafWithContext(item_s, MeasureContext.fromId(8));
    const p1 = try makeRowProbe(&tree, 1, 2);

    let root_s = Style.default();
    root_s.display = .Grid;
    root_s.align_content = .Start;
    root_s.size = Size<Dimension>{ width: Dimension.length(100.0), height: Dimension.length(100.0) };
    const cols: [1]TrackSizingFunction = [TrackSizingFunction.length(100.0)];
    const rows: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(0.0)];
    root_s.grid_template_columns = cols[0..];
    root_s.grid_template_rows = rows[0..];
    let ch: [2]NodeId = [item, p1];
    const root = try tree.newWithChildren(root_s, &ch);

    try tree.computeLayoutWithMeasure(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(100.0), height: AvailableSpace.definite(100.0) },
        wrappingItemMeasure,
        null
    );
    const l1 = try tree.layout(p1);
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.size.height, 0.01);
}

// Regression test for WPT grid-fit-content-tracks-dont-stretch-001 (.grid 4/10/16/22/28/34):
// Constrained 20x10 container with fit-content(200px) / fit-content(100px) MUST stay at
// min-content 100x75 (never expand to 200x50) under normal/stretch/start; unconstrained 400x200
// expands to 200x50 (clamped at 200px, never stretched to 400px).
fn ahemWordsMeasure(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): Size<f32> {
    * = avail_height;
    * = node_id;
    * = context;
    let w: f32 = 325.0;
    if (kw := known_width) {
        w = kw;
    } else if (avail_width.isMinContent()) {
        w = 100.0;
    } else if (avail_width.isMaxContent()) {
        w = 325.0;
    } else if (aw := avail_width.intoOption()) {
        w = if (aw < 100.0) 100.0 else if (aw > 325.0) 325.0 else aw;
    }
    const h: f32 = known_height orelse (if (w >= 325.0) @as(f32, 25.0) else if (w >= 200.0) @as(f32, 50.0) else @as(f32, 75.0));
    return Size<f32>{ width: w, height: h };
}

fn testFitContentTracksDontStretchConstrainedAndUnconstrained(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    const jc_modes: [3]JustifyContent? = [null, .Stretch, .Start];
    const ac_modes: [3]AlignContent? = [null, .Stretch, .Start];
    let mi: usize = 0;
    while (mi < 3) : (mi += 1) {
        // Constrained 20x10 container -> child must stay at min-content 100x75
        const c1 = try tree.newLeafWithContext(Style.default(), MeasureContext.fromId(1));
        const cols: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(200.0)];
        const rows: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(100.0)];
        let gs1 = Style.default();
        gs1.display = .Grid;
        gs1.size = Size<Dimension>{ width: Dimension.length(20.0), height: Dimension.length(10.0) };
        gs1.justify_content = jc_modes[mi];
        gs1.align_content = ac_modes[mi];
        gs1.grid_template_columns = cols[0..];
        gs1.grid_template_rows = rows[0..];
        let g1_ch: [1]NodeId = [c1];
        const g1 = try tree.newWithChildren(gs1, &g1_ch);
        try tree.computeLayoutWithMeasure(
            g1,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.definite(600.0) },
            ahemWordsMeasure,
            null
        );
        const l1 = try tree.layout(c1);
        try std.testing.expectApproxEqAbs(@as(f32, 100.0), l1.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 75.0), l1.size.height, 0.01);

        // Unconstrained 400x200 container -> child expands up to fit-content limit 200x50 (never 400x200)
        const c2 = try tree.newLeafWithContext(Style.default(), MeasureContext.fromId(1));
        let gs2 = gs1;
        gs2.size = Size<Dimension>{ width: Dimension.length(400.0), height: Dimension.length(200.0) };
        let g2_ch: [1]NodeId = [c2];
        const g2 = try tree.newWithChildren(gs2, &g2_ch);
        try tree.computeLayoutWithMeasure(
            g2,
            Size<AvailableSpace>{ width: AvailableSpace.definite(800.0), height: AvailableSpace.definite(600.0) },
            ahemWordsMeasure,
            null
        );
        const l2 = try tree.layout(c2);
        try std.testing.expectApproxEqAbs(@as(f32, 200.0), l2.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 50.0), l2.size.height, 0.01);
    }
}

// Orthogonal vertical-lr wrapping item for Suite 8:
// Encodes (min_h, max_h) in MeasureContext.user_data.
// Under definite avail_height < max_h, wraps into 2 vertical columns (width = 20px);
// under max-content or avail_height >= max_h, fits in 1 vertical column (width = 10px).
fn orthoVerticalWrapMeasure(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
): Size<f32> {
    * = avail_width;
    * = node_id;
    const raw: usize = if (c := context) c.user_data else 0;
    const min_h: f32 = ((raw >> 16) & 0xFFFF) as f32;
    const max_h: f32 = (raw & 0xFFFF) as f32;
    let out_h: f32 = max_h;
    let out_w: f32 = 10.0;
    if (kh := known_height) {
        out_h = kh;
        out_w = if (kh < max_h) 20.0 else 10.0;
    } else if (avail_height.isMinContent()) {
        out_h = min_h;
        out_w = if (min_h < max_h) 20.0 else 10.0;
    } else if (avail_height.isMaxContent()) {
        out_h = max_h;
        out_w = 10.0;
    } else if (ah := avail_height.intoOption()) {
        out_h = if (ah < min_h) min_h else if (ah > max_h) max_h else ah;
        out_w = if (ah < max_h) 20.0 else 10.0;
    }
    return Size<f32>{
        width: known_width orelse out_w,
        height: out_h,
    };
}

fn makeOrthoGridItem(tree: *TaffyTree, row_start: i16, row_end: i16, col_start: i16, min_h: usize, max_h: usize): !NodeId {
    let s = Style.default();
    s.writing_mode = .VerticalLr;
    s.grid_row = Line<GridPlacement>{
        start: GridPlacement.line(row_start),
        end: GridPlacement.line(row_end),
    };
    s.grid_column = Line<GridPlacement>{
        start: GridPlacement.line(col_start),
        end: GridPlacement.auto(),
    };
    return tree.newLeafWithContext(s, encodeMinMax(min_h, max_h));
}

// ----------------------------------------------------------------------------
// Suite 8: Orthogonal items in fit-content() / auto row tracks (CSS Grid §11.1 Step 3 & needs_min_row_probe)
// ----------------------------------------------------------------------------
fn testOrthogonalStep3AndAutoRowProbe(): !void {
    // 8a. Single fit-content(40px) row + implicit auto column:
    // Orthogonal vertical-lr item (min_h=30, max_h=70) wraps to 2 columns (20px wide)
    // once Step 5 resolves the row track to 40px and Step 3 re-runs column track sizing.
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeOrthoGridItem(&tree, 1, 2, 1, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const rows: [1]TrackSizingFunction = [TrackSizingFunction.fitContentPx(40.0)];
        let ch: [2]NodeId = [item, p1];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            orthoVerticalWrapMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const li = try tree.layout(item);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), li.size.width, 0.01);
    }

    // 8b. repeat(2, fit-content(40px)) with 5px row gap:
    // Row 1 = 40px, Row 2 = 25px -> span(1..3) = 40 + 5 + 25 = 70px.
    // Item 1 (row 1, area_h=40px < 70px) wraps to 20px width;
    // Item 2 (row 1/3, area_h=70px >= 70px) stays 10px width.
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const item = try makeOrthoGridItem(&tree, 1, 2, 1, 30, 70);
        const span_item = try makeOrthoGridItem(&tree, 1, 3, 2, 30, 70);
        const p1 = try makeRowProbe(&tree, 1, 2);
        const p2 = try makeRowProbe(&tree, 2, 3);
        const rows: [2]TrackSizingFunction = [
            TrackSizingFunction.fitContentPx(40.0),
            TrackSizingFunction.fitContentPx(40.0),
        ];
        let ch: [4]NodeId = [item, span_item, p1, p2];
        const root = try tree.newWithChildren(makeGridStyle(rows[0..]), &ch);
        try tree.computeLayoutWithMeasure(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            orthoVerticalWrapMeasure,
            null
        );
        const l1 = try tree.layout(p1);
        const l2 = try tree.layout(p2);
        const li1 = try tree.layout(item);
        const li2 = try tree.layout(span_item);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), l1.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 25.0), l2.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), li1.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), li2.size.width, 0.01);
    }

    // 8c. needs_min_row_probe for orthogonal items spanning .Auto row tracks:
    // `auto fit-content(110px) auto` MUST match `auto auto auto` (30px, 30px, 30px inside 100px container with 2x5px gaps).
    {
        let tree = TaffyTree.init();
        defer tree.deinit();
        const s1a = try makeOrthoGridItem(&tree, 1, 4, 1, 20, 110);
        const s2a = try makeOrthoGridItem(&tree, 1, 4, 2, 30, 70);
        const p1a = try makeRowProbe(&tree, 1, 2);
        const p2a = try makeRowProbe(&tree, 2, 3);
        const p3a = try makeRowProbe(&tree, 3, 4);
        const rows_fc: [3]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.fitContentPx(110.0),
            TrackSizingFunction.auto(),
        ];
        let ch_fc: [5]NodeId = [s1a, s2a, p1a, p2a, p3a];
        const root_fc = try tree.newWithChildren(makeGridStyle(rows_fc[0..]), &ch_fc);
        try tree.computeLayoutWithMeasure(
            root_fc,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            orthoVerticalWrapMeasure,
            null
        );

        const s1b = try makeOrthoGridItem(&tree, 1, 4, 1, 20, 110);
        const s2b = try makeOrthoGridItem(&tree, 1, 4, 2, 30, 70);
        const p1b = try makeRowProbe(&tree, 1, 2);
        const p2b = try makeRowProbe(&tree, 2, 3);
        const p3b = try makeRowProbe(&tree, 3, 4);
        const rows_auto: [3]TrackSizingFunction = [
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
            TrackSizingFunction.auto(),
        ];
        let ch_auto: [5]NodeId = [s1b, s2b, p1b, p2b, p3b];
        const root_auto = try tree.newWithChildren(makeGridStyle(rows_auto[0..]), &ch_auto);
        try tree.computeLayoutWithMeasure(
            root_auto,
            Size<AvailableSpace>{ width: AvailableSpace.definite(40.0), height: AvailableSpace.definite(100.0) },
            orthoVerticalWrapMeasure,
            null
        );

        const r1a = try tree.layout(p1a);
        const r2a = try tree.layout(p2a);
        const r3a = try tree.layout(p3a);
        const r1b = try tree.layout(p1b);
        const r2b = try tree.layout(p2b);
        const r3b = try tree.layout(p3b);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), r1a.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), r2a.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 30.0), r3a.size.height, 0.01);
        try std.testing.expectApproxEqAbs(r1a.size.height, r1b.size.height, 0.01);
        try std.testing.expectApproxEqAbs(r2a.size.height, r2b.size.height, 0.01);
        try std.testing.expectApproxEqAbs(r3a.size.height, r3b.size.height, 0.01);
        // Step 3 re-run: s1a (max_h=110 > area_h=100) wraps to 20px width; s2a (max_h=70 <= 100) stays 10px
        const ls1a = try tree.layout(s1a);
        const ls2a = try tree.layout(s2a);
        try std.testing.expectApproxEqAbs(@as(f32, 20.0), ls1a.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 10.0), ls2a.size.width, 0.01);
    }
}

pub fn main(): !void {
    try testFitContentZero();
    try testFitContent40();
    try testFitContentWithMaxAndMinContent();
    try testMinContentSingleTrackAndThreeTrackSpan();
    try testSpanTwoMultiItemBatch();
    try testWrappingItemHorizontalMarginInFitContentRow();
    try testFitContentTracksDontStretchConstrainedAndUnconstrained();
    try testOrthogonalStep3AndAutoRowProbe();
    std.debug.print("testTaffyRowFitContent: ALL 8 SUITES PASSED\n", .{});
}

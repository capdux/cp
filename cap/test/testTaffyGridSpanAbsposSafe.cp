// Unit tests for Kitesurf/Taffy CSS Grid & Abspos spec fixes:
// 1. 5d4577b (CSS Grid §12.5.1): spanning item overflow distributes to non-affected spanned tracks
//    before growing affected tracks past their growth limits.
// 2. 40a035a (CSS Grid §12.5 step 2): zero-contribution span-1 items still set intrinsic track
//    growth limits (distinguishing "no item" from "zero contribution").
// 3. 6e6b2d5 (CSS Align 3 §4.4.1.2): abspos `safe` and default overflow alignment are bounded by
//    the union of the IMCB and the original containing block (grid padding box).

import {
    AlignSelf,
    AlignmentSafety,
    AvailableSpace,
    BoxSizing,
    Dimension,
    Display,
    FlexDirection,
    FlexWrap,
    GridPlacement,
    LengthPercentage,
    LengthPercentageAuto,
    Line,
    MeasureContext,
    NodeId,
    Position,
    Rect,
    Size,
    Style,
    TaffyTree,
    TrackSizingFunction,
} from "../../packages/taffy/src/index.cp";

pub err TestErr {
    AssertFailed,
}

fn absDiff(a: f32, b: f32): f32 {
    const d = a - b;
    return if (d < 0.0) -d else d;
}

fn expectApprox(actual: f32, expected: f32, label: string)! {
    if (absDiff(actual, expected) > 0.01) {
        std.debug.print("FAIL: {s} actual={d:.2} expected={d:.2}\n", .{ label, actual, expected });
        return TestErr.AssertFailed;
    }
}

fn encodeMinMaxH(min_h: usize, max_h: usize): MeasureContext {
    return MeasureContext.fromId((min_h << 16) | max_h);
}

fn heightMeasure(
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

fn makeColProbe(tree: *TaffyTree, col_start: i16, col_end: i16): NodeId! {
    return tree.newLeaf(Style{
        position: .Absolute,
        inset: Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(0.0),
            right: LengthPercentageAuto.length(0.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        },
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(col_start),
            end: GridPlacement.line(col_end),
        },
    });
}

fn makeRowProbe(tree: *TaffyTree, row_start: i16, row_end: i16): NodeId! {
    return tree.newLeaf(Style{
        position: .Absolute,
        inset: Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(0.0),
            right: LengthPercentageAuto.length(0.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        },
        grid_row: Line<GridPlacement>{
            start: GridPlacement.line(row_start),
            end: GridPlacement.line(row_end),
        },
    });
}

// Fix 1 (5d4577b): Kitesurf `spanning_item_overflows_capped_tracks_into_other_spanned_tracks`
// `grid-template-columns: min-content minmax(max-content, 30px); width: 300px;`
// Spanning flex-wrap item with 40px + 50px children -> min-content=50, max-content=90.
// Affected max-content track hits 30px limit; remaining overflow goes to col 1 -> [60, 30].
fn testSpanningItemOverflowsCappedTracksIntoOtherSpannedTracks()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    const child_a = tree.newLeaf(Style{
        size: Size<Dimension>{
            width: Dimension.length(40.0),
            height: Dimension.length(10.0),
        },
    })?;
    const child_b = tree.newLeaf(Style{
        size: Size<Dimension>{
            width: Dimension.length(50.0),
            height: Dimension.length(10.0),
        },
    })?;
    let flex_children: [2]NodeId = [child_a, child_b];
    const item = tree.newWithChildren(
        Style{
            display: .Flex,
            flex_direction: .Row,
            flex_wrap: .Wrap,
            grid_column: Line<GridPlacement>{
                start: GridPlacement.line(1),
                end: GridPlacement.span(2),
            },
        },
        flex_children[0..]
    )?;

    const p1 = makeColProbe(*tree, 1, 2)?;
    const p2 = makeColProbe(*tree, 2, 3)?;

    const cols: [2]TrackSizingFunction = [
        TrackSizingFunction.minContent(),
        TrackSizingFunction.minmax(TrackSizingFunction.maxContent(), TrackSizingFunction.length(30.0)),
    ];
    let grid_children: [3]NodeId = [item, p1, p2];
    const grid = tree.newWithChildren(
        Style{
            display: .Grid,
            size: Size<Dimension>{
                width: Dimension.length(300.0),
                height: Dimension.auto(),
            },
            grid_template_columns: cols[0..],
        },
        grid_children[0..]
    )?;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.maxContent(),
    })?;

    const l1 = tree.layout(p1)?;
    const l2 = tree.layout(p2)?;
    const l_item = tree.layout(item)?;
    expectApprox(l1.size.width, 60.0, "5d4577b col1")?;
    expectApprox(l2.size.width, 30.0, "5d4577b col2")?;
    expectApprox(l_item.size.width, 90.0, "5d4577b item width")?;
}

// Fix 1 (5d4577b) symmetric row axis verification
fn testSpanningItemOverflowsCappedRowsIntoOtherSpannedRows()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    const item = tree.newLeafWithContext(
        Style{
            grid_row: Line<GridPlacement>{
                start: GridPlacement.line(1),
                end: GridPlacement.span(2),
            },
        },
        encodeMinMaxH(50, 90)
    )?;
    const r1 = makeRowProbe(*tree, 1, 2)?;
    const r2 = makeRowProbe(*tree, 2, 3)?;

    const rows: [2]TrackSizingFunction = [
        TrackSizingFunction.minContent(),
        TrackSizingFunction.minmax(TrackSizingFunction.maxContent(), TrackSizingFunction.length(30.0)),
    ];
    let grid_children: [3]NodeId = [item, r1, r2];
    const grid = tree.newWithChildren(
        Style{
            display: .Grid,
            size: Size<Dimension>{
                width: Dimension.length(100.0),
                height: Dimension.length(300.0),
            },
            grid_template_rows: rows[0..],
        },
        grid_children[0..]
    )?;

    tree.computeLayoutWithMeasure(
        grid,
        Size<AvailableSpace>{
            width: AvailableSpace.definite(100.0),
            height: AvailableSpace.definite(300.0),
        },
        heightMeasure,
        null
    )?;

    const lr1 = tree.layout(r1)?;
    const lr2 = tree.layout(r2)?;
    expectApprox(lr1.size.height, 60.0, "5d4577b row1")?;
    expectApprox(lr2.size.height, 30.0, "5d4577b row2")?;
}

// Fix 2 (40a035a): Kitesurf `empty_item_caps_its_track_for_later_spanning_items`
// `grid-template-columns: min-content minmax(20px, min-content); width: 300px;`
// `.span`: grid-column 1 / span 2, width 40px, height 10px
// `.empty`: grid-column 1, grid-row 2 (0px contribution -> caps col 1 growth limit at 0)
// Result: [0, 40]. Also verify without `.empty`, col 1 stays unlimited -> [20, 20].
fn testEmptyItemCapsTrackForLaterSpanningItems()! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Case A: with empty span-1 item in col 1
    const span_item = tree.newLeaf(Style{
        size: Size<Dimension>{
            width: Dimension.length(40.0),
            height: Dimension.length(10.0),
        },
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.span(2),
        },
    })?;
    const empty_item = tree.newLeaf(Style{
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.auto(),
        },
        grid_row: Line<GridPlacement>{
            start: GridPlacement.line(2),
            end: GridPlacement.auto(),
        },
    })?;
    const p1 = makeColProbe(*tree, 1, 2)?;
    const p2 = makeColProbe(*tree, 2, 3)?;

    const cols: [2]TrackSizingFunction = [
        TrackSizingFunction.minContent(),
        TrackSizingFunction.minmax(TrackSizingFunction.length(20.0), TrackSizingFunction.minContent()),
    ];
    let children_a: [4]NodeId = [span_item, empty_item, p1, p2];
    const grid_a = tree.newWithChildren(
        Style{
            display: .Grid,
            size: Size<Dimension>{
                width: Dimension.length(300.0),
                height: Dimension.auto(),
            },
            grid_template_columns: cols[0..],
        },
        children_a[0..]
    )?;

    tree.computeLayout(grid_a, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.maxContent(),
    })?;

    const la1 = tree.layout(p1)?;
    const la2 = tree.layout(p2)?;
    expectApprox(la1.size.width, 0.0, "40a035a col1 with empty")?;
    expectApprox(la2.size.width, 40.0, "40a035a col2 with empty")?;

    // Case B: control without empty item -> col 1 remains unlimited -> [20, 20]
    const span_item_b = tree.newLeaf(Style{
        size: Size<Dimension>{
            width: Dimension.length(40.0),
            height: Dimension.length(10.0),
        },
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.span(2),
        },
    })?;
    const pb1 = makeColProbe(*tree, 1, 2)?;
    const pb2 = makeColProbe(*tree, 2, 3)?;
    let children_b: [3]NodeId = [span_item_b, pb1, pb2];
    const grid_b = tree.newWithChildren(
        Style{
            display: .Grid,
            size: Size<Dimension>{
                width: Dimension.length(300.0),
                height: Dimension.auto(),
            },
            grid_template_columns: cols[0..],
        },
        children_b[0..]
    )?;

    tree.computeLayout(grid_b, Size<AvailableSpace>{
        width: AvailableSpace.definite(300.0),
        height: AvailableSpace.maxContent(),
    })?;

    const lb1 = tree.layout(pb1)?;
    const lb2 = tree.layout(pb2)?;
    expectApprox(lb1.size.width, 20.0, "40a035a control col1")?;
    expectApprox(lb2.size.width, 20.0, "40a035a control col2")?;

    // Case C: symmetric row axis with empty span-1 item in row 1 -> [0, 40]
    const span_row = tree.newLeaf(Style{
        size: Size<Dimension>{
            width: Dimension.length(10.0),
            height: Dimension.length(40.0),
        },
        grid_row: Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.span(2),
        },
    })?;
    const empty_row = tree.newLeaf(Style{
        grid_row: Line<GridPlacement>{
            start: GridPlacement.line(1),
            end: GridPlacement.auto(),
        },
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(2),
            end: GridPlacement.auto(),
        },
    })?;
    const pr1 = makeRowProbe(*tree, 1, 2)?;
    const pr2 = makeRowProbe(*tree, 2, 3)?;
    let children_c: [4]NodeId = [span_row, empty_row, pr1, pr2];
    const grid_c = tree.newWithChildren(
        Style{
            display: .Grid,
            size: Size<Dimension>{
                width: Dimension.length(100.0),
                height: Dimension.length(300.0),
            },
            grid_template_rows: cols[0..],
        },
        children_c[0..]
    )?;

    tree.computeLayout(grid_c, Size<AvailableSpace>{
        width: AvailableSpace.definite(100.0),
        height: AvailableSpace.definite(300.0),
    })?;

    const lr1 = tree.layout(pr1)?;
    const lr2 = tree.layout(pr2)?;
    expectApprox(lr1.size.height, 0.0, "40a035a row1 with empty")?;
    expectApprox(lr2.size.height, 40.0, "40a035a row2 with empty")?;
}

fn runSafeGridCase(
    w: f32,
    h: f32,
    with_zero_insets: bool,
    j_safety: AlignmentSafety,
    a_safety: AlignmentSafety,
    exp_x: f32,
    exp_y: f32,
    label: string
)! {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // A 20px by 14px grid area at (4, 6) inside a 32px by 29px padding box at (1, 1).
    const ins = if (with_zero_insets)
        Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.length(0.0),
            right: LengthPercentageAuto.length(0.0),
            top: LengthPercentageAuto.length(0.0),
            bottom: LengthPercentageAuto.length(0.0),
        }
    else
        Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.auto(),
            right: LengthPercentageAuto.auto(),
            top: LengthPercentageAuto.auto(),
            bottom: LengthPercentageAuto.auto(),
        };

    const target = tree.newLeaf(Style{
        position: .Absolute,
        inset: ins,
        size: Size<Dimension>{
            width: Dimension.length(w),
            height: Dimension.length(h),
        },
        grid_row: Line<GridPlacement>{
            start: GridPlacement.line(2),
            end: GridPlacement.line(3),
        },
        grid_column: Line<GridPlacement>{
            start: GridPlacement.line(2),
            end: GridPlacement.line(3),
        },
        justify_self: .End,
        justify_self_safety: j_safety,
        align_self: .Center,
        align_self_safety: a_safety,
    })?;

    const cols: [3]TrackSizingFunction = [
        TrackSizingFunction.length(2.0),
        TrackSizingFunction.length(20.0),
        TrackSizingFunction.length(2.0),
    ];
    const rows: [3]TrackSizingFunction = [
        TrackSizingFunction.length(3.0),
        TrackSizingFunction.length(14.0),
        TrackSizingFunction.length(3.0),
    ];
    let ch: [1]NodeId = [target];
    const grid = tree.newWithChildren(
        Style{
            display: .Grid,
            position: .Relative,
            box_sizing: .ContentBox,
            border: Rect<LengthPercentage>{
                left: LengthPercentage.length(1.0),
                right: LengthPercentage.length(1.0),
                top: LengthPercentage.length(1.0),
                bottom: LengthPercentage.length(1.0),
            },
            padding: Rect<LengthPercentage>{
                left: LengthPercentage.length(1.0),
                right: LengthPercentage.length(1.0),
                top: LengthPercentage.length(2.0),
                bottom: LengthPercentage.length(2.0),
            },
            size: Size<Dimension>{
                width: Dimension.length(30.0),
                height: Dimension.length(25.0),
            },
            grid_template_columns: cols[0..],
            grid_template_rows: rows[0..],
        },
        ch[0..]
    )?;

    tree.computeLayout(grid, Size<AvailableSpace>{
        width: AvailableSpace.definite(800.0),
        height: AvailableSpace.definite(600.0),
    })?;

    const lt = tree.layout(target)?;
    expectApprox(lt.location.x, exp_x, label)?;
    expectApprox(lt.location.y, exp_y, label)?;
}

// Fix 3 (6e6b2d5): Kitesurf `abspos_containing_block.rs` SAFE_GRID tests
fn testSafeAbsposOverflowAlignedByOriginalContainingBlock()! {
    // 1. Auto insets (static position): overflows 20x14 grid area, fits 32x29 padding box -> (3, 3)
    runSafeGridCase(21.0, 20.0, false, .Safe, .Safe, 3.0, 3.0, "6e6b2d5 auto-inset fits padding box")?;
    // 2. Auto insets (static position): overflows 32x29 padding box -> starts at padding edge (1, 1)
    runSafeGridCase(33.0, 35.0, false, .Safe, .Safe, 1.0, 1.0, "6e6b2d5 auto-inset overflows padding box")?;
    // 3. inset: 0 with Safe: fits padding box -> (3, 3); overflows padding box -> (1, 1)
    runSafeGridCase(21.0, 20.0, true, .Safe, .Safe, 3.0, 3.0, "6e6b2d5 inset-0 safe fits padding box")?;
    runSafeGridCase(33.0, 35.0, true, .Safe, .Safe, 1.0, 1.0, "6e6b2d5 inset-0 safe overflows padding box")?;
    // 4. inset: 0 with Default: also uses original containing block (grid padding box) as limit rect
    runSafeGridCase(21.0, 20.0, true, .Default, .Default, 3.0, 3.0, "6e6b2d5 inset-0 default fits padding box")?;
    runSafeGridCase(33.0, 35.0, true, .Default, .Default, 1.0, 1.0, "6e6b2d5 inset-0 default overflows padding box")?;
    // 5. inset: 0 with Unsafe: aligns strictly to grid area without clamping -> (-9, -4.5)
    runSafeGridCase(33.0, 35.0, true, .Unsafe, .Unsafe, -9.0, -4.5, "6e6b2d5 inset-0 unsafe")?;
}

pub fn main()! {
    testSpanningItemOverflowsCappedTracksIntoOtherSpannedTracks()?;
    testSpanningItemOverflowsCappedRowsIntoOtherSpannedRows()?;
    testEmptyItemCapsTrackForLaterSpanningItems()?;
    testSafeAbsposOverflowAlignedByOriginalContainingBlock()?;
    std.debug.print("testTaffyGridSpanAbsposSafe: ALL 3 SPEC FIX SUITES PASSED\n", .{});
}

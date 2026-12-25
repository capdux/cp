// Unit tests for CSS Writing Modes 3 §7.5 & CSS 2.2 §9.5 Vertical Writing-Mode Floats in @cap/taffy:
// 1. Minimal repro: vertical-lr 175x300 with two float:left boxes stacking along vertical inline axis (Y)
// 2. vertical-lr overflow wrapping into next block column along +X
// 3. vertical-rl float:left (top) & float:right (bottom) stacking right-to-left along -X (with margin-right)
// 4. clear: left / right / both in vertical mode + BFC auto-width/auto-height containment of floats
// 5. HorizontalTb control regression (identical horizontal float placement untouched)
const std = @import("std");
import {
    AvailableSpace,
    Clear,
    Dimension,
    Display,
    Float,
    LengthPercentage,
    LengthPercentageAuto,
    Rect,
    Size,
    Style,
    TaffyTree,
    WritingMode,
} from "../../packages/taffy/src/index.cp";

// ----------------------------------------------------------------------------
// Suite 1: Minimal repro (175x300 vertical-lr, two float:left boxes)
// ----------------------------------------------------------------------------
fn testVerticalLrMinimalRepro(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Float 1: float:left, 70x120 -> expected (x=0, y=0)
    let f1_s = Style.default();
    f1_s.float = .Left;
    f1_s.size = Size<Dimension>{ width: Dimension.length(70.0), height: Dimension.length(120.0) };
    const f1 = try tree.newLeaf(f1_s);

    // Float 2: float:left, 102x175, margin-left: 23 -> stacks BELOW Float 1 at (x=23, y=120)
    let f2_s = Style.default();
    f2_s.float = .Left;
    f2_s.size = Size<Dimension>{ width: Dimension.length(102.0), height: Dimension.length(175.0) };
    f2_s.margin.left = LengthPercentageAuto.length(23.0);
    const f2 = try tree.newLeaf(f2_s);

    let root_s = Style.default();
    root_s.display = .Block;
    root_s.writing_mode = .VerticalLr;
    root_s.size = Size<Dimension>{ width: Dimension.length(175.0), height: Dimension.length(300.0) };
    let ch: [2]u32 = [f1, f2];
    const root = try tree.newWithChildren(root_s, &ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(175.0), height: AvailableSpace.definite(300.0) }
    );

    const l1 = try tree.layout(f1);
    const l2 = try tree.layout(f2);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 23.0), l2.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 120.0), l2.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 2: vertical-lr inline overflow wraps to next block column along +X
// ----------------------------------------------------------------------------
fn testVerticalLrOverflowWrap(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Float 1: 70x120 -> y=0..120, x=0..70
    let f1_s = Style.default();
    f1_s.float = .Left;
    f1_s.size = Size<Dimension>{ width: Dimension.length(70.0), height: Dimension.length(120.0) };
    const f1 = try tree.newLeaf(f1_s);

    // Float 2: 102x175, margin-left:23 -> y=120..295, x=23..125 (margin-box x=0..125)
    let f2_s = Style.default();
    f2_s.float = .Left;
    f2_s.size = Size<Dimension>{ width: Dimension.length(102.0), height: Dimension.length(175.0) };
    f2_s.margin.left = LengthPercentageAuto.length(23.0);
    const f2 = try tree.newLeaf(f2_s);

    // Float 3: 50x60 -> 295 + 60 > 300; per CSS2 §9.5.1 Rule 2, must clear Float 2's block-end (x=125),
    // so it wraps to (x=125, y=0)!
    let f3_s = Style.default();
    f3_s.float = .Left;
    f3_s.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(60.0) };
    const f3 = try tree.newLeaf(f3_s);

    // Float 4: 40x200 -> fits right below Float 3 in the same column (60 + 200 = 260 <= 300) -> (x=125, y=60)!
    let f4_s = Style.default();
    f4_s.float = .Left;
    f4_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(200.0) };
    const f4 = try tree.newLeaf(f4_s);

    let root_s = Style.default();
    root_s.display = .Block;
    root_s.writing_mode = .VerticalLr;
    root_s.size = Size<Dimension>{ width: Dimension.length(300.0), height: Dimension.length(300.0) };
    let ch: [4]u32 = [f1, f2, f3, f4];
    const root = try tree.newWithChildren(root_s, &ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(300.0) }
    );

    const l3 = try tree.layout(f3);
    const l4 = try tree.layout(f4);
    try std.testing.expectApproxEqAbs(@as(f32, 125.0), l3.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l3.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 125.0), l4.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), l4.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 3: vertical-rl float:left (top) & float:right (bottom) right-to-left
// ----------------------------------------------------------------------------
fn testVerticalRlLeftAndRightFloats(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // Container: 200x300 vertical-rl, padding-right: 10 -> content_right = 190
    // Float 1: float:left, 70x120, margin-right: 10 -> block_pos=0, phys_x = 190 - 0 - 10 - 70 = 110, y=0
    let f1_s = Style.default();
    f1_s.float = .Left;
    f1_s.size = Size<Dimension>{ width: Dimension.length(70.0), height: Dimension.length(120.0) };
    f1_s.margin.right = LengthPercentageAuto.length(10.0);
    const f1 = try tree.newLeaf(f1_s);

    // Float 2: float:right (bottom/line-right), 50x100, margin-right: 5 -> block_pos=0, phys_x = 190 - 0 - 5 - 50 = 135, y=200
    let f2_s = Style.default();
    f2_s.float = .Right;
    f2_s.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(100.0) };
    f2_s.margin.right = LengthPercentageAuto.length(5.0);
    const f2 = try tree.newLeaf(f2_s);

    // Float 3: float:left, 60x200 -> 120 + 200 > 300 -> wraps past Float 1 (block_pos=80, margin_box_w of f1 = 80)
    // phys_x = 190 - 80 - 0 - 60 = 50, y=0
    let f3_s = Style.default();
    f3_s.float = .Left;
    f3_s.size = Size<Dimension>{ width: Dimension.length(60.0), height: Dimension.length(200.0) };
    const f3 = try tree.newLeaf(f3_s);

    let root_s = Style.default();
    root_s.display = .Block;
    root_s.writing_mode = .VerticalRl;
    root_s.size = Size<Dimension>{ width: Dimension.length(200.0), height: Dimension.length(300.0) };
    root_s.padding.right = LengthPercentage.length(10.0);
    let ch: [3]u32 = [f1, f2, f3];
    const root = try tree.newWithChildren(root_s, &ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.definite(300.0) }
    );

    const l1 = try tree.layout(f1);
    const l2 = try tree.layout(f2);
    const l3 = try tree.layout(f3);
    try std.testing.expectApproxEqAbs(@as(f32, 110.0), l1.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 135.0), l2.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 200.0), l2.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), l3.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l3.location.y, 0.01);
}

// ----------------------------------------------------------------------------
// Suite 4: clear: left / right / both & BFC auto-width / auto-height containment
// ----------------------------------------------------------------------------
fn testVerticalClearAndAutoSizing(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    // 4a. vertical-lr with width: auto, height: 300:
    //     FL (float:left, 40x80), FR (float:right, 90x60),
    //     C1 (float:left, clear:left, 30x50 -> pushed past FL to x=40, y=0),
    //     C2 (normal block, clear:both, 25x40 -> pushed past max(40+30, 90)=90 to x=90, y=0)
    //     BFC auto-width = 90 + 25 = 115!
    {
        let fl_s = Style.default();
        fl_s.float = .Left;
        fl_s.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(80.0) };
        const fl = try tree.newLeaf(fl_s);

        let fr_s = Style.default();
        fr_s.float = .Right;
        fr_s.size = Size<Dimension>{ width: Dimension.length(90.0), height: Dimension.length(60.0) };
        const fr = try tree.newLeaf(fr_s);

        let c1_s = Style.default();
        c1_s.float = .Left;
        c1_s.clear = .Left;
        c1_s.size = Size<Dimension>{ width: Dimension.length(30.0), height: Dimension.length(50.0) };
        const c1 = try tree.newLeaf(c1_s);

        let c2_s = Style.default();
        c2_s.clear = .Both;
        c2_s.size = Size<Dimension>{ width: Dimension.length(25.0), height: Dimension.length(40.0) };
        const c2 = try tree.newLeaf(c2_s);

        let root_s = Style.default();
        root_s.display = .Block;
        root_s.writing_mode = .VerticalLr;
        root_s.size = Size<Dimension>{ width: Dimension.auto(), height: Dimension.length(300.0) };
        let ch: [4]u32 = [fl, fr, c1, c2];
        const root = try tree.newWithChildren(root_s, &ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.definite(300.0) }
        );

        const rl = try tree.layout(root);
        const lfl = try tree.layout(fl);
        const lfr = try tree.layout(fr);
        const lc1 = try tree.layout(c1);
        const lc2 = try tree.layout(c2);
        try std.testing.expectApproxEqAbs(@as(f32, 115.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), lfl.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), lfr.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 240.0), lfr.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 40.0), lc1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), lc1.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 90.0), lc2.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), lc2.location.y, 0.01);
    }

    // 4b. Auto-height vertical-lr BFC (WPT grid-self-baseline-vertical-lr-007-ref pattern):
    //     width: 200px, height: auto, two float:left children (70x120 and 102x175 margin-left: 15.5)
    //     -> intrinsic inline height = 120 + 175 = 295, second stacks below first at (15.5, 120)!
    {
        let f1_s = Style.default();
        f1_s.float = .Left;
        f1_s.size = Size<Dimension>{ width: Dimension.length(70.0), height: Dimension.length(120.0) };
        const f1 = try tree.newLeaf(f1_s);

        let f2_s = Style.default();
        f2_s.float = .Left;
        f2_s.size = Size<Dimension>{ width: Dimension.length(102.0), height: Dimension.length(175.0) };
        f2_s.margin.left = LengthPercentageAuto.length(15.5);
        const f2 = try tree.newLeaf(f2_s);

        let root_s = Style.default();
        root_s.display = .Block;
        root_s.writing_mode = .VerticalLr;
        root_s.size = Size<Dimension>{ width: Dimension.length(200.0), height: Dimension.auto() };
        let ch: [2]u32 = [f1, f2];
        const root = try tree.newWithChildren(root_s, &ch);

        try tree.computeLayout(
            root,
            Size<AvailableSpace>{ width: AvailableSpace.definite(200.0), height: AvailableSpace.maxContent() }
        );

        const rl = try tree.layout(root);
        const l1 = try tree.layout(f1);
        const l2 = try tree.layout(f2);
        try std.testing.expectApproxEqAbs(@as(f32, 200.0), rl.size.width, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 295.0), rl.size.height, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.y, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 15.5), l2.location.x, 0.01);
        try std.testing.expectApproxEqAbs(@as(f32, 120.0), l2.location.y, 0.01);
    }
}

// ----------------------------------------------------------------------------
// Suite 5: HorizontalTb control regression (horizontal floats unchanged)
// ----------------------------------------------------------------------------
fn testHorizontalTbControlRegression(): !void {
    let tree = TaffyTree.init();
    defer tree.deinit();

    let f1_s = Style.default();
    f1_s.float = .Left;
    f1_s.size = Size<Dimension>{ width: Dimension.length(70.0), height: Dimension.length(120.0) };
    const f1 = try tree.newLeaf(f1_s);

    let f2_s = Style.default();
    f2_s.float = .Left;
    f2_s.size = Size<Dimension>{ width: Dimension.length(102.0), height: Dimension.length(175.0) };
    f2_s.margin.left = LengthPercentageAuto.length(23.0);
    const f2 = try tree.newLeaf(f2_s);

    let root_s = Style.default();
    root_s.display = .Block;
    root_s.writing_mode = .HorizontalTb;
    root_s.size = Size<Dimension>{ width: Dimension.length(300.0), height: Dimension.length(300.0) };
    let ch: [2]u32 = [f1, f2];
    const root = try tree.newWithChildren(root_s, &ch);

    try tree.computeLayout(
        root,
        Size<AvailableSpace>{ width: AvailableSpace.definite(300.0), height: AvailableSpace.definite(300.0) }
    );

    const l1 = try tree.layout(f1);
    const l2 = try tree.layout(f2);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l1.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 93.0), l2.location.x, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), l2.location.y, 0.01);
}

pub fn main(): !void {
    try testVerticalLrMinimalRepro();
    try testVerticalLrOverflowWrap();
    try testVerticalRlLeftAndRightFloats();
    try testVerticalClearAndAutoSizing();
    try testHorizontalTbControlRegression();
    std.debug.print("testTaffyVerticalFloat: ALL 5 SUITES PASSED\n", .{});
}

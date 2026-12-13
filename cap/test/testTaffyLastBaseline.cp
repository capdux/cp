// Regression test for WPT /css/css-flexbox/flexbox-baseline-and-last-baseline-groups-line-size.html
// Verifies AlignItems.LastBaseline / AlignSelf.LastBaseline and separate first/last baseline sharing groups.
const std = @import("std");
import {
    AlignItems,
    AlignSelf,
    AvailableSpace,
    Dimension,
    Display,
    FlexDirection,
    LengthPercentage,
    Rect,
    Size,
    Style,
    TaffyTree,
    parseAlignItems,
    parseAlignSelf,
    resolveAlignSelf,
} from "../../packages/taffy/src/index.cp";

pub fn main(): !void {
    // 1. CSS keyword parsing & resolveAlignSelf
    try std.testing.expectEqual(AlignItems.LastBaseline, try parseAlignItems("last baseline"));
    try std.testing.expectEqual(AlignItems.Baseline, try parseAlignItems("first baseline"));
    try std.testing.expectEqual(AlignSelf.LastBaseline, try parseAlignSelf("last baseline"));
    try std.testing.expectEqual(AlignItems.LastBaseline, resolveAlignSelf(.LastBaseline, null, .Stretch));
    try std.testing.expectEqual(AlignItems.LastBaseline, resolveAlignSelf(.Auto, .LastBaseline, .Stretch));

    // 2. WPT flexbox-baseline-and-last-baseline-groups-line-size:
    // Child 1: align-self: baseline, height 80, inner child height 16 at top -> baseline=16 (ascent=16, descent=64 -> group=80)
    // Child 2: align-self: last baseline, height 80, padding-top 60 + inner child height 16 -> baseline=76 (ascent=76, descent=4 -> group=80)
    // Previously merged into 1 group: max(16, 76) + max(64, 4) = 140!
    // Separate groups must yield max(80, 80) = 80!
    let tree = TaffyTree.init();
    defer tree.deinit();

    let inner_style = Style.default();
    inner_style.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(16.0) };
    const inner1 = try tree.newLeaf(inner_style);
    const inner2 = try tree.newLeaf(inner_style);

    let c1_style = Style.default();
    c1_style.display = .Flex;
    c1_style.flex_direction = .Column;
    c1_style.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(80.0) };
    c1_style.align_self = .Baseline;
    let c1_ch: [1]u32 = std.mem.zeroes([1]u32);
    c1_ch[0] = inner1;
    const c1 = try tree.newWithChildren(c1_style, &c1_ch);

    let c2_style = Style.default();
    c2_style.display = .Flex;
    c2_style.flex_direction = .Column;
    c2_style.size = Size<Dimension>{ width: Dimension.length(50.0), height: Dimension.length(80.0) };
    c2_style.padding = Rect<LengthPercentage>{
        left: LengthPercentage.length(0.0),
        right: LengthPercentage.length(0.0),
        top: LengthPercentage.length(60.0),
        bottom: LengthPercentage.length(0.0),
    };
    c2_style.align_self = .LastBaseline;
    let c2_ch: [1]u32 = std.mem.zeroes([1]u32);
    c2_ch[0] = inner2;
    const c2 = try tree.newWithChildren(c2_style, &c2_ch);

    let root_style = Style.default();
    root_style.display = .Flex;
    root_style.flex_direction = .Row;
    root_style.size = Size<Dimension>{ width: Dimension.length(200.0), height: Dimension.auto() };
    let ch1: [2]u32 = std.mem.zeroes([2]u32);
    ch1[0] = c1;
    ch1[1] = c2;
    const root = try tree.newWithChildren(root_style, &ch1);

    try tree.computeLayout(root, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.maxContent(),
    });

    const root_lay = try tree.layout(root);
    const c1_lay = try tree.layout(c1);
    const c2_lay = try tree.layout(c2);

    try std.testing.expectApproxEqAbs(@as(f32, 80.0), root_lay.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), c1_lay.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), c2_lay.location.y, 0.01);

    // 3. Two LastBaseline items with different ascents/descents align their baselines toward cross-end:
    // Item A: height 40, inner height 30 -> baseline 30 (ascent=30, descent=10)
    // Item B: height 50, inner height 20 -> baseline 20 (ascent=20, descent=30)
    // Last-baseline group height = max(30,20) + max(10,30) = 60.
    // Item A y = 60 - 30 - 30 = 0 (baseline at 30); Item B y = 60 - 30 - 20 = 10 (baseline at 30).
    let ia_style = Style.default();
    ia_style.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(30.0) };
    const ia = try tree.newLeaf(ia_style);
    let ib_style = Style.default();
    ib_style.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(20.0) };
    const ib = try tree.newLeaf(ib_style);

    let a_style = Style.default();
    a_style.display = .Flex;
    a_style.flex_direction = .Column;
    a_style.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(40.0) };
    a_style.align_self = .LastBaseline;
    let a_ch: [1]u32 = std.mem.zeroes([1]u32);
    a_ch[0] = ia;
    const na = try tree.newWithChildren(a_style, &a_ch);

    let b_style = Style.default();
    b_style.display = .Flex;
    b_style.flex_direction = .Column;
    b_style.size = Size<Dimension>{ width: Dimension.length(40.0), height: Dimension.length(50.0) };
    b_style.align_self = .LastBaseline;
    let b_ch: [1]u32 = std.mem.zeroes([1]u32);
    b_ch[0] = ib;
    const nb = try tree.newWithChildren(b_style, &b_ch);

    let ch2: [2]u32 = std.mem.zeroes([2]u32);
    ch2[0] = na;
    ch2[1] = nb;
    const root2 = try tree.newWithChildren(root_style, &ch2);
    try tree.computeLayout(root2, Size<AvailableSpace>{
        width: AvailableSpace.definite(200.0),
        height: AvailableSpace.maxContent(),
    });

    const r2_lay = try tree.layout(root2);
    const na_lay = try tree.layout(na);
    const nb_lay = try tree.layout(nb);
    try std.testing.expectApproxEqAbs(@as(f32, 60.0), r2_lay.size.height, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), na_lay.location.y, 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 10.0), nb_lay.location.y, 0.01);

    std.debug.print("testTaffyLastBaseline: PASS\n", .{});
}

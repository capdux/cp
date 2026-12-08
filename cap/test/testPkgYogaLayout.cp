import {
    Align,
    BoxSizing,
    Direction,
    Display,
    Edge,
    Errata,
    ExperimentalFeature,
    FlexDirection,
    Gutter,
    Justify,
    MeasureMode,
    PositionType,
    Unit,
    Wrap,
    Value,
    Size,
    Config,
    Node,
} from "../../packages/yoga-layout/src/index.cp";
const std = @import("std");

let g_dirtied_count: usize = 0;

fn onDirtied(n: *Node) {
    * = n;
    g_dirtied_count += 1;
}

fn measureText(w: f32, w_mode: MeasureMode, h: f32, h_mode: MeasureMode): Size {
    * = w_mode;
    * = h;
    * = h_mode;
    const intrinsic_w: f32 = 80.0;
    const intrinsic_h: f32 = 20.0;
    const out_w = if (!std.math.isNan(w) and w < intrinsic_w) w else intrinsic_w;
    return Size{ width: out_w, height: intrinsic_h };
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Config & Value parsing
    let cfg = try Config.create(alloc);
    defer cfg.free(alloc);
    cfg.setPointScaleFactor(2.0);
    try std.testing.expectApproxEqAbs(@as(f32, 2.0), cfg.getPointScaleFactor(), 0.001);
    cfg.setExperimentalFeatureEnabled(ExperimentalFeature.WebFlexBasis, true);
    try std.testing.expect(cfg.isExperimentalFeatureEnabled(ExperimentalFeature.WebFlexBasis));
    cfg.setErrata(@intFromEnum(Errata.Classic));
    try std.testing.expectEqual(@intFromEnum(Errata.Classic), cfg.getErrata());

    const v_pct = try Value.parse("50%");
    try std.testing.expectEqual(Unit.Percent, v_pct.unit);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), v_pct.resolve(200.0).?, 0.001);
    const v_auto = try Value.parse("auto");
    try std.testing.expectEqual(Unit.Auto, v_auto.unit);

    // 2. Row layout with flexGrow, padding, gap, justifyContent
    let root = try Node.createWithConfig(alloc, cfg);
    defer root.freeRecursive();
    root.setWidth(300.0);
    root.setHeight(100.0);
    root.setFlexDirection(FlexDirection.Row);
    root.setPadding(Edge.All, 10.0);
    root.setGap(Gutter.Column, 10.0);
    root.setAlignItems(Align.Center);

    let c1 = try Node.createDefault(alloc);
    c1.setWidth(50.0);
    c1.setHeight(40.0);
    try root.insertChild(c1, 0);

    let c2 = try Node.createDefault(alloc);
    c2.setFlexGrow(1.0);
    c2.setHeight(60.0);
    try root.insertChild(c2, 1);

    root.calculateLayout(300.0, 100.0, Direction.LTR);
    try std.testing.expectApproxEqAbs(@as(f32, 300.0), root.getComputedWidth(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 100.0), root.getComputedHeight(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 10.0), c1.getComputedLeft(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 30.0), c1.getComputedTop(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), c1.getComputedWidth(), 0.01);
    // Inner width = 300 - 20 = 280; minus c1(50) and gap(10) = 220 for c2
    try std.testing.expectApproxEqAbs(@as(f32, 70.0), c2.getComputedLeft(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 220.0), c2.getComputedWidth(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), c2.getComputedTop(), 0.01);

    // 3. Wrap + SpaceBetween + Absolute child + Display.None
    let wrap_root = try Node.createDefault(alloc);
    defer wrap_root.freeRecursive();
    wrap_root.setWidth(100.0);
    wrap_root.setFlexDirection(FlexDirection.Row);
    wrap_root.setFlexWrap(Wrap.Wrap);

    let w1 = try Node.createDefault(alloc);
    w1.setWidth(60.0);
    w1.setHeight(25.0);
    try wrap_root.insertChild(w1, 0);

    let w2 = try Node.createDefault(alloc);
    w2.setWidth(60.0);
    w2.setHeight(30.0);
    try wrap_root.insertChild(w2, 1);

    let abs_child = try Node.createDefault(alloc);
    abs_child.setPositionType(PositionType.Absolute);
    abs_child.setPosition(Edge.Right, 5.0);
    abs_child.setPosition(Edge.Bottom, 5.0);
    abs_child.setWidth(20.0);
    abs_child.setHeight(10.0);
    try wrap_root.insertChild(abs_child, 2);

    let hidden = try Node.createDefault(alloc);
    hidden.setDisplay(Display.None);
    hidden.setWidth(50.0);
    hidden.setHeight(50.0);
    try wrap_root.insertChild(hidden, 3);

    wrap_root.calculateLayout(100.0, null, Direction.LTR);
    try std.testing.expectApproxEqAbs(@as(f32, 55.0), wrap_root.getComputedHeight(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), w2.getComputedLeft(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 25.0), w2.getComputedTop(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 75.0), abs_child.getComputedLeft(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 40.0), abs_child.getComputedTop(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 0.0), hidden.getComputedWidth(), 0.01);

    // 4. MeasureFunc, DirtiedFunc, AspectRatio, BoxSizing, RTL
    let leaf = try Node.createDefault(alloc);
    defer leaf.freeRecursive();
    leaf.setDirtiedFunc(onDirtied);
    leaf.setMeasureFunc(measureText);
    leaf.calculateLayout(null, null, Direction.LTR);
    try std.testing.expectApproxEqAbs(@as(f32, 80.0), leaf.getComputedWidth(), 0.01);
    try std.testing.expectApproxEqAbs(@as(f32, 20.0), leaf.getComputedHeight(), 0.01);
    leaf.markLayoutSeen();
    try std.testing.expect(!leaf.hasNewLayout());
    leaf.setPadding(Edge.All, 5.0);
    try std.testing.expect(g_dirtied_count >= 1);

    let ar = try Node.createDefault(alloc);
    defer ar.freeRecursive();
    ar.setWidth(100.0);
    ar.setAspectRatio(2.0);
    ar.setBoxSizing(BoxSizing.BorderBox);
    ar.calculateLayout(null, null, Direction.RTL);
    try std.testing.expectApproxEqAbs(@as(f32, 50.0), ar.getComputedHeight(), 0.01);

    std.debug.print("testPkgYogaLayout PASS\n", .{});
}

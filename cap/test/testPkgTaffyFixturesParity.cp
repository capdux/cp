// Official Taffy XML Fixture Parity Suite (64 official XML tests + deep feature parity checks)
// Reference: /data/dev/capsurf/vendor/taffy/tests/xml/{flex,grid,block}/*__border_box_ltr.xml

import { test, expect_true } from "cap:test";
import {
    Size,
    AvailableSpace,
    Layout,
    Display,
    Position,
    BoxSizing,
    Overflow,
    TextAlign,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    AlignContent,
    GridAutoFlow,
    Style,
    TaffyTree,
    NodeId,
    MeasureContext,
    length,
    percent,
    auto,
    lpLength,
    lpPercent,
    lpaLength,
    lpaPercent,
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
    repeatTracks,
    repeatAutoFillTracks,
    repeatAutoFitTracks,
    gridLine,
    gridSpan,
    gridAuto,
    gridNamedLine,
    gridNamedSpan,
    namedGridLine,
} from "../../packages/taffy/src/index.cp";

fn expectNear(actual: f32, expected: f32, tag: string, axis: string) {
    const diff = if (actual >= expected) (actual - expected) else (expected - actual);
    if (diff > 0.01) {
        std.debug.print("  MISMATCH [{s}.{s}]: actual={d:.4}, expected={d:.4} (diff={d:.4})\n", .{ tag, axis, actual, expected, diff });
    }
    expect_true(diff <= 0.01);
}

fn expectNodeRect(lay: Layout, x: f32, y: f32, w: f32, h: f32, tag: string) {
    expectNear(lay.location.x, x, tag, "x");
    expectNear(lay.location.y, y, tag, "y");
    expectNear(lay.size.width, w, tag, "w");
    expectNear(lay.size.height, h, tag, "h");
}


test("official/flex/align_baseline", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(50.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(20.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    s2.align_items = .Baseline;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 50.0, "align_baseline:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 30.0, 50.0, 20.0, "align_baseline:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_baseline:n2");
});

test("official/flex/align_baseline_child", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(50.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(50.0);
    s2.size.height = length(20.0);
    s2.flex_direction = .Column;
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.align_items = .Baseline;
    const n3_kids = [n0, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 50.0, "align_baseline_child:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "align_baseline_child:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 50.0, 40.0, 50.0, 20.0, "align_baseline_child:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_baseline_child:n3");
});

test("official/flex/align_baseline_child_margin", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(50.0);
    s0.margin.left = lpaLength(5.0);
    s0.margin.right = lpaLength(5.0);
    s0.margin.top = lpaLength(5.0);
    s0.margin.bottom = lpaLength(5.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    s1.margin.left = lpaLength(5.0);
    s1.margin.right = lpaLength(5.0);
    s1.margin.top = lpaLength(5.0);
    s1.margin.bottom = lpaLength(5.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(50.0);
    s2.size.height = length(20.0);
    s2.flex_direction = .Column;
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.align_items = .Baseline;
    const n3_kids = [n0, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 5.0, 5.0, 40.0, 50.0, "align_baseline_child_margin:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 5.0, 5.0, 50.0, 10.0, "align_baseline_child_margin:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 50.0, 40.0, 50.0, 20.0, "align_baseline_child_margin:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_baseline_child_margin:n3");
});

test("official/flex/align_baseline_child_multiline", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(60.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(25.0);
    s1.size.height = length(20.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(25.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(25.0);
    s3.size.height = length(20.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(25.0);
    s4.size.height = length(10.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(50.0);
    s5.flex_wrap = .Wrap;
    const n5_kids = [n1, n2, n3, n4];
    const n5 = t.newWithChildren(s5, n5_kids) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(100.0);
    s6.align_items = .Baseline;
    const n6_kids = [n0, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 60.0, "align_baseline_child_multiline:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 25.0, 20.0, "align_baseline_child_multiline:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 25.0, 0.0, 25.0, 10.0, "align_baseline_child_multiline:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 20.0, 25.0, 20.0, "align_baseline_child_multiline:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 25.0, 20.0, 25.0, 10.0, "align_baseline_child_multiline:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 50.0, 40.0, 50.0, 40.0, "align_baseline_child_multiline:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 100.0, 80.0, "align_baseline_child_multiline:n6");
});

test("official/flex/align_baseline_child_multiline_no_override_on_secondline", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(60.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(25.0);
    s1.size.height = length(20.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(25.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(25.0);
    s3.size.height = length(20.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(25.0);
    s4.size.height = length(10.0);
    s4.align_self = .Baseline;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(50.0);
    s5.size.height = length(25.0);
    s5.flex_wrap = .Wrap;
    const n5_kids = [n1, n2, n3, n4];
    const n5 = t.newWithChildren(s5, n5_kids) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(100.0);
    s6.size.height = length(100.0);
    s6.align_items = .Baseline;
    const n6_kids = [n0, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 60.0, "align_baseline_child_multiline_no_override_on_secondline:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 25.0, 20.0, "align_baseline_child_multiline_no_override_on_secondline:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 25.0, 0.0, 25.0, 10.0, "align_baseline_child_multiline_no_override_on_secondline:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 20.0, 25.0, 20.0, "align_baseline_child_multiline_no_override_on_secondline:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 25.0, 20.0, 25.0, 10.0, "align_baseline_child_multiline_no_override_on_secondline:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 50.0, 40.0, 50.0, 25.0, "align_baseline_child_multiline_no_override_on_secondline:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_baseline_child_multiline_no_override_on_secondline:n6");
});

test("official/flex/align_content_center_wrapped", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(50.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(50.0);
    s3.size.height = length(10.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(50.0);
    s4.size.height = length(10.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(50.0);
    s5.size.height = length(10.0);
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(120.0);
    s6.size.height = length(100.0);
    s6.flex_wrap = .Wrap;
    s6.align_content = .Center;
    const n6_kids = [n0, n1, n2, n3, n4, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 35.0, 50.0, 10.0, "align_content_center_wrapped:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 35.0, 50.0, 10.0, "align_content_center_wrapped:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 45.0, 50.0, 10.0, "align_content_center_wrapped:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 50.0, 45.0, 50.0, 10.0, "align_content_center_wrapped:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 55.0, 50.0, 10.0, "align_content_center_wrapped:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 50.0, 55.0, 50.0, 10.0, "align_content_center_wrapped:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 120.0, 100.0, "align_content_center_wrapped:n6");
});

test("official/flex/align_content_space_between_wrapped", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(50.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(50.0);
    s3.size.height = length(10.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(50.0);
    s4.size.height = length(10.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(50.0);
    s5.size.height = length(10.0);
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(100.0);
    s6.size.height = length(100.0);
    s6.flex_wrap = .Wrap;
    s6.align_content = .SpaceBetween;
    const n6_kids = [n0, n1, n2, n3, n4, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "align_content_space_between_wrapped:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 0.0, 50.0, 10.0, "align_content_space_between_wrapped:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 45.0, 50.0, 10.0, "align_content_space_between_wrapped:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 50.0, 45.0, 50.0, 10.0, "align_content_space_between_wrapped:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 90.0, 50.0, 10.0, "align_content_space_between_wrapped:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 50.0, 90.0, 50.0, 10.0, "align_content_space_between_wrapped:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_content_space_between_wrapped:n6");
});

test("official/flex/align_content_space_around_wrapped", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(50.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(50.0);
    s3.size.height = length(10.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(50.0);
    s4.size.height = length(10.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(50.0);
    s5.size.height = length(10.0);
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(100.0);
    s6.size.height = length(100.0);
    s6.flex_wrap = .Wrap;
    s6.align_content = .SpaceAround;
    const n6_kids = [n0, n1, n2, n3, n4, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 12.0, 50.0, 10.0, "align_content_space_around_wrapped:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 12.0, 50.0, 10.0, "align_content_space_around_wrapped:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 45.0, 50.0, 10.0, "align_content_space_around_wrapped:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 50.0, 45.0, 50.0, 10.0, "align_content_space_around_wrapped:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 78.0, 50.0, 10.0, "align_content_space_around_wrapped:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 50.0, 78.0, 50.0, 10.0, "align_content_space_around_wrapped:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_content_space_around_wrapped:n6");
});

test("official/flex/align_items_center", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(10.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(100.0);
    s1.size.height = length(100.0);
    s1.align_items = .Center;
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    t.computeLayout(n1, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 45.0, 10.0, 10.0, "align_items_center:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_items_center:n1");
});

test("official/flex/align_items_flex_end", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(10.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(100.0);
    s1.size.height = length(100.0);
    s1.align_items = .FlexEnd;
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    t.computeLayout(n1, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 90.0, 10.0, 10.0, "align_items_flex_end:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 100.0, "align_items_flex_end:n1");
});

test("official/flex/justify_content_row_center", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.justify_content = .Center;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 35.0, 0.0, 10.0, 100.0, "justify_content_row_center:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 45.0, 0.0, 10.0, 100.0, "justify_content_row_center:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 55.0, 0.0, 10.0, 100.0, "justify_content_row_center:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "justify_content_row_center:n3");
});

test("official/flex/justify_content_row_space_between", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.justify_content = .SpaceBetween;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 10.0, 100.0, "justify_content_row_space_between:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 45.0, 0.0, 10.0, 100.0, "justify_content_row_space_between:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 90.0, 0.0, 10.0, 100.0, "justify_content_row_space_between:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "justify_content_row_space_between:n3");
});

test("official/flex/justify_content_row_space_around", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.justify_content = .SpaceAround;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 12.0, 0.0, 10.0, 100.0, "justify_content_row_space_around:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 45.0, 0.0, 10.0, 100.0, "justify_content_row_space_around:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 78.0, 0.0, 10.0, 100.0, "justify_content_row_space_around:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "justify_content_row_space_around:n3");
});

test("official/flex/justify_content_row_space_evenly", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.justify_content = .SpaceEvenly;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 25.0, 0.0, 0.0, 10.0, "justify_content_row_space_evenly:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 0.0, 0.0, 10.0, "justify_content_row_space_evenly:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 75.0, 0.0, 0.0, 10.0, "justify_content_row_space_evenly:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "justify_content_row_space_evenly:n3");
});

test("official/flex/justify_content_column_flex_end", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.flex_direction = .Column;
    s3.justify_content = .FlexEnd;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 70.0, 100.0, 10.0, "justify_content_column_flex_end:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 80.0, 100.0, 10.0, "justify_content_column_flex_end:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 90.0, 100.0, 10.0, "justify_content_column_flex_end:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "justify_content_column_flex_end:n3");
});

test("official/flex/flex_basis_flex_grow_row", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.flex_grow = 1.0;
    s0.flex_basis = length(50.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.flex_grow = 1.0;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 75.0, 100.0, "flex_basis_flex_grow_row:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 75.0, 0.0, 25.0, 100.0, "flex_basis_flex_grow_row:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "flex_basis_flex_grow_row:n2");
});

test("official/flex/flex_basis_flex_grow_column", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.flex_grow = 1.0;
    s0.flex_basis = length(50.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.flex_grow = 1.0;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    s2.flex_direction = .Column;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 100.0, 75.0, "flex_basis_flex_grow_column:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 75.0, 100.0, 25.0, "flex_basis_flex_grow_column:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "flex_basis_flex_grow_column:n2");
});

test("official/flex/flex_basis_flex_shrink_row", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.flex_basis = length(100.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.flex_basis = length(50.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 67.0, 100.0, "flex_basis_flex_shrink_row:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 67.0, 0.0, 33.0, 100.0, "flex_basis_flex_shrink_row:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "flex_basis_flex_shrink_row:n2");
});

test("official/flex/flex_grow_within_constrained_max_width", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(20.0);
    s0.flex_grow = 1.0;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.max_size.width = length(300.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(200.0);
    s2.size.height = length(100.0);
    s2.flex_direction = .Column;
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 200.0, 20.0, "flex_grow_within_constrained_max_width:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 200.0, 20.0, "flex_grow_within_constrained_max_width:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 200.0, 100.0, "flex_grow_within_constrained_max_width:n2");
});

test("official/flex/gap_column_gap_row_gap_wrapping", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(20.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(20.0);
    s1.size.height = length(20.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(20.0);
    s2.size.height = length(20.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(20.0);
    s3.size.height = length(20.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.size.width = length(20.0);
    s4.size.height = length(20.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    s5.size.width = length(20.0);
    s5.size.height = length(20.0);
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.width = length(20.0);
    s6.size.height = length(20.0);
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    s7.size.width = length(20.0);
    s7.size.height = length(20.0);
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    s8.size.width = length(20.0);
    s8.size.height = length(20.0);
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Flex;
    s9.size.width = length(80.0);
    s9.flex_wrap = .Wrap;
    s9.gap.width = lpLength(10.0);
    s9.gap.height = lpLength(20.0);
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 30.0, 0.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 60.0, 0.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 40.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 30.0, 40.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 60.0, 40.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 80.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 30.0, 80.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 60.0, 80.0, 20.0, 20.0, "gap_column_gap_row_gap_wrapping:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 80.0, 100.0, "gap_column_gap_row_gap_wrapping:n9");
});

test("official/flex/aspect_ratio_flex_row_fill_height", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(40.0);
    s0.aspect_ratio = 2.0;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(100.0);
    s1.size.height = length(100.0);
    s1.align_items = .Start;
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    t.computeLayout(n1, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 20.0, "aspect_ratio_flex_row_fill_height:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 100.0, "aspect_ratio_flex_row_fill_height:n1");
});

fn measureHhText(
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?,
): Size<f32> {
    * = avail_height;
    * = node_id;
    * = context;
    const w_in = known_width orelse (avail_width.intoOption() orelse 80.0);
    const words_per_line: f32 = @max(1.0, @floor(w_in / 20.0));
    const lines: f32 = @ceil(4.0 / words_per_line);
    const w = known_width orelse @min(80.0, words_per_line * 20.0);
    const h = known_height orelse (lines * 10.0);
    return Size<f32>{ width: w, height: h };
}

test("official/flex/aspect_ratio_flex_row_fill_max_width", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.max_size.height = length(20.0);
    s0.aspect_ratio = 2.0;
    const n0 = t.newLeafWithContext(s0, MeasureContext.fromId(1)) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(100.0);
    s1.size.height = length(100.0);
    s1.align_items = .Start;
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    t.computeLayoutWithMeasure(n1, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }, measureHhText, null) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 20.0, "aspect_ratio_flex_row_fill_max_width:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 100.0, "aspect_ratio_flex_row_fill_max_width:n1");
});

test("official/flex/aspect_ratio_flex_row_fill_min_width", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.min_size.height = length(40.0);
    s0.aspect_ratio = 2.0;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(100.0);
    s1.size.height = length(100.0);
    s1.align_items = .Start;
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    t.computeLayout(n1, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 80.0, 40.0, "aspect_ratio_flex_row_fill_min_width:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 100.0, "aspect_ratio_flex_row_fill_min_width:n1");
});

test("official/flex/margin_auto_left_and_right", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(50.0);
    s0.margin.left = lpaAuto();
    s0.margin.right = lpaAuto();
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(50.0);
    s1.size.height = length(50.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(200.0);
    s2.size.height = length(200.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 50.0, 0.0, 50.0, 50.0, "margin_auto_left_and_right:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 150.0, 0.0, 50.0, 50.0, "margin_auto_left_and_right:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 200.0, 200.0, "margin_auto_left_and_right:n2");
});

test("official/flex/display_none", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.flex_grow = 1.0;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .None;
    s1.flex_grow = 1.0;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 100.0, 100.0, "display_none:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 0.0, 0.0, "display_none:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "display_none:n2");
});

test("official/grid/grid_basic", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(120.0);
    s9.size.height = length(120.0);
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_basic:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 40.0, 0.0, 40.0, 40.0, "grid_basic:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_basic:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 40.0, 40.0, 40.0, "grid_basic:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 40.0, 40.0, 40.0, 40.0, "grid_basic:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_basic:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_basic:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_basic:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_basic:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_basic:n9");
});

test("official/grid/grid_basic_with_padding", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.padding.left = lpLength(40.0);
    s9.padding.right = lpLength(20.0);
    s9.padding.top = lpLength(10.0);
    s9.padding.bottom = lpLength(30.0);
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 40.0, 10.0, 40.0, 40.0, "grid_basic_with_padding:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 10.0, 40.0, 40.0, "grid_basic_with_padding:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 120.0, 10.0, 40.0, 40.0, "grid_basic_with_padding:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 40.0, 50.0, 40.0, 40.0, "grid_basic_with_padding:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 80.0, 50.0, 40.0, 40.0, "grid_basic_with_padding:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 120.0, 50.0, 40.0, 40.0, "grid_basic_with_padding:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 40.0, 90.0, 40.0, 40.0, "grid_basic_with_padding:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 80.0, 90.0, 40.0, 40.0, "grid_basic_with_padding:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 120.0, 90.0, 40.0, 40.0, "grid_basic_with_padding:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 180.0, 160.0, "grid_basic_with_padding:n9");
});

test("official/grid/grid_basic_implicit_tracks", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(35.0);
    s1.size.height = length(35.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    const s2_cols = [trackLength(40.0)];
    s2.grid_template_columns = s2_cols;
    const s2_rows = [trackLength(40.0)];
    s2.grid_template_rows = s2_rows;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_basic_implicit_tracks:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 40.0, 35.0, 35.0, "grid_basic_implicit_tracks:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 40.0, 75.0, "grid_basic_implicit_tracks:n2");
});

test("official/grid/grid_gap", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.gap.width = lpLength(40.0);
    s9.gap.height = lpLength(40.0);
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_gap:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_gap:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 160.0, 0.0, 40.0, 40.0, "grid_gap:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_gap:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_gap:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 160.0, 80.0, 40.0, 40.0, "grid_gap:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 160.0, 40.0, 40.0, "grid_gap:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 80.0, 160.0, 40.0, 40.0, "grid_gap:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 160.0, 160.0, 40.0, 40.0, "grid_gap:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_gap:n9");
});

test("official/grid/grid_align_content_center", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.align_content = .Center;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 40.0, 40.0, 40.0, "grid_align_content_center:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 40.0, 40.0, 40.0, 40.0, "grid_align_content_center:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_align_content_center:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_align_content_center:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_align_content_center:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_align_content_center:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 120.0, 40.0, 40.0, "grid_align_content_center:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 120.0, 40.0, 40.0, "grid_align_content_center:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 120.0, 40.0, 40.0, "grid_align_content_center:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_align_content_center:n9");
});

test("official/grid/grid_align_content_end", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.align_content = .End;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_align_content_end:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_align_content_end:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_align_content_end:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 120.0, 40.0, 40.0, "grid_align_content_end:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 40.0, 120.0, 40.0, 40.0, "grid_align_content_end:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 80.0, 120.0, 40.0, 40.0, "grid_align_content_end:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 160.0, 40.0, 40.0, "grid_align_content_end:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 160.0, 40.0, 40.0, "grid_align_content_end:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 160.0, 40.0, 40.0, "grid_align_content_end:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_align_content_end:n9");
});

test("official/grid/grid_align_content_space_between", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.align_content = .SpaceBetween;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_align_content_space_between:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 40.0, 0.0, 40.0, 40.0, "grid_align_content_space_between:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_align_content_space_between:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_align_content_space_between:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_align_content_space_between:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_align_content_space_between:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 160.0, 40.0, 40.0, "grid_align_content_space_between:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 160.0, 40.0, 40.0, "grid_align_content_space_between:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 160.0, 40.0, 40.0, "grid_align_content_space_between:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_align_content_space_between:n9");
});

test("official/grid/grid_justify_content_center", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.justify_content = .Center;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 40.0, 0.0, 40.0, 40.0, "grid_justify_content_center:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_justify_content_center:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 120.0, 0.0, 40.0, 40.0, "grid_justify_content_center:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 40.0, 40.0, 40.0, 40.0, "grid_justify_content_center:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_justify_content_center:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 120.0, 40.0, 40.0, 40.0, "grid_justify_content_center:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_justify_content_center:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_justify_content_center:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 120.0, 80.0, 40.0, 40.0, "grid_justify_content_center:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_justify_content_center:n9");
});

test("official/grid/grid_justify_content_end", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.justify_content = .End;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_justify_content_end:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 120.0, 0.0, 40.0, 40.0, "grid_justify_content_end:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 160.0, 0.0, 40.0, 40.0, "grid_justify_content_end:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_justify_content_end:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 120.0, 40.0, 40.0, 40.0, "grid_justify_content_end:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 160.0, 40.0, 40.0, 40.0, "grid_justify_content_end:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_justify_content_end:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 120.0, 80.0, 40.0, 40.0, "grid_justify_content_end:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 160.0, 80.0, 40.0, 40.0, "grid_justify_content_end:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_justify_content_end:n9");
});

test("official/grid/grid_justify_content_space_between", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(200.0);
    s9.size.height = length(200.0);
    s9.justify_content = .SpaceBetween;
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_justify_content_space_between:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_justify_content_space_between:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 160.0, 0.0, 40.0, 40.0, "grid_justify_content_space_between:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 40.0, 40.0, 40.0, "grid_justify_content_space_between:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_justify_content_space_between:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 160.0, 40.0, 40.0, 40.0, "grid_justify_content_space_between:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_justify_content_space_between:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_justify_content_space_between:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 160.0, 80.0, 40.0, 40.0, "grid_justify_content_space_between:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_justify_content_space_between:n9");
});

test("official/grid/grid_align_items_sized_center", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(20.0);
    s0.grid_column.start = gridLine(1);
    s0.grid_row.start = gridLine(1);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(60.0);
    s1.size.height = length(60.0);
    s1.grid_column.start = gridLine(3);
    s1.grid_row.start = gridLine(3);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(120.0);
    s2.size.height = length(120.0);
    s2.align_items = .Center;
    const s2_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_columns = s2_cols;
    const s2_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_rows = s2_rows;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 10.0, 20.0, 20.0, "grid_align_items_sized_center:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 70.0, 60.0, 60.0, "grid_align_items_sized_center:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_align_items_sized_center:n2");
});

test("official/grid/grid_align_items_sized_end", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(20.0);
    s0.grid_column.start = gridLine(1);
    s0.grid_row.start = gridLine(1);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(60.0);
    s1.size.height = length(60.0);
    s1.grid_column.start = gridLine(3);
    s1.grid_row.start = gridLine(3);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(120.0);
    s2.size.height = length(120.0);
    s2.align_items = .End;
    const s2_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_columns = s2_cols;
    const s2_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_rows = s2_rows;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 20.0, 20.0, 20.0, "grid_align_items_sized_end:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 60.0, 60.0, 60.0, "grid_align_items_sized_end:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_align_items_sized_end:n2");
});

test("official/grid/grid_align_items_sized_stretch", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(20.0);
    s0.grid_column.start = gridLine(1);
    s0.grid_row.start = gridLine(1);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(60.0);
    s1.size.height = length(60.0);
    s1.grid_column.start = gridLine(3);
    s1.grid_row.start = gridLine(3);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(120.0);
    s2.size.height = length(120.0);
    s2.align_items = .Stretch;
    const s2_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_columns = s2_cols;
    const s2_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_rows = s2_rows;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 20.0, 20.0, "grid_align_items_sized_stretch:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 80.0, 80.0, 60.0, 60.0, "grid_align_items_sized_stretch:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_align_items_sized_stretch:n2");
});

test("official/grid/grid_align_items_baseline_child", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Grid;
    s0.size.width = length(50.0);
    s0.size.height = length(50.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Grid;
    s1.size.width = length(50.0);
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(50.0);
    s2.size.height = length(20.0);
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Grid;
    s3.size.width = length(100.0);
    s3.size.height = length(100.0);
    s3.align_items = .Baseline;
    const n3_kids = [n0, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 50.0, "grid_align_items_baseline_child:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "grid_align_items_baseline_child:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 65.0, 50.0, 20.0, "grid_align_items_baseline_child:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 100.0, 100.0, "grid_align_items_baseline_child:n3");
});

test("official/grid/grid_align_items_baseline_child_multiline", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Grid;
    s0.size.width = length(50.0);
    s0.size.height = length(60.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Grid;
    s1.size.width = length(25.0);
    s1.size.height = length(20.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(25.0);
    s2.size.height = length(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Grid;
    s3.size.width = length(25.0);
    s3.size.height = length(20.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Grid;
    s4.size.width = length(25.0);
    s4.size.height = length(10.0);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Grid;
    s5.size.width = length(50.0);
    s5.flex_wrap = .Wrap;
    const s5_cols = [trackAuto(), trackAuto()];
    s5.grid_template_columns = s5_cols;
    const n5_kids = [n1, n2, n3, n4];
    const n5 = t.newWithChildren(s5, n5_kids) catch unreachable;
    let s6 = Style.default();
    s6.display = .Grid;
    s6.size.width = length(100.0);
    s6.align_items = .Baseline;
    const n6_kids = [n0, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 60.0, "grid_align_items_baseline_child_multiline:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 25.0, 20.0, "grid_align_items_baseline_child_multiline:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 25.0, 0.0, 25.0, 10.0, "grid_align_items_baseline_child_multiline:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 20.0, 25.0, 20.0, "grid_align_items_baseline_child_multiline:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 25.0, 20.0, 25.0, 10.0, "grid_align_items_baseline_child_multiline:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 0.0, 60.0, 50.0, 40.0, "grid_align_items_baseline_child_multiline:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 100.0, 100.0, "grid_align_items_baseline_child_multiline:n6");
});

test("official/grid/grid_auto_fill_fixed_size", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(120.0);
    s9.size.height = length(120.0);
    const s9_cols = [trackLength(40.0), repeatAutoFill(trackLength(40.0))];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 40.0, 0.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 40.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 40.0, 40.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 80.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 80.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 80.0, 40.0, 40.0, "grid_auto_fill_fixed_size:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_auto_fill_fixed_size:n9");
});

test("official/grid/grid_auto_fit_with_empty_auto_track", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Grid;
    s2.size.width = length(120.0);
    s2.size.height = length(120.0);
    s2.justify_content = .SpaceEvenly;
    const s2_cols = [repeatAutoFit(trackLength(40.0))];
    s2.grid_template_columns = s2_cols;
    const s2_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s2.grid_template_rows = s2_rows;
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 13.0, 0.0, 40.0, 40.0, "grid_auto_fit_with_empty_auto_track:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 67.0, 0.0, 40.0, 40.0, "grid_auto_fit_with_empty_auto_track:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_auto_fit_with_empty_auto_track:n2");
});

test("official/grid/grid_fr_fixed_size_no_content_proportions", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Grid;
    s3.size.width = length(200.0);
    const s3_cols = [fr(1.0), fr(2.0), fr(3.0)];
    s3.grid_template_columns = s3_cols;
    const s3_rows = [trackLength(40.0)];
    s3.grid_template_rows = s3_rows;
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 33.0, 40.0, "grid_fr_fixed_size_no_content_proportions:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 33.0, 0.0, 67.0, 40.0, "grid_fr_fixed_size_no_content_proportions:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 100.0, 0.0, 100.0, 40.0, "grid_fr_fixed_size_no_content_proportions:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 200.0, 40.0, "grid_fr_fixed_size_no_content_proportions:n3");
});

test("official/grid/grid_hidden", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .None;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .None;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .None;
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Flex;
    const n7 = t.newLeaf(s7) catch unreachable;
    let s8 = Style.default();
    s8.display = .Flex;
    const n8 = t.newLeaf(s8) catch unreachable;
    let s9 = Style.default();
    s9.display = .Grid;
    s9.size.width = length(120.0);
    s9.size.height = length(120.0);
    const s9_cols = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_columns = s9_cols;
    const s9_rows = [trackLength(40.0), trackLength(40.0), trackLength(40.0)];
    s9.grid_template_rows = s9_rows;
    const n9_kids = [n0, n1, n2, n3, n4, n5, n6, n7, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 40.0, 40.0, "grid_hidden:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 0.0, 0.0, "grid_hidden:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 40.0, 0.0, 40.0, 40.0, "grid_hidden:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 80.0, 0.0, 40.0, 40.0, "grid_hidden:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 0.0, 0.0, 0.0, "grid_hidden:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 0.0, 40.0, 40.0, 40.0, "grid_hidden:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 0.0, 0.0, "grid_hidden:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 40.0, 40.0, 40.0, 40.0, "grid_hidden:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 80.0, 40.0, 40.0, 40.0, "grid_hidden:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 120.0, 120.0, "grid_hidden:n9");
});

test("official/grid/grid_placement_definite_primary", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    t.enableRounding();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.grid_column.start = gridLine(1);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.grid_column.start = gridLine(2);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.grid_column.start = gridLine(1);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.grid_column.start = gridLine(2);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    s4.grid_column.start = gridLine(1);
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Grid;
    s5.size.width = length(200.0);
    s5.size.height = length(200.0);
    const s5_cols = [trackPercent(0.33), trackPercent(0.74)];
    s5.grid_template_columns = s5_cols;
    const n5_kids = [n0, n1, n2, n3, n4];
    const n5 = t.newWithChildren(s5, n5_kids) catch unreachable;
    t.computeLayout(n5, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 66.0, 67.0, "grid_placement_definite_primary:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 66.0, 0.0, 148.0, 67.0, "grid_placement_definite_primary:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 67.0, 66.0, 66.0, "grid_placement_definite_primary:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 66.0, 67.0, 148.0, 66.0, "grid_placement_definite_primary:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 133.0, 66.0, 67.0, "grid_placement_definite_primary:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 0.0, 0.0, 200.0, 200.0, "grid_placement_definite_primary:n5");
});

test("official/grid/grid_percent_tracks_definite_underflow", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Flex;
    const n4 = t.newLeaf(s4) catch unreachable;
    let s5 = Style.default();
    s5.display = .Flex;
    const n5 = t.newLeaf(s5) catch unreachable;
    let s6 = Style.default();
    s6.display = .Grid;
    s6.size.width = length(120.0);
    s6.size.height = length(60.0);
    const s6_cols = [trackPercent(0.1), trackPercent(0.2), trackPercent(0.3)];
    s6.grid_template_columns = s6_cols;
    const s6_rows = [trackPercent(0.3), trackPercent(0.6)];
    s6.grid_template_rows = s6_rows;
    const n6_kids = [n0, n1, n2, n3, n4, n5];
    const n6 = t.newWithChildren(s6, n6_kids) catch unreachable;
    t.computeLayout(n6, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 12.0, 18.0, "grid_percent_tracks_definite_underflow:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 12.0, 0.0, 24.0, 18.0, "grid_percent_tracks_definite_underflow:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 36.0, 0.0, 36.0, 18.0, "grid_percent_tracks_definite_underflow:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 18.0, 12.0, 36.0, "grid_percent_tracks_definite_underflow:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 12.0, 18.0, 24.0, 36.0, "grid_percent_tracks_definite_underflow:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 36.0, 18.0, 36.0, 36.0, "grid_percent_tracks_definite_underflow:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 120.0, 60.0, "grid_percent_tracks_definite_underflow:n6");
});

test("official/block/block_basic", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.width = length(50.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_basic:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 10.0, 50.0, 10.0, "block_basic:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_basic:n2");
});

test("official/block/block_padding_border_fixed_size", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.width = length(50.0);
    s2.size.height = length(50.0);
    s2.padding.left = lpLength(7.0);
    s2.border.left = lpLength(8.0);
    s2.padding.right = lpLength(3.0);
    s2.border.right = lpLength(4.0);
    s2.padding.top = lpLength(1.0);
    s2.border.top = lpLength(2.0);
    s2.padding.bottom = lpLength(5.0);
    s2.border.bottom = lpLength(6.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 15.0, 3.0, 28.0, 10.0, "block_padding_border_fixed_size:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 15.0, 13.0, 28.0, 10.0, "block_padding_border_fixed_size:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 50.0, "block_padding_border_fixed_size:n2");
});

test("official/block/block_padding_border_intrinsic_size", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(50.0);
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.padding.left = lpLength(7.0);
    s2.border.left = lpLength(8.0);
    s2.padding.right = lpLength(3.0);
    s2.border.right = lpLength(4.0);
    s2.padding.top = lpLength(1.0);
    s2.border.top = lpLength(2.0);
    s2.padding.bottom = lpLength(5.0);
    s2.border.bottom = lpLength(6.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 15.0, 3.0, 50.0, 10.0, "block_padding_border_intrinsic_size:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 15.0, 13.0, 50.0, 10.0, "block_padding_border_intrinsic_size:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 72.0, 34.0, "block_padding_border_intrinsic_size:n2");
});

test("official/block/block_margin_x_fixed_auto_left_and_right", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(10.0);
    s0.margin.left = lpaAuto();
    s0.margin.right = lpaAuto();
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.width = length(50.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 15.0, 0.0, 20.0, 10.0, "block_margin_x_fixed_auto_left_and_right:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 10.0, 50.0, 10.0, "block_margin_x_fixed_auto_left_and_right:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_x_fixed_auto_left_and_right:n2");
});

test("official/block/block_margin_x_fixed_auto_left", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.width = length(20.0);
    s0.size.height = length(10.0);
    s0.margin.left = lpaAuto();
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.width = length(50.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 30.0, 0.0, 20.0, 10.0, "block_margin_x_fixed_auto_left:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 10.0, 50.0, 10.0, "block_margin_x_fixed_auto_left:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_x_fixed_auto_left:n2");
});

test("official/block/block_margin_y_collapse_through_positive_and_negative", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Block;
    s0.size.height = length(10.0);
    s0.margin.bottom = lpaLength(-10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(5.0);
    s1.margin.bottom = lpaLength(-4.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.height = length(10.0);
    s2.margin.top = lpaLength(7.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_collapse_through_positive_and_negative:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 5.0, 50.0, 0.0, "block_margin_y_collapse_through_positive_and_negative:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 7.0, 50.0, 10.0, "block_margin_y_collapse_through_positive_and_negative:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 17.0, "block_margin_y_collapse_through_positive_and_negative:n3");
});

test("official/block/block_margin_y_collapse_through_blocked_by_border_top", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Block;
    s0.size.height = length(10.0);
    s0.margin.bottom = lpaLength(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    s1.margin.bottom = lpaLength(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.height = length(10.0);
    s2.margin.top = lpaLength(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_border_top:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 20.0, 50.0, 0.0, "block_margin_y_collapse_through_blocked_by_border_top:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 20.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_border_top:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_margin_y_collapse_through_blocked_by_border_top:n3");
});

test("official/block/block_margin_y_collapse_through_blocked_by_border_bottom", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Block;
    s0.size.height = length(10.0);
    s0.margin.bottom = lpaLength(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    s1.margin.bottom = lpaLength(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.height = length(10.0);
    s2.margin.top = lpaLength(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_border_bottom:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 20.0, 50.0, 0.0, "block_margin_y_collapse_through_blocked_by_border_bottom:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 20.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_border_bottom:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_margin_y_collapse_through_blocked_by_border_bottom:n3");
});

test("official/block/block_margin_y_collapse_through_blocked_by_height", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Block;
    s0.size.height = length(10.0);
    s0.margin.bottom = lpaLength(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.size.height = length(1.0);
    s1.margin.top = lpaLength(10.0);
    s1.margin.bottom = lpaLength(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.height = length(10.0);
    s2.margin.top = lpaLength(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_height:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 20.0, 50.0, 1.0, "block_margin_y_collapse_through_blocked_by_height:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 31.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_height:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 41.0, "block_margin_y_collapse_through_blocked_by_height:n3");
});

test("official/block/block_margin_y_collapse_through_blocked_by_overflow_x_hidden", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Block;
    s0.size.height = length(10.0);
    s0.margin.bottom = lpaLength(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    s1.margin.bottom = lpaLength(10.0);
    s1.overflow.x = .Hidden;
    s1.scrollbar_width = 15.0;
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.height = length(10.0);
    s2.margin.top = lpaLength(10.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_overflow_x_hidden:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 20.0, 50.0, 0.0, "block_margin_y_collapse_through_blocked_by_overflow_x_hidden:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 30.0, 50.0, 10.0, "block_margin_y_collapse_through_blocked_by_overflow_x_hidden:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 40.0, "block_margin_y_collapse_through_blocked_by_overflow_x_hidden:n3");
});

test("official/block/block_margin_y_first_child_collapse_positive_and_negative", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.top = lpaLength(-10.0);
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.height = length(10.0);
    const n3 = t.newLeaf(s3) catch unreachable;
    let s4 = Style.default();
    s4.display = .Block;
    s4.margin.top = lpaLength(5.0);
    const n4_kids = [n3];
    const n4 = t.newWithChildren(s4, n4_kids) catch unreachable;
    let s5 = Style.default();
    s5.display = .Block;
    s5.margin.top = lpaLength(-10.0);
    const n5_kids = [n4];
    const n5 = t.newWithChildren(s5, n5_kids) catch unreachable;
    let s6 = Style.default();
    s6.display = .Flex;
    s6.size.height = length(10.0);
    const n6 = t.newLeaf(s6) catch unreachable;
    let s7 = Style.default();
    s7.display = .Block;
    s7.margin.top = lpaLength(10.0);
    const n7_kids = [n6];
    const n7 = t.newWithChildren(s7, n7_kids) catch unreachable;
    let s8 = Style.default();
    s8.display = .Block;
    s8.margin.top = lpaLength(-5.0);
    const n8_kids = [n7];
    const n8 = t.newWithChildren(s8, n8_kids) catch unreachable;
    let s9 = Style.default();
    s9.display = .Block;
    s9.size.width = length(50.0);
    const n9_kids = [n2, n5, n8];
    const n9 = t.newWithChildren(s9, n9_kids) catch unreachable;
    t.computeLayout(n9, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n4");
    expectNodeRect(t.layout(n5) catch unreachable, 0.0, 5.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n5");
    expectNodeRect(t.layout(n6) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n6");
    expectNodeRect(t.layout(n7) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n7");
    expectNodeRect(t.layout(n8) catch unreachable, 0.0, 20.0, 50.0, 10.0, "block_margin_y_first_child_collapse_positive_and_negative:n8");
    expectNodeRect(t.layout(n9) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_margin_y_first_child_collapse_positive_and_negative:n9");
});

test("official/block/block_margin_y_first_child_collapse_blocked_by_border_top", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.top = lpaLength(10.0);
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_blocked_by_border_top:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_blocked_by_border_top:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 10.0, 50.0, 10.0, "block_margin_y_first_child_collapse_blocked_by_border_top:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_y_first_child_collapse_blocked_by_border_top:n3");
});

test("official/block/block_margin_y_first_child_collapse_blocked_by_overflow_y_hidden", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.top = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.top = lpaLength(10.0);
    s2.overflow.y = .Hidden;
    s2.scrollbar_width = 15.0;
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_first_child_collapse_blocked_by_overflow_y_hidden:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 10.0, 50.0, 10.0, "block_margin_y_first_child_collapse_blocked_by_overflow_y_hidden:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 10.0, 50.0, 20.0, "block_margin_y_first_child_collapse_blocked_by_overflow_y_hidden:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_margin_y_first_child_collapse_blocked_by_overflow_y_hidden:n3");
});

test("official/block/block_margin_y_last_child_collapse_blocked_by_border_bottom", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.bottom = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.bottom = lpaLength(10.0);
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_child_collapse_blocked_by_border_bottom:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_child_collapse_blocked_by_border_bottom:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_child_collapse_blocked_by_border_bottom:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_y_last_child_collapse_blocked_by_border_bottom:n3");
});

test("official/block/block_margin_y_last_child_collapse_blocked_by_overflow_y_scroll", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.bottom = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.bottom = lpaLength(10.0);
    s2.overflow.y = .Scroll;
    s2.scrollbar_width = 15.0;
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 35.0, 10.0, "block_margin_y_last_child_collapse_blocked_by_overflow_y_scroll:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 35.0, 10.0, "block_margin_y_last_child_collapse_blocked_by_overflow_y_scroll:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_y_last_child_collapse_blocked_by_overflow_y_scroll:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_margin_y_last_child_collapse_blocked_by_overflow_y_scroll:n3");
});

test("official/block/block_margin_y_last_granchild_collapse_positive_equal", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Block;
    s1.margin.bottom = lpaLength(10.0);
    const n1_kids = [n0];
    const n1 = t.newWithChildren(s1, n1_kids) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.margin.bottom = lpaLength(10.0);
    const n2_kids = [n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.margin.bottom = lpaLength(10.0);
    const n3_kids = [n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    let s4 = Style.default();
    s4.display = .Block;
    s4.size.width = length(50.0);
    const n4_kids = [n3];
    const n4 = t.newWithChildren(s4, n4_kids) catch unreachable;
    t.computeLayout(n4, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_granchild_collapse_positive_equal:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_granchild_collapse_positive_equal:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_granchild_collapse_positive_equal:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 10.0, "block_margin_y_last_granchild_collapse_positive_equal:n3");
    expectNodeRect(t.layout(n4) catch unreachable, 0.0, 0.0, 50.0, 20.0, "block_margin_y_last_granchild_collapse_positive_equal:n4");
});

test("official/block/block_display_none_with_margin", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .None;
    s0.size.width = length(20.0);
    s0.size.height = length(20.0);
    s0.margin.left = lpaLength(10.0);
    s0.margin.right = lpaLength(10.0);
    s0.margin.top = lpaLength(10.0);
    s0.margin.bottom = lpaLength(10.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Block;
    s2.size.width = length(100.0);
    s2.size.height = length(100.0);
    const n2_kids = [n0, n1];
    const n2 = t.newWithChildren(s2, n2_kids) catch unreachable;
    t.computeLayout(n2, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 0.0, 0.0, 0.0, 0.0, "block_display_none_with_margin:n0");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 10.0, "block_display_none_with_margin:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 0.0, 100.0, 100.0, "block_display_none_with_margin:n2");
});

test("official/block/block_inset_fixed", () => {
    let t = TaffyTree.init();
    defer t.deinit();
    let s0 = Style.default();
    s0.display = .Flex;
    s0.size.height = length(10.0);
    s0.inset.left = lpaLength(2.0);
    s0.inset.top = lpaLength(4.0);
    const n0 = t.newLeaf(s0) catch unreachable;
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.height = length(10.0);
    s1.inset.right = lpaLength(6.0);
    s1.inset.bottom = lpaLength(8.0);
    const n1 = t.newLeaf(s1) catch unreachable;
    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.height = length(10.0);
    s2.inset.left = lpaLength(2.0);
    s2.inset.right = lpaLength(6.0);
    s2.inset.top = lpaLength(4.0);
    s2.inset.bottom = lpaLength(8.0);
    const n2 = t.newLeaf(s2) catch unreachable;
    let s3 = Style.default();
    s3.display = .Block;
    s3.size.width = length(50.0);
    const n3_kids = [n0, n1, n2];
    const n3 = t.newWithChildren(s3, n3_kids) catch unreachable;
    t.computeLayout(n3, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n0) catch unreachable, 2.0, 4.0, 50.0, 10.0, "block_inset_fixed:n0");
    expectNodeRect(t.layout(n1) catch unreachable, -6.0, 2.0, 50.0, 10.0, "block_inset_fixed:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 2.0, 24.0, 50.0, 10.0, "block_inset_fixed:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 0.0, 50.0, 30.0, "block_inset_fixed:n3");
});

// ============================================================================
// Deep Parity Suite: New Capabilities Verification (7 targeted suites, total 71)
// ============================================================================

test("deep/block/nested_empty_collapse_mixed_sign_and_bfc_blocking", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // Multi-level nested empty blocks with mixed positive/negative margins:
    // Top block: h=20, mb=30
    // Empty wrapper (mt=15, mb=-10) -> inner empty leaf (mt=40, mb=-5)
    // Collapsed set between top and bottom: pos=max(30,15,40,25)=40, neg=min(-10,-5)= -10 => resolved = 30!
    // Bottom block: h=20, mt=25 -> y = 20 + 30 = 50, total height = 70.
    let s_top = Style.default();
    s_top.display = .Block;
    s_top.size.height = length(20.0);
    s_top.margin.bottom = lpaLength(30.0);
    const n_top = t.newLeaf(s_top) catch unreachable;

    let s_inner_empty = Style.default();
    s_inner_empty.display = .Block;
    s_inner_empty.margin.top = lpaLength(40.0);
    s_inner_empty.margin.bottom = lpaLength(-5.0);
    const n_inner_empty = t.newLeaf(s_inner_empty) catch unreachable;

    let s_mid_empty = Style.default();
    s_mid_empty.display = .Block;
    s_mid_empty.margin.top = lpaLength(15.0);
    s_mid_empty.margin.bottom = lpaLength(-10.0);
    const mid_kids = [n_inner_empty];
    const n_mid_empty = t.newWithChildren(s_mid_empty, mid_kids) catch unreachable;

    let s_bot = Style.default();
    s_bot.display = .Block;
    s_bot.size.height = length(20.0);
    s_bot.margin.top = lpaLength(25.0);
    const n_bot = t.newLeaf(s_bot) catch unreachable;

    let s_root = Style.default();
    s_root.display = .Block;
    s_root.size.width = length(100.0);
    const root_kids = [n_top, n_mid_empty, n_bot];
    const n_root = t.newWithChildren(s_root, root_kids) catch unreachable;

    t.computeLayout(n_root, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_root) catch unreachable, 0.0, 0.0, 100.0, 70.0, "nested_empty:root");
    expectNodeRect(t.layout(n_top) catch unreachable, 0.0, 0.0, 100.0, 20.0, "nested_empty:top");
    expectNodeRect(t.layout(n_bot) catch unreachable, 0.0, 50.0, 100.0, 20.0, "nested_empty:bot");

    // BFC blocking via overflow: Clip (prevents parent-child top/bottom margin collapse)
    let s_child_bfc = Style.default();
    s_child_bfc.display = .Block;
    s_child_bfc.size.height = length(20.0);
    s_child_bfc.margin.top = lpaLength(12.0);
    s_child_bfc.margin.bottom = lpaLength(8.0);
    const n_child_bfc = t.newLeaf(s_child_bfc) catch unreachable;

    let s_bfc = Style.default();
    s_bfc.display = .Block;
    s_bfc.size.width = length(100.0);
    s_bfc.overflow.y = .Clip;
    s_bfc.margin.top = lpaLength(10.0);
    const bfc_kids = [n_child_bfc];
    const n_bfc = t.newWithChildren(s_bfc, bfc_kids) catch unreachable;

    let s_outer = Style.default();
    s_outer.display = .Block;
    s_outer.size.width = length(100.0);
    const outer_kids = [n_bfc];
    const n_outer = t.newWithChildren(s_outer, outer_kids) catch unreachable;

    t.computeLayout(n_outer, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    // BFC box absorbs child's top (12) and bottom (8) margins -> h = 12 + 20 + 8 = 40; outer absorbs BFC mt=10 -> h = 50
    expectNodeRect(t.layout(n_outer) catch unreachable, 0.0, 0.0, 100.0, 50.0, "bfc_clip:outer");
    expectNodeRect(t.layout(n_bfc) catch unreachable, 0.0, 10.0, 100.0, 40.0, "bfc_clip:bfc");
    expectNodeRect(t.layout(n_child_bfc) catch unreachable, 0.0, 12.0, 100.0, 20.0, "bfc_clip:child");
});

test("deep/block/legacy_text_align_modes", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // LegacyCenter
    let sc1 = Style.default();
    sc1.display = .Block;
    sc1.size.width = length(60.0);
    sc1.size.height = length(20.0);
    const nc1 = t.newLeaf(sc1) catch unreachable;

    // Auto margin overrides legacy text_align (left auto -> pushed to right edge x=140)
    let sc2 = Style.default();
    sc2.display = .Block;
    sc2.size.width = length(60.0);
    sc2.size.height = length(20.0);
    sc2.margin.left = lpaAuto();
    const nc2 = t.newLeaf(sc2) catch unreachable;

    let s_center = Style.default();
    s_center.display = .Block;
    s_center.size.width = length(200.0);
    s_center.text_align = .LegacyCenter;
    const center_kids = [nc1, nc2];
    const n_center = t.newWithChildren(s_center, center_kids) catch unreachable;

    t.computeLayout(n_center, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(nc1) catch unreachable, 70.0, 0.0, 60.0, 20.0, "text_align_center:c1");
    expectNodeRect(t.layout(nc2) catch unreachable, 140.0, 20.0, 60.0, 20.0, "text_align_center:c2");

    // LegacyRight & LegacyLeft
    let sr = Style.default();
    sr.display = .Block;
    sr.size.width = length(50.0);
    sr.size.height = length(10.0);
    const nr = t.newLeaf(sr) catch unreachable;

    let s_right = Style.default();
    s_right.display = .Block;
    s_right.size.width = length(200.0);
    s_right.text_align = .LegacyRight;
    const right_kids = [nr];
    const n_right = t.newWithChildren(s_right, right_kids) catch unreachable;

    t.computeLayout(n_right, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(nr) catch unreachable, 150.0, 0.0, 50.0, 10.0, "text_align_right:child");
});

test("deep/flexbox/multiline_cross_item_baseline_and_outer_propagation", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // Inner wrapped flex container (width=100, align_items=Baseline, flex_wrap=Wrap):
    // Line 1:
    //   item A: w=50, h=40, mt=10 -> ascent = 50, descent = 0
    //   item B: w=50, h=20, mt=5, mb=15 -> ascent = 25, descent = 15
    //   Line 1 max_ascent = 50, max_descent = 15 -> line1_h = 65!
    //   A.y = 50 - 40 = 10; B.y = 50 - 20 = 30.
    // Line 2 (wraps because 50+50+50 > 100):
    //   item C: w=50, h=30 -> ascent = 30
    //   item D: w=50, h=10 -> ascent = 10
    //   Line 2 max_ascent = 30 -> line2_h = 30; C.y = 65 + 0 = 65; D.y = 65 + 20 = 85.
    // Inner container total height = 95, first_baseline_y = 50!
    // Outer flex container (align_items=Baseline) has:
    //   sibling S: w=40, h=70 -> baseline = 70
    //   inner container -> baseline = 50 -> pushed down by 70 - 50 = 20!
    let sa = Style.default();
    sa.display = .Flex;
    sa.size.width = length(50.0);
    sa.size.height = length(40.0);
    sa.margin.top = lpaLength(10.0);
    const na = t.newLeaf(sa) catch unreachable;

    let sb = Style.default();
    sb.display = .Flex;
    sb.size.width = length(50.0);
    sb.size.height = length(20.0);
    sb.margin.top = lpaLength(5.0);
    sb.margin.bottom = lpaLength(15.0);
    const nb = t.newLeaf(sb) catch unreachable;

    let sc = Style.default();
    sc.display = .Flex;
    sc.size.width = length(50.0);
    sc.size.height = length(30.0);
    const nc = t.newLeaf(sc) catch unreachable;

    let sd = Style.default();
    sd.display = .Flex;
    sd.size.width = length(50.0);
    sd.size.height = length(10.0);
    const nd = t.newLeaf(sd) catch unreachable;

    let s_inner = Style.default();
    s_inner.display = .Flex;
    s_inner.flex_wrap = .Wrap;
    s_inner.align_items = .Baseline;
    s_inner.size.width = length(100.0);
    const inner_kids = [na, nb, nc, nd];
    const n_inner = t.newWithChildren(s_inner, inner_kids) catch unreachable;

    let s_sib = Style.default();
    s_sib.display = .Flex;
    s_sib.size.width = length(40.0);
    s_sib.size.height = length(70.0);
    const n_sib = t.newLeaf(s_sib) catch unreachable;

    let s_outer = Style.default();
    s_outer.display = .Flex;
    s_outer.align_items = .Baseline;
    const outer_kids = [n_sib, n_inner];
    const n_outer = t.newWithChildren(s_outer, outer_kids) catch unreachable;

    t.computeLayout(n_outer, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_sib) catch unreachable, 0.0, 0.0, 40.0, 70.0, "flex_bl_multi:sib");
    expectNodeRect(t.layout(n_inner) catch unreachable, 40.0, 20.0, 100.0, 95.0, "flex_bl_multi:inner");
    expectNodeRect(t.layout(na) catch unreachable, 0.0, 10.0, 50.0, 40.0, "flex_bl_multi:a");
    expectNodeRect(t.layout(nb) catch unreachable, 50.0, 30.0, 50.0, 20.0, "flex_bl_multi:b");
    expectNodeRect(t.layout(nc) catch unreachable, 0.0, 65.0, 50.0, 30.0, "flex_bl_multi:c");
    expectNodeRect(t.layout(nd) catch unreachable, 50.0, 85.0, 50.0, 10.0, "flex_bl_multi:d");
});

test("deep/flexbox/minmax_backtracking_with_aspect_ratio", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // Container width=auto, max_width=200 (triggers container max_width backtracking shrink/grow)
    // Item 1: flex_grow=1, aspect_ratio=2.0, max_height=40 -> transferred max_width = 80!
    // Item 2: flex_grow=1, height=40 -> gets remaining 120!
    let s1 = Style.default();
    s1.display = .Flex;
    s1.flex_grow = 1.0;
    s1.aspect_ratio = 2.0;
    s1.max_size.height = length(40.0);
    const n1 = t.newLeaf(s1) catch unreachable;

    let s2 = Style.default();
    s2.display = .Flex;
    s2.flex_grow = 1.0;
    s2.size.height = length(40.0);
    const n2 = t.newLeaf(s2) catch unreachable;

    let s_root = Style.default();
    s_root.display = .Flex;
    s_root.min_size.width = length(200.0);
    const kids = [n1, n2];
    const n_root = t.newWithChildren(s_root, kids) catch unreachable;

    t.computeLayout(n_root, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_root) catch unreachable, 0.0, 0.0, 200.0, 40.0, "flex_ar_bt:root");
    // Per CSSWG #10997 (upstream taffy flexbox.rs:1258), transferred max_size clamps hypothetical main size, not flex_grow
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 100.0, 40.0, "flex_ar_bt:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 100.0, 0.0, 100.0, 40.0, "flex_ar_bt:n2");
});

test("deep/grid/template_areas_named_placement", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // Classic Holy Grail layout via grid-template-areas:
    // "header header"
    // "nav    main"
    // "footer footer"
    let s_hdr = Style.default();
    s_hdr.grid_area = "header";
    const n_hdr = t.newLeaf(s_hdr) catch unreachable;

    let s_nav = Style.default();
    s_nav.grid_area = "nav";
    const n_nav = t.newLeaf(s_nav) catch unreachable;

    let s_main = Style.default();
    s_main.grid_area = "main";
    const n_main = t.newLeaf(s_main) catch unreachable;

    let s_ftr = Style.default();
    s_ftr.grid_area = "footer";
    const n_ftr = t.newLeaf(s_ftr) catch unreachable;

    let s_grid = Style.default();
    s_grid.display = .Grid;
    s_grid.size.width = length(300.0);
    s_grid.size.height = length(200.0);
    const cols = [trackLength(100.0), fr(1.0)];
    const rows = [trackLength(40.0), fr(1.0), trackLength(30.0)];
    const areas = ["header header", "nav main", "footer footer"];
    s_grid.grid_template_columns = cols;
    s_grid.grid_template_rows = rows;
    s_grid.grid_template_areas = areas;
    const kids = [n_hdr, n_nav, n_main, n_ftr];
    const n_grid = t.newWithChildren(s_grid, kids) catch unreachable;

    t.computeLayout(n_grid, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_hdr) catch unreachable, 0.0, 0.0, 300.0, 40.0, "grid_areas:header");
    expectNodeRect(t.layout(n_nav) catch unreachable, 0.0, 40.0, 100.0, 130.0, "grid_areas:nav");
    expectNodeRect(t.layout(n_main) catch unreachable, 100.0, 40.0, 200.0, 130.0, "grid_areas:main");
    expectNodeRect(t.layout(n_ftr) catch unreachable, 0.0, 170.0, 300.0, 30.0, "grid_areas:footer");
});

test("deep/grid/named_grid_lines_and_named_span", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // Columns: [left] 50px [content-start] 100px [mid] 150px [content-end]
    // Rows:    [top] 30px [body] 70px [bottom]
    let s1 = Style.default();
    s1.grid_column.start = gridNamedLine("content-start", 1);
    s1.grid_column.end = gridNamedLine("content-end", 1);
    s1.grid_row.start = gridNamedLine("top", 1);
    s1.grid_row.end = gridNamedLine("bottom", 1);
    const n1 = t.newLeaf(s1) catch unreachable;

    let s2 = Style.default();
    s2.grid_column.start = gridNamedLine("left", 1);
    s2.grid_column.end = gridNamedSpan("mid", 1);
    s2.grid_row.start = gridNamedLine("body", 1);
    s2.grid_row.end = gridNamedLine("bottom", 1);
    const n2 = t.newLeaf(s2) catch unreachable;

    let s_grid = Style.default();
    s_grid.display = .Grid;
    const cols = [trackLength(50.0), trackLength(100.0), trackLength(150.0)];
    const rows = [trackLength(30.0), trackLength(70.0)];
    const col_names = [
        namedGridLine("left", 1),
        namedGridLine("content-start", 2),
        namedGridLine("mid", 3),
        namedGridLine("content-end", 4),
    ];
    const row_names = [
        namedGridLine("top", 1),
        namedGridLine("body", 2),
        namedGridLine("bottom", 3),
    ];
    s_grid.grid_template_columns = cols;
    s_grid.grid_template_rows = rows;
    s_grid.grid_template_column_names = col_names;
    s_grid.grid_template_row_names = row_names;
    const kids = [n1, n2];
    const n_grid = t.newWithChildren(s_grid, kids) catch unreachable;

    t.computeLayout(n_grid, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_grid) catch unreachable, 0.0, 0.0, 300.0, 100.0, "grid_named_lines:root");
    expectNodeRect(t.layout(n1) catch unreachable, 50.0, 0.0, 250.0, 100.0, "grid_named_lines:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 0.0, 30.0, 150.0, 70.0, "grid_named_lines:n2");
});

test("deep/grid/same_track_and_cross_track_baseline_alignment", () => {
    let t = TaffyTree.init();
    defer t.deinit();

    // 2 columns (60px, 60px), 2 auto rows, align_items = Baseline
    // Item 1 (col 1, row 1): h=50 -> baseline=50 -> row 0 max_ascent=50
    // Item 2 (col 2, row 1..3 spanning 2 rows): h=20, mt=10 -> ascent=30, shim=20 -> y=10+20=30!
    // Item 3 (col 1, row 2): h=30 -> row 1 starts at y=50, item 3 at y=50, h=30
    let s1 = Style.default();
    s1.display = .Flex;
    s1.size.width = length(60.0);
    s1.size.height = length(50.0);
    s1.grid_column.start = gridLine(1);
    s1.grid_row.start = gridLine(1);
    const n1 = t.newLeaf(s1) catch unreachable;

    let s2 = Style.default();
    s2.display = .Flex;
    s2.size.width = length(60.0);
    s2.size.height = length(20.0);
    s2.margin.top = lpaLength(10.0);
    s2.grid_column.start = gridLine(2);
    s2.grid_row.start = gridLine(1);
    s2.grid_row.end = gridLine(3);
    const n2 = t.newLeaf(s2) catch unreachable;

    let s3 = Style.default();
    s3.display = .Flex;
    s3.size.width = length(60.0);
    s3.size.height = length(30.0);
    s3.grid_column.start = gridLine(1);
    s3.grid_row.start = gridLine(2);
    const n3 = t.newLeaf(s3) catch unreachable;

    let s_grid = Style.default();
    s_grid.display = .Grid;
    s_grid.align_items = .Baseline;
    const cols = [trackLength(60.0), trackLength(60.0)];
    const rows = [trackAuto(), trackAuto()];
    s_grid.grid_template_columns = cols;
    s_grid.grid_template_rows = rows;
    const kids = [n1, n2, n3];
    const n_grid = t.newWithChildren(s_grid, kids) catch unreachable;

    t.computeLayout(n_grid, Size<AvailableSpace>{ width: AvailableSpace.maxContent(), height: AvailableSpace.maxContent() }) catch unreachable;
    expectNodeRect(t.layout(n_grid) catch unreachable, 0.0, 0.0, 120.0, 80.0, "grid_bl:root");
    expectNodeRect(t.layout(n1) catch unreachable, 0.0, 0.0, 60.0, 50.0, "grid_bl:n1");
    expectNodeRect(t.layout(n2) catch unreachable, 60.0, 30.0, 60.0, 20.0, "grid_bl:n2");
    expectNodeRect(t.layout(n3) catch unreachable, 0.0, 50.0, 60.0, 30.0, "grid_bl:n3");
});

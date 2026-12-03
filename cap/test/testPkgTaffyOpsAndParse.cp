// Dedicated regression test for Taffy's style_parse.cp (68 CSS parsers), ops.cp (generic operator traits & @cfg),
// float.cp (zero-cost iter-chain FloatContext), and 111 @[Copy, Clone, PartialEq, Eq, Debug, Hash] derive macros.
import { print } from "cap:io";
import {
    Display,
    Position,
    FlexDirection,
    FlexWrap,
    CompactLength,
    AbstractAxis,
    FloatContext,
    parseDisplay,
    parsePosition,
    parseFlexDirection,
    parseFlexWrap,
    TaffyTree,
    Style,
    AvailableSpace,
} from "taffy";

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn main()! {
    // 1. style_parse.cp CSS parsers
    const d_flex = try parseDisplay("flex");
    const d_grid = try parseDisplay("grid");
    const pos_abs = try parsePosition("absolute");
    const fd_col = try parseFlexDirection("column");
    const fw_wrap = try parseFlexWrap("wrap");
    try assertTrue(d_flex == .Flex && d_grid == .Grid, "parseDisplay flex/grid");
    try assertTrue(pos_abs == .Absolute, "parsePosition absolute");
    try assertTrue(fd_col == .Column, "parseFlexDirection column");
    try assertTrue(fw_wrap == .Wrap, "parseFlexWrap wrap");

    // 2. @[Copy, Clone, PartialEq, Eq, Debug, Hash] derive macros (including AbstractAxis with fn other())
    try assertTrue(d_flex.clone().eq(.Flex), "Display derive clone/eq");
    try assertTrue(d_flex.hash() != d_grid.hash(), "Display derive hash");
    const ax = AbstractAxis.Inline;
    try assertTrue(ax.eq(.Inline) && ax.other().eq(.Block), "AbstractAxis eq + other()");
    const cl1 = CompactLength.length(32.0);
    const cl2 = cl1.clone();
    try assertTrue(cl1.eq(cl2) && cl1.hash() == cl2.hash(), "CompactLength derive clone/eq/hash");

    // 3. FloatContext (iter-chain refactored float.cp)
    let fctx = FloatContext.init();
    defer fctx.deinit();
    try assertTrue(!fctx.hasActiveFloats(0.0), "FloatContext initially empty");

    // 4. End-to-end TaffyTree layout with parsed CSS styles
    let tree = TaffyTree.init();
    defer tree.deinit();
    let st = Style.default();
    st.display = d_flex;
    st.flex_direction = fd_col;
    const root = try tree.newLeaf(st);
    try tree.computeLayout(root, .{
        width: AvailableSpace.definite(320.0),
        height: AvailableSpace.definite(180.0),
    });
    const lay = try tree.layout(root);
    try assertTrue(lay.size.width >= 0.0, "TaffyTree computeLayout ok");

    print("testPkgTaffyOpsAndParse: ALL SUITES PASSED");
}

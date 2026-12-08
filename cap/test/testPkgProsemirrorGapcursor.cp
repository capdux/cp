import {
    NodeTypeSpec,
    GapNode,
    gapCursor,
    resolvePos,
    gapCursorValid,
    findGapCursorFrom,
    gapCursorNew,
    gapCursorEq,
    gapCursorToJson,
    gapCursorFromJson,
    gapCursorGetBookmark,
    gapBookmarkMap,
    createSelectionBetween,
    handleKeyDown,
    handleClick,
    beforeinput,
    drawGapCursor
} from "prosemirror-gapcursor";
const std = @import("std");

fn main(): !void {
    const plugin = gapCursor();
    if (!plugin.enabled) return error.PluginDisabled;

    // Document containing two horizontal rules (atom block nodes) separated by a gap
    const hrSpec = NodeTypeSpec { isAtom: true, inlineContent: false, selectable: true };
    const pSpec = NodeTypeSpec { isTextblock: true, inlineContent: true };
    const emptyChildren: [0]GapNode = [];
    const hr1 = GapNode { name: "horizontal_rule", spec: hrSpec, children: emptyChildren[0..] };
    const hr2 = GapNode { name: "horizontal_rule", spec: hrSpec, children: emptyChildren[0..] };
    const para = GapNode { name: "paragraph", spec: pSpec, children: emptyChildren[0..] };
    const docChildren: [3]GapNode = [hr1, hr2, para];
    const doc = GapNode { name: "doc", spec: NodeTypeSpec { defaultChildIsTextblock: true }, children: docChildren[0..] };

    // Pos 0 (before hr1), Pos 1 (between hr1 and hr2) are valid gap cursors
    const rp0 = resolvePos(&doc, 0);
    if (!gapCursorValid(&rp0)) return error.ExpectedValidAt0;
    const rp1 = resolvePos(&doc, 1);
    if (!gapCursorValid(&rp1)) return error.ExpectedValidAt1;
    // Pos 2 (between hr2 and paragraph) is NOT closedAfter because paragraph has inlineContent
    const rp2 = resolvePos(&doc, 2);
    if (gapCursorValid(&rp2)) return error.ExpectedInvalidBeforePara;

    // findGapCursorFrom
    const foundRight = findGapCursorFrom(&doc, 0, 1, true) orelse return error.ExpectedFoundRight;
    if (foundRight != 1) return error.BadFoundRight;
    const foundLeft = findGapCursorFrom(&doc, 1, -1, true) orelse return error.ExpectedFoundLeft;
    if (foundLeft != 0) return error.BadFoundLeft;

    // Selection & JSON & Bookmark
    const gc = gapCursorNew(1);
    if (!gapCursorEq(gc, gapCursorNew(1)) || gapCursorEq(gc, gapCursorNew(0))) return error.BadEq;
    let jbuf: [64]u8 = undefined;
    const jstr = try gapCursorToJson(gc, jbuf[0..]);
    if (!std.mem.eql(u8, jstr, "{\"type\":\"gapcursor\",\"pos\":1}")) return error.BadJson;
    const parsed = try gapCursorFromJson(1);
    if (parsed.head != 1) return error.BadFromJson;
    const bm = gapBookmarkMap(gapCursorGetBookmark(gc), 2);
    if (bm.pos != 3) return error.BadBookmark;

    // Plugin handlers
    if (createSelectionBetween(&doc, 1, 1) == null) return error.BadCreateSel;
    if (createSelectionBetween(&doc, 0, 1) != null) return error.ExpectedNullNonEmpty;
    const arrowRes = handleKeyDown(&doc, "ArrowRight", 0, 0, false, false) orelse return error.ExpectedArrowRight;
    if (arrowRes.head != 1) return error.BadArrowRight;
    if (handleClick(&doc, true, 1, false) == null) return error.ExpectedClickGap;
    if (handleClick(&doc, true, 1, true) != null) return error.ExpectedNoClickOnSelectable;
    if ((beforeinput("insertCompositionText", gc) orelse 0) != 2) return error.BadBeforeInput;
    const deco = drawGapCursor(gc) orelse return error.ExpectedDeco;
    if (!std.mem.eql(u8, deco.className, "ProseMirror-gapcursor") || deco.pos != 1) return error.BadDeco;
}

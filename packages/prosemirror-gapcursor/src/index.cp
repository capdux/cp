// Source: npm/prosemirror-gapcursor@1.4.1 (https://github.com/prosemirror/prosemirror-gapcursor, MIT) | Upstream LOC: 232 -> CP LOC: 267 (115.1%)
const std = @import("std");
import { NodeTypeSpec, GapNode, ResolvedPos, GapCursor, GapBookmark, gapNodeSize, resolvePos, needsGap, closedBefore, closedAfter, gapCursorNew, gapCursorEq, gapCursorToJson, gapCursorFromJson, gapCursorGetBookmark, gapBookmarkMap, gapCursorValid, findGapCursorFrom } from "./gapcursor.cp";

pub { NodeTypeSpec, GapNode, ResolvedPos, GapCursor, GapBookmark, gapNodeSize, resolvePos, needsGap, closedBefore, closedAfter, gapCursorNew, gapCursorEq, gapCursorToJson, gapCursorFromJson, gapCursorGetBookmark, gapBookmarkMap, gapCursorValid, findGapCursorFrom };

pub struct GapCursorDecoration {
    pos: usize,
    className: string,
    key: string,
}

pub struct GapCursorPlugin {
    name: string = "gapcursor",
    enabled: bool = true,
}

pub fn gapCursor(): GapCursorPlugin {
    return GapCursorPlugin {};
}

pub fn createSelectionBetween(doc: *const GapNode, anchorPos: usize, headPos: usize): GapCursor? {
    if (anchorPos != headPos) return null;
    const rp = resolvePos(doc, headPos);
    return if (gapCursorValid(&rp)) gapCursorNew(headPos) else null;
}

pub fn handleKeyDown(doc: *const GapNode, key: string, selFrom: usize, selTo: usize, isTextSel: bool, atEndOfTextblock: bool): GapCursor? {
    let dir: i32 = 0;
    if (std.mem.eql(u8, key, "ArrowLeft") || std.mem.eql(u8, key, "ArrowUp")) dir = -1;
    else if (std.mem.eql(u8, key, "ArrowRight") || std.mem.eql(u8, key, "ArrowDown")) dir = 1;
    else return null;

    let start = if (dir > 0) selTo else selFrom;
    let mustMove = selFrom == selTo;
    if (isTextSel) {
        if (!atEndOfTextblock) return null;
        mustMove = false;
        if (dir > 0) start += 1 else if (start > 0) start -= 1;
    }
    const found = findGapCursorFrom(doc, start, dir, mustMove) orelse return null;
    return gapCursorNew(found);
}

pub fn handleClick(doc: *const GapNode, editable: bool, pos: usize, clickedInsideSelectable: bool): GapCursor? {
    if (!editable || clickedInsideSelectable) return null;
    const rp = resolvePos(doc, pos);
    if (!gapCursorValid(&rp)) return null;
    return gapCursorNew(pos);
}

pub fn beforeinput(inputType: string, activeGap: GapCursor?): usize? {
    if (!std.mem.eql(u8, inputType, "insertCompositionText")) return null;
    const gc = activeGap orelse return null;
    return gc.anchor + 1;
}

pub fn drawGapCursor(activeGap: GapCursor?): GapCursorDecoration? {
    const gc = activeGap orelse return null;
    return GapCursorDecoration { pos: gc.head, className: "ProseMirror-gapcursor", key: "gapcursor" };
}

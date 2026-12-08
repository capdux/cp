// Type definitions for CP

import { NodeTypeSpec, GapNode, ResolvedPos, GapCursor, GapBookmark, gapNodeSize, resolvePos, needsGap, closedBefore, closedAfter, gapCursorNew, gapCursorEq, gapCursorToJson, gapCursorFromJson, gapCursorGetBookmark, gapBookmarkMap, gapCursorValid, findGapCursorFrom } from "./gapcursor.cp";
export class GapCursorDecoration {
    pos: usize,
    className: string,
    key: string,
}

export class GapCursorPlugin {
    name: string,
    enabled: bool,
}

export fn gapCursor(): GapCursorPlugin;
export fn createSelectionBetween(doc: &GapNode, anchorPos: usize, headPos: usize): GapCursor?;
export fn handleKeyDown(doc: &GapNode, key: string, selFrom: usize, selTo: usize, isTextSel: bool, atEndOfTextblock: bool): GapCursor?;
export fn handleClick(doc: &GapNode, editable: bool, pos: usize, clickedInsideSelectable: bool): GapCursor?;
export fn beforeinput(inputType: string, activeGap: GapCursor?): usize?;
export fn drawGapCursor(activeGap: GapCursor?): GapCursorDecoration?;

# prosemirror-gapcursor@1.4.1 (Agent Quickref)

> ProseMirror gap cursor selection, validity/search algorithms, bookmarking, and key/click/composition plugin handlers | License: MIT
> Import: `import { ... } from "prosemirror-gapcursor";` | Full types: `src/index.d.cp`

## Functions
- `export fn gapCursor(): GapCursorPlugin;`
- `export fn createSelectionBetween(doc: &GapNode, anchorPos: usize, headPos: usize): GapCursor?;`
- `export fn handleKeyDown(doc: &GapNode, key: string, selFrom: usize, selTo: usize, isTextSel: bool, atEndOfTextblock: bool): GapCursor?;`
- `export fn handleClick(doc: &GapNode, editable: bool, pos: usize, clickedInsideSelectable: bool): GapCursor?;`
- `export fn beforeinput(inputType: string, activeGap: GapCursor?): usize?;`
- `export fn drawGapCursor(activeGap: GapCursor?): GapCursorDecoration?;`

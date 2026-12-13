[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prosemirror-gapcursor

> Version: `1.4.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ProseMirror gap cursor selection, validity/search algorithms, bookmarking, and key/click/composition plugin handlers

## Install & Import

```bash
cap add prosemirror-gapcursor
```

```cp
import { gapCursor } from "prosemirror-gapcursor";
```

## Core Exported API

- `export class GapCursorDecoration`
- `export class GapCursorPlugin`
- `export fn gapCursor(): GapCursorPlugin;`
- `export fn createSelectionBetween(doc: &GapNode, anchorPos: usize, headPos: usize): GapCursor?;`
- `export fn handleKeyDown(doc: &GapNode, key: string, selFrom: usize, selTo: usize, isTextSel: bool, atEndOfTextblock: bool): GapCursor?;`
- `export fn handleClick(doc: &GapNode, editable: bool, pos: usize, clickedInsideSelectable: bool): GapCursor?;`
- `export fn beforeinput(inputType: string, activeGap: GapCursor?): usize?;`
- `export fn drawGapCursor(activeGap: GapCursor?): GapCursorDecoration?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`prosemirror-gapcursor@1.4.1`) (https://github.com/prosemirror/prosemirror-gapcursor), License: MIT

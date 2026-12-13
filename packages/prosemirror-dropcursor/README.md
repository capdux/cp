[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prosemirror-dropcursor

> Version: `1.8.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ProseMirror drop cursor plugin computing block/inline drop overlay geometry and drag lifecycle state

## Install & Import

```bash
cap add prosemirror-dropcursor
```

```cp
import { dropCursor } from "prosemirror-dropcursor";
```

## Core Exported API

- `export class DropCursorOptions`
- `export class Rect`
- `export class PosAtCoords`
- `export class DragEvent`
- `export class DropNodeInfo`
- `export class OverlayStyle`
- `export class EditorMetrics`
- `export class DropCursorView`
- `export fn dropCursor(options: DropCursorOptions): DropCursorView;`
- `export fn destroy(view: &mut DropCursorView);`
- `export fn computeTarget(metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, disablePred: ((PosAtCoords, DragEvent) => bool)?, event: DragEvent): usize?;`
- `export fn updateOverlay(view: &mut DropCursorView, metrics: EditorMetrics, parentInlineContent: bool, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect);`
- `export fn setCursor(view: &mut DropCursorView, pos: usize?, metrics: EditorMetrics, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect?);`
- `export fn scheduleRemoval(view: &mut DropCursorView, nowMs: u64, timeoutMs: u64);`
- `export fn tickRemoval(view: &mut DropCursorView, nowMs: u64): bool;`
- `export fn update(view: &mut DropCursorView, metrics: EditorMetrics, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect);`
- `export fn dragover(view: &mut DropCursorView, metrics: EditorMetrics, event: DragEvent, posInfo: PosAtCoords?, nodeInfo: DropNodeInfo?, beforeNode: DropNodeInfo?, afterNode: DropNodeInfo?, coordsAtPos: Rect, nowMs: u64);`
- `export fn dragend(view: &mut DropCursorView, nowMs: u64);`
- `export fn drop(view: &mut DropCursorView, nowMs: u64);`
- `export fn dragleave(view: &mut DropCursorView, event: DragEvent);`
- `export fn overlayClassFor(isBlock: bool): string;`
- `export fn isDropEventName(name: string): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`prosemirror-dropcursor@1.8.4`) (https://code.haverbeke.berlin/prosemirror/prosemirror-dropcursor), License: MIT

[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prosemirror-dropcursor

> 版本：`1.8.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ProseMirror drop cursor plugin computing block/inline drop overlay geometry and drag lifecycle state

## 安装与导入

```bash
cap add prosemirror-dropcursor
```

```cp
import { dropCursor } from "prosemirror-dropcursor";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`npm` (`prosemirror-dropcursor@1.8.4`)，许可证：MIT

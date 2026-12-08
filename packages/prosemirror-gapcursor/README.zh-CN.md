[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prosemirror-gapcursor

> 版本：`1.4.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ProseMirror gap cursor selection, validity/search algorithms, bookmarking, and key/click/composition plugin handlers

## 安装与导入

```bash
cap add prosemirror-gapcursor
```

```cp
import { gapCursor } from "prosemirror-gapcursor";
```

## 核心导出 API

- `export fn gapCursor(): GapCursorPlugin;`
- `export fn createSelectionBetween(doc: &GapNode, anchorPos: usize, headPos: usize): GapCursor?;`
- `export fn handleKeyDown(doc: &GapNode, key: string, selFrom: usize, selTo: usize, isTextSel: bool, atEndOfTextblock: bool): GapCursor?;`
- `export fn handleClick(doc: &GapNode, editable: bool, pos: usize, clickedInsideSelectable: bool): GapCursor?;`
- `export fn beforeinput(inputType: string, activeGap: GapCursor?): usize?;`
- `export fn drawGapCursor(activeGap: GapCursor?): GapCursorDecoration?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`prosemirror-gapcursor@1.4.1`)，许可证：MIT

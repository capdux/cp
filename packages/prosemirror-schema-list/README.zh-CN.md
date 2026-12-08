[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prosemirror-schema-list

> 版本：`1.6.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ProseMirror list node specs (ordered_list, bullet_list, list_item) and list manipulation commands (wrap, split, lift, sink)

## 安装与导入

```bash
cap add prosemirror-schema-list
```

```cp
import { orderedListToDOM } from "prosemirror-schema-list";
```

## 核心导出 API

- `export enum NodeKind`
- `export fn orderedListToDOM(order: i64): DOMOutputSpec;`
- `export fn bulletListToDOM(): DOMOutputSpec;`
- `export fn listItemToDOM(): DOMOutputSpec;`
- `export fn parseOrderedListStart(startAttr: string?): i64;`
- `export fn schemaNodeMapDeinit(map: &mut SchemaNodeMap, allocator: std.mem.Allocator);`
- `export fn schemaNodeMapGet(map: &SchemaNodeMap, name: string): NodeSpec?;`
- `export fn addListNodes(allocator: std.mem.Allocator, existing: &[]NodeSpec, itemContent: string, listGroup: string?): !SchemaNodeMap;`
- `export fn listNodeDeinit(node: &mut ListNode, allocator: std.mem.Allocator);`
- `export fn listNodeClone(allocator: std.mem.Allocator, node: &ListNode): !ListNode;`
- `export fn isListKind(kind: NodeKind): bool;`
- `export fn isItemKind(itemKinds: &[]NodeKind, kind: NodeKind): bool;`
- `export fn nodeSize(node: &ListNode): usize;`
- `export fn wrapRangeInList(allocator: std.mem.Allocator, parent: &mut ListNode, startIndex: usize, endIndex: usize, listKind: NodeKind, order: i64, apply: bool): !bool;`
- `export fn wrapInList(allocator: std.mem.Allocator, doc: &mut ListNode, range: SelectionRange, listKind: NodeKind, order: i64, dispatch: bool): !bool;`
- `export fn splitListItem(allocator: std.mem.Allocator, list: &mut ListNode, itemIndex: usize, offset: usize, itemKinds: &[]NodeKind, keepMarks: bool, activeMarks: string, dispatch: bool): !bool;`
- `export fn splitListItemKeepMarks(allocator: std.mem.Allocator, list: &mut ListNode, itemIndex: usize, offset: usize, itemKinds: &[]NodeKind, storedMarks: string, dispatch: bool): !bool;`
- `export fn liftOutOfList(allocator: std.mem.Allocator, doc: &mut ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;`
- `export fn liftListItem(allocator: std.mem.Allocator, doc: &mut ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;`
- `export fn sinkListItem(allocator: std.mem.Allocator, list: &mut ListNode, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`prosemirror-schema-list@1.6.1`)，许可证：MIT

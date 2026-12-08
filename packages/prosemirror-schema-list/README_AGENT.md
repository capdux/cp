# prosemirror-schema-list@1.6.1 (Agent Quickref)

> ProseMirror list node specs (ordered_list, bullet_list, list_item) and list manipulation commands (wrap, split, lift, sink) | License: MIT
> Import: `import { ... } from "prosemirror-schema-list";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum NodeKind`

## Functions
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

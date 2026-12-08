// Type definitions for CP

export class DOMOutputSpec {
    tag: string,
    hasStartAttr: bool,
    startAttr: i64,
    contentHole: bool,
}

export class NodeSpec {
    name: string,
    tag: string,
    content: string,
    group: string?,
    defining: bool,
    defaultOrder: i64,
    hasOrderAttr: bool,
}

export fn orderedListToDOM(order: i64): DOMOutputSpec;
export fn bulletListToDOM(): DOMOutputSpec;
export fn listItemToDOM(): DOMOutputSpec;
export fn parseOrderedListStart(startAttr: string?): i64;
export class SchemaNodeMap {
    specs: std.ArrayListUnmanaged(NodeSpec),
}

export fn schemaNodeMapDeinit(map: &mut SchemaNodeMap, allocator: std.mem.Allocator);
export fn schemaNodeMapGet(map: &SchemaNodeMap, name: string): NodeSpec?;
export fn addListNodes(allocator: std.mem.Allocator, existing: &[]NodeSpec, itemContent: string, listGroup: string?): !SchemaNodeMap;
export enum NodeKind {
    doc,
    paragraph,
    ordered_list,
    bullet_list,
    list_item,
    blockquote
}

export class ListNode {
    kind: NodeKind,
    order: i64,
    text: string,
    marks: string,
    children: std.ArrayListUnmanaged(ListNode),
}

export fn listNodeDeinit(node: &mut ListNode, allocator: std.mem.Allocator);
export fn listNodeClone(allocator: std.mem.Allocator, node: &ListNode): !ListNode;
export fn isListKind(kind: NodeKind): bool;
export fn isItemKind(itemKinds: &[]NodeKind, kind: NodeKind): bool;
export fn nodeSize(node: &ListNode): usize;
export class SelectionRange {
    parentIdx: usize,
    startIndex: usize,
    endIndex: usize,
    cursorOffset: usize,
    keepMarks: string,
}

export fn wrapRangeInList(allocator: std.mem.Allocator, parent: &mut ListNode, startIndex: usize, endIndex: usize, listKind: NodeKind, order: i64, apply: bool): !bool;
export fn wrapInList(allocator: std.mem.Allocator, doc: &mut ListNode, range: SelectionRange, listKind: NodeKind, order: i64, dispatch: bool): !bool;
export fn splitListItem(allocator: std.mem.Allocator, list: &mut ListNode, itemIndex: usize, offset: usize, itemKinds: &[]NodeKind, keepMarks: bool, activeMarks: string, dispatch: bool): !bool;
export fn splitListItemKeepMarks(allocator: std.mem.Allocator, list: &mut ListNode, itemIndex: usize, offset: usize, itemKinds: &[]NodeKind, storedMarks: string, dispatch: bool): !bool;
export fn liftOutOfList(allocator: std.mem.Allocator, doc: &mut ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;
export fn liftListItem(allocator: std.mem.Allocator, doc: &mut ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;
export fn sinkListItem(allocator: std.mem.Allocator, list: &mut ListNode, startIndex: usize, endIndex: usize, itemKinds: &[]NodeKind, dispatch: bool): !bool;

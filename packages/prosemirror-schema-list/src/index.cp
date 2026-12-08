// Source: npm/prosemirror-schema-list@1.6.1 (https://code.haverbeke.berlin/prosemirror/prosemirror-schema-list, MIT) | Upstream LOC: 277 -> CP LOC: 292 (105.4%)
const std = @import("std");

pub struct DOMOutputSpec {
    tag: string,
    hasStartAttr: bool = false,
    startAttr: i64 = 1,
    contentHole: bool = true,
}

pub struct NodeSpec {
    name: string,
    tag: string,
    content: string = "",
    group: string? = null,
    defining: bool = false,
    defaultOrder: i64 = 1,
    hasOrderAttr: bool = false,
}

pub const orderedList: NodeSpec = NodeSpec {
    name: "ordered_list",
    tag: "ol",
    content: "list_item+",
    defining: false,
    defaultOrder: 1,
    hasOrderAttr: true,
};

pub const bulletList: NodeSpec = NodeSpec {
    name: "bullet_list",
    tag: "ul",
    content: "list_item+",
    defining: false,
};

pub const listItem: NodeSpec = NodeSpec {
    name: "list_item",
    tag: "li",
    content: "",
    defining: true,
};

pub fn orderedListToDOM(order: i64): DOMOutputSpec {
    if (order == 1) return DOMOutputSpec { tag: "ol", hasStartAttr: false, startAttr: 1, contentHole: true };
    return DOMOutputSpec { tag: "ol", hasStartAttr: true, startAttr: order, contentHole: true };
}

pub fn bulletListToDOM(): DOMOutputSpec {
    return DOMOutputSpec { tag: "ul", contentHole: true };
}

pub fn listItemToDOM(): DOMOutputSpec {
    return DOMOutputSpec { tag: "li", contentHole: true };
}

pub fn parseOrderedListStart(startAttr: string?): i64 {
    const raw = startAttr orelse return 1;
    return std.fmt.parseInt(i64, raw, 10) catch 1;
}

pub struct SchemaNodeMap {
    specs: std.ArrayListUnmanaged(NodeSpec) = .empty,
}

pub fn schemaNodeMapDeinit(map: *SchemaNodeMap, allocator: std.mem.Allocator) {
    map.specs.deinit(allocator);
}

pub fn schemaNodeMapGet(map: *const SchemaNodeMap, name: string): NodeSpec? {
    for (spec of map.specs.items) {
        if (std.mem.eql(u8, spec.name, name)) return spec;
    }
    return null;
}

pub fn addListNodes(allocator: std.mem.Allocator, existing: []const NodeSpec, itemContent: string, listGroup: string?): !SchemaNodeMap {
    let out = SchemaNodeMap {};
    errdefer out.specs.deinit(allocator);
    for (spec of existing) {
        try out.specs.append(allocator, spec);
    }
    let ol = orderedList;
    ol.content = "list_item+";
    ol.group = listGroup;
    let ul = bulletList;
    ul.content = "list_item+";
    ul.group = listGroup;
    let li = listItem;
    li.content = itemContent;
    try out.specs.append(allocator, ol);
    try out.specs.append(allocator, ul);
    try out.specs.append(allocator, li);
    return out;
}

pub enum NodeKind {
    doc,
    paragraph,
    ordered_list,
    bullet_list,
    list_item,
    blockquote,
}

pub struct ListNode {
    kind: NodeKind,
    order: i64 = 1,
    text: string = "",
    marks: string = "",
    children: std.ArrayListUnmanaged(ListNode) = .empty,
}

pub fn listNodeDeinit(node: *ListNode, allocator: std.mem.Allocator) {
    for (*child of node.children.items) {
        listNodeDeinit(&child, allocator);
    }
    node.children.deinit(allocator);
}

pub fn listNodeClone(allocator: std.mem.Allocator, node: *const ListNode): !ListNode {
    let copy = ListNode { kind: node.kind, order: node.order, text: node.text, marks: node.marks };
    errdefer listNodeDeinit(&copy, allocator);
    for (child of node.children.items) {
        try copy.children.append(allocator, try listNodeClone(allocator, &child));
    }
    return copy;
}

pub fn isListKind(kind: NodeKind): bool {
    return kind == NodeKind.ordered_list || kind == NodeKind.bullet_list;
}

pub fn isItemKind(itemKinds: []const NodeKind, kind: NodeKind): bool {
    for (k of itemKinds) {
        if (k == kind) return true;
    }
    return false;
}

pub fn nodeSize(node: *const ListNode): usize {
    if (node.kind == NodeKind.paragraph) return node.text.len + 2;
    let total: usize = 2;
    for (child of node.children.items) {
        total += nodeSize(&child);
    }
    return total;
}

pub struct SelectionRange {
    parentIdx: usize = 0,
    startIndex: usize = 0,
    endIndex: usize = 1,
    cursorOffset: usize = 0,
    keepMarks: string = "",
}

pub fn wrapRangeInList(allocator: std.mem.Allocator, parent: *ListNode, startIndex: usize, endIndex: usize, listKind: NodeKind, order: i64, apply: bool): !bool {
    if (!isListKind(listKind)) return false;
    if (startIndex >= endIndex || endIndex > parent.children.items.len) return false;
    if (!apply) return true;

    let listNode = ListNode { kind: listKind, order: order };
    errdefer listNodeDeinit(&listNode, allocator);

    let i = startIndex;
    while (i < endIndex) {
        let item = ListNode { kind: NodeKind.list_item };
        errdefer listNodeDeinit(&item, allocator);
        const child = parent.children.items[i];
        try item.children.append(allocator, child);
        try listNode.children.append(allocator, item);
        i += 1;
    }

    const count = endIndex - startIndex;
    parent.children.items[startIndex] = listNode;
    let shift = startIndex + 1;
    while (shift + count - 1 < parent.children.items.len) {
        parent.children.items[shift] = parent.children.items[shift + count - 1];
        shift += 1;
    }
    parent.children.items.len -= (count - 1);
    return true;
}

pub fn wrapInList(allocator: std.mem.Allocator, doc: *ListNode, range: SelectionRange, listKind: NodeKind, order: i64, dispatch: bool): !bool {
    return wrapRangeInList(allocator, doc, range.startIndex, range.endIndex, listKind, order, dispatch);
}

pub fn splitListItem(allocator: std.mem.Allocator, list: *ListNode, itemIndex: usize, offset: usize, itemKinds: []const NodeKind, keepMarks: bool, activeMarks: string, dispatch: bool): !bool {
    if (!isListKind(list.kind) || itemIndex >= list.children.items.len) return false;
    let item = &list.children.items[itemIndex];
    if (!isItemKind(itemKinds, item.kind) || item.children.items.len == 0) return false;
    let firstBlock = &item.children.items[0];
    if (firstBlock.kind != NodeKind.paragraph) return false;
    if (firstBlock.text.len == 0 && item.children.items.len == 1) return false;
    if (!dispatch) return true;

    const splitAt = if (offset <= firstBlock.text.len) offset else firstBlock.text.len;
    const headText = firstBlock.text[0..splitAt];
    const tailText = firstBlock.text[splitAt..];
    const nextMarks = if (keepMarks) (if (activeMarks.len > 0) activeMarks else firstBlock.marks) else "";
    firstBlock.text = headText;

    let newItem = ListNode { kind: item.kind };
    errdefer listNodeDeinit(&newItem, allocator);
    try newItem.children.append(allocator, ListNode { kind: NodeKind.paragraph, text: tailText, marks: nextMarks });

    while (item.children.items.len > 1) {
        const moved = item.children.orderedRemove(1);
        try newItem.children.append(allocator, moved);
    }
    try list.children.insert(allocator, itemIndex + 1, newItem);
    return true;
}

pub fn splitListItemKeepMarks(allocator: std.mem.Allocator, list: *ListNode, itemIndex: usize, offset: usize, itemKinds: []const NodeKind, storedMarks: string, dispatch: bool): !bool {
    return splitListItem(allocator, list, itemIndex, offset, itemKinds, true, storedMarks, dispatch);
}

pub fn liftOutOfList(allocator: std.mem.Allocator, doc: *ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: []const NodeKind, dispatch: bool): !bool {
    if (listIndex >= doc.children.items.len) return false;
    const listPtr = &doc.children.items[listIndex];
    if (!isListKind(listPtr.kind)) return false;
    if (startIndex >= endIndex || endIndex > listPtr.children.items.len) return false;
    if (!isItemKind(itemKinds, listPtr.children.items[startIndex].kind)) return false;
    if (!dispatch) return true;

    let listNode = doc.children.orderedRemove(listIndex);
    defer listNodeDeinit(&listNode, allocator);

    let insertAt = listIndex;
    if (startIndex > 0) {
        let beforeList = ListNode { kind: listNode.kind, order: listNode.order };
        errdefer listNodeDeinit(&beforeList, allocator);
        let i: usize = 0;
        while (i < startIndex) {
            try beforeList.children.append(allocator, try listNodeClone(allocator, &listNode.children.items[i]));
            i += 1;
        }
        try doc.children.insert(allocator, insertAt, beforeList);
        insertAt += 1;
    }

    let j = startIndex;
    while (j < endIndex) {
        const item = &listNode.children.items[j];
        for (child of item.children.items) {
            try doc.children.insert(allocator, insertAt, try listNodeClone(allocator, &child));
            insertAt += 1;
        }
        j += 1;
    }

    if (endIndex < listNode.children.items.len) {
        let afterList = ListNode { kind: listNode.kind, order: listNode.order };
        errdefer listNodeDeinit(&afterList, allocator);
        let k = endIndex;
        while (k < listNode.children.items.len) {
            try afterList.children.append(allocator, try listNodeClone(allocator, &listNode.children.items[k]));
            k += 1;
        }
        try doc.children.insert(allocator, insertAt, afterList);
    }
    return true;
}

pub fn liftListItem(allocator: std.mem.Allocator, doc: *ListNode, listIndex: usize, startIndex: usize, endIndex: usize, itemKinds: []const NodeKind, dispatch: bool): !bool {
    return liftOutOfList(allocator, doc, listIndex, startIndex, endIndex, itemKinds, dispatch);
}

pub fn sinkListItem(allocator: std.mem.Allocator, list: *ListNode, startIndex: usize, endIndex: usize, itemKinds: []const NodeKind, dispatch: bool): !bool {
    if (!isListKind(list.kind) || startIndex == 0 || startIndex >= endIndex || endIndex > list.children.items.len) return false;
    const prevItem = &list.children.items[startIndex - 1];
    if (!isItemKind(itemKinds, prevItem.kind)) return false;
    if (!dispatch) return true;

    const hasNested = prevItem.children.items.len > 0 && prevItem.children.items[prevItem.children.items.len - 1].kind == list.kind;
    if (!hasNested) {
        try prevItem.children.append(allocator, ListNode { kind: list.kind, order: 1 });
    }
    let targetList = &prevItem.children.items[prevItem.children.items.len - 1];

    let count = endIndex - startIndex;
    while (count > 0) {
        const moved = list.children.orderedRemove(startIndex);
        try targetList.children.append(allocator, moved);
        count -= 1;
    }
    return true;
}

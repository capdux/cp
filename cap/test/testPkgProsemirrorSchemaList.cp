import {
    NodeSpec,
    NodeKind,
    ListNode,
    SelectionRange,
    orderedList,
    bulletList,
    listItem,
    orderedListToDOM,
    bulletListToDOM,
    listItemToDOM,
    parseOrderedListStart,
    addListNodes,
    schemaNodeMapDeinit,
    schemaNodeMapGet,
    listNodeDeinit,
    wrapInList,
    splitListItem,
    splitListItemKeepMarks,
    liftListItem,
    sinkListItem
} from "prosemirror-schema-list";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Node specs & DOM helpers
    const ol1 = orderedListToDOM(1);
    if (!std.mem.eql(u8, ol1.tag, "ol") || ol1.hasStartAttr) return error.BadOlDefault;
    const ol5 = orderedListToDOM(5);
    if (!ol5.hasStartAttr || ol5.startAttr != 5) return error.BadOlStart;
    if (!std.mem.eql(u8, bulletListToDOM().tag, "ul")) return error.BadUl;
    if (!std.mem.eql(u8, listItemToDOM().tag, "li")) return error.BadLi;
    if (parseOrderedListStart("7") != 7 || parseOrderedListStart(null) != 1) return error.BadParseStart;

    const baseSpecs: [1]NodeSpec = [NodeSpec { name: "paragraph", tag: "p", content: "inline*" }];
    let schemaMap = try addListNodes(allocator, baseSpecs[0..], "paragraph block*", "block");
    defer schemaNodeMapDeinit(&schemaMap, allocator);
    if (schemaNodeMapGet(&schemaMap, "ordered_list") == null) return error.MissingOL;
    if (schemaNodeMapGet(&schemaMap, "bullet_list") == null) return error.MissingUL;
    const liSpec = schemaNodeMapGet(&schemaMap, "list_item") orelse return error.MissingLI;
    if (!std.mem.eql(u8, liSpec.content, "paragraph block*") || !liSpec.defining) return error.BadLISpec;

    // 2. wrapInList
    let doc = ListNode { kind: NodeKind.doc };
    defer listNodeDeinit(&doc, allocator);
    try doc.children.append(allocator, ListNode { kind: NodeKind.paragraph, text: "first", marks: "strong" });
    try doc.children.append(allocator, ListNode { kind: NodeKind.paragraph, text: "second" });
    try doc.children.append(allocator, ListNode { kind: NodeKind.paragraph, text: "third" });

    const okWrap = try wrapInList(allocator, &doc, SelectionRange { startIndex: 0, endIndex: 2 }, NodeKind.bullet_list, 1, true);
    if (!okWrap || doc.children.items.len != 2) return error.BadWrap;
    if (doc.children.items[0].kind != NodeKind.bullet_list || doc.children.items[0].children.items.len != 2) return error.BadWrappedList;

    // 3. splitListItemKeepMarks
    const itemKinds: [1]NodeKind = [NodeKind.list_item];
    const okSplit = try splitListItemKeepMarks(allocator, &doc.children.items[0], 0, 2, itemKinds[0..], "em", true);
    if (!okSplit || doc.children.items[0].children.items.len != 3) return error.BadSplit;
    if (!std.mem.eql(u8, doc.children.items[0].children.items[0].children.items[0].text, "fi")) return error.BadSplitHead;
    if (!std.mem.eql(u8, doc.children.items[0].children.items[1].children.items[0].text, "rst")) return error.BadSplitTail;
    if (!std.mem.eql(u8, doc.children.items[0].children.items[1].children.items[0].marks, "em")) return error.BadKeepMarks;

    // 4. sinkListItem
    const okSink = try sinkListItem(allocator, &doc.children.items[0], 1, 2, itemKinds[0..], true);
    if (!okSink || doc.children.items[0].children.items.len != 2) return error.BadSink;
    const prevItem = &doc.children.items[0].children.items[0];
    if (prevItem.children.items.len != 2 || prevItem.children.items[1].kind != NodeKind.bullet_list) return error.ExpectedNestedList;

    // 5. liftListItem
    const okLift = try liftListItem(allocator, &doc, 0, 1, 2, itemKinds[0..], true);
    if (!okLift || doc.children.items.len != 3) return error.BadLift;
    if (doc.children.items[1].kind != NodeKind.paragraph) return error.ExpectedLiftedParagraph;
    if (!std.mem.eql(u8, doc.children.items[1].text, "second")) return error.BadLiftedText;

    // Dry-run split returns true without mutating
    const drySplit = try splitListItem(allocator, &doc.children.items[0], 0, 1, itemKinds[0..], false, "", false);
    if (!drySplit) return error.BadDrySplit;
    if (!orderedList.hasOrderAttr || bulletList.defining || !listItem.defining) return error.BadSpecs;
}

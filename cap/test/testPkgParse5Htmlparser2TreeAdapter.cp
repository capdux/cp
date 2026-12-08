import {
    serializeDoctypeContent,
    createDocument,
    createElement,
    createCommentNode,
    appendChild,
    insertBefore,
    setDocumentType,
    setDocumentMode,
    getDocumentMode,
    detachNode,
    insertText,
    insertTextBefore,
    adoptAttributes,
    getFirstChild,
    getChildNodes,
    getTagName,
    getTextNodeContent,
    getDocumentTypeNodeName,
    isElementNode,
    isCommentNode,
    isDocumentTypeNode,
    setNodeSourceCodeLocation,
    updateNodeSourceCodeLocation,
    DocumentMode,
    Attr,
    SourceLocation
} from "parse5-htmlparser2-tree-adapter";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const dtStr = try serializeDoctypeContent(allocator, "html", "-//W3C//DTD HTML 4.01//EN", "http://www.w3.org/TR/html4/strict.dtd");
    defer allocator.free(dtStr);
    if (!std.mem.eql(u8, dtStr, "!DOCTYPE html PUBLIC \"-//W3C//DTD HTML 4.01//EN\" \"http://www.w3.org/TR/html4/strict.dtd\"")) return error.BadDoctype;

    const doc = try createDocument(allocator);
    defer { doc.deinit(allocator); allocator.destroy(doc); }

    setDocumentMode(doc, .quirks);
    if (getDocumentMode(doc) != .quirks) return error.BadMode;
    try setDocumentType(allocator, doc, "html", "", "");
    const first = getFirstChild(doc) orelse return error.MissingDoctype;
    if (!isDocumentTypeNode(first) || !std.mem.eql(u8, getDocumentTypeNodeName(first), "html")) return error.BadDoctypeNode;

    const attrs: []const Attr = [Attr { name: "id", value: "root" }];
    const div = try createElement(allocator, "div", "http://www.w3.org/1999/xhtml", attrs);
    try appendChild(allocator, doc, div);
    if (!isElementNode(div) || !std.mem.eql(u8, getTagName(div), "div")) return error.BadElement;

    const extra: []const Attr = [Attr { name: "id", value: "ignored" }, Attr { name: "class", value: "box" }];
    try adoptAttributes(allocator, div, extra);
    if (div.attribs.items.len != 2 || !std.mem.eql(u8, div.attribs.items[0].value, "root")) return error.BadAdopt;

    try insertText(allocator, div, "Hello ");
    try insertText(allocator, div, "World");
    if (getChildNodes(div).len != 1) return error.ExpectedMergedText;
    if (!std.mem.eql(u8, getTextNodeContent(getChildNodes(div)[0]), "Hello World")) return error.BadText;

    const cmt = try createCommentNode(allocator, "note");
    if (!isCommentNode(cmt)) return error.BadComment;
    try insertBefore(allocator, div, cmt, getChildNodes(div)[0]);
    try insertTextBefore(allocator, div, "prefix", getChildNodes(div)[1]);
    if (getChildNodes(div).len != 3) return error.ExpectedThreeChildren;

    detachNode(cmt);
    cmt.deinit(allocator);
    allocator.destroy(cmt);
    if (getChildNodes(div).len != 2) return error.ExpectedDetached;

    setNodeSourceCodeLocation(div, SourceLocation { startOffset: 10, endOffset: 20, startLine: 1, startCol: 11, endLine: 1, endCol: 21 });
    updateNodeSourceCodeLocation(div, SourceLocation { startOffset: 10, endOffset: 35, startLine: 1, startCol: 11, endLine: 2, endCol: 5 });
    if (div.endIndex != 35) return error.BadEndIndex;
}

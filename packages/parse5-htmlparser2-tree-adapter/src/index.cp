// Source: npm/parse5-htmlparser2-tree-adapter@8.0.2 (https://github.com/inikulin/parse5, MIT) | Upstream LOC: 216 -> CP LOC: 254 (117.6%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum DocumentMode { no_quirks, quirks, limited_quirks }
pub enum NodeKind { document, element, text, comment, directive }

pub struct Attr { pub name: []const u8, pub value: []const u8, pub namespace: ([]const u8)? = null, pub prefix: ([]const u8)? = null }
pub struct SourceLocation {
    pub startOffset: usize = 0, pub endOffset: usize = 0,
    pub startLine: usize = 1, pub startCol: usize = 1,
    pub endLine: usize = 1, pub endCol: usize = 1,
}

pub struct DomNode {
    pub kind: NodeKind,
    pub name: []const u8 = "",
    pub data: []u8 = "",
    pub dataOwned: bool = false,
    pub namespace: ([]const u8)? = null,
    pub mode: DocumentMode = .no_quirks,
    pub doctypeName: []const u8 = "",
    pub doctypePublicId: []const u8 = "",
    pub doctypeSystemId: []const u8 = "",
    pub parent: (*DomNode)? = null,
    pub prev: (*DomNode)? = null,
    pub next: (*DomNode)? = null,
    pub children: std.ArrayList(*DomNode) = std.ArrayList(*DomNode).empty,
    pub attribs: std.ArrayList(Attr) = std.ArrayList(Attr).empty,
    pub startIndex: usize? = null,
    pub endIndex: usize? = null,
    pub sourceCodeLocation: SourceLocation? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.dataOwned) unsafe { allocator.free(_.data); }
        for (ch of _.children.items) {
            ch.deinit(allocator);
            unsafe { allocator.destroy(ch); }
        }
        _.children.deinit(allocator);
        _.attribs.deinit(allocator);
    }
}

fn enquoteDoctypeId(allocator: std.mem.Allocator, id: []const u8): ![]u8 {
    const q: u8 = if (std.mem.indexOfScalar(u8, id, '"') != null) '\'' else '"';
    return try std.fmt.allocPrint(allocator, "{c}{s}{c}", .{ q, id, q });
}

pub fn serializeDoctypeContent(allocator: std.mem.Allocator, name: []const u8, publicId: []const u8, systemId: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("!DOCTYPE ");
    if (name.len > 0) try out.appendSlice(name);
    if (publicId.len > 0) {
        const q = try enquoteDoctypeId(allocator, publicId);
        defer { unsafe { allocator.free(q); } }
        try out.appendSlice(" PUBLIC ");
        try out.appendSlice(q);
    } else if (systemId.len > 0) {
        try out.appendSlice(" SYSTEM");
    }
    if (systemId.len > 0) {
        const q = try enquoteDoctypeId(allocator, systemId);
        defer { unsafe { allocator.free(q); } }
        try out.appendByte(' ');
        try out.appendSlice(q);
    }
    return try out.toOwnedSlice();
}

pub fn isCommentNode(node: *const DomNode): bool { return node.kind == .comment; }
pub fn isElementNode(node: *const DomNode): bool { return node.kind == .element; }
pub fn isTextNode(node: *const DomNode): bool { return node.kind == .text; }
pub fn isDocumentTypeNode(node: *const DomNode): bool {
    return node.kind == .directive && std.mem.eql(u8, node.name, "!doctype");
}

pub fn createDocument(allocator: std.mem.Allocator): !*DomNode {
    let n = try unsafe { allocator.create(DomNode) };
    n.* = DomNode { kind: .document, mode: .no_quirks };
    return n;
}
pub fn createDocumentFragment(allocator: std.mem.Allocator): !*DomNode {
    let n = try unsafe { allocator.create(DomNode) };
    n.* = DomNode { kind: .document };
    return n;
}
pub fn createElement(allocator: std.mem.Allocator, tagName: []const u8, namespaceURI: ([]const u8)?, attrs: []const Attr): !*DomNode {
    let n = try unsafe { allocator.create(DomNode) };
    n.* = DomNode { kind: .element, name: tagName, namespace: namespaceURI };
    for (a of attrs) try n.attribs.append(allocator, a);
    return n;
}
pub fn createCommentNode(allocator: std.mem.Allocator, data: []const u8): !*DomNode {
    let n = try unsafe { allocator.create(DomNode) };
    n.* = DomNode { kind: .comment, data: try unsafe { allocator.dupe(u8, data) }, dataOwned: true };
    return n;
}
pub fn createTextNode(allocator: std.mem.Allocator, value: []const u8): !*DomNode {
    let n = try unsafe { allocator.create(DomNode) };
    n.* = DomNode { kind: .text, data: try unsafe { allocator.dupe(u8, value) }, dataOwned: true };
    return n;
}

pub fn appendChild(allocator: std.mem.Allocator, parentNode: *DomNode, newNode: *DomNode): !void {
    if (parentNode.children.items.len > 0) {
        let prev = parentNode.children.items[parentNode.children.items.len - 1];
        prev.next = newNode;
        newNode.prev = prev;
    }
    try parentNode.children.append(allocator, newNode);
    newNode.parent = parentNode;
}

pub fn insertBefore(allocator: std.mem.Allocator, parentNode: *DomNode, newNode: *DomNode, referenceNode: *DomNode): !void {
    let idx: usize = parentNode.children.items.len;
    for (i of 0..parentNode.children.items.len) {
        const u = @as(usize, @intCast(i));
        if (parentNode.children.items[u] == referenceNode) { idx = u; break; }
    }
    if (referenceNode.prev != null) {
        let prev = referenceNode.prev.?;
        prev.next = newNode;
        newNode.prev = prev;
    }
    referenceNode.prev = newNode;
    newNode.next = referenceNode;
    try parentNode.children.insert(allocator, idx, newNode);
    newNode.parent = parentNode;
}

pub fn setTemplateContent(allocator: std.mem.Allocator, templateElement: *DomNode, contentElement: *DomNode): !void { try appendChild(allocator, templateElement, contentElement); }
pub fn getTemplateContent(templateElement: *const DomNode): (*DomNode)? {
    return if (templateElement.children.items.len == 0) null else templateElement.children.items[0];
}

pub fn setDocumentType(allocator: std.mem.Allocator, document: *DomNode, name: []const u8, publicId: []const u8, systemId: []const u8): !void {
    const data = try serializeDoctypeContent(allocator, name, publicId, systemId);
    let existing: (*DomNode)? = null;
    for (ch of document.children.items) {
        if (isDocumentTypeNode(ch)) { existing = ch; break; }
    }
    if (existing != null) {
        let dt = existing.?;
        if (dt.dataOwned) unsafe { allocator.free(dt.data); }
        dt.data = data;
        dt.dataOwned = true;
        dt.doctypeName = name;
        dt.doctypePublicId = publicId;
        dt.doctypeSystemId = systemId;
    } else {
        let dt = try unsafe { allocator.create(DomNode) };
        dt.* = DomNode {
            kind: .directive, name: "!doctype", data: data, dataOwned: true,
            doctypeName: name, doctypePublicId: publicId, doctypeSystemId: systemId,
        };
        try appendChild(allocator, document, dt);
    }
}

pub fn setDocumentMode(document: *DomNode, mode: DocumentMode) { document.mode = mode; }
pub fn getDocumentMode(document: *const DomNode): DocumentMode { return document.mode; }

pub fn detachNode(node: *DomNode) {
    if (node.parent != null) {
        let p = node.parent.?;
        let idx: usize? = null;
        for (i of 0..p.children.items.len) {
            const u = @as(usize, @intCast(i));
            if (p.children.items[u] == node) { idx = u; break; }
        }
        const prev = node.prev;
        const next = node.next;
        node.prev = null;
        node.next = null;
        if (prev != null) { let pr = prev.?; pr.next = next; }
        if (next != null) { let nx = next.?; nx.prev = prev; }
        if (pos := idx) * = p.children.orderedRemove(pos);
        node.parent = null;
    }
}

pub fn insertText(allocator: std.mem.Allocator, parentNode: *DomNode, text: []const u8): !void {
    if (parentNode.children.items.len > 0) {
        let last = parentNode.children.items[parentNode.children.items.len - 1];
        if (isTextNode(last)) {
            const merged = try std.fmt.allocPrint(allocator, "{s}{s}", .{ last.data, text });
            if (last.dataOwned) unsafe { allocator.free(last.data); }
            last.data = merged;
            last.dataOwned = true;
            return;
        }
    }
    const tn = try createTextNode(allocator, text);
    try appendChild(allocator, parentNode, tn);
}

pub fn insertTextBefore(allocator: std.mem.Allocator, parentNode: *DomNode, text: []const u8, referenceNode: *DomNode): !void {
    if (referenceNode.prev != null) {
        let prev = referenceNode.prev.?;
        if (isTextNode(prev)) {
            const merged = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prev.data, text });
            if (prev.dataOwned) unsafe { allocator.free(prev.data); }
            prev.data = merged;
            prev.dataOwned = true;
            return;
        }
    }
    const tn = try createTextNode(allocator, text);
    try insertBefore(allocator, parentNode, tn, referenceNode);
}

pub fn adoptAttributes(allocator: std.mem.Allocator, recipient: *DomNode, attrs: []const Attr): !void {
    for (a of attrs) {
        let found = false;
        for (existing of recipient.attribs.items) {
            if (std.mem.eql(u8, existing.name, a.name)) { found = true; break; }
        }
        if (!found) try recipient.attribs.append(allocator, a);
    }
}

pub fn getFirstChild(node: *const DomNode): (*DomNode)? { return if (node.children.items.len == 0) null else node.children.items[0]; }
pub fn getChildNodes(node: *const DomNode): []const *DomNode { return node.children.items; }
pub fn getParentNode(node: *const DomNode): (*DomNode)? { return node.parent; }
pub fn getAttrList(element: *const DomNode): []const Attr { return element.attribs.items; }
pub fn getTagName(element: *const DomNode): []const u8 { return element.name; }
pub fn getNamespaceURI(element: *const DomNode): ([]const u8)? { return element.namespace; }
pub fn getTextNodeContent(textNode: *const DomNode): []const u8 { return textNode.data; }
pub fn getCommentNodeContent(commentNode: *const DomNode): []const u8 { return commentNode.data; }
pub fn getDocumentTypeNodeName(doctypeNode: *const DomNode): []const u8 { return doctypeNode.doctypeName; }
pub fn getDocumentTypeNodePublicId(doctypeNode: *const DomNode): []const u8 { return doctypeNode.doctypePublicId; }
pub fn getDocumentTypeNodeSystemId(doctypeNode: *const DomNode): []const u8 { return doctypeNode.doctypeSystemId; }

pub fn setNodeSourceCodeLocation(node: *DomNode, location: SourceLocation?) {
    if (loc := location) {
        node.startIndex = loc.startOffset;
        node.endIndex = loc.endOffset;
    }
    node.sourceCodeLocation = location;
}
pub fn getNodeSourceCodeLocation(node: *const DomNode): SourceLocation? { return node.sourceCodeLocation; }
pub fn updateNodeSourceCodeLocation(node: *DomNode, endLocation: SourceLocation) {
    node.endIndex = endLocation.endOffset;
    if (cur := node.sourceCodeLocation) {
        node.sourceCodeLocation = SourceLocation {
            startOffset: cur.startOffset, endOffset: endLocation.endOffset,
            startLine: cur.startLine, startCol: cur.startCol,
            endLine: endLocation.endLine, endCol: endLocation.endCol,
        };
    } else {
        node.sourceCodeLocation = endLocation;
    }
}

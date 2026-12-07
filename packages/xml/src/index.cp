// Source: npm/xml@1.0.1 (https://github.com/dylang/node-xml, MIT) | Upstream LOC: 300 -> CP LOC: 334 (111.3%)
const std = @import("std");
export { escapeForXml, writeEscapedXml, writeCdata } from "./escape.cp";
import { writeEscapedXml, writeCdata } from "./escape.cp";

pub const DEFAULT_INDENT: []const u8 = "    ";

pub err XmlError {
    ElementClosed,
    OutOfMemory,
}

pub struct Attr {
    key: []const u8;
    value: []const u8;

    pub static fn new(key: []const u8, value: []const u8): Attr {
        return Attr { key: key, value: value };
    }
}

pub struct DeclarationOptions {
    encoding: []const u8 = "UTF-8";
    standalone: ([]const u8)? = null;
}

pub struct XmlOptions {
    indent: ([]const u8)? = null;
    indent_default: bool = false;
    declaration: (DeclarationOptions?) = null;

    pub fn resolveIndent(): []const u8 {
        if (ind := _.indent) return ind;
        if (_.indent_default) return DEFAULT_INDENT;
        return "";
    }
}

pub enum XmlNodeKind {
    Text,
    Cdata,
    Element,
}

pub struct XmlNode {
    kind: XmlNodeKind;
    name: []const u8 = "";
    text_val: []const u8 = "";
    attrs: []const Attr = &.{};
    children: []const XmlNode = &.{};

    pub static fn text(content: []const u8): XmlNode {
        return XmlNode {
            kind: XmlNodeKind.Text,
            text_val: content,
        };
    }

    pub static fn cdata(content: []const u8): XmlNode {
        return XmlNode {
            kind: XmlNodeKind.Cdata,
            text_val: content,
        };
    }

    pub static fn empty(name: []const u8, attrs: []const Attr): XmlNode {
        return XmlNode {
            kind: XmlNodeKind.Element,
            name: name,
            attrs: attrs,
            children: &.{},
        };
    }

    pub static fn elText(name: []const u8, attrs: []const Attr, content: []const u8): XmlNode {
        return XmlNode {
            kind: XmlNodeKind.Element,
            name: name,
            text_val: content,
            attrs: attrs,
            children: &.{},
        };
    }

    pub static fn el(name: []const u8, attrs: []const Attr, children: []const XmlNode): XmlNode {
        return XmlNode {
            kind: XmlNodeKind.Element,
            name: name,
            attrs: attrs,
            children: children,
        };
    }
}

fn writeIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), indent: []const u8, depth: usize): !void {
    if (indent.len == 0 || depth == 0) return;
    for (_ of 0..depth) {
        try out.appendSlice(alloc, indent);
    }
}

fn writeAttribute(alloc: std.mem.Allocator, out: *std.ArrayList(u8), attr: Attr): !void {
    try out.append(alloc, ' ');
    try out.appendSlice(alloc, attr.key);
    try out.appendSlice(alloc, "=\"");
    try writeEscapedXml(alloc, out, attr.value);
    try out.append(alloc, '"');
}

fn writeDeclaration(alloc: std.mem.Allocator, out: *std.ArrayList(u8), decl: DeclarationOptions, has_indent: bool): !void {
    try out.appendSlice(alloc, "<?xml version=\"1.0\" encoding=\"");
    try writeEscapedXml(alloc, out, decl.encoding);
    try out.append(alloc, '"');
    if (sa := decl.standalone) {
        try out.appendSlice(alloc, " standalone=\"");
        try writeEscapedXml(alloc, out, sa);
        try out.append(alloc, '"');
    }
    try out.appendSlice(alloc, "?>");
    if (has_indent) {
        try out.append(alloc, '\n');
    }
}

fn isSingleInlineChild(node: XmlNode): bool {
    if (node.children.len == 0) return node.text_val.len > 0;
    if (node.children.len == 1) {
        const c = node.children[0];
        return c.kind == XmlNodeKind.Text || c.kind == XmlNodeKind.Cdata;
    }
    return false;
}

fn hasAnyContent(node: XmlNode): bool {
    return node.children.len > 0 || node.text_val.len > 0;
}

fn formatNode(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    node: XmlNode,
    indent: []const u8,
    depth: usize,
    is_last_top: bool,
): !void {
    switch (node.kind) {
        .Text => {
            try writeEscapedXml(alloc, out, node.text_val);
            return;
        },
        .Cdata => {
            try writeCdata(alloc, out, node.text_val);
            return;
        },
        .Element => {},
    }

    const has_indent = indent.len > 0;
    try writeIndent(alloc, out, indent, depth);
    if (node.name.len > 0) {
        try out.append(alloc, '<');
        try out.appendSlice(alloc, node.name);
        for (a of node.attrs) {
            try writeAttribute(alloc, out, a);
        }
    }

    if (!hasAnyContent(node)) {
        if (node.name.len > 0) {
            try out.appendSlice(alloc, "/>");
        }
        if (has_indent && !is_last_top) {
            try out.append(alloc, '\n');
        }
        return;
    }

    if (node.name.len > 0) {
        try out.append(alloc, '>');
    }

    if (isSingleInlineChild(node)) {
        if (node.children.len == 1) {
            try formatNode(alloc, out, node.children[0], "", 0, true);
        } else {
            try writeEscapedXml(alloc, out, node.text_val);
        }
        if (node.name.len > 0) {
            try out.appendSlice(alloc, "</");
            try out.appendSlice(alloc, node.name);
            try out.append(alloc, '>');
        }
        if (has_indent && !is_last_top) {
            try out.append(alloc, '\n');
        }
        return;
    }

    if (has_indent) {
        try out.append(alloc, '\n');
    }

    if (node.text_val.len > 0) {
        try writeIndent(alloc, out, indent, depth + 1);
        try writeEscapedXml(alloc, out, node.text_val);
        if (has_indent) try out.append(alloc, '\n');
    }

    for (child of node.children) {
        if (child.kind == XmlNodeKind.Text || child.kind == XmlNodeKind.Cdata) {
            try writeIndent(alloc, out, indent, depth + 1);
            try formatNode(alloc, out, child, indent, depth + 1, false);
            if (has_indent) try out.append(alloc, '\n');
        } else {
            try formatNode(alloc, out, child, indent, depth + 1, false);
        }
    }

    try writeIndent(alloc, out, indent, depth);
    if (node.name.len > 0) {
        try out.appendSlice(alloc, "</");
        try out.appendSlice(alloc, node.name);
        try out.append(alloc, '>');
    }
    if (has_indent && !is_last_top) {
        try out.append(alloc, '\n');
    }
}

pub fn xml(alloc: std.mem.Allocator, nodes: []const XmlNode, opts: XmlOptions): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    const indent = opts.resolveIndent();
    if (decl := opts.declaration) {
        try writeDeclaration(alloc, &out, decl, indent.len > 0);
    }
    for (i of 0..nodes.len) {
        const is_last = (i + 1 == nodes.len);
        try formatNode(alloc, &out, nodes[i], indent, 0, is_last);
    }
    return out.toOwnedSlice(alloc);
}

pub fn xmlOne(alloc: std.mem.Allocator, node: XmlNode, opts: XmlOptions): ![]u8 {
    const arr: [1]XmlNode = [node];
    return try xml(alloc, &arr, opts);
}

pub struct XmlElement {
    name: []const u8;
    attrs: std.ArrayList(Attr) = .empty;
    children: std.ArrayList(XmlNode) = .empty;
    closed: bool = false;

    pub static fn init(name: []const u8): XmlElement {
        return XmlElement { name: name };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attrs.deinit(alloc);
        _.children.deinit(alloc);
    }

    pub fn pushAttr(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.closed) return XmlError.ElementClosed;
        try _.attrs.append(alloc, Attr.new(key, value));
    }

    pub fn push(*_, alloc: std.mem.Allocator, node: XmlNode): !void {
        if (_.closed) return XmlError.ElementClosed;
        try _.children.append(alloc, node);
    }

    pub fn pushText(*_, alloc: std.mem.Allocator, content: []const u8): !void {
        try _.push(alloc, XmlNode.text(content));
    }

    pub fn pushCdata(*_, alloc: std.mem.Allocator, content: []const u8): !void {
        try _.push(alloc, XmlNode.cdata(content));
    }

    pub fn close(*_, alloc: std.mem.Allocator, final_node: (XmlNode?)): !void {
        if (node := final_node) {
            try _.push(alloc, node);
        }
        _.closed = true;
    }

    pub fn toNode(): XmlNode {
        return XmlNode.el(_.name, _.attrs.items, _.children.items);
    }

    pub fn render(alloc: std.mem.Allocator, opts: XmlOptions): ![]u8 {
        return try xmlOne(alloc, _.toNode(), opts);
    }
}

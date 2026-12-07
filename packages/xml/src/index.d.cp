// Type definitions for CP

import { writeEscapedXml, writeCdata } from "./escape.cp";
export error XmlError { ElementClosed, OutOfMemory }

export class Attr {
    key: &[]u8,
    value: &[]u8,
    fn new(key: &[]u8, value: &[]u8): Attr;
}

export class DeclarationOptions {
    encoding: &[]u8,
    standalone: (&[]u8)?,
}

export class XmlOptions {
    indent: (&[]u8)?,
    indent_default: bool,
    declaration: DeclarationOptions?,
    fn resolveIndent(): &[]u8;
}

export enum XmlNodeKind {
    Text,
    Cdata,
    Element
}

export class XmlNode {
    kind: XmlNodeKind,
    name: &[]u8,
    text_val: &[]u8,
    attrs: &[]Attr,
    children: &[]XmlNode,
    fn text(content: &[]u8): XmlNode;
    fn cdata(content: &[]u8): XmlNode;
    fn empty(name: &[]u8, attrs: &[]Attr): XmlNode;
    fn elText(name: &[]u8, attrs: &[]Attr, content: &[]u8): XmlNode;
    fn el(name: &[]u8, attrs: &[]Attr, children: &[]XmlNode): XmlNode;
}

export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;
export fn writeAttribute(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), attr: Attr): !void;
export fn writeDeclaration(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), decl: DeclarationOptions, has_indent: bool): !void;
export fn isSingleInlineChild(node: XmlNode): bool;
export fn hasAnyContent(node: XmlNode): bool;
export fn formatNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: XmlNode, indent: &[]u8, depth: usize, is_last_top: bool): !void;
export fn xml(alloc: std.mem.Allocator, nodes: &[]XmlNode, opts: XmlOptions): ![]u8;
export fn xmlOne(alloc: std.mem.Allocator, node: XmlNode, opts: XmlOptions): ![]u8;
export class XmlElement {
    name: &[]u8,
    attrs: std.ArrayList(Attr),
    children: std.ArrayList(XmlNode),
    closed: bool,
    fn init(name: &[]u8): XmlElement;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushAttr(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn push(_: auto, alloc: std.mem.Allocator, node: XmlNode): !void;
    fn pushText(_: auto, alloc: std.mem.Allocator, content: &[]u8): !void;
    fn pushCdata(_: auto, alloc: std.mem.Allocator, content: &[]u8): !void;
    fn close(_: auto, alloc: std.mem.Allocator, final_node: XmlNode?): !void;
    fn toNode(): XmlNode;
    fn render(alloc: std.mem.Allocator, opts: XmlOptions): ![]u8;
}


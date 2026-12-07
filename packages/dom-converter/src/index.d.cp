// Type definitions for CP

import { JsonValue, JsonField } from "cap:json";
import { isBareObject } from "utila";
export enum DomNodeType {
    Tag,
    Text
}

export class DomAttribs {
    id: (&[]u8)?,
    class_name: (&[]u8)?,
}

export class DomNode {
    node_type: DomNodeType,
    name: &[]u8,
    data: &[]u8,
    attribs: DomAttribs,
    children: []&mut DomNode,
    parent: (&mut DomNode)?,
    prev: (&mut DomNode)?,
    next: (&mut DomNode)?,
}

export class ParsedTag {
    name: &[]u8,
    attribs: DomAttribs,
}

export fn isNameStart(c: u8): bool;
export fn isNameChar(c: u8): bool;
export fn isValidName(s: &[]u8): bool;
export fn numberToText(alloc: std.mem.Allocator, n: f64): ![]u8;
export fn toNode(alloc: std.mem.Allocator, val: JsonValue): JsonValue ! AnyErr;
export fn sanitize(alloc: std.mem.Allocator, val: JsonValue): JsonValue ! AnyErr;
export fn parseTag(alloc: std.mem.Allocator, spec: &[]u8): !ParsedTag;
export fn makeTextNode(alloc: std.mem.Allocator, text: &[]u8): !&mut DomNode;
export fn convertArray(alloc: std.mem.Allocator, arr: &[]JsonValue, parent: (&mut DomNode)?): []&mut DomNode ! AnyErr;
export fn saneObjectToDom(alloc: std.mem.Allocator, sane: JsonValue): ![]&mut DomNode;
export fn objectToDom(alloc: std.mem.Allocator, obj: JsonValue): ![]&mut DomNode;
export fn writeNodeMarkup(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node: &DomNode): void ! AnyErr;
export fn domToMarkup(alloc: std.mem.Allocator, nodes: &[]&mut DomNode): ![]u8;
export fn object2markup(alloc: std.mem.Allocator, obj: JsonValue): ![]u8;

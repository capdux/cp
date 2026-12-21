// Source: npm/dom-converter@0.2.0 (https://github.com/AriaMinaei/dom-converter, MIT) | Upstream LOC: 212 -> CP LOC: 238 (112.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JsonValue, JsonField } from "cap:json";
import { isBareObject } from "utila";

pub enum DomNodeType {
    Tag,
    Text,
}

pub struct DomAttribs {
    id: ([]const u8)? = null,
    class_name: ([]const u8)? = null,
}

pub struct DomNode {
    node_type: DomNodeType = .Tag,
    name: []const u8 = "",
    data: []const u8 = "",
    attribs: DomAttribs = .{},
    children: []*DomNode = [],
    parent: (*DomNode)? = null,
    prev: (*DomNode)? = null,
    next: (*DomNode)? = null,
}

pub struct ParsedTag {
    name: []const u8 = "",
    attribs: DomAttribs = .{},
}

fn isNameStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_';
}

fn isNameChar(c: u8): bool {
    return isNameStart(c) || (c >= '0' && c <= '9');
}

fn isValidName(s: []const u8): bool {
    if (s.len == 0 || !isNameStart(s[0])) return false;
    for (c of s[1..]) {
        if (!isNameChar(c)) return false;
    }
    return true;
}

fn numberToText(alloc: std.mem.Allocator, n: f64): ![]u8 {
    if (@rem(n, 1.0) == 0.0) {
        const iv: i64 = @intFromFloat(n);
        return std.fmt.allocPrint(alloc, "{d}", .{iv});
    }
    return std.fmt.allocPrint(alloc, "{d}", .{n});
}

fn toNode(alloc: std.mem.Allocator, val: JsonValue): anyerror!JsonValue {
    if (val.tag == .String) return val;
    if (val.tag == .Number) {
        return JsonValue { tag: .String, str_val: try numberToText(alloc, val.num_val) };
    }
    if (isBareObject(val)) {
        if (val.obj_val.len != 1) return error.InvalidNode;
        const f = val.obj_val[0];
        let fields = try unsafe { alloc.alloc(JsonField, 1) };
        fields[0] = JsonField { key: f.key, value: try sanitize(alloc, f.value) };
        return JsonValue { tag: .Object, obj_val: fields };
    }
    return error.InvalidNode;
}

pub fn sanitize(alloc: std.mem.Allocator, val: JsonValue): anyerror!JsonValue {
    if (isBareObject(val)) {
        let items = try unsafe { alloc.alloc(JsonValue, val.obj_val.len) };
        for (i of 0..val.obj_val.len) {
            let single = try unsafe { alloc.alloc(JsonField, 1) };
            single[0] = JsonField { key: val.obj_val[i].key, value: try sanitize(alloc, val.obj_val[i].value) };
            items[i] = JsonValue { tag: .Object, obj_val: single };
        }
        return JsonValue { tag: .Array, arr_val: items };
    }
    if (val.tag == .Array) {
        let items = try unsafe { alloc.alloc(JsonValue, val.arr_val.len) };
        for (i of 0..val.arr_val.len) {
            items[i] = try toNode(alloc, val.arr_val[i]);
        }
        return JsonValue { tag: .Array, arr_val: items };
    }
    if (val.tag == .Null) {
        return JsonValue { tag: .Array, arr_val: try unsafe { alloc.alloc(JsonValue, 0) } };
    }
    if (val.tag == .String) {
        let items = try unsafe { alloc.alloc(JsonValue, 1) };
        items[0] = val;
        return JsonValue { tag: .Array, arr_val: items };
    }
    if (val.tag == .Number) {
        let items = try unsafe { alloc.alloc(JsonValue, 1) };
        items[0] = JsonValue { tag: .String, str_val: try numberToText(alloc, val.num_val) };
        return JsonValue { tag: .Array, arr_val: items };
    }
    return error.InvalidChildNode;
}

pub fn parseTag(alloc: std.mem.Allocator, spec: []const u8): !ParsedTag {
    if (spec.len == 0 || (spec[0] >= '0' && spec[0] <= '9')) return error.InvalidTagKey;
    let parts = ParsedTag {};
    let idx: usize = 0;
    while (idx < spec.len && spec[idx] != '.' && spec[idx] != '#') {
        idx += 1;
    }
    if (idx > 0) {
        const tag_name = spec[0..idx];
        if (!isValidName(tag_name)) return error.InvalidTagName;
        parts.name = tag_name;
    }
    if (idx < spec.len && spec[idx] == '#') {
        const id_start = idx + 1;
        idx = id_start;
        while (idx < spec.len && spec[idx] != '.' && spec[idx] != '#') {
            idx += 1;
        }
        const id_val = spec[id_start..idx];
        if (!isValidName(id_val)) return error.InvalidTagId;
        parts.attribs.id = id_val;
    }
    let class_buf = OwnedBytes.init(alloc);
    while (idx < spec.len) {
        if (spec[idx] != '.') return error.InvalidTagKey;
        const cls_start = idx + 1;
        idx = cls_start;
        while (idx < spec.len && spec[idx] != '.') {
            idx += 1;
        }
        const cls = spec[cls_start..idx];
        if (!isValidName(cls)) return error.InvalidTagClass;
        if (class_buf.items.len > 0) try class_buf.appendByte(' ');
        try class_buf.appendSlice(cls);
    }
    if (class_buf.items.len > 0) {
        parts.attribs.class_name = try class_buf.toOwnedSlice();
    }
    return parts;
}

fn makeTextNode(alloc: std.mem.Allocator, text: []const u8): !*DomNode {
    let node = try unsafe { alloc.create(DomNode) };
    node.* = DomNode { node_type: .Text, data: text };
    return node;
}

fn convertArray(alloc: std.mem.Allocator, arr: []const JsonValue, parent: (*DomNode)?): anyerror![]*DomNode {
    let children = try unsafe { alloc.alloc(*DomNode, arr.len) };
    let prev_tag: (*DomNode)? = null;
    for (i of 0..arr.len) {
        const v = arr[i];
        if (v.tag == .String) {
            children[i] = try makeTextNode(alloc, v.str_val);
        } else if (v.tag == .Object && v.obj_val.len == 1) {
            const f = v.obj_val[0];
            let node = try unsafe { alloc.create(DomNode) };
            const parsed = try parseTag(alloc, f.key);
            node.* = DomNode {
                node_type: .Tag,
                name: parsed.name,
                attribs: parsed.attribs,
                parent: parent,
            };
            if (f.value.tag == .String) {
                let single = try unsafe { alloc.alloc(*DomNode, 1) };
                single[0] = try makeTextNode(alloc, f.value.str_val);
                node.children = single;
            } else if (f.value.tag == .Array) {
                node.children = try convertArray(alloc, f.value.arr_val, node);
            } else {
                return error.InvalidNode;
            }
            if (p := prev_tag) {
                p.next = node;
                node.prev = p;
            }
            prev_tag = node;
            children[i] = node;
        } else {
            return error.InvalidNode;
        }
    }
    return children;
}

pub fn saneObjectToDom(alloc: std.mem.Allocator, sane: JsonValue): ![]*DomNode {
    if (sane.tag != .Array) return error.InvalidInput;
    return convertArray(alloc, sane.arr_val, null);
}

pub fn objectToDom(alloc: std.mem.Allocator, obj: JsonValue): ![]*DomNode {
    if (obj.tag != .Array && !isBareObject(obj)) return error.InvalidInput;
    const sane = try sanitize(alloc, obj);
    return saneObjectToDom(alloc, sane);
}

fn writeNodeMarkup(alloc: std.mem.Allocator, out: *std.ArrayList(u8), node: *const DomNode): anyerror!void {
    if (node.node_type == .Text) {
        try out.appendSlice(alloc, node.data);
        return;
    }
    try out.append(alloc, '<');
    try out.appendSlice(alloc, node.name);
    if (id_val := node.attribs.id) {
        try out.appendSlice(alloc, " id=\"");
        try out.appendSlice(alloc, id_val);
        try out.append(alloc, '"');
    }
    if (cls_val := node.attribs.class_name) {
        try out.appendSlice(alloc, " class=\"");
        try out.appendSlice(alloc, cls_val);
        try out.append(alloc, '"');
    }
    try out.append(alloc, '>');
    for (child of node.children) {
        try writeNodeMarkup(alloc, out, child);
    }
    try out.appendSlice(alloc, "</");
    try out.appendSlice(alloc, node.name);
    try out.append(alloc, '>');
}

pub fn domToMarkup(alloc: std.mem.Allocator, nodes: []const *DomNode): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    for (node of nodes) {
        try writeNodeMarkup(alloc, &out, node);
    }
    return out.toOwnedSlice(alloc);
}

pub fn object2markup(alloc: std.mem.Allocator, obj: JsonValue): ![]u8 {
    const dom = try objectToDom(alloc, obj);
    return domToMarkup(alloc, dom);
}

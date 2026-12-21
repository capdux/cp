// Utility helpers and lightweight HTML/markup DOM parser for renderkid@3.0.0 (port of lib/tools.js)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isSpace, isAlpha, isDigit, strEq, eqIgnoreCase } from "cap:ascii";
import { JsonValue } from "cap:json";
import { DomNode, DomNodeType, DomAttribs, objectToDom as dcObjectToDom } from "dom-converter";

pub const DEFAULT_TERMINAL_WIDTH: usize = 80;

/// Return default terminal column width (80 in non-TTY / portable mode).
pub fn getCols(): usize {
    return DEFAULT_TERMINAL_WIDTH;
}

/// Repeat a string `count` times into a newly allocated buffer.
pub fn repeatString(alloc: std.mem.Allocator, s: []const u8, count: usize): ![]u8 {
    let out = OwnedBytes.init(alloc);
    if (s.len == 0 or count == 0) return out.toOwnedSlice();
    try out.reserve(s.len * count);
    for (_i of 0..count) {
        try out.appendSlice(s);
    }
    return out.toOwnedSlice();
}

/// Escape special RenderKid markup characters (`&`, `<`, `>`, `"`) for safe literal rendering.
pub fn quote(alloc: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (i of 0..str.len) {
        const c = str[i];
        if (c == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (c == '"') {
            try out.appendSlice(alloc, "&quot;");
        } else {
            try out.append(alloc, c);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Replace all occurrences of `needle` with `replacement` in `input`.
pub fn replaceAll(alloc: std.mem.Allocator, input: []const u8, needle: []const u8, replacement: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    if (needle.len == 0) {
        try out.appendSlice(alloc, input);
        return out.toOwnedSlice(alloc);
    }
    let i: usize = 0;
    while (i < input.len) {
        if (i + needle.len <= input.len and strEq(input[i .. i + needle.len], needle)) {
            try out.appendSlice(alloc, replacement);
            i += needle.len;
        } else {
            try out.append(alloc, input[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Collapse runs of ASCII whitespace into a single space `' '`.
pub fn collapseWhitespace(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let in_ws = false;
    for (i of 0..input.len) {
        const c = input[i];
        if (isSpace(c)) {
            if (!in_ws) {
                try out.append(alloc, ' ');
                in_ws = true;
            }
        } else {
            try out.append(alloc, c);
            in_ws = false;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Lightweight mutable DOM tree node compatible with RenderKid's HTML & CSS selector engine.
pub struct RkNode {
    node_type: DomNodeType = .Tag,
    name: []u8,
    data: []u8,
    id: ([]u8)? = null,
    class_name: ([]u8)? = null,
    parent: (*RkNode)? = null,
    children: std.ArrayList(*RkNode) = std.ArrayList(*RkNode).empty,

    pub static fn createTag(alloc: std.mem.Allocator, tag_name: []const u8): !*RkNode {
        let n = try unsafe { alloc.create(RkNode) };
        errdefer { unsafe { alloc.destroy(n); } }
        n.* = RkNode{
            node_type: .Tag,
            name: try unsafe { alloc.dupe(u8, tag_name) },
            data: try unsafe { alloc.dupe(u8, "") },
        };
        return n;
    }

    pub static fn createText(alloc: std.mem.Allocator, text: []const u8): !*RkNode {
        let n = try unsafe { alloc.create(RkNode) };
        errdefer { unsafe { alloc.destroy(n); } }
        n.* = RkNode{
            node_type: .Text,
            name: try unsafe { alloc.dupe(u8, "") },
            data: try unsafe { alloc.dupe(u8, text) },
        };
        return n;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.data); }
        if (id_s := _.id) unsafe { alloc.free(id_s); }
        if (cls_s := _.class_name) unsafe { alloc.free(cls_s); }
        for (i of 0.._.children.items.len) {
            _.children.items[i].deinit(alloc);
            unsafe { alloc.destroy(_.children.items[i]); }
        }
        _.children.deinit(alloc);
    }

    pub fn appendChild(*_, alloc: std.mem.Allocator, child: *RkNode): !void {
        child.parent = _;
        try _.children.append(alloc, child);
    }

    pub fn hasClass(cls: []const u8): bool {
        const cn = _.class_name orelse return false;
        let it = std.mem.tokenizeScalar(u8, cn, ' ');
        while (tok := it.next()) {
            if (strEq(tok, cls)) return true;
        }
        return false;
    }
}

fn isVoidTag(name: []const u8): bool {
    return eqIgnoreCase(name, "br") or eqIgnoreCase(name, "hr") or eqIgnoreCase(name, "img") or eqIgnoreCase(name, "input");
}

fn parseAttributes(alloc: std.mem.Allocator, raw_attrs: []const u8, node: *RkNode): !void {
    let i: usize = 0;
    while (i < raw_attrs.len) {
        while (i < raw_attrs.len and isSpace(raw_attrs[i])) i += 1;
        if (i >= raw_attrs.len) break;
        const key_start = i;
        while (i < raw_attrs.len and !isSpace(raw_attrs[i]) and raw_attrs[i] != '=' and raw_attrs[i] != '/') i += 1;
        const key = raw_attrs[key_start..i];
        while (i < raw_attrs.len and isSpace(raw_attrs[i])) i += 1;
        let val: []const u8 = "";
        if (i < raw_attrs.len and raw_attrs[i] == '=') {
            i += 1;
            while (i < raw_attrs.len and isSpace(raw_attrs[i])) i += 1;
            if (i < raw_attrs.len and (raw_attrs[i] == '"' or raw_attrs[i] == '\'')) {
                const q = raw_attrs[i];
                i += 1;
                const val_start = i;
                while (i < raw_attrs.len and raw_attrs[i] != q) i += 1;
                val = raw_attrs[val_start..i];
                if (i < raw_attrs.len) i += 1;
            } else {
                const val_start = i;
                while (i < raw_attrs.len and !isSpace(raw_attrs[i]) and raw_attrs[i] != '/') i += 1;
                val = raw_attrs[val_start..i];
            }
        }
        if (eqIgnoreCase(key, "id")) {
            if (old := node.id) unsafe { alloc.free(old); }
            node.id = try unsafe { alloc.dupe(u8, val) };
        } else if (eqIgnoreCase(key, "class")) {
            if (old := node.class_name) unsafe { alloc.free(old); }
            node.class_name = try unsafe { alloc.dupe(u8, val) };
        }
    }
}

/// Parse an HTML-like markup string into a root `RkNode` container whose children are the parsed top-level nodes.
pub fn stringToDom(alloc: std.mem.Allocator, input: []const u8): !*RkNode {
    let container = try RkNode.createTag(alloc, "__fragment");
    errdefer {
        container.deinit(alloc);
        unsafe { alloc.destroy(container); }
    }

    let stack = ManagedVec<*RkNode>.init(alloc);
    try stack.push(container);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '<') {
            const close_idx = std.mem.indexOfScalarPos(u8, input, i + 1, '>');
            if (close_idx == null) {
                const txt = try RkNode.createText(alloc, input[i..]);
                try stack.items[stack.items.len - 1].appendChild(alloc, txt);
                break;
            }
            const end_pos = close_idx.?;
            const inner = std.mem.trim(u8, input[i + 1 .. end_pos], " \t\r\n");
            i = end_pos + 1;

            if (inner.len == 0) continue;
            if (inner[0] == '/') {
                // Closing tag: pop matching ancestor if present
                const close_name = std.mem.trim(u8, inner[1..], " \t\r\n");
                let k: usize = stack.items.len;
                while (k > 1) {
                    k -= 1;
                    if (eqIgnoreCase(stack.items[k].name, close_name)) {
                        stack.shrinkRetainingCapacity(k);
                        break;
                    }
                }
                continue;
            }

            const self_closing = inner[inner.len - 1] == '/';
            const clean_inner = if (self_closing) std.mem.trimEnd(u8, inner[0 .. inner.len - 1], " \t\r\n") else inner;

            let name_end: usize = 0;
            while (name_end < clean_inner.len and !isSpace(clean_inner[name_end])) name_end += 1;
            const tag_name = clean_inner[0..name_end];
            const raw_attrs = clean_inner[name_end..];

            let elem = try RkNode.createTag(alloc, tag_name);
            try parseAttributes(alloc, raw_attrs, elem);
            try stack.items[stack.items.len - 1].appendChild(alloc, elem);

            if (!self_closing and !isVoidTag(tag_name)) {
                try stack.push(elem);
            }
        } else {
            const next_lt = std.mem.indexOfScalarPos(u8, input, i, '<') orelse input.len;
            const txt = try RkNode.createText(alloc, input[i..next_lt]);
            try stack.items[stack.items.len - 1].appendChild(alloc, txt);
            i = next_lt;
        }
    }

    return container;
}

fn convertDcNode(alloc: std.mem.Allocator, src: *const DomNode): !*RkNode {
    if (src.node_type == .Text) {
        return RkNode.createText(alloc, src.data);
    }
    let elem = try RkNode.createTag(alloc, src.name);
    errdefer {
        elem.deinit(alloc);
        unsafe { alloc.destroy(elem); }
    }
    if (id_s := src.attribs.id) elem.id = try unsafe { alloc.dupe(u8, id_s) };
    if (cls_s := src.attribs.class_name) elem.class_name = try unsafe { alloc.dupe(u8, cls_s) };
    for (i of 0..src.children.len) {
        const child = try convertDcNode(alloc, src.children[i]);
        try elem.appendChild(alloc, child);
    }
    return elem;
}

/// Convert a `cap:json` object/array into an `RkNode` DOM tree via `dom-converter`.
pub fn objectToDom(alloc: std.mem.Allocator, val: JsonValue): !*RkNode {
    const dc_nodes = try dcObjectToDom(alloc, val);
    let container = try RkNode.createTag(alloc, "__fragment");
    errdefer {
        container.deinit(alloc);
        unsafe { alloc.destroy(container); }
    }
    for (i of 0..dc_nodes.len) {
        const child = try convertDcNode(alloc, dc_nodes[i]);
        try container.appendChild(alloc, child);
    }
    return container;
}

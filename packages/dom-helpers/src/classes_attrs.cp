import { eqIgnoreCase, trim } from "cap:ascii";
import { DomNode, KvEntry } from "./dom.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub fn hasClass(node: *const DomNode, class_name: []const u8): bool {
    if (class_name.len == 0) return false;
    let it = std.mem.tokenizeAny(u8, node.class_name, " \t\r\n");
    while (tok := it.next()) {
        if (std.mem.eql(u8, tok, class_name)) return true;
    }
    return false;
}

pub fn addClass(node: *DomNode, class_name: []const u8): !void {
    if (class_name.len == 0 or hasClass(node, class_name)) return;
    const cur = trim(node.class_name);
    const updated = if (cur.len == 0)
        try unsafe { node.allocator.dupe(u8, class_name) }
    else
        try std.fmt.allocPrint(node.allocator, "{s} {s}", .{ cur, class_name });
    unsafe { node.allocator.free(node.class_name); }
    node.class_name = updated;
}

pub fn removeClass(node: *DomNode, class_name: []const u8): !void {
    if (!hasClass(node, class_name)) return;
    let out = OwnedBytes.init(node.allocator);
    let it = std.mem.tokenizeAny(u8, node.class_name, " \t\r\n");
    let first = true;
    while (tok := it.next()) {
        if (std.mem.eql(u8, tok, class_name)) continue;
        if (!first) try out.appendByte(' ');
        try out.appendSlice(tok);
        first = false;
    }
    const owned = try out.toOwnedSlice();
    unsafe { node.allocator.free(node.class_name); }
    node.class_name = owned;
}

pub fn toggleClass(node: *DomNode, class_name: []const u8): !void {
    if (hasClass(node, class_name)) {
        try removeClass(node, class_name);
    } else {
        try addClass(node, class_name);
    }
}

pub fn getAttribute(node: *const DomNode, name: []const u8): string? {
    for (a in node.attrs.items) {
        if (eqIgnoreCase(a.key, name)) return a.value;
    }
    return null;
}

pub fn setAttribute(node: *DomNode, name: []const u8, value: string?): !void {
    let i: usize = 0;
    while (i < node.attrs.items.len) {
        if (eqIgnoreCase(node.attrs.items[i].key, name)) {
            if (val := value) {
                unsafe { node.allocator.free(node.attrs.items[i].value); }
                node.attrs.items[i].value = try unsafe { node.allocator.dupe(u8, val) };
                return;
            } else {
                const removed = node.attrs.orderedRemove(i);
                unsafe { node.allocator.free(removed.key); }
                unsafe { node.allocator.free(removed.value); }
                return;
            }
        }
        i += 1;
    }
    if (val := value) {
        try node.attrs.append(node.allocator, KvEntry{
            .key = try unsafe { node.allocator.dupe(u8, name) },
            .value = try unsafe { node.allocator.dupe(u8, val) },
        });
    }
}

pub fn getText(node: *const DomNode, allocator: std.mem.Allocator): ![]u8 {
    if (node.children.items.len == 0) {
        return try unsafe { allocator.dupe(u8, node.text_content) };
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try collectText(node, allocator, &out);
    return try out.toOwnedSlice(allocator);
}

fn collectText(node: *const DomNode, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
    if (node.text_content.len > 0) try out.appendSlice(allocator, node.text_content);
    for (c in node.children.items) {
        try collectText(c, allocator, out);
    }
}

pub fn setText(node: *DomNode, value: []const u8): !void {
    clear(node);
    unsafe { node.allocator.free(node.text_content); }
    node.text_content = try unsafe { node.allocator.dupe(u8, value) };
}

pub fn clear(node: *DomNode) {
    for (c in node.children.items) {
        c.parent = null;
    }
    node.children.clearRetainingCapacity();
}

pub fn remove(node: *DomNode): (*DomNode)? {
    const p = node.parent ?? return null;
    let i: usize = 0;
    while (i < p.children.items.len) {
        if (p.children.items[i] == node) {
            * = p.children.orderedRemove(i);
            node.parent = null;
            return node;
        }
        i += 1;
    }
    return null;
}

pub fn prepend(node: *DomNode, parent: *DomNode): !void {
    try parent.children.insert(parent.allocator, 0, node);
    node.parent = parent;
}

pub fn insertAfter(node: *DomNode, ref_node: *DomNode): !bool {
    const p = ref_node.parent ?? return false;
    let i: usize = 0;
    while (i < p.children.items.len) {
        if (p.children.items[i] == ref_node) {
            try p.children.insert(p.allocator, i + 1, node);
            node.parent = p;
            return true;
        }
        i += 1;
    }
    return false;
}

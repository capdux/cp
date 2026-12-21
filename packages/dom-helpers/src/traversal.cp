import { eqIgnoreCase, trim } from "cap:ascii";
import { DomNode, ELEMENT_NODE } from "./dom.cp";
import { hasClass, getAttribute } from "./classes_attrs.cp";
const std = @import("std");

fn matchesSingle(node: *const DomNode, sel_raw: []const u8): bool {
    const sel = trim(sel_raw);
    if (sel.len == 0 or node.node_type != ELEMENT_NODE) return false;
    if (std.mem.eql(u8, sel, "*")) return true;
    if (sel[0] == '#') {
        return std.mem.eql(u8, node.id, sel[1..]);
    }
    if (sel[0] == '.') {
        return hasClass(node, sel[1..]);
    }
    if (sel[0] == '[' and sel[sel.len - 1] == ']') {
        const inner = sel[1 .. sel.len - 1];
        if (eq_pos := std.mem.indexOfScalar(u8, inner, '=')) {
            const k = trim(inner[0..eq_pos]);
            let v = trim(inner[eq_pos + 1 ..]);
            if (v.len >= 2 and ((v[0] == '"' and v[v.len - 1] == '"') or (v[0] == '\'' and v[v.len - 1] == '\''))) {
                v = v[1 .. v.len - 1];
            }
            const actual = getAttribute(node, k) ?? return false;
            return std.mem.eql(u8, actual, v);
        }
        return getAttribute(node, trim(inner)) != null;
    }
    if (dot := std.mem.indexOfScalar(u8, sel, '.')) {
        const tag_part = sel[0..dot];
        const cls_part = sel[dot + 1 ..];
        return eqIgnoreCase(node.tag_name, tag_part) and hasClass(node, cls_part);
    }
    return eqIgnoreCase(node.tag_name, sel);
}

pub fn matches(node: *const DomNode, selector: []const u8): bool {
    let it = std.mem.splitScalar(u8, selector, ',');
    while (part := it.next()) {
        if (matchesSingle(node, part)) return true;
    }
    return false;
}

pub fn contains(context: *const DomNode, node: *const DomNode): bool {
    if (context == node) return true;
    let cur: (*const DomNode)? = node.parent;
    while (p := cur) {
        if (p == context) return true;
        cur = p.parent;
    }
    return false;
}

pub fn closest(node: *DomNode, selector: []const u8, stop_at: (*const DomNode)?): (*DomNode)? {
    let cur: (*DomNode)? = node;
    while (n := cur) {
        if (matches(n, selector)) return n;
        if (stop := stop_at) {
            if (n == stop) return null;
        }
        cur = n.parent;
    }
    return null;
}

pub fn querySelectorAll(root: *DomNode, allocator: std.mem.Allocator, selector: []const u8): ![]*DomNode {
    let out = std.ArrayListUnmanaged(*DomNode).empty;
    errdefer out.deinit(allocator);
    try collectMatches(root, allocator, selector, &out);
    return try out.toOwnedSlice(allocator);
}

fn collectMatches(node: *DomNode, allocator: std.mem.Allocator, selector: []const u8, out: *std.ArrayListUnmanaged(*DomNode)): !void {
    for (c in node.children.items) {
        if (matches(c, selector)) try out.append(allocator, c);
        try collectMatches(c, allocator, selector, out);
    }
}

pub fn childNodes(node: *const DomNode, allocator: std.mem.Allocator): ![]*DomNode {
    return try unsafe { allocator.dupe(*DomNode, node.children.items) };
}

pub fn childElements(node: *const DomNode, allocator: std.mem.Allocator): ![]*DomNode {
    let out = std.ArrayListUnmanaged(*DomNode).empty;
    errdefer out.deinit(allocator);
    for (c in node.children.items) {
        if (c.node_type == ELEMENT_NODE) try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parents(node: *DomNode, allocator: std.mem.Allocator): ![]*DomNode {
    let out = std.ArrayListUnmanaged(*DomNode).empty;
    errdefer out.deinit(allocator);
    let cur = node.parent;
    while (p := cur) {
        if (p.node_type == ELEMENT_NODE) try out.append(allocator, p);
        cur = p.parent;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn siblings(node: *DomNode, allocator: std.mem.Allocator): ![]*DomNode {
    let out = std.ArrayListUnmanaged(*DomNode).empty;
    errdefer out.deinit(allocator);
    const p = node.parent ?? return try out.toOwnedSlice(allocator);
    for (c in p.children.items) {
        if (c.node_type == ELEMENT_NODE and c != node) try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn nextUntil(node: *DomNode, allocator: std.mem.Allocator, selector: []const u8): ![]*DomNode {
    let out = std.ArrayListUnmanaged(*DomNode).empty;
    errdefer out.deinit(allocator);
    const p = node.parent ?? return try out.toOwnedSlice(allocator);
    let found = false;
    for (c in p.children.items) {
        if (c == node) {
            found = true;
            continue;
        }
        if (!found) continue;
        if (c.node_type != ELEMENT_NODE) continue;
        if (matches(c, selector)) break;
        try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

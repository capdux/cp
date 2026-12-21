// Extended Selection set operations, traversal ranges (*Until), and Node text/readability metrics.
// Mirrors crates.io/dom_query selection.rs and node/node_ref.rs extended utilities.
const std = @import("std");
import { isHtmlWhitespace } from "./entities.cp";
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";
import {
    parentElementOf,
    prevElementSibling,
    nextElementSibling,
    collectChildren,
    collectDescendants,
} from "./traversal.cp";
import { extractText } from "./text_formatting.cp";
import { Matcher } from "./matcher.cp";
import { NodeRef } from "./node_ref.cp";
import { Selection } from "./selection.cp";
import { wrapWithHtml } from "./tree_ops_ext.cp";

fn containsNodeId(nodes: []const NodeRef, id: NodeId): bool {
    for (n of nodes) {
        if (n.id.eql(id)) return true;
    }
    return false;
}

/// Return a new Selection containing the union of nodes in `a` and `b` (deduplicated).
pub fn unionSelections(alloc: std.mem.Allocator, a: *const Selection, b: *const Selection): !Selection {
    let out = Selection.empty(alloc);
    errdefer out.deinit();
    for (n of a.nodes.items) {
        if (!containsNodeId(out.nodes.items, n.id)) try out.nodes.append(alloc, n);
    }
    for (n of b.nodes.items) {
        if (!containsNodeId(out.nodes.items, n.id)) try out.nodes.append(alloc, n);
    }
    return out;
}

/// Return a new Selection containing only nodes present in BOTH `a` and `b`.
pub fn intersectSelections(alloc: std.mem.Allocator, a: *const Selection, b: *const Selection): !Selection {
    let out = Selection.empty(alloc);
    errdefer out.deinit();
    for (n of a.nodes.items) {
        if (containsNodeId(b.nodes.items, n.id) && !containsNodeId(out.nodes.items, n.id)) {
            try out.nodes.append(alloc, n);
        }
    }
    return out;
}

/// Return a new Selection containing nodes in `a` that are NOT in `b`.
pub fn diffSelections(alloc: std.mem.Allocator, a: *const Selection, b: *const Selection): !Selection {
    let out = Selection.empty(alloc);
    errdefer out.deinit();
    for (n of a.nodes.items) {
        if (!containsNodeId(b.nodes.items, n.id) && !containsNodeId(out.nodes.items, n.id)) {
            try out.nodes.append(alloc, n);
        }
    }
    return out;
}

/// Slice a Selection by `[start..end)` bounds (clamped safely).
pub fn sliceSelection(alloc: std.mem.Allocator, sel: *const Selection, start: usize, end_opt: usize?): !Selection {
    let out = Selection.empty(alloc);
    errdefer out.deinit();
    const total = sel.nodes.items.len;
    const s = @min(start, total);
    const e = if (ev := end_opt) @min(ev, total) else total;
    if (s >= e) return out;
    let i = s;
    while (i < e) {
        try out.nodes.append(alloc, sel.nodes.items[i]);
        i += 1;
    }
    return out;
}

/// Collect following element siblings of each node in `sel` up to (but not including) the first matching `stop_sel`.
pub fn nextUntil(alloc: std.mem.Allocator, sel: *const Selection, stop_sel: []const u8): !Selection {
    let m = try Matcher.init(alloc, stop_sel);
    defer m.deinit(alloc);
    let out = Selection.empty(alloc);
    errdefer out.deinit();

    for (n of sel.nodes.items) {
        let cur = nextElementSibling(n.tree, n.id);
        while (sid := cur) {
            if (m.matches(alloc, n.tree, sid)) break;
            if (!containsNodeId(out.nodes.items, sid)) {
                try out.nodes.append(alloc, NodeRef.init(sid, n.tree));
            }
            cur = nextElementSibling(n.tree, sid);
        }
    }
    return out;
}

/// Collect preceding element siblings of each node in `sel` up to (but not including) the first matching `stop_sel`.
pub fn prevUntil(alloc: std.mem.Allocator, sel: *const Selection, stop_sel: []const u8): !Selection {
    let m = try Matcher.init(alloc, stop_sel);
    defer m.deinit(alloc);
    let out = Selection.empty(alloc);
    errdefer out.deinit();

    for (n of sel.nodes.items) {
        let cur = prevElementSibling(n.tree, n.id);
        while (sid := cur) {
            if (m.matches(alloc, n.tree, sid)) break;
            if (!containsNodeId(out.nodes.items, sid)) {
                try out.nodes.append(alloc, NodeRef.init(sid, n.tree));
            }
            cur = prevElementSibling(n.tree, sid);
        }
    }
    return out;
}

/// Collect ancestor elements of each node in `sel` up to (but not including) the first matching `stop_sel`.
pub fn parentsUntil(alloc: std.mem.Allocator, sel: *const Selection, stop_sel: []const u8): !Selection {
    let m = try Matcher.init(alloc, stop_sel);
    defer m.deinit(alloc);
    let out = Selection.empty(alloc);
    errdefer out.deinit();

    for (n of sel.nodes.items) {
        let cur = parentElementOf(n.tree, n.id);
        while (pid := cur) {
            if (m.matches(alloc, n.tree, pid)) break;
            if (!containsNodeId(out.nodes.items, pid)) {
                try out.nodes.append(alloc, NodeRef.init(pid, n.tree));
            }
            cur = parentElementOf(n.tree, pid);
        }
    }
    return out;
}

/// Collect all direct child nodes (including Text and Comment nodes) of every node in `sel`.
pub fn contentsOf(alloc: std.mem.Allocator, sel: *const Selection): !Selection {
    let out = Selection.empty(alloc);
    errdefer out.deinit();
    for (n of sel.nodes.items) {
        let kids = try collectChildren(alloc, n.tree, n.id, false);
        defer kids.deinit(alloc);
        for (cid of kids.items) {
            if (!containsNodeId(out.nodes.items, cid)) {
                try out.nodes.append(alloc, NodeRef.init(cid, n.tree));
            }
        }
    }
    return out;
}

/// Wrap each node in `sel` with the element parsed from `wrapper_html`.
pub fn wrapEachHtml(sel: *const Selection, wrapper_html: []const u8): !void {
    for (n of sel.nodes.items) {
        * = try wrapWithHtml(n.tree, n.id, wrapper_html);
    }
}

/// Unwrap the parent of each node in `sel` (replacing parent with its children).
pub fn unwrapEach(sel: *const Selection) {
    for (n of sel.nodes.items) {
        if (pid := parentElementOf(n.tree, n.id)) {
            n.tree.unwrapNode(pid);
        }
    }
}

/// Collect attribute `attr_name` values for every node in `sel` that possesses it.
pub fn collectAttrValues(alloc: std.mem.Allocator, sel: *const Selection, attr_name: []const u8): !std.ArrayListUnmanaged([]u8) {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (s of out.items) unsafe { alloc.free(s); }
        out.deinit(alloc);
    }
    for (n of sel.nodes.items) {
        if (val := n.attr(attr_name)) {
            try out.append(alloc, try unsafe { alloc.dupe(u8, val) });
        }
    }
    return out;
}

/// Collect the text content of each node in `sel` as a separate string.
pub fn collectNodeTexts(alloc: std.mem.Allocator, sel: *const Selection): !std.ArrayListUnmanaged([]u8) {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (s of out.items) unsafe { alloc.free(s); }
        out.deinit(alloc);
    }
    for (n of sel.nodes.items) {
        try out.append(alloc, try n.text(alloc));
    }
    return out;
}

/// Count normalized characters in `node_id` (collapsing consecutive whitespace to 1 char, trimming ends).
/// Mirrors `dom_query::NodeRef::normalized_char_count`.
pub fn normalizedCharCount(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): !usize {
    const raw = try extractText(alloc, tree, node_id);
    defer { unsafe { alloc.free(raw); } }

    let count: usize = 0;
    let in_ws = true;
    for (c of raw) {
        if (isHtmlWhitespace(c)) {
            if (!in_ws) {
                count += 1;
                in_ws = true;
            }
        } else {
            count += 1;
            in_ws = false;
        }
    }
    if (in_ws && count > 0) count -= 1;
    return count;
}

/// Count whitespace-delimited words in the text of `node_id`.
pub fn wordCount(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): !usize {
    const raw = try extractText(alloc, tree, node_id);
    defer { unsafe { alloc.free(raw); } }

    let words: usize = 0;
    let in_word = false;
    for (c of raw) {
        if (isHtmlWhitespace(c)) {
            in_word = false;
        } else if (!in_word) {
            words += 1;
            in_word = true;
        }
    }
    return words;
}

/// Compute link text density (ratio of text length inside `<a>` descendants to total text length, 0.0..=1.0).
pub fn linkDensity(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): !f64 {
    const total = try normalizedCharCount(alloc, tree, node_id);
    if (total == 0) return 0.0;

    let desc = try collectDescendants(alloc, tree, node_id, true);
    defer desc.deinit(alloc);
    let link_chars: usize = 0;
    for (cid of desc.items) {
        const cn = tree.get(cid) orelse continue;
        if (cn.hasTagName("a")) {
            link_chars += try normalizedCharCount(alloc, tree, cid);
        }
    }
    const ratio = @as(f64, @floatFromInt(link_chars)) / @as(f64, @floatFromInt(total));
    return if (ratio > 1.0) 1.0 else ratio;
}

/// Return the nearest enclosing HTML table context tag name (`"table"`, `"thead"`, `"tbody"`, `"tfoot"`, `"tr"`), if any.
/// Mirrors `dom_query::node::table_context_name`.
pub fn tableContextName(tree: *const Tree, node_id: NodeId): ([]const u8)? {
    let cur = parentElementOf(tree, node_id);
    while (pid := cur) {
        const pn = tree.get(pid) orelse break;
        const tag = pn.tagName() orelse "";
        if (std.mem.eql(u8, tag, "table") ||
            std.mem.eql(u8, tag, "thead") ||
            std.mem.eql(u8, tag, "tbody") ||
            std.mem.eql(u8, tag, "tfoot") ||
            std.mem.eql(u8, tag, "tr"))
        {
            return tag;
        }
        cur = parentElementOf(tree, pid);
    }
    return null;
}

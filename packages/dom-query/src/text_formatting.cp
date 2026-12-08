// HTML serialization (outerHtml / innerHtml) and text extraction / formatting.
// Mirrors crates.io/dom_query node/serializing.rs and node/text_formatting.rs.
const std = @import("std");
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";
import { escapeHtmlText, escapeHtmlAttr, isVoidTag, isRawTextTag, isBlockTag, isHtmlWhitespace } from "./entities.cp";

/// Serialize a node and its entire subtree as outer HTML.
pub fn serializeOuterHtml(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeNodeHtml(alloc, tree, id, &out, false);
    return try out.toOwnedSlice(alloc);
}

/// Serialize only the children of a node as inner HTML.
pub fn serializeInnerHtml(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    const node = tree.get(id) orelse return try out.toOwnedSlice(alloc);
    let cur = node.first_child;
    while (cid := cur) {
        try writeNodeHtml(alloc, tree, cid, &out, false);
        const cn = tree.get(cid) orelse break;
        cur = cn.next_sibling;
    }
    return try out.toOwnedSlice(alloc);
}

fn writeNodeHtml(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, out: *std.ArrayListUnmanaged(u8), in_raw: bool): !void {
    const node = tree.get(id) orelse return;
    switch (node.data.kind) {
        NodeKind.Document, NodeKind.Fragment => {
            let cur = node.first_child;
            while (cid := cur) {
                try writeNodeHtml(alloc, tree, cid, out, false);
                const cn = tree.get(cid) orelse break;
                cur = cn.next_sibling;
            }
        },
        NodeKind.Doctype => {
            try out.appendSlice(alloc, "<!DOCTYPE ");
            try out.appendSlice(alloc, if (node.data.doctype_name.len > 0) node.data.doctype_name else "html");
            try out.append(alloc, '>');
        },
        NodeKind.Comment => {
            try out.appendSlice(alloc, "<!--");
            try out.appendSlice(alloc, node.data.text);
            try out.appendSlice(alloc, "-->");
        },
        NodeKind.Text => {
            if (in_raw) {
                try out.appendSlice(alloc, node.data.text);
            } else {
                try escapeHtmlText(alloc, node.data.text, out);
            }
        },
        NodeKind.Element => {
            const el = node.data.element orelse return;
            const tag = el.tagName();
            try out.append(alloc, '<');
            try out.appendSlice(alloc, tag);
            let i: usize = 0;
            while (i < el.attrs.items.len) {
                const a = &el.attrs.items[i];
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, a.name);
                try out.appendSlice(alloc, "=\"");
                try escapeHtmlAttr(alloc, a.value, out);
                try out.append(alloc, '"');
                i += 1;
            }
            try out.append(alloc, '>');
            if (isVoidTag(tag)) return;

            const raw_child = isRawTextTag(tag);
            let cur = node.first_child;
            while (cid := cur) {
                try writeNodeHtml(alloc, tree, cid, out, raw_child);
                const cn = tree.get(cid) orelse break;
                cur = cn.next_sibling;
            }
            try out.appendSlice(alloc, "</");
            try out.appendSlice(alloc, tag);
            try out.append(alloc, '>');
        },
        NodeKind.ProcessingInstruction => {},
    }
}

/// Extract concatenated raw text of `id` and all its descendants.
pub fn extractText(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeRawText(alloc, tree, id, &out);
    return try out.toOwnedSlice(alloc);
}

fn writeRawText(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, out: *std.ArrayListUnmanaged(u8)): !void {
    const node = tree.get(id) orelse return;
    if (node.data.kind == NodeKind.Text) {
        try out.appendSlice(alloc, node.data.text);
        return;
    }
    let cur = node.first_child;
    while (cid := cur) {
        try writeRawText(alloc, tree, cid, out);
        const cn = tree.get(cid) orelse break;
        cur = cn.next_sibling;
    }
}

/// Extract only direct child text nodes of `id` (non-recursive).
pub fn extractImmediateText(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    const node = tree.get(id) orelse return try out.toOwnedSlice(alloc);
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        if (cn.data.kind == NodeKind.Text) {
            try out.appendSlice(alloc, cn.data.text);
        }
        cur = cn.next_sibling;
    }
    return try out.toOwnedSlice(alloc);
}

/// Extract human-readable formatted text (collapsing whitespace, inserting newlines on blocks & `<br>`,
/// preserving `<pre>`, skipping `<script>` and `<style>`).
pub fn formatText(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let pending_space = false;
    try writeFormattedText(alloc, tree, id, &out, false, &pending_space);
    // Trim trailing whitespace
    while (out.items.len > 0 && isHtmlWhitespace(out.items[out.items.len - 1])) {
        * = out.pop();
    }
    return try out.toOwnedSlice(alloc);
}

fn writeFormattedText(
    alloc: std.mem.Allocator,
    tree: *const Tree,
    id: NodeId,
    out: *std.ArrayListUnmanaged(u8),
    in_pre: bool,
    pending_space: *bool,
): !void {
    const node = tree.get(id) orelse return;
    if (node.data.kind == NodeKind.Text) {
        if (in_pre) {
            if (pending_space.* && out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
                try out.append(alloc, ' ');
            }
            pending_space.* = false;
            try out.appendSlice(alloc, node.data.text);
            return;
        }
        for (c of node.data.text) {
            if (isHtmlWhitespace(c)) {
                if (out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
                    pending_space.* = true;
                }
            } else {
                if (pending_space.*) {
                    try out.append(alloc, ' ');
                    pending_space.* = false;
                }
                try out.append(alloc, c);
            }
        }
        return;
    }

    if (node.data.kind == NodeKind.Element) {
        const tag = node.tagName() orelse "";
        if (std.mem.eql(u8, tag, "script") || std.mem.eql(u8, tag, "style") || std.mem.eql(u8, tag, "noscript")) {
            return;
        }
        if (std.mem.eql(u8, tag, "br")) {
            pending_space.* = false;
            try out.append(alloc, '\n');
            return;
        }
        const block = isBlockTag(tag);
        if (block && out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
            pending_space.* = false;
            try out.append(alloc, '\n');
        }
        const child_pre = in_pre || std.mem.eql(u8, tag, "pre");
        let cur = node.first_child;
        while (cid := cur) {
            try writeFormattedText(alloc, tree, cid, out, child_pre, pending_space);
            const cn = tree.get(cid) orelse break;
            cur = cn.next_sibling;
        }
        if (block && out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
            pending_space.* = false;
            try out.append(alloc, '\n');
        }
        return;
    }

    let cur = node.first_child;
    while (cid := cur) {
        try writeFormattedText(alloc, tree, cid, out, in_pre, pending_space);
        const cn = tree.get(cid) orelse break;
        cur = cn.next_sibling;
    }
}

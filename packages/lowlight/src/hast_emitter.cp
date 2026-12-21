// HAST (Hypertext Abstract Syntax Tree) node types and emitter for lowlight@3.3.0
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";

pub enum HastNodeType {
    Root,
    Element,
    Text,
}

pub struct HastData {
    language: ([]const u8)? = null,
    relevance: usize = 0,
}

pub struct HastNode {
    node_type: HastNodeType = .Text,
    tag_name: []const u8 = "",
    value: std.ArrayList(u8) = std.ArrayList(u8).empty,
    class_names: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    children: std.ArrayList(*HastNode) = std.ArrayList(*HastNode).empty,
    data: HastData = .{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
        for (i of 0.._.class_names.items.len) {
            unsafe { alloc.free(_.class_names.items[i]); }
        }
        _.class_names.deinit(alloc);
        for (i of 0.._.children.items.len) {
            _.children.items[i].deinit(alloc);
            unsafe { alloc.destroy(_.children.items[i]); }
        }
        _.children.deinit(alloc);
    }

    pub fn free(*_, alloc: std.mem.Allocator) {
        _.deinit(alloc);
        unsafe { alloc.destroy(_); }
    }

    pub fn hasClass(cls: []const u8): bool {
        for (i of 0.._.class_names.items.len) {
            if (strEq(_.class_names.items[i], cls)) return true;
        }
        return false;
    }

    /// Collect all plain text inside this HAST subtree.
    pub fn toText(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.collectText(alloc, &out);
        return out.toOwnedSlice(alloc);
    }

    fn collectText(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.node_type == .Text) {
            try out.appendSlice(alloc, _.value.items);
            return;
        }
        for (i of 0.._.children.items.len) {
            try _.children.items[i].collectText(alloc, out);
        }
    }

    /// Render the HAST tree to an HTML string (mirrors hast-util-to-html for highlighted spans).
    pub fn toHtml(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeHtml(alloc, &out);
        return out.toOwnedSlice(alloc);
    }

    fn writeHtml(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.node_type == .Text) {
            for (i of 0.._.value.items.len) {
                const c = _.value.items[i];
                if (c == '&') {
                    try out.appendSlice(alloc, "&amp;");
                } else if (c == '<') {
                    try out.appendSlice(alloc, "&lt;");
                } else if (c == '>') {
                    try out.appendSlice(alloc, "&gt;");
                } else {
                    try out.append(alloc, c);
                }
            }
            return;
        }
        if (_.node_type == .Element) {
            try out.append(alloc, '<');
            try out.appendSlice(alloc, _.tag_name);
            if (_.class_names.items.len > 0) {
                try out.appendSlice(alloc, " class=\"");
                for (i of 0.._.class_names.items.len) {
                    if (i > 0) try out.append(alloc, ' ');
                    try out.appendSlice(alloc, _.class_names.items[i]);
                }
                try out.append(alloc, '"');
            }
            try out.append(alloc, '>');
            for (i of 0.._.children.items.len) {
                try _.children.items[i].writeHtml(alloc, out);
            }
            try out.appendSlice(alloc, "</");
            try out.appendSlice(alloc, _.tag_name);
            try out.append(alloc, '>');
            return;
        }
        for (i of 0.._.children.items.len) {
            try _.children.items[i].writeHtml(alloc, out);
        }
    }
}

pub struct HastEmitter {
    alloc: std.mem.Allocator,
    class_prefix: []const u8,
    root: *HastNode,
    stack: std.ArrayList(*HastNode),

    pub static fn init(alloc: std.mem.Allocator, class_prefix: []const u8): !HastEmitter {
        let root = try unsafe { alloc.create(HastNode) };
        root.* = HastNode{ node_type: .Root };
        let stack = ManagedVec<*HastNode>.init(alloc);
        errdefer {
            stack.deinit();
            root.deinit(alloc);
            unsafe { alloc.destroy(root); }
        }
        try stack.push(root);
        return HastEmitter{
            alloc: alloc,
            class_prefix: class_prefix,
            root: root,
            stack: stack,
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.alloc);
    }

    pub fn addText(*_, text: []const u8): !void {
        if (text.len == 0) return;
        const current = _.stack.items[_.stack.items.len - 1];
        if (current.children.items.len > 0) {
            const tail = current.children.items[current.children.items.len - 1];
            if (tail.node_type == .Text) {
                try tail.value.appendSlice(_.alloc, text);
                return;
            }
        }
        let node = try unsafe { _.alloc.create(HastNode) };
        node.* = HastNode{ node_type: .Text };
        errdefer {
            node.deinit(_.alloc);
            unsafe { _.alloc.destroy(node); }
        }
        try node.value.appendSlice(_.alloc, text);
        try current.children.append(_.alloc, node);
    }

    pub fn startScope(*_, raw_name: []const u8): !void {
        try _.openNode(raw_name);
    }

    pub fn endScope(*_) {
        _.closeNode();
    }

    /// Open a span element node. First dot-segment gets `class_prefix`,
    /// subsequent segments get repeated `_` suffixes (matching lowlight/issues/43).
    pub fn openNode(*_, name: []const u8): !void {
        const current = _.stack.items[_.stack.items.len - 1];
        let child = try unsafe { _.alloc.create(HastNode) };
        child.* = HastNode{
            node_type: .Element,
            tag_name: "span",
        };
        errdefer {
            child.deinit(_.alloc);
            unsafe { _.alloc.destroy(child); }
        }

        let it = std.mem.splitScalar(u8, name, '.');
        let idx: usize = 0;
        while (seg := it.next()) {
            let cls = OwnedBytes.init(_.alloc);
            if (idx == 0) {
                try cls.appendSlice(_.class_prefix);
                try cls.appendSlice(seg);
            } else {
                try cls.appendSlice(seg);
                for (_u of 0..idx) {
                    try cls.appendByte('_');
                }
            }
            const owned = try cls.toOwnedSlice();
            try child.class_names.append(_.alloc, owned);
            idx += 1;
        }

        try current.children.append(_.alloc, child);
        try _.stack.append(_.alloc, child);
    }

    pub fn closeNode(*_) {
        if (_.stack.items.len > 1) {
            * = _.stack.pop();
        }
    }

    pub fn addSublanguage(*_, other_root: *HastNode, name: ([]const u8)?): !void {
        const current = _.stack.items[_.stack.items.len - 1];
        if (lang_name := name) {
            let span = try unsafe { _.alloc.create(HastNode) };
            span.* = HastNode{ node_type: .Element, tag_name: "span" };
            errdefer {
                span.deinit(_.alloc);
                unsafe { _.alloc.destroy(span); }
            }
            const owned = try unsafe { _.alloc.dupe(u8, lang_name) };
            try span.class_names.append(_.alloc, owned);
            for (i of 0..other_root.children.items.len) {
                try span.children.append(_.alloc, other_root.children.items[i]);
            }
            other_root.children.clearRetainingCapacity();
            try current.children.append(_.alloc, span);
        } else {
            for (i of 0..other_root.children.items.len) {
                try current.children.append(_.alloc, other_root.children.items[i]);
            }
            other_root.children.clearRetainingCapacity();
        }
    }
}

// DOM NodeId, Element, NodeData, and TreeNode storage structures.
// Mirrors crates.io/dom_query node/node_data.rs, node/inner.rs, and node/id_provider.rs.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { Attr, allocAsciiLower, isHtmlWhitespace, containsWhitespaceToken } from "./entities.cp";

/// Strongly-typed index of a node inside a `Tree`.
pub struct NodeId {
    value: usize,

    pub static fn init(v: usize): NodeId {
        return NodeId { value: v };
    }

    pub fn eql(other: NodeId): bool {
        return _.value == other.value;
    }
}

/// Discriminator for DOM node kinds.
pub enum NodeKind: u8 {
    Document,
    Fragment,
    Doctype,
    Comment,
    Text,
    Element,
    ProcessingInstruction,
}

/// HTML namespace tag.
pub enum Namespace: u8 {
    Html,
    Svg,
    MathMl,
}

/// An HTML/SVG/MathML element with lowercase tag name and ordered attributes.
pub struct Element {
    name: []u8,
    namespace: Namespace,
    attrs: ManagedVec<Attr>,

    pub static fn init(alloc: std.mem.Allocator, tag_name: []const u8): !Element {
        const lower = try allocAsciiLower(alloc, tag_name);
        return Element {
            name: lower,
            namespace: Namespace.Html,
            attrs: ManagedVec<Attr>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        _.name = "";
        for (*a of _.attrs.items) a.deinit(alloc);
        _.attrs.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !Element {
        let out = Element {
            name: try unsafe { alloc.dupe(u8, _.name) },
            namespace: _.namespace,
            attrs: ManagedVec<Attr>.init(alloc),
        };
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            try out.attrs.push(try _.attrs.items[i].clone(alloc));
            i += 1;
        }
        return out;
    }

    pub fn tagName(): []const u8 {
        return _.name;
    }

    pub fn rename(*_, alloc: std.mem.Allocator, new_name: []const u8): !void {
        const lower = try allocAsciiLower(alloc, new_name);
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        _.name = lower;
    }

    pub fn getAttr(attr_name: []const u8): ([]const u8)? {
        const items = _.attrs.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].nameEquals(attr_name)) return items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn hasAttr(attr_name: []const u8): bool {
        return _.getAttr(attr_name) != null;
    }

    pub fn id(): ([]const u8)? {
        return _.getAttr("id");
    }

    pub fn setAttr(*_, alloc: std.mem.Allocator, attr_name: []const u8, val: []const u8): !void {
        for (*a of _.attrs.items) {
            if (a.nameEquals(attr_name)) {
                try a.setValue(alloc, val);
                return;
            }
        }
        const lower_name = try allocAsciiLower(alloc, attr_name);
        errdefer { unsafe { alloc.free(lower_name); } }
        const dup_val = try unsafe { alloc.dupe(u8, val) };
        try _.attrs.push(Attr { name: lower_name, value: dup_val });
    }

    pub fn removeAttr(*_, alloc: std.mem.Allocator, attr_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (_.attrs.items[i].nameEquals(attr_name)) {
                if (removed := _.attrs.orderedRemove(i)) {
                    let r = removed;
                    r.deinit(alloc);
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn removeAttrs(*_, alloc: std.mem.Allocator, names: []const []const u8) {
        for (n of names) {
            * = _.removeAttr(alloc, n);
        }
    }

    pub fn retainAttrs(*_, alloc: std.mem.Allocator, names: []const []const u8) {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            let keep = false;
            for (n of names) {
                if (_.attrs.items[i].nameEquals(n)) {
                    keep = true;
                    break;
                }
            }
            if (!keep) {
                if (removed := _.attrs.orderedRemove(i)) {
                    let r = removed;
                    r.deinit(alloc);
                }
            } else {
                i += 1;
            }
        }
    }

    pub fn removeAllAttrs(*_, alloc: std.mem.Allocator) {
        for (*a of _.attrs.items) a.deinit(alloc);
        _.attrs.clearRetainingCapacity();
    }

    /// Check whether this element's `class` attribute contains all whitespace-separated classes in `class_str`.
    pub fn hasClass(class_str: []const u8): bool {
        const cur = _.getAttr("class") orelse return false;
        let i: usize = 0;
        let saw_any = false;
        while (i < class_str.len) {
            while (i < class_str.len && isHtmlWhitespace(class_str[i])) i += 1;
            const start = i;
            while (i < class_str.len && !isHtmlWhitespace(class_str[i])) i += 1;
            if (i > start) {
                saw_any = true;
                if (!containsWhitespaceToken(cur, class_str[start..i], false)) return false;
            }
        }
        return saw_any;
    }

    /// Add one or more whitespace-separated class names to the `class` attribute without duplicates.
    pub fn addClass(*_, alloc: std.mem.Allocator, class_str: []const u8): !void {
        const cur = _.getAttr("class") orelse "";
        let buf = OwnedBytes.init(alloc);
        if (cur.len > 0) try buf.appendSlice(cur);

        let i: usize = 0;
        while (i < class_str.len) {
            while (i < class_str.len && isHtmlWhitespace(class_str[i])) i += 1;
            const start = i;
            while (i < class_str.len && !isHtmlWhitespace(class_str[i])) i += 1;
            if (i > start) {
                const tok = class_str[start..i];
                if (!containsWhitespaceToken(buf.items, tok, false)) {
                    if (buf.items.len > 0) try buf.appendByte(' ');
                    try buf.appendSlice(tok);
                }
            }
        }
        try _.setAttr(alloc, "class", buf.items);
    }

    /// Remove one or more whitespace-separated class names from the `class` attribute.
    pub fn removeClass(*_, alloc: std.mem.Allocator, class_str: []const u8): !void {
        const cur = _.getAttr("class") orelse return;
        let buf = OwnedBytes.init(alloc);

        let i: usize = 0;
        while (i < cur.len) {
            while (i < cur.len && isHtmlWhitespace(cur[i])) i += 1;
            const start = i;
            while (i < cur.len && !isHtmlWhitespace(cur[i])) i += 1;
            if (i > start) {
                const tok = cur[start..i];
                if (!containsWhitespaceToken(class_str, tok, false)) {
                    if (buf.items.len > 0) try buf.appendByte(' ');
                    try buf.appendSlice(tok);
                }
            }
        }
        if (buf.items.len == 0) {
            * = _.removeAttr(alloc, "class");
        } else {
            try _.setAttr(alloc, "class", buf.items);
        }
    }

    /// Toggle a single class name on this element.
    pub fn toggleClass(*_, alloc: std.mem.Allocator, cls: []const u8): !void {
        if (_.hasClass(cls)) {
            try _.removeClass(alloc, cls);
        } else {
            try _.addClass(alloc, cls);
        }
    }
}

/// Payload stored inside each DOM tree node.
pub struct NodeData {
    kind: NodeKind,
    text: []u8,
    doctype_name: []u8,
    doctype_public_id: []u8,
    doctype_system_id: []u8,
    element: Element?,

    pub static fn document(): NodeData {
        return NodeData {
            kind: NodeKind.Document,
            text: "",
            doctype_name: "",
            doctype_public_id: "",
            doctype_system_id: "",
            element: null,
        };
    }

    pub static fn fragment(): NodeData {
        let d = NodeData.document();
        d.kind = NodeKind.Fragment;
        return d;
    }

    pub static fn textNode(alloc: std.mem.Allocator, s: []const u8): !NodeData {
        let d = NodeData.document();
        d.kind = NodeKind.Text;
        d.text = try unsafe { alloc.dupe(u8, s) };
        return d;
    }

    pub static fn commentNode(alloc: std.mem.Allocator, s: []const u8): !NodeData {
        let d = NodeData.document();
        d.kind = NodeKind.Comment;
        d.text = try unsafe { alloc.dupe(u8, s) };
        return d;
    }

    pub static fn doctypeNode(alloc: std.mem.Allocator, name: []const u8, pub_id: []const u8, sys_id: []const u8): !NodeData {
        let d = NodeData.document();
        d.kind = NodeKind.Doctype;
        d.doctype_name = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(d.doctype_name); } }
        d.doctype_public_id = try unsafe { alloc.dupe(u8, pub_id) };
        errdefer { unsafe { alloc.free(d.doctype_public_id); } }
        d.doctype_system_id = try unsafe { alloc.dupe(u8, sys_id) };
        return d;
    }

    pub static fn elementNode(el: Element): NodeData {
        let d = NodeData.document();
        d.kind = NodeKind.Element;
        d.element = el;
        return d;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        if (_.doctype_name.len > 0) unsafe { alloc.free(_.doctype_name); }
        if (_.doctype_public_id.len > 0) unsafe { alloc.free(_.doctype_public_id); }
        if (_.doctype_system_id.len > 0) unsafe { alloc.free(_.doctype_system_id); }
        _.text = "";
        _.doctype_name = "";
        _.doctype_public_id = "";
        _.doctype_system_id = "";
        if (_.element != null) {
            _.element.?.deinit(alloc);
            _.element = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !NodeData {
        return switch (_.kind) {
            NodeKind.Document => NodeData.document(),
            NodeKind.Fragment => NodeData.fragment(),
            NodeKind.Text => try NodeData.textNode(alloc, _.text),
            NodeKind.Comment => try NodeData.commentNode(alloc, _.text),
            NodeKind.Doctype => try NodeData.doctypeNode(alloc, _.doctype_name, _.doctype_public_id, _.doctype_system_id),
            NodeKind.Element => blk: {
                if (_.element != null) {
                    const el = &_.element.?;
                    break :blk NodeData.elementNode(try el.clone(alloc));
                }
                break :blk NodeData.document();
            },
            NodeKind.ProcessingInstruction => try NodeData.textNode(alloc, _.text),
        };
    }

    pub fn isElement(): bool { return _.kind == NodeKind.Element; }
    pub fn isText(): bool { return _.kind == NodeKind.Text; }
    pub fn isComment(): bool { return _.kind == NodeKind.Comment; }
    pub fn isDocument(): bool { return _.kind == NodeKind.Document; }
    pub fn isFragment(): bool { return _.kind == NodeKind.Fragment; }
}

/// Arena-stored node with intrusive doubly-linked parent/child/sibling pointers.
pub struct TreeNode {
    id: NodeId,
    parent: NodeId?,
    prev_sibling: NodeId?,
    next_sibling: NodeId?,
    first_child: NodeId?,
    last_child: NodeId?,
    data: NodeData,

    pub static fn init(id: NodeId, data: NodeData): TreeNode {
        return TreeNode {
            id: id,
            parent: null,
            prev_sibling: null,
            next_sibling: null,
            first_child: null,
            last_child: null,
            data: data,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
    }

    pub fn isElement(): bool { return _.data.isElement(); }
    pub fn isText(): bool { return _.data.isText(); }
    pub fn isComment(): bool { return _.data.isComment(); }

    pub fn tagName(): ([]const u8)? {
        if (_.data.kind == NodeKind.Element) {
            if (_.data.element != null) {
                const el = &_.data.element.?;
                return el.tagName();
            }
        }
        return null;
    }

    pub fn hasTagName(target: []const u8): bool {
        if (tn := _.tagName()) return std.ascii.eqlIgnoreCase(tn, target);
        return false;
    }

    pub fn getAttr(attr_name: []const u8): ([]const u8)? {
        if (_.data.kind == NodeKind.Element) {
            if (_.data.element != null) {
                const el = &_.data.element.?;
                return el.getAttr(attr_name);
            }
        }
        return null;
    }

    pub fn hasAttr(attr_name: []const u8): bool {
        return _.getAttr(attr_name) != null;
    }

    pub fn setAttr(*_, alloc: std.mem.Allocator, attr_name: []const u8, val: []const u8): !void {
        if (_.data.kind == NodeKind.Element) {
            if (_.data.element != null) {
                try _.data.element.?.setAttr(alloc, attr_name, val);
            }
        }
    }

    pub fn removeAttr(*_, alloc: std.mem.Allocator, attr_name: []const u8): bool {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            return _.data.element.?.removeAttr(alloc, attr_name);
        }
        return false;
    }

    pub fn removeAttrs(*_, alloc: std.mem.Allocator, names: []const []const u8) {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            _.data.element.?.removeAttrs(alloc, names);
        }
    }

    pub fn retainAttrs(*_, alloc: std.mem.Allocator, names: []const []const u8) {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            _.data.element.?.retainAttrs(alloc, names);
        }
    }

    pub fn removeAllAttrs(*_, alloc: std.mem.Allocator) {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            _.data.element.?.removeAllAttrs(alloc);
        }
    }

    pub fn rename(*_, alloc: std.mem.Allocator, new_name: []const u8): !void {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            try _.data.element.?.rename(alloc, new_name);
        }
    }

    pub fn hasClass(class_str: []const u8): bool {
        if (_.data.kind == NodeKind.Element) {
            if (_.data.element != null) {
                const el = &_.data.element.?;
                return el.hasClass(class_str);
            }
        }
        return false;
    }

    pub fn addClass(*_, alloc: std.mem.Allocator, class_str: []const u8): !void {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            try _.data.element.?.addClass(alloc, class_str);
        }
    }

    pub fn removeClass(*_, alloc: std.mem.Allocator, class_str: []const u8): !void {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            try _.data.element.?.removeClass(alloc, class_str);
        }
    }

    pub fn toggleClass(*_, alloc: std.mem.Allocator, cls: []const u8): !void {
        if (_.data.kind == NodeKind.Element && _.data.element != null) {
            try _.data.element.?.toggleClass(alloc, cls);
        }
    }
}

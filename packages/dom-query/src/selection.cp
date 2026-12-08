// jQuery-like Selection collection of matched DOM nodes with chaining, traversal, and mutation.
// Mirrors crates.io/dom_query selection.rs.
const std = @import("std");
import { NodeId } from "./node_data.cp";
import { Tree } from "./tree.cp";
import {
    parentElementOf,
    prevElementSibling,
    nextElementSibling,
    collectAncestors,
    collectChildren,
    collectPrevSiblings,
    collectNextSiblings,
} from "./traversal.cp";
import { Matcher } from "./matcher.cp";
import { NodeRef } from "./node_ref.cp";
import { MdConfig } from "./md_config.cp";

/// A collection of matched DOM `NodeRef`s supporting jQuery-style querying and manipulation.
pub struct Selection {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(NodeRef),

    pub static fn empty(alloc: std.mem.Allocator): Selection {
        return Selection { alloc: alloc, nodes: .empty };
    }

    pub static fn fromNode(alloc: std.mem.Allocator, node: NodeRef): !Selection {
        let s = Selection.empty(alloc);
        errdefer s.deinit();
        try s.nodes.append(alloc, node);
        return s;
    }

    pub static fn fromIds(alloc: std.mem.Allocator, tree: *Tree, ids: []const NodeId): !Selection {
        let s = Selection.empty(alloc);
        errdefer s.deinit();
        for (id of ids) {
            try s.nodes.append(alloc, NodeRef.init(id, tree));
        }
        return s;
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
    }

    pub fn length(): usize { return _.nodes.items.len; }
    pub fn isEmpty(): bool { return _.nodes.items.len == 0; }
    pub fn exists(): bool { return _.nodes.items.len > 0; }

    pub fn get(index: usize): NodeRef? {
        if (index >= _.nodes.items.len) return null;
        return _.nodes.items[index];
    }

    pub fn first(): !Selection {
        if (_.nodes.items.len == 0) return Selection.empty(_.alloc);
        return try Selection.fromNode(_.alloc, _.nodes.items[0]);
    }

    pub fn last(): !Selection {
        if (_.nodes.items.len == 0) return Selection.empty(_.alloc);
        return try Selection.fromNode(_.alloc, _.nodes.items[_.nodes.items.len - 1]);
    }

    pub fn eq(index: usize): !Selection {
        if (index >= _.nodes.items.len) return Selection.empty(_.alloc);
        return try Selection.fromNode(_.alloc, _.nodes.items[index]);
    }

    // --- Attributes & Classes ---

    pub fn attr(name: []const u8): ([]const u8)? {
        if (_.nodes.items.len == 0) return null;
        return _.nodes.items[0].attr(name);
    }

    pub fn attrOr(name: []const u8, default_val: []const u8): []const u8 {
        return _.attr(name) orelse default_val;
    }

    pub fn hasAttr(name: []const u8): bool {
        if (_.nodes.items.len == 0) return false;
        return _.nodes.items[0].hasAttr(name);
    }

    pub fn setAttr(name: []const u8, val: []const u8): !void {
        for (n of _.nodes.items) try n.setAttr(name, val);
    }

    pub fn removeAttr(name: []const u8) {
        for (n of _.nodes.items) * = n.removeAttr(name);
    }

    pub fn removeAttrs(names: []const []const u8) {
        for (n of _.nodes.items) n.removeAttrs(names);
    }

    pub fn retainAttrs(names: []const []const u8) {
        for (n of _.nodes.items) n.retainAttrs(names);
    }

    pub fn removeAllAttrs() {
        for (n of _.nodes.items) n.removeAllAttrs();
    }

    pub fn rename(new_name: []const u8): !void {
        for (n of _.nodes.items) try n.rename(new_name);
    }

    pub fn stripElements(names: []const []const u8): !void {
        for (n of _.nodes.items) try n.stripElements(names);
    }

    pub fn hasClass(class_str: []const u8): bool {
        for (n of _.nodes.items) {
            if (n.hasClass(class_str)) return true;
        }
        return false;
    }

    pub fn addClass(class_str: []const u8): !void {
        for (n of _.nodes.items) try n.addClass(class_str);
    }

    pub fn removeClass(class_str: []const u8): !void {
        for (n of _.nodes.items) try n.removeClass(class_str);
    }

    pub fn toggleClass(cls: []const u8): !void {
        for (n of _.nodes.items) try n.toggleClass(cls);
    }

    // --- Text, HTML & Markdown ---

    pub fn text(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (n of _.nodes.items) {
            const t = try n.text(alloc);
            defer alloc.free(t);
            try out.appendSlice(alloc, t);
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn formattedText(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (i > 0 && out.items.len > 0) try out.append(alloc, '\n');
            const t = try _.nodes.items[i].formattedText(alloc);
            defer alloc.free(t);
            try out.appendSlice(alloc, t);
            i += 1;
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn immediateText(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (n of _.nodes.items) {
            const t = try n.immediateText(alloc);
            defer alloc.free(t);
            try out.appendSlice(alloc, t);
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn html(alloc: std.mem.Allocator): ![]u8 {
        if (_.nodes.items.len == 0) return try alloc.dupe(u8, "");
        return try _.nodes.items[0].html(alloc);
    }

    pub fn innerHtml(alloc: std.mem.Allocator): ![]u8 {
        if (_.nodes.items.len == 0) return try alloc.dupe(u8, "");
        return try _.nodes.items[0].innerHtml(alloc);
    }

    pub fn md(alloc: std.mem.Allocator): ![]u8 {
        if (_.nodes.items.len == 0) return try alloc.dupe(u8, "");
        return try _.nodes.items[0].md(alloc);
    }

    pub fn mdWithConfig(alloc: std.mem.Allocator, cfg: MdConfig): ![]u8 {
        if (_.nodes.items.len == 0) return try alloc.dupe(u8, "");
        return try _.nodes.items[0].mdWithConfig(alloc, cfg);
    }

    // --- DOM Mutation ---

    pub fn setText(new_text: []const u8): !void {
        for (n of _.nodes.items) try n.setText(new_text);
    }

    pub fn setHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.setHtml(frag_html);
    }

    pub fn appendHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.appendHtml(frag_html);
    }

    pub fn prependHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.prependHtml(frag_html);
    }

    pub fn beforeHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.beforeHtml(frag_html);
    }

    pub fn afterHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.afterHtml(frag_html);
    }

    pub fn replaceWithHtml(frag_html: []const u8): !void {
        for (n of _.nodes.items) try n.replaceWithHtml(frag_html);
    }

    pub fn remove() {
        for (n of _.nodes.items) n.removeFromParent();
    }

    pub fn removeChildren() {
        for (n of _.nodes.items) n.removeChildren();
    }

    // --- Querying & Filtering ---

    static fn appendUnique(list: *std.ArrayListUnmanaged(NodeRef), alloc: std.mem.Allocator, node: NodeRef): !void {
        for (existing of list.items) {
            if (existing.id.eql(node.id)) return;
        }
        try list.append(alloc, node);
    }

    pub fn select(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        return try _.selectMatcher(&m);
    }

    pub fn selectMatcher(m: *const Matcher): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let ids = try m.selectDescendants(_.alloc, n.tree, n.id);
            defer ids.deinit(_.alloc);
            for (cid of ids.items) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(cid, n.tree));
            }
        }
        return out;
    }

    pub fn selectSingle(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        for (n of _.nodes.items) {
            if (cid := try m.selectFirstDescendant(_.alloc, n.tree, n.id)) {
                return try Selection.fromNode(_.alloc, NodeRef.init(cid, n.tree));
            }
        }
        return Selection.empty(_.alloc);
    }

    pub fn filter(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        return try _.filterMatcher(&m);
    }

    pub fn filterMatcher(m: *const Matcher): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if (m.matches(_.alloc, n.tree, n.id)) {
                try appendUnique(&out.nodes, _.alloc, n);
            }
        }
        return out;
    }

    pub fn not(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if (!m.matches(_.alloc, n.tree, n.id)) {
                try appendUnique(&out.nodes, _.alloc, n);
            }
        }
        return out;
    }

    pub fn is(sel: []const u8): !bool {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        for (n of _.nodes.items) {
            if (m.matches(_.alloc, n.tree, n.id)) return true;
        }
        return false;
    }

    pub fn has(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if ((try m.selectFirstDescendant(_.alloc, n.tree, n.id)) != null) {
                try appendUnique(&out.nodes, _.alloc, n);
            }
        }
        return out;
    }

    // --- Traversal ---

    pub fn parent(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if (pid := parentElementOf(n.tree, n.id)) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(pid, n.tree));
            }
        }
        return out;
    }

    pub fn parents(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let anc = try collectAncestors(_.alloc, n.tree, n.id, null);
            defer anc.deinit(_.alloc);
            for (pid of anc.items) {
                if (pn := n.tree.get(pid)) {
                    if (pn.isElement()) try appendUnique(&out.nodes, _.alloc, NodeRef.init(pid, n.tree));
                }
            }
        }
        return out;
    }

    pub fn closest(sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let cur: NodeId? = n.id;
            while (cid := cur) {
                if (m.matches(_.alloc, n.tree, cid)) {
                    try appendUnique(&out.nodes, _.alloc, NodeRef.init(cid, n.tree));
                    break;
                }
                cur = parentElementOf(n.tree, cid);
            }
        }
        return out;
    }

    pub fn children(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let kids = try collectChildren(_.alloc, n.tree, n.id, true);
            defer kids.deinit(_.alloc);
            for (cid of kids.items) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(cid, n.tree));
            }
        }
        return out;
    }

    pub fn nextSibling(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if (sid := nextElementSibling(n.tree, n.id)) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(sid, n.tree));
            }
        }
        return out;
    }

    pub fn prevSibling(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            if (sid := prevElementSibling(n.tree, n.id)) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(sid, n.tree));
            }
        }
        return out;
    }

    pub fn nextAll(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let sibs = try collectNextSiblings(_.alloc, n.tree, n.id, true);
            defer sibs.deinit(_.alloc);
            for (sid of sibs.items) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(sid, n.tree));
            }
        }
        return out;
    }

    pub fn prevAll(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            let sibs = try collectPrevSiblings(_.alloc, n.tree, n.id, true);
            defer sibs.deinit(_.alloc);
            for (sid of sibs.items) {
                try appendUnique(&out.nodes, _.alloc, NodeRef.init(sid, n.tree));
            }
        }
        return out;
    }

    pub fn siblings(): !Selection {
        let out = Selection.empty(_.alloc);
        errdefer out.deinit();
        for (n of _.nodes.items) {
            const p = parentElementOf(n.tree, n.id) orelse continue;
            let kids = try collectChildren(_.alloc, n.tree, p, true);
            defer kids.deinit(_.alloc);
            for (cid of kids.items) {
                if (!cid.eql(n.id)) {
                    try appendUnique(&out.nodes, _.alloc, NodeRef.init(cid, n.tree));
                }
            }
        }
        return out;
    }
}

// Ergonomic NodeRef handle wrapping `(NodeId, *Tree)` with traversal, mutation, query, and serialization APIs.
// Mirrors crates.io/dom_query node/node_ref.rs.
const std = @import("std");
import { Attr } from "./entities.cp";
import { NodeId, NodeKind, TreeNode } from "./node_data.cp";
import { Tree } from "./tree.cp";
import {
    parentOf,
    parentElementOf,
    firstElementChild as tvFirstElementChild,
    lastElementChild as tvLastElementChild,
    prevElementSibling as tvPrevElementSibling,
    nextElementSibling as tvNextElementSibling,
    collectAncestors,
    collectChildren,
    collectDescendants,
    isDescendantOf as tvIsDescendantOf,
    nodeDepth,
} from "./traversal.cp";
import {
    serializeOuterHtml,
    serializeInnerHtml,
    extractText,
    extractImmediateText,
    formatText,
} from "./text_formatting.cp";
import { parseHtmlFragment } from "./html_parser.cp";
import { Matcher } from "./matcher.cp";
import { MdConfig } from "./md_config.cp";
import { serializeToMarkdown } from "./md_serializer.cp";

/// Mutable reference handle to a single node within a DOM `Tree`.
pub struct NodeRef {
    id: NodeId,
    tree: *Tree,

    pub static fn init(id: NodeId, tree: *Tree): NodeRef {
        return NodeRef { id: id, tree: tree };
    }

    pub fn node(): (*const TreeNode)? {
        return _.tree.get(_.id);
    }

    pub fn nodeMut(): (*TreeNode)? {
        return _.tree.getMut(_.id);
    }

    pub fn isElement(): bool {
        const n = _.node() orelse return false;
        return n.isElement();
    }

    pub fn isText(): bool {
        const n = _.node() orelse return false;
        return n.isText();
    }

    pub fn isComment(): bool {
        const n = _.node() orelse return false;
        return n.isComment();
    }

    pub fn nodeName(): ([]const u8)? {
        const n = _.node() orelse return null;
        return n.tagName();
    }

    pub fn hasTagName(tag: []const u8): bool {
        const n = _.node() orelse return false;
        return n.hasTagName(tag);
    }

    // --- Navigation ---

    pub fn parent(): NodeRef? {
        const pid = parentOf(_.tree, _.id) orelse return null;
        return NodeRef.init(pid, _.tree);
    }

    pub fn parentElement(): NodeRef? {
        const pid = parentElementOf(_.tree, _.id) orelse return null;
        return NodeRef.init(pid, _.tree);
    }

    pub fn firstChild(): NodeRef? {
        const n = _.node() orelse return null;
        const cid = n.first_child orelse return null;
        return NodeRef.init(cid, _.tree);
    }

    pub fn lastChild(): NodeRef? {
        const n = _.node() orelse return null;
        const cid = n.last_child orelse return null;
        return NodeRef.init(cid, _.tree);
    }

    pub fn firstElementChild(): NodeRef? {
        const cid = tvFirstElementChild(_.tree, _.id) orelse return null;
        return NodeRef.init(cid, _.tree);
    }

    pub fn lastElementChild(): NodeRef? {
        const cid = tvLastElementChild(_.tree, _.id) orelse return null;
        return NodeRef.init(cid, _.tree);
    }

    pub fn prevSibling(): NodeRef? {
        const n = _.node() orelse return null;
        const sid = n.prev_sibling orelse return null;
        return NodeRef.init(sid, _.tree);
    }

    pub fn nextSibling(): NodeRef? {
        const n = _.node() orelse return null;
        const sid = n.next_sibling orelse return null;
        return NodeRef.init(sid, _.tree);
    }

    pub fn prevElementSibling(): NodeRef? {
        const sid = tvPrevElementSibling(_.tree, _.id) orelse return null;
        return NodeRef.init(sid, _.tree);
    }

    pub fn nextElementSibling(): NodeRef? {
        const sid = tvNextElementSibling(_.tree, _.id) orelse return null;
        return NodeRef.init(sid, _.tree);
    }

    pub fn hasChildren(): bool {
        const n = _.node() orelse return false;
        return n.first_child != null;
    }

    pub fn depth(): usize {
        return nodeDepth(_.tree, _.id);
    }

    pub fn isDescendantOf(ancestor_id: NodeId): bool {
        return tvIsDescendantOf(_.tree, _.id, ancestor_id);
    }

    pub fn children(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef) {
        let ids = try collectChildren(alloc, _.tree, _.id, false);
        defer ids.deinit(alloc);
        let out: std.ArrayListUnmanaged(NodeRef) = .empty;
        errdefer out.deinit(alloc);
        for (cid of ids.items) try out.append(alloc, NodeRef.init(cid, _.tree));
        return out;
    }

    pub fn elementChildren(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef) {
        let ids = try collectChildren(alloc, _.tree, _.id, true);
        defer ids.deinit(alloc);
        let out: std.ArrayListUnmanaged(NodeRef) = .empty;
        errdefer out.deinit(alloc);
        for (cid of ids.items) try out.append(alloc, NodeRef.init(cid, _.tree));
        return out;
    }

    pub fn ancestors(alloc: std.mem.Allocator, max_depth: usize?): !std.ArrayListUnmanaged(NodeRef) {
        let ids = try collectAncestors(alloc, _.tree, _.id, max_depth);
        defer ids.deinit(alloc);
        let out: std.ArrayListUnmanaged(NodeRef) = .empty;
        errdefer out.deinit(alloc);
        for (pid of ids.items) try out.append(alloc, NodeRef.init(pid, _.tree));
        return out;
    }

    pub fn descendants(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef) {
        let ids = try collectDescendants(alloc, _.tree, _.id, false);
        defer ids.deinit(alloc);
        let out: std.ArrayListUnmanaged(NodeRef) = .empty;
        errdefer out.deinit(alloc);
        for (cid of ids.items) try out.append(alloc, NodeRef.init(cid, _.tree));
        return out;
    }

    // --- Attributes & Classes ---

    pub fn attr(name: []const u8): ([]const u8)? {
        const n = _.node() orelse return null;
        return n.getAttr(name);
    }

    pub fn attrOr(name: []const u8, default_val: []const u8): []const u8 {
        return _.attr(name) orelse default_val;
    }

    pub fn hasAttr(name: []const u8): bool {
        const n = _.node() orelse return false;
        return n.hasAttr(name);
    }

    pub fn idAttr(): ([]const u8)? {
        return _.attr("id");
    }

    pub fn setAttr(name: []const u8, val: []const u8): !void {
        const n = _.nodeMut() orelse return;
        try n.setAttr(_.tree.alloc, name, val);
    }

    pub fn removeAttr(name: []const u8): bool {
        const n = _.nodeMut() orelse return false;
        return n.removeAttr(_.tree.alloc, name);
    }

    pub fn removeAttrs(names: []const []const u8) {
        const n = _.nodeMut() orelse return;
        n.removeAttrs(_.tree.alloc, names);
    }

    pub fn retainAttrs(names: []const []const u8) {
        const n = _.nodeMut() orelse return;
        n.retainAttrs(_.tree.alloc, names);
    }

    pub fn removeAllAttrs() {
        const n = _.nodeMut() orelse return;
        n.removeAllAttrs(_.tree.alloc);
    }

    pub fn rename(new_name: []const u8): !void {
        const n = _.nodeMut() orelse return;
        try n.rename(_.tree.alloc, new_name);
    }

    pub fn hasClass(class_str: []const u8): bool {
        const n = _.node() orelse return false;
        return n.hasClass(class_str);
    }

    pub fn addClass(class_str: []const u8): !void {
        const n = _.nodeMut() orelse return;
        try n.addClass(_.tree.alloc, class_str);
    }

    pub fn removeClass(class_str: []const u8): !void {
        const n = _.nodeMut() orelse return;
        try n.removeClass(_.tree.alloc, class_str);
    }

    pub fn toggleClass(cls: []const u8): !void {
        const n = _.nodeMut() orelse return;
        try n.toggleClass(_.tree.alloc, cls);
    }

    // --- Serialization & Text ---

    pub fn html(alloc: std.mem.Allocator): ![]u8 {
        return try serializeOuterHtml(alloc, _.tree, _.id);
    }

    pub fn innerHtml(alloc: std.mem.Allocator): ![]u8 {
        return try serializeInnerHtml(alloc, _.tree, _.id);
    }

    pub fn text(alloc: std.mem.Allocator): ![]u8 {
        return try extractText(alloc, _.tree, _.id);
    }

    pub fn immediateText(alloc: std.mem.Allocator): ![]u8 {
        return try extractImmediateText(alloc, _.tree, _.id);
    }

    pub fn formattedText(alloc: std.mem.Allocator): ![]u8 {
        return try formatText(alloc, _.tree, _.id);
    }

    pub fn md(alloc: std.mem.Allocator): ![]u8 {
        return try serializeToMarkdown(alloc, _.tree, _.id, MdConfig.defaultConfig());
    }

    pub fn mdWithConfig(alloc: std.mem.Allocator, cfg: MdConfig): ![]u8 {
        return try serializeToMarkdown(alloc, _.tree, _.id, cfg);
    }

    // --- DOM Mutation ---

    pub fn removeFromParent() {
        _.tree.removeFromParent(_.id);
    }

    pub fn removeChildren() {
        _.tree.removeChildren(_.id);
    }

    pub fn stripElements(names: []const []const u8): !void {
        try _.tree.stripElements(_.id, names);
    }

    pub fn setText(new_text: []const u8): !void {
        _.tree.removeChildren(_.id);
        if (new_text.len > 0) {
            const tid = try _.tree.createText(new_text);
            _.tree.appendChild(_.id, tid);
        }
    }

    pub fn setHtml(frag_html: []const u8): !void {
        _.tree.removeChildren(_.id);
        try _.appendHtml(frag_html);
    }

    pub fn appendHtml(frag_html: []const u8): !void {
        let frag = try parseHtmlFragment(_.tree.alloc, frag_html);
        defer frag.deinit();
        const root = frag.get(frag.rootId()) orelse return;
        let cur = root.first_child;
        while (cid := cur) {
            const cloned = try _.tree.cloneSubtreeFrom(&frag, cid);
            _.tree.appendChild(_.id, cloned);
            const cn = frag.get(cid) orelse break;
            cur = cn.next_sibling;
        }
    }

    pub fn prependHtml(frag_html: []const u8): !void {
        let frag = try parseHtmlFragment(_.tree.alloc, frag_html);
        defer frag.deinit();
        const root = frag.get(frag.rootId()) orelse return;
        // Prepend in reverse order so fragment order is preserved
        let cur = root.last_child;
        while (cid := cur) {
            const cloned = try _.tree.cloneSubtreeFrom(&frag, cid);
            _.tree.prependChild(_.id, cloned);
            const cn = frag.get(cid) orelse break;
            cur = cn.prev_sibling;
        }
    }

    pub fn beforeHtml(frag_html: []const u8): !void {
        let frag = try parseHtmlFragment(_.tree.alloc, frag_html);
        defer frag.deinit();
        const root = frag.get(frag.rootId()) orelse return;
        let cur = root.first_child;
        while (cid := cur) {
            const cloned = try _.tree.cloneSubtreeFrom(&frag, cid);
            _.tree.insertBefore(_.id, cloned);
            const cn = frag.get(cid) orelse break;
            cur = cn.next_sibling;
        }
    }

    pub fn afterHtml(frag_html: []const u8): !void {
        let frag = try parseHtmlFragment(_.tree.alloc, frag_html);
        defer frag.deinit();
        const root = frag.get(frag.rootId()) orelse return;
        let cur = root.last_child;
        while (cid := cur) {
            const cloned = try _.tree.cloneSubtreeFrom(&frag, cid);
            _.tree.insertAfter(_.id, cloned);
            const cn = frag.get(cid) orelse break;
            cur = cn.prev_sibling;
        }
    }

    pub fn replaceWithHtml(frag_html: []const u8): !void {
        try _.beforeHtml(frag_html);
        _.tree.removeFromParent(_.id);
    }

    // --- Selector Queries ---

    pub fn is(alloc: std.mem.Allocator, sel: []const u8): !bool {
        let m = try Matcher.init(alloc, sel);
        defer m.deinit(alloc);
        return m.matches(alloc, _.tree, _.id);
    }

    pub fn isMatcher(alloc: std.mem.Allocator, m: *const Matcher): bool {
        return m.matches(alloc, _.tree, _.id);
    }

    pub fn selectIds(alloc: std.mem.Allocator, sel: []const u8): !std.ArrayListUnmanaged(NodeId) {
        let m = try Matcher.init(alloc, sel);
        defer m.deinit(alloc);
        return try m.selectDescendants(alloc, _.tree, _.id);
    }

    pub fn selectSingle(alloc: std.mem.Allocator, sel: []const u8): !NodeRef? {
        let m = try Matcher.init(alloc, sel);
        defer m.deinit(alloc);
        const found = (try m.selectFirstDescendant(alloc, _.tree, _.id)) orelse return null;
        return NodeRef.init(found, _.tree);
    }
}

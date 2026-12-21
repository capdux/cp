// scraper/src/node.cp
// DOM node variants, element attribute storage, and arena-backed DOM tree (`ego_tree` equivalent)
// matching crates.io/scraper@0.29.0 (src/node.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { eqIgnoreCase, isSpace } from "cap:ascii";

/// Case-sensitivity mode for attribute / class / tag matching (`selectors::attr::CaseSensitivity`).
pub enum CaseSensitivity: u8 {
    CaseSensitive = 0,
    AsciiCaseInsensitive = 1,
}

/// Compares two strings under the requested `CaseSensitivity`.
pub fn eqWithCase(a: []const u8, b: []const u8, cs: CaseSensitivity): bool {
    return switch (cs) {
        CaseSensitivity.CaseSensitive => std.mem.eql(u8, a, b),
        CaseSensitivity.AsciiCaseInsensitive => eqIgnoreCase(a, b),
    };
}

/// Discriminant for every DOM node variant (`scraper::node::Node`).
pub enum NodeKind: u8 {
    Document = 0,
    Fragment = 1,
    Doctype = 2,
    Comment = 3,
    Text = 4,
    Element = 5,
    ProcessingInstruction = 6,
}

/// HTML DOCTYPE declaration node.
pub struct Doctype {
    pub name: []u8,
    pub public_id: []u8,
    pub system_id: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.public_id.len > 0) unsafe { allocator.free(_.public_id); }
        if (_.system_id.len > 0) unsafe { allocator.free(_.system_id); }
    }
}

/// Single key-value HTML attribute.
pub struct Attr {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.value); }
    }
}

/// HTML element node data (`scraper::node::Element`).
pub struct ElementData {
    pub tag_name: []u8,
    pub attrs: std.ArrayList(Attr),
    pub id_cache: ([]const u8)?,

    pub static fn init(allocator: std.mem.Allocator, tag_name: []const u8): !ElementData {
        const dup = try unsafe { allocator.dupe(u8, tag_name) };
        return ElementData {
            tag_name: dup,
            attrs: .empty,
            id_cache: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.tag_name); }
        for (a of _.attrs.items) {
            let mut_a = a;
            mut_a.deinit(allocator);
        }
        _.attrs.deinit(allocator);
    }

    /// Returns the lowercased local tag name.
    pub fn name(): []const u8 {
        return _.tag_name;
    }

    /// Returns the value of the `id` attribute if present.
    pub fn id(): ([]const u8)? {
        return _.id_cache;
    }

    /// Sets or appends an attribute (first occurrence wins per HTML5 spec if `preserve_first` is true).
    pub fn setAttr(*_, allocator: std.mem.Allocator, attr_name: []const u8, attr_val: []const u8, preserve_first: bool): !void {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].name, attr_name)) {
                if (preserve_first) return;
                unsafe { allocator.free(_.attrs.items[i].value); }
                _.attrs.items[i].value = try unsafe { allocator.dupe(u8, attr_val) };
                if (std.mem.eql(u8, attr_name, "id")) {
                    _.id_cache = _.attrs.items[i].value;
                }
                return;
            }
            i += 1;
        }
        const n_dup = try unsafe { allocator.dupe(u8, attr_name) };
        errdefer { unsafe { allocator.free(n_dup); } }
        const v_dup = try unsafe { allocator.dupe(u8, attr_val) };
        errdefer { unsafe { allocator.free(v_dup); } }
        try _.attrs.append(allocator, Attr { name: n_dup, value: v_dup });
        if (std.mem.eql(u8, attr_name, "id")) {
            _.id_cache = _.attrs.items[_.attrs.items.len - 1].value;
        }
    }

    /// Returns the value of attribute `attr_name`, or `null` if absent.
    pub fn attr(attr_name: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (std.mem.eql(u8, a.name, attr_name)) {
                return a.value;
            }
        }
        return null;
    }

    /// Checks whether the element has the whitespace-separated CSS class `class_name`.
    pub fn hasClass(class_name: []const u8, cs: CaseSensitivity): bool {
        if (class_name.len == 0) return false;
        const cls_attr = _.attr("class") ?? return false;
        let i: usize = 0;
        while (i < cls_attr.len) {
            while (i < cls_attr.len and isSpace(cls_attr[i])) i += 1;
            const start = i;
            while (i < cls_attr.len and !isSpace(cls_attr[i])) i += 1;
            if (i > start) {
                if (eqWithCase(cls_attr[start..i], class_name, cs)) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Checks whether the element has the given `id` under `cs`.
    pub fn hasId(target_id: []const u8, cs: CaseSensitivity): bool {
        const my_id = _.id_cache ?? return false;
        return eqWithCase(my_id, target_id, cs);
    }

    /// Collects all class tokens into an allocated slice of slices (borrowed from `class` attribute).
    pub fn classesAlloc(allocator: std.mem.Allocator): ![][]const u8 {
        let list: std.ArrayList([]const u8) = .empty;
        errdefer list.deinit(allocator);
        const cls_attr = _.attr("class") ?? return list.toOwnedSlice(allocator);
        let i: usize = 0;
        while (i < cls_attr.len) {
            while (i < cls_attr.len and isSpace(cls_attr[i])) i += 1;
            const start = i;
            while (i < cls_attr.len and !isSpace(cls_attr[i])) i += 1;
            if (i > start) {
                try list.append(allocator, cls_attr[start..i]);
            }
        }
        return list.toOwnedSlice(allocator);
    }
}

/// Processing instruction node (`<?target data?>`).
pub struct ProcessingInstruction {
    pub target: []u8,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.target.len > 0) unsafe { allocator.free(_.target); }
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
    }
}

/// Unified DOM node value (`scraper::node::Node`).
pub struct Node {
    pub kind: NodeKind,
    pub text_data: []u8,
    pub doctype: Doctype,
    pub element: ElementData,
    pub pi: ProcessingInstruction,

    pub static fn makeDocument(): Node {
        return Node {
            kind: NodeKind.Document,
            text_data: &.{},
            doctype: Doctype { name: &.{}, public_id: &.{}, system_id: &.{} },
            element: ElementData { tag_name: &.{}, attrs: .empty, id_cache: null },
            pi: ProcessingInstruction { target: &.{}, data: &.{} },
        };
    }

    pub static fn makeFragment(): Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.Fragment;
        return n;
    }

    pub static fn makeText(allocator: std.mem.Allocator, txt: []const u8): !Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.Text;
        n.text_data = try unsafe { allocator.dupe(u8, txt) };
        return n;
    }

    pub static fn makeComment(allocator: std.mem.Allocator, txt: []const u8): !Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.Comment;
        n.text_data = try unsafe { allocator.dupe(u8, txt) };
        return n;
    }

    pub static fn makeDoctype(allocator: std.mem.Allocator, name: []const u8, pub_id: []const u8, sys_id: []const u8): !Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.Doctype;
        n.doctype = Doctype {
            name: if (name.len > 0) try unsafe { allocator.dupe(u8, name) } else &.{} ,
            public_id: if (pub_id.len > 0) try unsafe { allocator.dupe(u8, pub_id) } else &.{} ,
            system_id: if (sys_id.len > 0) try unsafe { allocator.dupe(u8, sys_id) } else &.{} ,
        };
        return n;
    }

    pub static fn makeElement(elem: ElementData): Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.Element;
        n.element = elem;
        return n;
    }

    pub static fn makePI(allocator: std.mem.Allocator, target: []const u8, data: []const u8): !Node {
        let n = Node.makeDocument();
        n.kind = NodeKind.ProcessingInstruction;
        n.pi = ProcessingInstruction {
            target: if (target.len > 0) try unsafe { allocator.dupe(u8, target) } else &.{} ,
            data: if (data.len > 0) try unsafe { allocator.dupe(u8, data) } else &.{} ,
        };
        return n;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.kind) {
            NodeKind.Text, NodeKind.Comment => {
                if (_.text_data.len > 0) unsafe { allocator.free(_.text_data); }
            },
            NodeKind.Doctype => _.doctype.deinit(allocator),
            NodeKind.Element => _.element.deinit(allocator),
            NodeKind.ProcessingInstruction => _.pi.deinit(allocator),
            else => {},
        }
    }

    pub fn isDocument(): bool { return _.kind == NodeKind.Document; }
    pub fn isFragment(): bool { return _.kind == NodeKind.Fragment; }
    pub fn isDoctype(): bool { return _.kind == NodeKind.Doctype; }
    pub fn isComment(): bool { return _.kind == NodeKind.Comment; }
    pub fn isText(): bool { return _.kind == NodeKind.Text; }
    pub fn isElement(): bool { return _.kind == NodeKind.Element; }
    pub fn isProcessingInstruction(): bool { return _.kind == NodeKind.ProcessingInstruction; }

    pub fn asText(): ([]const u8)? {
        return if (_.kind == NodeKind.Text) _.text_data else null;
    }

    pub fn asComment(): ([]const u8)? {
        return if (_.kind == NodeKind.Comment) _.text_data else null;
    }

    pub fn asElement(*_): (*const ElementData)? {
        return if (_.kind == NodeKind.Element) &_.element else null;
    }
}

/// Sentinel index representing "no node" in `DomTree`.
pub const NONE_ID: usize = std.math.maxInt(usize);

/// Arena slot holding one `Node` and intrusive sibling/parent/child indices.
pub struct TreeNode {
    pub id: usize,
    pub parent: usize,
    pub prev_sibling: usize,
    pub next_sibling: usize,
    pub first_child: usize,
    pub last_child: usize,
    pub value: Node,
}

/// Arena-backed DOM tree (`ego_tree::Tree<Node>` equivalent).
pub struct DomTree {
    pub allocator: std.mem.Allocator,
    pub nodes: std.ArrayList(TreeNode),

    pub static fn init(allocator: std.mem.Allocator, root_val: Node): !DomTree {
        let nodes = ManagedVec<TreeNode>.init(allocator);
        try nodes.push(TreeNode {
            id: 0,
            parent: NONE_ID,
            prev_sibling: NONE_ID,
            next_sibling: NONE_ID,
            first_child: NONE_ID,
            last_child: NONE_ID,
            value: root_val,
        });
        return DomTree { allocator: allocator, nodes: nodes };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].value.deinit(_.allocator);
            i += 1;
        }
        _.nodes.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.nodes.items.len;
    }

    pub fn rootId(): usize {
        return 0;
    }

    /// Allocates a new detached node in the arena and returns its ID.
    pub fn createNode(*_, val: Node): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(_.allocator, TreeNode {
            id: id,
            parent: NONE_ID,
            prev_sibling: NONE_ID,
            next_sibling: NONE_ID,
            first_child: NONE_ID,
            last_child: NONE_ID,
            value: val,
        });
        return id;
    }

    /// Appends `child_id` as the last child of `parent_id`.
    pub fn appendChild(*_, parent_id: usize, child_id: usize) {
        _.detach(child_id);
        const prev_last = _.nodes.items[parent_id].last_child;
        _.nodes.items[child_id].parent = parent_id;
        _.nodes.items[child_id].prev_sibling = prev_last;
        _.nodes.items[child_id].next_sibling = NONE_ID;
        if (prev_last != NONE_ID) {
            _.nodes.items[prev_last].next_sibling = child_id;
        } else {
            _.nodes.items[parent_id].first_child = child_id;
        }
        _.nodes.items[parent_id].last_child = child_id;
    }

    /// Creates a new node with `val` and appends it as the last child of `parent_id`.
    pub fn appendNewChild(*_, parent_id: usize, val: Node): !usize {
        const cid = try _.createNode(val);
        _.appendChild(parent_id, cid);
        return cid;
    }

    /// Detaches `node_id` from its current parent and sibling chain.
    pub fn detach(*_, node_id: usize) {
        const p = _.nodes.items[node_id].parent;
        if (p == NONE_ID) return;
        const prev = _.nodes.items[node_id].prev_sibling;
        const next = _.nodes.items[node_id].next_sibling;
        if (prev != NONE_ID) {
            _.nodes.items[prev].next_sibling = next;
        } else {
            _.nodes.items[p].first_child = next;
        }
        if (next != NONE_ID) {
            _.nodes.items[next].prev_sibling = prev;
        } else {
            _.nodes.items[p].last_child = prev;
        }
        _.nodes.items[node_id].parent = NONE_ID;
        _.nodes.items[node_id].prev_sibling = NONE_ID;
        _.nodes.items[node_id].next_sibling = NONE_ID;
    }

    /// Appends `text` to `parent_id`, coalescing with a trailing text node if present.
    pub fn appendText(*_, parent_id: usize, text: []const u8): !void {
        if (text.len == 0) return;
        const last = _.nodes.items[parent_id].last_child;
        if (last != NONE_ID and _.nodes.items[last].value.kind == NodeKind.Text) {
            const old = _.nodes.items[last].value.text_data;
            const merged = try unsafe { _.allocator.alloc(u8, old.len + text.len) };
            @memcpy(merged[0..old.len], old);
            @memcpy(merged[old.len..], text);
            unsafe { _.allocator.free(old); }
            _.nodes.items[last].value.text_data = merged;
            return;
        }
        const tnode = try Node.makeText(_.allocator, text);
        * = try _.appendNewChild(parent_id, tnode);
    }

    /// Returns the previous element sibling of `node_id`, or `NONE_ID`.
    pub fn prevElementSibling(node_id: usize): usize {
        let cur = _.nodes.items[node_id].prev_sibling;
        while (cur != NONE_ID) {
            if (_.nodes.items[cur].value.kind == NodeKind.Element) return cur;
            cur = _.nodes.items[cur].prev_sibling;
        }
        return NONE_ID;
    }

    /// Returns the next element sibling of `node_id`, or `NONE_ID`.
    pub fn nextElementSibling(node_id: usize): usize {
        let cur = _.nodes.items[node_id].next_sibling;
        while (cur != NONE_ID) {
            if (_.nodes.items[cur].value.kind == NodeKind.Element) return cur;
            cur = _.nodes.items[cur].next_sibling;
        }
        return NONE_ID;
    }

    /// Returns the parent element of `node_id`, or `NONE_ID`.
    pub fn parentElement(node_id: usize): usize {
        const p = _.nodes.items[node_id].parent;
        if (p == NONE_ID) return NONE_ID;
        if (_.nodes.items[p].value.kind == NodeKind.Element) return p;
        return NONE_ID;
    }
}

export {
    CaseSensitivity,
    eqWithCase,
    NodeKind,
    Doctype,
    Attr,
    ElementData,
    ProcessingInstruction,
    Node,
    NONE_ID,
    TreeNode,
    DomTree,
};

// XAST (XML Abstract Syntax Tree) data model, arena document, visitor traversal & CSS selector engine
// Ported from svgo@4.1.0 lib/xast.js & lib/svgo/css-select-adapter.js

const std = @import("std");
import { isSpace, eqIgnoreCase, toLowerByte } from "cap:ascii";

pub const NO_NODE: usize = std.math.maxInt(usize);

pub enum XastNodeKind {
    Root,
    Element,
    Text,
    Comment,
    Cdata,
    Doctype,
    Instruction,
}

pub struct XastAttr {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct XastNode {
    pub id: usize,
    pub kind: XastNodeKind,
    pub parent: usize = NO_NODE,
    pub name: []const u8 = "",
    pub value: []const u8 = "",
    pub attrs: std.ArrayListUnmanaged(XastAttr) = .empty,
    pub children: std.ArrayListUnmanaged(usize) = .empty,

    pub fn isElement(): bool {
        return _.kind == .Element;
    }

    pub fn isRoot(): bool {
        return _.kind == .Root;
    }

    pub fn isText(): bool {
        return _.kind == .Text;
    }

    pub fn isComment(): bool {
        return _.kind == .Comment;
    }

    pub fn isCdata(): bool {
        return _.kind == .Cdata;
    }

    pub fn isDoctype(): bool {
        return _.kind == .Doctype;
    }

    pub fn isInstruction(): bool {
        return _.kind == .Instruction;
    }

    pub fn getAttr(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attrs.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.attrs.items[i].name, name)) {
                return _.attrs.items[i].value;
            }
        }
        return null;
    }

    pub fn hasAttr(name: []const u8): bool {
        return _.getAttr(name) != null;
    }

    pub fn attrIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.attrs.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.attrs.items[i].name, name)) {
                return i;
            }
        }
        return null;
    }
}

pub struct XastDoc {
    pub arena: std.heap.ArenaAllocator,
    pub nodes: std.ArrayListUnmanaged(XastNode) = .empty,
    pub root_id: usize = 0,

    pub static fn init(backing_alloc: std.mem.Allocator): XastDoc! {
        let doc = XastDoc{
            arena: std.heap.ArenaAllocator.init(backing_alloc),
            nodes: .empty,
            root_id: 0,
        };
        errdefer doc.arena.deinit();
        const alloc = doc.arena.allocator();
        try doc.nodes.append(alloc, XastNode{
            id: 0,
            kind: .Root,
            parent: NO_NODE,
            name: "",
            value: "",
            attrs: .empty,
            children: .empty,
        });
        doc.root_id = 0;
        return doc;
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn dupeStr(*_, s: []const u8): []const u8! {
        if (s.len == 0) return "";
        return try _.arena.allocator().dupe(u8, s);
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn getNode(id: usize): *const XastNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn getNodeMut(*_, id: usize): *XastNode {
        return &_.nodes.items[id];
    }

    pub fn isValidNode(id: usize): bool {
        return id != NO_NODE && id < _.nodes.items.len;
    }

    pub fn createElement(*_, name: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const name_copy = try _.dupeStr(name);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Element,
            parent: NO_NODE,
            name: name_copy,
            value: "",
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn createText(*_, value: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const val_copy = try _.dupeStr(value);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Text,
            parent: NO_NODE,
            name: "",
            value: val_copy,
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn createComment(*_, value: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const val_copy = try _.dupeStr(value);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Comment,
            parent: NO_NODE,
            name: "",
            value: val_copy,
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn createCdata(*_, value: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const val_copy = try _.dupeStr(value);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Cdata,
            parent: NO_NODE,
            name: "",
            value: val_copy,
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn createDoctype(*_, name: []const u8, doctype: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const name_copy = try _.dupeStr(name);
        const doc_copy = try _.dupeStr(doctype);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Doctype,
            parent: NO_NODE,
            name: name_copy,
            value: doc_copy,
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn createInstruction(*_, name: []const u8, value: []const u8): usize! {
        const alloc = _.arena.allocator();
        const id = _.nodes.items.len;
        const name_copy = try _.dupeStr(name);
        const val_copy = try _.dupeStr(value);
        try _.nodes.append(alloc, XastNode{
            id: id,
            kind: .Instruction,
            parent: NO_NODE,
            name: name_copy,
            value: val_copy,
            attrs: .empty,
            children: .empty,
        });
        return id;
    }

    pub fn appendChild(*_, parent_id: usize, child_id: usize): void! {
        const alloc = _.arena.allocator();
        _.nodes.items[child_id].parent = parent_id;
        try _.nodes.items[parent_id].children.append(alloc, child_id);
    }

    pub fn insertChildAt(*_, parent_id: usize, index: usize, child_id: usize): void! {
        const alloc = _.arena.allocator();
        _.nodes.items[child_id].parent = parent_id;
        const clamped = if (index > _.nodes.items[parent_id].children.items.len)
            _.nodes.items[parent_id].children.items.len
        else
            index;
        try _.nodes.items[parent_id].children.insert(alloc, clamped, child_id);
    }

    pub fn setAttr(*_, node_id: usize, name: []const u8, value: []const u8): void! {
        const alloc = _.arena.allocator();
        const node = &_.nodes.items[node_id];
        const val_copy = try _.dupeStr(value);
        let i: usize = 0;
        while (i < node.attrs.items.len) : (i += 1) {
            if (std.mem.eql(u8, node.attrs.items[i].name, name)) {
                node.attrs.items[i].value = val_copy;
                return;
            }
        }
        const name_copy = try _.dupeStr(name);
        try node.attrs.append(alloc, XastAttr{
            name: name_copy,
            value: val_copy,
        });
    }

    pub fn removeAttr(*_, node_id: usize, name: []const u8): bool {
        const node = &_.nodes.items[node_id];
        let i: usize = 0;
        while (i < node.attrs.items.len) : (i += 1) {
            if (std.mem.eql(u8, node.attrs.items[i].name, name)) {
                * = node.attrs.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn getAttr(node_id: usize, name: []const u8): ([]const u8)? {
        return _.nodes.items[node_id].getAttr(name);
    }

    pub fn hasAttr(node_id: usize, name: []const u8): bool {
        return _.nodes.items[node_id].hasAttr(name);
    }

    pub fn setNodeName(*_, node_id: usize, new_name: []const u8): void! {
        _.nodes.items[node_id].name = try _.dupeStr(new_name);
    }

    pub fn setNodeValue(*_, node_id: usize, new_value: []const u8): void! {
        _.nodes.items[node_id].value = try _.dupeStr(new_value);
    }

    pub fn detachChild(*_, child_id: usize, parent_id: usize): bool {
        if (!_.isValidNode(parent_id)) return false;
        const parent = &_.nodes.items[parent_id];
        let i: usize = 0;
        while (i < parent.children.items.len) : (i += 1) {
            if (parent.children.items[i] == child_id) {
                * = parent.children.orderedRemove(i);
                if (_.isValidNode(child_id)) {
                    _.nodes.items[child_id].parent = NO_NODE;
                }
                return true;
            }
        }
        return false;
    }

    pub fn removeNode(*_, node_id: usize): bool {
        if (!_.isValidNode(node_id)) return false;
        const parent_id = _.nodes.items[node_id].parent;
        if (parent_id == NO_NODE) return false;
        return _.detachChild(node_id, parent_id);
    }

    pub fn replaceNodeWithChildren(*_, node_id: usize): void! {
        if (!_.isValidNode(node_id)) return;
        const parent_id = _.nodes.items[node_id].parent;
        if (!_.isValidNode(parent_id)) return;
        const alloc = _.arena.allocator();

        // Find index of node_id in parent.children
        let idx: usize = NO_NODE;
        let i: usize = 0;
        while (i < _.nodes.items[parent_id].children.items.len) : (i += 1) {
            if (_.nodes.items[parent_id].children.items[i] == node_id) {
                idx = i;
                break;
            }
        }
        if (idx == NO_NODE) return;

        // Snapshot children of node_id
        const child_count = _.nodes.items[node_id].children.items.len;
        let kids = try unsafe { alloc.alloc(usize, child_count) };
        let k: usize = 0;
        while (k < child_count) : (k += 1) {
            kids[k] = _.nodes.items[node_id].children.items[k];
        }

        // Remove node_id from parent
        * = _.nodes.items[parent_id].children.orderedRemove(idx);
        _.nodes.items[node_id].parent = NO_NODE;
        _.nodes.items[node_id].children.clearRetainingCapacity();

        // Insert kids at idx
        k = 0;
        while (k < kids.len) : (k += 1) {
            _.nodes.items[kids[k]].parent = parent_id;
            try _.nodes.items[parent_id].children.insert(alloc, idx + k, kids[k]);
        }
    }

    pub fn cloneSubtree(*_, src_id: usize): usize! {
        const alloc = _.arena.allocator();
        const src_kind = _.nodes.items[src_id].kind;
        const src_name = _.nodes.items[src_id].name;
        const src_val = _.nodes.items[src_id].value;
        const attr_len = _.nodes.items[src_id].attrs.items.len;
        const child_len = _.nodes.items[src_id].children.items.len;

        const new_id = _.nodes.items.len;
        try _.nodes.append(alloc, XastNode{
            id: new_id,
            kind: src_kind,
            parent: NO_NODE,
            name: try _.dupeStr(src_name),
            value: try _.dupeStr(src_val),
            attrs: .empty,
            children: .empty,
        });

        let ai: usize = 0;
        while (ai < attr_len) : (ai += 1) {
            const a = _.nodes.items[src_id].attrs.items[ai];
            try _.setAttr(new_id, a.name, a.value);
        }

        let ci: usize = 0;
        while (ci < child_len) : (ci += 1) {
            const cid = _.nodes.items[src_id].children.items[ci];
            const cloned_cid = try _.cloneSubtree(cid);
            try _.appendChild(new_id, cloned_cid);
        }

        return new_id;
    }

    pub fn findFirstElement(name: []const u8): usize? {
        return _.findFirstElementIn(_.root_id, name);
    }

    pub fn findFirstElementIn(start_id: usize, name: []const u8): usize? {
        if (!_.isValidNode(start_id)) return null;
        const node = &_.nodes.items[start_id];
        if (node.kind == .Element && std.mem.eql(u8, node.name, name)) {
            return start_id;
        }
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            if (found := _.findFirstElementIn(node.children.items[i], name)) {
                return found;
            }
        }
        return null;
    }

    pub fn isDescendantOf(node_id: usize, ancestor_name: []const u8): bool {
        let cur = _.nodes.items[node_id].parent;
        while (cur != NO_NODE && cur < _.nodes.items.len) {
            const n = &_.nodes.items[cur];
            if (n.kind == .Element && std.mem.eql(u8, n.name, ancestor_name)) {
                return true;
            }
            cur = n.parent;
        }
        return false;
    }

    pub fn getTextContent(alloc: std.mem.Allocator, node_id: usize): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.collectTextRec(alloc, node_id, &out);
        return out.toOwnedSlice(alloc);
    }

    fn collectTextRec(alloc: std.mem.Allocator, node_id: usize, out: *std.ArrayListUnmanaged(u8)): void! {
        if (!_.isValidNode(node_id)) return;
        const node = &_.nodes.items[node_id];
        if (node.kind == .Text || node.kind == .Cdata) {
            try out.appendSlice(alloc, node.value);
            return;
        }
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            try _.collectTextRec(alloc, node.children.items[i], out);
        }
    }

    pub fn collectElements(alloc: std.mem.Allocator, start_id: usize): []usize! {
        let list: std.ArrayListUnmanaged(usize) = .empty;
        errdefer list.deinit(alloc);
        try _.collectElemsRec(alloc, start_id, &list);
        return list.toOwnedSlice(alloc);
    }

    fn collectElemsRec(alloc: std.mem.Allocator, node_id: usize, list: *std.ArrayListUnmanaged(usize)): void! {
        if (!_.isValidNode(node_id)) return;
        const node = &_.nodes.items[node_id];
        if (node.kind == .Element) {
            try list.append(alloc, node_id);
        }
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            try _.collectElemsRec(alloc, node.children.items[i], list);
        }
    }

    pub fn collectAllNodes(alloc: std.mem.Allocator, start_id: usize): []usize! {
        let list: std.ArrayListUnmanaged(usize) = .empty;
        errdefer list.deinit(alloc);
        try _.collectAllRec(alloc, start_id, &list);
        return list.toOwnedSlice(alloc);
    }

    fn collectAllRec(alloc: std.mem.Allocator, node_id: usize, list: *std.ArrayListUnmanaged(usize)): void! {
        if (!_.isValidNode(node_id)) return;
        try list.append(alloc, node_id);
        const node = &_.nodes.items[node_id];
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            try _.collectAllRec(alloc, node.children.items[i], list);
        }
    }

    pub fn collectElementsPostOrder(alloc: std.mem.Allocator, start_id: usize): []usize! {
        let list: std.ArrayListUnmanaged(usize) = .empty;
        errdefer list.deinit(alloc);
        try _.collectElemsPostRec(alloc, start_id, &list);
        return list.toOwnedSlice(alloc);
    }

    fn collectElemsPostRec(alloc: std.mem.Allocator, node_id: usize, list: *std.ArrayListUnmanaged(usize)): void! {
        if (!_.isValidNode(node_id)) return;
        const node = &_.nodes.items[node_id];
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            try _.collectElemsPostRec(alloc, node.children.items[i], list);
        }
        if (node.kind == .Element) {
            try list.append(alloc, node_id);
        }
    }

    pub fn hasElementNamed(name: []const u8): bool {
        return _.findFirstElement(name) != null;
    }

    pub fn isAttached(node_id: usize): bool {
        if (!_.isValidNode(node_id)) return false;
        if (node_id == _.root_id) return true;
        let cur = node_id;
        let guard: usize = 0;
        while (cur != _.root_id && guard < _.nodes.items.len + 1) : (guard += 1) {
            const p = _.nodes.items[cur].parent;
            if (p == NO_NODE || p >= _.nodes.items.len) return false;
            cur = p;
        }
        return cur == _.root_id;
    }

    pub fn getChildElementCount(node_id: usize): usize {
        if (!_.isValidNode(node_id)) return 0;
        const node = &_.nodes.items[node_id];
        let count: usize = 0;
        let i: usize = 0;
        while (i < node.children.items.len) : (i += 1) {
            const cid = node.children.items[i];
            if (_.nodes.items[cid].kind == .Element) count += 1;
        }
        return count;
    }

    pub fn getPrevElementSibling(node_id: usize): usize? {
        const p = _.nodes.items[node_id].parent;
        if (!_.isValidNode(p)) return null;
        const kids = _.nodes.items[p].children.items;
        let idx: usize = NO_NODE;
        let i: usize = 0;
        while (i < kids.len) : (i += 1) {
            if (kids[i] == node_id) {
                idx = i;
                break;
            }
        }
        if (idx == NO_NODE || idx == 0) return null;
        let j = idx;
        while (j > 0) {
            j -= 1;
            if (_.nodes.items[kids[j]].kind == .Element) return kids[j];
        }
        return null;
    }

    pub fn getNextElementSibling(node_id: usize): usize? {
        const p = _.nodes.items[node_id].parent;
        if (!_.isValidNode(p)) return null;
        const kids = _.nodes.items[p].children.items;
        let idx: usize = NO_NODE;
        let i: usize = 0;
        while (i < kids.len) : (i += 1) {
            if (kids[i] == node_id) {
                idx = i;
                break;
            }
        }
        if (idx == NO_NODE) return null;
        let j = idx + 1;
        while (j < kids.len) : (j += 1) {
            if (_.nodes.items[kids[j]].kind == .Element) return kids[j];
        }
        return null;
    }
}

pub fn detachNodeFromParent(doc: *XastDoc, node_id: usize, parent_id: usize): bool {
    return doc.detachChild(node_id, parent_id);
}

// ============================================================================
// Visitor Traversal
// ============================================================================

pub enum VisitAction {
    Continue,
    SkipChildren,
    Stop,
}

pub fn visit(
    doc: *XastDoc,
    node_id: usize,
    ctx: *anyopaque,
    enter_fn: (*const fn (*XastDoc, usize, *anyopaque) VisitAction)?,
    exit_fn: (*const fn (*XastDoc, usize, *anyopaque) void)?,
) {
    * = visitRec(doc, node_id, ctx, enter_fn, exit_fn);
}

fn visitRec(
    doc: *XastDoc,
    node_id: usize,
    ctx: *anyopaque,
    enter_fn: (*const fn (*XastDoc, usize, *anyopaque) VisitAction)?,
    exit_fn: (*const fn (*XastDoc, usize, *anyopaque) void)?,
): bool {
    if (!doc.isValidNode(node_id)) return true;

    if (ef := enter_fn) {
        const action = ef(doc, node_id, ctx);
        if (action == .Stop) return false;
        if (action == .SkipChildren) {
            if (xf := exit_fn) {
                xf(doc, node_id, ctx);
            }
            return true;
        }
    }

    // Snapshot children so mutations during visit don't corrupt iteration
    const count = doc.nodes.items[node_id].children.items.len;
    if (count > 0) {
        const alloc = doc.arena.allocator();
        let snap = unsafe { alloc.alloc(usize, count) } catch return true;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            snap[i] = doc.nodes.items[node_id].children.items[i];
        }
        i = 0;
        while (i < snap.len) : (i += 1) {
            if (!visitRec(doc, snap[i], ctx, enter_fn, exit_fn)) {
                return false;
            }
        }
    }

    if (xf := exit_fn) {
        xf(doc, node_id, ctx);
    }
    return true;
}

// ============================================================================
// CSS Selector Engine (matches, querySelector, querySelectorAll)
// ============================================================================

enum Combinator {
    None,
    Descendant, // ' '
    Child,      // '>'
    Adjacent,   // '+'
    Sibling,    // '~'
}

struct SelectorSegment {
    compound: []const u8,
    combinator_before: Combinator,
}

fn trimAsciiSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn hasClassToken(class_attr: []const u8, target: []const u8): bool {
    if (target.len == 0) return false;
    let i: usize = 0;
    while (i < class_attr.len) {
        while (i < class_attr.len && isSpace(class_attr[i])) : (i += 1) {}
        const start = i;
        while (i < class_attr.len && !isSpace(class_attr[i])) : (i += 1) {}
        if (i > start && std.mem.eql(u8, class_attr[start..i], target)) {
            return true;
        }
    }
    return false;
}

fn attrValueEq(a: []const u8, b: []const u8, ignore_case: bool): bool {
    if (ignore_case) return eqIgnoreCase(a, b);
    return std.mem.eql(u8, a, b);
}

fn attrValueStartsWith(hay: []const u8, needle: []const u8, ignore_case: bool): bool {
    if (needle.len == 0) return false;
    if (hay.len < needle.len) return false;
    return attrValueEq(hay[0..needle.len], needle, ignore_case);
}

fn attrValueEndsWith(hay: []const u8, needle: []const u8, ignore_case: bool): bool {
    if (needle.len == 0) return false;
    if (hay.len < needle.len) return false;
    return attrValueEq(hay[hay.len - needle.len ..], needle, ignore_case);
}

fn attrValueContains(hay: []const u8, needle: []const u8, ignore_case: bool): bool {
    if (needle.len == 0) return false;
    if (hay.len < needle.len) return false;
    if (!ignore_case) return std.mem.indexOf(u8, hay, needle) != null;
    let i: usize = 0;
    while (i + needle.len <= hay.len) : (i += 1) {
        if (eqIgnoreCase(hay[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn matchAttrSelector(node: *const XastNode, expr: []const u8): bool {
    const trimmed = trimAsciiSpaces(expr);
    if (trimmed.len == 0) return false;

    // Parse attribute name
    let i: usize = 0;
    while (i < trimmed.len && !isSpace(trimmed[i]) &&
        trimmed[i] != '=' && trimmed[i] != '~' && trimmed[i] != '|' &&
        trimmed[i] != '^' && trimmed[i] != '$' && trimmed[i] != '*') : (i += 1) {}
    const attr_name = trimmed[0..i];
    if (attr_name.len == 0) return false;

    const val_opt = node.getAttr(attr_name);
    const attr_val = val_opt orelse return false;

    while (i < trimmed.len && isSpace(trimmed[i])) : (i += 1) {}
    if (i >= trimmed.len) {
        // Presence check [attr]
        return true;
    }

    // Parse operator
    let op: u8 = '=';
    if (trimmed[i] == '=') {
        op = '=';
        i += 1;
    } else if (i + 1 < trimmed.len && trimmed[i + 1] == '=') {
        op = trimmed[i];
        i += 2;
    } else {
        return false;
    }

    while (i < trimmed.len && isSpace(trimmed[i])) : (i += 1) {}
    if (i >= trimmed.len) return false;

    // Parse value (quoted or unquoted)
    let expected: []const u8 = "";
    if (trimmed[i] == '"' || trimmed[i] == '\'') {
        const quote = trimmed[i];
        i += 1;
        const vstart = i;
        while (i < trimmed.len && trimmed[i] != quote) : (i += 1) {}
        expected = trimmed[vstart..i];
        if (i < trimmed.len) i += 1;
    } else {
        const vstart = i;
        while (i < trimmed.len && !isSpace(trimmed[i])) : (i += 1) {}
        expected = trimmed[vstart..i];
    }

    while (i < trimmed.len && isSpace(trimmed[i])) : (i += 1) {}
    let ignore_case = false;
    if (i < trimmed.len && (trimmed[i] == 'i' || trimmed[i] == 'I')) {
        ignore_case = true;
    }

    if (op == '=') return attrValueEq(attr_val, expected, ignore_case);
    if (op == '^') return attrValueStartsWith(attr_val, expected, ignore_case);
    if (op == '$') return attrValueEndsWith(attr_val, expected, ignore_case);
    if (op == '*') return attrValueContains(attr_val, expected, ignore_case);
    if (op == '~') {
        if (expected.len == 0) return false;
        let k: usize = 0;
        while (k < attr_val.len) {
            while (k < attr_val.len && isSpace(attr_val[k])) : (k += 1) {}
            const s = k;
            while (k < attr_val.len && !isSpace(attr_val[k])) : (k += 1) {}
            if (k > s && attrValueEq(attr_val[s..k], expected, ignore_case)) return true;
        }
        return false;
    }
    if (op == '|') {
        if (attrValueEq(attr_val, expected, ignore_case)) return true;
        if (attr_val.len > expected.len && attr_val[expected.len] == '-' &&
            attrValueEq(attr_val[0..expected.len], expected, ignore_case))
        {
            return true;
        }
        return false;
    }
    return false;
}

fn matchPseudoClass(doc: *const XastDoc, node_id: usize, pseudo: []const u8): bool {
    const node = &doc.nodes.items[node_id];
    if (std.mem.eql(u8, pseudo, "empty")) {
        return node.children.items.len == 0;
    }
    if (std.mem.eql(u8, pseudo, "root")) {
        return node.parent == doc.root_id;
    }
    if (std.mem.eql(u8, pseudo, "first-child")) {
        return doc.getPrevElementSibling(node_id) == null;
    }
    if (std.mem.eql(u8, pseudo, "last-child")) {
        return doc.getNextElementSibling(node_id) == null;
    }
    if (std.mem.eql(u8, pseudo, "only-child")) {
        return doc.getPrevElementSibling(node_id) == null &&
            doc.getNextElementSibling(node_id) == null;
    }
    if (std.mem.startsWith(u8, pseudo, "not(") && pseudo.len > 5 && pseudo[pseudo.len - 1] == ')') {
        const inner = pseudo[4 .. pseudo.len - 1];
        return !matches(doc, node_id, inner);
    }
    if (std.mem.startsWith(u8, pseudo, "is(") && pseudo.len > 4 && pseudo[pseudo.len - 1] == ')') {
        const inner = pseudo[3 .. pseudo.len - 1];
        return matches(doc, node_id, inner);
    }
    if (std.mem.startsWith(u8, pseudo, "where(") && pseudo.len > 7 && pseudo[pseudo.len - 1] == ')') {
        const inner = pseudo[6 .. pseudo.len - 1];
        return matches(doc, node_id, inner);
    }
    return false;
}

fn isIdentStop(b: u8): bool {
    return b == '.' || b == '#' || b == '[' || b == ':' || isSpace(b);
}

fn matchCompoundSelector(doc: *const XastDoc, node_id: usize, compound: []const u8): bool {
    const node = &doc.nodes.items[node_id];
    if (node.kind != .Element) return false;
    if (compound.len == 0) return false;

    let i: usize = 0;
    // Optional tag name or '*'
    if (compound[i] == '*') {
        i += 1;
    } else if (!isIdentStop(compound[i])) {
        const start = i;
        while (i < compound.len && !isIdentStop(compound[i])) : (i += 1) {}
        const tag = compound[start..i];
        if (!std.mem.eql(u8, node.name, tag)) return false;
    }

    while (i < compound.len) {
        const ch = compound[i];
        if (ch == '#') {
            i += 1;
            const start = i;
            while (i < compound.len && !isIdentStop(compound[i])) : (i += 1) {}
            const want_id = compound[start..i];
            const got_id = node.getAttr("id") orelse return false;
            if (!std.mem.eql(u8, got_id, want_id)) return false;
        } else if (ch == '.') {
            i += 1;
            const start = i;
            while (i < compound.len && !isIdentStop(compound[i])) : (i += 1) {}
            const want_cls = compound[start..i];
            const got_cls = node.getAttr("class") orelse return false;
            if (!hasClassToken(got_cls, want_cls)) return false;
        } else if (ch == '[') {
            i += 1;
            const start = i;
            let in_q: u8 = 0;
            while (i < compound.len) : (i += 1) {
                const c = compound[i];
                if (in_q != 0) {
                    if (c == in_q) in_q = 0;
                } else {
                    if (c == '"' || c == '\'') {
                        in_q = c;
                    } else if (c == ']') {
                        break;
                    }
                }
            }
            const expr = compound[start..i];
            if (i < compound.len && compound[i] == ']') i += 1;
            if (!matchAttrSelector(node, expr)) return false;
        } else if (ch == ':') {
            i += 1;
            if (i < compound.len && compound[i] == ':') {
                // Pseudo-element cannot match an XastElement
                return false;
            }
            const start = i;
            let paren_depth: usize = 0;
            while (i < compound.len) : (i += 1) {
                const c = compound[i];
                if (c == '(') {
                    paren_depth += 1;
                } else if (c == ')') {
                    if (paren_depth > 0) paren_depth -= 1;
                } else if (paren_depth == 0 && isIdentStop(c)) {
                    break;
                }
            }
            const pseudo = compound[start..i];
            if (!matchPseudoClass(doc, node_id, pseudo)) return false;
        } else {
            return false;
        }
    }
    return true;
}

fn parseComplexSelector(sel: []const u8, out_buf: *[32]SelectorSegment): usize {
    const trimmed = trimAsciiSpaces(sel);
    if (trimmed.len == 0) return 0;

    let count: usize = 0;
    let i: usize = 0;
    let pending_comb: Combinator = .None;

    while (i < trimmed.len && count < 32) {
        const start = i;
        let bracket_depth: usize = 0;
        let paren_depth: usize = 0;
        let in_q: u8 = 0;

        while (i < trimmed.len) : (i += 1) {
            const c = trimmed[i];
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '[') {
                bracket_depth += 1;
            } else if (c == ']') {
                if (bracket_depth > 0) bracket_depth -= 1;
            } else if (c == '(') {
                paren_depth += 1;
            } else if (c == ')') {
                if (paren_depth > 0) paren_depth -= 1;
            } else if (bracket_depth == 0 && paren_depth == 0) {
                if (isSpace(c) || c == '>' || c == '+' || c == '~') {
                    break;
                }
            }
        }

        if (i > start) {
            out_buf[count] = SelectorSegment{
                compound: trimmed[start..i],
                combinator_before: pending_comb,
            };
            count += 1;
        }

        // Parse combinator between compounds
        let comb: Combinator = .None;
        while (i < trimmed.len) : (i += 1) {
            const c = trimmed[i];
            if (isSpace(c)) {
                if (comb == .None) comb = .Descendant;
            } else if (c == '>') {
                comb = .Child;
            } else if (c == '+') {
                comb = .Adjacent;
            } else if (c == '~') {
                comb = .Sibling;
            } else {
                break;
            }
        }
        pending_comb = comb;
    }

    return count;
}

fn matchSegmentsFrom(doc: *const XastDoc, node_id: usize, segs: []const SelectorSegment, idx: usize): bool {
    if (!matchCompoundSelector(doc, node_id, segs[idx].compound)) return false;
    if (idx == 0) return true;

    const comb = segs[idx].combinator_before;
    if (comb == .Child) {
        const p = doc.nodes.items[node_id].parent;
        if (!doc.isValidNode(p) || doc.nodes.items[p].kind != .Element) return false;
        return matchSegmentsFrom(doc, p, segs, idx - 1);
    }
    if (comb == .Descendant) {
        let p = doc.nodes.items[node_id].parent;
        while (p != NO_NODE && p < doc.nodes.items.len) {
            if (doc.nodes.items[p].kind == .Element) {
                if (matchSegmentsFrom(doc, p, segs, idx - 1)) return true;
            }
            p = doc.nodes.items[p].parent;
        }
        return false;
    }
    if (comb == .Adjacent) {
        if (prev := doc.getPrevElementSibling(node_id)) {
            return matchSegmentsFrom(doc, prev, segs, idx - 1);
        }
        return false;
    }
    if (comb == .Sibling) {
        let prev_opt = doc.getPrevElementSibling(node_id);
        while (prev := prev_opt) {
            if (matchSegmentsFrom(doc, prev, segs, idx - 1)) return true;
            prev_opt = doc.getPrevElementSibling(prev);
        }
        return false;
    }
    return false;
}

fn matchSingleComplexSelector(doc: *const XastDoc, node_id: usize, sel: []const u8): bool {
    let segs: [32]SelectorSegment = undefined;
    const count = parseComplexSelector(sel, &segs);
    if (count == 0) return false;
    return matchSegmentsFrom(doc, node_id, segs[0..count], count - 1);
}

/// Returns true if `node_id` matches the CSS selector (supporting comma-separated selector lists).
pub fn matches(doc: *const XastDoc, node_id: usize, selector: []const u8): bool {
    if (selector.len == 0) return false;
    if (!doc.isValidNode(node_id)) return false;
    if (doc.nodes.items[node_id].kind != .Element) return false;

    let i: usize = 0;
    let start: usize = 0;
    let bracket_depth: usize = 0;
    let paren_depth: usize = 0;
    let in_q: u8 = 0;

    while (i <= selector.len) : (i += 1) {
        const at_end = (i == selector.len);
        const c: u8 = if (at_end) ',' else selector[i];
        if (!at_end) {
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
                continue;
            }
            if (c == '[') {
                bracket_depth += 1;
                continue;
            }
            if (c == ']' && bracket_depth > 0) {
                bracket_depth -= 1;
                continue;
            }
            if (c == '(') {
                paren_depth += 1;
                continue;
            }
            if (c == ')' && paren_depth > 0) {
                paren_depth -= 1;
                continue;
            }
        }
        if (at_end || (c == ',' && bracket_depth == 0 && paren_depth == 0)) {
            const part = trimAsciiSpaces(selector[start..i]);
            if (part.len > 0 && matchSingleComplexSelector(doc, node_id, part)) {
                return true;
            }
            start = i + 1;
        }
    }
    return false;
}

/// Returns the first descendant element under `root_id` matching `selector`, or null.
pub fn querySelector(doc: *const XastDoc, root_id: usize, selector: []const u8): usize? {
    if (!doc.isValidNode(root_id)) return null;
    return querySelectorRec(doc, root_id, selector);
}

fn querySelectorRec(doc: *const XastDoc, node_id: usize, selector: []const u8): usize? {
    const node = &doc.nodes.items[node_id];
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        const cid = node.children.items[i];
        if (doc.nodes.items[cid].kind == .Element) {
            if (matches(doc, cid, selector)) return cid;
        }
        if (found := querySelectorRec(doc, cid, selector)) {
            return found;
        }
    }
    return null;
}

/// Returns all descendant elements under `root_id` matching `selector`.
pub fn querySelectorAll(alloc: std.mem.Allocator, doc: *const XastDoc, root_id: usize, selector: []const u8): []usize! {
    let out: std.ArrayListUnmanaged(usize) = .empty;
    errdefer out.deinit(alloc);
    if (doc.isValidNode(root_id)) {
        try querySelectorAllRec(alloc, doc, root_id, selector, &out);
    }
    return out.toOwnedSlice(alloc);
}

fn querySelectorAllRec(
    alloc: std.mem.Allocator,
    doc: *const XastDoc,
    node_id: usize,
    selector: []const u8,
    out: *std.ArrayListUnmanaged(usize),
): void! {
    const node = &doc.nodes.items[node_id];
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        const cid = node.children.items[i];
        if (doc.nodes.items[cid].kind == .Element) {
            if (matches(doc, cid, selector)) {
                try out.append(alloc, cid);
            }
        }
        try querySelectorAllRec(alloc, doc, cid, selector, out);
    }
}

// Structural XML diffing, path querying, tree normalization, pretty/minify utilities,
// and lightweight rule validation for xmlbuilder2@4.1.0.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { XmlBuilderError, BuilderOptions, WriterOptions, trimSpaces } from "./constants.cp";
import { XmlDom, NodeId, NodeKind } from "./dom.cp";
import { XMLReader } from "./xml_reader.cp";
import { XMLWriter } from "./xml_writer.cp";

pub const DiffKind = enum(u8) {
    AddedElement = 0,
    RemovedElement = 1,
    RenamedElement = 2,
    AddedAttr = 3,
    RemovedAttr = 4,
    ModifiedAttr = 5,
    ModifiedText = 6,
};

pub struct XmlDiffEntry {
    kind: DiffKind,
    path: []u8,
    before: []u8,
    after: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        if (_.before.len > 0) unsafe { alloc.free(_.before); }
        if (_.after.len > 0) unsafe { alloc.free(_.after); }
    }
}

pub struct XmlDiffResult {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(XmlDiffEntry) = std.ArrayList(XmlDiffEntry).empty,

    pub static fn init(alloc: std.mem.Allocator): XmlDiffResult {
        return XmlDiffResult{ .alloc = alloc };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn isEqual(): bool {
        return _.entries.items.len == 0;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

fn pushDiff(
    alloc: std.mem.Allocator,
    res: *XmlDiffResult,
    kind: DiffKind,
    path: []const u8,
    before: []const u8,
    after: []const u8,
): void ! XmlBuilderError {
    const p = unsafe { alloc.dupe(u8, path) } catch return XmlBuilderError.OutOfMemory;
    const b: []u8 = unsafe { alloc.dupe(u8, before) } catch { unsafe { alloc.free(p); } return XmlBuilderError.OutOfMemory; };
    const a: []u8 = unsafe { alloc.dupe(u8, after) } catch { unsafe { alloc.free(p); } unsafe { alloc.free(b); } return XmlBuilderError.OutOfMemory; };
    res.entries.append(alloc, XmlDiffEntry{ .kind = kind, .path = p, .before = b, .after = a }) catch {
        unsafe { alloc.free(p); }
        unsafe { alloc.free(b); }
        unsafe { alloc.free(a); }
        return XmlBuilderError.OutOfMemory;
    };
}

/// Structurally compares two `XmlDom` documents and returns all element, attribute, and text diffs.
pub fn diffDocuments(alloc: std.mem.Allocator, dom_a: *const XmlDom, dom_b: *const XmlDom): XmlDiffResult ! XmlBuilderError {
    let res = XmlDiffResult.init(alloc);
    errdefer res.deinit();

    const root_a = dom_a.documentElement();
    const root_b = dom_b.documentElement();
    if (root_a == null and root_b == null) return res;
    if (root_a == null and root_b != null) {
        const nb = dom_b.getNode(root_b.?);
        try pushDiff(alloc, &res, DiffKind.AddedElement, "/", "", nb.name);
        return res;
    }
    if (root_a != null and root_b == null) {
        const na = dom_a.getNode(root_a.?);
        try pushDiff(alloc, &res, DiffKind.RemovedElement, "/", na.name, "");
        return res;
    }
    try diffNodesRec(alloc, dom_a, root_a.?, dom_b, root_b.?, "", &res);
    return res;
}

fn diffNodesRec(
    alloc: std.mem.Allocator,
    dom_a: *const XmlDom,
    id_a: NodeId,
    dom_b: *const XmlDom,
    id_b: NodeId,
    parent_path: []const u8,
    res: *XmlDiffResult,
): void ! XmlBuilderError {
    const na = dom_a.getNode(id_a);
    const nb = dom_b.getNode(id_b);

    const cur_path = std.fmt.allocPrint(alloc, "{s}/{s}", .{ parent_path, na.name }) catch return XmlBuilderError.OutOfMemory;
    defer { unsafe { alloc.free(cur_path); } }

    if (!std.mem.eql(u8, na.name, nb.name)) {
        try pushDiff(alloc, res, DiffKind.RenamedElement, cur_path, na.name, nb.name);
    }

    // Compare attributes
    let i: usize = 0;
    while (i < na.attrs.items.len) {
        const attr_a = na.attrs.items[i];
        const attr_path = std.fmt.allocPrint(alloc, "{s}/@{s}", .{ cur_path, attr_a.name }) catch return XmlBuilderError.OutOfMemory;
        defer { unsafe { alloc.free(attr_path); } }
        if (val_b := nb.getAttr(attr_a.name)) {
            if (!std.mem.eql(u8, attr_a.value, val_b)) {
                try pushDiff(alloc, res, DiffKind.ModifiedAttr, attr_path, attr_a.value, val_b);
            }
        } else {
            try pushDiff(alloc, res, DiffKind.RemovedAttr, attr_path, attr_a.value, "");
        }
        i += 1;
    }
    i = 0;
    while (i < nb.attrs.items.len) {
        const attr_b = nb.attrs.items[i];
        if (na.getAttr(attr_b.name) == null) {
            const attr_path = std.fmt.allocPrint(alloc, "{s}/@{s}", .{ cur_path, attr_b.name }) catch return XmlBuilderError.OutOfMemory;
            defer { unsafe { alloc.free(attr_path); } }
            try pushDiff(alloc, res, DiffKind.AddedAttr, attr_path, "", attr_b.value);
        }
        i += 1;
    }

    // Compare direct text content
    const text_a = try collectDirectText(alloc, dom_a, id_a);
    defer { unsafe { alloc.free(text_a); } }
    const text_b = try collectDirectText(alloc, dom_b, id_b);
    defer { unsafe { alloc.free(text_b); } }
    if (!std.mem.eql(u8, trimSpaces(text_a), trimSpaces(text_b))) {
        try pushDiff(alloc, res, DiffKind.ModifiedText, cur_path, text_a, text_b);
    }

    // Compare child elements positionally
    let elems_a = ManagedVec<NodeId>.init(alloc);
    let elems_b = ManagedVec<NodeId>.init(alloc);

    let c: usize = 0;
    while (c < na.children.items.len) {
        if (dom_a.getNode(na.children.items[c]).kind == NodeKind.Element) {
            elems_a.push(na.children.items[c]) catch return XmlBuilderError.OutOfMemory;
        }
        c += 1;
    }
    c = 0;
    while (c < nb.children.items.len) {
        if (dom_b.getNode(nb.children.items[c]).kind == NodeKind.Element) {
            elems_b.push(nb.children.items[c]) catch return XmlBuilderError.OutOfMemory;
        }
        c += 1;
    }

    const common = @min(elems_a.items.len, elems_b.items.len);
    let k: usize = 0;
    while (k < common) {
        try diffNodesRec(alloc, dom_a, elems_a.items[k], dom_b, elems_b.items[k], cur_path, res);
        k += 1;
    }
    while (k < elems_a.items.len) {
        const rem = dom_a.getNode(elems_a.items[k]);
        try pushDiff(alloc, res, DiffKind.RemovedElement, cur_path, rem.name, "");
        k += 1;
    }
    while (k < elems_b.items.len) {
        const add = dom_b.getNode(elems_b.items[k]);
        try pushDiff(alloc, res, DiffKind.AddedElement, cur_path, "", add.name);
        k += 1;
    }
}

fn collectDirectText(alloc: std.mem.Allocator, dom: *const XmlDom, elem_id: NodeId): ([]u8) ! XmlBuilderError {
    const n = dom.getNode(elem_id);
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < n.children.items.len) {
        const child = dom.getNode(n.children.items[i]);
        if (child.kind == NodeKind.Text or child.kind == NodeKind.CData) {
            out.appendSlice(child.data) catch return XmlBuilderError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice() catch return XmlBuilderError.OutOfMemory;
}

/// Collects all descendant text & CDATA content under `node_id`.
pub fn collectTextContent(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId): ([]u8) ! XmlBuilderError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try collectTextRec(alloc, dom, node_id, &out);
    return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

fn collectTextRec(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId, out: *std.ArrayList(u8)): void ! XmlBuilderError {
    const n = dom.getNode(node_id);
    if (n.kind == NodeKind.Text or n.kind == NodeKind.CData) {
        out.appendSlice(alloc, n.data) catch return XmlBuilderError.OutOfMemory;
        return;
    }
    let i: usize = 0;
    while (i < n.children.items.len) {
        try collectTextRec(alloc, dom, n.children.items[i], out);
        i += 1;
    }
}

/// Finds all descendant elements matching a slash-separated path like `"root/items/item"`.
pub fn selectByPath(alloc: std.mem.Allocator, dom: *const XmlDom, path: []const u8): ([]NodeId) ! XmlBuilderError {
    let segments = ManagedVec<[]const u8>.init(alloc);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == '/') {
            if (i > start) segments.push(path[start..i]) catch return XmlBuilderError.OutOfMemory;
            start = i + 1;
        }
        i += 1;
    }

    let current = std.ArrayList(NodeId).empty;
    errdefer current.deinit(alloc);
    current.append(alloc, dom.root_id) catch return XmlBuilderError.OutOfMemory;

    let s: usize = 0;
    while (s < segments.items.len) {
        const seg = segments.items[s];
        let next = ManagedVec<NodeId>.init(alloc);

        let ci: usize = 0;
        while (ci < current.items.len) {
            const parent = dom.getNode(current.items[ci]);
            let ch: usize = 0;
            while (ch < parent.children.items.len) {
                const cid = parent.children.items[ch];
                const child = dom.getNode(cid);
                if (child.kind == NodeKind.Element and (std.mem.eql(u8, seg, "*") or std.mem.eql(u8, child.name, seg))) {
                    next.push(cid) catch return XmlBuilderError.OutOfMemory;
                }
                ch += 1;
            }
            ci += 1;
        }
        current.deinit(alloc);
        current = next;
        s += 1;
    }

    return current.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

/// Finds all descendant elements having attribute `attr_name` equal to `attr_value`.
pub fn selectByAttr(
    alloc: std.mem.Allocator,
    dom: *const XmlDom,
    root_id: NodeId,
    attr_name: []const u8,
    attr_value: []const u8,
): ([]NodeId) ! XmlBuilderError {
    let out = std.ArrayList(NodeId).empty;
    errdefer out.deinit(alloc);
    try selectByAttrRec(alloc, dom, root_id, attr_name, attr_value, &out);
    return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

fn selectByAttrRec(
    alloc: std.mem.Allocator,
    dom: *const XmlDom,
    node_id: NodeId,
    attr_name: []const u8,
    attr_value: []const u8,
    out: *std.ArrayList(NodeId),
): void ! XmlBuilderError {
    const n = dom.getNode(node_id);
    if (n.kind == NodeKind.Element) {
        if (v := n.getAttr(attr_name)) {
            if (std.mem.eql(u8, v, attr_value)) {
                out.append(alloc, node_id) catch return XmlBuilderError.OutOfMemory;
            }
        }
    }
    let i: usize = 0;
    while (i < n.children.items.len) {
        try selectByAttrRec(alloc, dom, n.children.items[i], attr_name, attr_value, out);
        i += 1;
    }
}

/// Removes all comments, PIs, or whitespace-only text nodes from `dom` in place.
pub fn pruneDom(dom: *XmlDom, strip_comments: bool, strip_pis: bool, strip_empty_text: bool) {
    pruneRec(dom, dom.root_id, strip_comments, strip_pis, strip_empty_text);
}

fn pruneRec(dom: *XmlDom, node_id: NodeId, strip_comments: bool, strip_pis: bool, strip_empty_text: bool) {
    let i: usize = 0;
    while (i < dom.nodes.items[node_id].children.items.len) {
        const cid = dom.nodes.items[node_id].children.items[i];
        const kind = dom.nodes.items[cid].kind;
        let remove_it = false;
        if (strip_comments and kind == NodeKind.Comment) remove_it = true;
        if (strip_pis and kind == NodeKind.ProcessingInstruction) remove_it = true;
        if (strip_empty_text and kind == NodeKind.Text and trimSpaces(dom.nodes.items[cid].data).len == 0) remove_it = true;

        if (remove_it) {
            * = dom.removeChild(node_id, cid);
        } else {
            pruneRec(dom, cid, strip_comments, strip_pis, strip_empty_text);
            i += 1;
        }
    }
}

/// Pretty-formats an arbitrary XML 1.0 string with configurable indentation.
pub fn prettyFormatXml(alloc: std.mem.Allocator, raw_xml: []const u8, indent: []const u8, headless: bool): ([]u8) ! XmlBuilderError {
    let dom = try XmlDom.init(alloc, false, BuilderOptions{});
    defer dom.deinit();
    try XMLReader.parseInto(&dom, dom.root_id, raw_xml);
    pruneDom(&dom, false, false, true);
    return XMLWriter.serialize(alloc, &dom, WriterOptions{
        .headless = headless,
        .pretty_print = true,
        .indent = indent,
    });
}

/// Minifies an XML 1.0 string by stripping insignificant whitespace and comments.
pub fn minifyXml(alloc: std.mem.Allocator, raw_xml: []const u8, strip_comments: bool): ([]u8) ! XmlBuilderError {
    let dom = try XmlDom.init(alloc, false, BuilderOptions{});
    defer dom.deinit();
    try XMLReader.parseInto(&dom, dom.root_id, raw_xml);
    pruneDom(&dom, strip_comments, false, true);
    return XMLWriter.serialize(alloc, &dom, WriterOptions{
        .headless = !dom.decl.present,
        .pretty_print = false,
    });
}

pub struct ElementRule {
    tag: []const u8,
    required_attrs: []const []const u8 = &.{},
    allowed_children: []const []const u8 = &.{},
}

/// Validates every element in `dom` against a declarative slice of `ElementRule` constraints.
pub fn validateAgainstRules(dom: *const XmlDom, rules: []const ElementRule): bool {
    return validateRulesRec(dom, dom.root_id, rules);
}

fn validateRulesRec(dom: *const XmlDom, node_id: NodeId, rules: []const ElementRule): bool {
    const n = dom.getNode(node_id);
    if (n.kind == NodeKind.Element) {
        let r: usize = 0;
        while (r < rules.len) {
            if (std.mem.eql(u8, rules[r].tag, n.name)) {
                let ra: usize = 0;
                while (ra < rules[r].required_attrs.len) {
                    if (n.getAttr(rules[r].required_attrs[ra]) == null) return false;
                    ra += 1;
                }
                if (rules[r].allowed_children.len > 0) {
                    let c: usize = 0;
                    while (c < n.children.items.len) {
                        const child = dom.getNode(n.children.items[c]);
                        if (child.kind == NodeKind.Element) {
                            let ok = false;
                            let ac: usize = 0;
                            while (ac < rules[r].allowed_children.len) {
                                if (std.mem.eql(u8, rules[r].allowed_children[ac], child.name)) {
                                    ok = true;
                                    break;
                                }
                                ac += 1;
                            }
                            if (!ok) return false;
                        }
                        c += 1;
                    }
                }
            }
            r += 1;
        }
    }
    let i: usize = 0;
    while (i < n.children.items.len) {
        if (!validateRulesRec(dom, n.children.items[i], rules)) return false;
        i += 1;
    }
    return true;
}

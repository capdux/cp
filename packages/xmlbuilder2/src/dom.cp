// Arena-backed XML DOM tree with namespace support, node manipulation, and cloning for xmlbuilder2@4.1.0.

const std = @import("std");
import { XmlBuilderError, XmlDeclInfo, DocTypeInfo, BuilderOptions } from "./constants.cp";

pub const NodeId = usize;
pub const NULL_NODE: NodeId = std.math.maxInt(usize);

pub const NodeKind = enum(u8) {
    Document = 0,
    DocumentFragment = 1,
    DocumentType = 2,
    Element = 3,
    Text = 4,
    CData = 5,
    Comment = 6,
    ProcessingInstruction = 7,
};

pub struct DomAttr {
    name: []u8,
    value: []u8,
    namespace_uri: []u8 = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        if (_.namespace_uri.len > 0) unsafe { alloc.free(_.namespace_uri); }
    }
}

pub struct DomNode {
    id: NodeId = 0,
    kind: NodeKind = NodeKind.Element,
    name: []u8 = &.{},
    local_name: []u8 = &.{},
    prefix: []u8 = &.{},
    namespace_uri: []u8 = &.{},
    data: []u8 = &.{},
    doctype: DocTypeInfo = DocTypeInfo{},
    parent: NodeId = NULL_NODE,
    children: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,
    attrs: std.ArrayList(DomAttr) = std.ArrayList(DomAttr).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.local_name.len > 0) unsafe { alloc.free(_.local_name); }
        if (_.prefix.len > 0) unsafe { alloc.free(_.prefix); }
        if (_.namespace_uri.len > 0) unsafe { alloc.free(_.namespace_uri); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        _.doctype.deinit(alloc);
        _.children.deinit(alloc);
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            _.attrs.items[i].deinit(alloc);
            i += 1;
        }
        _.attrs.deinit(alloc);
    }

    pub fn getAttr(attr_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].name, attr_name)) {
                return _.attrs.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn hasTextOnlyChildren(dom: *const XmlDom): bool {
        if (_.children.items.len == 0) return false;
        let i: usize = 0;
        while (i < _.children.items.len) {
            const k = dom.getNode(_.children.items[i]).kind;
            if (k != NodeKind.Text and k != NodeKind.CData) return false;
            i += 1;
        }
        return true;
    }
}

fn dupeStr(alloc: std.mem.Allocator, s: []const u8): ([]u8) ! XmlBuilderError {
    if (s.len == 0) return &.{};
    return unsafe { alloc.dupe(u8, s) } catch return XmlBuilderError.OutOfMemory;
}

fn splitQName(qname: []const u8): struct { prefix: []const u8, local: []const u8 } {
    if (colon := std.mem.indexOfScalar(u8, qname, ':')) {
        return .{ .prefix = qname[0..colon], .local = qname[colon + 1 ..] };
    }
    return .{ .prefix = "", .local = qname };
}

/// Arena-owned XML Document or DocumentFragment tree backing `XMLBuilder`.
pub struct XmlDom {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(DomNode) = std.ArrayList(DomNode).empty,
    root_id: NodeId = 0,
    is_fragment: bool = false,
    decl: XmlDeclInfo = XmlDeclInfo{},
    options: BuilderOptions = BuilderOptions{},

    pub static fn init(alloc: std.mem.Allocator, is_fragment: bool, opts: BuilderOptions): XmlDom ! XmlBuilderError {
        let dom = XmlDom{
            .alloc = alloc,
            .is_fragment = is_fragment,
            .options = opts,
        };
        errdefer dom.deinit();
        const root_kind = if (is_fragment) NodeKind.DocumentFragment else NodeKind.Document;
        const root_name = try dupeStr(alloc, if (is_fragment) "#document-fragment" else "#document");
        dom.nodes.append(alloc, DomNode{
            .id = 0,
            .kind = root_kind,
            .name = root_name,
        }) catch {
            if (root_name.len > 0) unsafe { alloc.free(root_name); }
            return XmlBuilderError.OutOfMemory;
        };
        dom.root_id = 0;
        return dom;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        _.nodes.deinit(_.alloc);
        _.decl.deinit(_.alloc);
    }

    pub fn getNode(id: NodeId): *const DomNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn setDeclaration(*_, version: []const u8, encoding: ([]const u8)?, standalone: bool?): void ! XmlBuilderError {
        _.decl.deinit(_.alloc);
        _.decl = XmlDeclInfo{
            .present = true,
            .version = try dupeStr(_.alloc, version),
            .encoding = if (enc := encoding) try dupeStr(_.alloc, enc) else &.{},
            .standalone = standalone,
        };
    }

    pub fn documentElement(): NodeId? {
        const root = _.getNode(_.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            const cid = root.children.items[i];
            if (_.getNode(cid).kind == NodeKind.Element) return cid;
            i += 1;
        }
        return null;
    }

    pub fn createElement(*_, parent_id: NodeId, qname: []const u8, ns_uri: ([]const u8)?): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const parts = splitQName(qname);
        const eff_ns = ns_uri orelse _.options.default_namespace.ele orelse "";
        const n_dup = try dupeStr(_.alloc, qname);
        const l_dup = try dupeStr(_.alloc, parts.local);
        const p_dup = try dupeStr(_.alloc, parts.prefix);
        const u_dup = try dupeStr(_.alloc, eff_ns);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.Element,
            .name = n_dup,
            .local_name = l_dup,
            .prefix = p_dup,
            .namespace_uri = u_dup,
            .parent = parent_id,
        }) catch return XmlBuilderError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XmlBuilderError.OutOfMemory;
        }
        // Auto-emit xmlns declaration if explicit namespace URI was provided and not yet in scope
        if (eff_ns.len > 0) {
            if (parts.prefix.len == 0) {
                const in_scope = _.lookupNamespaceURI(parent_id, "");
                if (in_scope == null or !std.mem.eql(u8, in_scope.?, eff_ns)) {
                    try _.setAttribute(id, "xmlns", eff_ns, "");
                }
            } else {
                const in_scope = _.lookupNamespaceURI(parent_id, parts.prefix);
                if (in_scope == null or !std.mem.eql(u8, in_scope.?, eff_ns)) {
                    const attr_name = std.fmt.allocPrint(_.alloc, "xmlns:{s}", .{parts.prefix}) catch return XmlBuilderError.OutOfMemory;
                    defer { unsafe { _.alloc.free(attr_name); } }
                    try _.setAttribute(id, attr_name, eff_ns, "");
                }
            }
        }
        return id;
    }

    pub fn setAttribute(*_, elem_id: NodeId, name: []const u8, value: []const u8, ns_uri: []const u8): void ! XmlBuilderError {
        if (_.nodes.items[elem_id].kind != NodeKind.Element) return XmlBuilderError.InvalidNodeOperation;
        let i: usize = 0;
        while (i < _.nodes.items[elem_id].attrs.items.len) {
            if (std.mem.eql(u8, _.nodes.items[elem_id].attrs.items[i].name, name)) {
                if (_.nodes.items[elem_id].attrs.items[i].value.len > 0) {
                    unsafe { _.alloc.free(_.nodes.items[elem_id].attrs.items[i].value); }
                }
                _.nodes.items[elem_id].attrs.items[i].value = try dupeStr(_.alloc, value);
                return;
            }
            i += 1;
        }
        const n_dup = try dupeStr(_.alloc, name);
        const v_dup = try dupeStr(_.alloc, value);
        const u_dup = try dupeStr(_.alloc, ns_uri);
        _.nodes.items[elem_id].attrs.append(_.alloc, DomAttr{
            .name = n_dup,
            .value = v_dup,
            .namespace_uri = u_dup,
        }) catch return XmlBuilderError.OutOfMemory;
    }

    pub fn removeAttribute(*_, elem_id: NodeId, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.nodes.items[elem_id].attrs.items.len) {
            if (std.mem.eql(u8, _.nodes.items[elem_id].attrs.items[i].name, name)) {
                _.nodes.items[elem_id].attrs.items[i].deinit(_.alloc);
                * = _.nodes.items[elem_id].attrs.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn createText(*_, parent_id: NodeId, content: []const u8): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const d_dup = try dupeStr(_.alloc, content);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.Text,
            .data = d_dup,
            .parent = parent_id,
        }) catch return XmlBuilderError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XmlBuilderError.OutOfMemory;
        }
        return id;
    }

    pub fn createCData(*_, parent_id: NodeId, content: []const u8): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const d_dup = try dupeStr(_.alloc, content);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.CData,
            .data = d_dup,
            .parent = parent_id,
        }) catch return XmlBuilderError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XmlBuilderError.OutOfMemory;
        }
        return id;
    }

    pub fn createComment(*_, parent_id: NodeId, content: []const u8): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const d_dup = try dupeStr(_.alloc, content);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.Comment,
            .data = d_dup,
            .parent = parent_id,
        }) catch return XmlBuilderError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XmlBuilderError.OutOfMemory;
        }
        return id;
    }

    pub fn createPI(*_, parent_id: NodeId, target: []const u8, content: []const u8): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const n_dup = try dupeStr(_.alloc, target);
        const d_dup = try dupeStr(_.alloc, content);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.ProcessingInstruction,
            .name = n_dup,
            .data = d_dup,
            .parent = parent_id,
        }) catch return XmlBuilderError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XmlBuilderError.OutOfMemory;
        }
        return id;
    }

    pub fn createDocType(*_, name: []const u8, pub_id: []const u8, sys_id: []const u8): NodeId ! XmlBuilderError {
        const id = _.nodes.items.len;
        const dt = DocTypeInfo{
            .name = try dupeStr(_.alloc, name),
            .pub_id = try dupeStr(_.alloc, pub_id),
            .sys_id = try dupeStr(_.alloc, sys_id),
        };
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .kind = NodeKind.DocumentType,
            .doctype = dt,
            .parent = _.root_id,
        }) catch return XmlBuilderError.OutOfMemory;
        // Insert DOCTYPE before documentElement if present
        let insert_pos: usize = _.nodes.items[_.root_id].children.items.len;
        let i: usize = 0;
        while (i < _.nodes.items[_.root_id].children.items.len) {
            const cid = _.nodes.items[_.root_id].children.items[i];
            if (_.nodes.items[cid].kind == NodeKind.Element) {
                insert_pos = i;
                break;
            }
            i += 1;
        }
        _.nodes.items[_.root_id].children.insert(_.alloc, insert_pos, id) catch return XmlBuilderError.OutOfMemory;
        return id;
    }

    pub fn removeChild(*_, parent_id: NodeId, child_id: NodeId): bool {
        let i: usize = 0;
        while (i < _.nodes.items[parent_id].children.items.len) {
            if (_.nodes.items[parent_id].children.items[i] == child_id) {
                * = _.nodes.items[parent_id].children.orderedRemove(i);
                _.nodes.items[child_id].parent = NULL_NODE;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn lookupNamespaceURI(start_id: NodeId, prefix: []const u8): ([]const u8)? {
        if (std.mem.eql(u8, prefix, "xml")) return "http://www.w3.org/XML/1998/namespace";
        let cur = start_id;
        while (cur != NULL_NODE) {
            const n = _.getNode(cur);
            if (n.kind == NodeKind.Element) {
                let i: usize = 0;
                while (i < n.attrs.items.len) {
                    const a = n.attrs.items[i];
                    if (prefix.len == 0 and std.mem.eql(u8, a.name, "xmlns")) return a.value;
                    if (prefix.len > 0 and std.mem.startsWith(u8, a.name, "xmlns:") and std.mem.eql(u8, a.name[6..], prefix)) {
                        return a.value;
                    }
                    i += 1;
                }
            }
            cur = n.parent;
        }
        return null;
    }

    pub fn firstChild(node_id: NodeId): NodeId? {
        const n = _.getNode(node_id);
        if (n.children.items.len == 0) return null;
        return n.children.items[0];
    }

    pub fn lastChild(node_id: NodeId): NodeId? {
        const n = _.getNode(node_id);
        if (n.children.items.len == 0) return null;
        return n.children.items[n.children.items.len - 1];
    }

    pub fn prevSibling(node_id: NodeId): NodeId? {
        const n = _.getNode(node_id);
        if (n.parent == NULL_NODE) return null;
        const p = _.getNode(n.parent);
        let i: usize = 0;
        while (i < p.children.items.len) {
            if (p.children.items[i] == node_id) return if (i > 0) p.children.items[i - 1] else null;
            i += 1;
        }
        return null;
    }

    pub fn nextSibling(node_id: NodeId): NodeId? {
        const n = _.getNode(node_id);
        if (n.parent == NULL_NODE) return null;
        const p = _.getNode(n.parent);
        let i: usize = 0;
        while (i < p.children.items.len) {
            if (p.children.items[i] == node_id) {
                return if (i + 1 < p.children.items.len) p.children.items[i + 1] else null;
            }
            i += 1;
        }
        return null;
    }

    /// Deep-clones a subtree from `src_dom` rooted at `src_node_id` into `_.` under `target_parent`.
    pub fn importSubtree(*_, src_dom: *const XmlDom, src_node_id: NodeId, target_parent: NodeId): NodeId ! XmlBuilderError {
        const sn = src_dom.getNode(src_node_id);
        if (sn.kind == NodeKind.Document or sn.kind == NodeKind.DocumentFragment) {
            let last_id = target_parent;
            let i: usize = 0;
            while (i < sn.children.items.len) {
                last_id = try _.importSubtree(src_dom, sn.children.items[i], target_parent);
                i += 1;
            }
            return last_id;
        }
        if (sn.kind == NodeKind.Text) return _.createText(target_parent, sn.data);
        if (sn.kind == NodeKind.CData) return _.createCData(target_parent, sn.data);
        if (sn.kind == NodeKind.Comment) return _.createComment(target_parent, sn.data);
        if (sn.kind == NodeKind.ProcessingInstruction) return _.createPI(target_parent, sn.name, sn.data);
        if (sn.kind == NodeKind.DocumentType) return _.createDocType(sn.doctype.name, sn.doctype.pub_id, sn.doctype.sys_id);

        const new_elem = try _.createElement(target_parent, sn.name, null);
        let i: usize = 0;
        while (i < sn.attrs.items.len) {
            const a = sn.attrs.items[i];
            try _.setAttribute(new_elem, a.name, a.value, a.namespace_uri);
            i += 1;
        }
        i = 0;
        while (i < sn.children.items.len) {
            * = try _.importSubtree(src_dom, sn.children.items[i], new_elem);
            i += 1;
        }
        return new_elem;
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }
}

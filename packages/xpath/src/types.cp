// DOM Level 3 node model, XML document loader (reusing cap:xml), and XPath result/error types for xpath@0.1.0.

const std = @import("std");
import { XmlParser, XmlNode, XmlNodeKind } from "cap:xml";

pub const NodeId = usize;
pub const NULL_NODE: NodeId = std.math.maxInt(usize);

pub err XPathError {
    SyntaxError,
    UnexpectedToken,
    UnexpectedEof,
    InvalidAxis,
    InvalidNodeTest,
    UnknownFunction,
    InvalidArity,
    UnknownVariable,
    UnboundPrefix,
    TypeMismatch,
    InvalidExpression,
    XmlParseError,
    OutOfMemory,
}

/// DOM Level 3 XPathException codes.
pub const XPathExceptionCode = struct {
    pub const INVALID_EXPRESSION_ERR: u16 = 51;
    pub const TYPE_ERR: u16 = 52;
};

/// DOM Level 3 XPathResult type constants.
pub const XPathResultType = struct {
    pub const ANY_TYPE: u16 = 0;
    pub const NUMBER_TYPE: u16 = 1;
    pub const STRING_TYPE: u16 = 2;
    pub const BOOLEAN_TYPE: u16 = 3;
    pub const UNORDERED_NODE_ITERATOR_TYPE: u16 = 4;
    pub const ORDERED_NODE_ITERATOR_TYPE: u16 = 5;
    pub const UNORDERED_NODE_SNAPSHOT_TYPE: u16 = 6;
    pub const ORDERED_NODE_SNAPSHOT_TYPE: u16 = 7;
    pub const ANY_UNORDERED_NODE_TYPE: u16 = 8;
    pub const FIRST_ORDERED_NODE_TYPE: u16 = 9;
};

/// DOM Level 3 Node.nodeType constants + XPath Namespace Node (13).
pub const DomNodeType = struct {
    pub const ELEMENT_NODE: u16 = 1;
    pub const ATTRIBUTE_NODE: u16 = 2;
    pub const TEXT_NODE: u16 = 3;
    pub const CDATA_SECTION_NODE: u16 = 4;
    pub const ENTITY_REFERENCE_NODE: u16 = 5;
    pub const ENTITY_NODE: u16 = 6;
    pub const PROCESSING_INSTRUCTION_NODE: u16 = 7;
    pub const COMMENT_NODE: u16 = 8;
    pub const DOCUMENT_NODE: u16 = 9;
    pub const DOCUMENT_TYPE_NODE: u16 = 10;
    pub const DOCUMENT_FRAGMENT_NODE: u16 = 11;
    pub const NOTATION_NODE: u16 = 12;
    pub const NAMESPACE_NODE: u16 = 13;
};

pub struct NamespaceBinding {
    prefix: []const u8,
    uri: []const u8,
}

pub struct DomNode {
    id: NodeId = 0,
    node_type: u16 = DomNodeType.ELEMENT_NODE,
    node_name: []u8 = &.{},
    local_name: []u8 = &.{},
    prefix: []u8 = &.{},
    namespace_uri: []u8 = &.{},
    node_value: []u8 = &.{},
    parent: NodeId = NULL_NODE,
    owner_element: NodeId = NULL_NODE,
    doc_order: usize = 0,
    children: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,
    attributes: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,
    namespaces: std.ArrayList(NodeId) = std.ArrayList(NodeId).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.node_name.len > 0) unsafe { alloc.free(_.node_name); }
        if (_.local_name.len > 0) unsafe { alloc.free(_.local_name); }
        if (_.prefix.len > 0) unsafe { alloc.free(_.prefix); }
        if (_.namespace_uri.len > 0) unsafe { alloc.free(_.namespace_uri); }
        if (_.node_value.len > 0) unsafe { alloc.free(_.node_value); }
        _.children.deinit(alloc);
        _.attributes.deinit(alloc);
        _.namespaces.deinit(alloc);
    }

    pub fn isElement(): bool { return _.node_type == DomNodeType.ELEMENT_NODE; }
    pub fn isAttribute(): bool { return _.node_type == DomNodeType.ATTRIBUTE_NODE; }
    pub fn isTextNode(): bool { return _.node_type == DomNodeType.TEXT_NODE; }
    pub fn isCDATASection(): bool { return _.node_type == DomNodeType.CDATA_SECTION_NODE; }
    pub fn isProcessingInstruction(): bool { return _.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE; }
    pub fn isComment(): bool { return _.node_type == DomNodeType.COMMENT_NODE; }
    pub fn isDocumentNode(): bool { return _.node_type == DomNodeType.DOCUMENT_NODE; }
    pub fn isDocumentTypeNode(): bool { return _.node_type == DomNodeType.DOCUMENT_TYPE_NODE; }
    pub fn isDocumentFragment(): bool { return _.node_type == DomNodeType.DOCUMENT_FRAGMENT_NODE; }
    pub fn isNamespaceNode(): bool { return _.node_type == DomNodeType.NAMESPACE_NODE; }
}

pub fn isElement(node: *const DomNode): bool { return node.isElement(); }
pub fn isAttribute(node: *const DomNode): bool { return node.isAttribute(); }
pub fn isTextNode(node: *const DomNode): bool { return node.isTextNode(); }
pub fn isCDATASection(node: *const DomNode): bool { return node.isCDATASection(); }
pub fn isProcessingInstruction(node: *const DomNode): bool { return node.isProcessingInstruction(); }
pub fn isComment(node: *const DomNode): bool { return node.isComment(); }
pub fn isDocumentNode(node: *const DomNode): bool { return node.isDocumentNode(); }
pub fn isDocumentTypeNode(node: *const DomNode): bool { return node.isDocumentTypeNode(); }
pub fn isDocumentFragment(node: *const DomNode): bool { return node.isDocumentFragment(); }

fn splitQName(qname: []const u8): struct { prefix: []const u8, local: []const u8 } {
    if (colon := std.mem.indexOfScalar(u8, qname, ':')) {
        return .{ .prefix = qname[0..colon], .local = qname[colon + 1 ..] };
    }
    return .{ .prefix = "", .local = qname };
}

fn dupeOrEmpty(alloc: std.mem.Allocator, s: []const u8): ([]u8) ! XPathError {
    if (s.len == 0) return &.{};
    return unsafe { alloc.dupe(u8, s) } catch return XPathError.OutOfMemory;
}

/// Arena-owned DOM Document supporting XPath 1.0 queries, namespaces, attributes, comments, and PIs.
pub struct DomDocument {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(DomNode) = std.ArrayList(DomNode).empty,
    root_id: NodeId = 0,
    is_html: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DomDocument ! XPathError {
        let doc = DomDocument{ .alloc = alloc };
        errdefer doc.deinit();
        const root_name = try dupeOrEmpty(alloc, "#document");
        doc.nodes.append(alloc, DomNode{
            .id = 0,
            .node_type = DomNodeType.DOCUMENT_NODE,
            .node_name = root_name,
            .doc_order = 0,
        }) catch {
            if (root_name.len > 0) unsafe { alloc.free(root_name); }
            return XPathError.OutOfMemory;
        };
        doc.root_id = 0;
        return doc;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        _.nodes.deinit(_.alloc);
    }

    pub fn getNode(id: NodeId): *const DomNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn getNodeMut(*_, id: NodeId): *DomNode {
        return &_.nodes.items[id];
    }

    pub fn documentElement(): NodeId? {
        const root = &_.nodes.items[_.root_id];
        let i: usize = 0;
        while (i < root.children.items.len) {
            const cid = root.children.items[i];
            if (_.nodes.items[cid].node_type == DomNodeType.ELEMENT_NODE) return cid;
            i += 1;
        }
        return null;
    }

    pub fn addElement(*_, parent_id: NodeId, qname: []const u8, ns_uri: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const parts = splitQName(qname);
        const n_name = try dupeOrEmpty(_.alloc, qname);
        const l_name = try dupeOrEmpty(_.alloc, parts.local);
        const pref = try dupeOrEmpty(_.alloc, parts.prefix);
        const uri = try dupeOrEmpty(_.alloc, ns_uri);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.ELEMENT_NODE,
            .node_name = n_name,
            .local_name = l_name,
            .prefix = pref,
            .namespace_uri = uri,
            .parent = parent_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XPathError.OutOfMemory;
        }
        return id;
    }

    pub fn addAttribute(*_, elem_id: NodeId, qname: []const u8, value: []const u8, ns_uri: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const parts = splitQName(qname);
        const n_name = try dupeOrEmpty(_.alloc, qname);
        const l_name = try dupeOrEmpty(_.alloc, parts.local);
        const pref = try dupeOrEmpty(_.alloc, parts.prefix);
        const uri = try dupeOrEmpty(_.alloc, ns_uri);
        const val = try dupeOrEmpty(_.alloc, value);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.ATTRIBUTE_NODE,
            .node_name = n_name,
            .local_name = l_name,
            .prefix = pref,
            .namespace_uri = uri,
            .node_value = val,
            .parent = elem_id,
            .owner_element = elem_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        _.nodes.items[elem_id].attributes.append(_.alloc, id) catch return XPathError.OutOfMemory;
        return id;
    }

    pub fn addNamespace(*_, elem_id: NodeId, prefix: []const u8, uri: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const p = try dupeOrEmpty(_.alloc, prefix);
        const l = try dupeOrEmpty(_.alloc, prefix);
        const u = try dupeOrEmpty(_.alloc, uri);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.NAMESPACE_NODE,
            .node_name = p,
            .local_name = l,
            .node_value = u,
            .parent = elem_id,
            .owner_element = elem_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        _.nodes.items[elem_id].namespaces.append(_.alloc, id) catch return XPathError.OutOfMemory;
        return id;
    }

    pub fn addText(*_, parent_id: NodeId, text: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const n_name = try dupeOrEmpty(_.alloc, "#text");
        const val = try dupeOrEmpty(_.alloc, text);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.TEXT_NODE,
            .node_name = n_name,
            .node_value = val,
            .parent = parent_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XPathError.OutOfMemory;
        }
        return id;
    }

    pub fn addCData(*_, parent_id: NodeId, text: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const n_name = try dupeOrEmpty(_.alloc, "#cdata-section");
        const val = try dupeOrEmpty(_.alloc, text);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.CDATA_SECTION_NODE,
            .node_name = n_name,
            .node_value = val,
            .parent = parent_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XPathError.OutOfMemory;
        }
        return id;
    }

    pub fn addComment(*_, parent_id: NodeId, text: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const n_name = try dupeOrEmpty(_.alloc, "#comment");
        const val = try dupeOrEmpty(_.alloc, text);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.COMMENT_NODE,
            .node_name = n_name,
            .node_value = val,
            .parent = parent_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XPathError.OutOfMemory;
        }
        return id;
    }

    pub fn addProcessingInstruction(*_, parent_id: NodeId, target: []const u8, data: []const u8): NodeId ! XPathError {
        const id = _.nodes.items.len;
        const n_name = try dupeOrEmpty(_.alloc, target);
        const l_name = try dupeOrEmpty(_.alloc, target);
        const val = try dupeOrEmpty(_.alloc, data);
        _.nodes.append(_.alloc, DomNode{
            .id = id,
            .node_type = DomNodeType.PROCESSING_INSTRUCTION_NODE,
            .node_name = n_name,
            .local_name = l_name,
            .node_value = val,
            .parent = parent_id,
            .doc_order = id,
        }) catch return XPathError.OutOfMemory;
        if (parent_id != NULL_NODE) {
            _.nodes.items[parent_id].children.append(_.alloc, id) catch return XPathError.OutOfMemory;
        }
        return id;
    }

    /// Resolves a namespace prefix in scope at `node_id` by walking up ancestors.
    pub fn lookupNamespaceURI(node_id: NodeId, prefix: []const u8): ([]const u8)? {
        if (std.mem.eql(u8, prefix, "xml")) return "http://www.w3.org/XML/1998/namespace";
        let cur = node_id;
        while (cur != NULL_NODE) {
            const n = &_.nodes.items[cur];
            if (n.node_type == DomNodeType.ELEMENT_NODE) {
                let i: usize = 0;
                while (i < n.namespaces.items.len) {
                    const ns_node = &_.nodes.items[n.namespaces.items[i]];
                    if (std.mem.eql(u8, ns_node.local_name, prefix)) {
                        return if (ns_node.node_value.len > 0) ns_node.node_value else null;
                    }
                    i += 1;
                }
            }
            cur = n.parent;
        }
        return null;
    }

    /// Computes the XPath 1.0 string-value of `node_id` (W3C XPath 1.0 Section 5).
    pub fn stringValue(alloc: std.mem.Allocator, node_id: NodeId): ([]u8) ! XPathError {
        const node = &_.nodes.items[node_id];
        if (node.node_type == DomNodeType.TEXT_NODE or
            node.node_type == DomNodeType.CDATA_SECTION_NODE or
            node.node_type == DomNodeType.ATTRIBUTE_NODE or
            node.node_type == DomNodeType.COMMENT_NODE or
            node.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE or
            node.node_type == DomNodeType.NAMESPACE_NODE)
        {
            return unsafe { alloc.dupe(u8, node.node_value) } catch return XPathError.OutOfMemory;
        }
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try _.collectDescendantText(alloc, node_id, &buf);
        return buf.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
    }

    fn collectDescendantText(alloc: std.mem.Allocator, node_id: NodeId, out: *std.ArrayList(u8)): void ! XPathError {
        const node = &_.nodes.items[node_id];
        let i: usize = 0;
        while (i < node.children.items.len) {
            const cid = node.children.items[i];
            const child = &_.nodes.items[cid];
            if (child.node_type == DomNodeType.TEXT_NODE or child.node_type == DomNodeType.CDATA_SECTION_NODE) {
                out.appendSlice(alloc, child.node_value) catch return XPathError.OutOfMemory;
            } else if (child.node_type == DomNodeType.ELEMENT_NODE) {
                try _.collectDescendantText(alloc, cid, out);
            }
            i += 1;
        }
    }

    /// Reassigns `doc_order` in canonical pre-order (element -> namespaces -> attributes -> children).
    pub fn recomputeDocumentOrder(*_) {
        let counter: usize = 0;
        _.assignOrderRec(_.root_id, &counter);
    }

    fn assignOrderRec(*_, node_id: NodeId, counter: *usize) {
        _.nodes.items[node_id].doc_order = counter.*;
        counter.* += 1;
        let i: usize = 0;
        while (i < _.nodes.items[node_id].namespaces.items.len) {
            const nid = _.nodes.items[node_id].namespaces.items[i];
            _.nodes.items[nid].doc_order = counter.*;
            counter.* += 1;
            i += 1;
        }
        i = 0;
        while (i < _.nodes.items[node_id].attributes.items.len) {
            const aid = _.nodes.items[node_id].attributes.items[i];
            _.nodes.items[aid].doc_order = counter.*;
            counter.* += 1;
            i += 1;
        }
        i = 0;
        while (i < _.nodes.items[node_id].children.items.len) {
            const cid = _.nodes.items[node_id].children.items[i];
            _.assignOrderRec(cid, counter);
            i += 1;
        }
    }

    /// Parses an XML 1.0 string into a `DomDocument` using `cap:xml`'s `XmlParser`.
    pub static fn parseXml(alloc: std.mem.Allocator, xml: []const u8): DomDocument ! XPathError {
        let xdoc = XmlParser.parse(alloc, xml) catch return XPathError.XmlParseError;
        defer xdoc.deinit();

        let doc = try DomDocument.init(alloc);
        errdefer doc.deinit();

        try doc.importXmlNode(doc.root_id, xdoc.root);
        doc.recomputeDocumentOrder();
        return doc;
    }

    fn importXmlNode(*_, parent_id: NodeId, xnode: XmlNode): void ! XPathError {
        if (xnode.kind == XmlNodeKind.Text) {
            * = try _.addText(parent_id, xnode.text);
            return;
        }
        if (xnode.kind == XmlNodeKind.CData) {
            * = try _.addCData(parent_id, xnode.text);
            return;
        }

        // First create element with empty URI, then attach xmlns declarations and resolve URIs
        const elem_id = try _.addElement(parent_id, xnode.tag, "");
        let i: usize = 0;
        while (i < xnode.attrs.len) {
            const a = xnode.attrs[i];
            if (std.mem.eql(u8, a.name, "xmlns")) {
                * = try _.addNamespace(elem_id, "", a.value);
            } else if (std.mem.startsWith(u8, a.name, "xmlns:")) {
                * = try _.addNamespace(elem_id, a.name[6..], a.value);
            }
            i += 1;
        }

        // Resolve element namespace URI from in-scope bindings
        const parts = splitQName(xnode.tag);
        if (resolved := _.lookupNamespaceURI(elem_id, parts.prefix)) {
            if (_.nodes.items[elem_id].namespace_uri.len > 0) unsafe { _.alloc.free(_.nodes.items[elem_id].namespace_uri); }
            _.nodes.items[elem_id].namespace_uri = try dupeOrEmpty(_.alloc, resolved);
        }

        // Add non-xmlns attributes with resolved namespace URIs
        i = 0;
        while (i < xnode.attrs.len) {
            const a = xnode.attrs[i];
            if (!std.mem.eql(u8, a.name, "xmlns") and !std.mem.startsWith(u8, a.name, "xmlns:")) {
                const aparts = splitQName(a.name);
                let a_uri: []const u8 = "";
                if (aparts.prefix.len > 0) {
                    if (u := _.lookupNamespaceURI(elem_id, aparts.prefix)) a_uri = u;
                }
                * = try _.addAttribute(elem_id, a.name, a.value, a_uri);
            }
            i += 1;
        }

        // Recursively import children
        i = 0;
        while (i < xnode.children.len) {
            try _.importXmlNode(elem_id, xnode.children[i]);
            i += 1;
        }
    }

    /// Finds an element by `id` or `xml:id` attribute value (used by XPath `id()` function).
    pub fn getElementById(target_id: []const u8): NodeId? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            const n = &_.nodes.items[i];
            if (n.node_type == DomNodeType.ELEMENT_NODE) {
                let a: usize = 0;
                while (a < n.attributes.items.len) {
                    const attr = &_.nodes.items[n.attributes.items[a]];
                    if ((std.mem.eql(u8, attr.node_name, "id") or std.mem.eql(u8, attr.node_name, "xml:id")) and
                        std.mem.eql(u8, attr.node_value, target_id))
                    {
                        return n.id;
                    }
                    a += 1;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Returns the attribute value of `name` on `elem_id`, or null if absent.
    pub fn getAttributeValue(elem_id: NodeId, name: []const u8): ([]const u8)? {
        const n = &_.nodes.items[elem_id];
        let a: usize = 0;
        while (a < n.attributes.items.len) {
            const attr = &_.nodes.items[n.attributes.items[a]];
            if (std.mem.eql(u8, attr.node_name, name)) return attr.node_value;
            a += 1;
        }
        return null;
    }
}

// DOM Level 3 XPath helpers, document-position comparison, DOM manipulation,
// XML serialization, canonical XPath generation, and XPathException for xpath@0.1.0.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    DomDocument,
    DomNode,
    DomNodeType,
    NodeId,
    NULL_NODE,
    NamespaceBinding,
    XPathError,
    XPathExceptionCode,
} from "./types.cp";

/// DOM Level 3 Node.compareDocumentPosition bitmask constants.
pub const DocumentPosition = struct {
    pub const DISCONNECTED: u16 = 0x01;
    pub const PRECEDING: u16 = 0x02;
    pub const FOLLOWING: u16 = 0x04;
    pub const CONTAINS: u16 = 0x08;
    pub const CONTAINED_BY: u16 = 0x10;
    pub const IMPLEMENTATION_SPECIFIC: u16 = 0x20;
};

/// DOM Level 3 XPathException payload matching `xpath.js`.
pub struct XPathException {
    code: u16,
    message: []const u8,

    pub static fn invalidExpression(msg: []const u8): XPathException {
        return XPathException{
            .code = XPathExceptionCode.INVALID_EXPRESSION_ERR,
            .message = msg,
        };
    }

    pub static fn typeError(msg: []const u8): XPathException {
        return XPathException{
            .code = XPathExceptionCode.TYPE_ERR,
            .message = msg,
        };
    }

    pub fn fromError(err_val: XPathError): XPathException {
        if (err_val == XPathError.TypeMismatch) {
            return XPathException.typeError("The expression could not be converted to the requested type");
        }
        if (err_val == XPathError.InvalidAxis) {
            return XPathException.invalidExpression("Invalid XPath axis specifier");
        }
        if (err_val == XPathError.InvalidNodeTest) {
            return XPathException.invalidExpression("Invalid XPath node test");
        }
        if (err_val == XPathError.UnknownFunction) {
            return XPathException.invalidExpression("Unknown XPath function");
        }
        if (err_val == XPathError.InvalidArity) {
            return XPathException.invalidExpression("Invalid argument count in XPath function call");
        }
        if (err_val == XPathError.UnknownVariable) {
            return XPathException.invalidExpression("Unbound XPath variable reference");
        }
        if (err_val == XPathError.UnboundPrefix) {
            return XPathException.invalidExpression("Unbound namespace prefix in XPath expression");
        }
        return XPathException.invalidExpression("Invalid XPath 1.0 expression");
    }
}

/// DOM Level 3 `XPathNSResolver` backed by a DOM node's in-scope namespace declarations.
pub struct DomNSResolver {
    doc: *const DomDocument,
    resolver_node: NodeId,

    pub static fn create(doc: *const DomDocument, node_id: NodeId): DomNSResolver {
        return DomNSResolver{ .doc = doc, .resolver_node = node_id };
    }

    pub fn lookupNamespaceURI(prefix: []const u8): ([]const u8)? {
        return _.doc.lookupNamespaceURI(_.resolver_node, prefix);
    }

    /// Materializes all in-scope namespace bindings at `resolver_node` into an owned slice.
    pub fn collectBindings(alloc: std.mem.Allocator): ([]NamespaceBinding) ! XPathError {
        let list = std.ArrayList(NamespaceBinding).empty;
        errdefer list.deinit(alloc);

        let cur: NodeId = _.resolver_node;
        while (cur != NULL_NODE) {
            const n = _.doc.getNode(cur);
            if (n.node_type == DomNodeType.ELEMENT_NODE) {
                let i: usize = 0;
                while (i < n.namespaces.items.len) {
                    const ns_node = _.doc.getNode(n.namespaces.items[i]);
                    let seen = false;
                    let k: usize = 0;
                    while (k < list.items.len) {
                        if (std.mem.eql(u8, list.items[k].prefix, ns_node.local_name)) {
                            seen = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!seen) {
                        list.append(alloc, NamespaceBinding{
                            .prefix = ns_node.local_name,
                            .uri = ns_node.node_value,
                        }) catch return XPathError.OutOfMemory;
                    }
                    i += 1;
                }
            }
            cur = n.parent;
        }
        return list.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
    }
}

pub fn createNSResolver(doc: *const DomDocument, node_id: NodeId): DomNSResolver {
    return DomNSResolver.create(doc, node_id);
}

/// Returns true if `ancestor_id` is an ancestor of `descendant_id`.
pub fn isAncestorOf(doc: *const DomDocument, ancestor_id: NodeId, descendant_id: NodeId): bool {
    let cur = doc.getNode(descendant_id).parent;
    while (cur != NULL_NODE) {
        if (cur == ancestor_id) return true;
        cur = doc.getNode(cur).parent;
    }
    return false;
}

/// Returns the nesting depth of `node_id` from the document root (root = 0).
pub fn getNodeDepth(doc: *const DomDocument, node_id: NodeId): usize {
    let depth: usize = 0;
    let cur = doc.getNode(node_id).parent;
    while (cur != NULL_NODE) {
        depth += 1;
        cur = doc.getNode(cur).parent;
    }
    return depth;
}

/// Implements DOM Level 3 `Node.compareDocumentPosition(other)` bitmask.
pub fn compareDocumentPosition(doc: *const DomDocument, node_a: NodeId, node_b: NodeId): u16 {
    if (node_a == node_b) return 0;
    const na = doc.getNode(node_a);
    const nb = doc.getNode(node_b);

    if (isAncestorOf(doc, node_a, node_b)) {
        return DocumentPosition.CONTAINED_BY | DocumentPosition.FOLLOWING;
    }
    if (isAncestorOf(doc, node_b, node_a)) {
        return DocumentPosition.CONTAINS | DocumentPosition.PRECEDING;
    }
    if (na.doc_order < nb.doc_order) {
        return DocumentPosition.FOLLOWING;
    }
    if (na.doc_order > nb.doc_order) {
        return DocumentPosition.PRECEDING;
    }
    return DocumentPosition.DISCONNECTED | DocumentPosition.IMPLEMENTATION_SPECIFIC;
}

/// Collects all ancestor NodeIds from `node_id` up to the root (parent first).
pub fn getAncestors(alloc: std.mem.Allocator, doc: *const DomDocument, node_id: NodeId): ([]NodeId) ! XPathError {
    let out = std.ArrayList(NodeId).empty;
    errdefer out.deinit(alloc);
    let cur = doc.getNode(node_id).parent;
    while (cur != NULL_NODE) {
        out.append(alloc, cur) catch return XPathError.OutOfMemory;
        cur = doc.getNode(cur).parent;
    }
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

/// Returns the first child NodeId of `parent_id`, or null.
pub fn firstChild(doc: *const DomDocument, parent_id: NodeId): NodeId? {
    const n = doc.getNode(parent_id);
    if (n.children.items.len == 0) return null;
    return n.children.items[0];
}

/// Returns the last child NodeId of `parent_id`, or null.
pub fn lastChild(doc: *const DomDocument, parent_id: NodeId): NodeId? {
    const n = doc.getNode(parent_id);
    if (n.children.items.len == 0) return null;
    return n.children.items[n.children.items.len - 1];
}

/// Returns the previous sibling NodeId of `node_id`, or null.
pub fn previousSibling(doc: *const DomDocument, node_id: NodeId): NodeId? {
    const n = doc.getNode(node_id);
    if (n.parent == NULL_NODE) return null;
    const p = doc.getNode(n.parent);
    let i: usize = 0;
    while (i < p.children.items.len) {
        if (p.children.items[i] == node_id) {
            return if (i > 0) p.children.items[i - 1] else null;
        }
        i += 1;
    }
    return null;
}

/// Returns the next sibling NodeId of `node_id`, or null.
pub fn nextSibling(doc: *const DomDocument, node_id: NodeId): NodeId? {
    const n = doc.getNode(node_id);
    if (n.parent == NULL_NODE) return null;
    const p = doc.getNode(n.parent);
    let i: usize = 0;
    while (i < p.children.items.len) {
        if (p.children.items[i] == node_id) {
            return if (i + 1 < p.children.items.len) p.children.items[i + 1] else null;
        }
        i += 1;
    }
    return null;
}

/// Returns all descendant elements whose tag name matches `tag` (or `*` for any element).
pub fn getElementsByTagName(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    root_id: NodeId,
    tag: []const u8,
): ([]NodeId) ! XPathError {
    let out = std.ArrayList(NodeId).empty;
    errdefer out.deinit(alloc);
    try collectByTagRec(alloc, doc, root_id, tag, &out);
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

fn collectByTagRec(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    node_id: NodeId,
    tag: []const u8,
    out: *std.ArrayList(NodeId),
): void ! XPathError {
    const n = doc.getNode(node_id);
    let i: usize = 0;
    while (i < n.children.items.len) {
        const cid = n.children.items[i];
        const child = doc.getNode(cid);
        if (child.node_type == DomNodeType.ELEMENT_NODE) {
            if (std.mem.eql(u8, tag, "*") or std.mem.eql(u8, child.node_name, tag)) {
                out.append(alloc, cid) catch return XPathError.OutOfMemory;
            }
            try collectByTagRec(alloc, doc, cid, tag, out);
        }
        i += 1;
    }
}

/// Returns all descendant elements matching `(namespace_uri, local_name)` (supports `*` wildcards).
pub fn getElementsByTagNameNS(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    root_id: NodeId,
    ns_uri: []const u8,
    local_name: []const u8,
): ([]NodeId) ! XPathError {
    let out = std.ArrayList(NodeId).empty;
    errdefer out.deinit(alloc);
    try collectByTagNSRec(alloc, doc, root_id, ns_uri, local_name, &out);
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

fn collectByTagNSRec(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    node_id: NodeId,
    ns_uri: []const u8,
    local_name: []const u8,
    out: *std.ArrayList(NodeId),
): void ! XPathError {
    const n = doc.getNode(node_id);
    let i: usize = 0;
    while (i < n.children.items.len) {
        const cid = n.children.items[i];
        const child = doc.getNode(cid);
        if (child.node_type == DomNodeType.ELEMENT_NODE) {
            const ns_ok = std.mem.eql(u8, ns_uri, "*") or std.mem.eql(u8, child.namespace_uri, ns_uri);
            const loc_ok = std.mem.eql(u8, local_name, "*") or std.mem.eql(u8, child.local_name, local_name);
            if (ns_ok and loc_ok) {
                out.append(alloc, cid) catch return XPathError.OutOfMemory;
            }
            try collectByTagNSRec(alloc, doc, cid, ns_uri, local_name, out);
        }
        i += 1;
    }
}

/// Generates a canonical absolute XPath 1.0 location path uniquely identifying `node_id`.
pub fn getPathToNode(alloc: std.mem.Allocator, doc: *const DomDocument, node_id: NodeId): ([]u8) ! XPathError {
    let segments = ManagedVec<[]u8>.init(alloc);
    defer {
        let i: usize = 0;
        while (i < segments.items.len) { unsafe { alloc.free(segments.items[i]); } i += 1; }
        segments.deinit();
    }

    let cur = node_id;
    while (cur != NULL_NODE) {
        const n = doc.getNode(cur);
        if (n.node_type == DomNodeType.DOCUMENT_NODE) break;

        if (n.node_type == DomNodeType.ATTRIBUTE_NODE) {
            const seg = std.fmt.allocPrint(alloc, "@{s}", .{n.node_name}) catch return XPathError.OutOfMemory;
            segments.push(seg) catch { unsafe { alloc.free(seg); } return XPathError.OutOfMemory; };
            cur = n.owner_element;
            continue;
        }

        const parent_id = n.parent;
        let index: usize = 1;
        let same_count: usize = 0;
        if (parent_id != NULL_NODE) {
            const parent = doc.getNode(parent_id);
            let k: usize = 0;
            while (k < parent.children.items.len) {
                const sib_id = parent.children.items[k];
                const sib = doc.getNode(sib_id);
                const same = sib.node_type == n.node_type and
                    (n.node_type != DomNodeType.ELEMENT_NODE or std.mem.eql(u8, sib.node_name, n.node_name));
                if (same) {
                    same_count += 1;
                    if (sib_id == cur) index = same_count;
                }
                k += 1;
            }
        }

        let seg: []u8 = undefined;
        if (n.node_type == DomNodeType.ELEMENT_NODE) {
            seg = if (same_count > 1)
                (std.fmt.allocPrint(alloc, "{s}[{d}]", .{ n.node_name, index }) catch return XPathError.OutOfMemory)
            else
                (unsafe { alloc.dupe(u8, n.node_name) } catch return XPathError.OutOfMemory);
        } else if (n.node_type == DomNodeType.TEXT_NODE or n.node_type == DomNodeType.CDATA_SECTION_NODE) {
            seg = std.fmt.allocPrint(alloc, "text()[{d}]", .{index}) catch return XPathError.OutOfMemory;
        } else if (n.node_type == DomNodeType.COMMENT_NODE) {
            seg = std.fmt.allocPrint(alloc, "comment()[{d}]", .{index}) catch return XPathError.OutOfMemory;
        } else if (n.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE) {
            seg = std.fmt.allocPrint(alloc, "processing-instruction('{s}')[{d}]", .{ n.node_name, index }) catch return XPathError.OutOfMemory;
        } else {
            seg = unsafe { alloc.dupe(u8, "node()") } catch return XPathError.OutOfMemory;
        }
        segments.push(seg) catch { unsafe { alloc.free(seg); } return XPathError.OutOfMemory; };
        cur = parent_id;
    }

    if (segments.items.len == 0) {
        return unsafe { alloc.dupe(u8, "/") } catch return XPathError.OutOfMemory;
    }

    let out = OwnedBytes.init(alloc);
    let idx = segments.items.len;
    while (idx > 0) {
        idx -= 1;
        out.appendByte('/') catch return XPathError.OutOfMemory;
        out.appendSlice(segments.items[idx]) catch return XPathError.OutOfMemory;
    }
    return out.toOwnedSlice() catch return XPathError.OutOfMemory;
}

fn appendXmlEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8, is_attr: bool): void ! XPathError {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '&') {
            out.appendSlice(alloc, "&amp;") catch return XPathError.OutOfMemory;
        } else if (c == '<') {
            out.appendSlice(alloc, "&lt;") catch return XPathError.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice(alloc, "&gt;") catch return XPathError.OutOfMemory;
        } else if (is_attr and c == '"') {
            out.appendSlice(alloc, "&quot;") catch return XPathError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return XPathError.OutOfMemory;
        }
        i += 1;
    }
}

/// Serializes any DOM subtree rooted at `node_id` back to well-formed XML 1.0 text.
pub fn serializeNode(alloc: std.mem.Allocator, doc: *const DomDocument, node_id: NodeId): ([]u8) ! XPathError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try serializeNodeRec(alloc, doc, node_id, &out);
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

fn serializeNodeRec(
    alloc: std.mem.Allocator,
    doc: *const DomDocument,
    node_id: NodeId,
    out: *std.ArrayList(u8),
): void ! XPathError {
    const n = doc.getNode(node_id);
    if (n.node_type == DomNodeType.DOCUMENT_NODE or n.node_type == DomNodeType.DOCUMENT_FRAGMENT_NODE) {
        let i: usize = 0;
        while (i < n.children.items.len) {
            try serializeNodeRec(alloc, doc, n.children.items[i], out);
            i += 1;
        }
        return;
    }
    if (n.node_type == DomNodeType.TEXT_NODE) {
        try appendXmlEscaped(alloc, out, n.node_value, false);
        return;
    }
    if (n.node_type == DomNodeType.CDATA_SECTION_NODE) {
        out.appendSlice(alloc, "<![CDATA[") catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, n.node_value) catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, "]]>") catch return XPathError.OutOfMemory;
        return;
    }
    if (n.node_type == DomNodeType.COMMENT_NODE) {
        out.appendSlice(alloc, "<!--") catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, n.node_value) catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, "-->") catch return XPathError.OutOfMemory;
        return;
    }
    if (n.node_type == DomNodeType.PROCESSING_INSTRUCTION_NODE) {
        out.appendSlice(alloc, "<?") catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, n.node_name) catch return XPathError.OutOfMemory;
        if (n.node_value.len > 0) {
            out.append(alloc, ' ') catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, n.node_value) catch return XPathError.OutOfMemory;
        }
        out.appendSlice(alloc, "?>") catch return XPathError.OutOfMemory;
        return;
    }
    if (n.node_type == DomNodeType.ATTRIBUTE_NODE) {
        out.appendSlice(alloc, n.node_name) catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, "=\"") catch return XPathError.OutOfMemory;
        try appendXmlEscaped(alloc, out, n.node_value, true);
        out.append(alloc, '"') catch return XPathError.OutOfMemory;
        return;
    }
    if (n.node_type == DomNodeType.ELEMENT_NODE) {
        out.append(alloc, '<') catch return XPathError.OutOfMemory;
        out.appendSlice(alloc, n.node_name) catch return XPathError.OutOfMemory;
        let i: usize = 0;
        while (i < n.namespaces.items.len) {
            const ns = doc.getNode(n.namespaces.items[i]);
            if (ns.local_name.len == 0) {
                out.appendSlice(alloc, " xmlns=\"") catch return XPathError.OutOfMemory;
            } else {
                out.appendSlice(alloc, " xmlns:") catch return XPathError.OutOfMemory;
                out.appendSlice(alloc, ns.local_name) catch return XPathError.OutOfMemory;
                out.appendSlice(alloc, "=\"") catch return XPathError.OutOfMemory;
            }
            try appendXmlEscaped(alloc, out, ns.node_value, true);
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
            i += 1;
        }
        i = 0;
        while (i < n.attributes.items.len) {
            const attr = doc.getNode(n.attributes.items[i]);
            out.append(alloc, ' ') catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, attr.node_name) catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, "=\"") catch return XPathError.OutOfMemory;
            try appendXmlEscaped(alloc, out, attr.node_value, true);
            out.append(alloc, '"') catch return XPathError.OutOfMemory;
            i += 1;
        }
        if (n.children.items.len == 0) {
            out.appendSlice(alloc, "/>") catch return XPathError.OutOfMemory;
        } else {
            out.append(alloc, '>') catch return XPathError.OutOfMemory;
            i = 0;
            while (i < n.children.items.len) {
                try serializeNodeRec(alloc, doc, n.children.items[i], out);
                i += 1;
            }
            out.appendSlice(alloc, "</") catch return XPathError.OutOfMemory;
            out.appendSlice(alloc, n.node_name) catch return XPathError.OutOfMemory;
            out.append(alloc, '>') catch return XPathError.OutOfMemory;
        }
    }
}

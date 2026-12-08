// All 13 W3C XPath 1.0 axes, namespace prefix resolution, and node-test matching.

const std = @import("std");
import { DomDocument, DomNode, DomNodeType, NodeId, NULL_NODE, NamespaceBinding, XPathError } from "./types.cp";
import { NodeSet } from "./nodeset.cp";
import { Axis, NodeTest, NodeTestKind } from "./ast.cp";

pub struct NamespaceResolver {
    bindings: []const NamespaceBinding = &.{},
    allow_any_namespace_for_no_prefix: bool = false,
    is_html: bool = false,

    pub fn lookup(prefix: []const u8): ([]const u8)? {
        if (std.mem.eql(u8, prefix, "xml")) return "http://www.w3.org/XML/1998/namespace";
        let i: usize = 0;
        while (i < _.bindings.len) {
            if (std.mem.eql(u8, _.bindings[i].prefix, prefix)) {
                return _.bindings[i].uri;
            }
            i += 1;
        }
        return null;
    }
}

/// Returns the principal node type for `axis` per W3C XPath 1.0 Section 2.3.
pub fn principalNodeType(axis: Axis): u16 {
    if (axis == Axis.Attribute) return DomNodeType.ATTRIBUTE_NODE;
    if (axis == Axis.Namespace) return DomNodeType.NAMESPACE_NODE;
    return DomNodeType.ELEMENT_NODE;
}

/// Tests whether `node` satisfies `test_spec` on `axis` under `ns_resolver`.
pub fn matchesNodeTest(
    node: *const DomNode,
    axis: Axis,
    test_spec: NodeTest,
    ns_resolver: NamespaceResolver,
): bool ! XPathError {
    if (test_spec.kind == NodeTestKind.AnyNode) return true;
    if (test_spec.kind == NodeTestKind.Text) {
        return node.node_type == DomNodeType.TEXT_NODE or node.node_type == DomNodeType.CDATA_SECTION_NODE;
    }
    if (test_spec.kind == NodeTestKind.Comment) {
        return node.node_type == DomNodeType.COMMENT_NODE;
    }
    if (test_spec.kind == NodeTestKind.ProcessingInstruction) {
        if (node.node_type != DomNodeType.PROCESSING_INSTRUCTION_NODE) return false;
        if (test_spec.pi_target.len == 0) return true;
        return std.mem.eql(u8, node.node_name, test_spec.pi_target);
    }

    const ptype = principalNodeType(axis);
    if (node.node_type != ptype) return false;

    if (test_spec.kind == NodeTestKind.Wildcard) {
        return true;
    }

    if (test_spec.kind == NodeTestKind.PrefixWildcard) {
        const expected_uri = ns_resolver.lookup(test_spec.prefix) orelse return XPathError.UnboundPrefix;
        return std.mem.eql(u8, node.namespace_uri, expected_uri);
    }

    // NodeTestKind.Name
    const local_matches = if (ns_resolver.is_html)
        std.ascii.eqlIgnoreCase(node.local_name, test_spec.local_name)
    else
        std.mem.eql(u8, node.local_name, test_spec.local_name);
    if (!local_matches) return false;

    if (test_spec.prefix.len > 0) {
        const expected_uri = ns_resolver.lookup(test_spec.prefix) orelse return XPathError.UnboundPrefix;
        return std.mem.eql(u8, node.namespace_uri, expected_uri);
    }

    // Unprefixed name test
    if (axis == Axis.Attribute or axis == Axis.Namespace) {
        return node.namespace_uri.len == 0;
    }
    if (ns_resolver.allow_any_namespace_for_no_prefix) return true;
    if (default_uri := ns_resolver.lookup("")) {
        if (default_uri.len > 0) return std.mem.eql(u8, node.namespace_uri, default_uri);
    }
    return node.namespace_uri.len == 0;
}

/// Collects all candidate nodes along `axis` starting from `context_node` into `out` (in axis order).
pub fn collectAxis(
    doc: *const DomDocument,
    context_node: NodeId,
    axis: Axis,
    out: *NodeSet,
): void ! XPathError {
    const node = doc.getNode(context_node);

    if (axis == Axis.Self) {
        try out.push(context_node);
        return;
    }

    if (axis == Axis.Parent) {
        if (node.parent != NULL_NODE) try out.push(node.parent);
        return;
    }

    if (axis == Axis.Child) {
        let i: usize = 0;
        while (i < node.children.items.len) {
            try out.push(node.children.items[i]);
            i += 1;
        }
        return;
    }

    if (axis == Axis.Attribute) {
        if (node.node_type == DomNodeType.ELEMENT_NODE) {
            let i: usize = 0;
            while (i < node.attributes.items.len) {
                try out.push(node.attributes.items[i]);
                i += 1;
            }
        }
        return;
    }

    if (axis == Axis.Namespace) {
        if (node.node_type == DomNodeType.ELEMENT_NODE) {
            let cur: NodeId = context_node;
            while (cur != NULL_NODE) {
                const cn = doc.getNode(cur);
                let i: usize = 0;
                while (i < cn.namespaces.items.len) {
                    try out.pushUnique(cn.namespaces.items[i]);
                    i += 1;
                }
                cur = cn.parent;
            }
        }
        return;
    }

    if (axis == Axis.Ancestor or axis == Axis.AncestorOrSelf) {
        if (axis == Axis.AncestorOrSelf) try out.push(context_node);
        let cur = node.parent;
        while (cur != NULL_NODE) {
            try out.push(cur);
            cur = doc.getNode(cur).parent;
        }
        return;
    }

    if (axis == Axis.Descendant or axis == Axis.DescendantOrSelf) {
        if (axis == Axis.DescendantOrSelf) try out.push(context_node);
        try collectDescendantsRec(doc, context_node, out);
        return;
    }

    if (axis == Axis.FollowingSibling) {
        if (node.node_type == DomNodeType.ATTRIBUTE_NODE or node.node_type == DomNodeType.NAMESPACE_NODE) return;
        if (node.parent == NULL_NODE) return;
        const parent = doc.getNode(node.parent);
        let found = false;
        let i: usize = 0;
        while (i < parent.children.items.len) {
            const cid = parent.children.items[i];
            if (found) try out.push(cid);
            if (cid == context_node) found = true;
            i += 1;
        }
        return;
    }

    if (axis == Axis.PrecedingSibling) {
        if (node.node_type == DomNodeType.ATTRIBUTE_NODE or node.node_type == DomNodeType.NAMESPACE_NODE) return;
        if (node.parent == NULL_NODE) return;
        const parent = doc.getNode(node.parent);
        let idx: usize = 0;
        while (idx < parent.children.items.len and parent.children.items[idx] != context_node) idx += 1;
        // Reverse document order for preceding-sibling axis
        let j = idx;
        while (j > 0) {
            j -= 1;
            try out.push(parent.children.items[j]);
        }
        return;
    }

    if (axis == Axis.Following) {
        // All nodes in document order after context_node, excluding descendants, attributes, and namespaces
        const start_order = node.doc_order;
        let descendants = NodeSet.init(out.alloc);
        defer descendants.deinit();
        try collectDescendantsRec(doc, context_node, &descendants);

        let i: usize = 0;
        while (i < doc.nodes.items.len) {
            const cand = &doc.nodes.items[i];
            if (cand.doc_order > start_order and
                cand.node_type != DomNodeType.ATTRIBUTE_NODE and
                cand.node_type != DomNodeType.NAMESPACE_NODE and
                !descendants.contains(cand.id))
            {
                try out.push(cand.id);
            }
            i += 1;
        }
        out.sortAndDedup(doc);
        return;
    }

    if (axis == Axis.Preceding) {
        // All nodes in reverse document order before context_node, excluding ancestors, attributes, and namespaces
        const start_order = node.doc_order;
        let ancestors = NodeSet.init(out.alloc);
        defer ancestors.deinit();
        let cur = node.parent;
        while (cur != NULL_NODE) {
            try ancestors.push(cur);
            cur = doc.getNode(cur).parent;
        }

        let i: usize = 0;
        while (i < doc.nodes.items.len) {
            const cand = &doc.nodes.items[i];
            if (cand.doc_order < start_order and
                cand.node_type != DomNodeType.ATTRIBUTE_NODE and
                cand.node_type != DomNodeType.NAMESPACE_NODE and
                cand.node_type != DomNodeType.DOCUMENT_NODE and
                !ancestors.contains(cand.id))
            {
                try out.push(cand.id);
            }
            i += 1;
        }
        out.sortAndDedup(doc);
        // Reverse into reverse document order
        let left: usize = 0;
        let right = out.nodes.items.len;
        while (left + 1 < right) {
            right -= 1;
            const tmp = out.nodes.items[left];
            out.nodes.items[left] = out.nodes.items[right];
            out.nodes.items[right] = tmp;
            left += 1;
        }
        return;
    }
}

fn collectDescendantsRec(doc: *const DomDocument, node_id: NodeId, out: *NodeSet): void ! XPathError {
    const n = doc.getNode(node_id);
    let i: usize = 0;
    while (i < n.children.items.len) {
        const cid = n.children.items[i];
        try out.push(cid);
        try collectDescendantsRec(doc, cid, out);
        i += 1;
    }
}

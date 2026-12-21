// Arena-backed DOM Tree, mutation operations (TreeNodeOps), and structural validation.
// Mirrors crates.io/dom_query dom_tree/{tree,ops,validation}.rs.
const std = @import("std");
import { NodeId, NodeKind, Element, NodeData, TreeNode } from "./node_data.cp";

/// Structural validation error kinds for DOM tree invariants.
pub enum ValidationErrorKind: u8 {
    InvalidNodeId,
    BrokenParentLink,
    BrokenSiblingLink,
    BrokenFirstChild,
    BrokenLastChild,
    CycleDetected,
}

pub struct ValidationError {
    kind: ValidationErrorKind,
    node_id: NodeId,
}

/// Arena-allocated DOM tree where NodeId(0) is always the root Document or Fragment node.
pub struct Tree {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(TreeNode),

    pub static fn init(alloc: std.mem.Allocator, root_data: NodeData): !Tree {
        let t = Tree {
            alloc: alloc,
            nodes: .empty,
        };
        errdefer t.deinit();
        try t.nodes.append(alloc, TreeNode.init(NodeId.init(0), root_data));
        return t;
    }

    pub fn deinit(*_) {
        for (*n of _.nodes.items) n.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    pub fn rootId(): NodeId {
        return NodeId.init(0);
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn isValidId(id: NodeId): bool {
        return id.value < _.nodes.items.len;
    }

    pub fn get(id: NodeId): (*const TreeNode)? {
        if (id.value >= _.nodes.items.len) return null;
        const items = _.nodes.items;
        return &items[id.value];
    }

    pub fn getMut(*_, id: NodeId): (*TreeNode)? {
        if (id.value >= _.nodes.items.len) return null;
        return &_.nodes.items[id.value];
    }

    /// Allocate a new detached node in the tree arena and return its NodeId.
    pub fn createNode(*_, data: NodeData): !NodeId {
        const id = NodeId.init(_.nodes.items.len);
        try _.nodes.append(_.alloc, TreeNode.init(id, data));
        return id;
    }

    pub fn createElement(*_, tag_name: []const u8): !NodeId {
        let el = try Element.init(_.alloc, tag_name);
        errdefer el.deinit(_.alloc);
        return try _.createNode(NodeData.elementNode(el));
    }

    pub fn createText(*_, text: []const u8): !NodeId {
        let d = try NodeData.textNode(_.alloc, text);
        errdefer d.deinit(_.alloc);
        return try _.createNode(d);
    }

    pub fn createComment(*_, text: []const u8): !NodeId {
        let d = try NodeData.commentNode(_.alloc, text);
        errdefer d.deinit(_.alloc);
        return try _.createNode(d);
    }

    /// Detach `child_id` from its current parent and sibling links (preserving its own subtree).
    pub fn removeFromParent(*_, child_id: NodeId) {
        if (!_.isValidId(child_id)) return;
        const parent_opt = _.nodes.items[child_id.value].parent;
        const prev_opt = _.nodes.items[child_id.value].prev_sibling;
        const next_opt = _.nodes.items[child_id.value].next_sibling;

        if (prev := prev_opt) {
            _.nodes.items[prev.value].next_sibling = next_opt;
        } else if (parent := parent_opt) {
            _.nodes.items[parent.value].first_child = next_opt;
        }

        if (next := next_opt) {
            _.nodes.items[next.value].prev_sibling = prev_opt;
        } else if (parent := parent_opt) {
            _.nodes.items[parent.value].last_child = prev_opt;
        }

        _.nodes.items[child_id.value].parent = null;
        _.nodes.items[child_id.value].prev_sibling = null;
        _.nodes.items[child_id.value].next_sibling = null;
    }

    /// Append `child_id` as the last child of `parent_id`.
    pub fn appendChild(*_, parent_id: NodeId, child_id: NodeId) {
        if (!_.isValidId(parent_id) || !_.isValidId(child_id)) return;
        if (parent_id.eql(child_id)) return;
        _.removeFromParent(child_id);

        const last_opt = _.nodes.items[parent_id.value].last_child;
        _.nodes.items[child_id.value].parent = parent_id;
        _.nodes.items[child_id.value].prev_sibling = last_opt;
        _.nodes.items[child_id.value].next_sibling = null;

        if (last := last_opt) {
            _.nodes.items[last.value].next_sibling = child_id;
        } else {
            _.nodes.items[parent_id.value].first_child = child_id;
        }
        _.nodes.items[parent_id.value].last_child = child_id;
    }

    /// Prepend `child_id` as the first child of `parent_id`.
    pub fn prependChild(*_, parent_id: NodeId, child_id: NodeId) {
        if (!_.isValidId(parent_id) || !_.isValidId(child_id)) return;
        if (parent_id.eql(child_id)) return;
        _.removeFromParent(child_id);

        const first_opt = _.nodes.items[parent_id.value].first_child;
        _.nodes.items[child_id.value].parent = parent_id;
        _.nodes.items[child_id.value].prev_sibling = null;
        _.nodes.items[child_id.value].next_sibling = first_opt;

        if (first := first_opt) {
            _.nodes.items[first.value].prev_sibling = child_id;
        } else {
            _.nodes.items[parent_id.value].last_child = child_id;
        }
        _.nodes.items[parent_id.value].first_child = child_id;
    }

    /// Insert `new_id` immediately before `ref_id`.
    pub fn insertBefore(*_, ref_id: NodeId, new_id: NodeId) {
        if (!_.isValidId(ref_id) || !_.isValidId(new_id)) return;
        if (ref_id.eql(new_id)) return;
        const parent = _.nodes.items[ref_id.value].parent orelse return;
        _.removeFromParent(new_id);

        const prev_opt = _.nodes.items[ref_id.value].prev_sibling;
        _.nodes.items[new_id.value].parent = parent;
        _.nodes.items[new_id.value].prev_sibling = prev_opt;
        _.nodes.items[new_id.value].next_sibling = ref_id;
        _.nodes.items[ref_id.value].prev_sibling = new_id;

        if (prev := prev_opt) {
            _.nodes.items[prev.value].next_sibling = new_id;
        } else {
            _.nodes.items[parent.value].first_child = new_id;
        }
    }

    /// Insert `new_id` immediately after `ref_id`.
    pub fn insertAfter(*_, ref_id: NodeId, new_id: NodeId) {
        if (!_.isValidId(ref_id) || !_.isValidId(new_id)) return;
        if (ref_id.eql(new_id)) return;
        const parent = _.nodes.items[ref_id.value].parent orelse return;
        _.removeFromParent(new_id);

        const next_opt = _.nodes.items[ref_id.value].next_sibling;
        _.nodes.items[new_id.value].parent = parent;
        _.nodes.items[new_id.value].prev_sibling = ref_id;
        _.nodes.items[new_id.value].next_sibling = next_opt;
        _.nodes.items[ref_id.value].next_sibling = new_id;

        if (next := next_opt) {
            _.nodes.items[next.value].prev_sibling = new_id;
        } else {
            _.nodes.items[parent.value].last_child = new_id;
        }
    }

    /// Remove all direct children of `parent_id`.
    pub fn removeChildren(*_, parent_id: NodeId) {
        if (!_.isValidId(parent_id)) return;
        let cur = _.nodes.items[parent_id.value].first_child;
        while (cid := cur) {
            const next = _.nodes.items[cid.value].next_sibling;
            _.nodes.items[cid.value].parent = null;
            _.nodes.items[cid.value].prev_sibling = null;
            _.nodes.items[cid.value].next_sibling = null;
            cur = next;
        }
        _.nodes.items[parent_id.value].first_child = null;
        _.nodes.items[parent_id.value].last_child = null;
    }

    /// Move all children of `from_id` to the end of `to_id`.
    pub fn reparentChildren(*_, from_id: NodeId, to_id: NodeId) {
        if (!_.isValidId(from_id) || !_.isValidId(to_id)) return;
        if (from_id.eql(to_id)) return;
        let cur = _.nodes.items[from_id.value].first_child;
        while (cid := cur) {
            const next = _.nodes.items[cid.value].next_sibling;
            _.appendChild(to_id, cid);
            cur = next;
        }
    }

    /// Move all children of `from_id` immediately before `ref_id`.
    pub fn reparentChildrenBefore(*_, from_id: NodeId, ref_id: NodeId) {
        if (!_.isValidId(from_id) || !_.isValidId(ref_id)) return;
        let cur = _.nodes.items[from_id.value].first_child;
        while (cid := cur) {
            const next = _.nodes.items[cid.value].next_sibling;
            _.insertBefore(ref_id, cid);
            cur = next;
        }
    }

    /// Replace `target_id` with `replacement_id` in its parent's child list.
    pub fn replaceWith(*_, target_id: NodeId, replacement_id: NodeId) {
        if (!_.isValidId(target_id) || !_.isValidId(replacement_id)) return;
        if (target_id.eql(replacement_id)) return;
        _.insertBefore(target_id, replacement_id);
        _.removeFromParent(target_id);
    }

    /// Promote all children of `target_id` to take `target_id`'s place in its parent, then detach `target_id`.
    pub fn unwrapNode(*_, target_id: NodeId) {
        if (!_.isValidId(target_id)) return;
        if (_.nodes.items[target_id.value].parent == null) return;
        _.reparentChildrenBefore(target_id, target_id);
        _.removeFromParent(target_id);
    }

    /// Strip all descendant elements under `root_id` whose tag name is in `names`, promoting their children.
    pub fn stripElements(*_, root_id: NodeId, names: []const []const u8): !void {
        if (names.len == 0 || !_.isValidId(root_id)) return;
        let to_strip: std.ArrayListUnmanaged(NodeId) = .empty;
        defer to_strip.deinit(_.alloc);

        // Collect descendants in post-order so stripping children before parents works cleanly.
        try _.collectMatchingDescendants(root_id, names, &to_strip);
        for (nid of to_strip.items) {
            _.unwrapNode(nid);
        }
    }

    fn collectMatchingDescendants(*_, parent_id: NodeId, names: []const []const u8, out: *std.ArrayListUnmanaged(NodeId)): !void {
        let cur = _.nodes.items[parent_id.value].first_child;
        while (cid := cur) {
            const next = _.nodes.items[cid.value].next_sibling;
            try _.collectMatchingDescendants(cid, names, out);
            for (nm of names) {
                if (_.nodes.items[cid.value].hasTagName(nm)) {
                    try out.append(_.alloc, cid);
                    break;
                }
            }
            cur = next;
        }
    }

    /// Deep-clone a subtree rooted at `src_id` from `src_tree` into `self`, returning the new root NodeId.
    pub fn cloneSubtreeFrom(*_, src_tree: *const Tree, src_id: NodeId): !NodeId {
        const src_node = src_tree.get(src_id) orelse return error.InvalidNodeId;
        let cloned_data = try src_node.data.clone(_.alloc);
        errdefer cloned_data.deinit(_.alloc);
        const new_id = try _.createNode(cloned_data);

        let cur = src_node.first_child;
        while (cid := cur) {
            const child_clone = try _.cloneSubtreeFrom(src_tree, cid);
            _.appendChild(new_id, child_clone);
            const cnode = src_tree.get(cid) orelse break;
            cur = cnode.next_sibling;
        }
        return new_id;
    }

    /// Append text to `parent_id`, coalescing with the previous child if it is already a Text node.
    pub fn appendTextCoalesced(*_, parent_id: NodeId, text: []const u8): !NodeId {
        if (text.len == 0) return try _.createText("");
        if (last := _.nodes.items[parent_id.value].last_child) {
            if (_.nodes.items[last.value].data.kind == NodeKind.Text) {
                const old = _.nodes.items[last.value].data.text;
                let combined = try unsafe { _.alloc.alloc(u8, old.len + text.len) };
                @memcpy(combined[0..old.len], old);
                @memcpy(combined[old.len..], text);
                if (old.len > 0) unsafe { _.alloc.free(old); }
                _.nodes.items[last.value].data.text = combined;
                return last;
            }
        }
        const tid = try _.createText(text);
        _.appendChild(parent_id, tid);
        return tid;
    }

    /// Find the `<html>` element directly under root (or first element child of root).
    pub fn htmlRootId(): NodeId? {
        const root = _.get(NodeId.init(0)) orelse return null;
        let cur = root.first_child;
        while (cid := cur) {
            const n = _.get(cid) orelse break;
            if (n.hasTagName("html")) return cid;
            cur = n.next_sibling;
        }
        cur = root.first_child;
        while (cid := cur) {
            const n = _.get(cid) orelse break;
            if (n.isElement()) return cid;
            cur = n.next_sibling;
        }
        return null;
    }

    /// Validate structural integrity of all parent/child/sibling links in the tree.
    pub fn validate(): ValidationError? {
        const n_nodes = _.nodes.items.len;
        let i: usize = 0;
        while (i < n_nodes) {
            const node = &_.nodes.items[i];
            if (fc := node.first_child) {
                if (fc.value >= n_nodes) return ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: node.id };
                if (_.nodes.items[fc.value].prev_sibling != null) {
                    return ValidationError { kind: ValidationErrorKind.BrokenFirstChild, node_id: fc };
                }
            }
            if (lc := node.last_child) {
                if (lc.value >= n_nodes) return ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: node.id };
                if (_.nodes.items[lc.value].next_sibling != null) {
                    return ValidationError { kind: ValidationErrorKind.BrokenLastChild, node_id: lc };
                }
            }
            if (p := node.parent) {
                if (p.value >= n_nodes) return ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: node.id };
                if (p.eql(node.id)) return ValidationError { kind: ValidationErrorKind.CycleDetected, node_id: node.id };
            }
            if (ns := node.next_sibling) {
                if (ns.value >= n_nodes) return ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: node.id };
                const back = _.nodes.items[ns.value].prev_sibling orelse return ValidationError { kind: ValidationErrorKind.BrokenSiblingLink, node_id: ns };
                if (!back.eql(node.id)) return ValidationError { kind: ValidationErrorKind.BrokenSiblingLink, node_id: ns };
            }
            i += 1;
        }
        return null;
    }
}

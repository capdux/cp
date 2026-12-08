// DOM Tree traversal utilities: ancestors, children, siblings, descendants, and depth queries.
// Mirrors crates.io/dom_query dom_tree/traversal.rs and node/iters.rs.
const std = @import("std");
import { NodeId, NodeKind, TreeNode } from "./node_data.cp";
import { Tree } from "./tree.cp";

/// Return the parent NodeId of `id`, if any.
pub fn parentOf(tree: *const Tree, id: NodeId): NodeId? {
    const n = tree.get(id) orelse return null;
    return n.parent;
}

/// Return the parent element NodeId of `id` (skipping Document/Fragment roots).
pub fn parentElementOf(tree: *const Tree, id: NodeId): NodeId? {
    const p = parentOf(tree, id) orelse return null;
    const pn = tree.get(p) orelse return null;
    if (pn.isElement()) return p;
    return null;
}

/// Return the first child element of `id`.
pub fn firstElementChild(tree: *const Tree, id: NodeId): NodeId? {
    const n = tree.get(id) orelse return null;
    let cur = n.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse return null;
        if (cn.isElement()) return cid;
        cur = cn.next_sibling;
    }
    return null;
}

/// Return the last child element of `id`.
pub fn lastElementChild(tree: *const Tree, id: NodeId): NodeId? {
    const n = tree.get(id) orelse return null;
    let cur = n.last_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse return null;
        if (cn.isElement()) return cid;
        cur = cn.prev_sibling;
    }
    return null;
}

/// Return the previous sibling element of `id`.
pub fn prevElementSibling(tree: *const Tree, id: NodeId): NodeId? {
    const n = tree.get(id) orelse return null;
    let cur = n.prev_sibling;
    while (sid := cur) {
        const sn = tree.get(sid) orelse return null;
        if (sn.isElement()) return sid;
        cur = sn.prev_sibling;
    }
    return null;
}

/// Return the next sibling element of `id`.
pub fn nextElementSibling(tree: *const Tree, id: NodeId): NodeId? {
    const n = tree.get(id) orelse return null;
    let cur = n.next_sibling;
    while (sid := cur) {
        const sn = tree.get(sid) orelse return null;
        if (sn.isElement()) return sid;
        cur = sn.next_sibling;
    }
    return null;
}

/// Collect all ancestor NodeIds of `id` from immediate parent up to root.
pub fn collectAncestors(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, max_depth: usize?): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    let cur = parentOf(tree, id);
    while (pid := cur) {
        if (md := max_depth) {
            if (out.items.len >= md) break;
        }
        try out.append(alloc, pid);
        cur = parentOf(tree, pid);
    }
    return out;
}

/// Collect all direct child NodeIds of `id` (optionally elements only).
pub fn collectChildren(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    const n = tree.get(id) orelse return out;
    let cur = n.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        if (!elements_only || cn.isElement()) {
            try out.append(alloc, cid);
        }
        cur = cn.next_sibling;
    }
    return out;
}

/// Collect all descendant NodeIds of `root_id` in pre-order (excluding `root_id` itself).
pub fn collectDescendants(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);

    let stack: std.ArrayListUnmanaged(NodeId) = .empty;
    defer stack.deinit(alloc);

    const root = tree.get(root_id) orelse return out;
    // Push direct children in reverse order so popping visits in document pre-order.
    let child = root.last_child;
    while (cid := child) {
        try stack.append(alloc, cid);
        const cn = tree.get(cid) orelse break;
        child = cn.prev_sibling;
    }

    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        const node = tree.get(cur) orelse continue;
        if (!elements_only || node.isElement()) {
            try out.append(alloc, cur);
        }
        let ch = node.last_child;
        while (cid := ch) {
            try stack.append(alloc, cid);
            const cn = tree.get(cid) orelse break;
            ch = cn.prev_sibling;
        }
    }
    return out;
}

/// Collect all preceding sibling NodeIds (closest first).
pub fn collectPrevSiblings(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    const n = tree.get(id) orelse return out;
    let cur = n.prev_sibling;
    while (sid := cur) {
        const sn = tree.get(sid) orelse break;
        if (!elements_only || sn.isElement()) try out.append(alloc, sid);
        cur = sn.prev_sibling;
    }
    return out;
}

/// Collect all following sibling NodeIds (closest first).
pub fn collectNextSiblings(alloc: std.mem.Allocator, tree: *const Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    const n = tree.get(id) orelse return out;
    let cur = n.next_sibling;
    while (sid := cur) {
        const sn = tree.get(sid) orelse break;
        if (!elements_only || sn.isElement()) try out.append(alloc, sid);
        cur = sn.next_sibling;
    }
    return out;
}

/// Count 1-based element position among parent's element children (used for `:nth-child`).
pub fn elementIndexFromStart(tree: *const Tree, id: NodeId): usize {
    let idx: usize = 1;
    let cur = prevElementSibling(tree, id);
    while (sid := cur) {
        idx += 1;
        cur = prevElementSibling(tree, sid);
    }
    return idx;
}

/// Count 1-based element position from the end among parent's element children (used for `:nth-last-child`).
pub fn elementIndexFromEnd(tree: *const Tree, id: NodeId): usize {
    let idx: usize = 1;
    let cur = nextElementSibling(tree, id);
    while (sid := cur) {
        idx += 1;
        cur = nextElementSibling(tree, sid);
    }
    return idx;
}

/// Count 1-based position among preceding element siblings with the same tag name (used for `:nth-of-type`).
pub fn elementIndexOfTypeFromStart(tree: *const Tree, id: NodeId): usize {
    const node = tree.get(id) orelse return 1;
    const tag = node.tagName() orelse return 1;
    let idx: usize = 1;
    let cur = prevElementSibling(tree, id);
    while (sid := cur) {
        const sn = tree.get(sid) orelse break;
        if (sn.hasTagName(tag)) idx += 1;
        cur = prevElementSibling(tree, sid);
    }
    return idx;
}

/// Count 1-based position from the end among following element siblings with the same tag name.
pub fn elementIndexOfTypeFromEnd(tree: *const Tree, id: NodeId): usize {
    const node = tree.get(id) orelse return 1;
    const tag = node.tagName() orelse return 1;
    let idx: usize = 1;
    let cur = nextElementSibling(tree, id);
    while (sid := cur) {
        const sn = tree.get(sid) orelse break;
        if (sn.hasTagName(tag)) idx += 1;
        cur = nextElementSibling(tree, sid);
    }
    return idx;
}

/// Returns true if `node_id` is a descendant of `ancestor_id`.
pub fn isDescendantOf(tree: *const Tree, node_id: NodeId, ancestor_id: NodeId): bool {
    let cur = parentOf(tree, node_id);
    while (pid := cur) {
        if (pid.eql(ancestor_id)) return true;
        cur = parentOf(tree, pid);
    }
    return false;
}

/// Returns true if `node_id` has no child elements and no non-empty text children (CSS `:empty`).
pub fn isEmptyNode(tree: *const Tree, node_id: NodeId): bool {
    const node = tree.get(node_id) orelse return true;
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        if (cn.isElement()) return false;
        if (cn.isText() && cn.data.text.len > 0) return false;
        cur = cn.next_sibling;
    }
    return true;
}

/// Compute depth of `node_id` from root (root has depth 0).
pub fn nodeDepth(tree: *const Tree, node_id: NodeId): usize {
    let depth: usize = 0;
    let cur = parentOf(tree, node_id);
    while (pid := cur) {
        depth += 1;
        cur = parentOf(tree, pid);
    }
    return depth;
}

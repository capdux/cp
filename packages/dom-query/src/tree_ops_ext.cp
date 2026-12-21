// Extended DOM tree operations, normalization, deep equality, statistics, and full validator.
// Mirrors crates.io/dom_query dom_tree/{ops,validation,helpers}.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { isHtmlWhitespace, containsWhitespaceToken } from "./entities.cp";
import { NodeId, NodeKind, TreeNode } from "./node_data.cp";
import { Tree, ValidationError, ValidationErrorKind } from "./tree.cp";
import { collectDescendants, nodeDepth } from "./traversal.cp";
import { parseHtmlFragment } from "./html_parser.cp";

/// Summary statistics of a DOM tree or subtree.
pub struct TreeStats {
    total_nodes: usize,
    element_count: usize,
    text_count: usize,
    comment_count: usize,
    max_depth: usize,
    total_text_bytes: usize,
    total_attrs: usize,

    pub static fn zero(): TreeStats {
        return TreeStats {
            total_nodes: 0,
            element_count: 0,
            text_count: 0,
            comment_count: 0,
            max_depth: 0,
            total_text_bytes: 0,
            total_attrs: 0,
        };
    }
}

/// Compute structural statistics for the subtree rooted at `root_id`.
pub fn computeTreeStats(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !TreeStats {
    let stats = TreeStats.zero();
    let desc = try collectDescendants(alloc, tree, root_id, false);
    defer desc.deinit(alloc);

    const base_depth = nodeDepth(tree, root_id);
    for (nid of desc.items) {
        const node = tree.get(nid) orelse continue;
        stats.total_nodes += 1;
        const rel_depth = nodeDepth(tree, nid) - base_depth;
        if (rel_depth > stats.max_depth) stats.max_depth = rel_depth;

        switch (node.data.kind) {
            NodeKind.Element => {
                stats.element_count += 1;
                if (el := node.data.element) {
                    stats.total_attrs += el.attrs.items.len;
                }
            },
            NodeKind.Text => {
                stats.text_count += 1;
                stats.total_text_bytes += node.data.text.len;
            },
            NodeKind.Comment => {
                stats.comment_count += 1;
            },
            else => {},
        }
    }
    return stats;
}

/// Detailed validation report returned by `validateTreeFull`.
pub struct ValidationReport {
    ok: bool,
    reachable_nodes: usize,
    orphan_nodes: usize,
    duplicate_ids: usize,
    first_error: ValidationError?,
}

/// Perform full reachability, cycle, bidirectional link, and duplicate-ID validation on `tree`.
pub fn validateTreeFull(alloc: std.mem.Allocator, tree: *const Tree): !ValidationReport {
    if (err := tree.validate()) {
        return ValidationReport {
            ok: false,
            reachable_nodes: 0,
            orphan_nodes: 0,
            duplicate_ids: 0,
            first_error: err,
        };
    }

    const total = tree.nodeCount();
    let visited = try unsafe { alloc.alloc(bool, total) };
    defer { unsafe { alloc.free(visited); } }
    @memset(visited, false);

    let stack = ManagedVec<NodeId>.init(alloc);
    try stack.push(tree.rootId());

    let seen_ids: std.StringHashMapUnmanaged(u8) = .empty;
    defer seen_ids.deinit(alloc);
    let dup_ids: usize = 0;
    let reachable: usize = 0;

    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        if (cur.value >= total) {
            return ValidationReport {
                ok: false,
                reachable_nodes: reachable,
                orphan_nodes: 0,
                duplicate_ids: dup_ids,
                first_error: ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: cur },
            };
        }
        if (visited[cur.value]) {
            return ValidationReport {
                ok: false,
                reachable_nodes: reachable,
                orphan_nodes: 0,
                duplicate_ids: dup_ids,
                first_error: ValidationError { kind: ValidationErrorKind.CycleDetected, node_id: cur },
            };
        }
        visited[cur.value] = true;
        reachable += 1;

        const node = tree.get(cur) orelse continue;
        if (id_val := node.getAttr("id")) {
            if (id_val.len > 0) {
                if (seen_ids.contains(id_val)) {
                    dup_ids += 1;
                } else {
                    try seen_ids.put(alloc, id_val, 1);
                }
            }
        }

        // Verify all children point back to `cur` as parent
        let child = node.first_child;
        let prev: NodeId? = null;
        while (cid := child) {
            const cn = tree.get(cid) orelse {
                return ValidationReport {
                    ok: false,
                    reachable_nodes: reachable,
                    orphan_nodes: 0,
                    duplicate_ids: dup_ids,
                    first_error: ValidationError { kind: ValidationErrorKind.InvalidNodeId, node_id: cid },
                };
            };
            const p = cn.parent orelse {
                return ValidationReport {
                    ok: false,
                    reachable_nodes: reachable,
                    orphan_nodes: 0,
                    duplicate_ids: dup_ids,
                    first_error: ValidationError { kind: ValidationErrorKind.BrokenParentLink, node_id: cid },
                };
            };
            if (!p.eql(cur)) {
                return ValidationReport {
                    ok: false,
                    reachable_nodes: reachable,
                    orphan_nodes: 0,
                    duplicate_ids: dup_ids,
                    first_error: ValidationError { kind: ValidationErrorKind.BrokenParentLink, node_id: cid },
                };
            }
            if (pr := prev) {
                const back = cn.prev_sibling orelse {
                    return ValidationReport {
                        ok: false,
                        reachable_nodes: reachable,
                        orphan_nodes: 0,
                        duplicate_ids: dup_ids,
                        first_error: ValidationError { kind: ValidationErrorKind.BrokenSiblingLink, node_id: cid },
                    };
                };
                if (!back.eql(pr)) {
                    return ValidationReport {
                        ok: false,
                        reachable_nodes: reachable,
                        orphan_nodes: 0,
                        duplicate_ids: dup_ids,
                        first_error: ValidationError { kind: ValidationErrorKind.BrokenSiblingLink, node_id: cid },
                    };
                }
            }
            try stack.push(cid);
            prev = cid;
            child = cn.next_sibling;
        }
    }

    const orphans = if (total >= reachable) total - reachable else 0;
    return ValidationReport {
        ok: true,
        reachable_nodes: reachable,
        orphan_nodes: orphans,
        duplicate_ids: dup_ids,
        first_error: null,
    };
}

/// Merge consecutive sibling Text nodes across the subtree rooted at `root_id` (DOM `Node.normalize()`).
pub fn normalizeTextNodes(tree: *Tree, root_id: NodeId): !usize {
    let merged: usize = 0;
    const node = tree.get(root_id) orelse return 0;
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        const next = cn.next_sibling;
        if (cn.isText()) {
            if (nid := next) {
                const nn = tree.get(nid) orelse break;
                if (nn.isText()) {
                    const t1 = cn.data.text;
                    const t2 = nn.data.text;
                    let comb = try unsafe { tree.alloc.alloc(u8, t1.len + t2.len) };
                    @memcpy(comb[0..t1.len], t1);
                    @memcpy(comb[t1.len..], t2);
                    if (t1.len > 0) unsafe { tree.alloc.free(t1); }
                    tree.nodes.items[cid.value].data.text = comb;
                    tree.removeFromParent(nid);
                    merged += 1;
                    continue;
                }
            }
        } else if (cn.isElement()) {
            merged += try normalizeTextNodes(tree, cid);
        }
        cur = next;
    }
    return merged;
}

/// Remove all Comment nodes from the subtree rooted at `root_id`.
pub fn removeComments(tree: *Tree, root_id: NodeId): usize {
    let removed: usize = 0;
    const node = tree.get(root_id) orelse return 0;
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        const next = cn.next_sibling;
        if (cn.isComment()) {
            tree.removeFromParent(cid);
            removed += 1;
        } else {
            removed += removeComments(tree, cid);
        }
        cur = next;
    }
    return removed;
}

/// Remove whitespace-only Text nodes from the subtree rooted at `root_id` (preserving `<pre>` / `<code>`).
pub fn removeWhitespaceNodes(tree: *Tree, root_id: NodeId): usize {
    let removed: usize = 0;
    const node = tree.get(root_id) orelse return 0;
    if (node.hasTagName("pre") || node.hasTagName("code") || node.hasTagName("textarea")) return 0;

    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        const next = cn.next_sibling;
        if (cn.isText()) {
            let all_ws = true;
            for (c of cn.data.text) {
                if (!isHtmlWhitespace(c)) {
                    all_ws = false;
                    break;
                }
            }
            if (all_ws) {
                tree.removeFromParent(cid);
                removed += 1;
            }
        } else if (cn.isElement()) {
            removed += removeWhitespaceNodes(tree, cid);
        }
        cur = next;
    }
    return removed;
}

/// Wrap `target_id` inside a newly created wrapper element (e.g. `wrapNode(tree, id, "div")`).
pub fn wrapNode(tree: *Tree, target_id: NodeId, wrapper_tag: []const u8): !NodeId {
    const wrap_id = try tree.createElement(wrapper_tag);
    tree.insertBefore(target_id, wrap_id);
    tree.appendChild(wrap_id, target_id);
    return wrap_id;
}

/// Wrap all children of `target_id` inside a newly created wrapper element.
pub fn wrapInner(tree: *Tree, target_id: NodeId, wrapper_tag: []const u8): !NodeId {
    const wrap_id = try tree.createElement(wrapper_tag);
    tree.reparentChildren(target_id, wrap_id);
    tree.appendChild(target_id, wrap_id);
    return wrap_id;
}

/// Wrap `target_id` inside the first element of `wrapper_html`.
pub fn wrapWithHtml(tree: *Tree, target_id: NodeId, wrapper_html: []const u8): !NodeId? {
    let frag = try parseHtmlFragment(tree.alloc, wrapper_html);
    defer frag.deinit();
    const root = frag.get(frag.rootId()) orelse return null;
    let cur = root.first_child;
    while (cid := cur) {
        const cn = frag.get(cid) orelse break;
        if (cn.isElement()) {
            const cloned = try tree.cloneSubtreeFrom(&frag, cid);
            tree.insertBefore(target_id, cloned);
            // Insert target inside the deepest first element child of wrapper
            let dest = cloned;
            while (true) {
                const dn = tree.get(dest) orelse break;
                const fc = dn.first_child orelse break;
                const fcn = tree.get(fc) orelse break;
                if (fcn.isElement()) {
                    dest = fc;
                } else {
                    break;
                }
            }
            tree.appendChild(dest, target_id);
            return cloned;
        }
        cur = cn.next_sibling;
    }
    return null;
}

/// Deep structural equality check between two subtrees (comparing node kinds, tag names, attrs, text, and children).
pub fn deepEqualSubtrees(tree_a: *const Tree, id_a: NodeId, tree_b: *const Tree, id_b: NodeId): bool {
    const a = tree_a.get(id_a) orelse return false;
    const b = tree_b.get(id_b) orelse return false;
    if (a.data.kind != b.data.kind) return false;

    switch (a.data.kind) {
        NodeKind.Text, NodeKind.Comment => {
            if (!std.mem.eql(u8, a.data.text, b.data.text)) return false;
        },
        NodeKind.Element => {
            const ea = a.data.element orelse return false;
            const eb = b.data.element orelse return false;
            if (!std.mem.eql(u8, ea.name, eb.name)) return false;
            if (ea.attrs.items.len != eb.attrs.items.len) return false;
            let i: usize = 0;
            while (i < ea.attrs.items.len) {
                const attr_a = &ea.attrs.items[i];
                const val_b = eb.getAttr(attr_a.name) orelse return false;
                if (!std.mem.eql(u8, attr_a.value, val_b)) return false;
                i += 1;
            }
        },
        else => {},
    }

    let ca = a.first_child;
    let cb = b.first_child;
    while (true) {
        if (ca == null && cb == null) return true;
        if (ca == null || cb == null) return false;
        const ida = ca.?;
        const idb = cb.?;
        if (!deepEqualSubtrees(tree_a, ida, tree_b, idb)) return false;
        ca = tree_a.get(ida).?.next_sibling;
        cb = tree_b.get(idb).?.next_sibling;
    }
}

/// Find the first element in `tree` under `root_id` with exact `id` attribute equal to `target_id`.
pub fn findElementById(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, target_id: []const u8): !NodeId? {
    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (got := n.getAttr("id")) {
            if (std.mem.eql(u8, got, target_id)) return nid;
        }
    }
    return null;
}

/// Find all elements under `root_id` matching tag name `tag` (case-insensitive).
pub fn findElementsByTag(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, tag: []const u8): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (n.hasTagName(tag)) try out.append(alloc, nid);
    }
    return out;
}

/// Find all elements under `root_id` that contain `class_name` in their `class` attribute.
pub fn findElementsByClass(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId, class_name: []const u8): !std.ArrayListUnmanaged(NodeId) {
    let out: std.ArrayListUnmanaged(NodeId) = .empty;
    errdefer out.deinit(alloc);
    let desc = try collectDescendants(alloc, tree, root_id, true);
    defer desc.deinit(alloc);
    for (nid of desc.items) {
        const n = tree.get(nid) orelse continue;
        if (cls := n.getAttr("class")) {
            if (containsWhitespaceToken(cls, class_name, false)) try out.append(alloc, nid);
        }
    }
    return out;
}

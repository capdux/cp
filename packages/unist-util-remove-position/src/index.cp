// Source: npm/unist-util-remove-position@5.0.0 (https://github.com/syntax-tree/unist-util-remove-position, MIT) | Upstream LOC: 47 -> CP LOC: 150 (319%)
const std = @import("std");

/// Sentinel index indicating no parent, child, or sibling node in a `UnistTree`.
pub const UNIST_NONE: u32 = 0xFFFFFFFF;

/// A single place in a source file (1-indexed line and column, optional 0-indexed byte offset).
pub struct Point {
    /// 1-indexed line number in the source file.
    pub line: usize,
    /// 1-indexed column number in the source file.
    pub column: usize,
    /// Optional 0-indexed byte offset in the source file.
    pub offset: usize?,
}

/// Location of a node in a source file between `start` and `end` points.
pub struct Position {
    /// Start point of the node.
    pub start: Point,
    /// End point of the node.
    pub end: Point,
}

/// Configuration options for `removePosition`.
pub struct Options {
    /// Whether to forcefully strip (`delete`) `position` metadata instead of merely
    /// marking it cleared (`undefined`). Defaults to `false`.
    pub force: bool = false,
}

/// A unist syntax tree node with optional positional information.
pub struct UnistNode {
    /// Node type discriminator (e.g., `"root"`, `"paragraph"`, `"text"`).
    pub kind: string,
    /// Optional literal value for leaf nodes.
    pub value: string,
    /// Positional information in source file, or `null` when absent/removed.
    pub position: Position?,
    /// Tracks whether the `position` property slot still exists on the node
    /// (`false` when removed with `{ force: true }`, `true` when set to `undefined`/`null`
    /// with `{ force: false }`).
    pub has_position_key: bool,
    /// Arena index of parent node, or `UNIST_NONE` for root.
    pub parent: u32,
    /// Arena index of first child node, or `UNIST_NONE`.
    pub first_child: u32,
    /// Arena index of next sibling node, or `UNIST_NONE`.
    pub next_sibling: u32,
}

/// Arena-backed unist syntax tree supporting arbitrary depth without recursion overflow.
pub struct UnistTree {
    pub alloc: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(UnistNode),

    /// Creates an empty `UnistTree`.
    pub static fn init(alloc: std.mem.Allocator): UnistTree {
        return UnistTree {
            alloc: alloc,
            nodes: std.ArrayListUnmanaged(UnistNode).empty,
        };
    }

    /// Frees the underlying node storage.
    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
    }

    /// Adds a node under `parent_idx` (`UNIST_NONE` for root) with optional `position`.
    /// Returns the new node index.
    pub fn addNode(*_, kind: string, value: string, parent_idx: u32, position: Position?): !u32 {
        const idx = @as(u32, @intCast(_.nodes.items.len));
        const has_key = position != null;
        try _.nodes.append(_.alloc, UnistNode {
            kind: kind,
            value: value,
            position: position,
            has_position_key: has_key,
            parent: parent_idx,
            first_child: UNIST_NONE,
            next_sibling: UNIST_NONE,
        });

        if (parent_idx != UNIST_NONE && @as(usize, @intCast(parent_idx)) < _.nodes.items.len) {
            const p = @as(usize, @intCast(parent_idx));
            if (_.nodes.items[p].first_child == UNIST_NONE) {
                _.nodes.items[p].first_child = idx;
            } else {
                let cur = _.nodes.items[p].first_child;
                while (_.nodes.items[@as(usize, @intCast(cur))].next_sibling != UNIST_NONE) {
                    cur = _.nodes.items[@as(usize, @intCast(cur))].next_sibling;
                }
                _.nodes.items[@as(usize, @intCast(cur))].next_sibling = idx;
            }
        }
        return idx;
    }
}

/// Remove the `position` field from a single `UnistNode`.
/// When `options.force` is `true`, mirrors JS `delete node.position` (`has_position_key = false`).
/// When `options.force` is `false`, mirrors JS `node.position = undefined` (`position = null`).
pub fn removeNodePosition(node: *UnistNode, options: Options?) {
    const config = options orelse Options {};
    if (config.force) {
        node.position = null;
        node.has_position_key = false;
    } else {
        node.position = null;
        node.has_position_key = true;
    }
}

/// Remove the `position` field from all nodes in a unist `tree` starting at `root_idx`.
/// Mirrors `unist-util-remove-position` `removePosition(tree, options)`.
pub fn removePositionAt(tree: *UnistTree, root_idx: u32, options: Options?): !void {
    if (@as(usize, @intCast(root_idx)) >= tree.nodes.items.len) {
        return;
    }

    let stack = std.ArrayListUnmanaged(u32).empty;
    defer stack.deinit(tree.alloc);
    try stack.append(tree.alloc, root_idx);

    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        const cur_idx = @as(usize, @intCast(cur));
        removeNodePosition(&tree.nodes.items[cur_idx], options);

        // Push children onto stack for full tree traversal (matches unist-util-visit)
        let ch = tree.nodes.items[cur_idx].first_child;
        while (ch != UNIST_NONE && @as(usize, @intCast(ch)) < tree.nodes.items.len) {
            try stack.append(tree.alloc, ch);
            ch = tree.nodes.items[@as(usize, @intCast(ch))].next_sibling;
        }
    }
}

/// Remove the `position` field from a unist `tree` (rooted at index `0`).
///
/// Ported 1:1 from `unist-util-remove-position@5.0.0`.
/// - `tree`: Tree to clean.
/// - `options`: Configuration (default: `{ force: false }`).
pub fn removePosition(tree: *UnistTree, options: Options?): !void {
    if (tree.nodes.items.len == 0) {
        return;
    }
    try removePositionAt(tree, 0, options);
}

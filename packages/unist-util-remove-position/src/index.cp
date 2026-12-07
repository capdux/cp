// Source: npm/unist-util-remove-position@5.0.0 (https://github.com/syntax-tree/unist-util-remove-position, MIT) | Upstream LOC: 47 -> CP LOC: 52 (110.6%)
const std = @import("std");
pub const UNIST_NONE: u32 = 0xFFFFFFFF;
pub struct Point { pub line: usize, pub column: usize, pub offset: usize? }
pub struct Position { pub start: Point, pub end: Point }
pub struct Options { pub force: bool = false }
pub struct UnistNode {
    pub kind: string, pub value: string,
    pub position: Position?, pub has_position_key: bool,
    pub parent: u32, pub first_child: u32, pub next_sibling: u32,
}
pub struct UnistTree {
    pub alloc: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(UnistNode),
    pub static fn init(alloc: std.mem.Allocator): UnistTree { return UnistTree { alloc: alloc, nodes: std.ArrayListUnmanaged(UnistNode).empty }; }
    pub fn deinit(*_) { _.nodes.deinit(_.alloc); }
    pub fn addNode(*_, kind: string, value: string, parent_idx: u32, position: Position?): !u32 {
        const idx = @as(u32, @intCast(_.nodes.items.len));
        try _.nodes.append(_.alloc, UnistNode { kind: kind, value: value, position: position, has_position_key: position != null, parent: parent_idx, first_child: UNIST_NONE, next_sibling: UNIST_NONE });
        if (parent_idx != UNIST_NONE && @as(usize, @intCast(parent_idx)) < _.nodes.items.len) {
            const p = @as(usize, @intCast(parent_idx));
            if (_.nodes.items[p].first_child == UNIST_NONE) { _.nodes.items[p].first_child = idx; } else {
                let cur = _.nodes.items[p].first_child;
                while (_.nodes.items[@as(usize, @intCast(cur))].next_sibling != UNIST_NONE) cur = _.nodes.items[@as(usize, @intCast(cur))].next_sibling;
                _.nodes.items[@as(usize, @intCast(cur))].next_sibling = idx;
            }
        }
        return idx;
    }
}
pub fn removeNodePosition(node: *UnistNode, options: Options?) {
    node.position = null;
    node.has_position_key = !(options orelse Options {}).force;
}
pub fn removePositionAt(tree: *UnistTree, root_idx: u32, options: Options?): !void {
    if (@as(usize, @intCast(root_idx)) >= tree.nodes.items.len) return;
    let stack = std.ArrayListUnmanaged(u32).empty;
    defer stack.deinit(tree.alloc);
    try stack.append(tree.alloc, root_idx);
    while (stack.items.len > 0) {
        const cur_idx = @as(usize, @intCast(stack.pop().?));
        removeNodePosition(&tree.nodes.items[cur_idx], options);
        let ch = tree.nodes.items[cur_idx].first_child;
        while (ch != UNIST_NONE && @as(usize, @intCast(ch)) < tree.nodes.items.len) {
            try stack.append(tree.alloc, ch);
            ch = tree.nodes.items[@as(usize, @intCast(ch))].next_sibling;
        }
    }
}
pub fn removePosition(tree: *UnistTree, options: Options?): !void {
    if (tree.nodes.items.len > 0) try removePositionAt(tree, 0, options);
}

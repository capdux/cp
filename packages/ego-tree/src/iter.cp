// Linear-time iterators over `ego-tree` nodes, values, axes, children, edges, and descendants.
const std = @import("std");

/// Double-ended iterator over immutable node values in insert order.
pub fn Values(comptime T: type, comptime NodeT: type): type {
    return struct {
        pub slice: []const NodeT;
        pub front: usize;
        pub back: usize;

        pub static fn init(slice: []const NodeT): @This() {
            return .{
                .slice = slice,
                .front = 0,
                .back = slice.len,
            };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn next(*_): (*const T)? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return &_.slice[idx].value;
        }

        pub fn nextBack(*_): (*const T)? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return &_.slice[_.back].value;
        }
    };
}

/// Double-ended mutable iterator over node values in insert order.
pub fn ValuesMut(comptime T: type, comptime NodeT: type): type {
    return struct {
        pub slice: []NodeT;
        pub front: usize;
        pub back: usize;

        pub static fn init(slice: []NodeT): @This() {
            return .{
                .slice = slice,
                .front = 0,
                .back = slice.len,
            };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn next(*_): (*T)? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return &_.slice[idx].value;
        }

        pub fn nextBack(*_): (*T)? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return &_.slice[_.back].value;
        }
    };
}

/// Double-ended iterator over `NodeRef`s in insert order.
pub fn Nodes(comptime TreeT: type, comptime NodeRefT: type, comptime NodeIdT: type): type {
    return struct {
        pub tree: *const TreeT;
        pub front: usize;
        pub back: usize;

        pub static fn init(tree: *const TreeT, count: usize): @This() {
            return .{
                .tree = tree,
                .front = 0,
                .back = count,
            };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn next(*_): NodeRefT? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return _.tree.getUnchecked(NodeIdT.fromIndex(idx));
        }

        pub fn nextBack(*_): NodeRefT? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return _.tree.getUnchecked(NodeIdT.fromIndex(_.back));
        }
    };
}

/// Iterator over ancestors of a node (walking `parent`).
pub fn Ancestors(comptime NodeRefT: type): type {
    return struct {
        pub current: NodeRefT?;

        pub static fn init(start: NodeRefT?): @This() {
            return .{ .current = start };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const node = _.current orelse return null;
            _.current = node.parent();
            return node;
        }
    };
}

/// Iterator over previous siblings of a node (walking `prevSibling`).
pub fn PrevSiblings(comptime NodeRefT: type): type {
    return struct {
        pub current: NodeRefT?;

        pub static fn init(start: NodeRefT?): @This() {
            return .{ .current = start };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const node = _.current orelse return null;
            _.current = node.prevSibling();
            return node;
        }
    };
}

/// Iterator over next siblings of a node (walking `nextSibling`).
pub fn NextSiblings(comptime NodeRefT: type): type {
    return struct {
        pub current: NodeRefT?;

        pub static fn init(start: NodeRefT?): @This() {
            return .{ .current = start };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const node = _.current orelse return null;
            _.current = node.nextSibling();
            return node;
        }
    };
}

/// Iterator over chained first children (walking `firstChild`).
pub fn FirstChildren(comptime NodeRefT: type): type {
    return struct {
        pub current: NodeRefT?;

        pub static fn init(start: NodeRefT?): @This() {
            return .{ .current = start };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const node = _.current orelse return null;
            _.current = node.firstChild();
            return node;
        }
    };
}

/// Iterator over chained last children (walking `lastChild`).
pub fn LastChildren(comptime NodeRefT: type): type {
    return struct {
        pub current: NodeRefT?;

        pub static fn init(start: NodeRefT?): @This() {
            return .{ .current = start };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const node = _.current orelse return null;
            _.current = node.lastChild();
            return node;
        }
    };
}

/// Double-ended iterator over direct children of a node.
pub fn Children(comptime NodeRefT: type): type {
    return struct {
        pub front: NodeRefT?;
        pub back: NodeRefT?;

        pub static fn init(first: NodeRefT?, last: NodeRefT?): @This() {
            return .{
                .front = first,
                .back = last,
            };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): NodeRefT? {
            const f = _.front orelse return null;
            if (b := _.back) {
                if (f.eql(b)) {
                    _.front = null;
                    _.back = null;
                    return f;
                }
            }
            _.front = f.nextSibling();
            return f;
        }

        pub fn nextBack(*_): NodeRefT? {
            const b = _.back orelse return null;
            if (f := _.front) {
                if (b.eql(f)) {
                    _.back = null;
                    _.front = null;
                    return b;
                }
            }
            _.back = b.prevSibling();
            return b;
        }
    };
}

/// Open or close edge emitted during depth-first subtree traversal.
pub fn Edge(comptime NodeRefT: type): type {
    return union(enum) {
        open: NodeRefT,
        close: NodeRefT,

        pub fn eql(other: @This()): bool {
            return switch (_.*) {
                .open => |a| switch (other) {
                    .open => |b| a.eql(b),
                    .close => false,
                },
                .close => |a| switch (other) {
                    .open => false,
                    .close => |b| a.eql(b),
                },
            };
        }

        pub fn isOpen(): bool {
            return switch (_.*) {
                .open => true,
                .close => false,
            };
        }

        pub fn isClose(): bool {
            return !_.isOpen();
        }

        pub fn node(): NodeRefT {
            return switch (_.*) {
                .open => |n| n,
                .close => |n| n,
            };
        }
    };
}

/// Depth-first pre/post-order edge iterator over a subtree.
pub fn Traverse(comptime NodeRefT: type): type {
    const EdgeT = Edge(NodeRefT);
    return struct {
        pub root: NodeRefT?;
        pub edge: EdgeT?;

        pub static fn init(root: NodeRefT): @This() {
            return .{
                .root = root,
                .edge = null,
            };
        }

        pub fn clone(): @This() {
            return _.*;
        }

        pub fn next(*_): EdgeT? {
            if (cur := _.edge) {
                switch (cur) {
                    .open => |node| {
                        if (first_child := node.firstChild()) {
                            _.edge = .{ .open = first_child };
                        } else {
                            _.edge = .{ .close = node };
                        }
                    },
                    .close => |node| {
                        const r = _.root.?;
                        if (node.eql(r)) {
                            _.root = null;
                            _.edge = null;
                        } else if (next_sib := node.nextSibling()) {
                            _.edge = .{ .open = next_sib };
                        } else if (par := node.parent()) {
                            _.edge = .{ .close = par };
                        } else {
                            _.edge = null;
                        }
                    },
                }
            } else {
                if (r := _.root) {
                    _.edge = .{ .open = r };
                }
            }
            return _.edge;
        }
    };
}

/// Pre-order iterator over a node and all of its descendants.
pub fn Descendants(comptime NodeRefT: type): type {
    const TraverseT = Traverse(NodeRefT);
    return struct {
        pub inner: TraverseT;

        pub static fn init(root: NodeRefT): @This() {
            return .{
                .inner = TraverseT.init(root),
            };
        }

        pub fn clone(): @This() {
            return .{
                .inner = _.inner.clone(),
            };
        }

        pub fn next(*_): NodeRefT? {
            while (edge := _.inner.next()) {
                switch (edge) {
                    .open => |node| return node,
                    .close => {},
                }
            }
            return null;
        }
    };
}

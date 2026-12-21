// Source: crates.io/ego-tree@0.11.1 (https://github.com/rust-scraper/ego-tree, ISC) | Upstream LOC: 1906 -> CP LOC: 1781 (93.4%)
//
// Vec-backed ID-tree:
// - Trees always contain at least a root node;
// - Nodes have zero or more ordered children and at most one parent;
// - Nodes can be detached (orphaned) in O(1);
// - Parent, prev/next sibling, first/last child accessed in O(1);
// - All iterators perform in linear time.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { IndentToken, Indentation } from "./display.cp";
import {
    Values,
    ValuesMut,
    Nodes,
    Ancestors,
    PrevSiblings,
    NextSiblings,
    FirstChildren,
    LastChildren,
    Children,
    Edge,
    Traverse,
    Descendants,
} from "./iter.cp";
import { SerdeError, serializeTreeJson, deserializeTreeJson } from "./serde.cp";

pub const TreeIndentToken = IndentToken;
pub const TreeIndentation = Indentation;
pub const TreeSerdeError = SerdeError;

/// Non-zero 1-based node ID (index into a `Tree`-internal `ArrayList`).
pub struct NodeId {
    pub raw: usize;

    /// Construct a `NodeId` from a 0-based vector index.
    pub static fn fromIndex(n: usize): NodeId {
        return NodeId { raw: n + 1 };
    }

    /// Return the 0-based vector index.
    pub fn toIndex(): usize {
        return _.raw - 1;
    }

    pub fn eql(other: NodeId): bool {
        return _.raw == other.raw;
    }

    pub fn order(other: NodeId): std.math.Order {
        return std.math.order(_.raw, other.raw);
    }
}

/// First and last child IDs of a node.
pub struct ChildrenSpan {
    pub first: NodeId;
    pub last: NodeId;

    pub fn eql(other: ChildrenSpan): bool {
        return _.first.eql(other.first) and _.last.eql(other.last);
    }
}

/// Internal node stored inside `Tree(T).vec`.
pub fn Node(comptime T: type): type {
    return struct {
        pub parent: NodeId? = null;
        pub prev_sibling: NodeId? = null;
        pub next_sibling: NodeId? = null;
        pub children: ChildrenSpan? = null;
        pub value: T;

        pub static fn init(val: T): @This() {
            return .{
                .parent = null,
                .prev_sibling = null,
                .next_sibling = null,
                .children = null,
                .value = val,
            };
        }

        pub fn map(comptime U: type, transform: fn (T) U): Node(U) {
            return .{
                .parent = _.parent,
                .prev_sibling = _.prev_sibling,
                .next_sibling = _.next_sibling,
                .children = _.children,
                .value = transform(_.value),
            };
        }

        pub fn mapRef(comptime U: type, transform: fn (*const T) U): Node(U) {
            return .{
                .parent = _.parent,
                .prev_sibling = _.prev_sibling,
                .next_sibling = _.next_sibling,
                .children = _.children,
                .value = transform(&_.value),
            };
        }
    };
}

/// Immutable reference to a node within a `Tree(T)`.
pub fn NodeRef(comptime T: type): type {
    return struct {
        const TreeT = Tree(T);
        const NodeT = Node(T);
        pub node_id: NodeId;
        pub owner_tree: TreeT;
        pub node_ptr: *const NodeT;

        pub fn id(): NodeId {
            return _.node_id;
        }

        pub fn tree(): TreeT {
            return _.owner_tree;
        }

        pub fn value(): T {
            return _.node_ptr.value;
        }

        pub fn valuePtr(): *const T {
            return &_.node_ptr.value;
        }

        pub fn eql(other: @This()): bool {
            return _.node_id.eql(other.node_id)
                and _.owner_tree.vec.items.ptr == other.owner_tree.vec.items.ptr
                and _.node_ptr == other.node_ptr;
        }

        pub fn parent(): @This()? {
            const pid = _.node_ptr.parent orelse return null;
            return _.owner_tree.getUnchecked(pid);
        }

        pub fn prevSibling(): @This()? {
            const sid = _.node_ptr.prev_sibling orelse return null;
            return _.owner_tree.getUnchecked(sid);
        }

        pub fn nextSibling(): @This()? {
            const sid = _.node_ptr.next_sibling orelse return null;
            return _.owner_tree.getUnchecked(sid);
        }

        pub fn firstChild(): @This()? {
            const span = _.node_ptr.children orelse return null;
            return _.owner_tree.getUnchecked(span.first);
        }

        pub fn lastChild(): @This()? {
            const span = _.node_ptr.children orelse return null;
            return _.owner_tree.getUnchecked(span.last);
        }

        pub fn hasSiblings(): bool {
            return _.node_ptr.prev_sibling != null or _.node_ptr.next_sibling != null;
        }

        pub fn hasChildren(): bool {
            return _.node_ptr.children != null;
        }

        /// Returns an iterator over ancestors.
        pub fn ancestors(): Ancestors(@This()) {
            return Ancestors(@This()).init(_.parent());
        }

        /// Returns an iterator over previous siblings.
        pub fn prevSiblings(): PrevSiblings(@This()) {
            return PrevSiblings(@This()).init(_.prevSibling());
        }

        /// Returns an iterator over next siblings.
        pub fn nextSiblings(): NextSiblings(@This()) {
            return NextSiblings(@This()).init(_.nextSibling());
        }

        /// Returns an iterator over chained first children.
        pub fn firstChildren(): FirstChildren(@This()) {
            return FirstChildren(@This()).init(_.firstChild());
        }

        /// Returns an iterator over chained last children.
        pub fn lastChildren(): LastChildren(@This()) {
            return LastChildren(@This()).init(_.lastChild());
        }

        /// Returns a double-ended iterator over direct children.
        pub fn children(): Children(@This()) {
            return Children(@This()).init(_.firstChild(), _.lastChild());
        }

        /// Returns an iterator emitting Open/Close edges over this subtree.
        pub fn traverse(): Traverse(@This()) {
            return Traverse(@This()).init(_);
        }

        /// Returns a pre-order iterator over this node and all descendants.
        pub fn descendants(): Descendants(@This()) {
            return Descendants(@This()).init(_);
        }
    };
}

/// Mutable handle to a node within a `Tree(T)`.
pub fn NodeMut(comptime T: type): type {
    return struct {
        const TreeT = Tree(T);
        const NodeT = Node(T);
        const RefT = NodeRef(T);
        pub node_id: NodeId;
        pub owner_tree: *TreeT;

        pub fn id(): NodeId {
            return _.node_id;
        }

        pub fn tree(*_): *TreeT {
            return _.owner_tree;
        }

        fn nodePtr(*_): *NodeT {
            return _.owner_tree.nodeMut(_.node_id);
        }

        pub fn value(): T {
            return _.owner_tree.nodeConst(_.node_id).value;
        }

        pub fn valuePtr(*_): *T {
            return &_.nodePtr().value;
        }

        /// Downcast `NodeMut` to an immutable `NodeRef`.
        pub fn asRef(): RefT {
            return _.owner_tree.getUnchecked(_.node_id);
        }

        pub fn parent(*_): @This()? {
            const pid = _.nodePtr().parent orelse return null;
            return _.owner_tree.getUncheckedMut(pid);
        }

        pub fn prevSibling(*_): @This()? {
            const sid = _.nodePtr().prev_sibling orelse return null;
            return _.owner_tree.getUncheckedMut(sid);
        }

        pub fn nextSibling(*_): @This()? {
            const sid = _.nodePtr().next_sibling orelse return null;
            return _.owner_tree.getUncheckedMut(sid);
        }

        pub fn firstChild(*_): @This()? {
            const span = _.nodePtr().children orelse return null;
            return _.owner_tree.getUncheckedMut(span.first);
        }

        pub fn lastChild(*_): @This()? {
            const span = _.nodePtr().children orelse return null;
            return _.owner_tree.getUncheckedMut(span.last);
        }

        pub fn hasSiblings(): bool {
            return _.owner_tree.getUnchecked(_.node_id).hasSiblings();
        }

        pub fn hasChildren(): bool {
            return _.owner_tree.getUnchecked(_.node_id).hasChildren();
        }

        /// Apply callback `f` to each ancestor mutable node.
        pub fn forEachAncestor(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            let current = _.parent();
            while (node_val := current) {
                let node = node_val;
                f(ctx, &node);
                current = node.parent();
            }
        }

        /// Apply callback `f` to each next sibling mutable node.
        pub fn forEachNextSibling(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            let current = _.nextSibling();
            while (node_val := current) {
                let node = node_val;
                f(ctx, &node);
                current = node.nextSibling();
            }
        }

        /// Apply callback `f` to each previous sibling mutable node.
        pub fn forEachPrevSibling(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            let current = _.prevSibling();
            while (node_val := current) {
                let node = node_val;
                f(ctx, &node);
                current = node.prevSibling();
            }
        }

        /// Apply callback `f` to previous siblings, this node, and next siblings.
        pub fn forEachSibling(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            _.forEachPrevSibling(ctx, f);
            f(ctx, _);
            _.forEachNextSibling(ctx, f);
        }

        /// Apply callback `f` to each direct child mutable node.
        pub fn forEachChild(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            let first = _.firstChild() orelse return;
            f(ctx, &first);
            first.forEachNextSibling(ctx, f);
        }

        /// Apply callback `f` in pre-order to this node and every descendant.
        pub fn forEachDescendant(*_, ctx: anytype, f: fn (@TypeOf(ctx), *@This()) void) {
            const root_id = _.node_id;
            f(ctx, _);

            let node = _.firstChild() orelse return;
            while (true) {
                f(ctx, &node);
                if (child := node.firstChild()) {
                    node = child;
                    continue;
                }
                while (true) {
                    if (sib := node.nextSibling()) {
                        node = sib;
                        break;
                    }
                    const par = node.parent() orelse return;
                    if (par.node_id.eql(root_id)) {
                        return;
                    }
                    node = par;
                }
            }
        }

        /// Appends a new child node with `val` to this node.
        pub fn append(*_, allocator: std.mem.Allocator, val: T): !@This() {
            const child_id = (try _.owner_tree.orphan(allocator, val)).node_id;
            return _.appendId(child_id);
        }

        /// Prepends a new child node with `val` to this node.
        pub fn prepend(*_, allocator: std.mem.Allocator, val: T): !@This() {
            const child_id = (try _.owner_tree.orphan(allocator, val)).node_id;
            return _.prependId(child_id);
        }

        /// Appends an entire subtree into this node, returning the merged subtree root.
        pub fn appendSubtree(*_, allocator: std.mem.Allocator, subtree: *TreeT): !@This() {
            const root_id = (try _.owner_tree.extendTree(allocator, subtree)).node_id;
            return _.appendId(root_id);
        }

        /// Prepends an entire subtree into this node, returning the merged subtree root.
        pub fn prependSubtree(*_, allocator: std.mem.Allocator, subtree: *TreeT): !@This() {
            const root_id = (try _.owner_tree.extendTree(allocator, subtree)).node_id;
            return _.prependId(root_id);
        }

        /// Inserts a new sibling before this node (asserts this node has a parent).
        pub fn insertBefore(*_, allocator: std.mem.Allocator, val: T): !@This() {
            const sib_id = (try _.owner_tree.orphan(allocator, val)).node_id;
            return _.insertIdBefore(sib_id);
        }

        /// Inserts a new sibling after this node (asserts this node has a parent).
        pub fn insertAfter(*_, allocator: std.mem.Allocator, val: T): !@This() {
            const sib_id = (try _.owner_tree.orphan(allocator, val)).node_id;
            return _.insertIdAfter(sib_id);
        }

        /// Detaches this node from its parent and sibling chain, making it an orphan.
        pub fn detach(*_) {
            const parent_id = _.nodePtr().parent orelse return;
            const prev_sibling_id = _.nodePtr().prev_sibling;
            const next_sibling_id = _.nodePtr().next_sibling;

            _.nodePtr().parent = null;
            _.nodePtr().prev_sibling = null;
            _.nodePtr().next_sibling = null;

            if (pid := prev_sibling_id) {
                _.owner_tree.nodeMut(pid).next_sibling = next_sibling_id;
            }
            if (nid := next_sibling_id) {
                _.owner_tree.nodeMut(nid).prev_sibling = prev_sibling_id;
            }

            let par = _.owner_tree.nodeMut(parent_id);
            const span = par.children.?;
            if (span.first.eql(span.last)) {
                par.children = null;
            } else if (span.first.eql(_.node_id)) {
                par.children = ChildrenSpan { first: next_sibling_id.?, last: span.last };
            } else if (span.last.eql(_.node_id)) {
                par.children = ChildrenSpan { first: span.first, last: prev_sibling_id.? };
            }
        }

        /// Appends an existing node `new_child_id` as the last child of this node.
        pub fn appendId(*_, new_child_id: NodeId): @This() {
            std.debug.assert(!_.node_id.eql(new_child_id));

            const last_child_id: NodeId? = if (span := _.nodePtr().children) span.last else null;
            const already_last = if (lid := last_child_id) lid.eql(new_child_id) else false;

            if (!already_last) {
                let new_child = _.owner_tree.getMut(new_child_id).?;
                new_child.detach();
                new_child.nodePtr().parent = _.node_id;
                new_child.nodePtr().prev_sibling = last_child_id;

                if (lid := last_child_id) {
                    _.owner_tree.nodeMut(lid).next_sibling = new_child_id;
                }

                if (span := _.nodePtr().children) {
                    _.nodePtr().children = ChildrenSpan { first: span.first, last: new_child_id };
                } else {
                    _.nodePtr().children = ChildrenSpan { first: new_child_id, last: new_child_id };
                }
            }

            return _.owner_tree.getUncheckedMut(new_child_id);
        }

        /// Prepends an existing node `new_child_id` as the first child of this node.
        pub fn prependId(*_, new_child_id: NodeId): @This() {
            std.debug.assert(!_.node_id.eql(new_child_id));

            const first_child_id: NodeId? = if (span := _.nodePtr().children) span.first else null;
            const already_first = if (fid := first_child_id) fid.eql(new_child_id) else false;

            if (!already_first) {
                let new_child = _.owner_tree.getMut(new_child_id).?;
                new_child.detach();
                new_child.nodePtr().parent = _.node_id;
                new_child.nodePtr().next_sibling = first_child_id;

                if (fid := first_child_id) {
                    _.owner_tree.nodeMut(fid).prev_sibling = new_child_id;
                }

                if (span := _.nodePtr().children) {
                    _.nodePtr().children = ChildrenSpan { first: new_child_id, last: span.last };
                } else {
                    _.nodePtr().children = ChildrenSpan { first: new_child_id, last: new_child_id };
                }
            }

            return _.owner_tree.getUncheckedMut(new_child_id);
        }

        /// Inserts an existing node `new_sibling_id` immediately before this node.
        pub fn insertIdBefore(*_, new_sibling_id: NodeId): @This() {
            std.debug.assert(!_.node_id.eql(new_sibling_id));

            let detached = _.owner_tree.getMut(new_sibling_id).?;
            detached.detach();

            const parent_id = _.nodePtr().parent.?;
            const prev_sibling_id = _.nodePtr().prev_sibling;

            let new_sib = _.owner_tree.getMut(new_sibling_id).?;
            new_sib.nodePtr().parent = parent_id;
            new_sib.nodePtr().prev_sibling = prev_sibling_id;
            new_sib.nodePtr().next_sibling = _.node_id;

            if (pid := prev_sibling_id) {
                _.owner_tree.nodeMut(pid).next_sibling = new_sibling_id;
            }
            _.nodePtr().prev_sibling = new_sibling_id;

            let par = _.owner_tree.nodeMut(parent_id);
            const span = par.children.?;
            if (span.first.eql(_.node_id)) {
                par.children = ChildrenSpan { first: new_sibling_id, last: span.last };
            }

            return _.owner_tree.getUncheckedMut(new_sibling_id);
        }

        /// Inserts an existing node `new_sibling_id` immediately after this node.
        pub fn insertIdAfter(*_, new_sibling_id: NodeId): @This() {
            std.debug.assert(!_.node_id.eql(new_sibling_id));

            let detached = _.owner_tree.getMut(new_sibling_id).?;
            detached.detach();

            const parent_id = _.nodePtr().parent.?;
            const next_sibling_id = _.nodePtr().next_sibling;

            let new_sib = _.owner_tree.getMut(new_sibling_id).?;
            new_sib.nodePtr().parent = parent_id;
            new_sib.nodePtr().prev_sibling = _.node_id;
            new_sib.nodePtr().next_sibling = next_sibling_id;

            if (nid := next_sibling_id) {
                _.owner_tree.nodeMut(nid).prev_sibling = new_sibling_id;
            }
            _.nodePtr().next_sibling = new_sibling_id;

            let par = _.owner_tree.nodeMut(parent_id);
            const span = par.children.?;
            if (span.last.eql(_.node_id)) {
                par.children = ChildrenSpan { first: span.first, last: new_sibling_id };
            }

            return _.owner_tree.getUncheckedMut(new_sibling_id);
        }

        /// Reparents all children of `from_id`, appending them to this node.
        pub fn reparentFromIdAppend(*_, from_id: NodeId) {
            std.debug.assert(!_.node_id.eql(from_id));

            let from_node = _.owner_tree.getMut(from_id).?;
            const new_span = from_node.nodePtr().children orelse return;
            from_node.nodePtr().children = null;

            let child_id = new_span.first;
            while (true) {
                let child = _.owner_tree.nodeMut(child_id);
                child.parent = _.node_id;
                child_id = child.next_sibling orelse break;
            }

            const old_span = _.nodePtr().children orelse {
                _.nodePtr().children = new_span;
                return;
            };

            _.owner_tree.nodeMut(old_span.last).next_sibling = new_span.first;
            _.owner_tree.nodeMut(new_span.first).prev_sibling = old_span.last;
            _.nodePtr().children = ChildrenSpan { first: old_span.first, last: new_span.last };
        }

        /// Reparents all children of `from_id`, prepending them to this node.
        pub fn reparentFromIdPrepend(*_, from_id: NodeId) {
            std.debug.assert(!_.node_id.eql(from_id));

            let from_node = _.owner_tree.getMut(from_id).?;
            const new_span = from_node.nodePtr().children orelse return;
            from_node.nodePtr().children = null;

            let child_id = new_span.first;
            while (true) {
                let child = _.owner_tree.nodeMut(child_id);
                child.parent = _.node_id;
                child_id = child.next_sibling orelse break;
            }

            const old_span = _.nodePtr().children orelse {
                _.nodePtr().children = new_span;
                return;
            };

            _.owner_tree.nodeMut(old_span.first).prev_sibling = new_span.last;
            _.owner_tree.nodeMut(new_span.last).next_sibling = old_span.first;
            _.nodePtr().children = ChildrenSpan { first: new_span.first, last: old_span.last };
        }

        /// Iteratively clone this subtree as an orphan inside the same tree,
        /// returning the cloned subtree root.
        pub fn cloneSubtree(*_, allocator: std.mem.Allocator): !@This() {
            const CloneOpen = struct {
                pub cur: NodeId;
                pub cloned_parent: NodeId?;
            };
            const CloneClose = struct {
                pub cur: NodeId;
                pub cloned_cur: NodeId;
                pub cloned_parent: NodeId?;
            };
            const CloneEdge = union(enum) {
                open: CloneOpen,
                close: CloneClose,
            };

            let edge: CloneEdge = .{
                .open = .{
                    .cur = _.node_id,
                    .cloned_parent = null,
                },
            };

            while (true) {
                switch (edge) {
                    .open => |st| {
                        const first_child: NodeId? = if (sp := _.owner_tree.nodeConst(st.cur).children) sp.first else null;
                        const cloned_val = _.owner_tree.nodeConst(st.cur).value;
                        const cloned_node = (try _.owner_tree.orphan(allocator, cloned_val)).node_id;

                        if (cp := st.cloned_parent) {
                            let par_mut = _.owner_tree.getUncheckedMut(cp);
                            * = par_mut.appendId(cloned_node);
                        }

                        if (fc := first_child) {
                            edge = .{
                                .open = .{
                                    .cur = fc,
                                    .cloned_parent = cloned_node,
                                },
                            };
                        } else {
                            edge = .{
                                .close = .{
                                    .cur = st.cur,
                                    .cloned_cur = cloned_node,
                                    .cloned_parent = st.cloned_parent,
                                },
                            };
                        }
                    },
                    .close => |st| {
                        if (st.cur.eql(_.node_id)) {
                            return _.owner_tree.getUncheckedMut(st.cloned_cur);
                        }

                        const cur_node = _.owner_tree.nodeConst(st.cur);
                        if (ns := cur_node.next_sibling) {
                            edge = .{
                                .open = .{
                                    .cur = ns,
                                    .cloned_parent = st.cloned_parent,
                                },
                            };
                        } else {
                            const par = cur_node.parent.?;
                            const cloned_par = _.owner_tree.nodeConst(st.cloned_cur).parent.?;
                            const cloned_grandpar = _.owner_tree.nodeConst(cloned_par).parent;
                            edge = .{
                                .close = .{
                                    .cur = par,
                                    .cloned_cur = cloned_par,
                                    .cloned_parent = cloned_grandpar,
                                },
                            };
                        }
                    },
                }
            }
        }

        /// Sort direct children in ascending order using `compare(a, b) -> std.math.Order`.
        pub fn sortBy(*_, allocator: std.mem.Allocator, compare: fn (RefT, RefT) std.math.Order): !void {
            if (!_.hasChildren()) {
                return;
            }
            let ids = ManagedVec<NodeId>.init(allocator);

            let it = _.asRef().children();
            while (child := it.next()) {
                try ids.push(child.id());
            }

            // Stable insertion sort preserving relative order of equal children.
            let i: usize = 1;
            while (i < ids.items.len) {
                const key_id = ids.items[i];
                let j = i;
                while (j > 0) {
                    const a = _.owner_tree.getUnchecked(ids.items[j - 1]);
                    const b = _.owner_tree.getUnchecked(key_id);
                    if (compare(a, b) == .gt) {
                        ids.items[j] = ids.items[j - 1];
                        j -= 1;
                    } else {
                        break;
                    }
                }
                ids.items[j] = key_id;
                i += 1;
            }

            for (cid of ids.items) {
                * = _.appendId(cid);
            }
        }

        /// Sort direct children in ascending order by natural value ordering.
        pub fn sort(*_, allocator: std.mem.Allocator): !void {
            const Cmp = struct {
                pub static fn cmp(a: RefT, b: RefT): std.math.Order {
                    if (T == []const u8 or T == []u8) {
                        return std.mem.order(u8, a.value(), b.value());
                    }
                    return std.math.order(a.value(), b.value());
                }
            };
            try _.sortBy(allocator, Cmp.cmp);
        }

        /// Sort direct children by key extracted with `key_fn(node) -> K`.
        pub fn sortByKey(*_, allocator: std.mem.Allocator, comptime K: type, comptime key_fn: fn (RefT) K): !void {
            const Cmp = struct {
                pub static fn cmp(a: RefT, b: RefT): std.math.Order {
                    const ka = key_fn(a);
                    const kb = key_fn(b);
                    if (K == NodeId) {
                        return ka.order(kb);
                    }
                    if (K == []const u8 or K == []u8) {
                        return std.mem.order(u8, ka, kb);
                    }
                    return std.math.order(ka, kb);
                }
            };
            try _.sortBy(allocator, Cmp.cmp);
        }
    };
}

/// Vec-backed ID-tree always containing at least a root node.
pub fn Tree(comptime T: type): type {
    return struct {
        const NodeT = Node(T);
        const RefT = NodeRef(T);
        const MutT = NodeMut(T);
        pub vec: std.ArrayListUnmanaged(NodeT) = .empty;

        /// Creates a tree with a root node.
        pub static fn new(allocator: std.mem.Allocator, root_val: T): !@This() {
            let list: std.ArrayListUnmanaged(NodeT) = .empty;
            errdefer list.deinit(allocator);
            try list.append(allocator, NodeT.init(root_val));
            return .{ .vec = list };
        }

        /// Creates a tree with a root node and pre-allocated capacity.
        pub static fn withCapacity(allocator: std.mem.Allocator, root_val: T, capacity: usize): !@This() {
            let list = try std.ArrayListUnmanaged(NodeT).initCapacity(allocator, if (capacity > 0) capacity else 1);
            errdefer list.deinit(allocator);
            try list.append(allocator, NodeT.init(root_val));
            return .{ .vec = list };
        }

        /// Releases the backing storage of the tree.
        pub fn deinit(*_, allocator: std.mem.Allocator) {
            _.vec.deinit(allocator);
        }

        /// Total number of nodes (including any orphans) in the backing arena.
        pub fn len(): usize {
            return _.vec.items.len;
        }

        /// Clone the tree's arena and structure.
        pub fn clone(allocator: std.mem.Allocator): !@This() {
            let list: std.ArrayListUnmanaged(NodeT) = .empty;
            errdefer list.deinit(allocator);
            try list.appendSlice(allocator, _.vec.items);
            return .{ .vec = list };
        }

        pub fn nodeConst(id: NodeId): *const NodeT {
            return &_.vec.items[id.toIndex()];
        }

        pub fn nodeMut(*_, id: NodeId): *NodeT {
            return &_.vec.items[id.toIndex()];
        }

        /// Returns a reference to the node with `id`, or `null` if out of bounds.
        pub fn get(id: NodeId): RefT? {
            const idx = id.toIndex();
            if (idx >= _.vec.items.len) {
                return null;
            }
            return .{
                .node_id = id,
                .owner_tree = _,
                .node_ptr = &_.vec.items[idx],
            };
        }

        /// Returns a mutator for the node with `id`, or `null` if out of bounds.
        pub fn getMut(*_, id: NodeId): MutT? {
            if (id.toIndex() >= _.vec.items.len) {
                return null;
            }
            return .{
                .node_id = id,
                .owner_tree = _,
            };
        }

        /// Unchecked reference lookup (caller guarantees `id` is valid).
        pub fn getUnchecked(id: NodeId): RefT {
            return .{
                .node_id = id,
                .owner_tree = _,
                .node_ptr = &_.vec.items[id.toIndex()],
            };
        }

        /// Unchecked mutable lookup (caller guarantees `id` is valid).
        pub fn getUncheckedMut(*_, id: NodeId): MutT {
            return .{
                .node_id = id,
                .owner_tree = _,
            };
        }

        /// Returns an immutable reference to the root node.
        pub fn root(): RefT {
            return _.getUnchecked(NodeId.fromIndex(0));
        }

        /// Returns a mutator for the root node.
        pub fn rootMut(*_): MutT {
            return _.getUncheckedMut(NodeId.fromIndex(0));
        }

        /// Creates a new orphan node in this tree.
        pub fn orphan(*_, allocator: std.mem.Allocator, val: T): !MutT {
            const id = NodeId.fromIndex(_.vec.items.len);
            try _.vec.append(allocator, NodeT.init(val));
            return _.getUncheckedMut(id);
        }

        static fn offsetNodeId(id: NodeId, offset: usize): NodeId {
            return NodeId.fromIndex(id.toIndex() + offset);
        }

        /// Merge another tree into this tree as an orphan subtree, returning its new root.
        pub fn extendTree(*_, allocator: std.mem.Allocator, other_tree: *@This()): !MutT {
            const offset = _.vec.items.len;
            const other_root_id = offsetNodeId(other_tree.root().id(), offset);

            for (i of 0..other_tree.vec.items.len) {
                let n = &other_tree.vec.items[i];
                if (pid := n.parent) {
                    n.parent = offsetNodeId(pid, offset);
                }
                if (ps := n.prev_sibling) {
                    n.prev_sibling = offsetNodeId(ps, offset);
                }
                if (ns := n.next_sibling) {
                    n.next_sibling = offsetNodeId(ns, offset);
                }
                if (sp := n.children) {
                    n.children = ChildrenSpan {
                        first: offsetNodeId(sp.first, offset),
                        last: offsetNodeId(sp.last, offset),
                    };
                }
            }

            try _.vec.appendSlice(allocator, other_tree.vec.items);
            other_tree.vec.clearRetainingCapacity();
            return _.getUncheckedMut(other_root_id);
        }

        /// Map all node values by value `T -> U`, preserving structure and IDs.
        pub fn map(comptime U: type, allocator: std.mem.Allocator, transform: fn (T) U): !Tree(U) {
            let out = try std.ArrayListUnmanaged(Node(U)).initCapacity(allocator, _.vec.items.len);
            errdefer out.deinit(allocator);
            for (n of _.vec.items) {
                try out.append(allocator, n.map(U, transform));
            }
            return .{ .vec = out };
        }

        /// Map all node values by pointer `*const T -> U`, preserving structure and IDs.
        pub fn mapRef(comptime U: type, allocator: std.mem.Allocator, transform: fn (*const T) U): !Tree(U) {
            let out = try std.ArrayListUnmanaged(Node(U)).initCapacity(allocator, _.vec.items.len);
            errdefer out.deinit(allocator);
            for (i of 0.._.vec.items.len) {
                try out.append(allocator, _.vec.items[i].mapRef(U, transform));
            }
            return .{ .vec = out };
        }

        /// Returns a double-ended iterator over node values in insert order.
        pub fn values(): Values(T, NodeT) {
            return Values(T, NodeT).init(_.vec.items);
        }

        /// Returns a double-ended mutable iterator over node values in insert order.
        pub fn valuesMut(*_): ValuesMut(T, NodeT) {
            return ValuesMut(T, NodeT).init(_.vec.items);
        }

        /// Returns a double-ended iterator over `NodeRef`s in insert order.
        pub fn nodes(): Nodes(@This(), RefT, NodeId) {
            return Nodes(@This(), RefT, NodeId).init(_, _.vec.items.len);
        }

        /// Format the tree with Unicode box-drawing characters (matching `Display for Tree`).
        pub fn formatTreeAlloc(allocator: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(allocator);
            let indent = Indentation.new(true);
            defer indent.deinit(allocator);

            let it = _.root().traverse();
            while (edge := it.next()) {
                switch (edge) {
                    .open => |node| {
                        try indent.indent(allocator, node.nextSibling() != null);
                        try indent.writeTo(allocator, &out);
                        try appendFormattedVal(allocator, &out, node.value());
                        try out.append(allocator, '\n');
                        if (!node.hasChildren()) {
                            indent.deindent();
                        }
                    },
                    .close => |node| {
                        if (node.hasChildren()) {
                            indent.deindent();
                        }
                    },
                }
            }
            return try out.toOwnedSlice(allocator);
        }

        /// Format the tree in alternate Debug style: `Tree { a => { b, c } }`.
        pub fn formatDebugAlloc(allocator: std.mem.Allocator): ![]u8 {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(allocator);
            try out.appendSlice(allocator, "Tree {");
            let it = _.root().traverse();
            while (edge := it.next()) {
                switch (edge) {
                    .open => |node| {
                        try out.append(allocator, ' ');
                        try appendFormattedVal(allocator, &out, node.value());
                        if (node.hasChildren()) {
                            try out.appendSlice(allocator, " => {");
                        } else if (node.nextSibling() != null) {
                            try out.append(allocator, ',');
                        }
                    },
                    .close => |node| {
                        if (node.hasChildren()) {
                            if (node.nextSibling() != null) {
                                try out.appendSlice(allocator, " },");
                            } else {
                                try out.appendSlice(allocator, " }");
                            }
                        }
                    },
                }
            }
            try out.appendSlice(allocator, " }");
            return try out.toOwnedSlice(allocator);
        }

        static fn appendFormattedVal(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: T): !void {
            if (T == []const u8 or T == []u8) {
                try out.appendSlice(allocator, val);
            } else if (@typeInfo(T) == .int or @typeInfo(T) == .float) {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{val});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            } else {
                const s = try std.fmt.allocPrint(allocator, "{any}", .{val});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            }
        }

        /// Serialize this tree to JSON (`{"value": ..., "children": [...]}`).
        pub fn toJsonAlloc(allocator: std.mem.Allocator): ![]u8 {
            return try serializeTreeJson(T, @This(), RefT, allocator, _);
        }

        /// Deserialize a tree from JSON (`{"value": ..., "children": [...]}`).
        pub static fn fromJson(allocator: std.mem.Allocator, json_str: []const u8): SerdeError!@This() {
            return try deserializeTreeJson(T, @This(), NodeId, allocator, json_str);
        }
    };
}

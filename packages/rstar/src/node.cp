// Arena-backed R*-tree nodes (`Node2<T>`, `Node3<T>`, `NodePool2<T>`, `NodePool3<T>`)
// mirroring `rstar/src/node.rs`.

const std = @import("std");
import { AABB2, AABB3 } from "./aabb.cp";

/// Sentinel representing an invalid / unassigned node index in a `NodePool`.
pub const NULL_NODE: usize = std.math.maxInt(usize);

/// Distinguishes leaf nodes (holding spatial objects `T`) from internal parent nodes (holding child `NodeId`s).
pub enum NodeKind {
    Leaf,
    Parent,
}

/// 2D R*-tree node storing either leaf items `T` or internal child node indices.
pub struct Node2<T> {
    pub kind: NodeKind,
    pub envelope: AABB2,
    pub items: std.ArrayList(T),
    pub children: std.ArrayList(usize),

    /// Creates an empty leaf node.
    pub static fn newLeaf(): Node2<T> {
        return Node2<T> {
            kind: .Leaf,
            envelope: AABB2.newEmpty(),
            items: .empty,
            children: .empty,
        };
    }

    /// Creates an empty internal parent node.
    pub static fn newParent(): Node2<T> {
        return Node2<T> {
            kind: .Parent,
            envelope: AABB2.newEmpty(),
            items: .empty,
            children: .empty,
        };
    }

    /// Releases the node's child/item buffers.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
        _.children.deinit(allocator);
    }

    /// Returns true if this is a leaf node.
    pub fn isLeaf(): bool {
        return _.kind == .Leaf;
    }

    /// Returns the number of entries (items for leaf, children for parent).
    pub fn entryCount(): usize {
        return if (_.kind == .Leaf) _.items.items.len else _.children.items.len;
    }

    /// Recomputes `envelope` from all leaf items (only valid for leaf nodes).
    pub fn recomputeLeafEnvelope(*_) {
        let env = AABB2.newEmpty();
        for (item of _.items.items) {
            env.merge(item.envelope());
        }
        _.envelope = env;
    }
}

/// Arena pool of `Node2<T>` nodes with free-list recycling and deterministic `deinit`.
pub struct NodePool2<T> {
    pub nodes: std.ArrayList(Node2<T>),
    pub free_list: std.ArrayList(usize),

    pub static fn init(): NodePool2<T> {
        return NodePool2<T> {
            nodes: .empty,
            free_list: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
        }
        _.nodes.deinit(allocator);
        _.free_list.deinit(allocator);
    }

    /// Allocates a new node (recycling a freed slot if available) and returns its `NodeId`.
    pub fn allocNode(*_, allocator: std.mem.Allocator, kind: NodeKind): !usize {
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx].kind = kind;
            _.nodes.items[idx].envelope = AABB2.newEmpty();
            _.nodes.items[idx].items.clearRetainingCapacity();
            _.nodes.items[idx].children.clearRetainingCapacity();
            return idx;
        }
        const idx = _.nodes.items.len;
        const node = if (kind == .Leaf) Node2(T).newLeaf() else Node2(T).newParent();
        try _.nodes.append(allocator, node);
        return idx;
    }

    /// Marks node `id` as free for future reuse.
    pub fn freeNode(*_, allocator: std.mem.Allocator, id: usize): !void {
        _.nodes.items[id].items.clearRetainingCapacity();
        _.nodes.items[id].children.clearRetainingCapacity();
        _.nodes.items[id].envelope = AABB2.newEmpty();
        try _.free_list.append(allocator, id);
    }

    /// Recomputes the bounding envelope of node `id` from its items or child nodes.
    pub fn recomputeEnvelope(*_, id: usize) {
        if (_.nodes.items[id].kind == .Leaf) {
            _.nodes.items[id].recomputeLeafEnvelope();
        } else {
            let env = AABB2.newEmpty();
            for (child_id of _.nodes.items[id].children.items) {
                env.merge(_.nodes.items[child_id].envelope);
            }
            _.nodes.items[id].envelope = env;
        }
    }

    /// Clears all nodes while retaining pool capacity.
    pub fn clear(*_) {
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].items.clearRetainingCapacity();
            _.nodes.items[i].children.clearRetainingCapacity();
            _.nodes.items[i].envelope = AABB2.newEmpty();
        }
        _.free_list.clearRetainingCapacity();
    }
}

/// 3D R*-tree node storing either leaf items `T` or internal child node indices.
pub struct Node3<T> {
    pub kind: NodeKind,
    pub envelope: AABB3,
    pub items: std.ArrayList(T),
    pub children: std.ArrayList(usize),

    pub static fn newLeaf(): Node3<T> {
        return Node3<T> {
            kind: .Leaf,
            envelope: AABB3.newEmpty(),
            items: .empty,
            children: .empty,
        };
    }

    pub static fn newParent(): Node3<T> {
        return Node3<T> {
            kind: .Parent,
            envelope: AABB3.newEmpty(),
            items: .empty,
            children: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
        _.children.deinit(allocator);
    }

    pub fn isLeaf(): bool {
        return _.kind == .Leaf;
    }

    pub fn entryCount(): usize {
        return if (_.kind == .Leaf) _.items.items.len else _.children.items.len;
    }

    pub fn recomputeLeafEnvelope(*_) {
        let env = AABB3.newEmpty();
        for (item of _.items.items) {
            env.merge(item.envelope());
        }
        _.envelope = env;
    }
}

/// Arena pool of `Node3<T>` nodes for 3D R*-trees.
pub struct NodePool3<T> {
    pub nodes: std.ArrayList(Node3<T>),
    pub free_list: std.ArrayList(usize),

    pub static fn init(): NodePool3<T> {
        return NodePool3<T> {
            nodes: .empty,
            free_list: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
        }
        _.nodes.deinit(allocator);
        _.free_list.deinit(allocator);
    }

    pub fn allocNode(*_, allocator: std.mem.Allocator, kind: NodeKind): !usize {
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx].kind = kind;
            _.nodes.items[idx].envelope = AABB3.newEmpty();
            _.nodes.items[idx].items.clearRetainingCapacity();
            _.nodes.items[idx].children.clearRetainingCapacity();
            return idx;
        }
        const idx = _.nodes.items.len;
        const node = if (kind == .Leaf) Node3(T).newLeaf() else Node3(T).newParent();
        try _.nodes.append(allocator, node);
        return idx;
    }

    pub fn freeNode(*_, allocator: std.mem.Allocator, id: usize): !void {
        _.nodes.items[id].items.clearRetainingCapacity();
        _.nodes.items[id].children.clearRetainingCapacity();
        _.nodes.items[id].envelope = AABB3.newEmpty();
        try _.free_list.append(allocator, id);
    }

    pub fn recomputeEnvelope(*_, id: usize) {
        if (_.nodes.items[id].kind == .Leaf) {
            _.nodes.items[id].recomputeLeafEnvelope();
        } else {
            let env = AABB3.newEmpty();
            for (child_id of _.nodes.items[id].children.items) {
                env.merge(_.nodes.items[child_id].envelope);
            }
            _.nodes.items[id].envelope = env;
        }
    }
}

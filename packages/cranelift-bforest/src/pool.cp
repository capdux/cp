// B+-tree node memory pool with an intrusive free list.
// Ported 1:1 from `cranelift-bforest@0.138.1/src/pool.rs`.

const std = @import("std");
import { Node } from "./common.cp";
import { NodeData, NodeKind } from "./node.cp";

/// A pool of B+-tree nodes with O(1) free-list recycling and O(1) forest-wide `clear()`.
/// Mirrors Rust `cranelift_bforest::pool::NodePool<F>`.
pub fn NodePool(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type {
    return struct {
        const Self = @This();
        pub const Data = NodeData(K, V, LEAF_CAP);

        nodes: std.ArrayListUnmanaged(Data),
        freelist: Node?,
        /// Invariant: tracks the exact length of `freelist`.
        freelist_count: usize,
        allocator: std.mem.Allocator,

        /// Allocate a new empty pool using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Allocate a new empty pool backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                nodes: std.ArrayListUnmanaged(Data).empty,
                freelist: null,
                freelist_count: 0,
                allocator: allocator,
            };
        }

        /// Release all memory held by this node pool.
        pub fn deinit(*_) {
            _.nodes.deinit(_.allocator);
        }

        /// Free all nodes in O(1), invalidating all trees belonging to this pool.
        pub fn clear(*_) {
            _.nodes.clearRetainingCapacity();
            _.freelist = null;
            _.freelist_count = 0;
        }

        /// Return the total number of node slots allocated in the backing array.
        pub fn len(): usize {
            return _.nodes.items.len;
        }

        /// Return the number of currently recycled nodes on the free list.
        pub fn freelistCount(): usize {
            return _.freelist_count;
        }

        /// Shared pointer to the node data at `n`.
        pub fn atRef(n: Node): *const Data {
            return &_.nodes.items[n.index()];
        }

        /// Mutable pointer to the node data at `n`.
        pub fn atMut(*_, n: Node): *Data {
            return &_.nodes.items[n.index()];
        }

        /// Copy of the node data at `n`.
        pub fn at(n: Node): Data {
            return _.nodes.items[n.index()];
        }

        /// Overwrite the node data at `n`.
        pub fn set(*_, n: Node, data: Data) {
            _.nodes.items[n.index()] = data;
        }

        /// Allocate a new node containing `data`, reusing the free list when available.
        pub fn allocNode(*_, data: Data): !Node {
            std.debug.assert(!data.isFree());
            if (n := _.freelist) {
                const slot = _.nodes.items[n.index()];
                std.debug.assert(slot.kind == NodeKind.Free);
                _.freelist = slot.free_next;
                _.freelist_count -= 1;
                _.nodes.items[n.index()] = data;
                return n;
            }
            try _.nodes.ensureUnusedCapacity(_.allocator, 1);
            const idx = _.nodes.items.len;
            _.nodes.appendAssumeCapacity(data);
            return Node.new(idx);
        }

        /// Reserve at least `count` nodes on the free list so the next `count` calls to `allocNode` cannot fail.
        pub fn reserve(*_, count: usize): !void {
            if (count > _.freelist_count) {
                const needed = count - _.freelist_count;
                try _.nodes.ensureUnusedCapacity(_.allocator, needed);
                let head = _.freelist;
                let i: usize = 0;
                while (i < needed) {
                    const idx = _.nodes.items.len;
                    _.nodes.appendAssumeCapacity(Data.freeNode(head));
                    head = Node.new(idx);
                    i += 1;
                }
                _.freelist = head;
                _.freelist_count = count;
            }
        }

        /// Return `n` to the free list.
        pub fn freeNode(*_, n: Node) {
            std.debug.assert(!_.nodes.items[n.index()].isFree());
            _.nodes.items[n.index()] = Data.freeNode(_.freelist);
            _.freelist = n;
            _.freelist_count += 1;
        }

        /// Recursively free the entire B+-tree rooted at `n`.
        /// Recursion depth is strictly bounded by `MAX_PATH` (= 16).
        pub fn freeTree(*_, n: Node) {
            const snap = _.nodes.items[n.index()];
            if (snap.kind == NodeKind.Inner) {
                const child_count = @as(usize, @intCast(snap.size)) + 1;
                let i: usize = 0;
                while (i < child_count) {
                    _.freeTree(snap.inner_tree[i]);
                    i += 1;
                }
            }
            _.freeNode(n);
        }
    };
}

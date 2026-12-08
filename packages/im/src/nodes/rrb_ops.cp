// packages/im/src/nodes/rrb_ops.cp
// Structural RRB-tree bulk construction (`fromSliceBulk`), raw leaf-stack iterator
// (`RrbLeafIter`), deep clone, depth/leaf queries, and structural subtree equality.
const std = @import("std");
import { Chunk, SizeHint } from "sized-chunks";
import { VECTOR_CHUNK_SIZE, RRB_MAX_DEPTH, ImError } from "../config.cp";
import { Side, RefBox, KeyOps } from "../util.cp";
import { RrbNode, RrbNodeKind, RrbChildren } from "./rrb.cp";

/// Stack frame for iterating leaf chunks of an `RrbNode<A>` without allocating.
pub struct RrbLeafIterFrame<A> {
    pub node: *const RrbNode<A>,
    pub child_idx: usize,
}

/// Non-allocating stack iterator yielding every leaf `*const Chunk<A>` in left-to-right order.
pub struct RrbLeafIter<A> {
    pub stack: [RRB_MAX_DEPTH]RrbLeafIterFrame<A>,
    pub depth: usize,
    pub single_leaf: (*const Chunk<A>)?,
    pub single_done: bool,

    /// Construct an empty leaf iterator.
    pub static fn empty(): RrbLeafIter<A> {
        return RrbLeafIter<A> {
            stack: undefined,
            depth: 0,
            single_leaf: null,
            single_done: true,
        };
    }

    /// Construct a leaf iterator starting at `root`.
    pub static fn new(root: *const RrbNode<A>): RrbLeafIter<A> {
        let it = RrbLeafIter<A>.empty();
        switch (root.kind) {
            .Empty => return it,
            .Leaf => {
                if (lf := root.leaf) {
                    it.single_leaf = lf.get();
                    it.single_done = false;
                }
                return it;
            },
            .Internal => {
                it.stack[0] = RrbLeafIterFrame<A> {
                    node: root,
                    child_idx: 0,
                };
                it.depth = 1;
                return it;
            },
        }
    }

    /// Return the next leaf chunk pointer, or `null` when exhausted.
    pub fn next(*_): (*const Chunk<A>)? {
        if (!_.single_done) {
            _.single_done = true;
            return _.single_leaf;
        }
        while (_.depth > 0) {
            let top = &_.stack[_.depth - 1];
            if (ch_ref := top.node.children) {
                const sl = ch_ref.get().chunk.asSlice();
                if (top.child_idx >= sl.len) {
                    _.depth -= 1;
                    continue;
                }
                const child = sl[top.child_idx].get();
                top.child_idx += 1;
                switch (child.kind) {
                    .Empty => {},
                    .Leaf => {
                        if (lf := child.leaf) {
                            return lf.get();
                        }
                    },
                    .Internal => {
                        if (_.depth < RRB_MAX_DEPTH) {
                            _.stack[_.depth] = RrbLeafIterFrame<A> {
                                node: child,
                                child_idx: 0,
                            };
                            _.depth += 1;
                        }
                    },
                }
            } else {
                _.depth -= 1;
            }
        }
        return null;
    }
}

/// Element-by-element iterator directly over a raw `RrbNode<A>` tree.
pub struct RrbElemIter<A> {
    pub leaf_iter: RrbLeafIter<A>,
    pub cur_chunk: (*const Chunk<A>)?,
    pub cur_idx: usize,
    pub remaining: usize,

    pub static fn new(root: *const RrbNode<A>): RrbElemIter<A> {
        return RrbElemIter<A> {
            leaf_iter: RrbLeafIter<A>.new(root),
            cur_chunk: null,
            cur_idx: 0,
            remaining: root.total_len,
        };
    }

    pub fn next(*_): (*const A)? {
        while (true) {
            if (ch := _.cur_chunk) {
                const sl = ch.asSlice();
                if (_.cur_idx < sl.len) {
                    const ptr = &sl[_.cur_idx];
                    _.cur_idx += 1;
                    if (_.remaining > 0) _.remaining -= 1;
                    return ptr;
                }
                _.cur_chunk = null;
                _.cur_idx = 0;
            }
            if (next_leaf := _.leaf_iter.next()) {
                _.cur_chunk = next_leaf;
                _.cur_idx = 0;
            } else {
                return null;
            }
        }
    }

    pub fn len(): usize {
        return _.remaining;
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.remaining);
    }
}

/// Structural bulk operations and diagnostics for `RrbNode<A>`.
pub struct RrbNodeOps<A> {
    /// Build a balanced dense RRB-tree directly from a contiguous slice in O(n) time
    /// by packing 64-element leaf chunks and pushing them into the tree.
    pub static fn fromSliceBulk(allocator: std.mem.Allocator, items: []const A): !RefBox<RrbNode<A> > {
        let root = try RrbNode<A>.newEmpty(allocator);
        if (items.len == 0) return root;

        let offset: usize = 0;
        while (offset < items.len) {
            const end = if (offset + VECTOR_CHUNK_SIZE > items.len) items.len else (offset + VECTOR_CHUNK_SIZE);
            let chunk = Chunk<A>.new();
            let i = offset;
            while (i < end) {
                chunk.pushBack(items[i]) catch return ImError.CapacityExceeded;
                i += 1;
            }
            const leaf_ref = try RefBox<Chunk<A> >.new(allocator, chunk);
            try RrbNode<A>.pushChunkRoot(&root, allocator, Side.Right, leaf_ref);
            offset = end;
        }
        return root;
    }

    /// Return the depth (number of internal levels above leaves) of `node`.
    pub static fn depth(node: *const RrbNode<A>): usize {
        return node.level;
    }

    /// Count total leaf chunks stored in `node`.
    pub static fn leafCount(node: *const RrbNode<A>): usize {
        let count: usize = 0;
        let it = RrbLeafIter<A>.new(node);
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    /// Fast structural equality check between two RRB-tree roots with O(1) `ptrEq` short-circuit.
    pub static fn treeEql(
        a: *const RefBox<RrbNode<A> >,
        b: *const RefBox<RrbNode<A> >,
    ): bool {
        if (a.ptrEq(b.*)) return true;
        const na = a.get();
        const nb = b.get();
        if (na.total_len != nb.total_len) return false;
        let it_a = RrbElemIter<A>.new(na);
        let it_b = RrbElemIter<A>.new(nb);
        while (pa := it_a.next()) {
            const pb = it_b.next() ?? return false;
            if (!KeyOps<A>.eql(pa.*, pb.*)) return false;
        }
        return it_b.next() == null;
    }

    /// Extract a sub-range `[start, end)` from an RRB-tree root in O(log_64 n) time.
    pub static fn sliceRange(
        root_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        start: usize,
        end: usize,
    ): !RefBox<RrbNode<A> > {
        const total = root_ref.get().total_len;
        if (start > end || end > total) return ImError.InvalidRange;
        if (start == 0 && end == total) {
            return root_ref.cloneRef();
        }
        if (start == end) {
            return RrbNode<A>.newEmpty(allocator);
        }
        let first_split = try RrbNode<A>.split(root_ref, allocator, end);
        RrbNode<A>.releaseNode(&first_split.right, allocator);
        let second_split = try RrbNode<A>.split(&first_split.left, allocator, start);
        RrbNode<A>.releaseNode(&first_split.left, allocator);
        RrbNode<A>.releaseNode(&second_split.left, allocator);
        return second_split.right;
    }

    /// Deep-clone an RRB-tree node so every node and leaf chunk has independent `strong == 1`.
    pub static fn deepClone(
        allocator: std.mem.Allocator,
        node: *const RrbNode<A>,
    ): !RefBox<RrbNode<A> > {
        switch (node.kind) {
            .Empty => return RrbNode<A>.newEmpty(allocator),
            .Leaf => {
                const lf = node.leaf ?? return ImError.InvalidTreeState;
                return RrbNode<A>.fromLeafChunk(allocator, lf.get().clone());
            },
            .Internal => {
                const ch = node.children ?? return ImError.InvalidTreeState;
                const sl = ch.get().chunk.asSlice();
                let cloned_children = Chunk<RefBox<RrbNode<A> > >.new();
                let i: usize = 0;
                while (i < sl.len) {
                    const c = try RrbNodeOps<A>.deepClone(allocator, sl[i].get());
                    cloned_children.pushBack(c) catch return ImError.CapacityExceeded;
                    i += 1;
                }
                return RrbNode<A>.fromChildrenChunk(allocator, node.level, cloned_children);
            },
        }
    }

    /// Copy all elements of an RRB-tree into a freshly allocated `std.ArrayListUnmanaged(A)`.
    pub static fn toArrayList(
        allocator: std.mem.Allocator,
        root: *const RrbNode<A>,
    ): !std.ArrayListUnmanaged(A) {
        let out: std.ArrayListUnmanaged(A) = .empty;
        errdefer out.deinit(allocator);
        let it = RrbElemIter<A>.new(root);
        while (ptr := it.next()) {
            out.append(allocator, ptr.*) catch return ImError.OutOfMemory;
        }
        return out;
    }
}

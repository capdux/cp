// packages/im/src/nodes/rrb.cp
// Relaxed Radix Balanced Tree (RRB-tree) persistent node implementation for `im::Vector`.
// Uses `Chunk<A>` from `sized-chunks` and copy-on-write `RefBox<T>` for O(1) structural sharing.
// Ported from `im/src/nodes/rrb.rs`.
const std = @import("std");
import { Chunk, Ordering } from "sized-chunks";
import {
    VECTOR_CHUNK_SIZE,
    RRB_MAX_DEPTH,
    ImError,
    rrbLevelSize,
    rrbDenseIndex,
    rrbDenseOffset,
} from "../config.cp";
import { Side, RefBox, RefInner } from "../util.cp";

/// Cumulative child-size lookup result within a relaxed `SizeTable`.
pub struct SizeTableIndex {
    pub child_index: usize,
    pub local_offset: usize,
}

/// Cumulative subtree size table attached to relaxed (non-dense) RRB-tree internal nodes.
/// Stores `table[i] = sum_{j=0..=i} len(child[j])` in a `Chunk<usize>`.
/// Mirrors `im::nodes::rrb::SizeTable`.
pub struct SizeTable {
    pub sizes: Chunk<usize>,

    /// Construct an empty `SizeTable`.
    pub static fn new(): SizeTable {
        return SizeTable {
            sizes: Chunk<usize>.new(),
        };
    }

    /// Construct a `SizeTable` with a single child of length `size`.
    pub static fn unit(size: usize): SizeTable {
        return SizeTable {
            sizes: Chunk<usize>.unit(size),
        };
    }

    /// Construct a `SizeTable` from a slice of individual child lengths (converted to cumulative sums).
    pub static fn fromChildLengths(lengths: []const usize): !SizeTable {
        let tbl = SizeTable.new();
        let acc: usize = 0;
        let i: usize = 0;
        while (i < lengths.len) {
            acc += lengths[i];
            tbl.sizes.pushBack(acc) catch return ImError.CapacityExceeded;
            i += 1;
        }
        return tbl;
    }

    /// Clone this `SizeTable`.
    pub fn clone(): SizeTable {
        return SizeTable {
            sizes: _.sizes.clone(),
        };
    }

    /// Number of children tracked by this size table.
    pub fn len(): usize {
        return _.sizes.len();
    }

    /// Return true if no children are tracked.
    pub fn isEmpty(): bool {
        return _.sizes.isEmpty();
    }

    /// Return the total number of elements across all children.
    pub fn totalSize(): usize {
        const n = _.sizes.len();
        if (n == 0) return 0;
        return _.sizes.asSlice()[n - 1];
    }

    /// Return the cumulative end offset of child `child_idx`.
    pub fn cumulativeAt(child_idx: usize): usize {
        return _.sizes.asSlice()[child_idx];
    }

    /// Return the individual length of child `child_idx`.
    pub fn childSize(child_idx: usize): usize {
        const sl = _.sizes.asSlice();
        if (child_idx == 0) return sl[0];
        return sl[child_idx] - sl[child_idx - 1];
    }

    /// Return the starting offset of child `child_idx`.
    pub fn childStart(child_idx: usize): usize {
        if (child_idx == 0) return 0;
        return _.sizes.asSlice()[child_idx - 1];
    }

    /// Locate which child contains `index` and compute the local offset within that child.
    /// Uses binary search over the monotonically increasing cumulative sums.
    pub fn indexOf(index: usize): !SizeTableIndex {
        const sl = _.sizes.asSlice();
        if (sl.len == 0 || index >= sl[sl.len - 1]) {
            return ImError.IndexOutOfBounds;
        }
        let lo: usize = 0;
        let hi: usize = sl.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (index < sl[mid]) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        const prev: usize = if (lo == 0) 0 else sl[lo - 1];
        return SizeTableIndex {
            child_index: lo,
            local_offset: index - prev,
        };
    }

    /// Push a new child of length `size` onto the left or right end of the table.
    pub fn push(*_, side: Side, size: usize): !void {
        switch (side) {
            .Right => {
                const prev = _.totalSize();
                _.sizes.pushBack(prev + size) catch return ImError.CapacityExceeded;
            },
            .Left => {
                let sl = _.sizes.asMutSlice();
                let i: usize = 0;
                while (i < sl.len) {
                    sl[i] += size;
                    i += 1;
                }
                _.sizes.pushFront(size) catch return ImError.CapacityExceeded;
            },
        }
    }

    /// Pop a child from the left or right end and return its individual length.
    pub fn pop(*_, side: Side): usize? {
        const n = _.sizes.len();
        if (n == 0) return null;
        switch (side) {
            .Right => {
                const removed_size = _.childSize(n - 1);
                * = _.sizes.popBack();
                return removed_size;
            },
            .Left => {
                const removed_size = _.sizes.popFront() ?? return null;
                let sl = _.sizes.asMutSlice();
                let i: usize = 0;
                while (i < sl.len) {
                    sl[i] -= removed_size;
                    i += 1;
                }
                return removed_size;
            },
        }
    }

    /// Adjust the cumulative sums starting from `child_idx` by adding `delta`.
    pub fn addDeltaFrom(*_, child_idx: usize, delta: usize) {
        let sl = _.sizes.asMutSlice();
        let i = child_idx;
        while (i < sl.len) {
            sl[i] += delta;
            i += 1;
        }
    }

    /// Adjust the cumulative sums starting from `child_idx` by subtracting `delta`.
    pub fn subDeltaFrom(*_, child_idx: usize, delta: usize) {
        let sl = _.sizes.asMutSlice();
        let i = child_idx;
        while (i < sl.len) {
            sl[i] -= delta;
            i += 1;
        }
    }

    /// Split this `SizeTable` at `child_idx`, returning the right half with rebased sums.
    pub fn splitOff(*_, child_idx: usize): !SizeTable {
        const base: usize = if (child_idx == 0) 0 else _.sizes.asSlice()[child_idx - 1];
        let right_chunk = _.sizes.splitOff(child_idx) catch return ImError.IndexOutOfBounds;
        let rsl = right_chunk.asMutSlice();
        let i: usize = 0;
        while (i < rsl.len) {
            rsl[i] -= base;
            i += 1;
        }
        return SizeTable { sizes: right_chunk };
    }

    /// Append `other` to the right end of this `SizeTable`, rebasing `other`'s cumulative sums.
    pub fn append(*_, other: *SizeTable): !void {
        const base = _.totalSize();
        let osl = other.sizes.asMutSlice();
        let i: usize = 0;
        while (i < osl.len) {
            osl[i] += base;
            i += 1;
        }
        _.sizes.append(&other.sizes) catch return ImError.CapacityExceeded;
    }

    /// Check whether this `SizeTable` is actually dense for a given `level`.
    pub fn isDenseForLevel(level: usize): bool {
        if (level == 0) return true;
        const expected = rrbLevelSize(level);
        const sl = _.sizes.asSlice();
        if (sl.len <= 1) return true;
        let i: usize = 0;
        while (i + 1 < sl.len) {
            const sz = if (i == 0) sl[0] else (sl[i] - sl[i - 1]);
            if (sz != expected) return false;
            i += 1;
        }
        return true;
    }
}

/// Tag classifying an RRB-tree node.
pub enum RrbNodeKind {
    Empty,
    Leaf,
    Internal,
}

/// Result of pushing a leaf chunk into an RRB-tree node.
/// Mirrors `im::nodes::rrb::PushResult`.
pub enum RrbPushStatus {
    Done,
    Full,
}

/// Return value from `RrbNode.pushChunk`.
pub struct RrbPushResult<A> {
    pub status: RrbPushStatus,
    pub overflow: RefBox<RrbNode<A> >?,
}

/// Result of popping a leaf chunk from an RRB-tree node.
/// Mirrors `im::nodes::rrb::PopResult`.
pub enum RrbPopStatus {
    Done,
    Drained,
    Empty,
}

/// Return value from `RrbNode.popChunk`.
pub struct RrbPopResult<A> {
    pub status: RrbPopStatus,
    pub chunk: RefBox<Chunk<A> >?,
}

/// Result of splitting an RRB-tree node at an element index.
/// Mirrors `im::nodes::rrb::SplitOut`.
pub struct RrbSplitResult<A> {
    pub left: RefBox<RrbNode<A> >,
    pub right: RefBox<RrbNode<A> >,
}

/// Result of looking up the leaf chunk containing a target index (read-only).
pub struct RrbChunkLookup<A> {
    pub chunk: *const Chunk<A>,
    pub chunk_start: usize,
    pub chunk_end: usize,
    pub local_index: usize,
}

/// Result of looking up the leaf chunk containing a target index (mutable, copy-on-write).
pub struct RrbChunkLookupMut<A> {
    pub chunk: *Chunk<A>,
    pub chunk_start: usize,
    pub chunk_end: usize,
    pub local_index: usize,
}

/// Helper to clone a `SizeTable` for `RefBox.makeMutWith`.
fn cloneSizeTable(src: *const SizeTable, allocator: std.mem.Allocator): ImError!SizeTable {
    * = allocator;
    return src.clone();
}

/// Wrapper holding a `Chunk` of child `RrbNode<A>` handles (avoids deeply nested generic angle brackets).
pub struct RrbChildren<A> {
    pub chunk: Chunk<RefBox<RrbNode<A> > >,
}

/// Persistent RRB-tree node supporting O(1) structural sharing via `RefBox`,
/// O(log_64 n) random access and update, O(1) amortized push/pop, and
/// O(log_64 n) split and concatenation.
///
/// Mirrors `im::nodes::rrb::Node<A>`.
pub struct RrbNode<A> {
    pub kind: RrbNodeKind,
    pub level: usize,
    pub total_len: usize,
    pub leaf: RefBox<Chunk<A> >?,
    pub children: RefBox<RrbChildren<A> >?,
    pub sizes: RefBox<SizeTable>?,

    /// Construct an empty RRB-tree node.
    pub static fn empty(): RrbNode<A> {
        return RrbNode<A> {
            kind: RrbNodeKind.Empty,
            level: 0,
            total_len: 0,
            leaf: null,
            children: null,
            sizes: null,
        };
    }

    /// Allocate a new empty `RefBox<RrbNode<A> >`.
    pub static fn newEmpty(allocator: std.mem.Allocator): !RefBox<RrbNode<A> > {
        return RefBox<RrbNode<A> >.new(allocator, RrbNode<A>.empty());
    }

    /// Construct a level-0 leaf node wrapping an existing `RefBox<Chunk<A> >`.
    pub static fn fromLeafRef(allocator: std.mem.Allocator, leaf_ref: RefBox<Chunk<A> >): !RefBox<RrbNode<A> > {
        const n = leaf_ref.get().len();
        return RefBox<RrbNode<A> >.new(allocator, RrbNode<A> {
            kind: RrbNodeKind.Leaf,
            level: 0,
            total_len: n,
            leaf: leaf_ref,
            children: null,
            sizes: null,
        });
    }

    /// Construct a level-0 leaf node from an owned `Chunk<A>`.
    pub static fn fromLeafChunk(allocator: std.mem.Allocator, chunk: Chunk<A>): !RefBox<RrbNode<A> > {
        const leaf_ref = try RefBox<Chunk<A> >.new(allocator, chunk);
        return RrbNode<A>.fromLeafRef(allocator, leaf_ref);
    }

    /// Construct an internal node at `level >= 1` from a single child node.
    pub static fn singleParent(allocator: std.mem.Allocator, level: usize, child: RefBox<RrbNode<A> >): !RefBox<RrbNode<A> > {
        const child_len = child.get().total_len;
        const children_chunk = Chunk<RefBox<RrbNode<A> > >.unit(child);
        const children_ref = try RefBox<RrbChildren<A> >.new(allocator, RrbChildren<A> { chunk: children_chunk });
        return RefBox<RrbNode<A> >.new(allocator, RrbNode<A> {
            kind: RrbNodeKind.Internal,
            level: level,
            total_len: child_len,
            leaf: null,
            children: children_ref,
            sizes: null,
        });
    }

    /// Construct an internal node at `level >= 1` from two child nodes.
    pub static fn pairParent(
        allocator: std.mem.Allocator,
        level: usize,
        left_child: RefBox<RrbNode<A> >,
        right_child: RefBox<RrbNode<A> >,
    ): !RefBox<RrbNode<A> > {
        const left_len = left_child.get().total_len;
        const right_len = right_child.get().total_len;
        const children_chunk = Chunk<RefBox<RrbNode<A> > >.pair(left_child, right_child);
        const children_ref = try RefBox<RrbChildren<A> >.new(allocator, RrbChildren<A> { chunk: children_chunk });

        let sizes_opt: RefBox<SizeTable>? = null;
        const expected = rrbLevelSize(level);
        if (left_len != expected) {
            const lens: [2]usize = [left_len, right_len];
            const tbl = try SizeTable.fromChildLengths(&lens);
            sizes_opt = try RefBox<SizeTable>.new(allocator, tbl);
        }

        return RefBox<RrbNode<A> >.new(allocator, RrbNode<A> {
            kind: RrbNodeKind.Internal,
            level: level,
            total_len: left_len + right_len,
            leaf: null,
            children: children_ref,
            sizes: sizes_opt,
        });
    }

    /// Clone an `RrbNode<A>` shallowly, incrementing refcounts of its child pointers.
    pub fn cloneShallow(): RrbNode<A> {
        let out_leaf: RefBox<Chunk<A> >? = null;
        if (lf := _.leaf) {
            out_leaf = lf.cloneRef();
        }
        let out_children: RefBox<RrbChildren<A> >? = null;
        if (ch := _.children) {
            out_children = ch.cloneRef();
        }
        let out_sizes: RefBox<SizeTable>? = null;
        if (sz := _.sizes) {
            out_sizes = sz.cloneRef();
        }
        return RrbNode<A> {
            kind: _.kind,
            level: _.level,
            total_len: _.total_len,
            leaf: out_leaf,
            children: out_children,
            sizes: out_sizes,
        };
    }

    /// Deep-clone a children chunk, bumping refcounts on every child `RefBox<RrbNode<A> >`.
    static fn cloneChildrenChunk(src: *const Chunk<RefBox<RrbNode<A> > >): Chunk<RefBox<RrbNode<A> > > {
        let out = Chunk<RefBox<RrbNode<A> > >.new();
        const sl = src.asSlice();
        let i: usize = 0;
        while (i < sl.len) {
            out.pushBack(sl[i].cloneRef()) catch break;
            i += 1;
        }
        return out;
    }

    /// Copy-on-write helper for an `RrbNode<A>` handle.
    pub static fn makeNodeMut(node_ref: *RefBox<RrbNode<A> >, allocator: std.mem.Allocator): !*RrbNode<A> {
        if (node_ref.refCount() > 1) {
            const cloned = node_ref.get().cloneShallow();
            const fresh = try RefBox<RrbNode<A> >.new(allocator, cloned);
            node_ref.release(allocator);
            node_ref.* = fresh;
        }
        return &node_ref.inner.value;
    }

    /// Copy-on-write helper for the children chunk of an internal node.
    pub fn makeChildrenMut(*_, allocator: std.mem.Allocator): !*Chunk<RefBox<RrbNode<A> > > {
        if (ch_ref := _.children) {
            let mut_ref = ch_ref;
            if (mut_ref.refCount() > 1) {
                const cloned_chunk = RrbNode<A>.cloneChildrenChunk(&mut_ref.get().chunk);
                const fresh = try RefBox<RrbChildren<A> >.new(allocator, RrbChildren<A> { chunk: cloned_chunk });
                mut_ref.release(allocator);
                _.children = fresh;
                return &_.children.?.inner.value.chunk;
            }
            return &_.children.?.inner.value.chunk;
        }
        return ImError.InvalidTreeState;
    }

    /// Copy-on-write helper for the leaf chunk of a leaf node.
    pub fn makeLeafMut(*_, allocator: std.mem.Allocator): !*Chunk<A> {
        if (lf_ref := _.leaf) {
            let mut_ref = lf_ref;
            if (mut_ref.refCount() > 1) {
                const cloned = mut_ref.get().clone();
                const fresh = try RefBox<Chunk<A> >.new(allocator, cloned);
                mut_ref.release(allocator);
                _.leaf = fresh;
                return &_.leaf.?.inner.value;
            }
            return &_.leaf.?.inner.value;
        }
        return ImError.InvalidTreeState;
    }

    /// Copy-on-write helper for the `SizeTable` of an internal node.
    pub fn makeSizesMut(*_, allocator: std.mem.Allocator): !*SizeTable {
        if (sz_ref := _.sizes) {
            let mut_ref = sz_ref;
            const ptr = try mut_ref.makeMutWith(allocator, cloneSizeTable);
            _.sizes = mut_ref;
            return ptr;
        }
        // Build a size table from current children lengths on demand
        if (ch_ref := _.children) {
            const sl = ch_ref.get().chunk.asSlice();
            let tbl = SizeTable.new();
            let acc: usize = 0;
            let i: usize = 0;
            while (i < sl.len) {
                acc += sl[i].get().total_len;
                tbl.sizes.pushBack(acc) catch return ImError.CapacityExceeded;
                i += 1;
            }
            const fresh = try RefBox<SizeTable>.new(allocator, tbl);
            _.sizes = fresh;
            return &_.sizes.?.inner.value;
        }
        return ImError.InvalidTreeState;
    }

    /// Release all references owned by this node recursively when its refcount reaches 0.
    pub static fn releaseNode(node_ref: *RefBox<RrbNode<A> >, allocator: std.mem.Allocator) {
        if (node_ref.refCount() > 1) {
            node_ref.inner.strong -= 1;
            return;
        }
        const node = &node_ref.inner.value;
        if (lf := node.leaf) {
            let mut_lf = lf;
            mut_lf.release(allocator);
        }
        if (sz := node.sizes) {
            let mut_sz = sz;
            mut_sz.release(allocator);
        }
        if (ch := node.children) {
            let mut_ch = ch;
            if (mut_ch.refCount() == 1) {
                let sl = mut_ch.inner.value.chunk.asMutSlice();
                let i: usize = 0;
                while (i < sl.len) {
                    RrbNode<A>.releaseNode(&sl[i], allocator);
                    i += 1;
                }
            }
            mut_ch.release(allocator);
        }
        unsafe { allocator.destroy(node_ref.inner); }
    }

    /// Return the total number of elements stored in this subtree.
    pub fn len(): usize {
        return _.total_len;
    }

    /// Return true if this subtree contains zero elements.
    pub fn isEmpty(): bool {
        return _.total_len == 0 || _.kind == RrbNodeKind.Empty;
    }

    /// Return true if this node is a level-0 leaf node.
    pub fn isLeaf(): bool {
        return _.kind == RrbNodeKind.Leaf;
    }

    /// Return true if this internal node has no relaxed `SizeTable` (dense radix indexing).
    pub fn isDense(): bool {
        return _.sizes == null;
    }

    /// Return the number of direct children of this internal node (or 0 for leaf/empty).
    pub fn numberOfChildren(): usize {
        if (ch := _.children) {
            return ch.get().chunk.len();
        }
        return 0;
    }

    /// Return true if this internal node already has `VECTOR_CHUNK_SIZE` children.
    pub fn isFull(): bool {
        return _.numberOfChildren() >= VECTOR_CHUNK_SIZE;
    }

    /// Locate the child index and local offset for `index` within this internal node.
    pub fn resolveChild(index: usize): !SizeTableIndex {
        if (index >= _.total_len) return ImError.IndexOutOfBounds;
        if (sz := _.sizes) {
            return sz.get().indexOf(index);
        }
        const child_idx = rrbDenseIndex(_.level, index);
        const local_off = rrbDenseOffset(_.level, index);
        return SizeTableIndex {
            child_index: child_idx,
            local_offset: local_off,
        };
    }

    /// Lookup the element at `index` (read-only) starting from `root`.
    pub static fn getAt(root: *const RrbNode<A>, index: usize): (*const A)? {
        if (index >= root.total_len) return null;
        let cur: *const RrbNode<A> = root;
        let idx = index;
        while (cur.kind == RrbNodeKind.Internal) {
            const loc = cur.resolveChild(idx) catch return null;
            const ch_ref = cur.children ?? return null;
            const sl = ch_ref.get().chunk.asSlice();
            if (loc.child_index >= sl.len) return null;
            cur = sl[loc.child_index].get();
            idx = loc.local_offset;
        }
        if (cur.kind != RrbNodeKind.Leaf) return null;
        const lf_ref = cur.leaf ?? return null;
        const sl = lf_ref.get().asSlice();
        if (idx >= sl.len) return null;
        return &sl[idx];
    }

    /// Lookup the leaf chunk containing `index` along with its global `[chunk_start, chunk_end)` range.
    /// Used by `Focus<A>` for O(1) sequential access within cached chunks.
    pub static fn lookupChunkAt(root: *const RrbNode<A>, index: usize, base_offset: usize): !RrbChunkLookup<A> {
        if (index >= root.total_len) return ImError.IndexOutOfBounds;
        let cur: *const RrbNode<A> = root;
        let idx = index;
        let start = base_offset;
        while (cur.kind == RrbNodeKind.Internal) {
            const loc = try cur.resolveChild(idx);
            const ch_ref = cur.children ?? return ImError.InvalidTreeState;
            const sl = ch_ref.get().chunk.asSlice();
            if (loc.child_index >= sl.len) return ImError.IndexOutOfBounds;
            start += idx - loc.local_offset;
            cur = sl[loc.child_index].get();
            idx = loc.local_offset;
        }
        if (cur.kind != RrbNodeKind.Leaf) return ImError.InvalidTreeState;
        const lf_ref = cur.leaf ?? return ImError.InvalidTreeState;
        const chunk_ptr = lf_ref.get();
        return RrbChunkLookup<A> {
            chunk: chunk_ptr,
            chunk_start: start,
            chunk_end: start + chunk_ptr.len(),
            local_index: idx,
        };
    }

    /// Lookup the leaf chunk containing `index` with copy-on-write path cloning.
    /// Used by `FocusMut<A>` and `Vector.getMut` / `Vector.set`.
    pub static fn lookupChunkMut(
        node_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        index: usize,
        base_offset: usize,
    ): !RrbChunkLookupMut<A> {
        if (index >= node_ref.get().total_len) return ImError.IndexOutOfBounds;
        let cur_ref = node_ref;
        let idx = index;
        let start = base_offset;
        while (cur_ref.get().kind == RrbNodeKind.Internal) {
            const cur = try RrbNode<A>.makeNodeMut(cur_ref, allocator);
            const loc = try cur.resolveChild(idx);
            const ch_chunk = try cur.makeChildrenMut(allocator);
            const sl = ch_chunk.asMutSlice();
            if (loc.child_index >= sl.len) return ImError.IndexOutOfBounds;
            start += idx - loc.local_offset;
            cur_ref = &sl[loc.child_index];
            idx = loc.local_offset;
        }
        const leaf_node = try RrbNode<A>.makeNodeMut(cur_ref, allocator);
        if (leaf_node.kind != RrbNodeKind.Leaf) return ImError.InvalidTreeState;
        const chunk_ptr = try leaf_node.makeLeafMut(allocator);
        return RrbChunkLookupMut<A> {
            chunk: chunk_ptr,
            chunk_start: start,
            chunk_end: start + chunk_ptr.len(),
            local_index: idx,
        };
    }

    /// Push a leaf chunk onto the left or right side of this RRB-tree subtree.
    /// If the subtree at this level is full, returns `RrbPushStatus.Full` with an
    /// overflow sibling node of the same level so the caller can grow the tree height.
    pub static fn pushChunk(
        node_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        side: Side,
        leaf_chunk: RefBox<Chunk<A> >,
    ): !RrbPushResult<A> {
        const cur_kind = node_ref.get().kind;
        if (cur_kind == RrbNodeKind.Empty) {
            const leaf_node = try RrbNode<A>.fromLeafRef(allocator, leaf_chunk);
            RrbNode<A>.releaseNode(node_ref, allocator);
            node_ref.* = leaf_node;
            return RrbPushResult<A> {
                status: RrbPushStatus.Done,
                overflow: null,
            };
        }

        if (cur_kind == RrbNodeKind.Leaf) {
            const leaf_node = try RrbNode<A>.fromLeafRef(allocator, leaf_chunk);
            return RrbPushResult<A> {
                status: RrbPushStatus.Full,
                overflow: leaf_node,
            };
        }

        const node = try RrbNode<A>.makeNodeMut(node_ref, allocator);
        const level = node.level;
        const added_len = leaf_chunk.get().len();

        if (level == 1) {
            // Direct parent of leaf nodes
            const ch_chunk = try node.makeChildrenMut(allocator);
            if (ch_chunk.len() < VECTOR_CHUNK_SIZE) {
                const new_leaf = try RrbNode<A>.fromLeafRef(allocator, leaf_chunk);
                const was_dense = node.sizes == null;
                switch (side) {
                    .Right => {
                        if (was_dense && ch_chunk.len() > 0) {
                            const last_len = ch_chunk.asSlice()[ch_chunk.len() - 1].get().total_len;
                            if (last_len != VECTOR_CHUNK_SIZE) {
                                * = try node.makeSizesMut(allocator);
                            }
                        }
                        ch_chunk.pushBack(new_leaf) catch return ImError.CapacityExceeded;
                        if (node.sizes != null) {
                            const tbl = try node.makeSizesMut(allocator);
                            try tbl.push(Side.Right, added_len);
                        }
                    },
                    .Left => {
                        if (was_dense && added_len != VECTOR_CHUNK_SIZE) {
                            * = try node.makeSizesMut(allocator);
                        }
                        ch_chunk.pushFront(new_leaf) catch return ImError.CapacityExceeded;
                        if (node.sizes != null) {
                            const tbl = try node.makeSizesMut(allocator);
                            try tbl.push(Side.Left, added_len);
                        }
                    },
                }
                node.total_len += added_len;
                return RrbPushResult<A> {
                    status: RrbPushStatus.Done,
                    overflow: null,
                };
            } else {
                const new_leaf = try RrbNode<A>.fromLeafRef(allocator, leaf_chunk);
                const overflow_parent = try RrbNode<A>.singleParent(allocator, 1, new_leaf);
                return RrbPushResult<A> {
                    status: RrbPushStatus.Full,
                    overflow: overflow_parent,
                };
            }
        }

        // level > 1: recurse into edge child
        const ch_chunk = try node.makeChildrenMut(allocator);
        const child_count = ch_chunk.len();
        if (child_count == 0) return ImError.InvalidTreeState;
        const edge_idx: usize = if (side == Side.Left) 0 else (child_count - 1);
        const edge_child = &ch_chunk.asMutSlice()[edge_idx];
        const sub_res = try RrbNode<A>.pushChunk(edge_child, allocator, side, leaf_chunk);

        if (sub_res.status == RrbPushStatus.Done) {
            if (node.sizes != null) {
                const tbl = try node.makeSizesMut(allocator);
                tbl.addDeltaFrom(edge_idx, added_len);
            } else if (side == Side.Left) {
                // Pushing on the left of a dense node may invalidate dense invariant
                const expected = rrbLevelSize(level);
                if (ch_chunk.asSlice()[0].get().total_len != expected) {
                    * = try node.makeSizesMut(allocator);
                }
            }
            node.total_len += added_len;
            return RrbPushResult<A> {
                status: RrbPushStatus.Done,
                overflow: null,
            };
        }

        // Edge child overflowed; try inserting the overflow sibling here
        const overflow_child = sub_res.overflow ?? return ImError.InvalidTreeState;
        if (ch_chunk.len() < VECTOR_CHUNK_SIZE) {
            const ov_len = overflow_child.get().total_len;
            switch (side) {
                .Right => {
                    if (node.sizes == null) {
                        const prev_len = ch_chunk.asSlice()[ch_chunk.len() - 1].get().total_len;
                        if (prev_len != rrbLevelSize(level)) {
                            * = try node.makeSizesMut(allocator);
                        }
                    }
                    ch_chunk.pushBack(overflow_child) catch return ImError.CapacityExceeded;
                    if (node.sizes != null) {
                        const tbl = try node.makeSizesMut(allocator);
                        try tbl.push(Side.Right, ov_len);
                    }
                },
                .Left => {
                    if (node.sizes == null && ov_len != rrbLevelSize(level)) {
                        * = try node.makeSizesMut(allocator);
                    }
                    ch_chunk.pushFront(overflow_child) catch return ImError.CapacityExceeded;
                    if (node.sizes != null) {
                        const tbl = try node.makeSizesMut(allocator);
                        try tbl.push(Side.Left, ov_len);
                    }
                },
            }
            node.total_len += ov_len;
            return RrbPushResult<A> {
                status: RrbPushStatus.Done,
                overflow: null,
            };
        }

        const overflow_parent = try RrbNode<A>.singleParent(allocator, level, overflow_child);
        return RrbPushResult<A> {
            status: RrbPushStatus.Full,
            overflow: overflow_parent,
        };
    }

    /// Push a leaf chunk at the root, automatically growing the tree height if needed.
    pub static fn pushChunkRoot(
        root_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        side: Side,
        leaf_chunk: RefBox<Chunk<A> >,
    ): !void {
        const res = try RrbNode<A>.pushChunk(root_ref, allocator, side, leaf_chunk);
        if (res.status == RrbPushStatus.Full) {
            const overflow = res.overflow ?? return ImError.InvalidTreeState;
            const new_level = root_ref.get().level + 1;
            const old_root = root_ref.*;
            const new_root = switch (side) {
                .Right => try RrbNode<A>.pairParent(allocator, new_level, old_root, overflow),
                .Left => try RrbNode<A>.pairParent(allocator, new_level, overflow, old_root),
            };
            root_ref.* = new_root;
        }
    }

    /// Pop the leftmost or rightmost leaf chunk from this subtree.
    pub static fn popChunk(
        node_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        side: Side,
    ): !RrbPopResult<A> {
        const cur_kind = node_ref.get().kind;
        if (cur_kind == RrbNodeKind.Empty) {
            return RrbPopResult<A> {
                status: RrbPopStatus.Empty,
                chunk: null,
            };
        }
        if (cur_kind == RrbNodeKind.Leaf) {
            const lf = node_ref.get().leaf ?? return ImError.InvalidTreeState;
            const popped_ref = lf.cloneRef();
            const empty_node = try RrbNode<A>.newEmpty(allocator);
            RrbNode<A>.releaseNode(node_ref, allocator);
            node_ref.* = empty_node;
            return RrbPopResult<A> {
                status: RrbPopStatus.Drained,
                chunk: popped_ref,
            };
        }

        const node = try RrbNode<A>.makeNodeMut(node_ref, allocator);
        const ch_chunk = try node.makeChildrenMut(allocator);
        if (ch_chunk.isEmpty()) {
            return RrbPopResult<A> {
                status: RrbPopStatus.Empty,
                chunk: null,
            };
        }

        const edge_idx: usize = if (side == Side.Left) 0 else (ch_chunk.len() - 1);
        const edge_child = &ch_chunk.asMutSlice()[edge_idx];
        const sub = try RrbNode<A>.popChunk(edge_child, allocator, side);

        if (sub.status == RrbPopStatus.Empty) {
            return sub;
        }

        const popped_chunk = sub.chunk ?? return ImError.InvalidTreeState;
        const popped_len = popped_chunk.get().len();

        if (sub.status == RrbPopStatus.Drained) {
            // Remove the now-empty edge child
            let removed_child = switch (side) {
                .Left => ch_chunk.popFront() ?? return ImError.InvalidTreeState,
                .Right => ch_chunk.popBack() ?? return ImError.InvalidTreeState,
            };
            RrbNode<A>.releaseNode(&removed_child, allocator);

            if (node.sizes != null) {
                const tbl = try node.makeSizesMut(allocator);
                * = tbl.pop(side);
            } else if (side == Side.Left && ch_chunk.len() > 0) {
                // Removing from the left of a dense node leaves remaining children aligned
                // unless the new first child is underfull.
                const first_len = ch_chunk.asSlice()[0].get().total_len;
                if (ch_chunk.len() > 1 && first_len != rrbLevelSize(node.level)) {
                    * = try node.makeSizesMut(allocator);
                }
            }

            node.total_len -= popped_len;
            if (ch_chunk.isEmpty()) {
                return RrbPopResult<A> {
                    status: RrbPopStatus.Drained,
                    chunk: popped_chunk,
                };
            }
            return RrbPopResult<A> {
                status: RrbPopStatus.Done,
                chunk: popped_chunk,
            };
        }

        // Edge child still has elements
        if (node.sizes != null) {
            const tbl = try node.makeSizesMut(allocator);
            tbl.subDeltaFrom(edge_idx, popped_len);
        } else if (side == Side.Left && ch_chunk.len() > 1) {
            * = try node.makeSizesMut(allocator);
        }
        node.total_len -= popped_len;
        return RrbPopResult<A> {
            status: RrbPopStatus.Done,
            chunk: popped_chunk,
        };
    }

    /// Pop a leaf chunk from the root and collapse any redundant single-child root levels.
    pub static fn popChunkRoot(
        root_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        side: Side,
    ): !RefBox<Chunk<A> >? {
        const res = try RrbNode<A>.popChunk(root_ref, allocator, side);
        if (res.status == RrbPopStatus.Empty) return null;
        if (res.status == RrbPopStatus.Drained) {
            const empty_node = try RrbNode<A>.newEmpty(allocator);
            RrbNode<A>.releaseNode(root_ref, allocator);
            root_ref.* = empty_node;
            return res.chunk;
        }
        try RrbNode<A>.collapseRoot(root_ref, allocator);
        return res.chunk;
    }

    /// Collapse redundant single-child internal root levels (`levelDown`).
    pub static fn collapseRoot(root_ref: *RefBox<RrbNode<A> >, allocator: std.mem.Allocator): !void {
        while (root_ref.get().kind == RrbNodeKind.Internal && root_ref.get().numberOfChildren() == 1) {
            const ch_ref = root_ref.get().children ?? break;
            const only_child = ch_ref.get().chunk.asSlice()[0].cloneRef();
            RrbNode<A>.releaseNode(root_ref, allocator);
            root_ref.* = only_child;
        }
        if (root_ref.get().kind == RrbNodeKind.Internal && root_ref.get().numberOfChildren() == 0) {
            const empty_node = try RrbNode<A>.newEmpty(allocator);
            RrbNode<A>.releaseNode(root_ref, allocator);
            root_ref.* = empty_node;
        }
    }

    /// Split a subtree at element index `index`, returning `(left, right)` where
    /// `left` holds `[0, index)` and `right` holds `[index, len)`.
    pub static fn split(
        node_ref: *RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        index: usize,
    ): !RrbSplitResult<A> {
        const total = node_ref.get().total_len;
        if (index > total) return ImError.IndexOutOfBounds;
        if (index == 0) {
            const empty_left = try RrbNode<A>.newEmpty(allocator);
            return RrbSplitResult<A> {
                left: empty_left,
                right: node_ref.cloneRef(),
            };
        }
        if (index == total) {
            const empty_right = try RrbNode<A>.newEmpty(allocator);
            return RrbSplitResult<A> {
                left: node_ref.cloneRef(),
                right: empty_right,
            };
        }

        if (node_ref.get().kind == RrbNodeKind.Leaf) {
            const lf = node_ref.get().leaf ?? return ImError.InvalidTreeState;
            let left_chunk = lf.get().clone();
            const right_chunk = left_chunk.splitOff(index) catch return ImError.IndexOutOfBounds;
            const left_node = try RrbNode<A>.fromLeafChunk(allocator, left_chunk);
            const right_node = try RrbNode<A>.fromLeafChunk(allocator, right_chunk);
            return RrbSplitResult<A> {
                left: left_node,
                right: right_node,
            };
        }

        // Internal node split
        const loc = try node_ref.get().resolveChild(index);
        const ch_ref = node_ref.get().children ?? return ImError.InvalidTreeState;
        const sl = ch_ref.get().chunk.asSlice();
        const level = node_ref.get().level;

        let left_children = Chunk<RefBox<RrbNode<A> > >.new();
        let right_children = Chunk<RefBox<RrbNode<A> > >.new();

        // Children strictly before `loc.child_index` go to left
        let i: usize = 0;
        while (i < loc.child_index) {
            left_children.pushBack(sl[i].cloneRef()) catch return ImError.CapacityExceeded;
            i += 1;
        }

        // Split the straddling child if `loc.local_offset > 0`
        if (loc.local_offset == 0) {
            right_children.pushBack(sl[loc.child_index].cloneRef()) catch return ImError.CapacityExceeded;
        } else {
            let child_handle = sl[loc.child_index].cloneRef();
            const child_split = try RrbNode<A>.split(&child_handle, allocator, loc.local_offset);
            RrbNode<A>.releaseNode(&child_handle, allocator);
            if (!child_split.left.get().isEmpty()) {
                let lifted_left = try RrbNode<A>.raiseToLevel(child_split.left, allocator, level - 1);
                left_children.pushBack(lifted_left) catch return ImError.CapacityExceeded;
            } else {
                let tmp = child_split.left;
                RrbNode<A>.releaseNode(&tmp, allocator);
            }
            if (!child_split.right.get().isEmpty()) {
                let lifted_right = try RrbNode<A>.raiseToLevel(child_split.right, allocator, level - 1);
                right_children.pushBack(lifted_right) catch return ImError.CapacityExceeded;
            } else {
                let tmp = child_split.right;
                RrbNode<A>.releaseNode(&tmp, allocator);
            }
        }

        // Children strictly after `loc.child_index` go to right
        let j = loc.child_index + 1;
        while (j < sl.len) {
            right_children.pushBack(sl[j].cloneRef()) catch return ImError.CapacityExceeded;
            j += 1;
        }

        let left_node = try RrbNode<A>.fromChildrenChunk(allocator, level, left_children);
        let right_node = try RrbNode<A>.fromChildrenChunk(allocator, level, right_children);
        try RrbNode<A>.collapseRoot(&left_node, allocator);
        try RrbNode<A>.collapseRoot(&right_node, allocator);

        return RrbSplitResult<A> {
            left: left_node,
            right: right_node,
        };
    }

    /// Build an internal node at `level` from a `Chunk<RefBox<RrbNode<A> > >`, computing
    /// total length and attaching a `SizeTable` if the children are relaxed.
    pub static fn fromChildrenChunk(
        allocator: std.mem.Allocator,
        level: usize,
        children: Chunk<RefBox<RrbNode<A> > >,
    ): !RefBox<RrbNode<A> > {
        if (children.isEmpty()) {
            return RrbNode<A>.newEmpty(allocator);
        }
        const sl = children.asSlice();
        const expected = rrbLevelSize(level);
        let total: usize = 0;
        let is_dense = true;
        let i: usize = 0;
        while (i < sl.len) {
            const clen = sl[i].get().total_len;
            if (i + 1 < sl.len && clen != expected) {
                is_dense = false;
            }
            total += clen;
            i += 1;
        }

        let sizes_opt: RefBox<SizeTable>? = null;
        if (!is_dense) {
            let tbl = SizeTable.new();
            let acc: usize = 0;
            let k: usize = 0;
            while (k < sl.len) {
                acc += sl[k].get().total_len;
                tbl.sizes.pushBack(acc) catch return ImError.CapacityExceeded;
                k += 1;
            }
            sizes_opt = try RefBox<SizeTable>.new(allocator, tbl);
        }

        const ch_ref = try RefBox<RrbChildren<A> >.new(allocator, RrbChildren<A> { chunk: children });
        return RefBox<RrbNode<A> >.new(allocator, RrbNode<A> {
            kind: RrbNodeKind.Internal,
            level: level,
            total_len: total,
            leaf: null,
            children: ch_ref,
            sizes: sizes_opt,
        });
    }

    /// Wrap a node in single-child parent wrappers until its level reaches `target_level`.
    pub static fn raiseToLevel(
        node_ref: RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
        target_level: usize,
    ): !RefBox<RrbNode<A> > {
        let cur = node_ref;
        while (cur.get().level < target_level) {
            const next_lvl = cur.get().level + 1;
            cur = try RrbNode<A>.singleParent(allocator, next_lvl, cur);
        }
        return cur;
    }

    /// Concatenate two RRB-tree subtrees (`left` ++ `right`) in O(log_64 n) time
    /// with structural sharing and relaxed size tables where needed.
    /// Mirrors `im::nodes::rrb::Node::merge`.
    pub static fn merge(
        left_in: RefBox<RrbNode<A> >,
        right_in: RefBox<RrbNode<A> >,
        allocator: std.mem.Allocator,
    ): !RefBox<RrbNode<A> > {
        if (left_in.get().isEmpty()) {
            let tmp = left_in;
            RrbNode<A>.releaseNode(&tmp, allocator);
            return right_in;
        }
        if (right_in.get().isEmpty()) {
            let tmp = right_in;
            RrbNode<A>.releaseNode(&tmp, allocator);
            return left_in;
        }

        const left_level = left_in.get().level;
        const right_level = right_in.get().level;

        // Base case: both are leaves
        if (left_level == 0 && right_level == 0) {
            const l_chunk = left_in.get().leaf ?? return ImError.InvalidTreeState;
            const r_chunk = right_in.get().leaf ?? return ImError.InvalidTreeState;
            if (l_chunk.get().len() + r_chunk.get().len() <= VECTOR_CHUNK_SIZE) {
                let merged = l_chunk.get().clone();
                let r_copy = r_chunk.get().clone();
                merged.append(&r_copy) catch return ImError.CapacityExceeded;
                let tl = left_in;
                let tr = right_in;
                RrbNode<A>.releaseNode(&tl, allocator);
                RrbNode<A>.releaseNode(&tr, allocator);
                return RrbNode<A>.fromLeafChunk(allocator, merged);
            }
            return RrbNode<A>.pairParent(allocator, 1, left_in, right_in);
        }

        const max_level = if (left_level >= right_level) left_level else right_level;
        let left_raised = try RrbNode<A>.raiseToLevel(left_in, allocator, max_level);
        let right_raised = try RrbNode<A>.raiseToLevel(right_in, allocator, max_level);

        const l_ch = left_raised.get().children ?? return ImError.InvalidTreeState;
        const r_ch = right_raised.get().children ?? return ImError.InvalidTreeState;
        const l_sl = l_ch.get().chunk.asSlice();
        const r_sl = r_ch.get().chunk.asSlice();

        if (l_sl.len + r_sl.len <= VECTOR_CHUNK_SIZE) {
            let combined = Chunk<RefBox<RrbNode<A> > >.new();
            let i: usize = 0;
            while (i < l_sl.len) {
                combined.pushBack(l_sl[i].cloneRef()) catch return ImError.CapacityExceeded;
                i += 1;
            }
            let j: usize = 0;
            while (j < r_sl.len) {
                combined.pushBack(r_sl[j].cloneRef()) catch return ImError.CapacityExceeded;
                j += 1;
            }
            RrbNode<A>.releaseNode(&left_raised, allocator);
            RrbNode<A>.releaseNode(&right_raised, allocator);
            return RrbNode<A>.fromChildrenChunk(allocator, max_level, combined);
        }

        // Cannot fit in one parent at `max_level`: distribute evenly across two parents
        // and join them under a new root at `max_level + 1`.
        const total_children = l_sl.len + r_sl.len;
        const left_take = total_children / 2;

        let new_left_ch = Chunk<RefBox<RrbNode<A> > >.new();
        let new_right_ch = Chunk<RefBox<RrbNode<A> > >.new();

        let idx: usize = 0;
        while (idx < l_sl.len) {
            if (idx < left_take) {
                new_left_ch.pushBack(l_sl[idx].cloneRef()) catch return ImError.CapacityExceeded;
            } else {
                new_right_ch.pushBack(l_sl[idx].cloneRef()) catch return ImError.CapacityExceeded;
            }
            idx += 1;
        }
        let r_idx: usize = 0;
        while (r_idx < r_sl.len) {
            if (l_sl.len + r_idx < left_take) {
                new_left_ch.pushBack(r_sl[r_idx].cloneRef()) catch return ImError.CapacityExceeded;
            } else {
                new_right_ch.pushBack(r_sl[r_idx].cloneRef()) catch return ImError.CapacityExceeded;
            }
            r_idx += 1;
        }

        RrbNode<A>.releaseNode(&left_raised, allocator);
        RrbNode<A>.releaseNode(&right_raised, allocator);

        const new_left = try RrbNode<A>.fromChildrenChunk(allocator, max_level, new_left_ch);
        const new_right = try RrbNode<A>.fromChildrenChunk(allocator, max_level, new_right_ch);
        return RrbNode<A>.pairParent(allocator, max_level + 1, new_left, new_right);
    }

    /// Collect all leaf chunk pointers in left-to-right order into `out`.
    pub fn collectLeaves(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(*const Chunk<A>)): !void {
        if (_.kind == RrbNodeKind.Empty) return;
        if (_.kind == RrbNodeKind.Leaf) {
            if (lf := _.leaf) {
                out.append(allocator, lf.get()) catch return ImError.OutOfMemory;
            }
            return;
        }
        if (ch := _.children) {
            const sl = ch.get().chunk.asSlice();
            let i: usize = 0;
            while (i < sl.len) {
                try sl[i].get().collectLeaves(allocator, out);
                i += 1;
            }
        }
    }
}

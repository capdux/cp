// packages/im/src/vector/mod.cp
// Persistent immutable `Vector<A>` backed by a 3-tier representation (`Inline`, `Single`, `Full`)
// with an RRB-tree (`RrbNode<A>`) middle and O(1) structural-sharing clones.
// Ported from `im/src/vector/mod.rs` and `im/src/vector/pool.rs`.
const std = @import("std");
import { Chunk, Ordering, RangeBounds, SizeHint } from "sized-chunks";
import { VECTOR_CHUNK_SIZE, POOL_SIZE, ImError } from "../config.cp";
import { Side, RefBox, Pool, KeyOps, SearchResult, toRange } from "../util.cp";
import { RrbNode, RrbNodeKind } from "../nodes/rrb.cp";
import { VectorReprKind, VectorStorage, Focus, FocusMut } from "./focus.cp";
import { VectorSorter } from "./sort.cp";

/// Memory pool for `Vector<A>` chunks and RRB-tree nodes.
/// Mirrors `im::vector::RRBPool<A>`.
pub struct VectorPool<A> {
    pub chunk_pool: Pool<Chunk<A> >,
    pub node_pool: Pool<RrbNode<A> >,

    /// Construct a new `VectorPool<A>` with capacity `size`.
    pub static fn new(size: usize): VectorPool<A> {
        return VectorPool<A> {
            chunk_pool: Pool<Chunk<A> >.new(size),
            node_pool: Pool<RrbNode<A> >.new(size),
        };
    }

    /// Construct a `VectorPool<A>` using a custom allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator, size: usize): VectorPool<A> {
        return VectorPool<A> {
            chunk_pool: Pool<Chunk<A> >.withAllocator(allocator, size),
            node_pool: Pool<RrbNode<A> >.withAllocator(allocator, size),
        };
    }

    /// Default pool with `POOL_SIZE` (0).
    pub static fn default(): VectorPool<A> {
        return VectorPool<A>.new(POOL_SIZE);
    }

    /// Preallocate pooled chunks and nodes.
    pub fn fill(*_): !void {
        try _.chunk_pool.fill();
        try _.node_pool.fill();
    }

    /// Return the current number of cached chunks in the pool.
    pub fn poolSize(): usize {
        return _.chunk_pool.getPoolSize();
    }

    /// Release all pooled allocations.
    pub fn deinit(*_) {
        _.chunk_pool.deinit();
        _.node_pool.deinit();
    }
}

/// Persistent immutable sequence supporting O(1) structural-sharing clones,
/// amortized O(1) push/pop on both ends, O(log_64 n) random access, update,
/// split, and concatenation.
///
/// Mirrors `im::Vector<A>`.
pub struct Vector<A> {
    pub storage: VectorStorage<A>,

    /// Construct an empty `Vector<A>` using the default page allocator.
    pub static fn new(): Vector<A> {
        return Vector<A> {
            storage: VectorStorage<A>.empty(std.heap.page_allocator),
        };
    }

    /// Construct an empty `Vector<A>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator): Vector<A> {
        return Vector<A> {
            storage: VectorStorage<A>.empty(allocator),
        };
    }

    /// Construct an empty `Vector<A>` (matches `Default::default`).
    pub static fn default(): Vector<A> {
        return Vector<A>.new();
    }

    /// Construct a `Vector<A>` containing a single element.
    pub static fn unit(value: A): Vector<A> {
        let v = Vector<A>.new();
        v.storage.inline_chunk = Chunk<A>.unit(value);
        v.storage.total_len = 1;
        return v;
    }

    /// Construct a `Vector<A>` containing a single element using an explicit allocator.
    pub static fn unitWithAllocator(allocator: std.mem.Allocator, value: A): Vector<A> {
        let v = Vector<A>.withAllocator(allocator);
        v.storage.inline_chunk = Chunk<A>.unit(value);
        v.storage.total_len = 1;
        return v;
    }

    /// Construct a `Vector<A>` by copying elements from a slice.
    pub static fn fromSlice(items: []const A): !Vector<A> {
        return Vector<A>.fromSliceWithAllocator(std.heap.page_allocator, items);
    }

    /// Construct a `Vector<A>` from a slice with an explicit allocator.
    pub static fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: []const A): !Vector<A> {
        let v = Vector<A>.withAllocator(allocator);
        let i: usize = 0;
        while (i < items.len) {
            try v.pushBack(items[i]);
            i += 1;
        }
        return v;
    }

    /// Construct a `Vector<A>` from a single RRB-tree root node (internal helper).
    static fn fromRrbTree(allocator: std.mem.Allocator, root_in: RefBox<RrbNode<A> >): !Vector<A> {
        let root = root_in;
        const n = root.get().total_len;
        if (n == 0) {
            RrbNode<A>.releaseNode(&root, allocator);
            return Vector<A>.withAllocator(allocator);
        }
        if (root.get().kind == RrbNodeKind.Leaf) {
            const lf = root.get().leaf ?? return ImError.InvalidTreeState;
            const lf_ref = lf.cloneRef();
            RrbNode<A>.releaseNode(&root, allocator);
            return Vector<A> {
                storage: VectorStorage<A> {
                    kind: VectorReprKind.Single,
                    total_len: n,
                    inline_chunk: Chunk<A>.new(),
                    front_chunk: lf_ref,
                    middle_tree: null,
                    back_chunk: null,
                    allocator: allocator,
                },
            };
        }
        const empty_front = try RefBox<Chunk<A> >.new(allocator, Chunk<A>.new());
        const empty_back = try RefBox<Chunk<A> >.new(allocator, Chunk<A>.new());
        return Vector<A> {
            storage: VectorStorage<A> {
                kind: VectorReprKind.Full,
                total_len: n,
                inline_chunk: Chunk<A>.new(),
                front_chunk: empty_front,
                middle_tree: root,
                back_chunk: empty_back,
                allocator: allocator,
            },
        };
    }

    /// Clone this `Vector<A>` in O(1) via structural sharing (for heap tiers).
    /// Subsequent mutations on either copy trigger copy-on-write on only the modified path.
    pub fn clone(): Vector<A> {
        return Vector<A> {
            storage: _.storage.cloneStorage(),
        };
    }

    /// Release all heap-allocated nodes and chunks owned by this `Vector<A>`.
    pub fn deinit(*_) {
        _.storage.releaseStorage();
    }

    /// Discard all elements and reset to an empty inline `Vector<A>`.
    pub fn clear(*_) {
        _.storage.releaseStorage();
    }

    /// Return the number of elements in this `Vector<A>`.
    pub fn len(): usize {
        return _.storage.total_len;
    }

    /// Return true if this `Vector<A>` contains zero elements.
    pub fn isEmpty(): bool {
        return _.storage.total_len == 0;
    }

    /// Return true if this `Vector<A>` is currently stored inline without heap allocations.
    pub fn isInline(): bool {
        return _.storage.kind == VectorReprKind.Inline;
    }

    /// Pointer-identity check: returns true if both vectors share the exact same underlying
    /// heap storage (`im::Vector::ptr_eq`).
    pub fn ptrEq(other: *const Vector<A>): bool {
        if (_.storage.kind != other.storage.kind || _.storage.total_len != other.storage.total_len) {
            return false;
        }
        switch (_.storage.kind) {
            .Inline => return false,
            .Single => {
                const f1 = _.storage.front_chunk ?? return false;
                const f2 = other.storage.front_chunk ?? return false;
                return f1.ptrEq(f2);
            },
            .Full => {
                const f1 = _.storage.front_chunk ?? return false;
                const f2 = other.storage.front_chunk ?? return false;
                const m1 = _.storage.middle_tree ?? return false;
                const m2 = other.storage.middle_tree ?? return false;
                const b1 = _.storage.back_chunk ?? return false;
                const b2 = other.storage.back_chunk ?? return false;
                return f1.ptrEq(f2) && m1.ptrEq(m2) && b1.ptrEq(b2);
            },
        }
    }

    /// Promote `Inline` storage to `Single`, or `Single` to `Full` when full.
    fn promoteToFull(*_): !void {
        switch (_.storage.kind) {
            .Inline => {
                const f_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, _.storage.inline_chunk.clone());
                const m_ref = try RrbNode<A>.newEmpty(_.storage.allocator);
                const b_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.new());
                _.storage.inline_chunk.clear();
                _.storage.front_chunk = f_ref;
                _.storage.middle_tree = m_ref;
                _.storage.back_chunk = b_ref;
                _.storage.kind = VectorReprKind.Full;
            },
            .Single => {
                const m_ref = try RrbNode<A>.newEmpty(_.storage.allocator);
                const b_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.new());
                _.storage.middle_tree = m_ref;
                _.storage.back_chunk = b_ref;
                _.storage.kind = VectorReprKind.Full;
            },
            .Full => {},
        }
    }

    /// Promote `Inline` storage to `Single` with an empty front chunk when pushing at front.
    fn promoteToFullRight(*_): !void {
        switch (_.storage.kind) {
            .Inline => {
                const f_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.new());
                const m_ref = try RrbNode<A>.newEmpty(_.storage.allocator);
                const b_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, _.storage.inline_chunk.clone());
                _.storage.inline_chunk.clear();
                _.storage.front_chunk = f_ref;
                _.storage.middle_tree = m_ref;
                _.storage.back_chunk = b_ref;
                _.storage.kind = VectorReprKind.Full;
            },
            .Single => {
                const old_front = _.storage.front_chunk ?? return ImError.InvalidTreeState;
                const f_ref = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.new());
                const m_ref = try RrbNode<A>.newEmpty(_.storage.allocator);
                _.storage.front_chunk = f_ref;
                _.storage.middle_tree = m_ref;
                _.storage.back_chunk = old_front;
                _.storage.kind = VectorReprKind.Full;
            },
            .Full => {},
        }
    }

    /// Push `value` onto the back of this `Vector<A>` in amortized O(1) time.
    pub fn pushBack(*_, value: A): !void {
        switch (_.storage.kind) {
            .Inline => {
                if (_.storage.inline_chunk.len() < VECTOR_CHUNK_SIZE) {
                    _.storage.inline_chunk.pushBack(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                try _.promoteToFull();
                const back_ptr = try _.storage.makeBackMut();
                back_ptr.pushBack(value) catch return ImError.CapacityExceeded;
                _.storage.total_len += 1;
            },
            .Single => {
                const f_ref = _.storage.front_chunk ?? return ImError.InvalidTreeState;
                if (f_ref.get().len() < VECTOR_CHUNK_SIZE) {
                    const f_ptr = try _.storage.makeFrontMut();
                    f_ptr.pushBack(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                try _.promoteToFull();
                const back_ptr = try _.storage.makeBackMut();
                back_ptr.pushBack(value) catch return ImError.CapacityExceeded;
                _.storage.total_len += 1;
            },
            .Full => {
                const b_ref = _.storage.back_chunk ?? return ImError.InvalidTreeState;
                if (b_ref.get().len() < VECTOR_CHUNK_SIZE) {
                    const back_ptr = try _.storage.makeBackMut();
                    back_ptr.pushBack(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                // Back chunk is full: flush it into the middle RRB-tree and start a new back chunk
                const full_back = _.storage.back_chunk.?;
                const fresh_back = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.unit(value));
                _.storage.back_chunk = fresh_back;
                try RrbNode<A>.pushChunkRoot(&_.storage.middle_tree.?, _.storage.allocator, Side.Right, full_back);
                _.storage.total_len += 1;
            },
        }
    }

    /// Push `value` onto the front of this `Vector<A>` in amortized O(1) time.
    pub fn pushFront(*_, value: A): !void {
        switch (_.storage.kind) {
            .Inline => {
                if (_.storage.inline_chunk.len() < VECTOR_CHUNK_SIZE) {
                    _.storage.inline_chunk.pushFront(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                try _.promoteToFullRight();
                const front_ptr = try _.storage.makeFrontMut();
                front_ptr.pushFront(value) catch return ImError.CapacityExceeded;
                _.storage.total_len += 1;
            },
            .Single => {
                const f_ref = _.storage.front_chunk ?? return ImError.InvalidTreeState;
                if (f_ref.get().len() < VECTOR_CHUNK_SIZE) {
                    const f_ptr = try _.storage.makeFrontMut();
                    f_ptr.pushFront(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                try _.promoteToFullRight();
                const front_ptr = try _.storage.makeFrontMut();
                front_ptr.pushFront(value) catch return ImError.CapacityExceeded;
                _.storage.total_len += 1;
            },
            .Full => {
                const f_ref = _.storage.front_chunk ?? return ImError.InvalidTreeState;
                if (f_ref.get().len() < VECTOR_CHUNK_SIZE) {
                    const front_ptr = try _.storage.makeFrontMut();
                    front_ptr.pushFront(value) catch return ImError.CapacityExceeded;
                    _.storage.total_len += 1;
                    return;
                }
                // Front chunk is full: flush it into the left side of the middle RRB-tree
                const full_front = _.storage.front_chunk.?;
                const fresh_front = try RefBox<Chunk<A> >.new(_.storage.allocator, Chunk<A>.unit(value));
                _.storage.front_chunk = fresh_front;
                try RrbNode<A>.pushChunkRoot(&_.storage.middle_tree.?, _.storage.allocator, Side.Left, full_front);
                _.storage.total_len += 1;
            },
        }
    }

    /// Pop and return the last element of this `Vector<A>`, or `null` if empty.
    pub fn popBack(*_): !A? {
        if (_.storage.total_len == 0) return null;
        switch (_.storage.kind) {
            .Inline => {
                const val = _.storage.inline_chunk.popBack() ?? return null;
                _.storage.total_len -= 1;
                return val;
            },
            .Single => {
                const f_ptr = try _.storage.makeFrontMut();
                const val = f_ptr.popBack() ?? return null;
                _.storage.total_len -= 1;
                if (_.storage.total_len == 0) {
                    _.storage.releaseStorage();
                }
                return val;
            },
            .Full => {
                const b_ref = _.storage.back_chunk ?? return ImError.InvalidTreeState;
                if (b_ref.get().len() > 0) {
                    const b_ptr = try _.storage.makeBackMut();
                    const val = b_ptr.popBack() ?? return null;
                    _.storage.total_len -= 1;
                    if (_.storage.total_len == 0) {
                        _.storage.releaseStorage();
                    }
                    return val;
                }
                // Back chunk is empty: pull rightmost chunk from middle RRB-tree
                if (popped_chunk := try RrbNode<A>.popChunkRoot(&_.storage.middle_tree.?, _.storage.allocator, Side.Right)) {
                    let old_b = _.storage.back_chunk.?;
                    old_b.release(_.storage.allocator);
                    _.storage.back_chunk = popped_chunk;
                    const b_ptr = try _.storage.makeBackMut();
                    const val = b_ptr.popBack() ?? return null;
                    _.storage.total_len -= 1;
                    if (_.storage.total_len == 0) {
                        _.storage.releaseStorage();
                    }
                    return val;
                }
                // Middle is also empty: pop from front chunk
                const f_ptr = try _.storage.makeFrontMut();
                const val = f_ptr.popBack() ?? return null;
                _.storage.total_len -= 1;
                if (_.storage.total_len == 0) {
                    _.storage.releaseStorage();
                }
                return val;
            },
        }
    }

    /// Pop and return the first element of this `Vector<A>`, or `null` if empty.
    pub fn popFront(*_): !A? {
        if (_.storage.total_len == 0) return null;
        switch (_.storage.kind) {
            .Inline => {
                const val = _.storage.inline_chunk.popFront() ?? return null;
                _.storage.total_len -= 1;
                return val;
            },
            .Single => {
                const f_ptr = try _.storage.makeFrontMut();
                const val = f_ptr.popFront() ?? return null;
                _.storage.total_len -= 1;
                if (_.storage.total_len == 0) {
                    _.storage.releaseStorage();
                }
                return val;
            },
            .Full => {
                const f_ref = _.storage.front_chunk ?? return ImError.InvalidTreeState;
                if (f_ref.get().len() > 0) {
                    const f_ptr = try _.storage.makeFrontMut();
                    const val = f_ptr.popFront() ?? return null;
                    _.storage.total_len -= 1;
                    if (_.storage.total_len == 0) {
                        _.storage.releaseStorage();
                    }
                    return val;
                }
                // Front chunk is empty: pull leftmost chunk from middle RRB-tree
                if (popped_chunk := try RrbNode<A>.popChunkRoot(&_.storage.middle_tree.?, _.storage.allocator, Side.Left)) {
                    let old_f = _.storage.front_chunk.?;
                    old_f.release(_.storage.allocator);
                    _.storage.front_chunk = popped_chunk;
                    const f_ptr = try _.storage.makeFrontMut();
                    const val = f_ptr.popFront() ?? return null;
                    _.storage.total_len -= 1;
                    if (_.storage.total_len == 0) {
                        _.storage.releaseStorage();
                    }
                    return val;
                }
                // Middle is also empty: pop from back chunk
                const b_ptr = try _.storage.makeBackMut();
                const val = b_ptr.popFront() ?? return null;
                _.storage.total_len -= 1;
                if (_.storage.total_len == 0) {
                    _.storage.releaseStorage();
                }
                return val;
            },
        }
    }

    /// Return a read-only pointer to the element at `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const A)? {
        if (index >= _.storage.total_len) return null;
        const loc = VectorStorage<A>.lookupChunkAt(&_.storage, index) catch return null;
        const sl = loc.chunk.asSlice();
        return &sl[loc.local_index];
    }

    /// Return a mutable pointer to the element at `index` (copy-on-write), or `null` if out of bounds.
    pub fn getMut(*_, index: usize): !(*A)? {
        if (index >= _.storage.total_len) return null;
        const loc = try _.storage.lookupChunkMut(index);
        let sl = loc.chunk.asMutSlice();
        return &sl[loc.local_index];
    }

    /// Return the value at `index`, or `ImError.IndexOutOfBounds`.
    pub fn at(*_, index: usize): !A {
        if (ptr := _.get(index)) {
            return ptr.*;
        }
        return ImError.IndexOutOfBounds;
    }

    /// Replace the element at `index` with `value` (copy-on-write) and return the old value.
    pub fn set(*_, index: usize, value: A): !A {
        const ptr = (try _.getMut(index)) ?? return ImError.IndexOutOfBounds;
        const prev = ptr.*;
        ptr.* = value;
        return prev;
    }

    /// Swap the elements at indices `a` and `b` in-place (copy-on-write).
    pub fn swap(*_, a: usize, b: usize): !void {
        if (a >= _.storage.total_len || b >= _.storage.total_len) return ImError.IndexOutOfBounds;
        if (a == b) return;
        const val_a = try _.at(a);
        const val_b = try _.at(b);
        * = try _.set(a, val_b);
        * = try _.set(b, val_a);
    }

    /// Return a read-only pointer to the first element, or `null` if empty.
    pub fn front(*_): (*const A)? {
        return _.get(0);
    }

    /// Alias for `front()` (`im::Vector::head`).
    pub fn head(*_): (*const A)? {
        return _.get(0);
    }

    /// Return a read-only pointer to the last element, or `null` if empty.
    pub fn back(*_): (*const A)? {
        if (_.storage.total_len == 0) return null;
        return _.get(_.storage.total_len - 1);
    }

    /// Alias for `back()` (`im::Vector::last`).
    pub fn last(*_): (*const A)? {
        return _.back();
    }

    /// Return a mutable pointer to the first element (copy-on-write), or `null` if empty.
    pub fn frontMut(*_): !(*A)? {
        return _.getMut(0);
    }

    /// Return a mutable pointer to the last element (copy-on-write), or `null` if empty.
    pub fn backMut(*_): !(*A)? {
        if (_.storage.total_len == 0) return null;
        return _.getMut(_.storage.total_len - 1);
    }

    /// Convert this `Vector<A>` into a single unified `RefBox<RrbNode<A> >` tree (internal helper
    /// for O(log_64 n) `splitOff` and `append`).
    fn intoUnifiedTree(*_): !RefBox<RrbNode<A> > {
        const alloc = _.storage.allocator;
        switch (_.storage.kind) {
            .Inline => {
                if (_.storage.total_len == 0) {
                    return RrbNode<A>.newEmpty(alloc);
                }
                const root = try RrbNode<A>.fromLeafChunk(alloc, _.storage.inline_chunk.clone());
                _.storage.inline_chunk.clear();
                _.storage.total_len = 0;
                return root;
            },
            .Single => {
                const f = _.storage.front_chunk ?? return RrbNode<A>.newEmpty(alloc);
                _.storage.front_chunk = null;
                _.storage.kind = VectorReprKind.Inline;
                _.storage.total_len = 0;
                return RrbNode<A>.fromLeafRef(alloc, f);
            },
            .Full => {
                let root = _.storage.middle_tree ?? try RrbNode<A>.newEmpty(alloc);
                const f = _.storage.front_chunk;
                const b = _.storage.back_chunk;
                _.storage.front_chunk = null;
                _.storage.middle_tree = null;
                _.storage.back_chunk = null;
                _.storage.kind = VectorReprKind.Inline;
                _.storage.total_len = 0;

                if (front_ref := f) {
                    if (front_ref.get().len() > 0) {
                        try RrbNode<A>.pushChunkRoot(&root, alloc, Side.Left, front_ref);
                    } else {
                        let tmp = front_ref;
                        tmp.release(alloc);
                    }
                }
                if (back_ref := b) {
                    if (back_ref.get().len() > 0) {
                        try RrbNode<A>.pushChunkRoot(&root, alloc, Side.Right, back_ref);
                    } else {
                        let tmp = back_ref;
                        tmp.release(alloc);
                    }
                }
                return root;
            },
        }
    }

    /// Split this `Vector<A>` at `index` in O(log_64 n) time.
    /// After the call, `self` holds `[0, index)` and the returned `Vector<A>` holds `[index, len)`.
    pub fn splitOff(*_, index: usize): !Vector<A> {
        if (index > _.storage.total_len) return ImError.IndexOutOfBounds;
        const alloc = _.storage.allocator;
        if (index == _.storage.total_len) {
            return Vector<A>.withAllocator(alloc);
        }
        if (index == 0) {
            const right = Vector<A> { storage: _.storage };
            _.storage = VectorStorage<A>.empty(alloc);
            return right;
        }
        if (_.storage.kind == VectorReprKind.Inline) {
            const right_chunk = _.storage.inline_chunk.splitOff(index) catch return ImError.IndexOutOfBounds;
            const right_len = right_chunk.len();
            _.storage.total_len = index;
            let right = Vector<A>.withAllocator(alloc);
            right.storage.inline_chunk = right_chunk;
            right.storage.total_len = right_len;
            return right;
        }
        let unified = try _.intoUnifiedTree();
        const split_res = try RrbNode<A>.split(&unified, alloc, index);
        RrbNode<A>.releaseNode(&unified, alloc);

        const left_vec = try Vector<A>.fromRrbTree(alloc, split_res.left);
        const right_vec = try Vector<A>.fromRrbTree(alloc, split_res.right);
        _.storage = left_vec.storage;
        return right_vec;
    }

    /// Concatenate `other` onto the right end of `self` in O(log_64 n) time,
    /// leaving `other` empty (`im::Vector::append`).
    pub fn append(*_, other: *Vector<A>): !void {
        if (other.storage.total_len == 0) return;
        const alloc = _.storage.allocator;
        if (_.storage.total_len == 0) {
            _.storage.releaseStorage();
            _.storage = other.storage;
            other.storage = VectorStorage<A>.empty(other.storage.allocator);
            return;
        }
        if (_.storage.kind == VectorReprKind.Inline && other.storage.kind == VectorReprKind.Inline) {
            if (_.storage.total_len + other.storage.total_len <= VECTOR_CHUNK_SIZE) {
                _.storage.inline_chunk.append(&other.storage.inline_chunk) catch return ImError.CapacityExceeded;
                _.storage.total_len += other.storage.total_len;
                other.storage.total_len = 0;
                return;
            }
        }
        const left_tree = try _.intoUnifiedTree();
        const right_tree = try other.intoUnifiedTree();
        const merged = try RrbNode<A>.merge(left_tree, right_tree, alloc);
        const combined = try Vector<A>.fromRrbTree(alloc, merged);
        _.storage = combined.storage;
    }

    /// Insert `value` at `index`, shifting subsequent elements right.
    pub fn insert(*_, index: usize, value: A): !void {
        if (index > _.storage.total_len) return ImError.IndexOutOfBounds;
        if (index == 0) {
            try _.pushFront(value);
            return;
        }
        if (index == _.storage.total_len) {
            try _.pushBack(value);
            return;
        }
        if (_.storage.kind == VectorReprKind.Inline && _.storage.total_len < VECTOR_CHUNK_SIZE) {
            _.storage.inline_chunk.insert(index, value) catch return ImError.CapacityExceeded;
            _.storage.total_len += 1;
            return;
        }
        let right = try _.splitOff(index);
        try _.pushBack(value);
        try _.append(&right);
    }

    /// Insert `value` into a sorted `Vector<A>` maintaining ascending order (`KeyOps<A>.cmp`).
    pub fn insertOrd(*_, value: A): !void {
        try _.insertOrdBy(value, KeyOps<A>.cmp);
    }

    /// Insert `value` into a sorted `Vector<A>` using custom comparator `cmp_fn`.
    pub fn insertOrdBy(*_, value: A, cmp_fn: fn(A, A): Ordering): !void {
        const res = _.binarySearchBy(value, cmp_fn);
        try _.insert(res.index, value);
    }

    /// Remove and return the element at `index`, shifting subsequent elements left.
    pub fn remove(*_, index: usize): !A {
        if (index >= _.storage.total_len) return ImError.IndexOutOfBounds;
        if (index == 0) {
            return (try _.popFront()) ?? ImError.IndexOutOfBounds;
        }
        if (index == _.storage.total_len - 1) {
            return (try _.popBack()) ?? ImError.IndexOutOfBounds;
        }
        if (_.storage.kind == VectorReprKind.Inline) {
            const val = _.storage.inline_chunk.remove(index) catch return ImError.IndexOutOfBounds;
            _.storage.total_len -= 1;
            return val;
        }
        let right = try _.splitOff(index);
        const removed = (try right.popFront()) ?? return ImError.IndexOutOfBounds;
        try _.append(&right);
        return removed;
    }

    /// Discard all elements outside `range` and return a new `Vector<A>` containing the slice.
    pub fn slice(*_, bounds: RangeBounds): !Vector<A> {
        const resolved = try toRange(bounds, _.storage.total_len);
        let copy = _.clone();
        let tail = try copy.splitOff(resolved.end);
        tail.deinit();
        let mid = try copy.splitOff(resolved.start);
        copy.deinit();
        return mid;
    }

    /// Return a new `Vector<A>` with the first `count` elements removed (`im::Vector::skip`).
    pub fn skip(*_, count: usize): !Vector<A> {
        const n = if (count > _.storage.total_len) _.storage.total_len else count;
        let copy = _.clone();
        const rest = try copy.splitOff(n);
        copy.deinit();
        return rest;
    }

    /// Return a new `Vector<A>` containing at most the first `count` elements (`im::Vector::take`).
    pub fn take(*_, count: usize): !Vector<A> {
        const n = if (count > _.storage.total_len) _.storage.total_len else count;
        let copy = _.clone();
        let dropped = try copy.splitOff(n);
        dropped.deinit();
        return copy;
    }

    /// Shorten this `Vector<A>` in-place to at most `new_len` elements.
    pub fn truncate(*_, new_len: usize): !void {
        if (new_len >= _.storage.total_len) return;
        let dropped = try _.splitOff(new_len);
        dropped.deinit();
    }

    /// Retain only elements satisfying `pred(value) == true`.
    pub fn retain(*_, pred: fn(A): bool): !void {
        let kept = Vector<A>.withAllocator(_.storage.allocator);
        let f = _.focus();
        let i: usize = 0;
        const n = _.storage.total_len;
        while (i < n) {
            const val = try f.index(i);
            if (pred(val)) {
                try kept.pushBack(val);
            }
            i += 1;
        }
        _.storage.releaseStorage();
        _.storage = kept.storage;
    }

    /// Reverse the elements of this `Vector<A>` in-place (copy-on-write).
    pub fn reverse(*_): !void {
        if (_.storage.total_len <= 1) return;
        let fm = _.focusMut();
        let lo: usize = 0;
        let hi: usize = _.storage.total_len - 1;
        while (lo < hi) {
            try fm.swap(lo, hi);
            lo += 1;
            hi -= 1;
        }
    }

    /// Construct a read-only `Focus<A>` over this `Vector<A>`.
    pub fn focus(*_): Focus<A> {
        return Focus<A>.new(&_.storage);
    }

    /// Construct a mutable copy-on-write `FocusMut<A>` over this `Vector<A>`.
    pub fn focusMut(*_): FocusMut<A> {
        return FocusMut<A>.new(&_.storage);
    }

    /// Sort this `Vector<A>` in ascending order using `KeyOps<A>.cmp`.
    pub fn sort(*_): !void {
        let fm = _.focusMut();
        try VectorSorter<A>.quicksort(&fm);
    }

    /// Sort this `Vector<A>` using a custom comparator `cmp_fn`.
    pub fn sortBy(*_, cmp_fn: fn(A, A): Ordering): !void {
        let fm = _.focusMut();
        try VectorSorter<A>.quicksortBy(&fm, cmp_fn);
    }

    /// Return true if this `Vector<A>` is sorted in ascending order.
    pub fn isSorted(*_): bool {
        let f = _.focus();
        return VectorSorter<A>.isSorted(&f);
    }

    /// Return true if this `Vector<A>` is sorted according to `cmp_fn`.
    pub fn isSortedBy(*_, cmp_fn: fn(A, A): Ordering): bool {
        let f = _.focus();
        return VectorSorter<A>.isSortedBy(&f, cmp_fn);
    }

    /// Binary search for `target` in a sorted `Vector<A>` using `KeyOps<A>.cmp`.
    pub fn binarySearch(*_, target: A): SearchResult {
        return _.binarySearchBy(target, KeyOps<A>.cmp);
    }

    /// Binary search for `target` in a sorted `Vector<A>` using custom comparator `cmp_fn`.
    pub fn binarySearchBy(*_, target: A, cmp_fn: fn(A, A): Ordering): SearchResult {
        let f = _.focus();
        let lo: usize = 0;
        let hi: usize = _.storage.total_len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const val = f.index(mid) catch return SearchResult.err(lo);
            switch (cmp_fn(val, target)) {
                .Less => lo = mid + 1,
                .Greater => hi = mid,
                .Equal => return SearchResult.ok(mid),
            }
        }
        return SearchResult.err(lo);
    }

    /// Return the first index of `target` using `KeyOps<A>.eql`, or `null` if absent.
    pub fn indexOf(*_, target: A): usize? {
        let f = _.focus();
        let i: usize = 0;
        const n = _.storage.total_len;
        while (i < n) {
            if (ptr := f.get(i)) {
                if (KeyOps<A>.eql(ptr.*, target)) return i;
            }
            i += 1;
        }
        return null;
    }

    /// Return true if `target` is contained in this `Vector<A>`.
    pub fn contains(*_, target: A): bool {
        return _.indexOf(target) != null;
    }

    /// Return true if this `Vector<A>` starts with `prefix`.
    pub fn startsWith(*_, prefix: []const A): bool {
        if (prefix.len > _.storage.total_len) return false;
        let f = _.focus();
        let i: usize = 0;
        while (i < prefix.len) {
            const ptr = f.get(i) ?? return false;
            if (!KeyOps<A>.eql(ptr.*, prefix[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Return true if this `Vector<A>` ends with `suffix`.
    pub fn endsWith(*_, suffix: []const A): bool {
        if (suffix.len > _.storage.total_len) return false;
        const offset = _.storage.total_len - suffix.len;
        let f = _.focus();
        let i: usize = 0;
        while (i < suffix.len) {
            const ptr = f.get(offset + i) ?? return false;
            if (!KeyOps<A>.eql(ptr.*, suffix[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Structural equality check against `other` using `KeyOps<A>.eql`.
    pub fn eql(*_, other: *const Vector<A>): bool {
        if (_.storage.total_len != other.storage.total_len) return false;
        if (_.ptrEq(other)) return true;
        let f1 = Focus<A>.new(&_.storage);
        let f2 = Focus<A>.new(&other.storage);
        let i: usize = 0;
        while (i < _.storage.total_len) {
            const p1 = f1.get(i) ?? return false;
            const p2 = f2.get(i) ?? return false;
            if (!KeyOps<A>.eql(p1.*, p2.*)) return false;
            i += 1;
        }
        return true;
    }

    /// Lexicographical comparison against `other` using `KeyOps<A>.cmp`.
    pub fn cmp(*_, other: *const Vector<A>): Ordering {
        if (_.ptrEq(other)) return Ordering.Equal;
        let f1 = Focus<A>.new(&_.storage);
        let f2 = Focus<A>.new(&other.storage);
        const min_len = if (_.storage.total_len < other.storage.total_len) _.storage.total_len else other.storage.total_len;
        let i: usize = 0;
        while (i < min_len) {
            const p1 = f1.get(i) ?? break;
            const p2 = f2.get(i) ?? break;
            const ord = KeyOps<A>.cmp(p1.*, p2.*);
            if (ord != Ordering.Equal) return ord;
            i += 1;
        }
        if (_.storage.total_len < other.storage.total_len) return Ordering.Less;
        if (_.storage.total_len > other.storage.total_len) return Ordering.Greater;
        return Ordering.Equal;
    }

    /// Return a double-ended read-only iterator over elements of this `Vector<A>`.
    pub fn iter(*_): VectorIter<A> {
        return VectorIter<A> {
            focus: _.focus(),
            front: 0,
            back: _.storage.total_len,
        };
    }

    /// Return a double-ended mutable copy-on-write iterator over elements of this `Vector<A>`.
    pub fn iterMut(*_): VectorIterMut<A> {
        return VectorIterMut<A> {
            focus: _.focusMut(),
            front: 0,
            back: _.storage.total_len,
        };
    }

    /// Collect all elements into a `std.ArrayListUnmanaged(A)` snapshot.
    pub fn toArrayList(*_, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(A) {
        let out: std.ArrayListUnmanaged(A) = .empty;
        errdefer out.deinit(allocator);
        let f = _.focus();
        let i: usize = 0;
        while (i < _.storage.total_len) {
            const v = try f.index(i);
            out.append(allocator, v) catch return ImError.OutOfMemory;
            i += 1;
        }
        return out;
    }
}

/// Double-ended read-only iterator over `Vector<A>`.
/// Mirrors `im::vector::Iter<'a, A>`.
pub struct VectorIter<A> {
    pub focus: Focus<A>,
    pub front: usize,
    pub back: usize,

    /// Return the next element pointer from the front.
    pub fn next(*_): (*const A)? {
        if (_.front >= _.back) return null;
        const ptr = _.focus.get(_.front);
        _.front += 1;
        return ptr;
    }

    /// Return the next element pointer from the back.
    pub fn nextBack(*_): (*const A)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return _.focus.get(_.back);
    }

    /// Return the remaining number of elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Double-ended mutable copy-on-write iterator over `Vector<A>`.
/// Mirrors `im::vector::IterMut<'a, A>`.
pub struct VectorIterMut<A> {
    pub focus: FocusMut<A>,
    pub front: usize,
    pub back: usize,

    /// Return the next mutable element pointer from the front.
    pub fn next(*_): !(*A)? {
        if (_.front >= _.back) return null;
        const ptr = try _.focus.getMut(_.front);
        _.front += 1;
        return ptr;
    }

    /// Return the next mutable element pointer from the back.
    pub fn nextBack(*_): !(*A)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return _.focus.getMut(_.back);
    }

    /// Return the remaining number of elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

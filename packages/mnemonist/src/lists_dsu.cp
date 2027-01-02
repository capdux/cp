// Mnemonist 0.40.8 — LinkedList, HashedArrayTree, StaticDisjointSet & MultiArray
// Migrated from linked-list.js, hashed-array-tree.js, static-disjoint-set.js, multi-array.js.

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// 1. LinkedList<T> (linked-list.js) — Arena-Backed Doubly-Linked List
// ============================================================================

const LL_NONE: usize = std.math.maxInt(usize);

/// Internal node slot for arena-backed LinkedList<T>.
pub struct LinkedListNode<T> {
    value: T,
    prev: usize = LL_NONE,
    next: usize = LL_NONE,
    alive: bool = false,
}

/// Arena-indexed doubly-linked list providing O(1) push, unshift, pop, shift,
/// and zero per-node heap fragmentation with free-slot recycling.
pub struct LinkedList<T> {
    nodes: ManagedVec<LinkedListNode<T> > = ManagedVec<LinkedListNode<T> >.init(std.heap.page_allocator),
    free_list: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    head: usize = LL_NONE,
    tail: usize = LL_NONE,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty LinkedList.
    pub static fn init(allocator: std.mem.Allocator): LinkedList<T> {
        return LinkedList<T>{
            nodes: ManagedVec<LinkedListNode<T> >.init(allocator),
            free_list: ManagedVec<usize>.init(allocator),
            head: LL_NONE,
            tail: LL_NONE,
            length: 0,
            allocator: allocator,
        };
    }

    /// Create a LinkedList populated from a slice.
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): LinkedList<T>! {
        let list = LinkedList<T>.init(allocator);
        let i: usize = 0;
        while (i < source.len) : (i += 1) {
            * = try list.push(source[i]);
        }
        return list;
    }

    /// Free all arena storage.
    pub fn deinit(*_) {
        _.nodes.deinit();
        _.free_list.deinit();
        _.head = LL_NONE;
        _.tail = LL_NONE;
        _.length = 0;
    }

    /// Number of elements in the list.
    pub fn size(): usize {
        return _.length;
    }

    /// Returns true if the list is empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Internal node allocator reusing freed slots when available.
    fn allocNode(*_, value: T, prev: usize, next: usize): usize! {
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx] = LinkedListNode<T>{
                value: value,
                prev: prev,
                next: next,
                alive: true,
            };
            return idx;
        }
        const idx = _.nodes.items.len;
        try _.nodes.push(LinkedListNode<T>{
            value: value,
            prev: prev,
            next: next,
            alive: true,
        });
        return idx;
    }

    /// Append a value to the tail of the list. Returns new size.
    pub fn push(*_, item: T): usize! {
        const idx = try _.allocNode(item, _.tail, LL_NONE);
        if (_.tail != LL_NONE) {
            _.nodes.items[_.tail].next = idx;
        } else {
            _.head = idx;
        }
        _.tail = idx;
        _.length += 1;
        return _.length;
    }

    /// Prepend a value to the head of the list. Returns new size.
    pub fn unshift(*_, item: T): usize! {
        const idx = try _.allocNode(item, LL_NONE, _.head);
        if (_.head != LL_NONE) {
            _.nodes.items[_.head].prev = idx;
        } else {
            _.tail = idx;
        }
        _.head = idx;
        _.length += 1;
        return _.length;
    }

    /// Remove and return the first (head) value, or null if empty.
    pub fn shift(*_): T? {
        if (_.head == LL_NONE) return null;
        const idx = _.head;
        const val = _.nodes.items[idx].value;
        const nxt = _.nodes.items[idx].next;
        _.nodes.items[idx].alive = false;
        _.free_list.push(idx) catch {};
        _.head = nxt;
        if (nxt != LL_NONE) {
            _.nodes.items[nxt].prev = LL_NONE;
        } else {
            _.tail = LL_NONE;
        }
        _.length -= 1;
        return val;
    }

    /// Remove and return the last (tail) value, or null if empty.
    pub fn pop(*_): T? {
        if (_.tail == LL_NONE) return null;
        const idx = _.tail;
        const val = _.nodes.items[idx].value;
        const prv = _.nodes.items[idx].prev;
        _.nodes.items[idx].alive = false;
        _.free_list.push(idx) catch {};
        _.tail = prv;
        if (prv != LL_NONE) {
            _.nodes.items[prv].next = LL_NONE;
        } else {
            _.head = LL_NONE;
        }
        _.length -= 1;
        return val;
    }

    /// Peek at the first (head) element without removing it.
    pub fn peek(): T? {
        if (_.head == LL_NONE) return null;
        return _.nodes.items[_.head].value;
    }

    /// Peek at the last (tail) element without removing it.
    pub fn peekLast(): T? {
        if (_.tail == LL_NONE) return null;
        return _.nodes.items[_.tail].value;
    }

    /// Get element at logical index `index` (O(min(index, length - index))).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        if (index <= _.length / 2) {
            let cur = _.head;
            let i: usize = 0;
            while (i < index) : (i += 1) {
                cur = _.nodes.items[cur].next;
            }
            return _.nodes.items[cur].value;
        }
        let cur = _.tail;
        let steps = _.length - 1 - index;
        while (steps > 0) : (steps -= 1) {
            cur = _.nodes.items[cur].prev;
        }
        return _.nodes.items[cur].value;
    }

    /// Remove and return element at logical index `index`.
    pub fn removeAt(*_, index: usize): T? {
        if (index >= _.length) return null;
        if (index == 0) return _.shift();
        if (index == _.length - 1) return _.pop();

        let cur = _.head;
        let i: usize = 0;
        while (i < index) : (i += 1) {
            cur = _.nodes.items[cur].next;
        }
        const val = _.nodes.items[cur].value;
        const prv = _.nodes.items[cur].prev;
        const nxt = _.nodes.items[cur].next;
        if (prv != LL_NONE) _.nodes.items[prv].next = nxt;
        if (nxt != LL_NONE) _.nodes.items[nxt].prev = prv;
        _.nodes.items[cur].alive = false;
        _.free_list.push(cur) catch {};
        _.length -= 1;
        return val;
    }

    /// Reverse the list in-place in O(N) time and O(1) space.
    pub fn reverse(*_) {
        if (_.length <= 1) return;
        let cur = _.head;
        while (cur != LL_NONE) {
            const nxt = _.nodes.items[cur].next;
            _.nodes.items[cur].next = _.nodes.items[cur].prev;
            _.nodes.items[cur].prev = nxt;
            cur = nxt;
        }
        const old_head = _.head;
        _.head = _.tail;
        _.tail = old_head;
    }

    /// Clear all nodes in O(1) retaining backing arena capacity.
    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.free_list.clearRetainingCapacity();
        _.head = LL_NONE;
        _.tail = LL_NONE;
        _.length = 0;
    }

    /// Copy elements in head-to-tail order into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let cur = _.head;
        let i: usize = 0;
        while (cur != LL_NONE && i < _.length) : (i += 1) {
            out[i] = _.nodes.items[cur].value;
            cur = _.nodes.items[cur].next;
        }
        return out;
    }
}

// ============================================================================
// 2. HashedArrayTree<T> (hashed-array-tree.js) — O(sqrt(N)) Wasted-Space Array
// ============================================================================

/// Hashed Array Tree (HAT): dynamic array organized as a power-of-two directory
/// of power-of-two leaf blocks, guaranteeing O(1) indexed access and O(sqrt(N))
/// maximum wasted memory.
pub struct HashedArrayTree<T> {
    leaves: [][]T = [],
    allocated_leaves: usize = 0,
    power: u6 = 2,
    leaf_size: usize = 4,
    mask: usize = 3,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty HashedArrayTree with initial leaf power `init_power` (default 2 => 4x4=16).
    pub static fn init(allocator: std.mem.Allocator, init_power: u6 = 2): HashedArrayTree<T>! {
        const p: u6 = if (init_power < 1) 1 else init_power;
        const leaf_sz: usize = @as(usize, 1) << p;
        let leaves = try unsafe { allocator.alloc([]T, leaf_sz) };
        let i: usize = 0;
        while (i < leaf_sz) : (i += 1) {
            leaves[i] = [];
        }
        return HashedArrayTree<T>{
            leaves: leaves,
            allocated_leaves: 0,
            power: p,
            leaf_size: leaf_sz,
            mask: leaf_sz - 1,
            length: 0,
            allocator: allocator,
        };
    }

    /// Free all leaf blocks and the top-level directory.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.leaves.len) : (i += 1) {
            if (_.leaves[i].len > 0) {
                unsafe { _.allocator.free(_.leaves[i]); }
            }
        }
        if (_.leaves.len > 0) {
            unsafe { _.allocator.free(_.leaves); }
        }
        _.leaves = [];
        _.allocated_leaves = 0;
        _.length = 0;
    }

    /// Number of stored elements.
    pub fn size(): usize {
        return _.length;
    }

    /// Maximum capacity before the next directory resize (`leaf_size * leaf_size`).
    pub fn capacity(): usize {
        return _.leaf_size * _.leaf_size;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Internal resize: double leaf size and re-pack existing leaves pairwise.
    fn grow(*_)! {
        const new_power: u6 = _.power + 1;
        const new_leaf_size: usize = @as(usize, 1) << new_power;
        let new_leaves = try unsafe { _.allocator.alloc([]T, new_leaf_size) };
        let i: usize = 0;
        while (i < new_leaf_size) : (i += 1) {
            new_leaves[i] = [];
        }

        const old_leaf_size = _.leaf_size;
        const pairs = _.allocated_leaves / 2;
        let p: usize = 0;
        while (p < pairs) : (p += 1) {
            let block = try unsafe { _.allocator.alloc(T, new_leaf_size) };
            @memcpy(block[0..old_leaf_size], _.leaves[p * 2]);
            @memcpy(block[old_leaf_size..new_leaf_size], _.leaves[p * 2 + 1]);
            unsafe { _.allocator.free(_.leaves[p * 2]); }
            unsafe { _.allocator.free(_.leaves[p * 2 + 1]); }
            new_leaves[p] = block;
        }
        let new_alloc_leaves = pairs;
        if ((_.allocated_leaves & 1) == 1) {
            let block = try unsafe { _.allocator.alloc(T, new_leaf_size) };
            @memcpy(block[0..old_leaf_size], _.leaves[_.allocated_leaves - 1]);
            unsafe { _.allocator.free(_.leaves[_.allocated_leaves - 1]); }
            new_leaves[new_alloc_leaves] = block;
            new_alloc_leaves += 1;
        }

        unsafe { _.allocator.free(_.leaves); }
        _.leaves = new_leaves;
        _.allocated_leaves = new_alloc_leaves;
        _.power = new_power;
        _.leaf_size = new_leaf_size;
        _.mask = new_leaf_size - 1;
    }

    /// Push a value to the end of the HAT. Returns new length.
    pub fn push(*_, item: T): usize! {
        if (_.length >= _.capacity()) {
            try _.grow();
        }
        const top_idx = _.length >> _.power;
        const leaf_idx = _.length & _.mask;
        if (_.leaves[top_idx].len == 0) {
            _.leaves[top_idx] = try unsafe { _.allocator.alloc(T, _.leaf_size) };
            if (top_idx + 1 > _.allocated_leaves) {
                _.allocated_leaves = top_idx + 1;
            }
        }
        _.leaves[top_idx][leaf_idx] = item;
        _.length += 1;
        return _.length;
    }

    /// Pop and return the last element, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        const top_idx = _.length >> _.power;
        const leaf_idx = _.length & _.mask;
        return _.leaves[top_idx][leaf_idx];
    }

    /// Peek at the last element without removing it.
    pub fn peek(): T? {
        if (_.length == 0) return null;
        const idx = _.length - 1;
        return _.leaves[idx >> _.power][idx & _.mask];
    }

    /// Read element at index `index`, or null if out of bounds.
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.leaves[index >> _.power][index & _.mask];
    }

    /// Set element at index `index`; returns false if out of bounds.
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.length) return false;
        _.leaves[index >> _.power][index & _.mask] = value;
        return true;
    }

    /// Clear all elements (retaining directory structure).
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Copy all elements into a contiguous newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.leaves[i >> _.power][i & _.mask];
        }
        return out;
    }
}

// ============================================================================
// 3. StaticDisjointSet (static-disjoint-set.js) — Union-Find
// ============================================================================

/// Static Disjoint-Set (Union-Find) over integer elements `[0, length)`
/// with path compression and union by rank.
pub struct StaticDisjointSet {
    parents: []usize,
    ranks: []u8,
    length: usize,
    size: usize,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a StaticDisjointSet with `length` singleton sets `0..length`.
    pub static fn init(allocator: std.mem.Allocator, length: usize): StaticDisjointSet! {
        let parents = try unsafe { allocator.alloc(usize, length) };
        let ranks = try unsafe { allocator.alloc(u8, length) };
        let i: usize = 0;
        while (i < length) : (i += 1) {
            parents[i] = i;
            ranks[i] = 0;
        }
        return StaticDisjointSet{
            parents: parents,
            ranks: ranks,
            length: length,
            size: length,
            allocator: allocator,
        };
    }

    /// Free backing arrays.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.parents); }
        unsafe { _.allocator.free(_.ranks); }
        _.parents = [];
        _.ranks = [];
        _.length = 0;
        _.size = 0;
    }

    /// Total number of elements (`dimension`).
    pub fn dimension(): usize {
        return _.length;
    }

    /// Current number of disjoint subsets.
    pub fn subsetCount(): usize {
        return _.size;
    }

    /// Find the root representative of `x` with iterative path halving.
    pub fn find(*_, x: usize): usize {
        if (x >= _.length) return x;
        let cur = x;
        while (_.parents[cur] != cur) {
            _.parents[cur] = _.parents[_.parents[cur]];
            cur = _.parents[cur];
        }
        return cur;
    }

    /// Read-only find without mutating parent pointers.
    pub fn findConst(x: usize): usize {
        if (x >= _.length) return x;
        let cur = x;
        while (_.parents[cur] != cur) {
            cur = _.parents[cur];
        }
        return cur;
    }

    /// Merge the sets containing `a` and `b`. Returns true if a merge occurred.
    pub fn unionSets(*_, a: usize, b: usize): bool {
        if (a >= _.length || b >= _.length) return false;
        const ra = _.find(a);
        const rb = _.find(b);
        if (ra == rb) return false;

        if (_.ranks[ra] < _.ranks[rb]) {
            _.parents[ra] = rb;
        } else if (_.ranks[ra] > _.ranks[rb]) {
            _.parents[rb] = ra;
        } else {
            _.parents[rb] = ra;
            _.ranks[ra] += 1;
        }
        _.size -= 1;
        return true;
    }

    /// Returns true if `a` and `b` belong to the same connected component.
    pub fn connected(*_, a: usize, b: usize): bool {
        if (a >= _.length || b >= _.length) return false;
        return _.find(a) == _.find(b);
    }

    /// Reset all elements back to `length` singleton sets.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            _.parents[i] = i;
            _.ranks[i] = 0;
        }
        _.size = _.length;
    }

    /// Return the size of the component containing `x`.
    pub fn componentSize(*_, x: usize): usize {
        if (x >= _.length) return 0;
        const root = _.find(x);
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            if (_.find(i) == root) count += 1;
        }
        return count;
    }

    /// Collect all members of `x`'s connected component into a newly allocated slice.
    pub fn getComponentMembers(*_, allocator: std.mem.Allocator, x: usize): ([]usize)! {
        let out = ManagedVec<usize>.init(allocator);
        if (x >= _.length) return try out.toOwnedSlice();
        const root = _.find(x);
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            if (_.find(i) == root) {
                try out.push(i);
            }
        }
        return try out.toOwnedSlice();
    }
}

// ============================================================================
// 4. MultiArray<T> (multi-array.js) — Compact Index-Keyed Multi-Value Array
// ============================================================================

const MA_NONE: usize = std.math.maxInt(usize);

/// Compact multi-valued array mapping integer keys `[0, length)` to zero or
/// more values of type `T`, stored in flat parallel arrays (linked bucket chains)
/// matching mnemonist's `MultiArray`.
pub struct MultiArray<T> {
    heads: []usize,
    tails: []usize,
    counts: []usize,
    values: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    next_ptrs: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    free_slots: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    length: usize,
    total_size: usize = 0,
    non_empty_keys: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a MultiArray supporting integer keys in `[0, length)`.
    pub static fn init(allocator: std.mem.Allocator, length: usize): MultiArray<T>! {
        let heads = try unsafe { allocator.alloc(usize, length) };
        let tails = try unsafe { allocator.alloc(usize, length) };
        let counts = try unsafe { allocator.alloc(usize, length) };
        @memset(heads, MA_NONE);
        @memset(tails, MA_NONE);
        @memset(counts, 0);
        return MultiArray<T>{
            heads: heads,
            tails: tails,
            counts: counts,
            values: ManagedVec<T>.init(allocator),
            next_ptrs: ManagedVec<usize>.init(allocator),
            free_slots: ManagedVec<usize>.init(allocator),
            length: length,
            total_size: 0,
            non_empty_keys: 0,
            allocator: allocator,
        };
    }

    /// Free all allocated memory.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.heads); }
        unsafe { _.allocator.free(_.tails); }
        unsafe { _.allocator.free(_.counts); }
        _.values.deinit();
        _.next_ptrs.deinit();
        _.free_slots.deinit();
        _.length = 0;
        _.total_size = 0;
        _.non_empty_keys = 0;
    }

    /// Total number of stored values across all keys.
    pub fn size(): usize {
        return _.total_size;
    }

    /// Number of keys that have at least one value.
    pub fn dimension(): usize {
        return _.non_empty_keys;
    }

    /// Number of values associated with `key`.
    pub fn count(key: usize): usize {
        if (key >= _.length) return 0;
        return _.counts[key];
    }

    /// Returns true if `key` has at least one associated value.
    pub fn has(key: usize): bool {
        if (key >= _.length) return false;
        return _.counts[key] > 0;
    }

    /// Associate `value` with `key` (appends to `key`'s bucket).
    pub fn set(*_, key: usize, value: T): bool! {
        if (key >= _.length) return false;
        let slot: usize = 0;
        if (_.free_slots.items.len > 0) {
            slot = _.free_slots.pop().?;
            _.values.items[slot] = value;
            _.next_ptrs.items[slot] = MA_NONE;
        } else {
            slot = _.values.items.len;
            try _.values.push(value);
            try _.next_ptrs.push(MA_NONE);
        }

        if (_.heads[key] == MA_NONE) {
            _.heads[key] = slot;
            _.tails[key] = slot;
            _.non_empty_keys += 1;
        } else {
            _.next_ptrs.items[_.tails[key]] = slot;
            _.tails[key] = slot;
        }
        _.counts[key] += 1;
        _.total_size += 1;
        return true;
    }

    /// Alias for `set`.
    pub fn push(*_, key: usize, value: T): bool! {
        return try _.set(key, value);
    }

    /// Collect all values associated with `key` into a newly allocated slice.
    pub fn get(allocator: std.mem.Allocator, key: usize): ([]T)! {
        if (key >= _.length || _.counts[key] == 0) {
            return try unsafe { allocator.alloc(T, 0) };
        }
        let out = try unsafe { allocator.alloc(T, _.counts[key]) };
        let cur = _.heads[key];
        let i: usize = 0;
        while (cur != MA_NONE && i < out.len) : (i += 1) {
            out[i] = _.values.items[cur];
            cur = _.next_ptrs.items[cur];
        }
        return out;
    }

    /// Delete all values associated with `key`. Returns true if any were deleted.
    pub fn deleteKey(*_, key: usize): bool {
        if (key >= _.length || _.counts[key] == 0) return false;
        let cur = _.heads[key];
        while (cur != MA_NONE) {
            const nxt = _.next_ptrs.items[cur];
            _.free_slots.push(cur) catch {};
            cur = nxt;
        }
        _.total_size -= _.counts[key];
        _.heads[key] = MA_NONE;
        _.tails[key] = MA_NONE;
        _.counts[key] = 0;
        _.non_empty_keys -= 1;
        return true;
    }

    /// Remove the first occurrence of `value` from `key`'s bucket.
    pub fn remove(*_, key: usize, value: T): bool {
        if (key >= _.length || _.counts[key] == 0) return false;
        let prev: usize = MA_NONE;
        let cur = _.heads[key];
        while (cur != MA_NONE) {
            if (_.values.items[cur] == value) {
                const nxt = _.next_ptrs.items[cur];
                if (prev == MA_NONE) {
                    _.heads[key] = nxt;
                } else {
                    _.next_ptrs.items[prev] = nxt;
                }
                if (_.tails[key] == cur) {
                    _.tails[key] = prev;
                }
                _.free_slots.push(cur) catch {};
                _.counts[key] -= 1;
                _.total_size -= 1;
                if (_.counts[key] == 0) {
                    _.non_empty_keys -= 1;
                }
                return true;
            }
            prev = cur;
            cur = _.next_ptrs.items[cur];
        }
        return false;
    }

    /// Clear all keys and values while retaining backing storage.
    pub fn clear(*_) {
        @memset(_.heads, MA_NONE);
        @memset(_.tails, MA_NONE);
        @memset(_.counts, 0);
        _.values.clearRetainingCapacity();
        _.next_ptrs.clearRetainingCapacity();
        _.free_slots.clearRetainingCapacity();
        _.total_size = 0;
        _.non_empty_keys = 0;
    }
}

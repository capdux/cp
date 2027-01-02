// Mnemonist 0.40.8 — Binary Heap, MinHeap, MaxHeap, FixedReverseHeap & FibonacciHeap
// Migrated from heap.js, fixed-reverse-heap.js, fibonacci-heap.js.

const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// 1. Heap<T> (heap.js) — Binary Heap with Custom Comparator
// ============================================================================

/// Default ascending comparator for ordered scalar types.
fn heapDefaultAsc(comptime T: type, a: T, b: T): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default descending comparator for ordered scalar types.
fn heapDefaultDesc(comptime T: type, a: T, b: T): i32 {
    if (a > b) return -1;
    if (a < b) return 1;
    return 0;
}

/// Binary Heap supporting arbitrary comparator `cmp(a, b) -> i32`.
/// When `cmp(a, b) < 0`, `a` has higher priority (sits closer to root).
pub struct Heap<T> {
    items: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    cmp: fn(T, T) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty Heap with custom comparator `cmp`.
    pub static fn init(allocator: std.mem.Allocator, cmp: fn(T, T) i32): Heap<T> {
        return Heap<T>{
            items: ManagedVec<T>.init(allocator),
            cmp: cmp,
            allocator: allocator,
        };
    }

    /// Create a Heap from an existing slice in O(N) time using Floyd's heapify.
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T, cmp: fn(T, T) i32): Heap<T>! {
        let h = Heap<T>.init(allocator, cmp);
        try h.items.appendSlice(source);
        h.heapify();
        return h;
    }

    /// Free underlying array.
    pub fn deinit(*_) {
        _.items.deinit();
    }

    /// Number of elements in the heap.
    pub fn size(): usize {
        return _.items.items.len;
    }

    /// Returns true if the heap is empty.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Internal sift-up restoring heap invariant from `start_idx` toward root.
    fn siftUp(*_, start_idx: usize) {
        let idx = start_idx;
        const item = _.items.items[idx];
        while (idx > 0) {
            const parent = (idx - 1) >> 1;
            const parent_item = _.items.items[parent];
            if (_.cmp(item, parent_item) < 0) {
                _.items.items[idx] = parent_item;
                idx = parent;
            } else {
                break;
            }
        }
        _.items.items[idx] = item;
    }

    /// Internal sift-down restoring heap invariant from `start_idx` toward leaves.
    fn siftDown(*_, start_idx: usize) {
        const n = _.items.items.len;
        if (n <= 1) return;
        let idx = start_idx;
        const item = _.items.items[idx];
        const half = n >> 1;
        while (idx < half) {
            let child = (idx << 1) + 1;
            const right = child + 1;
            if (right < n && _.cmp(_.items.items[right], _.items.items[child]) < 0) {
                child = right;
            }
            if (_.cmp(_.items.items[child], item) < 0) {
                _.items.items[idx] = _.items.items[child];
                idx = child;
            } else {
                break;
            }
        }
        _.items.items[idx] = item;
    }

    /// Restore heap property over the entire internal buffer in O(N).
    pub fn heapify(*_) {
        const n = _.items.items.len;
        if (n <= 1) return;
        let i: usize = n >> 1;
        while (i > 0) {
            i -= 1;
            _.siftDown(i);
        }
    }

    /// Push `item` into the heap in O(log N). Returns new size.
    pub fn push(*_, item: T): usize! {
        try _.items.push(item);
        _.siftUp(_.items.items.len - 1);
        return _.items.items.len;
    }

    /// Peek at the top (highest-priority) item without removing it.
    pub fn peek(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    /// Pop and return the top item in O(log N), or null if empty.
    pub fn pop(*_): T? {
        const n = _.items.items.len;
        if (n == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (n > 1) {
            _.items.items[0] = last;
            _.siftDown(0);
        }
        return top;
    }

    /// Pop the top item and push `item` in a single sift-down (faster than pop + push).
    /// If heap is empty, simply pushes `item` and returns null.
    pub fn replace(*_, item: T): T?! {
        if (_.items.items.len == 0) {
            try _.items.push(item);
            return null;
        }
        const top = _.items.items[0];
        _.items.items[0] = item;
        _.siftDown(0);
        return top;
    }

    /// Push `item` and pop the top item in one step (faster than push + pop).
    pub fn pushpop(*_, item: T): T {
        if (_.items.items.len == 0) return item;
        if (_.cmp(_.items.items[0], item) < 0) {
            const top = _.items.items[0];
            _.items.items[0] = item;
            _.siftDown(0);
            return top;
        }
        return item;
    }

    /// Clear all items retaining capacity.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    /// Drain all elements in priority order into a newly allocated slice.
    pub fn consume(*_, allocator: std.mem.Allocator): ([]T)! {
        const n = _.items.items.len;
        let out = try unsafe { allocator.alloc(T, n) };
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = _.pop().?;
        }
        return out;
    }

    /// Return a copy of the underlying heap-order array (without mutating heap).
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.items.items.len) };
        if (_.items.items.len > 0) {
            @memcpy(out, _.items.items);
        }
        return out;
    }
}

/// Stand-alone Floyd in-place heapify on a mutable slice using `cmp`.
pub fn heapifySlice(comptime T: type, slice: []T, cmp: fn(T, T) i32) {
    const n = slice.len;
    if (n <= 1) return;
    let i: usize = n >> 1;
    while (i > 0) {
        i -= 1;
        let idx = i;
        const item = slice[idx];
        const half = n >> 1;
        while (idx < half) {
            let child = (idx << 1) + 1;
            const right = child + 1;
            if (right < n && cmp(slice[right], slice[child]) < 0) {
                child = right;
            }
            if (cmp(slice[child], item) < 0) {
                slice[idx] = slice[child];
                idx = child;
            } else {
                break;
            }
        }
        slice[idx] = item;
    }
}

/// Return the `k` smallest elements of `source` in ascending order (O(N log K)).
pub fn nsmallest(comptime T: type, allocator: std.mem.Allocator, k: usize, source: []const T, cmp: fn(T, T) i32): ([]T)! {
    if (k == 0 || source.len == 0) return try unsafe { allocator.alloc(T, 0) };
    const limit = if (k < source.len) k else source.len;

    // Build a max-heap (reverse of cmp) of size `limit`
    let buf = try unsafe { allocator.alloc(T, limit) };
    defer { unsafe { allocator.free(buf); } }
    @memcpy(buf, source[0..limit]);

    // Sift-down helper for max-heap under `cmp` (largest at root)
    let i: usize = limit >> 1;
    while (i > 0) {
        i -= 1;
        let idx = i;
        const item = buf[idx];
        const half = limit >> 1;
        while (idx < half) {
            let child = (idx << 1) + 1;
            const right = child + 1;
            if (right < limit && cmp(buf[right], buf[child]) > 0) {
                child = right;
            }
            if (cmp(buf[child], item) > 0) {
                buf[idx] = buf[child];
                idx = child;
            } else {
                break;
            }
        }
        buf[idx] = item;
    }

    // Stream remaining elements
    let s: usize = limit;
    while (s < source.len) : (s += 1) {
        const cand = source[s];
        if (cmp(cand, buf[0]) < 0) {
            let idx: usize = 0;
            const half = limit >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < limit && cmp(buf[right], buf[child]) > 0) {
                    child = right;
                }
                if (cmp(buf[child], cand) > 0) {
                    buf[idx] = buf[child];
                    idx = child;
                } else {
                    break;
                }
            }
            buf[idx] = cand;
        }
    }

    // Extract sorted ascending by heap-sorting `buf`
    let out = try unsafe { allocator.alloc(T, limit) };
    let rem = limit;
    while (rem > 0) {
        rem -= 1;
        out[rem] = buf[0];
        if (rem > 0) {
            const last = buf[rem];
            let idx: usize = 0;
            const half = rem >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < rem && cmp(buf[right], buf[child]) > 0) {
                    child = right;
                }
                if (cmp(buf[child], last) > 0) {
                    buf[idx] = buf[child];
                    idx = child;
                } else {
                    break;
                }
            }
            buf[idx] = last;
        }
    }
    return out;
}

/// Return the `k` largest elements of `source` in descending order (O(N log K)).
pub fn nlargest(comptime T: type, allocator: std.mem.Allocator, k: usize, source: []const T, cmp: fn(T, T) i32): ([]T)! {
    if (k == 0 || source.len == 0) return try unsafe { allocator.alloc(T, 0) };
    const limit = if (k < source.len) k else source.len;

    // Build a min-heap (smallest at root) of size `limit`
    let buf = try unsafe { allocator.alloc(T, limit) };
    defer { unsafe { allocator.free(buf); } }
    @memcpy(buf, source[0..limit]);
    heapifySlice(T, buf, cmp);

    let s: usize = limit;
    while (s < source.len) : (s += 1) {
        const cand = source[s];
        if (cmp(cand, buf[0]) > 0) {
            let idx: usize = 0;
            const half = limit >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < limit && cmp(buf[right], buf[child]) < 0) {
                    child = right;
                }
                if (cmp(buf[child], cand) < 0) {
                    buf[idx] = buf[child];
                    idx = child;
                } else {
                    break;
                }
            }
            buf[idx] = cand;
        }
    }

    // Extract sorted descending
    let out = try unsafe { allocator.alloc(T, limit) };
    let rem = limit;
    while (rem > 0) {
        rem -= 1;
        out[rem] = buf[0];
        if (rem > 0) {
            const last = buf[rem];
            let idx: usize = 0;
            const half = rem >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < rem && cmp(buf[right], buf[child]) < 0) {
                    child = right;
                }
                if (cmp(buf[child], last) < 0) {
                    buf[idx] = buf[child];
                    idx = child;
                } else {
                    break;
                }
            }
            buf[idx] = last;
        }
    }
    return out;
}

/// Convenience MinHeap<T> wrapper for ordered scalar types.
pub struct MinHeap<T> {
    items: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): MinHeap<T> {
        return MinHeap<T>{ items: ManagedVec<T>.init(allocator), allocator: allocator };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn size(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn peek(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    pub fn push(*_, item: T): usize! {
        try _.items.push(item);
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const p = (idx - 1) >> 1;
            if (item < _.items.items[p]) {
                _.items.items[idx] = _.items.items[p];
                idx = p;
            } else {
                break;
            }
        }
        _.items.items[idx] = item;
        return _.items.items.len;
    }

    pub fn pop(*_): T? {
        const n = _.items.items.len;
        if (n == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (n > 1) {
            const rem = n - 1;
            let idx: usize = 0;
            const half = rem >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < rem && _.items.items[right] < _.items.items[child]) {
                    child = right;
                }
                if (_.items.items[child] < last) {
                    _.items.items[idx] = _.items.items[child];
                    idx = child;
                } else {
                    break;
                }
            }
            _.items.items[idx] = last;
        }
        return top;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}

/// Convenience MaxHeap<T> wrapper for ordered scalar types.
pub struct MaxHeap<T> {
    items: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): MaxHeap<T> {
        return MaxHeap<T>{ items: ManagedVec<T>.init(allocator), allocator: allocator };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn size(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn peek(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    pub fn push(*_, item: T): usize! {
        try _.items.push(item);
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const p = (idx - 1) >> 1;
            if (item > _.items.items[p]) {
                _.items.items[idx] = _.items.items[p];
                idx = p;
            } else {
                break;
            }
        }
        _.items.items[idx] = item;
        return _.items.items.len;
    }

    pub fn pop(*_): T? {
        const n = _.items.items.len;
        if (n == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (n > 1) {
            const rem = n - 1;
            let idx: usize = 0;
            const half = rem >> 1;
            while (idx < half) {
                let child = (idx << 1) + 1;
                const right = child + 1;
                if (right < rem && _.items.items[right] > _.items.items[child]) {
                    child = right;
                }
                if (_.items.items[child] > last) {
                    _.items.items[idx] = _.items.items[child];
                    idx = child;
                } else {
                    break;
                }
            }
            _.items.items[idx] = last;
        }
        return top;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}

// ============================================================================
// 2. FixedReverseHeap<T> (fixed-reverse-heap.js) — Bounded Top-K / Bottom-K Heap
// ============================================================================

/// Fixed-capacity reverse heap that retains only the `capacity` smallest
/// elements under `cmp` (keeping the largest of those at the root for O(1) rejection).
pub struct FixedReverseHeap<T> {
    items: []T,
    capacity: usize,
    length: usize = 0,
    cmp: fn(T, T) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a FixedReverseHeap with exact capacity `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize, cmp: fn(T, T) i32): FixedReverseHeap<T>! {
        const buf = try unsafe { allocator.alloc(T, capacity) };
        return FixedReverseHeap<T>{
            items: buf,
            capacity: capacity,
            length: 0,
            cmp: cmp,
            allocator: allocator,
        };
    }

    /// Free the backing array.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.items); }
        _.items = [];
        _.capacity = 0;
        _.length = 0;
    }

    /// Current number of elements stored (`<= capacity`).
    pub fn size(): usize {
        return _.length;
    }

    /// Maximum capacity.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Returns true if full.
    pub fn isFull(): bool {
        return _.length >= _.capacity;
    }

    /// Peek at the root (the worst/largest element among the retained top-K).
    pub fn peek(): T? {
        if (_.length == 0) return null;
        return _.items[0];
    }

    /// Sift up in reverse-heap order (largest under `cmp` floats to root).
    fn siftUp(*_, start_idx: usize) {
        let idx = start_idx;
        const item = _.items[idx];
        while (idx > 0) {
            const p = (idx - 1) >> 1;
            if (_.cmp(item, _.items[p]) > 0) {
                _.items[idx] = _.items[p];
                idx = p;
            } else {
                break;
            }
        }
        _.items[idx] = item;
    }

    /// Sift down in reverse-heap order.
    fn siftDown(*_, start_idx: usize) {
        const n = _.length;
        if (n <= 1) return;
        let idx = start_idx;
        const item = _.items[idx];
        const half = n >> 1;
        while (idx < half) {
            let child = (idx << 1) + 1;
            const right = child + 1;
            if (right < n && _.cmp(_.items[right], _.items[child]) > 0) {
                child = right;
            }
            if (_.cmp(_.items[child], item) > 0) {
                _.items[idx] = _.items[child];
                idx = child;
            } else {
                break;
            }
        }
        _.items[idx] = item;
    }

    /// Offer `item` to the fixed reverse heap.
    /// If not full, inserts it. If full and `cmp(item, root) < 0`, replaces root.
    pub fn push(*_, item: T): usize {
        if (_.capacity == 0) return 0;
        if (_.length < _.capacity) {
            _.items[_.length] = item;
            _.length += 1;
            _.siftUp(_.length - 1);
            return _.length;
        }
        if (_.cmp(item, _.items[0]) < 0) {
            _.items[0] = item;
            _.siftDown(0);
        }
        return _.length;
    }

    /// Pop and return the root (worst retained element).
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        const top = _.items[0];
        _.length -= 1;
        if (_.length > 0) {
            _.items[0] = _.items[_.length];
            _.siftDown(0);
        }
        return top;
    }

    /// Clear all items in O(1).
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Consume all retained elements into a sorted slice (best-to-worst under `cmp`).
    pub fn consume(*_, allocator: std.mem.Allocator): ([]T)! {
        const n = _.length;
        let out = try unsafe { allocator.alloc(T, n) };
        let i = n;
        while (i > 0) {
            i -= 1;
            out[i] = _.pop().?;
        }
        return out;
    }
}

// ============================================================================
// 3. FibonacciHeap<T> (fibonacci-heap.js) — Arena-Indexed Fibonacci Heap
// ============================================================================

const FIB_NONE: usize = std.math.maxInt(usize);

/// Internal node of arena-indexed FibonacciHeap<T>.
pub struct FibNode<T> {
    value: T,
    degree: usize = 0,
    parent: usize = FIB_NONE,
    child: usize = FIB_NONE,
    left: usize = FIB_NONE,
    right: usize = FIB_NONE,
    marked: bool = false,
}

/// Fibonacci Heap providing O(1) amortized `push`, `peek`, and `unionHeap`,
/// and O(log N) amortized `pop` with lazy tree consolidation.
pub struct FibonacciHeap<T> {
    nodes: ManagedVec<FibNode<T> > = ManagedVec<FibNode<T> >.init(std.heap.page_allocator),
    free_list: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    min_idx: usize = FIB_NONE,
    count: usize = 0,
    cmp: fn(T, T) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty FibonacciHeap with custom comparator `cmp`.
    pub static fn init(allocator: std.mem.Allocator, cmp: fn(T, T) i32): FibonacciHeap<T> {
        return FibonacciHeap<T>{
            nodes: ManagedVec<FibNode<T> >.init(allocator),
            free_list: ManagedVec<usize>.init(allocator),
            min_idx: FIB_NONE,
            count: 0,
            cmp: cmp,
            allocator: allocator,
        };
    }

    /// Free all node arena storage.
    pub fn deinit(*_) {
        _.nodes.deinit();
        _.free_list.deinit();
        _.min_idx = FIB_NONE;
        _.count = 0;
    }

    /// Number of items in the heap.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Peek at the minimum/highest-priority element in O(1).
    pub fn peek(): T? {
        if (_.min_idx == FIB_NONE) return null;
        return _.nodes.items[_.min_idx].value;
    }

    /// Allocate a new singleton node in the arena.
    fn allocNode(*_, value: T): usize! {
        let idx: usize = 0;
        if (_.free_list.items.len > 0) {
            idx = _.free_list.pop().?;
            _.nodes.items[idx] = FibNode<T>{
                value: value,
                degree: 0,
                parent: FIB_NONE,
                child: FIB_NONE,
                left: idx,
                right: idx,
                marked: false,
            };
        } else {
            idx = _.nodes.items.len;
            try _.nodes.push(FibNode<T>{
                value: value,
                degree: 0,
                parent: FIB_NONE,
                child: FIB_NONE,
                left: idx,
                right: idx,
                marked: false,
            });
        }
        return idx;
    }

    /// Insert `node_idx` into the root circular doubly-linked list.
    fn insertRoot(*_, node_idx: usize) {
        _.nodes.items[node_idx].parent = FIB_NONE;
        _.nodes.items[node_idx].marked = false;
        if (_.min_idx == FIB_NONE) {
            _.nodes.items[node_idx].left = node_idx;
            _.nodes.items[node_idx].right = node_idx;
            _.min_idx = node_idx;
            return;
        }
        const m = _.min_idx;
        const m_right = _.nodes.items[m].right;
        _.nodes.items[node_idx].left = m;
        _.nodes.items[node_idx].right = m_right;
        _.nodes.items[m].right = node_idx;
        _.nodes.items[m_right].left = node_idx;
        if (_.cmp(_.nodes.items[node_idx].value, _.nodes.items[m].value) < 0) {
            _.min_idx = node_idx;
        }
    }

    /// Push a value into the FibonacciHeap in O(1). Returns new size.
    pub fn push(*_, value: T): usize! {
        const idx = try _.allocNode(value);
        _.insertRoot(idx);
        _.count += 1;
        return _.count;
    }

    /// Link tree rooted at `y` as a child of tree rooted at `x`.
    fn linkNodes(*_, y: usize, x: usize) {
        // Remove y from root list
        const yl = _.nodes.items[y].left;
        const yr = _.nodes.items[y].right;
        _.nodes.items[yl].right = yr;
        _.nodes.items[yr].left = yl;

        _.nodes.items[y].parent = x;
        _.nodes.items[y].marked = false;

        if (_.nodes.items[x].child == FIB_NONE) {
            _.nodes.items[x].child = y;
            _.nodes.items[y].left = y;
            _.nodes.items[y].right = y;
        } else {
            const c = _.nodes.items[x].child;
            const cr = _.nodes.items[c].right;
            _.nodes.items[y].left = c;
            _.nodes.items[y].right = cr;
            _.nodes.items[c].right = y;
            _.nodes.items[cr].left = y;
        }
        _.nodes.items[x].degree += 1;
    }

    /// Consolidate root list so no two roots have the same degree.
    fn consolidate(*_) {
        if (_.min_idx == FIB_NONE) return;
        let degree_table: [64]usize = [FIB_NONE; 64];

        // Collect current roots into a temporary list
        let roots = ManagedVec<usize>.init(_.allocator);

        let start = _.min_idx;
        let cur = start;
        while (true) {
            roots.push(cur) catch break;
            cur = _.nodes.items[cur].right;
            if (cur == start) break;
        }

        let r_i: usize = 0;
        while (r_i < roots.items.len) : (r_i += 1) {
            let x = roots.items[r_i];
            let d = _.nodes.items[x].degree;
            while (d < 64 && degree_table[d] != FIB_NONE) {
                let y = degree_table[d];
                if (_.cmp(_.nodes.items[y].value, _.nodes.items[x].value) < 0) {
                    const tmp = x;
                    x = y;
                    y = tmp;
                }
                _.linkNodes(y, x);
                degree_table[d] = FIB_NONE;
                d += 1;
            }
            if (d < 64) {
                degree_table[d] = x;
            }
        }

        _.min_idx = FIB_NONE;
        let d_i: usize = 0;
        while (d_i < 64) : (d_i += 1) {
            const node_idx = degree_table[d_i];
            if (node_idx != FIB_NONE) {
                _.insertRoot(node_idx);
            }
        }
    }

    /// Pop and return the minimum/highest-priority element in O(log N) amortized.
    pub fn pop(*_): T? {
        if (_.min_idx == FIB_NONE) return null;
        const z = _.min_idx;
        const result = _.nodes.items[z].value;

        // Move all children of z into the root list
        if (_.nodes.items[z].child != FIB_NONE) {
            let child = _.nodes.items[z].child;
            let children_buf = ManagedVec<usize>.init(_.allocator);

            const first_c = child;
            while (true) {
                children_buf.push(child) catch break;
                child = _.nodes.items[child].right;
                if (child == first_c) break;
            }
            let i: usize = 0;
            while (i < children_buf.items.len) : (i += 1) {
                _.insertRoot(children_buf.items[i]);
            }
            _.nodes.items[z].child = FIB_NONE;
        }

        // Remove z from root list
        const zl = _.nodes.items[z].left;
        const zr = _.nodes.items[z].right;
        if (z == zr) {
            _.min_idx = FIB_NONE;
        } else {
            _.nodes.items[zl].right = zr;
            _.nodes.items[zr].left = zl;
            _.min_idx = zr;
            _.consolidate();
        }

        _.free_list.push(z) catch {};
        _.count -= 1;
        return result;
    }

    /// Merge all elements of `other` into this FibonacciHeap.
    pub fn unionHeap(*_, other: *FibonacciHeap<T>)! {
        while (v := other.pop()) {
            * = try _.push(v);
        }
    }

    /// Clear all elements retaining arena memory.
    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.free_list.clearRetainingCapacity();
        _.min_idx = FIB_NONE;
        _.count = 0;
    }

    /// Drain all elements in priority order into a newly allocated slice.
    pub fn consume(*_, allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.count) };
        let i: usize = 0;
        while (v := _.pop()) {
            out[i] = v;
            i += 1;
        }
        return out;
    }
}

fn fibCmpMinI64(a: i64, b: i64): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

fn fibCmpMaxI64(a: i64, b: i64): i32 {
    if (a > b) return -1;
    if (a < b) return 1;
    return 0;
}

/// Convenience constructors for MinFibonacciHeap and MaxFibonacciHeap on i64 / f64.
pub fn createMinFibonacciHeapI64(allocator: std.mem.Allocator): FibonacciHeap<i64> {
    return FibonacciHeap<i64>.init(allocator, fibCmpMinI64);
}

pub fn createMaxFibonacciHeapI64(allocator: std.mem.Allocator): FibonacciHeap<i64> {
    return FibonacciHeap<i64>.init(allocator, fibCmpMaxI64);
}

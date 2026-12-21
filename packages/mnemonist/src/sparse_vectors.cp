// Mnemonist 0.40.8 — Typed Vectors, SparseSet, SparseQueueSet & SparseMap
// Migrated from vector.js, sparse-set.js, sparse-queue-set.js, sparse-map.js.

const std = @import("std");

// ============================================================================
// 1. Vector<T> (vector.js) — Growable Typed Vector & All Typed Aliases
// ============================================================================

/// Options for configuring `Vector<T>` growth policy.
pub struct VectorOptions {
    initial_length: usize = 8,
    max_length: usize = 0, // 0 means unbounded
    growth_factor: f64 = 2.0,
}

/// Growable contiguous vector mirroring mnemonist's `Vector` and typed variants.
pub struct Vector<T> {
    items: []T = [],
    length: usize = 0,
    capacity: usize = 0,
    max_length: usize = 0,
    growth_factor: f64 = 2.0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a Vector with default growth options (initial capacity 8).
    pub static fn init(allocator: std.mem.Allocator): Vector<T>! {
        return try Vector<T>.initWithOptions(allocator, VectorOptions{});
    }

    /// Create a Vector with explicit `VectorOptions`.
    pub static fn initWithOptions(allocator: std.mem.Allocator, opts: VectorOptions): Vector<T>! {
        const cap: usize = if (opts.initial_length == 0) 8 else opts.initial_length;
        const gf: f64 = if (opts.growth_factor <= 1.0) 2.0 else opts.growth_factor;
        const buf = try unsafe { allocator.alloc(T, cap) };
        return Vector<T>{
            items: buf,
            length: 0,
            capacity: cap,
            max_length: opts.max_length,
            growth_factor: gf,
            allocator: allocator,
        };
    }

    /// Create a Vector initialized from an existing slice.
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): Vector<T>! {
        const cap = if (source.len < 8) 8 else source.len;
        let v = try Vector<T>.initWithOptions(allocator, VectorOptions{ initial_length: cap });
        if (source.len > 0) {
            @memcpy(v.items[0..source.len], source);
            v.length = source.len;
        }
        return v;
    }

    /// Free the backing array.
    pub fn deinit(*_) {
        if (_.items.len > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = [];
        _.length = 0;
        _.capacity = 0;
    }

    /// Current number of active elements.
    pub fn size(): usize {
        return _.length;
    }

    /// Alias for `size()`.
    pub fn len(): usize {
        return _.length;
    }

    /// Current allocated capacity.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Returns true if vector has zero elements.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Reallocate backing buffer to at least `new_cap` elements.
    pub fn reallocate(*_, new_cap: usize)! {
        let target = new_cap;
        if (_.max_length > 0 && target > _.max_length) {
            target = _.max_length;
        }
        if (target <= _.capacity) return;
        let new_buf = try unsafe { _.allocator.alloc(T, target) };
        if (_.length > 0) {
            @memcpy(new_buf[0.._.length], _.items[0.._.length]);
        }
        if (_.items.len > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = new_buf;
        _.capacity = target;
    }

    /// Grow the vector according to its `growth_factor`.
    pub fn grow(*_)! {
        const cur_f: f64 = @floatFromInt(if (_.capacity == 0) 4 else _.capacity);
        let next_cap: usize = @intFromFloat(@ceil(cur_f * _.growth_factor));
        if (next_cap <= _.capacity) {
            next_cap = _.capacity + 1;
        }
        try _.reallocate(next_cap);
    }

    /// Resize logical length to `new_len`, filling newly exposed slots with `fill_val`.
    pub fn resize(*_, new_len: usize, fill_val: T)! {
        if (new_len > _.capacity) {
            try _.reallocate(new_len);
        }
        if (new_len > _.length) {
            let i = _.length;
            while (i < new_len) : (i += 1) {
                _.items[i] = fill_val;
            }
        }
        _.length = new_len;
    }

    /// Push an element to the back of the vector. Returns new length.
    pub fn push(*_, item: T): usize! {
        if (_.length >= _.capacity) {
            try _.grow();
        }
        if (_.length >= _.capacity) return error.Overflow;
        _.items[_.length] = item;
        _.length += 1;
        return _.length;
    }

    /// Append all elements from `source`.
    pub fn extend(*_, source: []const T): usize! {
        if (source.len == 0) return _.length;
        const needed = _.length + source.len;
        if (needed > _.capacity) {
            let next_cap = if (_.capacity == 0) 8 else _.capacity;
            while (next_cap < needed) {
                next_cap *= 2;
            }
            try _.reallocate(next_cap);
        }
        if (needed > _.capacity) return error.Overflow;
        @memcpy(_.items[_.length..needed], source);
        _.length = needed;
        return _.length;
    }

    /// Pop and return the last element, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        return _.items[_.length];
    }

    /// Peek at the last element without removing it.
    pub fn peek(): T? {
        if (_.length == 0) return null;
        return _.items[_.length - 1];
    }

    /// Read element at `index`, or null if out of bounds.
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.items[index];
    }

    /// Write element at `index`; returns false if out of bounds.
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.length) return false;
        _.items[index] = value;
        return true;
    }

    /// Remove element at `index` in O(1) by swapping with the last element.
    pub fn swapRemove(*_, index: usize): T? {
        if (index >= _.length) return null;
        const removed = _.items[index];
        _.length -= 1;
        if (index < _.length) {
            _.items[index] = _.items[_.length];
        }
        return removed;
    }

    /// Remove element at `index` preserving relative order (O(N)).
    pub fn orderedRemove(*_, index: usize): T? {
        if (index >= _.length) return null;
        const removed = _.items[index];
        let i = index;
        while (i + 1 < _.length) : (i += 1) {
            _.items[i] = _.items[i + 1];
        }
        _.length -= 1;
        return removed;
    }

    /// Fill active range `[0, length)` with `value`.
    pub fn fill(*_, value: T) {
        if (_.length == 0) return;
        @memset(_.items[0.._.length], value);
    }

    /// Reverse active elements in-place.
    pub fn reverse(*_) {
        if (_.length <= 1) return;
        let i: usize = 0;
        let j: usize = _.length - 1;
        while (i < j) {
            const tmp = _.items[i];
            _.items[i] = _.items[j];
            _.items[j] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Clear logical length to 0 in O(1).
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Return a read-only slice view of the active elements.
    pub fn slice(): []const T {
        return _.items[0.._.length];
    }

    /// Return a mutable slice view of the active elements.
    pub fn sliceMut(*_): []T {
        return _.items[0.._.length];
    }

    /// Clone active elements into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        if (_.length > 0) {
            @memcpy(out, _.items[0.._.length]);
        }
        return out;
    }
}

/// Typed Vector aliases matching all mnemonist/vector.js exports.
pub type Uint8Vector = Vector<u8>;
pub type Uint8ClampedVector = Vector<u8>;
pub type Int8Vector = Vector<i8>;
pub type Uint16Vector = Vector<u16>;
pub type Int16Vector = Vector<i16>;
pub type Uint32Vector = Vector<u32>;
pub type Int32Vector = Vector<i32>;
pub type Float32Vector = Vector<f32>;
pub type Float64Vector = Vector<f64>;
pub type PointerVector = Vector<usize>;

// ============================================================================
// 2. SparseSet (sparse-set.js) — O(1) Integer Set over [0, length)
// ============================================================================

/// Briggs-Torczon SparseSet supporting O(1) `add`, `has`, `delete`, `clear`,
/// and dense iteration over integer keys in `[0, length)`.
pub struct SparseSet {
    dense: []usize,
    sparse: []usize,
    length: usize,
    size_val: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a SparseSet covering domain `[0, length)`.
    pub static fn init(allocator: std.mem.Allocator, length: usize): SparseSet! {
        let dense = try unsafe { allocator.alloc(usize, length) };
        let sparse = try unsafe { allocator.alloc(usize, length) };
        @memset(dense, 0);
        @memset(sparse, 0);
        return SparseSet{
            dense: dense,
            sparse: sparse,
            length: length,
            size_val: 0,
            allocator: allocator,
        };
    }

    /// Free dense and sparse arrays.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.dense); }
        unsafe { _.allocator.free(_.sparse); }
        _.dense = [];
        _.sparse = [];
        _.length = 0;
        _.size_val = 0;
    }

    /// Number of members currently in the set.
    pub fn size(): usize {
        return _.size_val;
    }

    /// Maximum domain size (`length`).
    pub fn capacity(): usize {
        return _.length;
    }

    /// Returns true if the set is empty.
    pub fn isEmpty(): bool {
        return _.size_val == 0;
    }

    /// Check if `member` is in the set in O(1).
    pub fn has(member: usize): bool {
        if (member >= _.length) return false;
        const idx = _.sparse[member];
        return idx < _.size_val && _.dense[idx] == member;
    }

    /// Alias for `has`.
    pub fn testMember(member: usize): bool {
        return _.has(member);
    }

    /// Add `member` to the set in O(1). Returns true if newly inserted.
    pub fn add(*_, member: usize): bool {
        if (member >= _.length) return false;
        if (_.has(member)) return false;
        const idx = _.size_val;
        _.dense[idx] = member;
        _.sparse[member] = idx;
        _.size_val += 1;
        return true;
    }

    /// Remove `member` from the set in O(1) via swap-with-last. Returns true if removed.
    pub fn delete(*_, member: usize): bool {
        if (!_.has(member)) return false;
        const idx = _.sparse[member];
        _.size_val -= 1;
        const last = _.dense[_.size_val];
        _.dense[idx] = last;
        _.sparse[last] = idx;
        return true;
    }

    /// Clear all elements in O(1) without touching memory!
    pub fn clear(*_) {
        _.size_val = 0;
    }

    /// Dense slice view of all currently present members.
    pub fn denseSlice(): []const usize {
        return _.dense[0.._.size_val];
    }

    /// Populate another SparseSet with the union of this set and `other`.
    pub fn unionInto(other: SparseSet, dest: *SparseSet) {
        dest.clear();
        let i: usize = 0;
        while (i < _.size_val) : (i += 1) {
            * = dest.add(_.dense[i]);
        }
        i = 0;
        while (i < other.size_val) : (i += 1) {
            * = dest.add(other.dense[i]);
        }
    }

    /// Populate `dest` with the intersection of this set and `other`.
    pub fn intersectionInto(other: SparseSet, dest: *SparseSet) {
        dest.clear();
        if (_.size_val <= other.size_val) {
            let i: usize = 0;
            while (i < _.size_val) : (i += 1) {
                const m = _.dense[i];
                if (other.has(m)) * = dest.add(m);
            }
        } else {
            let i: usize = 0;
            while (i < other.size_val) : (i += 1) {
                const m = other.dense[i];
                if (_.has(m)) * = dest.add(m);
            }
        }
    }

    /// Copy members into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]usize)! {
        let out = try unsafe { allocator.alloc(usize, _.size_val) };
        if (_.size_val > 0) {
            @memcpy(out, _.dense[0.._.size_val]);
        }
        return out;
    }
}

// ============================================================================
// 3. SparseQueueSet (sparse-queue-set.js) — O(1) Deduplicated Integer Queue
// ============================================================================

/// SparseQueueSet: combines a SparseSet with a FIFO queue so that integers in
/// `[0, length)` can be enqueued with O(1) deduplication and dequeued in FIFO order.
/// Ideal for BFS / graph traversal visited+frontier tracking.
pub struct SparseQueueSet {
    dense: []usize,
    sparse: []usize,
    length: usize,
    head: usize = 0,
    tail: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a SparseQueueSet covering integer domain `[0, length)`.
    pub static fn init(allocator: std.mem.Allocator, length: usize): SparseQueueSet! {
        let dense = try unsafe { allocator.alloc(usize, length) };
        let sparse = try unsafe { allocator.alloc(usize, length) };
        @memset(dense, 0);
        @memset(sparse, 0);
        return SparseQueueSet{
            dense: dense,
            sparse: sparse,
            length: length,
            head: 0,
            tail: 0,
            allocator: allocator,
        };
    }

    /// Free backing arrays.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.dense); }
        unsafe { _.allocator.free(_.sparse); }
        _.dense = [];
        _.sparse = [];
        _.length = 0;
        _.head = 0;
        _.tail = 0;
    }

    /// Number of elements currently queued (between `head` and `tail`).
    pub fn size(): usize {
        return _.tail - _.head;
    }

    /// Total number of unique elements ever added since last `clear()`.
    pub fn visitedCount(): usize {
        return _.tail;
    }

    /// Returns true if there are no remaining elements to dequeue.
    pub fn isEmpty(): bool {
        return _.head >= _.tail;
    }

    /// Returns true if `member` has been added since last `clear()` (whether or not dequeued).
    pub fn has(member: usize): bool {
        if (member >= _.length) return false;
        const idx = _.sparse[member];
        return idx < _.tail && _.dense[idx] == member;
    }

    /// Returns true if `member` is currently still waiting in the queue (not yet dequeued).
    pub fn isQueued(member: usize): bool {
        if (member >= _.length) return false;
        const idx = _.sparse[member];
        return idx >= _.head && idx < _.tail && _.dense[idx] == member;
    }

    /// Add `member` to the queue if not already visited since last `clear()`.
    /// Returns true if newly enqueued.
    pub fn add(*_, member: usize): bool {
        if (member >= _.length) return false;
        if (_.has(member)) return false;
        const idx = _.tail;
        _.dense[idx] = member;
        _.sparse[member] = idx;
        _.tail += 1;
        return true;
    }

    /// Alias for `add`.
    pub fn enqueue(*_, member: usize): bool {
        return _.add(member);
    }

    /// Dequeue the next FIFO element, or null if queue is exhausted.
    pub fn dequeue(*_): usize? {
        if (_.head >= _.tail) return null;
        const v = _.dense[_.head];
        _.head += 1;
        return v;
    }

    /// Peek at the next element to be dequeued without advancing.
    pub fn peek(): usize? {
        if (_.head >= _.tail) return null;
        return _.dense[_.head];
    }

    /// Reset both visited state and queue pointers in O(1).
    pub fn clear(*_) {
        _.head = 0;
        _.tail = 0;
    }

    /// Slice of remaining elements in the queue.
    pub fn remainingSlice(): []const usize {
        return _.dense[_.head.._.tail];
    }

    /// Slice of all visited elements since last `clear()`.
    pub fn denseSlice(): []const usize {
        return _.dense[0.._.tail];
    }
}

// ============================================================================
// 4. SparseMap<V> (sparse-map.js) — O(1) Integer-Keyed Map over [0, length)
// ============================================================================

/// SparseMap<V>: O(1) `set`, `get`, `has`, `delete`, `clear`, and dense iteration
/// mapping integer keys in `[0, length)` to values of type `V`.
pub struct SparseMap<V> {
    dense_keys: []usize,
    dense_vals: []V,
    sparse: []usize,
    length: usize,
    size_val: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a SparseMap over integer key domain `[0, length)`.
    pub static fn init(allocator: std.mem.Allocator, length: usize): SparseMap<V>! {
        let dense_keys = try unsafe { allocator.alloc(usize, length) };
        let dense_vals = try unsafe { allocator.alloc(V, length) };
        let sparse = try unsafe { allocator.alloc(usize, length) };
        @memset(dense_keys, 0);
        @memset(sparse, 0);
        return SparseMap<V>{
            dense_keys: dense_keys,
            dense_vals: dense_vals,
            sparse: sparse,
            length: length,
            size_val: 0,
            allocator: allocator,
        };
    }

    /// Free all backing arrays.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.dense_keys); }
        unsafe { _.allocator.free(_.dense_vals); }
        unsafe { _.allocator.free(_.sparse); }
        _.dense_keys = [];
        _.dense_vals = [];
        _.sparse = [];
        _.length = 0;
        _.size_val = 0;
    }

    /// Number of key-value pairs currently stored.
    pub fn size(): usize {
        return _.size_val;
    }

    /// Maximum key domain (`length`).
    pub fn capacity(): usize {
        return _.length;
    }

    /// Returns true if map is empty.
    pub fn isEmpty(): bool {
        return _.size_val == 0;
    }

    /// Check if `key` exists in O(1).
    pub fn has(key: usize): bool {
        if (key >= _.length) return false;
        const idx = _.sparse[key];
        return idx < _.size_val && _.dense_keys[idx] == key;
    }

    /// Retrieve value for `key` in O(1), or null if absent.
    pub fn get(key: usize): V? {
        if (key >= _.length) return null;
        const idx = _.sparse[key];
        if (idx < _.size_val && _.dense_keys[idx] == key) {
            return _.dense_vals[idx];
        }
        return null;
    }

    /// Insert or update `(key, value)` in O(1). Returns true if key was valid.
    pub fn set(*_, key: usize, value: V): bool {
        if (key >= _.length) return false;
        const idx = _.sparse[key];
        if (idx < _.size_val && _.dense_keys[idx] == key) {
            _.dense_vals[idx] = value;
            return true;
        }
        const pos = _.size_val;
        _.dense_keys[pos] = key;
        _.dense_vals[pos] = value;
        _.sparse[key] = pos;
        _.size_val += 1;
        return true;
    }

    /// Delete `key` in O(1) via swap-with-last. Returns true if deleted.
    pub fn delete(*_, key: usize): bool {
        if (!_.has(key)) return false;
        const idx = _.sparse[key];
        _.size_val -= 1;
        const last_key = _.dense_keys[_.size_val];
        const last_val = _.dense_vals[_.size_val];
        _.dense_keys[idx] = last_key;
        _.dense_vals[idx] = last_val;
        _.sparse[last_key] = idx;
        return true;
    }

    /// Clear all entries in O(1).
    pub fn clear(*_) {
        _.size_val = 0;
    }

    /// Read-only slice of active keys.
    pub fn keysSlice(): []const usize {
        return _.dense_keys[0.._.size_val];
    }

    /// Read-only slice of active values (aligned with `keysSlice()`).
    pub fn valuesSlice(): []const V {
        return _.dense_vals[0.._.size_val];
    }
}

// Mnemonist 0.40.8 — Stacks, Queues, Fixed Deque & Circular Buffer
// Migrated from stack.js, fixed-stack.js, queue.js, fixed-deque.js, circular-buffer.js.

const std = @import("std");
import { ManagedVec } from "cap:col";

// ============================================================================
// 1. Stack<T> (stack.js) — Dynamic LIFO Stack
// ============================================================================

/// Dynamic LIFO stack backed by an unmanaged growable array.
pub struct Stack<T> {
    items: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty Stack with the given allocator.
    pub static fn init(allocator: std.mem.Allocator): Stack<T> {
        return Stack<T>{
            items: ManagedVec<T>.init(allocator),
            allocator: allocator,
        };
    }

    /// Create an empty Stack pre-allocated to `capacity` elements.
    pub static fn initCapacity(allocator: std.mem.Allocator, capacity: usize): Stack<T>! {
        let s = Stack<T>{
            items: ManagedVec<T>.init(allocator),
            allocator: allocator,
        };
        try s.items.reserve(capacity);
        return s;
    }

    /// Create a Stack initialized from an existing slice (last element on top).
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): Stack<T>! {
        let s = Stack<T>.init(allocator);
        try s.items.appendSlice(source);
        return s;
    }

    /// Free all allocated memory.
    pub fn deinit(*_) {
        _.items.deinit();
    }

    /// Number of items currently in the stack.
    pub fn size(): usize {
        return _.items.items.len;
    }

    /// Alias for `size()` matching JS length convention.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Returns true if the stack has no items.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Push a value onto the top of the stack. Returns the new size.
    pub fn push(*_, item: T): usize! {
        try _.items.push(item);
        return _.items.items.len;
    }

    /// Push all elements from a slice onto the stack in order.
    pub fn pushSlice(*_, source: []const T): usize! {
        try _.items.appendSlice(source);
        return _.items.items.len;
    }

    /// Pop and return the top item, or null if empty.
    pub fn pop(*_): T? {
        if (_.items.items.len == 0) return null;
        return _.items.pop();
    }

    /// Peek at the top item without removing it, or null if empty.
    pub fn peek(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    /// Peek at the `offset`-th item from the top (0 = top).
    pub fn peekAt(offset: usize): T? {
        if (offset >= _.items.items.len) return null;
        return _.items.items[_.items.items.len - 1 - offset];
    }

    /// Remove all items while retaining allocated capacity.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    /// Reverse the elements of the stack in-place.
    pub fn reverse(*_) {
        const n = _.items.items.len;
        if (n <= 1) return;
        let i: usize = 0;
        let j: usize = n - 1;
        while (i < j) {
            const tmp = _.items.items[i];
            _.items.items[i] = _.items.items[j];
            _.items.items[j] = tmp;
            i += 1;
            j -= 1;
        }
    }

    /// Return a newly allocated slice in LIFO (top-to-bottom) order.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        const n = _.items.items.len;
        let out = try unsafe { allocator.alloc(T, n) };
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = _.items.items[n - 1 - i];
        }
        return out;
    }

    /// Return a read-only view of the underlying bottom-to-top buffer.
    pub fn asSlice(): []const T {
        return _.items.items;
    }

    /// Consume the stack into a newly allocated slice in LIFO order and clear it.
    pub fn consume(*_, allocator: std.mem.Allocator): ([]T)! {
        const out = try _.toSlice(allocator);
        _.clear();
        return out;
    }
}

// ============================================================================
// 2. FixedStack<T> (fixed-stack.js) — Fixed-Capacity LIFO Stack
// ============================================================================

/// Error set for fixed-capacity stack/deque operations.
pub err FixedContainerError {
    Overflow,
    InvalidCapacity,
    IndexOutOfBounds,
}

/// Fixed-capacity stack backed by a single pre-allocated contiguous buffer.
pub struct FixedStack<T> {
    items: []T,
    capacity: usize,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a FixedStack with exact `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): FixedStack<T>! {
        const buf = try unsafe { allocator.alloc(T, capacity) };
        return FixedStack<T>{
            items: buf,
            capacity: capacity,
            length: 0,
            allocator: allocator,
        };
    }

    /// Construct a FixedStack from an existing slice (capacity = source.len).
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): FixedStack<T>! {
        let s = try FixedStack<T>.init(allocator, source.len);
        if (source.len > 0) {
            @memcpy(s.items[0..source.len], source);
            s.length = source.len;
        }
        return s;
    }

    /// Free the backing buffer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.items); }
        _.items = [];
        _.length = 0;
        _.capacity = 0;
    }

    /// Current number of elements in the stack.
    pub fn size(): usize {
        return _.length;
    }

    /// Maximum capacity of the stack.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Remaining free slots before overflow.
    pub fn remaining(): usize {
        return _.capacity - _.length;
    }

    /// Returns true if the stack is empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Returns true if the stack is at full capacity.
    pub fn isFull(): bool {
        return _.length >= _.capacity;
    }

    /// Push a value onto the stack; returns Overflow error if full.
    pub fn push(*_, item: T): usize! {
        if (_.length >= _.capacity) return FixedContainerError.Overflow;
        _.items[_.length] = item;
        _.length += 1;
        return _.length;
    }

    /// Attempt to push without error; returns false if full.
    pub fn tryPush(*_, item: T): bool {
        if (_.length >= _.capacity) return false;
        _.items[_.length] = item;
        _.length += 1;
        return true;
    }

    /// Pop and return the top element, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        return _.items[_.length];
    }

    /// Peek at the top element without removing it.
    pub fn peek(): T? {
        if (_.length == 0) return null;
        return _.items[_.length - 1];
    }

    /// Access element by index from bottom (0 = oldest, size-1 = top).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.items[index];
    }

    /// Clear all elements in O(1).
    pub fn clear(*_) {
        _.length = 0;
    }

    /// Copy stack contents in LIFO order to a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.items[_.length - 1 - i];
        }
        return out;
    }

    /// Return a read-only view of the active bottom-to-top elements.
    pub fn asSlice(): []const T {
        return _.items[0.._.length];
    }
}

// ============================================================================
// 3. Queue<T> (queue.js) — Dynamic Growable FIFO Queue
// ============================================================================

/// Dynamic FIFO Queue implemented as an auto-resizing ring buffer.
/// Provides O(1) amortized enqueue and O(1) dequeue with zero shifting.
pub struct Queue<T> {
    items: []T = [],
    head: usize = 0,
    tail: usize = 0,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty Queue.
    pub static fn init(allocator: std.mem.Allocator): Queue<T> {
        return Queue<T>{
            items: [],
            head: 0,
            tail: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Create an empty Queue with initial power-of-two capacity.
    pub static fn initCapacity(allocator: std.mem.Allocator, min_cap: usize): Queue<T>! {
        let cap: usize = 8;
        while (cap < min_cap) {
            cap <<= 1;
        }
        const buf = try unsafe { allocator.alloc(T, cap) };
        return Queue<T>{
            items: buf,
            head: 0,
            tail: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Create a Queue populated with elements from `source` (first element dequeued first).
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): Queue<T>! {
        let q = try Queue<T>.initCapacity(allocator, if (source.len < 8) 8 else source.len);
        let i: usize = 0;
        while (i < source.len) : (i += 1) {
            * = try q.enqueue(source[i]);
        }
        return q;
    }

    /// Free allocated memory.
    pub fn deinit(*_) {
        if (_.items.len > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = [];
        _.head = 0;
        _.tail = 0;
        _.length = 0;
    }

    /// Number of elements in the queue.
    pub fn size(): usize {
        return _.length;
    }

    /// Returns true if the queue has no elements.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Current backing ring capacity.
    pub fn capacity(): usize {
        return _.items.len;
    }

    /// Internal growth routine doubling the ring capacity.
    fn grow(*_)! {
        const old_cap = _.items.len;
        const new_cap: usize = if (old_cap == 0) 8 else old_cap * 2;
        let new_buf = try unsafe { _.allocator.alloc(T, new_cap) };
        if (_.length > 0 && old_cap > 0) {
            let i: usize = 0;
            while (i < _.length) : (i += 1) {
                new_buf[i] = _.items[(_.head + i) & (old_cap - 1)];
            }
        }
        if (old_cap > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = new_buf;
        _.head = 0;
        _.tail = _.length;
    }

    /// Enqueue an item at the back of the queue. Returns new size.
    pub fn enqueue(*_, item: T): usize! {
        if (_.length == _.items.len) {
            try _.grow();
        }
        const mask = _.items.len - 1;
        _.items[_.tail] = item;
        _.tail = (_.tail + 1) & mask;
        _.length += 1;
        return _.length;
    }

    /// Alias for `enqueue` matching JS Array-like push.
    pub fn push(*_, item: T): usize! {
        return try _.enqueue(item);
    }

    /// Dequeue and return the front item, or null if empty.
    pub fn dequeue(*_): T? {
        if (_.length == 0) return null;
        const mask = _.items.len - 1;
        const v = _.items[_.head];
        _.head = (_.head + 1) & mask;
        _.length -= 1;
        return v;
    }

    /// Alias for `dequeue`.
    pub fn shift(*_): T? {
        return _.dequeue();
    }

    /// Peek at the front element without removing it.
    pub fn peek(): T? {
        if (_.length == 0) return null;
        return _.items[_.head];
    }

    /// Peek at the back (most recently enqueued) element without removing it.
    pub fn peekLast(): T? {
        if (_.length == 0) return null;
        const mask = _.items.len - 1;
        const last_idx = (_.tail + _.items.len - 1) & mask;
        return _.items[last_idx];
    }

    /// Peek at the `offset`-th element from the front (0 = front).
    pub fn get(offset: usize): T? {
        if (offset >= _.length) return null;
        const mask = _.items.len - 1;
        return _.items[(_.head + offset) & mask];
    }

    /// Clear all items in O(1), keeping allocated memory.
    pub fn clear(*_) {
        _.head = 0;
        _.tail = 0;
        _.length = 0;
    }

    /// Copy elements in FIFO order into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        if (_.length == 0) return out;
        const mask = _.items.len - 1;
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.items[(_.head + i) & mask];
        }
        return out;
    }

    /// Consume all elements into a slice and clear the queue.
    pub fn consume(*_, allocator: std.mem.Allocator): ([]T)! {
        const out = try _.toSlice(allocator);
        _.clear();
        return out;
    }
}

// ============================================================================
// 4. FixedDeque<T> (fixed-deque.js) — Fixed-Capacity Double-Ended Queue
// ============================================================================

/// Fixed-capacity circular double-ended queue supporting O(1) push, pop, shift, unshift.
pub struct FixedDeque<T> {
    items: []T,
    capacity: usize,
    start: usize = 0,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a FixedDeque with exact `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): FixedDeque<T>! {
        const buf = try unsafe { allocator.alloc(T, capacity) };
        return FixedDeque<T>{
            items: buf,
            capacity: capacity,
            start: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Construct a FixedDeque initialized from a slice.
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): FixedDeque<T>! {
        let d = try FixedDeque<T>.init(allocator, source.len);
        if (source.len > 0) {
            @memcpy(d.items[0..source.len], source);
            d.length = source.len;
        }
        return d;
    }

    /// Free the backing buffer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.items); }
        _.items = [];
        _.capacity = 0;
        _.start = 0;
        _.length = 0;
    }

    /// Number of items currently stored.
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

    /// Push an item to the back of the deque. Returns Overflow if full.
    pub fn push(*_, item: T): usize! {
        if (_.length >= _.capacity) return FixedContainerError.Overflow;
        const idx = (_.start + _.length) % _.capacity;
        _.items[idx] = item;
        _.length += 1;
        return _.length;
    }

    /// Prepend an item to the front of the deque. Returns Overflow if full.
    pub fn unshift(*_, item: T): usize! {
        if (_.length >= _.capacity) return FixedContainerError.Overflow;
        if (_.start == 0) {
            _.start = _.capacity - 1;
        } else {
            _.start -= 1;
        }
        _.items[_.start] = item;
        _.length += 1;
        return _.length;
    }

    /// Remove and return the back item, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        const idx = (_.start + _.length) % _.capacity;
        return _.items[idx];
    }

    /// Remove and return the front item, or null if empty.
    pub fn shift(*_): T? {
        if (_.length == 0) return null;
        const v = _.items[_.start];
        _.start += 1;
        if (_.start >= _.capacity) _.start = 0;
        _.length -= 1;
        return v;
    }

    /// Peek at the front item without removing it.
    pub fn peekFirst(): T? {
        if (_.length == 0) return null;
        return _.items[_.start];
    }

    /// Peek at the back item without removing it.
    pub fn peekLast(): T? {
        if (_.length == 0) return null;
        const idx = (_.start + _.length - 1) % _.capacity;
        return _.items[idx];
    }

    /// Random-access read at logical index `index` (0 = front).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.items[(_.start + index) % _.capacity];
    }

    /// Random-access write at logical index `index` (0 = front).
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.length) return false;
        _.items[(_.start + index) % _.capacity] = value;
        return true;
    }

    /// Rotate the deque left by `steps` positions in O(1) when full, or element-wise otherwise.
    pub fn rotateLeft(*_, steps: usize) {
        if (_.length <= 1) return;
        const k = steps % _.length;
        if (k == 0) return;
        if (_.length == _.capacity) {
            _.start = (_.start + k) % _.capacity;
            return;
        }
        let i: usize = 0;
        while (i < k) : (i += 1) {
            if (v := _.shift()) {
                * = _.push(v) catch unreachable;
            }
        }
    }

    /// Rotate the deque right by `steps` positions.
    pub fn rotateRight(*_, steps: usize) {
        if (_.length <= 1) return;
        const k = steps % _.length;
        if (k == 0) return;
        if (_.length == _.capacity) {
            _.start = (_.start + _.capacity - k) % _.capacity;
            return;
        }
        let i: usize = 0;
        while (i < k) : (i += 1) {
            if (v := _.pop()) {
                * = _.unshift(v) catch unreachable;
            }
        }
    }

    /// Clear all elements in O(1).
    pub fn clear(*_) {
        _.start = 0;
        _.length = 0;
    }

    /// Copy elements in front-to-back order to a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.items[(_.start + i) % _.capacity];
        }
        return out;
    }
}

// ============================================================================
// 5. CircularBuffer<T> (circular-buffer.js) — Overwriting Ring Buffer
// ============================================================================

/// Fixed-capacity circular ring buffer that automatically overwrites the oldest
/// element when pushing into a full buffer (matching mnemonist CircularBuffer).
pub struct CircularBuffer<T> {
    items: []T,
    capacity: usize,
    start: usize = 0,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a CircularBuffer with exact `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): CircularBuffer<T>! {
        const buf = try unsafe { allocator.alloc(T, capacity) };
        return CircularBuffer<T>{
            items: buf,
            capacity: capacity,
            start: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Create a CircularBuffer from a slice (capacity = source.len).
    pub static fn fromSlice(allocator: std.mem.Allocator, source: []const T): CircularBuffer<T>! {
        let cb = try CircularBuffer<T>.init(allocator, source.len);
        if (source.len > 0) {
            @memcpy(cb.items[0..source.len], source);
            cb.length = source.len;
        }
        return cb;
    }

    /// Free the backing buffer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.items); }
        _.items = [];
        _.capacity = 0;
        _.start = 0;
        _.length = 0;
    }

    /// Number of stored elements (`<= capacity`).
    pub fn size(): usize {
        return _.length;
    }

    /// Maximum ring capacity.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Returns true if full (next push will overwrite the oldest element).
    pub fn isFull(): bool {
        return _.length >= _.capacity;
    }

    /// Push a value to the back, overwriting the oldest element if full.
    /// Returns the evicted oldest element if an overwrite occurred, or null otherwise.
    pub fn push(*_, item: T): T? {
        if (_.capacity == 0) return null;
        if (_.length < _.capacity) {
            const idx = (_.start + _.length) % _.capacity;
            _.items[idx] = item;
            _.length += 1;
            return null;
        }
        const evicted = _.items[_.start];
        _.items[_.start] = item;
        _.start += 1;
        if (_.start >= _.capacity) _.start = 0;
        return evicted;
    }

    /// Remove and return the oldest (front) element, or null if empty.
    pub fn shift(*_): T? {
        if (_.length == 0) return null;
        const v = _.items[_.start];
        _.start += 1;
        if (_.start >= _.capacity) _.start = 0;
        _.length -= 1;
        return v;
    }

    /// Remove and return the newest (back) element, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        const idx = (_.start + _.length) % _.capacity;
        return _.items[idx];
    }

    /// Peek at the oldest (front) element.
    pub fn peekFirst(): T? {
        if (_.length == 0) return null;
        return _.items[_.start];
    }

    /// Peek at the newest (back) element.
    pub fn peekLast(): T? {
        if (_.length == 0) return null;
        const idx = (_.start + _.length - 1) % _.capacity;
        return _.items[idx];
    }

    /// Read element at logical offset `index` (0 = oldest).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.items[(_.start + index) % _.capacity];
    }

    /// Overwrite element at logical offset `index` (0 = oldest).
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.length) return false;
        _.items[(_.start + index) % _.capacity] = value;
        return true;
    }

    /// Clear all elements in O(1).
    pub fn clear(*_) {
        _.start = 0;
        _.length = 0;
    }

    /// Copy elements in oldest-to-newest order into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.items[(_.start + i) % _.capacity];
        }
        return out;
    }
}

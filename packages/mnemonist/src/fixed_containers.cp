// Mnemonist 0.40.8 — FixedQueue, RingDeque, IntLRUCache, IntLRUCacheWithDelete & CountingBloomFilter
// High-performance specialized containers complementing stacks_queues.cp and caches.cp.

const std = @import("std");
import { Hash } from "cap:hash";
import { ManagedAutoMap } from "cap:col";

// ============================================================================
// 1. FixedQueue<T> — Fixed-Capacity Circular FIFO Queue
// ============================================================================

/// Fixed-capacity circular FIFO queue backed by a single contiguous allocation.
/// Zero heap allocations after `init`; O(1) enqueue, dequeue, peek, and clear.
pub struct FixedQueue<T> {
    items: []T,
    capacity: usize,
    head: usize = 0,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate a FixedQueue with exact `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): FixedQueue<T>! {
        const cap = if (capacity == 0) 1 else capacity;
        const buf = try unsafe { allocator.alloc(T, cap) };
        return FixedQueue<T>{
            items: buf,
            capacity: cap,
            head: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Free the backing buffer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.items); }
        _.items = [];
        _.capacity = 0;
        _.head = 0;
        _.length = 0;
    }

    /// Current number of elements stored.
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

    /// Enqueue an item at the back; returns `error.Overflow` if full.
    pub fn enqueue(*_, item: T): usize! {
        if (_.length >= _.capacity) return error.Overflow;
        const idx = (_.head + _.length) % _.capacity;
        _.items[idx] = item;
        _.length += 1;
        return _.length;
    }

    /// Non-failing enqueue returning false if full.
    pub fn tryEnqueue(*_, item: T): bool {
        if (_.length >= _.capacity) return false;
        const idx = (_.head + _.length) % _.capacity;
        _.items[idx] = item;
        _.length += 1;
        return true;
    }

    /// Dequeue and return the front element, or null if empty.
    pub fn dequeue(*_): T? {
        if (_.length == 0) return null;
        const v = _.items[_.head];
        _.head += 1;
        if (_.head >= _.capacity) _.head = 0;
        _.length -= 1;
        return v;
    }

    /// Peek at the front element without removing it.
    pub fn peek(): T? {
        if (_.length == 0) return null;
        return _.items[_.head];
    }

    /// Peek at the back element without removing it.
    pub fn peekLast(): T? {
        if (_.length == 0) return null;
        return _.items[(_.head + _.length - 1) % _.capacity];
    }

    /// Random access at logical index `index` (0 = front).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        return _.items[(_.head + index) % _.capacity];
    }

    /// Clear all items in O(1).
    pub fn clear(*_) {
        _.head = 0;
        _.length = 0;
    }

    /// Copy elements in FIFO order into a newly allocated slice.
    pub fn toSlice(allocator: std.mem.Allocator): ([]T)! {
        let out = try unsafe { allocator.alloc(T, _.length) };
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            out[i] = _.items[(_.head + i) % _.capacity];
        }
        return out;
    }
}

// ============================================================================
// 2. RingDeque<T> — Dynamic Auto-Resizing Double-Ended Queue
// ============================================================================

/// Dynamic power-of-two ring-buffer Deque providing O(1) amortized push,
/// unshift, pop, shift, indexed access, and in-place rotation.
pub struct RingDeque<T> {
    items: []T = [],
    head: usize = 0,
    length: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty RingDeque.
    pub static fn init(allocator: std.mem.Allocator): RingDeque<T> {
        return RingDeque<T>{
            items: [],
            head: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Create a RingDeque with pre-allocated power-of-two capacity `>= min_cap`.
    pub static fn initCapacity(allocator: std.mem.Allocator, min_cap: usize): RingDeque<T>! {
        let cap: usize = 8;
        while (cap < min_cap) {
            cap <<= 1;
        }
        const buf = try unsafe { allocator.alloc(T, cap) };
        return RingDeque<T>{
            items: buf,
            head: 0,
            length: 0,
            allocator: allocator,
        };
    }

    /// Free the backing buffer.
    pub fn deinit(*_) {
        if (_.items.len > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = [];
        _.head = 0;
        _.length = 0;
    }

    /// Number of stored elements.
    pub fn size(): usize {
        return _.length;
    }

    /// Current ring capacity.
    pub fn capacity(): usize {
        return _.items.len;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    fn grow(*_)! {
        const old_cap = _.items.len;
        const new_cap: usize = if (old_cap == 0) 8 else old_cap * 2;
        let new_buf = try unsafe { _.allocator.alloc(T, new_cap) };
        if (_.length > 0 && old_cap > 0) {
            const mask = old_cap - 1;
            let i: usize = 0;
            while (i < _.length) : (i += 1) {
                new_buf[i] = _.items[(_.head + i) & mask];
            }
        }
        if (old_cap > 0) {
            unsafe { _.allocator.free(_.items); }
        }
        _.items = new_buf;
        _.head = 0;
    }

    /// Push `item` to the back of the deque. Returns new size.
    pub fn push(*_, item: T): usize! {
        if (_.length == _.items.len) try _.grow();
        const mask = _.items.len - 1;
        _.items[(_.head + _.length) & mask] = item;
        _.length += 1;
        return _.length;
    }

    /// Prepend `item` to the front of the deque. Returns new size.
    pub fn unshift(*_, item: T): usize! {
        if (_.length == _.items.len) try _.grow();
        const mask = _.items.len - 1;
        _.head = (_.head + _.items.len - 1) & mask;
        _.items[_.head] = item;
        _.length += 1;
        return _.length;
    }

    /// Pop and return the back item, or null if empty.
    pub fn pop(*_): T? {
        if (_.length == 0) return null;
        _.length -= 1;
        const mask = _.items.len - 1;
        return _.items[(_.head + _.length) & mask];
    }

    /// Remove and return the front item, or null if empty.
    pub fn shift(*_): T? {
        if (_.length == 0) return null;
        const mask = _.items.len - 1;
        const v = _.items[_.head];
        _.head = (_.head + 1) & mask;
        _.length -= 1;
        return v;
    }

    /// Peek at front item.
    pub fn peekFirst(): T? {
        if (_.length == 0) return null;
        return _.items[_.head];
    }

    /// Peek at back item.
    pub fn peekLast(): T? {
        if (_.length == 0) return null;
        const mask = _.items.len - 1;
        return _.items[(_.head + _.length - 1) & mask];
    }

    /// Indexed read at `index` (0 = front).
    pub fn get(index: usize): T? {
        if (index >= _.length) return null;
        const mask = _.items.len - 1;
        return _.items[(_.head + index) & mask];
    }

    /// Indexed write at `index` (0 = front).
    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.length) return false;
        const mask = _.items.len - 1;
        _.items[(_.head + index) & mask] = value;
        return true;
    }

    /// Clear all items retaining allocated buffer.
    pub fn clear(*_) {
        _.head = 0;
        _.length = 0;
    }

    /// Copy elements front-to-back into a newly allocated slice.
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
}

// ============================================================================
// 3. IntLRUCache<V> & IntLRUCacheWithDelete<V> — Numeric-Keyed O(1) LRU Cache
// ============================================================================

const ILRU_NONE: usize = std.math.maxInt(usize);

/// Eviction result for integer-keyed LRU caches.
pub struct IntLruEvicted<V> {
    evicted: bool = false,
    key: u64 = 0,
    value: V = undefined,
}

/// High-speed O(1) integer-keyed (`u64`) LRU cache using pointer-compressed
/// parallel arrays + `std.AutoHashMapUnmanaged(u64, usize)`.
pub struct IntLRUCache<V> {
    keys: []u64,
    values: []V,
    forward: []usize,
    backward: []usize,
    items: ManagedAutoMap<u64, usize> = ManagedAutoMap<u64, usize>.init(std.heap.page_allocator),
    capacity: usize,
    length: usize = 0,
    head: usize = ILRU_NONE,
    tail: usize = ILRU_NONE,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate an IntLRUCache with fixed maximum `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): IntLRUCache<V>! {
        const cap = if (capacity == 0) 1 else capacity;
        let keys = try unsafe { allocator.alloc(u64, cap) };
        let values = try unsafe { allocator.alloc(V, cap) };
        let forward = try unsafe { allocator.alloc(usize, cap) };
        let backward = try unsafe { allocator.alloc(usize, cap) };
        @memset(keys, 0);
        @memset(forward, ILRU_NONE);
        @memset(backward, ILRU_NONE);
        return IntLRUCache<V>{
            keys: keys,
            values: values,
            forward: forward,
            backward: backward,
            items: ManagedAutoMap<u64, usize>.init(allocator),
            capacity: cap,
            length: 0,
            head: ILRU_NONE,
            tail: ILRU_NONE,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.keys); }
        unsafe { _.allocator.free(_.values); }
        unsafe { _.allocator.free(_.forward); }
        unsafe { _.allocator.free(_.backward); }
        _.items.deinit();
        _.capacity = 0;
        _.length = 0;
        _.head = ILRU_NONE;
        _.tail = ILRU_NONE;
    }

    pub fn size(): usize {
        return _.length;
    }

    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    fn moveToHead(*_, ptr: usize) {
        if (ptr == _.head) return;
        const prev_ptr = _.backward[ptr];
        const next_ptr = _.forward[ptr];
        if (prev_ptr != ILRU_NONE) _.forward[prev_ptr] = next_ptr;
        if (next_ptr != ILRU_NONE) _.backward[next_ptr] = prev_ptr;
        if (ptr == _.tail) _.tail = prev_ptr;

        _.backward[ptr] = ILRU_NONE;
        _.forward[ptr] = _.head;
        if (_.head != ILRU_NONE) _.backward[_.head] = ptr;
        _.head = ptr;
        if (_.tail == ILRU_NONE) _.tail = ptr;
    }

    pub fn has(key: u64): bool {
        return _.items.contains(key);
    }

    pub fn peek(key: u64): V? {
        if (ptr := _.items.get(key)) return _.values[ptr];
        return null;
    }

    pub fn get(*_, key: u64): V? {
        if (ptr := _.items.get(key)) {
            _.moveToHead(ptr);
            return _.values[ptr];
        }
        return null;
    }

    pub fn setpop(*_, key: u64, value: V): IntLruEvicted<V>! {
        if (ptr := _.items.get(key)) {
            _.values[ptr] = value;
            _.moveToHead(ptr);
            return IntLruEvicted<V>{ evicted: false };
        }
        if (_.length < _.capacity) {
            const slot = _.length;
            _.keys[slot] = key;
            _.values[slot] = value;
            _.backward[slot] = ILRU_NONE;
            _.forward[slot] = _.head;
            if (_.head != ILRU_NONE) {
                _.backward[_.head] = slot;
            } else {
                _.tail = slot;
            }
            _.head = slot;
            _.length += 1;
            try _.items.put(key, slot);
            return IntLruEvicted<V>{ evicted: false };
        }

        const evict_slot = _.tail;
        const evict_key = _.keys[evict_slot];
        const evict_val = _.values[evict_slot];
        * = _.items.remove(evict_key);
        _.keys[evict_slot] = key;
        _.values[evict_slot] = value;
        try _.items.put(key, evict_slot);
        _.moveToHead(evict_slot);

        return IntLruEvicted<V>{
            evicted: true,
            key: evict_key,
            value: evict_val,
        };
    }

    pub fn set(*_, key: u64, value: V)! {
        * = try _.setpop(key, value);
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.length = 0;
        _.head = ILRU_NONE;
        _.tail = ILRU_NONE;
    }
}

/// O(1) integer-keyed (`u64`) LRU cache with explicit O(1) `remove`/`removePop`/`pop`.
pub struct IntLRUCacheWithDelete<V> {
    keys: []u64,
    values: []V,
    forward: []usize,
    backward: []usize,
    free_slots: []usize,
    free_top: usize = 0,
    allocated: usize = 0,
    items: ManagedAutoMap<u64, usize> = ManagedAutoMap<u64, usize>.init(std.heap.page_allocator),
    capacity: usize,
    length: usize = 0,
    head: usize = ILRU_NONE,
    tail: usize = ILRU_NONE,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator, capacity: usize): IntLRUCacheWithDelete<V>! {
        const cap = if (capacity == 0) 1 else capacity;
        let keys = try unsafe { allocator.alloc(u64, cap) };
        let values = try unsafe { allocator.alloc(V, cap) };
        let forward = try unsafe { allocator.alloc(usize, cap) };
        let backward = try unsafe { allocator.alloc(usize, cap) };
        let free_slots = try unsafe { allocator.alloc(usize, cap) };
        @memset(keys, 0);
        @memset(forward, ILRU_NONE);
        @memset(backward, ILRU_NONE);
        @memset(free_slots, 0);
        return IntLRUCacheWithDelete<V>{
            keys: keys,
            values: values,
            forward: forward,
            backward: backward,
            free_slots: free_slots,
            free_top: 0,
            allocated: 0,
            items: ManagedAutoMap<u64, usize>.init(allocator),
            capacity: cap,
            length: 0,
            head: ILRU_NONE,
            tail: ILRU_NONE,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.keys); }
        unsafe { _.allocator.free(_.values); }
        unsafe { _.allocator.free(_.forward); }
        unsafe { _.allocator.free(_.backward); }
        unsafe { _.allocator.free(_.free_slots); }
        _.items.deinit();
        _.capacity = 0;
        _.length = 0;
        _.allocated = 0;
        _.free_top = 0;
        _.head = ILRU_NONE;
        _.tail = ILRU_NONE;
    }

    pub fn size(): usize {
        return _.length;
    }

    fn unlink(*_, ptr: usize) {
        const prev_ptr = _.backward[ptr];
        const next_ptr = _.forward[ptr];
        if (prev_ptr != ILRU_NONE) {
            _.forward[prev_ptr] = next_ptr;
        } else {
            _.head = next_ptr;
        }
        if (next_ptr != ILRU_NONE) {
            _.backward[next_ptr] = prev_ptr;
        } else {
            _.tail = prev_ptr;
        }
        _.forward[ptr] = ILRU_NONE;
        _.backward[ptr] = ILRU_NONE;
    }

    fn linkHead(*_, ptr: usize) {
        _.backward[ptr] = ILRU_NONE;
        _.forward[ptr] = _.head;
        if (_.head != ILRU_NONE) {
            _.backward[_.head] = ptr;
        } else {
            _.tail = ptr;
        }
        _.head = ptr;
    }

    fn moveToHead(*_, ptr: usize) {
        if (ptr == _.head) return;
        _.unlink(ptr);
        _.linkHead(ptr);
    }

    pub fn has(key: u64): bool {
        return _.items.contains(key);
    }

    pub fn peek(key: u64): V? {
        if (ptr := _.items.get(key)) return _.values[ptr];
        return null;
    }

    pub fn get(*_, key: u64): V? {
        if (ptr := _.items.get(key)) {
            _.moveToHead(ptr);
            return _.values[ptr];
        }
        return null;
    }

    pub fn setpop(*_, key: u64, value: V): IntLruEvicted<V>! {
        if (ptr := _.items.get(key)) {
            _.values[ptr] = value;
            _.moveToHead(ptr);
            return IntLruEvicted<V>{ evicted: false };
        }
        if (_.length < _.capacity) {
            let slot: usize = 0;
            if (_.free_top > 0) {
                _.free_top -= 1;
                slot = _.free_slots[_.free_top];
            } else {
                slot = _.allocated;
                _.allocated += 1;
            }
            _.keys[slot] = key;
            _.values[slot] = value;
            _.linkHead(slot);
            _.length += 1;
            try _.items.put(key, slot);
            return IntLruEvicted<V>{ evicted: false };
        }
        const evict_slot = _.tail;
        const evict_key = _.keys[evict_slot];
        const evict_val = _.values[evict_slot];
        * = _.items.remove(evict_key);
        _.keys[evict_slot] = key;
        _.values[evict_slot] = value;
        try _.items.put(key, evict_slot);
        _.moveToHead(evict_slot);
        return IntLruEvicted<V>{
            evicted: true,
            key: evict_key,
            value: evict_val,
        };
    }

    pub fn set(*_, key: u64, value: V)! {
        * = try _.setpop(key, value);
    }

    pub fn removePop(*_, key: u64): V? {
        if (ptr := _.items.get(key)) {
            const val = _.values[ptr];
            * = _.items.remove(key);
            _.unlink(ptr);
            _.free_slots[_.free_top] = ptr;
            _.free_top += 1;
            _.length -= 1;
            return val;
        }
        return null;
    }

    pub fn remove(*_, key: u64): bool {
        return _.removePop(key) != null;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.length = 0;
        _.allocated = 0;
        _.free_top = 0;
        _.head = ILRU_NONE;
        _.tail = ILRU_NONE;
    }
}

// ============================================================================
// 4. CountingBloomFilter — Deletable Saturating-Counter Bloom Filter
// ============================================================================

/// Counting Bloom Filter using 8-bit saturating counters per slot so items can
/// be both added and removed while preserving probabilistic membership testing.
pub struct CountingBloomFilter {
    counters: []u8,
    hash_functions: u32,
    items_count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a CountingBloomFilter sized for `capacity` items with target `error_rate`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize, error_rate: f64 = 0.01): CountingBloomFilter! {
        const cap_f: f64 = @floatFromInt(if (capacity == 0) 1 else capacity);
        const p: f64 = if (error_rate <= 0.0 || error_rate >= 1.0) 0.01 else error_rate;
        const ln2: f64 = 0.6931471805599453;
        const m_raw: usize = @intFromFloat(@ceil(-(cap_f * @log(p)) / (ln2 * ln2)));
        const m: usize = if (m_raw < 8) 8 else m_raw;
        const k_f = @round((@as(f64, @floatFromInt(m)) / cap_f) * ln2);
        const k: u32 = if (k_f < 1.0) 1 else (if (k_f > 32.0) 32 else @intFromFloat(k_f));

        let counters = try unsafe { allocator.alloc(u8, m) };
        @memset(counters, 0);
        return CountingBloomFilter{
            counters: counters,
            hash_functions: k,
            items_count: 0,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.counters); }
        _.counters = [];
        _.items_count = 0;
    }

    pub fn slotCount(): usize {
        return _.counters.len;
    }

    pub fn hashCount(): u32 {
        return _.hash_functions;
    }

    pub fn size(): usize {
        return _.items_count;
    }

    /// Increment all `k` counter slots for `item` (saturating at 255).
    pub fn add(*_, item: []const u8) {
        if (_.counters.len == 0) return;
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.counters.len);
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const idx: usize = usize((h1 +% u64(i) *% h2) % m);
            if (_.counters[idx] < 255) {
                _.counters[idx] += 1;
            }
        }
        _.items_count += 1;
    }

    /// Decrement all `k` counter slots for `item` if currently present.
    /// Returns true if the item appeared to be present and was decremented.
    pub fn remove(*_, item: []const u8): bool {
        if (!_.testItem(item)) return false;
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.counters.len);
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const idx: usize = usize((h1 +% u64(i) *% h2) % m);
            if (_.counters[idx] > 0 && _.counters[idx] < 255) {
                _.counters[idx] -= 1;
            }
        }
        if (_.items_count > 0) _.items_count -= 1;
        return true;
    }

    /// Test membership (`false` = definitely absent, `true` = probably present).
    pub fn testItem(item: []const u8): bool {
        if (_.counters.len == 0) return false;
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.counters.len);
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const idx: usize = usize((h1 +% u64(i) *% h2) % m);
            if (_.counters[idx] == 0) return false;
        }
        return true;
    }

    /// Estimate minimum count (Count-Min upper bound) for `item`.
    pub fn estimateCount(item: []const u8): u8 {
        if (_.counters.len == 0) return 0;
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.counters.len);
        let min_c: u8 = 255;
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const idx: usize = usize((h1 +% u64(i) *% h2) % m);
            if (_.counters[idx] < min_c) min_c = _.counters[idx];
        }
        return min_c;
    }

    /// Clear all counters and reset item count.
    pub fn clear(*_) {
        @memset(_.counters, 0);
        _.items_count = 0;
    }
}

// Mnemonist 0.40.8 — LRUCache, LRUCacheWithDelete, LRUMap, LRUMapWithDelete, LRUStack & BloomFilter
// Migrated from lru-cache.js, lru-cache-with-delete.js, lru-map.js, lru-map-with-delete.js, bloom-filter.js.

const std = @import("std");
import { Hash } from "cap:hash";
import { ManagedStringMap } from "cap:col";

// ============================================================================
// 1. LRUCache<V> (lru-cache.js) — O(1) Pointer-Compressed String-Keyed LRU Cache
// ============================================================================

const LRU_NONE: usize = std.math.maxInt(usize);

/// Eviction result returned by `setpop` when inserting into a full LRU cache.
pub struct LruEvicted<V> {
    evicted: bool = false,
    key: []const u8 = "",
    value: V = undefined,
}

/// High-performance O(1) LRU Cache backed by parallel flat arrays for forward/backward
/// doubly-linked list pointers + `std.StringHashMapUnmanaged(usize)` slot index,
/// faithfully mirroring mnemonist's pointer-compressed `LRUCache`.
pub struct LRUCache<V> {
    keys: [][]const u8,
    values: []V,
    forward: []usize,
    backward: []usize,
    items: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    capacity: usize,
    length: usize = 0,
    head: usize = LRU_NONE,
    tail: usize = LRU_NONE,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate an LRUCache with fixed maximum `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): LRUCache<V>! {
        const cap = if (capacity == 0) 1 else capacity;
        let keys = try unsafe { allocator.alloc([]const u8, cap) };
        let values = try unsafe { allocator.alloc(V, cap) };
        let forward = try unsafe { allocator.alloc(usize, cap) };
        let backward = try unsafe { allocator.alloc(usize, cap) };
        @memset(forward, LRU_NONE);
        @memset(backward, LRU_NONE);
        return LRUCache<V>{
            keys: keys,
            values: values,
            forward: forward,
            backward: backward,
            items: ManagedStringMap<usize>.init(allocator),
            capacity: cap,
            length: 0,
            head: LRU_NONE,
            tail: LRU_NONE,
            allocator: allocator,
        };
    }

    /// Free all backing arrays and hash index.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.keys); }
        unsafe { _.allocator.free(_.values); }
        unsafe { _.allocator.free(_.forward); }
        unsafe { _.allocator.free(_.backward); }
        _.items.deinit();
        _.capacity = 0;
        _.length = 0;
        _.head = LRU_NONE;
        _.tail = LRU_NONE;
    }

    /// Number of entries currently cached.
    pub fn size(): usize {
        return _.length;
    }

    /// Maximum capacity of the cache.
    pub fn maxCapacity(): usize {
        return _.capacity;
    }

    /// Returns true if the cache is empty.
    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    /// Move an existing slot `ptr` to the MRU head in O(1).
    fn moveToHead(*_, ptr: usize) {
        if (ptr == _.head) return;

        const prev_ptr = _.backward[ptr];
        const next_ptr = _.forward[ptr];

        if (prev_ptr != LRU_NONE) _.forward[prev_ptr] = next_ptr;
        if (next_ptr != LRU_NONE) _.backward[next_ptr] = prev_ptr;
        if (ptr == _.tail) _.tail = prev_ptr;

        _.backward[ptr] = LRU_NONE;
        _.forward[ptr] = _.head;
        if (_.head != LRU_NONE) _.backward[_.head] = ptr;
        _.head = ptr;
        if (_.tail == LRU_NONE) _.tail = ptr;
    }

    /// Check if `key` is present without updating recency.
    pub fn has(key: []const u8): bool {
        return _.items.contains(key);
    }

    /// Read value for `key` WITHOUT updating recency.
    pub fn peek(key: []const u8): V? {
        if (ptr := _.items.get(key)) {
            return _.values[ptr];
        }
        return null;
    }

    /// Read value for `key` and promote it to most-recently-used in O(1).
    pub fn get(*_, key: []const u8): V? {
        if (ptr := _.items.get(key)) {
            _.moveToHead(ptr);
            return _.values[ptr];
        }
        return null;
    }

    /// Insert or update `(key, value)`. If full, evicts the least-recently-used entry.
    pub fn set(*_, key: []const u8, value: V)! {
        * = try _.setpop(key, value);
    }

    /// Insert or update `(key, value)` and return any evicted `(key, value)` pair.
    pub fn setpop(*_, key: []const u8, value: V): LruEvicted<V>! {
        // 1. Existing key: update value and promote to head
        if (ptr := _.items.get(key)) {
            _.values[ptr] = value;
            _.moveToHead(ptr);
            return LruEvicted<V>{ evicted: false };
        }

        // 2. Cache not yet full: claim next sequential slot
        if (_.length < _.capacity) {
            const slot = _.length;
            _.keys[slot] = key;
            _.values[slot] = value;
            _.backward[slot] = LRU_NONE;
            _.forward[slot] = _.head;
            if (_.head != LRU_NONE) {
                _.backward[_.head] = slot;
            } else {
                _.tail = slot;
            }
            _.head = slot;
            _.length += 1;
            try _.items.put(key, slot);
            return LruEvicted<V>{ evicted: false };
        }

        // 3. Cache full: evict tail slot and reuse it at head
        const evict_slot = _.tail;
        const evict_key = _.keys[evict_slot];
        const evict_val = _.values[evict_slot];

        * = _.items.remove(evict_key);
        _.keys[evict_slot] = key;
        _.values[evict_slot] = value;
        try _.items.put(key, evict_slot);
        _.moveToHead(evict_slot);

        return LruEvicted<V>{
            evicted: true,
            key: evict_key,
            value: evict_val,
        };
    }

    /// Clear all cached entries in O(1) retaining backing arrays.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.length = 0;
        _.head = LRU_NONE;
        _.tail = LRU_NONE;
    }

    /// Copy keys in MRU-to-LRU order into a newly allocated slice.
    pub fn keysSlice(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = try unsafe { allocator.alloc([]const u8, _.length) };
        let cur = _.head;
        let i: usize = 0;
        while (cur != LRU_NONE && i < _.length) : (i += 1) {
            out[i] = _.keys[cur];
            cur = _.forward[cur];
        }
        return out;
    }

    /// Copy values in MRU-to-LRU order into a newly allocated slice.
    pub fn valuesSlice(allocator: std.mem.Allocator): ([]V)! {
        let out = try unsafe { allocator.alloc(V, _.length) };
        let cur = _.head;
        let i: usize = 0;
        while (cur != LRU_NONE && i < _.length) : (i += 1) {
            out[i] = _.values[cur];
            cur = _.forward[cur];
        }
        return out;
    }
}

// ============================================================================
// 2. LRUCacheWithDelete<V> (lru-cache-with-delete.js) — O(1) LRU + Delete
// ============================================================================

/// O(1) LRU Cache supporting explicit `remove`, `removePop`, and `pop` (evict LRU)
/// using a fixed-capacity freelist stack for O(1) slot reclamation.
pub struct LRUCacheWithDelete<V> {
    keys: [][]const u8,
    values: []V,
    forward: []usize,
    backward: []usize,
    free_slots: []usize,
    free_top: usize = 0,
    allocated: usize = 0,
    items: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    capacity: usize,
    length: usize = 0,
    head: usize = LRU_NONE,
    tail: usize = LRU_NONE,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Allocate an LRUCacheWithDelete with fixed maximum `capacity`.
    pub static fn init(allocator: std.mem.Allocator, capacity: usize): LRUCacheWithDelete<V>! {
        const cap = if (capacity == 0) 1 else capacity;
        let keys = try unsafe { allocator.alloc([]const u8, cap) };
        let values = try unsafe { allocator.alloc(V, cap) };
        let forward = try unsafe { allocator.alloc(usize, cap) };
        let backward = try unsafe { allocator.alloc(usize, cap) };
        let free_slots = try unsafe { allocator.alloc(usize, cap) };
        @memset(forward, LRU_NONE);
        @memset(backward, LRU_NONE);
        @memset(free_slots, 0);
        return LRUCacheWithDelete<V>{
            keys: keys,
            values: values,
            forward: forward,
            backward: backward,
            free_slots: free_slots,
            free_top: 0,
            allocated: 0,
            items: ManagedStringMap<usize>.init(allocator),
            capacity: cap,
            length: 0,
            head: LRU_NONE,
            tail: LRU_NONE,
            allocator: allocator,
        };
    }

    /// Free all backing arrays and hash index.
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
        _.head = LRU_NONE;
        _.tail = LRU_NONE;
    }

    /// Number of entries currently cached.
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

    /// Unlink slot `ptr` from the doubly-linked list without touching `items` or `free_slots`.
    fn unlink(*_, ptr: usize) {
        const prev_ptr = _.backward[ptr];
        const next_ptr = _.forward[ptr];
        if (prev_ptr != LRU_NONE) {
            _.forward[prev_ptr] = next_ptr;
        } else {
            _.head = next_ptr;
        }
        if (next_ptr != LRU_NONE) {
            _.backward[next_ptr] = prev_ptr;
        } else {
            _.tail = prev_ptr;
        }
        _.forward[ptr] = LRU_NONE;
        _.backward[ptr] = LRU_NONE;
    }

    /// Link slot `ptr` at the MRU head.
    fn linkHead(*_, ptr: usize) {
        _.backward[ptr] = LRU_NONE;
        _.forward[ptr] = _.head;
        if (_.head != LRU_NONE) {
            _.backward[_.head] = ptr;
        } else {
            _.tail = ptr;
        }
        _.head = ptr;
    }

    /// Promote existing slot `ptr` to MRU head.
    fn moveToHead(*_, ptr: usize) {
        if (ptr == _.head) return;
        _.unlink(ptr);
        _.linkHead(ptr);
    }

    /// Check if `key` exists without affecting recency.
    pub fn has(key: []const u8): bool {
        return _.items.contains(key);
    }

    /// Read value without affecting recency.
    pub fn peek(key: []const u8): V? {
        if (ptr := _.items.get(key)) {
            return _.values[ptr];
        }
        return null;
    }

    /// Read value and promote to MRU head.
    pub fn get(*_, key: []const u8): V? {
        if (ptr := _.items.get(key)) {
            _.moveToHead(ptr);
            return _.values[ptr];
        }
        return null;
    }

    /// Insert or update `(key, value)`, returning any evicted entry.
    pub fn setpop(*_, key: []const u8, value: V): LruEvicted<V>! {
        if (ptr := _.items.get(key)) {
            _.values[ptr] = value;
            _.moveToHead(ptr);
            return LruEvicted<V>{ evicted: false };
        }

        // Reuse freed slot or allocate next fresh slot if below capacity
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
            return LruEvicted<V>{ evicted: false };
        }

        // Full: evict tail slot and reuse it
        const evict_slot = _.tail;
        const evict_key = _.keys[evict_slot];
        const evict_val = _.values[evict_slot];
        * = _.items.remove(evict_key);
        _.keys[evict_slot] = key;
        _.values[evict_slot] = value;
        try _.items.put(key, evict_slot);
        _.moveToHead(evict_slot);

        return LruEvicted<V>{
            evicted: true,
            key: evict_key,
            value: evict_val,
        };
    }

    /// Insert or update `(key, value)`.
    pub fn set(*_, key: []const u8, value: V)! {
        * = try _.setpop(key, value);
    }

    /// Remove `key` from the cache in O(1), returning its value if present.
    pub fn removePop(*_, key: []const u8): V? {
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

    /// Remove `key` from the cache in O(1). Returns true if key existed.
    pub fn remove(*_, key: []const u8): bool {
        return _.removePop(key) != null;
    }

    /// Alias for `remove`.
    pub fn delete(*_, key: []const u8): bool {
        return _.remove(key);
    }

    /// Evict and return the least-recently-used entry, or null if empty.
    pub fn pop(*_): LruEvicted<V>? {
        if (_.tail == LRU_NONE) return null;
        const slot = _.tail;
        const k = _.keys[slot];
        const v = _.values[slot];
        * = _.items.remove(k);
        _.unlink(slot);
        _.free_slots[_.free_top] = slot;
        _.free_top += 1;
        _.length -= 1;
        return LruEvicted<V>{
            evicted: true,
            key: k,
            value: v,
        };
    }

    /// Clear all entries in O(1).
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.length = 0;
        _.allocated = 0;
        _.free_top = 0;
        _.head = LRU_NONE;
        _.tail = LRU_NONE;
    }

    /// Copy keys in MRU-to-LRU order.
    pub fn keysSlice(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = try unsafe { allocator.alloc([]const u8, _.length) };
        let cur = _.head;
        let i: usize = 0;
        while (cur != LRU_NONE && i < _.length) : (i += 1) {
            out[i] = _.keys[cur];
            cur = _.forward[cur];
        }
        return out;
    }
}

/// Aliases matching mnemonist's `LRUMap` and `LRUMapWithDelete`.
pub const LRUMap = LRUCache;
pub const LRUMapWithDelete = LRUCacheWithDelete;

// ============================================================================
// 3. LRUStack (recency-ordered key stack / bounded MRU set)
// ============================================================================

/// Bounded recency-ordered LRU stack of string keys (MRU at top, LRU evicted at bottom).
pub struct LRUStack {
    cache: LRUCacheWithDelete<u8>,

    pub static fn init(allocator: std.mem.Allocator, capacity: usize): LRUStack! {
        return LRUStack{
            cache: try LRUCacheWithDelete<u8>.init(allocator, capacity),
        };
    }

    pub fn deinit(*_) {
        _.cache.deinit();
    }

    pub fn size(): usize {
        return _.cache.size();
    }

    pub fn maxCapacity(): usize {
        return _.cache.maxCapacity();
    }

    pub fn has(key: []const u8): bool {
        return _.cache.has(key);
    }

    pub fn push(*_, key: []const u8)! {
        try _.cache.set(key, 1);
    }

    pub fn touch(*_, key: []const u8): bool {
        return _.cache.get(key) != null;
    }

    pub fn remove(*_, key: []const u8): bool {
        return _.cache.remove(key);
    }

    pub fn clear(*_) {
        _.cache.clear();
    }

    pub fn toSlice(allocator: std.mem.Allocator): ([][]const u8)! {
        return try _.cache.keysSlice(allocator);
    }
}

// ============================================================================
// 4. BloomFilter (bloom-filter.js) — Optimal Probabilistic Membership Filter
// ============================================================================

/// Probabilistic Bloom Filter using Kirsch-Mitzenmacher double hashing via
/// `cap:hash` MurmurHash3, with optimal `m` (bits) and `k` (hashes) derivation.
pub struct BloomFilter {
    bits: []u32,
    length: usize,        // total bit capacity m
    hash_functions: u32,  // number of hash probes k
    expected_capacity: usize,
    target_error_rate: f64,
    items_added: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Compute optimal bit length `m = ceil(-(n * ln(p)) / (ln(2)^2))`.
    pub static fn optimalBitLength(capacity: usize, error_rate: f64): usize {
        const cap_f: f64 = @floatFromInt(if (capacity == 0) 1 else capacity);
        const p: f64 = if (error_rate <= 0.0 || error_rate >= 1.0) 0.01 else error_rate;
        const ln2: f64 = 0.6931471805599453;
        const m_f = -(cap_f * @log(p)) / (ln2 * ln2);
        const m: usize = @intFromFloat(@ceil(m_f));
        return if (m < 8) 8 else m;
    }

    /// Compute optimal number of hash functions `k = round((m / n) * ln(2))`.
    pub static fn optimalHashCount(bit_length: usize, capacity: usize): u32 {
        const m_f: f64 = @floatFromInt(if (bit_length == 0) 8 else bit_length);
        const n_f: f64 = @floatFromInt(if (capacity == 0) 1 else capacity);
        const ln2: f64 = 0.6931471805599453;
        const k_f = @round((m_f / n_f) * ln2);
        if (k_f < 1.0) return 1;
        if (k_f > 32.0) return 32;
        return @intFromFloat(k_f);
    }

    /// Create a BloomFilter sized for `capacity` items with target `error_rate` (default 0.01).
    pub static fn init(allocator: std.mem.Allocator, capacity: usize, error_rate: f64 = 0.01): BloomFilter! {
        const m = BloomFilter.optimalBitLength(capacity, error_rate);
        const k = BloomFilter.optimalHashCount(m, capacity);
        const words = (m + 31) / 32;
        let bits = try unsafe { allocator.alloc(u32, words) };
        @memset(bits, 0);
        return BloomFilter{
            bits: bits,
            length: m,
            hash_functions: k,
            expected_capacity: capacity,
            target_error_rate: error_rate,
            items_added: 0,
            allocator: allocator,
        };
    }

    /// Create a BloomFilter with explicit `bit_length` and `hash_functions`.
    pub static fn initExact(allocator: std.mem.Allocator, bit_length: usize, hash_functions: u32): BloomFilter! {
        const m = if (bit_length < 8) 8 else bit_length;
        const k = if (hash_functions == 0) 1 else hash_functions;
        const words = (m + 31) / 32;
        let bits = try unsafe { allocator.alloc(u32, words) };
        @memset(bits, 0);
        return BloomFilter{
            bits: bits,
            length: m,
            hash_functions: k,
            expected_capacity: m,
            target_error_rate: 0.01,
            items_added: 0,
            allocator: allocator,
        };
    }

    /// Free the backing bit array.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.bits); }
        _.bits = [];
        _.length = 0;
        _.items_added = 0;
    }

    /// Total bit capacity `m`.
    pub fn bitCount(): usize {
        return _.length;
    }

    /// Number of hash functions `k`.
    pub fn hashCount(): u32 {
        return _.hash_functions;
    }

    /// Number of `add` calls performed.
    pub fn size(): usize {
        return _.items_added;
    }

    /// Insert a byte slice item into the Bloom filter.
    pub fn add(*_, item: []const u8) {
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.length);
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const bit_idx: usize = usize((h1 +% u64(i) *% h2) % m);
            const word_idx = bit_idx >> 5;
            const bit_off: u5 = (bit_idx & 31) as u5;
            _.bits[word_idx] |= (@as(u32, 1) << bit_off);
        }
        _.items_added += 1;
    }

    /// Test whether `item` may be in the set (`false` = definitely absent, `true` = probably present).
    pub fn testItem(item: []const u8): bool {
        const h1: u64 = u64(Hash.murmur3(item, 0));
        const h2: u64 = u64(Hash.murmur3(item, 0x9747b28c)) | 1;
        const m: u64 = u64(_.length);
        let i: u32 = 0;
        while (i < _.hash_functions) : (i += 1) {
            const bit_idx: usize = usize((h1 +% u64(i) *% h2) % m);
            const word_idx = bit_idx >> 5;
            const bit_off: u5 = (bit_idx & 31) as u5;
            if ((_.bits[word_idx] & (@as(u32, 1) << bit_off)) == 0) {
                return false;
            }
        }
        return true;
    }

    /// Count total number of set 1-bits in the filter.
    pub fn popcount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.bits.len) : (i += 1) {
            total += usize(@popCount(_.bits[i]));
        }
        return total;
    }

    /// Estimate the current false-positive probability `(1 - exp(-k * n / m))^k`.
    pub fn rate(): f64 {
        if (_.items_added == 0 || _.length == 0) return 0.0;
        const k_f: f64 = @floatFromInt(_.hash_functions);
        const n_f: f64 = @floatFromInt(_.items_added);
        const m_f: f64 = @floatFromInt(_.length);
        const base = 1.0 - @exp(-(k_f * n_f) / m_f);
        return std.math.pow(f64, base, k_f);
    }

    /// Clear all bits and reset counter.
    pub fn clear(*_) {
        @memset(_.bits, 0);
        _.items_added = 0;
    }

    /// In-place bitwise OR union with another BloomFilter of identical dimensions.
    pub fn unionWith(*_, other: BloomFilter): bool {
        if (_.length != other.length || _.hash_functions != other.hash_functions) return false;
        let i: usize = 0;
        while (i < _.bits.len) : (i += 1) {
            _.bits[i] |= other.bits[i];
        }
        _.items_added += other.items_added;
        return true;
    }

    /// In-place bitwise AND intersection with another BloomFilter of identical dimensions.
    pub fn intersectWith(*_, other: BloomFilter): bool {
        if (_.length != other.length || _.hash_functions != other.hash_functions) return false;
        let i: usize = 0;
        while (i < _.bits.len) : (i += 1) {
            _.bits[i] &= other.bits[i];
        }
        return true;
    }
}

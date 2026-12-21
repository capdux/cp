// Mnemonist 0.40.8 — BiMap, DefaultMap, DefaultWeakMap, FuzzyMap & FuzzyMultiMap
// Migrated from bi-map.js, default-map.js, default-weak-map.js, fuzzy-map.js, fuzzy-multi-map.js.

const std = @import("std");
import { strEq } from "cap:ascii";
import { Hash } from "cap:hash";

// ============================================================================
// 1. BiMap<K, V> (bi-map.js) — Bidirectional 1-to-1 Map
// ============================================================================

/// Entry stored inside a generic BiMap<K, V>.
pub struct BiEntry<K, V> {
    key: K,
    value: V,
}

/// Generic Bidirectional 1-to-1 Map (`K <-> V`) ensuring both keys and values
/// are unique. Setting `(k, v)` automatically removes any prior mapping for `k`
/// or for `v` (matching mnemonist's `BiMap` semantics).
pub struct BiMap<K, V> {
    entries: std.ArrayListUnmanaged(BiEntry<K, V>) = .empty,
    key_eq: fn(K, K) bool,
    val_eq: fn(V, V) bool,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty BiMap with key and value equality predicates.
    pub static fn init(
        allocator: std.mem.Allocator,
        key_eq: fn(K, K) bool,
        val_eq: fn(V, V) bool,
    ): BiMap<K, V> {
        return BiMap<K, V>{
            entries: .empty,
            key_eq: key_eq,
            val_eq: val_eq,
            allocator: allocator,
        };
    }

    /// Free underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    /// Number of bijective pairs currently stored.
    pub fn size(): usize {
        return _.entries.items.len;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Check if forward `key` exists.
    pub fn has(key: K): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) return true;
        }
        return false;
    }

    /// Check if inverse `value` exists.
    pub fn inverseHas(value: V): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.val_eq(_.entries.items[i].value, value)) return true;
        }
        return false;
    }

    /// Forward lookup: `key -> value?`.
    pub fn get(key: K): V? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    /// Inverse lookup: `value -> key?`.
    pub fn inverseGet(value: V): K? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.val_eq(_.entries.items[i].value, value)) {
                return _.entries.items[i].key;
            }
        }
        return null;
    }

    /// Delete mapping by forward `key`. Returns true if found and deleted.
    pub fn delete(*_, key: K): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                * = _.entries.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Delete mapping by inverse `value`. Returns true if found and deleted.
    pub fn inverseDelete(*_, value: V): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.val_eq(_.entries.items[i].value, value)) {
                * = _.entries.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Insert or update `(key, value)` maintaining bijective uniqueness on both sides.
    pub fn set(*_, key: K, value: V)! {
        * = _.delete(key);
        * = _.inverseDelete(value);
        try _.entries.append(_.allocator, BiEntry<K, V>{
            key: key,
            value: value,
        });
    }

    /// Clear all pairs retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Copy all forward keys into a newly allocated slice.
    pub fn keys(allocator: std.mem.Allocator): ([]K)! {
        let out = try unsafe { allocator.alloc(K, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            out[i] = _.entries.items[i].key;
        }
        return out;
    }

    /// Copy all values into a newly allocated slice.
    pub fn values(allocator: std.mem.Allocator): ([]V)! {
        let out = try unsafe { allocator.alloc(V, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            out[i] = _.entries.items[i].value;
        }
        return out;
    }

    /// Read-only view of all stored `(key, value)` entries.
    pub fn asEntries(): []const BiEntry<K, V> {
        return _.entries.items;
    }
}

/// Fast O(1) String-to-String BiMap backed by dual `std.StringHashMapUnmanaged`.
pub struct StringBiMap {
    forward: std.StringHashMapUnmanaged([]const u8) = .empty,
    backward: std.StringHashMapUnmanaged([]const u8) = .empty,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): StringBiMap {
        return StringBiMap{
            forward: .empty,
            backward: .empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.forward.deinit(_.allocator);
        _.backward.deinit(_.allocator);
    }

    pub fn size(): usize {
        return _.forward.count();
    }

    pub fn isEmpty(): bool {
        return _.forward.count() == 0;
    }

    pub fn has(key: []const u8): bool {
        return _.forward.contains(key);
    }

    pub fn inverseHas(value: []const u8): bool {
        return _.backward.contains(value);
    }

    pub fn get(key: []const u8): ([]const u8)? {
        return _.forward.get(key);
    }

    pub fn inverseGet(value: []const u8): ([]const u8)? {
        return _.backward.get(value);
    }

    pub fn set(*_, key: []const u8, value: []const u8)! {
        if (old_val := _.forward.get(key)) {
            * = _.backward.remove(old_val);
        }
        if (old_key := _.backward.get(value)) {
            * = _.forward.remove(old_key);
        }
        try _.forward.put(_.allocator, key, value);
        try _.backward.put(_.allocator, value, key);
    }

    pub fn delete(*_, key: []const u8): bool {
        if (old_val := _.forward.get(key)) {
            * = _.forward.remove(key);
            * = _.backward.remove(old_val);
            return true;
        }
        return false;
    }

    pub fn inverseDelete(*_, value: []const u8): bool {
        if (old_key := _.backward.get(value)) {
            * = _.backward.remove(value);
            * = _.forward.remove(old_key);
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        _.forward.clearRetainingCapacity();
        _.backward.clearRetainingCapacity();
    }
}

// ============================================================================
// 2. DefaultMap<K, V> (default-map.js) — Map with Default Factory
// ============================================================================

/// Entry stored inside DefaultMap<K, V>.
pub struct DefaultMapEntry<K, V> {
    key: K,
    value: V,
}

/// Generic DefaultMap<K, V>: on `get(key)`, if `key` is absent, invokes
/// `factory(key)`, inserts the default value, and returns it (matching Python
/// `defaultdict` and mnemonist's `DefaultMap`).
pub struct DefaultMap<K, V> {
    entries: std.ArrayListUnmanaged(DefaultMapEntry<K, V>) = .empty,
    factory: fn(K) V,
    key_eq: fn(K, K) bool,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a DefaultMap with default factory and key equality predicate.
    pub static fn init(
        allocator: std.mem.Allocator,
        factory: fn(K) V,
        key_eq: fn(K, K) bool,
    ): DefaultMap<K, V> {
        return DefaultMap<K, V>{
            entries: .empty,
            factory: factory,
            key_eq: key_eq,
            allocator: allocator,
        };
    }

    /// Free underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    /// Number of stored keys.
    pub fn size(): usize {
        return _.entries.items.len;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Check if `key` is present without invoking the factory.
    pub fn has(key: K): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) return true;
        }
        return false;
    }

    /// Read value for `key` WITHOUT inserting a default if absent.
    pub fn peek(key: K): V? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    /// Retrieve value for `key`; if missing, creates and inserts `factory(key)`.
    pub fn get(*_, key: K): V! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        const def_val = _.factory(key);
        try _.entries.append(_.allocator, DefaultMapEntry<K, V>{
            key: key,
            value: def_val,
        });
        return def_val;
    }

    /// Explicitly insert or overwrite `(key, value)`.
    pub fn set(*_, key: K, value: V)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                _.entries.items[i].value = value;
                return;
            }
        }
        try _.entries.append(_.allocator, DefaultMapEntry<K, V>{
            key: key,
            value: value,
        });
    }

    /// Delete `key`. Returns true if removed.
    pub fn delete(*_, key: K): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].key, key)) {
                * = _.entries.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Clear all entries retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

/// Fast O(1) String-keyed DefaultMap backed by `std.StringHashMapUnmanaged`.
pub struct StringDefaultMap<V> {
    map: std.StringHashMapUnmanaged(V) = .empty,
    factory: fn([]const u8) V,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator, factory: fn([]const u8) V): StringDefaultMap<V> {
        return StringDefaultMap<V>{
            map: .empty,
            factory: factory,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit(_.allocator);
    }

    pub fn size(): usize {
        return _.map.count();
    }

    pub fn has(key: []const u8): bool {
        return _.map.contains(key);
    }

    pub fn peek(key: []const u8): V? {
        return _.map.get(key);
    }

    pub fn get(*_, key: []const u8): V! {
        if (v := _.map.get(key)) return v;
        const def_val = _.factory(key);
        try _.map.put(_.allocator, key, def_val);
        return def_val;
    }

    pub fn set(*_, key: []const u8, value: V)! {
        try _.map.put(_.allocator, key, value);
    }

    pub fn delete(*_, key: []const u8): bool {
        return _.map.remove(key);
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
    }
}

// ============================================================================
// 3. DefaultWeakMap<V> (default-weak-map.js) — Object-Identity Handle Map
// ============================================================================

/// DefaultWeakMap<V>: maps opaque integer/pointer object handles (`usize`) to
/// default-initialized values without requiring key enumeration, matching
/// mnemonist's `DefaultWeakMap`.
pub struct DefaultWeakMap<V> {
    map: std.AutoHashMapUnmanaged(usize, V) = .empty,
    factory: fn(usize) V,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator, factory: fn(usize) V): DefaultWeakMap<V> {
        return DefaultWeakMap<V>{
            map: .empty,
            factory: factory,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit(_.allocator);
    }

    pub fn has(handle: usize): bool {
        return _.map.contains(handle);
    }

    pub fn peek(handle: usize): V? {
        return _.map.get(handle);
    }

    pub fn get(*_, handle: usize): V! {
        if (v := _.map.get(handle)) return v;
        const def_val = _.factory(handle);
        try _.map.put(_.allocator, handle, def_val);
        return def_val;
    }

    pub fn set(*_, handle: usize, value: V)! {
        try _.map.put(_.allocator, handle, value);
    }

    pub fn delete(*_, handle: usize): bool {
        return _.map.remove(handle);
    }
}

// ============================================================================
// 4. FuzzyMap<V> (fuzzy-map.js) — Hash-Normalized Fuzzy Key Map
// ============================================================================

/// Built-in default normalizer: ASCII lowercase + trim whitespace into caller buffer.
pub fn defaultFuzzyNormalize(allocator: std.mem.Allocator, raw: []const u8): FuzzyBuf ! std.mem.Allocator.Error {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let out = try unsafe { allocator.alloc(u8, trimmed.len) };
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        let ch = trimmed[i];
        if (ch >= 'A' && ch <= 'Z') ch += 32;
        out[i] = ch;
    }
    return out;
}

/// Function type for fuzzy key normalization.
pub type FuzzyBuf = []u8;
pub type FuzzyHashFn = fn(std.mem.Allocator, []const u8) FuzzyBuf ! std.mem.Allocator.Error;

/// FuzzyMap<V>: maps string keys through a configurable hash/normalization
/// function so equivalent fuzzy keys resolve to the same entry.
pub struct FuzzyMap<V> {
    map: std.StringHashMapUnmanaged(V) = .empty,
    owned_keys: std.ArrayListUnmanaged([]u8) = .empty,
    hash_fn: FuzzyHashFn,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a FuzzyMap with a custom key normalization function (defaults to lowercase+trim).
    pub static fn init(
        allocator: std.mem.Allocator,
        hash_fn: FuzzyHashFn = defaultFuzzyNormalize,
    ): FuzzyMap<V> {
        return FuzzyMap<V>{
            map: .empty,
            owned_keys: .empty,
            hash_fn: hash_fn,
            allocator: allocator,
        };
    }

    /// Free all normalized keys and internal hash map.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.deinit(_.allocator);
        _.map.deinit(_.allocator);
    }

    /// Number of distinct normalized keys stored.
    pub fn size(): usize {
        return _.map.count();
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.map.count() == 0;
    }

    /// Insert or update `(raw_key, value)` under its normalized key.
    pub fn set(*_, raw_key: []const u8, value: V)! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        if (_.map.contains(norm)) {
            * = try _.map.put(_.allocator, norm, value);
            // Existing owned key is still used as map key; free temporary `norm`
            unsafe { _.allocator.free(norm); }
            return;
        }
        try _.owned_keys.append(_.allocator, norm);
        try _.map.put(_.allocator, norm, value);
    }

    /// Look up `raw_key` via its normalized key.
    pub fn get(raw_key: []const u8): V?! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        return _.map.get(norm);
    }

    /// Check existence of `raw_key` via its normalized key.
    pub fn has(raw_key: []const u8): bool! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        return _.map.contains(norm);
    }

    /// Delete `raw_key` via its normalized key.
    pub fn delete(*_, raw_key: []const u8): bool! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        return _.map.remove(norm);
    }

    /// Clear all entries and release normalized keys.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.clearRetainingCapacity();
        _.map.clearRetainingCapacity();
    }
}

// ============================================================================
// 5. FuzzyMultiMap<V> (fuzzy-multi-map.js) — Normalized Multi-Value Map
// ============================================================================

/// Bucket of values for a single normalized key in FuzzyMultiMap<V>.
pub struct FuzzyBucket<V> {
    items: std.ArrayListUnmanaged(V) = .empty,
}

/// FuzzyMultiMap<V>: associates each normalized key with a list of values.
pub struct FuzzyMultiMap<V> {
    map: std.StringHashMapUnmanaged(usize) = .empty,
    buckets: std.ArrayListUnmanaged(FuzzyBucket<V>) = .empty,
    owned_keys: std.ArrayListUnmanaged([]u8) = .empty,
    total_size: usize = 0,
    hash_fn: FuzzyHashFn,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create a FuzzyMultiMap with custom key normalization function.
    pub static fn init(
        allocator: std.mem.Allocator,
        hash_fn: FuzzyHashFn = defaultFuzzyNormalize,
    ): FuzzyMultiMap<V> {
        return FuzzyMultiMap<V>{
            map: .empty,
            buckets: .empty,
            owned_keys: .empty,
            total_size: 0,
            hash_fn: hash_fn,
            allocator: allocator,
        };
    }

    /// Free all buckets, normalized keys, and map storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].items.deinit(_.allocator);
        }
        _.buckets.deinit(_.allocator);
        i = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.deinit(_.allocator);
        _.map.deinit(_.allocator);
        _.total_size = 0;
    }

    /// Total number of stored values across all buckets.
    pub fn size(): usize {
        return _.total_size;
    }

    /// Number of distinct normalized keys.
    pub fn dimension(): usize {
        return _.map.count();
    }

    /// Associate `value` with `raw_key` (appends to the normalized bucket).
    pub fn set(*_, raw_key: []const u8, value: V)! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        if (bucket_idx := _.map.get(norm)) {
            unsafe { _.allocator.free(norm); }
            try _.buckets.items[bucket_idx].items.append(_.allocator, value);
            _.total_size += 1;
            return;
        }
        const new_idx = _.buckets.items.len;
        let bucket = FuzzyBucket<V>{ items: .empty };
        try bucket.items.append(_.allocator, value);
        try _.buckets.append(_.allocator, bucket);
        try _.owned_keys.append(_.allocator, norm);
        try _.map.put(_.allocator, norm, new_idx);
        _.total_size += 1;
    }

    /// Retrieve read-only slice of values associated with `raw_key`, or null if absent.
    pub fn get(raw_key: []const u8): ([]const V)?! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        if (bucket_idx := _.map.get(norm)) {
            return _.buckets.items[bucket_idx].items.items;
        }
        return null;
    }

    /// Check if `raw_key` has any associated values.
    pub fn has(raw_key: []const u8): bool! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        return _.map.contains(norm);
    }

    /// Count number of values stored under `raw_key`.
    pub fn count(raw_key: []const u8): usize! {
        const norm = try _.hash_fn(_.allocator, raw_key);
        defer { unsafe { _.allocator.free(norm); } }
        if (bucket_idx := _.map.get(norm)) {
            return _.buckets.items[bucket_idx].items.items.len;
        }
        return 0;
    }

    /// Clear all buckets and keys.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].items.deinit(_.allocator);
        }
        _.buckets.clearRetainingCapacity();
        i = 0;
        while (i < _.owned_keys.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.owned_keys.items[i]); }
        }
        _.owned_keys.clearRetainingCapacity();
        _.map.clearRetainingCapacity();
        _.total_size = 0;
    }
}

// Implementations of hash map and hash set wrappers that avoid observing non-determinism
// in iteration order.
// Ported from `crates.io/cranelift-isle@0.138.1/src/stablemapset.rs`.

const std = @import("std");

/// A wrapper around a hash set which prevents accidentally observing non-deterministic
/// iteration order.
pub struct StableSet<T> {
    inner: std.AutoHashMapUnmanaged(T, void) = std.AutoHashMapUnmanaged(T, void).empty;

    /// Create an empty `StableSet`.
    pub static fn new(): StableSet<T> {
        return StableSet<T> {};
    }

    /// Free allocated memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Clone this set.
    pub fn clone(alloc: std.mem.Allocator): !StableSet<T> {
        return StableSet<T> {
            inner: try _.inner.clone(alloc),
        };
    }

    /// Adds a value to the set. Returns `true` if the value was newly inserted.
    pub fn insert(*_, alloc: std.mem.Allocator, val: T): !bool {
        let gop = try _.inner.getOrPut(alloc, val);
        return !gop.found_existing;
    }

    /// Returns `true` if the set contains `val`.
    pub fn contains(val: T): bool {
        return _.inner.contains(val);
    }

    /// Returns the number of elements in the set.
    pub fn len(): usize {
        return _.inner.count();
    }

    /// Returns `true` if the set is empty.
    pub fn isEmpty(): bool {
        return _.inner.count() == 0;
    }
}

/// A wrapper around a hash map which prevents accidentally observing non-deterministic
/// iteration order.
pub struct StableMap<K, V> {
    inner: std.AutoHashMapUnmanaged(K, V) = std.AutoHashMapUnmanaged(K, V).empty;

    /// Create an empty `StableMap`.
    pub static fn new(): StableMap<K, V> {
        return StableMap<K, V> {};
    }

    /// Free allocated memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Clone this map.
    pub fn clone(alloc: std.mem.Allocator): !StableMap<K, V> {
        return StableMap<K, V> {
            inner: try _.inner.clone(alloc),
        };
    }

    /// Return the number of entries in this map.
    pub fn len(): usize {
        return _.inner.count();
    }

    /// Return `true` if this map is empty.
    pub fn isEmpty(): bool {
        return _.inner.count() == 0;
    }

    /// Insert `(k, v)` into the map, returning the previous value if present.
    pub fn insert(*_, alloc: std.mem.Allocator, k: K, v: V): !V? {
        const prev = _.inner.get(k);
        try _.inner.put(alloc, k, v);
        return prev;
    }

    /// Return `true` if the map contains `k`.
    pub fn containsKey(k: K): bool {
        return _.inner.contains(k);
    }

    /// Get a copy of the value associated with `k`, if present.
    pub fn get(k: K): V? {
        return _.inner.get(k);
    }

    /// Get a mutable pointer to the value associated with `k`, if present.
    pub fn getPtr(*_, k: K): (*V)? {
        return _.inner.getPtr(k);
    }

    /// Get or insert an entry for `k`.
    pub fn getOrPut(*_, alloc: std.mem.Allocator, k: K): !std.AutoHashMapUnmanaged(K, V).GetOrPutResult {
        return _.inner.getOrPut(alloc, k);
    }
}

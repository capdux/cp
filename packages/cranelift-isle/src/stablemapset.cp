// Implementations of hash map and hash set wrappers that avoid observing non-determinism
// in iteration order.
// Ported from `crates.io/cranelift-isle@0.138.1/src/stablemapset.rs`.

const std = @import("std");
import { ManagedAutoMap } from "cap:col";

/// Result of `StableMap.getOrPut`.
pub struct GetOrPutResult<V> {
    pub found_existing: bool = false;
    pub value_ptr: *V;
}

/// A wrapper around a hash set which prevents accidentally observing non-deterministic
/// iteration order.
pub struct StableSet<T> {
    inner: ManagedAutoMap<T, u8> = ManagedAutoMap<T, u8>.init(std.heap.page_allocator);

    /// Create an empty `StableSet`.
    pub static fn new(): StableSet<T> {
        return StableSet<T> {};
    }

    /// Free allocated memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
    }

    /// Clone this set.
    pub fn clone(alloc: std.mem.Allocator): !StableSet<T> {
        let out = ManagedAutoMap<T, u8>.init(alloc);
        let slot: usize = 0;
        const cap = _.inner.slotCount();
        while (slot < cap) : (slot += 1) {
            if (_.inner.isOccupied(slot)) {
                try out.put(_.inner.keyAt(slot), 1);
            }
        }
        return StableSet<T> {
            inner: out,
        };
    }

    /// Adds a value to the set. Returns `true` if the value was newly inserted.
    pub fn insert(*_, alloc: std.mem.Allocator, val: T): !bool {
        if (_.inner.capacity() == 0) {
            _.inner.alloc = alloc;
        }
        if (_.inner.contains(val)) {
            return false;
        }
        try _.inner.put(val, 1);
        return true;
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
    inner: ManagedAutoMap<K, V> = ManagedAutoMap<K, V>.init(std.heap.page_allocator);

    /// Create an empty `StableMap`.
    pub static fn new(): StableMap<K, V> {
        return StableMap<K, V> {};
    }

    /// Free allocated memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
    }

    /// Clone this map.
    pub fn clone(alloc: std.mem.Allocator): !StableMap<K, V> {
        let out = ManagedAutoMap<K, V>.init(alloc);
        let slot: usize = 0;
        const cap = _.inner.slotCount();
        while (slot < cap) : (slot += 1) {
            if (_.inner.isOccupied(slot)) {
                try out.put(_.inner.keyAt(slot), _.inner.valueAt(slot));
            }
        }
        return StableMap<K, V> {
            inner: out,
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
        if (_.inner.capacity() == 0) {
            _.inner.alloc = alloc;
        }
        const prev = _.inner.get(k);
        try _.inner.put(k, v);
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
    pub fn getOrPut(*_, alloc: std.mem.Allocator, k: K): !GetOrPutResult<V> {
        if (_.inner.capacity() == 0) {
            _.inner.alloc = alloc;
        }
        if (ptr := _.inner.getPtr(k)) {
            return GetOrPutResult<V> {
                found_existing: true,
                value_ptr: ptr,
            };
        }
        try _.inner.put(k, undefined);
        return GetOrPutResult<V> {
            found_existing: false,
            value_ptr: _.inner.getPtr(k).?,
        };
    }
}

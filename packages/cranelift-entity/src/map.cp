// Densely numbered entity references as secondary mapping keys.
// Ported 1:1 from `cranelift-entity@0.138.1/src/map.rs`.

const std = @import("std");
import { Keys } from "./keys.cp";
import { Iter, IterMut } from "./iter.cp";

/// A mapping `K -> V` for densely indexed entity references.
///
/// The `SecondaryMap` data structure uses the dense index space to implement a map with a vector.
/// Unlike `PrimaryMap`, a `SecondaryMap` cannot allocate new entity references. It is used to
/// associate secondary information with entities.
///
/// The map does not track whether an entry for a key has been inserted; instead it behaves as if
/// all keys map to `default_val` from the beginning.
///
/// Mirrors Rust `cranelift_entity::SecondaryMap<K, V>`.
pub fn SecondaryMap(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();

        elems: std.ArrayListUnmanaged(V),
        default_val: V,
        allocator: std.mem.Allocator,

        /// Create a new empty `SecondaryMap` with a specified default value and allocator.
        /// Mirrors `SecondaryMap::with_default`.
        pub static fn withDefault(default_v: V, allocator: std.mem.Allocator): Self {
            return Self {
                elems: std.ArrayListUnmanaged(V).empty,
                default_val: default_v,
                allocator: allocator,
            };
        }

        /// Create a new empty `SecondaryMap` using `std.mem.zeroes(V)` as the default value.
        /// Mirrors `SecondaryMap::new` for default-zeroable types.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self.withDefault(std.mem.zeroes(V), allocator);
        }

        /// Create a new empty `SecondaryMap` using `std.heap.page_allocator` and zero default.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Create a new empty `SecondaryMap` with pre-allocated `cap` capacity.
        pub static fn withCapacity(cap: usize, default_v: V, allocator: std.mem.Allocator): !Self {
            let map = Self.withDefault(default_v, allocator);
            try map.elems.ensureTotalCapacity(allocator, cap);
            return map;
        }

        /// Fallible version of `withCapacity`.
        pub static fn tryWithCapacity(cap: usize, default_v: V, allocator: std.mem.Allocator): !Self {
            return Self.withCapacity(cap, default_v, allocator);
        }

        /// Create a `SecondaryMap` initialized from a slice of values and a default value.
        pub static fn fromSlice(src: []const V, default_v: V, allocator: std.mem.Allocator): !Self {
            let map = try Self.withCapacity(src.len, default_v, allocator);
            try map.elems.appendSlice(allocator, src);
            return map;
        }

        /// Release all memory held by this `SecondaryMap`.
        pub fn deinit(*_) {
            _.elems.deinit(_.allocator);
        }

        /// Clone this `SecondaryMap` using the same allocator.
        pub fn clone(): !Self {
            return Self.fromSlice(_.elems.items, _.default_val, _.allocator);
        }

        /// Return the number of elements the map can hold without reallocating.
        pub fn capacity(): usize {
            return _.elems.capacity;
        }

        /// Return the current materialized vector length.
        pub fn len(): usize {
            return _.elems.items.len;
        }

        /// Get a shared pointer to the materialized element at `k` if `k.index() < len()`.
        pub fn get(k: K): (*const V)? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return &_.elems.items[idx];
            }
            return null;
        }

        /// Get a copy of the materialized element at `k`, or `null` if not yet materialized.
        pub fn getVal(k: K): V? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return _.elems.items[idx];
            }
            return null;
        }

        /// Get a mutable pointer to the materialized element at `k` if it exists.
        pub fn getMut(*_, k: K): (*V)? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return &_.elems.items[idx];
            }
            return null;
        }

        /// Immutable indexing into a `SecondaryMap` (mirrors `Index<K>`).
        /// All keys are permitted; untouched entries return `default_val`.
        pub fn at(k: K): V {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return _.elems.items[idx];
            }
            return _.default_val;
        }

        /// Immutable pointer indexing into a `SecondaryMap`.
        /// Returns `&default_val` if `k` has not been materialized yet.
        pub fn atRef(k: K): *const V {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return &_.elems.items[idx];
            }
            return &_.default_val;
        }

        /// Mutable indexing into a `SecondaryMap` (mirrors `IndexMut<K>`).
        /// Automatically grows the backing vector with `default_val` as needed.
        pub fn atMut(*_, k: K): !*V {
            const idx = k.index();
            if (idx >= _.elems.items.len) {
                try _.tryResize(idx + 1);
            }
            return &_.elems.items[idx];
        }

        /// Set the value for `k`, growing the map with `default_val` if needed.
        pub fn set(*_, k: K, val: V): !void {
            let ptr = try _.atMut(k);
            ptr.* = val;
        }

        /// Insert the given key-value pair, returning the old materialized value if it existed.
        pub fn insert(*_, k: K, val: V): !V? {
            return _.tryInsert(k, val);
        }

        /// Fallible version of `insert`.
        pub fn tryInsert(*_, k: K, val: V): !V? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                const old = _.elems.items[idx];
                _.elems.items[idx] = val;
                return old;
            }
            try _.tryResize(idx + 1);
            _.elems.items[idx] = val;
            return null;
        }

        /// Remove the element at `k` if materialized, replacing it with `default_val` and returning the old value.
        pub fn remove(*_, k: K): V? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                const old = _.elems.items[idx];
                _.elems.items[idx] = _.default_val;
                return old;
            }
            return null;
        }

        /// Is this map completely empty (no materialized elements)?
        pub fn isEmpty(): bool {
            return _.elems.items.len == 0;
        }

        /// Remove all entries from this map without freeing capacity.
        pub fn clear(*_) {
            _.elems.clearRetainingCapacity();
        }

        /// Iterate over all materialized `(K, *const V)` pairs in this map.
        pub fn iter(): Iter(K, V) {
            return Iter(K, V).new(_.elems.items);
        }

        /// Iterate over all materialized `(K, *V)` pairs in this map.
        pub fn iterMut(*_): IterMut(K, V) {
            return IterMut(K, V).new(_.elems.items);
        }

        /// Iterate over all materialized keys `0..len()` in this map.
        pub fn keys(): Keys(K) {
            return Keys(K).withLen(_.elems.items.len);
        }

        /// Return the materialized values as a read-only slice.
        pub fn values(): []const V {
            return _.elems.items;
        }

        /// Return the materialized values as a mutable slice.
        pub fn valuesMut(*_): []V {
            return _.elems.items;
        }

        /// Get this map's underlying materialized values as a read-only slice.
        pub fn asValuesSlice(): []const V {
            return _.elems.items;
        }

        /// Get a shared pointer to this map's default value.
        pub fn defaultValue(): *const V {
            return &_.default_val;
        }

        /// Resize the map to have `n` entries, filling newly added slots with `default_val`.
        pub fn resize(*_, n: usize): !void {
            try _.tryResize(n);
        }

        /// Fallible version of `resize`.
        pub fn tryResize(*_, n: usize): !void {
            const cur = _.elems.items.len;
            if (n <= cur) {
                _.elems.items.len = n;
                return;
            }
            try _.elems.ensureTotalCapacity(_.allocator, n);
            let i: usize = cur;
            while (i < n) {
                _.elems.appendAssumeCapacity(_.default_val);
                i += 1;
            }
        }

        /// Semantic equality between two `SecondaryMap`s using `eq_fn`.
        /// Two maps are equal if their defaults are equal and every key maps to an equal value
        /// (trailing entries equal to `default_val` do not affect equality).
        pub fn eqlBy(other: *const Self, eq_fn: *const fn (V, V) bool): bool {
            if (!eq_fn(_.default_val, other.default_val)) {
                return false;
            }
            const len_a = _.elems.items.len;
            const len_b = other.elems.items.len;
            const min_len = if (len_a < len_b) len_a else len_b;
            let i: usize = 0;
            while (i < min_len) {
                if (!eq_fn(_.elems.items[i], other.elems.items[i])) {
                    return false;
                }
                i += 1;
            }
            while (i < len_a) {
                if (!eq_fn(_.elems.items[i], _.default_val)) {
                    return false;
                }
                i += 1;
            }
            let j: usize = min_len;
            while (j < len_b) {
                if (!eq_fn(other.elems.items[j], other.default_val)) {
                    return false;
                }
                j += 1;
            }
            return true;
        }
    };
}

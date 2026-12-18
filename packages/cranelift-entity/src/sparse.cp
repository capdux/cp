// Sparse mapping of entity references to larger value types.
// Ported 1:1 from `cranelift-entity@0.138.1/src/sparse.rs`.
//
// Based on: Briggs & Torczon, "An efficient representation for sparse sets",
// ACM Letters on Programming Languages and Systems, Vol. 2, Issue 1-4, March-Dec 1993.

const std = @import("std");
import { SecondaryMap } from "./map.cp";

/// Trait for extracting keys from values stored in a `SparseMap`.
///
/// All values stored in a `SparseMap` must keep track of their own key in the map and implement
/// this contract to provide access to the key.
/// Mirrors Rust `cranelift_entity::SparseMapValue<K>`.
pub trait SparseMapValue {
    /// Get the entity key index of this sparse map value.
    fn keyIndex(): usize;
}

/// A sparse mapping of entity references `K -> V`.
///
/// Provides:
/// - Memory usage equivalent to `SecondaryMap(K, u32)` + `ArrayList(V)`.
/// - O(1) lookup, insert, remove, and O(1) `clear()`.
/// - Stable dense iteration as fast as a contiguous slice `[]const V`.
///
/// If `V == K`, the value itself acts as its own key (mirroring `impl<T: EntityRef> SparseMapValue<T> for T`).
/// Otherwise, `V` must expose `pub fn key(): K`.
///
/// Mirrors Rust `cranelift_entity::SparseMap<K, V>`.
pub fn SparseMap(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();

        sparse: SecondaryMap(K, u32),
        dense: std.ArrayListUnmanaged(V),
        allocator: std.mem.Allocator,

        /// Extract the key `K` from a stored value `val`.
        static fn extractKey(val: *const V): K {
            if (V == K) {
                return val.*;
            }
            return val.key();
        }

        /// Create a new empty `SparseMap` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Create a new empty `SparseMap` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                sparse: SecondaryMap(K, u32).withDefault(0, allocator),
                dense: std.ArrayListUnmanaged(V).empty,
                allocator: allocator,
            };
        }

        /// Release all memory held by this `SparseMap`.
        pub fn deinit(*_) {
            _.sparse.deinit();
            _.dense.deinit(_.allocator);
        }

        /// Clone this `SparseMap` using the same allocator.
        pub fn clone(): !Self {
            let sp = try _.sparse.clone();
            let dn = std.ArrayListUnmanaged(V).empty;
            try dn.appendSlice(_.allocator, _.dense.items);
            return Self {
                sparse: sp,
                dense: dn,
                allocator: _.allocator,
            };
        }

        /// Return the number of elements currently in the map.
        pub fn len(): usize {
            return _.dense.items.len;
        }

        /// Return `true` if the map contains no elements.
        pub fn isEmpty(): bool {
            return _.dense.items.len == 0;
        }

        /// Remove all elements from the mapping in O(1) time.
        pub fn clear(*_) {
            _.dense.clearRetainingCapacity();
        }

        /// Return the index into `dense` of the value corresponding to `k`, if present.
        fn denseIndex(k: K): usize? {
            if (raw_idx := _.sparse.getVal(k)) {
                const idx = @as(usize, @intCast(raw_idx));
                if (idx < _.dense.items.len) {
                    const entry_key = Self.extractKey(&_.dense.items[idx]);
                    if (entry_key.index() == k.index()) {
                        return idx;
                    }
                }
            }
            return null;
        }

        /// Return a shared pointer to the value corresponding to `k`, if present.
        pub fn get(k: K): (*const V)? {
            if (idx := _.denseIndex(k)) {
                return &_.dense.items[idx];
            }
            return null;
        }

        /// Return a copy of the value corresponding to `k`, if present.
        pub fn getVal(k: K): V? {
            if (idx := _.denseIndex(k)) {
                return _.dense.items[idx];
            }
            return null;
        }

        /// Return a mutable pointer to the value corresponding to `k`, if present.
        ///
        /// Note: the returned value must not be mutated in a way that changes its key.
        pub fn getMut(*_, k: K): (*V)? {
            if (idx := _.denseIndex(k)) {
                return &_.dense.items[idx];
            }
            return null;
        }

        /// Return `true` if the map contains a value corresponding to `k`.
        pub fn containsKey(k: K): bool {
            return _.denseIndex(k) != null;
        }

        /// Convenience alias of `containsKey` for `SparseSet` usage.
        pub fn contains(k: K): bool {
            return _.denseIndex(k) != null;
        }

        /// Insert `val` into the map.
        ///
        /// If the key was not present, returns `null`.
        /// If the key was already present, updates the value and returns the old value.
        pub fn insert(*_, val: V): !V? {
            const k = Self.extractKey(&val);
            if (entry := _.getMut(k)) {
                const old = entry.*;
                entry.* = val;
                return old;
            }
            const idx = _.dense.items.len;
            std.debug.assert(idx <= @as(usize, @intCast(0xFFFF_FFFF)));
            try _.dense.append(_.allocator, val);
            try _.sparse.set(k, @as(u32, @intCast(idx)));
            return null;
        }

        /// Remove the value corresponding to `k` from the map and return it, if present.
        pub fn remove(*_, k: K): V? {
            if (idx := _.denseIndex(k)) {
                const back = _.dense.pop().?;
                if (idx == _.dense.items.len) {
                    return back;
                }
                const back_key = Self.extractKey(&back);
                // Repair `sparse` entry for the moved element (slot already exists).
                if (slot := _.sparse.getMut(back_key)) {
                    slot.* = @as(u32, @intCast(idx));
                }
                const removed = _.dense.items[idx];
                _.dense.items[idx] = back;
                return removed;
            }
            return null;
        }

        /// Remove and return the last value from the dense array, or `null` if empty.
        pub fn pop(*_): V? {
            return _.dense.pop();
        }

        /// Return a read-only slice of all values currently in the map.
        pub fn values(): []const V {
            return _.dense.items;
        }

        /// Return a read-only slice of all values currently in the map.
        /// Alias matching Rust `SparseMap::as_slice`.
        pub fn asSlice(): []const V {
            return _.dense.items;
        }
    };
}

/// A sparse set of entity references.
///
/// Mirrors Rust `pub type SparseSet<T> = SparseMap<T, T>;`.
pub fn SparseSet(comptime T: type): type {
    return SparseMap(T, T);
}

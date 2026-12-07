// Densely numbered entity references as primary mapping keys.
// Ported 1:1 from `cranelift-entity@0.138.1/src/primary.rs`.

const std = @import("std");
import { EntityRange, GetDisjointMutError } from "./entity_ref.cp";
import { Keys } from "./keys.cp";
import { Iter, IterMut, IntoIter, KeyValueRef, KeyValueMut } from "./iter.cp";
import { BoxedSlice } from "./boxed_slice.cp";

/// Result of `PrimaryMap.binarySearchValuesByKey`: either `found` key or `insert_at` key.
pub fn BinarySearchResult(comptime K: type): type {
    return struct {
        /// `true` if an exact match was found; `false` if `key` is the sorted insertion point.
        pub found: bool,
        /// The matching entity key (when `found == true`) or sorted insertion key (when `found == false`).
        pub key: K,
    };
}

/// Result of `PrimaryMap.getDisjointMut`: either `N` disjoint mutable pointers or an error.
pub fn DisjointMutResult(comptime V: type, comptime N: usize): type {
    return struct {
        /// `true` if all `N` keys were in bounds and pairwise distinct.
        pub ok: bool,
        /// Failure reason when `ok == false`.
        pub err_kind: GetDisjointMutError,
        /// Disjoint mutable pointers to the requested elements when `ok == true`.
        pub ptrs: [N]*V,
    };
}

/// A primary mapping `K -> V` allocating dense entity references.
///
/// The `PrimaryMap` data structure uses the dense index space to implement a map with a vector.
/// A primary map contains the main definition of an entity, and it can be used to allocate new
/// entity references with the `push` method.
///
/// Mirrors Rust `cranelift_entity::PrimaryMap<K, V>`.
pub fn PrimaryMap(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const LastRef = KeyValueRef(K, V);
        pub const LastMut = KeyValueMut(K, V);

        elems: std.ArrayListUnmanaged(V),
        allocator: std.mem.Allocator,

        /// Create a new empty `PrimaryMap` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Create a new empty `PrimaryMap` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                elems: std.ArrayListUnmanaged(V).empty,
                allocator: allocator,
            };
        }

        /// Create a new empty `PrimaryMap` with at least `cap` pre-allocated capacity.
        pub static fn withCapacity(cap: usize, allocator: std.mem.Allocator): !Self {
            let map = Self.init(allocator);
            try map.tryReserve(cap);
            return map;
        }

        /// Like `withCapacity`, returning an allocation error on OOM.
        pub static fn tryWithCapacity(cap: usize, allocator: std.mem.Allocator): !Self {
            return Self.withCapacity(cap, allocator);
        }

        /// Create a `PrimaryMap` initialized from a slice of values.
        pub static fn fromSlice(src: []const V, allocator: std.mem.Allocator): !Self {
            let map = try Self.withCapacity(src.len, allocator);
            try map.elems.appendSlice(allocator, src);
            return map;
        }

        /// Release all memory held by this `PrimaryMap`.
        pub fn deinit(*_) {
            _.elems.deinit(_.allocator);
        }

        /// Deep-clone this `PrimaryMap` using the same allocator.
        pub fn clone(): !Self {
            return Self.fromSlice(_.elems.items, _.allocator);
        }

        /// Check if `k` is a valid key in the map.
        pub fn isValid(k: K): bool {
            return k.index() < _.elems.items.len;
        }

        /// Get a shared pointer to the element at `k` if it exists.
        pub fn get(k: K): (*const V)? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return &_.elems.items[idx];
            }
            return null;
        }

        /// Get a copy of the element value at `k` if it exists.
        pub fn getVal(k: K): V? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return _.elems.items[idx];
            }
            return null;
        }

        /// Get the slice of values associated with the given half-open range of keys, if in bounds.
        pub fn getRange(range: EntityRange(K)): ([]const V)? {
            const s = range.start.index();
            const e = range.end.index();
            if (s > e or e > _.elems.items.len) {
                return null;
            }
            return _.elems.items[s..e];
        }

        /// Get a mutable pointer to the element at `k` if it exists.
        pub fn getMut(*_, k: K): (*V)? {
            const idx = k.index();
            if (idx < _.elems.items.len) {
                return &_.elems.items[idx];
            }
            return null;
        }

        /// Raw mutable pointer accessor for borrowing multiple elements simultaneously.
        /// Mirrors `PrimaryMap::get_raw_mut`.
        pub fn getRawMut(*_, k: K): (*V)? {
            return _.getMut(k);
        }

        /// Unchecked/asserting immutable index lookup (mirrors `Index<K>`).
        pub fn at(k: K): V {
            return _.elems.items[k.index()];
        }

        /// Unchecked/asserting immutable pointer lookup.
        pub fn atRef(k: K): *const V {
            return &_.elems.items[k.index()];
        }

        /// Unchecked/asserting mutable pointer lookup (mirrors `IndexMut<K>`).
        pub fn atMut(*_, k: K): *V {
            return &_.elems.items[k.index()];
        }

        /// Overwrite the value at an existing valid key `k`.
        pub fn set(*_, k: K, val: V) {
            _.elems.items[k.index()] = val;
        }

        /// Is this map completely empty?
        pub fn isEmpty(): bool {
            return _.elems.items.len == 0;
        }

        /// Get the total number of entity references created.
        pub fn len(): usize {
            return _.elems.items.len;
        }

        /// Get the allocated capacity of the backing buffer.
        pub fn capacity(): usize {
            return _.elems.capacity;
        }

        /// Iterate over all the keys in this map.
        pub fn keys(): Keys(K) {
            return Keys(K).withLen(_.elems.items.len);
        }

        /// Get this map's underlying values as a read-only slice.
        pub fn values(): []const V {
            return _.elems.items;
        }

        /// Get this map's underlying values as a mutable slice.
        pub fn valuesMut(*_): []V {
            return _.elems.items;
        }

        /// Get this map's underlying values as a read-only slice.
        /// Alias matching Rust `PrimaryMap::as_values_slice`.
        pub fn asValuesSlice(): []const V {
            return _.elems.items;
        }

        /// Iterate over all `(K, *const V)` pairs in this map.
        pub fn iter(): Iter(K, V) {
            return Iter(K, V).new(_.elems.items);
        }

        /// Iterate over all `(K, *V)` pairs in this map.
        pub fn iterMut(*_): IterMut(K, V) {
            return IterMut(K, V).new(_.elems.items);
        }

        /// Consume this `PrimaryMap` and return an owning `IntoIter(K, V)`.
        pub fn intoIter(*_): IntoIter(K, V) {
            const owned = _.elems;
            _.elems = std.ArrayListUnmanaged(V).empty;
            return IntoIter(K, V).new(owned, _.allocator);
        }

        /// Remove all entries from this map without freeing capacity.
        pub fn clear(*_) {
            _.elems.clearRetainingCapacity();
        }

        /// Get the key that will be assigned to the next pushed value.
        pub fn nextKey(): K {
            return K.new(_.elems.items.len);
        }

        /// Append `v` to the mapping, assigning and returning a new dense key.
        pub fn push(*_, v: V): !K {
            const k = _.nextKey();
            try _.elems.append(_.allocator, v);
            return k;
        }

        /// Append all elements from `src` to the mapping.
        pub fn extendSlice(*_, src: []const V): !void {
            try _.elems.appendSlice(_.allocator, src);
        }

        /// Return the last `(K, *const V)` inserted in the map, or `null` if empty.
        pub fn last(): LastRef? {
            const n = _.elems.items.len;
            if (n == 0) {
                return null;
            }
            return LastRef {
                key: K.new(n - 1),
                value: &_.elems.items[n - 1],
            };
        }

        /// Return the last `(K, *V)` inserted in the map, or `null` if empty.
        pub fn lastMut(*_): LastMut? {
            const n = _.elems.items.len;
            if (n == 0) {
                return null;
            }
            return LastMut {
                key: K.new(n - 1),
                value: &_.elems.items[n - 1],
            };
        }

        /// Reserve capacity for at least `additional` more elements.
        pub fn reserve(*_, additional: usize): !void {
            try _.elems.ensureUnusedCapacity(_.allocator, additional);
        }

        /// Fallible version of `reserve`.
        pub fn tryReserve(*_, additional: usize): !void {
            try _.elems.ensureUnusedCapacity(_.allocator, additional);
        }

        /// Reserve capacity for at least `additional` more elements precisely.
        pub fn reserveExact(*_, additional: usize): !void {
            const target = _.elems.items.len + additional;
            try _.elems.ensureTotalCapacityPrecise(_.allocator, target);
        }

        /// Fallible version of `reserveExact`.
        pub fn tryReserveExact(*_, additional: usize): !void {
            const target = _.elems.items.len + additional;
            try _.elems.ensureTotalCapacityPrecise(_.allocator, target);
        }

        /// Shrink the capacity of this `PrimaryMap` to match its current length.
        pub fn shrinkToFit(*_) {
            _.elems.shrinkAndFree(_.allocator, _.elems.items.len);
        }

        /// Consume this `PrimaryMap` and produce a `BoxedSlice(K, V)`.
        pub fn intoBoxedSlice(*_): !BoxedSlice(K, V) {
            const owned = try _.elems.toOwnedSlice(_.allocator);
            return BoxedSlice(K, V).fromRaw(owned, _.allocator);
        }

        /// Return `N` disjoint mutable pointers for the given `indices`.
        ///
        /// Reports `IndexOutOfBounds` if any key is invalid, or `OverlappingIndices`
        /// if any two keys refer to the same index.
        pub fn getDisjointMut(*_, comptime N: usize, indices: [N]K): DisjointMutResult(V, N) {
            const Res = DisjointMutResult(V, N);
            let out: [N]*V = undefined;
            const n = _.elems.items.len;
            let i: usize = 0;
            while (i < N) {
                const idx_i = indices[i].index();
                if (idx_i >= n) {
                    return Res {
                        ok: false,
                        err_kind: GetDisjointMutError.IndexOutOfBounds,
                        ptrs: out,
                    };
                }
                let j: usize = 0;
                while (j < i) {
                    if (indices[j].index() == idx_i) {
                        return Res {
                            ok: false,
                            err_kind: GetDisjointMutError.OverlappingIndices,
                            ptrs: out,
                        };
                    }
                    j += 1;
                }
                out[i] = &_.elems.items[idx_i];
                i += 1;
            }
            return Res {
                ok: true,
                err_kind: GetDisjointMutError.IndexOutOfBounds,
                ptrs: out,
            };
        }

        /// Perform a binary search over the sorted values using a key-extraction function `extract`
        /// and comparison function `cmp_fn`.
        ///
        /// If found, returns `{ found: true, key: K.new(idx) }`.
        /// If not found, returns `{ found: false, key: K.new(insert_idx) }`.
        pub fn binarySearchValuesByKey(
            comptime B: type,
            target: B,
            extract: *const fn (*const V) B,
            cmp_fn: *const fn (B, B) std.math.Order,
        ): BinarySearchResult(K) {
            const Res = BinarySearchResult(K);
            let lo: usize = 0;
            let hi: usize = _.elems.items.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const k_val = extract(&_.elems.items[mid]);
                const ord = cmp_fn(k_val, target);
                if (ord == std.math.Order.lt) {
                    lo = mid + 1;
                } else if (ord == std.math.Order.gt) {
                    hi = mid;
                } else {
                    return Res {
                        found: true,
                        key: K.new(mid),
                    };
                }
            }
            return Res {
                found: false,
                key: K.new(lo),
            };
        }

        /// Compare two `PrimaryMap`s element-by-element using `eq_fn`.
        pub fn eqlBy(other: *const Self, eq_fn: *const fn (V, V) bool): bool {
            if (_.elems.items.len != other.elems.items.len) {
                return false;
            }
            let i: usize = 0;
            while (i < _.elems.items.len) {
                if (!eq_fn(_.elems.items[i], other.elems.items[i])) {
                    return false;
                }
                i += 1;
            }
            return true;
        }
    };
}

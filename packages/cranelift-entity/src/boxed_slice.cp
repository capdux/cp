// Boxed slices for `PrimaryMap`.
// Ported 1:1 from `cranelift-entity@0.138.1/src/boxed_slice.rs`.

const std = @import("std");
import { Keys } from "./keys.cp";
import { Iter, IterMut } from "./iter.cp";

/// A slice mapping `K -> V` indexed by dense entity references.
///
/// The `BoxedSlice` data structure uses the dense index space to implement a fixed-size
/// heap-allocated map backed by an owned slice `[]V`.
///
/// Mirrors Rust `cranelift_entity::BoxedSlice<K, V>`.
pub fn BoxedSlice(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();

        elems: []V,
        allocator: std.mem.Allocator,

        /// Create a new `BoxedSlice` taking ownership of an allocated slice `raw`.
        ///
        /// A safer way to create slices is to use `PrimaryMap.intoBoxedSlice()`.
        pub static fn fromRaw(raw: []V, allocator: std.mem.Allocator): Self {
            return Self {
                elems: raw,
                allocator: allocator,
            };
        }

        /// Create a new `BoxedSlice` by cloning `src` using `allocator`.
        pub static fn fromSlice(src: []const V, allocator: std.mem.Allocator): !Self {
            const copy = try unsafe { allocator.dupe(V, src) };
            return Self {
                elems: copy,
                allocator: allocator,
            };
        }

        /// Free the underlying boxed slice.
        pub fn deinit(*_) {
            if (_.elems.len > 0) {
                unsafe { _.allocator.free(_.elems); }
                _.elems = [];
            }
        }

        /// Clone this `BoxedSlice` into a new allocation using the same allocator.
        pub fn clone(): !Self {
            return Self.fromSlice(_.elems, _.allocator);
        }

        /// Check if `k` is a valid key in the slice.
        pub fn isValid(k: K): bool {
            return k.index() < _.elems.len;
        }

        /// Get a shared pointer to the element at `k` if it exists.
        pub fn get(k: K): (*const V)? {
            const idx = k.index();
            if (idx < _.elems.len) {
                return &_.elems[idx];
            }
            return null;
        }

        /// Get a copy of the element value at `k` if it exists.
        pub fn getVal(k: K): V? {
            const idx = k.index();
            if (idx < _.elems.len) {
                return _.elems[idx];
            }
            return null;
        }

        /// Get a mutable pointer to the element at `k` if it exists.
        pub fn getMut(*_, k: K): (*V)? {
            const idx = k.index();
            if (idx < _.elems.len) {
                return &_.elems[idx];
            }
            return null;
        }

        /// Unchecked/asserting immutable index lookup (mirrors `Index<K>`).
        pub fn at(k: K): V {
            return _.elems[k.index()];
        }

        /// Unchecked/asserting immutable pointer lookup (mirrors `Index<K>`).
        pub fn atRef(k: K): *const V {
            return &_.elems[k.index()];
        }

        /// Unchecked/asserting mutable pointer lookup (mirrors `IndexMut<K>`).
        pub fn atMut(*_, k: K): *V {
            return &_.elems[k.index()];
        }

        /// Set the element at `k` to `val` (key must be valid).
        pub fn set(*_, k: K, val: V) {
            _.elems[k.index()] = val;
        }

        /// Is this boxed slice completely empty?
        pub fn isEmpty(): bool {
            return _.elems.len == 0;
        }

        /// Get the total number of entity references in this slice.
        pub fn len(): usize {
            return _.elems.len;
        }

        /// Iterate over all the keys in this boxed slice.
        pub fn keys(): Keys(K) {
            return Keys(K).withLen(_.elems.len);
        }

        /// Return the underlying values as a read-only slice.
        pub fn values(): []const V {
            return _.elems;
        }

        /// Return the underlying values as a mutable slice.
        pub fn valuesMut(*_): []V {
            return _.elems;
        }

        /// Iterate over all `(K, *const V)` pairs in this boxed slice.
        pub fn iter(): Iter(K, V) {
            return Iter(K, V).new(_.elems);
        }

        /// Iterate over all `(K, *V)` pairs in this boxed slice.
        pub fn iterMut(*_): IterMut(K, V) {
            return IterMut(K, V).new(_.elems);
        }

        /// Returns a shared pointer to the last element in the slice, or `null` if empty.
        pub fn last(): (*const V)? {
            if (_.elems.len == 0) {
                return null;
            }
            return &_.elems[_.elems.len - 1];
        }

        /// Returns a mutable pointer to the last element in the slice, or `null` if empty.
        pub fn lastMut(*_): (*V)? {
            if (_.elems.len == 0) {
                return null;
            }
            return &_.elems[_.elems.len - 1];
        }
    };
}

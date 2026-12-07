// Double-ended iterators over entity references and associated values.
// Ported 1:1 from `cranelift-entity@0.138.1/src/iter.rs`.

const std = @import("std");
import { SizeHint } from "./entity_ref.cp";

/// An owned `(key, value)` pair yielded by `IntoIter`.
pub fn KeyValue(comptime K: type, comptime V: type): type {
    return struct {
        pub key: K,
        pub value: V,
    };
}

/// A shared-reference `(key, *const V)` pair yielded by `Iter`.
pub fn KeyValueRef(comptime K: type, comptime V: type): type {
    return struct {
        pub key: K,
        pub value: *const V,
    };
}

/// A mutable-reference `(key, *V)` pair yielded by `IterMut`.
pub fn KeyValueMut(comptime K: type, comptime V: type): type {
    return struct {
        pub key: K,
        pub value: *V,
    };
}

/// Double-ended, exact-size iterator over `(K, *const V)` pairs in a map or boxed slice.
/// Mirrors Rust `cranelift_entity::Iter<'a, K, V>`.
pub fn Iter(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Item = KeyValueRef(K, V);

        slice: []const V,
        pos: usize,
        rev_pos: usize,

        /// Create an `Iter` iterator visiting all keys and shared value references of `slice`.
        pub static fn new(slice: []const V): Self {
            return Self {
                slice: slice,
                pos: 0,
                rev_pos: slice.len,
            };
        }

        /// Advance from the front and return `(K, *const V)`, or `null` if exhausted.
        pub fn next(*_): Item? {
            if (_.pos < _.rev_pos) {
                const i = _.pos;
                _.pos += 1;
                return Item {
                    key: K.new(i),
                    value: &_.slice[i],
                };
            }
            return null;
        }

        /// Advance from the back and return `(K, *const V)`, or `null` if exhausted.
        pub fn nextBack(*_): Item? {
            if (_.rev_pos > _.pos) {
                _.rev_pos -= 1;
                const i = _.rev_pos;
                return Item {
                    key: K.new(i),
                    value: &_.slice[i],
                };
            }
            return null;
        }

        /// Return the exact number of remaining elements.
        pub fn len(): usize {
            return _.rev_pos - _.pos;
        }

        /// Return `true` if no elements remain.
        pub fn isEmpty(): bool {
            return _.pos >= _.rev_pos;
        }

        /// Return the exact size hint.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.rev_pos - _.pos);
        }
    };
}

/// Double-ended, exact-size iterator over `(K, *V)` pairs in a map or boxed slice.
/// Mirrors Rust `cranelift_entity::IterMut<'a, K, V>`.
pub fn IterMut(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Item = KeyValueMut(K, V);

        slice: []V,
        pos: usize,
        rev_pos: usize,

        /// Create an `IterMut` iterator visiting all keys and mutable value references of `slice`.
        pub static fn new(slice: []V): Self {
            return Self {
                slice: slice,
                pos: 0,
                rev_pos: slice.len,
            };
        }

        /// Advance from the front and return `(K, *V)`, or `null` if exhausted.
        pub fn next(*_): Item? {
            if (_.pos < _.rev_pos) {
                const i = _.pos;
                _.pos += 1;
                return Item {
                    key: K.new(i),
                    value: &_.slice[i],
                };
            }
            return null;
        }

        /// Advance from the back and return `(K, *V)`, or `null` if exhausted.
        pub fn nextBack(*_): Item? {
            if (_.rev_pos > _.pos) {
                _.rev_pos -= 1;
                const i = _.rev_pos;
                return Item {
                    key: K.new(i),
                    value: &_.slice[i],
                };
            }
            return null;
        }

        /// Return the exact number of remaining elements.
        pub fn len(): usize {
            return _.rev_pos - _.pos;
        }

        /// Return `true` if no elements remain.
        pub fn isEmpty(): bool {
            return _.pos >= _.rev_pos;
        }

        /// Return the exact size hint.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.rev_pos - _.pos);
        }
    };
}

/// Owning double-ended, exact-size iterator over `(K, V)` pairs consumed from a `PrimaryMap`.
/// Mirrors Rust `cranelift_entity::IntoIter<K, V>`.
pub fn IntoIter(comptime K: type, comptime V: type): type {
    return struct {
        const Self = @This();
        pub const Item = KeyValue(K, V);

        items: std.ArrayListUnmanaged(V),
        allocator: std.mem.Allocator,
        pos: usize,
        rev_pos: usize,

        /// Create an `IntoIter` taking ownership of `items` and `allocator`.
        pub static fn new(items: std.ArrayListUnmanaged(V), allocator: std.mem.Allocator): Self {
            const count = items.items.len;
            return Self {
                items: items,
                allocator: allocator,
                pos: 0,
                rev_pos: count,
            };
        }

        /// Release the underlying owned storage.
        pub fn deinit(*_) {
            _.items.deinit(_.allocator);
        }

        /// Advance from the front and return `(K, V)`, or `null` if exhausted.
        pub fn next(*_): Item? {
            if (_.pos < _.rev_pos) {
                const i = _.pos;
                _.pos += 1;
                return Item {
                    key: K.new(i),
                    value: _.items.items[i],
                };
            }
            return null;
        }

        /// Advance from the back and return `(K, V)`, or `null` if exhausted.
        pub fn nextBack(*_): Item? {
            if (_.rev_pos > _.pos) {
                _.rev_pos -= 1;
                const i = _.rev_pos;
                return Item {
                    key: K.new(i),
                    value: _.items.items[i],
                };
            }
            return null;
        }

        /// Return the exact number of remaining elements.
        pub fn len(): usize {
            return _.rev_pos - _.pos;
        }

        /// Return `true` if no elements remain.
        pub fn isEmpty(): bool {
            return _.pos >= _.rev_pos;
        }

        /// Return the exact size hint.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.rev_pos - _.pos);
        }
    };
}

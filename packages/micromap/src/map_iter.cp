// Iterators for `Map(K, V, N)`: `MapIter`, `MapIterMut`, `MapIntoIter`,
// `MapKeysIter`, `MapIntoKeysIter`, `MapValuesIter`, `MapValuesMutIter`,
// `MapIntoValuesIter`, and `MapDrainIter`.
// Ported 1:1 from Rust `micromap` 0.3.0 (`src/map/iterators.rs`, `keys.rs`, `values.rs`, `drain.rs`).

const std = @import("std");
import { KeyValue, KeyValueMut, KeyValueRef } from "./common.cp";

/// Size hint bounds returned by iterator `sizeHint()`, mirroring `core::iter::Iterator::size_hint`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,
}

/// Immutable double-ended iterator over key-value references of a `Map(K, V, N)`.
pub fn MapIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    const Ref = KeyValueRef(K, V);
    return struct {
        const Self = @This();

        pairs: *const [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *const [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        /// Returns exact `(lower, upper)` remaining element bounds (`ExactSizeIterator`).
        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        /// Returns the number of remaining elements in this iterator.
        pub fn len(): usize {
            return _.back - _.front;
        }

        /// Returns `true` if no elements remain.
        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        /// Advances from the front and returns the next `(&K, &V)` pair, or `null`.
        pub fn next(*_): Ref? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return Ref{
                key: &_.pairs[idx].key,
                value: &_.pairs[idx].value,
            };
        }

        /// Advances from the back and returns the previous `(&K, &V)` pair, or `null`.
        pub fn nextBack(*_): Ref? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return Ref{
                key: &_.pairs[_.back].key,
                value: &_.pairs[_.back].value,
            };
        }

        /// Peeks at the next front element without advancing.
        pub fn peek(): Ref? {
            if (_.front >= _.back) return null;
            return Ref{
                key: &_.pairs[_.front].key,
                value: &_.pairs[_.front].value,
            };
        }

        /// Advances by `n` steps and returns the `n`-th element (0-indexed), or `null`.
        pub fn nth(*_, n: usize): Ref? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return Ref{
                key: &_.pairs[idx].key,
                value: &_.pairs[idx].value,
            };
        }

        /// Consumes the iterator and returns its last element, or `null`.
        pub fn last(*_): Ref? {
            return _.nextBack();
        }

        /// Consumes the iterator and returns the total number of remaining elements.
        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }

        /// Invokes `visitor(key, value)` on every remaining element in order.
        pub fn forEach(*_, visitor: fn(*const K, *const V) void) {
            while (item := _.next()) {
                visitor(item.key, item.value);
            }
        }

        /// Returns `true` if `predicate(key, value)` returns `true` for any remaining element.
        pub fn any(*_, predicate: fn(*const K, *const V) bool): bool {
            while (item := _.next()) {
                if (predicate(item.key, item.value)) return true;
            }
            return false;
        }

        /// Returns `true` if `predicate(key, value)` returns `true` for all remaining elements.
        pub fn all(*_, predicate: fn(*const K, *const V) bool): bool {
            while (item := _.next()) {
                if (!predicate(item.key, item.value)) return false;
            }
            return true;
        }

        /// Returns the first remaining element satisfying `predicate`, or `null`.
        pub fn find(*_, predicate: fn(*const K, *const V) bool): Ref? {
            while (item := _.next()) {
                if (predicate(item.key, item.value)) return item;
            }
            return null;
        }

        /// Returns the last remaining element satisfying `predicate`, or `null`.
        pub fn rfind(*_, predicate: fn(*const K, *const V) bool): Ref? {
            while (item := _.nextBack()) {
                if (predicate(item.key, item.value)) return item;
            }
            return null;
        }

        /// Advances from the back by `n` steps and returns the `n`-th element from the end.
        pub fn nthBack(*_, n: usize): Ref? {
            if (_.front + n >= _.back) {
                _.back = _.front;
                return null;
            }
            _.back -= (n + 1);
            return Ref{
                key: &_.pairs[_.back].key,
                value: &_.pairs[_.back].value,
            };
        }

        /// Folds all remaining elements from front to back into an accumulator of type `Acc`.
        pub fn fold(*_, comptime Acc: type, initial: Acc, f: fn(Acc, *const K, *const V) Acc): Acc {
            let acc = initial;
            while (item := _.next()) {
                acc = f(acc, item.key, item.value);
            }
            return acc;
        }

        /// Folds all remaining elements from back to front into an accumulator of type `Acc`.
        pub fn rfold(*_, comptime Acc: type, initial: Acc, f: fn(Acc, *const K, *const V) Acc): Acc {
            let acc = initial;
            while (item := _.nextBack()) {
                acc = f(acc, item.key, item.value);
            }
            return acc;
        }

        /// Copies remaining pairs into `dest` and returns the number of pairs written.
        pub fn collectIntoSlice(*_, dest: []Pair): usize {
            let written: usize = 0;
            while (written < dest.len) {
                if (item := _.next()) {
                    dest[written] = Pair{ key: item.key.*, value: item.value.* };
                    written += 1;
                } else {
                    break;
                }
            }
            return written;
        }
    };
}

/// Mutable double-ended iterator yielding `(&K, &mut V)` over a `Map(K, V, N)`.
pub fn MapIterMut(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    const MutRef = KeyValueMut(K, V);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *[N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): MutRef? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return MutRef{
                key: &_.pairs[idx].key,
                value: &_.pairs[idx].value,
            };
        }

        pub fn nextBack(*_): MutRef? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return MutRef{
                key: &_.pairs[_.back].key,
                value: &_.pairs[_.back].value,
            };
        }

        pub fn nth(*_, n: usize): MutRef? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return MutRef{
                key: &_.pairs[idx].key,
                value: &_.pairs[idx].value,
            };
        }

        pub fn forEach(*_, visitor: fn(*const K, *V) void) {
            while (item := _.next()) {
                visitor(item.key, item.value);
            }
        }
    };
}

/// Owning double-ended iterator yielding `(K, V)` by value.
pub fn MapIntoIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): Pair? {
            if (_.front >= _.back) {
                return null;
            }
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx];
        }

        pub fn nextBack(*_): Pair? {
            if (_.front >= _.back) {
                return null;
            }
            _.back -= 1;
            return _.pairs[_.back];
        }

        pub fn nth(*_, n: usize): Pair? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return _.pairs[idx];
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Immutable double-ended iterator over the keys of a `Map(K, V, N)`.
/// Mirrors Rust `micromap::Keys`.
pub fn MapKeysIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: *const [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *const [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): (*const K)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return &_.pairs[idx].key;
        }

        pub fn nextBack(*_): (*const K)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return &_.pairs[_.back].key;
        }

        pub fn nextVal(*_): K? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn nth(*_, n: usize): (*const K)? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return &_.pairs[idx].key;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Owning double-ended iterator over keys of a `Map(K, V, N)`.
/// Mirrors Rust `micromap::IntoKeys`.
pub fn MapIntoKeysIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): K? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx].key;
        }

        pub fn nextBack(*_): K? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return _.pairs[_.back].key;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Immutable double-ended iterator over the values of a `Map(K, V, N)`.
/// Mirrors Rust `micromap::Values`.
pub fn MapValuesIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: *const [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *const [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): (*const V)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return &_.pairs[idx].value;
        }

        pub fn nextBack(*_): (*const V)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return &_.pairs[_.back].value;
        }

        pub fn nextVal(*_): V? {
            if (ptr := _.next()) return ptr.*;
            return null;
        }

        pub fn nth(*_, n: usize): (*const V)? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return &_.pairs[idx].value;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Mutable double-ended iterator over the values of a `Map(K, V, N)`.
/// Mirrors Rust `micromap::ValuesMut`.
pub fn MapValuesMutIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *[N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): (*V)? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return &_.pairs[idx].value;
        }

        pub fn nextBack(*_): (*V)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return &_.pairs[_.back].value;
        }

        pub fn nth(*_, n: usize): (*V)? {
            if (_.front + n >= _.back) {
                _.front = _.back;
                return null;
            }
            const idx = _.front + n;
            _.front = idx + 1;
            return &_.pairs[idx].value;
        }
    };
}

/// Owning double-ended iterator over the values of a `Map(K, V, N)`.
/// Mirrors Rust `micromap::IntoValues`.
pub fn MapIntoValuesIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: [N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: [N]Pair, total: usize): Self {
            return Self{
                pairs: pairs,
                front: 0,
                back: total,
            };
        }

        pub fn sizeHint(): SizeHint {
            const rem = _.back - _.front;
            return SizeHint{ lower: rem, upper: rem };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): V? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx].value;
        }

        pub fn nextBack(*_): V? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return _.pairs[_.back].value;
        }

        pub fn count(*_): usize {
            const rem = _.len();
            _.front = _.back;
            return rem;
        }
    };
}

/// Draining iterator over a `Map(K, V, N)` that removes and yields all `(K, V)` pairs.
/// Resets the parent map's length to 0 immediately upon creation and yields pairs in order.
/// Mirrors Rust `micromap::Drain`.
pub fn MapDrainIter(comptime K: type, comptime V: type, comptime N: usize): type {
    const Pair = KeyValue(K, V);
    return struct {
        const Self = @This();

        pairs: *[N]Pair,
        front: usize,
        back: usize,

        pub static fn init(pairs: *[N]Pair, count_ptr: *usize): Self {
            const orig_len = count_ptr.*;
            count_ptr.* = 0;
            return Self{
                pairs: pairs,
                front: 0,
                back: orig_len,
            };
        }

        pub fn len(): usize {
            return _.back - _.front;
        }

        pub fn isEmpty(): bool {
            return _.front >= _.back;
        }

        pub fn next(*_): Pair? {
            if (_.front >= _.back) return null;
            const idx = _.front;
            _.front += 1;
            return _.pairs[idx];
        }

        pub fn nextBack(*_): Pair? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            return _.pairs[_.back];
        }

        /// Discards any remaining un-iterated elements.
        pub fn finish(*_) {
            _.front = _.back;
        }
    };
}

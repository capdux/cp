// packages/im/src/hash/ops.cp
// Extended `ImHashMap<K, V>` and `ImHashSet<A>` consuming/draining iterators and
// functional combinators (`mapValues`, `filter`, `filterMap`, `fold`, `partition`,
// `extractIf`, `isSuperset`, `takeValue`, `replaceValue`, `toVector`).
// Ported from `im/src/hash/map.rs` and `im/src/hash/set.rs`.
const std = @import("std");
import { SizeHint } from "sized-chunks";
import { ImError } from "../config.cp";
import { KeyValue } from "../util.cp";
import { Vector } from "../vector/mod.cp";
import { ImHashMap } from "./map.cp";
import { ImHashSet } from "./set.cp";

/// Partition result for `ImHashMap<K, V>`.
pub struct HashMapPartition<K, V> {
    pub matched: ImHashMap<K, V>,
    pub unmatched: ImHashMap<K, V>,
}

/// Partition result for `ImHashSet<A>`.
pub struct HashSetPartition<A> {
    pub matched: ImHashSet<A>,
    pub unmatched: ImHashSet<A>,
}

/// Owning consuming iterator over an `ImHashMap<K, V>` (`IntoIterator`).
pub struct HashMapConsumingIter<K, V> {
    pub map: ImHashMap<K, V>,

    pub static fn new(map: ImHashMap<K, V>): HashMapConsumingIter<K, V> {
        return HashMapConsumingIter<K, V> { map: map };
    }

    /// Pop and return the next `(key, value)` entry from the map.
    pub fn next(*_): !KeyValue<K, V>? {
        return _.map.pop();
    }

    pub fn len(): usize {
        return _.map.len();
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.map.len());
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }
}

/// Owning consuming iterator over an `ImHashSet<A>` (`IntoIterator`).
pub struct HashSetConsumingIter<A> {
    pub set: ImHashSet<A>,

    pub static fn new(set: ImHashSet<A>): HashSetConsumingIter<A> {
        return HashSetConsumingIter<A> { set: set };
    }

    /// Pop and return the next element from the set.
    pub fn next(*_): !A? {
        return _.set.pop();
    }

    pub fn len(): usize {
        return _.set.len();
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.set.len());
    }

    pub fn deinit(*_) {
        _.set.deinit();
    }
}

/// Extended functional and bulk operations for `ImHashMap<K, V>`.
pub struct HashMapOps<K, V> {
    /// Return a new map containing only entries satisfying `pred(key, value)`.
    pub static fn filter(map: *const ImHashMap<K, V>, pred: fn(K, V): bool): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Return a new map containing only entries whose keys satisfy `pred(key)`.
    pub static fn filterKeys(map: *const ImHashMap<K, V>, pred: fn(K): bool): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Return a new map containing only entries whose values satisfy `pred(value)`.
    pub static fn filterValues(map: *const ImHashMap<K, V>, pred: fn(V): bool): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.value)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Partition `map` into `(matched, unmatched)` according to `pred(key, value)`.
    pub static fn partition(map: *const ImHashMap<K, V>, pred: fn(K, V): bool): !HashMapPartition<K, V> {
        let matched = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer matched.deinit();
        let unmatched = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer unmatched.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try matched.insert(kv.key, kv.value);
            } else {
                * = try unmatched.insert(kv.key, kv.value);
            }
        }
        return HashMapPartition<K, V> {
            matched: matched,
            unmatched: unmatched,
        };
    }

    /// Remove and return all entries from `map` satisfying `pred(key, value)` as a new map.
    pub static fn extractIf(map: *ImHashMap<K, V>, pred: fn(K, V): bool): !ImHashMap<K, V> {
        let extracted = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer extracted.deinit();
        let kept = ImHashMap<K, V>.withAllocator(map.allocator);
        errdefer kept.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try extracted.insert(kv.key, kv.value);
            } else {
                * = try kept.insert(kv.key, kv.value);
            }
        }
        map.deinit();
        map.* = kept;
        return extracted;
    }

    /// Return the value for `key`, or `fallback` if `key` is absent.
    pub static fn getOrDefault(map: *const ImHashMap<K, V>, key: K, fallback: V): V {
        if (ptr := map.get(key)) {
            return ptr.*;
        }
        return fallback;
    }

    /// Insert `initial` if `key` is absent, or replace with `update_fn(existing)` if present.
    pub static fn updateOrInsert(map: *ImHashMap<K, V>, key: K, initial: V, update_fn: fn(V): V): !V {
        if (ptr := map.get(key)) {
            const next_val = update_fn(ptr.*);
            * = try map.insert(key, next_val);
            return next_val;
        }
        * = try map.insert(key, initial);
        return initial;
    }

    /// Build a map from a slice of keys by evaluating `value_fn(key)` for each key.
    pub static fn fromKeys(allocator: std.mem.Allocator, keys: []const K, value_fn: fn(K): V): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < keys.len) {
            * = try out.insert(keys[i], value_fn(keys[i]));
            i += 1;
        }
        return out;
    }

    /// Insert all pairs from `pairs` into `map`.
    pub static fn extendFromSlice(map: *ImHashMap<K, V>, pairs: []const KeyValue<K, V>): !void {
        let i: usize = 0;
        while (i < pairs.len) {
            * = try map.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
    }

    /// Return true if any entry satisfies `pred(key, value)`.
    pub static fn any(map: *const ImHashMap<K, V>, pred: fn(K, V): bool): bool {
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) return true;
        }
        return false;
    }

    /// Return true if all entries satisfy `pred(key, value)`.
    pub static fn all(map: *const ImHashMap<K, V>, pred: fn(K, V): bool): bool {
        let it = map.iter();
        while (kv := it.next()) {
            if (!pred(kv.key, kv.value)) return false;
        }
        return true;
    }

    /// Count entries satisfying `pred(key, value)`.
    pub static fn countWhere(map: *const ImHashMap<K, V>, pred: fn(K, V): bool): usize {
        let count: usize = 0;
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) count += 1;
        }
        return count;
    }

    /// Collect all keys into a persistent `Vector<K>`.
    pub static fn keysToVector(map: *const ImHashMap<K, V>): !Vector<K> {
        let out = Vector<K>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.keys();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }

    /// Collect all values into a persistent `Vector<V>`.
    pub static fn valuesToVector(map: *const ImHashMap<K, V>): !Vector<V> {
        let out = Vector<V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.values();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }

    /// Collect all `(key, value)` entries into a persistent `Vector<KeyValue<K, V> >`.
    pub static fn entriesToVector(map: *const ImHashMap<K, V>): !Vector<KeyValue<K, V> > {
        let out = Vector<KeyValue<K, V> >.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            try out.pushBack(kv.*);
        }
        return out;
    }
}

/// Cross-value-type transformations (`mapValues`, `filterMap`, `fold`) for `ImHashMap<K, V>`.
pub struct HashMapMapOps<K, V, W> {
    /// Transform every value in `map` via `f(key, value) -> W`.
    pub static fn mapValues(map: *const ImHashMap<K, V>, f: fn(K, V): W): !ImHashMap<K, W> {
        let out = ImHashMap<K, W>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            * = try out.insert(kv.key, f(kv.key, kv.value));
        }
        return out;
    }

    /// Filter and transform entries via `f(key, value) -> W?`.
    pub static fn filterMap(map: *const ImHashMap<K, V>, f: fn(K, V): W?): !ImHashMap<K, W> {
        let out = ImHashMap<K, W>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (mapped := f(kv.key, kv.value)) {
                * = try out.insert(kv.key, mapped);
            }
        }
        return out;
    }

    /// Fold all entries of `map` into an accumulator `W`.
    pub static fn fold(map: *const ImHashMap<K, V>, init: W, f: fn(W, K, V): W): W {
        let acc = init;
        let it = map.iter();
        while (kv := it.next()) {
            acc = f(acc, kv.key, kv.value);
        }
        return acc;
    }
}

/// Extended functional and bulk operations for `ImHashSet<A>`.
pub struct HashSetOps<A> {
    /// Return a new set containing only elements satisfying `pred`.
    pub static fn filter(set: *const ImHashSet<A>, pred: fn(A): bool): !ImHashSet<A> {
        let out = ImHashSet<A>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try out.insert(ptr.*);
            }
        }
        return out;
    }

    /// Partition `set` into `(matched, unmatched)` according to `pred`.
    pub static fn partition(set: *const ImHashSet<A>, pred: fn(A): bool): !HashSetPartition<A> {
        let matched = ImHashSet<A>.withAllocator(set.map.allocator);
        errdefer matched.deinit();
        let unmatched = ImHashSet<A>.withAllocator(set.map.allocator);
        errdefer unmatched.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try matched.insert(ptr.*);
            } else {
                * = try unmatched.insert(ptr.*);
            }
        }
        return HashSetPartition<A> {
            matched: matched,
            unmatched: unmatched,
        };
    }

    /// Return true if `a` is a superset of `b` (`b ⊆ a`).
    pub static fn isSuperset(a: *const ImHashSet<A>, b: *const ImHashSet<A>): bool {
        return b.isSubset(a);
    }

    /// Return true if `a` is a strict superset of `b` (`b ⊂ a`).
    pub static fn isProperSuperset(a: *const ImHashSet<A>, b: *const ImHashSet<A>): bool {
        return b.isProperSubset(a);
    }

    /// Remove and return all elements matching `pred` into a new `ImHashSet<A>`.
    pub static fn extractIf(set: *ImHashSet<A>, pred: fn(A): bool): !ImHashSet<A> {
        let extracted = ImHashSet<A>.withAllocator(set.map.allocator);
        errdefer extracted.deinit();
        let kept = ImHashSet<A>.withAllocator(set.map.allocator);
        errdefer kept.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try extracted.insert(ptr.*);
            } else {
                * = try kept.insert(ptr.*);
            }
        }
        set.deinit();
        set.* = kept;
        return extracted;
    }

    /// Insert all elements from `items` into `set`.
    pub static fn extendFromSlice(set: *ImHashSet<A>, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            * = try set.insert(items[i]);
            i += 1;
        }
    }

    /// Return true if any element satisfies `pred`.
    pub static fn any(set: *const ImHashSet<A>, pred: fn(A): bool): bool {
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) return true;
        }
        return false;
    }

    /// Return true if all elements satisfy `pred`.
    pub static fn all(set: *const ImHashSet<A>, pred: fn(A): bool): bool {
        let it = set.iter();
        while (ptr := it.next()) {
            if (!pred(ptr.*)) return false;
        }
        return true;
    }

    /// Count elements satisfying `pred`.
    pub static fn countWhere(set: *const ImHashSet<A>, pred: fn(A): bool): usize {
        let count: usize = 0;
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) count += 1;
        }
        return count;
    }

    /// Collect all elements of `set` into a persistent `Vector<A>`.
    pub static fn toVector(set: *const ImHashSet<A>): !Vector<A> {
        let out = Vector<A>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }
}

/// Cross-type transformations (`map`, `filterMap`, `fold`) for `ImHashSet<A>`.
pub struct HashSetMapOps<A, B> {
    pub static fn map(set: *const ImHashSet<A>, f: fn(A): B): !ImHashSet<B> {
        let out = ImHashSet<B>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            * = try out.insert(f(ptr.*));
        }
        return out;
    }

    pub static fn filterMap(set: *const ImHashSet<A>, f: fn(A): B?): !ImHashSet<B> {
        let out = ImHashSet<B>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (mapped := f(ptr.*)) {
                * = try out.insert(mapped);
            }
        }
        return out;
    }

    pub static fn fold(set: *const ImHashSet<A>, init: B, f: fn(B, A): B): B {
        let acc = init;
        let it = set.iter();
        while (ptr := it.next()) {
            acc = f(acc, ptr.*);
        }
        return acc;
    }
}

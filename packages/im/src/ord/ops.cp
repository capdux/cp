// packages/im/src/ord/ops.cp
// Extended `OrdMap<K, V>` and `OrdSet<A>` consuming iterators, ranged key/value iterators,
// order-statistic queries (`nthEntry`, `rankOf`, `rangeCount`, `floor`, `ceil`), and
// functional combinators (`mapValues`, `filter`, `filterMap`, `fold`, `foldRight`, `partition`).
// Ported from `im/src/ord/map.rs` and `im/src/ord/set.rs`.
const std = @import("std");
import { Ordering, SizeHint } from "sized-chunks";
import { ImError } from "../config.cp";
import { KeyOps, KeyValue, KeyRange } from "../util.cp";
import { BTreeRangedIter } from "../nodes/btree.cp";
import { Vector } from "../vector/mod.cp";
import { OrdMap } from "./map.cp";
import { OrdSet } from "./set.cp";

/// Partition result for `OrdMap<K, V>`.
pub struct OrdMapPartition<K, V> {
    pub matched: OrdMap<K, V>,
    pub unmatched: OrdMap<K, V>,
}

/// Partition result for `OrdSet<A>`.
pub struct OrdSetPartition<A> {
    pub matched: OrdSet<A>,
    pub unmatched: OrdSet<A>,
}

/// Double-ended consuming iterator over an `OrdMap<K, V>` (`IntoIterator`),
/// removing from the minimum end on `next()` and maximum end on `nextBack()`.
pub struct OrdMapConsumingIter<K, V> {
    pub map: OrdMap<K, V>,

    pub static fn new(map: OrdMap<K, V>): OrdMapConsumingIter<K, V> {
        return OrdMapConsumingIter<K, V> { map: map };
    }

    /// Pop and return the smallest `(key, value)` entry.
    pub fn next(*_): !KeyValue<K, V>? {
        return _.map.removeMinWithKey();
    }

    /// Pop and return the largest `(key, value)` entry.
    pub fn nextBack(*_): !KeyValue<K, V>? {
        return _.map.removeMaxWithKey();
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

/// Double-ended consuming iterator over an `OrdSet<A>` (`IntoIterator`).
pub struct OrdSetConsumingIter<A> {
    pub set: OrdSet<A>,

    pub static fn new(set: OrdSet<A>): OrdSetConsumingIter<A> {
        return OrdSetConsumingIter<A> { set: set };
    }

    /// Pop and return the smallest element.
    pub fn next(*_): !A? {
        return _.set.removeMin();
    }

    /// Pop and return the largest element.
    pub fn nextBack(*_): !A? {
        return _.set.removeMax();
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

/// Double-ended range-bounded iterator over keys of an `OrdMap<K, V>`.
pub struct OrdMapRangedKeys<K, V> {
    pub inner: BTreeRangedIter<K, V>,

    pub fn next(*_): (*const K)? {
        if (kv := _.inner.next()) {
            return &kv.key;
        }
        return null;
    }

    pub fn nextBack(*_): (*const K)? {
        if (kv := _.inner.nextBack()) {
            return &kv.key;
        }
        return null;
    }
}

/// Double-ended range-bounded iterator over values of an `OrdMap<K, V>`.
pub struct OrdMapRangedValues<K, V> {
    pub inner: BTreeRangedIter<K, V>,

    pub fn next(*_): (*const V)? {
        if (kv := _.inner.next()) {
            return &kv.value;
        }
        return null;
    }

    pub fn nextBack(*_): (*const V)? {
        if (kv := _.inner.nextBack()) {
            return &kv.value;
        }
        return null;
    }
}

/// Extended functional, bulk, and order-statistic operations for `OrdMap<K, V>`.
pub struct OrdMapOps<K, V> {
    /// Return a new ordered map containing only entries satisfying `pred(key, value)`.
    pub static fn filter(map: *const OrdMap<K, V>, pred: fn(K, V): bool): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Return a new ordered map containing only entries whose keys satisfy `pred(key)`.
    pub static fn filterKeys(map: *const OrdMap<K, V>, pred: fn(K): bool): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Return a new ordered map containing only entries whose values satisfy `pred(value)`.
    pub static fn filterValues(map: *const OrdMap<K, V>, pred: fn(V): bool): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(map.allocator);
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
    pub static fn partition(map: *const OrdMap<K, V>, pred: fn(K, V): bool): !OrdMapPartition<K, V> {
        let matched = OrdMap<K, V>.withAllocator(map.allocator);
        errdefer matched.deinit();
        let unmatched = OrdMap<K, V>.withAllocator(map.allocator);
        errdefer unmatched.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try matched.insert(kv.key, kv.value);
            } else {
                * = try unmatched.insert(kv.key, kv.value);
            }
        }
        return OrdMapPartition<K, V> {
            matched: matched,
            unmatched: unmatched,
        };
    }

    /// Remove and return all entries matching `pred(key, value)` as a new `OrdMap<K, V>`.
    pub static fn extractIf(map: *OrdMap<K, V>, pred: fn(K, V): bool): !OrdMap<K, V> {
        let extracted = OrdMap<K, V>.withAllocator(map.allocator);
        errdefer extracted.deinit();
        let kept = OrdMap<K, V>.withAllocator(map.allocator);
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

    /// Return the value for `key`, or `fallback` if absent.
    pub static fn getOrDefault(map: *const OrdMap<K, V>, key: K, fallback: V): V {
        if (ptr := map.get(key)) {
            return ptr.*;
        }
        return fallback;
    }

    /// Insert `initial` if `key` is absent, or replace with `update_fn(existing)` if present.
    pub static fn updateOrInsert(map: *OrdMap<K, V>, key: K, initial: V, update_fn: fn(V): V): !V {
        if (ptr := map.get(key)) {
            const next_val = update_fn(ptr.*);
            * = try map.insert(key, next_val);
            return next_val;
        }
        * = try map.insert(key, initial);
        return initial;
    }

    /// Build an `OrdMap<K, V>` from a slice of keys by evaluating `value_fn(key)`.
    pub static fn fromKeys(allocator: std.mem.Allocator, keys: []const K, value_fn: fn(K): V): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < keys.len) {
            * = try out.insert(keys[i], value_fn(keys[i]));
            i += 1;
        }
        return out;
    }

    /// Count how many entries fall inside `bounds`.
    pub static fn rangeCount(map: *const OrdMap<K, V>, bounds: KeyRange<K>): usize {
        let count: usize = 0;
        let it = map.range(bounds);
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    /// Return the 0-based sorted rank (number of keys strictly less than `key`).
    pub static fn rankOf(map: *const OrdMap<K, V>, key: K): usize {
        let rank: usize = 0;
        let it = map.iter();
        while (kv := it.next()) {
            if (KeyOps<K>.cmp(kv.key, key) == Ordering.Less) {
                rank += 1;
            } else {
                break;
            }
        }
        return rank;
    }

    /// Return the `n`-th smallest `(key, value)` entry, or `null` if `n >= map.len()`.
    pub static fn nthEntry(map: *const OrdMap<K, V>, n: usize): (*const KeyValue<K, V>)? {
        if (n >= map.len()) return null;
        let it = map.iter();
        let i: usize = 0;
        while (kv := it.next()) {
            if (i == n) return kv;
            i += 1;
        }
        return null;
    }

    /// Return true if any entry satisfies `pred(key, value)`.
    pub static fn any(map: *const OrdMap<K, V>, pred: fn(K, V): bool): bool {
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) return true;
        }
        return false;
    }

    /// Return true if all entries satisfy `pred(key, value)`.
    pub static fn all(map: *const OrdMap<K, V>, pred: fn(K, V): bool): bool {
        let it = map.iter();
        while (kv := it.next()) {
            if (!pred(kv.key, kv.value)) return false;
        }
        return true;
    }

    /// Count entries satisfying `pred(key, value)`.
    pub static fn countWhere(map: *const OrdMap<K, V>, pred: fn(K, V): bool): usize {
        let count: usize = 0;
        let it = map.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) count += 1;
        }
        return count;
    }

    /// Collect all keys in ascending order into a persistent `Vector<K>`.
    pub static fn keysToVector(map: *const OrdMap<K, V>): !Vector<K> {
        let out = Vector<K>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.keys();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }

    /// Collect all values in ascending key order into a persistent `Vector<V>`.
    pub static fn valuesToVector(map: *const OrdMap<K, V>): !Vector<V> {
        let out = Vector<V>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.values();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }

    /// Collect all `(key, value)` entries in ascending key order into a persistent `Vector`.
    pub static fn entriesToVector(map: *const OrdMap<K, V>): !Vector<KeyValue<K, V> > {
        let out = Vector<KeyValue<K, V> >.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            try out.pushBack(kv.*);
        }
        return out;
    }
}

/// Cross-value-type transformations (`mapValues`, `filterMap`, `fold`, `foldRight`) for `OrdMap<K, V>`.
pub struct OrdMapMapOps<K, V, W> {
    pub static fn mapValues(map: *const OrdMap<K, V>, f: fn(K, V): W): !OrdMap<K, W> {
        let out = OrdMap<K, W>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            * = try out.insert(kv.key, f(kv.key, kv.value));
        }
        return out;
    }

    pub static fn filterMap(map: *const OrdMap<K, V>, f: fn(K, V): W?): !OrdMap<K, W> {
        let out = OrdMap<K, W>.withAllocator(map.allocator);
        errdefer out.deinit();
        let it = map.iter();
        while (kv := it.next()) {
            if (mapped := f(kv.key, kv.value)) {
                * = try out.insert(kv.key, mapped);
            }
        }
        return out;
    }

    pub static fn fold(map: *const OrdMap<K, V>, init: W, f: fn(W, K, V): W): W {
        let acc = init;
        let it = map.iter();
        while (kv := it.next()) {
            acc = f(acc, kv.key, kv.value);
        }
        return acc;
    }

    pub static fn foldRight(map: *const OrdMap<K, V>, init: W, f: fn(K, V, W): W): W {
        let acc = init;
        let it = map.iter();
        while (kv := it.nextBack()) {
            acc = f(kv.key, kv.value, acc);
        }
        return acc;
    }
}

/// Extended functional, bulk, and order-statistic operations for `OrdSet<A>`.
pub struct OrdSetOps<A> {
    pub static fn filter(set: *const OrdSet<A>, pred: fn(A): bool): !OrdSet<A> {
        let out = OrdSet<A>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try out.insert(ptr.*);
            }
        }
        return out;
    }

    pub static fn partition(set: *const OrdSet<A>, pred: fn(A): bool): !OrdSetPartition<A> {
        let matched = OrdSet<A>.withAllocator(set.map.allocator);
        errdefer matched.deinit();
        let unmatched = OrdSet<A>.withAllocator(set.map.allocator);
        errdefer unmatched.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) {
                * = try matched.insert(ptr.*);
            } else {
                * = try unmatched.insert(ptr.*);
            }
        }
        return OrdSetPartition<A> {
            matched: matched,
            unmatched: unmatched,
        };
    }

    pub static fn isSuperset(a: *const OrdSet<A>, b: *const OrdSet<A>): bool {
        return b.isSubset(a);
    }

    pub static fn isProperSuperset(a: *const OrdSet<A>, b: *const OrdSet<A>): bool {
        return b.isProperSubset(a);
    }

    pub static fn extractIf(set: *OrdSet<A>, pred: fn(A): bool): !OrdSet<A> {
        let extracted = OrdSet<A>.withAllocator(set.map.allocator);
        errdefer extracted.deinit();
        let kept = OrdSet<A>.withAllocator(set.map.allocator);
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

    pub static fn rangeCount(set: *const OrdSet<A>, bounds: KeyRange<A>): usize {
        let count: usize = 0;
        let it = set.range(bounds);
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    pub static fn rankOf(set: *const OrdSet<A>, value: A): usize {
        return OrdMapOps<A, u8>.rankOf(&set.map, value);
    }

    pub static fn nth(set: *const OrdSet<A>, n: usize): (*const A)? {
        if (kv := OrdMapOps<A, u8>.nthEntry(&set.map, n)) {
            return &kv.key;
        }
        return null;
    }

    pub static fn any(set: *const OrdSet<A>, pred: fn(A): bool): bool {
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) return true;
        }
        return false;
    }

    pub static fn all(set: *const OrdSet<A>, pred: fn(A): bool): bool {
        let it = set.iter();
        while (ptr := it.next()) {
            if (!pred(ptr.*)) return false;
        }
        return true;
    }

    pub static fn countWhere(set: *const OrdSet<A>, pred: fn(A): bool): usize {
        let count: usize = 0;
        let it = set.iter();
        while (ptr := it.next()) {
            if (pred(ptr.*)) count += 1;
        }
        return count;
    }

    pub static fn toVector(set: *const OrdSet<A>): !Vector<A> {
        let out = Vector<A>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            try out.pushBack(ptr.*);
        }
        return out;
    }
}

/// Cross-type transformations (`map`, `filterMap`, `fold`, `foldRight`) for `OrdSet<A>`.
pub struct OrdSetMapOps<A, B> {
    pub static fn map(set: *const OrdSet<A>, f: fn(A): B): !OrdSet<B> {
        let out = OrdSet<B>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            * = try out.insert(f(ptr.*));
        }
        return out;
    }

    pub static fn filterMap(set: *const OrdSet<A>, f: fn(A): B?): !OrdSet<B> {
        let out = OrdSet<B>.withAllocator(set.map.allocator);
        errdefer out.deinit();
        let it = set.iter();
        while (ptr := it.next()) {
            if (mapped := f(ptr.*)) {
                * = try out.insert(mapped);
            }
        }
        return out;
    }

    pub static fn fold(set: *const OrdSet<A>, init: B, f: fn(B, A): B): B {
        let acc = init;
        let it = set.iter();
        while (ptr := it.next()) {
            acc = f(acc, ptr.*);
        }
        return acc;
    }

    pub static fn foldRight(set: *const OrdSet<A>, init: B, f: fn(A, B): B): B {
        let acc = init;
        let it = set.iter();
        while (ptr := it.nextBack()) {
            acc = f(ptr.*, acc);
        }
        return acc;
    }
}

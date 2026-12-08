// packages/im/src/ord/map.cp
// Persistent immutable `OrdMap<K, V>` backed by a 64-way B-Tree (`BTreeNode<K, V>`),
// with O(1) structural-sharing clones, min/max, prev/next, split, range, Entry API,
// set-algebraic combinators, and Diff iteration.
// Ported from `im/src/ord/map.rs`.
const std = @import("std");
import { Ordering, SizeHint } from "sized-chunks";
import { POOL_SIZE, ImError } from "../config.cp";
import { RefBox, Pool, KeyOps, KeyValue, KeyRange } from "../util.cp";
import { BTreeNode, BTreeIter, BTreeRangedIter } from "../nodes/btree.cp";

/// Memory pool for `OrdMap<K, V>` B-Tree nodes.
/// Mirrors `im::ordmap::Pool<K, V>`.
pub struct OrdMapPool<K, V> {
    pub node_pool: Pool<BTreeNode<K, V> >,

    pub static fn new(size: usize): OrdMapPool<K, V> {
        return OrdMapPool<K, V> {
            node_pool: Pool<BTreeNode<K, V> >.new(size),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator, size: usize): OrdMapPool<K, V> {
        return OrdMapPool<K, V> {
            node_pool: Pool<BTreeNode<K, V> >.withAllocator(allocator, size),
        };
    }

    pub static fn default(): OrdMapPool<K, V> {
        return OrdMapPool<K, V>.new(POOL_SIZE);
    }

    pub fn fill(*_): !void {
        try _.node_pool.fill();
    }

    pub fn poolSize(): usize {
        return _.node_pool.getPoolSize();
    }

    pub fn deinit(*_) {
        _.node_pool.deinit();
    }
}

/// Tag classifying a difference between two `OrdMap<K, V>` instances.
/// Mirrors `im::ordmap::DiffItem<K, V>`.
pub enum OrdMapDiffKind {
    Insert,
    Update,
    Remove,
}

/// A single difference item between two `OrdMap<K, V>` maps (`old` -> `new`), in sorted key order.
pub struct OrdMapDiffItem<K, V> {
    pub kind: OrdMapDiffKind,
    pub key: K,
    pub old_value: V?,
    pub new_value: V?,
}

/// Sorted difference iterator between two `OrdMap<K, V>` maps.
/// Mirrors `im::ordmap::DiffIter`.
pub struct OrdMapDiffIter<K, V> {
    pub items: std.ArrayListUnmanaged(OrdMapDiffItem<K, V>),
    pub index: usize,
    pub allocator: std.mem.Allocator,

    pub fn next(*_): OrdMapDiffItem<K, V>? {
        if (_.index >= _.items.items.len) return null;
        const item = _.items.items[_.index];
        _.index += 1;
        return item;
    }

    pub fn len(): usize {
        return _.items.items.len - _.index;
    }

    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }
}

/// Result of `OrdMap.split(key)`: `(left (< key), right (>= key))`.
pub struct OrdMapSplitResult<K, V> {
    pub left: OrdMap<K, V>,
    pub right: OrdMap<K, V>,
}

/// Result of `OrdMap.splitLookup(key)`: `(left (< key), middle (== key), right (> key))`.
pub struct OrdMapSplitLookupResult<K, V> {
    pub left: OrdMap<K, V>,
    pub middle: V?,
    pub right: OrdMap<K, V>,
}

/// Entry view into an `OrdMap<K, V>` slot for in-place lookup/insert/modify/remove.
/// Mirrors `im::ordmap::Entry<'a, K, V>`.
pub struct OrdMapEntry<K, V> {
    pub map: *OrdMap<K, V>,
    pub key: K,
    pub occupied: bool,

    pub fn isOccupied(): bool {
        return _.occupied;
    }

    pub fn isVacant(): bool {
        return !_.occupied;
    }

    pub fn orInsert(*_, default_val: V): !*V {
        if (!_.occupied) {
            * = try _.map.insert(_.key, default_val);
            _.occupied = true;
        }
        return (try _.map.getMut(_.key)) ?? ImError.InvalidTreeState;
    }

    pub fn orInsertWith(*_, default_fn: fn(): V): !*V {
        if (!_.occupied) {
            * = try _.map.insert(_.key, default_fn());
            _.occupied = true;
        }
        return (try _.map.getMut(_.key)) ?? ImError.InvalidTreeState;
    }

    pub fn andModify(*_, f: fn(*V)): !*OrdMapEntry<K, V> {
        if (_.occupied) {
            if (v_ptr := try _.map.getMut(_.key)) {
                f(v_ptr);
            }
        }
        return _;
    }

    pub fn insertEntry(*_, value: V): !V? {
        const prev = try _.map.insert(_.key, value);
        _.occupied = true;
        return prev;
    }

    pub fn removeEntry(*_): !V? {
        if (!_.occupied) return null;
        _.occupied = false;
        return _.map.remove(_.key);
    }
}

/// Double-ended iterator over keys of an `OrdMap<K, V>` in ascending/descending order.
pub struct OrdMapKeys<K, V> {
    pub inner: BTreeIter<K, V>,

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

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }
}

/// Double-ended iterator over values of an `OrdMap<K, V>` in key order.
pub struct OrdMapValues<K, V> {
    pub inner: BTreeIter<K, V>,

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

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }
}

/// Persistent immutable ordered map backed by a 64-way B-Tree (`BTreeNode<K, V>`).
///
/// Features:
/// - O(1) structural-sharing `clone()`
/// - O(log_64 n) ordered lookup, insertion, removal, `getMin`, `getMax`, `getPrev`, `getNext`
/// - Ordered `range()`, `split()`, `splitLookup()`, set algebra, and sorted `diff()`
///
/// Mirrors `im::OrdMap<K, V>`.
pub struct OrdMap<K, V> {
    pub size: usize,
    pub root: RefBox<BTreeNode<K, V> >?,
    pub allocator: std.mem.Allocator,

    /// Construct an empty `OrdMap<K, V>` using the default page allocator.
    pub static fn new(): OrdMap<K, V> {
        return OrdMap<K, V> {
            size: 0,
            root: null,
            allocator: std.heap.page_allocator,
        };
    }

    /// Construct an empty `OrdMap<K, V>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator): OrdMap<K, V> {
        return OrdMap<K, V> {
            size: 0,
            root: null,
            allocator: allocator,
        };
    }

    /// Default empty constructor.
    pub static fn default(): OrdMap<K, V> {
        return OrdMap<K, V>.new();
    }

    /// Construct a single-entry `OrdMap<K, V>`.
    pub static fn unit(key: K, value: V): !OrdMap<K, V> {
        let m = OrdMap<K, V>.new();
        * = try m.insert(key, value);
        return m;
    }

    /// Construct an `OrdMap<K, V>` from a slice of `KeyValue<K, V>` pairs.
    pub static fn fromSlice(pairs: []const KeyValue<K, V>): !OrdMap<K, V> {
        return OrdMap<K, V>.fromSliceWithAllocator(std.heap.page_allocator, pairs);
    }

    /// Construct an `OrdMap<K, V>` from a slice of `KeyValue<K, V>` pairs with a custom allocator.
    pub static fn fromSliceWithAllocator(allocator: std.mem.Allocator, pairs: []const KeyValue<K, V>): !OrdMap<K, V> {
        let m = OrdMap<K, V>.withAllocator(allocator);
        let i: usize = 0;
        while (i < pairs.len) {
            * = try m.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
        return m;
    }

    /// Clone this `OrdMap<K, V>` in O(1) time via structural sharing.
    pub fn clone(): OrdMap<K, V> {
        let root_opt: RefBox<BTreeNode<K, V> >? = null;
        if (r := _.root) {
            root_opt = r.cloneRef();
        }
        return OrdMap<K, V> {
            size: _.size,
            root: root_opt,
            allocator: _.allocator,
        };
    }

    /// Release all heap-allocated B-Tree nodes owned by this map.
    pub fn deinit(*_) {
        if (r := _.root) {
            let mut_r = r;
            BTreeNode<K, V>.releaseNode(&mut_r, _.allocator);
            _.root = null;
        }
        _.size = 0;
    }

    /// Discard all entries in this map.
    pub fn clear(*_) {
        _.deinit();
    }

    /// Return the number of entries in this map.
    pub fn len(): usize {
        return _.size;
    }

    /// Return true if this map is empty.
    pub fn isEmpty(): bool {
        return _.size == 0;
    }

    /// Pointer-identity check: returns true if both maps share the exact same root node.
    pub fn ptrEq(other: *const OrdMap<K, V>): bool {
        if (_.size != other.size) return false;
        if (r1 := _.root) {
            if (r2 := other.root) {
                return r1.ptrEq(r2);
            }
            return false;
        }
        return other.root == null;
    }

    /// Look up the value associated with `key` (read-only).
    pub fn get(key: K): (*const V)? {
        if (kv := _.getKeyValue(key)) {
            return &kv.value;
        }
        return null;
    }

    /// Look up the `(key, value)` entry associated with `key`.
    pub fn getKeyValue(key: K): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        return BTreeNode<K, V>.lookupAt(r.get(), key);
    }

    /// Look up a mutable copy-on-write pointer to the value associated with `key`.
    pub fn getMut(*_, key: K): !(*V)? {
        if (_.root == null) return null;
        if (kv := try BTreeNode<K, V>.lookupMutAt(&_.root.?, _.allocator, key)) {
            return &kv.value;
        }
        return null;
    }

    /// Return the entry with the greatest key `<= key` (`im::OrdMap::get_prev`).
    pub fn getPrev(key: K): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        return BTreeNode<K, V>.lookupPrevAt(r.get(), key);
    }

    /// Return the entry with the smallest key `>= key` (`im::OrdMap::get_next`).
    pub fn getNext(key: K): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        return BTreeNode<K, V>.lookupNextAt(r.get(), key);
    }

    /// Return true if `key` is present in this map.
    pub fn containsKey(key: K): bool {
        return _.getKeyValue(key) != null;
    }

    /// Return a read-only pointer to the entry with the smallest key, or `null` if empty.
    pub fn getMin(): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        return BTreeNode<K, V>.minAt(r.get());
    }

    /// Return a read-only pointer to the entry with the largest key, or `null` if empty.
    pub fn getMax(): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        return BTreeNode<K, V>.maxAt(r.get());
    }

    /// Return a mutable copy-on-write pointer to the entry with the smallest key.
    pub fn getMinMut(*_): !(*KeyValue<K, V>)? {
        if (_.root == null) return null;
        return BTreeNode<K, V>.minMutAt(&_.root.?, _.allocator);
    }

    /// Return a mutable copy-on-write pointer to the entry with the largest key.
    pub fn getMaxMut(*_): !(*KeyValue<K, V>)? {
        if (_.root == null) return null;
        return BTreeNode<K, V>.maxMutAt(&_.root.?, _.allocator);
    }

    /// Insert `(key, value)` into this map using copy-on-write.
    /// Returns the previous value if `key` already existed, or `null` if newly inserted.
    pub fn insert(*_, key: K, value: V): !V? {
        if (_.root == null) {
            _.root = try BTreeNode<K, V>.newUnit(_.allocator, KeyValue<K, V>.new(key, value));
            _.size = 1;
            return null;
        }
        const replaced = try BTreeNode<K, V>.insertRoot(&_.root.?, _.allocator, KeyValue<K, V>.new(key, value));
        if (prev := replaced) {
            return prev.value;
        }
        _.size += 1;
        return null;
    }

    /// Remove `key` from this map using copy-on-write, returning its value if present.
    pub fn remove(*_, key: K): !V? {
        if (kv := try _.removeWithKey(key)) {
            return kv.value;
        }
        return null;
    }

    /// Remove `key` from this map using copy-on-write, returning its `KeyValue<K, V>`.
    pub fn removeWithKey(*_, key: K): !KeyValue<K, V>? {
        if (_.root == null) return null;
        const removed = try BTreeNode<K, V>.removeRoot(&_.root.?, _.allocator, key);
        if (removed != null) {
            _.size -= 1;
            if (_.size == 0) {
                let mut_r = _.root.?;
                BTreeNode<K, V>.releaseNode(&mut_r, _.allocator);
                _.root = null;
            }
        }
        return removed;
    }

    /// Remove and return the minimum `(key, value)` entry (`im::OrdMap::remove_min_with_key`).
    pub fn removeMinWithKey(*_): !KeyValue<K, V>? {
        if (_.root == null) return null;
        const removed = try BTreeNode<K, V>.removeMinRoot(&_.root.?, _.allocator);
        if (removed != null) {
            _.size -= 1;
            if (_.size == 0) {
                let mut_r = _.root.?;
                BTreeNode<K, V>.releaseNode(&mut_r, _.allocator);
                _.root = null;
            }
        }
        return removed;
    }

    /// Remove and return the maximum `(key, value)` entry (`im::OrdMap::remove_max_with_key`).
    pub fn removeMaxWithKey(*_): !KeyValue<K, V>? {
        if (_.root == null) return null;
        const removed = try BTreeNode<K, V>.removeMaxRoot(&_.root.?, _.allocator);
        if (removed != null) {
            _.size -= 1;
            if (_.size == 0) {
                let mut_r = _.root.?;
                BTreeNode<K, V>.releaseNode(&mut_r, _.allocator);
                _.root = null;
            }
        }
        return removed;
    }

    /// Remove and return the value associated with the minimum key (`im::OrdMap::remove_min`).
    pub fn removeMin(*_): !V? {
        if (kv := try _.removeMinWithKey()) {
            return kv.value;
        }
        return null;
    }

    /// Remove and return the value associated with the maximum key (`im::OrdMap::remove_max`).
    pub fn removeMax(*_): !V? {
        if (kv := try _.removeMaxWithKey()) {
            return kv.value;
        }
        return null;
    }

    /// Return a new map with `(key, value)` inserted without mutating `self`.
    pub fn update(key: K, value: V): !OrdMap<K, V> {
        let next_map = _.clone();
        * = try next_map.insert(key, value);
        return next_map;
    }

    /// Return a new map with `key` removed without mutating `self`.
    pub fn without(key: K): !OrdMap<K, V> {
        let next_map = _.clone();
        * = try next_map.remove(key);
        return next_map;
    }

    /// Alter the value at `key` using `f(existing_opt) -> next_opt`.
    pub fn alter(*_, key: K, f: fn(V?): V?): !void {
        let cur_opt: V? = null;
        if (ptr := _.get(key)) {
            cur_opt = ptr.*;
        }
        if (next_val := f(cur_opt)) {
            * = try _.insert(key, next_val);
        } else if (cur_opt != null) {
            * = try _.remove(key);
        }
    }

    /// Update or insert `key` using `f(key, existing_opt) -> next_opt`.
    pub fn updateWithKey(*_, key: K, f: fn(K, V?): V?): !void {
        let cur_opt: V? = null;
        if (ptr := _.get(key)) {
            cur_opt = ptr.*;
        }
        if (next_val := f(key, cur_opt)) {
            * = try _.insert(key, next_val);
        } else if (cur_opt != null) {
            * = try _.remove(key);
        }
    }

    /// Return an `OrdMapEntry<K, V>` handle for in-place entry manipulation.
    pub fn entry(*_, key: K): OrdMapEntry<K, V> {
        return OrdMapEntry<K, V> {
            map: _,
            key: key,
            occupied: _.containsKey(key),
        };
    }

    /// Split this map at `pivot` into `(left, right)` where `left` contains all keys `< pivot`
    /// and `right` contains all keys `>= pivot` (`im::OrdMap::split`).
    pub fn split(pivot: K): !OrdMapSplitResult<K, V> {
        let left = OrdMap<K, V>.withAllocator(_.allocator);
        let right = OrdMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (KeyOps<K>.cmp(kv.key, pivot) == Ordering.Less) {
                * = try left.insert(kv.key, kv.value);
            } else {
                * = try right.insert(kv.key, kv.value);
            }
        }
        return OrdMapSplitResult<K, V> {
            left: left,
            right: right,
        };
    }

    /// Split this map at `pivot` into `(left (< pivot), middle (== pivot), right (> pivot))`
    /// (`im::OrdMap::split_lookup`).
    pub fn splitLookup(pivot: K): !OrdMapSplitLookupResult<K, V> {
        let left = OrdMap<K, V>.withAllocator(_.allocator);
        let right = OrdMap<K, V>.withAllocator(_.allocator);
        let mid: V? = null;
        let it = _.iter();
        while (kv := it.next()) {
            switch (KeyOps<K>.cmp(kv.key, pivot)) {
                .Less => {
                    * = try left.insert(kv.key, kv.value);
                },
                .Equal => {
                    mid = kv.value;
                },
                .Greater => {
                    * = try right.insert(kv.key, kv.value);
                },
            }
        }
        return OrdMapSplitLookupResult<K, V> {
            left: left,
            middle: mid,
            right: right,
        };
    }

    /// Return a double-ended range iterator yielding entries whose keys fall inside `bounds`.
    pub fn range(bounds: KeyRange<K>): BTreeRangedIter<K, V> {
        if (r := _.root) {
            return BTreeRangedIter<K, V>.new(r.get(), _.size, bounds);
        }
        return BTreeRangedIter<K, V> {
            inner: BTreeIter<K, V>.empty(),
            range: bounds,
            done: true,
        };
    }

    /// Left-biased union of `self` and `other` (`im::OrdMap::union`).
    pub fn unionMap(other: *const OrdMap<K, V>): !OrdMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (!out.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Union of `self` and `other`, resolving duplicate keys with `combine(v_left, v_right)`.
    pub fn unionWith(other: *const OrdMap<K, V>, combine: fn(V, V): V): !OrdMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (existing := out.get(kv.key)) {
                * = try out.insert(kv.key, combine(existing.*, kv.value));
            } else {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Union of `self` and `other`, resolving duplicate keys with `combine(key, v_left, v_right)`.
    pub fn unionWithKey(other: *const OrdMap<K, V>, combine: fn(K, V, V): V): !OrdMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (existing := out.get(kv.key)) {
                * = try out.insert(kv.key, combine(kv.key, existing.*, kv.value));
            } else {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Left-biased union of a slice of `OrdMap<K, V>` maps.
    pub static fn unions(maps: []const OrdMap<K, V>): !OrdMap<K, V> {
        let out = OrdMap<K, V>.new();
        let i: usize = 0;
        while (i < maps.len) {
            let it = maps[i].iter();
            while (kv := it.next()) {
                if (!out.containsKey(kv.key)) {
                    * = try out.insert(kv.key, kv.value);
                }
            }
            i += 1;
        }
        return out;
    }

    /// Return a map with all keys from `self` that are NOT in `other` (`self \ other`).
    pub fn relativeComplement(other: *const OrdMap<K, V>): !OrdMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            * = try out.remove(kv.key);
        }
        return out;
    }

    /// Alias for `relativeComplement` (`self \ other`).
    pub fn difference(other: *const OrdMap<K, V>): !OrdMap<K, V> {
        return _.relativeComplement(other);
    }

    /// Construct the symmetric difference of `self` and `other` (keys in exactly one map).
    pub fn symmetricDifference(other: *const OrdMap<K, V>): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(_.allocator);
        let it1 = _.iter();
        while (kv := it1.next()) {
            if (!other.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        let it2 = other.iter();
        while (kv := it2.next()) {
            if (!_.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the symmetric difference with conflict resolver `combine(v_left, v_right) -> V?`.
    pub fn symmetricDifferenceWith(other: *const OrdMap<K, V>, combine: fn(V, V): V?): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(_.allocator);
        let it1 = _.iter();
        while (kv := it1.next()) {
            if (ov := other.get(kv.key)) {
                if (kept := combine(kv.value, ov.*)) {
                    * = try out.insert(kv.key, kept);
                }
            } else {
                * = try out.insert(kv.key, kv.value);
            }
        }
        let it2 = other.iter();
        while (kv := it2.next()) {
            if (!_.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the intersection of `self` and `other`, keeping values from `self`.
    pub fn intersection(other: *const OrdMap<K, V>): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (other.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the intersection of `self` and `other`, combining values with `combine(v_left, v_right)`.
    pub fn intersectionWith(other: *const OrdMap<K, V>, combine: fn(V, V): V): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (ov := other.get(kv.key)) {
                * = try out.insert(kv.key, combine(kv.value, ov.*));
            }
        }
        return out;
    }

    /// Construct the intersection of `self` and `other`, combining values with `combine(key, v_left, v_right)`.
    pub fn intersectionWithKey(other: *const OrdMap<K, V>, combine: fn(K, V, V): V): !OrdMap<K, V> {
        let out = OrdMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (ov := other.get(kv.key)) {
                * = try out.insert(kv.key, combine(kv.key, kv.value, ov.*));
            }
        }
        return out;
    }

    /// Return true if every `(k, v)` in `self` is in `other` with an equal value.
    pub fn isSubmap(other: *const OrdMap<K, V>): bool {
        if (_.size > other.size) return false;
        if (_.ptrEq(other)) return true;
        let it = _.iter();
        while (kv := it.next()) {
            const ov = other.get(kv.key) ?? return false;
            if (!KeyOps<V>.eql(kv.value, ov.*)) return false;
        }
        return true;
    }

    /// Return true if every `(k, v)` in `self` is in `other` and satisfies `cmp_val(v_self, v_other)`.
    pub fn isSubmapBy(other: *const OrdMap<K, V>, cmp_val: fn(V, V): bool): bool {
        if (_.size > other.size) return false;
        let it = _.iter();
        while (kv := it.next()) {
            const ov = other.get(kv.key) ?? return false;
            if (!cmp_val(kv.value, ov.*)) return false;
        }
        return true;
    }

    /// Return true if `self` is a strict submap of `other`.
    pub fn isProperSubmap(other: *const OrdMap<K, V>): bool {
        return _.size < other.size && _.isSubmap(other);
    }

    /// Retain only entries satisfying `pred(key, value) == true`.
    pub fn retain(*_, pred: fn(K, V): bool): !void {
        let kept = OrdMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try kept.insert(kv.key, kv.value);
            }
        }
        _.deinit();
        _.* = kept;
    }

    /// Return a double-ended in-order iterator over all `KeyValue<K, V>` entries.
    pub fn iter(): BTreeIter<K, V> {
        if (r := _.root) {
            return BTreeIter<K, V>.new(r.get(), _.size);
        }
        return BTreeIter<K, V>.empty();
    }

    /// Return a double-ended iterator over keys in sorted order.
    pub fn keys(): OrdMapKeys<K, V> {
        return OrdMapKeys<K, V> { inner: _.iter() };
    }

    /// Return a double-ended iterator over values in key order.
    pub fn values(): OrdMapValues<K, V> {
        return OrdMapValues<K, V> { inner: _.iter() };
    }

    /// Compute the sorted differences needed to transform `self` into `other` using a
    /// linear two-pointer merge scan over both B-Tree iterators (`im::OrdMap::diff`).
    pub fn diff(other: *const OrdMap<K, V>): !OrdMapDiffIter<K, V> {
        let items: std.ArrayListUnmanaged(OrdMapDiffItem<K, V>) = .empty;
        errdefer items.deinit(_.allocator);

        if (!_.ptrEq(other)) {
            let it1 = _.iter();
            let it2 = other.iter();
            let cur1 = it1.next();
            let cur2 = it2.next();

            while (cur1 != null || cur2 != null) {
                if (a := cur1) {
                    if (b := cur2) {
                        switch (KeyOps<K>.cmp(a.key, b.key)) {
                            .Less => {
                                items.append(_.allocator, OrdMapDiffItem<K, V> {
                                    kind: OrdMapDiffKind.Remove,
                                    key: a.key,
                                    old_value: a.value,
                                    new_value: null,
                                }) catch return ImError.OutOfMemory;
                                cur1 = it1.next();
                            },
                            .Greater => {
                                items.append(_.allocator, OrdMapDiffItem<K, V> {
                                    kind: OrdMapDiffKind.Insert,
                                    key: b.key,
                                    old_value: null,
                                    new_value: b.value,
                                }) catch return ImError.OutOfMemory;
                                cur2 = it2.next();
                            },
                            .Equal => {
                                if (!KeyOps<V>.eql(a.value, b.value)) {
                                    items.append(_.allocator, OrdMapDiffItem<K, V> {
                                        kind: OrdMapDiffKind.Update,
                                        key: a.key,
                                        old_value: a.value,
                                        new_value: b.value,
                                    }) catch return ImError.OutOfMemory;
                                }
                                cur1 = it1.next();
                                cur2 = it2.next();
                            },
                        }
                    } else {
                        items.append(_.allocator, OrdMapDiffItem<K, V> {
                            kind: OrdMapDiffKind.Remove,
                            key: a.key,
                            old_value: a.value,
                            new_value: null,
                        }) catch return ImError.OutOfMemory;
                        cur1 = it1.next();
                    }
                } else if (b := cur2) {
                    items.append(_.allocator, OrdMapDiffItem<K, V> {
                        kind: OrdMapDiffKind.Insert,
                        key: b.key,
                        old_value: null,
                        new_value: b.value,
                    }) catch return ImError.OutOfMemory;
                    cur2 = it2.next();
                }
            }
        }

        return OrdMapDiffIter<K, V> {
            items: items,
            index: 0,
            allocator: _.allocator,
        };
    }

    /// Structural equality check against `other`.
    pub fn eql(other: *const OrdMap<K, V>): bool {
        if (_.size != other.size) return false;
        return _.isSubmap(other);
    }

    /// Lexicographical comparison against `other` in sorted key order.
    pub fn cmp(other: *const OrdMap<K, V>): Ordering {
        if (_.ptrEq(other)) return Ordering.Equal;
        let it1 = _.iter();
        let it2 = other.iter();
        while (true) {
            const p1 = it1.next();
            const p2 = it2.next();
            if (a := p1) {
                if (b := p2) {
                    const ko = KeyOps<K>.cmp(a.key, b.key);
                    if (ko != Ordering.Equal) return ko;
                    const vo = KeyOps<V>.cmp(a.value, b.value);
                    if (vo != Ordering.Equal) return vo;
                } else {
                    return Ordering.Greater;
                }
            } else {
                if (p2 != null) return Ordering.Less;
                return Ordering.Equal;
            }
        }
    }
}

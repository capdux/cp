// packages/im/src/hash/map.cp
// Persistent immutable `ImHashMap<K, V>` backed by a 32-way HAMT (`HamtNode<K, V>`),
// with O(1) structural-sharing clones, Entry API, set-algebraic combinators, and Diff iteration.
// Ported from `im/src/hash/map.rs`.
const std = @import("std");
import { SizeHint } from "sized-chunks";
import { POOL_SIZE, ImError } from "../config.cp";
import { RefBox, Pool, KeyOps, KeyValue } from "../util.cp";
import { HamtNode, HamtIter } from "../nodes/hamt.cp";

/// Memory pool for `ImHashMap<K, V>` HAMT nodes.
/// Mirrors `im::hashmap::Pool<K, V>`.
pub struct HashMapPool<K, V> {
    pub node_pool: Pool<HamtNode<K, V> >,

    pub static fn new(size: usize): HashMapPool<K, V> {
        return HashMapPool<K, V> {
            node_pool: Pool<HamtNode<K, V> >.new(size),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator, size: usize): HashMapPool<K, V> {
        return HashMapPool<K, V> {
            node_pool: Pool<HamtNode<K, V> >.withAllocator(allocator, size),
        };
    }

    pub static fn default(): HashMapPool<K, V> {
        return HashMapPool<K, V>.new(POOL_SIZE);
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

/// Tag classifying a difference between two `ImHashMap<K, V>` instances.
/// Mirrors `im::hashmap::DiffItem<K, V>`.
pub enum HashMapDiffKind {
    Insert,
    Update,
    Remove,
}

/// A single difference item between two `ImHashMap<K, V>` maps (`old` -> `new`).
pub struct HashMapDiffItem<K, V> {
    pub kind: HashMapDiffKind,
    pub key: K,
    pub old_value: V?,
    pub new_value: V?,
}

/// Iterator yielding differences (`Insert`, `Update`, `Remove`) between two `ImHashMap<K, V>` maps.
/// Mirrors `im::hashmap::DiffIter`.
pub struct HashMapDiffIter<K, V> {
    pub items: std.ArrayListUnmanaged(HashMapDiffItem<K, V>),
    pub index: usize,
    pub allocator: std.mem.Allocator,

    /// Return the next diff item, or `null` when exhausted.
    pub fn next(*_): HashMapDiffItem<K, V>? {
        if (_.index >= _.items.items.len) return null;
        const item = _.items.items[_.index];
        _.index += 1;
        return item;
    }

    /// Return the remaining number of diff items.
    pub fn len(): usize {
        return _.items.items.len - _.index;
    }

    /// Free the internal diff buffer.
    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }
}

/// Entry view into a `ImHashMap<K, V>` slot for in-place lookup/insert/modify/remove.
/// Mirrors `im::hashmap::Entry<'a, K, V>`.
pub struct HashMapEntry<K, V> {
    pub map: *ImHashMap<K, V>,
    pub key: K,
    pub occupied: bool,

    /// Return true if the key is currently present in the map.
    pub fn isOccupied(): bool {
        return _.occupied;
    }

    /// Return true if the key is currently absent from the map.
    pub fn isVacant(): bool {
        return !_.occupied;
    }

    /// Ensure a value is present by inserting `default_val` if vacant, then return
    /// a mutable pointer to the value in the map.
    pub fn orInsert(*_, default_val: V): !*V {
        if (!_.occupied) {
            * = try _.map.insert(_.key, default_val);
            _.occupied = true;
        }
        return (try _.map.getMut(_.key)) ?? ImError.InvalidTreeState;
    }

    /// Ensure a value is present by invoking `default_fn()` if vacant, then return
    /// a mutable pointer to the value in the map.
    pub fn orInsertWith(*_, default_fn: fn(): V): !*V {
        if (!_.occupied) {
            * = try _.map.insert(_.key, default_fn());
            _.occupied = true;
        }
        return (try _.map.getMut(_.key)) ?? ImError.InvalidTreeState;
    }

    /// Modify the value in-place if the entry is occupied, returning `self` for chaining.
    pub fn andModify(*_, f: fn(*V)): !*HashMapEntry<K, V> {
        if (_.occupied) {
            if (v_ptr := try _.map.getMut(_.key)) {
                f(v_ptr);
            }
        }
        return _;
    }

    /// Insert or overwrite the entry's value, returning the previous value if occupied.
    pub fn insertEntry(*_, value: V): !V? {
        const prev = try _.map.insert(_.key, value);
        _.occupied = true;
        return prev;
    }

    /// Remove the entry from the map if occupied, returning the removed value.
    pub fn removeEntry(*_): !V? {
        if (!_.occupied) return null;
        _.occupied = false;
        return _.map.remove(_.key);
    }
}

/// Iterator over keys of a `ImHashMap<K, V>`.
pub struct HashMapKeys<K, V> {
    pub inner: HamtIter<K, V>,

    pub fn next(*_): (*const K)? {
        if (kv := _.inner.next()) {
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

/// Iterator over values of a `ImHashMap<K, V>`.
pub struct HashMapValues<K, V> {
    pub inner: HamtIter<K, V>,

    pub fn next(*_): (*const V)? {
        if (kv := _.inner.next()) {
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

/// Persistent immutable hash map backed by a 32-way Hash Array Mapped Trie (HAMT).
///
/// Features:
/// - O(1) structural-sharing `clone()`
/// - O(log_32 n) lookup, insertion, update, and removal with copy-on-write path cloning
/// - Full set-algebraic operations (`unionMap`, `unionWith`, `intersection`, `difference`,
///   `symmetricDifference`, `relativeComplement`, `isSubmap`, `diff`)
///
/// Mirrors `im::ImHashMap<K, V>`.
pub struct ImHashMap<K, V> {
    pub size: usize,
    pub root: RefBox<HamtNode<K, V> >?,
    pub allocator: std.mem.Allocator,

    /// Construct an empty `ImHashMap<K, V>` using the default page allocator.
    pub static fn new(): ImHashMap<K, V> {
        return ImHashMap<K, V> {
            size: 0,
            root: null,
            allocator: std.heap.page_allocator,
        };
    }

    /// Construct an empty `ImHashMap<K, V>` with an explicit allocator.
    pub static fn withAllocator(allocator: std.mem.Allocator): ImHashMap<K, V> {
        return ImHashMap<K, V> {
            size: 0,
            root: null,
            allocator: allocator,
        };
    }

    /// Default empty constructor.
    pub static fn default(): ImHashMap<K, V> {
        return ImHashMap<K, V>.new();
    }

    /// Construct a single-entry `ImHashMap<K, V>`.
    pub static fn unit(key: K, value: V): !ImHashMap<K, V> {
        let m = ImHashMap<K, V>.new();
        * = try m.insert(key, value);
        return m;
    }

    /// Construct a `ImHashMap<K, V>` from a slice of `KeyValue<K, V>` pairs.
    pub static fn fromSlice(pairs: []const KeyValue<K, V>): !ImHashMap<K, V> {
        return ImHashMap<K, V>.fromSliceWithAllocator(std.heap.page_allocator, pairs);
    }

    /// Construct a `ImHashMap<K, V>` from a slice of `KeyValue<K, V>` pairs with a custom allocator.
    pub static fn fromSliceWithAllocator(allocator: std.mem.Allocator, pairs: []const KeyValue<K, V>): !ImHashMap<K, V> {
        let m = ImHashMap<K, V>.withAllocator(allocator);
        let i: usize = 0;
        while (i < pairs.len) {
            * = try m.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
        return m;
    }

    /// Clone this `ImHashMap<K, V>` in O(1) time via structural sharing.
    pub fn clone(): ImHashMap<K, V> {
        let root_opt: RefBox<HamtNode<K, V> >? = null;
        if (r := _.root) {
            root_opt = r.cloneRef();
        }
        return ImHashMap<K, V> {
            size: _.size,
            root: root_opt,
            allocator: _.allocator,
        };
    }

    /// Release all heap-allocated HAMT nodes owned by this map.
    pub fn deinit(*_) {
        if (r := _.root) {
            let mut_r = r;
            HamtNode<K, V>.releaseNode(&mut_r, _.allocator);
            _.root = null;
        }
        _.size = 0;
    }

    /// Remove all entries from this map.
    pub fn clear(*_) {
        _.deinit();
    }

    /// Return the number of key-value entries in this map.
    pub fn len(): usize {
        return _.size;
    }

    /// Return true if this map contains zero entries.
    pub fn isEmpty(): bool {
        return _.size == 0;
    }

    /// Pointer-identity check: returns true if both maps share the exact same root node.
    pub fn ptrEq(other: *const ImHashMap<K, V>): bool {
        if (_.size != other.size) return false;
        if (r1 := _.root) {
            if (r2 := other.root) {
                return r1.ptrEq(r2);
            }
            return false;
        }
        return other.root == null;
    }

    /// Look up the value associated with `key`, returning a read-only pointer or `null`.
    pub fn get(key: K): (*const V)? {
        if (kv := _.getKeyValue(key)) {
            return &kv.value;
        }
        return null;
    }

    /// Look up the `(key, value)` entry associated with `key`.
    pub fn getKeyValue(key: K): (*const KeyValue<K, V>)? {
        const r = _.root ?? return null;
        const h = KeyOps<K>.hash(key);
        return HamtNode<K, V>.getAt(r.get(), h, 0, key);
    }

    /// Look up a mutable copy-on-write pointer to the value associated with `key`.
    pub fn getMut(*_, key: K): !(*V)? {
        if (_.root == null) return null;
        const h = KeyOps<K>.hash(key);
        if (kv := try HamtNode<K, V>.getMutAt(&_.root.?, _.allocator, h, 0, key)) {
            return &kv.value;
        }
        return null;
    }

    /// Return true if `key` is present in this map.
    pub fn containsKey(key: K): bool {
        return _.getKeyValue(key) != null;
    }

    /// Insert `(key, value)` into this map using copy-on-write.
    /// Returns the previous value if `key` was already present, or `null` if newly inserted.
    pub fn insert(*_, key: K, value: V): !V? {
        if (_.root == null) {
            _.root = try HamtNode<K, V>.newEmpty(_.allocator);
        }
        const h = KeyOps<K>.hash(key);
        const replaced = try HamtNode<K, V>.insertAt(&_.root.?, _.allocator, h, 0, KeyValue<K, V>.new(key, value));
        if (prev := replaced) {
            return prev.value;
        }
        _.size += 1;
        return null;
    }

    /// Remove `key` from this map using copy-on-write, returning the removed value if present.
    pub fn remove(*_, key: K): !V? {
        if (kv := try _.removeWithKey(key)) {
            return kv.value;
        }
        return null;
    }

    /// Remove `key` from this map using copy-on-write, returning the removed `KeyValue<K, V>`.
    pub fn removeWithKey(*_, key: K): !KeyValue<K, V>? {
        if (_.root == null) return null;
        const h = KeyOps<K>.hash(key);
        const removed = try HamtNode<K, V>.removeAt(&_.root.?, _.allocator, h, 0, key);
        if (removed != null) {
            _.size -= 1;
            if (_.size == 0) {
                let mut_r = _.root.?;
                HamtNode<K, V>.releaseNode(&mut_r, _.allocator);
                _.root = null;
            }
        }
        return removed;
    }

    /// Pop an arbitrary `(key, value)` entry from this map.
    pub fn pop(*_): !KeyValue<K, V>? {
        if (_.root == null) return null;
        const popped = try HamtNode<K, V>.popAny(&_.root.?, _.allocator);
        if (popped != null) {
            _.size -= 1;
            if (_.size == 0) {
                let mut_r = _.root.?;
                HamtNode<K, V>.releaseNode(&mut_r, _.allocator);
                _.root = null;
            }
        }
        return popped;
    }

    /// Return a new map with `(key, value)` inserted without mutating `self` (`im::ImHashMap::update`).
    pub fn update(key: K, value: V): !ImHashMap<K, V> {
        let next_map = _.clone();
        * = try next_map.insert(key, value);
        return next_map;
    }

    /// Return a new map with `key` removed without mutating `self` (`im::ImHashMap::without`).
    pub fn without(key: K): !ImHashMap<K, V> {
        let next_map = _.clone();
        * = try next_map.remove(key);
        return next_map;
    }

    /// Update the value for `key` by applying `f(existing_opt) -> new_opt`.
    /// If `f` returns `null`, `key` is removed; otherwise `key` is set to the returned value.
    /// Mirrors `im::ImHashMap::alter`.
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

    /// Update or insert `key` by applying `f(key, existing_opt) -> new_opt`.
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

    /// Return a `HashMapEntry<K, V>` handle for in-place entry manipulation.
    pub fn entry(*_, key: K): HashMapEntry<K, V> {
        return HashMapEntry<K, V> {
            map: _,
            key: key,
            occupied: _.containsKey(key),
        };
    }

    /// Construct the left-biased union of `self` and `other`:
    /// keys present in both retain their value from `self` (`im::ImHashMap::union`).
    pub fn unionMap(other: *const ImHashMap<K, V>): !ImHashMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (!out.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the union of `self` and `other`, resolving duplicate keys with `combine(v_left, v_right)`.
    /// Mirrors `im::ImHashMap::union_with`.
    pub fn unionWith(other: *const ImHashMap<K, V>, combine: fn(V, V): V): !ImHashMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (existing := out.get(kv.key)) {
                const merged = combine(existing.*, kv.value);
                * = try out.insert(kv.key, merged);
            } else {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the union of `self` and `other`, resolving duplicate keys with `combine(key, v_left, v_right)`.
    /// Mirrors `im::ImHashMap::union_with_key`.
    pub fn unionWithKey(other: *const ImHashMap<K, V>, combine: fn(K, V, V): V): !ImHashMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            if (existing := out.get(kv.key)) {
                const merged = combine(kv.key, existing.*, kv.value);
                * = try out.insert(kv.key, merged);
            } else {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the union of a slice of `ImHashMap<K, V>` maps (left-biased).
    pub static fn unions(maps: []const ImHashMap<K, V>): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.new();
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

    /// Construct a map containing all keys from `self` that are NOT in `other`
    /// (`im::ImHashMap::relative_complement`).
    pub fn relativeComplement(other: *const ImHashMap<K, V>): !ImHashMap<K, V> {
        let out = _.clone();
        let it = other.iter();
        while (kv := it.next()) {
            * = try out.remove(kv.key);
        }
        return out;
    }

    /// Construct the symmetric difference of `self` and `other` (keys in exactly one map).
    /// Mirrors `im::ImHashMap::difference` / `symmetric_difference`.
    pub fn symmetricDifference(other: *const ImHashMap<K, V>): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(_.allocator);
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

    /// Alias for `relativeComplement` (`self \ other`, standard set difference).
    pub fn difference(other: *const ImHashMap<K, V>): !ImHashMap<K, V> {
        return _.relativeComplement(other);
    }

    /// Construct the symmetric difference with a conflict resolver `combine(v_left, v_right) -> V?`.
    pub fn symmetricDifferenceWith(other: *const ImHashMap<K, V>, combine: fn(V, V): V?): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(_.allocator);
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
    pub fn intersection(other: *const ImHashMap<K, V>): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (other.containsKey(kv.key)) {
                * = try out.insert(kv.key, kv.value);
            }
        }
        return out;
    }

    /// Construct the intersection of `self` and `other`, combining values with `combine(v_left, v_right)`.
    pub fn intersectionWith(other: *const ImHashMap<K, V>, combine: fn(V, V): V): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (ov := other.get(kv.key)) {
                * = try out.insert(kv.key, combine(kv.value, ov.*));
            }
        }
        return out;
    }

    /// Construct the intersection of `self` and `other`, combining values with `combine(key, v_left, v_right)`.
    pub fn intersectionWithKey(other: *const ImHashMap<K, V>, combine: fn(K, V, V): V): !ImHashMap<K, V> {
        let out = ImHashMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (ov := other.get(kv.key)) {
                * = try out.insert(kv.key, combine(kv.key, kv.value, ov.*));
            }
        }
        return out;
    }

    /// Return true if every `(k, v)` in `self` is also in `other` with an equal value.
    /// Mirrors `im::ImHashMap::is_submap`.
    pub fn isSubmap(other: *const ImHashMap<K, V>): bool {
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
    pub fn isSubmapBy(other: *const ImHashMap<K, V>, cmp_val: fn(V, V): bool): bool {
        if (_.size > other.size) return false;
        let it = _.iter();
        while (kv := it.next()) {
            const ov = other.get(kv.key) ?? return false;
            if (!cmp_val(kv.value, ov.*)) return false;
        }
        return true;
    }

    /// Return true if `self` is a strict submap of `other` (`isSubmap && len < other.len`).
    pub fn isProperSubmap(other: *const ImHashMap<K, V>): bool {
        return _.size < other.size && _.isSubmap(other);
    }

    /// Retain only entries satisfying `pred(key, value) == true`.
    pub fn retain(*_, pred: fn(K, V): bool): !void {
        let kept = ImHashMap<K, V>.withAllocator(_.allocator);
        let it = _.iter();
        while (kv := it.next()) {
            if (pred(kv.key, kv.value)) {
                * = try kept.insert(kv.key, kv.value);
            }
        }
        _.deinit();
        _.* = kept;
    }

    /// Return an iterator over all `KeyValue<K, V>` entries in this map.
    pub fn iter(): HamtIter<K, V> {
        if (r := _.root) {
            return HamtIter<K, V>.new(r.get(), _.size);
        }
        return HamtIter<K, V>.empty();
    }

    /// Return an iterator over all keys in this map.
    pub fn keys(): HashMapKeys<K, V> {
        return HashMapKeys<K, V> { inner: _.iter() };
    }

    /// Return an iterator over all values in this map.
    pub fn values(): HashMapValues<K, V> {
        return HashMapValues<K, V> { inner: _.iter() };
    }

    /// Compute the differences needed to transform `self` into `other` (`im::ImHashMap::diff`).
    pub fn diff(other: *const ImHashMap<K, V>): !HashMapDiffIter<K, V> {
        let items: std.ArrayListUnmanaged(HashMapDiffItem<K, V>) = .empty;
        errdefer items.deinit(_.allocator);

        if (!_.ptrEq(other)) {
            let it1 = _.iter();
            while (kv := it1.next()) {
                if (ov := other.get(kv.key)) {
                    if (!KeyOps<V>.eql(kv.value, ov.*)) {
                        items.append(_.allocator, HashMapDiffItem<K, V> {
                            kind: HashMapDiffKind.Update,
                            key: kv.key,
                            old_value: kv.value,
                            new_value: ov.*,
                        }) catch return ImError.OutOfMemory;
                    }
                } else {
                    items.append(_.allocator, HashMapDiffItem<K, V> {
                        kind: HashMapDiffKind.Remove,
                        key: kv.key,
                        old_value: kv.value,
                        new_value: null,
                    }) catch return ImError.OutOfMemory;
                }
            }
            let it2 = other.iter();
            while (kv := it2.next()) {
                if (!_.containsKey(kv.key)) {
                    items.append(_.allocator, HashMapDiffItem<K, V> {
                        kind: HashMapDiffKind.Insert,
                        key: kv.key,
                        old_value: null,
                        new_value: kv.value,
                    }) catch return ImError.OutOfMemory;
                }
            }
        }

        return HashMapDiffIter<K, V> {
            items: items,
            index: 0,
            allocator: _.allocator,
        };
    }

    /// Structural equality check against `other`.
    pub fn eql(other: *const ImHashMap<K, V>): bool {
        if (_.size != other.size) return false;
        return _.isSubmap(other);
    }
}

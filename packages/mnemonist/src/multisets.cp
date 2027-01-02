// Mnemonist 0.40.8 — MultiMap, MultiSet & Set Algebraic Operations
// Migrated from multi-map.js, multi-set.js, set.js.

const std = @import("std");
import { ManagedVec, ManagedStringMap } from "cap:col";

import { strEq } from "cap:ascii";

// ============================================================================
// 1. MultiMap<K, V> (multi-map.js) — Multi-Value Map
// ============================================================================

/// Internal bucket associating a key with a list of values.
pub struct MultiMapBucket<K, V> {
    key: K,
    values: ManagedVec<V> = ManagedVec<V>.init(std.heap.page_allocator),
}

/// Generic MultiMap<K, V> supporting both list semantics (duplicates allowed)
/// and set semantics (deduplicated per key via `val_eq`).
pub struct MultiMap<K, V> {
    buckets: ManagedVec<MultiMapBucket<K, V> > = ManagedVec<MultiMapBucket<K, V> >.init(std.heap.page_allocator),
    key_eq: fn(K, K) bool,
    val_eq: fn(V, V) bool,
    unique_values: bool = false,
    total_size: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty MultiMap (list container semantics by default).
    pub static fn init(
        allocator: std.mem.Allocator,
        key_eq: fn(K, K) bool,
        val_eq: fn(V, V) bool,
        unique_values: bool = false,
    ): MultiMap<K, V> {
        return MultiMap<K, V>{
            buckets: ManagedVec<MultiMapBucket<K, V> >.init(allocator),
            key_eq: key_eq,
            val_eq: val_eq,
            unique_values: unique_values,
            total_size: 0,
            allocator: allocator,
        };
    }

    /// Free all buckets and storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].values.deinit();
        }
        _.buckets.deinit();
        _.total_size = 0;
    }

    /// Total number of `(key, value)` associations.
    pub fn size(): usize {
        return _.total_size;
    }

    /// Number of distinct keys stored.
    pub fn dimension(): usize {
        return _.buckets.items.len;
    }

    /// Returns true if the MultiMap has no associations.
    pub fn isEmpty(): bool {
        return _.total_size == 0;
    }

    /// Find bucket index for `key`, or null if absent.
    fn findBucket(key: K): usize? {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            if (_.key_eq(_.buckets.items[i].key, key)) return i;
        }
        return null;
    }

    /// Returns true if `key` has at least one associated value.
    pub fn has(key: K): bool {
        return _.findBucket(key) != null;
    }

    /// Returns true if `(key, value)` association exists.
    pub fn hasAssociation(key: K, value: V): bool {
        if (idx := _.findBucket(key)) {
            const vals = _.buckets.items[idx].values.items;
            let i: usize = 0;
            while (i < vals.len) : (i += 1) {
                if (_.val_eq(vals[i], value)) return true;
            }
        }
        return false;
    }

    /// Return the number of values associated with `key`.
    pub fn count(key: K): usize {
        if (idx := _.findBucket(key)) {
            return _.buckets.items[idx].values.items.len;
        }
        return 0;
    }

    /// Return read-only slice of values associated with `key`, or null if key absent.
    pub fn get(key: K): ([]const V)? {
        if (idx := _.findBucket(key)) {
            return _.buckets.items[idx].values.items;
        }
        return null;
    }

    /// Associate `value` with `key`. If `unique_values` is true, ignores duplicates.
    pub fn set(*_, key: K, value: V)! {
        if (idx := _.findBucket(key)) {
            if (_.unique_values) {
                const vals = _.buckets.items[idx].values.items;
                let i: usize = 0;
                while (i < vals.len) : (i += 1) {
                    if (_.val_eq(vals[i], value)) return;
                }
            }
            try _.buckets.items[idx].values.push(value);
            _.total_size += 1;
            return;
        }
        let bucket = MultiMapBucket<K, V>{
            key: key,
            values: ManagedVec<V>.init(_.allocator),
        };
        try bucket.values.push(value);
        try _.buckets.push(bucket);
        _.total_size += 1;
    }

    /// Remove a single occurrence of `value` from `key`'s bucket.
    /// Removes the bucket itself if it becomes empty.
    pub fn remove(*_, key: K, value: V): bool {
        if (idx := _.findBucket(key)) {
            let vals = &_.buckets.items[idx].values;
            let i: usize = 0;
            while (i < vals.items.len) : (i += 1) {
                if (_.val_eq(vals.items[i], value)) {
                    * = vals.orderedRemove(i);
                    _.total_size -= 1;
                    if (vals.items.len == 0) {
                        _.buckets.items[idx].values.deinit();
                        * = _.buckets.swapRemove(idx);
                    }
                    return true;
                }
            }
        }
        return false;
    }

    /// Delete `key` and all its associated values. Returns true if key existed.
    pub fn delete(*_, key: K): bool {
        if (idx := _.findBucket(key)) {
            _.total_size -= _.buckets.items[idx].values.items.len;
            _.buckets.items[idx].values.deinit();
            * = _.buckets.swapRemove(idx);
            return true;
        }
        return false;
    }

    /// Clear all keys and values.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].values.deinit();
        }
        _.buckets.clearRetainingCapacity();
        _.total_size = 0;
    }

    /// Collect all distinct keys into a newly allocated slice.
    pub fn keys(allocator: std.mem.Allocator): ([]K)! {
        let out = try unsafe { allocator.alloc(K, _.buckets.items.len) };
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            out[i] = _.buckets.items[i].key;
        }
        return out;
    }
}

/// High-speed O(1) String-keyed MultiMap backed by `ManagedStringMap`.
pub struct StringMultiMap<V> {
    index: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    buckets: ManagedVec<ManagedVec<V> > = ManagedVec<ManagedVec<V> >.init(std.heap.page_allocator),
    total_size: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): StringMultiMap<V> {
        return StringMultiMap<V>{
            index: ManagedStringMap<usize>.init(allocator),
            buckets: ManagedVec<ManagedVec<V> >.init(allocator),
            total_size: 0,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].deinit();
        }
        _.buckets.deinit();
        _.index.deinit();
        _.total_size = 0;
    }

    pub fn size(): usize {
        return _.total_size;
    }

    pub fn dimension(): usize {
        return _.index.count();
    }

    pub fn has(key: []const u8): bool {
        return _.index.contains(key);
    }

    pub fn get(key: []const u8): ([]const V)? {
        if (idx := _.index.get(key)) {
            return _.buckets.items[idx].items;
        }
        return null;
    }

    pub fn count(key: []const u8): usize {
        if (idx := _.index.get(key)) {
            return _.buckets.items[idx].items.len;
        }
        return 0;
    }

    pub fn set(*_, key: []const u8, value: V)! {
        if (idx := _.index.get(key)) {
            try _.buckets.items[idx].push(value);
            _.total_size += 1;
            return;
        }
        const idx = _.buckets.items.len;
        let list = ManagedVec<V>.init(_.allocator);
        try list.push(value);
        try _.buckets.push(list);
        try _.index.put(key, idx);
        _.total_size += 1;
    }

    pub fn delete(*_, key: []const u8): bool {
        if (idx := _.index.get(key)) {
            _.total_size -= _.buckets.items[idx].items.len;
            _.buckets.items[idx].clearRetainingCapacity();
            * = _.index.remove(key);
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) : (i += 1) {
            _.buckets.items[i].deinit();
        }
        _.buckets.clearRetainingCapacity();
        _.index.clearRetainingCapacity();
        _.total_size = 0;
    }
}

// ============================================================================
// 2. MultiSet<K> (multi-set.js) — Bag / Frequency Counter
// ============================================================================

/// Entry holding an item and its multiplicity count in MultiSet<K>.
pub struct MultiSetEntry<K> {
    item: K,
    count: usize,
}

/// Generic MultiSet<K> (Bag) tracking item multiplicities, top-K frequencies,
/// and algebraic bag operations (union, intersection, difference, subset).
pub struct MultiSet<K> {
    entries: ManagedVec<MultiSetEntry<K> > = ManagedVec<MultiSetEntry<K> >.init(std.heap.page_allocator),
    key_eq: fn(K, K) bool,
    total_size: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty MultiSet with key equality predicate.
    pub static fn init(allocator: std.mem.Allocator, key_eq: fn(K, K) bool): MultiSet<K> {
        return MultiSet<K>{
            entries: ManagedVec<MultiSetEntry<K> >.init(allocator),
            key_eq: key_eq,
            total_size: 0,
            allocator: allocator,
        };
    }

    /// Create a MultiSet populated from a slice of items.
    pub static fn fromSlice(allocator: std.mem.Allocator, items: []const K, key_eq: fn(K, K) bool): MultiSet<K>! {
        let ms = MultiSet<K>.init(allocator, key_eq);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            try ms.add(items[i], 1);
        }
        return ms;
    }

    /// Free underlying storage.
    pub fn deinit(*_) {
        _.entries.deinit();
        _.total_size = 0;
    }

    /// Total count of all items including multiplicities.
    pub fn size(): usize {
        return _.total_size;
    }

    /// Number of distinct items in the multiset.
    pub fn dimension(): usize {
        return _.entries.items.len;
    }

    /// Returns true if the multiset is empty.
    pub fn isEmpty(): bool {
        return _.total_size == 0;
    }

    fn findIndex(item: K): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.key_eq(_.entries.items[i].item, item)) return i;
        }
        return null;
    }

    /// Returns true if `item` has multiplicity > 0.
    pub fn has(item: K): bool {
        return _.findIndex(item) != null;
    }

    /// Return multiplicity of `item` (0 if absent).
    pub fn get(item: K): usize {
        if (idx := _.findIndex(item)) {
            return _.entries.items[idx].count;
        }
        return 0;
    }

    /// Alias for `get` matching mnemonist's `multiplicity`.
    pub fn multiplicity(item: K): usize {
        return _.get(item);
    }

    /// Increment multiplicity of `item` by `count` (default 1).
    pub fn add(*_, item: K, count: usize = 1)! {
        if (count == 0) return;
        if (idx := _.findIndex(item)) {
            _.entries.items[idx].count += count;
            _.total_size += count;
            return;
        }
        try _.entries.push(MultiSetEntry<K>{
            item: item,
            count: count,
        });
        _.total_size += count;
    }

    /// Set exact multiplicity of `item` (deletes if `count == 0`).
    pub fn set(*_, item: K, count: usize)! {
        if (count == 0) {
            * = _.delete(item);
            return;
        }
        if (idx := _.findIndex(item)) {
            const old = _.entries.items[idx].count;
            _.entries.items[idx].count = count;
            _.total_size = _.total_size - old + count;
            return;
        }
        try _.entries.push(MultiSetEntry<K>{
            item: item,
            count: count,
        });
        _.total_size += count;
    }

    /// Decrement multiplicity of `item` by `count` (removes entry if reaching 0).
    pub fn remove(*_, item: K, count: usize = 1): bool {
        if (count == 0) return false;
        if (idx := _.findIndex(item)) {
            const cur = _.entries.items[idx].count;
            if (count >= cur) {
                _.total_size -= cur;
                * = _.entries.swapRemove(idx);
            } else {
                _.entries.items[idx].count = cur - count;
                _.total_size -= count;
            }
            return true;
        }
        return false;
    }

    /// Completely delete `item` regardless of multiplicity.
    pub fn delete(*_, item: K): bool {
        if (idx := _.findIndex(item)) {
            _.total_size -= _.entries.items[idx].count;
            * = _.entries.swapRemove(idx);
            return true;
        }
        return false;
    }

    /// Clear all items retaining capacity.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.total_size = 0;
    }

    /// Return the `k` most frequent entries sorted descending by count.
    pub fn top(allocator: std.mem.Allocator, k: usize): ([]MultiSetEntry<K>)! {
        const n = _.entries.items.len;
        if (k == 0 || n == 0) return try unsafe { allocator.alloc(MultiSetEntry(K), 0) };
        let copy = try unsafe { allocator.alloc(MultiSetEntry(K), n) };
        defer { unsafe { allocator.free(copy); } }
        @memcpy(copy, _.entries.items);

        // Sort descending by count (insertion sort for simplicity & stability)
        let i: usize = 1;
        while (i < n) : (i += 1) {
            const cur = copy[i];
            let j = i;
            while (j > 0 && copy[j - 1].count < cur.count) : (j -= 1) {
                copy[j] = copy[j - 1];
            }
            copy[j] = cur;
        }
        const limit = if (k < n) k else n;
        let out = try unsafe { allocator.alloc(MultiSetEntry(K), limit) };
        @memcpy(out, copy[0..limit]);
        return out;
    }

    /// Return true if this multiset is a sub-bag of `other` (for all x: self[x] <= other[x]).
    pub fn isSubset(other: MultiSet<K>): bool {
        if (_.total_size > other.total_size || _.entries.items.len > other.entries.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.count > other.get(e.item)) return false;
        }
        return true;
    }

    /// Return true if this multiset is a super-bag of `other`.
    pub fn isSuperset(other: MultiSet<K>): bool {
        return other.isSubset(_);
    }

    /// Read-only view of all `(item, count)` entries.
    pub fn asEntries(): []const MultiSetEntry<K> {
        return _.entries.items;
    }
}

/// Fast O(1) String-keyed MultiSet backed by `ManagedStringMap<usize>`.
pub struct StringMultiSet {
    map: ManagedStringMap<usize> = ManagedStringMap<usize>.init(std.heap.page_allocator),
    total_size: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): StringMultiSet {
        return StringMultiSet{
            map: ManagedStringMap<usize>.init(allocator),
            total_size: 0,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit();
        _.total_size = 0;
    }

    pub fn size(): usize {
        return _.total_size;
    }

    pub fn dimension(): usize {
        return _.map.count();
    }

    pub fn has(item: []const u8): bool {
        return _.map.contains(item);
    }

    pub fn get(item: []const u8): usize {
        return _.map.get(item) ?? 0;
    }

    pub fn add(*_, item: []const u8, count: usize = 1)! {
        if (count == 0) return;
        const cur = _.map.get(item) ?? 0;
        try _.map.put(item, cur + count);
        _.total_size += count;
    }

    pub fn remove(*_, item: []const u8, count: usize = 1): bool {
        if (count == 0) return false;
        if (cur := _.map.get(item)) {
            if (count >= cur) {
                _.total_size -= cur;
                * = _.map.remove(item);
            } else {
                _.map.put(item, cur - count) catch return false;
                _.total_size -= count;
            }
            return true;
        }
        return false;
    }

    pub fn delete(*_, item: []const u8): bool {
        if (cur := _.map.get(item)) {
            _.total_size -= cur;
            * = _.map.remove(item);
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
        _.total_size = 0;
    }
}

// ============================================================================
// 3. SetOps (set.js) — Algebraic Set Operations & Similarity Indices
// ============================================================================

/// Lightweight StringSet wrapper for algebraic set operations in `SetOps`.
pub struct StringSet {
    map: ManagedStringMap<u8> = ManagedStringMap<u8>.init(std.heap.page_allocator),
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): StringSet {
        return StringSet{ map: ManagedStringMap<u8>.init(allocator), allocator: allocator };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, items: []const []const u8): StringSet! {
        let s = StringSet.init(allocator);
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            try s.add(items[i]);
        }
        return s;
    }

    pub fn deinit(*_) {
        _.map.deinit();
    }

    pub fn size(): usize {
        return _.map.count();
    }

    pub fn isEmpty(): bool {
        return _.map.count() == 0;
    }

    pub fn has(item: []const u8): bool {
        return _.map.contains(item);
    }

    pub fn add(*_, item: []const u8)! {
        try _.map.put(item, 1);
    }

    pub fn delete(*_, item: []const u8): bool {
        return _.map.remove(item);
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
    }

    pub fn toSlice(allocator: std.mem.Allocator): ([][]const u8)! {
        let out = try unsafe { allocator.alloc([]const u8, _.map.count()) };
        let i: usize = 0;
        let slot: usize = 0;
        while (slot < _.map.slotCount()) : (slot += 1) {
            if (_.map.isOccupied(slot)) {
                out[i] = _.map.keyAt(slot);
                i += 1;
            }
        }
        return out;
    }
}

/// Static namespace providing all algebraic set operations from mnemonist `set.js`.
pub static struct SetOps {
    /// Add all elements of `src` into `target` in-place.
    pub fn addAll(target: *StringSet, src: StringSet)! {
        let slot: usize = 0;
        while (slot < src.map.slotCount()) : (slot += 1) {
            if (src.map.isOccupied(slot)) {
                try target.add(src.map.keyAt(slot));
            }
        }
    }

    /// Return a new StringSet containing `A ∪ B`.
    pub fn unionSets(allocator: std.mem.Allocator, a: StringSet, b: StringSet): StringSet! {
        let out = StringSet.init(allocator);
        try SetOps.addAll(*out, a);
        try SetOps.addAll(*out, b);
        return out;
    }

    /// Return a new StringSet containing `A ∩ B`.
    pub fn intersection(allocator: std.mem.Allocator, a: StringSet, b: StringSet): StringSet! {
        let out = StringSet.init(allocator);
        if (a.size() <= b.size()) {
            let slot: usize = 0;
            while (slot < a.map.slotCount()) : (slot += 1) {
                if (a.map.isOccupied(slot)) {
                    const k = a.map.keyAt(slot);
                    if (b.has(k)) try out.add(k);
                }
            }
        } else {
            let slot: usize = 0;
            while (slot < b.map.slotCount()) : (slot += 1) {
                if (b.map.isOccupied(slot)) {
                    const k = b.map.keyAt(slot);
                    if (a.has(k)) try out.add(k);
                }
            }
        }
        return out;
    }

    /// Return a new StringSet containing `A \ B` (elements in A not in B).
    pub fn difference(allocator: std.mem.Allocator, a: StringSet, b: StringSet): StringSet! {
        let out = StringSet.init(allocator);
        let slot: usize = 0;
        while (slot < a.map.slotCount()) : (slot += 1) {
            if (a.map.isOccupied(slot)) {
                const k = a.map.keyAt(slot);
                if (!b.has(k)) try out.add(k);
            }
        }
        return out;
    }

    /// Return a new StringSet containing `A △ B` (symmetric difference).
    pub fn symmetricDifference(allocator: std.mem.Allocator, a: StringSet, b: StringSet): StringSet! {
        let out = StringSet.init(allocator);
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const k = a.map.keyAt(slot_a);
                if (!b.has(k)) try out.add(k);
            }
        }
        let slot_b: usize = 0;
        while (slot_b < b.map.slotCount()) : (slot_b += 1) {
            if (b.map.isOccupied(slot_b)) {
                const k = b.map.keyAt(slot_b);
                if (!a.has(k)) try out.add(k);
            }
        }
        return out;
    }

    /// Return true if `a ⊆ b`.
    pub fn isSubset(a: StringSet, b: StringSet): bool {
        if (a.size() > b.size()) return false;
        let slot: usize = 0;
        while (slot < a.map.slotCount()) : (slot += 1) {
            if (a.map.isOccupied(slot)) {
                if (!b.has(a.map.keyAt(slot))) return false;
            }
        }
        return true;
    }

    /// Return true if `a ⊇ b`.
    pub fn isSuperset(a: StringSet, b: StringSet): bool {
        return SetOps.isSubset(b, a);
    }

    /// Return true if `a ∩ b = ∅`.
    pub fn isDisjoint(a: StringSet, b: StringSet): bool {
        return SetOps.intersectionSize(a, b) == 0;
    }

    /// Return `|A ∩ B|` without allocating.
    pub fn intersectionSize(a: StringSet, b: StringSet): usize {
        let count: usize = 0;
        if (a.size() <= b.size()) {
            let slot: usize = 0;
            while (slot < a.map.slotCount()) : (slot += 1) {
                if (a.map.isOccupied(slot)) {
                    if (b.has(a.map.keyAt(slot))) count += 1;
                }
            }
        } else {
            let slot: usize = 0;
            while (slot < b.map.slotCount()) : (slot += 1) {
                if (b.map.isOccupied(slot)) {
                    if (a.has(b.map.keyAt(slot))) count += 1;
                }
            }
        }
        return count;
    }

    /// Return `|A ∪ B|` without allocating.
    pub fn unionSize(a: StringSet, b: StringSet): usize {
        const inter = SetOps.intersectionSize(a, b);
        return a.size() + b.size() - inter;
    }

    /// Jaccard similarity coefficient `|A ∩ B| / |A ∪ B|` (1.0 if both empty).
    pub fn jaccard(a: StringSet, b: StringSet): f64 {
        const u = SetOps.unionSize(a, b);
        if (u == 0) return 1.0;
        const inter = SetOps.intersectionSize(a, b);
        return @as(f64, @floatFromInt(inter)) / @as(f64, @floatFromInt(u));
    }

    /// Szymkiewicz-Simpson overlap coefficient `|A ∩ B| / min(|A|, |B|)`.
    pub fn overlap(a: StringSet, b: StringSet): f64 {
        const min_sz = if (a.size() < b.size()) a.size() else b.size();
        if (min_sz == 0) return 0.0;
        const inter = SetOps.intersectionSize(a, b);
        return @as(f64, @floatFromInt(inter)) / @as(f64, @floatFromInt(min_sz));
    }

    /// Sørensen-Dice coefficient `2 * |A ∩ B| / (|A| + |B|)`.
    pub fn dice(a: StringSet, b: StringSet): f64 {
        const denom = a.size() + b.size();
        if (denom == 0) return 1.0;
        const inter = SetOps.intersectionSize(a, b);
        return (2.0 * @as(f64, @floatFromInt(inter))) / @as(f64, @floatFromInt(denom));
    }

    /// Binary cosine similarity `|A ∩ B| / sqrt(|A| * |B|)`.
    pub fn cosine(a: StringSet, b: StringSet): f64 {
        if (a.size() == 0 || b.size() == 0) return 0.0;
        const inter = SetOps.intersectionSize(a, b);
        const prod = @as(f64, @floatFromInt(a.size())) * @as(f64, @floatFromInt(b.size()));
        return @as(f64, @floatFromInt(inter)) / @sqrt(prod);
    }
}

// Mnemonist 0.40.8 — IntSet, IntSetOps, OrderedSet, OrderedMap & MultiSetOps
// Extended algebraic set operations, sorted compact collections, and bag metrics.

const std = @import("std");
import { ManagedAutoMap, ManagedVec } from "cap:col";
import { StringMultiSet } from "./multisets.cp";

// ============================================================================
// 1. IntSet & IntSetOps — O(1) u64 Hash Set & Algebraic Set Operations
// ============================================================================

/// High-speed O(1) unsigned 64-bit integer hash set.
pub struct IntSet {
    map: ManagedAutoMap<u64, u8> = ManagedAutoMap<u64, u8>.init(std.heap.page_allocator),
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator): IntSet {
        return IntSet{ map: ManagedAutoMap<u64, u8>.init(allocator), allocator: allocator };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, items: []const u64): IntSet! {
        let s = IntSet.init(allocator);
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

    pub fn has(item: u64): bool {
        return _.map.contains(item);
    }

    pub fn add(*_, item: u64)! {
        try _.map.put(item, 1);
    }

    pub fn delete(*_, item: u64): bool {
        return _.map.remove(item);
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
    }

    pub fn toSlice(allocator: std.mem.Allocator): ([]u64)! {
        let out = try unsafe { allocator.alloc(u64, _.map.count()) };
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

/// Pair of u64 elements returned by `IntSetOps.cartesianProduct`.
pub struct IntPair {
    first: u64,
    second: u64,
}

/// Algebraic set operations and similarity indices over `IntSet`.
pub static struct IntSetOps {
    pub fn addAll(target: *IntSet, src: IntSet)! {
        let slot: usize = 0;
        while (slot < src.map.slotCount()) : (slot += 1) {
            if (src.map.isOccupied(slot)) {
                try target.add(src.map.keyAt(slot));
            }
        }
    }

    pub fn unionSets(allocator: std.mem.Allocator, a: IntSet, b: IntSet): IntSet! {
        let out = IntSet.init(allocator);
        try IntSetOps.addAll(*out, a);
        try IntSetOps.addAll(*out, b);
        return out;
    }

    pub fn intersection(allocator: std.mem.Allocator, a: IntSet, b: IntSet): IntSet! {
        let out = IntSet.init(allocator);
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

    pub fn difference(allocator: std.mem.Allocator, a: IntSet, b: IntSet): IntSet! {
        let out = IntSet.init(allocator);
        let slot: usize = 0;
        while (slot < a.map.slotCount()) : (slot += 1) {
            if (a.map.isOccupied(slot)) {
                const k = a.map.keyAt(slot);
                if (!b.has(k)) try out.add(k);
            }
        }
        return out;
    }

    pub fn symmetricDifference(allocator: std.mem.Allocator, a: IntSet, b: IntSet): IntSet! {
        let out = IntSet.init(allocator);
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

    pub fn isSubset(a: IntSet, b: IntSet): bool {
        if (a.size() > b.size()) return false;
        let slot: usize = 0;
        while (slot < a.map.slotCount()) : (slot += 1) {
            if (a.map.isOccupied(slot)) {
                if (!b.has(a.map.keyAt(slot))) return false;
            }
        }
        return true;
    }

    pub fn isSuperset(a: IntSet, b: IntSet): bool {
        return IntSetOps.isSubset(b, a);
    }

    pub fn isDisjoint(a: IntSet, b: IntSet): bool {
        return IntSetOps.intersectionSize(a, b) == 0;
    }

    pub fn intersectionSize(a: IntSet, b: IntSet): usize {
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

    pub fn unionSize(a: IntSet, b: IntSet): usize {
        return a.size() + b.size() - IntSetOps.intersectionSize(a, b);
    }

    pub fn jaccard(a: IntSet, b: IntSet): f64 {
        const u = IntSetOps.unionSize(a, b);
        if (u == 0) return 1.0;
        const inter = IntSetOps.intersectionSize(a, b);
        return @as(f64, @floatFromInt(inter)) / @as(f64, @floatFromInt(u));
    }

    pub fn overlap(a: IntSet, b: IntSet): f64 {
        const min_sz = if (a.size() < b.size()) a.size() else b.size();
        if (min_sz == 0) return 0.0;
        const inter = IntSetOps.intersectionSize(a, b);
        return @as(f64, @floatFromInt(inter)) / @as(f64, @floatFromInt(min_sz));
    }

    pub fn dice(a: IntSet, b: IntSet): f64 {
        const denom = a.size() + b.size();
        if (denom == 0) return 1.0;
        const inter = IntSetOps.intersectionSize(a, b);
        return (2.0 * @as(f64, @floatFromInt(inter))) / @as(f64, @floatFromInt(denom));
    }

    pub fn cosine(a: IntSet, b: IntSet): f64 {
        if (a.size() == 0 || b.size() == 0) return 0.0;
        const inter = IntSetOps.intersectionSize(a, b);
        const prod = @as(f64, @floatFromInt(a.size())) * @as(f64, @floatFromInt(b.size()));
        return @as(f64, @floatFromInt(inter)) / @sqrt(prod);
    }

    /// Compute the Cartesian product `A × B`.
    pub fn cartesianProduct(allocator: std.mem.Allocator, a: IntSet, b: IntSet): ([]IntPair)! {
        let out = try unsafe { allocator.alloc(IntPair, a.size() * b.size()) };
        let idx: usize = 0;
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const ka = a.map.keyAt(slot_a);
                let slot_b: usize = 0;
                while (slot_b < b.map.slotCount()) : (slot_b += 1) {
                    if (b.map.isOccupied(slot_b)) {
                        out[idx] = IntPair{ first: ka, second: b.map.keyAt(slot_b) };
                        idx += 1;
                    }
                }
            }
        }
        return out;
    }
}

// ============================================================================
// 2. OrderedSet<T> — Cache-Friendly Sorted-Array Set with Binary Search
// ============================================================================

/// Compact sorted-array OrderedSet<T> providing O(log N) `has`, `floor`, `ceil`,
/// `rank`, `select`, `range`, and O(N) sorted set union/intersection/difference.
pub struct OrderedSet<T> {
    items: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    cmp: fn(T, T) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator, cmp: fn(T, T) i32): OrderedSet<T> {
        return OrderedSet<T>{
            items: ManagedVec<T>.init(allocator),
            cmp: cmp,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn size(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    fn lowerBoundIdx(value: T): usize {
        let lo: usize = 0;
        let hi: usize = _.items.items.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.cmp(_.items.items[mid], value) < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    fn upperBoundIdx(value: T): usize {
        let lo: usize = 0;
        let hi: usize = _.items.items.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.cmp(_.items.items[mid], value) <= 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Check membership in O(log N).
    pub fn has(value: T): bool {
        const idx = _.lowerBoundIdx(value);
        return idx < _.items.items.len && _.cmp(_.items.items[idx], value) == 0;
    }

    /// Insert `value` maintaining sorted order. Returns true if newly added.
    pub fn add(*_, value: T): bool! {
        const idx = _.lowerBoundIdx(value);
        if (idx < _.items.items.len && _.cmp(_.items.items[idx], value) == 0) {
            return false;
        }
        try _.items.insert(idx, value);
        return true;
    }

    /// Delete `value` if present. Returns true if removed.
    pub fn delete(*_, value: T): bool {
        const idx = _.lowerBoundIdx(value);
        if (idx < _.items.items.len && _.cmp(_.items.items[idx], value) == 0) {
            * = _.items.orderedRemove(idx);
            return true;
        }
        return false;
    }

    /// Return smallest element in O(1), or null if empty.
    pub fn min(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    /// Return largest element in O(1), or null if empty.
    pub fn max(): T? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    /// Return greatest element `<= value`, or null if none.
    pub fn floor(value: T): T? {
        const ub = _.upperBoundIdx(value);
        if (ub == 0) return null;
        return _.items.items[ub - 1];
    }

    /// Return smallest element `>= value`, or null if none.
    pub fn ceil(value: T): T? {
        const lb = _.lowerBoundIdx(value);
        if (lb >= _.items.items.len) return null;
        return _.items.items[lb];
    }

    /// Return number of elements strictly less than `value` in O(log N).
    pub fn rank(value: T): usize {
        return _.lowerBoundIdx(value);
    }

    /// Return the `index`-th smallest element (0-based) in O(1).
    pub fn select(index: usize): T? {
        if (index >= _.items.items.len) return null;
        return _.items.items[index];
    }

    /// Return a zero-copy slice of all elements in `[low, high]`.
    pub fn rangeSlice(low: T, high: T): []const T {
        if (_.cmp(low, high) > 0) return [];
        const lo = _.lowerBoundIdx(low);
        const hi = _.upperBoundIdx(high);
        if (lo >= hi) return [];
        return _.items.items[lo..hi];
    }

    /// Return a read-only sorted slice of all elements.
    pub fn asSlice(): []const T {
        return _.items.items;
    }

    /// Clear all elements retaining capacity.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    /// Linear-time O(N + M) union of two OrderedSets.
    pub fn unionWith(allocator: std.mem.Allocator, other: OrderedSet<T>): OrderedSet<T>! {
        let out = OrderedSet<T>.init(allocator, _.cmp);
        const a = _.items.items;
        const b = other.items.items;
        let i: usize = 0;
        let j: usize = 0;
        while (i < a.len && j < b.len) {
            const c = _.cmp(a[i], b[j]);
            if (c < 0) {
                try out.items.push(a[i]);
                i += 1;
            } else if (c > 0) {
                try out.items.push(b[j]);
                j += 1;
            } else {
                try out.items.push(a[i]);
                i += 1;
                j += 1;
            }
        }
        while (i < a.len) : (i += 1) try out.items.push(a[i]);
        while (j < b.len) : (j += 1) try out.items.push(b[j]);
        return out;
    }

    /// Linear-time O(N + M) intersection of two OrderedSets.
    pub fn intersectWith(allocator: std.mem.Allocator, other: OrderedSet<T>): OrderedSet<T>! {
        let out = OrderedSet<T>.init(allocator, _.cmp);
        const a = _.items.items;
        const b = other.items.items;
        let i: usize = 0;
        let j: usize = 0;
        while (i < a.len && j < b.len) {
            const c = _.cmp(a[i], b[j]);
            if (c < 0) {
                i += 1;
            } else if (c > 0) {
                j += 1;
            } else {
                try out.items.push(a[i]);
                i += 1;
                j += 1;
            }
        }
        return out;
    }

    /// Linear-time O(N + M) difference (`self \ other`).
    pub fn differenceWith(allocator: std.mem.Allocator, other: OrderedSet<T>): OrderedSet<T>! {
        let out = OrderedSet<T>.init(allocator, _.cmp);
        const a = _.items.items;
        const b = other.items.items;
        let i: usize = 0;
        let j: usize = 0;
        while (i < a.len && j < b.len) {
            const c = _.cmp(a[i], b[j]);
            if (c < 0) {
                try out.items.push(a[i]);
                i += 1;
            } else if (c > 0) {
                j += 1;
            } else {
                i += 1;
                j += 1;
            }
        }
        while (i < a.len) : (i += 1) try out.items.push(a[i]);
        return out;
    }
}

// ============================================================================
// 3. OrderedMap<K, V> — Cache-Friendly Sorted-Array Map with Range Queries
// ============================================================================

/// Key-value pair entry in `OrderedMap<K, V>`.
pub struct OrderedMapEntry<K, V> {
    key: K,
    value: V,
}

/// Compact sorted-array OrderedMap<K, V> with O(log N) binary-search lookup,
/// floor/ceil queries, and zero-copy range slices.
pub struct OrderedMap<K, V> {
    entries: ManagedVec<OrderedMapEntry<K, V> > = ManagedVec<OrderedMapEntry<K, V> >.init(std.heap.page_allocator),
    cmp: fn(K, K) i32,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    pub static fn init(allocator: std.mem.Allocator, cmp: fn(K, K) i32): OrderedMap<K, V> {
        return OrderedMap<K, V>{
            entries: ManagedVec<OrderedMapEntry<K, V> >.init(allocator),
            cmp: cmp,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn size(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn lowerBoundIdx(key: K): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.cmp(_.entries.items[mid].key, key) < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    fn upperBoundIdx(key: K): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            if (_.cmp(_.entries.items[mid].key, key) <= 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    pub fn has(key: K): bool {
        const idx = _.lowerBoundIdx(key);
        return idx < _.entries.items.len && _.cmp(_.entries.items[idx].key, key) == 0;
    }

    pub fn get(key: K): V? {
        const idx = _.lowerBoundIdx(key);
        if (idx < _.entries.items.len && _.cmp(_.entries.items[idx].key, key) == 0) {
            return _.entries.items[idx].value;
        }
        return null;
    }

    pub fn set(*_, key: K, value: V)! {
        const idx = _.lowerBoundIdx(key);
        if (idx < _.entries.items.len && _.cmp(_.entries.items[idx].key, key) == 0) {
            _.entries.items[idx].value = value;
            return;
        }
        try _.entries.insert(idx, OrderedMapEntry<K, V>{
            key: key,
            value: value,
        });
    }

    pub fn delete(*_, key: K): bool {
        const idx = _.lowerBoundIdx(key);
        if (idx < _.entries.items.len && _.cmp(_.entries.items[idx].key, key) == 0) {
            * = _.entries.orderedRemove(idx);
            return true;
        }
        return false;
    }

    pub fn minEntry(): OrderedMapEntry<K, V>? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[0];
    }

    pub fn maxEntry(): OrderedMapEntry<K, V>? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1];
    }

    pub fn floorEntry(key: K): OrderedMapEntry<K, V>? {
        const ub = _.upperBoundIdx(key);
        if (ub == 0) return null;
        return _.entries.items[ub - 1];
    }

    pub fn ceilEntry(key: K): OrderedMapEntry<K, V>? {
        const lb = _.lowerBoundIdx(key);
        if (lb >= _.entries.items.len) return null;
        return _.entries.items[lb];
    }

    pub fn rangeSlice(low: K, high: K): []const OrderedMapEntry<K, V> {
        if (_.cmp(low, high) > 0) return [];
        const lo = _.lowerBoundIdx(low);
        const hi = _.upperBoundIdx(high);
        if (lo >= hi) return [];
        return _.entries.items[lo..hi];
    }

    pub fn asEntries(): []const OrderedMapEntry<K, V> {
        return _.entries.items;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

// ============================================================================
// 4. MultiSetOps — Bag Algebra & Information-Theoretic Metrics on StringMultiSet
// ============================================================================

/// Algebraic multiset (bag) operations and similarity/entropy metrics on `StringMultiSet`.
pub static struct MultiSetOps {
    /// Bag union (maximum multiplicity per item: `max(a[x], b[x])`).
    pub fn unionBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): StringMultiSet! {
        let out = StringMultiSet.init(allocator);
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const k = a.map.keyAt(slot_a);
                const ca = a.map.valueAt(slot_a);
                const cb = b.get(k);
                try out.add(k, if (ca >= cb) ca else cb);
            }
        }
        let slot_b: usize = 0;
        while (slot_b < b.map.slotCount()) : (slot_b += 1) {
            if (b.map.isOccupied(slot_b)) {
                const k = b.map.keyAt(slot_b);
                if (!out.has(k)) {
                    try out.add(k, b.map.valueAt(slot_b));
                }
            }
        }
        return out;
    }

    /// Bag sum (additive multiplicity per item: `a[x] + b[x]`).
    pub fn sumBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): StringMultiSet! {
        let out = StringMultiSet.init(allocator);
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                try out.add(a.map.keyAt(slot_a), a.map.valueAt(slot_a));
            }
        }
        let slot_b: usize = 0;
        while (slot_b < b.map.slotCount()) : (slot_b += 1) {
            if (b.map.isOccupied(slot_b)) {
                try out.add(b.map.keyAt(slot_b), b.map.valueAt(slot_b));
            }
        }
        return out;
    }

    /// Bag intersection (minimum multiplicity per item: `min(a[x], b[x])`).
    pub fn intersectionBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): StringMultiSet! {
        let out = StringMultiSet.init(allocator);
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const k = a.map.keyAt(slot_a);
                const ca = a.map.valueAt(slot_a);
                const cb = b.get(k);
                if (cb > 0) {
                    try out.add(k, if (ca < cb) ca else cb);
                }
            }
        }
        return out;
    }

    /// Bag difference (`max(0, a[x] - b[x])`).
    pub fn differenceBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): StringMultiSet! {
        let out = StringMultiSet.init(allocator);
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const k = a.map.keyAt(slot_a);
                const ca = a.map.valueAt(slot_a);
                const cb = b.get(k);
                if (ca > cb) {
                    try out.add(k, ca - cb);
                }
            }
        }
        return out;
    }

    /// Weighted Jaccard (Ruzicka) similarity between two multisets: `sum(min) / sum(max)`.
    pub fn jaccardBag(a: StringMultiSet, b: StringMultiSet): f64 {
        let num: usize = 0;
        let den: usize = 0;
        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const k = a.map.keyAt(slot_a);
                const ca = a.map.valueAt(slot_a);
                const cb = b.get(k);
                num += if (ca < cb) ca else cb;
                den += if (ca > cb) ca else cb;
            }
        }
        let slot_b: usize = 0;
        while (slot_b < b.map.slotCount()) : (slot_b += 1) {
            if (b.map.isOccupied(slot_b)) {
                const k = b.map.keyAt(slot_b);
                if (!a.has(k)) {
                    den += b.map.valueAt(slot_b);
                }
            }
        }
        if (den == 0) return 1.0;
        return @as(f64, @floatFromInt(num)) / @as(f64, @floatFromInt(den));
    }

    /// Cosine similarity between two multisets treated as frequency vectors.
    pub fn cosineBag(a: StringMultiSet, b: StringMultiSet): f64 {
        let dot: f64 = 0.0;
        let norm_a: f64 = 0.0;
        let norm_b: f64 = 0.0;

        let slot_a: usize = 0;
        while (slot_a < a.map.slotCount()) : (slot_a += 1) {
            if (a.map.isOccupied(slot_a)) {
                const fa: f64 = @floatFromInt(a.map.valueAt(slot_a));
                norm_a += fa * fa;
                const cb = b.get(a.map.keyAt(slot_a));
                if (cb > 0) {
                    dot += fa * @as(f64, @floatFromInt(cb));
                }
            }
        }
        let slot_b: usize = 0;
        while (slot_b < b.map.slotCount()) : (slot_b += 1) {
            if (b.map.isOccupied(slot_b)) {
                const fb: f64 = @floatFromInt(b.map.valueAt(slot_b));
                norm_b += fb * fb;
            }
        }
        if (norm_a == 0.0 || norm_b == 0.0) return 0.0;
        return dot / (@sqrt(norm_a) * @sqrt(norm_b));
    }

    /// Shannon entropy (in bits) of the empirical distribution represented by `ms`.
    pub fn shannonEntropy(ms: StringMultiSet): f64 {
        if (ms.size() == 0) return 0.0;
        const total_f: f64 = @floatFromInt(ms.size());
        let h: f64 = 0.0;
        let slot: usize = 0;
        while (slot < ms.map.slotCount()) : (slot += 1) {
            if (ms.map.isOccupied(slot)) {
                const c = ms.map.valueAt(slot);
                if (c > 0) {
                    const p = @as(f64, @floatFromInt(c)) / total_f;
                    h -= p * std.math.log2(p);
                }
            }
        }
        return h;
    }
}

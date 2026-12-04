// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Core `SwissHashMap<K, V>` implementation backed by SwissTable `RawTableInner`
// migrated 1:1 from hashbrown 0.14.5 (`src/map.rs`).

import { Global, TryReserveError } from "./macros.cp";
import { EMPTY, DELETED, GROUP_WIDTH, h2, isFull } from "./raw_bitmask.cp";
import {
    TableLayout,
    Fallibility,
    InsertSlot,
    FindOrInsertResult,
    AllocationInfo,
    capacityToBuckets,
} from "./raw_layout.cp";
import { RawTableInner, ReserveOutcome, TableMetrics } from "./raw_inner.cp";
import { RawSlot } from "./raw_table.cp";
import { DefaultHashBuilder } from "./hasher.cp";
import {
    MapEntryPair,
    OccupiedError,
    TryInsertResult,
    MapIter,
    MapIterMut,
    MapIntoIter,
    Keys,
    IntoKeys,
    Values,
    ValuesMut,
    IntoValues,
    MapDrain,
    MapExtractIf,
} from "./map_iter.cp";

/// Compile-time feature flag: enables `HashMap` APIs.
pub const FEATURE_AHASH: bool = true;

/// A hash map implemented with quadratic probing and SIMD/SWAR control-byte lookup.
///
/// Mirrors `hashbrown::HashMap<K, V, S = DefaultHashBuilder, A = Global>`.
/// Uses a SwissTable `RawTableInner` for O(1) amortized lookups, insertions,
/// removals, automatic 7/8 load-factor growth, and in-place tombstone rehashing.
pub struct SwissHashMap<K, V> {
    /// Hash builder instance (`DefaultHashBuilder`).
    pub hash_builder: DefaultHashBuilder,
    /// SwissTable control-byte core.
    pub table: RawTableInner,
    /// Parallel bucket payload storage holding `MapEntryPair<K, V>`.
    pub slots: Vec<RawSlot<MapEntryPair<K, V> > >,
    /// Key hash function used for computing 64-bit hashes from `K`.
    pub key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
    /// Key equality function used for comparing two keys of type `K`.
    pub key_eq: fn (a: K, b: K) bool,
    /// Allocator instance (default `Global`).
    pub alloc: Global,

    /// Creates an empty `SwissHashMap<K, V>` with the given key hasher and equality function.
    ///
    /// Mirrors `HashMap::new`.
    pub static fn new(
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            0,
            DefaultHashBuilder.default(),
            Global.default(),
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` with at least the specified capacity.
    ///
    /// Mirrors `HashMap::with_capacity`.
    pub static fn withCapacity(
        cap: usize,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            cap,
            DefaultHashBuilder.default(),
            Global.default(),
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` using the given allocator.
    ///
    /// Mirrors `HashMap::new_in`.
    pub static fn newIn(
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            0,
            DefaultHashBuilder.default(),
            alloc,
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` with `cap` and allocator `alloc`.
    ///
    /// Mirrors `HashMap::with_capacity_in`.
    pub static fn withCapacityIn(
        cap: usize,
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            cap,
            DefaultHashBuilder.default(),
            alloc,
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` with a custom `DefaultHashBuilder`.
    ///
    /// Mirrors `HashMap::with_hasher`.
    pub static fn withHasher(
        hash_builder: DefaultHashBuilder,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            0,
            hash_builder,
            Global.default(),
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` with `cap` and a custom `DefaultHashBuilder`.
    ///
    /// Mirrors `HashMap::with_capacity_and_hasher`.
    pub static fn withCapacityAndHasher(
        cap: usize,
        hash_builder: DefaultHashBuilder,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        return SwissHashMap<K, V>.withCapacityAndHasherIn(
            cap,
            hash_builder,
            Global.default(),
            key_hasher,
            key_eq,
        );
    }

    /// Creates an empty `SwissHashMap<K, V>` with `cap`, `hash_builder`, and `alloc`.
    ///
    /// Mirrors `HashMap::with_capacity_and_hasher_in`.
    pub static fn withCapacityAndHasherIn(
        cap: usize,
        hash_builder: DefaultHashBuilder,
        alloc: Global,
        key_hasher: fn (builder: DefaultHashBuilder, key: K) u64,
        key_eq: fn (a: K, b: K) bool,
    ): SwissHashMap<K, V> {
        let layout = TableLayout.new(24, 8);
        let inner = RawTableInner.withCapacity(cap, layout);
        let num_buckets = inner.buckets();
        let slots: Vec<RawSlot<MapEntryPair<K, V> > > = [];
        let i: usize = 0;
        while (i < num_buckets) {
            slots.push(RawSlot<MapEntryPair<K, V> >.empty());
            i = i + 1;
        }
        return SwissHashMap<K, V> {
            hash_builder: hash_builder,
            table: inner,
            slots: slots,
            key_hasher: key_hasher,
            key_eq: key_eq,
            alloc: alloc,
        };
    }

    /// Returns a copy of the map's `DefaultHashBuilder`.
    ///
    /// Mirrors `HashMap::hasher`.
    pub fn hasher(): DefaultHashBuilder {
        return _.hash_builder;
    }

    /// Returns a copy of the map's allocator.
    ///
    /// Mirrors `HashMap::allocator`.
    pub fn allocator(): Global {
        return _.alloc;
    }

    /// Returns the number of elements the map can hold without reallocating.
    ///
    /// Mirrors `HashMap::capacity`.
    pub fn capacity(): usize {
        return _.table.capacity();
    }

    /// Returns the number of elements in the map.
    ///
    /// Mirrors `HashMap::len`.
    pub fn len(): usize {
        return _.table.len();
    }

    /// Returns `true` if the map contains no elements.
    ///
    /// Mirrors `HashMap::is_empty`.
    pub fn isEmpty(): bool {
        return _.table.isEmpty();
    }

    /// Returns the total byte size of the map's current backing allocation.
    ///
    /// Mirrors `HashMap::allocation_size`.
    pub fn allocationSize(): usize {
        return _.table.allocationSize();
    }

    /// Returns allocation layout metadata for the underlying SwissTable.
    pub fn allocationInfo(): AllocationInfo {
        return _.table.allocationInfo();
    }

    /// Returns occupancy metrics (buckets, items, tombstones, empty slots).
    pub fn metrics(): TableMetrics {
        return _.table.metrics();
    }

    /// Computes the 64-bit hash for `key` using the map's `hash_builder`.
    pub fn hashKey(key: K): u64 {
        return _.key_hasher(_.hash_builder, key);
    }

    /// Internal lookup returning the bucket index for `key` with precomputed `hash_val`,
    /// or `null` if not found.
    pub fn findBucketWithHash(hash_val: u64, key: K): usize? {
        if (_.table.isEmptySingleton()) {
            return null;
        }
        let tag = h2(hash_val);
        let seq = _.table.probeSeq(hash_val);
        let limit = _.table.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.table.bucket_mask;
                    if (_.table.ctrlByte(idx) == tag && _.slots[idx].occupied) {
                        if (pair := _.slots[idx].value) {
                            if (_.key_eq(pair.key, key)) {
                                return idx;
                            }
                        }
                    }
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return null;
            }
            seq.moveNext(_.table.bucket_mask);
            steps = steps + 1;
        }
        return null;
    }

    /// Internal lookup returning the bucket index for `key`, or `null`.
    pub fn findBucket(key: K): usize? {
        let h = _.hashKey(key);
        return _.findBucketWithHash(h, key);
    }

    /// Searches for `key` or finds an `InsertSlot` after reserving room for 1 item.
    pub fn findOrFindInsertSlot(*_, hash_val: u64, key: K): FindOrInsertResult {
        _.reserve(1);
        let tag = h2(hash_val);
        let seq = _.table.probeSeq(hash_val);
        let insert_found: bool = false;
        let insert_idx: usize = 0;
        let limit = _.table.buckets();
        let steps: usize = 0;

        while (steps <= limit) {
            let group = _.table.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.table.bucket_mask;
                    if (_.table.ctrlByte(idx) == tag && _.slots[idx].occupied) {
                        if (pair := _.slots[idx].value) {
                            if (_.key_eq(pair.key, key)) {
                                return FindOrInsertResult.ok(idx);
                            }
                        }
                    }
                }
            }
            if (!insert_found) {
                if (slot_idx := _.table.findInsertSlotInGroup(group, seq)) {
                    insert_found = true;
                    insert_idx = slot_idx;
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return FindOrInsertResult.err(InsertSlot.new(insert_idx));
            }
            seq.moveNext(_.table.bucket_mask);
            steps = steps + 1;
        }
        return FindOrInsertResult.err(InsertSlot.new(insert_idx));
    }

    /// Returns `true` if the map contains a value for the specified `key`.
    ///
    /// Mirrors `HashMap::contains_key`.
    pub fn containsKey(key: K): bool {
        if (idx := _.findBucket(key)) {
            let _i = idx;
            return true;
        }
        return false;
    }

    /// Returns the value corresponding to `key`, or `null` if absent.
    ///
    /// Mirrors `HashMap::get`.
    pub fn get(key: K): V? {
        if (idx := _.findBucket(key)) {
            if (pair := _.slots[idx].value) {
                return pair.value;
            }
        }
        return null;
    }

    /// Returns the key-value pair corresponding to `key`, or `null` if absent.
    ///
    /// Mirrors `HashMap::get_key_value`.
    pub fn getKeyValue(key: K): MapEntryPair<K, V>? {
        if (idx := _.findBucket(key)) {
            return _.slots[idx].value;
        }
        return null;
    }

    /// Returns the bucket index and value at `index` (internal helper for entry APIs).
    pub fn getPairAt(index: usize): MapEntryPair<K, V>? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        return _.slots[index].value;
    }

    /// Overwrites the pair at an already-occupied bucket `index`.
    pub fn setPairAt(*_, index: usize, pair: MapEntryPair<K, V>): MapEntryPair<K, V>? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        let old = _.slots[index].value;
        _.slots[index] = RawSlot<MapEntryPair<K, V> >.full(pair);
        return old;
    }

    /// Inserts a key-value pair into the map.
    ///
    /// If the map did not have this key present, `null` is returned.
    /// If the map did have this key present, the value is updated, and the old
    /// value is returned.
    ///
    /// Mirrors `HashMap::insert`.
    pub fn insert(*_, key: K, value: V): V? {
        let h = _.hashKey(key);
        let res = _.findOrFindInsertSlot(h, key);
        if (res.found) {
            if (old_pair := _.slots[res.index].value) {
                _.slots[res.index] = RawSlot<MapEntryPair<K, V> >.full(
                    MapEntryPair<K, V>.new(old_pair.key, value, h)
                );
                return old_pair.value;
            }
        }
        _.table.prepareInsertSlot(res.index, h);
        _.slots[res.index] = RawSlot<MapEntryPair<K, V> >.full(
            MapEntryPair<K, V>.new(key, value, h)
        );
        return null;
    }

    /// Inserts a key-value pair assuming the key is not already present.
    /// Returns the inserted `MapEntryPair<K, V>`.
    ///
    /// Mirrors `HashMap::insert_unique_unchecked`.
    pub fn insertUniqueUnchecked(*_, key: K, value: V): MapEntryPair<K, V> {
        _.reserve(1);
        let h = _.hashKey(key);
        let slot = _.table.findInsertSlot(h);
        _.table.prepareInsertSlot(slot.index, h);
        let pair = MapEntryPair<K, V>.new(key, value, h);
        _.slots[slot.index] = RawSlot<MapEntryPair<K, V> >.full(pair);
        return pair;
    }

    /// Tries to insert a key-value pair into the map, returning `TryInsertResult`:
    /// succeeds if the key was absent, or returns `OccupiedError` without modifying
    /// the map if the key already exists.
    ///
    /// Mirrors `HashMap::try_insert`.
    pub fn tryInsert(*_, key: K, value: V): TryInsertResult<K, V> {
        let h = _.hashKey(key);
        let res = _.findOrFindInsertSlot(h, key);
        if (res.found) {
            if (existing := _.slots[res.index].value) {
                return TryInsertResult<K, V>.alreadyOccupied(
                    OccupiedError<K, V>.new(existing, res.index, value)
                );
            }
        }
        _.table.prepareInsertSlot(res.index, h);
        _.slots[res.index] = RawSlot<MapEntryPair<K, V> >.full(
            MapEntryPair<K, V>.new(key, value, h)
        );
        return TryInsertResult<K, V>.inserted(value, res.index);
    }

    /// Removes a key from the map, returning the value at the key if it was previously in the map.
    ///
    /// Mirrors `HashMap::remove`.
    pub fn remove(*_, key: K): V? {
        if (pair := _.removeEntry(key)) {
            return pair.value;
        }
        return null;
    }

    /// Removes a key from the map, returning the stored `MapEntryPair<K, V>` if present.
    ///
    /// Mirrors `HashMap::remove_entry`.
    pub fn removeEntry(*_, key: K): MapEntryPair<K, V>? {
        if (idx := _.findBucket(key)) {
            return _.removeAt(idx);
        }
        return null;
    }

    /// Removes the entry at bucket `index` and returns its `MapEntryPair<K, V>`.
    pub fn removeAt(*_, index: usize): MapEntryPair<K, V>? {
        if (index >= _.slots.len || !_.table.isBucketFull(index)) {
            return null;
        }
        let old = _.slots[index].value;
        _.slots[index] = RawSlot<MapEntryPair<K, V> >.empty();
        _.table.erase(index);
        return old;
    }

    /// Clears the map, removing all key-value pairs while keeping allocated capacity.
    ///
    /// Mirrors `HashMap::clear`.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
    }

    /// Reserves capacity for at least `additional` more elements to be inserted.
    ///
    /// Mirrors `HashMap::reserve`.
    pub fn reserve(*_, additional: usize) {
        let _res = _.tryReserve(additional);
    }

    /// Tries to reserve capacity for at least `additional` more elements, returning
    /// `ReserveOutcome` on overflow or allocation error.
    ///
    /// Mirrors `HashMap::try_reserve`.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome {
        if (_.table.canInsertWithoutRehash(additional)) {
            return ReserveOutcome.success();
        }
        if (_.table.shouldRehashInPlace(additional)) {
            _.rehashInPlace();
            return ReserveOutcome.success();
        }
        if (target := _.table.targetBucketsFor(additional)) {
            return _.resizeToBuckets(target);
        }
        return ReserveOutcome.failure(TryReserveError.capacityOverflow());
    }

    /// Rehashes all entries in place to eliminate tombstones without reallocating.
    pub fn rehashInPlace(*_) {
        if (_.table.isEmptySingleton()) {
            return;
        }
        let num_buckets = _.table.buckets();
        let saved: Vec<MapEntryPair<K, V> > = [];
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (p := _.slots[i].value) {
                    saved.push(p);
                }
            }
            _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
            i = i + 1;
        }
        _.table.clearNoDrop();
        let j: usize = 0;
        while (j < saved.len) {
            let pair = saved[j];
            let slot = _.table.findInsertSlot(pair.cached_hash);
            _.table.prepareInsertSlot(slot.index, pair.cached_hash);
            _.slots[slot.index] = RawSlot<MapEntryPair<K, V> >.full(pair);
            j = j + 1;
        }
    }

    /// Resizes the map to `new_buckets` buckets, rehashing all entries using their
    /// cached hashes (recomputing if necessary).
    pub fn resizeToBuckets(*_, new_buckets: usize): ReserveOutcome {
        let new_inner = RawTableInner.newWithBuckets(new_buckets, _.table.layout);
        let new_slots: Vec<RawSlot<MapEntryPair<K, V> > > = [];
        let i: usize = 0;
        while (i < new_buckets) {
            new_slots.push(RawSlot<MapEntryPair<K, V> >.empty());
            i = i + 1;
        }

        let old_buckets = _.table.buckets();
        let j: usize = 0;
        while (j < old_buckets) {
            if (_.table.isBucketFull(j) && _.slots[j].occupied) {
                if (pair := _.slots[j].value) {
                    let slot = new_inner.findInsertSlot(pair.cached_hash);
                    new_inner.prepareInsertSlot(slot.index, pair.cached_hash);
                    new_slots[slot.index] = RawSlot<MapEntryPair<K, V> >.full(pair);
                }
            }
            j = j + 1;
        }

        _.table = new_inner;
        _.slots = new_slots;
        return ReserveOutcome.success();
    }

    /// Shrinks the capacity of the map as much as possible.
    ///
    /// Mirrors `HashMap::shrink_to_fit`.
    pub fn shrinkToFit(*_) {
        _.shrinkTo(0);
    }

    /// Shrinks the capacity of the map with a lower limit of `min_capacity`.
    ///
    /// Mirrors `HashMap::shrink_to`.
    pub fn shrinkTo(*_, min_capacity: usize) {
        let min_cap = if (min_capacity > _.table.items) { min_capacity } else { _.table.items };
        if (min_cap == 0) {
            _.table = RawTableInner.newEmpty(_.table.layout);
            _.slots = [];
            return;
        }
        if (target := capacityToBuckets(min_cap)) {
            if (target < _.table.buckets()) {
                let _res = _.resizeToBuckets(target);
            }
        }
    }

    /// Retains only the elements specified by the predicate `f(key, value)`.
    ///
    /// Mirrors `HashMap::retain`.
    pub fn retain(*_, f: fn (key: K, value: V) bool) {
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    if (!f(pair.key, pair.value)) {
                        _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
                        _.table.erase(i);
                    }
                }
            }
            i = i + 1;
        }
    }

    /// Looks up multiple distinct keys at once, returning a `Vec<V?>` of corresponding values.
    ///
    /// Mirrors `HashMap::get_many_mut`.
    pub fn getMany(keys_in: []K): Vec<V?> {
        let out: Vec<V?> = [];
        let i: usize = 0;
        while (i < keys_in.len) {
            out.push(_.get(keys_in[i]));
            i = i + 1;
        }
        return out;
    }

    /// Looks up multiple distinct keys at once, returning a `Vec<MapEntryPair<K, V>?>`.
    ///
    /// Mirrors `HashMap::get_many_key_value_mut`.
    pub fn getManyKeyValue(keys_in: []K): Vec<MapEntryPair<K, V>?> {
        let out: Vec<MapEntryPair<K, V>?> = [];
        let i: usize = 0;
        while (i < keys_in.len) {
            out.push(_.getKeyValue(keys_in[i]));
            i = i + 1;
        }
        return out;
    }

    /// Returns a `MapIter<K, V>` visiting all key-value pairs in arbitrary order.
    ///
    /// Mirrors `HashMap::iter`.
    pub fn iter(): MapIter<K, V> {
        let pairs: Vec<MapEntryPair<K, V> > = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    pairs.push(pair);
                }
            }
            i = i + 1;
        }
        return MapIter<K, V>.new(pairs);
    }

    /// Returns a `MapIterMut<K, V>` visiting all key-value pairs with bucket indices.
    ///
    /// Mirrors `HashMap::iter_mut`.
    pub fn iterMut(): MapIterMut<K, V> {
        let pairs: Vec<MapEntryPair<K, V> > = [];
        let indices: Vec<usize> = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    pairs.push(pair);
                    indices.push(i);
                }
            }
            i = i + 1;
        }
        return MapIterMut<K, V>.new(pairs, indices);
    }

    /// Returns an iterator visiting all keys in arbitrary order.
    ///
    /// Mirrors `HashMap::keys`.
    pub fn keys(): Keys<K, V> {
        return Keys<K, V>.new(_.iter());
    }

    /// Returns an iterator visiting all values in arbitrary order.
    ///
    /// Mirrors `HashMap::values`.
    pub fn values(): Values<K, V> {
        return Values<K, V>.new(_.iter());
    }

    /// Returns a mutable iterator visiting all values in arbitrary order.
    ///
    /// Mirrors `HashMap::values_mut`.
    pub fn valuesMut(): ValuesMut<K, V> {
        return ValuesMut<K, V>.new(_.iterMut());
    }

    /// Clears the map, returning all key-value pairs as a `MapDrain<K, V>` iterator
    /// while keeping the allocated memory for reuse.
    ///
    /// Mirrors `HashMap::drain`.
    pub fn drain(*_): MapDrain<K, V> {
        let pairs: Vec<MapEntryPair<K, V> > = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    pairs.push(pair);
                }
                _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
            }
            i = i + 1;
        }
        _.table.clearNoDrop();
        return MapDrain<K, V>.new(pairs);
    }

    /// Consumes all entries into an owning `MapIntoIter<K, V>`.
    ///
    /// Mirrors `HashMap::into_iter`.
    pub fn intoIter(*_): MapIntoIter<K, V> {
        let pairs: Vec<MapEntryPair<K, V> > = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    pairs.push(pair);
                }
                _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
            }
            i = i + 1;
        }
        _.table = RawTableInner.newEmpty(_.table.layout);
        _.slots = [];
        return MapIntoIter<K, V>.new(pairs);
    }

    /// Creates a consuming iterator visiting all keys in arbitrary order.
    ///
    /// Mirrors `HashMap::into_keys`.
    pub fn intoKeys(*_): IntoKeys<K, V> {
        return IntoKeys<K, V>.new(_.intoIter());
    }

    /// Creates a consuming iterator visiting all values in arbitrary order.
    ///
    /// Mirrors `HashMap::into_values`.
    pub fn intoValues(*_): IntoValues<K, V> {
        return IntoValues<K, V>.new(_.intoIter());
    }

    /// Creates an iterator which uses a predicate to determine if an element should
    /// be removed from the map and yielded.
    ///
    /// Mirrors `HashMap::extract_if`.
    pub fn extractIf(*_, pred: fn (key: K, value: V) bool): MapExtractIf<K, V> {
        let extracted: Vec<MapEntryPair<K, V> > = [];
        let num_buckets = _.table.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            if (_.table.isBucketFull(i) && _.slots[i].occupied) {
                if (pair := _.slots[i].value) {
                    if (pred(pair.key, pair.value)) {
                        extracted.push(pair);
                        _.slots[i] = RawSlot<MapEntryPair<K, V> >.empty();
                        _.table.erase(i);
                    }
                }
            }
            i = i + 1;
        }
        return MapExtractIf<K, V>.new(extracted);
    }

    /// Deep-clones this `SwissHashMap<K, V>`.
    ///
    /// Mirrors `Clone for HashMap`.
    pub fn cloneMap(): SwissHashMap<K, V> {
        let new_inner = _.table.cloneInner();
        let new_slots: Vec<RawSlot<MapEntryPair<K, V> > > = [];
        let i: usize = 0;
        while (i < _.slots.len) {
            let s = _.slots[i];
            if (s.occupied) {
                if (p := s.value) {
                    new_slots.push(RawSlot<MapEntryPair<K, V> >.full(p));
                } else {
                    new_slots.push(RawSlot<MapEntryPair<K, V> >.empty());
                }
            } else {
                new_slots.push(RawSlot<MapEntryPair<K, V> >.empty());
            }
            i = i + 1;
        }
        return SwissHashMap<K, V> {
            hash_builder: _.hash_builder,
            table: new_inner,
            slots: new_slots,
            key_hasher: _.key_hasher,
            key_eq: _.key_eq,
            alloc: _.alloc,
        };
    }

    /// Overwrites this map with all entries cloned from `source`.
    ///
    /// Mirrors `Clone::clone_from for HashMap`.
    pub fn cloneFrom(*_, source: SwissHashMap<K, V>) {
        _.clear();
        _.reserve(source.len());
        let it = source.iter();
        while (true) {
            if (pair := it.next()) {
                let _old = _.insert(pair.key, pair.value);
            } else {
                break;
            }
        }
    }

    /// Checks structural equality with `other` using `val_eq` to compare values.
    ///
    /// Mirrors `PartialEq for HashMap`.
    pub fn eqMap(other: SwissHashMap<K, V>, val_eq: fn (a: V, b: V) bool): bool {
        if (_.len() != other.len()) {
            return false;
        }
        let it = _.iter();
        while (true) {
            if (pair := it.next()) {
                if (other_val := other.get(pair.key)) {
                    if (!val_eq(pair.value, other_val)) {
                        return false;
                    }
                } else {
                    return false;
                }
            } else {
                break;
            }
        }
        return true;
    }

    /// Inserts all entries from a slice of `MapEntryPair<K, V>`.
    ///
    /// Mirrors `Extend for HashMap`.
    pub fn extendFromPairs(*_, pairs: []MapEntryPair<K, V>) {
        _.reserve(pairs.len);
        let i: usize = 0;
        while (i < pairs.len) {
            let p = pairs[i];
            let _old = _.insert(p.key, p.value);
            i = i + 1;
        }
    }
}

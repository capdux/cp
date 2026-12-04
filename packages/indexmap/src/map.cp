// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Complete `IndexMap<K, V, S>` implementation ported 1:1 from Rust
// `indexmap-2.14.2/src/map.rs`.

import { Vec } from "cap:collections";
import {
    BinarySearchResult,
    Bucket,
    BuildHasherDefault,
    CmpOrdering,
    FullEntry,
    GetDisjointMutError,
    HashValue,
    IndexRange,
    InsertFullResult,
    KeyValuePair,
    RandomState,
    RangeSpec,
    TryReserveError,
    simplifyRange,
    trySimplifyRange,
    validateDisjointIndices,
} from "./util.cp";
import { Core } from "./inner_core.cp";
import {
    Entry,
    IndexedEntry,
    OccupiedEntry,
    VacantEntry,
} from "./inner_entry.cp";
import {
    MapDisjointResult,
    MapSlice,
    MapSliceMut,
} from "./map_slice.cp";
import {
    MapDrain,
    MapExtractIf,
    MapIntoIter,
    MapIntoKeys,
    MapIntoValues,
    MapIter,
    MapIterMut,
    MapIterMut2,
    MapKeys,
    MapSplice,
    MapValues,
    MapValuesMut,
} from "./map_iter.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Result of `IndexMap::insertBefore`: `(index, old_value?)`.
@[Clone, Debug]
pub struct InsertBeforeResult<V> {
    /// Dense index where the entry now resides.
    pub index: usize,
    /// Previous value if the key was already present.
    pub previous: V?,

    /// Construct an `InsertBeforeResult`.
    pub static fn new(index: usize, previous: V?): InsertBeforeResult<V> {
        return InsertBeforeResult<V>{ index: index, previous: previous };
    }
}

/// Result of `IndexMap::getDisjointMut`: either an array of values or `GetDisjointMutError`.
@[Clone, Debug]
pub struct DisjointValuesResult<V> {
    /// Error if any requested key was duplicated or index was out of bounds.
    pub err: GetDisjointMutError?,
    /// Optional values corresponding to each queried key (`null` if key not found).
    pub values: Vec<V?>,

    /// Construct a successful `DisjointValuesResult`.
    pub static fn ok(values: Vec<V?>): DisjointValuesResult<V> {
        return DisjointValuesResult<V>{ err: null, values: values };
    }

    /// Construct an error `DisjointValuesResult`.
    pub static fn fromErr(e: GetDisjointMutError): DisjointValuesResult<V> {
        return DisjointValuesResult<V>{
            err: e,
            values: Vec<V?>.new(),
        };
    }

    /// Return `true` if no error occurred.
    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// A hash table where the iteration order of the key-value pairs is independent
/// of the hash values of the keys.
///
/// Mirrors `indexmap::IndexMap<K, V, S>` (`src/map.rs`).
///
/// The interface is closely compatible with Rust's `HashMap`, with additional
/// features including deterministic insertion-order iteration, O(1) positional
/// indexing, `swap_remove` vs `shift_remove`, sorting, binary search, slicing,
/// and the `Entry` / `IndexedEntry` / `RawEntryApiV1` / `MutableKeys` APIs.
@[Clone, Debug]
pub struct IndexMap<K, V, S> {
    /// Dense bucket storage + open-addressing hash index table.
    pub core: Core<K, V>,
    /// Keyed hasher builder state (`RandomState`, `BuildHasherDefault`, etc.).
    pub hash_builder: S,
    /// Key hash function `(S, K) -> u64`.
    pub hash_fn: fn(S, K): u64,
    /// Key equality comparator `(K, K) -> bool`.
    pub eq_fn: fn(K, K): bool,

    // ========================================================================
    // Construction (mirrors `IndexMap::new`, `with_capacity`, `with_hasher`,
    // `with_capacity_and_hasher`)
    // ========================================================================

    /// Create a new empty `IndexMap` with the given hasher builder, hash function,
    /// and equality comparator (mirrors `IndexMap::with_hasher`).
    pub static fn withHasher(
        hash_builder: S,
        hash_fn: fn(S, K): u64,
        eq_fn: fn(K, K): bool
    ): IndexMap<K, V, S> {
        return IndexMap<K, V, S>{
            core: Core<K, V>.new(),
            hash_builder: hash_builder,
            hash_fn: hash_fn,
            eq_fn: eq_fn,
        };
    }

    /// Create a new empty `IndexMap` with preallocated capacity `n` and explicit hasher
    /// (mirrors `IndexMap::with_capacity_and_hasher`).
    pub static fn withCapacityAndHasher(
        n: usize,
        hash_builder: S,
        hash_fn: fn(S, K): u64,
        eq_fn: fn(K, K): bool
    ): IndexMap<K, V, S> {
        return IndexMap<K, V, S>{
            core: Core<K, V>.withCapacity(n),
            hash_builder: hash_builder,
            hash_fn: hash_fn,
            eq_fn: eq_fn,
        };
    }

    /// Compute the `HashValue` of `key` using this map's `hash_builder`.
    pub fn hashKey(key: K): HashValue {
        return HashValue.fromU64(_.hash_fn(_.hash_builder, key));
    }

    /// Return a copy/reference to the map's `BuildHasher` (mirrors `IndexMap::hasher`).
    pub fn hasher(): S {
        return _.hash_builder;
    }

    // ========================================================================
    // Capacity & Memory Management
    // ========================================================================

    /// Return the number of key-value pairs in the map (mirrors `IndexMap::len`).
    pub fn len(): usize {
        return _.core.len();
    }

    /// Return `true` if the map contains no elements (mirrors `IndexMap::is_empty`).
    pub fn isEmpty(): bool {
        return _.core.isEmpty();
    }

    /// Return the number of elements the map can hold without reallocating
    /// (mirrors `IndexMap::capacity`).
    pub fn capacity(): usize {
        return _.core.capacity();
    }

    /// Remove all key-value pairs in the map while preserving its capacity
    /// (mirrors `IndexMap::clear`).
    pub fn clear(*_) {
        _.core.clear();
    }

    /// Shorten the map, keeping the first `keep_len` elements and dropping the rest
    /// (mirrors `IndexMap::truncate`).
    pub fn truncate(*_, keep_len: usize) {
        _.core.truncate(keep_len);
    }

    /// Reserve capacity for at least `additional` more key-value pairs
    /// (mirrors `IndexMap::reserve`).
    pub fn reserve(*_, additional: usize) {
        _.core.reserve(additional);
    }

    /// Reserve exact capacity for `additional` more key-value pairs
    /// (mirrors `IndexMap::reserve_exact`).
    pub fn reserveExact(*_, additional: usize) {
        _.core.reserveExact(additional);
    }

    /// Try to reserve capacity for at least `additional` more key-value pairs
    /// (mirrors `IndexMap::try_reserve`).
    pub fn tryReserve(*_, additional: usize): TryReserveError? {
        return _.core.tryReserve(additional);
    }

    /// Try to reserve exact capacity for `additional` more key-value pairs
    /// (mirrors `IndexMap::try_reserve_exact`).
    pub fn tryReserveExact(*_, additional: usize): TryReserveError? {
        return _.core.tryReserveExact(additional);
    }

    /// Shrink the capacity of the map as much as possible (mirrors `IndexMap::shrink_to_fit`).
    pub fn shrinkToFit(*_) {
        _.core.shrinkToFit();
    }

    /// Shrink the capacity of the map with a lower limit (mirrors `IndexMap::shrink_to`).
    pub fn shrinkTo(*_, min_capacity: usize) {
        _.core.shrinkTo(min_capacity);
    }

    /// Split the collection into two at the given index `at` (mirrors `IndexMap::split_off`).
    pub fn splitOff(*_, at: usize): IndexMap<K, V, S> {
        let right_core = _.core.splitOff(at);
        return IndexMap<K, V, S>{
            core: right_core,
            hash_builder: _.hash_builder,
            hash_fn: _.hash_fn,
            eq_fn: _.eq_fn,
        };
    }

    // ========================================================================
    // Insertion & Entry API
    // ========================================================================

    /// Insert a key-value pair in the map.
    ///
    /// If an equivalent key already exists, its value is updated in place without
    /// changing its position and the old value is returned. Otherwise the pair is
    /// appended to the end and `null` is returned (mirrors `IndexMap::insert`).
    pub fn insert(*_, key: K, value: V): V? {
        return _.insertFull(key, value).previous;
    }

    /// Insert a key-value pair and return `(index, old_value?)` (mirrors `IndexMap::insert_full`).
    pub fn insertFull(*_, key: K, value: V): InsertFullResult<V> {
        let h = _.hashKey(key);
        return _.core.insertFull(h, key, value, _.eq_fn);
    }

    /// Insert a key-value pair in its sorted position according to `cmp_k(existing_key, new_key)`
    /// (mirrors `IndexMap::insert_sorted`).
    pub fn insertSorted(*_, key: K, value: V, cmp_k: fn(K, K): CmpOrdering): InsertFullResult<V> {
        let slice = _.asSlice();
        let search = slice.binarySearchKeys(key, cmp_k);
        if (search.found) {
            let b = _.core.entries.get(search.index);
            let old = b.value;
            _.core.entries.set(search.index, Bucket<K, V>.new(b.hash, b.key, value));
            return InsertFullResult<V>.new(search.index, old);
        }
        let h = _.hashKey(key);
        let prev = _.core.shiftInsert(search.index, h, key, value, _.eq_fn);
        return InsertFullResult<V>.new(search.index, prev);
    }

    /// Insert a key-value pair in its sorted position using `cmp_pair(a_k, a_v, b_k, b_v)`
    /// (mirrors `IndexMap::insert_sorted_by`).
    pub fn insertSortedBy(*_, key: K, value: V, cmp_pair: fn(K, V, K, V): CmpOrdering): InsertFullResult<V> {
        let h = _.hashKey(key);
        let probe = _.core.probeByHash(h, key, _.eq_fn);
        if (probe.found) {
            let b = _.core.entries.get(probe.entry_index);
            let old = b.value;
            _.core.entries.set(probe.entry_index, Bucket<K, V>.new(b.hash, b.key, value));
            return InsertFullResult<V>.new(probe.entry_index, old);
        }
        let lo: usize = 0;
        let hi: usize = _.core.len();
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let mb = _.core.entries.get(mid);
            let ord = cmp_pair(mb.key, mb.value, key, value);
            if (ord == CmpOrdering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        _.core.shiftInsertUnique(lo, h, key, value);
        return InsertFullResult<V>.new(lo, null);
    }

    /// Insert a key-value pair at a specific index `idx`, shifting existing entries right.
    /// If the key already exists, updates its value and moves it to `idx`
    /// (mirrors `IndexMap::shift_insert`).
    pub fn shiftInsert(*_, idx: usize, key: K, value: V): V? {
        let h = _.hashKey(key);
        return _.core.shiftInsert(idx, h, key, value, _.eq_fn);
    }

    /// Insert a key-value pair before the entry at `idx` (mirrors `IndexMap::insert_before`).
    pub fn insertBefore(*_, idx: usize, key: K, value: V): InsertBeforeResult<V> {
        let h = _.hashKey(key);
        let probe = _.core.probeByHash(h, key, _.eq_fn);
        if (probe.found) {
            let existing = probe.entry_index;
            let b = _.core.entries.get(existing);
            let old = b.value;
            _.core.entries.set(existing, Bucket<K, V>.new(b.hash, b.key, value));
            let target = if (existing < idx) {
                if (idx > 0) { idx - 1 } else { 0 as usize }
            } else {
                idx
            };
            let clamped = if (target >= _.core.len()) { _.core.len() - 1 } else { target };
            * = _.core.moveIndex(existing, clamped);
            return InsertBeforeResult<V>.new(clamped, old);
        }
        let clamped = if (idx > _.core.len()) { _.core.len() } else { idx };
        _.core.shiftInsertUnique(clamped, h, key, value);
        return InsertBeforeResult<V>.new(clamped, null);
    }

    /// Get the given key's corresponding `Entry<K, V>` for in-place manipulation
    /// (mirrors `IndexMap::entry`).
    pub fn entry(key: K): Entry<K, V> {
        let h = _.hashKey(key);
        let probe = _.core.probeByHash(h, key, _.eq_fn);
        if (probe.found) {
            let b = _.core.entries.get(probe.entry_index);
            return Entry<K, V>.fromOccupied(
                OccupiedEntry<K, V>.new(probe.entry_index, probe.table_slot, b.hash, b.key)
            );
        }
        return Entry<K, V>.fromVacant(VacantEntry<K, V>.new(h, key, _.core.len()));
    }

    /// Get an `IndexedEntry<K, V>` for the entry at `idx`, or `null` if out of bounds
    /// (mirrors `IndexMap::get_index_entry`).
    pub fn getIndexEntry(idx: usize): IndexedEntry<K, V>? {
        if (idx >= _.core.len()) {
            return null;
        }
        return IndexedEntry<K, V>.new(idx);
    }

    /// Return an `IndexedEntry` for the first entry, or `null` if empty
    /// (mirrors `IndexMap::first_entry`).
    pub fn firstEntry(): IndexedEntry<K, V>? {
        if (_.core.isEmpty()) {
            return null;
        }
        return IndexedEntry<K, V>.new(0);
    }

    /// Return an `IndexedEntry` for the last entry, or `null` if empty
    /// (mirrors `IndexMap::last_entry`).
    pub fn lastEntry(): IndexedEntry<K, V>? {
        if (_.core.isEmpty()) {
            return null;
        }
        return IndexedEntry<K, V>.new(_.core.len() - 1);
    }

    /// Move all key-value pairs from `other` into `self`, leaving `other` empty
    /// (mirrors `IndexMap::append`).
    pub fn append(*_, other: *IndexMap<K, V, S>) {
        let i: usize = 0;
        let n = other.core.len();
        _.reserve(n);
        while (i < n) {
            let b = other.core.entries.get(i);
            * = _.insert(b.key, b.value);
            i += 1;
        }
        other.clear();
    }

    /// Extend `self` with all `(key, value)` pairs from a slice (mirrors `Extend for IndexMap`).
    pub fn extendSlice(*_, pairs: []const KeyValuePair<K, V>) {
        _.reserve(pairs.len);
        let i: usize = 0;
        while (i < pairs.len) {
            let p = pairs[i];
            * = _.insert(p.key, p.value);
            i += 1;
        }
    }

    // ========================================================================
    // Lookup & Indexing
    // ========================================================================

    /// Return `true` if an equivalent to `key` exists in the map (mirrors `IndexMap::contains_key`).
    pub fn containsKey(key: K): bool {
        return _.getIndexOf(key) != null;
    }

    /// Return the index of `key` if it exists in the map (mirrors `IndexMap::get_index_of`).
    pub fn getIndexOf(key: K): usize? {
        if (_.core.isEmpty()) {
            return null;
        }
        let h = _.hashKey(key);
        return _.core.getIndexOf(h, key, _.eq_fn);
    }

    /// Return the value stored for `key`, or `null` if not present (mirrors `IndexMap::get`).
    pub fn get(key: K): V? {
        if (idx := _.getIndexOf(key)) {
            return _.core.entries.get(idx).value;
        }
        return null;
    }

    /// Return a mutable reference to the value stored for `key`, or `null`
    /// (mirrors `IndexMap::get_mut`).
    pub fn getMut(*_, key: K): *V? {
        if (idx := _.getIndexOf(key)) {
            let slice = _.core.asEntriesMut();
            return *slice[idx].value;
        }
        return null;
    }

    /// Return the `(key, value)` pair stored for `key`, or `null`
    /// (mirrors `IndexMap::get_key_value`).
    pub fn getKeyValue(key: K): KeyValuePair<K, V>? {
        if (idx := _.getIndexOf(key)) {
            let b = _.core.entries.get(idx);
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Return `(index, key, value)` for `key`, or `null` (mirrors `IndexMap::get_full`).
    pub fn getFull(key: K): FullEntry<K, V>? {
        if (idx := _.getIndexOf(key)) {
            let b = _.core.entries.get(idx);
            return FullEntry<K, V>.new(idx, b.key, b.value);
        }
        return null;
    }

    /// Get a key-value pair by dense index `idx` (mirrors `IndexMap::get_index`).
    pub fn getIndex(idx: usize): KeyValuePair<K, V>? {
        if (idx >= _.core.len()) {
            return null;
        }
        let b = _.core.entries.get(idx);
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Get a mutable reference to the value at dense index `idx` (mirrors `IndexMap::get_index_mut`).
    pub fn getIndexValueMut(*_, idx: usize): *V? {
        if (idx >= _.core.len()) {
            return null;
        }
        let slice = _.core.asEntriesMut();
        return *slice[idx].value;
    }

    /// Return a sub-slice for `spec`, or `null` if out of bounds (mirrors `IndexMap::get_range`).
    pub fn getRange(spec: RangeSpec): MapSlice<K, V>? {
        if (r := trySimplifyRange(spec, _.core.len())) {
            let s = _.core.asEntries();
            return MapSlice<K, V>.fromSlice(s[r.start..r.end]);
        }
        return null;
    }

    /// Return a mutable sub-slice for `spec`, or `null` if out of bounds
    /// (mirrors `IndexMap::get_range_mut`).
    pub fn getRangeMut(*_, spec: RangeSpec): MapSliceMut<K, V>? {
        if (r := trySimplifyRange(spec, _.core.len())) {
            let s = _.core.asEntriesMut();
            return MapSliceMut<K, V>.fromSliceMut(s[r.start..r.end]);
        }
        return null;
    }

    /// Return the first key-value pair, or `null` if empty (mirrors `IndexMap::first`).
    pub fn first(): KeyValuePair<K, V>? {
        return _.getIndex(0);
    }

    /// Return a mutable reference to the first value, or `null` if empty (mirrors `IndexMap::first_mut`).
    pub fn firstValueMut(*_): *V? {
        return _.getIndexValueMut(0);
    }

    /// Return the last key-value pair, or `null` if empty (mirrors `IndexMap::last`).
    pub fn last(): KeyValuePair<K, V>? {
        if (_.core.isEmpty()) {
            return null;
        }
        return _.getIndex(_.core.len() - 1);
    }

    /// Return a mutable reference to the last value, or `null` if empty (mirrors `IndexMap::last_mut`).
    pub fn lastValueMut(*_): *V? {
        if (_.core.isEmpty()) {
            return null;
        }
        return _.getIndexValueMut(_.core.len() - 1);
    }

    /// Fetch multiple entries at pairwise-disjoint `indices` (mirrors `IndexMap::get_disjoint_indices_mut`).
    pub fn getDisjointIndices(indices: []const usize): MapDisjointResult<K, V> {
        return _.asSlice().getDisjointIndices(indices);
    }

    /// Fetch values for multiple pairwise-distinct `keys`, returning `OverlappingIndices`
    /// if two queried keys resolve to the same entry (mirrors `IndexMap::get_disjoint_mut`).
    pub fn getDisjointKeys(query_keys: []const K): DisjointValuesResult<V> {
        let resolved = Vec<i64>.withCapacity(query_keys.len);
        let out_vals = Vec<V?>.withCapacity(query_keys.len);
        let i: usize = 0;
        while (i < query_keys.len) {
            if (idx := _.getIndexOf(query_keys[i])) {
                let idx_i64 = idx as i64;
                let j: usize = 0;
                while (j < resolved.len) {
                    if (resolved.get(j) == idx_i64) {
                        return DisjointValuesResult<V>.fromErr(GetDisjointMutError.OverlappingIndices);
                    }
                    j += 1;
                }
                resolved.push(idx_i64);
                out_vals.push(_.core.entries.get(idx).value);
            } else {
                resolved.push(-1);
                out_vals.push(null);
            }
            i += 1;
        }
        return DisjointValuesResult<V>.ok(out_vals);
    }

    // ========================================================================
    // Removal & Draining
    // ========================================================================

    /// Remove and return the last key-value pair in O(1) time (mirrors `IndexMap::pop`).
    pub fn pop(*_): KeyValuePair<K, V>? {
        if (b := _.core.pop()) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key` by swapping with the last element
    /// in O(1) time, returning its value (mirrors `IndexMap::swap_remove`).
    pub fn swapRemove(*_, key: K): V? {
        if (fe := _.swapRemoveFull(key)) {
            return fe.value;
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key` by swapping with the last element,
    /// returning `(key, value)` (mirrors `IndexMap::swap_remove_entry`).
    pub fn swapRemoveEntry(*_, key: K): KeyValuePair<K, V>? {
        if (fe := _.swapRemoveFull(key)) {
            return KeyValuePair<K, V>.new(fe.key, fe.value);
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key` by swapping with the last element,
    /// returning `(index, key, value)` (mirrors `IndexMap::swap_remove_full`).
    pub fn swapRemoveFull(*_, key: K): FullEntry<K, V>? {
        let h = _.hashKey(key);
        return _.core.swapRemoveFull(h, key, _.eq_fn);
    }

    /// Remove the key-value pair at `idx` by swapping with the last element
    /// (mirrors `IndexMap::swap_remove_index`).
    pub fn swapRemoveIndex(*_, idx: usize): KeyValuePair<K, V>? {
        if (b := _.core.swapRemoveIndex(idx)) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key`, preserving the order of remaining entries,
    /// and return its value (mirrors `IndexMap::shift_remove`).
    pub fn shiftRemove(*_, key: K): V? {
        if (fe := _.shiftRemoveFull(key)) {
            return fe.value;
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key`, preserving order,
    /// and return `(key, value)` (mirrors `IndexMap::shift_remove_entry`).
    pub fn shiftRemoveEntry(*_, key: K): KeyValuePair<K, V>? {
        if (fe := _.shiftRemoveFull(key)) {
            return KeyValuePair<K, V>.new(fe.key, fe.value);
        }
        return null;
    }

    /// Remove the key-value pair equivalent to `key`, preserving order,
    /// and return `(index, key, value)` (mirrors `IndexMap::shift_remove_full`).
    pub fn shiftRemoveFull(*_, key: K): FullEntry<K, V>? {
        let h = _.hashKey(key);
        return _.core.shiftRemoveFull(h, key, _.eq_fn);
    }

    /// Remove the key-value pair at `idx`, preserving the order of remaining entries
    /// (mirrors `IndexMap::shift_remove_index`).
    pub fn shiftRemoveIndex(*_, idx: usize): KeyValuePair<K, V>? {
        if (b := _.core.shiftRemoveIndex(idx)) {
            return KeyValuePair<K, V>.new(b.key, b.value);
        }
        return null;
    }

    /// Retain only elements for which `keep(key, value)` returns `true`
    /// (mirrors `IndexMap::retain`).
    pub fn retain(*_, keep: fn(K, V): bool) {
        _.core.retainInOrder(keep);
    }

    /// Create a draining iterator that removes the specified range from the map
    /// (mirrors `IndexMap::drain`).
    pub fn drain(*_, spec: RangeSpec): MapDrain<K, V> {
        let r = simplifyRange(spec, _.core.len());
        let drained = _.core.drainRange(r);
        return MapDrain<K, V>.new(drained);
    }

    /// Create an extraction iterator over `spec` (mirrors `IndexMap::extract_if`).
    pub fn extractIf(spec: RangeSpec): MapExtractIf<K, V> {
        let r = simplifyRange(spec, _.core.len());
        return MapExtractIf<K, V>.new(r, _.core.len());
    }

    /// Replace the specified range with `replace_with` pairs and return a `MapSplice`
    /// over the removed entries (mirrors `IndexMap::splice`).
    pub fn splice(*_, spec: RangeSpec, replace_with: []const KeyValuePair<K, V>): MapSplice<K, V> {
        let r = simplifyRange(spec, _.core.len());
        let buckets = Vec<Bucket<K, V> >.withCapacity(replace_with.len);
        let i: usize = 0;
        while (i < replace_with.len) {
            let p = replace_with[i];
            let h = _.hashKey(p.key);
            buckets.push(Bucket<K, V>.new(h, p.key, p.value));
            i += 1;
        }
        let removed = _.core.spliceRange(r, buckets.asSlice(), _.eq_fn);
        return MapSplice<K, V>.new(removed);
    }

    // ========================================================================
    // Ordering, Sorting & Binary Search
    // ========================================================================

    /// Swap the position of two key-value pairs at indices `a` and `b`
    /// (mirrors `IndexMap::swap_indices`).
    pub fn swapIndices(*_, a: usize, b: usize): bool {
        return _.core.swapIndices(a, b);
    }

    /// Move the key-value pair at `from_idx` to `to`, shifting intermediate entries
    /// (mirrors `IndexMap::move_index`).
    pub fn moveIndex(*_, from_idx: usize, to: usize): bool {
        return _.core.moveIndex(from_idx, to);
    }

    /// Reverse the order of all key-value pairs in the map in-place
    /// (mirrors `IndexMap::reverse`).
    pub fn reverse(*_) {
        _.core.reverse();
    }

    /// Sort the map's key-value pairs in place using `cmp(a_bucket, b_bucket)` (stable)
    /// (mirrors `IndexMap::sort_by`).
    pub fn sortBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
        _.core.sortBy(cmp);
    }

    /// Unstably sort the map's key-value pairs in place using `cmp(a_bucket, b_bucket)`
    /// (mirrors `IndexMap::sort_unstable_by`).
    pub fn sortUnstableBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering) {
        _.core.sortUnstableBy(cmp);
    }

    /// Sort the map by `cmp` and return an owning `MapIntoIter` (mirrors `IndexMap::sorted_by`).
    pub fn sortedBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering): MapIntoIter<K, V> {
        _.core.sortBy(cmp);
        return _.intoIter();
    }

    /// Unstably sort the map by `cmp` and return an owning `MapIntoIter`
    /// (mirrors `IndexMap::sorted_unstable_by`).
    pub fn sortedUnstableBy(*_, cmp: fn(Bucket<K, V>, Bucket<K, V>): CmpOrdering): MapIntoIter<K, V> {
        _.core.sortUnstableBy(cmp);
        return _.intoIter();
    }

    /// Stably sort the map's entries by key using `cmp_k(k1, k2)` (mirrors `IndexMap::sort_keys`).
    pub fn sortKeys(*_, cmp_k: fn(K, K): CmpOrdering) {
        let n = _.core.len();
        if (n <= 1) {
            return;
        }
        let aux = Vec<Bucket<K, V> >.withCapacity(n);
        let init_i: usize = 0;
        while (init_i < n) {
            aux.push(_.core.entries.get(init_i));
            init_i += 1;
        }
        let width: usize = 1;
        while (width < n) {
            let left: usize = 0;
            while (left < n) {
                let mid = if (left + width < n) { left + width } else { n };
                let right = if (left + width * 2 < n) { left + width * 2 } else { n };
                let i = left;
                let j = mid;
                let k = left;
                while (i < mid && j < right) {
                    let ord = cmp_k(_.core.entries.get(i).key, _.core.entries.get(j).key);
                    if (ord == CmpOrdering.Greater) {
                        aux.set(k, _.core.entries.get(j));
                        j += 1;
                    } else {
                        aux.set(k, _.core.entries.get(i));
                        i += 1;
                    }
                    k += 1;
                }
                while (i < mid) {
                    aux.set(k, _.core.entries.get(i));
                    i += 1;
                    k += 1;
                }
                while (j < right) {
                    aux.set(k, _.core.entries.get(j));
                    j += 1;
                    k += 1;
                }
                let ci = left;
                while (ci < right) {
                    _.core.entries.set(ci, aux.get(ci));
                    ci += 1;
                }
                left = left + width * 2;
            }
            width = width * 2;
        }
        _.core.rebuildHashTable();
    }

    /// Unstably sort the map's entries by key using `cmp_k(k1, k2)`
    /// (mirrors `IndexMap::sort_unstable_keys`).
    pub fn sortUnstableKeys(*_, cmp_k: fn(K, K): CmpOrdering) {
        let n = _.core.len();
        if (n <= 1) {
            return;
        }
        // In-place shell/insertion-assisted sort + hash rebuild
        let gap = n / 2;
        while (gap > 0) {
            let i = gap;
            while (i < n) {
                let tmp = _.core.entries.get(i);
                let j = i;
                while (j >= gap && cmp_k(_.core.entries.get(j - gap).key, tmp.key) == CmpOrdering.Greater) {
                    _.core.entries.set(j, _.core.entries.get(j - gap));
                    j -= gap;
                }
                _.core.entries.set(j, tmp);
                i += 1;
            }
            gap = gap / 2;
        }
        _.core.rebuildHashTable();
    }

    /// Stably sort the map's entries by an extracted `i64` sort key, caching the extracted
    /// key once per entry (mirrors `IndexMap::sort_by_cached_key` / `IndexMap::sort_by_key`).
    pub fn sortByCachedKey(*_, extract: fn(K, V): i64) {
        let n = _.core.len();
        if (n <= 1) {
            return;
        }
        let cached = Vec<i64>.withCapacity(n);
        let aux_b = Vec<Bucket<K, V> >.withCapacity(n);
        let aux_k = Vec<i64>.withCapacity(n);
        let idx: usize = 0;
        while (idx < n) {
            let b = _.core.entries.get(idx);
            let ck = extract(b.key, b.value);
            cached.push(ck);
            aux_b.push(b);
            aux_k.push(ck);
            idx += 1;
        }
        let width: usize = 1;
        while (width < n) {
            let left: usize = 0;
            while (left < n) {
                let mid = if (left + width < n) { left + width } else { n };
                let right = if (left + width * 2 < n) { left + width * 2 } else { n };
                let i = left;
                let j = mid;
                let k = left;
                while (i < mid && j < right) {
                    if (cached.get(i) > cached.get(j)) {
                        aux_b.set(k, _.core.entries.get(j));
                        aux_k.set(k, cached.get(j));
                        j += 1;
                    } else {
                        aux_b.set(k, _.core.entries.get(i));
                        aux_k.set(k, cached.get(i));
                        i += 1;
                    }
                    k += 1;
                }
                while (i < mid) {
                    aux_b.set(k, _.core.entries.get(i));
                    aux_k.set(k, cached.get(i));
                    i += 1;
                    k += 1;
                }
                while (j < right) {
                    aux_b.set(k, _.core.entries.get(j));
                    aux_k.set(k, cached.get(j));
                    j += 1;
                    k += 1;
                }
                let ci = left;
                while (ci < right) {
                    _.core.entries.set(ci, aux_b.get(ci));
                    cached.set(ci, aux_k.get(ci));
                    ci += 1;
                }
                left = left + width * 2;
            }
            width = width * 2;
        }
        _.core.rebuildHashTable();
    }

    /// Stably sort the map by an `i64` key extractor (mirrors `IndexMap::sort_by_key`).
    pub fn sortByKey(*_, extract: fn(K, V): i64) {
        _.sortByCachedKey(extract);
    }

    /// Sort the map by an `i64` key extractor and return an owning `MapIntoIter`
    /// (mirrors `IndexMap::sorted_by_key`).
    pub fn sortedByKey(*_, extract: fn(K, V): i64): MapIntoIter<K, V> {
        _.sortByCachedKey(extract);
        return _.intoIter();
    }

    /// Overwrite `self` in-place with a deep copy of `source`, reusing existing capacity
    /// (mirrors `Clone::clone_from for IndexMap`).
    pub fn cloneFrom(*_, source: IndexMap<K, V, S>) {
        _.clear();
        _.reserve(source.len());
        let i: usize = 0;
        let n = source.core.len();
        while (i < n) {
            let b = source.core.entries.get(i);
            * = _.core.pushEntry(b.hash, b.key, b.value);
            i += 1;
        }
    }

    /// Binary search the map by key (mirrors `IndexMap::binary_search_keys`).
    pub fn binarySearchKeys(target: K, cmp_k: fn(K, K): CmpOrdering): BinarySearchResult {
        return _.asSlice().binarySearchKeys(target, cmp_k);
    }

    /// Binary search the map using `cmp(key, value)` (mirrors `IndexMap::binary_search_by`).
    pub fn binarySearchBy(cmp: fn(K, V): CmpOrdering): BinarySearchResult {
        return _.asSlice().binarySearchBy(cmp);
    }

    /// Binary search the map using an `i64` key extractor (mirrors `IndexMap::binary_search_by_key`).
    pub fn binarySearchByKey(target: i64, extract: fn(K, V): i64): BinarySearchResult {
        return _.asSlice().binarySearchByKey(target, extract);
    }

    /// Return the partition point according to `pred(key, value)` (mirrors `IndexMap::partition_point`).
    pub fn partitionPoint(pred: fn(K, V): bool): usize {
        return _.asSlice().partitionPoint(pred);
    }

    // ========================================================================
    // Iteration & Slicing
    // ========================================================================

    /// Return a slice view of all entries in order (mirrors `IndexMap::as_slice`).
    pub fn asSlice(): MapSlice<K, V> {
        return MapSlice<K, V>.fromSlice(_.core.asEntries());
    }

    /// Return a mutable slice view of all entries in order (mirrors `IndexMap::as_mut_slice`).
    pub fn asMutSlice(*_): MapSliceMut<K, V> {
        return MapSliceMut<K, V>.fromSliceMut(_.core.asEntriesMut());
    }

    /// Return a double-ended iterator over `(K, V)` pairs in order (mirrors `IndexMap::iter`).
    pub fn iter(): MapIter<K, V> {
        return MapIter<K, V>.new(_.core.asEntries());
    }

    /// Return a mutable double-ended iterator over `(K, *V)` pairs (mirrors `IndexMap::iter_mut`).
    pub fn iterMut(*_): MapIterMut<K, V> {
        return MapIterMut<K, V>.new(_.core.asEntriesMut());
    }

    /// Consume entries into an owning `MapIntoIter<K, V>` (mirrors `IntoIterator for IndexMap`).
    pub fn intoIter(*_): MapIntoIter<K, V> {
        return MapIntoIter<K, V>.new(_.core.intoEntries());
    }

    /// Return a double-ended iterator over keys in order (mirrors `IndexMap::keys`).
    pub fn keys(): MapKeys<K, V> {
        return MapKeys<K, V>.new(_.core.asEntries());
    }

    /// Consume entries into an owning key iterator (mirrors `IndexMap::into_keys`).
    pub fn intoKeys(*_): MapIntoKeys<K, V> {
        return MapIntoKeys<K, V>.new(_.core.intoEntries());
    }

    /// Return a double-ended iterator over values in order (mirrors `IndexMap::values`).
    pub fn values(): MapValues<K, V> {
        return MapValues<K, V>.new(_.core.asEntries());
    }

    /// Return a mutable double-ended iterator over values (mirrors `IndexMap::values_mut`).
    pub fn valuesMut(*_): MapValuesMut<K, V> {
        return MapValuesMut<K, V>.new(_.core.asEntriesMut());
    }

    /// Consume entries into an owning value iterator (mirrors `IndexMap::into_values`).
    pub fn intoValues(*_): MapIntoValues<K, V> {
        return MapIntoValues<K, V>.new(_.core.intoEntries());
    }

    /// Order-independent equality comparison between two `IndexMap` instances
    /// (mirrors `PartialEq for IndexMap`).
    pub fn eqMap(other: IndexMap<K, V, S>, eq_v: fn(V, V): bool): bool {
        if (_.len() != other.len()) {
            return false;
        }
        let i: usize = 0;
        let n = _.core.len();
        while (i < n) {
            let b = _.core.entries.get(i);
            if (ov := other.get(b.key)) {
                if (!eq_v(b.value, ov)) {
                    return false;
                }
            } else {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Deep-clone this map (mirrors `Clone for IndexMap`).
    pub fn cloneMap(): IndexMap<K, V, S> {
        let out = IndexMap<K, V, S>.withCapacityAndHasher(_.len(), _.hash_builder, _.hash_fn, _.eq_fn);
        let i: usize = 0;
        let n = _.core.len();
        while (i < n) {
            let b = _.core.entries.get(i);
            * = out.core.pushEntry(b.hash, b.key, b.value);
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// Standard Constructors for `RandomState` & `BuildHasherDefault`
// ============================================================================

/// Default hash adapter for `u64` keys with `RandomState`.
@cfg(FEATURE_STD)
pub fn randomHashU64(s: RandomState, key: u64): u64 {
    return s.hashOneU64(key);
}

/// Default hash adapter for `i64` keys with `RandomState`.
@cfg(FEATURE_STD)
pub fn randomHashI64(s: RandomState, key: i64): u64 {
    return s.hashOneU64(key as u64);
}

/// Default hash adapter for `usize` keys with `RandomState`.
@cfg(FEATURE_STD)
pub fn randomHashUsize(s: RandomState, key: usize): u64 {
    return s.hashOneU64(key as u64);
}

/// Default hash adapter for `string` keys with `RandomState`.
@cfg(FEATURE_STD)
pub fn randomHashString(s: RandomState, key: string): u64 {
    return s.hashSlice(key);
}

/// FNV hash adapter for `u64` keys with `BuildHasherDefault`.
pub fn fnvHashU64(s: BuildHasherDefault, key: u64): u64 {
    let h = s.buildHasher();
    h.writeU64(key);
    return h.state;
}

/// FNV hash adapter for `i64` keys with `BuildHasherDefault`.
pub fn fnvHashI64(s: BuildHasherDefault, key: i64): u64 {
    let h = s.buildHasher();
    h.writeU64(key as u64);
    return h.state;
}

/// FNV hash adapter for `usize` keys with `BuildHasherDefault`.
pub fn fnvHashUsize(s: BuildHasherDefault, key: usize): u64 {
    let h = s.buildHasher();
    h.writeUsize(key);
    return h.state;
}

/// FNV hash adapter for `string` keys with `BuildHasherDefault`.
pub fn fnvHashString(s: BuildHasherDefault, key: string): u64 {
    let h = s.buildHasher();
    let i: usize = 0;
    while (i < key.len) {
        h.writeU8(key[i]);
        i += 1;
    }
    return h.state;
}

/// Create a new empty `IndexMap<K, V, RandomState>` (`@cfg(FEATURE_STD)`).
@cfg(FEATURE_STD)
pub fn newIndexMap<K, V>(
    hash_fn: fn(RandomState, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, RandomState> {
    return IndexMap<K, V, RandomState>.withHasher(RandomState.new(), hash_fn, eq_fn);
}

/// Create a new `IndexMap<K, V, RandomState>` with preallocated capacity `n` (`@cfg(FEATURE_STD)`).
@cfg(FEATURE_STD)
pub fn indexMapWithCapacity<K, V>(
    n: usize,
    hash_fn: fn(RandomState, K): u64,
    eq_fn: fn(K, K): bool
): IndexMap<K, V, RandomState> {
    return IndexMap<K, V, RandomState>.withCapacityAndHasher(n, RandomState.new(), hash_fn, eq_fn);
}

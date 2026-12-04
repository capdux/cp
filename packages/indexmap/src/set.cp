// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Complete `IndexSet<T, S>` implementation ported 1:1 from Rust
// `indexmap-2.14.2/src/set.rs`.

import { Vec } from "cap:collections";
import {
    BinarySearchResult,
    Bucket,
    CmpOrdering,
    IndexRange,
    InsertFullResult,
    KeyValuePair,
    RandomState,
    RangeSpec,
    TryReserveError,
    simplifyRange,
} from "./util.cp";
import { IndexMap } from "./map.cp";
import { SetSlice } from "./set_slice.cp";
import {
    Difference,
    Intersection,
    SetDrain,
    SetExtractIf,
    SetIntoIter,
    SetIter,
    SetSplice,
    SymmetricDifference,
    Union,
} from "./set_iter.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Result of `IndexSet::insertFull` / `insertSorted`: `(index, was_inserted)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SetInsertFullResult {
    /// Dense index of the value in the set.
    pub index: usize,
    /// `true` if the value was newly inserted; `false` if already present.
    pub inserted: bool,

    /// Construct a `SetInsertFullResult`.
    pub static fn new(index: usize, inserted: bool): SetInsertFullResult {
        return SetInsertFullResult{ index: index, inserted: inserted };
    }
}

/// Result of `IndexSet::getFull` / `swapRemoveFull` / `shiftRemoveFull`: `(index, value)`.
@[Clone, Debug]
pub struct SetFullEntry<T> {
    /// Dense index in the backing array.
    pub index: usize,
    /// Stored value.
    pub value: T,

    /// Construct a `SetFullEntry<T>`.
    pub static fn new(index: usize, value: T): SetFullEntry<T> {
        return SetFullEntry<T>{ index: index, value: value };
    }
}

/// A hash set where the iteration order of the values is independent of their hash values.
///
/// Mirrors `indexmap::IndexSet<T, S>` (`src/set.rs`).
///
/// Implemented as a thin wrapper around `IndexMap<T, u8, S>` (where `u8` stands in for
/// Rust's zero-sized unit `()`), preserving full insertion-order semantics, O(1) lookup
/// and positional indexing, set-algebra iterators (`difference`, `intersection`,
/// `symmetric_difference`, `union`), sorting, binary search, and slicing.
@[Clone, Debug]
pub struct IndexSet<T, S> {
    /// Backing `IndexMap<T, u8, S>`.
    pub map: IndexMap<T, u8, S>,

    // ========================================================================
    // Construction
    // ========================================================================

    /// Create a new empty `IndexSet` with the given hasher builder, hash function,
    /// and equality comparator (mirrors `IndexSet::with_hasher`).
    pub static fn withHasher(
        hash_builder: S,
        hash_fn: fn(S, T): u64,
        eq_fn: fn(T, T): bool
    ): IndexSet<T, S> {
        return IndexSet<T, S>{
            map: IndexMap<T, u8, S>.withHasher(hash_builder, hash_fn, eq_fn),
        };
    }

    /// Create a new empty `IndexSet` with preallocated capacity `n` and explicit hasher
    /// (mirrors `IndexSet::with_capacity_and_hasher`).
    pub static fn withCapacityAndHasher(
        n: usize,
        hash_builder: S,
        hash_fn: fn(S, T): u64,
        eq_fn: fn(T, T): bool
    ): IndexSet<T, S> {
        return IndexSet<T, S>{
            map: IndexMap<T, u8, S>.withCapacityAndHasher(n, hash_builder, hash_fn, eq_fn),
        };
    }

    /// Return the set's `BuildHasher` (mirrors `IndexSet::hasher`).
    pub fn hasher(): S {
        return _.map.hasher();
    }

    // ========================================================================
    // Capacity & Memory Management
    // ========================================================================

    /// Return the number of elements in the set (mirrors `IndexSet::len`).
    pub fn len(): usize {
        return _.map.len();
    }

    /// Return `true` if the set contains no elements (mirrors `IndexSet::is_empty`).
    pub fn isEmpty(): bool {
        return _.map.isEmpty();
    }

    /// Return the number of elements the set can hold without reallocating (mirrors `IndexSet::capacity`).
    pub fn capacity(): usize {
        return _.map.capacity();
    }

    /// Remove all elements while preserving capacity (mirrors `IndexSet::clear`).
    pub fn clear(*_) {
        _.map.clear();
    }

    /// Shorten the set, keeping the first `keep_len` elements (mirrors `IndexSet::truncate`).
    pub fn truncate(*_, keep_len: usize) {
        _.map.truncate(keep_len);
    }

    /// Reserve capacity for at least `additional` more elements (mirrors `IndexSet::reserve`).
    pub fn reserve(*_, additional: usize) {
        _.map.reserve(additional);
    }

    /// Reserve exact capacity for `additional` more elements (mirrors `IndexSet::reserve_exact`).
    pub fn reserveExact(*_, additional: usize) {
        _.map.reserveExact(additional);
    }

    /// Try to reserve capacity for at least `additional` more elements (mirrors `IndexSet::try_reserve`).
    pub fn tryReserve(*_, additional: usize): TryReserveError? {
        return _.map.tryReserve(additional);
    }

    /// Try to reserve exact capacity for `additional` more elements (mirrors `IndexSet::try_reserve_exact`).
    pub fn tryReserveExact(*_, additional: usize): TryReserveError? {
        return _.map.tryReserveExact(additional);
    }

    /// Shrink the capacity of the set as much as possible (mirrors `IndexSet::shrink_to_fit`).
    pub fn shrinkToFit(*_) {
        _.map.shrinkToFit();
    }

    /// Shrink the capacity of the set with a lower limit (mirrors `IndexSet::shrink_to`).
    pub fn shrinkTo(*_, min_capacity: usize) {
        _.map.shrinkTo(min_capacity);
    }

    /// Split the set into two at `at`, returning `[at, len)` (mirrors `IndexSet::split_off`).
    pub fn splitOff(*_, at: usize): IndexSet<T, S> {
        return IndexSet<T, S>{ map: _.map.splitOff(at) };
    }

    // ========================================================================
    // Insertion & Replacement
    // ========================================================================

    /// Add a value to the set. Returns `true` if newly inserted, `false` if already present
    /// (mirrors `IndexSet::insert`).
    pub fn insert(*_, value: T): bool {
        return _.insertFull(value).inserted;
    }

    /// Add a value to the set, returning `(index, was_inserted)` (mirrors `IndexSet::insert_full`).
    pub fn insertFull(*_, value: T): SetInsertFullResult {
        let res = _.map.insertFull(value, 0);
        return SetInsertFullResult.new(res.index, res.previous == null);
    }

    /// Insert a value in its sorted position according to `cmp(a, b)`
    /// (mirrors `IndexSet::insert_sorted`).
    pub fn insertSorted(*_, value: T, cmp: fn(T, T): CmpOrdering): SetInsertFullResult {
        let res = _.map.insertSorted(value, 0, cmp);
        return SetInsertFullResult.new(res.index, res.previous == null);
    }

    /// Insert a value at a specific index `idx`, shifting existing elements right
    /// (mirrors `IndexSet::shift_insert`).
    pub fn shiftInsert(*_, idx: usize, value: T): bool {
        return _.map.shiftInsert(idx, value, 0) == null;
    }

    /// Insert a value before `idx` (mirrors `IndexSet::insert_before`).
    pub fn insertBefore(*_, idx: usize, value: T): SetInsertFullResult {
        let res = _.map.insertBefore(idx, value, 0);
        return SetInsertFullResult.new(res.index, res.previous == null);
    }

    /// Add a value to the set, replacing an equivalent existing value if present
    /// and returning the replaced value (mirrors `IndexSet::replace`).
    pub fn replace(*_, value: T): T? {
        return _.replaceFull(value).previous;
    }

    /// Add a value to the set, replacing an equivalent existing value and returning
    /// `(index, old_value?)` (mirrors `IndexSet::replace_full`).
    pub fn replaceFull(*_, value: T): InsertFullResult<T> {
        let h = _.map.hashKey(value);
        return _.map.core.replaceFull(h, value, 0, _.map.eq_fn);
    }

    /// Replace the value at dense index `idx` with `value` if `value` is not already
    /// present at a different index (mirrors `IndexSet::replace_index`).
    pub fn replaceIndex(*_, idx: usize, value: T): T? {
        if (idx >= _.map.core.len()) {
            return null;
        }
        if (existing := _.getIndexOf(value)) {
            if (existing != idx) {
                return null;
            }
        }
        let h = _.map.hashKey(value);
        let old = _.map.core.entries.get(idx).key;
        _.map.core.entries.set(idx, Bucket<T, u8>.new(h, value, 0));
        _.map.core.rebuildHashTable();
        return old;
    }

    /// Move all values from `other` into `self`, leaving `other` empty (mirrors `IndexSet::append`).
    pub fn append(*_, other: *IndexSet<T, S>) {
        _.map.append(*other.map);
    }

    /// Extend `self` with all values from a slice.
    pub fn extendSlice(*_, items: []const T) {
        _.reserve(items.len);
        let i: usize = 0;
        while (i < items.len) {
            * = _.insert(items[i]);
            i += 1;
        }
    }

    // ========================================================================
    // Lookup & Indexing
    // ========================================================================

    /// Return `true` if an equivalent value exists in the set (mirrors `IndexSet::contains`).
    pub fn contains(value: T): bool {
        return _.map.containsKey(value);
    }

    /// Return the dense index of `value` if present (mirrors `IndexSet::get_index_of`).
    pub fn getIndexOf(value: T): usize? {
        return _.map.getIndexOf(value);
    }

    /// Return the stored value equivalent to `value`, or `null` (mirrors `IndexSet::get`).
    pub fn get(value: T): T? {
        if (kv := _.map.getKeyValue(value)) {
            return kv.key;
        }
        return null;
    }

    /// Return `(index, value)` for `value`, or `null` (mirrors `IndexSet::get_full`).
    pub fn getFull(value: T): SetFullEntry<T>? {
        if (fe := _.map.getFull(value)) {
            return SetFullEntry<T>.new(fe.index, fe.key);
        }
        return null;
    }

    /// Return the value at dense index `idx`, or `null` (mirrors `IndexSet::get_index`).
    pub fn getIndex(idx: usize): T? {
        if (kv := _.map.getIndex(idx)) {
            return kv.key;
        }
        return null;
    }

    /// Return a `SetSlice<T>` for `spec`, or `null` if out of bounds (mirrors `IndexSet::get_range`).
    pub fn getRange(spec: RangeSpec): SetSlice<T>? {
        return _.asSlice().getRange(spec);
    }

    /// Return the first value, or `null` if empty (mirrors `IndexSet::first`).
    pub fn first(): T? {
        return _.getIndex(0);
    }

    /// Return the last value, or `null` if empty (mirrors `IndexSet::last`).
    pub fn last(): T? {
        if (_.isEmpty()) {
            return null;
        }
        return _.getIndex(_.len() - 1);
    }

    // ========================================================================
    // Removal & Draining
    // ========================================================================

    /// Remove and return the last value in O(1) time (mirrors `IndexSet::pop`).
    pub fn pop(*_): T? {
        if (kv := _.map.pop()) {
            return kv.key;
        }
        return null;
    }

    /// Remove `value` using O(1) swap-remove, returning `true` if present (mirrors `IndexSet::swap_remove`).
    pub fn swapRemove(*_, value: T): bool {
        return _.map.swapRemove(value) != null;
    }

    /// Remove and return `value` using O(1) swap-remove (mirrors `IndexSet::swap_take`).
    pub fn swapTake(*_, value: T): T? {
        if (kv := _.map.swapRemoveEntry(value)) {
            return kv.key;
        }
        return null;
    }

    /// Remove and return `(index, value)` using O(1) swap-remove (mirrors `IndexSet::swap_remove_full`).
    pub fn swapRemoveFull(*_, value: T): SetFullEntry<T>? {
        if (fe := _.map.swapRemoveFull(value)) {
            return SetFullEntry<T>.new(fe.index, fe.key);
        }
        return null;
    }

    /// Remove and return the value at `idx` using O(1) swap-remove (mirrors `IndexSet::swap_remove_index`).
    pub fn swapRemoveIndex(*_, idx: usize): T? {
        if (kv := _.map.swapRemoveIndex(idx)) {
            return kv.key;
        }
        return null;
    }

    /// Remove `value` preserving order, returning `true` if present (mirrors `IndexSet::shift_remove`).
    pub fn shiftRemove(*_, value: T): bool {
        return _.map.shiftRemove(value) != null;
    }

    /// Remove and return `value` preserving order (mirrors `IndexSet::shift_take`).
    pub fn shiftTake(*_, value: T): T? {
        if (kv := _.map.shiftRemoveEntry(value)) {
            return kv.key;
        }
        return null;
    }

    /// Remove and return `(index, value)` preserving order (mirrors `IndexSet::shift_remove_full`).
    pub fn shiftRemoveFull(*_, value: T): SetFullEntry<T>? {
        if (fe := _.map.shiftRemoveFull(value)) {
            return SetFullEntry<T>.new(fe.index, fe.key);
        }
        return null;
    }

    /// Remove and return the value at `idx` preserving order (mirrors `IndexSet::shift_remove_index`).
    pub fn shiftRemoveIndex(*_, idx: usize): T? {
        if (kv := _.map.shiftRemoveIndex(idx)) {
            return kv.key;
        }
        return null;
    }

    /// Retain only elements for which `keep(value)` returns `true` (mirrors `IndexSet::retain`).
    pub fn retain(*_, keep: fn(T): bool) {
        let n = _.map.core.len();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < n) {
            let b = _.map.core.entries.get(read_idx);
            if (keep(b.key)) {
                if (write_idx != read_idx) {
                    _.map.core.entries.set(write_idx, b);
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        if (write_idx < n) {
            _.map.core.entries.truncate(write_idx);
            _.map.core.rebuildHashTable();
        }
    }

    /// Remove elements in `spec` and return a `SetDrain<T>` (mirrors `IndexSet::drain`).
    pub fn drain(*_, spec: RangeSpec): SetDrain<T> {
        let r = simplifyRange(spec, _.len());
        let drained = _.map.core.drainRange(r);
        return SetDrain<T>.new(drained);
    }

    /// Create an extraction iterator over `spec` (mirrors `IndexSet::extract_if`).
    pub fn extractIf(spec: RangeSpec): SetExtractIf<T> {
        let r = simplifyRange(spec, _.len());
        return SetExtractIf<T>.new(r, _.len());
    }

    /// Replace `spec` with `replace_with` values and return a `SetSplice<T>` (mirrors `IndexSet::splice`).
    pub fn splice(*_, spec: RangeSpec, replace_with: []const T): SetSplice<T> {
        let r = simplifyRange(spec, _.len());
        let buckets = Vec<Bucket<T, u8> >.withCapacity(replace_with.len);
        let i: usize = 0;
        while (i < replace_with.len) {
            let v = replace_with[i];
            let h = _.map.hashKey(v);
            buckets.push(Bucket<T, u8>.new(h, v, 0));
            i += 1;
        }
        let removed = _.map.core.spliceRange(r, buckets.asSlice(), _.map.eq_fn);
        return SetSplice<T>.new(removed);
    }

    // ========================================================================
    // Set Algebra & Predicates
    // ========================================================================

    /// Return an iterator over values in `self` but not in `other` (mirrors `IndexSet::difference`).
    pub fn difference(other: IndexSet<T, S>): Difference<T, S> {
        return Difference<T, S>.new(_.map.core.asEntries(), other.map);
    }

    /// Return an iterator over values in `self` or `other`, but not both
    /// (mirrors `IndexSet::symmetric_difference`).
    pub fn symmetricDifference(other: IndexSet<T, S>): SymmetricDifference<T, S, S> {
        return SymmetricDifference<T, S, S>.new(
            _.map.core.asEntries(),
            other.map,
            other.map.core.asEntries(),
            _.map
        );
    }

    /// Return an iterator over values in both `self` and `other` (mirrors `IndexSet::intersection`).
    pub fn intersection(other: IndexSet<T, S>): Intersection<T, S> {
        return Intersection<T, S>.new(_.map.core.asEntries(), other.map);
    }

    /// Return an iterator over all values in `self` or `other` without duplicates
    /// (mirrors `IndexSet::union`).
    pub fn unionWith(other: IndexSet<T, S>): Union<T, S> {
        return Union<T, S>.new(_.map.core.asEntries(), other.map.core.asEntries(), _.map);
    }

    /// Return `true` if `self` and `other` have no elements in common (mirrors `IndexSet::is_disjoint`).
    pub fn isDisjoint(other: IndexSet<T, S>): bool {
        if (_.len() <= other.len()) {
            let i: usize = 0;
            let n = _.len();
            while (i < n) {
                if (other.contains(_.map.core.entries.get(i).key)) {
                    return false;
                }
                i += 1;
            }
            return true;
        }
        let j: usize = 0;
        let m = other.len();
        while (j < m) {
            if (_.contains(other.map.core.entries.get(j).key)) {
                return false;
            }
            j += 1;
        }
        return true;
    }

    /// Return `true` if every element of `self` is in `other` (mirrors `IndexSet::is_subset`).
    pub fn isSubset(other: IndexSet<T, S>): bool {
        if (_.len() > other.len()) {
            return false;
        }
        let i: usize = 0;
        let n = _.len();
        while (i < n) {
            if (!other.contains(_.map.core.entries.get(i).key)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Return `true` if every element of `other` is in `self` (mirrors `IndexSet::is_superset`).
    pub fn isSuperset(other: IndexSet<T, S>): bool {
        return other.isSubset(_);
    }

    /// Materialize the union `self | other` into a new `IndexSet<T, S>` (mirrors `BitOr`).
    pub fn bitOr(other: IndexSet<T, S>): IndexSet<T, S> {
        let out = IndexSet<T, S>.withCapacityAndHasher(
            _.len() + other.len(),
            _.map.hash_builder,
            _.map.hash_fn,
            _.map.eq_fn
        );
        let u = _.unionWith(other);
        while (item := u.next()) {
            * = out.insert(item);
        }
        return out;
    }

    /// Materialize the intersection `self & other` into a new `IndexSet<T, S>` (mirrors `BitAnd`).
    pub fn bitAnd(other: IndexSet<T, S>): IndexSet<T, S> {
        let out = IndexSet<T, S>.withHasher(_.map.hash_builder, _.map.hash_fn, _.map.eq_fn);
        let it = _.intersection(other);
        while (item := it.next()) {
            * = out.insert(item);
        }
        return out;
    }

    /// Materialize the symmetric difference `self ^ other` into a new `IndexSet<T, S>` (mirrors `BitXor`).
    pub fn bitXor(other: IndexSet<T, S>): IndexSet<T, S> {
        let out = IndexSet<T, S>.withHasher(_.map.hash_builder, _.map.hash_fn, _.map.eq_fn);
        let it = _.symmetricDifference(other);
        while (item := it.next()) {
            * = out.insert(item);
        }
        return out;
    }

    /// Materialize the difference `self - other` into a new `IndexSet<T, S>` (mirrors `Sub`).
    pub fn subSet(other: IndexSet<T, S>): IndexSet<T, S> {
        let out = IndexSet<T, S>.withHasher(_.map.hash_builder, _.map.hash_fn, _.map.eq_fn);
        let it = _.difference(other);
        while (item := it.next()) {
            * = out.insert(item);
        }
        return out;
    }

    // ========================================================================
    // Ordering, Sorting, Binary Search & Iteration
    // ========================================================================

    /// Swap the elements at dense indices `a` and `b` (mirrors `IndexSet::swap_indices`).
    pub fn swapIndices(*_, a: usize, b: usize): bool {
        return _.map.swapIndices(a, b);
    }

    /// Move the element at `from_idx` to `to` (mirrors `IndexSet::move_index`).
    pub fn moveIndex(*_, from_idx: usize, to: usize): bool {
        return _.map.moveIndex(from_idx, to);
    }

    /// Reverse the order of all elements in-place (mirrors `IndexSet::reverse`).
    pub fn reverse(*_) {
        _.map.reverse();
    }

    /// Stably sort elements using `cmp(a_bucket, b_bucket)` (mirrors `IndexSet::sort_by`).
    pub fn sortBy(*_, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering) {
        _.map.sortBy(cmp);
    }

    /// Unstably sort elements using `cmp(a_bucket, b_bucket)` (mirrors `IndexSet::sort_unstable_by`).
    pub fn sortUnstableBy(*_, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering) {
        _.map.sortUnstableBy(cmp);
    }

    /// Stably sort elements using `cmp(a, b)` (mirrors `IndexSet::sort`).
    pub fn sort(*_, cmp: fn(T, T): CmpOrdering) {
        _.map.sortKeys(cmp);
    }

    /// Unstably sort elements using `cmp(a, b)` (mirrors `IndexSet::sort_unstable`).
    pub fn sortUnstable(*_, cmp: fn(T, T): CmpOrdering) {
        _.map.sortUnstableKeys(cmp);
    }

    /// Stably sort elements by a cached `i64` key extractor (mirrors `IndexSet::sort_by_cached_key`).
    pub fn sortByCachedKey(*_, extract: fn(T): i64) {
        let n = _.map.core.len();
        if (n <= 1) {
            return;
        }
        let cached = Vec<i64>.withCapacity(n);
        let aux_b = Vec<Bucket<T, u8> >.withCapacity(n);
        let aux_k = Vec<i64>.withCapacity(n);
        let idx: usize = 0;
        while (idx < n) {
            let b = _.map.core.entries.get(idx);
            let ck = extract(b.key);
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
                        aux_b.set(k, _.map.core.entries.get(j));
                        aux_k.set(k, cached.get(j));
                        j += 1;
                    } else {
                        aux_b.set(k, _.map.core.entries.get(i));
                        aux_k.set(k, cached.get(i));
                        i += 1;
                    }
                    k += 1;
                }
                while (i < mid) {
                    aux_b.set(k, _.map.core.entries.get(i));
                    aux_k.set(k, cached.get(i));
                    i += 1;
                    k += 1;
                }
                while (j < right) {
                    aux_b.set(k, _.map.core.entries.get(j));
                    aux_k.set(k, cached.get(j));
                    j += 1;
                    k += 1;
                }
                let ci = left;
                while (ci < right) {
                    _.map.core.entries.set(ci, aux_b.get(ci));
                    cached.set(ci, aux_k.get(ci));
                    ci += 1;
                }
                left = left + width * 2;
            }
            width = width * 2;
        }
        _.map.core.rebuildHashTable();
    }

    /// Stably sort elements by an `i64` key extractor (mirrors `IndexSet::sort_by_key`).
    pub fn sortByKey(*_, extract: fn(T): i64) {
        _.sortByCachedKey(extract);
    }

    /// Sort elements by `cmp` and return an owning `SetIntoIter<T>` (mirrors `IndexSet::sorted_by`).
    pub fn sortedBy(*_, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering): SetIntoIter<T> {
        _.map.sortBy(cmp);
        return _.intoIter();
    }

    /// Unstably sort elements by `cmp` and return an owning `SetIntoIter<T>`
    /// (mirrors `IndexSet::sorted_unstable_by`).
    pub fn sortedUnstableBy(*_, cmp: fn(Bucket<T, u8>, Bucket<T, u8>): CmpOrdering): SetIntoIter<T> {
        _.map.sortUnstableBy(cmp);
        return _.intoIter();
    }

    /// Overwrite `self` in-place with a deep copy of `source` (mirrors `Clone::clone_from`).
    pub fn cloneFrom(*_, source: IndexSet<T, S>) {
        _.map.cloneFrom(source.map);
    }

    /// Binary search the sorted set for `target` (mirrors `IndexSet::binary_search`).
    pub fn binarySearch(target: T, cmp: fn(T, T): CmpOrdering): BinarySearchResult {
        return _.asSlice().binarySearch(target, cmp);
    }

    /// Binary search using comparator `cmp(elem)` (mirrors `IndexSet::binary_search_by`).
    pub fn binarySearchBy(cmp: fn(T): CmpOrdering): BinarySearchResult {
        return _.asSlice().binarySearchBy(cmp);
    }

    /// Binary search using an `i64` key extractor (mirrors `IndexSet::binary_search_by_key`).
    pub fn binarySearchByKey(target: i64, extract: fn(T): i64): BinarySearchResult {
        return _.asSlice().binarySearchByKey(target, extract);
    }

    /// Return the partition point according to `pred(elem)` (mirrors `IndexSet::partition_point`).
    pub fn partitionPoint(pred: fn(T): bool): usize {
        return _.asSlice().partitionPoint(pred);
    }

    /// Return a `SetSlice<T>` view of all elements (mirrors `IndexSet::as_slice`).
    pub fn asSlice(): SetSlice<T> {
        return SetSlice<T>.fromSlice(_.map.core.asEntries());
    }

    /// Return a double-ended iterator over elements in order (mirrors `IndexSet::iter`).
    pub fn iter(): SetIter<T> {
        return SetIter<T>.new(_.map.core.asEntries());
    }

    /// Consume elements into an owning `SetIntoIter<T>` (mirrors `IntoIterator for IndexSet`).
    pub fn intoIter(*_): SetIntoIter<T> {
        return SetIntoIter<T>.new(_.map.core.intoEntries());
    }

    /// Order-independent set equality (mirrors `PartialEq for IndexSet`).
    pub fn eqSet(other: IndexSet<T, S>): bool {
        return _.len() == other.len() && _.isSubset(other);
    }

    /// Deep-clone this set (mirrors `Clone for IndexSet`).
    pub fn cloneSet(): IndexSet<T, S> {
        return IndexSet<T, S>{ map: _.map.cloneMap() };
    }
}

/// Create a new empty `IndexSet<T, RandomState>` (`@cfg(FEATURE_STD)`).
@cfg(FEATURE_STD)
pub fn newIndexSet<T>(
    hash_fn: fn(RandomState, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, RandomState> {
    return IndexSet<T, RandomState>.withHasher(RandomState.new(), hash_fn, eq_fn);
}

/// Create a new `IndexSet<T, RandomState>` with preallocated capacity `n` (`@cfg(FEATURE_STD)`).
@cfg(FEATURE_STD)
pub fn indexSetWithCapacity<T>(
    n: usize,
    hash_fn: fn(RandomState, T): u64,
    eq_fn: fn(T, T): bool
): IndexSet<T, RandomState> {
    return IndexSet<T, RandomState>.withCapacityAndHasher(n, RandomState.new(), hash_fn, eq_fn);
}

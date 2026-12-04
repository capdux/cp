// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Map slice view (`MapSlice<K, V>`) and migrated `map::slice::impl_index!` helpers
// ported 1:1 from Rust `indexmap-2.14.2/src/map/slice.rs`.

import { Vec } from "cap:collections";
import {
    BinarySearchResult,
    Bucket,
    CmpOrdering,
    GetDisjointMutError,
    IndexRange,
    KeyValuePair,
    RangeSpec,
    trySimplifyRange,
    validateDisjointIndices,
} from "./util.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Pair of sub-slices returned by `MapSlice::splitAt`.
@[Clone, Debug]
pub struct MapSliceSplit<K, V> {
    /// Left half `[0, mid)`.
    pub left: MapSlice<K, V>,
    /// Right half `[mid, len)`.
    pub right: MapSlice<K, V>,
}

/// Result of `MapSlice::splitFirst`: first key-value pair plus remaining tail slice.
@[Clone, Debug]
pub struct MapSliceFirstSplit<K, V> {
    /// First entry `(key, value)`.
    pub first: KeyValuePair<K, V>,
    /// Remaining slice `[1, len)`.
    pub rest: MapSlice<K, V>,
}

/// Result of `MapSlice::splitLast`: last key-value pair plus remaining head slice.
@[Clone, Debug]
pub struct MapSliceLastSplit<K, V> {
    /// Last entry `(key, value)`.
    pub last: KeyValuePair<K, V>,
    /// Remaining slice `[0, len - 1)`.
    pub rest: MapSlice<K, V>,
}

/// Result of `MapSlice::getDisjointIndices`: either extracted values or `GetDisjointMutError`.
@[Clone, Debug]
pub struct MapDisjointResult<K, V> {
    /// Error if an index was out of bounds or duplicated.
    pub err: GetDisjointMutError?,
    /// Extracted key-value pairs in the exact order of requested indices.
    pub entries: Vec<KeyValuePair<K, V> >,

    /// Construct a successful result.
    pub static fn ok(entries: Vec<KeyValuePair<K, V> >): MapDisjointResult<K, V> {
        return MapDisjointResult<K, V>{ err: null, entries: entries };
    }

    /// Construct an error result.
    pub static fn fromErr(e: GetDisjointMutError): MapDisjointResult<K, V> {
        return MapDisjointResult<K, V>{
            err: e,
            entries: Vec<KeyValuePair<K, V> >.new(),
        };
    }

    /// Return `true` if no error occurred.
    pub fn isOk(): bool {
        return _.err == null;
    }
}

/// A dynamically-sized slice view of key-value pairs in an `IndexMap`.
///
/// Mirrors `indexmap::map::Slice<K, V>` (`src/map/slice.rs`).
@[Clone, Debug]
pub struct MapSlice<K, V> {
    /// Backing dense bucket slice.
    pub entries: []const Bucket<K, V>,

    /// Construct an empty `MapSlice<K, V>` (mirrors `Slice::new`).
    pub static fn empty(backing: []const Bucket<K, V>): MapSlice<K, V> {
        return MapSlice<K, V>{ entries: backing[0..0] };
    }

    /// Construct a `MapSlice<K, V>` over `buckets` (mirrors `Slice::from_slice`).
    pub static fn fromSlice(buckets: []const Bucket<K, V>): MapSlice<K, V> {
        return MapSlice<K, V>{ entries: buckets };
    }

    /// Return the number of key-value pairs in the slice (mirrors `Slice::len`).
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `true` if the slice contains no elements (mirrors `Slice::is_empty`).
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Get a key-value pair by index (mirrors `Slice::get_index`).
    pub fn getIndex(idx: usize): KeyValuePair<K, V>? {
        if (idx >= _.entries.len) {
            return null;
        }
        let b = _.entries[idx];
        return KeyValuePair<K, V>.new(b.key, b.value);
    }

    /// Get the raw `Bucket<K, V>` at `idx`, or `null` if out of bounds.
    pub fn getBucket(idx: usize): Bucket<K, V>? {
        if (idx >= _.entries.len) {
            return null;
        }
        return _.entries[idx];
    }

    /// Return a sub-slice for `spec`, or `null` if out of bounds (mirrors `Slice::get_range`).
    pub fn getRange(spec: RangeSpec): MapSlice<K, V>? {
        if (r := trySimplifyRange(spec, _.entries.len)) {
            return MapSlice<K, V>.fromSlice(_.entries[r.start..r.end]);
        }
        return null;
    }

    /// Return the first key-value pair, or `null` if empty (mirrors `Slice::first`).
    pub fn first(): KeyValuePair<K, V>? {
        return _.getIndex(0);
    }

    /// Return the last key-value pair, or `null` if empty (mirrors `Slice::last`).
    pub fn last(): KeyValuePair<K, V>? {
        if (_.entries.len == 0) {
            return null;
        }
        return _.getIndex(_.entries.len - 1);
    }

    /// Divide one slice into two at an index `mid` (mirrors `Slice::split_at`).
    pub fn splitAt(mid: usize): MapSliceSplit<K, V> {
        let clamped = if (mid > _.entries.len) { _.entries.len } else { mid };
        return MapSliceSplit<K, V>{
            left: MapSlice<K, V>.fromSlice(_.entries[0..clamped]),
            right: MapSlice<K, V>.fromSlice(_.entries[clamped.._.entries.len]),
        };
    }

    /// Return the first key-value pair and the remaining slice, or `null` if empty
    /// (mirrors `Slice::split_first`).
    pub fn splitFirst(): MapSliceFirstSplit<K, V>? {
        if (_.entries.len == 0) {
            return null;
        }
        let b = _.entries[0];
        return MapSliceFirstSplit<K, V>{
            first: KeyValuePair<K, V>.new(b.key, b.value),
            rest: MapSlice<K, V>.fromSlice(_.entries[1.._.entries.len]),
        };
    }

    /// Return the last key-value pair and the preceding slice, or `null` if empty
    /// (mirrors `Slice::split_last`).
    pub fn splitLast(): MapSliceLastSplit<K, V>? {
        if (_.entries.len == 0) {
            return null;
        }
        let last_idx = _.entries.len - 1;
        let b = _.entries[last_idx];
        return MapSliceLastSplit<K, V>{
            last: KeyValuePair<K, V>.new(b.key, b.value),
            rest: MapSlice<K, V>.fromSlice(_.entries[0..last_idx]),
        };
    }

    /// Collect all keys in this slice into a `Vec<K>`.
    pub fn collectKeys(): Vec<K> {
        let out = Vec<K>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].key);
            i += 1;
        }
        return out;
    }

    /// Collect all values in this slice into a `Vec<V>`.
    pub fn collectValues(): Vec<V> {
        let out = Vec<V>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].value);
            i += 1;
        }
        return out;
    }

    /// Collect all `(key, value)` pairs in this slice into a `Vec<KeyValuePair<K, V> >`.
    pub fn toEntriesVec(): Vec<KeyValuePair<K, V> > {
        let out = Vec<KeyValuePair<K, V> >.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            let b = _.entries[i];
            out.push(KeyValuePair<K, V>.new(b.key, b.value));
            i += 1;
        }
        return out;
    }

    /// Binary search this slice for a key using `cmp(key, target)` (mirrors `Slice::binary_search_keys`).
    pub fn binarySearchKeys(target: K, cmp: fn(K, K): CmpOrdering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let ord = cmp(_.entries[mid].key, target);
            if (ord == CmpOrdering.Less) {
                lo = mid + 1;
            } else if (ord == CmpOrdering.Greater) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Binary search this slice using a comparator `cmp(key, value)` (mirrors `Slice::binary_search_by`).
    pub fn binarySearchBy(cmp: fn(K, V): CmpOrdering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let b = _.entries[mid];
            let ord = cmp(b.key, b.value);
            if (ord == CmpOrdering.Less) {
                lo = mid + 1;
            } else if (ord == CmpOrdering.Greater) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Binary search this slice using an `i64` key-extraction function `extract(key, value)`
    /// compared against `target` (mirrors `Slice::binary_search_by_key`).
    pub fn binarySearchByKey(target: i64, extract: fn(K, V): i64): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let b = _.entries[mid];
            let extracted = extract(b.key, b.value);
            if (extracted < target) {
                lo = mid + 1;
            } else if (extracted > target) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Binary search this slice using a `u64` key-extraction function `extract(key, value)`.
    pub fn binarySearchByU64Key(target: u64, extract: fn(K, V): u64): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let b = _.entries[mid];
            let extracted = extract(b.key, b.value);
            if (extracted < target) {
                lo = mid + 1;
            } else if (extracted > target) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Return the index of the partition point according to `pred(key, value)`
    /// (mirrors `Slice::partition_point`).
    pub fn partitionPoint(pred: fn(K, V): bool): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let b = _.entries[mid];
            if (pred(b.key, b.value)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Fetch multiple entries at pairwise-disjoint `indices`, returning `GetDisjointMutError`
    /// if any index is out of bounds or duplicated (mirrors `Slice::get_disjoint_indices_mut`).
    pub fn getDisjointIndices(indices: []const usize): MapDisjointResult<K, V> {
        if (err := validateDisjointIndices(indices, _.entries.len)) {
            return MapDisjointResult<K, V>.fromErr(err);
        }
        let out = Vec<KeyValuePair<K, V> >.withCapacity(indices.len);
        let i: usize = 0;
        while (i < indices.len) {
            let b = _.entries[indices[i]];
            out.push(KeyValuePair<K, V>.new(b.key, b.value));
            i += 1;
        }
        return MapDisjointResult<K, V>.ok(out);
    }

    /// Compare two `MapSlice<K, V>` instances for element-wise equality using `eq_k` and `eq_v`
    /// (mirrors `PartialEq for Slice<K, V>`).
    pub fn eqSlice(other: MapSlice<K, V>, eq_k: fn(K, K): bool, eq_v: fn(V, V): bool): bool {
        if (_.entries.len != other.entries.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.entries.len) {
            let a = _.entries[i];
            let b = other.entries[i];
            if (!eq_k(a.key, b.key) || !eq_v(a.value, b.value)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Compare two `MapSlice<K, V>` instances lexicographically using `cmp_k` and `cmp_v`
    /// (mirrors `Ord for Slice<K, V>`).
    pub fn cmpSlice(other: MapSlice<K, V>, cmp_k: fn(K, K): CmpOrdering, cmp_v: fn(V, V): CmpOrdering): CmpOrdering {
        let min_len = if (_.entries.len < other.entries.len) { _.entries.len } else { other.entries.len };
        let i: usize = 0;
        while (i < min_len) {
            let a = _.entries[i];
            let b = other.entries[i];
            let ko = cmp_k(a.key, b.key);
            if (ko != CmpOrdering.Equal) {
                return ko;
            }
            let vo = cmp_v(a.value, b.value);
            if (vo != CmpOrdering.Equal) {
                return vo;
            }
            i += 1;
        }
        if (_.entries.len < other.entries.len) {
            return CmpOrdering.Less;
        }
        if (_.entries.len > other.entries.len) {
            return CmpOrdering.Greater;
        }
        return CmpOrdering.Equal;
    }

    // ------------------------------------------------------------------------
    // Migrated `map::slice::impl_index!` range-indexing methods
    // ------------------------------------------------------------------------

    /// Index by `usize` returning the value at `idx` (mirrors `Index<usize> for Slice`).
    pub fn indexUsize(idx: usize): V? {
        if (idx >= _.entries.len) {
            return null;
        }
        return _.entries[idx].value;
    }

    /// Index by half-open range `start..end` (migrated from `impl_index!(Range<usize>)`).
    pub fn indexRange(start: usize, end: usize): MapSlice<K, V>? {
        return _.getRange(RangeSpec.range(start, end));
    }

    /// Index by open-ended range `start..` (migrated from `impl_index!(RangeFrom<usize>)`).
    pub fn indexRangeFrom(start: usize): MapSlice<K, V>? {
        return _.getRange(RangeSpec.rangeFrom(start));
    }

    /// Index by `..end` (migrated from `impl_index!(RangeTo<usize>)`).
    pub fn indexRangeTo(end: usize): MapSlice<K, V>? {
        return _.getRange(RangeSpec.rangeTo(end));
    }

    /// Index by full range `..` (migrated from `impl_index!(RangeFull)`).
    pub fn indexRangeFull(): MapSlice<K, V> {
        return MapSlice<K, V>.fromSlice(_.entries);
    }

    /// Index by inclusive range `start..=end` (migrated from `impl_index!(RangeInclusive<usize>)`).
    pub fn indexRangeInclusive(start: usize, end: usize): MapSlice<K, V>? {
        return _.getRange(RangeSpec.rangeInclusive(start, end));
    }

    /// Index by inclusive upper range `..=end` (migrated from `impl_index!(RangeToInclusive<usize>)`).
    pub fn indexRangeToInclusive(end: usize): MapSlice<K, V>? {
        return _.getRange(RangeSpec.rangeToInclusive(end));
    }
}

/// Mutable slice view over an `IndexMap`'s dense `Bucket<K, V>` array.
///
/// Mirrors `&mut indexmap::map::Slice<K, V>`.
@[Clone, Debug]
pub struct MapSliceMut<K, V> {
    /// Backing mutable bucket slice.
    pub entries: []Bucket<K, V>,

    /// Construct a `MapSliceMut<K, V>` from a mutable bucket slice.
    pub static fn fromSliceMut(buckets: []Bucket<K, V>): MapSliceMut<K, V> {
        return MapSliceMut<K, V>{ entries: buckets };
    }

    /// Return the number of entries in the mutable slice.
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Downgrade to a read-only `MapSlice<K, V>`.
    pub fn asReadOnly(): MapSlice<K, V> {
        return MapSlice<K, V>.fromSlice(_.entries);
    }

    /// Return a mutable borrow of the value at `idx`, or `null` if out of bounds.
    pub fn getValueMut(*_, idx: usize): *V? {
        if (idx >= _.entries.len) {
            return null;
        }
        return *_.entries[idx].value;
    }

    /// Replace the value at `idx` and return the previous value, or `null` if out of bounds.
    pub fn setValue(*_, idx: usize, new_val: V): V? {
        if (idx >= _.entries.len) {
            return null;
        }
        let old = _.entries[idx].value;
        _.entries[idx].value = new_val;
        return old;
    }

    /// Return a mutable sub-slice for `spec`, or `null` if out of bounds.
    pub fn getRangeMut(*_, spec: RangeSpec): MapSliceMut<K, V>? {
        if (r := trySimplifyRange(spec, _.entries.len)) {
            return MapSliceMut<K, V>.fromSliceMut(_.entries[r.start..r.end]);
        }
        return null;
    }
}

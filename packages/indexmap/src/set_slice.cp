// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Set slice view (`SetSlice<T>`) and migrated `set::slice::impl_index!` helpers
// ported 1:1 from Rust `indexmap-2.14.2/src/set/slice.rs`.

import { Vec } from "cap:collections";
import {
    BinarySearchResult,
    Bucket,
    CmpOrdering,
    IndexRange,
    RangeSpec,
    trySimplifyRange,
} from "./util.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Pair of sub-slices returned by `SetSlice::splitAt`.
@[Clone, Debug]
pub struct SetSliceSplit<T> {
    /// Left half `[0, mid)`.
    pub left: SetSlice<T>,
    /// Right half `[mid, len)`.
    pub right: SetSlice<T>,
}

/// Result of `SetSlice::splitFirst`: first value plus remaining tail slice.
@[Clone, Debug]
pub struct SetSliceFirstSplit<T> {
    /// First element.
    pub first: T,
    /// Remaining slice `[1, len)`.
    pub rest: SetSlice<T>,
}

/// Result of `SetSlice::splitLast`: last value plus preceding slice.
@[Clone, Debug]
pub struct SetSliceLastSplit<T> {
    /// Last element.
    pub last: T,
    /// Remaining slice `[0, len - 1)`.
    pub rest: SetSlice<T>,
}

/// A dynamically-sized slice view of values in an `IndexSet`.
///
/// Mirrors `indexmap::set::Slice<T>` (`src/set/slice.rs`).
@[Clone, Debug]
pub struct SetSlice<T> {
    /// Backing dense bucket slice (`Bucket<T, u8>` where `u8` stands in for `()`).
    pub entries: []const Bucket<T, u8>,

    /// Construct an empty `SetSlice<T>` (mirrors `Slice::new`).
    pub static fn empty(backing: []const Bucket<T, u8>): SetSlice<T> {
        return SetSlice<T>{ entries: backing[0..0] };
    }

    /// Construct a `SetSlice<T>` over `buckets` (mirrors `Slice::from_slice`).
    pub static fn fromSlice(buckets: []const Bucket<T, u8>): SetSlice<T> {
        return SetSlice<T>{ entries: buckets };
    }

    /// Return the number of values in the slice (mirrors `Slice::len`).
    pub fn len(): usize {
        return _.entries.len;
    }

    /// Return `true` if the slice contains no elements (mirrors `Slice::is_empty`).
    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    /// Get a value by index, or `null` if out of bounds (mirrors `Slice::get_index`).
    pub fn getIndex(idx: usize): T? {
        if (idx >= _.entries.len) {
            return null;
        }
        return _.entries[idx].key;
    }

    /// Return a sub-slice for `spec`, or `null` if out of bounds (mirrors `Slice::get_range`).
    pub fn getRange(spec: RangeSpec): SetSlice<T>? {
        if (r := trySimplifyRange(spec, _.entries.len)) {
            return SetSlice<T>.fromSlice(_.entries[r.start..r.end]);
        }
        return null;
    }

    /// Return the first value, or `null` if empty (mirrors `Slice::first`).
    pub fn first(): T? {
        return _.getIndex(0);
    }

    /// Return the last value, or `null` if empty (mirrors `Slice::last`).
    pub fn last(): T? {
        if (_.entries.len == 0) {
            return null;
        }
        return _.getIndex(_.entries.len - 1);
    }

    /// Divide one slice into two at `mid` (mirrors `Slice::split_at`).
    pub fn splitAt(mid: usize): SetSliceSplit<T> {
        let clamped = if (mid > _.entries.len) { _.entries.len } else { mid };
        return SetSliceSplit<T>{
            left: SetSlice<T>.fromSlice(_.entries[0..clamped]),
            right: SetSlice<T>.fromSlice(_.entries[clamped.._.entries.len]),
        };
    }

    /// Return the first value and the remaining slice, or `null` if empty (mirrors `Slice::split_first`).
    pub fn splitFirst(): SetSliceFirstSplit<T>? {
        if (_.entries.len == 0) {
            return null;
        }
        return SetSliceFirstSplit<T>{
            first: _.entries[0].key,
            rest: SetSlice<T>.fromSlice(_.entries[1.._.entries.len]),
        };
    }

    /// Return the last value and the preceding slice, or `null` if empty (mirrors `Slice::split_last`).
    pub fn splitLast(): SetSliceLastSplit<T>? {
        if (_.entries.len == 0) {
            return null;
        }
        let last_idx = _.entries.len - 1;
        return SetSliceLastSplit<T>{
            last: _.entries[last_idx].key,
            rest: SetSlice<T>.fromSlice(_.entries[0..last_idx]),
        };
    }

    /// Collect all values in this slice into a `Vec<T>`.
    pub fn toVec(): Vec<T> {
        let out = Vec<T>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            out.push(_.entries[i].key);
            i += 1;
        }
        return out;
    }

    /// Binary search this sorted slice for `target` using `cmp(elem, target)`
    /// (mirrors `Slice::binary_search`).
    pub fn binarySearch(target: T, cmp: fn(T, T): CmpOrdering): BinarySearchResult {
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

    /// Binary search this slice using comparator `cmp(elem)` (mirrors `Slice::binary_search_by`).
    pub fn binarySearchBy(cmp: fn(T): CmpOrdering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let ord = cmp(_.entries[mid].key);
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

    /// Binary search this slice using an `i64` key extractor (mirrors `Slice::binary_search_by_key`).
    pub fn binarySearchByKey(target: i64, extract: fn(T): i64): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            let val = extract(_.entries[mid].key);
            if (val < target) {
                lo = mid + 1;
            } else if (val > target) {
                hi = mid;
            } else {
                return BinarySearchResult.ok(mid);
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Return the partition point where `pred(elem)` transitions from `true` to `false`
    /// (mirrors `Slice::partition_point`).
    pub fn partitionPoint(pred: fn(T): bool): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.len;
        while (lo < hi) {
            let mid = lo + (hi - lo) / 2;
            if (pred(_.entries[mid].key)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Compare two `SetSlice<T>` instances for element-wise equality (mirrors `PartialEq for Slice<T>`).
    pub fn eqSlice(other: SetSlice<T>, eq_t: fn(T, T): bool): bool {
        if (_.entries.len != other.entries.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.entries.len) {
            if (!eq_t(_.entries[i].key, other.entries[i].key)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Compare two `SetSlice<T>` instances lexicographically (mirrors `Ord for Slice<T>`).
    pub fn cmpSlice(other: SetSlice<T>, cmp_t: fn(T, T): CmpOrdering): CmpOrdering {
        let min_len = if (_.entries.len < other.entries.len) { _.entries.len } else { other.entries.len };
        let i: usize = 0;
        while (i < min_len) {
            let ord = cmp_t(_.entries[i].key, other.entries[i].key);
            if (ord != CmpOrdering.Equal) {
                return ord;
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
    // Migrated `set::slice::impl_index!` range-indexing methods
    // ------------------------------------------------------------------------

    /// Index by `usize` returning the value at `idx` (mirrors `Index<usize> for set::Slice`).
    pub fn indexUsize(idx: usize): T? {
        return _.getIndex(idx);
    }

    /// Index by half-open range `start..end` (migrated from `impl_index!(Range<usize>)`).
    pub fn indexRange(start: usize, end: usize): SetSlice<T>? {
        return _.getRange(RangeSpec.range(start, end));
    }

    /// Index by open-ended range `start..` (migrated from `impl_index!(RangeFrom<usize>)`).
    pub fn indexRangeFrom(start: usize): SetSlice<T>? {
        return _.getRange(RangeSpec.rangeFrom(start));
    }

    /// Index by `..end` (migrated from `impl_index!(RangeTo<usize>)`).
    pub fn indexRangeTo(end: usize): SetSlice<T>? {
        return _.getRange(RangeSpec.rangeTo(end));
    }

    /// Index by full range `..` (migrated from `impl_index!(RangeFull)`).
    pub fn indexRangeFull(): SetSlice<T> {
        return SetSlice<T>.fromSlice(_.entries);
    }

    /// Index by inclusive range `start..=end` (migrated from `impl_index!(RangeInclusive<usize>)`).
    pub fn indexRangeInclusive(start: usize, end: usize): SetSlice<T>? {
        return _.getRange(RangeSpec.rangeInclusive(start, end));
    }

    /// Index by inclusive upper range `..=end` (migrated from `impl_index!(RangeToInclusive<usize>)`).
    pub fn indexRangeToInclusive(end: usize): SetSlice<T>? {
        return _.getRange(RangeSpec.rangeToInclusive(end));
    }
}

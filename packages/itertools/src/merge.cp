// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Merge, MergeJoin, KMerge (binary min-heap), and KSmallest/KLargest (binary max-heap)
// (1:1 port from itertools-0.13.0/src/{merge_join.rs, kmerge_impl.rs, k_smallest.rs}).

import {
    Ordering,
    cmpI64,
    SizeHint,
    SliceIter,
    Iterator,
    FusedIterator,
    EitherOrBoth,
    sizeHintAdd,
    sizeHintMax,
} from "./types.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. `FuncLR`, `OrderingOrBool`, `MergeBy`, `Merge`, `MergeJoinBy` (`merge_join.rs`)
// ============================================================================

/// Trait for binary comparison functions taking left and right elements (`merge_join.rs`).
pub trait FuncLR {
    /// Compares left `l` and right `r`, returning an `Ordering`.
    fn compare_lr(*_, l: i64, r: i64): Ordering;
}

/// Trait unifying `Ordering`-returning and `bool`-returning merge predicates (`merge_join.rs`).
pub trait OrderingOrBool {
    /// Returns true if the left element should be chosen first.
    fn left_first(): bool;
    /// Returns true if both elements compare equal (for `MergeJoinBy`).
    fn is_both(): bool;
}

/// Wrapper implementing `OrderingOrBool` for `Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OrderingResult {
    pub ord: Ordering,
}

impl OrderingOrBool for OrderingResult {
    fn left_first(): bool {
        return _.ord != Ordering.Greater;
    }

    fn is_both(): bool {
        return _.ord == Ordering.Equal;
    }
}

/// Wrapper implementing `OrderingOrBool` for `bool` (`a <= b`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoolResult {
    pub flag: bool,
}

impl OrderingOrBool for BoolResult {
    fn left_first(): bool {
        return _.flag;
    }

    fn is_both(): bool {
        return false;
    }
}

/// Default `<=` predicate for `Merge` (`merge_join.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MergeLte {
    pub _marker: u8,
}

impl FuncLR for MergeLte {
    fn compare_lr(*_, l: i64, r: i64): Ordering {
        return cmpI64(l, r);
    }
}

/// Default `<=` comparison function for `Merge`.
pub fn defaultLte(a: i64, b: i64): bool {
    return a <= b;
}

/// An iterator adaptor that merges two ascending-sorted iterators according to `is_first`
/// (`merge_join.rs`: `MergeBy`).
@[Copy, Clone, Debug]
pub struct MergeBy {
    pub left: SliceIter,
    pub right: SliceIter,
    pub left_peek: i64?,
    pub right_peek: i64?,
    pub is_first: fn(i64, i64): bool,

    /// Creates a new `MergeBy` adaptor over `a` and `b`.
    pub static fn new(a: SliceIter, b: SliceIter, is_first: fn(i64, i64): bool): MergeBy {
        return MergeBy {
            left: a,
            right: b,
            left_peek: null,
            right_peek: null,
            is_first: is_first,
        };
    }

    /// Yields the next merged element in sorted order.
    pub fn next(*_): i64? {
        if (_.left_peek == null) {
            _.left_peek = _.left.next();
        }
        if (_.right_peek == null) {
            _.right_peek = _.right.next();
        }
        if (lv := _.left_peek) {
            if (rv := _.right_peek) {
                if ((_.is_first)(lv, rv)) {
                    _.left_peek = null;
                    return lv;
                } else {
                    _.right_peek = null;
                    return rv;
                }
            }
            _.left_peek = null;
            return lv;
        }
        if (rv := _.right_peek) {
            _.right_peek = null;
            return rv;
        }
        return null;
    }

    /// Returns the combined size hint.
    pub fn size_hint(): SizeHint {
        let extra_l: usize = if (_.left_peek != null) 1 else 0;
        let extra_r: usize = if (_.right_peek != null) 1 else 0;
        let base = sizeHintAdd(_.left.size_hint(), _.right.size_hint());
        let hi: usize? = null;
        if (u := base.upper) {
            hi = u + extra_l + extra_r;
        }
        return SizeHint.new(base.lower + extra_l + extra_r, hi);
    }
}

impl Iterator for MergeBy {
    fn next(*_): i64? {
        if (_.left_peek == null) {
            _.left_peek = _.left.next();
        }
        if (_.right_peek == null) {
            _.right_peek = _.right.next();
        }
        if (lv := _.left_peek) {
            if (rv := _.right_peek) {
                if ((_.is_first)(lv, rv)) {
                    _.left_peek = null;
                    return lv;
                }
                _.right_peek = null;
                return rv;
            }
            _.left_peek = null;
            return lv;
        }
        if (rv := _.right_peek) {
            _.right_peek = null;
            return rv;
        }
        return null;
    }

    fn size_hint(): SizeHint {
        let extra: usize = (if (_.left_peek != null) 1 else 0) + (if (_.right_peek != null) 1 else 0);
        let base = sizeHintAdd(_.left.size_hint(), _.right.size_hint());
        let hi: usize? = null;
        if (u := base.upper) {
            hi = u + extra;
        }
        return SizeHint.new(base.lower + extra, hi);
    }
}

impl FusedIterator for MergeBy {
    fn is_fused(): bool {
        return true;
    }
}

/// Convenience `Merge` wrapper using ascending `<=` order (`merge_join.rs`).
@[Copy, Clone, Debug]
pub struct Merge {
    pub inner: MergeBy,

    /// Creates a new `Merge` over `a` and `b`.
    pub static fn new(a: SliceIter, b: SliceIter): Merge {
        return Merge { inner: MergeBy.new(a, b, defaultLte) };
    }

    /// Yields the next merged element.
    pub fn next(*_): i64? {
        return _.inner.next();
    }

    /// Returns the combined size hint.
    pub fn size_hint(): SizeHint {
        return _.inner.size_hint();
    }
}

/// An iterator adaptor that merges two sorted iterators into `EitherOrBoth<i64, i64>`,
/// yielding `Both(l, r)` when `cmp(l, r) == Ordering.Equal` (`merge_join.rs`: `MergeJoinBy`).
@[Copy, Clone, Debug]
pub struct MergeJoinBy {
    pub left: SliceIter,
    pub right: SliceIter,
    pub left_peek: i64?,
    pub right_peek: i64?,
    pub cmp: fn(i64, i64): Ordering,

    /// Creates a new `MergeJoinBy` adaptor.
    pub static fn new(a: SliceIter, b: SliceIter, cmp: fn(i64, i64): Ordering): MergeJoinBy {
        return MergeJoinBy {
            left: a,
            right: b,
            left_peek: null,
            right_peek: null,
            cmp: cmp,
        };
    }

    /// Yields the next `EitherOrBoth<i64, i64>`.
    pub fn next(*_): EitherOrBoth<i64, i64>? {
        if (_.left_peek == null) {
            _.left_peek = _.left.next();
        }
        if (_.right_peek == null) {
            _.right_peek = _.right.next();
        }
        if (lv := _.left_peek) {
            if (rv := _.right_peek) {
                let ord = (_.cmp)(lv, rv);
                if (ord == Ordering.Less) {
                    _.left_peek = null;
                    return EitherOrBoth<i64, i64>.make_left(lv);
                }
                if (ord == Ordering.Greater) {
                    _.right_peek = null;
                    return EitherOrBoth<i64, i64>.make_right(rv);
                }
                _.left_peek = null;
                _.right_peek = null;
                return EitherOrBoth<i64, i64>.make_both(lv, rv);
            }
            _.left_peek = null;
            return EitherOrBoth<i64, i64>.make_left(lv);
        }
        if (rv := _.right_peek) {
            _.right_peek = null;
            return EitherOrBoth<i64, i64>.make_right(rv);
        }
        return null;
    }

    /// Returns `(max(lo_l, lo_r), hi_l + hi_r)`.
    pub fn size_hint(): SizeHint {
        let l_sh = _.left.size_hint();
        let r_sh = _.right.size_hint();
        let max_lo = sizeHintMax(l_sh, r_sh).lower;
        let sum_hi = sizeHintAdd(l_sh, r_sh).upper;
        return SizeHint.new(max_lo, sum_hi);
    }
}

// ============================================================================
// 2. `KMergePredicate`, `HeadTail`, `KMergeBy`, `KMerge` (`kmerge_impl.rs`)
// ============================================================================

/// Predicate trait for k-way merging (`kmerge_impl.rs`).
pub trait KMergePredicate {
    /// Returns true if `a` should come before `b` in the merged output.
    fn kmerge_pred(*_, a: i64, b: i64): bool;
}

/// Default `<` predicate for `KMerge` (`kmerge_impl.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KMergeByLt {
    pub _marker: u8,
}

impl KMergePredicate for KMergeByLt {
    fn kmerge_pred(*_, a: i64, b: i64): bool {
        return a < b;
    }
}

/// Default `<` comparator function for `KMerge`.
pub fn defaultLt(a: i64, b: i64): bool {
    return a < b;
}

/// Iterator wrapper storing its peeked head element alongside its tail (`kmerge_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct HeadTail {
    pub head: i64,
    pub tail: SliceIter,

    /// Advances `tail` into `head`. Returns true if another element existed.
    pub fn next(*_): bool {
        if (v := _.tail.next()) {
            _.head = v;
            return true;
        }
        return false;
    }
}

/// Sifts down element at `index` in a binary min-heap of `HeadTail` entries (`kmerge_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
pub fn heapSiftDown(
    heap: []HeadTail,
    heap_len: usize,
    start_idx: usize,
    less_than: fn(i64, i64): bool
) {
    let pos = start_idx;
    while (true) {
        let left = 2 * pos + 1;
        if (left >= heap_len) {
            break;
        }
        let right = left + 1;
        let smallest = left;
        if (right < heap_len && less_than(heap[right].head, heap[left].head)) {
            smallest = right;
        }
        if (less_than(heap[smallest].head, heap[pos].head)) {
            let tmp = heap[pos];
            heap[pos] = heap[smallest];
            heap[smallest] = tmp;
            pos = smallest;
        } else {
            break;
        }
    }
}

/// An iterator adaptor that merges up to 64 sorted iterators in O(N log K) using a binary min-heap
/// (`kmerge_impl.rs`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct KMergeBy {
    pub heap: [64]HeadTail,
    pub heap_len: usize,
    pub less_than: fn(i64, i64): bool,

    /// Creates a new `KMergeBy` from a slice of sorted `SliceIter`s.
    pub static fn new(iters: []const SliceIter, less_than: fn(i64, i64): bool): KMergeBy {
        let km = KMergeBy {
            heap: [HeadTail { head: 0, tail: SliceIter.empty() }; 64],
            heap_len: 0,
            less_than: less_than,
        };
        let i: usize = 0;
        while (i < iters.len && km.heap_len < 64) {
            let it = iters[i].clone_iter();
            if (h := it.next()) {
                km.heap[km.heap_len] = HeadTail { head: h, tail: it };
                km.heap_len = km.heap_len + 1;
            }
            i = i + 1;
        }
        if (km.heap_len > 1) {
            let idx = km.heap_len / 2;
            while (idx > 0) {
                idx = idx - 1;
                heapSiftDown(km.heap[0..km.heap_len], km.heap_len, idx, less_than);
            }
        }
        return km;
    }

    /// Yields the globally smallest element across all K streams.
    pub fn next(*_): i64? {
        if (_.heap_len == 0) {
            return null;
        }
        let result = _.heap[0].head;
        if (_.heap[0].next()) {
            heapSiftDown(_.heap[0.._.heap_len], _.heap_len, 0, _.less_than);
        } else {
            _.heap_len = _.heap_len - 1;
            if (_.heap_len > 0) {
                _.heap[0] = _.heap[_.heap_len];
                heapSiftDown(_.heap[0.._.heap_len], _.heap_len, 0, _.less_than);
            }
        }
        return result;
    }

    /// Returns the combined size hint across all active heap entries.
    pub fn size_hint(): SizeHint {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.heap_len) {
            total = total + 1 + _.heap[i].tail.len();
            i = i + 1;
        }
        return SizeHint.exact(total);
    }
}

@cfg(FEATURE_USE_ALLOC)
impl Iterator for KMergeBy {
    fn next(*_): i64? {
        if (_.heap_len == 0) {
            return null;
        }
        let result = _.heap[0].head;
        if (_.heap[0].next()) {
            heapSiftDown(_.heap[0.._.heap_len], _.heap_len, 0, _.less_than);
        } else {
            _.heap_len = _.heap_len - 1;
            if (_.heap_len > 0) {
                _.heap[0] = _.heap[_.heap_len];
                heapSiftDown(_.heap[0.._.heap_len], _.heap_len, 0, _.less_than);
            }
        }
        return result;
    }

    fn size_hint(): SizeHint {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.heap_len) {
            total = total + 1 + _.heap[i].tail.len();
            i = i + 1;
        }
        return SizeHint.exact(total);
    }
}

/// Ascending k-way merge adaptor (`kmerge_impl.rs`: `KMerge`).
@cfg(FEATURE_USE_ALLOC)
@[Copy, Clone, Debug]
pub struct KMerge {
    pub inner: KMergeBy,

    /// Creates a new ascending `KMerge`.
    pub static fn new(iters: []const SliceIter): KMerge {
        return KMerge { inner: KMergeBy.new(iters, defaultLt) };
    }

    /// Yields the next smallest element.
    pub fn next(*_): i64? {
        return _.inner.next();
    }

    /// Returns exact size hint.
    pub fn size_hint(): SizeHint {
        return _.inner.size_hint();
    }
}

// ============================================================================
// 3. `k_smallest` / `k_largest` Binary Max-Heap (`k_smallest.rs`)
// ============================================================================

/// Restores the max-heap property downward from `pos` (`k_smallest.rs::sift_down`).
@cfg(FEATURE_USE_ALLOC)
pub fn kSmallestSiftDown(
    heap: []i64,
    heap_len: usize,
    start_pos: usize,
    is_less: fn(i64, i64): bool
) {
    let pos = start_pos;
    while (true) {
        let left = 2 * pos + 1;
        if (left >= heap_len) {
            break;
        }
        let right = left + 1;
        let largest = left;
        if (right < heap_len && is_less(heap[left], heap[right])) {
            largest = right;
        }
        if (is_less(heap[pos], heap[largest])) {
            let tmp = heap[pos];
            heap[pos] = heap[largest];
            heap[largest] = tmp;
            pos = largest;
        } else {
            break;
        }
    }
}

/// In-place heapsort of a max-heap into ascending order according to `is_less`.
@cfg(FEATURE_USE_ALLOC)
pub fn sortMaxHeapAscending(heap: []i64, heap_len: usize, is_less: fn(i64, i64): bool) {
    let end = heap_len;
    while (end > 1) {
        end = end - 1;
        let tmp = heap[0];
        heap[0] = heap[end];
        heap[end] = tmp;
        kSmallestSiftDown(heap, end, 0, is_less);
    }
}

/// Finds the `k` smallest elements of `data` in O(N log K) time and O(K) space,
/// writing them in sorted ascending order into `out` (`k_smallest.rs`).
/// Returns the number of elements written (`min(k, data.len, out.len)`).
@cfg(FEATURE_USE_ALLOC)
pub fn kSmallestGeneral(
    data: []const i64,
    k: usize,
    is_less: fn(i64, i64): bool,
    out: []i64
): usize {
    if (k == 0 || data.len == 0 || out.len == 0) {
        return 0;
    }
    let cap = if (k < out.len) k else out.len;
    let heap_len: usize = 0;
    let i: usize = 0;
    while (i < data.len && heap_len < cap) {
        out[heap_len] = data[i];
        heap_len = heap_len + 1;
        i = i + 1;
    }
    if (heap_len > 1) {
        let idx = heap_len / 2;
        while (idx > 0) {
            idx = idx - 1;
            kSmallestSiftDown(out, heap_len, idx, is_less);
        }
    }
    while (i < data.len) {
        if (is_less(data[i], out[0])) {
            out[0] = data[i];
            kSmallestSiftDown(out, heap_len, 0, is_less);
        }
        i = i + 1;
    }
    sortMaxHeapAscending(out, heap_len, is_less);
    return heap_len;
}

/// Convenience comparator `a > b` for `kLargest`.
pub fn defaultGt(a: i64, b: i64): bool {
    return a > b;
}

/// Returns the `k` smallest elements of `data` in ascending order (`Itertools::k_smallest`).
@cfg(FEATURE_USE_ALLOC)
pub fn kSmallest(data: []const i64, k: usize, out: []i64): usize {
    return kSmallestGeneral(data, k, defaultLt, out);
}

/// Returns the `k` largest elements of `data` in descending order (`Itertools::k_largest`).
@cfg(FEATURE_USE_ALLOC)
pub fn kLargest(data: []const i64, k: usize, out: []i64): usize {
    return kSmallestGeneral(data, k, defaultGt, out);
}

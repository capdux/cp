// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// The flagship `Itertools` trait and concrete `Iter` implementation covering all
// combinator, consumer, sorting, extrema, folding, and grouping methods from `src/lib.rs`
// (1:1 port from itertools-0.13.0/src/lib.rs).

import {
    Ordering,
    cmpI64,
    SizeHint,
    SliceIter,
    PairI64,
    Either,
    EitherOrBoth,
    MinMaxResult,
    FoldWhile,
    Position,
    WithPosition,
    ExactlyOneError,
    ExactlyOneResult,
    minmaxBySlice,
    extremaSetImpl,
    copyStrToBuf,
    saturatingSub,
} from "./types.cp";
import {
    TeeBuffer,
    TeePair,
    Tee,
    Range,
    RangeFrom,
    RangeTo,
    RangeFull,
    RangeInclusive,
    RangeToInclusive,
    IteratorIndex,
} from "./sources.cp";
import {
    MultiPeek,
    PeekNth,
    PeekingTakeWhile,
    TakeWhileRef,
    TakeWhileInclusive,
} from "./peeking.cp";
import {
    Interleave,
    InterleaveShortest,
    Intersperse,
    IntersperseWith,
    PadUsing,
    Batching,
    Positions,
    Update,
    MapIntoF64,
} from "./adaptors.cp";
import {
    CoalesceOutcome,
    Coalesce,
    Dedup,
    DedupBy,
    DedupWithCount,
    DedupByWithCount,
    Unique,
    UniqueBy,
    Duplicates,
    DuplicatesBy,
    SeenKeySet,
} from "./coalesce_unique.cp";
import {
    Merge,
    MergeBy,
    MergeJoinBy,
    kSmallest,
    kSmallestGeneral,
    kLargest,
} from "./merge.cp";
import {
    Product,
    Combinations,
    CombinationsWithReplacement,
    Permutations,
    Powerset,
    Tuple2Combination,
    Tuple3Combination,
    Tuple4Combination,
} from "./combinatorics.cp";
import {
    FixedTuple,
    Tuples,
    TupleWindows,
    CircularTupleWindows,
} from "./tuples.cp";
import {
    ZipLongest,
    ZipEq,
} from "./zip_unzip.cp";
import {
    ChunkBy,
    IntoChunks,
    KeyValueMap,
    GroupMap,
    GroupingMap,
    intoGroupMapBy,
} from "./grouping.cp";
import {
    Format,
    FormatWith,
    writeDecimalI64,
} from "./format_macros.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

// ============================================================================
// 1. Auxiliary Result Types for `Itertools` Methods
// ============================================================================

/// Result of `Itertools::all_equal_value` (`lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllEqualValueResult {
    /// True if all elements were equal (and at least one existed).
    pub is_ok: bool,
    /// The common value when `is_ok == true`.
    pub value: i64,
    /// True if the iterator was empty (`Err(None)`).
    pub was_empty: bool,
    /// First differing pair `(first, second)` when `is_ok == false && !was_empty`.
    pub mismatch_first: i64,
    pub mismatch_second: i64,
}

/// Result of `Itertools::at_most_one` (`lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtMostOneResult {
    /// True if 0 or 1 elements were found (`Ok(Option<i64>)`).
    pub is_ok: bool,
    /// The single value if exactly 1 element existed.
    pub value: i64?,
    /// First two elements if >= 2 elements existed.
    pub first: i64,
    pub second: i64,
}

/// Result of `Itertools::find_position` (`lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FindPositionResult {
    pub index: usize,
    pub value: i64,
}

/// Result of `Itertools::position_minmax` (`lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PositionMinMaxResult {
    pub empty: bool,
    pub min_pos: usize,
    pub max_pos: usize,
}

/// Result of `Itertools::partition_map` (`lib.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PartitionMapCounts {
    pub left_count: usize,
    pub right_count: usize,
}

/// Result of `Itertools::all_equal_num` / `tree_reduce` helper stack frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TreeReduceSlot {
    pub has_val: bool,
    pub value: i64,
}

// ============================================================================
// 2. Flagship `Itertools` Trait (`lib.rs`)
// ============================================================================

/// An `Iterator` blanket-style extension trait providing extra adaptors,
/// combinators, sorting, extrema, grouping, and folding methods
/// (1:1 parity with `itertools::Itertools` in `src/lib.rs`).
pub trait Itertools {
    /// Alternates elements from `self` and `other` until both run out.
    fn interleave(other: SliceIter): Interleave;

    /// Alternates elements from `self` and `other` until one runs out.
    fn interleave_shortest(other: SliceIter): InterleaveShortest;

    /// Inserts `element` between adjacent items.
    fn intersperse(element: i64): Intersperse;

    /// Inserts closure-generated separators between adjacent items.
    fn intersperse_with(f: fn(): i64): IntersperseWith;

    /// Zips `self` and `other` until both are exhausted, yielding `EitherOrBoth`.
    fn zip_longest(other: SliceIter): ZipLongest;

    /// Zips `self` and `other`, flagging length mismatches.
    fn zip_eq(other: SliceIter): ZipEq;

    /// Batches arbitrary elements via closure `f`.
    fn batching(f: fn(*SliceIter): i64?): Batching;

    /// Groups consecutive elements with equal keys (`chunk_by`).
    fn chunk_by(key_fn: fn(i64): i64): ChunkBy;

    /// Yields contiguous fixed-size chunks (`chunks`).
    fn chunks(size: usize): IntoChunks;

    /// Groups elements into non-overlapping `k`-tuples (`tuples`).
    fn tuples(k: usize): Tuples;

    /// Yields contiguous sliding windows of size `k` (`tuple_windows`).
    fn tuple_windows(k: usize): TupleWindows;

    /// Yields wrap-around circular windows of size `k` (`circular_tuple_windows`).
    fn circular_tuple_windows(k: usize): CircularTupleWindows;

    /// Merges two ascending sorted iterators (`merge`).
    fn merge(other: SliceIter): Merge;

    /// Merges two sorted iterators using custom comparator (`merge_by`).
    fn merge_by(other: SliceIter, is_first: fn(i64, i64): bool): MergeBy;

    /// Merges and joins two sorted iterators into `EitherOrBoth` (`merge_join_by`).
    fn merge_join_by(other: SliceIter, cmp: fn(i64, i64): Ordering): MergeJoinBy;

    /// 2-way Cartesian product (`cartesian_product`).
    fn cartesian_product(other: SliceIter): Product;

    /// Merges adjacent elements using `f` (`coalesce`).
    fn coalesce(f: fn(i64, i64): CoalesceOutcome): Coalesce;

    /// Removes consecutive duplicates (`dedup`).
    fn dedup(): Dedup;

    /// Removes consecutive duplicates matching `pred` (`dedup_by`).
    fn dedup_by(pred: fn(i64, i64): bool): DedupBy;

    /// Removes consecutive duplicates with run-length counts (`dedup_with_count`).
    fn dedup_with_count(): DedupWithCount;

    /// Removes consecutive duplicates matching `pred` with counts (`dedup_by_with_count`).
    fn dedup_by_with_count(pred: fn(i64, i64): bool): DedupByWithCount;

    /// Filters out previously seen elements (`unique`).
    fn unique(): Unique;

    /// Filters out elements with previously seen keys (`unique_by`).
    fn unique_by(key_fn: fn(i64): i64): UniqueBy;

    /// Yields elements that appear more than once (`duplicates`).
    fn duplicates(): Duplicates;

    /// Yields elements whose key appears more than once (`duplicates_by`).
    fn duplicates_by(key_fn: fn(i64): i64): DuplicatesBy;

    /// Takes elements while `pred` holds, including the first failing element (`take_while_inclusive`).
    fn take_while_inclusive(pred: fn(i64): bool): TakeWhileInclusive;

    /// Pads the iterator to at least `min_len` elements using `filler` (`pad_using`).
    fn pad_using(min_len: usize, filler: fn(usize): i64): PadUsing;

    /// Wraps each element in `Position<i64>` (`with_position`).
    fn with_position(): WithPosition;

    /// Yields 0-based indices of elements matching `pred` (`positions`).
    fn positions(pred: fn(i64): bool): Positions;

    /// Applies an in-place mutator to each element before yielding (`update`).
    fn update(updater: fn(*i64)): Update;

    /// Yields all `k`-combinations without replacement (`combinations`).
    fn combinations(k: usize): Combinations;

    /// Yields all `k`-combinations with replacement (`combinations_with_replacement`).
    fn combinations_with_replacement(k: usize): CombinationsWithReplacement;

    /// Yields all `k`-permutations (`permutations`).
    fn permutations(k: usize): Permutations;

    /// Yields all subsets in increasing size order (`powerset`).
    fn powerset(): Powerset;

    /// Creates a `MultiPeek` lookahead adaptor (`multipeek`).
    fn multipeek(): MultiPeek;

    /// Creates a `PeekNth` random-lookahead adaptor (`peek_nth`).
    fn peek_nth(): PeekNth;

    /// Creates a lazy `Format` adaptor (`format`).
    fn format(sep: string): Format;

    /// Creates a lazy `FormatWith` adaptor (`format_with`).
    fn format_with(sep: string, formatter: fn(i64, []u8, usize): usize): FormatWith;

    /// Converts elements to `f64` (`map_into`).
    fn map_into_f64(): MapIntoF64;

    /// Returns true if all elements are equal (`all_equal`).
    fn all_equal(*_): bool;

    /// Returns the common value if all elements are equal (`all_equal_value`).
    fn all_equal_value(*_): AllEqualValueResult;

    /// Returns true if all elements are distinct (`all_unique`).
    fn all_unique(*_): bool;

    /// Returns `Ok(v)` iff the iterator has exactly 1 element (`exactly_one`).
    fn exactly_one(*_): ExactlyOneResult;

    /// Returns `Ok(v?)` iff the iterator has 0 or 1 elements (`at_most_one`).
    fn at_most_one(*_): AtMostOneResult;

    /// Finds the first element matching `pred`, or returns the first element (`find_or_first`).
    fn find_or_first(*_, pred: fn(i64): bool): i64?;

    /// Finds the first element matching `pred`, or returns the last element (`find_or_last`).
    fn find_or_last(*_, pred: fn(i64): bool): i64?;

    /// Finds the first element matching `pred` along with its index (`find_position`).
    fn find_position(*_, pred: fn(i64): bool): FindPositionResult?;

    /// Returns true if `target` is in the iterator (`contains`).
    fn contains(*_, target: i64): bool;

    /// Computes `MinMaxResult` in a single pass (`minmax`).
    fn minmax(*_): MinMaxResult;

    /// Computes `MinMaxResult` with custom comparator (`minmax_by`).
    fn minmax_by(*_, cmp: fn(i64, i64): Ordering): MinMaxResult;

    /// Computes `MinMaxResult` by key function (`minmax_by_key`).
    fn minmax_by_key(*_, key_fn: fn(i64): i64): MinMaxResult;

    /// Returns index of the minimum element (`position_min`).
    fn position_min(*_): usize?;

    /// Returns index of the maximum element (`position_max`).
    fn position_max(*_): usize?;

    /// Returns indices of minimum and maximum elements (`position_minmax`).
    fn position_minmax(*_): PositionMinMaxResult;

    /// Short-circuiting fold controlled by `FoldWhile` (`fold_while`).
    fn fold_while(*_, init: i64, f: fn(i64, i64): FoldWhile<i64>): FoldWhile<i64>;

    /// Balanced binary-tree reduction in O(N) with O(log N) stack (`tree_reduce`).
    fn tree_reduce(*_, f: fn(i64, i64): i64): i64?;

    /// Deprecated alias for `tree_reduce` (`tree_fold1`).
    fn tree_fold1(*_, f: fn(i64, i64): i64): i64?;

    /// Counts occurrences of each distinct element (`counts`).
    fn counts(*_): KeyValueMap;

    /// Counts occurrences grouped by `key_fn` (`counts_by`).
    fn counts_by(*_, key_fn: fn(i64): i64): KeyValueMap;

    /// Collects elements into a `GroupMap` keyed by `key_fn` (`into_group_map_by`).
    fn into_group_map_by(*_, key_fn: fn(i64): i64): GroupMap;

    /// Wraps this iterator in a `GroupingMap` keyed by `key_fn` (`into_grouping_map_by`).
    fn into_grouping_map_by(key_fn: fn(i64): i64): GroupingMap;

    /// Joins decimal representations separated by `sep` into `out` (`join`).
    fn join(*_, sep: string, out: []u8): usize;

    /// Drops the first `n` elements (`dropping`).
    fn dropping(n: usize): SliceIter;

    /// Drops the last `n` elements (`dropping_back`).
    fn dropping_back(n: usize): SliceIter;

    /// Collects the last `n` elements into `out` (`tail`).
    fn tail(*_, n: usize, out: []i64): usize;

    /// Collects all elements into `out` and returns the count written (`collect_vec`).
    fn collect_vec(*_, out: []i64): usize;

    /// Pulls the next `k` elements into a `FixedTuple` (`next_tuple`).
    fn next_tuple(*_, k: usize): FixedTuple?;

    /// Overwrites elements of `dst` with elements from `self`, returning count written (`set_from`).
    fn set_from(*_, dst: []i64): usize;
}

// ============================================================================
// 3. Sorting Helpers (Stable Insertion/Merge + Unstable Heapsort)
// ============================================================================

/// Stable in-place sort of `buf[0..n]` using comparator `cmp`.
@cfg(FEATURE_USE_ALLOC)
pub fn sortSliceBy(buf: []i64, n: usize, cmp: fn(i64, i64): Ordering) {
    let i: usize = 1;
    while (i < n) {
        let key = buf[i];
        let j = i;
        while (j > 0 && cmp(key, buf[j - 1]) == Ordering.Less) {
            buf[j] = buf[j - 1];
            j = j - 1;
        }
        buf[j] = key;
        i = i + 1;
    }
}

/// Stable in-place sort of `buf[0..n]` by `key_fn`.
@cfg(FEATURE_USE_ALLOC)
pub fn sortSliceByKey(buf: []i64, n: usize, key_fn: fn(i64): i64) {
    let i: usize = 1;
    while (i < n) {
        let item = buf[i];
        let item_key = key_fn(item);
        let j = i;
        while (j > 0 && item_key < key_fn(buf[j - 1])) {
            buf[j] = buf[j - 1];
            j = j - 1;
        }
        buf[j] = item;
        i = i + 1;
    }
}

/// Unstable in-place heapsort sift-down helper.
@cfg(FEATURE_USE_ALLOC)
pub fn siftDownCmp(buf: []i64, heap_len: usize, start_pos: usize, cmp: fn(i64, i64): Ordering) {
    let pos = start_pos;
    while (true) {
        let left = 2 * pos + 1;
        if (left >= heap_len) {
            break;
        }
        let right = left + 1;
        let largest = left;
        if (right < heap_len && cmp(buf[left], buf[right]) == Ordering.Less) {
            largest = right;
        }
        if (cmp(buf[pos], buf[largest]) == Ordering.Less) {
            let tmp = buf[pos];
            buf[pos] = buf[largest];
            buf[largest] = tmp;
            pos = largest;
        } else {
            break;
        }
    }
}

/// Unstable O(N log N) in-place heapsort using comparator `cmp`.
@cfg(FEATURE_USE_ALLOC)
pub fn sortUnstableBy(buf: []i64, n: usize, cmp: fn(i64, i64): Ordering) {
    if (n <= 1) {
        return;
    }
    let idx = n / 2;
    while (idx > 0) {
        idx = idx - 1;
        siftDownCmp(buf, n, idx, cmp);
    }
    let end = n;
    while (end > 1) {
        end = end - 1;
        let tmp = buf[0];
        buf[0] = buf[end];
        buf[end] = tmp;
        siftDownCmp(buf, end, 0, cmp);
    }
}

// ============================================================================
// 4. Concrete `Iter` Wrapper Implementing `Itertools`
// ============================================================================

/// Concrete wrapper around `SliceIter` implementing the complete `Itertools` trait
/// plus additional sorting, extrema-set, partitioning, and range-indexing helpers.
@[Copy, Clone, Debug]
pub struct Iter {
    pub inner: SliceIter,

    /// Wraps a slice `data` in an `Iter`.
    pub static fn from_slice(data: []const i64): Iter {
        return Iter { inner: SliceIter.new(data) };
    }

    /// Wraps an existing `SliceIter` in an `Iter`.
    pub static fn from_iter(it: SliceIter): Iter {
        return Iter { inner: it };
    }

    /// Advances the underlying iterator.
    pub fn next(*_): i64? {
        return _.inner.next();
    }

    /// Advances from the back.
    pub fn next_back(*_): i64? {
        return _.inner.next_back();
    }

    /// Exact remaining length.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Collects and sorts elements in ascending order into `out` (`Itertools::sorted`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn sorted(*_, out: []i64): usize {
        let n = _.collect_vec(out);
        sortSliceBy(out, n, cmpI64);
        return n;
    }

    /// Collects and sorts elements using `cmp` into `out` (`Itertools::sorted_by`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn sorted_by(*_, cmp: fn(i64, i64): Ordering, out: []i64): usize {
        let n = _.collect_vec(out);
        sortSliceBy(out, n, cmp);
        return n;
    }

    /// Collects and sorts elements by `key_fn` into `out` (`Itertools::sorted_by_key`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn sorted_by_key(*_, key_fn: fn(i64): i64, out: []i64): usize {
        let n = _.collect_vec(out);
        sortSliceByKey(out, n, key_fn);
        return n;
    }

    /// Collects and unstable-sorts elements in ascending order (`Itertools::sorted_unstable`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn sorted_unstable(*_, out: []i64): usize {
        let n = _.collect_vec(out);
        sortUnstableBy(out, n, cmpI64);
        return n;
    }

    /// Collects and unstable-sorts elements using `cmp` (`Itertools::sorted_unstable_by`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn sorted_unstable_by(*_, cmp: fn(i64, i64): Ordering, out: []i64): usize {
        let n = _.collect_vec(out);
        sortUnstableBy(out, n, cmp);
        return n;
    }

    /// Returns the `k` smallest elements into `out` (`Itertools::k_smallest`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn k_smallest(*_, k: usize, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return kSmallest(s, k, out);
    }

    /// Returns the `k` smallest elements by `is_less` into `out` (`Itertools::k_smallest_by`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn k_smallest_by(*_, k: usize, is_less: fn(i64, i64): bool, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return kSmallestGeneral(s, k, is_less, out);
    }

    /// Returns the `k` largest elements into `out` (`Itertools::k_largest`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn k_largest(*_, k: usize, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return kLargest(s, k, out);
    }

    /// Returns all elements equal to the minimum into `out` (`Itertools::min_set`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn min_set(*_, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return extremaSetImpl(s, false, cmpI64, out);
    }

    /// Returns all elements equal to the maximum into `out` (`Itertools::max_set`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn max_set(*_, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return extremaSetImpl(s, true, cmpI64, out);
    }

    /// Partitions elements using `f` returning `Either<i64, i64>` into `out_left` and `out_right`
    /// (`Itertools::partition_map`).
    pub fn partition_map(
        *_,
        f: fn(i64): Either<i64, i64>,
        out_left: []i64,
        out_right: []i64
    ): PartitionMapCounts {
        let lc: usize = 0;
        let rc: usize = 0;
        while (v := _.inner.next()) {
            let e = f(v);
            if (lv := e.left()) {
                if (lc < out_left.len) {
                    out_left[lc] = lv;
                    lc = lc + 1;
                }
            } else if (rv := e.right()) {
                if (rc < out_right.len) {
                    out_right[rc] = rv;
                    rc = rc + 1;
                }
            }
        }
        return PartitionMapCounts { left_count: lc, right_count: rc };
    }

    /// Slices the iterator using a `Range` (`Itertools::get`).
    pub fn get_range(r: Range): SliceIter {
        return r.index_iter(_.inner);
    }

    /// Slices the iterator using a `RangeFrom` (`Itertools::get`).
    pub fn get_range_from(r: RangeFrom): SliceIter {
        return r.index_iter(_.inner);
    }

    /// Slices the iterator using a `RangeTo` (`Itertools::get`).
    pub fn get_range_to(r: RangeTo): SliceIter {
        return r.index_iter(_.inner);
    }

    /// Slices the iterator using a `RangeInclusive` (`Itertools::get`).
    pub fn get_range_inclusive(r: RangeInclusive): SliceIter {
        return r.index_iter(_.inner);
    }

    /// Returns a 2-tuple combination iterator (`Itertools::tuple_combinations`).
    pub fn tuple_combinations2(): Tuple2Combination {
        return Tuple2Combination.new(_.inner);
    }

    /// Returns a 3-tuple combination iterator (`Itertools::tuple_combinations`).
    pub fn tuple_combinations3(): Tuple3Combination {
        return Tuple3Combination.new(_.inner);
    }

    /// Returns a 4-tuple combination iterator (`Itertools::tuple_combinations`).
    pub fn tuple_combinations4(): Tuple4Combination {
        return Tuple4Combination.new(_.inner);
    }

    /// Splits this iterator into two independent `Tee` streams backed by `buf` (`Itertools::tee`).
    @cfg(FEATURE_USE_ALLOC)
    pub fn tee(buf: *TeeBuffer): TeePair {
        buf.* = TeeBuffer.new(_.inner);
        return Tee.pair(buf);
    }

    /// Collects all elements into `out` and returns the count written (`Itertools::collect_vec`).
    pub fn collect_vec(*_, out: []i64): usize {
        let n: usize = 0;
        while (n < out.len) {
            if (v := _.inner.next()) {
                out[n] = v;
                n = n + 1;
            } else {
                break;
            }
        }
        return n;
    }
}

impl Itertools for Iter {
    fn interleave(other: SliceIter): Interleave {
        return Interleave.new(_.inner, other);
    }

    fn interleave_shortest(other: SliceIter): InterleaveShortest {
        return InterleaveShortest.new(_.inner, other);
    }

    fn intersperse(element: i64): Intersperse {
        return Intersperse.new(_.inner, element);
    }

    fn intersperse_with(f: fn(): i64): IntersperseWith {
        return IntersperseWith.new(_.inner, f);
    }

    fn zip_longest(other: SliceIter): ZipLongest {
        return ZipLongest.new(_.inner, other);
    }

    fn zip_eq(other: SliceIter): ZipEq {
        return ZipEq.new(_.inner, other);
    }

    fn batching(f: fn(*SliceIter): i64?): Batching {
        return Batching.new(_.inner, f);
    }

    fn chunk_by(key_fn: fn(i64): i64): ChunkBy {
        return ChunkBy.new(_.inner, key_fn);
    }

    fn chunks(size: usize): IntoChunks {
        return IntoChunks.new(_.inner, size);
    }

    fn tuples(k: usize): Tuples {
        return Tuples.new(_.inner, k);
    }

    fn tuple_windows(k: usize): TupleWindows {
        return TupleWindows.new(_.inner, k);
    }

    fn circular_tuple_windows(k: usize): CircularTupleWindows {
        return CircularTupleWindows.new(_.inner, k);
    }

    fn merge(other: SliceIter): Merge {
        return Merge.new(_.inner, other);
    }

    fn merge_by(other: SliceIter, is_first: fn(i64, i64): bool): MergeBy {
        return MergeBy.new(_.inner, other, is_first);
    }

    fn merge_join_by(other: SliceIter, cmp: fn(i64, i64): Ordering): MergeJoinBy {
        return MergeJoinBy.new(_.inner, other, cmp);
    }

    fn cartesian_product(other: SliceIter): Product {
        return Product.new(_.inner, other);
    }

    fn coalesce(f: fn(i64, i64): CoalesceOutcome): Coalesce {
        return Coalesce.new(_.inner, f);
    }

    fn dedup(): Dedup {
        return Dedup.new(_.inner);
    }

    fn dedup_by(pred: fn(i64, i64): bool): DedupBy {
        return DedupBy.new(_.inner, pred);
    }

    fn dedup_with_count(): DedupWithCount {
        return DedupWithCount.new(_.inner);
    }

    fn dedup_by_with_count(pred: fn(i64, i64): bool): DedupByWithCount {
        return DedupByWithCount.new(_.inner, pred);
    }

    fn unique(): Unique {
        return Unique.new(_.inner);
    }

    fn unique_by(key_fn: fn(i64): i64): UniqueBy {
        return UniqueBy.new(_.inner, key_fn);
    }

    fn duplicates(): Duplicates {
        return Duplicates.new(_.inner);
    }

    fn duplicates_by(key_fn: fn(i64): i64): DuplicatesBy {
        return DuplicatesBy.new(_.inner, key_fn);
    }

    fn take_while_inclusive(pred: fn(i64): bool): TakeWhileInclusive {
        return TakeWhileInclusive.new(_.inner, pred);
    }

    fn pad_using(min_len: usize, filler: fn(usize): i64): PadUsing {
        return PadUsing.new(_.inner, min_len, filler);
    }

    fn with_position(): WithPosition {
        return WithPosition.new(_.inner);
    }

    fn positions(pred: fn(i64): bool): Positions {
        return Positions.new(_.inner, pred);
    }

    fn update(updater: fn(*i64)): Update {
        return Update.new(_.inner, updater);
    }

    fn combinations(k: usize): Combinations {
        return Combinations.new(_.inner, k);
    }

    fn combinations_with_replacement(k: usize): CombinationsWithReplacement {
        return CombinationsWithReplacement.new(_.inner, k);
    }

    fn permutations(k: usize): Permutations {
        return Permutations.new(_.inner, k);
    }

    fn powerset(): Powerset {
        return Powerset.new(_.inner);
    }

    fn multipeek(): MultiPeek {
        return MultiPeek.new(_.inner);
    }

    fn peek_nth(): PeekNth {
        return PeekNth.new(_.inner);
    }

    fn format(sep: string): Format {
        return Format.new(sep, _.inner);
    }

    fn format_with(sep: string, formatter: fn(i64, []u8, usize): usize): FormatWith {
        return FormatWith.new(sep, _.inner, formatter);
    }

    fn map_into_f64(): MapIntoF64 {
        return MapIntoF64.new(_.inner);
    }

    fn all_equal(*_): bool {
        if (first := _.inner.next()) {
            while (v := _.inner.next()) {
                if (v != first) {
                    return false;
                }
            }
        }
        return true;
    }

    fn all_equal_value(*_): AllEqualValueResult {
        if (first := _.inner.next()) {
            while (v := _.inner.next()) {
                if (v != first) {
                    return AllEqualValueResult {
                        is_ok: false,
                        value: 0,
                        was_empty: false,
                        mismatch_first: first,
                        mismatch_second: v,
                    };
                }
            }
            return AllEqualValueResult {
                is_ok: true,
                value: first,
                was_empty: false,
                mismatch_first: 0,
                mismatch_second: 0,
            };
        }
        return AllEqualValueResult {
            is_ok: false,
            value: 0,
            was_empty: true,
            mismatch_first: 0,
            mismatch_second: 0,
        };
    }

    fn all_unique(*_): bool {
        let seen = SeenKeySet.new();
        while (v := _.inner.next()) {
            if (!seen.insert(v)) {
                return false;
            }
        }
        return true;
    }

    fn exactly_one(*_): ExactlyOneResult {
        if (first := _.inner.next()) {
            if (second := _.inner.next()) {
                return ExactlyOneResult.make_err(
                    ExactlyOneError.multiple(first, second, _.inner.clone_iter())
                );
            }
            return ExactlyOneResult.make_ok(first);
        }
        return ExactlyOneResult.make_err(ExactlyOneError.empty());
    }

    fn at_most_one(*_): AtMostOneResult {
        if (first := _.inner.next()) {
            if (second := _.inner.next()) {
                return AtMostOneResult {
                    is_ok: false,
                    value: null,
                    first: first,
                    second: second,
                };
            }
            return AtMostOneResult {
                is_ok: true,
                value: first,
                first: 0,
                second: 0,
            };
        }
        return AtMostOneResult {
            is_ok: true,
            value: null,
            first: 0,
            second: 0,
        };
    }

    fn find_or_first(*_, pred: fn(i64): bool): i64? {
        if (first := _.inner.next()) {
            if (pred(first)) {
                return first;
            }
            while (v := _.inner.next()) {
                if (pred(v)) {
                    return v;
                }
            }
            return first;
        }
        return null;
    }

    fn find_or_last(*_, pred: fn(i64): bool): i64? {
        let prev: i64? = null;
        while (v := _.inner.next()) {
            if (pred(v)) {
                return v;
            }
            prev = v;
        }
        return prev;
    }

    fn find_position(*_, pred: fn(i64): bool): FindPositionResult? {
        let idx: usize = 0;
        while (v := _.inner.next()) {
            if (pred(v)) {
                return FindPositionResult { index: idx, value: v };
            }
            idx = idx + 1;
        }
        return null;
    }

    fn contains(*_, target: i64): bool {
        while (v := _.inner.next()) {
            if (v == target) {
                return true;
            }
        }
        return false;
    }

    fn minmax(*_): MinMaxResult {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return minmaxBySlice(s, cmpI64);
    }

    fn minmax_by(*_, cmp: fn(i64, i64): Ordering): MinMaxResult {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        return minmaxBySlice(s, cmp);
    }

    fn minmax_by_key(*_, key_fn: fn(i64): i64): MinMaxResult {
        if (first := _.inner.next()) {
            let min_v = first;
            let min_k = key_fn(first);
            let max_v = first;
            let max_k = min_k;
            let count: usize = 1;
            while (v := _.inner.next()) {
                let k = key_fn(v);
                if (k < min_k) {
                    min_k = k;
                    min_v = v;
                }
                if (k >= max_k) {
                    max_k = k;
                    max_v = v;
                }
                count = count + 1;
            }
            if (count == 1) {
                return MinMaxResult.one_element(first);
            }
            return MinMaxResult.min_max(min_v, max_v);
        }
        return MinMaxResult.no_elements();
    }

    fn position_min(*_): usize? {
        if (first := _.inner.next()) {
            let best = first;
            let best_idx: usize = 0;
            let idx: usize = 1;
            while (v := _.inner.next()) {
                if (v < best) {
                    best = v;
                    best_idx = idx;
                }
                idx = idx + 1;
            }
            return best_idx;
        }
        return null;
    }

    fn position_max(*_): usize? {
        if (first := _.inner.next()) {
            let best = first;
            let best_idx: usize = 0;
            let idx: usize = 1;
            while (v := _.inner.next()) {
                if (v >= best) {
                    best = v;
                    best_idx = idx;
                }
                idx = idx + 1;
            }
            return best_idx;
        }
        return null;
    }

    fn position_minmax(*_): PositionMinMaxResult {
        if (first := _.inner.next()) {
            let lo = first;
            let hi = first;
            let lo_idx: usize = 0;
            let hi_idx: usize = 0;
            let idx: usize = 1;
            while (v := _.inner.next()) {
                if (v < lo) {
                    lo = v;
                    lo_idx = idx;
                }
                if (v >= hi) {
                    hi = v;
                    hi_idx = idx;
                }
                idx = idx + 1;
            }
            return PositionMinMaxResult { empty: false, min_pos: lo_idx, max_pos: hi_idx };
        }
        return PositionMinMaxResult { empty: true, min_pos: 0, max_pos: 0 };
    }

    fn fold_while(*_, init: i64, f: fn(i64, i64): FoldWhile<i64>): FoldWhile<i64> {
        let acc = init;
        while (v := _.inner.next()) {
            let step = f(acc, v);
            if (step.is_done()) {
                return step;
            }
            acc = step.into_inner();
        }
        return FoldWhile<i64>.make_continue(acc);
    }

    fn tree_reduce(*_, f: fn(i64, i64): i64): i64? {
        // Balanced binary-tree reduction matching `itertools::Itertools::tree_reduce`.
        let stack: [64]TreeReduceSlot = [TreeReduceSlot { has_val: false, value: 0 }; 64];
        while (v := _.inner.next()) {
            let cur = v;
            let level: usize = 0;
            while (level < 64 && stack[level].has_val) {
                cur = f(stack[level].value, cur);
                stack[level].has_val = false;
                level = level + 1;
            }
            if (level < 64) {
                stack[level] = TreeReduceSlot { has_val: true, value: cur };
            }
        }
        let acc: i64? = null;
        let i: usize = 0;
        while (i < 64) {
            if (stack[i].has_val) {
                if (prev := acc) {
                    acc = f(stack[i].value, prev);
                } else {
                    acc = stack[i].value;
                }
            }
            i = i + 1;
        }
        return acc;
    }

    fn tree_fold1(*_, f: fn(i64, i64): i64): i64? {
        return _.tree_reduce(f);
    }

    fn counts(*_): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.inner.next()) {
            let c: i64 = 0;
            if (prev := map.get(v)) {
                c = prev;
            }
            * = map.put(v, c + 1);
        }
        return map;
    }

    fn counts_by(*_, key_fn: fn(i64): i64): KeyValueMap {
        let map = KeyValueMap.empty();
        while (v := _.inner.next()) {
            let k = key_fn(v);
            let c: i64 = 0;
            if (prev := map.get(k)) {
                c = prev;
            }
            * = map.put(k, c + 1);
        }
        return map;
    }

    fn into_group_map_by(*_, key_fn: fn(i64): i64): GroupMap {
        let gm = intoGroupMapBy(_.inner, key_fn);
        _.inner.front = _.inner.back;
        return gm;
    }

    fn into_grouping_map_by(key_fn: fn(i64): i64): GroupingMap {
        return GroupingMap.new(_.inner, key_fn);
    }

    fn join(*_, sep: string, out: []u8): usize {
        let pos: usize = 0;
        let first = true;
        while (v := _.inner.next()) {
            if (!first) {
                pos = copyStrToBuf(out, pos, sep);
            }
            first = false;
            pos = writeDecimalI64(out, pos, v);
        }
        return pos;
    }

    fn dropping(n: usize): SliceIter {
        let s = _.inner.as_slice();
        let skip = if (n < s.len) n else s.len;
        return SliceIter.new(s[skip..s.len]);
    }

    fn dropping_back(n: usize): SliceIter {
        let s = _.inner.as_slice();
        let keep = saturatingSub(s.len, n);
        return SliceIter.new(s[0..keep]);
    }

    fn tail(*_, n: usize, out: []i64): usize {
        let s = _.inner.as_slice();
        _.inner.front = _.inner.back;
        if (n == 0 || s.len == 0 || out.len == 0) {
            return 0;
        }
        let take = if (n < s.len) n else s.len;
        let start = s.len - take;
        let count = if (take < out.len) take else out.len;
        let i: usize = 0;
        while (i < count) {
            out[i] = s[start + i];
            i = i + 1;
        }
        return count;
    }

    fn collect_vec(*_, out: []i64): usize {
        let n: usize = 0;
        while (n < out.len) {
            if (v := _.inner.next()) {
                out[n] = v;
                n = n + 1;
            } else {
                break;
            }
        }
        return n;
    }

    fn next_tuple(*_, k: usize): FixedTuple? {
        let clamped = if (k < 1) 1 else if (k > 12) 12 else k;
        let out = FixedTuple.empty(clamped);
        let i: usize = 0;
        while (i < clamped) {
            if (v := _.inner.next()) {
                out.items[i] = v;
            } else {
                return null;
            }
            i = i + 1;
        }
        return out;
    }

    fn set_from(*_, dst: []i64): usize {
        let n: usize = 0;
        while (n < dst.len) {
            if (v := _.inner.next()) {
                dst[n] = v;
                n = n + 1;
            } else {
                break;
            }
        }
        return n;
    }
}

// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// Free functions mirroring `itertools::free` (`src/free.rs`)
// (1:1 port from itertools-0.13.0/src/free.rs).

import {
    Ordering,
    cmpI64,
    SliceIter,
    PairI64,
    MinMaxResult,
    Diff,
    minmaxBySlice,
    diffWith,
    copyStrToBuf,
} from "./types.cp";
import {
    Unfold,
    Iterate,
    RepeatN,
    RcIter,
    RcIterCell,
    concatSlices,
} from "./sources.cp";
import {
    MultiPeek,
    PeekNth,
    PutBack,
    PutBackN,
} from "./peeking.cp";
import {
    Interleave,
    Intersperse,
    IntersperseWith,
    ResultSliceIter,
    ResultItem,
    ProcessResults,
    processResults,
} from "./adaptors.cp";
import {
    Merge,
    MergeJoinBy,
    KMerge,
    KMergeBy,
} from "./merge.cp";
import {
    Zip2,
    Zip,
    ZipEq,
    ConsTuples,
    NestedPair,
} from "./zip_unzip.cp";
import {
    ChainN,
    chain2,
    writeDecimalI64,
} from "./format_macros.cp";

/// Compile-time feature gate mirroring Cargo feature `use_alloc`.
const FEATURE_USE_ALLOC: bool = true;
/// Compile-time feature gate mirroring Cargo feature `use_std`.
const FEATURE_USE_STD: bool = true;

/// Enumerated `(index, value)` pair returned by `enumerateIter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EnumeratedItem {
    pub index: usize,
    pub value: i64,
}

/// Enumerated iterator adaptor returned by `enumerateFree` (`free::enumerate`).
@[Copy, Clone, Debug]
pub struct EnumerateIter {
    pub iter: SliceIter,
    pub count: usize,

    /// Advances the iterator, returning `(index, value)`.
    pub fn next(*_): EnumeratedItem? {
        if (v := _.iter.next()) {
            let idx = _.count;
            _.count = _.count + 1;
            return EnumeratedItem { index: idx, value: v };
        }
        return null;
    }
}

/// Reversed iterator adaptor returned by `revFree` (`free::rev`).
@[Copy, Clone, Debug]
pub struct RevIter {
    pub iter: SliceIter,

    /// Advances from the back of the underlying iterator.
    pub fn next(*_): i64? {
        return _.iter.next_back();
    }

    /// Advances from the front of the underlying iterator.
    pub fn next_back(*_): i64? {
        return _.iter.next();
    }

    /// Exact remaining length.
    pub fn len(): usize {
        return _.iter.len();
    }
}

/// Returns true if two iterators yield equal sequences (`free::equal`).
pub fn equal(a_in: SliceIter, b_in: SliceIter): bool {
    let a = a_in.clone_iter();
    let b = b_in.clone_iter();
    while (true) {
        let va = a.next();
        let vb = b.next();
        if (x := va) {
            if (y := vb) {
                if (x != y) {
                    return false;
                }
            } else {
                return false;
            }
        } else {
            return vb == null;
        }
    }
    return true;
}

/// Checks that two iterators yield equal sequences; returns true if equal (`free::assert_equal`).
pub fn assertEqual(a: SliceIter, b: SliceIter): bool {
    return equal(a, b);
}

/// Chains two iterators (`free::chain`).
pub fn chainFree(a: SliceIter, b: SliceIter): ChainN {
    return chain2(a, b);
}

/// Clones a `SliceIter` (`free::cloned`).
pub fn clonedFree(iter: SliceIter): SliceIter {
    return iter.clone_iter();
}

/// Concatenates slices into `out` and returns the element count written (`free::concat`).
pub fn concatFree(slices: []const []const i64, out: []i64): usize {
    return concatSlices(slices, out);
}

/// Flattens nested tuples via `ConsTuples` (`free::cons_tuples`).
pub fn consTuplesFree(data: []const NestedPair): ConsTuples {
    return ConsTuples.new(data);
}

/// Compares two iterators element-by-element and returns the first `Diff` (`free::diff_with`).
pub fn diffWithFree(i: SliceIter, j: SliceIter, is_equal: fn(i64, i64): bool): Diff? {
    return diffWith(i, j, is_equal);
}

/// Creates an enumerated iterator (`free::enumerate`).
pub fn enumerateFree(iter: SliceIter): EnumerateIter {
    return EnumerateIter { iter: iter, count: 0 };
}

/// Folds every element into an accumulator (`free::fold`).
pub fn foldFree(iter_in: SliceIter, init: i64, f: fn(i64, i64): i64): i64 {
    let it = iter_in.clone_iter();
    let acc = init;
    while (v := it.next()) {
        acc = f(acc, v);
    }
    return acc;
}

/// Interleaves elements from `a` and `b` (`free::interleave`).
pub fn interleaveFree(a: SliceIter, b: SliceIter): Interleave {
    return Interleave.new(a, b);
}

/// Inserts `element` between adjacent elements of `iter` (`free::intersperse`).
pub fn intersperseFree(iter: SliceIter, element: i64): Intersperse {
    return Intersperse.new(iter, element);
}

/// Inserts closure-generated separators between adjacent elements (`free::intersperse_with`).
pub fn intersperseWithFree(iter: SliceIter, f: fn(): i64): IntersperseWith {
    return IntersperseWith.new(iter, f);
}

/// Creates an infinite iterator repeatedly applying `f` to `seed` (`free::iterate`).
pub fn iterateFree(seed: i64, f: fn(i64): i64): Iterate {
    return Iterate.new(seed, f);
}

/// Joins decimal representations of `iter` separated by `sep` into `out` (`free::join`).
pub fn joinFree(iter_in: SliceIter, sep: string, out: []u8): usize {
    let it = iter_in.clone_iter();
    let pos: usize = 0;
    let first = true;
    while (v := it.next()) {
        if (!first) {
            pos = copyStrToBuf(out, pos, sep);
        }
        first = false;
        pos = writeDecimalI64(out, pos, v);
    }
    return pos;
}

/// Merges K sorted iterators in ascending order (`free::kmerge`).
@cfg(FEATURE_USE_ALLOC)
pub fn kmergeFree(iters: []const SliceIter): KMerge {
    return KMerge.new(iters);
}

/// Merges K sorted iterators with a custom comparator (`free::kmerge_by`).
@cfg(FEATURE_USE_ALLOC)
pub fn kmergeByFree(iters: []const SliceIter, less_than: fn(i64, i64): bool): KMergeBy {
    return KMergeBy.new(iters, less_than);
}

/// Returns the maximum element of `iter`, or `null` if empty (`free::max`).
pub fn maxFree(iter_in: SliceIter): i64? {
    let it = iter_in.clone_iter();
    if (first := it.next()) {
        let best = first;
        while (v := it.next()) {
            if (v >= best) {
                best = v;
            }
        }
        return best;
    }
    return null;
}

/// Merges two ascending sorted iterators (`free::merge`).
pub fn mergeFree(a: SliceIter, b: SliceIter): Merge {
    return Merge.new(a, b);
}

/// Merges and joins two sorted iterators into `EitherOrBoth` (`free::merge_join_by`).
pub fn mergeJoinByFree(a: SliceIter, b: SliceIter, cmp: fn(i64, i64): Ordering): MergeJoinBy {
    return MergeJoinBy.new(a, b, cmp);
}

/// Returns the minimum element of `iter`, or `null` if empty (`free::min`).
pub fn minFree(iter_in: SliceIter): i64? {
    let it = iter_in.clone_iter();
    if (first := it.next()) {
        let best = first;
        while (v := it.next()) {
            if (v < best) {
                best = v;
            }
        }
        return best;
    }
    return null;
}

/// Computes `MinMaxResult` in a single pass (`free::minmax`).
pub fn minmaxFree(iter: SliceIter): MinMaxResult {
    return minmaxBySlice(iter.as_slice(), cmpI64);
}

/// Creates a `MultiPeek` adaptor (`free::multipeek`).
@cfg(FEATURE_USE_ALLOC)
pub fn multipeekFree(iter: SliceIter): MultiPeek {
    return MultiPeek.new(iter);
}

/// Creates an N-way `Zip` adaptor (`free::multizip`).
pub fn multizipFree(iters: []const SliceIter): Zip {
    return Zip.new(iters);
}

/// Partitions a mutable slice in place so all elements satisfying `pred` come first,
/// returning the split index (`free::partition`).
pub fn partitionFree(data: []i64, pred: fn(i64): bool): usize {
    if (data.len == 0) {
        return 0;
    }
    let left: usize = 0;
    let right: usize = data.len;
    while (left < right) {
        if (pred(data[left])) {
            left = left + 1;
        } else {
            right = right - 1;
            let tmp = data[left];
            data[left] = data[right];
            data[right] = tmp;
        }
    }
    return left;
}

/// Creates a `PeekNth` adaptor (`free::peek_nth`).
@cfg(FEATURE_USE_ALLOC)
pub fn peekNthFree(iter: SliceIter): PeekNth {
    return PeekNth.new(iter);
}

/// Lifts a processor over `ResultSliceIter` (`free::process_results`).
pub fn processResultsFree(iter: ResultSliceIter, processor: fn(*ProcessResults): i64): ResultItem {
    return processResults(iter, processor);
}

/// Creates a `PutBack` adaptor (`free::put_back`).
pub fn putBackFree(iter: SliceIter): PutBack {
    return PutBack.new(iter);
}

/// Creates a `PutBackN` adaptor (`free::put_back_n`).
@cfg(FEATURE_USE_ALLOC)
pub fn putBackNFree(iter: SliceIter): PutBackN {
    return PutBackN.new(iter);
}

/// Creates an `RcIter` sharing `cell` (`free::rciter`).
@cfg(FEATURE_USE_ALLOC)
pub fn rciterFree(cell: *RcIterCell): RcIter {
    return RcIter.new(cell);
}

/// Creates a `RepeatN` yielding `element` `n` times (`free::repeat_n`).
pub fn repeatNFree(element: i64, n: usize): RepeatN<i64> {
    return RepeatN<i64>.new(element, n);
}

/// Reverses a double-ended iterator (`free::rev`).
pub fn revFree(iter: SliceIter): RevIter {
    return RevIter { iter: iter };
}

/// Copies elements of `iter` into `out` and sorts them in ascending order (`free::sorted`).
/// Returns the number of elements written.
@cfg(FEATURE_USE_ALLOC)
pub fn sortedFree(iter_in: SliceIter, out: []i64): usize {
    let it = iter_in.clone_iter();
    let n: usize = 0;
    while (n < out.len) {
        if (v := it.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    // Insertion sort (stable, O(n) on nearly sorted inputs, zero extra memory).
    let i: usize = 1;
    while (i < n) {
        let key = out[i];
        let j = i;
        while (j > 0 && out[j - 1] > key) {
            out[j] = out[j - 1];
            j = j - 1;
        }
        out[j] = key;
        i = i + 1;
    }
    return n;
}

/// Creates an `Unfold` iterator (`free::unfold`).
pub fn unfoldFree(initial_state: i64, f: fn(*i64): i64?): Unfold {
    return Unfold.new(initial_state, f);
}

/// Zips two iterators (`free::zip`).
pub fn zipFree(a: SliceIter, b: SliceIter): Zip2 {
    return Zip2.new(a, b);
}

/// Zips two equal-length iterators (`free::zip_eq`).
pub fn zipEqFree(a: SliceIter, b: SliceIter): ZipEq {
    return ZipEq.new(a, b);
}

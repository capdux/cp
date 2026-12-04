// Source: crates.io/itertools (https://github.com/rust-itertools/itertools)
// @cap/itertools — 1:1 Rust `itertools` 0.13.0 parity package entry point.
// Re-exports all 12 modular submodules plus thin legacy compatibility wrappers.

export * from "./types.cp";
export * from "./sources.cp";
export * from "./peeking.cp";
export * from "./adaptors.cp";
export * from "./coalesce_unique.cp";
export * from "./merge.cp";
export * from "./combinatorics.cp";
export * from "./tuples.cp";
export * from "./zip_unzip.cp";
export * from "./grouping.cp";
export * from "./format_macros.cp";
export * from "./free.cp";
export * from "./itertools_trait.cp";

import {
    cmpI64,
    SliceIter,
    MinMaxResult,
    minmaxBySlice,
    copyStrToBuf,
} from "./types.cp";
import { Interleave, Intersperse } from "./adaptors.cp";
import { Dedup, Unique } from "./coalesce_unique.cp";
import { Merge } from "./merge.cp";
import { Iter } from "./itertools_trait.cp";

// ============================================================================
// Legacy Compatibility Wrappers (thin wrappers delegating to official API)
// ============================================================================

/// Result of `partitionByThreshold` (legacy wrapper struct).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PartitionResult {
    pub true_count: usize,
    pub false_count: usize,
}

/// Result of `nthCartesianPair` (legacy wrapper struct).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CartesianPair {
    pub found: bool,
    pub first: i64,
    pub second: i64,
}

/// Computes minimum and maximum values in a single pass (thin wrapper over `minmaxBySlice`).
pub fn minmax(slice: []const i64): MinMaxResult {
    return minmaxBySlice(slice, cmpI64);
}

/// Returns true if `slice` is sorted in non-decreasing (ascending) order.
pub fn isSorted(slice: []const i64): bool {
    let i: usize = 1;
    while (i < slice.len) {
        if (slice[i] < slice[i - 1]) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

/// Returns true if `slice` is sorted in non-increasing (descending) order.
pub fn isSortedDesc(slice: []const i64): bool {
    let i: usize = 1;
    while (i < slice.len) {
        if (slice[i] > slice[i - 1]) {
            return false;
        }
        i = i + 1;
    }
    return true;
}

/// Returns true if all elements in `slice` are equal (thin wrapper over `Iter::all_equal`).
pub fn allEqual(slice: []const i64): bool {
    let it = Iter.from_slice(slice);
    return it.all_equal();
}

/// Order-preserving deduplication into `out` (thin wrapper over `Unique`).
pub fn uniqueI64(src: []const i64, out: []i64): usize {
    let u = Unique.new(SliceIter.new(src));
    let n: usize = 0;
    while (n < out.len) {
        if (v := u.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    return n;
}

/// Removes consecutive duplicate values into `out` (thin wrapper over `Dedup`).
pub fn dedupConsecutive(src: []const i64, out: []i64): usize {
    let d = Dedup.new(SliceIter.new(src));
    let n: usize = 0;
    while (n < out.len) {
        if (v := d.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    return n;
}

/// Interleaves `a` and `b` into `out` (thin wrapper over `Interleave`).
pub fn interleave(a: []const i64, b: []const i64, out: []i64): usize {
    let il = Interleave.new(SliceIter.new(a), SliceIter.new(b));
    let n: usize = 0;
    while (n < out.len) {
        if (v := il.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    return n;
}

/// Inserts `sep` between adjacent elements of `src` into `out` (thin wrapper over `Intersperse`).
pub fn intersperse(src: []const i64, sep: i64, out: []i64): usize {
    let sp = Intersperse.new(SliceIter.new(src), sep);
    let n: usize = 0;
    while (n < out.len) {
        if (v := sp.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    return n;
}

/// Stable merge of two ascending sorted slices `a` and `b` into `out` (thin wrapper over `Merge`).
pub fn mergeSorted(a: []const i64, b: []const i64, out: []i64): usize {
    let m = Merge.new(SliceIter.new(a), SliceIter.new(b));
    let n: usize = 0;
    while (n < out.len) {
        if (v := m.next()) {
            out[n] = v;
            n = n + 1;
        } else {
            break;
        }
    }
    return n;
}

/// Zero-heap string join into `out` (`itertools::join` legacy wrapper).
pub fn joinStrings(items: []const string, sep: string, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) {
            pos = copyStrToBuf(out, pos, sep);
        }
        pos = copyStrToBuf(out, pos, items[i]);
        i = i + 1;
    }
    return pos;
}

/// Partitions `src` into `out_true` (`>= threshold`) and `out_false` (`< threshold`).
pub fn partitionByThreshold(
    src: []const i64,
    threshold: i64,
    out_true: []i64,
    out_false: []i64
): PartitionResult {
    let tc: usize = 0;
    let fc: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] >= threshold) {
            if (tc < out_true.len) {
                out_true[tc] = src[i];
                tc = tc + 1;
            }
        } else {
            if (fc < out_false.len) {
                out_false[fc] = src[i];
                fc = fc + 1;
            }
        }
        i = i + 1;
    }
    return PartitionResult { true_count: tc, false_count: fc };
}

/// Total number of pairs in the Cartesian product of slices of lengths `a_len` and `b_len`.
pub fn cartesianProductCount(a_len: usize, b_len: usize): usize {
    return a_len * b_len;
}

/// O(1) random access to the `idx`-th pair of the Cartesian product `a x b`.
pub fn nthCartesianPair(a: []const i64, b: []const i64, idx: usize): CartesianPair {
    if (a.len == 0 || b.len == 0 || idx >= a.len * b.len) {
        return CartesianPair { found: false, first: 0, second: 0 };
    }
    return CartesianPair {
        found: true,
        first: a[idx / b.len],
        second: b[idx % b.len],
    };
}

/// Number of chunks of size `chunk_size` needed to cover `total_len` items.
pub fn chunkCount(total_len: usize, chunk_size: usize): usize {
    if (total_len == 0 || chunk_size == 0) {
        return 0;
    }
    return (total_len + chunk_size - 1) / chunk_size;
}

/// Number of sliding windows of size `win_size` in a slice of length `total_len`.
pub fn windowCount(total_len: usize, win_size: usize): usize {
    if (win_size == 0 || win_size > total_len) {
        return 0;
    }
    return total_len - win_size + 1;
}

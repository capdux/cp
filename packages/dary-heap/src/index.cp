// Source: crates.io/dary_heap@0.3.9 (https://github.com/hanmertens/dary_heap, MIT OR Apache-2.0) | Upstream LOC: 2220 -> CP LOC: 1826 (82.3%)
//
// A d-ary max-heap priority queue with compile-time arity `D`, Floyd's
// sift-down-to-bottom optimization, hole-based sifting, `PeekMut`, `Drain`,
// `DrainSorted`, `IntoIterSorted`, and standard arity aliases
// (`BinaryHeap` .. `OctonaryHeap`).
//
// 1:1 port of `crates.io/dary_heap@0.3.9`.

const std = @import("std");
import { Ordering, defaultCompare } from "./hole.cp";
import { DaryHeap, DaryHeapWith } from "./heap.cp";

export {
    Ordering,
    SizeHint,
    TryReserveErrorKind,
    TryReserveError,
    HeapValidationResult,
    log2Fast,
    parentIndex,
    firstChildIndex,
    lastChildIndex,
    heapHeight,
    defaultCompare,
    Hole,
} from "./hole.cp";

export {
    Iter,
    IntoIter,
    Drain,
    PeekMut,
    IntoIterSorted,
    DrainSorted,
} from "./iters.cp";

export {
    DaryHeap,
    DaryHeapWith,
} from "./heap.cp";

export {
    HeapStats,
    PriorityItem,
    Reverse,
    isHeapWith,
    isHeap,
    siftDownSliceWith,
    siftUpSliceWith,
    makeHeapWith,
    makeHeap,
    heapSortWith,
    heapSort,
    topK,
    bottomK,
    mergeKSorted,
    computeHeapStats,
    shouldRebuildWholeHeap,
} from "./ops.cp";

/// A binary heap (`D = 2`), equivalent to `std::collections::BinaryHeap`.
pub fn BinaryHeap(comptime T: type): type {
    return DaryHeap(T, 2);
}

/// A ternary heap (`D = 3`).
pub fn TernaryHeap(comptime T: type): type {
    return DaryHeap(T, 3);
}

/// A quaternary heap (`D = 4`), often optimal for modern CPU cache lines.
pub fn QuaternaryHeap(comptime T: type): type {
    return DaryHeap(T, 4);
}

/// A quinary heap (`D = 5`).
pub fn QuinaryHeap(comptime T: type): type {
    return DaryHeap(T, 5);
}

/// A senary heap (`D = 6`).
pub fn SenaryHeap(comptime T: type): type {
    return DaryHeap(T, 6);
}

/// A septenary heap (`D = 7`).
pub fn SeptenaryHeap(comptime T: type): type {
    return DaryHeap(T, 7);
}

/// An octonary heap (`D = 8`).
pub fn OctonaryHeap(comptime T: type): type {
    return DaryHeap(T, 8);
}

/// A binary heap (`D = 2`) with a custom comparator.
pub fn BinaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 2, cmp);
}

/// A ternary heap (`D = 3`) with a custom comparator.
pub fn TernaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 3, cmp);
}

/// A quaternary heap (`D = 4`) with a custom comparator.
pub fn QuaternaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 4, cmp);
}

/// A quinary heap (`D = 5`) with a custom comparator.
pub fn QuinaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 5, cmp);
}

/// A senary heap (`D = 6`) with a custom comparator.
pub fn SenaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 6, cmp);
}

/// A septenary heap (`D = 7`) with a custom comparator.
pub fn SeptenaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 7, cmp);
}

/// An octonary heap (`D = 8`) with a custom comparator.
pub fn OctonaryHeapWith(comptime T: type, comptime cmp: fn (a: T, b: T) Ordering): type {
    return DaryHeapWith(T, 8, cmp);
}

/// Reversed comparator adaptor for building a min-heap out of `DaryHeapWith`.
pub fn reverseCompare(comptime T: type): fn (a: T, b: T) Ordering {
    const base_cmp = defaultCompare(T);
    return struct {
        pub static fn compare(a: T, b: T): Ordering {
            const ord = base_cmp(a, b);
            if (ord == Ordering.Less) { return Ordering.Greater; }
            if (ord == Ordering.Greater) { return Ordering.Less; }
            return Ordering.Equal;
        }
    }.compare;
}

/// A `D`-ary min-heap convenience constructor using `reverseCompare(T)`.
pub fn DaryMinHeap(comptime T: type, comptime D: usize): type {
    return DaryHeapWith(T, D, reverseCompare(T));
}

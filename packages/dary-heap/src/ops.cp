// ops.cp — In-place D-ary heap algorithms, top-K selection, k-way merge,
// priority items, and heap introspection statistics.

const std = @import("std");
import {
    Ordering,
    defaultCompare,
    Hole,
    parentIndex,
    firstChildIndex,
    lastChildIndex,
    heapHeight,
    log2Fast,
} from "./hole.cp";
import { DaryHeap, DaryHeapWith } from "./heap.cp";

/// Summary statistics describing the structure and occupancy of a `D`-ary heap.
pub struct HeapStats {
    /// Number of elements currently stored in the heap.
    pub len: usize,
    /// Allocated element capacity of the backing buffer.
    pub capacity: usize,
    /// Branching factor `D` of the heap.
    pub arity: usize,
    /// Number of tree levels currently occupied (`0` when empty).
    pub height: usize,
    /// Number of internal nodes (nodes with at least one child).
    pub internal_nodes: usize,
    /// Number of leaf nodes (nodes with no children).
    pub leaf_nodes: usize,
    /// Whether the heap currently satisfies the max-heap invariant.
    pub is_valid: bool,

    pub static fn compute(len: usize, cap: usize, d: usize, valid: bool): HeapStats {
        let internal: usize = 0;
        if (len >= 2 && d > 0) {
            internal = (len - 2) / d + 1;
        }
        const leaves = if (len >= internal) len - internal else 0;
        return HeapStats {
            len: len,
            capacity: cap,
            arity: d,
            height: heapHeight(len, d),
            internal_nodes: internal,
            leaf_nodes: leaves,
            is_valid: valid,
        };
    }

    /// Returns the ratio `len / capacity` in `[0.0, 1.0]`, or `0.0` if `capacity == 0`.
    pub fn loadFactor(): f64 {
        if (_.capacity == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.len)) / @as(f64, @floatFromInt(_.capacity));
    }

    /// Returns the ratio of leaf nodes to total nodes in `[0.0, 1.0]`.
    pub fn leafRatio(): f64 {
        if (_.len == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.leaf_nodes)) / @as(f64, @floatFromInt(_.len));
    }
}

/// Key-priority pair implementing `.cmp(other)` by priority, ready for use in `DaryHeap(PriorityItem(K, P), D)`.
pub fn PriorityItem(comptime K: type, comptime P: type): type {
    return struct {
        const Self = @This();
        const p_cmp = defaultCompare(P);

        pub key: K,
        pub priority: P,

        pub static fn new(key: K, priority: P): Self {
            return Self { key: key, priority: priority };
        }

        pub fn cmp(other: Self): Ordering {
            return p_cmp(_.priority, other.priority);
        }

        pub fn eqlPriority(other: Self): bool {
            return p_cmp(_.priority, other.priority) == Ordering.Equal;
        }
    };
}

/// Reversed wrapper around any ordered value `T` (mirrors `core::cmp::Reverse<T>`),
/// allowing a max-heap `DaryHeap(Reverse(T), D)` to act as a min-heap.
pub fn Reverse(comptime T: type): type {
    return struct {
        const Self = @This();
        const base_cmp = defaultCompare(T);

        pub value: T,

        pub static fn new(val: T): Self {
            return Self { value: val };
        }

        pub fn unwrap(): T {
            return _.value;
        }

        pub fn cmp(other: Self): Ordering {
            const ord = base_cmp(_.value, other.value);
            if (ord == Ordering.Less) { return Ordering.Greater; }
            if (ord == Ordering.Greater) { return Ordering.Less; }
            return Ordering.Equal;
        }
    };
}

/// Verify in `O(n)` time whether `slice` satisfies the `D`-ary max-heap invariant under `cmp`.
pub fn isHeapWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
    slice: []const T,
): bool {
    if (D == 0) { return false; }
    const n = slice.len;
    if (n < 2) { return true; }
    let mut_parent: usize = 0;
    while (mut_parent < n) {
        const first_c = firstChildIndex(mut_parent, D);
        if (first_c >= n) { break; }
        const last_c = lastChildIndex(mut_parent, D, n);
        let mut_c = first_c;
        while (mut_c < last_c) {
            if (cmp(slice[mut_parent], slice[mut_c]) == Ordering.Less) {
                return false;
            }
            mut_c += 1;
        }
        mut_parent += 1;
    }
    return true;
}

/// Verify in `O(n)` time whether `slice` satisfies the `D`-ary max-heap invariant under natural ordering.
pub fn isHeap(comptime T: type, comptime D: usize, slice: []const T): bool {
    return isHeapWith(T, D, defaultCompare(T), slice);
}

/// Sift the element at `pos_idx` downward in `slice[0..end]` under `cmp`.
pub fn siftDownSliceWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
    slice: []T,
    pos_idx: usize,
    end: usize,
): usize {
    if (D == 0) { @panic("Arity should be greater than zero"); }
    const HoleType = Hole(T, D, cmp);
    let mut_hole = HoleType.init(slice, pos_idx);
    let mut_child = D * mut_hole.pos() + 1;
    const full_limit = end -| D;

    while (mut_child <= full_limit) {
        mut_child = mut_hole.maxSibling(mut_child);
        if (HoleType.isGreaterOrEqual(mut_hole.element(), mut_hole.get(mut_child))) {
            const done = mut_hole.pos();
            mut_hole.fill();
            return done;
        }
        mut_hole.moveTo(mut_child);
        mut_child = D * mut_hole.pos() + 1;
    }

    mut_child = mut_hole.maxSiblingTo(mut_child, end);
    if (mut_child < end && HoleType.isLess(mut_hole.element(), mut_hole.get(mut_child))) {
        mut_hole.moveTo(mut_child);
    }

    const final_pos = mut_hole.pos();
    mut_hole.fill();
    return final_pos;
}

/// Sift the element at `pos_idx` upward in `slice[start..]` under `cmp`.
pub fn siftUpSliceWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
    slice: []T,
    start: usize,
    pos_idx: usize,
): usize {
    if (D == 0) { @panic("Arity should be greater than zero"); }
    const HoleType = Hole(T, D, cmp);
    let mut_hole = HoleType.init(slice, pos_idx);
    while (mut_hole.pos() > start) {
        const parent = parentIndex(mut_hole.pos(), D);
        if (HoleType.isLessOrEqual(mut_hole.element(), mut_hole.get(parent))) {
            break;
        }
        mut_hole.moveTo(parent);
    }
    const final_pos = mut_hole.pos();
    mut_hole.fill();
    return final_pos;
}

/// Convert an arbitrary mutable slice into a `D`-ary max-heap in `O(n)` time in place.
pub fn makeHeapWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
    slice: []T,
) {
    if (D == 0) { @panic("Arity should be greater than zero"); }
    const n = slice.len;
    if (n < 2) { return; }
    let mut_idx = (n - 1) / D + 1;
    while (mut_idx > 0) {
        mut_idx -= 1;
        * = siftDownSliceWith(T, D, cmp, slice, mut_idx, n);
    }
}

/// Convert an arbitrary mutable slice into a `D`-ary max-heap in `O(n)` time using natural ordering.
pub fn makeHeap(comptime T: type, comptime D: usize, slice: []T) {
    makeHeapWith(T, D, defaultCompare(T), slice);
}

/// Sort `slice` in ascending order in place using `D`-ary heapsort (`O(n log_D n)` worst-case, `O(1)` extra space).
pub fn heapSortWith(
    comptime T: type,
    comptime D: usize,
    comptime cmp: fn (a: T, b: T) Ordering,
    slice: []T,
) {
    if (slice.len < 2) { return; }
    makeHeapWith(T, D, cmp, slice);
    let mut_end = slice.len;
    while (mut_end > 1) {
        mut_end -= 1;
        const tmp = slice[0];
        slice[0] = slice[mut_end];
        slice[mut_end] = tmp;
        * = siftDownSliceWith(T, D, cmp, slice, 0, mut_end);
    }
}

/// Sort `slice` in ascending order in place using `D`-ary heapsort with natural ordering.
pub fn heapSort(comptime T: type, comptime D: usize, slice: []T) {
    heapSortWith(T, D, defaultCompare(T), slice);
}

/// Extract the `k` largest elements from `items` in descending order using a bounded `D`-ary min-heap.
/// Runs in `O(n log_D k)` time and `O(k)` memory.
pub fn topK(
    comptime T: type,
    comptime D: usize,
    alloc: std.mem.Allocator,
    items: []const T,
    k: usize,
): !std.ArrayList(T) {
    const RevT = Reverse(T);
    const HeapT = DaryHeap(RevT, D);
    if (k == 0 || items.len == 0) {
        return std.ArrayList(T).empty;
    }

    let mut_heap = try HeapT.withCapacity(alloc, k);
    defer mut_heap.deinit();

    const base_cmp = defaultCompare(T);
    let mut_i: usize = 0;
    while (mut_i < items.len) {
        const v = items[mut_i];
        if (mut_heap.len() < k) {
            try mut_heap.push(RevT.new(v));
        } else {
            const min_top = mut_heap.peek().?.value;
            if (base_cmp(v, min_top) == Ordering.Greater) {
                let mut_pm = mut_heap.peekMut().?;
                mut_pm.set(RevT.new(v));
                mut_pm.finish();
            }
        }
        mut_i += 1;
    }

    // Popping from min-heap yields ascending order; collect then reverse for descending order.
    let mut_out = try std.ArrayList(T).initCapacity(alloc, mut_heap.len());
    while (true) {
        const next_opt = mut_heap.pop();
        if (next_opt == null) { break; }
        try mut_out.append(alloc, next_opt.?.value);
    }
    reverseSlice(T, mut_out.items);
    return mut_out;
}

/// Extract the `k` smallest elements from `items` in ascending order using a bounded `D`-ary max-heap.
/// Runs in `O(n log_D k)` time and `O(k)` memory.
pub fn bottomK(
    comptime T: type,
    comptime D: usize,
    alloc: std.mem.Allocator,
    items: []const T,
    k: usize,
): !std.ArrayList(T) {
    const HeapT = DaryHeap(T, D);
    if (k == 0 || items.len == 0) {
        return std.ArrayList(T).empty;
    }

    let mut_heap = try HeapT.withCapacity(alloc, k);
    defer mut_heap.deinit();

    const base_cmp = defaultCompare(T);
    let mut_i: usize = 0;
    while (mut_i < items.len) {
        const v = items[mut_i];
        if (mut_heap.len() < k) {
            try mut_heap.push(v);
        } else {
            const max_top = mut_heap.peek().?;
            if (base_cmp(v, max_top) == Ordering.Less) {
                let mut_pm = mut_heap.peekMut().?;
                mut_pm.set(v);
                mut_pm.finish();
            }
        }
        mut_i += 1;
    }

    return mut_heap.intoSortedVec();
}

/// Merge `k` ascending-sorted slices into a single ascending-sorted `std.ArrayList(T)`
/// using a `D`-ary min-heap (`O(N log_D k)` total time).
pub fn mergeKSorted(
    comptime T: type,
    comptime D: usize,
    alloc: std.mem.Allocator,
    slices: []const []const T,
): !std.ArrayList(T) {
    const Cursor = struct {
        slice_idx: usize,
        elem_idx: usize,
        value: T,
    };

    const base_cmp = defaultCompare(T);
    const cursor_cmp = struct {
        pub static fn compare(a: Cursor, b: Cursor): Ordering {
            // Reversed so DaryHeapWith acts as a min-heap
            const ord = base_cmp(a.value, b.value);
            if (ord == Ordering.Less) { return Ordering.Greater; }
            if (ord == Ordering.Greater) { return Ordering.Less; }
            return Ordering.Equal;
        }
    }.compare;

    let mut_total: usize = 0;
    let mut_s: usize = 0;
    while (mut_s < slices.len) {
        mut_total += slices[mut_s].len;
        mut_s += 1;
    }

    let mut_out = try std.ArrayList(T).initCapacity(alloc, mut_total);
    if (mut_total == 0) { return mut_out; }

    const HeapT = DaryHeapWith(Cursor, D, cursor_cmp);
    let mut_heap = try HeapT.withCapacity(alloc, slices.len);
    defer mut_heap.deinit();

    let mut_i: usize = 0;
    while (mut_i < slices.len) {
        if (slices[mut_i].len > 0) {
            try mut_heap.push(Cursor {
                slice_idx: mut_i,
                elem_idx: 0,
                value: slices[mut_i][0],
            });
        }
        mut_i += 1;
    }

    while (true) {
        const cur_opt = mut_heap.pop();
        if (cur_opt == null) { break; }
        const cur = cur_opt.?;
        try mut_out.append(alloc, cur.value);
        const next_idx = cur.elem_idx + 1;
        if (next_idx < slices[cur.slice_idx].len) {
            try mut_heap.push(Cursor {
                slice_idx: cur.slice_idx,
                elem_idx: next_idx,
                value: slices[cur.slice_idx][next_idx],
            });
        }
    }

    return mut_out;
}

/// Compute `HeapStats` for a `DaryHeap` / `DaryHeapWith` instance.
pub fn computeHeapStats(comptime HeapType: type, heap: HeapType): HeapStats {
    return HeapStats.compute(heap.len(), heap.capacity(), HeapType.ARITY, heap.isValidState());
}

/// Estimate the crossover threshold used by `rebuildTail` for a given `start` and `tail_len`.
pub fn shouldRebuildWholeHeap(arity_d: usize, total_len: usize, start: usize): bool {
    if (arity_d == 0 || start >= total_len) { return false; }
    const tail_len = total_len - start;
    if (start < tail_len) { return true; }
    if (total_len <= 4096 / arity_d) {
        return (arity_d * total_len) < ((arity_d - 1) * tail_len * log2Fast(start));
    }
    const factor: usize = 13 -| arity_d;
    return (arity_d * total_len) < ((arity_d - 1) * tail_len * factor);
}

fn reverseSlice(comptime T: type, slice: []T) {
    if (slice.len < 2) { return; }
    let mut_lo: usize = 0;
    let mut_hi: usize = slice.len - 1;
    while (mut_lo < mut_hi) {
        const tmp = slice[mut_lo];
        slice[mut_lo] = slice[mut_hi];
        slice[mut_hi] = tmp;
        mut_lo += 1;
        mut_hi -= 1;
    }
}

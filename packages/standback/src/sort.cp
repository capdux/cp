// standback::sort — Rust 1.49 select_nth_unstable, partition_point, heapsort, insertion & quicksort (src/inherent/v1_49/sort.rs)
const std = @import("std");

/// Result of `selectNthUnstableI64`: `(less_slice, pivot_value, greater_slice)`.
pub struct SelectNthResultI64 {
    pub less: []i64,
    pub pivot: i64,
    pub greater: []i64,
}

/// Check whether an `i64` slice is sorted in non-decreasing order (`slice::is_sorted`).
pub fn isSortedI64(slice: []const i64): bool {
    if (slice.len <= 1) return true;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        if (slice[i] < slice[i - 1]) return false;
    }
    return true;
}

/// Check whether a `u64` slice is sorted in non-decreasing order.
pub fn isSortedU64(slice: []const u64): bool {
    if (slice.len <= 1) return true;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        if (slice[i] < slice[i - 1]) return false;
    }
    return true;
}

/// Find the partition point (first index where `slice[i] >= target`, i.e. lower_bound)
/// in a sorted `i64` slice (`slice::partition_point`, Rust 1.52).
pub fn partitionPointI64(slice: []const i64, target: i64): usize {
    let left: usize = 0;
    let right: usize = slice.len;
    while (left < right) {
        const mid = left + (right - left) / 2;
        if (slice[mid] < target) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

/// Find the upper bound (first index where `slice[i] > target`) in a sorted `i64` slice.
pub fn upperBoundI64(slice: []const i64, target: i64): usize {
    let left: usize = 0;
    let right: usize = slice.len;
    while (left < right) {
        const mid = left + (right - left) / 2;
        if (slice[mid] <= target) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

/// Binary search in a sorted `i64` slice returning the index if found, or `null`.
pub fn binarySearchI64(slice: []const i64, target: i64): usize? {
    const idx = partitionPointI64(slice, target);
    if (idx < slice.len and slice[idx] == target) return idx;
    return null;
}

/// In-place insertion sort for small `i64` slices.
pub fn insertionSortI64(slice: []i64) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0 and slice[j - 1] > key) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

fn siftDownI64(slice: []i64, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        let child = root * 2 + 1;
        let swap_idx = root;
        if (slice[swap_idx] < slice[child]) swap_idx = child;
        if (child + 1 < end and slice[swap_idx] < slice[child + 1]) swap_idx = child + 1;
        if (swap_idx == root) return;
        const tmp = slice[root];
        slice[root] = slice[swap_idx];
        slice[swap_idx] = tmp;
        root = swap_idx;
    }
}

/// In-place O(n log n) heapsort fallback (`core::slice::sort::heapsort`).
pub fn heapsortI64(slice: []i64) {
    if (slice.len <= 1) return;
    let start = slice.len / 2;
    while (start > 0) {
        start -= 1;
        siftDownI64(slice, start, slice.len);
    }
    let end = slice.len;
    while (end > 1) {
        end -= 1;
        const tmp = slice[end];
        slice[end] = slice[0];
        slice[0] = tmp;
        siftDownI64(slice, 0, end);
    }
}

fn swapI64(slice: []i64, a: usize, b: usize) {
    const tmp = slice[a];
    slice[a] = slice[b];
    slice[b] = tmp;
}

/// Choose median-of-three pivot and partition `slice[lo..hi]` (Lomuto/Hoare hybrid).
fn partitionI64(slice: []i64, lo: usize, hi: usize): usize {
    const mid = lo + (hi - lo) / 2;
    const last = hi - 1;
    if (slice[mid] < slice[lo]) swapI64(slice, lo, mid);
    if (slice[last] < slice[lo]) swapI64(slice, lo, last);
    if (slice[mid] < slice[last]) swapI64(slice, mid, last);
    const pivot = slice[last];

    let store = lo;
    let i = lo;
    while (i < last) : (i += 1) {
        if (slice[i] < pivot) {
            swapI64(slice, store, i);
            store += 1;
        }
    }
    swapI64(slice, store, last);
    return store;
}

/// Reorder `slice` so that `slice[index]` holds the element that would be there if sorted,
/// all elements before `index` are `<= slice[index]`, and all elements after are `>= slice[index]`
/// (`slice::select_nth_unstable`, Rust 1.49).
pub fn selectNthUnstableI64(slice: []i64, index: usize): SelectNthResultI64 {
    if (slice.len == 0) {
        return .{ .less = slice[0..0], .pivot = 0, .greater = slice[0..0] };
    }
    const target = if (index >= slice.len) slice.len - 1 else index;
    let lo: usize = 0;
    let hi: usize = slice.len;
    let depth_limit: usize = 64;

    while (hi - lo > 1) {
        if (hi - lo <= 16) {
            insertionSortI64(slice[lo..hi]);
            break;
        }
        if (depth_limit == 0) {
            heapsortI64(slice[lo..hi]);
            break;
        }
        depth_limit -= 1;
        const p = partitionI64(slice, lo, hi);
        if (p == target) {
            break;
        } else if (target < p) {
            hi = p;
        } else {
            lo = p + 1;
        }
    }

    return .{
        .less = slice[0..target],
        .pivot = slice[target],
        .greater = slice[target + 1 ..],
    };
}

/// In-place unstable sort (`slice::sort_unstable`) using introsort (quicksort + insertion + heapsort).
pub fn sortUnstableI64(slice: []i64) {
    if (slice.len <= 16) {
        insertionSortI64(slice);
        return;
    }
    introsortI64(slice, 0, slice.len, 32);
}

fn introsortI64(slice: []i64, lo: usize, hi: usize, depth: usize) {
    if (hi - lo <= 16) {
        insertionSortI64(slice[lo..hi]);
        return;
    }
    if (depth == 0) {
        heapsortI64(slice[lo..hi]);
        return;
    }
    const p = partitionI64(slice, lo, hi);
    if (p > lo) introsortI64(slice, lo, p, depth - 1);
    if (p + 1 < hi) introsortI64(slice, p + 1, hi, depth - 1);
}

/// Remove consecutive duplicates in-place and return the deduplicated prefix slice (`slice::partition_dedup`).
pub fn dedupInPlaceI64(slice: []i64): []i64 {
    if (slice.len <= 1) return slice;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < slice.len) : (read_idx += 1) {
        if (slice[read_idx] != slice[write_idx - 1]) {
            slice[write_idx] = slice[read_idx];
            write_idx += 1;
        }
    }
    return slice[0..write_idx];
}

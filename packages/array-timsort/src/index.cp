// Source: npm/array-timsort@1.0.3 (https://github.com/kaelzhang/node-array-timsort, MIT) | Upstream LOC: 1080 -> CP LOC: 1181 (109.4%)
const std = @import("std");

/// Default minimum size of a run.
pub const DEFAULT_MIN_MERGE: usize = 32;

/// Minimum ordered subsequence required to enter galloping mode.
pub const DEFAULT_MIN_GALLOPING: usize = 7;

/// Default temporary storage length. Grows dynamically if a merge requires more space.
pub const DEFAULT_TMP_STORAGE_LENGTH: usize = 256;

/// Pre-computed powers of 10 for efficient lexicographic comparison of small integers.
pub const POWERS_OF_TEN: [10]i64 = [
    1,
    10,
    100,
    1000,
    10000,
    100000,
    1000000,
    10000000,
    100000000,
    1000000000,
];

/// Errors returned by `TimSort` when preconditions are violated or allocation fails.
pub const TimSortError = error {
    MergeLowPreconditionViolated,
    MergeHighPreconditionViolated,
    OutOfMemory,
};

/// Comparator function type for `i64` elements.
/// Returns negative if `a < b`, 0 if `a == b`, positive if `a > b`.
pub type CompareI64Fn = *const fn (i64, i64): i32;

/// Comparator function type for string slice elements.
/// Returns negative if `a < b`, 0 if `a == b`, positive if `a > b`.
pub type CompareStrFn = *const fn ([]const u8, []const u8): i32;

/// Estimate the logarithm base 10 of a small non-negative integer.
/// Mirrors `log10(x)` from `array-timsort@1.0.3`.
pub fn log10(x: i64): usize {
    if (x < 100000) {
        if (x < 100) {
            if (x < 10) return 0;
            return 1;
        }
        if (x < 10000) {
            if (x < 1000) return 2;
            return 3;
        }
        return 4;
    }
    if (x < 10000000) {
        if (x < 1000000) return 5;
        return 6;
    }
    if (x < 1000000000) {
        if (x < 100000000) return 7;
        return 8;
    }
    return 9;
}

/// Default alphabetical (lexicographic) comparison of 32-bit-range integers,
/// matching JavaScript `Array.prototype.sort` / `alphabeticalCompare(a, b)`.
pub fn alphabeticalCompare(a_in: i64, b_in: i64): i32 {
    if (a_in == b_in) {
        return 0;
    }

    let a = a_in;
    let b = b_in;

    // Fast path for 32-bit signed integers (matching JS `~~a === a && ~~b === b`)
    if (a >= -2147483648 && a <= 2147483647 && b >= -2147483648 && b <= 2147483647) {
        if (a == 0 || b == 0) {
            return if (a < b) -1 else 1;
        }

        if (a < 0 || b < 0) {
            if (b >= 0) {
                return -1;
            }
            if (a >= 0) {
                return 1;
            }
            a = -a;
            b = -b;
        }

        const al = log10(a);
        const bl = log10(b);

        let t: i32 = 0;
        let af: f64 = @floatFromInt(a);
        let bf: f64 = @floatFromInt(b);

        if (al < bl) {
            const p: f64 = @floatFromInt(POWERS_OF_TEN[bl - al - 1]);
            af = af * p;
            bf = bf / 10.0;
            t = -1;
        } else if (al > bl) {
            const p: f64 = @floatFromInt(POWERS_OF_TEN[al - bl - 1]);
            bf = bf * p;
            af = af / 10.0;
            t = 1;
        }

        if (af == bf) {
            return t;
        }

        return if (af < bf) -1 else 1;
    }

    // Fallback: format both as decimal strings and compare lexicographically
    let buf_a: [32]u8 = std.mem.zeroes([32]u8);
    let buf_b: [32]u8 = std.mem.zeroes([32]u8);
    const s_a = std.fmt.bufPrint(&buf_a, "{d}", .{a}) catch "";
    const s_b = std.fmt.bufPrint(&buf_b, "{d}", .{b}) catch "";
    return alphabeticalCompareStr(s_a, s_b);
}

/// Lexicographic comparison of two byte slices (UTF-8 strings).
pub fn alphabeticalCompareStr(a: []const u8, b: []const u8): i32 {
    const order = std.mem.order(u8, a, b);
    return switch (order) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

/// Standard ascending numeric comparison of two `i64` values.
pub fn numericCompare(a: i64, b: i64): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Compute minimum run length for TimSort.
/// Returns a value in `[16, 32]` (or `n` if `n < 32`) such that `n / minRun`
/// is close to, but strictly less than, an exact power of 2.
pub fn minRunLength(n_in: usize): usize {
    let n = n_in;
    let r: usize = 0;

    while (n >= DEFAULT_MIN_MERGE) {
        r |= (n & 1);
        n >>= 1;
    }

    return n + r;
}

/// Reverse an `i64` slice in the range `[lo, hi)`.
pub fn reverseRun(array: []i64, lo_in: usize, hi_in: usize) {
    if (hi_in <= lo_in + 1) return;
    let lo = lo_in;
    let hi = hi_in - 1;

    while (lo < hi) {
        const t = array[lo];
        array[lo] = array[hi];
        array[hi] = t;
        lo += 1;
        hi -= 1;
    }
}

/// Reverse a `usize` index slice in the range `[lo, hi)`.
fn reverseRunIndex(results: []usize, lo_in: usize, hi_in: usize) {
    if (hi_in <= lo_in + 1) return;
    let lo = lo_in;
    let hi = hi_in - 1;

    while (lo < hi) {
        const t = results[lo];
        results[lo] = results[hi];
        results[hi] = t;
        lo += 1;
        hi -= 1;
    }
}

/// Counts the length of a monotonically ascending or strictly monotonically
/// descending sequence (run) starting at `array[lo]` in the range `[lo, hi)`.
/// If the run is descending it is reversed in-place (along with `results`) to make it ascending.
pub fn makeAscendingRun(
    array: []i64,
    results: []usize,
    lo: usize,
    hi: usize,
    compare: CompareI64Fn,
): usize {
    let runHi = lo + 1;

    if (runHi == hi) {
        return 1;
    }

    // Descending
    const first_cmp = compare(array[runHi], array[lo]);
    runHi += 1;
    if (first_cmp < 0) {
        while (runHi < hi && compare(array[runHi], array[runHi - 1]) < 0) {
            runHi += 1;
        }

        reverseRun(array, lo, runHi);
        reverseRunIndex(results, lo, runHi);
    } else {
        // Ascending
        while (runHi < hi && compare(array[runHi], array[runHi - 1]) >= 0) {
            runHi += 1;
        }
    }

    return runHi - lo;
}

/// Perform binary insertion sort of `array` (and parallel `results`) in `[lo, hi)`
/// where `start` is the first element possibly out of order.
pub fn binaryInsertionSort(
    array: []i64,
    results: []usize,
    lo: usize,
    hi: usize,
    start_in: usize,
    compare: CompareI64Fn,
) {
    let start = start_in;
    if (start == lo) {
        start += 1;
    }

    while (start < hi) {
        const pivot = array[start];
        const pivotIndex = results[start];

        // Ranges of the array where pivot belongs:
        //   pivot >= array[i] for i in [lo, left)
        //   pivot <  array[i] for i in [right, start)
        let left = lo;
        let right = start;

        while (left < right) {
            const mid = (left + right) >> 1;

            if (compare(pivot, array[mid]) < 0) {
                right = mid;
            } else {
                left = mid + 1;
            }
        }

        // Move elements right to make room for the pivot. If there are elements
        // equal to pivot, `left` points to the first slot after them (stability).
        let n = start - left;
        if (n == 3) {
            array[left + 3] = array[left + 2];
            results[left + 3] = results[left + 2];
            array[left + 2] = array[left + 1];
            results[left + 2] = results[left + 1];
            array[left + 1] = array[left];
            results[left + 1] = results[left];
        } else if (n == 2) {
            array[left + 2] = array[left + 1];
            results[left + 2] = results[left + 1];
            array[left + 1] = array[left];
            results[left + 1] = results[left];
        } else if (n == 1) {
            array[left + 1] = array[left];
            results[left + 1] = results[left];
        } else {
            while (n > 0) {
                array[left + n] = array[left + n - 1];
                results[left + n] = results[left + n - 1];
                n -= 1;
            }
        }

        array[left] = pivot;
        results[left] = pivotIndex;
        start += 1;
    }
}

/// Find the position at which to insert `value` in a sorted range `[start, start + length)`.
/// If the range contains elements equal to `value`, the leftmost index is returned (for stability).
pub fn gallopLeft(
    value: i64,
    array: []const i64,
    start: usize,
    length: usize,
    hint: usize,
    compare: CompareI64Fn,
): usize {
    let lastOffset: isize = 0;
    let maxOffset: isize = 0;
    let offset: isize = 1;
    const hint_i: isize = @as(isize, @intCast(hint));
    const len_i: isize = @as(isize, @intCast(length));

    if (compare(value, array[start + hint]) > 0) {
        maxOffset = len_i - hint_i;

        while (offset < maxOffset && compare(value, array[start + @as(usize, @intCast(hint_i + offset))]) > 0) {
            lastOffset = offset;
            offset = (offset << 1) + 1;

            if (offset <= 0) {
                offset = maxOffset;
            }
        }

        if (offset > maxOffset) {
            offset = maxOffset;
        }

        // Make offsets relative to start
        lastOffset += hint_i;
        offset += hint_i;
    } else {
        // value <= array[start + hint]
        maxOffset = hint_i + 1;

        while (offset < maxOffset && compare(value, array[start + @as(usize, @intCast(hint_i - offset))]) <= 0) {
            lastOffset = offset;
            offset = (offset << 1) + 1;

            if (offset <= 0) {
                offset = maxOffset;
            }
        }

        if (offset > maxOffset) {
            offset = maxOffset;
        }

        // Make offsets relative to start
        const tmp_off = lastOffset;
        lastOffset = hint_i - offset;
        offset = hint_i - tmp_off;
    }

    // Now array[start + lastOffset] < value <= array[start + offset].
    // Binary search in (start + lastOffset, start + offset].
    lastOffset += 1;
    let lo: usize = @as(usize, @intCast(lastOffset));
    let hi: usize = @as(usize, @intCast(offset));

    while (lo < hi) {
        const m = lo + ((hi - lo) >> 1);

        if (compare(value, array[start + m]) > 0) {
            lo = m + 1;
        } else {
            hi = m;
        }
    }

    return hi;
}

/// Find the position at which to insert `value` in a sorted range `[start, start + length)`.
/// If the range contains elements equal to `value`, the rightmost index is returned (for stability).
pub fn gallopRight(
    value: i64,
    array: []const i64,
    start: usize,
    length: usize,
    hint: usize,
    compare: CompareI64Fn,
): usize {
    let lastOffset: isize = 0;
    let maxOffset: isize = 0;
    let offset: isize = 1;
    const hint_i: isize = @as(isize, @intCast(hint));
    const len_i: isize = @as(isize, @intCast(length));

    if (compare(value, array[start + hint]) < 0) {
        maxOffset = hint_i + 1;

        while (offset < maxOffset && compare(value, array[start + @as(usize, @intCast(hint_i - offset))]) < 0) {
            lastOffset = offset;
            offset = (offset << 1) + 1;

            if (offset <= 0) {
                offset = maxOffset;
            }
        }

        if (offset > maxOffset) {
            offset = maxOffset;
        }

        // Make offsets relative to start
        const tmp_off = lastOffset;
        lastOffset = hint_i - offset;
        offset = hint_i - tmp_off;
    } else {
        // value >= array[start + hint]
        maxOffset = len_i - hint_i;

        while (offset < maxOffset && compare(value, array[start + @as(usize, @intCast(hint_i + offset))]) >= 0) {
            lastOffset = offset;
            offset = (offset << 1) + 1;

            if (offset <= 0) {
                offset = maxOffset;
            }
        }

        if (offset > maxOffset) {
            offset = maxOffset;
        }

        // Make offsets relative to start
        lastOffset += hint_i;
        offset += hint_i;
    }

    // Binary search in (start + lastOffset, start + offset].
    lastOffset += 1;
    let lo: usize = @as(usize, @intCast(lastOffset));
    let hi: usize = @as(usize, @intCast(offset));

    while (lo < hi) {
        const m = lo + ((hi - lo) >> 1);

        if (compare(value, array[start + m]) < 0) {
            hi = m;
        } else {
            lo = m + 1;
        }
    }

    return hi;
}

/// Core TimSort state machine (mirrors `class TimSort` in `array-timsort@1.0.3`).
pub struct TimSort {
    pub alloc: std.mem.Allocator,
    pub array: []i64,
    pub results: []usize,
    pub compare: CompareI64Fn,
    pub length: usize,
    pub minGallop: isize,
    pub tmpStorageLength: usize,
    pub tmp: []i64,
    pub tmpIndex: []usize,
    pub stackLength: usize,
    pub runStart: []usize,
    pub runLength: []usize,
    pub stackSize: usize,

    /// Construct a new `TimSort` instance for `array` and parallel permutation `results`.
    pub static fn init(
        alloc: std.mem.Allocator,
        array: []i64,
        results: []usize,
        compare: CompareI64Fn,
    ): !TimSort {
        const length = array.len;
        const tmp_len: usize = if (length < 2 * DEFAULT_TMP_STORAGE_LENGTH)
            (length >> 1)
        else
            DEFAULT_TMP_STORAGE_LENGTH;

        const stack_len: usize = if (length < 120)
            5
        else if (length < 1542)
            10
        else if (length < 119151)
            19
        else
            40;

        const tmp = try unsafe { alloc.alloc(i64, tmp_len) };
        errdefer { unsafe { alloc.free(tmp); } }
        const tmp_idx = try unsafe { alloc.alloc(usize, tmp_len) };
        errdefer { unsafe { alloc.free(tmp_idx); } }
        const run_start = try unsafe { alloc.alloc(usize, stack_len) };
        errdefer { unsafe { alloc.free(run_start); } }
        const run_len = try unsafe { alloc.alloc(usize, stack_len) };
        errdefer { unsafe { alloc.free(run_len); } }

        return TimSort {
            alloc: alloc,
            array: array,
            results: results,
            compare: compare,
            length: length,
            minGallop: @as(isize, @intCast(DEFAULT_MIN_GALLOPING)),
            tmpStorageLength: tmp_len,
            tmp: tmp,
            tmpIndex: tmp_idx,
            stackLength: stack_len,
            runStart: run_start,
            runLength: run_len,
            stackSize: 0,
        };
    }

    /// Free all temporary buffers owned by this `TimSort` instance.
    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.tmp); }
        unsafe { _.alloc.free(_.tmpIndex); }
        unsafe { _.alloc.free(_.runStart); }
        unsafe { _.alloc.free(_.runLength); }
    }

    /// Ensure temporary merge storage has at least `min_cap` elements.
    fn ensureTmpCapacity(*_, min_cap: usize): !void {
        if (_.tmp.len >= min_cap) return;
        let new_len = _.tmp.len;
        if (new_len == 0) new_len = 16;
        while (new_len < min_cap) {
            new_len *= 2;
        }
        const new_tmp = try unsafe { _.alloc.realloc(_.tmp, new_len) };
        _.tmp = new_tmp;
        const new_idx = try unsafe { _.alloc.realloc(_.tmpIndex, new_len) };
        _.tmpIndex = new_idx;
        _.tmpStorageLength = new_len;
    }

    /// Push a new run onto TimSort's stack.
    pub fn pushRun(*_, runStartVal: usize, runLengthVal: usize) {
        _.runStart[_.stackSize] = runStartVal;
        _.runLength[_.stackSize] = runLengthVal;
        _.stackSize += 1;
    }

    /// Merge runs on TimSort's stack so that the stack invariants hold for all `i`:
    /// 1) `runLength[i - 3] > runLength[i - 2] + runLength[i - 1]`
    /// 2) `runLength[i - 2] > runLength[i - 1]`
    pub fn mergeRuns(*_): !void {
        while (_.stackSize > 1) {
            let n = _.stackSize - 2;

            if ((n >= 1 && _.runLength[n - 1] <= _.runLength[n] + _.runLength[n + 1]) ||
                (n >= 2 && _.runLength[n - 2] <= _.runLength[n] + _.runLength[n - 1]))
            {
                if (_.runLength[n - 1] < _.runLength[n + 1]) {
                    n -= 1;
                }
            } else if (_.runLength[n] > _.runLength[n + 1]) {
                break;
            }
            try _.mergeAt(n);
        }
    }

    /// Merge all remaining runs on TimSort's stack until only one remains.
    pub fn forceMergeRuns(*_): !void {
        while (_.stackSize > 1) {
            let n = _.stackSize - 2;

            if (n > 0 && _.runLength[n - 1] < _.runLength[n + 1]) {
                n -= 1;
            }

            try _.mergeAt(n);
        }
    }

    /// Merge the runs on the stack at positions `i` and `i + 1`.
    /// Must always be called with `i == stackSize - 2` or `i == stackSize - 3`.
    pub fn mergeAt(*_, i: usize): !void {
        const cmp = _.compare;
        const arr = _.array;

        let start1 = _.runStart[i];
        let length1 = _.runLength[i];
        const start2 = _.runStart[i + 1];
        let length2 = _.runLength[i + 1];

        _.runLength[i] = length1 + length2;

        if (_.stackSize >= 3 && i == _.stackSize - 3) {
            _.runStart[i + 1] = _.runStart[i + 2];
            _.runLength[i + 1] = _.runLength[i + 2];
        }

        _.stackSize -= 1;

        // Find where the first element in run2 goes in run1.
        // Previous elements in run1 are already in place.
        const k = gallopRight(arr[start2], arr, start1, length1, 0, cmp);
        start1 += k;
        length1 -= k;

        if (length1 == 0) {
            return;
        }

        // Find where the last element in run1 goes in run2.
        // Subsequent elements in run2 are already in place.
        length2 = gallopLeft(
            arr[start1 + length1 - 1],
            arr,
            start2,
            length2,
            length2 - 1,
            cmp,
        );

        if (length2 == 0) {
            return;
        }

        // Merge remaining runs using temporary buffer sized to min(length1, length2).
        if (length1 <= length2) {
            try _.mergeLow(start1, length1, start2, length2);
        } else {
            try _.mergeHigh(start1, length1, start2, length2);
        }
    }

    /// Merge two adjacent runs in a stable way when `length1 <= length2`.
    /// Uses the temporary buffer to store run1.
    pub fn mergeLow(*_, start1: usize, length1_in: usize, start2: usize, length2_in: usize): !void {
        let length1 = length1_in;
        let length2 = length2_in;
        try _.ensureTmpCapacity(length1);

        const cmp = _.compare;
        let arr = _.array;
        let res = _.results;
        let tmp = _.tmp;
        let tmpIdx = _.tmpIndex;

        let i: usize = 0;
        while (i < length1) {
            tmp[i] = arr[start1 + i];
            tmpIdx[i] = res[start1 + i];
            i += 1;
        }

        let cursor1: usize = 0;
        let cursor2: usize = start2;
        let dest: usize = start1;

        arr[dest] = arr[cursor2];
        res[dest] = res[cursor2];
        dest += 1;
        cursor2 += 1;

        length2 -= 1;
        if (length2 == 0) {
            i = 0;
            while (i < length1) {
                arr[dest + i] = tmp[cursor1 + i];
                res[dest + i] = tmpIdx[cursor1 + i];
                i += 1;
            }
            return;
        }

        if (length1 == 1) {
            i = 0;
            while (i < length2) {
                arr[dest + i] = arr[cursor2 + i];
                res[dest + i] = res[cursor2 + i];
                i += 1;
            }
            arr[dest + length2] = tmp[cursor1];
            res[dest + length2] = tmpIdx[cursor1];
            return;
        }

        let minGallop = _.minGallop;

        while (true) {
            let count1: usize = 0;
            let count2: usize = 0;
            let exit = false;

            // One-pair-at-a-time mode
            while (true) {
                if (cmp(arr[cursor2], tmp[cursor1]) < 0) {
                    arr[dest] = arr[cursor2];
                    res[dest] = res[cursor2];
                    dest += 1;
                    cursor2 += 1;
                    count2 += 1;
                    count1 = 0;

                    length2 -= 1;
                    if (length2 == 0) {
                        exit = true;
                        break;
                    }
                } else {
                    arr[dest] = tmp[cursor1];
                    res[dest] = tmpIdx[cursor1];
                    dest += 1;
                    cursor1 += 1;
                    count1 += 1;
                    count2 = 0;

                    length1 -= 1;
                    if (length1 == 1) {
                        exit = true;
                        break;
                    }
                }
                const combined: isize = @as(isize, @intCast(count1 | count2));
                if (combined >= minGallop) break;
            }

            if (exit) {
                break;
            }

            // Galloping mode
            while (true) {
                count1 = gallopRight(arr[cursor2], tmp, cursor1, length1, 0, cmp);

                if (count1 != 0) {
                    i = 0;
                    while (i < count1) {
                        arr[dest + i] = tmp[cursor1 + i];
                        res[dest + i] = tmpIdx[cursor1 + i];
                        i += 1;
                    }

                    dest += count1;
                    cursor1 += count1;
                    length1 -= count1;
                    if (length1 <= 1) {
                        exit = true;
                        break;
                    }
                }

                arr[dest] = arr[cursor2];
                res[dest] = res[cursor2];
                dest += 1;
                cursor2 += 1;

                length2 -= 1;
                if (length2 == 0) {
                    exit = true;
                    break;
                }

                count2 = gallopLeft(tmp[cursor1], arr, cursor2, length2, 0, cmp);

                if (count2 != 0) {
                    i = 0;
                    while (i < count2) {
                        arr[dest + i] = arr[cursor2 + i];
                        res[dest + i] = res[cursor2 + i];
                        i += 1;
                    }

                    dest += count2;
                    cursor2 += count2;
                    length2 -= count2;

                    if (length2 == 0) {
                        exit = true;
                        break;
                    }
                }

                arr[dest] = tmp[cursor1];
                res[dest] = tmpIdx[cursor1];
                dest += 1;
                cursor1 += 1;

                length1 -= 1;
                if (length1 == 1) {
                    exit = true;
                    break;
                }

                minGallop -= 1;
                if (count1 < DEFAULT_MIN_GALLOPING && count2 < DEFAULT_MIN_GALLOPING) {
                    break;
                }
            }

            if (exit) {
                break;
            }

            if (minGallop < 0) {
                minGallop = 0;
            }

            minGallop += 2;
        }

        _.minGallop = if (minGallop < 1) 1 else minGallop;

        if (length1 == 1) {
            i = 0;
            while (i < length2) {
                arr[dest + i] = arr[cursor2 + i];
                res[dest + i] = res[cursor2 + i];
                i += 1;
            }
            arr[dest + length2] = tmp[cursor1];
            res[dest + length2] = tmpIdx[cursor1];
        } else if (length1 == 0) {
            return TimSortError.MergeLowPreconditionViolated;
        } else {
            i = 0;
            while (i < length1) {
                arr[dest + i] = tmp[cursor1 + i];
                res[dest + i] = tmpIdx[cursor1 + i];
                i += 1;
            }
        }
    }

    /// Merge two adjacent runs in a stable way when `length1 > length2`.
    /// Uses the temporary buffer to store run2 and merges backwards from right to left.
    pub fn mergeHigh(*_, start1: usize, length1_in: usize, start2: usize, length2_in: usize): !void {
        let length1 = length1_in;
        let length2 = length2_in;
        try _.ensureTmpCapacity(length2);

        const cmp = _.compare;
        let arr = _.array;
        let res = _.results;
        let tmp = _.tmp;
        let tmpIdx = _.tmpIndex;

        let i: usize = 0;
        while (i < length2) {
            tmp[i] = arr[start2 + i];
            tmpIdx[i] = res[start2 + i];
            i += 1;
        }

        let cursor1: isize = @as(isize, @intCast(start1 + length1 - 1));
        let cursor2: isize = @as(isize, @intCast(length2 - 1));
        let dest: isize = @as(isize, @intCast(start2 + length2 - 1));

        arr[@as(usize, @intCast(dest))] = arr[@as(usize, @intCast(cursor1))];
        res[@as(usize, @intCast(dest))] = res[@as(usize, @intCast(cursor1))];
        dest -= 1;
        cursor1 -= 1;

        length1 -= 1;
        if (length1 == 0) {
            const base = @as(usize, @intCast(dest - @as(isize, @intCast(length2 - 1))));
            i = 0;
            while (i < length2) {
                arr[base + i] = tmp[i];
                res[base + i] = tmpIdx[i];
                i += 1;
            }
            return;
        }

        if (length2 == 1) {
            dest -= @as(isize, @intCast(length1));
            cursor1 -= @as(isize, @intCast(length1));
            const customDest = @as(usize, @intCast(dest + 1));
            const customCursor = @as(usize, @intCast(cursor1 + 1));

            let k: usize = length1;
            while (k > 0) {
                k -= 1;
                arr[customDest + k] = arr[customCursor + k];
                res[customDest + k] = res[customCursor + k];
            }

            arr[@as(usize, @intCast(dest))] = tmp[@as(usize, @intCast(cursor2))];
            res[@as(usize, @intCast(dest))] = tmpIdx[@as(usize, @intCast(cursor2))];
            return;
        }

        let minGallop = _.minGallop;

        while (true) {
            let count1: usize = 0;
            let count2: usize = 0;
            let exit = false;

            // One-pair-at-a-time mode (backwards)
            while (true) {
                if (cmp(tmp[@as(usize, @intCast(cursor2))], arr[@as(usize, @intCast(cursor1))]) < 0) {
                    arr[@as(usize, @intCast(dest))] = arr[@as(usize, @intCast(cursor1))];
                    res[@as(usize, @intCast(dest))] = res[@as(usize, @intCast(cursor1))];
                    dest -= 1;
                    cursor1 -= 1;
                    count1 += 1;
                    count2 = 0;

                    length1 -= 1;
                    if (length1 == 0) {
                        exit = true;
                        break;
                    }
                } else {
                    arr[@as(usize, @intCast(dest))] = tmp[@as(usize, @intCast(cursor2))];
                    res[@as(usize, @intCast(dest))] = tmpIdx[@as(usize, @intCast(cursor2))];
                    dest -= 1;
                    cursor2 -= 1;
                    count2 += 1;
                    count1 = 0;

                    length2 -= 1;
                    if (length2 == 1) {
                        exit = true;
                        break;
                    }
                }
                const combined: isize = @as(isize, @intCast(count1 | count2));
                if (combined >= minGallop) break;
            }

            if (exit) {
                break;
            }

            // Galloping mode (backwards)
            while (true) {
                count1 = length1 - gallopRight(
                    tmp[@as(usize, @intCast(cursor2))],
                    arr,
                    start1,
                    length1,
                    length1 - 1,
                    cmp,
                );

                if (count1 != 0) {
                    dest -= @as(isize, @intCast(count1));
                    cursor1 -= @as(isize, @intCast(count1));
                    length1 -= count1;
                    const customDest = @as(usize, @intCast(dest + 1));
                    const customCursor = @as(usize, @intCast(cursor1 + 1));

                    let k: usize = count1;
                    while (k > 0) {
                        k -= 1;
                        arr[customDest + k] = arr[customCursor + k];
                        res[customDest + k] = res[customCursor + k];
                    }

                    if (length1 == 0) {
                        exit = true;
                        break;
                    }
                }

                arr[@as(usize, @intCast(dest))] = tmp[@as(usize, @intCast(cursor2))];
                res[@as(usize, @intCast(dest))] = tmpIdx[@as(usize, @intCast(cursor2))];
                dest -= 1;
                cursor2 -= 1;

                length2 -= 1;
                if (length2 == 1) {
                    exit = true;
                    break;
                }

                count2 = length2 - gallopLeft(
                    arr[@as(usize, @intCast(cursor1))],
                    tmp,
                    0,
                    length2,
                    length2 - 1,
                    cmp,
                );

                if (count2 != 0) {
                    dest -= @as(isize, @intCast(count2));
                    cursor2 -= @as(isize, @intCast(count2));
                    length2 -= count2;
                    const customDest = @as(usize, @intCast(dest + 1));
                    const customCursor = @as(usize, @intCast(cursor2 + 1));

                    i = 0;
                    while (i < count2) {
                        arr[customDest + i] = tmp[customCursor + i];
                        res[customDest + i] = tmpIdx[customCursor + i];
                        i += 1;
                    }

                    if (length2 <= 1) {
                        exit = true;
                        break;
                    }
                }

                arr[@as(usize, @intCast(dest))] = arr[@as(usize, @intCast(cursor1))];
                res[@as(usize, @intCast(dest))] = res[@as(usize, @intCast(cursor1))];
                dest -= 1;
                cursor1 -= 1;

                length1 -= 1;
                if (length1 == 0) {
                    exit = true;
                    break;
                }

                minGallop -= 1;
                if (count1 < DEFAULT_MIN_GALLOPING && count2 < DEFAULT_MIN_GALLOPING) {
                    break;
                }
            }

            if (exit) {
                break;
            }

            if (minGallop < 0) {
                minGallop = 0;
            }

            minGallop += 2;
        }

        _.minGallop = if (minGallop < 1) 1 else minGallop;

        if (length2 == 1) {
            dest -= @as(isize, @intCast(length1));
            cursor1 -= @as(isize, @intCast(length1));
            const customDest = @as(usize, @intCast(dest + 1));
            const customCursor = @as(usize, @intCast(cursor1 + 1));

            let k: usize = length1;
            while (k > 0) {
                k -= 1;
                arr[customDest + k] = arr[customCursor + k];
                res[customDest + k] = res[customCursor + k];
            }

            arr[@as(usize, @intCast(dest))] = tmp[@as(usize, @intCast(cursor2))];
            res[@as(usize, @intCast(dest))] = tmpIdx[@as(usize, @intCast(cursor2))];
        } else if (length2 == 0) {
            return TimSortError.MergeHighPreconditionViolated;
        } else {
            const base = @as(usize, @intCast(dest - @as(isize, @intCast(length2 - 1))));
            i = 0;
            while (i < length2) {
                arr[base + i] = tmp[i];
                res[base + i] = tmpIdx[i];
                i += 1;
            }
        }
    }
}

/// Sort an `i64` slice in-place over `[lo, hi)` using TimSort with an optional custom comparator
/// (defaults to `alphabeticalCompare`, matching `array-timsort@1.0.3`).
/// Returns a newly allocated `[]usize` permutation array mapping each sorted position to its
/// original index in `array`. Caller owns the returned slice.
pub fn sortRange(
    alloc: std.mem.Allocator,
    array: []i64,
    compare_opt: CompareI64Fn?,
    lo_opt: usize?,
    hi_opt: usize?,
): ![]usize {
    const length = array.len;
    let results = try unsafe { alloc.alloc(usize, length) };
    errdefer { unsafe { alloc.free(results); } }

    let idx: usize = 0;
    while (idx < length) {
        results[idx] = idx;
        idx += 1;
    }

    const cmp = compare_opt orelse alphabeticalCompare;
    let lo: usize = lo_opt orelse 0;
    const hi: usize = hi_opt orelse length;

    if (hi <= lo) {
        return results;
    }

    let remaining = hi - lo;

    // The slice is already sorted
    if (remaining < 2) {
        return results;
    }

    // On small arrays binary insertion sort is used directly
    if (remaining < DEFAULT_MIN_MERGE) {
        const runLen = makeAscendingRun(array, results, lo, hi, cmp);
        binaryInsertionSort(array, results, lo, hi, lo + runLen, cmp);
        return results;
    }

    let ts = try TimSort.init(alloc, array, results, cmp);
    defer ts.deinit();

    const minRun = minRunLength(remaining);

    while (remaining != 0) {
        let runLen = makeAscendingRun(array, results, lo, hi, cmp);
        if (runLen < minRun) {
            const force = if (remaining > minRun) minRun else remaining;
            binaryInsertionSort(array, results, lo, lo + force, lo + runLen, cmp);
            runLen = force;
        }

        ts.pushRun(lo, runLen);
        try ts.mergeRuns();

        remaining -= runLen;
        lo += runLen;
    }

    try ts.forceMergeRuns();
    return results;
}

/// Sort an entire `i64` slice in-place using TimSort.
/// Mirrors `sort(array, compare)` from `array-timsort@1.0.3`.
/// Returns the original-index permutation slice (caller frees with `alloc.free`).
pub fn sort(alloc: std.mem.Allocator, array: []i64, compare_opt: CompareI64Fn?): ![]usize {
    return try sortRange(alloc, array, compare_opt, null, null);
}

/// Sort a slice of string slices (`[][]const u8`) stably in-place, returning the
/// original-index permutation slice (caller frees with `alloc.free`).
pub fn sortStrings(alloc: std.mem.Allocator, array: [][]const u8, compare_opt: CompareStrFn?): ![]usize {
    const length = array.len;
    let results = try unsafe { alloc.alloc(usize, length) };
    errdefer { unsafe { alloc.free(results); } }

    let idx: usize = 0;
    while (idx < length) {
        results[idx] = idx;
        idx += 1;
    }

    if (length < 2) {
        return results;
    }

    const cmp = compare_opt orelse alphabeticalCompareStr;

    // Stable binary insertion sort for strings
    let start: usize = 1;
    while (start < length) {
        const pivot = array[start];
        const pivotIdx = results[start];
        let left: usize = 0;
        let right: usize = start;

        while (left < right) {
            const mid = (left + right) >> 1;
            if (cmp(pivot, array[mid]) < 0) {
                right = mid;
            } else {
                left = mid + 1;
            }
        }

        let n = start - left;
        while (n > 0) {
            array[left + n] = array[left + n - 1];
            results[left + n] = results[left + n - 1];
            n -= 1;
        }

        array[left] = pivot;
        results[left] = pivotIdx;
        start += 1;
    }

    return results;
}

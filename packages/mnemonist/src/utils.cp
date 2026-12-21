// Mnemonist 0.40.8 — Core Utilities, Binary Search, Bitwise, Comparators,
// Hash Functions, Typed Array Helpers, Iterables, Sorting, Merge & String Metrics.
// Migrated from utils/* and sort/* of npm/mnemonist@0.40.8.

const std = @import("std");
import { Hash } from "cap:hash";
import { Sort } from "cap:sort";
import { strEq, eqIgnoreCase } from "cap:ascii";

// ============================================================================
// 1. Comparators & Ordering (utils/comparators.js)
// ============================================================================

/// Three-way comparison ordering result matching mnemonist comparators.
pub enum Ordering: i32 {
    Less = -1,
    Equal = 0,
    Greater = 1,
}

/// Default numeric comparison for f64 values.
pub fn compareNumbers(a: f64, b: f64): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default signed 64-bit integer comparison.
pub fn compareI64(a: i64, b: i64): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default signed 32-bit integer comparison.
pub fn compareI32(a: i32, b: i32): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default unsigned size comparison.
pub fn compareUsize(a: usize, b: usize): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default unsigned 32-bit integer comparison.
pub fn compareU32(a: u32, b: u32): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Default unsigned 64-bit integer comparison.
pub fn compareU64(a: u64, b: u64): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Lexicographical byte-slice string comparison.
pub fn compareStrings(a: []const u8, b: []const u8): i32 {
    const ord = std.mem.order(u8, a, b);
    return switch (ord) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

/// Case-insensitive ASCII lexicographical string comparison.
pub fn compareStringsIgnoreCase(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

/// Reverse comparator wrapper for i64.
pub fn compareI64Desc(a: i64, b: i64): i32 {
    return compareI64(b, a);
}

/// Reverse comparator wrapper for f64.
pub fn compareNumbersDesc(a: f64, b: f64): i32 {
    return compareNumbers(b, a);
}

/// Reverse comparator wrapper for usize.
pub fn compareUsizeDesc(a: usize, b: usize): i32 {
    return compareUsize(b, a);
}

/// Reverse comparator wrapper for strings.
pub fn compareStringsDesc(a: []const u8, b: []const u8): i32 {
    return compareStrings(b, a);
}

/// Generic default comparator for ordered scalar types.
pub fn defaultCompare(comptime T: type, a: T, b: T): i32 {
    if (a < b) return -1;
    if (a > b) return 1;
    return 0;
}

/// Generic reverse comparator for ordered scalar types.
pub fn reverseCompare(comptime T: type, a: T, b: T): i32 {
    if (a > b) return -1;
    if (a < b) return 1;
    return 0;
}

/// Generic default equality check.
pub fn defaultEqual(comptime T: type, a: T, b: T): bool {
    return a == b;
}

/// String equality helper delegating to cap:ascii.
pub fn stringEqual(a: []const u8, b: []const u8): bool {
    return strEq(a, b);
}

/// Case-insensitive string equality helper delegating to cap:ascii.
pub fn stringEqualIgnoreCase(a: []const u8, b: []const u8): bool {
    return eqIgnoreCase(a, b);
}

// ============================================================================
// 2. Bitwise Utilities (utils/bitwise.js)
// ============================================================================

/// Count leading zeros in a 32-bit unsigned integer.
pub fn clz32(x: u32): u32 {
    return u32(@clz(x));
}

/// Count trailing zeros in a 32-bit unsigned integer.
pub fn ctz32(x: u32): u32 {
    return u32(@ctz(x));
}

/// Count set bits (Hamming weight / popcount) in a 32-bit unsigned integer.
pub fn popcount32(x: u32): u32 {
    return u32(@popCount(x));
}

/// Count set bits (Hamming weight / popcount) in a 64-bit unsigned integer.
pub fn popcount64(x: u64): u32 {
    return u32(@popCount(x));
}

/// Returns true if n is a positive power of two.
pub fn isPowerOfTwo(n: usize): bool {
    return n != 0 && (n & (n - 1)) == 0;
}

/// Returns the smallest power of two >= n (minimum 1).
pub fn nextPowerOfTwo(n: usize): usize {
    if (n <= 1) return 1;
    let v: usize = n - 1;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    if (@sizeOf(usize) >= 8) {
        v |= v >> 32;
    }
    return v + 1;
}

/// Floor of base-2 logarithm for positive usize (returns 0 for 0).
pub fn log2Floor(n: usize): u32 {
    if (n == 0) return 0;
    const bits: u32 = @bitSizeOf(usize);
    return bits - 1 - u32(@clz(n));
}

/// Ceiling of base-2 logarithm for positive usize (returns 0 for <= 1).
pub fn log2Ceil(n: usize): u32 {
    if (n <= 1) return 0;
    return log2Floor(n - 1) + 1;
}

/// Most significant set bit index (0-based), or null if x == 0.
pub fn msbIndex(x: u32): u32? {
    if (x == 0) return null;
    return 31 - clz32(x);
}

/// Least significant set bit index (0-based), or null if x == 0.
pub fn lsbIndex(x: u32): u32? {
    if (x == 0) return null;
    return ctz32(x);
}

/// Left bit rotation for u32.
pub fn rotateLeft32(x: u32, r: u5): u32 {
    return std.math.rotl(u32, x, r);
}

/// Right bit rotation for u32.
pub fn rotateRight32(x: u32, r: u5): u32 {
    return std.math.rotr(u32, x, r);
}

/// Reverse bit order of a 32-bit integer.
pub fn reverseBits32(x: u32): u32 {
    return @bitReverse(x);
}

/// Rank of bit `pos` (0..32) inside a 32-bit word: number of 1-bits in [0, pos).
pub fn bitRank32(word: u32, pos: u32): u32 {
    if (pos == 0) return 0;
    if (pos >= 32) return popcount32(word);
    const shift: u5 = pos as u5;
    const mask: u32 = (@as(u32, 1) << shift) - 1;
    return popcount32(word & mask);
}

/// Select the `k`-th set bit (1-based) in a 32-bit word, returning its index (0..31) or null.
pub fn bitSelect32(word: u32, k: u32): u32? {
    if (k == 0) return null;
    let remaining: u32 = k;
    let w: u32 = word;
    while (w != 0) {
        const tz: u32 = ctz32(w);
        if (remaining == 1) return tz;
        remaining -= 1;
        w &= w - 1;
    }
    return null;
}

/// Isolate the lowest set bit of x.
pub fn lowestSetBit(x: u32): u32 {
    return x & (0 -% x);
}

/// Clear the lowest set bit of x.
pub fn clearLowestSetBit(x: u32): u32 {
    return x & (x -% 1);
}

// ============================================================================
// 3. Hash Tables & Hashing Utilities (utils/murmurhash3.js, utils/hash-tables.js)
// ============================================================================

/// Compute MurmurHash3 32-bit hash of a byte slice (delegating to cap:hash).
pub fn murmurHash3(data: []const u8, seed: u32 = 0): u32 {
    return Hash.murmur3(data, seed);
}

/// Compute dual 32-bit hashes (h1, h2) for Kirsh-Mitzenmacher double hashing (Bloom filters).
pub struct DoubleHash {
    h1: u32,
    h2: u32,
}

pub fn murmurHash3Double(data: []const u8, seed1: u32 = 0, seed2: u32 = 0x9747b28c): DoubleHash {
    const h1 = Hash.murmur3(data, seed1);
    const h2 = Hash.murmur3(data, seed2);
    return DoubleHash{ h1: h1, h2: h2 };
}

/// FNV-1a 32-bit hash for fast lightweight hashing.
pub fn fnv1a32(data: []const u8): u32 {
    let h: u32 = 2166136261;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= u32(data[i]);
        h = h *% 16777619;
    }
    return h;
}

/// FNV-1a 64-bit hash for fast 64-bit hashing.
pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= u64(data[i]);
        h = h *% 1099511628211;
    }
    return h;
}

/// High-speed 64-bit Wyhash delegating to cap:hash.
pub fn wyhashStr(data: []const u8, seed: u64 = 0): u64 {
    return Hash.wyhash(data, seed);
}

/// Compute hash table capacity as next power of two >= ceil(size / load_factor).
pub fn hashTableCapacity(expected_size: usize, load_factor: f64 = 0.75): usize {
    const lf: f64 = if (load_factor <= 0.05 || load_factor >= 0.99) 0.75 else load_factor;
    const raw_f: f64 = @as(f64, @floatFromInt(expected_size)) / lf;
    const needed: usize = @intFromFloat(@ceil(raw_f));
    const cap = nextPowerOfTwo(if (needed < 8) 8 else needed);
    return cap;
}

/// Compute power-of-two capacity directly from a minimum element count.
pub fn nextPowerOfTwoCapacity(min_cap: usize): usize {
    return nextPowerOfTwo(if (min_cap < 4) 4 else min_cap);
}

/// Integer avalanche mixer (SplitMix64 finalizer).
pub fn hashU64(x: u64): u64 {
    let z: u64 = x +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Integer avalanche mixer for 32-bit integers.
pub fn hashU32(x: u32): u32 {
    let h: u32 = x;
    h ^= h >> 16;
    h = h *% 0x7feb352d;
    h ^= h >> 15;
    h = h *% 0x846ca68b;
    h ^= h >> 16;
    return h;
}

// ============================================================================
// 4. Typed Array Helpers (utils/typed-arrays.js)
// ============================================================================

/// Enumeration of typed array element kinds matching JS TypedArray constructors.
pub enum TypedArrayKind {
    Uint8,
    Uint8Clamped,
    Int8,
    Uint16,
    Int16,
    Uint32,
    Int32,
    Float32,
    Float64,
    Usize,
}

/// Select the minimal unsigned integer pointer array kind capable of indexing `max_value` elements.
pub fn getPointerArrayKind(max_value: usize): TypedArrayKind {
    if (max_value <= 0xFF) return .Uint8;
    if (max_value <= 0xFFFF) return .Uint16;
    if (max_value <= 0xFFFF_FFFF) return .Uint32;
    return .Usize;
}

/// Return byte width for a given TypedArrayKind.
pub fn getByteWidth(kind: TypedArrayKind): usize {
    return switch (kind) {
        .Uint8 | .Uint8Clamped | .Int8 => 1,
        .Uint16 | .Int16 => 2,
        .Uint32 | .Int32 | .Float32 => 4,
        .Float64 => 8,
        .Usize => @sizeOf(usize),
    };
}

/// Return true if the TypedArrayKind represents a signed integer or float.
pub fn isSignedKind(kind: TypedArrayKind): bool {
    return switch (kind) {
        .Int8 | .Int16 | .Int32 | .Float32 | .Float64 => true,
        else => false,
    };
}

/// Return true if the TypedArrayKind represents a floating-point type.
pub fn isFloatKind(kind: TypedArrayKind): bool {
    return switch (kind) {
        .Float32 | .Float64 => true,
        else => false,
    };
}

/// Clamp an i64 into Uint8Clamped range [0, 255].
pub fn clampUint8(v: i64): u8 {
    if (v <= 0) return 0;
    if (v >= 255) return 255;
    return v as u8;
}

/// Clamp an f64 into Uint8Clamped range [0, 255] with round-to-nearest.
pub fn clampUint8F64(v: f64): u8 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(@round(v));
}

// ============================================================================
// 5. Binary Search Utilities (utils/binary-search.js)
// ============================================================================

/// Standard binary search on a sorted slice of ordered scalar elements.
/// Returns the index of `target` if found, or null otherwise.
pub fn binarySearch(comptime T: type, slice: []const T, target: T): usize? {
    if (slice.len == 0) return null;
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        const cur = slice[mid];
        if (cur < target) {
            lo = mid + 1;
        } else if (cur > target) {
            hi = mid;
        } else {
            return mid;
        }
    }
    return null;
}

/// Binary search with a custom comparator function `cmp(a, b) -> i32`.
pub fn binarySearchWith(comptime T: type, slice: []const T, target: T, cmp: fn(T, T) i32): usize? {
    if (slice.len == 0) return null;
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        const c = cmp(slice[mid], target);
        if (c < 0) {
            lo = mid + 1;
        } else if (c > 0) {
            hi = mid;
        } else {
            return mid;
        }
    }
    return null;
}

/// Lower bound: returns the smallest index `i` in `[0, slice.len]` such that `slice[i] >= target`.
pub fn lowerBound(comptime T: type, slice: []const T, target: T): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (slice[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Lower bound with a custom comparator `cmp(a, b) -> i32`.
pub fn lowerBoundWith(comptime T: type, slice: []const T, target: T, cmp: fn(T, T) i32): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (cmp(slice[mid], target) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Upper bound: returns the smallest index `i` in `[0, slice.len]` such that `slice[i] > target`.
pub fn upperBound(comptime T: type, slice: []const T, target: T): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (slice[mid] <= target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Upper bound with a custom comparator `cmp(a, b) -> i32`.
pub fn upperBoundWith(comptime T: type, slice: []const T, target: T, cmp: fn(T, T) i32): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (cmp(slice[mid], target) <= 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Search in a subrange `[lo_init, hi_init)` using lower bound.
pub fn lowerBoundRange(comptime T: type, slice: []const T, target: T, lo_init: usize, hi_init: usize): usize {
    let lo: usize = if (lo_init > slice.len) slice.len else lo_init;
    let hi: usize = if (hi_init > slice.len) slice.len else hi_init;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        if (slice[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Exponential (galloping) search for sorted slices, ideal when target is near the start.
pub fn gallopingSearch(comptime T: type, slice: []const T, target: T): usize? {
    if (slice.len == 0) return null;
    if (slice[0] == target) return 0;
    let bound: usize = 1;
    while (bound < slice.len && slice[bound] < target) {
        bound <<= 1;
    }
    const lo = bound >> 1;
    const hi = if (bound + 1 < slice.len) bound + 1 else slice.len;
    const pos = lowerBoundRange(T, slice, target, lo, hi);
    if (pos < slice.len && slice[pos] == target) return pos;
    return null;
}

/// Interpolation search for uniformly distributed sorted i64 slices.
pub fn interpolationSearchI64(slice: []const i64, target: i64): usize? {
    if (slice.len == 0) return null;
    let lo: usize = 0;
    let hi: usize = slice.len - 1;
    while (lo <= hi && target >= slice[lo] && target <= slice[hi]) {
        if (lo == hi) {
            if (slice[lo] == target) return lo;
            return null;
        }
        const denom: i128 = i128(slice[hi]) - i128(slice[lo]);
        if (denom == 0) {
            if (slice[lo] == target) return lo;
            return null;
        }
        const num: i128 = (i128(target) - i128(slice[lo])) * i128(hi - lo);
        const offset: usize = usize(@divTrunc(num, denom));
        const pos = lo + offset;
        if (slice[pos] == target) return pos;
        if (slice[pos] < target) {
            lo = pos + 1;
        } else {
            if (pos == 0) return null;
            hi = pos - 1;
        }
    }
    return null;
}

// ============================================================================
// 6. Iterable Helpers (utils/iterables.js)
// ============================================================================

/// Forward slice iterator.
pub struct SliceIter<T> {
    data: []const T,
    index: usize = 0,

    pub static fn init(data: []const T): SliceIter<T> {
        return SliceIter<T>{ data: data, index: 0 };
    }

    pub fn next(*_): T? {
        if (_.index >= _.data.len) return null;
        const v = _.data[_.index];
        _.index += 1;
        return v;
    }

    pub fn remaining(): usize {
        if (_.index >= _.data.len) return 0;
        return _.data.len - _.index;
    }

    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Reverse slice iterator.
pub struct ReverseSliceIter<T> {
    data: []const T,
    index: usize,

    pub static fn init(data: []const T): ReverseSliceIter<T> {
        return ReverseSliceIter<T>{ data: data, index: data.len };
    }

    pub fn next(*_): T? {
        if (_.index == 0) return null;
        _.index -= 1;
        return _.data[_.index];
    }

    pub fn remaining(): usize {
        return _.index;
    }
}

/// Integer range iterator [start, end) with configurable step.
pub struct RangeIter {
    current: i64,
    end: i64,
    step: i64 = 1,

    pub static fn init(start: i64, end: i64, step: i64 = 1): RangeIter {
        return RangeIter{
            current: start,
            end: end,
            step: if (step == 0) 1 else step,
        };
    }

    pub fn next(*_): i64? {
        if (_.step > 0) {
            if (_.current >= _.end) return null;
        } else {
            if (_.current <= _.end) return null;
        }
        const v = _.current;
        _.current += _.step;
        return v;
    }
}

/// Key-value pair tuple struct used across map iterators and entries.
pub struct Entry<K, V> {
    key: K,
    value: V,
}

/// Take up to `n` elements from a slice.
pub fn takeSlice(comptime T: type, slice: []const T, n: usize): []const T {
    const end = if (n < slice.len) n else slice.len;
    return slice[0..end];
}

/// Skip up to `n` elements from a slice.
pub fn skipSlice(comptime T: type, slice: []const T, n: usize): []const T {
    const start = if (n < slice.len) n else slice.len;
    return slice[start..];
}

/// Check whether a slice is sorted in ascending order.
pub fn isSorted(comptime T: type, slice: []const T): bool {
    if (slice.len <= 1) return true;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        if (slice[i] < slice[i - 1]) return false;
    }
    return true;
}

/// Check whether a slice is sorted according to comparator `cmp`.
pub fn isSortedWith(comptime T: type, slice: []const T, cmp: fn(T, T) i32): bool {
    if (slice.len <= 1) return true;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        if (cmp(slice[i], slice[i - 1]) < 0) return false;
    }
    return true;
}

// ============================================================================
// 7. Sorting Algorithms (sort/insertion.js, sort/quick.js, radixSort, mergeSort)
// ============================================================================

/// In-place insertion sort on a mutable slice of ordered scalar elements.
pub fn insertionSort(comptime T: type, slice: []T) {
    if (slice.len <= 1) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1] > key) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

/// In-place insertion sort with a custom comparator `cmp(a, b) -> i32`.
pub fn insertionSortBy(comptime T: type, slice: []T, cmp: fn(T, T) i32) {
    if (slice.len <= 1) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && cmp(slice[j - 1], key) > 0) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

/// In-place quicksort delegating to cap:sort PDQSort for scalar ascending sort.
pub fn quickSort(comptime T: type, slice: []T) {
    if (slice.len <= 1) return;
    if (slice.len <= 24) {
        insertionSort(T, slice);
        return;
    }
    Sort.asc(slice);
}

/// Internal median-of-three pivot selection for quickSortBy.
fn medianOfThreeBy(comptime T: type, slice: []T, lo: usize, hi: usize, cmp: fn(T, T) i32): usize {
    const mid = lo + ((hi - lo) >> 1);
    if (cmp(slice[mid], slice[lo]) < 0) {
        const tmp = slice[lo];
        slice[lo] = slice[mid];
        slice[mid] = tmp;
    }
    if (cmp(slice[hi], slice[lo]) < 0) {
        const tmp = slice[lo];
        slice[lo] = slice[hi];
        slice[hi] = tmp;
    }
    if (cmp(slice[hi], slice[mid]) < 0) {
        const tmp = slice[mid];
        slice[mid] = slice[hi];
        slice[hi] = tmp;
    }
    return mid;
}

/// In-place iterative Hoare-partition quicksort with custom comparator `cmp`.
pub fn quickSortBy(comptime T: type, slice: []T, cmp: fn(T, T) i32) {
    if (slice.len <= 1) return;
    if (slice.len <= 24) {
        insertionSortBy(T, slice, cmp);
        return;
    }

    let stack_lo: [64]usize = [0; 64];
    let stack_hi: [64]usize = [0; 64];
    let top: usize = 0;

    stack_lo[top] = 0;
    stack_hi[top] = slice.len - 1;
    top += 1;

    while (top > 0) {
        top -= 1;
        let lo = stack_lo[top];
        let hi = stack_hi[top];

        while (lo < hi) {
            if (hi - lo + 1 <= 24) {
                insertionSortBy(T, slice[lo .. hi + 1], cmp);
                break;
            }
            const mid = medianOfThreeBy(T, slice, lo, hi, cmp);
            const pivot = slice[mid];
            let i = lo;
            let j = hi;
            while (true) {
                while (cmp(slice[i], pivot) < 0) : (i += 1) {}
                while (cmp(slice[j], pivot) > 0) : (j -= 1) {}
                if (i >= j) break;
                const tmp = slice[i];
                slice[i] = slice[j];
                slice[j] = tmp;
                i += 1;
                j -= 1;
            }
            const left_len = j - lo;
            const right_len = hi - (j + 1);
            if (left_len < right_len) {
                if (j + 1 < hi && top < 64) {
                    stack_lo[top] = j + 1;
                    stack_hi[top] = hi;
                    top += 1;
                }
                hi = j;
            } else {
                if (lo < j && top < 64) {
                    stack_lo[top] = lo;
                    stack_hi[top] = j;
                    top += 1;
                }
                lo = j + 1;
            }
        }
    }
}

/// LSD Radix Sort (base 256, 4 passes) for u32 slices. O(N) time.
pub fn radixSortU32(allocator: std.mem.Allocator, slice: []u32)! {
    if (slice.len <= 1) return;
    if (slice.len <= 32) {
        insertionSort(u32, slice);
        return;
    }
    const aux = try unsafe { allocator.alloc(u32, slice.len) };
    defer { unsafe { allocator.free(aux); } }

    let src: []u32 = slice;
    let dst: []u32 = aux;
    let pass: u32 = 0;
    while (pass < 4) : (pass += 1) {
        const shift: u5 = (pass * 8) as u5;
        let counts: [256]usize = [0; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const bucket: usize = usize((src[i] >> shift) & 0xFF);
            counts[bucket] += 1;
        }
        let sum: usize = 0;
        let b: usize = 0;
        while (b < 256) : (b += 1) {
            const c = counts[b];
            counts[b] = sum;
            sum += c;
        }
        i = 0;
        while (i < src.len) : (i += 1) {
            const v = src[i];
            const bucket: usize = usize((v >> shift) & 0xFF);
            dst[counts[bucket]] = v;
            counts[bucket] += 1;
        }
        const tmp = src;
        src = dst;
        dst = tmp;
    }
}

/// LSD Radix Sort (base 256, 8 passes) for u64 slices. O(N) time.
pub fn radixSortU64(allocator: std.mem.Allocator, slice: []u64)! {
    if (slice.len <= 1) return;
    if (slice.len <= 32) {
        insertionSort(u64, slice);
        return;
    }
    const aux = try unsafe { allocator.alloc(u64, slice.len) };
    defer { unsafe { allocator.free(aux); } }

    let src: []u64 = slice;
    let dst: []u64 = aux;
    let pass: u32 = 0;
    while (pass < 8) : (pass += 1) {
        const shift: u6 = (pass * 8) as u6;
        let counts: [256]usize = [0; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const bucket: usize = usize((src[i] >> shift) & 0xFF);
            counts[bucket] += 1;
        }
        let sum: usize = 0;
        let b: usize = 0;
        while (b < 256) : (b += 1) {
            const c = counts[b];
            counts[b] = sum;
            sum += c;
        }
        i = 0;
        while (i < src.len) : (i += 1) {
            const v = src[i];
            const bucket: usize = usize((v >> shift) & 0xFF);
            dst[counts[bucket]] = v;
            counts[bucket] += 1;
        }
        const tmp = src;
        src = dst;
        dst = tmp;
    }
}

// ============================================================================
// 8. Merge Utilities (utils/merge.js)
// ============================================================================

/// Merge two sorted slices into a newly allocated sorted slice (ascending).
pub fn mergeSortedSlices(comptime T: type, allocator: std.mem.Allocator, a: []const T, b: []const T): ([]T)! {
    let out = try unsafe { allocator.alloc(T, a.len + b.len) };
    let i: usize = 0;
    let j: usize = 0;
    let k: usize = 0;
    while (i < a.len && j < b.len) {
        if (a[i] <= b[j]) {
            out[k] = a[i];
            i += 1;
        } else {
            out[k] = b[j];
            j += 1;
        }
        k += 1;
    }
    while (i < a.len) : (i += 1) {
        out[k] = a[i];
        k += 1;
    }
    while (j < b.len) : (j += 1) {
        out[k] = b[j];
        k += 1;
    }
    return out;
}

/// Merge two sorted slices with a custom comparator into a newly allocated sorted slice.
pub fn mergeSortedSlicesBy(
    comptime T: type,
    allocator: std.mem.Allocator,
    a: []const T,
    b: []const T,
    cmp: fn(T, T) i32,
): ([]T)! {
    let out = try unsafe { allocator.alloc(T, a.len + b.len) };
    let i: usize = 0;
    let j: usize = 0;
    let k: usize = 0;
    while (i < a.len && j < b.len) {
        if (cmp(a[i], b[j]) <= 0) {
            out[k] = a[i];
            i += 1;
        } else {
            out[k] = b[j];
            j += 1;
        }
        k += 1;
    }
    while (i < a.len) : (i += 1) {
        out[k] = a[i];
        k += 1;
    }
    while (j < b.len) : (j += 1) {
        out[k] = b[j];
        k += 1;
    }
    return out;
}

/// Merge two sorted slices deduplicating adjacent equal elements (union of sorted arrays).
pub fn mergeUniqueSorted(comptime T: type, allocator: std.mem.Allocator, a: []const T, b: []const T): ([]T)! {
    let list: std.ArrayListUnmanaged(T) = .empty;
    try list.ensureTotalCapacity(allocator, a.len + b.len);
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        let next_v: T = undefined;
        if (a[i] < b[j]) {
            next_v = a[i];
            i += 1;
        } else if (b[j] < a[i]) {
            next_v = b[j];
            j += 1;
        } else {
            next_v = a[i];
            i += 1;
            j += 1;
        }
        if (list.items.len == 0 || list.items[list.items.len - 1] != next_v) {
            try list.append(allocator, next_v);
        }
    }
    while (i < a.len) : (i += 1) {
        if (list.items.len == 0 || list.items[list.items.len - 1] != a[i]) {
            try list.append(allocator, a[i]);
        }
    }
    while (j < b.len) : (j += 1) {
        if (list.items.len == 0 || list.items[list.items.len - 1] != b[j]) {
            try list.append(allocator, b[j]);
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Intersect two sorted slices returning elements present in both (deduplicated).
pub fn intersectSorted(comptime T: type, allocator: std.mem.Allocator, a: []const T, b: []const T): ([]T)! {
    let list: std.ArrayListUnmanaged(T) = .empty;
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        if (a[i] < b[j]) {
            i += 1;
        } else if (b[j] < a[i]) {
            j += 1;
        } else {
            if (list.items.len == 0 || list.items[list.items.len - 1] != a[i]) {
                try list.append(allocator, a[i]);
            }
            i += 1;
            j += 1;
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Difference of two sorted slices (elements in `a` not in `b`).
pub fn differenceSorted(comptime T: type, allocator: std.mem.Allocator, a: []const T, b: []const T): ([]T)! {
    let list: std.ArrayListUnmanaged(T) = .empty;
    let i: usize = 0;
    let j: usize = 0;
    while (i < a.len && j < b.len) {
        if (a[i] < b[j]) {
            try list.append(allocator, a[i]);
            i += 1;
        } else if (b[j] < a[i]) {
            j += 1;
        } else {
            i += 1;
            j += 1;
        }
    }
    while (i < a.len) : (i += 1) {
        try list.append(allocator, a[i]);
    }
    return try list.toOwnedSlice(allocator);
}

/// K-way merge of multiple sorted slices into a single sorted slice.
pub fn kWayMerge(comptime T: type, allocator: std.mem.Allocator, lists: []const []const T): ([]T)! {
    let total: usize = 0;
    let l: usize = 0;
    while (l < lists.len) : (l += 1) {
        total += lists[l].len;
    }
    if (total == 0) return try unsafe { allocator.alloc(T, 0) };

    let out = try unsafe { allocator.alloc(T, total) };
    let cursors = try unsafe { allocator.alloc(usize, lists.len) };
    defer { unsafe { allocator.free(cursors); } }
    @memset(cursors, 0);

    let out_idx: usize = 0;
    while (out_idx < total) : (out_idx += 1) {
        let best_list: usize = 0;
        let found: bool = false;
        let best_val: T = undefined;

        let k: usize = 0;
        while (k < lists.len) : (k += 1) {
            if (cursors[k] < lists[k].len) {
                const candidate = lists[k][cursors[k]];
                if (!found || candidate < best_val) {
                    best_val = candidate;
                    best_list = k;
                    found = true;
                }
            }
        }
        out[out_idx] = best_val;
        cursors[best_list] += 1;
    }
    return out;
}

/// Stable bottom-up merge sort for arbitrary slices with custom comparator.
pub fn mergeSortBy(comptime T: type, allocator: std.mem.Allocator, slice: []T, cmp: fn(T, T) i32)! {
    const n = slice.len;
    if (n <= 1) return;
    if (n <= 24) {
        insertionSortBy(T, slice, cmp);
        return;
    }
    let aux = try unsafe { allocator.alloc(T, n) };
    defer { unsafe { allocator.free(aux); } }

    let width: usize = 1;
    while (width < n) : (width <<= 1) {
        let i: usize = 0;
        while (i < n) : (i += width * 2) {
            const left = i;
            const mid = if (i + width < n) i + width else n;
            const right = if (i + width * 2 < n) i + width * 2 else n;

            let p = left;
            let q = mid;
            let r = left;
            while (p < mid && q < right) {
                if (cmp(slice[p], slice[q]) <= 0) {
                    aux[r] = slice[p];
                    p += 1;
                } else {
                    aux[r] = slice[q];
                    q += 1;
                }
                r += 1;
            }
            while (p < mid) : (p += 1) {
                aux[r] = slice[p];
                r += 1;
            }
            while (q < right) : (q += 1) {
                aux[r] = slice[q];
                r += 1;
            }
            @memcpy(slice[left..right], aux[left..right]);
        }
    }
}

// ============================================================================
// 9. String Distance & Similarity Metrics (Levenshtein / Damerau / Hamming)
// ============================================================================

/// Compute exact Levenshtein edit distance between two byte strings.
/// Uses O(min(m, n)) space with stack fast-path for strings up to 256 bytes.
pub fn levenshteinDistance(a: []const u8, b: []const u8): usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    if (strEq(a, b)) return 0;

    // Trim common prefix and suffix
    let start: usize = 0;
    let end_a: usize = a.len;
    let end_b: usize = b.len;
    while (start < end_a && start < end_b && a[start] == b[start]) {
        start += 1;
    }
    while (end_a > start && end_b > start && a[end_a - 1] == b[end_b - 1]) {
        end_a -= 1;
        end_b -= 1;
    }
    const sa = a[start..end_a];
    const sb = b[start..end_b];
    if (sa.len == 0) return sb.len;
    if (sb.len == 0) return sa.len;

    // Ensure shorter string is in `short_s`
    const short_s = if (sa.len <= sb.len) sa else sb;
    const long_s = if (sa.len <= sb.len) sb else sa;
    const m = short_s.len;
    const n = long_s.len;

    let stack_row: [257]usize = [0; 257];
    let heap_row: ([]usize)? = null;
    defer {
        if (hr := heap_row) {
            unsafe { std.heap.page_allocator.free(hr); }
        }
    }

    let row: []usize = undefined;
    if (m <= 256) {
        row = stack_row[0 .. m + 1];
    } else {
        const allocated = unsafe { std.heap.page_allocator.alloc(usize, m + 1) } catch {
            return if (m > n) m else n;
        };
        heap_row = allocated;
        row = allocated;
    }

    let j: usize = 0;
    while (j <= m) : (j += 1) {
        row[j] = j;
    }

    let i: usize = 0;
    while (i < n) : (i += 1) {
        let prev_diag = row[0];
        row[0] = i + 1;
        const ch_long = long_s[i];
        j = 0;
        while (j < m) : (j += 1) {
            const old_val = row[j + 1];
            const cost: usize = if (ch_long == short_s[j]) 0 else 1;
            const del_cost = old_val + 1;
            const ins_cost = row[j] + 1;
            const sub_cost = prev_diag + cost;
            let best = if (del_cost < ins_cost) del_cost else ins_cost;
            if (sub_cost < best) best = sub_cost;
            row[j + 1] = best;
            prev_diag = old_val;
        }
    }
    return row[m];
}

/// Bounded Levenshtein distance: returns distance if `<= max_dist`, otherwise `null`.
/// Early-exits when length difference or minimum row cost exceeds `max_dist`.
pub fn boundedLevenshtein(a: []const u8, b: []const u8, max_dist: usize): usize? {
    const diff = if (a.len >= b.len) a.len - b.len else b.len - a.len;
    if (diff > max_dist) return null;
    if (max_dist == 0) {
        return if (strEq(a, b)) 0 else null;
    }
    const d = levenshteinDistance(a, b);
    if (d <= max_dist) return d;
    return null;
}

/// Optimal String Alignment (restricted Damerau-Levenshtein) edit distance allowing adjacent transpositions.
pub fn damerauLevenshteinDistance(a: []const u8, b: []const u8): usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    if (strEq(a, b)) return 0;

    const m = a.len;
    const n = b.len;
    const cols = n + 1;
    const alloc = std.heap.page_allocator;
    let mat = unsafe { alloc.alloc(usize, (m + 1) * cols) } catch return levenshteinDistance(a, b);
    defer { unsafe { alloc.free(mat); } }

    let i: usize = 0;
    while (i <= m) : (i += 1) {
        mat[i * cols] = i;
    }
    let j: usize = 0;
    while (j <= n) : (j += 1) {
        mat[j] = j;
    }

    i = 1;
    while (i <= m) : (i += 1) {
        j = 1;
        while (j <= n) : (j += 1) {
            const cost: usize = if (a[i - 1] == b[j - 1]) 0 else 1;
            const del_c = mat[(i - 1) * cols + j] + 1;
            const ins_c = mat[i * cols + (j - 1)] + 1;
            const sub_c = mat[(i - 1) * cols + (j - 1)] + cost;
            let best = if (del_c < ins_c) del_c else ins_c;
            if (sub_c < best) best = sub_c;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) {
                const trans_c = mat[(i - 2) * cols + (j - 2)] + 1;
                if (trans_c < best) best = trans_c;
            }
            mat[i * cols + j] = best;
        }
    }
    return mat[m * cols + n];
}

/// Hamming distance between two equal-length byte slices (returns null if lengths differ).
pub fn hammingDistance(a: []const u8, b: []const u8): usize? {
    if (a.len != b.len) return null;
    let d: usize = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) d += 1;
    }
    return d;
}

/// Normalized Levenshtein similarity in [0.0, 1.0].
pub fn levenshteinSimilarity(a: []const u8, b: []const u8): f64 {
    const max_len = if (a.len > b.len) a.len else b.len;
    if (max_len == 0) return 1.0;
    const d = levenshteinDistance(a, b);
    return 1.0 - (@as(f64, @floatFromInt(d)) / @as(f64, @floatFromInt(max_len)));
}

/// Euclidean distance between two equal-length f64 coordinate vectors.
pub fn euclideanDistance(a: []const f64, b: []const f64): f64 {
    const n = if (a.len < b.len) a.len else b.len;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const diff = a[i] - b[i];
        sum += diff * diff;
    }
    return @sqrt(sum);
}

/// Squared Euclidean distance between two equal-length f64 coordinate vectors.
pub fn squaredEuclideanDistance(a: []const f64, b: []const f64): f64 {
    const n = if (a.len < b.len) a.len else b.len;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const diff = a[i] - b[i];
        sum += diff * diff;
    }
    return sum;
}

/// Manhattan (L1) distance between two equal-length f64 coordinate vectors.
pub fn manhattanDistance(a: []const f64, b: []const f64): f64 {
    const n = if (a.len < b.len) a.len else b.len;
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        sum += @abs(a[i] - b[i]);
    }
    return sum;
}

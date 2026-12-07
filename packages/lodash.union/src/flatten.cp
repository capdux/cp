// lodash.union internal array, flatten, and deduplication algorithms
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    UnionError,
    JsVal,
    eq,
    baseIsNaN,
    isFlattenable,
    isArrayLikeObject,
    SetCache,
} from "./cache.cp";

pub const PredicateFn = *const fn (value: JsVal) bool;
pub const IterateeFn = *const fn (value: JsVal) JsVal;
pub const ComparatorFn = *const fn (arr_val: JsVal, oth_val: JsVal) bool;

/// Appends the elements of `values` to `result` (matching lodash `arrayPush`).
pub fn arrayPush(
    alloc: std.mem.Allocator,
    result: *std.ArrayListUnmanaged(JsVal),
    values: []const JsVal,
): !void {
    result.appendSlice(alloc, values) catch return UnionError.OutOfMemory;
}

/// The base implementation of `_.flatten` with support for restricting flattening
/// via `predicate` and `is_strict` (matching lodash `baseFlatten`).
pub fn baseFlattenInto(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    depth: usize,
    predicate: (*const fn (value: JsVal) bool)?,
    is_strict: bool,
    result: *std.ArrayListUnmanaged(JsVal),
): !void {
    const pred: *const fn (value: JsVal) bool = predicate ?? &isFlattenable;
    for (value of array) {
        if (depth > 0 && pred(value)) {
            if (nested := value.asSlice()) {
                if (depth > 1) {
                    try baseFlattenInto(alloc, nested, depth - 1, pred, is_strict, result);
                } else {
                    try arrayPush(alloc, result, nested);
                }
            } else if (!is_strict) {
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
        } else if (!is_strict) {
            result.append(alloc, value) catch return UnionError.OutOfMemory;
        }
    }
}

/// Flattens `array` up to `depth` levels using `predicate` and `is_strict`,
/// returning a newly allocated `JsVal` slice.
pub fn baseFlatten(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    depth: usize,
    predicate: (*const fn (value: JsVal) bool)?,
    is_strict: bool,
): ![]JsVal {
    let result: std.ArrayListUnmanaged(JsVal) = .empty;
    errdefer result.deinit(alloc);
    try baseFlattenInto(alloc, array, depth, predicate, is_strict, &result);
    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

/// Flattens `array` a single level deep.
pub fn flatten(alloc: std.mem.Allocator, array: []const JsVal): ![]JsVal {
    return baseFlatten(alloc, array, 1, null, false);
}

/// Recursively flattens `array` up to `depth` times.
pub fn flattenDepth(alloc: std.mem.Allocator, array: []const JsVal, depth: usize): ![]JsVal {
    return baseFlatten(alloc, array, depth, null, false);
}

/// Flattens an array of `JsVal` values strictly keeping only array-like objects (used by `union`).
pub fn flattenArrayLikeObjects(alloc: std.mem.Allocator, arrays: []const JsVal): ![]JsVal {
    return baseFlatten(alloc, arrays, 1, &isArrayLikeObject, true);
}

/// The base implementation of `findIndex` and `findLastIndex`.
pub fn baseFindIndex(
    array: []const JsVal,
    predicate: *const fn (value: JsVal) bool,
    from_index: usize,
    from_right: bool,
): isize {
    const length = array.len;
    if (length == 0) return -1;
    if (from_right) {
        let idx: isize = @intCast(if (from_index < length) from_index else length - 1);
        while (idx >= 0) {
            const u: usize = @intCast(idx);
            if (predicate(array[u])) return idx;
            idx -= 1;
        }
        return -1;
    }
    let idx = from_index;
    while (idx < length) {
        if (predicate(array[idx])) return @intCast(idx);
        idx += 1;
    }
    return -1;
}

/// A specialized version of `indexOf` performing strict equality comparisons.
pub fn strictIndexOf(array: []const JsVal, value: JsVal, from_index: usize): isize {
    let idx = from_index;
    while (idx < array.len) {
        if (eq(array[idx], value)) return @intCast(idx);
        idx += 1;
    }
    return -1;
}

/// The base implementation of `indexOf` supporting NaN matching via `baseIsNaN`.
pub fn baseIndexOf(array: []const JsVal, value: JsVal, from_index: usize): isize {
    if (baseIsNaN(value)) {
        return baseFindIndex(array, &baseIsNaN, from_index, false);
    }
    return strictIndexOf(array, value, from_index);
}

/// Checks if `value` is in `array` using SameValueZero equality.
pub fn arrayIncludes(array: []const JsVal, value: JsVal): bool {
    if (array.len == 0) return false;
    return baseIndexOf(array, value, 0) > -1;
}

/// Like `arrayIncludes` except that it accepts a custom `comparator`.
pub fn arrayIncludesWith(
    array: []const JsVal,
    value: JsVal,
    comparator: *const fn (arr_val: JsVal, oth_val: JsVal) bool,
): bool {
    for (v of array) {
        if (comparator(value, v)) return true;
    }
    return false;
}

/// Checks if a `SetCache` value for `key` exists.
pub fn cacheHas(cache: *const SetCache, key: JsVal): bool {
    return cache.has(key);
}

/// The base implementation of `_.uniqBy` / `_.uniqWith` / `_.uniq` used by `union`.
/// Automatically switches from linear scan to O(1) `SetCache` when `array.len >= LARGE_ARRAY_SIZE` (200)
/// and no custom `comparator` is supplied.
pub fn baseUniq(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    iteratee: IterateeFn?,
    comparator: ComparatorFn?,
): ![]JsVal {
    if (array.len == 0) {
        return alloc.alloc(JsVal, 0) catch return UnionError.OutOfMemory;
    }

    let result: std.ArrayListUnmanaged(JsVal) = .empty;
    errdefer result.deinit(alloc);

    let seen_list: std.ArrayListUnmanaged(JsVal) = .empty;
    defer seen_list.deinit(alloc);

    const is_large = comparator == null && array.len >= LARGE_ARRAY_SIZE;
    let seen_cache = SetCache.init(alloc);
    defer seen_cache.deinit();

    let seen_nan = false;

    for (raw_value of array) {
        let computed = raw_value;
        if (iter := iteratee) {
            computed = iter(raw_value);
        }
        const value = if (comparator != null || raw_value.isNaN()) raw_value else raw_value.normalizeZero();

        if (is_large) {
            if (!seen_cache.has(computed)) {
                try seen_cache.add(computed);
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
            continue;
        }

        if (comp := comparator) {
            if (!arrayIncludesWith(seen_list.items, computed, comp)) {
                if (iteratee != null) {
                    seen_list.append(alloc, computed) catch return UnionError.OutOfMemory;
                } else {
                    seen_list.append(alloc, value) catch return UnionError.OutOfMemory;
                }
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
            continue;
        }

        if (computed.isNaN()) {
            if (!seen_nan) {
                seen_nan = true;
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
            continue;
        }

        if (iteratee != null) {
            if (!arrayIncludes(seen_list.items, computed)) {
                seen_list.append(alloc, computed) catch return UnionError.OutOfMemory;
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
        } else {
            if (!arrayIncludes(result.items, computed)) {
                result.append(alloc, value) catch return UnionError.OutOfMemory;
            }
        }
    }

    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

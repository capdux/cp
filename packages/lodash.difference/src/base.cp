// lodash.difference internal array, flatten, and baseDifference algorithms
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    DiffError,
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

/// A specialized version of `_.map` for arrays without support for iteratee shorthands.
pub fn arrayMap(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    iteratee: *const fn (value: JsVal) JsVal,
): ![]JsVal {
    let out = unsafe { alloc.alloc(JsVal, array.len) } catch return DiffError.OutOfMemory;
    for (i of 0..array.len) {
        out[i] = iteratee(array[i]);
    }
    return out;
}

/// Appends the elements of `values` to `result` (matching lodash `arrayPush`).
pub fn arrayPush(
    alloc: std.mem.Allocator,
    result: *std.ArrayListUnmanaged(JsVal),
    values: []const JsVal,
): !void {
    result.appendSlice(alloc, values) catch return DiffError.OutOfMemory;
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
                result.append(alloc, value) catch return DiffError.OutOfMemory;
            }
        } else if (!is_strict) {
            result.append(alloc, value) catch return DiffError.OutOfMemory;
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
    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

/// Flattens an array of `JsVal` values strictly keeping only array-like objects (used by `difference`).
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

/// The base implementation of methods like `_.difference` without support
/// for excluding multiple arrays or iteratee shorthands.
/// Automatically switches from linear scan to O(1) `SetCache` when `values.len >= LARGE_ARRAY_SIZE` (200)
/// and no custom `comparator` is supplied.
pub fn baseDifference(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    values: []const JsVal,
    iteratee: IterateeFn?,
    comparator: ComparatorFn?,
): ![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return DiffError.OutOfMemory;
    }

    let mapped_values: ([]JsVal)? = null;
    defer if (mv := mapped_values) { unsafe { alloc.free(mv); } }
    let effective_values: []const JsVal = values;
    if (iter := iteratee) {
        const mv = try arrayMap(alloc, values, iter);
        mapped_values = mv;
        effective_values = mv;
    }

    const use_cache = comparator == null && effective_values.len >= LARGE_ARRAY_SIZE;
    let value_cache = SetCache.init(alloc);
    defer value_cache.deinit();
    if (use_cache) {
        for (v of effective_values) {
            try value_cache.add(v);
        }
    }

    let result: std.ArrayListUnmanaged(JsVal) = .empty;
    errdefer result.deinit(alloc);

    for (raw_value of array) {
        let computed = raw_value;
        if (iter := iteratee) {
            computed = iter(raw_value);
        }
        const value = if (comparator != null || raw_value.isNaN()) raw_value else raw_value.normalizeZero();

        if (use_cache) {
            if (!cacheHas(&value_cache, computed)) {
                result.append(alloc, value) catch return DiffError.OutOfMemory;
            }
            continue;
        }

        if (comp := comparator) {
            if (!arrayIncludesWith(effective_values, computed, comp)) {
                result.append(alloc, value) catch return DiffError.OutOfMemory;
            }
            continue;
        }

        if (!arrayIncludes(effective_values, computed)) {
            result.append(alloc, value) catch return DiffError.OutOfMemory;
        }
    }

    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

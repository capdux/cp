// Source: npm/lodash.uniq@4.5.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 896 -> CP LOC: 818 (91.3%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    LARGE_ARRAY_SIZE,
    HASH_UNDEFINED_TAG,
    CacheError,
    JsVal,
    AssocEntry,
    eq,
    baseIsNaN,
    isObject,
    isFunction,
    isKeyable,
    isStringKey,
    hashPrimitiveKey,
    assocIndexOf,
    Hash,
    ListCache,
    MapCache,
    SetCache,
} from "./cache.cp";

export {
    LARGE_ARRAY_SIZE,
    HASH_UNDEFINED_TAG,
    CacheError,
    JsVal,
    AssocEntry,
    eq,
    baseIsNaN,
    isObject,
    isFunction,
    isKeyable,
    isStringKey,
    hashPrimitiveKey,
    assocIndexOf,
    Hash,
    ListCache,
    MapCache,
    SetCache,
};

pub const PredicateFn = *const fn (value: JsVal) bool;
pub const IterateeFn = *const fn (value: JsVal) JsVal;
pub const ComparatorFn = *const fn (arr_val: JsVal, oth_val: JsVal) bool;

/// The base implementation of `findIndex` and `findLastIndex`.
pub fn baseFindIndex(array: []const JsVal, predicate: *const fn (value: JsVal) bool, from_index: usize, from_right: bool): isize {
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
pub fn arrayIncludesWith(array: []const JsVal, value: JsVal, comparator: *const fn (arr_val: JsVal, oth_val: JsVal) bool): bool {
    for (v of array) {
        if (comparator(value, v)) return true;
    }
    return false;
}

/// Checks if a `SetCache` value for `key` exists.
pub fn cacheHas(cache: *const SetCache, key: JsVal): bool {
    return cache.has(key);
}

/// The base implementation of `uniqBy` / `uniqWith` / `uniq` without support for iteratee shorthands.
/// Automatically switches from linear scan to O(1) `SetCache` when `array.len >= LARGE_ARRAY_SIZE` (200)
/// and no custom `comparator` is supplied.
pub fn baseUniq(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    iteratee: IterateeFn?,
    comparator: ComparatorFn?,
): CacheError![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return CacheError.OutOfMemory;
    }

    let result: std.ArrayListUnmanaged(JsVal) = .empty;
    errdefer result.deinit(alloc);

    let seen_list = ManagedVec<JsVal>.init(alloc);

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
                result.append(alloc, value) catch return CacheError.OutOfMemory;
            }
            continue;
        }

        if (comp := comparator) {
            if (!arrayIncludesWith(seen_list.items, computed, comp)) {
                if (iteratee != null) {
                    seen_list.push(computed) catch return CacheError.OutOfMemory;
                } else {
                    seen_list.push(value) catch return CacheError.OutOfMemory;
                }
                result.append(alloc, value) catch return CacheError.OutOfMemory;
            }
            continue;
        }

        if (computed.isNaN()) {
            if (!seen_nan) {
                seen_nan = true;
                result.append(alloc, value) catch return CacheError.OutOfMemory;
            }
            continue;
        }

        if (iteratee != null) {
            if (!arrayIncludes(seen_list.items, computed)) {
                seen_list.push(computed) catch return CacheError.OutOfMemory;
                result.append(alloc, value) catch return CacheError.OutOfMemory;
            }
        } else {
            if (!arrayIncludes(result.items, computed)) {
                result.append(alloc, value) catch return CacheError.OutOfMemory;
            }
        }
    }

    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Creates a duplicate-free version of an array, using SameValueZero for equality
/// comparisons, in which only the first occurrence of each element is kept.
pub fn uniq(alloc: std.mem.Allocator, array: []const JsVal): CacheError![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return CacheError.OutOfMemory;
    }
    return baseUniq(alloc, array, null, null);
}

/// Like `uniq` except that it accepts `iteratee` invoked for each element to generate
/// the criterion by which uniqueness is computed.
pub fn uniqBy(alloc: std.mem.Allocator, array: []const JsVal, iteratee: IterateeFn): CacheError![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return CacheError.OutOfMemory;
    }
    return baseUniq(alloc, array, iteratee, null);
}

/// Like `uniq` except that it accepts `comparator` invoked to compare elements of `array`.
pub fn uniqWith(alloc: std.mem.Allocator, array: []const JsVal, comparator: ComparatorFn): CacheError![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return CacheError.OutOfMemory;
    }
    return baseUniq(alloc, array, null, comparator);
}

/// Typed fast-path: deduplicates an `i64` slice preserving first-occurrence order.
pub fn uniqI64(alloc: std.mem.Allocator, array: []const i64): CacheError![]i64 {
    let result: std.ArrayListUnmanaged(i64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;

    if (array.len >= LARGE_ARRAY_SIZE) {
        let seen: std.AutoHashMapUnmanaged(i64, void) = .{};
        defer seen.deinit(alloc);
        for (v of array) {
            const gop = seen.getOrPut(alloc, v) catch return CacheError.OutOfMemory;
            if (!gop.found_existing) {
                result.append(alloc, v) catch return CacheError.OutOfMemory;
            }
        }
    } else {
        for (v of array) {
            let found = false;
            for (existing of result.items) {
                if (existing == v) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, v) catch return CacheError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Typed fast-path: deduplicates a `u64` slice preserving first-occurrence order.
pub fn uniqU64(alloc: std.mem.Allocator, array: []const u64): CacheError![]u64 {
    let result: std.ArrayListUnmanaged(u64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;

    if (array.len >= LARGE_ARRAY_SIZE) {
        let seen: std.AutoHashMapUnmanaged(u64, void) = .{};
        defer seen.deinit(alloc);
        for (v of array) {
            const gop = seen.getOrPut(alloc, v) catch return CacheError.OutOfMemory;
            if (!gop.found_existing) {
                result.append(alloc, v) catch return CacheError.OutOfMemory;
            }
        }
    } else {
        for (v of array) {
            let found = false;
            for (existing of result.items) {
                if (existing == v) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, v) catch return CacheError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Typed fast-path: deduplicates an `f64` slice using SameValueZero semantics (NaN == NaN, -0 == +0).
pub fn uniqF64(alloc: std.mem.Allocator, array: []const f64): CacheError![]f64 {
    let result: std.ArrayListUnmanaged(f64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;

    let seen_bits: std.AutoHashMapUnmanaged(u64, void) = .{};
    defer seen_bits.deinit(alloc);
    let seen_nan = false;

    for (raw of array) {
        if (std.math.isNan(raw)) {
            if (!seen_nan) {
                seen_nan = true;
                result.append(alloc, raw) catch return CacheError.OutOfMemory;
            }
            continue;
        }
        const norm: f64 = if (raw == 0.0) 0.0 else raw;
        const bits: u64 = @bitCast(norm);
        const gop = seen_bits.getOrPut(alloc, bits) catch return CacheError.OutOfMemory;
        if (!gop.found_existing) {
            result.append(alloc, norm) catch return CacheError.OutOfMemory;
        }
    }
    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Typed fast-path: deduplicates a string slice preserving first-occurrence order.
pub fn uniqStr(alloc: std.mem.Allocator, array: []const []const u8): CacheError![][]const u8 {
    let result: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;

    if (array.len >= LARGE_ARRAY_SIZE) {
        let seen: std.StringHashMapUnmanaged(void) = .{};
        defer seen.deinit(alloc);
        for (s of array) {
            const gop = seen.getOrPut(alloc, s) catch return CacheError.OutOfMemory;
            if (!gop.found_existing) {
                result.append(alloc, s) catch return CacheError.OutOfMemory;
            }
        }
    } else {
        for (s of array) {
            let found = false;
            for (existing of result.items) {
                if (std.mem.eql(u8, existing, s)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, s) catch return CacheError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// O(n) deduplication for already-sorted `JsVal` arrays (like lodash `sortedUniq`).
pub fn sortedUniq(alloc: std.mem.Allocator, array: []const JsVal): CacheError![]JsVal {
    let result: std.ArrayListUnmanaged(JsVal) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;

    let has_prev = false;
    let prev = JsVal.undef();
    for (raw of array) {
        const val = if (raw.isNaN()) raw else raw.normalizeZero();
        if (!has_prev || !eq(val, prev)) {
            has_prev = true;
            prev = val;
            result.append(alloc, val) catch return CacheError.OutOfMemory;
        }
    }
    return result.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// No-op utility matching lodash `noop`.
pub fn noop() {}

// Source: npm/lodash.difference@4.5.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 1170 -> CP LOC: 1088 (93.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import {
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED_TAG,
    DiffError,
    JsVal,
    AssocEntry,
    eq,
    baseIsNaN,
    isObject,
    isObjectLike,
    isFunction,
    isArray,
    isArguments,
    isLength,
    isArrayLike,
    isArrayLikeObject,
    isFlattenable,
    isKeyable,
    isStringKey,
    hashPrimitiveKey,
    assocIndexOf,
    Hash,
    ListCache,
    MapCache,
    SetCache,
} from "./cache.cp";
import {
    PredicateFn,
    IterateeFn,
    ComparatorFn,
    arrayMap,
    arrayPush,
    baseFlattenInto,
    baseFlatten,
    flattenArrayLikeObjects,
    baseFindIndex,
    strictIndexOf,
    baseIndexOf,
    arrayIncludes,
    arrayIncludesWith,
    cacheHas,
    baseDifference,
} from "./base.cp";

export {
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED_TAG,
    DiffError,
    JsVal,
    AssocEntry,
    eq,
    baseIsNaN,
    isObject,
    isObjectLike,
    isFunction,
    isArray,
    isArguments,
    isLength,
    isArrayLike,
    isArrayLikeObject,
    isFlattenable,
    isKeyable,
    isStringKey,
    hashPrimitiveKey,
    assocIndexOf,
    Hash,
    ListCache,
    MapCache,
    SetCache,
    PredicateFn,
    IterateeFn,
    ComparatorFn,
    arrayMap,
    arrayPush,
    baseFlattenInto,
    baseFlatten,
    flattenArrayLikeObjects,
    baseFindIndex,
    strictIndexOf,
    baseIndexOf,
    arrayIncludes,
    arrayIncludesWith,
    cacheHas,
    baseDifference,
};

/// Creates an array of `array` values not included in the other given `JsVal` arrays
/// using SameValueZero for equality comparisons (matching `_.difference(array, ...values)`).
/// Returns an empty array if `array` is not an array-like object.
pub fn differenceValues(
    alloc: std.mem.Allocator,
    array: JsVal,
    exclude_arrays: []const JsVal,
): ![]JsVal {
    if (!isArrayLikeObject(array)) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return DiffError.OutOfMemory;
    }
    const items = array.asSlice() ?? return unsafe { alloc.alloc(JsVal, 0) } catch return DiffError.OutOfMemory;
    const flat_exclude = try flattenArrayLikeObjects(alloc, exclude_arrays);
    defer { unsafe { alloc.free(flat_exclude); } }
    return baseDifference(alloc, items, flat_exclude, null, null);
}

/// Creates an array of `array` values not included in `values` using SameValueZero.
pub fn difference(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    values: []const JsVal,
): ![]JsVal {
    return baseDifference(alloc, array, values, null, null);
}

/// Creates an array of `array` values not included in any of the given `exclude_arrays`.
pub fn differenceMany(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    exclude_arrays: []const []const JsVal,
): ![]JsVal {
    if (array.len == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return DiffError.OutOfMemory;
    }
    let flat: std.ArrayListUnmanaged(JsVal) = .empty;
    defer flat.deinit(alloc);
    for (ex of exclude_arrays) {
        flat.appendSlice(alloc, ex) catch return DiffError.OutOfMemory;
    }
    return baseDifference(alloc, array, flat.items, null, null);
}

/// Like `difference` except that it accepts `iteratee` invoked for each element of `array`
/// and `values` to generate the criterion by which they are compared (matching `_.differenceBy`).
pub fn differenceBy(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    values: []const JsVal,
    iteratee: IterateeFn,
): ![]JsVal {
    return baseDifference(alloc, array, values, iteratee, null);
}

/// Like `difference` except that it accepts `comparator` invoked to compare elements
/// of `array` to `values` (matching `_.differenceWith`).
pub fn differenceWith(
    alloc: std.mem.Allocator,
    array: []const JsVal,
    values: []const JsVal,
    comparator: ComparatorFn,
): ![]JsVal {
    return baseDifference(alloc, array, values, null, comparator);
}

/// Typed fast-path: returns elements of `array` not present in `values` for `i64` slices.
pub fn differenceI64(
    alloc: std.mem.Allocator,
    array: []const i64,
    values: []const i64,
): ![]i64 {
    let result: std.ArrayListUnmanaged(i64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;

    if (values.len >= LARGE_ARRAY_SIZE) {
        let exclude: std.AutoHashMapUnmanaged(i64, void) = .empty;
        defer exclude.deinit(alloc);
        for (v of values) {
            * = exclude.getOrPut(alloc, v) catch return DiffError.OutOfMemory;
        }
        for (item of array) {
            if (!exclude.contains(item)) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    } else {
        for (item of array) {
            let found = false;
            for (v of values) {
                if (item == v) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

/// Typed fast-path: returns elements of `array` not present in `values` for `u64` slices.
pub fn differenceU64(
    alloc: std.mem.Allocator,
    array: []const u64,
    values: []const u64,
): ![]u64 {
    let result: std.ArrayListUnmanaged(u64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;

    if (values.len >= LARGE_ARRAY_SIZE) {
        let exclude: std.AutoHashMapUnmanaged(u64, void) = .empty;
        defer exclude.deinit(alloc);
        for (v of values) {
            * = exclude.getOrPut(alloc, v) catch return DiffError.OutOfMemory;
        }
        for (item of array) {
            if (!exclude.contains(item)) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    } else {
        for (item of array) {
            let found = false;
            for (v of values) {
                if (item == v) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

/// Typed fast-path: returns elements of `array` not present in `values` for `f64` slices
/// using SameValueZero semantics (NaN == NaN, -0 == +0).
pub fn differenceF64(
    alloc: std.mem.Allocator,
    array: []const f64,
    values: []const f64,
): ![]f64 {
    let result: std.ArrayListUnmanaged(f64) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;

    let exclude_bits: std.AutoHashMapUnmanaged(u64, void) = .empty;
    defer exclude_bits.deinit(alloc);
    let exclude_nan = false;

    for (raw of values) {
        if (std.math.isNan(raw)) {
            exclude_nan = true;
            continue;
        }
        const norm: f64 = if (raw == 0.0) 0.0 else raw;
        const bits: u64 = @bitCast(norm);
        * = exclude_bits.getOrPut(alloc, bits) catch return DiffError.OutOfMemory;
    }

    for (raw of array) {
        if (std.math.isNan(raw)) {
            if (!exclude_nan) {
                result.append(alloc, raw) catch return DiffError.OutOfMemory;
            }
            continue;
        }
        const norm: f64 = if (raw == 0.0) 0.0 else raw;
        const bits: u64 = @bitCast(norm);
        if (!exclude_bits.contains(bits)) {
            result.append(alloc, norm) catch return DiffError.OutOfMemory;
        }
    }
    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

/// Typed fast-path: returns elements of `array` not present in `values` for string slices.
pub fn differenceStr(
    alloc: std.mem.Allocator,
    array: []const []const u8,
    values: []const []const u8,
): ![][]const u8 {
    let result: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer result.deinit(alloc);
    if (array.len == 0) return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;

    if (values.len >= LARGE_ARRAY_SIZE) {
        let exclude: std.StringHashMapUnmanaged(void) = .empty;
        defer exclude.deinit(alloc);
        for (s of values) {
            * = exclude.getOrPut(alloc, s) catch return DiffError.OutOfMemory;
        }
        for (item of array) {
            if (!exclude.contains(item)) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    } else {
        for (item of array) {
            let found = false;
            for (s of values) {
                if (strEq(item, s)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                result.append(alloc, item) catch return DiffError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return DiffError.OutOfMemory;
}

/// Typed fast-path: returns bytes of `array` not present in `values` using a 256-bit presence bitmap.
pub fn differenceBytes(
    alloc: std.mem.Allocator,
    array: []const u8,
    values: []const u8,
): ![]u8 {
    let exclude: [256]bool = [false; 256];
    for (b of values) {
        exclude[b] = true;
    }
    let result = OwnedBytes.init(alloc);
    for (b of array) {
        if (!exclude[b]) {
            result.appendByte(b) catch return DiffError.OutOfMemory;
        }
    }
    return result.toOwnedSlice() catch return DiffError.OutOfMemory;
}

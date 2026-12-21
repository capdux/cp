// Source: npm/lodash.union@4.6.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 1181 -> CP LOC: 1122 (95.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import {
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED_TAG,
    UnionError,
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
    setToArray,
    noop,
} from "./cache.cp";
import {
    PredicateFn,
    IterateeFn,
    ComparatorFn,
    arrayPush,
    baseFlattenInto,
    baseFlatten,
    flatten,
    flattenDepth,
    flattenArrayLikeObjects,
    baseFindIndex,
    strictIndexOf,
    baseIndexOf,
    arrayIncludes,
    arrayIncludesWith,
    cacheHas,
    baseUniq,
} from "./flatten.cp";

export {
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED_TAG,
    UnionError,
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
    setToArray,
    noop,
    PredicateFn,
    IterateeFn,
    ComparatorFn,
    arrayPush,
    baseFlattenInto,
    baseFlatten,
    flatten,
    flattenDepth,
    flattenArrayLikeObjects,
    baseFindIndex,
    strictIndexOf,
    baseIndexOf,
    arrayIncludes,
    arrayIncludesWith,
    cacheHas,
    baseUniq,
};

/// Creates an array of unique values, in order, from all given `JsVal` arrays using
/// SameValueZero for equality comparisons.
/// Non-array-like entries in `arrays` are ignored (matching `_.union` strict flatten semantics).
pub fn unionValues(alloc: std.mem.Allocator, arrays: []const JsVal): ![]JsVal {
    const flat = try flattenArrayLikeObjects(alloc, arrays);
    defer { unsafe { alloc.free(flat); } }
    return baseUniq(alloc, flat, null, null);
}

/// Creates an array of unique values, in order, from all given `[]const JsVal` slices
/// using SameValueZero for equality comparisons.
pub fn unionArrays(alloc: std.mem.Allocator, arrays: []const []const JsVal): ![]JsVal {
    let total: usize = 0;
    for (arr of arrays) {
        total += arr.len;
    }
    if (total == 0) {
        return unsafe { alloc.alloc(JsVal, 0) } catch return UnionError.OutOfMemory;
    }
    let flat: std.ArrayListUnmanaged(JsVal) = .empty;
    defer flat.deinit(alloc);
    flat.ensureTotalCapacity(alloc, total) catch return UnionError.OutOfMemory;
    for (arr of arrays) {
        flat.appendSliceAssumeCapacity(arr);
    }
    return baseUniq(alloc, flat.items, null, null);
}

/// Convenience alias for `unionArrays` matching `_.union(a, b, ...)`.
pub fn unionSlices(alloc: std.mem.Allocator, arrays: []const []const JsVal): ![]JsVal {
    return unionArrays(alloc, arrays);
}

/// Convenience helper for computing the ordered union of two `JsVal` slices.
pub fn union2(alloc: std.mem.Allocator, a: []const JsVal, b: []const JsVal): ![]JsVal {
    const pair: [2][]const JsVal = [a, b];
    return unionArrays(alloc, pair[0..2]);
}

/// Convenience helper for computing the ordered union of three `JsVal` slices.
pub fn union3(
    alloc: std.mem.Allocator,
    a: []const JsVal,
    b: []const JsVal,
    c: []const JsVal,
): ![]JsVal {
    const triple: [3][]const JsVal = [a, b, c];
    return unionArrays(alloc, triple[0..3]);
}

/// Like `unionArrays` except that it accepts `iteratee` invoked for each element of each array
/// to generate the criterion by which uniqueness is computed (matching `_.unionBy`).
pub fn unionBy(
    alloc: std.mem.Allocator,
    arrays: []const []const JsVal,
    iteratee: IterateeFn,
): ![]JsVal {
    let flat: std.ArrayListUnmanaged(JsVal) = .empty;
    defer flat.deinit(alloc);
    for (arr of arrays) {
        flat.appendSlice(alloc, arr) catch return UnionError.OutOfMemory;
    }
    return baseUniq(alloc, flat.items, iteratee, null);
}

/// Like `unionArrays` except that it accepts `comparator` invoked to compare elements of arrays
/// (matching `_.unionWith`).
pub fn unionWith(
    alloc: std.mem.Allocator,
    arrays: []const []const JsVal,
    comparator: ComparatorFn,
): ![]JsVal {
    let flat: std.ArrayListUnmanaged(JsVal) = .empty;
    defer flat.deinit(alloc);
    for (arr of arrays) {
        flat.appendSlice(alloc, arr) catch return UnionError.OutOfMemory;
    }
    return baseUniq(alloc, flat.items, null, comparator);
}

/// Typed fast-path: ordered union of multiple `i64` slices.
pub fn unionI64(alloc: std.mem.Allocator, arrays: []const []const i64): ![]i64 {
    let total: usize = 0;
    for (arr of arrays) { total += arr.len; }
    let result: std.ArrayListUnmanaged(i64) = .empty;
    errdefer result.deinit(alloc);
    if (total == 0) return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;

    if (total >= LARGE_ARRAY_SIZE) {
        let seen: std.AutoHashMapUnmanaged(i64, void) = .empty;
        defer seen.deinit(alloc);
        for (arr of arrays) {
            for (v of arr) {
                const gop = seen.getOrPut(alloc, v) catch return UnionError.OutOfMemory;
                if (!gop.found_existing) {
                    result.append(alloc, v) catch return UnionError.OutOfMemory;
                }
            }
        }
    } else {
        for (arr of arrays) {
            for (v of arr) {
                let found = false;
                for (existing of result.items) {
                    if (existing == v) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    result.append(alloc, v) catch return UnionError.OutOfMemory;
                }
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

/// Typed fast-path: ordered union of multiple `u64` slices.
pub fn unionU64(alloc: std.mem.Allocator, arrays: []const []const u64): ![]u64 {
    let total: usize = 0;
    for (arr of arrays) { total += arr.len; }
    let result: std.ArrayListUnmanaged(u64) = .empty;
    errdefer result.deinit(alloc);
    if (total == 0) return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;

    if (total >= LARGE_ARRAY_SIZE) {
        let seen: std.AutoHashMapUnmanaged(u64, void) = .empty;
        defer seen.deinit(alloc);
        for (arr of arrays) {
            for (v of arr) {
                const gop = seen.getOrPut(alloc, v) catch return UnionError.OutOfMemory;
                if (!gop.found_existing) {
                    result.append(alloc, v) catch return UnionError.OutOfMemory;
                }
            }
        }
    } else {
        for (arr of arrays) {
            for (v of arr) {
                let found = false;
                for (existing of result.items) {
                    if (existing == v) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    result.append(alloc, v) catch return UnionError.OutOfMemory;
                }
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

/// Typed fast-path: ordered union of multiple `f64` slices using SameValueZero semantics (NaN == NaN, -0 == +0).
pub fn unionF64(alloc: std.mem.Allocator, arrays: []const []const f64): ![]f64 {
    let total: usize = 0;
    for (arr of arrays) { total += arr.len; }
    let result: std.ArrayListUnmanaged(f64) = .empty;
    errdefer result.deinit(alloc);
    if (total == 0) return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;

    let seen_bits: std.AutoHashMapUnmanaged(u64, void) = .empty;
    defer seen_bits.deinit(alloc);
    let seen_nan = false;

    for (arr of arrays) {
        for (raw of arr) {
            if (std.math.isNan(raw)) {
                if (!seen_nan) {
                    seen_nan = true;
                    result.append(alloc, raw) catch return UnionError.OutOfMemory;
                }
                continue;
            }
            const norm: f64 = if (raw == 0.0) 0.0 else raw;
            const bits: u64 = @bitCast(norm);
            const gop = seen_bits.getOrPut(alloc, bits) catch return UnionError.OutOfMemory;
            if (!gop.found_existing) {
                result.append(alloc, norm) catch return UnionError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

/// Typed fast-path: ordered union of multiple string slices.
pub fn unionStr(alloc: std.mem.Allocator, arrays: []const []const []const u8): ![][]const u8 {
    let total: usize = 0;
    for (arr of arrays) { total += arr.len; }
    let result: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer result.deinit(alloc);
    if (total == 0) return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;

    if (total >= LARGE_ARRAY_SIZE) {
        let seen: std.StringHashMapUnmanaged(void) = .empty;
        defer seen.deinit(alloc);
        for (arr of arrays) {
            for (s of arr) {
                const gop = seen.getOrPut(alloc, s) catch return UnionError.OutOfMemory;
                if (!gop.found_existing) {
                    result.append(alloc, s) catch return UnionError.OutOfMemory;
                }
            }
        }
    } else {
        for (arr of arrays) {
            for (s of arr) {
                let found = false;
                for (existing of result.items) {
                    if (strEq(existing, s)) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    result.append(alloc, s) catch return UnionError.OutOfMemory;
                }
            }
        }
    }
    return result.toOwnedSlice(alloc) catch return UnionError.OutOfMemory;
}

/// Typed fast-path: ordered union of multiple byte (`u8`) slices using a 256-bit presence bitmap.
pub fn unionBytes(alloc: std.mem.Allocator, arrays: []const []const u8): ![]u8 {
    let seen: [256]bool = [false; 256];
    let result = OwnedBytes.init(alloc);
    for (arr of arrays) {
        for (b of arr) {
            if (!seen[b]) {
                seen[b] = true;
                result.appendByte(b) catch return UnionError.OutOfMemory;
            }
        }
    }
    return result.toOwnedSlice() catch return UnionError.OutOfMemory;
}

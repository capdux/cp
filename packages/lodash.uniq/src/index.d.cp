// Type definitions for CP

import { LARGE_ARRAY_SIZE, HASH_UNDEFINED_TAG, CacheError, JsVal, AssocEntry, eq, baseIsNaN, isObject, isFunction, isKeyable, isStringKey, hashPrimitiveKey, assocIndexOf, Hash, ListCache, MapCache, SetCache } from "./cache.cp";
export fn baseFindIndex(array: &[]JsVal, predicate: &(JsVal) => bool, from_index: usize, from_right: bool): isize;
export fn strictIndexOf(array: &[]JsVal, value: JsVal, from_index: usize): isize;
export fn baseIndexOf(array: &[]JsVal, value: JsVal, from_index: usize): isize;
export fn arrayIncludes(array: &[]JsVal, value: JsVal): bool;
export fn arrayIncludesWith(array: &[]JsVal, value: JsVal, comparator: &(JsVal, JsVal) => bool): bool;
export fn cacheHas(cache: &SetCache, key: JsVal): bool;
export fn baseUniq(alloc: std.mem.Allocator, array: &[]JsVal, iteratee: IterateeFn?, comparator: ComparatorFn?): []JsVal ! CacheError;
export fn uniq(alloc: std.mem.Allocator, array: &[]JsVal): []JsVal ! CacheError;
export fn uniqBy(alloc: std.mem.Allocator, array: &[]JsVal, iteratee: IterateeFn): []JsVal ! CacheError;
export fn uniqWith(alloc: std.mem.Allocator, array: &[]JsVal, comparator: ComparatorFn): []JsVal ! CacheError;
export fn uniqI64(alloc: std.mem.Allocator, array: &[]i64): []i64 ! CacheError;
export fn uniqU64(alloc: std.mem.Allocator, array: &[]u64): []u64 ! CacheError;
export fn uniqF64(alloc: std.mem.Allocator, array: &[]f64): []f64 ! CacheError;
export fn uniqStr(alloc: std.mem.Allocator, array: &[]&[]u8): []&[]u8 ! CacheError;
export fn sortedUniq(alloc: std.mem.Allocator, array: &[]JsVal): []JsVal ! CacheError;
export fn noop();

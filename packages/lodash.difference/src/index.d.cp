// Type definitions for CP

import { strEq } from "cap:ascii";
import { LARGE_ARRAY_SIZE, MAX_SAFE_INTEGER, HASH_UNDEFINED_TAG, DiffError, JsVal, AssocEntry, eq, baseIsNaN, isObject, isObjectLike, isFunction, isArray, isArguments, isLength, isArrayLike, isArrayLikeObject, isFlattenable, isKeyable, isStringKey, hashPrimitiveKey, assocIndexOf, Hash, ListCache, MapCache, SetCache } from "./cache.cp";
import { PredicateFn, IterateeFn, ComparatorFn, arrayMap, arrayPush, baseFlattenInto, baseFlatten, flattenArrayLikeObjects, baseFindIndex, strictIndexOf, baseIndexOf, arrayIncludes, arrayIncludesWith, cacheHas, baseDifference } from "./base.cp";
export fn differenceValues(alloc: std.mem.Allocator, array: JsVal, exclude_arrays: &[]JsVal): ![]JsVal;
export fn difference(alloc: std.mem.Allocator, array: &[]JsVal, values: &[]JsVal): ![]JsVal;
export fn differenceMany(alloc: std.mem.Allocator, array: &[]JsVal, exclude_arrays: &[]&[]JsVal): ![]JsVal;
export fn differenceBy(alloc: std.mem.Allocator, array: &[]JsVal, values: &[]JsVal, iteratee: IterateeFn): ![]JsVal;
export fn differenceWith(alloc: std.mem.Allocator, array: &[]JsVal, values: &[]JsVal, comparator: ComparatorFn): ![]JsVal;
export fn differenceI64(alloc: std.mem.Allocator, array: &[]i64, values: &[]i64): ![]i64;
export fn differenceU64(alloc: std.mem.Allocator, array: &[]u64, values: &[]u64): ![]u64;
export fn differenceF64(alloc: std.mem.Allocator, array: &[]f64, values: &[]f64): ![]f64;
export fn differenceStr(alloc: std.mem.Allocator, array: &[]&[]u8, values: &[]&[]u8): ![]&[]u8;
export fn differenceBytes(alloc: std.mem.Allocator, array: &[]u8, values: &[]u8): ![]u8;

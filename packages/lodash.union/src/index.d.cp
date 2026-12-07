// Type definitions for CP

import { strEq } from "cap:ascii";
import { LARGE_ARRAY_SIZE, MAX_SAFE_INTEGER, HASH_UNDEFINED_TAG, UnionError, JsVal, AssocEntry, eq, baseIsNaN, isObject, isObjectLike, isFunction, isArray, isArguments, isLength, isArrayLike, isArrayLikeObject, isFlattenable, isKeyable, isStringKey, hashPrimitiveKey, assocIndexOf, Hash, ListCache, MapCache, SetCache, setToArray, noop } from "./cache.cp";
import { PredicateFn, IterateeFn, ComparatorFn, arrayPush, baseFlattenInto, baseFlatten, flatten, flattenDepth, flattenArrayLikeObjects, baseFindIndex, strictIndexOf, baseIndexOf, arrayIncludes, arrayIncludesWith, cacheHas, baseUniq } from "./flatten.cp";
export fn unionValues(alloc: std.mem.Allocator, arrays: &[]JsVal): ![]JsVal;
export fn unionArrays(alloc: std.mem.Allocator, arrays: &[]&[]JsVal): ![]JsVal;
export fn unionSlices(alloc: std.mem.Allocator, arrays: &[]&[]JsVal): ![]JsVal;
export fn union2(alloc: std.mem.Allocator, a: &[]JsVal, b: &[]JsVal): ![]JsVal;
export fn union3(alloc: std.mem.Allocator, a: &[]JsVal, b: &[]JsVal, c: &[]JsVal): ![]JsVal;
export fn unionBy(alloc: std.mem.Allocator, arrays: &[]&[]JsVal, iteratee: IterateeFn): ![]JsVal;
export fn unionWith(alloc: std.mem.Allocator, arrays: &[]&[]JsVal, comparator: ComparatorFn): ![]JsVal;
export fn unionI64(alloc: std.mem.Allocator, arrays: &[]&[]i64): ![]i64;
export fn unionU64(alloc: std.mem.Allocator, arrays: &[]&[]u64): ![]u64;
export fn unionF64(alloc: std.mem.Allocator, arrays: &[]&[]f64): ![]f64;
export fn unionStr(alloc: std.mem.Allocator, arrays: &[]&[]&[]u8): ![]&[]u8;
export fn unionBytes(alloc: std.mem.Allocator, arrays: &[]&[]u8): ![]u8;

// Type definitions for CP

import { HASH_UNDEFINED, MemoizeError, ValTag, JsVal, AssocEntry, eq, isObject, isFunction, isHostObject, isKeyable, isMasked, toSource, baseIsNative, assocIndexOf, formatPrimitiveKey, Hash, ListCache, MapCache, CacheKind, CacheStore } from "./cache.cp";
export class MemoizeStats {
    hits: usize,
    misses: usize,
    fn total(): usize;
    fn hitRate(): f64;
}

export class MemoizedFn {
    func: MemoizeFunc,
    resolver: ResolverFunc?,
    cache: CacheStore,
    stats: MemoizeStats,
    fn init(alloc: std.mem.Allocator, func: MemoizeFunc, resolver: ResolverFunc?, cache_kind: CacheKind): MemoizedFn;
    fn deinit(_: auto);
    fn resolveKey(args: &[]JsVal): JsVal;
    fn call(_: auto, args: &[]JsVal): !JsVal;
    fn call0(_: auto): !JsVal;
    fn call1(_: auto, arg0: JsVal): !JsVal;
    fn call2(_: auto, arg0: JsVal, arg1: JsVal): !JsVal;
    fn call3(_: auto, arg0: JsVal, arg1: JsVal, arg2: JsVal): !JsVal;
    fn reset(_: auto);
}

export fn memoize(alloc: std.mem.Allocator, func: MemoizeFunc, resolver: ResolverFunc?): MemoizedFn;
export fn memoizeWithCache(alloc: std.mem.Allocator, func: MemoizeFunc, resolver: ResolverFunc?, cache_kind: CacheKind): MemoizedFn;
export fn Memoizer(comptime K: type, comptime V: type): type;

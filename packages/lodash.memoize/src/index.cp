// Source: npm/lodash.memoize@4.1.2 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 676 -> CP LOC: 706 (104.4%)
const std = @import("std");
import {
    HASH_UNDEFINED,
    MemoizeError,
    ValTag,
    JsVal,
    AssocEntry,
    eq,
    isObject,
    isFunction,
    isHostObject,
    isKeyable,
    isMasked,
    toSource,
    baseIsNative,
    assocIndexOf,
    formatPrimitiveKey,
    Hash,
    ListCache,
    MapCache,
    CacheKind,
    CacheStore,
} from "./cache.cp";

export {
    HASH_UNDEFINED,
    MemoizeError,
    ValTag,
    JsVal,
    AssocEntry,
    eq,
    isObject,
    isFunction,
    isHostObject,
    isKeyable,
    isMasked,
    toSource,
    baseIsNative,
    assocIndexOf,
    formatPrimitiveKey,
    Hash,
    ListCache,
    MapCache,
    CacheKind,
    CacheStore,
};

pub const DEFAULT_CACHE_KIND: CacheKind = .map_cache;

pub type MemoizeFunc = *const fn (args: []const JsVal) anyerror!JsVal;
pub type ResolverFunc = *const fn (args: []const JsVal) JsVal;

pub struct MemoizeStats {
    hits: usize = 0,
    misses: usize = 0,

    pub fn total(): usize {
        return _.hits + _.misses;
    }

    pub fn hitRate(): f64 {
        const t = _.total();
        if (t == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(t));
    }
}

/// A memoized function wrapper that caches results of `func` in `cache`,
/// keyed by `resolver(args)` if provided or `args[0]` otherwise.
/// Exposes `.cache` directly for inspection, priming, invalidation, or clearing.
pub struct MemoizedFn {
    func: MemoizeFunc,
    resolver: ResolverFunc? = null,
    cache: CacheStore,
    stats: MemoizeStats = MemoizeStats {},

    pub static fn init(
        alloc: std.mem.Allocator,
        func: MemoizeFunc,
        resolver: ResolverFunc?,
        cache_kind: CacheKind,
    ): MemoizedFn {
        return MemoizedFn {
            func: func,
            resolver: resolver,
            cache: CacheStore.init(alloc, cache_kind),
            stats: MemoizeStats {},
        };
    }

    pub fn deinit(*_) {
        _.cache.deinit();
    }

    /// Computes the cache key for `args` using `resolver` or the first argument.
    pub fn resolveKey(args: []const JsVal): JsVal {
        if (res := _.resolver) {
            return res(args);
        }
        if (args.len > 0) return args[0];
        return JsVal.undef();
    }

    /// Invokes the memoized function with variadic `args`.
    /// Returns the cached result on hit; otherwise calls `func(args)` and stores it.
    pub fn call(*_, args: []const JsVal): !JsVal {
        const key = _.resolveKey(args);
        if (_.cache.has(key)) {
            _.stats.hits += 1;
            return _.cache.get(key) ?? JsVal.undef();
        }
        const result = try _.func(args);
        try _.cache.set(key, result);
        _.stats.misses += 1;
        return result;
    }

    /// Zero-argument convenience invocation.
    pub fn call0(*_): !JsVal {
        const empty: [0]JsVal = [];
        return _.call(&empty);
    }

    /// Single-argument convenience invocation.
    pub fn call1(*_, arg0: JsVal): !JsVal {
        const args: [1]JsVal = [arg0];
        return _.call(&args);
    }

    /// Two-argument convenience invocation.
    pub fn call2(*_, arg0: JsVal, arg1: JsVal): !JsVal {
        const args: [2]JsVal = [ arg0, arg1 ];
        return _.call(&args);
    }

    /// Three-argument convenience invocation.
    pub fn call3(*_, arg0: JsVal, arg1: JsVal, arg2: JsVal): !JsVal {
        const args: [3]JsVal = [ arg0, arg1, arg2 ];
        return _.call(&args);
    }

    /// Clears all cached entries and resets hit/miss counters.
    pub fn reset(*_) {
        _.cache.clear();
        _.stats = MemoizeStats {};
    }
}

/// Creates a function that memoizes the result of `func`. If `resolver` is provided,
/// it determines the cache key for storing the result based on the arguments provided
/// to the memoized function. By default, the first argument is used as the cache key.
pub fn memoize(
    alloc: std.mem.Allocator,
    func: MemoizeFunc,
    resolver: ResolverFunc?,
): MemoizedFn {
    return MemoizedFn.init(alloc, func, resolver, DEFAULT_CACHE_KIND);
}

/// Like `memoize`, but allows selecting the underlying `CacheKind` (`map_cache`,
/// `list_cache`, or `hash_cache`), mirroring assigning `memoize.Cache = ...`.
pub fn memoizeWithCache(
    alloc: std.mem.Allocator,
    func: MemoizeFunc,
    resolver: ResolverFunc?,
    cache_kind: CacheKind,
): MemoizedFn {
    return MemoizedFn.init(alloc, func, resolver, cache_kind);
}

/// Zero-boxing generic memoizer for native CP functions `fn(K) V`.
pub fn Memoizer(comptime K: type, comptime V: type): type {
    return struct {
        map: std.AutoHashMapUnmanaged(K, V),
        alloc: std.mem.Allocator,
        func: *const fn (K) V,
        hits: usize = 0,
        misses: usize = 0,

        pub static fn init(alloc: std.mem.Allocator, func: *const fn (K) V): @This() {
            return @This() {
                map: .{},
                alloc: alloc,
                func: func,
                hits: 0,
                misses: 0,
            };
        }

        pub fn deinit(*_) {
            _.map.deinit(_.alloc);
        }

        pub fn call(*_, key: K): !V {
            if (cached := _.map.get(key)) {
                _.hits += 1;
                return cached;
            }
            const val = _.func(key);
            _.map.put(_.alloc, key, val) catch return MemoizeError.OutOfMemory;
            _.misses += 1;
            return val;
        }

        pub fn has(key: K): bool {
            return _.map.contains(key);
        }

        pub fn set(*_, key: K, val: V): !void {
            _.map.put(_.alloc, key, val) catch return MemoizeError.OutOfMemory;
        }

        pub fn delete(*_, key: K): bool {
            return _.map.remove(key);
        }

        pub fn clear(*_) {
            _.map.clearRetainingCapacity();
            _.hits = 0;
            _.misses = 0;
        }
    };
}

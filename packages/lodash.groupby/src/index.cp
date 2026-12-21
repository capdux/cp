// Source: npm/lodash.groupby@4.6.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 2369 -> CP LOC: 1992 (84.1%)
const std = @import("std");
import { ManagedVec } from "cap:col";

export {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    LARGE_ARRAY_SIZE,
    MAX_MEMOIZE_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED,
    JsTag,
    JsRegExp,
    JsErrorObj,
    JsTypedArray,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    getTagString,
    isTypedArrayTag,
    baseGetTag,
    isObject,
    isObjectLike,
    isFunction,
    isArguments,
    isSymbol,
    isTypedArray,
    isPrototype,
    isLength,
    isArrayLike,
    isArrayLikeObject,
    isIndex,
    eq,
    isStrictComparable,
    isKeyable,
    ptrKey,
    identity,
} from "./types.cp";
export {
    PtrAssoc,
    ValAssoc,
    ptrAssocIndexOf,
    assocIndexOf,
    hashPrimitive,
    Hash,
    ListCache,
    MapCache,
    SetCache,
    IndexSetCache,
    Stack,
    PathMemoCache,
} from "./cache.cp";
export {
    MatchItem,
    getMatchData,
    matchesStrictComparable,
    baseIsEqual,
    baseIsEqualDeep,
    equalArrays,
    equalByTag,
    equalObjects,
    baseIsMatch,
    matchesObject,
} from "./compare.cp";
export {
    baseToString,
    toKey,
    isKey,
    stringToPath,
    castPath,
    getSingleProp,
    baseGet,
    get,
    hasIn,
    matchesProperty,
    GroupKeyFn,
    MatchesPropSpec,
    Iteratee,
    evalIterateeKey,
} from "./iteratee.cp";

import {
    JsTag,
    JsRegExp,
    JsErrorObj,
    JsTypedArray,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
} from "./types.cp";
import { GroupKeyFn, Iteratee, evalIterateeKey } from "./iteratee.cp";

/// A single key -> list-of-values bucket produced by `groupBy`.
pub struct GroupEntry {
    pub key: []const u8,
    pub items: std.ArrayListUnmanaged(*const JsValue),
}

/// Ordered dictionary of grouped buckets (preserves insertion order + O(1) key lookup).
pub struct GroupResult {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(GroupEntry),
    pub index_map: std.StringHashMapUnmanaged(usize),

    pub static fn init(alloc: std.mem.Allocator): GroupResult {
        return GroupResult {
            alloc: alloc,
            entries: std.ArrayListUnmanaged(GroupEntry).empty,
            index_map: .{},
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].key); }
            _.entries.items[i].items.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
        _.index_map.deinit(_.alloc);
    }

    pub fn append(*_, key: []const u8, val: *const JsValue): !void {
        if (idx := _.index_map.get(key)) {
            try _.entries.items[idx].items.append(_.alloc, val);
            return;
        }
        const key_copy = try unsafe { _.alloc.dupe(u8, key) };
        const new_idx = _.entries.items.len;
        let bucket = ManagedVec<*const JsValue>.init(_.alloc);
        try bucket.push(val);
        try _.entries.append(_.alloc, GroupEntry { key: key_copy, items: bucket });
        try _.index_map.put(_.alloc, key_copy, new_idx);
    }

    pub fn get(key: []const u8): ([]const *const JsValue)? {
        if (idx := _.index_map.get(key)) {
            return _.entries.items[idx].items.items;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.index_map.contains(key);
    }

    pub fn groupCount(): usize {
        return _.entries.items.len;
    }

    pub fn totalItems(): usize {
        let total: usize = 0;
        for (e of _.entries.items) {
            total += e.items.items.len;
        }
        return total;
    }
}

/// Specialized aggregator for arrays (`arrayAggregator`).
pub fn arrayAggregator(
    alloc: std.mem.Allocator,
    items: []const *const JsValue,
    iter: Iteratee,
): !GroupResult {
    let result = GroupResult.init(alloc);
    errdefer result.deinit();
    for (item of items) {
        const key = try evalIterateeKey(alloc, iter, item);
        defer { unsafe { alloc.free(key); } }
        try result.append(key, item);
    }
    return result;
}

/// Generic aggregator over any `JsValue` collection (arrays, arguments, plain objects, maps, sets).
pub fn baseAggregator(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    iter: Iteratee,
): !GroupResult {
    let result = GroupResult.init(alloc);
    errdefer result.deinit();
    switch (collection.*) {
        .array_val => |arr| {
            for (item of arr) {
                const key = try evalIterateeKey(alloc, iter, item);
                defer { unsafe { alloc.free(key); } }
                try result.append(key, item);
            }
        },
        .args_val => |arr| {
            for (item of arr) {
                const key = try evalIterateeKey(alloc, iter, item);
                defer { unsafe { alloc.free(key); } }
                try result.append(key, item);
            }
        },
        .object_val => |obj| {
            for (p of obj.props) {
                if (!p.enumerable || p.is_symbol) continue;
                const key = try evalIterateeKey(alloc, iter, p.val);
                defer { unsafe { alloc.free(key); } }
                try result.append(key, p.val);
            }
        },
        .set_val => |items| {
            for (item of items) {
                const key = try evalIterateeKey(alloc, iter, item);
                defer { unsafe { alloc.free(key); } }
                try result.append(key, item);
            }
        },
        .map_val => |entries| {
            for (e of entries) {
                const key = try evalIterateeKey(alloc, iter, e.val);
                defer { unsafe { alloc.free(key); } }
                try result.append(key, e.val);
            }
        },
        else => {},
    }
    return result;
}

/// Primary `_.groupBy(collection, iteratee)` entry point (1:1 port of npm/lodash.groupby@4.6.0).
pub fn groupBy(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    iter: Iteratee,
): !GroupResult {
    switch (collection.*) {
        .array_val => |arr| return try arrayAggregator(alloc, arr, iter),
        else => return try baseAggregator(alloc, collection, iter),
    }
}

/// Convenience wrapper: group collection by a custom callback function.
pub fn groupByFn(alloc: std.mem.Allocator, collection: *const JsValue, f: GroupKeyFn): !GroupResult {
    return try groupBy(alloc, collection, Iteratee.fromFn(f));
}

/// Convenience wrapper: group collection by a property name or deep path (e.g. `"length"`, `"user.role"`).
pub fn groupByProp(alloc: std.mem.Allocator, collection: *const JsValue, path: []const u8): !GroupResult {
    return try groupBy(alloc, collection, Iteratee.fromProp(path));
}

/// Convenience wrapper: group collection by partial object match (`_.matches`).
pub fn groupByMatches(alloc: std.mem.Allocator, collection: *const JsValue, source: *const JsValue): !GroupResult {
    return try groupBy(alloc, collection, Iteratee.fromMatches(source));
}

/// Convenience wrapper: group collection by `[path, value]` match (`_.matchesProperty`).
pub fn groupByMatchesProperty(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    path: []const u8,
    src_val: *const JsValue,
): !GroupResult {
    return try groupBy(alloc, collection, Iteratee.fromMatchesProp(path, src_val));
}

/// Arena helper for building `JsValue` collections in callers and tests.
pub struct GroupArena {
    pub arena: std.heap.ArenaAllocator,

    pub static fn init(child_allocator: std.mem.Allocator): GroupArena {
        return GroupArena { arena: std.heap.ArenaAllocator.init(child_allocator) };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocValue(*_, val: JsValue): !*JsValue {
        let ptr = try _.arena.allocator().create(JsValue);
        ptr.* = val;
        return ptr;
    }

    pub fn undef(*_): !*JsValue { return try _.allocValue(JsValue.undef()); }
    pub fn nullVal(*_): !*JsValue { return try _.allocValue(JsValue.nullVal()); }
    pub fn boolean(*_, b: bool): !*JsValue { return try _.allocValue(JsValue.fromBool(b)); }
    pub fn number(*_, n: f64): !*JsValue { return try _.allocValue(JsValue.fromNum(n)); }
    pub fn intVal(*_, n: i64): !*JsValue { return try _.allocValue(JsValue.fromInt(n)); }
    pub fn str(*_, s: []const u8): !*JsValue { return try _.allocValue(JsValue.fromStr(s)); }
    pub fn symbol(*_, id: u64): !*JsValue { return try _.allocValue(JsValue.fromSym(id)); }
    pub fn date(*_, ms: f64): !*JsValue { return try _.allocValue(JsValue.fromDate(ms)); }
    pub fn regexp(*_, source: []const u8, flags: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromRegExp(source, flags));
    }
    pub fn errObj(*_, name: []const u8, msg: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromErr(name, msg));
    }

    pub fn array(*_, items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocator().alloc(*const JsValue, items.len);
        for (i of 0..items.len) copy[i] = items[i];
        return try _.allocValue(JsValue.fromArray(copy));
    }

    pub fn object(*_, props: []const JsProp): !*JsValue {
        let copy = try _.arena.allocator().alloc(JsProp, props.len);
        for (i of 0..props.len) copy[i] = props[i];
        return try _.allocValue(JsValue.fromObject(JsObject.plain(copy)));
    }

    pub fn map(*_, entries: []const JsMapEntry): !*JsValue {
        let copy = try _.arena.allocator().alloc(JsMapEntry, entries.len);
        for (i of 0..entries.len) copy[i] = entries[i];
        return try _.allocValue(JsValue.fromMap(copy));
    }

    pub fn set(*_, items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocator().alloc(*const JsValue, items.len);
        for (i of 0..items.len) copy[i] = items[i];
        return try _.allocValue(JsValue.fromSet(copy));
    }

    pub fn typedArray(*_, tag: JsTag, bytes: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromTypedArray(JsTypedArray.init(tag, bytes)));
    }
}

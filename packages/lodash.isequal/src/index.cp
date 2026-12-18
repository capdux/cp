// Source: npm/lodash.isequal@4.5.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 1848 -> CP LOC: 1663 (90.0%)
const std = @import("std");
import {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    EqualError,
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
    isBuffer,
    isTypedArray,
    isLength,
    isArrayLike,
    isIndex,
    eq,
    isKeyable,
    ptrKey,
    stubArray,
    stubFalse,
} from "./types.cp";
import {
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
} from "./cache.cp";
import {
    CustomizerResult,
    CustomizerFn,
    equalArrays,
    equalByTag,
    equalObjects,
    baseIsEqualDeep,
    baseIsEqual,
} from "./compare.cp";

export {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    EqualError,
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
    isBuffer,
    isTypedArray,
    isLength,
    isArrayLike,
    isIndex,
    eq,
    isKeyable,
    ptrKey,
    stubArray,
    stubFalse,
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
    CustomizerResult,
    CustomizerFn,
    equalArrays,
    equalByTag,
    equalObjects,
    baseIsEqualDeep,
    baseIsEqual,
};

/// Performs a deep comparison between two values to determine if they are equivalent.
/// Supports primitives (SameValueZero: NaN == NaN, +0 == -0), arrays, arguments,
/// plain & constructed objects (including symbol keys), Maps, Sets, Dates, RegExps,
/// Errors, ArrayBuffers, DataViews, TypedArrays, and circular references.
pub fn isEqual(alloc: std.mem.Allocator, value: *const JsValue, other: *const JsValue): EqualError!bool {
    if (value == other) return true;
    if (eq(value, other)) return true;
    let stack = Stack.init(alloc);
    defer stack.deinit();
    return baseIsEqual(alloc, value, other, 0, null, &stack);
}

/// Like `isEqual` except that it accepts a `customizer` invoked to compare values.
/// If `customizer` returns `.undecided`, comparisons are handled by the default engine.
pub fn isEqualWith(
    alloc: std.mem.Allocator,
    value: *const JsValue,
    other: *const JsValue,
    customizer: *const fn (obj_val: *const JsValue, oth_val: *const JsValue, key_name: ([]const u8)?, index: usize?) CustomizerResult,
): EqualError!bool {
    const top = customizer(value, other, null, null);
    if (top != .undecided) {
        return top == .equal;
    }
    let stack = Stack.init(alloc);
    defer stack.deinit();
    return baseIsEqual(alloc, value, other, 0, customizer, &stack);
}

/// Performs a partial deep comparison between `object` and `source` to determine if
/// `object` contains equivalent property values (sets `COMPARE_PARTIAL_FLAG`).
pub fn isMatch(alloc: std.mem.Allocator, object: *const JsValue, source: *const JsValue): EqualError!bool {
    let stack = Stack.init(alloc);
    defer stack.deinit();
    return baseIsEqual(alloc, source, object, COMPARE_PARTIAL_FLAG, null, &stack);
}

/// Performs an unordered deep comparison between two values (sets `COMPARE_UNORDERED_FLAG`).
pub fn isEqualUnordered(alloc: std.mem.Allocator, value: *const JsValue, other: *const JsValue): EqualError!bool {
    let stack = Stack.init(alloc);
    defer stack.deinit();
    return baseIsEqual(alloc, value, other, COMPARE_UNORDERED_FLAG, null, &stack);
}

/// Collects all own enumerable string keys of an object into a newly allocated slice.
pub fn keys(alloc: std.mem.Allocator, value: *const JsValue): EqualError![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (p.enumerable && !p.is_symbol) {
                    out.append(alloc, p.key) catch return EqualError.OutOfMemory;
                }
            }
        },
        else => {},
    }
    return out.toOwnedSlice(alloc) catch return EqualError.OutOfMemory;
}

/// Collects all own enumerable symbol IDs of an object into a newly allocated slice.
pub fn getSymbols(alloc: std.mem.Allocator, value: *const JsValue): EqualError![]u64 {
    let out: std.ArrayListUnmanaged(u64) = .empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (p.enumerable && p.is_symbol) {
                    out.append(alloc, p.symbol_id) catch return EqualError.OutOfMemory;
                }
            }
        },
        else => {},
    }
    return out.toOwnedSlice(alloc) catch return EqualError.OutOfMemory;
}

/// Converts a `JsValue` of kind `.map_val` into a slice of key-value entry pointers.
pub fn mapToArray(alloc: std.mem.Allocator, value: *const JsValue): EqualError![]JsMapEntry {
    let out: std.ArrayListUnmanaged(JsMapEntry) = .empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .map_val => |entries| {
            for (e of entries) {
                out.append(alloc, e) catch return EqualError.OutOfMemory;
            }
        },
        else => {},
    }
    return out.toOwnedSlice(alloc) catch return EqualError.OutOfMemory;
}

/// Converts a `JsValue` of kind `.set_val` into a slice of element pointers.
pub fn setToArray(alloc: std.mem.Allocator, value: *const JsValue): EqualError![]*const JsValue {
    let out: std.ArrayListUnmanaged(*const JsValue) = .empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .set_val => |items| {
            for (item of items) {
                out.append(alloc, item) catch return EqualError.OutOfMemory;
            }
        },
        else => {},
    }
    return out.toOwnedSlice(alloc) catch return EqualError.OutOfMemory;
}

/// Arena-backed builder for constructing nested & cyclic `JsValue` trees cleanly without leaks.
pub struct JsArena {
    arena: std.heap.ArenaAllocator,

    pub static fn init(child_alloc: std.mem.Allocator): JsArena {
        return JsArena { arena: std.heap.ArenaAllocator.init(child_alloc) };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn allocVal(*_, v: JsValue): EqualError!*JsValue {
        const a = _.arena.allocator();
        let ptr = a.create(JsValue) catch return EqualError.OutOfMemory;
        ptr.* = v;
        return ptr;
    }

    pub fn undef(*_): EqualError!*JsValue { return _.allocVal(JsValue.undef()); }
    pub fn nullVal(*_): EqualError!*JsValue { return _.allocVal(JsValue.nullVal()); }
    pub fn boolean(*_, b: bool): EqualError!*JsValue { return _.allocVal(JsValue.fromBool(b)); }
    pub fn number(*_, n: f64): EqualError!*JsValue { return _.allocVal(JsValue.fromNum(n)); }
    pub fn integer(*_, n: i64): EqualError!*JsValue { return _.allocVal(JsValue.fromInt(n)); }
    pub fn str(*_, s: []const u8): EqualError!*JsValue { return _.allocVal(JsValue.fromStr(s)); }
    pub fn symbol(*_, id: u64): EqualError!*JsValue { return _.allocVal(JsValue.fromSym(id)); }
    pub fn date(*_, ms: f64): EqualError!*JsValue { return _.allocVal(JsValue.fromDate(ms)); }
    pub fn regexp(*_, src: []const u8, flags: []const u8): EqualError!*JsValue {
        return _.allocVal(JsValue.fromRegExp(src, flags));
    }
    pub fn errObj(*_, name: []const u8, msg: []const u8): EqualError!*JsValue {
        return _.allocVal(JsValue.fromErr(name, msg));
    }
    pub fn func(*_, id: u64): EqualError!*JsValue { return _.allocVal(JsValue.fromFunc(id)); }
    pub fn buffer(*_, bytes: []const u8): EqualError!*JsValue { return _.allocVal(JsValue.fromBuffer(bytes)); }
    pub fn typedArray(*_, tag: JsTag, bytes: []const u8): EqualError!*JsValue {
        return _.allocVal(JsValue.fromTypedArray(JsTypedArray.init(tag, bytes)));
    }

    pub fn array(*_, items: []const *const JsValue): EqualError!*JsValue {
        const a = _.arena.allocator();
        const copy = a.dupe(*const JsValue, items) catch return EqualError.OutOfMemory;
        return _.allocVal(JsValue.fromArray(copy));
    }

    pub fn object(*_, props: []const JsProp): EqualError!*JsValue {
        const a = _.arena.allocator();
        const copy = a.dupe(JsProp, props) catch return EqualError.OutOfMemory;
        return _.allocVal(JsValue.fromObject(JsObject.plain(copy)));
    }

    pub fn objectWithCtor(*_, ctor_id: u64, props: []const JsProp): EqualError!*JsValue {
        const a = _.arena.allocator();
        const copy = a.dupe(JsProp, props) catch return EqualError.OutOfMemory;
        return _.allocVal(JsValue.fromObject(JsObject.withCtor(ctor_id, copy)));
    }

    pub fn map(*_, entries: []const JsMapEntry): EqualError!*JsValue {
        const a = _.arena.allocator();
        const copy = a.dupe(JsMapEntry, entries) catch return EqualError.OutOfMemory;
        return _.allocVal(JsValue.fromMap(copy));
    }

    pub fn set(*_, items: []const *const JsValue): EqualError!*JsValue {
        const a = _.arena.allocator();
        const copy = a.dupe(*const JsValue, items) catch return EqualError.OutOfMemory;
        return _.allocVal(JsValue.fromSet(copy));
    }
}

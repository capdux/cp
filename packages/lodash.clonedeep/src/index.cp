// Source: npm/lodash.clonedeep@4.5.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 1748 -> CP LOC: 1601 (91.6%)
const std = @import("std");
export {
    CLONE_DEEP_FLAG,
    CLONE_FLAT_FLAG,
    CLONE_SYMBOLS_FLAG,
    LARGE_ARRAY_SIZE,
    MAX_SAFE_INTEGER,
    HASH_UNDEFINED,
    CloneError,
    JsTag,
    JsRegExp,
    JsErrorObj,
    JsDataView,
    JsTypedArray,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    getTagString,
    isCloneableTag,
    isTypedArrayTag,
    baseGetTag,
    isObject,
    isObjectLike,
    isFunction,
    isArguments,
    isBuffer,
    isTypedArray,
    isPrototype,
    isLength,
    isArrayLike,
    isArrayLikeObject,
    isIndex,
    isKeyable,
    eq,
    ptrKey,
    stubArray,
    stubFalse,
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
    Stack,
} from "./cache.cp";
export {
    CloneCustomizer,
    CloneArena,
    cloneBuffer,
    cloneArrayBuffer,
    cloneDataView,
    cloneRegExp,
    cloneTypedArray,
    copyArray,
    assignValue,
    initCloneArray,
    initCloneObject,
    initCloneByTag,
    cloneMap,
    cloneSet,
    keys,
    getSymbols,
    baseClone,
} from "./clone.cp";

import {
    CLONE_DEEP_FLAG,
    CLONE_SYMBOLS_FLAG,
    CloneError,
    JsTag,
    JsRegExp,
    JsErrorObj,
    JsDataView,
    JsTypedArray,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    eq,
} from "./types.cp";
import { Stack } from "./cache.cp";
import { CloneCustomizer, CloneArena, baseClone } from "./clone.cp";

/// Deeply clones `value` (1:1 port of lodash `_.cloneDeep`).
/// Preserves cyclic references, symbol properties, Maps, Sets, Dates, RegExps,
/// Buffers, ArrayBuffers, DataViews, and TypedArrays.
pub fn cloneDeep(arena: *CloneArena, value: *const JsValue): !*JsValue {
    let stack = Stack.init(arena.allocator());
    defer stack.deinit();
    return try baseClone(arena, value, CLONE_DEEP_FLAG | CLONE_SYMBOLS_FLAG, null, null, null, &stack);
}

/// Deeply clones `value` with a customizer callback (`_.cloneDeepWith`).
pub fn cloneDeepWith(
    arena: *CloneArena,
    value: *const JsValue,
    customizer: CloneCustomizer,
): !*JsValue {
    let stack = Stack.init(arena.allocator());
    defer stack.deinit();
    return try baseClone(arena, value, CLONE_DEEP_FLAG | CLONE_SYMBOLS_FLAG, customizer, null, null, &stack);
}

/// Shallowly clones `value` (`_.clone`).
pub fn clone(arena: *CloneArena, value: *const JsValue): !*JsValue {
    let stack = Stack.init(arena.allocator());
    defer stack.deinit();
    return try baseClone(arena, value, CLONE_SYMBOLS_FLAG, null, null, null, &stack);
}

/// Clones `value` using explicit lodash bitmask flags and optional customizer.
pub fn cloneWithFlags(
    arena: *CloneArena,
    value: *const JsValue,
    bitmask: u8,
    customizer: CloneCustomizer?,
): !*JsValue {
    let stack = Stack.init(arena.allocator());
    defer stack.deinit();
    return try baseClone(arena, value, bitmask, customizer, null, null, &stack);
}

/// Convert a Map's entries to a freshly allocated slice of `[key, val]` array pairs (`mapToArray`).
pub fn mapToArray(arena: *CloneArena, entries: []const JsMapEntry): ![]*const JsValue {
    let out = try arena.allocPtrSlice(entries.len);
    for (i of 0..entries.len) {
        let pair = try arena.allocPtrSlice(2);
        pair[0] = entries[i].key;
        pair[1] = entries[i].val;
        out[i] = try arena.allocValue(JsValue.fromArray(pair));
    }
    return out;
}

/// Convert a Set's elements to a freshly allocated slice (`setToArray`).
pub fn setToArray(arena: *CloneArena, items: []const *const JsValue): ![]*const JsValue {
    let out = try arena.allocPtrSlice(items.len);
    for (i of 0..items.len) {
        out[i] = items[i];
    }
    return out;
}

/// Append `values` onto `target` list (`arrayPush`).
pub fn arrayPush(
    allocator: std.mem.Allocator,
    target: *std.ArrayListUnmanaged(*const JsValue),
    values: []const *const JsValue,
): !void {
    try target.appendSlice(allocator, values);
}

/// Look up a named property on a `JsObject` (`getValue`).
pub fn getValue(value: *const JsValue, key: []const u8): (*const JsValue)? {
    switch (value.*) {
        .object_val => |obj| {
            if (p := obj.findProp(key)) return p.val;
            return null;
        },
        else => return null,
    }
}

/// Convenience builder for constructing `JsValue` graphs inside a `CloneArena`.
pub struct JsBuilder {
    pub arena: *CloneArena,

    pub static fn init(arena: *CloneArena): JsBuilder {
        return JsBuilder { arena: arena };
    }

    pub fn undef(): !*JsValue {
        return try _.arena.allocValue(JsValue.undef());
    }

    pub fn nullVal(): !*JsValue {
        return try _.arena.allocValue(JsValue.nullVal());
    }

    pub fn boolean(b: bool): !*JsValue {
        return try _.arena.allocValue(JsValue.fromBool(b));
    }

    pub fn number(n: f64): !*JsValue {
        return try _.arena.allocValue(JsValue.fromNum(n));
    }

    pub fn intVal(n: i64): !*JsValue {
        return try _.arena.allocValue(JsValue.fromInt(n));
    }

    pub fn str(s: []const u8): !*JsValue {
        return try _.arena.allocValue(JsValue.fromStr(try _.arena.dupeStr(s)));
    }

    pub fn symbol(id: u64): !*JsValue {
        return try _.arena.allocValue(JsValue.fromSym(id));
    }

    pub fn date(ms: f64): !*JsValue {
        return try _.arena.allocValue(JsValue.fromDate(ms));
    }

    pub fn regexp(source: []const u8, flags: []const u8, last_index: usize): !*JsValue {
        const s = try _.arena.dupeStr(source);
        const f = try _.arena.dupeStr(flags);
        return try _.arena.allocValue(JsValue { regexp_val: JsRegExp.initWithIndex(s, f, last_index) });
    }

    pub fn errObj(name: []const u8, msg: []const u8): !*JsValue {
        return try _.arena.allocValue(JsValue.fromErr(name, msg));
    }

    pub fn func(id: u64): !*JsValue {
        return try _.arena.allocValue(JsValue.fromFunc(id));
    }

    pub fn array(items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocPtrSlice(items.len);
        for (i of 0..items.len) {
            copy[i] = items[i];
        }
        return try _.arena.allocValue(JsValue.fromArray(copy));
    }

    pub fn object(props: []const JsProp): !*JsValue {
        let copy = try _.arena.allocPropSlice(props.len);
        for (i of 0..props.len) {
            copy[i] = props[i];
        }
        return try _.arena.allocValue(JsValue.fromObject(JsObject.plain(copy)));
    }

    pub fn objectWithCtor(ctor_id: u64, props: []const JsProp): !*JsValue {
        let copy = try _.arena.allocPropSlice(props.len);
        for (i of 0..props.len) {
            copy[i] = props[i];
        }
        return try _.arena.allocValue(JsValue.fromObject(JsObject.withCtor(ctor_id, copy)));
    }

    pub fn map(entries: []const JsMapEntry): !*JsValue {
        let copy = try _.arena.allocMapSlice(entries.len);
        for (i of 0..entries.len) {
            copy[i] = entries[i];
        }
        return try _.arena.allocValue(JsValue.fromMap(copy));
    }

    pub fn set(items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocPtrSlice(items.len);
        for (i of 0..items.len) {
            copy[i] = items[i];
        }
        return try _.arena.allocValue(JsValue.fromSet(copy));
    }

    pub fn buffer(bytes: []const u8): !*JsValue {
        const copy = try _.arena.dupeBytes(bytes);
        return try _.arena.allocValue(JsValue.fromBuffer(copy));
    }

    pub fn arrayBuffer(bytes: []const u8): !*JsValue {
        const copy = try _.arena.dupeBytes(bytes);
        return try _.arena.allocValue(JsValue.fromArrayBuffer(copy));
    }

    pub fn dataView(bytes: []const u8, offset: usize, length: usize): !*JsValue {
        const copy = try _.arena.dupeBytes(bytes);
        return try _.arena.allocValue(JsValue.fromDataView(JsDataView.init(copy, offset, length)));
    }

    pub fn typedArray(tag: JsTag, bytes: []const u8): !*JsValue {
        const copy = try _.arena.dupeBytes(bytes);
        return try _.arena.allocValue(JsValue.fromTypedArray(JsTypedArray.init(tag, copy)));
    }
}

/// Structural equality check helper for verifying deep clones are equal yet independent.
pub fn isDeepEqualSimple(a: *const JsValue, b: *const JsValue): bool {
    if (eq(a, b)) return true;
    switch (a.*) {
        .date_ms => |da| switch (b.*) { .date_ms => |db| return da == db, else => return false },
        .regexp_val => |ra| switch (b.*) { .regexp_val => |rb| return ra.eql(rb), else => return false },
        .buffer_val => |ba| switch (b.*) { .buffer_val => |bb| return std.mem.eql(u8, ba, bb), else => return false },
        .array_buffer_val => |ba| switch (b.*) { .array_buffer_val => |bb| return std.mem.eql(u8, ba, bb), else => return false },
        .typed_array_val => |ta| switch (b.*) { .typed_array_val => |tb| return ta.eql(tb), else => return false },
        .array_val => |aa| switch (b.*) {
            .array_val => |ab| {
                if (aa.len != ab.len) return false;
                for (i of 0..aa.len) {
                    if (!isDeepEqualSimple(aa[i], ab[i])) return false;
                }
                return true;
            },
            else => return false,
        },
        else => return false,
    }
}

// Source: npm/lodash.defaults@4.2.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 668 -> CP LOC: 691 (103.4%)
const std = @import("std");
import {
    MAX_SAFE_INTEGER,
    MAX_ARRAY_INDEX,
    DefaultsError,
    ObjKind,
    ValTag,
    JsVal,
    PropEntry,
    JsObject,
    eq,
    isObject,
    isObjectLike,
    isFunction,
    isLength,
    isArguments,
    isArrayLike,
    isArrayLikeObject,
    isIndex,
    isPrototype,
    isIterateeCall,
    baseTimesIndices,
    freeKeyList,
    arrayLikeKeys,
    nativeKeysIn,
    baseKeysIn,
    keysIn,
} from "./object.cp";

export {
    MAX_SAFE_INTEGER,
    MAX_ARRAY_INDEX,
    DefaultsError,
    ObjKind,
    ValTag,
    JsVal,
    PropEntry,
    JsObject,
    eq,
    isObject,
    isObjectLike,
    isFunction,
    isLength,
    isArguments,
    isArrayLike,
    isArrayLikeObject,
    isIndex,
    isPrototype,
    isIterateeCall,
    baseTimesIndices,
    freeKeyList,
    arrayLikeKeys,
    nativeKeysIn,
    baseKeysIn,
    keysIn,
};

pub type CustomizerFn = *const fn (
    obj_value: JsVal,
    src_value: JsVal,
    key: []const u8,
    object: *const JsObject,
    object_proto: (*const JsObject)?,
) JsVal;

pub type AssignerFn = *const fn (
    alloc: std.mem.Allocator,
    object: *JsObject,
    source: *const JsObject,
    src_index: usize,
    customizer: CustomizerFn?,
    object_proto: (*const JsObject)?,
) anyerror!void;

/// Assigns `value` to `key` of `object` if the existing value is not equivalent
/// using `SameValueZero` for equality comparisons.
pub fn assignValue(object: *JsObject, key: []const u8, value: JsVal): !void {
    const obj_value = object.getOwn(key) ?? JsVal.undef();
    if (!(object.hasOwnProperty(key) && eq(obj_value, value)) || (value.isUndefined() && !object.hasOwnProperty(key))) {
        try object.setOwn(key, value);
    }
}

/// Used by `_.defaults` to customize its `_.assignIn` use.
/// Assigns `src_value` when `obj_value` is `undefined`, or when `obj_value` equals
/// the inherited `Object.prototype[key]` and `object` does not own `key`.
pub fn assignInDefaults(
    obj_value: JsVal,
    src_value: JsVal,
    key: []const u8,
    object: *const JsObject,
    object_proto: (*const JsObject)?,
): JsVal {
    if (obj_value.isUndefined()) {
        return src_value;
    }
    if (proto := object_proto) {
        const proto_val = proto.getOwn(key) ?? JsVal.undef();
        if (!proto_val.isUndefined() && eq(obj_value, proto_val) && !object.hasOwnProperty(key)) {
            return src_value;
        }
    }
    return obj_value;
}

/// Copies properties of `source` to `object`, optionally transforming each value
/// through `customizer`.
pub fn copyObject(
    source: *const JsObject,
    props: []const []const u8,
    object: *JsObject,
    customizer: CustomizerFn?,
    object_proto: (*const JsObject)?,
): !void {
    for (key of props) {
        const src_val = source.get(key);
        let new_val = src_val;
        if (cust := customizer) {
            const cur_val = object.get(key);
            new_val = cust(cur_val, src_val, key, object, object_proto);
            if (new_val.isUndefined()) {
                new_val = src_val;
            }
        }
        try assignValue(object, key, new_val);
    }
}

/// Internal assigner callback mirroring `lodash.defaults`'s `createAssigner` closure.
pub fn defaultsAssigner(
    alloc: std.mem.Allocator,
    object: *JsObject,
    source: *const JsObject,
    src_index: usize,
    customizer: CustomizerFn?,
    object_proto: (*const JsObject)?,
): !void {
    * = src_index;
    const props = try keysIn(alloc, source);
    defer freeKeyList(alloc, props);

    // Copy keys using owned slice slices pointing into `source` or stable keys.
    for (key of props) {
        const src_val = source.get(key);
        const cur_val = object.get(key);
        const cust = customizer ?? &assignInDefaults;
        const resolved = cust(cur_val, src_val, key, object, object_proto);
        if (!eq(cur_val, resolved) || !object.hasOwnProperty(key)) {
            // Find the original static/owned key slice in source chain if available
            const stable_key = findKeySlice(source, key) ?? key;
            try assignValue(object, stable_key, resolved);
        }
    }
}

fn findKeySlice(obj: *const JsObject, key: []const u8): ([]const u8)? {
    let cur: (*const JsObject)? = obj;
    let depth: usize = 0;
    while (node := cur) {
        if (depth >= 64) break;
        for (p of node.props.items) {
            if (std.mem.eql(u8, p.key, key)) return p.key;
        }
        cur = node.proto;
        depth += 1;
    }
    return null;
}

/// Applies an `AssignerFn` across `sources` from left to right into `object`.
pub fn applyAssigner(
    alloc: std.mem.Allocator,
    assigner: AssignerFn,
    object: *JsObject,
    sources: []const (*const JsObject)?,
    customizer: CustomizerFn?,
    object_proto: (*const JsObject)?,
): !*JsObject {
    for (i of 0..sources.len) {
        if (src := sources[i]) {
            try assigner(alloc, object, src, @intCast(i), customizer, object_proto);
        }
    }
    return object;
}

/// Assigns own and inherited enumerable string keyed properties of source objects
/// to the destination `object` for all destination properties that resolve to `undefined`.
/// Source objects are applied from left to right. Once a property is set, additional
/// values of the same property are ignored.
pub fn defaults(
    alloc: std.mem.Allocator,
    object: *JsObject,
    sources: []const (*const JsObject)?,
): !*JsObject {
    return applyAssigner(alloc, &defaultsAssigner, object, sources, &assignInDefaults, null);
}

/// Like `defaults`, but also accepts an explicit `object_proto` (`Object.prototype`)
/// so inherited prototype properties like `toString` / `constructor` can be overridden
/// by source defaults when not own properties of `object`.
pub fn defaultsWithProto(
    alloc: std.mem.Allocator,
    object: *JsObject,
    sources: []const (*const JsObject)?,
    object_proto: (*const JsObject)?,
): !*JsObject {
    return applyAssigner(alloc, &defaultsAssigner, object, sources, &assignInDefaults, object_proto);
}

/// Convenience 2-argument form: applies a single `source` of defaults onto `object`.
pub fn defaultsOne(
    alloc: std.mem.Allocator,
    object: *JsObject,
    source: *const JsObject,
): !*JsObject {
    const arr: [1](*const JsObject)? = [source];
    return defaults(alloc, object, &arr);
}

/// Typed fast path: applies default string key-value pairs from `sources` into `target`
/// only for keys not already present in `target`.
pub fn defaultsStringMap(
    alloc: std.mem.Allocator,
    target: *std.StringHashMapUnmanaged([]const u8),
    sources: []const *const std.StringHashMapUnmanaged([]const u8),
): !void {
    for (src of sources) {
        let it = src.iterator();
        while (entry := it.next()) {
            const gop = target.getOrPut(alloc, entry.key_ptr.*) catch return DefaultsError.OutOfMemory;
            if (!gop.found_existing) {
                gop.value_ptr.* = entry.value_ptr.*;
            }
        }
    }
}

/// Typed fast path: applies default `i64` key-value pairs from `sources` into `target`
/// only for keys not already present in `target`.
pub fn defaultsI64Map(
    alloc: std.mem.Allocator,
    target: *std.StringHashMapUnmanaged(i64),
    sources: []const *const std.StringHashMapUnmanaged(i64),
): !void {
    for (src of sources) {
        let it = src.iterator();
        while (entry := it.next()) {
            const gop = target.getOrPut(alloc, entry.key_ptr.*) catch return DefaultsError.OutOfMemory;
            if (!gop.found_existing) {
                gop.value_ptr.* = entry.value_ptr.*;
            }
        }
    }
}

/// Typed fast path for optional slices: fills `null` slots in `target` from `source`
/// without overwriting already-populated slots.
pub fn defaultsOptSlice(comptime T: type, target: []T?, source: []const T?) {
    const n = if (target.len < source.len) target.len else source.len;
    for (i of 0..n) {
        if (target[i] == null) {
            target[i] = source[i];
        }
    }
}

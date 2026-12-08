// lodash.mergewith core recursive deep-merge engine: baseMerge, baseMergeDeep, mergeWith, merge
const std = @import("std");
import {
    JsTag,
    JsProp,
    JsObject,
    JsArray,
    JsValue,
    isObject,
    isObjectLike,
    isPlainObject,
    isArray,
    isBuffer,
    isTypedArray,
    isArguments,
    isArrayLike,
    isArrayLikeObject,
    isFunction,
    isIndex,
    eq,
} from "./types.cp";
import { Stack } from "./cache.cp";
import {
    safeGet,
    assignMergeValue,
    cloneBuffer,
    cloneTypedArray,
    copyArray,
    initCloneObject,
    toPlainObject,
    keysIn,
    arrayLikeLength,
} from "./clone.cp";

/// Customizer callback signature matching lodash `_.mergeWith`:
///   `(alloc, objValue, srcValue, key, object, source, stack) -> !(*JsValue)?`
/// Return `null` (or a `JsValue.undefined_val`) to fall back to default recursive merging.
pub type MergeCustomizerFn = fn(
    std.mem.Allocator,
    (*JsValue)?,
    *JsValue,
    []const u8,
    *JsValue,
    *JsValue,
    *Stack,
): !(*JsValue)?;

/// Configuration / execution context passed through `baseMerge` and `baseMergeDeep`.
pub struct MergeOptions {
    pub customizer: MergeCustomizerFn?,
    pub max_depth: usize,

    pub static fn defaults(): MergeOptions {
        return MergeOptions {
            customizer: null,
            max_depth: 128,
        };
    }

    pub static fn withCustomizer(cb: MergeCustomizerFn): MergeOptions {
        return MergeOptions {
            customizer: cb,
            max_depth: 128,
        };
    }
}

/// Checks if the given arguments are from an iteratee call (`isIterateeCall`).
pub fn isIterateeCall(
    value: *const JsValue,
    index: *const JsValue,
    object: *const JsValue,
): bool {
    if (!isObject(object)) return false;
    switch (index.*) {
        .int_val => |iv| {
            if (iv < 0 || !isArrayLike(object)) return false;
            const idx_u: usize = @intCast(iv);
            if (idx_u >= arrayLikeLength(object)) return false;
            let key_buf: [32]u8 = undefined;
            const key = std.fmt.bufPrint(&key_buf, "{d}", .{idx_u}) catch return false;
            if (prop := safeGet(object, key)) {
                return eq(prop, value);
            }
            return false;
        },
        .str_val => |sk| {
            const valid = (isArrayLike(object) && isIndex(sk, arrayLikeLength(object))) || (safeGet(object, sk) != null);
            if (!valid) return false;
            if (prop := safeGet(object, sk)) {
                return eq(prop, value);
            }
            return false;
        },
        else => return false,
    }
}

/// Helper to invoke an optional customizer and normalize `undefined_val` to `null`.
fn callCustomizer(
    alloc: std.mem.Allocator,
    customizer: MergeCustomizerFn?,
    obj_value: (*JsValue)?,
    src_value: *JsValue,
    key: []const u8,
    object: *JsValue,
    source: *JsValue,
    stack: *Stack,
): !(*JsValue)? {
    if (cb := customizer) {
        if (res := try cb(alloc, obj_value, src_value, key, object, source, stack)) {
            if (!res.isUndefined()) {
                return res;
            }
        }
    }
    return null;
}

/// Specialized deep merge for nested objects, arrays, buffers, and typed arrays (`baseMergeDeep`).
/// Tracks traversed source objects in `stack` so circular references merge safely without infinite recursion.
pub fn baseMergeDeep(
    alloc: std.mem.Allocator,
    object: *JsValue,
    source: *JsValue,
    key: []const u8,
    src_index: usize,
    customizer: MergeCustomizerFn?,
    stack: *Stack,
    undef_val: *JsValue,
    depth: usize,
): !void {
    const obj_value = safeGet(object, key);
    const src_value = safeGet(source, key) orelse return;

    // Circular reference guard via Stack
    if (stacked := stack.get(src_value)) {
        try assignMergeValue(alloc, object, key, stacked, undef_val);
        return;
    }

    let new_value_opt = try callCustomizer(alloc, customizer, obj_value, src_value, key, object, source, stack);
    let is_common = new_value_opt == null;
    let new_value: *JsValue = src_value;

    if (custom_val := new_value_opt) {
        new_value = custom_val;
    } else {
        const is_arr = isArray(src_value);
        const is_buff = !is_arr && isBuffer(src_value);
        const is_typed = !is_arr && !is_buff && isTypedArray(src_value);

        if (is_arr || is_buff || is_typed) {
            if (obj_value != null) {
                const ov = obj_value.?;
                const ov_is_arr = ov.* == .array_val;
                const ov_is_array_like_obj = switch (ov.*) {
                    .array_val, .args_val, .buffer_val, .typed_array_val => true,
                    else => false,
                };
                if (ov_is_arr) {
                    new_value = ov;
                } else if (ov_is_array_like_obj) {
                    new_value = try copyArray(alloc, ov);
                } else if (is_buff) {
                    is_common = false;
                    new_value = try cloneBuffer(alloc, src_value, true);
                } else if (is_typed) {
                    is_common = false;
                    new_value = try cloneTypedArray(alloc, src_value, true);
                } else {
                    let empty_arr = try alloc.create(JsValue);
                    empty_arr.* = JsValue.fromArray(JsArray.empty());
                    new_value = empty_arr;
                }
            } else {
                if (is_buff) {
                    is_common = false;
                    new_value = try cloneBuffer(alloc, src_value, true);
                } else if (is_typed) {
                    is_common = false;
                    new_value = try cloneTypedArray(alloc, src_value, true);
                } else {
                    let empty_arr = try alloc.create(JsValue);
                    empty_arr.* = JsValue.fromArray(JsArray.empty());
                    new_value = empty_arr;
                }
            }
        } else if (isPlainObject(src_value) || isArguments(src_value)) {
            if (obj_value != null) {
                const ov2 = obj_value.?;
                const ov2_is_args = ov2.* == .args_val;
                const ov2_is_non_obj_or_fn = switch (ov2.*) {
                    .undefined_val, .null_val, .bool_val, .num_val, .int_val, .str_val, .sym_val, .func_id => true,
                    else => false,
                };
                if (ov2_is_args) {
                    new_value = try toPlainObject(alloc, ov2, undef_val);
                } else if (ov2_is_non_obj_or_fn) {
                    new_value = try initCloneObject(alloc, src_value);
                } else {
                    new_value = ov2;
                }
            } else {
                new_value = try initCloneObject(alloc, src_value);
            }
        } else {
            is_common = false;
        }
    }

    if (is_common && depth < 128) {
        try stack.set(src_value, new_value);
        try baseMerge(alloc, new_value, src_value, src_index, customizer, stack, undef_val, depth + 1);
        let * = stack.delete(src_value);
    }
    try assignMergeValue(alloc, object, key, new_value, undef_val);
}

/// Base implementation of `_.merge` / `_.mergeWith` (`baseMerge`).
/// Iterates own and inherited enumerable keys of `source` via `keysIn`.
pub fn baseMerge(
    alloc: std.mem.Allocator,
    object: *JsValue,
    source: *JsValue,
    src_index: usize,
    customizer: MergeCustomizerFn?,
    stack: *Stack,
    undef_val: *JsValue,
    depth: usize,
): !void {
    const same_ptr = unsafe { @intFromPtr(object) == @intFromPtr(source) };
    if (same_ptr) {
        return;
    }
    if (!isObject(source)) {
        return;
    }
    const src_keys = try keysIn(alloc, source);
    defer {
        for (k of src_keys) alloc.free(k);
        alloc.free(src_keys);
    }

    for (key of src_keys) {
        const src_val = safeGet(source, key) orelse continue;
        if (isObject(src_val)) {
            try baseMergeDeep(alloc, object, source, key, src_index, customizer, stack, undef_val, depth);
        } else {
            const obj_val = safeGet(object, key);
            const custom_opt = try callCustomizer(alloc, customizer, obj_val, src_val, key, object, source, stack);
            const final_val = custom_opt orelse src_val;
            try assignMergeValue(alloc, object, key, final_val, undef_val);
        }
    }
}

/// Primary `_.mergeWith(object, source, customizer)` entry point (1:1 port of npm/lodash.mergewith@4.6.2).
/// Mutates `object` in place and returns it.
pub fn mergeWith(
    alloc: std.mem.Allocator,
    object: *JsValue,
    source: *JsValue,
    customizer: MergeCustomizerFn?,
): !*JsValue {
    if (!isObject(object)) return object;
    let stack = Stack.init(alloc);
    defer stack.deinit();
    let undef_val = try alloc.create(JsValue);
    undef_val.* = JsValue.undef();
    try baseMerge(alloc, object, source, 0, customizer, &stack, undef_val, 0);
    return object;
}

/// Variadic `_.mergeWith(object, ...sources, customizer)` merging multiple source objects in sequence.
pub fn mergeWithMany(
    alloc: std.mem.Allocator,
    object: *JsValue,
    sources: []const *JsValue,
    customizer: MergeCustomizerFn?,
): !*JsValue {
    if (!isObject(object)) return object;
    let stack = Stack.init(alloc);
    defer stack.deinit();
    let undef_val = try alloc.create(JsValue);
    undef_val.* = JsValue.undef();
    for (i of 0..sources.len) {
        stack.clear();
        try baseMerge(alloc, object, sources[i], @intCast(i), customizer, &stack, undef_val, 0);
    }
    return object;
}

/// Convenience wrapper: `_.merge(object, source)` (equivalent to `mergeWith` with `null` customizer).
pub fn merge(
    alloc: std.mem.Allocator,
    object: *JsValue,
    source: *JsValue,
): !*JsValue {
    return try mergeWith(alloc, object, source, null);
}

/// Convenience wrapper: `_.merge(object, ...sources)` with default deep merge behavior.
pub fn mergeMany(
    alloc: std.mem.Allocator,
    object: *JsValue,
    sources: []const *JsValue,
): !*JsValue {
    return try mergeWithMany(alloc, object, sources, null);
}

/// Built-in helper customizer: concatenates arrays when both destination and source are arrays
/// (the canonical example from the `lodash.mergeWith` documentation).
pub fn concatArraysCustomizer(
    alloc: std.mem.Allocator,
    obj_value: (*JsValue)?,
    src_value: *JsValue,
    _: []const u8,
    _: *JsValue,
    _: *JsValue,
    _: *Stack,
): !(*JsValue)? {
    if (ov := obj_value) {
        if (isArray(ov)) {
            let out = try copyArray(alloc, ov);
            switch (src_value.*) {
                .array_val => |s_arr| {
                    try out.array_val.items.appendSlice(alloc, s_arr.items.items);
                },
                else => {
                    try out.array_val.items.append(alloc, src_value);
                },
            }
            return out;
        }
    }
    return null;
}

/// Built-in helper customizer: replaces arrays wholesale instead of merging element-by-element.
pub fn replaceArraysCustomizer(
    alloc: std.mem.Allocator,
    obj_value: (*JsValue)?,
    src_value: *JsValue,
    _: []const u8,
    _: *JsValue,
    _: *JsValue,
    _: *Stack,
): !(*JsValue)? {
    let * = obj_value;
    if (isArray(src_value)) {
        return try copyArray(alloc, src_value);
    }
    return null;
}

/// Built-in helper customizer: keeps existing destination value if present (like `_.defaultsDeep`).
pub fn preserveDestinationCustomizer(
    _: std.mem.Allocator,
    obj_value: (*JsValue)?,
    src_value: *JsValue,
    _: []const u8,
    _: *JsValue,
    _: *JsValue,
    _: *Stack,
): !(*JsValue)? {
    let * = src_value;
    if (ov := obj_value) {
        if (!ov.isUndefined() && !isPlainObject(ov)) {
            return ov;
        }
    }
    return null;
}

/// Built-in helper customizer: sums numeric values when both destination and source are numbers.
pub fn sumNumbersCustomizer(
    alloc: std.mem.Allocator,
    obj_value: (*JsValue)?,
    src_value: *JsValue,
    _: []const u8,
    _: *JsValue,
    _: *JsValue,
    _: *Stack,
): !(*JsValue)? {
    if (ov := obj_value) {
        if (a := ov.asFloat()) {
            if (b := src_value.asFloat()) {
                let out = try alloc.create(JsValue);
                if (ov.* == .int_val && src_value.* == .int_val) {
                    out.* = JsValue.fromInt(ov.int_val + src_value.int_val);
                } else {
                    out.* = JsValue.fromNum(a + b);
                }
                return out;
            }
        }
    }
    return null;
}

/// Callback type for `baseFor` / `baseForRight`.
pub type ForPropFn = fn(*JsValue, []const u8, *anyopaque): bool;

/// Iterate over properties of `object` returned by `keysIn` in forward order (`baseFor`).
pub fn baseFor(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    iteratee: ForPropFn,
    ctx: *anyopaque,
): !void {
    if (!isObject(object)) return;
    const all_keys = try keysIn(alloc, object);
    defer {
        for (k of all_keys) alloc.free(k);
        alloc.free(all_keys);
    }
    for (key of all_keys) {
        if (val := safeGet(object, key)) {
            if (!iteratee(val, key, ctx)) break;
        }
    }
}

/// Iterate over properties of `object` returned by `keysIn` in reverse order (`baseForRight`).
pub fn baseForRight(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    iteratee: ForPropFn,
    ctx: *anyopaque,
): !void {
    if (!isObject(object)) return;
    const all_keys = try keysIn(alloc, object);
    defer {
        for (k of all_keys) alloc.free(k);
        alloc.free(all_keys);
    }
    let i = all_keys.len;
    while (i > 0) {
        i -= 1;
        const key = all_keys[i];
        if (val := safeGet(object, key)) {
            if (!iteratee(val, key, ctx)) break;
        }
    }
}

/// Constant value holder matching lodash `_.constant(value)`.
pub struct ConstantValue {
    pub value: *JsValue,

    pub static fn init(val: *JsValue): ConstantValue {
        return ConstantValue { value: val };
    }

    pub fn get(): *JsValue {
        return _.value;
    }
}

/// Hot-loop call rate limiter matching lodash internal `shortOut`.
pub struct ShortOutGuard {
    pub hot_count: usize,
    pub hot_limit: usize,
    pub last_called_ms: i64,
    pub hot_span_ms: i64,

    pub static fn init(): ShortOutGuard {
        return ShortOutGuard {
            hot_count: 0,
            hot_limit: 800,
            last_called_ms: 0,
            hot_span_ms: 16,
        };
    }

    pub fn shouldShortOut(*_, now_ms: i64): bool {
        const remaining = _.hot_span_ms - (now_ms - _.last_called_ms);
        _.last_called_ms = now_ms;
        if (remaining > 0) {
            _.hot_count += 1;
            if (_.hot_count >= _.hot_limit) {
                return true;
            }
        } else {
            _.hot_count = 0;
        }
        return false;
    }
}

/// Merge with explicit `MergeOptions` (respecting `max_depth` and optional `customizer`).
pub fn mergeWithOptions(
    alloc: std.mem.Allocator,
    object: *JsValue,
    sources: []const *JsValue,
    opts: MergeOptions,
): !*JsValue {
    if (!isObject(object)) return object;
    let stack = Stack.init(alloc);
    defer stack.deinit();
    let undef_val = try alloc.create(JsValue);
    undef_val.* = JsValue.undef();
    const start_depth: usize = if (opts.max_depth < 128) (128 - opts.max_depth) else 0;
    for (i of 0..sources.len) {
        stack.clear();
        try baseMerge(alloc, object, sources[i], @intCast(i), opts.customizer, &stack, undef_val, start_depth);
    }
    return object;
}

/// Deep-merge `source` into a freshly allocated plain object without mutating `object` or `source`.
pub fn mergeImmutable(
    alloc: std.mem.Allocator,
    object: *JsValue,
    source: *JsValue,
    customizer: MergeCustomizerFn?,
): !*JsValue {
    let dest = try alloc.create(JsValue);
    dest.* = JsValue.fromObject(JsObject.emptyPlain());
    const srcs: []const *JsValue = [object, source];
    return try mergeWithMany(alloc, dest, srcs, customizer);
}

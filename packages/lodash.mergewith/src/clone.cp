// lodash.mergewith safe property access, assignment, cloning, and key enumeration helpers
const std = @import("std");
import {
    JsTag,
    JsProp,
    JsObject,
    JsArray,
    JsTypedArray,
    JsValue,
    isObject,
    isPlainObject,
    isFunction,
    isArray,
    isBuffer,
    isTypedArray,
    isArguments,
    isArrayLike,
    isPrototype,
    isIndex,
    eq,
} from "./types.cp";

/// Safe property getter (`safeGet`) — defends against prototype pollution by
/// rejecting `"__proto__"` and function-valued `"constructor"` properties.
pub fn safeGet(object: *const JsValue, key: []const u8): (*JsValue)? {
    if (std.mem.eql(u8, key, "__proto__")) {
        return null;
    }
    switch (object.*) {
        .object_val => |obj| {
            if (p := obj.findProp(key)) {
                if (std.mem.eql(u8, key, "constructor") && isFunction(p.val)) {
                    return null;
                }
                return p.val;
            }
            return null;
        },
        .array_val => |arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return null;
            return arr.get(idx);
        },
        .args_val => |arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return null;
            return arr.get(idx);
        },
        else => return null,
    }
}

/// Check whether `object` directly owns property `key` (`hasOwnProperty`).
pub fn hasOwnProperty(object: *const JsValue, key: []const u8): bool {
    switch (object.*) {
        .object_val => |obj| {
            if (p := obj.findProp(key)) {
                return !p.is_inherited;
            }
            return false;
        },
        .array_val => |arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return false;
            return idx < arr.len();
        },
        .args_val => |arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return false;
            return idx < arr.len();
        },
        else => return false,
    }
}

/// Base property assignment (`baseAssignValue`) handling `"__proto__"` safely.
pub fn baseAssignValue(
    alloc: std.mem.Allocator,
    object: *JsValue,
    key: []const u8,
    value: *JsValue,
    undef_val: *JsValue,
): !void {
    if (std.mem.eql(u8, key, "__proto__")) {
        return;
    }
    switch (object.*) {
        .object_val => |*obj| {
            try obj.set(alloc, key, value);
        },
        .array_val => |*arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return;
            try arr.set(alloc, idx, value, undef_val);
        },
        .args_val => |*arr| {
            const idx = std.fmt.parseInt(usize, key, 10) catch return;
            try arr.set(alloc, idx, value, undef_val);
        },
        else => {},
    }
}

/// Assign `value` to `key` of `object` if existing value is not equivalent (`assignValue`).
pub fn assignValue(
    alloc: std.mem.Allocator,
    object: *JsValue,
    key: []const u8,
    value: *JsValue,
    undef_val: *JsValue,
): !void {
    const obj_val_opt = safeGet(object, key);
    const has_own = hasOwnProperty(object, key);
    if (obj_val := obj_val_opt) {
        if (!(has_own && eq(obj_val, value))) {
            try baseAssignValue(alloc, object, key, value, undef_val);
        } else if (value.isUndefined() && !has_own) {
            try baseAssignValue(alloc, object, key, value, undef_val);
        }
    } else {
        try baseAssignValue(alloc, object, key, value, undef_val);
    }
}

/// Like `assignValue`, except skips assignment when `value` is `undefined` and `key` already exists (`assignMergeValue`).
pub fn assignMergeValue(
    alloc: std.mem.Allocator,
    object: *JsValue,
    key: []const u8,
    value: *JsValue,
    undef_val: *JsValue,
): !void {
    const obj_val_opt = safeGet(object, key);
    if (!value.isUndefined()) {
        if (obj_val := obj_val_opt) {
            if (eq(obj_val, value)) return;
        }
        try baseAssignValue(alloc, object, key, value, undef_val);
    } else {
        if (!hasOwnProperty(object, key)) {
            try baseAssignValue(alloc, object, key, value, undef_val);
        }
    }
}

/// Clone a `Buffer` (`cloneBuffer`).
pub fn cloneBuffer(alloc: std.mem.Allocator, src: *const JsValue, is_deep: bool): !*JsValue {
    let out = try unsafe { alloc.create(JsValue) };
    switch (src.*) {
        .buffer_val => |bytes| {
            if (!is_deep) {
                out.* = JsValue.fromBuffer(bytes);
            } else {
                const copy = try unsafe { alloc.dupe(u8, bytes) };
                out.* = JsValue.fromBuffer(copy);
            }
        },
        else => {
            out.* = JsValue.fromBuffer(try unsafe { alloc.alloc(u8, 0) });
        },
    }
    return out;
}

/// Clone an `ArrayBuffer` (`cloneArrayBuffer`).
pub fn cloneArrayBuffer(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return try unsafe { alloc.dupe(u8, bytes) };
}

/// Clone a `TypedArray` (`cloneTypedArray`).
pub fn cloneTypedArray(alloc: std.mem.Allocator, src: *const JsValue, is_deep: bool): !*JsValue {
    let out = try unsafe { alloc.create(JsValue) };
    switch (src.*) {
        .typed_array_val => |ta| {
            const bytes = if (is_deep) try cloneArrayBuffer(alloc, ta.bytes) else ta.bytes;
            out.* = JsValue.fromTypedArray(JsTypedArray.init(ta.tag, bytes));
        },
        else => {
            out.* = JsValue.fromTypedArray(JsTypedArray.init(.uint8_array_tag, try unsafe { alloc.alloc(u8, 0) }));
        },
    }
    return out;
}

/// Copy elements of an array-like value into a new `JsValue.array_val` (`copyArray`).
pub fn copyArray(alloc: std.mem.Allocator, src: *const JsValue): !*JsValue {
    let arr = JsArray.empty();
    switch (src.*) {
        .array_val => |a| {
            try arr.items.appendSlice(alloc, a.items.items);
        },
        .args_val => |a| {
            try arr.items.appendSlice(alloc, a.items.items);
        },
        else => {},
    }
    let out = try unsafe { alloc.create(JsValue) };
    out.* = JsValue.fromArray(arr);
    return out;
}

/// Initialize an empty clone of an object preserving its plain/prototype classification (`initCloneObject`).
pub fn initCloneObject(alloc: std.mem.Allocator, src: *const JsValue): !*JsValue {
    let out = try unsafe { alloc.create(JsValue) };
    switch (src.*) {
        .object_val => |obj| {
            if (!obj.is_prototype_obj) {
                out.* = JsValue.fromObject(JsObject.withProto(obj.proto_id, obj.is_plain));
            } else {
                out.* = JsValue.fromObject(JsObject.emptyPlain());
            }
        },
        else => {
            out.* = JsValue.fromObject(JsObject.emptyPlain());
        },
    }
    return out;
}

/// Copy properties listed in `props` from `source` to `object` (`copyObject`).
pub fn copyObject(
    alloc: std.mem.Allocator,
    source: *const JsValue,
    prop_keys: []const []const u8,
    dest: *JsValue,
    undef_val: *JsValue,
): !*JsValue {
    for (key of prop_keys) {
        if (val := safeGet(source, key)) {
            try assignValue(alloc, dest, key, val, undef_val);
        }
    }
    return dest;
}

/// Convert `value` to a plain object flattening inherited enumerable string properties (`toPlainObject`).
pub fn toPlainObject(alloc: std.mem.Allocator, value: *const JsValue, undef_val: *JsValue): !*JsValue {
    let dest = try unsafe { alloc.create(JsValue) };
    dest.* = JsValue.fromObject(JsObject.emptyPlain());
    const all_keys = try keysIn(alloc, value);
    defer {
        for (k of all_keys) unsafe { alloc.free(k); }
        unsafe { alloc.free(all_keys); }
    }
    return try copyObject(alloc, value, all_keys, dest, undef_val);
}

/// Enumerate array-like indices and optional extra properties (`arrayLikeKeys`).
pub fn arrayLikeKeys(alloc: std.mem.Allocator, value: *const JsValue, inherited: bool): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .array_val => |arr| {
            for (i of 0..arr.items.items.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        .args_val => |arr| {
            for (i of 0..arr.items.items.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        .str_val => |s| {
            for (i of 0..s.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        .buffer_val => |b| {
            for (i of 0..b.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        .typed_array_val => |ta| {
            for (i of 0..ta.bytes.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        else => {},
    }
    let * = inherited;
    return try out.toOwnedSlice(alloc);
}

/// Enumerate own and inherited enumerable string keys of an object (`baseKeysIn`).
pub fn baseKeysIn(alloc: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);
    const skip_ctor = isPrototype(value);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props.items) {
                if (!p.enumerable || p.is_symbol) continue;
                if (skip_ctor && std.mem.eql(u8, p.key, "constructor")) continue;
                try out.append(alloc, try unsafe { alloc.dupe(u8, p.key) });
            }
        },
        else => {},
    }
    return try out.toOwnedSlice(alloc);
}

/// Public `_.keysIn(object)` — creates an array of own and inherited enumerable property names.
pub fn keysIn(alloc: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    if (isArrayLike(value)) {
        return try arrayLikeKeys(alloc, value, true);
    }
    return try baseKeysIn(alloc, value);
}

/// Get array-like length of a `JsValue`.
pub fn arrayLikeLength(value: *const JsValue): usize {
    return switch (value.*) {
        .array_val => |arr| arr.items.items.len,
        .args_val => |arr| arr.items.items.len,
        .str_val => |s| s.len,
        .buffer_val => |b| b.len,
        .typed_array_val => |ta| ta.bytes.len,
        else => 0,
    };
}

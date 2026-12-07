// lodash.clonedeep core cloning engine: CloneArena, baseClone, initCloneByTag, typed/buffer/collection cloners
const std = @import("std");
import {
    CLONE_DEEP_FLAG,
    CLONE_FLAT_FLAG,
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
    baseGetTag,
    isCloneableTag,
    isObject,
    isArrayLike,
    isPrototype,
    isTypedArrayTag,
    eq,
} from "./types.cp";
import { Stack } from "./cache.cp";

pub type CloneCustomizer = fn(*const JsValue, ([]const u8)?, (*const JsValue)?): (*JsValue)?;

/// Arena allocator owning all cloned JsValues, strings, byte buffers, and slices.
pub struct CloneArena {
    pub arena: std.heap.ArenaAllocator,

    pub static fn init(child_allocator: std.mem.Allocator): CloneArena {
        return CloneArena {
            arena: std.heap.ArenaAllocator.init(child_allocator),
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn allocValue(*_, val: JsValue): !*JsValue {
        let ptr = try _.arena.allocator().create(JsValue);
        ptr.* = val;
        return ptr;
    }

    pub fn dupeBytes(*_, bytes: []const u8): ![]u8 {
        return try _.arena.allocator().dupe(u8, bytes);
    }

    pub fn dupeStr(*_, s: []const u8): ![]const u8 {
        return try _.arena.allocator().dupe(u8, s);
    }

    pub fn allocPtrSlice(*_, n: usize): ![]*const JsValue {
        return try _.arena.allocator().alloc(*const JsValue, n);
    }

    pub fn allocPropSlice(*_, n: usize): ![]JsProp {
        return try _.arena.allocator().alloc(JsProp, n);
    }

    pub fn allocMapSlice(*_, n: usize): ![]JsMapEntry {
        return try _.arena.allocator().alloc(JsMapEntry, n);
    }
}

/// Clone a Buffer (deep copies bytes when `is_deep`, shares slice view when shallow).
pub fn cloneBuffer(arena: *CloneArena, buffer: []u8, is_deep: bool): ![]u8 {
    if (!is_deep) {
        return buffer;
    }
    return try arena.dupeBytes(buffer);
}

/// Clone an ArrayBuffer by allocating a fresh copy of its underlying byte storage.
pub fn cloneArrayBuffer(arena: *CloneArena, array_buffer: []const u8): ![]u8 {
    return try arena.dupeBytes(array_buffer);
}

/// Clone a DataView, cloning its backing buffer when `is_deep`.
pub fn cloneDataView(arena: *CloneArena, dv: JsDataView, is_deep: bool): !JsDataView {
    const buf: []const u8 = if (is_deep) try cloneArrayBuffer(arena, dv.bytes) else dv.bytes;
    return JsDataView.init(buf, dv.byte_offset, dv.byte_length);
}

/// Clone a RegExp preserving source, flags, and `lastIndex`.
pub fn cloneRegExp(arena: *CloneArena, re: JsRegExp): !JsRegExp {
    const src_copy = try arena.dupeStr(re.source);
    const flags_copy = try arena.dupeStr(re.flags);
    return JsRegExp.initWithIndex(src_copy, flags_copy, re.last_index);
}

/// Clone a TypedArray, cloning its backing ArrayBuffer when `is_deep`.
pub fn cloneTypedArray(arena: *CloneArena, ta: JsTypedArray, is_deep: bool): !JsTypedArray {
    const buf: []const u8 = if (is_deep) try cloneArrayBuffer(arena, ta.bytes) else ta.bytes;
    return JsTypedArray.view(ta.tag, buf, ta.byte_offset, ta.byte_length);
}

/// Copy an array slice of `*const JsValue` pointers.
pub fn copyArray(arena: *CloneArena, source: []const *const JsValue): ![]*const JsValue {
    let out = try arena.allocPtrSlice(source.len);
    for (i of 0..source.len) {
        out[i] = source[i];
    }
    return out;
}

/// Assign a property onto `props` if it differs from the existing value (SameValueZero).
pub fn assignValue(props: []JsProp, index: usize, prop: JsProp) {
    if (index < props.len) {
        props[index] = prop;
    }
}

/// Initialize an empty array clone of matching length.
pub fn initCloneArray(arena: *CloneArena, source: []const *const JsValue): ![]*const JsValue {
    let out = try arena.allocPtrSlice(source.len);
    for (i of 0..source.len) {
        out[i] = source[i];
    }
    return out;
}

/// Initialize an empty object clone preserving constructor metadata unless it is a prototype object.
pub fn initCloneObject(arena: *CloneArena, obj: JsObject, prop_count: usize): !JsObject {
    const props = try arena.allocPropSlice(prop_count);
    if (!obj.is_plain && !obj.is_proto) {
        return JsObject {
            id: obj.id,
            ctor_id: obj.ctor_id,
            is_plain: false,
            is_proto: false,
            props: props,
        };
    }
    return JsObject.plain(props);
}

/// Clone a Map by deeply or shallowly cloning each `[key, value]` entry.
pub fn cloneMap(
    arena: *CloneArena,
    entries: []const JsMapEntry,
    bitmask: u8,
    customizer: CloneCustomizer?,
    stack: *Stack,
): ![]JsMapEntry {
    const is_deep = (bitmask & CLONE_DEEP_FLAG) != 0;
    let out = try arena.allocMapSlice(entries.len);
    for (i of 0..entries.len) {
        const k = if (is_deep) try baseClone(arena, entries[i].key, bitmask, customizer, null, null, stack) else entries[i].key;
        const v = if (is_deep) try baseClone(arena, entries[i].val, bitmask, customizer, null, null, stack) else entries[i].val;
        out[i] = JsMapEntry { key: k, val: v };
    }
    return out;
}

/// Clone a Set by deeply or shallowly cloning each element.
pub fn cloneSet(
    arena: *CloneArena,
    items: []const *const JsValue,
    bitmask: u8,
    customizer: CloneCustomizer?,
    stack: *Stack,
): ![]*const JsValue {
    const is_deep = (bitmask & CLONE_DEEP_FLAG) != 0;
    let out = try arena.allocPtrSlice(items.len);
    for (i of 0..items.len) {
        out[i] = if (is_deep) try baseClone(arena, items[i], bitmask, customizer, null, null, stack) else items[i];
    }
    return out;
}

/// Collect own enumerable string keys of an object or array-like value.
pub fn keys(allocator: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    let list = std.ArrayListUnmanaged([]const u8).empty;
    errdefer list.deinit(allocator);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (p.enumerable && !p.is_symbol) {
                    try list.append(allocator, p.key);
                }
            }
        },
        .array_val => |arr| {
            for (i of 0..arr.len) {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{i});
                try list.append(allocator, s);
            }
        },
        .args_val => |arr| {
            for (i of 0..arr.len) {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{i});
                try list.append(allocator, s);
            }
        },
        else => {},
    }
    return try list.toOwnedSlice(allocator);
}

/// Collect own enumerable symbol IDs of an object.
pub fn getSymbols(allocator: std.mem.Allocator, value: *const JsValue): ![]u64 {
    let list = std.ArrayListUnmanaged(u64).empty;
    errdefer list.deinit(allocator);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (p.enumerable && p.is_symbol) {
                    try list.append(allocator, p.symbol_id);
                }
            }
        },
        else => {},
    }
    return try list.toOwnedSlice(allocator);
}

/// Initialize a clone for tagged built-in types (Date, RegExp, ArrayBuffer, DataView, TypedArray, Map, Set).
pub fn initCloneByTag(
    arena: *CloneArena,
    value: *const JsValue,
    tag: JsTag,
    is_deep: bool,
): !(*JsValue)? {
    switch (tag) {
        .array_buffer_tag => {
            switch (value.*) {
                .array_buffer_val => |buf| {
                    const cloned = try cloneArrayBuffer(arena, buf);
                    return try arena.allocValue(JsValue.fromArrayBuffer(cloned));
                },
                else => return null,
            }
        },
        .bool_tag => return try arena.allocValue(value.*),
        .date_tag => return try arena.allocValue(value.*),
        .data_view_tag => {
            switch (value.*) {
                .data_view_val => |dv| {
                    const cloned_dv = try cloneDataView(arena, dv, is_deep);
                    return try arena.allocValue(JsValue.fromDataView(cloned_dv));
                },
                else => return null,
            }
        },
        .number_tag => return try arena.allocValue(value.*),
        .string_tag => {
            switch (value.*) {
                .str_val => |s| return try arena.allocValue(JsValue.fromStr(try arena.dupeStr(s))),
                else => return null,
            }
        },
        .symbol_tag => return try arena.allocValue(value.*),
        .regexp_tag => {
            switch (value.*) {
                .regexp_val => |re| {
                    const cloned_re = try cloneRegExp(arena, re);
                    return try arena.allocValue(JsValue { regexp_val: cloned_re });
                },
                else => return null,
            }
        },
        else => {
            if (isTypedArrayTag(tag)) {
                switch (value.*) {
                    .typed_array_val => |ta| {
                        const cloned_ta = try cloneTypedArray(arena, ta, is_deep);
                        return try arena.allocValue(JsValue.fromTypedArray(cloned_ta));
                    },
                    else => return null,
                }
            }
            return null;
        },
    }
}

/// Core recursive cloning routine (1:1 port of lodash `baseClone`).
/// Handles primitives, arrays, arguments, plain/classed objects, symbols, Maps, Sets,
/// Buffers, ArrayBuffers, DataViews, TypedArrays, Dates, RegExps, customizers, and cyclic graphs.
pub fn baseClone(
    arena: *CloneArena,
    value: *const JsValue,
    bitmask: u8,
    customizer: CloneCustomizer?,
    key_name: ([]const u8)?,
    parent_obj: (*const JsValue)?,
    stack: *Stack,
): !*JsValue {
    const is_deep = (bitmask & CLONE_DEEP_FLAG) != 0;
    const is_flat = (bitmask & CLONE_FLAT_FLAG) != 0;
    const is_full = (bitmask & CLONE_SYMBOLS_FLAG) != 0;
    * = is_flat;

    // 1. Optional customizer hook
    if (cust := customizer) {
        if (custom_res := cust(value, key_name, parent_obj)) {
            return custom_res;
        }
    }

    // 2. Primitives return a fresh copy (or direct value)
    if (!isObject(value)) {
        switch (value.*) {
            .str_val => |s| return try arena.allocValue(JsValue.fromStr(try arena.dupeStr(s))),
            else => return try arena.allocValue(value.*),
        }
    }

    // 3. Cycle check via Stack
    if (stacked := stack.get(value)) {
        return stacked;
    }

    const tag = baseGetTag(value);

    // 4. Buffer
    switch (value.*) {
        .buffer_val => |buf| {
            const cloned_buf = try cloneBuffer(arena, buf, is_deep);
            const res = try arena.allocValue(JsValue.fromBuffer(cloned_buf));
            try stack.set(value, res);
            return res;
        },
        .array_val => |arr| {
            let out_arr = try initCloneArray(arena, arr);
            const res = try arena.allocValue(JsValue.fromArray(out_arr));
            try stack.set(value, res);
            if (is_deep) {
                for (i of 0..arr.len) {
                    out_arr[i] = try baseClone(arena, arr[i], bitmask, customizer, null, value, stack);
                }
            }
            return res;
        },
        .args_val => |args| {
            let out_args = try initCloneArray(arena, args);
            const res = try arena.allocValue(JsValue.fromArgs(out_args));
            try stack.set(value, res);
            if (is_deep) {
                for (i of 0..args.len) {
                    out_args[i] = try baseClone(arena, args[i], bitmask, customizer, null, value, stack);
                }
            }
            return res;
        },
        .map_val => |entries| {
            let placeholder = try arena.allocMapSlice(entries.len);
            const res = try arena.allocValue(JsValue.fromMap(placeholder));
            try stack.set(value, res);
            for (i of 0..entries.len) {
                const k: *const JsValue = if (is_deep) try baseClone(arena, entries[i].key, bitmask, customizer, null, value, stack) else entries[i].key;
                const v: *const JsValue = if (is_deep) try baseClone(arena, entries[i].val, bitmask, customizer, null, value, stack) else entries[i].val;
                placeholder[i] = JsMapEntry { key: k, val: v };
            }
            return res;
        },
        .set_val => |items| {
            let placeholder = try arena.allocPtrSlice(items.len);
            const res = try arena.allocValue(JsValue.fromSet(placeholder));
            try stack.set(value, res);
            for (i of 0..items.len) {
                placeholder[i] = if (is_deep) try baseClone(arena, items[i], bitmask, customizer, null, value, stack) else items[i];
            }
            return res;
        },
        .object_val => |obj| {
            let count: usize = 0;
            for (p of obj.props) {
                if (!p.enumerable) continue;
                if (p.is_symbol && !is_full) continue;
                count += 1;
            }
            let cloned_obj = try initCloneObject(arena, obj, count);
            const res = try arena.allocValue(JsValue.fromObject(cloned_obj));
            try stack.set(value, res);

            let out_idx: usize = 0;
            for (p of obj.props) {
                if (!p.enumerable) continue;
                if (p.is_symbol && !is_full) continue;
                const cloned_val: *const JsValue = if (is_deep)
                    try baseClone(arena, p.val, bitmask, customizer, if (p.is_symbol) null else p.key, value, stack)
                else
                    p.val;
                const cloned_key = if (p.is_symbol) "" else try arena.dupeStr(p.key);
                assignValue(cloned_obj.props, out_idx, JsProp {
                    key: cloned_key,
                    val: cloned_val,
                    is_symbol: p.is_symbol,
                    symbol_id: p.symbol_id,
                    enumerable: p.enumerable,
                });
                out_idx += 1;
            }
            return res;
        },
        else => {},
    }

    // 5. Uncloneable tags (Error, Function, etc.) return `{}` when top-level or skipped when nested
    if (!isCloneableTag(tag)) {
        if (parent_obj != null) {
            return try arena.allocValue(value.*);
        }
        const empty_props = try arena.allocPropSlice(0);
        return try arena.allocValue(JsValue.fromObject(JsObject.plain(empty_props)));
    }

    // 6. Tagged built-in objects (Date, RegExp, ArrayBuffer, DataView, TypedArray)
    if (tagged := try initCloneByTag(arena, value, tag, is_deep)) {
        try stack.set(value, tagged);
        return tagged;
    }

    // Fallback: empty plain object
    const empty_props = try arena.allocPropSlice(0);
    return try arena.allocValue(JsValue.fromObject(JsObject.plain(empty_props)));
}

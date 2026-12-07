// Source: npm/dset@3.1.4 (https://github.com/lukeed/dset, MIT) | Upstream LOC: 35 -> CP LOC: 362 (1034.3%)
const std = @import("std");

/// Dynamic value tree used by `dset` and `dsetMerge` to represent arbitrary
/// nested JavaScript-style objects, arrays, and primitives.
pub const Value = union(enum) {
    null_val,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: []u8,
    array_val: std.ArrayListUnmanaged(Value),
    object_val: std.StringArrayHashMapUnmanaged(Value),

    /// Create an empty object value.
    pub static fn initObject(): Value {
        return Value { .object_val = .{} };
    }

    /// Create an empty array value.
    pub static fn initArray(): Value {
        return Value { .array_val = .{} };
    }

    /// Create an owned string value by duplicating `s`.
    pub static fn initString(alloc: std.mem.Allocator, s: []const u8): !Value {
        const dup = try alloc.dupe(u8, s);
        return Value { .str_val = dup };
    }

    /// Create an integer value.
    pub static fn initInt(n: i64): Value {
        return Value { .int_val = n };
    }

    /// Create a float value.
    pub static fn initFloat(f: f64): Value {
        return Value { .float_val = f };
    }

    /// Create a boolean value.
    pub static fn initBool(b: bool): Value {
        return Value { .bool_val = b };
    }

    /// Create a null value.
    pub static fn initNull(): Value {
        return Value.null_val;
    }

    /// Return `true` if this value is an object or an array (container type).
    pub fn isContainer(): bool {
        return switch (_) {
            .object_val, .array_val => true,
            else => false,
        };
    }

    /// Deep-clone a `Value` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Value {
        return switch (_) {
            .null_val => Value.null_val,
            .bool_val => |b| Value { .bool_val = b },
            .int_val => |n| Value { .int_val = n },
            .float_val => |f| Value { .float_val = f },
            .str_val => |s| Value { .str_val = try alloc.dupe(u8, s) },
            .array_val => |arr| blk: {
                let out: std.ArrayListUnmanaged(Value) = .{};
                errdefer {
                    let j: usize = 0;
                    while (j < out.items.len) {
                        out.items[j].deinit(alloc);
                        j += 1;
                    }
                    out.deinit(alloc);
                }
                for (item of arr.items) {
                    try out.append(alloc, try item.clone(alloc));
                }
                break :blk Value { .array_val = out };
            },
            .object_val => |obj| blk: {
                let out: std.StringArrayHashMapUnmanaged(Value) = .{};
                errdefer {
                    let it = out.iterator();
                    while (entry := it.next()) {
                        alloc.free(entry.key_ptr.*);
                        entry.value_ptr.deinit(alloc);
                    }
                    out.deinit(alloc);
                }
                let it = obj.iterator();
                while (entry := it.next()) {
                    const k_dup = try alloc.dupe(u8, entry.key_ptr.*);
                    errdefer alloc.free(k_dup);
                    const v_dup = try entry.value_ptr.clone(alloc);
                    try out.put(alloc, k_dup, v_dup);
                }
                break :blk Value { .object_val = out };
            },
        };
    }

    /// Recursively free all memory owned by this `Value`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .str_val => |s| alloc.free(s),
            .array_val => |*arr| {
                let j: usize = 0;
                while (j < arr.items.len) {
                    arr.items[j].deinit(alloc);
                    j += 1;
                }
                arr.deinit(alloc);
            },
            .object_val => |*obj| {
                let it = obj.iterator();
                while (entry := it.next()) {
                    alloc.free(entry.key_ptr.*);
                    entry.value_ptr.deinit(alloc);
                }
                obj.deinit(alloc);
            },
            else => {},
        }
        _.* = Value.null_val;
    }

    /// Look up a key on an object value.
    pub fn get(key: []const u8): (*const Value)? {
        switch (_) {
            .object_val => |*obj| {
                return obj.getPtr(key);
            },
            else => return null,
        }
    }

    /// Look up an element on an array value by index.
    pub fn at(idx: usize): (*const Value)? {
        switch (_) {
            .array_val => |*arr| {
                if (idx < arr.items.len) return &arr.items[idx];
                return null;
            },
            else => return null,
        }
    }
};

/// Return `true` if `k` is a forbidden prototype-pollution key
/// (`"__proto__"`, `"constructor"`, or `"prototype"`).
pub fn isUnsafeKey(k: []const u8): bool {
    return std.mem.eql(u8, k, "__proto__") ||
        std.mem.eql(u8, k, "constructor") ||
        std.mem.eql(u8, k, "prototype");
}

/// Mirror upstream JS check `keys[i]*0 !== 0 || !!~(''+keys[i]).indexOf('.')`:
/// returns `true` when `key` represents a non-negative integer array index (no dot).
pub fn isArrayIndexKey(key: []const u8): bool {
    if (key.len == 0) return false;
    for (c of key) {
        if (c == '.') return false;
        if (c < '0' || c > '9') return false;
    }
    return true;
}

/// Parse a non-negative integer array index from `key`, or `null` if invalid.
fn parseArrayIndex(key: []const u8): usize? {
    if (!isArrayIndexKey(key)) return null;
    return std.fmt.parseInt(usize, key, 10) catch null;
}

/// Split a dot-delimited path string into an array of slices.
fn splitPath(alloc: std.mem.Allocator, path: []const u8): ![][]const u8 {
    let list: std.ArrayListUnmanaged([]const u8) = .{};
    errdefer list.deinit(alloc);
    let it = std.mem.splitScalar(u8, path, '.');
    while (part := it.next()) {
        try list.append(alloc, part);
    }
    return try list.toOwnedSlice(alloc);
}

/// Deeply merge `b` into `a` (mirrors `dset/merge`'s `merge(a, b)`).
/// Takes ownership of `a` and `b` and returns the merged `Value`.
pub fn merge(alloc: std.mem.Allocator, a_in: Value, b_in: Value): !Value {
    let a_ptr: *Value = unsafe { @constCast(&a_in) };
    let b_ptr: *Value = unsafe { @constCast(&b_in) };
    let a = a_ptr.*;
    let b = b_ptr.*;

    if (a == .array_val && b == .array_val) {
        let k: usize = 0;
        while (k < b.array_val.items.len) {
            const b_item = b.array_val.items[k];
            b.array_val.items[k] = Value.null_val;
            if (k < a.array_val.items.len) {
                const a_item = a.array_val.items[k];
                a.array_val.items[k] = Value.null_val;
                a.array_val.items[k] = try merge(alloc, a_item, b_item);
            } else {
                try a.array_val.append(alloc, b_item);
            }
            k += 1;
        }
        b.deinit(alloc);
        return a;
    }

    if (a == .object_val && b == .object_val) {
        let it = b.object_val.iterator();
        while (entry := it.next()) {
            const k = entry.key_ptr.*;
            if (isUnsafeKey(k)) break;
            const b_val = entry.value_ptr.*;
            entry.value_ptr.* = Value.null_val;

            if (existing := a.object_val.getPtr(k)) {
                const old_val = existing.*;
                existing.* = Value.null_val;
                existing.* = try merge(alloc, old_val, b_val);
            } else {
                const k_dup = try alloc.dupe(u8, k);
                errdefer alloc.free(k_dup);
                try a.object_val.put(alloc, k_dup, b_val);
            }
        }
        b.deinit(alloc);
        return a;
    }

    a.deinit(alloc);
    return b;
}

/// Internal setter shared by `dset` and `dsetMerge`.
fn dsetInternal(
    alloc: std.mem.Allocator,
    obj: *Value,
    keys: []const []const u8,
    val: Value,
    do_merge: bool,
): !void {
    let owned_val = val;
    let t: *Value = obj;
    let i: usize = 0;
    const l = keys.len;

    while (i < l) {
        const k = keys[i];
        i += 1;

        if (isUnsafeKey(k)) {
            owned_val.deinit(alloc);
            break;
        }

        const is_last = (i == l);

        switch (t.*) {
            .array_val => |*arr| {
                const maybe_idx = parseArrayIndex(k);
                if (maybe_idx == null) {
                    owned_val.deinit(alloc);
                    break;
                }
                const idx = maybe_idx.?;
                while (arr.items.len <= idx) {
                    try arr.append(alloc, Value.null_val);
                }
                if (is_last) {
                    if (do_merge) {
                        const prev = arr.items[idx];
                        arr.items[idx] = Value.null_val;
                        arr.items[idx] = try merge(alloc, prev, owned_val);
                    } else {
                        arr.items[idx].deinit(alloc);
                        arr.items[idx] = owned_val;
                    }
                    return;
                }
                if (!arr.items[idx].isContainer()) {
                    arr.items[idx].deinit(alloc);
                    const next_k = keys[i];
                    arr.items[idx] = if (isArrayIndexKey(next_k)) Value.initArray() else Value.initObject();
                }
                t = &arr.items[idx];
            },
            .object_val => |*map| {
                if (is_last) {
                    if (existing := map.getPtr(k)) {
                        if (do_merge) {
                            const prev = existing.*;
                            existing.* = Value.null_val;
                            existing.* = try merge(alloc, prev, owned_val);
                        } else {
                            existing.deinit(alloc);
                            existing.* = owned_val;
                        }
                    } else {
                        const k_dup = try alloc.dupe(u8, k);
                        errdefer alloc.free(k_dup);
                        try map.put(alloc, k_dup, owned_val);
                    }
                    return;
                }
                if (existing := map.getPtr(k)) {
                    if (!existing.isContainer()) {
                        existing.deinit(alloc);
                        const next_k = keys[i];
                        existing.* = if (isArrayIndexKey(next_k)) Value.initArray() else Value.initObject();
                    }
                    t = existing;
                } else {
                    const next_k = keys[i];
                    const container = if (isArrayIndexKey(next_k)) Value.initArray() else Value.initObject();
                    const k_dup = try alloc.dupe(u8, k);
                    errdefer alloc.free(k_dup);
                    try map.put(alloc, k_dup, container);
                    t = map.getPtr(k).?;
                }
            },
            else => {
                owned_val.deinit(alloc);
                break;
            },
        }
    }
}

/// Safely write a deep value into `obj` along a dot-delimited path string (e.g. `"a.b.0.c"`).
/// Mirrors `dset(obj, "a.b.c", val)`.
pub fn dset(alloc: std.mem.Allocator, obj: *Value, path: []const u8, val: Value): !void {
    const keys = try splitPath(alloc, path);
    defer alloc.free(keys);
    try dsetInternal(alloc, obj, keys, val, false);
}

/// Safely write a deep value into `obj` along an explicit slice of key segments.
/// Mirrors `dset(obj, ["a", "b", "c"], val)`.
pub fn dsetKeys(alloc: std.mem.Allocator, obj: *Value, keys: []const []const u8, val: Value): !void {
    try dsetInternal(alloc, obj, keys, val, false);
}

/// Safely write and deeply merge a value into `obj` along a dot-delimited path string.
/// Mirrors `import { dset } from "dset/merge"`.
pub fn dsetMerge(alloc: std.mem.Allocator, obj: *Value, path: []const u8, val: Value): !void {
    const keys = try splitPath(alloc, path);
    defer alloc.free(keys);
    try dsetInternal(alloc, obj, keys, val, true);
}

/// Safely write and deeply merge a value into `obj` along an explicit slice of key segments.
/// Mirrors `import { dset } from "dset/merge"` with array keys.
pub fn dsetMergeKeys(alloc: std.mem.Allocator, obj: *Value, keys: []const []const u8, val: Value): !void {
    try dsetInternal(alloc, obj, keys, val, true);
}

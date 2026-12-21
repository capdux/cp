// Source: npm/sort-keys@6.0.1 (https://github.com/sindresorhus/sort-keys, MIT) | Upstream LOC: 177 -> CP LOC: 202 (114.1%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";

pub const SortKeysError = error{
    InvalidInput,
    OutOfMemory,
};

pub struct KeyContext {
    key: string;
    value: std.json.Value;
    path: []const string;
    depth: i32;
}

pub type CompareFn = *const fn (a: string, b: string) i32;
pub type DeepPredicateFn = *const fn (ctx: KeyContext) bool;
pub type IgnorePredicateFn = *const fn (ctx: KeyContext) bool;

pub struct Options {
    deep: bool = false;
    deepFn: DeepPredicateFn? = null;
    compare: CompareFn? = null;
    ignoreKeys: []const string = &.{};
    ignoreKeysFn: IgnorePredicateFn? = null;
}

fn shouldIgnoreKey(options: Options, ctx: KeyContext): bool {
    if (pred := options.ignoreKeysFn) {
        return pred(ctx);
    }
    for (k of options.ignoreKeys) {
        if (strEq(k, ctx.key)) return true;
    }
    return false;
}

fn shouldProcessDeep(options: Options, ctx: KeyContext): bool {
    if (pred := options.deepFn) {
        return pred(ctx);
    }
    return options.deep;
}

fn cloneValue(allocator: std.mem.Allocator, value: std.json.Value): SortKeysError!std.json.Value {
    switch (value) {
        .null => return std.json.Value.null,
        .bool => |b| return std.json.Value{ .bool = b },
        .integer => |n| return std.json.Value{ .integer = n },
        .float => |f| return std.json.Value{ .float = f },
        .number_string => |s| return std.json.Value{ .number_string = try unsafe { allocator.dupe(u8, s) } },
        .string => |s| return std.json.Value{ .string = try unsafe { allocator.dupe(u8, s) } },
        .array => |arr| {
            let out = std.json.Array.init(allocator);
            errdefer out.deinit();
            for (item of arr.items) {
                try out.append(try cloneValue(allocator, item));
            }
            return std.json.Value{ .array = out };
        },
        .object => |obj| {
            let out = std.json.ObjectMap.empty;
            errdefer out.deinit(allocator);
            let it = obj.iterator();
            while (entry := it.next()) {
                const k = try unsafe { allocator.dupe(u8, entry.key_ptr.*) };
                const v = try cloneValue(allocator, entry.value_ptr.*);
                try out.put(allocator, k, v);
            }
            return std.json.Value{ .object = out };
        },
    }
}

fn buildPath(allocator: std.mem.Allocator, parent_path: []const string, key: string): SortKeysError![]string {
    let next = try unsafe { allocator.alloc(string, parent_path.len + 1) };
    for (i of 0..parent_path.len) {
        next[i] = parent_path[i];
    }
    next[parent_path.len] = key;
    return next;
}

const KeySortCtx = struct {
    cmp: CompareFn?,

    pub static fn lessThan(ctx: KeySortCtx, a: string, b: string): bool {
        if (f := ctx.cmp) {
            return f(a, b) < 0;
        }
        return std.mem.order(u8, a, b) == .lt;
    }
};

fn deepSortArray(
    allocator: std.mem.Allocator,
    arr: std.json.Array,
    current_path: []const string,
    current_depth: i32,
    options: Options,
): SortKeysError!std.json.Value {
    let result = std.json.Array.init(allocator);
    errdefer result.deinit();

    for (index of 0..arr.items.len) {
        const item = arr.items[index];
        let idx_buf: [32]u8 = undefined;
        const idx_key = std.fmt.bufPrint(&idx_buf, "{d}", .{index}) catch "0";
        const item_path = try buildPath(allocator, current_path, idx_key);
        defer { unsafe { allocator.free(item_path); } }
        const ctx_depth = current_depth + 1;
        const ctx = KeyContext{
            key: idx_key,
            value: item,
            path: item_path,
            depth: ctx_depth,
        };

        if (item == .array) {
            if (shouldProcessDeep(options, ctx)) {
                try result.append(try deepSortArray(allocator, item.array, item_path, ctx_depth, options));
            } else {
                try result.append(try cloneValue(allocator, item));
            }
        } else if (item == .object) {
            if (shouldProcessDeep(options, ctx)) {
                try result.append(try sortObject(allocator, item.object, item_path, ctx_depth + 1, options));
            } else {
                try result.append(try cloneValue(allocator, item));
            }
        } else {
            try result.append(try cloneValue(allocator, item));
        }
    }
    return std.json.Value{ .array = result };
}

fn sortObject(
    allocator: std.mem.Allocator,
    obj: std.json.ObjectMap,
    current_path: []const string,
    current_depth: i32,
    options: Options,
): SortKeysError!std.json.Value {
    let ignored_keys = ManagedVec<string>.init(allocator);
    let keys_to_sort = ManagedVec<string>.init(allocator);

    let it = obj.iterator();
    while (entry := it.next()) {
        const key = entry.key_ptr.*;
        const value = entry.value_ptr.*;
        const key_path = try buildPath(allocator, current_path, key);
        defer { unsafe { allocator.free(key_path); } }
        const ctx = KeyContext{ key: key, value: value, path: key_path, depth: current_depth };
        if (shouldIgnoreKey(options, ctx)) {
            try ignored_keys.push(key);
        } else {
            try keys_to_sort.push(key);
        }
    }

    const sort_ctx = KeySortCtx{ cmp: options.compare };
    std.mem.sort(string, keys_to_sort.items, sort_ctx, KeySortCtx.lessThan);

    let result = std.json.ObjectMap.empty;
    errdefer result.deinit(allocator);

    const groups: [2][]const string = [ignored_keys.items, keys_to_sort.items];
    for (group of groups) {
        for (key of group) {
            const value = obj.get(key).?;
            const key_path = try buildPath(allocator, current_path, key);
            defer { unsafe { allocator.free(key_path); } }
            const ctx = KeyContext{ key: key, value: value, path: key_path, depth: current_depth };

            let new_val: std.json.Value = undefined;
            if (shouldProcessDeep(options, ctx) && value == .array) {
                new_val = try deepSortArray(allocator, value.array, key_path, current_depth, options);
            } else if (shouldProcessDeep(options, ctx) && value == .object) {
                new_val = try sortObject(allocator, value.object, key_path, current_depth + 1, options);
            } else {
                new_val = try cloneValue(allocator, value);
            }
            try result.put(allocator, try unsafe { allocator.dupe(u8, key) }, new_val);
        }
    }
    return std.json.Value{ .object = result };
}

pub fn sortKeys(allocator: std.mem.Allocator, value: std.json.Value, options: Options): SortKeysError!std.json.Value {
    const empty_path: [0]string = [];
    if (value == .array) {
        return try deepSortArray(allocator, value.array, &empty_path, -1, options);
    }
    if (value == .object) {
        return try sortObject(allocator, value.object, &empty_path, 0, options);
    }
    return SortKeysError.InvalidInput;
}

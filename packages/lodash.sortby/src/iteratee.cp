// lodash.sortby path resolution, string conversion, flattening, and iteratee dispatch
const std = @import("std");
import {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    JsValue,
    JsObject,
    isObject,
    isArrayLike,
    isIndex,
    isSymbol,
    isStrictComparable,
    eq,
} from "./types.cp";
import { baseIsEqualRoot, matchesObject, matchesStrictComparable } from "./compare.cp";

/// Convert a `JsValue` to its JavaScript string representation (`baseToString` / `toString`).
pub fn baseToString(alloc: std.mem.Allocator, value: *const JsValue): ![]u8 {
    switch (value.*) {
        .str_val => |s| return try alloc.dupe(u8, s),
        .undefined_val => return try alloc.dupe(u8, "undefined"),
        .null_val => return try alloc.dupe(u8, "null"),
        .bool_val => |b| return try alloc.dupe(u8, if (b) "true" else "false"),
        .int_val => |i| return try std.fmt.allocPrint(alloc, "{d}", .{i}),
        .num_val => |n| {
            if (std.math.isNan(n)) return try alloc.dupe(u8, "NaN");
            if (std.math.isInf(n)) {
                return try alloc.dupe(u8, if (n < 0) "-Infinity" else "Infinity");
            }
            if (n == 0.0) {
                return try alloc.dupe(u8, if (std.math.signbit(n)) "-0" else "0");
            }
            const trunc = @trunc(n);
            if (trunc == n && n >= -9007199254740991.0 && n <= 9007199254740991.0) {
                const as_i: i64 = @intFromFloat(n);
                return try std.fmt.allocPrint(alloc, "{d}", .{as_i});
            }
            return try std.fmt.allocPrint(alloc, "{d}", .{n});
        },
        .sym_val => |id| return try std.fmt.allocPrint(alloc, "Symbol({d})", .{id}),
        .array_val => |arr| {
            let out = std.ArrayListUnmanaged(u8).empty;
            errdefer out.deinit(alloc);
            for (i of 0..arr.len) {
                if (i > 0) try out.append(alloc, ',');
                if (!arr[i].isNull() && !arr[i].isUndefined()) {
                    const part = try baseToString(alloc, arr[i]);
                    defer alloc.free(part);
                    try out.appendSlice(alloc, part);
                }
            }
            return try out.toOwnedSlice(alloc);
        },
        else => return try alloc.dupe(u8, "[object Object]"),
    }
}

/// Public `_.toString(value)` — returns `""` for `null` and `undefined`.
pub fn toString(alloc: std.mem.Allocator, value: *const JsValue): ![]u8 {
    if (value.isNull() || value.isUndefined()) {
        return try alloc.dupe(u8, "");
    }
    return try baseToString(alloc, value);
}

/// Convert a `JsValue` to a property key string (`toKey`), preserving `-0`.
pub fn toKey(alloc: std.mem.Allocator, value: *const JsValue): ![]u8 {
    switch (value.*) {
        .str_val => |s| return try alloc.dupe(u8, s),
        .sym_val => |id| return try std.fmt.allocPrint(alloc, "Symbol({d})", .{id}),
        else => return try baseToString(alloc, value),
    }
}

/// Return true if `path` is a direct property key rather than a dotted/bracketed path (`isKey`).
pub fn isKey(path: []const u8, object: (*const JsValue)?): bool {
    if (obj := object) {
        switch (obj.*) {
            .object_val => |o| {
                if (o.findProp(path) != null) return true;
            },
            else => {},
        }
    }
    for (ch of path) {
        if (ch == '.' || ch == '[') return false;
    }
    return true;
}

/// Parse a lodash property path string like `"a.b[0]['c.d']"` into path segments (`stringToPath`).
pub fn stringToPath(alloc: std.mem.Allocator, path: []const u8): ![][]const u8 {
    let parts = std.ArrayListUnmanaged([]const u8).empty;
    errdefer parts.deinit(alloc);
    if (path.len == 0) return try parts.toOwnedSlice(alloc);

    if (path[0] == '.') {
        try parts.append(alloc, try alloc.dupe(u8, ""));
    }

    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '.') {
            i += 1;
            continue;
        }
        if (path[i] == '[') {
            i += 1;
            if (i < path.len && (path[i] == '\'' || path[i] == '"')) {
                const quote = path[i];
                i += 1;
                let seg = std.ArrayListUnmanaged(u8).empty;
                errdefer seg.deinit(alloc);
                while (i < path.len && path[i] != quote) : (i += 1) {
                    if (path[i] == '\\' && i + 1 < path.len) {
                        i += 1;
                    }
                    try seg.append(alloc, path[i]);
                }
                if (i < path.len && path[i] == quote) i += 1;
                if (i < path.len && path[i] == ']') i += 1;
                try parts.append(alloc, try seg.toOwnedSlice(alloc));
            } else {
                const start = i;
                while (i < path.len && path[i] != ']') : (i += 1) {}
                try parts.append(alloc, try alloc.dupe(u8, path[start..i]));
                if (i < path.len && path[i] == ']') i += 1;
            }
        } else {
            const start = i;
            while (i < path.len && path[i] != '.' && path[i] != '[') : (i += 1) {}
            try parts.append(alloc, try alloc.dupe(u8, path[start..i]));
        }
    }
    return try parts.toOwnedSlice(alloc);
}

/// Cast a property path string into a segment slice (`castPath`).
pub fn castPath(alloc: std.mem.Allocator, path: []const u8, object: (*const JsValue)?): ![][]const u8 {
    if (isKey(path, object)) {
        let one = try alloc.alloc([]const u8, 1);
        one[0] = try alloc.dupe(u8, path);
        return one;
    }
    return try stringToPath(alloc, path);
}

/// Look up a single property segment on a `JsValue` (supports `.length` on strings/arrays and integer index on arrays).
pub fn getSingleProp(value: *const JsValue, seg: []const u8, length_buf: *JsValue): (*const JsValue)? {
    switch (value.*) {
        .object_val => |obj| {
            if (p := obj.findProp(seg)) return p.val;
            return null;
        },
        .array_val => |arr| {
            if (std.mem.eql(u8, seg, "length")) {
                length_buf.* = JsValue.fromInt(@intCast(arr.len));
                return length_buf;
            }
            const idx = std.fmt.parseInt(usize, seg, 10) catch return null;
            if (idx < arr.len) return arr[idx];
            return null;
        },
        .args_val => |arr| {
            if (std.mem.eql(u8, seg, "length")) {
                length_buf.* = JsValue.fromInt(@intCast(arr.len));
                return length_buf;
            }
            const idx = std.fmt.parseInt(usize, seg, 10) catch return null;
            if (idx < arr.len) return arr[idx];
            return null;
        },
        .str_val => |s| {
            if (std.mem.eql(u8, seg, "length")) {
                length_buf.* = JsValue.fromInt(@intCast(s.len));
                return length_buf;
            }
            return null;
        },
        else => return null,
    }
}

/// Resolve a property path against `object` (`baseGet`).
pub fn baseGet(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    path: []const u8,
    length_buf: *JsValue,
): !(*const JsValue)? {
    const segs = try castPath(alloc, path, object);
    defer {
        for (s of segs) alloc.free(s);
        alloc.free(segs);
    }
    if (segs.len == 0) return null;
    let cur: *const JsValue = object;
    for (seg of segs) {
        cur = getSingleProp(cur, seg, length_buf) orelse return null;
    }
    return cur;
}

/// Public `_.get(object, path, defaultValue)`.
pub fn get(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    path: []const u8,
    default_val: *const JsValue,
    length_buf: *JsValue,
): !*const JsValue {
    if (found := try baseGet(alloc, object, path, length_buf)) {
        if (!found.isUndefined()) return found;
    }
    return default_val;
}

/// Check whether `object` directly has `key` (`baseHasIn`).
pub fn baseHasIn(object: *const JsValue, key: []const u8): bool {
    let dummy = JsValue.undef();
    return getSingleProp(object, key, &dummy) != null;
}

pub type HasKeyFn = fn(*const JsValue, []const u8): bool;

/// Check whether `path` exists on `object` using `has_func` (`hasPath`).
pub fn hasPath(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    path: []const u8,
    has_func: HasKeyFn,
): !bool {
    const segs = try castPath(alloc, path, object);
    defer {
        for (s of segs) alloc.free(s);
        alloc.free(segs);
    }
    if (segs.len == 0) return false;
    let cur: *const JsValue = object;
    let len_buf = JsValue.undef();
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        const key = segs[i];
        const ok = has_func(cur, key);
        if (!ok) {
            return false;
        }
        if (i + 1 < segs.len) {
            cur = getSingleProp(cur, key, &len_buf) orelse return false;
        }
    }
    return true;
}

/// Check whether `object` has a property at `path` (`hasIn`).
pub fn hasIn(alloc: std.mem.Allocator, object: *const JsValue, path: []const u8): !bool {
    return try hasPath(alloc, object, path, baseHasIn);
}

/// Return true if any element of `array` satisfies `predicate` (`arraySome`).
pub type ValuePredicateFn = fn(*const JsValue, usize): bool;

pub fn arraySome(items: []const *const JsValue, predicate: ValuePredicateFn): bool {
    for (i of 0..items.len) {
        if (predicate(items[i], i)) return true;
    }
    return false;
}

/// Append all elements of `values` onto `out` (`arrayPush`).
pub fn arrayPush(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(*const JsValue),
    values: []const *const JsValue,
): !void {
    try out.appendSlice(alloc, values);
}

/// Check if `value` is a flattenable `arguments` object or array (`isFlattenable`).
pub fn isFlattenable(value: *const JsValue): bool {
    switch (value.*) {
        .array_val, .args_val => return true,
        else => return false,
    }
}

/// The base implementation of `_.flatten` with support for restricting flattening (`baseFlatten`).
pub fn baseFlatten(
    alloc: std.mem.Allocator,
    items: []const *const JsValue,
    depth: usize,
    is_strict: bool,
    result: *std.ArrayListUnmanaged(*const JsValue),
): !void {
    for (item of items) {
        if (depth > 0 && isFlattenable(item)) {
            switch (item.*) {
                .array_val => |arr| {
                    if (depth > 1) {
                        try baseFlatten(alloc, arr, depth - 1, is_strict, result);
                    } else {
                        try arrayPush(alloc, result, arr);
                    }
                },
                .args_val => |arr| {
                    if (depth > 1) {
                        try baseFlatten(alloc, arr, depth - 1, is_strict, result);
                    } else {
                        try arrayPush(alloc, result, arr);
                    }
                },
                else => {},
            }
        } else if (!is_strict) {
            try result.append(alloc, item);
        }
    }
}

fn arrayLikeLength(value: *const JsValue): usize {
    return switch (value.*) {
        .array_val => |arr| arr.len,
        .args_val => |arr| arr.len,
        .str_val => |s| s.len,
        .buffer_val => |b| b.len,
        else => 0,
    };
}

/// Checks if the given arguments are from an iteratee call (`isIterateeCall`).
pub fn isIterateeCall(
    alloc: std.mem.Allocator,
    value: *const JsValue,
    index: *const JsValue,
    object: *const JsValue,
): !bool {
    if (!isObject(object)) return false;
    let matched = false;
    switch (index.*) {
        .int_val => |iv| {
            if (iv >= 0 && isArrayLike(object)) {
                const len = arrayLikeLength(object);
                const idx_u: usize = @intCast(iv);
                if (idx_u < len) {
                    matched = true;
                }
            }
        },
        .num_val => |nv| {
            if (!std.math.isNan(nv) && nv >= 0.0 && @trunc(nv) == nv && isArrayLike(object)) {
                const len = arrayLikeLength(object);
                const idx_u: usize = @intFromFloat(nv);
                if (idx_u < len) {
                    matched = true;
                }
            }
        },
        .str_val => |sk| {
            if (isArrayLike(object) && isIndex(sk, arrayLikeLength(object))) {
                matched = true;
            } else if (baseHasIn(object, sk)) {
                matched = true;
            }
        },
        else => return false,
    }
    if (!matched) return false;
    const key = try toKey(alloc, index);
    defer alloc.free(key);
    let len_buf = JsValue.undef();
    if (prop_val := getSingleProp(object, key, &len_buf)) {
        return eq(prop_val, value);
    }
    return false;
}

/// Collect own enumerable string keys of an object or array-like value (`arrayLikeKeys` / `baseKeys` / `keys`).
pub fn arrayLikeKeys(alloc: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .array_val => |arr| {
            for (i of 0..arr.len) {
                try out.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{i}));
            }
        },
        .args_val => |arr| {
            for (i of 0..arr.len) {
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
        else => {},
    }
    return try out.toOwnedSlice(alloc);
}

pub fn baseKeys(alloc: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);
    switch (value.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (p.enumerable && !p.is_symbol) {
                    try out.append(alloc, try alloc.dupe(u8, p.key));
                }
            }
        },
        else => {},
    }
    return try out.toOwnedSlice(alloc);
}

pub fn keys(alloc: std.mem.Allocator, value: *const JsValue): ![][]const u8 {
    switch (value.*) {
        .array_val, .args_val, .str_val, .buffer_val => return try arrayLikeKeys(alloc, value),
        else => return try baseKeys(alloc, value),
    }
}

pub type EachCallbackFn = fn(*const JsValue, []const u8, *anyopaque): bool;

/// Iterate own enumerable properties of `object` (`baseForOwn`).
pub fn baseForOwn(object: *const JsValue, cb: EachCallbackFn, ctx: *anyopaque) {
    switch (object.*) {
        .object_val => |obj| {
            for (p of obj.props) {
                if (!p.enumerable || p.is_symbol) continue;
                if (!cb(p.val, p.key, ctx)) break;
            }
        },
        else => {},
    }
}

/// Iterate own enumerable properties of `object` in reverse (`baseForOwnRight`).
pub fn baseForOwnRight(object: *const JsValue, cb: EachCallbackFn, ctx: *anyopaque) {
    switch (object.*) {
        .object_val => |obj| {
            let i = obj.props.len;
            while (i > 0) {
                i -= 1;
                const p = obj.props[i];
                if (!p.enumerable || p.is_symbol) continue;
                if (!cb(p.val, p.key, ctx)) break;
            }
        },
        else => {},
    }
}

/// Iterate a collection (array, arguments, object, set, map) invoking `cb` (`baseEach`).
pub fn baseEach(collection: *const JsValue, cb: EachCallbackFn, ctx: *anyopaque) {
    switch (collection.*) {
        .array_val => |arr| {
            for (item of arr) {
                if (!cb(item, "", ctx)) break;
            }
        },
        .args_val => |arr| {
            for (item of arr) {
                if (!cb(item, "", ctx)) break;
            }
        },
        .object_val => baseForOwn(collection, cb, ctx),
        .set_val => |items| {
            for (item of items) {
                if (!cb(item, "", ctx)) break;
            }
        },
        .map_val => |entries| {
            for (e of entries) {
                if (!cb(e.val, "", ctx)) break;
            }
        },
        else => {},
    }
}

/// Evaluate `baseMatchesProperty(path, srcValue)` against `object`.
pub fn matchesProperty(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    path: []const u8,
    src_val: *const JsValue,
): !bool {
    if (isKey(path, object) && isStrictComparable(src_val)) {
        return matchesStrictComparable(object, path, src_val);
    }
    let len_buf = JsValue.undef();
    const obj_val_opt = try baseGet(alloc, object, path, &len_buf);
    if (obj_val := obj_val_opt) {
        return try baseIsEqualRoot(alloc, src_val, obj_val, COMPARE_PARTIAL_FLAG | COMPARE_UNORDERED_FLAG);
    }
    if (src_val.isUndefined()) {
        return try hasIn(alloc, object, path);
    }
    return false;
}

pub type SortKeyFn = fn(std.mem.Allocator, *const JsValue): !JsValue;

pub struct MatchesPropSpec {
    pub path: []const u8,
    pub val: *const JsValue,
}

/// Unified lodash `baseIteratee` representation for `_.sortBy` / `_.orderBy`:
/// 1. `.identity` (default — sorts by value itself)
/// 2. `.func` (custom callback computing a `JsValue` sort criterion)
/// 3. `.property` (property name or deep path, e.g. `"age"`, `"user.name"`, `"a[0].b"`, `"length"`)
/// 4. `.matches_property` (`[path, srcValue]` -> boolean criterion)
/// 5. `.matches` (partial object matcher -> boolean criterion)
pub union(enum) SortIteratee {
    identity: void,
    func: SortKeyFn,
    property: []const u8,
    matches_property: MatchesPropSpec,
    matches: *const JsValue,

    pub static fn id(): SortIteratee { return .identity; }
    pub static fn fromFn(f: SortKeyFn): SortIteratee { return SortIteratee { func: f }; }
    pub static fn fromProp(path: []const u8): SortIteratee { return SortIteratee { property: path }; }
    pub static fn fromMatchesProp(path: []const u8, val: *const JsValue): SortIteratee {
        return SortIteratee { matches_property: MatchesPropSpec { path: path, val: val } };
    }
    pub static fn fromMatches(src: *const JsValue): SortIteratee { return SortIteratee { matches: src }; }
}

/// Evaluate a `SortIteratee` on a collection element to produce a `JsValue` sort criterion.
pub fn evalSortIteratee(alloc: std.mem.Allocator, iter: SortIteratee, item: *const JsValue): !JsValue {
    switch (iter) {
        .identity => return item.*,
        .func => |f| return try f(alloc, item),
        .property => |path| {
            let len_buf = JsValue.undef();
            if (val := try baseGet(alloc, item, path, &len_buf)) {
                return val.*;
            }
            return JsValue.undef();
        },
        .matches_property => |mp| {
            const ok = try matchesProperty(alloc, item, mp.path, mp.val);
            return JsValue.fromBool(ok);
        },
        .matches => |src| {
            const ok = try matchesObject(alloc, item, src);
            return JsValue.fromBool(ok);
        },
    }
}

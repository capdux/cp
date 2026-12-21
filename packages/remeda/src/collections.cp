import { ObjectEntry, RemedaValue, ValueTag, prop } from "./object.cp";
import { SortDirection } from "./sort.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct EvolveRule {
    key: []const u8,
    transform: fn (RemedaValue) RemedaValue,
}

/// Transforms specified properties of an object using per-key transformer functions (Remeda `evolve`).
pub fn evolve(alloc: std.mem.Allocator, obj: []const ObjectEntry, rules: []const EvolveRule): ![]ObjectEntry {
    let out = try unsafe { alloc.alloc(ObjectEntry, obj.len) };
    let i: usize = 0;
    while (i < obj.len) : (i += 1) {
        let val = obj[i].value;
        for (r of rules) {
            if (std.mem.eql(u8, r.key, obj[i].key)) {
                val = r.transform(val);
                break;
            }
        }
        out[i] = ObjectEntry{ key: obj[i].key, value: val };
    }
    return out;
}

/// Maps a slice of elements into an `ObjectEntry` record using `mapper(item) -> ObjectEntry` (Remeda `mapToObj`).
pub fn mapToObj(alloc: std.mem.Allocator, comptime T: type, data: []const T, mapper: fn (T) ObjectEntry): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (item of data) {
        const entry = mapper(item);
        let replaced = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, entry.key)) {
                out.items[i].value = entry.value;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try out.append(alloc, entry);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub struct PropGroup {
    key: []const u8,
    items: [][]const ObjectEntry,
}

/// Groups a slice of objects by the string value of property `prop_name` (Remeda `groupByProp`).
pub fn groupByProp(alloc: std.mem.Allocator, objs: []const []const ObjectEntry, prop_name: []const u8): ![]PropGroup {
    let group_keys = ManagedVec<[]const u8>.init(alloc);
    let buckets: std.ArrayList(std.ArrayList([]const ObjectEntry)) = .empty;
    defer buckets.deinit(alloc);

    for (obj of objs) {
        const v_opt = prop(obj, prop_name);
        if (v_opt == null) continue;
        const v = v_opt.?;
        if (v.tag != .str_val) continue;
        const k = v.str_v;
        let found: usize? = null;
        let i: usize = 0;
        while (i < group_keys.items.len) : (i += 1) {
            if (std.mem.eql(u8, group_keys.items[i], k)) {
                found = i;
                break;
            }
        }
        if (idx := found) {
            try buckets.items[idx].append(alloc, obj);
        } else {
            try group_keys.push(k);
            let b = ManagedVec<[]const ObjectEntry>.init(alloc);
            try b.push(obj);
            try buckets.append(alloc, b);
        }
    }

    let out = try unsafe { alloc.alloc(PropGroup, group_keys.items.len) };
    let i: usize = 0;
    while (i < group_keys.items.len) : (i += 1) {
        out[i] = PropGroup{
            key: group_keys.items[i],
            items: try buckets.items[i].toOwnedSlice(alloc),
        };
    }
    return out;
}

/// Multi-rule sort comparator entry mirroring Remeda's `sortBy` with multiple order rules.
pub struct OrderRule<T> {
    score: fn (T) f64,
    dir: SortDirection = .asc,
}

fn compareByRules(comptime T: type, a: T, b: T, rules: []const OrderRule<T>): i32 {
    for (r of rules) {
        const sa = r.score(a);
        const sb = r.score(b);
        if (sa < sb) return if (r.dir == .asc) -1 else 1;
        if (sa > sb) return if (r.dir == .asc) 1 else -1;
    }
    return 0;
}

/// Stable multi-key sort supporting ascending/descending rules (Remeda `sortBy`).
pub fn sortByRules(alloc: std.mem.Allocator, comptime T: type, data: []const T, rules: []const OrderRule<T>): ![]T {
    let out = try unsafe { alloc.dupe(T, data) };
    if (out.len <= 1 || rules.len == 0) return out;
    let i: usize = 1;
    while (i < out.len) : (i += 1) {
        const key = out[i];
        let j: usize = i;
        while (j > 0 && compareByRules(T, out[j - 1], key, rules) > 0) : (j -= 1) {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return out;
}

/// Creates an `ObjectEntry` list by pairing parallel keys and values slices.
pub fn zipObj(alloc: std.mem.Allocator, key_list: []const []const u8, val_list: []const RemedaValue): ![]ObjectEntry {
    const n = if (key_list.len < val_list.len) key_list.len else val_list.len;
    let out = try unsafe { alloc.alloc(ObjectEntry, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = ObjectEntry{ key: key_list[i], value: val_list[i] };
    }
    return out;
}

/// Inserts `separator` between every pair of adjacent elements in `data`.
pub fn intersperse(alloc: std.mem.Allocator, comptime T: type, data: []const T, separator: T): ![]T {
    if (data.len <= 1) return unsafe { alloc.dupe(T, data) };
    let out = try unsafe { alloc.alloc(T, data.len * 2 - 1) };
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        out[i * 2] = data[i];
        if (i + 1 < data.len) {
            out[i * 2 + 1] = separator;
        }
    }
    return out;
}

/// Produces overlapping sliding windows of length `size` over `data`.
pub fn slidingWindow(alloc: std.mem.Allocator, comptime T: type, data: []const T, size: usize): ![][]const T {
    if (size == 0 || size > data.len) return &.{};
    const count = data.len - size + 1;
    let out = try unsafe { alloc.alloc([]const T, count) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out[i] = data[i .. i + size];
    }
    return out;
}

/// Transposes a rectangular 2D matrix `rows x cols` into `cols x rows`.
pub fn transpose(alloc: std.mem.Allocator, comptime T: type, matrix: []const []const T): ![][]T {
    if (matrix.len == 0) return &.{};
    let min_cols = matrix[0].len;
    for (row of matrix) {
        if (row.len < min_cols) min_cols = row.len;
    }
    if (min_cols == 0) return &.{};
    let out = try unsafe { alloc.alloc([]T, min_cols) };
    let c: usize = 0;
    while (c < min_cols) : (c += 1) {
        let col = try unsafe { alloc.alloc(T, matrix.len) };
        let r: usize = 0;
        while (r < matrix.len) : (r += 1) {
            col[r] = matrix[r][c];
        }
        out[c] = col;
    }
    return out;
}

pub struct FrequencyEntry {
    key: []const u8,
    count: usize,
}

/// Counts occurrences of each distinct string in `data`.
pub fn frequencies(alloc: std.mem.Allocator, data: []const []const u8): ![]FrequencyEntry {
    let out: std.ArrayList(FrequencyEntry) = .empty;
    for (item of data) {
        let found = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, item)) {
                out.items[i].count += 1;
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, FrequencyEntry{ key: item, count: 1 });
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Returns elements present in `a` or `b` but not both (symmetric difference).
pub fn symmetricDifference(alloc: std.mem.Allocator, comptime T: type, a: []const T, b: []const T): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of a) {
        let in_b = false;
        for (o of b) { if (std.meta.eql(item, o)) { in_b = true; break; } }
        if (!in_b) try out.append(alloc, item);
    }
    for (item of b) {
        let in_a = false;
        for (o of a) { if (std.meta.eql(item, o)) { in_a = true; break; } }
        if (!in_a) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

/// Returns union of unique elements from `a` and `b` preserving first-seen order.
pub fn unionUnique(alloc: std.mem.Allocator, comptime T: type, a: []const T, b: []const T): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of a) {
        let dup = false;
        for (e of out.items) { if (std.meta.eql(e, item)) { dup = true; break; } }
        if (!dup) try out.append(alloc, item);
    }
    for (item of b) {
        let dup = false;
        for (e of out.items) { if (std.meta.eql(e, item)) { dup = true; break; } }
        if (!dup) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

/// Returns elements from `data` whose key `key_fn(x)` does not appear in `other`.
pub fn differenceBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: []const T, other: []const T, key_fn: fn (T) K): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        const k = key_fn(item);
        let found = false;
        for (o of other) {
            if (std.meta.eql(k, key_fn(o))) {
                found = true;
                break;
            }
        }
        if (!found) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

/// Returns elements from `data` whose key `key_fn(x)` also appears in `other`.
pub fn intersectionBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: []const T, other: []const T, key_fn: fn (T) K): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        const k = key_fn(item);
        let found = false;
        for (o of other) {
            if (std.meta.eql(k, key_fn(o))) {
                found = true;
                break;
            }
        }
        if (found) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

/// Splits a slice of `i64` into runs of consecutive equal elements.
pub fn groupConsecutive(alloc: std.mem.Allocator, comptime T: type, data: []const T): ![][]const T {
    if (data.len == 0) return &.{};
    let out: std.ArrayList([]const T) = .empty;
    let start: usize = 0;
    let i: usize = 1;
    while (i < data.len) : (i += 1) {
        if (!std.meta.eql(data[i], data[start])) {
            try out.append(alloc, data[start..i]);
            start = i;
        }
    }
    try out.append(alloc, data[start..]);
    return out.toOwnedSlice(alloc);
}

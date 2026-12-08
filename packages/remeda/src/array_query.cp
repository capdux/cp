const std = @import("std");

pub fn filter(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        if (pred(item)) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

pub fn filterIndexed(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T, usize) bool): ![]T {
    let out: std.ArrayList(T) = .empty;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        if (pred(data[i], i)) try out.append(alloc, data[i]);
    }
    return out.toOwnedSlice(alloc);
}

pub fn map(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: []const T, f: fn (T) R): ![]R {
    let out = try alloc.alloc(R, data.len);
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        out[i] = f(data[i]);
    }
    return out;
}

pub fn mapIndexed(alloc: std.mem.Allocator, comptime T: type, comptime R: type, data: []const T, f: fn (T, usize) R): ![]R {
    let out = try alloc.alloc(R, data.len);
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        out[i] = f(data[i], i);
    }
    return out;
}

pub fn mapWithFeedback(alloc: std.mem.Allocator, comptime T: type, comptime Acc: type, data: []const T, f: fn (Acc, T) Acc, initial: Acc): ![]Acc {
    let out = try alloc.alloc(Acc, data.len);
    let acc = initial;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        acc = f(acc, data[i]);
        out[i] = acc;
    }
    return out;
}

pub fn reduce(comptime T: type, comptime Acc: type, data: []const T, f: fn (Acc, T) Acc, initial: Acc): Acc {
    let acc = initial;
    for (item of data) {
        acc = f(acc, item);
    }
    return acc;
}

pub fn forEach(comptime T: type, data: []const T, f: fn (T) void) {
    for (item of data) {
        f(item);
    }
}

pub fn find(comptime T: type, data: []const T, pred: fn (T) bool): T? {
    for (item of data) {
        if (pred(item)) return item;
    }
    return null;
}

pub fn findIndex(comptime T: type, data: []const T, pred: fn (T) bool): isize {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        if (pred(data[i])) return @intCast(i);
    }
    return -1;
}

pub fn findLast(comptime T: type, data: []const T, pred: fn (T) bool): T? {
    let i: usize = data.len;
    while (i > 0) : (i -= 1) {
        if (pred(data[i - 1])) return data[i - 1];
    }
    return null;
}

pub fn findLastIndex(comptime T: type, data: []const T, pred: fn (T) bool): isize {
    let i: usize = data.len;
    while (i > 0) : (i -= 1) {
        if (pred(data[i - 1])) return @intCast(i - 1);
    }
    return -1;
}

pub struct PartitionResult<T> {
    matched: []T,
    rest: []T,
}

pub fn partition(alloc: std.mem.Allocator, comptime T: type, data: []const T, pred: fn (T) bool): !PartitionResult<T> {
    let matched: std.ArrayList(T) = .empty;
    let rest: std.ArrayList(T) = .empty;
    for (item of data) {
        if (pred(item)) {
            try matched.append(alloc, item);
        } else {
            try rest.append(alloc, item);
        }
    }
    return PartitionResult<T>{
        matched: try matched.toOwnedSlice(alloc),
        rest: try rest.toOwnedSlice(alloc),
    };
}

pub fn isIncludedIn(comptime T: type, value: T, container: []const T): bool {
    for (item of container) {
        if (std.meta.eql(item, value)) return true;
    }
    return false;
}

pub fn isIncludedInStr(value: []const u8, container: []const []const u8): bool {
    for (item of container) {
        if (std.mem.eql(u8, item, value)) return true;
    }
    return false;
}

pub fn unique(alloc: std.mem.Allocator, comptime T: type, data: []const T): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        if (!isIncludedIn(T, item, out.items)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn uniqueStr(alloc: std.mem.Allocator, data: []const []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    for (item of data) {
        if (!isIncludedInStr(item, out.items)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn uniqueBy(alloc: std.mem.Allocator, comptime T: type, comptime K: type, data: []const T, key_fn: fn (T) K): ![]T {
    let out: std.ArrayList(T) = .empty;
    let seen: std.ArrayList(K) = .empty;
    defer seen.deinit(alloc);
    for (item of data) {
        const k = key_fn(item);
        if (!isIncludedIn(K, k, seen.items)) {
            try seen.append(alloc, k);
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn uniqueWith(alloc: std.mem.Allocator, comptime T: type, data: []const T, eq_fn: fn (T, T) bool): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        let dup = false;
        for (existing of out.items) {
            if (eq_fn(existing, item)) {
                dup = true;
                break;
            }
        }
        if (!dup) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

pub fn difference(alloc: std.mem.Allocator, comptime T: type, data: []const T, other: []const T): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        if (!isIncludedIn(T, item, other)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn differenceWith(alloc: std.mem.Allocator, comptime T: type, comptime U: type, data: []const T, other: []const U, eq_fn: fn (T, U) bool): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        let found = false;
        for (o of other) {
            if (eq_fn(item, o)) {
                found = true;
                break;
            }
        }
        if (!found) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

pub fn intersection(alloc: std.mem.Allocator, comptime T: type, data: []const T, other: []const T): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        if (isIncludedIn(T, item, other) && !isIncludedIn(T, item, out.items)) {
            try out.append(alloc, item);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn intersectionWith(alloc: std.mem.Allocator, comptime T: type, comptime U: type, data: []const T, other: []const U, eq_fn: fn (T, U) bool): ![]T {
    let out: std.ArrayList(T) = .empty;
    for (item of data) {
        let found = false;
        for (o of other) {
            if (eq_fn(item, o)) {
                found = true;
                break;
            }
        }
        if (found) try out.append(alloc, item);
    }
    return out.toOwnedSlice(alloc);
}

pub fn countBy(comptime T: type, data: []const T, pred: fn (T) bool): usize {
    let n: usize = 0;
    for (item of data) {
        if (pred(item)) n += 1;
    }
    return n;
}

pub struct GroupEntry<T> {
    key: []const u8,
    items: []T,
}

pub fn groupBy(alloc: std.mem.Allocator, comptime T: type, data: []const T, key_fn: fn (T) []const u8): ![]GroupEntry<T> {
    let keys_list: std.ArrayList([]const u8) = .empty;
    defer keys_list.deinit(alloc);
    let buckets: std.ArrayList(std.ArrayList(T)) = .empty;
    defer buckets.deinit(alloc);

    for (item of data) {
        const k = key_fn(item);
        let found_idx: usize? = null;
        let i: usize = 0;
        while (i < keys_list.items.len) : (i += 1) {
            if (std.mem.eql(u8, keys_list.items[i], k)) {
                found_idx = i;
                break;
            }
        }
        if (idx := found_idx) {
            try buckets.items[idx].append(alloc, item);
        } else {
            try keys_list.append(alloc, k);
            let b: std.ArrayList(T) = .empty;
            try b.append(alloc, item);
            try buckets.append(alloc, b);
        }
    }

    let out: std.ArrayList(GroupEntry<T>) = .empty;
    let i: usize = 0;
    while (i < keys_list.items.len) : (i += 1) {
        try out.append(alloc, GroupEntry<T>{
            key: keys_list.items[i],
            items: try buckets.items[i].toOwnedSlice(alloc),
        });
    }
    return out.toOwnedSlice(alloc);
}

pub struct IndexEntry<T> {
    key: []const u8,
    value: T,
}

pub fn indexBy(alloc: std.mem.Allocator, comptime T: type, data: []const T, key_fn: fn (T) []const u8): ![]IndexEntry<T> {
    let out: std.ArrayList(IndexEntry<T>) = .empty;
    for (item of data) {
        const k = key_fn(item);
        let replaced = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, k)) {
                out.items[i].value = item;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try out.append(alloc, IndexEntry<T>{ key: k, value: item });
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn pullObject(alloc: std.mem.Allocator, comptime T: type, comptime V: type, data: []const T, key_fn: fn (T) []const u8, val_fn: fn (T) V): ![]IndexEntry<V> {
    let out: std.ArrayList(IndexEntry<V>) = .empty;
    for (item of data) {
        const k = key_fn(item);
        const v = val_fn(item);
        let replaced = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, k)) {
                out.items[i].value = v;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try out.append(alloc, IndexEntry<V>{ key: k, value: v });
        }
    }
    return out.toOwnedSlice(alloc);
}

// Source: crates.io/collection_literals@1.0.3 (https://github.com/staedoix/collection_literals, MIT) | Upstream LOC: 133 -> CP LOC: 145 (109.0%)
// Ergonomic literal-style constructors for hash maps, hash sets, ordered maps/sets, and lists.

const std = @import("std");

/// Key-value pair used to initialize map collections from literal arrays.
pub fn Entry(comptime K: type, comptime V: type): type {
    return struct {
        key: K,
        value: V,
    };
}

/// Construct a key-value `Entry(K, V)` pair.
pub fn entry(comptime K: type, comptime V: type, key: K, value: V): Entry(K, V) {
    const E = Entry(K, V);
    return E{ key: key, value: value };
}

/// Create an empty `std.AutoHashMap(K, V)`.
pub fn emptyHashMap(comptime K: type, comptime V: type, allocator: std.mem.Allocator): std.AutoHashMap(K, V) {
    return std.AutoHashMap(K, V).init(allocator);
}

/// Initialize a `std.AutoHashMap(K, V)` from a slice of key-value entries.
pub fn hashMap(
    comptime K: type,
    comptime V: type,
    allocator: std.mem.Allocator,
    entries: []const Entry(K, V),
): !std.AutoHashMap(K, V) {
    let map = std.AutoHashMap(K, V).init(allocator);
    errdefer map.deinit();
    try map.ensureTotalCapacity(@intCast(entries.len));
    for (item of entries) {
        try map.put(item.key, item.value);
    }
    return map;
}

/// Create an empty `std.StringHashMap(V)`.
pub fn emptyStringHashMap(comptime V: type, allocator: std.mem.Allocator): std.StringHashMap(V) {
    return std.StringHashMap(V).init(allocator);
}

/// Initialize a `std.StringHashMap(V)` from a slice of string key-value entries.
pub fn stringHashMap(
    comptime V: type,
    allocator: std.mem.Allocator,
    entries: []const Entry([]const u8, V),
): !std.StringHashMap(V) {
    let map = std.StringHashMap(V).init(allocator);
    errdefer map.deinit();
    try map.ensureTotalCapacity(@intCast(entries.len));
    for (item of entries) {
        try map.put(item.key, item.value);
    }
    return map;
}

/// Create an empty `std.AutoHashMap(T, bool)` set.
pub fn emptyHashSet(comptime T: type, allocator: std.mem.Allocator): std.AutoHashMap(T, bool) {
    return std.AutoHashMap(T, bool).init(allocator);
}

/// Initialize a `std.AutoHashMap(T, bool)` set from a slice of values.
pub fn hashSet(
    comptime T: type,
    allocator: std.mem.Allocator,
    values: []const T,
): !std.AutoHashMap(T, bool) {
    let set = std.AutoHashMap(T, bool).init(allocator);
    errdefer set.deinit();
    try set.ensureTotalCapacity(@intCast(values.len));
    for (v of values) {
        try set.put(v, true);
    }
    return set;
}

/// Initialize a `std.StringHashMap(bool)` set from a slice of string values.
pub fn stringHashSet(
    allocator: std.mem.Allocator,
    values: []const []const u8,
): !std.StringHashMap(bool) {
    let set = std.StringHashMap(bool).init(allocator);
    errdefer set.deinit();
    try set.ensureTotalCapacity(@intCast(values.len));
    for (v of values) {
        try set.put(v, true);
    }
    return set;
}

/// Initialize an insertion-ordered `std.ArrayList(Entry(K, V))` deduplicated by key.
pub fn orderedMap(
    comptime K: type,
    comptime V: type,
    allocator: std.mem.Allocator,
    entries: []const Entry(K, V),
): !std.ArrayList(Entry(K, V)) {
    let list = std.ArrayList(Entry(K, V)).empty;
    errdefer list.deinit(allocator);
    for (item of entries) {
        let updated = false;
        for (i of 0..list.items.len) {
            if (list.items[i].key == item.key) {
                list.items[i].value = item.value;
                updated = true;
                break;
            }
        }
        if (!updated) try list.append(allocator, item);
    }
    return list;
}

/// Initialize an insertion-ordered deduplicated `std.ArrayList(T)` set from values.
pub fn orderedSet(
    comptime T: type,
    allocator: std.mem.Allocator,
    values: []const T,
): !std.ArrayList(T) {
    let list = std.ArrayList(T).empty;
    errdefer list.deinit(allocator);
    for (v of values) {
        let exists = false;
        for (e of list.items) {
            if (e == v) {
                exists = true;
                break;
            }
        }
        if (!exists) try list.append(allocator, v);
    }
    return list;
}

/// Initialize an unmanaged `std.ArrayList(T)` from a slice of values.
pub fn arrayList(comptime T: type, allocator: std.mem.Allocator, values: []const T): !std.ArrayList(T) {
    let list = std.ArrayList(T).empty;
    errdefer list.deinit(allocator);
    try list.appendSlice(allocator, values);
    return list;
}

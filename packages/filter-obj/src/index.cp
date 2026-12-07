// Source: npm/filter-obj@6.1.0 (https://github.com/sindresorhus/filter-obj, MIT) | Upstream LOC: 47 -> CP LOC: 170 (361.7%)

const std = @import("std");

/// Property descriptor entry for an object key-value pair.
/// Mirrors `Object.getOwnPropertyDescriptor(object, key)` including `enumerable`.
pub fn Entry(comptime V: type): type {
    return struct {
        pub key: []const u8,
        pub value: V,
        pub enumerable: bool = true,
    };
}

/// Default string-valued property entry.
pub const StringEntry = Entry([]const u8);

fn findEnumerableEntry(comptime V: type, entries: []const Entry(V), key: []const u8): Entry(V)? {
    let i: usize = 0;
    while (i < entries.len) {
        if (std.mem.eql(u8, entries[i].key, key)) {
            if (entries[i].enumerable) {
                return entries[i];
            }
            return null;
        }
        i += 1;
    }
    return null;
}

/// Filter object keys and values into a new slice, keeping only enumerable keys listed in `keys`.
/// Preserves the order of `keys` and skips non-enumerable or missing keys (1:1 with `includeKeys(object, keysArray)`).
pub fn includeKeys(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    keys: []const []const u8,
): ![]Entry(V) {
    let result: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer result.deinit(allocator);

    let i: usize = 0;
    while (i < keys.len) {
        const found = findEnumerableEntry(V, object, keys[i]);
        if (found != null) {
            try result.append(allocator, found.?);
        }
        i += 1;
    }
    return result.toOwnedSlice(allocator);
}

/// Filter object keys and values into a new slice, keeping only enumerable entries whose keys exist in `key_set`.
/// 1:1 with `includeKeys(object, keySet)`.
pub fn includeKeysSet(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    key_set: *const std.StringHashMapUnmanaged(void),
): ![]Entry(V) {
    let result: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer result.deinit(allocator);

    let it = key_set.keyIterator();
    while (key_ptr := it.next()) {
        const found = findEnumerableEntry(V, object, key_ptr.*);
        if (found != null) {
            try result.append(allocator, found.?);
        }
    }
    return result.toOwnedSlice(allocator);
}

/// Filter object keys and values into a new slice using a predicate `(key, value) => bool`.
/// Non-enumerable properties are skipped (1:1 with `includeKeys(object, predicate)`).
pub fn includeKeysByPredicate(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    predicate: *const fn (key: []const u8, value: V) bool,
): ![]Entry(V) {
    let result: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer result.deinit(allocator);

    let i: usize = 0;
    while (i < object.len) {
        const entry = object[i];
        if (!entry.enumerable) {
            i += 1;
            continue;
        }
        if (predicate(entry.key, entry.value)) {
            try result.append(allocator, entry);
        }
        i += 1;
    }
    return result.toOwnedSlice(allocator);
}

/// Filter object keys and values into a new slice, excluding all keys present in `keys`.
/// Non-enumerable properties are also excluded (1:1 with `excludeKeys(object, keysArray)`).
pub fn excludeKeys(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    keys: []const []const u8,
): ![]Entry(V) {
    let excluded: std.StringHashMapUnmanaged(void) = .empty;
    defer excluded.deinit(allocator);

    let k: usize = 0;
    while (k < keys.len) {
        try excluded.put(allocator, keys[k], {});
        k += 1;
    }
    return excludeKeysSet(V, allocator, object, &excluded);
}

/// Filter object keys and values into a new slice, excluding all keys present in `key_set`.
/// Non-enumerable properties are also excluded (1:1 with `excludeKeys(object, keySet)`).
pub fn excludeKeysSet(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    key_set: *const std.StringHashMapUnmanaged(void),
): ![]Entry(V) {
    let result: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer result.deinit(allocator);

    let i: usize = 0;
    while (i < object.len) {
        const entry = object[i];
        if (!entry.enumerable) {
            i += 1;
            continue;
        }
        if (!key_set.contains(entry.key)) {
            try result.append(allocator, entry);
        }
        i += 1;
    }
    return result.toOwnedSlice(allocator);
}

/// Filter object keys and values into a new slice, excluding entries where `predicate(key, value)` is true.
/// Non-enumerable properties are also excluded (1:1 with `excludeKeys(object, predicate)`).
pub fn excludeKeysByPredicate(
    comptime V: type,
    allocator: std.mem.Allocator,
    object: []const Entry(V),
    predicate: *const fn (key: []const u8, value: V) bool,
): ![]Entry(V) {
    let result: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer result.deinit(allocator);

    let i: usize = 0;
    while (i < object.len) {
        const entry = object[i];
        if (!entry.enumerable) {
            i += 1;
            continue;
        }
        if (!predicate(entry.key, entry.value)) {
            try result.append(allocator, entry);
        }
        i += 1;
    }
    return result.toOwnedSlice(allocator);
}

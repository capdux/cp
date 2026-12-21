// packages/referencing/src/small_map.cp
// Compact key-value map with inline small storage that promotes to a hash map on growth.
// Mirrors upstream `SmallMap<K, V, N>`.

const std = @import("std");

/// Entry stored in the inline small array of `SmallMap`.
pub fn SmallMapEntry(comptime V: type): type {
    return struct {
        key: []const u8 = "",
        value: V = undefined,
    };
}

/// Compact string-keyed map storing up to `INLINE_CAP` entries inline before
/// promoting to `std.StringHashMap(V)` on overflow.
pub fn SmallMap(comptime V: type): type {
    return struct {
        pub const INLINE_CAP: usize = 4;
        pub const Entry = SmallMapEntry(V);

        allocator: std.mem.Allocator,
        is_large: bool = false,
        small_len: usize = 0,
        small_entries: [INLINE_CAP]Entry = undefined,
        large: std.StringHashMap(V) = undefined,
        owned_keys: bool = true,

        const Self = @This();

        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self{
                allocator: allocator,
                is_large: false,
                small_len: 0,
                small_entries: undefined,
                large: std.StringHashMap(V).init(allocator),
                owned_keys: true,
            };
        }

        pub static fn initBorrowedKeys(allocator: std.mem.Allocator): Self {
            return Self{
                allocator: allocator,
                is_large: false,
                small_len: 0,
                small_entries: undefined,
                large: std.StringHashMap(V).init(allocator),
                owned_keys: false,
            };
        }

        pub fn deinit(*_) {
            if (_.is_large) {
                if (_.owned_keys) {
                    let it = _.large.keyIterator();
                    while (k := it.next()) {
                        unsafe { _.allocator.free(k.*); }
                    }
                }
                _.large.deinit();
            } else {
                if (_.owned_keys) {
                    for (i of 0.._.small_len) {
                        unsafe { _.allocator.free(_.small_entries[i].key); }
                    }
                }
                _.large.deinit();
            }
            _.small_len = 0;
        }

        pub fn len(): usize {
            if (_.is_large) {
                return _.large.count();
            }
            return _.small_len;
        }

        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        pub fn isSmall(): bool {
            return !_.is_large;
        }

        pub fn contains(key: []const u8): bool {
            return _.get(key) != null;
        }

        pub fn get(key: []const u8): V? {
            if (_.is_large) {
                return _.large.get(key);
            }
            for (i of 0.._.small_len) {
                if (std.mem.eql(u8, _.small_entries[i].key, key)) {
                    return _.small_entries[i].value;
                }
            }
            return null;
        }

        pub fn getPtr(*_, key: []const u8): (*V)? {
            if (_.is_large) {
                return _.large.getPtr(key);
            }
            for (i of 0.._.small_len) {
                if (std.mem.eql(u8, _.small_entries[i].key, key)) {
                    return &_.small_entries[i].value;
                }
            }
            return null;
        }

        fn promote(*_): void! {
            if (_.is_large) return;
            try _.large.ensureTotalCapacity((INLINE_CAP + 4) as u32);
            for (i of 0.._.small_len) {
                try _.large.put(_.small_entries[i].key, _.small_entries[i].value);
            }
            _.small_len = 0;
            _.is_large = true;
        }

        pub fn insert(*_, key: []const u8, value: V): void! {
            if (!_.is_large) {
                // Check existing key
                for (i of 0.._.small_len) {
                    if (std.mem.eql(u8, _.small_entries[i].key, key)) {
                        _.small_entries[i].value = value;
                        return;
                    }
                }
                if (_.small_len < INLINE_CAP) {
                    const stored_key = if (_.owned_keys) try unsafe { _.allocator.dupe(u8, key) } else key;
                    _.small_entries[_.small_len] = Entry{
                        key: stored_key,
                        value: value,
                    };
                    _.small_len += 1;
                    return;
                }
                try _.promote();
            }

            if (existing := _.large.getPtr(key)) {
                existing.* = value;
                return;
            }
            const stored_key = if (_.owned_keys) try unsafe { _.allocator.dupe(u8, key) } else key;
            errdefer {
                if (_.owned_keys) unsafe { _.allocator.free(stored_key); }
            }
            try _.large.put(stored_key, value);
        }

        pub fn remove(*_, key: []const u8): bool {
            if (_.is_large) {
                if (kv := _.large.fetchRemove(key)) {
                    if (_.owned_keys) {
                        unsafe { _.allocator.free(kv.key); }
                    }
                    return true;
                }
                return false;
            }
            for (i of 0.._.small_len) {
                if (std.mem.eql(u8, _.small_entries[i].key, key)) {
                    if (_.owned_keys) {
                        unsafe { _.allocator.free(_.small_entries[i].key); }
                    }
                    const last = _.small_len - 1;
                    if (i != last) {
                        _.small_entries[i] = _.small_entries[last];
                    }
                    _.small_len = last;
                    return true;
                }
            }
            return false;
        }

        pub fn clear(*_) {
            if (_.is_large) {
                if (_.owned_keys) {
                    let it = _.large.keyIterator();
                    while (k := it.next()) {
                        unsafe { _.allocator.free(k.*); }
                    }
                }
                _.large.clearRetainingCapacity();
            } else {
                if (_.owned_keys) {
                    for (i of 0.._.small_len) {
                        unsafe { _.allocator.free(_.small_entries[i].key); }
                    }
                }
                _.small_len = 0;
            }
        }

        /// Collect all keys currently in the map into a newly allocated slice (caller frees slice only).
        pub fn keysAlloc(allocator: std.mem.Allocator): ([][]const u8)! {
            let out = std.ArrayList([]const u8).empty;
            errdefer out.deinit(allocator);
            if (_.is_large) {
                let it = _.large.keyIterator();
                while (k := it.next()) {
                    try out.append(allocator, k.*);
                }
            } else {
                for (i of 0.._.small_len) {
                    try out.append(allocator, _.small_entries[i].key);
                }
            }
            return out.toOwnedSlice(allocator);
        }

        /// Collect all entries into a newly allocated slice (caller frees slice only).
        pub fn entriesAlloc(allocator: std.mem.Allocator): ([]Entry)! {
            let out = std.ArrayList(Entry).empty;
            errdefer out.deinit(allocator);
            if (_.is_large) {
                let it = _.large.iterator();
                while (kv := it.next()) {
                    try out.append(allocator, Entry{
                        key: kv.key_ptr.*,
                        value: kv.value_ptr.*,
                    });
                }
            } else {
                for (i of 0.._.small_len) {
                    try out.append(allocator, _.small_entries[i]);
                }
            }
            return out.toOwnedSlice(allocator);
        }
    };
}

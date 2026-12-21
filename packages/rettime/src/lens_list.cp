const std = @import("std");

/// An entry stored inside LensList, preserving global registration order.
pub struct LensItem {
    id: u64;
    key: []u8;
    payload_idx: usize;
}

/// Order-sensitive multimap supporting O(1) append, prepend, per-key lookup,
/// wildcard ("*") matching snapshots, and deletion by key or unique id.
pub struct LensList {
    alloc: std.mem.Allocator;
    items: std.ArrayList(LensItem);
    next_id: u64;

    pub static fn init(alloc: std.mem.Allocator): LensList {
        return LensList {
            alloc: alloc,
            items: .empty,
            next_id: 1,
        };
    }

    pub fn deinit(*_) {
        for (item of _.items.items) {
            unsafe { _.alloc.free(item.key); }
        }
        _.items.deinit(_.alloc);
    }

    /// Returns total number of stored entries across all keys.
    pub fn size(): usize {
        return _.items.items.len;
    }

    /// Returns true when the list contains zero entries.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Appends a new (key, payload_idx) entry and returns its unique id.
    pub fn append(*_, key: []const u8, payload_idx: usize): !u64 {
        const key_copy = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(key_copy); } }
        const id = _.next_id;
        _.next_id += 1;
        try _.items.append(_.alloc, LensItem {
            id: id,
            key: key_copy,
            payload_idx: payload_idx,
        });
        return id;
    }

    /// Prepends a new (key, payload_idx) entry at the front and returns its unique id.
    pub fn prepend(*_, key: []const u8, payload_idx: usize): !u64 {
        const key_copy = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(key_copy); } }
        const id = _.next_id;
        _.next_id += 1;
        try _.items.insert(_.alloc, 0, LensItem {
            id: id,
            key: key_copy,
            payload_idx: payload_idx,
        });
        return id;
    }

    /// Counts entries matching the exact key (or all entries if key is null).
    pub fn countForKey(key: ([]const u8)?): usize {
        if (k := key) {
            let n: usize = 0;
            for (item of _.items.items) {
                if (std.mem.eql(u8, item.key, k)) n += 1;
            }
            return n;
        }
        return _.items.items.len;
    }

    /// Returns true if at least one entry exists for `key`.
    pub fn hasKey(key: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.key, key)) return true;
        }
        return false;
    }

    /// Returns an order-sensitive snapshot of payload indices for `key` (or all if null).
    pub fn get(alloc: std.mem.Allocator, key: ([]const u8)?): ![]usize {
        let out: std.ArrayList(usize) = .empty;
        errdefer out.deinit(alloc);
        for (item of _.items.items) {
            if (k := key) {
                if (!std.mem.eql(u8, item.key, k)) continue;
            }
            try out.append(alloc, item.payload_idx);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Returns an order-sensitive snapshot of all payload indices.
    pub fn getAll(alloc: std.mem.Allocator): ![]usize {
        return _.get(alloc, null);
    }

    /// Returns an order-sensitive snapshot of item ids matching `key` OR wildcard "*".
    pub fn snapshotMatchingIds(alloc: std.mem.Allocator, key: []const u8): ![]u64 {
        let out: std.ArrayList(u64) = .empty;
        errdefer out.deinit(alloc);
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.key, "*") || std.mem.eql(u8, item.key, key)) {
                try out.append(alloc, item.id);
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Returns an order-sensitive snapshot of item ids for an exact key.
    pub fn snapshotExactIds(alloc: std.mem.Allocator, key: []const u8): ![]u64 {
        let out: std.ArrayList(u64) = .empty;
        errdefer out.deinit(alloc);
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.key, key)) {
                try out.append(alloc, item.id);
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Looks up the payload index for a given unique item id.
    pub fn findPayloadById(id: u64): usize? {
        for (item of _.items.items) {
            if (item.id == id) return item.payload_idx;
        }
        return null;
    }

    /// Looks up the key for a given unique item id.
    pub fn findKeyById(id: u64): ([]const u8)? {
        for (item of _.items.items) {
            if (item.id == id) return item.key;
        }
        return null;
    }

    /// Deletes the entry with the given unique id, returning its payload_idx if removed.
    pub fn deleteById(*_, id: u64): usize? {
        for (i of 0.._.items.items.len) {
            if (_.items.items[i].id == id) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.alloc.free(removed.key); }
                return removed.payload_idx;
            }
        }
        return null;
    }

    /// Deletes the first entry matching (key, payload_idx). Returns true if removed.
    pub fn delete(*_, key: []const u8, payload_idx: usize): bool {
        for (i of 0.._.items.items.len) {
            if (_.items.items[i].payload_idx == payload_idx && std.mem.eql(u8, _.items.items[i].key, key)) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.alloc.free(removed.key); }
                return true;
            }
        }
        return false;
    }

    /// Deletes all entries matching `key`. Returns number of removed entries.
    pub fn deleteAll(*_, key: []const u8): usize {
        let removed_count: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].key, key)) {
                const removed = _.items.orderedRemove(i);
                unsafe { _.alloc.free(removed.key); }
                removed_count += 1;
            } else {
                i += 1;
            }
        }
        return removed_count;
    }

    /// Collects distinct keys currently registered in insertion order.
    pub fn uniqueKeys(alloc: std.mem.Allocator): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(alloc);
        for (item of _.items.items) {
            let exists = false;
            for (k of out.items) {
                if (std.mem.eql(u8, k, item.key)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) try out.append(alloc, item.key);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Removes all entries from the list.
    pub fn clear(*_) {
        for (item of _.items.items) {
            unsafe { _.alloc.free(item.key); }
        }
        _.items.clearRetainingCapacity();
    }
}

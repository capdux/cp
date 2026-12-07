// lodash.groupby internal caches: Hash, ListCache, MapCache, SetCache, Stack & StringMemoCache
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    MAX_MEMOIZE_SIZE,
    JsValue,
    eq,
    isKeyable,
    ptrKey,
} from "./types.cp";

pub struct PtrAssoc {
    pub key: usize,
    pub val: usize,
}

pub struct ValAssoc {
    pub key: *const JsValue,
    pub val: *const JsValue,
}

pub fn ptrAssocIndexOf(entries: []const PtrAssoc, key: usize): isize {
    let length = entries.len;
    while (length > 0) {
        length -= 1;
        if (entries[length].key == key) {
            return @intCast(length);
        }
    }
    return -1;
}

pub fn assocIndexOf(entries: []const ValAssoc, key: *const JsValue): isize {
    let length = entries.len;
    while (length > 0) {
        length -= 1;
        if (eq(entries[length].key, key)) {
            return @intCast(length);
        }
    }
    return -1;
}

pub fn hashPrimitive(value: *const JsValue): u64 {
    let hasher = std.hash.Wyhash.init(0x517cc1b727220a95);
    switch (value.*) {
        .undefined_val => {
            const t: [1]u8 = [1];
            hasher.update(t[0..1]);
        },
        .null_val => {
            const t: [1]u8 = [2];
            hasher.update(t[0..1]);
        },
        .bool_val => |b| {
            const t: [2]u8 = [3, if (b) 1 else 0];
            hasher.update(t[0..2]);
        },
        .num_val => |n| {
            const t: [1]u8 = [4];
            hasher.update(t[0..1]);
            const bits: u64 = if (std.math.isNan(n)) 0x7ff8000000000000 else if (n == 0.0) 0 else @bitCast(n);
            hasher.update(std.mem.asBytes(&bits));
        },
        .int_val => |i| {
            const t: [1]u8 = [4];
            hasher.update(t[0..1]);
            const f: f64 = @floatFromInt(i);
            const bits: u64 = if (f == 0.0) 0 else @bitCast(f);
            hasher.update(std.mem.asBytes(&bits));
        },
        .str_val => |s| {
            const t: [1]u8 = [5];
            hasher.update(t[0..1]);
            hasher.update(s);
        },
        .sym_val => |id| {
            const t: [1]u8 = [6];
            hasher.update(t[0..1]);
            hasher.update(std.mem.asBytes(&id));
        },
        else => {
            const addr = ptrKey(value);
            hasher.update(std.mem.asBytes(&addr));
        },
    }
    return hasher.final();
}

pub struct Hash {
    alloc: std.mem.Allocator,
    data: std.StringHashMapUnmanaged(*const JsValue),
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): Hash {
        return Hash { alloc: alloc, data: .{}, size: 0 };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn get(key: []const u8): (*const JsValue)? {
        return _.data.get(key);
    }

    pub fn has(key: []const u8): bool {
        return _.data.contains(key);
    }

    pub fn set(*_, key: []const u8, value: *const JsValue): !void {
        const existed = _.data.contains(key);
        try _.data.put(_.alloc, key, value);
        if (!existed) _.size += 1;
    }

    pub fn delete(*_, key: []const u8): bool {
        if (_.data.remove(key)) {
            if (_.size > 0) _.size -= 1;
            return true;
        }
        return false;
    }
}

pub struct ListCache {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ValAssoc),
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): ListCache {
        return ListCache { alloc: alloc, entries: std.ArrayListUnmanaged(ValAssoc).empty, size: 0 };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn get(key: *const JsValue): (*const JsValue)? {
        const idx = assocIndexOf(_.entries.items, key);
        if (idx < 0) return null;
        return _.entries.items[idx as usize].val;
    }

    pub fn has(key: *const JsValue): bool {
        return assocIndexOf(_.entries.items, key) > -1;
    }

    pub fn set(*_, key: *const JsValue, value: *const JsValue): !void {
        const idx = assocIndexOf(_.entries.items, key);
        if (idx < 0) {
            try _.entries.append(_.alloc, ValAssoc { key: key, val: value });
            _.size += 1;
        } else {
            _.entries.items[idx as usize].val = value;
        }
    }

    pub fn delete(*_, key: *const JsValue): bool {
        const idx = assocIndexOf(_.entries.items, key);
        if (idx < 0) return false;
        const uidx: usize = idx as usize;
        const last = _.entries.items.len - 1;
        if (uidx != last) {
            _.entries.items[uidx] = _.entries.items[last];
        }
        _.entries.items.len = last;
        if (_.size > 0) _.size -= 1;
        return true;
    }
}

pub struct MapCache {
    alloc: std.mem.Allocator,
    string_data: Hash,
    hash_data: std.AutoHashMapUnmanaged(u64, *const JsValue),
    map_data: std.AutoHashMapUnmanaged(usize, *const JsValue),
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): MapCache {
        return MapCache {
            alloc: alloc,
            string_data: Hash.init(alloc),
            hash_data: .{},
            map_data: .{},
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.string_data.deinit();
        _.hash_data.deinit(_.alloc);
        _.map_data.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.string_data.clear();
        _.hash_data.clearRetainingCapacity();
        _.map_data.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn get(key: *const JsValue): (*const JsValue)? {
        switch (key.*) {
            .str_val => |s| return _.string_data.get(s),
            else => {
                if (isKeyable(key)) return _.hash_data.get(hashPrimitive(key));
                return _.map_data.get(ptrKey(key));
            },
        }
    }

    pub fn has(key: *const JsValue): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, key: *const JsValue, value: *const JsValue): !void {
        switch (key.*) {
            .str_val => |s| {
                const existed = _.string_data.has(s);
                try _.string_data.set(s, value);
                if (!existed) _.size += 1;
            },
            else => {
                if (isKeyable(key)) {
                    const h = hashPrimitive(key);
                    const existed = _.hash_data.contains(h);
                    try _.hash_data.put(_.alloc, h, value);
                    if (!existed) _.size += 1;
                } else {
                    const pk = ptrKey(key);
                    const existed = _.map_data.contains(pk);
                    try _.map_data.put(_.alloc, pk, value);
                    if (!existed) _.size += 1;
                }
            },
        }
    }

    pub fn delete(*_, key: *const JsValue): bool {
        switch (key.*) {
            .str_val => |s| {
                if (_.string_data.delete(s)) {
                    if (_.size > 0) _.size -= 1;
                    return true;
                }
                return false;
            },
            else => {
                if (isKeyable(key)) {
                    if (_.hash_data.remove(hashPrimitive(key))) {
                        if (_.size > 0) _.size -= 1;
                        return true;
                    }
                    return false;
                }
                if (_.map_data.remove(ptrKey(key))) {
                    if (_.size > 0) _.size -= 1;
                    return true;
                }
                return false;
            },
        }
    }
}

pub struct SetCache {
    alloc: std.mem.Allocator,
    data: MapCache,

    pub static fn init(alloc: std.mem.Allocator): SetCache {
        return SetCache { alloc: alloc, data: MapCache.init(alloc) };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn add(*_, value: *const JsValue): !void {
        try _.data.set(value, value);
    }

    pub fn has(value: *const JsValue): bool {
        return _.data.has(value);
    }
}

pub struct IndexSetCache {
    alloc: std.mem.Allocator,
    set: std.AutoHashMapUnmanaged(usize, bool),

    pub static fn init(alloc: std.mem.Allocator): IndexSetCache {
        return IndexSetCache { alloc: alloc, set: .{} };
    }

    pub fn deinit(*_) {
        _.set.deinit(_.alloc);
    }

    pub fn add(*_, index: usize): !void {
        try _.set.put(_.alloc, index, true);
    }

    pub fn has(index: usize): bool {
        return _.set.contains(index);
    }
}

pub struct Stack {
    alloc: std.mem.Allocator,
    use_map: bool,
    list: std.ArrayListUnmanaged(PtrAssoc),
    map: std.AutoHashMapUnmanaged(usize, usize),
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): Stack {
        return Stack {
            alloc: alloc,
            use_map: false,
            list: std.ArrayListUnmanaged(PtrAssoc).empty,
            map: .{},
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.list.deinit(_.alloc);
        _.map.deinit(_.alloc);
        _.size = 0;
        _.use_map = false;
    }

    pub fn clear(*_) {
        _.list.clearRetainingCapacity();
        _.map.clearRetainingCapacity();
        _.size = 0;
        _.use_map = false;
    }

    pub fn get(key: *const JsValue): usize? {
        const k = ptrKey(key);
        if (_.use_map) return _.map.get(k);
        const idx = ptrAssocIndexOf(_.list.items, k);
        if (idx < 0) return null;
        return _.list.items[idx as usize].val;
    }

    pub fn has(key: *const JsValue): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, key: *const JsValue, value: *const JsValue): !void {
        const k = ptrKey(key);
        const v = ptrKey(value);
        if (!_.use_map) {
            const idx = ptrAssocIndexOf(_.list.items, k);
            if (idx >= 0) {
                _.list.items[idx as usize].val = v;
                return;
            }
            if (_.size >= LARGE_ARRAY_SIZE - 1) {
                try _.upgradeToMap();
                try _.map.put(_.alloc, k, v);
                _.size = _.map.count();
                return;
            }
            try _.list.append(_.alloc, PtrAssoc { key: k, val: v });
            _.size = _.list.items.len;
            return;
        }
        try _.map.put(_.alloc, k, v);
        _.size = _.map.count();
    }

    pub fn delete(*_, key: *const JsValue): bool {
        const k = ptrKey(key);
        if (_.use_map) {
            const removed = _.map.remove(k);
            _.size = _.map.count();
            return removed;
        }
        const idx = ptrAssocIndexOf(_.list.items, k);
        if (idx < 0) return false;
        const uidx: usize = idx as usize;
        const last = _.list.items.len - 1;
        if (uidx != last) {
            _.list.items[uidx] = _.list.items[last];
        }
        _.list.items.len = last;
        _.size = _.list.items.len;
        return true;
    }

    fn upgradeToMap(*_): !void {
        try _.map.ensureTotalCapacity(_.alloc, @intCast(_.list.items.len + 16));
        for (entry of _.list.items) {
            try _.map.put(_.alloc, entry.key, entry.val);
        }
        _.list.clearRetainingCapacity();
        _.use_map = true;
    }
}

/// Bounded memoization cache (`memoizeCapped`, max 500 entries) used for `stringToPath`.
pub struct PathMemoCache {
    alloc: std.mem.Allocator,
    entries: std.StringHashMapUnmanaged([][]const u8),

    pub static fn init(alloc: std.mem.Allocator): PathMemoCache {
        return PathMemoCache { alloc: alloc, entries: .{} };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn get(key: []const u8): ([][]const u8)? {
        return _.entries.get(key);
    }

    pub fn put(*_, key: []const u8, val: [][]const u8): !void {
        if (_.entries.count() >= MAX_MEMOIZE_SIZE) {
            _.entries.clearRetainingCapacity();
        }
        try _.entries.put(_.alloc, key, val);
    }
}

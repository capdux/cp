// lodash.isequal internal caches: Hash, ListCache, MapCache, SetCache, Stack & IndexSetCache
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    EqualError,
    JsValue,
    eq,
    isKeyable,
    ptrKey,
} from "./types.cp";

pub struct PtrAssoc {
    key: usize,
    val: usize,
}

pub struct ValAssoc {
    key: *const JsValue,
    val: *const JsValue,
}

/// Gets the index at which `key` is found in `entries` using pointer equality.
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

/// Gets the index at which `key` is found in `entries` using SameValueZero `eq`.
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

/// Hashes a keyable primitive `JsValue` into a 64-bit SameValueZero-consistent digest.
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

/// Lodash `Hash` — string-keyed hash table cache.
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

    pub fn delete(*_, key: []const u8): bool {
        const ok = _.data.remove(key);
        if (ok && _.size > 0) { _.size -= 1; }
        return ok;
    }

    pub fn get(key: []const u8): (*const JsValue)? {
        return _.data.get(key);
    }

    pub fn has(key: []const u8): bool {
        return _.data.contains(key);
    }

    pub fn set(*_, key: []const u8, val: *const JsValue): EqualError!void {
        const existed = _.data.contains(key);
        _.data.put(_.alloc, key, val) catch return EqualError.OutOfMemory;
        if (!existed) { _.size += 1; }
    }
}

/// Lodash `ListCache` — linear association list cache using SameValueZero `eq`.
pub struct ListCache {
    alloc: std.mem.Allocator,
    data: std.ArrayListUnmanaged(ValAssoc),
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): ListCache {
        return ListCache { alloc: alloc, data: .empty, size: 0 };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn delete(*_, key: *const JsValue): bool {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return false;
        const u: usize = @intCast(idx);
        if (u == _.data.items.len - 1) {
            * = _.data.pop();
        } else {
            * = _.data.orderedRemove(u);
        }
        _.size -= 1;
        return true;
    }

    pub fn get(key: *const JsValue): (*const JsValue)? {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return null;
        const u: usize = @intCast(idx);
        return _.data.items[u].val;
    }

    pub fn has(key: *const JsValue): bool {
        return assocIndexOf(_.data.items, key) > -1;
    }

    pub fn set(*_, key: *const JsValue, val: *const JsValue): EqualError!void {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) {
            _.data.append(_.alloc, ValAssoc { key: key, val: val }) catch return EqualError.OutOfMemory;
            _.size += 1;
        } else {
            const u: usize = @intCast(idx);
            _.data.items[u].val = val;
        }
    }
}

/// Lodash `MapCache` — hybrid cache separating string, primitive, and object keys.
pub struct MapCache {
    alloc: std.mem.Allocator,
    string_hash: Hash,
    prim_buckets: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(ValAssoc)),
    obj_map: ListCache,
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): MapCache {
        return MapCache {
            alloc: alloc,
            string_hash: Hash.init(alloc),
            prim_buckets: .{},
            obj_map: ListCache.init(alloc),
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.string_hash.deinit();
        let it = _.prim_buckets.valueIterator();
        while (bucket := it.next()) {
            bucket.deinit(_.alloc);
        }
        _.prim_buckets.deinit(_.alloc);
        _.obj_map.deinit();
        _.size = 0;
    }

    pub fn clear(*_) {
        _.string_hash.clear();
        let it = _.prim_buckets.valueIterator();
        while (bucket := it.next()) {
            bucket.deinit(_.alloc);
        }
        _.prim_buckets.clearRetainingCapacity();
        _.obj_map.clear();
        _.size = 0;
    }

    pub fn has(key: *const JsValue): bool {
        switch (key.*) {
            .str_val => |s| return _.string_hash.has(s),
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitive(key);
            if (bucket := _.prim_buckets.get(h)) {
                return assocIndexOf(bucket.items, key) > -1;
            }
            return false;
        }
        return _.obj_map.has(key);
    }

    pub fn get(key: *const JsValue): (*const JsValue)? {
        switch (key.*) {
            .str_val => |s| return _.string_hash.get(s),
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitive(key);
            if (bucket := _.prim_buckets.get(h)) {
                const idx = assocIndexOf(bucket.items, key);
                if (idx >= 0) {
                    const u: usize = @intCast(idx);
                    return bucket.items[u].val;
                }
            }
            return null;
        }
        return _.obj_map.get(key);
    }

    pub fn set(*_, key: *const JsValue, val: *const JsValue): EqualError!void {
        switch (key.*) {
            .str_val => |s| {
                const prev = _.string_hash.size;
                try _.string_hash.set(s, val);
                if (_.string_hash.size != prev) { _.size += 1; }
                return;
            },
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitive(key);
            const gop = _.prim_buckets.getOrPut(_.alloc, h) catch return EqualError.OutOfMemory;
            if (!gop.found_existing) { gop.value_ptr.* = .{}; }
            const idx = assocIndexOf(gop.value_ptr.items, key);
            if (idx < 0) {
                gop.value_ptr.append(_.alloc, ValAssoc { key: key, val: val }) catch return EqualError.OutOfMemory;
                _.size += 1;
            } else {
                const u: usize = @intCast(idx);
                gop.value_ptr.items[u].val = val;
            }
            return;
        }
        const prev = _.obj_map.size;
        try _.obj_map.set(key, val);
        if (_.obj_map.size != prev) { _.size += 1; }
    }

    pub fn delete(*_, key: *const JsValue): bool {
        switch (key.*) {
            .str_val => |s| {
                const ok = _.string_hash.delete(s);
                if (ok && _.size > 0) { _.size -= 1; }
                return ok;
            },
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitive(key);
            if (bucket := _.prim_buckets.getPtr(h)) {
                const idx = assocIndexOf(bucket.items, key);
                if (idx >= 0) {
                    const u: usize = @intCast(idx);
                    * = bucket.orderedRemove(u);
                    if (_.size > 0) { _.size -= 1; }
                    return true;
                }
            }
            return false;
        }
        const ok = _.obj_map.delete(key);
        if (ok && _.size > 0) { _.size -= 1; }
        return ok;
    }
}

/// Lodash `SetCache` — set wrapper around `MapCache`.
pub struct SetCache {
    data: MapCache,

    pub static fn init(alloc: std.mem.Allocator): SetCache {
        return SetCache { data: MapCache.init(alloc) };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn add(*_, val: *const JsValue): EqualError!void {
        try _.data.set(val, val);
    }

    pub fn has(val: *const JsValue): bool {
        return _.data.has(val);
    }

    pub fn size(): usize {
        return _.data.size;
    }
}

/// Compact index set used by `equalArrays` when `COMPARE_UNORDERED_FLAG` is set.
pub struct IndexSetCache {
    alloc: std.mem.Allocator,
    small: [64]usize,
    small_len: usize,
    use_map: bool,
    map: std.AutoHashMapUnmanaged(usize, void),

    pub static fn init(alloc: std.mem.Allocator): IndexSetCache {
        return IndexSetCache {
            alloc: alloc,
            small: undefined,
            small_len: 0,
            use_map: false,
            map: .{},
        };
    }

    pub fn deinit(*_) {
        _.map.deinit(_.alloc);
    }

    pub fn has(idx: usize): bool {
        if (_.use_map) return _.map.contains(idx);
        for (i of 0.._.small_len) {
            if (_.small[i] == idx) return true;
        }
        return false;
    }

    pub fn add(*_, idx: usize): EqualError!void {
        if (_.has(idx)) return;
        if (!_.use_map && _.small_len < 64) {
            _.small[_.small_len] = idx;
            _.small_len += 1;
            return;
        }
        if (!_.use_map) {
            _.use_map = true;
            for (i of 0.._.small_len) {
                _.map.put(_.alloc, _.small[i], {}) catch return EqualError.OutOfMemory;
            }
        }
        _.map.put(_.alloc, idx, {}) catch return EqualError.OutOfMemory;
    }
}

/// Lodash `Stack` — tracks visited object pointer pairs during recursive deep comparison
/// to prevent infinite recursion on circular references. Automatically switches from linear
/// `list` storage to `hash_map` at `LARGE_ARRAY_SIZE - 1` (199).
pub struct Stack {
    alloc: std.mem.Allocator,
    list: std.ArrayListUnmanaged(PtrAssoc),
    hash_map: std.AutoHashMapUnmanaged(usize, usize),
    use_map: bool,
    size: usize,

    pub static fn init(alloc: std.mem.Allocator): Stack {
        return Stack {
            alloc: alloc,
            list: .empty,
            hash_map: .{},
            use_map: false,
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.list.deinit(_.alloc);
        _.hash_map.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.list.clearRetainingCapacity();
        _.hash_map.clearRetainingCapacity();
        _.use_map = false;
        _.size = 0;
    }

    pub fn get(key: *const JsValue): (*const JsValue)? {
        const k = ptrKey(key);
        if (_.use_map) {
            if (v := _.hash_map.get(k)) {
                return unsafe { @ptrFromInt(v) };
            }
            return null;
        }
        const idx = ptrAssocIndexOf(_.list.items, k);
        if (idx < 0) return null;
        const u: usize = @intCast(idx);
        return unsafe { @ptrFromInt(_.list.items[u].val) };
    }

    pub fn has(key: *const JsValue): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, key: *const JsValue, val: *const JsValue): EqualError!void {
        const k = ptrKey(key);
        const v = ptrKey(val);
        if (!_.use_map && _.list.items.len >= LARGE_ARRAY_SIZE - 1) {
            _.use_map = true;
            for (entry of _.list.items) {
                _.hash_map.put(_.alloc, entry.key, entry.val) catch return EqualError.OutOfMemory;
            }
            _.list.clearRetainingCapacity();
        }
        if (_.use_map) {
            const existed = _.hash_map.contains(k);
            _.hash_map.put(_.alloc, k, v) catch return EqualError.OutOfMemory;
            if (!existed) { _.size += 1; }
            return;
        }
        const idx = ptrAssocIndexOf(_.list.items, k);
        if (idx < 0) {
            _.list.append(_.alloc, PtrAssoc { key: k, val: v }) catch return EqualError.OutOfMemory;
            _.size += 1;
        } else {
            const u: usize = @intCast(idx);
            _.list.items[u].val = v;
        }
    }

    pub fn delete(*_, key: *const JsValue): bool {
        const k = ptrKey(key);
        if (_.use_map) {
            const ok = _.hash_map.remove(k);
            if (ok && _.size > 0) { _.size -= 1; }
            return ok;
        }
        const idx = ptrAssocIndexOf(_.list.items, k);
        if (idx < 0) return false;
        const u: usize = @intCast(idx);
        if (u == _.list.items.len - 1) {
            * = _.list.pop();
        } else {
            * = _.list.orderedRemove(u);
        }
        if (_.size > 0) { _.size -= 1; }
        return true;
    }
}

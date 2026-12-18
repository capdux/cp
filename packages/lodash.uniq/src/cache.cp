// lodash.uniq internal cache structures: Hash, ListCache, MapCache, SetCache & SameValueZero
const std = @import("std");

pub const LARGE_ARRAY_SIZE: usize = 200;
pub const HASH_UNDEFINED_TAG: u8 = 0xFF;

pub const CacheError = error {
    OutOfMemory,
};

pub union(enum) JsVal {
    undefined_val: void,
    null_val: void,
    bool_val: bool,
    num_val: f64,
    int_val: i64,
    str_val: []const u8,
    sym_val: u64,
    obj_id: u64,
    func_id: u64,

    pub static fn undef(): JsVal { return JsVal { undefined_val: {} }; }
    pub static fn nullVal(): JsVal { return JsVal { null_val: {} }; }
    pub static fn fromBool(b: bool): JsVal { return JsVal { bool_val: b }; }
    pub static fn fromNum(n: f64): JsVal { return JsVal { num_val: n }; }
    pub static fn fromInt(n: i64): JsVal { return JsVal { int_val: n }; }
    pub static fn fromStr(s: []const u8): JsVal { return JsVal { str_val: s }; }
    pub static fn fromSym(id: u64): JsVal { return JsVal { sym_val: id }; }
    pub static fn fromObj(id: u64): JsVal { return JsVal { obj_id: id }; }
    pub static fn fromFunc(id: u64): JsVal { return JsVal { func_id: id }; }

    pub fn isNaN(): bool {
        return switch (_) {
            .num_val => |n| std.math.isNan(n),
            else => false,
        };
    }

    pub fn asFloat(): f64? {
        return switch (_) {
            .num_val => |n| n,
            .int_val => |i| @floatFromInt(i),
            else => null,
        };
    }

    pub fn isUndefined(): bool {
        return switch (_) {
            .undefined_val => true,
            else => false,
        };
    }

    pub fn isNull(): bool {
        return switch (_) {
            .null_val => true,
            else => false,
        };
    }

    pub fn normalizeZero(): JsVal {
        return switch (_) {
            .num_val => |n| if (n == 0.0) JsVal { num_val: 0.0 } else _.*,
            else => _.*,
        };
    }
}

/// Performs a SameValueZero comparison between two values to determine if they are equivalent.
/// NaN equals NaN, and +0 equals -0.
pub fn eq(value: JsVal, other: JsVal): bool {
    // Handle cross-comparison of int_val and num_val as JS Numbers
    if (fa := value.asFloat()) {
        if (fb := other.asFloat()) {
            if (std.math.isNan(fa) && std.math.isNan(fb)) return true;
            return fa == fb;
        }
        return false;
    }
    return switch (value) {
        .undefined_val => switch (other) { .undefined_val => true, else => false },
        .null_val => switch (other) { .null_val => true, else => false },
        .bool_val => |a| switch (other) { .bool_val => |b| a == b, else => false },
        .str_val => |a| switch (other) { .str_val => |b| std.mem.eql(u8, a, b), else => false },
        .sym_val => |a| switch (other) { .sym_val => |b| a == b, else => false },
        .obj_id => |a| switch (other) { .obj_id => |b| a == b, else => false },
        .func_id => |a| switch (other) { .func_id => |b| a == b, else => false },
        .num_val => false,
        .int_val => false,
    };
}

pub fn baseIsNaN(value: JsVal): bool {
    return value.isNaN();
}

pub fn isObject(value: JsVal): bool {
    return switch (value) {
        .obj_id, .func_id => true,
        else => false,
    };
}

pub fn isFunction(value: JsVal): bool {
    return switch (value) {
        .func_id => true,
        else => false,
    };
}

pub fn isKeyable(value: JsVal): bool {
    return switch (value) {
        .str_val, .num_val, .int_val, .bool_val, .sym_val, .null_val, .undefined_val => true,
        .obj_id, .func_id => false,
    };
}

pub fn isStringKey(value: JsVal): bool {
    return switch (value) {
        .str_val => true,
        else => false,
    };
}

/// Computes a 64-bit hash key for keyable primitive values (SameValueZero-consistent).
pub fn hashPrimitiveKey(value: JsVal): u64 {
    let hasher = std.hash.Wyhash.init(0x9e3779b97f4a7c15);
    switch (value) {
        .undefined_val => {
            const tag: [1]u8 = [1];
            hasher.update(tag[0..1]);
        },
        .null_val => {
            const tag: [1]u8 = [2];
            hasher.update(tag[0..1]);
        },
        .bool_val => |b| {
            const tag: [2]u8 = [3, if (b) 1 else 0];
            hasher.update(tag[0..2]);
        },
        .num_val => |n| {
            const tag: [1]u8 = [4];
            hasher.update(tag[0..1]);
            const norm: f64 = if (std.math.isNan(n)) std.math.nan(f64) else if (n == 0.0) 0.0 else n;
            const bits: u64 = if (std.math.isNan(norm)) 0x7ff8000000000000 else @bitCast(norm);
            hasher.update(std.mem.asBytes(&bits));
        },
        .int_val => |i| {
            const tag: [1]u8 = [4];
            hasher.update(tag[0..1]);
            const as_f: f64 = @floatFromInt(i);
            const norm: f64 = if (as_f == 0.0) 0.0 else as_f;
            const bits: u64 = @bitCast(norm);
            hasher.update(std.mem.asBytes(&bits));
        },
        .str_val => |s| {
            const tag: [1]u8 = [5];
            hasher.update(tag[0..1]);
            hasher.update(s);
        },
        .sym_val => |id| {
            const tag: [1]u8 = [6];
            hasher.update(tag[0..1]);
            hasher.update(std.mem.asBytes(&id));
        },
        .obj_id => |id| {
            const tag: [1]u8 = [7];
            hasher.update(tag[0..1]);
            hasher.update(std.mem.asBytes(&id));
        },
        .func_id => |id| {
            const tag: [1]u8 = [8];
            hasher.update(tag[0..1]);
            hasher.update(std.mem.asBytes(&id));
        },
    }
    return hasher.final();
}

pub struct AssocEntry {
    key: JsVal,
    val: JsVal,
}

/// Gets the index at which `key` is found in `entries` using SameValueZero `eq`.
pub fn assocIndexOf(entries: []const AssocEntry, key: JsVal): isize {
    let length = entries.len;
    while (length > 0) {
        length -= 1;
        if (eq(entries[length].key, key)) {
            return @intCast(length);
        }
    }
    return -1;
}

/// Lodash `Hash` cache — string-keyed hash map with undefined sentinel support.
pub struct Hash {
    alloc: std.mem.Allocator,
    data: std.StringHashMapUnmanaged(JsVal),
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
        const removed = _.data.remove(key);
        if (removed && _.size > 0) {
            _.size -= 1;
        }
        return removed;
    }

    pub fn get(key: []const u8): JsVal? {
        return _.data.get(key);
    }

    pub fn has(key: []const u8): bool {
        return _.data.contains(key);
    }

    pub fn set(*_, key: []const u8, value: JsVal): CacheError!void {
        const existed = _.data.contains(key);
        _.data.put(_.alloc, key, value) catch return CacheError.OutOfMemory;
        if (!existed) {
            _.size += 1;
        }
    }
}

/// Lodash `ListCache` — association list cache using SameValueZero equality.
pub struct ListCache {
    alloc: std.mem.Allocator,
    data: std.ArrayListUnmanaged(AssocEntry),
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

    pub fn delete(*_, key: JsVal): bool {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return false;
        const u: usize = @intCast(idx);
        const last = _.data.items.len - 1;
        if (u == last) {
            * = _.data.pop();
        } else {
            * = _.data.orderedRemove(u);
        }
        _.size -= 1;
        return true;
    }

    pub fn get(key: JsVal): JsVal? {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return null;
        const u: usize = @intCast(idx);
        return _.data.items[u].val;
    }

    pub fn has(key: JsVal): bool {
        return assocIndexOf(_.data.items, key) > -1;
    }

    pub fn set(*_, key: JsVal, value: JsVal): CacheError!void {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) {
            _.data.append(_.alloc, AssocEntry { key: key, val: value }) catch return CacheError.OutOfMemory;
            _.size += 1;
        } else {
            const u: usize = @intCast(idx);
            _.data.items[u].val = value;
        }
    }
}

/// Lodash `MapCache` — hybrid cache routing string keys to `Hash`, primitive keyables to
/// a u64-hashed bucket map, and non-keyable objects to `ListCache` (with O(1) hash index).
pub struct MapCache {
    alloc: std.mem.Allocator,
    string_hash: Hash,
    prim_buckets: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(AssocEntry)),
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

    pub fn has(key: JsVal): bool {
        switch (key) {
            .str_val => |s| return _.string_hash.has(s),
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitiveKey(key);
            if (bucket := _.prim_buckets.get(h)) {
                return assocIndexOf(bucket.items, key) > -1;
            }
            return false;
        }
        return _.obj_map.has(key);
    }

    pub fn get(key: JsVal): JsVal? {
        switch (key) {
            .str_val => |s| return _.string_hash.get(s),
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitiveKey(key);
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

    pub fn set(*_, key: JsVal, value: JsVal): CacheError!void {
        switch (key) {
            .str_val => |s| {
                const prev = _.string_hash.size;
                try _.string_hash.set(s, value);
                if (_.string_hash.size != prev) { _.size += 1; }
                return;
            },
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitiveKey(key);
            const gop = _.prim_buckets.getOrPut(_.alloc, h) catch return CacheError.OutOfMemory;
            if (!gop.found_existing) {
                gop.value_ptr.* = .empty;
            }
            const idx = assocIndexOf(gop.value_ptr.items, key);
            if (idx < 0) {
                gop.value_ptr.append(_.alloc, AssocEntry { key: key, val: value }) catch return CacheError.OutOfMemory;
                _.size += 1;
            } else {
                const u: usize = @intCast(idx);
                gop.value_ptr.items[u].val = value;
            }
            return;
        }
        const prev = _.obj_map.size;
        try _.obj_map.set(key, value);
        if (_.obj_map.size != prev) { _.size += 1; }
    }

    pub fn delete(*_, key: JsVal): bool {
        switch (key) {
            .str_val => |s| {
                const ok = _.string_hash.delete(s);
                if (ok && _.size > 0) { _.size -= 1; }
                return ok;
            },
            else => {},
        }
        if (isKeyable(key)) {
            const h = hashPrimitiveKey(key);
            if (bucket := _.prim_buckets.getPtr(h)) {
                const idx = assocIndexOf(bucket.items, key);
                if (idx >= 0) {
                    * = bucket.orderedRemove(@intCast(idx));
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

/// Lodash `SetCache` — set backed by `MapCache` for O(1) large-array deduplication.
pub struct SetCache {
    data: MapCache,

    pub static fn init(alloc: std.mem.Allocator): SetCache {
        return SetCache { data: MapCache.init(alloc) };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, values: []const JsVal): CacheError!SetCache {
        let sc = SetCache.init(alloc);
        errdefer sc.deinit();
        for (v of values) {
            try sc.add(v);
        }
        return sc;
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn add(*_, value: JsVal): CacheError!void {
        try _.data.set(value, JsVal.undef());
    }

    pub fn push(*_, value: JsVal): CacheError!void {
        try _.add(value);
    }

    pub fn has(value: JsVal): bool {
        return _.data.has(value);
    }

    pub fn size(): usize {
        return _.data.size;
    }
}

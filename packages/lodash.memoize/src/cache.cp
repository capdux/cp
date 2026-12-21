// lodash.memoize internal cache structures: Hash, ListCache, MapCache, CacheStore & SameValueZero
const std = @import("std");

/// Used to stand-in for `undefined` hash values.
pub const HASH_UNDEFINED: []const u8 = "__lodash_hash_undefined__";

pub const MemoizeError = error {
    OutOfMemory,
    ExpectedFunction,
    KeyNotString,
};

pub enum ValTag: u8 {
    undefined_val = 0,
    null_val = 1,
    bool_val = 2,
    num_val = 3,
    int_val = 4,
    str_val = 5,
    sym_val = 6,
    obj_val = 7,
    func_val = 8,
}

pub struct JsVal {
    tag: ValTag = .undefined_val,
    bool_data: bool = false,
    num_data: f64 = 0.0,
    int_data: i64 = 0,
    str_data: []const u8 = "",
    id_data: u64 = 0,

    pub static fn undef(): JsVal { return JsVal { tag: .undefined_val }; }
    pub static fn nullVal(): JsVal { return JsVal { tag: .null_val }; }
    pub static fn fromBool(b: bool): JsVal { return JsVal { tag: .bool_val, bool_data: b }; }
    pub static fn fromNum(n: f64): JsVal { return JsVal { tag: .num_val, num_data: n }; }
    pub static fn fromInt(n: i64): JsVal { return JsVal { tag: .int_val, int_data: n }; }
    pub static fn fromStr(s: []const u8): JsVal { return JsVal { tag: .str_val, str_data: s }; }
    pub static fn fromSym(id: u64): JsVal { return JsVal { tag: .sym_val, id_data: id }; }
    pub static fn fromObj(id: u64): JsVal { return JsVal { tag: .obj_val, id_data: id }; }
    pub static fn fromFunc(id: u64): JsVal { return JsVal { tag: .func_val, id_data: id }; }

    pub fn isUndefined(): bool { return _.tag == .undefined_val; }
    pub fn isNull(): bool { return _.tag == .null_val; }
    pub fn isNaN(): bool { return _.tag == .num_val && std.math.isNan(_.num_data); }

    pub fn asFloat(): f64? {
        if (_.tag == .num_val) return _.num_data;
        if (_.tag == .int_val) return @floatFromInt(_.int_data);
        return null;
    }
}

pub struct AssocEntry {
    key: JsVal,
    value: JsVal,
}

/// Performs a SameValueZero comparison between two values.
/// NaN equals NaN, and +0 equals -0.
pub fn eq(value: JsVal, other: JsVal): bool {
    if (fa := value.asFloat()) {
        if (fb := other.asFloat()) {
            if (std.math.isNan(fa) && std.math.isNan(fb)) return true;
            return fa == fb;
        }
        return false;
    }
    if (value.tag != other.tag) return false;
    return switch (value.tag) {
        .undefined_val => true,
        .null_val => true,
        .bool_val => value.bool_data == other.bool_data,
        .str_val => std.mem.eql(u8, value.str_data, other.str_data),
        .sym_val, .obj_val, .func_val => value.id_data == other.id_data,
        else => false,
    };
}

/// Checks if `value` is the language type of `Object`.
pub fn isObject(value: JsVal): bool {
    return value.tag == .obj_val || value.tag == .func_val;
}

/// Checks if `value` is classified as a `Function` object.
pub fn isFunction(value: JsVal): bool {
    return value.tag == .func_val;
}

/// Checks if `value` is a host object in IE < 9 (always false for native CP values).
pub fn isHostObject(value: JsVal): bool {
    * = value;
    return false;
}

/// Checks if `value` is suitable for use as unique object key in `MapCache`.
pub fn isKeyable(value: JsVal): bool {
    return switch (value.tag) {
        .str_val => !std.mem.eql(u8, value.str_data, "__proto__"),
        .num_val, .int_val, .bool_val, .sym_val => true,
        .null_val, .undefined_val => true,
        else => false,
    };
}

/// Checks if `func` has its source masked (native CP functions are never masked).
pub fn isMasked(value: JsVal): bool {
    * = value;
    return false;
}

/// Converts a `JsVal` function descriptor to its diagnostic source tag.
pub fn toSource(value: JsVal, buf: []u8): []const u8 {
    if (value.tag == .func_val) {
        return std.fmt.bufPrint(buf, "function fn_{d}() {{ [native code] }}", .{value.id_data}) catch "";
    }
    return "";
}

/// The base implementation of `isNative` checking native function descriptors.
pub fn baseIsNative(value: JsVal): bool {
    if (!isObject(value) || isMasked(value)) return false;
    return isFunction(value) && !isHostObject(value);
}

/// Gets the index at which `key` is found in `array` of key-value pairs using `eq`.
pub fn assocIndexOf(array: []const AssocEntry, key: JsVal): isize {
    let i = array.len;
    while (i > 0) {
        i -= 1;
        if (eq(array[i].key, key)) return @intCast(i);
    }
    return -1;
}

/// Formats a keyable non-string primitive into a canonical hash key string.
pub fn formatPrimitiveKey(key: JsVal, buf: []u8): []const u8 {
    return switch (key.tag) {
        .undefined_val => "u:undefined",
        .null_val => "n:null",
        .bool_val => if (key.bool_data) "b:true" else "b:false",
        .int_val => std.fmt.bufPrint(buf, "d:{d}", .{key.int_data}) catch "d:0",
        .num_val => blk: {
            if (std.math.isNan(key.num_data)) break :blk "f:NaN";
            const norm = if (key.num_data == 0.0) 0.0 else key.num_data;
            if (@floor(norm) == norm && norm >= -9007199254740991.0 && norm <= 9007199254740991.0) {
                const as_i: i64 = @intFromFloat(norm);
                break :blk std.fmt.bufPrint(buf, "d:{d}", .{as_i}) catch "d:0";
            }
            break :blk std.fmt.bufPrint(buf, "f:{d}", .{norm}) catch "f:0";
        },
        .sym_val => std.fmt.bufPrint(buf, "y:{d}", .{key.id_data}) catch "y:0",
        .str_val => key.str_data,
        else => "",
    };
}

/// Creates a hash object storing string-keyed `JsVal` entries, with sentinel
/// handling for `undefined` values so `has()` distinguishes absent vs undefined.
pub struct Hash {
    data: std.StringHashMapUnmanaged(JsVal),
    alloc: std.mem.Allocator,
    size: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): Hash {
        return Hash { data: .{}, alloc: alloc, size: 0 };
    }

    pub static fn fromEntries(alloc: std.mem.Allocator, entries: []const AssocEntry): !Hash {
        let h = Hash.init(alloc);
        errdefer h.deinit();
        for (e of entries) {
            if (e.key.tag == .str_val) {
                try h.set(e.key.str_data, e.value);
            }
        }
        return h;
    }

    pub fn deinit(*_) {
        _.clear();
        _.data.deinit(_.alloc);
    }

    /// Removes all key-value entries from the hash.
    pub fn clear(*_) {
        let it = _.data.keyIterator();
        while (k := it.next()) {
            unsafe { _.alloc.free(k.*); }
        }
        _.data.clearRetainingCapacity();
        _.size = 0;
    }

    /// Removes `key` and its value from the hash.
    pub fn delete(*_, key: []const u8): bool {
        if (kv := _.data.fetchRemove(key)) {
            unsafe { _.alloc.free(kv.key); }
            if (_.size > 0) _.size -= 1;
            return true;
        }
        return false;
    }

    /// Gets the hash value for `key`.
    pub fn get(key: []const u8): JsVal? {
        return _.data.get(key);
    }

    /// Checks if a hash value for `key` exists.
    pub fn has(key: []const u8): bool {
        return _.data.contains(key);
    }

    /// Sets the hash `key` to `value`.
    pub fn set(*_, key: []const u8, value: JsVal): !void {
        if (ptr := _.data.getPtr(key)) {
            ptr.* = value;
            return;
        }
        const owned = unsafe { _.alloc.dupe(u8, key) } catch return MemoizeError.OutOfMemory;
        _.data.put(_.alloc, owned, value) catch {
            unsafe { _.alloc.free(owned); }
            return MemoizeError.OutOfMemory;
        };
        _.size += 1;
    }
}

/// Creates a list cache object using linear `assocIndexOf` with SameValueZero equality.
pub struct ListCache {
    data: std.ArrayListUnmanaged(AssocEntry),
    alloc: std.mem.Allocator,
    size: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ListCache {
        return ListCache { data: .empty, alloc: alloc, size: 0 };
    }

    pub static fn fromEntries(alloc: std.mem.Allocator, entries: []const AssocEntry): !ListCache {
        let lc = ListCache.init(alloc);
        errdefer lc.deinit();
        for (e of entries) {
            try lc.set(e.key, e.value);
        }
        return lc;
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        _.size = 0;
    }

    /// Removes all key-value entries from the list cache.
    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
        _.size = 0;
    }

    /// Removes `key` and its value from the list cache.
    pub fn delete(*_, key: JsVal): bool {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return false;
        const u: usize = @intCast(idx);
        * = _.data.orderedRemove(u);
        _.size = _.data.items.len;
        return true;
    }

    /// Gets the list cache value for `key`.
    pub fn get(key: JsVal): JsVal? {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) return null;
        const u: usize = @intCast(idx);
        return _.data.items[u].value;
    }

    /// Checks if a list cache value for `key` exists.
    pub fn has(key: JsVal): bool {
        return assocIndexOf(_.data.items, key) > -1;
    }

    /// Sets the list cache `key` to `value`.
    pub fn set(*_, key: JsVal, value: JsVal): !void {
        const idx = assocIndexOf(_.data.items, key);
        if (idx < 0) {
            _.data.append(_.alloc, AssocEntry { key: key, value: value }) catch return MemoizeError.OutOfMemory;
            _.size = _.data.items.len;
        } else {
            const u: usize = @intCast(idx);
            _.data.items[u].value = value;
        }
    }
}

/// Creates a map cache object to store key-value pairs across three specialized buckets:
/// `string_hash` for strings, `prim_hash` for keyable primitives, and `map_list` for objects.
pub struct MapCache {
    string_hash: Hash,
    prim_hash: Hash,
    map_list: ListCache,
    size: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): MapCache {
        return MapCache {
            string_hash: Hash.init(alloc),
            prim_hash: Hash.init(alloc),
            map_list: ListCache.init(alloc),
            size: 0,
        };
    }

    pub static fn fromEntries(alloc: std.mem.Allocator, entries: []const AssocEntry): !MapCache {
        let mc = MapCache.init(alloc);
        errdefer mc.deinit();
        for (e of entries) {
            try mc.set(e.key, e.value);
        }
        return mc;
    }

    pub fn deinit(*_) {
        _.string_hash.deinit();
        _.prim_hash.deinit();
        _.map_list.deinit();
        _.size = 0;
    }

    /// Removes all key-value entries from the map.
    pub fn clear(*_) {
        _.string_hash.clear();
        _.prim_hash.clear();
        _.map_list.clear();
        _.size = 0;
    }

    /// Removes `key` and its value from the map.
    pub fn delete(*_, key: JsVal): bool {
        let removed = false;
        if (isKeyable(key)) {
            if (key.tag == .str_val) {
                removed = _.string_hash.delete(key.str_data);
            } else {
                let buf: [64]u8 = undefined;
                removed = _.prim_hash.delete(formatPrimitiveKey(key, &buf));
            }
        } else {
            removed = _.map_list.delete(key);
        }
        if (removed && _.size > 0) _.size -= 1;
        return removed;
    }

    /// Gets the map value for `key`.
    pub fn get(key: JsVal): JsVal? {
        if (isKeyable(key)) {
            if (key.tag == .str_val) return _.string_hash.get(key.str_data);
            let buf: [64]u8 = undefined;
            return _.prim_hash.get(formatPrimitiveKey(key, &buf));
        }
        return _.map_list.get(key);
    }

    /// Checks if a map value for `key` exists.
    pub fn has(key: JsVal): bool {
        if (isKeyable(key)) {
            if (key.tag == .str_val) return _.string_hash.has(key.str_data);
            let buf: [64]u8 = undefined;
            return _.prim_hash.has(formatPrimitiveKey(key, &buf));
        }
        return _.map_list.has(key);
    }

    /// Sets the map `key` to `value`.
    pub fn set(*_, key: JsVal, value: JsVal): !void {
        const existed = _.has(key);
        if (isKeyable(key)) {
            if (key.tag == .str_val) {
                try _.string_hash.set(key.str_data, value);
            } else {
                let buf: [64]u8 = undefined;
                try _.prim_hash.set(formatPrimitiveKey(key, &buf), value);
            }
        } else {
            try _.map_list.set(key, value);
        }
        if (!existed) _.size += 1;
    }
}

pub enum CacheKind: u8 {
    map_cache = 0,
    list_cache = 1,
    hash_cache = 2,
}

/// Pluggable cache backend mirroring `memoize.Cache = MapCache` (or `ListCache` / `Hash`).
pub struct CacheStore {
    kind: CacheKind,
    map_cache: MapCache,
    list_cache: ListCache,
    hash_cache: Hash,

    pub static fn init(alloc: std.mem.Allocator, kind: CacheKind): CacheStore {
        return CacheStore {
            kind: kind,
            map_cache: MapCache.init(alloc),
            list_cache: ListCache.init(alloc),
            hash_cache: Hash.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.map_cache.deinit();
        _.list_cache.deinit();
        _.hash_cache.deinit();
    }

    pub fn len(): usize {
        return switch (_.kind) {
            .map_cache => _.map_cache.size,
            .list_cache => _.list_cache.size,
            .hash_cache => _.hash_cache.size,
        };
    }

    pub fn clear(*_) {
        switch (_.kind) {
            .map_cache => _.map_cache.clear(),
            .list_cache => _.list_cache.clear(),
            .hash_cache => _.hash_cache.clear(),
        }
    }

    pub fn has(key: JsVal): bool {
        return switch (_.kind) {
            .map_cache => _.map_cache.has(key),
            .list_cache => _.list_cache.has(key),
            .hash_cache => blk: {
                let buf: [64]u8 = undefined;
                const k = if (key.tag == .str_val) key.str_data else formatPrimitiveKey(key, &buf);
                break :blk _.hash_cache.has(k);
            },
        };
    }

    pub fn get(key: JsVal): JsVal? {
        return switch (_.kind) {
            .map_cache => _.map_cache.get(key),
            .list_cache => _.list_cache.get(key),
            .hash_cache => blk: {
                let buf: [64]u8 = undefined;
                const k = if (key.tag == .str_val) key.str_data else formatPrimitiveKey(key, &buf);
                break :blk _.hash_cache.get(k);
            },
        };
    }

    pub fn set(*_, key: JsVal, value: JsVal): !void {
        switch (_.kind) {
            .map_cache => try _.map_cache.set(key, value),
            .list_cache => try _.list_cache.set(key, value),
            .hash_cache => {
                let buf: [64]u8 = undefined;
                const k = if (key.tag == .str_val) key.str_data else formatPrimitiveKey(key, &buf);
                try _.hash_cache.set(k, value);
            },
        }
    }

    pub fn delete(*_, key: JsVal): bool {
        return switch (_.kind) {
            .map_cache => _.map_cache.delete(key),
            .list_cache => _.list_cache.delete(key),
            .hash_cache => blk: {
                let buf: [64]u8 = undefined;
                const k = if (key.tag == .str_val) key.str_data else formatPrimitiveKey(key, &buf);
                break :blk _.hash_cache.delete(k);
            },
        };
    }
}

// lodash.mergewith internal cache structures: Hash, ListCache, MapCache, Stack
const std = @import("std");
import {
    LARGE_ARRAY_SIZE,
    JsValue,
    eq,
    ptrKey,
} from "./types.cp";

pub struct PtrAssoc {
    pub key: usize,
    pub val: *JsValue,
}

pub fn ptrAssocIndexOf(entries: []const PtrAssoc, key: usize): usize? {
    let i = entries.len;
    while (i > 0) {
        i -= 1;
        if (entries[i].key == key) return i;
    }
    return null;
}

/// String-keyed Hash cache (`Hash`).
pub struct Hash {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMapUnmanaged(*JsValue),
    pub size: usize,

    pub static fn init(alloc: std.mem.Allocator): Hash {
        return Hash {
            alloc: alloc,
            map: .{},
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn delete(*_, key: []const u8): bool {
        if (_.map.remove(key)) {
            if (_.size > 0) _.size -= 1;
            return true;
        }
        return false;
    }

    pub fn get(key: []const u8): (*JsValue)? {
        return _.map.get(key);
    }

    pub fn has(key: []const u8): bool {
        return _.map.contains(key);
    }

    pub fn set(*_, key: []const u8, val: *JsValue): !void {
        const existed = _.map.contains(key);
        try _.map.put(_.alloc, key, val);
        if (!existed) _.size += 1;
    }
}

/// Small linear association list cache (`ListCache`), mapping pointer keys to `*JsValue`.
pub struct ListCache {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(PtrAssoc),
    pub size: usize,

    pub static fn init(alloc: std.mem.Allocator): ListCache {
        return ListCache {
            alloc: alloc,
            entries: std.ArrayListUnmanaged(PtrAssoc).empty,
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
        _.size = 0;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.size = 0;
    }

    pub fn delete(*_, key: usize): bool {
        if (idx := ptrAssocIndexOf(_.entries.items, key)) {
            let * = _.entries.orderedRemove(idx);
            _.size -= 1;
            return true;
        }
        return false;
    }

    pub fn get(key: usize): (*JsValue)? {
        if (idx := ptrAssocIndexOf(_.entries.items, key)) {
            return _.entries.items[idx].val;
        }
        return null;
    }

    pub fn has(key: usize): bool {
        return ptrAssocIndexOf(_.entries.items, key) != null;
    }

    pub fn set(*_, key: usize, val: *JsValue): !void {
        if (idx := ptrAssocIndexOf(_.entries.items, key)) {
            _.entries.items[idx].val = val;
        } else {
            try _.entries.append(_.alloc, PtrAssoc { key: key, val: val });
            _.size += 1;
        }
    }
}

/// Hash-table backed cache for larger key sets (`MapCache`).
pub struct MapCache {
    pub alloc: std.mem.Allocator,
    pub ptr_map: std.AutoHashMapUnmanaged(usize, *JsValue),
    pub str_hash: Hash,
    pub size: usize,

    pub static fn init(alloc: std.mem.Allocator): MapCache {
        return MapCache {
            alloc: alloc,
            ptr_map: .{},
            str_hash: Hash.init(alloc),
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.ptr_map.deinit(_.alloc);
        _.str_hash.deinit();
        _.size = 0;
    }

    pub fn clear(*_) {
        _.ptr_map.clearRetainingCapacity();
        _.str_hash.clear();
        _.size = 0;
    }

    pub fn deletePtr(*_, key: usize): bool {
        if (_.ptr_map.remove(key)) {
            if (_.size > 0) _.size -= 1;
            return true;
        }
        return false;
    }

    pub fn getPtr(key: usize): (*JsValue)? {
        return _.ptr_map.get(key);
    }

    pub fn hasPtr(key: usize): bool {
        return _.ptr_map.contains(key);
    }

    pub fn setPtr(*_, key: usize, val: *JsValue): !void {
        const existed = _.ptr_map.contains(key);
        try _.ptr_map.put(_.alloc, key, val);
        if (!existed) _.size += 1;
    }

    pub fn getStr(key: []const u8): (*JsValue)? {
        return _.str_hash.get(key);
    }

    pub fn setStr(*_, key: []const u8, val: *JsValue): !void {
        const existed = _.str_hash.has(key);
        try _.str_hash.set(key, val);
        if (!existed) _.size += 1;
    }
}

/// Circular-reference tracking `Stack` used by `baseMerge` and `baseMergeDeep`.
/// Starts as a `ListCache` and automatically promotes to `MapCache` when `size >= LARGE_ARRAY_SIZE - 1`.
pub struct Stack {
    pub alloc: std.mem.Allocator,
    pub list: ListCache,
    pub map: MapCache,
    pub using_map: bool,
    pub size: usize,

    pub static fn init(alloc: std.mem.Allocator): Stack {
        return Stack {
            alloc: alloc,
            list: ListCache.init(alloc),
            map: MapCache.init(alloc),
            using_map: false,
            size: 0,
        };
    }

    pub fn deinit(*_) {
        _.list.deinit();
        _.map.deinit();
        _.size = 0;
    }

    pub fn clear(*_) {
        _.list.clear();
        _.map.clear();
        _.using_map = false;
        _.size = 0;
    }

    pub fn delete(*_, key: *const JsValue): bool {
        const k = ptrKey(key);
        const ok = if (_.using_map) _.map.deletePtr(k) else _.list.delete(k);
        if (ok && _.size > 0) _.size -= 1;
        return ok;
    }

    pub fn get(key: *const JsValue): (*JsValue)? {
        const k = ptrKey(key);
        return if (_.using_map) _.map.getPtr(k) else _.list.get(k);
    }

    pub fn has(key: *const JsValue): bool {
        const k = ptrKey(key);
        return if (_.using_map) _.map.hasPtr(k) else _.list.has(k);
    }

    pub fn set(*_, key: *const JsValue, val: *JsValue): !void {
        const k = ptrKey(key);
        if (!_.using_map && _.list.size >= LARGE_ARRAY_SIZE - 1) {
            for (e of _.list.entries.items) {
                try _.map.setPtr(e.key, e.val);
            }
            _.list.clear();
            _.using_map = true;
        }
        if (_.using_map) {
            try _.map.setPtr(k, val);
            _.size = _.map.size;
        } else {
            try _.list.set(k, val);
            _.size = _.list.size;
        }
    }
}

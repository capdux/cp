// In-memory LRU + TTL store (CacheableMemory / KeyvCacheableMemory)
import { strEq } from "cap:ascii";
import { CacheableError, HashAlgorithm, hash } from "./utils.cp";
const std = @import("std");

pub struct StoredItem {
    pub key: []u8,
    pub value: []u8,
    pub expires: i64?,
    pub created: i64,
    pub last_accessed: i64,

    pub fn isExpired(current_ms: i64): bool {
        if (exp := _.expires) {
            return current_ms >= exp;
        }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

pub struct MemoryStoreOptions {
    pub ttl: u64? = null,
    pub lru_size: usize = 0,
    pub namespace: ([]const u8)? = null,
}

pub struct SetManyItem {
    pub key: []const u8,
    pub value: []const u8,
    pub ttl: u64? = null,
}

pub struct CacheableMemory {
    pub alloc: std.mem.Allocator,
    pub ttl: u64?,
    pub lru_size: usize,
    pub namespace: ([]const u8)?,
    pub items: std.ArrayListUnmanaged(StoredItem),
    pub access_tick: i64,

    pub static fn init(alloc: std.mem.Allocator, opts: MemoryStoreOptions): CacheableMemory {
        return CacheableMemory{
            .alloc = alloc,
            .ttl = opts.ttl,
            .lru_size = opts.lru_size,
            .namespace = opts.namespace,
            .items = std.ArrayListUnmanaged(StoredItem).empty,
            .access_tick = 0,
        };
    }

    pub fn deinit(*_) {
        for (*item of _.items.items) {
            item.deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
    }

    fn formatKey(alloc: std.mem.Allocator, key: []const u8): CacheableError![]u8 {
        if (ns := _.namespace) {
            if (ns.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}::{s}", .{ ns, key }) catch return CacheableError.OutOfMemory;
            }
        }
        return unsafe { alloc.dupe(u8, key) } catch return CacheableError.OutOfMemory;
    }

    fn findIndex(full_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (strEq(_.items.items[i].key, full_key)) return i;
        }
        return null;
    }

    fn evictLruIfNeeded(*_, current_ms: i64) {
        if (_.lru_size == 0) return;
        * = _.checkExpiration(current_ms);
        while (_.items.items.len >= _.lru_size and _.items.items.len > 0) {
            let oldest_idx: usize = 0;
            let oldest_tick = _.items.items[0].last_accessed;
            let i: usize = 1;
            while (i < _.items.items.len) : (i += 1) {
                if (_.items.items[i].last_accessed < oldest_tick) {
                    oldest_tick = _.items.items[i].last_accessed;
                    oldest_idx = i;
                }
            }
            let evicted = _.items.orderedRemove(oldest_idx);
            evicted.deinit(_.alloc);
        }
    }

    pub fn set(*_, key: []const u8, value: []const u8, ttl_ms: u64?, current_ms: i64): CacheableError!void {
        const full_key = try _.formatKey(_.alloc, key);
        errdefer { unsafe { _.alloc.free(full_key); } }

        const eff_ttl = ttl_ms orelse _.ttl;
        let expires: i64? = null;
        if (t := eff_ttl) {
            if (t > 0) {
                expires = current_ms + @as(i64, @intCast(t));
            }
        }
        _.access_tick += 1;

        if (idx := _.findIndex(full_key)) {
            unsafe { _.alloc.free(full_key); }
            const val_copy = unsafe { _.alloc.dupe(u8, value) } catch return CacheableError.OutOfMemory;
            unsafe { _.alloc.free(_.items.items[idx].value); }
            _.items.items[idx].value = val_copy;
            _.items.items[idx].expires = expires;
            _.items.items[idx].last_accessed = _.access_tick;
            return;
        }

        _.evictLruIfNeeded(current_ms);
        const val_copy = unsafe { _.alloc.dupe(u8, value) } catch return CacheableError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(val_copy); } }

        const entry = StoredItem{
            .key = full_key,
            .value = val_copy,
            .expires = expires,
            .created = current_ms,
            .last_accessed = _.access_tick,
        };
        _.items.append(_.alloc, entry) catch return CacheableError.OutOfMemory;
    }

    pub fn setMany(*_, batch: []const SetManyItem, current_ms: i64): CacheableError!void {
        for (it of batch) {
            try _.set(it.key, it.value, it.ttl, current_ms);
        }
    }

    fn formatKeyBuf(buf: *[1024]u8, key: []const u8): []const u8 {
        if (ns := _.namespace) {
            if (ns.len > 0 and ns.len + 2 + key.len <= buf.len) {
                @memcpy(buf[0..ns.len], ns);
                buf[ns.len] = ':';
                buf[ns.len + 1] = ':';
                @memcpy(buf[ns.len + 2 .. ns.len + 2 + key.len], key);
                return buf[0 .. ns.len + 2 + key.len];
            }
        }
        return key;
    }

    pub fn getRaw(*_, key: []const u8, current_ms: i64): StoredItem? {
        let kbuf: [1024]u8 = undefined;
        const full_key = _.formatKeyBuf(&kbuf, key);
        const idx = _.findIndex(full_key) orelse return null;
        if (_.items.items[idx].isExpired(current_ms)) {
            let expired = _.items.orderedRemove(idx);
            expired.deinit(_.alloc);
            return null;
        }
        _.access_tick += 1;
        _.items.items[idx].last_accessed = _.access_tick;
        return _.items.items[idx];
    }

    pub fn get(*_, key: []const u8, current_ms: i64): ([]const u8)? {
        if (r := _.getRaw(key, current_ms)) return r.value;
        return null;
    }

    pub fn getMany(*_, alloc: std.mem.Allocator, key_list: []const []const u8, current_ms: i64): CacheableError![]([]const u8)? {
        let out = unsafe { alloc.alloc(([]const u8)?, key_list.len) } catch return CacheableError.OutOfMemory;
        let i: usize = 0;
        while (i < key_list.len) : (i += 1) {
            out[i] = _.get(key_list[i], current_ms);
        }
        return out;
    }

    pub fn has(*_, key: []const u8, current_ms: i64): bool {
        return _.getRaw(key, current_ms) != null;
    }

    pub fn delete(*_, key: []const u8): bool {
        let kbuf: [1024]u8 = undefined;
        const full_key = _.formatKeyBuf(&kbuf, key);
        const idx = _.findIndex(full_key) orelse return false;
        let removed = _.items.orderedRemove(idx);
        removed.deinit(_.alloc);
        return true;
    }

    pub fn deleteMany(*_, key_list: []const []const u8): bool {
        let any_deleted = false;
        for (k of key_list) {
            if (_.delete(k)) any_deleted = true;
        }
        return any_deleted;
    }

    pub fn take(*_, alloc: std.mem.Allocator, key: []const u8, current_ms: i64): ([]u8)? {
        let kbuf: [1024]u8 = undefined;
        const full_key = _.formatKeyBuf(&kbuf, key);
        const idx = _.findIndex(full_key) orelse return null;
        if (_.items.items[idx].isExpired(current_ms)) {
            let expired = _.items.orderedRemove(idx);
            expired.deinit(_.alloc);
            return null;
        }
        let removed = _.items.orderedRemove(idx);
        defer removed.deinit(_.alloc);
        return unsafe { alloc.dupe(u8, removed.value) } catch return null;
    }

    pub fn checkExpiration(*_, current_ms: i64): usize {
        let removed_count: usize = 0;
        let i: usize = _.items.items.len;
        while (i > 0) {
            i -= 1;
            if (_.items.items[i].isExpired(current_ms)) {
                let expired = _.items.orderedRemove(i);
                expired.deinit(_.alloc);
                removed_count += 1;
            }
        }
        return removed_count;
    }

    pub fn clear(*_) {
        for (*item of _.items.items) {
            item.deinit(_.alloc);
        }
        _.items.clearRetainingCapacity();
    }

    pub fn size(*_, current_ms: i64): usize {
        * = _.checkExpiration(current_ms);
        return _.items.items.len;
    }

    pub fn keys(*_, alloc: std.mem.Allocator, current_ms: i64): CacheableError![][]const u8 {
        * = _.checkExpiration(current_ms);
        let out = unsafe { alloc.alloc([]const u8, _.items.items.len) } catch return CacheableError.OutOfMemory;
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            out[i] = _.items.items[i].key;
        }
        return out;
    }

    pub static fn hashKey(alloc: std.mem.Allocator, data: []const u8, alg: HashAlgorithm): CacheableError![]u8 {
        return hash(alloc, data, alg);
    }
}

pub type KeyvCacheableMemory = CacheableMemory;

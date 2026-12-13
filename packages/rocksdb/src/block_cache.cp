// packages/rocksdb/src/block_cache.cp — Sharded LRU Block Cache & TableCache implementation

const std = @import("std");
import { fnv1aHash64, bytesEqual } from "./error.cp";

pub const CACHE_SLOTS: usize = 64;

pub struct CacheSlot {
    pub occupied: bool;
    pub pinned: bool;
    pub key_hash: u64;
    pub key_buf: [32]u8;
    pub key_len: usize;
    pub val_buf: [64]u8;
    pub val_len: usize;
    pub charge: usize;
    pub last_access: u64;
}

pub struct ShardedLruCache {
    pub capacity: usize;
    pub usage: usize;
    pub pinned_usage: usize;
    pub tick: u64;
    pub hits: u64;
    pub misses: u64;
    pub evictions: u64;
    pub slots: [CACHE_SLOTS]CacheSlot;

    pub static fn init(capacity: usize): ShardedLruCache {
        let c = std.mem.zeroes(ShardedLruCache);
        c.capacity = capacity;
        return c;
    }

    pub fn insert(*_, key: []const u8, val: []const u8, charge: usize): bool {
        let h = fnv1aHash64(key);
        // Evict if needed
        while (_.capacity > 0 && _.usage + charge > _.capacity) {
            if (!_.evictOne()) { break; }
        }
        let target: (usize)? = null;
        let i: usize = 0;
        while (i < CACHE_SLOTS) {
            if (_.slots[i].occupied && _.slots[i].key_hash == h && bytesEqual(_.slots[i].key_buf[0.._.slots[i].key_len], key)) {
                _.usage -= _.slots[i].charge;
                target = i;
                break;
            }
            if (!_.slots[i].occupied && target == null) { target = i; }
            i += 1;
        }
        let idx: usize = 0;
        if (t := target) {
            idx = t;
        } else {
            if (!_.evictOne()) { return false; }
            let j: usize = 0;
            while (j < CACHE_SLOTS) {
                if (!_.slots[j].occupied) { idx = j; break; }
                j += 1;
            }
        }
        _.tick += 1;
        let kn = if (key.len < 32) key.len else 32;
        let vn = if (val.len < 64) val.len else 64;
        _.slots[idx].occupied = true;
        _.slots[idx].pinned = false;
        _.slots[idx].key_hash = h;
        @memcpy(_.slots[idx].key_buf[0..kn], key[0..kn]);
        _.slots[idx].key_len = kn;
        @memcpy(_.slots[idx].val_buf[0..vn], val[0..vn]);
        _.slots[idx].val_len = vn;
        _.slots[idx].charge = charge;
        _.slots[idx].last_access = _.tick;
        _.usage += charge;
        return true;
    }

    pub fn lookup(*_, key: []const u8, out_val: []u8): (usize)? {
        let h = fnv1aHash64(key);
        let i: usize = 0;
        while (i < CACHE_SLOTS) {
            if (_.slots[i].occupied && _.slots[i].key_hash == h && bytesEqual(_.slots[i].key_buf[0.._.slots[i].key_len], key)) {
                _.tick += 1;
                _.slots[i].last_access = _.tick;
                _.hits += 1;
                let vn = _.slots[i].val_len;
                let n = if (vn <= out_val.len) vn else out_val.len;
                @memcpy(out_val[0..n], _.slots[i].val_buf[0..n]);
                return n;
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    pub fn evictOne(*_): bool {
        let victim: (usize)? = null;
        let oldest: u64 = 0xFFFFFFFFFFFFFFFF;
        let i: usize = 0;
        while (i < CACHE_SLOTS) {
            if (_.slots[i].occupied && !_.slots[i].pinned && _.slots[i].last_access < oldest) {
                oldest = _.slots[i].last_access;
                victim = i;
            }
            i += 1;
        }
        if (v := victim) {
            _.usage -= _.slots[v].charge;
            _.slots[v].occupied = false;
            _.evictions += 1;
            return true;
        }
        return false;
    }

    pub fn erase(*_, key: []const u8): bool {
        let h = fnv1aHash64(key);
        let i: usize = 0;
        while (i < CACHE_SLOTS) {
            if (_.slots[i].occupied && _.slots[i].key_hash == h && bytesEqual(_.slots[i].key_buf[0.._.slots[i].key_len], key)) {
                _.usage -= _.slots[i].charge;
                _.slots[i].occupied = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn hitRate(): f64 {
        let tot = _.hits + _.misses;
        if (tot == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(tot));
    }
}

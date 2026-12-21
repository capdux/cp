const std = @import("std");

import { ManagedVec } from "cap:col";

/// Doubly-linked O(1) LRU Cache with string keys (matching thingies/LruCache.js).
pub fn LruCache(comptime V: type): type {
    return struct {
        const Node = struct {
            key: []u8,
            value: V,
            prev: usize?,
            next: usize?,
            alive: bool,
        };

        allocator: std.mem.Allocator,
        limit: usize,
        count: usize = 0,
        head: usize? = null,
        tail: usize? = null,
        nodes: std.ArrayList(Node) = std.ArrayList(Node).empty,
        free_list: std.ArrayList(usize) = std.ArrayList(usize).empty,
        index: std.StringHashMapUnmanaged(usize) = std.StringHashMapUnmanaged(usize).empty,

        pub static fn init(allocator: std.mem.Allocator, limit: usize): @This() {
            return @This() {
                allocator: allocator,
                limit: if (limit == 0) 1 else limit,
            };
        }

        pub fn deinit(*_) {
            for (n of _.nodes.items) {
                if (n.alive) unsafe { _.allocator.free(n.key); }
            }
            _.nodes.deinit(_.allocator);
            _.free_list.deinit(_.allocator);
            _.index.deinit(_.allocator);
        }

        pub fn size(): usize {
            return _.count;
        }

        fn unlink(*_, idx: usize) {
            const p = _.nodes.items[idx].prev;
            const n = _.nodes.items[idx].next;
            if (prev_idx := p) {
                _.nodes.items[prev_idx].next = n;
            } else {
                _.head = n;
            }
            if (next_idx := n) {
                _.nodes.items[next_idx].prev = p;
            } else {
                _.tail = p;
            }
            _.nodes.items[idx].prev = null;
            _.nodes.items[idx].next = null;
        }

        fn pushTail(*_, idx: usize) {
            _.nodes.items[idx].prev = _.tail;
            _.nodes.items[idx].next = null;
            if (t := _.tail) {
                _.nodes.items[t].next = idx;
            } else {
                _.head = idx;
            }
            _.tail = idx;
        }

        pub fn set(*_, key: []const u8, value: V): !void {
            if (existing := _.index.get(key)) {
                _.unlink(existing);
                _.nodes.items[existing].value = value;
                _.pushTail(existing);
                return;
            }

            if (_.count >= _.limit) {
                if (h := _.head) {
                    const old_key = _.nodes.items[h].key;
                    * = _.index.remove(old_key);
                    _.unlink(h);
                    unsafe { _.allocator.free(old_key); }
                    _.nodes.items[h].alive = false;
                    try _.free_list.append(_.allocator, h);
                    _.count -= 1;
                }
            }

            const owned_key = try unsafe { _.allocator.dupe(u8, key) };
            errdefer { unsafe { _.allocator.free(owned_key); } }

            let slot: usize = 0;
            if (_.free_list.items.len > 0) {
                slot = _.free_list.pop().?;
                _.nodes.items[slot] = Node {
                    key: owned_key,
                    value: value,
                    prev: null,
                    next: null,
                    alive: true,
                };
            } else {
                slot = _.nodes.items.len;
                try _.nodes.append(_.allocator, Node {
                    key: owned_key,
                    value: value,
                    prev: null,
                    next: null,
                    alive: true,
                });
            }

            try _.index.put(_.allocator, owned_key, slot);
            _.pushTail(slot);
            _.count += 1;
        }

        pub fn get(*_, key: []const u8): V? {
            const idx = _.index.get(key) orelse return null;
            if (_.tail == null || _.tail.? != idx) {
                _.unlink(idx);
                _.pushTail(idx);
            }
            return _.nodes.items[idx].value;
        }

        pub fn peek(key: []const u8): V? {
            const idx = _.index.get(key) orelse return null;
            return _.nodes.items[idx].value;
        }

        pub fn has(key: []const u8): bool {
            return _.index.contains(key);
        }

        pub fn del(*_, key: []const u8): bool {
            const idx = _.index.get(key) orelse return false;
            const owned_key = _.nodes.items[idx].key;
            * = _.index.remove(owned_key);
            _.unlink(idx);
            unsafe { _.allocator.free(owned_key); }
            _.nodes.items[idx].alive = false;
            _.free_list.append(_.allocator, idx) catch {};
            _.count -= 1;
            return true;
        }

        pub fn clear(*_) {
            for (n of _.nodes.items) {
                if (n.alive) unsafe { _.allocator.free(n.key); }
            }
            _.nodes.clearRetainingCapacity();
            _.free_list.clearRetainingCapacity();
            _.index.clearRetainingCapacity();
            _.head = null;
            _.tail = null;
            _.count = 0;
        }
    };
}

/// LRU Map with per-entry absolute expiry deadline (matching thingies/LruTtlMap.js).
pub fn LruTtlMap(comptime V: type): type {
    return struct {
        const Entry = struct {
            value: V,
            expiry: i64,
        };

        inner: LruCache(Entry),

        pub static fn init(allocator: std.mem.Allocator, limit: usize): @This() {
            return @This() { inner: LruCache(Entry).init(allocator, limit) };
        }

        pub fn deinit(*_) {
            _.inner.deinit();
        }

        pub fn size(): usize {
            return _.inner.size();
        }

        pub fn set(*_, key: []const u8, value: V, expiry: i64): !void {
            try _.inner.set(key, Entry { value: value, expiry: expiry });
        }

        pub fn has(*_, key: []const u8, now: i64): bool {
            const entry = _.inner.peek(key) orelse return false;
            if (now > entry.expiry) {
                * = _.inner.del(key);
                return false;
            }
            return true;
        }

        pub fn get(*_, key: []const u8, now: i64): V? {
            const entry = _.inner.get(key) orelse return null;
            if (now > entry.expiry) {
                * = _.inner.del(key);
                return null;
            }
            return entry.value;
        }

        pub fn delete(*_, key: []const u8): bool {
            return _.inner.del(key);
        }

        pub fn clear(*_) {
            _.inner.clear();
        }
    };
}

/// Stale-while-revalidate TTL Cache (matching thingies/Cache.js).
pub fn TtlCache(comptime V: type): type {
    return struct {
        const CacheEntry = struct {
            t: i64,
            value: V,
        };

        pub const LookupResult = struct {
            pub value: V?,
            pub needs_refresh: bool,
        };

        allocator: std.mem.Allocator,
        pub ttl: i64 = 10000,
        pub eviction_time: i64 = 20000,
        pub max_entries: usize = 100000,
        map: std.StringHashMapUnmanaged(CacheEntry) = std.StringHashMapUnmanaged(CacheEntry).empty,

        pub static fn init(allocator: std.mem.Allocator): @This() {
            return @This() { allocator: allocator };
        }

        pub fn deinit(*_) {
            let it = _.map.keyIterator();
            while (k := it.next()) {
                unsafe { _.allocator.free(k.*); }
            }
            _.map.deinit(_.allocator);
        }

        pub fn count(): usize {
            return _.map.count();
        }

        pub fn put(*_, key: []const u8, value: V, now: i64): !void {
            if (_.map.getPtr(key) != null) {
                let ptr = _.map.getPtr(key).?;
                ptr.t = now;
                ptr.value = value;
                return;
            }
            const owned_key = try unsafe { _.allocator.dupe(u8, key) };
            errdefer { unsafe { _.allocator.free(owned_key); } }
            try _.map.put(_.allocator, owned_key, CacheEntry { t: now, value: value });

            if (_.map.count() > _.max_entries) {
                let it = _.map.keyIterator();
                while (k := it.next()) {
                    if (!std.mem.eql(u8, k.*, owned_key)) {
                        const victim = k.*;
                        * = _.map.remove(victim);
                        unsafe { _.allocator.free(victim); }
                        break;
                    }
                }
            }
        }

        pub fn getSync(*_, key: []const u8, now: i64): LookupResult {
            const entry = _.map.get(key) orelse return LookupResult { value: null, needs_refresh: true };
            const age = now - entry.t;
            if (age <= _.ttl) {
                return LookupResult { value: entry.value, needs_refresh: false };
            }
            if (age <= _.eviction_time) {
                return LookupResult { value: entry.value, needs_refresh: true };
            }
            * = _.remove(key);
            return LookupResult { value: null, needs_refresh: true };
        }

        pub fn exists(key: []const u8, now: i64): bool {
            const entry = _.map.get(key) orelse return false;
            return now - entry.t <= _.eviction_time;
        }

        pub fn retire(*_, key: []const u8, new_time: i64): bool {
            let ptr = _.map.getPtr(key) orelse return false;
            ptr.t = new_time;
            return true;
        }

        pub fn remove(*_, key: []const u8): bool {
            if (kv := _.map.fetchRemove(key)) {
                unsafe { _.allocator.free(kv.key); }
                return true;
            }
            return false;
        }

        pub fn runGC(*_, now: i64): usize {
            let expired = ManagedVec<[]const u8>.init(_.allocator);
            let it = _.map.iterator();
            while (entry := it.next()) {
                if (now - entry.value_ptr.t >= _.eviction_time) {
                    expired.push(entry.key_ptr.*) catch break;
                }
            }
            let removed: usize = 0;
            for (k of expired.items) {
                if (_.remove(k)) removed += 1;
            }
            return removed;
        }
    };
}

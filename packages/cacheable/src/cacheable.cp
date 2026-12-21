// Two-tier (primary + secondary) Cacheable orchestrator with stats, tags, hooks, and getOrSet
import {
    CacheableError,
    CacheableStats,
    PerStoreTtl,
    getCascadingTtl,
    capTtl,
    calculateTtlFromExpiration,
    resolvePerStoreTtl,
} from "./utils.cp";
import { StoredItem, MemoryStoreOptions, SetManyItem, CacheableMemory } from "./memory.cp";
import { CacheTags, CacheableSync } from "./tags.cp";
const std = @import("std");

pub struct CacheableOptions {
    pub ttl: u64? = null,
    pub max_ttl: u64? = null,
    pub non_blocking: bool = false,
    pub stats: bool = false,
    pub namespace: ([]const u8)? = null,
    pub cache_id: []const u8 = "default",
    pub tags: bool = false,
    pub enable_sync: bool = false,
    pub primary_ttl: u64? = null,
    pub primary_lru_size: usize = 0,
    pub has_secondary: bool = false,
    pub secondary_ttl: u64? = null,
    pub secondary_lru_size: usize = 0,
    pub on_hit: (*const fn ([]const u8, []const u8))? = null,
    pub on_miss: (*const fn ([]const u8))? = null,
    pub on_error: (*const fn (CacheableError))? = null,
}

pub struct Cacheable {
    pub alloc: std.mem.Allocator,
    pub primary: CacheableMemory,
    pub secondary: CacheableMemory?,
    pub non_blocking: bool,
    pub ttl: u64?,
    pub max_ttl: u64?,
    pub stats: CacheableStats,
    pub namespace: ([]const u8)?,
    pub cache_id: []const u8,
    pub tags: CacheTags,
    pub sync: CacheableSync?,
    pub on_hit: (*const fn ([]const u8, []const u8))?,
    pub on_miss: (*const fn ([]const u8))?,
    pub on_error: (*const fn (CacheableError))?,

    pub static fn init(alloc: std.mem.Allocator, opts: CacheableOptions): Cacheable {
        const primary = CacheableMemory.init(alloc, MemoryStoreOptions{
            .ttl = opts.primary_ttl,
            .lru_size = opts.primary_lru_size,
            .namespace = opts.namespace,
        });
        let secondary: CacheableMemory? = null;
        if (opts.has_secondary) {
            secondary = CacheableMemory.init(alloc, MemoryStoreOptions{
                .ttl = opts.secondary_ttl,
                .lru_size = opts.secondary_lru_size,
                .namespace = opts.namespace,
            });
        }
        let sync_inst: CacheableSync? = null;
        if (opts.enable_sync) {
            sync_inst = CacheableSync.init(alloc, opts.namespace, opts.cache_id);
        }
        return Cacheable{
            .alloc = alloc,
            .primary = primary,
            .secondary = secondary,
            .non_blocking = opts.non_blocking,
            .ttl = opts.ttl,
            .max_ttl = opts.max_ttl,
            .stats = CacheableStats.init(opts.stats),
            .namespace = opts.namespace,
            .cache_id = opts.cache_id,
            .tags = CacheTags.init(alloc, opts.tags),
            .sync = sync_inst,
            .on_hit = opts.on_hit,
            .on_miss = opts.on_miss,
            .on_error = opts.on_error,
        };
    }

    pub fn deinit(*_) {
        _.primary.deinit();
        if (*sec := _.secondary) {
            sec.deinit();
        }
        _.tags.deinit();
        if (*s := _.sync) {
            s.deinit();
        }
    }

    pub fn setTtl(*_, ttl_ms: u64?) {
        if (t := ttl_ms) {
            _.ttl = if (t > 0) t else null;
        } else {
            _.ttl = null;
        }
    }

    pub fn setMaxTtl(*_, max_ttl_ms: u64?) {
        if (t := max_ttl_ms) {
            _.max_ttl = if (t > 0) t else null;
        } else {
            _.max_ttl = null;
        }
    }

    pub fn resolveStoreTtl(explicit_ttl: u64?, store_ttl: u64?): u64? {
        return capTtl(getCascadingTtl(_.ttl, store_ttl, explicit_ttl), _.max_ttl);
    }

    pub fn maxStoreTtl(primary_ttl: u64?, secondary_ttl: u64?): u64? {
        if (_.secondary == null) return primary_ttl;
        const p = primary_ttl orelse return null;
        const s = secondary_ttl orelse return null;
        return if (p > s) p else s;
    }

    pub fn set(*_, key: []const u8, value: []const u8, ttl_ms: u64?, per_store: PerStoreTtl?, tag_list: []const []const u8, current_ms: i64): CacheableError!void {
        const ps = resolvePerStoreTtl(ttl_ms, per_store);
        const p_ttl = _.resolveStoreTtl(ps.primary, _.primary.ttl);
        try _.primary.set(key, value, p_ttl, current_ms);

        if (*sec := _.secondary) {
            const s_ttl = _.resolveStoreTtl(ps.secondary, sec.ttl);
            try sec.set(key, value, s_ttl, current_ms);
        }
        if (tag_list.len > 0) {
            try _.tags.set(key, tag_list);
        }
        if (*s := _.sync) {
            try s.publishSet(key, value, p_ttl);
        }
        _.stats.incrementSets();
        _.stats.incrementKSize(key.len);
        _.stats.incrementVSize(value.len);
        _.stats.incrementCount();
    }

    pub fn setSimple(*_, key: []const u8, value: []const u8, ttl_ms: u64?, current_ms: i64): CacheableError!void {
        const empty_tags: [0][]const u8 = [];
        return _.set(key, value, ttl_ms, null, &empty_tags, current_ms);
    }

    pub fn setMany(*_, batch: []const SetManyItem, current_ms: i64): CacheableError!void {
        for (it of batch) {
            try _.setSimple(it.key, it.value, it.ttl, current_ms);
        }
    }

    pub fn getRaw(*_, key: []const u8, current_ms: i64): StoredItem? {
        _.stats.incrementGets();
        if (hit := _.primary.getRaw(key, current_ms)) {
            _.stats.incrementHits();
            if (cb := _.on_hit) { cb(key, hit.value); }
            return hit;
        }
        if (*sec := _.secondary) {
            if (s_hit := sec.getRaw(key, current_ms)) {
                _.stats.incrementHits();
                if (cb := _.on_hit) { cb(key, s_hit.value); }
                const cascade = getCascadingTtl(_.ttl, _.primary.ttl, null);
                const back_ttl = capTtl(calculateTtlFromExpiration(cascade, s_hit.expires, current_ms), _.max_ttl);
                _.primary.set(key, s_hit.value, back_ttl, current_ms) catch e => {
                    if (ecb := _.on_error) { ecb(e); }
                };
                return s_hit;
            }
        }
        _.stats.incrementMisses();
        if (cb := _.on_miss) { cb(key); }
        return null;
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
        if (_.primary.has(key, current_ms)) return true;
        if (*sec := _.secondary) {
            return sec.has(key, current_ms);
        }
        return false;
    }

    pub fn hasMany(*_, alloc: std.mem.Allocator, key_list: []const []const u8, current_ms: i64): CacheableError![]bool {
        let out = unsafe { alloc.alloc(bool, key_list.len) } catch return CacheableError.OutOfMemory;
        let i: usize = 0;
        while (i < key_list.len) : (i += 1) {
            out[i] = _.has(key_list[i], current_ms);
        }
        return out;
    }

    pub fn delete(*_, key: []const u8): CacheableError!bool {
        let deleted = _.primary.delete(key);
        if (*sec := _.secondary) {
            if (sec.delete(key)) deleted = true;
        }
        _.tags.deleteKey(key);
        if (*s := _.sync) {
            try s.publishDelete(key);
        }
        if (deleted) {
            _.stats.incrementDeletes();
            _.stats.decrementCount();
        }
        return deleted;
    }

    pub fn deleteMany(*_, key_list: []const []const u8): CacheableError!bool {
        let any_del = false;
        for (k of key_list) {
            if (try _.delete(k)) any_del = true;
        }
        return any_del;
    }

    pub fn deleteByTag(*_, tag: []const u8): CacheableError!usize {
        const tagged_keys = try _.tags.popKeysForTag(_.alloc, tag);
        defer {
            for (k of tagged_keys) { unsafe { _.alloc.free(k); } }
            unsafe { _.alloc.free(tagged_keys); }
        }
        let count: usize = 0;
        for (k of tagged_keys) {
            if (try _.delete(k)) count += 1;
        }
        return count;
    }

    pub fn take(*_, alloc: std.mem.Allocator, key: []const u8, current_ms: i64): ([]u8)? {
        if (v := _.get(key, current_ms)) {
            const copy = unsafe { alloc.dupe(u8, v) } catch return null;
            * = _.delete(key) catch false;
            return copy;
        }
        return null;
    }

    pub fn clear(*_) {
        _.primary.clear();
        if (*sec := _.secondary) {
            sec.clear();
        }
        _.tags.clear();
        _.stats.incrementClears();
        _.stats.count = 0;
    }

    pub fn getOrSet(
        *_,
        key: []const u8,
        loader: *const fn ([]const u8) []const u8,
        ttl_ms: u64?,
        current_ms: i64,
    ): CacheableError![]const u8 {
        if (v := _.get(key, current_ms)) return v;
        const computed = loader(key);
        try _.setSimple(key, computed, ttl_ms, current_ms);
        return _.primary.get(key, current_ms) orelse computed;
    }
}

// Pack-delta base LRU cache (`PackCache`), object LRU cache (`ObjectCache`), and `Cache` wrapper (crates.io/gix-odb@0.88.0)
const std = @import("std");
import {
    HashKind,
    ObjectId,
    ObjectKind,
    OdbList,
    OdbError,
    OdbErrorKind,
    Header,
    Data,
    Location,
    FindResult,
    HeaderResult,
    WriteResult,
    dupBytes,
    freeBytes,
} from "./types.cp";
import { LooseStore } from "./loose.cp";

/// Default entry count cap when only a byte budget is specified.
pub const DEFAULT_CACHE_MAX_ENTRIES: usize = 4096;

/// Runtime hit/miss/eviction telemetry for `ObjectCache` and `PackCache`.
pub struct CacheStats {
    pub hits: u64,
    pub misses: u64,
    pub inserts: u64,
    pub evictions: u64,
    pub current_bytes: usize,
    pub max_bytes: usize,
    pub current_entries: usize,
    pub max_entries: usize,

    pub static fn zero(max_bytes: usize, max_entries: usize): CacheStats {
        return CacheStats{
            hits: 0,
            misses: 0,
            inserts: 0,
            evictions: 0,
            current_bytes: 0,
            max_bytes: max_bytes,
            current_entries: 0,
            max_entries: max_entries,
        };
    }

    pub fn totalLookups(): u64 {
        return _.hits + _.misses;
    }

    /// Return cache hit ratio in `[0.0, 1.0]`, or `0.0` when no lookups have occurred.
    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }
}

/// Single cached object entry inside `ObjectCache`.
pub struct ObjectCacheEntry {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub data: []u8,
    pub last_used_tick: u64,

    pub static fn create(id: ObjectId, kind: ObjectKind, payload: []const u8, tick: u64): ObjectCacheEntry {
        return ObjectCacheEntry{
            id: id,
            kind: kind,
            data: dupBytes(payload),
            last_used_tick: tick,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Byte-budgeted and entry-capped LRU cache for fully decoded Git objects
/// (mirrors `gix_pack::cache::Object` / `gix_odb::cache::ObjectCache`).
pub struct ObjectCache {
    pub entries: OdbList<ObjectCacheEntry>,
    pub max_bytes: usize,
    pub max_entries: usize,
    pub current_bytes: usize,
    pub tick: u64,
    pub hits: u64,
    pub misses: u64,
    pub inserts: u64,
    pub evictions: u64,

    pub static fn new(max_bytes: usize, max_entries: usize): ObjectCache {
        return ObjectCache{
            entries: OdbList<ObjectCacheEntry>.new(),
            max_bytes: max_bytes,
            max_entries: max_entries,
            current_bytes: 0,
            tick: 0,
            hits: 0,
            misses: 0,
            inserts: 0,
            evictions: 0,
        };
    }

    pub static fn withMemoryLimit(max_bytes: usize): ObjectCache {
        return ObjectCache.new(max_bytes, DEFAULT_CACHE_MAX_ENTRIES);
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries.ptr[i].deinit();
            i += 1;
        }
        _.entries.clear();
        _.current_bytes = 0;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    pub fn currentBytes(): usize {
        return _.current_bytes;
    }

    pub fn maxBytes(): usize {
        return _.max_bytes;
    }

    pub fn stats(): CacheStats {
        return CacheStats{
            hits: _.hits,
            misses: _.misses,
            inserts: _.inserts,
            evictions: _.evictions,
            current_bytes: _.current_bytes,
            max_bytes: _.max_bytes,
            current_entries: _.entries.len,
            max_entries: _.max_entries,
        };
    }

    fn findSlot(id: ObjectId): usize? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].id.eql(id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn contains(id: ObjectId): bool {
        return _.findSlot(id) != null;
    }

    /// Look up `id` in the LRU cache. On hit, copies payload into `out_buf`, refreshes recency,
    /// and returns its `ObjectKind`. On miss, returns `null`.
    pub fn get(*_, id: ObjectId, out_buf: *OdbList<u8>): ObjectKind? {
        if (idx := _.findSlot(id)) {
            _.tick += 1;
            _.entries.ptr[idx].last_used_tick = _.tick;
            _.hits += 1;
            out_buf.clear();
            out_buf.pushSlice(_.entries.ptr[idx].data);
            return _.entries.ptr[idx].kind;
        }
        _.misses += 1;
        return null;
    }

    /// Evict the least recently used entry; returns true if an entry was evicted.
    fn evictOneLru(*_): bool {
        if (_.entries.len == 0) return false;
        let victim: usize = 0;
        let oldest = _.entries.ptr[0].last_used_tick;
        let i: usize = 1;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].last_used_tick < oldest) {
                oldest = _.entries.ptr[i].last_used_tick;
                victim = i;
            }
            i += 1;
        }
        const freed = _.entries.ptr[victim].data.len;
        _.entries.ptr[victim].deinit();
        * = _.entries.swapRemove(victim);
        if (_.current_bytes >= freed) {
            _.current_bytes -= freed;
        } else {
            _.current_bytes = 0;
        }
        _.evictions += 1;
        return true;
    }

    /// Insert or refresh `(id, kind, payload)` in the cache, evicting LRU entries as needed.
    /// Objects larger than `max_bytes` (or when `max_bytes == 0 || max_entries == 0`) are ignored.
    pub fn put(*_, id: ObjectId, kind: ObjectKind, payload: []const u8) {
        if (_.max_bytes == 0 || _.max_entries == 0 || payload.len > _.max_bytes) {
            return;
        }
        if (idx := _.findSlot(id)) {
            _.tick += 1;
            _.entries.ptr[idx].last_used_tick = _.tick;
            return;
        }
        while (_.entries.len >= _.max_entries || _.current_bytes + payload.len > _.max_bytes) {
            if (!_.evictOneLru()) {
                break;
            }
        }
        _.tick += 1;
        _.entries.push(ObjectCacheEntry.create(id, kind, payload, _.tick));
        _.current_bytes += payload.len;
        _.inserts += 1;
    }

    /// Remove an entry by `id`; returns true if removed.
    pub fn remove(*_, id: ObjectId): bool {
        if (idx := _.findSlot(id)) {
            const freed = _.entries.ptr[idx].data.len;
            _.entries.ptr[idx].deinit();
            * = _.entries.swapRemove(idx);
            if (_.current_bytes >= freed) {
                _.current_bytes -= freed;
            } else {
                _.current_bytes = 0;
            }
            return true;
        }
        return false;
    }
}

/// Single cached pack-delta base entry keyed by `(pack_id, pack_offset)`.
pub struct PackCacheEntry {
    pub pack_id: u32,
    pub pack_offset: u64,
    pub kind: ObjectKind,
    pub compressed_size: usize,
    pub data: []u8,
    pub last_used_tick: u64,

    pub static fn create(
        pack_id: u32,
        pack_offset: u64,
        kind: ObjectKind,
        compressed_size: usize,
        payload: []const u8,
        tick: u64,
    ): PackCacheEntry {
        return PackCacheEntry{
            pack_id: pack_id,
            pack_offset: pack_offset,
            kind: kind,
            compressed_size: compressed_size,
            data: dupBytes(payload),
            last_used_tick: tick,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Outcome of a `PackCache::get` lookup.
pub struct PackCacheGetResult {
    pub hit: bool,
    pub kind: ObjectKind,
    pub compressed_size: usize,

    pub static fn found(kind: ObjectKind, compressed_size: usize): PackCacheGetResult {
        return PackCacheGetResult{
            hit: true,
            kind: kind,
            compressed_size: compressed_size,
        };
    }

    pub static fn miss(): PackCacheGetResult {
        return PackCacheGetResult{
            hit: false,
            kind: ObjectKind.Blob,
            compressed_size: 0,
        };
    }
}

/// Byte-budgeted LRU cache for intermediate pack delta base objects keyed by `(pack_id, pack_offset)`
/// (mirrors `gix_pack::cache::DecodeEntry` / `gix_odb::cache::PackCache`).
pub struct PackCache {
    pub entries: OdbList<PackCacheEntry>,
    pub max_bytes: usize,
    pub max_entries: usize,
    pub current_bytes: usize,
    pub tick: u64,
    pub hits: u64,
    pub misses: u64,
    pub inserts: u64,
    pub evictions: u64,

    pub static fn new(max_bytes: usize, max_entries: usize): PackCache {
        return PackCache{
            entries: OdbList<PackCacheEntry>.new(),
            max_bytes: max_bytes,
            max_entries: max_entries,
            current_bytes: 0,
            tick: 0,
            hits: 0,
            misses: 0,
            inserts: 0,
            evictions: 0,
        };
    }

    pub static fn withMemoryLimit(max_bytes: usize): PackCache {
        return PackCache.new(max_bytes, DEFAULT_CACHE_MAX_ENTRIES);
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries.ptr[i].deinit();
            i += 1;
        }
        _.entries.clear();
        _.current_bytes = 0;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    pub fn currentBytes(): usize {
        return _.current_bytes;
    }

    pub fn maxBytes(): usize {
        return _.max_bytes;
    }

    pub fn stats(): CacheStats {
        return CacheStats{
            hits: _.hits,
            misses: _.misses,
            inserts: _.inserts,
            evictions: _.evictions,
            current_bytes: _.current_bytes,
            max_bytes: _.max_bytes,
            current_entries: _.entries.len,
            max_entries: _.max_entries,
        };
    }

    fn findSlot(pack_id: u32, pack_offset: u64): usize? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].pack_id == pack_id && _.entries.ptr[i].pack_offset == pack_offset) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn get(*_, pack_id: u32, pack_offset: u64, out_buf: *OdbList<u8>): PackCacheGetResult {
        if (idx := _.findSlot(pack_id, pack_offset)) {
            _.tick += 1;
            _.entries.ptr[idx].last_used_tick = _.tick;
            _.hits += 1;
            out_buf.clear();
            out_buf.pushSlice(_.entries.ptr[idx].data);
            return PackCacheGetResult.found(_.entries.ptr[idx].kind, _.entries.ptr[idx].compressed_size);
        }
        _.misses += 1;
        return PackCacheGetResult.miss();
    }

    fn evictOneLru(*_): bool {
        if (_.entries.len == 0) return false;
        let victim: usize = 0;
        let oldest = _.entries.ptr[0].last_used_tick;
        let i: usize = 1;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].last_used_tick < oldest) {
                oldest = _.entries.ptr[i].last_used_tick;
                victim = i;
            }
            i += 1;
        }
        const freed = _.entries.ptr[victim].data.len;
        _.entries.ptr[victim].deinit();
        * = _.entries.swapRemove(victim);
        if (_.current_bytes >= freed) {
            _.current_bytes -= freed;
        } else {
            _.current_bytes = 0;
        }
        _.evictions += 1;
        return true;
    }

    pub fn put(
        *_,
        pack_id: u32,
        pack_offset: u64,
        kind: ObjectKind,
        compressed_size: usize,
        payload: []const u8,
    ) {
        if (_.max_bytes == 0 || _.max_entries == 0 || payload.len > _.max_bytes) {
            return;
        }
        if (idx := _.findSlot(pack_id, pack_offset)) {
            _.tick += 1;
            _.entries.ptr[idx].last_used_tick = _.tick;
            return;
        }
        while (_.entries.len >= _.max_entries || _.current_bytes + payload.len > _.max_bytes) {
            if (!_.evictOneLru()) {
                break;
            }
        }
        _.tick += 1;
        _.entries.push(PackCacheEntry.create(pack_id, pack_offset, kind, compressed_size, payload, _.tick));
        _.current_bytes += payload.len;
        _.inserts += 1;
    }

    /// Evict all cached entries belonging to `pack_id`; returns number of evicted entries.
    pub fn removePack(*_, pack_id: u32): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].pack_id == pack_id) {
                const freed = _.entries.ptr[i].data.len;
                _.entries.ptr[i].deinit();
                * = _.entries.swapRemove(i);
                if (_.current_bytes >= freed) {
                    _.current_bytes -= freed;
                } else {
                    _.current_bytes = 0;
                }
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}

/// Caching wrapper pairing a `LooseStore` with optional `ObjectCache` and `PackCache`
/// (mirrors `gix_odb::Cache`).
pub struct Cache {
    pub inner: LooseStore,
    pub object_cache_enabled: bool,
    pub pack_cache_enabled: bool,
    pub object_cache: ObjectCache,
    pub pack_cache: PackCache,

    pub static fn fromLoose(store: LooseStore): Cache {
        return Cache{
            inner: store,
            object_cache_enabled: false,
            pack_cache_enabled: false,
            object_cache: ObjectCache.new(0, 0),
            pack_cache: PackCache.new(0, 0),
        };
    }

    pub fn deinit(*_) {
        _.object_cache.deinit();
        _.pack_cache.deinit();
        _.inner.deinit();
    }

    pub fn setObjectCache(*_, max_bytes: usize, max_entries: usize) {
        _.object_cache.deinit();
        _.object_cache = ObjectCache.new(max_bytes, max_entries);
        _.object_cache_enabled = true;
    }

    pub fn setPackCache(*_, max_bytes: usize, max_entries: usize) {
        _.pack_cache.deinit();
        _.pack_cache = PackCache.new(max_bytes, max_entries);
        _.pack_cache_enabled = true;
    }

    pub fn unsetObjectCache(*_) {
        _.object_cache.clear();
        _.object_cache_enabled = false;
    }

    pub fn unsetPackCache(*_) {
        _.pack_cache.clear();
        _.pack_cache_enabled = false;
    }

    pub fn hasObjectCache(): bool {
        return _.object_cache_enabled;
    }

    pub fn hasPackCache(): bool {
        return _.pack_cache_enabled;
    }

    pub fn objectCacheStats(): CacheStats {
        return _.object_cache.stats();
    }

    pub fn packCacheStats(): CacheStats {
        return _.pack_cache.stats();
    }

    pub fn clearCaches(*_) {
        _.object_cache.clear();
        _.pack_cache.clear();
    }

    pub fn contains(id: ObjectId): bool {
        if (_.object_cache_enabled && _.object_cache.contains(id)) {
            return true;
        }
        return _.inner.contains(id);
    }

    pub fn tryFind(*_, id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        if (_.object_cache_enabled) {
            if (cached_kind := _.object_cache.get(id, out_buf)) {
                return FindResult.hit(Data.new(cached_kind, id.kind(), out_buf.asSlice()), null);
            }
        }
        const res = _.inner.tryFind(id, out_buf);
        if (res.ok && res.found && _.object_cache_enabled) {
            _.object_cache.put(id, res.data.kind, res.data.data);
        }
        return res;
    }

    pub fn find(*_, id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const res = _.tryFind(id, out_buf);
        if (!res.ok) return res;
        if (!res.found) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object not found in cached store"));
        }
        return res;
    }

    pub fn tryHeader(id: ObjectId): HeaderResult {
        return _.inner.tryHeader(id);
    }

    pub fn header(id: ObjectId): HeaderResult {
        return _.inner.header(id);
    }

    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.inner.writeBuf(kind, payload);
    }

    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.inner.write(kind, payload);
    }

    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        return _.inner.writeBufWithKnownId(kind, payload, id);
    }
}

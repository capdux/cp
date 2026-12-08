// Hash-partitioned sharded per-entry expiring LRU cache (`ShardedExpiringLruCache<V>` / `ShardedExpiringSizedCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/expiring_lru.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    ExpiringItem,
    LookupResult,
    SetMaxSizeError,
} from "../traits.cp";
import { ExpiringLruCache } from "./expiring_lru.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
    distributeShardCapacity,
} from "./sharded_base.cp";

// ============================================================================
// ShardedExpiringLruCache<V> / ShardedExpiringSizedCache<V>
// ============================================================================

/// Hash-partitioned bounded LRU cache with explicit per-entry expiration timestamps.
pub struct ShardedExpiringLruCache<V> {
    pub shards: CacheVec<ExpiringLruCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withSize(total_size: usize): ShardedExpiringLruCache<V> {
        return ShardedExpiringLruCache<V>.withShardsAndSize(DEFAULT_SHARD_COUNT, total_size);
    }

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedExpiringLruCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<ExpiringLruCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = ExpiringLruCache<V>.withSize(cap_i);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedExpiringLruCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn withVirtualClock(shard_count: usize, total_size: usize, start_ns: i64): ShardedExpiringLruCache<V> {
        let cache = ShardedExpiringLruCache<V>.withShardsAndSize(shard_count, total_size);
        let i: usize = 0;
        while (i < cache.shards.len) {
            cache.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return cache;
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedExpiringLruCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        if (cfg.total_max_size == 0) return BuildError.ZeroMaxSize;
        let shards_vec = CacheVec<ExpiringLruCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(cfg.total_max_size, count, i, true);
            let shard = ExpiringLruCache<V>.withSize(cap_i);
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            shard.clock = cfg.clock;
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedExpiringLruCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: cfg.shard_hasher,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].deinit();
            i += 1;
        }
        _.shards.deinit();
        _.locks.deinit();
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.expiringLru().withSharded();
    }

    pub fn shardCount(): usize {
        return _.shards.len;
    }

    pub fn shardIndex(key: []const u8): usize {
        return _.hasher.shardIndex(key, _.shards.len);
    }

    pub fn advanceVirtualClockNs(*_, delta_ns: i64) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].clock.advanceNs(delta_ns);
            i += 1;
        }
    }

    pub fn setWithExpiry(*_, key: []const u8, value: V, expires_at_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithExpiry(key, value, expires_at_ns);
    }

    pub fn setWithTtlNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithTtlNs(key, value, ttl_ns);
    }

    pub fn setWithDuration(*_, key: []const u8, value: V, dur: Duration): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithDuration(key, value, dur);
    }

    pub fn setExpiringItem(*_, key: []const u8, item: ExpiringItem<V>): V? {
        return _.shards.ptr[_.shardIndex(key)].setExpiringItem(key, item);
    }

    pub fn setNeverExpires(*_, key: []const u8, value: V): V? {
        return _.shards.ptr[_.shardIndex(key)].setNeverExpires(key, value);
    }

    pub fn get(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].get(key);
    }

    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        return _.shards.ptr[_.shardIndex(key)].getWithStatus(key);
    }

    pub fn peek(key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].peek(key);
    }

    pub fn containsKey(key: []const u8): bool {
        return _.shards.ptr[_.shardIndex(key)].containsKey(key);
    }

    pub fn ttl(key: []const u8): i64? {
        return _.shards.ptr[_.shardIndex(key)].ttl(key);
    }

    pub fn expiresAt(key: []const u8): i64? {
        return _.shards.ptr[_.shardIndex(key)].expiresAt(key);
    }

    pub fn remove(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].remove(key);
    }

    pub fn setMaxSize(*_, new_total_size: usize): usize ! SetMaxSizeError {
        if (new_total_size == 0) return SetMaxSizeError.ZeroSize;
        let total_evicted: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            const cap_i = distributeShardCapacity(new_total_size, _.shards.len, i, true);
            total_evicted += try _.shards.ptr[i].setSize(cap_i);
            i += 1;
        }
        return total_evicted;
    }

    pub fn pruneAll(*_): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].pruneExpired();
            i += 1;
        }
        return total;
    }

    pub fn flushAll(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].clear();
            i += 1;
        }
    }

    pub fn clear(*_) {
        _.flushAll();
    }

    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            removed += _.shards.ptr[i].retain(pred);
            i += 1;
        }
        return removed;
    }

    pub fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].len();
            i += 1;
        }
        return total;
    }

    pub fn liveLen(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].liveLen();
            i += 1;
        }
        return total;
    }

    pub fn totalCapacity(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].capacity();
            i += 1;
        }
        return total;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn totalHits(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].hits();
            i += 1;
        }
        return total;
    }

    pub fn totalMisses(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].misses();
            i += 1;
        }
        return total;
    }

    pub fn totalEvictions(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].evictions();
            i += 1;
        }
        return total;
    }

    pub fn totalExpirations(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].expirations();
            i += 1;
        }
        return total;
    }

    pub fn shardMetrics(shard_id: usize): ShardMetrics? {
        if (shard_id >= _.shards.len) return null;
        return ShardMetrics.new(shard_id, _.shards.ptr[shard_id].metrics());
    }

    pub fn aggregatedStats(): AggregatedShardedStats {
        let agg = AggregatedShardedStats.new(_.shards.len);
        let i: usize = 0;
        while (i < _.shards.len) {
            agg.addShard(i, _.shards.ptr[i].metrics(), i == 0);
            i += 1;
        }
        return agg;
    }

    pub fn resetMetrics(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].resetMetrics();
            i += 1;
        }
    }
}

pub const ShardedExpiringSizedCache = ShardedExpiringLruCache;

// ============================================================================
// ShardedExpiringLruCacheBuilder<V>
// ============================================================================

pub struct ShardedExpiringLruCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedExpiringLruCacheBuilder<V> {
        return ShardedExpiringLruCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedExpiringLruCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withMaxSize(*_, total_size: usize): *ShardedExpiringLruCacheBuilder<V> {
        _.config.total_max_size = total_size;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedExpiringLruCacheBuilder<V> {
        _.config.clock = clock;
        return _;
    }

    pub fn build(): ShardedExpiringLruCache<V> ! BuildError {
        return ShardedExpiringLruCache<V>.fromConfig(_.config);
    }
}

pub const ShardedExpiringSizedCacheBuilder = ShardedExpiringLruCacheBuilder;

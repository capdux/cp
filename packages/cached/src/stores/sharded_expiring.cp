// Hash-partitioned sharded per-entry expiring cache (`ShardedExpiringCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/expiring.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    ExpiringItem,
    KeyValuePair,
    LookupResult,
} from "../traits.cp";
import { ExpiringCache } from "./expiring.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
} from "./sharded_base.cp";

// ============================================================================
// ShardedExpiringCache<V>
// ============================================================================

/// Hash-partitioned unbounded per-entry expiring cache across `N` independent `ExpiringCache<V>` shards.
pub struct ShardedExpiringCache<V> {
    pub shards: CacheVec<ExpiringCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn new(): ShardedExpiringCache<V> {
        return ShardedExpiringCache<V>.withShards(DEFAULT_SHARD_COUNT);
    }

    pub static fn withShards(shard_count: usize): ShardedExpiringCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<ExpiringCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            let shard = ExpiringCache<V>.new();
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedExpiringCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn withVirtualClock(shard_count: usize, start_ns: i64): ShardedExpiringCache<V> {
        let cache = ShardedExpiringCache<V>.withShards(shard_count);
        let i: usize = 0;
        while (i < cache.shards.len) {
            cache.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return cache;
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedExpiringCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        let shards_vec = CacheVec<ExpiringCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            let shard = ExpiringCache<V>.withCapacity(cfg.initial_capacity_per_shard);
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            shard.clock = cfg.clock;
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedExpiringCache<V> {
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
        return CacheCapabilities.expiring().withSharded();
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

    pub fn updateExpiry(*_, key: []const u8, new_expires_at_ns: i64): bool {
        return _.shards.ptr[_.shardIndex(key)].updateExpiry(key, new_expires_at_ns);
    }

    pub fn remove(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].remove(key);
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

    pub fn collectLiveEntries(out: *CacheVec<KeyValuePair<V> >) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].collectLiveEntries(out);
            i += 1;
        }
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

// ============================================================================
// ShardedExpiringCacheBuilder<V>
// ============================================================================

pub struct ShardedExpiringCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedExpiringCacheBuilder<V> {
        return ShardedExpiringCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedExpiringCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withInitialCapacityPerShard(*_, cap: usize): *ShardedExpiringCacheBuilder<V> {
        _.config.initial_capacity_per_shard = cap;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedExpiringCacheBuilder<V> {
        _.config.clock = clock;
        return _;
    }

    pub fn build(): ShardedExpiringCache<V> ! BuildError {
        return ShardedExpiringCache<V>.fromConfig(_.config);
    }
}

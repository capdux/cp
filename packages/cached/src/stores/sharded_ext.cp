// Extended sharded stores: `ShardedTtlSortedCache<V>`, numeric sharded stores & batch routing helpers
// Complementing sharded_unbound / sharded_lru / sharded_ttl / sharded_lru_ttl / sharded_expiring

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    LookupResult,
    SetMaxSizeError,
    SetTtlError,
    secsToNanos,
} from "../traits.cp";
import { TtlSortedCache } from "./ttl_sorted.cp";
import { TtlCacheU64, LruTtlCacheU64, ExpiringCacheU64, TtlSortedCacheU64 } from "./numeric_stores.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
    distributeShardCapacity,
} from "./sharded_base.cp";

// ============================================================================
// ShardedTtlSortedCache<V> / ShardedTimedSortedCache<V>
// ============================================================================

/// Hash-partitioned expiration-ordered TTL cache distributing entries across `N` `TtlSortedCache<V>` shards.
pub struct ShardedTtlSortedCache<V> {
    pub shards: CacheVec<TtlSortedCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withLifespan(lifespan_secs: u64): ShardedTtlSortedCache<V> {
        return ShardedTtlSortedCache<V>.withShardsAndLifespanNs(DEFAULT_SHARD_COUNT, secsToNanos(lifespan_secs), 0);
    }

    pub static fn withShardsAndLifespanNs(
        shard_count: usize,
        lifespan_ns: i64,
        total_max_size: usize,
    ): ShardedTtlSortedCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<TtlSortedCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i: usize = if (total_max_size > 0)
                distributeShardCapacity(total_max_size, count, i, true)
            else
                0;
            let shard = TtlSortedCache<V>.withConfig(lifespan_ns, cap_i, 16);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedTtlSortedCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn withVirtualClock(
        shard_count: usize,
        lifespan_ns: i64,
        total_max_size: usize,
        start_ns: i64,
    ): ShardedTtlSortedCache<V> {
        let cache = ShardedTtlSortedCache<V>.withShardsAndLifespanNs(shard_count, lifespan_ns, total_max_size);
        let i: usize = 0;
        while (i < cache.shards.len) {
            cache.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return cache;
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedTtlSortedCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        if (cfg.lifespan_ns <= 0) return BuildError.ZeroTtl;
        let shards_vec = CacheVec<TtlSortedCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i: usize = if (cfg.total_max_size > 0)
                distributeShardCapacity(cfg.total_max_size, count, i, true)
            else
                0;
            let shard = TtlSortedCache<V>.withConfig(cfg.lifespan_ns, cap_i, cfg.initial_capacity_per_shard);
            shard.refresh = cfg.refresh_on_hit;
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            shard.clock = cfg.clock;
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedTtlSortedCache<V> {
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
        return CacheCapabilities.ttl().withSharded();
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

    pub fn set(*_, key: []const u8, value: V): V? {
        return _.shards.ptr[_.shardIndex(key)].set(key, value);
    }

    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithLifespanNs(key, value, ttl_ns);
    }

    pub fn remove(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].remove(key);
    }

    /// Returns the earliest expiration timestamp across all shards, or `null` if all shards are empty.
    pub fn nextExpirationNs(*_): i64? {
        let earliest: i64? = null;
        let i: usize = 0;
        while (i < _.shards.len) {
            if (exp := _.shards.ptr[i].nextExpirationNs()) {
                if (cur := earliest) {
                    if (exp < cur) earliest = exp;
                } else {
                    earliest = exp;
                }
            }
            i += 1;
        }
        return earliest;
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

    pub fn pruneAllBudget(*_, budget_per_shard: usize): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].pruneExpiredBudget(budget_per_shard);
            i += 1;
        }
        return total;
    }

    pub fn setLifespanNs(*_, new_ns: i64): void ! SetTtlError {
        if (new_ns == 0) return SetTtlError.ZeroTtl;
        if (new_ns < 0) return SetTtlError.NegativeTtl;
        let i: usize = 0;
        while (i < _.shards.len) {
            * = try _.shards.ptr[i].setLifespanNs(new_ns);
            i += 1;
        }
    }

    pub fn setMaxSize(*_, new_total_size: usize): usize ! SetMaxSizeError {
        if (new_total_size == 0) return SetMaxSizeError.ZeroSize;
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            const cap_i = distributeShardCapacity(new_total_size, _.shards.len, i, true);
            evicted += try _.shards.ptr[i].setMaxSize(cap_i);
            i += 1;
        }
        return evicted;
    }

    pub fn flushAll(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].clear();
            i += 1;
        }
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

    pub fn isEmpty(): bool { return _.len() == 0; }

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

    pub fn aggregatedStats(): AggregatedShardedStats {
        let agg = AggregatedShardedStats.new(_.shards.len);
        let i: usize = 0;
        while (i < _.shards.len) {
            agg.addShard(i, _.shards.ptr[i].metrics(), i == 0);
            i += 1;
        }
        return agg;
    }
}

pub const ShardedTimedSortedCache = ShardedTtlSortedCache;

// ============================================================================
// ShardedTtlSortedCacheBuilder<V>
// ============================================================================

pub struct ShardedTtlSortedCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedTtlSortedCacheBuilder<V> {
        return ShardedTtlSortedCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedTtlSortedCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withLifespanSecs(*_, secs: u64): *ShardedTtlSortedCacheBuilder<V> {
        _.config.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *ShardedTtlSortedCacheBuilder<V> {
        _.config.lifespan_ns = ns;
        return _;
    }

    pub fn withMaxSize(*_, total_size: usize): *ShardedTtlSortedCacheBuilder<V> {
        _.config.total_max_size = total_size;
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *ShardedTtlSortedCacheBuilder<V> {
        _.config.refresh_on_hit = refresh;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedTtlSortedCacheBuilder<V> {
        _.config.clock = clock;
        return _;
    }

    pub fn build(): ShardedTtlSortedCache<V> ! BuildError {
        return ShardedTtlSortedCache<V>.fromConfig(_.config);
    }
}

// ============================================================================
// ShardedTtlCacheU64<V> — Numeric Sharded TTL Cache
// ============================================================================

pub struct ShardedTtlCacheU64<V> {
    pub shards: CacheVec<TtlCacheU64<V> >,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndLifespanNs(shard_count: usize, lifespan_ns: i64): ShardedTtlCacheU64<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        let vec = CacheVec<TtlCacheU64<V> >.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            * = vec.push(TtlCacheU64<V>.withLifespanNs(lifespan_ns));
            i += 1;
        }
        return ShardedTtlCacheU64<V> {
            shards: vec,
            hasher: DefaultShardHasher.new(),
        };
    }

    pub static fn withVirtualClock(shard_count: usize, lifespan_ns: i64, start_ns: i64): ShardedTtlCacheU64<V> {
        let c = ShardedTtlCacheU64<V>.withShardsAndLifespanNs(shard_count, lifespan_ns);
        let i: usize = 0;
        while (i < c.shards.len) {
            c.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return c;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].deinit();
            i += 1;
        }
        _.shards.deinit();
    }

    pub fn advanceVirtualClockNs(*_, delta_ns: i64) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].clock.advanceNs(delta_ns);
            i += 1;
        }
    }

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: u64): usize { return _.hasher.shardIndexU64(key, _.shards.len); }
    pub fn get(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn set(*_, key: u64, value: V): V? { return _.shards.ptr[_.shardIndex(key)].set(key, value); }
    pub fn setWithLifespanNs(*_, key: u64, value: V, ttl_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithLifespanNs(key, value, ttl_ns);
    }
    pub fn remove(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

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

    pub fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].len();
            i += 1;
        }
        return total;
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
}

// ============================================================================
// ShardedLruTtlCacheU64<V> — Numeric Sharded LRU + TTL Cache
// ============================================================================

pub struct ShardedLruTtlCacheU64<V> {
    pub shards: CacheVec<LruTtlCacheU64<V> >,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsSizeAndLifespanNs(
        shard_count: usize,
        total_size: usize,
        lifespan_ns: i64,
    ): ShardedLruTtlCacheU64<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        let vec = CacheVec<LruTtlCacheU64<V> >.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            * = vec.push(LruTtlCacheU64<V>.withSizeAndLifespanNs(cap_i, lifespan_ns));
            i += 1;
        }
        return ShardedLruTtlCacheU64<V> {
            shards: vec,
            hasher: DefaultShardHasher.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].deinit();
            i += 1;
        }
        _.shards.deinit();
    }

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: u64): usize { return _.hasher.shardIndexU64(key, _.shards.len); }
    pub fn get(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn set(*_, key: u64, value: V): V? { return _.shards.ptr[_.shardIndex(key)].set(key, value); }
    pub fn remove(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

    pub fn pruneAll(*_): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].pruneExpired();
            i += 1;
        }
        return total;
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

    pub fn totalEvictions(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].evictions();
            i += 1;
        }
        return total;
    }
}

// ============================================================================
// ShardedExpiringCacheU64<V> — Numeric Sharded Expiring Cache
// ============================================================================

pub struct ShardedExpiringCacheU64<V> {
    pub shards: CacheVec<ExpiringCacheU64<V> >,
    pub hasher: DefaultShardHasher,

    pub static fn withShards(shard_count: usize): ShardedExpiringCacheU64<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        let vec = CacheVec<ExpiringCacheU64<V> >.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            * = vec.push(ExpiringCacheU64<V>.new());
            i += 1;
        }
        return ShardedExpiringCacheU64<V> {
            shards: vec,
            hasher: DefaultShardHasher.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].deinit();
            i += 1;
        }
        _.shards.deinit();
    }

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: u64): usize { return _.hasher.shardIndexU64(key, _.shards.len); }
    pub fn setWithExpiry(*_, key: u64, value: V, exp_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithExpiry(key, value, exp_ns);
    }
    pub fn get(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn remove(*_, key: u64): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

    pub fn pruneAll(*_): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].pruneExpired();
            i += 1;
        }
        return total;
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
}

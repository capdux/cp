// Hash-partitioned sharded LRU + TTL caches (`ShardedLruTtlCache<V>` / `ShardedTimedSizedCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/lru_ttl.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    KeyValuePair,
    LookupResult,
    Return,
    SetMaxSizeError,
    SetTtlError,
    secsToNanos,
} from "../traits.cp";
import { LruTtlCache } from "./lru_ttl.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
    distributeShardCapacity,
} from "./sharded_base.cp";

// ============================================================================
// ShardedLruTtlCache<V> / ShardedTimedSizedCache<V>
// ============================================================================

/// Hash-partitioned combined LRU + TTL cache distributing capacity and TTL across `N` shards.
///
/// Mirrors `cached::stores::sharded::ShardedLruTtlCache`:
/// - Distributes `total_max_size` evenly across shards
/// - Synchronizes `lifespan_ns` and `refresh_on_hit` across all shards
/// - Provides `pruneAll`, `setMaxSize`, `setLifespan`, `setRefresh`, `touch`, `flushAll`, `retain`, `aggregatedStats`
pub struct ShardedLruTtlCache<V> {
    pub shards: CacheVec<LruTtlCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withSizeAndLifespan(total_size: usize, lifespan_secs: u64): ShardedLruTtlCache<V> {
        return ShardedLruTtlCache<V>.withShardsSizeAndLifespanNs(
            DEFAULT_SHARD_COUNT,
            total_size,
            secsToNanos(lifespan_secs),
        );
    }

    pub static fn withShardsSizeAndLifespanNs(
        shard_count: usize,
        total_size: usize,
        lifespan_ns: i64,
    ): ShardedLruTtlCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<LruTtlCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = LruTtlCache<V>.withSizeAndLifespanNs(cap_i, lifespan_ns);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedLruTtlCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn withVirtualClock(
        shard_count: usize,
        total_size: usize,
        lifespan_ns: i64,
        start_ns: i64,
    ): ShardedLruTtlCache<V> {
        let cache = ShardedLruTtlCache<V>.withShardsSizeAndLifespanNs(shard_count, total_size, lifespan_ns);
        let i: usize = 0;
        while (i < cache.shards.len) {
            cache.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return cache;
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedLruTtlCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        if (cfg.total_max_size == 0) return BuildError.ZeroMaxSize;
        if (cfg.lifespan_ns <= 0) return BuildError.ZeroTtl;
        let shards_vec = CacheVec<LruTtlCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(cfg.total_max_size, count, i, true);
            let shard = LruTtlCache<V>.withSizeAndLifespanNs(cap_i, cfg.lifespan_ns);
            shard.refresh = cfg.refresh_on_hit;
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            shard.clock = cfg.clock;
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedLruTtlCache<V> {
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
        return CacheCapabilities.lruTtl().withSharded();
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

    pub fn setWithLifespan(*_, key: []const u8, value: V, lifespan_secs: u64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithLifespan(key, value, lifespan_secs);
    }

    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        return _.shards.ptr[_.shardIndex(key)].setWithLifespanNs(key, value, ttl_ns);
    }

    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): V {
        return _.shards.ptr[_.shardIndex(key)].getOrSetWith(key, producer);
    }

    pub fn getOrSetWithReturn(*_, key: []const u8, producer: fn([]const u8): V): Return<V> {
        return _.shards.ptr[_.shardIndex(key)].getOrSetWithReturn(key, producer);
    }

    pub fn remove(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].remove(key);
    }

    pub fn touch(*_, key: []const u8): bool {
        return _.shards.ptr[_.shardIndex(key)].touch(key);
    }

    pub fn getRemainingTtlNs(key: []const u8): i64? {
        return _.shards.ptr[_.shardIndex(key)].getRemainingTtlNs(key);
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

    pub fn setLifespanNs(*_, new_lifespan_ns: i64): void ! SetTtlError {
        if (new_lifespan_ns == 0) return SetTtlError.ZeroTtl;
        if (new_lifespan_ns < 0) return SetTtlError.NegativeTtl;
        let i: usize = 0;
        while (i < _.shards.len) {
            * = try _.shards.ptr[i].setLifespanNs(new_lifespan_ns);
            i += 1;
        }
    }

    pub fn setRefresh(*_, refresh: bool) {
        let i: usize = 0;
        while (i < _.shards.len) {
            * = _.shards.ptr[i].setRefresh(refresh);
            i += 1;
        }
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

pub const ShardedTimedSizedCache = ShardedLruTtlCache;

// ============================================================================
// ShardedLruTtlCacheBuilder<V>
// ============================================================================

pub struct ShardedLruTtlCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedLruTtlCacheBuilder<V> {
        return ShardedLruTtlCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedLruTtlCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withMaxSize(*_, total_size: usize): *ShardedLruTtlCacheBuilder<V> {
        _.config.total_max_size = total_size;
        return _;
    }

    pub fn withLifespanSecs(*_, secs: u64): *ShardedLruTtlCacheBuilder<V> {
        _.config.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *ShardedLruTtlCacheBuilder<V> {
        _.config.lifespan_ns = ns;
        return _;
    }

    pub fn withTtl(*_, dur: Duration): *ShardedLruTtlCacheBuilder<V> {
        _.config.lifespan_ns = dur.toNanos();
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *ShardedLruTtlCacheBuilder<V> {
        _.config.refresh_on_hit = refresh;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedLruTtlCacheBuilder<V> {
        _.config.clock = clock;
        return _;
    }

    pub fn build(): ShardedLruTtlCache<V> ! BuildError {
        return ShardedLruTtlCache<V>.fromConfig(_.config);
    }
}

pub const ShardedTimedSizedCacheBuilder = ShardedLruTtlCacheBuilder;

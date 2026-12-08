// Hash-partitioned sharded TTL caches (`ShardedTtlCache<V>` / `ShardedTimedCache<V>`, builders)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/ttl.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    KeyValuePair,
    LookupResult,
    Return,
    SetTtlError,
    secsToNanos,
} from "../traits.cp";
import { TtlCache } from "./ttl.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
} from "./sharded_base.cp";

// ============================================================================
// ShardedTtlCache<V> / ShardedTimedCache<V>
// ============================================================================

/// Hash-partitioned TTL cache distributing keys across `N` independent `TtlCache<V>` shards.
///
/// Mirrors `cached::stores::sharded::ShardedTtlCache`:
/// - Synchronized default lifespan & refresh-on-hit across all shards
/// - Supports `pruneAll`, `pruneShard`, `advanceVirtualClockNs` (for deterministic tests),
///   `touch`, `getRemainingTtlNs`, `flushAll`, `retain`, `aggregatedStats`
pub struct ShardedTtlCache<V> {
    pub shards: CacheVec<TtlCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withLifespan(lifespan_secs: u64): ShardedTtlCache<V> {
        return ShardedTtlCache<V>.withShardsAndLifespanNs(DEFAULT_SHARD_COUNT, secsToNanos(lifespan_secs));
    }

    pub static fn withShardsAndLifespanNs(shard_count: usize, lifespan_ns: i64): ShardedTtlCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<TtlCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            let shard = TtlCache<V>.withLifespanNs(lifespan_ns);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedTtlCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn withVirtualClock(shard_count: usize, lifespan_ns: i64, start_ns: i64): ShardedTtlCache<V> {
        let cache = ShardedTtlCache<V>.withShardsAndLifespanNs(shard_count, lifespan_ns);
        let i: usize = 0;
        while (i < cache.shards.len) {
            cache.shards.ptr[i].clock = CacheClock.virtualClock(start_ns);
            i += 1;
        }
        return cache;
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedTtlCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        if (cfg.lifespan_ns <= 0) {
            return BuildError.ZeroTtl;
        }
        let shards_vec = CacheVec<TtlCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            let shard = TtlCache<V>.withLifespanAndCapacity(cfg.lifespan_ns, cfg.initial_capacity_per_shard);
            shard.refresh = cfg.refresh_on_hit;
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            shard.clock = cfg.clock;
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedTtlCache<V> {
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

    /// Advances virtual clocks on all shards in lockstep (useful for deterministic testing).
    pub fn advanceVirtualClockNs(*_, delta_ns: i64) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].clock.advanceNs(delta_ns);
            i += 1;
        }
    }

    pub fn get(*_, key: []const u8): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].get(key);
    }

    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].getWithStatus(key);
    }

    pub fn peek(key: []const u8): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].peek(key);
    }

    pub fn containsKey(key: []const u8): bool {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].containsKey(key);
    }

    pub fn set(*_, key: []const u8, value: V): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].set(key, value);
    }

    pub fn setWithLifespan(*_, key: []const u8, value: V, lifespan_secs: u64): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].setWithLifespan(key, value, lifespan_secs);
    }

    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].setWithLifespanNs(key, value, ttl_ns);
    }

    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): V {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].getOrSetWith(key, producer);
    }

    pub fn getOrSetWithReturn(*_, key: []const u8, producer: fn([]const u8): V): Return<V> {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].getOrSetWithReturn(key, producer);
    }

    pub fn remove(*_, key: []const u8): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].remove(key);
    }

    pub fn touch(*_, key: []const u8): bool {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].touch(key);
    }

    pub fn extendTtlNs(*_, key: []const u8, extra_ns: i64): bool {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].extendTtlNs(key, extra_ns);
    }

    pub fn getRemainingTtlNs(key: []const u8): i64? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].getRemainingTtlNs(key);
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

    pub fn setLifespan(*_, lifespan_secs: u64): void ! SetTtlError {
        if (lifespan_secs == 0) return SetTtlError.ZeroTtl;
        try _.setLifespanNs(secsToNanos(lifespan_secs));
    }

    pub fn setRefresh(*_, refresh: bool) {
        let i: usize = 0;
        while (i < _.shards.len) {
            * = _.shards.ptr[i].setRefresh(refresh);
            i += 1;
        }
    }

    /// Prunes expired entries across all shards, returning total count removed.
    pub fn pruneAll(*_): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].pruneExpired();
            i += 1;
        }
        return total;
    }

    /// Prunes expired entries in a single shard.
    pub fn pruneShard(*_, shard_id: usize): usize {
        if (shard_id >= _.shards.len) return 0;
        return _.shards.ptr[shard_id].pruneExpired();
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

pub const ShardedTimedCache = ShardedTtlCache;

// ============================================================================
// ShardedTtlCacheBuilder<V>
// ============================================================================

pub struct ShardedTtlCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedTtlCacheBuilder<V> {
        return ShardedTtlCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedTtlCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withLifespanSecs(*_, secs: u64): *ShardedTtlCacheBuilder<V> {
        _.config.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *ShardedTtlCacheBuilder<V> {
        _.config.lifespan_ns = ns;
        return _;
    }

    pub fn withTtl(*_, dur: Duration): *ShardedTtlCacheBuilder<V> {
        _.config.lifespan_ns = dur.toNanos();
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *ShardedTtlCacheBuilder<V> {
        _.config.refresh_on_hit = refresh;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedTtlCacheBuilder<V> {
        _.config.clock = clock;
        return _;
    }

    pub fn build(): ShardedTtlCache<V> ! BuildError {
        return ShardedTtlCache<V>.fromConfig(_.config);
    }
}

pub const ShardedTimedCacheBuilder = ShardedTtlCacheBuilder;

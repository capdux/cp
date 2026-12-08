// Hash-partitioned sharded LRU caches (`ShardedLruCache<V>` / `ShardedSizedCache<V>`, builders)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/lru.rs)

import {
    BuildError,
    CacheCapabilities,
    CacheMetrics,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    KeyValuePair,
    LookupResult,
    Return,
    SetMaxSizeError,
} from "../traits.cp";
import { LruCache, LruCacheU64 } from "./lru.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
    distributeShardCapacity,
    validateShardCount,
} from "./sharded_base.cp";

// ============================================================================
// ShardedLruCache<V> / ShardedSizedCache<V>
// ============================================================================

/// Hash-partitioned bounded LRU cache distributing capacity across `N` independent `LruCache<V>` shards.
///
/// Mirrors `cached::stores::sharded::ShardedLruCache`:
/// - Even capacity distribution via `distributeShardCapacity`
/// - Dynamic `setMaxSize` / `resize` rebalancing capacity across all shards
/// - Per-shard metrics & `aggregatedStats()` with load skew tracking
pub struct ShardedLruCache<V> {
    pub shards: CacheVec<LruCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withSize(total_size: usize): ShardedLruCache<V> {
        return ShardedLruCache<V>.withShardsAndSize(DEFAULT_SHARD_COUNT, total_size);
    }

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedLruCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<LruCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = LruCache<V>.withSize(cap_i);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedLruCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedLruCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        if (cfg.total_max_size == 0) {
            return BuildError.ZeroMaxSize;
        }
        let shards_vec = CacheVec<LruCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(cfg.total_max_size, count, i, true);
            let shard = LruCache<V>.withSize(cap_i);
            shard.hasher = cfg.shard_hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedLruCache<V> {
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
        return CacheCapabilities.lru().withSharded();
    }

    pub fn shardCount(): usize {
        return _.shards.len;
    }

    pub fn shardIndex(key: []const u8): usize {
        return _.hasher.shardIndex(key, _.shards.len);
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

    pub fn insert(*_, key: []const u8, value: V): V? {
        return _.set(key, value);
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

    /// Rebalances total capacity across all shards, evicting excess LRU entries per shard.
    pub fn setMaxSize(*_, new_total_size: usize): usize ! SetMaxSizeError {
        if (new_total_size == 0) {
            return SetMaxSizeError.ZeroSize;
        }
        let total_evicted: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            const cap_i = distributeShardCapacity(new_total_size, _.shards.len, i, true);
            const ev = try _.shards.ptr[i].setSize(cap_i);
            total_evicted += ev;
            i += 1;
        }
        return total_evicted;
    }

    pub fn resize(*_, new_total_size: usize): usize {
        const target: usize = if (new_total_size > 0) new_total_size else _.shards.len;
        return _.setMaxSize(target) catch 0;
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

    pub fn batchGet(*_, keys_in: []const []const u8, out: *CacheVec<V?>) {
        let i: usize = 0;
        while (i < keys_in.len) {
            * = out.push(_.get(keys_in[i]));
            i += 1;
        }
    }

    pub fn batchRemove(*_, keys_in: []const []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < keys_in.len) {
            if (_.remove(keys_in[i]) != null) {
                removed += 1;
            }
            i += 1;
        }
        return removed;
    }

    pub fn collectEntries(out: *CacheVec<KeyValuePair<V> >) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].collectEntries(out);
            i += 1;
        }
    }

    pub fn shardLen(shard_id: usize): usize {
        if (shard_id >= _.shards.len) return 0;
        return _.shards.ptr[shard_id].len();
    }

    pub fn shardCapacity(shard_id: usize): usize {
        if (shard_id >= _.shards.len) return 0;
        return _.shards.ptr[shard_id].capacity();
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

pub const ShardedSizedCache = ShardedLruCache;

// ============================================================================
// ShardedLruCacheBuilder<V>
// ============================================================================

pub struct ShardedLruCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedLruCacheBuilder<V> {
        return ShardedLruCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedLruCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withMaxSize(*_, total_size: usize): *ShardedLruCacheBuilder<V> {
        _.config.total_max_size = total_size;
        return _;
    }

    pub fn withHasher(*_, hasher: DefaultShardHasher): *ShardedLruCacheBuilder<V> {
        _.config.shard_hasher = hasher;
        return _;
    }

    pub fn build(): ShardedLruCache<V> ! BuildError {
        return ShardedLruCache<V>.fromConfig(_.config);
    }
}

pub const ShardedSizedCacheBuilder = ShardedLruCacheBuilder;

// ============================================================================
// ShardedLruCacheU64<V>
// ============================================================================

pub struct ShardedLruCacheU64<V> {
    pub shards: CacheVec<LruCacheU64<V> >,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedLruCacheU64<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        let vec = CacheVec<LruCacheU64<V> >.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            * = vec.push(LruCacheU64<V>.withSize(cap_i));
            i += 1;
        }
        return ShardedLruCacheU64<V> {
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

    pub fn shardCount(): usize {
        return _.shards.len;
    }

    pub fn shardIndex(key: u64): usize {
        return _.hasher.shardIndexU64(key, _.shards.len);
    }

    pub fn get(*_, key: u64): V? {
        return _.shards.ptr[_.shardIndex(key)].get(key);
    }

    pub fn set(*_, key: u64, value: V): V? {
        return _.shards.ptr[_.shardIndex(key)].set(key, value);
    }

    pub fn remove(*_, key: u64): V? {
        return _.shards.ptr[_.shardIndex(key)].remove(key);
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

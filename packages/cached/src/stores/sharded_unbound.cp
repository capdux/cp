// Hash-partitioned sharded unbounded caches (`ShardedUnboundCache<V>`, `ShardedUnboundCacheU64<V>`, builders)
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/unbound.rs)

import {
    BuildError,
    CacheCapabilities,
    CacheMetrics,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    KeyValuePair,
    LookupResult,
    Return,
} from "../traits.cp";
import { UnboundCache, UnboundCacheU64 } from "./unbound.cp";
import {
    AggregatedShardedStats,
    DefaultShardHasher,
    ShardLock,
    ShardMetrics,
    ShardedCacheConfig,
    validateShardCount,
} from "./sharded_base.cp";

// ============================================================================
// ShardedUnboundCache<V> — Multi-Shard String-Keyed Unbounded Cache
// ============================================================================

/// Hash-partitioned unbounded cache distributing keys across `N` independent `UnboundCache<V>` shards.
///
/// Mirrors `cached::stores::sharded::ShardedUnboundCache`:
/// - O(1) shard routing via `DefaultShardHasher`
/// - Per-shard `Mutex` synchronization slots for concurrent access isolation
/// - Aggregated metrics (`totalHits`, `totalMisses`, `aggregatedStats`, `shardMetrics`)
/// - Full batch operations (`batchGet`, `batchRemove`, `flushAll`, `retain`)
pub struct ShardedUnboundCache<V> {
    pub shards: CacheVec<UnboundCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn new(): ShardedUnboundCache<V> {
        return ShardedUnboundCache<V>.withShards(DEFAULT_SHARD_COUNT);
    }

    pub static fn withShards(shard_count: usize): ShardedUnboundCache<V> {
        return ShardedUnboundCache<V>.withShardsAndCapacity(shard_count, 16);
    }

    pub static fn withShardsAndCapacity(shard_count: usize, cap_per_shard: usize): ShardedUnboundCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<UnboundCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const inner_hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(UnboundCache<V>.withCapacityAndHasher(cap_per_shard, inner_hasher));
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedUnboundCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
        };
    }

    pub static fn fromConfig(cfg: ShardedCacheConfig): ShardedUnboundCache<V> ! BuildError {
        const count = try cfg.resolvedShardCount();
        let shards_vec = CacheVec<UnboundCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const inner_hasher = cfg.shard_hasher.innerHasherForShard(i);
            * = shards_vec.push(UnboundCache<V>.withCapacityAndHasher(cfg.initial_capacity_per_shard, inner_hasher));
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedUnboundCache<V> {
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
        return CacheCapabilities.unbounded().withSharded();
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

    pub fn setIfAbsent(*_, key: []const u8, value: V): bool {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].setIfAbsent(key, value);
    }

    pub fn replaceIfPresent(*_, key: []const u8, value: V): V? {
        const sid = _.shardIndex(key);
        return _.shards.ptr[sid].replaceIfPresent(key, value);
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

    /// Clears all shards.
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

    /// Clears a single shard by index.
    pub fn clearShard(*_, shard_id: usize): bool {
        if (shard_id >= _.shards.len) return false;
        _.shards.ptr[shard_id].clear();
        return true;
    }

    /// Retains entries across all shards matching `pred(key, value)`. Returns total removed.
    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        let total_removed: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total_removed += _.shards.ptr[i].retain(pred);
            i += 1;
        }
        return total_removed;
    }

    pub fn shrinkAllToFit(*_) {
        let i: usize = 0;
        while (i < _.shards.len) {
            * = _.shards.ptr[i].shrinkToFit();
            i += 1;
        }
    }

    pub fn collectKeys(out: *CacheVec<[]const u8>) {
        let i: usize = 0;
        while (i < _.shards.len) {
            _.shards.ptr[i].collectKeys(out);
            i += 1;
        }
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

    pub fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].len();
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
// ShardedUnboundCacheBuilder<V>
// ============================================================================

pub struct ShardedUnboundCacheBuilder<V> {
    pub config: ShardedCacheConfig,

    pub static fn new(): ShardedUnboundCacheBuilder<V> {
        return ShardedUnboundCacheBuilder<V> {
            config: ShardedCacheConfig.defaultConfig(),
        };
    }

    pub fn withShards(*_, shards: usize): *ShardedUnboundCacheBuilder<V> {
        _.config.shard_count = shards;
        return _;
    }

    pub fn withInitialCapacityPerShard(*_, cap: usize): *ShardedUnboundCacheBuilder<V> {
        _.config.initial_capacity_per_shard = cap;
        return _;
    }

    pub fn withHasher(*_, hasher: DefaultShardHasher): *ShardedUnboundCacheBuilder<V> {
        _.config.shard_hasher = hasher;
        return _;
    }

    pub fn build(): ShardedUnboundCache<V> ! BuildError {
        return ShardedUnboundCache<V>.fromConfig(_.config);
    }
}

// ============================================================================
// ShardedUnboundCacheU64<V> — Numeric Sharded Unbounded Cache
// ============================================================================

pub struct ShardedUnboundCacheU64<V> {
    pub shards: CacheVec<UnboundCacheU64<V> >,
    pub hasher: DefaultShardHasher,

    pub static fn withShards(shard_count: usize): ShardedUnboundCacheU64<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        let vec = CacheVec<UnboundCacheU64<V> >.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            * = vec.push(UnboundCacheU64<V>.new());
            i += 1;
        }
        return ShardedUnboundCacheU64<V> {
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

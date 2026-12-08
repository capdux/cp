// Sharded wrappers for advanced eviction policies: WeightedLRU, SIEVE, TinyLFU, and FIFO

import {
    BuildError,
    CacheVec,
    DEFAULT_SHARD_COUNT,
} from "../traits.cp";
import {
    DefaultShardHasher,
    ShardLock,
    distributeShardCapacity,
} from "./sharded_base.cp";
import { WeightedLruCache } from "./weighted.cp";
import { SieveCache, FifoCache } from "./fifo.cp";
import { TinyLfuCache } from "./lfu.cp";

// ============================================================================
// ShardedWeightedLruCache<V>
// ============================================================================

/// Hash-partitioned byte/cost-weighted LRU cache distributing weight budget across `N` shards.
pub struct ShardedWeightedLruCache<V> {
    pub shards: CacheVec<WeightedLruCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndWeight(shard_count: usize, total_max_weight: u64): ShardedWeightedLruCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const per_shard_w: u64 = if (total_max_weight >= (count as u64))
            (total_max_weight / (count as u64))
        else
            1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<WeightedLruCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            let shard = WeightedLruCache<V>.withMaxWeight(per_shard_w);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedWeightedLruCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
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

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: []const u8): usize { return _.hasher.shardIndex(key, _.shards.len); }

    pub fn setWeighted(*_, key: []const u8, value: V, weight: u64): bool {
        return _.shards.ptr[_.shardIndex(key)].setWeighted(key, value, weight);
    }

    pub fn get(*_, key: []const u8): V? {
        return _.shards.ptr[_.shardIndex(key)].get(key);
    }

    pub fn remove(*_, key: []const u8): V? {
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

    pub fn totalWeight(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].currentWeight();
            i += 1;
        }
        return total;
    }
}

// ============================================================================
// ShardedSieveCache<V>
// ============================================================================

/// Hash-partitioned SIEVE cache distributing capacity across `N` independent `SieveCache<V>` shards.
pub struct ShardedSieveCache<V> {
    pub shards: CacheVec<SieveCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedSieveCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<SieveCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = SieveCache<V>.withSize(cap_i);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedSieveCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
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

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: []const u8): usize { return _.hasher.shardIndex(key, _.shards.len); }
    pub fn get(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn set(*_, key: []const u8, value: V): V? { return _.shards.ptr[_.shardIndex(key)].set(key, value); }
    pub fn remove(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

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
// ShardedTinyLfuCache<V>
// ============================================================================

/// Hash-partitioned TinyLFU cache distributing capacity across `N` independent `TinyLfuCache<V>` shards.
pub struct ShardedTinyLfuCache<V> {
    pub shards: CacheVec<TinyLfuCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedTinyLfuCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<TinyLfuCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = TinyLfuCache<V>.withSize(cap_i);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedTinyLfuCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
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

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: []const u8): usize { return _.hasher.shardIndex(key, _.shards.len); }
    pub fn get(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn setAdmitted(*_, key: []const u8, value: V): bool {
        return _.shards.ptr[_.shardIndex(key)].setAdmitted(key, value);
    }
    pub fn remove(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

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

    pub fn totalRejectedAdmissions(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.shards.len) {
            total += _.shards.ptr[i].rejectedAdmissions();
            i += 1;
        }
        return total;
    }
}

// ============================================================================
// ShardedFifoCache<V>
// ============================================================================

/// Hash-partitioned FIFO cache distributing capacity across `N` independent `FifoCache<V>` shards.
pub struct ShardedFifoCache<V> {
    pub shards: CacheVec<FifoCache<V> >,
    pub locks: CacheVec<ShardLock>,
    pub hasher: DefaultShardHasher,

    pub static fn withShardsAndSize(shard_count: usize, total_size: usize): ShardedFifoCache<V> {
        const count: usize = if (shard_count > 0) shard_count else 1;
        const hasher = DefaultShardHasher.new();
        let shards_vec = CacheVec<FifoCache<V> >.withCapacity(count);
        let locks_vec = CacheVec<ShardLock>.withCapacity(count);
        let i: usize = 0;
        while (i < count) {
            const cap_i = distributeShardCapacity(total_size, count, i, true);
            let shard = FifoCache<V>.withSize(cap_i);
            shard.hasher = hasher.innerHasherForShard(i);
            * = shards_vec.push(shard);
            * = locks_vec.push(ShardLock.init());
            i += 1;
        }
        return ShardedFifoCache<V> {
            shards: shards_vec,
            locks: locks_vec,
            hasher: hasher,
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

    pub fn shardCount(): usize { return _.shards.len; }
    pub fn shardIndex(key: []const u8): usize { return _.hasher.shardIndex(key, _.shards.len); }
    pub fn get(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].get(key); }
    pub fn set(*_, key: []const u8, value: V): V? { return _.shards.ptr[_.shardIndex(key)].set(key, value); }
    pub fn remove(*_, key: []const u8): V? { return _.shards.ptr[_.shardIndex(key)].remove(key); }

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
}

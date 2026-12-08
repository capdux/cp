// Sharded cache foundation: configuration, shard hashing, capacity distribution & telemetry aggregation
// Migrated from crates.io/cached@4.2.0 (src/stores/sharded/mod.rs)

import {
    BuildError,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_SHARD_COUNT,
    KeyHashAlgorithm,
    KeyHasher,
    MAX_SHARD_COUNT,
    hashFnv1a,
    hashWyhash,
    hashXxhash3,
    nextPowerOfTwo,
} from "../traits.cp";

const std = @import("std");

// ============================================================================
// Shard Count Validation & Capacity Distribution
// ============================================================================

/// Validates a requested shard count (must be in `[1, MAX_SHARD_COUNT]`).
pub fn validateShardCount(shards: usize): usize ! BuildError {
    if (shards == 0 || shards > MAX_SHARD_COUNT) {
        return BuildError.InvalidShardCount;
    }
    return shards;
}

/// Rounds `shards` up to the next power of two, clamped to `[1, MAX_SHARD_COUNT]`.
pub fn nextPowerOfTwoShards(shards: usize): usize {
    if (shards <= 1) {
        return 1;
    }
    if (shards >= MAX_SHARD_COUNT) {
        return MAX_SHARD_COUNT;
    }
    return nextPowerOfTwo(shards, 1);
}

/// Returns `true` if `n` is a non-zero power of two.
pub fn isPowerOfTwoShards(n: usize): bool {
    return n > 0 && ((n & (n - 1)) == 0);
}

/// Distributes a total capacity `total_size` across `shard_count` shards evenly,
/// giving the first `total_size % shard_count` shards one extra slot so the sum equals `total_size`
/// (with a minimum of 1 per shard when `enforce_min_one` is true).
pub fn distributeShardCapacity(total_size: usize, shard_count: usize, shard_idx: usize, enforce_min_one: bool): usize {
    if (shard_count == 0) {
        return total_size;
    }
    const base = total_size / shard_count;
    const rem = total_size % shard_count;
    const extra: usize = if (shard_idx < rem) 1 else 0;
    const res = base + extra;
    if (enforce_min_one && res == 0) {
        return 1;
    }
    return res;
}

/// Computes the exact sum of capacities distributed across all `shard_count` shards.
pub fn totalDistributedCapacity(total_size: usize, shard_count: usize, enforce_min_one: bool): usize {
    if (shard_count == 0) {
        return 0;
    }
    if (enforce_min_one && total_size < shard_count) {
        return shard_count;
    }
    return total_size;
}

// ============================================================================
// DefaultShardHasher — Fast Hash-Based Shard Router
// ============================================================================

/// Routing strategy for mapping a 64-bit hash to a shard index in `[0, shard_count)`.
pub enum ShardRoutingMode: u8 {
    /// Fast bitmask `hash & (shard_count - 1)` when `shard_count` is power-of-two, else modulo.
    BitmaskOrMod = 0,
    /// Multiply-high Lemire fast-range reduction `((hash >> 32) * shard_count) >> 32`.
    FastRange = 1,
    /// Upper-bits shift mixing `(hash ^ (hash >> 33)) % shard_count`.
    UpperMix = 2,
}

/// Default shard hasher matching `cached::stores::sharded::DefaultShardHasher`.
///
/// Uses `cap:hash` Wyhash (or FNV-1a / XxHash3) with a mixing seed distinct from the inner
/// per-shard hash table seed so shard selection and inner bucket placement are statistically
/// independent (preventing bucket clustering inside each shard).
pub struct DefaultShardHasher {
    pub algorithm: KeyHashAlgorithm,
    pub seed: u64,
    pub routing: ShardRoutingMode,

    pub static fn new(): DefaultShardHasher {
        return DefaultShardHasher {
            algorithm: KeyHashAlgorithm.Wyhash,
            seed: 0x517c_c1b7_2722_0a95,
            routing: ShardRoutingMode.BitmaskOrMod,
        };
    }

    pub static fn withSeed(seed: u64): DefaultShardHasher {
        return DefaultShardHasher {
            algorithm: KeyHashAlgorithm.Wyhash,
            seed: seed,
            routing: ShardRoutingMode.BitmaskOrMod,
        };
    }

    pub static fn fnv1a(): DefaultShardHasher {
        return DefaultShardHasher {
            algorithm: KeyHashAlgorithm.Fnv1a,
            seed: 0,
            routing: ShardRoutingMode.UpperMix,
        };
    }

    pub static fn xxhash3(seed: u64): DefaultShardHasher {
        return DefaultShardHasher {
            algorithm: KeyHashAlgorithm.Xxhash3,
            seed: seed,
            routing: ShardRoutingMode.FastRange,
        };
    }

    pub fn hashBytes(key: []const u8): u64 {
        if (_.algorithm == KeyHashAlgorithm.Fnv1a) {
            return hashFnv1a(key) ^ _.seed;
        }
        if (_.algorithm == KeyHashAlgorithm.Xxhash3) {
            return hashXxhash3(key, _.seed);
        }
        return hashWyhash(key, _.seed);
    }

    pub fn hashU64(key: u64): u64 {
        let x: u64 = key ^ _.seed;
        x = (x ^ (x >> 30)) *% 0xbf58_476d_1ce4_e5b9;
        x = (x ^ (x >> 27)) *% 0x94d0_49bb_1331_11eb;
        x = x ^ (x >> 31);
        return x;
    }

    /// Maps a precomputed 64-bit hash to a shard index in `[0, shard_count)`.
    pub fn indexForHash(hash: u64, shard_count: usize): usize {
        if (shard_count <= 1) {
            return 0;
        }
        if (_.routing == ShardRoutingMode.FastRange) {
            const hi: u64 = hash >> 32;
            return ((hi * (shard_count as u64)) >> 32) as usize;
        }
        if (_.routing == ShardRoutingMode.UpperMix) {
            const mixed = hash ^ (hash >> 33);
            if (isPowerOfTwoShards(shard_count)) {
                return (mixed as usize) & (shard_count - 1);
            }
            return (mixed as usize) % shard_count;
        }
        if (isPowerOfTwoShards(shard_count)) {
            return (hash as usize) & (shard_count - 1);
        }
        return (hash as usize) % shard_count;
    }

    /// Computes the shard index for a byte-slice key.
    pub fn shardIndex(key: []const u8, shard_count: usize): usize {
        return _.indexForHash(_.hashBytes(key), shard_count);
    }

    /// Computes the shard index for a `u64` key.
    pub fn shardIndexU64(key: u64, shard_count: usize): usize {
        return _.indexForHash(_.hashU64(key), shard_count);
    }

    /// Derives an independent inner `KeyHasher` for shard `shard_idx`.
    pub fn innerHasherForShard(shard_idx: usize): KeyHasher {
        const mixed_seed = _.seed ^ ((shard_idx as u64 + 1) *% 0x9e37_79b9_7f4a_7c15);
        return KeyHasher {
            algorithm: _.algorithm,
            seed: mixed_seed,
        };
    }
}

/// Alias matching `ShardHasher`.
pub type ShardHasher = DefaultShardHasher;

// ============================================================================
// ShardedCacheConfig
// ============================================================================

/// Shared configuration block for all sharded cache implementations.
pub struct ShardedCacheConfig {
    pub shard_count: usize,
    pub total_max_size: usize,
    pub initial_capacity_per_shard: usize,
    pub lifespan_ns: i64,
    pub refresh_on_hit: bool,
    pub round_shards_to_pow2: bool,
    pub shard_hasher: DefaultShardHasher,
    pub clock: CacheClock,

    pub static fn defaultConfig(): ShardedCacheConfig {
        return ShardedCacheConfig {
            shard_count: DEFAULT_SHARD_COUNT,
            total_max_size: 0,
            initial_capacity_per_shard: 16,
            lifespan_ns: 0,
            refresh_on_hit: false,
            round_shards_to_pow2: false,
            shard_hasher: DefaultShardHasher.new(),
            clock: CacheClock.system(),
        };
    }

    pub static fn withShards(shards: usize): ShardedCacheConfig {
        let cfg = ShardedCacheConfig.defaultConfig();
        cfg.shard_count = shards;
        return cfg;
    }

    pub fn withMaxSize(*_, total_size: usize): *ShardedCacheConfig {
        _.total_max_size = total_size;
        return _;
    }

    pub fn withLifespanNs(*_, ttl_ns: i64): *ShardedCacheConfig {
        _.lifespan_ns = ttl_ns;
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *ShardedCacheConfig {
        _.refresh_on_hit = refresh;
        return _;
    }

    pub fn withPow2Rounding(*_, enable: bool): *ShardedCacheConfig {
        _.round_shards_to_pow2 = enable;
        return _;
    }

    pub fn withHasher(*_, hasher: DefaultShardHasher): *ShardedCacheConfig {
        _.shard_hasher = hasher;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ShardedCacheConfig {
        _.clock = clock;
        return _;
    }

    pub fn resolvedShardCount(): usize ! BuildError {
        const raw = try validateShardCount(_.shard_count);
        if (_.round_shards_to_pow2) {
            return nextPowerOfTwoShards(raw);
        }
        return raw;
    }
}

// ============================================================================
// Per-Shard & Aggregated Sharded Telemetry
// ============================================================================

/// Metrics snapshot for a single shard inside a sharded cache.
pub struct ShardMetrics {
    pub shard_id: usize,
    pub metrics: CacheMetrics,

    pub static fn new(shard_id: usize, metrics: CacheMetrics): ShardMetrics {
        return ShardMetrics {
            shard_id: shard_id,
            metrics: metrics,
        };
    }
}

/// Aggregated statistics across all shards, including balance/skew diagnostics.
pub struct AggregatedShardedStats {
    pub shard_count: usize,
    pub total: CacheMetrics,
    pub min_shard_len: usize,
    pub max_shard_len: usize,
    pub empty_shards: usize,
    pub busiest_shard_id: usize,

    pub static fn new(shard_count: usize): AggregatedShardedStats {
        return AggregatedShardedStats {
            shard_count: shard_count,
            total: CacheMetrics.new(),
            min_shard_len: 0,
            max_shard_len: 0,
            empty_shards: 0,
            busiest_shard_id: 0,
        };
    }

    /// Incorporates a single shard's metrics into the aggregate.
    pub fn addShard(*_, shard_id: usize, m: CacheMetrics, is_first: bool) {
        _.total.merge(m);
        if (is_first) {
            _.min_shard_len = m.current_len;
            _.max_shard_len = m.current_len;
            _.busiest_shard_id = shard_id;
        } else {
            if (m.current_len < _.min_shard_len) {
                _.min_shard_len = m.current_len;
            }
            if (m.current_len > _.max_shard_len) {
                _.max_shard_len = m.current_len;
                _.busiest_shard_id = shard_id;
            }
        }
        if (m.current_len == 0) {
            _.empty_shards += 1;
        }
    }

    /// Average entries per shard.
    pub fn meanShardLen(): f64 {
        if (_.shard_count == 0) {
            return 0.0;
        }
        return (_.total.current_len as f64) / (_.shard_count as f64);
    }

    /// Skew factor `max_shard_len / mean_shard_len` (1.0 = perfectly balanced; 0.0 if empty).
    pub fn loadSkew(): f64 {
        const mean = _.meanShardLen();
        if (mean <= 0.0) {
            return 0.0;
        }
        return (_.max_shard_len as f64) / mean;
    }

    pub fn totalHits(): u64 {
        return _.total.hits;
    }

    pub fn totalMisses(): u64 {
        return _.total.misses;
    }

    pub fn totalEvictions(): u64 {
        return _.total.evictions;
    }

    pub fn totalExpirations(): u64 {
        return _.total.expirations;
    }

    pub fn totalLen(): usize {
        return _.total.current_len;
    }

    pub fn totalCapacity(): usize {
        return _.total.capacity;
    }
}

// ============================================================================
// Key Batch Partitioning Helper
// ============================================================================

/// Entry pairing a key with its original batch index and resolved shard index.
pub struct PartitionedKey {
    pub batch_index: usize,
    pub shard_index: usize,
    pub key: []const u8,
}

/// Partitions a slice of keys by shard index into `out` for cache-friendly batch operations.
pub fn partitionKeys(
    keys_in: []const []const u8,
    hasher: DefaultShardHasher,
    shard_count: usize,
    out: *CacheVec<PartitionedKey>,
) {
    let i: usize = 0;
    while (i < keys_in.len) {
        const sid = hasher.shardIndex(keys_in[i], shard_count);
        * = out.push(PartitionedKey {
            batch_index: i,
            shard_index: sid,
            key: keys_in[i],
        });
        i += 1;
    }
}

/// Counts how many keys in `keys_in` map to each shard, writing counts into `counts_out`.
pub fn histogramKeyDistribution(
    keys_in: []const []const u8,
    hasher: DefaultShardHasher,
    shard_count: usize,
    counts_out: *CacheVec<usize>,
) {
    counts_out.clear();
    let s: usize = 0;
    while (s < shard_count) {
        * = counts_out.push(0);
        s += 1;
    }
    let i: usize = 0;
    while (i < keys_in.len) {
        const sid = hasher.shardIndex(keys_in[i], shard_count);
        if (sid < counts_out.len) {
            counts_out.ptr[sid] += 1;
        }
        i += 1;
    }
}

/// Standalone shard index helper using the default Wyhash shard hasher.
pub fn shardIndex(key: []const u8, shard_count: usize): usize {
    return DefaultShardHasher.new().shardIndex(key, shard_count);
}

// ============================================================================
// ShardLock — Per-Shard Synchronization State & Contention Telemetry
// ============================================================================

/// Lightweight per-shard lock slot tracking ownership state and contention counts.
pub struct ShardLock {
    pub locked: bool,
    pub acquisitions: u64,
    pub contentions: u64,

    pub static fn init(): ShardLock {
        return ShardLock {
            locked: false,
            acquisitions: 0,
            contentions: 0,
        };
    }

    pub fn tryLock(*_): bool {
        if (_.locked) {
            _.contentions += 1;
            return false;
        }
        _.locked = true;
        _.acquisitions += 1;
        return true;
    }

    pub fn unlock(*_) {
        _.locked = false;
    }

    pub fn isLocked(): bool {
        return _.locked;
    }
}

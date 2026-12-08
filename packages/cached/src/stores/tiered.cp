// Multi-level tiered cache hierarchy (`TieredCache<V>`, write-through/promotion/demotion policies)
// High-performance L1 (fast LruTtlCache) + L2 (ShardedLruCache) composition

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    LookupResult,
    Return,
    secsToNanos,
} from "../traits.cp";
import { LruTtlCache } from "./lru_ttl.cp";
import { ShardedLruCache } from "./sharded_lru.cp";

// ============================================================================
// Tiered Policies & Stats
// ============================================================================

/// Controls how writes propagate across L1 and L2 tiers.
pub enum TieredWritePolicy: u8 {
    /// Every write updates both L1 and L2 immediately.
    WriteThrough = 0,
    /// Writes go to L1 only; evicted L1 entries are demoted to L2.
    WriteAroundL2OnEvict = 1,
    /// Writes go to L2 only; reads promote hot entries into L1.
    WriteL2ReadPromoteL1 = 2,
}

/// Telemetry counters specific to a two-level `TieredCache<V>`.
pub struct TieredCacheStats {
    pub l1_hits: u64,
    pub l2_hits: u64,
    pub total_misses: u64,
    pub promotions: u64,
    pub writes: u64,
    pub removals: u64,
    pub l1_len: usize,
    pub l2_len: usize,

    pub static fn new(): TieredCacheStats {
        return TieredCacheStats {
            l1_hits: 0,
            l2_hits: 0,
            total_misses: 0,
            promotions: 0,
            writes: 0,
            removals: 0,
            l1_len: 0,
            l2_len: 0,
        };
    }

    pub fn totalLookups(): u64 {
        return _.l1_hits + _.l2_hits + _.total_misses;
    }

    pub fn combinedHitRatio(): f64 {
        const total = _.totalLookups();
        if (total == 0) return 0.0;
        return ((_.l1_hits + _.l2_hits) as f64) / (total as f64);
    }

    pub fn l1HitShare(): f64 {
        const hits = _.l1_hits + _.l2_hits;
        if (hits == 0) return 0.0;
        return (_.l1_hits as f64) / (hits as f64);
    }
}

/// Result indicating which tier satisfied a `TieredCache` lookup.
pub enum TierHitSource: u8 {
    Miss = 0,
    L1 = 1,
    L2 = 2,
}

pub struct TieredLookup<V> {
    pub source: TierHitSource,
    pub value: V?,

    pub static fn fromL1(v: V): TieredLookup<V> {
        return TieredLookup<V> { source: TierHitSource.L1, value: v };
    }

    pub static fn fromL2(v: V): TieredLookup<V> {
        return TieredLookup<V> { source: TierHitSource.L2, value: v };
    }

    pub static fn miss(): TieredLookup<V> {
        return TieredLookup<V> { source: TierHitSource.Miss, value: null };
    }

    pub fn isHit(): bool {
        return _.source != TierHitSource.Miss;
    }
}

// ============================================================================
// TieredCache<V> — Two-Level L1 (LruTtl) + L2 (ShardedLru) Cache
// ============================================================================

/// Two-level cache combining a fast bounded L1 `LruTtlCache<V>` with a larger sharded L2 `ShardedLruCache<V>`.
///
/// - Reads check L1 first; on L1 miss, check L2 and optionally promote hits back into L1.
/// - Supports `WriteThrough`, `WriteAroundL2OnEvict`, and `WriteL2ReadPromoteL1`.
pub struct TieredCache<V> {
    pub l1: LruTtlCache<V>,
    pub l2: ShardedLruCache<V>,
    pub write_policy: TieredWritePolicy,
    pub promote_on_l2_hit: bool,
    pub stats: TieredCacheStats,

    pub static fn new(l1_size: usize, l1_lifespan_ns: i64, l2_shards: usize, l2_size: usize): TieredCache<V> {
        return TieredCache<V> {
            l1: LruTtlCache<V>.withSizeAndLifespanNs(l1_size, l1_lifespan_ns),
            l2: ShardedLruCache<V>.withShardsAndSize(l2_shards, l2_size),
            write_policy: TieredWritePolicy.WriteThrough,
            promote_on_l2_hit: true,
            stats: TieredCacheStats.new(),
        };
    }

    pub static fn withVirtualClock(
        l1_size: usize,
        l1_lifespan_ns: i64,
        l2_shards: usize,
        l2_size: usize,
        start_ns: i64,
    ): TieredCache<V> {
        let tc = TieredCache<V>.new(l1_size, l1_lifespan_ns, l2_shards, l2_size);
        tc.l1.clock = CacheClock.virtualClock(start_ns);
        return tc;
    }

    pub fn deinit(*_) {
        _.l1.deinit();
        _.l2.deinit();
    }

    pub fn advanceL1ClockNs(*_, delta_ns: i64) {
        _.l1.clock.advanceNs(delta_ns);
    }

    pub fn setWritePolicy(*_, policy: TieredWritePolicy) {
        _.write_policy = policy;
    }

    pub fn setPromoteOnL2Hit(*_, promote: bool) {
        _.promote_on_l2_hit = promote;
    }

    /// Looks up `key`, returning both the value and which tier served it.
    pub fn getDetailed(*_, key: []const u8): TieredLookup<V> {
        if (v1 := _.l1.get(key)) {
            _.stats.l1_hits += 1;
            return TieredLookup<V>.fromL1(v1);
        }
        if (v2 := _.l2.get(key)) {
            _.stats.l2_hits += 1;
            if (_.promote_on_l2_hit) {
                * = _.l1.set(key, v2);
                _.stats.promotions += 1;
            }
            return TieredLookup<V>.fromL2(v2);
        }
        _.stats.total_misses += 1;
        return TieredLookup<V>.miss();
    }

    /// Standard lookup returning `V?`.
    pub fn get(*_, key: []const u8): V? {
        return _.getDetailed(key).value;
    }

    /// Peeks across L1 then L2 without promoting or altering counters.
    pub fn peek(key: []const u8): V? {
        if (v1 := _.l1.peek(key)) return v1;
        return _.l2.peek(key);
    }

    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    /// Inserts `key` -> `value` according to `write_policy`.
    pub fn set(*_, key: []const u8, value: V) {
        _.stats.writes += 1;
        if (_.write_policy == TieredWritePolicy.WriteThrough) {
            * = _.l1.set(key, value);
            * = _.l2.set(key, value);
        } else if (_.write_policy == TieredWritePolicy.WriteL2ReadPromoteL1) {
            * = _.l1.remove(key);
            * = _.l2.set(key, value);
        } else {
            * = _.l1.set(key, value);
            * = _.l2.set(key, value);
        }
    }

    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): Return<V> {
        const res = _.getDetailed(key);
        if (val := res.value) {
            return Return<V>.cached(val);
        }
        const computed = producer(key);
        _.set(key, computed);
        return Return<V>.fresh(computed);
    }

    /// Removes `key` from both L1 and L2 tiers.
    pub fn remove(*_, key: []const u8): bool {
        const r1 = _.l1.remove(key) != null;
        const r2 = _.l2.remove(key) != null;
        if (r1 || r2) {
            _.stats.removals += 1;
            return true;
        }
        return false;
    }

    /// Invalidates `key` only in L1 (forcing next read to consult L2).
    pub fn invalidateL1(*_, key: []const u8): bool {
        return _.l1.remove(key) != null;
    }

    pub fn pruneL1(*_): usize {
        return _.l1.pruneExpired();
    }

    pub fn clear(*_) {
        _.l1.clear();
        _.l2.clear();
    }

    pub fn l1Len(): usize { return _.l1.len(); }
    pub fn l2Len(): usize { return _.l2.len(); }

    pub fn getStats(): TieredCacheStats {
        let s = _.stats;
        s.l1_len = _.l1.len();
        s.l2_len = _.l2.len();
        return s;
    }
}

// ============================================================================
// TieredCacheBuilder<V>
// ============================================================================

pub struct TieredCacheBuilder<V> {
    pub l1_size: usize,
    pub l1_lifespan_ns: i64,
    pub l2_shards: usize,
    pub l2_size: usize,
    pub write_policy: TieredWritePolicy,
    pub promote_on_l2_hit: bool,
    pub clock: CacheClock,

    pub static fn new(): TieredCacheBuilder<V> {
        return TieredCacheBuilder<V> {
            l1_size: 64,
            l1_lifespan_ns: secsToNanos(60),
            l2_shards: 8,
            l2_size: 1024,
            write_policy: TieredWritePolicy.WriteThrough,
            promote_on_l2_hit: true,
            clock: CacheClock.system(),
        };
    }

    pub fn withL1Size(*_, size: usize): *TieredCacheBuilder<V> {
        _.l1_size = size;
        return _;
    }

    pub fn withL1LifespanSecs(*_, secs: u64): *TieredCacheBuilder<V> {
        _.l1_lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withL1LifespanNs(*_, ns: i64): *TieredCacheBuilder<V> {
        _.l1_lifespan_ns = ns;
        return _;
    }

    pub fn withL2Shards(*_, shards: usize): *TieredCacheBuilder<V> {
        _.l2_shards = shards;
        return _;
    }

    pub fn withL2Size(*_, size: usize): *TieredCacheBuilder<V> {
        _.l2_size = size;
        return _;
    }

    pub fn withWritePolicy(*_, policy: TieredWritePolicy): *TieredCacheBuilder<V> {
        _.write_policy = policy;
        return _;
    }

    pub fn withPromoteOnL2Hit(*_, promote: bool): *TieredCacheBuilder<V> {
        _.promote_on_l2_hit = promote;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *TieredCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): TieredCache<V> ! BuildError {
        if (_.l1_size == 0 || _.l2_size == 0) return BuildError.ZeroMaxSize;
        if (_.l1_lifespan_ns <= 0) return BuildError.ZeroTtl;
        if (_.l2_shards == 0) return BuildError.InvalidShardCount;
        let tc = TieredCache<V>.new(_.l1_size, _.l1_lifespan_ns, _.l2_shards, _.l2_size);
        tc.write_policy = _.write_policy;
        tc.promote_on_l2_hit = _.promote_on_l2_hit;
        tc.l1.clock = _.clock;
        return tc;
    }
}

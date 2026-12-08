// Extended memoization suite: numeric memoizers, sharded memoizer, composite key builder & Stale-While-Revalidate
// Complementing `memo.cp`

import {
    CacheClock,
    CacheMetrics,
    CacheVec,
    NO_EXPIRATION_NS,
    Return,
    secsToNanos,
} from "./traits.cp";
import { ClaimGuard, ClaimRegistry } from "./claim.cp";
import { UnboundCacheU64 } from "./stores/unbound.cp";
import { LruCacheU64 } from "./stores/lru.cp";
import { TtlCacheU64 } from "./stores/numeric_stores.cp";
import { ShardedLruCache } from "./stores/sharded_lru.cp";
import { MemoStats } from "./memo.cp";

// ============================================================================
// MemoKeyBuilder — Composite Multi-Argument Key Encoder
// ============================================================================

/// Builds deterministic, collision-free composite cache keys from multiple typed arguments
/// (equivalent to tuple keys `(arg1, arg2, ...)` in Rust `#[cached]` functions).
pub struct MemoKeyBuilder {
    pub buf: CacheVec<u8>,
    pub field_count: usize,

    pub static fn new(): MemoKeyBuilder {
        return MemoKeyBuilder {
            buf: CacheVec<u8>.withCapacity(64),
            field_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
        _.field_count = 0;
    }

    pub fn reset(*_) {
        _.buf.clear();
        _.field_count = 0;
    }

    fn appendLenPrefixed(*_, tag: u8, bytes: []const u8) {
        * = _.buf.push(tag);
        const len_u32 = bytes.len as u32;
        * = _.buf.push((len_u32 & 0xff) as u8);
        * = _.buf.push(((len_u32 >> 8) & 0xff) as u8);
        * = _.buf.push(((len_u32 >> 16) & 0xff) as u8);
        * = _.buf.push(((len_u32 >> 24) & 0xff) as u8);
        * = _.buf.pushSlice(bytes);
        _.field_count += 1;
    }

    pub fn pushStr(*_, s: []const u8) {
        _.appendLenPrefixed('S', s);
    }

    pub fn pushBytes(*_, b: []const u8) {
        _.appendLenPrefixed('B', b);
    }

    pub fn pushI64(*_, v: i64) {
        const u: u64 = @bitCast(v);
        _.pushU64(u);
    }

    pub fn pushU64(*_, v: u64) {
        let raw: [8]u8 = [0; 8];
        raw[0] = (v & 0xff) as u8;
        raw[1] = ((v >> 8) & 0xff) as u8;
        raw[2] = ((v >> 16) & 0xff) as u8;
        raw[3] = ((v >> 24) & 0xff) as u8;
        raw[4] = ((v >> 32) & 0xff) as u8;
        raw[5] = ((v >> 40) & 0xff) as u8;
        raw[6] = ((v >> 48) & 0xff) as u8;
        raw[7] = ((v >> 56) & 0xff) as u8;
        _.appendLenPrefixed('U', raw[0..8]);
    }

    pub fn pushBool(*_, b: bool) {
        let raw: [1]u8 = [if (b) 1 else 0];
        _.appendLenPrefixed('?', raw[0..1]);
    }

    pub fn asKey(): []const u8 {
        return _.buf.asSlice();
    }
}

// ============================================================================
// MemoizerU64<V>, SizedMemoizerU64<V>, TimedMemoizerU64<V>
// ============================================================================

/// Zero-key-allocation unbounded numeric memoizer (`fn(u64): V`).
pub struct MemoizerU64<V> {
    pub store: UnboundCacheU64<V>,
    pub stats: MemoStats,

    pub static fn new(): MemoizerU64<V> {
        return MemoizerU64<V> {
            store: UnboundCacheU64<V>.new(),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn call(*_, key: u64, func: fn(u64): V): Return<V> {
        _.stats.invocations += 1;
        if (cached := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return Return<V>.cached(cached);
        }
        const computed = func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    pub fn callValue(*_, key: u64, func: fn(u64): V): V {
        return _.call(key, func).value;
    }

    pub fn invalidate(*_, key: u64): bool {
        if (_.store.remove(key) != null) {
            _.stats.invalidations += 1;
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        _.store.clear();
        _.stats.invalidations += 1;
    }

    pub fn len(): usize { return _.store.len(); }
}

/// Zero-key-allocation LRU-bounded numeric memoizer (`fn(u64): V`).
pub struct SizedMemoizerU64<V> {
    pub store: LruCacheU64<V>,
    pub stats: MemoStats,

    pub static fn withSize(max_size: usize): SizedMemoizerU64<V> {
        return SizedMemoizerU64<V> {
            store: LruCacheU64<V>.withSize(max_size),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn call(*_, key: u64, func: fn(u64): V): Return<V> {
        _.stats.invocations += 1;
        if (cached := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return Return<V>.cached(cached);
        }
        const computed = func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    pub fn invalidate(*_, key: u64): bool {
        if (_.store.remove(key) != null) {
            _.stats.invalidations += 1;
            return true;
        }
        return false;
    }

    pub fn len(): usize { return _.store.len(); }
    pub fn capacity(): usize { return _.store.capacity(); }
}

/// Zero-key-allocation TTL numeric memoizer (`fn(u64): V`).
pub struct TimedMemoizerU64<V> {
    pub store: TtlCacheU64<V>,
    pub stats: MemoStats,

    pub static fn withLifespanNs(lifespan_ns: i64): TimedMemoizerU64<V> {
        return TimedMemoizerU64<V> {
            store: TtlCacheU64<V>.withLifespanNs(lifespan_ns),
            stats: MemoStats.new(),
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TimedMemoizerU64<V> {
        return TimedMemoizerU64<V> {
            store: TtlCacheU64<V>.withVirtualClock(lifespan_ns, start_ns),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn call(*_, key: u64, func: fn(u64): V): Return<V> {
        _.stats.invocations += 1;
        if (cached := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return Return<V>.cached(cached);
        }
        const computed = func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    pub fn len(): usize { return _.store.len(); }
}

// ============================================================================
// ShardedMemoizer<V> — High-Concurrency Sharded Memoizer
// ============================================================================

/// Memoizer backed by `ShardedLruCache<V>` for partitioned high-concurrency workloads.
pub struct ShardedMemoizer<V> {
    pub store: ShardedLruCache<V>,
    pub stats: MemoStats,

    pub static fn new(shard_count: usize, total_size: usize): ShardedMemoizer<V> {
        return ShardedMemoizer<V> {
            store: ShardedLruCache<V>.withShardsAndSize(shard_count, total_size),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn call(*_, key: []const u8, func: fn([]const u8): V): Return<V> {
        _.stats.invocations += 1;
        if (cached := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return Return<V>.cached(cached);
        }
        const computed = func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    pub fn invalidate(*_, key: []const u8): bool {
        if (_.store.remove(key) != null) {
            _.stats.invalidations += 1;
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        _.store.flushAll();
        _.stats.invalidations += 1;
    }

    pub fn len(): usize { return _.store.len(); }
}

// ============================================================================
// StaleWhileRevalidateCache<V> — Full SWR Engine with ClaimRegistry Coalescing
// ============================================================================

/// Outcome of a Stale-While-Revalidate cache read.
pub enum SwrDecision: u8 {
    /// Value is fresh; serve directly with no background refresh needed.
    FreshHit = 0,
    /// Value is stale (within grace window) and THIS caller won the claim to refresh it.
    StaleRefreshWinner = 1,
    /// Value is stale (within grace window) and another caller is already refreshing it.
    StaleServedCoalesced = 2,
    /// Key is absent or past its hard expiry (cold miss).
    ColdMiss = 3,
}

/// Stored SWR entry pairing value with soft (stale) and hard (expire) timestamps.
pub struct SwrEntry<V> {
    pub value: V,
    pub fresh_until_ns: i64,
    pub stale_until_ns: i64,
}

/// Result returned by `StaleWhileRevalidateCache.read()`.
pub struct SwrReadResult<V> {
    pub decision: SwrDecision,
    pub value: V?,
    pub claim: ClaimGuard?,

    pub fn isHit(): bool {
        return _.decision != SwrDecision.ColdMiss;
    }

    pub fn shouldRefresh(): bool {
        return _.decision == SwrDecision.StaleRefreshWinner;
    }
}

/// Stale-While-Revalidate cache combining a `ShardedLruCache<SwrEntry<V>>` with `ClaimRegistry`.
///
/// Mirrors the canonical `cached::claim` SWR recipe:
/// - Within `[0, fresh_ttl_ns)`: returns `FreshHit`.
/// - Within `[fresh_ttl_ns, fresh_ttl_ns + stale_grace_ns)`: atomically attempts `claims.claim(key)`:
///   - Winner receives `StaleRefreshWinner` + `ClaimGuard` + stale value.
///   - Losers receive `StaleServedCoalesced` + stale value (never blocked!).
/// - Past `stale_until_ns`: returns `ColdMiss`.
pub struct StaleWhileRevalidateCache<V> {
    pub store: ShardedLruCache<SwrEntry<V> >,
    pub claims: ClaimRegistry,
    pub fresh_ttl_ns: i64,
    pub stale_grace_ns: i64,
    pub clock: CacheClock,
    pub fresh_hits: u64,
    pub stale_hits: u64,
    pub coalesced_refreshes: u64,
    pub cold_misses: u64,

    pub static fn new(
        shard_count: usize,
        total_size: usize,
        fresh_ttl_ns: i64,
        stale_grace_ns: i64,
    ): StaleWhileRevalidateCache<V> {
        return StaleWhileRevalidateCache<V> {
            store: ShardedLruCache<SwrEntry<V> >.withShardsAndSize(shard_count, total_size),
            claims: ClaimRegistry.new(),
            fresh_ttl_ns: if (fresh_ttl_ns > 0) fresh_ttl_ns else 1,
            stale_grace_ns: if (stale_grace_ns >= 0) stale_grace_ns else 0,
            clock: CacheClock.system(),
            fresh_hits: 0,
            stale_hits: 0,
            coalesced_refreshes: 0,
            cold_misses: 0,
        };
    }

    pub static fn withVirtualClock(
        shard_count: usize,
        total_size: usize,
        fresh_ttl_ns: i64,
        stale_grace_ns: i64,
        start_ns: i64,
    ): StaleWhileRevalidateCache<V> {
        let c = StaleWhileRevalidateCache<V>.new(shard_count, total_size, fresh_ttl_ns, stale_grace_ns);
        c.clock = CacheClock.virtualClock(start_ns);
        c.claims.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.store.deinit();
        _.claims.deinit();
    }

    pub fn advanceClockNs(*_, delta_ns: i64) {
        _.clock.advanceNs(delta_ns);
        _.claims.clock.advanceNs(delta_ns);
    }

    /// Inserts or refreshes `key` with a fresh value.
    pub fn set(*_, key: []const u8, value: V) {
        const now_ns = _.clock.nowNs();
        const entry = SwrEntry<V> {
            value: value,
            fresh_until_ns: now_ns + _.fresh_ttl_ns,
            stale_until_ns: now_ns + _.fresh_ttl_ns + _.stale_grace_ns,
        };
        * = _.store.set(key, entry);
    }

    /// Reads `key` according to SWR semantics.
    pub fn read(*_, key: []const u8): SwrReadResult<V> {
        const now_ns = _.clock.nowNs();
        if (entry := _.store.get(key)) {
            if (now_ns < entry.fresh_until_ns) {
                _.fresh_hits += 1;
                return SwrReadResult<V> {
                    decision: SwrDecision.FreshHit,
                    value: entry.value,
                    claim: null,
                };
            }
            if (now_ns < entry.stale_until_ns) {
                _.stale_hits += 1;
                if (guard := _.claims.claim(key)) {
                    return SwrReadResult<V> {
                        decision: SwrDecision.StaleRefreshWinner,
                        value: entry.value,
                        claim: guard,
                    };
                }
                _.coalesced_refreshes += 1;
                return SwrReadResult<V> {
                    decision: SwrDecision.StaleServedCoalesced,
                    value: entry.value,
                    claim: null,
                };
            }
            * = _.store.remove(key);
        }
        _.cold_misses += 1;
        return SwrReadResult<V> {
            decision: SwrDecision.ColdMiss,
            value: null,
            claim: null,
        };
    }

    /// Commits a refreshed value and releases the winner's `ClaimGuard`.
    pub fn finishRefresh(*_, guard: *ClaimGuard, new_value: V): bool {
        _.set(guard.keySlice(), new_value);
        return _.claims.releaseGuard(guard);
    }

    pub fn len(): usize {
        return _.store.len();
    }
}

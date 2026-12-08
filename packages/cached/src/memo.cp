// Memoization wrappers: `OnceCache<V>`, `Memoizer<V>`, `SizedMemoizer<V>`, `TimedMemoizer<V>`,
// `CachedFn<V>`, `SingleFlightMemoizer<V>` (CP equivalents of Rust `cached!` / `#[cached]` proc_macro)
// Migrated from crates.io/cached@4.2.0 (src/macros.rs & src/lib.rs)

import { Duration } from "./traits.cp";
import {
    CacheClock,
    CacheMetrics,
    NO_EXPIRATION_NS,
    Return,
    secsToNanos,
} from "./traits.cp";
import { ClaimGuard, ClaimRegistry } from "./claim.cp";
import { UnboundCache } from "./stores/unbound.cp";
import { LruCache } from "./stores/lru.cp";
import { TtlCache } from "./stores/ttl.cp";
import { LruTtlCache } from "./stores/lru_ttl.cp";

// ============================================================================
// MemoStats
// ============================================================================

/// Telemetry counters for memoization wrappers.
pub struct MemoStats {
    pub invocations: u64,
    pub cache_hits: u64,
    pub computations: u64,
    pub invalidations: u64,

    pub static fn new(): MemoStats {
        return MemoStats {
            invocations: 0,
            cache_hits: 0,
            computations: 0,
            invalidations: 0,
        };
    }

    pub fn hitRate(): f64 {
        if (_.invocations == 0) return 0.0;
        return (_.cache_hits as f64) / (_.invocations as f64);
    }

    pub fn reset(*_) {
        _.invocations = 0;
        _.cache_hits = 0;
        _.computations = 0;
        _.invalidations = 0;
    }
}

// ============================================================================
// OnceCache<V> — Zero-Argument Lazy Singleton / TTL Once-Memoizer
// ============================================================================

/// Caches a single computed value (optionally with a TTL), mirroring `#[once]` in `cached`.
pub struct OnceCache<V> {
    pub value: V?,
    pub computed_at_ns: i64,
    pub ttl_ns: i64,
    pub clock: CacheClock,
    pub stats: MemoStats,

    pub static fn new(): OnceCache<V> {
        return OnceCache<V> {
            value: null,
            computed_at_ns: 0,
            ttl_ns: NO_EXPIRATION_NS,
            clock: CacheClock.system(),
            stats: MemoStats.new(),
        };
    }

    pub static fn withTtlSecs(ttl_secs: u64): OnceCache<V> {
        return OnceCache<V>.withTtlNs(secsToNanos(ttl_secs));
    }

    pub static fn withTtlNs(ttl_ns: i64): OnceCache<V> {
        return OnceCache<V> {
            value: null,
            computed_at_ns: 0,
            ttl_ns: ttl_ns,
            clock: CacheClock.system(),
            stats: MemoStats.new(),
        };
    }

    pub static fn withVirtualClock(ttl_ns: i64, start_ns: i64): OnceCache<V> {
        return OnceCache<V> {
            value: null,
            computed_at_ns: 0,
            ttl_ns: ttl_ns,
            clock: CacheClock.virtualClock(start_ns),
            stats: MemoStats.new(),
        };
    }

    pub fn isValid(): bool {
        if (_.value == null) return false;
        if (_.ttl_ns <= NO_EXPIRATION_NS) return true;
        const now_ns = _.clock.nowNs();
        return now_ns < (_.computed_at_ns + _.ttl_ns);
    }

    /// Returns the cached value if valid, otherwise invokes `compute()` and caches the result.
    pub fn getOrInit(*_, compute: fn(): V): Return<V> {
        _.stats.invocations += 1;
        if (_.isValid()) {
            if (v := _.value) {
                _.stats.cache_hits += 1;
                return Return<V>.cached(v);
            }
        }
        const computed = compute();
        _.value = computed;
        _.computed_at_ns = _.clock.nowNs();
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    /// Forces recomputation and updates the cached value.
    pub fn refresh(*_, compute: fn(): V): V {
        _.stats.invocations += 1;
        const computed = compute();
        _.value = computed;
        _.computed_at_ns = _.clock.nowNs();
        _.stats.computations += 1;
        return computed;
    }

    /// Peeks at the cached value without computing or updating stats.
    pub fn peek(): V? {
        if (!_.isValid()) return null;
        return _.value;
    }

    /// Clears the cached value.
    pub fn invalidate(*_) {
        _.value = null;
        _.computed_at_ns = 0;
        _.stats.invalidations += 1;
    }

    pub fn isInitialized(): bool {
        return _.value != null;
    }
}

// ============================================================================
// Memoizer<V> — Unbounded Keyed Function Memoizer
// ============================================================================

/// Memoizes a `fn([]const u8): V` computation using an `UnboundCache<V>`.
pub struct Memoizer<V> {
    pub store: UnboundCache<V>,
    pub stats: MemoStats,

    pub static fn new(): Memoizer<V> {
        return Memoizer<V> {
            store: UnboundCache<V>.new(),
            stats: MemoStats.new(),
        };
    }

    pub static fn withCapacity(capacity: usize): Memoizer<V> {
        return Memoizer<V> {
            store: UnboundCache<V>.withCapacity(capacity),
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

    pub fn callValue(*_, key: []const u8, func: fn([]const u8): V): V {
        return _.call(key, func).value;
    }

    /// Bypasses cache read, recomputes, and updates the cache entry.
    pub fn callUncached(*_, key: []const u8, func: fn([]const u8): V): V {
        _.stats.invocations += 1;
        const computed = func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return computed;
    }

    pub fn invalidate(*_, key: []const u8): bool {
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

    pub fn len(): usize {
        return _.store.len();
    }

    pub fn metrics(): CacheMetrics {
        return _.store.metrics();
    }
}

// ============================================================================
// SizedMemoizer<V> — LRU-Bounded Keyed Function Memoizer
// ============================================================================

/// Memoizes a `fn([]const u8): V` computation using a bounded `LruCache<V>`.
pub struct SizedMemoizer<V> {
    pub store: LruCache<V>,
    pub stats: MemoStats,

    pub static fn withSize(max_size: usize): SizedMemoizer<V> {
        return SizedMemoizer<V> {
            store: LruCache<V>.withSize(max_size),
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

    pub fn callValue(*_, key: []const u8, func: fn([]const u8): V): V {
        return _.call(key, func).value;
    }

    pub fn invalidate(*_, key: []const u8): bool {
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

    pub fn len(): usize {
        return _.store.len();
    }

    pub fn capacity(): usize {
        return _.store.capacity();
    }

    pub fn metrics(): CacheMetrics {
        return _.store.metrics();
    }
}

// ============================================================================
// TimedMemoizer<V> — TTL Keyed Function Memoizer
// ============================================================================

/// Memoizes a `fn([]const u8): V` computation with automatic TTL expiration.
pub struct TimedMemoizer<V> {
    pub store: TtlCache<V>,
    pub stats: MemoStats,

    pub static fn withLifespanSecs(secs: u64): TimedMemoizer<V> {
        return TimedMemoizer<V> {
            store: TtlCache<V>.withLifespan(secs),
            stats: MemoStats.new(),
        };
    }

    pub static fn withLifespanNs(ns: i64): TimedMemoizer<V> {
        return TimedMemoizer<V> {
            store: TtlCache<V>.withLifespanNs(ns),
            stats: MemoStats.new(),
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TimedMemoizer<V> {
        return TimedMemoizer<V> {
            store: TtlCache<V>.withVirtualClock(lifespan_ns, start_ns),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn setRefresh(*_, refresh: bool) {
        * = _.store.setRefresh(refresh);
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

    pub fn callValue(*_, key: []const u8, func: fn([]const u8): V): V {
        return _.call(key, func).value;
    }

    pub fn pruneExpired(*_): usize {
        return _.store.pruneExpired();
    }

    pub fn invalidate(*_, key: []const u8): bool {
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

    pub fn len(): usize {
        return _.store.len();
    }

    pub fn metrics(): CacheMetrics {
        return _.store.metrics();
    }
}

// ============================================================================
// CachedFn<V> — Bound Function + Memoizer Pair
// ============================================================================

/// Binds a computation function `fn([]const u8): V` directly to a `LruTtlCache<V>` (or LRU cache),
/// providing a clean callable object equivalent to `#[cached(size = N, time = T)]`.
pub struct CachedFn<V> {
    pub func: fn([]const u8): V,
    pub store: LruTtlCache<V>,
    pub stats: MemoStats,

    pub static fn new(func: fn([]const u8): V, max_size: usize, lifespan_ns: i64): CachedFn<V> {
        return CachedFn<V> {
            func: func,
            store: LruTtlCache<V>.withSizeAndLifespanNs(max_size, lifespan_ns),
            stats: MemoStats.new(),
        };
    }

    pub static fn withVirtualClock(
        func: fn([]const u8): V,
        max_size: usize,
        lifespan_ns: i64,
        start_ns: i64,
    ): CachedFn<V> {
        return CachedFn<V> {
            func: func,
            store: LruTtlCache<V>.withVirtualClock(max_size, lifespan_ns, start_ns),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn invoke(*_, key: []const u8): Return<V> {
        _.stats.invocations += 1;
        if (cached := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return Return<V>.cached(cached);
        }
        const computed = _.func(key);
        * = _.store.set(key, computed);
        _.stats.computations += 1;
        return Return<V>.fresh(computed);
    }

    pub fn invokeValue(*_, key: []const u8): V {
        return _.invoke(key).value;
    }

    pub fn prime(*_, key: []const u8, value: V) {
        * = _.store.set(key, value);
    }

    pub fn invalidate(*_, key: []const u8): bool {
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

    pub fn len(): usize {
        return _.store.len();
    }

    pub fn metrics(): CacheMetrics {
        return _.store.metrics();
    }
}

// ============================================================================
// SingleFlightMemoizer<V> — Stale-While-Revalidate + ClaimRegistry Coalescing
// ============================================================================

/// Combines `TtlCache<V>` with `ClaimRegistry` so only one caller refreshes a key at a time.
pub struct SingleFlightMemoizer<V> {
    pub store: TtlCache<V>,
    pub claims: ClaimRegistry,
    pub stats: MemoStats,

    pub static fn withLifespanNs(lifespan_ns: i64): SingleFlightMemoizer<V> {
        return SingleFlightMemoizer<V> {
            store: TtlCache<V>.withLifespanNs(lifespan_ns),
            claims: ClaimRegistry.new(),
            stats: MemoStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.store.deinit();
        _.claims.deinit();
    }

    /// Attempts to claim refresh ownership for `key`.
    pub fn tryClaimRefresh(*_, key: []const u8): ClaimGuard? {
        return _.claims.claim(key);
    }

    /// Completes a claimed refresh by storing `value` and releasing `guard`.
    pub fn completeRefresh(*_, guard: *ClaimGuard, value: V): bool {
        * = _.store.set(guard.keySlice(), value);
        _.stats.computations += 1;
        return _.claims.releaseGuard(guard);
    }

    pub fn get(*_, key: []const u8): V? {
        _.stats.invocations += 1;
        if (val := _.store.get(key)) {
            _.stats.cache_hits += 1;
            return val;
        }
        return null;
    }

    pub fn isRefreshInFlight(key: []const u8): bool {
        return _.claims.isClaimed(key);
    }
}

// Core cache traits, metrics, entry types, policies, clock, hashing, and error definitions
// Migrated from crates.io/cached@4.2.0 (src/traits.rs & src/stores/mod.rs)

const std = @import("std");

/// Fast 64-bit Wyhash over a byte slice.
pub fn hashWyhash(data: []const u8, seed: u64): u64 {
    return std.hash.Wyhash.hash(seed, data);
}

/// Fast 64-bit FNV-1a hash over a byte slice.
pub fn hashFnv1a(data: []const u8): u64 {
    return std.hash.Fnv1a_64.hash(data);
}

/// Fast 64-bit XxHash3 over a byte slice.
pub fn hashXxhash3(data: []const u8, seed: u64): u64 {
    return std.hash.XxHash3.hash(seed, data);
}

// ============================================================================
// Native Duration & Linux Clock Primitives (zero transitive cap:time dependency)
// ============================================================================

/// Fixed-precision nanosecond duration used across TTL, expiring, and Redis/Disk caches.
pub struct Duration {
    pub ns: i64 = 0;

    pub static fn fromNanos(ns: i64): Duration {
        return Duration { ns: ns };
    }

    pub static fn fromMicros(us: i64): Duration {
        return Duration { ns: us * 1000 };
    }

    pub static fn fromMillis(ms: i64): Duration {
        return Duration { ns: ms * 1_000_000 };
    }

    pub static fn fromSeconds(sec: i64): Duration {
        return Duration { ns: sec * 1_000_000_000 };
    }

    pub static fn fromMinutes(min: i64): Duration {
        return Duration { ns: min * 60_000_000_000 };
    }

    pub static fn fromHours(hrs: i64): Duration {
        return Duration { ns: hrs * 3_600_000_000_000 };
    }

    pub static fn fromDays(days: i64): Duration {
        return Duration { ns: days * 86_400_000_000_000 };
    }

    pub fn toNanos(): i64 {
        return _.ns;
    }

    pub fn toMicros(): i64 {
        return @divTrunc(_.ns, 1000);
    }

    pub fn toMillis(): i64 {
        return @divTrunc(_.ns, 1_000_000);
    }

    pub fn toSeconds(): i64 {
        return @divTrunc(_.ns, 1_000_000_000);
    }

    pub fn add(other: Duration): Duration {
        return Duration { ns: _.ns + other.ns };
    }

    pub fn sub(other: Duration): Duration {
        return Duration { ns: _.ns - other.ns };
    }

    pub fn isZero(): bool {
        return _.ns == 0;
    }

    pub fn isNegative(): bool {
        return _.ns < 0;
    }

    pub fn abs(): Duration {
        return Duration { ns: if (_.ns < 0) (0 - _.ns) else _.ns };
    }
}

/// Returns current Linux REALTIME wall-clock timestamp in nanoseconds.
pub fn nowRealtimeNs(): i64 {
    let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
    * = std.os.linux.clock_gettime(.REALTIME, &ts);
    return (ts.sec as i64) * 1_000_000_000 + (ts.nsec as i64);
}

/// Returns current Linux MONOTONIC clock timestamp in nanoseconds.
pub fn nowMonotonicNs(): i64 {
    let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
    * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    return (ts.sec as i64) * 1_000_000_000 + (ts.nsec as i64);
}

// ============================================================================
// Constants & Default Thresholds
// ============================================================================

pub const DEFAULT_INITIAL_CAPACITY: usize = 16;
pub const DEFAULT_LOAD_FACTOR_NUM: usize = 3;
pub const DEFAULT_LOAD_FACTOR_DEN: usize = 4;
pub const DEFAULT_TTL_SECONDS: u64 = 60;
pub const DEFAULT_TTL_NANOS: i64 = 60_000_000_000;
pub const DEFAULT_SHARD_COUNT: usize = 16;
pub const MAX_SHARD_COUNT: usize = 4096;
pub const NO_EXPIRATION_NS: i64 = 0;
pub const INVALID_SLOT_INDEX: usize = 0xffffffff_ffffffff;

// ============================================================================
// Error Types
// ============================================================================

/// Error returned when a cache builder fails validation or allocation.
pub err BuildError {
    MissingRequired,
    InvalidValue,
    CapacityOverflow,
    AllocationFailed,
    ZeroMaxSize,
    ZeroTtl,
    InvalidShardCount,
    InvalidConfig,
}

/// Detailed diagnostic descriptor accompanying a `BuildError`.
pub struct BuildErrorDetail {
    pub kind: BuildErrorKind,
    pub field: string,
    pub reason: string,

    pub static fn missingRequired(field: string): BuildErrorDetail {
        return BuildErrorDetail {
            kind: BuildErrorKind.MissingRequired,
            field: field,
            reason: "required field was not set",
        };
    }

    pub static fn invalidValue(field: string, reason: string): BuildErrorDetail {
        return BuildErrorDetail {
            kind: BuildErrorKind.InvalidValue,
            field: field,
            reason: reason,
        };
    }

    pub static fn capacityOverflow(field: string): BuildErrorDetail {
        return BuildErrorDetail {
            kind: BuildErrorKind.CapacityOverflow,
            field: field,
            reason: "capacity overflow",
        };
    }

    pub static fn allocationFailed(field: string): BuildErrorDetail {
        return BuildErrorDetail {
            kind: BuildErrorKind.AllocationFailed,
            field: field,
            reason: "allocation failed",
        };
    }

    pub fn isMissingRequired(): bool {
        return _.kind == BuildErrorKind.MissingRequired;
    }

    pub fn isInvalidValue(): bool {
        return _.kind == BuildErrorKind.InvalidValue;
    }
}

/// Tag enum for `BuildErrorDetail`.
pub enum BuildErrorKind: u8 {
    MissingRequired = 0,
    InvalidValue = 1,
    CapacityOverflow = 2,
    AllocationFailed = 3,
}

/// Error returned when dynamically resizing a bounded cache fails.
pub err SetMaxSizeError {
    ZeroSize,
    CapacityOverflow,
    AllocationFailed,
    Unsupported,
}

/// Error returned when dynamically updating a cache's TTL fails.
pub err SetTtlError {
    ZeroTtl,
    NegativeTtl,
    Overflow,
    Unsupported,
}

/// General cache operation error.
pub err CacheError {
    OutOfMemory,
    NotFound,
    Expired,
    InvalidKey,
    InvalidValue,
    InvalidCapacity,
    InvalidTtl,
    LockContended,
    CodecError,
    IoError,
    Unsupported,
}

// ============================================================================
// Policies & Enums
// ============================================================================

/// Expiration strategy for TTL and expiring caches.
pub enum ExpirationPolicy: u8 {
    /// No automatic expiration.
    None = 0,
    /// Fixed time-to-live measured from insertion time (write-based).
    TimeToLive = 1,
    /// Sliding time-to-idle reset on every cache hit.
    TimeToIdle = 2,
    /// Explicit per-entry expiration timestamp or `CanExpire` predicate.
    PerEntry = 3,
    /// Combined write-based TTL with optional hit-based refresh.
    SlidingTtl = 4,
}

/// Policy controlling whether reads refresh an entry's expiration timestamp.
pub enum RefreshPolicy: u8 {
    /// Reads never extend the entry's lifetime.
    Never = 0,
    /// Every successful hit resets the entry's TTL from now.
    OnHit = 1,
    /// Hits reset TTL only when remaining TTL falls below a threshold.
    OnNearExpiry = 2,
    /// Refresh asynchronously / via single-flight claim while serving stale value.
    StaleWhileRevalidate = 3,
}

/// Eviction strategy when a bounded cache reaches capacity.
pub enum EvictionPolicy: u8 {
    /// Unbounded store; never evicts due to size.
    Unbounded = 0,
    /// Least-Recently-Used eviction.
    Lru = 1,
    /// First-In-First-Out eviction.
    Fifo = 2,
    /// Earliest-Expiration-First eviction.
    EarliestExpiry = 3,
    /// Combined Expired-First then LRU eviction.
    ExpiredThenLru = 4,
}

/// Reason why a cache entry was evicted or removed.
pub enum EvictionReason: u8 {
    /// Removed due to capacity bound.
    Capacity = 0,
    /// Removed because TTL or explicit expiry elapsed.
    Expired = 1,
    /// Replaced by a newer value for the same key.
    Replaced = 2,
    /// Explicitly removed by caller (`remove` / `take`).
    ExplicitRemove = 3,
    /// Cleared via `clear` or `flush`.
    Cleared = 4,
    /// Dropped during `retain` predicate filter.
    RetainedOut = 5,
    /// Evicted when `setMaxSize` / `resize` shrank capacity.
    Resized = 6,
}

/// Write synchronization mode for concurrent memoization / cold misses.
pub enum SyncWriteMode: u8 {
    /// No write deduplication.
    None = 0,
    /// Deduplicate writes per key (single-flight).
    ByKey = 1,
    /// Global write serialization.
    Global = 2,
}

/// Status returned by detailed lookup helpers.
pub enum LookupStatus: u8 {
    /// Key was present and live.
    Hit = 0,
    /// Key was not present.
    Miss = 1,
    /// Key was present in storage but had expired.
    Expired = 2,
}

/// Capabilities descriptor advertised by a cache implementation.
pub struct CacheCapabilities {
    pub has_capacity_bound: bool,
    pub has_ttl: bool,
    pub has_per_entry_expiry: bool,
    pub supports_refresh_on_hit: bool,
    pub is_sharded: bool,
    pub is_persistent: bool,
    pub is_distributed: bool,
    pub expiration_policy: ExpirationPolicy,
    pub eviction_policy: EvictionPolicy,

    pub static fn unbounded(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: false,
            has_ttl: false,
            has_per_entry_expiry: false,
            supports_refresh_on_hit: false,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.None,
            eviction_policy: EvictionPolicy.Unbounded,
        };
    }

    pub static fn lru(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: true,
            has_ttl: false,
            has_per_entry_expiry: false,
            supports_refresh_on_hit: false,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.None,
            eviction_policy: EvictionPolicy.Lru,
        };
    }

    pub static fn ttl(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: false,
            has_ttl: true,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: true,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.TimeToLive,
            eviction_policy: EvictionPolicy.EarliestExpiry,
        };
    }

    pub static fn lruTtl(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: true,
            has_ttl: true,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: true,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.SlidingTtl,
            eviction_policy: EvictionPolicy.ExpiredThenLru,
        };
    }

    pub static fn expiring(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: false,
            has_ttl: false,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: false,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.PerEntry,
            eviction_policy: EvictionPolicy.EarliestExpiry,
        };
    }

    pub static fn expiringLru(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: true,
            has_ttl: false,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: false,
            is_sharded: false,
            is_persistent: false,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.PerEntry,
            eviction_policy: EvictionPolicy.ExpiredThenLru,
        };
    }

    pub static fn disk(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: false,
            has_ttl: true,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: true,
            is_sharded: false,
            is_persistent: true,
            is_distributed: false,
            expiration_policy: ExpirationPolicy.TimeToLive,
            eviction_policy: EvictionPolicy.EarliestExpiry,
        };
    }

    pub static fn redis(): CacheCapabilities {
        return CacheCapabilities {
            has_capacity_bound: false,
            has_ttl: true,
            has_per_entry_expiry: true,
            supports_refresh_on_hit: true,
            is_sharded: false,
            is_persistent: true,
            is_distributed: true,
            expiration_policy: ExpirationPolicy.TimeToLive,
            eviction_policy: EvictionPolicy.EarliestExpiry,
        };
    }

    pub fn withSharded(): CacheCapabilities {
        let copy = CacheCapabilities {
            has_capacity_bound: _.has_capacity_bound,
            has_ttl: _.has_ttl,
            has_per_entry_expiry: _.has_per_entry_expiry,
            supports_refresh_on_hit: _.supports_refresh_on_hit,
            is_sharded: true,
            is_persistent: _.is_persistent,
            is_distributed: _.is_distributed,
            expiration_policy: _.expiration_policy,
            eviction_policy: _.eviction_policy,
        };
        return copy;
    }
}

// ============================================================================
// Cache Metrics & Stats
// ============================================================================

/// Point-in-time snapshot of cache performance counters (matches `cached::CacheMetrics`).
pub struct CacheMetrics {
    pub hits: u64,
    pub misses: u64,
    pub evictions: u64,
    pub expirations: u64,
    pub inserts: u64,
    pub removals: u64,
    pub updates: u64,
    pub clears: u64,
    pub current_len: usize,
    pub capacity: usize,

    pub static fn new(): CacheMetrics {
        return CacheMetrics {
            hits: 0,
            misses: 0,
            evictions: 0,
            expirations: 0,
            inserts: 0,
            removals: 0,
            updates: 0,
            clears: 0,
            current_len: 0,
            capacity: 0,
        };
    }

    pub static fn withCounts(hits: u64, misses: u64): CacheMetrics {
        return CacheMetrics {
            hits: hits,
            misses: misses,
            evictions: 0,
            expirations: 0,
            inserts: 0,
            removals: 0,
            updates: 0,
            clears: 0,
            current_len: 0,
            capacity: 0,
        };
    }

    pub fn totalLookups(): u64 {
        return _.hits + _.misses;
    }

    /// Hit ratio in `[0.0, 1.0]`; returns `0.0` if no lookups have occurred.
    pub fn hitRatio(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) {
            return 0.0;
        }
        return (_.hits as f64) / (total as f64);
    }

    /// Miss ratio in `[0.0, 1.0]`; returns `0.0` if no lookups have occurred.
    pub fn missRatio(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) {
            return 0.0;
        }
        return (_.misses as f64) / (total as f64);
    }

    /// Hit percentage in `[0.0, 100.0]`.
    pub fn hitPercent(): f64 {
        return _.hitRatio() * 100.0;
    }

    /// Utilization ratio `current_len / capacity` in `[0.0, 1.0]`, or `0.0` if unbounded.
    pub fn fillRatio(): f64 {
        if (_.capacity == 0) {
            return 0.0;
        }
        return (_.current_len as f64) / (_.capacity as f64);
    }

    pub fn recordHit(*_) {
        _.hits += 1;
    }

    pub fn recordMiss(*_) {
        _.misses += 1;
    }

    pub fn recordEviction(*_) {
        _.evictions += 1;
    }

    pub fn recordEvictions(*_, count: u64) {
        _.evictions += count;
    }

    pub fn recordExpiration(*_) {
        _.expirations += 1;
    }

    pub fn recordExpirations(*_, count: u64) {
        _.expirations += count;
    }

    pub fn recordInsert(*_) {
        _.inserts += 1;
    }

    pub fn recordUpdate(*_) {
        _.updates += 1;
    }

    pub fn recordRemoval(*_) {
        _.removals += 1;
    }

    pub fn recordClear(*_) {
        _.clears += 1;
    }

    pub fn resetCounters(*_) {
        _.hits = 0;
        _.misses = 0;
        _.evictions = 0;
        _.expirations = 0;
        _.inserts = 0;
        _.removals = 0;
        _.updates = 0;
        _.clears = 0;
    }

    pub fn merge(*_, other: CacheMetrics) {
        _.hits += other.hits;
        _.misses += other.misses;
        _.evictions += other.evictions;
        _.expirations += other.expirations;
        _.inserts += other.inserts;
        _.removals += other.removals;
        _.updates += other.updates;
        _.clears += other.clears;
        _.current_len += other.current_len;
        _.capacity += other.capacity;
    }

    pub fn deltaSince(earlier: CacheMetrics): CacheMetrics {
        return CacheMetrics {
            hits: if (_.hits >= earlier.hits) (_.hits - earlier.hits) else 0,
            misses: if (_.misses >= earlier.misses) (_.misses - earlier.misses) else 0,
            evictions: if (_.evictions >= earlier.evictions) (_.evictions - earlier.evictions) else 0,
            expirations: if (_.expirations >= earlier.expirations) (_.expirations - earlier.expirations) else 0,
            inserts: if (_.inserts >= earlier.inserts) (_.inserts - earlier.inserts) else 0,
            removals: if (_.removals >= earlier.removals) (_.removals - earlier.removals) else 0,
            updates: if (_.updates >= earlier.updates) (_.updates - earlier.updates) else 0,
            clears: if (_.clears >= earlier.clears) (_.clears - earlier.clears) else 0,
            current_len: _.current_len,
            capacity: _.capacity,
        };
    }

    pub fn equals(other: CacheMetrics): bool {
        return _.hits == other.hits &&
            _.misses == other.misses &&
            _.evictions == other.evictions &&
            _.expirations == other.expirations &&
            _.inserts == other.inserts &&
            _.removals == other.removals &&
            _.updates == other.updates &&
            _.clears == other.clears;
    }
}

/// Classic alias for `CacheMetrics`.
pub type CacheStats = CacheMetrics;

// ============================================================================
// Return<T> — Memoization Result Wrapper
// ============================================================================

/// Wrapper returned by memoized functions indicating whether the value came from cache.
pub struct Return<T> {
    pub value: T,
    pub was_cached: bool,

    pub static fn new(value: T): Return<T> {
        return Return<T> {
            value: value,
            was_cached: false,
        };
    }

    pub static fn cached(value: T): Return<T> {
        return Return<T> {
            value: value,
            was_cached: true,
        };
    }

    pub static fn fresh(value: T): Return<T> {
        return Return<T> {
            value: value,
            was_cached: false,
        };
    }

    pub static fn withFlag(value: T, was_cached: bool): Return<T> {
        return Return<T> {
            value: value,
            was_cached: was_cached,
        };
    }

    pub fn isHit(): bool {
        return _.was_cached;
    }

    pub fn isMiss(): bool {
        return !_.was_cached;
    }

    pub fn unwrap(): T {
        return _.value;
    }

    pub fn intoInner(): T {
        return _.value;
    }
}

// ============================================================================
// CacheClock — Real & Deterministic Virtual Clock
// ============================================================================

/// Clock source used by TTL and expiring caches.
/// Supports both real system wall-clock nanoseconds (`cap:time` `WallClock`) and
/// deterministic manual/virtual time for zero-flake testing and simulation.
pub struct CacheClock {
    pub is_virtual: bool,
    pub virtual_now_ns: i64,

    pub static fn system(): CacheClock {
        return CacheClock {
            is_virtual: false,
            virtual_now_ns: 0,
        };
    }

    pub static fn virtualClock(start_ns: i64): CacheClock {
        return CacheClock {
            is_virtual: true,
            virtual_now_ns: start_ns,
        };
    }

    pub fn nowNs(): i64 {
        if (_.is_virtual) {
            return _.virtual_now_ns;
        }
        return nowRealtimeNs();
    }

    pub fn nowMs(): i64 {
        return @divTrunc(_.nowNs(), 1_000_000);
    }

    pub fn nowSecs(): i64 {
        return @divTrunc(_.nowNs(), 1_000_000_000);
    }

    pub fn advanceNs(*_, delta_ns: i64) {
        if (_.is_virtual && delta_ns > 0) {
            _.virtual_now_ns += delta_ns;
        }
    }

    pub fn advanceMs(*_, delta_ms: i64) {
        _.advanceNs(delta_ms * 1_000_000);
    }

    pub fn advanceSecs(*_, delta_secs: i64) {
        _.advanceNs(delta_secs * 1_000_000_000);
    }

    pub fn advanceDuration(*_, dur: Duration) {
        _.advanceNs(dur.toNanos());
    }

    pub fn setVirtualNs(*_, ns: i64) {
        _.is_virtual = true;
        _.virtual_now_ns = ns;
    }
}

// ============================================================================
// CacheEntry<V> & CacheValue<V> & ExpiringItem<V>
// ============================================================================

/// Metadata-rich cache entry storing creation, access, and expiration timestamps.
pub struct CacheEntry<V> {
    pub value: V,
    pub created_at_ns: i64,
    pub last_accessed_ns: i64,
    pub expires_at_ns: i64,
    pub ttl_ns: i64,
    pub access_count: u64,
    pub version: u64,
    pub weight: u32,

    pub static fn new(value: V, now_ns: i64): CacheEntry<V> {
        return CacheEntry<V> {
            value: value,
            created_at_ns: now_ns,
            last_accessed_ns: now_ns,
            expires_at_ns: NO_EXPIRATION_NS,
            ttl_ns: 0,
            access_count: 0,
            version: 1,
            weight: 1,
        };
    }

    pub static fn withTtlNs(value: V, now_ns: i64, ttl_ns: i64): CacheEntry<V> {
        const exp = if (ttl_ns > 0) (now_ns + ttl_ns) else NO_EXPIRATION_NS;
        return CacheEntry<V> {
            value: value,
            created_at_ns: now_ns,
            last_accessed_ns: now_ns,
            expires_at_ns: exp,
            ttl_ns: ttl_ns,
            access_count: 0,
            version: 1,
            weight: 1,
        };
    }

    pub static fn withExpiryNs(value: V, now_ns: i64, expires_at_ns: i64): CacheEntry<V> {
        const ttl = if (expires_at_ns > now_ns) (expires_at_ns - now_ns) else 0;
        return CacheEntry<V> {
            value: value,
            created_at_ns: now_ns,
            last_accessed_ns: now_ns,
            expires_at_ns: expires_at_ns,
            ttl_ns: ttl,
            access_count: 0,
            version: 1,
            weight: 1,
        };
    }

    pub fn hasExpiration(): bool {
        return _.expires_at_ns > NO_EXPIRATION_NS;
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) {
            return false;
        }
        return now_ns >= _.expires_at_ns;
    }

    pub fn remainingTtlNsAt(now_ns: i64): i64? {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) {
            return null;
        }
        if (now_ns >= _.expires_at_ns) {
            return 0;
        }
        return _.expires_at_ns - now_ns;
    }

    pub fn ageNsAt(now_ns: i64): i64 {
        if (now_ns <= _.created_at_ns) {
            return 0;
        }
        return now_ns - _.created_at_ns;
    }

    pub fn idleNsAt(now_ns: i64): i64 {
        if (now_ns <= _.last_accessed_ns) {
            return 0;
        }
        return now_ns - _.last_accessed_ns;
    }

    pub fn touch(*_, now_ns: i64, refresh_ttl: bool) {
        _.last_accessed_ns = now_ns;
        _.access_count += 1;
        if (refresh_ttl && _.ttl_ns > 0) {
            _.expires_at_ns = now_ns + _.ttl_ns;
        }
    }

    pub fn setExpiryNs(*_, expires_at_ns: i64) {
        _.expires_at_ns = expires_at_ns;
    }

    pub fn extendTtlNs(*_, extra_ns: i64, now_ns: i64) {
        if (extra_ns <= 0) {
            return;
        }
        if (_.expires_at_ns <= NO_EXPIRATION_NS) {
            _.expires_at_ns = now_ns + extra_ns;
        } else {
            const base = if (_.expires_at_ns > now_ns) _.expires_at_ns else now_ns;
            _.expires_at_ns = base + extra_ns;
        }
        _.ttl_ns += extra_ns;
    }

    pub fn replaceValue(*_, new_val: V, now_ns: i64): V {
        const old = _.value;
        _.value = new_val;
        _.created_at_ns = now_ns;
        _.last_accessed_ns = now_ns;
        _.version += 1;
        return old;
    }
}

/// Wrapper pairing a cached value with arbitrary metadata (mirrors `cached::stores::CacheValue`).
pub struct CacheValue<V, M> {
    pub value: V,
    pub meta: M,

    pub static fn new(value: V, meta: M): CacheValue<V, M> {
        return CacheValue<V, M> {
            value: value,
            meta: meta,
        };
    }

    pub fn intoValue(): V {
        return _.value;
    }

    pub fn intoMeta(): M {
        return _.meta;
    }
}

/// Value wrapper carrying an explicit expiration timestamp for `ExpiringCache` / `CanExpire`.
pub struct ExpiringItem<V> {
    pub value: V,
    pub expires_at_ns: i64,

    pub static fn new(value: V, expires_at_ns: i64): ExpiringItem<V> {
        return ExpiringItem<V> {
            value: value,
            expires_at_ns: expires_at_ns,
        };
    }

    pub static fn neverExpires(value: V): ExpiringItem<V> {
        return ExpiringItem<V> {
            value: value,
            expires_at_ns: NO_EXPIRATION_NS,
        };
    }

    pub static fn fromTtlNs(value: V, now_ns: i64, ttl_ns: i64): ExpiringItem<V> {
        const exp = if (ttl_ns > 0) (now_ns + ttl_ns) else now_ns;
        return ExpiringItem<V> {
            value: value,
            expires_at_ns: exp,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) {
            return false;
        }
        return now_ns >= _.expires_at_ns;
    }

    pub fn remainingTtlNsAt(now_ns: i64): i64? {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) {
            return null;
        }
        if (now_ns >= _.expires_at_ns) {
            return 0;
        }
        return _.expires_at_ns - now_ns;
    }
}

// ============================================================================
// Eviction Record & Callbacks
// ============================================================================

/// Lightweight record capturing an evicted string key and the eviction reason.
pub struct EvictionRecord {
    pub key_hash: u64,
    pub reason: EvictionReason,
    pub evicted_at_ns: i64,

    pub static fn new(key_hash: u64, reason: EvictionReason, now_ns: i64): EvictionRecord {
        return EvictionRecord {
            key_hash: key_hash,
            reason: reason,
            evicted_at_ns: now_ns,
        };
    }
}

// ============================================================================
// Key Hashing, Equality & Owned Key Buffer Helpers
// ============================================================================

/// Algorithm selector for cache key hashing.
pub enum KeyHashAlgorithm: u8 {
    Wyhash = 0,
    Fnv1a = 1,
    Xxhash3 = 2,
}

/// Configurable key hasher backed by `cap:hash`.
pub struct KeyHasher {
    pub algorithm: KeyHashAlgorithm,
    pub seed: u64,

    pub static fn defaultHasher(): KeyHasher {
        return KeyHasher {
            algorithm: KeyHashAlgorithm.Wyhash,
            seed: 0x9e37_79b9_7f4a_7c15,
        };
    }

    pub static fn withSeed(seed: u64): KeyHasher {
        return KeyHasher {
            algorithm: KeyHashAlgorithm.Wyhash,
            seed: seed,
        };
    }

    pub static fn fnv1a(): KeyHasher {
        return KeyHasher {
            algorithm: KeyHashAlgorithm.Fnv1a,
            seed: 0,
        };
    }

    pub static fn xxhash3(seed: u64): KeyHasher {
        return KeyHasher {
            algorithm: KeyHashAlgorithm.Xxhash3,
            seed: seed,
        };
    }

    pub fn hashBytes(data: []const u8): u64 {
        if (_.algorithm == KeyHashAlgorithm.Fnv1a) {
            return hashFnv1a(data);
        }
        if (_.algorithm == KeyHashAlgorithm.Xxhash3) {
            return hashXxhash3(data, _.seed);
        }
        return hashWyhash(data, _.seed);
    }

    pub fn hashU64(k: u64): u64 {
        let x: u64 = k ^ _.seed;
        x = (x ^ (x >> 30)) *% 0xbf58_476d_1ce4_e5b9;
        x = (x ^ (x >> 27)) *% 0x94d0_49bb_1331_11eb;
        x = x ^ (x >> 31);
        return x;
    }

    pub fn hashI64(k: i64): u64 {
        return _.hashU64(@bitCast(k));
    }
}

/// Byte slice equality helper (avoids cap:bin / cap:deflate flat-bundle symbol collisions).
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// Checks whether `haystack` starts with `prefix`.
pub fn startsWithBytes(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

/// Finds the first occurrence of `needle` in `haystack` starting at `start_pos`.
pub fn findByteInBytes(haystack: []const u8, needle: u8, start_pos: usize): usize? {
    let i = start_pos;
    while (i < haystack.len) {
        if (haystack[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Fast byte slice equality helper.
pub fn keysEqual(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// Duplicates a key byte slice onto the page allocator.
pub fn cloneKeyBytes(key: []const u8): []u8 ! CacheError {
    if (key.len == 0) {
        let empty: [0]u8 = [];
        return empty[0..0];
    }
    let buf = unsafe { std.heap.page_allocator.alloc(u8, key.len) } catch return CacheError.OutOfMemory;
    let i: usize = 0;
    while (i < key.len) {
        buf[i] = key[i];
        i += 1;
    }
    return buf;
}

/// Frees a previously cloned key byte slice.
pub fn freeKeyBytes(key: []u8) {
    if (key.len > 0) {
        unsafe { std.heap.page_allocator.free(key); }
    }
}

/// Computes the next power of two >= `n`, with a minimum of `min_pow2`.
pub fn nextPowerOfTwo(n: usize, min_pow2: usize): usize {
    let p: usize = if (min_pow2 > 0) min_pow2 else 1;
    while (p < n) {
        if (p > (1 << 62)) {
            return p;
        }
        p = p << 1;
    }
    return p;
}

/// Computes the table bucket capacity required for `expected_entries` at 75% load factor.
pub fn tableCapacityFor(expected_entries: usize): usize {
    if (expected_entries <= 8) {
        return 16;
    }
    const needed = (expected_entries * DEFAULT_LOAD_FACTOR_DEN) / DEFAULT_LOAD_FACTOR_NUM + 2;
    return nextPowerOfTwo(needed, 16);
}

// ============================================================================
// Behavioral Traits (CP trait contracts matching cached::traits)
// ============================================================================

/// Trait for values that know whether they have expired at a given timestamp.
pub trait CanExpire {
    fn isExpiredAt(now_ns: i64): bool;
    fn expiresAtNs(): i64;
}

/// Alias matching `cached::stores::Expires`.
pub trait Expires {
    fn isExpiredAt(now_ns: i64): bool;
}

/// Trait for basic cache telemetry & lifecycle inspection.
pub trait CacheInspect {
    fn len(): usize;
    fn isEmpty(): bool;
    fn hits(): u64;
    fn misses(): u64;
    fn metrics(): CacheMetrics;
}

/// Trait for caches supporting TTL configuration.
pub trait CacheTtlControl {
    fn getLifespanNs(): i64;
    fn setLifespanNs(*_, lifespan_ns: i64): void ! SetTtlError;
    fn getRefresh(): bool;
    fn setRefresh(*_, refresh: bool): bool;
}

/// Trait for caches supporting dynamic maximum size updates.
pub trait CacheSizeControl {
    fn capacity(): usize;
    fn setMaxSize(*_, new_size: usize): usize ! SetMaxSizeError;
}

/// Growable generic list helper used across cache stores for snapshots, keys, and draining.
pub struct CacheVec<T> {
    pub ptr: []T,
    pub len: usize,
    pub cap: usize,

    pub static fn new(): CacheVec<T> {
        let empty: [0]T = [];
        return CacheVec<T> {
            ptr: empty[0..0],
            len: 0,
            cap: 0,
        };
    }

    pub static fn withCapacity(capacity: usize): CacheVec<T> {
        if (capacity == 0) {
            return CacheVec<T>.new();
        }
        const buf = unsafe { std.heap.page_allocator.alloc(T, capacity) } catch {
            return CacheVec<T>.new();
        };
        return CacheVec<T> {
            ptr: buf,
            len: 0,
            cap: capacity,
        };
    }

    pub fn deinit(*_) {
        if (_.cap > 0) {
            unsafe { std.heap.page_allocator.free(_.ptr); }
        }
        let empty: [0]T = [];
        _.ptr = empty[0..0];
        _.len = 0;
        _.cap = 0;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const T {
        return _.ptr[0.._.len];
    }

    pub fn asMutSlice(*_): []T {
        return _.ptr[0.._.len];
    }

    pub fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) {
            return true;
        }
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        let new_buf = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return false;
        let i: usize = 0;
        while (i < _.len) {
            new_buf[i] = _.ptr[i];
            i += 1;
        }
        if (_.cap > 0) {
            unsafe { std.heap.page_allocator.free(_.ptr); }
        }
        _.ptr = new_buf;
        _.cap = new_cap;
        return true;
    }

    pub fn push(*_, item: T): bool {
        if (_.len >= _.cap) {
            if (!_.reserve(1)) {
                return false;
            }
        }
        _.ptr[_.len] = item;
        _.len += 1;
        return true;
    }

    pub fn pop(*_): T? {
        if (_.len == 0) {
            return null;
        }
        _.len -= 1;
        return _.ptr[_.len];
    }

    pub fn get(index: usize): T? {
        if (index >= _.len) {
            return null;
        }
        return _.ptr[index];
    }

    pub fn set(*_, index: usize, value: T): bool {
        if (index >= _.len) {
            return false;
        }
        _.ptr[index] = value;
        return true;
    }

    pub fn swapRemove(*_, index: usize): T? {
        if (index >= _.len) {
            return null;
        }
        const removed = _.ptr[index];
        _.len -= 1;
        if (index < _.len) {
            _.ptr[index] = _.ptr[_.len];
        }
        return removed;
    }

    pub fn pushSlice(*_, items: []const T): bool {
        if (items.len == 0) {
            return true;
        }
        if (!_.reserve(items.len)) {
            return false;
        }
        let i: usize = 0;
        while (i < items.len) {
            _.ptr[_.len + i] = items[i];
            i += 1;
        }
        _.len += items.len;
        return true;
    }
}

/// String key-value pair snapshot returned by `entries()` helpers.
pub struct KeyValuePair<V> {
    pub key: []const u8,
    pub value: V,

    pub static fn new(key: []const u8, value: V): KeyValuePair<V> {
        return KeyValuePair<V> {
            key: key,
            value: value,
        };
    }
}

/// Result of a `getWithStatus` lookup.
pub struct LookupResult<V> {
    pub status: LookupStatus,
    pub value: V?,
    pub remaining_ttl_ns: i64?,

    pub static fn hit(value: V, remaining_ttl_ns: i64?): LookupResult<V> {
        return LookupResult<V> {
            status: LookupStatus.Hit,
            value: value,
            remaining_ttl_ns: remaining_ttl_ns,
        };
    }

    pub static fn miss(): LookupResult<V> {
        return LookupResult<V> {
            status: LookupStatus.Miss,
            value: null,
            remaining_ttl_ns: null,
        };
    }

    pub static fn expired(): LookupResult<V> {
        return LookupResult<V> {
            status: LookupStatus.Expired,
            value: null,
            remaining_ttl_ns: 0,
        };
    }

    pub fn isHit(): bool {
        return _.status == LookupStatus.Hit;
    }

    pub fn isMiss(): bool {
        return _.status == LookupStatus.Miss;
    }

    pub fn isExpired(): bool {
        return _.status == LookupStatus.Expired;
    }
}

/// Duration conversion helpers avoiding overflow on large TTLs.
pub fn durationToNanos(dur: Duration): i64 {
    return dur.toNanos();
}

pub fn secsToNanos(secs: u64): i64 {
    if (secs > 9_000_000_000) {
        return 9_000_000_000_000_000_000;
    }
    return (secs as i64) * 1_000_000_000;
}

pub fn millisToNanos(ms: u64): i64 {
    if (ms > 9_000_000_000_000) {
        return 9_000_000_000_000_000_000;
    }
    return (ms as i64) * 1_000_000;
}

pub fn nanosToMillis(ns: i64): i64 {
    if (ns <= 0) {
        return 0;
    }
    return @divTrunc(ns, 1_000_000);
}

pub fn nanosToSecs(ns: i64): i64 {
    if (ns <= 0) {
        return 0;
    }
    return @divTrunc(ns, 1_000_000_000);
}

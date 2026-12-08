// TTL-based cache stores (`TtlCache<V>` / `TimedCache<V>`, `TtlCacheBuilder<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/ttl.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_INITIAL_CAPACITY,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    NO_EXPIRATION_NS,
    Return,
    SetTtlError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    secsToNanos,
    tableCapacityFor,
} from "../traits.cp";

const std = @import("std");

// ============================================================================
// Internal Slot Layout
// ============================================================================

enum TtlSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct TtlSlot<V> {
    pub state: TtlSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,
    pub created_at_ns: i64,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,

    pub static fn empty(): TtlSlot<V> {
        let e: [0]u8 = [];
        return TtlSlot<V> {
            state: TtlSlotState.Empty,
            hash: 0,
            key: e[0..0],
            value: null,
            created_at_ns: 0,
            expires_at_ns: NO_EXPIRATION_NS,
            entry_ttl_ns: 0,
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
// TtlCache<V> / TimedCache<V> — Time-To-Live Cache
// ============================================================================

/// Hash-table cache whose entries automatically expire after a configurable lifespan.
///
/// Mirrors `cached::stores::TtlCache` (and classic `TimedCache`):
/// - Default lifespan + per-entry lifespan overrides (`setWithLifespan` / `setWithTtlNs`)
/// - Optional sliding refresh-on-hit (`setRefresh`)
/// - Lazy expiry on `get` + eager sweep via `pruneExpired` / `pruneUpTo`
/// - `touch`, `extendTtl`, `getRemainingTtlNs`, `getWithStatus`, `retain`, `flush`
pub struct TtlCache<V> {
    pub slots: CacheVec<TtlSlot<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub lifespan_ns: i64,
    pub refresh: bool,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withLifespan(lifespan_secs: u64): TtlCache<V> {
        return TtlCache<V>.withLifespanNs(secsToNanos(lifespan_secs));
    }

    pub static fn withLifespanDuration(dur: Duration): TtlCache<V> {
        return TtlCache<V>.withLifespanNs(dur.toNanos());
    }

    pub static fn withLifespanNs(lifespan_ns: i64): TtlCache<V> {
        return TtlCache<V>.withLifespanAndCapacity(lifespan_ns, DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withLifespanAndRefresh(lifespan_secs: u64, refresh: bool): TtlCache<V> {
        let cache = TtlCache<V>.withLifespan(lifespan_secs);
        cache.refresh = refresh;
        return cache;
    }

    pub static fn withLifespanAndCapacity(lifespan_ns: i64, capacity: usize): TtlCache<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<TtlSlot<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(TtlSlot<V>.empty());
            i += 1;
        }
        const eff_ttl: i64 = if (lifespan_ns > 0) lifespan_ns else 1;
        return TtlCache<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            lifespan_ns: eff_ttl,
            refresh: false,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlCache<V> {
        let cache = TtlCache<V>.withLifespanNs(lifespan_ns);
        cache.clock = CacheClock.virtualClock(start_ns);
        return cache;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            i += 1;
        }
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.ttl();
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<TtlSlot<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(TtlSlot<V>.empty());
            i += 1;
        }
        const now_ns = _.clock.nowNs();
        const idx_mask = new_cap - 1;
        let live: usize = 0;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == TtlSlotState.Occupied) {
                if (_.slots.ptr[j].isExpiredAt(now_ns)) {
                    freeKeyBytes(_.slots.ptr[j].key);
                    _.stats.recordExpiration();
                } else {
                    let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                    while (new_vec.ptr[idx].state == TtlSlotState.Occupied) {
                        idx = (idx + 1) & idx_mask;
                    }
                    new_vec.ptr[idx] = _.slots.ptr[j];
                    live += 1;
                }
            }
            j += 1;
        }
        _.slots.deinit();
        _.slots = new_vec;
        _.count = live;
        _.tombstones = 0;
        _.stats.current_len = _.count;
        return true;
    }

    fn maybeGrow(*_): bool {
        if (_.slots.len == 0) {
            return _.rehash(16);
        }
        if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            return _.rehash(next_cap);
        }
        return true;
    }

    fn findSlot(key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) {
            return null;
        }
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TtlSlotState.Empty) {
                return null;
            }
            if (st == TtlSlotState.Occupied &&
                _.slots.ptr[idx].hash == hash &&
                keysEqual(_.slots.ptr[idx].key, key))
            {
                return idx;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn evictSlotExpired(*_, idx: usize) {
        freeKeyBytes(_.slots.ptr[idx].key);
        _.slots.ptr[idx] = TtlSlot<V>.empty();
        _.slots.ptr[idx].state = TtlSlotState.Tombstone;
        _.count -= 1;
        _.tombstones += 1;
        _.stats.recordExpiration();
        _.stats.current_len = _.count;
    }

    /// Retrieves `key`, lazily expiring it if past TTL. Refreshes TTL on hit if `refresh` is enabled.
    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictSlotExpired(idx);
                _.stats.recordMiss();
                return null;
            }
            if (_.refresh) {
                const ttl = if (_.slots.ptr[idx].entry_ttl_ns > 0) _.slots.ptr[idx].entry_ttl_ns else _.lifespan_ns;
                _.slots.ptr[idx].expires_at_ns = now_ns + ttl;
            }
            _.stats.recordHit();
            return _.slots.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    /// Retrieves `key` with explicit `LookupStatus` (Hit / Miss / Expired) and remaining TTL.
    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictSlotExpired(idx);
                _.stats.recordMiss();
                return LookupResult<V>.expired();
            }
            if (_.refresh) {
                const ttl = if (_.slots.ptr[idx].entry_ttl_ns > 0) _.slots.ptr[idx].entry_ttl_ns else _.lifespan_ns;
                _.slots.ptr[idx].expires_at_ns = now_ns + ttl;
            }
            _.stats.recordHit();
            if (val := _.slots.ptr[idx].value) {
                return LookupResult<V>.hit(val, _.slots.ptr[idx].remainingTtlNsAt(now_ns));
            }
        }
        _.stats.recordMiss();
        return LookupResult<V>.miss();
    }

    /// Reads `key` without refreshing TTL or updating hit/miss counters. Returns `null` if expired.
    pub fn peek(key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                return null;
            }
            return _.slots.ptr[idx].value;
        }
        return null;
    }

    /// Returns `true` if `key` exists and is not expired.
    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    /// Inserts `key` with the cache's default lifespan, returning the previous non-expired value.
    pub fn set(*_, key: []const u8, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    /// Inserts `key` with a custom lifespan in seconds.
    pub fn setWithLifespan(*_, key: []const u8, value: V, lifespan_secs: u64): V? {
        return _.setWithLifespanNs(key, value, secsToNanos(lifespan_secs));
    }

    /// Inserts `key` with a custom lifespan in nanoseconds.
    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        if (!_.maybeGrow()) {
            return null;
        }
        const now_ns = _.clock.nowNs();
        const eff_ttl: i64 = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TtlSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const owned_key = cloneKeyBytes(key) catch return null;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                _.slots.ptr[target] = TtlSlot<V> {
                    state: TtlSlotState.Occupied,
                    hash: hash,
                    key: owned_key,
                    value: value,
                    created_at_ns: now_ns,
                    expires_at_ns: exp_ns,
                    entry_ttl_ns: eff_ttl,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == TtlSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, key)) {
                const was_expired = _.slots.ptr[idx].isExpiredAt(now_ns);
                const prev = if (was_expired) null else _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].created_at_ns = now_ns;
                _.slots.ptr[idx].expires_at_ns = exp_ns;
                _.slots.ptr[idx].entry_ttl_ns = eff_ttl;
                if (was_expired) {
                    _.stats.recordExpiration();
                    _.stats.recordInsert();
                } else {
                    _.stats.recordUpdate();
                }
                return prev;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Returns cached value for `key` or computes & inserts via `producer(key)`.
    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): V {
        if (existing := _.get(key)) {
            return existing;
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return computed;
    }

    /// Like `getOrSetWith`, returning `Return<V>` with `was_cached`.
    pub fn getOrSetWithReturn(*_, key: []const u8, producer: fn([]const u8): V): Return<V> {
        if (existing := _.get(key)) {
            return Return<V>.cached(existing);
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return Return<V>.fresh(computed);
    }

    /// Removes `key`, returning its previous value if it existed and was not expired.
    pub fn remove(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const was_expired = _.slots.ptr[idx].isExpiredAt(now_ns);
            const prev = if (was_expired) null else _.slots.ptr[idx].value;
            freeKeyBytes(_.slots.ptr[idx].key);
            _.slots.ptr[idx] = TtlSlot<V>.empty();
            _.slots.ptr[idx].state = TtlSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            if (was_expired) {
                _.stats.recordExpiration();
            } else {
                _.stats.recordRemoval();
            }
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    /// Resets the entry's expiration to `now + entry_ttl` if present and non-expired.
    pub fn touch(*_, key: []const u8): bool {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictSlotExpired(idx);
                return false;
            }
            const ttl = if (_.slots.ptr[idx].entry_ttl_ns > 0) _.slots.ptr[idx].entry_ttl_ns else _.lifespan_ns;
            _.slots.ptr[idx].expires_at_ns = now_ns + ttl;
            return true;
        }
        return false;
    }

    /// Extends the entry's remaining TTL by `extra_ns` nanoseconds.
    pub fn extendTtlNs(*_, key: []const u8, extra_ns: i64): bool {
        if (extra_ns <= 0) {
            return false;
        }
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictSlotExpired(idx);
                return false;
            }
            _.slots.ptr[idx].expires_at_ns += extra_ns;
            _.slots.ptr[idx].entry_ttl_ns += extra_ns;
            return true;
        }
        return false;
    }

    /// Returns the remaining TTL in nanoseconds for `key`, or `null` if missing/expired.
    pub fn getRemainingTtlNs(key: []const u8): i64? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                return null;
            }
            return _.slots.ptr[idx].remainingTtlNsAt(now_ns);
        }
        return null;
    }

    /// Returns remaining TTL as a `Duration`, or `null` if missing/expired.
    pub fn getRemainingTtl(key: []const u8): Duration? {
        if (rem := _.getRemainingTtlNs(key)) {
            return Duration.fromNanos(rem);
        }
        return null;
    }

    /// Eagerly removes all expired entries, returning the count removed.
    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                _.evictSlotExpired(i);
                pruned += 1;
            }
            i += 1;
        }
        return pruned;
    }

    /// Eagerly removes up to `limit` expired entries, returning the count removed.
    pub fn pruneUpTo(*_, limit: usize): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len && pruned < limit) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                _.evictSlotExpired(i);
                pruned += 1;
            }
            i += 1;
        }
        return pruned;
    }

    /// Updates default lifespan in nanoseconds. Returns previous lifespan.
    pub fn setLifespanNs(*_, new_lifespan_ns: i64): i64 ! SetTtlError {
        if (new_lifespan_ns == 0) {
            return SetTtlError.ZeroTtl;
        }
        if (new_lifespan_ns < 0) {
            return SetTtlError.NegativeTtl;
        }
        const prev = _.lifespan_ns;
        _.lifespan_ns = new_lifespan_ns;
        return prev;
    }

    /// Updates default lifespan in seconds. Returns previous lifespan in nanoseconds.
    pub fn setLifespan(*_, lifespan_secs: u64): i64 ! SetTtlError {
        if (lifespan_secs == 0) {
            return SetTtlError.ZeroTtl;
        }
        return _.setLifespanNs(secsToNanos(lifespan_secs));
    }

    pub fn setTtl(*_, dur: Duration): i64 ! SetTtlError {
        return _.setLifespanNs(dur.toNanos());
    }

    pub fn getLifespanNs(): i64 {
        return _.lifespan_ns;
    }

    pub fn setRefresh(*_, refresh: bool): bool {
        const prev = _.refresh;
        _.refresh = refresh;
        return prev;
    }

    pub fn getRefresh(): bool {
        return _.refresh;
    }

    /// Removes all entries.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            _.slots.ptr[i] = TtlSlot<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn flush(*_) {
        _.clear();
    }

    /// Retains only live entries for which `pred(key, value)` is `true` (also prunes expired).
    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        const now_ns = _.clock.nowNs();
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied) {
                if (_.slots.ptr[i].isExpiredAt(now_ns)) {
                    _.evictSlotExpired(i);
                    removed += 1;
                } else if (val := _.slots.ptr[i].value) {
                    if (!pred(_.slots.ptr[i].key, val)) {
                        freeKeyBytes(_.slots.ptr[i].key);
                        _.slots.ptr[i] = TtlSlot<V>.empty();
                        _.slots.ptr[i].state = TtlSlotState.Tombstone;
                        _.count -= 1;
                        _.tombstones += 1;
                        _.stats.recordRemoval();
                        removed += 1;
                    }
                }
            }
            i += 1;
        }
        _.stats.current_len = _.count;
        return removed;
    }

    /// Collects all live `(key, value)` entries into `out`.
    pub fn collectLiveEntries(out: *CacheVec<KeyValuePair<V> >) {
        const now_ns = _.clock.nowNs();
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied && !_.slots.ptr[i].isExpiredAt(now_ns)) {
                if (val := _.slots.ptr[i].value) {
                    * = out.push(KeyValuePair<V>.new(_.slots.ptr[i].key, val));
                }
            }
            i += 1;
        }
    }

    /// Total stored slots (including lazily unpruned expired entries).
    pub fn len(): usize {
        return _.count;
    }

    /// Counts only currently live (non-expired) entries.
    pub fn liveLen(): usize {
        const now_ns = _.clock.nowNs();
        let live: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TtlSlotState.Occupied && !_.slots.ptr[i].isExpiredAt(now_ns)) {
                live += 1;
            }
            i += 1;
        }
        return live;
    }

    /// Counts currently expired entries waiting to be pruned.
    pub fn expiredLen(): usize {
        const live = _.liveLen();
        if (_.count <= live) return 0;
        return _.count - live;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn hits(): u64 {
        return _.stats.hits;
    }

    pub fn misses(): u64 {
        return _.stats.misses;
    }

    pub fn expirations(): u64 {
        return _.stats.expirations;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        return m;
    }

    pub fn resetMetrics(*_) {
        _.stats.resetCounters();
    }
}

/// Classic `cached` alias for `TtlCache`.
pub const TimedCache = TtlCache;

// ============================================================================
// TtlCacheBuilder<V> / TimedCacheBuilder<V>
// ============================================================================

/// Fluent builder for `TtlCache<V>` / `TimedCache<V>`.
pub struct TtlCacheBuilder<V> {
    pub lifespan_ns: i64?,
    pub refresh: bool,
    pub initial_capacity: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,

    pub static fn new(): TtlCacheBuilder<V> {
        return TtlCacheBuilder<V> {
            lifespan_ns: null,
            refresh: false,
            initial_capacity: DEFAULT_INITIAL_CAPACITY,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
        };
    }

    pub fn withLifespanSecs(*_, secs: u64): *TtlCacheBuilder<V> {
        _.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *TtlCacheBuilder<V> {
        _.lifespan_ns = ns;
        return _;
    }

    pub fn withTtl(*_, dur: Duration): *TtlCacheBuilder<V> {
        _.lifespan_ns = dur.toNanos();
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *TtlCacheBuilder<V> {
        _.refresh = refresh;
        return _;
    }

    pub fn withInitialCapacity(*_, cap: usize): *TtlCacheBuilder<V> {
        _.initial_capacity = cap;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *TtlCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): TtlCache<V> ! BuildError {
        const ttl = _.lifespan_ns ?? return BuildError.MissingRequired;
        if (ttl <= 0) {
            return BuildError.ZeroTtl;
        }
        let cache = TtlCache<V>.withLifespanAndCapacity(ttl, _.initial_capacity);
        cache.refresh = _.refresh;
        cache.hasher = _.hasher;
        cache.clock = _.clock;
        return cache;
    }
}

pub const TimedCacheBuilder = TtlCacheBuilder;

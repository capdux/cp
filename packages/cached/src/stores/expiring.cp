// Per-entry explicit expiration cache (`ExpiringCache<V>` / `ExpiringValueCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/expiring.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_INITIAL_CAPACITY,
    ExpiringItem,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    NO_EXPIRATION_NS,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";

const std = @import("std");

// ============================================================================
// Internal Slot Layout
// ============================================================================

enum ExpSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct ExpSlot<V> {
    pub state: ExpSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,
    pub expires_at_ns: i64,

    pub static fn empty(): ExpSlot<V> {
        let e: [0]u8 = [];
        return ExpSlot<V> {
            state: ExpSlotState.Empty,
            hash: 0,
            key: e[0..0],
            value: null,
            expires_at_ns: NO_EXPIRATION_NS,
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
// ExpiringCache<V> / ExpiringValueCache<V>
// ============================================================================

/// Unbounded cache where each entry carries its own explicit expiration timestamp (`expires_at_ns`)
/// or `ExpiringItem<V>` (supporting `CanExpire` / `Expires` semantics).
///
/// Entries with `expires_at_ns == NO_EXPIRATION_NS` (0) never expire automatically.
pub struct ExpiringCache<V> {
    pub slots: CacheVec<ExpSlot<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn new(): ExpiringCache<V> {
        return ExpiringCache<V>.withCapacity(DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withCapacity(capacity: usize): ExpiringCache<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<ExpSlot<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(ExpSlot<V>.empty());
            i += 1;
        }
        return ExpiringCache<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(start_ns: i64): ExpiringCache<V> {
        let cache = ExpiringCache<V>.new();
        cache.clock = CacheClock.virtualClock(start_ns);
        return cache;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            i += 1;
        }
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.expiring();
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<ExpSlot<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(ExpSlot<V>.empty());
            i += 1;
        }
        const now_ns = _.clock.nowNs();
        const idx_mask = new_cap - 1;
        let live: usize = 0;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == ExpSlotState.Occupied) {
                if (_.slots.ptr[j].isExpiredAt(now_ns)) {
                    freeKeyBytes(_.slots.ptr[j].key);
                    _.stats.recordExpiration();
                } else {
                    let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                    while (new_vec.ptr[idx].state == ExpSlotState.Occupied) {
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
        if (_.slots.len == 0) return null;
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == ExpSlotState.Empty) return null;
            if (st == ExpSlotState.Occupied &&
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

    fn evictExpiredSlot(*_, idx: usize) {
        freeKeyBytes(_.slots.ptr[idx].key);
        _.slots.ptr[idx] = ExpSlot<V>.empty();
        _.slots.ptr[idx].state = ExpSlotState.Tombstone;
        _.count -= 1;
        _.tombstones += 1;
        _.stats.recordExpiration();
        _.stats.current_len = _.count;
    }

    /// Inserts `key` with an explicit absolute expiration timestamp in nanoseconds.
    /// Pass `NO_EXPIRATION_NS` (0) for a non-expiring entry.
    pub fn setWithExpiry(*_, key: []const u8, value: V, expires_at_ns: i64): V? {
        if (!_.maybeGrow()) {
            return null;
        }
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == ExpSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const owned_key = cloneKeyBytes(key) catch return null;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                _.slots.ptr[target] = ExpSlot<V> {
                    state: ExpSlotState.Occupied,
                    hash: hash,
                    key: owned_key,
                    value: value,
                    expires_at_ns: expires_at_ns,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == ExpSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, key)) {
                const was_expired = _.slots.ptr[idx].isExpiredAt(now_ns);
                const prev = if (was_expired) null else _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].expires_at_ns = expires_at_ns;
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

    /// Inserts `key` with a relative TTL in nanoseconds from now.
    pub fn setWithTtlNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const exp = if (ttl_ns > 0) (now_ns + ttl_ns) else now_ns;
        return _.setWithExpiry(key, value, exp);
    }

    /// Inserts `key` with a `Duration` TTL from now.
    pub fn setWithDuration(*_, key: []const u8, value: V, dur: Duration): V? {
        return _.setWithTtlNs(key, value, dur.toNanos());
    }

    /// Inserts an `ExpiringItem<V>` directly.
    pub fn setExpiringItem(*_, key: []const u8, item: ExpiringItem<V>): V? {
        return _.setWithExpiry(key, item.value, item.expires_at_ns);
    }

    /// Inserts `key` with no automatic expiration.
    pub fn setNeverExpires(*_, key: []const u8, value: V): V? {
        return _.setWithExpiry(key, value, NO_EXPIRATION_NS);
    }

    /// Retrieves `key`, lazily evicting if expired.
    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictExpiredSlot(idx);
                _.stats.recordMiss();
                return null;
            }
            _.stats.recordHit();
            return _.slots.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictExpiredSlot(idx);
                _.stats.recordMiss();
                return LookupResult<V>.expired();
            }
            _.stats.recordHit();
            if (val := _.slots.ptr[idx].value) {
                return LookupResult<V>.hit(val, _.slots.ptr[idx].remainingTtlNsAt(now_ns));
            }
        }
        _.stats.recordMiss();
        return LookupResult<V>.miss();
    }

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

    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    /// Returns remaining TTL in nanoseconds for `key`, or `null` if missing/expired/non-expiring.
    pub fn ttl(key: []const u8): i64? {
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

    /// Returns the absolute expiration timestamp in nanoseconds for `key`, or `null` if missing.
    pub fn expiresAt(key: []const u8): i64? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            return _.slots.ptr[idx].expires_at_ns;
        }
        return null;
    }

    /// Updates the expiration timestamp of an existing live key. Returns `true` if updated.
    pub fn updateExpiry(*_, key: []const u8, new_expires_at_ns: i64): bool {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.evictExpiredSlot(idx);
                return false;
            }
            _.slots.ptr[idx].expires_at_ns = new_expires_at_ns;
            return true;
        }
        return false;
    }

    /// Removes `key`, returning its previous value if it existed and was not expired.
    pub fn remove(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const was_expired = _.slots.ptr[idx].isExpiredAt(now_ns);
            const prev = if (was_expired) null else _.slots.ptr[idx].value;
            freeKeyBytes(_.slots.ptr[idx].key);
            _.slots.ptr[idx] = ExpSlot<V>.empty();
            _.slots.ptr[idx].state = ExpSlotState.Tombstone;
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

    /// Sweeps all expired entries, returning count removed.
    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                _.evictExpiredSlot(i);
                pruned += 1;
            }
            i += 1;
        }
        return pruned;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            _.slots.ptr[i] = ExpSlot<V>.empty();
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

    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        const now_ns = _.clock.nowNs();
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied) {
                if (_.slots.ptr[i].isExpiredAt(now_ns)) {
                    _.evictExpiredSlot(i);
                    removed += 1;
                } else if (val := _.slots.ptr[i].value) {
                    if (!pred(_.slots.ptr[i].key, val)) {
                        freeKeyBytes(_.slots.ptr[i].key);
                        _.slots.ptr[i] = ExpSlot<V>.empty();
                        _.slots.ptr[i].state = ExpSlotState.Tombstone;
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

    pub fn collectLiveEntries(out: *CacheVec<KeyValuePair<V> >) {
        const now_ns = _.clock.nowNs();
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied && !_.slots.ptr[i].isExpiredAt(now_ns)) {
                if (val := _.slots.ptr[i].value) {
                    * = out.push(KeyValuePair<V>.new(_.slots.ptr[i].key, val));
                }
            }
            i += 1;
        }
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn liveLen(): usize {
        const now_ns = _.clock.nowNs();
        let live: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == ExpSlotState.Occupied && !_.slots.ptr[i].isExpiredAt(now_ns)) {
                live += 1;
            }
            i += 1;
        }
        return live;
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

/// Alias matching requested `ExpiringValueCache`.
pub const ExpiringValueCache = ExpiringCache;

// ============================================================================
// ExpiringCacheBuilder<V>
// ============================================================================

pub struct ExpiringCacheBuilder<V> {
    pub initial_capacity: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,

    pub static fn new(): ExpiringCacheBuilder<V> {
        return ExpiringCacheBuilder<V> {
            initial_capacity: DEFAULT_INITIAL_CAPACITY,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
        };
    }

    pub fn withInitialCapacity(*_, cap: usize): *ExpiringCacheBuilder<V> {
        _.initial_capacity = cap;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ExpiringCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): ExpiringCache<V> ! BuildError {
        if (_.initial_capacity > (1 << 36)) {
            return BuildError.CapacityOverflow;
        }
        let cache = ExpiringCache<V>.withCapacity(_.initial_capacity);
        cache.hasher = _.hasher;
        cache.clock = _.clock;
        return cache;
    }
}

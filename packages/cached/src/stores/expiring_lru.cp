// Combined per-entry expiration + LRU bounded capacity cache (`ExpiringLruCache<V>` / `ExpiringSizedCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/expiring_lru.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    ExpiringItem,
    INVALID_SLOT_INDEX,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    NO_EXPIRATION_NS,
    SetMaxSizeError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

const std = @import("std");

// ============================================================================
// Internal Index Slot & Node
// ============================================================================

enum ExpLruIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct ExpLruIndexSlot {
    pub state: ExpLruIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): ExpLruIndexSlot {
        return ExpLruIndexSlot {
            state: ExpLruIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct ExpLruNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
    pub expires_at_ns: i64,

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
// ExpiringLruCache<V> / ExpiringSizedCache<V>
// ============================================================================

/// Bounded-capacity LRU cache where each entry carries its own explicit expiration timestamp.
///
/// Mirrors `cached::stores::ExpiringLruCache` (and `ExpiringSizedCache`):
/// - O(1) MRU promotion on `get`, O(1) LRU eviction on capacity overflow
/// - Per-entry explicit expiration (`setWithExpiry`, `setWithTtlNs`, `setExpiringItem`, `setNeverExpires`)
/// - Expired entries are reclaimed before live LRU entries when capacity is reached
pub struct ExpiringLruCache<V> {
    pub list: LRUList<ExpLruNode<V> >,
    pub index: CacheVec<ExpLruIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): ExpiringLruCache<V> {
        const eff_size: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(eff_size);
        let idx_vec = CacheVec<ExpLruIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(ExpLruIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff_size;
        return ExpiringLruCache<V> {
            list: LRUList<ExpLruNode<V> >.withCapacity(eff_size),
            index: idx_vec,
            tombstones: 0,
            max_size: eff_size,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: stats,
        };
    }

    pub static fn withVirtualClock(size: usize, start_ns: i64): ExpiringLruCache<V> {
        let cache = ExpiringLruCache<V>.withSize(size);
        cache.clock = CacheClock.virtualClock(start_ns);
        return cache;
    }

    pub fn deinit(*_) {
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.list.entries.ptr[idx].next;
            if (node := _.list.entries.ptr[idx].value) {
                freeKeyBytes(node.key);
            }
            idx = nxt;
        }
        _.list.deinit();
        _.index.deinit();
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.expiringLru();
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<ExpLruIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(ExpLruIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == ExpLruIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == ExpLruIdxState.Occupied) {
                    pos = (pos + 1) & idx_mask;
                }
                new_idx.ptr[pos] = _.index.ptr[j];
            }
            j += 1;
        }
        _.index.deinit();
        _.index = new_idx;
        _.tombstones = 0;
        return true;
    }

    fn maybeGrowIndex(*_): bool {
        if (_.index.len == 0) return _.rehashIndex(16);
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            return _.rehashIndex(next_cap);
        }
        return true;
    }

    fn findIndexPos(key: []const u8, hash: u64): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == ExpLruIdxState.Empty) return null;
            if (st == ExpLruIdxState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].list_slot;
                if (node := _.list.get(lslot)) {
                    if (keysEqual(node.key, key)) return pos;
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn insertIndexEntry(*_, hash: u64, list_slot: usize): bool {
        if (!_.maybeGrowIndex()) return false;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == ExpLruIdxState.Empty || st == ExpLruIdxState.Tombstone) {
                if (st == ExpLruIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = ExpLruIndexSlot {
                    state: ExpLruIdxState.Occupied,
                    hash: hash,
                    list_slot: list_slot,
                };
                return true;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    fn removeIndexBySlot(*_, hash: u64, list_slot: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == ExpLruIdxState.Empty) return;
            if (st == ExpLruIdxState.Occupied && _.index.ptr[pos].list_slot == list_slot) {
                _.index.ptr[pos].state = ExpLruIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn evictBackSlot(*_, now_ns: i64): V? {
        if (back_slot := _.list.backIndex()) {
            if (node := _.list.remove(back_slot)) {
                _.removeIndexBySlot(node.hash, back_slot);
                freeKeyBytes(node.key);
                if (node.isExpiredAt(now_ns)) {
                    _.stats.recordExpiration();
                } else {
                    _.stats.recordEviction();
                }
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    pub fn evictOldest(*_): V? {
        return _.evictBackSlot(_.clock.nowNs());
    }

    /// Inserts `key` with an explicit absolute expiration timestamp in nanoseconds.
    pub fn setWithExpiry(*_, key: []const u8, value: V, expires_at_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                const was_expired = existing.isExpiredAt(now_ns);
                const prev_val: V? = if (was_expired) null else existing.value;
                * = _.list.set(lslot, ExpLruNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                    expires_at_ns: expires_at_ns,
                });
                if (was_expired) {
                    _.stats.recordExpiration();
                    _.stats.recordInsert();
                } else {
                    _.stats.recordUpdate();
                }
                return prev_val;
            }
        }
        if (_.list.len() >= _.max_size) {
            * = _.pruneExpiredLimit(4);
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictBackSlot(now_ns) == null) break;
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.list.pushFront(ExpLruNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
            expires_at_ns: expires_at_ns,
        });
        if (lslot == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return null;
        }
        if (!_.insertIndexEntry(hash, lslot)) {
            * = _.list.remove(lslot);
            freeKeyBytes(owned_key);
            return null;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return null;
    }

    pub fn setWithTtlNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const exp = if (ttl_ns > 0) (now_ns + ttl_ns) else now_ns;
        return _.setWithExpiry(key, value, exp);
    }

    pub fn setWithDuration(*_, key: []const u8, value: V, dur: Duration): V? {
        return _.setWithTtlNs(key, value, dur.toNanos());
    }

    pub fn setExpiringItem(*_, key: []const u8, item: ExpiringItem<V>): V? {
        return _.setWithExpiry(key, item.value, item.expires_at_ns);
    }

    pub fn setNeverExpires(*_, key: []const u8, value: V): V? {
        return _.setWithExpiry(key, value, NO_EXPIRATION_NS);
    }

    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = ExpLruIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                    if (removed := _.list.remove(lslot)) {
                        freeKeyBytes(removed.key);
                    }
                    _.stats.recordExpiration();
                    _.stats.recordMiss();
                    _.stats.current_len = _.list.len();
                    return null;
                }
                _.list.moveToFront(lslot);
                _.stats.recordHit();
                return node.value;
            }
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = ExpLruIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                    if (removed := _.list.remove(lslot)) {
                        freeKeyBytes(removed.key);
                    }
                    _.stats.recordExpiration();
                    _.stats.recordMiss();
                    _.stats.current_len = _.list.len();
                    return LookupResult<V>.expired();
                }
                _.list.moveToFront(lslot);
                _.stats.recordHit();
                return LookupResult<V>.hit(node.value, node.remainingTtlNsAt(now_ns));
            }
        }
        _.stats.recordMiss();
        return LookupResult<V>.miss();
    }

    pub fn peek(key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) return null;
                return node.value;
            }
        }
        return null;
    }

    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    pub fn ttl(key: []const u8): i64? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) return null;
                return node.remainingTtlNsAt(now_ns);
            }
        }
        return null;
    }

    pub fn expiresAt(key: []const u8): i64? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                return node.expires_at_ns;
            }
        }
        return null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = ExpLruIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                const was_expired = node.isExpiredAt(now_ns);
                freeKeyBytes(node.key);
                if (was_expired) {
                    _.stats.recordExpiration();
                } else {
                    _.stats.recordRemoval();
                }
                _.stats.current_len = _.list.len();
                return if (was_expired) null else node.value;
            }
        }
        return null;
    }

    pub fn pruneExpired(*_): usize {
        return _.pruneExpiredLimit(_.list.len() + 1);
    }

    pub fn pruneExpiredLimit(*_, limit: usize): usize {
        if (limit == 0 || _.list.isEmpty()) return 0;
        const now_ns = _.clock.nowNs();
        let to_remove = CacheVec<usize>.new();
        defer to_remove.deinit();
        let idx = _.list.back();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL && to_remove.len < limit) {
            const prv = _.list.entries.ptr[idx].prev;
            if (node := _.list.entries.ptr[idx].value) {
                if (node.isExpiredAt(now_ns)) {
                    * = to_remove.push(idx);
                }
            }
            idx = prv;
        }
        let removed: usize = 0;
        let i: usize = 0;
        while (i < to_remove.len) {
            const lslot = to_remove.ptr[i];
            if (node := _.list.remove(lslot)) {
                _.removeIndexBySlot(node.hash, lslot);
                freeKeyBytes(node.key);
                _.stats.recordExpiration();
                removed += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.list.len();
        return removed;
    }

    pub fn setSize(*_, new_size: usize): usize ! SetMaxSizeError {
        if (new_size == 0) return SetMaxSizeError.ZeroSize;
        if (new_size > (1 << 36)) return SetMaxSizeError.CapacityOverflow;
        _.max_size = new_size;
        _.stats.capacity = new_size;
        const now_ns = _.clock.nowNs();
        if (_.list.len() > _.max_size) {
            * = _.pruneExpired();
        }
        let evicted: usize = 0;
        while (_.list.len() > _.max_size) {
            if (_.evictBackSlot(now_ns) != null) {
                evicted += 1;
            } else {
                break;
            }
        }
        return evicted;
    }

    pub fn clear(*_) {
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.list.entries.ptr[idx].next;
            if (node := _.list.entries.ptr[idx].value) {
                freeKeyBytes(node.key);
            }
            idx = nxt;
        }
        _.list.clear();
        let i: usize = 0;
        while (i < _.index.len) {
            _.index.ptr[i] = ExpLruIndexSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn flush(*_) {
        _.clear();
    }

    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        const now_ns = _.clock.nowNs();
        let to_remove = CacheVec<usize>.new();
        defer to_remove.deinit();
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.list.entries.ptr[idx].next;
            if (node := _.list.entries.ptr[idx].value) {
                if (node.isExpiredAt(now_ns) || !pred(node.key, node.value)) {
                    * = to_remove.push(idx);
                }
            }
            idx = nxt;
        }
        let removed: usize = 0;
        let i: usize = 0;
        while (i < to_remove.len) {
            const lslot = to_remove.ptr[i];
            if (node := _.list.remove(lslot)) {
                _.removeIndexBySlot(node.hash, lslot);
                freeKeyBytes(node.key);
                if (node.isExpiredAt(now_ns)) {
                    _.stats.recordExpiration();
                } else {
                    _.stats.recordRemoval();
                }
                removed += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.list.len();
        return removed;
    }

    pub fn len(): usize {
        return _.list.len();
    }

    pub fn liveLen(): usize {
        const now_ns = _.clock.nowNs();
        let live: usize = 0;
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            if (node := _.list.entries.ptr[idx].value) {
                if (!node.isExpiredAt(now_ns)) live += 1;
            }
            idx = _.list.entries.ptr[idx].next;
        }
        return live;
    }

    pub fn isEmpty(): bool {
        return _.list.isEmpty();
    }

    pub fn capacity(): usize {
        return _.max_size;
    }

    pub fn hits(): u64 {
        return _.stats.hits;
    }

    pub fn misses(): u64 {
        return _.stats.misses;
    }

    pub fn evictions(): u64 {
        return _.stats.evictions;
    }

    pub fn expirations(): u64 {
        return _.stats.expirations;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.list.len();
        m.capacity = _.max_size;
        return m;
    }

    pub fn resetMetrics(*_) {
        _.stats.resetCounters();
    }
}

/// Classic alias matching requested `ExpiringSizedCache`.
pub const ExpiringSizedCache = ExpiringLruCache;

// ============================================================================
// ExpiringLruCacheBuilder<V> / ExpiringSizedCacheBuilder<V>
// ============================================================================

pub struct ExpiringLruCacheBuilder<V> {
    pub max_size: usize?,
    pub hasher: KeyHasher,
    pub clock: CacheClock,

    pub static fn new(): ExpiringLruCacheBuilder<V> {
        return ExpiringLruCacheBuilder<V> {
            max_size: null,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
        };
    }

    pub fn withMaxSize(*_, size: usize): *ExpiringLruCacheBuilder<V> {
        _.max_size = size;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *ExpiringLruCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): ExpiringLruCache<V> ! BuildError {
        const size = _.max_size ?? return BuildError.MissingRequired;
        if (size == 0) return BuildError.ZeroMaxSize;
        let cache = ExpiringLruCache<V>.withSize(size);
        cache.hasher = _.hasher;
        cache.clock = _.clock;
        return cache;
    }
}

pub const ExpiringSizedCacheBuilder = ExpiringLruCacheBuilder;

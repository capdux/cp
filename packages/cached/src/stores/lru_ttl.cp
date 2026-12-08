// Combined LRU capacity + TTL lifespan cache (`LruTtlCache<V>` / `TimedSizedCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/lru_ttl.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    INVALID_SLOT_INDEX,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    NO_EXPIRATION_NS,
    Return,
    SetMaxSizeError,
    SetTtlError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    secsToNanos,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

const std = @import("std");

// ============================================================================
// Internal Node & Index Slot
// ============================================================================

enum LruTtlIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct LruTtlIndexSlot {
    pub state: LruTtlIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): LruTtlIndexSlot {
        return LruTtlIndexSlot {
            state: LruTtlIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct LruTtlNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
    pub created_at_ns: i64,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,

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
// LruTtlCache<V> / TimedSizedCache<V>
// ============================================================================

/// Combined bounded-capacity LRU + TTL cache.
///
/// Mirrors `cached::stores::LruTtlCache` (and classic `TimedSizedCache`):
/// - Enforces both maximum entry count (`max_size`) and expiration (`lifespan_ns`)
/// - Optional sliding TTL refresh-on-hit (`setRefresh`)
/// - On capacity pressure, evicts expired tail entries first before evicting live LRU entries
/// - Supports per-entry TTL overrides, `pruneExpired`, `touch`, `setSize`, `setLifespan`, `retain`
pub struct LruTtlCache<V> {
    pub list: LRUList<LruTtlNode<V> >,
    pub index: CacheVec<LruTtlIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub lifespan_ns: i64,
    pub refresh: bool,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withSizeAndLifespan(size: usize, lifespan_secs: u64): LruTtlCache<V> {
        return LruTtlCache<V>.withSizeAndLifespanNs(size, secsToNanos(lifespan_secs));
    }

    pub static fn withSizeAndLifespanNs(size: usize, lifespan_ns: i64): LruTtlCache<V> {
        const eff_size: usize = if (size > 0) size else 1;
        const eff_ttl: i64 = if (lifespan_ns > 0) lifespan_ns else 1;
        const table_cap = tableCapacityFor(eff_size);
        let idx_vec = CacheVec<LruTtlIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(LruTtlIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff_size;
        return LruTtlCache<V> {
            list: LRUList<LruTtlNode<V> >.withCapacity(eff_size),
            index: idx_vec,
            tombstones: 0,
            max_size: eff_size,
            lifespan_ns: eff_ttl,
            refresh: false,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: stats,
        };
    }

    pub static fn withVirtualClock(size: usize, lifespan_ns: i64, start_ns: i64): LruTtlCache<V> {
        let cache = LruTtlCache<V>.withSizeAndLifespanNs(size, lifespan_ns);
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
        return CacheCapabilities.lruTtl();
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<LruTtlIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(LruTtlIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == LruTtlIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == LruTtlIdxState.Occupied) {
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
        if (_.index.len == 0) {
            return _.rehashIndex(16);
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            return _.rehashIndex(next_cap);
        }
        return true;
    }

    fn findIndexPos(key: []const u8, hash: u64): usize? {
        if (_.index.len == 0) {
            return null;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == LruTtlIdxState.Empty) {
                return null;
            }
            if (st == LruTtlIdxState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].list_slot;
                if (node := _.list.get(lslot)) {
                    if (keysEqual(node.key, key)) {
                        return pos;
                    }
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn insertIndexEntry(*_, hash: u64, list_slot: usize): bool {
        if (!_.maybeGrowIndex()) {
            return false;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == LruTtlIdxState.Empty || st == LruTtlIdxState.Tombstone) {
                if (st == LruTtlIdxState.Tombstone) {
                    _.tombstones -= 1;
                }
                _.index.ptr[pos] = LruTtlIndexSlot {
                    state: LruTtlIdxState.Occupied,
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
        if (_.index.len == 0) {
            return;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == LruTtlIdxState.Empty) {
                return;
            }
            if (st == LruTtlIdxState.Occupied && _.index.ptr[pos].list_slot == list_slot) {
                _.index.ptr[pos].state = LruTtlIdxState.Tombstone;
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

    /// Evicts the least-recently-used entry, returning its value.
    pub fn evictOldest(*_): V? {
        return _.evictBackSlot(_.clock.nowNs());
    }

    /// Retrieves `key`, lazily expiring if past TTL, promoting to MRU, and refreshing TTL if enabled.
    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = LruTtlIdxState.Tombstone;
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
                if (_.refresh) {
                    const ttl = if (node.entry_ttl_ns > 0) node.entry_ttl_ns else _.lifespan_ns;
                    * = _.list.set(lslot, LruTtlNode<V> {
                        key: node.key,
                        hash: node.hash,
                        value: node.value,
                        created_at_ns: node.created_at_ns,
                        expires_at_ns: now_ns + ttl,
                        entry_ttl_ns: node.entry_ttl_ns,
                    });
                }
                _.stats.recordHit();
                return node.value;
            }
        }
        _.stats.recordMiss();
        return null;
    }

    /// Retrieves `key` with explicit Hit/Miss/Expired status and remaining TTL.
    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = LruTtlIdxState.Tombstone;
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
                let rem = node.remainingTtlNsAt(now_ns);
                if (_.refresh) {
                    const ttl = if (node.entry_ttl_ns > 0) node.entry_ttl_ns else _.lifespan_ns;
                    * = _.list.set(lslot, LruTtlNode<V> {
                        key: node.key,
                        hash: node.hash,
                        value: node.value,
                        created_at_ns: node.created_at_ns,
                        expires_at_ns: now_ns + ttl,
                        entry_ttl_ns: node.entry_ttl_ns,
                    });
                    rem = ttl;
                }
                _.stats.recordHit();
                return LookupResult<V>.hit(node.value, rem);
            }
        }
        _.stats.recordMiss();
        return LookupResult<V>.miss();
    }

    /// Peeks at `key` without promoting LRU recency, refreshing TTL, or updating metrics.
    pub fn peek(key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    return null;
                }
                return node.value;
            }
        }
        return null;
    }

    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    /// Inserts `key` with the cache's default lifespan, evicting expired/LRU entries if at capacity.
    pub fn set(*_, key: []const u8, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    /// Inserts `key` with a custom lifespan in seconds.
    pub fn setWithLifespan(*_, key: []const u8, value: V, lifespan_secs: u64): V? {
        return _.setWithLifespanNs(key, value, secsToNanos(lifespan_secs));
    }

    /// Inserts `key` with a custom lifespan in nanoseconds.
    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const eff_ttl: i64 = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                const was_expired = existing.isExpiredAt(now_ns);
                const prev_val: V? = if (was_expired) null else existing.value;
                * = _.list.set(lslot, LruTtlNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                    created_at_ns: now_ns,
                    expires_at_ns: exp_ns,
                    entry_ttl_ns: eff_ttl,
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
        // Capacity check: opportunistically prune expired tail entries first, then evict LRU.
        if (_.list.len() >= _.max_size) {
            * = _.pruneExpiredLimit(4);
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictBackSlot(now_ns) == null) {
                break;
            }
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.list.pushFront(LruTtlNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
            created_at_ns: now_ns,
            expires_at_ns: exp_ns,
            entry_ttl_ns: eff_ttl,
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

    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): V {
        if (existing := _.get(key)) {
            return existing;
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return computed;
    }

    pub fn getOrSetWithReturn(*_, key: []const u8, producer: fn([]const u8): V): Return<V> {
        if (existing := _.get(key)) {
            return Return<V>.cached(existing);
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return Return<V>.fresh(computed);
    }

    /// Removes `key`, returning its value if present and non-expired.
    pub fn remove(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = LruTtlIdxState.Tombstone;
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

    /// Touches `key`: promotes to MRU and resets TTL if present and live.
    pub fn touch(*_, key: []const u8): bool {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = LruTtlIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                    if (removed := _.list.remove(lslot)) {
                        freeKeyBytes(removed.key);
                    }
                    _.stats.recordExpiration();
                    _.stats.current_len = _.list.len();
                    return false;
                }
                const ttl = if (node.entry_ttl_ns > 0) node.entry_ttl_ns else _.lifespan_ns;
                * = _.list.set(lslot, LruTtlNode<V> {
                    key: node.key,
                    hash: node.hash,
                    value: node.value,
                    created_at_ns: node.created_at_ns,
                    expires_at_ns: now_ns + ttl,
                    entry_ttl_ns: node.entry_ttl_ns,
                });
                _.list.moveToFront(lslot);
                return true;
            }
        }
        return false;
    }

    pub fn getRemainingTtlNs(key: []const u8): i64? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    return null;
                }
                return node.remainingTtlNsAt(now_ns);
            }
        }
        return null;
    }

    /// Sweeps all expired entries from the cache, returning count removed.
    pub fn pruneExpired(*_): usize {
        return _.pruneExpiredLimit(_.list.len() + 1);
    }

    /// Sweeps up to `limit` expired entries scanning from LRU tail towards MRU head.
    pub fn pruneExpiredLimit(*_, limit: usize): usize {
        if (limit == 0 || _.list.isEmpty()) {
            return 0;
        }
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
        if (new_size == 0) {
            return SetMaxSizeError.ZeroSize;
        }
        if (new_size > (1 << 36)) {
            return SetMaxSizeError.CapacityOverflow;
        }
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

    pub fn setLifespan(*_, lifespan_secs: u64): i64 ! SetTtlError {
        if (lifespan_secs == 0) {
            return SetTtlError.ZeroTtl;
        }
        return _.setLifespanNs(secsToNanos(lifespan_secs));
    }

    pub fn setRefresh(*_, refresh: bool): bool {
        const prev = _.refresh;
        _.refresh = refresh;
        return prev;
    }

    pub fn getRefresh(): bool {
        return _.refresh;
    }

    pub fn getLifespanNs(): i64 {
        return _.lifespan_ns;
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
            _.index.ptr[i] = LruTtlIndexSlot.empty();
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

    pub fn collectLiveEntries(out: *CacheVec<KeyValuePair<V> >) {
        const now_ns = _.clock.nowNs();
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            if (node := _.list.entries.ptr[idx].value) {
                if (!node.isExpiredAt(now_ns)) {
                    * = out.push(KeyValuePair<V>.new(node.key, node.value));
                }
            }
            idx = _.list.entries.ptr[idx].next;
        }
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
                if (!node.isExpiredAt(now_ns)) {
                    live += 1;
                }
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

/// Classic `cached` alias for `LruTtlCache`.
pub const TimedSizedCache = LruTtlCache;

// ============================================================================
// LruTtlCacheBuilder<V> / TimedSizedCacheBuilder<V>
// ============================================================================

/// Fluent builder for `LruTtlCache<V>` / `TimedSizedCache<V>`.
pub struct LruTtlCacheBuilder<V> {
    pub max_size: usize?,
    pub lifespan_ns: i64?,
    pub refresh: bool,
    pub hasher: KeyHasher,
    pub clock: CacheClock,

    pub static fn new(): LruTtlCacheBuilder<V> {
        return LruTtlCacheBuilder<V> {
            max_size: null,
            lifespan_ns: null,
            refresh: false,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
        };
    }

    pub fn withMaxSize(*_, size: usize): *LruTtlCacheBuilder<V> {
        _.max_size = size;
        return _;
    }

    pub fn withLifespanSecs(*_, secs: u64): *LruTtlCacheBuilder<V> {
        _.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *LruTtlCacheBuilder<V> {
        _.lifespan_ns = ns;
        return _;
    }

    pub fn withTtl(*_, dur: Duration): *LruTtlCacheBuilder<V> {
        _.lifespan_ns = dur.toNanos();
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *LruTtlCacheBuilder<V> {
        _.refresh = refresh;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *LruTtlCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): LruTtlCache<V> ! BuildError {
        const size = _.max_size ?? return BuildError.MissingRequired;
        const ttl = _.lifespan_ns ?? return BuildError.MissingRequired;
        if (size == 0) return BuildError.ZeroMaxSize;
        if (ttl <= 0) return BuildError.ZeroTtl;
        let cache = LruTtlCache<V>.withSizeAndLifespanNs(size, ttl);
        cache.refresh = _.refresh;
        cache.hasher = _.hasher;
        cache.clock = _.clock;
        return cache;
    }
}

pub const TimedSizedCacheBuilder = LruTtlCacheBuilder;

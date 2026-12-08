// Zero-key-allocation numeric (`u64`-keyed) TTL, LRU+TTL, Expiring, ExpiringLRU, and TtlSorted caches
// Complementing `UnboundCacheU64` and `LruCacheU64` for full upstream generic-key parity

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_INITIAL_CAPACITY,
    ExpiringItem,
    INVALID_SLOT_INDEX,
    KeyHasher,
    LookupResult,
    NO_EXPIRATION_NS,
    Return,
    SetMaxSizeError,
    SetTtlError,
    secsToNanos,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";
import { TtlHeapEntry, TtlMinHeap } from "./ttl_sorted.cp";

// ============================================================================
// Shared Numeric Slot & Index Primitives
// ============================================================================

enum NumSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct NumIndexSlot {
    pub state: NumSlotState,
    pub hash: u64,
    pub ref_id: usize,

    pub static fn empty(): NumIndexSlot {
        return NumIndexSlot {
            state: NumSlotState.Empty,
            hash: 0,
            ref_id: INVALID_SLOT_INDEX,
        };
    }
}

// ============================================================================
// TtlCacheU64<V> — Numeric TTL Cache
// ============================================================================

struct TtlSlotU64<V> {
    pub state: NumSlotState,
    pub key: u64,
    pub value: V?,
    pub created_at_ns: i64,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,

    pub static fn empty(): TtlSlotU64<V> {
        return TtlSlotU64<V> {
            state: NumSlotState.Empty,
            key: 0,
            value: null,
            created_at_ns: 0,
            expires_at_ns: NO_EXPIRATION_NS,
            entry_ttl_ns: 0,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }

    pub fn remainingTtlNsAt(now_ns: i64): i64? {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return null;
        if (now_ns >= _.expires_at_ns) return 0;
        return _.expires_at_ns - now_ns;
    }
}

/// High-throughput `u64`-keyed TTL cache with zero per-key heap allocations.
pub struct TtlCacheU64<V> {
    pub slots: CacheVec<TtlSlotU64<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub lifespan_ns: i64,
    pub refresh: bool,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withLifespan(lifespan_secs: u64): TtlCacheU64<V> {
        return TtlCacheU64<V>.withLifespanNs(secsToNanos(lifespan_secs));
    }

    pub static fn withLifespanNs(lifespan_ns: i64): TtlCacheU64<V> {
        return TtlCacheU64<V>.withLifespanAndCapacity(lifespan_ns, DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withLifespanAndCapacity(lifespan_ns: i64, capacity: usize): TtlCacheU64<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<TtlSlotU64<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(TtlSlotU64<V>.empty());
            i += 1;
        }
        return TtlCacheU64<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            lifespan_ns: if (lifespan_ns > 0) lifespan_ns else 1,
            refresh: false,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlCacheU64<V> {
        let c = TtlCacheU64<V>.withLifespanNs(lifespan_ns);
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.ttl();
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<TtlSlotU64<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(TtlSlotU64<V>.empty());
            i += 1;
        }
        const now_ns = _.clock.nowNs();
        const idx_mask = new_cap - 1;
        let live: usize = 0;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == NumSlotState.Occupied) {
                if (_.slots.ptr[j].isExpiredAt(now_ns)) {
                    _.stats.recordExpiration();
                } else {
                    const h = _.hasher.hashU64(_.slots.ptr[j].key);
                    let idx = (h as usize) & idx_mask;
                    while (new_vec.ptr[idx].state == NumSlotState.Occupied) {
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

    fn findSlot(key: u64): usize? {
        if (_.slots.len == 0) return null;
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == NumSlotState.Empty) return null;
            if (st == NumSlotState.Occupied && _.slots.ptr[idx].key == key) return idx;
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn get(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.slots.ptr[idx] = TtlSlotU64<V>.empty();
                _.slots.ptr[idx].state = NumSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                _.stats.recordMiss();
                _.stats.current_len = _.count;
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

    pub fn peek(key: u64): V? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) return null;
            return _.slots.ptr[idx].value;
        }
        return null;
    }

    pub fn containsKey(key: u64): bool {
        return _.peek(key) != null;
    }

    pub fn set(*_, key: u64, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    pub fn setWithLifespanNs(*_, key: u64, value: V, ttl_ns: i64): V? {
        if (_.slots.len == 0) {
            if (!_.rehash(16)) return null;
        } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return null;
        }
        const now_ns = _.clock.nowNs();
        const eff_ttl = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == NumSlotState.Empty) {
                const target = first_tombstone ?? idx;
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = TtlSlotU64<V> {
                    state: NumSlotState.Occupied,
                    key: key,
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
            if (st == NumSlotState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].key == key) {
                const was_exp = _.slots.ptr[idx].isExpiredAt(now_ns);
                const prev = if (was_exp) null else _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].created_at_ns = now_ns;
                _.slots.ptr[idx].expires_at_ns = exp_ns;
                _.slots.ptr[idx].entry_ttl_ns = eff_ttl;
                if (was_exp) {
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

    pub fn remove(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            const was_exp = _.slots.ptr[idx].isExpiredAt(now_ns);
            const prev = if (was_exp) null else _.slots.ptr[idx].value;
            _.slots.ptr[idx] = TtlSlotU64<V>.empty();
            _.slots.ptr[idx].state = NumSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            if (was_exp) _.stats.recordExpiration() else _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    pub fn touch(*_, key: u64): bool {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.slots.ptr[idx] = TtlSlotU64<V>.empty();
                _.slots.ptr[idx].state = NumSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                _.stats.current_len = _.count;
                return false;
            }
            const ttl = if (_.slots.ptr[idx].entry_ttl_ns > 0) _.slots.ptr[idx].entry_ttl_ns else _.lifespan_ns;
            _.slots.ptr[idx].expires_at_ns = now_ns + ttl;
            return true;
        }
        return false;
    }

    pub fn getRemainingTtlNs(key: u64): i64? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) return null;
            return _.slots.ptr[idx].remainingTtlNsAt(now_ns);
        }
        return null;
    }

    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == NumSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                _.slots.ptr[i] = TtlSlotU64<V>.empty();
                _.slots.ptr[i].state = NumSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                pruned += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.count;
        return pruned;
    }

    pub fn setLifespanNs(*_, new_ns: i64): i64 ! SetTtlError {
        if (new_ns == 0) return SetTtlError.ZeroTtl;
        if (new_ns < 0) return SetTtlError.NegativeTtl;
        const prev = _.lifespan_ns;
        _.lifespan_ns = new_ns;
        return prev;
    }

    pub fn setRefresh(*_, refresh: bool): bool {
        const prev = _.refresh;
        _.refresh = refresh;
        return prev;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots.ptr[i] = TtlSlotU64<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.count; }
    pub fn isEmpty(): bool { return _.count == 0; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn expirations(): u64 { return _.stats.expirations; }
    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        return m;
    }
}

// ============================================================================
// LruTtlCacheU64<V> — Numeric Combined LRU + TTL Cache
// ============================================================================

struct LruTtlNodeU64<V> {
    pub key: u64,
    pub value: V,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

/// High-throughput `u64`-keyed combined LRU + TTL cache.
pub struct LruTtlCacheU64<V> {
    pub list: LRUList<LruTtlNodeU64<V> >,
    pub index: CacheVec<NumIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub lifespan_ns: i64,
    pub refresh: bool,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withSizeAndLifespanNs(size: usize, lifespan_ns: i64): LruTtlCacheU64<V> {
        const eff_size: usize = if (size > 0) size else 1;
        const eff_ttl: i64 = if (lifespan_ns > 0) lifespan_ns else 1;
        const table_cap = tableCapacityFor(eff_size);
        let idx_vec = CacheVec<NumIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(NumIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff_size;
        return LruTtlCacheU64<V> {
            list: LRUList<LruTtlNodeU64<V> >.withCapacity(eff_size),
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

    pub static fn withVirtualClock(size: usize, lifespan_ns: i64, start_ns: i64): LruTtlCacheU64<V> {
        let c = LruTtlCacheU64<V>.withSizeAndLifespanNs(size, lifespan_ns);
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.list.deinit();
        _.index.deinit();
        _.tombstones = 0;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<NumIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(NumIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == NumSlotState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == NumSlotState.Occupied) {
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

    fn findIndexPos(key: u64, hash: u64): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == NumSlotState.Empty) return null;
            if (st == NumSlotState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].ref_id;
                if (node := _.list.get(lslot)) {
                    if (node.key == key) return pos;
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn removeIndexBySlot(*_, hash: u64, lslot: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            if (_.index.ptr[pos].state == NumSlotState.Empty) return;
            if (_.index.ptr[pos].state == NumSlotState.Occupied && _.index.ptr[pos].ref_id == lslot) {
                _.index.ptr[pos].state = NumSlotState.Tombstone;
                _.index.ptr[pos].ref_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn evictBack(*_, now_ns: i64): V? {
        if (back := _.list.backIndex()) {
            if (node := _.list.remove(back)) {
                _.removeIndexBySlot(_.hasher.hashU64(node.key), back);
                if (node.isExpiredAt(now_ns)) _.stats.recordExpiration() else _.stats.recordEviction();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    pub fn get(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].ref_id;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = NumSlotState.Tombstone;
                    _.index.ptr[pos].ref_id = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                    * = _.list.remove(lslot);
                    _.stats.recordExpiration();
                    _.stats.recordMiss();
                    _.stats.current_len = _.list.len();
                    return null;
                }
                _.list.moveToFront(lslot);
                if (_.refresh) {
                    const ttl = if (node.entry_ttl_ns > 0) node.entry_ttl_ns else _.lifespan_ns;
                    * = _.list.set(lslot, LruTtlNodeU64<V> {
                        key: node.key,
                        value: node.value,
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

    pub fn set(*_, key: u64, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    pub fn setWithLifespanNs(*_, key: u64, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const eff_ttl = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].ref_id;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                const was_exp = existing.isExpiredAt(now_ns);
                const prev: V? = if (was_exp) null else existing.value;
                * = _.list.set(lslot, LruTtlNodeU64<V> {
                    key: key,
                    value: value,
                    expires_at_ns: exp_ns,
                    entry_ttl_ns: eff_ttl,
                });
                if (was_exp) {
                    _.stats.recordExpiration();
                    _.stats.recordInsert();
                } else {
                    _.stats.recordUpdate();
                }
                return prev;
            }
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictBack(now_ns) == null) break;
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return null;
        }
        const lslot = _.list.pushFront(LruTtlNodeU64<V> {
            key: key,
            value: value,
            expires_at_ns: exp_ns,
            entry_ttl_ns: eff_ttl,
        });
        if (lslot == INVALID_SLOT_INDEX) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == NumSlotState.Empty || st == NumSlotState.Tombstone) {
                if (st == NumSlotState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = NumIndexSlot { state: NumSlotState.Occupied, hash: hash, ref_id: lslot };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return null;
    }

    pub fn remove(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].ref_id;
            _.index.ptr[pos].state = NumSlotState.Tombstone;
            _.index.ptr[pos].ref_id = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                const was_exp = node.isExpiredAt(now_ns);
                if (was_exp) _.stats.recordExpiration() else _.stats.recordRemoval();
                _.stats.current_len = _.list.len();
                return if (was_exp) null else node.value;
            }
        }
        return null;
    }

    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let to_remove = CacheVec<usize>.new();
        defer to_remove.deinit();
        let idx = _.list.back();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const prv = _.list.entries.ptr[idx].prev;
            if (node := _.list.entries.ptr[idx].value) {
                if (node.isExpiredAt(now_ns)) {
                    * = to_remove.push(idx);
                }
            }
            idx = prv;
        }
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < to_remove.len) {
            const lslot = to_remove.ptr[i];
            if (node := _.list.remove(lslot)) {
                _.removeIndexBySlot(_.hasher.hashU64(node.key), lslot);
                _.stats.recordExpiration();
                pruned += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.list.len();
        return pruned;
    }

    pub fn clear(*_) {
        _.list.clear();
        let i: usize = 0;
        while (i < _.index.len) {
            _.index.ptr[i] = NumIndexSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.list.len(); }
    pub fn capacity(): usize { return _.max_size; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn evictions(): u64 { return _.stats.evictions; }
    pub fn expirations(): u64 { return _.stats.expirations; }
    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.list.len();
        m.capacity = _.max_size;
        return m;
    }
}

// ============================================================================
// ExpiringCacheU64<V> — Numeric Per-Entry Expiring Cache
// ============================================================================

struct ExpSlotU64<V> {
    pub state: NumSlotState,
    pub key: u64,
    pub value: V?,
    pub expires_at_ns: i64,

    pub static fn empty(): ExpSlotU64<V> {
        return ExpSlotU64<V> {
            state: NumSlotState.Empty,
            key: 0,
            value: null,
            expires_at_ns: NO_EXPIRATION_NS,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

/// Zero-key-allocation `u64`-keyed per-entry expiring cache.
pub struct ExpiringCacheU64<V> {
    pub slots: CacheVec<ExpSlotU64<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn new(): ExpiringCacheU64<V> {
        return ExpiringCacheU64<V>.withCapacity(DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withCapacity(capacity: usize): ExpiringCacheU64<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<ExpSlotU64<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(ExpSlotU64<V>.empty());
            i += 1;
        }
        return ExpiringCacheU64<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(start_ns: i64): ExpiringCacheU64<V> {
        let c = ExpiringCacheU64<V>.new();
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<ExpSlotU64<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(ExpSlotU64<V>.empty());
            i += 1;
        }
        const now_ns = _.clock.nowNs();
        const idx_mask = new_cap - 1;
        let live: usize = 0;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == NumSlotState.Occupied) {
                if (_.slots.ptr[j].isExpiredAt(now_ns)) {
                    _.stats.recordExpiration();
                } else {
                    const h = _.hasher.hashU64(_.slots.ptr[j].key);
                    let idx = (h as usize) & idx_mask;
                    while (new_vec.ptr[idx].state == NumSlotState.Occupied) {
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

    fn findSlot(key: u64): usize? {
        if (_.slots.len == 0) return null;
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == NumSlotState.Empty) return null;
            if (st == NumSlotState.Occupied && _.slots.ptr[idx].key == key) return idx;
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn setWithExpiry(*_, key: u64, value: V, expires_at_ns: i64): V? {
        if (_.slots.len == 0) {
            if (!_.rehash(16)) return null;
        } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return null;
        }
        const now_ns = _.clock.nowNs();
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == NumSlotState.Empty) {
                const target = first_tombstone ?? idx;
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = ExpSlotU64<V> {
                    state: NumSlotState.Occupied,
                    key: key,
                    value: value,
                    expires_at_ns: expires_at_ns,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == NumSlotState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].key == key) {
                const was_exp = _.slots.ptr[idx].isExpiredAt(now_ns);
                const prev = if (was_exp) null else _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].expires_at_ns = expires_at_ns;
                if (was_exp) {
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

    pub fn setWithTtlNs(*_, key: u64, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const exp = if (ttl_ns > 0) (now_ns + ttl_ns) else now_ns;
        return _.setWithExpiry(key, value, exp);
    }

    pub fn get(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                _.slots.ptr[idx] = ExpSlotU64<V>.empty();
                _.slots.ptr[idx].state = NumSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                _.stats.recordMiss();
                _.stats.current_len = _.count;
                return null;
            }
            _.stats.recordHit();
            return _.slots.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn remove(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        if (idx := _.findSlot(key)) {
            const was_exp = _.slots.ptr[idx].isExpiredAt(now_ns);
            const prev = if (was_exp) null else _.slots.ptr[idx].value;
            _.slots.ptr[idx] = ExpSlotU64<V>.empty();
            _.slots.ptr[idx].state = NumSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            if (was_exp) _.stats.recordExpiration() else _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == NumSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                _.slots.ptr[i] = ExpSlotU64<V>.empty();
                _.slots.ptr[i].state = NumSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                pruned += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.count;
        return pruned;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots.ptr[i] = ExpSlotU64<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.count; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn expirations(): u64 { return _.stats.expirations; }
    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        return m;
    }
}

// ============================================================================
// TtlSortedCacheU64<V> — Numeric Expiration-Ordered Min-Heap Cache
// ============================================================================

struct SortedEntryU64<V> {
    pub occupied: bool,
    pub key: u64,
    pub value: V?,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,
    pub generation: u64,

    pub static fn vacant(): SortedEntryU64<V> {
        return SortedEntryU64<V> {
            occupied: false,
            key: 0,
            value: null,
            expires_at_ns: NO_EXPIRATION_NS,
            entry_ttl_ns: 0,
            generation: 0,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

/// Zero-key-allocation `u64`-keyed expiration-ordered TTL cache with O(log n) pruning.
pub struct TtlSortedCacheU64<V> {
    pub arena: CacheVec<SortedEntryU64<V> >,
    pub free_ids: CacheVec<usize>,
    pub index: CacheVec<NumIndexSlot>,
    pub heap: TtlMinHeap,
    pub count: usize,
    pub tombstones: usize,
    pub lifespan_ns: i64,
    pub max_size: usize,
    pub next_gen: u64,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withLifespanNs(lifespan_ns: i64): TtlSortedCacheU64<V> {
        const cap = tableCapacityFor(DEFAULT_INITIAL_CAPACITY);
        let idx_vec = CacheVec<NumIndexSlot>.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = idx_vec.push(NumIndexSlot.empty());
            i += 1;
        }
        return TtlSortedCacheU64<V> {
            arena: CacheVec<SortedEntryU64<V> >.withCapacity(DEFAULT_INITIAL_CAPACITY),
            free_ids: CacheVec<usize>.new(),
            index: idx_vec,
            heap: TtlMinHeap.withCapacity(DEFAULT_INITIAL_CAPACITY),
            count: 0,
            tombstones: 0,
            lifespan_ns: if (lifespan_ns > 0) lifespan_ns else 1,
            max_size: 0,
            next_gen: 1,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlSortedCacheU64<V> {
        let c = TtlSortedCacheU64<V>.withLifespanNs(lifespan_ns);
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.arena.deinit();
        _.free_ids.deinit();
        _.index.deinit();
        _.heap.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    fn allocArena(*_): usize {
        if (id := _.free_ids.pop()) return id;
        const id = _.arena.len;
        if (!_.arena.push(SortedEntryU64<V>.vacant())) return INVALID_SLOT_INDEX;
        return id;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<NumIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(NumIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == NumSlotState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == NumSlotState.Occupied) {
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

    fn findIndexPos(key: u64, hash: u64): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == NumSlotState.Empty) return null;
            if (st == NumSlotState.Occupied && _.index.ptr[pos].hash == hash) {
                const aid = _.index.ptr[pos].ref_id;
                if (aid < _.arena.len && _.arena.ptr[aid].occupied && _.arena.ptr[aid].key == key) {
                    return pos;
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn removeIndexByAid(*_, hash: u64, aid: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            if (_.index.ptr[pos].state == NumSlotState.Empty) return;
            if (_.index.ptr[pos].state == NumSlotState.Occupied && _.index.ptr[pos].ref_id == aid) {
                _.index.ptr[pos].state = NumSlotState.Tombstone;
                _.index.ptr[pos].ref_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn discardStaleTop(*_) {
        while (top := _.heap.peekMin()) {
            const aid = top.slot_id;
            if (aid < _.arena.len && _.arena.ptr[aid].occupied && _.arena.ptr[aid].generation == top.generation) {
                return;
            }
            * = _.heap.popMin();
        }
    }

    pub fn nextExpirationNs(*_): i64? {
        _.discardStaleTop();
        if (top := _.heap.peekMin()) return top.expires_at_ns;
        return null;
    }

    pub fn pruneExpired(*_): usize {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        while (true) {
            _.discardStaleTop();
            if (top := _.heap.peekMin()) {
                if (now_ns >= top.expires_at_ns) {
                    * = _.heap.popMin();
                    const aid = top.slot_id;
                    _.removeIndexByAid(_.hasher.hashU64(_.arena.ptr[aid].key), aid);
                    _.arena.ptr[aid] = SortedEntryU64<V>.vacant();
                    * = _.free_ids.push(aid);
                    _.count -= 1;
                    _.stats.recordExpiration();
                    pruned += 1;
                    continue;
                }
            }
            break;
        }
        _.stats.current_len = _.count;
        return pruned;
    }

    pub fn set(*_, key: u64, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    pub fn setWithLifespanNs(*_, key: u64, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const eff_ttl = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].ref_id;
            const was_exp = _.arena.ptr[aid].isExpiredAt(now_ns);
            const prev = if (was_exp) null else _.arena.ptr[aid].value;
            const gen = _.next_gen;
            _.next_gen += 1;
            _.arena.ptr[aid].value = value;
            _.arena.ptr[aid].expires_at_ns = exp_ns;
            _.arena.ptr[aid].entry_ttl_ns = eff_ttl;
            _.arena.ptr[aid].generation = gen;
            * = _.heap.push(TtlHeapEntry.new(exp_ns, aid, gen));
            if (was_exp) {
                _.stats.recordExpiration();
                _.stats.recordInsert();
            } else {
                _.stats.recordUpdate();
            }
            return prev;
        }
        if ((_.count + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.count * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return null;
        }
        const aid = _.allocArena();
        if (aid == INVALID_SLOT_INDEX) return null;
        const gen = _.next_gen;
        _.next_gen += 1;
        _.arena.ptr[aid] = SortedEntryU64<V> {
            occupied: true,
            key: key,
            value: value,
            expires_at_ns: exp_ns,
            entry_ttl_ns: eff_ttl,
            generation: gen,
        };
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == NumSlotState.Empty || st == NumSlotState.Tombstone) {
                if (st == NumSlotState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = NumIndexSlot { state: NumSlotState.Occupied, hash: hash, ref_id: aid };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        * = _.heap.push(TtlHeapEntry.new(exp_ns, aid, gen));
        _.count += 1;
        _.stats.recordInsert();
        _.stats.current_len = _.count;
        return null;
    }

    pub fn get(*_, key: u64): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].ref_id;
            if (_.arena.ptr[aid].isExpiredAt(now_ns)) {
                _.index.ptr[pos].state = NumSlotState.Tombstone;
                _.index.ptr[pos].ref_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                _.arena.ptr[aid] = SortedEntryU64<V>.vacant();
                * = _.free_ids.push(aid);
                _.count -= 1;
                _.stats.recordExpiration();
                _.stats.recordMiss();
                _.stats.current_len = _.count;
                return null;
            }
            _.stats.recordHit();
            return _.arena.ptr[aid].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn len(): usize { return _.count; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn expirations(): u64 { return _.stats.expirations; }
}

// Cost/byte-weighted LRU cache (`WeightedLruCache<V>`, `WeightBudget`, builders & stats)

import {
    BuildError,
    CacheClock,
    CacheMetrics,
    CacheVec,
    INVALID_SLOT_INDEX,
    KeyHasher,
    NO_EXPIRATION_NS,
    SetMaxSizeError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

// ============================================================================
// WeightBudget & WeightedCacheStats
// ============================================================================

/// Tracks memory/cost weight consumption against a maximum budget.
pub struct WeightBudget {
    pub current_weight: u64,
    pub max_weight: u64,
    pub rejected_oversize: u64,

    pub static fn new(max_weight: u64): WeightBudget {
        return WeightBudget {
            current_weight: 0,
            max_weight: if (max_weight > 0) max_weight else 1,
            rejected_oversize: 0,
        };
    }

    pub fn remaining(): u64 {
        if (_.current_weight >= _.max_weight) return 0;
        return _.max_weight - _.current_weight;
    }

    pub fn utilization(): f64 {
        if (_.max_weight == 0) return 0.0;
        return (_.current_weight as f64) / (_.max_weight as f64);
    }

    pub fn canFit(weight: u64): bool {
        return weight <= _.max_weight;
    }
}

enum WeightedIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct WeightedIdxSlot {
    pub state: WeightedIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): WeightedIdxSlot {
        return WeightedIdxSlot {
            state: WeightedIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct WeightedCacheNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
    pub weight: u64,
    pub expires_at_ns: i64,

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

// ============================================================================
// WeightedLruCache<V> — Byte/Cost-Bounded LRU Cache with Optional Per-Entry TTL
// ============================================================================

/// LRU cache bounded by total entry weight (e.g. byte size) instead of raw item count.
///
/// - Evicts LRU entries until `current_weight + new_weight <= max_weight`.
/// - Rejects single entries whose `weight > max_weight` (incrementing `budget.rejected_oversize`).
/// - Supports optional per-entry TTL (`setWeightedWithTtlNs`) and dynamic `setMaxWeight`.
pub struct WeightedLruCache<V> {
    pub list: LRUList<WeightedCacheNode<V> >,
    pub index: CacheVec<WeightedIdxSlot>,
    pub tombstones: usize,
    pub budget: WeightBudget,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withMaxWeight(max_weight: u64): WeightedLruCache<V> {
        const cap = tableCapacityFor(32);
        let idx_vec = CacheVec<WeightedIdxSlot>.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = idx_vec.push(WeightedIdxSlot.empty());
            i += 1;
        }
        return WeightedLruCache<V> {
            list: LRUList<WeightedCacheNode<V> >.withCapacity(32),
            index: idx_vec,
            tombstones: 0,
            budget: WeightBudget.new(max_weight),
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(max_weight: u64, start_ns: i64): WeightedLruCache<V> {
        let c = WeightedLruCache<V>.withMaxWeight(max_weight);
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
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
        _.budget.current_weight = 0;
        _.tombstones = 0;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<WeightedIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(WeightedIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == WeightedIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == WeightedIdxState.Occupied) {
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

    fn findIndexPos(key: []const u8, hash: u64): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == WeightedIdxState.Empty) return null;
            if (st == WeightedIdxState.Occupied && _.index.ptr[pos].hash == hash) {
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

    fn removeIndexBySlot(*_, hash: u64, lslot: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            if (_.index.ptr[pos].state == WeightedIdxState.Empty) return;
            if (_.index.ptr[pos].state == WeightedIdxState.Occupied && _.index.ptr[pos].list_slot == lslot) {
                _.index.ptr[pos].state = WeightedIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn evictBack(*_, now_ns: i64): bool {
        if (back := _.list.backIndex()) {
            if (node := _.list.remove(back)) {
                _.removeIndexBySlot(node.hash, back);
                if (_.budget.current_weight >= node.weight) {
                    _.budget.current_weight -= node.weight;
                } else {
                    _.budget.current_weight = 0;
                }
                freeKeyBytes(node.key);
                if (node.isExpiredAt(now_ns)) _.stats.recordExpiration() else _.stats.recordEviction();
                _.stats.current_len = _.list.len();
                return true;
            }
        }
        return false;
    }

    /// Inserts `key` -> `value` with explicit `weight`. Returns `true` if stored, `false` if oversize.
    pub fn setWeighted(*_, key: []const u8, value: V, weight: u64): bool {
        return _.setWeightedWithTtlNs(key, value, weight, NO_EXPIRATION_NS);
    }

    /// Inserts `key` -> `value` with explicit `weight` and relative TTL in nanoseconds (`0` = none).
    pub fn setWeightedWithTtlNs(*_, key: []const u8, value: V, weight: u64, ttl_ns: i64): bool {
        const eff_weight: u64 = if (weight > 0) weight else 1;
        if (!_.budget.canFit(eff_weight)) {
            _.budget.rejected_oversize += 1;
            return false;
        }
        const now_ns = _.clock.nowNs();
        const exp_ns: i64 = if (ttl_ns > 0) (now_ns + ttl_ns) else NO_EXPIRATION_NS;
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (existing := _.list.get(lslot)) {
                if (_.budget.current_weight >= existing.weight) {
                    _.budget.current_weight -= existing.weight;
                } else {
                    _.budget.current_weight = 0;
                }
                while (_.budget.current_weight + eff_weight > _.budget.max_weight && _.list.len() > 1) {
                    if (!_.evictBack(now_ns)) break;
                }
                * = _.list.set(lslot, WeightedCacheNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                    weight: eff_weight,
                    expires_at_ns: exp_ns,
                });
                _.list.moveToFront(lslot);
                _.budget.current_weight += eff_weight;
                _.stats.recordUpdate();
                return true;
            }
        }
        while (_.budget.current_weight + eff_weight > _.budget.max_weight && _.list.len() > 0) {
            if (!_.evictBack(now_ns)) break;
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return false;
        }
        const owned_key = cloneKeyBytes(key) catch return false;
        const lslot = _.list.pushFront(WeightedCacheNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
            weight: eff_weight,
            expires_at_ns: exp_ns,
        });
        if (lslot == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return false;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == WeightedIdxState.Empty || st == WeightedIdxState.Tombstone) {
                if (st == WeightedIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = WeightedIdxSlot { state: WeightedIdxState.Occupied, hash: hash, list_slot: lslot };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.budget.current_weight += eff_weight;
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return true;
    }

    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                if (node.isExpiredAt(now_ns)) {
                    _.index.ptr[pos].state = WeightedIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                    if (removed := _.list.remove(lslot)) {
                        if (_.budget.current_weight >= removed.weight) {
                            _.budget.current_weight -= removed.weight;
                        } else {
                            _.budget.current_weight = 0;
                        }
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

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = WeightedIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                if (_.budget.current_weight >= node.weight) {
                    _.budget.current_weight -= node.weight;
                } else {
                    _.budget.current_weight = 0;
                }
                freeKeyBytes(node.key);
                _.stats.recordRemoval();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    /// Dynamically adjusts maximum weight budget, evicting LRU entries until within budget.
    pub fn setMaxWeight(*_, new_max_weight: u64): usize ! SetMaxSizeError {
        if (new_max_weight == 0) return SetMaxSizeError.ZeroSize;
        _.budget.max_weight = new_max_weight;
        const now_ns = _.clock.nowNs();
        let evicted: usize = 0;
        while (_.budget.current_weight > _.budget.max_weight && _.list.len() > 0) {
            if (_.evictBack(now_ns)) evicted += 1 else break;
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
            _.index.ptr[i] = WeightedIdxSlot.empty();
            i += 1;
        }
        _.budget.current_weight = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.list.len(); }
    pub fn currentWeight(): u64 { return _.budget.current_weight; }
    pub fn maxWeight(): u64 { return _.budget.max_weight; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn evictions(): u64 { return _.stats.evictions; }
}

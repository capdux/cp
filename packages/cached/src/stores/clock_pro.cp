// Segmented LRU (`SlruCache<V>`) and Second-Chance Clock (`ClockCache<V>`) bounded caches

import {
    BuildError,
    CacheMetrics,
    CacheVec,
    INVALID_SLOT_INDEX,
    KeyHasher,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

// ============================================================================
// Segmented LRU (SLRU) — Probationary + Protected Two-Segment Cache
// ============================================================================

enum SlruSegment: u8 {
    Probationary = 0,
    Protected = 1,
}

enum SlruIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct SlruIdxSlot {
    pub state: SlruIdxState,
    pub hash: u64,
    pub segment: SlruSegment,
    pub list_slot: usize,

    pub static fn empty(): SlruIdxSlot {
        return SlruIdxSlot {
            state: SlruIdxState.Empty,
            hash: 0,
            segment: SlruSegment.Probationary,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct SlruNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
}

/// Telemetry for `SlruCache<V>`.
pub struct SlruStats {
    pub probationary_len: usize,
    pub protected_len: usize,
    pub probationary_cap: usize,
    pub protected_cap: usize,
    pub promotions: u64,
    pub demotions: u64,
    pub metrics: CacheMetrics,
}

/// Two-segment LRU cache dividing capacity into a `probationary` segment (new inserts) and a
/// `protected` segment (items accessed at least twice). When `protected` overflows, its LRU
/// entry is demoted to the MRU head of `probationary`, protecting hot working sets from scans.
pub struct SlruCache<V> {
    pub probationary: LRUList<SlruNode<V> >,
    pub protected: LRUList<SlruNode<V> >,
    pub index: CacheVec<SlruIdxSlot>,
    pub tombstones: usize,
    pub probationary_cap: usize,
    pub protected_cap: usize,
    pub promotions: u64,
    pub demotions: u64,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withCapacities(probationary_cap: usize, protected_cap: usize): SlruCache<V> {
        const p_cap: usize = if (probationary_cap > 0) probationary_cap else 1;
        const prot_cap: usize = if (protected_cap > 0) protected_cap else 1;
        const total = p_cap + prot_cap;
        const table_cap = tableCapacityFor(total);
        let idx_vec = CacheVec<SlruIdxSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(SlruIdxSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = total;
        return SlruCache<V> {
            probationary: LRUList<SlruNode<V> >.withCapacity(p_cap),
            protected: LRUList<SlruNode<V> >.withCapacity(prot_cap),
            index: idx_vec,
            tombstones: 0,
            probationary_cap: p_cap,
            protected_cap: prot_cap,
            promotions: 0,
            demotions: 0,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
    }

    /// Creates an SLRU cache splitting `total_size` 20% probationary / 80% protected.
    pub static fn withSize(total_size: usize): SlruCache<V> {
        const eff: usize = if (total_size >= 2) total_size else 2;
        const prot = (eff * 4) / 5;
        const prob = eff - prot;
        return SlruCache<V>.withCapacities(if (prob > 0) prob else 1, if (prot > 0) prot else 1);
    }

    pub fn deinit(*_) {
        let p_idx = _.probationary.front();
        while (_.probationary.entries.len >= 2 && p_idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.probationary.entries.ptr[p_idx].next;
            if (node := _.probationary.entries.ptr[p_idx].value) freeKeyBytes(node.key);
            p_idx = nxt;
        }
        let s_idx = _.protected.front();
        while (_.protected.entries.len >= 2 && s_idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.protected.entries.ptr[s_idx].next;
            if (node := _.protected.entries.ptr[s_idx].value) freeKeyBytes(node.key);
            s_idx = nxt;
        }
        _.probationary.deinit();
        _.protected.deinit();
        _.index.deinit();
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<SlruIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(SlruIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == SlruIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == SlruIdxState.Occupied) {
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
            if (st == SlruIdxState.Empty) return null;
            if (st == SlruIdxState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].list_slot;
                if (_.index.ptr[pos].segment == SlruSegment.Probationary) {
                    if (node := _.probationary.get(lslot)) {
                        if (keysEqual(node.key, key)) return pos;
                    }
                } else {
                    if (node := _.protected.get(lslot)) {
                        if (keysEqual(node.key, key)) return pos;
                    }
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn findIndexBySlot(hash: u64, seg: SlruSegment, lslot: usize): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == SlruIdxState.Empty) return null;
            if (st == SlruIdxState.Occupied &&
                _.index.ptr[pos].segment == seg &&
                _.index.ptr[pos].list_slot == lslot)
            {
                return pos;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn evictProbationaryLru(*_) {
        if (back := _.probationary.backIndex()) {
            if (node := _.probationary.remove(back)) {
                if (pos := _.findIndexBySlot(node.hash, SlruSegment.Probationary, back)) {
                    _.index.ptr[pos].state = SlruIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                }
                freeKeyBytes(node.key);
                _.stats.recordEviction();
            }
        }
    }

    fn demoteProtectedLru(*_) {
        if (back := _.protected.backIndex()) {
            if (node := _.protected.remove(back)) {
                const old_pos = _.findIndexBySlot(node.hash, SlruSegment.Protected, back);
                while (_.probationary.len() >= _.probationary_cap) {
                    _.evictProbationaryLru();
                }
                const new_slot = _.probationary.pushFront(node);
                if (pos := old_pos) {
                    _.index.ptr[pos].segment = SlruSegment.Probationary;
                    _.index.ptr[pos].list_slot = new_slot;
                }
                _.demotions += 1;
            }
        }
    }

    /// Reads `key`. A hit in `probationary` promotes it to `protected`; a hit in `protected` moves to MRU.
    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const seg = _.index.ptr[pos].segment;
            const lslot = _.index.ptr[pos].list_slot;
            _.stats.recordHit();
            if (seg == SlruSegment.Protected) {
                _.protected.moveToFront(lslot);
                if (node := _.protected.get(lslot)) return node.value;
                return null;
            }
            // Promote from probationary -> protected
            if (node := _.probationary.remove(lslot)) {
                while (_.protected.len() >= _.protected_cap) {
                    _.demoteProtectedLru();
                }
                const new_slot = _.protected.pushFront(node);
                _.index.ptr[pos].segment = SlruSegment.Protected;
                _.index.ptr[pos].list_slot = new_slot;
                _.promotions += 1;
                return node.value;
            }
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn peek(key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (_.index.ptr[pos].segment == SlruSegment.Probationary) {
                if (node := _.probationary.get(lslot)) return node.value;
            } else {
                if (node := _.protected.get(lslot)) return node.value;
            }
        }
        return null;
    }

    /// Inserts new keys into `probationary`; updates existing keys in-place and promotes if probationary.
    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const seg = _.index.ptr[pos].segment;
            const lslot = _.index.ptr[pos].list_slot;
            if (seg == SlruSegment.Protected) {
                _.protected.moveToFront(lslot);
                if (existing := _.protected.get(lslot)) {
                    const prev = existing.value;
                    * = _.protected.set(lslot, SlruNode<V> { key: existing.key, hash: hash, value: value });
                    _.stats.recordUpdate();
                    return prev;
                }
            } else {
                if (existing := _.probationary.remove(lslot)) {
                    const prev = existing.value;
                    while (_.protected.len() >= _.protected_cap) {
                        _.demoteProtectedLru();
                    }
                    const new_slot = _.protected.pushFront(SlruNode<V> { key: existing.key, hash: hash, value: value });
                    _.index.ptr[pos].segment = SlruSegment.Protected;
                    _.index.ptr[pos].list_slot = new_slot;
                    _.promotions += 1;
                    _.stats.recordUpdate();
                    return prev;
                }
            }
        }
        while (_.probationary.len() >= _.probationary_cap) {
            _.evictProbationaryLru();
        }
        const live = _.len();
        if ((live + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (live * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return null;
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.probationary.pushFront(SlruNode<V> { key: owned_key, hash: hash, value: value });
        if (lslot == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return null;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == SlruIdxState.Empty || st == SlruIdxState.Tombstone) {
                if (st == SlruIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = SlruIdxSlot {
                    state: SlruIdxState.Occupied,
                    hash: hash,
                    segment: SlruSegment.Probationary,
                    list_slot: lslot,
                };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.len();
        return null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const seg = _.index.ptr[pos].segment;
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = SlruIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (seg == SlruSegment.Probationary) {
                if (node := _.probationary.remove(lslot)) {
                    freeKeyBytes(node.key);
                    _.stats.recordRemoval();
                    _.stats.current_len = _.len();
                    return node.value;
                }
            } else {
                if (node := _.protected.remove(lslot)) {
                    freeKeyBytes(node.key);
                    _.stats.recordRemoval();
                    _.stats.current_len = _.len();
                    return node.value;
                }
            }
        }
        return null;
    }

    pub fn len(): usize { return _.probationary.len() + _.protected.len(); }
    pub fn capacity(): usize { return _.probationary_cap + _.protected_cap; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }

    pub fn slruStats(): SlruStats {
        let m = _.stats;
        m.current_len = _.len();
        m.capacity = _.capacity();
        return SlruStats {
            probationary_len: _.probationary.len(),
            protected_len: _.protected.len(),
            probationary_cap: _.probationary_cap,
            protected_cap: _.protected_cap,
            promotions: _.promotions,
            demotions: _.demotions,
            metrics: m,
        };
    }
}

// ============================================================================
// ClockCache<V> — Second-Chance Circular Ring Eviction Cache
// ============================================================================

struct ClockSlot<V> {
    pub occupied: bool,
    pub referenced: bool,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,

    pub static fn empty(): ClockSlot<V> {
        let e: [0]u8 = [];
        return ClockSlot<V> {
            occupied: false,
            referenced: false,
            hash: 0,
            key: e[0..0],
            value: null,
        };
    }
}

/// Fixed-ring Second-Chance (CLOCK) cache with O(1) amortized eviction and zero pointer chasing.
pub struct ClockCache<V> {
    pub ring: CacheVec<ClockSlot<V> >,
    pub hand: usize,
    pub count: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): ClockCache<V> {
        const eff: usize = if (size > 0) size else 1;
        let vec = CacheVec<ClockSlot<V> >.withCapacity(eff);
        let i: usize = 0;
        while (i < eff) {
            * = vec.push(ClockSlot<V>.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff;
        return ClockCache<V> {
            ring: vec,
            hand: 0,
            count: 0,
            max_size: eff,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.ring.len) {
            if (_.ring.ptr[i].occupied) freeKeyBytes(_.ring.ptr[i].key);
            i += 1;
        }
        _.ring.deinit();
        _.count = 0;
    }

    fn findSlot(key: []const u8, hash: u64): usize? {
        let i: usize = 0;
        while (i < _.ring.len) {
            if (_.ring.ptr[i].occupied && _.ring.ptr[i].hash == hash && keysEqual(_.ring.ptr[i].key, key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            _.ring.ptr[idx].referenced = true;
            _.stats.recordHit();
            return _.ring.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const prev = _.ring.ptr[idx].value;
            _.ring.ptr[idx].value = value;
            _.ring.ptr[idx].referenced = true;
            _.stats.recordUpdate();
            return prev;
        }
        // Advance clock hand until an empty or unreferenced slot is found.
        while (true) {
            const cur = _.hand;
            _.hand = (_.hand + 1) % _.max_size;
            if (!_.ring.ptr[cur].occupied) {
                const kcopy = cloneKeyBytes(key) catch return null;
                _.ring.ptr[cur] = ClockSlot<V> {
                    occupied: true,
                    referenced: true,
                    hash: hash,
                    key: kcopy,
                    value: value,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (!_.ring.ptr[cur].referenced) {
                const kcopy = cloneKeyBytes(key) catch return null;
                freeKeyBytes(_.ring.ptr[cur].key);
                _.ring.ptr[cur] = ClockSlot<V> {
                    occupied: true,
                    referenced: true,
                    hash: hash,
                    key: kcopy,
                    value: value,
                };
                _.stats.recordEviction();
                _.stats.recordInsert();
                return null;
            }
            _.ring.ptr[cur].referenced = false;
        }
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const prev = _.ring.ptr[idx].value;
            freeKeyBytes(_.ring.ptr[idx].key);
            _.ring.ptr[idx] = ClockSlot<V>.empty();
            _.count -= 1;
            _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    pub fn len(): usize { return _.count; }
    pub fn capacity(): usize { return _.max_size; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn evictions(): u64 { return _.stats.evictions; }
}

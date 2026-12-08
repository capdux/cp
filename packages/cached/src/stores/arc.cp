// Adaptive Replacement Cache (`ArcCache<V>`) and Two-Queue Cache (`TwoQueueCache<V>`)
// Self-tuning recency vs frequency eviction using dual LRU lists and ghost hash sets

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
// GhostHashSet — Bounded LRU of Key Hashes for ARC Ghost Lists (B1 / B2)
// ============================================================================

enum GhostIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct GhostIdxSlot {
    pub state: GhostIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): GhostIdxSlot {
        return GhostIdxSlot {
            state: GhostIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

/// Bounded LRU set of 64-bit key hashes used as ARC ghost directories (`B1` and `B2`).
pub struct GhostHashSet {
    pub list: LRUList<u64>,
    pub index: CacheVec<GhostIdxSlot>,
    pub tombstones: usize,
    pub max_size: usize,

    pub static fn withSize(max_size: usize): GhostHashSet {
        const eff: usize = if (max_size > 0) max_size else 1;
        const cap = tableCapacityFor(eff);
        let idx_vec = CacheVec<GhostIdxSlot>.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = idx_vec.push(GhostIdxSlot.empty());
            i += 1;
        }
        return GhostHashSet {
            list: LRUList<u64>.withCapacity(eff),
            index: idx_vec,
            tombstones: 0,
            max_size: eff,
        };
    }

    pub fn deinit(*_) {
        _.list.deinit();
        _.index.deinit();
        _.tombstones = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_idx = CacheVec<GhostIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(GhostIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == GhostIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == GhostIdxState.Occupied) {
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

    fn findPos(hash: u64): usize? {
        if (_.index.len == 0) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == GhostIdxState.Empty) return null;
            if (st == GhostIdxState.Occupied && _.index.ptr[pos].hash == hash) return pos;
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn contains(hash: u64): bool {
        return _.findPos(hash) != null;
    }

    pub fn remove(*_, hash: u64): bool {
        if (pos := _.findPos(hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = GhostIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            * = _.list.remove(lslot);
            return true;
        }
        return false;
    }

    pub fn popLru(*_): u64? {
        if (back := _.list.backIndex()) {
            if (h := _.list.remove(back)) {
                if (pos := _.findPos(h)) {
                    _.index.ptr[pos].state = GhostIdxState.Tombstone;
                    _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                    _.tombstones += 1;
                }
                return h;
            }
        }
        return null;
    }

    pub fn insert(*_, hash: u64) {
        if (pos := _.findPos(hash)) {
            _.list.moveToFront(_.index.ptr[pos].list_slot);
            return;
        }
        while (_.list.len() >= _.max_size) {
            if (_.popLru() == null) break;
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehash(next_cap)) return;
        }
        const lslot = _.list.pushFront(hash);
        if (lslot == INVALID_SLOT_INDEX) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == GhostIdxState.Empty || st == GhostIdxState.Tombstone) {
                if (st == GhostIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = GhostIdxSlot {
                    state: GhostIdxState.Occupied,
                    hash: hash,
                    list_slot: lslot,
                };
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    pub fn clear(*_) {
        _.list.clear();
        let i: usize = 0;
        while (i < _.index.len) {
            _.index.ptr[i] = GhostIdxSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
    }

    pub fn len(): usize {
        return _.list.len();
    }
}

// ============================================================================
// ArcCache<V> — Adaptive Replacement Cache (Megiddo & Modha)
// ============================================================================

enum ArcListKind: u8 {
    T1 = 0,
    T2 = 1,
}

struct ArcIndexSlot {
    pub state: GhostIdxState,
    pub hash: u64,
    pub list_kind: ArcListKind,
    pub list_slot: usize,

    pub static fn empty(): ArcIndexSlot {
        return ArcIndexSlot {
            state: GhostIdxState.Empty,
            hash: 0,
            list_kind: ArcListKind.T1,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct ArcNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
}

/// Telemetry specific to `ArcCache<V>`.
pub struct ArcStats {
    pub t1_len: usize,
    pub t2_len: usize,
    pub b1_len: usize,
    pub b2_len: usize,
    pub target_t1_size: usize,
    pub b1_ghost_hits: u64,
    pub b2_ghost_hits: u64,
    pub promotions_to_t2: u64,
    pub metrics: CacheMetrics,
}

/// Self-tuning Adaptive Replacement Cache balancing recency (`T1`) and frequency (`T2`)
/// using ghost history lists (`B1`, `B2`) and a continuously adapted split parameter `p`.
pub struct ArcCache<V> {
    pub t1: LRUList<ArcNode<V> >,
    pub t2: LRUList<ArcNode<V> >,
    pub b1: GhostHashSet,
    pub b2: GhostHashSet,
    pub index: CacheVec<ArcIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub target_p: usize,
    pub b1_ghost_hits: u64,
    pub b2_ghost_hits: u64,
    pub promotions_to_t2: u64,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): ArcCache<V> {
        const eff: usize = if (size > 0) size else 2;
        const cap = tableCapacityFor(eff);
        let idx_vec = CacheVec<ArcIndexSlot>.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = idx_vec.push(ArcIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff;
        return ArcCache<V> {
            t1: LRUList<ArcNode<V> >.withCapacity(eff),
            t2: LRUList<ArcNode<V> >.withCapacity(eff),
            b1: GhostHashSet.withSize(eff),
            b2: GhostHashSet.withSize(eff),
            index: idx_vec,
            tombstones: 0,
            max_size: eff,
            target_p: eff / 2,
            b1_ghost_hits: 0,
            b2_ghost_hits: 0,
            promotions_to_t2: 0,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
    }

    pub fn deinit(*_) {
        let idx1 = _.t1.front();
        while (_.t1.entries.len >= 2 && idx1 != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.t1.entries.ptr[idx1].next;
            if (node := _.t1.entries.ptr[idx1].value) freeKeyBytes(node.key);
            idx1 = nxt;
        }
        let idx2 = _.t2.front();
        while (_.t2.entries.len >= 2 && idx2 != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.t2.entries.ptr[idx2].next;
            if (node := _.t2.entries.ptr[idx2].value) freeKeyBytes(node.key);
            idx2 = nxt;
        }
        _.t1.deinit();
        _.t2.deinit();
        _.b1.deinit();
        _.b2.deinit();
        _.index.deinit();
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<ArcIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(ArcIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == GhostIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == GhostIdxState.Occupied) {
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
            if (st == GhostIdxState.Empty) return null;
            if (st == GhostIdxState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].list_slot;
                if (_.index.ptr[pos].list_kind == ArcListKind.T1) {
                    if (node := _.t1.get(lslot)) {
                        if (keysEqual(node.key, key)) return pos;
                    }
                } else {
                    if (node := _.t2.get(lslot)) {
                        if (keysEqual(node.key, key)) return pos;
                    }
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn removeIndexBySlot(*_, hash: u64, kind: ArcListKind, lslot: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            if (_.index.ptr[pos].state == GhostIdxState.Empty) return;
            if (_.index.ptr[pos].state == GhostIdxState.Occupied &&
                _.index.ptr[pos].list_kind == kind &&
                _.index.ptr[pos].list_slot == lslot)
            {
                _.index.ptr[pos].state = GhostIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn insertIndex(*_, hash: u64, kind: ArcListKind, lslot: usize): bool {
        const live = _.t1.len() + _.t2.len();
        if ((live + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (live * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return false;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == GhostIdxState.Empty || st == GhostIdxState.Tombstone) {
                if (st == GhostIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = ArcIndexSlot {
                    state: GhostIdxState.Occupied,
                    hash: hash,
                    list_kind: kind,
                    list_slot: lslot,
                };
                return true;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    fn replace(*_, in_b2: bool) {
        const t1_len = _.t1.len();
        const evict_from_t1 = t1_len > 0 &&
            ((t1_len > _.target_p) || (in_b2 && t1_len == _.target_p) || _.t2.isEmpty());
        if (evict_from_t1) {
            if (back := _.t1.backIndex()) {
                if (node := _.t1.remove(back)) {
                    _.removeIndexBySlot(node.hash, ArcListKind.T1, back);
                    _.b1.insert(node.hash);
                    freeKeyBytes(node.key);
                    _.stats.recordEviction();
                }
            }
        } else {
            if (back := _.t2.backIndex()) {
                if (node := _.t2.remove(back)) {
                    _.removeIndexBySlot(node.hash, ArcListKind.T2, back);
                    _.b2.insert(node.hash);
                    freeKeyBytes(node.key);
                    _.stats.recordEviction();
                }
            }
        }
    }

    /// Reads `key`. Hits in `T1` are promoted to `T2`; hits in `T2` move to `T2` MRU.
    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const kind = _.index.ptr[pos].list_kind;
            const lslot = _.index.ptr[pos].list_slot;
            _.stats.recordHit();
            if (kind == ArcListKind.T2) {
                _.t2.moveToFront(lslot);
                if (node := _.t2.get(lslot)) return node.value;
                return null;
            }
            // Promote from T1 -> T2
            if (node := _.t1.remove(lslot)) {
                const new_slot = _.t2.pushFront(node);
                if (new_slot != INVALID_SLOT_INDEX) {
                    _.index.ptr[pos].list_kind = ArcListKind.T2;
                    _.index.ptr[pos].list_slot = new_slot;
                    _.promotions_to_t2 += 1;
                }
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
            if (_.index.ptr[pos].list_kind == ArcListKind.T1) {
                if (node := _.t1.get(lslot)) return node.value;
            } else {
                if (node := _.t2.get(lslot)) return node.value;
            }
        }
        return null;
    }

    /// Inserts or updates `key` -> `value`, adapting `target_p` on `B1`/`B2` ghost hits.
    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const kind = _.index.ptr[pos].list_kind;
            const lslot = _.index.ptr[pos].list_slot;
            if (kind == ArcListKind.T2) {
                _.t2.moveToFront(lslot);
                if (existing := _.t2.get(lslot)) {
                    const prev = existing.value;
                    * = _.t2.set(lslot, ArcNode<V> { key: existing.key, hash: hash, value: value });
                    _.stats.recordUpdate();
                    return prev;
                }
            } else {
                if (existing := _.t1.remove(lslot)) {
                    const prev = existing.value;
                    const new_slot = _.t2.pushFront(ArcNode<V> { key: existing.key, hash: hash, value: value });
                    _.index.ptr[pos].list_kind = ArcListKind.T2;
                    _.index.ptr[pos].list_slot = new_slot;
                    _.promotions_to_t2 += 1;
                    _.stats.recordUpdate();
                    return prev;
                }
            }
        }
        // Check ghost lists B1 and B2 to adapt target_p
        if (_.b1.remove(hash)) {
            _.b1_ghost_hits += 1;
            const delta: usize = if (_.b1.len() >= _.b2.len() || _.b1.len() == 0) 1 else (_.b2.len() / _.b1.len());
            _.target_p = if (_.target_p + delta <= _.max_size) (_.target_p + delta) else _.max_size;
            if ((_.t1.len() + _.t2.len()) >= _.max_size) {
                _.replace(false);
            }
            const owned_key = cloneKeyBytes(key) catch return null;
            const lslot = _.t2.pushFront(ArcNode<V> { key: owned_key, hash: hash, value: value });
            if (lslot == INVALID_SLOT_INDEX || !_.insertIndex(hash, ArcListKind.T2, lslot)) {
                freeKeyBytes(owned_key);
                return null;
            }
            _.stats.recordInsert();
            _.stats.current_len = _.len();
            return null;
        }
        if (_.b2.remove(hash)) {
            _.b2_ghost_hits += 1;
            const delta: usize = if (_.b2.len() >= _.b1.len() || _.b2.len() == 0) 1 else (_.b1.len() / _.b2.len());
            _.target_p = if (_.target_p > delta) (_.target_p - delta) else 0;
            if ((_.t1.len() + _.t2.len()) >= _.max_size) {
                _.replace(true);
            }
            const owned_key = cloneKeyBytes(key) catch return null;
            const lslot = _.t2.pushFront(ArcNode<V> { key: owned_key, hash: hash, value: value });
            if (lslot == INVALID_SLOT_INDEX || !_.insertIndex(hash, ArcListKind.T2, lslot)) {
                freeKeyBytes(owned_key);
                return null;
            }
            _.stats.recordInsert();
            _.stats.current_len = _.len();
            return null;
        }
        // Brand new key -> insert into T1
        while ((_.t1.len() + _.t2.len()) >= _.max_size) {
            _.replace(false);
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.t1.pushFront(ArcNode<V> { key: owned_key, hash: hash, value: value });
        if (lslot == INVALID_SLOT_INDEX || !_.insertIndex(hash, ArcListKind.T1, lslot)) {
            freeKeyBytes(owned_key);
            return null;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.len();
        return null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const kind = _.index.ptr[pos].list_kind;
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = GhostIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (kind == ArcListKind.T1) {
                if (node := _.t1.remove(lslot)) {
                    freeKeyBytes(node.key);
                    _.stats.recordRemoval();
                    _.stats.current_len = _.len();
                    return node.value;
                }
            } else {
                if (node := _.t2.remove(lslot)) {
                    freeKeyBytes(node.key);
                    _.stats.recordRemoval();
                    _.stats.current_len = _.len();
                    return node.value;
                }
            }
        }
        return null;
    }

    pub fn clear(*_) {
        let idx1 = _.t1.front();
        while (_.t1.entries.len >= 2 && idx1 != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.t1.entries.ptr[idx1].next;
            if (node := _.t1.entries.ptr[idx1].value) freeKeyBytes(node.key);
            idx1 = nxt;
        }
        let idx2 = _.t2.front();
        while (_.t2.entries.len >= 2 && idx2 != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.t2.entries.ptr[idx2].next;
            if (node := _.t2.entries.ptr[idx2].value) freeKeyBytes(node.key);
            idx2 = nxt;
        }
        _.t1.clear();
        _.t2.clear();
        _.b1.clear();
        _.b2.clear();
        let i: usize = 0;
        while (i < _.index.len) {
            _.index.ptr[i] = ArcIndexSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.t1.len() + _.t2.len(); }
    pub fn capacity(): usize { return _.max_size; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }

    pub fn arcStats(): ArcStats {
        let m = _.stats;
        m.current_len = _.len();
        m.capacity = _.max_size;
        return ArcStats {
            t1_len: _.t1.len(),
            t2_len: _.t2.len(),
            b1_len: _.b1.len(),
            b2_len: _.b2.len(),
            target_t1_size: _.target_p,
            b1_ghost_hits: _.b1_ghost_hits,
            b2_ghost_hits: _.b2_ghost_hits,
            promotions_to_t2: _.promotions_to_t2,
            metrics: m,
        };
    }
}

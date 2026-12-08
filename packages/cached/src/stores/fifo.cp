// FIFO and SIEVE (visited-bit hand sweep) scan-resistant bounded caches

import {
    BuildError,
    CacheCapabilities,
    CacheMetrics,
    CacheVec,
    INVALID_SLOT_INDEX,
    KeyHasher,
    KeyValuePair,
    Return,
    SetMaxSizeError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

// ============================================================================
// Shared Index Slot
// ============================================================================

enum QueueIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct QueueIdxSlot {
    pub state: QueueIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): QueueIdxSlot {
        return QueueIdxSlot {
            state: QueueIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct FifoNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
}

struct SieveNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
    pub visited: bool,
}

// ============================================================================
// FifoCache<V> — Strict Insertion-Order Eviction Cache
// ============================================================================

/// Bounded First-In-First-Out cache. Reads do NOT alter eviction order (zero list mutation on hit).
pub struct FifoCache<V> {
    pub list: LRUList<FifoNode<V> >,
    pub index: CacheVec<QueueIdxSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): FifoCache<V> {
        const eff: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(eff);
        let idx_vec = CacheVec<QueueIdxSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(QueueIdxSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff;
        return FifoCache<V> {
            list: LRUList<FifoNode<V> >.withCapacity(eff),
            index: idx_vec,
            tombstones: 0,
            max_size: eff,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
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

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<QueueIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(QueueIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == QueueIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == QueueIdxState.Occupied) {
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
            if (st == QueueIdxState.Empty) return null;
            if (st == QueueIdxState.Occupied && _.index.ptr[pos].hash == hash) {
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
            if (_.index.ptr[pos].state == QueueIdxState.Empty) return;
            if (_.index.ptr[pos].state == QueueIdxState.Occupied && _.index.ptr[pos].list_slot == lslot) {
                _.index.ptr[pos].state = QueueIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    pub fn evictOldest(*_): V? {
        if (back := _.list.backIndex()) {
            if (node := _.list.remove(back)) {
                _.removeIndexBySlot(node.hash, back);
                freeKeyBytes(node.key);
                _.stats.recordEviction();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.stats.recordHit();
            if (node := _.list.get(lslot)) return node.value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn peek(key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) return node.value;
        }
        return null;
    }

    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (existing := _.list.get(lslot)) {
                const prev = existing.value;
                * = _.list.set(lslot, FifoNode<V> { key: existing.key, hash: existing.hash, value: value });
                _.stats.recordUpdate();
                return prev;
            }
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictOldest() == null) break;
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return null;
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.list.pushFront(FifoNode<V> { key: owned_key, hash: hash, value: value });
        if (lslot == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return null;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == QueueIdxState.Empty || st == QueueIdxState.Tombstone) {
                if (st == QueueIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = QueueIdxSlot { state: QueueIdxState.Occupied, hash: hash, list_slot: lslot };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = QueueIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                freeKeyBytes(node.key);
                _.stats.recordRemoval();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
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
            _.index.ptr[i] = QueueIdxSlot.empty();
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
}

// ============================================================================
// SieveCache<V> — SIEVE Eviction Algorithm (NSDI '24)
// ============================================================================

/// Bounded cache using the SIEVE eviction algorithm:
/// - Cache hits only set `visited = true` (zero pointer/list relinking on hit!)
/// - A sweeping eviction `hand` moves from tail toward head, clearing `visited` bits and
///   evicting the first unvisited entry it encounters (lazy promotion + quick demotion).
pub struct SieveCache<V> {
    pub list: LRUList<SieveNode<V> >,
    pub index: CacheVec<QueueIdxSlot>,
    pub hand: usize,
    pub tombstones: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): SieveCache<V> {
        const eff: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(eff);
        let idx_vec = CacheVec<QueueIdxSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(QueueIdxSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff;
        return SieveCache<V> {
            list: LRUList<SieveNode<V> >.withCapacity(eff),
            index: idx_vec,
            hand: LRU_OCCUPIED_SENTINEL,
            tombstones: 0,
            max_size: eff,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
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
        _.hand = LRU_OCCUPIED_SENTINEL;
        _.tombstones = 0;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<QueueIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(QueueIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == QueueIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == QueueIdxState.Occupied) {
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
            if (st == QueueIdxState.Empty) return null;
            if (st == QueueIdxState.Occupied && _.index.ptr[pos].hash == hash) {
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
            if (_.index.ptr[pos].state == QueueIdxState.Empty) return;
            if (_.index.ptr[pos].state == QueueIdxState.Occupied && _.index.ptr[pos].list_slot == lslot) {
                _.index.ptr[pos].state = QueueIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    /// Runs the SIEVE hand sweep to evict one unvisited entry.
    pub fn evictOne(*_): V? {
        if (_.list.isEmpty()) return null;
        let cur = if (_.hand == LRU_OCCUPIED_SENTINEL || !_.list.isValidSlot(_.hand))
            _.list.back()
        else
            _.hand;
        let steps: usize = 0;
        const max_steps = _.list.len() * 2 + 2;
        while (steps < max_steps && cur != LRU_OCCUPIED_SENTINEL) {
            const prv = _.list.entries.ptr[cur].prev;
            if (node := _.list.get(cur)) {
                if (!node.visited) {
                    _.hand = prv;
                    if (removed := _.list.remove(cur)) {
                        _.removeIndexBySlot(removed.hash, cur);
                        freeKeyBytes(removed.key);
                        _.stats.recordEviction();
                        _.stats.current_len = _.list.len();
                        return removed.value;
                    }
                    return null;
                }
                * = _.list.set(cur, SieveNode<V> {
                    key: node.key,
                    hash: node.hash,
                    value: node.value,
                    visited: false,
                });
            }
            cur = if (prv == LRU_OCCUPIED_SENTINEL) _.list.back() else prv;
            steps += 1;
        }
        return null;
    }

    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.stats.recordHit();
            if (node := _.list.get(lslot)) {
                if (!node.visited) {
                    * = _.list.set(lslot, SieveNode<V> {
                        key: node.key,
                        hash: node.hash,
                        value: node.value,
                        visited: true,
                    });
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
            if (node := _.list.get(lslot)) return node.value;
        }
        return null;
    }

    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (existing := _.list.get(lslot)) {
                const prev = existing.value;
                * = _.list.set(lslot, SieveNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                    visited: true,
                });
                _.stats.recordUpdate();
                return prev;
            }
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictOne() == null) break;
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return null;
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.list.pushFront(SieveNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
            visited: false,
        });
        if (lslot == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return null;
        }
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == QueueIdxState.Empty || st == QueueIdxState.Tombstone) {
                if (st == QueueIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = QueueIdxSlot { state: QueueIdxState.Occupied, hash: hash, list_slot: lslot };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (_.hand == lslot) {
                _.hand = _.list.entries.ptr[lslot].prev;
            }
            _.index.ptr[pos].state = QueueIdxState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                freeKeyBytes(node.key);
                _.stats.recordRemoval();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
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
            _.index.ptr[i] = QueueIdxSlot.empty();
            i += 1;
        }
        _.hand = LRU_OCCUPIED_SENTINEL;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.list.len(); }
    pub fn capacity(): usize { return _.max_size; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn evictions(): u64 { return _.stats.evictions; }
}

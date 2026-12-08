// Frequency-based caches: 4-bit Count-Min Sketch, Doorkeeper Bloom filter, LFU & W-TinyLFU caches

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
    nextPowerOfTwo,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

// ============================================================================
// CountMinSketch4 — 4-Bit Frequency Sketch with Periodic Aging (Halving)
// ============================================================================

/// Compact 4-bit Count-Min Sketch (4 hash rows, 2 counters per byte) used for W-TinyLFU admission.
/// Automatically halves all counters when `additions >= reset_threshold` so stale hot keys decay.
pub struct CountMinSketch4 {
    pub table: CacheVec<u8>,
    pub width: usize,
    pub mask: usize,
    pub additions: u64,
    pub reset_threshold: u64,
    pub resets: u64,

    pub static fn withCapacity(expected_items: usize): CountMinSketch4 {
        const w = nextPowerOfTwo(if (expected_items > 16) expected_items else 16, 16);
        const bytes_per_row = (w + 1) / 2;
        const total_bytes = bytes_per_row * 4;
        let vec = CacheVec<u8>.withCapacity(total_bytes);
        let i: usize = 0;
        while (i < total_bytes) {
            * = vec.push(0);
            i += 1;
        }
        return CountMinSketch4 {
            table: vec,
            width: w,
            mask: w - 1,
            additions: 0,
            reset_threshold: (w as u64) * 10,
            resets: 0,
        };
    }

    pub fn deinit(*_) {
        _.table.deinit();
        _.width = 0;
        _.mask = 0;
    }

    fn rowOffset(row: usize): usize {
        return row * ((_.width + 1) / 2);
    }

    fn hashRow(key_hash: u64, row: usize): usize {
        const seed: u64 = ((row as u64) + 1) *% 0x9e37_79b9_7f4a_7c15;
        let x = key_hash ^ seed;
        x = (x ^ (x >> 30)) *% 0xbf58_476d_1ce4_e5b9;
        x = x ^ (x >> 27);
        return (x as usize) & _.mask;
    }

    fn readCounter(row: usize, col: usize): u8 {
        const byte_idx = _.rowOffset(row) + (col >> 1);
        if (byte_idx >= _.table.len) return 0;
        const b = _.table.ptr[byte_idx];
        if ((col & 1) == 0) {
            return b & 0x0f;
        }
        return (b >> 4) & 0x0f;
    }

    fn incCounter(*_, row: usize, col: usize): u8 {
        const byte_idx = _.rowOffset(row) + (col >> 1);
        if (byte_idx >= _.table.len) return 0;
        const b = _.table.ptr[byte_idx];
        if ((col & 1) == 0) {
            const cur = b & 0x0f;
            if (cur < 15) {
                _.table.ptr[byte_idx] = (b & 0xf0) | (cur + 1);
                return cur + 1;
            }
            return 15;
        }
        const cur = (b >> 4) & 0x0f;
        if (cur < 15) {
            _.table.ptr[byte_idx] = (b & 0x0f) | ((cur + 1) << 4);
            return cur + 1;
        }
        return 15;
    }

    /// Halves every 4-bit counter in place to age out historical frequency spikes.
    pub fn resetAging(*_) {
        let i: usize = 0;
        while (i < _.table.len) {
            const b = _.table.ptr[i];
            const lo = (b & 0x0f) >> 1;
            const hi = ((b >> 4) & 0x0f) >> 1;
            _.table.ptr[i] = lo | (hi << 4);
            i += 1;
        }
        _.additions = _.additions >> 1;
        _.resets += 1;
    }

    /// Increments the frequency estimate for `key_hash` and returns the new estimated count (0..15).
    pub fn increment(*_, key_hash: u64): u8 {
        let min_val: u8 = 15;
        let r: usize = 0;
        while (r < 4) {
            const col = _.hashRow(key_hash, r);
            const v = _.incCounter(r, col);
            if (v < min_val) min_val = v;
            r += 1;
        }
        _.additions += 1;
        if (_.additions >= _.reset_threshold) {
            _.resetAging();
        }
        return min_val;
    }

    /// Returns the estimated access frequency for `key_hash` in `[0, 15]`.
    pub fn estimate(key_hash: u64): u8 {
        let min_val: u8 = 15;
        let r: usize = 0;
        while (r < 4) {
            const col = _.hashRow(key_hash, r);
            const v = _.readCounter(r, col);
            if (v < min_val) min_val = v;
            r += 1;
        }
        return min_val;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.table.len) {
            _.table.ptr[i] = 0;
            i += 1;
        }
        _.additions = 0;
    }
}

// ============================================================================
// Doorkeeper — Compact 2-Hash Bloom Filter for One-Hit-Wonder Filtering
// ============================================================================

/// Lightweight 2-hash Bloom filter preventing one-hit-wonders from polluting the frequency sketch.
pub struct Doorkeeper {
    pub bits: CacheVec<u64>,
    pub bit_mask: usize,
    pub insertions: usize,
    pub max_insertions: usize,

    pub static fn withCapacity(expected_items: usize): Doorkeeper {
        const num_bits = nextPowerOfTwo(if (expected_items > 64) (expected_items * 8) else 512, 512);
        const words = num_bits / 64;
        let vec = CacheVec<u64>.withCapacity(words);
        let i: usize = 0;
        while (i < words) {
            * = vec.push(0);
            i += 1;
        }
        return Doorkeeper {
            bits: vec,
            bit_mask: num_bits - 1,
            insertions: 0,
            max_insertions: if (expected_items > 16) expected_items else 16,
        };
    }

    pub fn deinit(*_) {
        _.bits.deinit();
        _.insertions = 0;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.bits.len) {
            _.bits.ptr[i] = 0;
            i += 1;
        }
        _.insertions = 0;
    }

    fn setBit(*_, bit_idx: usize): bool {
        const word = bit_idx >> 6;
        const shift: u6 = (bit_idx & 63) as u6;
        const idx_mask: u64 = (@as(u64, 1)) << shift;
        const was_set = (_.bits.ptr[word] & idx_mask) != 0;
        _.bits.ptr[word] = _.bits.ptr[word] | idx_mask;
        return was_set;
    }

    fn testBit(bit_idx: usize): bool {
        const word = bit_idx >> 6;
        const shift: u6 = (bit_idx & 63) as u6;
        const idx_mask: u64 = (@as(u64, 1)) << shift;
        return (_.bits.ptr[word] & idx_mask) != 0;
    }

    /// Inserts `key_hash` and returns `true` if it was ALREADY present in the doorkeeper.
    pub fn insertAndCheck(*_, key_hash: u64): bool {
        if (_.insertions >= _.max_insertions) {
            _.clear();
        }
        const b1 = (key_hash as usize) & _.bit_mask;
        const b2 = ((key_hash >> 32) as usize) & _.bit_mask;
        const w1 = _.setBit(b1);
        const w2 = _.setBit(b2);
        if (!w1 || !w2) {
            _.insertions += 1;
            return false;
        }
        return true;
    }

    pub fn contains(key_hash: u64): bool {
        const b1 = (key_hash as usize) & _.bit_mask;
        const b2 = ((key_hash >> 32) as usize) & _.bit_mask;
        return _.testBit(b1) && _.testBit(b2);
    }
}

// ============================================================================
// TinyLfuCache<V> — Frequency-Admitted Bounded LRU Cache
// ============================================================================

enum LfuIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct LfuIdxSlot {
    pub state: LfuIdxState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): LfuIdxSlot {
        return LfuIdxSlot {
            state: LfuIdxState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct LfuNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
    pub hits: u64,
}

/// Frequency-admitted bounded cache combining `LRUList`, `Doorkeeper`, and `CountMinSketch4`.
///
/// When full, a candidate key is admitted only if its estimated frequency (sketch + doorkeeper)
/// is >= the LRU victim's estimated frequency, protecting hot working sets from one-off scans.
pub struct TinyLfuCache<V> {
    pub list: LRUList<LfuNode<V> >,
    pub index: CacheVec<LfuIdxSlot>,
    pub sketch: CountMinSketch4,
    pub doorkeeper: Doorkeeper,
    pub tombstones: usize,
    pub max_size: usize,
    pub admissions_rejected: u64,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): TinyLfuCache<V> {
        const eff: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(eff);
        let idx_vec = CacheVec<LfuIdxSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(LfuIdxSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = eff;
        return TinyLfuCache<V> {
            list: LRUList<LfuNode<V> >.withCapacity(eff),
            index: idx_vec,
            sketch: CountMinSketch4.withCapacity(eff * 4),
            doorkeeper: Doorkeeper.withCapacity(eff * 2),
            tombstones: 0,
            max_size: eff,
            admissions_rejected: 0,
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
        _.sketch.deinit();
        _.doorkeeper.deinit();
        _.tombstones = 0;
    }

    fn recordFrequency(*_, hash: u64): u8 {
        if (_.doorkeeper.insertAndCheck(hash)) {
            return _.sketch.increment(hash);
        }
        return 1;
    }

    fn estimateFrequency(hash: u64): u8 {
        const base = _.sketch.estimate(hash);
        const dk: u8 = if (_.doorkeeper.contains(hash)) 1 else 0;
        const sum = (base as u16) + (dk as u16);
        return if (sum > 15) 15 else (sum as u8);
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<LfuIdxSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(LfuIdxSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == LfuIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == LfuIdxState.Occupied) {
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
            if (st == LfuIdxState.Empty) return null;
            if (st == LfuIdxState.Occupied && _.index.ptr[pos].hash == hash) {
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
            if (_.index.ptr[pos].state == LfuIdxState.Empty) return;
            if (_.index.ptr[pos].state == LfuIdxState.Occupied && _.index.ptr[pos].list_slot == lslot) {
                _.index.ptr[pos].state = LfuIdxState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        * = _.recordFrequency(hash);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            _.stats.recordHit();
            if (node := _.list.get(lslot)) {
                * = _.list.set(lslot, LfuNode<V> {
                    key: node.key,
                    hash: node.hash,
                    value: node.value,
                    hits: node.hits + 1,
                });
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

    /// Inserts `key` -> `value` subject to TinyLFU frequency admission when at capacity.
    /// Returns `true` if admitted/updated, `false` if rejected by the frequency filter.
    pub fn setAdmitted(*_, key: []const u8, value: V): bool {
        const hash = _.hasher.hashBytes(key);
        const cand_freq = _.recordFrequency(hash);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                * = _.list.set(lslot, LfuNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                    hits: existing.hits + 1,
                });
                _.stats.recordUpdate();
                return true;
            }
        }
        if (_.list.len() >= _.max_size) {
            if (back_slot := _.list.backIndex()) {
                if (victim := _.list.get(back_slot)) {
                    const victim_freq = _.estimateFrequency(victim.hash);
                    if (cand_freq < victim_freq) {
                        _.admissions_rejected += 1;
                        return false;
                    }
                    if (removed := _.list.remove(back_slot)) {
                        _.removeIndexBySlot(removed.hash, back_slot);
                        freeKeyBytes(removed.key);
                        _.stats.recordEviction();
                    }
                }
            }
        }
        if ((_.list.len() + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.list.len() * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
            if (!_.rehashIndex(next_cap)) return false;
        }
        const owned_key = cloneKeyBytes(key) catch return false;
        const lslot = _.list.pushFront(LfuNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
            hits: 1,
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
            if (st == LfuIdxState.Empty || st == LfuIdxState.Tombstone) {
                if (st == LfuIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = LfuIdxSlot { state: LfuIdxState.Occupied, hash: hash, list_slot: lslot };
                break;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        _.stats.recordInsert();
        _.stats.current_len = _.list.len();
        return true;
    }

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = LfuIdxState.Tombstone;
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
            _.index.ptr[i] = LfuIdxSlot.empty();
            i += 1;
        }
        _.sketch.clear();
        _.doorkeeper.clear();
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.list.len(); }
    pub fn capacity(): usize { return _.max_size; }
    pub fn hits(): u64 { return _.stats.hits; }
    pub fn misses(): u64 { return _.stats.misses; }
    pub fn evictions(): u64 { return _.stats.evictions; }
    pub fn rejectedAdmissions(): u64 { return _.admissions_rejected; }
    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.list.len();
        m.capacity = _.max_size;
        return m;
    }
}

pub const LfuCache = TinyLfuCache;

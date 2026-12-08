// Bounded-capacity LRU cache stores (`LruCache<V>` / `SizedCache<V>`, `LruCacheU64<V>`, builders)
// Migrated from crates.io/cached@4.2.0 (src/stores/lru.rs)

import {
    BuildError,
    CacheCapabilities,
    CacheMetrics,
    CacheVec,
    INVALID_SLOT_INDEX,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    Return,
    SetMaxSizeError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";
import { LRUList, LRU_OCCUPIED_SENTINEL } from "../lru_list.cp";

const std = @import("std");

// ============================================================================
// Internal Entry & Index Table Slot Types
// ============================================================================

enum LruIndexState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct LruIndexSlot {
    pub state: LruIndexState,
    pub hash: u64,
    pub list_slot: usize,

    pub static fn empty(): LruIndexSlot {
        return LruIndexSlot {
            state: LruIndexState.Empty,
            hash: 0,
            list_slot: INVALID_SLOT_INDEX,
        };
    }
}

struct LruNode<V> {
    pub key: []u8,
    pub hash: u64,
    pub value: V,
}

struct LruNodeU64<V> {
    pub key: u64,
    pub value: V,
}

// ============================================================================
// LruCache<V> / SizedCache<V> — String-Keyed O(1) LRU Cache
// ============================================================================

/// Bounded-capacity Least-Recently-Used cache backed by `LRUList` + open-addressing hash index.
///
/// Mirrors `cached::stores::LruCache` (and classic `SizedCache`):
/// - O(1) `get`, `peek`, `set`, `remove`, `evictOldest`
/// - Dynamic `setSize` / `resize` that immediately evicts excess LRU entries
/// - Full `CacheMetrics` telemetry (hits, misses, evictions, inserts, updates, removals)
pub struct LruCache<V> {
    pub list: LRUList<LruNode<V> >,
    pub index: CacheVec<LruIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn new(size: usize): LruCache<V> {
        return LruCache<V>.withSize(size);
    }

    pub static fn withSize(size: usize): LruCache<V> {
        const effective_size: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(effective_size);
        let idx_vec = CacheVec<LruIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(LruIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = effective_size;
        return LruCache<V> {
            list: LRUList<LruNode<V> >.withCapacity(effective_size),
            index: idx_vec,
            tombstones: 0,
            max_size: effective_size,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
    }

    pub static fn tryWithSize(size: usize): LruCache<V> ! BuildError {
        if (size == 0) {
            return BuildError.ZeroMaxSize;
        }
        if (size > (1 << 36)) {
            return BuildError.CapacityOverflow;
        }
        return LruCache<V>.withSize(size);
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
        return CacheCapabilities.lru();
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<LruIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(LruIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == LruIndexState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == LruIndexState.Occupied) {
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
            if (st == LruIndexState.Empty) {
                return null;
            }
            if (st == LruIndexState.Occupied && _.index.ptr[pos].hash == hash) {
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
            if (st == LruIndexState.Empty || st == LruIndexState.Tombstone) {
                if (st == LruIndexState.Tombstone) {
                    _.tombstones -= 1;
                }
                _.index.ptr[pos] = LruIndexSlot {
                    state: LruIndexState.Occupied,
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
            if (st == LruIndexState.Empty) {
                return;
            }
            if (st == LruIndexState.Occupied && _.index.ptr[pos].list_slot == list_slot) {
                _.index.ptr[pos].state = LruIndexState.Tombstone;
                _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    /// Evicts the least-recently-used entry, returning its value if the cache was non-empty.
    pub fn evictOldest(*_): V? {
        if (back_slot := _.list.backIndex()) {
            if (node := _.list.remove(back_slot)) {
                _.removeIndexBySlot(node.hash, back_slot);
                freeKeyBytes(node.key);
                _.stats.recordEviction();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    /// Alias for `evictOldest`.
    pub fn evict(*_): V? {
        return _.evictOldest();
    }

    /// Evicts up to `n` least-recently-used entries, returning the count evicted.
    pub fn evictN(*_, n: usize): usize {
        let evicted: usize = 0;
        while (evicted < n && _.list.len() > 0) {
            if (_.evictOldest() != null) {
                evicted += 1;
            } else {
                break;
            }
        }
        return evicted;
    }

    /// Retrieves `key`, promoting it to MRU and updating hit/miss counters.
    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            _.stats.recordHit();
            if (node := _.list.get(lslot)) {
                return node.value;
            }
        }
        _.stats.recordMiss();
        return null;
    }

    /// Retrieves `key` with detailed hit/miss status, promoting to MRU on hit.
    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        if (val := _.get(key)) {
            return LookupResult<V>.hit(val, null);
        }
        return LookupResult<V>.miss();
    }

    /// Reads `key` without promoting its LRU recency or updating hit/miss counters.
    pub fn peek(key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                return node.value;
            }
        }
        return null;
    }

    /// Peeks at the most-recently-used value.
    pub fn peekMru(): V? {
        if (node := _.list.peekFront()) {
            return node.value;
        }
        return null;
    }

    /// Peeks at the least-recently-used value.
    pub fn peekLru(): V? {
        if (node := _.list.peekBack()) {
            return node.value;
        }
        return null;
    }

    /// Returns `true` if `key` is in the cache (does not promote or affect metrics).
    pub fn containsKey(key: []const u8): bool {
        const hash = _.hasher.hashBytes(key);
        return _.findIndexPos(key, hash) != null;
    }

    /// Inserts or updates `key` with `value`, promoting to MRU and evicting LRU if full.
    /// Returns the previous value if `key` already existed.
    pub fn set(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                const prev_val = existing.value;
                * = _.list.set(lslot, LruNode<V> {
                    key: existing.key,
                    hash: existing.hash,
                    value: value,
                });
                _.stats.recordUpdate();
                return prev_val;
            }
        }
        while (_.list.len() >= _.max_size) {
            if (_.evictOldest() == null) {
                break;
            }
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const lslot = _.list.pushFront(LruNode<V> {
            key: owned_key,
            hash: hash,
            value: value,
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

    /// Alias for `set`.
    pub fn insert(*_, key: []const u8, value: V): V? {
        return _.set(key, value);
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

    /// Removes `key` from the cache, returning its previous value if present.
    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = LruIndexState.Tombstone;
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

    /// Updates maximum capacity to `new_size`, immediately evicting excess LRU entries.
    /// Returns the number of entries evicted.
    pub fn setSize(*_, new_size: usize): usize ! SetMaxSizeError {
        if (new_size == 0) {
            return SetMaxSizeError.ZeroSize;
        }
        if (new_size > (1 << 36)) {
            return SetMaxSizeError.CapacityOverflow;
        }
        _.max_size = new_size;
        _.stats.capacity = new_size;
        let evicted: usize = 0;
        while (_.list.len() > _.max_size) {
            if (_.evictOldest() != null) {
                evicted += 1;
            } else {
                break;
            }
        }
        return evicted;
    }

    /// Alias for `setSize`.
    pub fn setMaxSize(*_, new_size: usize): usize ! SetMaxSizeError {
        return _.setSize(new_size);
    }

    /// Resizes capacity (clamping 0 to 1) and returns evicted count.
    pub fn resize(*_, new_size: usize): usize {
        const target: usize = if (new_size > 0) new_size else 1;
        return _.setSize(target) catch 0;
    }

    /// Clears all entries from the cache.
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
            _.index.ptr[i] = LruIndexSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    /// Alias for `clear`.
    pub fn flush(*_) {
        _.clear();
    }

    /// Clears all entries and invokes `on_evict(key, value)` for each entry in MRU -> LRU order.
    pub fn clearWithOnEvict(*_, on_evict: fn([]const u8, V): void): usize {
        let cleared: usize = 0;
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.list.entries.ptr[idx].next;
            if (node := _.list.entries.ptr[idx].value) {
                on_evict(node.key, node.value);
                freeKeyBytes(node.key);
                cleared += 1;
            }
            idx = nxt;
        }
        _.list.clear();
        let i: usize = 0;
        while (i < _.index.len) {
            _.index.ptr[i] = LruIndexSlot.empty();
            i += 1;
        }
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
        return cleared;
    }

    /// Retains only entries matching `pred(key, value)`. Returns the number of entries removed.
    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        let slots_to_remove = CacheVec<usize>.new();
        defer slots_to_remove.deinit();
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            const nxt = _.list.entries.ptr[idx].next;
            if (node := _.list.entries.ptr[idx].value) {
                if (!pred(node.key, node.value)) {
                    * = slots_to_remove.push(idx);
                }
            }
            idx = nxt;
        }
        let removed: usize = 0;
        let i: usize = 0;
        while (i < slots_to_remove.len) {
            const lslot = slots_to_remove.ptr[i];
            if (node := _.list.remove(lslot)) {
                _.removeIndexBySlot(node.hash, lslot);
                freeKeyBytes(node.key);
                _.stats.recordRemoval();
                removed += 1;
            }
            i += 1;
        }
        _.stats.current_len = _.list.len();
        return removed;
    }

    /// Collects keys in MRU -> LRU order into `out`.
    pub fn collectMruKeys(out: *CacheVec<[]const u8>) {
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            if (node := _.list.entries.ptr[idx].value) {
                * = out.push(node.key);
            }
            idx = _.list.entries.ptr[idx].next;
        }
    }

    /// Collects keys in LRU -> MRU order into `out`.
    pub fn collectLruKeys(out: *CacheVec<[]const u8>) {
        let idx = _.list.back();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            if (node := _.list.entries.ptr[idx].value) {
                * = out.push(node.key);
            }
            idx = _.list.entries.ptr[idx].prev;
        }
    }

    /// Collects `(key, value)` pairs in MRU -> LRU order into `out`.
    pub fn collectEntries(out: *CacheVec<KeyValuePair<V> >) {
        let idx = _.list.front();
        while (_.list.entries.len >= 2 && idx != LRU_OCCUPIED_SENTINEL) {
            if (node := _.list.entries.ptr[idx].value) {
                * = out.push(KeyValuePair<V>.new(node.key, node.value));
            }
            idx = _.list.entries.ptr[idx].next;
        }
    }

    pub fn len(): usize {
        return _.list.len();
    }

    pub fn isEmpty(): bool {
        return _.list.isEmpty();
    }

    pub fn isFull(): bool {
        return _.list.len() >= _.max_size;
    }

    pub fn capacity(): usize {
        return _.max_size;
    }

    pub fn maxSize(): usize {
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

/// Classic `cached` alias for `LruCache`.
pub const SizedCache = LruCache;

// ============================================================================
// LruCacheBuilder<V> / SizedCacheBuilder<V>
// ============================================================================

/// Fluent builder for `LruCache<V>` / `SizedCache<V>`.
pub struct LruCacheBuilder<V> {
    pub max_size: usize?,
    pub hasher: KeyHasher,

    pub static fn new(): LruCacheBuilder<V> {
        return LruCacheBuilder<V> {
            max_size: null,
            hasher: KeyHasher.defaultHasher(),
        };
    }

    pub fn withMaxSize(*_, size: usize): *LruCacheBuilder<V> {
        _.max_size = size;
        return _;
    }

    pub fn withSize(*_, size: usize): *LruCacheBuilder<V> {
        _.max_size = size;
        return _;
    }

    pub fn withHasher(*_, hasher: KeyHasher): *LruCacheBuilder<V> {
        _.hasher = hasher;
        return _;
    }

    pub fn build(): LruCache<V> ! BuildError {
        const size = _.max_size ?? return BuildError.MissingRequired;
        let cache = try LruCache<V>.tryWithSize(size);
        cache.hasher = _.hasher;
        return cache;
    }
}

pub const SizedCacheBuilder = LruCacheBuilder;

// ============================================================================
// LruCacheU64<V> — Zero-Key-Allocation Numeric LRU Cache
// ============================================================================

/// Fast `u64`-keyed O(1) LRU cache with zero per-key heap allocations.
pub struct LruCacheU64<V> {
    pub list: LRUList<LruNodeU64<V> >,
    pub index: CacheVec<LruIndexSlot>,
    pub tombstones: usize,
    pub max_size: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn withSize(size: usize): LruCacheU64<V> {
        const effective_size: usize = if (size > 0) size else 1;
        const table_cap = tableCapacityFor(effective_size);
        let idx_vec = CacheVec<LruIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(LruIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = effective_size;
        return LruCacheU64<V> {
            list: LRUList<LruNodeU64<V> >.withCapacity(effective_size),
            index: idx_vec,
            tombstones: 0,
            max_size: effective_size,
            hasher: KeyHasher.defaultHasher(),
            stats: stats,
        };
    }

    pub fn deinit(*_) {
        _.list.deinit();
        _.index.deinit();
        _.tombstones = 0;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<LruIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(LruIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == LruIndexState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == LruIndexState.Occupied) {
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
            if (st == LruIndexState.Empty) return null;
            if (st == LruIndexState.Occupied && _.index.ptr[pos].hash == hash) {
                const lslot = _.index.ptr[pos].list_slot;
                if (node := _.list.get(lslot)) {
                    if (node.key == key) return pos;
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn evictOldest(*_): V? {
        if (back_slot := _.list.backIndex()) {
            if (node := _.list.remove(back_slot)) {
                const h = _.hasher.hashU64(node.key);
                const idx_mask = _.index.len - 1;
                let pos = (h as usize) & idx_mask;
                let probes: usize = 0;
                while (probes < _.index.len) {
                    if (_.index.ptr[pos].state == LruIndexState.Empty) break;
                    if (_.index.ptr[pos].state == LruIndexState.Occupied && _.index.ptr[pos].list_slot == back_slot) {
                        _.index.ptr[pos].state = LruIndexState.Tombstone;
                        _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
                        _.tombstones += 1;
                        break;
                    }
                    pos = (pos + 1) & idx_mask;
                    probes += 1;
                }
                _.stats.recordEviction();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    pub fn get(*_, key: u64): V? {
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            _.stats.recordHit();
            if (node := _.list.get(lslot)) {
                return node.value;
            }
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn peek(key: u64): V? {
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            if (node := _.list.get(lslot)) {
                return node.value;
            }
        }
        return null;
    }

    pub fn set(*_, key: u64, value: V): V? {
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.list.moveToFront(lslot);
            if (existing := _.list.get(lslot)) {
                const prev = existing.value;
                * = _.list.set(lslot, LruNodeU64<V> { key: key, value: value });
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
        const lslot = _.list.pushFront(LruNodeU64<V> { key: key, value: value });
        if (lslot == INVALID_SLOT_INDEX) return null;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == LruIndexState.Empty || st == LruIndexState.Tombstone) {
                if (st == LruIndexState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = LruIndexSlot {
                    state: LruIndexState.Occupied,
                    hash: hash,
                    list_slot: lslot,
                };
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
        const hash = _.hasher.hashU64(key);
        if (pos := _.findIndexPos(key, hash)) {
            const lslot = _.index.ptr[pos].list_slot;
            _.index.ptr[pos].state = LruIndexState.Tombstone;
            _.index.ptr[pos].list_slot = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            if (node := _.list.remove(lslot)) {
                _.stats.recordRemoval();
                _.stats.current_len = _.list.len();
                return node.value;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.list.len();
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
}

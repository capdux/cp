// Expiration-ordered min-heap TTL cache (`TtlSortedCache<V>` / `TimedSortedCache<V>`)
// Migrated from crates.io/cached@4.2.0 (src/stores/ttl_sorted.rs)

import { Duration } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    DEFAULT_INITIAL_CAPACITY,
    INVALID_SLOT_INDEX,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    NO_EXPIRATION_NS,
    SetMaxSizeError,
    SetTtlError,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    secsToNanos,
    tableCapacityFor,
} from "../traits.cp";

const std = @import("std");

// ============================================================================
// Expiration Min-Heap Primitives (O(log n) push, pop, remove, peekMin)
// ============================================================================

/// Entry in the expiration-ordered binary min-heap.
pub struct TtlHeapEntry {
    pub expires_at_ns: i64,
    pub slot_id: usize,
    pub generation: u64,

    pub static fn new(expires_at_ns: i64, slot_id: usize, generation: u64): TtlHeapEntry {
        return TtlHeapEntry {
            expires_at_ns: expires_at_ns,
            slot_id: slot_id,
            generation: generation,
        };
    }
}

/// Binary min-heap ordered by earliest `expires_at_ns` for O(log n) expiry scans.
pub struct TtlMinHeap {
    pub items: CacheVec<TtlHeapEntry>,

    pub static fn new(): TtlMinHeap {
        return TtlMinHeap {
            items: CacheVec<TtlHeapEntry>.new(),
        };
    }

    pub static fn withCapacity(cap: usize): TtlMinHeap {
        return TtlMinHeap {
            items: CacheVec<TtlHeapEntry>.withCapacity(cap),
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn clear(*_) {
        _.items.clear();
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn peekMin(): TtlHeapEntry? {
        if (_.items.len == 0) {
            return null;
        }
        return _.items.ptr[0];
    }

    pub fn push(*_, entry: TtlHeapEntry): bool {
        if (!_.items.push(entry)) {
            return false;
        }
        _.siftUp(_.items.len - 1);
        return true;
    }

    pub fn popMin(*_): TtlHeapEntry? {
        if (_.items.len == 0) {
            return null;
        }
        const min_item = _.items.ptr[0];
        _.items.len -= 1;
        if (_.items.len > 0) {
            _.items.ptr[0] = _.items.ptr[_.items.len];
            _.siftDown(0);
        }
        return min_item;
    }

    fn siftUp(*_, start_idx: usize) {
        let idx = start_idx;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.ptr[idx].expires_at_ns < _.items.ptr[parent].expires_at_ns) {
                const tmp = _.items.ptr[idx];
                _.items.ptr[idx] = _.items.ptr[parent];
                _.items.ptr[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    fn siftDown(*_, start_idx: usize) {
        let idx = start_idx;
        while (true) {
            const left = idx * 2 + 1;
            const right = idx * 2 + 2;
            let smallest = idx;
            if (left < _.items.len && _.items.ptr[left].expires_at_ns < _.items.ptr[smallest].expires_at_ns) {
                smallest = left;
            }
            if (right < _.items.len && _.items.ptr[right].expires_at_ns < _.items.ptr[smallest].expires_at_ns) {
                smallest = right;
            }
            if (smallest == idx) {
                break;
            }
            const tmp = _.items.ptr[idx];
            _.items.ptr[idx] = _.items.ptr[smallest];
            _.items.ptr[smallest] = tmp;
            idx = smallest;
        }
    }
}

// ============================================================================
// Internal Arena Slot & Index Slot
// ============================================================================

enum SortedIdxState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct SortedIndexSlot {
    pub state: SortedIdxState,
    pub hash: u64,
    pub arena_id: usize,

    pub static fn empty(): SortedIndexSlot {
        return SortedIndexSlot {
            state: SortedIdxState.Empty,
            hash: 0,
            arena_id: INVALID_SLOT_INDEX,
        };
    }
}

struct SortedEntry<V> {
    pub occupied: bool,
    pub key: []u8,
    pub hash: u64,
    pub value: V?,
    pub created_at_ns: i64,
    pub expires_at_ns: i64,
    pub entry_ttl_ns: i64,
    pub generation: u64,

    pub static fn vacant(): SortedEntry<V> {
        let e: [0]u8 = [];
        return SortedEntry<V> {
            occupied: false,
            key: e[0..0],
            hash: 0,
            value: null,
            created_at_ns: 0,
            expires_at_ns: NO_EXPIRATION_NS,
            entry_ttl_ns: 0,
            generation: 0,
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
// TtlSortedCache<V> / TimedSortedCache<V>
// ============================================================================

/// Expiration-ordered TTL cache backed by a generational binary min-heap + hash index.
///
/// Mirrors `cached::stores::TtlSortedCache` (and `TimedSortedCache`):
/// - O(log n) earliest-expiration peeking (`nextExpirationNs`) and pruning (`pruneExpired`, `pruneExpiredBudget`)
/// - Optional capacity bound (`max_size == 0` means unbounded; when bounded, evicts earliest-expiring entry)
/// - Generational tombstone filtering in the heap avoids O(n) heap scans on updates/removals
/// - Supports default lifespan, per-entry lifespan overrides, refresh-on-hit, and deterministic virtual clock
pub struct TtlSortedCache<V> {
    pub arena: CacheVec<SortedEntry<V> >,
    pub free_ids: CacheVec<usize>,
    pub index: CacheVec<SortedIndexSlot>,
    pub heap: TtlMinHeap,
    pub count: usize,
    pub tombstones: usize,
    pub lifespan_ns: i64,
    pub max_size: usize,
    pub refresh: bool,
    pub next_gen: u64,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn withLifespan(lifespan_secs: u64): TtlSortedCache<V> {
        return TtlSortedCache<V>.withLifespanNs(secsToNanos(lifespan_secs));
    }

    pub static fn withLifespanNs(lifespan_ns: i64): TtlSortedCache<V> {
        return TtlSortedCache<V>.withConfig(lifespan_ns, 0, DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withConfig(lifespan_ns: i64, max_size: usize, initial_cap: usize): TtlSortedCache<V> {
        const eff_ttl: i64 = if (lifespan_ns > 0) lifespan_ns else 1;
        const cap_hint: usize = if (max_size > 0) max_size else initial_cap;
        const table_cap = tableCapacityFor(cap_hint);
        let idx_vec = CacheVec<SortedIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = idx_vec.push(SortedIndexSlot.empty());
            i += 1;
        }
        let stats = CacheMetrics.new();
        stats.capacity = max_size;
        return TtlSortedCache<V> {
            arena: CacheVec<SortedEntry<V> >.withCapacity(cap_hint),
            free_ids: CacheVec<usize>.new(),
            index: idx_vec,
            heap: TtlMinHeap.withCapacity(cap_hint),
            count: 0,
            tombstones: 0,
            lifespan_ns: eff_ttl,
            max_size: max_size,
            refresh: false,
            next_gen: 1,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: stats,
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, start_ns: i64): TtlSortedCache<V> {
        let cache = TtlSortedCache<V>.withLifespanNs(lifespan_ns);
        cache.clock = CacheClock.virtualClock(start_ns);
        return cache;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.arena.len) {
            if (_.arena.ptr[i].occupied) {
                freeKeyBytes(_.arena.ptr[i].key);
            }
            i += 1;
        }
        _.arena.deinit();
        _.free_ids.deinit();
        _.index.deinit();
        _.heap.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        let caps = CacheCapabilities.ttl();
        caps.has_capacity_bound = _.max_size > 0;
        return caps;
    }

    fn allocArenaSlot(*_): usize {
        if (id := _.free_ids.pop()) {
            return id;
        }
        const id = _.arena.len;
        if (!_.arena.push(SortedEntry<V>.vacant())) {
            return INVALID_SLOT_INDEX;
        }
        return id;
    }

    fn rehashIndex(*_, new_cap: usize): bool {
        let new_idx = CacheVec<SortedIndexSlot>.withCapacity(new_cap);
        if (new_idx.cap < new_cap) {
            new_idx.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_idx.push(SortedIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.index.len) {
            if (_.index.ptr[j].state == SortedIdxState.Occupied) {
                let pos = (_.index.ptr[j].hash as usize) & idx_mask;
                while (new_idx.ptr[pos].state == SortedIdxState.Occupied) {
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
        if ((_.count + _.tombstones + 1) * 4 >= _.index.len * 3) {
            const next_cap = if (_.count * 2 >= _.index.len) (_.index.len * 2) else _.index.len;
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
            if (st == SortedIdxState.Empty) return null;
            if (st == SortedIdxState.Occupied && _.index.ptr[pos].hash == hash) {
                const aid = _.index.ptr[pos].arena_id;
                if (aid < _.arena.len && _.arena.ptr[aid].occupied && keysEqual(_.arena.ptr[aid].key, key)) {
                    return pos;
                }
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn removeIndexByArenaId(*_, hash: u64, arena_id: usize) {
        if (_.index.len == 0) return;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == SortedIdxState.Empty) return;
            if (st == SortedIdxState.Occupied && _.index.ptr[pos].arena_id == arena_id) {
                _.index.ptr[pos].state = SortedIdxState.Tombstone;
                _.index.ptr[pos].arena_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                return;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
    }

    fn insertIndexEntry(*_, hash: u64, arena_id: usize): bool {
        if (!_.maybeGrowIndex()) return false;
        const idx_mask = _.index.len - 1;
        let pos = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.index.len) {
            const st = _.index.ptr[pos].state;
            if (st == SortedIdxState.Empty || st == SortedIdxState.Tombstone) {
                if (st == SortedIdxState.Tombstone) _.tombstones -= 1;
                _.index.ptr[pos] = SortedIndexSlot {
                    state: SortedIdxState.Occupied,
                    hash: hash,
                    arena_id: arena_id,
                };
                return true;
            }
            pos = (pos + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    fn releaseArenaSlot(*_, aid: usize) {
        freeKeyBytes(_.arena.ptr[aid].key);
        _.arena.ptr[aid] = SortedEntry<V>.vacant();
        * = _.free_ids.push(aid);
        _.count -= 1;
        _.stats.current_len = _.count;
    }

    fn discardStaleHeapTop(*_) {
        while (top := _.heap.peekMin()) {
            const aid = top.slot_id;
            if (aid < _.arena.len && _.arena.ptr[aid].occupied && _.arena.ptr[aid].generation == top.generation) {
                return;
            }
            * = _.heap.popMin();
        }
    }

    /// Rebuilds the expiration min-heap if stale generational entries exceed 2x live count.
    pub fn compactHeapIfNeeded(*_) {
        if (_.heap.len() <= (_.count * 2 + 32)) {
            return;
        }
        _.heap.clear();
        let i: usize = 0;
        while (i < _.arena.len) {
            if (_.arena.ptr[i].occupied && _.arena.ptr[i].expires_at_ns > NO_EXPIRATION_NS) {
                * = _.heap.push(TtlHeapEntry.new(_.arena.ptr[i].expires_at_ns, i, _.arena.ptr[i].generation));
            }
            i += 1;
        }
    }

    /// Returns the earliest expiration timestamp (in ns) among all live entries, or `null` if empty.
    pub fn nextExpirationNs(*_): i64? {
        _.discardStaleHeapTop();
        if (top := _.heap.peekMin()) {
            return top.expires_at_ns;
        }
        return null;
    }

    /// Pops and returns the earliest-expiring entry if it is expired at `now_ns`.
    pub fn popEarliestExpired(*_): V? {
        const now_ns = _.clock.nowNs();
        _.discardStaleHeapTop();
        if (top := _.heap.peekMin()) {
            if (now_ns >= top.expires_at_ns) {
                * = _.heap.popMin();
                const aid = top.slot_id;
                const val = _.arena.ptr[aid].value;
                const hash = _.arena.ptr[aid].hash;
                _.removeIndexByArenaId(hash, aid);
                _.releaseArenaSlot(aid);
                _.stats.recordExpiration();
                return val;
            }
        }
        return null;
    }

    /// Evicts the earliest-expiring entry regardless of whether it has expired yet.
    pub fn evictEarliest(*_): V? {
        _.discardStaleHeapTop();
        if (top := _.heap.popMin()) {
            const aid = top.slot_id;
            const now_ns = _.clock.nowNs();
            const val = _.arena.ptr[aid].value;
            const hash = _.arena.ptr[aid].hash;
            const was_exp = _.arena.ptr[aid].isExpiredAt(now_ns);
            _.removeIndexByArenaId(hash, aid);
            _.releaseArenaSlot(aid);
            if (was_exp) {
                _.stats.recordExpiration();
            } else {
                _.stats.recordEviction();
            }
            return val;
        }
        return null;
    }

    /// Prunes all expired entries in O(k log n) where k is the number of expired entries.
    pub fn pruneExpired(*_): usize {
        return _.pruneExpiredBudget(_.count + 1);
    }

    /// Prunes up to `budget` expired entries in earliest-expiration order.
    pub fn pruneExpiredBudget(*_, budget: usize): usize {
        let pruned: usize = 0;
        while (pruned < budget) {
            if (_.popEarliestExpired() != null) {
                pruned += 1;
            } else {
                break;
            }
        }
        _.compactHeapIfNeeded();
        return pruned;
    }

    pub fn set(*_, key: []const u8, value: V): V? {
        return _.setWithLifespanNs(key, value, _.lifespan_ns);
    }

    pub fn setWithLifespan(*_, key: []const u8, value: V, lifespan_secs: u64): V? {
        return _.setWithLifespanNs(key, value, secsToNanos(lifespan_secs));
    }

    pub fn setWithLifespanNs(*_, key: []const u8, value: V, ttl_ns: i64): V? {
        const now_ns = _.clock.nowNs();
        const eff_ttl: i64 = if (ttl_ns > 0) ttl_ns else _.lifespan_ns;
        const exp_ns = now_ns + eff_ttl;
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].arena_id;
            const was_expired = _.arena.ptr[aid].isExpiredAt(now_ns);
            const prev = if (was_expired) null else _.arena.ptr[aid].value;
            const gen = _.next_gen;
            _.next_gen += 1;
            _.arena.ptr[aid].value = value;
            _.arena.ptr[aid].created_at_ns = now_ns;
            _.arena.ptr[aid].expires_at_ns = exp_ns;
            _.arena.ptr[aid].entry_ttl_ns = eff_ttl;
            _.arena.ptr[aid].generation = gen;
            * = _.heap.push(TtlHeapEntry.new(exp_ns, aid, gen));
            if (was_expired) {
                _.stats.recordExpiration();
                _.stats.recordInsert();
            } else {
                _.stats.recordUpdate();
            }
            _.compactHeapIfNeeded();
            return prev;
        }
        if (_.max_size > 0 && _.count >= _.max_size) {
            * = _.pruneExpiredBudget(8);
            while (_.count >= _.max_size) {
                if (_.evictEarliest() == null) break;
            }
        }
        const owned_key = cloneKeyBytes(key) catch return null;
        const aid = _.allocArenaSlot();
        if (aid == INVALID_SLOT_INDEX) {
            freeKeyBytes(owned_key);
            return null;
        }
        const gen = _.next_gen;
        _.next_gen += 1;
        _.arena.ptr[aid] = SortedEntry<V> {
            occupied: true,
            key: owned_key,
            hash: hash,
            value: value,
            created_at_ns: now_ns,
            expires_at_ns: exp_ns,
            entry_ttl_ns: eff_ttl,
            generation: gen,
        };
        if (!_.insertIndexEntry(hash, aid)) {
            freeKeyBytes(owned_key);
            _.arena.ptr[aid] = SortedEntry<V>.vacant();
            * = _.free_ids.push(aid);
            return null;
        }
        * = _.heap.push(TtlHeapEntry.new(exp_ns, aid, gen));
        _.count += 1;
        _.stats.recordInsert();
        _.stats.current_len = _.count;
        _.compactHeapIfNeeded();
        return null;
    }

    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].arena_id;
            if (_.arena.ptr[aid].isExpiredAt(now_ns)) {
                _.index.ptr[pos].state = SortedIdxState.Tombstone;
                _.index.ptr[pos].arena_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                _.releaseArenaSlot(aid);
                _.stats.recordExpiration();
                _.stats.recordMiss();
                return null;
            }
            if (_.refresh) {
                const ttl = if (_.arena.ptr[aid].entry_ttl_ns > 0) _.arena.ptr[aid].entry_ttl_ns else _.lifespan_ns;
                const gen = _.next_gen;
                _.next_gen += 1;
                _.arena.ptr[aid].expires_at_ns = now_ns + ttl;
                _.arena.ptr[aid].generation = gen;
                * = _.heap.push(TtlHeapEntry.new(now_ns + ttl, aid, gen));
                _.compactHeapIfNeeded();
            }
            _.stats.recordHit();
            return _.arena.ptr[aid].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].arena_id;
            if (_.arena.ptr[aid].isExpiredAt(now_ns)) {
                _.index.ptr[pos].state = SortedIdxState.Tombstone;
                _.index.ptr[pos].arena_id = INVALID_SLOT_INDEX;
                _.tombstones += 1;
                _.releaseArenaSlot(aid);
                _.stats.recordExpiration();
                _.stats.recordMiss();
                return LookupResult<V>.expired();
            }
            if (_.refresh) {
                const ttl = if (_.arena.ptr[aid].entry_ttl_ns > 0) _.arena.ptr[aid].entry_ttl_ns else _.lifespan_ns;
                const gen = _.next_gen;
                _.next_gen += 1;
                _.arena.ptr[aid].expires_at_ns = now_ns + ttl;
                _.arena.ptr[aid].generation = gen;
                * = _.heap.push(TtlHeapEntry.new(now_ns + ttl, aid, gen));
            }
            _.stats.recordHit();
            if (val := _.arena.ptr[aid].value) {
                return LookupResult<V>.hit(val, _.arena.ptr[aid].remainingTtlNsAt(now_ns));
            }
        }
        _.stats.recordMiss();
        return LookupResult<V>.miss();
    }

    pub fn peek(key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].arena_id;
            if (_.arena.ptr[aid].isExpiredAt(now_ns)) return null;
            return _.arena.ptr[aid].value;
        }
        return null;
    }

    pub fn containsKey(key: []const u8): bool {
        return _.peek(key) != null;
    }

    pub fn remove(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (pos := _.findIndexPos(key, hash)) {
            const aid = _.index.ptr[pos].arena_id;
            const was_expired = _.arena.ptr[aid].isExpiredAt(now_ns);
            const prev = if (was_expired) null else _.arena.ptr[aid].value;
            _.index.ptr[pos].state = SortedIdxState.Tombstone;
            _.index.ptr[pos].arena_id = INVALID_SLOT_INDEX;
            _.tombstones += 1;
            _.releaseArenaSlot(aid);
            if (was_expired) {
                _.stats.recordExpiration();
            } else {
                _.stats.recordRemoval();
            }
            return prev;
        }
        return null;
    }

    pub fn setLifespanNs(*_, new_lifespan_ns: i64): i64 ! SetTtlError {
        if (new_lifespan_ns == 0) return SetTtlError.ZeroTtl;
        if (new_lifespan_ns < 0) return SetTtlError.NegativeTtl;
        const prev = _.lifespan_ns;
        _.lifespan_ns = new_lifespan_ns;
        return prev;
    }

    pub fn setRefresh(*_, refresh: bool): bool {
        const prev = _.refresh;
        _.refresh = refresh;
        return prev;
    }

    pub fn setMaxSize(*_, new_size: usize): usize ! SetMaxSizeError {
        if (new_size == 0) return SetMaxSizeError.ZeroSize;
        if (new_size > (1 << 36)) return SetMaxSizeError.CapacityOverflow;
        _.max_size = new_size;
        _.stats.capacity = new_size;
        if (_.count > _.max_size) {
            * = _.pruneExpired();
        }
        let evicted: usize = 0;
        while (_.count > _.max_size) {
            if (_.evictEarliest() != null) {
                evicted += 1;
            } else {
                break;
            }
        }
        return evicted;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.arena.len) {
            if (_.arena.ptr[i].occupied) {
                freeKeyBytes(_.arena.ptr[i].key);
            }
            i += 1;
        }
        _.arena.clear();
        _.free_ids.clear();
        _.heap.clear();
        let j: usize = 0;
        while (j < _.index.len) {
            _.index.ptr[j] = SortedIndexSlot.empty();
            j += 1;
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
        while (i < _.arena.len) {
            if (_.arena.ptr[i].occupied) {
                if (_.arena.ptr[i].isExpiredAt(now_ns)) {
                    const hash = _.arena.ptr[i].hash;
                    _.removeIndexByArenaId(hash, i);
                    _.releaseArenaSlot(i);
                    _.stats.recordExpiration();
                    removed += 1;
                } else if (val := _.arena.ptr[i].value) {
                    if (!pred(_.arena.ptr[i].key, val)) {
                        const hash = _.arena.ptr[i].hash;
                        _.removeIndexByArenaId(hash, i);
                        _.releaseArenaSlot(i);
                        _.stats.recordRemoval();
                        removed += 1;
                    }
                }
            }
            i += 1;
        }
        _.compactHeapIfNeeded();
        return removed;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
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

    pub fn expirations(): u64 {
        return _.stats.expirations;
    }

    pub fn evictions(): u64 {
        return _.stats.evictions;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        m.capacity = _.max_size;
        return m;
    }
}

/// Classic alias matching requested `TimedSortedCache`.
pub const TimedSortedCache = TtlSortedCache;

// ============================================================================
// TtlSortedCacheBuilder<V> / TimedSortedCacheBuilder<V>
// ============================================================================

pub struct TtlSortedCacheBuilder<V> {
    pub lifespan_ns: i64?,
    pub max_size: usize,
    pub refresh: bool,
    pub initial_capacity: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,

    pub static fn new(): TtlSortedCacheBuilder<V> {
        return TtlSortedCacheBuilder<V> {
            lifespan_ns: null,
            max_size: 0,
            refresh: false,
            initial_capacity: DEFAULT_INITIAL_CAPACITY,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
        };
    }

    pub fn withLifespanSecs(*_, secs: u64): *TtlSortedCacheBuilder<V> {
        _.lifespan_ns = secsToNanos(secs);
        return _;
    }

    pub fn withLifespanNs(*_, ns: i64): *TtlSortedCacheBuilder<V> {
        _.lifespan_ns = ns;
        return _;
    }

    pub fn withTtl(*_, dur: Duration): *TtlSortedCacheBuilder<V> {
        _.lifespan_ns = dur.toNanos();
        return _;
    }

    pub fn withMaxSize(*_, size: usize): *TtlSortedCacheBuilder<V> {
        _.max_size = size;
        return _;
    }

    pub fn withRefresh(*_, refresh: bool): *TtlSortedCacheBuilder<V> {
        _.refresh = refresh;
        return _;
    }

    pub fn withClock(*_, clock: CacheClock): *TtlSortedCacheBuilder<V> {
        _.clock = clock;
        return _;
    }

    pub fn build(): TtlSortedCache<V> ! BuildError {
        const ttl = _.lifespan_ns ?? return BuildError.MissingRequired;
        if (ttl <= 0) return BuildError.ZeroTtl;
        let cache = TtlSortedCache<V>.withConfig(ttl, _.max_size, _.initial_capacity);
        cache.refresh = _.refresh;
        cache.hasher = _.hasher;
        cache.clock = _.clock;
        return cache;
    }
}

pub const TimedSortedCacheBuilder = TtlSortedCacheBuilder;

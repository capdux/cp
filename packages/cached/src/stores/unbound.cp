// Unbounded HashMap-backed cache stores (`UnboundCache<V>`, `UnboundCacheU64<V>`, builders & iterators)
// Migrated from crates.io/cached@4.2.0 (src/stores/unbound.rs)

import {
    BuildError,
    CacheCapabilities,
    CacheError,
    CacheMetrics,
    CacheVec,
    DEFAULT_INITIAL_CAPACITY,
    KeyHashAlgorithm,
    KeyHasher,
    KeyValuePair,
    LookupResult,
    Return,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";

const std = @import("std");

// ============================================================================
// Slot State & Entry Layout
// ============================================================================

enum UnboundSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct UnboundSlot<V> {
    pub state: UnboundSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,

    pub static fn empty(): UnboundSlot<V> {
        let e: [0]u8 = [];
        return UnboundSlot<V> {
            state: UnboundSlotState.Empty,
            hash: 0,
            key: e[0..0],
            value: null,
        };
    }
}

struct UnboundSlotU64<V> {
    pub state: UnboundSlotState,
    pub key: u64,
    pub value: V?,

    pub static fn empty(): UnboundSlotU64<V> {
        return UnboundSlotU64<V> {
            state: UnboundSlotState.Empty,
            key: 0,
            value: null,
        };
    }
}

// ============================================================================
// UnboundCache<V> — String-Keyed Unbounded Cache
// ============================================================================

/// Unbounded hash-table cache with hit/miss tracking, peek, batch ops, retention, and snapshots.
///
/// Mirrors `cached::stores::UnboundCache`. Grows dynamically as entries are inserted and never
/// evicts entries automatically; call `remove`, `retain`, `clear`, or `flush` to free entries.
pub struct UnboundCache<V> {
    pub slots: CacheVec<UnboundSlot<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn new(): UnboundCache<V> {
        return UnboundCache<V>.withCapacity(DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withCapacity(capacity: usize): UnboundCache<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<UnboundSlot<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(UnboundSlot<V>.empty());
            i += 1;
        }
        return UnboundCache<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            hasher: KeyHasher.defaultHasher(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withCapacityAndHasher(capacity: usize, hasher: KeyHasher): UnboundCache<V> {
        let cache = UnboundCache<V>.withCapacity(capacity);
        cache.hasher = hasher;
        return cache;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            i += 1;
        }
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.unbounded();
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<UnboundSlot<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(UnboundSlot<V>.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == UnboundSlotState.Occupied) {
                let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                while (new_vec.ptr[idx].state == UnboundSlotState.Occupied) {
                    idx = (idx + 1) & idx_mask;
                }
                new_vec.ptr[idx] = _.slots.ptr[j];
            }
            j += 1;
        }
        _.slots.deinit();
        _.slots = new_vec;
        _.tombstones = 0;
        return true;
    }

    fn maybeGrow(*_): bool {
        if (_.slots.len == 0) {
            return _.rehash(16);
        }
        if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            return _.rehash(next_cap);
        }
        return true;
    }

    fn findSlot(key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) {
            return null;
        }
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == UnboundSlotState.Empty) {
                return null;
            }
            if (st == UnboundSlotState.Occupied &&
                _.slots.ptr[idx].hash == hash &&
                keysEqual(_.slots.ptr[idx].key, key))
            {
                return idx;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Retrieves a copy of the value for `key`, updating hit/miss counters.
    pub fn get(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            _.stats.recordHit();
            return _.slots.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    /// Retrieves a `LookupResult<V>` describing hit vs miss.
    pub fn getWithStatus(*_, key: []const u8): LookupResult<V> {
        if (val := _.get(key)) {
            return LookupResult<V>.hit(val, null);
        }
        return LookupResult<V>.miss();
    }

    /// Retrieves a value without modifying hit/miss counters.
    pub fn peek(key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            return _.slots.ptr[idx].value;
        }
        return null;
    }

    /// Returns `true` if `key` exists in the cache (does not affect hit/miss counters).
    pub fn containsKey(key: []const u8): bool {
        const hash = _.hasher.hashBytes(key);
        return _.findSlot(key, hash) != null;
    }

    /// Inserts or replaces `key` with `value`, returning the previous value if present.
    pub fn set(*_, key: []const u8, value: V): V? {
        if (!_.maybeGrow()) {
            return null;
        }
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == UnboundSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const owned_key = cloneKeyBytes(key) catch return null;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                _.slots.ptr[target] = UnboundSlot<V> {
                    state: UnboundSlotState.Occupied,
                    hash: hash,
                    key: owned_key,
                    value: value,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == UnboundSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, key)) {
                const prev = _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.stats.recordUpdate();
                return prev;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Alias for `set`.
    pub fn insert(*_, key: []const u8, value: V): V? {
        return _.set(key, value);
    }

    /// Inserts `value` only if `key` is not currently present. Returns `true` if inserted.
    pub fn setIfAbsent(*_, key: []const u8, value: V): bool {
        if (_.containsKey(key)) {
            return false;
        }
        * = _.set(key, value);
        return true;
    }

    /// Replaces the value for `key` only if it is already present. Returns the previous value.
    pub fn replaceIfPresent(*_, key: []const u8, value: V): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const prev = _.slots.ptr[idx].value;
            _.slots.ptr[idx].value = value;
            _.stats.recordUpdate();
            return prev;
        }
        return null;
    }

    /// Returns the cached value for `key`, or computes and inserts it using `fallback_val`.
    pub fn getOrSet(*_, key: []const u8, fallback_val: V): Return<V> {
        if (existing := _.get(key)) {
            return Return<V>.cached(existing);
        }
        * = _.set(key, fallback_val);
        return Return<V>.fresh(fallback_val);
    }

    /// Returns the cached value for `key`, or computes and inserts it via `producer(key)`.
    pub fn getOrSetWith(*_, key: []const u8, producer: fn([]const u8): V): V {
        if (existing := _.get(key)) {
            return existing;
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return computed;
    }

    /// Like `getOrSetWith`, returning a `Return<V>` indicating hit vs miss.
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
        if (idx := _.findSlot(key, hash)) {
            const prev = _.slots.ptr[idx].value;
            freeKeyBytes(_.slots.ptr[idx].key);
            _.slots.ptr[idx] = UnboundSlot<V>.empty();
            _.slots.ptr[idx].state = UnboundSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    /// Alias for `remove`.
    pub fn take(*_, key: []const u8): V? {
        return _.remove(key);
    }

    /// Removes all entries while preserving allocated bucket storage and resetting counters.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            _.slots.ptr[i] = UnboundSlot<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    /// Alias for `clear` matching classic `cached::Cached::cache_clear` / `flush`.
    pub fn flush(*_) {
        _.clear();
    }

    /// Retains only entries for which `pred(key, value)` returns `true`. Returns removed count.
    pub fn retain(*_, pred: fn([]const u8, V): bool): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                if (val := _.slots.ptr[i].value) {
                    if (!pred(_.slots.ptr[i].key, val)) {
                        freeKeyBytes(_.slots.ptr[i].key);
                        _.slots.ptr[i] = UnboundSlot<V>.empty();
                        _.slots.ptr[i].state = UnboundSlotState.Tombstone;
                        _.count -= 1;
                        _.tombstones += 1;
                        _.stats.recordRemoval();
                        removed += 1;
                    }
                }
            }
            i += 1;
        }
        _.stats.current_len = _.count;
        return removed;
    }

    /// Compacts tombstones by rehashing into an appropriately sized bucket table.
    pub fn shrinkToFit(*_): bool {
        const target = tableCapacityFor(_.count);
        if (target >= _.slots.len && _.tombstones == 0) {
            return true;
        }
        return _.rehash(target);
    }

    /// Reserves bucket space for at least `additional` more entries.
    pub fn reserve(*_, additional: usize): bool {
        const needed = tableCapacityFor(_.count + additional);
        if (needed <= _.slots.len) {
            return true;
        }
        return _.rehash(needed);
    }

    /// Batch lookup: appends `get(k)` for each key into `out`.
    pub fn batchGet(*_, keys_in: []const []const u8, out: *CacheVec<V?>) {
        let i: usize = 0;
        while (i < keys_in.len) {
            * = out.push(_.get(keys_in[i]));
            i += 1;
        }
    }

    /// Batch removal: removes each key in `keys_in`, returning how many were present.
    pub fn batchRemove(*_, keys_in: []const []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < keys_in.len) {
            if (_.remove(keys_in[i]) != null) {
                removed += 1;
            }
            i += 1;
        }
        return removed;
    }

    /// Collects borrowed slices of all live keys into `out`.
    pub fn collectKeys(out: *CacheVec<[]const u8>) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                * = out.push(_.slots.ptr[i].key);
            }
            i += 1;
        }
    }

    /// Collects copies of all live values into `out`.
    pub fn collectValues(out: *CacheVec<V>) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                if (val := _.slots.ptr[i].value) {
                    * = out.push(val);
                }
            }
            i += 1;
        }
    }

    /// Collects borrowed `(key, value)` pairs into `out`.
    pub fn collectEntries(out: *CacheVec<KeyValuePair<V> >) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == UnboundSlotState.Occupied) {
                if (val := _.slots.ptr[i].value) {
                    * = out.push(KeyValuePair<V>.new(_.slots.ptr[i].key, val));
                }
            }
            i += 1;
        }
    }

    /// Returns a cursor for iterating over occupied entries.
    pub fn iter(): UnboundCacheIter {
        return UnboundCacheIter {
            index: 0,
            remaining: _.count,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn bucketCapacity(): usize {
        return _.slots.len;
    }

    pub fn tombstoneCount(): usize {
        return _.tombstones;
    }

    pub fn hits(): u64 {
        return _.stats.hits;
    }

    pub fn misses(): u64 {
        return _.stats.misses;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        m.capacity = 0;
        return m;
    }

    pub fn resetMetrics(*_) {
        _.stats.resetCounters();
    }
}

/// Cursor iterator for `UnboundCache<V>`.
pub struct UnboundCacheIter {
    pub index: usize,
    pub remaining: usize,

    pub fn next<V>(*_, cache: *const UnboundCache<V>): KeyValuePair<V>? {
        while (_.index < cache.slots.len) {
            const idx = _.index;
            _.index += 1;
            if (cache.slots.ptr[idx].state == UnboundSlotState.Occupied) {
                if (val := cache.slots.ptr[idx].value) {
                    if (_.remaining > 0) {
                        _.remaining -= 1;
                    }
                    return KeyValuePair<V>.new(cache.slots.ptr[idx].key, val);
                }
            }
        }
        _.remaining = 0;
        return null;
    }

    pub fn len(): usize {
        return _.remaining;
    }
}

// ============================================================================
// UnboundCacheBuilder<V>
// ============================================================================

/// Fluent builder for `UnboundCache<V>`.
pub struct UnboundCacheBuilder<V> {
    pub initial_capacity: usize,
    pub hasher: KeyHasher,

    pub static fn new(): UnboundCacheBuilder<V> {
        return UnboundCacheBuilder<V> {
            initial_capacity: DEFAULT_INITIAL_CAPACITY,
            hasher: KeyHasher.defaultHasher(),
        };
    }

    pub fn withInitialCapacity(*_, cap: usize): *UnboundCacheBuilder<V> {
        _.initial_capacity = cap;
        return _;
    }

    pub fn withHasher(*_, hasher: KeyHasher): *UnboundCacheBuilder<V> {
        _.hasher = hasher;
        return _;
    }

    pub fn withHashAlgorithm(*_, algo: KeyHashAlgorithm): *UnboundCacheBuilder<V> {
        _.hasher.algorithm = algo;
        return _;
    }

    pub fn build(): UnboundCache<V> ! BuildError {
        if (_.initial_capacity > (1 << 36)) {
            return BuildError.CapacityOverflow;
        }
        return UnboundCache<V>.withCapacityAndHasher(_.initial_capacity, _.hasher);
    }
}

// ============================================================================
// UnboundCacheU64<V> — Zero-Key-Allocation Numeric Unbounded Cache
// ============================================================================

/// Fast `u64`-keyed unbounded cache with zero per-key heap allocations.
pub struct UnboundCacheU64<V> {
    pub slots: CacheVec<UnboundSlotU64<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn new(): UnboundCacheU64<V> {
        return UnboundCacheU64<V>.withCapacity(DEFAULT_INITIAL_CAPACITY);
    }

    pub static fn withCapacity(capacity: usize): UnboundCacheU64<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<UnboundSlotU64<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(UnboundSlotU64<V>.empty());
            i += 1;
        }
        return UnboundCacheU64<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            hasher: KeyHasher.defaultHasher(),
            stats: CacheMetrics.new(),
        };
    }

    pub fn deinit(*_) {
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<UnboundSlotU64<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(UnboundSlotU64<V>.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == UnboundSlotState.Occupied) {
                const h = _.hasher.hashU64(_.slots.ptr[j].key);
                let idx = (h as usize) & idx_mask;
                while (new_vec.ptr[idx].state == UnboundSlotState.Occupied) {
                    idx = (idx + 1) & idx_mask;
                }
                new_vec.ptr[idx] = _.slots.ptr[j];
            }
            j += 1;
        }
        _.slots.deinit();
        _.slots = new_vec;
        _.tombstones = 0;
        return true;
    }

    fn findSlot(key: u64): usize? {
        if (_.slots.len == 0) {
            return null;
        }
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == UnboundSlotState.Empty) {
                return null;
            }
            if (st == UnboundSlotState.Occupied && _.slots.ptr[idx].key == key) {
                return idx;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn get(*_, key: u64): V? {
        if (idx := _.findSlot(key)) {
            _.stats.recordHit();
            return _.slots.ptr[idx].value;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn peek(key: u64): V? {
        if (idx := _.findSlot(key)) {
            return _.slots.ptr[idx].value;
        }
        return null;
    }

    pub fn containsKey(key: u64): bool {
        return _.findSlot(key) != null;
    }

    pub fn set(*_, key: u64, value: V): V? {
        if (_.slots.len == 0) {
            if (!_.rehash(16)) return null;
        } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return null;
        }
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slots.len - 1;
        let idx = (h as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == UnboundSlotState.Empty) {
                const target = first_tombstone ?? idx;
                if (first_tombstone != null) {
                    _.tombstones -= 1;
                }
                _.slots.ptr[target] = UnboundSlotU64<V> {
                    state: UnboundSlotState.Occupied,
                    key: key,
                    value: value,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == UnboundSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots.ptr[idx].key == key) {
                const prev = _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.stats.recordUpdate();
                return prev;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn getOrSetWith(*_, key: u64, producer: fn(u64): V): V {
        if (existing := _.get(key)) {
            return existing;
        }
        const computed = producer(key);
        * = _.set(key, computed);
        return computed;
    }

    pub fn remove(*_, key: u64): V? {
        if (idx := _.findSlot(key)) {
            const prev = _.slots.ptr[idx].value;
            _.slots.ptr[idx] = UnboundSlotU64<V>.empty();
            _.slots.ptr[idx].state = UnboundSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            _.slots.ptr[i] = UnboundSlotU64<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn flush(*_) {
        _.clear();
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn hits(): u64 {
        return _.stats.hits;
    }

    pub fn misses(): u64 {
        return _.stats.misses;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        return m;
    }
}

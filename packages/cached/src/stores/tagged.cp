// Tag-based bulk invalidation cache (`TaggedCache<V>`) & optimistic-CAS / epoch cache (`VersionedCache<V>`)

import { bytesEq } from "../traits.cp";
import {
    CacheClock,
    CacheMetrics,
    CacheVec,
    KeyHasher,
    NO_EXPIRATION_NS,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "../traits.cp";

// ============================================================================
// TaggedCache<V> — Tag-Indexed Bulk Invalidation Cache
// ============================================================================

pub const MAX_TAGS_PER_ENTRY: usize = 8;

enum TaggedSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct TaggedSlot<V> {
    pub state: TaggedSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,
    pub tag_hashes: [8]u64,
    pub tag_count: usize,
    pub expires_at_ns: i64,

    pub static fn empty(): TaggedSlot<V> {
        let e: [0]u8 = [];
        return TaggedSlot<V> {
            state: TaggedSlotState.Empty,
            hash: 0,
            key: e[0..0],
            value: null,
            tag_hashes: [0; 8],
            tag_count: 0,
            expires_at_ns: NO_EXPIRATION_NS,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }

    pub fn hasTagHash(th: u64): bool {
        let i: usize = 0;
        while (i < _.tag_count) {
            if (_.tag_hashes[i] == th) return true;
            i += 1;
        }
        return false;
    }
}

/// Telemetry for `TaggedCache<V>`.
pub struct TaggedCacheStats {
    pub tag_invalidations: u64,
    pub entries_invalidated_by_tag: u64,
    pub metrics: CacheMetrics,
}

/// Cache supporting up to 8 dependency tags per entry for O(N) bulk invalidation
/// (e.g., invalidating all cached pages tagged `"user:42"` or `"tenant:acme"`).
pub struct TaggedCache<V> {
    pub slots: CacheVec<TaggedSlot<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub tag_invalidations: u64,
    pub entries_invalidated_by_tag: u64,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub static fn new(): TaggedCache<V> {
        return TaggedCache<V>.withCapacity(32);
    }

    pub static fn withCapacity(capacity: usize): TaggedCache<V> {
        const cap = tableCapacityFor(capacity);
        let vec = CacheVec<TaggedSlot<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(TaggedSlot<V>.empty());
            i += 1;
        }
        return TaggedCache<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            tag_invalidations: 0,
            entries_invalidated_by_tag: 0,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: CacheMetrics.new(),
        };
    }

    pub static fn withVirtualClock(start_ns: i64): TaggedCache<V> {
        let c = TaggedCache<V>.new();
        c.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TaggedSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            i += 1;
        }
        _.slots.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<TaggedSlot<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(TaggedSlot<V>.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == TaggedSlotState.Occupied) {
                let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                while (new_vec.ptr[idx].state == TaggedSlotState.Occupied) {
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

    fn findSlot(key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) return null;
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TaggedSlotState.Empty) return null;
            if (st == TaggedSlotState.Occupied &&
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

    /// Inserts `key` -> `value` associated with `tags` and optional `ttl_ns` (`0` = no expiry).
    pub fn setWithTags(*_, key: []const u8, value: V, tags: []const []const u8, ttl_ns: i64): V? {
        if (_.slots.len == 0) {
            if (!_.rehash(16)) return null;
        } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return null;
        }
        let thashes: [8]u64 = [0; 8];
        let tcnt: usize = 0;
        let ti: usize = 0;
        while (ti < tags.len && tcnt < MAX_TAGS_PER_ENTRY) {
            thashes[tcnt] = _.hasher.hashBytes(tags[ti]);
            tcnt += 1;
            ti += 1;
        }
        const now_ns = _.clock.nowNs();
        const exp_ns: i64 = if (ttl_ns > 0) (now_ns + ttl_ns) else NO_EXPIRATION_NS;
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TaggedSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const kcopy = cloneKeyBytes(key) catch return null;
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = TaggedSlot<V> {
                    state: TaggedSlotState.Occupied,
                    hash: hash,
                    key: kcopy,
                    value: value,
                    tag_hashes: thashes,
                    tag_count: tcnt,
                    expires_at_ns: exp_ns,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return null;
            }
            if (st == TaggedSlotState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, key)) {
                const prev = _.slots.ptr[idx].value;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].tag_hashes = thashes;
                _.slots.ptr[idx].tag_count = tcnt;
                _.slots.ptr[idx].expires_at_ns = exp_ns;
                _.stats.recordUpdate();
                return prev;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Appends an additional tag to an existing entry (up to `MAX_TAGS_PER_ENTRY`).
    pub fn addTag(*_, key: []const u8, tag: []const u8): bool {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const th = _.hasher.hashBytes(tag);
            if (_.slots.ptr[idx].hasTagHash(th)) return true;
            if (_.slots.ptr[idx].tag_count >= MAX_TAGS_PER_ENTRY) return false;
            _.slots.ptr[idx].tag_hashes[_.slots.ptr[idx].tag_count] = th;
            _.slots.ptr[idx].tag_count += 1;
            return true;
        }
        return false;
    }

    pub fn get(*_, key: []const u8): V? {
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                freeKeyBytes(_.slots.ptr[idx].key);
                _.slots.ptr[idx] = TaggedSlot<V>.empty();
                _.slots.ptr[idx].state = TaggedSlotState.Tombstone;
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

    pub fn remove(*_, key: []const u8): V? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            const prev = _.slots.ptr[idx].value;
            freeKeyBytes(_.slots.ptr[idx].key);
            _.slots.ptr[idx] = TaggedSlot<V>.empty();
            _.slots.ptr[idx].state = TaggedSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return prev;
        }
        return null;
    }

    /// Invalidates every entry carrying `tag`, returning the count removed.
    pub fn invalidateTag(*_, tag: []const u8): usize {
        const th = _.hasher.hashBytes(tag);
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TaggedSlotState.Occupied && _.slots.ptr[i].hasTagHash(th)) {
                freeKeyBytes(_.slots.ptr[i].key);
                _.slots.ptr[i] = TaggedSlot<V>.empty();
                _.slots.ptr[i].state = TaggedSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordRemoval();
                removed += 1;
            }
            i += 1;
        }
        _.tag_invalidations += 1;
        _.entries_invalidated_by_tag += removed as u64;
        _.stats.current_len = _.count;
        return removed;
    }

    /// Invalidates entries matching any tag in `tags`, returning total count removed.
    pub fn invalidateAnyTag(*_, tags: []const []const u8): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < tags.len) {
            total += _.invalidateTag(tags[i]);
            i += 1;
        }
        return total;
    }

    /// Counts how many live entries currently carry `tag`.
    pub fn countByTag(tag: []const u8): usize {
        const now_ns = _.clock.nowNs();
        const th = _.hasher.hashBytes(tag);
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TaggedSlotState.Occupied &&
                !_.slots.ptr[i].isExpiredAt(now_ns) &&
                _.slots.ptr[i].hasTagHash(th))
            {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TaggedSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            _.slots.ptr[i] = TaggedSlot<V>.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.count; }

    pub fn taggedStats(): TaggedCacheStats {
        let m = _.stats;
        m.current_len = _.count;
        return TaggedCacheStats {
            tag_invalidations: _.tag_invalidations,
            entries_invalidated_by_tag: _.entries_invalidated_by_tag,
            metrics: m,
        };
    }
}

// ============================================================================
// VersionedCache<V> — Optimistic CAS & Monotonic Epoch Invalidation Cache
// ============================================================================

/// Value paired with its per-key monotonic version and cache epoch.
pub struct VersionedValue<V> {
    pub value: V,
    pub version: u64,
    pub epoch: u64,
}

struct VersionedSlot<V> {
    pub state: TaggedSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: V?,
    pub version: u64,
    pub epoch: u64,

    pub static fn empty(): VersionedSlot<V> {
        let e: [0]u8 = [];
        return VersionedSlot<V> {
            state: TaggedSlotState.Empty,
            hash: 0,
            key: e[0..0],
            value: null,
            version: 0,
            epoch: 0,
        };
    }
}

/// Cache providing per-key optimistic Compare-And-Swap (`compareAndSwap`) and O(1)
/// global logical invalidation via `bumpEpoch()`.
pub struct VersionedCache<V> {
    pub slots: CacheVec<VersionedSlot<V> >,
    pub count: usize,
    pub tombstones: usize,
    pub current_epoch: u64,
    pub cas_successes: u64,
    pub cas_failures: u64,
    pub hasher: KeyHasher,
    pub stats: CacheMetrics,

    pub static fn new(): VersionedCache<V> {
        const cap = tableCapacityFor(32);
        let vec = CacheVec<VersionedSlot<V> >.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = vec.push(VersionedSlot<V>.empty());
            i += 1;
        }
        return VersionedCache<V> {
            slots: vec,
            count: 0,
            tombstones: 0,
            current_epoch: 1,
            cas_successes: 0,
            cas_failures: 0,
            hasher: KeyHasher.defaultHasher(),
            stats: CacheMetrics.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == TaggedSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
            }
            i += 1;
        }
        _.slots.deinit();
        _.count = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<VersionedSlot<V> >.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(VersionedSlot<V>.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let live: usize = 0;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == TaggedSlotState.Occupied) {
                if (_.slots.ptr[j].epoch < _.current_epoch) {
                    freeKeyBytes(_.slots.ptr[j].key);
                } else {
                    let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                    while (new_vec.ptr[idx].state == TaggedSlotState.Occupied) {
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
        return true;
    }

    fn findSlot(key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) return null;
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TaggedSlotState.Empty) return null;
            if (st == TaggedSlotState.Occupied &&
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

    /// O(1) logical invalidation of all entries written in prior epochs.
    pub fn bumpEpoch(*_): u64 {
        _.current_epoch += 1;
        _.stats.recordClear();
        return _.current_epoch;
    }

    /// Inserts or updates `key`, returning its newly assigned monotonic version number.
    pub fn set(*_, key: []const u8, value: V): u64 {
        if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return 0;
        }
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == TaggedSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const kcopy = cloneKeyBytes(key) catch return 0;
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = VersionedSlot<V> {
                    state: TaggedSlotState.Occupied,
                    hash: hash,
                    key: kcopy,
                    value: value,
                    version: 1,
                    epoch: _.current_epoch,
                };
                _.count += 1;
                _.stats.recordInsert();
                return 1;
            }
            if (st == TaggedSlotState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, key)) {
                const next_ver = _.slots.ptr[idx].version + 1;
                _.slots.ptr[idx].value = value;
                _.slots.ptr[idx].version = next_ver;
                _.slots.ptr[idx].epoch = _.current_epoch;
                _.stats.recordUpdate();
                return next_ver;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return 0;
    }

    /// Reads `key`, returning `VersionedValue<V>` if present in the current epoch.
    pub fn get(*_, key: []const u8): VersionedValue<V>? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].epoch < _.current_epoch) {
                _.stats.recordMiss();
                return null;
            }
            if (val := _.slots.ptr[idx].value) {
                _.stats.recordHit();
                return VersionedValue<V> {
                    value: val,
                    version: _.slots.ptr[idx].version,
                    epoch: _.slots.ptr[idx].epoch,
                };
            }
        }
        _.stats.recordMiss();
        return null;
    }

    /// Atomically updates `key` to `new_value` only if its current version equals `expected_version`.
    /// Returns the new version on success, or `null` on version mismatch / missing key.
    pub fn compareAndSwap(*_, key: []const u8, expected_version: u64, new_value: V): u64? {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlot(key, hash)) {
            if (_.slots.ptr[idx].epoch == _.current_epoch && _.slots.ptr[idx].version == expected_version) {
                const next_ver = expected_version + 1;
                _.slots.ptr[idx].value = new_value;
                _.slots.ptr[idx].version = next_ver;
                _.cas_successes += 1;
                _.stats.recordUpdate();
                return next_ver;
            }
        }
        _.cas_failures += 1;
        return null;
    }

    pub fn epoch(): u64 { return _.current_epoch; }
}

// Negative caching (`NegativeCache<V>`) & write-behind coalescing buffer (`WriteBehindBuffer<V>`)

import { Duration } from "../traits.cp";
import {
    CacheClock,
    CacheMetrics,
    CacheVec,
    KeyValuePair,
    NO_EXPIRATION_NS,
    secsToNanos,
} from "../traits.cp";
import { LruTtlCache } from "./lru_ttl.cp";
import { UnboundCache } from "./unbound.cp";

// ============================================================================
// NegativeCache<V> — Positive + Negative (Not-Found Tombstone) Cache
// ============================================================================

/// Distinguishes a cached positive value from a cached negative (not-found) tombstone.
pub enum NegativeEntryKind: u8 {
    Positive = 0,
    Negative = 1,
}

/// Stored entry inside `NegativeCache<V>`.
pub struct NegativeEntry<V> {
    pub kind: NegativeEntryKind,
    pub value: V?,
}

/// Result of a `NegativeCache.get()` lookup.
pub enum NegativeLookupStatus: u8 {
    /// Positive value was cached and returned.
    PositiveHit = 0,
    /// Negative (absent) result was cached; caller should NOT query backing store.
    NegativeHit = 1,
    /// Key was not in cache (or expired); caller should query backing store.
    CacheMiss = 2,
}

pub struct NegativeLookup<V> {
    pub status: NegativeLookupStatus,
    pub value: V?,

    pub static fn positive(v: V): NegativeLookup<V> {
        return NegativeLookup<V> {
            status: NegativeLookupStatus.PositiveHit,
            value: v,
        };
    }

    pub static fn negative(): NegativeLookup<V> {
        return NegativeLookup<V> {
            status: NegativeLookupStatus.NegativeHit,
            value: null,
        };
    }

    pub static fn miss(): NegativeLookup<V> {
        return NegativeLookup<V> {
            status: NegativeLookupStatus.CacheMiss,
            value: null,
        };
    }

    pub fn isHit(): bool {
        return _.status != NegativeLookupStatus.CacheMiss;
    }

    pub fn isNegativeHit(): bool {
        return _.status == NegativeLookupStatus.NegativeHit;
    }

    pub fn isPositiveHit(): bool {
        return _.status == NegativeLookupStatus.PositiveHit;
    }
}

/// Telemetry for `NegativeCache<V>`.
pub struct NegativeCacheStats {
    pub positive_hits: u64,
    pub negative_hits: u64,
    pub misses: u64,
    pub positive_inserts: u64,
    pub negative_inserts: u64,
    pub current_len: usize,

    pub static fn new(): NegativeCacheStats {
        return NegativeCacheStats {
            positive_hits: 0,
            negative_hits: 0,
            misses: 0,
            positive_inserts: 0,
            negative_inserts: 0,
            current_len: 0,
        };
    }

    pub fn totalHitRatio(): f64 {
        const total = _.positive_hits + _.negative_hits + _.misses;
        if (total == 0) return 0.0;
        return ((_.positive_hits + _.negative_hits) as f64) / (total as f64);
    }
}

/// Bounded LRU+TTL cache that caches both positive values and negative (absent) tombstones
/// with independent TTLs, preventing repeated backing-store lookups for missing keys.
pub struct NegativeCache<V> {
    pub store: LruTtlCache<NegativeEntry<V> >,
    pub positive_ttl_ns: i64,
    pub negative_ttl_ns: i64,
    pub stats: NegativeCacheStats,

    pub static fn new(max_size: usize, positive_ttl_ns: i64, negative_ttl_ns: i64): NegativeCache<V> {
        const pos_ttl: i64 = if (positive_ttl_ns > 0) positive_ttl_ns else secsToNanos(60);
        const neg_ttl: i64 = if (negative_ttl_ns > 0) negative_ttl_ns else secsToNanos(5);
        return NegativeCache<V> {
            store: LruTtlCache<NegativeEntry<V> >.withSizeAndLifespanNs(max_size, pos_ttl),
            positive_ttl_ns: pos_ttl,
            negative_ttl_ns: neg_ttl,
            stats: NegativeCacheStats.new(),
        };
    }

    pub static fn withVirtualClock(
        max_size: usize,
        positive_ttl_ns: i64,
        negative_ttl_ns: i64,
        start_ns: i64,
    ): NegativeCache<V> {
        let c = NegativeCache<V>.new(max_size, positive_ttl_ns, negative_ttl_ns);
        c.store.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn advanceClockNs(*_, delta_ns: i64) {
        _.store.clock.advanceNs(delta_ns);
    }

    /// Inserts a positive cached value with `positive_ttl_ns`.
    pub fn setPositive(*_, key: []const u8, value: V) {
        * = _.store.setWithLifespanNs(key, NegativeEntry<V> {
            kind: NegativeEntryKind.Positive,
            value: value,
        }, _.positive_ttl_ns);
        _.stats.positive_inserts += 1;
        _.stats.current_len = _.store.len();
    }

    /// Inserts a negative (not-found) tombstone with `negative_ttl_ns`.
    pub fn setNegative(*_, key: []const u8) {
        * = _.store.setWithLifespanNs(key, NegativeEntry<V> {
            kind: NegativeEntryKind.Negative,
            value: null,
        }, _.negative_ttl_ns);
        _.stats.negative_inserts += 1;
        _.stats.current_len = _.store.len();
    }

    /// Inserts either a positive value (if `opt != null`) or a negative tombstone (if `opt == null`).
    pub fn setOptional(*_, key: []const u8, opt: V?) {
        if (val := opt) {
            _.setPositive(key, val);
        } else {
            _.setNegative(key);
        }
    }

    /// Looks up `key`, distinguishing `PositiveHit`, `NegativeHit`, and `CacheMiss`.
    pub fn get(*_, key: []const u8): NegativeLookup<V> {
        if (entry := _.store.get(key)) {
            if (entry.kind == NegativeEntryKind.Positive) {
                if (val := entry.value) {
                    _.stats.positive_hits += 1;
                    return NegativeLookup<V>.positive(val);
                }
            }
            _.stats.negative_hits += 1;
            return NegativeLookup<V>.negative();
        }
        _.stats.misses += 1;
        return NegativeLookup<V>.miss();
    }

    pub fn remove(*_, key: []const u8): bool {
        const res = _.store.remove(key) != null;
        _.stats.current_len = _.store.len();
        return res;
    }

    pub fn pruneExpired(*_): usize {
        const n = _.store.pruneExpired();
        _.stats.current_len = _.store.len();
        return n;
    }

    pub fn clear(*_) {
        _.store.clear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize { return _.store.len(); }

    pub fn getStats(): NegativeCacheStats {
        let s = _.stats;
        s.current_len = _.store.len();
        return s;
    }
}

// ============================================================================
// WriteBehindBuffer<V> — Coalescing Dirty-Write Batch Buffer
// ============================================================================

/// Kind of buffered mutation in `WriteBehindBuffer<V>`.
pub enum WriteBehindOpKind: u8 {
    Put = 0,
    Delete = 1,
}

/// Single coalesced mutation entry pending flush to a backing store.
pub struct WriteBehindOp<V> {
    pub kind: WriteBehindOpKind,
    pub value: V?,
}

/// Coalesces multiple writes/deletes to the same key into a single pending operation
/// before flushing to a slower persistent or remote store.
pub struct WriteBehindBuffer<V> {
    pub pending: UnboundCache<WriteBehindOp<V> >,
    pub max_batch_size: usize,
    pub total_enqueued: u64,
    pub total_coalesced: u64,
    pub total_flushed: u64,

    pub static fn new(max_batch_size: usize): WriteBehindBuffer<V> {
        return WriteBehindBuffer<V> {
            pending: UnboundCache<WriteBehindOp<V> >.withCapacity(if (max_batch_size > 0) max_batch_size else 64),
            max_batch_size: if (max_batch_size > 0) max_batch_size else 64,
            total_enqueued: 0,
            total_coalesced: 0,
            total_flushed: 0,
        };
    }

    pub fn deinit(*_) {
        _.pending.deinit();
    }

    /// Buffers a `Put` for `key`. Returns `true` if the batch has reached `max_batch_size`.
    pub fn put(*_, key: []const u8, value: V): bool {
        _.total_enqueued += 1;
        if (_.pending.set(key, WriteBehindOp<V> { kind: WriteBehindOpKind.Put, value: value }) != null) {
            _.total_coalesced += 1;
        }
        return _.pending.len() >= _.max_batch_size;
    }

    /// Buffers a `Delete` for `key`. Returns `true` if the batch has reached `max_batch_size`.
    pub fn delete(*_, key: []const u8): bool {
        _.total_enqueued += 1;
        if (_.pending.set(key, WriteBehindOp<V> { kind: WriteBehindOpKind.Delete, value: null }) != null) {
            _.total_coalesced += 1;
        }
        return _.pending.len() >= _.max_batch_size;
    }

    /// Reads the latest pending mutation for `key` (read-your-own-writes), or `null` if none pending.
    pub fn peekPending(key: []const u8): WriteBehindOp<V>? {
        return _.pending.peek(key);
    }

    /// Drains all pending operations by invoking `sink(key, op)` for each coalesced key, then clears.
    pub fn flushWith(*_, sink: fn([]const u8, WriteBehindOp<V>): void): usize {
        let entries = CacheVec<KeyValuePair<WriteBehindOp<V> > >.new();
        defer entries.deinit();
        _.pending.collectEntries(&entries);
        let i: usize = 0;
        while (i < entries.len) {
            sink(entries.ptr[i].key, entries.ptr[i].value);
            i += 1;
        }
        const flushed = entries.len;
        _.total_flushed += flushed as u64;
        _.pending.clear();
        return flushed;
    }

    pub fn pendingLen(): usize {
        return _.pending.len();
    }

    pub fn isReadyToFlush(): bool {
        return _.pending.len() >= _.max_batch_size;
    }
}

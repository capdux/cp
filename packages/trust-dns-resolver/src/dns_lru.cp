// Source: crates.io/trust-dns-resolver@0.23.2 (src/dns_lru.rs)
// Bounded DNS LRU cache with positive/negative TTL clamping, min/max TTL bounds,
// record partitioning by (Name, RecordType, DNSClass), LRU eviction, and cache metrics.

import {
    Query,
    LowerQuery,
    Record,
    DNSClass,
    RecordType,
    Name,
} from "trust-dns-proto";
import { ResolveErr, ResolveError, ResolveErrorKind } from "./error.cp";
import { ResolverOpts } from "./config.cp";
import { Lookup, MAX_TTL } from "./lookup.cp";

const std = @import("std");

/// TTL clamping configuration for `DnsLru`.
@[Copy, Clone, Debug]
pub struct TtlConfig {
    /// Minimum TTL in seconds for positive responses (defaults to 0).
    positive_min_ttl_secs: u32? = null;
    /// Minimum TTL in seconds for negative responses (defaults to 0).
    negative_min_ttl_secs: u32? = null;
    /// Maximum TTL in seconds for positive responses (defaults to `MAX_TTL` = 86400).
    positive_max_ttl_secs: u32? = null;
    /// Maximum TTL in seconds for negative responses (defaults to `MAX_TTL` = 86400).
    negative_max_ttl_secs: u32? = null;

    pub static fn default(): TtlConfig {
        return TtlConfig {};
    }

    pub static fn fromOpts(opts: ResolverOpts): TtlConfig {
        return TtlConfig {
            positive_min_ttl_secs: opts.positive_min_ttl_secs,
            negative_min_ttl_secs: opts.negative_min_ttl_secs,
            positive_max_ttl_secs: opts.positive_max_ttl_secs,
            negative_max_ttl_secs: opts.negative_max_ttl_secs,
        };
    }

    pub fn effectivePositiveMin(): u32 {
        return _.positive_min_ttl_secs ?? 0;
    }

    pub fn effectiveNegativeMin(): u32 {
        return _.negative_min_ttl_secs ?? 0;
    }

    pub fn effectivePositiveMax(): u32 {
        return _.positive_max_ttl_secs ?? MAX_TTL;
    }

    pub fn effectiveNegativeMax(): u32 {
        return _.negative_max_ttl_secs ?? MAX_TTL;
    }

    pub fn clampPositiveTtl(raw_ttl_secs: u32): u32 {
        const min_v = _.effectivePositiveMin();
        const max_v = _.effectivePositiveMax();
        const capped = if (raw_ttl_secs > max_v) max_v else raw_ttl_secs;
        return if (capped < min_v) min_v else capped;
    }

    pub fn clampNegativeTtl(raw_ttl_secs: u32): u32 {
        const min_v = _.effectiveNegativeMin();
        const max_v = _.effectiveNegativeMax();
        const capped = if (raw_ttl_secs > max_v) max_v else raw_ttl_secs;
        return if (capped < min_v) min_v else capped;
    }
}

/// Discriminant for a cached lookup outcome (positive records vs cached negative error).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LruOutcomeKind: u8 {
    Positive = 0,
    Negative = 1,
}

/// Cached value stored in `DnsLru`: either a positive `Lookup` or a negative `ResolveError`,
/// together with its `valid_until_ms` expiration timestamp.
pub struct LruValue {
    outcome: LruOutcomeKind = LruOutcomeKind.Positive;
    lookup: Lookup? = null;
    negative_error: ResolveError? = null;
    valid_until_ms: u64 = 0;

    pub static fn positive(lookup: Lookup, valid_until_ms: u64): LruValue {
        return LruValue {
            outcome: LruOutcomeKind.Positive,
            lookup: lookup,
            negative_error: null,
            valid_until_ms: valid_until_ms,
        };
    }

    pub static fn negative(res_err: ResolveError, valid_until_ms: u64): LruValue {
        return LruValue {
            outcome: LruOutcomeKind.Negative,
            lookup: null,
            negative_error: res_err,
            valid_until_ms: valid_until_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.lookup != null) {
            _.lookup.?.deinit(alloc);
            _.lookup = null;
        }
        if (_.negative_error != null) {
            _.negative_error.?.deinit(alloc);
            _.negative_error = null;
        }
    }

    pub fn isPositive(): bool {
        return _.outcome == LruOutcomeKind.Positive;
    }

    pub fn isNegative(): bool {
        return _.outcome == LruOutcomeKind.Negative;
    }

    /// Returns `true` if this entry is still valid at `now_ms` (`now_ms <= valid_until_ms`).
    pub fn isCurrent(now_ms: u64): bool {
        return now_ms <= _.valid_until_ms;
    }

    /// Returns the remaining TTL in milliseconds at `now_ms` (saturating at 0).
    pub fn remainingTtlMs(now_ms: u64): u64 {
        if (now_ms >= _.valid_until_ms) {
            return 0;
        }
        return _.valid_until_ms - now_ms;
    }

    /// Returns the remaining TTL in whole seconds at `now_ms`.
    pub fn remainingTtlSecs(now_ms: u64): u32 {
        const rem_secs = _.remainingTtlMs(now_ms) / 1000;
        if (rem_secs > (MAX_TTL as u64)) {
            return MAX_TTL;
        }
        return rem_secs as u32;
    }

    /// Produce a cloned `LruLookupResult` with every record's TTL (or negative_ttl) decremented
    /// to reflect the remaining lifetime at `now_ms`.
    pub fn toResultWithUpdatedTtl(
        alloc: std.mem.Allocator,
        now_ms: u64,
    ): ResolveErr!LruLookupResult {
        const rem_secs = _.remainingTtlSecs(now_ms);
        if (_.outcome == LruOutcomeKind.Positive) {
            if (lk := _.lookup) {
                const updated = lk.withUpdatedTtl(alloc, rem_secs, _.valid_until_ms)?;
                return LruLookupResult.positive(updated);
            }
            return ResolveErr.CacheMiss;
        }
        if (ne := _.negative_error) {
            let cloned = ne.clone(alloc)?;
            cloned.setNegativeTtl(rem_secs);
            return LruLookupResult.negative(cloned);
        }
        return ResolveErr.CacheMiss;
    }
}

/// Result returned by `DnsLru.get`: either a positive `Lookup` or a cached negative `ResolveError`.
pub struct LruLookupResult {
    outcome: LruOutcomeKind = LruOutcomeKind.Positive;
    lookup: Lookup? = null;
    negative_error: ResolveError? = null;

    pub static fn positive(lookup: Lookup): LruLookupResult {
        return LruLookupResult {
            outcome: LruOutcomeKind.Positive,
            lookup: lookup,
            negative_error: null,
        };
    }

    pub static fn negative(res_err: ResolveError): LruLookupResult {
        return LruLookupResult {
            outcome: LruOutcomeKind.Negative,
            lookup: null,
            negative_error: res_err,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.lookup != null) {
            _.lookup.?.deinit(alloc);
            _.lookup = null;
        }
        if (_.negative_error != null) {
            _.negative_error.?.deinit(alloc);
            _.negative_error = null;
        }
    }

    pub fn isPositive(): bool {
        return _.outcome == LruOutcomeKind.Positive;
    }

    pub fn isNegative(): bool {
        return _.outcome == LruOutcomeKind.Negative;
    }

    pub fn takeLookup(*_): Lookup? {
        const out = _.lookup;
        _.lookup = null;
        return out;
    }

    pub fn takeNegativeError(*_): ResolveError? {
        const out = _.negative_error;
        _.negative_error = null;
        return out;
    }
}

/// Runtime hit/miss/eviction counters for `DnsLru`.
@[Copy, Clone, Debug]
pub struct LruCacheStats {
    hits: u64 = 0;
    misses: u64 = 0;
    expired_evictions: u64 = 0;
    capacity_evictions: u64 = 0;
    positive_insertions: u64 = 0;
    negative_insertions: u64 = 0;

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) {
            return 0.0;
        }
        return (_.hits as f64) / (total as f64);
    }
}

/// Internal entry stored in `DnsLru` with monotonic `last_access` counter for LRU eviction.
pub struct LruCacheEntry {
    key: LowerQuery = LowerQuery.fromQuery(Query.new());
    value: LruValue = LruValue {},
    last_access: u64 = 0;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Record paired with its wire TTL for `DnsLru.insert`.
pub struct RecordWithTtl {
    record: Record = Record.new(),
    ttl: u32 = 0,
}

/// Bounded LRU eviction cache specifically for DNS lookups (positive and negative responses).
pub struct DnsLru {
    entries: std.ArrayListUnmanaged(LruCacheEntry) = std.ArrayListUnmanaged(LruCacheEntry).empty;
    capacity: usize = 32;
    ttl_config: TtlConfig = TtlConfig.default();
    access_clock: u64 = 0;
    stats: LruCacheStats = LruCacheStats {};

    /// Construct a new `DnsLru` with maximum `capacity` entries and `ttl_cfg` bounds.
    pub static fn init(capacity: usize, ttl_cfg: TtlConfig): DnsLru {
        return DnsLru {
            entries: std.ArrayListUnmanaged(LruCacheEntry).empty,
            capacity: capacity,
            ttl_config: ttl_cfg,
            access_clock: 0,
            stats: LruCacheStats {},
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn getCapacity(): usize {
        return _.capacity;
    }

    pub fn getTtlConfig(): TtlConfig {
        return _.ttl_config;
    }

    pub fn getStats(): LruCacheStats {
        return _.stats;
    }

    fn nextClock(*_): u64 {
        _.access_clock += 1;
        return _.access_clock;
    }

    fn findIndex(key: LowerQuery): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.equals(key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn removeAt(*_, alloc: std.mem.Allocator, idx: usize) {
        _.entries.items[idx].deinit(alloc);
        * = _.entries.swapRemove(idx);
    }

    fn evictLeastRecentlyUsed(*_, alloc: std.mem.Allocator) {
        if (_.entries.items.len == 0) {
            return;
        }
        let lru_idx: usize = 0;
        let min_access: u64 = _.entries.items[0].last_access;
        let i: usize = 1;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].last_access < min_access) {
                min_access = _.entries.items[i].last_access;
                lru_idx = i;
            }
            i += 1;
        }
        _.removeAt(alloc, lru_idx);
        _.stats.capacity_evictions += 1;
    }

    fn putEntry(*_, alloc: std.mem.Allocator, key: LowerQuery, val: LruValue): ResolveErr!void {
        if (_.capacity == 0) {
            return;
        }
        const clk = _.nextClock();
        if (idx := _.findIndex(key)) {
            _.entries.items[idx].value.deinit(alloc);
            _.entries.items[idx].value = val;
            _.entries.items[idx].last_access = clk;
            return;
        }
        if (_.entries.items.len >= _.capacity) {
            _.evictLeastRecentlyUsed(alloc);
        }
        _.entries.append(alloc, LruCacheEntry {
            key: key,
            value: val,
            last_access: clk,
        }) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    /// Insert a positive set of records for `query`, computing the minimum TTL across all
    /// records and clamping it to `[positive_min_ttl, positive_max_ttl]`.
    /// Returns a cloned `Lookup` with the computed `valid_until_ms`.
    pub fn insert(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        records: []const Record,
        now_ms: u64,
    ): ResolveErr!Lookup {
        const max_pos = _.ttl_config.effectivePositiveMax();
        const min_pos = _.ttl_config.effectivePositiveMin();
        let min_ttl: u32 = max_pos;
        let i: usize = 0;
        while (i < records.len) {
            const r_ttl = records[i].getTtl();
            if (r_ttl < min_ttl) {
                min_ttl = r_ttl;
            }
            i += 1;
        }
        const clamped_ttl = if (min_ttl < min_pos) min_pos else min_ttl;
        const valid_until_ms = now_ms + ((clamped_ttl as u64) * 1000);

        let lookup = Lookup.newWithDeadline(alloc, query, records, valid_until_ms)?;
        errdefer lookup.deinit(alloc);
        if (_.capacity > 0) {
            const cached_copy = lookup.clone(alloc)?;
            _.putEntry(alloc, query.toLower(), LruValue.positive(cached_copy, valid_until_ms))?;
            _.stats.positive_insertions += 1;
        }
        return lookup;
    }

    /// Partition `records` by `(record.name, record.record_type, record.dns_class)` and insert
    /// each group into the cache, returning the `Lookup` matching `original_query` if present.
    pub fn insertRecords(
        *_,
        alloc: std.mem.Allocator,
        original_query: Query,
        records: []const Record,
        now_ms: u64,
    ): ResolveErr!Lookup? {
        if (records.len == 0) {
            return null;
        }

        let processed = std.ArrayListUnmanaged(bool).empty;
        defer processed.deinit(alloc);
        processed.appendNTimes(alloc, false, records.len) catch {
            return ResolveErr.OutOfMemory;
        };

        const orig_lower = original_query.toLower();
        let matched_lookup: Lookup? = null;

        let i: usize = 0;
        while (i < records.len) {
            if (processed.items[i]) {
                i += 1;
                continue;
            }
            let q = Query.init(
                records[i].getName(),
                records[i].getRecordType(),
                records[i].getDnsClass(),
            );
            const q_lower = q.toLower();

            let group = std.ArrayListUnmanaged(Record).empty;
            defer group.deinit(alloc);

            let j: usize = i;
            while (j < records.len) {
                if (!processed.items[j]) {
                    const cand = Query.init(
                        records[j].getName(),
                        records[j].getRecordType(),
                        records[j].getDnsClass(),
                    );
                    if (cand.toLower().equals(q_lower)) {
                        processed.items[j] = true;
                        group.append(alloc, records[j]) catch {
                            if (matched_lookup != null) {
                                matched_lookup.?.deinit(alloc);
                            }
                            return ResolveErr.OutOfMemory;
                        };
                    }
                }
                j += 1;
            }

            let inserted = _.insert(alloc, q, group.items, now_ms) catch |e| {
                if (matched_lookup != null) {
                    matched_lookup.?.deinit(alloc);
                }
                return e;
            };

            if (q_lower.equals(orig_lower)) {
                if (matched_lookup != null) {
                    matched_lookup.?.deinit(alloc);
                }
                matched_lookup = inserted;
            } else {
                inserted.deinit(alloc);
            }

            i += 1;
        }

        return matched_lookup;
    }

    /// Cache an already-resolved `Lookup` under a different `query` (e.g., CNAME alias)
    /// for `ttl_secs` seconds from `now_ms`.
    pub fn duplicate(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        lookup: *const Lookup,
        ttl_secs: u32,
        now_ms: u64,
    ): ResolveErr!Lookup {
        const clamped = _.ttl_config.clampPositiveTtl(ttl_secs);
        const valid_until_ms = now_ms + ((clamped as u64) * 1000);
        let out = Lookup.newWithDeadline(alloc, query, lookup.recordsSlice(), valid_until_ms)?;
        errdefer out.deinit(alloc);
        if (_.capacity > 0) {
            const cached_copy = out.clone(alloc)?;
            _.putEntry(alloc, query.toLower(), LruValue.positive(cached_copy, valid_until_ms))?;
            _.stats.positive_insertions += 1;
        }
        return out;
    }

    /// Cache a negative response (`ResolveErrorKind.NoRecordsFound`) if it carries a `negative_ttl`,
    /// clamping the TTL to `[negative_min_ttl, negative_max_ttl]`.
    /// Always returns the (potentially TTL-adjusted) `ResolveError`.
    pub fn negative(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        res_err: ResolveError,
        now_ms: u64,
    ): ResolveErr!ResolveError {
        let out_err = res_err.clone(alloc)?;
        errdefer out_err.deinit(alloc);
        if (out_err.isNoRecordsFound()) {
            if (raw_ttl := out_err.getNegativeTtl()) {
                const clamped_ttl = _.ttl_config.clampNegativeTtl(raw_ttl);
                out_err.setNegativeTtl(clamped_ttl);
                const valid_until_ms = now_ms + ((clamped_ttl as u64) * 1000);
                if (_.capacity > 0) {
                    const cached_err = out_err.clone(alloc)?;
                    _.putEntry(
                        alloc,
                        query.toLower(),
                        LruValue.negative(cached_err, valid_until_ms),
                    )?;
                    _.stats.negative_insertions += 1;
                }
            }
        }
        return out_err;
    }

    /// Look up `query` at `now_ms`.
    /// - If present and current (`now_ms <= valid_until_ms`), updates LRU recency and returns
    ///   a cloned `LruLookupResult` with decremented TTLs.
    /// - If present but expired, preemptively removes the entry and returns `null`.
    pub fn get(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        now_ms: u64,
    ): ResolveErr!LruLookupResult? {
        const key = query.toLower();
        if (idx := _.findIndex(key)) {
            if (_.entries.items[idx].value.isCurrent(now_ms)) {
                _.entries.items[idx].last_access = _.nextClock();
                _.stats.hits += 1;
                return _.entries.items[idx].value.toResultWithUpdatedTtl(alloc, now_ms)?;
            }
            // Expired entry: preemptively remove.
            _.removeAt(alloc, idx);
            _.stats.expired_evictions += 1;
            _.stats.misses += 1;
            return null;
        }
        _.stats.misses += 1;
        return null;
    }

    /// Check whether `query` is currently present and unexpired at `now_ms` without mutating stats.
    pub fn containsValid(query: Query, now_ms: u64): bool {
        if (idx := _.findIndex(query.toLower())) {
            return _.entries.items[idx].value.isCurrent(now_ms);
        }
        return false;
    }

    /// Sweep and evict all entries expired as of `now_ms`. Returns count evicted.
    pub fn evictExpired(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!_.entries.items[i].value.isCurrent(now_ms)) {
                _.removeAt(alloc, i);
                evicted += 1;
                _.stats.expired_evictions += 1;
            } else {
                i += 1;
            }
        }
        return evicted;
    }
}

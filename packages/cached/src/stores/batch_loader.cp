// Read-through, refresh-ahead & batch cache warmer utilities

import {
    CacheClock,
    CacheMetrics,
    CacheVec,
    KeyValuePair,
    Return,
    secsToNanos,
} from "../traits.cp";
import { LruTtlCache } from "./lru_ttl.cp";

// ============================================================================
// RefreshAheadCache<V> — Proactive Near-Expiry Refresh Cache
// ============================================================================

/// Outcome of a `RefreshAheadCache.get()` lookup.
pub enum RefreshAheadStatus: u8 {
    /// Entry is fresh and well above the refresh-ahead threshold.
    FreshHit = 0,
    /// Entry was served from cache AND proactively refreshed because remaining TTL <= `refresh_window_ns`.
    RefreshedHit = 1,
    /// Entry was missing or expired; loaded fresh from `loader`.
    LoadedMiss = 2,
}

pub struct RefreshAheadResult<V> {
    pub status: RefreshAheadStatus,
    pub value: V,

    pub fn wasCached(): bool {
        return _.status != RefreshAheadStatus.LoadedMiss;
    }

    pub fn triggeredRefresh(): bool {
        return _.status == RefreshAheadStatus.RefreshedHit;
    }
}

/// Bounded LRU+TTL cache that proactively reloads keys on read when their remaining TTL
/// drops within `refresh_window_ns`, smoothing tail latency on hot keys.
pub struct RefreshAheadCache<V> {
    pub store: LruTtlCache<V>,
    pub refresh_window_ns: i64,
    pub loader: fn([]const u8): V,
    pub proactive_refreshes: u64,
    pub cold_loads: u64,

    pub static fn new(
        max_size: usize,
        lifespan_ns: i64,
        refresh_window_ns: i64,
        loader: fn([]const u8): V,
    ): RefreshAheadCache<V> {
        return RefreshAheadCache<V> {
            store: LruTtlCache<V>.withSizeAndLifespanNs(max_size, lifespan_ns),
            refresh_window_ns: if (refresh_window_ns > 0) refresh_window_ns else 0,
            loader: loader,
            proactive_refreshes: 0,
            cold_loads: 0,
        };
    }

    pub static fn withVirtualClock(
        max_size: usize,
        lifespan_ns: i64,
        refresh_window_ns: i64,
        loader: fn([]const u8): V,
        start_ns: i64,
    ): RefreshAheadCache<V> {
        let c = RefreshAheadCache<V>.new(max_size, lifespan_ns, refresh_window_ns, loader);
        c.store.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn advanceClockNs(*_, delta_ns: i64) {
        _.store.clock.advanceNs(delta_ns);
    }

    /// Reads `key`, proactively reloading via `loader` if within `refresh_window_ns` of expiry.
    pub fn get(*_, key: []const u8): RefreshAheadResult<V> {
        const res = _.store.getWithStatus(key);
        if (res.isHit()) {
            if (val := res.value) {
                if (rem := res.remaining_ttl_ns) {
                    if (_.refresh_window_ns > 0 && rem <= _.refresh_window_ns) {
                        const fresh = _.loader(key);
                        * = _.store.set(key, fresh);
                        _.proactive_refreshes += 1;
                        return RefreshAheadResult<V> {
                            status: RefreshAheadStatus.RefreshedHit,
                            value: fresh,
                        };
                    }
                }
                return RefreshAheadResult<V> {
                    status: RefreshAheadStatus.FreshHit,
                    value: val,
                };
            }
        }
        const loaded = _.loader(key);
        * = _.store.set(key, loaded);
        _.cold_loads += 1;
        return RefreshAheadResult<V> {
            status: RefreshAheadStatus.LoadedMiss,
            value: loaded,
        };
    }

    /// Pre-warms a batch of keys by calling `loader(k)` for any key not already present.
    pub fn warmKeys(*_, keys_in: []const []const u8): usize {
        let loaded_count: usize = 0;
        let i: usize = 0;
        while (i < keys_in.len) {
            if (!_.store.containsKey(keys_in[i])) {
                const v = _.loader(keys_in[i]);
                * = _.store.set(keys_in[i], v);
                _.cold_loads += 1;
                loaded_count += 1;
            }
            i += 1;
        }
        return loaded_count;
    }

    pub fn invalidate(*_, key: []const u8): bool {
        return _.store.remove(key) != null;
    }

    pub fn clear(*_) {
        _.store.clear();
    }

    pub fn len(): usize { return _.store.len(); }
    pub fn metrics(): CacheMetrics { return _.store.metrics(); }
}

// ============================================================================
// BatchWarmReport — Cache Pre-Warming Summary
// ============================================================================

/// Summary returned by batch cache warming utilities.
pub struct BatchWarmReport {
    pub total_keys: usize,
    pub loaded: usize,
    pub already_present: usize,

    pub static fn new(total: usize, loaded: usize): BatchWarmReport {
        return BatchWarmReport {
            total_keys: total,
            loaded: loaded,
            already_present: if (total >= loaded) (total - loaded) else 0,
        };
    }

    pub fn loadedRatio(): f64 {
        if (_.total_keys == 0) return 0.0;
        return (_.loaded as f64) / (_.total_keys as f64);
    }
}

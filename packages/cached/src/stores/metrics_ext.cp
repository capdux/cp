// Cache observability suite: eviction ring log, sliding-window metrics, health checks & cache registry

import { bytesEq } from "../traits.cp";
import {
    CacheCapabilities,
    CacheMetrics,
    CacheVec,
    EvictionReason,
    EvictionRecord,
    cloneKeyBytes,
    freeKeyBytes,
} from "../traits.cp";

// ============================================================================
// EvictionLog — Bounded Ring Buffer of Recent Evictions
// ============================================================================

/// Fixed-capacity ring buffer recording the most recent `EvictionRecord` events for debugging.
pub struct EvictionLog {
    pub records: CacheVec<EvictionRecord>,
    pub max_records: usize,
    pub write_pos: usize,
    pub total_recorded: u64,

    pub static fn withCapacity(max_records: usize): EvictionLog {
        const cap: usize = if (max_records > 0) max_records else 16;
        return EvictionLog {
            records: CacheVec<EvictionRecord>.withCapacity(cap),
            max_records: cap,
            write_pos: 0,
            total_recorded: 0,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit();
        _.write_pos = 0;
        _.total_recorded = 0;
    }

    pub fn record(*_, key_hash: u64, reason: EvictionReason, now_ns: i64) {
        const rec = EvictionRecord.new(key_hash, reason, now_ns);
        if (_.records.len < _.max_records) {
            * = _.records.push(rec);
        } else {
            _.records.ptr[_.write_pos] = rec;
        }
        _.write_pos = (_.write_pos + 1) % _.max_records;
        _.total_recorded += 1;
    }

    pub fn len(): usize {
        return _.records.len;
    }

    pub fn totalRecorded(): u64 {
        return _.total_recorded;
    }

    pub fn countByReason(reason: EvictionReason): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.records.len) {
            if (_.records.ptr[i].reason == reason) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    pub fn clear(*_) {
        _.records.clear();
        _.write_pos = 0;
    }
}

// ============================================================================
// MetricsWindow — Sliding Window Hit/Miss & Eviction Rate Tracker
// ============================================================================

/// Bucket storing hit/miss/eviction counts for one time slice.
pub struct MetricsBucket {
    pub hits: u64,
    pub misses: u64,
    pub evictions: u64,
    pub expirations: u64,

    pub static fn zero(): MetricsBucket {
        return MetricsBucket {
            hits: 0,
            misses: 0,
            evictions: 0,
            expirations: 0,
        };
    }
}

/// Fixed-slot sliding-window metrics collector for tracking recent cache hit ratio trends.
pub struct MetricsWindow {
    pub buckets: CacheVec<MetricsBucket>,
    pub current_idx: usize,
    pub bucket_count: usize,

    pub static fn new(bucket_count: usize): MetricsWindow {
        const cnt: usize = if (bucket_count > 0) bucket_count else 8;
        let vec = CacheVec<MetricsBucket>.withCapacity(cnt);
        let i: usize = 0;
        while (i < cnt) {
            * = vec.push(MetricsBucket.zero());
            i += 1;
        }
        return MetricsWindow {
            buckets: vec,
            current_idx: 0,
            bucket_count: cnt,
        };
    }

    pub fn deinit(*_) {
        _.buckets.deinit();
    }

    /// Advances to the next time slice bucket, resetting its counters.
    pub fn rotate(*_) {
        if (_.bucket_count == 0) return;
        _.current_idx = (_.current_idx + 1) % _.bucket_count;
        _.buckets.ptr[_.current_idx] = MetricsBucket.zero();
    }

    pub fn recordHit(*_) {
        if (_.buckets.len == 0) return;
        _.buckets.ptr[_.current_idx].hits += 1;
    }

    pub fn recordMiss(*_) {
        if (_.buckets.len == 0) return;
        _.buckets.ptr[_.current_idx].misses += 1;
    }

    pub fn recordEviction(*_) {
        if (_.buckets.len == 0) return;
        _.buckets.ptr[_.current_idx].evictions += 1;
    }

    pub fn recordExpiration(*_) {
        if (_.buckets.len == 0) return;
        _.buckets.ptr[_.current_idx].expirations += 1;
    }

    /// Sums all buckets in the sliding window into a single `MetricsBucket`.
    pub fn summarize(): MetricsBucket {
        let sum = MetricsBucket.zero();
        let i: usize = 0;
        while (i < _.buckets.len) {
            sum.hits += _.buckets.ptr[i].hits;
            sum.misses += _.buckets.ptr[i].misses;
            sum.evictions += _.buckets.ptr[i].evictions;
            sum.expirations += _.buckets.ptr[i].expirations;
            i += 1;
        }
        return sum;
    }

    pub fn windowHitRatio(): f64 {
        const s = _.summarize();
        const total = s.hits + s.misses;
        if (total == 0) return 0.0;
        return (s.hits as f64) / (total as f64);
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.buckets.len) {
            _.buckets.ptr[i] = MetricsBucket.zero();
            i += 1;
        }
        _.current_idx = 0;
    }
}

// ============================================================================
// CacheHealthStatus & CacheHealthEvaluator
// ============================================================================

/// Health grade derived from cache metrics against SLO thresholds.
pub enum CacheHealthGrade: u8 {
    Healthy = 0,
    Degraded = 1,
    Critical = 2,
    ColdStart = 3,
}

/// Configurable SLO thresholds for evaluating cache health.
pub struct CacheHealthThresholds {
    pub min_lookups_for_eval: u64,
    pub warn_hit_ratio: f64,
    pub critical_hit_ratio: f64,
    pub warn_fill_ratio: f64,

    pub static fn defaultThresholds(): CacheHealthThresholds {
        return CacheHealthThresholds {
            min_lookups_for_eval: 100,
            warn_hit_ratio: 0.70,
            critical_hit_ratio: 0.40,
            warn_fill_ratio: 0.95,
        };
    }
}

/// Evaluated health report for a cache instance.
pub struct CacheHealthReport {
    pub grade: CacheHealthGrade,
    pub hit_ratio: f64,
    pub fill_ratio: f64,
    pub total_lookups: u64,
    pub high_pressure: bool,

    pub static fn evaluate(m: CacheMetrics, thresholds: CacheHealthThresholds): CacheHealthReport {
        const lookups = m.totalLookups();
        const hr = m.hitRatio();
        const fr = m.fillRatio();
        const pressure = m.capacity > 0 && fr >= thresholds.warn_fill_ratio;
        if (lookups < thresholds.min_lookups_for_eval) {
            return CacheHealthReport {
                grade: CacheHealthGrade.ColdStart,
                hit_ratio: hr,
                fill_ratio: fr,
                total_lookups: lookups,
                high_pressure: pressure,
            };
        }
        let grade = CacheHealthGrade.Healthy;
        if (hr < thresholds.critical_hit_ratio) {
            grade = CacheHealthGrade.Critical;
        } else if (hr < thresholds.warn_hit_ratio || pressure) {
            grade = CacheHealthGrade.Degraded;
        }
        return CacheHealthReport {
            grade: grade,
            hit_ratio: hr,
            fill_ratio: fr,
            total_lookups: lookups,
            high_pressure: pressure,
        };
    }

    pub fn isHealthy(): bool {
        return _.grade == CacheHealthGrade.Healthy || _.grade == CacheHealthGrade.ColdStart;
    }
}

// ============================================================================
// CacheMetricsRegistry — Named Snapshot Registry for Multi-Cache Services
// ============================================================================

struct RegisteredCacheSnapshot {
    pub name: []u8,
    pub metrics: CacheMetrics,
    pub caps: CacheCapabilities,
}

/// Holds named `CacheMetrics` snapshots across an application for unified reporting.
pub struct CacheMetricsRegistry {
    pub entries: CacheVec<RegisteredCacheSnapshot>,

    pub static fn new(): CacheMetricsRegistry {
        return CacheMetricsRegistry {
            entries: CacheVec<RegisteredCacheSnapshot>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            freeKeyBytes(_.entries.ptr[i].name);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Registers or updates the metrics snapshot for `name`.
    pub fn report(*_, name: []const u8, metrics: CacheMetrics, caps: CacheCapabilities): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (bytesEq(_.entries.ptr[i].name, name)) {
                _.entries.ptr[i].metrics = metrics;
                _.entries.ptr[i].caps = caps;
                return true;
            }
            i += 1;
        }
        const ncopy = cloneKeyBytes(name) catch return false;
        if (!_.entries.push(RegisteredCacheSnapshot {
            name: ncopy,
            metrics: metrics,
            caps: caps,
        })) {
            freeKeyBytes(ncopy);
            return false;
        }
        return true;
    }

    pub fn get(name: []const u8): CacheMetrics? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (bytesEq(_.entries.ptr[i].name, name)) {
                return _.entries.ptr[i].metrics;
            }
            i += 1;
        }
        return null;
    }

    pub fn remove(*_, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (bytesEq(_.entries.ptr[i].name, name)) {
                freeKeyBytes(_.entries.ptr[i].name);
                * = _.entries.swapRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Aggregates metrics across all registered caches.
    pub fn totalMetrics(): CacheMetrics {
        let total = CacheMetrics.new();
        let i: usize = 0;
        while (i < _.entries.len) {
            total.merge(_.entries.ptr[i].metrics);
            i += 1;
        }
        return total;
    }

    pub fn len(): usize {
        return _.entries.len;
    }
}

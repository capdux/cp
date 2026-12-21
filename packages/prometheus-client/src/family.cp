// Dynamic label-keyed metric families (mirrors `src/metrics/family.rs`).
// Provides `CounterFamily`, `FloatCounterFamily`, `GaugeFamily`, `FloatGaugeFamily`,
// `HistogramFamily`, and `InfoFamily`.

const std = @import("std");
import { Counter, FloatCounter } from "./counter.cp";
import { Info } from "./exemplar.cp";
import { FloatGauge, Gauge } from "./gauge.cp";
import { DEFAULT_BUCKETS, Histogram } from "./histogram.cp";
import { LabelPair, LabelSet, PrometheusError, hashLabelSlice } from "./types.cp";

// ============================================================================
// CounterFamily
// ============================================================================

pub struct CounterFamilyEntry {
    pub labels: LabelSet,
    pub hash: u64,
    pub metric: Counter,
}

/// Collection of `Counter` metrics indexed by dynamic `LabelPair` sets.
pub struct CounterFamily {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(CounterFamilyEntry),

    pub static fn init(alloc: std.mem.Allocator): CounterFamily {
        return CounterFamily { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    /// Return a mutable pointer to the `Counter` for `labels`, creating it if absent.
    pub fn getOrCreate(*_, labels: []const LabelPair): (*Counter) ! PrometheusError {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        let lset = try LabelSet.fromSlice(_.alloc, labels);
        errdefer lset.deinit(_.alloc);
        _.entries.append(_.alloc, CounterFamilyEntry {
            labels: lset,
            hash: h,
            metric: Counter.init(),
        }) catch return PrometheusError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].metric;
    }

    /// Look up an existing `Counter` by `labels` without creating a new entry.
    pub fn get(*_, labels: []const LabelPair): (*Counter)? {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        return null;
    }

    /// Return true if a series with `labels` exists in this family.
    pub fn contains(labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return true;
            }
        }
        return false;
    }

    /// Remove the series matching `labels`, returning true if it existed.
    pub fn remove(*_, labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                let removed = _.entries.orderedRemove(i);
                removed.labels.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    /// Remove all label series from this family.
    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn items(): []const CounterFamilyEntry { return _.entries.items; }
}

// ============================================================================
// FloatCounterFamily
// ============================================================================

pub struct FloatCounterFamilyEntry {
    pub labels: LabelSet,
    pub hash: u64,
    pub metric: FloatCounter,
}

/// Collection of `FloatCounter` metrics indexed by dynamic `LabelPair` sets.
pub struct FloatCounterFamily {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(FloatCounterFamilyEntry),

    pub static fn init(alloc: std.mem.Allocator): FloatCounterFamily {
        return FloatCounterFamily { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn getOrCreate(*_, labels: []const LabelPair): (*FloatCounter) ! PrometheusError {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        let lset = try LabelSet.fromSlice(_.alloc, labels);
        errdefer lset.deinit(_.alloc);
        _.entries.append(_.alloc, FloatCounterFamilyEntry {
            labels: lset,
            hash: h,
            metric: FloatCounter.init(),
        }) catch return PrometheusError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].metric;
    }

    pub fn get(*_, labels: []const LabelPair): (*FloatCounter)? {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        return null;
    }

    pub fn contains(labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return true;
            }
        }
        return false;
    }

    pub fn remove(*_, labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                let removed = _.entries.orderedRemove(i);
                removed.labels.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn items(): []const FloatCounterFamilyEntry { return _.entries.items; }
}

// ============================================================================
// GaugeFamily
// ============================================================================

pub struct GaugeFamilyEntry {
    pub labels: LabelSet,
    pub hash: u64,
    pub metric: Gauge,
}

/// Collection of `Gauge` (`i64`) metrics indexed by dynamic `LabelPair` sets.
pub struct GaugeFamily {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(GaugeFamilyEntry),

    pub static fn init(alloc: std.mem.Allocator): GaugeFamily {
        return GaugeFamily { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn getOrCreate(*_, labels: []const LabelPair): (*Gauge) ! PrometheusError {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        let lset = try LabelSet.fromSlice(_.alloc, labels);
        errdefer lset.deinit(_.alloc);
        _.entries.append(_.alloc, GaugeFamilyEntry {
            labels: lset,
            hash: h,
            metric: Gauge.init(),
        }) catch return PrometheusError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].metric;
    }

    pub fn get(*_, labels: []const LabelPair): (*Gauge)? {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        return null;
    }

    pub fn contains(labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return true;
            }
        }
        return false;
    }

    pub fn remove(*_, labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                let removed = _.entries.orderedRemove(i);
                removed.labels.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn items(): []const GaugeFamilyEntry { return _.entries.items; }
}

// ============================================================================
// FloatGaugeFamily
// ============================================================================

pub struct FloatGaugeFamilyEntry {
    pub labels: LabelSet,
    pub hash: u64,
    pub metric: FloatGauge,
}

/// Collection of `FloatGauge` (`f64`) metrics indexed by dynamic `LabelPair` sets.
pub struct FloatGaugeFamily {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(FloatGaugeFamilyEntry),

    pub static fn init(alloc: std.mem.Allocator): FloatGaugeFamily {
        return FloatGaugeFamily { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn getOrCreate(*_, labels: []const LabelPair): (*FloatGauge) ! PrometheusError {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        let lset = try LabelSet.fromSlice(_.alloc, labels);
        errdefer lset.deinit(_.alloc);
        _.entries.append(_.alloc, FloatGaugeFamilyEntry {
            labels: lset,
            hash: h,
            metric: FloatGauge.init(),
        }) catch return PrometheusError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].metric;
    }

    pub fn get(*_, labels: []const LabelPair): (*FloatGauge)? {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        return null;
    }

    pub fn contains(labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return true;
            }
        }
        return false;
    }

    pub fn remove(*_, labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                let removed = _.entries.orderedRemove(i);
                removed.labels.deinit(_.alloc);
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn items(): []const FloatGaugeFamilyEntry { return _.entries.items; }
}

// ============================================================================
// HistogramFamily
// ============================================================================

pub struct HistogramFamilyEntry {
    pub labels: LabelSet,
    pub hash: u64,
    pub metric: Histogram,
}

/// Collection of `Histogram` metrics sharing a bucket configuration, indexed by `LabelPair` sets.
pub struct HistogramFamily {
    alloc: std.mem.Allocator,
    bucket_bounds: []f64,
    entries: std.ArrayList(HistogramFamilyEntry),

    /// Create a `HistogramFamily` using the supplied bucket boundaries.
    pub static fn init(
        alloc: std.mem.Allocator,
        bounds: []const f64,
    ): HistogramFamily ! PrometheusError {
        const copy = unsafe { alloc.dupe(f64, bounds) } catch return PrometheusError.OutOfMemory;
        return HistogramFamily {
            alloc: alloc,
            bucket_bounds: copy,
            entries: .empty,
        };
    }

    /// Create a `HistogramFamily` using `DEFAULT_BUCKETS`.
    pub static fn initDefault(alloc: std.mem.Allocator): HistogramFamily ! PrometheusError {
        return HistogramFamily.init(alloc, &DEFAULT_BUCKETS);
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
            _.entries.items[i].metric.deinit();
        }
        _.entries.deinit(_.alloc);
        unsafe { _.alloc.free(_.bucket_bounds); }
    }

    pub fn getOrCreate(*_, labels: []const LabelPair): (*Histogram) ! PrometheusError {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        let lset = try LabelSet.fromSlice(_.alloc, labels);
        errdefer lset.deinit(_.alloc);
        let hist = try Histogram.init(_.alloc, _.bucket_bounds);
        errdefer hist.deinit();
        _.entries.append(_.alloc, HistogramFamilyEntry {
            labels: lset,
            hash: h,
            metric: hist,
        }) catch return PrometheusError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].metric;
    }

    pub fn get(*_, labels: []const LabelPair): (*Histogram)? {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return &_.entries.items[i].metric;
            }
        }
        return null;
    }

    pub fn contains(labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                return true;
            }
        }
        return false;
    }

    pub fn remove(*_, labels: []const LabelPair): bool {
        const h = hashLabelSlice(labels);
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].labels.eqlSlice(labels)) {
                let removed = _.entries.orderedRemove(i);
                removed.labels.deinit(_.alloc);
                removed.metric.deinit();
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].labels.deinit(_.alloc);
            _.entries.items[i].metric.deinit();
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn items(): []const HistogramFamilyEntry { return _.entries.items; }
}

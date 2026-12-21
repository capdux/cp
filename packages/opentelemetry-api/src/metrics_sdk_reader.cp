import { OwnedBytes } from "cap:col";
// OpenTelemetry Metric Readers, Aggregators, ScopeMetrics/ResourceMetrics, and Prometheus Text Exposition.

import { KeyValue, InstrumentationScope } from "./common.cp";
import { InstrumentKind, Unit, DEFAULT_HISTOGRAM_BOUNDS } from "./metrics_api.cp";
import { Temporality, MetricSnapshot } from "./metrics_instruments.cp";
import { Resource } from "./semconv.cp";

/// Configuration for a periodic metric reader.
pub struct PeriodicReaderConfig {
    pub interval_ms: u64,
    pub timeout_ms: u64,
    pub temporality: Temporality,

    pub static fn default(): PeriodicReaderConfig {
        return PeriodicReaderConfig {
            interval_ms: 60000,
            timeout_ms: 30000,
            temporality: Temporality.Cumulative,
        };
    }
}

/// Aggregated Sum data point (u64/f64).
pub struct SumDataPoint {
    pub start_time_ns: u64,
    pub time_ns: u64,
    pub value_f64: f64,
    pub is_monotonic: bool,
    pub attribute_hash: u64,
    pub label_str: string,
}

/// Sum aggregator tracking cumulative or delta sums per attribute set.
pub struct SumAggregator {
    pub name: string,
    pub unit: Unit,
    pub is_monotonic: bool,
    pub temporality: Temporality,
    pub points: std.ArrayListUnmanaged(SumDataPoint),

    pub static fn init(name: string, unit: Unit, is_monotonic: bool, temporality: Temporality): SumAggregator {
        return SumAggregator {
            name: name,
            unit: unit,
            is_monotonic: is_monotonic,
            temporality: temporality,
            points: std.ArrayListUnmanaged(SumDataPoint).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.points.deinit(allocator);
    }

    pub fn add(*_, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, delta: f64, ts_ns: u64): !void {
        if (_.is_monotonic && delta < 0.0) { return; }
        let i: usize = 0;
        while (i < _.points.items.len) : (i += 1) {
            if (_.points.items[i].attribute_hash == attr_hash) {
                _.points.items[i].value_f64 += delta;
                _.points.items[i].time_ns = ts_ns;
                return;
            }
        }
        try _.points.append(allocator, SumDataPoint {
            start_time_ns: ts_ns,
            time_ns: ts_ns,
            value_f64: delta,
            is_monotonic: _.is_monotonic,
            attribute_hash: attr_hash,
            label_str: label_str,
        });
    }

    pub fn totalAcrossSeries(): f64 {
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < _.points.items.len) : (i += 1) {
            sum += _.points.items[i].value_f64;
        }
        return sum;
    }

    pub fn resetForDelta(*_) {
        if (_.temporality == .Delta) {
            _.points.clearRetainingCapacity();
        }
    }
}

/// Last-value gauge aggregator tracking instantaneous values per attribute set.
pub struct LastValuePoint {
    pub time_ns: u64,
    pub value_f64: f64,
    pub attribute_hash: u64,
    pub label_str: string,
}

pub struct LastValueAggregator {
    pub name: string,
    pub unit: Unit,
    pub points: std.ArrayListUnmanaged(LastValuePoint),

    pub static fn init(name: string, unit: Unit): LastValueAggregator {
        return LastValueAggregator {
            name: name,
            unit: unit,
            points: std.ArrayListUnmanaged(LastValuePoint).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.points.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, value: f64, ts_ns: u64): !void {
        let i: usize = 0;
        while (i < _.points.items.len) : (i += 1) {
            if (_.points.items[i].attribute_hash == attr_hash) {
                _.points.items[i].value_f64 = value;
                _.points.items[i].time_ns = ts_ns;
                return;
            }
        }
        try _.points.append(allocator, LastValuePoint {
            time_ns: ts_ns,
            value_f64: value,
            attribute_hash: attr_hash,
            label_str: label_str,
        });
    }

    pub fn latest(attr_hash: u64): f64? {
        let i: usize = 0;
        while (i < _.points.items.len) : (i += 1) {
            if (_.points.items[i].attribute_hash == attr_hash) {
                return _.points.items[i].value_f64;
            }
        }
        return null;
    }
}

/// Explicit-bucket histogram aggregator per attribute series.
pub struct HistogramSeriesPoint {
    pub attribute_hash: u64,
    pub label_str: string,
    pub count: u64,
    pub sum: f64,
    pub min_val: f64,
    pub max_val: f64,
    pub buckets: [16]u64,
}

pub struct ExplicitHistogramAggregator {
    pub name: string,
    pub unit: Unit,
    pub series: std.ArrayListUnmanaged(HistogramSeriesPoint),

    pub static fn init(name: string, unit: Unit): ExplicitHistogramAggregator {
        return ExplicitHistogramAggregator {
            name: name,
            unit: unit,
            series: std.ArrayListUnmanaged(HistogramSeriesPoint).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.series.deinit(allocator);
    }

    pub fn record(*_, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, value: f64): !void {
        if (value < 0.0) { return; }
        let idx: usize = _.series.items.len;
        let i: usize = 0;
        while (i < _.series.items.len) : (i += 1) {
            if (_.series.items[i].attribute_hash == attr_hash) {
                idx = i;
                break;
            }
        }
        if (idx == _.series.items.len) {
            try _.series.append(allocator, HistogramSeriesPoint {
                attribute_hash: attr_hash,
                label_str: label_str,
                count: 0,
                sum: 0.0,
                min_val: value,
                max_val: value,
                buckets: [0; 16],
            });
        }
        let pt = &_.series.items[idx];
        if (pt.count == 0) {
            pt.min_val = value;
            pt.max_val = value;
        } else {
            if (value < pt.min_val) { pt.min_val = value; }
            if (value > pt.max_val) { pt.max_val = value; }
        }
        pt.count += 1;
        pt.sum += value;
        let bi: usize = 0;
        while (bi < 15) : (bi += 1) {
            if (value <= DEFAULT_HISTOGRAM_BOUNDS[bi]) {
                pt.buckets[bi] += 1;
                return;
            }
        }
        pt.buckets[15] += 1;
    }

    pub fn totalCount(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.series.items.len) : (i += 1) {
            total += _.series.items[i].count;
        }
        return total;
    }
}

/// Group of metrics emitted by a single `InstrumentationScope`.
pub struct ScopeMetrics {
    pub scope: InstrumentationScope,
    pub metrics: std.ArrayListUnmanaged(MetricSnapshot),

    pub static fn init(scope: InstrumentationScope): ScopeMetrics {
        return ScopeMetrics {
            scope: scope,
            metrics: std.ArrayListUnmanaged(MetricSnapshot).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.scope.deinit(allocator);
        _.metrics.deinit(allocator);
    }

    pub fn addMetric(*_, allocator: std.mem.Allocator, snap: MetricSnapshot): !void {
        try _.metrics.append(allocator, snap);
    }
}

/// Top-level collection of metrics paired with a `Resource`.
pub struct ResourceMetrics {
    pub resource: Resource,
    pub scope_metrics: std.ArrayListUnmanaged(ScopeMetrics),

    pub static fn init(resource: Resource): ResourceMetrics {
        return ResourceMetrics {
            resource: resource,
            scope_metrics: std.ArrayListUnmanaged(ScopeMetrics).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.resource.deinit(allocator);
        let i: usize = 0;
        while (i < _.scope_metrics.items.len) : (i += 1) {
            _.scope_metrics.items[i].deinit(allocator);
        }
        _.scope_metrics.deinit(allocator);
    }

    pub fn addScopeMetrics(*_, allocator: std.mem.Allocator, sm: ScopeMetrics): !void {
        try _.scope_metrics.append(allocator, sm);
    }

    pub fn totalMetricCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.scope_metrics.items.len) : (i += 1) {
            n += _.scope_metrics.items[i].metrics.items.len;
        }
        return n;
    }
}

/// Manual pull-based MetricReader for on-demand collection and testing.
pub struct ManualMetricReader {
    pub temporality: Temporality,
    pub collect_count: u64,
    pub shutdown_called: bool,
    pub collected: std.ArrayListUnmanaged(MetricSnapshot),

    pub static fn init(temporality: Temporality): ManualMetricReader {
        return ManualMetricReader {
            temporality: temporality,
            collect_count: 0,
            shutdown_called: false,
            collected: std.ArrayListUnmanaged(MetricSnapshot).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.collected.deinit(allocator);
    }

    pub fn pushSnapshot(*_, allocator: std.mem.Allocator, snap: MetricSnapshot): !bool {
        if (_.shutdown_called) { return false; }
        try _.collected.append(allocator, snap);
        return true;
    }

    pub fn collect(*_): usize {
        if (_.shutdown_called) { return 0; }
        _.collect_count += 1;
        return _.collected.items.len;
    }

    pub fn shutdown(*_) {
        _.shutdown_called = true;
    }
}

/// Sanitize a metric name to Prometheus format (replace `.` and `-` and `/` with `_`).
pub fn sanitizePrometheusName(allocator: std.mem.Allocator, name: string): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, name.len) };
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        let c: u8 = name[i];
        if (c == '.' || c == '-' || c == '/') {
            out[i] = '_';
        } else {
            out[i] = c;
        }
    }
    return out;
}

/// Format a slice of `MetricSnapshot`s into Prometheus text exposition format 0.0.4.
pub fn formatPrometheusText(allocator: std.mem.Allocator, snapshots: []const MetricSnapshot): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < snapshots.len) : (i += 1) {
        let s = snapshots[i];
        let pname = try sanitizePrometheusName(allocator, s.name);
        defer { unsafe { allocator.free(pname); } }

        let ptype: string = match (s.kind) {
            .Counter => "counter",
            .ObservableCounter => "counter",
            .Histogram => "histogram",
            else => "gauge",
        };
        let help_line = try std.fmt.allocPrint(allocator, "# HELP {s} {s}\n# TYPE {s} {s}\n", .{ pname, s.description, pname, ptype });
        defer { unsafe { allocator.free(help_line); } }
        try out.appendSlice(help_line);

        let val_line = try std.fmt.allocPrint(allocator, "{s} {d}\n", .{ pname, s.scalar_f64 });
        defer { unsafe { allocator.free(val_line); } }
        try out.appendSlice(val_line);
    }
    return out.toOwnedSlice();
}

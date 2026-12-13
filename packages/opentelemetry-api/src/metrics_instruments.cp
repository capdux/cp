// Complete OpenTelemetry Metrics Instrument suite:
// Synchronous Counter/UpDownCounter/Histogram/Gauge (u64/i64/f64),
// Asynchronous ObservableCounter/ObservableUpDownCounter/ObservableGauge,
// Builders, Observations, and MetricSnapshots.
// Port of crates.io/opentelemetry_api/src/metrics/instruments/*.rs.

import { KeyValue } from "./common.cp";
import {
    MetricsError,
    Unit,
    InstrumentKind,
    InstrumentDescriptor,
    DEFAULT_HISTOGRAM_BOUNDS,
    isValidInstrumentName,
} from "./metrics_api.cp";

/// Unsigned 64-bit explicit-bucket Histogram instrument.
pub struct HistogramU64 {
    pub desc: InstrumentDescriptor,
    pub bounds: [15]u64,
    pub bucket_counts: [16]u64,
    pub count: u64,
    pub sum: u64,
    pub min_val: u64,
    pub max_val: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): HistogramU64 {
        return HistogramU64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Histogram },
            bounds: [0, 5, 10, 25, 50, 75, 100, 250, 500, 750, 1000, 2500, 5000, 7500, 10000],
            bucket_counts: [0; 16],
            count: 0,
            sum: 0,
            min_val: 0,
            max_val: 0,
            is_noop: false,
        };
    }

    pub fn record(*_, value: u64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        if (_.count == 0) {
            _.min_val = value;
            _.max_val = value;
        } else {
            if (value < _.min_val) { _.min_val = value; }
            if (value > _.max_val) { _.max_val = value; }
        }
        _.count += 1;
        _.sum += value;
        let bi: usize = 0;
        while (bi < 15) : (bi += 1) {
            if (value <= _.bounds[bi]) {
                _.bucket_counts[bi] += 1;
                return;
            }
        }
        _.bucket_counts[15] += 1;
    }

    pub fn mean(): f64 {
        if (_.count == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.sum)) / @as(f64, @floatFromInt(_.count));
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < 16) : (i += 1) { _.bucket_counts[i] = 0; }
        _.count = 0;
        _.sum = 0;
        _.min_val = 0;
        _.max_val = 0;
    }
}

/// Unsigned 64-bit Gauge instrument.
pub struct GaugeU64 {
    pub desc: InstrumentDescriptor,
    pub current: u64,
    pub has_value: bool,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): GaugeU64 {
        return GaugeU64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Gauge },
            current: 0,
            has_value: false,
            is_noop: false,
        };
    }

    pub fn record(*_, val: u64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.current = val;
        _.has_value = true;
    }

    pub fn value(): u64? {
        if (!_.has_value) { return null; }
        return _.current;
    }
}

/// Signed 64-bit Gauge instrument.
pub struct GaugeI64 {
    pub desc: InstrumentDescriptor,
    pub current: i64,
    pub has_value: bool,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): GaugeI64 {
        return GaugeI64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Gauge },
            current: 0,
            has_value: false,
            is_noop: false,
        };
    }

    pub fn record(*_, val: i64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.current = val;
        _.has_value = true;
    }

    pub fn value(): i64? {
        if (!_.has_value) { return null; }
        return _.current;
    }
}

/// Single asynchronous observation value (u64, i64, or f64).
pub struct ObservationU64 {
    pub value: u64,
    pub timestamp_ns: u64,
}

pub struct ObservationI64 {
    pub value: i64,
    pub timestamp_ns: u64,
}

pub struct ObservationF64 {
    pub value: f64,
    pub timestamp_ns: u64,
}

/// Asynchronous monotonic ObservableCounter (u64).
pub struct ObservableCounterU64 {
    pub desc: InstrumentDescriptor,
    pub last_value: u64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableCounterU64 {
        return ObservableCounterU64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableCounter },
            last_value: 0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: u64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): u64 {
        return _.last_value;
    }
}

/// Asynchronous monotonic ObservableCounter (f64).
pub struct ObservableCounterF64 {
    pub desc: InstrumentDescriptor,
    pub last_value: f64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableCounterF64 {
        return ObservableCounterF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableCounter },
            last_value: 0.0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: f64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): f64 {
        return _.last_value;
    }
}

/// Asynchronous non-monotonic ObservableUpDownCounter (i64).
pub struct ObservableUpDownCounterI64 {
    pub desc: InstrumentDescriptor,
    pub last_value: i64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableUpDownCounterI64 {
        return ObservableUpDownCounterI64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableUpDownCounter },
            last_value: 0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: i64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): i64 {
        return _.last_value;
    }
}

/// Asynchronous non-monotonic ObservableUpDownCounter (f64).
pub struct ObservableUpDownCounterF64 {
    pub desc: InstrumentDescriptor,
    pub last_value: f64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableUpDownCounterF64 {
        return ObservableUpDownCounterF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableUpDownCounter },
            last_value: 0.0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: f64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): f64 {
        return _.last_value;
    }
}

/// Asynchronous ObservableGauge (u64).
pub struct ObservableGaugeU64 {
    pub desc: InstrumentDescriptor,
    pub last_value: u64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableGaugeU64 {
        return ObservableGaugeU64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableGauge },
            last_value: 0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: u64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): u64 {
        return _.last_value;
    }
}

/// Asynchronous ObservableGauge (i64).
pub struct ObservableGaugeI64 {
    pub desc: InstrumentDescriptor,
    pub last_value: i64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableGaugeI64 {
        return ObservableGaugeI64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableGauge },
            last_value: 0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: i64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): i64 {
        return _.last_value;
    }
}

/// Asynchronous ObservableGauge (f64).
pub struct ObservableGaugeF64 {
    pub desc: InstrumentDescriptor,
    pub last_value: f64,
    pub observation_count: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): ObservableGaugeF64 {
        return ObservableGaugeF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.ObservableGauge },
            last_value: 0.0,
            observation_count: 0,
            is_noop: false,
        };
    }

    pub fn observe(*_, value: f64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.last_value = value;
        _.observation_count += 1;
    }

    pub fn latest(): f64 {
        return _.last_value;
    }
}

/// Fluent builder for validating and constructing metric instrument descriptors.
pub struct InstrumentBuilder {
    pub name: string,
    pub description: string,
    pub unit: Unit,
    pub kind: InstrumentKind,

    pub static fn new(name: string, kind: InstrumentKind): InstrumentBuilder {
        return InstrumentBuilder {
            name: name,
            description: "",
            unit: Unit.new(""),
            kind: kind,
        };
    }

    pub fn withDescription(desc: string): InstrumentBuilder {
        return InstrumentBuilder {
            name: _.name,
            description: desc,
            unit: _.unit,
            kind: _.kind,
        };
    }

    pub fn withUnit(unit: Unit): InstrumentBuilder {
        return InstrumentBuilder {
            name: _.name,
            description: _.description,
            unit: unit,
            kind: _.kind,
        };
    }

    pub fn validate(): MetricsError!InstrumentDescriptor {
        if (!isValidInstrumentName(_.name)) {
            return MetricsError.InvalidInstrumentName;
        }
        return InstrumentDescriptor {
            name: _.name,
            description: _.description,
            unit: _.unit,
            kind: _.kind,
        };
    }
}

/// Aggregation temporality for exported metric streams.
pub enum Temporality {
    Cumulative,
    Delta,
    LowMemory,

    pub fn name(): string {
        match (_) {
            .Cumulative => return "Cumulative",
            .Delta => return "Delta",
            .LowMemory => return "LowMemory",
        }
    }
}

/// Point-in-time snapshot of a metric instrument for export or inspection.
pub struct MetricSnapshot {
    pub name: string,
    pub description: string,
    pub unit: string,
    pub kind: InstrumentKind,
    pub temporality: Temporality,
    pub timestamp_ns: u64,
    pub scalar_f64: f64,
    pub count: u64,
    pub min_val: f64,
    pub max_val: f64,
}

/// In-memory MetricRegistry storing registered snapshots for test/telemetry collection.
pub struct MetricRegistry {
    pub temporality: Temporality,
    pub snapshots: std.ArrayListUnmanaged(MetricSnapshot),

    pub static fn init(temporality: Temporality): MetricRegistry {
        return MetricRegistry {
            temporality: temporality,
            snapshots: std.ArrayListUnmanaged(MetricSnapshot).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.snapshots.deinit(allocator);
    }

    pub fn recordSnapshot(*_, allocator: std.mem.Allocator, snap: MetricSnapshot): !void {
        try _.snapshots.append(allocator, snap);
    }

    pub fn findByName(name: string): MetricSnapshot? {
        let i: usize = 0;
        while (i < _.snapshots.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.snapshots.items[i].name, name)) {
                return _.snapshots.items[i];
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.snapshots.items.len;
    }

    pub fn clear(*_) {
        _.snapshots.clearRetainingCapacity();
    }
}

/// Compute approximate percentile (e.g. p50=0.5, p95=0.95, p99=0.99) from a 16-bucket histogram.
pub fn histogramQuantileF64(bucket_counts: [16]u64, total_count: u64, q: f64): f64 {
    if (total_count == 0) { return 0.0; }
    let clamped_q: f64 = if (q < 0.0) { 0.0 } else if (q > 1.0) { 1.0 } else { q };
    let target: f64 = clamped_q * @as(f64, @floatFromInt(total_count));
    let cumulative: u64 = 0;
    let i: usize = 0;
    while (i < 15) : (i += 1) {
        let next_cum: u64 = cumulative + bucket_counts[i];
        if (@as(f64, @floatFromInt(next_cum)) >= target && bucket_counts[i] > 0) {
            let lower: f64 = if (i == 0) { 0.0 } else { DEFAULT_HISTOGRAM_BOUNDS[i - 1] };
            let upper: f64 = DEFAULT_HISTOGRAM_BOUNDS[i];
            let frac: f64 = (target - @as(f64, @floatFromInt(cumulative))) / @as(f64, @floatFromInt(bucket_counts[i]));
            return lower + frac * (upper - lower);
        }
        cumulative = next_cum;
    }
    return DEFAULT_HISTOGRAM_BOUNDS[14];
}

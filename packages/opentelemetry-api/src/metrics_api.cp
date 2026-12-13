// OpenTelemetry Metrics API: Unit, MetricsError, Counter, UpDownCounter, Histogram, Gauge, Meter, MeterProvider.
// Port of crates.io/opentelemetry_api/src/metrics/*.rs.

import { KeyValue, InstrumentationScope } from "./common.cp";

pub err MetricsError {
    ConfigError,
    InvalidInstrumentName,
    InvalidUnit,
    NegativeCounterIncrement,
    HistogramNegativeValue,
    MetricAlreadyRegistered,
    ExportFailed,
}

/// Physical unit string (UCUM) attached to a metric instrument.
pub struct Unit {
    pub raw: string,

    pub static fn new(raw: string): Unit {
        return Unit { raw: raw };
    }

    pub static fn dimensionless(): Unit {
        return Unit { raw: "1" };
    }

    pub static fn milliseconds(): Unit {
        return Unit { raw: "ms" };
    }

    pub static fn bytes(): Unit {
        return Unit { raw: "By" };
    }

    pub fn asStr(): string {
        return _.raw;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    pub fn eq(other: Unit): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }
}

/// Kind of OpenTelemetry metric instrument.
pub enum InstrumentKind {
    Counter,
    UpDownCounter,
    Histogram,
    Gauge,
    ObservableCounter,
    ObservableUpDownCounter,
    ObservableGauge,

    pub fn name(): string {
        match (_) {
            .Counter => return "Counter",
            .UpDownCounter => return "UpDownCounter",
            .Histogram => return "Histogram",
            .Gauge => return "Gauge",
            .ObservableCounter => return "ObservableCounter",
            .ObservableUpDownCounter => return "ObservableUpDownCounter",
            .ObservableGauge => return "ObservableGauge",
        }
    }

    pub fn isAsync(): bool {
        match (_) {
            .ObservableCounter => return true,
            .ObservableUpDownCounter => return true,
            .ObservableGauge => return true,
            else => return false,
        }
    }
}

/// Validate instrument name per OTel specification (1..63 ASCII chars, starts with alpha, `[A-Za-z0-9_.-/]`).
pub fn isValidInstrumentName(name: string): bool {
    if (name.len == 0 || name.len > 63) {
        return false;
    }
    let first: u8 = name[0];
    let first_alpha: bool = (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z');
    if (!first_alpha) { return false; }
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        let c: u8 = name[i];
        let ok: bool = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '.' || c == '-' || c == '/';
        if (!ok) { return false; }
    }
    return true;
}

/// Metadata descriptor shared by all metric instruments.
pub struct InstrumentDescriptor {
    pub name: string,
    pub description: string,
    pub unit: Unit,
    pub kind: InstrumentKind,
}

/// Monotonic unsigned 64-bit Counter instrument.
pub struct CounterU64 {
    pub desc: InstrumentDescriptor,
    pub total: u64,
    pub observations: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): CounterU64 {
        return CounterU64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Counter },
            total: 0,
            observations: 0,
            is_noop: false,
        };
    }

    pub static fn noop(name: string): CounterU64 {
        return CounterU64 {
            desc: InstrumentDescriptor { name: name, description: "", unit: Unit.new(""), kind: InstrumentKind.Counter },
            total: 0,
            observations: 0,
            is_noop: true,
        };
    }

    pub fn add(*_, val: u64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.total += val;
        _.observations += 1;
    }

    pub fn value(): u64 {
        return _.total;
    }

    pub fn reset(*_) {
        _.total = 0;
        _.observations = 0;
    }
}

/// Monotonic 64-bit floating-point Counter instrument.
pub struct CounterF64 {
    pub desc: InstrumentDescriptor,
    pub total: f64,
    pub observations: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): CounterF64 {
        return CounterF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Counter },
            total: 0.0,
            observations: 0,
            is_noop: false,
        };
    }

    pub fn add(*_, val: f64, attrs: []const KeyValue): MetricsError!void {
        * = attrs;
        if (_.is_noop) { return; }
        if (val < 0.0) { return MetricsError.NegativeCounterIncrement; }
        _.total += val;
        _.observations += 1;
    }

    pub fn value(): f64 {
        return _.total;
    }
}

/// Non-monotonic signed 64-bit UpDownCounter instrument.
pub struct UpDownCounterI64 {
    pub desc: InstrumentDescriptor,
    pub total: i64,
    pub observations: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): UpDownCounterI64 {
        return UpDownCounterI64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.UpDownCounter },
            total: 0,
            observations: 0,
            is_noop: false,
        };
    }

    pub fn add(*_, delta: i64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.total += delta;
        _.observations += 1;
    }

    pub fn value(): i64 {
        return _.total;
    }
}

/// Non-monotonic 64-bit floating-point UpDownCounter instrument.
pub struct UpDownCounterF64 {
    pub desc: InstrumentDescriptor,
    pub total: f64,
    pub observations: u64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): UpDownCounterF64 {
        return UpDownCounterF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.UpDownCounter },
            total: 0.0,
            observations: 0,
            is_noop: false,
        };
    }

    pub fn add(*_, delta: f64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.total += delta;
        _.observations += 1;
    }

    pub fn value(): f64 {
        return _.total;
    }
}

/// Default OpenTelemetry explicit histogram bucket boundaries (15 buckets).
pub const DEFAULT_HISTOGRAM_BOUNDS: [15]f64 = [
    0.0, 5.0, 10.0, 25.0, 50.0, 75.0, 100.0, 250.0,
    500.0, 750.0, 1000.0, 2500.0, 5000.0, 7500.0, 10000.0,
];

/// Explicit-bucket Histogram instrument recording distributions of f64 measurements.
pub struct HistogramF64 {
    pub desc: InstrumentDescriptor,
    pub bounds: [15]f64,
    pub bucket_counts: [16]u64,
    pub count: u64,
    pub sum: f64,
    pub min_val: f64,
    pub max_val: f64,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): HistogramF64 {
        return HistogramF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Histogram },
            bounds: DEFAULT_HISTOGRAM_BOUNDS,
            bucket_counts: [0; 16],
            count: 0,
            sum: 0.0,
            min_val: 0.0,
            max_val: 0.0,
            is_noop: false,
        };
    }

    pub fn record(*_, value: f64, attrs: []const KeyValue): MetricsError!void {
        * = attrs;
        if (_.is_noop) { return; }
        if (value < 0.0) { return MetricsError.HistogramNegativeValue; }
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
        return _.sum / @as(f64, @floatFromInt(_.count));
    }
}

/// Gauge instrument recording last-observed instantaneous value.
pub struct GaugeF64 {
    pub desc: InstrumentDescriptor,
    pub current: f64,
    pub has_value: bool,
    pub is_noop: bool,

    pub static fn new(name: string, description: string, unit: Unit): GaugeF64 {
        return GaugeF64 {
            desc: InstrumentDescriptor { name: name, description: description, unit: unit, kind: InstrumentKind.Gauge },
            current: 0.0,
            has_value: false,
            is_noop: false,
        };
    }

    pub fn record(*_, val: f64, attrs: []const KeyValue) {
        * = attrs;
        if (_.is_noop) { return; }
        _.current = val;
        _.has_value = true;
    }

    pub fn value(): f64? {
        if (!_.has_value) { return null; }
        return _.current;
    }
}

/// Meter creates metric instruments bound to an `InstrumentationScope`.
pub struct Meter {
    pub scope: InstrumentationScope,
    pub is_noop: bool,
    pub created_instruments: usize,

    pub static fn new(scope: InstrumentationScope): Meter {
        return Meter {
            scope: scope,
            is_noop: false,
            created_instruments: 0,
        };
    }

    pub static fn noop(): Meter {
        return Meter {
            scope: InstrumentationScope.new(""),
            is_noop: true,
            created_instruments: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.scope.deinit(allocator);
    }

    pub fn u64Counter(*_, name: string, description: string, unit: Unit): MetricsError!CounterU64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let c = CounterU64.new(name, description, unit);
        c.is_noop = _.is_noop;
        return c;
    }

    pub fn f64Counter(*_, name: string, description: string, unit: Unit): MetricsError!CounterF64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let c = CounterF64.new(name, description, unit);
        c.is_noop = _.is_noop;
        return c;
    }

    pub fn i64UpDownCounter(*_, name: string, description: string, unit: Unit): MetricsError!UpDownCounterI64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let c = UpDownCounterI64.new(name, description, unit);
        c.is_noop = _.is_noop;
        return c;
    }

    pub fn f64UpDownCounter(*_, name: string, description: string, unit: Unit): MetricsError!UpDownCounterF64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let c = UpDownCounterF64.new(name, description, unit);
        c.is_noop = _.is_noop;
        return c;
    }

    pub fn f64Histogram(*_, name: string, description: string, unit: Unit): MetricsError!HistogramF64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let h = HistogramF64.new(name, description, unit);
        h.is_noop = _.is_noop;
        return h;
    }

    pub fn f64Gauge(*_, name: string, description: string, unit: Unit): MetricsError!GaugeF64 {
        if (!_.is_noop && !isValidInstrumentName(name)) {
            return MetricsError.InvalidInstrumentName;
        }
        _.created_instruments += 1;
        let g = GaugeF64.new(name, description, unit);
        g.is_noop = _.is_noop;
        return g;
    }
}

/// Factory for creating `Meter` instances.
pub struct MeterProvider {
    pub is_noop: bool,
    pub created_meters: usize,

    pub static fn new(): MeterProvider {
        return MeterProvider { is_noop: false, created_meters: 0 };
    }

    pub static fn noop(): MeterProvider {
        return MeterProvider { is_noop: true, created_meters: 0 };
    }

    pub fn meter(*_, name: string): Meter {
        if (_.is_noop) { return Meter.noop(); }
        _.created_meters += 1;
        return Meter.new(InstrumentationScope.new(name));
    }

    pub fn versionedMeter(*_, name: string, version: string, schema_url: string?): Meter {
        if (_.is_noop) { return Meter.noop(); }
        _.created_meters += 1;
        return Meter.new(InstrumentationScope.withVersion(name, version, schema_url));
    }
}

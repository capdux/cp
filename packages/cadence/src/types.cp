// Core metric types, error hierarchy, and StatsD/DogStatsD wire parser for `cadence`.

const std = @import("std");

/// Category of error produced while building or emitting a StatsD metric.
pub enum ErrorKind {
    InvalidInput,
    IoError,
    QueueFull,
    Disconnected,
    EncodingError,
    InvalidAddress,
}

/// Error descriptor returned by `cadence` client and sink operations.
pub struct MetricError {
    pub kind: ErrorKind,
    pub desc: []const u8,
    pub code: i32,

    pub static fn init(kind: ErrorKind, desc: []const u8): MetricError {
        return MetricError{
            .kind = kind,
            .desc = desc,
            .code = 0,
        };
    }

    pub static fn withCode(kind: ErrorKind, desc: []const u8, code: i32): MetricError {
        return MetricError{
            .kind = kind,
            .desc = desc,
            .code = code,
        };
    }

    pub static fn invalidInput(desc: []const u8): MetricError {
        return MetricError.init(ErrorKind.InvalidInput, desc);
    }

    pub static fn ioError(desc: []const u8): MetricError {
        return MetricError.init(ErrorKind.IoError, desc);
    }

    pub static fn queueFull(desc: []const u8): MetricError {
        return MetricError.init(ErrorKind.QueueFull, desc);
    }

    pub static fn disconnected(desc: []const u8): MetricError {
        return MetricError.init(ErrorKind.Disconnected, desc);
    }

    pub static fn invalidAddress(desc: []const u8): MetricError {
        return MetricError.init(ErrorKind.InvalidAddress, desc);
    }

    pub fn isInvalidInput(): bool {
        return _.kind == ErrorKind.InvalidInput;
    }

    pub fn isIoError(): bool {
        return _.kind == ErrorKind.IoError;
    }

    pub fn isQueueFull(): bool {
        return _.kind == ErrorKind.QueueFull;
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .InvalidInput => "InvalidInput",
            .IoError => "IoError",
            .QueueFull => "QueueFull",
            .Disconnected => "Disconnected",
            .EncodingError => "EncodingError",
            .InvalidAddress => "InvalidAddress",
        };
    }
}

pub const CadenceError = error{
    InvalidInput,
    IoError,
    QueueFull,
    Disconnected,
    EncodingError,
    InvalidAddress,
    OutOfMemory,
};

/// StatsD / DogStatsD metric type indicator.
pub enum MetricType {
    Counter,
    Timer,
    Gauge,
    Meter,
    Histogram,
    Distribution,
    Set,

    /// Returns the wire-protocol type suffix (`"c"`, `"ms"`, `"g"`, `"m"`, `"h"`, `"d"`, `"s"`).
    pub fn wireTag(): []const u8 {
        return switch (_) {
            .Counter => "c",
            .Timer => "ms",
            .Gauge => "g",
            .Meter => "m",
            .Histogram => "h",
            .Distribution => "d",
            .Set => "s",
        };
    }

    /// Parses a wire-protocol type suffix into a `MetricType`.
    pub static fn fromWireTag(tag: []const u8): MetricType? {
        if (std.mem.eql(u8, tag, "c")) return MetricType.Counter;
        if (std.mem.eql(u8, tag, "ms")) return MetricType.Timer;
        if (std.mem.eql(u8, tag, "g")) return MetricType.Gauge;
        if (std.mem.eql(u8, tag, "m")) return MetricType.Meter;
        if (std.mem.eql(u8, tag, "h")) return MetricType.Histogram;
        if (std.mem.eql(u8, tag, "d")) return MetricType.Distribution;
        if (std.mem.eql(u8, tag, "s")) return MetricType.Set;
        return null;
    }

    /// Returns a human-readable display name for this metric type.
    pub fn displayName(): []const u8 {
        return switch (_) {
            .Counter => "counter",
            .Timer => "timer",
            .Gauge => "gauge",
            .Meter => "meter",
            .Histogram => "histogram",
            .Distribution => "distribution",
            .Set => "set",
        };
    }
}

/// Owned formatted StatsD metric payload shared by concrete metric structs.
pub struct MetricRepr {
    buf: []u8,
    allocator: std.mem.Allocator,
    metric_type: MetricType,

    pub static fn fromOwned(alloc: std.mem.Allocator, buf: []u8, metric_type: MetricType): MetricRepr {
        return MetricRepr{
            .buf = buf,
            .allocator = alloc,
            .metric_type = metric_type,
        };
    }

    pub static fn fromCopy(alloc: std.mem.Allocator, s: []const u8, metric_type: MetricType): !MetricRepr {
        const dup = try unsafe { alloc.dupe(u8, s) };
        return MetricRepr{
            .buf = dup,
            .allocator = alloc,
            .metric_type = metric_type,
        };
    }

    pub fn asMetricStr(): []const u8 {
        return _.buf;
    }

    pub fn metricType(): MetricType {
        return _.metric_type;
    }

    pub fn len(): usize {
        return _.buf.len;
    }

    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.buf, other);
    }

    pub fn clone(alloc: std.mem.Allocator): !MetricRepr {
        return MetricRepr.fromCopy(alloc, _.buf, _.metric_type);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buf); }
    }
}

/// Counters are simple signed integer values incremented or decremented by a client.
pub struct Counter {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Counter {
        return Counter{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Counter) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Counter {
        return Counter{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Counter) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Counter): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Timers record durations in milliseconds (integer or floating-point).
pub struct Timer {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Timer {
        return Timer{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Timer) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Timer {
        return Timer{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Timer) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Timer): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Gauges record an instantaneous unsigned or floating-point measurement.
pub struct Gauge {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Gauge {
        return Gauge{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Gauge) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Gauge {
        return Gauge{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Gauge) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Gauge): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Meters measure the rate of events over time.
pub struct Meter {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Meter {
        return Meter{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Meter) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Meter {
        return Meter{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Meter) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Meter): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Histograms track the statistical distribution of values locally on the agent.
pub struct Histogram {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Histogram {
        return Histogram{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Histogram) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Histogram {
        return Histogram{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Histogram) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Histogram): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Distributions track global statistical distributions across hosts (Datadog extension).
pub struct Distribution {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Distribution {
        return Distribution{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Distribution) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !Distribution {
        return Distribution{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Distribution) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: Distribution): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Sets count unique occurrences of events between flushes.
pub struct SetMetric {
    repr: MetricRepr,

    pub static fn fromOwned(alloc: std.mem.Allocator, wire: []u8): SetMetric {
        return SetMetric{ .repr = MetricRepr.fromOwned(alloc, wire, MetricType.Set) };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, wire: []const u8): !SetMetric {
        return SetMetric{ .repr = try MetricRepr.fromCopy(alloc, wire, MetricType.Set) };
    }

    pub fn asMetricStr(): []const u8 {
        return _.repr.asMetricStr();
    }

    pub fn eql(other: SetMetric): bool {
        return _.repr.eqlStr(other.asMetricStr());
    }

    pub fn deinit(*_) {
        _.repr.deinit();
    }
}

/// Zero-copy parsed representation of a single StatsD / DogStatsD wire line.
pub struct ParsedMetric {
    pub name: []const u8,
    pub raw_value: []const u8,
    pub metric_type: MetricType,
    pub sampling_rate: ([]const u8)?,
    pub tags_raw: ([]const u8)?,
    pub container_id: ([]const u8)?,
    pub timestamp: u64?,
}

/// Parses a single StatsD / DogStatsD metric line into its structural components.
/// Format: `<name>:<value(s)>|<type>[|@<rate>][|#<tags>][|c:<cid>][|T<ts>]`
pub fn parseMetricLine(line: []const u8): ParsedMetric? {
    const trimmed = std.mem.trimEnd(u8, line, "\r\n");
    if (trimmed.len == 0) return null;

    const colon_idx = std.mem.indexOfScalar(u8, trimmed, ':') ?? return null;
    if (colon_idx == 0) return null;
    const name = trimmed[0..colon_idx];

    const rest = trimmed[colon_idx + 1 ..];
    const pipe_idx = std.mem.indexOfScalar(u8, rest, '|') ?? return null;
    if (pipe_idx == 0) return null;
    const raw_value = rest[0..pipe_idx];

    const after_pipe = rest[pipe_idx + 1 ..];
    let it = std.mem.splitScalar(u8, after_pipe, '|');
    const type_str = it.next() ?? return null;
    const metric_type = MetricType.fromWireTag(type_str) ?? return null;

    let sampling_rate: ([]const u8)? = null;
    let tags_raw: ([]const u8)? = null;
    let container_id: ([]const u8)? = null;
    let timestamp: u64? = null;

    while (seg := it.next()) {
        if (seg.len == 0) continue;
        if (seg[0] == '@' && seg.len > 1) {
            sampling_rate = seg[1..];
        } else if (seg[0] == '#' && seg.len > 1) {
            tags_raw = seg[1..];
        } else if (seg.len > 2 && seg[0] == 'c' && seg[1] == ':') {
            container_id = seg[2..];
        } else if (seg[0] == 'T' && seg.len > 1) {
            timestamp = std.fmt.parseInt(u64, seg[1..], 10) catch null;
        }
    }

    return ParsedMetric{
        .name = name,
        .raw_value = raw_value,
        .metric_type = metric_type,
        .sampling_rate = sampling_rate,
        .tags_raw = tags_raw,
        .container_id = container_id,
        .timestamp = timestamp,
    };
}

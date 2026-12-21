// High-level StatsD / DogStatsD client (`cadence::StatsdClient`, `StatsdClientBuilder`,
// and fluent `MetricBuilder` for tagged/sampled/timestamped metric emission).

const std = @import("std");
import {
    CadenceError,
    MetricError,
    MetricType,
    Counter,
    Timer,
    Gauge,
    Meter,
    Histogram,
    Distribution,
    SetMetric,
} from "./types.cp";
import { MetricValue, MetricFormatter, TagEntry, normalizePrefix } from "./builder.cp";
import { MetricSink, SinkStats } from "./sinks_core.cp";

/// Error handler callback invoked by `MetricBuilder.send()` when emission fails.
pub type ClientErrorHandler = *const fn (ctx: *anyopaque?, err: CadenceError) void;

/// Owned default tag attached to every metric emitted by a `StatsdClient`.
pub struct OwnedTag {
    pub key: ([]u8)?,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (k := _.key) {
            unsafe { alloc.free(k); }
        }
        unsafe { alloc.free(_.value); }
    }
}

/// Fluent builder returned by `StatsdClient.*WithTags(...)` methods.
/// Accumulates Datadog tags, sampling rate, container ID, and timestamp,
/// then formats and emits the metric via `trySend()` or `send()`.
pub struct MetricBuilder {
    client: *StatsdClient,
    formatter: MetricFormatter,
    deferred_err: CadenceError?,

    pub static fn init(
        client: *StatsdClient,
        key: []const u8,
        val: MetricValue,
        metric_type: MetricType,
    ): MetricBuilder {
        let fmt = MetricFormatter.init(client.allocator, client.prefix, key, val, metric_type);
        let deferred: CadenceError? = null;

        // Pre-populate client default tags
        for (i of 0..client.default_tags.items.len) {
            const dt = client.default_tags.items[i];
            if (k := dt.key) {
                fmt.withTag(k, dt.value) catch {
                    deferred = CadenceError.OutOfMemory;
                };
            } else {
                fmt.withTagValue(dt.value) catch {
                    deferred = CadenceError.OutOfMemory;
                };
            }
        }
        if (cid := client.default_container_id) {
            fmt.withContainerId(cid);
        }

        return MetricBuilder{
            .client = client,
            .formatter = fmt,
            .deferred_err = deferred,
        };
    }

    /// Attaches a `key:value` Datadog tag to this metric.
    pub fn withTag(*_, key: []const u8, value: []const u8): *MetricBuilder {
        if (_.deferred_err == null) {
            _.formatter.withTag(key, value) catch {
                _.deferred_err = CadenceError.OutOfMemory;
            };
        }
        return _;
    }

    /// Attaches a bare value-only Datadog tag to this metric.
    pub fn withTagValue(*_, value: []const u8): *MetricBuilder {
        if (_.deferred_err == null) {
            _.formatter.withTagValue(value) catch {
                _.deferred_err = CadenceError.OutOfMemory;
            };
        }
        return _;
    }

    /// Attaches a sampling rate (`|@<rate>`, must be in `[0.0, 1.0]`).
    pub fn withSamplingRate(*_, rate: f64): *MetricBuilder {
        _.formatter.withSamplingRate(rate);
        return _;
    }

    /// Attaches a container ID (`|c:<cid>`), overriding any client default container ID.
    pub fn withContainerId(*_, cid: []const u8): *MetricBuilder {
        _.formatter.withContainerId(cid);
        return _;
    }

    /// Attaches a UNIX epoch timestamp (`|T<timestamp>`).
    pub fn withTimestamp(*_, ts: u64): *MetricBuilder {
        _.formatter.withTimestamp(ts);
        return _;
    }

    /// Formats the metric, emits it to the client's sink, and returns the owned wire string.
    /// Caller owns the returned slice and must free it via `client.allocator.free(...)`.
    pub fn trySendRaw(*_): CadenceError![]u8 {
        if (e := _.deferred_err) return e;
        if (_.formatter.validate() != null) {
            return CadenceError.InvalidInput;
        }
        const wire = _.formatter.format() catch return CadenceError.EncodingError;
        errdefer { unsafe { _.client.allocator.free(wire); } }
        * = try _.client.sink.emit(wire);
        return wire;
    }

    /// Formats and emits the metric, freeing the temporary wire buffer after emission.
    pub fn trySend(*_): CadenceError!void {
        const wire = try _.trySendRaw();
        unsafe { _.client.allocator.free(wire); }
    }

    /// Formats and emits the metric; on failure, invokes the client's error handler instead of returning an error.
    pub fn send(*_) {
        _.trySend() catch |e| {
            _.client.handleError(e);
        };
    }

    pub fn deinit(*_) {
        _.formatter.deinit();
    }
}

/// Builder for configuring a `StatsdClient` with default tags, container ID, and error handler.
pub struct StatsdClientBuilder {
    allocator: std.mem.Allocator,
    raw_prefix: []const u8,
    sink: MetricSink,
    default_tags: std.ArrayList(OwnedTag),
    default_container_id: ([]u8)?,
    error_handler: ClientErrorHandler?,
    error_ctx: *anyopaque?,

    pub static fn init(alloc: std.mem.Allocator, prefix: []const u8, sink: MetricSink): StatsdClientBuilder {
        return StatsdClientBuilder{
            .allocator = alloc,
            .raw_prefix = prefix,
            .sink = sink,
            .default_tags = .empty,
            .default_container_id = null,
            .error_handler = null,
            .error_ctx = null,
        };
    }

    /// Adds a default `key:value` tag attached to every metric built by this client.
    pub fn withTag(*_, key: []const u8, value: []const u8): !*StatsdClientBuilder {
        const k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.default_tags.append(_.allocator, OwnedTag{ .key = k, .value = v });
        return _;
    }

    /// Adds a default bare value tag attached to every metric built by this client.
    pub fn withTagValue(*_, value: []const u8): !*StatsdClientBuilder {
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.default_tags.append(_.allocator, OwnedTag{ .key = null, .value = v });
        return _;
    }

    /// Sets a default Datadog container ID attached to every metric built by this client.
    pub fn withContainerId(*_, cid: []const u8): !*StatsdClientBuilder {
        if (old := _.default_container_id) {
            unsafe { _.allocator.free(old); }
        }
        _.default_container_id = try unsafe { _.allocator.dupe(u8, cid) };
        return _;
    }

    /// Registers a client-level error handler invoked by `MetricBuilder.send()` on failure.
    pub fn withErrorHandler(*_, handler: ClientErrorHandler, ctx: *anyopaque?): *StatsdClientBuilder {
        _.error_handler = handler;
        _.error_ctx = ctx;
        return _;
    }

    /// Consumes the builder's configuration and returns a `StatsdClient`.
    pub fn build(*_): !StatsdClient {
        const norm_prefix = try normalizePrefix(_.allocator, _.raw_prefix);
        const tags = _.default_tags;
        const cid = _.default_container_id;
        _.default_tags = .empty;
        _.default_container_id = null;
        return StatsdClient{
            .allocator = _.allocator,
            .prefix = norm_prefix,
            .sink = _.sink,
            .default_tags = tags,
            .default_container_id = cid,
            .error_handler = _.error_handler,
            .error_ctx = _.error_ctx,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.default_tags.items.len) {
            _.default_tags.items[i].deinit(_.allocator);
        }
        _.default_tags.deinit(_.allocator);
        if (cid := _.default_container_id) {
            unsafe { _.allocator.free(cid); }
        }
    }
}

/// Primary StatsD / DogStatsD metrics client (`cadence::StatsdClient`).
pub struct StatsdClient {
    allocator: std.mem.Allocator,
    prefix: []u8,
    sink: MetricSink,
    default_tags: std.ArrayList(OwnedTag),
    default_container_id: ([]u8)?,
    error_handler: ClientErrorHandler?,
    error_ctx: *anyopaque?,

    /// Creates a `StatsdClient` with `prefix` and `sink` (no default tags or error handler).
    pub static fn fromSink(alloc: std.mem.Allocator, prefix: []const u8, sink: MetricSink): !StatsdClient {
        const norm_prefix = try normalizePrefix(alloc, prefix);
        return StatsdClient{
            .allocator = alloc,
            .prefix = norm_prefix,
            .sink = sink,
            .default_tags = .empty,
            .default_container_id = null,
            .error_handler = null,
            .error_ctx = null,
        };
    }

    /// Creates a `StatsdClientBuilder` for configuring default tags, container ID, and error handling.
    pub static fn builder(alloc: std.mem.Allocator, prefix: []const u8, sink: MetricSink): StatsdClientBuilder {
        return StatsdClientBuilder.init(alloc, prefix, sink);
    }

    pub fn prefixStr(): []const u8 {
        return _.prefix;
    }

    pub fn handleError(err: CadenceError) {
        if (cb := _.error_handler) {
            cb(_.error_ctx, err);
        }
    }

    /// Flushes the underlying `MetricSink`.
    pub fn flush(): CadenceError!void {
        try _.sink.flush();
    }

    /// Returns statistics from the underlying `MetricSink`.
    pub fn stats(): SinkStats {
        return _.sink.stats();
    }

    // ---- Counters (c) ----

    pub fn countWithTags(*_, key: []const u8, value: i64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .signed = value }, MetricType.Counter);
    }

    pub fn count(*_, key: []const u8, value: i64): CadenceError!Counter {
        let b = _.countWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Counter.fromOwned(_.allocator, wire);
    }

    pub fn incr(*_, key: []const u8): CadenceError!Counter {
        return _.count(key, 1);
    }

    pub fn incrWithTags(*_, key: []const u8): MetricBuilder {
        return _.countWithTags(key, 1);
    }

    pub fn decr(*_, key: []const u8): CadenceError!Counter {
        return _.count(key, -1);
    }

    pub fn decrWithTags(*_, key: []const u8): MetricBuilder {
        return _.countWithTags(key, -1);
    }

    // ---- Timers (ms) ----

    pub fn timeWithTags(*_, key: []const u8, value_ms: u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .unsigned = value_ms }, MetricType.Timer);
    }

    pub fn time(*_, key: []const u8, value_ms: u64): CadenceError!Timer {
        let b = _.timeWithTags(key, value_ms);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Timer.fromOwned(_.allocator, wire);
    }

    pub fn timeF64WithTags(*_, key: []const u8, value_ms: f64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .float_val = value_ms }, MetricType.Timer);
    }

    pub fn timeF64(*_, key: []const u8, value_ms: f64): CadenceError!Timer {
        let b = _.timeF64WithTags(key, value_ms);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Timer.fromOwned(_.allocator, wire);
    }

    pub fn timeDurationNs(*_, key: []const u8, duration_ns: u64): CadenceError!Timer {
        return _.time(key, duration_ns / 1_000_000);
    }

    // ---- Gauges (g) ----

    pub fn gaugeWithTags(*_, key: []const u8, value: u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .unsigned = value }, MetricType.Gauge);
    }

    pub fn gauge(*_, key: []const u8, value: u64): CadenceError!Gauge {
        let b = _.gaugeWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Gauge.fromOwned(_.allocator, wire);
    }

    pub fn gaugeF64WithTags(*_, key: []const u8, value: f64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .float_val = value }, MetricType.Gauge);
    }

    pub fn gaugeF64(*_, key: []const u8, value: f64): CadenceError!Gauge {
        let b = _.gaugeF64WithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Gauge.fromOwned(_.allocator, wire);
    }

    // ---- Meters (m) ----

    pub fn meterWithTags(*_, key: []const u8, value: u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .unsigned = value }, MetricType.Meter);
    }

    pub fn meter(*_, key: []const u8, value: u64): CadenceError!Meter {
        let b = _.meterWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Meter.fromOwned(_.allocator, wire);
    }

    pub fn mark(*_, key: []const u8): CadenceError!Meter {
        return _.meter(key, 1);
    }

    pub fn markWithTags(*_, key: []const u8): MetricBuilder {
        return _.meterWithTags(key, 1);
    }

    // ---- Histograms (h) ----

    pub fn histogramWithTags(*_, key: []const u8, value: u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .unsigned = value }, MetricType.Histogram);
    }

    pub fn histogram(*_, key: []const u8, value: u64): CadenceError!Histogram {
        let b = _.histogramWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Histogram.fromOwned(_.allocator, wire);
    }

    pub fn histogramF64WithTags(*_, key: []const u8, value: f64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .float_val = value }, MetricType.Histogram);
    }

    pub fn histogramF64(*_, key: []const u8, value: f64): CadenceError!Histogram {
        let b = _.histogramF64WithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Histogram.fromOwned(_.allocator, wire);
    }

    pub fn histogramPackedWithTags(*_, key: []const u8, values: []const u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .packed_unsigned = values }, MetricType.Histogram);
    }

    pub fn histogramPacked(*_, key: []const u8, values: []const u64): CadenceError!Histogram {
        let b = _.histogramPackedWithTags(key, values);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Histogram.fromOwned(_.allocator, wire);
    }

    // ---- Distributions (d) ----

    pub fn distributionWithTags(*_, key: []const u8, value: u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .unsigned = value }, MetricType.Distribution);
    }

    pub fn distribution(*_, key: []const u8, value: u64): CadenceError!Distribution {
        let b = _.distributionWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Distribution.fromOwned(_.allocator, wire);
    }

    pub fn distributionF64WithTags(*_, key: []const u8, value: f64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .float_val = value }, MetricType.Distribution);
    }

    pub fn distributionF64(*_, key: []const u8, value: f64): CadenceError!Distribution {
        let b = _.distributionF64WithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Distribution.fromOwned(_.allocator, wire);
    }

    pub fn distributionPackedWithTags(*_, key: []const u8, values: []const u64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .packed_unsigned = values }, MetricType.Distribution);
    }

    pub fn distributionPacked(*_, key: []const u8, values: []const u64): CadenceError!Distribution {
        let b = _.distributionPackedWithTags(key, values);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return Distribution.fromOwned(_.allocator, wire);
    }

    // ---- Sets (s) ----

    pub fn setWithTags(*_, key: []const u8, value: i64): MetricBuilder {
        return MetricBuilder.init(_, key, MetricValue{ .signed = value }, MetricType.Set);
    }

    pub fn set(*_, key: []const u8, value: i64): CadenceError!SetMetric {
        let b = _.setWithTags(key, value);
        defer b.deinit();
        const wire = try b.trySendRaw();
        return SetMetric.fromOwned(_.allocator, wire);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.prefix); }
        for (i of 0.._.default_tags.items.len) {
            _.default_tags.items[i].deinit(_.allocator);
        }
        _.default_tags.deinit(_.allocator);
        if (cid := _.default_container_id) {
            unsafe { _.allocator.free(cid); }
        }
    }
}

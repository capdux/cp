// Extension utilities and value conversion helpers (`cadence::ext`).
// Provides Duration conversions, packed metric batch helpers, and tag sanitization.

const std = @import("std");
import { CadenceError, MetricType } from "./types.cp";
import { MetricValue, MetricFormatter } from "./builder.cp";
import { MetricSink } from "./sinks_core.cp";

/// Time duration representation (seconds + sub-second nanoseconds), matching `std::time::Duration`.
pub struct Duration {
    pub secs: u64,
    pub nanos: u32,

    pub static fn fromSecs(s: u64): Duration {
        return Duration{ .secs = s, .nanos = 0 };
    }

    pub static fn fromMillis(ms: u64): Duration {
        return Duration{
            .secs = ms / 1000,
            .nanos = @intCast((ms % 1000) * 1_000_000),
        };
    }

    pub static fn fromMicros(us: u64): Duration {
        return Duration{
            .secs = us / 1_000_000,
            .nanos = @intCast((us % 1_000_000) * 1000),
        };
    }

    pub static fn fromNanos(ns: u64): Duration {
        return Duration{
            .secs = ns / 1_000_000_000,
            .nanos = @intCast(ns % 1_000_000_000),
        };
    }

    /// Converts duration to whole milliseconds (`ToTimerValue` / `ToHistogramValue` conversion).
    pub fn asMillis(): u64 {
        return _.secs * 1000 + (@as(u64, _.nanos) / 1_000_000);
    }

    /// Converts duration to fractional milliseconds (`f64`).
    pub fn asMillisF64(): f64 {
        return (@as(f64, @floatFromInt(_.secs)) * 1000.0)
            + (@as(f64, @floatFromInt(_.nanos)) / 1_000_000.0);
    }

    /// Converts duration to total nanoseconds.
    pub fn asNanos(): u64 {
        return _.secs * 1_000_000_000 + @as(u64, _.nanos);
    }

    /// Converts duration to fractional seconds (`f64`).
    pub fn asSecsF64(): f64 {
        return @as(f64, @floatFromInt(_.secs))
            + (@as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0);
    }
}

/// Sanitizes a StatsD metric key or tag value by replacing reserved delimiters
/// (`:`, `|`, `@`, `\n`, `\r`, `,`) with `replacement` (typically `'_'`).
pub fn sanitizeWireToken(alloc: std.mem.Allocator, raw: []const u8, replacement: u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, raw.len) };
    for (i of 0..raw.len) {
        const c = raw[i];
        if (c == ':' || c == '|' || c == '@' || c == '\n' || c == '\r' || c == ',') {
            out[i] = replacement;
        } else {
            out[i] = c;
        }
    }
    return out;
}

/// Returns true if `key` contains no StatsD wire-protocol delimiter characters.
pub fn isValidMetricKey(key: []const u8): bool {
    if (key.len == 0) return false;
    for (i of 0..key.len) {
        const c = key[i];
        if (c == ':' || c == '|' || c == '\n' || c == '\r' || c == 0) {
            return false;
        }
    }
    return true;
}

/// Formats a batch of `Duration` values as packed millisecond values for a Timer or Histogram.
pub fn formatPackedDurations(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    key: []const u8,
    durations: []const Duration,
    metric_type: MetricType,
): ![]u8 {
    let ms_vals = try unsafe { alloc.alloc(u64, durations.len) };
    defer { unsafe { alloc.free(ms_vals); } }
    for (i of 0..durations.len) {
        ms_vals[i] = durations[i].asMillis();
    }
    let fmt = MetricFormatter.init(alloc, prefix, key, MetricValue{ .packed_unsigned = ms_vals }, metric_type);
    defer fmt.deinit();
    return fmt.format();
}

/// Joins multiple pre-formatted StatsD metric lines into a single newline-delimited datagram.
pub fn joinMetricDatagram(alloc: std.mem.Allocator, lines: []const []const u8): ![]u8 {
    if (lines.len == 0) return unsafe { alloc.alloc(u8, 0) };
    let total: usize = 0;
    for (i of 0..lines.len) {
        total += lines[i].len;
        if (i > 0) total += 1;
    }
    let out = try unsafe { alloc.alloc(u8, total) };
    let pos: usize = 0;
    for (i of 0..lines.len) {
        if (i > 0) {
            out[pos] = '\n';
            pos += 1;
        }
        @memcpy(out[pos .. pos + lines[i].len], lines[i]);
        pos += lines[i].len;
    }
    return out;
}

/// Splits a multi-line StatsD datagram into individual non-empty metric lines and emits each to `sink`.
pub fn replayDatagram(datagram: []const u8, sink: MetricSink): CadenceError!usize {
    let emitted: usize = 0;
    let it = std.mem.splitScalar(u8, datagram, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trimEnd(u8, line, "\r");
        if (trimmed.len == 0) continue;
        * = try sink.emit(trimmed);
        emitted += 1;
    }
    return emitted;
}

/// Accumulates multiple StatsD metric lines into an in-memory batch and emits them
/// either as individual lines or as a single newline-delimited datagram.
pub struct MetricBatch {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    line_count: usize,

    pub static fn init(alloc: std.mem.Allocator): MetricBatch {
        return MetricBatch{
            .allocator = alloc,
            .buf = .empty,
            .line_count = 0,
        };
    }

    /// Appends a pre-formatted StatsD metric line to the batch.
    pub fn pushLine(*_, line: []const u8): !void {
        if (line.len == 0) return;
        if (_.buf.items.len > 0) {
            try _.buf.append(_.allocator, '\n');
        }
        try _.buf.appendSlice(_.allocator, line);
        _.line_count += 1;
    }

    /// Formats and appends a simple metric directly into the batch.
    pub fn pushMetric(
        *_,
        prefix: []const u8,
        key: []const u8,
        val: MetricValue,
        metric_type: MetricType,
    ): !void {
        let fmt = MetricFormatter.init(_.allocator, prefix, key, val, metric_type);
        defer fmt.deinit();
        const wire = try fmt.format();
        defer { unsafe { _.allocator.free(wire); } }
        try _.pushLine(wire);
    }

    /// Returns the combined newline-delimited datagram payload.
    pub fn asDatagram(): []const u8 {
        return _.buf.items;
    }

    /// Returns the number of metric lines currently accumulated.
    pub fn len(): usize {
        return _.line_count;
    }

    /// Returns true if the batch contains no lines.
    pub fn isEmpty(): bool {
        return _.line_count == 0;
    }

    /// Emits the entire batch as a single datagram to `sink` and clears the batch.
    pub fn flushAsDatagram(*_, sink: MetricSink): CadenceError!usize {
        if (_.buf.items.len == 0) return 0;
        const written = try sink.emit(_.buf.items);
        _.clear();
        return written;
    }

    /// Clears all buffered metric lines while retaining capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.line_count = 0;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }
}

// Core Prometheus / OpenMetrics types, units, labels, descriptors, validation & formatting.
// Mirrors `src/metrics.rs`, `src/registry.rs` (`Unit`, `Descriptor`), and `src/encoding.rs`.

const std = @import("std");

/// Content-Type header for OpenMetrics 1.0.0 text exposition format.
pub const OPENMETRICS_TEXT_CONTENT_TYPE: []const u8 = "application/openmetrics-text; version=1.0.0; charset=utf-8";

/// Content-Type header for Prometheus 0.0.4 text exposition format.
pub const PROMETHEUS_TEXT_CONTENT_TYPE: []const u8 = "text/plain; version=0.0.4; charset=utf-8";

/// Content-Type header for OpenMetrics protobuf exposition format.
pub const OPENMETRICS_PROTOBUF_CONTENT_TYPE: []const u8 = "application/openmetrics-protobuf; version=1.0.0";

/// Content-Type header for Prometheus delimited protobuf exposition format.
pub const PROMETHEUS_PROTOBUF_CONTENT_TYPE: []const u8 = "application/vnd.google.protobuf; proto=io.prometheus.client.MetricFamily; encoding=delimited";

/// Errors produced by `prometheus-client` operations and encoders.
pub const PrometheusError = error{
    /// Memory allocation failed.
    OutOfMemory,
    /// Invalid metric name (empty or disallowed characters).
    InvalidMetricName,
    /// Invalid label name (empty or disallowed characters).
    InvalidLabelName,
    /// Invalid bucket configuration (non-increasing, non-positive, or empty).
    InvalidBuckets,
    /// Invalid native histogram schema (must be in -4..=8).
    InvalidSchema,
    /// Duplicate metric name registered in the same registry scope.
    DuplicateMetric,
    /// Counter increment was negative or NaN.
    NegativeIncrement,
    /// Encoding buffer write error.
    EncodeError,
};

/// OpenMetrics / Prometheus metric family type (mirrors `encoding::MetricType`).
pub enum MetricType {
    Counter,
    Gauge,
    Histogram,
    Info,
    StateSet,
    Summary,
    Unknown,

    /// Return the OpenMetrics / Prometheus `# TYPE` string representation.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Counter => "counter",
            .Gauge => "gauge",
            .Histogram => "histogram",
            .Info => "info",
            .StateSet => "stateset",
            .Summary => "summary",
            .Unknown => "unknown",
        };
    }

    /// Return the Prometheus 0.0.4 text `# TYPE` string (maps `Unknown` -> `untyped`, `Info`/`StateSet` -> `gauge`).
    pub fn asPrometheusTextStr(): []const u8 {
        return switch (_) {
            .Counter => "counter",
            .Gauge => "gauge",
            .Histogram => "histogram",
            .Summary => "summary",
            .Info => "gauge",
            .StateSet => "gauge",
            .Unknown => "untyped",
        };
    }

    /// Return the OpenMetrics protobuf enum numeric value.
    pub fn toOpenMetricsProto(): u32 {
        return switch (_) {
            .Unknown => 0,
            .Gauge => 1,
            .Counter => 2,
            .StateSet => 3,
            .Info => 4,
            .Histogram => 5,
            .Summary => 7,
        };
    }

    /// Return the Prometheus `io.prometheus.client.MetricType` protobuf enum numeric value.
    pub fn toPrometheusProto(): u32 {
        return switch (_) {
            .Counter => 0,
            .Gauge => 1,
            .Summary => 2,
            .Unknown => 3,
            .Histogram => 4,
            .Info => 1,
            .StateSet => 1,
        };
    }
}

/// Standard OpenMetrics metric units (mirrors `registry::Unit`).
pub const Unit = union(enum) {
    amperes: void,
    bytes: void,
    celsius: void,
    grams: void,
    joules: void,
    meters: void,
    ratios: void,
    seconds: void,
    volts: void,
    other: []const u8,

    /// Return the canonical unit suffix string.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .amperes => "amperes",
            .bytes => "bytes",
            .celsius => "celsius",
            .grams => "grams",
            .joules => "joules",
            .meters => "meters",
            .ratios => "ratios",
            .seconds => "seconds",
            .volts => "volts",
            .other => |s| s,
        };
    }

    /// Clone a `Unit`, duplicating `other` slice if present.
    pub fn clone(alloc: std.mem.Allocator): Unit ! PrometheusError {
        return switch (_) {
            .other => |s| Unit { .other = unsafe { alloc.dupe(u8, s) } catch return PrometheusError.OutOfMemory },
            else => _,
        };
    }

    /// Free owned memory if `other` was allocated.
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .other => |s| {
                if (s.len > 0) unsafe { alloc.free(s); }
            },
            else => {},
        }
    }
};

/// A single key/value label pair (borrowed view).
pub struct LabelPair {
    pub name: []const u8,
    pub value: []const u8,

    pub static fn init(name: []const u8, value: []const u8): LabelPair {
        return LabelPair { name: name, value: value };
    }

    pub fn eql(other: LabelPair): bool {
        return std.mem.eql(u8, _.name, other.name) && std.mem.eql(u8, _.value, other.value);
    }
}

/// An owned key/value label pair.
pub struct OwnedLabelPair {
    pub name: []u8,
    pub value: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        value: []const u8,
    ): OwnedLabelPair ! PrometheusError {
        const n = unsafe { alloc.dupe(u8, name) } catch return PrometheusError.OutOfMemory;
        errdefer { unsafe { alloc.free(n); } }
        const v = unsafe { alloc.dupe(u8, value) } catch return PrometheusError.OutOfMemory;
        return OwnedLabelPair { name: n, value: v };
    }

    pub fn asPair(): LabelPair {
        return LabelPair { name: _.name, value: _.value };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = _.name[0..0];
        }
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
            _.value = _.value[0..0];
        }
    }
}

/// An owned, ordered set of label pairs attached to a metric series or exemplar.
pub struct LabelSet {
    pub pairs: std.ArrayList(OwnedLabelPair),

    pub static fn init(): LabelSet {
        return LabelSet { pairs: .empty };
    }

    pub static fn fromSlice(
        alloc: std.mem.Allocator,
        slice: []const LabelPair,
    ): LabelSet ! PrometheusError {
        let set = LabelSet.init();
        errdefer set.deinit(alloc);
        for (i of 0..slice.len) {
            try set.add(alloc, slice[i].name, slice[i].value);
        }
        return set;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.pairs.items.len) {
            _.pairs.items[i].deinit(alloc);
        }
        _.pairs.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void ! PrometheusError {
        const pair = try OwnedLabelPair.init(alloc, name, value);
        _.pairs.append(alloc, pair) catch {
            let owned = pair;
            owned.deinit(alloc);
            return PrometheusError.OutOfMemory;
        };
    }

    pub fn clone(alloc: std.mem.Allocator): LabelSet ! PrometheusError {
        let copy = LabelSet.init();
        errdefer copy.deinit(alloc);
        for (i of 0.._.pairs.items.len) {
            try copy.add(alloc, _.pairs.items[i].name, _.pairs.items[i].value);
        }
        return copy;
    }

    pub fn len(): usize {
        return _.pairs.items.len;
    }

    pub fn isEmpty(): bool {
        return _.pairs.items.len == 0;
    }

    pub fn eql(other: LabelSet): bool {
        if (_.pairs.items.len != other.pairs.items.len) {
            return false;
        }
        for (i of 0.._.pairs.items.len) {
            if (!std.mem.eql(u8, _.pairs.items[i].name, other.pairs.items[i].name) ||
                !std.mem.eql(u8, _.pairs.items[i].value, other.pairs.items[i].value))
            {
                return false;
            }
        }
        return true;
    }

    pub fn eqlSlice(slice: []const LabelPair): bool {
        if (_.pairs.items.len != slice.len) {
            return false;
        }
        for (i of 0..slice.len) {
            if (!std.mem.eql(u8, _.pairs.items[i].name, slice[i].name) ||
                !std.mem.eql(u8, _.pairs.items[i].value, slice[i].value))
            {
                return false;
            }
        }
        return true;
    }

    /// Compute a canonical 64-bit hash over all (name, value) pairs.
    pub fn hash(): u64 {
        let h = std.hash.Wyhash.init(0x9E3779B97F4A7C15);
        for (i of 0.._.pairs.items.len) {
            h.update(_.pairs.items[i].name);
            h.update("\x00");
            h.update(_.pairs.items[i].value);
            h.update("\x01");
        }
        return h.final();
    }
}

/// Compute a canonical 64-bit hash over a borrowed `[]const LabelPair` slice.
pub fn hashLabelSlice(slice: []const LabelPair): u64 {
    let h = std.hash.Wyhash.init(0x9E3779B97F4A7C15);
    for (i of 0..slice.len) {
        h.update(slice[i].name);
        h.update("\x00");
        h.update(slice[i].value);
        h.update("\x01");
    }
    return h.final();
}

/// A Unix timestamp with nanosecond precision (mirrors OpenMetrics / Protobuf Timestamp).
pub struct Timestamp {
    pub seconds: i64,
    pub nanos: i32,

    pub static fn fromSeconds(secs: i64): Timestamp {
        return Timestamp { seconds: secs, nanos: 0 };
    }

    pub static fn fromMillis(ms: i64): Timestamp {
        const secs = @divFloor(ms, 1000);
        const rem = @mod(ms, 1000);
        return Timestamp {
            seconds: secs,
            nanos: @intCast(rem * 1_000_000),
        };
    }

    pub static fn fromFloatSeconds(secs: f64): Timestamp {
        const whole: i64 = @intFromFloat(@floor(secs));
        const frac = secs - @as(f64, @floatFromInt(whole));
        const ns: i32 = @intFromFloat(@round(frac * 1_000_000_000.0));
        return Timestamp { seconds: whole, nanos: ns };
    }

    pub fn toFloatSeconds(): f64 {
        return @as(f64, @floatFromInt(_.seconds)) + (@as(f64, @floatFromInt(_.nanos)) / 1_000_000_000.0);
    }

    pub fn toMillis(): i64 {
        return _.seconds * 1000 + @divTrunc(@as(i64, _.nanos), 1_000_000);
    }
}

/// Metric family descriptor metadata (mirrors `registry::Descriptor`).
pub struct Descriptor {
    pub name: []u8,
    pub help: []u8,
    pub unit: Unit?,
    pub labels: LabelSet,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        help: []const u8,
        unit: Unit?,
        labels: []const LabelPair,
    ): Descriptor ! PrometheusError {
        const name_dup = unsafe { alloc.dupe(u8, name) } catch return PrometheusError.OutOfMemory;
        errdefer { unsafe { alloc.free(name_dup); } }
        const help_dup = unsafe { alloc.dupe(u8, help) } catch return PrometheusError.OutOfMemory;
        errdefer { unsafe { alloc.free(help_dup); } }
        let unit_dup: Unit? = null;
        if (u := unit) {
            unit_dup = try u.clone(alloc);
        }
        errdefer {
            if (u := unit_dup) {
                u.deinit(alloc);
            }
        }
        const label_set = try LabelSet.fromSlice(alloc, labels);

        return Descriptor {
            name: name_dup,
            help: help_dup,
            unit: unit_dup,
            labels: label_set,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.help); }
        if (u := _.unit) {
            u.deinit(alloc);
        }
        _.labels.deinit(alloc);
    }

    pub fn unitStr(): ([]const u8)? {
        if (u := _.unit) {
            return u.asStr();
        }
        return null;
    }
}

// ============================================================================
// Validation & Escaping Utilities (mirrors `src/encoding/text.rs`)
// ============================================================================

/// Returns true if `name` conforms to the legacy ASCII Prometheus metric name regex
/// `[a-zA-Z_:][a-zA-Z0-9_:]*`.
pub fn isValidLegacyMetricName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    const first = name[0];
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || first == ':')) {
        return false;
    }
    for (i of 1..name.len) {
        const c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == ':')) {
            return false;
        }
    }
    return true;
}

/// Returns true if `name` conforms to the legacy ASCII Prometheus label name regex
/// `[a-zA-Z_][a-zA-Z0-9_]*`.
pub fn isValidLegacyLabelName(name: []const u8): bool {
    if (name.len == 0) {
        return false;
    }
    const first = name[0];
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_')) {
        return false;
    }
    for (i of 1..name.len) {
        const c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

/// Escape a metric `# HELP` string per OpenMetrics/Prometheus text rules (`\`, `\n`, `"`).
pub fn appendEscapedHelp(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    help: []const u8,
): void ! PrometheusError {
    for (i of 0..help.len) {
        const c = help[i];
        if (c == '\\') {
            out.*.appendSlice(alloc, "\\\\") catch return PrometheusError.OutOfMemory;
        } else if (c == '\n') {
            out.*.appendSlice(alloc, "\\n") catch return PrometheusError.OutOfMemory;
        } else if (c == '"') {
            out.*.appendSlice(alloc, "\\\"") catch return PrometheusError.OutOfMemory;
        } else {
            out.*.append(alloc, c) catch return PrometheusError.OutOfMemory;
        }
    }
}

/// Escape a label value per OpenMetrics/Prometheus text rules (`\`, `\n`, `"`).
pub fn appendEscapedLabelValue(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    val: []const u8,
): void ! PrometheusError {
    try appendEscapedHelp(alloc, out, val);
}

/// Format an `f64` value according to OpenMetrics / Prometheus text conventions
/// (`+Inf`, `-Inf`, `NaN`, or decimal representation).
pub fn appendFloatText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    val: f64,
): void ! PrometheusError {
    if (std.math.isNan(val)) {
        out.*.appendSlice(alloc, "NaN") catch return PrometheusError.OutOfMemory;
        return;
    }
    if (std.math.isPositiveInf(val)) {
        out.*.appendSlice(alloc, "+Inf") catch return PrometheusError.OutOfMemory;
        return;
    }
    if (std.math.isNegativeInf(val)) {
        out.*.appendSlice(alloc, "-Inf") catch return PrometheusError.OutOfMemory;
        return;
    }
    // Check if exact integer representable cleanly (e.g. 0.0 -> "0.0" or "0")
    let buf: [64]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch return PrometheusError.EncodeError;
    out.*.appendSlice(alloc, s) catch return PrometheusError.OutOfMemory;
}

/// Format a `u64` integer in base 10 into `out`.
pub fn appendU64Text(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    val: u64,
): void ! PrometheusError {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch return PrometheusError.EncodeError;
    out.*.appendSlice(alloc, s) catch return PrometheusError.OutOfMemory;
}

/// Format an `i64` integer in base 10 into `out`.
pub fn appendI64Text(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    val: i64,
): void ! PrometheusError {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch return PrometheusError.EncodeError;
    out.*.appendSlice(alloc, s) catch return PrometheusError.OutOfMemory;
}

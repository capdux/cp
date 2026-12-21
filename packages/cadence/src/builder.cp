// StatsD / DogStatsD wire-protocol formatter and fluent metric builder.
// Supports single and packed multi-values, key-value and bare tags,
// sampling rates (`|@rate`), container IDs (`|c:id`), and timestamps (`|Tts`).

const std = @import("std");
import { MetricType, MetricError, CadenceError } from "./types.cp";

/// Typed value payload for a StatsD metric (single or colon-delimited packed values).
pub const MetricValue = union(enum) {
    signed: i64,
    packed_signed: []const i64,
    unsigned: u64,
    packed_unsigned: []const u64,
    float_val: f64,
    packed_float: []const f64,

    /// Returns the number of scalar values encoded by this `MetricValue`.
    pub fn count(): usize {
        return switch (_) {
            .signed, .unsigned, .float_val => 1,
            .packed_signed => |vals| vals.len,
            .packed_unsigned => |vals| vals.len,
            .packed_float => |vals| vals.len,
        };
    }

    /// Returns true if a packed value slice is empty.
    pub fn isEmpty(): bool {
        return _.count() == 0;
    }

    /// Appends the StatsD wire representation of this value to `out`.
    pub fn appendTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_) {
            .signed => |v| try appendIntSigned(alloc, out, v),
            .unsigned => |v| try appendIntUnsigned(alloc, out, v),
            .float_val => |v| try appendFloat(alloc, out, v),
            .packed_signed => |vals| {
                for (i of 0..vals.len) {
                    if (i > 0) try out.append(alloc, ':');
                    try appendIntSigned(alloc, out, vals[i]);
                }
            },
            .packed_unsigned => |vals| {
                for (i of 0..vals.len) {
                    if (i > 0) try out.append(alloc, ':');
                    try appendIntUnsigned(alloc, out, vals[i]);
                }
            },
            .packed_float => |vals| {
                for (i of 0..vals.len) {
                    if (i > 0) try out.append(alloc, ':');
                    try appendFloat(alloc, out, vals[i]);
                }
            },
        }
    }
};

fn appendIntSigned(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: i64): !void {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return CadenceError.EncodingError;
    try out.appendSlice(alloc, s);
}

fn appendIntUnsigned(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u64): !void {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return CadenceError.EncodingError;
    try out.appendSlice(alloc, s);
}

fn appendFloat(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: f64): !void {
    if (std.math.isNan(v) || std.math.isInf(v)) {
        return CadenceError.InvalidInput;
    }
    let tmp: [64]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return CadenceError.EncodingError;
    try out.appendSlice(alloc, s);
}

/// A single Datadog-style tag: either `key:value` or bare `value`.
pub struct TagEntry {
    pub key: ([]const u8)?,
    pub value: []const u8,
}

/// Low-level StatsD / DogStatsD metric wire formatter.
pub struct MetricFormatter {
    allocator: std.mem.Allocator,
    prefix: []const u8,
    key: []const u8,
    val: MetricValue,
    metric_type: MetricType,
    tags: std.ArrayList(TagEntry),
    timestamp: u64?,
    sampling_rate: f64?,
    container_id: ([]const u8)?,
    base_size: usize,
    kv_size: usize,

    pub const TAG_PREFIX: []const u8 = "|#";

    pub static fn init(
        alloc: std.mem.Allocator,
        prefix: []const u8,
        key: []const u8,
        val: MetricValue,
        metric_type: MetricType,
    ): MetricFormatter {
        const value_count = val.count();
        return MetricFormatter{
            .allocator = alloc,
            .prefix = prefix,
            .key = key,
            .val = val,
            .metric_type = metric_type,
            .tags = .empty,
            .timestamp = null,
            .sampling_rate = null,
            .container_id = null,
            .base_size = prefix.len + key.len + 1 + 10 * value_count + 1 + 2,
            .kv_size = 0,
        };
    }

    pub static fn counter(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Counter);
    }

    pub static fn timer(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Timer);
    }

    pub static fn gauge(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Gauge);
    }

    pub static fn meter(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Meter);
    }

    pub static fn histogram(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Histogram);
    }

    pub static fn distribution(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Distribution);
    }

    pub static fn set(alloc: std.mem.Allocator, prefix: []const u8, key: []const u8, val: MetricValue): MetricFormatter {
        return MetricFormatter.init(alloc, prefix, key, val, MetricType.Set);
    }

    /// Adds a `key:value` Datadog tag.
    pub fn withTag(*_, key: []const u8, value: []const u8): !void {
        try _.tags.append(_.allocator, TagEntry{ .key = key, .value = value });
        _.kv_size += key.len + 1 + value.len;
    }

    /// Adds a bare value-only Datadog tag.
    pub fn withTagValue(*_, value: []const u8): !void {
        try _.tags.append(_.allocator, TagEntry{ .key = null, .value = value });
        _.kv_size += value.len;
    }

    /// Sets the UNIX epoch timestamp extension (`|T<timestamp>`).
    pub fn withTimestamp(*_, ts: u64) {
        _.timestamp = ts;
    }

    /// Sets the sampling rate extension (`|@<rate>`).
    pub fn withSamplingRate(*_, rate: f64) {
        _.sampling_rate = rate;
    }

    /// Sets the Datadog container ID extension (`|c:<container_id>`).
    pub fn withContainerId(*_, cid: []const u8) {
        _.container_id = cid;
    }

    /// Estimates the formatted byte length to pre-size the output buffer.
    pub fn sizeHint(): usize {
        let total = _.base_size;
        if (_.sampling_rate != null) {
            total += 2 + 17;
        }
        if (_.tags.items.len > 0) {
            total += TAG_PREFIX.len + _.kv_size + _.tags.items.len - 1;
        }
        if (cid := _.container_id) {
            total += 3 + cid.len;
        }
        if (_.timestamp != null) {
            total += 2 + 10;
        }
        return total;
    }

    /// Validates key, values, and sampling rate before formatting.
    pub fn validate(): MetricError? {
        if (_.key.len == 0) {
            return MetricError.invalidInput("Metric key cannot be empty");
        }
        if (_.val.isEmpty()) {
            return MetricError.invalidInput("Packed metric value slice cannot be empty");
        }
        if (rate := _.sampling_rate) {
            if (std.math.isNan(rate) || rate < 0.0 || rate > 1.0) {
                return MetricError.invalidInput("Sampling rate must be in [0.0, 1.0]");
            }
        }
        return null;
    }

    /// Formats the metric into a newly allocated byte slice owned by the caller.
    /// Wire order: `<prefix><key>:<val>|<type>[|@<rate>][|#<tags>][|c:<cid>][|T<ts>]`.
    pub fn format(): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.allocator);
        try out.ensureTotalCapacity(_.allocator, _.sizeHint());

        // 1. Base metric: <prefix><key>:<value>|<type>
        try out.appendSlice(_.allocator, _.prefix);
        try out.appendSlice(_.allocator, _.key);
        try out.append(_.allocator, ':');
        try _.val.appendTo(_.allocator, &out);
        try out.append(_.allocator, '|');
        try out.appendSlice(_.allocator, _.metric_type.wireTag());

        // 2. Sampling rate: |@<rate>
        if (rate := _.sampling_rate) {
            try out.appendSlice(_.allocator, "|@");
            try appendFloat(_.allocator, &out, rate);
        }

        // 3. Tags: |#<k:v>,<v2>,...
        if (_.tags.items.len > 0) {
            try out.appendSlice(_.allocator, TAG_PREFIX);
            for (i of 0.._.tags.items.len) {
                if (i > 0) try out.append(_.allocator, ',');
                const entry = _.tags.items[i];
                if (k := entry.key) {
                    try out.appendSlice(_.allocator, k);
                    try out.append(_.allocator, ':');
                }
                try out.appendSlice(_.allocator, entry.value);
            }
        }

        // 4. Container ID: |c:<container_id>
        if (cid := _.container_id) {
            try out.appendSlice(_.allocator, "|c:");
            try out.appendSlice(_.allocator, cid);
        }

        // 5. Timestamp: |T<timestamp>
        if (ts := _.timestamp) {
            try out.appendSlice(_.allocator, "|T");
            try appendIntUnsigned(_.allocator, &out, ts);
        }

        return out.toOwnedSlice(_.allocator);
    }

    pub fn deinit(*_) {
        _.tags.deinit(_.allocator);
    }
}

/// Normalizes a client prefix so non-empty prefixes always end with a single `.`.
pub fn normalizePrefix(alloc: std.mem.Allocator, raw_prefix: []const u8): ![]u8 {
    if (raw_prefix.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    const trimmed = std.mem.trimEnd(u8, raw_prefix, ".");
    if (trimmed.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    let out = try unsafe { alloc.alloc(u8, trimmed.len + 1) };
    @memcpy(out[0..trimmed.len], trimmed);
    out[trimmed.len] = '.';
    return out;
}

/// Formats a metric directly into an owned slice without tags or extensions.
pub fn formatSimpleMetric(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    key: []const u8,
    val: MetricValue,
    metric_type: MetricType,
): ![]u8 {
    let fmt = MetricFormatter.init(alloc, prefix, key, val, metric_type);
    defer fmt.deinit();
    return fmt.format();
}

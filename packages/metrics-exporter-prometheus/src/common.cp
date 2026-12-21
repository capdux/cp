// packages/metrics-exporter-prometheus/src/common.cp
// Core metric types, matchers, label sets, units, and build errors.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import fmtMod from "./formatting.cp";

/// Errors returned while configuring or building a Prometheus recorder/exporter.
pub const BuildError = error{
    FailedToCreateRuntime,
    FailedToCreateHTTPListener,
    FailedToSetGlobalRecorder,
    InvalidAllowlistAddress,
    InvalidPushGatewayEndpoint,
    MissingExporterConfiguration,
    EmptyBucketsOrQuantiles,
    ZeroBucketDuration,
    OutOfMemory,
};

/// Metric measurement units following `metrics::Unit` & Prometheus naming conventions.
pub const Unit = enum {
    count,
    percent,
    seconds,
    milliseconds,
    microseconds,
    nanoseconds,
    terabytes,
    gigabytes,
    megabytes,
    kilobytes,
    bytes,
    terabits_per_second,
    gigabits_per_second,
    megabits_per_second,
    kilobits_per_second,
    bits_per_second,
    count_per_second,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .count => "count",
            .percent => "percent",
            .seconds => "seconds",
            .milliseconds => "milliseconds",
            .microseconds => "microseconds",
            .nanoseconds => "nanoseconds",
            .terabytes => "terabytes",
            .gigabytes => "gigabytes",
            .megabytes => "megabytes",
            .kilobytes => "kilobytes",
            .bytes => "bytes",
            .terabits_per_second => "terabits_per_second",
            .gigabits_per_second => "gigabits_per_second",
            .megabits_per_second => "megabits_per_second",
            .kilobits_per_second => "kilobits_per_second",
            .bits_per_second => "bits_per_second",
            .count_per_second => "count_per_second",
        };
    }

    pub fn prometheusSuffix(): ([]const u8)? {
        return switch (_) {
            .count => null,
            .percent => "ratio",
            else => _.asStr(),
        };
    }
};

/// Bitmask selecting which metric kinds participate in idle recency eviction.
pub struct MetricKindMask {
    pub bits: u8,

    pub const NONE: MetricKindMask = MetricKindMask{ .bits = 0 };
    pub const COUNTER: MetricKindMask = MetricKindMask{ .bits = 1 };
    pub const GAUGE: MetricKindMask = MetricKindMask{ .bits = 2 };
    pub const HISTOGRAM: MetricKindMask = MetricKindMask{ .bits = 4 };
    pub const ALL: MetricKindMask = MetricKindMask{ .bits = 7 };

    pub fn contains(other: MetricKindMask): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn unionWith(other: MetricKindMask): MetricKindMask {
        return MetricKindMask{ .bits = _.bits | other.bits };
    }
}

/// A single key/value metric label pair.
pub struct Label {
    pub key: []const u8,
    pub value: []const u8,

    pub static fn new(key: []const u8, value: []const u8): Label {
        return Label{ .key = key, .value = value };
    }
}

/// Owned key/value label pair stored inside `LabelSet` and `GlobalLabels`.
pub struct OwnedLabel {
    pub key: []u8,
    pub value: []u8,

    pub static fn init(alloc: std.mem.Allocator, k: []const u8, v: []const u8): !OwnedLabel {
        const kd = unsafe { alloc.dupe(u8, k) }?;
        errdefer { unsafe { alloc.free(kd); } }
        const vd = unsafe { alloc.dupe(u8, v) }?;
        return OwnedLabel{ .key = kd, .value = vd };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }

    pub fn clone(alloc: std.mem.Allocator): !OwnedLabel {
        return OwnedLabel.init(alloc, _.key, _.value);
    }
}

/// Metric key: name plus slice of labels.
pub struct Key {
    pub name: []const u8,
    pub labels: []const Label = &.{},

    pub static fn fromName(name: []const u8): Key {
        return Key{ .name = name, .labels = &.{} };
    }

    pub static fn fromParts(name: []const u8, labels: []const Label): Key {
        return Key{ .name = name, .labels = labels };
    }
}

/// Matches a metric name by exact match, prefix, or suffix for bucket / native histogram overrides.
pub const Matcher = union(enum) {
    full: []u8,
    prefix: []u8,
    suffix: []u8,

    pub static fn fromFull(alloc: std.mem.Allocator, s: []const u8): !Matcher {
        return .{ .full = unsafe { alloc.dupe(u8, s) }? };
    }

    pub static fn fromPrefix(alloc: std.mem.Allocator, s: []const u8): !Matcher {
        return .{ .prefix = unsafe { alloc.dupe(u8, s) }? };
    }

    pub static fn fromSuffix(alloc: std.mem.Allocator, s: []const u8): !Matcher {
        return .{ .suffix = unsafe { alloc.dupe(u8, s) }? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .full => |s| unsafe { alloc.free(s) },
            .prefix => |s| unsafe { alloc.free(s) },
            .suffix => |s| unsafe { alloc.free(s) },
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Matcher {
        return switch (_) {
            .full => |s| Matcher.fromFull(alloc, s),
            .prefix => |s| Matcher.fromPrefix(alloc, s),
            .suffix => |s| Matcher.fromSuffix(alloc, s),
        };
    }

    pub fn matches(key: []const u8): bool {
        return switch (_) {
            .full => |f| std.mem.eql(u8, key, f),
            .prefix => |p| std.mem.startsWith(u8, key, p),
            .suffix => |s| std.mem.endsWith(u8, key, s),
        };
    }

    pub fn sanitized(alloc: std.mem.Allocator): !Matcher {
        return switch (_) {
            .full => |f| .{ .full = fmtMod.sanitizeMetricName(alloc, f)? },
            .prefix => |p| .{ .prefix = fmtMod.sanitizeMetricName(alloc, p)? },
            .suffix => |s| .{ .suffix = fmtMod.sanitizeMetricName(alloc, s)? },
        };
    }

    pub fn eql(other: Matcher): bool {
        if (@intFromEnum(_) != @intFromEnum(other)) return false;
        return switch (_) {
            .full => |a| std.mem.eql(u8, a, other.full),
            .prefix => |a| std.mem.eql(u8, a, other.prefix),
            .suffix => |a| std.mem.eql(u8, a, other.suffix),
        };
    }
};

/// Structured set of labels associated with a metric series.
pub struct LabelSet {
    pub labels: std.ArrayList(OwnedLabel),
    alloc: std.mem.Allocator,

    pub static fn empty(alloc: std.mem.Allocator): LabelSet {
        return LabelSet{ .labels = .empty, .alloc = alloc };
    }

    /// Merge `global_labels` with `key.labels` (key labels override global labels with the same key).
    pub static fn fromKeyAndGlobal(
        alloc: std.mem.Allocator,
        key: Key,
        global_labels: []const OwnedLabel,
    ): !LabelSet {
        let set = LabelSet.empty(alloc);
        errdefer set.deinit();
        for (gl of global_labels) {
            set.upsert(gl.key, gl.value)?;
        }
        for (kl of key.labels) {
            set.upsert(kl.key, kl.value)?;
        }
        return set;
    }

    pub fn deinit(*_) {
        for (*l of _.labels.items) l.deinit(_.alloc);
        _.labels.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !LabelSet {
        let out = LabelSet.empty(alloc);
        errdefer out.deinit();
        for (l of _.labels.items) {
            out.labels.append(alloc, l.clone(alloc)?)?;
        }
        return out;
    }

    pub fn upsert(*_, k: []const u8, v: []const u8): !void {
        for (*l of _.labels.items) {
            if (std.mem.eql(u8, l.key, k)) {
                const nv = unsafe { _.alloc.dupe(u8, v) }?;
                unsafe { _.alloc.free(l.value); }
                l.value = nv;
                return;
            }
        }
        _.labels.append(_.alloc, OwnedLabel.init(_.alloc, k, v)?)?;
    }

    pub fn isEmpty(): bool {
        return _.labels.items.len == 0;
    }

    pub fn eql(other: *const LabelSet): bool {
        if (_.labels.items.len != other.labels.items.len) return false;
        let i: usize = 0;
        while (i < _.labels.items.len) {
            const a = _.labels.items[i];
            const b = other.labels.items[i];
            if (!std.mem.eql(u8, a.key, b.key) or !std.mem.eql(u8, a.value, b.value)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Canonical string key for deduplicating series by label set.
    pub fn canonicalKey(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (l of _.labels.items) {
            out.appendSlice(l.key)?;
            out.appendByte('\x00')?;
            out.appendSlice(l.value)?;
            out.appendByte('\x01')?;
        }
        return out.toOwnedSlice();
    }
}

/// Stored metric description + optional unit.
pub struct DescriptionEntry {
    pub name: []u8,
    pub description: []u8,
    pub unit: Unit? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.description); }
    }
}

// Client-side StatsD metric aggregator (`cadence::aggregator`).
// Accumulates counters, gauges, timers/histograms, and sets in memory and flushes
// compacted StatsD wire metrics to any `MetricSink` on demand.

const std = @import("std");
import { CadenceError, MetricType } from "./types.cp";
import { MetricValue, MetricFormatter, normalizePrefix } from "./builder.cp";
import { MetricSink } from "./sinks_core.cp";

/// Summary statistics for aggregated timing / histogram samples.
pub struct TimingSummary {
    pub count: u64,
    pub sum: f64,
    pub min: f64,
    pub max: f64,

    pub static fn init(first: f64): TimingSummary {
        return TimingSummary{
            .count = 1,
            .sum = first,
            .min = first,
            .max = first,
        };
    }

    pub fn observe(*_, val: f64) {
        _.count += 1;
        _.sum += val;
        if (val < _.min) _.min = val;
        if (val > _.max) _.max = val;
    }

    pub fn mean(): f64 {
        if (_.count == 0) return 0.0;
        return _.sum / @as(f64, @floatFromInt(_.count));
    }
}

struct CounterSlot {
    key: []u8,
    total: i64,
}

struct GaugeSlot {
    key: []u8,
    value: f64,
}

struct TimingSlot {
    key: []u8,
    summary: TimingSummary,
}

struct SetSlot {
    key: []u8,
    values: std.ArrayList(i64),

    fn contains(val: i64): bool {
        for (i of 0.._.values.items.len) {
            if (_.values.items[i] == val) return true;
        }
        return false;
    }

    fn insert(*_, alloc: std.mem.Allocator, val: i64): !void {
        if (!_.contains(val)) {
            try _.values.append(alloc, val);
        }
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        _.values.deinit(alloc);
    }
}

/// In-memory client-side StatsD aggregator that compacts high-frequency counters,
/// gauges, timers, and sets before flushing to a `MetricSink`.
pub struct MetricAggregator {
    allocator: std.mem.Allocator,
    prefix: []u8,
    counters: std.ArrayList(CounterSlot),
    gauges: std.ArrayList(GaugeSlot),
    timings: std.ArrayList(TimingSlot),
    sets: std.ArrayList(SetSlot),
    flushes: u64,

    pub static fn init(alloc: std.mem.Allocator, prefix: []const u8): !MetricAggregator {
        const norm = try normalizePrefix(alloc, prefix);
        return MetricAggregator{
            .allocator = alloc,
            .prefix = norm,
            .counters = .empty,
            .gauges = .empty,
            .timings = .empty,
            .sets = .empty,
            .flushes = 0,
        };
    }

    /// Accumulates a signed counter delta under `key`.
    pub fn count(*_, key: []const u8, delta: i64): !void {
        for (i of 0.._.counters.items.len) {
            if (std.mem.eql(u8, _.counters.items[i].key, key)) {
                _.counters.items[i].total += delta;
                return;
            }
        }
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(dup); } }
        try _.counters.append(_.allocator, CounterSlot{ .key = dup, .total = delta });
    }

    /// Increments counter `key` by 1.
    pub fn incr(*_, key: []const u8): !void {
        return _.count(key, 1);
    }

    /// Records the latest gauge value for `key` (last-write-wins).
    pub fn gauge(*_, key: []const u8, value: f64): !void {
        for (i of 0.._.gauges.items.len) {
            if (std.mem.eql(u8, _.gauges.items[i].key, key)) {
                _.gauges.items[i].value = value;
                return;
            }
        }
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(dup); } }
        try _.gauges.append(_.allocator, GaugeSlot{ .key = dup, .value = value });
    }

    /// Records a timing observation (in milliseconds) under `key`.
    pub fn timing(*_, key: []const u8, ms: f64): !void {
        for (i of 0.._.timings.items.len) {
            if (std.mem.eql(u8, _.timings.items[i].key, key)) {
                _.timings.items[i].summary.observe(ms);
                return;
            }
        }
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(dup); } }
        try _.timings.append(_.allocator, TimingSlot{
            .key = dup,
            .summary = TimingSummary.init(ms),
        });
    }

    /// Records a unique integer member in set `key`.
    pub fn set(*_, key: []const u8, member: i64): !void {
        for (i of 0.._.sets.items.len) {
            if (std.mem.eql(u8, _.sets.items[i].key, key)) {
                try _.sets.items[i].insert(_.allocator, member);
                return;
            }
        }
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(dup); } }
        let slot = SetSlot{ .key = dup, .values = .empty };
        errdefer slot.values.deinit(_.allocator);
        try slot.insert(_.allocator, member);
        try _.sets.append(_.allocator, slot);
    }

    /// Looks up the current accumulated counter value for `key`.
    pub fn getCounter(key: []const u8): i64? {
        for (i of 0.._.counters.items.len) {
            if (std.mem.eql(u8, _.counters.items[i].key, key)) {
                return _.counters.items[i].total;
            }
        }
        return null;
    }

    /// Looks up the current gauge value for `key`.
    pub fn getGauge(key: []const u8): f64? {
        for (i of 0.._.gauges.items.len) {
            if (std.mem.eql(u8, _.gauges.items[i].key, key)) {
                return _.gauges.items[i].value;
            }
        }
        return null;
    }

    /// Looks up the current timing summary for `key`.
    pub fn getTiming(key: []const u8): TimingSummary? {
        for (i of 0.._.timings.items.len) {
            if (std.mem.eql(u8, _.timings.items[i].key, key)) {
                return _.timings.items[i].summary;
            }
        }
        return null;
    }

    /// Looks up the current unique cardinality of set `key`.
    pub fn getSetCardinality(key: []const u8): usize? {
        for (i of 0.._.sets.items.len) {
            if (std.mem.eql(u8, _.sets.items[i].key, key)) {
                return _.sets.items[i].values.items.len;
            }
        }
        return null;
    }

    /// Emits all aggregated metrics to `sink`, clears internal state, and flushes `sink`.
    /// Returns the number of individual metric lines emitted.
    pub fn flushTo(*_, sink: MetricSink): CadenceError!usize {
        let emitted: usize = 0;

        for (i of 0.._.counters.items.len) {
            const slot = _.counters.items[i];
            let fmt = MetricFormatter.counter(_.allocator, _.prefix, slot.key, MetricValue{ .signed = slot.total });
            defer fmt.deinit();
            const wire = fmt.format() catch return CadenceError.OutOfMemory;
            defer { unsafe { _.allocator.free(wire); } }
            * = try sink.emit(wire);
            emitted += 1;
        }

        for (i of 0.._.gauges.items.len) {
            const slot = _.gauges.items[i];
            let fmt = MetricFormatter.gauge(_.allocator, _.prefix, slot.key, MetricValue{ .float_val = slot.value });
            defer fmt.deinit();
            const wire = fmt.format() catch return CadenceError.OutOfMemory;
            defer { unsafe { _.allocator.free(wire); } }
            * = try sink.emit(wire);
            emitted += 1;
        }

        for (i of 0.._.timings.items.len) {
            const slot = _.timings.items[i];
            let fmt = MetricFormatter.timer(_.allocator, _.prefix, slot.key, MetricValue{ .float_val = slot.summary.mean() });
            defer fmt.deinit();
            const wire = fmt.format() catch return CadenceError.OutOfMemory;
            defer { unsafe { _.allocator.free(wire); } }
            * = try sink.emit(wire);
            emitted += 1;
        }

        for (i of 0.._.sets.items.len) {
            const slot = _.sets.items[i];
            for (j of 0..slot.values.items.len) {
                let fmt = MetricFormatter.set(_.allocator, _.prefix, slot.key, MetricValue{ .signed = slot.values.items[j] });
                defer fmt.deinit();
                const wire = fmt.format() catch return CadenceError.OutOfMemory;
                defer { unsafe { _.allocator.free(wire); } }
                * = try sink.emit(wire);
                emitted += 1;
            }
        }

        try sink.flush();
        _.clear();
        _.flushes += 1;
        return emitted;
    }

    /// Returns total number of completed flushes.
    pub fn flushCount(): u64 {
        return _.flushes;
    }

    /// Clears all buffered entries without emitting.
    pub fn clear(*_) {
        for (i of 0.._.counters.items.len) unsafe { _.allocator.free(_.counters.items[i].key); }
        _.counters.clearRetainingCapacity();

        for (i of 0.._.gauges.items.len) unsafe { _.allocator.free(_.gauges.items[i].key); }
        _.gauges.clearRetainingCapacity();

        for (i of 0.._.timings.items.len) unsafe { _.allocator.free(_.timings.items[i].key); }
        _.timings.clearRetainingCapacity();

        for (i of 0.._.sets.items.len) _.sets.items[i].deinit(_.allocator);
        _.sets.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.clear();
        _.counters.deinit(_.allocator);
        _.gauges.deinit(_.allocator);
        _.timings.deinit(_.allocator);
        _.sets.deinit(_.allocator);
        unsafe { _.allocator.free(_.prefix); }
    }
}

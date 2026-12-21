// OpenMetrics Exemplar, Info, StateSet, and Summary metrics.
// Mirrors `src/metrics/exemplar.rs` and `src/metrics/info.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { LabelPair, LabelSet, PrometheusError, Timestamp } from "./types.cp";

/// An OpenMetrics exemplar attached to a counter or histogram bucket
/// (mirrors `metrics::exemplar::Exemplar`).
pub struct Exemplar {
    pub labels: LabelSet,
    pub value: f64,
    pub timestamp: Timestamp?,

    /// Construct a new `Exemplar` copying `labels`.
    pub static fn init(
        alloc: std.mem.Allocator,
        labels: []const LabelPair,
        value: f64,
        timestamp: Timestamp?,
    ): Exemplar ! PrometheusError {
        const set = try LabelSet.fromSlice(alloc, labels);
        return Exemplar {
            labels: set,
            value: value,
            timestamp: timestamp,
        };
    }

    /// Deep-copy this `Exemplar`.
    pub fn clone(alloc: std.mem.Allocator): Exemplar ! PrometheusError {
        const set = try _.labels.clone(alloc);
        return Exemplar {
            labels: set,
            value: _.value,
            timestamp: _.timestamp,
        };
    }

    /// Release memory owned by the exemplar's label set.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.labels.deinit(alloc);
    }
}

/// An OpenMetrics `Info` metric carrying static key-value metadata labels
/// (always emits sample value `1` with suffix `_info`; mirrors `metrics::info::Info`).
pub struct Info {
    pub label_set: LabelSet,

    /// Construct an `Info` metric from a slice of `LabelPair`s.
    pub static fn init(
        alloc: std.mem.Allocator,
        labels: []const LabelPair,
    ): Info ! PrometheusError {
        const set = try LabelSet.fromSlice(alloc, labels);
        return Info { label_set: set };
    }

    /// Release all label memory owned by this `Info` metric.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.label_set.deinit(alloc);
    }

    /// Add an additional label to this `Info` metric.
    pub fn addLabel(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        value: []const u8,
    ): void ! PrometheusError {
        try _.label_set.add(alloc, name, value);
    }

    /// Return the number of metadata labels.
    pub fn len(): usize {
        return _.label_set.len();
    }
}

/// A single named boolean state inside an OpenMetrics `StateSet` metric.
pub struct StateEntry {
    pub name: []u8,
    pub enabled: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = _.name[0..0];
        }
    }
}

/// OpenMetrics `StateSet` metric representing a set of named boolean states.
pub struct StateSet {
    pub states: std.ArrayList(StateEntry),

    pub static fn init(): StateSet {
        return StateSet { states: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.states.items.len) {
            _.states.items[i].deinit(alloc);
        }
        _.states.deinit(alloc);
    }

    /// Register or update a state name to `enabled`.
    pub fn setState(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        enabled: bool,
    ): void ! PrometheusError {
        for (i of 0.._.states.items.len) {
            if (std.mem.eql(u8, _.states.items[i].name, name)) {
                _.states.items[i].enabled = enabled;
                return;
            }
        }
        const dup = unsafe { alloc.dupe(u8, name) } catch return PrometheusError.OutOfMemory;
        _.states.append(alloc, StateEntry {
            name: dup,
            enabled: enabled,
        }) catch {
            unsafe { alloc.free(dup); }
            return PrometheusError.OutOfMemory;
        };
    }

    /// Query whether a named state is currently active.
    pub fn isEnabled(name: []const u8): bool {
        for (i of 0.._.states.items.len) {
            if (std.mem.eql(u8, _.states.items[i].name, name)) {
                return _.states.items[i].enabled;
            }
        }
        return false;
    }

    /// Return the number of states in this `StateSet`.
    pub fn len(): usize {
        return _.states.items.len;
    }
}

/// A single quantile pair `(quantile, value)` for a `Summary` metric.
pub struct Quantile {
    pub quantile: f64,
    pub value: f64,
}

/// Lightweight Prometheus `Summary` metric tracking observations, sum, count, and quantiles.
pub struct Summary {
    pub sum: f64,
    pub count: u64,
    pub quantiles: std.ArrayList(Quantile),
    samples: std.ArrayList(f64),
    max_samples: usize,
    created: Timestamp?,

    pub static fn init(alloc: std.mem.Allocator, targets: []const f64): Summary ! PrometheusError {
        let qs = ManagedVec<Quantile>.init(alloc);
        for (i of 0..targets.len) {
            qs.push(Quantile { quantile: targets[i], value: 0.0 }) catch {
                return PrometheusError.OutOfMemory;
            };
        }
        return Summary {
            sum: 0.0,
            count: 0,
            quantiles: qs,
            samples: .empty,
            max_samples: 1024,
            created: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.quantiles.deinit(alloc);
        _.samples.deinit(alloc);
    }

    /// Record an observation `v` and update sum, count, and quantile estimates.
    pub fn observe(*_, alloc: std.mem.Allocator, v: f64): void ! PrometheusError {
        _.sum += v;
        _.count += 1;
        if (_.samples.items.len < _.max_samples) {
            _.samples.append(alloc, v) catch return PrometheusError.OutOfMemory;
        } else {
            const slot: usize = @intCast((_.count - 1) % @as(u64, _.max_samples));
            _.samples.items[slot] = v;
        }
        try _.recomputeQuantiles(alloc);
    }

    fn recomputeQuantiles(*_, alloc: std.mem.Allocator): void ! PrometheusError {
        if (_.samples.items.len == 0 || _.quantiles.items.len == 0) {
            return;
        }
        const sorted = unsafe { alloc.dupe(f64, _.samples.items) } catch return PrometheusError.OutOfMemory;
        defer { unsafe { alloc.free(sorted); } }
        std.mem.sort(f64, sorted, {}, std.sort.asc(f64));

        for (i of 0.._.quantiles.items.len) {
            const q = _.quantiles.items[i].quantile;
            const clamped = if (q < 0.0) 0.0 else if (q > 1.0) 1.0 else q;
            const rank_f = clamped * @as(f64, @floatFromInt(sorted.len - 1));
            const idx: usize = @intFromFloat(@round(rank_f));
            _.quantiles.items[i].value = sorted[idx];
        }
    }

    pub fn createdTimestamp(): Timestamp? {
        return _.created;
    }
}

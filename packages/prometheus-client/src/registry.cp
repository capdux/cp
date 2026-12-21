// Prometheus / OpenMetrics Registry with hierarchical prefixes and constant labels.
// Mirrors `src/registry.rs` and `src/collector.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { Counter, CounterWithExemplar, FloatCounter } from "./counter.cp";
import { Info, StateSet, Summary } from "./exemplar.cp";
import {
    CounterFamily,
    FloatCounterFamily,
    FloatGaugeFamily,
    GaugeFamily,
    HistogramFamily,
} from "./family.cp";
import { FloatGauge, Gauge, UnsignedGauge } from "./gauge.cp";
import { Histogram, NativeHistogram } from "./histogram.cp";
import {
    Descriptor,
    LabelPair,
    LabelSet,
    MetricType,
    PrometheusError,
    Unit,
} from "./types.cp";

/// Tagged union referencing any registered metric or metric family in a `Registry`.
pub const MetricRef = union(enum) {
    counter: *const Counter,
    float_counter: *const FloatCounter,
    counter_with_exemplar: *const CounterWithExemplar,
    gauge: *const Gauge,
    float_gauge: *const FloatGauge,
    unsigned_gauge: *const UnsignedGauge,
    histogram: *const Histogram,
    native_histogram: *const NativeHistogram,
    info: *const Info,
    state_set: *const StateSet,
    summary: *const Summary,
    counter_family: *const CounterFamily,
    float_counter_family: *const FloatCounterFamily,
    gauge_family: *const GaugeFamily,
    float_gauge_family: *const FloatGaugeFamily,
    histogram_family: *const HistogramFamily,

    /// Return the OpenMetrics `MetricType` corresponding to this metric reference.
    pub fn metricType(): MetricType {
        return switch (_) {
            .counter, .float_counter, .counter_with_exemplar, .counter_family, .float_counter_family => .Counter,
            .gauge, .float_gauge, .unsigned_gauge, .gauge_family, .float_gauge_family => .Gauge,
            .histogram, .native_histogram, .histogram_family => .Histogram,
            .info => .Info,
            .state_set => .StateSet,
            .summary => .Summary,
        };
    }
};

/// A single registered metric entry pairing its `Descriptor` and `MetricRef`.
pub struct RegisteredMetric {
    pub descriptor: Descriptor,
    pub metric: MetricRef,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.descriptor.deinit(alloc);
    }
}

/// Hierarchical Prometheus / OpenMetrics `Registry` supporting metric registration,
/// optional units, sub-registries with name prefixes, and constant label scopes.
/// Mirrors `registry::Registry`.
pub struct Registry {
    alloc: std.mem.Allocator,
    prefix: ([]u8)?,
    const_labels: LabelSet,
    pub metrics: std.ArrayList(RegisteredMetric),
    pub sub_registries: std.ArrayList(*Registry),

    /// Create a new root `Registry` with no prefix and no constant labels.
    pub static fn init(alloc: std.mem.Allocator): Registry {
        return Registry {
            alloc: alloc,
            prefix: null,
            const_labels: LabelSet.init(),
            metrics: .empty,
            sub_registries: .empty,
        };
    }

    /// Create a `Registry` with a metric name `prefix` (joined with `_`).
    pub static fn initWithPrefix(
        alloc: std.mem.Allocator,
        prefix: []const u8,
    ): Registry ! PrometheusError {
        const pref = unsafe { alloc.dupe(u8, prefix) } catch return PrometheusError.OutOfMemory;
        return Registry {
            alloc: alloc,
            prefix: pref,
            const_labels: LabelSet.init(),
            metrics: .empty,
            sub_registries: .empty,
        };
    }

    /// Create a `Registry` with constant `labels` attached to all metrics in this scope.
    pub static fn initWithLabels(
        alloc: std.mem.Allocator,
        labels: []const LabelPair,
    ): Registry ! PrometheusError {
        const lset = try LabelSet.fromSlice(alloc, labels);
        return Registry {
            alloc: alloc,
            prefix: null,
            const_labels: lset,
            metrics: .empty,
            sub_registries: .empty,
        };
    }

    /// Create a `Registry` with both a `prefix` and constant `labels`.
    pub static fn initWithPrefixAndLabels(
        alloc: std.mem.Allocator,
        prefix: []const u8,
        labels: []const LabelPair,
    ): Registry ! PrometheusError {
        const pref = unsafe { alloc.dupe(u8, prefix) } catch return PrometheusError.OutOfMemory;
        errdefer { unsafe { alloc.free(pref); } }
        const lset = try LabelSet.fromSlice(alloc, labels);
        return Registry {
            alloc: alloc,
            prefix: pref,
            const_labels: lset,
            metrics: .empty,
            sub_registries: .empty,
        };
    }

    /// Release all descriptors, labels, and owned sub-registries.
    pub fn deinit(*_) {
        if (p := _.prefix) {
            unsafe { _.alloc.free(p); }
            _.prefix = null;
        }
        _.const_labels.deinit(_.alloc);
        for (i of 0.._.metrics.items.len) {
            _.metrics.items[i].deinit(_.alloc);
        }
        _.metrics.deinit(_.alloc);
        for (i of 0.._.sub_registries.items.len) {
            _.sub_registries.items[i].*.deinit();
            unsafe { _.alloc.destroy(_.sub_registries.items[i]); }
        }
        _.sub_registries.deinit(_.alloc);
    }

    /// Build the full metric name applying this registry's prefix and optional unit suffix.
    fn buildFullName(
        *_,
        name: []const u8,
        unit: Unit?,
    ): ([]u8) ! PrometheusError {
        let out = OwnedBytes.init(_.alloc);

        if (pref := _.prefix) {
            if (pref.len > 0) {
                out.appendSlice(pref) catch return PrometheusError.OutOfMemory;
                out.appendByte('_') catch return PrometheusError.OutOfMemory;
            }
        }
        out.appendSlice(name) catch return PrometheusError.OutOfMemory;

        if (u := unit) {
            const u_str = u.asStr();
            if (u_str.len > 0) {
                // Only append `_<unit>` if not already ending with it
                const suffix = std.fmt.allocPrint(_.alloc, "_{s}", .{ u_str }) catch return PrometheusError.OutOfMemory;
                defer { unsafe { _.alloc.free(suffix); } }
                if (!std.mem.endsWith(u8, out.items, suffix)) {
                    out.appendSlice(suffix) catch return PrometheusError.OutOfMemory;
                }
            }
        }

        return out.toOwnedSlice() catch PrometheusError.OutOfMemory;
    }

    /// Register a metric with `name`, `help`, and optional `unit`.
    pub fn registerWithUnit(
        *_,
        name: []const u8,
        help: []const u8,
        unit: Unit?,
        metric: MetricRef,
    ): void ! PrometheusError {
        if (name.len == 0) {
            return PrometheusError.InvalidMetricName;
        }
        const full_name = try _.buildFullName(name, unit);
        defer { unsafe { _.alloc.free(full_name); } }

        // Build borrowed label slice from const_labels
        let pairs = ManagedVec<LabelPair>.init(_.alloc);
        for (i of 0.._.const_labels.pairs.items.len) {
            pairs.push(_.const_labels.pairs.items[i].asPair()) catch {
                return PrometheusError.OutOfMemory;
            };
        }

        let desc = try Descriptor.init(_.alloc, full_name, help, unit, pairs.items);
        errdefer desc.deinit(_.alloc);

        _.metrics.append(_.alloc, RegisteredMetric {
            descriptor: desc,
            metric: metric,
        }) catch return PrometheusError.OutOfMemory;
    }

    /// Register a metric with `name` and `help` (no unit).
    pub fn register(
        *_,
        name: []const u8,
        help: []const u8,
        metric: MetricRef,
    ): void ! PrometheusError {
        try _.registerWithUnit(name, help, null, metric);
    }

    /// Convenience typed registration helpers.
    pub fn registerCounter(*_, name: []const u8, help: []const u8, c: *const Counter): void ! PrometheusError {
        try _.register(name, help, MetricRef { .counter = c });
    }

    pub fn registerFloatCounter(*_, name: []const u8, help: []const u8, c: *const FloatCounter): void ! PrometheusError {
        try _.register(name, help, MetricRef { .float_counter = c });
    }

    pub fn registerGauge(*_, name: []const u8, help: []const u8, g: *const Gauge): void ! PrometheusError {
        try _.register(name, help, MetricRef { .gauge = g });
    }

    pub fn registerFloatGauge(*_, name: []const u8, help: []const u8, g: *const FloatGauge): void ! PrometheusError {
        try _.register(name, help, MetricRef { .float_gauge = g });
    }

    pub fn registerHistogram(*_, name: []const u8, help: []const u8, h: *const Histogram): void ! PrometheusError {
        try _.register(name, help, MetricRef { .histogram = h });
    }

    pub fn registerNativeHistogram(*_, name: []const u8, help: []const u8, h: *const NativeHistogram): void ! PrometheusError {
        try _.register(name, help, MetricRef { .native_histogram = h });
    }

    pub fn registerInfo(*_, name: []const u8, help: []const u8, info: *const Info): void ! PrometheusError {
        try _.register(name, help, MetricRef { .info = info });
    }

    pub fn registerStateSet(*_, name: []const u8, help: []const u8, ss: *const StateSet): void ! PrometheusError {
        try _.register(name, help, MetricRef { .state_set = ss });
    }

    pub fn registerSummary(*_, name: []const u8, help: []const u8, s: *const Summary): void ! PrometheusError {
        try _.register(name, help, MetricRef { .summary = s });
    }

    pub fn registerCounterFamily(*_, name: []const u8, help: []const u8, f: *const CounterFamily): void ! PrometheusError {
        try _.register(name, help, MetricRef { .counter_family = f });
    }

    pub fn registerGaugeFamily(*_, name: []const u8, help: []const u8, f: *const GaugeFamily): void ! PrometheusError {
        try _.register(name, help, MetricRef { .gauge_family = f });
    }

    pub fn registerHistogramFamily(*_, name: []const u8, help: []const u8, f: *const HistogramFamily): void ! PrometheusError {
        try _.register(name, help, MetricRef { .histogram_family = f });
    }

    /// Create and attach a child sub-registry with an additional name `sub_prefix`.
    /// Inherits this registry's prefix and constant labels.
    pub fn subRegistryWithPrefix(
        *_,
        sub_prefix: []const u8,
    ): (*Registry) ! PrometheusError {
        const combined_prefix = if (parent_pref := _.prefix)
            (std.fmt.allocPrint(_.alloc, "{s}_{s}", .{ parent_pref, sub_prefix }) catch return PrometheusError.OutOfMemory)
        else
            (unsafe { _.alloc.dupe(u8, sub_prefix) } catch return PrometheusError.OutOfMemory);
        errdefer { unsafe { _.alloc.free(combined_prefix); } }

        let cloned_labels = try _.const_labels.clone(_.alloc);
        errdefer cloned_labels.deinit(_.alloc);

        let sub = unsafe { _.alloc.create(Registry) } catch return PrometheusError.OutOfMemory;
        sub.* = Registry {
            alloc: _.alloc,
            prefix: combined_prefix,
            const_labels: cloned_labels,
            metrics: .empty,
            sub_registries: .empty,
        };
        _.sub_registries.append(_.alloc, sub) catch {
            sub.*.deinit();
            unsafe { _.alloc.destroy(sub); }
            return PrometheusError.OutOfMemory;
        };
        return sub;
    }

    /// Create and attach a child sub-registry with one extra constant label `(name, value)`.
    pub fn subRegistryWithLabel(
        *_,
        label_name: []const u8,
        label_value: []const u8,
    ): (*Registry) ! PrometheusError {
        const pair: [1]LabelPair = [ LabelPair.init(label_name, label_value) ];
        return _.subRegistryWithLabels(&pair);
    }

    /// Create and attach a child sub-registry with extra constant `labels`.
    pub fn subRegistryWithLabels(
        *_,
        extra_labels: []const LabelPair,
    ): (*Registry) ! PrometheusError {
        let cloned_pref: ([]u8)? = null;
        if (p := _.prefix) {
            cloned_pref = unsafe { _.alloc.dupe(u8, p) } catch return PrometheusError.OutOfMemory;
        }
        errdefer {
            if (cp := cloned_pref) {
                unsafe { _.alloc.free(cp); }
            }
        }

        let cloned_labels = try _.const_labels.clone(_.alloc);
        errdefer cloned_labels.deinit(_.alloc);
        for (i of 0..extra_labels.len) {
            try cloned_labels.add(_.alloc, extra_labels[i].name, extra_labels[i].value);
        }

        let sub = unsafe { _.alloc.create(Registry) } catch return PrometheusError.OutOfMemory;
        sub.* = Registry {
            alloc: _.alloc,
            prefix: cloned_pref,
            const_labels: cloned_labels,
            metrics: .empty,
            sub_registries: .empty,
        };
        _.sub_registries.append(_.alloc, sub) catch {
            sub.*.deinit();
            unsafe { _.alloc.destroy(sub); }
            return PrometheusError.OutOfMemory;
        };
        return sub;
    }

    /// Return the total number of metrics registered in this registry and all sub-registries.
    pub fn metricCount(): usize {
        let total = _.metrics.items.len;
        for (i of 0.._.sub_registries.items.len) {
            total += _.sub_registries.items[i].*.metricCount();
        }
        return total;
    }

    /// Return this registry's prefix if set.
    pub fn getPrefix(): ([]const u8)? {
        if (p := _.prefix) {
            return p;
        }
        return null;
    }
}

// packages/metrics-exporter-prometheus/src/recorder.cp
// PrometheusRecorder & PrometheusHandle for recording metrics and rendering text/protobuf exposition.
const std = @import("std");
import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { Unit, Key, LabelSet, OwnedLabel, DescriptionEntry, MetricKindMask } from "./common.cp";
import { Distribution, DistributionBuilder, TimestampedSample, RollingSummary } from "./distribution.cp";
import { GenerationalRegistry } from "./registry.cp";
import fmtMod from "./formatting.cp";
import pbMod from "./protobuf.cp";

pub struct DistributionSeries {
    pub name: []u8,
    pub labels: LabelSet,
    pub canonical_key: []u8,
    pub dist: Distribution,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.labels.deinit();
        unsafe { alloc.free(_.canonical_key); }
        _.dist.deinit();
    }
}

/// Core Prometheus recorder storing counters, gauges, histograms/summaries/native histograms,
/// descriptions, global labels, and naming options.
pub struct PrometheusRecorder {
    alloc: std.mem.Allocator,
    pub registry: GenerationalRegistry,
    pub dist_builder: DistributionBuilder,
    dist_mutex: Mutex = .{},
    distributions: std.ArrayList(DistributionSeries),
    desc_mutex: Mutex = .{},
    descriptions: std.ArrayList(DescriptionEntry),
    pub global_labels: std.ArrayList(OwnedLabel),
    pub enable_unit_suffix: bool = false,
    pub counter_suffix: ([]const u8)? = null,

    pub static fn init(alloc: std.mem.Allocator): !PrometheusRecorder {
        return PrometheusRecorder{
            .alloc = alloc,
            .registry = GenerationalRegistry.init(alloc),
            .dist_builder = DistributionBuilder.init(alloc)?,
            .distributions = .empty,
            .descriptions = .empty,
            .global_labels = .empty,
        };
    }

    pub fn deinit(*_) {
        _.registry.deinit();
        _.dist_builder.deinit();
        for (*d of _.distributions.items) d.deinit(_.alloc);
        _.distributions.deinit(_.alloc);
        for (*desc of _.descriptions.items) desc.deinit(_.alloc);
        _.descriptions.deinit(_.alloc);
        for (*gl of _.global_labels.items) gl.deinit(_.alloc);
        _.global_labels.deinit(_.alloc);
    }

    pub fn addGlobalLabel(*_, key: []const u8, value: []const u8): !void {
        for (*gl of _.global_labels.items) {
            if (std.mem.eql(u8, gl.key, key)) {
                const nv = unsafe { _.alloc.dupe(u8, value) }?;
                unsafe { _.alloc.free(gl.value); }
                gl.value = nv;
                return;
            }
        }
        _.global_labels.append(_.alloc, OwnedLabel.init(_.alloc, key, value)?)?;
    }

    /// Describe a metric (counter, gauge, or histogram) with optional `Unit` and help text.
    pub fn describeMetric(*_, name: []const u8, unit: Unit?, description: []const u8): !void {
        _.desc_mutex.lock();
        defer _.desc_mutex.unlock();
        const sanitized = fmtMod.sanitizeMetricName(_.alloc, name)?;
        for (*e of _.descriptions.items) {
            if (std.mem.eql(u8, e.name, sanitized)) {
                unsafe { _.alloc.free(sanitized); }
                const nd = unsafe { _.alloc.dupe(u8, description) }?;
                unsafe { _.alloc.free(e.description); }
                e.description = nd;
                e.unit = unit;
                return;
            }
        }
        const dd = unsafe { _.alloc.dupe(u8, description) }?;
        errdefer { unsafe { _.alloc.free(dd); } }
        _.descriptions.append(_.alloc, DescriptionEntry{
            .name = sanitized,
            .description = dd,
            .unit = unit,
        })?;
    }

    pub fn describeCounter(*_, name: []const u8, unit: Unit?, description: []const u8): !void {
        _.describeMetric(name, unit, description)?;
    }

    pub fn describeGauge(*_, name: []const u8, unit: Unit?, description: []const u8): !void {
        _.describeMetric(name, unit, description)?;
    }

    pub fn describeHistogram(*_, name: []const u8, unit: Unit?, description: []const u8): !void {
        _.describeMetric(name, unit, description)?;
    }

    fn lookupDescription(*_, sanitized_name: []const u8): DescriptionEntry? {
        _.desc_mutex.lock();
        defer _.desc_mutex.unlock();
        for (e of _.descriptions.items) {
            if (std.mem.eql(u8, e.name, sanitized_name)) return e;
        }
        return null;
    }

    pub fn incrementCounter(*_, key: Key, delta: u64, now_ns: u64): !void {
        const name = fmtMod.sanitizeMetricName(_.alloc, key.name)?;
        defer { unsafe { _.alloc.free(name); } }
        let ls = LabelSet.fromKeyAndGlobal(_.alloc, key, _.global_labels.items)?;
        defer ls.deinit();
        _.registry.incrementCounter(name, &ls, delta, now_ns)?;
    }

    pub fn absoluteCounter(*_, key: Key, val: u64, now_ns: u64): !void {
        const name = fmtMod.sanitizeMetricName(_.alloc, key.name)?;
        defer { unsafe { _.alloc.free(name); } }
        let ls = LabelSet.fromKeyAndGlobal(_.alloc, key, _.global_labels.items)?;
        defer ls.deinit();
        _.registry.absoluteCounter(name, &ls, val, now_ns)?;
    }

    pub fn setGauge(*_, key: Key, val: f64, now_ns: u64): !void {
        const name = fmtMod.sanitizeMetricName(_.alloc, key.name)?;
        defer { unsafe { _.alloc.free(name); } }
        let ls = LabelSet.fromKeyAndGlobal(_.alloc, key, _.global_labels.items)?;
        defer ls.deinit();
        _.registry.setGauge(name, &ls, val, now_ns)?;
    }

    pub fn incrementGauge(*_, key: Key, delta: f64, now_ns: u64): !void {
        const name = fmtMod.sanitizeMetricName(_.alloc, key.name)?;
        defer { unsafe { _.alloc.free(name); } }
        let ls = LabelSet.fromKeyAndGlobal(_.alloc, key, _.global_labels.items)?;
        defer ls.deinit();
        _.registry.incrementGauge(name, &ls, delta, now_ns)?;
    }

    pub fn decrementGauge(*_, key: Key, delta: f64, now_ns: u64): !void {
        _.incrementGauge(key, -delta, now_ns)?;
    }

    pub fn recordHistogram(*_, key: Key, val: f64, now_ns: u64): !void {
        const name = fmtMod.sanitizeMetricName(_.alloc, key.name)?;
        defer { unsafe { _.alloc.free(name); } }
        let ls = LabelSet.fromKeyAndGlobal(_.alloc, key, _.global_labels.items)?;
        defer ls.deinit();
        _.registry.recordHistogram(name, &ls, val, now_ns)?;
    }

    /// Drain pending histogram samples into `_.distributions` and evict idle metrics.
    pub fn runUpkeep(*_, now_ns: u64): !void {
        _.drainHistograms()?;
        * = _.registry.evictIdle(now_ns);
    }

    fn drainHistograms(*_): !void {
        _.registry.lock();
        defer _.registry.unlock();
        _.dist_mutex.lock();
        defer _.dist_mutex.unlock();

        for (*he of _.registry.histograms.items) {
            if (he.pending_samples.items.len == 0) continue;
            let target_idx: usize? = null;
            let idx: usize = 0;
            while (idx < _.distributions.items.len) {
                if (std.mem.eql(u8, _.distributions.items[idx].canonical_key, he.canonical_key)) {
                    target_idx = idx;
                    break;
                }
                idx += 1;
            }
            if (ti := target_idx) {
                _.distributions.items[ti].dist.recordSamples(he.pending_samples.items)?;
            } else {
                const nd = unsafe { _.alloc.dupe(u8, he.name) }?;
                errdefer { unsafe { _.alloc.free(nd); } }
                let lc = he.labels.clone(_.alloc)?;
                errdefer lc.deinit();
                const ck = unsafe { _.alloc.dupe(u8, he.canonical_key) }?;
                errdefer { unsafe { _.alloc.free(ck); } }
                let dist = _.dist_builder.getDistribution(_.alloc, he.name)?;
                errdefer dist.deinit();
                dist.recordSamples(he.pending_samples.items)?;
                _.distributions.append(_.alloc, DistributionSeries{
                    .name = nd,
                    .labels = lc,
                    .canonical_key = ck,
                    .dist = dist,
                })?;
            }
            he.pending_samples.clearRetainingCapacity();
        }
    }

    /// Render all recorded metrics in Prometheus Text Exposition Format 0.0.4.
    pub fn render(*_, alloc: std.mem.Allocator): ![]u8 {
        _.drainHistograms()?;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        // 1. Counters
        {
            _.registry.lock();
            defer _.registry.unlock();
            let emitted_names: std.ArrayList([]const u8) = .empty;
            defer emitted_names.deinit(alloc);

            for (c of _.registry.counters.items) {
                if (!containsStr(emitted_names.items, c.name)) {
                    emitted_names.append(alloc, c.name)?;
                    const desc_opt = _.lookupDescription(c.name);
                    const unit_opt: Unit? = if (_.enable_unit_suffix) (if (d := desc_opt) d.unit else null) else null;
                    if (d := desc_opt) {
                        fmtMod.writeHelpLine(alloc, &out, c.name, unit_opt, _.counter_suffix, d.description)?;
                    }
                    fmtMod.writeTypeLine(alloc, &out, c.name, unit_opt, _.counter_suffix, "counter")?;
                    for (c2 of _.registry.counters.items) {
                        if (std.mem.eql(u8, c2.name, c.name)) {
                            fmtMod.writeMetricLineU64(alloc, &out, c2.name, _.counter_suffix, &c2.labels, null, null, c2.value, unit_opt)?;
                        }
                    }
                    out.append(alloc, '\n')?;
                }
            }
        }

        // 2. Gauges
        {
            _.registry.lock();
            defer _.registry.unlock();
            let emitted_names: std.ArrayList([]const u8) = .empty;
            defer emitted_names.deinit(alloc);

            for (g of _.registry.gauges.items) {
                if (!containsStr(emitted_names.items, g.name)) {
                    emitted_names.append(alloc, g.name)?;
                    const desc_opt = _.lookupDescription(g.name);
                    const unit_opt: Unit? = if (_.enable_unit_suffix) (if (d := desc_opt) d.unit else null) else null;
                    if (d := desc_opt) {
                        fmtMod.writeHelpLine(alloc, &out, g.name, unit_opt, null, d.description)?;
                    }
                    fmtMod.writeTypeLine(alloc, &out, g.name, unit_opt, null, "gauge")?;
                    for (g2 of _.registry.gauges.items) {
                        if (std.mem.eql(u8, g2.name, g.name)) {
                            fmtMod.writeMetricLineF64(alloc, &out, g2.name, null, &g2.labels, null, null, g2.value, unit_opt)?;
                        }
                    }
                    out.append(alloc, '\n')?;
                }
            }
        }

        // 3. Distributions (Histograms, Summaries, Native Histograms)
        {
            _.dist_mutex.lock();
            defer _.dist_mutex.unlock();
            let emitted_names: std.ArrayList([]const u8) = .empty;
            defer emitted_names.deinit(alloc);

            for (ds of _.distributions.items) {
                if (containsStr(emitted_names.items, ds.name)) continue;
                emitted_names.append(alloc, ds.name)?;
                const desc_opt = _.lookupDescription(ds.name);
                const unit_opt: Unit? = if (_.enable_unit_suffix) (if (d := desc_opt) d.unit else null) else null;
                const mtype: []const u8 = switch (ds.dist) {
                    .summary => "summary",
                    else => "histogram",
                };
                if (d := desc_opt) {
                    fmtMod.writeHelpLine(alloc, &out, ds.name, unit_opt, null, d.description)?;
                }
                fmtMod.writeTypeLine(alloc, &out, ds.name, unit_opt, null, mtype)?;

                for (ds2 of _.distributions.items) {
                    if (!std.mem.eql(u8, ds2.name, ds.name)) continue;
                    switch (ds2.dist) {
                        .histogram => |h| {
                            const buckets = h.buckets(alloc)?;
                            defer { unsafe { alloc.free(buckets); } }
                            for (b of buckets) {
                                const le_str = fmtMod.formatPrometheusFloat(alloc, b.upper_bound)?;
                                defer { unsafe { alloc.free(le_str); } }
                                fmtMod.writeMetricLineU64(alloc, &out, ds2.name, "bucket", &ds2.labels, "le", le_str, b.count, unit_opt)?;
                            }
                            fmtMod.writeMetricLineU64(alloc, &out, ds2.name, "bucket", &ds2.labels, "le", "+Inf", h.count(), unit_opt)?;
                            fmtMod.writeMetricLineF64(alloc, &out, ds2.name, "sum", &ds2.labels, null, null, h.sum(), unit_opt)?;
                            fmtMod.writeMetricLineU64(alloc, &out, ds2.name, "count", &ds2.labels, null, null, h.count(), unit_opt)?;
                        },
                        .summary => |s| {
                            const sorted = s.summary.snapshotSorted(alloc)?;
                            defer { unsafe { alloc.free(sorted); } }
                            for (q of s.quantiles) {
                                if (qv := RollingSummary.quantileFromSorted(sorted, q.value)) {
                                    fmtMod.writeMetricLineF64(alloc, &out, ds2.name, null, &ds2.labels, "quantile", q.label, qv, unit_opt)?;
                                }
                            }
                            fmtMod.writeMetricLineF64(alloc, &out, ds2.name, "sum", &ds2.labels, null, null, s.summary.sum(), unit_opt)?;
                            fmtMod.writeMetricLineU64(alloc, &out, ds2.name, "count", &ds2.labels, null, null, s.summary.count(), unit_opt)?;
                        },
                        .native_histogram => |nh| {
                            fmtMod.writeMetricLineF64(alloc, &out, ds2.name, "sum", &ds2.labels, null, null, nh.sum(), unit_opt)?;
                            fmtMod.writeMetricLineU64(alloc, &out, ds2.name, "count", &ds2.labels, null, null, nh.count(), unit_opt)?;
                        },
                    }
                }
                out.append(alloc, '\n')?;
            }
        }

        return out.toOwnedSlice(alloc);
    }

    /// Render all recorded metrics in length-delimited Prometheus Protobuf wire format.
    pub fn renderProtobuf(*_, alloc: std.mem.Allocator): ![]u8 {
        _.drainHistograms()?;
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        // 1. Counters
        {
            _.registry.lock();
            defer _.registry.unlock();
            let emitted: std.ArrayList([]const u8) = .empty;
            defer emitted.deinit(alloc);
            for (c of _.registry.counters.items) {
                if (containsStr(emitted.items, c.name)) continue;
                emitted.append(alloc, c.name)?;
                let metrics_enc: std.ArrayList([]u8) = .empty;
                defer {
                    for (m of metrics_enc.items) unsafe { alloc.free(m); }
                    metrics_enc.deinit(alloc);
                }
                for (c2 of _.registry.counters.items) {
                    if (std.mem.eql(u8, c2.name, c.name)) {
                        metrics_enc.append(alloc, pbMod.encodeCounterMetric(alloc, &c2.labels, c2.value)?)?;
                    }
                }
                let fam_name: std.ArrayList(u8) = .empty;
                defer fam_name.deinit(alloc);
                fmtMod.appendMetricName(alloc, &fam_name, c.name, null, _.counter_suffix)?;
                const help: ([]const u8)? = if (d := _.lookupDescription(c.name)) d.description else null;
                pbMod.writeMetricFamily(alloc, &out, fam_name.items, help, pbMod.PB_TYPE_COUNTER, metrics_enc.items)?;
            }
        }

        // 2. Gauges
        {
            _.registry.lock();
            defer _.registry.unlock();
            let emitted: std.ArrayList([]const u8) = .empty;
            defer emitted.deinit(alloc);
            for (g of _.registry.gauges.items) {
                if (containsStr(emitted.items, g.name)) continue;
                emitted.append(alloc, g.name)?;
                let metrics_enc: std.ArrayList([]u8) = .empty;
                defer {
                    for (m of metrics_enc.items) unsafe { alloc.free(m); }
                    metrics_enc.deinit(alloc);
                }
                for (g2 of _.registry.gauges.items) {
                    if (std.mem.eql(u8, g2.name, g.name)) {
                        metrics_enc.append(alloc, pbMod.encodeGaugeMetric(alloc, &g2.labels, g2.value)?)?;
                    }
                }
                const help: ([]const u8)? = if (d := _.lookupDescription(g.name)) d.description else null;
                pbMod.writeMetricFamily(alloc, &out, g.name, help, pbMod.PB_TYPE_GAUGE, metrics_enc.items)?;
            }
        }

        // 3. Distributions
        {
            _.dist_mutex.lock();
            defer _.dist_mutex.unlock();
            let emitted: std.ArrayList([]const u8) = .empty;
            defer emitted.deinit(alloc);
            for (ds of _.distributions.items) {
                if (containsStr(emitted.items, ds.name)) continue;
                emitted.append(alloc, ds.name)?;
                let metrics_enc: std.ArrayList([]u8) = .empty;
                defer {
                    for (m of metrics_enc.items) unsafe { alloc.free(m); }
                    metrics_enc.deinit(alloc);
                }
                const pb_type: u64 = switch (ds.dist) {
                    .summary => pbMod.PB_TYPE_SUMMARY,
                    else => pbMod.PB_TYPE_HISTOGRAM,
                };
                for (ds2 of _.distributions.items) {
                    if (std.mem.eql(u8, ds2.name, ds.name)) {
                        metrics_enc.append(alloc, pbMod.encodeDistributionMetric(alloc, &ds2.labels, &ds2.dist)?)?;
                    }
                }
                const help: ([]const u8)? = if (d := _.lookupDescription(ds.name)) d.description else null;
                pbMod.writeMetricFamily(alloc, &out, ds.name, help, pb_type, metrics_enc.items)?;
            }
        }

        return out.toOwnedSlice(alloc);
    }

    pub fn handle(*_): PrometheusHandle {
        return PrometheusHandle{ .recorder = _ };
    }
}

/// Lightweight handle to a `PrometheusRecorder` for triggering scrapes & upkeep.
pub struct PrometheusHandle {
    recorder: *PrometheusRecorder,

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        return _.recorder.render(alloc);
    }

    pub fn renderProtobuf(alloc: std.mem.Allocator): ![]u8 {
        return _.recorder.renderProtobuf(alloc);
    }

    pub fn runUpkeep(now_ns: u64): !void {
        _.recorder.runUpkeep(now_ns)?;
    }
}

fn containsStr(list: []const []const u8, needle: []const u8): bool {
    for (s of list) {
        if (std.mem.eql(u8, s, needle)) return true;
    }
    return false;
}

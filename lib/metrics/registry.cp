// Source: cp/lib/metrics/registry.cp (Prometheus Text Exposition 0.0.4 & JSON Registry)
// Pure CP observability metrics registry with Prometheus 0.0.4 text exposition and JSON snapshot export.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    MetricsError,
    MetricLabel,
    MetricNameValidator,
    Counter,
    Gauge,
} from "./primitives.cp";
import {
    HistogramState,
    MetricsHistogram,
} from "./histogram.cp";

/// Discriminant for registered metric kinds.
pub enum MetricKind: u8 {
    Counter = 0,
    Gauge = 1,
    Histogram = 2,
}

struct OwnedLabel {
    key: []u8 = [],
    value: []u8 = [],
}

struct MetricEntry {
    kind: MetricKind = MetricKind.Counter,
    name: []u8 = [],
    help: []u8 = [],
    labels: []OwnedLabel = [],
    counter_ptr: (*std.atomic.Value(u64)!)? = null,
    gauge_ptr: (*std.atomic.Value(u64)!)? = null,
    hist_ptr: (*HistogramState!)? = null,
}

fn freeOwnedLabels(alloc: std.mem.Allocator, labels: []OwnedLabel) {
    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        unsafe {
            alloc.free(labels[i].key);
            alloc.free(labels[i].value);
        }
    }
    if (labels.len > 0) {
        unsafe {
            alloc.free(labels);
        }
    }
}

fn dupeLabels(alloc: std.mem.Allocator, labels: []const MetricLabel): ([]OwnedLabel) ! MetricsError {
    if (labels.len == 0) return [];
    let out = unsafe { alloc.alloc(OwnedLabel, labels.len) } catch return MetricsError.OutOfMemory;
    let initialized: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < initialized) : (k += 1) {
            unsafe {
                alloc.free(out[k].key);
                alloc.free(out[k].value);
            }
        }
        unsafe {
            alloc.free(out);
        }
    }

    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        const k_dup = unsafe { alloc.dupe(u8, labels[i].key) } catch return MetricsError.OutOfMemory;
        const v_dup = unsafe { alloc.dupe(u8, labels[i].value) } catch {
            unsafe { alloc.free(k_dup); }
            return MetricsError.OutOfMemory;
        };
        out[i] = OwnedLabel{
            key: k_dup,
            value: v_dup,
        };
        initialized += 1;
    }
    return out;
}

fn labelsMatchOrderInsensitive(owned: []const OwnedLabel, given: []const MetricLabel): bool {
    if (owned.len != given.len) return false;
    let i: usize = 0;
    while (i < owned.len) : (i += 1) {
        let found = false;
        let j: usize = 0;
        while (j < given.len) : (j += 1) {
            if (std.mem.eql(u8, owned[i].key, given[j].key) &&
                std.mem.eql(u8, owned[i].value, given[j].value))
            {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

fn appendPrometheusHelpEscaped(out: *OwnedBytes, text: []const u8): void ! MetricsError {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const ch = text[i];
        if (ch == '\\') {
            out.appendSlice("\\\\") catch return MetricsError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return MetricsError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return MetricsError.OutOfMemory;
        }
    }
}

fn appendPrometheusLabelValEscaped(out: *OwnedBytes, text: []const u8): void ! MetricsError {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const ch = text[i];
        if (ch == '\\') {
            out.appendSlice("\\\\") catch return MetricsError.OutOfMemory;
        } else if (ch == '"') {
            out.appendSlice("\\\"") catch return MetricsError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return MetricsError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return MetricsError.OutOfMemory;
        }
    }
}

fn appendJsonStringEscaped(out: *OwnedBytes, text: []const u8): void ! MetricsError {
    out.appendByte('"') catch return MetricsError.OutOfMemory;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const ch = text[i];
        if (ch == '"') {
            out.appendSlice("\\\"") catch return MetricsError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return MetricsError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return MetricsError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return MetricsError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return MetricsError.OutOfMemory;
        } else if (ch < 0x20) {
            let hex_buf: [6]u8 = undefined;
            const s = std.fmt.bufPrint(&hex_buf, "\\u{x:0>4}", .{ch}) catch return MetricsError.OutOfMemory;
            out.appendSlice(s) catch return MetricsError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return MetricsError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return MetricsError.OutOfMemory;
}

fn appendPromFloat(out: *OwnedBytes, val: f64): void ! MetricsError {
    if (std.math.isNan(val)) {
        out.appendSlice("NaN") catch return MetricsError.OutOfMemory;
    } else if (std.math.isPositiveInf(val)) {
        out.appendSlice("+Inf") catch return MetricsError.OutOfMemory;
    } else if (std.math.isNegativeInf(val)) {
        out.appendSlice("-Inf") catch return MetricsError.OutOfMemory;
    } else {
        let buf: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return MetricsError.OutOfMemory;
        out.appendSlice(s) catch return MetricsError.OutOfMemory;
    }
}

fn appendJsonFloat(out: *OwnedBytes, val: f64): void ! MetricsError {
    if (std.math.isNan(val)) {
        out.appendSlice("\"NaN\"") catch return MetricsError.OutOfMemory;
    } else if (std.math.isPositiveInf(val)) {
        out.appendSlice("\"+Inf\"") catch return MetricsError.OutOfMemory;
    } else if (std.math.isNegativeInf(val)) {
        out.appendSlice("\"-Inf\"") catch return MetricsError.OutOfMemory;
    } else {
        let buf: [64]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return MetricsError.OutOfMemory;
        out.appendSlice(s) catch return MetricsError.OutOfMemory;
    }
}

fn appendPromU64(out: *OwnedBytes, val: u64): void ! MetricsError {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return MetricsError.OutOfMemory;
    out.appendSlice(s) catch return MetricsError.OutOfMemory;
}

fn appendPromLabelBlock(out: *OwnedBytes, labels: []const OwnedLabel): void ! MetricsError {
    if (labels.len > 0) {
        out.appendByte('{') catch return MetricsError.OutOfMemory;
        let i: usize = 0;
        while (i < labels.len) : (i += 1) {
            if (i > 0) {
                out.appendByte(',') catch return MetricsError.OutOfMemory;
            }
            out.appendSlice(labels[i].key) catch return MetricsError.OutOfMemory;
            out.appendSlice("=\"") catch return MetricsError.OutOfMemory;
            appendPrometheusLabelValEscaped(out, labels[i].value)?;
            out.appendByte('"') catch return MetricsError.OutOfMemory;
        }
        out.appendByte('}') catch return MetricsError.OutOfMemory;
    }
}

/// Thread-safe, ownership-safe registry for Counters, Gauges, and Histograms.
/// Supports Prometheus Text Exposition Format 0.0.4 and structured JSON snapshot export.
pub struct MetricsRegistry {
    allocator: std.mem.Allocator = undefined,
    entries: ManagedVec<MetricEntry> = undefined,

    /// Initializes an empty `MetricsRegistry`.
    pub static fn init(alloc: std.mem.Allocator): MetricsRegistry {
        return MetricsRegistry{
            allocator: alloc,
            entries: ManagedVec<MetricEntry>.init(alloc),
        };
    }

    /// Releases all registered metric names, help strings, labels, and backing states.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            unsafe {
                _.allocator.free(e.name);
                _.allocator.free(e.help);
            }
            freeOwnedLabels(_.allocator, e.labels);
            if (p := e.counter_ptr) {
                unsafe {
                    _.allocator.destroy(p);
                }
            }
            if (p := e.gauge_ptr) {
                unsafe {
                    _.allocator.destroy(p);
                }
            }
            if (p := e.hist_ptr) {
                unsafe {
                    p.deinit();
                    _.allocator.destroy(p);
                }
            }
        }
        _.entries.deinit();
    }

    /// Returns the number of registered metric time series.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    fn checkConflict(name: []const u8, kind: MetricKind, labels: []const MetricLabel): void ! MetricsError {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (std.mem.eql(u8, e.name, name)) {
                if (e.kind != kind) {
                    return MetricsError.DuplicateMetric;
                }
                if (labelsMatchOrderInsensitive(e.labels, labels)) {
                    return MetricsError.DuplicateMetric;
                }
            }
        }
    }

    /// Validates and registers a `Counter` metric series, returning an atomic `Counter` handle.
    pub fn registerCounter(*_, name: []const u8, help: []const u8, labels: []const MetricLabel): Counter ! MetricsError {
        MetricNameValidator.validateMetricName(name)?;
        MetricNameValidator.validateLabels(labels)?;
        _.checkConflict(name, MetricKind.Counter, labels)?;

        const name_owned = unsafe { _.allocator.dupe(u8, name) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(name_owned); }
        }

        const help_owned = unsafe { _.allocator.dupe(u8, help) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(help_owned); }
        }

        const labels_owned = dupeLabels(_.allocator, labels)?;
        errdefer freeOwnedLabels(_.allocator, labels_owned);

        let cell_ptr = unsafe { _.allocator.create(std.atomic.Value(u64)) } catch return MetricsError.OutOfMemory;
        unsafe {
            cell_ptr.* = std.atomic.Value(u64).init(0);
        }
        errdefer {
            unsafe { _.allocator.destroy(cell_ptr); }
        }

        _.entries.push(MetricEntry{
            kind: MetricKind.Counter,
            name: name_owned,
            help: help_owned,
            labels: labels_owned,
            counter_ptr: cell_ptr,
            gauge_ptr: null,
            hist_ptr: null,
        }) catch return MetricsError.OutOfMemory;

        return Counter.fromAtomicPtr(cell_ptr);
    }

    /// Validates and registers a `Gauge` metric series, returning an atomic `Gauge` handle.
    pub fn registerGauge(*_, name: []const u8, help: []const u8, labels: []const MetricLabel): Gauge ! MetricsError {
        MetricNameValidator.validateMetricName(name)?;
        MetricNameValidator.validateLabels(labels)?;
        _.checkConflict(name, MetricKind.Gauge, labels)?;

        const name_owned = unsafe { _.allocator.dupe(u8, name) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(name_owned); }
        }

        const help_owned = unsafe { _.allocator.dupe(u8, help) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(help_owned); }
        }

        const labels_owned = dupeLabels(_.allocator, labels)?;
        errdefer freeOwnedLabels(_.allocator, labels_owned);

        let cell_ptr = unsafe { _.allocator.create(std.atomic.Value(u64)) } catch return MetricsError.OutOfMemory;
        unsafe {
            cell_ptr.* = std.atomic.Value(u64).init(0);
        }
        errdefer {
            unsafe { _.allocator.destroy(cell_ptr); }
        }

        _.entries.push(MetricEntry{
            kind: MetricKind.Gauge,
            name: name_owned,
            help: help_owned,
            labels: labels_owned,
            counter_ptr: null,
            gauge_ptr: cell_ptr,
            hist_ptr: null,
        }) catch return MetricsError.OutOfMemory;

        return Gauge.fromAtomicPtr(cell_ptr);
    }

    /// Validates and registers a `MetricsHistogram` series.
    /// Rejects reserved `"le"` label key and invalid/non-monotonic bounds.
    /// When `bounds` is empty, `DEFAULT_HTTP_BUCKETS` is used.
    pub fn registerHistogram(
        *_,
        name: []const u8,
        help: []const u8,
        labels: []const MetricLabel,
        bounds: []const f64,
    ): MetricsHistogram ! MetricsError {
        MetricNameValidator.validateMetricName(name)?;
        MetricNameValidator.validateLabels(labels)?;
        let li: usize = 0;
        while (li < labels.len) : (li += 1) {
            if (std.mem.eql(u8, labels[li].key, "le")) {
                return MetricsError.InvalidLabelName;
            }
        }
        _.checkConflict(name, MetricKind.Histogram, labels)?;

        let state_val = HistogramState.init(_.allocator, bounds)?;
        errdefer state_val.deinit();

        let state_ptr = unsafe { _.allocator.create(HistogramState) } catch return MetricsError.OutOfMemory;
        unsafe {
            state_ptr.* = state_val;
        }
        errdefer {
            unsafe { _.allocator.destroy(state_ptr); }
        }

        const name_owned = unsafe { _.allocator.dupe(u8, name) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(name_owned); }
        }

        const help_owned = unsafe { _.allocator.dupe(u8, help) } catch return MetricsError.OutOfMemory;
        errdefer {
            unsafe { _.allocator.free(help_owned); }
        }

        const labels_owned = dupeLabels(_.allocator, labels)?;
        errdefer freeOwnedLabels(_.allocator, labels_owned);

        _.entries.push(MetricEntry{
            kind: MetricKind.Histogram,
            name: name_owned,
            help: help_owned,
            labels: labels_owned,
            counter_ptr: null,
            gauge_ptr: null,
            hist_ptr: state_ptr,
        }) catch return MetricsError.OutOfMemory;

        return MetricsHistogram.fromStatePtr(state_ptr);
    }

    static fn exportEntryPrometheus(out: *OwnedBytes, e: MetricEntry): void ! MetricsError {
        if (e.kind == MetricKind.Counter) {
            out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
            appendPromLabelBlock(out, e.labels)?;
            out.appendByte(' ') catch return MetricsError.OutOfMemory;
            let val: u64 = 0;
            if (p := e.counter_ptr) {
                unsafe {
                    val = p.load(.monotonic);
                }
            }
            appendPromU64(out, val)?;
            out.appendByte('\n') catch return MetricsError.OutOfMemory;
        } else if (e.kind == MetricKind.Gauge) {
            out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
            appendPromLabelBlock(out, e.labels)?;
            out.appendByte(' ') catch return MetricsError.OutOfMemory;
            let val: f64 = 0.0;
            if (p := e.gauge_ptr) {
                unsafe {
                    const bits = p.load(.acquire);
                    val = @as(f64, @bitCast(bits));
                }
            }
            appendPromFloat(out, val)?;
            out.appendByte('\n') catch return MetricsError.OutOfMemory;
        } else if (hp := e.hist_ptr) {
            unsafe {
                const h_bounds = hp.bounds();
                const h_counts = hp.bucketCounts();
                let b_idx: usize = 0;
                while (b_idx < h_bounds.len) : (b_idx += 1) {
                    out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
                    out.appendSlice("_bucket{") catch return MetricsError.OutOfMemory;
                    let li: usize = 0;
                    while (li < e.labels.len) : (li += 1) {
                        out.appendSlice(e.labels[li].key) catch return MetricsError.OutOfMemory;
                        out.appendSlice("=\"") catch return MetricsError.OutOfMemory;
                        appendPrometheusLabelValEscaped(out, e.labels[li].value)?;
                        out.appendSlice("\",") catch return MetricsError.OutOfMemory;
                    }
                    out.appendSlice("le=\"") catch return MetricsError.OutOfMemory;
                    appendPromFloat(out, h_bounds[b_idx])?;
                    out.appendSlice("\"} ") catch return MetricsError.OutOfMemory;
                    appendPromU64(out, h_counts[b_idx])?;
                    out.appendByte('\n') catch return MetricsError.OutOfMemory;
                }

                // +Inf bucket
                out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
                out.appendSlice("_bucket{") catch return MetricsError.OutOfMemory;
                let li2: usize = 0;
                while (li2 < e.labels.len) : (li2 += 1) {
                    out.appendSlice(e.labels[li2].key) catch return MetricsError.OutOfMemory;
                    out.appendSlice("=\"") catch return MetricsError.OutOfMemory;
                    appendPrometheusLabelValEscaped(out, e.labels[li2].value)?;
                    out.appendSlice("\",") catch return MetricsError.OutOfMemory;
                }
                out.appendSlice("le=\"+Inf\"} ") catch return MetricsError.OutOfMemory;
                appendPromU64(out, h_counts[h_bounds.len])?;
                out.appendByte('\n') catch return MetricsError.OutOfMemory;

                // _sum
                out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
                out.appendSlice("_sum") catch return MetricsError.OutOfMemory;
                appendPromLabelBlock(out, e.labels)?;
                out.appendByte(' ') catch return MetricsError.OutOfMemory;
                appendPromFloat(out, hp.sum())?;
                out.appendByte('\n') catch return MetricsError.OutOfMemory;

                // _count
                out.appendSlice(e.name) catch return MetricsError.OutOfMemory;
                out.appendSlice("_count") catch return MetricsError.OutOfMemory;
                appendPromLabelBlock(out, e.labels)?;
                out.appendByte(' ') catch return MetricsError.OutOfMemory;
                appendPromU64(out, hp.count())?;
                out.appendByte('\n') catch return MetricsError.OutOfMemory;
            }
        }
    }

    /// Exports all registered metrics in Prometheus Text Exposition Format 0.0.4.
    /// Caller owns the returned slice and must free it with `alloc.free(...)`.
    pub fn exportPrometheus(alloc: std.mem.Allocator): ([]u8) ! MetricsError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const n = _.entries.items.len;
        if (n == 0) {
            return out.toOwnedSlice() catch return MetricsError.OutOfMemory;
        }

        let visited_vec = ManagedVec<bool>.init(alloc);
        defer visited_vec.deinit();
        visited_vec.reserve(n) catch return MetricsError.OutOfMemory;
        let vi: usize = 0;
        while (vi < n) : (vi += 1) {
            visited_vec.appendAssumeCapacity(false);
        }
        let visited = visited_vec.asMutSlice();

        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (visited[i]) continue;
            const head = _.entries.items[i];

            // Emit # HELP and # TYPE header once per metric family
            out.appendSlice("# HELP ") catch return MetricsError.OutOfMemory;
            out.appendSlice(head.name) catch return MetricsError.OutOfMemory;
            out.appendByte(' ') catch return MetricsError.OutOfMemory;
            appendPrometheusHelpEscaped(&out, head.help)?;
            out.appendByte('\n') catch return MetricsError.OutOfMemory;

            out.appendSlice("# TYPE ") catch return MetricsError.OutOfMemory;
            out.appendSlice(head.name) catch return MetricsError.OutOfMemory;
            const type_str: []const u8 = switch (head.kind) {
                .Counter => " counter\n",
                .Gauge => " gauge\n",
                .Histogram => " histogram\n",
            };
            out.appendSlice(type_str) catch return MetricsError.OutOfMemory;

            // Emit all series belonging to this metric family in registration order
            let j: usize = i;
            while (j < n) : (j += 1) {
                if (!visited[j] && std.mem.eql(u8, _.entries.items[j].name, head.name)) {
                    visited[j] = true;
                    MetricsRegistry.exportEntryPrometheus(&out, _.entries.items[j])?;
                }
            }
        }

        return out.toOwnedSlice() catch return MetricsError.OutOfMemory;
    }

    static fn appendJsonLabels(out: *OwnedBytes, labels: []const OwnedLabel): void ! MetricsError {
        out.appendByte('{') catch return MetricsError.OutOfMemory;
        let i: usize = 0;
        while (i < labels.len) : (i += 1) {
            if (i > 0) {
                out.appendByte(',') catch return MetricsError.OutOfMemory;
            }
            appendJsonStringEscaped(out, labels[i].key)?;
            out.appendByte(':') catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(out, labels[i].value)?;
        }
        out.appendByte('}') catch return MetricsError.OutOfMemory;
    }

    /// Exports a structured JSON snapshot of all registered counters, gauges, and histograms.
    /// Caller owns the returned slice and must free it with `alloc.free(...)`.
    pub fn exportJson(alloc: std.mem.Allocator): ([]u8) ! MetricsError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"counters\":[") catch return MetricsError.OutOfMemory;
        let first_c = true;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.kind != MetricKind.Counter) continue;
            if (!first_c) {
                out.appendByte(',') catch return MetricsError.OutOfMemory;
            }
            first_c = false;
            out.appendSlice("{\"name\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.name)?;
            out.appendSlice(",\"help\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.help)?;
            out.appendSlice(",\"labels\":") catch return MetricsError.OutOfMemory;
            MetricsRegistry.appendJsonLabels(&out, e.labels)?;
            out.appendSlice(",\"value\":") catch return MetricsError.OutOfMemory;
            let val: u64 = 0;
            if (p := e.counter_ptr) {
                unsafe {
                    val = p.load(.monotonic);
                }
            }
            appendPromU64(&out, val)?;
            out.appendByte('}') catch return MetricsError.OutOfMemory;
        }

        out.appendSlice("],\"gauges\":[") catch return MetricsError.OutOfMemory;
        let first_g = true;
        i = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.kind != MetricKind.Gauge) continue;
            if (!first_g) {
                out.appendByte(',') catch return MetricsError.OutOfMemory;
            }
            first_g = false;
            out.appendSlice("{\"name\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.name)?;
            out.appendSlice(",\"help\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.help)?;
            out.appendSlice(",\"labels\":") catch return MetricsError.OutOfMemory;
            MetricsRegistry.appendJsonLabels(&out, e.labels)?;
            out.appendSlice(",\"value\":") catch return MetricsError.OutOfMemory;
            let val: f64 = 0.0;
            if (p := e.gauge_ptr) {
                unsafe {
                    const bits = p.load(.acquire);
                    val = @as(f64, @bitCast(bits));
                }
            }
            appendJsonFloat(&out, val)?;
            out.appendByte('}') catch return MetricsError.OutOfMemory;
        }

        out.appendSlice("],\"histograms\":[") catch return MetricsError.OutOfMemory;
        let first_h = true;
        i = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.kind != MetricKind.Histogram) continue;
            if (!first_h) {
                out.appendByte(',') catch return MetricsError.OutOfMemory;
            }
            first_h = false;
            out.appendSlice("{\"name\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.name)?;
            out.appendSlice(",\"help\":") catch return MetricsError.OutOfMemory;
            appendJsonStringEscaped(&out, e.help)?;
            out.appendSlice(",\"labels\":") catch return MetricsError.OutOfMemory;
            MetricsRegistry.appendJsonLabels(&out, e.labels)?;

            if (hp := e.hist_ptr) {
                unsafe {
                    out.appendSlice(",\"count\":") catch return MetricsError.OutOfMemory;
                    appendPromU64(&out, hp.count())?;
                    out.appendSlice(",\"sum\":") catch return MetricsError.OutOfMemory;
                    appendJsonFloat(&out, hp.sum())?;
                    out.appendSlice(",\"buckets\":[") catch return MetricsError.OutOfMemory;
                    const h_bounds = hp.bounds();
                    const h_counts = hp.bucketCounts();
                    let b_idx: usize = 0;
                    while (b_idx < h_bounds.len) : (b_idx += 1) {
                        if (b_idx > 0) {
                            out.appendByte(',') catch return MetricsError.OutOfMemory;
                        }
                        out.appendSlice("{\"le\":") catch return MetricsError.OutOfMemory;
                        appendJsonFloat(&out, h_bounds[b_idx])?;
                        out.appendSlice(",\"count\":") catch return MetricsError.OutOfMemory;
                        appendPromU64(&out, h_counts[b_idx])?;
                        out.appendByte('}') catch return MetricsError.OutOfMemory;
                    }
                    if (h_bounds.len > 0) {
                        out.appendByte(',') catch return MetricsError.OutOfMemory;
                    }
                    out.appendSlice("{\"le\":\"+Inf\",\"count\":") catch return MetricsError.OutOfMemory;
                    appendPromU64(&out, h_counts[h_bounds.len])?;
                    out.appendSlice("}]") catch return MetricsError.OutOfMemory;
                }
            }
            out.appendByte('}') catch return MetricsError.OutOfMemory;
        }

        out.appendSlice("]}") catch return MetricsError.OutOfMemory;
        return out.toOwnedSlice() catch return MetricsError.OutOfMemory;
    }
}

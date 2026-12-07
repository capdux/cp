// OpenMetrics 1.0 & Prometheus 0.0.4 Text Exposition Format Encoders.
// Mirrors `src/encoding/text.rs` and `src/encoding/prometheus_text.rs`.

const std = @import("std");
import { Exemplar } from "./exemplar.cp";
import { BucketEntry, Histogram } from "./histogram.cp";
import { MetricRef, RegisteredMetric, Registry } from "./registry.cp";
import {
    Descriptor,
    LabelPair,
    LabelSet,
    MetricType,
    PrometheusError,
    Timestamp,
    appendEscapedHelp,
    appendEscapedLabelValue,
    appendFloatText,
    appendI64Text,
    appendU64Text,
    isValidLegacyLabelName,
    isValidLegacyMetricName,
} from "./types.cp";

/// Exposition text dialect selection.
pub enum TextFormat {
    /// OpenMetrics 1.0.0 (`# UNIT`, `_total`, `# EOF\n`, exemplars, UTF-8 quoting).
    OpenMetrics,
    /// Classic Prometheus 0.0.4 (`# HELP`, `# TYPE`, no `# UNIT`, no `# EOF`).
    Prometheus,
}

/// Encode all metrics in `registry` into an owned OpenMetrics 1.0.0 text buffer.
pub fn encodeOpenMetricsText(
    alloc: std.mem.Allocator,
    registry: *const Registry,
): ([]u8) ! PrometheusError {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try encodeRegistryText(alloc, &out, registry, .OpenMetrics);
    out.appendSlice(alloc, "# EOF\n") catch return PrometheusError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch PrometheusError.OutOfMemory;
}

/// Encode all metrics in `registry` into an owned Prometheus 0.0.4 text buffer.
pub fn encodePrometheusText(
    alloc: std.mem.Allocator,
    registry: *const Registry,
): ([]u8) ! PrometheusError {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try encodeRegistryText(alloc, &out, registry, .Prometheus);
    return out.toOwnedSlice(alloc) catch PrometheusError.OutOfMemory;
}

/// Encode a `Registry` and all its nested sub-registries into `out` in `format`.
pub fn encodeRegistryText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    registry: *const Registry,
    format: TextFormat,
): void ! PrometheusError {
    for (i of 0..registry.*.metrics.items.len) {
        try encodeRegisteredMetricText(alloc, out, &registry.*.metrics.items[i], format);
    }
    for (i of 0..registry.*.sub_registries.items.len) {
        try encodeRegistryText(alloc, out, registry.*.sub_registries.items[i], format);
    }
}

fn encodeRegisteredMetricText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    entry: *const RegisteredMetric,
    format: TextFormat,
): void ! PrometheusError {
    const desc = &entry.*.descriptor;
    const mtype = entry.*.metric.metricType();

    // Header lines: # HELP, # TYPE, and (OpenMetrics only) # UNIT
    try writeHeaderLines(alloc, out, desc, mtype, format);

    switch (entry.*.metric) {
        .counter => |c| {
            const suffix = if (format == .OpenMetrics) "_total" else "";
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, suffix);
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(alloc, out, c.*.get());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            if (format == .OpenMetrics) {
                if (ts := c.*.createdTimestamp()) {
                    try writeCreatedLine(alloc, out, desc.*.name, &desc.*.labels, null, ts);
                }
            }
        },
        .float_counter => |c| {
            const suffix = if (format == .OpenMetrics) "_total" else "";
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, suffix);
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendFloatText(alloc, out, c.*.get());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            if (format == .OpenMetrics) {
                if (ts := c.*.createdTimestamp()) {
                    try writeCreatedLine(alloc, out, desc.*.name, &desc.*.labels, null, ts);
                }
            }
        },
        .counter_with_exemplar => |c| {
            const suffix = if (format == .OpenMetrics) "_total" else "";
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, suffix);
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(alloc, out, c.*.get());
            if (format == .OpenMetrics) {
                if (ex := c.*.getExemplar()) {
                    try writeExemplarText(alloc, out, ex);
                }
            }
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .gauge => |g| {
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendI64Text(alloc, out, g.*.get());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .float_gauge => |g| {
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendFloatText(alloc, out, g.*.get());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .unsigned_gauge => |g| {
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(alloc, out, g.*.get());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .histogram => |h| {
            try writeHistogramSamplesText(alloc, out, desc.*.name, &desc.*.labels, null, h, format);
        },
        .native_histogram => |nh| {
            // Text format emits _sum and _count for native histograms
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "_sum");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendFloatText(alloc, out, nh.*.sum());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "_count");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(alloc, out, nh.*.count());
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .info => |info| {
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "_info");
            try writeLabelsBlock(alloc, out, &desc.*.labels, &info.*.label_set, null, null);
            out.*.appendSlice(alloc, " 1\n") catch return PrometheusError.OutOfMemory;
        },
        .state_set => |ss| {
            for (i of 0..ss.*.states.items.len) {
                const st = ss.*.states.items[i];
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
                try writeLabelsBlock(alloc, out, &desc.*.labels, null, desc.*.name, st.name);
                out.*.appendSlice(alloc, if (st.enabled) " 1\n" else " 0\n") catch return PrometheusError.OutOfMemory;
            }
        },
        .summary => |sm| {
            for (i of 0..sm.*.quantiles.items.len) {
                const q = sm.*.quantiles.items[i];
                let qbuf: [32]u8 = undefined;
                const qstr = std.fmt.bufPrint(&qbuf, "{d}", .{ q.quantile }) catch return PrometheusError.EncodeError;
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
                try writeLabelsBlock(alloc, out, &desc.*.labels, null, "quantile", qstr);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendFloatText(alloc, out, q.value);
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "_sum");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendFloatText(alloc, out, sm.*.sum);
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

            try writeMetricNameWithSuffix(alloc, out, desc.*.name, "_count");
            try writeLabelsBlock(alloc, out, &desc.*.labels, null, null, null);
            out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(alloc, out, sm.*.count);
            out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
        },
        .counter_family => |fam| {
            const suffix = if (format == .OpenMetrics) "_total" else "";
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, suffix);
                try writeLabelsBlock(alloc, out, &desc.*.labels, &entries[i].labels, null, null);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendU64Text(alloc, out, entries[i].metric.get());
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        },
        .float_counter_family => |fam| {
            const suffix = if (format == .OpenMetrics) "_total" else "";
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, suffix);
                try writeLabelsBlock(alloc, out, &desc.*.labels, &entries[i].labels, null, null);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendFloatText(alloc, out, entries[i].metric.get());
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        },
        .gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
                try writeLabelsBlock(alloc, out, &desc.*.labels, &entries[i].labels, null, null);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendI64Text(alloc, out, entries[i].metric.get());
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        },
        .float_gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeMetricNameWithSuffix(alloc, out, desc.*.name, "");
                try writeLabelsBlock(alloc, out, &desc.*.labels, &entries[i].labels, null, null);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendFloatText(alloc, out, entries[i].metric.get());
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        },
        .histogram_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeHistogramSamplesText(
                    alloc,
                    out,
                    desc.*.name,
                    &desc.*.labels,
                    &entries[i].labels,
                    &entries[i].metric,
                    format,
                );
            }
        },
    }
}

fn writeHeaderLines(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    desc: *const Descriptor,
    mtype: MetricType,
    format: TextFormat,
): void ! PrometheusError {
    // # HELP <name> <escaped_help>
    out.*.appendSlice(alloc, "# HELP ") catch return PrometheusError.OutOfMemory;
    try writeHeaderMetricName(alloc, out, desc.*.name);
    out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
    try appendEscapedHelp(alloc, out, desc.*.help);
    out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

    // # TYPE <name> <type>
    out.*.appendSlice(alloc, "# TYPE ") catch return PrometheusError.OutOfMemory;
    try writeHeaderMetricName(alloc, out, desc.*.name);
    out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
    const type_str = if (format == .OpenMetrics) mtype.asStr() else mtype.asPrometheusTextStr();
    out.*.appendSlice(alloc, type_str) catch return PrometheusError.OutOfMemory;
    out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

    // # UNIT <name> <unit> (OpenMetrics 1.0 only)
    if (format == .OpenMetrics) {
        if (unit_str := desc.*.unitStr()) {
            if (unit_str.len > 0) {
                out.*.appendSlice(alloc, "# UNIT ") catch return PrometheusError.OutOfMemory;
                try writeHeaderMetricName(alloc, out, desc.*.name);
                out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
                out.*.appendSlice(alloc, unit_str) catch return PrometheusError.OutOfMemory;
                out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        }
    }
}

fn writeHeaderMetricName(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
): void ! PrometheusError {
    if (isValidLegacyMetricName(name)) {
        out.*.appendSlice(alloc, name) catch return PrometheusError.OutOfMemory;
    } else {
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
        try appendEscapedLabelValue(alloc, out, name);
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
    }
}

fn writeMetricNameWithSuffix(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
    suffix: []const u8,
): void ! PrometheusError {
    if (isValidLegacyMetricName(name)) {
        out.*.appendSlice(alloc, name) catch return PrometheusError.OutOfMemory;
        if (suffix.len > 0 && !std.mem.endsWith(u8, name, suffix)) {
            out.*.appendSlice(alloc, suffix) catch return PrometheusError.OutOfMemory;
        }
    } else {
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
        try appendEscapedLabelValue(alloc, out, name);
        if (suffix.len > 0 && !std.mem.endsWith(u8, name, suffix)) {
            out.*.appendSlice(alloc, suffix) catch return PrometheusError.OutOfMemory;
        }
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
    }
}

fn writeLabelsBlock(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    extra_key: ([]const u8)?,
    extra_val: ([]const u8)?,
): void ! PrometheusError {
    const dyn_len = if (dl := dyn_labels) dl.*.len() else 0;
    const has_extra = extra_key != null && extra_val != null;
    if (const_labels.*.len() == 0 && dyn_len == 0 && !has_extra) {
        return;
    }

    out.*.append(alloc, '{') catch return PrometheusError.OutOfMemory;
    let first = true;

    for (i of 0..const_labels.*.pairs.items.len) {
        if (!first) {
            out.*.append(alloc, ',') catch return PrometheusError.OutOfMemory;
        }
        first = false;
        try writeSingleLabel(alloc, out, const_labels.*.pairs.items[i].name, const_labels.*.pairs.items[i].value);
    }

    if (dl := dyn_labels) {
        for (i of 0..dl.*.pairs.items.len) {
            if (!first) {
                out.*.append(alloc, ',') catch return PrometheusError.OutOfMemory;
            }
            first = false;
            try writeSingleLabel(alloc, out, dl.*.pairs.items[i].name, dl.*.pairs.items[i].value);
        }
    }

    if (ek := extra_key) {
        if (ev := extra_val) {
            if (!first) {
                out.*.append(alloc, ',') catch return PrometheusError.OutOfMemory;
            }
            try writeSingleLabel(alloc, out, ek, ev);
        }
    }

    out.*.append(alloc, '}') catch return PrometheusError.OutOfMemory;
}

fn writeSingleLabel(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    key: []const u8,
    val: []const u8,
): void ! PrometheusError {
    if (isValidLegacyLabelName(key)) {
        out.*.appendSlice(alloc, key) catch return PrometheusError.OutOfMemory;
    } else {
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
        try appendEscapedLabelValue(alloc, out, key);
        out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
    }
    out.*.appendSlice(alloc, "=\"") catch return PrometheusError.OutOfMemory;
    try appendEscapedLabelValue(alloc, out, val);
    out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
}

fn writeCreatedLine(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    ts: Timestamp,
): void ! PrometheusError {
    try writeMetricNameWithSuffix(alloc, out, name, "_created");
    try writeLabelsBlock(alloc, out, const_labels, dyn_labels, null, null);
    out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
    try appendFloatText(alloc, out, ts.toFloatSeconds());
    out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
}

fn writeExemplarText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ex: *const Exemplar,
): void ! PrometheusError {
    out.*.appendSlice(alloc, " # {") catch return PrometheusError.OutOfMemory;
    for (i of 0..ex.*.labels.pairs.items.len) {
        if (i > 0) {
            out.*.append(alloc, ',') catch return PrometheusError.OutOfMemory;
        }
        try writeSingleLabel(alloc, out, ex.*.labels.pairs.items[i].name, ex.*.labels.pairs.items[i].value);
    }
    out.*.appendSlice(alloc, "} ") catch return PrometheusError.OutOfMemory;
    try appendFloatText(alloc, out, ex.*.value);
    if (ts := ex.*.timestamp) {
        out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendFloatText(alloc, out, ts.toFloatSeconds());
    }
}

fn writeHistogramSamplesText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    h: *const Histogram,
    format: TextFormat,
): void ! PrometheusError {
    const buckets = h.*.getBuckets();
    for (i of 0..buckets.len) {
        const b = buckets[i];
        let le_buf: std.ArrayList(u8) = .empty;
        defer le_buf.deinit(alloc);
        try appendFloatText(alloc, &le_buf, b.upper_bound);

        try writeMetricNameWithSuffix(alloc, out, name, "_bucket");
        try writeLabelsBlock(alloc, out, const_labels, dyn_labels, "le", le_buf.items);
        out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendU64Text(alloc, out, b.count);
        if (format == .OpenMetrics) {
            if (b.exemplar != null) {
                try writeExemplarText(alloc, out, &b.exemplar.?);
            }
        }
        out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;
    }

    try writeMetricNameWithSuffix(alloc, out, name, "_sum");
    try writeLabelsBlock(alloc, out, const_labels, dyn_labels, null, null);
    out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
    try appendFloatText(alloc, out, h.*.sum());
    out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

    try writeMetricNameWithSuffix(alloc, out, name, "_count");
    try writeLabelsBlock(alloc, out, const_labels, dyn_labels, null, null);
    out.*.append(alloc, ' ') catch return PrometheusError.OutOfMemory;
    try appendU64Text(alloc, out, h.*.count());
    out.*.append(alloc, '\n') catch return PrometheusError.OutOfMemory;

    if (format == .OpenMetrics) {
        if (ts := h.*.createdTimestamp()) {
            try writeCreatedLine(alloc, out, name, const_labels, dyn_labels, ts);
        }
    }
}

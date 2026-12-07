// Streaming OpenMetrics / Prometheus Encoder Abstraction & UTF-8 Escaping.
// Mirrors `src/encoding.rs` (1034 LOC): `DescriptorEncoder`, `MetricEncoder`,
// `LabelSetEncoder`, `ValidationMode`, and streaming value encoders.

const std = @import("std");
import { Exemplar } from "./exemplar.cp";
import { BucketEntry } from "./histogram.cp";
import {
    LabelPair,
    LabelSet,
    MetricType,
    PrometheusError,
    Timestamp,
    Unit,
    appendEscapedHelp,
    appendEscapedLabelValue,
    appendFloatText,
    appendI64Text,
    appendU64Text,
    isValidLegacyLabelName,
    isValidLegacyMetricName,
} from "./types.cp";

/// Metric and label name validation mode (mirrors OpenMetrics / Prometheus UTF-8 support).
pub enum ValidationMode {
    /// Strict legacy ASCII regex (`[a-zA-Z_:][a-zA-Z0-9_:]*` for metrics, `[a-zA-Z_][a-zA-Z0-9_]*` for labels).
    Legacy,
    /// Prometheus 3.0 / OpenMetrics UTF-8 mode (any valid non-empty UTF-8 string; quoted when non-legacy).
    Utf8,
}

/// Validate a metric name according to `mode`.
pub fn validateMetricName(name: []const u8, mode: ValidationMode): void ! PrometheusError {
    if (name.len == 0) {
        return PrometheusError.InvalidMetricName;
    }
    switch (mode) {
        .Legacy => {
            if (!isValidLegacyMetricName(name)) {
                return PrometheusError.InvalidMetricName;
            }
        },
        .Utf8 => {
            if (!std.unicode.utf8ValidateSlice(name)) {
                return PrometheusError.InvalidMetricName;
            }
        },
    }
}

/// Validate a label name according to `mode`.
pub fn validateLabelName(name: []const u8, mode: ValidationMode): void ! PrometheusError {
    if (name.len == 0) {
        return PrometheusError.InvalidLabelName;
    }
    // Reserved internal prefix `__` is disallowed for user labels in legacy mode
    switch (mode) {
        .Legacy => {
            if (!isValidLegacyLabelName(name)) {
                return PrometheusError.InvalidLabelName;
            }
        },
        .Utf8 => {
            if (!std.unicode.utf8ValidateSlice(name)) {
                return PrometheusError.InvalidLabelName;
            }
        },
    }
}

/// Validate a metric name and return whether it requires UTF-8 quoting in text exposition.
pub fn needsQuotingMetricName(name: []const u8): bool {
    return !isValidLegacyMetricName(name);
}

/// Validate a label name and return whether it requires UTF-8 quoting in text exposition.
pub fn needsQuotingLabelName(name: []const u8): bool {
    return !isValidLegacyLabelName(name);
}

/// Escape an arbitrary UTF-8 string into Prometheus quoted-identifier syntax (`"..."`).
pub fn appendQuotedIdentifier(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    ident: []const u8,
): void ! PrometheusError {
    out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
    for (i of 0..ident.len) {
        const c = ident[i];
        if (c == '\\') {
            out.*.appendSlice(alloc, "\\\\") catch return PrometheusError.OutOfMemory;
        } else if (c == '"') {
            out.*.appendSlice(alloc, "\\\"") catch return PrometheusError.OutOfMemory;
        } else if (c == '\n') {
            out.*.appendSlice(alloc, "\\n") catch return PrometheusError.OutOfMemory;
        } else if (c == '\t') {
            out.*.appendSlice(alloc, "\\t") catch return PrometheusError.OutOfMemory;
        } else if (c == '\r') {
            out.*.appendSlice(alloc, "\\r") catch return PrometheusError.OutOfMemory;
        } else {
            out.*.append(alloc, c) catch return PrometheusError.OutOfMemory;
        }
    }
    out.*.append(alloc, '"') catch return PrometheusError.OutOfMemory;
}

/// Streaming label-set encoder that writes `k="v",k2="v2"` pairs into a target buffer.
/// Mirrors `encoding::LabelSetEncoder`.
pub struct LabelSetEncoder {
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    count: usize,
    mode: ValidationMode,

    pub static fn init(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        mode: ValidationMode,
    ): LabelSetEncoder {
        return LabelSetEncoder {
            alloc: alloc,
            out: out,
            count: 0,
            mode: mode,
        };
    }

    /// Encode a single `(key, value)` label pair.
    pub fn encodeLabel(*_, key: []const u8, val: []const u8): void ! PrometheusError {
        try validateLabelName(key, _.mode);
        if (_.count > 0) {
            _.out.*.append(_.alloc, ',') catch return PrometheusError.OutOfMemory;
        }
        if (needsQuotingLabelName(key)) {
            try appendQuotedIdentifier(_.alloc, _.out, key);
        } else {
            _.out.*.appendSlice(_.alloc, key) catch return PrometheusError.OutOfMemory;
        }
        _.out.*.appendSlice(_.alloc, "=\"") catch return PrometheusError.OutOfMemory;
        try appendEscapedLabelValue(_.alloc, _.out, val);
        _.out.*.append(_.alloc, '"') catch return PrometheusError.OutOfMemory;
        _.count += 1;
    }

    /// Encode all pairs from a borrowed `[]const LabelPair` slice.
    pub fn encodeLabelSlice(*_, pairs: []const LabelPair): void ! PrometheusError {
        for (i of 0..pairs.len) {
            try _.encodeLabel(pairs[i].name, pairs[i].value);
        }
    }

    /// Encode all pairs from an owned `LabelSet`.
    pub fn encodeLabelSet(*_, set: *const LabelSet): void ! PrometheusError {
        for (i of 0..set.*.pairs.items.len) {
            try _.encodeLabel(set.*.pairs.items[i].name, set.*.pairs.items[i].value);
        }
    }

    /// Encode a numeric `i64` label value.
    pub fn encodeLabelI64(*_, key: []const u8, val: i64): void ! PrometheusError {
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch return PrometheusError.EncodeError;
        try _.encodeLabel(key, s);
    }

    /// Encode a numeric `u64` label value.
    pub fn encodeLabelU64(*_, key: []const u8, val: u64): void ! PrometheusError {
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{ val }) catch return PrometheusError.EncodeError;
        try _.encodeLabel(key, s);
    }

    /// Encode a boolean label value (`"true"` / `"false"`).
    pub fn encodeLabelBool(*_, key: []const u8, val: bool): void ! PrometheusError {
        try _.encodeLabel(key, if (val) "true" else "false");
    }

    /// Return how many labels have been encoded so far.
    pub fn encodedCount(): usize {
        return _.count;
    }
}

/// Streaming metric sample encoder bound to a metric family name and optional constant labels.
/// Mirrors `encoding::MetricEncoder`.
pub struct MetricEncoder {
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
    const_labels: []const LabelPair,
    openmetrics: bool,
    mode: ValidationMode,

    pub static fn init(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        name: []const u8,
        const_labels: []const LabelPair,
        openmetrics: bool,
        mode: ValidationMode,
    ): MetricEncoder {
        return MetricEncoder {
            alloc: alloc,
            out: out,
            name: name,
            const_labels: const_labels,
            openmetrics: openmetrics,
            mode: mode,
        };
    }

    fn writeNameAndLabels(
        *_,
        suffix: []const u8,
        extra_labels: []const LabelPair,
        final_key: ([]const u8)?,
        final_val: ([]const u8)?,
    ): void ! PrometheusError {
        const quoted = needsQuotingMetricName(_.name);
        if (!quoted) {
            _.out.*.appendSlice(_.alloc, _.name) catch return PrometheusError.OutOfMemory;
            if (suffix.len > 0 && !std.mem.endsWith(u8, _.name, suffix)) {
                _.out.*.appendSlice(_.alloc, suffix) catch return PrometheusError.OutOfMemory;
            }
        } else {
            _.out.*.append(_.alloc, '{') catch return PrometheusError.OutOfMemory;
            let full_name: std.ArrayList(u8) = .empty;
            defer full_name.deinit(_.alloc);
            full_name.appendSlice(_.alloc, _.name) catch return PrometheusError.OutOfMemory;
            if (suffix.len > 0 && !std.mem.endsWith(u8, _.name, suffix)) {
                full_name.appendSlice(_.alloc, suffix) catch return PrometheusError.OutOfMemory;
            }
            try appendQuotedIdentifier(_.alloc, _.out, full_name.items);
            if (_.const_labels.len > 0 || extra_labels.len > 0 || final_key != null) {
                _.out.*.append(_.alloc, ',') catch return PrometheusError.OutOfMemory;
                let le = LabelSetEncoder.init(_.alloc, _.out, _.mode);
                try le.encodeLabelSlice(_.const_labels);
                try le.encodeLabelSlice(extra_labels);
                if (fk := final_key) {
                    if (fv := final_val) {
                        try le.encodeLabel(fk, fv);
                    }
                }
            }
            _.out.*.append(_.alloc, '}') catch return PrometheusError.OutOfMemory;
            return;
        }

        if (_.const_labels.len > 0 || extra_labels.len > 0 || final_key != null) {
            _.out.*.append(_.alloc, '{') catch return PrometheusError.OutOfMemory;
            let le = LabelSetEncoder.init(_.alloc, _.out, _.mode);
            try le.encodeLabelSlice(_.const_labels);
            try le.encodeLabelSlice(extra_labels);
            if (fk := final_key) {
                if (fv := final_val) {
                    try le.encodeLabel(fk, fv);
                }
            }
            _.out.*.append(_.alloc, '}') catch return PrometheusError.OutOfMemory;
        }
    }

    /// Encode a `u64` counter sample with optional exemplar and created timestamp.
    pub fn encodeCounterU64(
        *_,
        labels: []const LabelPair,
        val: u64,
        exemplar: (*const Exemplar)?,
        created: Timestamp?,
    ): void ! PrometheusError {
        const suffix = if (_.openmetrics) "_total" else "";
        try _.writeNameAndLabels(suffix, labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendU64Text(_.alloc, _.out, val);
        if (_.openmetrics) {
            if (ex := exemplar) {
                try _.writeExemplar(ex);
            }
        }
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
        if (_.openmetrics) {
            if (ts := created) {
                try _.writeNameAndLabels("_created", labels, null, null);
                _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendFloatText(_.alloc, _.out, ts.toFloatSeconds());
                _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        }
    }

    /// Encode an `f64` counter sample.
    pub fn encodeCounterF64(
        *_,
        labels: []const LabelPair,
        val: f64,
        created: Timestamp?,
    ): void ! PrometheusError {
        const suffix = if (_.openmetrics) "_total" else "";
        try _.writeNameAndLabels(suffix, labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendFloatText(_.alloc, _.out, val);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
        if (_.openmetrics) {
            if (ts := created) {
                try _.writeNameAndLabels("_created", labels, null, null);
                _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
                try appendFloatText(_.alloc, _.out, ts.toFloatSeconds());
                _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
            }
        }
    }

    /// Encode an `i64` gauge sample.
    pub fn encodeGaugeI64(*_, labels: []const LabelPair, val: i64): void ! PrometheusError {
        try _.writeNameAndLabels("", labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendI64Text(_.alloc, _.out, val);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
    }

    /// Encode an `f64` gauge sample.
    pub fn encodeGaugeF64(*_, labels: []const LabelPair, val: f64): void ! PrometheusError {
        try _.writeNameAndLabels("", labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendFloatText(_.alloc, _.out, val);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
    }

    /// Encode a classic histogram sample series (`_bucket`, `_sum`, `_count`).
    pub fn encodeHistogram(
        *_,
        labels: []const LabelPair,
        sum_val: f64,
        count_val: u64,
        buckets: []const BucketEntry,
    ): void ! PrometheusError {
        for (i of 0..buckets.len) {
            let le_buf: std.ArrayList(u8) = .empty;
            defer le_buf.deinit(_.alloc);
            try appendFloatText(_.alloc, &le_buf, buckets[i].upper_bound);
            try _.writeNameAndLabels("_bucket", labels, "le", le_buf.items);
            _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendU64Text(_.alloc, _.out, buckets[i].count);
            if (_.openmetrics && buckets[i].exemplar != null) {
                try _.writeExemplar(&buckets[i].exemplar.?);
            }
            _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
        }
        try _.writeNameAndLabels("_sum", labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendFloatText(_.alloc, _.out, sum_val);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;

        try _.writeNameAndLabels("_count", labels, null, null);
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendU64Text(_.alloc, _.out, count_val);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
    }

    /// Encode an `Info` sample (`_info{...} 1`).
    pub fn encodeInfo(*_, labels: []const LabelPair): void ! PrometheusError {
        try _.writeNameAndLabels("_info", labels, null, null);
        _.out.*.appendSlice(_.alloc, " 1\n") catch return PrometheusError.OutOfMemory;
    }

    fn writeExemplar(*_, ex: *const Exemplar): void ! PrometheusError {
        _.out.*.appendSlice(_.alloc, " # {") catch return PrometheusError.OutOfMemory;
        let le = LabelSetEncoder.init(_.alloc, _.out, _.mode);
        try le.encodeLabelSet(&ex.*.labels);
        _.out.*.appendSlice(_.alloc, "} ") catch return PrometheusError.OutOfMemory;
        try appendFloatText(_.alloc, _.out, ex.*.value);
        if (ts := ex.*.timestamp) {
            _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
            try appendFloatText(_.alloc, _.out, ts.toFloatSeconds());
        }
    }
}

/// Streaming metric-family descriptor encoder (mirrors `encoding::DescriptorEncoder`).
/// Writes `# HELP`, `# TYPE`, and `# UNIT` headers and yields a `MetricEncoder`.
pub struct DescriptorEncoder {
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    openmetrics: bool,
    mode: ValidationMode,

    pub static fn init(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        openmetrics: bool,
        mode: ValidationMode,
    ): DescriptorEncoder {
        return DescriptorEncoder {
            alloc: alloc,
            out: out,
            openmetrics: openmetrics,
            mode: mode,
        };
    }

    /// Emit `# HELP`, `# TYPE`, and optional `# UNIT` lines and return a `MetricEncoder`.
    pub fn encodeDescriptor(
        *_,
        name: []const u8,
        help: []const u8,
        unit: Unit?,
        mtype: MetricType,
        const_labels: []const LabelPair,
    ): MetricEncoder ! PrometheusError {
        try validateMetricName(name, _.mode);

        _.out.*.appendSlice(_.alloc, "# HELP ") catch return PrometheusError.OutOfMemory;
        if (needsQuotingMetricName(name)) {
            try appendQuotedIdentifier(_.alloc, _.out, name);
        } else {
            _.out.*.appendSlice(_.alloc, name) catch return PrometheusError.OutOfMemory;
        }
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        try appendEscapedHelp(_.alloc, _.out, help);
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;

        _.out.*.appendSlice(_.alloc, "# TYPE ") catch return PrometheusError.OutOfMemory;
        if (needsQuotingMetricName(name)) {
            try appendQuotedIdentifier(_.alloc, _.out, name);
        } else {
            _.out.*.appendSlice(_.alloc, name) catch return PrometheusError.OutOfMemory;
        }
        _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
        const tstr = if (_.openmetrics) mtype.asStr() else mtype.asPrometheusTextStr();
        _.out.*.appendSlice(_.alloc, tstr) catch return PrometheusError.OutOfMemory;
        _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;

        if (_.openmetrics) {
            if (u := unit) {
                const ustr = u.asStr();
                if (ustr.len > 0) {
                    _.out.*.appendSlice(_.alloc, "# UNIT ") catch return PrometheusError.OutOfMemory;
                    if (needsQuotingMetricName(name)) {
                        try appendQuotedIdentifier(_.alloc, _.out, name);
                    } else {
                        _.out.*.appendSlice(_.alloc, name) catch return PrometheusError.OutOfMemory;
                    }
                    _.out.*.append(_.alloc, ' ') catch return PrometheusError.OutOfMemory;
                    _.out.*.appendSlice(_.alloc, ustr) catch return PrometheusError.OutOfMemory;
                    _.out.*.append(_.alloc, '\n') catch return PrometheusError.OutOfMemory;
                }
            }
        }

        return MetricEncoder.init(_.alloc, _.out, name, const_labels, _.openmetrics, _.mode);
    }

    /// Emit `# EOF\n` terminator for OpenMetrics 1.0 streams.
    pub fn finish(*_): void ! PrometheusError {
        if (_.openmetrics) {
            _.out.*.appendSlice(_.alloc, "# EOF\n") catch return PrometheusError.OutOfMemory;
        }
    }
}

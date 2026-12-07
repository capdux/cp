// OpenMetrics & Prometheus Protobuf Wire-Format Encoders.
// Mirrors `src/encoding/openmetrics_protobuf.rs` and `src/encoding/prometheus_protobuf.rs`.

const std = @import("std");
import { Exemplar } from "./exemplar.cp";
import { Histogram, NativeHistogram } from "./histogram.cp";
import { MetricRef, RegisteredMetric, Registry } from "./registry.cp";
import {
    Descriptor,
    LabelSet,
    MetricType,
    PrometheusError,
    Timestamp,
} from "./types.cp";

// ============================================================================
// Low-Level Protobuf Wire Encoder (Zero External Dependencies)
// ============================================================================

/// Protobuf wire types.
pub const WIRE_VARINT: u32 = 0;
pub const WIRE_FIXED64: u32 = 1;
pub const WIRE_BYTES: u32 = 2;

/// Zero-dependency Protobuf wire encoder writing into an `ArrayList(u8)`.
pub struct ProtoWriter {
    alloc: std.mem.Allocator,
    pub buf: std.ArrayList(u8),

    pub static fn init(alloc: std.mem.Allocator): ProtoWriter {
        return ProtoWriter { alloc: alloc, buf: .empty };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn toOwnedSlice(*_): ([]u8) ! PrometheusError {
        return _.buf.toOwnedSlice(_.alloc) catch PrometheusError.OutOfMemory;
    }

    /// Encode an unsigned 64-bit integer as a base-128 protobuf varint.
    pub fn writeVarint(*_, val: u64): void ! PrometheusError {
        let v = val;
        while (v >= 0x80) {
            const byte: u8 = @intCast((v & 0x7F) | 0x80);
            _.buf.append(_.alloc, byte) catch return PrometheusError.OutOfMemory;
            v >>= 7;
        }
        _.buf.append(_.alloc, @intCast(v)) catch return PrometheusError.OutOfMemory;
    }

    /// Encode a signed 64-bit integer using protobuf ZigZag encoding (`sint64`).
    pub fn writeSint64(*_, val: i64): void ! PrometheusError {
        const u: u64 = @bitCast((val << 1) ^ (val >> 63));
        try _.writeVarint(u);
    }

    /// Encode a signed 32-bit integer using protobuf ZigZag encoding (`sint32`).
    pub fn writeSint32(*_, val: i32): void ! PrometheusError {
        const u: u32 = @bitCast((val << 1) ^ (val >> 31));
        try _.writeVarint(u as u64);
    }

    /// Write a protobuf field tag `(field_number << 3) | wire_type`.
    pub fn writeTag(*_, field_num: u32, wire_type: u32): void ! PrometheusError {
        const tag: u64 = ((field_num as u64) << 3) | (wire_type as u64);
        try _.writeVarint(tag);
    }

    /// Write a `uint64` / `enum` varint field.
    pub fn writeVarintField(*_, field_num: u32, val: u64): void ! PrometheusError {
        try _.writeTag(field_num, WIRE_VARINT);
        try _.writeVarint(val);
    }

    /// Write a `sint64` field.
    pub fn writeSint64Field(*_, field_num: u32, val: i64): void ! PrometheusError {
        try _.writeTag(field_num, WIRE_VARINT);
        try _.writeSint64(val);
    }

    /// Write a `sint32` field.
    pub fn writeSint32Field(*_, field_num: u32, val: i32): void ! PrometheusError {
        try _.writeTag(field_num, WIRE_VARINT);
        try _.writeSint32(val);
    }

    /// Write a `double` (`f64`, little-endian IEEE-754 fixed64) field.
    pub fn writeDoubleField(*_, field_num: u32, val: f64): void ! PrometheusError {
        try _.writeTag(field_num, WIRE_FIXED64);
        const bits: u64 = @bitCast(val);
        let bytes: [8]u8 = undefined;
        for (i of 0..8) {
            bytes[i] = @intCast((bits >> @as(u6, @intCast(i * 8))) & 0xFF);
        }
        _.buf.appendSlice(_.alloc, &bytes) catch return PrometheusError.OutOfMemory;
    }

    /// Write a length-delimited `string` or `bytes` or embedded message field.
    pub fn writeBytesField(*_, field_num: u32, data: []const u8): void ! PrometheusError {
        try _.writeTag(field_num, WIRE_BYTES);
        try _.writeVarint(data.len as u64);
        _.buf.appendSlice(_.alloc, data) catch return PrometheusError.OutOfMemory;
    }

    /// Write a `google.protobuf.Timestamp` submessage (`seconds = 1`, `nanos = 2`).
    pub fn writeTimestampField(*_, field_num: u32, ts: Timestamp): void ! PrometheusError {
        let sub = ProtoWriter.init(_.alloc);
        defer sub.deinit();
        if (ts.seconds != 0) {
            try sub.writeVarintField(1, @bitCast(ts.seconds));
        }
        if (ts.nanos != 0) {
            try sub.writeVarintField(2, @as(u64, @intCast(ts.nanos)));
        }
        try _.writeBytesField(field_num, sub.buf.items);
    }
}

// ============================================================================
// OpenMetrics Protobuf Encoder (mirrors `src/encoding/openmetrics_protobuf.rs`)
// ============================================================================

/// Encode all metrics in `registry` into an OpenMetrics 1.0 `MetricSet` protobuf payload.
pub fn encodeOpenMetricsProtobuf(
    alloc: std.mem.Allocator,
    registry: *const Registry,
): ([]u8) ! PrometheusError {
    let w = ProtoWriter.init(alloc);
    errdefer w.deinit();

    try encodeRegistryOpenMetricsProto(alloc, &w, registry);
    return w.toOwnedSlice();
}

fn encodeRegistryOpenMetricsProto(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    registry: *const Registry,
): void ! PrometheusError {
    for (i of 0..registry.*.metrics.items.len) {
        let fam_w = ProtoWriter.init(alloc);
        defer fam_w.deinit();
        try encodeMetricFamilyOpenMetricsProto(alloc, &fam_w, &registry.*.metrics.items[i]);
        // MetricSet.metric_families = field 1
        try w.*.writeBytesField(1, fam_w.buf.items);
    }
    for (i of 0..registry.*.sub_registries.items.len) {
        try encodeRegistryOpenMetricsProto(alloc, w, registry.*.sub_registries.items[i]);
    }
}

fn encodeMetricFamilyOpenMetricsProto(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    entry: *const RegisteredMetric,
): void ! PrometheusError {
    const desc = &entry.*.descriptor;
    const mtype = entry.*.metric.metricType();

    // MetricFamily: name=1, type=2, unit=3, help=4, metrics=5
    try w.*.writeBytesField(1, desc.*.name);
    try w.*.writeVarintField(2, mtype.toOpenMetricsProto() as u64);
    if (u := desc.*.unitStr()) {
        if (u.len > 0) {
            try w.*.writeBytesField(3, u);
        }
    }
    if (desc.*.help.len > 0) {
        try w.*.writeBytesField(4, desc.*.help);
    }

    switch (entry.*.metric) {
        .counter => |c| {
            try writeOmSingleCounterMetric(alloc, w, &desc.*.labels, null, c.*.get(), null, c.*.createdTimestamp());
        },
        .float_counter => |c| {
            try writeOmFloatCounterMetric(alloc, w, &desc.*.labels, null, c.*.get(), c.*.createdTimestamp());
        },
        .counter_with_exemplar => |c| {
            try writeOmSingleCounterMetric(alloc, w, &desc.*.labels, null, c.*.get(), c.*.getExemplar(), c.*.createdTimestamp());
        },
        .gauge => |g| {
            try writeOmGaugeMetric(alloc, w, &desc.*.labels, null, @floatFromInt(g.*.get()));
        },
        .float_gauge => |g| {
            try writeOmGaugeMetric(alloc, w, &desc.*.labels, null, g.*.get());
        },
        .unsigned_gauge => |g| {
            try writeOmGaugeMetric(alloc, w, &desc.*.labels, null, @floatFromInt(g.*.get()));
        },
        .histogram => |h| {
            try writeOmHistogramMetric(alloc, w, &desc.*.labels, null, h);
        },
        .native_histogram => |nh| {
            let mw = ProtoWriter.init(alloc);
            defer mw.deinit();
            try writeProtoLabels(alloc, &mw, &desc.*.labels, null, 1);
            let pw = ProtoWriter.init(alloc);
            defer pw.deinit();
            let hw = ProtoWriter.init(alloc);
            defer hw.deinit();
            try hw.writeDoubleField(1, nh.*.sum());
            try hw.writeVarintField(3, nh.*.count());
            try pw.writeBytesField(5, hw.buf.items);
            try mw.writeBytesField(2, pw.buf.items);
            try w.*.writeBytesField(5, mw.buf.items);
        },
        .info => |info| {
            let mw = ProtoWriter.init(alloc);
            defer mw.deinit();
            try writeProtoLabels(alloc, &mw, &desc.*.labels, null, 1);
            let pw = ProtoWriter.init(alloc);
            defer pw.deinit();
            let iw = ProtoWriter.init(alloc);
            defer iw.deinit();
            try writeProtoLabels(alloc, &iw, &info.*.label_set, null, 1);
            // MetricPoint.info_value = 7
            try pw.writeBytesField(7, iw.buf.items);
            try mw.writeBytesField(2, pw.buf.items);
            try w.*.writeBytesField(5, mw.buf.items);
        },
        .state_set => |ss| {
            let mw = ProtoWriter.init(alloc);
            defer mw.deinit();
            try writeProtoLabels(alloc, &mw, &desc.*.labels, null, 1);
            let pw = ProtoWriter.init(alloc);
            defer pw.deinit();
            let sw = ProtoWriter.init(alloc);
            defer sw.deinit();
            for (i of 0..ss.*.states.items.len) {
                let st_w = ProtoWriter.init(alloc);
                defer st_w.deinit();
                try st_w.writeVarintField(1, if (ss.*.states.items[i].enabled) 1 else 0);
                try st_w.writeBytesField(2, ss.*.states.items[i].name);
                try sw.writeBytesField(1, st_w.buf.items);
            }
            // MetricPoint.stateset_value = 6
            try pw.writeBytesField(6, sw.buf.items);
            try mw.writeBytesField(2, pw.buf.items);
            try w.*.writeBytesField(5, mw.buf.items);
        },
        .summary => |sm| {
            let mw = ProtoWriter.init(alloc);
            defer mw.deinit();
            try writeProtoLabels(alloc, &mw, &desc.*.labels, null, 1);
            let pw = ProtoWriter.init(alloc);
            defer pw.deinit();
            let sw = ProtoWriter.init(alloc);
            defer sw.deinit();
            try sw.writeDoubleField(1, sm.*.sum);
            try sw.writeVarintField(3, sm.*.count);
            for (i of 0..sm.*.quantiles.items.len) {
                let qw = ProtoWriter.init(alloc);
                defer qw.deinit();
                try qw.writeDoubleField(1, sm.*.quantiles.items[i].quantile);
                try qw.writeDoubleField(2, sm.*.quantiles.items[i].value);
                try sw.writeBytesField(5, qw.buf.items);
            }
            try pw.writeBytesField(8, sw.buf.items);
            try mw.writeBytesField(2, pw.buf.items);
            try w.*.writeBytesField(5, mw.buf.items);
        },
        .counter_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeOmSingleCounterMetric(alloc, w, &desc.*.labels, &entries[i].labels, entries[i].metric.get(), null, entries[i].metric.createdTimestamp());
            }
        },
        .float_counter_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeOmFloatCounterMetric(alloc, w, &desc.*.labels, &entries[i].labels, entries[i].metric.get(), entries[i].metric.createdTimestamp());
            }
        },
        .gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeOmGaugeMetric(alloc, w, &desc.*.labels, &entries[i].labels, @floatFromInt(entries[i].metric.get()));
            }
        },
        .float_gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeOmGaugeMetric(alloc, w, &desc.*.labels, &entries[i].labels, entries[i].metric.get());
            }
        },
        .histogram_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writeOmHistogramMetric(alloc, w, &desc.*.labels, &entries[i].labels, &entries[i].metric);
            }
        },
    }
}

fn writeProtoLabels(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    field_num: u32,
): void ! PrometheusError {
    for (i of 0..const_labels.*.pairs.items.len) {
        let lw = ProtoWriter.init(alloc);
        defer lw.deinit();
        try lw.writeBytesField(1, const_labels.*.pairs.items[i].name);
        try lw.writeBytesField(2, const_labels.*.pairs.items[i].value);
        try w.*.writeBytesField(field_num, lw.buf.items);
    }
    if (dl := dyn_labels) {
        for (i of 0..dl.*.pairs.items.len) {
            let lw = ProtoWriter.init(alloc);
            defer lw.deinit();
            try lw.writeBytesField(1, dl.*.pairs.items[i].name);
            try lw.writeBytesField(2, dl.*.pairs.items[i].value);
            try w.*.writeBytesField(field_num, lw.buf.items);
        }
    }
}

fn writeOmExemplar(alloc: std.mem.Allocator, w: *ProtoWriter, field_num: u32, ex: *const Exemplar): void ! PrometheusError {
    let ew = ProtoWriter.init(alloc);
    defer ew.deinit();
    try writeProtoLabels(alloc, &ew, &ex.*.labels, null, 1);
    try ew.writeDoubleField(2, ex.*.value);
    if (ts := ex.*.timestamp) {
        try ew.writeTimestampField(3, ts);
    }
    try w.*.writeBytesField(field_num, ew.buf.items);
}

fn writeOmSingleCounterMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    val: u64,
    exemplar: (*const Exemplar)?,
    created: Timestamp?,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let pw = ProtoWriter.init(alloc);
    defer pw.deinit();
    let cw = ProtoWriter.init(alloc);
    defer cw.deinit();
    // CounterValue.int_value = 2, created = 3, exemplar = 4
    try cw.writeVarintField(2, val);
    if (ts := created) {
        try cw.writeTimestampField(3, ts);
    }
    if (ex := exemplar) {
        try writeOmExemplar(alloc, &cw, 4, ex);
    }
    // MetricPoint.counter_value = 4
    try pw.writeBytesField(4, cw.buf.items);
    try mw.writeBytesField(2, pw.buf.items);
    try w.*.writeBytesField(5, mw.buf.items);
}

fn writeOmFloatCounterMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    val: f64,
    created: Timestamp?,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let pw = ProtoWriter.init(alloc);
    defer pw.deinit();
    let cw = ProtoWriter.init(alloc);
    defer cw.deinit();
    // CounterValue.double_value = 1, created = 3
    try cw.writeDoubleField(1, val);
    if (ts := created) {
        try cw.writeTimestampField(3, ts);
    }
    try pw.writeBytesField(4, cw.buf.items);
    try mw.writeBytesField(2, pw.buf.items);
    try w.*.writeBytesField(5, mw.buf.items);
}

fn writeOmGaugeMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    val: f64,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let pw = ProtoWriter.init(alloc);
    defer pw.deinit();
    let gw = ProtoWriter.init(alloc);
    defer gw.deinit();
    // GaugeValue.double_value = 1
    try gw.writeDoubleField(1, val);
    // MetricPoint.gauge_value = 3
    try pw.writeBytesField(3, gw.buf.items);
    try mw.writeBytesField(2, pw.buf.items);
    try w.*.writeBytesField(5, mw.buf.items);
}

fn writeOmHistogramMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    h: *const Histogram,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let pw = ProtoWriter.init(alloc);
    defer pw.deinit();
    let hw = ProtoWriter.init(alloc);
    defer hw.deinit();
    // HistogramValue: double_value(sum)=1, count=3, created=4, buckets=5
    try hw.writeDoubleField(1, h.*.sum());
    try hw.writeVarintField(3, h.*.count());
    if (ts := h.*.createdTimestamp()) {
        try hw.writeTimestampField(4, ts);
    }
    const buckets = h.*.getBuckets();
    for (i of 0..buckets.len) {
        let bw = ProtoWriter.init(alloc);
        defer bw.deinit();
        try bw.writeVarintField(1, buckets[i].count);
        try bw.writeDoubleField(2, buckets[i].upper_bound);
        if (buckets[i].exemplar != null) {
            try writeOmExemplar(alloc, &bw, 3, &buckets[i].exemplar.?);
        }
        try hw.writeBytesField(5, bw.buf.items);
    }
    // MetricPoint.histogram_value = 5
    try pw.writeBytesField(5, hw.buf.items);
    try mw.writeBytesField(2, pw.buf.items);
    try w.*.writeBytesField(5, mw.buf.items);
}

// ============================================================================
// Prometheus Delimited Protobuf Encoder (mirrors `src/encoding/prometheus_protobuf.rs`)
// ============================================================================

/// Encode all metrics in `registry` into varint-delimited `io.prometheus.client.MetricFamily` messages.
pub fn encodePrometheusProtobuf(
    alloc: std.mem.Allocator,
    registry: *const Registry,
): ([]u8) ! PrometheusError {
    let w = ProtoWriter.init(alloc);
    errdefer w.deinit();

    try encodeRegistryPromProto(alloc, &w, registry);
    return w.toOwnedSlice();
}

fn encodeRegistryPromProto(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    registry: *const Registry,
): void ! PrometheusError {
    for (i of 0..registry.*.metrics.items.len) {
        let fam_w = ProtoWriter.init(alloc);
        defer fam_w.deinit();
        try encodeMetricFamilyPromProto(alloc, &fam_w, &registry.*.metrics.items[i]);
        // Delimited format: varint length prefix + MetricFamily bytes
        try w.*.writeVarint(fam_w.buf.items.len as u64);
        w.*.buf.appendSlice(alloc, fam_w.buf.items) catch return PrometheusError.OutOfMemory;
    }
    for (i of 0..registry.*.sub_registries.items.len) {
        try encodeRegistryPromProto(alloc, w, registry.*.sub_registries.items[i]);
    }
}

fn encodeMetricFamilyPromProto(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    entry: *const RegisteredMetric,
): void ! PrometheusError {
    const desc = &entry.*.descriptor;
    const mtype = entry.*.metric.metricType();

    // io.prometheus.client.MetricFamily: name=1, help=2, type=3, metric=4, unit=5
    try w.*.writeBytesField(1, desc.*.name);
    if (desc.*.help.len > 0) {
        try w.*.writeBytesField(2, desc.*.help);
    }
    try w.*.writeVarintField(3, mtype.toPrometheusProto() as u64);
    if (u := desc.*.unitStr()) {
        if (u.len > 0) {
            try w.*.writeBytesField(5, u);
        }
    }

    switch (entry.*.metric) {
        .counter => |c| {
            try writePromCounterMetric(alloc, w, &desc.*.labels, null, @floatFromInt(c.*.get()));
        },
        .float_counter => |c| {
            try writePromCounterMetric(alloc, w, &desc.*.labels, null, c.*.get());
        },
        .counter_with_exemplar => |c| {
            try writePromCounterMetric(alloc, w, &desc.*.labels, null, @floatFromInt(c.*.get()));
        },
        .gauge => |g| {
            try writePromGaugeMetric(alloc, w, &desc.*.labels, null, @floatFromInt(g.*.get()));
        },
        .float_gauge => |g| {
            try writePromGaugeMetric(alloc, w, &desc.*.labels, null, g.*.get());
        },
        .unsigned_gauge => |g| {
            try writePromGaugeMetric(alloc, w, &desc.*.labels, null, @floatFromInt(g.*.get()));
        },
        .histogram => |h| {
            try writePromHistogramMetric(alloc, w, &desc.*.labels, null, h);
        },
        .native_histogram => |nh| {
            try writePromNativeHistogramMetric(alloc, w, &desc.*.labels, null, nh);
        },
        .info => |info| {
            try writePromGaugeMetric(alloc, w, &desc.*.labels, &info.*.label_set, 1.0);
        },
        .state_set => |ss| {
            for (i of 0..ss.*.states.items.len) {
                try writePromGaugeMetric(alloc, w, &desc.*.labels, null, if (ss.*.states.items[i].enabled) 1.0 else 0.0);
            }
        },
        .summary => |sm| {
            let mw = ProtoWriter.init(alloc);
            defer mw.deinit();
            try writeProtoLabels(alloc, &mw, &desc.*.labels, null, 1);
            let sw = ProtoWriter.init(alloc);
            defer sw.deinit();
            try sw.writeVarintField(1, sm.*.count);
            try sw.writeDoubleField(2, sm.*.sum);
            for (i of 0..sm.*.quantiles.items.len) {
                let qw = ProtoWriter.init(alloc);
                defer qw.deinit();
                try qw.writeDoubleField(1, sm.*.quantiles.items[i].quantile);
                try qw.writeDoubleField(2, sm.*.quantiles.items[i].value);
                try sw.writeBytesField(3, qw.buf.items);
            }
            // Metric.summary = 4
            try mw.writeBytesField(4, sw.buf.items);
            try w.*.writeBytesField(4, mw.buf.items);
        },
        .counter_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writePromCounterMetric(alloc, w, &desc.*.labels, &entries[i].labels, @floatFromInt(entries[i].metric.get()));
            }
        },
        .float_counter_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writePromCounterMetric(alloc, w, &desc.*.labels, &entries[i].labels, entries[i].metric.get());
            }
        },
        .gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writePromGaugeMetric(alloc, w, &desc.*.labels, &entries[i].labels, @floatFromInt(entries[i].metric.get()));
            }
        },
        .float_gauge_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writePromGaugeMetric(alloc, w, &desc.*.labels, &entries[i].labels, entries[i].metric.get());
            }
        },
        .histogram_family => |fam| {
            const entries = fam.*.items();
            for (i of 0..entries.len) {
                try writePromHistogramMetric(alloc, w, &desc.*.labels, &entries[i].labels, &entries[i].metric);
            }
        },
    }
}

fn writePromCounterMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    val: f64,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let cw = ProtoWriter.init(alloc);
    defer cw.deinit();
    try cw.writeDoubleField(1, val);
    // Metric.counter = 3
    try mw.writeBytesField(3, cw.buf.items);
    try w.*.writeBytesField(4, mw.buf.items);
}

fn writePromGaugeMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    val: f64,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let gw = ProtoWriter.init(alloc);
    defer gw.deinit();
    try gw.writeDoubleField(1, val);
    // Metric.gauge = 2
    try mw.writeBytesField(2, gw.buf.items);
    try w.*.writeBytesField(4, mw.buf.items);
}

fn writePromHistogramMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    h: *const Histogram,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let hw = ProtoWriter.init(alloc);
    defer hw.deinit();
    // Histogram: sample_count=1, sample_sum=2, bucket=3
    try hw.writeVarintField(1, h.*.count());
    try hw.writeDoubleField(2, h.*.sum());
    const buckets = h.*.getBuckets();
    for (i of 0..buckets.len) {
        let bw = ProtoWriter.init(alloc);
        defer bw.deinit();
        try bw.writeVarintField(1, buckets[i].count);
        try bw.writeDoubleField(2, buckets[i].upper_bound);
        try hw.writeBytesField(3, bw.buf.items);
    }
    // Metric.histogram = 7
    try mw.writeBytesField(7, hw.buf.items);
    try w.*.writeBytesField(4, mw.buf.items);
}

fn writePromNativeHistogramMetric(
    alloc: std.mem.Allocator,
    w: *ProtoWriter,
    const_labels: *const LabelSet,
    dyn_labels: (*const LabelSet)?,
    nh: *const NativeHistogram,
): void ! PrometheusError {
    let mw = ProtoWriter.init(alloc);
    defer mw.deinit();
    try writeProtoLabels(alloc, &mw, const_labels, dyn_labels, 1);
    let hw = ProtoWriter.init(alloc);
    defer hw.deinit();
    // Native Histogram fields in io.prometheus.client.Histogram:
    // sample_count=1, sample_sum=2, schema=5, zero_threshold=6, zero_count=7,
    // negative_span=9, negative_delta=10, positive_span=11, positive_delta=12
    try hw.writeVarintField(1, nh.*.count());
    try hw.writeDoubleField(2, nh.*.sum());
    try hw.writeSint32Field(5, nh.*.schema);
    try hw.writeDoubleField(6, nh.*.zero_threshold);
    try hw.writeVarintField(7, nh.*.zero_count);

    let neg = try nh.*.encodeNegativeSpans(alloc);
    defer neg.deinit(alloc);
    for (i of 0..neg.spans.items.len) {
        let sw = ProtoWriter.init(alloc);
        defer sw.deinit();
        try sw.writeSint32Field(1, neg.spans.items[i].offset);
        try sw.writeVarintField(2, neg.spans.items[i].length as u64);
        try hw.writeBytesField(9, sw.buf.items);
    }
    for (i of 0..neg.deltas.items.len) {
        try hw.writeSint64Field(10, neg.deltas.items[i]);
    }

    let pos = try nh.*.encodePositiveSpans(alloc);
    defer pos.deinit(alloc);
    for (i of 0..pos.spans.items.len) {
        let sw = ProtoWriter.init(alloc);
        defer sw.deinit();
        try sw.writeSint32Field(1, pos.spans.items[i].offset);
        try sw.writeVarintField(2, pos.spans.items[i].length as u64);
        try hw.writeBytesField(11, sw.buf.items);
    }
    for (i of 0..pos.deltas.items.len) {
        try hw.writeSint64Field(12, pos.deltas.items[i]);
    }

    try mw.writeBytesField(7, hw.buf.items);
    try w.*.writeBytesField(4, mw.buf.items);
}

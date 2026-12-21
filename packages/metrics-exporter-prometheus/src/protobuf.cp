// packages/metrics-exporter-prometheus/src/protobuf.cp
// Length-delimited Prometheus Protobuf wire format encoder (`io.prometheus.client.MetricFamily`).
// Supports Counter, Gauge, Summary, Classic Histogram, and Native Histogram (spans + zigzag deltas).
const std = @import("std");
import { LabelSet } from "./common.cp";
import { Distribution, RollingSummary } from "./distribution.cp";
import { BucketSpan, NativeHistogramSnapshot } from "./native_histogram.cp";
import fmtMod from "./formatting.cp";

pub const PROTOBUF_CONTENT_TYPE: []const u8 =
    "application/vnd.google.protobuf; proto=io.prometheus.client.MetricFamily; encoding=delimited";
pub const TEXT_CONTENT_TYPE: []const u8 = "text/plain; version=0.0.4; charset=utf-8";

/// Prometheus `MetricType` enum wire values (`io.prometheus.client.MetricType`).
pub const PB_TYPE_COUNTER: u64 = 0;
pub const PB_TYPE_GAUGE: u64 = 1;
pub const PB_TYPE_SUMMARY: u64 = 2;
pub const PB_TYPE_HISTOGRAM: u64 = 4;

/// Protobuf wire types.
const WIRE_VARINT: u32 = 0;
const WIRE_FIXED64: u32 = 1;
const WIRE_LEN: u32 = 2;

/// Encode an unsigned 64-bit integer as Protobuf base-128 varint.
pub fn writeVarint(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), val_in: u64): !void {
    let v = val_in;
    while (v >= 0x80) {
        buf.append(alloc, @truncate((v & 0x7F) | 0x80))?;
        v >>= 7;
    }
    buf.append(alloc, @truncate(v))?;
}

/// ZigZag-encode a signed 64-bit integer (`sint64`) and write as varint.
pub fn writeSint64(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), val: i64): !void {
    const uv: u64 = @bitCast((val << 1) ^ (val >> 63));
    writeVarint(alloc, buf, uv)?;
}

/// ZigZag-encode a signed 32-bit integer (`sint32`) and write as varint.
pub fn writeSint32(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), val: i32): !void {
    const uv: u32 = @bitCast((val << 1) ^ (val >> 31));
    writeVarint(alloc, buf, @as(u64, uv))?;
}

/// Encode a field tag `(field_number << 3) | wire_type`.
pub fn writeTag(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, wire_type: u32): !void {
    writeVarint(alloc, buf, @as(u64, (field_num << 3) | wire_type))?;
}

/// Write a Protobuf `double` (64-bit IEEE-754 little-endian) field.
pub fn writeDoubleField(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, val: f64): !void {
    writeTag(alloc, buf, field_num, WIRE_FIXED64)?;
    const bits: u64 = @bitCast(val);
    let bytes: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(u64, &bytes, bits, .little);
    buf.appendSlice(alloc, &bytes)?;
}

/// Write a Protobuf `uint64` varint field.
pub fn writeUint64Field(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, val: u64): !void {
    writeTag(alloc, buf, field_num, WIRE_VARINT)?;
    writeVarint(alloc, buf, val)?;
}

/// Write a Protobuf `sint32` field.
pub fn writeSint32Field(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, val: i32): !void {
    writeTag(alloc, buf, field_num, WIRE_VARINT)?;
    writeSint32(alloc, buf, val)?;
}

/// Write a Protobuf `sint64` field.
pub fn writeSint64Field(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, val: i64): !void {
    writeTag(alloc, buf, field_num, WIRE_VARINT)?;
    writeSint64(alloc, buf, val)?;
}

/// Write a Protobuf length-delimited bytes/string/submessage field.
pub fn writeBytesField(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), field_num: u32, data: []const u8): !void {
    writeTag(alloc, buf, field_num, WIRE_LEN)?;
    writeVarint(alloc, buf, @as(u64, data.len))?;
    buf.appendSlice(alloc, data)?;
}

/// Append a length-delimited `MetricFamily` message (prefixed by varint length) to `out`.
pub fn appendLengthDelimitedMessage(alloc: std.mem.Allocator, out: *std.ArrayList(u8), msg: []const u8): !void {
    writeVarint(alloc, out, @as(u64, msg.len))?;
    out.appendSlice(alloc, msg)?;
}

/// Encode all `LabelPair` fields (field #1 of `Metric`) for a `LabelSet`.
pub fn encodeLabelPairs(alloc: std.mem.Allocator, metric_buf: *std.ArrayList(u8), labels: *const LabelSet): !void {
    let pair_buf: std.ArrayList(u8) = .empty;
    defer pair_buf.deinit(alloc);
    for (l of labels.labels.items) {
        pair_buf.clearRetainingCapacity();
        const sk = fmtMod.sanitizeLabelKey(alloc, l.key)?;
        defer { unsafe { alloc.free(sk); } }
        writeBytesField(alloc, &pair_buf, 1, sk)?;
        writeBytesField(alloc, &pair_buf, 2, l.value)?;
        writeBytesField(alloc, metric_buf, 1, pair_buf.items)?;
    }
}

/// Encode a `Counter` Metric message (`label` = 1, `counter` = 3 { `value` = 1 }).
pub fn encodeCounterMetric(alloc: std.mem.Allocator, labels: *const LabelSet, val: u64): ![]u8 {
    let m: std.ArrayList(u8) = .empty;
    errdefer m.deinit(alloc);
    encodeLabelPairs(alloc, &m, labels)?;
    let c: std.ArrayList(u8) = .empty;
    defer c.deinit(alloc);
    writeDoubleField(alloc, &c, 1, @floatFromInt(val))?;
    writeBytesField(alloc, &m, 3, c.items)?;
    return m.toOwnedSlice(alloc);
}

/// Encode a `Gauge` Metric message (`label` = 1, `gauge` = 2 { `value` = 1 }).
pub fn encodeGaugeMetric(alloc: std.mem.Allocator, labels: *const LabelSet, val: f64): ![]u8 {
    let m: std.ArrayList(u8) = .empty;
    errdefer m.deinit(alloc);
    encodeLabelPairs(alloc, &m, labels)?;
    let g: std.ArrayList(u8) = .empty;
    defer g.deinit(alloc);
    writeDoubleField(alloc, &g, 1, val)?;
    writeBytesField(alloc, &m, 2, g.items)?;
    return m.toOwnedSlice(alloc);
}

fn encodeBucketSpan(alloc: std.mem.Allocator, span: BucketSpan): ![]u8 {
    let sb: std.ArrayList(u8) = .empty;
    errdefer sb.deinit(alloc);
    writeSint32Field(alloc, &sb, 1, span.offset)?;
    writeUint64Field(alloc, &sb, 2, @as(u64, span.length))?;
    return sb.toOwnedSlice(alloc);
}

/// Encode a `Distribution` (`ClassicHistogram`, `Summary`, or `NativeHistogram`) into a Protobuf `Metric` message.
pub fn encodeDistributionMetric(
    alloc: std.mem.Allocator,
    labels: *const LabelSet,
    dist: *const Distribution,
): ![]u8 {
    let m: std.ArrayList(u8) = .empty;
    errdefer m.deinit(alloc);
    encodeLabelPairs(alloc, &m, labels)?;

    switch (dist.*) {
        .histogram => |h| {
            let hb: std.ArrayList(u8) = .empty;
            defer hb.deinit(alloc);
            writeUint64Field(alloc, &hb, 1, h.count())?;
            writeDoubleField(alloc, &hb, 2, h.sum())?;
            const buckets = h.buckets(alloc)?;
            defer { unsafe { alloc.free(buckets); } }
            let bb: std.ArrayList(u8) = .empty;
            defer bb.deinit(alloc);
            for (b of buckets) {
                bb.clearRetainingCapacity();
                writeUint64Field(alloc, &bb, 1, b.count)?;
                writeDoubleField(alloc, &bb, 2, b.upper_bound)?;
                writeBytesField(alloc, &hb, 3, bb.items)?;
            }
            // +Inf bucket
            bb.clearRetainingCapacity();
            writeUint64Field(alloc, &bb, 1, h.count())?;
            writeDoubleField(alloc, &bb, 2, std.math.inf(f64))?;
            writeBytesField(alloc, &hb, 3, bb.items)?;
            writeBytesField(alloc, &m, 7, hb.items)?;
        },
        .summary => |s| {
            let sb: std.ArrayList(u8) = .empty;
            defer sb.deinit(alloc);
            writeUint64Field(alloc, &sb, 1, s.summary.count())?;
            writeDoubleField(alloc, &sb, 2, s.summary.sum())?;
            const sorted = s.summary.snapshotSorted(alloc)?;
            defer { unsafe { alloc.free(sorted); } }
            let qb: std.ArrayList(u8) = .empty;
            defer qb.deinit(alloc);
            for (q of s.quantiles) {
                if (qv := RollingSummary.quantileFromSorted(sorted, q.value)) {
                    qb.clearRetainingCapacity();
                    writeDoubleField(alloc, &qb, 1, q.value)?;
                    writeDoubleField(alloc, &qb, 2, qv)?;
                    writeBytesField(alloc, &sb, 3, qb.items)?;
                }
            }
            writeBytesField(alloc, &m, 4, sb.items)?;
        },
        .native_histogram => |nh| {
            let snap = nh.snapshot(alloc)?;
            defer snap.deinit();
            let hb: std.ArrayList(u8) = .empty;
            defer hb.deinit(alloc);
            writeUint64Field(alloc, &hb, 1, snap.count)?;
            writeDoubleField(alloc, &hb, 2, snap.sum)?;
            // Native histogram fields (io.prometheus.client.Histogram)
            writeSint32Field(alloc, &hb, 5, snap.schema)?;
            writeDoubleField(alloc, &hb, 6, snap.zero_threshold)?;
            writeUint64Field(alloc, &hb, 7, snap.zero_count)?;
            for (sp of snap.negative_spans) {
                const enc = encodeBucketSpan(alloc, sp)?;
                defer { unsafe { alloc.free(enc); } }
                writeBytesField(alloc, &hb, 9, enc)?;
            }
            for (d of snap.negative_deltas) {
                writeSint64Field(alloc, &hb, 10, d)?;
            }
            for (sp of snap.positive_spans) {
                const enc = encodeBucketSpan(alloc, sp)?;
                defer { unsafe { alloc.free(enc); } }
                writeBytesField(alloc, &hb, 12, enc)?;
            }
            for (d of snap.positive_deltas) {
                writeSint64Field(alloc, &hb, 13, d)?;
            }
            writeBytesField(alloc, &m, 7, hb.items)?;
        },
    }
    return m.toOwnedSlice(alloc);
}

/// Encode a full `MetricFamily` message (name=1, help=2, type=3, metric=4) and append length-delimited to `out`.
pub fn writeMetricFamily(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    name: []const u8,
    help: ([]const u8)?,
    metric_type: u64,
    encoded_metrics: []const []const u8,
): !void {
    let fam: std.ArrayList(u8) = .empty;
    defer fam.deinit(alloc);
    writeBytesField(alloc, &fam, 1, name)?;
    if (h := help) {
        if (h.len > 0) writeBytesField(alloc, &fam, 2, h)?;
    }
    writeUint64Field(alloc, &fam, 3, metric_type)?;
    for (em of encoded_metrics) {
        writeBytesField(alloc, &fam, 4, em)?;
    }
    appendLengthDelimitedMessage(alloc, out, fam.items)?;
}

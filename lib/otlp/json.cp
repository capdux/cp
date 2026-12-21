// Source: cp/lib/otlp/json.cp (OTLP/HTTP JSON exporter)
const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    AnyValue,
    KeyValue,
    MetricDataPoint,
    MetricKind,
    OtlpLogRecord,
    OtlpMetric,
    OtlpSpan,
    ResourceInfo,
} from "./model.cp";

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8) !void {
    try out.appendByte('"');
    const digits = "0123456789abcdef";
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\x08' => try out.appendSlice("\\b"),
            '\x0c' => try out.appendSlice("\\f"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            else => {
                if (c < @as(u8, 0x20)) {
                    try out.appendSlice("\\u00");
                    try out.appendByte(digits[c >> 4]);
                    try out.appendByte(digits[c & @as(u8, 0x0f)]);
                } else {
                    try out.appendByte(c);
                }
            },
        }
    }
    try out.appendByte('"');
}

fn appendHexString(out: *OwnedBytes, bytes: []const u8) !void {
    const digits = "0123456789abcdef";
    try out.appendByte('"');
    for (b of bytes) {
        try out.appendByte(digits[b >> 4]);
        try out.appendByte(digits[b & @as(u8, 0x0f)]);
    }
    try out.appendByte('"');
}

fn appendU64String(out: *OwnedBytes, val: u64) !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "\"{d}\"", .{val}) catch unreachable;
    try out.appendSlice(s);
}

fn appendI64String(out: *OwnedBytes, val: i64) !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "\"{d}\"", .{val}) catch unreachable;
    try out.appendSlice(s);
}

fn appendUInt(out: *OwnedBytes, val: u64) !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch unreachable;
    try out.appendSlice(s);
}

fn appendFloat(out: *OwnedBytes, val: f64) !void {
    let buf: [64]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch unreachable;
    try out.appendSlice(s);
}

fn appendAnyValue(out: *OwnedBytes, val: AnyValue) !void {
    try out.appendByte('{');
    switch (val) {
        .string_value => |sv| {
            try out.appendSlice("\"stringValue\":");
            try appendJsonEscaped(out, sv);
        },
        .bool_value => |bv| {
            try out.appendSlice("\"boolValue\":");
            try out.appendSlice(if (bv) "true" else "false");
        },
        .int_value => |iv| {
            try out.appendSlice("\"intValue\":");
            try appendI64String(out, iv);
        },
        .double_value => |dv| {
            try out.appendSlice("\"doubleValue\":");
            try appendFloat(out, dv);
        },
    }
    try out.appendByte('}');
}

fn appendAttributes(out: *OwnedBytes, attrs: []const KeyValue) !void {
    try out.appendByte('[');
    let i: usize = 0;
    while (i < attrs.len) : (i += 1) {
        if (i > 0) {
            try out.appendByte(',');
        }
        try out.appendSlice("{\"key\":");
        try appendJsonEscaped(out, attrs[i].key);
        try out.appendSlice(",\"value\":");
        try appendAnyValue(out, attrs[i].value);
        try out.appendByte('}');
    }
    try out.appendByte(']');
}

fn appendResource(out: *OwnedBytes, resource: *const ResourceInfo) !void {
    try out.appendSlice("{\"attributes\":[{\"key\":\"service.name\",\"value\":{\"stringValue\":");
    try appendJsonEscaped(out, resource.service_name);
    try out.appendSlice("}}");

    if (ver := resource.service_version) {
        try out.appendSlice(",{\"key\":\"service.version\",\"value\":{\"stringValue\":");
        try appendJsonEscaped(out, ver);
        try out.appendSlice("}}");
    }

    for (kv of resource.attributes) {
        try out.appendSlice(",{\"key\":");
        try appendJsonEscaped(out, kv.key);
        try out.appendSlice(",\"value\":");
        try appendAnyValue(out, kv.value);
        try out.appendByte('}');
    }

    try out.appendSlice("]}");
}

pub fn encodeExportTraceRequestJson(
    alloc: std.mem.Allocator,
    resource: *const ResourceInfo,
    spans: []const OtlpSpan,
) ![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    try out.appendSlice("{\"resourceSpans\":[{\"resource\":");
    try appendResource(&out, resource);
    try out.appendSlice(",\"scopeSpans\":[{\"scope\":{\"name\":\"cap.otlp\"},\"spans\":[");

    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        if (i > 0) {
            try out.appendByte(',');
        }
        const sp = spans[i];
        try out.appendSlice("{\"traceId\":");
        try appendHexString(&out, &sp.trace_id);
        try out.appendSlice(",\"spanId\":");
        try appendHexString(&out, &sp.span_id);
        if (pid := sp.parent_span_id) {
            try out.appendSlice(",\"parentSpanId\":");
            try appendHexString(&out, &pid);
        }
        try out.appendSlice(",\"name\":");
        try appendJsonEscaped(&out, sp.name);
        try out.appendSlice(",\"kind\":");
        try appendUInt(&out, @intFromEnum(sp.kind));
        try out.appendSlice(",\"startTimeUnixNano\":");
        try appendU64String(&out, sp.start_time_unix_nano);
        try out.appendSlice(",\"endTimeUnixNano\":");
        try appendU64String(&out, sp.end_time_unix_nano);

        if (sp.attributes.len > 0) {
            try out.appendSlice(",\"attributes\":");
            try appendAttributes(&out, sp.attributes);
        }

        if (sp.events.len > 0) {
            try out.appendSlice(",\"events\":[");
            let ei: usize = 0;
            while (ei < sp.events.len) : (ei += 1) {
                if (ei > 0) {
                    try out.appendByte(',');
                }
                const ev = sp.events[ei];
                try out.appendSlice("{\"timeUnixNano\":");
                try appendU64String(&out, ev.time_unix_nano);
                try out.appendSlice(",\"name\":");
                try appendJsonEscaped(&out, ev.name);
                if (ev.attributes.len > 0) {
                    try out.appendSlice(",\"attributes\":");
                    try appendAttributes(&out, ev.attributes);
                }
                try out.appendByte('}');
            }
            try out.appendByte(']');
        }

        if (sp.links.len > 0) {
            try out.appendSlice(",\"links\":[");
            let li: usize = 0;
            while (li < sp.links.len) : (li += 1) {
                if (li > 0) {
                    try out.appendByte(',');
                }
                const lk = sp.links[li];
                try out.appendSlice("{\"traceId\":");
                try appendHexString(&out, &lk.trace_id);
                try out.appendSlice(",\"spanId\":");
                try appendHexString(&out, &lk.span_id);
                if (ts := lk.trace_state) {
                    try out.appendSlice(",\"traceState\":");
                    try appendJsonEscaped(&out, ts);
                }
                if (lk.attributes.len > 0) {
                    try out.appendSlice(",\"attributes\":");
                    try appendAttributes(&out, lk.attributes);
                }
                try out.appendByte('}');
            }
            try out.appendByte(']');
        }

        try out.appendSlice(",\"status\":{\"code\":");
        try appendUInt(&out, @intFromEnum(sp.status.code));
        if (msg := sp.status.message) {
            try out.appendSlice(",\"message\":");
            try appendJsonEscaped(&out, msg);
        }
        try out.appendSlice("}}");
    }

    try out.appendSlice("]}]}]}");
    return out.toOwnedSlice();
}

fn appendNumberDataPoint(out: *OwnedBytes, dp: MetricDataPoint) !void {
    try out.appendSlice("{\"timeUnixNano\":");
    try appendU64String(out, dp.time_unix_nano);
    if (iv := dp.value_int) {
        try out.appendSlice(",\"asInt\":");
        try appendI64String(out, iv);
    } else if (dv := dp.value_double) {
        try out.appendSlice(",\"asDouble\":");
        try appendFloat(out, dv);
    }
    if (dp.attributes.len > 0) {
        try out.appendSlice(",\"attributes\":");
        try appendAttributes(out, dp.attributes);
    }
    try out.appendByte('}');
}

fn appendHistogramDataPoint(out: *OwnedBytes, dp: MetricDataPoint) !void {
    try out.appendSlice("{\"timeUnixNano\":");
    try appendU64String(out, dp.time_unix_nano);
    if (c := dp.count) {
        try out.appendSlice(",\"count\":");
        try appendU64String(out, c);
    }
    if (s := dp.sum) {
        try out.appendSlice(",\"sum\":");
        try appendFloat(out, s);
    }
    try out.appendSlice(",\"bucketCounts\":[");
    let bi: usize = 0;
    while (bi < dp.bucket_counts.len) : (bi += 1) {
        if (bi > 0) {
            try out.appendByte(',');
        }
        try appendU64String(out, dp.bucket_counts[bi]);
    }
    try out.appendSlice("],\"explicitBounds\":[");
    let ei: usize = 0;
    while (ei < dp.explicit_bounds.len) : (ei += 1) {
        if (ei > 0) {
            try out.appendByte(',');
        }
        try appendFloat(out, dp.explicit_bounds[ei]);
    }
    try out.appendByte(']');
    if (dp.attributes.len > 0) {
        try out.appendSlice(",\"attributes\":");
        try appendAttributes(out, dp.attributes);
    }
    try out.appendByte('}');
}

pub fn encodeExportMetricsRequestJson(
    alloc: std.mem.Allocator,
    resource: *const ResourceInfo,
    metrics: []const OtlpMetric,
) ![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    try out.appendSlice("{\"resourceMetrics\":[{\"resource\":");
    try appendResource(&out, resource);
    try out.appendSlice(",\"scopeMetrics\":[{\"scope\":{\"name\":\"cap.otlp\"},\"metrics\":[");

    let i: usize = 0;
    while (i < metrics.len) : (i += 1) {
        if (i > 0) {
            try out.appendByte(',');
        }
        const m = metrics[i];
        try out.appendSlice("{\"name\":");
        try appendJsonEscaped(&out, m.name);
        if (m.description.len > 0) {
            try out.appendSlice(",\"description\":");
            try appendJsonEscaped(&out, m.description);
        }
        if (m.unit.len > 0) {
            try out.appendSlice(",\"unit\":");
            try appendJsonEscaped(&out, m.unit);
        }

        switch (m.kind) {
            MetricKind.COUNTER => {
                try out.appendSlice(",\"sum\":{\"aggregationTemporality\":2,\"isMonotonic\":");
                try out.appendSlice(if (m.is_monotonic) "true" else "false");
                try out.appendSlice(",\"dataPoints\":[");
                let di: usize = 0;
                while (di < m.data_points.len) : (di += 1) {
                    if (di > 0) {
                        try out.appendByte(',');
                    }
                    try appendNumberDataPoint(&out, m.data_points[di]);
                }
                try out.appendSlice("]}");
            },
            MetricKind.GAUGE => {
                try out.appendSlice(",\"gauge\":{\"dataPoints\":[");
                let di: usize = 0;
                while (di < m.data_points.len) : (di += 1) {
                    if (di > 0) {
                        try out.appendByte(',');
                    }
                    try appendNumberDataPoint(&out, m.data_points[di]);
                }
                try out.appendSlice("]}");
            },
            MetricKind.HISTOGRAM => {
                try out.appendSlice(",\"histogram\":{\"aggregationTemporality\":2,\"dataPoints\":[");
                let di: usize = 0;
                while (di < m.data_points.len) : (di += 1) {
                    if (di > 0) {
                        try out.appendByte(',');
                    }
                    try appendHistogramDataPoint(&out, m.data_points[di]);
                }
                try out.appendSlice("]}");
            },
        }
        try out.appendByte('}');
    }

    try out.appendSlice("]}]}]}");
    return out.toOwnedSlice();
}

pub fn encodeExportLogsRequestJson(
    alloc: std.mem.Allocator,
    resource: *const ResourceInfo,
    logs: []const OtlpLogRecord,
) ![]u8 {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    try out.appendSlice("{\"resourceLogs\":[{\"resource\":");
    try appendResource(&out, resource);
    try out.appendSlice(",\"scopeLogs\":[{\"scope\":{\"name\":\"cap.otlp\"},\"logRecords\":[");

    let i: usize = 0;
    while (i < logs.len) : (i += 1) {
        if (i > 0) {
            try out.appendByte(',');
        }
        const lr = logs[i];
        try out.appendSlice("{\"timeUnixNano\":");
        try appendU64String(&out, lr.time_unix_nano);
        try out.appendSlice(",\"severityNumber\":");
        try appendUInt(&out, @intFromEnum(lr.severity_number));
        try out.appendSlice(",\"severityText\":");
        try appendJsonEscaped(&out, lr.severity_text);
        try out.appendSlice(",\"body\":");
        try appendAnyValue(&out, lr.body);
        if (lr.attributes.len > 0) {
            try out.appendSlice(",\"attributes\":");
            try appendAttributes(&out, lr.attributes);
        }
        if (tid := lr.trace_id) {
            try out.appendSlice(",\"traceId\":");
            try appendHexString(&out, &tid);
        }
        if (sid := lr.span_id) {
            try out.appendSlice(",\"spanId\":");
            try appendHexString(&out, &sid);
        }
        try out.appendByte('}');
    }

    try out.appendSlice("]}]}]}");
    return out.toOwnedSlice();
}

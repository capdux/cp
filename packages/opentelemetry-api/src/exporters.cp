// OTLP-compatible JSON serializers for Spans, Metrics, Logs, and Resources.

import { KeyValue, Value } from "./common.cp";
import { Span } from "./trace_api.cp";
import { LogRecord, severityName, severityNumber } from "./logs_api.cp";
import { MetricSnapshot } from "./metrics_instruments.cp";
import { Resource } from "./semconv.cp";

fn appendJsonEscaped(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        let c: u8 = s[i];
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
}

fn appendOtlpValueJson(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: Value): !void {
    match (val.kind) {
        .Bool => {
            try out.appendSlice(allocator, "{\"boolValue\":");
            try out.appendSlice(allocator, if (val.bool_val) { "true" } else { "false" });
            try out.append(allocator, '}');
        },
        .I64 => {
            let s = try std.fmt.allocPrint(allocator, "{{\"intValue\":\"{d}\"}}", .{val.i64_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .F64 => {
            let s = try std.fmt.allocPrint(allocator, "{{\"doubleValue\":{d}}}", .{val.f64_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .String => {
            try out.appendSlice(allocator, "{\"stringValue\":");
            try appendJsonEscaped(allocator, out, val.str_val);
            try out.append(allocator, '}');
        },
        else => {
            try out.appendSlice(allocator, "{\"arrayValue\":{}}");
        },
    }
}

fn appendAttributesJson(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), attrs: []const KeyValue): !void {
    try out.append(allocator, '[');
    let i: usize = 0;
    while (i < attrs.len) : (i += 1) {
        if (i > 0) { try out.append(allocator, ','); }
        try out.appendSlice(allocator, "{\"key\":");
        try appendJsonEscaped(allocator, out, attrs[i].key.name);
        try out.appendSlice(allocator, ",\"value\":");
        try appendOtlpValueJson(allocator, out, attrs[i].value);
        try out.append(allocator, '}');
    }
    try out.append(allocator, ']');
}

/// Serialize an OpenTelemetry `Span` into OTLP/JSON representation.
pub fn serializeSpanOtlpJson(allocator: std.mem.Allocator, span: Span): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let tid = span.span_context.trace_id.toHex();
    let sid = span.span_context.span_id.toHex();
    let pid = span.parent_span_id.toHex();

    try out.appendSlice(allocator, "{\"traceId\":\"");
    try out.appendSlice(allocator, tid[0..32]);
    try out.appendSlice(allocator, "\",\"spanId\":\"");
    try out.appendSlice(allocator, sid[0..16]);
    try out.appendSlice(allocator, "\",\"parentSpanId\":\"");
    if (span.parent_span_id.isValid()) {
        try out.appendSlice(allocator, pid[0..16]);
    }
    try out.appendSlice(allocator, "\",\"name\":");
    try appendJsonEscaped(allocator, &out, span.name);

    let meta = try std.fmt.allocPrint(
        allocator,
        ",\"kind\":\"{s}\",\"startTimeUnixNano\":\"{d}\",\"endTimeUnixNano\":\"{d}\",\"status\":{{\"code\":\"{s}\"}},\"attributes\":",
        .{ span.kind.name(), span.start_time_ns, span.end_time_ns, span.status.code.name() },
    );
    defer { unsafe { allocator.free(meta); } }
    try out.appendSlice(allocator, meta);
    try appendAttributesJson(allocator, &out, span.attributes.items.items);
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Serialize an OpenTelemetry `MetricSnapshot` into OTLP-style JSON.
pub fn serializeMetricSnapshotJson(allocator: std.mem.Allocator, snap: MetricSnapshot): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"name\":");
    try appendJsonEscaped(allocator, &out, snap.name);
    try out.appendSlice(allocator, ",\"description\":");
    try appendJsonEscaped(allocator, &out, snap.description);
    try out.appendSlice(allocator, ",\"unit\":");
    try appendJsonEscaped(allocator, &out, snap.unit);
    let body = try std.fmt.allocPrint(
        allocator,
        ",\"kind\":\"{s}\",\"temporality\":\"{s}\",\"timestampUnixNano\":\"{d}\",\"value\":{d},\"count\":{d},\"min\":{d},\"max\":{d}}}",
        .{ snap.kind.name(), snap.temporality.name(), snap.timestamp_ns, snap.scalar_f64, snap.count, snap.min_val, snap.max_val },
    );
    defer { unsafe { allocator.free(body); } }
    try out.appendSlice(allocator, body);
    return out.toOwnedSlice(allocator);
}

/// Serialize an OpenTelemetry `LogRecord` into OTLP-style JSON.
pub fn serializeLogRecordJson(allocator: std.mem.Allocator, rec: LogRecord): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let sev_num: u8 = 0;
    if (s := rec.severity_number) { sev_num = severityNumber(s); }
    let sev_txt: string = "UNSPECIFIED";
    if (t := rec.severity_text) {
        sev_txt = t;
    } else if (s := rec.severity_number) {
        sev_txt = severityName(s);
    }

    let head = try std.fmt.allocPrint(
        allocator,
        "{{\"timeUnixNano\":\"{d}\",\"observedTimeUnixNano\":\"{d}\",\"severityNumber\":{d},\"severityText\":\"{s}\",\"body\":",
        .{ rec.timestamp_ns, rec.observed_timestamp_ns, sev_num, sev_txt },
    );
    defer { unsafe { allocator.free(head); } }
    try out.appendSlice(allocator, head);
    match (rec.body.kind) {
        .String => try appendJsonEscaped(allocator, &out, rec.body.str_val),
        .Int => {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{rec.body.int_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .Double => {
            let s = try std.fmt.allocPrint(allocator, "{d}", .{rec.body.double_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .Boolean => try out.appendSlice(allocator, if (rec.body.bool_val) { "true" } else { "false" }),
        else => try out.appendSlice(allocator, "null"),
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Serialize an OpenTelemetry `Resource` into OTLP-style JSON.
pub fn serializeResourceJson(allocator: std.mem.Allocator, res: Resource): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"attributes\":");
    try appendAttributesJson(allocator, &out, res.attributes.items.items);
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

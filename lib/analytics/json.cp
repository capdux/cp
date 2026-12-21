// Source: cp/lib/analytics/json.cp (RFC 8259 JSON Array & NDJSON Batch Serializer for Telemetry Events)
// Zero external dependencies; uses std.ArrayList(u8).empty with Zig 0.17 allocator conventions.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    AnalyticsError,
    AnalyticsEvent,
    PropKind,
} from "./types.cp";

fn appendJsonString(buf: *OwnedBytes, s: []const u8): void! {
    buf.appendByte('"') catch return AnalyticsError.OutOfMemory;
    const hex = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            buf.appendSlice("\\\"") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\\') {
            buf.appendSlice("\\\\") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\x08') {
            buf.appendSlice("\\b") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\x0c') {
            buf.appendSlice("\\f") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\n') {
            buf.appendSlice("\\n") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\r') {
            buf.appendSlice("\\r") catch return AnalyticsError.OutOfMemory;
        } else if (c == '\t') {
            buf.appendSlice("\\t") catch return AnalyticsError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) & 0x0f], hex[c & 0x0f] ];
            buf.appendSlice(&esc) catch return AnalyticsError.OutOfMemory;
        } else {
            buf.appendByte(c) catch return AnalyticsError.OutOfMemory;
        }
    }
    buf.appendByte('"') catch return AnalyticsError.OutOfMemory;
}

fn appendInt(buf: *OwnedBytes, val: i64): void! {
    let tmp: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return AnalyticsError.OutOfMemory;
    buf.appendSlice(formatted) catch return AnalyticsError.OutOfMemory;
}

fn appendFloat(buf: *OwnedBytes, val: f64): void! {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        buf.appendSlice("null") catch return AnalyticsError.OutOfMemory;
        return;
    }
    let tmp: [64]u8 = undefined;
    const formatted = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return AnalyticsError.OutOfMemory;
    buf.appendSlice(formatted) catch return AnalyticsError.OutOfMemory;
}

fn appendEventJson(buf: *OwnedBytes, ev: AnalyticsEvent): void! {
    buf.appendSlice("{\"name\":") catch return AnalyticsError.OutOfMemory;
    try appendJsonString(buf, ev.name);

    buf.appendSlice(",\"distinct_id\":") catch return AnalyticsError.OutOfMemory;
    try appendJsonString(buf, ev.distinct_id);

    buf.appendSlice(",\"session_id\":") catch return AnalyticsError.OutOfMemory;
    try appendJsonString(buf, ev.session_id);

    buf.appendSlice(",\"timestamp_ms\":") catch return AnalyticsError.OutOfMemory;
    try appendInt(buf, ev.timestamp_ms);

    buf.appendSlice(",\"properties\":{") catch return AnalyticsError.OutOfMemory;
    let i: usize = 0;
    while (i < ev.props.len) : (i += 1) {
        if (i > 0) {
            buf.appendByte(',') catch return AnalyticsError.OutOfMemory;
        }
        const prop = ev.props[i];
        try appendJsonString(buf, prop.key);
        buf.appendByte(':') catch return AnalyticsError.OutOfMemory;

        if (prop.value.kind == .String) {
            try appendJsonString(buf, prop.value.str_val);
        } else if (prop.value.kind == .Int) {
            try appendInt(buf, prop.value.int_val);
        } else if (prop.value.kind == .Float) {
            try appendFloat(buf, prop.value.float_val);
        } else {
            if (prop.value.bool_val) {
                buf.appendSlice("true") catch return AnalyticsError.OutOfMemory;
            } else {
                buf.appendSlice("false") catch return AnalyticsError.OutOfMemory;
            }
        }
    }
    buf.appendSlice("}}") catch return AnalyticsError.OutOfMemory;
}

/// Serializes a slice of AnalyticsEvent into a compact RFC 8259 JSON array.
pub fn encodeBatchJson(alloc: std.mem.Allocator, events: []const AnalyticsEvent): ([]u8)! {
    let buf = OwnedBytes.init(alloc);

    buf.appendByte('[') catch return AnalyticsError.OutOfMemory;
    let i: usize = 0;
    while (i < events.len) : (i += 1) {
        if (i > 0) {
            buf.appendByte(',') catch return AnalyticsError.OutOfMemory;
        }
        try appendEventJson(&buf, events[i]);
    }
    buf.appendByte(']') catch return AnalyticsError.OutOfMemory;
    return buf.toOwnedSlice() catch return AnalyticsError.OutOfMemory;
}

/// Serializes a slice of AnalyticsEvent into NDJSON (one compact JSON object per line).
pub fn encodeBatchNdjson(alloc: std.mem.Allocator, events: []const AnalyticsEvent): ([]u8)! {
    let buf = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < events.len) : (i += 1) {
        try appendEventJson(&buf, events[i]);
        buf.appendByte('\n') catch return AnalyticsError.OutOfMemory;
    }
    return buf.toOwnedSlice() catch return AnalyticsError.OutOfMemory;
}

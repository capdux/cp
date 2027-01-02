// OpenTelemetry-compatible Tracing & Telemetry for AI SDK
// (1:1 port of ai@7.1.1 src/telemetry/*).

import { ManagedVec, OwnedBytes } from "cap:col";
import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, stringifyJson } from "./types.cp";
import { eqlIgnoreCase, generateId, currentTimeMs, appendEscapedJsonString } from "./util.cp";
import { isSensitiveKey, REDACTED_PLACEHOLDER } from "./logger.cp";
const std = @import("std");

pub enum SpanStatusCode {
    Unset,
    Ok,
    Error,
}

pub enum SpanKind {
    Internal,
    Client,
    Server,
    Producer,
    Consumer,
}

pub fn spanStatusName(code: SpanStatusCode): string {
    switch (code) {
        .Unset => return "UNSET",
        .Ok => return "OK",
        .Error => return "ERROR",
    }
}

pub fn spanKindName(kind: SpanKind): string {
    switch (kind) {
        .Internal => return "INTERNAL",
        .Client => return "CLIENT",
        .Server => return "SERVER",
        .Producer => return "PRODUCER",
        .Consumer => return "CONSUMER",
    }
}

pub struct TelemetryMetadataEntry {
    key: string,
    value: JSONValue = JSONValue.nil(),
}

pub struct TelemetrySettings {
    is_enabled: bool = false,
    record_inputs: bool = true,
    record_outputs: bool = true,
    function_id: string = "",
    metadata: []const TelemetryMetadataEntry = [],
}

pub struct SpanAttribute {
    key: string,
    value: JSONValue = JSONValue.nil(),
}

pub struct SpanEvent {
    name: string,
    timestamp_ms: i64 = 0,
    attributes: []const SpanAttribute = [],
}

pub struct SpanContext {
    trace_id: string = "",
    span_id: string = "",
    parent_span_id: string = "",
    trace_flags: u8 = 1,
}

pub struct Span {
    name: string = "",
    kind: SpanKind = .Internal,
    context: SpanContext = SpanContext{},
    start_time_ms: i64 = 0,
    end_time_ms: i64 = 0,
    ended: bool = false,
    status_code: SpanStatusCode = .Unset,
    status_message: string = "",
    attributes: ManagedVec<SpanAttribute> = ManagedVec<SpanAttribute>.init(std.heap.page_allocator),
    events: ManagedVec<SpanEvent> = ManagedVec<SpanEvent>.init(std.heap.page_allocator),

    pub static fn start(
        allocator: std.mem.Allocator,
        name: string,
        kind: SpanKind,
        trace_id: string,
        parent_span_id: string
    ): !Span {
        let tid = if (trace_id.len > 0) trace_id else try generateId(allocator);
        let sid = try generateId(allocator);
        return Span{
            name: name,
            kind: kind,
            context: SpanContext{
                trace_id: tid,
                span_id: sid,
                parent_span_id: parent_span_id,
                trace_flags: 1,
            },
            start_time_ms: currentTimeMs(),
            attributes: ManagedVec<SpanAttribute>.init(allocator),
            events: ManagedVec<SpanEvent>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.attributes.deinit();
        _.events.deinit();
    }

    pub fn setAttribute(*_, allocator: std.mem.Allocator, key: string, value: JSONValue)! {
        let safe_val = if (isSensitiveKey(key)) JSONValue.fromString(REDACTED_PLACEHOLDER) else value;
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            if (strEq(_.attributes.items[i].key, key)) {
                _.attributes.items[i].value = safe_val;
                return;
            }
            i += 1;
        }
        if (_.attributes.buf.len == 0) _.attributes.alloc = allocator;
        try _.attributes.push(SpanAttribute{ key: key, value: safe_val });
    }

    pub fn setStringAttribute(*_, allocator: std.mem.Allocator, key: string, value: string)! {
        try _.setAttribute(allocator, key, JSONValue.fromString(value));
    }

    pub fn setIntAttribute(*_, allocator: std.mem.Allocator, key: string, value: i64)! {
        try _.setAttribute(allocator, key, JSONValue.fromInt(value));
    }

    pub fn setBoolAttribute(*_, allocator: std.mem.Allocator, key: string, value: bool)! {
        try _.setAttribute(allocator, key, JSONValue.fromBool(value));
    }

    pub fn getAttribute(key: string): JSONValue? {
        for (a of _.attributes.items) {
            if (strEq(a.key, key)) return a.value;
        }
        return null;
    }

    pub fn addEvent(*_, allocator: std.mem.Allocator, name: string, attrs: []const SpanAttribute)! {
        if (_.events.buf.len == 0) _.events.alloc = allocator;
        try _.events.push(SpanEvent{
            name: name,
            timestamp_ms: currentTimeMs(),
            attributes: attrs,
        });
    }

    pub fn recordException(*_, allocator: std.mem.Allocator, err_name: string, err_message: string)! {
        _.status_code = .Error;
        _.status_message = err_message;
        let attrs = try unsafe { allocator.alloc(SpanAttribute, 2) };
        attrs[0] = SpanAttribute{ key: "exception.type", value: JSONValue.fromString(err_name) };
        attrs[1] = SpanAttribute{ key: "exception.message", value: JSONValue.fromString(err_message) };
        try _.addEvent(allocator, "exception", attrs);
    }

    pub fn setStatus(*_, code: SpanStatusCode, message: string) {
        _.status_code = code;
        _.status_message = message;
    }

    pub fn end(*_) {
        if (!_.ended) {
            _.end_time_ms = currentTimeMs();
            _.ended = true;
            if (_.status_code == .Unset) {
                _.status_code = .Ok;
            }
        }
    }

    pub fn durationMs(): i64 {
        if (!_.ended) return currentTimeMs() - _.start_time_ms;
        return _.end_time_ms - _.start_time_ms;
    }

    pub fn toOtlpJson(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        try buf.appendSlice("{\"name\":");
        try appendEscapedJsonOwned(&buf, _.name);
        try buf.appendSlice(",\"kind\":");
        try appendEscapedJsonOwned(&buf, spanKindName(_.kind));
        try buf.appendSlice(",\"traceId\":");
        try appendEscapedJsonOwned(&buf, _.context.trace_id);
        try buf.appendSlice(",\"spanId\":");
        try appendEscapedJsonOwned(&buf, _.context.span_id);
        if (_.context.parent_span_id.len > 0) {
            try buf.appendSlice(",\"parentSpanId\":");
            try appendEscapedJsonOwned(&buf, _.context.parent_span_id);
        }
        let timing = try std.fmt.allocPrint(allocator, ",\"startTimeMs\":{d},\"endTimeMs\":{d},\"status\":\"{s}\"", .{
            _.start_time_ms,
            _.end_time_ms,
            spanStatusName(_.status_code),
        });
        defer { unsafe { allocator.free(timing); } }
        try buf.appendSlice(timing);
        try buf.appendSlice(",\"attributes\":{");
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            if (i > 0) try buf.appendByte(',');
            try appendEscapedJsonOwned(&buf, _.attributes.items[i].key);
            try buf.appendByte(':');
            let val_json = try stringifyJson(allocator, _.attributes.items[i].value);
            defer { unsafe { allocator.free(val_json); } }
            try buf.appendSlice(val_json);
            i += 1;
        }
        try buf.appendSlice("}}");
        return try buf.toOwnedSlice();
    }
}

pub struct Tracer {
    service_name: string = "ai-sdk",
    enabled: bool = true,
    spans: ManagedVec<Span> = ManagedVec<Span>.init(std.heap.page_allocator),

    pub static fn init(service_name: string, enabled: bool): Tracer {
        return Tracer{
            service_name: if (service_name.len > 0) service_name else "ai-sdk",
            enabled: enabled,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.spans.items) {
            let mut_s = s;
            mut_s.deinit(allocator);
        }
        _.spans.deinit();
    }

    pub fn startSpan(*_, allocator: std.mem.Allocator, name: string, kind: SpanKind, parent_span_id: string): !Span {
        return try Span.start(allocator, name, kind, "", parent_span_id);
    }

    pub fn recordFinishedSpan(*_, allocator: std.mem.Allocator, span: *Span)! {
        if (!_.enabled) return;
        span.end();
        if (_.spans.buf.len == 0) _.spans.alloc = allocator;
        try _.spans.push(span.*);
    }

    pub fn spanCount(): usize {
        return _.spans.items.len;
    }

    pub fn getSpans(): []const Span {
        return _.spans.items;
    }

    pub fn findSpanByName(name: string): Span? {
        for (s of _.spans.items) {
            if (strEq(s.name, name)) return s;
        }
        return null;
    }

    pub fn exportOtlpJson(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        try buf.appendSlice("{\"resource\":{\"service.name\":");
        try appendEscapedJsonOwned(&buf, _.service_name);
        try buf.appendSlice("},\"spans\":[");
        let i: usize = 0;
        while (i < _.spans.items.len) {
            if (i > 0) try buf.appendByte(',');
            let sj = try _.spans.items[i].toOtlpJson(allocator);
            defer { unsafe { allocator.free(sj); } }
            try buf.appendSlice(sj);
            i += 1;
        }
        try buf.appendSlice("]}");
        return try buf.toOwnedSlice();
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (s of _.spans.items) {
            let mut_s = s;
            mut_s.deinit(allocator);
        }
        _.spans.clearRetainingCapacity();
    }
}

pub fn assembleOperationName(
    allocator: std.mem.Allocator,
    operation_id: string,
    settings: TelemetrySettings
): !string {
    if (settings.function_id.len > 0) {
        return try std.fmt.allocPrint(allocator, "{s} {s}", .{ operation_id, settings.function_id });
    }
    return try unsafe { allocator.dupe(u8, operation_id) };
}

pub fn getBaseTelemetryAttributes(
    allocator: std.mem.Allocator,
    operation_id: string,
    settings: TelemetrySettings
): ![]SpanAttribute {
    let attrs = ManagedVec<SpanAttribute>.init(allocator);

    try attrs.push(SpanAttribute{
        key: "ai.operationId",
        value: JSONValue.fromString(operation_id),
    });
    if (settings.function_id.len > 0) {
        try attrs.push(SpanAttribute{
            key: "ai.telemetry.functionId",
            value: JSONValue.fromString(settings.function_id),
        });
    }
    for (m of settings.metadata) {
        let full_key = try std.fmt.allocPrint(allocator, "ai.telemetry.metadata.{s}", .{m.key});
        let val = if (isSensitiveKey(m.key)) JSONValue.fromString(REDACTED_PLACEHOLDER) else m.value;
        try attrs.push(SpanAttribute{
            key: full_key,
            value: val,
        });
    }
    return try attrs.toOwnedSlice();
}

pub fn selectTelemetryAttributes(
    allocator: std.mem.Allocator,
    settings: TelemetrySettings,
    is_input: bool,
    is_output: bool,
    candidates: []const SpanAttribute
): ![]SpanAttribute {
    if (!settings.is_enabled) return try unsafe { allocator.alloc(SpanAttribute, 0) };
    if (is_input && !settings.record_inputs) return try unsafe { allocator.alloc(SpanAttribute, 0) };
    if (is_output && !settings.record_outputs) return try unsafe { allocator.alloc(SpanAttribute, 0) };

    let out = ManagedVec<SpanAttribute>.init(allocator);
    for (c of candidates) {
        let safe_val = if (isSensitiveKey(c.key)) JSONValue.fromString(REDACTED_PLACEHOLDER) else c.value;
        try out.push(SpanAttribute{ key: c.key, value: safe_val });
    }
    return try out.toOwnedSlice();
}

fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

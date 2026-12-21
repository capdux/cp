// OTLP Protobuf Wire-Format Encoder & Decoder for OpenTelemetry Spans, Metrics, Logs, and Resources.
// Implements standard Protobuf wire types (Varint, Fixed64, LengthDelimited, Fixed32) in pure CP.

import { KeyValue, Value } from "./common.cp";
import { Span, SpanKind, StatusCode } from "./trace_api.cp";
import { LogRecord } from "./logs_api.cp";
import { MetricSnapshot } from "./metrics_instruments.cp";
import { Resource } from "./semconv.cp";

pub err OtlpWireError {
    UnexpectedEof,
    VarintOverflow,
    InvalidWireType,
    LengthExceedsBuffer,
}

// Protobuf wire types
pub const WIRE_VARINT: u32 = 0;
pub const WIRE_FIXED64: u32 = 1;
pub const WIRE_LEN: u32 = 2;
pub const WIRE_FIXED32: u32 = 5;

/// Low-level Protobuf binary writer for OTLP payloads.
pub struct ProtoWriter {
    pub buf: std.ArrayListUnmanaged(u8),

    pub static fn empty(): ProtoWriter {
        return ProtoWriter {
            buf: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(allocator);
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn writeVarint(*_, allocator: std.mem.Allocator, value_in: u64): !void {
        let v: u64 = value_in;
        while (v >= 0x80) {
            try _.buf.append(allocator, @as(u8, @truncate((v & 0x7f) | 0x80)));
            v >>= 7;
        }
        try _.buf.append(allocator, @as(u8, @truncate(v)));
    }

    pub fn writeTag(*_, allocator: std.mem.Allocator, field_number: u32, wire_type: u32): !void {
        let tag: u64 = (@as(u64, field_number) << 3) | @as(u64, wire_type);
        try _.writeVarint(allocator, tag);
    }

    pub fn writeFixed64(*_, allocator: std.mem.Allocator, value: u64): !void {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let shift: u6 = @as(u6, @truncate(i * 8));
            try _.buf.append(allocator, @as(u8, @truncate(value >> shift)));
        }
    }

    pub fn writeFixed64Field(*_, allocator: std.mem.Allocator, field_number: u32, value: u64): !void {
        try _.writeTag(allocator, field_number, WIRE_FIXED64);
        try _.writeFixed64(allocator, value);
    }

    pub fn writeDoubleField(*_, allocator: std.mem.Allocator, field_number: u32, value: f64): !void {
        let bits: u64 = @bitCast(value);
        try _.writeFixed64Field(allocator, field_number, bits);
    }

    pub fn writeVarintField(*_, allocator: std.mem.Allocator, field_number: u32, value: u64): !void {
        try _.writeTag(allocator, field_number, WIRE_VARINT);
        try _.writeVarint(allocator, value);
    }

    pub fn writeBoolField(*_, allocator: std.mem.Allocator, field_number: u32, value: bool): !void {
        try _.writeVarintField(allocator, field_number, if (value) { @as(u64, 1) } else { @as(u64, 0) });
    }

    pub fn writeBytesField(*_, allocator: std.mem.Allocator, field_number: u32, data: []const u8): !void {
        try _.writeTag(allocator, field_number, WIRE_LEN);
        try _.writeVarint(allocator, @as(u64, data.len));
        try _.buf.appendSlice(allocator, data);
    }

    pub fn writeStringField(*_, allocator: std.mem.Allocator, field_number: u32, s: string): !void {
        try _.writeBytesField(allocator, field_number, s);
    }
}

/// Decoded Protobuf field tag `(field_number, wire_type)`.
pub struct ProtoTag {
    pub field_number: u32,
    pub wire_type: u32,
}

/// Low-level Protobuf binary reader for verifying and parsing OTLP payloads.
pub struct ProtoReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(data: []const u8): ProtoReader {
        return ProtoReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readVarint(*_): OtlpWireError!u64 {
        let result: u64 = 0;
        let shift: u6 = 0;
        let steps: usize = 0;
        while (steps < 10) : (steps += 1) {
            if (_.pos >= _.data.len) {
                return OtlpWireError.UnexpectedEof;
            }
            let b: u8 = _.data[_.pos];
            _.pos += 1;
            result |= (@as(u64, b & 0x7f) << shift);
            if ((b & 0x80) == 0) {
                return result;
            }
            if (shift >= 63) {
                return OtlpWireError.VarintOverflow;
            }
            shift += 7;
        }
        return OtlpWireError.VarintOverflow;
    }

    pub fn readTag(*_): OtlpWireError!ProtoTag {
        let raw: u64 = try _.readVarint();
        return ProtoTag {
            field_number: @as(u32, @truncate(raw >> 3)),
            wire_type: @as(u32, @truncate(raw & 0x7)),
        };
    }

    pub fn readFixed64(*_): OtlpWireError!u64 {
        if (_.pos + 8 > _.data.len) {
            return OtlpWireError.UnexpectedEof;
        }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let shift: u6 = @as(u6, @truncate(i * 8));
            v |= (@as(u64, _.data[_.pos + i]) << shift);
        }
        _.pos += 8;
        return v;
    }

    pub fn readBytes(*_): OtlpWireError![]const u8 {
        let len_u64: u64 = try _.readVarint();
        let len: usize = @as(usize, @intCast(len_u64));
        if (_.pos + len > _.data.len) {
            return OtlpWireError.LengthExceedsBuffer;
        }
        let slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    pub fn skipField(*_, wire_type: u32): OtlpWireError!void {
        if (wire_type == WIRE_VARINT) {
            * = try _.readVarint();
            return;
        }
        if (wire_type == WIRE_FIXED64) {
            * = try _.readFixed64();
            return;
        }
        if (wire_type == WIRE_LEN) {
            * = try _.readBytes();
            return;
        }
        if (wire_type == WIRE_FIXED32) {
            if (_.pos + 4 > _.data.len) { return OtlpWireError.UnexpectedEof; }
            _.pos += 4;
            return;
        }
        return OtlpWireError.InvalidWireType;
    }
}

/// Encode an OpenTelemetry `KeyValue` into OTLP `common.v1.KeyValue` protobuf bytes.
pub fn encodeKeyValueProto(allocator: std.mem.Allocator, kv: KeyValue): ![]u8 {
    let val_w = ProtoWriter.empty();
    defer val_w.deinit(allocator);
    match (kv.value.kind) {
        .String => try val_w.writeStringField(allocator, 1, kv.value.str_val),
        .Bool => try val_w.writeBoolField(allocator, 2, kv.value.bool_val),
        .I64 => try val_w.writeVarintField(allocator, 3, @bitCast(kv.value.i64_val)),
        .F64 => try val_w.writeDoubleField(allocator, 4, kv.value.f64_val),
        else => try val_w.writeStringField(allocator, 1, ""),
    }

    let kv_w = ProtoWriter.empty();
    errdefer kv_w.deinit(allocator);
    try kv_w.writeStringField(allocator, 1, kv.key.name);
    try kv_w.writeBytesField(allocator, 2, val_w.asSlice());
    return try kv_w.toOwnedSlice(allocator);
}

fn spanKindToOtlpProto(kind: SpanKind): u64 {
    match (kind) {
        .Internal => return 1,
        .Server => return 2,
        .Client => return 3,
        .Producer => return 4,
        .Consumer => return 5,
    }
}

fn statusCodeToOtlpProto(code: StatusCode): u64 {
    match (code) {
        .Unset => return 0,
        .Ok => return 1,
        .Error => return 2,
    }
}

/// Encode an OpenTelemetry `Span` into OTLP `trace.v1.Span` protobuf binary format.
pub fn encodeSpanProto(allocator: std.mem.Allocator, span: Span): ![]u8 {
    let w = ProtoWriter.empty();
    errdefer w.deinit(allocator);

    // field 1: trace_id (bytes)
    try w.writeBytesField(allocator, 1, &span.span_context.trace_id.bytes);
    // field 2: span_id (bytes)
    try w.writeBytesField(allocator, 2, &span.span_context.span_id.bytes);
    // field 4: parent_span_id (bytes, if valid)
    if (span.parent_span_id.isValid()) {
        try w.writeBytesField(allocator, 4, &span.parent_span_id.bytes);
    }
    // field 5: name (string)
    try w.writeStringField(allocator, 5, span.name);
    // field 6: kind (enum varint)
    try w.writeVarintField(allocator, 6, spanKindToOtlpProto(span.kind));
    // field 7: start_time_unix_nano (fixed64)
    try w.writeFixed64Field(allocator, 7, span.start_time_ns);
    // field 8: end_time_unix_nano (fixed64)
    try w.writeFixed64Field(allocator, 8, span.end_time_ns);
    // field 9: attributes (repeated KeyValue)
    let i: usize = 0;
    while (i < span.attributes.items.items.len) : (i += 1) {
        let kv_bytes = try encodeKeyValueProto(allocator, span.attributes.items.items[i]);
        defer { unsafe { allocator.free(kv_bytes); } }
        try w.writeBytesField(allocator, 9, kv_bytes);
    }
    // field 15: status (Status message)
    let st_w = ProtoWriter.empty();
    defer st_w.deinit(allocator);
    if (span.status.description.len > 0) {
        try st_w.writeStringField(allocator, 2, span.status.description);
    }
    try st_w.writeVarintField(allocator, 3, statusCodeToOtlpProto(span.status.code));
    try w.writeBytesField(allocator, 15, st_w.asSlice());

    return try w.toOwnedSlice(allocator);
}

/// Encode an OpenTelemetry `Resource` into OTLP `resource.v1.Resource` protobuf binary format.
pub fn encodeResourceProto(allocator: std.mem.Allocator, res: Resource): ![]u8 {
    let w = ProtoWriter.empty();
    errdefer w.deinit(allocator);
    let i: usize = 0;
    while (i < res.attributes.items.items.len) : (i += 1) {
        let kv_bytes = try encodeKeyValueProto(allocator, res.attributes.items.items[i]);
        defer { unsafe { allocator.free(kv_bytes); } }
        try w.writeBytesField(allocator, 1, kv_bytes);
    }
    return try w.toOwnedSlice(allocator);
}

/// Encode an OpenTelemetry `LogRecord` into OTLP `logs.v1.LogRecord` protobuf binary format.
pub fn encodeLogRecordProto(allocator: std.mem.Allocator, rec: LogRecord): ![]u8 {
    let w = ProtoWriter.empty();
    errdefer w.deinit(allocator);
    // field 1: time_unix_nano (fixed64)
    try w.writeFixed64Field(allocator, 1, rec.timestamp_ns);
    // field 2: severity_number (varint)
    if (sev := rec.severity_number) {
        try w.writeVarintField(allocator, 2, @as(u64, sev.number()));
    }
    // field 3: severity_text (string)
    if (st := rec.severity_text) {
        try w.writeStringField(allocator, 3, st);
    }
    // field 5: body (AnyValue)
    let bw = ProtoWriter.empty();
    defer bw.deinit(allocator);
    match (rec.body.kind) {
        .String => try bw.writeStringField(allocator, 1, rec.body.str_val),
        .Boolean => try bw.writeBoolField(allocator, 2, rec.body.bool_val),
        .Int => try bw.writeVarintField(allocator, 3, @bitCast(rec.body.int_val)),
        .Double => try bw.writeDoubleField(allocator, 4, rec.body.double_val),
        .Bytes => try bw.writeBytesField(allocator, 7, rec.body.bytes_val),
        .Empty => {},
    }
    if (bw.buf.items.len > 0) {
        try w.writeBytesField(allocator, 5, bw.asSlice());
    }
    // field 11: observed_time_unix_nano (fixed64)
    try w.writeFixed64Field(allocator, 11, rec.observed_timestamp_ns);
    return try w.toOwnedSlice(allocator);
}

/// Encode a `MetricSnapshot` into a compact OTLP-style metric protobuf message.
pub fn encodeMetricSnapshotProto(allocator: std.mem.Allocator, snap: MetricSnapshot): ![]u8 {
    let w = ProtoWriter.empty();
    errdefer w.deinit(allocator);
    try w.writeStringField(allocator, 1, snap.name);
    try w.writeStringField(allocator, 2, snap.description);
    try w.writeStringField(allocator, 3, snap.unit);
    try w.writeFixed64Field(allocator, 4, snap.timestamp_ns);
    try w.writeDoubleField(allocator, 5, snap.scalar_f64);
    try w.writeVarintField(allocator, 6, snap.count);
    return try w.toOwnedSlice(allocator);
}

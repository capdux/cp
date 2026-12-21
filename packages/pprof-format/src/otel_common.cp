// OpenTelemetry Common, Resource, and Profile table entry protobuf codecs (dist/esm/otel.js part 1)
const std = @import("std");
import {
    K_TYPE_VARINT,
    K_TYPE_FIXED64,
    K_TYPE_LENGTH_DELIM,
    EncodeContext,
    FieldReader,
    measureTag,
    varintLengthU64,
    decodeVarintU64,
    decodeVarintI64,
    decodeFixed64,
    decodeDouble,
    decodePackedU64,
    decodePackedI64,
    decodePackedFixed64,
    measureU64Field,
    encodeU64Field,
    measureI64Field,
    encodeI64Field,
    measureBoolField,
    encodeBoolField,
    measureDoubleField,
    encodeDoubleField,
    measureBytesField,
    encodeBytesField,
    measureStringField,
    encodeStringField,
    measurePackedU64Field,
    encodePackedU64Field,
    measurePackedI64Field,
    encodePackedI64Field,
    measurePackedFixed64Field,
    encodePackedFixed64Field,
    measureSubmessage,
    encodeSubmessageHeader,
    verifyEncodedLength,
} from "./protobuf.cp";

/// OpenTelemetry `AnyValue` oneof payload (fields 1..7).
pub union(enum) AnyValue {
    empty_val: void,
    string_value: []u8,
    bool_value: bool,
    int_value: i64,
    double_value: f64,
    bytes_value: []u8,

    pub static fn fromString(s: []u8): AnyValue { return AnyValue { string_value: s }; }
    pub static fn fromBool(b: bool): AnyValue { return AnyValue { bool_value: b }; }
    pub static fn fromInt(v: i64): AnyValue { return AnyValue { int_value: v }; }
    pub static fn fromDouble(v: f64): AnyValue { return AnyValue { double_value: v }; }
    pub static fn fromBytes(b: []u8): AnyValue { return AnyValue { bytes_value: b }; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .string_value => |s| unsafe { alloc.free(s) },
            .bytes_value => |b| unsafe { alloc.free(b) },
            else => {},
        }
    }

    pub fn measure(): usize {
        return switch (_) {
            .empty_val => 0,
            .string_value => |s| measureStringField(1, s, true),
            .bool_value => |b| measureBoolField(2, b, true),
            .int_value => |v| measureI64Field(3, v, true),
            .double_value => |d| measureDoubleField(4, d, true),
            .bytes_value => |b| measureBytesField(7, b, true),
        };
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        return switch (_) {
            .empty_val => offset,
            .string_value => |s| encodeStringField(buf, offset, 1, s, true),
            .bool_value => |b| encodeBoolField(buf, offset, 2, b, true),
            .int_value => |v| encodeI64Field(buf, offset, 3, v, true),
            .double_value => |d| encodeDoubleField(buf, offset, 4, d, true),
            .bytes_value => |b| encodeBytesField(buf, offset, 7, b, true),
        };
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !AnyValue {
        let av: AnyValue = .empty_val;
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                av.deinit(alloc);
                av = AnyValue.fromString(try unsafe { alloc.dupe(u8, buf[span.start..span.end]) });
            } else if (span.field == 2 && span.wire_type == K_TYPE_VARINT) {
                av.deinit(alloc);
                const dv = try decodeVarintU64(buf, span.start, span.end);
                av = AnyValue.fromBool(dv.value != 0);
            } else if (span.field == 3 && span.wire_type == K_TYPE_VARINT) {
                av.deinit(alloc);
                av = AnyValue.fromInt(try decodeVarintI64(buf, span.start, span.end));
            } else if (span.field == 4 && span.wire_type == K_TYPE_FIXED64) {
                av.deinit(alloc);
                av = AnyValue.fromDouble(try decodeDouble(buf, span.start, span.end));
            } else if (span.field == 7 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                av.deinit(alloc);
                av = AnyValue.fromBytes(try unsafe { alloc.dupe(u8, buf[span.start..span.end]) });
            }
        }
        return av;
    }
}

/// OpenTelemetry `KeyValue` message (field 1: key, field 2: value).
pub struct KeyValue {
    pub key: []u8,
    pub value: AnyValue,

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, value: AnyValue): !KeyValue {
        return KeyValue {
            key: try unsafe { alloc.dupe(u8, key) },
            value: value,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        _.value.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = measureStringField(1, _.key, false);
        const val_len = _.value.measure();
        if (val_len > 0 || _.value != .empty_val) {
            total += try measureSubmessage(2, val_len, ctx);
        }
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeStringField(buf, offset, 1, _.key, false);
        if (_.value != .empty_val) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = _.value.encodeToBuffer(buf, pos);
        }
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !KeyValue {
        let kv = KeyValue {
            key: try unsafe { alloc.dupe(u8, "") },
            value: .empty_val,
        };
        errdefer kv.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(kv.key); }
                kv.key = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                kv.value.deinit(alloc);
                kv.value = try AnyValue.decode(alloc, buf, span.start, span.end);
            }
        }
        return kv;
    }
}

/// OpenTelemetry `KeyValueAndUnit` (field 1: key_strindex, field 2: value, field 3: unit_strindex).
pub struct KeyValueAndUnit {
    pub key_strindex: i64 = 0,
    pub value: AnyValue = .empty_val,
    pub unit_strindex: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = measureI64Field(1, _.key_strindex, false);
        if (_.value != .empty_val) {
            total += try measureSubmessage(2, _.value.measure(), ctx);
        }
        total += measureI64Field(3, _.unit_strindex, false);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeI64Field(buf, offset, 1, _.key_strindex, false);
        if (_.value != .empty_val) {
            pos = try encodeSubmessageHeader(buf, pos, 2, ctx);
            pos = _.value.encodeToBuffer(buf, pos);
        }
        pos = encodeI64Field(buf, pos, 3, _.unit_strindex, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !KeyValueAndUnit {
        let kvu = KeyValueAndUnit {};
        errdefer kvu.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_VARINT) {
                kvu.key_strindex = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                kvu.value.deinit(alloc);
                kvu.value = try AnyValue.decode(alloc, buf, span.start, span.end);
            } else if (span.field == 3 && span.wire_type == K_TYPE_VARINT) {
                kvu.unit_strindex = try decodeVarintI64(buf, span.start, span.end);
            }
        }
        return kvu;
    }
}

/// OpenTelemetry `EntityRef` (fields 1..4).
pub struct EntityRef {
    pub schema_url: []u8,
    pub entity_type: []u8,
    pub id_keys: std.ArrayListUnmanaged([]u8),
    pub description_keys: std.ArrayListUnmanaged([]u8),

    pub static fn init(alloc: std.mem.Allocator): !EntityRef {
        return EntityRef {
            schema_url: try unsafe { alloc.dupe(u8, "") },
            entity_type: try unsafe { alloc.dupe(u8, "") },
            id_keys: std.ArrayListUnmanaged([]u8).empty,
            description_keys: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.schema_url); }
        unsafe { alloc.free(_.entity_type); }
        for (k of _.id_keys.items) unsafe { alloc.free(k); }
        _.id_keys.deinit(alloc);
        for (k of _.description_keys.items) unsafe { alloc.free(k); }
        _.description_keys.deinit(alloc);
    }

    pub fn measure(): usize {
        let total = measureStringField(1, _.schema_url, false) + measureStringField(2, _.entity_type, false);
        for (k of _.id_keys.items) total += measureStringField(3, k, true);
        for (k of _.description_keys.items) total += measureStringField(4, k, true);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeStringField(buf, offset, 1, _.schema_url, false);
        pos = encodeStringField(buf, pos, 2, _.entity_type, false);
        for (k of _.id_keys.items) pos = encodeStringField(buf, pos, 3, k, true);
        for (k of _.description_keys.items) pos = encodeStringField(buf, pos, 4, k, true);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !EntityRef {
        let er = try EntityRef.init(alloc);
        errdefer er.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) {
                unsafe { alloc.free(er.schema_url); }
                er.schema_url = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 2) {
                unsafe { alloc.free(er.entity_type); }
                er.entity_type = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 3) {
                try er.id_keys.append(alloc, try unsafe { alloc.dupe(u8, buf[span.start..span.end]) });
            } else if (span.field == 4) {
                try er.description_keys.append(alloc, try unsafe { alloc.dupe(u8, buf[span.start..span.end]) });
            }
        }
        return er;
    }
}

/// OpenTelemetry `InstrumentationScope` (fields 1..4).
pub struct InstrumentationScope {
    pub name: []u8,
    pub version: []u8,
    pub attributes: std.ArrayListUnmanaged(KeyValue),
    pub dropped_attributes_count: u64,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, version: []const u8): !InstrumentationScope {
        return InstrumentationScope {
            name: try unsafe { alloc.dupe(u8, name) },
            version: try unsafe { alloc.dupe(u8, version) },
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
            dropped_attributes_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.version); }
        for (i of 0.._.attributes.items.len) _.attributes.items[i].deinit(alloc);
        _.attributes.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = measureStringField(1, _.name, false) + measureStringField(2, _.version, false);
        for (i of 0.._.attributes.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub_len = try _.attributes.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub_len;
            total += measureTag(3) + varintLengthU64(@intCast(sub_len)) + sub_len;
        }
        total += measureU64Field(4, _.dropped_attributes_count, false);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeStringField(buf, offset, 1, _.name, false);
        pos = encodeStringField(buf, pos, 2, _.version, false);
        for (i of 0.._.attributes.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 3, ctx);
            pos = try _.attributes.items[i].encodeToBuffer(buf, pos, ctx);
        }
        pos = encodeU64Field(buf, pos, 4, _.dropped_attributes_count, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !InstrumentationScope {
        let sc = try InstrumentationScope.init(alloc, "", "");
        errdefer sc.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(sc.name); }
                sc.name = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 2 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                unsafe { alloc.free(sc.version); }
                sc.version = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 3 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try sc.attributes.append(alloc, try KeyValue.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 4 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                sc.dropped_attributes_count = dv.value;
            }
        }
        return sc;
    }
}

/// OpenTelemetry `Resource` (fields 1..3).
pub struct Resource {
    pub attributes: std.ArrayListUnmanaged(KeyValue),
    pub dropped_attributes_count: u64,
    pub entity_refs: std.ArrayListUnmanaged(EntityRef),

    pub static fn init(): Resource {
        return Resource {
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
            dropped_attributes_count: 0,
            entity_refs: std.ArrayListUnmanaged(EntityRef).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.attributes.items.len) _.attributes.items[i].deinit(alloc);
        _.attributes.deinit(alloc);
        for (i of 0.._.entity_refs.items.len) _.entity_refs.items[i].deinit(alloc);
        _.entity_refs.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total: usize = 0;
        for (i of 0.._.attributes.items.len) {
            const slot = ctx.lengths.items.len;
            try ctx.pushLen(0);
            const sub_len = try _.attributes.items[i].measure(ctx);
            ctx.lengths.items[slot] = sub_len;
            total += measureTag(1) + varintLengthU64(@intCast(sub_len)) + sub_len;
        }
        total += measureU64Field(2, _.dropped_attributes_count, false);
        for (i of 0.._.entity_refs.items.len) {
            total += try measureSubmessage(3, _.entity_refs.items[i].measure(), ctx);
        }
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = offset;
        for (i of 0.._.attributes.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 1, ctx);
            pos = try _.attributes.items[i].encodeToBuffer(buf, pos, ctx);
        }
        pos = encodeU64Field(buf, pos, 2, _.dropped_attributes_count, false);
        for (i of 0.._.entity_refs.items.len) {
            pos = try encodeSubmessageHeader(buf, pos, 3, ctx);
            pos = _.entity_refs.items[i].encodeToBuffer(buf, pos);
        }
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !Resource {
        let r = Resource.init();
        errdefer r.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try r.attributes.append(alloc, try KeyValue.decode(alloc, buf, span.start, span.end));
            } else if (span.field == 2 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                r.dropped_attributes_count = dv.value;
            } else if (span.field == 3 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try r.entity_refs.append(alloc, try EntityRef.decode(alloc, buf, span.start, span.end));
            }
        }
        return r;
    }
}

/// OpenTelemetry `AggregationTemporality` enum.
pub enum AggregationTemporality : u32 {
    unspecified = 0,
    delta = 1,
    cumulative = 2,
}

/// OpenTelemetry `ValueType` (field 1: type_strindex, field 2: unit_strindex, field 3: aggregation_temporality).
pub struct OtelValueType {
    pub type_strindex: i64 = 0,
    pub unit_strindex: i64 = 0,
    pub aggregation_temporality: u32 = 0,

    pub fn measure(): usize {
        return measureI64Field(1, _.type_strindex, false) +
            measureI64Field(2, _.unit_strindex, false) +
            measureU64Field(3, _.aggregation_temporality, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.type_strindex, false);
        pos = encodeI64Field(buf, pos, 2, _.unit_strindex, false);
        pos = encodeU64Field(buf, pos, 3, _.aggregation_temporality, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !OtelValueType {
        let vt = OtelValueType {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            if (span.field == 1) {
                vt.type_strindex = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2) {
                vt.unit_strindex = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 3) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                vt.aggregation_temporality = @intCast(dv.value);
            }
        }
        return vt;
    }
}

/// OpenTelemetry `Link` (field 1: trace_id, field 2: span_id).
pub struct OtelLink {
    pub trace_id: []u8,
    pub span_id: []u8,

    pub static fn init(alloc: std.mem.Allocator, trace_id: []const u8, span_id: []const u8): !OtelLink {
        return OtelLink {
            trace_id: try unsafe { alloc.dupe(u8, trace_id) },
            span_id: try unsafe { alloc.dupe(u8, span_id) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.trace_id); }
        unsafe { alloc.free(_.span_id); }
    }

    pub fn measure(): usize {
        return measureBytesField(1, _.trace_id, false) + measureBytesField(2, _.span_id, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeBytesField(buf, offset, 1, _.trace_id, false);
        pos = encodeBytesField(buf, pos, 2, _.span_id, false);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelLink {
        let lnk = try OtelLink.init(alloc, "", "");
        errdefer lnk.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_LENGTH_DELIM) continue;
            if (span.field == 1) {
                unsafe { alloc.free(lnk.trace_id); }
                lnk.trace_id = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            } else if (span.field == 2) {
                unsafe { alloc.free(lnk.span_id); }
                lnk.span_id = try unsafe { alloc.dupe(u8, buf[span.start..span.end]) };
            }
        }
        return lnk;
    }
}

/// OpenTelemetry `Line` (field 1: function_index, field 2: line, field 3: column).
pub struct OtelLine {
    pub function_index: i64 = 0,
    pub line: i64 = 0,
    pub column: i64 = 0,

    pub fn measure(): usize {
        return measureI64Field(1, _.function_index, false) +
            measureI64Field(2, _.line, false) +
            measureI64Field(3, _.column, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.function_index, false);
        pos = encodeI64Field(buf, pos, 2, _.line, false);
        pos = encodeI64Field(buf, pos, 3, _.column, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !OtelLine {
        let ln = OtelLine {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            if (span.field == 1) ln.function_index = try decodeVarintI64(buf, span.start, span.end)
            else if (span.field == 2) ln.line = try decodeVarintI64(buf, span.start, span.end)
            else if (span.field == 3) ln.column = try decodeVarintI64(buf, span.start, span.end);
        }
        return ln;
    }
}

/// OpenTelemetry `Function` (fields 1..4).
pub struct OtelFunction {
    pub name_strindex: i64 = 0,
    pub system_name_strindex: i64 = 0,
    pub filename_strindex: i64 = 0,
    pub start_line: i64 = 0,

    pub fn measure(): usize {
        return measureI64Field(1, _.name_strindex, false) +
            measureI64Field(2, _.system_name_strindex, false) +
            measureI64Field(3, _.filename_strindex, false) +
            measureI64Field(4, _.start_line, false);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize): usize {
        let pos = encodeI64Field(buf, offset, 1, _.name_strindex, false);
        pos = encodeI64Field(buf, pos, 2, _.system_name_strindex, false);
        pos = encodeI64Field(buf, pos, 3, _.filename_strindex, false);
        pos = encodeI64Field(buf, pos, 4, _.start_line, false);
        return pos;
    }

    pub static fn decode(buf: []const u8, start: usize, end: usize): !OtelFunction {
        let f = OtelFunction {};
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.wire_type != K_TYPE_VARINT) continue;
            if (span.field == 1) f.name_strindex = try decodeVarintI64(buf, span.start, span.end)
            else if (span.field == 2) f.system_name_strindex = try decodeVarintI64(buf, span.start, span.end)
            else if (span.field == 3) f.filename_strindex = try decodeVarintI64(buf, span.start, span.end)
            else if (span.field == 4) f.start_line = try decodeVarintI64(buf, span.start, span.end);
        }
        return f;
    }
}

/// OpenTelemetry `Mapping` (fields 1..5).
pub struct OtelMapping {
    pub memory_start: u64 = 0,
    pub memory_limit: u64 = 0,
    pub file_offset: u64 = 0,
    pub filename_strindex: i64 = 0,
    pub attribute_indices: std.ArrayListUnmanaged(i64),

    pub static fn init(): OtelMapping {
        return OtelMapping {
            attribute_indices: std.ArrayListUnmanaged(i64).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attribute_indices.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        return measureU64Field(1, _.memory_start, false) +
            measureU64Field(2, _.memory_limit, false) +
            measureU64Field(3, _.file_offset, false) +
            measureI64Field(4, _.filename_strindex, false) +
            (try measurePackedI64Field(5, _.attribute_indices.items, ctx));
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeU64Field(buf, offset, 1, _.memory_start, false);
        pos = encodeU64Field(buf, pos, 2, _.memory_limit, false);
        pos = encodeU64Field(buf, pos, 3, _.file_offset, false);
        pos = encodeI64Field(buf, pos, 4, _.filename_strindex, false);
        pos = try encodePackedI64Field(buf, pos, 5, _.attribute_indices.items, ctx);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelMapping {
        let m = OtelMapping.init();
        errdefer m.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                m.memory_start = dv.value;
            } else if (span.field == 2 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                m.memory_limit = dv.value;
            } else if (span.field == 3 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                m.file_offset = dv.value;
            } else if (span.field == 4 && span.wire_type == K_TYPE_VARINT) {
                m.filename_strindex = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 5) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &m.attribute_indices);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try m.attribute_indices.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            }
        }
        return m;
    }
}

/// OpenTelemetry `Location` (fields 1..4).
pub struct OtelLocation {
    pub mapping_index: i64 = 0,
    pub address: u64 = 0,
    pub lines: std.ArrayListUnmanaged(OtelLine),
    pub attribute_indices: std.ArrayListUnmanaged(i64),

    pub static fn init(): OtelLocation {
        return OtelLocation {
            lines: std.ArrayListUnmanaged(OtelLine).empty,
            attribute_indices: std.ArrayListUnmanaged(i64).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lines.deinit(alloc);
        _.attribute_indices.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        let total = measureI64Field(1, _.mapping_index, false) + measureU64Field(2, _.address, false);
        for (ln of _.lines.items) total += try measureSubmessage(3, ln.measure(), ctx);
        total += try measurePackedI64Field(4, _.attribute_indices.items, ctx);
        return total;
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeI64Field(buf, offset, 1, _.mapping_index, false);
        pos = encodeU64Field(buf, pos, 2, _.address, false);
        for (ln of _.lines.items) {
            pos = try encodeSubmessageHeader(buf, pos, 3, ctx);
            pos = ln.encodeToBuffer(buf, pos);
        }
        pos = try encodePackedI64Field(buf, pos, 4, _.attribute_indices.items, ctx);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelLocation {
        let loc = OtelLocation.init();
        errdefer loc.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_VARINT) {
                loc.mapping_index = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2 && span.wire_type == K_TYPE_VARINT) {
                const dv = try decodeVarintU64(buf, span.start, span.end);
                loc.address = dv.value;
            } else if (span.field == 3 && span.wire_type == K_TYPE_LENGTH_DELIM) {
                try loc.lines.append(alloc, try OtelLine.decode(buf, span.start, span.end));
            } else if (span.field == 4) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &loc.attribute_indices);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try loc.attribute_indices.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            }
        }
        return loc;
    }
}

/// OpenTelemetry `Stack` (field 1: location_indices).
pub struct OtelStack {
    pub location_indices: std.ArrayListUnmanaged(i64),

    pub static fn init(): OtelStack {
        return OtelStack { location_indices: std.ArrayListUnmanaged(i64).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.location_indices.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        return try measurePackedI64Field(1, _.location_indices.items, ctx);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        return try encodePackedI64Field(buf, offset, 1, _.location_indices.items, ctx);
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelStack {
        let st = OtelStack.init();
        errdefer st.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &st.location_indices);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try st.location_indices.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            }
        }
        return st;
    }
}

/// OpenTelemetry `Sample` (fields 1..5).
pub struct OtelSample {
    pub stack_index: i64 = 0,
    pub values: std.ArrayListUnmanaged(i64),
    pub attribute_indices: std.ArrayListUnmanaged(i64),
    pub link_index: i64 = 0,
    pub timestamps_unix_nano: std.ArrayListUnmanaged(u64),

    pub static fn init(): OtelSample {
        return OtelSample {
            values: std.ArrayListUnmanaged(i64).empty,
            attribute_indices: std.ArrayListUnmanaged(i64).empty,
            timestamps_unix_nano: std.ArrayListUnmanaged(u64).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.values.deinit(alloc);
        _.attribute_indices.deinit(alloc);
        _.timestamps_unix_nano.deinit(alloc);
    }

    pub fn measure(ctx: *EncodeContext): !usize {
        return measureI64Field(1, _.stack_index, false) +
            (try measurePackedI64Field(2, _.values.items, ctx)) +
            (try measurePackedI64Field(3, _.attribute_indices.items, ctx)) +
            measureI64Field(4, _.link_index, false) +
            measurePackedFixed64Field(5, _.timestamps_unix_nano.items);
    }

    pub fn encodeToBuffer(buf: []u8, offset: usize, ctx: *EncodeContext): !usize {
        let pos = encodeI64Field(buf, offset, 1, _.stack_index, false);
        pos = try encodePackedI64Field(buf, pos, 2, _.values.items, ctx);
        pos = try encodePackedI64Field(buf, pos, 3, _.attribute_indices.items, ctx);
        pos = encodeI64Field(buf, pos, 4, _.link_index, false);
        pos = encodePackedFixed64Field(buf, pos, 5, _.timestamps_unix_nano.items);
        return pos;
    }

    pub static fn decode(alloc: std.mem.Allocator, buf: []const u8, start: usize, end: usize): !OtelSample {
        let s = OtelSample.init();
        errdefer s.deinit(alloc);
        let reader = FieldReader.init(buf, start, end);
        while (span := try reader.next()) {
            if (span.field == 1 && span.wire_type == K_TYPE_VARINT) {
                s.stack_index = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 2) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &s.values);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try s.values.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            } else if (span.field == 3) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedI64(alloc, buf, span.start, span.end, &s.attribute_indices);
                } else if (span.wire_type == K_TYPE_VARINT) {
                    try s.attribute_indices.append(alloc, try decodeVarintI64(buf, span.start, span.end));
                }
            } else if (span.field == 4 && span.wire_type == K_TYPE_VARINT) {
                s.link_index = try decodeVarintI64(buf, span.start, span.end);
            } else if (span.field == 5) {
                if (span.wire_type == K_TYPE_LENGTH_DELIM) {
                    try decodePackedFixed64(alloc, buf, span.start, span.end, &s.timestamps_unix_nano);
                } else if (span.wire_type == K_TYPE_FIXED64) {
                    try s.timestamps_unix_nano.append(alloc, try decodeFixed64(buf, span.start, span.end));
                }
            }
        }
        return s;
    }
}

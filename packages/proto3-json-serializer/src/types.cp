// Core AST, schema descriptors, and JSON/Proto value types for proto3-json-serializer
import { strEq } from "cap:ascii";
const std = @import("std");

pub err Proto3Error {
    InvalidDuration, InvalidTimestamp, InvalidFieldMask, InvalidBase64,
    InvalidEnumValue, InvalidWrapper, InvalidValue, InvalidAny,
    UnknownType, TypeMismatch, MissingType, OutOfMemory,
}

pub enum JsonKind { null_val, bool_val, number_val, string_val, array_val, object_val }

pub struct JsonField {
    pub key: []const u8,
    pub value: JsonValue,
}

pub const EMPTY_JSON_VALUES: [0]JsonValue = [];
pub const EMPTY_JSON_FIELDS: [0]JsonField = [];

pub struct JsonValue {
    pub kind: JsonKind,
    pub bool_v: bool = false,
    pub num_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub arr_v: []const JsonValue = &EMPTY_JSON_VALUES,
    pub obj_v: []const JsonField = &EMPTY_JSON_FIELDS,

    pub static fn nullVal(): JsonValue { return JsonValue{ .kind = JsonKind.null_val }; }
    pub static fn boolVal(v: bool): JsonValue { return JsonValue{ .kind = JsonKind.bool_val, .bool_v = v }; }
    pub static fn numVal(v: f64): JsonValue { return JsonValue{ .kind = JsonKind.number_val, .num_v = v }; }
    pub static fn strVal(v: []const u8): JsonValue { return JsonValue{ .kind = JsonKind.string_val, .str_v = v }; }
    pub static fn arrayVal(items: []const JsonValue): JsonValue { return JsonValue{ .kind = JsonKind.array_val, .arr_v = items }; }
    pub static fn objectVal(fields: []const JsonField): JsonValue { return JsonValue{ .kind = JsonKind.object_val, .obj_v = fields }; }

    pub fn get(key: []const u8): JsonValue? {
        if (_.kind != JsonKind.object_val) return null;
        for (f of _.obj_v) { if (strEq(f.key, key)) return f.value; }
        return null;
    }
}

pub enum ProtoFieldKind {
    double_t, float_t, int32_t, int64_t, uint32_t, uint64_t,
    sint32_t, sint64_t, fixed32_t, fixed64_t, sfixed32_t, sfixed64_t,
    bool_t, string_t, bytes_t, enum_t, message_t,
}

pub struct EnumEntry {
    pub name: []const u8,
    pub id: i32,
}

pub struct ProtoEnumType {
    pub full_name: []const u8,
    pub entries: []const EnumEntry,

    pub fn nameById(id: i32): ([]const u8)? {
        for (e of _.entries) {
            if (e.id == id) return e.name;
        }
        return null;
    }

    pub fn idByName(name: []const u8): i32? {
        for (e of _.entries) {
            if (strEq(e.name, name)) return e.id;
        }
        return null;
    }
}

pub struct ProtoFieldDesc {
    pub name: []const u8,
    pub kind: ProtoFieldKind,
    pub repeated: bool = false,
    pub is_map: bool = false,
    pub enum_type: (*const ProtoEnumType)? = null,
    pub message_type_name: ([]const u8)? = null,
}

pub struct ProtoMessageType {
    pub full_name: []const u8,
    pub fields: []const ProtoFieldDesc,

    pub fn findField(name: []const u8): ProtoFieldDesc? {
        for (f of _.fields) {
            if (strEq(f.name, name)) {
                return f;
            }
        }
        return null;
    }
}

pub enum ProtoValKind {
    null_v, bool_v, int64_v, uint64_v, float_v, string_v,
    bytes_v, enum_num_v, enum_str_v, list_v, map_v, message_v,
}

pub struct ProtoFieldVal {
    pub key: []const u8,
    pub value: ProtoValue,
}

pub const EMPTY_PROTO_VALUES: [0]ProtoValue = [];
pub const EMPTY_PROTO_FIELDS: [0]ProtoFieldVal = [];

pub struct ProtoValue {
    pub kind: ProtoValKind,
    pub bool_v: bool = false,
    pub int64_v: i64 = 0,
    pub uint64_v: u64 = 0,
    pub float_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub bytes_v: []const u8 = "",
    pub enum_num_v: i32 = 0,
    pub list_v: []const ProtoValue = &EMPTY_PROTO_VALUES,
    pub map_v: []const ProtoFieldVal = &EMPTY_PROTO_FIELDS,
    pub msg_type_name: []const u8 = "",

    pub static fn nullVal(): ProtoValue { return ProtoValue{ .kind = ProtoValKind.null_v }; }
    pub static fn boolVal(v: bool): ProtoValue { return ProtoValue{ .kind = ProtoValKind.bool_v, .bool_v = v }; }
    pub static fn int64Val(v: i64): ProtoValue { return ProtoValue{ .kind = ProtoValKind.int64_v, .int64_v = v }; }
    pub static fn uint64Val(v: u64): ProtoValue { return ProtoValue{ .kind = ProtoValKind.uint64_v, .uint64_v = v }; }
    pub static fn floatVal(v: f64): ProtoValue { return ProtoValue{ .kind = ProtoValKind.float_v, .float_v = v }; }
    pub static fn strVal(v: []const u8): ProtoValue { return ProtoValue{ .kind = ProtoValKind.string_v, .str_v = v }; }
    pub static fn bytesVal(v: []const u8): ProtoValue { return ProtoValue{ .kind = ProtoValKind.bytes_v, .bytes_v = v }; }
    pub static fn enumNumVal(v: i32): ProtoValue { return ProtoValue{ .kind = ProtoValKind.enum_num_v, .enum_num_v = v }; }
    pub static fn enumStrVal(v: []const u8): ProtoValue { return ProtoValue{ .kind = ProtoValKind.enum_str_v, .str_v = v }; }
    pub static fn listVal(items: []const ProtoValue): ProtoValue { return ProtoValue{ .kind = ProtoValKind.list_v, .list_v = items }; }
    pub static fn mapVal(entries: []const ProtoFieldVal): ProtoValue { return ProtoValue{ .kind = ProtoValKind.map_v, .map_v = entries }; }
    pub static fn messageVal(type_name: []const u8, fields: []const ProtoFieldVal): ProtoValue {
        return ProtoValue{ .kind = ProtoValKind.message_v, .msg_type_name = type_name, .map_v = fields };
    }

    pub fn getField(key: []const u8): ProtoValue? {
        if (_.kind != ProtoValKind.message_v and _.kind != ProtoValKind.map_v) return null;
        for (f of _.map_v) {
            if (strEq(f.key, key)) return f.value;
        }
        return null;
    }
}

pub struct ToProto3JsonOptions {
    pub numeric_enums: bool = false,
}

pub fn isWrapperType(type_name: []const u8): bool {
    return strEq(type_name, ".google.protobuf.BoolValue") or
        strEq(type_name, ".google.protobuf.BytesValue") or
        strEq(type_name, ".google.protobuf.DoubleValue") or
        strEq(type_name, ".google.protobuf.FloatValue") or
        strEq(type_name, ".google.protobuf.Int32Value") or
        strEq(type_name, ".google.protobuf.Int64Value") or
        strEq(type_name, ".google.protobuf.StringValue") or
        strEq(type_name, ".google.protobuf.UInt32Value") or
        strEq(type_name, ".google.protobuf.UInt64Value");
}

pub fn isSpecialAnyJsonType(type_name: []const u8): bool {
    return strEq(type_name, "google.protobuf.Any") or
        strEq(type_name, "google.protobuf.Duration") or
        strEq(type_name, "google.protobuf.FieldMask") or
        strEq(type_name, "google.protobuf.ListValue") or
        strEq(type_name, "google.protobuf.Struct") or
        strEq(type_name, "google.protobuf.Timestamp") or
        strEq(type_name, "google.protobuf.Value");
}

pub fn isNumericProtoKind(kind: ProtoFieldKind): bool {
    return switch (kind) {
        .double_t, .float_t, .int32_t, .int64_t, .uint32_t, .uint64_t,
        .sint32_t, .sint64_t, .fixed32_t, .fixed64_t, .sfixed32_t, .sfixed64_t => true,
        else => false,
    };
}

pub fn is64BitIntKind(kind: ProtoFieldKind): bool {
    return switch (kind) {
        .int64_t, .uint64_t, .sint64_t, .fixed64_t, .sfixed64_t => true,
        else => false,
    };
}

pub fn resolveEnumValueToString(enum_type: *const ProtoEnumType, val: ProtoValue): Proto3Error!JsonValue {
    if (val.kind == ProtoValKind.enum_num_v) {
        if (name := enum_type.nameById(val.enum_num_v)) {
            return JsonValue.strVal(name);
        }
        return JsonValue.numVal(@floatFromInt(val.enum_num_v));
    }
    if (val.kind == ProtoValKind.enum_str_v or val.kind == ProtoValKind.string_v) {
        return JsonValue.strVal(val.str_v);
    }
    if (val.kind == ProtoValKind.int64_v) {
        const id: i32 = @intCast(val.int64_v);
        if (name := enum_type.nameById(id)) {
            return JsonValue.strVal(name);
        }
        return JsonValue.numVal(@floatFromInt(id));
    }
    return Proto3Error.InvalidEnumValue;
}

pub fn resolveEnumValueToNumber(enum_type: *const ProtoEnumType, val: ProtoValue): Proto3Error!JsonValue {
    if (val.kind == ProtoValKind.enum_num_v) {
        return JsonValue.numVal(@floatFromInt(val.enum_num_v));
    }
    if (val.kind == ProtoValKind.int64_v) {
        return JsonValue.numVal(@floatFromInt(val.int64_v));
    }
    if (val.kind == ProtoValKind.enum_str_v or val.kind == ProtoValKind.string_v) {
        if (id := enum_type.idByName(val.str_v)) {
            return JsonValue.numVal(@floatFromInt(id));
        }
        return JsonValue.strVal(val.str_v);
    }
    return Proto3Error.InvalidEnumValue;
}

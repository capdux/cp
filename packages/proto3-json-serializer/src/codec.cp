// Proto3 JSON serialization and deserialization engine (toProto3JSON / fromProto3JSON / Any)
import { strEq } from "cap:ascii";
import {
    Proto3Error, JsonKind, JsonField, JsonValue,
    ProtoFieldKind, ProtoFieldDesc, ProtoMessageType,
    ProtoValKind, ProtoFieldVal, ProtoValue, EMPTY_PROTO_VALUES,
    ToProto3JsonOptions, isWrapperType, isSpecialAnyJsonType,
    isNumericProtoKind, is64BitIntKind,
    resolveEnumValueToString, resolveEnumValueToNumber,
} from "./types.cp";
import {
    ProtoDuration, ProtoTimestamp, bytesToProto3JSON, bytesFromProto3JSON,
    googleProtobufDurationToProto3JSON, googleProtobufDurationFromProto3JSON,
    googleProtobufTimestampToProto3JSON, googleProtobufTimestampFromProto3JSON,
    googleProtobufFieldMaskToProto3JSON, googleProtobufFieldMaskFromProto3JSON,
    googleProtobufValueToProto3JSON, googleProtobufStructToProto3JSON,
    googleProtobufListValueToProto3JSON, googleProtobufValueFromProto3JSON,
    googleProtobufStructFromProto3JSON, googleProtobufListValueFromProto3JSON,
    wrapperToProto3JSON, wrapperFromProto3JSON,
} from "./well_known.cp";
const std = @import("std");

pub struct ProtoTypeRegistry {
    pub alloc: std.mem.Allocator,
    pub types: std.StringHashMap(*const ProtoMessageType),

    pub static fn init(alloc: std.mem.Allocator): ProtoTypeRegistry {
        return ProtoTypeRegistry{
            .alloc = alloc,
            .types = std.StringHashMap(*const ProtoMessageType).init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.types.deinit();
    }

    pub fn register(*_, msg_type: *const ProtoMessageType): Proto3Error!void {
        _.types.put(msg_type.full_name, msg_type) catch return Proto3Error.OutOfMemory;
    }

    pub fn lookup(name: []const u8): (*const ProtoMessageType)? {
        if (t := _.types.get(name)) return t;
        if (name.len > 0 and name[0] != '.') {
            let buf: [256]u8 = undefined;
            if (name.len + 1 <= buf.len) {
                buf[0] = '.';
                @memcpy(buf[1 .. name.len + 1], name);
                return _.types.get(buf[0 .. name.len + 1]);
            }
        }
        return null;
    }
}

fn stripTypeUrlPrefix(type_url: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, type_url, '/')) {
        return type_url[idx + 1 ..];
    }
    return type_url;
}

fn convertSingleProtoToJson(alloc: std.mem.Allocator, field: ProtoFieldDesc, val: ProtoValue, opts: ToProto3JsonOptions): Proto3Error!JsonValue {
    if (val.kind == ProtoValKind.null_v) return JsonValue.nullVal();
    if (field.kind == ProtoFieldKind.enum_t) {
        if (et := field.enum_type) {
            if (strEq(et.full_name, ".google.protobuf.NullValue")) return JsonValue.nullVal();
            if (opts.numeric_enums) return resolveEnumValueToNumber(et, val);
            return resolveEnumValueToString(et, val);
        }
        return Proto3Error.InvalidEnumValue;
    }
    if (val.kind == ProtoValKind.bytes_v) {
        return JsonValue.strVal(try bytesToProto3JSON(alloc, val.bytes_v));
    }
    if (val.kind == ProtoValKind.bool_v) return JsonValue.boolVal(val.bool_v);
    if (val.kind == ProtoValKind.string_v) return JsonValue.strVal(val.str_v);
    if (val.kind == ProtoValKind.int64_v) {
        if (is64BitIntKind(field.kind)) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{val.int64_v}) catch return Proto3Error.OutOfMemory;
            return JsonValue.strVal(s);
        }
        return JsonValue.numVal(@floatFromInt(val.int64_v));
    }
    if (val.kind == ProtoValKind.uint64_v) {
        if (is64BitIntKind(field.kind)) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{val.uint64_v}) catch return Proto3Error.OutOfMemory;
            return JsonValue.strVal(s);
        }
        return JsonValue.numVal(@floatFromInt(val.uint64_v));
    }
    if (val.kind == ProtoValKind.float_v) {
        if (std.math.isNan(val.float_v)) return JsonValue.strVal("NaN");
        if (std.math.isPositiveInf(val.float_v)) return JsonValue.strVal("Infinity");
        if (std.math.isNegativeInf(val.float_v)) return JsonValue.strVal("-Infinity");
        return JsonValue.numVal(val.float_v);
    }
    return Proto3Error.TypeMismatch;
}

pub fn googleProtobufAnyToProto3JSON(
    alloc: std.mem.Allocator,
    registry: *const ProtoTypeRegistry,
    obj: ProtoValue,
    opts: ToProto3JsonOptions,
): Proto3Error!JsonValue {
    const type_url_val = obj.getField("type_url") orelse return Proto3Error.InvalidAny;
    if (type_url_val.kind != ProtoValKind.string_v) return Proto3Error.InvalidAny;
    const type_url = type_url_val.str_v;
    const type_name = stripTypeUrlPrefix(type_url);
    const payload = obj.getField("value") orelse return Proto3Error.InvalidAny;

    const converted = try toProto3JSON(alloc, registry, payload, opts);
    if (isSpecialAnyJsonType(type_name)) {
        let out = unsafe { alloc.alloc(JsonField, 2) } catch return Proto3Error.OutOfMemory;
        out[0] = JsonField{ .key = "@type", .value = JsonValue.strVal(type_url) };
        out[1] = JsonField{ .key = "value", .value = converted };
        return JsonValue.objectVal(out);
    }
    if (converted.kind != JsonKind.object_val) return Proto3Error.InvalidAny;
    let out = unsafe { alloc.alloc(JsonField, converted.obj_v.len + 1) } catch return Proto3Error.OutOfMemory;
    out[0] = JsonField{ .key = "@type", .value = JsonValue.strVal(type_url) };
    let i: usize = 0;
    while (i < converted.obj_v.len) : (i += 1) {
        out[i + 1] = converted.obj_v[i];
    }
    return JsonValue.objectVal(out);
}

pub fn googleProtobufAnyFromProto3JSON(
    alloc: std.mem.Allocator,
    registry: *const ProtoTypeRegistry,
    j: JsonValue,
): Proto3Error!ProtoValue {
    if (j.kind != JsonKind.object_val) return Proto3Error.InvalidAny;
    const type_url_j = j.get("@type") orelse return Proto3Error.InvalidAny;
    if (type_url_j.kind != JsonKind.string_val) return Proto3Error.InvalidAny;
    const type_url = type_url_j.str_v;
    const type_name = stripTypeUrlPrefix(type_url);
    const target_type = registry.lookup(type_name) orelse return Proto3Error.UnknownType;

    let inner_json = j;
    if (isSpecialAnyJsonType(type_name)) {
        inner_json = j.get("value") orelse return Proto3Error.InvalidAny;
    }
    const decoded_val = try fromProto3JSON(alloc, registry, target_type, inner_json);
    let fields = unsafe { alloc.alloc(ProtoFieldVal, 2) } catch return Proto3Error.OutOfMemory;
    fields[0] = ProtoFieldVal{ .key = "type_url", .value = ProtoValue.strVal(type_url) };
    fields[1] = ProtoFieldVal{ .key = "value", .value = decoded_val };
    return ProtoValue.messageVal(".google.protobuf.Any", fields);
}

pub fn toProto3JSON(
    alloc: std.mem.Allocator,
    registry: *const ProtoTypeRegistry,
    obj: ProtoValue,
    opts: ToProto3JsonOptions,
): Proto3Error!JsonValue {
    if (obj.kind != ProtoValKind.message_v or obj.msg_type_name.len == 0) {
        return Proto3Error.MissingType;
    }
    const type_name = obj.msg_type_name;
    if (strEq(type_name, ".google.protobuf.Any")) return googleProtobufAnyToProto3JSON(alloc, registry, obj, opts);
    if (strEq(type_name, ".google.protobuf.Value")) return googleProtobufValueToProto3JSON(alloc, obj);
    if (strEq(type_name, ".google.protobuf.Struct")) return googleProtobufStructToProto3JSON(alloc, obj);
    if (strEq(type_name, ".google.protobuf.ListValue")) return googleProtobufListValueToProto3JSON(alloc, obj);
    if (strEq(type_name, ".google.protobuf.Duration")) {
        let sec: i64 = 0;
        let nan: i32 = 0;
        if (sv := obj.getField("seconds")) { sec = sv.int64_v; }
        if (nv := obj.getField("nanos")) { nan = @intCast(nv.int64_v); }
        const s = try googleProtobufDurationToProto3JSON(alloc, ProtoDuration{ .seconds = sec, .nanos = nan });
        return JsonValue.strVal(s);
    }
    if (strEq(type_name, ".google.protobuf.Timestamp")) {
        let sec: i64 = 0;
        let nan: i32 = 0;
        if (sv := obj.getField("seconds")) { sec = sv.int64_v; }
        if (nv := obj.getField("nanos")) { nan = @intCast(nv.int64_v); }
        const s = try googleProtobufTimestampToProto3JSON(alloc, ProtoTimestamp{ .seconds = sec, .nanos = nan });
        return JsonValue.strVal(s);
    }
    if (strEq(type_name, ".google.protobuf.FieldMask")) {
        const pv = obj.getField("paths") orelse return JsonValue.strVal("");
        let paths = unsafe { alloc.alloc([]const u8, pv.list_v.len) } catch return Proto3Error.OutOfMemory;
        defer { unsafe { alloc.free(paths); } }
        let i: usize = 0;
        while (i < pv.list_v.len) : (i += 1) {
            paths[i] = pv.list_v[i].str_v;
        }
        return JsonValue.strVal(try googleProtobufFieldMaskToProto3JSON(alloc, paths));
    }
    if (isWrapperType(type_name)) {
        return wrapperToProto3JSON(alloc, obj);
    }

    const msg_type = registry.lookup(type_name) orelse return Proto3Error.UnknownType;
    let out_fields = std.ArrayListUnmanaged(JsonField).empty;
    for (entry of obj.map_v) {
        const field_desc = msg_type.findField(entry.key) orelse continue;
        if (entry.value.kind == ProtoValKind.null_v) {
            out_fields.append(alloc, JsonField{ .key = entry.key, .value = JsonValue.nullVal() }) catch return Proto3Error.OutOfMemory;
            continue;
        }
        if (entry.value.kind == ProtoValKind.list_v) {
            if (entry.value.list_v.len == 0) continue;
            let arr = unsafe { alloc.alloc(JsonValue, entry.value.list_v.len) } catch return Proto3Error.OutOfMemory;
            let i: usize = 0;
            while (i < entry.value.list_v.len) : (i += 1) {
                const elem = entry.value.list_v[i];
                if (field_desc.kind == ProtoFieldKind.message_t) {
                    arr[i] = try toProto3JSON(alloc, registry, elem, opts);
                } else {
                    arr[i] = try convertSingleProtoToJson(alloc, field_desc, elem, opts);
                }
            }
            out_fields.append(alloc, JsonField{ .key = entry.key, .value = JsonValue.arrayVal(arr) }) catch return Proto3Error.OutOfMemory;
            continue;
        }
        if (field_desc.is_map and entry.value.kind == ProtoValKind.map_v) {
            let map_out = unsafe { alloc.alloc(JsonField, entry.value.map_v.len) } catch return Proto3Error.OutOfMemory;
            let i: usize = 0;
            while (i < entry.value.map_v.len) : (i += 1) {
                const me = entry.value.map_v[i];
                const mv = if (field_desc.kind == ProtoFieldKind.message_t)
                    try toProto3JSON(alloc, registry, me.value, opts)
                else
                    try convertSingleProtoToJson(alloc, field_desc, me.value, opts);
                map_out[i] = JsonField{ .key = me.key, .value = mv };
            }
            out_fields.append(alloc, JsonField{ .key = entry.key, .value = JsonValue.objectVal(map_out) }) catch return Proto3Error.OutOfMemory;
            continue;
        }
        if (field_desc.kind == ProtoFieldKind.message_t) {
            const sub = try toProto3JSON(alloc, registry, entry.value, opts);
            out_fields.append(alloc, JsonField{ .key = entry.key, .value = sub }) catch return Proto3Error.OutOfMemory;
            continue;
        }
        const single = try convertSingleProtoToJson(alloc, field_desc, entry.value, opts);
        out_fields.append(alloc, JsonField{ .key = entry.key, .value = single }) catch return Proto3Error.OutOfMemory;
    }
    const slice = out_fields.toOwnedSlice(alloc) catch return Proto3Error.OutOfMemory;
    return JsonValue.objectVal(slice);
}

fn convertSingleJsonToProto(alloc: std.mem.Allocator, registry: *const ProtoTypeRegistry, field: ProtoFieldDesc, j: JsonValue): Proto3Error!ProtoValue {
    if (field.kind == ProtoFieldKind.enum_t) {
        const et = field.enum_type orelse return Proto3Error.InvalidEnumValue;
        if (strEq(et.full_name, ".google.protobuf.NullValue")) return ProtoValue.enumStrVal("NULL_VALUE");
        if (j.kind == JsonKind.string_val) return ProtoValue.enumStrVal(j.str_v);
        if (j.kind == JsonKind.number_val) {
            const id: i32 = @intFromFloat(j.num_v);
            if (name := et.nameById(id)) return ProtoValue.enumStrVal(name);
            return ProtoValue.enumNumVal(id);
        }
        return Proto3Error.InvalidEnumValue;
    }
    if (isNumericProtoKind(field.kind)) {
        if (j.kind == JsonKind.number_val) {
            if (is64BitIntKind(field.kind)) return ProtoValue.int64Val(@intFromFloat(j.num_v));
            return ProtoValue.floatVal(j.num_v);
        }
        if (j.kind == JsonKind.string_val) {
            if (is64BitIntKind(field.kind)) {
                const v = std.fmt.parseInt(i64, j.str_v, 10) catch return Proto3Error.TypeMismatch;
                return ProtoValue.int64Val(v);
            }
            if (strEq(j.str_v, "NaN")) return ProtoValue.floatVal(std.math.nan(f64));
            if (strEq(j.str_v, "Infinity")) return ProtoValue.floatVal(std.math.inf(f64));
            if (strEq(j.str_v, "-Infinity")) return ProtoValue.floatVal(-std.math.inf(f64));
            const fv = std.fmt.parseFloat(f64, j.str_v) catch return Proto3Error.TypeMismatch;
            return ProtoValue.floatVal(fv);
        }
        return Proto3Error.TypeMismatch;
    }
    if (field.kind == ProtoFieldKind.string_t) {
        if (j.kind != JsonKind.string_val) return Proto3Error.TypeMismatch;
        return ProtoValue.strVal(j.str_v);
    }
    if (field.kind == ProtoFieldKind.bool_t) {
        if (j.kind != JsonKind.bool_val) return Proto3Error.TypeMismatch;
        return ProtoValue.boolVal(j.bool_v);
    }
    if (field.kind == ProtoFieldKind.bytes_t) {
        if (j.kind != JsonKind.string_val) return Proto3Error.TypeMismatch;
        const decoded = try bytesFromProto3JSON(alloc, j.str_v);
        return ProtoValue.bytesVal(decoded);
    }
    const sub_name = field.message_type_name orelse return Proto3Error.UnknownType;
    const sub_type = registry.lookup(sub_name) orelse return Proto3Error.UnknownType;
    return fromProto3JSON(alloc, registry, sub_type, j);
}

pub fn fromProto3JSON(
    alloc: std.mem.Allocator,
    registry: *const ProtoTypeRegistry,
    msg_type: *const ProtoMessageType,
    j: JsonValue,
): Proto3Error!ProtoValue {
    const type_name = msg_type.full_name;
    if (strEq(type_name, ".google.protobuf.Value")) return googleProtobufValueFromProto3JSON(alloc, j);
    if (isWrapperType(type_name)) return wrapperFromProto3JSON(alloc, type_name, j);
    if (j.kind == JsonKind.null_val) return ProtoValue.nullVal();
    if (strEq(type_name, ".google.protobuf.Any")) return googleProtobufAnyFromProto3JSON(alloc, registry, j);
    if (strEq(type_name, ".google.protobuf.Struct")) return googleProtobufStructFromProto3JSON(alloc, j);
    if (strEq(type_name, ".google.protobuf.ListValue")) return googleProtobufListValueFromProto3JSON(alloc, j);
    if (strEq(type_name, ".google.protobuf.Duration")) {
        if (j.kind != JsonKind.string_val) return Proto3Error.InvalidDuration;
        const d = try googleProtobufDurationFromProto3JSON(j.str_v);
        let fields = unsafe { alloc.alloc(ProtoFieldVal, 2) } catch return Proto3Error.OutOfMemory;
        fields[0] = ProtoFieldVal{ .key = "seconds", .value = ProtoValue.int64Val(d.seconds) };
        fields[1] = ProtoFieldVal{ .key = "nanos", .value = ProtoValue.int64Val(d.nanos) };
        return ProtoValue.messageVal(type_name, fields);
    }
    if (strEq(type_name, ".google.protobuf.Timestamp")) {
        if (j.kind != JsonKind.string_val) return Proto3Error.InvalidTimestamp;
        const ts = try googleProtobufTimestampFromProto3JSON(j.str_v);
        let fields = unsafe { alloc.alloc(ProtoFieldVal, 2) } catch return Proto3Error.OutOfMemory;
        fields[0] = ProtoFieldVal{ .key = "seconds", .value = ProtoValue.int64Val(ts.seconds) };
        fields[1] = ProtoFieldVal{ .key = "nanos", .value = ProtoValue.int64Val(ts.nanos) };
        return ProtoValue.messageVal(type_name, fields);
    }
    if (strEq(type_name, ".google.protobuf.FieldMask")) {
        if (j.kind != JsonKind.string_val) return Proto3Error.InvalidFieldMask;
        const paths = try googleProtobufFieldMaskFromProto3JSON(alloc, j.str_v);
        let items = unsafe { alloc.alloc(ProtoValue, paths.len) } catch return Proto3Error.OutOfMemory;
        let i: usize = 0;
        while (i < paths.len) : (i += 1) {
            items[i] = ProtoValue.strVal(paths[i]);
        }
        let fields = unsafe { alloc.alloc(ProtoFieldVal, 1) } catch return Proto3Error.OutOfMemory;
        fields[0] = ProtoFieldVal{ .key = "paths", .value = ProtoValue.listVal(items) };
        return ProtoValue.messageVal(type_name, fields);
    }
    if (j.kind != JsonKind.object_val) return Proto3Error.TypeMismatch;

    let out_fields = std.ArrayListUnmanaged(ProtoFieldVal).empty;
    for (jf of j.obj_v) {
        const field_desc = msg_type.findField(jf.key) orelse continue;
        if (field_desc.repeated) {
            if (jf.value.kind == JsonKind.null_val) {
                out_fields.append(alloc, ProtoFieldVal{ .key = jf.key, .value = ProtoValue.listVal(&EMPTY_PROTO_VALUES) }) catch return Proto3Error.OutOfMemory;
                continue;
            }
            if (jf.value.kind != JsonKind.array_val) return Proto3Error.TypeMismatch;
            let items = unsafe { alloc.alloc(ProtoValue, jf.value.arr_v.len) } catch return Proto3Error.OutOfMemory;
            let i: usize = 0;
            while (i < jf.value.arr_v.len) : (i += 1) {
                items[i] = try convertSingleJsonToProto(alloc, registry, field_desc, jf.value.arr_v[i]);
            }
            out_fields.append(alloc, ProtoFieldVal{ .key = jf.key, .value = ProtoValue.listVal(items) }) catch return Proto3Error.OutOfMemory;
        } else if (field_desc.is_map) {
            if (jf.value.kind != JsonKind.object_val) return Proto3Error.TypeMismatch;
            let entries = unsafe { alloc.alloc(ProtoFieldVal, jf.value.obj_v.len) } catch return Proto3Error.OutOfMemory;
            let i: usize = 0;
            while (i < jf.value.obj_v.len) : (i += 1) {
                entries[i] = ProtoFieldVal{
                    .key = jf.value.obj_v[i].key,
                    .value = try convertSingleJsonToProto(alloc, registry, field_desc, jf.value.obj_v[i].value),
                };
            }
            out_fields.append(alloc, ProtoFieldVal{ .key = jf.key, .value = ProtoValue.mapVal(entries) }) catch return Proto3Error.OutOfMemory;
        } else {
            const v = try convertSingleJsonToProto(alloc, registry, field_desc, jf.value);
            out_fields.append(alloc, ProtoFieldVal{ .key = jf.key, .value = v }) catch return Proto3Error.OutOfMemory;
        }
    }
    const slice = out_fields.toOwnedSlice(alloc) catch return Proto3Error.OutOfMemory;
    return ProtoValue.messageVal(type_name, slice);
}

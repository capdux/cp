// Well-Known Types (Bytes, Duration, Timestamp, FieldMask, Struct/Value/ListValue, Wrappers)
import { strEq, isDigit } from "cap:ascii";
import { encodeAlloc, decodeAlloc, Base64Variant } from "cap:base64";
import {
    Proto3Error,
    JsonKind,
    JsonField,
    JsonValue,
    EMPTY_JSON_VALUES,
    EMPTY_JSON_FIELDS,
    ProtoValKind,
    ProtoFieldVal,
    ProtoValue,
} from "./types.cp";
const std = @import("std");

pub struct ProtoDuration {
    pub seconds: i64 = 0,
    pub nanos: i32 = 0,
}

pub struct ProtoTimestamp {
    pub seconds: i64 = 0,
    pub nanos: i32 = 0,
}

pub fn bytesToProto3JSON(alloc: std.mem.Allocator, data: []const u8): Proto3Error![]u8 {
    return encodeAlloc(alloc, data, Base64Variant.Standard) catch return Proto3Error.OutOfMemory;
}

pub fn bytesFromProto3JSON(alloc: std.mem.Allocator, b64: []const u8): Proto3Error![]u8 {
    return decodeAlloc(alloc, b64, Base64Variant.Standard) catch return Proto3Error.InvalidBase64;
}

fn formatTrimmedNanos(buf: *[9]u8, nanos_abs: u32): []const u8 {
    let v = nanos_abs;
    let idx: usize = 9;
    while (idx > 0) {
        idx -= 1;
        buf[idx] = @as(u8, @intCast(v % 10)) + '0';
        v /= 10;
    }
    let len: usize = 9;
    while (len > 3 and buf[len - 1] == '0' and buf[len - 2] == '0' and buf[len - 3] == '0') {
        len -= 3;
    }
    return buf[0..len];
}

fn parsePaddedNanos(frac: []const u8): Proto3Error!i32 {
    if (frac.len == 0 or frac.len > 9) return Proto3Error.InvalidDuration;
    let val: i32 = 0;
    let i: usize = 0;
    while (i < 9) : (i += 1) {
        val *= 10;
        if (i < frac.len) {
            if (!isDigit(frac[i])) return Proto3Error.InvalidDuration;
            val += @as(i32, @intCast(frac[i] - '0'));
        }
    }
    return val;
}

pub fn googleProtobufDurationToProto3JSON(alloc: std.mem.Allocator, dur: ProtoDuration): Proto3Error![]u8 {
    const neg = dur.seconds < 0 or dur.nanos < 0;
    const sec_abs: u64 = if (dur.seconds < 0) @intCast(-dur.seconds) else @intCast(dur.seconds);
    const nan_abs: u32 = if (dur.nanos < 0) @intCast(-dur.nanos) else @intCast(dur.nanos);
    const sign: []const u8 = if (neg) "-" else "";
    if (nan_abs > 0) {
        let nbuf: [9]u8 = undefined;
        const nstr = formatTrimmedNanos(&nbuf, nan_abs);
        return std.fmt.allocPrint(alloc, "{s}{d}.{s}s", .{ sign, sec_abs, nstr }) catch return Proto3Error.OutOfMemory;
    }
    return std.fmt.allocPrint(alloc, "{s}{d}s", .{ sign, sec_abs }) catch return Proto3Error.OutOfMemory;
}

pub fn googleProtobufDurationFromProto3JSON(s: []const u8): Proto3Error!ProtoDuration {
    if (s.len < 2 or s[s.len - 1] != 's') return Proto3Error.InvalidDuration;
    const body = s[0 .. s.len - 1];
    let neg = false;
    let start: usize = 0;
    if (body[0] == '-') {
        neg = true;
        start = 1;
    }
    if (start >= body.len) return Proto3Error.InvalidDuration;
    const rest = body[start..];
    let sec: i64 = 0;
    let nanos: i32 = 0;
    if (dot := std.mem.indexOfScalar(u8, rest, '.')) {
        const sec_part = rest[0..dot];
        const frac_part = rest[dot + 1 ..];
        if (sec_part.len > 0) {
            sec = std.fmt.parseInt(i64, sec_part, 10) catch return Proto3Error.InvalidDuration;
        }
        if (frac_part.len > 0) {
            nanos = try parsePaddedNanos(frac_part);
        }
    } else {
        sec = std.fmt.parseInt(i64, rest, 10) catch return Proto3Error.InvalidDuration;
    }
    if (neg) {
        sec = -sec;
        nanos = -nanos;
    }
    return ProtoDuration{ .seconds = sec, .nanos = nanos };
}

fn daysFromCivil(year: i64, month: u32, day: u32): i64 {
    const y = if (month <= 2) year - 1 else year;
    const era = @divFloor(y, 400);
    const yoe: u64 = @intCast(y - era * 400);
    const m_adj: u64 = if (month > 2) @as(u64, month - 3) else @as(u64, month + 9);
    const doy: u64 = (153 * m_adj + 2) / 5 + @as(u64, day) - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + @as(i64, @intCast(doe)) - 719468;
}

struct CivilDate {
    year: i64,
    month: u32,
    day: u32,
}

fn civilFromDays(z_in: i64): CivilDate {
    const z = z_in + 719468;
    const era = @divFloor(z, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const d: u32 = @intCast(doy - (153 * mp + 2) / 5 + 1);
    const m: u32 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    if (m <= 2) y += 1;
    return CivilDate{ .year = y, .month = m, .day = d };
}

pub fn googleProtobufTimestampToProto3JSON(alloc: std.mem.Allocator, ts: ProtoTimestamp): Proto3Error![]u8 {
    const days = @divFloor(ts.seconds, 86400);
    const rem: u64 = @intCast(ts.seconds - days * 86400);
    const hour: u32 = @intCast(rem / 3600);
    const minute: u32 = @intCast((rem % 3600) / 60);
    const second: u32 = @intCast(rem % 60);
    const cd = civilFromDays(days);
    const yr: u32 = @intCast(cd.year);
    if (ts.nanos > 0) {
        let nbuf: [9]u8 = undefined;
        const nstr = formatTrimmedNanos(&nbuf, @intCast(ts.nanos));
        return std.fmt.allocPrint(
            alloc,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{s}Z",
            .{ yr, cd.month, cd.day, hour, minute, second, nstr },
        ) catch return Proto3Error.OutOfMemory;
    }
    return std.fmt.allocPrint(
        alloc,
        "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z",
        .{ yr, cd.month, cd.day, hour, minute, second },
    ) catch return Proto3Error.OutOfMemory;
}

pub fn googleProtobufTimestampFromProto3JSON(s: []const u8): Proto3Error!ProtoTimestamp {
    if (s.len < 20) return Proto3Error.InvalidTimestamp;
    if (s[4] != '-' or s[7] != '-' or (s[10] != 'T' and s[10] != 't') or s[13] != ':' or s[16] != ':') {
        return Proto3Error.InvalidTimestamp;
    }
    const year = std.fmt.parseInt(i64, s[0..4], 10) catch return Proto3Error.InvalidTimestamp;
    const month = std.fmt.parseInt(u32, s[5..7], 10) catch return Proto3Error.InvalidTimestamp;
    const day = std.fmt.parseInt(u32, s[8..10], 10) catch return Proto3Error.InvalidTimestamp;
    const hour = std.fmt.parseInt(i64, s[11..13], 10) catch return Proto3Error.InvalidTimestamp;
    const minute = std.fmt.parseInt(i64, s[14..16], 10) catch return Proto3Error.InvalidTimestamp;
    const second = std.fmt.parseInt(i64, s[17..19], 10) catch return Proto3Error.InvalidTimestamp;
    if (month < 1 or month > 12 or day < 1 or day > 31 or hour > 23 or minute > 59 or second > 60) {
        return Proto3Error.InvalidTimestamp;
    }

    let pos: usize = 19;
    let nanos: i32 = 0;
    if (pos < s.len and s[pos] == '.') {
        pos += 1;
        const frac_start = pos;
        while (pos < s.len and isDigit(s[pos])) : (pos += 1) {}
        const frac = s[frac_start..pos];
        nanos = parsePaddedNanos(frac) catch return Proto3Error.InvalidTimestamp;
    }

    let tz_offset_sec: i64 = 0;
    if (pos >= s.len) return Proto3Error.InvalidTimestamp;
    if (s[pos] == 'Z' or s[pos] == 'z') {
        if (pos + 1 != s.len) return Proto3Error.InvalidTimestamp;
    } else if (s[pos] == '+' or s[pos] == '-') {
        const sign: i64 = if (s[pos] == '+') 1 else -1;
        if (pos + 6 != s.len or s[pos + 3] != ':') return Proto3Error.InvalidTimestamp;
        const tz_h = std.fmt.parseInt(i64, s[pos + 1 .. pos + 3], 10) catch return Proto3Error.InvalidTimestamp;
        const tz_m = std.fmt.parseInt(i64, s[pos + 4 .. pos + 6], 10) catch return Proto3Error.InvalidTimestamp;
        tz_offset_sec = sign * (tz_h * 3600 + tz_m * 60);
    } else {
        return Proto3Error.InvalidTimestamp;
    }

    const days = daysFromCivil(year, month, day);
    const total_sec = days * 86400 + hour * 3600 + minute * 60 + second - tz_offset_sec;
    return ProtoTimestamp{ .seconds = total_sec, .nanos = nanos };
}

pub fn googleProtobufFieldMaskToProto3JSON(alloc: std.mem.Allocator, paths: []const []const u8): Proto3Error![]u8 {
    if (paths.len == 0) {
        return unsafe { alloc.alloc(u8, 0) } catch return Proto3Error.OutOfMemory;
    }
    let total: usize = paths.len - 1;
    for (p of paths) {
        total += p.len;
    }
    let out = unsafe { alloc.alloc(u8, total) } catch return Proto3Error.OutOfMemory;
    let idx: usize = 0;
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        if (i > 0) {
            out[idx] = ',';
            idx += 1;
        }
        @memcpy(out[idx .. idx + paths[i].len], paths[i]);
        idx += paths[i].len;
    }
    return out;
}

pub fn googleProtobufFieldMaskFromProto3JSON(alloc: std.mem.Allocator, s: []const u8): Proto3Error![][]const u8 {
    if (s.len == 0) {
        return unsafe { alloc.alloc([]const u8, 0) } catch return Proto3Error.OutOfMemory;
    }
    let list = std.ArrayListUnmanaged([]const u8).empty;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= s.len) : (i += 1) {
        if (i == s.len or s[i] == ',') {
            list.append(alloc, s[start..i]) catch return Proto3Error.OutOfMemory;
            start = i + 1;
        }
    }
    return list.toOwnedSlice(alloc) catch return Proto3Error.OutOfMemory;
}

pub fn googleProtobufValueToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): Proto3Error!JsonValue {
    if (obj.getField("nullValue") != null) return JsonValue.nullVal();
    if (nv := obj.getField("numberValue")) {
        if (nv.kind == ProtoValKind.float_v) {
            if (std.math.isNan(nv.float_v)) return JsonValue.strVal("NaN");
            if (std.math.isPositiveInf(nv.float_v)) return JsonValue.strVal("Infinity");
            if (std.math.isNegativeInf(nv.float_v)) return JsonValue.strVal("-Infinity");
            return JsonValue.numVal(nv.float_v);
        }
    }
    if (sv := obj.getField("stringValue")) {
        if (sv.kind == ProtoValKind.string_v) return JsonValue.strVal(sv.str_v);
    }
    if (bv := obj.getField("boolValue")) {
        if (bv.kind == ProtoValKind.bool_v) return JsonValue.boolVal(bv.bool_v);
    }
    if (stv := obj.getField("structValue")) {
        return googleProtobufStructToProto3JSON(alloc, stv);
    }
    if (lv := obj.getField("listValue")) {
        return googleProtobufListValueToProto3JSON(alloc, lv);
    }
    return JsonValue.nullVal();
}

pub fn googleProtobufStructToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): Proto3Error!JsonValue {
    const fields_val = obj.getField("fields") orelse return JsonValue.objectVal(&EMPTY_JSON_FIELDS);
    let out = unsafe { alloc.alloc(JsonField, fields_val.map_v.len) } catch return Proto3Error.OutOfMemory;
    let i: usize = 0;
    while (i < fields_val.map_v.len) : (i += 1) {
        out[i] = JsonField{
            .key = fields_val.map_v[i].key,
            .value = try googleProtobufValueToProto3JSON(alloc, fields_val.map_v[i].value),
        };
    }
    return JsonValue.objectVal(out);
}

pub fn googleProtobufListValueToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): Proto3Error!JsonValue {
    const vals = obj.getField("values") orelse return JsonValue.arrayVal(&EMPTY_JSON_VALUES);
    let out = unsafe { alloc.alloc(JsonValue, vals.list_v.len) } catch return Proto3Error.OutOfMemory;
    let i: usize = 0;
    while (i < vals.list_v.len) : (i += 1) {
        out[i] = try googleProtobufValueToProto3JSON(alloc, vals.list_v[i]);
    }
    return JsonValue.arrayVal(out);
}

pub fn googleProtobufValueFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): Proto3Error!ProtoValue {
    let fields = unsafe { alloc.alloc(ProtoFieldVal, 1) } catch return Proto3Error.OutOfMemory;
    if (j.kind == JsonKind.null_val) {
        fields[0] = ProtoFieldVal{ .key = "nullValue", .value = ProtoValue.strVal("NULL_VALUE") };
    } else if (j.kind == JsonKind.number_val) {
        fields[0] = ProtoFieldVal{ .key = "numberValue", .value = ProtoValue.floatVal(j.num_v) };
    } else if (j.kind == JsonKind.string_val) {
        fields[0] = ProtoFieldVal{ .key = "stringValue", .value = ProtoValue.strVal(j.str_v) };
    } else if (j.kind == JsonKind.bool_val) {
        fields[0] = ProtoFieldVal{ .key = "boolValue", .value = ProtoValue.boolVal(j.bool_v) };
    } else if (j.kind == JsonKind.array_val) {
        const lv = try googleProtobufListValueFromProto3JSON(alloc, j);
        fields[0] = ProtoFieldVal{ .key = "listValue", .value = lv };
    } else {
        const sv = try googleProtobufStructFromProto3JSON(alloc, j);
        fields[0] = ProtoFieldVal{ .key = "structValue", .value = sv };
    }
    return ProtoValue.messageVal(".google.protobuf.Value", fields);
}

pub fn googleProtobufStructFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): Proto3Error!ProtoValue {
    if (j.kind != JsonKind.object_val) return Proto3Error.InvalidValue;
    let inner = unsafe { alloc.alloc(ProtoFieldVal, j.obj_v.len) } catch return Proto3Error.OutOfMemory;
    let i: usize = 0;
    while (i < j.obj_v.len) : (i += 1) {
        inner[i] = ProtoFieldVal{
            .key = j.obj_v[i].key,
            .value = try googleProtobufValueFromProto3JSON(alloc, j.obj_v[i].value),
        };
    }
    let outer = unsafe { alloc.alloc(ProtoFieldVal, 1) } catch return Proto3Error.OutOfMemory;
    outer[0] = ProtoFieldVal{ .key = "fields", .value = ProtoValue.mapVal(inner) };
    return ProtoValue.messageVal(".google.protobuf.Struct", outer);
}

pub fn googleProtobufListValueFromProto3JSON(alloc: std.mem.Allocator, j: JsonValue): Proto3Error!ProtoValue {
    if (j.kind != JsonKind.array_val) return Proto3Error.InvalidValue;
    let items = unsafe { alloc.alloc(ProtoValue, j.arr_v.len) } catch return Proto3Error.OutOfMemory;
    let i: usize = 0;
    while (i < j.arr_v.len) : (i += 1) {
        items[i] = try googleProtobufValueFromProto3JSON(alloc, j.arr_v[i]);
    }
    let outer = unsafe { alloc.alloc(ProtoFieldVal, 1) } catch return Proto3Error.OutOfMemory;
    outer[0] = ProtoFieldVal{ .key = "values", .value = ProtoValue.listVal(items) };
    return ProtoValue.messageVal(".google.protobuf.ListValue", outer);
}

pub fn wrapperToProto3JSON(alloc: std.mem.Allocator, obj: ProtoValue): Proto3Error!JsonValue {
    const val = obj.getField("value") orelse return JsonValue.nullVal();
    if (val.kind == ProtoValKind.null_v) return JsonValue.nullVal();
    if (val.kind == ProtoValKind.bytes_v) {
        const b64 = try bytesToProto3JSON(alloc, val.bytes_v);
        return JsonValue.strVal(b64);
    }
    if (val.kind == ProtoValKind.bool_v) return JsonValue.boolVal(val.bool_v);
    if (val.kind == ProtoValKind.string_v) return JsonValue.strVal(val.str_v);
    if (val.kind == ProtoValKind.int64_v) {
        if (strEq(obj.msg_type_name, ".google.protobuf.Int64Value")) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{val.int64_v}) catch return Proto3Error.OutOfMemory;
            return JsonValue.strVal(s);
        }
        return JsonValue.numVal(@floatFromInt(val.int64_v));
    }
    if (val.kind == ProtoValKind.uint64_v) {
        if (strEq(obj.msg_type_name, ".google.protobuf.UInt64Value")) {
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
    return Proto3Error.InvalidWrapper;
}

pub fn wrapperFromProto3JSON(alloc: std.mem.Allocator, type_name: []const u8, j: JsonValue): Proto3Error!ProtoValue {
    if (j.kind == JsonKind.object_val or j.kind == JsonKind.array_val) {
        return Proto3Error.InvalidWrapper;
    }
    let fields = unsafe { alloc.alloc(ProtoFieldVal, 1) } catch return Proto3Error.OutOfMemory;
    if (j.kind == JsonKind.null_val) {
        fields[0] = ProtoFieldVal{ .key = "value", .value = ProtoValue.nullVal() };
        return ProtoValue.messageVal(type_name, fields);
    }
    if (strEq(type_name, ".google.protobuf.BytesValue")) {
        if (j.kind != JsonKind.string_val) return Proto3Error.InvalidWrapper;
        const decoded = try bytesFromProto3JSON(alloc, j.str_v);
        fields[0] = ProtoFieldVal{ .key = "value", .value = ProtoValue.bytesVal(decoded) };
        return ProtoValue.messageVal(type_name, fields);
    }
    if (j.kind == JsonKind.bool_val) {
        fields[0] = ProtoFieldVal{ .key = "value", .value = ProtoValue.boolVal(j.bool_v) };
    } else if (j.kind == JsonKind.string_val) {
        fields[0] = ProtoFieldVal{ .key = "value", .value = ProtoValue.strVal(j.str_v) };
    } else {
        fields[0] = ProtoFieldVal{ .key = "value", .value = ProtoValue.floatVal(j.num_v) };
    }
    return ProtoValue.messageVal(type_name, fields);
}

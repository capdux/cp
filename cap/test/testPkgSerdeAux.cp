// cap/test/testPkgSerdeAux.cp — Comprehensive tests for serde-aux package
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON } from "cap:json";
import { bytesEq } from "cap:bin";
import {
    boolTrue,
    defaultU16,
    defaultI32,
    deserializeNumberFromString,
    deserializeOptionNumberFromString,
    deserializeBoolFromAnything,
    deserializeStringFromNumber,
    deserializeDatetimeUtcFromMilliseconds,
    deserializeDatetimeUtcFromSeconds,
    deserializeDefaultFromNull,
    deserializeDefaultFromEmptyObject,
    deserializeToTypeOrFallback,
    deserializeToTypeOrNone,
    deserializeToTypeOrStringLossy,
    Pattern,
    StringOrVecToVec,
    deserializeVecFromStringOrVec,
    deserializeStructCaseInsensitive,
    deserializeEnumFromNumber,
    deserializeEnumFromNumberOrName,
    serializeEnumToNumber,
    serdeIntrospect,
    serdeFieldCount,
    serdeHasField,
    getDefaultSerdeRecord,
    fieldNumberFromString,
    fieldBoolFromAnythingIgnoreCase,
} from "serde-aux";

const Direction = enum(i8) {
    Down = -1,
    None = 0,
    Up = 1,
};

const SampleConfig = struct {
    name: []const u8 = "default",
    port: u16 = 8080,
    enabled: bool = true,
};

fn fallback42(): i32 {
    return 42;
}

fn isDashOrPlus(c: u8): bool {
    return c == '-' or c == '+';
}

test("serde-aux: defaults, number_from_string, option_number_from_string, bool_from_anything, string_from_number", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    expect(boolTrue()).toBe(true);
    expect(defaultU16(30) == 30).toBe(true);
    expect(defaultI32(-30) == -30).toBe(true);

    const obj = JSON.parse(alloc, "{\"num_s\":\"42\",\"num_i\":42,\"flt_s\":\"3.5\",\"opt_empty\":\"\",\"opt_null\":null,\"b1\":\"true\",\"b2\":1,\"b3\":0.0,\"b4\":\"FALSE\",\"b_bad\":\"maybe\",\"s_num\":-13,\"s_flt\":24.5,\"s_str\":\"foo\"}") catch unreachable;

    expect(deserializeNumberFromString(i32, obj.get("num_s").?).value == 42).toBe(true);
    expect(deserializeNumberFromString(i32, obj.get("num_i").?).value == 42).toBe(true);
    expect(deserializeNumberFromString(f64, obj.get("flt_s").?).value == 3.5).toBe(true);
    expect(fieldNumberFromString(i32, obj, "num_s").value == 42).toBe(true);

    expect(deserializeOptionNumberFromString(u32, obj.get("opt_empty").?).value == null).toBe(true);
    expect(deserializeOptionNumberFromString(u32, obj.get("opt_null").?).value == null).toBe(true);
    expect((deserializeOptionNumberFromString(u32, obj.get("num_s").?).value ?? 0) == 42).toBe(true);

    expect(deserializeBoolFromAnything(obj.get("b1").?).value == true).toBe(true);
    expect(deserializeBoolFromAnything(obj.get("b2").?).value == true).toBe(true);
    expect(deserializeBoolFromAnything(obj.get("b3").?).value == false).toBe(true);
    expect(deserializeBoolFromAnything(obj.get("b4").?).value == false).toBe(true);
    expect(deserializeBoolFromAnything(obj.get("b_bad").?).isErr()).toBe(true);
    expect(fieldBoolFromAnythingIgnoreCase(obj, "B1").value == true).toBe(true);

    let s1 = deserializeStringFromNumber(alloc, obj.get("s_num").?).value;
    defer s1.deinit();
    expect(bytesEq(s1.asSlice(), "-13")).toBe(true);

    let s2 = deserializeStringFromNumber(alloc, obj.get("s_str").?).value;
    defer s2.deinit();
    expect(bytesEq(s2.asSlice(), "foo")).toBe(true);
});

test("serde-aux: timestamps, default_from_null, empty_object, fallback, lossy, StringOrVecToVec", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const obj = JSON.parse(alloc, "{\"ms\":\"1519927261900\",\"sec\":1519927261,\"n\":null,\"empty\":{},\"bad\":\"abc\",\"csv\":\"1,2,3,4\",\"arr\":[10,20,30],\"multi\":\"1-2+3--4\"}") catch unreachable;

    const ts_ms = deserializeDatetimeUtcFromMilliseconds(obj.get("ms").?).value;
    expect(ts_ms.timestamp() == 1519927261).toBe(true);
    expect(ts_ms.subsecMillis() == 900).toBe(true);
    expect(ts_ms.timestampMillis() == 1519927261900).toBe(true);

    const ts_s = deserializeDatetimeUtcFromSeconds(obj.get("sec").?).value;
    expect(ts_s.timestamp() == 1519927261).toBe(true);
    let rfc_buf: [32]u8 = undefined;
    const rfc = ts_s.formatRfc3339(&rfc_buf);
    expect(bytesEq(rfc, "2018-03-01T18:01:01Z")).toBe(true);

    expect(deserializeDefaultFromNull(i32, obj.get("n").?, 99).value == 99).toBe(true);
    expect(deserializeDefaultFromEmptyObject(i32, obj.get("empty").?, 77).value == 77).toBe(true);
    expect(deserializeToTypeOrFallback(i32, obj.get("bad").?, &fallback42) == 42).toBe(true);
    expect(deserializeToTypeOrNone(i32, obj.get("bad").?) == null).toBe(true);

    let lossy = deserializeToTypeOrStringLossy(i32, alloc, obj.get("bad").?);
    defer lossy.deinit();
    expect(lossy.isLossy() and bytesEq(lossy.lossyStr(), "abc")).toBe(true);

    // StringOrVecToVec comma-separated & JSON array
    let v1 = deserializeVecFromStringOrVec(i32, alloc, obj.get("csv").?).value;
    defer v1.deinit();
    expect(v1.len() == 4 and (v1.at(0) ?? 0) == 1 and (v1.at(3) ?? 0) == 4).toBe(true);

    let v2 = deserializeVecFromStringOrVec(i32, alloc, obj.get("arr").?).value;
    defer v2.deinit();
    expect(v2.len() == 3 and (v2.at(2) ?? 0) == 30).toBe(true);

    // Custom predicate separator + skipEmpty
    let builder = StringOrVecToVec.withSeparator(Pattern.fromPred(&isDashOrPlus));
    * = builder.setSkipEmpty(true);
    let v3 = builder.deserializeNumbers(i32, alloc, obj.get("multi").?).value;
    defer v3.deinit();
    expect(v3.len() == 4 and (v3.at(3) ?? 0) == 4).toBe(true);
});

test("serde-aux: case-insensitive struct, negative enum_number, serdeIntrospect, getDefaultSerdeRecord", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const obj = JSON.parse(alloc, "{\"NaMe\":\"app\",\"PORT\":3000}") catch unreachable;
    const cfg_res = deserializeStructCaseInsensitive(SampleConfig, obj);
    expect(cfg_res.isOk()).toBe(true);
    expect(bytesEq(cfg_res.value.name, "app")).toBe(true);
    expect(cfg_res.value.port == 3000).toBe(true);
    expect(cfg_res.value.enabled == true).toBe(true);

    const neg_val = JSON.parse(alloc, "-1") catch unreachable;
    const dir_res = deserializeEnumFromNumber(Direction, neg_val);
    expect(dir_res.isOk() and dir_res.value == .Down).toBe(true);
    expect(serializeEnumToNumber(Direction, .Down) == -1).toBe(true);

    const str_val = JSON.parse(alloc, "\"up\"") catch unreachable;
    expect(deserializeEnumFromNumberOrName(Direction, str_val).value == .Up).toBe(true);

    const fields = serdeIntrospect(SampleConfig);
    expect(serdeFieldCount(SampleConfig) == 3).toBe(true);
    expect(bytesEq(fields[0], "name")).toBe(true);
    expect(serdeHasField(SampleConfig, "port")).toBe(true);

    const def_rec = getDefaultSerdeRecord(SampleConfig);
    expect(bytesEq(def_rec.name, "default") and def_rec.port == 8080 and def_rec.enabled == true).toBe(true);
});

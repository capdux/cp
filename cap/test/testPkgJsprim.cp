// Tests for jsprim (npm/jsprim@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsprimError,
    Value,
    Entry,
    ParseIntegerOptions,
    Hrtime,
    freeValue,
    deepCopy,
    deepEqual,
    isEmpty,
    hasKey,
    pluck,
    flattenObject,
    freeFlattenedRows,
    extraProperties,
    mergeObjects,
    startsWith,
    endsWith,
    parseInteger,
    iso8601,
    rfc1123,
    parseDateTime,
    randElt,
    hrtimeDiff,
    hrtimeAdd,
    hrtimeAccum,
    hrtimeNanosec,
    hrtimeMicrosec,
    hrtimeMillisec,
} from "jsprim";

test("jsprim: deepCopy, deepEqual, isEmpty, hasKey, pluck", () => {
    const alloc = std.testing.allocator;
    let inner: [2]Entry = [
        Entry { key: "port", value: Value.makeInt(8080) },
        Entry { key: "host", value: Value.makeStr("localhost") },
    ];
    let outer: [2]Entry = [
        Entry { key: "server", value: Value.makeObject(&inner) },
        Entry { key: "debug", value: Value.makeBool(true) },
    ];
    const obj = Value.makeObject(&outer);

    expect(isEmpty(obj)).toBe(false);
    expect(isEmpty(Value.makeObject(&.{}))).toBe(true);
    expect(hasKey(obj, "server")).toBe(true);
    expect(hasKey(obj, "missing")).toBe(false);

    const copied = try deepCopy(alloc, obj);
    defer freeValue(alloc, copied);
    expect(deepEqual(obj, copied)).toBe(true);

    const port = pluck(obj, "server.port").?;
    expect(port.int_v).toBe(8080);
    expect(pluck(obj, "server.nope") == null).toBe(true);
});

test("jsprim: flattenObject, extraProperties, mergeObjects", () => {
    const alloc = std.testing.allocator;
    let leaf_a: [1]Entry = [Entry { key: "x", value: Value.makeInt(1) }];
    let leaf_b: [1]Entry = [Entry { key: "y", value: Value.makeInt(2) }];
    let root_entries: [2]Entry = [
        Entry { key: "a", value: Value.makeObject(&leaf_a) },
        Entry { key: "b", value: Value.makeObject(&leaf_b) },
    ];
    const root = Value.makeObject(&root_entries);

    const rows = try flattenObject(alloc, root, 2);
    defer freeFlattenedRows(alloc, rows);
    expect(rows.len).toBe(2);
    expect(rows[0].items.len).toBe(3);
    expect(std.mem.eql(u8, rows[0].items[0].str_v, "a")).toBe(true);
    expect(std.mem.eql(u8, rows[0].items[1].str_v, "x")).toBe(true);
    expect(rows[0].items[2].int_v).toBe(1);

    const allowed: [1][]const u8 = ["a"];
    const extra = try extraProperties(alloc, root, &allowed);
    defer alloc.free(extra);
    expect(extra.len).toBe(1);
    expect(std.mem.eql(u8, extra[0], "b")).toBe(true);

    let def_e: [2]Entry = [
        Entry { key: "a", value: Value.makeInt(1) },
        Entry { key: "b", value: Value.makeInt(2) },
    ];
    let prov_e: [1]Entry = [Entry { key: "b", value: Value.makeInt(20) }];
    let over_e: [1]Entry = [Entry { key: "a", value: Value.makeInt(100) }];
    const merged = try mergeObjects(alloc, Value.makeObject(&prov_e), Value.makeObject(&over_e), Value.makeObject(&def_e));
    defer freeValue(alloc, merged);
    expect(pluck(merged, "a").?.int_v).toBe(100);
    expect(pluck(merged, "b").?.int_v).toBe(20);
});

test("jsprim: parseInteger strict bases, prefixes, whitespace, errors", () => {
    expect(try parseInteger("42", ParseIntegerOptions {})).toBe(42);
    expect(try parseInteger("-12345", ParseIntegerOptions {})).toBe(-12345);
    expect(try parseInteger("0xff", ParseIntegerOptions { allow_prefix: true })).toBe(255);
    expect(try parseInteger("0b1010", ParseIntegerOptions { allow_prefix: true })).toBe(10);
    expect(try parseInteger("0o77", ParseIntegerOptions { allow_prefix: true })).toBe(63);
    expect(try parseInteger("  99  ", ParseIntegerOptions { trim_whitespace: true })).toBe(99);
    expect(try parseInteger("010", ParseIntegerOptions { leading_zero_is_octal: true })).toBe(8);
    expect(try parseInteger("12abc", ParseIntegerOptions { allow_trailing: true })).toBe(12);

    const err_trail = parseInteger("12abc", ParseIntegerOptions {});
    expect(err_trail == JsprimError.TrailingCharacters).toBe(true);
    const err_inv = parseInteger("xyz", ParseIntegerOptions {});
    expect(err_inv == JsprimError.InvalidNumber).toBe(true);
});

test("jsprim: iso8601, rfc1123, parseDateTime", () => {
    const alloc = std.testing.allocator;
    // 2023-11-14T22:13:20.000Z = 1700000000000 ms (Tue)
    const iso = try iso8601(alloc, 1700000000000);
    defer alloc.free(iso);
    expect(std.mem.eql(u8, iso, "2023-11-14T22:13:20.000Z")).toBe(true);

    const http_dt = try rfc1123(alloc, 1700000000000);
    defer alloc.free(http_dt);
    expect(std.mem.eql(u8, http_dt, "Tue, 14 Nov 2023 22:13:20 GMT")).toBe(true);

    expect(try parseDateTime("1700000000000")).toBe(1700000000000);
    expect(try parseDateTime("2023-11-14T22:13:20.000Z")).toBe(1700000000000);
    expect(try parseDateTime("Tue, 14 Nov 2023 22:13:20 GMT")).toBe(1700000000000);
});

test("jsprim: hrtimeDiff, hrtimeAdd, hrtimeAccum, conversions, strings, randElt", () => {
    const a = Hrtime { sec: 5, nsec: 200000000 };
    const b = Hrtime { sec: 3, nsec: 700000000 };
    const diff = try hrtimeDiff(a, b);
    expect(diff.sec).toBe(1);
    expect(diff.nsec).toBe(500000000);

    const sum = try hrtimeAdd(a, b);
    expect(sum.sec).toBe(8);
    expect(sum.nsec).toBe(900000000);

    let acc = Hrtime { sec: 1, nsec: 800000000 };
    * = try hrtimeAccum(&acc, Hrtime { sec: 2, nsec: 500000000 });
    expect(acc.sec).toBe(4);
    expect(acc.nsec).toBe(300000000);

    expect(try hrtimeNanosec(diff)).toBe(1500000000);
    expect(try hrtimeMicrosec(diff)).toBe(1500000);
    expect(try hrtimeMillisec(diff)).toBe(1500);

    expect(startsWith("foobar", "foo")).toBe(true);
    expect(endsWith("foobar", "bar")).toBe(true);

    const items: [3]i32 = [10, 20, 30];
    const picked = try randElt(i32, &items);
    expect(picked == 10 or picked == 20 or picked == 30).toBe(true);
});

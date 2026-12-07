// cap/test/testPkgFastQuerystring.cp — Comprehensive tests for fast-querystring package
import { test, expect } from "cap:test";
import {
    parse,
    stringify,
    encodeString,
    fastDecode,
    getAsPrimitive,
    ParsedQuery,
    PrimitiveValue,
    QueryInputEntry,
} from "fast-querystring";

const std = @import("std");

test("fast-querystring: parse basic, plus-to-space, percent-decoding, and duplicate keys", () => {
    const alloc = std.heap.page_allocator;

    let q = try parse(alloc, "foo=bar&hello=world+wide&enc=%E4%B8%AD%E6%96%87&arr=1&arr=2&flag");
    defer q.deinit(alloc);

    expect(q.len() == 5).toBe(true);
    expect(q.has("foo")).toBe(true);
    expect(std.mem.eql(u8, q.get("foo").?, "bar")).toBe(true);
    expect(std.mem.eql(u8, q.get("hello").?, "world wide")).toBe(true);
    expect(std.mem.eql(u8, q.get("enc").?, "中文")).toBe(true);
    expect(std.mem.eql(u8, q.get("flag").?, "")).toBe(true);

    const arrVals = q.getAll("arr");
    expect(arrVals.len == 2).toBe(true);
    expect(std.mem.eql(u8, arrVals[0], "1")).toBe(true);
    expect(std.mem.eql(u8, arrVals[1], "2")).toBe(true);
});

test("fast-querystring: parse handles malformed percent sequences gracefully", () => {
    const alloc = std.heap.page_allocator;

    let q = try parse(alloc, "bad=%E0%A4%A&ok=100%25&eq=a=b");
    defer q.deinit(alloc);

    expect(std.mem.eql(u8, q.get("bad").?, "%E0%A4%A")).toBe(true);
    expect(std.mem.eql(u8, q.get("ok").?, "100%")).toBe(true);
    expect(std.mem.eql(u8, q.get("eq").?, "a=b")).toBe(true);
});

test("fast-querystring: encodeString and fastDecode roundtrip", () => {
    const alloc = std.heap.page_allocator;

    const encoded = try encodeString(alloc, "hello world!~*'()&=?中文");
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "hello%20world!~*'()%26%3D%3F%E4%B8%AD%E6%96%87")).toBe(true);

    const decoded = try fastDecode(alloc, encoded);
    expect(decoded != null).toBe(true);
    defer alloc.free(decoded.?);
    expect(std.mem.eql(u8, decoded.?, "hello world!~*'()&=?中文")).toBe(true);
});

test("fast-querystring: stringify primitives, arrays, booleans, numbers, and null", () => {
    const alloc = std.heap.page_allocator;

    const tagVals: [2]PrimitiveValue = [
        PrimitiveValue.fromString("cp"),
        PrimitiveValue.fromString("zig"),
    ];
    const entries: [5]QueryInputEntry = [
        QueryInputEntry.single("name", PrimitiveValue.fromString("hello world")),
        QueryInputEntry.single("count", PrimitiveValue.fromInt(42)),
        QueryInputEntry.single("active", PrimitiveValue.fromBool(true)),
        QueryInputEntry.single("empty", PrimitiveValue.fromNull()),
        QueryInputEntry.many("tag", tagVals[0..2]),
    ];

    const out = try stringify(alloc, entries[0..5]);
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "name=hello%20world&count=42&active=true&empty=&tag=cp&tag=zig")).toBe(true);
});

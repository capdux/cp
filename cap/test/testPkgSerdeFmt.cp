// cap/test/testPkgSerdeFmt.cp — Tests for serde-fmt package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Error,
    FormatOptions,
    FmtBuffer,
    Formatter,
    toDebug,
    toWriter,
    toString,
    toStringPretty,
} from "serde-fmt";

const Point = struct {
    x: i32,
    y: i32,
};

const Config = struct {
    name: []const u8,
    enabled: bool,
    retries: u32?,
};

test("serde-fmt: primitives, strings, optionals, and structs", () => {
    const alloc = std.heap.page_allocator;

    const s_bool = try toString(alloc, true);
    defer alloc.free(s_bool);
    expect(std.mem.eql(u8, s_bool, "true")).toBe(true);

    const s_int = try toString(alloc, @as(i32, -42));
    defer alloc.free(s_int);
    expect(std.mem.eql(u8, s_int, "-42")).toBe(true);

    const s_float = try toString(alloc, @as(f64, 3.0));
    defer alloc.free(s_float);
    expect(std.mem.eql(u8, s_float, "3.0")).toBe(true);

    const s_str = try toString(alloc, "hello\n\"world\"");
    defer alloc.free(s_str);
    expect(std.mem.eql(u8, s_str, "\"hello\\n\\\"world\\\"\"")).toBe(true);

    const opt_none: (i32)? = null;
    const s_none = try toString(alloc, opt_none);
    defer alloc.free(s_none);
    expect(std.mem.eql(u8, s_none, "None")).toBe(true);

    const opt_some: (i32)? = 7;
    const s_some = try toString(alloc, opt_some);
    defer alloc.free(s_some);
    expect(std.mem.eql(u8, s_some, "Some(7)")).toBe(true);

    const p = Point{ .x = 10, .y = 20 };
    const s_pt = try toString(alloc, p);
    defer alloc.free(s_pt);
    expect(std.mem.eql(u8, s_pt, "Point { x: 10, y: 20 }")).toBe(true);
});

test("serde-fmt: pretty formatting, maps, seqs, tuples, and toWriter", () => {
    const alloc = std.heap.page_allocator;

    const cfg = Config{ .name = "api", .enabled = true, .retries = 3 };
    const pretty = try toStringPretty(alloc, cfg);
    defer alloc.free(pretty);
    expect(std.mem.indexOf(u8, pretty, "Config {\n") != null).toBe(true);
    expect(std.mem.indexOf(u8, pretty, "    name: \"api\",\n") != null).toBe(true);
    expect(std.mem.indexOf(u8, pretty, "    retries: Some(3),\n") != null).toBe(true);

    let buf = FmtBuffer.init(alloc, FormatOptions.compact());
    defer buf.deinit();
    let f = Formatter.init(&buf);
    let m = try f.serializeMap(2);
    try m.serializeEntry("a", @as(i32, 1));
    try m.serializeEntry("b", @as(i32, 2));
    try m.end();
    expect(std.mem.eql(u8, buf.asSlice(), "{\"a\": 1, \"b\": 2}")).toBe(true);

    let buf2 = FmtBuffer.init(alloc, FormatOptions.compact());
    defer buf2.deinit();
    try toWriter(toDebug(@as(i32, 99)).value, &buf2);
    expect(std.mem.eql(u8, buf2.asSlice(), "99")).toBe(true);

    const err = Error.init();
    expect(std.mem.eql(u8, err.message(), "failed to serialize to a standard formatter")).toBe(true);
});

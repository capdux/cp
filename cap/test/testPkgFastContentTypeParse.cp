// Tests for fast-content-type-parse (npm/fast-content-type-parse@4.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { parse, safeParse, defaultContentType } from "fast-content-type-parse";

test("fast-content-type-parse: basic media types and case folding", () => {
    const alloc = std.testing.allocator;

    let ct1 = try parse(alloc, "text/html");
    defer ct1.deinit(alloc);
    expect(std.mem.eql(u8, ct1.media_type, "text/html")).toBe(true);
    expect(ct1.paramCount() == 0).toBe(true);

    let ct2 = try parse(alloc, "  TEXT/HTML ; Charset=utf-8 ; FOO=\"bar\\\"baz\" ; charset=latin1 ; ");
    defer ct2.deinit(alloc);
    expect(std.mem.eql(u8, ct2.media_type, "text/html")).toBe(true);
    expect(std.mem.eql(u8, ct2.getParam("charset").?, "utf-8")).toBe(true);
    expect(std.mem.eql(u8, ct2.getParam("foo").?, "bar\"baz")).toBe(true);
    expect(ct2.paramCount() == 2).toBe(true);
});

test("fast-content-type-parse: quoted strings and empty params", () => {
    const alloc = std.testing.allocator;

    let ct = try parse(alloc, "application/json;; charset=\"UTF-8\"; boundary=\"a\\\\b\"");
    defer ct.deinit(alloc);
    expect(std.mem.eql(u8, ct.media_type, "application/json")).toBe(true);
    expect(std.mem.eql(u8, ct.getParam("charset").?, "UTF-8")).toBe(true);
    expect(std.mem.eql(u8, ct.getParam("boundary").?, "a\\b")).toBe(true);
});

test("fast-content-type-parse: invalid media types and safeParse", () => {
    const alloc = std.testing.allocator;

    const r1 = parse(alloc, "invalid");
    expect(r1 == error.InvalidMediaType).toBe(true);

    const r2 = parse(alloc, "text/html; badparam");
    expect(r2 == error.InvalidParameterFormat).toBe(true);

    const r3 = parse(alloc, "text/html; charset=\"unterminated");
    expect(r3 == error.InvalidParameterFormat).toBe(true);

    let safe1 = try safeParse(alloc, "not-a-type");
    defer safe1.deinit(alloc);
    expect(safe1.media_type.len == 0).toBe(true);

    let safe2 = try safeParse(alloc, "text/html; broken=");
    defer safe2.deinit(alloc);
    expect(safe2.media_type.len == 0).toBe(true);

    const def = defaultContentType();
    expect(def.media_type.len == 0).toBe(true);
});

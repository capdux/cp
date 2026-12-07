// Tests for strict-uri-encode (npm/strict-uri-encode@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { strictUriEncode, strictUriEncodeToBuf } from "strict-uri-encode";

test("strict-uri-encode: encodes RFC 3986 reserved chars including !'()*", () => {
    const alloc = std.testing.allocator;

    const a = try strictUriEncode(alloc, "unicorn!foobar");
    defer alloc.free(a);
    expect(std.mem.eql(u8, a, "unicorn%21foobar")).toBe(true);

    const b = try strictUriEncode(alloc, "unicorn'foobar");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "unicorn%27foobar")).toBe(true);

    const c = try strictUriEncode(alloc, "unicorn*foobar");
    defer alloc.free(c);
    expect(std.mem.eql(u8, c, "unicorn%2Afoobar")).toBe(true);

    const d = try strictUriEncode(alloc, "unicorn(foo)bar");
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "unicorn%28foo%29bar")).toBe(true);

    const e = try strictUriEncode(alloc, "abc-_.~123");
    defer alloc.free(e);
    expect(std.mem.eql(u8, e, "abc-_.~123")).toBe(true);

    const f = try strictUriEncode(alloc, "hello world & ?=/#");
    defer alloc.free(f);
    expect(std.mem.eql(u8, f, "hello%20world%20%26%20%3F%3D%2F%23")).toBe(true);

    let buf: [64]u8 = undefined;
    const n = strictUriEncodeToBuf("!*'()", &buf);
    expect(std.mem.eql(u8, buf[0..n], "%21%2A%27%28%29")).toBe(true);
});

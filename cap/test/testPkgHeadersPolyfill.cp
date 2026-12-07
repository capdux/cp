// Tests for headers-polyfill (npm/headers-polyfill@5.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Headers,
    HeaderEntry,
    isValidHeaderName,
    isValidHeaderValue,
    normalizeHeaderValue,
    headersToString,
    stringToHeaders,
    getRawHeaders,
    headersToObject,
    objectToHeaders,
    freeEntries,
    freeStringSlice,
    freeHeadersObject,
} from "headers-polyfill";

test("headers-polyfill: validation and normalization", () => {
    expect(isValidHeaderName("Content-Type")).toBe(true);
    expect(isValidHeaderName("X-Custom_123")).toBe(true);
    expect(isValidHeaderName("")).toBe(false);
    expect(isValidHeaderName("Bad Header")).toBe(false);
    expect(isValidHeaderName("Bad:Name")).toBe(false);

    expect(isValidHeaderValue("application/json")).toBe(true);
    expect(isValidHeaderValue(" leading")).toBe(false);
    expect(isValidHeaderValue("bad\nval")).toBe(false);
    expect(std.mem.eql(u8, normalizeHeaderValue("  hello world \t\r\n"), "hello world")).toBe(true);
});

test("headers-polyfill: set, get, has, append, delete, raw", () => {
    const alloc = std.testing.allocator;
    let h = Headers.init(alloc);
    defer h.deinit();

    try h.set("Content-Type", "application/json");
    expect(try h.has("content-type")).toBe(true);
    expect(try h.has("CONTENT-TYPE")).toBe(true);
    expect(std.mem.eql(u8, (try h.get("content-type")).?, "application/json")).toBe(true);

    try h.append("Accept", "text/html");
    try h.append("accept", "application/json");
    expect(std.mem.eql(u8, (try h.get("ACCEPT")).?, "text/html, application/json")).toBe(true);

    const raw = try getRawHeaders(alloc, &h);
    defer freeEntries(alloc, raw);
    expect(raw.len == 2).toBe(true);
    expect(std.mem.eql(u8, raw[0].name, "accept")).toBe(true);
    expect(std.mem.eql(u8, raw[1].name, "Content-Type")).toBe(true);

    h.delete("CONTENT-TYPE");
    expect(try h.has("content-type")).toBe(false);
    expect((try h.get("content-type")) == null).toBe(true);
});

test("headers-polyfill: getSetCookie and sorted entries/keys/values", () => {
    const alloc = std.testing.allocator;
    let h = Headers.init(alloc);
    defer h.deinit();

    try h.append("X-Zebra", "1");
    try h.append("Accept", "*/*");
    try h.append("Set-Cookie", "a=1; Expires=Wed, 21 Oct 2015 07:28:00 GMT");
    try h.append("Set-Cookie", "b=2; Path=/; HttpOnly");

    const cookies = try h.getSetCookie(alloc);
    defer freeStringSlice(alloc, cookies);
    expect(cookies.len == 2).toBe(true);
    expect(std.mem.eql(u8, cookies[0], "a=1; Expires=Wed, 21 Oct 2015 07:28:00 GMT")).toBe(true);
    expect(std.mem.eql(u8, cookies[1], "b=2; Path=/; HttpOnly")).toBe(true);

    const ks = try h.keys(alloc);
    defer freeStringSlice(alloc, ks);
    expect(ks.len == 4).toBe(true);
    expect(std.mem.eql(u8, ks[0], "accept")).toBe(true);
    expect(std.mem.eql(u8, ks[1], "set-cookie")).toBe(true);
    expect(std.mem.eql(u8, ks[2], "set-cookie")).toBe(true);
    expect(std.mem.eql(u8, ks[3], "x-zebra")).toBe(true);

    const vs = try h.values(alloc);
    defer freeStringSlice(alloc, vs);
    expect(vs.len == 4).toBe(true);
    expect(std.mem.eql(u8, vs[0], "*/*")).toBe(true);
    expect(std.mem.eql(u8, vs[3], "1")).toBe(true);
});

test("headers-polyfill: stringToHeaders, headersToString, object roundtrip", () => {
    const alloc = std.testing.allocator;
    let h = try stringToHeaders(alloc, "Content-Type: text/plain\r\nX-Test: alpha\r\nX-Test: beta\r\n");
    defer h.deinit();

    const s = try headersToString(alloc, &h);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "content-type: text/plain\r\nx-test: alpha, beta")).toBe(true);

    let obj = try headersToObject(alloc, &h);
    defer freeHeadersObject(alloc, &obj);
    let h2 = try objectToHeaders(alloc, &obj);
    defer h2.deinit();
    expect(std.mem.eql(u8, (try h2.get("x-test")).?, "alpha, beta")).toBe(true);
});

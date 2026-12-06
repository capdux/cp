// Tests for mdurl (npm mdurl@2.1.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ENCODE_DEFAULT_CHARS,
    ENCODE_COMPONENT_CHARS,
    DECODE_DEFAULT_CHARS,
    DECODE_COMPONENT_CHARS,
    encode,
    encodeWith,
    decode,
    decodeWith,
    Url,
    parse,
    parseDefault,
    format,
} from "../../packages/mdurl/src/index.cp";

test("1. mdurl — encode & encodeWith (ASCII, keepEscaped, UTF-8, invalid bytes)", () => {
    const alloc = std.testing.allocator;

    // Default encode preserves URL delimiters & already-escaped %20
    const e1 = try encode(alloc, "https://example.com/a b?x=1&y=%20#top");
    defer alloc.free(e1);
    expect(std.mem.eql(u8, e1, "https://example.com/a%20b?x=1&y=%20#top")).toBe(true);

    // keep_escaped = false re-encodes '%'
    const e2 = try encodeWith(alloc, "%20", ENCODE_DEFAULT_CHARS, false);
    defer alloc.free(e2);
    expect(std.mem.eql(u8, e2, "%2520")).toBe(true);

    // Component encoding encodes '/', '?', '&'
    const e3 = try encodeWith(alloc, "a/b?c=1", ENCODE_COMPONENT_CHARS, true);
    defer alloc.free(e3);
    expect(std.mem.eql(u8, e3, "a%2Fb%3Fc%3D1")).toBe(true);

    // UTF-8 multibyte encoding ("café")
    const e4 = try encode(alloc, "caf\xC3\xA9");
    defer alloc.free(e4);
    expect(std.mem.eql(u8, e4, "caf%C3%A9")).toBe(true);

    // Invalid UTF-8 byte becomes %EF%BF%BD
    const bad: [1]u8 = [0xFF];
    const e5 = try encode(alloc, &bad);
    defer alloc.free(e5);
    expect(std.mem.eql(u8, e5, "%EF%BF%BD")).toBe(true);
});

test("2. mdurl — decode & decodeWith (excluded chars, UTF-8, invalid sequences)", () => {
    const alloc = std.testing.allocator;

    // Default decode keeps reserved chars like %2F and %3F encoded, decodes %20 and UTF-8
    const d1 = try decode(alloc, "a%20b%2Fc%3Fd%C3%A9");
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "a b%2Fc%3Fd\xC3\xA9")).toBe(true);

    // Component decode decodes everything
    const d2 = try decodeWith(alloc, "a%2Fb%3Fc%3D1", DECODE_COMPONENT_CHARS);
    defer alloc.free(d2);
    expect(std.mem.eql(u8, d2, "a/b?c=1")).toBe(true);

    // Invalid UTF-8 percent sequence produces U+FFFD
    const d3 = try decode(alloc, "%FF");
    defer alloc.free(d3);
    expect(std.mem.eql(u8, d3, "\xEF\xBF\xBD")).toBe(true);

    // Verify exported default char constants
    expect(std.mem.eql(u8, DECODE_DEFAULT_CHARS, ";/?:@&=+$,#")).toBe(true);
});

test("3. mdurl — parse & format round-trips (HTTP, auth, IPv6, simple path, slashesDenoteHost)", () => {
    const alloc = std.testing.allocator;

    // Standard HTTP URL with auth, port, path, query, hash
    let u1 = try parseDefault(alloc, "https://user:pass@example.com:8080/path/to?a=1#frag");
    defer u1.deinit();
    expect(std.mem.eql(u8, u1.protocol ?? "", "https:")).toBe(true);
    expect(u1.slashes).toBe(true);
    expect(std.mem.eql(u8, u1.auth ?? "", "user:pass")).toBe(true);
    expect(std.mem.eql(u8, u1.hostname ?? "", "example.com")).toBe(true);
    expect(std.mem.eql(u8, u1.port ?? "", "8080")).toBe(true);
    expect(std.mem.eql(u8, u1.pathname ?? "", "/path/to")).toBe(true);
    expect(std.mem.eql(u8, u1.search ?? "", "?a=1")).toBe(true);
    expect(std.mem.eql(u8, u1.hash ?? "", "#frag")).toBe(true);

    const f1 = try format(alloc, u1);
    defer alloc.free(f1);
    expect(std.mem.eql(u8, f1, "https://user:pass@example.com:8080/path/to?a=1#frag")).toBe(true);

    // IPv6 host round-trip
    let u2 = try parseDefault(alloc, "http://[2001:db8::1]:8080/test");
    defer u2.deinit();
    expect(std.mem.eql(u8, u2.hostname ?? "", "2001:db8::1")).toBe(true);
    expect(std.mem.eql(u8, u2.port ?? "", "8080")).toBe(true);
    const f2 = try format(alloc, u2);
    defer alloc.free(f2);
    expect(std.mem.eql(u8, f2, "http://[2001:db8::1]:8080/test")).toBe(true);

    // Protocol-relative URL with slashesDenoteHost = true
    let u3 = try parse(alloc, "//cdn.example.com/app.js", true);
    defer u3.deinit();
    expect(u3.slashes).toBe(true);
    expect(std.mem.eql(u8, u3.hostname ?? "", "cdn.example.com")).toBe(true);
    expect(std.mem.eql(u8, u3.pathname ?? "", "/app.js")).toBe(true);

    // Simple path fast-path
    let u4 = try parseDefault(alloc, "/docs/index.html?v=2");
    defer u4.deinit();
    expect(u4.protocol == null).toBe(true);
    expect(std.mem.eql(u8, u4.pathname ?? "", "/docs/index.html")).toBe(true);
    expect(std.mem.eql(u8, u4.search ?? "", "?v=2")).toBe(true);

    // mdurl-specific: no leading slash added to empty path (`http://foo?bar` -> pathname == "")
    let u5 = try parseDefault(alloc, "http://foo?bar");
    defer u5.deinit();
    expect(std.mem.eql(u8, u5.hostname ?? "", "foo")).toBe(true);
    expect(std.mem.eql(u8, u5.pathname ?? "X", "")).toBe(true);
    expect(std.mem.eql(u8, u5.search ?? "", "?bar")).toBe(true);
});

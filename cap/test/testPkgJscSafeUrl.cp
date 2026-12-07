// Tests for jsc-safe-url (npm/jsc-safe-url@0.2.4)
const std = @import("std");
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { isJscSafeUrl, toNormalUrl, toJscSafeUrl, JscSafeUrlError } from "jsc-safe-url";

test("jsc-safe-url: isJscSafeUrl detection", () => {
    expect(isJscSafeUrl("http://localhost:8081/index.bundle//&platform=ios")).toBe(true);
    expect(isJscSafeUrl("http://localhost:8081/index.bundle")).toBe(true);
    expect(isJscSafeUrl("http://localhost:8081/index.bundle?platform=ios")).toBe(false);
    expect(isJscSafeUrl("http://localhost:8081/index.bundle?")).toBe(false);
});

test("jsc-safe-url: toJscSafeUrl and toNormalUrl roundtrip", () => {
    const alloc = std.testing.allocator;

    const safe = try toJscSafeUrl(alloc, "http://localhost:8081/index.bundle?platform=ios&dev=true");
    defer alloc.free(safe);
    expect(strEq(safe, "http://localhost:8081/index.bundle//&platform=ios&dev=true")).toBe(true);
    expect(isJscSafeUrl(safe)).toBe(true);

    const normal = try toNormalUrl(alloc, safe);
    defer alloc.free(normal);
    expect(strEq(normal, "http://localhost:8081/index.bundle?platform=ios&dev=true")).toBe(true);

    // Encodes '?' in query values as %3F
    const with_q = try toJscSafeUrl(alloc, "http://example.com/a?x=1?2&y=3#frag");
    defer alloc.free(with_q);
    expect(strEq(with_q, "http://example.com/a//&x=1%3F2&y=3#frag")).toBe(true);

    // Hybrid URL with both //& and ? merges query parts
    const merged = try toNormalUrl(alloc, "http://example.com/a//&foo=1?bar=2#top");
    defer alloc.free(merged);
    expect(strEq(merged, "http://example.com/a?foo=1&bar=2#top")).toBe(true);

    // Already safe URL returned unchanged
    const unchanged = try toJscSafeUrl(alloc, "http://example.com/plain#hash");
    defer alloc.free(unchanged);
    expect(strEq(unchanged, "http://example.com/plain#hash")).toBe(true);
});

test("jsc-safe-url: empty path returns EmptyPath error", () => {
    const alloc = std.testing.allocator;
    const r1 = toJscSafeUrl(alloc, "http://example.com?a=1");
    expect(r1 == JscSafeUrlError.EmptyPath).toBe(true);
    const r2 = toJscSafeUrl(alloc, "http://example.com/?a=1");
    expect(r2 == JscSafeUrlError.EmptyPath).toBe(true);
});

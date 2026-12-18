// Tests for url-parse (npm/url-parse@1.5.10)
const std = @import("std");
import { test, expect } from "cap:test";
import { Url, UrlPart, parse, parseWithBase, extractProtocol, resolvePath, trimLeft } from "url-parse";
import { FormPair } from "querystringify";

test("url-parse: full URL parsing, default port stripping, auth, query, hash", () => {
    const alloc = std.testing.allocator;

    let u = try parse(alloc, "  https://user:pass@Example.COM:443/a/b/c?foo=bar&num=42#sec1");
    defer u.deinit();

    expect(std.mem.eql(u8, u.protocol, "https:")).toBe(true);
    expect(u.slashes).toBe(true);
    expect(std.mem.eql(u8, u.username, "user")).toBe(true);
    expect(std.mem.eql(u8, u.password, "pass")).toBe(true);
    expect(std.mem.eql(u8, u.auth, "user:pass")).toBe(true);
    expect(std.mem.eql(u8, u.hostname, "example.com")).toBe(true);
    expect(std.mem.eql(u8, u.port, "")).toBe(true); // 443 stripped for https
    expect(std.mem.eql(u8, u.host, "example.com")).toBe(true);
    expect(std.mem.eql(u8, u.pathname, "/a/b/c")).toBe(true);
    expect(std.mem.eql(u8, u.query, "?foo=bar&num=42")).toBe(true);
    expect(std.mem.eql(u8, u.hash, "#sec1")).toBe(true);
    expect(std.mem.eql(u8, u.origin, "https://example.com")).toBe(true);
    expect(std.mem.eql(u8, u.href, "https://user:pass@example.com/a/b/c?foo=bar&num=42#sec1")).toBe(true);

    // Query parsing via querystringify
    let pairs: [4]FormPair = undefined;
    const n = u.parseQuery(pairs[0..]);
    expect(n == 2).toBe(true);
    const q = u.query[1..];
    expect(std.mem.eql(u8, q[pairs[0].key_start .. pairs[0].key_start + pairs[0].key_len], "foo")).toBe(true);
    expect(std.mem.eql(u8, q[pairs[0].val_start .. pairs[0].val_start + pairs[0].val_len], "bar")).toBe(true);
});

test("url-parse: relative URL resolution, set() propagation, and non-default port", () => {
    const alloc = std.testing.allocator;

    let base = try parse(alloc, "http://api.example.org:8080/v1/users/profile");
    defer base.deinit();
    expect(std.mem.eql(u8, base.port, "8080")).toBe(true);
    expect(std.mem.eql(u8, base.host, "api.example.org:8080")).toBe(true);

    let rel = try parseWithBase(alloc, "../settings?tab=security#top", &base);
    defer rel.deinit();
    expect(std.mem.eql(u8, rel.protocol, "http:")).toBe(true);
    expect(std.mem.eql(u8, rel.host, "api.example.org:8080")).toBe(true);
    expect(std.mem.eql(u8, rel.pathname, "/v1/settings")).toBe(true);
    expect(std.mem.eql(u8, rel.query, "?tab=security")).toBe(true);
    expect(std.mem.eql(u8, rel.hash, "#top")).toBe(true);

    // Mutate port to default 80 -> port stripped, host updated, origin updated
    try rel.set(UrlPart.Port, "80", false);
    expect(std.mem.eql(u8, rel.port, "")).toBe(true);
    expect(std.mem.eql(u8, rel.host, "api.example.org")).toBe(true);
    expect(std.mem.eql(u8, rel.origin, "http://api.example.org")).toBe(true);

    // Mutate pathname without leading slash & hash without '#'
    try rel.set(UrlPart.Pathname, "v2/home", false);
    try rel.set(UrlPart.Hash, "bottom", false);
    expect(std.mem.eql(u8, rel.pathname, "/v2/home")).toBe(true);
    expect(std.mem.eql(u8, rel.hash, "#bottom")).toBe(true);

    // trimLeft & resolvePath helpers
    expect(std.mem.eql(u8, trimLeft("\x00 \thttps://a.b"), "https://a.b")).toBe(true);
    const rp = try resolvePath(alloc, "../../x/./y", "/a/b/c/d");
    defer alloc.free(rp);
    expect(std.mem.eql(u8, rp, "/a/x/y")).toBe(true);
});

// Tests for psl (npm/psl@1.15.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { parse, parseWithRules, get, isValid, validate, PslErrorCode } from "psl";

test("psl: standard domains, multi-level TLDs, wildcards, and exceptions", () => {
    const alloc = std.testing.allocator;

    // Standard .com
    let p1 = try parse(alloc, "www.google.com");
    defer p1.deinit();
    expect(p1.listed).toBe(true);
    expect(std.mem.eql(u8, p1.tld.?, "com")).toBe(true);
    expect(std.mem.eql(u8, p1.sld.?, "google")).toBe(true);
    expect(std.mem.eql(u8, p1.domain.?, "google.com")).toBe(true);
    expect(std.mem.eql(u8, p1.subdomain.?, "www")).toBe(true);

    // Multi-level ccTLD (.co.uk) with trailing dot (FQDN)
    let p2 = try parse(alloc, "a.b.example.co.uk.");
    defer p2.deinit();
    expect(p2.listed).toBe(true);
    expect(std.mem.eql(u8, p2.tld.?, "co.uk")).toBe(true);
    expect(std.mem.eql(u8, p2.sld.?, "example")).toBe(true);
    expect(std.mem.eql(u8, p2.domain.?, "example.co.uk")).toBe(true);
    expect(std.mem.eql(u8, p2.subdomain.?, "a.b")).toBe(true);

    // Wildcard rule (*.ck) and exception (!www.ck)
    let p3 = try parse(alloc, "foo.bar.ck");
    defer p3.deinit();
    expect(p3.listed).toBe(true);
    expect(std.mem.eql(u8, p3.tld.?, "bar.ck")).toBe(true);
    expect(std.mem.eql(u8, p3.sld.?, "foo")).toBe(true);
    expect(std.mem.eql(u8, p3.domain.?, "foo.bar.ck")).toBe(true);

    let p4 = try parse(alloc, "www.ck");
    defer p4.deinit();
    expect(p4.listed).toBe(true);
    expect(std.mem.eql(u8, p4.tld.?, "ck")).toBe(true);
    expect(std.mem.eql(u8, p4.sld.?, "www")).toBe(true);
    expect(std.mem.eql(u8, p4.domain.?, "www.ck")).toBe(true);
});

test("psl: get, isValid, validation errors, .local, and custom rules", () => {
    const alloc = std.testing.allocator;

    const d = (try get(alloc, "sub.github.io")).?;
    defer alloc.free(d);
    expect(std.mem.eql(u8, d, "sub.github.io")).toBe(true);

    expect(try isValid(alloc, "google.com")).toBe(true);
    expect(try isValid(alloc, "com")).toBe(false);
    expect(try isValid(alloc, "myhost.local")).toBe(false);

    // Validation errors
    expect(validate("").? == PslErrorCode.DOMAIN_TOO_SHORT).toBe(true);
    expect(validate("-bad.com").? == PslErrorCode.LABEL_STARTS_WITH_DASH).toBe(true);
    expect(validate("bad-.com").? == PslErrorCode.LABEL_ENDS_WITH_DASH).toBe(true);
    expect(validate("a..b.com").? == PslErrorCode.LABEL_TOO_SHORT).toBe(true);
    expect(validate("bad$char.com").? == PslErrorCode.LABEL_INVALID_CHARS).toBe(true);

    // Custom extra rules
    const extra: []const []const u8 = &.{ "corp.internal" };
    let p5 = try parseWithRules(alloc, "api.team.corp.internal", extra);
    defer p5.deinit();
    expect(p5.listed).toBe(true);
    expect(std.mem.eql(u8, p5.tld.?, "corp.internal")).toBe(true);
    expect(std.mem.eql(u8, p5.domain.?, "team.corp.internal")).toBe(true);
    expect(std.mem.eql(u8, p5.subdomain.?, "api")).toBe(true);
});

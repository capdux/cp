// cap/test/testPkgCaseless.cp — Tests for caseless package
const std = @import("std");
import { test, expect } from "cap:test";
import { Caseless, CaselessError, HeaderEntry, caseless, httpify } from "caseless";

test("caseless: set, has, get, clobber=false, swap, del", () => {
    const alloc = std.testing.allocator;
    let c = caseless(alloc);
    defer c.deinit();

    const prev1 = try c.setDefault("Content-Type", "text/plain");
    expect(prev1 == null).toBe(true);

    const has_ct = c.has("content-type");
    expect(has_ct != null).toBe(true);
    expect(std.mem.eql(u8, has_ct.?, "Content-Type")).toBe(true);
    expect(std.mem.eql(u8, c.get("CONTENT-TYPE").?, "text/plain")).toBe(true);

    // Non-clobbering append with comma
    const prev2 = try c.set("content-type", "charset=utf-8", false);
    expect(std.mem.eql(u8, prev2.?, "Content-Type")).toBe(true);
    expect(std.mem.eql(u8, c.get("content-type").?, "text/plain,charset=utf-8")).toBe(true);

    // Swap header casing
    const swapped = try c.swap("content-type");
    expect(swapped).toBe(true);
    expect(std.mem.eql(u8, c.has("CONTENT-TYPE").?, "content-type")).toBe(true);

    // Swap with same casing is a no-op
    const swapped_same = try c.swap("content-type");
    expect(swapped_same).toBe(false);

    // Swap missing header returns HeaderNotFound
    const missing_res = c.swap("X-Missing");
    expect(missing_res == CaselessError.HeaderNotFound).toBe(true);

    // Delete
    expect(c.del("CONTENT-TYPE")).toBe(true);
    expect(c.has("content-type") == null).toBe(true);
    expect(c.count()).toBe(0);
});

test("caseless: httpify wrapper", () => {
    const alloc = std.testing.allocator;
    const init_headers: [1]HeaderEntry = [
        HeaderEntry { .key = "X-Custom", .value = "1" },
    ];
    let resp = try httpify(alloc, &init_headers);
    defer resp.deinit();

    expect(std.mem.eql(u8, resp.getHeader("x-custom").?, "1")).toBe(true);
    * = try resp.setHeader("x-custom", "2", false);
    expect(std.mem.eql(u8, resp.getHeader("X-CUSTOM").?, "1,2")).toBe(true);

    // null value does nothing
    const noop = try resp.setHeader("x-custom", null, true);
    expect(noop == null).toBe(true);
    expect(std.mem.eql(u8, resp.getHeader("x-custom").?, "1,2")).toBe(true);

    expect(resp.removeHeader("X-Custom")).toBe(true);
    expect(resp.hasHeader("x-custom") == null).toBe(true);
});

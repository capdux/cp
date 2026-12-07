// Tests for ip-regex (npm/ip-regex@5.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    V4,
    V6,
    V4_EXACT,
    V6_EXACT,
    V46_EXACT,
    BOUNDARY,
    ipPattern,
    v4Pattern,
    v6Pattern,
} from "ip-regex";

test("ip-regex: exact and non-exact pattern generation", () => {
    const alloc = std.testing.allocator;

    const p_v4_exact = try v4Pattern(alloc, Options { exact: true });
    defer alloc.free(p_v4_exact);
    expect(std.mem.eql(u8, p_v4_exact, V4_EXACT)).toBe(true);

    const p_v6_exact = try v6Pattern(alloc, Options { exact: true });
    defer alloc.free(p_v6_exact);
    expect(std.mem.eql(u8, p_v6_exact, V6_EXACT)).toBe(true);

    const p_ip_exact = try ipPattern(alloc, Options { exact: true });
    defer alloc.free(p_ip_exact);
    expect(std.mem.eql(u8, p_ip_exact, V46_EXACT)).toBe(true);

    const p_v4_bnd = try v4Pattern(alloc, Options { include_boundaries: true });
    defer alloc.free(p_v4_bnd);
    expect(std.mem.startsWith(u8, p_v4_bnd, BOUNDARY)).toBe(true);
    expect(std.mem.endsWith(u8, p_v4_bnd, BOUNDARY)).toBe(true);
    expect(std.mem.indexOf(u8, p_v4_bnd, V4) != null).toBe(true);

    const p_ip_global = try ipPattern(alloc, Options {});
    defer alloc.free(p_ip_global);
    expect(std.mem.indexOf(u8, p_ip_global, V4) != null).toBe(true);
    expect(std.mem.indexOf(u8, p_ip_global, V6) != null).toBe(true);
});

test("ip-regex: built-in RegExp matches IPv4 and rejects invalid IPv4", () => {
    let re_v4 = new RegExp(V4_EXACT, "");
    expect(re_v4.test("192.168.0.1")).toBe(true);
    expect(re_v4.test("0.0.0.0")).toBe(true);
    expect(re_v4.test("255.255.255.255")).toBe(true);
    expect(re_v4.test("256.0.0.1")).toBe(false);
    expect(re_v4.test("1.2.3")).toBe(false);
    expect(re_v4.test("abc.def.ghi.jkl")).toBe(false);
});

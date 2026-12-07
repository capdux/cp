// cap/test/testPkgNetmask.cp — Comprehensive tests for netmask package
import { test, expect } from "cap:test";
import {
    Netmask,
    Netmask4Impl,
    Netmask6Impl,
    ip2long,
    long2ip,
    ip6bigint,
    bigint2ip6,
} from "netmask";

const std = @import("std");

test("netmask: ip2long and long2ip roundtrip + shorthand/hex/octal", () => {
    const alloc = std.heap.page_allocator;

    const n = try ip2long("192.168.1.1");
    expect(n == 0xC0A80101).toBe(true);

    const s = try long2ip(alloc, n);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "192.168.1.1")).toBe(true);

    // 2-part shorthand and hex
    expect((try ip2long("10.1")) == 0x0A000001).toBe(true);
    expect((try ip2long("0x7f.0.0.1")) == 0x7F000001).toBe(true);
});

test("netmask: IPv4 CIDR block properties, contains, next, and toString", () => {
    const alloc = std.heap.page_allocator;

    let block = try Netmask.init(alloc, "10.4.0.0/16", null);
    defer block.deinit(alloc);

    expect(!block.isIPv6).toBe(true);
    expect(block.bitmask == 16).toBe(true);
    expect(std.mem.eql(u8, block.base, "10.4.0.0")).toBe(true);
    expect(std.mem.eql(u8, block.mask, "255.255.0.0")).toBe(true);
    expect(std.mem.eql(u8, block.hostmask, "0.0.255.255")).toBe(true);
    expect(std.mem.eql(u8, block.first, "10.4.0.1")).toBe(true);
    expect(std.mem.eql(u8, block.last, "10.4.255.254")).toBe(true);
    expect(block.broadcast != null && std.mem.eql(u8, block.broadcast.?, "10.4.255.255")).toBe(true);
    expect(block.size == 65536.0).toBe(true);

    expect(try block.contains(alloc, "10.4.12.34")).toBe(true);
    expect(try block.contains(alloc, "10.5.0.1")).toBe(false);
    expect(try block.contains(alloc, "10.4.1.0/24")).toBe(true);

    let nxt = try block.next(alloc, 1);
    defer nxt.deinit(alloc);
    expect(std.mem.eql(u8, nxt.base, "10.5.0.0")).toBe(true);

    const cidr = try block.toString(alloc);
    defer alloc.free(cidr);
    expect(std.mem.eql(u8, cidr, "10.4.0.0/16")).toBe(true);
});

test("netmask: IPv6 parsing, RFC 5952 formatting, CIDR block, and contains", () => {
    const alloc = std.heap.page_allocator;

    const v6 = try ip6bigint("2001:0db8:0000:0000:0000:0000:0000:0001");
    const fmt = try bigint2ip6(alloc, v6);
    defer alloc.free(fmt);
    expect(std.mem.eql(u8, fmt, "2001:db8::1")).toBe(true);

    // IPv4-mapped IPv6
    const mapped = try ip6bigint("::ffff:192.168.1.1");
    expect((mapped & 0xFFFFFFFF) == 0xC0A80101).toBe(true);

    let block6 = try Netmask.init(alloc, "2001:db8::/32", null);
    defer block6.deinit(alloc);

    expect(block6.isIPv6).toBe(true);
    expect(block6.bitmask == 32).toBe(true);
    expect(std.mem.eql(u8, block6.base, "2001:db8::")).toBe(true);
    expect(std.mem.eql(u8, block6.first, "2001:db8::")).toBe(true);
    expect(std.mem.eql(u8, block6.last, "2001:db8:ffff:ffff:ffff:ffff:ffff:ffff")).toBe(true);
    expect(block6.broadcast == null).toBe(true);

    expect(try block6.contains(alloc, "2001:db8::42")).toBe(true);
    expect(try block6.contains(alloc, "2001:db9::1")).toBe(false);
    expect(try block6.contains(alloc, "2001:db8:abcd::/48")).toBe(true);

    let nxt6 = try block6.next(alloc, 1);
    defer nxt6.deinit(alloc);
    expect(std.mem.eql(u8, nxt6.base, "2001:db9::")).toBe(true);
});

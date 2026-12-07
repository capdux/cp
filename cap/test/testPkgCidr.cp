// Tests for cidr (crates.io/cidr@0.3.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Family,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    Ipv4Cidr,
    Ipv6Cidr,
    IpCidr,
    AnyIpCidr,
    Ipv4Inet,
    Ipv6Inet,
    IpInet,
    Ipv4InetPair,
    Ipv6InetPair,
    IpInetPair,
    CidrError,
    parseShortIpv4Cidr,
    parseShortIpv4Inet,
    parseInetAddr,
    parseInetAddrCidr,
    v4CidrAreSiblings,
    v4CidrSharedPrefix,
    ipv4RangeToCidrs,
    aggregateIpv4Cidrs,
    excludeIpv4Cidr,
    longestPrefixMatchV4,
} from "cidr";

test("cidr: Ipv4Cidr parsing, validation, containment, split, subnets, iter, binary", () => {
    // Strict CIDR rejects non-zero host bits (127.0.0.1/8 -> InvalidHostPart)
    try std.testing.expectError(CidrError.InvalidHostPart, Ipv4Cidr.fromStr("127.0.0.1/8"));
    try std.testing.expectError(CidrError.NetworkLengthTooLong, Ipv4Cidr.fromStr("10.0.0.0/33"));

    const net = try Ipv4Cidr.fromStr("192.168.1.0/24");
    expect(net.family() == Family.Ipv4).toBe(true);
    expect(net.networkLength()).toBe(24);
    expect(net.hostCount()).toBe(256);
    expect(net.firstAddress().eql(Ipv4Addr.new(192, 168, 1, 0))).toBe(true);
    expect(net.lastAddress().eql(Ipv4Addr.new(192, 168, 1, 255))).toBe(true);
    expect(net.mask().eql(Ipv4Addr.new(255, 255, 255, 0))).toBe(true);
    expect(net.hostMask().eql(Ipv4Addr.new(0, 0, 0, 255))).toBe(true);
    expect(net.contains(Ipv4Addr.new(192, 168, 1, 42))).toBe(true);
    expect(net.contains(Ipv4Addr.new(192, 168, 2, 1))).toBe(false);

    // Split /24 into two /25s and verify siblings
    const halves = net.split().?;
    expect(halves[0].networkLength()).toBe(25);
    expect(halves[0].firstAddress().eql(Ipv4Addr.new(192, 168, 1, 0))).toBe(true);
    expect(halves[1].firstAddress().eql(Ipv4Addr.new(192, 168, 1, 128))).toBe(true);
    expect(v4CidrAreSiblings(halves[0], halves[1])).toBe(true);
    expect(halves[0].supernet().?.eql(net)).toBe(true);
    expect(v4CidrSharedPrefix(halves[0], halves[1]).eql(net)).toBe(true);

    // Subnet iterator: /24 -> 4 x /26
    let sub_it = try net.subnets(26);
    expect(sub_it.remaining()).toBe(4);
    let sub_count: usize = 0;
    while (_ := sub_it.next()) {
        sub_count += 1;
    }
    expect(sub_count).toBe(4);

    // Host address double-ended iterator on /30 (4 hosts)
    const small = try Ipv4Cidr.fromStr("10.0.0.4/30");
    let ait = small.addresses();
    expect(ait.remaining()).toBe(4);
    expect(ait.next().?.eql(Ipv4Addr.new(10, 0, 0, 4))).toBe(true);
    expect(ait.nextBack().?.eql(Ipv4Addr.new(10, 0, 0, 7))).toBe(true);
    expect(ait.next().?.eql(Ipv4Addr.new(10, 0, 0, 5))).toBe(true);
    expect(ait.nextBack().?.eql(Ipv4Addr.new(10, 0, 0, 6))).toBe(true);
    expect(ait.next() == null).toBe(true);

    // Formatting (normal omits /32, alt includes /32) & binary roundtrip
    const host = try Ipv4Cidr.fromStr("127.0.0.1");
    expect(host.isHostAddress()).toBe(true);
    let buf: [32]u8 = undefined;
    expect(std.mem.eql(u8, host.formatBuf(&buf), "127.0.0.1")).toBe(true);
    expect(std.mem.eql(u8, host.formatAltBuf(&buf), "127.0.0.1/32")).toBe(true);

    const enc = net.encodeBinary();
    const decoded = try Ipv4Cidr.decodeBinary(&enc);
    expect(decoded.eql(net)).toBe(true);
});

test("cidr: Ipv6Cidr, IpCidr, AnyIpCidr, RFC 5952 formatting, binary codec", () => {
    const v6 = try Ipv6Cidr.fromStr("2001:db8::/32");
    expect(v6.family() == Family.Ipv6).toBe(true);
    expect(v6.networkLength()).toBe(32);
    expect(v6.contains(Ipv6Addr.parse("2001:db8::1").?)).toBe(true);
    expect(v6.contains(Ipv6Addr.parse("2001:db9::1").?)).toBe(false);

    let buf: [64]u8 = undefined;
    expect(std.mem.eql(u8, v6.formatBuf(&buf), "2001:db8::/32")).toBe(true);

    const v6_enc = v6.encodeBinary();
    const v6_dec = try Ipv6Cidr.decodeBinary(&v6_enc);
    expect(v6_dec.eql(v6)).toBe(true);

    // Embedded IPv4 in IPv6
    const mapped = Ipv6Addr.parse("::ffff:192.0.2.128").?;
    expect(mapped.toIpv4Mapped().?.eql(Ipv4Addr.new(192, 0, 2, 128))).toBe(true);

    // AnyIpCidr
    const any_c = try AnyIpCidr.fromStr("any");
    expect(any_c.isAny()).toBe(true);
    expect(any_c.contains(IpAddr { .V4 = Ipv4Addr.LOCALHOST })).toBe(true);
    expect(any_c.contains(IpAddr { .V6 = Ipv6Addr.LOCALHOST })).toBe(true);
    let bbuf: [32]u8 = undefined;
    const any_bin = try any_c.encodeBinary(&bbuf);
    expect(any_bin.len == 1 and any_bin[0] == 0xff).toBe(true);
    expect((try AnyIpCidr.decodeBinary(any_bin)).isAny()).toBe(true);

    // IpCidr combined
    const combined = try IpCidr.fromStr("10.0.0.0/8");
    expect(combined.isIpv4()).toBe(true);
    expect(combined.contains(IpAddr { .V4 = Ipv4Addr.new(10, 25, 3, 4) })).toBe(true);
    expect(combined.contains(IpAddr { .V6 = Ipv6Addr.LOCALHOST })).toBe(false);
});

test("cidr: Inet, InetPair, short parsers, range-to-CIDR, aggregation, exclusion, LPM", () => {
    const alloc = std.testing.allocator;

    // Inet preserves host bits
    let inet = try Ipv4Inet.fromStr("192.168.1.42/24");
    expect(inet.address().eql(Ipv4Addr.new(192, 168, 1, 42))).toBe(true);
    expect(inet.network().eql(try Ipv4Cidr.fromStr("192.168.1.0/24"))).toBe(true);
    expect(inet.increment()).toBe(false);
    expect(inet.address().eql(Ipv4Addr.new(192, 168, 1, 43))).toBe(true);
    expect(inet.decrement()).toBe(false);
    expect(inet.address().eql(Ipv4Addr.new(192, 168, 1, 42))).toBe(true);

    // InetPair
    const pair = try Ipv4InetPair.new(Ipv4Addr.new(10, 0, 0, 1), Ipv4Addr.new(10, 0, 0, 200), 24);
    expect(pair.networkLength()).toBe(24);
    try std.testing.expectError(
        CidrError.NotInSharedNetwork,
        Ipv4InetPair.new(Ipv4Addr.new(10, 0, 0, 1), Ipv4Addr.new(10, 0, 1, 1), 24),
    );
    const lcp_pair = Ipv4InetPair.newFromAddresses(Ipv4Addr.new(10, 0, 0, 1), Ipv4Addr.new(10, 0, 1, 1));
    expect(lcp_pair.networkLength()).toBe(23);

    // Short IPv4 & BSD inet_addr parsers
    expect((try parseShortIpv4Cidr("127/8")).eql(try Ipv4Cidr.fromStr("127.0.0.0/8"))).toBe(true);
    expect((try parseShortIpv4Cidr("10.1")).eql(try Ipv4Cidr.fromStr("10.1.0.0/16"))).toBe(true);
    expect((try parseShortIpv4Inet("127.0.1/8")).address().eql(Ipv4Addr.new(127, 0, 1, 0))).toBe(true);
    expect(parseInetAddr("0x7f.1").?.eql(Ipv4Addr.new(127, 0, 0, 1))).toBe(true);
    expect((try parseInetAddrCidr("0x7f.0/8")).eql(try Ipv4Cidr.fromStr("127.0.0.0/8"))).toBe(true);

    // Range-to-CIDR decomposition: 192.168.1.0 .. 192.168.1.5 -> /30 (0..3) + /31 (4..5)
    const blocks = try ipv4RangeToCidrs(alloc, Ipv4Addr.new(192, 168, 1, 0), Ipv4Addr.new(192, 168, 1, 5));
    defer alloc.free(blocks);
    expect(blocks.len).toBe(2);
    expect(blocks[0].eql(try Ipv4Cidr.fromStr("192.168.1.0/30"))).toBe(true);
    expect(blocks[1].eql(try Ipv4Cidr.fromStr("192.168.1.4/31"))).toBe(true);

    // Aggregation: two /25s + a covered /28 -> single /24
    const input: [3]Ipv4Cidr = [
        try Ipv4Cidr.fromStr("10.0.0.128/25"),
        try Ipv4Cidr.fromStr("10.0.0.0/25"),
        try Ipv4Cidr.fromStr("10.0.0.16/28"),
    ];
    const agg = try aggregateIpv4Cidrs(alloc, &input);
    defer alloc.free(agg);
    expect(agg.len).toBe(1);
    expect(agg[0].eql(try Ipv4Cidr.fromStr("10.0.0.0/24"))).toBe(true);

    // Exclusion: 10.0.0.0/24 \ 10.0.0.0/25 = 10.0.0.128/25
    const diff = try excludeIpv4Cidr(alloc, try Ipv4Cidr.fromStr("10.0.0.0/24"), try Ipv4Cidr.fromStr("10.0.0.0/25"));
    defer alloc.free(diff);
    expect(diff.len).toBe(1);
    expect(diff[0].eql(try Ipv4Cidr.fromStr("10.0.0.128/25"))).toBe(true);

    // Longest-prefix match
    const routes: [3]Ipv4Cidr = [
        try Ipv4Cidr.fromStr("0.0.0.0/0"),
        try Ipv4Cidr.fromStr("10.0.0.0/8"),
        try Ipv4Cidr.fromStr("10.1.2.0/24"),
    ];
    expect(longestPrefixMatchV4(&routes, Ipv4Addr.new(10, 1, 2, 99)).?).toBe(2);
    expect(longestPrefixMatchV4(&routes, Ipv4Addr.new(10, 9, 9, 9)).?).toBe(1);
    expect(longestPrefixMatchV4(&routes, Ipv4Addr.new(8, 8, 8, 8)).?).toBe(0);
});
